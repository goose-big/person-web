#include "keyboard_scanner.h"
#include "keyboard_config.h"

// 用于存储已注册的回调函数指针
static keyboard_event_callback_t event_callback = nullptr;
// 存储每个按键当前稳定的状态 (true: 按下, false: 释放)
static bool key_matrix[MATRIX_ROWS][MATRIX_COLS];

void keyboard_scanner_init() {
    // 初始化行引脚为输出模式
    for (int i = 0; i < MATRIX_ROWS; i++) {
        pinMode(rowPins[i], OUTPUT);
        digitalWrite(rowPins[i], LOW);
    }

    // 初始化列引脚为带下拉电阻的输入模式
    for (int i = 0; i < MATRIX_COLS; i++) {
        pinMode(colPins[i], INPUT_PULLDOWN);
    }
}

void keyboard_scanner_register_callback(keyboard_event_callback_t callback) {
    // 将传入的函数指针保存到静态变量中
    event_callback = callback;
}

void keyboard_scanner_task() {
    // 逐行扫描
    for (int r = 0; r < MATRIX_ROWS; r++) {
        // 将当前行设置为高电平
        digitalWrite(rowPins[r], HIGH);
        // 延时一小段时间以确保电平稳定
        delayMicroseconds(5);

        // 检查该行上的每一列
        for (int c = 0; c < MATRIX_COLS; c++) {
            // 读取列引脚的电平，高电平表示按键被按下
            bool pressed = digitalRead(colPins[c]) == HIGH;
            
            // (简单的消抖) 检查当前状态是否与上次记录的状态不同
            if (pressed != key_matrix[r][c]) {
                // 如果状态发生变化，更新记录的状态
                key_matrix[r][c] = pressed;
                // 如果已经注册了回调函数，就调用它
                if (event_callback) {
                    event_callback(r, c, pressed);
                }
            }
        }
        // 将当前行恢复为低电平，准备扫描下一行
        digitalWrite(rowPins[r], LOW);
    }
}
