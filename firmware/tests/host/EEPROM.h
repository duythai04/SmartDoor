#pragma once
#include "Arduino.h"
#include <array>
struct MockEeprom {
    std::array<byte,1024> data{};
    byte read(int address){return data.at(address);}
    void update(int address,byte value){data.at(address)=value;}
};
extern MockEeprom EEPROM;
