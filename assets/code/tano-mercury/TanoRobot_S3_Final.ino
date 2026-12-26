/*
  TanoRobot_S3_Final.ino

  车载端 ESP32-S3 最终整合版：
  - 使用 LEDC 原生 PWM 控制 4 个 360 舵机和 4 个 270 越障舵机
  - USB 串口和 HC-12 都可以控制车体
  - 小写机械臂命令通过串口转发给独立 ESP32 机械臂板
  - 越障舵机改为步进控制：每次收到 U/J/I/K 只移动一点，松开后保持当前位置
  - 轮流读取水质、溶解氧、土壤和浊度传感器
  - 每完成一轮采样，通过 HC-12 回传一行 $DATA 遥测数据
  - 每完成一轮采样，将同一组数据追加保存到 SPI SD 卡

  机械臂串口接线：
  - ESP32-S3 IO21(TX) -> 机械臂 ESP32 GPIO16(RX2)
  - 两块板 GND 必须共地
  - 可选回传：机械臂 ESP32 GPIO17(TX2) -> ESP32-S3 IO47(RX)

  RS485 自动收发模块接线：
  - RS485 模块 TXD -> ESP32-S3 IO17(RX)
  - RS485 模块 RXD -> ESP32-S3 IO18(TX)
  - RS485 模块 A/D+ -> 三个传感器 A
  - RS485 模块 B/D- -> 三个传感器 B
  - 所有模块、电源和 ESP32-S3 必须共地

  重要：
  RS485 使用 HardwareSerial(0)。Arduino IDE 必须设置：
  Tools -> USB CDC On Boot -> Enabled
  USB 调试使用 ESP32-S3 原生 USB CDC Serial，避免占用 UART0。

  SPI SD 卡接线：
  - SD MOSI -> ESP32-S3 IO35
  - SD SCK  -> ESP32-S3 IO36
  - SD MISO -> ESP32-S3 IO37
  - SD CS   -> ESP32-S3 IO38
  - SD VCC/GND 按模块规格连接，并和 ESP32-S3 共地
*/

#include <Arduino.h>
#include <SPI.h>
#include <SD.h>
#include <ctype.h>
#include <string.h>

#if !ARDUINO_USB_CDC_ON_BOOT
#warning "TanoRobot_S3_Final: 请在 Arduino IDE 开启 USB CDC On Boot，否则 UART0 RS485 会和 Serial 调试冲突。"
#endif

// ===================== 引脚和通道 =====================

const uint8_t DRIVE_PIN[4] = {4, 5, 6, 7};      // 左前、右前、左后、右后
const uint8_t CLIMB_PIN[4] = {8, 9, 11, 10};    // 左前、右前、左后、右后
const uint8_t DRIVE_CH[4] = {0, 1, 2, 3};
const uint8_t CLIMB_CH[4] = {4, 5, 6, 7};

const int HC12_RX = 15;
const int HC12_TX = 16;

const int ARM_UART_RX = 47;  // 可选回传，不接也不影响发送
const int ARM_UART_TX = 21;  // 发给机械臂 ESP32 的 RX2(GPIO16)

#define RS485_RX 17
#define RS485_TX 18

#define TURBIDITY_ADC_PIN 1

#define SD_MOSI 35
#define SD_SCK  36
#define SD_MISO 37
#define SD_CS   38

// ===================== 舵机参数 =====================

const int SERVO_HZ = 50;
const int SERVO_PERIOD_US = 1000000 / SERVO_HZ;
const int SERVO_MIN_US = 500;
const int SERVO_MAX_US = 2500;
const int SERVO_STOP_US = 1500;
const int LEDC_BITS = 14;

const int DRIVE_SPEED_US = 500;

const int CLIMB_MAX_DEG = 270;
const int CLIMB_LEVEL = 135;
const int CLIMB_STEP = 3;
const int CLIMB_MIN = 40;
const int CLIMB_MAX = 230;
const int CLIMB_DIR[4] = {1, -1, 1, -1};

// 当前越障角度：0=左前，1=右前，2=左后，3=右后
int climbAngle[4] = {
  CLIMB_LEVEL,
  CLIMB_LEVEL,
  CLIMB_LEVEL,
  CLIMB_LEVEL
};

// ===================== 全局状态 =====================

HardwareSerial HC12(1);

// UART2 专门用于车载 S3 -> 机械臂 ESP32 的串口链路。
// 后面如果 S3 再接 RS485，不要和这里复用同一个 UART2。
HardwareSerial ArmSerial(2);

// UART0 专门连接自动收发 TTL-RS485 模块。
// 必须在 Arduino IDE 中开启 USB CDC On Boot，Serial 才走原生 USB。
HardwareSerial RS485Serial(0);

