#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace NicheGraphics::TessaUI::T9
{

class T9UserDict;

enum class SuggestionKind { DIGITS, WORD, COMPLETION, USER, NUMBER, RAW, DEL, EXIT };

struct Suggestion {
    std::string text;
    SuggestionKind kind;
};

struct Context {
    bool sentenceStart = false;
};

class T9Engine
{
  public:
    explicit T9Engine(const T9UserDict *userDict = nullptr, size_t maxWordSuggestions = 12);

    std::vector<Suggestion> suggest(const std::string &digits, Context context = {}) const;
    static bool isDictionaryWord(const std::string &word);

  private:
    const T9UserDict *userDict;
    size_t maxWordSuggestions;
};

} // namespace NicheGraphics::TessaUI::T9
