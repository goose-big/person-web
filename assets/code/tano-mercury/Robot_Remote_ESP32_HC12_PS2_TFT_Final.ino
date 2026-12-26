/*
  Robot_Remote_ESP32_HC12_PS2_TFT_Final.ino

  遥控器端 ESP32 程序：
  - 读取 PS2 摇杆、摇杆按键和 4 个模式按键
  - 通过 HC-12 向车载 ESP32-S3 发送单字符命令
  - 接收车载端回传的 $DATA 遥测数据
  - 使用 ST7735S TFT 显示模式、命令和传感器数据

  本版显示优化：
  - 开机或模式切换时绘制一次静态界面
  - 运行时只刷新发生变化的小区域
  - 命令发送和遥测解析不直接刷新屏幕
  - loop() 不使用 delay()，避免拖慢遥控响应
*/

#include <Arduino.h>
#include <Adafruit_GFX.h>
#include <Adafruit_ST7735.h>
#include <SPI.h>
#include <ctype.h>
#include <string.h>

// ===================== HC-12 引脚 =====================

const int HC12_RX = 16;  // HC-12 TXD -> ESP32 GPIO16
const int HC12_TX = 17;  // HC-12 RXD -> ESP32 GPIO17

HardwareSerial HC12(2);

// ===================== ST7735S TFT 引脚 =====================

#define TFT_CS    5
#define TFT_DC    19
#define TFT_RST   4
#define TFT_SCLK  18
#define TFT_MOSI  23
#define TFT_BL    -1

Adafruit_ST7735 tft = Adafruit_ST7735(
  TFT_CS,
  TFT_DC,
  TFT_MOSI,
  TFT_SCLK,
  TFT_RST
);

bool tftReady = false;

// ===================== 摇杆和按键引脚 =====================

const int JOY_X_PIN = 34;
const int JOY_Y_PIN = 35;
const int JOY_SW_PIN = 32;

const int BTN_DRIVE_PIN = 25;  // 按键1：行驶模式
const int BTN_CLIMB_PIN = 26;  // 按键2：越障模式
const int BTN_ARM_PIN = 27;    // 按键3：机械臂模式
const int BTN_RESET_PIN = 14;  // 按键4：全部复位

const int LOW_THRESHOLD = 1200;
const int HIGH_THRESHOLD = 2800;
const bool JOY_X_INVERT = true;

bool joyLeft(int joyX) {
  if (JOY_X_INVERT) {
    return joyX > HIGH_THRESHOLD;
  }

  return joyX < LOW_THRESHOLD;
}

bool joyRight(int joyX) {
  if (JOY_X_INVERT) {
    return joyX < LOW_THRESHOLD;
  }

  return joyX > HIGH_THRESHOLD;
}

// ===================== 模式、发送和显示状态 =====================

const int MODE_DRIVE = 1;
const int MODE_CLIMB = 2;
const int MODE_ARM = 3;

int mode = MODE_DRIVE;
int currentClimbGroup = 0;  // 0=未选择，1=前越障，2=后越障

const unsigned long SEND_INTERVAL_MS = 120;
const unsigned long CLIMB_REPEAT_MS = 120;
const unsigned long DISPLAY_INTERVAL_MS = 250;
const unsigned long BUTTON_DEBOUNCE_MS = 30;

char lastCmd = 0;
unsigned long lastSendMs = 0;
unsigned long lastClimbSendMs = 0;
unsigned long lastDisplayMs = 0;

struct ButtonState {
  int pin;
  bool stablePressed;
  bool lastReading;
  unsigned long lastChangeMs;
};

ButtonState btnDrive = {BTN_DRIVE_PIN, false, false, 0};
ButtonState btnClimb = {BTN_CLIMB_PIN, false, false, 0};
ButtonState btnArm = {BTN_ARM_PIN, false, false, 0};
ButtonState btnReset = {BTN_RESET_PIN, false, false, 0};
ButtonState btnJoy = {JOY_SW_PIN, false, false, 0};

bool buttonPressed(ButtonState &btn);

// ===================== 遥测接收状态 =====================

struct RemoteSensorData {
  bool received;
  bool waterOk;
  bool doOk;
  bool soilOk;
  bool turbOk;

  float waterTemp;
  float waterPH;
  uint32_t waterEC;
  float dissolvedOxygen;

  float soilTemp;
  float soilHumi;
  uint16_t soilEC;
  float soilPH;

  float turbVoltage;
  unsigned long receivedMs;
};

