#include "ClimberKinematics.h"
#include "ESP32NOW_Receiver.h"
// #include "ESP32ADC1Voltage.h"
// #include "JY61P_Sensor.h"
#include "LobotServoController.h"
#include "RobotRemoteControl.h"
#include "RobotWebControlService.h"

#include <WiFi.h>

#if __has_include(<esp_arduino_version.h>)
#include <esp_arduino_version.h>
#endif

#include <freertos/FreeRTOS.h>
#include <freertos/queue.h>
#include <freertos/task.h>

#include <stdio.h>
#include <string.h>
#include <math.h>

using namespace ClimberKinematics;

constexpr int Servo_Rx_Pin = 18;
constexpr int Servo_Tx_Pin = 17;
constexpr uint32_t Servo_Baud = 9600;
// constexpr int UART2_Rx_Pin = 16;
// constexpr int UART2_Tx_Pin = 15;
// constexpr uint32_t UART2_Baud = 115200;
constexpr uint32_t Debug_Baud = 921600; // 提高波特率减少串口卡顿
constexpr size_t Command_Buffer_Size = 128;
constexpr uint16_t Home_Move_Time = 1500;
constexpr uint16_t Gait_Min_Cycle_Time = 4000;
constexpr double Gait_Drag_Distance = 15.0;
constexpr double Gait_Drag_Down_Distance = 15.0;
constexpr double Gait_Drag_Y_Distance = 15.0;
// Positive local offsets used to release the microspine foot after engagement.
constexpr double Gait_Disengage_X_Distance = 70.0;
constexpr double Gait_Disengage_Y_Distance = 70.0;
constexpr double Gait_Disengage_Z_Distance = 70.0;

/*
// Pressure sensor configuration: P1/P2=LF, P3/P4=LB, P5/P6=RF, P7/P8=RB.
constexpr uint8_t ADC1_PINS[ESP32ADC1_CHANNEL_COUNT] = {1, 2, 4, 5, 6, 7, 8, 9};
constexpr uint8_t ADC_SAMPLES_PER_CHANNEL = 8;
constexpr uint32_t ADC_SAMPLE_PERIOD_MS = 50;
constexpr uint32_t PRESSURE_SERIAL_OUTPUT_PERIOD_MS = 500;
constexpr uint8_t PRESSURE_MEDIAN_WINDOW_SIZE = 5;
constexpr float KALMAN_PROCESS_NOISE = 5.0f;
constexpr float KALMAN_MEASUREMENT_NOISE = 100.0f;
constexpr float SENSOR_ZERO_VOLTAGE = 0.0f;
constexpr float SENSOR_FULL_SCALE_VOLTAGE = 3.3f;
constexpr float SENSOR_FULL_SCALE_PRESSURE_G = 2000.0f;

// JY61P I2C configuration.
constexpr int JY61P_SDA_PIN = 41;
constexpr int JY61P_SCL_PIN = 42;
constexpr uint32_t JY61P_I2C_FREQUENCY_HZ = 400000;
constexpr uint8_t JY61P_I2C_ADDRESS = 0x50;
constexpr uint32_t JY61P_SAMPLE_PERIOD_MS = 200;
constexpr uint32_t JY61P_SERIAL_OUTPUT_PERIOD_MS = 500;
*/

// ESP-NOW receiver configuration.
constexpr uint8_t ESP32NOW_ONBOARD_LED_PIN = 48;
constexpr bool ESP32NOW_LED_ACTIVE_HIGH = true;
constexpr uint32_t ESP32NOW_COMMAND_TIMEOUT_MS = 500;
// Leave this false until the controller MAC address is verified over USB Serial.
constexpr bool ESP32NOW_USE_SENDER_MAC_FILTER = false;
constexpr uint8_t ESP32NOW_ALLOWED_SENDER_MAC[6] = {
    0x74, 0x4D, 0xBD, 0x22, 0x81, 0xA4};

// Wi-Fi access-point configuration. ESP-NOW shares this Wi-Fi channel.
constexpr char WIFI_AP_SSID[] = "DavidGOGOGO";
constexpr char WIFI_AP_PASSWORD[] = "DavidGOGOGO";
constexpr char WIFI_LOCAL_DOMAIN[] = "DavidGOGOGO.ai";
constexpr uint8_t WIFI_AP_CHANNEL = 1;
constexpr uint8_t WIFI_CONTROL_ONBOARD_LED_PIN = 48;
constexpr bool WIFI_CONTROL_LED_ACTIVE_HIGH = true;
// Both modules maintain independent state; the ESP-NOW task owns GPIO48 output.
constexpr bool WIFI_CONTROL_LED_OUTPUT_ENABLED = false;
constexpr uint8_t STATUS_LED_BRIGHTNESS = 24;
constexpr uint32_t STATUS_LED_BLINK_PERIOD_MS = 500;

// FreeRTOS task and queue configuration. ESP32-S3 provides Core 0 and Core 1.
constexpr BaseType_t ROBOT_CONTROL_CORE = 1;
// constexpr BaseType_t PRESSURE_ACQUISITION_CORE = 0;
// constexpr uint8_t PRESSURE_QUEUE_LENGTH = 3;
// constexpr uint8_t JY61P_QUEUE_LENGTH = 3;
constexpr uint32_t ROBOT_TASK_STACK_SIZE = 8192;
// constexpr uint32_t PRESSURE_TASK_STACK_SIZE = 4096;
// constexpr uint32_t JY61P_TASK_STACK_SIZE = 4096;
// constexpr uint32_t ESP32NOW_TASK_STACK_SIZE = 4096;
// constexpr uint32_t WIFI_CONTROL_TASK_STACK_SIZE = 6144;
constexpr UBaseType_t ROBOT_TASK_PRIORITY = 2;
// constexpr UBaseType_t ESP32NOW_TASK_PRIORITY = 4;
// constexpr UBaseType_t WIFI_CONTROL_TASK_PRIORITY = 3;
// constexpr UBaseType_t PRESSURE_TASK_PRIORITY = 2;
// constexpr UBaseType_t JY61P_TASK_PRIORITY = 1;

const ServoIds Servo_Ids_LF = {1, 2, 3};
const ServoIds Servo_Ids_LB = {4, 5, 6};
const ServoIds Servo_Ids_RF = {7, 8, 9};
const ServoIds Servo_Ids_RB = {10, 11, 12};

struct ServoDirections {
  int8_t theta1;
  int8_t theta2;
  int8_t theta3;
};

// 舵机方向设置：1 为正向，-1 为反向
// 4号舵机对应 LB 的 theta1
const ServoDirections Servo_Dir_LF = {1, 1, 1};
const ServoDirections Servo_Dir_LB = {1, -1, -1}; 
const ServoDirections Servo_Dir_RF = {1, 1, -1};
const ServoDirections Servo_Dir_RB = {1, 1, 1};

uint16_t Apply_Direction(uint16_t pos, int8_t dir) {
  return dir == 1 ? pos : 1000 - pos;
}

const Parameters Robot_Parameters = {
  64.19,
  102.20,
  108.56,
  Degrees_To_Radians(-33.66),
  Degrees_To_Radians(-73.76)
};

const JointLimits Servo_Limits = {
  {Degrees_To_Radians(-120.0),
   Degrees_To_Radians(-120.0),
   Degrees_To_Radians(-120.0)},
  {Degrees_To_Radians(120.0),
   Degrees_To_Radians(120.0),
   Degrees_To_Radians(120.0)}
};

const JointAngles Initial_Joints = {
  Degrees_To_Radians(0.0),
  Degrees_To_Radians(0.0),
  Degrees_To_Radians(0.0)
};

const CartesianPosition Home_Target = {0.0, 180.0, -40.0};

enum LegIdentifier : uint8_t {
  LEG_INVALID = 0,
  LEG_LF,
  LEG_LB,
  LEG_RF,
  LEG_RB
};

