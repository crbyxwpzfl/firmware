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
    bool takeFailure(); // True once after an update that did not complete (BUSY timeout)

  protected:
    // Uses the stock SSD16XX reset() and wait(): every update starts with a hardware reset (about 25 ms, blocking),
    // which also recovers a panel that latched with BUSY stuck HIGH.
    void detachFromUpdate() override;
    void finalizeUpdate() override;

  private:
    enum class InitStage : uint8_t { RESET_LOW, RESET_HIGH, SOFT_RESET, READY };
    InitStage initStage = InitStage::RESET_LOW;
    uint32_t initStageAt = 0;
    uint32_t updateStartedAt = 0;
    bool updatePending = false;
    bool lastUpdateOk = false;
};

} // namespace TessaUI
#endif
