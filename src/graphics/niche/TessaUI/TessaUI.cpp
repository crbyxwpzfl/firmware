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
#include "sleep.h"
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
    ui.lastInputAt = millis();
    ui.deepSleepObserver.observe(&notifyDeepSleep);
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
        lastInputAt = millis();
        lastUiActivityAt = lastInputAt;
        if (idle) {
            // The first input after the idle logo only wakes the UI
            idle = false;
            forceFull = true;
            hasPreviousFrame = false;
            dirty = true;
            continue;
        }
        const size_t oldChannel = controller.channel();
        const bool wasBrowsing = controller.state() == ScreenState::BROWSE;
        const auto action = controller.handle(event, !chat.messages(channelIndices[oldChannel]).empty());
        if (event.kind == InputKind::WHEEL && controller.state() == ScreenState::BROWSE) {
            const size_t messageCount = chat.messages(channelIndices[controller.channel()]).size();
            controller.setScroll(std::min(controller.scroll(), messageCount ? messageCount - 1 : 0));
        }
        if (controller.channel() != oldChannel) {
            chat.markRead(channelIndices[controller.channel()]);
            forceFull = true;
            dirty = true;
        }
        // FULL refreshes only on bigger UI changes: entering/leaving the text field, channel change, send
        if (wasBrowsing != (controller.state() == ScreenState::BROWSE))
            forceFull = true;
        dirty |= action.dirty;
        if (action.send && controller.channel() < channelIndices.size()) {
            bool learned = false;
            for (const auto &word : controller.pickerWords())
                learned |= userDict.learn(word);
            if (learned && !userDict.save())
                LOG_WARN("[tessa] user dictionary save failed");
            if (TessaMeshModule::sendText(channelIndices[controller.channel()], controller.messageText())) {
                controller.sent();
                forceFull = true;
                dirty = true;
            }
        }
    }
}

int UI::beforeDeepSleep(void *)
{
    // Leave the logo on the panel while the device sleeps
    display.await();
    drawBootLogo();
    display.update(const_cast<uint8_t *>(canvas.data()), NicheGraphics::Drivers::EInk::FULL);
    display.await();
    return 0;
}

void UI::drawBorder(int16_t x, int16_t y, int16_t w, int16_t h, bool focused)
{
    const int thickness = focused ? 3 : 1;
    for (int i = 0; i < thickness; ++i)
        canvas.drawRoundRect(x + i, y + i, w - 2 * i, h - 2 * i, 8, Canvas::Black);
}

// Thin track line with a thick black thumb
void UI::drawScrollbar(int16_t x, int16_t y, int16_t height, size_t first, size_t visible, size_t total)
{
    if (total <= visible || visible == 0)
        return;
    canvas.drawLine(x + 2, y, x + 2, y + height - 1, Canvas::Black);
    const int16_t thumb = std::max<int16_t>(14, height * visible / total);
    const int16_t travel = static_cast<int16_t>((height - thumb) * std::min(first, total - visible) / (total - visible));
    canvas.fillRoundRect(x, y + travel, 5, thumb, 2, Canvas::Black);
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
    const auto &box = Layout::Messages;
    drawBorder(box.x, box.y, box.width, box.height, controller.state() == ScreenState::BROWSE);
    if (config.lora.region == meshtastic_Config_LoRaConfig_RegionCode_UNSET) {
        canvas.text(16, 28, "Set LoRa region in the Meshtastic app", true, true);
        return;
    }
    if (channelIndices.empty())
        return;
    const auto &messages = chat.messages(channelIndices[controller.channel()]);
    constexpr int16_t bubbleX = 10, bubbleWidth = 362, padX = 8, padY = 5, gap = 5;
    const int16_t topLimit = box.y + 6;
    int16_t bottom = box.y + box.height - 6;
    const size_t end = messages.size() > controller.scroll() ? messages.size() - controller.scroll() : 0;
    size_t index = end;
    while (index > 0) {
        const auto &message = messages[index - 1];
        const std::string sender =
            message.senderShort.empty() ? message.senderLong : message.senderLong + " (" + message.senderShort + ")";
        auto lines = wrapWords(
            utf8ToWin1252(message.text), bubbleWidth - 2 * padX,
            [](const std::string &value, void *ctx) { return static_cast<UI *>(ctx)->canvas.measureWin1252(value, true); },
            this);
        if (lines.size() > 8)
            lines.resize(8);
        const int16_t height = static_cast<int16_t>(2 * padY + SmallLine * (1 + lines.size()) - 2);
        const int16_t top = bottom - height;
        if (top < topLimit && index != end)
            break;
        canvas.fillRoundRect(bubbleX, top, bubbleWidth, height, 6, Canvas::White);
        canvas.drawRoundRect(bubbleX, top, bubbleWidth, height, 6, Canvas::Black);
        int16_t baseline = top + padY + SmallAscent;
        canvas.text(bubbleX + padX, baseline, sender, true, true);
        for (const auto &line : lines) {
            baseline += SmallLine;
            canvas.textWin1252(bubbleX + padX, baseline, line, false, true);
        }
        bottom = top - gap;
        --index;
    }
    drawScrollbar(Layout::Scrollbar.x, Layout::Scrollbar.y, Layout::Scrollbar.height, index, end - index, messages.size());
}

