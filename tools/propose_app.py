"""Prepares the entry of a proposed application from the form "Add an application" (.github/ISSUE_TEMPLATE/appka.yml).

Usage: python tools/propose_app.py issue.md report.md
Finds the latest release on GitHub, picks the packages for both platforms, works out where their files belong and writes
catalog/apps/<id>.json and catalog/icons/<id>.png. Then tools/build_catalog.py checks them with the code of the market.
The form and the packages come from strangers: they are only read here, nothing from them is run, and the report quotes
them as plain text. Exits with 1 when the application cannot be added; the report says why, in Slovak and English.
"""
import glob, io, json, os, re, sys, tarfile, urllib.error, urllib.parse, urllib.request, zipfile

from PIL import Image

import make_app_icons

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
# when an application has no icon: a drawing by its category
DRAWN = {
    "tools": '<rect x="13" y="13" width="74" height="74" rx="12"/><path d="M29 36H71M29 64H71"/><circle cx="58" cy="36" r="8"/><circle cx="42" cy="64" r="8"/>',
    "library": '<path d="M9 87H91"/><rect x="17" y="22" width="18" height="65"/><rect x="35" y="35" width="15" height="52"/><rect x="58" y="24" width="16" height="63" transform="rotate(-13 66 87)"/>',
    "reading": '<path d="M50 26C41 17 26 14 10 16V76C26 74 41 77 50 86C59 77 74 74 90 76V16C74 14 59 17 50 26V86"/>',
    "audio": '<path d="M39 75V22L81 13V66"/><circle cx="28" cy="75" r="11"/><circle cx="70" cy="66" r="11"/>',
    "games": '<rect x="13" y="13" width="74" height="74" rx="12"/><circle cx="33" cy="33" r="5"/><circle cx="67" cy="33" r="5"/><circle cx="50" cy="50" r="5"/><circle cx="33" cy="67" r="5"/><circle cx="67" cy="67" r="5"/>',
}
MAX_PACKAGE, MAX_FILE, MAX_TOTAL, MAX_FILES = 64 << 20, 64 << 20, 192 << 20, 3000  # as in the market
CATEGORIES = "tools library reading audio games".split()
FREE = re.compile(r"(L?GPL|AGPL|MIT|Apache|BSD|MPL|ISC|Zlib|Unlicense|CC0|EUPL|WTFPL|0BSD|BSL|Artistic)", re.I)


class Refused(Exception):
    pass


def refuse(sk, en):
    raise Refused(f"{sk} / {en}")


def plain(text, limit=200):
    """Text of a stranger for the report: one line of code, so no links, mentions or commands come out of it."""
    return "`" + re.sub(r"[\s`]+", " ", str(text)).strip()[:limit] + "`"


def fields(body):
    out = {}
    for part in re.split(r"^### (?=[^\n]+ / )", body.replace("\r", ""), flags=re.M)[1:]:
        label, _, value = part.partition("\n")
        value = value.strip()
        out[label.strip().split(" / ")[-1]] = "" if value == "_No response_" else value
    return out


def get(url, limit=MAX_PACKAGE):
    request = urllib.request.Request(url, headers={"User-Agent": "pocketbook-market"})
    if url.startswith("https://api.github.com/") and os.environ.get("GH_TOKEN"):
        request.add_unredirected_header("Authorization", "Bearer " + os.environ["GH_TOKEN"])
    with urllib.request.urlopen(request, timeout=120) as r:
        data = r.read(limit + 1)
    if len(data) > limit:
        refuse("Balík je väčší ako 64 MB.", "The package is over 64 MB.")
    return data


def api(path):
    try:
        return json.loads(get("https://api.github.com/repos/" + path, 8 << 20))
    except urllib.error.HTTPError as e:
        if e.code == 404:
            return None
        raise


