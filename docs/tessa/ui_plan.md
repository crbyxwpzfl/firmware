# TESSA e-paper UI – implementation plan

Based on the UI concept in [ui_concept.md](ui_concept.md), the sketches in [concept_fotos/](concept_fotos/) and the Q&A from 2026-12-17.
Hardware facts are in [README.md](README.md) and [pin_plan.md](pin_plan.md); the verified input/display reference code is [reference/input_test_main.cpp](reference/input_test_main.cpp).

## 1. Decisions

| Topic | Decision |
|-------|----------|
| Framework | **Standalone NicheGraphics UI** ("TessaUI"). It reuses the async e-ink driver `Drivers::HINK_E042A87`, the Win1252 fonts and `CannedMessageStore`. It does not use InkHUD or the classic `Screen`. |
| On-device settings | None for now. Configure via the phone app or web UI (BLE/serial). |
| Orientation | Landscape, 400 × 300 |
| Channels / DMs | Channels only, cycled left/right. DMs are ignored by the UI (they still reach the phone). |
| Sender in bubble | Long name + short name, e.g. **Alice (ALC1)** |
| Own messages | Same bubble style as the others, with own name as sender. Each has an **ACK marker** (pending / acked / relayed / failed). |
| Message on another channel | Unread marker in the info bubble + short buzz, no auto-switch |
| History | Kept in RAM, last N per channel saved to flash |
| Power | Slide switch only. **No shutdown hook**, so persistence must be write-on-change (debounced). |
| Grayscale | Dithered/hatched pseudo-gray, which works with fast refresh |
| Arrow keys | Keypad 2▲ 4◀ 6▶ 8▼. Key 5● = select, only in the basic letter picker, never in T9. |
| Basic picker entries | A–Z, a–z, space, 0–9, `. , ? !`, `del` (last character), `exit` (leave the text field) |
| Capitalisation | Both cases selectable in lists |
| T9 language | English. Exact-length matches first, then longer completions. Learns new words. |
| T9 key 8/0 | As in the concept (see §6.5) |
| Send with a pending T9 word | Commit the highlighted suggestion, then send |
| **Milestone 1 scope** | Main screen (bubbles, input field, info bubble, channel cycling) + basic scroll-wheel input |

### Assumptions (my choices, easy to change)
- Newest message is at the bottom. Opening a channel shows the newest. One wheel detent scrolls one bubble.
- After sending, focus returns to the message container, scrolled to the newest message.
- `exit` keeps the draft text in the input field.
- The encoder long-press and the Button 2 long-press are reserved (unused).
- Text limit: 200 bytes of UTF-8 (`DATA_PAYLOAD_LEN` = 233, minus a margin for the bell character and umlauts).
- RAM keeps 30 messages per channel; flash keeps the last 15 per channel.

## 2. Architecture

```
main.cpp ──setupNicheGraphics()──► variants/esp32s3/rak3312_tessa/nicheGraphics.h ──► TessaUI::begin()

            ┌───────────── TessaUI (singleton) ──────────────┐
 inputs ──► │ TessaInput ─events─► Controller (state machine) │
            │                         │ mutates                 │
 mesh  ──►  │ TessaMeshModule ──► ChatStore / Status          │
            │                         │ marks dirty             │
            │ RefreshScheduler ◄──────┘                         │
            │   └─► Canvas (400×300 1-bpp, GFX_Root) ──► TessaDisplay (HINK_E042A87 subclass)
            └─────────────────────────────────────────────────┘
```

- **Everything runs as cooperative `concurrency::OSThread`s on the Meshtastic main loop**, and nothing may block. The display is already async: the driver polls BUSY. The RAK14004 read is split into "write 0x01" → return 20 ms → "read 4 bytes".
- Hardware-independent logic goes in its own classes (Controller, T9 engine, text wrap, UTF-8→Win1252, 8/0 variants), so it can be **unit-tested on the host** with `pio test -e native`. Follow the pattern of `test/test_utf8`.
- Rebasing onto upstream stays easy because the code is isolated: new code lives in `src/graphics/niche/TessaUI/` and `variants/esp32s3/rak3312_tessa/`, with only minimal edits to shared files.

