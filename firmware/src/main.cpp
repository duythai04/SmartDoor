#include <Arduino.h>
#include <Wire.h>
#include <LiquidCrystal_I2C.h>
#include <Keypad.h>
#include <Servo.h>
#include <string.h>
#include "safestate.h"
#include "icons.h"

constexpr byte SERVO_PIN = 10;
constexpr byte RED_LED_PIN = 11;
constexpr byte GREEN_LED_PIN = 12;
constexpr byte BUZZER_PIN = 13;

constexpr byte SERVO_LOCK_POS = 0;
constexpr byte SERVO_UNLOCK_POS = 90;

constexpr bool ACTIVE_BUZZER = true;

constexpr byte MAX_ATTEMPTS = 3;
constexpr byte PIN_LENGTH = 4;
constexpr unsigned long AUTO_LOCK_MS = 5000;
constexpr unsigned long DENIED_MS = 2000;
constexpr unsigned long BLOCKED_MS = 30000;
constexpr unsigned long CHANGE_MS = 30000;

byte rowPins[4] = {9, 8, 7, 6};
byte colPins[4] = {5, 4, 3, 2};

char keys[4][4] = {
    {'1', '2', '3', 'A'},
    {'4', '5', '6', 'B'},
    {'7', '8', '9', 'C'},
    {'*', '0', '#', 'D'}
};

Keypad keypad(makeKeymap(keys), rowPins, colPins, 4, 4);
Servo lockServo;
LiquidCrystal_I2C lcd(0x27, 16, 2);
SafeState safeState;

enum class State : byte {
    Locked, Unlocked, Denied, Blocked, NewCode, ConfirmCode
};

State state = State::Locked;
unsigned long stateStart = 0;
unsigned long countdown = 0;
unsigned long noticeStart = 0;
unsigned long beepStart = 0;

byte failedAttempts = 0;
char entered[9] = {};
byte enteredLength = 0;
char newCode[5] = {};

bool noticeActive = false;
bool keyBeep = false;
bool buzzerOn = false;
unsigned int buzzerFrequency = 0;

char command[24] = {};
byte commandLength = 0;
bool discardCommand = false;

void setBuzzer(bool enabled, unsigned int frequency = 2000) {
    if (enabled == buzzerOn &&
        (!enabled || ACTIVE_BUZZER || frequency == buzzerFrequency))
        return;

    buzzerOn = enabled;
    buzzerFrequency = frequency;

    if (ACTIVE_BUZZER) {
        digitalWrite(BUZZER_PIN, enabled ? HIGH : LOW);
    } else {
        if (enabled) tone(BUZZER_PIN, frequency);
        else noTone(BUZZER_PIN);
    }
}

void clearInput() {
    memset(entered, 0, sizeof(entered));
    enteredLength = 0;
}

bool changingCode() {
    return state == State::NewCode || state == State::ConfirmCode;
}

void showInput() {
    noticeActive = false;
    lcd.setCursor(0, 0);
    lcd.print(F("                "));
    lcd.setCursor(0, 0);

    if (state == State::NewCode) {
        lcd.print(F("Enter new PIN"));
    } else if (state == State::ConfirmCode) {
        lcd.print(F("Confirm new PIN"));
    } else {
        lcd.write(ICON_LOCKED);
        lcd.print(F(" Enter PIN:"));
    }

    lcd.setCursor(0, 1);
    lcd.print('[');
    const byte cells = enteredLength > PIN_LENGTH ? enteredLength : PIN_LENGTH;
    for (byte i = 0; i < cells; i++)
        lcd.print(i < enteredLength ? '*' : '_');
    lcd.print(']');
    for (byte i = cells + 2; i < 16; i++)
        lcd.print(' ');
}

void showNotice(const __FlashStringHelper *message) {
    lcd.clear();
    lcd.print(message);
    noticeActive = true;
    noticeStart = millis();
}

void setState(State next) {
    state = next;
    stateStart = millis();
    keyBeep = false;
    noticeActive = false;
    setBuzzer(false);
}

void lockDoor() {
    lockServo.write(SERVO_LOCK_POS);
    safeState.lock();
    setState(State::Locked);
    digitalWrite(GREEN_LED_PIN, LOW);
    digitalWrite(RED_LED_PIN, LOW);
    clearInput();
    memset(newCode, 0, sizeof(newCode));
    showInput();
    Serial.println(F("DOOR_LOCKED"));
}

void unlockDoor() {
    setState(State::Unlocked);
    lockServo.write(SERVO_UNLOCK_POS);
    digitalWrite(RED_LED_PIN, LOW);
    digitalWrite(GREEN_LED_PIN, HIGH);
    setBuzzer(true, 1500);
    failedAttempts = 0;
    clearInput();

    lcd.clear();
    lcd.write(ICON_UNLOCKED);
    lcd.print(F(" Access granted"));
    lcd.setCursor(0, 1);
    lcd.print(F("#=Lock A=NewPIN"));

    Serial.println(F("ACCESS_GRANTED"));
    Serial.println(F("DOOR_UNLOCKED"));
}

