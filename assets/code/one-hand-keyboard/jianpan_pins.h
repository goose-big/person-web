/*
 * ESP32-S3 键盘库 - 引脚定义
 * 4 行 × 12 列 = 42 键键盘
 * 行 GPIO 作为输出（逐行扫描），列 GPIO 作为输入
 */

#pragma once

#ifdef __cplusplus
extern "C" {
#endif

/* ============================================================
 *  键盘矩阵 GPIO
 *  5 行 × 12 列 (逻辑 Row 1,2,3,4,6)
 * ============================================================ */
#define JP_ROW_NUM  5
#define JP_COL_NUM  12

/* 行 GPIO（输出） */
#define JP_ROW_IO_0  10    /* ROW1 */
#define JP_ROW_IO_1  11    /* ROW2 */
#define JP_ROW_IO_2  12    /* ROW3 */
#define JP_ROW_IO_3  13    /* ROW4 */
#define JP_ROW_IO_4   5    /* ROW6 */

/* 列 GPIO（输入） */
#define JP_COL_IO_1   15   /* COL1  */
#define JP_COL_IO_2   16   /* COL2  */
#define JP_COL_IO_3   17   /* COL3  */
#define JP_COL_IO_4    1   /* COL4  */
#define JP_COL_IO_5    2   /* COL5  */
#define JP_COL_IO_6   41   /* COL6  */
#define JP_COL_IO_7   40   /* COL7  */
#define JP_COL_IO_8   38   /* COL8  */
#define JP_COL_IO_9    3   /* COL9  */
#define JP_COL_IO_10   46   /* COL10 */
#define JP_COL_IO_11   9   /* COL11 */
#define JP_COL_IO_12  14   /* COL12 */

#define JP_OUTPUT_IOS  {JP_ROW_IO_0, JP_ROW_IO_1, JP_ROW_IO_2, JP_ROW_IO_3, JP_ROW_IO_4}
#define JP_INPUT_IOS   {JP_COL_IO_1,  JP_COL_IO_2,  JP_COL_IO_3,  JP_COL_IO_4,  \
                        JP_COL_IO_5,  JP_COL_IO_6,  JP_COL_IO_7,  JP_COL_IO_8,  \
                        JP_COL_IO_9,  JP_COL_IO_10, JP_COL_IO_11, JP_COL_IO_12}

/* 触发电平：1 = 高电平有效，0 = 低电平有效 */
#define JP_ACTIVE_LEVEL       1
/* 扫描间隔（微秒），保证 1K+ 回报率 */
#define JP_TICKS_INTERVAL_US  1000
/* 消抖 tick 数 */
#define JP_DEBOUNCE_TICKS     3

/* ============================================================
 *  WS2812 RGB LED
 *  4 行灯条：12 + 11 + 10 + 9 = 42 颗
 * ============================================================ */
#define JP_WS2812_DATA_IO   21   /* 数据 GPIO */
#define JP_WS2812_LED_NUM   42   /* LED 总数（4行：12+11+10+9） */
/* 注：本硬件 WS2812 无独立电源控制引脚，直接供电 */

/* ============================================================
 *  鼠标传感器（ADNS9800 光学传感器）
 * ============================================================ */
#define JP_MOUSE_SPI_SCK_IO   37
#define JP_MOUSE_SPI_MISO_IO  36
#define JP_MOUSE_SPI_MOSI_IO  35
#define JP_MOUSE_CS_IO         8
#define JP_MOUSE_MOTION_IO    18

/* ============================================================
 *  鼠标滚轮编码器
 * ============================================================ */
#define JP_ENCODER_A_IO  7
#define JP_ENCODER_B_IO  6

/* ============================================================
 *  USB
 * ============================================================ */
#define JP_USB_DM_IO  19
#define JP_USB_DP_IO  20

/* ============================================================
 *  方向键 (已集成到矩阵 Row 6)
 * ============================================================ */
// row6: 上-col7, 左-col6, 右-col5, 下-col4, 滚轮按键-col1

#ifdef __cplusplus
}
#endif