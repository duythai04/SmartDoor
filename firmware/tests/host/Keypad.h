#pragma once
#include "Arduino.h"
#define makeKeymap(k) reinterpret_cast<char*>(k)
struct Keypad {
    static std::deque<char> queue;
    Keypad(char*,byte*,byte*,byte,byte){}
    void setDebounceTime(int){}
    char getKey(){if(queue.empty())return 0; char c=queue.front();queue.pop_front();return c;}
};
