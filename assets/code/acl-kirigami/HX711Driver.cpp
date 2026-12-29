/*
 * HX711Driver.cpp —— HX711 驱动实现
 */
#include "HX711Driver.h"

HX711Driver::HX711Driver(uint8_t dout, uint8_t sck, uint8_t gainPulses)
  : _dout(dout), _sck(sck), _gainPulses(gainPulses), _value(0), _hasValue(false) {}

void HX711Driver::begin() {
  pinMode(_sck, OUTPUT);
  pinMode(_dout, INPUT);
  digitalWrite(_sck, LOW);
}

bool HX711Driver::poll() {
  if (digitalRead(_dout) == HIGH) return false; // 数据未就绪

  long v = 0;
  for (uint8_t i = 0; i < 24; i++) {            // 读取 24 位数据
    digitalWrite(_sck, HIGH);
    delayMicroseconds(1);
    v = (v << 1) | (digitalRead(_dout) ? 1L : 0L);
    digitalWrite(_sck, LOW);
    delayMicroseconds(1);
  }
  for (uint8_t i = 0; i < _gainPulses; i++) {   // 第 25+ 个脉冲选择增益/通道
    digitalWrite(_sck, HIGH);
    delayMicroseconds(1);
    digitalWrite(_sck, LOW);
    delayMicroseconds(1);
  }

  if (v & 0x800000L) v |= 0xFF000000L;          // 24 位补码 -> 有符号扩展
  _value = v;
  _hasValue = true;
  return true;
}

long HX711Driver::value() const    { return _value; }
bool HX711Driver::hasValue() const { return _hasValue; }
