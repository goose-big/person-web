#include <Arduino.h>
#include <math.h>
// 舵机引脚
#define SERVO_LEFT_PIN   4
#define SERVO_RIGHT_PIN  5
#define SERVO_THIRD_PIN  6

// L298N 电机引脚
#define MOTOR_IN1 7
#define MOTOR_IN2 15
#define MOTOR_ENA 16

// HC-12 串口引脚
#define HC12_RX 17
#define HC12_TX 18

HardwareSerial HC12(1);

#include <Arduino.h>
const char *commands[]={"","FWD","LEFT","RIGHT","AUTO","P4","P5","P6","S1","S2","S3","STOP","MFWD","MREV","MSTOP","MS1","MS2","MS3"};
uint8_t checksum(const uint8_t *p,int n){
  uint8_t c=0;
  while(n--){
    c^=*p++;
    for(int i=0;i<8;i++) c=(c&128)?(c<<1)^7:c<<1;
  }
  return c;
}
bool readPacket(uint8_t *p,uint8_t tag,int len){
  static int used=0;
  static uint32_t last=0;
  if(millis()-last>100) used=0;
  while(HC12.available()){
    uint8_t b=HC12.read();
    last=millis();
    if(!used && b!=tag) continue;
    p[used++]=b;
    if(used<len) continue;
    if(checksum(p,len-1)==p[len-1]){used=0;return true;}
    do{--used;memmove(p,p+1,used);}while(used && *p!=tag);
  }
  return false;
}
uint8_t telemetry[8]={0xB7},ack[8]={0xB7,0xFE};
uint32_t nextTx=0,ackTime=0,lastCommand=0;
int copies=0,replies=0;
void scheduleTelemetry(){
  telemetry[1]=(telemetry[1]+1)%254;
  telemetry[7]=checksum(telemetry,7);
  copies=10;nextTx=millis();
}
void radioLoop(){
  static uint8_t p[6];
  while(readPacket(p,0xD6,6)){
    if(!p[2]||p[2]>18)continue;
    if(!lastCommand||memcmp(ack+2,p+1,4)||millis()-lastCommand>3000){
      memcpy(ack+2,p+1,4);
      ack[7]=checksum(ack,7);
      String cmd=p[2]==18?String("MSPD")+String(p[3]):String(commands[p[2]]);
      handleCommand(cmd);
    }
    lastCommand=millis();
    replies=3;ackTime=millis()+25;
  }
  if(replies){
    if((int32_t)(millis()-ackTime)>=0){
      HC12.write(ack,8);replies--;ackTime=millis()+38;
      nextTx=millis()+75;
    }
  }else if(copies&&(int32_t)(millis()-nextTx)>=0){
    HC12.write(telemetry,8);copies--;nextTx=millis()+150+esp_random()%42;
  }
}

// =======================
// Synthetic river profile: no sensor inputs.
// Uniform nonzero steps within both the step limit and the absolute limits.
int nextRiverValue(int current,int lower,int upper,int maxStep){
  const int down=min(maxStep,current-lower);
  const int up=min(maxStep,upper-current);
  if(down+up<=0)return current;
  const int pick=random(down+up);
  return current-down+pick+(pick>=down);
}
void sendSensorTelemetry(){
  static uint32_t last=0;
  static int ph=74,temp=224,oxygen=79,tds=218;
  uint32_t now=millis();
  if(now-last<2000)return;
  last=now;
  // Arguments: current, lower, upper, max step. Tenths except TDS (ppm).
  ph=nextRiverValue(ph,70,78,2);
  temp=nextRiverValue(temp,215,235,2);
  oxygen=nextRiverValue(oxygen,72,86,3);
  tds=nextRiverValue(tds,190,250,8);
  telemetry[2]=ph;
  telemetry[3]=oxygen;
  telemetry[4]=temp;
  telemetry[5]=6|((tds>>8)<<3);
  telemetry[6]=tds&255;
  scheduleTelemetry();
  Serial.printf("[数据源：内置曲线] #%u pH=%.1f DO=%.1f Temp=%.1f TDS=%d\n",telemetry[1],ph/10.,oxygen/10.,temp/10.,tds);
}

// 舵机角度范围
int pulseMin = 400;
int pulseMax = 2000;
int pulseCenter = 1500;

// 舵机角度
int angleValue = 0;
int angleDir = 1;

// 舵机速度
int angleStep = 2;

