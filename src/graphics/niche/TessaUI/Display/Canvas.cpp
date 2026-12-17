#ifdef MESHTASTIC_INCLUDE_NICHE_GRAPHICS
#include "Canvas.h"

#include "../Text/TextUtil.h"
#include "graphics/niche/Fonts/FreeSans6pt_Win1252.h"
#include "graphics/niche/Fonts/FreeSans9pt_Win1252.h"

namespace TessaUI
{

Canvas::Canvas() : GFX_Root(Width, Height)
{
    clear();
}

void Canvas::drawPixel(int16_t x, int16_t y, uint16_t color)
{
    if (x < 0 || y < 0 || x >= Width || y >= Height)
        return;
    const size_t index = static_cast<size_t>(y) * (Width / 8) + x / 8;
    const uint8_t mask = static_cast<uint8_t>(0x80 >> (x & 7));
    if (color == White)
        pixels[index] |= mask;
    else
        pixels[index] &= static_cast<uint8_t>(~mask);
}

void Canvas::clear()
{
    pixels.fill(0xFF);
}

void Canvas::fillDither(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t density)
{
    for (int16_t py = y; py < y + h; ++py)
        for (int16_t px = x; px < x + w; ++px)
            if (((px + py) & 3) < density)
                drawPixel(px, py, Black);
}

void Canvas::text(int16_t x, int16_t baseline, const std::string &value, bool bold, bool small)
{
    textWin1252(x, baseline, utf8ToWin1252(value), bold, small);
}

void Canvas::textWin1252(int16_t x, int16_t baseline, const std::string &value, bool bold, bool small)
{
    setFont(small ? &FreeSans6pt_Win1252 : &FreeSans9pt_Win1252);
    setTextWrap(false);
    setTextColor(Black);
    setCursor(x, baseline);
    print(value.c_str());
    if (bold) {
        setCursor(x + 1, baseline);
        print(value.c_str());
    }
}

size_t Canvas::measure(const std::string &value, bool small)
{
    setFont(small ? &FreeSans6pt_Win1252 : &FreeSans9pt_Win1252);
    const std::string encoded = utf8ToWin1252(value);
    int16_t x = 0, y = 0;
    uint16_t width = 0, height = 0;
    getTextBounds(encoded.c_str(), 0, 0, &x, &y, &width, &height);
    return width;
}

size_t Canvas::measureWin1252(const std::string &value, bool small)
{
    setFont(small ? &FreeSans6pt_Win1252 : &FreeSans9pt_Win1252);
    int16_t x = 0, y = 0;
    uint16_t width = 0, height = 0;
    getTextBounds(value.c_str(), 0, 0, &x, &y, &width, &height);
    return width;
}

} // namespace TessaUI
#endif
