#include "WitIMU.h"

WitIMU::WitIMU() {}

void WitIMU::begin() {
    Serial2.begin(BAUD_RATE, SERIAL_8N1, RX_PIN, TX_PIN);
}

void WitIMU::update() {
    while (Serial2.available()) {
        uint8_t byte = Serial2.read();
        if (rx_idx == 0 && byte != 0x55) continue;
        
        rx_buf[rx_idx++] = byte;
        if (rx_idx >= 11) {
            uint8_t checksum = 0;
            for (int i = 0; i < 10; i++) checksum += rx_buf[i];
            
            if (checksum == rx_buf[10]) {
                uint8_t data_type = rx_buf[1];
                if (data_type == 0x53) { 
                    int16_t raw = (rx_buf[2 + TREMOR_AXIS * 2] << 8) | rx_buf[3 + TREMOR_AXIS * 2];
                    float val = raw / 32768.0 * M_PI;
                    portENTER_CRITICAL(&_mux);
                    _angle = val;
                    portEXIT_CRITICAL(&_mux);
                } 
                else if (data_type == 0x52) { 
                    int16_t raw = (rx_buf[2 + TREMOR_AXIS * 2] << 8) | rx_buf[3 + TREMOR_AXIS * 2];
                    float val = raw / 32768.0 * 2000.0 / 180.0 * M_PI;
                    portENTER_CRITICAL(&_mux);
                    _gyro = val;
                    portEXIT_CRITICAL(&_mux);
                }
            }
            rx_idx = 0;
        }
    }
}

float WitIMU::getAngle() {
    portENTER_CRITICAL(&_mux);
    float val = _angle;
    portEXIT_CRITICAL(&_mux);
    return val;
}

float WitIMU::getGyro() {
    portENTER_CRITICAL(&_mux);
    float val = _gyro;
    portEXIT_CRITICAL(&_mux);
    return val;
}