#pragma once

#include "../Text/T9Draft.h"
#include "../Text/T9Engine.h"
#include <cstddef>
#include <cstdint>
#include <string>
#include <vector>

namespace TessaUI
{

namespace t9 = NicheGraphics::TessaUI::T9;

enum class ScreenState : uint8_t { BROWSE, EDIT, PICK_LETTER, T9 };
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
    std::string draft() const { return text.text(); }
    void setDraft(const std::string &value)
    {
        text = t9::T9Draft();
        text.insertRaw(value);
    }
    void setScroll(size_t value) { scrollOffset = value; }
    void setChannelCount(size_t value) { channelCount = value; }
    void setChannel(size_t value) { selectedChannel = value; }
    void setEngine(const t9::T9Engine *value) { engine = value; }

    const std::vector<t9::Suggestion> &suggestions() const { return suggestionList; }
    size_t suggestionIndex() const { return selectedSuggestion; }
    std::string pendingDigits() const { return text.hasActiveToken() ? text.activeToken().digits : std::string(); }

    // Committed part of the draft (everything before the active word)
    std::string committedText() const
    {
        std::string value;
        for (const auto &token : text.committedTokens()) {
            value += token.text;
            if (token.spaceAfter)
                value.push_back(' ');
        }
        return value;
    }

    // Active word as shown inline in the text bar: in T9 the default suggestion, otherwise the raw active text
    std::string activeText() const
    {
        if (currentState == ScreenState::T9 && !suggestionList.empty())
            return suggestionList.front().text;
        if (!text.hasActiveToken())
            return {};
        return text.activeToken().text + (text.activeToken().spaceAfter ? " " : "");
    }

    // Text to send: the draft without the automatic trailing space
    std::string messageText() const
    {
        std::string value = text.text();
        while (!value.empty() && value.back() == ' ')
            value.pop_back();
        return value;
    }

