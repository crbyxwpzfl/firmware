#pragma once

#ifdef MESHTASTIC_INCLUDE_NICHE_GRAPHICS
#include "../Controller/ControllerLogic.h"
#include "Keymap.h"
#include "concurrency/OSThread.h"
#include <array>

namespace TessaUI
{

class TessaInput : private concurrency::OSThread
{
  public:
    TessaInput();
    void begin();
    bool next(Input &input);
    static void encoderInterrupt();

  private:
    struct Button {
        uint8_t pin = 0;
        bool pressed = false;
        bool lastRead = false;
        bool longReported = false;
        uint32_t changedAt = 0;
        uint32_t pressedAt = 0;
        bool update(uint32_t now);
    };

    int32_t runOnce() override;
    void queue(InputKind kind, int8_t value = 0);
    void pollKeypad(uint32_t now);
    void processKeyBits(const uint8_t *bytes);
    bool startKeypadRead(uint8_t reg, uint8_t length, uint32_t now);
    void keypadLost();

    std::array<Input, 32> events{};
    uint8_t eventHead = 0;
    uint8_t eventTail = 0;
    Button encoderSwitch;
    Button button2;
    volatile int32_t encoderSteps = 0;
    int32_t reportedDetents = 0;
    uint16_t keyBits = 0;
    uint32_t keypadBootAt = 0;
    uint32_t lastKeypadPoll = 0;
    uint32_t lastKeypadProbe = 0;
    uint32_t keypadReadStarted = 0;
    uint8_t keypadReadLength = 0;
    uint8_t keypadReadReg = 0;
    uint8_t encoderState = 0;
    bool keypadFound = false;
    bool waitingForKeypadRead = false;
    bool started = false;
};

} // namespace TessaUI
#endif
