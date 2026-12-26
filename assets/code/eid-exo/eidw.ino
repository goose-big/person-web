#include "WitIMU.h"
#include "dj.h"
#include "eid.h"

// ================= 全局对象实例化 =================
WitIMU imuSensor;
DJI_MotorSystem motorSystem; 
EidController eidAlgo;       

// 定义定时器指针
hw_timer_t *controlTimer = NULL;

// 用于标记是否需要执行算法（提高中断安全性）
volatile bool dataReady = false;

// ================= 1kHz 中断服务函数 =================
void IRAM_ATTR onControlTimer() {
    // 在中断里只做最简单的标记，或者读取最基础的寄存器
    // 避免在中断里做复杂的浮点运算，防止系统崩溃
    dataReady = true; 
}

void setup() {
    Serial.begin(115200);
    delay(2000); 
    Serial.println("Initializing Modular Tremor Suppression System (Core 3.0.7)...");

    // 1. 初始化硬件库
    imuSensor.begin();
    motorSystem.begin();

    // 2. 初始化算法库
    eidAlgo.init(0.001, 15.0, 0.8, 0.006, 1.2, 1000.0);

    // 3. 配置 1kHz 硬件定时器 (ESP32 Core 3.x 专用 API)
    
    // 设置频率为 1MHz (1us 计数一次)
    controlTimer = timerBegin(1000000); 
    
    if (controlTimer == NULL) {
        Serial.println("Failed to initialize timer!");
        while(1);
    }

    // 绑定中断回调函数
    timerAttachInterrupt(controlTimer, &onControlTimer);
    
    // 设置报警：1MHz 下计数 1000 次即为 1ms (1kHz)
    // 注意：在 Core 3.x 中，timerAlarm 通常会自动启动定时器
    timerAlarm(controlTimer, 1000, true, 0); 

    // 【关键修改】：删除或注释掉下面这行，因为 timerAlarm 已经启动了定时器
    // timerStart(controlTimer); 

    Serial.println("System Ready. 1kHz Control Loop Active.");
}

void loop() {
    // 1. 始终负责高频解析 IMU 串口数据
    imuSensor.update(); 

    // 2. 当定时器标记数据已准备好时，在主循环中执行控制算法
    if (dataReady) {
        dataReady = false; // 清除标记
        
        float angle = imuSensor.getAngle();
        float gyro = imuSensor.getGyro();
        
        // 调用 EID 算法库计算电流指令
        int16_t current_cmd = eidAlgo.calculate(angle, gyro);
        
        // 发送指令到电机
        motorSystem.setMotorCurrent(current_cmd);
    }
}