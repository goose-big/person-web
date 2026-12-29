/*
 * Kirigami 柔性传感贴片 —— ESP32 数据采集主程序
 * ------------------------------------------------------------
 * 硬件链路：
 *   PVDF 薄膜 -> 高输入阻抗电荷放大器 -> 硬件抗混叠 RC 滤波 -> ESP32 ADC(GPIO34)
 *   HX711 静态压力模块(DOUT/SCK) -> ESP32 数字引脚
 *
 * 网络架构：ESP32 开 WiFi 热点(AP)，TCP Server 监听 8080，电脑端直连接收。
 * 数据协议：包头 #fs,<采样率>，数据行 序号,pvdf,hx711
 *
 * 各模块已封装为独立库文件(src/)：
 *   HX711Driver.*    —— HX711 非阻塞驱动
 *   DataProtocol.*   —— 协议格式化
 *   TcpStreamServer.*—— WiFi AP + TCP 推流
 *   KirigamiConfig.h —— 网络/采样配置
 */

// ============================================================
// 引脚定义（统一放在文件最上方，便于接线核对）
// ============================================================
#define PIN_PVDF_ADC      34   // PVDF 电荷放大器输出 -> ADC1 输入(仅输入脚)
#define PIN_HX711_DOUT    32   // HX711 DOUT(数据输出) -> ESP32 输入
#define PIN_HX711_SCK     33   // HX711 SCK(时钟)      -> ESP32 输出

#include "KirigamiConfig.h"
#include "HX711Driver.h"
#include "DataProtocol.h"
#include "TcpStreamServer.h"

// ============================================================
// 全局对象与运行时状态
// ============================================================
HX711Driver     hx(PIN_HX711_DOUT, PIN_HX711_SCK, HX711_GAIN_PULSES);
TcpStreamServer server(TCP_PORT, SAMPLE_RATE_HZ);

static const uint32_t SAMPLE_PERIOD_US = 1000000UL / SAMPLE_RATE_HZ;

uint32_t seq          = 0;   // 采样序号
uint32_t lastSampleUs = 0;   // 上次采样时刻(micros)
uint32_t lastFlushMs  = 0;   // 上次发送时刻(millis)

// ============================================================
// 初始化
// ============================================================
void setup() {
  Serial.begin(115200);

  // ADC：12 位分辨率，11dB 衰减 -> 量程约 0~3.3V
  analogReadResolution(12);
  analogSetPinAttenuation(PIN_PVDF_ADC, ADC_11db);

  hx.begin();
  server.begin(AP_SSID, AP_PASS);

  Serial.printf("[AP] SSID: %s  密码: %s\n", AP_SSID, AP_PASS);
  Serial.printf("[TCP] 连接地址: %s:%u\n", server.ip().toString().c_str(), TCP_PORT);
  Serial.printf("[SAM] 采样率: %lu Hz\n", (unsigned long)SAMPLE_RATE_HZ);

  lastSampleUs = micros();
  lastFlushMs  = millis();
}

// ============================================================
// 主循环
// ============================================================
void loop() {
  server.ensureClient(); // 等待/维护电脑端连接
  hx.poll();             // 非阻塞刷新 HX711 最近一次数值

  uint32_t now = micros();
  if ((uint32_t)(now - lastSampleUs) >= SAMPLE_PERIOD_US) {
    lastSampleUs += SAMPLE_PERIOD_US;
    // 若因偶发阻塞导致严重落后，重置基准，避免"追赶式"突发
    if ((uint32_t)(now - lastSampleUs) > SAMPLE_PERIOD_US * 4) lastSampleUs = now;

    int    pvdf = analogRead(PIN_PVDF_ADC);
    char   line[40];
    size_t n = DataProtocol::format(line, sizeof(line), seq++, pvdf, hx.value());
    server.push(line, n);
  }

  // 定时批量发送，兼顾实时性与网络效率
  uint32_t nowMs = millis();
  if (nowMs - lastFlushMs >= FLUSH_INTERVAL_MS) {
    lastFlushMs = nowMs;
    server.flush();
  }
}