### 2.1 Build environment
New variant folder `variants/esp32s3/rak3312_tessa/` (copied from `rak3312/`). Move `[env:rak3312_tessa]` there:
- `build_flags`: `${esp32s3_base.build_flags}`, `-D RAK3312 -D TESSA -I variants/esp32s3/rak3312_tessa`, the existing `-D PERIPHERAL_WARMUP_MS=3000 -D BUZZER_MIN_FREQ_HZ=2000`, plus
  `-D MESHTASTIC_INCLUDE_NICHE_GRAPHICS -D MESHTASTIC_EXCLUDE_SCREEN -D MESHTASTIC_EXCLUDE_INPUTBROKER -D HAS_BUTTON=0`. Do **not** define `MESHTASTIC_INCLUDE_INKHUD`; InkHUD sources are `#ifdef`'d out.
- `build_src_filter`: base + `+<graphics/niche/>`. `lib_deps`: GFX_Root **first** (same as `[inkhud]`).
- `variant.h`: `PIN_EINK_SCLK 13 / MOSI 11 / CS 12 / DC 10 / RES 41 / BUSY 42`, `TESSA_ENC_A 17 / ENC_B 18 / ENC_SW 38`,
  `BUTTON_PIN 2` + `BUTTON_NEED_PULLUP` (deep-sleep wake config only, since `HAS_BUTTON=0`), `TESSA_KEYPAD_ADDR 0x5F`.
  **Do not** define `I2C_SDA1/SCL1` (pitfall 5). Display on **`SPIClass(HSPI)`** (pitfalls 3/4).

### 2.2 Source layout (`src/graphics/niche/TessaUI/`)
| File | Purpose |
|------|---------|
| `TessaUI.{h,cpp}` | Singleton: creates and wires the components. Called from `nicheGraphics.h`. |
| `Input/TessaInput.{h,cpp}` | Encoder ISR (quadrature table, **4 steps per detent**), encoder SW and Button 2 debounce + long-press, non-blocking RAK14004 poll with edge and hold detection. Events go into a ring buffer. |
| `Input/Keymap.h` | Physical K-number → logical key 1–9, the T9 letter map, and arrow roles |
| `Display/TessaDisplay.{h,cpp}` | `HINK_E042A87` subclass: higher SPI clock, keep-awake between bursts, tuned FAST polling (§5) |
| `Display/Canvas.{h,cpp}` | 400×300 1-bpp framebuffer (15 KB) on top of `GFX_Root` (`GFX`). Also `fillDither()`, rounded boxes, bold text. |
| `Display/RefreshScheduler.{h,cpp}` | Dirty flag, event coalescing, FAST/FULL policy, frame-diff skip |
| `Model/ChatStore.{h,cpp}` | Per-channel deques of `{packetId, sender, ts, text, ackStatus, isOwn}`, unread counters, debounced LittleFS save/load |
| `Model/TessaMeshModule.{h,cpp}` | `SinglePortModule(TEXT_MESSAGE_APP)` for incoming channel broadcasts, plus ROUTING_APP handling for ACKs (same pattern as `CannedMessageModule.cpp` around line 2170). Also `sendText()` (same as `InkHUD::MenuApplet::sendText`). |
| `Model/Status.{h,cpp}` | Battery %, GPS lock, channel list (`channels.getByIndex/getName`, skip DISABLED), observers that trigger redraw on change |
| `UI/Layout.h` | All rectangles and constants |
| `UI/MessageList`, `UI/InputField`, `UI/InfoBubble`, `UI/SelectionOverlay` | Widgets that draw into the Canvas |
| `Controller/Controller.{h,cpp}` | Focus and overlay state machine (§4) |
| `Text/TextUtil.{h,cpp}` | Word wrap with font metrics, UTF-8 → Win1252 (port from InkHUD `AppletFont`), byte-length checks |
| `Text/T9Engine.{h,cpp}`, `Text/UserDict.{h,cpp}`, `Text/t9_dict.h` (generated) | T9 (§6) |

Fonts: `FREESANS_9PT_WIN1252` (body), `FREESANS_6PT_WIN1252` (info bubble, secondary). Generate a **bold 9pt Win1252** font (`FreeSansBold9pt_Win1252.h`) for sender names, the same way as the existing `src/graphics/niche/Fonts`. Fall back to faux bold (text drawn twice, offset by 1 px).

## 3. Screen layout (landscape 400 × 300, starting values, tune on the device)

