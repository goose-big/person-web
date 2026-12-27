#include "ble_keyboard.h"
#include "keyboard_config.h"
#include "persistent_storage.h"
#include <BLEDevice.h>
#include <BLEUtils.h>
#include <BLEServer.h>
#include <BLE2902.h>
#include <BLEHIDDevice.h>
#include <HIDTypes.h>

// 自定义蓝牙服务的UUID，用于网页配置
#define SERVICE_UUID           "12345678-1234-5678-1234-56789abcdef0"
// 自定义特征的UUID，用于读写键位表
#define KEYMAP_CHAR_UUID       "12345678-1234-5678-1234-56789abcdef1"
// 自定义特征的UUID，用于读写设备信息（蓝牙名称/密码）
#define SETTINGS_CHAR_UUID     "12345678-1234-5678-1234-56789abcdef2"

// 蓝牙 HID 相关对象
static BLEHIDDevice* hid = NULL;
static BLECharacteristic* inputKeyboard = NULL;
static BLECharacteristic* keymapChar = NULL;
static BLECharacteristic* settingsChar = NULL;

// 广播对象：连接之后仍然继续广播，网页才能在上面发现设备
static BLEAdvertising* g_advertising = NULL;

// 当前活动的连接ID列表，用来实现"新连接踢旧连接"
#define MAX_CONN 4
static uint16_t g_connIds[MAX_CONN];
static volatile int g_connCount = 0;

// 把连接加入列表
static void conn_add(uint16_t id) {
    if (g_connCount < MAX_CONN) g_connIds[g_connCount++] = id;
}
// 把连接移出列表
static void conn_remove(uint16_t id) {
    for (int i = 0; i < g_connCount; i++) {
        if (g_connIds[i] == id) {
            for (int j = i; j < g_connCount - 1; j++) g_connIds[j] = g_connIds[j + 1];
            g_connCount--;
            return;
        }
    }
}

// 内存中的设备信息（蓝牙名称/密码），启动时从EEPROM加载
static DeviceSettings g_settings;

/**
 * @brief 加载设备信息，首次上电或数据无效时使用默认值
 */
static void load_settings() {
    memset(&g_settings, 0, sizeof(g_settings));
    strncpy(g_settings.name, DEFAULT_BLE_NAME, BLE_NAME_MAX_LEN - 1);
    // 若EEPROM里有保存过的数据，会被覆盖；否则保留上面的默认值
    storage_load_settings(&g_settings, sizeof(g_settings));
    // 兜底：名称必须至少有一个字符，并保证字符串以 '\0' 结尾
    if (g_settings.name[0] == 0) {
        strncpy(g_settings.name, DEFAULT_BLE_NAME, BLE_NAME_MAX_LEN - 1);
    }
    g_settings.name[BLE_NAME_MAX_LEN - 1] = 0;
    g_settings.password[BLE_PASSWORD_MAX_LEN - 1] = 0;
}

// 标准 HID 键盘的 Report Map 描述符
static const uint8_t hidReportMap[] = {
    0x05, 0x01,  // Usage Page (Generic Desktop Ctrls)
    0x09, 0x06,  // Usage (Keyboard)
    0xA1, 0x01,  // Collection (Application)
    0x85, 0x01,  //   Report ID (1)
    0x05, 0x07,  //   Usage Page (Kbrd/Keypad)
    0x19, 0xE0,  //   Usage Minimum (0xE0 - Left Control)
    0x29, 0xE7,  //   Usage Maximum (0xE7 - Right GUI)
    0x15, 0x00,  //   Logical Minimum (0)
    0x25, 0x01,  //   Logical Maximum (1)
    0x75, 0x01,  //   Report Size (1)
    0x95, 0x08,  //   Report Count (8)
    0x81, 0x02,  //   Input (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0x95, 0x01,  //   Report Count (1)
    0x75, 0x08,  //   Report Size (8)
    0x81, 0x01,  //   Input (Const,Array,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0x95, 0x05,  //   Report Count (5)
    0x75, 0x01,  //   Report Size (1)
    0x05, 0x08,  //   Usage Page (LEDs)
    0x19, 0x01,  //   Usage Minimum (Num Lock)
    0x29, 0x05,  //   Usage Maximum (Kana)
    0x91, 0x02,  //   Output (Data,Var,Abs,No Wrap,Linear,Preferred State,No Null Position,Non-volatile)
    0x95, 0x01,  //   Report Count (1)
    0x75, 0x03,  //   Report Size (3)
    0x91, 0x01,  //   Output (Const,Array,Abs,No Wrap,Linear,Preferred State,No Null Position,Non-volatile)
    0x95, 0x06,  //   Report Count (6)
    0x75, 0x08,  //   Report Size (8)
    0x15, 0x00,  //   Logical Minimum (0)
    0x25, 0x65,  //   Logical Maximum (101)
    0x05, 0x07,  //   Usage Page (Kbrd/Keypad)
    0x19, 0x00,  //   Usage Minimum (0x00)
    0x29, 0x65,  //   Usage Maximum (0x65)
    0x81, 0x00,  //   Input (Data,Array,Abs,No Wrap,Linear,Preferred State,No Null Position)
    0xC0         // End Collection
};

