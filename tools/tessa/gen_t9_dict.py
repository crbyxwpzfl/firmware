#!/usr/bin/env python3
"""Generate the compact, flash-resident TESSA T9 dictionary."""

import argparse
from collections import defaultdict
from pathlib import Path
import re

ROOT = Path(__file__).resolve().parents[2]
DEFAULT_OUT = ROOT / "src/graphics/niche/TessaUI/Text/t9_dict.h"
WORD_RE = re.compile(r"^[a-z']+$")
KEYS = {
    **dict.fromkeys("abc", "1"),
    **dict.fromkeys("def", "2"),
    **dict.fromkeys("ghi", "3"),
    **dict.fromkeys("jkl", "4"),
    **dict.fromkeys("mno", "5"),
    **dict.fromkeys("pqrs", "6"),
    **dict.fromkeys("tuv", "7"),
    **dict.fromkeys("wxyz", "9"),
}
CHECKPOINT_STRIDE = 16
PREFIX_SCAN_LIMIT = 64
PREFIX_TOP_COUNT = 12


def parse_args():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--count", type=int, default=15000, help="number of wordfreq entries to read")
    parser.add_argument("--words", type=Path, help="ranked word list, one word per line")
    parser.add_argument("--out", type=Path, default=DEFAULT_OUT, help="generated C++ header path")
    parser.add_argument(
        "--blocklist",
        type=Path,
        default=ROOT / "tools/tessa/t9_blocklist.txt",
        help="optional newline-delimited words to exclude",
    )
    return parser.parse_args()


def ranked_words(args):
    if args.words:
        try:
            lines = args.words.read_text(encoding="utf-8").splitlines()
        except OSError as error:
            raise SystemExit(f"cannot read ranked words {args.words}: {error}") from error
        return lines
    try:
        from wordfreq import top_n_list
    except ImportError as error:
        raise SystemExit("wordfreq==3.1.1 is required; install tools/tessa/requirements.txt") from error
    return top_n_list("en", args.count)


def read_blocklist(path):
    if not path.exists():
        return set()
    return {line.strip().lower() for line in path.read_text(encoding="utf-8").splitlines() if line.strip()}


def prepare_words(lines, blocklist):
    seen = set()
    words = []
    for rank, raw in enumerate(lines):
        word = raw.strip().lower()
        if not WORD_RE.fullmatch(word) or word in blocklist or word in seen:
            continue
        seen.add(word)
        words.append((word.upper() if word == "i" else word, rank, word))
    if not words:
        raise SystemExit("no valid words found")
    return words


def code_for_word(word):
    return "".join(KEYS[character] for character in word if character != "'")


def byte_array(name, values, width=16):
    lines = [f"static const uint8_t {name}[] = {{"]
    for start in range(0, len(values), width):
        row = values[start : start + width]
        lines.append("    " + ", ".join(f"0x{value:02x}" for value in row) + ",")
    lines.append("};")
    return "\n".join(lines)


def uint16_array(name, values, width=12):
    lines = [f"static const uint16_t {name}[] = {{"]
    for start in range(0, len(values), width):
        lines.append("    " + ", ".join(str(value) for value in values[start : start + width]) + ",")
    lines.append("};")
    return "\n".join(lines)


