#pragma once

#ifdef MESHTASTIC_INCLUDE_NICHE_GRAPHICS
#include "configuration.h"
#include "graphics/niche/Drivers/EInk/HINK_E042A87.h"

namespace TessaUI
{

class TessaDisplay : public NicheGraphics::Drivers::HINK_E042A87
{
  public:
    void begin(SPIClass *spi, uint8_t pinDc, uint8_t pinCs, uint8_t pinBusy, uint8_t pinReset = -1) override;
    bool ready();
    void update(uint8_t *imageData, UpdateTypes type) override;

  protected:
    void reset() override {}
    void wait(uint32_t timeout = 1000) override { (void)timeout; }
    void detachFromUpdate() override;
    void finalizeUpdate() override;

  private:
    enum class InitStage : uint8_t { RESET_LOW, RESET_HIGH, SOFT_RESET, READY };
    InitStage initStage = InitStage::RESET_LOW;
    uint32_t initStageAt = 0;
    uint32_t updateStartedAt = 0;
};

} // namespace TessaUI
#endif
