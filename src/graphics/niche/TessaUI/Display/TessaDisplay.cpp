#include "TessaDisplay.h"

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
        digitalWrite(pinReset, HIGH);
    }

    sendCommand(0x12);
    readyAt = millis() + 10;
}

bool TessaDisplay::ready() const
{
    return static_cast<int32_t>(millis() - readyAt) >= 0 && digitalRead(pin_busy) == LOW;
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
