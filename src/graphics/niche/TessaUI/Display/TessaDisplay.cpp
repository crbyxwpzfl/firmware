#ifdef MESHTASTIC_INCLUDE_NICHE_GRAPHICS
#include "TessaDisplay.h"

#include "Throttle.h"
#include "variant.h"

namespace TessaUI
{

void TessaDisplay::begin(SPIClass *spi, uint8_t pinDc, uint8_t pinCs, uint8_t pinBusy, uint8_t pinReset)
{
    this->spi = spi;
    this->pin_dc = pinDc;
    this->pin_cs = pinCs;
    this->pin_busy = pinBusy;
    this->pin_rst = pinReset;
    this->spiSettings = SPISettings(TESSA_EPD_SPI_HZ, MSBFIRST, SPI_MODE0);
    spi->begin(PIN_EINK_SCLK, -1, PIN_EINK_MOSI, PIN_EINK_CS);

    pinMode(pinDc, OUTPUT);
    pinMode(pinCs, OUTPUT);
    pinMode(pinBusy, INPUT);
    digitalWrite(pinCs, HIGH);
    if (pinReset != 0xFF) {
        pinMode(pinReset, OUTPUT);
        digitalWrite(pinReset, LOW);
        initStage = InitStage::RESET_LOW;
        initStageAt = millis();
    } else {
        sendCommand(0x12);
        initStage = InitStage::SOFT_RESET;
        initStageAt = millis();
    }
}

bool TessaDisplay::ready()
{
    switch (initStage) {
    case InitStage::RESET_LOW:
        if (Throttle::isWithinTimespanMs(initStageAt, 10))
            return false;
        digitalWrite(pin_rst, HIGH);
        initStage = InitStage::RESET_HIGH;
        initStageAt = millis();
        return false;
    case InitStage::RESET_HIGH:
        if (Throttle::isWithinTimespanMs(initStageAt, 10))
            return false;
        sendCommand(0x12);
        initStage = InitStage::SOFT_RESET;
        initStageAt = millis();
        return false;
    case InitStage::SOFT_RESET:
        if (Throttle::isWithinTimespanMs(initStageAt, 10))
            return false;
        if (digitalRead(pin_busy) == HIGH) {
            if (Throttle::isWithinTimespanMs(initStageAt, 2000))
                return false;
            // Don't block the UI forever: the first update resets the panel again and reports a failure if it is still stuck
            LOG_WARN("[epd] BUSY still HIGH 2 s after reset, continuing");
        }
        initStage = InitStage::READY;
        return true;
    case InitStage::READY:
        // Not the BUSY pin: the panel sleeps between updates and then holds BUSY HIGH
        return !busy();
    }
    return false;
}

void TessaDisplay::update(uint8_t *imageData, UpdateTypes type)
{
    updateStartedAt = millis();
    updatePending = true;
    lastUpdateOk = false;
    HINK_E042A87::update(imageData, type);
}

bool TessaDisplay::takeFailure()
{
    if (!updatePending || busy())
        return false;
    updatePending = false;
    return !lastUpdateOk;
}

void TessaDisplay::detachFromUpdate()
{
    beginPolling(updateType == FAST ? 40 : 100, 0);
}

void TessaDisplay::finalizeUpdate()
{
    // Stock behaviour: sync the "old image" RAM for the next FAST update, then put the panel into deep sleep
    HINK_E042A87::finalizeUpdate();
    lastUpdateOk = true;
    LOG_INFO("[epd] %s refresh: %lu ms", updateType == FULL ? "FULL" : "FAST",
             static_cast<unsigned long>(millis() - updateStartedAt));
}

} // namespace TessaUI
#endif
