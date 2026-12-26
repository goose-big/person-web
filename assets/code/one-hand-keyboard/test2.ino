/*
 * ESP32-S3 键盘 - 和弦打字测试
 *
 * 功能：
 *   1) 和弦输出到串口：按和弦拼出的音节，会通过串口输出。
 *   2) 单键打字：非和弦字母键、空格、数字、回车等直接输入（如果需要串口输出）。
 *   3) 模式切换：TAB 开启/关闭和弦；CAPS 切换和弦模式。
 */

#include "jianpan_pins.h"
#include "jianpan_keymap.h"
#include "jianpan_keyboard.h"
#include "jianpan_chord.h"
#include "jianpan_peripheral.h"
#include "USB.h"
#include "USBHIDKeyboard.h"
#include "USBHID.h"
// 补齐一个基础的 HID 鼠标（虽然不发数据，但有时候为了描述符完整性需要它）
#include "USBHIDMouse.h"
USBHIDMouse Mouse;
#include <Arduino.h>
#include <Adafruit_NeoPixel.h>

USBHIDKeyboard Keyboard;

// ==========================================
// 传输模式配置
// ==========================================
enum TransportMode {
    MODE_USB,
    MODE_BLE
};
static TransportMode currentMode = MODE_USB; // 默认为有线模式

// ==========================================
// WS2812 LED 配置
// ==========================================
#define LED_PIN 21
#define NUM_LEDS 42
Adafruit_NeoPixel strip(NUM_LEDS, LED_PIN, NEO_GRB + NEO_KHZ800);

void update_led_status() {
    strip.clear();
    
    // 获取当前模式对应的颜色
    uint32_t mode_color = (currentMode == MODE_USB) ? strip.Color(255, 0, 0) : strip.Color(0, 0, 255);

    // 蓝牙和有线模式对应的灯珠位置是 col1 和 col2 的所有键
    // 根据键位图布局，只有物理按键位置才有灯珠，NC 位置会被跳过
    int led_idx = 0;
    for (int r = 0; r < JP_ROW_NUM; r++) {
        for (int c = 0; c < JP_COL_NUM; c++) {
            // 如果该位置有物理按键，则对应一个灯珠
            if (jp_keymap_get_keycode(r, c) != KC_NO) {
                // COL1 (index 0) 和 COL2 (index 1)
                if (c == 0 || c == 1) {
                    strip.setPixelColor(led_idx, mode_color);
                }
                led_idx++;
            }
        }
    }
    
    strip.show();
}

#include "ble_hid.h"

// 切换传输模式
void set_transport_mode(TransportMode mode) {
    if (currentMode == mode) return;

    // 错峰点灯：切换模式前先关闭所有 LED，防止蓝牙启动瞬间电流过大导致 BROWNOUT
    strip.clear();
    strip.show();
    // 增加延时，让电源完全稳定下来，再开启蓝牙射频
    delay(200); 

    if (mode == MODE_BLE) {
        // 切换到蓝牙：停止 USB，启动蓝牙
        Serial.println(">>> 切换到蓝牙模式...");
        // 确保输出完日志
        Serial.flush();
        // USB.end(); // ESP32-S3 Arduino 核心中 USB.end() 可能会导致串口断开，如果用户正在用 CDC 串口，这会断开连接
        // 为了互斥，我们可以只在逻辑上停止发送 HID
        
        // 分配蓝牙所需的内存资源前，强制释放一些可能占用内存的资源
        // 因为 ESP32-S3 的 BLE 协议栈初始化需要占用较多内存
        ble_hid_init();
    } else {
        // 切换到有线：停止蓝牙，启动 USB
        Serial.println(">>> 切换到有线模式...");
        ble_hid_deinit();
        // USB.begin();
    }
    currentMode = mode;
    update_led_status();
}

/* ============================================================
 *  全局状态
 * ============================================================ */
static bool s_prev_pressed[JP_ROW_NUM][JP_COL_NUM];
uint8_t g_mouse_buttons = 0;

