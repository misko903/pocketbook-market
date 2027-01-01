"""Puts catalog/catalog.json together from catalog/apps/*.json: downloads every package, fills in its size and
SHA-256 and checks it with the code of the market itself (build/check_catalog).

The serial is the time in Slovakia when the catalogue was made, YYYYMMDDhhmm; readers take only a higher one. It stays
the same when nothing has changed. The version is for people: year.month.number of the signed catalogue in that month.
Then sign it: pwsh tools/sign_catalog.ps1
"""
import base64, datetime, glob, hashlib, json, os, struct, subprocess, sys, time
import urllib.request, zlib, zoneinfo

from PIL import Image

from sections import CATEGORIES, SECTIONS

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
cache = os.path.join(root, "build-packages")
SHOTS = "https://raw.githubusercontent.com/misko903/pocketbook-market/main/catalog/shots/"
target = os.path.join(root, "catalog", "catalog.json")
os.makedirs(cache, exist_ok=True)


def package(url):
    path = os.path.join(cache, hashlib.sha256(url.encode()).hexdigest()[:16])
    if not os.path.exists(path):
        print("downloading", url)
        for attempt in range(8):
            try:
                with urllib.request.urlopen(url, timeout=120) as r:
                    data = r.read()
                break
            except OSError as e:  # a busy server gets another chance, a missing file does not
                code = getattr(e, "code", 503)
                if attempt == 7 or (code < 500 and code != 429):
                    raise
                time.sleep(min(60, 5 * 2 ** attempt))  # up to four minutes together
        with open(path, "wb") as f:
            f.write(data)
    with open(path, "rb") as f:
        return path, f.read()


apps, checks, checks_shots = [], [], []
for name in sorted(glob.glob(os.path.join(root, "catalog", "apps", "*.json"))):
    with open(name, encoding="utf-8") as f:
        app = json.load(f)
    if app["id"] + ".json" != os.path.basename(name):
        sys.exit(f"{name}: the id does not match the file name")
    if "section" in app and app["section"] not in SECTIONS.values() or app["category"] not in [*CATEGORIES, "system"]:
        sys.exit(f"{name}: unknown section or category")
    for i, build in enumerate(app["builds"]):
        path, data = package(build["url"])
        build["size"], build["sha256"] = len(data), hashlib.sha256(data).hexdigest()
        checks += [app["id"], str(i), path]
    with Image.open(os.path.join(root, "catalog", "icons", app["id"] + ".png")) as icon:
        assert icon.size == (100, 100), app["id"]
        app["icon"] = base64.b64encode(zlib.compress(icon.convert("L").tobytes(), 9)).decode()
    shots = []
    for png in sorted(glob.glob(os.path.join(root, "catalog", "shots", app["id"] + "-[0-9].png"))):
        with Image.open(png) as shot:
            assert max(shot.size) <= 2000, png
            size = struct.pack("<HH", *shot.size)
            data = b"MKP1" + size + zlib.compress(shot.convert("L").tobytes(), 9)
        digest = hashlib.sha256(data).hexdigest()
        # the name holds the hash: an older catalogue still finds its picture, and no cache can mix them up
        file = f"{app['id']}-{digest[:12]}.mkp"
        with open(os.path.join(root, "catalog", "shots", file), "wb") as f:
            f.write(data)
        shots.append({"url": SHOTS + file, "sha256": digest})
        checks_shots.append(os.path.join(root, "catalog", "shots", file))
    if shots:
        app["shots"] = shots
    apps.append(app)

old = {"serial": 0, "apps": None}
if os.path.exists(target):
    with open(target, encoding="utf-8") as f:
        old = json.load(f)
serial = old["serial"]
if old["apps"] != apps:
    serial = int(datetime.datetime.now(zoneinfo.ZoneInfo("Europe/Bratislava")).strftime("%Y%m%d%H%M"))
    if serial <= old["serial"]:
        sys.exit("this minute already has its catalogue, try again in the next one")
version = old.get("version", "")
if serial != old["serial"]:
    # an unsigned catalogue is only replaced and keeps its number
    with open(target + ".minisig", encoding="utf-8") as f:
        signed = f.read().split("\ntrusted comment:")[1].split()[2] == str(old["serial"])
    month = f"{str(serial)[:4]}.{int(str(serial)[4:6])}."
    number = int(version[len(month):]) + signed if version.startswith(month) else 1
    version = month + str(number)
with open(target, "w", encoding="utf-8", newline="\n") as f:
    named = {"version": version} if version else {}
    json.dump({"format": 1, "serial": serial, **named, "apps": apps}, f, ensure_ascii=False, indent=1)
    f.write("\n")
print(f"catalog {version} ({serial}), {len(apps)} apps")
sys.exit(subprocess.call([os.path.join(root, "build", "check_catalog"), target] + checks + ["--shots"] + checks_shots))
