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
        if (digitalRead(pin_busy) == HIGH)
            return false;
        initStage = InitStage::READY;
        return true;
    case InitStage::READY:
        return digitalRead(pin_busy) == LOW;
    }
    return false;
}

void TessaDisplay::update(uint8_t *imageData, UpdateTypes type)
{
    updateStartedAt = millis();
    HINK_E042A87::update(imageData, type);
}

void TessaDisplay::detachFromUpdate()
{
    beginPolling(updateType == FAST ? 40 : 100, 0);
}

void TessaDisplay::finalizeUpdate()
{
    if (updateType != FULL) {
        writeNewImage();
        writeOldImage();
        sendCommand(0x7F);
    }
    LOG_INFO("[epd] %s refresh: %lu ms", updateType == FULL ? "FULL" : "FAST",
             static_cast<unsigned long>(millis() - updateStartedAt));
}

} // namespace TessaUI
#endif