void denyAccess() {
    failedAttempts++;
    clearInput();
    safeState.lock();
    lockServo.write(SERVO_LOCK_POS);
    digitalWrite(GREEN_LED_PIN, LOW);

    Serial.print(F("ACCESS_DENIED:"));
    Serial.println(failedAttempts);

    if (failedAttempts >= MAX_ATTEMPTS) {
        setState(State::Blocked);
        countdown = 30;
        lcd.clear();
        lcd.print(F("System blocked"));
        lcd.setCursor(0, 1);
        lcd.print(F("Wait: 30s"));
        Serial.println(F("SYSTEM_BLOCKED"));
    } else {
        setState(State::Denied);
        lcd.clear();
        lcd.print(F("Access denied!"));
        lcd.setCursor(0, 1);
        lcd.print(F("Attempts: "));
        lcd.print(failedAttempts);
        lcd.print(F("/3"));
    }
    digitalWrite(RED_LED_PIN, HIGH);
    setBuzzer(true, 800);
}

void authenticate(const char *candidate) {
    if (state != State::Locked) {
        Serial.println(F("COMMAND_BUSY"));
        return;
    }

    if (safeState.unlock(candidate)) unlockDoor();
    else denyAccess();
}

void beginChangeCode() {
    if (state != State::Unlocked || safeState.locked()) return;
    setState(State::NewCode);
    clearInput();
    memset(newCode, 0, sizeof(newCode));
    showInput();
}

void confirmInput() {
    if (enteredLength == 0) return;

    if (state == State::Locked) {
        authenticate(entered);
        return;
    }

    if (enteredLength != PIN_LENGTH) {
        clearInput();
        showInput();
        return;
    }

    if (state == State::NewCode) {
        memcpy(newCode, entered, sizeof(newCode));
        clearInput();
        setState(State::ConfirmCode);
        showInput();
        return;
    }

    if (state == State::ConfirmCode) {
        const bool success =
            strcmp(newCode, entered) == 0 && safeState.setCode(newCode);

        lockDoor();

        if (success) {
            showNotice(F("PIN updated!"));
            Serial.println(F("PIN_CHANGED"));
        } else {
            showNotice(F("PIN mismatch!"));
            Serial.println(F("PIN_MISMATCH"));
        }
    }
}

void handleKey(char key) {
    if (state == State::Blocked || state == State::Denied) return;

    if (state == State::Unlocked) {
        if (key == '#') {
            lockDoor();
            Serial.println(F("MANUAL_LOCKED"));
        } else if (key == 'A') {
            beginChangeCode();
        }
        return;
    }

    if (changingCode() && key == 'B') {
        lockDoor();
        Serial.println(F("MANUAL_LOCKED"));
        return;
    }

    if (key == '*') {
        clearInput();
        showInput();
        return;
    }

    if (key == 'D') {
        if (enteredLength > 0) entered[--enteredLength] = '\0';
        showInput();
        return;
    }

    if (key == '#') {
        confirmInput();
        return;
    }

    const byte limit = changingCode() ? PIN_LENGTH : sizeof(entered) - 1;
    if (key >= '0' && key <= '9' && enteredLength < limit) {
        entered[enteredLength++] = key;
        entered[enteredLength] = '\0';
        showInput();
        keyBeep = true;
        beepStart = millis();
        setBuzzer(true, 2000);
    }
}

unsigned long stateDuration() {
    switch (state) {
        case State::Unlocked: return AUTO_LOCK_MS;
        case State::Denied: return DENIED_MS;
        case State::Blocked: return BLOCKED_MS;
        case State::NewCode:
        case State::ConfirmCode: return CHANGE_MS;
        default: return 0;
    }
}

unsigned long remainingSeconds() {
    const unsigned long elapsed = millis() - stateStart;
    const unsigned long duration = stateDuration();
    return elapsed >= duration ? 0 : (duration - elapsed + 999) / 1000;
}

void updateSystem() {
    const unsigned long elapsed = millis() - stateStart;

    if (keyBeep && millis() - beepStart >= 50) {
        keyBeep = false;
        setBuzzer(false);
    }

    if (noticeActive && millis() - noticeStart >= 1500) showInput();

    if (state == State::Unlocked) {
        if (elapsed >= 500) setBuzzer(false);
        if (elapsed >= AUTO_LOCK_MS) {
            lockDoor();
            Serial.println(F("AUTO_LOCKED"));
        }
    } else if (changingCode()) {
        if (elapsed >= CHANGE_MS) {
            lockDoor();
            Serial.println(F("AUTO_LOCKED"));
        }
    } else if (state == State::Denied || state == State::Blocked) {
        const bool pulse = elapsed < 800 && (elapsed / 100) % 2 == 0;
        setBuzzer(pulse, 800);
        digitalWrite(RED_LED_PIN, elapsed >= 800 || pulse ? HIGH : LOW);

        if (state == State::Denied && elapsed >= DENIED_MS) {
            lockDoor();
        } else if (state == State::Blocked) {
            if (elapsed >= BLOCKED_MS) {
                failedAttempts = 0;
                lockDoor();
                Serial.println(F("SYSTEM_UNBLOCKED"));
                return;
            }

            const unsigned long seconds = remainingSeconds();
            if (seconds != countdown) {
                countdown = seconds;
                lcd.setCursor(0, 1);
                lcd.print(F("Wait: "));
                if (seconds < 10) lcd.print(' ');
                lcd.print(seconds);
                lcd.print(F("s       "));
            }
        }
    }
}

