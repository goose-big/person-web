/*
 * ESP32-S3 键盘库 - 按键矩阵扫描实现
 * Arduino 版本，参考 s3 keyboard_button 组件
 */

#include "jianpan_keyboard.h"
#include "jianpan_pins.h"
#include "jianpan_keymap.h"

#include <Arduino.h>
#include <string.h>

static const int s_row_gpios[JP_ROW_NUM] = JP_OUTPUT_IOS;
static const int s_col_gpios[JP_COL_NUM] = JP_INPUT_IOS;

/* 当前稳定状态 */
static bool s_key_state[JP_ROW_NUM][JP_COL_NUM] = {0};
/* 状态变化追踪（移至全局，便于初始化屏蔽上电幽灵按键） */
static bool s_last_state[JP_ROW_NUM][JP_COL_NUM] = {0};
/* 消抖计数器：连续相同采样次数 */
static uint8_t s_debounce_cnt[JP_ROW_NUM][JP_COL_NUM] = {0};
/* 原始采样缓冲 */
static bool s_raw_state[JP_ROW_NUM][JP_COL_NUM] = {0};

static jp_keyboard_cb_t s_cb = NULL;
static void *s_user_data = NULL;

/* 回调报告用缓冲 */
static jp_key_data_t s_pressed_buf[JP_ROW_NUM * JP_COL_NUM];
static jp_key_data_t s_released_buf[JP_ROW_NUM * JP_COL_NUM];

/* 提前声明 scan_matrix 函数 */
static void scan_matrix(bool raw[JP_ROW_NUM][JP_COL_NUM]);

int jianpan_keyboard_init(void)
{
    for (int i = 0; i < JP_ROW_NUM; i++) {
        pinMode(s_row_gpios[i], OUTPUT);
        digitalWrite(s_row_gpios[i], LOW);
    }
    for (int i = 0; i < JP_COL_NUM; i++) {
        pinMode(s_col_gpios[i], INPUT_PULLDOWN);
    }
    
    // 预扫描，过滤上电初期的寄生电容干扰及幽灵按键
    // 强制扫描多次以达到稳定消抖状态，并将初始状态记录为"已按过"
    for (int k = 0; k < JP_DEBOUNCE_TICKS + 2; k++) {
        scan_matrix(s_raw_state);
        for (int r = 0; r < JP_ROW_NUM; r++) {
            for (int c = 0; c < JP_COL_NUM; c++) {
                s_key_state[r][c] = s_raw_state[r][c];
                s_last_state[r][c] = s_raw_state[r][c];
            }
        }
        delay(2);
    }
    return 0;
}

void jianpan_keyboard_register_cb(jp_keyboard_cb_t cb, void *user_data)
{
    s_cb = cb;
    s_user_data = user_data;
}

static void scan_matrix(bool raw[JP_ROW_NUM][JP_COL_NUM])
{
    for (int r = 0; r < JP_ROW_NUM; r++) {
        // 先把所有行拉低，消除上一行的残余电荷，防止寄生电容导致相邻行串扰
        for (int i = 0; i < JP_ROW_NUM; i++) {
            digitalWrite(s_row_gpios[i], LOW);
        }
        delayMicroseconds(10);
        
        // 再拉高当前需要扫描的行
        digitalWrite(s_row_gpios[r], HIGH);
        // 增加延时，让电平充分稳定，克服引脚走线寄生电容，避免幽灵按键
        delayMicroseconds(50);
        
        for (int c = 0; c < JP_COL_NUM; c++) {
            raw[r][c] = (digitalRead(s_col_gpios[c]) == HIGH);
        }
    }
    // 扫描结束，全部拉低
    for (int i = 0; i < JP_ROW_NUM; i++) {
        digitalWrite(s_row_gpios[i], LOW);
    }
}

void jianpan_keyboard_task(void)
{
    scan_matrix(s_raw_state);

    /* 消抖：与稳定状态比较，连续 JP_DEBOUNCE_TICKS 次相同才更新 */
    for (int r = 0; r < JP_ROW_NUM; r++) {
        for (int c = 0; c < JP_COL_NUM; c++) {
            bool raw = s_raw_state[r][c];
            if (raw == s_key_state[r][c]) {
                s_debounce_cnt[r][c] = 0;
            } else {
                s_debounce_cnt[r][c]++;
                if (s_debounce_cnt[r][c] >= JP_DEBOUNCE_TICKS) {
                    s_key_state[r][c] = raw;
                    s_debounce_cnt[r][c] = 0;
                }
            }
        }
    }

    /* 收集当前按下的所有键 */
    uint32_t pressed_num = 0;
    for (int r = 0; r < JP_ROW_NUM; r++) {
        for (int c = 0; c < JP_COL_NUM; c++) {
            if (s_key_state[r][c]) {
                s_pressed_buf[pressed_num].output_index = r;
                s_pressed_buf[pressed_num].input_index = c;
                pressed_num++;
            }
        }
    }

    uint32_t released_num = 0;
    int change_num = 0;

    for (int r = 0; r < JP_ROW_NUM; r++) {
        for (int c = 0; c < JP_COL_NUM; c++) {
            if (s_key_state[r][c] != s_last_state[r][c]) {
                change_num++;
                if (!s_key_state[r][c]) {
                    s_released_buf[released_num].output_index = r;
                    s_released_buf[released_num].input_index = c;
                    released_num++;
                }
                s_last_state[r][c] = s_key_state[r][c];
            }
        }
    }

    if (change_num > 0 && s_cb) {
        jp_keyboard_report_t report = {
            .key_change_num     = change_num,
            .key_pressed_num    = pressed_num,
            .key_release_num    = released_num,
            .key_data           = s_pressed_buf,
            .key_release_data   = s_released_buf,
        };
        s_cb(report, s_user_data);
    }
}