void UI::drawInput()
{
    const auto &box = Layout::Input;
    const bool active = controller.state() != ScreenState::BROWSE;
    drawBorder(box.x, box.y, box.width, box.height, active);
    const int16_t textX = box.x + 10;
    inputBaseline = box.y + box.height / 2 + SmallAscent / 2;
    if (!active) {
        const std::string channelName = channelIndices.empty() ? "?" : channels.getName(channelIndices[controller.channel()]);
        canvas.text(textX, inputBaseline, "send message to " + channelName, false, true);
        return;
    }
    // Keep the active word in place at the end of the line; drop committed text from the front if it is too long
    std::string committed = controller.committedText();
    const std::string word = controller.activeText();
    const size_t maxWidth = box.width - 24;
    bool trimmed = false;
    while (!committed.empty() && canvas.measure((trimmed ? ".." : "") + committed + word, true) > maxWidth) {
        committed.erase(0, 1);
        trimmed = true;
    }
    if (trimmed)
        committed = ".." + committed;
    canvas.text(textX, inputBaseline, committed, false, true);
    // measure() ignores trailing spaces, so measure up to a marker
    activeWordX = static_cast<int16_t>(textX + canvas.measure(committed + "|", true) - canvas.measure("|", true));
    // In the picker and in T9 the active word is the bottom row of the overlay
    if (controller.state() == ScreenState::PICK_LETTER || controller.state() == ScreenState::T9)
        return;
    canvas.text(activeWordX, inputBaseline, word, false, true);
    cursorX = static_cast<int16_t>(activeWordX + canvas.measure(word + "|", true) - canvas.measure("|", true) + 1);
    canvas.drawLine(cursorX, inputBaseline - SmallAscent - 2, cursorX, inputBaseline + 2, Canvas::Black);
}

// Linear list window: the selection frame moves freely, the list scrolls once the frame would reach the outermost
// visible row, so the first/last row is only selectable at the list ends. Returns the index shown in row 0 (bottom).
static size_t scrollWindow(size_t first, size_t selected, size_t count, size_t shown)
{
    if (count <= shown)
        return 0;
    if (selected < first + 1)
        first = selected > 0 ? selected - 1 : 0;
    else if (selected > first + shown - 2)
        first = selected + 2 - shown;
    return std::min(first, count - shown);
}

// Overlay as in concept_fotos/T9_text_input.png: list rows above, the bottom row is the active word in the text field
void UI::drawOverlay(const std::vector<std::string> &rows, int highlightRow, const std::string &bottom, bool bottomSelected,
                     size_t fromTop, size_t total)
{
    constexpr int16_t padX = 10;
    const bool scrollable = total > rows.size();
    size_t widest = canvas.measure(bottom, true) + 1;
    for (const auto &row : rows)
        widest = std::max(widest, canvas.measure(row, true));
    const int16_t width = static_cast<int16_t>(std::max<size_t>(70, widest + 2 * padX + (scrollable ? 10 : 0)));
    const int16_t x = std::max<int16_t>(2, std::min<int16_t>(activeWordX - padX, Canvas::Width - 2 - width));
    const int16_t bottomRowTop = inputBaseline - SmallAscent - 5;
    const int16_t frameBottom = Layout::Input.y + Layout::Input.height - 1;
    const int16_t top = static_cast<int16_t>(bottomRowTop - rows.size() * OverlayRow - 6);
    canvas.fillRoundRect(x, top, width, frameBottom - top + 1, 6, Canvas::White);
    canvas.drawRoundRect(x, top, width, frameBottom - top + 1, 6, Canvas::Black);
    auto frame = [&](int16_t rowTop, const std::string &text, bool bold) {
        const int16_t textWidth = static_cast<int16_t>(canvas.measure(text, true) + (bold ? 1 : 0));
        canvas.drawRoundRect(x + padX - 5, rowTop, textWidth + 11, OverlayRow, 4, Canvas::Black);
    };
    for (size_t row = 0; row < rows.size(); ++row) {
        const int16_t rowTop = static_cast<int16_t>(bottomRowTop - 4 - (row + 1) * OverlayRow);
        if (static_cast<int>(row) == highlightRow)
            frame(rowTop, rows[row], false);
        canvas.text(x + padX, rowTop + OverlayRow - 4, rows[row], false, true);
    }
    canvas.text(x + padX, inputBaseline, bottom, true, true);
    if (bottomSelected)
        frame(bottomRowTop, bottom, true);
    if (scrollable)
        drawScrollbar(x + width - 10, top + 6, bottomRowTop - top - 10, fromTop, rows.size(), total);
}

