/*
  Robot_Arm_ESP32_01_Serial_Control.ino

  普通 ESP32 机械臂控制程序：
  - 底座舵机负责左右旋转
  - 大臂舵机负责上下运动
  - 夹爪用于固定传感器，本程序暂时不动态控制夹爪
  - 支持 USB 串口输入，也支持接收 ESP32-S3 转发来的串口命令

  S3 到机械臂 ESP32 接线：
  - ESP32-S3 IO21(TX) -> 机械臂 ESP32 GPIO16(RX2)
  - 两块板 GND 必须共地
  - 可选回传：机械臂 ESP32 GPIO17(TX2) -> ESP32-S3 IO47(RX)
*/

#include <Arduino.h>
#include <ESP32Servo.h>
#include <ctype.h>

// ===================== 舵机引脚 =====================

#define ARM_BASE_PIN 25   // 底座左右旋转舵机
#define ARM_LIFT_PIN 26   // 大臂上下升降舵机

// ===================== S3 串口链路 =====================

#define ARM_LINK_RX 16    // 接 ESP32-S3 IO21(TX)
#define ARM_LINK_TX 17    // 可选回传到 ESP32-S3 IO47(RX)

HardwareSerial S3Link(2);

// ===================== 可调参数 =====================

int baseAngle = 90;       // 底座当前角度
int liftAngle = 90;       // 大臂当前角度

const int BASE_DEFAULT = 90;
const int LIFT_DEFAULT = 90;

const int BASE_MIN = 20;
const int BASE_MAX = 160;

const int LIFT_MIN = 30;
const int LIFT_MAX = 150;

const int ANGLE_STEP = 5;

const int SERVO_HZ = 50;
const int SERVO_MIN_US = 500;
const int SERVO_MAX_US = 2500;

// ===================== 舵机对象 =====================

Servo baseServo;
Servo liftServo;

// ===================== 角度设置函数 =====================

void setBaseAngle(int angle) {
  baseAngle = constrain(angle, BASE_MIN, BASE_MAX);
  baseServo.write(baseAngle);
}

void setLiftAngle(int angle) {
  liftAngle = constrain(angle, LIFT_MIN, LIFT_MAX);
  liftServo.write(liftAngle);
}

// ===================== 单步动作函数 =====================

void baseLeft() {
  setBaseAngle(baseAngle - ANGLE_STEP);
  Serial.println("底座向左转一点");
}

void baseRight() {
  setBaseAngle(baseAngle + ANGLE_STEP);
  Serial.println("底座向右转一点");
}

void liftUp() {
  setLiftAngle(liftAngle + ANGLE_STEP);
  Serial.println("大臂向上抬一点");
}

void liftDown() {
  setLiftAngle(liftAngle - ANGLE_STEP);
  Serial.println("大臂向下放一点");
}

// ===================== 辅助函数 =====================

void printAngles() {
  Serial.print("当前角度: 底座=");
  Serial.print(baseAngle);
  Serial.print(", 大臂=");
  Serial.println(liftAngle);
}

void resetArm() {
  setBaseAngle(BASE_DEFAULT);
  setLiftAngle(LIFT_DEFAULT);
  Serial.println("机械臂已回默认位置");
  printAngles();
}

void printHelp() {
  Serial.println();
  Serial.println("========== ESP32 机械臂控制 ==========");
  Serial.println("USB 串口波特率: 115200");
  Serial.println("S3 串口链路: RX=GPIO16, TX=GPIO17, 波特率=115200");
  Serial.println();
  Serial.println("A = 底座向左转一点");
  Serial.println("D = 底座向右转一点");
  Serial.println("W = 大臂向上抬一点");
  Serial.println("S = 大臂向下放一点");
  Serial.println("Z = 机械臂回默认位置");
  Serial.println("P = 打印当前角度");
  Serial.println("? = 打印帮助信息");
  Serial.println();
  Serial.println("提示: 车载 S3 输入小写 s，会转发成这里的大写 S。");
  Serial.println("======================================");
  Serial.println();
}

void handleCommand(char cmd) {
  switch (cmd) {
    case 'A':
      baseLeft();
      printAngles();
      break;

    case 'D':
      baseRight();
      printAngles();
      break;

    case 'W':
      liftUp();
      printAngles();
      break;

    case 'S':
      liftDown();
      printAngles();
      break;

    case 'Z':
      resetArm();
      break;

    case 'P':
      printAngles();
      break;

    case '?':
      printHelp();
      break;

    default:
      Serial.print("未知命令: ");
      Serial.println(cmd);
      Serial.println("输入 ? 查看帮助信息。");
      break;
  }
}

void readOneArmCommand(Stream &port, const char *source) {
  if (port.available() <= 0) return;

  char rawCmd = port.read();
  if (rawCmd == '\n' || rawCmd == '\r' || rawCmd == ' ') return;

  char cmd = (char)toupper((unsigned char)rawCmd);

  Serial.print("[");
  Serial.print(source);
  Serial.print("] 收到: ");
  Serial.println(cmd);

  handleCommand(cmd);
}

// ===================== Arduino 入口 =====================

void setup() {
  Serial.begin(115200);
  delay(1000);

  Serial.println();
  Serial.println("ESP32 机械臂程序启动");

  S3Link.begin(115200, SERIAL_8N1, ARM_LINK_RX, ARM_LINK_TX);
  Serial.println("S3 串口链路启动完成");

  baseServo.setPeriodHertz(SERVO_HZ);
  liftServo.setPeriodHertz(SERVO_HZ);

  baseServo.attach(ARM_BASE_PIN, SERVO_MIN_US, SERVO_MAX_US);
  liftServo.attach(ARM_LIFT_PIN, SERVO_MIN_US, SERVO_MAX_US);

  resetArm();
  printHelp();
}

void loop() {
  readOneArmCommand(Serial, "USB");
  readOneArmCommand(S3Link, "S3");
}
