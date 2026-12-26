#include "OLED.h"
#include "OLED_Font.h"
#include <Wire.h>

/* ========== I2C 引脚与地址 ========== */
/* Arduino Uno: SDA = A4, SCL = A5 */
/* ESP32: SDA = GPIO21, SCL = GPIO22 (默认) */
#define OLED_ADDR  0x3C   // 7位I2C地址 (0x78 >> 1)

/* ========== I2C 底层通信 ========== */

static void OLED_WriteCommand(uint8_t Command)
{
    Wire.beginTransmission(OLED_ADDR);
    Wire.write(0x00);        // 控制字节: 写命令
    Wire.write(Command);
    Wire.endTransmission();
}

static void OLED_WriteData(uint8_t Data)
{
    Wire.beginTransmission(OLED_ADDR);
    Wire.write(0x40);        // 控制字节: 写数据
    Wire.write(Data);
    Wire.endTransmission();
}

/* ========== 光标设置 ========== */

static void OLED_SetCursor(uint8_t Y, uint8_t X)
{
    OLED_WriteCommand(0xB0 | Y);                     // 设置页地址 (Y位置, 0~7)
    OLED_WriteCommand(0x10 | ((X & 0xF0) >> 4));     // 设置列地址高4位
    OLED_WriteCommand(0x00 | (X & 0x0F));            // 设置列地址低4位
}

/* ========== 公开函数 ========== */

/**
  * @brief  OLED清屏
  */
void OLED_Clear(void)
{
    uint8_t i, j;
    for (j = 0; j < 8; j++)
    {
        OLED_SetCursor(j, 0);
        for (i = 0; i < 128; i++)
        {
            OLED_WriteData(0x00);
        }
    }
}

/**
  * @brief  OLED显示一个字符 (8x16字体)
  * @param  Line   行位置，范围：1~4
  * @param  Column 列位置，范围：1~16
  * @param  Char   要显示的ASCII字符
  */
void OLED_ShowChar(uint8_t Line, uint8_t Column, char Char)
{
    uint8_t i;

    // 显示上半部分 (8像素)
    OLED_SetCursor((Line - 1) * 2, (Column - 1) * 8);
    for (i = 0; i < 8; i++)
    {
        OLED_WriteData(pgm_read_byte(&OLED_F8x16[Char - ' '][i]));
    }

    // 显示下半部分 (8像素)
    OLED_SetCursor((Line - 1) * 2 + 1, (Column - 1) * 8);
    for (i = 0; i < 8; i++)
    {
        OLED_WriteData(pgm_read_byte(&OLED_F8x16[Char - ' '][i + 8]));
    }
}

/**
  * @brief  OLED显示字符串
  * @param  Line   起始行位置，范围：1~4
  * @param  Column 起始列位置，范围：1~16
  * @param  String 要显示的字符串 (以'\0'结尾)
  */
void OLED_ShowString(uint8_t Line, uint8_t Column, const char *String)
{
    uint8_t i;
    for (i = 0; String[i] != '\0'; i++)
    {
        OLED_ShowChar(Line, Column + i, String[i]);
    }
}

/* ========== 辅助: 次方函数 ========== */

static uint32_t OLED_Pow(uint32_t X, uint32_t Y)
{
    uint32_t Result = 1;
    while (Y--)
    {
        Result *= X;
    }
    return Result;
}

/**
  * @brief  OLED显示十进制正整数
  */
void OLED_ShowNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length)
{
    uint8_t i;
    for (i = 0; i < Length; i++)
    {
        OLED_ShowChar(Line, Column + i, Number / OLED_Pow(10, Length - i - 1) % 10 + '0');
    }
}

/**
  * @brief  OLED显示带符号十进制数
  */
void OLED_ShowSignedNum(uint8_t Line, uint8_t Column, int32_t Number, uint8_t Length)
{
    uint8_t i;
    uint32_t Number1;
    if (Number >= 0)
    {
        OLED_ShowChar(Line, Column, '+');
        Number1 = Number;
    }
    else
    {
        OLED_ShowChar(Line, Column, '-');
        Number1 = -Number;
    }
    for (i = 0; i < Length; i++)
    {
        OLED_ShowChar(Line, Column + i + 1, Number1 / OLED_Pow(10, Length - i - 1) % 10 + '0');
    }
}