```
┌──────────────────────────────────────────────────┐ y=3
│ ╭────────────────────────────────────────────╮ ▲ │
│ │ **Alice (ALC1)**                         ✓ │ █ │  message container
│ │ message text, word-wrapped …               │ ░ │  x=3 w=394 h=246
│ ╰────────────────────────────────────────────╯ ░ │  scrollbar: dithered track, black thumb
│ ╭────────────────────────────────────────────╮ ░ │
│ │ **Bob (BOB)** …                            │ ▼ │
└──────────────────────────────────────────────────┘ y=249
┌──────────────────────────────────────┐┌──────────┐ y=253
│ draft text…|                          ││ 87%      │  input x=3 w=300 h=44
│                                       ││ GPS FIX  │  info  x=307 w=90 h=44 (6pt, 3 lines)
└──────────────────────────────────────┘└ ch: Main•┘ y=297   • = unread on another channel
```
- Focused container: **3 px border**, otherwise 1 px. Containers and bubbles use rounded corners.
- Secondary elements use dithered gray: scrollbar track, info bubble background (25 %), and the ACK marker for "pending".
- Selection overlay, as in the sketches: anchored bottom-left. It covers the input field and grows upwards. It has a framed list (about 7 visible rows), a rounded frame on the highlighted item, its own scrollbar, and the current pending input on its bottom line. The list wraps around.
- If `config.lora.region == UNSET`, show a banner in the message container: "Set LoRa region in the Meshtastic app".

## 4. Interaction (state machine)

States: `BROWSE` (messages focused) · `INPUT` (input focused, no overlay) · `PICK_LETTER` · `CANNED` · `SPECIAL` · `T9`.
Key names: **W±** wheel, **WP** wheel press, **B2** Button 2, **K1–K9** keypad.

| State | W± | WP | B2 | K2▲ / K8▼ | K4◀ / K6▶ | K5● | other K (T9 era) |
|-------|----|----|----|-----------|-----------|-----|------------------|
| BROWSE | scroll messages | – | → INPUT; M1–M3: plain focus, from M4: opens CANNED | – / → INPUT | prev/next channel (clears its unread) | – | – |
| INPUT (pre-T9) | → PICK_LETTER (moved by W±) | → PICK_LETTER (from M5: → SPECIAL if draft is empty) | send if draft is non-empty, else CANNED (M4) | → BROWSE / – | – | – | – |
| INPUT (T9 era) | → PICK_LETTER | → SPECIAL if nothing pending | send / CANNED | **digits, not arrows** | digits | digit | start T9 |
| PICK_LETTER | move highlight | apply (letter → append; `del` → remove last char; `exit` → BROWSE, draft kept) | send → BROWSE | pre-T9: close overlay + move focus | – | = WP | T9 era: close picker, start T9 |
| CANNED | move | put message into the field (replaces draft) → INPUT | – (send happens on the next B2 in INPUT) | – | – | – | – |
| SPECIAL | move | insert char → INPUT (`del` = delete last word/char, `exit`) | send | – | – | – | – |
| T9 | move suggestion | commit highlighted (+ space) → INPUT | commit highlighted, then send | digits | digits | digit | append digit |

After a send: clear the draft, append the message as own with ACK pending, then → `BROWSE` at the newest message.

## 5. Display refresh and responsiveness

1. **Coalescing:** inputs only change state and set `dirty`. The scheduler renders the full frame as soon as the panel is not busy. Events that arrive during a refresh are folded into the next frame, so 5 fast wheel clicks cost one extra refresh, not 5.
2. **Frame diff:** if the new frame equals the last one (`memcmp` on 15 KB), skip the update, for example when the battery % has not changed.
3. **Driver tuning** (in a `TessaDisplay` subclass, minimal patches to `SSD16XX` only if hooks are missing):
   - SPI clock 4 MHz → **16–20 MHz**. The SSD1683 allows 20 MHz for writes. That's 15 KB per buffer, written up to 3× per update.
   - **Keep-awake:** `SSD16XX::update()` currently does a hardware `reset()`, and `finalizeUpdate()` re-writes both RAMs and enters deep sleep every time. Within a burst (until about 10 s idle), skip the reset and deep sleep, and only write the old RAM.
   - Measure FAST/FULL times, then set `beginPolling(interval, expectedDuration)` to the measured values. The current default of "at least 1000 ms" caps responsiveness.
   - Compare with GxEPD2's GDEY042T81 partial sequence from `input_test`. If that one is faster, use its `0x22` update sequence.
