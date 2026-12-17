#ifdef MESHTASTIC_INCLUDE_NICHE_GRAPHICS
#include "TessaInput.h"

#include "configuration.h"
#include "variant.h"
#include <Arduino.h>
#include <Wire.h>

namespace TessaUI
{

namespace
{
constexpr uint32_t DebounceMs = 25;
constexpr uint32_t LongPressMs = 700;
constexpr uint32_t KeypadPollMs = 40;
constexpr uint32_t KeypadRetryMs = 2000;
constexpr uint32_t KeypadWarmupMs = 3000;
TessaInput *activeInput = nullptr;
} // namespace

TessaInput::TessaInput() : OSThread("TessaInput")
{
    encoderSwitch.pin = TESSA_ENC_SW;
    button2.pin = BUTTON_PIN;
}

void TessaInput::begin()
{
    if (started)
        return;
    started = true;
    activeInput = this;
    pinMode(TESSA_ENC_A, INPUT_PULLUP);
    pinMode(TESSA_ENC_B, INPUT_PULLUP);
    pinMode(TESSA_ENC_SW, INPUT_PULLUP);
    pinMode(BUTTON_PIN, INPUT_PULLUP);
    encoderState = (digitalRead(TESSA_ENC_A) << 1) | digitalRead(TESSA_ENC_B);
    attachInterrupt(digitalPinToInterrupt(TESSA_ENC_A), TessaInput::encoderInterrupt, CHANGE);
    attachInterrupt(digitalPinToInterrupt(TESSA_ENC_B), TessaInput::encoderInterrupt, CHANGE);
    keypadBootAt = millis();
    setIntervalFromNow(5);
}

void IRAM_ATTR TessaInput::encoderInterrupt()
{
    static const int8_t transitions[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};
    if (!activeInput)
        return;
    const uint8_t current = (digitalRead(TESSA_ENC_A) << 1) | digitalRead(TESSA_ENC_B);
    const uint8_t previous = activeInput->encoderState;
    activeInput->encoderState = current;
    activeInput->encoderSteps += transitions[(previous << 2) | current];
}

bool TessaInput::next(Input &input)
{
    if (eventTail == eventHead)
        return false;
    input = events[eventTail];
    eventTail = static_cast<uint8_t>((eventTail + 1) % events.size());
    return true;
}

void TessaInput::queue(InputKind kind, int8_t value)
{
    const uint8_t nextHead = static_cast<uint8_t>((eventHead + 1) % events.size());
    if (nextHead == eventTail)
        eventTail = static_cast<uint8_t>((eventTail + 1) % events.size());
    events[eventHead] = {kind, value};
    eventHead = nextHead;
}

bool TessaInput::Button::update(uint32_t now)
{
    const bool reading = digitalRead(pin) == LOW;
    if (reading != lastRead) {
        lastRead = reading;
        changedAt = now;
    }
    if (reading != pressed && now - changedAt >= DebounceMs) {
        pressed = reading;
        if (pressed) {
            pressedAt = now;
            longReported = false;
        }
        return true;
    }
    return false;
}

int32_t TessaInput::runOnce()
{
    if (!started)
        return 100;
    const uint32_t now = millis();
    const int32_t steps = encoderSteps;
    const int32_t detents = steps >= 0 ? steps / 4 : -((-steps + 3) / 4);
    while (reportedDetents != detents) {
        const int8_t direction = detents > reportedDetents ? 1 : -1;
        reportedDetents += direction;
        queue(InputKind::WHEEL, direction);
        Serial.printf("[input] wheel %s detent=%ld\n", direction > 0 ? "CW" : "CCW", static_cast<long>(reportedDetents));
    }

    if (encoderSwitch.update(now)) {
        Serial.printf("[input] encoder-sw %s\n", encoderSwitch.pressed ? "pressed" : "released");
        if (encoderSwitch.pressed)
            queue(InputKind::WHEEL_PRESS);
    }
    if (encoderSwitch.pressed && !encoderSwitch.longReported && now - encoderSwitch.pressedAt >= LongPressMs) {
        encoderSwitch.longReported = true;
        Serial.println("[input] encoder-sw long-press (reserved)");
    }
    if (button2.update(now)) {
        Serial.printf("[input] button2 %s\n", button2.pressed ? "pressed" : "released");
        if (button2.pressed)
            queue(InputKind::BUTTON2);
    }
    if (button2.pressed && !button2.longReported && now - button2.pressedAt >= LongPressMs) {
        button2.longReported = true;
        Serial.println("[input] button2 long-press (reserved)");
    }

    pollKeypad(now);
    return 5;
}

bool TessaInput::startKeypadRead(uint8_t reg, uint8_t length, uint32_t now)
{
    Wire.beginTransmission(TESSA_KEYPAD_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission() != 0)
        return false;
    keypadReadReg = reg;
    keypadReadLength = length;
    keypadReadStarted = now;
    waitingForKeypadRead = true;
    return true;
}

void TessaInput::keypadLost()
{
    if (keypadFound)
        Serial.println("[input] keypad lost; retrying");
    keypadFound = false;
    keyBits = 0;
    waitingForKeypadRead = false;
}

void TessaInput::pollKeypad(uint32_t now)
{
    if (waitingForKeypadRead) {
        if (now - keypadReadStarted < 20)
            return;
        const uint8_t received = Wire.requestFrom(static_cast<uint8_t>(TESSA_KEYPAD_ADDR), keypadReadLength);
        if (received != keypadReadLength) {
            keypadLost();
            return;
        }
        uint8_t bytes[4] = {};
        for (uint8_t i = 0; i < keypadReadLength; ++i)
            bytes[i] = Wire.read();
        waitingForKeypadRead = false;
        if (keypadReadReg == 0x04) {
            keypadFound = bytes[0] == 0x02;
            Serial.printf("[input] RAK14004 %s (version=0x%02x)\n", keypadFound ? "found" : "not found", bytes[0]);
        } else {
            processKeyBits(bytes);
        }
        return;
    }

    if (keypadFound) {
        if (now - lastKeypadPoll < KeypadPollMs)
            return;
        lastKeypadPoll = now;
        if (!startKeypadRead(0x01, 4, now))
            keypadLost();
    } else if (now - keypadBootAt >= KeypadWarmupMs && now - lastKeypadProbe >= KeypadRetryMs) {
        lastKeypadProbe = now;
        if (!startKeypadRead(0x04, 1, now))
            Serial.println("[input] keypad probe failed");
    }
}

void TessaInput::processKeyBits(const uint8_t *bytes)
{
    uint16_t bits = 0;
    for (uint8_t row = 0; row < 4; ++row)
        for (uint8_t col = 0; col < 4; ++col)
            if ((bytes[row] >> col) & 1)
                bits |= static_cast<uint16_t>(1u << (row * 4 + col));
    const uint16_t pressed = bits & ~keyBits;
    keyBits = bits;
    for (uint8_t bit = 0; bit < 16; ++bit) {
        if (!(pressed & (1u << bit)))
            continue;
        const int physicalKey = bit + 1;
        const int logicalKey = logicalKeyForPhysical(physicalKey);
        if (!logicalKey)
            continue;
        Serial.printf("[input] keypad K%d -> key %d\n", physicalKey, logicalKey);
        queue(InputKind::KEYPAD, static_cast<int8_t>(logicalKey));
    }
}

} // namespace TessaUI
#endif
