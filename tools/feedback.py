"""Puts what users say about the applications together for the market: .github/workflows/feedback.yml.

Usage: GH_TOKEN=... python3 tools/feedback.py <owner/repo> <feedback.json to write> <votes.json to read and write> [own.json]
Reads the forms "It works for me" (label "works") and "Comment" (label "comment"). A confirmation counts by itself, once
for each account, application and model. A text is shown only when the owner gave the form the label "approved" and its
author has not edited it since; after an edit the label is taken away. A form closed as not planned does not count.
The market also sends confirmations itself, without an account, as messages to WORKS_URL (confirmation in src/core/view.h),
which keeps them for 12 hours; votes.json holds those taken over:
{application: {model: {identifier: {firmware, version}}}}. Anybody can write
there, so every message is checked and one run takes over at most MAX_NEW for an application and model. A reader takes its
confirmation back with "undo": the key of which the public identifier is a hash, so nobody else can do it.
The stars come the same way (rating in src/core/view.h), with "format" 2; stars.json next to votes.json holds them:
{application: {identifier: {stars, model, version}}}. A change brings the key of the stars it replaces.
Confirmations from elsewhere, such as Reddit, are written by hand into catalog/confirmed.json.
What is done with gets closed, so the open ones are those that wait for the owner.
The file is not signed: the readers only show it, as plain text (addFeedback in src/core/catalog.h).
"""
import glob, hashlib, json, os, re, sys, unicodedata, urllib.request

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
FIELDS = ("Application", "Reader model", "Firmware", "Version of the application", "Comment")
MAX_TEXT, MAX_COMMENTS = 400, 20
WORKS_URL = "https://ntfy.sh/pb-community-market-works"  # as in src/core/brand.h
MAX_NEW, MAX_VOTES, MAX_RATINGS, MAX_ANSWER = 5, 500, 5000, 10_000_000
QUERY = """query($owner: String!, $name: String!, $after: String) {
  repository(owner: $owner, name: $name) {
    issues(first: 100, after: $after, labels: ["works", "comment"], orderBy: {field: CREATED_AT, direction: ASC}) {
      pageInfo { hasNextPage endCursor }
      nodes {
        number state stateReason body createdAt lastEditedAt
        author { login } editor { login }
        labels(first: 20) { nodes { name } }
        timelineItems(last: 20, itemTypes: [LABELED_EVENT]) {
          nodes { ... on LabeledEvent { createdAt label { name } } }
        }
      }
    }
  }
}"""


def request(method, url, data):
    r = urllib.request.Request("https://api.github.com/" + url, json.dumps(data).encode(), method=method, headers={
        "Authorization": "Bearer " + os.environ["GH_TOKEN"], "User-Agent": "pocketbook-market",
        "Accept": "application/vnd.github+json"})
    with urllib.request.urlopen(r, timeout=60) as answer:
        return json.loads(answer.read() or b"null")


def issues(repo):
    owner, name = repo.split("/")
    after, out = None, []
    while True:
        answer = request("POST", "graphql", {"query": QUERY, "variables": {"owner": owner, "name": name, "after": after}})
        if answer.get("errors"):
            sys.exit(json.dumps(answer["errors"]))
        page = answer["data"]["repository"]["issues"]
        out += page["nodes"]
        if not page["pageInfo"]["hasNextPage"]:
            return out
        after = page["pageInfo"]["endCursor"]


def fields(body):
    out = {}
    for part in re.split(r"^### (?=(?:" + "|".join(FIELDS) + r")[ \t]*$)", (body or "").replace("\r", ""), flags=re.M)[1:]:
        label, _, value = part.partition("\n")
        value = value.strip()
        out.setdefault(label.strip(), "" if value == "_No response_" else value)
    return out


def plain(text, limit):
    """One paragraph without control and invisible characters."""
    text = "".join(" " if c.isspace() else c for c in text if c.isspace() or unicodedata.category(c)[0] != "C")
    text = re.sub(r" +", " ", text).strip()
    return text if len(text) <= limit else text[:limit - 1].rstrip() + "…"


def model(form):
    """As deviceFrom in src/core/catalog.cpp: "U743K3.6.10.1" is the model "743k3"."""
    m = re.match(r"\D{0,3}(\d{3,4}(?:K3|-\d)?)\.\d", form.get("Firmware", ""), re.I) or \
        re.search(r"(?<!\d)(\d{3,4}(?:K3|-\d)?)(?!\d)", form.get("Reader model", ""), re.I)
    return m[1].lower() if m else ""


