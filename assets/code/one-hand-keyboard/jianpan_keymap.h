/*
 * ESP32-S3 键盘库 - 键位映射表
 * 42 键布局（4 行 × 12 列，部分位置无按键）
 * 仅一层：标准输入层
 * Shift 切换标点符号由 USB HID 协议自动处理
 *   例如：Shift+1 → !，Shift+, → <，Shift+; → :
 */

#pragma once

#include <stdint.h>
#include "jianpan_pins.h"

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================
 *  HID 键码定义（USB HID Usage Table 标准值）
 * ============================================================ */
#define KC_NO      0x0000   /* 无按键 */

/* 字母 A-Z */
#define KC_A       0x0004
#define KC_B       0x0005
#define KC_C       0x0006
#define KC_D       0x0007
#define KC_E       0x0008
#define KC_F       0x0009
#define KC_G       0x000A
#define KC_H       0x000B
#define KC_I       0x000C
#define KC_J       0x000D
#define KC_K       0x000E
#define KC_L       0x000F
#define KC_M       0x0010
#define KC_N       0x0011
#define KC_O       0x0012
#define KC_P       0x0013
#define KC_Q       0x0014
#define KC_R       0x0015
#define KC_S       0x0016
#define KC_T       0x0017
#define KC_U       0x0018
#define KC_V       0x0019
#define KC_W       0x001A
#define KC_X       0x001B
#define KC_Y       0x001C
#define KC_Z       0x001D

/* 数字 0-9（Shift 时对应 !@#$%^&*()） */
#define KC_1       0x001E   /* Shift → ! */
#define KC_2       0x001F   /* Shift → @ */
#define KC_3       0x0020   /* Shift → # */
#define KC_4       0x0021   /* Shift → $ */
#define KC_5       0x0022   /* Shift → % */
#define KC_6       0x0023   /* Shift → ^ */
#define KC_7       0x0024   /* Shift → & */
#define KC_8       0x0025   /* Shift → * */
#define KC_9       0x0026   /* Shift → ( */
#define KC_0       0x0027   /* Shift → ) */

/* 控制键 */
#define KC_ENTER   0x0028
#define KC_ESC     0x0029
#define KC_BSPC    0x002A
#define KC_TAB     0x002B
#define KC_SPC     0x002C

/* 标点符号（Shift 时切换为对应符号） */
#define KC_MINS    0x002D   /* -    Shift → _ */
#define KC_EQL     0x002E   /* =    Shift → + */
#define KC_LBRC    0x002F   /* [    Shift → { */
#define KC_RBRC    0x0030   /* ]    Shift → } */
#define KC_BSLS    0x0031   /* \    Shift → | */
#define KC_SCLN    0x0033   /* ;    Shift → : */
#define KC_QUOT    0x0034   /* '    Shift → " */
#define KC_GRV     0x0035   /* `    Shift → ~ */
#define KC_COMM    0x0036   /* ,    Shift → < */
#define KC_DOT     0x0037   /* .    Shift → > */
#define KC_SLSH    0x0038   /* /    Shift → ? */

/* 功能键 */
#define KC_CAPS    0x0039
#define KC_FN      0x00FF   /* 自定义 FN 键 */
#define KC_F1      0x003A
#define KC_F2      0x003B
#define KC_F3      0x003C
#define KC_F4      0x003D
#define KC_F5      0x003E
#define KC_F6      0x003F
#define KC_F7      0x0040
#define KC_F8      0x0041
#define KC_F9      0x0042
#define KC_F10     0x0043
#define KC_F11     0x0044
#define KC_F12     0x0045

/* 光标键 */
#define KC_INS     0x0049
#define KC_HOME    0x004A
#define KC_PGUP    0x004B
#define KC_DEL     0x004C
#define KC_END     0x004D
#define KC_PGDN    0x004E
#define KC_RIGHT   0x004F
#define KC_LEFT    0x0050
#define KC_DOWN    0x0051
#define KC_UP      0x0052

/* 修饰键 */
#define KC_LCTL    0x00E0
#define KC_LSFT    0x00E1
#define KC_LALT    0x00E2
#define KC_LGUI    0x00E3
#define KC_RCTL    0x00E4
#define KC_RSFT    0x00E5
#define KC_RALT    0x00E6
#define KC_RGUI    0x00E7

/* 鼠标按键（HID 鼠标报告按钮位） */
#define KC_MS_BTN1 0x00D1   /* 鼠标左键 */
#define KC_MS_BTN2 0x00D2   /* 鼠标右键 */
#define KC_MS_BTN3 0x00D3   /* 鼠标中键 (滚轮按键) */

/* 修饰键范围检测 */
#define IS_MODIFIER_KEY(kc)   ((kc) >= KC_LCTL && (kc) <= KC_RGUI)
#define MODIFIER_TO_BIT(kc)   (1 << ((kc) - KC_LCTL))

/* 鼠标按键范围检测 */
#define IS_MOUSE_KEY(kc)      ((kc) >= KC_MS_BTN1 && (kc) <= KC_MS_BTN3)

