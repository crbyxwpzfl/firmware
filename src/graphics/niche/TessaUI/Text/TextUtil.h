#pragma once

#include <cstddef>
#include <string>
#include <vector>

namespace TessaUI
{

std::string utf8ToWin1252(const std::string &text);
size_t utf8SafePrefixLength(const std::string &text, size_t maxBytes);
std::vector<std::string> wrapWords(const std::string &text, size_t maxWidth, size_t (*measure)(const std::string &, void *),
                                   void *context);

} // namespace TessaUI
