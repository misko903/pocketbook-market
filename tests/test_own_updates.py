"""python3 tests/test_own_updates.py"""
import contextlib, hashlib, io, json, os, sys, tempfile, unittest
from unittest import mock

sys.path.insert(0, os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "tools"))
import own_updates


def app(name, version="1.0", **build):
    url = f"https://github.com/anna/{name}/releases/download/v{version}/{name}.zip"
    return {"id": name, "version": version, "builds": [{"platform": "allwinner", "url": url, "size": 1, "sha256": "0", **build}]}


class OwnUpdates(unittest.TestCase):
    def setUp(self):
        self.releases, self.bad, self.last, self.downloads = {}, set(), None, []
        self.next, self.approved, self.news = [], {}, {}
        self.apps = [app("market"), app("notes", max_firmware="6.10"), app("clock")]

    def run_robot(self):
        """own.json after a run, or None when there is nothing new."""
        with tempfile.TemporaryDirectory() as root, contextlib.ExitStack() as patched:
            os.mkdir(os.path.join(root, "catalog"))
            own_updates.save(os.path.join(root, "catalog", "catalog.json"), {"format": 1, "serial": 1, "apps": self.apps})
            os.mkdir(os.path.join(root, "catalog", "news"))
            for name, texts in self.news.items():
                own_updates.save(os.path.join(root, "catalog", "news", name + ".json"), texts)
            last, folder = os.path.join(root, "last.json"), os.path.join(root, "new")
            os.mkdir(folder)
            own_updates.save(os.path.join(root, "next.json"), {"apps": self.apps + self.next})
            own_updates.save(os.path.join(root, "approved.json"), self.approved)
            if self.last:
                own_updates.save(last, self.last)

            def latest(repo):
                found = self.releases.get(repo.split("/")[1], "v1.0")
                if isinstance(found, Exception):
                    raise found
                return found

            def fetch(url):
                self.downloads.append(url)
                return url.encode()
            for p in (mock.patch.object(own_updates, "root", root), mock.patch.object(own_updates, "fetch", fetch),
                      mock.patch.object(own_updates.check_updates, "latest", latest),
                      mock.patch.object(own_updates.check_updates, "exists", lambda url: "missing" not in url),
                      mock.patch.object(own_updates, "passes", lambda catalog, a, folder, downloaded=True: a["id"] not in self.bad)):
                patched.enter_context(p)
            with contextlib.redirect_stdout(io.StringIO()):
                own_updates.main(last, folder)
            path = os.path.join(folder, "own.json")
            if not os.path.exists(path):
                return None
            self.last = own_updates.load(path)
            return self.last

    def test_dates(self):
        first = self.run_robot()["dates"]
        self.assertEqual(set(first), {"market", "notes", "clock"})
        self.last["dates"] = {k: {**d, "added": 5, "updated": 5} for k, d in first.items()}
        self.assertIsNone(self.run_robot())
        self.releases["notes"] = "v1.1"
        self.apps.append(app("chess"))
        new = self.run_robot()["dates"]
        self.assertEqual(new["clock"], {"version": "1.0", "added": 5, "updated": 5})
        self.assertEqual((new["notes"]["version"], new["notes"]["added"]), ("1.1", 5))
        self.assertGreater(new["notes"]["updated"], 5)
        self.assertEqual(new["chess"]["added"], new["chess"]["updated"])

    def test_new_versions(self):
        self.run_robot()  # the dates
        self.assertIsNone(self.run_robot())
        self.releases = {"market": "v2.0", "notes": "v1.1", "clock": OSError("busy")}
        result = self.run_robot()
        self.assertEqual([a["version"] for a in result["apps"]], ["2.0"])
        self.assertEqual([a["id"] for a in result["others"]], ["notes"])
        build = result["others"][0]["builds"][0]
        self.assertEqual(build["url"], "https://github.com/anna/notes/releases/download/v1.1/notes.zip")
        self.assertEqual(build["max_firmware"], "6.10")
        # the published one stays, without another download, also when GitHub does not answer
        self.downloads.clear()
        self.assertIsNone(self.run_robot())
        self.assertFalse([u for u in self.downloads if "/notes/" in u])
        self.releases["notes"] = OSError("busy")
        self.assertIsNone(self.run_robot())
        self.releases["notes"] = "v1.2"
        self.assertEqual(self.run_robot()["others"][0]["version"], "1.2")
        # a person signed it meanwhile
        self.apps[1] = app("notes", "1.2")
        self.assertEqual(self.run_robot()["others"], [])

    def test_news_written_after_the_release(self):
        self.releases = {"notes": "v1.1"}
        first = self.run_robot()["others"][0]
        self.assertEqual(first["news"], {})
        self.downloads.clear()
        self.news = {"notes": {"version": "1.0", "en": "Old"}}  # of another version
        self.assertIsNone(self.run_robot())
        self.news = {"notes": {"version": "1.1", "en": "Dark mode"}}
        self.bad = {"notes"}  # the market would not take them
        self.assertIsNone(self.run_robot())
        self.bad = set()
        self.assertEqual(self.run_robot()["others"], [{**first, "news": {"en": "Dark mode"}}])  # nothing else changes
        self.assertIsNone(self.run_robot())
        self.releases["notes"] = OSError("busy")
        self.news["notes"]["en"] = "Dark mode, new icon"
        self.assertEqual(self.run_robot()["others"][0]["news"], {"en": "Dark mode, new icon"})
        self.news = {"notes": ["broken"]}  # does not stop the robot
        self.assertIsNone(self.run_robot())
        self.news = {}  # what was published stays
        self.assertIsNone(self.run_robot())
        self.assertEqual(self.downloads, [])

    def test_a_bad_package_stops_only_its_application(self):
        self.releases, self.bad = {"notes": "v1.1", "clock": "v3.0"}, {"notes"}
        result = self.run_robot()
        self.assertEqual([a["id"] for a in result["others"]], ["clock"])
        self.assertEqual(result["refused"], {"notes": "1.1"})
        self.downloads.clear()
        self.assertIsNone(self.run_robot())
        self.assertEqual(self.downloads, [])
        self.releases["notes"], self.bad = "v1.2", set()
        result = self.run_robot()
        self.assertEqual({a["id"]: a["version"] for a in result["others"]}, {"notes": "1.2", "clock": "3.0"})
        self.assertEqual(result["refused"], {})

    def proposed(self, app_id="chess", content=None, **more):
        a = {**app(app_id), "source": f"https://github.com/anna/{app_id}", "name": {"en": app_id}, **more}
        a["builds"][0]["sha256"] = hashlib.sha256((content or a["builds"][0]["url"]).encode()).hexdigest()
        return a

    def test_approved_applications(self):
        self.next = [self.proposed(), self.proposed("draughts")]
        self.assertEqual(self.run_robot()["added"], [])  # nobody has approved them
        self.approved = {"chess": "anna/chess", "market": "eva/market"}
        result = self.run_robot()
        self.assertEqual([a["id"] for a in result["added"]], ["chess"])
        self.assertIn("chess", result["dates"])
        self.downloads.clear()
        self.assertIsNone(self.run_robot())
        self.assertEqual(self.downloads, [])
        # better texts need no new download, a new version comes as for the others
        self.next[0] = self.proposed(name={"en": "Chess"})
        self.assertEqual(self.run_robot()["added"][0]["name"], {"en": "Chess"})
        self.assertEqual(self.downloads, [])
        self.releases["chess"] = "v1.1"
        result = self.run_robot()
        self.assertEqual([(a["id"], a["version"]) for a in result["others"]], [("chess", "1.1")])
        self.assertEqual(result["added"][0]["version"], "1.0")
        # signed by a person
        self.apps.append(self.next[0])
        result = self.run_robot()
        self.assertEqual(result["added"], [])
        self.assertEqual([a["id"] for a in result["others"]], ["chess"])

    def test_not_what_was_approved(self):
        self.approved = {"chess": "anna/chess"}
        for wrong in (self.proposed(content="another file"), self.proposed(source="https://github.com/eva/chess"),
                      self.proposed(builds=app("notes")["builds"])):
            self.next = [wrong]
            self.assertEqual((self.run_robot() or self.last)["added"], [])
        self.next, self.bad = [self.proposed()], {"chess"}
        self.assertEqual((self.run_robot() or self.last)["added"], [])
        self.bad = set()
        first = self.run_robot()["added"]
        self.next = [self.proposed(content="exchanged")]  # under the same version
        self.assertEqual((self.run_robot() or self.last)["added"], first)
        self.next = []  # withdrawn
        self.assertEqual(self.run_robot()["added"], [])


unittest.main()
