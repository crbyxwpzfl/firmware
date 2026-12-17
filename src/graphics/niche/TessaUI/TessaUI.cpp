#ifdef MESHTASTIC_INCLUDE_NICHE_GRAPHICS
#include "TessaUI.h"

#include "Controller/ControllerLogic.h"
#include "Model/TessaMeshModule.h"
#include "PowerStatus.h"
#include "Text/TextUtil.h"
#include "Throttle.h"
#include "configuration.h"
#include "gps/GPS.h"
#include "mesh/Channels.h"
#include "mesh/NodeDB.h"
#include "variant.h"
#include <algorithm>
#include <cstring>

namespace TessaUI
{

namespace
{
SPIClass tessaSpi(HSPI);
}

UI::UI() : OSThread("TessaUI")
{
    previousFrame.fill(0xFF);
}

UI &UI::instance()
{
    static UI ui;
    return ui;
}

void UI::begin()
{
    auto &ui = instance();
    ui.display.begin(&tessaSpi, PIN_EINK_DC, PIN_EINK_CS, PIN_EINK_BUSY, PIN_EINK_RES);
    ui.input.begin();
    ui.userDict.load();
    ui.controller.setEngine(&ui.engine);
    ui.controller.setChannelCount(1);
    ui.syncChannels();
    ui.lastStatusAt = millis();
    ui.lastFullAt = millis();
    ui.lastUiActivityAt = millis();
    ui.dirty = true;
    ui.setIntervalFromNow(10);
}

void UI::addIncoming(ChannelIndex channel, const ChatMessage &message)
{
    auto &ui = instance();
    ui.chat.add(channel, message);
    ui.dirty = true;
    ui.lastUiActivityAt = millis();
}

void UI::syncChannels()
{
    const size_t previousChannel = controller.channel();
    channelIndices.clear();
    for (ChannelIndex i = 0; i < channels.getNumChannels(); ++i)
        if (channels.getByIndex(i).role != meshtastic_Channel_Role_DISABLED)
            channelIndices.push_back(i);
    if (channelIndices.empty())
        channelIndices.push_back(channels.getPrimaryIndex());
    controller.setChannelCount(channelIndices.size());
    controller.setChannel(std::min(previousChannel, channelIndices.size() - 1));
    chat.markRead(channelIndices[controller.channel()]);
}

void UI::updateStatus(uint32_t now)
{
    (void)now;
    batteryPercent = powerStatus ? powerStatus->getBatteryChargePercent() : 0;
    gpsFix = gps && gps->hasLock();
}

void UI::handleInputs()
{
    Input event;
    while (input.next(event)) {
        lastUiActivityAt = millis();
        const size_t oldChannel = controller.channel();
        const auto action = controller.handle(event, !chat.messages(channelIndices[oldChannel]).empty());
        if (event.kind == InputKind::WHEEL && controller.state() == ScreenState::BROWSE) {
            const size_t messageCount = chat.messages(channelIndices[controller.channel()]).size();
            controller.setScroll(std::min(controller.scroll(), messageCount > 3 ? messageCount - 3 : 0));
        }
        if (controller.channel() != oldChannel) {
            chat.markRead(channelIndices[controller.channel()]);
            dirty = true;
        }
        dirty |= action.dirty;
        if (action.send && controller.channel() < channelIndices.size()) {
            bool learned = false;
            for (const auto &word : controller.pickerWords())
                learned |= userDict.learn(word);
            if (learned && !userDict.save())
                LOG_WARN("[tessa] user dictionary save failed");
            if (TessaMeshModule::sendText(channelIndices[controller.channel()], controller.messageText())) {
                controller.sent();
                dirty = true;
            }
        }
    }
}

void UI::drawBorder(int16_t x, int16_t y, int16_t w, int16_t h, bool focused)
{
    const int thickness = focused ? 3 : 1;
    for (int i = 0; i < thickness; ++i)
        canvas.drawRoundRect(x + i, y + i, w - 2 * i, h - 2 * i, 8, Canvas::Black);
}

void UI::drawBootLogo()
{
    canvas.clear();
    // Geometry of the 8 rounded squares in docs/tessa/logo.svg (viewBox 719.6 x 395.1), scaled to 300 px wide
    constexpr float logoWidth = 719.6f, logoHeight = 395.1f, squareWidth = 106.1f, squareHeight = 100.8f, radius = 25.2f;
    constexpr float scale = 300.0f / logoWidth;
    constexpr float positions[8][2] = {{195.3f, 10.0f},  {100.7f, 134.5f}, {10.0f, 277.4f},  {420.9f, 12.7f},
                                       {321.9f, 156.5f}, {251.8f, 284.3f}, {517.2f, 154.1f}, {603.5f, 280.2f}};
    const int16_t offsetX = static_cast<int16_t>((Canvas::Width - logoWidth * scale) / 2);
    const int16_t offsetY = static_cast<int16_t>((Canvas::Height - logoHeight * scale) / 2);
    for (const auto &position : positions)
        canvas.fillRoundRect(offsetX + static_cast<int16_t>(position[0] * scale), offsetY + static_cast<int16_t>(position[1] * scale),
                             static_cast<int16_t>(squareWidth * scale), static_cast<int16_t>(squareHeight * scale),
                             static_cast<int16_t>(radius * scale), Canvas::Black);
}

void UI::drawMessages()
{
    drawBorder(Layout::Messages.x, Layout::Messages.y, Layout::Messages.width, Layout::Messages.height,
               controller.state() == ScreenState::BROWSE);
    if (config.lora.region == meshtastic_Config_LoRaConfig_RegionCode_UNSET) {
        canvas.text(22, 38, "Set LoRa region in the Meshtastic app", true);
        return;
    }
    if (channelIndices.empty())
        return;
    const auto &messages = chat.messages(channelIndices[controller.channel()]);
    constexpr size_t visible = 3;
    size_t end = messages.size() > controller.scroll() ? messages.size() - controller.scroll() : 0;
    const size_t start = end > visible ? end - visible : 0;
    int16_t bottom = 244;
    while (end > start) {
        const auto &message = messages[--end];
        const std::string sender =
            message.senderShort.empty() ? message.senderLong : message.senderLong + " (" + message.senderShort + ")";
        const std::string encoded = utf8ToWin1252(message.text);
        auto lines = wrapWords(
            encoded, 330,
            [](const std::string &value, void *ctx) { return static_cast<UI *>(ctx)->canvas.measureWin1252(value); }, this);
        if (lines.size() > 3)
            lines.resize(3);
        const int16_t height = static_cast<int16_t>(25 + lines.size() * 14);
        const int16_t top = bottom - height;
        canvas.fillRoundRect(12, top, 362, height - 4, 7, Canvas::White);
        canvas.drawRoundRect(12, top, 362, height - 4, 7, Canvas::Black);
        canvas.text(20, top + 12, sender, true);
        int16_t baseline = top + 26;
        for (const auto &line : lines) {
            canvas.textWin1252(20, baseline, line);
            baseline += 12;
        }
        bottom = top - 4;
    }
    if (messages.size() > visible) {
        canvas.fillDither(Layout::Scrollbar.x, Layout::Scrollbar.y, Layout::Scrollbar.width, Layout::Scrollbar.height, 1);
        const int16_t thumbHeight = std::max<int16_t>(18, 226 * visible / messages.size());
        const int16_t maxTravel = 226 - thumbHeight;
        const int16_t travel = maxTravel * (messages.size() - std::min(messages.size(), controller.scroll()) - visible) /
                               (messages.size() - visible);
        canvas.fillRoundRect(Layout::Scrollbar.x, Layout::Scrollbar.y + travel, Layout::Scrollbar.width, thumbHeight, 4,
                             Canvas::Black);
    }
}

void UI::drawInput()
{
    drawBorder(Layout::Input.x, Layout::Input.y, Layout::Input.width, Layout::Input.height,
               controller.state() != ScreenState::BROWSE);
    // Show the end of long drafts so the cursor stays visible
    std::string shown = controller.draft();
    constexpr size_t maxWidth = Layout::Input.width - 24;
    bool trimmed = false;
    while (!shown.empty() && canvas.measure((trimmed ? ".." : "") + shown) > maxWidth) {
        shown.erase(0, 1);
        trimmed = true;
    }
    if (trimmed)
        shown = ".." + shown;
    canvas.text(12, 273, shown);
    if (controller.state() != ScreenState::BROWSE) {
        const int16_t x = static_cast<int16_t>(12 + canvas.measure(shown));
        canvas.drawLine(x, 259, x, 286, Canvas::Black);
    }
}

void UI::drawPicker()
{
    if (controller.state() != ScreenState::PICK_LETTER)
        return;
    const auto &entries = letterPickerEntries();
    const int16_t x = 14, y = 73, width = 168, rowHeight = 23;
    const size_t count = entries.size();
    const size_t first = (controller.pickerIndex() + count - 3) % count;
    canvas.fillRoundRect(x, y, width, rowHeight * 7 + 34, 8, Canvas::White);
    canvas.drawRoundRect(x, y, width, rowHeight * 7 + 34, 8, Canvas::Black);
    for (size_t row = 0; row < 7; ++row) {
        const size_t index = (first + row) % count;
        const int16_t rowY = y + 5 + row * rowHeight;
        if (index == controller.pickerIndex())
            canvas.drawRoundRect(x + 4, rowY, width - 8, rowHeight, 5, Canvas::Black);
        canvas.text(x + 12, rowY + 16, entries[index]);
    }
    canvas.text(x + 10, y + rowHeight * 7 + 27, controller.draft(), false, true);
}

void UI::drawInfo()
{
    canvas.fillDither(Layout::Info.x, Layout::Info.y, Layout::Info.width, Layout::Info.height, 1);
    drawBorder(Layout::Info.x, Layout::Info.y, Layout::Info.width, Layout::Info.height, false);
    canvas.text(313, 264, std::to_string(batteryPercent) + "%", false, true);
    canvas.text(313, 276, gpsFix ? "GPS FIX" : "GPS NO FIX", false, true);
    const std::string channelName = channelIndices.empty() ? "?" : channels.getName(channelIndices[controller.channel()]);
    canvas.text(313, 289, "ch: " + channelName, false, true);
}

void UI::render()
{
    canvas.clear();
    drawMessages();
    drawInput();
    drawInfo();
    drawPicker();
    drawSuggestions();
}

// T9 overlay as in concept_fotos/T9_text_input.png: suggestion list above the input field, typed digits at the bottom
void UI::drawSuggestions()
{
    if (controller.state() != ScreenState::T9)
        return;
    const auto &list = controller.suggestions();
    if (list.empty())
        return;
    constexpr int16_t x = 14, width = 200, rowHeight = 23;
    constexpr size_t rows = 7;
    constexpr int16_t height = rowHeight * rows + 40;
    constexpr int16_t y = Layout::Input.y + Layout::Input.height - height;
    const size_t count = list.size();
    const size_t selected = controller.suggestionIndex();
    size_t first = selected > rows / 2 ? selected - rows / 2 : 0;
    if (count > rows && first > count - rows)
        first = count - rows;
    if (count <= rows)
        first = 0;
    canvas.fillRoundRect(x, y, width, height, 8, Canvas::White);
    canvas.drawRoundRect(x, y, width, height, 8, Canvas::Black);
    canvas.drawRoundRect(x + 1, y + 1, width - 2, height - 2, 8, Canvas::Black);
    for (size_t row = 0; row < rows && first + row < count; ++row) {
        const size_t index = first + row;
        const int16_t rowY = y + 5 + row * rowHeight;
        if (index == selected)
            canvas.drawRoundRect(x + 4, rowY, width - 20, rowHeight, 5, Canvas::Black);
        const auto kind = list[index].kind;
        const bool special = kind == t9::SuggestionKind::DEL || kind == t9::SuggestionKind::EXIT;
        canvas.text(x + 12, rowY + 16, special ? "[" + list[index].text + "]" : list[index].text, kind == t9::SuggestionKind::DIGITS);
    }
    if (count > rows) {
        const int16_t trackTop = y + 6, trackHeight = rowHeight * rows - 2;
        canvas.fillDither(x + width - 12, trackTop, 4, trackHeight, 1);
        const int16_t thumb = std::max<int16_t>(12, trackHeight * rows / count);
        const int16_t travel = (trackHeight - thumb) * first / (count - rows);
        canvas.fillRect(x + width - 13, trackTop + travel, 6, thumb, Canvas::Black);
    }
    canvas.drawLine(x + 6, y + rowHeight * rows + 10, x + width - 6, y + rowHeight * rows + 10, Canvas::Black);
    canvas.text(x + 10, y + rowHeight * rows + 30, controller.pendingDigits(), true);
}

int32_t UI::runOnce()
{
    handleInputs();
    const uint32_t now = millis();
    if (!Throttle::isWithinTimespanMs(lastStatusAt, 1000)) {
        updateStatus(now);
        lastStatusAt = now;
        dirty = true;
    }
    if (!Throttle::isWithinTimespanMs(lastChannelSyncAt, 2000)) {
        syncChannels();
        lastChannelSyncAt = now;
        dirty = true;
    }

    if (display.takeFailure()) {
        LOG_WARN("[epd] update failed, panel will be reset and redrawn with a FULL refresh");
        forceFull = true;
        hasPreviousFrame = false;
        dirty = true;
        bootLogoSent = false; // bootLogo stays set if the logo was the failed update, so it is sent again
    }
    if (bootLogoSent && !display.busy()) {
        if (!bootLogoShownAt)
            bootLogoShownAt = now ? now : 1;
        if (!Throttle::isWithinTimespanMs(bootLogoShownAt, BootLogoHoldMs)) {
            bootLogo = false;
            bootLogoSent = false;
            dirty = true;
        } else {
            return 20;
        }
    }
    if (!display.ready() || display.busy())
        return 10;

    if (bootLogo) {
        drawBootLogo();
        display.update(const_cast<uint8_t *>(canvas.data()), NicheGraphics::Drivers::EInk::FULL);
        bootLogoSent = true;
        lastFullAt = now;
        scheduler.started(RefreshKind::FULL);
        memcpy(previousFrame.data(), canvas.data(), previousFrame.size());
        hasPreviousFrame = true;
        return 10;
    }
    if (!dirty)
        return 10;

    render();
    dirty = false;
    if (!scheduler.frameChanged(canvas.data(), previousFrame.data(), previousFrame.size(), hasPreviousFrame))
        return 10;
    memcpy(previousFrame.data(), canvas.data(), previousFrame.size());

    const RefreshKind kind = forceFull ? RefreshKind::FULL : scheduler.next(now, lastFullAt, lastUiActivityAt);
    forceFull = false;
    const auto updateType = kind == RefreshKind::FULL ? NicheGraphics::Drivers::EInk::FULL : NicheGraphics::Drivers::EInk::FAST;
    display.update(const_cast<uint8_t *>(canvas.data()), updateType);
    scheduler.started(kind);
    if (kind == RefreshKind::FULL)
        lastFullAt = now;
    hasPreviousFrame = true;
    return 10;
}

} // namespace TessaUI
#endif
