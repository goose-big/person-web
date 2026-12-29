/*
 * HX711Driver.h —— HX711 静态压力模块驱动库
 * 非阻塞轮询读取，自带 24 位补码解析，不依赖第三方库。
 */
#ifndef HX711_DRIVER_H
#define HX711_DRIVER_H

#include <Arduino.h>

class HX711Driver {
public:
  // dout/sck: 数据/时钟引脚；gainPulses: 第25+个脉冲数(通道A增益128=1, 通道B增益32=2/64=3)
  HX711Driver(uint8_t dout, uint8_t sck, uint8_t gainPulses = 1);

  void begin();

  // 非阻塞轮询：仅当 HX711 就绪(DOUT 拉低)时读取，返回 true 表示数值已刷新
  bool poll();

  long value() const;     // 最近一次原始值
  bool hasValue() const;  // 是否已成功读到过数据

private:
  uint8_t _dout, _sck, _gainPulses;
  long    _value;
  bool    _hasValue;
};

#endif // HX711_DRIVER_H