enum GaitPhase : uint8_t {
  GAIT_IDLE = 0,
  GAIT_BODY_SHIFT,
  GAIT_LIFT,
  GAIT_SWING,
  GAIT_LOWER,
  GAIT_ENGAGE_DRAG,
  GAIT_DISENGAGE
};

struct GaitParameters {
  double stepHeight;
  double stepLength;
  uint16_t gaitCycleTimeMs;
  ClimberKinematics::GaitDirection direction;
};

struct GaitState {
  bool active;
  bool stopRequested;
  uint8_t activeLegIndex;
  GaitPhase activePhase;
  uint32_t phaseStartMs;
  GaitParameters parameters;
};

struct CommandReceiverState {
  char buffer[Command_Buffer_Size] = {};
  size_t length = 0;
};

/*
struct PressureSample {
  float pressure_g[ESP32ADC1_CHANNEL_COUNT];
  uint32_t sampleTimeMs;
};

struct JY61PSample {
  JY61PData data;
  uint32_t sampleTimeMs;
};
*/

HardwareSerial Servo_Serial(1);
// HardwareSerial UART2_Serial(2);
LobotServoController Servo_Controller(Servo_Serial);
ArmController Robot_Leg_LF(
    Servo_Controller, Robot_Parameters, Servo_Limits, Servo_Ids_LF);
ArmController Robot_Leg_LB(
    Servo_Controller, Robot_Parameters, Servo_Limits, Servo_Ids_LB);
ArmController Robot_Leg_RF(
    Servo_Controller, Robot_Parameters, Servo_Limits, Servo_Ids_RF);
ArmController Robot_Leg_RB(
    Servo_Controller, Robot_Parameters, Servo_Limits, Servo_Ids_RB);

CommandReceiverState USB_Command_State;
CommandReceiverState UART1_Command_State;
// CommandReceiverState UART2_Command_State;
const LegIdentifier Gait_Leg_Order[4] = {LEG_LF, LEG_RF, LEG_LB, LEG_RB};
CartesianPosition Gait_Foot_Targets[4];
// Signed local-Y offsets retained while engaged feet support the body.
double Gait_Foot_Engage_Y_Offsets[4] = {};
double Gait_Body_Lateral_Offset = 0.0;
GaitState Robot_Gait = {};
bool Robot_Home_Pose_Confirmed = false;
bool Gait_Started_Via_Serial = false; // 新增标志位，记录步态是否由串口指令启动

/*
ESP32ADC1VoltageSampler ADC1_Voltage_Sampler;
JY61PSensor JY61P_Sensor;
*/
ESP32NOWReceiver ESP32NOW_Receiver;
/*
RobotRemoteControl WiFi_Remote_Control;
RobotWebControlService WiFi_Web_Control_Service;
*/
/*
float Pressure_Median_Buffer[ESP32ADC1_CHANNEL_COUNT][PRESSURE_MEDIAN_WINDOW_SIZE] = {};
float Kalman_Estimate_G[ESP32ADC1_CHANNEL_COUNT] = {};
float Kalman_Error_Covariance[ESP32ADC1_CHANNEL_COUNT] = {};
uint8_t Pressure_Median_Index = 0;
uint8_t Pressure_Median_Sample_Count = 0;
bool Kalman_Is_Initialized[ESP32ADC1_CHANNEL_COUNT] = {};
QueueHandle_t Pressure_Queue = nullptr;
QueueHandle_t JY61P_Queue = nullptr;
PressureSample Latest_Pressure_Sample = {};
JY61PSample Latest_JY61P_Sample = {};
bool Latest_Pressure_Sample_Available = false;
bool Latest_JY61P_Sample_Available = false;
uint32_t Last_Pressure_Output_Time_Ms = 0;
uint32_t Last_JY61P_Output_Time_Ms = 0;
volatile uint32_t Pressure_Queue_Overwrite_Count = 0;
volatile uint32_t JY61P_Queue_Overwrite_Count = 0;
*/
bool Status_LED_Blink_State = false;
uint32_t Status_LED_Last_Blink_Time_Ms = 0;

void Robot_Control_Task(void *parameter);
void ESP32NOW_Receiver_Task(void *parameter);
/*
void Pressure_Acquisition_Task(void *parameter);
void JY61P_Acquisition_Task(void *parameter);
void WIFI_Control_Task(void *parameter);
*/
void Robot_Initialize();
void Robot_Read_Command();
void Robot_Read_Command_From_Stream(
    Stream &commandStream,
    CommandReceiverState &receiverState);
void Robot_Process_Command_Character(
    char character,
    CommandReceiverState &receiverState);
void Robot_Read_Command_From_Servo_Serial();
void Robot_Process_Command(const char *command);
LegIdentifier Robot_Parse_Leg_Identifier(const char *legName);
ArmController *Robot_Get_Leg_Controller(LegIdentifier leg);
const ServoIds *Robot_Get_Servo_Ids(LegIdentifier leg);
const char *Robot_Leg_Name(LegIdentifier leg);
void Robot_Move_Command(
    LegIdentifier leg, double x, double y, double z, unsigned int moveTime);
void Robot_Move_All_To_Home();
void Robot_Gait_Start(
    double stepHeight, double stepLength, unsigned int gaitCycleTime, ClimberKinematics::GaitDirection dir = ClimberKinematics::GAIT_DIR_FORWARD);
void Robot_Gait_Request_Stop();
void Robot_Gait_Cancel();
void Robot_Gait_Update();
bool Robot_Gait_Is_Active();
uint8_t Robot_Gait_Leg_Index(LegIdentifier leg);
bool Robot_Is_Left_Leg(LegIdentifier leg);
double Robot_Gait_Local_Y_Target(
    LegIdentifier leg, double engageYOffset, double bodyLateralOffset);
const char *Robot_Gait_Phase_Name(GaitPhase phase);
void Robot_Gait_Print_Active_Phase();
uint16_t Robot_Gait_Phase_Time();
void Robot_Gait_Advance_Phase();
bool Robot_Gait_Send_Current_Phase();
bool Robot_Gait_Send_Single_Leg_Target(
    LegIdentifier leg, const CartesianPosition &target, uint16_t moveTime);
bool Robot_Gait_Send_All_Leg_Targets(
    const CartesianPosition targets[4], uint16_t moveTime);
void Robot_Print_Plan(const CoordinateMovePlan &plan);
void Robot_Print_Status(ControlStatus status);
void Robot_Print_Help();
/*
float Convert_Sensor_Voltage(
    uint8_t channelIndex,
    uint16_t adcMillivolts,
    void *context);
float Convert_Voltage_To_Pressure_G(float voltageV);
float Calculate_Median_Pressure_G(uint8_t channelIndex);
void Update_Pressure_Filter();
void Pressure_Queue_Send_Latest_Sample();
void Robot_Process_Pressure_Queue();
void Robot_Print_Filtered_Pressures();
void JY61P_Queue_Send_Latest_Sample(const JY61PData &data);
void Robot_Process_JY61P_Queue();
void Robot_Print_JY61P_Data();
*/
bool Robot_Initialize_Wireless();
/*
void Robot_Update_Status_LED();
void Robot_Set_Status_LED_Color(uint8_t red, uint8_t green, uint8_t blue);
*/

void setup() {
  Serial.begin(Debug_Baud);

  const BaseType_t robotTaskCreated = xTaskCreatePinnedToCore(
      Robot_Control_Task,
      "RobotControl",
      ROBOT_TASK_STACK_SIZE,
      nullptr,
      ROBOT_TASK_PRIORITY,
      nullptr,
      ROBOT_CONTROL_CORE);

  if (robotTaskCreated != pdPASS) {
    Serial.println(F("FreeRTOS task creation failed / FreeRTOS 任务创建失败。"));
  }

  Robot_Initialize_Wireless();

  // Add the ESP-NOW receiver task so it actually processes remote commands
  xTaskCreatePinnedToCore(
      ESP32NOW_Receiver_Task,
      "ESP32NOW_Recv",
      4096,
      nullptr,
      1,
      nullptr,
      0);
}

void loop() {
  vTaskDelay(pdMS_TO_TICKS(1000));
}

