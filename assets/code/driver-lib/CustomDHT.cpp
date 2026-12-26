#include "CustomDHT.h"

CustomDHT::CustomDHT(uint8_t pin) : dht(pin, DHT11) {
    s_first_read = true;
    s_smooth_temp = 0.0f;
    s_smooth_humi = 0.0f;
}

void CustomDHT::begin() {
    dht.begin();
}

void CustomDHT::read(float *temp, float *humi) {
    float raw_temp = dht.readTemperature();
    float raw_humi = dht.readHumidity();

    // 如果读取失败，直接返回 NaN，不更新滤波值
    if (isnan(raw_temp) || isnan(raw_humi)) {
        *temp = raw_temp;
        *humi = raw_humi;
        return;
    }

    // 软件滤波处理：内置在库函数中
    if (s_first_read) {
        s_smooth_temp = raw_temp;
        s_smooth_humi = raw_humi;
        s_first_read = false;
    } else {
        s_smooth_temp = s_smooth_temp * 0.8f + raw_temp * 0.2f;
        s_smooth_humi = s_smooth_humi * 0.8f + raw_humi * 0.2f;
    }
    
    *temp = s_smooth_temp;
    *humi = s_smooth_humi;
}