def names(own_path=""):
    """The applications by their ids and names; also those that only the robot has added so far, from its own.json."""
    out = {}
    if os.path.exists(own_path):
        with open(own_path, encoding="utf-8") as f:
            for app in json.load(f).get("added", []):
                out.update({name.casefold(): app["id"] for name in [app["id"], *app["name"].values()]})
    for path in glob.glob(os.path.join(root, "catalog", "apps", "*.json")):
        with open(path, encoding="utf-8") as f:
            app = json.load(f)
        for name in [app["id"], *app["name"].values()]:
            out[name.casefold()] = app["id"]
    return out


def messages():
    """The texts sent by the readers; without the service only those taken over before count."""
    try:
        r = urllib.request.Request(WORKS_URL + "/json?poll=1", headers={"User-Agent": "pocketbook-market"})
        with urllib.request.urlopen(r, timeout=60) as answer:
            lines = answer.read(MAX_ANSWER).decode("utf-8", "replace").splitlines()
    except OSError as e:
        print("::warning::The confirmations of the readers could not be read:", e)
        return []
    out = []
    for line in lines:
        try:
            entry = json.loads(line)
        except ValueError:
            continue
        if isinstance(entry, dict) and entry.get("event") == "message":
            out.append(entry.get("message"))
    return out


def take(votes, texts, known):
    """Goes through the messages from the oldest one: adds the valid confirmations to votes, takes the undone ones out."""
    new, before = {}, json.dumps(votes)
    for text in texts:
        try:
            vote = json.loads(text)
        except (TypeError, ValueError, RecursionError):
            continue
        if not isinstance(vote, dict) or vote.get("format") != 1:
            continue
        app, reader, firmware, number, version = (
            vote.get(k) if isinstance(vote.get(k), str) else "" for k in ("app", "model", "firmware", "id", "version"))
        if app not in known.values() or not re.fullmatch(r"[0-9]{3,4}(k3|-[0-9])?", reader) or \
                not re.fullmatch(r"6(\.[0-9]{1,6}){1,3}", firmware) or not re.fullmatch(r"[0-9a-f]{16}", number):
            continue
        numbers = votes.setdefault(app, {}).setdefault(reader, {})
        if "undo" in vote:
            if hashlib.sha256(str(vote["undo"]).encode("utf-8", "replace")).hexdigest()[:16] == number and number in numbers:
                del numbers[number]
        elif number not in numbers and new.get((app, reader), 0) < MAX_NEW and len(numbers) < MAX_VOTES:
            numbers[number] = {"firmware": firmware, "version": version if re.fullmatch(r"[\w.+-]{1,20}", version, re.A) else ""}
            new[app, reader] = new.get((app, reader), 0) + 1
    return json.dumps(votes) != before


def take_stars(ratings, texts, known):
    """The same for the stars. The messages come again for 12 hours, so the result must not depend on how often."""
    new, before = {}, json.dumps(ratings)
    for text in texts:
        try:
            rating = json.loads(text)
        except (TypeError, ValueError, RecursionError):
            continue
        if not isinstance(rating, dict) or rating.get("format") != 2:
            continue
        app, reader, firmware, number, version = (
            rating.get(k) if isinstance(rating.get(k), str) else "" for k in ("app", "model", "firmware", "id", "version"))
        stars = rating.get("stars")
        if app not in known.values() or not re.fullmatch(r"[0-9]{3,4}(k3|-[0-9])?", reader) or type(stars) is not int or \
                not 0 <= stars <= 5 or not re.fullmatch(r"6(\.[0-9]{1,6}){1,3}", firmware) or not re.fullmatch(r"[0-9a-f]{16}", number):
            continue
        numbers = ratings.setdefault(app, {})
        old = hashlib.sha256(str(rating["replaces"]).encode("utf-8", "replace")).hexdigest()[:16] if "replaces" in rating else ""
        replaced = numbers.pop(old, None) if old != number else None
        if not stars or number in numbers:
            continue
        if replaced or (new.get((app, reader), 0) < MAX_NEW and len(numbers) < MAX_RATINGS):
            numbers[number] = {"stars": stars, "model": reader,
                               "version": version if re.fullmatch(r"[\w.+-]{1,20}", version, re.A) else ""}
            if not replaced:
                new[app, reader] = new.get((app, reader), 0) + 1
    return json.dumps(ratings) != before


def add_stars(result, ratings, known):
    """How many gave 1, 2 … 5 stars, into the contents of feedback.json."""
    for app, numbers in ratings.items():
        given = [r["stars"] for r in numbers.values()]
        if given and app in known.values():
            result["apps"].setdefault(app, {})["stars"] = [given.count(n) for n in range(1, 6)]
    result["apps"] = dict(sorted(result["apps"].items()))


def add(elsewhere, votes):
    out = {app: dict(works) for app, works in elsewhere.items()}
    for app, readers in votes.items():
        for reader, numbers in readers.items():
            if numbers:
                works = out.setdefault(app, {})
                works[reader] = works.get(reader, 0) + len(numbers)
    return out