    // Words typed with the letter picker (raw tokens), candidates for the user dictionary
    std::vector<std::string> pickerWords() const
    {
        std::vector<std::string> words;
        auto split = [&words](const std::string &value) {
            std::string word;
            for (char c : value) {
                if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '\'') {
                    word.push_back(c);
                } else if (!word.empty()) {
                    words.push_back(word);
                    word.clear();
                }
            }
            if (!word.empty())
                words.push_back(word);
        };
        for (const auto &token : text.committedTokens())
            if (token.digits.empty())
                split(token.text);
        if (text.hasActiveToken() && text.activeToken().digits.empty())
            split(text.activeToken().text);
        return words;
    }

    Action handle(const Input &input, bool hasMessages = false)
    {
        switch (currentState) {
        case ScreenState::BROWSE:
            return handleBrowse(input, hasMessages);
        case ScreenState::EDIT:
            return handleEdit(input);
        case ScreenState::PICK_LETTER:
            return handlePicker(input);
        case ScreenState::T9:
            return handleT9(input);
        }
        return {};
    }

    void sent()
    {
        text = t9::T9Draft();
        suggestionList.clear();
        currentState = ScreenState::BROWSE;
        scrollOffset = 0;
    }

  private:
    Action handleBrowse(const Input &input, bool hasMessages)
    {
        Action action;
        if (input.kind == InputKind::BUTTON2) {
            currentState = ScreenState::EDIT;
            action.dirty = true;
        } else if (input.kind == InputKind::WHEEL) {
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

    // Input field focused, no overlay: keys start T9, the wheel opens the letter picker
    Action handleEdit(const Input &input)
    {
        Action action;
        if (input.kind == InputKind::KEYPAD) {
            action.dirty = pressDigit(input.value);
        } else if (input.kind == InputKind::WHEEL || input.kind == InputKind::WHEEL_PRESS) {
            currentState = ScreenState::PICK_LETTER;
            selectedEntry = 0;
            if (input.kind == InputKind::WHEEL)
                movePicker(input.value);
            action.dirty = true;
        } else if (input.kind == InputKind::BUTTON2) {
            action.send = !messageText().empty();
            action.dirty = action.send;
        }
        return action;
    }

    Action handlePicker(const Input &input)
    {
        Action action;
        if (input.kind == InputKind::WHEEL) {
            movePicker(input.value);
            action.dirty = input.value != 0;
        } else if (input.kind == InputKind::WHEEL_PRESS) {
            action = applyPickerEntry();
        } else if (input.kind == InputKind::KEYPAD) {
            action.dirty = pressDigit(input.value);
        } else if (input.kind == InputKind::BUTTON2) {
            action.send = !messageText().empty();
            action.dirty = action.send;
        }
        return action;
    }

    Action handleT9(const Input &input)
    {
        Action action;
        if (input.kind == InputKind::KEYPAD) {
            action.dirty = pressDigit(input.value);
        } else if (input.kind == InputKind::WHEEL && !suggestionList.empty()) {
            const size_t count = suggestionList.size();
            selectedSuggestion = input.value > 0 ? (selectedSuggestion + 1) % count : (selectedSuggestion + count - 1) % count;
            action.dirty = input.value != 0;
        } else if (input.kind == InputKind::WHEEL_PRESS) {
            applySuggestion();
            action.dirty = true;
        } else if (input.kind == InputKind::BUTTON2) {
            if (!suggestionList.empty()) {
                t9::Suggestion choice = suggestionList[selectedSuggestion];
                if (choice.kind == t9::SuggestionKind::DEL || choice.kind == t9::SuggestionKind::EXIT)
                    choice = suggestionList.front();
                text.commit(choice);
            }
            suggestionList.clear();
            currentState = ScreenState::EDIT;
            action.send = !messageText().empty();
            action.dirty = true;
        }
        return action;
    }

    bool pressDigit(int8_t key)
    {
        if (!engine || key < 1 || key > 9 || !text.pressKey(static_cast<char>('0' + key)))
            return false;
        suggestionList = defaultFirst(engine->suggest(text.activeToken().digits, {text.sentenceStart()}));
        selectedSuggestion = 0;
        currentState = ScreenState::T9;
        return true;
    }

    // The most likely word becomes entry 0 (shown in the text bar), the typed digits move directly above it.
    // Without a word match the typed digits stay the default.
    static std::vector<t9::Suggestion> defaultFirst(std::vector<t9::Suggestion> list)
    {
        size_t digits = list.size(), word = list.size();
        for (size_t i = 0; i < list.size(); ++i) {
            const auto kind = list[i].kind;
            if (kind == t9::SuggestionKind::DIGITS && digits == list.size())
                digits = i;
            if ((kind == t9::SuggestionKind::WORD || kind == t9::SuggestionKind::USER || kind == t9::SuggestionKind::COMPLETION) &&
                word == list.size())
                word = i;
        }
        if (word == list.size() || digits == list.size())
            return list;
        std::vector<t9::Suggestion> ordered{list[word], list[digits]};
        for (size_t i = 0; i < list.size(); ++i)
            if (i != word && i != digits)
                ordered.push_back(list[i]);
        return ordered;
    }

    void applySuggestion()
    {
        if (suggestionList.empty()) {
            currentState = ScreenState::EDIT;
            return;
        }
        const t9::Suggestion choice = suggestionList[selectedSuggestion];
        if (choice.kind == t9::SuggestionKind::DEL) {
            auto result = text.del(*engine, {text.sentenceStart()});
            if (text.hasActiveToken() && !result.suggestions.empty()) {
                const std::string reopened = result.highlightedIndex < result.suggestions.size()
                                                 ? result.suggestions[result.highlightedIndex].text
                                                 : std::string();
                suggestionList = defaultFirst(result.suggestions);
                selectedSuggestion = 0;
                // The reopened word goes back into the text bar as the default
                for (size_t i = 1; i < suggestionList.size(); ++i)
                    if (suggestionList[i].text == reopened) {
                        const t9::Suggestion word = suggestionList[i];
                        suggestionList.erase(suggestionList.begin() + i);
                        suggestionList.insert(suggestionList.begin(), word);
                        break;
                    }
            } else {
                suggestionList.clear();
                currentState = ScreenState::EDIT;
            }
        } else if (choice.kind == t9::SuggestionKind::EXIT) {
            settleActive();
            suggestionList.clear();
            currentState = ScreenState::BROWSE;
        } else if (text.commit(choice)) {
            suggestionList.clear();
            currentState = ScreenState::EDIT;
        }
    }

    // Leaving the field with a pending digit token keeps the shown word
    void settleActive()
    {
        if (!text.hasActiveToken() || text.activeToken().digits.empty())
            return;
        const auto &active = text.activeToken();
        const t9::Suggestion keep{active.text, active.text == active.digits ? t9::SuggestionKind::DIGITS : t9::SuggestionKind::WORD};
        text.commit(keep);
    }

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
            settleActive();
            currentState = ScreenState::BROWSE;
            action.exitPicker = true;
        } else if (entry == "del") {
            text.popChar();
        } else if (entry == " ") {
            // Space finishes the picked word and leaves the picker
            text.insertRaw(entry);
            currentState = ScreenState::EDIT;
            return action;
        } else {
            text.insertRaw(entry);
        }
        // The highlight stays on the applied entry: neighbouring letters and repeated del need fewer detents
        if (!action.exitPicker)
            currentState = ScreenState::PICK_LETTER;
        return action;
    }

    ScreenState currentState = ScreenState::BROWSE;
    size_t selectedChannel = 0;
    size_t channelCount = 1;
    size_t scrollOffset = 0;
    size_t selectedEntry = 0;
    t9::T9Draft text;
    const t9::T9Engine *engine = nullptr;
    std::vector<t9::Suggestion> suggestionList;
    size_t selectedSuggestion = 0;
};

} // namespace TessaUI