def unpack(name, data):
    """{path: content} of a package; an .app is a package with one file."""
    files, total = {}, 0
    if data[:4] == b"PK\x03\x04":
        with zipfile.ZipFile(io.BytesIO(data)) as z:
            for i in z.infolist():
                if i.is_dir():
                    continue
                total += i.file_size
                if i.file_size > MAX_FILE or total > MAX_TOTAL or len(files) >= MAX_FILES:
                    refuse("Balík je po rozbalení priveľký.", "The unpacked package is too big.")
                files[i.filename] = z.read(i)
    elif data[:3] == b"\x1f\x8b\x08":
        with tarfile.open(fileobj=io.BytesIO(data), mode="r|gz") as t:
            for i in t:
                total += i.size
                if i.size > MAX_FILE or total > MAX_TOTAL or len(files) >= MAX_FILES:
                    refuse("Balík je po rozbalení priveľký.", "The unpacked package is too big.")
                if i.isfile():
                    files[i.name[2:] if i.name.startswith("./") else i.name] = t.extractfile(i).read()
    elif name.endswith(".app"):
        files[name] = data
    return files


def is_program(content):
    return content[:4] == b"\x7fELF" and len(content) > 40


def platforms(files):
    """Programs for ARM only; e_flags have 0x400 for hard-float, 0x200 for soft-float."""
    found = set()
    for content in files.values():
        if is_program(content) and content[4] == 1 and content[18] == 40 and content[37] & 6:  # some libraries say neither
            found.add("rk3566" if content[37] & 4 else "allwinner")
    return found


def layout(files, app_file):
    """(from, to) that bring the package to the folders of the reader."""
    folder = app_file[: app_file.rfind("/") + 1]
    if folder == "applications/" or folder.endswith("/applications/"):
        base = folder[: -len("applications/")]
        inside = [f for f in files if f.startswith(base)]
        system = any(f.startswith(base + "system/") for f in inside)
        if not system:
            whole = len(inside) == len(files) and all(f.startswith(folder) for f in inside)
            return ("", "") if whole and not base else (folder, "applications/")
        if any(not f.startswith((base + "applications/", base + "system/")) for f in inside):
            refuse("Balík má v koreni aj iné súbory než applications a system.",
                   "Next to the folders applications and system the package has other files.")
        return base, ""
    beside = [f for f in files if f.startswith(folder) and f != app_file]
    documents = re.compile(r"(readme|licen[cs]e|copying|changelog|install|notice)[^/]*$", re.I)
    if all("\\" in f or documents.match(f[len(folder):]) for f in beside):
        return app_file if beside or folder else "", "applications/"
    return folder, "applications/"


def slug(text):
    text = re.sub(r"[^a-z0-9]+", "-", text.lower()).strip("-")
    text = re.sub(r"^(pocketbook|pb)-|-(for-)?(pocketbook|pb)$", "", text)
    return re.sub(r"^[^a-z]+", "", text)[:40].strip("-")


def pick_app(files, repo):
    apps = [f for f in files if f.lower().endswith(".app")]
    if not apps:
        return None
    wanted = slug(repo).replace("-", "")
    name = lambda f: slug(f.rsplit("/", 1)[-1][:-4]).replace("-", "")
    return min(apps, key=lambda f: (name(f) != wanted, wanted not in name(f) and name(f) not in wanted, f.count("/"), f))


def linked(text):
    """The picture behind the link of the author, or None. A link to a page of a file on GitHub is good too."""
    link = re.search(r"https://[^\s)\"'<>]+", text)
    if not link:
        return None
    url = re.sub(r"^https://github\.com/([^/]+/[^/]+)/blob/", r"https://raw.githubusercontent.com/\1/", link[0].split("#")[0])
    data = get(url, 4 << 20)
    if re.search(rb"<svg[\s>]", data[:2000]):
        return make_app_icons.render(data, "-h", "400")
    picture = Image.open(io.BytesIO(data), formats=["PNG", "BMP", "JPEG"])
    if min(picture.size) < 48 or max(picture.size) > 4096 or max(picture.size) > 2 * min(picture.size):
        raise ValueError("size")
    return picture


