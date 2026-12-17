# TESSA – Meshtastic e-paper communicator

A handheld Meshtastic node built from WisBlock modules, with a 4.2" e-paper display, a rotary encoder, two buttons and a 3×3 keypad.
All hardware is wired and tested. The current work is a custom e-paper UI. **Start with [ui_plan.md](ui_plan.md).**

| File | Contents |
|------|----------|
| [ui_plan.md](ui_plan.md) | **Implementation plan for the e-paper UI**: decisions, architecture, interaction table, milestones |
| [ui_concept.md](ui_concept.md) | The UI concept as written by the owner (raw spec) |
| [concept_fotos/](concept_fotos/) | UI sketches (main screen, basic input, T9 input, boot screen) and a render of the keypad caps |
| [pin_plan.md](pin_plan.md) | Hardware pin plan, checked against the schematics |
| [reference/input_test_main.cpp](reference/input_test_main.cpp) | Standalone Arduino/GxEPD2 test firmware, **verified on the hardware**: HSPI display setup, encoder ISR, buttons, RAK14004 protocol, keypad rotation |

## Hardware

| Part | Module | Where |
|------|--------|-------|
| Base board | [RAK19001](https://docs.rakwireless.com/product-categories/wisblock/rak19001/overview/) | – |
| MCU + LoRa | [RAK3312](https://docs.rakwireless.com/product-categories/wisblock/rak3312/overview/) (ESP32-S3, SX1262, 16 MB flash, 8 MB PSRAM) | CPU slot |
| GNSS | [RAK12501](https://docs.rakwireless.com/product-categories/wisblock/rak12501/overview/) (L76K) | **slot F** (UART1 only reaches slot F) |
| Buzzer | [RAK18001](https://docs.rakwireless.com/product-categories/wisblock/rak18001/overview/) | slot A |
| Keypad | [RAK14004](https://docs.rakwireless.com/product-categories/wisblock/rak14004/overview/) + [RAK14009](https://docs.rakwireless.com/product-categories/wisblock/rak14009/overview/) 3×3 | IO slot; **R4/R5/R6/R9 removed**. In the case the RAK14009 is **rotated 90° right**, so the physical layout is **K9 K5 K1 / K10 K6 K2 / K11 K7 K3** (verified on hardware with the UI POC; `KEYPAD_ROTATION_CCW = 3` in input_test) |
| Display | [WeAct 4.2" B/W e-paper](https://github.com/WeActStudio/WeActStudio.EpaperModule) (panel HINK-E042A87, SSD1683, 400×300) | wired to J15/J10 |
| Battery | 1S Li-ion, JST PH 2.0 | rechargeable connector, slide switch = on/off |

### Pin map (all verified on hardware)

| Function | ESP32-S3 GPIO | Pad | Notes |
|----------|---------------|-----|-------|
| EPD SCK / MOSI / CS / D/C | 13 / 11 / 12 / 10 | J15-6 / -8 / -5 / -7 | **must use HSPI** (see pitfalls) |
| EPD RES / BUSY | 41 / 42 | J15-11 / -12 | BUSY HIGH = busy, also HIGH while the panel sleeps |
| EPD VDD / GND | – | J10-5 3V3 / J10-3 | always-on 3V3 (not 3V3_S) |
| Encoder A / B | 17 / 18 | J15-15 / -16 | 4.7k pull-ups on base; C → GND |
| Encoder SW | 38 | J15-17 | to GND, internal pull-up; light-sleep wake only |
| Button 2 (user / wake) | 2 | J15-2 | to GND; RTC GPIO → deep-sleep wake (ext1) |
| Keypad I2C | 9 (SDA) / 40 (SCL) | I2C1 | addr **0x5F**, powered from 3V3_S |
| 3V3_S enable | 14 | IO2 | powers GNSS + keypad |
| GNSS UART TX / RX | 43 / 44 | TXD1 / RXD1 | 1PPS → GPIO39 |
| Buzzer (PWM) | 21 | IO1 | |
| Battery ADC | 1 | ADC_VBAT | divider 1M/1.5M (multiplier 1.667) |
| LoRa (internal) | 3/5/6/7/8/47/48, ant. switch power 4 | – | uses FSPI |

### Verified on hardware
Core and LoRa (EU_868) ✅ · GNSS detected ✅ (outdoor fix not tested yet) · buzzer ✅ · keypad ✅ (needs the warm-up fix) · encoder + SW + Button 2 ✅ · e-paper full and partial refresh ✅ · battery and charging ✅
Still to test, on the final firmware: deep-sleep wake via Button 2, and a GNSS fix outdoors.

## Firmware

### This fork
- Branch **`tessa`** of https://github.com/crbyxwpzfl/firmware, based on upstream **v2.7.26.54e0d8d**.
- PlatformIO env **`rak3312_tessa`** (currently in `variants/esp32s3/rak3312/platformio.ini`; the UI plan moves it to its own variant folder): stock `rak3312` + `-D PERIPHERAL_WARMUP_MS=3000` (keypad) + `-D BUZZER_MIN_FREQ_HZ=2000` (buzzer brownout fix, see `src/buzz/buzz.cpp`). **No display support yet.**
- Build: `pio run -e rak3312_tessa` → `.pio/build/rak3312_tessa/firmware-rak3312_tessa-<ver>.bin`. The app partition is **0x250000** bytes; the image must stay below that (current build ≈ 2.11 MB).
- Native unit tests: `pio test -e coverage` (see `.github/workflows/test_native.yml`).

### Flashing (owner's setup, browser only)
Flashed with **esptool-js** (https://espressif.github.io/esptool-js/) or https://flasher.meshtastic.org; serial log at 115200.

| Case | What to flash |
|------|---------------|
| App update (settings kept) | `firmware-*.bin` @ **0x10000** |
| Clean install | **Erase flash**, then `*.factory.bin` @ 0x0, `mt-esp32s3-ota.bin` @ 0x260000, `littlefs-*.bin` @ 0x300000 |

### Test firmwares (standalone PlatformIO/Arduino, GxEPD2, outside this repo)
- `epd_test`: full and partial refresh timings, BUSY/RES/SPI diagnostics.
- `input_test`: every input partially refreshes its own screen area. Source copied to [reference/input_test_main.cpp](reference/input_test_main.cpp) — **the verified reference** for HSPI setup, polling inputs inside the busy callback, the encoder ISR and the RAK14004 protocol.

## Pitfalls already solved (don't rediscover them)

1. **Settings lost after reboot / `File system is not mounted`**: an old partition table was left in flash. Erase the flash and do a clean install.
2. **Keypad not found at boot**: the ATmega on the RAK14004 boots too slowly for Meshtastic's I2C scan (scan at about 0.7 s, one rescan at about 2 s, then it gives up). Fixed with `PERIPHERAL_WARMUP_MS=3000`.
3. **E-paper does nothing (BUSY never goes HIGH)**: on **FSPI**, `SPI.begin(sck, -1, mosi, …)` makes the Arduino core fall back to **MISO = GPIO13** and switch it to INPUT, which kills SCK. **Use `SPIClass(HSPI)`**, which has no default MISO on the S3. LoRa uses FSPI anyway.
4. In the RAK3312 Meshtastic variant, `pins_arduino.h` sets the default SPI pins to MISO = 10 (our D/C) and SCK = 13. Don't use the default `SPI` object for the display.
5. Don't define `I2C_SDA1/I2C_SCL1`: GPIO17/18 are the encoder.
6. **RAK14004 protocol**: write register `0x01`, wait 20 ms, read 4 bytes; bit *b* of byte *a* = key `a*4+b+1`. RAK14009 3×3 = K1–K3 (PA_0), K5–K7 (PA_1), K9–K11 (PA_2); columns PB_0–2. Register `0x04` = version (`0x02`). Stock Meshtastic sends "canned message N" for key N.
7. Encoder: about 4 quadrature steps per click (`STEPS_PER_DETENT` in input_test).
8. Deep-sleep wake needs `BUTTON_PIN 2` + `BUTTON_NEED_PULLUP` in the variant. The stock RAK3312 variant has neither.
9. **Brownout reset when the buzzer sounds while LoRa is active**: the RAK18001's MLT-5020 is a 12 Ω magnetic transducer with 4 kHz resonance. At Meshtastic's 131–494 Hz system tones (and `NOTE_SILENT`, which was played as a 1 Hz tone) it draws about 250 mA from 3V3. Fixed in software with `BUZZER_MIN_FREQ_HZ=2000`: system tones are raised by whole octaves, pauses stay silent, and RTTTL ringtones are played in octave 7. The hardware option is not fitted yet: 220–470 µF low-ESR + 10 µF on J10-5/J10-3. In the UI, keep buzzer sounds short and high.
10. **Boot loop with `Checksum failure` right after `load:0x403cc700`**: the bootloader at 0x0 is damaged (wrong offset or an interrupted flash). Fix: BOOT0 (J15-3) to GND + RESET, then flash `*.factory.bin` @ 0x0 without erasing. The settings at 0x300000 survive.
11. The office network breaks large downloads (`SSL: RECORD_LAYER_FAILURE`). Switch network if PlatformIO package installs fail.
