#pragma once

#include "T9Engine.h"

#include <cstddef>
#include <string>
#include <vector>

namespace NicheGraphics::TessaUI::T9
{

class T9Draft
{
  public:
    struct Token {
        std::string text;
        std::string digits;
        bool spaceAfter = false;
    };

    struct DeleteResult {
        std::string activeDigits;
        std::vector<Suggestion> suggestions;
        size_t highlightedIndex = 0;
    };

    explicit T9Draft(size_t byteLimit = 200);

    bool pressKey(char digit);
    bool commit(const Suggestion &suggestion);
    bool insertRaw(const std::string &text);
    bool popChar();
    DeleteResult del(const T9Engine &engine, Context context = {});
    std::string text() const;
    size_t utf8Bytes() const;
    bool sentenceStart() const;
    const std::vector<Token> &committedTokens() const;
    bool hasActiveToken() const;
    const Token &activeToken() const;

  private:
    std::string committedText() const;
    void commitRawActive();
    void reopenPreviousToken();

    size_t byteLimit;
    std::vector<Token> committed;
    Token active;
    bool activeSet = false;
};

} // namespace NicheGraphics::TessaUI::T9
