"""The categories of the applications, as SECTIONS and sectionOf in src/core/catalog.cpp. Explained in docs/development.md."""
# as the form on GitHub and the web page name them: field "section"
SECTIONS = {"Games": "games", "Libraries": "library", "Readers": "readers", "News": "news", "Statistics": "stats", "Audio": "audio",
            "Files": "files", "Notes": "notes", "Tools": "tools"}
# field "category", the only one that the markets before 0.8.0 know, and the section of an application that has no other
CATEGORIES = {"games": "games", "library": "library", "audio": "audio", "reading": "readers", "tools": "tools"}


def section_of(app):
    section = app.get("section")
    return section if section in SECTIONS.values() else CATEGORIES.get(app["category"], "tools")


def category_of(section):
    return "reading" if section in ("readers", "news") else section if section in CATEGORIES else "tools"