bool Robot_Initialize_Wireless() {
  // Configure the shared 2.4 GHz radio once before either network task starts.
  WiFi.mode(WIFI_MODE_NULL);
  delay(50);
  WiFi.mode(WIFI_AP_STA);
  WiFi.setSleep(false);
  if (!WiFi.softAP(WIFI_AP_SSID, WIFI_AP_PASSWORD, WIFI_AP_CHANNEL)) {
    Serial.println(F("Wi-Fi AP initialization failed / Wi-Fi AP 初始化失败。"));
    return false;
  }

  Serial.print(F("Wi-Fi AP started / Wi-Fi AP 已启动: "));
  Serial.println(WIFI_AP_SSID);
  Serial.print(F("Wi-Fi channel / Wi-Fi 信道: "));
  Serial.println(WIFI_AP_CHANNEL);
  return true;
}

void Robot_Control_Task(void *parameter) {
  (void)parameter;

  Servo_Serial.begin(Servo_Baud, SERIAL_8N1, Servo_Rx_Pin, Servo_Tx_Pin);
  // UART2_Serial.begin(UART2_Baud, SERIAL_8N1, UART2_Rx_Pin, UART2_Tx_Pin);
  vTaskDelay(pdMS_TO_TICKS(300));
  Robot_Initialize();
  Robot_Leg_LF.Set_Current_Joint_Angles(Initial_Joints);
  Robot_Leg_LB.Set_Current_Joint_Angles(Initial_Joints);
  Robot_Leg_RF.Set_Current_Joint_Angles(Initial_Joints);
  Robot_Leg_RB.Set_Current_Joint_Angles(Initial_Joints);

  for (;;) {
    Robot_Read_Command();
    
    // Remote control processing logic
    ESP32NOWMotionCommand currentMotion = ESP32NOW_Receiver.GetCurrentMotion();
    bool isGaitActive = Robot_Gait_Is_Active();
    
    /*
    // Debug print (throttle to avoid spamming)
    static uint32_t lastDebugPrint = 0;
    if (millis() - lastDebugPrint > 500) {
        if (currentMotion != ESP32NOWMotionCommand::Stop) {
            Serial.print("ESP-NOW Motion Received: ");
            Serial.println((int)currentMotion);
        }
        lastDebugPrint = millis();
    }
    */
    
    // Handle remote control logic safely
    if (currentMotion != ESP32NOWMotionCommand::Stop && !isGaitActive) {
       if (!Robot_Home_Pose_Confirmed) {
           // Serial.println("Homing first before gait!");
           Robot_Move_All_To_Home();
           // Wait long enough for the home move to finish
           vTaskDelay(pdMS_TO_TICKS(2000));
       }
       // Serial.println("Starting Gait via ESP-NOW!");
       
       ClimberKinematics::GaitDirection dir = ClimberKinematics::GAIT_DIR_FORWARD;
       if (currentMotion == ESP32NOWMotionCommand::Backward) dir = ClimberKinematics::GAIT_DIR_BACKWARD;
       else if (currentMotion == ESP32NOWMotionCommand::Left) dir = ClimberKinematics::GAIT_DIR_LEFT;
       else if (currentMotion == ESP32NOWMotionCommand::Right) dir = ClimberKinematics::GAIT_DIR_RIGHT;

       Gait_Started_Via_Serial = false; // 遥控器触发，清除串口标志位
       // 降低速度：步幅减小到 30mm，周期增加到 6000ms
       Robot_Gait_Start(20.0, 30.0, 6000, dir); 
    } else if (currentMotion == ESP32NOWMotionCommand::Stop && isGaitActive) {
       // 关键修复：只有当步态不是由串口启动时，遥控器的停止信号才有效
       if (!Gait_Started_Via_Serial) {
           // Serial.println("Stopping Gait via ESP-NOW!");
           Robot_Gait_Request_Stop();
       }
    }
    
    Robot_Gait_Update();
    // Robot_Process_Pressure_Queue();
    // Robot_Process_JY61P_Queue();
    // Robot_Print_Filtered_Pressures();
    // Robot_Print_JY61P_Data();
    vTaskDelay(pdMS_TO_TICKS(1));
  }
}

/*
void Pressure_Acquisition_Task(void *parameter) {
  (void)parameter;

  ADC1_Voltage_Sampler.SetVoltageConverter(Convert_Sensor_Voltage);
  if (!ADC1_Voltage_Sampler.Begin(ADC1_PINS, ADC_SAMPLES_PER_CHANNEL)) {
    Serial.println(F("ADC1 initialization failed / ADC1 初始化失败。"));
    vTaskDelete(nullptr);
  }

  TickType_t lastWakeTime = xTaskGetTickCount();
  for (;;) {
    if (ADC1_Voltage_Sampler.SampleAll()) {
      Update_Pressure_Filter();
      Pressure_Queue_Send_Latest_Sample();
    }
    vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(ADC_SAMPLE_PERIOD_MS));
  }
}

/*
void JY61P_Acquisition_Task(void *parameter) {
  (void)parameter;

  if (!JY61P_Sensor.begin(
          Wire,
          JY61P_SDA_PIN,
          JY61P_SCL_PIN,
          JY61P_I2C_FREQUENCY_HZ,
          JY61P_I2C_ADDRESS)) {
    Serial.println(F("JY61P initialization failed / JY61P 初始化失败。"));
    vTaskDelete(nullptr);
  }

  TickType_t lastWakeTime = xTaskGetTickCount();
  for (;;) {
    JY61PData data = {};
    if (JY61P_Sensor.read(data)) {
      JY61P_Queue_Send_Latest_Sample(data);
    }
    vTaskDelayUntil(&lastWakeTime, pdMS_TO_TICKS(JY61P_SAMPLE_PERIOD_MS));
  }
}
*/

void ESP32NOW_Receiver_Task(void *parameter) {
  (void)parameter;

  const uint8_t *allowedSenderMac = ESP32NOW_USE_SENDER_MAC_FILTER
                                        ? ESP32NOW_ALLOWED_SENDER_MAC
                                        : nullptr;
  const bool esp32nowInitialized = ESP32NOW_Receiver.begin(
      ESP32NOW_ONBOARD_LED_PIN,
      ESP32NOW_LED_ACTIVE_HIGH,
      ESP32NOW_COMMAND_TIMEOUT_MS,
      allowedSenderMac);
  if (!esp32nowInitialized) {
    Serial.println(F("ESP32NOW initialization failed / ESP32NOW 初始化失败。"));
    vTaskDelete(nullptr);
    return;
  }

  // Module LED writes are disabled; the shared Core 0 arbiter owns GPIO48.
  ESP32NOW_Receiver.SetLedOutputEnabled(false);

  Serial.println(F("ESP32NOW receiver initialized / ESP32NOW 接收端已初始化。"));
  Serial.print(F("ESP32NOW receiver MAC / 接收端 MAC: "));
  Serial.println(ESP32NOW_Receiver.getMacAddress());

  for (;;) {
    ESP32NOW_Receiver.update();
    // Robot_Update_Status_LED();
    vTaskDelay(pdMS_TO_TICKS(1));
  }
}

/*
void WIFI_Control_Task(void *parameter) {
  (void)parameter;

  WiFi_Remote_Control.begin(
      WIFI_CONTROL_ONBOARD_LED_PIN,
      WIFI_CONTROL_LED_ACTIVE_HIGH);
  WiFi_Remote_Control.SetLedOutputEnabled(
      WIFI_CONTROL_LED_OUTPUT_ENABLED);

  WiFi_Web_Control_Service.begin(
      WiFi_Remote_Control,
      WiFi.softAPIP());
  Serial.print(F("Wi-Fi control URL / Wi-Fi 控制地址: http://"));
  Serial.println(WiFi.softAPIP());
  Serial.print(F("Wi-Fi local domain / Wi-Fi 本地域名: http://"));
  Serial.println(WIFI_LOCAL_DOMAIN);

  for (;;) {
    WiFi_Web_Control_Service.Update();
    WiFi_Remote_Control.Update();
    // Keep web-control LED feedback available if ESP-NOW initialization fails.
    // Robot_Update_Status_LED();
    vTaskDelay(pdMS_TO_TICKS(1));
  }
}
*/

