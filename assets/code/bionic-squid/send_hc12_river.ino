#include <Arduino.h>
#define HC12_RX 17
#define HC12_TX 18

HardwareSerial HC12(1);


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
float latestSensorPh = 0.0f;
float latestSensorDo = 0.0f;
float latestSensorTemperature = 0.0f;
uint16_t latestSensorTdsPpm = 0;
bool latestSensorMicroplastic = false;
bool latestSensorTemperatureValid = false;
void printProtocolSensorData() {
  Serial.print("PH: ");
  Serial.println(latestSensorPh, 1);
  Serial.print("TDS: ");
  Serial.print(latestSensorTdsPpm);
  Serial.println(" ppm");
  Serial.print("溶解氧: ");
  Serial.print(latestSensorDo, 1);
  Serial.println(" mg/L");
  Serial.print("温度: ");
  Serial.print(latestSensorTemperature, 1);
  if (latestSensorTemperatureValid) {
    Serial.println(" ℃");
  } else {
    Serial.println(" ℃（TO异常，暂用25℃）");
  }
  Serial.print("微塑料: ");
  Serial.println(latestSensorMicroplastic ? "有微塑料" : "未触发");
}

uint8_t request[6]={0xD6};
uint32_t retryAt=0,lastGood=0,lastWarning=0;
int attempts=0;
String pending;
void command(String cmd){
  cmd.trim();cmd.toUpperCase();
  if(!cmd.length())return;
  int id=1,value=0;
  while(id<18 && cmd!=commands[id])id++;
  if(id==18){
    if(!cmd.startsWith("MSPD")||cmd.length()<5||cmd.length()>7){Serial.println("Invalid command");return;}
    for(int i=4;i<cmd.length();i++)if(!isDigit(cmd[i])){Serial.println("Invalid speed");return;}
    value=cmd.substring(4).toInt();
    if(value>255){Serial.println("Invalid speed");return;}
  }
  if(pending.length() && cmd!="STOP" && cmd!="MSTOP"){Serial.println("Busy, retry after ACK");return;}
  pending=cmd;
  request[1]++;request[2]=id;request[3]=value;request[4]=esp_random();
  request[5]=checksum(request,5);
  attempts=0;retryAt=millis();
  Serial.println("Send: "+cmd);
}
void setup(){
  Serial.begin(115200);
  HC12.begin(9600,SERIAL_8N1,HC12_RX,HC12_TX);
  request[1]=esp_random();
  Serial.println("HC-12 Sender Ready");
}
void loop(){
  static String line;
  static uint8_t p[8],seq;
  static bool seen=false;
  while(Serial.available()){
    char b=Serial.read();
    if(b=='\n'||b=='\r'){command(line);line="";}
    else if(line.length()<16)line+=b;
  }
  while(readPacket(p,0xB7,8)){
    if(p[1]==0xFE){
      if(pending.length()&&!memcmp(request+1,p+2,4)){
        Serial.println("ACK_"+pending);pending="";
      }
      continue;
    }
    if(seen&&seq==p[1]&&millis()-lastGood<5000)continue;
    seen=true;seq=p[1];lastGood=millis();
    if(!(p[5]&4)){Serial.println("传感器数据未准备好");continue;}
    latestSensorPh=p[2]/10.f;latestSensorDo=p[3]/10.f;
    latestSensorTemperature=p[4]/10.f;
    latestSensorMicroplastic=p[5]&1;latestSensorTemperatureValid=p[5]&2;
    latestSensorTdsPpm=((p[5]>>3)<<8)|p[6];
    printProtocolSensorData();
  }
  if(pending.length()&&(int32_t)(millis()-retryAt)>=0){
    if(attempts>=10){Serial.println("NO ACK: "+pending);pending="";}
    else{
      HC12.write(request,6);attempts++;
      retryAt=millis()+215+esp_random()%70;
    }
  }
  if(millis()-lastGood>5200&&millis()-lastWarning>5000){
    Serial.println("未收到有效传感器帧");lastWarning=millis();
  }
  delay(1);
}

