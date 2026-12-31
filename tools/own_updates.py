"""New versions of the applications for .github/workflows/own-updates.yml.

Usage: python3 tools/own_updates.py <own.json published last, or a missing file> <folder for the result>
Looks for releases newer than in the signed catalog/catalog.json. When there is something new, the folder gets own.json
(to be signed) and catalog.json (the catalogue with the new versions put in). The packages are checked with
build/check_catalog. The reader takes only the version, the news and the addresses over from own.json:
  apps      the owner's own applications, listed in src/core/catalog.cpp; the market takes them since 0.5.5
  others    all the other ones, since 0.6.1; a person signs them once, when they come into the catalogue
  added     whole applications that the owner has approved on GitHub (the label "approved") and that wait in the branch
            novy-katalog for the signature of a person, since 0.6.9; their new versions are in others, too
  dates     since when the catalogue has each application and its version, for "What is new" since 0.6.1;
            catalog/dates.json has those from the time before this field
  refused   versions of the others that did not pass the check, so that they are not downloaded again; not for readers
Beside the own.json published last may be next.json and approved.json, the catalog/catalog.json and catalog/approved.json
of novy-katalog. approved.json has the repository on GitHub of each approved application: {"notes": "anna/notes"}.
News are optional: catalog/news/<id>.json with "version" and the languages, also when they are written after the release.
"""
import copy, datetime, hashlib, json, os, subprocess, sys, urllib.request, zoneinfo

import check_updates

OWN = ("market", "brogue", "knihovnicek", "dama")  # as in src/core/catalog.cpp
MAX_PACKAGE = 64 << 20  # as in the market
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


def fetch(url):
    with urllib.request.urlopen(url, timeout=120) as r:
        return r.read(MAX_PACKAGE + 1)


def entry(app):
    fields = ["platform", "url", "size", "sha256"]
    if app["id"] not in OWN:  # a platform may have more builds, for different firmware
        fields += ["min_firmware", "max_firmware"]
    return {"id": app["id"], "version": app["version"], "news": app.get("news", {}),
            "builds": [{k: b[k] for k in fields if k in b} for b in app["builds"]]}


def builds(b):
    return b["platform"], b.get("min_firmware"), b.get("max_firmware")


def put(app, published):
    """An entry of own.json back into the application of the catalogue."""
    app["version"], app["news"] = published["version"], published["news"]
    for build, b in zip(app["builds"], published["builds"]):
        build.update(b)


def update(app, folder, known=None):
    """Puts the latest release into app; False when the catalogue has it already or the package is not there yet.

    known is a version that is not to be looked at again."""
    release = check_updates.DOWNLOAD.match(app["builds"][0]["url"])
    if not release:  # a file straight from the repository
        return False
    repo, tag = release.groups()
    new_tag = check_updates.latest(repo)
    old, new = app["version"], new_tag.lstrip("v")
    if check_updates.number(new) <= check_updates.number(old) or new == known:
        return False
    packages = {}
    for build in app["builds"]:
        url = build["url"].replace(tag, new_tag).replace(old, new)
        if url not in packages:
            if not check_updates.exists(url):
                print(f"{app['id']} {new}: the release has no package yet")
                return False
            packages[url] = fetch(url)
            with open(os.path.join(folder, hashlib.sha256(packages[url]).hexdigest()), "wb") as f:
                f.write(packages[url])
        build["url"], build["size"] = url, len(packages[url])
        build["sha256"] = hashlib.sha256(packages[url]).hexdigest()
    app["version"], app["news"] = new, news(app["id"], new)
    return True


def passes(catalog, app, folder, downloaded=True):
    """Whether the market would install the packages of app; its code decides. Without them only the entry is checked."""
    path = os.path.join(folder, "checked.json")
    save(path, {**catalog, "apps": [a for a in catalog["apps"] if a["id"] != app["id"]] + [app]})
    packages = []
    for i, b in enumerate(app["builds"] if downloaded else []):
        packages += [app["id"], str(i), os.path.join(folder, b["sha256"])]
    return subprocess.call([os.path.join(root, "build", "check_catalog"), path] + packages) == 0


def with_news(app, published, catalog, folder):
    """The published entry with the news that were written only after its release. Nothing else in it changes."""
    try:
        texts = news(app["id"], published["version"])
    except (OSError, ValueError, AttributeError) as e:
        print(f"::warning::{app['id']}: news: {type(e).__name__}: {e}")
        return published
    if not texts or texts == published["news"]:
        return published
    renewed, new = {**published, "news": texts}, copy.deepcopy(app)
    put(new, renewed)
    if not passes(catalog, new, folder, False):
        print(f"::warning::{app['id']} {published['version']}: the news did not pass the check")
        return published
    print(app["id"], published["version"], "with news")
    return renewed