4. **Ghosting policy:** FULL after about 20 FAST refreshes, or after 60 s idle with ≥ 5 FAST since the last FULL, and at boot.
5. Optional later: windowed partial refresh (RAM window 0x44/0x45/0x4E/0x4F) or a custom fast LUT, but only if the measurements show a real gain.

## 6. T9 design (milestones M6a/M6b)

1. **Keymap** (printed caps): 1 ABC · 2 DEF · 3 GHI · 4 JKL · 5 MNO · 6 PQRS · 7 TUV · 8 (8/0, no letters) · 9 WXYZ.
2. **Dictionary generator** `tools/tessa/gen_t9_dict.py`: takes the top ~15k English words from **wordfreq 3.1.1** (`pip install -r tools/tessa/requirements.txt`). wordfreq's code is Apache-2.0 and its data is CC BY-SA 4.0, which is one-way compatible with GPL-3.0; attribution goes in `tools/tessa/T9_DICT_LICENSE.md`. It keeps words matching `^[a-z']+$` and ignores apostrophes for the digit code (`dont` → don't). It computes the digit code with the custom keymap, sorts by (code, frequency rank) and emits a committed `t9_dict.h`: a packed word blob plus a compact index, stored in flash with no RAM copy.
   - Exact matches come from a binary search on the code. Completions come from the contiguous range of codes with that prefix, top K by rank.
   - **Size budget:** about 300 KB is free in the app slot (0x250000; current build 2.11 MB). Excluding the classic Screen should free more; measure in M0. If it doesn't fit, flash a raw blob at 0x400000 (12 MB unused) via esptool-js and read it with `esp_flash_read`/mmap. That needs no clean install.
3. **Suggestion list:** `[typed digits]` (default) → exact matches → completions → user-dictionary hits (boosted) → `del` → `exit`.
   Case: dictionary words are lowercase. At the start of a message or after `.?!`, the top suggestion is offered capitalised and the lowercase form follows. Proper nouns stay as stored.
4. **Draft as tokens:** committed `Token{text, digits}`s plus at most one **active** token (pending digits, or a reopened word). `del` deletes the active token. If there is no active token, it deletes the last committed one. In both cases the token before it becomes active again: its suggestion overlay reopens with that word highlighted (concept: "the predictive suggestion overlay of the previous word opens again"). So repeated `del` clears the whole field. Tokens without a digit code (punctuation, picker text, canned messages) reopen with the list `[that text, del, exit]`. Committing re-adds the automatic space.
5. **8/0:** a digit sequence containing 8 cannot match words. Suggestions are the typed digits (default), then all 8→0 variants, ordered by number of zeros (descending) then lexically, capped at 8.
   Examples: `8` → **8**, 0 · `88` → **88**, 00, 08, 80 · `18` → **18**, 10.
6. **Learn words:** words entered with the basic picker that are not in the dictionary go to `/tessa/userdict.txt` in LittleFS (cap 500, LRU). They are loaded into PSRAM at boot and searched together with the main dictionary.

## 7. Milestones

| # | Content | Done when |
|---|---------|-----------|
| **M0** Bring-up | Variant/env, `TessaDisplay` on HSPI, Canvas, fonts, `TessaInput` with serial event log, **boot logo** (the 8 rounded squares from `boot_screen.png`, drawn procedurally), keypad K→key map check | Builds, image < 0x250000, LoRa/BLE app still work, every input logs the correct logical key, logo shows. FAST/FULL timings measured at 4 MHz and 20 MHz. |
| **M1** Main screen + basic input *(MVP)* | Layout, MessageList (live + own sent, RAM only), channel cycling, InfoBubble, focus borders, PICK_LETTER, send via B2 | You can read and send channel messages on the device alone |
| **M2** Chat completeness | Flash persistence (debounced 10 s after a change), ACK markers, unread marker + buzz (short, ≥ 2 kHz), dithered styling, region-unset banner | Survives a power-off via the slide switch. ACK states shown. |
| **M3** Responsiveness | §5 tuning, frame diff, ghosting policy | Wheel scrolling feels fluid, no lost inputs during refresh |
| **M4** Canned messages | B2 from BROWSE → CANNED (`NicheGraphics::CannedMessageStore`, which already handles the app's admin updates) | Canned message set in the app can be sent with 2 × B2 + WP |
| **M5** Special characters | SPECIAL overlay (`? ! @ # $ % & * ( ) - + = / : ; ' " _`) | – |
| **M6a** T9 engine | §6 as pure logic: generator + `t9_dict.h`, lookup, 8/0, token draft, user dictionary, host unit tests. Runs **in parallel** with M0/M1 (only new files). | Host tests green, dictionary size reported |
| **M6b** T9 integration | T9 state in the Controller and overlay (§4 T9 rows), learn words from the picker, user-dictionary persistence. **Needs M1 + M6a merged.** | Typing English sentences with keypad + wheel |
| **M7** Polish | Final logo art, spacing and fonts, optional timestamps, tuning of the scroll/overlay start positions | – |

