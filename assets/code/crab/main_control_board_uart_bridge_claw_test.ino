#include <Arduino.h>

/*
 * ============================================================
 *  ESP32 主控串口桥接：蟹钳测试版
 * ============================================================
 *
 *  功能概述：
 *    本程序运行在 ESP32 主控板上，负责：
 *    1. 通过 HC-12 无线串口接收遥控器发来的控制帧
 *    2. 根据当前工作模式，将遥控指令转发给对应的舵机控制板
 *       - 模式0（螃蟹行走）：转发行走命令给 24 路舵机板（串口1）
 *       - 模式1（左蟹钳）  ：转发增量控制指令给蟹钳舵机板（串口0）
 *       - 模式2（右蟹钳）  ：转发增量控制指令给蟹钳舵机板（串口0）
 *
 *  遥控帧格式（11字节）：
 *    字节0: 0xAB         - 帧头
 *    字节1: 模式         - 0=行走, 1=左钳, 2=右钳
 *    字节2: X左         - 摇杆X轴左方向（0/1）
 *    字节3: X右         - 摇杆X轴右方向（0/1）
 *    字节4: Y下         - 摇杆Y轴下方向（0/1）
 *    字节5: Y上         - 摇杆Y轴上方向（0/1）
 *    字节6: A键         - 按键A状态（0/1）
 *    字节7: B键         - 按键B状态（0/1）
 *    字节8: C键         - 按键C状态（0/1）
 *    字节9: D键         - 按键D状态（0/1）
 *    字节10: 0xFF        - 帧尾
 *
 *  模式切换规则（由遥控器 joystick_2.ino 处理）：
 *    K 键 → 模式0：八足行走
 *    F 键 → 模式1：左蟹钳（再按一次切回行走）
 *    E 键 → 模式2：右蟹钳（再按一次切回行走）
 *
 *  蟹钳增量控制逻辑：
 *    - 以1500us（调零位置）为基准，每次按键增量200us
 *    - 基节/关节1/关节2：各方向最多增量2次（±400us）
 *    - 左钳夹爪关闭最多1次（+200us），打开最多2次（-400us）
 *    - 右钳夹爪打开最多1次（+200us），关闭最多2次（-400us）
 *
 *  串口分配：
 *    Serial0 (UART0): 蟹钳舵机控制板（CLAW_RX_PIN=13, CLAW_TX_PIN=12）
 *    Serial1 (UART1): 行走舵机控制板（WALK_RX_PIN=22, WALK_TX_PIN=21）
 *    Serial2 (UART2): HC-12 无线模块接收遥控数据（HC12_RX_PIN=16, HC12_TX_PIN=17）
 *
 *  改写自：main_control_board_uart_bridge_simple.ino
 * ============================================================
 */

// ======================== 波特率配置 ========================
static const uint32_t HC12_BAUD  = 9600;     // HC-12 无线模块波特率
static const uint32_t WALK_BAUD  = 115200;   // 行走舵机板串口波特率
static const uint32_t CLAW_BAUD  = 115200;   // 蟹钳舵机板串口波特率

// ======================== 引脚定义 ========================
static const int HC12_RX_PIN  = 16;   // HC-12 无线模块 RX
static const int HC12_TX_PIN  = 17;   // HC-12 无线模块 TX
static const int WALK_RX_PIN  = 22;   // 行走舵机板 RX
static const int WALK_TX_PIN  = 21;   // 行走舵机板 TX
static const int CLAW_RX_PIN  = 13;   // 蟹钳舵机板 RX
static const int CLAW_TX_PIN  = 12;   // 蟹钳舵机板 TX

// ======================== 遥控帧协议常量 ========================
static const uint8_t FRAME_HEAD = 0xAB;   // 帧头标识
static const uint8_t FRAME_TAIL = 0xFF;   // 帧尾标识
static const uint8_t FRAME_LEN  = 11;     // 帧总长度

