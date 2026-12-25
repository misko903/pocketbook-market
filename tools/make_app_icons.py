"""Draws the icons of the applications into catalog/icons/<id>.png (100x100, gray) from Material Design Icons.
Usage: python tools/make_app_icons.py <folder svg of @mdi/svg>     (needs Pillow and rsvg-convert)
An application whose id is not listed below needs its own catalog/icons/<id>.png."""
import io
import os
import subprocess
import sys

from PIL import Image

ICONS = {
    "abs-client": "headphones", "brogue": "sword-cross", "everyday-apps": "view-grid-outline", "hassframe": "home-automation",
    "inkrss": "rss", "inkshelf": "bookshelf", "pocketdeck": "bookmark-multiple-outline",
    "pocketpuzzles": "puzzle-outline", "reading-stats": "chart-line", "storyback": "book-clock-outline",
    "koreader": "book-open-page-variant-outline", "pocketbook-statistics": "chart-bar", "teleink": "send-outline",
    "pocketbeam": "cloud-download-outline", "taranis": "weather-partly-cloudy", "inkstation": "train", "game2048": "numeric-2-box-multiple-outline",
    "songbook": "guitar-acoustic", "opds-client": "book-search-outline", "inktoday": "alphabet-cyrillic", "tutti": "trumpet",
}
target = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "catalog", "icons")
os.makedirs(target, exist_ok=True)
for app, name in ICONS.items():
    png = subprocess.run(["rsvg-convert", "-w", "88", "-h", "88", "-b", "white",
                          os.path.join(sys.argv[1], name + ".svg")], check=True, stdout=subprocess.PIPE).stdout
    icon = Image.new("L", (100, 100), 255)
    icon.paste(Image.open(io.BytesIO(png)).convert("L"), (6, 6))
    icon.save(os.path.join(target, app + ".png"))
