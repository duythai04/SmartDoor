#pragma once

#include <Arduino.h>

class SafeState {
public:
    void begin();
    bool hasCode() const;
    bool setCode(const char *code);
    bool verify(const char *code) const;
    bool unlock(const char *code);
    void lock();
    bool locked() const;

private:
    char code_[5] = "1234";
    bool locked_ = true;
    static bool validCode(const char *code);
};