// ======================== 工作模式定义 ========================
static const uint8_t MODE_CRAB    = 0;      // 螃蟹行走模式
static const uint8_t MODE_ARM_L   = 1;      // 左蟹钳控制模式
static const uint8_t MODE_ARM_R   = 2;      // 右蟹钳控制模式
static const uint8_t MODE_UNKNOWN = 255;    // 未知模式（初始状态）

// ======================== 超时与保护参数 ========================
static const uint32_t REMOTE_TIMEOUT_MS      = 350;   // 遥控信号超时时间（ms），超时后停止行走
static const uint32_t WALK_COMMAND_GUARD_MS  = 20;    // 行走板命令最小发送间隔（ms），防止指令过快
static const uint32_t STAND_WAIT_MS          = 850;   // 模式切换后让行走板执行站立动作的等待时间（ms）

// ======================== 舵机参数 ========================
static const int SERVO_MIN_US    = 500;    // 舵机最小脉宽（us）
static const int SERVO_MAX_US    = 2500;   // 舵机最大脉宽（us）
static const int SERVO_CENTER_US = 1500;   // 舵机中性/调零位置脉宽（us）
static const int CLAW_STEP_US    = 200;    // 钳子舵机每次增量步长（us），即每次按键移动200us
static const int CLAW_MOVE_TIME_MS = 60;   // 钳子舵机单次移动时间（ms），用于舵机指令的T参数

// ======================== 行走板指令字符串 ========================
// 指令格式遵循 ZL-IS2 协议的动作组指令
static const char CMD_STOP[]         = "$DST!";            // 停止所有动作
static const char CMD_STAND[]        = "$DGS:1!";          // 执行动作组G0001，回到静止站立位置
static const char CMD_FORWARD[]      = "$DGT:1-5,0!";      // 前进
static const char CMD_BACKWARD[]     = "$DGT:6-10,0!";     // 后退
static const char CMD_LEFT[]         = "$DGT:11-15,0!";    // 左移
static const char CMD_RIGHT[]        = "$DGT:16-20,0!";    // 右移
static const char CMD_ROTATE_LEFT[]  = "$DGT:21-25,0!";    // 左旋转
static const char CMD_ROTATE_RIGHT[] = "$DGT:26-30,0!";    // 右旋转

// ======================== 关节索引定义 ========================
// 每个蟹钳有4个舵机，按功能划分关节类型
static const uint8_t JOINT_BASE    = 0;   // 基节：控制蟹钳左右摆动
static const uint8_t JOINT_1       = 1;   // 关节1：控制第一节抬升/下压
static const uint8_t JOINT_2       = 2;   // 关节2：控制第二节抬升/下压
static const uint8_t JOINT_CLAW    = 3;   // 夹爪：控制夹爪开合
static const uint8_t CLAW_JOINT_COUNT = 4; // 每个钳子的关节数量

// ======================== 舵机硬件ID映射 ========================
// 如果实际接线不同，只需修改这里的舵机编号即可
// 左蟹钳舵机：舵机板端口0、1、2、3
static const uint8_t LEFT_CLAW_SERVO[CLAW_JOINT_COUNT] = {0, 1, 2, 3};
// 右蟹钳舵机：舵机板端口4、5、6、7
static const uint8_t RIGHT_CLAW_SERVO[CLAW_JOINT_COUNT] = {4, 5, 6, 7};

// ======================== 方向常量（调零/校准用） ========================
// 如果某个关节运动方向与预期相反，将对应常量从 1 改为 -1，或从 -1 改为 1
// 这些常量决定了遥控器按键对应的增量方向

// --- 左蟹钳方向 ---
static const int LEFT_BASE_DIR       = -1;  // 基节方向：-1表示X左→正增量（左摆）
static const int LEFT_JOINT1_DIR     = 1;   // 关节1方向：1表示Y上→正增量（抬升）
static const int LEFT_JOINT2_DIR     = 1;   // 关节2方向：1表示A键→正增量（关节2抬升）
static const int LEFT_CLAW_CLOSE_DIR = 1;   // 夹爪关闭方向：1表示D键→正增量（关闭）

