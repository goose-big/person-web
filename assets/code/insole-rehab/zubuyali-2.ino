#include <WiFi.h>
#include <WiFiUdp.h>

// =====================================================================
// zubuyali-2.ino  状态回传版固件（分级震动 v2 - 精简异常版）
// UDP 包结构 (35 字节, 小端):
//   AA BB | 6×float 电压 | float v2占比(%) | int8 状态 | uint8 事件标志 | uint16 帧序号 | uint8 震动级别
// 状态: -1 挂起/过渡, 0 正常, 2 塌陷/支撑不足
// 事件标志: bit1=塌陷告警(并触发分级震动), 其余位保留
// 分级震动(仅塌陷类): 1级=1脉冲, 2级=2脉冲, 3级=3脉冲 (每脉冲300ms, 间隔150ms, 非阻塞)
//   塌陷(按v2深度): >=20=L1, 10-20=L2, <10=L3, 5s 冷却
// PC 端配套程序: status_monitor.py (异常体系: 塌陷 + 单点受力; 单点受力无专属震动)
// =====================================================================

// ================= 配置区域 =================
// 【热点模式】单片机自己发出 WiFi 热点，电脑连接这个热点后接收数据。
// 热点名称/密码（密码至少 8 位；留空字符串 "" 则为开放热点）
const char* ap_ssid     = "zubuyali-2";   // 单片机热点名称，电脑连接它
const char* ap_password = "12345678";     // 热点密码

// 热点模式下单片机固定 IP 为 192.168.4.1，电脑连上热点后会自动获得 192.168.4.x 地址。
// 这里发往热点网段的广播地址，电脑无需关心自己拿到的是 192.168.4.2 还是别的地址。
const char* udp_server_ip = "192.168.4.255";  // 热点网段广播地址（电脑端监听 0.0.0.0 即可收到）
const uint16_t udp_port   = 12345;            // 对应Python端监听的端口

// 严格分配 6 路压力传感器引脚
const int pressurePins[6] = {
  4,  // 通道 0: 第一跖骨头 (M1) -> IO4
  5,  // 通道 1: 第五跖骨基底 (M5) -> IO5
  6,  // 通道 2: 第二/三跖骨头 (M2/3) -> IO6  【核心判定点】
  7,  // 通道 3: 足弓/舟骨区 -> IO7
  8,  // 通道 4: 足跟内侧 -> IO8
  2   // 通道 5: 足跟外侧 -> IO2
};

const int motorPin = 13;             // 马达控制引脚 IO13
const int adcResolution = 12;
const float referenceVoltage = 3.3;
// ===========================================

WiFiUDP udp;

// 扩展数据包: 2+24+4+1+1+2+1 = 35 字节
struct __attribute__((packed)) DataPacket {
    uint8_t  header1;      // 0xAA
    uint8_t  header2;      // 0xBB
    float    channels[6];  // 6通道电压
    float    ratio_v2;     // 全触地稳态时的 v2 占比(%), 非稳态为 0
    int8_t   state;        // -1 挂起, 0 正常, 2 塌陷/支撑不足
    uint8_t  flags;        // bit0 姿势震动, bit1 塌陷告警, bit2 压力超程告警
    uint16_t seq;          // 帧序号(低16位, 供PC端检丢包)
    uint8_t  vib_sev;      // 本帧触发的分级震动级别 (0=无, 1-3)
};

// --- 非阻塞逻辑控制变量 ---
unsigned long lastSendTime = 0;

// --- 分级震动序列器（级别=脉冲数: L1=1脉冲, L2=2脉冲, L3=3脉冲）---
bool   vibBusy = false;        // 序列进行中
int    vibLevel = 0;           // 当前序列级别
int    vibStep = 0;           // 已完成脉冲数
bool   vibMotorOn = false;
unsigned long vibPulseStart = 0;
unsigned long vibGapUntil = 0;

void vibPulseOn()  { digitalWrite(motorPin, HIGH); vibMotorOn = true; vibPulseStart = millis(); }
void vibPulseOff() { digitalWrite(motorPin, LOW);  vibMotorOn = false; }

// 启动一次分级震动（序列进行中则忽略）
void startVibration(int level, const char* msg) {
    if (vibBusy || level < 1 || level > 3) return;
    vibLevel = level;
    vibStep = 0;
    vibBusy = true;
    vibPulseOn();
    Serial.print(" [ALERT L");
    Serial.print(level);
    Serial.print("] ");
    Serial.print(msg);
    Serial.print(" -> ");
    Serial.print(level);
    Serial.println(" 次脉冲震动.");
}

// 每圈 loop() 调用: 推进脉冲序列（300ms 开 / 150ms 间隔）
void vibUpdate() {
    if (!vibBusy) return;
    unsigned long now = millis();
    if (vibMotorOn) {
        if (now - vibPulseStart >= 300) {
            vibPulseOff();
            vibStep++;
            if (vibStep < vibLevel) vibGapUntil = now + 150;
            else vibBusy = false;
        }
    } else if (vibStep < vibLevel && now >= vibGapUntil) {
        vibPulseOn();
    }
}

// --- 塌陷分级震动参数（12-05 数据标定）---
unsigned long lastCollapseVib = 0;
const unsigned long COLLAPSE_COOL = 5000; // 塌陷震动 5s 冷却

// --- 判定阈值（12-05 新数据标定: 塌陷信号在低侧）---
// 稳态判定(12-05 修订): v0/v3/v5 三点全 >0.5V 且总电压 >1.0V
// 严格稳态下: 正常 v2≈35.0%(P5=30.4)  塌陷 v2≈12.9%(P95=27.0) -> 分界取 29%
const float TH_LOW = 29.0;         // 稳态 v2 < 29% -> 塌陷/支撑不足
const float TH_HIGH = 99.0;        // 高侧判定关闭（数据不支持"v2偏高=塌陷"）

