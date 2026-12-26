#include "dj.h" // 必须包含头文件

// 构造函数的实现
DJI_MotorSystem::DJI_MotorSystem() {
    // 初始化列表或空实现
}

// 成员函数实现，必须加上 DJI_MotorSystem:: 前缀
void DJI_MotorSystem::begin() {
    twai_general_config_t g_config = TWAI_GENERAL_CONFIG_DEFAULT(CAN_TX_PIN, CAN_RX_PIN, TWAI_MODE_NORMAL);
    twai_timing_config_t t_config = TWAI_TIMING_CONFIG_1MBITS();
    twai_filter_config_t f_config = TWAI_FILTER_CONFIG_ACCEPT_ALL();
    
    if (twai_driver_install(&g_config, &t_config, &f_config) == ESP_OK) {
        twai_start();
    }
}

void DJI_MotorSystem::setMotorCurrent(int16_t current) {
    if (current > MAX_CURRENT) current = MAX_CURRENT;
    if (current < -MAX_CURRENT) current = -MAX_CURRENT;

    twai_message_t tx_msg;
    tx_msg.identifier = MOTOR_CMD_ID;
    tx_msg.extd = 0;
    tx_msg.data_length_code = 8;
    
    tx_msg.data[0] = (current >> 8) & 0xFF;
    tx_msg.data[1] = current & 0xFF;
    for (int i = 2; i < 8; i++) tx_msg.data[i] = 0;

    twai_transmit(&tx_msg, 0); 
}