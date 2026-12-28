#include "Arduino.h"
#include "Wire.h"
#include "Keypad.h"
#include "Servo.h"
#include "EEPROM.h"
#include "safestate.h"
#include <cassert>
#include <iostream>

unsigned long mockMillis=0;
MockSerial Serial;
MockWire Wire;
MockEeprom EEPROM;
std::deque<char> Keypad::queue;

extern Servo lockServo;
void setup();
void loop();

void expect(const std::string &event){
    if(Serial.output.find(event)==std::string::npos){
        std::cerr<<"Missing "<<event<<"\n"<<Serial.output;
        std::abort();
    }
}

void command(const std::string &s){
    Serial.output.clear();
    Serial.input+=s+"\n";
    do{loop();}while(Serial.available());
}

void pressKeys(const std::string &s){
    Serial.output.clear();
    for(char key:s){Keypad::queue.push_back(key);loop();}
}

int main(){
    EEPROM.data.fill(0xFF);
    setup();expect("SYSTEM_READY");assert(lockServo.angle==0);
    command("HELLO");expect("SMARTDOOR:1");expect("CAPS:PIN_CHANGE");
    command("STATUS");expect("STATE:LOCKED:0:0");
    pressKeys("1235D4#");expect("ACCESS_GRANTED");assert(lockServo.angle==90);
    mockMillis+=5000;Serial.output.clear();loop();expect("AUTO_LOCKED");assert(lockServo.angle==0);

    command("AUTH:1234");expect("ACCESS_GRANTED");
    pressKeys("A4321#4321#");expect("PIN_CHANGED");assert(lockServo.angle==0);
    SafeState rebooted;
    rebooted.begin();
    assert(rebooted.locked());
    assert(!rebooted.unlock("1234"));
    assert(rebooted.unlock("4321"));

    command("AUTH:4321");expect("ACCESS_GRANTED");
    pressKeys("A1111#2222#");expect("PIN_MISMATCH");assert(lockServo.angle==0);
    command("AUTH:4321");expect("ACCESS_GRANTED");
    pressKeys("A1111B");expect("MANUAL_LOCKED");assert(lockServo.angle==0);

    for(int i=1;i<=3;i++){
        command("AUTH:9999");expect("ACCESS_DENIED:"+std::to_string(i));
        if(i<3){mockMillis+=2000;loop();}
    }
    expect("SYSTEM_BLOCKED");assert(lockServo.angle==0);
    command("AUTH:4321");expect("COMMAND_BUSY");expect("STATE:BLOCKED:3:30");
    command("LOCK");expect("COMMAND_BUSY");expect("STATE:BLOCKED:3:30");
    mockMillis+=30000;Serial.output.clear();loop();expect("SYSTEM_UNBLOCKED");

    command("AUTH:4321");expect("ACCESS_GRANTED");assert(lockServo.angle==90);
    command("LOCK");expect("MANUAL_LOCKED");assert(lockServo.angle==0);
    command("AUTH:12a4");expect("COMMAND_INVALID");
    command("AUTH:"+std::string(50,'1'));expect("COMMAND_INVALID");

    command("AUTH:4321");expect("ACCESS_GRANTED");
    pressKeys("A");
    mockMillis+=30000;Serial.output.clear();loop();expect("AUTO_LOCKED");assert(lockServo.angle==0);
    command("CHANGE_PIN:4321:5678");expect("PIN_CHANGED");expect("STATE:LOCKED:0:0");
    assert(lockServo.angle==0);
    SafeState newBoot;
    newBoot.begin();
    assert(newBoot.verify("5678") && !newBoot.verify("4321"));
    for(int i=1;i<=3;i++){
        command("CHANGE_PIN:1111:9999");expect("PIN_CHANGE_DENIED");expect("ACCESS_DENIED:"+std::to_string(i));
        assert(lockServo.angle==0);
        if(i<3){mockMillis+=2000;loop();}
    }
    expect("SYSTEM_BLOCKED");
    command("CHANGE_PIN:5678:9999");expect("COMMAND_BUSY");
    mockMillis+=30000;loop();
    command("CHANGE_PIN:5678:5678");expect("PIN_CHANGE_INVALID");
    command("AUTH:5678");expect("ACCESS_GRANTED");
    command("CHANGE_PIN:5678:9999");expect("COMMAND_BUSY");
    command("LOCK");expect("MANUAL_LOCKED");
    command("CHANGE_PIN:5678:9999");expect("PIN_CHANGED");
    assert(lockServo.angle==0);
    command("AUTH:9999");expect("ACCESS_GRANTED");
    std::cout<<"PASS: Serial, keypad, auto lock, PIN change, EEPROM reload, mismatch, cancel, lockout, invalid commands and change timeout, remote PIN change, persistence and shared lockout\n";
}
