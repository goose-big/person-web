#include "led_control.h"
#include "keyboard_config.h"
#include <Adafruit_NeoPixel.h>

// 从主文件获取LED的引脚和数量定义
extern const int LED_PIN;
extern const int NUM_LEDS;

// 创建一个指向 Adafruit_NeoPixel 实例的指针
static Adafruit_NeoPixel* strip = nullptr;

/**
 * @brief 将按键的行列坐标转换为它在灯带上的线性索引
 * @param row 按键的行号
 * @param col 按键的列号
 * @return 计算出的LED索引；如果该位置没有按键，则返回-1
 */
static int get_led_index(int row, int col) {
    // 如果键位表定义该位置为空，则它没有对应的LED
    if (keymap[row][col].keycode == 0 && keymap[row][col].modifier == 0) {
        return -1;
    }
    int index = 0;
    // 遍历键位表来计算索引
    for (int r = 0; r < MATRIX_ROWS; r++) {
        for (int c = 0; c < MATRIX_COLS; c++) {
            // 如果找到了我们目标按键的位置
            if (r == row && c == col) {
                return index;
            }
            // 如果当前位置不是一个空按键，则索引加一
            if (keymap[r][c].keycode != 0 || keymap[r][c].modifier != 0) {
                index++;
            }
        }
    }
    return -1;
}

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

void led_control_set_key_led(int row, int col, bool on) {
    if (strip == nullptr) return;
    
    // 获取该按键对应的LED索引
    int led_index = get_led_index(row, col);
    // 如果索引有效
    if (led_index != -1) {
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
