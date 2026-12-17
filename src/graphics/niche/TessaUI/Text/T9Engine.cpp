#include "T9Engine.h"

#include "T9Keymap.h"
#include "T9UserDict.h"
#include "t9_dict.h"

#include <algorithm>
#include <cctype>
#include <cstring>
#include <numeric>
#include <utility>

namespace NicheGraphics::TessaUI::T9
{
namespace
{

using namespace DictionaryData;

uint32_t readOffset(const uint8_t *bytes)
{
    return static_cast<uint32_t>(bytes[0]) | (static_cast<uint32_t>(bytes[1]) << 8) | (static_cast<uint32_t>(bytes[2]) << 16);
}

uint32_t checkpointOffset(size_t checkpoint)
{
    return readOffset(kCheckpoints + checkpoint * 3);
}

const char *wordAtOffset(uint32_t offset)
{
    return reinterpret_cast<const char *>(kWordBlob + offset);
}

uint32_t wordOffsetAt(size_t index)
{
    size_t checkpoint = index / kCheckpointStride;
    size_t current = checkpoint * kCheckpointStride;
    uint32_t offset = checkpointOffset(checkpoint);
    while (current < index) {
        offset += strlen(wordAtOffset(offset)) + 1;
        ++current;
    }
    return offset;
}

std::string codeAt(size_t index)
{
    return codeForWord(wordAtOffset(wordOffsetAt(index)));
}

size_t lowerBoundCode(const std::string &code)
{
    const size_t checkpointCount = (kWordCount + kCheckpointStride - 1) / kCheckpointStride;
    size_t low = 0;
    size_t high = checkpointCount;
    while (low < high) {
        const size_t middle = low + (high - low) / 2;
        if (codeAt(middle * kCheckpointStride) < code)
            low = middle + 1;
        else
            high = middle;
    }

    size_t index = (low == 0 ? 0 : low - 1) * kCheckpointStride;
    while (index < kWordCount && codeAt(index) < code)
        ++index;
    return index;
}

bool startsWith(const std::string &text, const std::string &prefix)
{
    return text.size() >= prefix.size() && text.compare(0, prefix.size(), prefix) == 0;
}

bool equalsIgnoreCase(const std::string &left, const std::string &right)
{
    if (left.size() != right.size())
        return false;
    for (size_t i = 0; i < left.size(); ++i) {
        if (std::tolower(static_cast<unsigned char>(left[i])) != std::tolower(static_cast<unsigned char>(right[i])))
            return false;
    }
    return true;
}

std::string capitalize(const std::string &word)
{
    std::string result = word;
    if (!result.empty())
        result[0] = static_cast<char>(std::toupper(static_cast<unsigned char>(result[0])));
    return result;
}

void appendNumberVariants(const std::string &digits, std::vector<std::string> &variants, size_t limit)
{
    std::vector<size_t> eightPositions;
    for (size_t i = 0; i < digits.size(); ++i) {
        if (digits[i] == '8')
            eightPositions.push_back(i);
    }
    for (size_t zeroCount = eightPositions.size(); zeroCount > 0 && variants.size() < limit; --zeroCount) {
        std::vector<size_t> zeroPositions(zeroCount);
        std::iota(zeroPositions.begin(), zeroPositions.end(), 0);
        while (variants.size() < limit) {
            std::string variant = digits;
            for (size_t position : zeroPositions)
                variant[eightPositions[position]] = '0';
            variants.push_back(std::move(variant));

            size_t i = zeroCount;
            while (i > 0 && zeroPositions[i - 1] == eightPositions.size() - zeroCount + i - 1)
                --i;
            if (i == 0)
                break;
            ++zeroPositions[i - 1];
            for (size_t j = i; j < zeroCount; ++j)
                zeroPositions[j] = zeroPositions[j - 1] + 1;
        }
    }
}

void addWord(std::vector<Suggestion> &suggestions, const std::string &word, SuggestionKind kind, bool sentenceStart, size_t limit)
{
    if (suggestions.size() >= limit)
        return;
    if (sentenceStart && word != "I") {
        const std::string capitalized = capitalize(word);
        if (capitalized != word && suggestions.size() < limit)
            suggestions.push_back({capitalized, kind});
    }
    if (suggestions.size() < limit)
        suggestions.push_back({word, kind});
}

bool prefixEntry(const std::string &prefix, const PrefixEntry *&entry)
{
    size_t low = 0;
    size_t high = kPrefixEntryCount;
    while (low < high) {
        size_t middle = low + (high - low) / 2;
        const char *key = reinterpret_cast<const char *>(kPrefixBlob + kPrefixEntries[middle].keyOffset);
        const int compare = prefix.compare(key);
        if (compare > 0)
            low = middle + 1;
        else
            high = middle;
    }
    if (low < kPrefixEntryCount) {
        const char *key = reinterpret_cast<const char *>(kPrefixBlob + kPrefixEntries[low].keyOffset);
        if (prefix == key) {
            entry = &kPrefixEntries[low];
            return true;
        }
    }
    return false;
}

} // namespace

T9Engine::T9Engine(const T9UserDict *userDict, size_t maxWordSuggestions)
    : userDict(userDict), maxWordSuggestions(std::min<size_t>(maxWordSuggestions, DictionaryData::kPrefixTopCount))
{
}

std::vector<Suggestion> T9Engine::suggest(const std::string &digits, Context context) const
{
    std::vector<Suggestion> result;
    result.reserve(maxWordSuggestions * 2 + 3);
    result.push_back({digits, SuggestionKind::DIGITS});

    const bool validDigits = std::all_of(digits.begin(), digits.end(), [](char digit) { return digit >= '1' && digit <= '9'; });
    const bool containsEight = digits.find('8') != std::string::npos;
    if (!digits.empty() && validDigits && containsEight) {
        std::vector<std::string> variants;
        variants.reserve(8);
        appendNumberVariants(digits, variants, 8);
        for (const std::string &number : variants)
            result.push_back({number, SuggestionKind::NUMBER});
    } else if (!digits.empty() && validDigits) {
        size_t wordCount = 0;
        if (userDict != nullptr) {
            for (const std::string &word : userDict->exactMatches(digits)) {
                if (wordCount >= maxWordSuggestions)
                    break;
                addWord(result, word, SuggestionKind::USER, context.sentenceStart, maxWordSuggestions * 2 + 1);
                ++wordCount;
            }
        }

        const size_t exactStart = lowerBoundCode(digits);
        for (size_t index = exactStart; index < kWordCount && codeAt(index) == digits; ++index) {
            if (wordCount < maxWordSuggestions) {
                addWord(result, wordAtOffset(wordOffsetAt(index)), SuggestionKind::WORD, context.sentenceStart,
                        maxWordSuggestions * 2 + 1);
                ++wordCount;
            } else {
                break;
            }
        }

        if (wordCount < maxWordSuggestions) {
            const PrefixEntry *entry = nullptr;
            if (prefixEntry(digits, entry)) {
                for (uint8_t i = 0; i < entry->count && wordCount < maxWordSuggestions; ++i) {
                    const uint32_t offset = readOffset(kPrefixWordRefs + (entry->firstRef + i) * 3);
                    addWord(result, wordAtOffset(offset), SuggestionKind::COMPLETION, context.sentenceStart,
                            maxWordSuggestions * 2 + 1);
                    ++wordCount;
                }
            } else {
                std::vector<std::pair<uint16_t, uint32_t>> best;
                const size_t start = lowerBoundCode(digits);
                for (size_t index = start; index < kWordCount; ++index) {
                    const std::string code = codeAt(index);
                    if (!startsWith(code, digits))
                        break;
                    if (code.size() <= digits.size())
                        continue;
                    const std::pair<uint16_t, uint32_t> candidate{kWordRanks[index], wordOffsetAt(index)};
                    auto position = std::lower_bound(best.begin(), best.end(), candidate);
                    if (position != best.end() || best.size() < maxWordSuggestions) {
                        best.insert(position, candidate);
                        if (best.size() > maxWordSuggestions)
                            best.pop_back();
                    }
                }
                for (const auto &candidate : best) {
                    if (wordCount >= maxWordSuggestions)
                        break;
                    addWord(result, wordAtOffset(candidate.second), SuggestionKind::COMPLETION, context.sentenceStart,
                            maxWordSuggestions * 2 + 1);
                    ++wordCount;
                }
            }
        }

        if (userDict != nullptr && wordCount < maxWordSuggestions) {
            for (const std::string &word : userDict->prefixMatches(digits, maxWordSuggestions - wordCount)) {
                addWord(result, word, SuggestionKind::USER, context.sentenceStart, maxWordSuggestions * 2 + 1);
                ++wordCount;
            }
        }
    }

    result.push_back({"del", SuggestionKind::DEL});
    result.push_back({"exit", SuggestionKind::EXIT});
    return result;
}

bool T9Engine::isDictionaryWord(const std::string &word)
{
    const std::string code = codeForWord(word);
    if (code.empty())
        return false;
    size_t index = lowerBoundCode(code);
    while (index < kWordCount && codeAt(index) == code) {
        if (equalsIgnoreCase(word, wordAtOffset(wordOffsetAt(index))))
            return true;
        ++index;
    }
    return false;
}

} // namespace NicheGraphics::TessaUI::T9