void sendStatus() {
    Serial.print(F("STATE:"));

    switch (state) {
        case State::Locked: Serial.print(F("LOCKED")); break;
        case State::Unlocked:
        case State::NewCode:
        case State::ConfirmCode: Serial.print(F("UNLOCKED")); break;
        case State::Denied: Serial.print(F("DENIED")); break;
        case State::Blocked: Serial.print(F("BLOCKED")); break;
    }

    Serial.print(':');
    Serial.print(failedAttempts);
    Serial.print(':');
    Serial.println(remainingSeconds());
}

bool validSerialPin(const char *pin) {
    const size_t length = strlen(pin);
    if (length == 0 || length > 8) return false;
    for (size_t i = 0; i < length; i++)
        if (pin[i] < '0' || pin[i] > '9') return false;
    return true;
}

void handleCommand() {
    if (strcmp(command, "HELLO") == 0) {
        Serial.println(F("SMARTDOOR:1"));
        Serial.println(F("CAPS:PIN_CHANGE"));
    } else if (strcmp(command, "STATUS") == 0) {
        sendStatus();
    } else if (strcmp(command, "LOCK") == 0) {
        if (state == State::Unlocked || changingCode()) {
            lockDoor();
            Serial.println(F("MANUAL_LOCKED"));
        } else {
            Serial.println(F("COMMAND_BUSY"));
        }
        sendStatus();
    } else if (strncmp(command, "CHANGE_PIN:", 11) == 0) {
        if (state != State::Locked) {
            Serial.println(F("COMMAND_BUSY"));
        } else if (strlen(command) != 20 || command[15] != ':') {
            Serial.println(F("PIN_CHANGE_INVALID"));
        } else {
            command[15] = '\0';
            const char *oldPin = command + 11;
            const char *nextPin = command + 16;
            if (!validSerialPin(oldPin) || !validSerialPin(nextPin) ||
                strcmp(oldPin, nextPin) == 0) {
                Serial.println(F("PIN_CHANGE_INVALID"));
            } else if (!safeState.verify(oldPin)) {
                denyAccess();
                Serial.println(F("PIN_CHANGE_DENIED"));
            } else if (safeState.setCode(nextPin)) {
                failedAttempts = 0;
                lockDoor();
                showNotice(F("PIN updated!"));
                Serial.println(F("PIN_CHANGED"));
            } else {
                Serial.println(F("PIN_CHANGE_INVALID"));
            }
        }
        sendStatus();
    } else if (strncmp(command, "AUTH:", 5) == 0) {
        const char *candidate = command + 5;
        if (validSerialPin(candidate)) authenticate(candidate);
        else Serial.println(F("COMMAND_INVALID"));
        sendStatus();
    } else {
        Serial.println(F("COMMAND_INVALID"));
    }
}

void readSerial() {
    for (byte i = 0; i < 32 && Serial.available(); i++) {
        const char ch = Serial.read();

        if (ch == '\r') continue;

        if (ch == '\n') {
            if (!discardCommand && commandLength > 0) {
                command[commandLength] = '\0';
                handleCommand();
            } else if (discardCommand) {
                Serial.println(F("COMMAND_INVALID"));
            }

            memset(command, 0, sizeof(command));
            commandLength = 0;
            discardCommand = false;
        } else if (!discardCommand) {
            if (commandLength < sizeof(command) - 1 && ch >= 32 && ch <= 126) {
                command[commandLength++] = ch;
            } else {
                memset(command, 0, sizeof(command));
                commandLength = 0;
                discardCommand = true;
            }
        }
    }
}

void setup() {
    Serial.begin(9600);
    pinMode(GREEN_LED_PIN, OUTPUT);
    pinMode(RED_LED_PIN, OUTPUT);
    pinMode(BUZZER_PIN, OUTPUT);
    digitalWrite(GREEN_LED_PIN, LOW);
    digitalWrite(RED_LED_PIN, LOW);
    digitalWrite(BUZZER_PIN, LOW);

    safeState.begin();

    lockServo.attach(SERVO_PIN);
    lockServo.write(SERVO_LOCK_POS);

    Wire.begin();
    Wire.setClock(100000);
    lcd.init();
    lcd.backlight();
    init_icons(lcd);
    keypad.setDebounceTime(50);

    lockDoor();
    Serial.println(F("SYSTEM_READY"));
}

void loop() {
    updateSystem();
    const char key = keypad.getKey();
    if (key) handleKey(key);
    readSerial();
}