/* ============================================================
 *  键位映射表 [行][列]
 *  4 行 × 12 列 = 42 键（含 NC 空位）
 *  无物理按键的位置填 KC_NO
 * ============================================================
 *
 *  布局图（ROW/COL 从 1 开始）：
 *          COL1  COL2  COL3  COL4  COL5  COL6  COL7  COL8  COL9  COL10 COL11 COL12
 *  ROW1:  esc    1     2     3     4     5     6     7     8     9     0    del
 *  ROW2:  tab  caps   A     N     I     G     D     -     =     /     —    back
 *  ROW3:  shi   ctl   O     E     U     —     W     Z     ,     .     —    ent
 *  ROW4: 左击  右击   fn    win    —    alt    B     X     ;     —    spc    —
 *           ↑COL3=fn(KC_NO)  ↑COL5=NC   ↑COL6=NC              ↑COL10=NC ↑COL12=NC
 *                                          ↑COL11=NC
 */
static const uint16_t jp_keymap[JP_ROW_NUM][JP_COL_NUM] = {
    /* Row 0 (ROW1): COL1~12, 12键 */
    {KC_ESC,  KC_1,    KC_2,    KC_3,    KC_4,    KC_5,
     KC_6,    KC_7,    KC_8,    KC_9,    KC_0,    KC_DEL},

    /* Row 1 (ROW2): COL1~10,COL12, 11键 (COL11=NC) */
    {KC_TAB,  KC_CAPS, KC_A,    KC_N,    KC_I,    KC_G,
     KC_D,    KC_MINS, KC_EQL,  KC_SLSH, KC_NO,   KC_BSPC},

    /* Row 2 (ROW3): COL1~5,COL7~10,COL12, 10键 (COL6/COL11=NC) */
    {KC_LSFT, KC_LCTL, KC_O,    KC_E,    KC_U,    KC_NO,
     KC_W,    KC_Z,    KC_COMM, KC_DOT,  KC_NO,   KC_ENTER},

    /* Row 3 (ROW4): COL1~4,COL6~9,COL11, 9键 (COL5/COL10/COL12=NC) */
    {KC_MS_BTN1, KC_MS_BTN2, KC_FN, KC_LGUI, KC_NO, KC_LALT,
     KC_B,    KC_X,    KC_SCLN, KC_NO,   KC_SPC, KC_NO},

    /* Row 4 (ROW6): COL1(滚轮按键), COL4(右), COL5(下), COL6(左), COL7(上) */
    {KC_MS_BTN3, KC_NO, KC_NO, KC_RIGHT, KC_DOWN, KC_LEFT,
     KC_UP,   KC_NO,   KC_NO,   KC_NO,   KC_NO,   KC_NO},
};

/* 获取按键对应键码 */
static inline uint16_t jp_keymap_get_keycode(uint8_t row, uint8_t col)
{
    if (row >= JP_ROW_NUM || col >= JP_COL_NUM) {
        return KC_NO;
    }
    return jp_keymap[row][col];
}

/* 键码转可读名称 */
static inline const char *jp_keymap_keycode_to_name(uint16_t kc)
{
    switch (kc) {
    case KC_ESC:     return "ESC";
    case KC_1:       return "1";
    case KC_2:       return "2";
    case KC_3:       return "3";
    case KC_4:       return "4";
    case KC_5:       return "5";
    case KC_6:       return "6";
    case KC_7:       return "7";
    case KC_8:       return "8";
    case KC_9:       return "9";
    case KC_0:       return "0";
    case KC_DEL:     return "DEL";
    case KC_TAB:     return "TAB";
    case KC_CAPS:    return "CAPS";
    case KC_A:       return "A";
    case KC_N:       return "N";
    case KC_I:       return "I";
    case KC_G:       return "G";
    case KC_D:       return "D";
    case KC_MINS:    return "-";
    case KC_EQL:     return "=";
    case KC_SLSH:    return "/";
    case KC_BSPC:    return "BACK";
    case KC_LSFT:    return "SHIFT";
    case KC_LCTL:    return "CTRL";
    case KC_O:       return "O";
    case KC_E:       return "E";
    case KC_U:       return "U";
    case KC_W:       return "W";
    case KC_Z:       return "Z";
    case KC_COMM:    return ",";
    case KC_DOT:     return ".";
    case KC_ENTER:   return "ENTER";
    case KC_MS_BTN1: return "MOUSE_L";
    case KC_MS_BTN2: return "MOUSE_R";
    case KC_MS_BTN3: return "MOUSE_M";
    case KC_LGUI:    return "WIN";
    case KC_LALT:    return "ALT";
    case KC_B:       return "B";
    case KC_X:       return "X";
    case KC_FN:      return "FN";
    case KC_SCLN:    return ";";
    case KC_SPC:     return "SPACE";
    default:         return "?";
    }
}

#ifdef __cplusplus
}
#endif