/* ============================================================
 * HID 上报任务
 * ============================================================ */
static void send_hid_reports()
{
    uint8_t modifier = 0;
    uint8_t keycodes[6] = {0};
    uint8_t key_idx = 0;

    uint8_t current_mouse_buttons = 0;
    bool any_key_pressed = false;

    // 遍历当前按下的所有键
    for (int r = 0; r < JP_ROW_NUM; r++) {
        for (int c = 0; c < JP_COL_NUM; c++) {
            if (s_prev_pressed[r][c]) {
                any_key_pressed = true;
                
                // 如果和弦开启，并且该键是和弦键，则过滤掉，不直接上报原始键值
                uint16_t chord_bit = jianpan_chord_rowcol_to_bit(r + 1, c + 1);
                if (jianpan_chord_is_enabled() && chord_bit != 0) {
                    continue; // 跳过此键，不放入 HID 数组中
                }

                uint16_t kc = jp_keymap_get_keycode(r, c);
                
                // 处理修饰键
                if (IS_MODIFIER_KEY(kc)) {
                    modifier |= MODIFIER_TO_BIT(kc);
                }
                // 处理鼠标按键
                else if (IS_MOUSE_KEY(kc)) {
                    if (kc == KC_MS_BTN1) current_mouse_buttons |= 0x01; // 左键
                    if (kc == KC_MS_BTN2) current_mouse_buttons |= 0x02; // 右键
                    if (kc == KC_MS_BTN3) current_mouse_buttons |= 0x04; // 中键
                    // 确保按键按下的标志被置位，触发 HID 报告发送
                    any_key_pressed = true;
                }
                // 处理普通键盘按键
                else if (kc != KC_NO && !IS_MODIFIER_KEY(kc) && !IS_MOUSE_KEY(kc)) {
                    // 对于特殊功能键 (如TAB, CAPS)，可以根据需要选择是否上报。
                    // 此处我们正常上报所有的标准 HID 键码
                    if (key_idx < 6) {
                        keycodes[key_idx++] = (uint8_t)(kc & 0xFF);
                    }
                }
            }
        }
    }

    // 上报键盘状态 (有按键按下，或者之前有按键现在全松开了)
    static bool was_pressed = false;
    // 当任意和弦键按下时，any_key_pressed 可能为 true 但 keycodes 是空的，依然可以上报空的 modifier 和 keycodes，以清空电脑上的按键状态
    if (any_key_pressed || was_pressed) {
        if (currentMode == MODE_USB) {
            KeyReport report = { modifier, 0, { keycodes[0], keycodes[1], keycodes[2], keycodes[3], keycodes[4], keycodes[5] } };
            Keyboard.sendReport(&report);
        } else {
            ble_hid_keyboard_report(modifier, keycodes);
        }
        was_pressed = any_key_pressed;
    }

    // 上报鼠标状态
    if (current_mouse_buttons != g_mouse_buttons) {
        g_mouse_buttons = current_mouse_buttons;
        if (currentMode == MODE_USB) {
            for(int i = 0; i < 3; i++) {
                uint8_t mask = 1 << i;
                if (g_mouse_buttons & mask) Mouse.press(mask);
                else Mouse.release(mask);
            }
        } else {
            ble_hid_mouse_report(g_mouse_buttons, 0, 0, 0);
        }
    }
}