RemoteSensorData telemetry = {};
RemoteSensorData prevTelemetry = {};

bool displayDirty = true;
bool telemetryDirty = true;
bool modeDirty = true;
bool cmdDirty = true;

char prevCmd = 0;
int prevMode = -1;
int prevClimbGroup = -1;
unsigned long prevAgeSeconds = 0xFFFFFFFFUL;
bool prevTelemetryRecent = false;

const size_t TELEMETRY_BUFFER_SIZE = 400;
char telemetryBuffer[TELEMETRY_BUFFER_SIZE];
size_t telemetryLength = 0;
bool telemetryReceiving = false;
bool telemetryOverflow = false;


// ===================== TFT 显示函数 =====================

const char *modeText() {
  if (mode == MODE_DRIVE) return "DRIVE";
  if (mode == MODE_CLIMB) return "CLIMB";
  return "ARM";
}

const char *climbGroupText() {
  if (currentClimbGroup == 1) return "FRONT";
  if (currentClimbGroup == 2) return "REAR";
  return "NONE";
}

void printFloatData(bool received, bool ok, float value, int decimals) {
  if (!received) {
    tft.print("--");
  } else if (!ok) {
    tft.print("ERR");
  } else {
    tft.print(value, decimals);
  }
}

void printUnsignedData(bool received, bool ok, unsigned long value) {
  if (!received) {
    tft.print("--");
  } else if (!ok) {
    tft.print("ERR");
  } else {
    tft.print(value);
  }
}

void drawStaticLayout() {
  if (!tftReady) return;

  tft.fillScreen(ST77XX_BLACK);
  tft.setTextWrap(false);
  tft.setTextSize(1);

  tft.fillRect(0, 0, 160, 20, ST77XX_BLUE);
  tft.drawFastHLine(0, 20, 160, ST77XX_CYAN);
  tft.drawFastHLine(0, 111, 160, ST77XX_BLUE);

  tft.setTextColor(ST77XX_WHITE);
  tft.setCursor(2, 6);
  tft.print("MODE:");
  tft.setCursor(66, 6);
  tft.print("CMD:");

  tft.setCursor(2, 26);
  tft.print("WT:");
  tft.setCursor(82, 26);
  tft.print("PH:");

  tft.setCursor(2, 44);
  tft.print("WEC:");
  tft.setCursor(91, 44);
  tft.print("DO:");

  tft.setCursor(2, 62);
  tft.print("ST:");
  tft.setCursor(82, 62);
  tft.print("SH:");

  tft.setCursor(2, 80);
  tft.print("SEC:");
  tft.setCursor(82, 80);
  tft.print("SPH:");

  tft.setCursor(2, 98);
  tft.print("TURB:");

  tft.setCursor(2, 117);
  tft.print("CL:");
  tft.setCursor(88, 117);
  tft.print("AGE:");
}

void updateTopBar() {
  bool telemetryRecent =
    telemetry.received &&
    millis() - telemetry.receivedMs < 15000;

  if (modeDirty || prevMode != mode) {
    tft.fillRect(32, 4, 32, 12, ST77XX_BLUE);
    tft.setTextColor(ST77XX_CYAN);
    tft.setCursor(32, 6);
    tft.print(modeText());
    prevMode = mode;
  }

  if (cmdDirty || prevCmd != lastCmd) {
    tft.fillRect(91, 4, 24, 12, ST77XX_BLUE);
    tft.setTextColor(ST77XX_YELLOW);
    tft.setCursor(91, 6);
    tft.print(lastCmd == 0 ? '-' : lastCmd);
    prevCmd = lastCmd;
  }

  if (telemetryDirty || telemetryRecent != prevTelemetryRecent) {
    tft.fillRect(124, 4, 34, 12, ST77XX_BLUE);
    tft.setTextColor(
      telemetryRecent ? ST77XX_GREEN : ST77XX_YELLOW
    );
    tft.setCursor(124, 6);
    tft.print("HC12");
    prevTelemetryRecent = telemetryRecent;
  }
}

