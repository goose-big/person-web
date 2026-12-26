#include "ESP32ADC1Voltage.h"

bool ESP32ADC1VoltageSampler::Begin(
    const uint8_t (&adc_pins)[ESP32ADC1_CHANNEL_COUNT],
    uint8_t sample_count)
{
    if (sample_count == 0)
        return false;

    for (uint8_t channel_index = 0; channel_index < ESP32ADC1_CHANNEL_COUNT; ++channel_index)
    {
        adc_pins_[channel_index] = adc_pins[channel_index];
        pinMode(adc_pins_[channel_index], INPUT);
        analogSetPinAttenuation(adc_pins_[channel_index], ADC_11db);
    }

    analogReadResolution(12);
    sample_count_ = sample_count;
    is_initialized_ = true;
    return SampleAll();
}

bool ESP32ADC1VoltageSampler::SampleAll()
{
    if (!is_initialized_)
        return false;

    for (uint8_t channel_index = 0; channel_index < ESP32ADC1_CHANNEL_COUNT; ++channel_index)
    {
        uint32_t raw_adc_sum = 0;
        uint32_t millivolt_sum = 0;

        for (uint8_t sample_index = 0; sample_index < sample_count_; ++sample_index)
        {
            raw_adc_sum += analogRead(adc_pins_[channel_index]);
            millivolt_sum += analogReadMilliVolts(adc_pins_[channel_index]);
        }

        ESP32ADC1VoltageData &data = channel_data_[channel_index];
        data.raw_adc = raw_adc_sum / sample_count_;
        data.adc_millivolts = millivolt_sum / sample_count_;
        data.voltage_V = ConvertVoltage(channel_index, data.adc_millivolts);
    }

    return true;
}

const ESP32ADC1VoltageData &ESP32ADC1VoltageSampler::GetChannelData(uint8_t channel_index) const
{
    static const ESP32ADC1VoltageData invalid_data{};

    if (channel_index >= ESP32ADC1_CHANNEL_COUNT)
        return invalid_data;

    return channel_data_[channel_index];
}

uint8_t ESP32ADC1VoltageSampler::GetChannelPin(uint8_t channel_index) const
{
    if (channel_index >= ESP32ADC1_CHANNEL_COUNT)
        return 0;

    return adc_pins_[channel_index];
}

void ESP32ADC1VoltageSampler::SetVoltageConverter(
    ESP32ADC1VoltageConverter converter,
    void *context)
{
    voltage_converter_ = converter;
    voltage_converter_context_ = context;
}

void ESP32ADC1VoltageSampler::ResetVoltageConverter()
{
    voltage_converter_ = nullptr;
    voltage_converter_context_ = nullptr;
}

float ESP32ADC1VoltageSampler::ConvertVoltage(
    uint8_t channel_index,
    uint16_t adc_millivolts) const
{
    if (voltage_converter_ != nullptr)
        return voltage_converter_(channel_index, adc_millivolts, voltage_converter_context_);

    return adc_millivolts / 1000.0f;
}
