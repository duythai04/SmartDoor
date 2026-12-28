#pragma once

#include <Arduino.h>
#include <LiquidCrystal_I2C.h>

constexpr byte ICON_LOCKED = 0;
constexpr byte ICON_UNLOCKED = 1;

void init_icons(LiquidCrystal_I2C &lcd);
