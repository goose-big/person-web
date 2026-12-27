#include "keyboard_config.h"
#include "keyboard_scanner.h"
#include "ble_keyboard.h"
#include "led_control.h"
#include "persistent_storage.h"

// 定义LED灯带的数据引脚
extern const int LED_PIN = 25;
// 定义LED灯带的灯珠数量
extern const int NUM_LEDS = 14;

/**
 * @brief 键盘事件回调函数
 * @param row 按键所在的行
 * @param col 按键所在的列
 * @param pressed 按键是否被按下 (true: 按下, false: 释放)
 * 
 * 这是按键扫描器的核心回调，所有按键事件都会在这里处理。
 */
void keyboard_event_callback(int row, int col, bool pressed) {
    // 控制LED灯的亮灭，与按键状态同步
    led_control_set_key_led(row, col, pressed);

    if (pressed) {
        // 从键位表中获取当前按键对应的功能
        KeyAction action = keymap[row][col];
        // 如果该按键被定义了功能 (keycode不为0或包含修饰键)
        if (action.keycode != 0 || action.modifier != 0) {
            // 通过蓝牙发送完整的按键动作 (包含修饰键和主键)
            ble_keyboard_send(action);
        }
    } else {
        // 当任何一个按键被释放时，发送一个空的报告来释放所有按键
        // 这是为了确保正确处理组合键的释放
        ble_release_keys();
    }
}

/**
 * @brief 程序入口和初始化
 */
void setup() {
    // 启动串口，用于调试输出
    Serial.begin(115200);
    // 给串口一点时间准备好
    delay(2000); 
    Serial.println("Initializing keyboard...");

    // 初始化持久化存储 (EEPROM)
    Serial.println("1. Init Storage...");
    storage_init();
    // 从EEPROM加载之前保存的键位表
    storage_load_keymap((void*)keymap, sizeof(keymap));

    // 初始化LED灯光控制
    Serial.println("2. Init LED...");
    led_control_init();
    // 开机灯带自检：整条点亮 -> 逐颗点名 -> 红绿蓝切换
    Serial.println("   LED self test...");
    led_control_self_test();
    
    // 初始化键盘矩阵扫描器
    Serial.println("3. Init Scanner...");
    keyboard_scanner_init();
    // 注册按键事件的回调函数
    keyboard_scanner_register_callback(keyboard_event_callback);
    
    // 初始化蓝牙键盘服务
    Serial.println("4. Init BLE...");
    ble_keyboard_init();

    Serial.println("Keyboard initialized.");
}

/**
 * @brief 主循环
 */
void loop() {
    // 周期性地执行键盘扫描任务
    keyboard_scanner_task();
}
