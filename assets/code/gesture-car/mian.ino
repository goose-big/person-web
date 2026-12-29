#include "oled.h"
#include "dht11.h"
#include "hcsr04.h"
#include "espcomm.h"
#include "tb6612.h"

OLEDDisplay oled;
DHT11Sensor dht11;
HCSR04Sensor sonar;
ESPComm esp;
TB6612Motor motor;

void setup() {
  Serial.begin(9600);
  Serial.println(F("System boot"));

  oled.begin();
  dht11.begin();
  sonar.begin();
  esp.begin();
  motor.begin();

  Serial.println(F("Init done"));
}

#define AVOID_DISTANCE  20
#define AVOID_SPEED    100
#define AVOID_BACK_MS   300
#define AVOID_TURN_MS   300
#define SONAR_INTERVAL  150

void loop() {
  static unsigned long lastCmdTime = 0;
  static unsigned long lastSend = 0;
  static unsigned long lastSonar = 0;
  static char cmdDir = 'S';
  static uint8_t cmdSpeed = 0;
  static bool avoiding = false;
  static uint8_t avoidStep = 0;
  static unsigned long avoidTimer = 0;

  // 读取最新一条命令（不是全部，只取最后一条）
  while (esp.read() == ESPCOMM_OK) {
    String msg = esp.getMessage();
    if (msg.length() >= 4) {
      cmdDir = msg.charAt(0);
      cmdSpeed = (uint8_t)msg.substring(1).toInt();
      lastCmdTime = millis();
    }
  }

  // 超时保护：3秒没新命令就停止
  if (lastCmdTime > 0 && millis() - lastCmdTime > 3000) {
    motor.stop();
    lastCmdTime = 0;
    avoiding = false;
    cmdDir = 'S';
  }

  // 超声波检测（150ms一次）
  if (millis() - lastSonar >= SONAR_INTERVAL) {
    lastSonar = millis();
    sonar.read();
    float dist = sonar.getDistance();

    if (!avoiding && dist >= 2 && dist < AVOID_DISTANCE) {
      avoiding = true;
      avoidStep = 0;
      avoidTimer = millis();
      Serial.print(F("OBSTACLE at "));
      Serial.print(dist, 1);
      Serial.println(F("cm !!!"));
    }
  }

  // 避障状态机
  if (avoiding) {
    unsigned long elapsed = millis() - avoidTimer;
    switch (avoidStep) {
      case 0:
        motor.stop();
        if (elapsed >= 200) {
          avoidStep = 1;
          avoidTimer = millis();
        }
        break;
      case 1:
        motor.turnRight(AVOID_SPEED);
        if (elapsed >= AVOID_BACK_MS) {
          avoidStep = 2;
          avoidTimer = millis();
        }
        break;
      case 2:
        motor.backward(AVOID_SPEED);
        if (elapsed >= AVOID_TURN_MS) {
          avoiding = false;
          avoidStep = 0;
          lastCmdTime = millis();
          cmdDir = 'S';
          Serial.println(F("Avoid done, resume"));
        }
        break;
    }
    return;  // 避障期间不执行任何遥控命令
  }

  // 正常遥控
  switch (cmdDir) {
    case 'F': motor.forward(cmdSpeed);   break;
    case 'B': motor.backward(cmdSpeed);  break;
    case 'L': motor.turnLeft(cmdSpeed);  break;
    case 'R': motor.turnRight(cmdSpeed); break;
    case 'S':
    default:  motor.stop();              break;
  }

  // 传感器上报（500ms一次）
  if (millis() - lastSend >= 500) {
    lastSend = millis();

    dht11.read();
    float t = dht11.getTemperature();
    float h = dht11.getHumidity();
    float d = sonar.getDistance();

    oled.showAll(t, h, d);
    esp.sendSensorData(t, h, d);

    Serial.print(F("T:"));
    Serial.print(t, 1);
    Serial.print(F("C  H:"));
    Serial.print(h, 1);
    Serial.print(F("%  D:"));
    Serial.print(d, 1);
    Serial.println(F("cm"));
  }
}