// SD 卡使用独立 SPI 引脚，不占用 HC-12、机械臂或 RS485 串口。
SPIClass sdSPI;

char lastHandledCmd = 0;
unsigned long lastHeartbeatMs = 0;
const unsigned long CONTROL_TIMEOUT_MS = 500;
unsigned long lastValidControlMs = 0;
bool driveCommandActive = false;

const size_t HC12_LINE_BUFFER_SIZE = 32;
char hc12LineBuffer[HC12_LINE_BUFFER_SIZE];
size_t hc12LineLength = 0;

bool sdReady = false;
uint32_t dataSequence = 0;
const char *SD_DATA_FILE = "/robot_data_v2.csv";

// ===================== 传感器配置和状态 =====================

const uint32_t RS485_BAUD = 9600;
const unsigned long RESPONSE_TIMEOUT_MS = 500;
const unsigned long SENSOR_STEP_GAP_MS = 500;
const unsigned long SENSOR_CYCLE_PAUSE_MS = 6000;

const uint8_t WATER_ADDR = 0x01;
const uint8_t SOIL_ADDR = 0x02;
const uint8_t DO_ADDR = 0x09;

const uint16_t WATER_START_REG = 0x0001;
const uint16_t WATER_REG_COUNT = 0x000C;
const uint16_t DO_REG = 0x0014;
const uint16_t DO_REG_COUNT = 0x0001;

const float ADC_REF_VOLTAGE = 3.3;
const int ADC_MAX_RAW = 4095;
// AO 经 4.5k/4.5k 等值分压后接 IO1，因此还原 AO 电压时乘以 2。
const float TURB_R_TOP = 4500.0;
const float TURB_R_BOTTOM = 4500.0;
// 校准方法：万用表测得的 IO1 电压 / 串口显示的 ADC(IO1) 电压。
const float TURB_ADC_CAL_FACTOR = 1.0;
const int TURBIDITY_SAMPLE_COUNT = 30;

// NTU 仅为电压估算值，后续仍需用清水和标准浊度液重新标定。
const bool TURB_ENABLE_NTU = true;
const float TURB_SLOPE = -865.68;
const float TURB_ZERO_NTU_VOLTAGE_25C = 4.90;

struct SensorData {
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

  int turbRaw;
  float turbAdcVoltage;
  float turbVoltage;
  float turbNTU;
  int turbLevel;

  unsigned long updateMs;
};

SensorData sensorData = {};

enum SensorStep {
  STEP_WATER,
  STEP_DO,
  STEP_SOIL,
  STEP_TURBIDITY,
  STEP_SEND_TELEMETRY
};

SensorStep sensorStep = STEP_WATER;
unsigned long nextSensorStepMs = 0;

enum ModbusError {
  MODBUS_OK,
  MODBUS_TIMEOUT,
  MODBUS_PARTIAL,
  MODBUS_CRC_ERROR,
  MODBUS_ADDR_ERROR,
  MODBUS_FUNC_ERROR,
  MODBUS_BYTE_COUNT_ERROR
};

ModbusError lastModbusError = MODBUS_OK;

// ===================== PWM 基础函数 =====================

uint32_t pulseUsToDuty(int pulseUs) {
  pulseUs = constrain(pulseUs, SERVO_MIN_US, SERVO_MAX_US);
  const uint32_t maxDuty = (1UL << LEDC_BITS) - 1;
  return (uint32_t)((uint64_t)pulseUs * maxDuty / SERVO_PERIOD_US);
}

void writeServoUs(uint8_t channel, int pulseUs) {
  ledcWrite(channel, pulseUsToDuty(pulseUs));
}

int drivePulse(int command) {
  if (command > 0) return SERVO_STOP_US + DRIVE_SPEED_US;
  if (command < 0) return SERVO_STOP_US - DRIVE_SPEED_US;
  return SERVO_STOP_US;
}

int angleToUs(int angle) {
  angle = constrain(angle, 0, CLIMB_MAX_DEG);
  return map(angle, 0, CLIMB_MAX_DEG, SERVO_MIN_US, SERVO_MAX_US);
}

int applyClimbDir(int angle, int dir) {
  angle = constrain(angle, 0, CLIMB_MAX_DEG);
  return dir < 0 ? CLIMB_MAX_DEG - angle : angle;
}

void setupPwmGroup(const uint8_t pins[], const uint8_t channels[], int count) {
  for (int i = 0; i < count; i++) {
    ledcSetup(channels[i], SERVO_HZ, LEDC_BITS);
    ledcAttachPin(pins[i], channels[i]);
    writeServoUs(channels[i], SERVO_STOP_US);
  }
}

