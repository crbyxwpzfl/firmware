#ifndef Pins_Arduino_h
#define Pins_Arduino_h

#include "variant.h"
#include <stdint.h>

#define USB_VID 0x303a
#define USB_PID 0x1001

static const uint8_t SDA = 9;
static const uint8_t SCL = 40;
static const uint8_t SS = 12;
static const uint8_t MOSI = 11;
static const uint8_t MISO = 10;
static const uint8_t SCK = 13;

#define SPI_INTERFACES_COUNT 1
#define SPI_MOSI 11
#define SPI_SCK 13
#define SPI_MISO 10
#define SPI_CS 12
#define PIN_SERIAL1_RX 44
#define PIN_SERIAL1_TX 43
#define WIRE_INTERFACES_COUNT 1

#endif