// 将单个字符转换为对应的 HID keycode 并发送
static void send_char_over_hid(char c) {
    uint8_t keycode = 0;
    if (c >= 'a' && c <= 'z') {
        keycode = KC_A + (c - 'a');
    } else if (c >= 'A' && c <= 'Z') {
        keycode = KC_A + (c - 'A');
    } else if (c >= '1' && c <= '9') {
        keycode = KC_1 + (c - '1');
    } else if (c == '0') {
        keycode = KC_0;
    } else if (c == ' ') {
        keycode = KC_SPC;
    }

    if (keycode != 0) {
        if (currentMode == MODE_USB) {
            KeyReport press_report = { 0, 0, { keycode, 0, 0, 0, 0, 0 } };
            Keyboard.sendReport(&press_report);
            delay(10);
            KeyReport release_report = { 0, 0, { 0, 0, 0, 0, 0, 0 } };
            Keyboard.sendReport(&release_report);
            delay(10);
        } else {
            uint8_t kcs[6] = {keycode, 0, 0, 0, 0, 0};
            ble_hid_keyboard_report(0, kcs);
            delay(10);
            uint8_t empty_kcs[6] = {0};
            ble_hid_keyboard_report(0, empty_kcs);
            delay(10);
        }
    }
}

static void chord_cb(const char *pinyin, void *user_data)
{
    (void)user_data;
    if (pinyin && pinyin[0]) {
        Serial.print("[输出和弦] → ");
        Serial.println(pinyin);
        
        // 将和弦拼音逐字发送到电脑
        for (int i = 0; pinyin[i] != '\0'; i++) {
            send_char_over_hid(pinyin[i]);
            delay(15); // 给蓝牙协议栈一点缓冲时间
        }
        
        // 恢复当前实际按下的物理按键状态
        // send_hid_reports(); // 注释掉这行，防止拼音打完后又把还没松开的按键重新发一遍
    }
}

/* ============================================================
 *  键盘回调 —— 分发处理与硬件状态记录
 * ============================================================ */
static void keyboard_cb(jp_keyboard_report_t report, void *user_data)
{
    (void)user_data;
    bool state_changed = false;

    /* ── 1. 处理松开键 ── */
    for (uint32_t i = 0; i < report.key_release_num; i++) {
        uint8_t row = report.key_release_data[i].output_index;
        uint8_t col = report.key_release_data[i].input_index;
        s_prev_pressed[row][col] = false;
        state_changed = true;
        
        uint16_t kc = jp_keymap_get_keycode(row, col);
        Serial.printf("[Release] Row:%d Col:%d KC:0x%04X\n", row, col, kc);
        
        jianpan_chord_process_key(row + 1, col + 1, false);
    }

    /* ── 2. 检测新按下键 ── */
    for (uint32_t i = 0; i < report.key_pressed_num; i++) {
        uint8_t row = report.key_data[i].output_index;
        uint8_t col = report.key_data[i].input_index;

        if (!s_prev_pressed[row][col]) {
            s_prev_pressed[row][col] = true;
            state_changed = true;

            uint16_t kc = jp_keymap_get_keycode(row, col);
            Serial.printf("[Press] Row:%d Col:%d KC:0x%04X\n", row, col, kc);
            
            // 模式切换检测：FN + X
            if (kc == KC_X && s_prev_pressed[3][2]) { // 3,2 是物理矩阵中的 FN 键位置
                if (currentMode == MODE_USB) {
                    set_transport_mode(MODE_BLE);
                } else {
                    set_transport_mode(MODE_USB);
                }
                continue;
            }

            // TAB 键切换：开启/关闭和弦功能
            if (kc == KC_TAB) {
                bool is_en = jianpan_chord_is_enabled();
                jianpan_chord_enable(!is_en);
                Serial.print("\n>>> 和弦功能: ");
                Serial.println(!is_en ? "已开启 [ON]" : "已关闭 [OFF]");
                update_led_status();
                continue;
            }

            // CAPS 键切换：DIRECT / SEQUENTIAL 模式
            if (kc == KC_CAPS) {
                if (jianpan_chord_get_mode() == CHORD_MODE_SEQUENTIAL) {
                    jianpan_chord_set_mode(CHORD_MODE_DIRECT);
                    Serial.println("\n>>> 切换和弦模式: DIRECT");
                } else {
                    jianpan_chord_set_mode(CHORD_MODE_SEQUENTIAL);
                    Serial.println("\n>>> 切换和弦模式: SEQUENTIAL");
                }
                update_led_status();
                continue;
            }

            // 和弦功能启用时的特殊拦截
            uint16_t chord_bit = jianpan_chord_rowcol_to_bit(row + 1, col + 1);
            bool chord_en = jianpan_chord_is_enabled();

            if (chord_en && chord_bit != 0) {
                // 是和弦键，交给和弦库
                jianpan_chord_process_key(row + 1, col + 1, true);
            } else {
                // 如果是单键，强制结算缓冲区和弦拼音
                if (chord_en) {
                    jianpan_chord_tick(millis() + 10000);
                    jianpan_chord_process_key(row + 1, col + 1, true);
                }
            }
        }
    }

    // 若按键矩阵发生变化，统算按下的按键并上报蓝牙
    if (state_changed) {
        send_hid_reports();
    }
}

