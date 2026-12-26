#include "freertos/FreeRTOS.h"
#include "freertos/task.h"

#include "JY61P_Sensor.h"

JY61PSensor *JY61PSensor::instance_ = nullptr;

bool JY61PSensor::begin(
    TwoWire &wire,
    int sda_pin,
    int scl_pin,
    uint32_t frequency_hz,
    uint8_t address)
{
    instance_ = this;
    wire_ = &wire;
    address_ = address;

    wire_->begin(sda_pin, scl_pin);
    wire_->setClock(frequency_hz);

    if (WitInit(WIT_PROTOCOL_I2C, address_) != WIT_HAL_OK)
        return false;
    if (WitI2cFuncRegister(i2cWrite, i2cRead) != WIT_HAL_OK)
        return false;
    if (WitRegisterCallBack(onRegisterUpdate) != WIT_HAL_OK)
        return false;
    if (WitDelayMsRegister(delayMs) != WIT_HAL_OK)
        return false;

    JY61PData data{};
    return read(data);
}

bool JY61PSensor::read(JY61PData &data)
{
    updated_blocks_ = 0;

    const int32_t acceleration_result = WitReadReg(AX, 6);
    const uint8_t required_blocks = 0x03;

    if (acceleration_result != WIT_HAL_OK)
        return false;
    if (WitReadReg(Roll, 3) != WIT_HAL_OK)
        return false;
    if ((updated_blocks_ & required_blocks) != required_blocks)
        return false;

    for (int i = 0; i < 3; ++i)
    {
        data.acceleration_g[i] = sReg[AX + i] / 32768.0f * 16.0f;
        data.angular_velocity_dps[i] = sReg[GX + i] / 32768.0f * 2000.0f;
        data.angle_deg[i] = sReg[Roll + i] / 32768.0f * 180.0f;
    }

    return true;
}

int32_t JY61PSensor::i2cRead(
    uint8_t device,
    uint8_t reg,
    uint8_t *data,
    uint32_t length)
{
    if (instance_ == nullptr || instance_->wire_ == nullptr)
        return 0;

    const uint8_t wire_address = device >> 1;
    instance_->wire_->beginTransmission(wire_address);
    instance_->wire_->write(reg);

    if (instance_->wire_->endTransmission(false) != 0)
        return 0;

    const int received = instance_->wire_->requestFrom(
        static_cast<int>(wire_address),
        static_cast<int>(length));
    if (received != static_cast<int>(length))
        return 0;

    for (uint32_t i = 0; i < length; ++i)
    {
        if (!instance_->wire_->available())
            return 0;
        data[i] = instance_->wire_->read();
    }

    return 1;
}

int32_t JY61PSensor::i2cWrite(
    uint8_t device,
    uint8_t reg,
    uint8_t *data,
    uint32_t length)
{
    if (instance_ == nullptr || instance_->wire_ == nullptr)
        return 0;

    const uint8_t wire_address = device >> 1;
    instance_->wire_->beginTransmission(wire_address);
    instance_->wire_->write(reg);
    instance_->wire_->write(data, length);

    return instance_->wire_->endTransmission() == 0 ? 1 : 0;
}

void JY61PSensor::delayMs(uint16_t milliseconds)
{
    vTaskDelay(pdMS_TO_TICKS(milliseconds));
}

void JY61PSensor::onRegisterUpdate(uint32_t reg, uint32_t reg_count)
{
    if (instance_ == nullptr)
        return;

    for (uint32_t i = 0; i < reg_count; ++i)
    {
        if (reg == AX)
            instance_->updated_blocks_ |= 0x01;
        else if (reg == Roll)
            instance_->updated_blocks_ |= 0x02;
        ++reg;
    }
}