void updateTelemetryArea() {
  if (!telemetryDirty) return;

  tft.setTextSize(1);
  tft.setTextColor(ST77XX_WHITE);

  tft.fillRect(20, 24, 56, 12, ST77XX_BLACK);
  tft.setCursor(20, 26);
  printFloatData(
    telemetry.received,
    telemetry.waterOk,
    telemetry.waterTemp,
    1
  );

  tft.fillRect(103, 24, 55, 12, ST77XX_BLACK);
  tft.setCursor(103, 26);
  printFloatData(
    telemetry.received,
    telemetry.waterOk,
    telemetry.waterPH,
    2
  );

  tft.fillRect(26, 42, 62, 12, ST77XX_BLACK);
  tft.setCursor(26, 44);
  printUnsignedData(
    telemetry.received,
    telemetry.waterOk,
    telemetry.waterEC
  );

  tft.fillRect(110, 42, 48, 12, ST77XX_BLACK);
  tft.setCursor(110, 44);
  printFloatData(
    telemetry.received,
    telemetry.doOk,
    telemetry.dissolvedOxygen,
    2
  );

  tft.fillRect(20, 60, 56, 12, ST77XX_BLACK);
  tft.setCursor(20, 62);
  printFloatData(
    telemetry.received,
    telemetry.soilOk,
    telemetry.soilTemp,
    1
  );

  tft.fillRect(103, 60, 55, 12, ST77XX_BLACK);
  tft.setCursor(103, 62);
  printFloatData(
    telemetry.received,
    telemetry.soilOk,
    telemetry.soilHumi,
    1
  );

  tft.fillRect(26, 78, 50, 12, ST77XX_BLACK);
  tft.setCursor(26, 80);
  printUnsignedData(
    telemetry.received,
    telemetry.soilOk,
    telemetry.soilEC
  );

  tft.fillRect(108, 78, 50, 12, ST77XX_BLACK);
  tft.setCursor(108, 80);
  printFloatData(
    telemetry.received,
    telemetry.soilOk,
    telemetry.soilPH,
    1
  );

  tft.fillRect(32, 96, 126, 12, ST77XX_BLACK);
  tft.setCursor(32, 98);
  printFloatData(
    telemetry.received,
    telemetry.turbOk,
    telemetry.turbVoltage,
    2
  );
  tft.print("V");

  prevTelemetry = telemetry;
}

void updateBottomBar() {
  unsigned long ageSeconds = telemetry.received
    ? (millis() - telemetry.receivedMs) / 1000
    : 0xFFFFFFFFUL;

  if (
    modeDirty ||
    prevClimbGroup != currentClimbGroup
  ) {
    tft.fillRect(20, 114, 62, 13, ST77XX_BLACK);
    tft.setTextColor(
      mode == MODE_CLIMB ? ST77XX_GREEN : ST77XX_WHITE
    );
    tft.setCursor(20, 117);
    tft.print(climbGroupText());
    prevClimbGroup = currentClimbGroup;
  }

  if (telemetryDirty || ageSeconds != prevAgeSeconds) {
    tft.fillRect(112, 114, 46, 13, ST77XX_BLACK);
    tft.setTextColor(ST77XX_WHITE);
    tft.setCursor(112, 117);

    if (!telemetry.received) {
      tft.print("--");
    } else {
      tft.print(ageSeconds);
      tft.print("s");
    }

    prevAgeSeconds = ageSeconds;
  }
}

void updateDisplayFast(bool force = false) {
  if (!tftReady) return;

  unsigned long now = millis();
  unsigned long ageSeconds = telemetry.received
    ? (now - telemetry.receivedMs) / 1000
    : 0xFFFFFFFFUL;
  bool telemetryRecent =
    telemetry.received &&
    now - telemetry.receivedMs < 15000;

  if (
    ageSeconds != prevAgeSeconds ||
    telemetryRecent != prevTelemetryRecent
  ) {
    displayDirty = true;
  }

  if (!force && !displayDirty) return;
  if (!force && now - lastDisplayMs < DISPLAY_INTERVAL_MS) return;

  lastDisplayMs = now;

  if (force) {
    drawStaticLayout();
    prevMode = -1;
    prevCmd = 0;
    prevClimbGroup = -1;
    prevAgeSeconds = 0xFFFFFFFFUL;
    prevTelemetryRecent = !telemetryRecent;
    prevTelemetry = {};
    telemetryDirty = true;
    modeDirty = true;
    cmdDirty = true;
  }

  updateTopBar();
  updateTelemetryArea();
  updateBottomBar();

  displayDirty = false;
  telemetryDirty = false;
  modeDirty = false;
  cmdDirty = false;
}