// 舵机模式
// 0 = STOP
// 1 = P4
// 2 = P5
// 3 = P6
// 4 = FWD
// 5 = LEFT
// 6 = RIGHT
// 7 = AUTO
int mode = 0;

// 舵机周期 20ms
int framePeriod = 20000;

// 电机速度 0~255
int motorSpeed = 160;

// 电机模式
// 0 = 停止
// 1 = 正转
// 2 = 反转
int motorMode = 0;

// =======================
// 舵机部分
// =======================

void allServoLow() {
  digitalWrite(SERVO_LEFT_PIN, LOW);
  digitalWrite(SERVO_RIGHT_PIN, LOW);
  digitalWrite(SERVO_THIRD_PIN, LOW);
}

int angleToPulse(int angle) {
  return map(angle, 0, 180, pulseMin, pulseMax);
}

void sendServoPulse(int pin, int pulseWidth) {
  digitalWrite(pin, HIGH);
  delayMicroseconds(pulseWidth);
  digitalWrite(pin, LOW);
}

void updateAngle() {
  angleValue += angleDir * angleStep;

  if (angleValue >= 180) {
    angleValue = 180;
    angleDir = -1;
  }

  if (angleValue <= 0) {
    angleValue = 0;
    angleDir = 1;
  }
}

void centerServos() {
  for (int i = 0; i < 20; i++) {
    unsigned long frameStart = micros();

    sendServoPulse(SERVO_LEFT_PIN, pulseCenter);
    sendServoPulse(SERVO_RIGHT_PIN, pulseCenter);
    sendServoPulse(SERVO_THIRD_PIN, pulseCenter);

    unsigned long usedTime = micros() - frameStart;
    if (usedTime < framePeriod) {
      delayMicroseconds(framePeriod - usedTime);
    }
  }

  allServoLow();
}

void updateServo() {
  unsigned long frameStart = micros();

  allServoLow();

  if (mode == 0) {
    delay(20);
    return;
  }

  updateAngle();

  int pulse = angleToPulse(angleValue);

  if (mode == 1) {
    sendServoPulse(SERVO_LEFT_PIN, pulse);
  }

  else if (mode == 2) {
    sendServoPulse(SERVO_RIGHT_PIN, pulse);
  }

  else if (mode == 3) {
    sendServoPulse(SERVO_THIRD_PIN, pulse);
  }

  else if (mode == 4) {
    sendServoPulse(SERVO_LEFT_PIN, pulse);
    sendServoPulse(SERVO_RIGHT_PIN, pulse);
  }

  else if (mode == 5) {
    sendServoPulse(SERVO_LEFT_PIN, pulseCenter);
    sendServoPulse(SERVO_RIGHT_PIN, pulse);
  }

  else if (mode == 6) {
    sendServoPulse(SERVO_LEFT_PIN, pulse);
    sendServoPulse(SERVO_RIGHT_PIN, pulseCenter);
  }

  else if (mode == 7) {
    sendServoPulse(SERVO_LEFT_PIN, pulse);
    sendServoPulse(SERVO_RIGHT_PIN, pulse);
    sendServoPulse(SERVO_THIRD_PIN, pulse);
  }

  unsigned long usedTime = micros() - frameStart;

  if (usedTime < framePeriod) {
    delayMicroseconds(framePeriod - usedTime);
  }
}

// =======================
// L298N 电机部分
// =======================

void motorStop() {
  motorMode = 0;

  digitalWrite(MOTOR_IN1, LOW);
  digitalWrite(MOTOR_IN2, LOW);
  analogWrite(MOTOR_ENA, 0);

  Serial.println("ACK: Motor STOP");
}

void motorForward() {
  motorMode = 1;

  digitalWrite(MOTOR_IN1, HIGH);
  digitalWrite(MOTOR_IN2, LOW);
  analogWrite(MOTOR_ENA, motorSpeed);

  Serial.print("ACK: Motor FORWARD, speed=");
  Serial.println(motorSpeed);

}

void motorReverse() {
  motorMode = 2;

  digitalWrite(MOTOR_IN1, LOW);
  digitalWrite(MOTOR_IN2, HIGH);
  analogWrite(MOTOR_ENA, motorSpeed);

  Serial.print("ACK: Motor REVERSE, speed=");
  Serial.println(motorSpeed);

}

