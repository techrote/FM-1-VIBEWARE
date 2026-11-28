"""Bounded wall-clock watchdog for existing emulator capture durations.

The 4.5 s case retains its 300 s budget. The 14.5 s natural-completion
case receives the same wall-clock budget per simulated millisecond.
This is a CI watchdog, not an audio, parity or physical performance gate.
"""
import sys
import unittest


def capture_timeout(ms: int) -> int:
    if type(ms) is not int or ms not in (4500, 14500):
        raise ValueError('unsupported qualification capture duration')
    return (300 * ms + 4499) // 4500


class Tests(unittest.TestCase):
    def test_short_unchanged(self):
        self.assertEqual(capture_timeout(4500), 300)

    def test_long_proportional(self):
        self.assertEqual(capture_timeout(14500), 967)
        self.assertLess(capture_timeout(14500) * 4500 - 300 * 14500, 4500)

    def test_invalid(self):
        for ms in (0, -1, 4501, 14501, 4500.0, '4500', True):
            with self.subTest(ms=ms), self.assertRaises(ValueError):
                capture_timeout(ms)


if __name__ == '__main__':
    if sys.argv[1:] == ['--test']:
        unittest.main(argv=[sys.argv[0]], verbosity=2)
    elif len(sys.argv) == 2:
        print(capture_timeout(int(sys.argv[1])))
    else:
        raise SystemExit('usage: case_budget.py <4500|14500> | --test')
