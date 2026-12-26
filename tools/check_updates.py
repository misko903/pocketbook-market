"""Looks for new releases of the applications in catalog/apps/*.json at their authors on GitHub.

Usage: python tools/check_updates.py report.md
A new version is written into the application's file (its news are left out: they belonged to the old one) and
described in report.md, which stays empty when there is nothing new. Then run tools/build_catalog.py.
Nothing gets to the readers by this: a person reads the changes, tries the application and signs the catalogue.
"""
import glob, json, os, re, sys, urllib.error, urllib.parse, urllib.request

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
DOWNLOAD = re.compile(r"https://github\.com/([^/]+/[^/]+)/releases/download/([^/]+)/")


def number(version):
    return [int(n) for n in re.findall(r"\d+", re.split(r"[-+]", version)[0])]


def latest(repo):
    """Tag of the latest release; drafts and test versions are left out by GitHub."""
    with urllib.request.urlopen(f"https://github.com/{repo}/releases/latest", timeout=60) as r:
        tag = re.search(r"/releases/tag/([^/?]+)$", r.url)
    # it becomes a part of addresses and of the report
    if not tag or not re.fullmatch(r"v?\d+(\.\d+){1,3}", urllib.parse.unquote(tag[1])):
        raise ValueError("the latest release has no usable version")
    return urllib.parse.unquote(tag[1])


def exists(url):
    try:
        with urllib.request.urlopen(urllib.request.Request(url, method="HEAD"), timeout=60) as r:
            return r.status == 200
    except urllib.error.HTTPError:
        return False


def check(path):
    with open(path, encoding="utf-8") as f:
        app = json.load(f)
    release = DOWNLOAD.match(app["builds"][0]["url"])
    if not release:  # a file straight from the repository
        return None
    repo, tag = release.groups()
    new_tag = latest(repo)
    old, new = app["version"], new_tag.lstrip("v")
    if number(new) <= number(old):
        return None
    line = f"- **{app['id']}** {old} → {new}: [changes](https://github.com/{repo}/compare/{tag}...{new_tag}), " \
           f"[release](https://github.com/{repo}/releases/tag/{new_tag})"
    urls = [b["url"].replace(tag, new_tag).replace(old, new) for b in app["builds"]]
    missing = [u for u in urls if not exists(u)]
    if missing:
        return line + "\n  - The package has another name, add it by hand. Not found: " + ", ".join(missing)
    app["version"] = new
    app.pop("news", None)
    for build, url in zip(app["builds"], urls):
        build["url"] = url
    with open(path, "w", encoding="utf-8", newline="\n") as f:
        f.write(json.dumps(app, ensure_ascii=False, indent=2) + "\n")
    return line


def main(target):
    """The owner's own applications alone are no reason for a catalogue, a robot brings them: tools/own_updates.py."""
    own = ("market.json", "brogue.json", "knihovnicek.json")
    report, foreign = [], False
    for path in sorted(glob.glob(os.path.join(root, "catalog", "apps", "*.json"))):
        try:
            line = check(path)
        except (OSError, ValueError, AttributeError) as e:  # another try comes tomorrow
            print(f"::warning::{os.path.basename(path)}: {type(e).__name__}: {e}")
            continue
        if line:
            report.append(line)
            foreign = foreign or os.path.basename(path) not in own
            print(line)
    if not foreign:
        report = []
    with open(target, "w", encoding="utf-8") as f:
        f.write("\n".join(report) + ("\n" if report else ""))


if __name__ == "__main__":
    main(sys.argv[1])
