import io, json, os, sys, tempfile, unittest, zipfile
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "tools"))
import propose_app

FORM = {"Address on GitHub": "https://github.com/ann/Drop", "What it does, in one English sentence": "Takes books",
        "Category": "tools", "Languages of the application": "en"}


def program(flags):
    content = bytearray(60)
    content[:5], content[18], content[37] = b"\x7fELF\x01", 40, flags
    return bytes(content)


SOFT, HARD = program(2), program(4)


def package(files):
    out = io.BytesIO()
    with zipfile.ZipFile(out, "w") as z:
        for name, content in files.items():
            z.writestr(name, content)
    return out.getvalue()


class Propose(unittest.TestCase):
    def propose(self, assets):
        about = {"full_name": "ann/Drop", "license": {"spdx_id": "MIT"}, "owner": {"login": "ann"}}
        release = {"tag_name": "v1.2", "assets": [{"name": n, "size": len(d)} for n, d in assets.items()]}
        with tempfile.TemporaryDirectory() as root, mock.patch.object(propose_app, "root", root), \
                mock.patch.object(propose_app, "api", lambda path: release if path.endswith("latest") else about), \
                mock.patch.object(propose_app, "get", lambda url: assets[url.rsplit("/", 1)[-1]]), \
                mock.patch.object(propose_app, "icon"):
            os.makedirs(os.path.join(root, "catalog", "apps"))
            notes = []
            app_id = propose_app.prepare(FORM, notes)
            with open(os.path.join(root, "catalog", "apps", app_id + ".json"), encoding="utf-8") as f:
                return json.load(f), "\n".join(notes)

    def test_lone_program_gets_the_launcher(self):
        app, notes = self.propose({"Drop-armhf.zip": package({"Drop.app": HARD, "LICENSE": "MIT"}),
                                   "Drop.zip": package({"Drop.app": SOFT, "LICENSE": "MIT"})})
        self.assertEqual((app["main"], app["menu"][0]["path"], app["name"]["en"]),
                         ("applications/drop.app", "applications/drop.app", "Drop"))
        self.assertEqual({b["platform"] for b in app["builds"]}, {"allwinner", "rk3566"})
        for build in app["builds"]:
            self.assertEqual({k: v for k, v in build.items() if k not in ("platform", "url")}, {
                "kind": "zip", "to": "applications/drop/", "launcher": True, "program": "Drop.app"})
        self.assertNotIn("Only up to firmware", notes)

    def test_category(self):
        for chosen, section, category in (("Files", "files", "tools"), ("News", "news", "reading"), ("Games", "games", "games"),
                                          ("reading", "readers", "reading"), ("audio", "audio", "audio"), ("?", "tools", "tools")):
            with mock.patch.dict(FORM, {"Category": chosen}):
                app, _ = self.propose({"Drop.app": SOFT})
            self.assertEqual((app["section"], app["category"]), (section, category))

    def test_the_form_offers_all_the_sections(self):
        root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
        with open(os.path.join(root, ".github", "ISSUE_TEMPLATE", "appka.yml"), encoding="utf-8") as f:
            self.assertIn("options: [" + ", ".join(propose_app.SECTIONS) + "]", f.read())
        self.assertEqual(set(propose_app.DRAWN), set(propose_app.SECTIONS.values()))

    def test_program_in_a_folder(self):
        for more, start in ({}, "x/applications/"), ({"x\\a": "b"}, "x/applications/Drop.app"):
            app, _ = self.propose({"Drop.zip": package({"x/applications/Drop.app": SOFT, "x/README.md": "r", **more})})
            self.assertEqual((app["builds"][0]["from"], app["builds"][0]["program"]), (start, "Drop.app"))

    def test_bare_program(self):
        app, _ = self.propose({"Drop.app": SOFT})
        self.assertEqual({k: v for k, v in app["builds"][0].items() if k != "url"},
                         {"platform": "allwinner", "kind": "file", "launcher": True})

    def test_program_with_other_files_keeps_the_limit(self):
        app, notes = self.propose({"Drop.zip": package({"Drop.app": SOFT, "drop.dat": "x"})})
        self.assertEqual((app["main"], app["builds"][0]["max_firmware"]), ("applications/Drop.app", "6.10"))
        self.assertNotIn("launcher", app["builds"][0])
        self.assertIn("Only up to firmware", notes)

    def test_all_the_builds_or_none(self):
        app, _ = self.propose({"Drop-armhf.zip": package({"Drop.app": HARD, "drop.dat": "x"}), "Drop.zip": package({"Drop.app": SOFT})})
        self.assertFalse(any("launcher" in b for b in app["builds"]))

    def test_script_of_the_author(self):
        app, _ = self.propose({"Drop.zip": package({"Drop.app": "#!/bin/sh\nexport GLIBC_TUNABLES=glibc.rtld.execstack=2\n", "drop/drop": SOFT})})
        self.assertFalse({"launcher", "max_firmware"} & set(app["builds"][0]))


if __name__ == "__main__":
    unittest.main()
