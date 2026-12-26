#include <Arduino.h>
#include <string.h>

/*
  八足螃蟹遥控主机 - 固定周期广播版
  无线模块接 D0(RX) D1(TX) 硬件Serial
  帧格式：0xAB + 模式 + X左 + X右 + Y上 + Y下 + A + B + C + D + 0xFF
  Y轴顺序已按实测校准还原
  发送周期：50ms 一帧，无应答、无重发
  模式值：0=螃蟹行走  1=左蟹钳  2=右蟹钳
  K键：按下强制切回螃蟹行走模式
*/

// ========== 引脚与参数 ==========
#define JOY_X         A0
#define JOY_Y         A1
#define JOY_LEFT_TH   411
#define JOY_RIGHT_TH  611

#define K_IDX   0
#define A_IDX   1
#define B_IDX   2
#define C_IDX   3
#define D_IDX   4
#define E_IDX   5
#define F_IDX   6
const uint8_t keyPins[7] = {8, 2, 3, 4, 5, 6, 7};

// ========== 通信协议 ==========
#define FRAME_HEAD    0xAB
#define FRAME_TAIL    0xFF
#define FRAME_LEN     11
#define SEND_INTERVAL 50    // 固定发送间隔 50ms

#define MODE_CRAB   0
#define MODE_ARM_L  1
#define MODE_ARM_R  2

// ========== 全局变量 ==========
uint8_t currentMode = MODE_CRAB;

uint8_t keyNow[7], keyLast[7], keyPrev[7];
unsigned long keyTimer[7];

uint8_t txBuf[FRAME_LEN];
unsigned long lastSendTime = 0;

void setup() 
{
  for (int i = 0; i < 7; i++) 
  {
    pinMode(keyPins[i], INPUT_PULLUP);
    keyNow[i] = keyLast[i] = keyPrev[i] = HIGH;
  }
  Serial.begin(9600);
}

void loop() 
{
  unsigned long t = millis();
  keyScan(t);         // 按键消抖扫描
  modeSwitch();       // 模式切换逻辑
  memcpy(keyPrev, keyNow, 7);  // 保存本帧状态，供下帧边沿检测
  buildFrame();       // 组装最新状态帧

  // 固定 50ms 间隔发送一帧
  if (t - lastSendTime >= SEND_INTERVAL) 
  {
    Serial.write(txBuf, FRAME_LEN);
    lastSendTime = t;
  }
}

// ========== 非阻塞按键消抖 ==========
void keyScan(unsigned long t) 
{
  for (int i = 0; i < 7; i++) {
    uint8_t v = digitalRead(keyPins[i]);
    if (v != keyLast[i]) keyTimer[i] = t;
    if (t - keyTimer[i] > 20) keyNow[i] = v;
    keyLast[i] = v;
  }
}

// ========== 模式切换 ==========
void modeSwitch() {
  // K键：切回螃蟹模式（下降沿触发）
  if (keyNow[K_IDX] == LOW && keyPrev[K_IDX] == HIGH) 
  {
    currentMode = MODE_CRAB;
  }
  // F键：左钳模式切换
  if (keyNow[F_IDX] == LOW && keyPrev[F_IDX] == HIGH) 
  {
    currentMode = (currentMode == MODE_ARM_L) ? MODE_CRAB : MODE_ARM_L;
  }
  // E键：右钳模式切换
  if (keyNow[E_IDX] == LOW && keyPrev[E_IDX] == HIGH)
  {
    currentMode = (currentMode == MODE_ARM_R) ? MODE_CRAB : MODE_ARM_R;
  }
}

// ========== 组装状态帧（Y轴顺序按实测校准） ==========
void buildFrame() 
{
  txBuf[0] = FRAME_HEAD;
  txBuf[1] = currentMode;

  int x = analogRead(JOY_X);
  txBuf[2] = (x < JOY_LEFT_TH) ? 1 : 0;   // 字节2：X左
  txBuf[3] = (x > JOY_RIGHT_TH) ? 1 : 0;  // 字节3：X右

  int y = analogRead(JOY_Y);
  txBuf[4] = (y > JOY_RIGHT_TH) ? 1 : 0;  // 字节4：Y下（实测校准值）
  txBuf[5] = (y < JOY_LEFT_TH) ? 1 : 0;   // 字节5：Y上（实测校准值）

  txBuf[6] = (keyNow[A_IDX] == LOW) ? 1 : 0;
  txBuf[7] = (keyNow[B_IDX] == LOW) ? 1 : 0;
  txBuf[8] = (keyNow[C_IDX] == LOW) ? 1 : 0;
  txBuf[9] = (keyNow[D_IDX] == LOW) ? 1 : 0;
  txBuf[10] = FRAME_TAIL;
}