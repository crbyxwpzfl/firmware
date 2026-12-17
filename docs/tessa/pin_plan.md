# TESSA pin plan – RAK19001 + RAK3312 + WeAct 4.2" e-paper

Verified against the module schematics (kept outside this repo, together with the solder guide and a pin-check script).

## 1. Findings that change the current Excel config

| # | Finding | Source |
|---|---------|--------|
| 1 | **GNSS RAK12501 must go in slot F, not D.** On RAK19001 slot D pins 1/24 are NC (no UART). UART1 (GPIO43/44) reaches **only slot F**; slots A/E carry UART0, which is NC on RAK3312. The Excel shows TXD1/RXD1 for slot D – wrong for RAK19001. | RAK19001 datasheet slot table + schematic |
| 2 | In slot F the GNSS **1PPS lands on IO6 (GPIO39)** = same net as RAK14004 **INT** (R9) → two outputs on one net. | RAK12501 sch (R32 0R), RAK14004 sch |
| 3 | RAK14004 links its ATmega UART to **TXD1/RXD1** (R5/R6 0R) = the GNSS UART. ATmega TX vs. L76K TX on GPIO44 → contention. Not shown in the Excel. | RAK14004 sch |
| 4 | RAK14004 **RESET is on IO4 (GPIO42)** (R4 0R, 10k pull-up on module). | RAK14004 sch |
| 5 | RAK3312 does **not** connect SW1 (base user button), TXD0/RXD0, LED3 (`IO8` pad) or IO7 (would be GPIO4 = LoRa antenna-switch power – never bridge R5 on the core). | RAK3312 sch (0R/NC) |
| 6 | Excel says TXD1=GPIO44/RXD1=GPIO43; schematic says **TXD1=GPIO43 (U0TXD), RXD1=GPIO44 (U0RXD)** – matches Meshtastic `GPS_TX_PIN 43 / GPS_RX_PIN 44`. | RAK3312 sch, Meshtastic variant.h |
| 7 | Meshtastic polls the RAK14004 over I2C (addr 0x5F); **INT, RESET and UART are not used**. | `kbI2cBase.cpp`, `ScanI2CTwoWire.cpp` |
| 8 | Base board has **4.7k pull-ups on I2C1 and I2C2** (to VDD). | RAK19001 sch R13–R16 |

## 2. Module/slot layout

| Slot | Module | Uses |
|------|--------|------|
| Core | RAK3312 | LoRa internal (GPIO3/5/6/7/8/47/48, GPIO4 ANT_SW) |
| IO slot 1 or 2 (identical) | RAK14004 + RAK14009 | I2C1 (GPIO9/40), 3V3_S |
| **A** | RAK18001 buzzer | IO1 = GPIO21 (default PWM2 → R6 330R) |
| **F** | RAK12501 GNSS | TXD1/RXD1 = GPIO43/44, 1PPS → IO6 = GPIO39, 3V3_S |
| B, C, D, E | empty | – |

Keep IO2 (GPIO14) = 3V3_S enable (powers GNSS **and** keypad). Never put the buzzer in slot B (its PWM would be IO2). GPIO1 = battery ADC (RAK19001 divider on ADC_VBAT).

> Mechanical: slot F is the double-size slot – check that the small RAK12501 screw hole lines up before final assembly.

## 3. Required board mod (RAK14004 only)

Remove four 0402 **0 Ω** links on the RAK14004: **R4** (RESET→IO4), **R5** (RX←TXD1), **R6** (TX→RXD1), **R9** (INT→IO6).
Result: keypad uses only I2C + 3V3_S + GND (all Meshtastic needs); frees GPIO42 and removes all conflicts. ATmega still runs (R3 10k pull-up on its RESET; power-cycled via 3V3_S).

Alternative to R9 only: remove **R32** on RAK12501 (drops 1PPS, unused by Meshtastic) – then GPIO39 becomes a spare too. Doing both gives one spare GPIO.

## 4. Solder wiring (all on RAK19001 headers)

J15 pin order: 1 ADC_VBAT, 2 AIN1, 3 BOOT0, 4 IO7, 5 SPI_CS, 6 SPI_CLK, 7 SPI_MISO, 8 SPI_MOSI, 9 IO1, 10 IO2, 11 IO3, 12 IO4, 13 TXD1, 14 RXD1, 15 I2C2_SDA, 16 I2C2_SCL, 17 IO5, 18 IO6, 19 GND, 20 GND.
J10: 3/4 GND, 5 3V3, 6 3V3_S.

| Function | Pad | ESP32-S3 | Notes |
|----------|-----|----------|-------|
| EPD SCL (SCK) | J15-6 SPI_CLK | GPIO13 | |
| EPD SDA (MOSI) | J15-8 SPI_MOSI | GPIO11 | |
| EPD CS | J15-5 SPI_CS | GPIO12 | |
| EPD D/C | J15-7 SPI_MISO | GPIO10 | display is write-only, MISO not needed |
| EPD RES | J15-11 IO3 | GPIO41 | |
| EPD BUSY | J15-12 IO4 | GPIO42 | input – **needs R4 removed** (BUSY would otherwise drive the ATmega RESET) |
| EPD VDD / GND | J10-5 3V3 / J10-3 GND | – | use always-on 3V3, not 3V3_S (avoids back-powering via IOs) |
| Encoder A | J15-15 I2C2_SDA | GPIO17 | 4.7k pull-up on base |
| Encoder B | J15-16 I2C2_SCL | GPIO18 | 4.7k pull-up on base |
| Encoder C (common) | J15-19 GND | – | |
| Button 1 (e.g. encoder push / select) | J15-17 IO5 | GPIO38 | to GND, internal pull-up |
| Button 2 = device/user button + **wake-up** | J15-2 AIN1 | GPIO2 | to GND; RTC GPIO → wakes from deep sleep (see below) |