// --- 右蟹钳方向 ---
static const int RIGHT_BASE_DIR       = -1;  // 基节方向：-1表示X左→正增量（左摆）
static const int RIGHT_JOINT1_DIR     = 1;   // 关节1方向：1表示Y上→正增量（抬升）
static const int RIGHT_JOINT2_DIR     = -1;  // 关节2方向：-1表示A键→负增量（关节2抬升）
static const int RIGHT_CLAW_CLOSE_DIR = -1;  // 夹爪关闭方向：-1表示D键→负增量（关闭）

// ======================== 硬件串口对象 ========================
HardwareSerial WalkSerial(1);   // 串口1：连接行走舵机控制板
HardwareSerial ClawSerial(0);   // 串口0：连接蟹钳舵机控制板

// ======================== 全局状态变量 ========================

// 遥控帧接收缓冲区与索引
uint8_t rxBuffer[FRAME_LEN];   // 存储当前接收的遥控帧数据
uint8_t rxIndex = 0;           // 当前帧接收字节索引

// 工作模式状态
uint8_t activeMode = MODE_UNKNOWN;   // 当前活跃的工作模式
uint32_t modeReadyMs = 0;            // 模式切换后允许开始控制的时间戳（ms），用于等待站立动作完成

// 遥控信号状态
uint32_t lastFrameMs = 0;            // 最后一次收到有效遥控帧的时间戳（ms），用于超时检测

// 行走板指令状态
uint32_t lastWalkCommandMs = 0;            // 上一次发送行走指令的时间戳（ms），用于间隔保护
const char *activeWalkCommand = nullptr;   // 当前活跃的行走指令，用于避免重复发送相同命令

// ======================== 舵机当前位置（脉宽值） ========================
// 初始值均为 SERVO_CENTER_US (1500us)，即调零位置

// 左蟹钳各关节当前脉宽
int leftClawPulse[CLAW_JOINT_COUNT] = {
  SERVO_CENTER_US, SERVO_CENTER_US, SERVO_CENTER_US, SERVO_CENTER_US
};

// 右蟹钳各关节当前脉宽
int rightClawPulse[CLAW_JOINT_COUNT] = {
  SERVO_CENTER_US, SERVO_CENTER_US, SERVO_CENTER_US, SERVO_CENTER_US
};

// ======================== 偏移量限制（安全边界） ========================
// 以 G0000 调零状态（1500us）为基准，定义每个关节从中心往外允许的最大偏移量
// 正方向限制：控制关节向正方向最多能偏移多少us
// 负方向限制：控制关节向负方向最多能偏移多少us

// 左钳偏移限制
//   基节±400（左右各最多2次×200us）、关节1±400（上下各最多2次）、
//   关节2±400（各方向最多2次）、夹爪关闭+200（1次）/打开-400（2次）
static const int LC_MAX_POS[CLAW_JOINT_COUNT] = {400, 400, 400, 200};
static const int LC_MAX_NEG[CLAW_JOINT_COUNT] = {400, 400, 400, 400};

// 右钳偏移限制
//   基节±400（左右各最多2次）、关节1±400（上下各最多2次）、
//   关节2±400（各方向最多2次）、夹爪打开+200（1次）/关闭-400（2次）
static const int RC_MAX_POS[CLAW_JOINT_COUNT] = {400, 400, 400, 200};
static const int RC_MAX_NEG[CLAW_JOINT_COUNT] = {400, 400, 400, 400};

// ======================== 累计偏移量跟踪 ========================
// 记录每个关节从1500中心位置累计移动了多少us
// 正值表示向正方向移动，负值表示向负方向移动
// 每次按键前会检查累计偏移量是否超出限制
int leftClawOffset[CLAW_JOINT_COUNT]  = {0, 0, 0, 0};
int rightClawOffset[CLAW_JOINT_COUNT] = {0, 0, 0, 0};



