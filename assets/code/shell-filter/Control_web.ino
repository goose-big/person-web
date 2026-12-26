/*
 * ============================================================
 * ESP32-S3: 福斯 i6 遥控器 -> RGB 指示灯 + L298N 摇杆电机/水泵控制
 * ============================================================
 *
 * 【通道 3】CH3 = GPIO4（摇杆，脉宽约 1000~2000us，居中约1500us）
 *   下拉 (<1400us)   -> 蓝灯: L298N IN1=LOW  IN2=HIGH  -> 电机1(贝壳) 反转
 *   居中 (1400~1600) -> 红灯: L298N IN1=LOW  IN2=LOW   -> 电机1(贝壳) 停止
 *   上推 (>1600us)   -> 绿灯: L298N IN1=HIGH IN2=LOW   -> 电机1(贝壳) 正转
 *
 * 【通道 6】CH6 = GPIO5（两段开关，脉宽约 1000/2000us）
 *   上 (~1000us): L298N IN3=LOW, IN4=LOW  -> 水泵停
 *   下 (~2000us): L298N IN3=HIGH, IN4=LOW -> 水泵转 (单向抽水)
 *
 * 【失控保护】任意通道丢信号: 对应电机/水泵立即停止, RGB 熄灭
 * ============================================================
 */

#include <Adafruit_NeoPixel.h>

// -------------------- 引脚定义 --------------------
#define CH3_PIN       4      // 摇杆通道输入（接接收机 CH3）
#define CH6_PIN       5      // 两段开关通道输入（接接收机 CH6）
#define RGB_PIN       48     // 板载 WS2812 RGB 灯（部分板子是 GPIO38，不亮就改成 38）

// L298N 驱动贝壳电机 (Motor A)
#define MOTOR1_IN1    15     // 电机1 (贝壳) 方向脚 1（接 L298N IN1）
#define MOTOR1_IN2    16     // 电机1 (贝壳) 方向脚 2（接 L298N IN2）

// L298N 驱动水泵电机 (Motor B)
// 为水泵分配了 GPIO 17 和 GPIO 18 (可根据实际接线修改)
#define MOTOR2_IN1    17     // 水泵 方向脚 1（接 L298N IN3）
#define MOTOR2_IN2    18     // 水泵 方向脚 2（接 L298N IN4）

// -------------------- 参数配置 --------------------
#define NUM_PIXELS    1         // 板载 RGB 灯珠数量（就 1 颗）
#define PULSE_TIMEOUT 25000UL   // pulseIn 超时时间 25ms
                                // 正常信号周期 20ms(50Hz)，25ms 没等到脉冲 = 丢信号

// 脉宽判断阈值（单位 us）
// 摇杆居中一般在 1500us 左右，设置 1400~1600 为死区，防止摇杆没完全回正导致电机乱转
#define CH_PULSE_MIN  800       // 最小有效脉宽，低于此值视为噪声/丢信号
#define CH3_TH_LOW    1400
#define CH3_TH_HIGH   1600
#define CH6_TH        1500      // 通道 6 阈值

#define CONFIRM_COUNT 5         // 防抖机制：连续 N 次读取到相同状态才确认切换
#define SIGNAL_TIMEOUT 200      // 丢信号超时(ms)：连续200ms无有效信号才判定丢信号

Adafruit_NeoPixel pixels(NUM_PIXELS, RGB_PIN, NEO_GRB + NEO_KHZ800);

// 状态变量
int ch3State = 0;
int ch3Candidate = 0;
int ch3Same = 0;

int ch6State = 0;
int ch6Candidate = 0;
int ch6Same = 0;

unsigned long ch3LastGood = 0;   // CH3 最后一次收到有效信号的时间
unsigned long ch6LastGood = 0;   // CH6 最后一次收到有效信号的时间

// -------------------- 基础执行函数 --------------------
void setColor(uint8_t r, uint8_t g, uint8_t b) {
  pixels.setPixelColor(0, pixels.Color(r, g, b));
  pixels.show();
}

void motor1Stop() {
  digitalWrite(MOTOR1_IN1, LOW);
  digitalWrite(MOTOR1_IN2, LOW);
}

void applyCH3(int state) {
  switch (state) {
    case 1:  // 下拉 -> 反转 (蓝灯)
      digitalWrite(MOTOR1_IN1, LOW);
      digitalWrite(MOTOR1_IN2, HIGH);
      setColor(0, 0, 255);
      Serial.println("CH3 DOWN (BLUE)    : MOTOR1 REVERSE");
      break;
    case 2:  // 居中 -> 停止 (红灯)
      motor1Stop();
      setColor(255, 0, 0);
      Serial.println("CH3 CENTER (RED)   : MOTOR1 STOP");
      break;
    case 3:  // 上推 -> 正转 (绿灯)
      digitalWrite(MOTOR1_IN1, HIGH);
      digitalWrite(MOTOR1_IN2, LOW);
      setColor(0, 255, 0);
      Serial.println("CH3 UP (GREEN)     : MOTOR1 FORWARD");
      break;
    default: // 丢信号 -> 停止 (灭灯)
      motor1Stop();
      setColor(0, 0, 0);
      Serial.println("CH3 NO SIGNAL      : MOTOR1 STOP");
      break;
  }
}