/**
 * @brief 蓝牙服务器连接状态回调
 */
class ServerCallbacks: public BLEServerCallbacks {
    void onConnect(BLEServer* pServer, esp_ble_gatts_cb_param_t* param) {
        uint16_t id = param->connect.conn_id;
        conn_add(id);

        // "新连接踢旧连接"：断开除最新这条以外的所有旧连接。
        // 效果：电脑先连着时，网页一连上就会把电脑那条挤掉，网页即可正常读写。
        uint16_t oldIds[MAX_CONN];
        int oldN = 0;
        for (int i = 0; i < g_connCount - 1 && oldN < MAX_CONN; i++) {
            oldIds[oldN++] = g_connIds[i];
        }
        if (oldN > 0) {
            // 被挤掉的连接可能还按着键，先发一个空报告清掉
            ble_release_keys();
            for (int i = 0; i < oldN; i++) {
                pServer->disconnect(oldIds[i]);
            }
        }

        // 继续广播，网页随时能发现设备
        if (g_advertising) g_advertising->start();
    }
    void onDisconnect(BLEServer* pServer, esp_ble_gatts_cb_param_t* param) {
        conn_remove(param->disconnect.conn_id);
        // 保持广播，方便电脑/网页再次连接
        if (g_advertising) g_advertising->start();
    }
};

/**
 * @brief 蓝牙特征回调类
 * 
 * 当网页通过蓝牙写入新数据时，这里的函数会被自动调用。
 */
class KeymapCallbacks: public BLECharacteristicCallbacks {
    // 当接收到写入请求时被调用
    void onWrite(BLECharacteristic *pCharacteristic) {
        String value = pCharacteristic->getValue();
        if (value.length() > 0) {
            // 调用函数，用接收到的新数据更新键位表
            ble_set_keymap((uint8_t*)value.c_str(), value.length());
        }
    }
};

/**
 * @brief 设备信息特征的写入回调
 * 
 * 当网页写入蓝牙名称/密码时，这里的函数会被自动调用。
 */
class SettingsCallbacks: public BLECharacteristicCallbacks {
    void onWrite(BLECharacteristic *pCharacteristic) {
        String value = pCharacteristic->getValue();
        if (value.length() > 0) {
            // 调用函数，用接收到的新数据更新设备信息
            ble_set_settings((uint8_t*)value.c_str(), value.length());
        }
    }
};