/* ============================================================
 *  setup
 * ============================================================ */
void setup()
{
    delay(100);
    Serial.begin(115200);
    delay(500);

    // 初始化 LED
    strip.begin();
    strip.setBrightness(20); // 降低默认亮度，防止初始电流过大
    strip.clear();
    strip.show();

    Serial.println();
    Serial.println("╔════════════════════════════════════════════╗");
    Serial.println("║  ESP32-S3 键盘测试 (USB Type-C HID 模式)   ║");
    Serial.println("╠════════════════════════════════════════════╣");
    Serial.println("║  USB HID 已启用，插上线即可打字            ║");
    Serial.println("╚════════════════════════════════════════════╝");
    Serial.println();

    // 键盘扫描初始化
    jianpan_keyboard_init();
    jianpan_keyboard_register_cb(keyboard_cb, NULL);

    // 和弦初始化
    jianpan_chord_init();
    jianpan_chord_register_cb(chord_cb, NULL);
    jianpan_chord_enable(true);
    jianpan_chord_set_mode(CHORD_MODE_SEQUENTIAL);

    // 外设初始化 (轨迹球、滚轮)
    jianpan_trackball_init();
    jianpan_encoder_init();

    // ======== USB HID 初始化 (对齐 s3 官方逻辑) ========
    
    // 1. 设置设备描述符信息 (在 begin 之前设置)
    USB.VID(0x303A); 
    USB.PID(0x8204); // 再次修改以强制 Windows 刷新 HID 缓存，识别键盘+鼠标复合设备
    USB.productName("ESP32-S3 MultiDevice");
    USB.manufacturerName("Espressif");
    USB.usbPower(100); 
    
    // 2. 先启动 USB 物理层
    USB.begin();

    // 3. 启动 HID 接口
    Keyboard.begin();
    Mouse.begin();

    // 给系统一点枚举时间
    delay(1000);
    
    Serial.begin(115200);
    Serial.println("USB HID (Keyboard/Mouse) Initialized");

    memset(s_prev_pressed, 0, sizeof(s_prev_pressed));

    // 更新初始灯光状态
    update_led_status();
}

/* ============================================================
 *  loop
 * ============================================================ */
void loop()
{
    jianpan_keyboard_task();

    // 1. 处理轨迹球移动
    int16_t dx, dy;
    jianpan_trackball_read(&dx, &dy);
    if (dx != 0 || dy != 0) {
        Serial.printf("Trackball: dx=%d, dy=%d\n", dx, dy);
        if (currentMode == MODE_USB) {
            Mouse.move(dx, dy, 0);
        } else {
            ble_hid_mouse_report(g_mouse_buttons, dx, dy, 0);
        }
    }

    // 2. 处理滚轮滚动
    int8_t scroll = jianpan_encoder_read();
    if (scroll != 0) {
        Serial.printf("Scroll: %d\n", scroll);
        if (currentMode == MODE_USB) {
            Mouse.move(0, 0, scroll);
        } else {
            ble_hid_mouse_report(g_mouse_buttons, 0, 0, scroll);
        }
    }

    // 3. 处理和弦超时自动补全
    jianpan_chord_tick(millis());

    delayMicroseconds(JP_TICKS_INTERVAL_US);
}
