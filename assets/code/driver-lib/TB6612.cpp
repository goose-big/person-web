#include "TB6612.h"

TB6612::TB6612(uint8_t stby, 
               uint8_t pwma, uint8_t ain1, uint8_t ain2, 
               uint8_t pwmb, uint8_t bin1, uint8_t bin2) {
    _stby = stby;
    _pwma = pwma;
    _ain1 = ain1;
    _ain2 = ain2;
    _pwmb = pwmb;
    _bin1 = bin1;
    _bin2 = bin2;
}

void TB6612::begin() {
    pinMode(_stby, OUTPUT);
    pinMode(_pwma, OUTPUT);
    pinMode(_ain1, OUTPUT);
    pinMode(_ain2, OUTPUT);
    pinMode(_pwmb, OUTPUT);
    pinMode(_bin1, OUTPUT);
    pinMode(_bin2, OUTPUT);
    
    // 默认唤醒并停止
    enable();
    stop();
}

void TB6612::setMotorA(int speed) {
    // 限制速度在 -100 到 100 之间
    if (speed > 100) speed = 100;
    if (speed < -100) speed = -100;

    // 将 0-100 的输入映射到 Arduino 的 PWM 范围 0-255
    int pwmValue = map(abs(speed), 0, 100, 0, 255);

    if (speed == 0) {
        digitalWrite(_ain1, LOW);
        digitalWrite(_ain2, LOW);
        analogWrite(_pwma, 0);
    } else if (speed > 0) {
        digitalWrite(_ain1, HIGH);
        digitalWrite(_ain2, LOW);
        analogWrite(_pwma, pwmValue);
    } else {
        digitalWrite(_ain1, LOW);
        digitalWrite(_ain2, HIGH);
        analogWrite(_pwma, pwmValue);
    }
}

void TB6612::setMotorB(int speed) {
    // 限制速度在 -100 到 100 之间
    if (speed > 100) speed = 100;
    if (speed < -100) speed = -100;

    // 将 0-100 的输入映射到 Arduino 的 PWM 范围 0-255
    int pwmValue = map(abs(speed), 0, 100, 0, 255);

    if (speed == 0) {
        digitalWrite(_bin1, LOW);
        digitalWrite(_bin2, LOW);
        analogWrite(_pwmb, 0);
    } else if (speed > 0) {
        digitalWrite(_bin1, HIGH);
        digitalWrite(_bin2, LOW);
        analogWrite(_pwmb, pwmValue);
    } else {
        digitalWrite(_bin1, LOW);
        digitalWrite(_bin2, HIGH);
        analogWrite(_pwmb, pwmValue);
    }
}

void TB6612::forward(int speed) {
    setMotorA(speed);
    setMotorB(speed);
}

void TB6612::backward(int speed) {
    setMotorA(-speed);
    setMotorB(-speed);
}

void TB6612::turnLeft(int speed) {
    setMotorA(-speed);
    setMotorB(speed);
}

void TB6612::turnRight(int speed) {
    setMotorA(speed);
    setMotorB(-speed);
}

void TB6612::stop() {
    setMotorA(0);
    setMotorB(0);
}

void TB6612::standby() {
    digitalWrite(_stby, LOW);
}

void TB6612::enable() {
    digitalWrite(_stby, HIGH);
}