void setupAllPwm() {
  setupPwmGroup(DRIVE_PIN, DRIVE_CH, 4);
  setupPwmGroup(CLIMB_PIN, CLIMB_CH, 4);
}

// ===================== 动作函数 =====================

void writeDrive(int fl, int fr, int rl, int rr) {
  const int cmd[4] = {fl, fr, rl, rr};
  for (int i = 0; i < 4; i++) {
    writeServoUs(DRIVE_CH[i], drivePulse(cmd[i]));
  }
}

void driveStop() {
  writeDrive(0, 0, 0, 0);
}

void writeClimbOne(int index, int angle) {
  angle = constrain(angle, CLIMB_MIN, CLIMB_MAX);
  int realAngle = applyClimbDir(angle, CLIMB_DIR[index]);
  writeServoUs(CLIMB_CH[index], angleToUs(realAngle));
}

void setClimbAngle(int index, int angle) {
  climbAngle[index] = constrain(angle, CLIMB_MIN, CLIMB_MAX);
  writeClimbOne(index, climbAngle[index]);
}

void stepClimbPair(int first, int second, int delta) {
  driveStop();
  setClimbAngle(first, climbAngle[first] + delta);
  setClimbAngle(second, climbAngle[second] + delta);

  Serial.print("越障步进: ");
  Serial.print(first);
  Serial.print("/");
  Serial.print(second);
  Serial.print(" delta=");
  Serial.print(delta);
  Serial.print(" angle=");
  Serial.print(climbAngle[first]);
  Serial.print("/");
  Serial.println(climbAngle[second]);
}

void climbAllLevelNoPrint() {
  for (int i = 0; i < 4; i++) {
    setClimbAngle(i, CLIMB_LEVEL);
  }
}

void driveForward() {
  Serial.println("F: 前进");
  writeDrive(1, -1, 1, -1);
}

void driveBackward() {
  Serial.println("B: 后退");
  writeDrive(-1, 1, -1, 1);
}

void turnLeft() {
  Serial.println("L: 左转");
  writeDrive(-1, -1, -1, -1);
}

void turnRight() {
  Serial.println("R: 右转");
  writeDrive(1, 1, 1, 1);
}

void frontClimbUp() {
  stepClimbPair(0, 1, -CLIMB_STEP);
  Serial.println("U: 前越障上抬一点");
}

void frontClimbDown() {
  stepClimbPair(0, 1, CLIMB_STEP);
  Serial.println("J: 前越障下放一点");
}

void frontClimbLevel() {
  driveStop();
  setClimbAngle(0, CLIMB_LEVEL);
  setClimbAngle(1, CLIMB_LEVEL);
  Serial.println("H: 前越障回水平");
}

void rearClimbUp() {
  stepClimbPair(2, 3, CLIMB_STEP);
  Serial.println("I: 后越障上抬一点");
}

void rearClimbDown() {
  stepClimbPair(2, 3, -CLIMB_STEP);
  Serial.println("K: 后越障下放一点");
}

void rearClimbLevel() {
  driveStop();
  setClimbAngle(2, CLIMB_LEVEL);
  setClimbAngle(3, CLIMB_LEVEL);
  Serial.println("N: 后越障回水平");
}

void climbAllLevel() {
  driveStop();
  climbAllLevelNoPrint();
  Serial.println("C: 四个越障舵机回水平");
}

void resetAll() {
  driveStop();
  climbAllLevelNoPrint();
  lastHandledCmd = 0;
  Serial.println("X: 全部复位完成");
}

// ===================== 命令处理 =====================

void printHelp() {
  Serial.println();
  Serial.println("可用命令:");
  Serial.println("F 前进, B 后退, L 左转, R 右转, S 停止");
  Serial.println("U 前越障上抬一点, J 前越障下放一点, H 前越障回水平");
  Serial.println("I 后越障上抬一点, K 后越障下放一点, N 后越障回水平");
  Serial.println("C 四个越障舵机回水平, X 全部复位, ? 查看帮助");
  Serial.println("机械臂小写转发: a 左转, d 右转, w 上抬, s 下放, z 复位, p 打印角度");
  Serial.println("注意: 大写 S 是车体停止，小写 s 是机械臂大臂下放");
  Serial.println();
}

bool isValidCommand(char cmd) {
  return strchr("FBLRSUJHIKNCX?", cmd) != nullptr;
}

bool isArmCommand(char cmd) {
  return strchr("adwszp", cmd) != nullptr;
}

bool isDrivingCommand(char cmd) {
  return cmd == 'F' || cmd == 'B' || cmd == 'L' || cmd == 'R';
}

bool commandStopsDrive(char cmd) {
  return strchr("SUJHIKNCX", cmd) != nullptr;
}

