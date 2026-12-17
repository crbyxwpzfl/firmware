#pragma once

#include <cstdint>

namespace TessaUI::Layout
{

struct Rect {
    int16_t x;
    int16_t y;
    int16_t width;
    int16_t height;
};

constexpr Rect Messages{3, 3, 394, 246};
constexpr Rect Input{3, 253, 300, 44};
constexpr Rect Info{307, 253, 90, 44};
constexpr Rect Scrollbar{382, 12, 8, 226};

} // namespace TessaUI::Layout