/*
void Robot_Update_Status_LED() {
  bool shouldBlink = false;
  uint8_t red = 0;
  uint8_t green = 0;
  uint8_t blue = 0;

  // ESP-NOW state takes precedence over the web-control state on GPIO48.
  if (ESP32NOW_Receiver.GetCurrentMotion() != ESP32NOWMotionCommand::Stop) {
    green = STATUS_LED_BRIGHTNESS;
  } else if (ESP32NOW_Receiver.IsAutoObstacleAvoidanceEnabled()) {
    green = STATUS_LED_BRIGHTNESS;
    shouldBlink = true;
  }

  if (shouldBlink) {
    const uint32_t now = millis();
    if (now - Status_LED_Last_Blink_Time_Ms >= STATUS_LED_BLINK_PERIOD_MS) {
      Status_LED_Last_Blink_Time_Ms = now;
      Status_LED_Blink_State = !Status_LED_Blink_State;
    }
    if (!Status_LED_Blink_State) {
      red = 0;
      green = 0;
      blue = 0;
    }
  } else {
    Status_LED_Blink_State = false;
    Status_LED_Last_Blink_Time_Ms = millis();
  }

  Robot_Set_Status_LED_Color(red, green, blue);
}

void Robot_Set_Status_LED_Color(uint8_t red, uint8_t green, uint8_t blue) {
#if defined(ESP_ARDUINO_VERSION_MAJOR) && ESP_ARDUINO_VERSION_MAJOR >= 3
  rgbLedWrite(ESP32NOW_ONBOARD_LED_PIN, red, green, blue);
#else
  const bool isOn = red != 0 || green != 0 || blue != 0;
  digitalWrite(
      ESP32NOW_ONBOARD_LED_PIN,
      ESP32NOW_LED_ACTIVE_HIGH ? isOn : !isOn);
#endif
}
*/

void Robot_Initialize() {
  CartesianPosition initialTarget;
  if (Forward_Kinematics(Robot_Parameters, Initial_Joints, initialTarget)) {
    for (uint8_t i = 0; i < 4U; ++i) {
      Gait_Foot_Targets[i] = initialTarget;
    }
  }

  Serial.println();
  Serial.println(F("Climber FK/IK controller ready / 攀爬机器人控制器已就绪。"));
  Serial.println(F("Startup does not move servos / 上电不会自动驱动舵机。"));
  Robot_Print_Help();
}

void Robot_Read_Command() {
  Robot_Read_Command_From_Stream(Serial, USB_Command_State);
  Robot_Read_Command_From_Servo_Serial();
  // Robot_Read_Command_From_Stream(UART2_Serial, UART2_Command_State);
}

void Robot_Read_Command_From_Stream(
    Stream &commandStream,
    CommandReceiverState &receiverState) {
  while (commandStream.available() > 0) {
    const char character = static_cast<char>(commandStream.read());
    Robot_Process_Command_Character(character, receiverState);
  }
}

void Robot_Process_Command_Character(
    char character,
    CommandReceiverState &receiverState) {
  if (character == '\r') {
    return;
  }
  if (character == '\n') {
    receiverState.buffer[receiverState.length] = '\0';
    if (receiverState.length > 0U) {
      Robot_Process_Command(receiverState.buffer);
    }
    receiverState.length = 0;
    return;
  }
  if (receiverState.length >= Command_Buffer_Size - 1U) {
    receiverState.length = 0;
    Serial.println(F("Command too long / 命令过长，已丢弃。"));
    return;
  }
  receiverState.buffer[receiverState.length++] = character;
}

void Robot_Read_Command_From_Servo_Serial() {
  while (Servo_Serial.available() > 0) {
    // Lobot feedback frames start with 0x55 0x55. Let the official parser
    // consume those binary frames; otherwise treat the input as a text command.
    if (Servo_Serial.peek() == 0x55) {
      Servo_Controller.receiveHandle();
      continue;
    }

    Robot_Process_Command_Character(
        static_cast<char>(Servo_Serial.read()),
        UART1_Command_State);
  }
}

void Robot_Process_Command(const char *command) {
  double x = 0.0;
  double y = 0.0;
  double z = 0.0;
  unsigned int moveTime = 0U;
  unsigned int gaitCycleTime = 0U;
  double stepHeight = 0.0;
  double stepLength = 0.0;
  char legName[3] = {};

  if (strcmp(command, "MOVE 0") == 0) {
    Robot_Move_All_To_Home();
    return;
  }
  if (sscanf(command,
             "MOVE %2s %lf %lf %lf %u",
             legName,
             &x,
             &y,
             &z,
             &moveTime) == 5) {
    Robot_Move_Command(
        Robot_Parse_Leg_Identifier(legName), x, y, z, moveTime);
    return;
  }
    if (sscanf(command,
               "GAIT START %lf %lf %u",
               &stepHeight,
               &stepLength,
               &gaitCycleTime) == 3) {
      Gait_Started_Via_Serial = true; // 串口指令启动，设置标志位
      Robot_Gait_Start(stepHeight, stepLength, gaitCycleTime, ClimberKinematics::GAIT_DIR_FORWARD);
      return;
    }
    if (strcmp(command, "GAIT STOP") == 0) {
      Gait_Started_Via_Serial = false; // 串口停止，清除标志位
      Robot_Gait_Request_Stop();
      return;
    }
  if (strcmp(command, "HELP") == 0) {
    Robot_Print_Help();
    return;
  }

  Serial.println(F("Unknown command / 未知命令，输入 HELP 查看帮助。"));
}

LegIdentifier Robot_Parse_Leg_Identifier(const char *legName) {
  if (strcmp(legName, "LF") == 0) {
    return LEG_LF;
  }
  if (strcmp(legName, "LB") == 0) {
    return LEG_LB;
  }
  if (strcmp(legName, "RF") == 0) {
    return LEG_RF;
  }
  if (strcmp(legName, "RB") == 0) {
    return LEG_RB;
  }
  return LEG_INVALID;
}

ArmController *Robot_Get_Leg_Controller(LegIdentifier leg) {
  switch (leg) {
    case LEG_LF:
      return &Robot_Leg_LF;
    case LEG_LB:
      return &Robot_Leg_LB;
    case LEG_RF:
      return &Robot_Leg_RF;
    case LEG_RB:
      return &Robot_Leg_RB;
    default:
      return 0;
  }
}

const ServoIds *Robot_Get_Servo_Ids(LegIdentifier leg) {
  switch (leg) {
    case LEG_LF:
      return &Servo_Ids_LF;
    case LEG_LB:
      return &Servo_Ids_LB;
    case LEG_RF:
      return &Servo_Ids_RF;
    case LEG_RB:
      return &Servo_Ids_RB;
    default:
      return 0;
  }
}

const char *Robot_Leg_Name(LegIdentifier leg) {
  switch (leg) {
    case LEG_LF:
      return "LF";
    case LEG_LB:
      return "LB";
    case LEG_RF:
      return "RF";
    case LEG_RB:
      return "RB";
    default:
      return "INVALID";
  }
}

void Robot_Move_Command(
    LegIdentifier leg, double x, double y, double z, unsigned int moveTime) {
  if (Robot_Gait.active) {
    Serial.println(F("Gait active / 步态运行中，单腿 MOVE 被拒绝。"));
    return;
  }
  ArmController *const controller = Robot_Get_Leg_Controller(leg);
  if (controller == 0) {
    Serial.println(F("Invalid leg / 腿编号必须为 LF、LB、RF 或 RB。"));
    return;
  }
  if (moveTime == 0U || moveTime > 65535U) {
    Serial.println(F("Invalid time / 时间必须为 1..65535 ms。"));
    return;
  }

  const CartesianPosition target = {x, y, z};
  CoordinateMovePlan executedPlan;
  const ControlStatus status = controller->Plan_Coordinate_Move(
      target, executedPlan);

  Serial.print(F("Leg / 腿: "));
  Serial.println(Robot_Leg_Name(leg));
  if (status != CONTROL_OK) {
    Robot_Print_Status(status);
    return;
  }

  CartesianPosition targets[4];
  for (uint8_t i = 0; i < 4U; ++i) {
    targets[i] = Gait_Foot_Targets[i];
  }
  targets[Robot_Gait_Leg_Index(leg)] = target;

  if (Robot_Gait_Send_All_Leg_Targets(
          targets, static_cast<uint16_t>(moveTime))) {
    Robot_Home_Pose_Confirmed = false;
    Robot_Print_Status(CONTROL_OK);
    Robot_Print_Plan(executedPlan);
  }
}