bool commandCanRepeat(char cmd) {
  return cmd == 'S' || cmd == 'X' || cmd == '?' ||
         cmd == 'U' || cmd == 'J' || cmd == 'I' || cmd == 'K';
}

void forwardArmCommand(char cmd) {
  char armCmd = (char)toupper((unsigned char)cmd);
  ArmSerial.write(armCmd);

  Serial.print("[ARM] 转发机械臂命令: ");
  Serial.print(cmd);
  Serial.print(" -> ");
  Serial.println(armCmd);
}

void handleCommand(char cmd) {
  switch (cmd) {
    case 'F': driveForward(); break;
    case 'B': driveBackward(); break;
    case 'L': turnLeft(); break;
    case 'R': turnRight(); break;
    case 'S': driveStop(); Serial.println("S: 停止"); break;
    case 'U': frontClimbUp(); break;
    case 'J': frontClimbDown(); break;
    case 'H': frontClimbLevel(); break;
    case 'I': rearClimbUp(); break;
    case 'K': rearClimbDown(); break;
    case 'N': rearClimbLevel(); break;
    case 'C': climbAllLevel(); break;
    case 'X': resetAll(); break;
    case '?': printHelp(); break;
  }
}

void processCommandChar(char rawCmd, const char *source, bool stopOnInvalid) {
  if (rawCmd == '\n' || rawCmd == '\r' || rawCmd == ' ') return;

  if (isArmCommand(rawCmd)) {
    Serial.print("[");
    Serial.print(source);
    Serial.print("] 收到机械臂小写命令: ");
    Serial.println(rawCmd);
    forwardArmCommand(rawCmd);
    return;
  }

  char cmd = (char)toupper((unsigned char)rawCmd);
  if (!isValidCommand(cmd)) {
    Serial.print("[");
    Serial.print(source);
    Serial.print("] 无效字符: ");
    Serial.println(rawCmd);

    if (stopOnInvalid) {
      driveStop();
      driveCommandActive = false;
      lastHandledCmd = 0;
      Serial.println("[SAFE] HC-12 收到无效命令，已安全停止");
    }

    return;
  }

  Serial.print("[");
  Serial.print(source);
  Serial.print("] 收到: ");
  Serial.println(cmd);

  if (isDrivingCommand(cmd)) {
    lastValidControlMs = millis();
    driveCommandActive = true;
  }

  if (!commandCanRepeat(cmd) && cmd == lastHandledCmd) return;
  lastHandledCmd = cmd;

  if (commandStopsDrive(cmd)) {
    driveCommandActive = false;
  }

  handleCommand(cmd);
}

void readOneCommand(Stream &port, const char *source) {
  if (port.available() <= 0) return;

  char rawCmd = port.read();
  processCommandChar(rawCmd, source, false);
}

void processHC12Line() {
  if (strncmp(hc12LineBuffer, "$CMD,", 5) != 0) {
    Serial.print("[HC12] 忽略非命令行: ");
    Serial.println(hc12LineBuffer);
    return;
  }

  char rawCmd = hc12LineBuffer[5];
  if (rawCmd == '\0') {
    Serial.println("[HC12] $CMD 行缺少命令字符");
    driveStop();
    driveCommandActive = false;
    lastHandledCmd = 0;
    Serial.println("[SAFE] HC-12 命令为空，已安全停止");
    return;
  }

  processCommandChar(rawCmd, "HC12", true);
}

void readHC12CommandLine() {
  while (HC12.available() > 0) {
    char c = HC12.read();

    if (c == '\r') {
      continue;
    }

    if (c == '\n') {
      if (hc12LineLength > 0) {
        hc12LineBuffer[hc12LineLength] = '\0';
        processHC12Line();
        hc12LineLength = 0;
      }

      continue;
    }

    if (c == '$') {
      hc12LineLength = 0;
      hc12LineBuffer[hc12LineLength++] = c;
      continue;
    }

    if (hc12LineLength < HC12_LINE_BUFFER_SIZE - 1) {
      hc12LineBuffer[hc12LineLength++] = c;
    } else {
      hc12LineLength = 0;
      Serial.println("[HC12] 命令行过长，已丢弃");
    }
  }
}

void serviceControlTimeout() {
  if (!driveCommandActive) return;

  if (millis() - lastValidControlMs > CONTROL_TIMEOUT_MS) {
    driveStop();
    driveCommandActive = false;
    lastHandledCmd = 0;
    Serial.println("[SAFE] 超过 500ms 未收到新的 F/B/L/R 行驶命令，自动停止");
  }
}

void serviceControlCommands() {
  readOneCommand(Serial, "USB");
  readHC12CommandLine();
  serviceControlTimeout();
}

// ===================== SPI SD 卡保存 =====================

