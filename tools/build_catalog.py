"""Puts catalog/catalog.json together from catalog/apps/*.json: downloads every package, fills in its size and
SHA-256 and checks it with the code of the market itself (build/check_catalog).

Usage: python tools/build_catalog.py [--serial N]   (default: one more than the present one, when anything changed)
Then sign it: pwsh tools/sign_catalog.ps1
"""
import base64, glob, hashlib, json, os, subprocess, sys, urllib.request, zlib

from PIL import Image

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
cache = os.path.join(root, "build-packages")
target = os.path.join(root, "catalog", "catalog.json")
os.makedirs(cache, exist_ok=True)


def package(url):
    path = os.path.join(cache, hashlib.sha256(url.encode()).hexdigest()[:16])
    if not os.path.exists(path):
        print("downloading", url)
        with urllib.request.urlopen(url, timeout=120) as r:
            data = r.read()
        with open(path, "wb") as f:
            f.write(data)
    with open(path, "rb") as f:
        return path, f.read()


apps, checks = [], []
for name in sorted(glob.glob(os.path.join(root, "catalog", "apps", "*.json"))):
    with open(name, encoding="utf-8") as f:
        app = json.load(f)
    if app["id"] + ".json" != os.path.basename(name):
        sys.exit(f"{name}: the id does not match the file name")
    for i, build in enumerate(app["builds"]):
        path, data = package(build["url"])
        build["size"], build["sha256"] = len(data), hashlib.sha256(data).hexdigest()
        checks += [app["id"], str(i), path]
    with Image.open(os.path.join(root, "catalog", "icons", app["id"] + ".png")) as icon:
        assert icon.size == (100, 100), app["id"]
        app["icon"] = base64.b64encode(zlib.compress(icon.convert("L").tobytes(), 9)).decode()
    apps.append(app)

old = {"serial": 0, "apps": None}
if os.path.exists(target):
    with open(target, encoding="utf-8") as f:
        old = json.load(f)
serial = old["serial"] + (old["apps"] != apps)
if "--serial" in sys.argv:
    serial = int(sys.argv[sys.argv.index("--serial") + 1])
with open(target, "w", encoding="utf-8", newline="\n") as f:
    json.dump({"format": 1, "serial": serial, "apps": apps}, f, ensure_ascii=False, indent=1)
    f.write("\n")
print(f"catalog no. {serial}, {len(apps)} apps")
sys.exit(subprocess.call([os.path.join(root, "build", "check_catalog"), target] + checks))
