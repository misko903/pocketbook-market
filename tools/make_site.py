"""The web page of the market: .github/workflows/stats.yml puts it on GitHub Pages.

Usage: python3 tools/make_site.py <folder with own.json, feedback.json and stats.json, each may be missing> <folder to write>
Everything comes from the signed catalogue and from those files; the frame is in tools/site.html. The page loads nothing
from elsewhere and works without scripts, also in the browser of a reader; the script only searches, sorts
and switches the dark mode, which otherwise follows the system.
"""
import glob, html, json, os, shutil, string, sys

import check_updates, own_updates, stats

root = check_updates.root
ADDRESS = "https://misko903.github.io/pocketbook-market/"
CATEGORIES = {"games": "Games", "reading": "Reading", "audio": "Audio", "tools": "Tools"}
LANGUAGES = {"en": "English", "de": "German", "fr": "French", "es": "Spanish", "it": "Italian", "pl": "Polish", "cs": "Czech",
             "sk": "Slovak", "ru": "Russian", "uk": "Ukrainian", "nl": "Dutch", "pt": "Portuguese", "hu": "Hungarian"}
READERS = {"allwinner": "most readers", "rk3566": "InkPad One, Verta, PocketBook Q"}
MAX_LANGUAGES = 6
e = html.escape


def english(texts):
    return texts.get("en") or next(iter(texts.values()), "")


def section(app):
    """As sectionOf in src/core/catalog.cpp."""
    return "reading" if app["category"] == "library" else app["category"] if app["category"] in CATEGORIES else "tools"


def address(url):
    """Only a web address may become a link."""
    return e(url) if url.startswith("https://") else ""


def paragraphs(text):
    return "".join(f"<p>{e(line)}</p>" for line in text.split("\n") if line.strip())


def languages(codes):
    known = [LANGUAGES[c] for c in LANGUAGES if c in codes]
    rest = len(codes) - len(known[:MAX_LANGUAGES])
    return ", ".join(known[:MAX_LANGUAGES]) + (f" and {rest} more" if known and rest else "" if known else ", ".join(codes))


def models(app, works, firmware):
    """Those the owner of the market has tried and those confirmed by users."""
    counts = {m.lower(): 0 for m in app.get("tested", [])}
    for m, n in works.items():
        counts[m] = counts.get(m, 0) + n
    return ", ".join("PB" + m.upper() + (f" (firmware {', '.join(firmware[m])})" if m in firmware else "") for m in sorted(counts, key=lambda m: (-counts[m], m)))


