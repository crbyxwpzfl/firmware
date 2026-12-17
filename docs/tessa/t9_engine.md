# TESSA T9 engine (M6a)

The engine is standalone C++17 under `src/graphics/niche/TessaUI/Text/` and
does not depend on Arduino or Meshtastic headers. The controller and overlays
remain out of scope for M6a.

## M6b integration API

- `keyForChar(char)` maps letters to keypad digits. `codeForWord(string)` is
  case-insensitive, ignores apostrophes, and returns an empty code for other
  unsupported characters.
- Construct `T9Engine` with an optional `T9UserDict` and maximum word count
  (default 12). Call `suggest(digits, {draft.sentenceStart()})` after keypad
  input. The first entry is always the typed digits, followed by user exact
  hits, main-dictionary exact hits, completions, user prefix hits, `del`, and
  `exit`. Sentence-start capitalization adds a capitalized copy before the
  original word; dictionary `I` remains uppercase.
- `T9Draft::pressKey()` starts or extends the active digit token.
  `commit(suggestion)` commits the selection with an automatic trailing space.
  `insertRaw(text)` appends raw picker/special/canned text to the active raw
  token. `text()` and `utf8Bytes()` return the visible draft and its byte
  length; edits exceeding the configured limit (200 bytes by default) fail.
- `del(engine)` removes the active token, or the last committed token when
  there is no active token, then reopens the preceding token. Its result has
  the reopened digits, suggestion list, and highlighted index. Raw tokens
  reopen as `[text, del, exit]`. Repeated deletion clears the draft.
- `T9UserDict::learn(word)` validates and learns non-dictionary ASCII words;
  words are limited to 200 bytes to fit the line-based storage format. Call
  `save()` after learning when persistence is desired and `load()` at startup.
  `T9UserDictStorage` is the small load/save-lines interface. The ESP32
  adapter stores the list at `/tessa/userdict.txt` in LittleFS.

## Generated dictionary format

Regenerate with `python3 tools/tessa/gen_t9_dict.py`; `wordfreq==3.1.1` is
required unless `--words <ranked-list>` is used. `--out` selects an output
header and `--blocklist` selects the optional newline-delimited exclusion
list. The default source list contains 15,000 ranked entries; filtering and
deduplication leave **14,914 words** in the committed dictionary.

The generated `t9_dict.h` contains only `static const` arrays:

- NUL-terminated ASCII words in a blob ordered by T9 code, then frequency
  rank. Apostrophes are retained in the text but omitted from codes.
- A 16-bit original frequency rank per word, used to rank short-prefix
  completions.
- 24-bit word-blob offsets every 16 entries, supporting exact-code binary
  search and prefix-range scans without a per-word pointer table.
- For prefixes with more than 64 matching codes, a precomputed top-12 list of
  longer completions ordered by frequency rank. Smaller ranges are scanned
  and ranked at lookup time.

The generated arrays occupy **154,911 bytes** (word blob: 116,729 bytes),
within the 160 KB budget. The textual header is larger because it encodes
those bytes as C++ initializers; the runtime dictionary remains in flash.
`tools/tessa/T9_DICT_LICENSE.md` records the wordfreq and derived-data
attribution.

## Performance and validation

The focused host suite runs with:

```sh
pio test -e coverage -f test_tessa_t9
python3 -m unittest discover -s test/test_tessa_t9 -p 'test_*.py'
```

The native test includes a micro-benchmark of 1,000 `suggest("2")` calls and
the standalone benchmark prints elapsed host time:

```sh
g++ -std=c++17 -O2 tools/tessa/bench_t9.cpp -o /tmp/bench_t9
/tmp/bench_t9
```

Measured on the native host: **24,483 μs per 10,000 calls** (about 2.45 μs
per call with `-O2`). This is a host baseline, not an ESP32-S3 timing result.

## Deviations and open questions

- User-dictionary writes are explicit (`learn()` followed by `save()`), so
  M6b should decide when to persist picker-learned words and avoid excessive
  flash writes.
- User entries use the standard C++ allocator. Confirm that the Tessa build's
  allocator places the 500-entry user dictionary in PSRAM as intended.
- `insertRaw()` groups successive raw insertions into one active raw token;
  callers can insert an explicit space when separating picker text from a
  following T9 word. Recommitting a reopened raw token does not add an
  automatic space.
- No other behavior deviations from `ui_plan.md` §6 are intended. The
  measured host time is not a substitute for measuring the 240 MHz ESP32-S3;
  confirm the lookup target on-device during integration.