def other(app, last, refused, catalog, folder):
    """The entry of an application of somebody else, or None. A failure concerns only this one."""
    published = last.get(app["id"])
    if published and check_updates.number(published["version"]) > check_updates.number(app["version"]) and \
            [builds(b) for b in published["builds"]] == [builds(b) for b in app["builds"]]:
        published = with_news(app, published, catalog, folder)
        put(app, published)  # the next one is looked for from here; a package once published is never exchanged
    else:
        published = None
    new = copy.deepcopy(app)
    try:
        if not update(new, folder, refused.get(app["id"])):
            return published
    except (OSError, ValueError, AttributeError) as e:  # another try comes in half an hour
        print(f"::warning::{app['id']}: {type(e).__name__}: {e}")
        return published
    if not passes(catalog, new, folder):
        refused[app["id"]] = new["version"]
        print(f"::warning::{app['id']} {new['version']} did not pass the check")
        return published
    refused.pop(app["id"], None)
    app.update(new)
    print(app["id"], app["version"])
    return entry(app)


def approved(app, repo):
    """Whether everything in app belongs to the repository that the owner has approved."""
    releases = [check_updates.DOWNLOAD.match(b["url"]) for b in app["builds"]]
    return app["source"] == "https://github.com/" + repo and all(r and r[1] == repo for r in releases)


def add(catalog, following, repos, last, folder):
    """The approved applications of the following catalogue that the signed one does not have. A failure concerns only one."""
    added = []
    signed = {a["id"] for a in catalog["apps"]}
    for app in following["apps"]:
        if app["id"] in signed or app["id"] in OWN or app["id"] not in repos:
            continue
        published = last.get(app["id"])
        same = published and [(b["url"], b["sha256"]) for b in published["builds"]] == [(b["url"], b["sha256"]) for b in app["builds"]]
        if app != published:
            try:
                if not approved(app, repos[app["id"]]):
                    raise ValueError("not from the approved repository")
                if published and not same and check_updates.number(app["version"]) <= check_updates.number(published["version"]):
                    raise ValueError("the package is not the one published before")
                for b in [] if same else app["builds"]:
                    package = fetch(b["url"])
                    if hashlib.sha256(package).hexdigest() != b["sha256"]:
                        raise ValueError("the package has changed since the approval")
                    with open(os.path.join(folder, b["sha256"]), "wb") as f:
                        f.write(package)
                if not passes(catalog, app, folder, not same):
                    raise ValueError("did not pass the check")
            except (OSError, ValueError) as e:  # another try comes in half an hour
                print(f"::warning::{app['id']}: {type(e).__name__}: {e}")
                app = published
        if app:
            added.append(app)
            catalog["apps"].append(copy.deepcopy(app))
    return added


def dates(catalog, known, minute):
    path = os.path.join(root, "catalog", "dates.json")
    known = {**(load(path) if os.path.exists(path) else {}), **known}
    result = {}
    for app in catalog["apps"]:
        d = known.get(app["id"], {"version": app["version"], "added": minute, "updated": minute})
        result[app["id"]] = d if d["version"] == app["version"] else {**d, "version": app["version"], "updated": minute}
    return result


def main(last_path, folder):
    last = {"serial": 0, "apps": [], "others": [], "added": [], "refused": {}, "dates": {}}
    if os.path.exists(last_path):
        last.update(load(last_path))
    catalog = load(os.path.join(root, "catalog", "catalog.json"))
    beside = [os.path.join(os.path.dirname(last_path), name) for name in ("next.json", "approved.json")]
    following, repos = [load(p) if os.path.exists(p) else {} for p in beside]
    added = add(catalog, {"apps": [], **following}, repos, {a["id"]: a for a in last["added"]}, folder)
    signed = copy.deepcopy(catalog)
    apps, others = [], []
    versions = {a["id"]: a["version"] for a in catalog["apps"]}
    refused = {i: v for i, v in last["refused"].items()
               if i in versions and check_updates.number(v) > check_updates.number(versions[i])}
    known = {a["id"]: a for a in last["others"]}
    for app in catalog["apps"]:
        if app["id"] not in OWN:
            found = other(app, known, refused, signed, folder)
            if found:
                others.append(found)
        elif update(app, folder):
            if not passes(signed, app, folder):
                sys.exit(f"{app['id']} {app['version']} did not pass the check")
            apps.append(entry(app))
            print(app["id"], app["version"])
    now = datetime.datetime.now(zoneinfo.ZoneInfo("Europe/Bratislava"))
    minute = int(now.strftime("%Y%m%d%H%M"))
    result = {"apps": apps, "others": others, "added": added, "refused": refused, "dates": dates(catalog, last["dates"], minute)}
    if all(result[k] == last[k] for k in result):
        return print("Nothing new")
    # a package replaced under a published version is not an update
    known = {a["id"]: a for a in last["apps"]}
    for a in apps:
        k = known.get(a["id"])
        if k and k["version"] == a["version"] and k["builds"] != a["builds"]:
            sys.exit(f"{a['id']} {a['version']}: the package is not the one published before")
    serial = max(minute, last["serial"] + 1)
    save(os.path.join(folder, "own.json"), {"format": 1, "serial": serial, **result})
    save(os.path.join(folder, "catalog.json"), catalog)
    for app in added:
        print(app["id"], app["version"], "added")


if __name__ == "__main__":
    main(*sys.argv[1:3])