def rating(stars):
    """(the average in tenths, how many users) from how many gave 1, 2 … 5 stars; as ratingTenths in src/core/view.cpp."""
    n = sum(stars)
    return ((sum(s * i for i, s in enumerate(stars, 1)) * 10 + n // 2) // n if n else 0), n


def runs_on(app):
    out = []
    for platform, readers in READERS.items():
        builds = [b for b in app["builds"] if b["platform"] == platform]
        if not builds:
            continue
        low = [b.get("min_firmware", "") for b in builds]
        high = [b.get("max_firmware", "") for b in builds]
        limits = []
        if all(low):
            limits.append(f"firmware {min(low, key=check_updates.number)} or newer")
        if all(high):
            limits.append(f"firmware up to {max(high, key=check_updates.number)}")
        out.append(readers + (f" ({', '.join(limits)})" if limits else ""))
    text = "; ".join(out)
    return text[:1].upper() + text[1:]


def row(app, date, count, feedback):
    name, summary = english(app["name"]), english(app["summary"])
    description = english(app.get("description", {}))
    confirmed = models(app, feedback.get("works", {}), feedback.get("firmware", {}))
    shots = sorted(glob.glob(os.path.join(root, "catalog", "shots", app["id"] + "-[0-9].png")))
    tenths, rated = rating(feedback.get("stars", []))
    average = f"{tenths // 10}.{tenths % 10}"
    facts = [("Rating", f"{average} of 5 ({rated:,} rating{'s' if rated > 1 else ''})" if rated else "nobody has rated it yet"),
             ("Runs on", runs_on(app)), ("Confirmed on", confirmed or "nobody has confirmed it yet"),
             ("Languages", languages(app.get("languages", []))), ("Version", app["version"]),
             ("Released", count.get("released", "") if count.get("version") == app["version"] else ""),
             ("Licence", app["license"]), ("Author", app["author"])]
    news = english(app["news"]) if app.get("news") else ""
    notes = count.get("notes", "") if count.get("version") == app["version"] else ""
    pictures = "".join(f'<img src="shots/{os.path.basename(p)}" alt="{e(name)}, picture {i}" loading="lazy">'
                       for i, p in enumerate(shots, 1))
    comments = "".join(f'<blockquote><p>{e(c["text"])}</p><cite>{e(" · ".join(v for v in (c["by"], c["model"] and "PB" + c["model"].upper(), c["date"]) if v))}</cite></blockquote>'
                       for c in feedback.get("comments", []))
    source = address(app["source"])
    words = " ".join([name, summary, description, app["author"], CATEGORIES[section(app)]])
    downloads = count.get("downloads")
    stars = f'<span class="stars"><i aria-hidden="true">★</i> {average} ({rated:,})</span>' if rated else ""
    return f'''<details class="app" id="{e(app["id"])}" data-category="{section(app)}" data-platforms="{e(" ".join(sorted({b["platform"] for b in app["builds"]})))}" data-downloads="{downloads or 0}" data-rating="{tenths}" data-ratings="{rated}" data-date="{date.get("updated", 0)}" data-name="{e(name.lower())}" data-words="{e(words.lower())}">
<summary><img src="icons/{e(app["id"])}.png" width="64" height="64" alt=""><span class="what"><b>{e(name)}</b><span>{e(summary)}</span></span><span class="number">{f"<b>{downloads:,}</b> downloads" if downloads else ""}{stars}</span></summary>
<div class="more"><div class="text">{paragraphs(description if description != summary else "")}{f"<h4>New in version {e(app['version'])}</h4>" + paragraphs(news or notes) if news or notes else ""}{comments}
{f'<p><a href="{source}">Page of the author</a></p>' if source else ""}</div>
<dl>{"".join(f"<div><dt>{k}</dt><dd>{e(v)}</dd></div>" for k, v in facts if v)}</dl>
{f'<div class="shots">{pictures}</div>' if pictures else ""}</div>
</details>'''


def icon(app):
    return os.path.join(root, "catalog", "icons", app["id"] + ".png")


def make(catalog, own, feedback, counts, target):
    apps = [a for a in stats.offered(catalog, own) if a["category"] != "system" and os.path.exists(icon(a))]
    dates = own.get("dates", {})
    apps.sort(key=lambda a: (-counts.get(a["id"], {}).get("downloads", 0), english(a["name"]).lower()))
    rows = [row(a, dates.get(a["id"], {}), counts.get(a["id"], {}), feedback.get(a["id"], {})) for a in apps]
    used = [c for c in CATEGORIES if any(section(a) == c for a in apps)]
    chips = "".join(f'<button type="button" data-category="{c}">{e(CATEGORIES[c])}</button>' for c in used)
    rated = any(rating(feedback.get(a["id"], {}).get("stars", []))[1] for a in apps)
    by_rating = '      <option value="rating">Best rated</option>\n' if rated else ""
    with open(os.path.join(root, "tools", "site.html"), encoding="utf-8") as f:
        page = string.Template(f.read()).substitute(
            address=ADDRESS, count=len(apps), rows="\n".join(rows), chips=chips, by_rating=by_rating, version=e(catalog.get("version", "")),
            market=e(next((a["version"] for a in catalog["apps"] if a["id"] == "market"), "")))
    for folder in ("icons", "shots", "images"):
        os.makedirs(os.path.join(target, folder), exist_ok=True)
    for a in apps:
        shutil.copy(icon(a), os.path.join(target, "icons"))
        for p in glob.glob(os.path.join(root, "catalog", "shots", a["id"] + "-[0-9].png")):
            shutil.copy(p, os.path.join(target, "shots"))
    for name in ("icon", "home-en", "list-en", "detail-en", "share"):
        shutil.copy(os.path.join(root, "docs", "images", name + ".png"), os.path.join(target, "images"))
    with open(os.path.join(target, "index.html"), "w", encoding="utf-8", newline="\n") as f:
        f.write(page)
    with open(os.path.join(target, "sitemap.xml"), "w", encoding="utf-8", newline="\n") as f:
        f.write(f'<?xml version="1.0" encoding="UTF-8"?>\n<urlset xmlns="http://www.sitemaps.org/schemas/sitemap/0.9">'
                f"<url><loc>{ADDRESS}</loc></url></urlset>\n")


def main(folder, target):
    def read(name):
        path = os.path.join(folder, name)
        return own_updates.load(path) if os.path.exists(path) else {}
    make(own_updates.load(os.path.join(root, "catalog", "catalog.json")), read("own.json"), read("feedback.json").get("apps", {}),
         read("stats.json").get("apps", {}), target)


if __name__ == "__main__":
    main(*sys.argv[1:3])
