
#define ODOR_SENSOR_COUNT 4
#define ODOR_LABEL_COUNT 4


static const float SCALER_MEAN[ODOR_SENSOR_COUNT] = {
    1.181884095f, 1.237009785f, 1.154226237f, 1.187044187f
};

static const float SCALER_SCALE[ODOR_SENSOR_COUNT] = {
    0.7608637562f, 0.7417664422f, 0.7859401888f, 0.7207632953f
};

/* Each row corresponds to label_1 through label_4. */
static const float WEIGHTS[ODOR_LABEL_COUNT][ODOR_SENSOR_COUNT] = {
    {
        6.003629263f, -0.824689431f, -0.5442455765f, -0.4286479756f
    },
    {
        -0.6306511432f, 6.045675706f, -0.9094111312f, -0.4775723466f
    },
    {
        -0.4293081756f, -0.513391718f, 5.925257089f, -0.9276662698f
    },
    {
        -0.9520320469f, -0.5348873499f, -0.6256886866f, 6.200181378f
    }
};

static const float BIAS[ODOR_LABEL_COUNT] = {
    -2.027036483f, -2.245857933f, -2.182892057f, -2.54373676f
};

void odor_detect(
    const float input[ODOR_SENSOR_COUNT],
    int present[ODOR_LABEL_COUNT],
    float scores[ODOR_LABEL_COUNT]
) {
    float scaled[ODOR_SENSOR_COUNT];
    for (int sensor = 0; sensor < ODOR_SENSOR_COUNT; ++sensor) {
        scaled[sensor] = (input[sensor] - SCALER_MEAN[sensor]) / SCALER_SCALE[sensor];
    }
    for (int label = 0; label < ODOR_LABEL_COUNT; ++label) {
        float score = BIAS[label];
        for (int sensor = 0; sensor < ODOR_SENSOR_COUNT; ++sensor) {
            score += WEIGHTS[label][sensor] * scaled[sensor];
        }
        scores[label] = score;
        present[label] = score >= 0.0f ? 1 : 0;
    }
}




#include <Wire.h>
#include <Adafruit_GFX.h>
#include <Adafruit_SSD1306.h>
#include <DHT.h>
#include <SPI.h>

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




  Wire.begin(OLED_SDA, OLED_SCL);

  // OLED地址：0x3C（最常见）
  if (!display.begin(SSD1306_SWITCHCAPVCC, 0x3C)) {
    Serial.println("OLED初始化失败");
    while (1);
  }
  display.clearDisplay(); 
  display.display();
}


int present[ODOR_LABEL_COUNT];
float scores[ODOR_LABEL_COUNT];
void loop() {
  bool stateN = digitalRead(button);
  if(stateN == HIGH && lastStateN == LOW) {
    delay(20);
    digitalWrite(RELAY_PIN, HIGH);
    display.clearDisplay();  

    display.setTextSize(2);
    display.setTextColor(WHITE);
    display.setCursor(20,20);
    display.println("start");
    display.display();
    delay(8000);
    digitalWrite(RELAY_PIN, LOW);
    float h = dht.readHumidity();      // 湿度
    float t = dht.readTemperature();   // 摄氏温度

    float value1 = analogRead(MQ136_PIN1);
    float value2 = analogRead(MQ137_PIN1);
    float value3 = analogRead(MQ135_PIN1);
    float value4 = analogRead(MQ2_PIN1);

    float value5 = analogRead(MQ2_PIN2);
    float value6 = analogRead(MQ137_PIN2);
    float value7 = analogRead(MQ136_PIN2);
    float value8 = analogRead(MQ135_PIN2);

    float MQ_135 = (value3 + value8)/2;
    float MQ_136 = (value1 + value7)/2;
    float MQ_137 = (value2 + value6)/2;
    float MQ_2 = (value4 + value5)/2;
    float sensor_data[ODOR_SENSOR_COUNT] = {
      MQ_135,
      MQ_136,
      MQ_137,
      MQ_2
    };
    odor_detect(sensor_data,present,scores);

    display.clearDisplay();  

    display.setTextSize(1);
    display.setTextColor(WHITE);
    display.setCursor(0,0);
    display.print(present[0]);
    display.print("  ");
    display.println(scores[0]);

    display.setCursor(0,15);
    display.print(present[1]);
    display.print("  ");
    display.println(scores[1]);

    display.setCursor(0,30);
    display.print(present[2]);
    display.print("  ");
    display.println(scores[2]);

    display.setCursor(0,45);
    display.print(present[3]);
    display.print("  ");
    display.println(scores[3]);
    display.display();

  }
  lastStateN=stateN;
}