uint16_t seqNo = 0;

void setup() {
    Serial.begin(115200);
    delay(1000);

    pinMode(motorPin, OUTPUT);
    digitalWrite(motorPin, LOW);

    analogReadResolution(adcResolution);
    analogSetAttenuation(ADC_11db);

    // ================= 热点模式：单片机自己发出 WiFi 热点 =================
    Serial.println("启动 WiFi 热点 (AP 模式)...");
    WiFi.mode(WIFI_AP);
    bool apOk = WiFi.softAP(ap_ssid, ap_password);
    if (apOk) {
        Serial.print("热点已启动! SSID: ");
        Serial.println(ap_ssid);
        Serial.print("热点 IP (网关): ");
        Serial.println(WiFi.softAPIP());   // 固定 192.168.4.1
        Serial.println("请让电脑连接该热点后运行 status_monitor.py");
    } else {
        Serial.println("【热点启动失败】请检查热点名称/密码(密码至少8位)");
    }

    lastSendTime = millis();
}

void loop() {
    unsigned long currentTime = millis();

    // ================= 0. 热点模式无需重连，热点由单片机自身持续提供 =================

    // ================= 1. 分级震动序列推进（非阻塞） =================
    vibUpdate();

    // ================= 2. 采集与判定 (每 50ms) =================
    if (currentTime - lastSendTime >= 50) {
        lastSendTime = currentTime;

        float voltages[6] = {0};
        float V_sum = 0.0;

        // --- 2.1 多通道平滑采样 ---
        for (int ch = 0; ch < 6; ch++) {
            long rawSum = 0;
            for (int i = 0; i < 10; i++) {
                rawSum += analogRead(pressurePins[ch]);
                delayMicroseconds(100);
            }
            float avgRaw = (float)rawSum / 10.0;
            voltages[ch] = (avgRaw / 4095.0) * referenceVoltage;
            V_sum += voltages[ch];
        }

        // --- 2.2 全触地稳态判定（v0/v3/v5 三点全 >0.5V 且总电压 >1.0V）---
        bool steady = (voltages[0] > 0.5) &&
                      (voltages[3] > 0.5) &&
                      (voltages[5] > 0.5) &&
                      (V_sum > 1.0);

        int gaitState = -1;
        float ratio_v2 = 0.0;
        uint8_t flags = 0;

        if (steady) {
            // --- 2.3 v2 占比判定（塌陷信号在低侧）---
            ratio_v2 = (voltages[2] / V_sum) * 100.0;

            if (ratio_v2 < TH_LOW) {
                gaitState = 2; // 塌陷/支撑不足
                flags |= 0x02; // 塌陷告警事件（每 50ms 帧都置位，PC端按事件去重）
            } else {
                gaitState = 0; // 正常
            }
        }

        // --- 2.4 塌陷分级震动（稳态 v2 < TH_LOW, 按 v2 深度分级: >=20 L1 / 10-20 L2 / <10 L3, 5s 冷却）---
        uint8_t vib_sev = 0;
        if (steady && (ratio_v2 > 0.0) && (ratio_v2 < TH_LOW)) {
            if (currentTime - lastCollapseVib >= COLLAPSE_COOL) {
                int lvl = (ratio_v2 >= 20.0) ? 1 : ((ratio_v2 >= 10.0) ? 2 : 3);
                lastCollapseVib = currentTime;
                startVibration(lvl, "塌陷/支撑不足(v2过低, 需更换强支撑)");
                vib_sev = lvl;
                gaitState = 2;
                flags |= 0x02;
            }
        }

        // --- 2.6 装填 35 字节扩展包并发送 ---
        DataPacket packet;
        packet.header1 = 0xAA;
        packet.header2 = 0xBB;
        for (int i = 0; i < 6; i++) packet.channels[i] = voltages[i];
        packet.ratio_v2 = ratio_v2;
        packet.state    = (int8_t)gaitState;
        packet.flags    = flags;
        packet.seq      = seqNo++;
        packet.vib_sev  = vib_sev;
        udp.beginPacket(udp_server_ip, udp_port);
        udp.write((uint8_t*)&packet, sizeof(packet));
        udp.endPacket();

        // --- 2.7 串口诊断输出 ---
        Serial.print("M1:"); Serial.print(voltages[0], 2);
        Serial.print(" M5:"); Serial.print(voltages[1], 2);
        Serial.print(" M2/3(v2):"); Serial.print(voltages[2], 2);
        Serial.print(" Arch:"); Serial.print(voltages[3], 2);
        Serial.print(" H_In:"); Serial.print(voltages[4], 2);
        Serial.print(" H_Out:"); Serial.print(voltages[5], 2);
        Serial.print(" || ");
        if (gaitState == 2) {
            Serial.print("[沾地稳态] v2占比: "); Serial.print(ratio_v2, 1);
            Serial.print("% -> 【状态2:塌陷/支撑不足(v2过低)】");
        } else if (gaitState == 0) {
            Serial.print("[沾地稳态] v2占比: "); Serial.print(ratio_v2, 1);
            Serial.print("% -> 【状态0:正常】");
        } else {
            Serial.print("[挂起] 未全触地");
        }
        if (vib_sev) {
            Serial.print(" [震动");
            Serial.print(vib_sev);
            Serial.print("级]");
        }
        Serial.println();
    }
}
