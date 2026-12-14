import ctypes
import operator
import re
import subprocess
import sys
import unittest
from functools import reduce
from pathlib import Path


BINARY = Path(sys.argv[1]).resolve()
SIZE_MAX = (1 << (8 * ctypes.sizeof(ctypes.c_size_t))) - 1


def run_tsort(*args):
    return subprocess.run([BINARY, *args], capture_output=True, text=True, timeout=10)


class TestCLI(unittest.TestCase):
    def test_usage(self):
        for args in ((), ("1", "1"), ("1", "1", "1", "1")):
            with self.subTest(args=args):
                result = run_tsort(*args)
                self.assertEqual(result.returncode, 1)
                self.assertIn("Usage:", result.stderr)

    def test_invalid_numbers(self):
        for value in ("", "0", "-1", "+1", " 1", "1 ", "1.5", "1x", str(SIZE_MAX + 1)):
            for position in range(3):
                args = ["1", "1", "1"]
                args[position] = value
                with self.subTest(args=args):
                    result = run_tsort(*args)
                    self.assertEqual(result.returncode, 1)
                    self.assertIn("Invalid number", result.stderr)

    def test_overflow(self):
        cases = ((str(SIZE_MAX), "2", "1", "Element count out of range"),
                 (str(SIZE_MAX // ctypes.sizeof(ctypes.c_uint) + 1), "1", "1",
                  "Array byte size out of range"),
                 ("1", "1", str(SIZE_MAX), "Worker count out of range"))
        for n, k, t, message in cases:
            with self.subTest(n=n, k=k, t=t):
                result = run_tsort(n, k, t)
                self.assertEqual(result.returncode, 1)
                self.assertIn(message, result.stderr)

    def test_output_and_checksum(self):
        cases = (("1", "1", "1"), ("3", "4", "2"), ("3", "4", "8"), ("5", "4", "1"))
        for args in cases:
            with self.subTest(args=args):
                result = run_tsort(*args)
                self.assertEqual(result.returncode, 0, result.stderr)
                self.assertEqual(result.stderr, "")
                text = result.stdout
                source = re.search(r"Before sorting:\n([\d\n]+)Original checksum: (\d+)", text)
                target = re.search(r"After merging:\n([\d\n]+)Final checksum: (\d+)", text)
                self.assertIsNotNone(source)
                self.assertIsNotNone(target)
                values = list(map(int, source[1].split()))
                self.assertEqual(len(values), int(args[0]) * int(args[1]))
                self.assertEqual(list(map(int, target[1].split())), sorted(values))
                self.assertEqual(int(source[2]), reduce(operator.xor, values, 0))
                self.assertEqual(source[2], target[2])
                self.assertIn("Array is correctly sorted!", text)
                self.assertRegex(text, r"(?m)^Time: [0-9]+\.[0-9]{9} s$")


if __name__ == "__main__":
    unittest.main(argv=[sys.argv[0]])
