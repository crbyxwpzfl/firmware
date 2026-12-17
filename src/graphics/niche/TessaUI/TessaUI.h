#pragma once

#ifdef MESHTASTIC_INCLUDE_NICHE_GRAPHICS
#include "Controller/ControllerLogic.h"
#include "Display/Canvas.h"
#include "Display/RefreshScheduler.h"
#include "Display/TessaDisplay.h"
#include "Input/TessaInput.h"
#include "Model/ChatStore.h"
#include "Text/T9Engine.h"
#include "Text/T9UserDict.h"
#include "Text/T9UserDictStorageFS.h"
#include "UI/Layout.h"
#include "concurrency/OSThread.h"
#include <array>
#include <vector>

namespace TessaUI
{

class UI : private concurrency::OSThread
{
  public:
    static void begin();
    static UI &instance();
    static void addIncoming(ChannelIndex channel, const ChatMessage &message);

  private:
    UI();
    int32_t runOnce() override;
    void syncChannels();
    void updateStatus(uint32_t now);
    void handleInputs();
    void render();
    void drawBootLogo();
    void drawMessages();
    void drawInput();
    void drawPicker();
    void drawSuggestions();
    void drawInfo();
    void drawBorder(int16_t x, int16_t y, int16_t w, int16_t h, bool focused);
    TessaDisplay display;
    Canvas canvas;
    TessaInput input;
    RefreshScheduler scheduler;
    ChatStore chat;
    Controller controller;
    t9::T9UserDictStorageFS userDictStorage;
    t9::T9UserDict userDict{&userDictStorage};
    t9::T9Engine engine{&userDict};
    std::vector<ChannelIndex> channelIndices;
    std::array<uint8_t, Canvas::BufferSize> previousFrame{};
    uint32_t lastStatusAt = 0;
    uint32_t lastChannelSyncAt = 0;
    uint32_t lastFullAt = 0;
    uint32_t lastUiActivityAt = 0;
    bool hasPreviousFrame = false;
    bool forceFull = false;
    bool dirty = true;
    bool bootLogo = true;
    bool bootLogoSent = false;
    uint32_t bootLogoShownAt = 0;
    static constexpr uint32_t BootLogoHoldMs = 1500;
    bool gpsFix = false;
    uint8_t batteryPercent = 0;
};

} // namespace TessaUI
#endif
