#pragma once

#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace TessaUI
{

enum class ScreenState : uint8_t { BROWSE, EDIT, PICK_LETTER };
enum class InputKind : uint8_t { WHEEL, WHEEL_PRESS, BUTTON2, KEYPAD };

struct Input {
    InputKind kind;
    int8_t value = 0;
};

struct Action {
    bool dirty = false;
    bool send = false;
    bool applied = false;
    bool exitPicker = false;
};

inline const std::vector<std::string> &letterPickerEntries()
{
    static const std::vector<std::string> entries = [] {
        std::vector<std::string> result{" "};
        for (char c = 'a'; c <= 'z'; ++c)
            result.emplace_back(1, c);
        for (char c = 'A'; c <= 'Z'; ++c)
            result.emplace_back(1, c);
        for (char c = '0'; c <= '9'; ++c)
            result.emplace_back(1, c);
        for (const char *entry : {".", ",", "?", "!", "del", "exit"})
            result.emplace_back(entry);
        return result;
    }();
    return entries;
}

class Controller
{
  public:
    ScreenState state() const { return currentState; }
    size_t channel() const { return selectedChannel; }
    size_t scroll() const { return scrollOffset; }
    size_t pickerIndex() const { return selectedEntry; }
    const std::string &draft() const { return text; }
    void setDraft(const std::string &value) { text = value; }
    void setScroll(size_t value) { scrollOffset = value; }
    void setChannelCount(size_t value) { channelCount = value; }
    void setChannel(size_t value) { selectedChannel = value; }

    Action handle(const Input &input, bool hasMessages = false)
    {
        Action action;
        if (input.kind == InputKind::BUTTON2 && currentState == ScreenState::BROWSE) {
            currentState = ScreenState::EDIT;
            action.dirty = true;
            return action;
        }
        if (currentState == ScreenState::BROWSE) {
            if (input.kind == InputKind::WHEEL) {
                if (hasMessages && input.value)
                    scrollOffset = input.value < 0 && scrollOffset ? scrollOffset - 1 : scrollOffset + (input.value > 0);
                action.dirty = input.value != 0;
            } else if (input.kind == InputKind::KEYPAD) {
                if (input.value == 8) {
                    currentState = ScreenState::EDIT;
                    action.dirty = true;
                } else if ((input.value == 4 || input.value == 6) && channelCount) {
                    selectedChannel = input.value == 4 ? (selectedChannel + channelCount - 1) % channelCount
                                                       : (selectedChannel + 1) % channelCount;
                    scrollOffset = 0;
                    action.dirty = true;
                }
            }
            return action;
        }

        if (currentState == ScreenState::EDIT) {
            if (input.kind == InputKind::WHEEL || input.kind == InputKind::WHEEL_PRESS) {
                currentState = ScreenState::PICK_LETTER;
                selectedEntry = 0;
                if (input.kind == InputKind::WHEEL)
                    movePicker(input.value);
                action.dirty = true;
            } else if (input.kind == InputKind::BUTTON2) {
                action.send = !text.empty();
                action.dirty = action.send;
            } else if (input.kind == InputKind::KEYPAD && input.value == 2) {
                currentState = ScreenState::BROWSE;
                action.dirty = true;
            }
            return action;
        }

        if (input.kind == InputKind::WHEEL) {
            movePicker(input.value);
            action.dirty = input.value != 0;
        } else if (input.kind == InputKind::WHEEL_PRESS ||
                   (input.kind == InputKind::KEYPAD && input.value == 5)) {
            action = applyPickerEntry();
        } else if (input.kind == InputKind::BUTTON2) {
            action.send = !text.empty();
            action.dirty = action.send;
        } else if (input.kind == InputKind::KEYPAD && (input.value == 2 || input.value == 8)) {
            currentState = ScreenState::BROWSE;
            action.dirty = true;
        }
        return action;
    }

    void sent()
    {
        text.clear();
        currentState = ScreenState::BROWSE;
        scrollOffset = 0;
    }

  private:
    void movePicker(int direction)
    {
        const size_t count = letterPickerEntries().size();
        if (direction > 0)
            selectedEntry = (selectedEntry + 1) % count;
        else if (direction < 0)
            selectedEntry = (selectedEntry + count - 1) % count;
    }

    Action applyPickerEntry()
    {
        const std::string &entry = letterPickerEntries()[selectedEntry];
        Action action{true, false, true, false};
        if (entry == "exit") {
            currentState = ScreenState::BROWSE;
            action.exitPicker = true;
        } else if (entry == "del") {
            if (!text.empty())
                text.pop_back();
        } else {
            text += entry;
        }
        if (!action.exitPicker) {
            currentState = ScreenState::PICK_LETTER;
            selectedEntry = 0;
        }
        return action;
    }

    ScreenState currentState = ScreenState::BROWSE;
    size_t selectedChannel = 0;
    size_t channelCount = 1;
    size_t scrollOffset = 0;
    size_t selectedEntry = 0;
    std::string text;
};

int logicalKeyForPhysical(int physicalKey);
std::string utf8ToWin1252(const std::string &text);
std::vector<std::string> wrapWords(const std::string &text, size_t maxWidth,
                                   size_t (*measure)(const std::string &, void *), void *context);

} // namespace TessaUI