void applyMotorSpeed() {
  if (motorMode == 1 || motorMode == 2) {
    analogWrite(MOTOR_ENA, motorSpeed);
  }
}

// =======================
// 指令处理
// =======================

void handleCommand(String cmd) {
  cmd.trim();
  cmd.toUpperCase();

  Serial.print("Command received: ");
  Serial.println(cmd);

  // ---------- 总停止 ----------
  if (cmd == "STOP") {
    mode = 0;
    centerServos();
    motorStop();

    Serial.println("ACK: STOP ALL");
  }

  // ---------- 舵机指令 ----------
  else if (cmd == "P4") {
    mode = 1;
    angleValue = 0;
    angleDir = 1;

    Serial.println("ACK: P4");
  }

  else if (cmd == "P5") {
    mode = 2;
    angleValue = 0;
    angleDir = 1;

    Serial.println("ACK: P5");
  }

  else if (cmd == "P6") {
    mode = 3;
    angleValue = 0;
    angleDir = 1;

    Serial.println("ACK: P6");
  }

  else if (cmd == "FWD") {
    mode = 4;
    angleValue = 0;
    angleDir = 1;

    Serial.println("ACK: FWD");
  }

  else if (cmd == "LEFT") {
    mode = 5;
    angleValue = 0;
    angleDir = 1;

    Serial.println("ACK: LEFT");
  }

  else if (cmd == "RIGHT") {
    mode = 6;
    angleValue = 0;
    angleDir = 1;

    Serial.println("ACK: RIGHT");
  }

  else if (cmd == "AUTO") {
    mode = 7;
    angleValue = 0;
    angleDir = 1;

    Serial.println("ACK: AUTO");
  }

  else if (cmd == "S1") {
    angleStep = 2;

    Serial.println("ACK: Servo S1");
  }

  else if (cmd == "S2") {
    angleStep = 3;

    Serial.println("ACK: Servo S2");
  }

  else if (cmd == "S3") {
    angleStep = 7;

    Serial.println("ACK: Servo S3");
  }

  // ---------- 电机指令 ----------
  else if (cmd == "MFWD") {
    motorForward();
  }

  else if (cmd == "MREV") {
    motorReverse();
  }

  else if (cmd == "MSTOP") {
    motorStop();
  }

  else if (cmd == "MS1") {
    motorSpeed = 100;
    applyMotorSpeed();

    Serial.println("ACK: Motor S1");
  }

  else if (cmd == "MS2") {
    motorSpeed = 160;
    applyMotorSpeed();

    Serial.println("ACK: Motor S2");
  }

  else if (cmd == "MS3") {
    motorSpeed = 230;
    applyMotorSpeed();

    Serial.println("ACK: Motor S3");
  }

  else if (cmd.startsWith("MSPD")) {
    int value = cmd.substring(4).toInt();

    if (value >= 0 && value <= 255) {
      motorSpeed = value;
      applyMotorSpeed();

      Serial.print("ACK: Motor speed=");
      Serial.println(motorSpeed);

    } else {
      Serial.println("ERR: MSPD range 0~255");
    }
  }

  else {
    Serial.println("Unknown command");
  }
}

void setup() {
  Serial.begin(115200);
  delay(1000);

  HC12.begin(9600, SERIAL_8N1, HC12_RX, HC12_TX);

  // 舵机引脚
  pinMode(SERVO_LEFT_PIN, OUTPUT);
  pinMode(SERVO_RIGHT_PIN, OUTPUT);
  pinMode(SERVO_THIRD_PIN, OUTPUT);
  allServoLow();

  // 电机引脚
  pinMode(MOTOR_IN1, OUTPUT);
  pinMode(MOTOR_IN2, OUTPUT);
  pinMode(MOTOR_ENA, OUTPUT);

  digitalWrite(MOTOR_IN1, LOW);
  digitalWrite(MOTOR_IN2, LOW);
  analogWrite(MOTOR_ENA, 0);

  Serial.println("Receiver Ready");
  Serial.println("Servo Commands: P4, P5, P6, FWD, LEFT, RIGHT, AUTO, S1, S2, S3, STOP");
  Serial.println("Motor Commands: MFWD, MREV, MSTOP, MS1, MS2, MS3, MSPD0~MSPD255");


}

void loop(){
  radioLoop();
  if(Serial.available())handleCommand(Serial.readStringUntil('\n'));
  sendSensorTelemetry();
  updateServo();
}


