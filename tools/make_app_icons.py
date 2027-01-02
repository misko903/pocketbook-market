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
    "miniflux-reader": '<path d="M14 14H86V86H14ZM27 68V34L41 52L55 34V68M65 34H75M65 51H75M65 68H75"/>',
    "opds-client": '<path d="M50 28C41 19 26 16 10 18V74C26 72 41 75 50 84C59 75 74 72 90 74V18C74 16 59 19 50 28V84"/>'
                   '<path d="M77 75L91 90"/><circle cx="67" cy="63" r="15"/>',
    "pb-mahjong": '<path d="M24 22L16 14H66L74 22M24 22L16 14V78L24 86"/><rect x="24" y="22" width="58" height="64" rx="5"/>'
                  '<circle cx="53" cy="54" r="19"/><circle cx="53" cy="54" r="7"/><path d="M53 35V47M53 61V73M34 54H46M60 54H72"/>',
    "pb-terminal": '<rect x="10" y="17" width="80" height="66" rx="6"/><path d="M25 36L41 50L25 64M50 65H72"/>',
    "pbdoom": '<path d="M31 70a33 33 0 1 1 38 0V86H31Z"/><circle cx="37" cy="46" r="8"/><circle cx="63" cy="46" r="8"/>'
              '<path d="M50 58L45 67H55ZM43 86V77M57 86V77"/>',
    "pbanki": '<rect x="31" y="11" width="52" height="66" rx="7"/><rect x="17" y="23" width="52" height="66" rx="7"/><path d="M30 44H56M30 56H56M30 68H46"/>',
    "plop-reader": '<path d="M18 11H82V89H18ZM30 47H70M30 61H70M30 75H56"/><path d="M52 11H70V39L61 31L52 39Z"/>',
    "pocketbeam": '<path d="M36 67H27a17 17 0 0 1-2-34a25 25 0 0 1 48-5a19.5 19.5 0 0 1 2 39H64M50 46V88M37 75L50 88L63 75"/>',
    "pocketchat": '<path d="M21 13H79a10 10 0 0 1 10 10V59a10 10 0 0 1-10 10H48L28 87V69H21a10 10 0 0 1-10-10V23a10 10 0 0 1 10-10Z"/>'
                  '<path d="M30 34H70M30 49H56"/>',
    "pocketpuzzles": '<path d="M12 34H34a10 10 0 1 1 17 0H73V54a10 10 0 1 1 0 17V91H51a10 10 0 1 0-17 0H12V71a10 10 0 1 0 0-17Z"/>',
    "reading-stats": '<path d="M13 12V87H90M25 69L42 47L58 58L82 25"/><circle cx="25" cy="69" r="4"/><circle cx="42" cy="47" r="4"/>'
                     '<circle cx="58" cy="58" r="4"/><circle cx="82" cy="25" r="4"/>',
    "simple-news-feed": '<path d="M16 17a67 67 0 0 1 67 67M16 41a43 43 0 0 1 43 43"/><circle cx="24" cy="76" r="8"/>',
    "songbook": '<path d="M20 10H63L80 27V90H20ZM63 10V27H80M43 68V41L62 36V63"/><circle cx="37" cy="68" r="6"/><circle cx="56" cy="63" r="6"/>',
    "nextcloud": '<circle cx="50" cy="50" r="19"/><circle cx="19" cy="50" r="11"/><circle cx="81" cy="50" r="11"/>',
    "zim-reader": '<circle cx="50" cy="50" r="38"/><ellipse cx="50" cy="50" rx="17" ry="38"/><path d="M12 50H88M18 30H82M18 70H82"/>',
    "tic-tac-toe": '<path d="M37 12V88M63 12V88M12 37H88M12 63H88M17 17L31 31M31 17L17 31M69 69L83 83M83 69L69 83"/><circle cx="50" cy="50" r="7.5"/>',
    "pbtetris": '<path d="M31 12H69V31H50V50H31ZM50 12V31H31M12 69H50V88H12ZM31 69V88M50 69H88V88H50M69 50H88V88M69 50V88"/>',
    "remoteink": '<rect x="10" y="16" width="62" height="46" rx="5"/><path d="M41 62V80M24 80H48"/><rect x="56" y="38" width="33" height="48" rx="5"/><path d="M64 50H81M64 59H81M64 68H75"/>',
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