def short(firmware):
    """The part of a firmware that matters: "6.10.3425" -> "6.10"."""
    m = re.search(r"(?<![\d.])6\.\d{1,3}(?!\d)", re.sub(r"^\D{0,3}\d{3,4}(K3|-\d)?\.", "", firmware, flags=re.I))
    return m[0] if m else ""


def collect(found, known, elsewhere=None, votes=None):
    """(contents of feedback.json, {number: what to do with the issue: "close" or "again"})

    elsewhere: confirmations that did not come through the forms, {application: {model: how many users}}
    votes: those sent by the readers, counted in elsewhere already; here for the firmware"""
    counted, comments, todo = set(), {}, {}
    firmware = {(app, reader, short(v["firmware"])) for app, readers in (votes or {}).items()
                for reader, sent in readers.items() for v in sent.values()}
    for issue in found:
        if issue["stateReason"] == "NOT_PLANNED" and issue["state"] == "CLOSED":
            continue
        form = fields(issue["body"])
        app = known.get(plain(form.get("Application", ""), 100).casefold())
        if not app:
            continue  # left open for the owner
        labels = {n["name"] for n in issue["labels"]["nodes"]}
        login = (issue["author"] or {}).get("login", "")  # empty: a deleted account
        reader, text = model(form), plain(form.get("Comment", ""), MAX_TEXT)
        if "works" in labels and reader and login:
            counted.add((app, reader, login))
            firmware.add((app, reader, short(form.get("Firmware", ""))))
        approved = [e["createdAt"] for e in issue["timelineItems"]["nodes"] if (e.get("label") or {}).get("name") == "approved"]
        edited = issue["lastEditedAt"]
        if "approved" in labels and edited and (not approved or approved[-1] < edited):
            todo[issue["number"]] = "again"
        elif "approved" in labels and text:
            entry = {"by": login, "date": issue["createdAt"][:10], "model": reader,
                     "version": plain(form.get("Version of the application", ""), 20), "text": text}
            comments.setdefault(app, []).append(entry)
        done = "approved" in labels or ("works" in labels and reader and not text)
        if done and issue["state"] == "OPEN" and issue["number"] not in todo:
            todo[issue["number"]] = "close"
    apps = {app: {"works": dict(works)} for app, works in (elsewhere or {}).items() if app in known.values()}
    for app, reader, _ in sorted(counted):
        works = apps.setdefault(app, {}).setdefault("works", {})
        works[reader] = works.get(reader, 0) + 1
    for app, reader, number in sorted(firmware, key=lambda f: (f[:2], [int(n) for n in f[2].split(".") if n])):
        if number and app in apps:  # not in "works", where the released markets take only numbers
            apps[app].setdefault("firmware", {}).setdefault(reader, []).append(number)
    for app, entries in comments.items():
        apps.setdefault(app, {})["comments"] = entries[::-1][:MAX_COMMENTS]  # the newest first
    return {"format": 1, "apps": dict(sorted(apps.items()))}, todo


def main(repo, target, votes_path, own_path=""):
    votes, ratings, known = {}, {}, names(own_path)
    stars_path = os.path.join(os.path.dirname(votes_path), "stars.json")
    if os.path.exists(votes_path):
        with open(votes_path, encoding="utf-8") as f:
            votes = json.load(f)
    if os.path.exists(stars_path):
        with open(stars_path, encoding="utf-8") as f:
            ratings = json.load(f)
    sent = messages()
    print("Something new from the readers:", take(votes, sent, known), take_stars(ratings, sent, known))
    with open(stars_path, "w", encoding="utf-8", newline="\n") as f:
        f.write(json.dumps(ratings, indent=1, sort_keys=True) + "\n")
    with open(votes_path, "w", encoding="utf-8", newline="\n") as f:
        f.write(json.dumps(votes, indent=1, sort_keys=True) + "\n")
    with open(os.path.join(root, "catalog", "confirmed.json"), encoding="utf-8") as f:
        result, todo = collect(issues(repo), known, add(json.load(f), votes), votes)
    add_stars(result, ratings, known)
    with open(target, "w", encoding="utf-8", newline="\n") as f:
        f.write(json.dumps(result, ensure_ascii=False, indent=1) + "\n")
    for number, what in todo.items():
        address = f"repos/{repo}/issues/{number}"
        if what == "again":
            request("DELETE", address + "/labels/approved", {})
            request("PATCH", address, {"state": "open"})
        else:
            request("PATCH", address, {"state": "closed", "state_reason": "completed"})
        print(number, what)
    print(len(result["apps"]), "applications with feedback")


if __name__ == "__main__":
    main(*sys.argv[1:5])