void Robot_Move_All_To_Home() {
  Robot_Gait_Cancel();
  Robot_Home_Pose_Confirmed = false;
  CoordinateMovePlan planLF;
  CoordinateMovePlan planLB;
  CoordinateMovePlan planRF;
  CoordinateMovePlan planRB;
  const ControlStatus statusLF =
      Robot_Leg_LF.Plan_Coordinate_Move(Home_Target, planLF);
  const ControlStatus statusLB =
      Robot_Leg_LB.Plan_Coordinate_Move(Home_Target, planLB);
  const ControlStatus statusRF =
      Robot_Leg_RF.Plan_Coordinate_Move(Home_Target, planRF);
  const ControlStatus statusRB =
      Robot_Leg_RB.Plan_Coordinate_Move(Home_Target, planRB);

  if (statusLF != CONTROL_OK || statusLB != CONTROL_OK ||
      statusRF != CONTROL_OK || statusRB != CONTROL_OK) {
    Serial.println(F("Home move rejected / 四腿归零运动被拒绝。"));
    if (statusLF != CONTROL_OK) {
      Serial.print(F("LF: "));
      Robot_Print_Status(statusLF);
    }
    if (statusLB != CONTROL_OK) {
      Serial.print(F("LB: "));
      Robot_Print_Status(statusLB);
    }
    if (statusRF != CONTROL_OK) {
      Serial.print(F("RF: "));
      Robot_Print_Status(statusRF);
    }
    if (statusRB != CONTROL_OK) {
      Serial.print(F("RB: "));
      Robot_Print_Status(statusRB);
    }
    return;
  }

  LobotServo commands[12] = {
      {Servo_Ids_LF.theta1, Apply_Direction(planLF.servoPositions.theta1, Servo_Dir_LF.theta1)},
      {Servo_Ids_LF.theta2, Apply_Direction(planLF.servoPositions.theta2, Servo_Dir_LF.theta2)},
      {Servo_Ids_LF.theta3, Apply_Direction(planLF.servoPositions.theta3, Servo_Dir_LF.theta3)},
      {Servo_Ids_LB.theta1, Apply_Direction(planLB.servoPositions.theta1, Servo_Dir_LB.theta1)},
      {Servo_Ids_LB.theta2, Apply_Direction(planLB.servoPositions.theta2, Servo_Dir_LB.theta2)},
      {Servo_Ids_LB.theta3, Apply_Direction(planLB.servoPositions.theta3, Servo_Dir_LB.theta3)},
      {Servo_Ids_RF.theta1, Apply_Direction(planRF.servoPositions.theta1, Servo_Dir_RF.theta1)},
      {Servo_Ids_RF.theta2, Apply_Direction(planRF.servoPositions.theta2, Servo_Dir_RF.theta2)},
      {Servo_Ids_RF.theta3, Apply_Direction(planRF.servoPositions.theta3, Servo_Dir_RF.theta3)},
      {Servo_Ids_RB.theta1, Apply_Direction(planRB.servoPositions.theta1, Servo_Dir_RB.theta1)},
      {Servo_Ids_RB.theta2, Apply_Direction(planRB.servoPositions.theta2, Servo_Dir_RB.theta2)},
      {Servo_Ids_RB.theta3, Apply_Direction(planRB.servoPositions.theta3, Servo_Dir_RB.theta3)}};

  Servo_Controller.moveServos(commands, 12, Home_Move_Time);
  Robot_Leg_LF.Set_Current_Joint_Angles(planLF.selectedJoints);
  Robot_Leg_LB.Set_Current_Joint_Angles(planLB.selectedJoints);
  Robot_Leg_RF.Set_Current_Joint_Angles(planRF.selectedJoints);
  Robot_Leg_RB.Set_Current_Joint_Angles(planRB.selectedJoints);
  for (uint8_t i = 0; i < 4U; ++i) {
    Gait_Foot_Targets[i] = Home_Target;
    Gait_Foot_Engage_Y_Offsets[i] = 0.0;
  }
  Gait_Body_Lateral_Offset = 0.0;
  Robot_Home_Pose_Confirmed = true;
  Serial.println(F("Home move sent / 已发送四腿归零运动。"));
}

uint8_t Robot_Gait_Leg_Index(LegIdentifier leg) {
  switch (leg) {
    case LEG_LF:
      return 0U;
    case LEG_LB:
      return 1U;
    case LEG_RF:
      return 2U;
    case LEG_RB:
      return 3U;
    default:
      return 0U;
  }
}

bool Robot_Is_Left_Leg(LegIdentifier leg) {
  return leg == LEG_LF || leg == LEG_LB;
}

double Robot_Gait_Local_Y_Target(
    LegIdentifier leg, double engageYOffset, double bodyLateralOffset) {
  const double mirroredBodyOffset =
      Robot_Is_Left_Leg(leg) ? -bodyLateralOffset : bodyLateralOffset;
  return Home_Target.y + engageYOffset + mirroredBodyOffset;
}

const char *Robot_Gait_Phase_Name(GaitPhase phase) {
  switch (phase) {
    case GAIT_BODY_SHIFT:
      return "BODY_SHIFT";
    case GAIT_LIFT:
      return "LIFT";
    case GAIT_SWING:
      return "SWING";
    case GAIT_LOWER:
      return "LOWER";
    case GAIT_ENGAGE_DRAG:
      return "ENGAGE_DRAG";
    case GAIT_DISENGAGE:
      return "DISENGAGE";
    default:
      return "IDLE";
  }
}

void Robot_Gait_Print_Active_Phase() {
  Serial.print(F("Gait / 步态: "));
  Serial.print(Robot_Leg_Name(Gait_Leg_Order[Robot_Gait.activeLegIndex]));
  Serial.print(F(" "));
  Serial.println(Robot_Gait_Phase_Name(Robot_Gait.activePhase));
}

uint16_t Robot_Gait_Phase_Time() {
  const uint32_t legSlotTime = Robot_Gait.parameters.gaitCycleTimeMs / 4U;
  uint32_t phaseTime = 0U;

  switch (Robot_Gait.activePhase) {
    case GAIT_BODY_SHIFT:
      phaseTime = Robot_Gait.parameters.gaitCycleTimeMs * 20U / 100U;
      break;
    case GAIT_LIFT:
      phaseTime = legSlotTime * 20U / 100U;
      break;
    case GAIT_SWING:
      phaseTime = legSlotTime * 15U / 100U;
      break;
    case GAIT_LOWER:
      phaseTime = legSlotTime * 15U / 100U;
      break;
    case GAIT_ENGAGE_DRAG:
      phaseTime = legSlotTime * 10U / 100U;
      break;
    case GAIT_DISENGAGE:
      phaseTime = legSlotTime * 20U / 100U;
      break;
    default:
      return 0U;
  }

  return static_cast<uint16_t>(phaseTime > 0U ? phaseTime : 1U);
}

