#include "ble_hid.h"
#include "esp_hid_gap.h"
#include "esp_hidd.h"
#include "esp_log.h"
#include "esp_bt.h"
#include "esp_gap_ble_api.h"
#include "esp_gatts_api.h"
#include "esp_gatt_defs.h"
#include "esp_bt_main.h"
#include "esp_hidd_gatts.h"
#include "nvs_flash.h"
#include "nvs.h"
#include <string.h>

static const char *TAG = "BLE_HID";

#define REPORT_ID_KEYBOARD 1
#define REPORT_ID_MOUSE    2

// 键盘 + 鼠标 的复合 HID 描述符
static const uint8_t desc_hid_report[] = {
    // Keyboard
    0x05, 0x01,        // Usage Page (Generic Desktop Ctrls)
    0x09, 0x06,        // Usage (Keyboard)
    0xA1, 0x01,        // Collection (Application)
    0x85, REPORT_ID_KEYBOARD, //   Report ID (1)
    0x05, 0x07,        //   Usage Page (Kbrd/Keypad)
    0x19, 0xE0,        //   Usage Minimum (0xE0 - Left Control)
    0x29, 0xE7,        //   Usage Maximum (0xE7 - Right GUI)
    0x15, 0x00,        //   Logical Minimum (0)
    0x25, 0x01,        //   Logical Maximum (1)
    0x75, 0x01,        //   Report Size (1)
    0x95, 0x08,        //   Report Count (8)
    0x81, 0x02,        //   Input (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0x95, 0x01,        //   Report Count (1)
    0x75, 0x08,        //   Report Size (8)
    0x81, 0x01,        //   Input (Const,Array,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0x05, 0x08,        //   Usage Page (LEDs)
    0x19, 0x01,        //   Usage Minimum (Num Lock)
    0x29, 0x05,        //   Usage Maximum (Kana)
    0x95, 0x05,        //   Report Count (5)
    0x75, 0x01,        //   Report Size (1)
    0x91, 0x02,        //   Output (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position,Non-volatile)
    0x95, 0x01,        //   Report Count (1)
    0x75, 0x03,        //   Report Size (3)
    0x91, 0x01,        //   Output (Const,Array,Abs,No Wrap,Linear,Preferred State,No Null Position,Non-volatile)
    0x95, 0x06,        //   Report Count (6)
    0x75, 0x08,        //   Report Size (8)
    0x15, 0x00,        //   Logical Minimum (0)
    0x25, 0x65,        //   Logical Maximum (101)
    0x05, 0x07,        //   Usage Page (Kbrd/Keypad)
    0x19, 0x00,        //   Usage Minimum (0x00)
    0x29, 0x65,        //   Usage Maximum (0x65)
    0x81, 0x00,        //   Input (Data,Array,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0xC0,              // End Collection

    // Mouse
    0x05, 0x01,        // Usage Page (Generic Desktop Ctrls)
    0x09, 0x02,        // Usage (Mouse)
    0xA1, 0x01,        // Collection (Application)
    0x85, REPORT_ID_MOUSE,    //   Report ID (2)
    0x09, 0x01,        //   Usage (Pointer)
    0xA1, 0x00,        //   Collection (Physical)
    0x05, 0x09,        //     Usage Page (Button)
    0x19, 0x01,        //     Usage Minimum (1)
    0x29, 0x05,        //     Usage Maximum (5)
    0x15, 0x00,        //     Logical Minimum (0)
    0x25, 0x01,        //     Logical Maximum (1)
    0x95, 0x05,        //     Report Count (5)
    0x75, 0x01,        //     Report Size (1)
    0x81, 0x02,        //     Input (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0x95, 0x01,        //     Report Count (1)
    0x75, 0x03,        //     Report Size (3)
    0x81, 0x01,        //     Input (Const,Array,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0x05, 0x01,        //     Usage Page (Generic Desktop Ctrls)
    0x09, 0x30,        //     Usage (X)
    0x09, 0x31,        //     Usage (Y)
    0x09, 0x38,        //     Usage (Wheel)
    0x15, 0x81,        //     Logical Minimum (-127)
    0x25, 0x7F,        //     Logical Maximum (127)
    0x75, 0x08,        //     Report Size (8)
    0x95, 0x03,        //     Report Count (3)
    0x81, 0x06,        //     Input (Data,Var,Rel,No Wrap,Linear,Preferred State,No Null Position)
    0xC0,              //   End Collection
    0xC0               // End Collection
};

