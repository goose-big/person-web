#include "keyboard_config.h"

// Initialize the keymap with default values.
// The actual values will be loaded from EEPROM at startup.
KeyAction keymap[MATRIX_ROWS][MATRIX_COLS] = {
    // Row 1: Q, W, E, R, T
    { {0, 0x14}, {0, 0x1A}, {0, 0x08}, {0, 0x15}, {0, 0x17} },
    // Row 2: A, S, D, F, G
    { {0, 0x04}, {0, 0x16}, {0, 0x07}, {0, 0x09}, {0, 0x0A} },
    // Row 3: Z, X, C, V, <Empty>
    { {0, 0x1D}, {0, 0x1B}, {0, 0x06}, {0, 0x19}, {0, 0x00} }
};