// ================================================================
// 函数：sendWalkCommand
// 功能：向行走舵机控制板发送动作组指令
// 参数：
//   command - 要发送的指令字符串指针
//   force   - 是否强制发送（忽略去重和间隔保护）
// 说明：
//   - 默认会跳过重复的连续指令，避免舵机板收到冗余命令
//   - 有最小发送间隔保护（WALK_COMMAND_GUARD_MS），防止指令发送过快
// ================================================================
void sendWalkCommand(const char *command, bool force = false)
{
  // 非强制模式：如果指令与上次相同，跳过发送（去重）
  if (!force && command == activeWalkCommand)
  {
    return;
  }

  // 非强制模式：检查距离上次发送是否满足最小间隔
  uint32_t now = millis();
  if (!force && lastWalkCommandMs != 0 && now - lastWalkCommandMs < WALK_COMMAND_GUARD_MS)
  {
    return;
  }

  // 通过串口1发送指令给行走舵机板
  WalkSerial.print(command);
  activeWalkCommand = command;
  lastWalkCommandMs = now;
}

// ================================================================
// 函数：sendClawServo
// 功能：向蟹钳舵机控制板发送单个舵机的增量控制指令
// 参数：
//   servoId - 目标舵机ID（0-7）
//   pulse   - 当前脉宽值的引用，函数会更新它
//   delta   - 增量值（可正可负），单位us
// 说明：
//   - 如果delta为0，不做任何操作
//   - 新脉宽会被约束在 SERVO_MIN_US ~ SERVO_MAX_US 范围内
//   - 指令格式：ZL-IS2协议 #舵机IDP脉宽T时间!
// ================================================================
void sendClawServo(uint8_t servoId, int &pulse, int delta)
{
  // 增量为0，无需动作
  if (delta == 0)
  {
    return;
  }

  // 计算目标脉宽并限制在安全范围内
  int nextPulse = constrain(pulse + delta, SERVO_MIN_US, SERVO_MAX_US);
  if (nextPulse == pulse)
  {
    return;   // 已达限位，无需发送
  }

  // 更新当前脉宽记录
  pulse = nextPulse;

  // 构造并发送 ZL-IS2 协议指令： #IDP脉宽T时间!
  char command[20];
  snprintf(command, sizeof(command), "#%03uP%04dT%04d!", servoId, pulse, CLAW_MOVE_TIME_MS);
  ClawSerial.print(command);
}

// ================================================================
// 函数：parseRemoteFrame
// 功能：从 HC-12 串口（Serial2）解析遥控帧
// 返回值：true=成功解析一帧, false=尚未收完或帧无效
// 说明：
//   - 使用状态机方式逐字节解析，不阻塞主循环
//   - 收到完整帧后检查帧尾，帧尾错误则丢弃并打印警告
//   - 解析成功后更新 lastFrameMs 用于超时检测
// ================================================================
bool parseRemoteFrame()
{
  // 逐字节读取 HC-12 串口数据
  while (Serial2.available() > 0)
  {
    uint8_t byteIn = Serial2.read();

    // 状态：等待帧头（rxIndex==0）
    // 丢弃所有非帧头字节，直到遇到 0xAB
    if (rxIndex == 0 && byteIn != FRAME_HEAD)
    {
      continue;
    }

    // 将当前字节存入缓冲区
    rxBuffer[rxIndex++] = byteIn;

    // 一帧还没收满（需要11字节），继续等待后续字节
    if (rxIndex < FRAME_LEN)
    {
      continue;
    }

    // 已收满一帧，重置索引准备下一帧
    rxIndex = 0;

    // 校验帧尾：最后一字节必须是 0xFF
    if (rxBuffer[FRAME_LEN - 1] != FRAME_TAIL)
    {
      continue;
    }

    // 帧有效，更新时间戳并返回成功
    lastFrameMs = millis();
    return true;
  }

  // 没有可用数据或帧未收完
  return false;
}

