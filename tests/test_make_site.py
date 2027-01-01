"""python3 tests/test_make_site.py"""
import os, sys, unittest

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "tools"))
import make_site

APP = {"id": "notes", "name": {"en": "Notes"}, "summary": {"en": "Short notes"}, "category": "tools", "version": "1.2", "license": "MIT",
       "author": "anna", "source": "https://github.com/anna/notes", "builds": [{"platform": "allwinner"}]}


class Site(unittest.TestCase):
    def test_rating(self):
        self.assertEqual(make_site.rating([]), (0, 0))
        self.assertEqual(make_site.rating([0, 0, 0, 0, 0]), (0, 0))
        self.assertEqual(make_site.rating([1, 0, 0, 0, 2]), (37, 3))  # 3.67, rounded as ratingTenths in src/core/view.cpp
        self.assertEqual(make_site.rating([0, 0, 0, 1, 3]), (48, 4))  # 4.75: a half goes up

    def test_row_with_stars(self):
        row = make_site.row(APP, {}, {"downloads": 1234}, {"stars": [0, 0, 0, 1, 1]})
        self.assertIn('data-rating="45" data-ratings="2"', row)
        self.assertIn("4.5 (2)", row)
        self.assertIn("<dd>4.5 of 5 (2 ratings)</dd>", row)
        self.assertIn("<b>1,234</b> downloads", row)
        self.assertIn("<dd>5.0 of 5 (1 rating)</dd>", make_site.row(APP, {}, {}, {"stars": [0, 0, 0, 0, 1]}))

    def test_category(self):
        self.assertIn('data-category="tools"', make_site.row(APP, {}, {}, {}))
        row = make_site.row({**APP, "section": "notes"}, {}, {}, {})
        self.assertIn('data-category="notes"', row)
        self.assertIn('data-category="readers"', make_site.row({**APP, "category": "reading", "section": "x"}, {}, {}, {}))

    def test_row_without_stars(self):
        row = make_site.row(APP, {}, {}, {})
        self.assertIn('data-rating="0" data-ratings="0"', row)
        self.assertIn("nobody has rated it yet", row)
        self.assertNotIn("★", row)


if __name__ == "__main__":
    unittest.main()
