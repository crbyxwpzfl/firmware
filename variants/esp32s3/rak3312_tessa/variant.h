#pragma once

#define I2C_SDA 9
#define I2C_SCL 40

#define USE_SX1262

#define LORA_SCK 5
#define LORA_MISO 3
#define LORA_MOSI 6
#define LORA_CS 7
#define LORA_RESET 8
#define SX126X_CS LORA_CS
#define SX126X_DIO1 47
#define SX126X_BUSY 48
#define SX126X_RESET LORA_RESET
#define SX126X_DIO2_AS_RF_SWITCH
#define SX126X_DIO3_TCXO_VOLTAGE 1.8
#define SX126X_POWER_EN 4

#define LED_GREEN 46
#define LED_BLUE 45
#define PIN_LED1 LED_GREEN
#define LED_NOTIFICATION LED_BLUE
#define LED_POWER LED_GREEN
#define ledOff(pin) pinMode(pin, INPUT)
#define LED_STATE_ON 1

#define BATTERY_PIN 1
#define ADC_CHANNEL ADC1_GPIO1_CHANNEL
#define ADC_MULTIPLIER 1.667

#define PIN_POWER_EN PIN_3V3_EN
#define PIN_3V3_EN 14
#define HAS_GPS 1
#define GPS_TX_PIN 43
#define GPS_RX_PIN 44

#define PIN_EINK_SCLK 13
#define PIN_EINK_MOSI 11
#define PIN_EINK_CS 12
#define PIN_EINK_DC 10
#define PIN_EINK_RES 41
#define PIN_EINK_BUSY 42
#define TESSA_ENC_A 17
#define TESSA_ENC_B 18
#define TESSA_ENC_SW 38
#define BUTTON_PIN 2
#define BUTTON_NEED_PULLUP
#define TESSA_KEYPAD_ADDR 0x5F

#ifndef TESSA_EPD_SPI_HZ
#define TESSA_EPD_SPI_HZ 4000000
#endif
