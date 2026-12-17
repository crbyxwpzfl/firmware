// TESSA input test on the 4.2" e-paper.
// Every input partially refreshes its own screen area; Button 2 additionally triggers a full refresh.
//   Encoder A/B  GPIO17/18 (J15-15/16)   Encoder SW GPIO38 (J15-17)   Button 2 GPIO2 (J15-2)
//   RAK14004 keypad: I2C 0x5F on GPIO9/40, powered from 3V3_S (enable GPIO14)
// All events are also logged on USB serial (115200).

#include <Arduino.h>
#include <SPI.h>
#include <Wire.h>
#include <GxEPD2_BW.h>
#include <Fonts/FreeSansBold9pt7b.h>
#include <Fonts/FreeSansBold12pt7b.h>
#include <Fonts/FreeSansBold18pt7b.h>
#include <Fonts/FreeSansBold24pt7b.h>

constexpr int EPD_SCK = 13, EPD_MOSI = 11, EPD_CS = 12, EPD_DC = 10, EPD_RST = 41, EPD_BUSY = 42;
constexpr int ENC_A = 17, ENC_B = 18, ENC_SW = 38, BTN2 = 2;
constexpr int I2C_SDA = 9, I2C_SCL = 40, PIN_3V3_S_EN = 14;
constexpr uint8_t KEYPAD_ADDR = 0x5F;

constexpr int STEPS_PER_DETENT = 4; // EC11: usually 4 quadrature steps per click; use 2 if one click counts double
// Keypad orientation in the case, in 90 degree steps counter-clockwise from the unrotated layout
// (K1 K2 K3 / K5 K6 K7 / K9 K10 K11 from top-left). TESSA: rotated 90 degrees left, FPC connector on the left.
constexpr int KEYPAD_ROTATION_CCW = 1;
constexpr uint32_t DEBOUNCE_MS = 25;
constexpr uint32_t KEYPAD_POLL_MS = 40;
constexpr uint32_t KEYPAD_RETRY_MS = 2000;
constexpr uint32_t KEYPAD_BOOT_MS = 3000; // the RAK14004 ATmega needs time after 3V3_S comes up

// HSPI: on FSPI, a missing MISO makes the Arduino core turn GPIO13 (our SCK) into an input.
SPIClass epdSpi(HSPI);
GxEPD2_BW<GxEPD2_420_GDEY042T81, GxEPD2_420_GDEY042T81::HEIGHT>
    display(GxEPD2_420_GDEY042T81(EPD_CS, EPD_DC, EPD_RST, EPD_BUSY));

// Screen layout (x and widths are multiples of 8 for partial windows)
struct Rect {
    int16_t x, y, w, h;
};
constexpr Rect R_TITLE{0, 0, 400, 30};
constexpr Rect R_ENC{0, 32, 200, 100};
constexpr Rect R_SW{0, 136, 200, 70};
constexpr Rect R_BTN2{0, 210, 200, 90};
constexpr Rect R_KEYS{200, 32, 200, 268};

// ---------------- inputs ----------------
volatile int32_t encRaw = 0;
volatile int8_t encLastDir = 0;
volatile uint8_t encState = 0;

void IRAM_ATTR encoderIsr()
{
    static const int8_t table[16] = {0, -1, 1, 0, 1, 0, 0, -1, -1, 0, 0, 1, 0, 1, -1, 0};
    uint8_t cur = (digitalRead(ENC_A) << 1) | digitalRead(ENC_B);
    int8_t d = table[(encState << 2) | cur];
    encState = cur;
    if (d) {
        encRaw += d;
        encLastDir = d;
    }
}

struct Button {
    explicit Button(int p) : pin(p) {}
    int pin;
    bool pressed = false;
    bool lastRead = false;
    uint32_t changedAt = 0;
    uint32_t count = 0;
    // Returns true when the debounced state changed.
    bool update()
    {
        bool now = digitalRead(pin) == LOW;
        uint32_t t = millis();
        if (now != lastRead) {
            lastRead = now;
            changedAt = t;
        }
        if (now != pressed && t - changedAt >= DEBOUNCE_MS) {
            pressed = now;
            if (pressed)
                count++;
            return true;
        }
        return false;
    }
};
Button encSw{ENC_SW};
Button btn2{BTN2};

