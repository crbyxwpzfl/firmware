#include "T9Draft.h"

#include "T9Keymap.h"

#include <algorithm>
#include <cctype>

namespace NicheGraphics::TessaUI::T9
{

T9Draft::T9Draft(size_t byteLimit) : byteLimit(byteLimit) {}

bool T9Draft::pressKey(char digit)
{
    if (digit < '1' || digit > '9')
        return false;
    size_t currentBytes = text().size();
    if (activeSet && !active.digits.empty())
        currentBytes = committedText().size() + active.digits.size();
    if (currentBytes + 1 > byteLimit)
        return false;
    if (activeSet && active.digits.empty())
        commitRawActive();
    if (!activeSet) {
        active = {};
        activeSet = true;
    }
    active.digits.push_back(digit);
    active.text = active.digits;
    active.spaceAfter = false;
    return true;
}

bool T9Draft::commit(const Suggestion &suggestion)
{
    if (suggestion.kind == SuggestionKind::DEL)
        return false;
    if (suggestion.kind == SuggestionKind::EXIT)
        return true;

    const bool hasSpace = suggestion.kind != SuggestionKind::RAW;
    const std::string current = committedText();
    if (current.size() + suggestion.text.size() + (hasSpace ? 1 : 0) > byteLimit)
        return false;

    Token token;
    token.text = suggestion.text;
    if (suggestion.kind == SuggestionKind::WORD || suggestion.kind == SuggestionKind::COMPLETION ||
        suggestion.kind == SuggestionKind::USER || suggestion.kind == SuggestionKind::NUMBER ||
        suggestion.kind == SuggestionKind::DIGITS) {
        token.digits = activeSet ? active.digits : std::string();
    }
    token.spaceAfter = hasSpace;
    committed.push_back(std::move(token));
    active = {};
    activeSet = false;
    return true;
}

bool T9Draft::insertRaw(const std::string &value)
{
    if (value.empty())
        return true;
    if (text().size() + value.size() > byteLimit)
        return false;
    if (!activeSet) {
        active = {};
        activeSet = true;
    }
    active.text += value;
    active.digits.clear();
    active.spaceAfter = false;
    return true;
}

// Single-character delete for the basic letter picker: the edited token becomes raw text
bool T9Draft::popChar()
{
    if (!activeSet)
        reopenPreviousToken();
    if (!activeSet)
        return false;
    if (active.spaceAfter)
        active.spaceAfter = false;
    else if (!active.text.empty())
        active.text.pop_back();
    active.digits.clear();
    if (active.text.empty() && !active.spaceAfter) {
        active = {};
        activeSet = false;
    }
    return true;
}

T9Draft::DeleteResult T9Draft::del(const T9Engine &engine, Context context)
{
    if (activeSet) {
        active = {};
        activeSet = false;
    } else if (!committed.empty()) {
        committed.pop_back();
    }
    reopenPreviousToken();

    DeleteResult result;
    if (!activeSet)
        return result;
    result.activeDigits = active.digits;
    if (active.digits.empty()) {
        result.suggestions = {{active.text, SuggestionKind::RAW}, {"del", SuggestionKind::DEL}, {"exit", SuggestionKind::EXIT}};
        return result;
    }

    context.sentenceStart = sentenceStart();
    result.suggestions = engine.suggest(active.digits, context);
    for (size_t i = 0; i < result.suggestions.size(); ++i) {
        if (result.suggestions[i].text == active.text) {
            result.highlightedIndex = i;
            break;
        }
    }
    return result;
}

std::string T9Draft::text() const
{
    std::string result = committedText();
    if (activeSet) {
        result += active.text;
        if (active.spaceAfter)
            result.push_back(' ');
    }
    return result;
}

size_t T9Draft::utf8Bytes() const
{
    return text().size();
}

bool T9Draft::sentenceStart() const
{
    std::string previous = committedText();
    while (!previous.empty() && std::isspace(static_cast<unsigned char>(previous.back())))
        previous.pop_back();
    if (previous.empty())
        return true;
    const char last = previous.back();
    return last == '.' || last == '?' || last == '!';
}

const std::vector<T9Draft::Token> &T9Draft::committedTokens() const
{
    return committed;
}

bool T9Draft::hasActiveToken() const
{
    return activeSet;
}

const T9Draft::Token &T9Draft::activeToken() const
{
    return active;
}

std::string T9Draft::committedText() const
{
    std::string result;
    for (const Token &token : committed) {
        result += token.text;
        if (token.spaceAfter)
            result.push_back(' ');
    }
    return result;
}

void T9Draft::commitRawActive()
{
    if (!activeSet)
        return;
    active.digits.clear();
    active.spaceAfter = false;
    committed.push_back(std::move(active));
    active = {};
    activeSet = false;
}

void T9Draft::reopenPreviousToken()
{
    if (committed.empty())
        return;
    active = std::move(committed.back());
    committed.pop_back();
    activeSet = true;
}

} // namespace NicheGraphics::TessaUI::T9
