#include "eid.h"

EidController::EidController() {
    // 初始化状态变量
    gyro_prev = 0.0;
    accel_est = 0.0;
    bpf_x1 = 0; bpf_x2 = 0; bpf_y1 = 0; bpf_y2 = 0;
    lead_x1 = 0;
}

void EidController::init(float control_dt, float kp, float kd, float advance_time, float gain, float map_coeff) {
    dt = control_dt;
    Kp = kp;
    Kd = kd;
    T_advance = advance_time;
    eid_gain = gain;
    current_map = map_coeff;

    // 预设 6Hz 带通滤波器系数 (Fs=1000Hz)
    // 如果需要动态调整频率，可在此处添加计算逻辑
    bpf_b0 = 0.0058; bpf_b1 = 0.0; bpf_b2 = -0.0058;
    bpf_a1 = -1.911; bpf_a2 = 0.923;
}

int16_t EidController::calculate(float angle, float gyro) {
    // 1. 角加速度估计 (可选，用于更高级的观测器，此处保留接口)
    float accel_raw = (gyro - gyro_prev) / dt;
    accel_est = 0.2 * accel_raw + 0.8 * accel_est;
    gyro_prev = gyro;

    // 2. 基础 PD 控制
    float error = 0.0 - angle;
    float error_rate = 0.0 - gyro;
    float u_pd = Kp * error + Kd * error_rate;

    // 3. EID 等效扰动估计 (带通滤波)
    float bpf_in = error;
    float bpf_out = bpf_b0 * bpf_in + bpf_b1 * bpf_x1 + bpf_b2 * bpf_x2 
                  - bpf_a1 * bpf_y1 - bpf_a2 * bpf_y2;
    
    bpf_x2 = bpf_x1; bpf_x1 = bpf_in;
    bpf_y2 = bpf_y1; bpf_y1 = bpf_out;
    
    float disturb_est = bpf_out;

    // 4. 相位提前补偿 (泰勒一阶预测)
    float disturb_rate = (disturb_est - lead_x1) / dt;
    lead_x1 = disturb_est;
    float disturb_advanced = disturb_est + T_advance * disturb_rate;

    // 5. 总控制量
    float u_total = u_pd - eid_gain * disturb_advanced;

    // 6. 映射为电流
    return (int16_t)(u_total * current_map);
}