bool keypadFound = false;
uint8_t keypadVersion = 0;
uint16_t keyBits = 0;
uint32_t keyCount[17] = {0};
int lastKey = 0;
uint32_t lastKeypadPoll = 0, lastKeypadProbe = 0;

// Display state (what is currently shown) vs. live state -> dirty flags
int32_t shownEnc = INT32_MIN;
bool dirtySw = true, dirtyKeys = true, fullRequested = false;
uint32_t fullCount = 0, lastFullMs = 0, partialCount = 0, lastPartialMs = 0;

static int32_t encDetents()
{
    int32_t r = encRaw;
    return r >= 0 ? r / STEPS_PER_DETENT : -((-r + STEPS_PER_DETENT - 1) / STEPS_PER_DETENT);
}

static bool keypadRead(uint8_t reg, uint8_t *buf, uint8_t len)
{
    Wire.beginTransmission(KEYPAD_ADDR);
    Wire.write(reg);
    if (Wire.endTransmission() != 0)
        return false;
    delay(20);
    if (Wire.requestFrom(KEYPAD_ADDR, len) != len)
        return false;
    for (uint8_t i = 0; i < len; i++)
        buf[i] = Wire.read();
    return true;
}

static void keypadProbe()
{
    lastKeypadProbe = millis();
    uint8_t v = 0;
    bool ok = keypadRead(0x04, &v, 1);
    bool found = ok && v == 0x02;
    if (found != keypadFound || v != keypadVersion) {
        keypadFound = found;
        keypadVersion = v;
        dirtyKeys = true;
        Serial.printf("[keypad] %s (reg 0x04 = 0x%02x)\n", found ? "RAK14004 found at 0x5F" : "not found", v);
    }
}

// Same decoding as Meshtastic: 4 bytes from register 0x01, bit b of byte a = key a*4 + b + 1.
static void keypadPoll()
{
    lastKeypadPoll = millis();
    uint8_t buf[4];
    if (!keypadRead(0x01, buf, 4)) {
        Serial.println("[keypad] read failed - lost?");
        keypadFound = false;
        dirtyKeys = true;
        return;
    }
    uint16_t bits = 0;
    for (int a = 0; a < 4; a++)
        for (int b = 0; b < 4; b++)
            if ((buf[a] >> b) & 1)
                bits |= 1u << (a * 4 + b);
    uint16_t newly = bits & ~keyBits;
    keyBits = bits;
    for (int i = 0; i < 16; i++) {
        if (newly & (1u << i)) {
            int key = i + 1;
            keyCount[key]++;
            lastKey = key;
            dirtyKeys = true;
            Serial.printf("[keypad] K%d pressed (x%lu)\n", key, (unsigned long)keyCount[key]);
        }
    }
}

// Called from the main loop and while the panel is busy refreshing, so no input is missed.
static void pollInputs()
{
    if (encSw.update()) {
        dirtySw = true;
        Serial.printf("[enc-sw] %s (x%lu)\n", encSw.pressed ? "pressed" : "released", (unsigned long)encSw.count);
    }
    if (btn2.update()) {
        if (btn2.pressed) {
            fullRequested = true;
            Serial.printf("[btn2] pressed (x%lu) -> full refresh\n", (unsigned long)btn2.count);
        }
    }
    uint32_t now = millis();
    if (keypadFound && now - lastKeypadPoll >= KEYPAD_POLL_MS)
        keypadPoll();
    else if (!keypadFound && now > KEYPAD_BOOT_MS && now - lastKeypadProbe >= KEYPAD_RETRY_MS)
        keypadProbe();
}

static void busyCallback(const void *) { pollInputs(); }

// ---------------- drawing ----------------
static void clearRect(const Rect &r) { display.fillRect(r.x, r.y, r.w, r.h, GxEPD_WHITE); }

static void frame(const Rect &r) { display.drawRect(r.x + 2, r.y + 2, r.w - 4, r.h - 4, GxEPD_BLACK); }

static void textAt(int16_t x, int16_t y, const GFXfont *f, const char *s, uint16_t color = GxEPD_BLACK)
{
    display.setFont(f);
    display.setTextColor(color);
    display.setCursor(x, y);
    display.print(s);
}

static void drawTitle()
{
    clearRect(R_TITLE);
    display.fillRect(R_TITLE.x, R_TITLE.y, R_TITLE.w, R_TITLE.h - 2, GxEPD_BLACK);
    textAt(8, 21, &FreeSansBold12pt7b, "TESSA input test", GxEPD_WHITE);
    char buf[32];
    snprintf(buf, sizeof(buf), "full #%lu", (unsigned long)fullCount);
    textAt(300, 20, &FreeSansBold9pt7b, buf, GxEPD_WHITE);
}