// ================================================================
// 函数：handleCrabMode
// 功能：处理螃蟹行走模式（模式0）下的遥控输入
// 说明：
//   - 读取摇杆和按键状态，映射到对应的行走指令
//   - 优先级：旋转(B/D键) > 前进/后退(Y轴) > 左移/右移(X轴)
//   - 无任何操作时发送停止指令
// ================================================================
void handleCrabMode()
{
  // 解析遥控帧中各控制位
  bool xLeft  = rxBuffer[2] != 0;   // 摇杆X轴左
  bool xRight = rxBuffer[3] != 0;   // 摇杆X轴右
  bool yDown  = rxBuffer[4] != 0;   // 摇杆Y轴下（字节4）
  bool yUp    = rxBuffer[5] != 0;   // 摇杆Y轴上（字节5）
  bool keyB   = rxBuffer[7] != 0;   // B键
  bool keyD   = rxBuffer[9] != 0;   // D键

  const char *walkCommand = CMD_STOP;   // 默认停止

  // 行走优先级：旋转 → 前后 → 左右
  // D键按下时左旋转（优先级最高）
  if (keyD && !keyB)
  {
    walkCommand = CMD_ROTATE_LEFT;
  }
  // B键按下时右旋转
  else if (keyB && !keyD)
  {
    walkCommand = CMD_ROTATE_RIGHT;
  }
  // 摇杆Y轴上推 → 前进
  else if (yUp && !yDown)
  {
    walkCommand = CMD_FORWARD;
  }
  // 摇杆Y轴下推 → 后退
  else if (yDown && !yUp)
  {
    walkCommand = CMD_BACKWARD;
  }
  // 摇杆X轴左推 → 左移
  else if (xLeft && !xRight)
  {
    walkCommand = CMD_LEFT;
  }
  // 摇杆X轴右推 → 右移
  else if (xRight && !xLeft)
  {
    walkCommand = CMD_RIGHT;
  }

  sendWalkCommand(walkCommand);
}

// ================================================================
// 函数：handleLeftArmMode
// 功能：处理左蟹钳模式（模式1）下的遥控输入
// 说明：
//   - 同一帧只响应一个关节动作，优先级：基节 > 关节1 > 关节2 > 夹爪
//   - 每次按键增量200us，累计偏移量超出限制后该方向不再响应
//   - 遥控器映射：
//     X左/右  → 基节左摆/右摆
//     Y上/下  → 关节1抬升/下压
//     A/C键   → 关节2抬升/下压
//     D/B键   → 夹爪关闭/打开
//   - 限制：基节/关节1/关节2 ±400us(各2次)，夹爪关闭+200(1次)/打开-400(2次)
// ================================================================
void handleLeftArmMode()
{
  // 解析遥控帧中各控制位
  bool xLeft  = rxBuffer[2] != 0;   // 摇杆X轴左
  bool xRight = rxBuffer[3] != 0;   // 摇杆X轴右
  bool yDown  = rxBuffer[4] != 0;   // 摇杆Y轴下（字节4）
  bool yUp    = rxBuffer[5] != 0;   // 摇杆Y轴上（字节5）
  bool keyA   = rxBuffer[6] != 0;   // A键
  bool keyB   = rxBuffer[7] != 0;   // B键
  bool keyC   = rxBuffer[8] != 0;   // C键
  bool keyD   = rxBuffer[9] != 0;   // D键

  int delta = 0;        // 本次要发送的增量值
  uint8_t joint = 0;    // 本次要控制的关节索引

  // 优先级判定：基节 > 关节1 > 关节2 > 夹爪
  // 每个分支计算对应方向和关节的增量值
  if (xLeft && !xRight) {
    // X左 → 左摆：-200 * (-1) = +200
    delta = -CLAW_STEP_US * LEFT_BASE_DIR;
    joint = JOINT_BASE;
  } else if (xRight && !xLeft) {
    // X右 → 右摆：+200 * (-1) = -200
    delta = CLAW_STEP_US * LEFT_BASE_DIR;
    joint = JOINT_BASE;
  } else if (yUp && !yDown) {
    // Y上 → 关节1抬升：+200 * 1 = +200
    delta = CLAW_STEP_US * LEFT_JOINT1_DIR;
    joint = JOINT_1;
  } else if (yDown && !yUp) {
    // Y下 → 关节1下压：-200 * 1 = -200
    delta = -CLAW_STEP_US * LEFT_JOINT1_DIR;
    joint = JOINT_1;
  } else if (keyA && !keyC) {
    // A键 → 关节2抬升：+200 * 1 = +200
    delta = CLAW_STEP_US * LEFT_JOINT2_DIR;
    joint = JOINT_2;
  } else if (keyC && !keyA) {
    // C键 → 关节2下压：-200 * 1 = -200
    delta = -CLAW_STEP_US * LEFT_JOINT2_DIR;
    joint = JOINT_2;
  } else if (keyD && !keyB) {
    // D键 → 夹爪关闭：+200 * 1 = +200（最多1次）
    delta = CLAW_STEP_US * LEFT_CLAW_CLOSE_DIR;
    joint = JOINT_CLAW;
  } else if (keyB && !keyD) {
    // B键 → 夹爪打开：-200 * 1 = -200（最多2次）
    delta = -CLAW_STEP_US * LEFT_CLAW_CLOSE_DIR;
    joint = JOINT_CLAW;
  } else {
    // 没有任何有效按键，直接返回
    return;
  }

  // 检查累计偏移量是否超出该关节的限制
  int newOffset = leftClawOffset[joint] + delta;
  if (newOffset > LC_MAX_POS[joint] || newOffset < -LC_MAX_NEG[joint]) {
    return;   // 超出限制，忽略本次操作
  }

  // 更新累计偏移量并发送舵机指令
  leftClawOffset[joint] = newOffset;
  sendClawServo(LEFT_CLAW_SERVO[joint], leftClawPulse[joint], delta);
}

