#pragma once

#ifdef MESHTASTIC_INCLUDE_NICHE_GRAPHICS
#include <GFX_Root.h>
#include <array>
#include <cstdint>
#include <string>

namespace TessaUI
{

class Canvas : public GFX_Root
{
  public:
    static constexpr int16_t Width = 400;
    static constexpr int16_t Height = 300;
    static constexpr size_t BufferSize = Width * Height / 8;
    static constexpr uint16_t Black = 0x0000;
    static constexpr uint16_t White = 0xFFFF;

    Canvas();
    void drawPixel(int16_t x, int16_t y, uint16_t color) override;
    void clear();
    void fillDither(int16_t x, int16_t y, int16_t w, int16_t h, uint8_t density);
    void text(int16_t x, int16_t baseline, const std::string &value, bool bold = false, bool small = false);
    void textWin1252(int16_t x, int16_t baseline, const std::string &value, bool bold = false, bool small = false);
    size_t measure(const std::string &value, bool small = false);
    size_t measureWin1252(const std::string &value, bool small = false);
    const uint8_t *data() const { return pixels.data(); }

  private:
    std::array<uint8_t, BufferSize> pixels{};
};

} // namespace TessaUI
#endif