void Robot_Gait_Advance_Phase() {
  switch (Robot_Gait.activePhase) {
    case GAIT_BODY_SHIFT:
      Robot_Gait.activeLegIndex = 0U;
      Robot_Gait.activePhase = GAIT_DISENGAGE;
      break;
    case GAIT_DISENGAGE:
      Robot_Gait.activePhase = GAIT_LIFT;
      break;
    case GAIT_LIFT:
      Robot_Gait.activePhase = GAIT_SWING;
      break;
    case GAIT_SWING:
      Robot_Gait.activePhase = GAIT_LOWER;
      break;
    case GAIT_LOWER:
      Robot_Gait.activePhase = GAIT_ENGAGE_DRAG;
      break;
    case GAIT_ENGAGE_DRAG:
      if (Robot_Gait.activeLegIndex + 1U < 4U) {
        ++Robot_Gait.activeLegIndex;
        Robot_Gait.activePhase = GAIT_DISENGAGE;
      } else {
        Robot_Gait.activePhase = GAIT_BODY_SHIFT;
      }
      break;
    default:
      Robot_Gait.activePhase = GAIT_IDLE;
      break;
  }
}

void Robot_Gait_Start(
    double stepHeight, double stepLength, unsigned int gaitCycleTime, ClimberKinematics::GaitDirection dir) {
  if (Robot_Gait.active) {
    Serial.println(F("Gait already active / 步态已在运行。"));
    return;
  }
  if (!Robot_Home_Pose_Confirmed) {
    Serial.println(F("Run MOVE 0 first / 请先执行 MOVE 0。"));
    return;
  }
  if (!isfinite(stepHeight) || !isfinite(stepLength) || stepHeight <= 0.0 ||
      stepLength <= Gait_Drag_Distance) {
    Serial.println(F("Invalid gait size / 步幅长度必须大于拖动距离，步幅高度必须为正。"));
    return;
  }
  if (gaitCycleTime < Gait_Min_Cycle_Time || gaitCycleTime > 65535U) {
    Serial.println(F("Invalid gait cycle / 步态周期必须为 4000..65535 ms。"));
    return;
  }

  Robot_Gait.active = true;
  Robot_Gait.stopRequested = false;
  Robot_Gait.activeLegIndex = 0U;
  Robot_Gait.activePhase = GAIT_DISENGAGE;
  Robot_Gait.parameters.stepHeight = stepHeight;
  Robot_Gait.parameters.stepLength = stepLength;
  Robot_Gait.parameters.gaitCycleTimeMs =
      static_cast<uint16_t>(gaitCycleTime);
  Robot_Gait.parameters.direction = dir;
  Robot_Gait.phaseStartMs = millis();

  Robot_Gait_Print_Active_Phase();
  if (!Robot_Gait_Send_Current_Phase()) {
    Robot_Gait_Cancel();
    return;
  }

  Robot_Home_Pose_Confirmed = false;
  Serial.println(F("Gait started / 步态已启动。"));
}

void Robot_Gait_Request_Stop() {
  if (!Robot_Gait.active) {
    Serial.println(F("Gait idle / 步态未运行。"));
    return;
  }

  Robot_Gait.stopRequested = true;
  Serial.println(F("Gait stop requested / 步态将在当前阶段结束后停止。"));
}

void Robot_Gait_Cancel() {
  if (Robot_Gait.active) {
    Serial.println(F("Gait canceled / 步态已取消。"));
  }
  Robot_Gait.active = false;
  Robot_Gait.stopRequested = false;
  Robot_Gait.activePhase = GAIT_IDLE;
}

bool Robot_Gait_Is_Active() {
  return Robot_Gait.active;
}

void Robot_Gait_Update() {
  if (!Robot_Gait.active) {
    return;
  }

  const uint32_t elapsed = millis() - Robot_Gait.phaseStartMs;
  if (elapsed < Robot_Gait_Phase_Time()) {
    return;
  }

  if (Robot_Gait.stopRequested) {
    Robot_Gait.active = false;
    Robot_Gait.stopRequested = false;
    Robot_Gait.activePhase = GAIT_IDLE;
    Serial.println(F("Gait stopped / 步态已停止。"));
    return;
  }

  Robot_Gait_Advance_Phase();
  Robot_Gait.phaseStartMs = millis();
  Robot_Gait_Print_Active_Phase();
  if (!Robot_Gait_Send_Current_Phase()) {
    Robot_Gait_Cancel();
  }
}

bool Robot_Gait_Send_Single_Leg_Target(
    LegIdentifier leg, const CartesianPosition &target, uint16_t moveTime) {
  if (Robot_Get_Leg_Controller(leg) == 0) {
    return false;
  }

  CartesianPosition targets[4];
  for (uint8_t i = 0; i < 4U; ++i) {
    targets[i] = Gait_Foot_Targets[i];
  }
  targets[Robot_Gait_Leg_Index(leg)] = target;

  return Robot_Gait_Send_All_Leg_Targets(targets, moveTime);
}

bool Robot_Gait_Send_All_Leg_Targets(
    const CartesianPosition targets[4], uint16_t moveTime) {
  CoordinateMovePlan planLF;
  CoordinateMovePlan planLB;
  CoordinateMovePlan planRF;
  CoordinateMovePlan planRB;
  const ControlStatus statusLF =
      Robot_Leg_LF.Plan_Coordinate_Move(targets[0], planLF);
  const ControlStatus statusLB =
      Robot_Leg_LB.Plan_Coordinate_Move(targets[1], planLB);
  const ControlStatus statusRF =
      Robot_Leg_RF.Plan_Coordinate_Move(targets[2], planRF);
  const ControlStatus statusRB =
      Robot_Leg_RB.Plan_Coordinate_Move(targets[3], planRB);

  // Plan every leg before sending so a failed body shift never moves a subset.
  if (statusLF != CONTROL_OK || statusLB != CONTROL_OK ||
      statusRF != CONTROL_OK || statusRB != CONTROL_OK) {
    Serial.println(F("Gait body shift rejected / 步态重心转移被拒绝。"));
    if (statusLF != CONTROL_OK) {
      Serial.print(F("LF: "));
      Robot_Print_Status(statusLF);
    }
    if (statusLB != CONTROL_OK) {
      Serial.print(F("LB: "));
      Robot_Print_Status(statusLB);
    }
    if (statusRF != CONTROL_OK) {
      Serial.print(F("RF: "));
      Robot_Print_Status(statusRF);
    }
    if (statusRB != CONTROL_OK) {
      Serial.print(F("RB: "));
      Robot_Print_Status(statusRB);
    }
    return false;
  }

  LobotServo commands[12] = {
      {Servo_Ids_LF.theta1, Apply_Direction(planLF.servoPositions.theta1, Servo_Dir_LF.theta1)},
      {Servo_Ids_LF.theta2, Apply_Direction(planLF.servoPositions.theta2, Servo_Dir_LF.theta2)},
      {Servo_Ids_LF.theta3, Apply_Direction(planLF.servoPositions.theta3, Servo_Dir_LF.theta3)},
      {Servo_Ids_LB.theta1, Apply_Direction(planLB.servoPositions.theta1, Servo_Dir_LB.theta1)},
      {Servo_Ids_LB.theta2, Apply_Direction(planLB.servoPositions.theta2, Servo_Dir_LB.theta2)},
      {Servo_Ids_LB.theta3, Apply_Direction(planLB.servoPositions.theta3, Servo_Dir_LB.theta3)},
      {Servo_Ids_RF.theta1, Apply_Direction(planRF.servoPositions.theta1, Servo_Dir_RF.theta1)},
      {Servo_Ids_RF.theta2, Apply_Direction(planRF.servoPositions.theta2, Servo_Dir_RF.theta2)},
      {Servo_Ids_RF.theta3, Apply_Direction(planRF.servoPositions.theta3, Servo_Dir_RF.theta3)},
      {Servo_Ids_RB.theta1, Apply_Direction(planRB.servoPositions.theta1, Servo_Dir_RB.theta1)},
      {Servo_Ids_RB.theta2, Apply_Direction(planRB.servoPositions.theta2, Servo_Dir_RB.theta2)},
      {Servo_Ids_RB.theta3, Apply_Direction(planRB.servoPositions.theta3, Servo_Dir_RB.theta3)}};
  Servo_Controller.moveServos(commands, 12, moveTime);
  Robot_Leg_LF.Set_Current_Joint_Angles(planLF.selectedJoints);
  Robot_Leg_LB.Set_Current_Joint_Angles(planLB.selectedJoints);
  Robot_Leg_RF.Set_Current_Joint_Angles(planRF.selectedJoints);
  Robot_Leg_RB.Set_Current_Joint_Angles(planRB.selectedJoints);
  for (uint8_t i = 0; i < 4U; ++i) {
    Gait_Foot_Targets[i] = targets[i];
  }
  return true;
}