## 8. Testing

- **Host (`pio test -e native`)**, new `test/test_tessa_*`: Controller transitions (table in §4), word wrap, UTF-8→Win1252, T9 lookup/ranking, 8/0 variants, token deletion. Keep these classes free of Arduino and Meshtastic globals.
- **Build:** `cd meshtastic-firmware && ../.pio-venv/bin/pio run -e rak3312_tessa`. Check that the size is below the 0x250000 app partition.
- **Hardware:** flash `firmware-*.bin` @ 0x10000 with esptool-js (settings kept). Run a checklist per milestone, with serial log at 115200.

## 9. Risks and mitigations

| Risk | Mitigation |
|------|------------|
| App partition headroom (~300 KB) | Screen/InputBroker excluded. Measure in M0. External T9 blob as fallback. |
| Blocking the main loop (keypad 20 ms, refresh) | State-machine I2C read, async driver polling |
| Power cut by the slide switch | Debounced write-on-change. LittleFS wear levelling; writes only happen per message. |
| FAST refresh slower than in `input_test` | §5.3: measure, tune the polling, or port the GxEPD2 sequence |
| Keypad rotation mapping | Verify in M0 with the event log (table below) |
| Dictionary license | wordfreq data is CC BY-SA 4.0 (one-way compatible with GPL-3.0); keep the attribution file |
| Meshtastic I2C scan still detects the RAK14004 (`kb_model`) | Harmless: kbI2cBase is excluded with InputBroker. Check in M0 that no other module polls 0x5F. |

## 10. Changes after the first hardware test (2026-12-17)

These override the earlier sections where they differ:
- **Basic POC dropped**: only the T9 firmware continues. The letter picker stays: turn the wheel in the empty text field, pick letters/symbols for one word, `space` ends the word. While picking, no prediction runs; any keypad key starts T9.
- **T9 default**: the most likely word is the default; it is shown inline in the text field at its final position and updates with every key. The typed digits are the entry directly above it. Without a word match, the digits are the default.
- **Overlay** (as in `concept_fotos/T9_text_input.png`): anchored at the active word and reaching down into the text field. Its bottom row is the active word in **bold** (T9: the most likely word; picker: the word so far + the highlighted character). Width follows the longest visible entry plus padding. The selection frame moves within the list; the list scrolls once the frame reaches the second-outermost row, so the outermost rows are only selectable at the list ends; scrolling past an end wraps.
- **Black and white only**: no dithering. Scrollbars are a 1 px line with a thick black thumb.
- **Fonts**: 6 pt everywhere (sender in faux bold), padding inside message bubbles.
- **Info box**: battery % and GPS only. The text field shows "send message to <channel>" while not active.
- **Refresh policy**: FULL only at boot, when entering/leaving the text field, on channel change and after sending (and after a failed update). No FAST counter or timer.
- **Idle/sleep**: the logo is shown after 1 min without input (the next input only wakes the UI) and before Meshtastic deep sleep.

### Keypad mapping (verified on hardware)
The RAK14009 is rotated 90° right in the case: physical layout `K9 K5 K1 / K10 K6 K2 / K11 K7 K3`. The first guess (90° left) was 180° off: 3 registered as 7, and ▲/▼ were swapped.

| Physical | K9 | K5 | K1 | K10 | K6 | K2 | K11 | K7 | K3 |
|----------|----|----|----|-----|----|----|-----|----|----|
| Logical key | 1 ABC | 2 DEF ▲ | 3 GHI | 4 JKL ◀ | 5 MNO ● | 6 PQRS ▶ | 7 TUV | 8 8/0 ▼ | 9 WXYZ |
