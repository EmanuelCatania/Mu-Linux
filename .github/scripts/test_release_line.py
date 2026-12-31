import unittest

from release_line import is_newest, line_of


def release(tag, **extra):
    return dict({"tag_name": tag}, **extra)


class ReleaseLine(unittest.TestCase):
    def test_line(self):
        self.assertEqual(line_of("0.97.59"), ("0.97", "mu-linux-97k", "0.97k"))
        self.assertEqual(line_of("0.98.00"), ("0.98", "mu-linux-98", "0.98"))
        self.assertEqual(line_of("0.99.12"), ("0.99", "mu-linux-99", "0.99"))
        self.assertEqual(line_of("1.00.00"), ("1.00", "mu-linux-100", "1.00"))
        for tag in ("0.98", "v0.97.59", "base-0.97.59", ""):
            with self.assertRaises(ValueError):
                line_of(tag)

    def test_latest_stays_in_its_line(self):
        published = [release("0.98.02"), release("0.97.60"), release("0.97.61"), release("otra-cosa")]
        self.assertTrue(is_newest("0.97.61", published))   # la 0.98 no la frena
        self.assertFalse(is_newest("0.97.60", published))  # republicar no retrocede
        self.assertTrue(is_newest("0.98.02", published))
        self.assertTrue(is_newest("0.99.00", published))

    def test_ignores_drafts_and_prereleases(self):
        published = [release("0.98.05", prerelease=True), release("0.98.04", draft=True)]
        self.assertTrue(is_newest("0.98.03", published))

    def test_compares_numbers(self):
        self.assertFalse(is_newest("0.97.99", [release("0.97.100")]))


if __name__ == "__main__":
    unittest.main()