/**
  * @brief  OLED显示十六进制数
  */
void OLED_ShowHexNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length)
{
    uint8_t i, SingleNumber;
    for (i = 0; i < Length; i++)
    {
        SingleNumber = Number / OLED_Pow(16, Length - i - 1) % 16;
        if (SingleNumber < 10)
        {
            OLED_ShowChar(Line, Column + i, SingleNumber + '0');
        }
        else
        {
            OLED_ShowChar(Line, Column + i, SingleNumber - 10 + 'A');
        }
    }
}

/**
  * @brief  OLED显示二进制数
  */
void OLED_ShowBinNum(uint8_t Line, uint8_t Column, uint32_t Number, uint8_t Length)
{
    uint8_t i;
    for (i = 0; i < Length; i++)
    {
        OLED_ShowChar(Line, Column + i, Number / OLED_Pow(2, Length - i - 1) % 2 + '0');
    }
}

/**
  * @brief  OLED显示浮点数 (例如 25.3 显示为 "25.3")
  * @param  Line      行位置，范围：1~4
  * @param  Column    起始列位置，范围：1~16
  * @param  Number    要显示的浮点数
  * @param  IntLength 整数部分位数
  * @param  DecLength 小数部分位数
  */
void OLED_ShowFloat(uint8_t Line, uint8_t Column, float Number, uint8_t IntLength, uint8_t DecLength)
{
    // 处理负数
    if (Number < 0)
    {
        OLED_ShowChar(Line, Column, '-');
        Number = -Number;
        Column++;
    }

    // 显示整数部分
    uint32_t intPart = (uint32_t)Number;
    OLED_ShowNum(Line, Column, intPart, IntLength);

    // 显示小数点
    OLED_ShowChar(Line, Column + IntLength, '.');

    // 显示小数部分
    uint32_t decPart = (uint32_t)((Number - intPart) * OLED_Pow(10, DecLength) + 0.5);
    OLED_ShowNum(Line, Column + IntLength + 1, decPart, DecLength);
}

/**
  * @brief  OLED初始化 (SSD1306, 128x64, I2C)
  */
void OLED_Init(void)
{
    // 上电延时
    delay(100);

    // 初始化I2C (默认 SDA=A4, SCL=A5 on Arduino Uno)
    Wire.begin();

    // === SSD1306 初始化序列 ===

    OLED_WriteCommand(0xAE);    // 关闭显示

    OLED_WriteCommand(0xD5);    // 设置显示时钟分频比/振荡器频率
    OLED_WriteCommand(0x80);

    OLED_WriteCommand(0xA8);    // 设置多路复用率 (64行)
    OLED_WriteCommand(0x3F);

    OLED_WriteCommand(0xD3);    // 设置显示偏移
    OLED_WriteCommand(0x00);

    OLED_WriteCommand(0x40);    // 设置显示开始行

    OLED_WriteCommand(0xA1);    // 左右方向: 正常 (0xA0 左右反置)

    OLED_WriteCommand(0xC8);    // 上下方向: 正常 (0xC0 上下反置)

    OLED_WriteCommand(0xDA);    // 设置COM引脚硬件配置
    OLED_WriteCommand(0x12);

    OLED_WriteCommand(0x81);    // 设置对比度
    OLED_WriteCommand(0xCF);

    OLED_WriteCommand(0xD9);    // 设置预充电周期
    OLED_WriteCommand(0xF1);

    OLED_WriteCommand(0xDB);    // 设置VCOMH
    OLED_WriteCommand(0x30);

    OLED_WriteCommand(0xA4);    // 全局显示开启

    OLED_WriteCommand(0xA6);    // 正常显示 (非反相)

    OLED_WriteCommand(0x8D);    // 启用充电泵
    OLED_WriteCommand(0x14);

    OLED_WriteCommand(0xAF);    // 开启显示

    OLED_Clear();               // 清屏
}