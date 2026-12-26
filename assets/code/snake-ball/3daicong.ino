#include <esp_now.h>
#include <WiFi.h>

#define STBY  22
#define PWMA  19
#define AIN1  23
#define AIN2  18
#define BIN1 32
#define BIN2 33
#define PWMB 25

#define DEVICE_ID 1  

int motorSpeed = 150;

typedef struct {
  int to_device;
  int action;
} Packet;
Packet recvData;

void carForward()
{
  digitalWrite(AIN1,HIGH);digitalWrite(AIN2,LOW);
  analogWrite(PWMA,motorSpeed);
  digitalWrite(BIN1,HIGH);digitalWrite(BIN2,LOW);
  analogWrite(PWMB,motorSpeed);
}
void carBackward()
{
  digitalWrite(AIN1,LOW);digitalWrite(AIN2,HIGH);
  analogWrite(PWMA,motorSpeed);
  digitalWrite(BIN1,LOW);digitalWrite(BIN2,HIGH);
  analogWrite(PWMB,motorSpeed);
}
void carTurnLeft()
{
  digitalWrite(AIN1,LOW);digitalWrite(AIN2,HIGH);
  analogWrite(PWMA,motorSpeed);
  digitalWrite(BIN1,HIGH);digitalWrite(BIN2,LOW);
  analogWrite(PWMB,motorSpeed);
}
void carTurnRight()
{
  digitalWrite(AIN1,HIGH);digitalWrite(AIN2,LOW);
  analogWrite(PWMA,motorSpeed);
  digitalWrite(BIN1,LOW);digitalWrite(BIN2,HIGH);
  analogWrite(PWMB,motorSpeed);
}
void carStop()
{
  analogWrite(PWMA,0);
  digitalWrite(AIN1,HIGH);digitalWrite(AIN2,HIGH);
  analogWrite(PWMB,0);
  digitalWrite(BIN1,HIGH);digitalWrite(BIN2,HIGH);
}

void recvCallback(const esp_now_recv_info_t *recvInfo, const uint8_t *recvBuf, int len)
{
  memcpy(&recvData, recvBuf, sizeof(recvData));
  Serial.print("目标设备：");
  Serial.print(recvData.to_device);
  Serial.print("  收到指令 action = ");
  Serial.println(recvData.action);

  // ========== 新增判断：只执行发给自己的指令 ==========
  if(recvData.to_device != DEVICE_ID){
    return; // 不是发给本车，直接退出，不执行电机动作
  }

  // 每次收到数据包先刹车，再执行新动作，解决指令残留
  carStop();
  delay(20);

  switch(recvData.action)
  {
    case 1: carForward(); break;
    case 2: carBackward(); break;
    case 3: carTurnLeft(); break;
    case 4: carTurnRight(); break;
    case 0: carStop(); break;
  }
}

void setup()
{
  Serial.begin(115200);
  pinMode(STBY,OUTPUT);
  pinMode(PWMA,OUTPUT);
  pinMode(AIN1,OUTPUT);
  pinMode(AIN2,OUTPUT);
  pinMode(PWMB,OUTPUT);
  pinMode(BIN1,OUTPUT);
  pinMode(BIN2,OUTPUT);
  
  digitalWrite(STBY,HIGH);
  carStop();

  WiFi.mode(WIFI_STA);
  WiFi.channel(1);
  delay(500);

  Serial.print("小车MAC地址：");
  Serial.println(WiFi.macAddress());
  Serial.print("本车设备ID：");
  Serial.println(DEVICE_ID);

  if(esp_now_init() == ESP_OK){
    esp_now_register_recv_cb(recvCallback);
    Serial.println("小车ESP-NOW接收端就绪");
  }else{
    Serial.println("小车ESP-NOW初始化失败");
  }
}

void loop()
{

}