void showBootScreen() {
  if (!tftReady) return;

  tft.fillScreen(ST77XX_BLACK);
  tft.setTextWrap(false);

  tft.setTextColor(ST77XX_CYAN);
  tft.setTextSize(2);
  tft.setCursor(8, 12);
  tft.println("TANO REMOTE");

  tft.setTextColor(ST77XX_WHITE);
  tft.setTextSize(1);
  tft.setCursor(38, 44);
  tft.println("HC-12 + TFT");

  tft.setTextColor(ST77XX_GREEN);
  tft.setCursor(32, 66);
  tft.println("WAITING DATA");

  tft.setTextColor(ST77XX_YELLOW);
  tft.setTextSize(2);
  tft.setCursor(12, 92);
  tft.println("MODE: DRIVE");
}

// ===================== HC-12 遥测接收和解析 =====================

void parseTelemetryLine(char *line) {
  if (strncmp(line, "$DATA,", 6) != 0) {
    return;
  }

  bool parsedWaterTemp = false;
  bool parsedWaterPH = false;
  bool parsedWaterEC = false;
  bool parsedDO = false;
  bool parsedSoilTemp = false;
  bool parsedSoilHumi = false;
  bool parsedSoilEC = false;
  bool parsedSoilPH = false;
  bool parsedTurb = false;
  bool parsedOKW = false;
  bool parsedOKD = false;
  bool parsedOKS = false;
  bool parsedOKT = false;

  char *savePtr = nullptr;
  char *token = strtok_r(line, ",", &savePtr);

  while (token != nullptr) {
    char *equals = strchr(token, '=');

    if (equals != nullptr) {
      *equals = '\0';
      const char *key = token;
      const char *value = equals + 1;

      if (strcmp(key, "WT") == 0) {
        telemetry.waterTemp = atof(value);
        parsedWaterTemp = true;
      } else if (strcmp(key, "WPH") == 0) {
        telemetry.waterPH = atof(value);
        parsedWaterPH = true;
      } else if (strcmp(key, "WEC") == 0) {
        telemetry.waterEC = strtoul(value, nullptr, 10);
        parsedWaterEC = true;
      } else if (strcmp(key, "DO") == 0) {
        telemetry.dissolvedOxygen = atof(value);
        parsedDO = true;
      } else if (strcmp(key, "ST") == 0) {
        telemetry.soilTemp = atof(value);
        parsedSoilTemp = true;
      } else if (strcmp(key, "SH") == 0) {
        telemetry.soilHumi = atof(value);
        parsedSoilHumi = true;
      } else if (strcmp(key, "SEC") == 0) {
        telemetry.soilEC = strtoul(value, nullptr, 10);
        parsedSoilEC = true;
      } else if (strcmp(key, "SPH") == 0) {
        telemetry.soilPH = atof(value);
        parsedSoilPH = true;
      } else if (strcmp(key, "TURB") == 0) {
        telemetry.turbVoltage = atof(value);
        parsedTurb = true;
      } else if (strcmp(key, "OKW") == 0) {
        telemetry.waterOk = atoi(value) == 1;
        parsedOKW = true;
      } else if (strcmp(key, "OKD") == 0) {
        telemetry.doOk = atoi(value) == 1;
        parsedOKD = true;
      } else if (strcmp(key, "OKS") == 0) {
        telemetry.soilOk = atoi(value) == 1;
        parsedOKS = true;
      } else if (strcmp(key, "OKT") == 0) {
        telemetry.turbOk = atoi(value) == 1;
        parsedOKT = true;
      }
    }

    token = strtok_r(nullptr, ",", &savePtr);
  }

  bool complete =
    parsedWaterTemp &&
    parsedWaterPH &&
    parsedWaterEC &&
    parsedDO &&
    parsedSoilTemp &&
    parsedSoilHumi &&
    parsedSoilEC &&
    parsedSoilPH &&
    parsedTurb &&
    parsedOKW &&
    parsedOKD &&
    parsedOKS &&
    parsedOKT;

  if (!complete) {
    Serial.println("[HC12] 收到不完整的 $DATA 行，已忽略");
    return;
  }

  telemetry.received = true;
  telemetry.receivedMs = millis();

  Serial.println("[HC12] 遥测数据已更新");
  telemetryDirty = true;
  displayDirty = true;
}