def icon(files, app_id, link, category, notes):
    """The icon the author gives in the form, or the one of the package, or a drawing."""
    target = os.path.join(root, "catalog", "icons", app_id + ".png")
    try:
        picture = linked(link)
        if picture:
            make_app_icons.framed(picture, 86).save(target, optimize=True)
            notes.append("- Ikona z odkazu. / Icon from the link.")
            return
    except Exception as e:  # the application can be added with another icon
        print("icon:", type(e).__name__, e, file=sys.stderr)
    if link:
        notes.append("- Z odkazu na ikonu sa nepodarilo načítať obrázok (PNG, SVG, BMP, JPG od 48 bodov). / "
                     "No picture could be read from the link to the icon (PNG, SVG, BMP, JPG from 48 points).")
    pictures = [f for f in files if re.search(r"\.(bmp|png)$", f, re.I) and not re.search(r"_f\.\w+$", f)
                and re.search(r"icon[^/]*/[^/]*$|(icon|" + re.escape(app_id.replace("-", "")) + r")[^/]*$",
                              re.sub(r"[-_]", "", f), re.I)]
    for f in sorted(pictures, key=lambda f: (f.count("/"), len(f))):
        try:
            with Image.open(io.BytesIO(files[f])) as picture:
                w, h = picture.size
                if 48 <= w <= 1024 and 48 <= h <= 1024 and max(w, h) < 1.5 * min(w, h):
                    make_app_icons.framed(picture, 86).save(target, optimize=True)
                    notes.append("- Ikona z balíka. / Icon from the package.")
                    return
        except Exception:  # a damaged picture is no reason to refuse the application
            continue
    make_app_icons.render(make_app_icons.drawing(DRAWN[category]), "-w", "100", "-h", "100").save(target, optimize=True)
    notes.append("- Ikona chýba, nakreslila sa podľa kategórie. / There is no icon, one was drawn by the category.")


def known(repo):
    for path in glob.glob(os.path.join(root, "catalog", "apps", "*.json")):
        with open(path, encoding="utf-8") as f:
            app = json.load(f)
        yield app["id"], app["source"].lower().rstrip("/") == f"https://github.com/{repo}".lower()


