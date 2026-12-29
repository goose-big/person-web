/*
 * KirigamiConfig.h —— 全局配置（网络 / 采样参数）
 * 说明：硬件引脚定义统一放在主程序 ESP32_Kirigami_Acquisition.ino 的最上方。
 */
#ifndef KIRIGAMI_CONFIG_H
#define KIRIGAMI_CONFIG_H

#include <Arduino.h>

// ============ 网络配置 ============
static const char*    AP_SSID   = "ESP32-Kirigami"; // 热点名称
static const char*    AP_PASS   = "12345678";       // 热点密码(至少 8 位)
static const uint16_t TCP_PORT  = 8080;             // 与电脑端一致

// ============ 采样配置 ============
static const uint32_t SAMPLE_RATE_HZ    = 1000; // PVDF 目标采样率 1kHz
static const uint16_t FLUSH_INTERVAL_MS = 20;   // 每 20ms 打包发送一次
static const uint8_t  HX711_GAIN_PULSES = 1;    // 通道A 增益128

#endif // KIRIGAMI_CONFIG_H
