#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>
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

#define DHTPIN       16 
#define DHTTYPE     DHT11
DHT dht(DHTPIN, DHTTYPE);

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
  pinMode(BUTTON_PIN, INPUT_PULLUP);
  pinMode(button,INPUT_PULLUP);
  pinMode(RELAY_PIN, OUTPUT);
  digitalWrite(RELAY_PIN, LOW);

  pinMode(MQ136_PIN1, INPUT);
  pinMode(MQ137_PIN1, INPUT);
  pinMode(MQ135_PIN1, INPUT);
  pinMode(MQ2_PIN1, INPUT);

  pinMode(MQ2_PIN2, INPUT);
  pinMode(MQ137_PIN2, INPUT);
  pinMode(MQ136_PIN2, INPUT);
  pinMode(MQ135_PIN2, INPUT);

  dht.begin();
  sdSPI.begin(SD_SCK, SD_MISO, SD_MOSI, SD_CS);
  if (!SD.begin(SD_CS, sdSPI, 1000000)) {
    Serial.println("Card Mount Failed");
    return;
  }
  // File file = SD.open("/test.txt", FILE_WRITE);
  // if (file) {
  //   file.println("ESP32-S3 SD Test");
  //   file.close();
  //   Serial.println("写入成功");
  // } else {
  //   Serial.println("打开文件失败");
  // }


  Wire.begin(OLED_SDA, OLED_SCL);

  // OLED地址：0x3C（最常见）
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED初始化失败");
    while (1);
  }
}

void loop() {
  // put your main code here, to run repeatedly:
  bool state = digitalRead(BUTTON_PIN);
  if(state1>=13) state1=0;
  if(state == HIGH && lastState == LOW) {
    delay(20);
    state1++;
  }
  lastState=state;
  // Serial.print("state1=");
  // Serial.print(state1);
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

  Serial.print("state2=");
  Serial.println(state2);

  bool stateN = digitalRead(button);
  if(stateN == HIGH && lastStateN == LOW) {
    delay(20);
    if(state2!=13)
    {
    digitalWrite(RELAY_PIN, HIGH);
    display.clearDisplay();  

    display.setTextSize(2);
    display.setTextColor(WHITE);
    display.setCursor(20,20);
    display.println("start");
    display.display();
    delay(8000);
    digitalWrite(RELAY_PIN, LOW);
    }

    float h = dht.readHumidity();      // 湿度
    float t = dht.readTemperature();   // 摄氏温度
    File file = SD.open("/data.csv", FILE_APPEND);
    file.print("Temp:");
    file.print(t);
    file.print("C,Humi:");
    file.print(h);
    file.println("%");
    file.println("num,mq-135,mq-136,mq-137,mq-2");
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

      switch(state2){ 
        case 1: 
          file.print("1");
          file.print(",");
          file.print(MQ_135);
          file.print(",");
          file.print(MQ_136);
          file.print(",");
          file.print(MQ_137);
          file.print(",");
          file.println(MQ_2);
        break;
        case 2:
          file.print("2");
          file.print(",");
          file.print(MQ_135);
          file.print(",");
          file.print(MQ_136);
          file.print(",");
          file.print(MQ_137);
          file.print(",");
          file.println(MQ_2);
        break;
        case 3:
          file.print("3");
          file.print(",");
          file.print(MQ_135);
          file.print(",");
          file.print(MQ_136);
          file.print(",");
          file.print(MQ_137);
          file.print(",");
          file.println(MQ_2);
        break;
        case 4:
          file.print("4");
          file.print(",");
          file.print(MQ_135);
          file.print(",");
          file.print(MQ_136);
          file.print(",");
          file.print(MQ_137);
          file.print(",");
          file.println(MQ_2);
        break;
        case 5:
          file.print("5");
          file.print(",");
          file.print(MQ_135);
          file.print(",");
          file.print(MQ_136);
          file.print(",");
          file.print(MQ_137);
          file.print(",");
          file.println(MQ_2);
        break;
        case 6:
          file.print("6");
          file.print(",");
          file.print(MQ_135);
          file.print(",");
          file.print(MQ_136);
          file.print(",");
          file.print(MQ_137);
          file.print(",");
          file.println(MQ_2);
        break;
        case 7:
          file.print("7");
          file.print(",");
          file.print(MQ_135);
          file.print(",");
          file.print(MQ_136);
          file.print(",");
          file.print(MQ_137);
          file.print(",");
          file.println(MQ_2);
        break;
        case 8:
          file.print("8");
          file.print(",");
          file.print(MQ_135);
          file.print(",");
          file.print(MQ_136);
          file.print(",");
          file.print(MQ_137);
          file.print(",");
          file.println(MQ_2);
        break;
        case 9:
          file.print("9");
          file.print(",");
          file.print(MQ_135);
          file.print(",");
          file.print(MQ_136);
          file.print(",");
          file.print(MQ_137);
          file.print(",");
          file.println(MQ_2);
        break;
        case 10:
          file.print("10");
          file.print(",");
          file.print(MQ_135);
          file.print(",");
          file.print(MQ_136);
          file.print(",");
          file.print(MQ_137);
          file.print(",");
          file.println(MQ_2);
        break;
        case 11:
          file.print("11");
          file.print(",");
          file.print(MQ_135);
          file.print(",");
          file.print(MQ_136);
          file.print(",");
          file.print(MQ_137);
          file.print(",");
          file.println(MQ_2);
        break;
        case 12:
          file.print("12");
          file.print(",");
          file.print(MQ_135);
          file.print(",");
          file.print(MQ_136);
          file.print(",");
          file.print(MQ_137);
          file.print(",");
          file.println(MQ_2);
        break;

      }
      delay(50);
      if(state2==13)break;
    }
    file.println();
    file.close();

    if(state2==13)
    {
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