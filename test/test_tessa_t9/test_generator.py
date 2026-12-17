import re
import subprocess
import sys
import tempfile
import unittest
from pathlib import Path

ROOT = Path(__file__).resolve().parents[2]
GENERATOR = ROOT / "tools/tessa/gen_t9_dict.py"


class DictionaryGeneratorTest(unittest.TestCase):
    def test_ranked_fixture_output_is_deterministic_and_filters_words(self):
        with tempfile.TemporaryDirectory() as temporary:
            directory = Path(temporary)
            words = directory / "words.txt"
            blocklist = directory / "blocklist.txt"
            output = directory / "fixture.h"
            words.write_text("i\nhello\ncan't\nblocked\nnot-a-word\n", encoding="utf-8")
            blocklist.write_text("blocked\n", encoding="utf-8")

            command = [
                sys.executable,
                str(GENERATOR),
                "--words",
                str(words),
                "--blocklist",
                str(blocklist),
                "--out",
                str(output),
            ]
            first = subprocess.run(command, check=True, capture_output=True, text=True)
            generated = output.read_bytes()
            second = subprocess.run(command, check=True, capture_output=True, text=True)

            self.assertEqual(generated, output.read_bytes())
            self.assertIn("Wrote 3 words", first.stdout)
            header = generated.decode("ascii")
            self.assertIn("kWordCount = 3", header)
            blob = header.split("kWordBlob[] = {", 1)[1].split("};", 1)[0]
            words = bytes(int(value, 16) for value in re.findall(r"0x([0-9a-f]{2})", blob))
            self.assertEqual({b"I", b"hello", b"can't"}, set(words.rstrip(b"\0").split(b"\0")))
            self.assertNotEqual(first.stdout, "")
            self.assertNotEqual(second.stdout, "")


if __name__ == "__main__":
    unittest.main()
