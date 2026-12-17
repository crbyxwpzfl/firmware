#pragma once

#include "configuration.h"
#include "graphics/niche/Drivers/EInk/HINK_E042A87.h"

namespace TessaUI
{

class TessaDisplay : public NicheGraphics::Drivers::HINK_E042A87
{
  public:
    void begin(SPIClass *spi, uint8_t pinDc, uint8_t pinCs, uint8_t pinBusy, uint8_t pinReset = -1) override;
    bool ready() const;
    void update(uint8_t *imageData, UpdateTypes type) override;

  protected:
    void reset() override {}
    void wait(uint32_t timeout = 1000) override { (void)timeout; }
    void detachFromUpdate() override;
    void finalizeUpdate() override;

  private:
    uint32_t readyAt = 0;
    uint32_t updateStartedAt = 0;
};

} // namespace TessaUI
