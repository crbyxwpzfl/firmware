#include "T9UserDict.h"

#include "T9Engine.h"
#include "T9Keymap.h"

#include <algorithm>
#include <cctype>

namespace NicheGraphics::TessaUI::T9
{
namespace
{

bool validWord(const std::string &word)
{
    if (word.size() > T9UserDict::MAX_WORD_BYTES)
        return false;
    bool hasLetter = false;
    for (unsigned char character : word) {
        if ((character >= 'A' && character <= 'Z') || (character >= 'a' && character <= 'z')) {
            hasLetter = true;
        } else if (character != '\'') {
            return false;
        }
    }
    return hasLetter;
}

bool userWordEqualsIgnoreCase(const std::string &left, const std::string &right)
{
    if (left.size() != right.size())
        return false;
    for (size_t i = 0; i < left.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(left[i])) != std::tolower(static_cast<unsigned char>(right[i])))
            return false;
    }
    return true;
}

} // namespace

T9UserDict::T9UserDict(T9UserDictStorage *storage) : storage(storage)
{
    entries.reserve(CAPACITY);
}

void T9UserDict::load()
{
    entries.clear();
    if (storage == nullptr)
        return;
    std::vector<std::string> lines;
    if (!storage->load(lines))
        return;
    for (const std::string &line : lines) {
        if (entries.size() == CAPACITY)
            break;
        addLoadedWord(line);
    }
}

bool T9UserDict::save() const
{
    return storage != nullptr && storage->save(entries);
}

bool T9UserDict::learn(const std::string &word)
{
    if (!validWord(word) || T9Engine::isDictionaryWord(word))
        return false;
    auto existing = std::find_if(entries.begin(), entries.end(),
                                 [&word](const std::string &candidate) { return userWordEqualsIgnoreCase(candidate, word); });
    if (existing != entries.end())
        entries.erase(existing);
    entries.insert(entries.begin(), word);
    if (entries.size() > CAPACITY)
        entries.pop_back();
    return true;
}

const std::vector<std::string> &T9UserDict::words() const
{
    return entries;
}

std::vector<std::string> T9UserDict::exactMatches(const std::string &code) const
{
    std::vector<std::string> matches;
    if (code.empty())
        return matches;
    for (const std::string &word : entries) {
        if (codeForWord(word) == code)
            matches.push_back(word);
    }
    return matches;
}

std::vector<std::string> T9UserDict::prefixMatches(const std::string &code, size_t limit) const
{
    std::vector<std::string> matches;
    if (code.empty() || limit == 0)
        return matches;
    for (const std::string &word : entries) {
        const std::string wordCode = codeForWord(word);
        if (wordCode.size() > code.size() && wordCode.compare(0, code.size(), code) == 0) {
            matches.push_back(word);
            if (matches.size() == limit)
                break;
        }
    }
    return matches;
}

bool T9UserDict::addLoadedWord(const std::string &word)
{
    if (!validWord(word) || T9Engine::isDictionaryWord(word))
        return false;
    for (const std::string &existing : entries) {
        if (userWordEqualsIgnoreCase(existing, word))
            return false;
    }
    entries.push_back(word);
    return true;
}

} // namespace NicheGraphics::TessaUI::T9