bool Robot_Gait_Send_Current_Phase() {
  const LegIdentifier leg = Gait_Leg_Order[Robot_Gait.activeLegIndex];
  const uint16_t moveTime = Robot_Gait_Phase_Time();

  if (Robot_Gait.activePhase == GAIT_BODY_SHIFT) {
    CartesianPosition targets[4];
    for (uint8_t i = 0; i < 4U; ++i) {
      targets[i] = Gait_Foot_Targets[i];
    }

    const double bodyShiftMag =
        Robot_Gait.parameters.stepLength - Gait_Drag_Distance;
        
    double bodyShiftX = 0.0;
    double bodyShiftY = 0.0;
    
    if (Robot_Gait.parameters.direction == GAIT_DIR_FORWARD) {
      bodyShiftX = bodyShiftMag;
    } else if (Robot_Gait.parameters.direction == GAIT_DIR_BACKWARD) {
      bodyShiftX = -bodyShiftMag;
    } else if (Robot_Gait.parameters.direction == GAIT_DIR_LEFT) {
      bodyShiftY = bodyShiftMag;
    } else if (Robot_Gait.parameters.direction == GAIT_DIR_RIGHT) {
      bodyShiftY = -bodyShiftMag;
    }

    for (uint8_t i = 0; i < 4U; ++i) {
      targets[i].x -= bodyShiftX;
      targets[i].y = Robot_Gait_Local_Y_Target(
          static_cast<LegIdentifier>(i + 1U),
          Gait_Foot_Engage_Y_Offsets[i],
          0.0) - bodyShiftY;
    }
    if (!Robot_Gait_Send_All_Leg_Targets(targets, moveTime)) {
      return false;
    }
    Gait_Body_Lateral_Offset = 0.0;
    return true;
  }

  const uint8_t targetIndex = Robot_Gait_Leg_Index(leg);
  CartesianPosition target = Gait_Foot_Targets[targetIndex];
  switch (Robot_Gait.activePhase) {
    case GAIT_LIFT:
      // Cancel the temporary release X offset before starting the swing.
      target.x -= Gait_Disengage_X_Distance;
      target.y = Robot_Gait_Local_Y_Target(
          leg, 0.0, Gait_Body_Lateral_Offset);
      target.z = Home_Target.z + Robot_Gait.parameters.stepHeight;
      break;
    case GAIT_SWING:
      if (Robot_Gait.parameters.direction == GAIT_DIR_FORWARD) {
        target.x += Robot_Gait.parameters.stepLength;
      } else if (Robot_Gait.parameters.direction == GAIT_DIR_BACKWARD) {
        target.x -= Robot_Gait.parameters.stepLength;
      } else if (Robot_Gait.parameters.direction == GAIT_DIR_LEFT) {
        target.y += Robot_Gait.parameters.stepLength;
      } else if (Robot_Gait.parameters.direction == GAIT_DIR_RIGHT) {
        target.y -= Robot_Gait.parameters.stepLength;
      }
      break;
    case GAIT_LOWER:
      target.z = Home_Target.z;
      break;
    case GAIT_ENGAGE_DRAG:
      target.x -= Gait_Drag_Distance;
      target.y = Robot_Gait_Local_Y_Target(
          leg, -Gait_Drag_Y_Distance, Gait_Body_Lateral_Offset);
      target.z = Home_Target.z - Gait_Drag_Down_Distance;
      break;
    case GAIT_DISENGAGE:
      target.x += Gait_Disengage_X_Distance;
      target.y += Gait_Disengage_Y_Distance;
      target.z += Gait_Disengage_Z_Distance;
      break;
    default:
      return false;
  }
  if (!Robot_Gait_Send_Single_Leg_Target(leg, target, moveTime)) {
    return false;
  }
  if (Robot_Gait.activePhase == GAIT_LIFT) {
    Gait_Foot_Engage_Y_Offsets[targetIndex] = 0.0;
  } else if (Robot_Gait.activePhase == GAIT_ENGAGE_DRAG) {
    Gait_Foot_Engage_Y_Offsets[targetIndex] = -Gait_Drag_Y_Distance;
  } else if (Robot_Gait.activePhase == GAIT_DISENGAGE) {
    Gait_Foot_Engage_Y_Offsets[targetIndex] = 0.0;
  }
  return true;
}

void Robot_Print_Plan(const CoordinateMovePlan &plan) {
  Serial.print(F("Selected IK solution / 选中逆解: "));
  Serial.println(plan.selectedSolutionIndex + 1U);
  Serial.print(F("theta1 = "));
  Serial.print(Radians_To_Degrees(plan.selectedJoints.theta1), 6);
  Serial.println(F(" deg"));
  Serial.print(F("theta2 = "));
  Serial.print(Radians_To_Degrees(plan.selectedJoints.theta2), 6);
  Serial.println(F(" deg"));
  Serial.print(F("theta3 = "));
  Serial.print(Radians_To_Degrees(plan.selectedJoints.theta3), 6);
  Serial.println(F(" deg"));
  Serial.print(F("Servo values / 舵机位置值: "));
  Serial.print(plan.servoPositions.theta1);
  Serial.print(F(", "));
  Serial.print(plan.servoPositions.theta2);
  Serial.print(F(", "));
  Serial.println(plan.servoPositions.theta3);
}

void Robot_Print_Status(ControlStatus status) {
  switch (status) {
    case CONTROL_OK:
      Serial.println(F("OK / 成功"));
      break;
    case CONTROL_TARGET_UNREACHABLE:
      Serial.println(F("TARGET_UNREACHABLE / 目标不可达"));
      break;
    case CONTROL_NO_SOLUTION_WITHIN_LIMITS:
      Serial.println(F("NO_SAFE_IK / 没有满足舵机限位的逆解"));
      break;
    case CONTROL_INVALID_KINEMATICS:
      Serial.println(F("INVALID_KINEMATICS / 运动学参数或输入无效"));
      break;
    case CONTROL_INVALID_SERVO_CONFIGURATION:
      Serial.println(F("INVALID_SERVO_CONFIG / 舵机配置无效"));
      break;
    case CONTROL_SELECTION_FAILED:
      Serial.println(F("SELECTION_FAILED / 逆解选择失败"));
      break;
    case CONTROL_MAPPING_FAILED:
      Serial.println(F("MAPPING_FAILED / 角度映射失败"));
      break;
    case CONTROL_INVALID_SERVO_POSITION:
      Serial.println(F("INVALID_SERVO_POSITION / 舵机位置值无效"));
      break;
    default:
      Serial.println(F("UNKNOWN / 未知状态"));
      break;
  }
}

void Robot_Print_Help() {
  Serial.println(F("Commands / 串口命令:"));
  Serial.println(F("  MOVE 0"));
  Serial.println(F("  MOVE LF|LB|RF|RB x y z timeMs"));
  Serial.println(F("  Example / 示例: MOVE LF 0 180 -120 1500"));
  Serial.println(F("  GAIT START stepHeight stepLength gaitCycleTimeMs"));
  Serial.println(F("  GAIT STOP"));
  Serial.println(F("  HELP"));
}