static void drawEncoder()
{
    const Rect &r = R_ENC;
    clearRect(r);
    frame(r);
    textAt(r.x + 10, r.y + 22, &FreeSansBold9pt7b, "ENCODER  A17/B18");
    char buf[32];
    int32_t det = encDetents();
    snprintf(buf, sizeof(buf), "%+ld", (long)det);
    textAt(r.x + 10, r.y + 66, &FreeSansBold24pt7b, buf);
    const char *dir = encLastDir > 0 ? ">>" : encLastDir < 0 ? "<<" : "--";
    textAt(r.x + 150, r.y + 62, &FreeSansBold18pt7b, dir);
    snprintf(buf, sizeof(buf), "raw %ld  A%d B%d", (long)encRaw, digitalRead(ENC_A), digitalRead(ENC_B));
    textAt(r.x + 10, r.y + 90, &FreeSansBold9pt7b, buf);
}

static void drawSwitch()
{
    const Rect &r = R_SW;
    clearRect(r);
    frame(r);
    textAt(r.x + 10, r.y + 22, &FreeSansBold9pt7b, "ENC SW  GPIO38");
    if (encSw.pressed) {
        display.fillRect(r.x + 8, r.y + 30, 132, 32, GxEPD_BLACK);
        textAt(r.x + 14, r.y + 55, &FreeSansBold12pt7b, "PRESSED", GxEPD_WHITE);
    } else {
        display.drawRect(r.x + 8, r.y + 30, 132, 32, GxEPD_BLACK);
        textAt(r.x + 14, r.y + 55, &FreeSansBold12pt7b, "released");
    }
    char buf[16];
    snprintf(buf, sizeof(buf), "x%lu", (unsigned long)encSw.count);
    textAt(r.x + 146, r.y + 53, &FreeSansBold9pt7b, buf);
}

static void drawButton2()
{
    const Rect &r = R_BTN2;
    clearRect(r);
    frame(r);
    textAt(r.x + 10, r.y + 22, &FreeSansBold9pt7b, "BUTTON 2  GPIO2");
    char buf[40];
    snprintf(buf, sizeof(buf), "presses: %lu", (unsigned long)btn2.count);
    textAt(r.x + 10, r.y + 48, &FreeSansBold12pt7b, buf);
    snprintf(buf, sizeof(buf), "F %lu / P %lu ms", (unsigned long)lastFullMs, (unsigned long)lastPartialMs);
    textAt(r.x + 10, r.y + 74, &FreeSansBold9pt7b, buf);
}

// Key number shown at screen cell (row, col) for the physically rotated keypad.
static int keyAtCell(int row, int col)
{
    // Undo each 90 degree CCW turn: the key now at (row, col) was at (col, 2 - row) before that turn.
    for (int i = 0; i < ((KEYPAD_ROTATION_CCW % 4) + 4) % 4; i++) {
        int r = col, c = 2 - row;
        row = r;
        col = c;
    }
    return row * 4 + col + 1; // RAK14009: PA_row x PB_col
}

static void drawKeys()
{
    const Rect &r = R_KEYS;
    clearRect(r);
    frame(r);
    textAt(r.x + 10, r.y + 22, &FreeSansBold9pt7b, "KEYPAD  I2C 0x5F");
    const int16_t cell = 56, gap = 4, gx = r.x + 12, gy = r.y + 32;
    for (int row = 0; row < 3; row++) {
        for (int col = 0; col < 3; col++) {
            int key = keyAtCell(row, col);
            int16_t x = gx + col * (cell + gap), y = gy + row * (cell + gap);
            bool last = key == lastKey;
            uint16_t fg = last ? GxEPD_WHITE : GxEPD_BLACK;
            if (last)
                display.fillRect(x, y, cell, cell, GxEPD_BLACK);
            else
                display.drawRect(x, y, cell, cell, GxEPD_BLACK);
            char buf[12];
            snprintf(buf, sizeof(buf), "K%d", key);
            textAt(x + 6, y + 24, &FreeSansBold12pt7b, buf, fg);
            snprintf(buf, sizeof(buf), "x%lu", (unsigned long)keyCount[key]);
            textAt(x + 4, y + 48, &FreeSansBold9pt7b, buf, fg);
        }
    }
    char buf[40];
    int16_t sy = gy + 3 * (cell + gap) + 18;
    if (lastKey && (lastKey % 4 == 0 || lastKey > 12))
        snprintf(buf, sizeof(buf), "last: K%d (not 3x3!)", lastKey);
    else if (lastKey)
        snprintf(buf, sizeof(buf), "last: K%d  x%lu", lastKey, (unsigned long)keyCount[lastKey]);
    else
        snprintf(buf, sizeof(buf), "last: -");
    textAt(r.x + 12, sy, &FreeSansBold9pt7b, buf);
    if (keypadFound)
        snprintf(buf, sizeof(buf), "RAK14004 OK (v%u)", keypadVersion);
    else
        snprintf(buf, sizeof(buf), millis() < KEYPAD_BOOT_MS ? "keypad booting..." : "keypad NOT FOUND");
    textAt(r.x + 12, sy + 22, &FreeSansBold9pt7b, buf);
}

