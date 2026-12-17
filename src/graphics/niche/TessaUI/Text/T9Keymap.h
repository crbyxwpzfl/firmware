#pragma once

#include <cctype>
#include <string>

namespace NicheGraphics::TessaUI::T9
{

inline char keyForChar(char character)
{
    switch (static_cast<char>(std::tolower(static_cast<unsigned char>(character)))) {
    case 'a':
    case 'b':
    case 'c':
        return '1';
    case 'd':
    case 'e':
    case 'f':
        return '2';
    case 'g':
    case 'h':
    case 'i':
        return '3';
    case 'j':
    case 'k':
    case 'l':
        return '4';
    case 'm':
    case 'n':
    case 'o':
        return '5';
    case 'p':
    case 'q':
    case 'r':
    case 's':
        return '6';
    case 't':
    case 'u':
    case 'v':
        return '7';
    case 'w':
    case 'x':
    case 'y':
    case 'z':
        return '9';
    default:
        return '\0';
    }
}

inline std::string codeForWord(const std::string &word)
{
    std::string code;
    code.reserve(word.size());
    for (char character : word) {
        if (character == '\'')
            continue;
        const char key = keyForChar(character);
        if (key == '\0')
            return {};
        code.push_back(key);
    }
    return code;
}

} // namespace NicheGraphics::TessaUI::T9