void setupSDCard() {
  Serial.println();
  Serial.println("[SD] 准备初始化 SPI SD 卡");
  Serial.println("[SD] MOSI=35, SCK=36, MISO=37, CS=38");
  Serial.print("[SD] 数据文件: ");
  Serial.println(SD_DATA_FILE);

  delay(1500);

  pinMode(SD_CS, OUTPUT);
  digitalWrite(SD_CS, HIGH);
  sdSPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);

  bool initOk = false;

  for (int attempt = 1; attempt <= 3; attempt++) {
    Serial.print("[SD] 初始化尝试 ");
    Serial.print(attempt);
    Serial.println("/3，SPI 频率=1000000Hz");

    if (SD.begin(SD_CS, sdSPI, 1000000)) {
      initOk = true;
      break;
    }

    Serial.println("[SD] 本次初始化失败，500ms 后重试");
    delay(500);
  }

  if (!initOk) {
    sdReady = false;
    Serial.print("[SD] 初始化失败，文件不可用: ");
    Serial.println(SD_DATA_FILE);
    Serial.println("[SD] 小车控制、传感器读取和 HC-12 仍会继续运行");
    return;
  }

  File dataFile = SD.open(SD_DATA_FILE, FILE_APPEND);

  if (!dataFile) {
    sdReady = false;
    Serial.print("[SD] 无法创建或打开 ");
    Serial.println(SD_DATA_FILE);
    Serial.println("[SD] 小车其他功能不受影响");
    return;
  }

  bool headerWriteFailed = false;

  if (dataFile.size() == 0) {
    dataFile.println(
      "seq,millis,waterTemp,waterPH,waterEC,do,"
      "soilTemp,soilHumi,soilEC,soilPH,"
      "turbRaw,turbVoltage,turbAdcVoltage,turbNTU,turbLevel,"
      "waterOk,doOk,soilOk,turbOk"
    );

    if (dataFile.getWriteError()) {
      headerWriteFailed = true;
      Serial.println("[SD] CSV 表头写入失败");
    } else {
      Serial.println("[SD] 已创建 CSV 表头");
    }
  }

  dataFile.close();

  if (headerWriteFailed) {
    sdReady = false;
    Serial.println("[SD] 已停用本次 SD 保存，小车其他功能继续运行");
    return;
  }

  sdReady = true;
  Serial.print("[SD] 初始化成功，文件: ");
  Serial.println(SD_DATA_FILE);
}

void appendSensorDataToSD() {
  // 每完成一轮采样就增加序号，即使 SD 暂时不可用也不阻塞主流程。
  dataSequence++;

  if (!sdReady) {
    return;
  }

  // SD 写入前后都处理一次控制命令，保持遥控优先。
  serviceControlCommands();

  File dataFile = SD.open(SD_DATA_FILE, FILE_APPEND);

  if (!dataFile) {
    Serial.println("[SD] 本轮打开 CSV 失败，跳过保存");
    serviceControlCommands();
    return;
  }

  char csvLine[280];
  snprintf(
    csvLine,
    sizeof(csvLine),
    "%lu,%lu,%.1f,%.2f,%lu,%.2f,"
    "%.1f,%.1f,%u,%.1f,%d,%.3f,%.3f,%.1f,%d,%d,%d,%d,%d",
    (unsigned long)dataSequence,
    millis(),
    sensorData.waterTemp,
    sensorData.waterPH,
    (unsigned long)sensorData.waterEC,
    sensorData.dissolvedOxygen,
    sensorData.soilTemp,
    sensorData.soilHumi,
    sensorData.soilEC,
    sensorData.soilPH,
    sensorData.turbRaw,
    sensorData.turbVoltage,
    sensorData.turbAdcVoltage,
    sensorData.turbNTU,
    sensorData.turbLevel,
    sensorData.waterOk ? 1 : 0,
    sensorData.doOk ? 1 : 0,
    sensorData.soilOk ? 1 : 0,
    sensorData.turbOk ? 1 : 0
  );

  size_t written = dataFile.println(csvLine);
  bool writeFailed = written == 0 || dataFile.getWriteError();
  dataFile.close();

  if (writeFailed) {
    Serial.println("[SD] 本轮 CSV 写入失败，程序继续运行");
  } else {
    Serial.print("[SD] 已保存第 ");
    Serial.print(dataSequence);
    Serial.println(" 组传感器数据");
  }

  serviceControlCommands();
}

// ===================== Modbus RTU 工具函数 =====================

uint16_t modbusCRC16(const uint8_t *data, uint8_t len) {
  uint16_t crc = 0xFFFF;

  for (uint8_t i = 0; i < len; i++) {
    crc ^= data[i];

    for (uint8_t bit = 0; bit < 8; bit++) {
      if (crc & 0x0001) {
        crc = (crc >> 1) ^ 0xA001;
      } else {
        crc >>= 1;
      }
    }
  }

  return crc;
}

