#include "persistent_storage.h"
#include "keyboard_config.h" // 需要它来计算EEPROM大小和布局
#include <EEPROM.h>

// EEPROM 布局：
//   [0 .. 3]                    键位表魔数标记（判断是否已保存过有效键位）
//   [4 .. 4+键位表-1]           键位表数据
//   [接着 4 字节]               设备设置魔数标记
//   [接着 sizeof(DeviceSettings)] 设备设置（蓝牙名称/密码）
// 用魔数标记可以让键盘首次上电时保留代码里的默认值，而不是读出 0xFF 乱码。
#define KEYMAP_MAGIC   0x4B4D5031UL // "KMP1"
#define SETTINGS_MAGIC 0x53455431UL // "SET1"

#define KEYMAP_BYTES   (sizeof(KeyAction) * MATRIX_ROWS * MATRIX_COLS)
#define KEYMAP_OFFSET  4
#define SETTINGS_MARK_OFFSET  (KEYMAP_OFFSET + KEYMAP_BYTES)
#define SETTINGS_OFFSET       (SETTINGS_MARK_OFFSET + 4)
#define EEPROM_SIZE           (SETTINGS_OFFSET + sizeof(DeviceSettings))

void storage_init() {
    // 启动EEPROM，并传入所需的空间大小
    EEPROM.begin(EEPROM_SIZE);
}

void storage_save_keymap(const void* keymap, size_t size) {
    // 逐字节地将数据写入EEPROM
    for (size_t i = 0; i < size; i++) {
        EEPROM.write(KEYMAP_OFFSET + i, *((const char*)keymap + i));
    }
    // 写入魔数标记，表示这份数据是有效的
    EEPROM.writeUInt(0, KEYMAP_MAGIC);
    // 提交更改，确保数据被真正写入闪存
    EEPROM.commit();
}

void storage_load_keymap(void* keymap, size_t size) {
    // 如果没有保存过有效数据（首次上电），直接返回，保留内存里的默认键位表
    if (EEPROM.readUInt(0) != KEYMAP_MAGIC) return;
    // 逐字节地从EEPROM读取数据
    for (size_t i = 0; i < size; i++) {
        *((char*)keymap + i) = EEPROM.read(KEYMAP_OFFSET + i);
    }
}

void storage_save_settings(const void* data, size_t size) {
    for (size_t i = 0; i < size; i++) {
        EEPROM.write(SETTINGS_OFFSET + i, *((const char*)data + i));
    }
    EEPROM.writeUInt(SETTINGS_MARK_OFFSET, SETTINGS_MAGIC);
    EEPROM.commit();
}

void storage_load_settings(void* data, size_t size) {
    // 如果没有保存过有效数据（首次上电），直接返回，保留默认设置
    if (EEPROM.readUInt(SETTINGS_MARK_OFFSET) != SETTINGS_MAGIC) return;
    for (size_t i = 0; i < size; i++) {
        *((char*)data + i) = EEPROM.read(SETTINGS_OFFSET + i);
    }
}