static void drawAll()
{
    display.fillScreen(GxEPD_WHITE);
    drawTitle();
    drawEncoder();
    drawSwitch();
    drawButton2();
    drawKeys();
}

static void fullRefresh()
{
    fullCount++;
    uint32_t t0 = millis();
    display.setFullWindow();
    display.firstPage();
    do {
        drawAll();
    } while (display.nextPage());
    lastFullMs = millis() - t0;
    Serial.printf("[epd] full refresh #%lu: %lu ms\n", (unsigned long)fullCount, (unsigned long)lastFullMs);
}

static void partialRefresh(const Rect &r, void (*draw)(), const char *name)
{
    partialCount++;
    uint32_t t0 = millis();
    display.setPartialWindow(r.x, r.y, r.w, r.h);
    display.firstPage();
    do {
        draw();
    } while (display.nextPage());
    lastPartialMs = millis() - t0;
    Serial.printf("[epd] partial %s: %lu ms\n", name, (unsigned long)lastPartialMs);
}

// ---------------- main ----------------
void setup()
{
    Serial.begin(115200);
    uint32_t t0 = millis();
    while (!Serial && millis() - t0 < 2000)
        delay(10);
    Serial.println("\n=== TESSA input test ===");

    pinMode(PIN_3V3_S_EN, OUTPUT);
    digitalWrite(PIN_3V3_S_EN, HIGH);
    Wire.begin(I2C_SDA, I2C_SCL, 100000);

    pinMode(ENC_A, INPUT_PULLUP);
    pinMode(ENC_B, INPUT_PULLUP);
    pinMode(ENC_SW, INPUT_PULLUP);
    pinMode(BTN2, INPUT_PULLUP);
    encState = (digitalRead(ENC_A) << 1) | digitalRead(ENC_B);
    attachInterrupt(ENC_A, encoderIsr, CHANGE);
    attachInterrupt(ENC_B, encoderIsr, CHANGE);

    epdSpi.begin(EPD_SCK, -1, EPD_MOSI, -1);
    display.epd2.selectSPI(epdSpi, SPISettings(4000000, MSBFIRST, SPI_MODE0));
    display.init(0); // no GxEPD2 diagnostic output
    display.setRotation(0);
    display.epd2.setBusyCallback(busyCallback);

    shownEnc = encRaw;
    dirtySw = dirtyKeys = false;
    fullRefresh();
    Serial.println("[ready] turn/press the encoder, press keys; Button 2 = full refresh");
}

void loop()
{
    pollInputs();

    if (fullRequested) {
        fullRequested = false;
        // Show the incremented press counter in the same full refresh.
        shownEnc = encRaw;
        dirtySw = dirtyKeys = false;
        fullRefresh();
        return;
    }

    if (encRaw != shownEnc) {
        int32_t raw = encRaw;
        Serial.printf("[enc] raw %ld -> %+ld clicks (%s)\n", (long)raw, (long)encDetents(), encLastDir > 0 ? "CW" : "CCW");
        shownEnc = raw;
        partialRefresh(R_ENC, drawEncoder, "encoder");
    } else if (dirtySw) {
        dirtySw = false;
        partialRefresh(R_SW, drawSwitch, "enc-sw");
    } else if (dirtyKeys) {
        dirtyKeys = false;
        partialRefresh(R_KEYS, drawKeys, "keypad");
    } else {
        delay(5);
    }
}
