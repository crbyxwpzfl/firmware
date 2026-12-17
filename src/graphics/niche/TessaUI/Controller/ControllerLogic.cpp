#include "ControllerLogic.h"

namespace TessaUI
{

int logicalKeyForPhysical(int physicalKey)
{
    static constexpr int keys[3][3] = {{3, 7, 11}, {2, 6, 10}, {1, 5, 9}};
    static constexpr int logical[3][3] = {{1, 2, 3}, {4, 5, 6}, {7, 8, 9}};
    for (int row = 0; row < 3; ++row)
        for (int col = 0; col < 3; ++col)
            if (keys[row][col] == physicalKey)
                return logical[row][col];
    return 0;
}

std::string utf8ToWin1252(const std::string &text)
{
    static constexpr uint16_t cp1252[32] = {0x20AC, 0x0081, 0x201A, 0x0192, 0x201E, 0x2026, 0x2020, 0x2021,
                                            0x02C6, 0x2030, 0x0160, 0x2039, 0x0152, 0x008D, 0x017D, 0x008F,
                                            0x0090, 0x2018, 0x2019, 0x201C, 0x201D, 0x2022, 0x2013, 0x2014,
                                            0x02DC, 0x2122, 0x0161, 0x203A, 0x0153, 0x009D, 0x017E, 0x0178};
    std::string result;
    for (size_t i = 0; i < text.size();) {
        const uint8_t lead = static_cast<uint8_t>(text[i++]);
        uint32_t codepoint = lead;
        if ((lead & 0xE0) == 0xC0 && i < text.size()) {
            codepoint = ((lead & 0x1F) << 6) | (static_cast<uint8_t>(text[i++]) & 0x3F);
        } else if ((lead & 0xF0) == 0xE0 && i + 1 < text.size()) {
            codepoint = ((lead & 0x0F) << 12) | ((static_cast<uint8_t>(text[i]) & 0x3F) << 6) |
                        (static_cast<uint8_t>(text[i + 1]) & 0x3F);
            i += 2;
        } else if ((lead & 0xF8) == 0xF0 && i + 2 < text.size()) {
            i += 3;
            codepoint = '?';
        } else if (lead >= 0x80 && lead < 0xC0) {
            codepoint = '?';
        }
        if (codepoint < 0x80 || (codepoint >= 0xA0 && codepoint <= 0xFF)) {
            result.push_back(static_cast<char>(codepoint));
        } else if (codepoint >= 0x80 && codepoint <= 0x9F) {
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

std::vector<std::string> wrapWords(const std::string &text, size_t maxWidth,
                                   size_t (*measure)(const std::string &, void *), void *context)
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