void readHC12Telemetry() {
  while (HC12.available() > 0) {
    char c = HC12.read();

    

    if (c == '\r') {
      continue;
    }

    // 收到 $，认为一条新的数据开始
    if (c == '$') {
      telemetryLength = 0;
      telemetryReceiving = true;
      telemetryOverflow = false;

      telemetryBuffer[telemetryLength++] = c;
      continue;
    }

    // 没收到 $ 之前，所有乱码都忽略
    if (!telemetryReceiving) {
      continue;
    }

    // 收到换行，说明一整行结束
    if (c == '\n') {
      if (!telemetryOverflow && telemetryLength > 0) {
        telemetryBuffer[telemetryLength] = '\0';

        Serial.print("\n[HC12] 完整遥测行: ");
        Serial.println(telemetryBuffer);

        parseTelemetryLine(telemetryBuffer);
      }

      telemetryLength = 0;
      telemetryReceiving = false;
      telemetryOverflow = false;
      continue;
    }

    // 正常保存字符
    if (telemetryLength < TELEMETRY_BUFFER_SIZE - 1) {
      telemetryBuffer[telemetryLength++] = c;
    } else {
      telemetryLength = 0;
      telemetryReceiving = false;
      telemetryOverflow = true;
      Serial.println("\n[HC12] 遥测行过长，已丢弃，等待下一条 $DATA");
    }
  }
}

// ===================== 命令和按键函数 =====================

bool buttonPressed(ButtonState &btn) {
  bool readingPressed = digitalRead(btn.pin) == LOW;
  unsigned long now = millis();

  if (readingPressed != btn.lastReading) {
    btn.lastChangeMs = now;
    btn.lastReading = readingPressed;
  }

  if (now - btn.lastChangeMs >= BUTTON_DEBOUNCE_MS) {
    if (readingPressed != btn.stablePressed) {
      btn.stablePressed = readingPressed;

      if (btn.stablePressed) {
        return true;
      }
    }
  }

  return false;
}

bool isArmCommand(char cmd) {
  return strchr("adwszp", cmd) != nullptr;
}

bool isVehicleCommand(char cmd) {
  return strchr("FBLRSUJHIKNCX?", cmd) != nullptr;
}

bool isValidRemoteCommand(char cmd) {
  return isVehicleCommand(cmd) || isArmCommand(cmd);
}

bool commandCanRepeatWhileHeld(char cmd) {
   return isArmCommand(cmd) || cmd == 'F' || cmd == 'B' || cmd == 'L' || cmd == 'R';
}

char normalizeInputCommand(char rawCmd) {
  if (isArmCommand(rawCmd)) {
    return rawCmd;
  }

  char upperCmd = (char)toupper((unsigned char)rawCmd);
  if (isVehicleCommand(upperCmd)) {
    return upperCmd;
  }

  return 0;
}

void sendCommand(char cmd, bool forceSend = false) {
  if (!isValidRemoteCommand(cmd)) {
    Serial.print("无效指令，未发送: ");
    Serial.println(cmd);
    return;
  }

  unsigned long now = millis();

  if (!forceSend && now - lastSendMs < SEND_INTERVAL_MS) {
    return;
  }

  if (
    !forceSend &&
    cmd == lastCmd &&
    !commandCanRepeatWhileHeld(cmd)
  ) {
    return;
  }

  HC12.print("$CMD,");
  HC12.println(cmd);
  Serial.print("发送指令: $CMD,");
  Serial.println(cmd);

  lastCmd = cmd;
  lastSendMs = now;
  cmdDirty = true;
  displayDirty = true;
}

void sendClimbCommand(char cmd) {
  unsigned long now = millis();

  if (now - lastClimbSendMs < CLIMB_REPEAT_MS) {
    return;
  }

  HC12.print("$CMD,");
  HC12.println(cmd);
  Serial.print("发送越障步进指令: $CMD,");
  Serial.println(cmd);

  lastCmd = cmd;
  lastClimbSendMs = now;
  cmdDirty = true;
  displayDirty = true;
}

void setMode(int newMode) {
  if (mode == newMode) return;

  mode = newMode;
  lastCmd = 0;
  modeDirty = true;
  cmdDirty = true;
  displayDirty = true;

  if (mode == MODE_DRIVE) {
    Serial.println("当前模式: 行驶模式");
    sendCommand('S', true);
  } else if (mode == MODE_CLIMB) {
    Serial.println("当前模式: 越障模式");
  } else if (mode == MODE_ARM) {
    Serial.println("当前模式: 机械臂模式");
    Serial.println("ARM: 左右=a/d，上下=w/s，摇杆按下=p，复位键=X+z");
    sendCommand('S', true);
  }

  updateDisplayFast(true);
}

