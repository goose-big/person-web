#include "espcomm.h"

ESPComm::ESPComm()
  : espSerial(ESPCOMM_RX, ESPCOMM_TX), message(""), hasNewData(false) {
}

void ESPComm::begin() {
  espSerial.begin(ESPCOMM_BAUDRATE);
}

int ESPComm::read() {
  if (hasNewData) {
    message = "";
    hasNewData = false;
  }
  while (espSerial.available()) {
    char c = espSerial.read();
    if (c == '\n') {
      message.trim();
      hasNewData = true;
      return ESPCOMM_OK;
    }
    message += c;
    if (message.length() > 16) {
      message = "";
    }
  }
  return ESPCOMM_NO_DATA;
}

bool ESPComm::available() {
  return hasNewData;
}

String ESPComm::getMessage() {
  return message;
}

void ESPComm::sendSensorData(float temp, float humi, float dist) {
  espSerial.print("T:");
  espSerial.print(temp, 1);
  espSerial.print(",H:");
  espSerial.print(humi, 1);
  espSerial.print(",D:");
  espSerial.print(dist, 1);
  espSerial.println();
}

int ESPComm::getCommand() {
  if (!espSerial.available()) {
    return ESPCOMM_CMD_NONE;
  }

  String cmd = espSerial.readStringUntil('\n');
  cmd.trim();

  Serial.print("ESP raw: [");
  Serial.print(cmd);
  Serial.println("]");

  if (cmd == "1000") return ESPCOMM_CMD_FORWARD;
  if (cmd == "0001") return ESPCOMM_CMD_BACKWARD;
  if (cmd == "0100") return ESPCOMM_CMD_LEFT;
  if (cmd == "0010") return ESPCOMM_CMD_RIGHT;

  return ESPCOMM_CMD_NONE;
}