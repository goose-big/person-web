#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <SPI.h>
#include <SD.h>

#define SCREEN_WIDTH 128
#define SCREEN_HEIGHT 64

#define OLED_SDA 3
#define OLED_SCL 15

#define BUTTON_PIN 17
#define button 18
#define RELAY_PIN 21

#define MQ136_PIN1  1
#define MQ137_PIN1  2
#define MQ135_PIN1  4
#define MQ2_PIN1    5

#define MQ2_PIN2    6
#define MQ137_PIN2  7
#define MQ136_PIN2  8
#define MQ135_PIN2  9

#define SD_CS   39
#define SD_SCK  40
#define SD_MOSI 41
#define SD_MISO 42

SPIClass sdSPI(FSPI);

bool lastState = LOW;
bool lastStateN = LOW;

Adafruit_SSD1306 display(SCREEN_WIDTH, SCREEN_HEIGHT, &Wire, -1);
unsigned state1 = 0;
unsigned state2 = 0;
void setup() {
  // put your setup code here, to run once:

  Serial.begin(115200);
  delay(1000); // 增加启动延时，等待串口和电源稳定
  Serial.println("\n--- 系统开机启动 ---");

  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(button,INPUT_PULLUP);
  
  // 继电器初始化，确保开机时气泵处于关闭状态
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW); // 如果你的MOS板是低电平触发，请把这里改成 HIGH
  Serial.println("继电器初始化完成");

  pinMode(MQ136_PIN1, INPUT);
  pinMode(MQ137_PIN1, INPUT);
  pinMode(MQ135_PIN1, INPUT);
  pinMode(MQ2_PIN1, INPUT);

  pinMode(MQ2_PIN2, INPUT);
  pinMode(MQ137_PIN2, INPUT);
  pinMode(MQ136_PIN2, INPUT);
  pinMode(MQ135_PIN2, INPUT);

  Serial.println("[调试] 所有引脚初始化完成");

  Serial.println("正在初始化 SD 卡...");
  Serial.print("[调试] SD 引脚: SCK=");
  Serial.print(SD_SCK);
  Serial.print(" MISO=");
  Serial.print(SD_MISO);
  Serial.print(" MOSI=");
  Serial.print(SD_MOSI);
  Serial.print(" CS=");
  Serial.println(SD_CS);

  sdSPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  if (!SD.begin(SD_CS, sdSPI, 1000000)) {
    Serial.println("[错误] SD 卡挂载失败 (Card Mount Failed)");
    Serial.println("[提示] 请检查 SD 卡是否插入、是否格式化为 FAT32、SPI 引脚接线是否正确");
    // return; // 注释掉这行，防止因为没有SD卡导致后续的OLED屏幕无法初始化
  } else {
    Serial.println("[调试] SD 卡挂载成功");
  }


  Serial.println("正在初始化 I2C 屏幕...");
  Serial.print("[调试] OLED 引脚: SDA=");
  Serial.print(OLED_SDA);
  Serial.print(" SCL=");
  Serial.println(OLED_SCL);
  Wire.begin(OLED_SDA, OLED_SCL);

  // OLED地址：0x3C（最常见）
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("[错误] OLED 初始化失败");
    Serial.println("[提示] 请检查 OLED 接线、I2C 地址(0x3C)是否正确，或运行 I2C 扫描程序");
    // while (1); // 注释掉这行，防止因为屏幕问题卡死整个程序
  } else {
    Serial.println("OLED初始化成功");
    display.clearDisplay();
    display.setTextSize(2);
    display.setTextColor(WHITE);
    display.setCursor(10,20);
    display.println("Ready");
    display.display();
  }
  Serial.println("[调试] setup() 初始化完成，进入主循环");
}

