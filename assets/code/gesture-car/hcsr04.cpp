#include "hcsr04.h"

HCSR04Sensor::HCSR04Sensor()
  : trigPin(HCSR04_DEFAULT_TRIG), echoPin(HCSR04_DEFAULT_ECHO), distance(0.0) {
}

void HCSR04Sensor::begin() {
  pinMode(trigPin, OUTPUT);
  pinMode(echoPin, INPUT);
  digitalWrite(trigPin, LOW);
}

int HCSR04Sensor::read() {
  return readSensor();
}

float HCSR04Sensor::getDistance() {
  return distance;
}

int HCSR04Sensor::readSensor() {
  digitalWrite(trigPin, LOW);
  delayMicroseconds(2);
  digitalWrite(trigPin, HIGH);
  delayMicroseconds(10);
  digitalWrite(trigPin, LOW);

  unsigned long duration = pulseIn(echoPin, HIGH, 30000);

  if (duration == 0) {
    distance = 999.0;
    return HCSR04_ERROR_TIMEOUT;
  }

  distance = (float)duration * 0.034 / 2.0;
  if (distance < 2.0) {
    distance = 2.0;
  }
  return HCSR04_OK;
}