def generate(lines, blocklist):
    ranked = prepare_words(lines, blocklist)
    if len(ranked) > 0xFFFF or any(rank > 0xFFFF for _, rank, _ in ranked):
        raise SystemExit("word count and frequency ranks must fit in 16 bits")
    entries = sorted(
        ((code_for_word(word.lower()), rank, word) for word, rank, _ in ranked),
        key=lambda entry: (entry[0], entry[1]),
    )

    blob = bytearray()
    offsets = []
    ranks = []
    for _, rank, word in entries:
        offsets.append(len(blob))
        blob.extend(word.encode("ascii"))
        blob.append(0)
        ranks.append(rank)
    if len(blob) >= 1 << 24:
        raise SystemExit("word blob exceeds the 24-bit offset format")

    checkpoints = [offsets[index] for index in range(0, len(entries), CHECKPOINT_STRIDE)]
    prefixes = defaultdict(list)
    for index, (code, rank, _) in enumerate(entries):
        for length in range(1, len(code) + 1):
            prefixes[code[:length]].append((rank, index))

    prefix_blob = bytearray()
    prefix_rows = []
    prefix_refs = []
    for prefix in sorted(prefixes):
        candidates = [
            (rank, offsets[index])
            for rank, index in prefixes[prefix]
            if len(entries[index][0]) > len(prefix)
        ]
        if len(prefixes[prefix]) <= PREFIX_SCAN_LIMIT or not candidates:
            continue
        candidates.sort()
        key_offset = len(prefix_blob)
        prefix_blob.extend(prefix.encode("ascii"))
        prefix_blob.append(0)
        first_ref = len(prefix_refs)
        prefix_refs.extend(offset for _, offset in candidates[:PREFIX_TOP_COUNT])
        prefix_rows.append((key_offset, first_ref, min(len(candidates), PREFIX_TOP_COUNT)))
    if len(prefix_blob) > 0xFFFF or len(prefix_refs) > 0xFFFF:
        raise SystemExit("prefix index exceeds the 16-bit offset format")

    def offset_bytes(offset):
        return [offset & 0xFF, (offset >> 8) & 0xFF, (offset >> 16) & 0xFF]

    checkpoint_data = [byte for offset in checkpoints for byte in offset_bytes(offset)]
    prefix_ref_data = [byte for offset in prefix_refs for byte in offset_bytes(offset)]

    output = [
        "#pragma once",
        "",
        "#include <stdint.h>",
        "",
        "namespace NicheGraphics::TessaUI::T9::DictionaryData",
        "{",
        f"constexpr uint16_t kWordCount = {len(entries)};",
        f"constexpr uint8_t kCheckpointStride = {CHECKPOINT_STRIDE};",
        f"constexpr uint8_t kPrefixScanLimit = {PREFIX_SCAN_LIMIT};",
        f"constexpr uint8_t kPrefixTopCount = {PREFIX_TOP_COUNT};",
        "struct PrefixEntry",
        "{",
        "    uint16_t keyOffset;",
        "    uint16_t firstRef;",
        "    uint8_t count;",
        "};",
        "static_assert(sizeof(PrefixEntry) == 6, \"Unexpected prefix index padding\");",
        "",
        byte_array("kWordBlob", list(blob)),
        "",
        uint16_array("kWordRanks", ranks),
        "",
        byte_array("kCheckpoints", checkpoint_data),
        "",
        byte_array("kPrefixBlob", list(prefix_blob) or [0]),
        "",
        "static const PrefixEntry kPrefixEntries[] = {",
        *([f"    {{{key}, {first}, {count}}}," for key, first, count in prefix_rows] or ["    {0, 0, 0},"]),
        "};",
        "",
        byte_array("kPrefixWordRefs", prefix_ref_data or [0]),
        "",
        f"constexpr uint16_t kPrefixEntryCount = {len(prefix_rows)};",
        f"constexpr uint32_t kPackedDataBytes = {len(blob) + len(ranks) * 2 + len(checkpoint_data) + len(prefix_blob) + len(prefix_rows) * 6 + len(prefix_ref_data)};",
        "} // namespace NicheGraphics::TessaUI::T9::DictionaryData",
        "",
    ]
    return "\n".join(output), {
        "words": len(entries),
        "blob_bytes": len(blob),
        "prefixes": len(prefix_rows),
        "packed_bytes": len(blob)
        + len(ranks) * 2
        + len(checkpoint_data)
        + len(prefix_blob)
        + len(prefix_rows) * 6
        + len(prefix_ref_data),
    }


def main():
    args = parse_args()
    text, stats = generate(ranked_words(args), read_blocklist(args.blocklist))
    args.out.parent.mkdir(parents=True, exist_ok=True)
    args.out.write_text(text, encoding="utf-8", newline="\n")
    print(
        f"Wrote {stats['words']} words to {args.out}; "
        f"packed dictionary data {stats['packed_bytes']:,} bytes "
        f"(word blob {stats['blob_bytes']:,} bytes, {stats['prefixes']} prefix tables)"
    )


if __name__ == "__main__":
    main()