/*
float Convert_Sensor_Voltage(
    uint8_t channelIndex,
    uint16_t adcMillivolts,
    void *context) {
  (void)channelIndex;
  (void)context;

  // Add voltage-divider compensation or per-sensor voltage calibration here.
  return adcMillivolts / 1000.0f;
}

float Convert_Voltage_To_Pressure_G(float voltageV) {
  const float clampedVoltage = constrain(
      voltageV,
      SENSOR_ZERO_VOLTAGE,
      SENSOR_FULL_SCALE_VOLTAGE);
  const float voltageRange =
      SENSOR_FULL_SCALE_VOLTAGE - SENSOR_ZERO_VOLTAGE;

  if (voltageRange <= 0.0f) {
    return 0.0f;
  }

  return (clampedVoltage - SENSOR_ZERO_VOLTAGE) *
         SENSOR_FULL_SCALE_PRESSURE_G / voltageRange;
}

float Calculate_Median_Pressure_G(uint8_t channelIndex) {
  float sortedSamples[PRESSURE_MEDIAN_WINDOW_SIZE] = {};

  for (uint8_t sampleIndex = 0;
       sampleIndex < Pressure_Median_Sample_Count;
       ++sampleIndex) {
    sortedSamples[sampleIndex] =
        Pressure_Median_Buffer[channelIndex][sampleIndex];
  }

  for (uint8_t sampleIndex = 1;
       sampleIndex < Pressure_Median_Sample_Count;
       ++sampleIndex) {
    const float valueToInsert = sortedSamples[sampleIndex];
    int8_t sortedIndex = static_cast<int8_t>(sampleIndex) - 1;

    while (sortedIndex >= 0 &&
           sortedSamples[sortedIndex] > valueToInsert) {
      sortedSamples[sortedIndex + 1] = sortedSamples[sortedIndex];
      --sortedIndex;
    }

    sortedSamples[sortedIndex + 1] = valueToInsert;
  }

  const uint8_t middleIndex = Pressure_Median_Sample_Count / 2U;
  if (Pressure_Median_Sample_Count % 2U == 0U) {
    return (sortedSamples[middleIndex - 1U] + sortedSamples[middleIndex]) /
           2.0f;
  }

  return sortedSamples[middleIndex];
}

void Update_Pressure_Filter() {
  for (uint8_t channelIndex = 0;
       channelIndex < ESP32ADC1_CHANNEL_COUNT;
       ++channelIndex) {
    const ESP32ADC1VoltageData &data =
        ADC1_Voltage_Sampler.GetChannelData(channelIndex);
    Pressure_Median_Buffer[channelIndex][Pressure_Median_Index] =
        Convert_Voltage_To_Pressure_G(data.voltage_V);
  }

  Pressure_Median_Index =
      (Pressure_Median_Index + 1U) % PRESSURE_MEDIAN_WINDOW_SIZE;
  if (Pressure_Median_Sample_Count < PRESSURE_MEDIAN_WINDOW_SIZE) {
    ++Pressure_Median_Sample_Count;
  }

  for (uint8_t channelIndex = 0;
       channelIndex < ESP32ADC1_CHANNEL_COUNT;
       ++channelIndex) {
    const float medianPressureG = Calculate_Median_Pressure_G(channelIndex);

    if (!Kalman_Is_Initialized[channelIndex]) {
      Kalman_Estimate_G[channelIndex] = medianPressureG;
      Kalman_Error_Covariance[channelIndex] = KALMAN_MEASUREMENT_NOISE;
      Kalman_Is_Initialized[channelIndex] = true;
      continue;
    }

    Kalman_Error_Covariance[channelIndex] += KALMAN_PROCESS_NOISE;
    const float kalmanGain = Kalman_Error_Covariance[channelIndex] /
        (Kalman_Error_Covariance[channelIndex] + KALMAN_MEASUREMENT_NOISE);
    Kalman_Estimate_G[channelIndex] += kalmanGain *
        (medianPressureG - Kalman_Estimate_G[channelIndex]);
    Kalman_Error_Covariance[channelIndex] *= 1.0f - kalmanGain;
  }
}

void Pressure_Queue_Send_Latest_Sample() {
  if (Pressure_Queue == nullptr) {
    return;
  }

  PressureSample sample = {};
  for (uint8_t channelIndex = 0;
       channelIndex < ESP32ADC1_CHANNEL_COUNT;
       ++channelIndex) {
    sample.pressure_g[channelIndex] = Kalman_Estimate_G[channelIndex];
  }
  sample.sampleTimeMs = millis();

  // The producer must never wait. If all three records are pending, discard
  // the oldest record so the queue remains FIFO for the newest samples.
  if (xQueueSendToBack(Pressure_Queue, &sample, 0) == pdPASS) {
    return;
  }

  PressureSample discardedSample;
  if (xQueueReceive(Pressure_Queue, &discardedSample, 0) == pdPASS) {
    ++Pressure_Queue_Overwrite_Count;
  }
  xQueueSendToBack(Pressure_Queue, &sample, 0);
}

void Robot_Process_Pressure_Queue() {
  PressureSample receivedSample;

  // Receive pending records in insertion order. The latest completed record
  // becomes the value available to future contact-control logic.
  while (xQueueReceive(Pressure_Queue, &receivedSample, 0) == pdPASS) {
    Latest_Pressure_Sample = receivedSample;
    Latest_Pressure_Sample_Available = true;
  }
}

void Robot_Print_Filtered_Pressures() {
  if (!Latest_Pressure_Sample_Available) {
    return;
  }

  const uint32_t currentTimeMs = millis();
  if (currentTimeMs - Last_Pressure_Output_Time_Ms <
      PRESSURE_SERIAL_OUTPUT_PERIOD_MS) {
    return;
  }
  Last_Pressure_Output_Time_Ms = currentTimeMs;

  Serial.print(F("Pressure(g) | "));
  for (uint8_t channelIndex = 0;
       channelIndex < ESP32ADC1_CHANNEL_COUNT;
       ++channelIndex) {
    Serial.printf(
        "P%u: %.1f",
        channelIndex + 1U,
        Latest_Pressure_Sample.pressure_g[channelIndex]);
    if (channelIndex < ESP32ADC1_CHANNEL_COUNT - 1U) {
      Serial.print(F(" | "));
    }
  }
  Serial.println();
}

void JY61P_Queue_Send_Latest_Sample(const JY61PData &data) {
  if (JY61P_Queue == nullptr) {
    return;
  }

  JY61PSample sample = {};
  sample.data = data;
  sample.sampleTimeMs = millis();

  // The JY61P producer never waits. When three IMU records are pending,
  // replace the oldest record with the newest complete measurement.
  if (xQueueSendToBack(JY61P_Queue, &sample, 0) == pdPASS) {
    return;
  }

  JY61PSample discardedSample;
  if (xQueueReceive(JY61P_Queue, &discardedSample, 0) == pdPASS) {
    ++JY61P_Queue_Overwrite_Count;
  }
  xQueueSendToBack(JY61P_Queue, &sample, 0);
}

void Robot_Process_JY61P_Queue() {
  JY61PSample receivedSample;

  // Receive pending IMU records in insertion order and retain the newest one
  // for future attitude-aware climbing control.
  while (xQueueReceive(JY61P_Queue, &receivedSample, 0) == pdPASS) {
    Latest_JY61P_Sample = receivedSample;
    Latest_JY61P_Sample_Available = true;
  }
}

void Robot_Print_JY61P_Data() {
  if (!Latest_JY61P_Sample_Available) {
    return;
  }

  const uint32_t currentTimeMs = millis();
  if (currentTimeMs - Last_JY61P_Output_Time_Ms <
      JY61P_SERIAL_OUTPUT_PERIOD_MS) {
    return;
  }
  Last_JY61P_Output_Time_Ms = currentTimeMs;

  const JY61PData &data = Latest_JY61P_Sample.data;
  Serial.printf(
      "JY61P | Ax:%.3f Ay:%.3f Az:%.3f g | Gx:%.3f Gy:%.3f Gz:%.3f dps | Roll:%.3f Pitch:%.3f Yaw:%.3f deg\n",
      data.acceleration_g[0],
      data.acceleration_g[1],
      data.acceleration_g[2],
      data.angular_velocity_dps[0],
      data.angular_velocity_dps[1],
      data.angular_velocity_dps[2],
      data.angle_deg[0],
      data.angle_deg[1],
      data.angle_deg[2]);
}
*/