def prepare(form, notes):
    address = re.fullmatch(r"(?:https?://)?(?:www\.)?github\.com/([\w.-]+)/([\w.-]+?)(?:\.git)?(?:[/?#]\S*)?", form.get("Address on GitHub", ""))
    if not address or address[2] in (".", ".."):
        refuse("Adresa nie je repozitár na GitHube.", "The address is not a repository on GitHub.")
    about = api(f"{address[1]}/{address[2]}")
    if not about:
        refuse("Repozitár neexistuje alebo nie je verejný.", "The repository does not exist or is not public.")
    repo = about["full_name"]
    ids = dict(known(repo))
    if any(ids.values()):
        refuse("Táto appka už v markete je. Nové verzie hľadá market sám každý deň.",
               "This application is already in the market. New versions are looked for every day.")
    licence = (about.get("license") or {}).get("spdx_id") or ""
    if not FREE.match(licence):
        refuse("Repozitár nemá licenciu, ktorú GitHub rozpozná a ktorá dovoľuje šírenie. Pridajte súbor LICENSE.",
               "GitHub finds no licence there that allows distribution. Add a file LICENSE.")
    release = api(repo + "/releases/latest")
    if not release:
        refuse("Repozitár nemá vydanie (Release) s balíkom.", "The repository has no release with a package.")
    version = re.search(r"\d+(\.\d+)*", release["tag_name"])
    if not version:
        refuse("Vydanie nemá v značke číslo verzie.", "The tag of the release has no version number.")
    assets = [a for a in release["assets"] if re.search(r"\.(zip|tar\.gz|tgz|app)$", a["name"], re.I) and a["size"] <= MAX_PACKAGE]
    # packages for other systems are common; those that name PocketBook go first
    assets.sort(key=lambda a: (not re.search(r"pocketbook|pb\d|b288|rk3566|inkpad|\.app$", a["name"], re.I), a["name"]))
    category = form.get("Category", "")
    category = category if category in CATEGORIES else "tools"
    builds, seen, app_id, main, icon_notes = [], set(), "", "", []
    for asset in assets[:8]:
        url = f"https://github.com/{repo}/releases/download/{urllib.parse.quote(release['tag_name'])}/{urllib.parse.quote(asset['name'])}"
        try:
            files = unpack(asset["name"], get(url))
        except (zipfile.BadZipFile, tarfile.TarError, EOFError, RuntimeError, NotImplementedError):
            continue
        app_file, fits = pick_app(files, repo.split("/")[1]), platforms(files) - seen
        if not app_file or not fits:
            continue
        if any("\\" in f for f in files):
            notes.append("- Súbory s opačnou lomkou v názve sa vynechajú, balík bol zabalený zle. / "
                         "Files with a backslash in their name are left out, the package was made wrong.")
            files = {f: c for f, c in files.items() if "\\" not in f} | {"\\": b""}
        name = app_file.rsplit("/", 1)[-1]
        if main and main != "applications/" + name:
            continue  # another application of the same author
        if not main:
            main = "applications/" + name
            # a hidden folder and one in system/share are allowed only with the id of the application
            own = re.search(r"(?:^|/)(?:applications/\.|system/share/)([a-z][a-z0-9-]{1,39})/", "\n".join(files), re.M)
            app_id = own[1] if own else slug(name[:-4])
            if len(app_id) < 2 or app_id in ids:
                app_id = slug(repo.split("/")[1])
            if len(app_id) < 2 or app_id in ids:
                refuse("Appka s týmto názvom už v markete je.", "There already is an application with this name.")
            icon(files, app_id, form.get("Link to the icon", ""), category, icon_notes)
        single = not asset["name"].lower().endswith((".zip", ".gz", ".tgz")) and is_program(files[app_file])
        for platform in sorted(fits):
            build = {"platform": platform, "url": url, "kind": "file" if single else "zip"}
            if single:
                build["to"] = main
            else:
                source, build["to"] = layout(files, app_file)
                if source:
                    build["from"] = source
            # newer firmware starts a program with InkView only through a script that allows its executable stack
            script = files[app_file]
            if platform == "allwinner" and (is_program(script) or b"execstack" not in script):
                build["max_firmware"] = "6.10"
            builds.append(build)
        seen |= fits
        notes.append(f"- {plain(asset['name'])}: {', '.join(sorted(fits))}, {len(files)} súborov / files")
    if not builds:
        refuse("Vo vydaní nie je balík (zip, tar.gz alebo .app) s appkou pre PocketBook.",
               "The release has no package (zip, tar.gz or .app) with an application for PocketBook.")
    summary = re.sub(r"\s+", " ", form.get("What it does, in one English sentence", "")).strip().rstrip(".")
    if not summary or len(summary) > 60:
        refuse("Krátky opis chýba alebo je dlhší ako 60 znakov.", "The short description is missing or over 60 characters.")
    title = re.sub(r"[_-]+", " ", main.rsplit("/", 1)[-1][:-4]).strip()
    app = {
        "id": app_id, "version": version[0], "category": category, "license": licence,
        "author": about["owner"]["login"], "source": "https://github.com/" + repo, "name": {"en": title}, "summary": {"en": summary},
        "description": {"en": re.sub(r"\s+", " ", form.get("Longer description in English", "") or summary + ".").strip()[:400]},
        "main": main, "tested": sorted(set(re.findall(r"(?<!\d)\d{3,4}(?:K3|-\d)?(?!\d)", form.get("Models you tried it on", ""), re.I)))[:20],
        "menu": [{"id": "U_" + re.sub(r"\W", "_", app_id), "path": main, "title": {"en": title}}], "builds": builds,
    }
    with open(os.path.join(root, "catalog", "apps", app_id + ".json"), "w", encoding="utf-8", newline="\n") as f:
        f.write(json.dumps(app, ensure_ascii=False, indent=2) + "\n")
    notes[:0] = [f"- {plain(title)} {plain(app['version'])}, {plain(licence)}, id `{app_id}`"]
    notes += icon_notes
    if any("max_firmware" in b for b in builds):
        notes.append("- Len do firmvéru 6.10: na novšom sa program spustí iba skriptom s `glibc.rtld.execstack=2`. / "
                     "Only up to firmware 6.10: newer ones start the program only from a script with `glibc.rtld.execstack=2`.")
    if not app["tested"]:
        notes.append("- Bez údaja, na ktorej čítačke bola skúšaná. / No reader it was tried on is given.")
    return app_id


def main(issue, report):
    with open(issue, encoding="utf-8") as f:
        form = fields(f.read())
    notes, app_id = [], ""
    try:
        app_id = prepare(form, notes)
    except Refused as e:
        notes = ["Zatiaľ sa nedá pridať / It cannot be added yet:", "", f"- {e}", "",
                 "Po oprave formulár upravte, kontrola sa spustí znova. / Edit the form after fixing it and the check runs again."]
    with open(report, "w", encoding="utf-8") as f:
        f.write("\n".join(notes) + "\n")
    print(app_id)
    return 0 if app_id else 1


if __name__ == "__main__":
    sys.exit(main(*sys.argv[1:]))
