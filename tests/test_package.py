"""python3 tests/test_package.py"""
import os, subprocess, tempfile, unittest

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))


class Package(unittest.TestCase):
    def setUp(self):
        folder = tempfile.TemporaryDirectory()
        self.addCleanup(folder.cleanup)
        self.root = folder.name.replace(os.sep, "/")
        for build in ("arm", "rk3566"):
            os.mkdir(f"{self.root}/{build}")
            with open(f"{self.root}/{build}/market", "w") as f:
                f.write(build)

    def package(self):
        return subprocess.run(["sh", "tools/package.sh", f"{self.root}/arm", f"{self.root}/rk3566", f"{self.root}/dist"],
                              cwd=ROOT, capture_output=True, text=True)

    def test_content(self):
        done = self.package()
        self.assertEqual((done.returncode, done.stderr), (0, ""))
        own = f"{self.root}/dist/applications/market"
        self.assertEqual(sorted(os.listdir(own)), ["LICENSE", "THIRD-PARTY-LICENSES", "market", "market-allwinner", "market-rk3566"])
        with open(f"{own}/THIRD-PARTY-LICENSES", encoding="utf-8") as f:
            self.assertIn("===== Icons in the catalogue =====", f.read())

    def test_book_is_refused(self):
        os.makedirs(f"{self.root}/dist/applications/market/data")
        for name in ("notes.txt", "Manual.PDF", "data/page.html", "data/all.zip", "data/all.tar", "data/novel.epub"):
            path = f"{self.root}/dist/applications/market/{name}"
            open(path, "w").close()
            done = self.package()
            self.assertNotEqual(done.returncode, 0, name)
            self.assertIn(name, done.stderr)
            os.remove(path)


if __name__ == "__main__":
    unittest.main()