void ble_keyboard_init() {
    // 先加载设备信息，用保存的（或默认的）中文名称来初始化蓝牙
    load_settings();
    BLEDevice::init(g_settings.name);
    
    // 创建一个蓝牙服务器
    BLEServer *pServer = BLEDevice::createServer();
    pServer->setCallbacks(new ServerCallbacks());

    // ==========================================
    // 1. 初始化并启动标准的 HID 键盘服务
    // ==========================================
    hid = new BLEHIDDevice(pServer);
    inputKeyboard = hid->inputReport(1); // 报告ID为1
    hid->outputReport(1);                // 用于接收LED状态
    
    hid->manufacturer()->setValue("Espressif");
    hid->pnp(0x02, 0xe502, 0xa111, 0x0210);
    hid->hidInfo(0x00, 0x01);
    
    // 设置键鼠复合或单键盘描述符
    hid->reportMap((uint8_t*)hidReportMap, sizeof(hidReportMap));
    hid->startServices();

    // ==========================================
    // 2. 创建我们的自定义配置服务
    // ==========================================
    BLEService *pService = pServer->createService(SERVICE_UUID);
    // 在服务中创建一个特征，用于读写键位表
    keymapChar = pService->createCharacteristic(
                                         KEYMAP_CHAR_UUID,
                                         BLECharacteristic::PROPERTY_READ |
                                         BLECharacteristic::PROPERTY_WRITE
                                       );
    // 为特征设置回调，以便在网页写入时能收到通知
    keymapChar->setCallbacks(new KeymapCallbacks());
    // 初始化特征值为当前键位表，方便网页读取
    {
        uint8_t buf[sizeof(keymap)];
        ble_get_keymap(buf, sizeof(buf));
        keymapChar->setValue(buf, sizeof(buf));
    }

    // 再创建一个特征，用于读写设备信息（蓝牙名称/密码）
    settingsChar = pService->createCharacteristic(
                                         SETTINGS_CHAR_UUID,
                                         BLECharacteristic::PROPERTY_READ |
                                         BLECharacteristic::PROPERTY_WRITE
                                       );
    settingsChar->setCallbacks(new SettingsCallbacks());
    // 初始化特征值为当前设备信息，方便网页读取
    settingsChar->setValue((uint8_t*)&g_settings, sizeof(g_settings));
    // 启动自定义服务
    pService->start();

    // ==========================================
    // 3. 开始广播
    // ==========================================
    g_advertising = pServer->getAdvertising();
    g_advertising->addServiceUUID(hid->hidService()->getUUID()); // 广播HID服务
    g_advertising->addServiceUUID(SERVICE_UUID);                 // 广播自定义服务
    g_advertising->setAppearance(HID_KEYBOARD);
    g_advertising->start();

    // ==========================================
    // 4. 设置蓝牙安全参数（HID设备必须的安全等级）
    // ==========================================
    // 只做普通配对（Just Works）。原来的 SC_MITM_BOND 配 IO_CAP_NONE 是矛盾的，会导致配对失败
    BLESecurity *pSecurity = new BLESecurity();
    pSecurity->setAuthenticationMode(ESP_LE_AUTH_BOND);
    pSecurity->setCapability(ESP_IO_CAP_NONE);
    pSecurity->setInitEncryptionKey(ESP_BLE_ENC_KEY_MASK | ESP_BLE_ID_KEY_MASK);

    // 默认电量100%
    hid->setBatteryLevel(100);
}

void ble_keyboard_send(KeyAction action) {
    if (g_connCount == 0 || !inputKeyboard) return;

    // 创建一个HID报告 (8字节)
    uint8_t report[8] = {0};
    
    // 填充修饰键 (Ctrl, Shift, etc.)
    report[0] = action.modifier;
    report[1] = 0; // 保留位
    // 填充主键码
    report[2] = action.keycode;
    // 其余 3~7 留空
    
    // 发送完整的报告
    inputKeyboard->setValue(report, sizeof(report));
    inputKeyboard->notify();
}

void ble_release_keys() {
    if (g_connCount == 0 || !inputKeyboard) return;
    
    // 创建一个所有字段都为0的空报告
    uint8_t report[8] = {0};
    
    // 发送空报告，避免按键卡在电脑上
    inputKeyboard->setValue(report, sizeof(report));
    inputKeyboard->notify();
}

void ble_get_keymap(uint8_t* data, size_t len) {
    // 将内存中的键位表数据复制到提供的缓冲区中
    memcpy(data, keymap, len);
}

void ble_set_keymap(uint8_t* data, size_t len) {
    // 用接收到的新数据覆盖内存中的键位表
    memcpy((void*)keymap, data, len);
    // 将更新后的键位表保存到闪存，实现永久保存
    storage_save_keymap(keymap, sizeof(keymap));
    // 同步更新特征值，方便网页再次读取
    if (keymapChar) keymapChar->setValue((uint8_t*)keymap, sizeof(keymap));
}

void ble_set_settings(uint8_t* data, size_t len) {
    // 用接收到的数据更新设备信息（长度做截断保护）
    memset(&g_settings, 0, sizeof(g_settings));
    size_t n = (len < sizeof(g_settings)) ? len : sizeof(g_settings);
    memcpy(&g_settings, data, n);
    // 保证字符串以 '\0' 结尾，且名称不为空
    g_settings.name[BLE_NAME_MAX_LEN - 1] = 0;
    g_settings.password[BLE_PASSWORD_MAX_LEN - 1] = 0;
    if (g_settings.name[0] == 0) {
        strncpy(g_settings.name, DEFAULT_BLE_NAME, BLE_NAME_MAX_LEN - 1);
    }
    // 保存到闪存
    storage_save_settings(&g_settings, sizeof(g_settings));
    // 同步更新特征值，方便网页再次读取
    if (settingsChar) settingsChar->setValue((uint8_t*)&g_settings, sizeof(g_settings));
}
