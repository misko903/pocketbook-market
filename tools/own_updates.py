"""New versions of the owner's own applications for .github/workflows/own-updates.yml.

Usage: python3 tools/own_updates.py <own.json published last, or a missing file> <folder for the result>
Looks for releases newer than in the signed catalog/catalog.json. When there is something new, the folder gets own.json
(to be signed), catalog.json (the catalogue with the new versions put in) and packages.txt with the arguments for
build/check_catalog. The reader takes only the version, the news and the addresses over from own.json, and only for the
applications listed in src/core/catalog.cpp. News are optional: catalog/news/<id>.json with "version" and the languages.
"""
import datetime, hashlib, json, os, sys, urllib.request, zoneinfo

import check_updates

OWN = ("market", "brogue", "knihovnicek")  # as in src/core/catalog.cpp
root = check_updates.root


def load(path):
    with open(path, encoding="utf-8") as f:
        return json.load(f)


def save(path, data):
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(json.dumps(data, ensure_ascii=False, indent=1) + "\n")


def news(app_id, version):
    path = os.path.join(root, "catalog", "news", app_id + ".json")
    texts = load(path) if os.path.exists(path) else {}
    return {k: v for k, v in texts.items() if k != "version"} if texts.get("version") == version else {}


def update(app, folder):
    """Puts the latest release into app; False when the catalogue has it already or the package is not there yet."""
    repo, tag = check_updates.DOWNLOAD.match(app["builds"][0]["url"]).groups()
    new_tag = check_updates.latest(repo)
    old, new = app["version"], new_tag.lstrip("v")
    if check_updates.number(new) <= check_updates.number(old):
        return False
    packages = {}
    for build in app["builds"]:
        url = build["url"].replace(tag, new_tag).replace(old, new)
        if url not in packages:
            if not check_updates.exists(url):
                print(f"{app['id']} {new}: the release has no package yet")
                return False
            with urllib.request.urlopen(url, timeout=120) as r:
                packages[url] = r.read()
            with open(os.path.join(folder, hashlib.sha256(packages[url]).hexdigest()), "wb") as f:
                f.write(packages[url])
        build["url"], build["size"] = url, len(packages[url])
        build["sha256"] = hashlib.sha256(packages[url]).hexdigest()
    app["version"], app["news"] = new, news(app["id"], new)
    return True


def main(last_path, folder):
    last = load(last_path) if os.path.exists(last_path) else {"serial": 0, "apps": []}
    catalog = load(os.path.join(root, "catalog", "catalog.json"))
    apps, checks = [], []
    for app in catalog["apps"]:
        if app["id"] in OWN and update(app, folder):
            builds = [{k: b[k] for k in ("platform", "url", "size", "sha256")} for b in app["builds"]]
            apps.append({"id": app["id"], "version": app["version"], "news": app["news"], "builds": builds})
            for i, b in enumerate(builds):
                checks += [app["id"], str(i), os.path.join(folder, b["sha256"])]
            print(app["id"], app["version"])
    if not apps or apps == last["apps"]:
        return print("Nothing new")
    # a package replaced under a published version is not an update
    known = {a["id"]: a for a in last["apps"]}
    for a in apps:
        k = known.get(a["id"])
        if k and k["version"] == a["version"] and k["builds"] != a["builds"]:
            sys.exit(f"{a['id']} {a['version']}: the package is not the one published before")
    now = datetime.datetime.now(zoneinfo.ZoneInfo("Europe/Bratislava"))
    serial = max(int(now.strftime("%Y%m%d%H%M")), last["serial"] + 1)
    save(os.path.join(folder, "own.json"), {"format": 1, "serial": serial, "apps": apps})
    save(os.path.join(folder, "catalog.json"), catalog)
    with open(os.path.join(folder, "packages.txt"), "w") as f:
        f.write("\n".join(checks) + "\n")


if __name__ == "__main__":
    main(*sys.argv[1:3])
