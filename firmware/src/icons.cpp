#include "icons.h"

void init_icons(LiquidCrystal_I2C &lcd) {
    byte locked[8] = {
        0b01110,
        0b10001,
        0b10001,
        0b11111,
        0b11011,
        0b11011,
        0b11111,
        0b00000
    };

    byte unlocked[8] = {
        0b00111,
        0b00101,
        0b00100,
        0b11111,
        0b11011,
        0b11011,
        0b11111,
        0b00000
    };

    lcd.createChar(ICON_LOCKED, locked);
    lcd.createChar(ICON_UNLOCKED, unlocked);
}