static esp_hid_raw_report_map_t ble_report_maps[] = {
    {
        .data = (uint8_t *)desc_hid_report,
        .len = sizeof(desc_hid_report),
    }
};

static esp_hid_device_config_t ble_hid_config = {
    .vendor_id          = 0xe502,
    .product_id         = 0xbbab,
    .version            = 0x0100,
    .device_name        = "ESP-KEYBOARD",
    .manufacturer_name  = "Espressif",
    .serial_number      = "1234567890",
    .report_maps        = ble_report_maps,
    .report_maps_len    = 1
};

static esp_hidd_dev_t *s_hid_dev = NULL;
static bool s_is_connected = false;
static uint16_t s_conn_id = 0;

static void ble_hidd_event_callback(void *handler_args, esp_event_base_t base, int32_t id, void *event_data)
{
    esp_hidd_event_t event = (esp_hidd_event_t)id;
    esp_hidd_event_data_t *param = (esp_hidd_event_data_t *)event_data;

    switch (event) {
    case ESP_HIDD_START_EVENT:
        ESP_LOGI(TAG, "START");
        break;
    case ESP_HIDD_CONNECT_EVENT:
        s_is_connected = true;
        ESP_LOGI(TAG, "CONNECT");
        break;
    case ESP_HIDD_PROTOCOL_MODE_EVENT:
    case ESP_HIDD_CONTROL_EVENT:
    case ESP_HIDD_OUTPUT_EVENT:
        // Ignore these events for now, or implement them based on your needs
        break;
    case ESP_HIDD_DISCONNECT_EVENT:
        s_is_connected = false;
        ESP_LOGI(TAG, "DISCONNECT");
        // 延迟一段时间后重启广播，防止频繁断连导致死锁
        vTaskDelay(pdMS_TO_TICKS(100));
        esp_hid_ble_gap_adv_start();
        break;
    default:
        break;
    }
}

void ble_hid_init(void)
{
    esp_err_t ret;
    
    // 初始化非易失性存储 (NVS)，蓝牙配对信息需要
    ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ret = nvs_flash_init();
    }
    ESP_ERROR_CHECK(ret);
    
    // 强制清除之前的绑定信息 (部分旧版本 ESP-IDF 可能不支持此 API 或在特定状态下调用会导致崩溃)
    // esp_ble_gatts_show_local_database();
    
    ret = esp_hid_gap_init(ESP_BT_MODE_BLE);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "esp_hid_gap_init failed");
        return;
    }

    ret = esp_hid_ble_gap_adv_init(ESP_HID_APPEARANCE_KEYBOARD, ble_hid_config.device_name);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "esp_hid_ble_gap_adv_init failed");
        return;
    }

    ret = esp_ble_gatts_register_callback(esp_hidd_gatts_event_handler);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "GATTS register callback failed");
        return;
    }

    ret = esp_hidd_dev_init(&ble_hid_config, ESP_HID_TRANSPORT_BLE, ble_hidd_event_callback, &s_hid_dev);
    if (ret != ESP_OK) {
        ESP_LOGE(TAG, "esp_hidd_dev_init failed");
        return;
    }

    // 主动启动蓝牙广播，确保设备能够被发现
    esp_hid_ble_gap_adv_start();
    
    ESP_LOGI(TAG, "BLE HID Initialized and Advertising Started");
}

void ble_hid_deinit(void)
{
    if (s_hid_dev) {
        esp_hidd_dev_deinit(s_hid_dev);
        s_hid_dev = NULL;
    }
    esp_hid_gap_deinit();
}

bool ble_hid_is_connected(void)
{
    return s_is_connected;
}

void ble_hid_keyboard_report(uint8_t modifier, const uint8_t keycode[6])
{
    if (!s_is_connected || !s_hid_dev) return;
    
    uint8_t report_data[8] = {0};
    report_data[0] = modifier;
    report_data[1] = 0; // reserved
    if (keycode != NULL) {
        for (int i = 0; i < 6; i++) {
            report_data[2 + i] = keycode[i];
        }
    }
    
    esp_hidd_dev_input_set(s_hid_dev, 0, REPORT_ID_KEYBOARD, report_data, 8);
}

void ble_hid_mouse_report(uint8_t buttons, int8_t x, int8_t y, int8_t wheel)
{
    if (!s_is_connected || !s_hid_dev) return;
    
    uint8_t report_data[4] = {0};
    report_data[0] = buttons;
    report_data[1] = x;
    report_data[2] = y;
    report_data[3] = wheel;
    
    esp_hidd_dev_input_set(s_hid_dev, 0, REPORT_ID_MOUSE, report_data, 4);
}