WeAct 4.2" header P1 is a **2×4** 2.54 mm block: row 1 = pins 1 BUSY, 3 D/C, 5 SCL, 7 GND; row 2 = pins 2 RES, 4 CS, 6 SDA, 8 VDD (pin 1 = square pad). The single-row J2 (1.25 mm wafer) carries the same signals in order 1 BUSY … 8 VDD. Keep interface jumper on **SB1 = 4-line SPI**. Supply 3.3 V: SB4+SB5 (via LDO, ~0.1 V drop) works; **SB3 (LDO bypass, "3.3 only")** is cleaner when fed from 3V3.

None of the chosen GPIOs are ESP32-S3 strapping pins (0/3/45/46) or PSRAM/flash pins (26–37).

**Button wake-up:** Meshtastic wakes from deep sleep (shutdown / critical battery) only via ext1 (`ANY_LOW`) on the *device button* pin, and ext1 needs an RTC GPIO (ESP32-S3: GPIO0–21). That is why Button 2 sits on GPIO2 (AIN1, nothing else on that net on RAK3312/RAK19001) and BUSY moved to GPIO42. Meshtastic skips isolating the wake pin, but it only keeps the pull-up active during deep sleep if the variant defines `BUTTON_NEED_PULLUP` (see §6). Optional: add an external 100k pull-up GPIO2 → J10-5 3V3 so the line never floats. Button 1 (GPIO38, not RTC) and the encoder wake from light sleep only.

## 5. If you don't want to remove R4 (only R6 + R9)

GPIO42 is then tied to the ATmega RESET and unusable → display (4 + SPI) + encoder A/B + **one** button. Keep that button on **GPIO2** (wake-up) and move **EPD BUSY → J15-17 IO5 (GPIO38)**; the encoder push is lost. Second button options:
1. Use one of the 9 RAK14009 keys (no soldering).
2. Add it to the keypad matrix: key **K4 = PA_0 × PB_3** (K8 = PA_1 × PB_3). PA_0 = any K1/K2/K3 pad on RAK14009; PB_3 is not routed to RAK14009 – tap it at **R24** (net side) on RAK14004 or ATmega pin 26. Meshtastic decodes key = PA·4 + PB + 1 for PA/PB 0–3, so K4/K8 are reported.
   **Caveat:** stock Meshtastic treats every RAK14004 key N as "send canned message N" immediately – matrix keys are *not* navigation buttons without firmware changes. A dedicated GPIO is the better choice.

Not recommended: LED1/LED2 pads (GPIO46/45) drive DTC143Z transistor bases and are strapping pins; `IO8`/`SW1`/`IO7` pads are dead with RAK3312.

## 6. Firmware notes (Meshtastic)

- Stock `rak3312` variant has no e-paper → a custom variant is needed (e-ink pins as above: SCK 13, MOSI 11, CS 12, DC 10, RES 41, BUSY 42). Panel is **black/white only** (WeAct E042A87, SSD1683 400×300) → GxEPD2 `GxEPD2_420_GDEY042T81`. Display SPI must be a second SPI host (LoRa uses GPIO5/6/3).
- **Do not start the display on FSPI with MISO = -1**: the ESP32-S3 Arduino core then falls back to MISO = GPIO13 and switches it to INPUT – that is the display SCK, so no clock reaches the panel (BUSY never goes high, nothing refreshes). Use `SPIClass(HSPI)` (no default MISO on the S3), as in `epd_test/`.
- Do **not** define `I2C_SDA1/I2C_SCL1` (GPIO17/18 are the encoder).
- Wake button in the variant: `#define BUTTON_PIN 2` and `#define BUTTON_NEED_PULLUP` (keeps the internal pull-up on in run mode *and* deep sleep; without it the wake pin floats unless you fit the external pull-up). Leave Device → button GPIO at 0 (= use `BUTTON_PIN`) or set it to 2.
- Rotary encoder is a runtime setting: Canned Message → rotary encoder pin A 17, B 18, press 38.
- Buzzer (PWM): Device → **buzzer GPIO 21** (or `#define PIN_BUZZER 21` in the variant) **and** External Notification → enabled, use PWM = on, output buzzer = 21. In PWM mode the firmware plays on `device.buzzer_gpio`; `output_buzzer` only has to be non-zero to arm it.

## 7. Still to verify on hardware

- Button wake-up: shut down via long press, then press Button 2 (GPIO2) – the node must boot. Check the log for "No RTC-capable wake pin" (would mean the pin is wrong).
- Optional: if you want to keep R5/R6 fitted, check NMEA still arrives with the keypad plugged in (depends on unknown ATmega firmware).
- RAK14004 matrix extension (section 5.2) is based on schematics + Meshtastic decoding, untested.