void readModeButtons() {
  if (buttonPressed(btnDrive)) {
    setMode(MODE_DRIVE);
  }

  if (buttonPressed(btnClimb)) {
    setMode(MODE_CLIMB);
  }

  if (buttonPressed(btnArm)) {
    setMode(MODE_ARM);
  }

  if (buttonPressed(btnReset)) {
    sendCommand('X', true);

    if (mode == MODE_ARM) {
      sendCommand('z', true);
    }

    currentClimbGroup = 0;
    displayDirty = true;
  }
}

// ===================== 摇杆控制逻辑 =====================

void handleDriveMode(int joyX, int joyY) {
  if (joyY > HIGH_THRESHOLD) {
    sendCommand('F');
  } else if (joyY < LOW_THRESHOLD) {
    sendCommand('B');
  } else if (joyLeft(joyX)) {
    sendCommand('L');
  } else if (joyRight(joyX)) {
    sendCommand('R');
  } else {
    sendCommand('S');
  }
}

void handleClimbMode(int joyX, int joyY) {
  if (buttonPressed(btnJoy)) {
    if (currentClimbGroup == 1) {
      sendCommand('H', true);
    } else if (currentClimbGroup == 2) {
      sendCommand('N', true);
    } else {
      Serial.println("还没有选择前/后越障组，摇杆按下暂不发送");
    }

    return;
  }

  if (joyY > HIGH_THRESHOLD) {
    sendClimbCommand('U');
    currentClimbGroup = 1;
  } else if (joyY < LOW_THRESHOLD) {
    sendClimbCommand('J');
    currentClimbGroup = 1;
  } else if (joyLeft(joyX)) {
    sendClimbCommand('K');
    currentClimbGroup = 2;
  } else if (joyRight(joyX)) {
    sendClimbCommand('I');
    currentClimbGroup = 2;
  }
}

void handleArmMode(int joyX, int joyY) {
  if (buttonPressed(btnJoy)) {
    sendCommand('p', true);
    return;
  }

  if (joyY > HIGH_THRESHOLD) {
    sendCommand('w');
  } else if (joyY < LOW_THRESHOLD) {
    sendCommand('s');
  } else if (joyLeft(joyX)) {
    sendCommand('a');
  } else if (joyRight(joyX)) {
    sendCommand('d');
  }
}

bool readUsbTestCommands() {
  bool sent = false;

  while (Serial.available() > 0) {
    char rawCmd = Serial.read();

    if (rawCmd == '\n' || rawCmd == '\r' || rawCmd == ' ') {
      continue;
    }

    char cmd = normalizeInputCommand(rawCmd);
    if (cmd == 0) {
      Serial.print("无效指令，未发送: ");
      Serial.println(rawCmd);
      continue;
    }

    sendCommand(cmd, true);
    sent = true;
  }

  return sent;
}

// ===================== Arduino 入口 =====================

void setup() {
  Serial.begin(115200);
  HC12.begin(9600, SERIAL_8N1, HC12_RX, HC12_TX);

  pinMode(JOY_X_PIN, INPUT);
  pinMode(JOY_Y_PIN, INPUT);
  pinMode(JOY_SW_PIN, INPUT_PULLUP);

  pinMode(BTN_DRIVE_PIN, INPUT_PULLUP);
  pinMode(BTN_CLIMB_PIN, INPUT_PULLUP);
  pinMode(BTN_ARM_PIN, INPUT_PULLUP);
  pinMode(BTN_RESET_PIN, INPUT_PULLUP);

  tft.initR(INITR_BLACKTAB);
  tft.setRotation(1);
  tftReady = true;

  showBootScreen();
  delay(1000);
  updateDisplayFast(true);

  Serial.println("ESP32 遥控器端启动");
  Serial.println("默认模式: 行驶模式");
  Serial.println("按键1=DRIVE，按键2=CLIMB，按键3=ARM，按键4=复位");
  Serial.println("等待车载 S3 回传 $DATA 遥测行");
}

void loop() {
  readHC12Telemetry();

  bool usbCommandSent = readUsbTestCommands();

  readModeButtons();

  int joyX = analogRead(JOY_X_PIN);
  int joyY = analogRead(JOY_Y_PIN);

  if (!usbCommandSent) {
    if (mode == MODE_DRIVE) {
      handleDriveMode(joyX, joyY);
    } else if (mode == MODE_CLIMB) {
      handleClimbMode(joyX, joyY);
    } else if (mode == MODE_ARM) {
      handleArmMode(joyX, joyY);
    }
  }

  updateDisplayFast(false);
}