void printHexFrame(const uint8_t *data, int len) {
  for (int i = 0; i < len; i++) {
    if (data[i] < 0x10) Serial.print("0");
    Serial.print(data[i], HEX);
    Serial.print(" ");
  }
  Serial.println();
}

bool readRegisters(
  uint8_t slaveAddr,
  uint16_t startReg,
  uint16_t regCount,
  uint16_t *outRegs
) {
  lastModbusError = MODBUS_OK;

  uint8_t request[8];
  request[0] = slaveAddr;
  request[1] = 0x03;
  request[2] = highByte(startReg);
  request[3] = lowByte(startReg);
  request[4] = highByte(regCount);
  request[5] = lowByte(regCount);

  uint16_t requestCRC = modbusCRC16(request, 6);
  request[6] = lowByte(requestCRC);
  request[7] = highByte(requestCRC);

  while (RS485Serial.available() > 0) {
    RS485Serial.read();
  }

  Serial.print("[RS485] TX 0x");
  if (slaveAddr < 0x10) Serial.print("0");
  Serial.print(slaveAddr, HEX);
  Serial.print(": ");
  printHexFrame(request, 8);

  RS485Serial.write(request, sizeof(request));
  RS485Serial.flush();

  const int expectedLen = 5 + regCount * 2;
  uint8_t response[64];
  int responseLen = 0;
  unsigned long startMs = millis();

  while (millis() - startMs < RESPONSE_TIMEOUT_MS) {
    // Modbus 等待期间仍优先处理遥控和 USB 命令。
    serviceControlCommands();

    while (RS485Serial.available() > 0 &&
           responseLen < (int)sizeof(response)) {
      response[responseLen++] = RS485Serial.read();

      if (responseLen >= expectedLen) break;
      if (responseLen >= 5 && (response[1] & 0x80)) break;
    }

    if (responseLen >= expectedLen) break;
    if (responseLen >= 5 && (response[1] & 0x80)) break;
    yield();
  }

  if (responseLen == 0) {
    lastModbusError = MODBUS_TIMEOUT;
    Serial.print("[RS485] 地址 0x");
    if (slaveAddr < 0x10) Serial.print("0");
    Serial.println(slaveAddr, HEX);
    Serial.println("[RS485] 读取超时，继续下一个传感器");
    return false;
  }

  Serial.print("[RS485] RX: ");
  printHexFrame(response, responseLen);

  if (responseLen >= 5 && (response[1] & 0x80)) {
    lastModbusError = MODBUS_FUNC_ERROR;
    Serial.print("[RS485] Modbus 异常码: 0x");
    Serial.println(response[2], HEX);
    return false;
  }

  if (responseLen < expectedLen) {
    lastModbusError = MODBUS_PARTIAL;
    Serial.print("[RS485] 响应不完整，收到字节数: ");
    Serial.println(responseLen);
    return false;
  }

  uint16_t calculatedCRC = modbusCRC16(response, expectedLen - 2);
  uint16_t receivedCRC =
    response[expectedLen - 2] |
    ((uint16_t)response[expectedLen - 1] << 8);

  if (calculatedCRC != receivedCRC) {
    lastModbusError = MODBUS_CRC_ERROR;
    Serial.println("[RS485] CRC 错误");
    return false;
  }

  if (response[0] != slaveAddr) {
    lastModbusError = MODBUS_ADDR_ERROR;
    Serial.println("[RS485] 返回地址错误");
    return false;
  }

  if (response[1] != 0x03) {
    lastModbusError = MODBUS_FUNC_ERROR;
    Serial.println("[RS485] 返回功能码错误");
    return false;
  }

  if (response[2] != regCount * 2) {
    lastModbusError = MODBUS_BYTE_COUNT_ERROR;
    Serial.println("[RS485] 返回数据字节数错误");
    return false;
  }

  for (uint16_t i = 0; i < regCount; i++) {
    int dataIndex = 3 + i * 2;
    outRegs[i] =
      ((uint16_t)response[dataIndex] << 8) |
      response[dataIndex + 1];
  }

  return true;
}

// ===================== 传感器读取函数 =====================

float parseSignedTemp10(uint16_t raw) {
  return ((int16_t)raw) / 10.0;
}

