#include "led_control.h"
#include "keyboard_config.h"
#include <Arduino.h>
#include <Adafruit_NeoPixel.h>

// 从主文件获取LED的引脚和数量定义
extern const int LED_PIN;
extern const int NUM_LEDS;

// 创建一个指向 Adafruit_NeoPixel 实例的指针
static Adafruit_NeoPixel* strip = nullptr;

// 物理位置 -> 灯带序号 的固定映射表。
// 关键：灯序号只看按键的物理位置，跟键位表里"改成了什么键/是否为空"完全无关。
// 按一行一行数过去：第一行 0~4、第二行 5~9、第三行 10~13，空位用 -1 表示。
// 如果你的灯带是别的接线顺序，直接改这张表即可。
static const int ledIndexMap[MATRIX_ROWS][MATRIX_COLS] = {
    { 0,  1,  2,  3,  4 },
    { 5,  6,  7,  8,  9 },
    { 10, 11, 12, 13, -1 }
};

void led_control_init() {
    // 在这里动态创建实例，确保在使用前变量已经被初始化
    if (strip == nullptr) {
        strip = new Adafruit_NeoPixel(NUM_LEDS, LED_PIN, NEO_GRB + NEO_KHZ800);
    }
    // 初始化灯带
    strip->begin();
    // 设置一个合适的亮度 (0-255)
    strip->setBrightness(50);
    // 关闭所有灯，并更新显示
    strip->clear();
    strip->show();
}

void led_control_self_test() {
    if (strip == nullptr) return;

    strip->setBrightness(100);

    // 第一步：整条全部点亮白色。数一数到底有几颗灯珠亮，
    // 如果只有前面一段亮，说明是供电/数据线电平问题（后面的灯吃不到数据）。
    for (int i = 0; i < NUM_LEDS; i++) strip->setPixelColor(i, strip->Color(255, 255, 255));
    strip->show();
    delay(1000);

    // 第二步：从第 0 颗开始逐颗点亮红色（只有当前这颗红，其余全灭），
    // 用来确认灯珠的物理顺序、以及有没有坏灯 / 焊虚的灯。
    for (int i = 0; i < NUM_LEDS; i++) {
        strip->clear();
        strip->setPixelColor(i, strip->Color(255, 0, 0));
        strip->show();
        delay(300);
    }

    // 第三步：整条依次显示 红 -> 绿 -> 蓝，
    // 观察实际颜色对不对：如果"红"看起来像别的颜色，就是颜色顺序(RGB/GRB)不对。
    const uint32_t colors[3] = {
        strip->Color(255, 0, 0),
        strip->Color(0, 255, 0),
        strip->Color(0, 0, 255)
    };
    for (int c = 0; c < 3; c++) {
        for (int i = 0; i < NUM_LEDS; i++) strip->setPixelColor(i, colors[c]);
        strip->show();
        delay(1000);
    }

    // 收尾：全灭，恢复正常亮度
    strip->clear();
    strip->show();
    strip->setBrightness(50);
}

void led_control_set_key_led(int row, int col, bool on) {
    if (strip == nullptr) return;
    // 越界保护
    if (row < 0 || row >= MATRIX_ROWS || col < 0 || col >= MATRIX_COLS) return;

    // 获取该物理位置对应的固定灯序号
    int led_index = ledIndexMap[row][col];
    // 序号有效才操作
    if (led_index >= 0 && led_index < NUM_LEDS) {
        if (on) {
            // 按下时设置为蓝色
            strip->setPixelColor(led_index, strip->Color(0, 0, 255));
        } else {
            // 释放时关闭
            strip->setPixelColor(led_index, 0);
        }
        // 更新灯带显示
        strip->show();
    }
}
