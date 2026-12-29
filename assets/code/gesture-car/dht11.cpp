#include "dht11.h"

DHT11Sensor::DHT11Sensor()
  : pin(DHT11_DEFAULT_PIN), temperature(0.0), humidity(0.0), useFahrenheit(false) {
}

void DHT11Sensor::begin() {
  pinMode(pin, INPUT_PULLUP);
  delay(1000);
}

int DHT11Sensor::read() {
  int result = readSensor();
  if (result == DHT11_OK) {
    humidity    = (float)data[0] + (float)data[1] * 0.1;
    temperature = (float)data[2] + (float)data[3] * 0.1;

    if (useFahrenheit) {
      temperature = temperature * 1.8 + 32.0;
    }
  }
  return result;
}

float DHT11Sensor::getTemperature() {
  return temperature;
}

float DHT11Sensor::getHumidity() {
  return humidity;
}

void DHT11Sensor::setFahrenheit(bool useF) {
  useFahrenheit = useF;
}

bool DHT11Sensor::isFahrenheit() const {
  return useFahrenheit;
}

int DHT11Sensor::readSensor() {
  memset(data, 0, sizeof(data));

  // 发送起始信号
  pinMode(pin, OUTPUT);
  digitalWrite(pin, LOW);
  delay(20);
  digitalWrite(pin, HIGH);
  delayMicroseconds(40);
  pinMode(pin, INPUT_PULLUP);
  delayMicroseconds(10);

  unsigned long t;

  // 等待 DHT11 响应：拉低 80us
  unsigned long timeout = micros() + 200;
  while (digitalRead(pin) == HIGH) {
    if (micros() > timeout) return DHT11_ERROR_TIMEOUT;
  }
  // 等待 DHT11 响应：拉高 80us
  timeout = micros() + 200;
  while (digitalRead(pin) == LOW) {
    if (micros() > timeout) return DHT11_ERROR_TIMEOUT;
  }
  timeout = micros() + 200;
  while (digitalRead(pin) == HIGH) {
    if (micros() > timeout) return DHT11_ERROR_TIMEOUT;
  }

  // 读取 40 位数据
  for (int i = 0; i < 40; i++) {
    // 等待每个 bit 的低电平开始
    timeout = micros() + 200;
    while (digitalRead(pin) == LOW) {
      if (micros() > timeout) return DHT11_ERROR_TIMEOUT;
    }

    // 测量高电平持续时间
    t = micros();
    timeout = t + 200;
    while (digitalRead(pin) == HIGH) {
      if (micros() > timeout) return DHT11_ERROR_TIMEOUT;
    }

    // >40us 为 bit 1，否则为 bit 0
    if (micros() - t > 40) {
      data[i / 8] |= (1 << (7 - (i % 8)));
    }
  }

  uint8_t checksum = data[0] + data[1] + data[2] + data[3];
  if (data[4] == checksum) {
    return DHT11_OK;
  }
  return DHT11_ERROR_CHECKSUM;
}