bool readWaterSensor() {
  uint16_t regs[WATER_REG_COUNT];

  Serial.println();
  Serial.println("[传感器] 读取水质 0x01");

  sensorData.waterOk =
    readRegisters(WATER_ADDR, WATER_START_REG, WATER_REG_COUNT, regs);

  if (!sensorData.waterOk) {
    Serial.println("[传感器] 水质读取失败");
    return false;
  }

  sensorData.waterTemp = regs[0] / 10.0;
  sensorData.waterPH = regs[2] / 100.0;
  sensorData.waterEC = ((uint32_t)regs[9] << 16) | regs[10];
  sensorData.updateMs = millis();

  Serial.print("水温: ");
  Serial.print(sensorData.waterTemp, 1);
  Serial.print(" C, pH: ");
  Serial.print(sensorData.waterPH, 2);
  Serial.print(", EC: ");
  Serial.print(sensorData.waterEC);
  Serial.println(" uS/cm");
  return true;
}

bool readDOSensor() {
  uint16_t regs[DO_REG_COUNT];

  Serial.println();
  Serial.println("[传感器] 读取溶解氧 0x09");

  sensorData.doOk = readRegisters(DO_ADDR, DO_REG, DO_REG_COUNT, regs);

  if (!sensorData.doOk) {
    Serial.println("[传感器] DO 读取失败，继续下一项");
    return false;
  }

  sensorData.dissolvedOxygen = regs[0] / 100.0;
  sensorData.updateMs = millis();

  Serial.print("DO: ");
  Serial.print(sensorData.dissolvedOxygen, 2);
  Serial.println(" mg/L");
  return true;
}

bool readSoilSensor() {
  uint16_t regs[8];

  Serial.println();
  Serial.println("[传感器] 读取土壤 0x02");

  sensorData.soilOk =
    readRegisters(SOIL_ADDR, 0x0000, 0x0008, regs);

  if (!sensorData.soilOk) {
    Serial.println("[传感器] 土壤读取失败，继续下一项");
    return false;
  }

  sensorData.soilTemp = parseSignedTemp10(regs[0]);
  sensorData.soilHumi = regs[1] / 10.0;
  sensorData.soilEC = regs[2];
  sensorData.soilPH = regs[7] / 10.0;
  sensorData.updateMs = millis();

  Serial.print("土壤温度: ");
  Serial.print(sensorData.soilTemp, 1);
  Serial.print(" C, 湿度: ");
  Serial.print(sensorData.soilHumi, 1);
  Serial.print(" %, EC: ");
  Serial.print(sensorData.soilEC);
  Serial.print(", pH: ");
  Serial.println(sensorData.soilPH, 1);

  Serial.print("扩展数据 Salt/N/P/K: ");
  Serial.print(regs[3]);
  Serial.print("/");
  Serial.print(regs[4]);
  Serial.print("/");
  Serial.print(regs[5]);
  Serial.print("/");
  Serial.println(regs[6]);
  return true;
}

int getTurbidityLevel(float aoVoltage) {
  if (aoVoltage >= 2.96) return 1;
  if (aoVoltage >= 2.64) return 2;
  if (aoVoltage >= 1.84) return 3;
  return 4;
}

float estimateTurbidityNTU(float aoVoltage) {
  float k = 865.68 * TURB_ZERO_NTU_VOLTAGE_25C;
  float ntu = TURB_SLOPE * aoVoltage + k;

  if (ntu < 0) ntu = 0;
  if (ntu > 1000) ntu = 1000;

  return ntu;
}

bool readTurbiditySensor() {
  uint32_t rawSum = 0;

  Serial.println();
  Serial.println("[传感器] 读取浊度 ADC IO1");

  // 丢弃通道切换后的第一次读数，让 ADC 输入先稳定下来。
  analogRead(TURBIDITY_ADC_PIN);
  delay(5);

  for (int i = 0; i < TURBIDITY_SAMPLE_COUNT; i++) {
    rawSum += analogRead(TURBIDITY_ADC_PIN);
    serviceControlCommands();
    delay(2);
  }

  sensorData.turbRaw =
    (rawSum + TURBIDITY_SAMPLE_COUNT / 2) /
    TURBIDITY_SAMPLE_COUNT;
  sensorData.turbAdcVoltage =
    sensorData.turbRaw * ADC_REF_VOLTAGE /
    ADC_MAX_RAW * TURB_ADC_CAL_FACTOR;
  sensorData.turbVoltage =
    sensorData.turbAdcVoltage *
    (TURB_R_TOP + TURB_R_BOTTOM) /
    TURB_R_BOTTOM;
  sensorData.turbLevel = getTurbidityLevel(sensorData.turbVoltage);

  if (TURB_ENABLE_NTU) {
    sensorData.turbNTU = estimateTurbidityNTU(sensorData.turbVoltage);
  } else {
    sensorData.turbNTU = 0;
  }

  sensorData.turbOk = true;
  sensorData.updateMs = millis();

  Serial.print("Raw: ");
  Serial.print(sensorData.turbRaw);
  Serial.print(", ADC(IO1): ");
  Serial.print(sensorData.turbAdcVoltage, 3);
  Serial.print(" V, AO: ");
  Serial.print(sensorData.turbVoltage, 3);
  Serial.print(" V, Level: ");
  Serial.print(sensorData.turbLevel);
  Serial.print(", NTU_est: ");
  Serial.println(sensorData.turbNTU, 1);
  return true;
}

