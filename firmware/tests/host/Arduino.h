#pragma once
#include <cstdint>
#include <cstddef>
#include <string>
#include <deque>
using byte = uint8_t;
class __FlashStringHelper;
#define F(x) reinterpret_cast<const __FlashStringHelper*>(x)
#define HIGH 1
#define LOW 0
#define OUTPUT 1
extern unsigned long mockMillis;
inline unsigned long millis(){return mockMillis;}
inline void pinMode(int,int){}
inline void digitalWrite(int,int){}
inline void tone(int,unsigned int){}
inline void noTone(int){}
struct MockSerial {
    std::string input,output;
    void begin(int){}
    int available(){return input.size();}
    int read(){char c=input[0];input.erase(0,1);return c;}
    void print(const char *s){output+=s;}
    void print(const __FlashStringHelper *s){output+=reinterpret_cast<const char*>(s);}
    void print(char c){output+=c;}
    template<class T>void print(T v){output+=std::to_string(v);}
    template<class T>void println(T v){print(v);output+='\n';}
};
extern MockSerial Serial;