void applyCH6(int state) {
  switch (state) {
    case 1:  // 上 -> L298N 双低，水泵停
      digitalWrite(MOTOR2_IN1, LOW);
      digitalWrite(MOTOR2_IN2, LOW);
      Serial.println("CH6 UP             : PUMP OFF");
      break;
    case 2:  // 下 -> L298N 一高一低，水泵转
      digitalWrite(MOTOR2_IN1, HIGH);
      digitalWrite(MOTOR2_IN2, LOW);
      Serial.println("CH6 DOWN           : PUMP ON");
      break;
    default: // 丢信号 -> L298N 双低（失控保护）
      digitalWrite(MOTOR2_IN1, LOW);
      digitalWrite(MOTOR2_IN2, LOW);
      Serial.println("CH6 NO SIGNAL      : PUMP OFF");
      break;
  }
}

// -------------------- 初始化 --------------------
void setup() {
  Serial.begin(115200);

  // 接收机通道脚设为输入
  pinMode(CH3_PIN, INPUT);
  pinMode(CH6_PIN, INPUT);

  // 控制脚设为输出，并且【上电先全部拉低】防止意外启动
  pinMode(MOTOR1_IN1, OUTPUT);
  pinMode(MOTOR1_IN2, OUTPUT);
  pinMode(MOTOR2_IN1, OUTPUT);
  pinMode(MOTOR2_IN2, OUTPUT);
  motor1Stop();
  digitalWrite(MOTOR2_IN1, LOW);
  digitalWrite(MOTOR2_IN2, LOW);

  // RGB 初始化
  pixels.begin();
  pixels.setBrightness(80);
  setColor(0, 0, 0);   // 开机先灭灯

  Serial.println("RC Motor & Pump control ready");
}

// -------------------- 主循环 --------------------
void loop() {
  // 每隔 500ms 打印一次原始脉宽数据，方便排查硬件连接和信号问题
  static unsigned long lastPrintTime = 0;
  bool shouldPrint = false;
  if (millis() - lastPrintTime > 500) {
    shouldPrint = true;
    lastPrintTime = millis();
  }

  // ========== CH3: 摇杆控制减速电机 ==========
  // 测量 CH3 脉宽，超时时间设为 25ms (略大于一个完整 20ms 周期)
  unsigned long pw3 = pulseIn(CH3_PIN, HIGH, 25000UL);

  int s3;
  if (pw3 >= CH_PULSE_MIN) {
    // 收到有效脉冲，更新时间戳并按脉宽分类
    ch3LastGood = millis();
    if (pw3 < CH3_TH_LOW)       s3 = 1;
    else if (pw3 < CH3_TH_HIGH) s3 = 2;
    else                        s3 = 3;
  } else if (millis() - ch3LastGood > SIGNAL_TIMEOUT) {
    s3 = 0;   // 超过200ms无有效信号，确认丢信号
  } else {
    s3 = -1;  // 临时噪声，跳过不参与防抖
  }

  if (shouldPrint && pw3 != 0) {
    Serial.print("[DEBUG] CH3 Raw Pulse: ");
    Serial.print(pw3);
    Serial.print(" us -> State: ");
    Serial.println(s3);
  }

  // 防抖处理：s3 = -1 表示噪声，跳过不参与
  if (s3 >= 0) {
    if (s3 == ch3Candidate) ch3Same++;
    else { ch3Candidate = s3; ch3Same = 1; }

    if (ch3Same >= CONFIRM_COUNT && ch3State != ch3Candidate) {
      ch3State = ch3Candidate;
      applyCH3(ch3State);
    }
  }

  // ========== 延时错峰读取 ==========
  // 等待几毫秒，让下一次接收机信号到来，避免 CH3 和 CH6 的 pulseIn 互相错过高电平
  delay(5); 

  // ========== CH6: 两段开关控制水泵 ==========
  // 测量 CH6 脉宽
  unsigned long pw6 = pulseIn(CH6_PIN, HIGH, 25000UL);

  int s6;
  if (pw6 >= CH_PULSE_MIN) {
    ch6LastGood = millis();
    if (pw6 < CH6_TH) s6 = 1;   // ~1000us 上面 -> 关
    else              s6 = 2;   // ~2000us 下面 -> 开
  } else if (millis() - ch6LastGood > SIGNAL_TIMEOUT) {
    s6 = 0;   // 超时，确认丢信号
  } else {
    s6 = -1;  // 临时噪声，跳过
  }

  if (shouldPrint && pw6 != 0) {
    Serial.print("[DEBUG] CH6 Raw Pulse: ");
    Serial.print(pw6);
    Serial.print(" us -> State: ");
    Serial.println(s6);
    Serial.println("--------------------------------");
  }

  // 防抖处理：s6 = -1 表示噪声，跳过不参与
  if (s6 >= 0) {
    if (s6 == ch6Candidate) ch6Same++;
    else { ch6Candidate = s6; ch6Same = 1; }

    if (ch6Same >= CONFIRM_COUNT && ch6State != ch6Candidate) {
      ch6State = ch6Candidate;
      applyCH6(ch6State);
    }
  }
}