// ===================== HC-12 遥测回传 =====================

void sendTelemetry() {
  char line[280];

  snprintf(
    line,
    sizeof(line),
    "$DATA,WT=%.1f,WPH=%.2f,WEC=%lu,DO=%.2f,"
    "ST=%.1f,SH=%.1f,SEC=%u,SPH=%.1f,"
    "TURB=%.2f,TNTU=%.1f,TLV=%d,"
    "OKW=%d,OKD=%d,OKS=%d,OKT=%d",
    sensorData.waterTemp,
    sensorData.waterPH,
    (unsigned long)sensorData.waterEC,
    sensorData.dissolvedOxygen,
    sensorData.soilTemp,
    sensorData.soilHumi,
    sensorData.soilEC,
    sensorData.soilPH,
    sensorData.turbVoltage,
    sensorData.turbNTU,
    sensorData.turbLevel,
    sensorData.waterOk ? 1 : 0,
    sensorData.doOk ? 1 : 0,
    sensorData.soilOk ? 1 : 0,
    sensorData.turbOk ? 1 : 0
  );

  HC12.println(line);
  Serial.println();
  Serial.println("[HC12] 回传遥测:");
  Serial.println(line);
}

// ===================== 分步传感器状态机 =====================

void runSensorStateMachine() {
  unsigned long now = millis();
  if ((long)(now - nextSensorStepMs) < 0) return;

  switch (sensorStep) {
    case STEP_WATER:
      readWaterSensor();
      sensorStep = STEP_DO;
      nextSensorStepMs = millis() + SENSOR_STEP_GAP_MS;
      break;

    case STEP_DO:
      readDOSensor();
      sensorStep = STEP_SOIL;
      nextSensorStepMs = millis() + SENSOR_STEP_GAP_MS;
      break;

    case STEP_SOIL:
      readSoilSensor();
      sensorStep = STEP_TURBIDITY;
      nextSensorStepMs = millis() + SENSOR_STEP_GAP_MS;
      break;

    case STEP_TURBIDITY:
      readTurbiditySensor();
      sensorStep = STEP_SEND_TELEMETRY;
      nextSensorStepMs = millis() + SENSOR_STEP_GAP_MS;
      break;

    case STEP_SEND_TELEMETRY:
      sendTelemetry();
      appendSensorDataToSD();
      sensorStep = STEP_WATER;
      nextSensorStepMs = millis() + SENSOR_CYCLE_PAUSE_MS;
      break;
  }
}

// ===================== Arduino 入口 =====================

void setup() {
  Serial.begin(115200);
  delay(3000);

  Serial.println();
  Serial.println("========== TanoRobot_S3_Final start ==========");

  setupSDCard();

  setupAllPwm();
  driveStop();
  climbAllLevelNoPrint();

  HC12.begin(9600, SERIAL_8N1, HC12_RX, HC12_TX);
  ArmSerial.begin(115200, SERIAL_8N1, ARM_UART_RX, ARM_UART_TX);
  RS485Serial.begin(RS485_BAUD, SERIAL_8N1, RS485_RX, RS485_TX);

  pinMode(TURBIDITY_ADC_PIN, INPUT);
  analogReadResolution(12);
  analogSetPinAttenuation(TURBIDITY_ADC_PIN, ADC_11db);

  Serial.println("LEDC PWM 初始化完成");
  Serial.println("HC-12: RX=GPIO15, TX=GPIO16, 波特率=9600");
  Serial.println("机械臂串口: TX=GPIO21, RX=GPIO47, 波特率=115200");
  Serial.println("RS485 UART0: RX=GPIO17, TX=GPIO18, 波特率=9600");
  Serial.println("浊度 ADC: GPIO1");
  Serial.println("SD SPI: MOSI=35, SCK=36, MISO=37, CS=38");
  Serial.println("重要: Arduino IDE 的 USB CDC On Boot 必须设为 Enabled");

  nextSensorStepMs = millis() + 1000;

  Serial.println("========== setup 完成，进入 loop ==========");
  printHelp();
}

void loop() {
  // 每轮最先处理控制命令，传感器状态机随后只执行当前一步。
  serviceControlCommands();
  runSensorStateMachine();
  serviceControlCommands();

  if (millis() - lastHeartbeatMs >= 3000) {
    lastHeartbeatMs = millis();
    Serial.println("主程序运行中: 控制优先，传感器分步轮询...");
  }
}
