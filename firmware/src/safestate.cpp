#include "safestate.h"
#include <EEPROM.h>
#include <string.h>

namespace {
constexpr int MARKER_ADDRESS = 0;
constexpr int CODE_ADDRESS = 1;
constexpr int CHECK_ADDRESS = 5;
constexpr byte MARKER = 0xA7;

byte checksum(const char *code) {
    byte result = 0x5A;
    for (byte i = 0; i < 4; i++)
        result = (result << 1) ^ byte(code[i]);
    return result;
}
}

bool SafeState::validCode(const char *code) {
    if (!code || strlen(code) != 4) return false;
    for (byte i = 0; i < 4; i++)
        if (code[i] < '0' || code[i] > '9') return false;
    return true;
}

void SafeState::begin() {
    char stored[5] = {};
    for (byte i = 0; i < 4; i++)
        stored[i] = EEPROM.read(CODE_ADDRESS + i);

    if (EEPROM.read(MARKER_ADDRESS) == MARKER &&
        validCode(stored) &&
        EEPROM.read(CHECK_ADDRESS) == checksum(stored)) {
        memcpy(code_, stored, sizeof(code_));
    } else {
        setCode("1234");
    }
    lock();
}

bool SafeState::hasCode() const {
    return validCode(code_);
}

bool SafeState::setCode(const char *code) {
    if (!validCode(code)) return false;

    if (strcmp(code_, code) == 0 &&
        EEPROM.read(MARKER_ADDRESS) == MARKER &&
        EEPROM.read(CHECK_ADDRESS) == checksum(code)) {
        bool identical = true;
        for (byte i = 0; i < 4; i++)
            if (EEPROM.read(CODE_ADDRESS + i) != byte(code[i]))
                identical = false;
        if (identical) return true;
    }

    EEPROM.update(MARKER_ADDRESS, 0);
    for (byte i = 0; i < 4; i++)
        EEPROM.update(CODE_ADDRESS + i, byte(code[i]));
    EEPROM.update(CHECK_ADDRESS, checksum(code));
    EEPROM.update(MARKER_ADDRESS, MARKER);
    memcpy(code_, code, sizeof(code_));
    return true;
}

bool SafeState::verify(const char *code) const {
    return validCode(code) && strcmp(code_, code) == 0;
}

bool SafeState::unlock(const char *code) {
    if (!verify(code)) return false;
    locked_ = false;
    return true;
}

void SafeState::lock() {
    locked_ = true;
}

bool SafeState::locked() const {
    return locked_;
}