// ================================================================
// 函数：handleRightArmMode
// 功能：处理右蟹钳模式（模式2）下的遥控输入
// 说明：
//   - 逻辑与左钳相同，但使用右钳的舵机ID、方向常量和限制数组
//   - 遥控器映射与左钳相同，但部分关节方向相反（由方向常量控制）
//   - 限制：基节/关节1/关节2 ±400us(各2次)，夹爪打开+200(1次)/关闭-400(2次)
// ================================================================
void handleRightArmMode()
{
  // 解析遥控帧中各控制位
  bool xLeft  = rxBuffer[2] != 0;   // 摇杆X轴左
  bool xRight = rxBuffer[3] != 0;   // 摇杆X轴右
  bool yDown  = rxBuffer[4] != 0;   // 摇杆Y轴下（字节4）
  bool yUp    = rxBuffer[5] != 0;   // 摇杆Y轴上（字节5）
  bool keyA   = rxBuffer[6] != 0;   // A键
  bool keyB   = rxBuffer[7] != 0;   // B键
  bool keyC   = rxBuffer[8] != 0;   // C键
  bool keyD   = rxBuffer[9] != 0;   // D键

  int delta = 0;        // 本次要发送的增量值
  uint8_t joint = 0;    // 本次要控制的关节索引

  // 优先级判定：基节 > 关节1 > 关节2 > 夹爪
  if (xLeft && !xRight) {
    // X左 → 左摆：-200 * (-1) = +200
    delta = -CLAW_STEP_US * RIGHT_BASE_DIR;
    joint = JOINT_BASE;
  } else if (xRight && !xLeft) {
    // X右 → 右摆：+200 * (-1) = -200
    delta = CLAW_STEP_US * RIGHT_BASE_DIR;
    joint = JOINT_BASE;
  } else if (yUp && !yDown) {
    // Y上 → 关节1抬升：+200 * 1 = +200
    delta = CLAW_STEP_US * RIGHT_JOINT1_DIR;
    joint = JOINT_1;
  } else if (yDown && !yUp) {
    // Y下 → 关节1下压：-200 * 1 = -200
    delta = -CLAW_STEP_US * RIGHT_JOINT1_DIR;
    joint = JOINT_1;
  } else if (keyA && !keyC) {
    // A键 → 关节2抬升：+200 * (-1) = -200
    delta = CLAW_STEP_US * RIGHT_JOINT2_DIR;
    joint = JOINT_2;
  } else if (keyC && !keyA) {
    // C键 → 关节2下压：-200 * (-1) = +200
    delta = -CLAW_STEP_US * RIGHT_JOINT2_DIR;
    joint = JOINT_2;
  } else if (keyD && !keyB) {
    // D键 → 夹爪关闭：+200 * (-1) = -200（最多2次）
    delta = CLAW_STEP_US * RIGHT_CLAW_CLOSE_DIR;
    joint = JOINT_CLAW;
  } else if (keyB && !keyD) {
    // B键 → 夹爪打开：-200 * (-1) = +200（最多1次）
    delta = -CLAW_STEP_US * RIGHT_CLAW_CLOSE_DIR;
    joint = JOINT_CLAW;
  } else {
    // 没有任何有效按键，直接返回
    return;
  }

  // 检查累计偏移量是否超出该关节的限制
  int newOffset = rightClawOffset[joint] + delta;
  if (newOffset > RC_MAX_POS[joint] || newOffset < -RC_MAX_NEG[joint]) {
    return;   // 超出限制，忽略本次操作
  }

  // 更新累计偏移量并发送舵机指令
  rightClawOffset[joint] = newOffset;
  sendClawServo(RIGHT_CLAW_SERVO[joint], rightClawPulse[joint], delta);
}