void loop() {
  // put your main code here, to run repeatedly:
  bool state = digitalRead(BUTTON_PIN);
  if(state == HIGH && lastState == LOW) {
    delay(20);
    state1++;
    if(state1>=13) state1=0;
    
    Serial.println("\n--- [菜单按键(BUTTON_PIN)] 被按下 ---");
    Serial.print("当前菜单模式 (state1): ");
    Serial.println(state1);
    if (state1 <= 11) {
      Serial.print("屏幕当前显示并选中: 第 ");
      Serial.print(state1 + 1);
      Serial.println(" 项");
    } else if (state1 == 12) {
      Serial.println("屏幕当前显示并选中: clear");
    }
  }
  lastState=state;
  switch(state1){
    case 0: 
    display.clearDisplay();

  display.setTextSize(2);
  display.setTextColor(WHITE);
  display.setCursor(10,0);
  display.println("1       $");

  display.setCursor(10,20);
  display.println("2       ");

  display.setCursor(10,40);
  display.println("3      ");

  display.display();
  state2 = 1;
    break;

    case 1:
  display.clearDisplay();

  display.setTextSize(2);
  display.setTextColor(WHITE);
  display.setCursor(10,0);
  display.println("1       ");

  display.setCursor(10,20);
  display.println("2       $");

  display.setCursor(10,40);
  display.println("3      ");

  display.display();
  state2 = 2;
    break;


    case 2:
   display.clearDisplay();

  display.setTextSize(2);
  display.setTextColor(WHITE);
  display.setCursor(10,0);
  display.println("1       ");

  display.setCursor(10,20);
  display.println("2       ");

  display.setCursor(10,40);
  display.println("3       $");

  display.display();
  state2 = 3;
    break;

  case 3:
display.clearDisplay();

  display.setTextSize(2);
  display.setTextColor(WHITE);
  display.setCursor(10,0);
  display.println("4       $");

  display.setCursor(10,20);
  display.println("5       ");

  display.setCursor(10,40);
  display.println("6      ");

  display.display();
state2 = 4;
  break;

  case 4:
display.clearDisplay();

  display.setTextSize(2);
  display.setTextColor(WHITE);
  display.setCursor(10,0);
  display.println("4       ");

  display.setCursor(10,20);
  display.println("5       $");

  display.setCursor(10,40);
  display.println("6      ");

  display.display();
state2 = 5;
  break;

  case 5:
 display.clearDisplay();

  display.setTextSize(2);
  display.setTextColor(WHITE);
  display.setCursor(10,0);
  display.println("4       ");

  display.setCursor(10,20);
  display.println("5       ");

  display.setCursor(10,40);
  display.println("6       $");

  display.display();
  state2 = 6;
  break;

  case 6:
display.clearDisplay();

  display.setTextSize(2);
  display.setTextColor(WHITE);
  display.setCursor(10,0);
  display.println("7       $");

  display.setCursor(10,20);
  display.println("8       ");

  display.setCursor(10,40);
  display.println("9      ");

  display.display();
  state2 = 7;
  break;

  case 7:
display.clearDisplay();

  display.setTextSize(2);
  display.setTextColor(WHITE);
  display.setCursor(10,0);
  display.println("7       ");

  display.setCursor(10,20);
  display.println("8       $");

  display.setCursor(10,40);
  display.println("9      ");

  display.display();
  state2 = 8;
  break;

  case 8:
display.clearDisplay();

  display.setTextSize(2);
  display.setTextColor(WHITE);
  display.setCursor(10,0);
  display.println("7       ");

  display.setCursor(10,20);
  display.println("8       ");

  display.setCursor(10,40);
  display.println("9       $");

  display.display();
  state2 = 9;
  break;


  case 9:
display.clearDisplay();

  display.setTextSize(2);
  display.setTextColor(WHITE);
  display.setCursor(10,0);
  display.println("10      $");

  display.setCursor(10,20);
  display.println("11       ");

  display.setCursor(10,40);
  display.println("12      ");

  display.display();
  state2 = 10;
  break;

  case 10:
display.clearDisplay();

  display.setTextSize(2);
  display.setTextColor(WHITE);
  display.setCursor(10,0);
  display.println("10       ");

  display.setCursor(10,20);
  display.println("11      $");

  display.setCursor(10,40);
  display.println("12      ");

  display.display();
  state2 = 11;
  break;

  case 11:
  display.clearDisplay();  

  display.setTextSize(2);
  display.setTextColor(WHITE);
  display.setCursor(10,0);
  display.println("10       ");

  display.setCursor(10,20);
  display.println("11       ");

  display.setCursor(10,40);
  display.println("12      $");

  display.display();
  state2 = 12;
  break;

  case 12:
  display.clearDisplay();  

  display.setTextSize(2);

  display.setTextColor(WHITE);
  display.setCursor(20,20);
  display.println("clear");
  display.display();
  state2 = 13;
  break;
  }

  bool stateN = digitalRead(button);
  if(stateN == HIGH && lastStateN == LOW) {
    delay(20);
    
    Serial.println("\n--- [确认/执行按键(button)] 被按下 ---");
    Serial.print("当前执行模式 (state2): ");
    Serial.println(state2);
    
    if(state2!=13)
    {
    Serial.println("屏幕当前显示: start (开始采集数据...)");
    Serial.println("[调试] 继电器打开 (气泵启动)，RELAY_PIN=HIGH");
    digitalWrite(RELAY_PIN, HIGH);
    display.clearDisplay();  

    display.setTextSize(2);
    display.setTextColor(WHITE);
    display.setCursor(20,20);
    display.println("start");
    display.display();
    delay(8000);
    digitalWrite(RELAY_PIN, LOW);
    Serial.println("[调试] 继电器关闭 (气泵停止)，RELAY_PIN=LOW");
    }

    File file = SD.open("/data.csv", FILE_APPEND);
    if (file) {
      file.println("num,mq-135,mq-136,mq-137,mq-2");
      Serial.println("[调试] 已打开 /data.csv 并写入表头");
    } else {
      Serial.println("[错误] 无法打开 /data.csv 进行追加写入 (Failed to open file for appending)");
      Serial.println("[提示] 请确认 SD 卡已挂载、卡内有足够空间、/data.csv 可写");
    }
    uint16_t num;
    for(num=0;num<300;num++)
    {
      int value1 = analogRead(MQ136_PIN1);
      int value2 = analogRead(MQ137_PIN1);
      int value3 = analogRead(MQ135_PIN1);
      int value4 = analogRead(MQ2_PIN1);

      int value5 = analogRead(MQ2_PIN2);
      int value6 = analogRead(MQ137_PIN2);
      int value7 = analogRead(MQ136_PIN2);
      int value8 = analogRead(MQ135_PIN2);

      int MQ_135 = (value3 + value8)/2;
      int MQ_136 = (value1 + value7)/2;
      int MQ_137 = (value2 + value6)/2;
      int MQ_2 = (value4 + value5)/2;

      if (state2 >= 1 && state2 <= 12) {
        if (file) {
          file.print(state2);
          file.print(",");
          file.print(MQ_135);
          file.print(",");
          file.print(MQ_136);
          file.print(",");
          file.print(MQ_137);
          file.print(",");
          file.println(MQ_2);
        }
        Serial.println(String(state2) + "," + String(MQ_135) + "," + String(MQ_136) + "," + String(MQ_137) + "," + String(MQ_2));
      }
      delay(50);
      if(state2==13)break;
    }
    Serial.print("[调试] 采集循环结束，共采集 ");
    Serial.print(num);
    Serial.println(" 组数据");
    if (file) {
      file.println();
      file.close();
      Serial.println("[调试] /data.csv 已关闭保存");
    }

    if(state2==13)
    {
      Serial.println("执行动作: 清除旧文件 (clear)");
      // 删除旧文件
      if (SD.exists("/data.csv")) {
        if (SD.remove("/data.csv")) {
          Serial.println("/data.csv 删除成功！");
        } else {
          Serial.println("/data.csv 删除失败！");
        }
      } else {
        Serial.println("/data.csv 不存在");
      }
      state1=0;
    }
  }
  lastStateN=stateN;
}