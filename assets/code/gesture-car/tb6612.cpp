#include "tb6612.h"

TB6612Motor::TB6612Motor()
  : pwma(TB6612_PWMA), ain1(TB6612_AIN1), ain2(TB6612_AIN2),
    pwmb(TB6612_PWMB), bin1(TB6612_BIN1), bin2(TB6612_BIN2),
    currentSpeed(TB6612_DEFAULT_SPEED) {
}

void TB6612Motor::begin() {
  pinMode(pwma, OUTPUT);
  pinMode(ain1, OUTPUT);
  pinMode(ain2, OUTPUT);
  pinMode(pwmb, OUTPUT);
  pinMode(bin1, OUTPUT);
  pinMode(bin2, OUTPUT);
  stop();
}

void TB6612Motor::forward(uint8_t speed) {
  motorA(HIGH, LOW, speed);
  motorB(HIGH, LOW, speed);
}

void TB6612Motor::backward(uint8_t speed) {
  motorA(LOW, HIGH, speed);
  motorB(LOW, HIGH, speed);
}

void TB6612Motor::turnLeft(uint8_t speed) {
  motorA(LOW, HIGH, speed);
  motorB(HIGH, LOW, speed);
}

void TB6612Motor::turnRight(uint8_t speed) {
  motorA(HIGH, LOW, speed);
  motorB(LOW, HIGH, speed);
}

void TB6612Motor::stop() {
  motorA(LOW, LOW, 0);
  motorB(LOW, LOW, 0);
}

void TB6612Motor::setSpeed(uint8_t speed) {
  currentSpeed = speed;
}

void TB6612Motor::motorA(bool in1, bool in2, uint8_t speed) {
  digitalWrite(ain1, in1);
  digitalWrite(ain2, in2);
  analogWrite(pwma, speed);
}

void TB6612Motor::motorB(bool in1, bool in2, uint8_t speed) {
  digitalWrite(bin1, in1);
  digitalWrite(bin2, in2);
  analogWrite(pwmb, speed);
}