"""Draws the icons of the applications into catalog/icons/<id>.png (100x100, gray).
An application that has an icon of its own keeps it: the file is taken from its source (OWN below, the package or
the repository unpacked into <folder>/<id>). The others get a drawing from here, with lines as thin as in the menu of
PocketBook (see make_icon.py). Those of brogue and knihovnicek come from their repositories.
Usage: python tools/make_app_icons.py [<folder>]     (needs Pillow and rsvg-convert; without the folder only the drawings)"""
import io
import os
import subprocess
import sys

from PIL import Image, ImageOps

# id: file in the source, the height it is given of 100
OWN = {
    "inkrss": ("app/third_party/inkrss/logo.svg", 56), "inktoday": ("app/third_party/inktoday/logo.svg", 60),
    "koreader": ("resources/koreader.svg", 88), "pocketbook-statistics": ("qt/qml/pocketbook-statistics.bmp", 78),
    "pocketdeck": ("assets/icon.svg", 88), "storyback": ("assets/launcher/storyback.bmp", 80),
    "inkcanvas": ("assets/desktop_app_inkcanvas.bmp", 88), "mmiv": ("packaging/icons/mmiv.bmp", 88),
    "pbnotes": ("applications/icons/pbnotes.bmp", 84), "pokopds": ("docs/assets/pokopds-mark.svg", 80),
    "taranis": ("icons/icon_taranis.bmp", 60), "teleink": ("docs/icon.png", 84), "tutti": ("docs/brand/pocketbook/tutti.bmp", 88),
}

DRAWN = {
    "abs-client": '<path d="M13 62V50a37 37 0 0 1 74 0V62"/><rect x="13" y="56" width="15" height="30" rx="5"/>'
                  '<rect x="72" y="56" width="15" height="30" rx="5"/>',
    "easy-connect": '<path d="M9 39a58 58 0 0 1 82 0M22 53a40 40 0 0 1 56 0M35 67a22 22 0 0 1 30 0"/><circle cx="50" cy="81" r="5"/>',
    "everyday-apps": '<rect x="13" y="13" width="31" height="31" rx="4"/><rect x="56" y="13" width="31" height="31" rx="4"/>'
                     '<rect x="13" y="56" width="31" height="31" rx="4"/><circle cx="71.5" cy="71.5" r="15.5"/>',
    "game2048": '<rect x="13" y="13" width="74" height="74" rx="7"/><path d="M36 41a14 14 0 1 1 25 9L36 73H64"/>',
    "hassframe": '<path d="M9 50L50 12L91 50M20 40V88H80V40M50 88V52M50 74L35 65M50 82L66 70"/><circle cx="50" cy="46" r="5.5"/>'
                 '<circle cx="31" cy="62" r="5"/><circle cx="70" cy="66" r="5"/>',
    "inkshelf": '<path d="M9 87H91"/><rect x="16" y="27" width="15" height="60"/><rect x="31" y="40" width="12" height="47"/>'
                '<rect x="43" y="19" width="16" height="68"/><rect x="66" y="32" width="13" height="55" transform="rotate(-13 72 87)"/>'
                '<path d="M16 37H31M16 77H31M43 31H59M43 75H59"/>',
    "inkstation": '<rect x="23" y="11" width="54" height="63" rx="11"/><path d="M23 48H77M50 25V48M23 25H77M34 74L22 91M66 74L78 91M28 83H72"/>'
                  '<circle cx="35.5" cy="61" r="4.5"/><circle cx="64.5" cy="61" r="4.5"/>',
    "opds-client": '<path d="M50 28C41 19 26 16 10 18V74C26 72 41 75 50 84C59 75 74 72 90 74V18C74 16 59 19 50 28V84"/>'
                   '<path d="M77 75L91 90"/><circle cx="67" cy="63" r="15"/>',
    "pocketbeam": '<path d="M36 67H27a17 17 0 0 1-2-34a25 25 0 0 1 48-5a19.5 19.5 0 0 1 2 39H64M50 46V88M37 75L50 88L63 75"/>',
    "pocketchat": '<path d="M21 13H79a10 10 0 0 1 10 10V59a10 10 0 0 1-10 10H48L28 87V69H21a10 10 0 0 1-10-10V23a10 10 0 0 1 10-10Z"/>'
                  '<path d="M30 34H70M30 49H56"/>',
    "pocketpuzzles": '<path d="M12 34H34a10 10 0 1 1 17 0H73V54a10 10 0 1 1 0 17V91H51a10 10 0 1 0-17 0H12V71a10 10 0 1 0 0-17Z"/>',
    "reading-stats": '<path d="M13 12V87H90M25 69L42 47L58 58L82 25"/><circle cx="25" cy="69" r="4"/><circle cx="42" cy="47" r="4"/>'
                     '<circle cx="58" cy="58" r="4"/><circle cx="82" cy="25" r="4"/>',
    "songbook": '<path d="M20 10H63L80 27V90H20ZM63 10V27H80M43 68V41L62 36V63"/><circle cx="37" cy="68" r="6"/><circle cx="56" cy="63" r="6"/>',
}


def render(svg, *size):
    png = subprocess.run(["rsvg-convert", *size, "-b", "white"], input=svg, check=True, stdout=subprocess.PIPE).stdout
    return Image.open(io.BytesIO(png)).convert("L")


def drawing(body, stroke=3):
    svg = (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100"><g fill="#fff" stroke="#000" stroke-width="{stroke}" '
           f'stroke-linecap="round" stroke-linejoin="round">{body}</g></svg>')
    return svg.encode()


def own(path, height):
    with open(path, "rb") as f:
        data = f.read()
    return framed(render(data, "-h", "400") if path.endswith(".svg") else Image.open(io.BytesIO(data)), height)


def framed(picture, height):
    """The picture on a white square of 100 points."""
    icon = Image.new("RGBA", picture.size, "white")
    icon.alpha_composite(picture.convert("RGBA"))
    icon = icon.convert("L")
    icon = icon.crop(ImageOps.invert(icon).point(lambda p: 255 if p > 16 else 0).getbbox())  # without its margin
    scale = min(height / icon.height, 90 / icon.width)
    icon = icon.resize((round(icon.width * scale), round(icon.height * scale)), Image.LANCZOS)
    out = Image.new("L", (100, 100), 255)
    out.paste(icon, ((100 - icon.width) // 2, (100 - icon.height) // 2))
    return out


if __name__ == "__main__":
    target = os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))), "catalog", "icons")
    for app, body in DRAWN.items():
        render(drawing(body), "-w", "100", "-h", "100").save(os.path.join(target, app + ".png"), optimize=True)
    if len(sys.argv) > 1:
        for app, (name, height) in OWN.items():
            own(os.path.join(sys.argv[1], app, name), height).save(os.path.join(target, app + ".png"), optimize=True)