// ================================================================
// 函数：setup
// 功能：系统初始化，配置各串口和输出启动信息
// ================================================================
void setup()
{
  // 初始化 HC-12 无线串口（UART2），用于接收遥控数据
  Serial2.begin(HC12_BAUD, SERIAL_8N1, HC12_RX_PIN, HC12_TX_PIN);

  // 初始化行走舵机板串口（UART1），用于发送行走指令
  WalkSerial.begin(WALK_BAUD, SERIAL_8N1, WALK_RX_PIN, WALK_TX_PIN);

  // 初始化蟹钳舵机板串口（UART0），用于发送蟹钳控制指令
  ClawSerial.begin(CLAW_BAUD, SERIAL_8N1, CLAW_RX_PIN, CLAW_TX_PIN);
}

// ================================================================
// 函数：loop
// 功能：主循环，不断解析遥控帧并根据模式分发处理
// 说明：
//   - 模式切换时先发送站立指令并等待 STAND_WAIT_MS，避免打断动作
//   - 遥控信号超时后强制停止行走（蟹钳是增量控制，不发送即停）
// ================================================================
void loop()
{
  // 尝试解析遥控帧
  if (parseRemoteFrame())
  {
    uint8_t mode = rxBuffer[1];   // 获取帧中的模式字节

    // 检测模式是否发生变化
    if (mode != activeMode)
    {
      // 模式切换：更新当前模式，设置等待时间戳
      activeMode = mode;
      modeReadyMs = millis() + STAND_WAIT_MS;
      // 强制发送站立指令，让行走板回到初始位置
      sendWalkCommand(CMD_STAND, true);
      // 模式切换后跳过本帧，等待站立动作完成后再响应后续指令
      return;
    }

    // 模式切换后需要等待站立动作执行完成
    // modeReadyMs 非零表示还在等待中
    if (modeReadyMs != 0 && millis() < modeReadyMs)
    {
      return;   // 等待时间未到，跳过本帧
    }
    modeReadyMs = 0;   // 等待完成，清零

    // 根据当前模式分发到对应的处理函数
    if (mode == MODE_CRAB)
    {
      handleCrabMode();     // 螃蟹行走模式
    } else if (mode == MODE_ARM_L)
    {
      handleLeftArmMode();  // 左蟹钳控制模式
    } else if (mode == MODE_ARM_R)
    {
      handleRightArmMode(); // 右蟹钳控制模式
    } else
    {
      sendWalkCommand(CMD_STOP);   // 未知模式，停止
    }
  }

  // 遥控信号超时检测
  // 如果超过 REMOTE_TIMEOUT_MS 没有收到有效帧，认为遥控断开
  // 行走板：强制发送停止指令，避免螃蟹持续运动
  // 蟹钳板：增量控制不发送即自然停止，无需额外处理
  if (lastFrameMs != 0 && millis() - lastFrameMs > REMOTE_TIMEOUT_MS)
  {
    sendWalkCommand(CMD_STOP, true);
    lastFrameMs = 0;   // 重置时间戳，避免重复触发
  }
}