static std::string overlayLabel(const std::string &text)
{
    if (text == " ")
        return "[space]";
    if (text == "del" || text == "exit")
        return "[" + text + "]";
    return text;
}

void UI::drawPicker()
{
    if (controller.state() != ScreenState::PICK_LETTER) {
        pickerOpen = false;
        return;
    }
    const auto &entries = letterPickerEntries();
    constexpr size_t rowsShown = 7;
    const size_t count = entries.size();
    const size_t selected = controller.pickerIndex();
    // Circular list: same margin rule as scrollWindow, wrapping around
    size_t offset = (selected + count - pickerFirst) % count;
    if (!pickerOpen || offset == 0 || offset > count / 2)
        pickerFirst = (selected + count - 1) % count;
    else if (offset > rowsShown - 2)
        pickerFirst = (selected + count - (rowsShown - 2)) % count;
    pickerOpen = true;
    offset = (selected + count - pickerFirst) % count;
    std::vector<std::string> rows;
    for (size_t row = 0; row < rowsShown; ++row)
        rows.push_back(overlayLabel(entries[(pickerFirst + row) % count]));
    // Bottom row: the word so far plus the highlighted character as a preview
    std::string bottom = controller.activeText();
    const std::string &entry = entries[selected];
    if (entry.size() == 1 && entry != " ")
        bottom += entry;
    const size_t fromTop = count - std::min(count, pickerFirst + rowsShown);
    drawOverlay(rows, static_cast<int>(offset), bottom, false, fromTop, count);
}

// T9: entry 0 (the most likely word) is the bold bottom row in the text field, the other entries are listed above it
void UI::drawSuggestions()
{
    if (controller.state() != ScreenState::T9)
        return;
    const auto &list = controller.suggestions();
    if (list.empty())
        return;
    const size_t selected = controller.suggestionIndex();
    constexpr size_t rowsShown = 7;
    const size_t above = list.size() - 1;
    const size_t shown = std::min(rowsShown, above);
    // Window over entries 1..n-1 (index 0 of "above" is list entry 1)
    if (selected == 0)
        t9First = 0;
    else
        t9First = scrollWindow(t9First, selected - 1, above, shown);
    std::vector<std::string> rows;
    for (size_t i = 0; i < shown; ++i)
        rows.push_back(overlayLabel(list[1 + t9First + i].text));
    const int highlight = selected > 0 ? static_cast<int>(selected - 1 - t9First) : -1;
    drawOverlay(rows, highlight, list.front().text, selected == 0, above - shown - t9First, above);
}

void UI::drawInfo()
{
    const auto &box = Layout::Info;
    drawBorder(box.x, box.y, box.width, box.height, false);
    canvas.text(box.x + 10, box.y + 18, std::to_string(batteryPercent) + "%", false, true);
    canvas.text(box.x + 10, box.y + 33, gpsFix ? "GPS fix" : "no GPS fix", false, true);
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
        idle = false;         // An idle logo that failed is drawn again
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
        hasPreviousFrame = false;
        return 10;
    }
    if (idle)
        return 50;
    if (!Throttle::isWithinTimespanMs(lastInputAt, IdleTimeoutMs)) {
        // Idle: show the logo until the next input
        drawBootLogo();
        display.update(const_cast<uint8_t *>(canvas.data()), NicheGraphics::Drivers::EInk::FULL);
        idle = true;
        hasPreviousFrame = false;
        lastFullAt = now;
        return 50;
    }
    if (!dirty)
        return 10;

    render();
    dirty = false;
    if (!scheduler.frameChanged(canvas.data(), previousFrame.data(), previousFrame.size(), hasPreviousFrame))
        return 10;
    memcpy(previousFrame.data(), canvas.data(), previousFrame.size());

    const bool full = forceFull;
    forceFull = false;
    display.update(const_cast<uint8_t *>(canvas.data()),
                   full ? NicheGraphics::Drivers::EInk::FULL : NicheGraphics::Drivers::EInk::FAST);
    if (full)
        lastFullAt = now;
    hasPreviousFrame = true;
    return 10;
}

} // namespace TessaUI
#endif
