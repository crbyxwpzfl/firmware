#include "TextUtil.h"

#include <algorithm>
#include <cstdint>

namespace TessaUI
{

std::string utf8ToWin1252(const std::string &text)
{
    static constexpr uint16_t cp1252[32] = {0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
                                            0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008D, 0x017D, 0x008F,
                                            0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
                                            0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178};
    std::string result;
    for (size_t i = 0; i < text.size();) {
        const uint8_t lead = static_cast<uint8_t>(text[i]);
        uint32_t codepoint = lead;
        size_t length = 1;
        if (lead >= 0xC2 && lead <= 0xDF)
            length = 2;
        else if (lead >= 0xE0 && lead <= 0xEF)
            length = 3;
        else if (lead >= 0xF0 && lead <= 0xF4)
            length = 4;
        else if (lead >= 0x80)
            length = 0;

        if (!length || i + length > text.size()) {
            result.push_back('?');
            ++i;
            continue;
        }
        bool valid = true;
        if (length > 1) {
            codepoint = lead & (length == 2 ? 0x1F : length == 3 ? 0x0F : 0x07);
            for (size_t j = 1; j < length; ++j) {
                const uint8_t continuation = static_cast<uint8_t>(text[i + j]);
                if ((continuation & 0xC0) != 0x80) {
                    valid = false;
                    break;
                }
                codepoint = (codepoint << 6) | (continuation & 0x3F);
            }
            valid = valid && !((length == 2 && codepoint < 0x80) || (length == 3 && codepoint < 0x800) ||
                               (length == 4 && codepoint < 0x10000) || codepoint > 0x10FFFF ||
                               (codepoint >= 0xD800 && codepoint <= 0xDFFF));
        }
        if (!valid) {
            result.push_back('?');
            ++i;
            continue;
        }
        i += length;

        if (codepoint <= 0xFF) {
            result.push_back(static_cast<char>(codepoint));
        } else {
            bool found = false;
            for (size_t cp = 0; cp < 32; ++cp) {
                if (cp1252[cp] == codepoint) {
                    result.push_back(static_cast<char>(0x80 + cp));
                    found = true;
                    break;
                }
            }
            if (!found)
                result.push_back('?');
        }
    }
    return result;
}

size_t utf8SafePrefixLength(const std::string &text, size_t maxBytes)
{
    size_t length = std::min(text.size(), maxBytes);
    if (length < text.size())
        while (length > 0 && (static_cast<uint8_t>(text[length]) & 0xC0) == 0x80)
            --length;
    return length;
}

std::vector<std::string> wrapWords(const std::string &text, size_t maxWidth, size_t (*measure)(const std::string &, void *),
                                   void *context)
{
    std::vector<std::string> lines;
    std::string line, word;
    auto flushWord = [&]() {
        if (word.empty())
            return;
        const std::string candidate = line.empty() ? word : line + " " + word;
        if (!line.empty() && measure(candidate, context) > maxWidth) {
            lines.push_back(line);
            line = word;
        } else {
            line = candidate;
        }
        word.clear();
    };
    for (char c : text) {
        if (c == '\n') {
            flushWord();
            lines.push_back(line);
            line.clear();
        } else if (c == ' ' || c == '\t') {
            flushWord();
        } else {
            word.push_back(c);
            if (measure(word, context) > maxWidth && word.size() > 1) {
                const char last = word.back();
                word.pop_back();
                flushWord();
                word.assign(1, last);
            }
        }
    }
    flushWord();
    if (!line.empty() || lines.empty())
        lines.push_back(line);
    return lines;
}

} // namespace TessaUI
