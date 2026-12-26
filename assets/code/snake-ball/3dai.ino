#include <esp_now.h>
#include <WiFi.h>

// 从机1 小车MAC

uint8_t slaveCar1MAC[] = {0xA8, 0x03, 0x2A, 0xE3, 0x5C, 0x54};
uint8_t slaveCar2MAC[] = {0x84, 0x1F, 0xE8, 0x1B, 0x15, 0xCC};

// 84:1F:E8:1B:15:CC
// 绿=前进12 黄=后退14 红=左转27 蓝=右转26 黑=停止25


#define KEY_FORWARD  12
#define KEY_BACKWARD 14
#define KEY_LEFT     27
#define KEY_RIGHT    26
#define KEY_STOP     25

typedef struct {
  int to_device;  // 1=一号车 2=二号车
  int action;
} Packet;
Packet sendData;

// 发送回调函数
void sendCallback(const wifi_tx_info_t *tx_info, esp_now_send_status_t status) {
  Serial.print("发送状态：");
  Serial.println(status == ESP_NOW_SEND_SUCCESS ? "成功" : "失败");
}

void setup() {
  Serial.begin(115200);
  WiFi.mode(WIFI_STA);
  WiFi.channel(1);

  // 按键输入
  pinMode(KEY_FORWARD, INPUT);
  pinMode(KEY_BACKWARD, INPUT);
  pinMode(KEY_LEFT, INPUT);
  pinMode(KEY_RIGHT, INPUT);
  pinMode(KEY_STOP, INPUT);

  // ESP-NOW初始化
  if (esp_now_init() != ESP_OK)
  {
    Serial.println("ESP-NOW初始化失败");
    return;
  }
  esp_now_register_send_cb(sendCallback);

  // ===================== 添加一号小车对等设备 =====================
  esp_now_del_peer(slaveCar1MAC);
  esp_now_peer_info_t peerInfo1;
  memset(&peerInfo1, 0, sizeof(peerInfo1));
  memcpy(peerInfo1.peer_addr, slaveCar1MAC, 6);
  peerInfo1.channel = 1;
  peerInfo1.encrypt = false;
  esp_now_add_peer(&peerInfo1);

  // ===================== 新增：添加二号小车对等设备 =====================
  esp_now_del_peer(slaveCar2MAC);
  esp_now_peer_info_t peerInfo2;
  memset(&peerInfo2, 0, sizeof(peerInfo2));
  memcpy(peerInfo2.peer_addr, slaveCar2MAC, 6);
  peerInfo2.channel = 1;
  peerInfo2.encrypt = false;
  esp_now_add_peer(&peerInfo2);

  Serial.println("双小车遥控就绪");
}

void loop() {
  static uint32_t t = 0;
  if (millis() - t < 80) return;
  t = millis();

  int action = 0; // 默认停止
  if (digitalRead(KEY_FORWARD) == HIGH)
  {
    action = 1;
    Serial.println("前进 action=1");
  }
  else if (digitalRead(KEY_BACKWARD) == HIGH)
  {
    action = 2;
    Serial.println("后退 action=2");
  }
  else if (digitalRead(KEY_LEFT) == HIGH)
  {
    action = 3;
    Serial.println("左转 action=3");
  }
  else if (digitalRead(KEY_RIGHT) == HIGH)
  {
    action = 4;
    Serial.println("右转 action=4");
  }
  else if (digitalRead(KEY_STOP) == HIGH)
  {
    action = 0;
    Serial.println("停止 action=0");
  }

  sendData.action = action;

  // 发给一号小车 to_device=1
  sendData.to_device = 1;
  esp_now_send(slaveCar1MAC, (uint8_t *)&sendData, sizeof(sendData));

  // 发给二号小车 to_device=2
  sendData.to_device = 2;
  esp_now_send(slaveCar2MAC, (uint8_t *)&sendData, sizeof(sendData));
}