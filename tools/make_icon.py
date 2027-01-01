"""Draws the icon of the market, a stall with its community, with lines as thin as in the menu of PocketBook (3.6 % of
the height of the drawing): assets/icon.bmp, assets/icon_f.bmp (menu), catalog/icons/market.png, docs/images/icon.png,
src/ui/app_icon_data.inc (128x128), and for the installer for Windows tools/windows/market.ico and side.bmp.
Usage: python tools/make_icon.py   (needs Pillow and rsvg-convert)"""
import io
import os
import struct
import subprocess
from PIL import Image, ImageOps

root = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
STRIPES, TOP, EDGE, SCALLOP, BOTTOM = 4, 10, 27, 9, 90
top = [19 + 62 * i / STRIPES for i in range(STRIPES + 1)]
edge = [9.5 + 81 * i / STRIPES for i in range(STRIPES + 1)]
half = (edge[1] - edge[0]) / 2

# a striped roof with a border of scallops
awning = f"M{top[0]} {TOP}H{top[-1]}L{edge[-1]} {EDGE}H{edge[0]}Z"
awning += "".join(f"M{t} {TOP}L{e} {EDGE}" for t, e in zip(top[1:-1], edge[1:-1]))
awning += "".join(f"M{e} {EDGE}a{half} {SCALLOP} 0 0 0 {2 * half} 0" for e in edge[:-1])
wall = EDGE + SCALLOP + 0.3
stall = f"M18 {wall}V{BOTTOM}H82V{wall}"
people = f"M50 52a6.8 6.8 0 1 0 .01 0M36.5 {BOTTOM}V83.5a13.5 13.5 0 0 1 27 0V{BOTTOM}"
people += f"M32 60a4.8 4.8 0 1 0 .01 0M25.5 {BOTTOM}V83q0-6.5 6.5-6.5"
people += f"M68 60a4.8 4.8 0 1 0 .01 0M74.5 {BOTTOM}V83q0-6.5-6.5-6.5"
SVG = (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100"><path d="{awning}{stall}{people}" fill="none" '
       'stroke="#000" stroke-width="3" stroke-linecap="round" stroke-linejoin="round"/></svg>')


def draw(size):
    png = subprocess.run(["rsvg-convert", "-w", str(size), "-h", str(size), "-b", "white"], input=SVG.encode(),
                         check=True, stdout=subprocess.PIPE).stdout
    return Image.open(io.BytesIO(png)).convert("L")


def draw_color(size):
    """The icon of a program on a computer: the stall filled with colours, as thin lines are lost there. Small ones
    have fewer stripes and one person only."""
    small = size < 40
    stripes, line = (3, 7) if small else (5, 4)
    upper = [22 + 56 * i / stripes for i in range(stripes + 1)]
    lower = [12 + 76 * i / stripes for i in range(stripes + 1)]
    r = (lower[1] - lower[0]) / 2
    parts = '<rect width="100" height="100" rx="20" fill="#ffce1f"/>'
    parts += f'<path d="M20 44V84H80V44" fill="#fff" stroke="#111" stroke-width="{line}" stroke-linejoin="round"/>'
    for i in range(stripes):
        parts += (f'<path d="M{upper[i]} 16H{upper[i + 1]}L{lower[i + 1]} 38a{r} {r * 1.1} 0 0 1 {-2 * r} 0Z" '
                  f'fill="{"#d93025" if i % 2 == 0 else "#fff"}" stroke="#111" stroke-width="{line}" stroke-linejoin="round"/>')
    people = [(50, 8.5, 14)] if small else [(33, 4.8, 8), (67, 4.8, 8), (50, 7, 12)]
    for x, head, body in people:
        top = 84 - body * (1.1 if small else 1.3)
        parts += (f'<path d="M{x - body} 84V{top + body * .6}a{body} {body * .8} 0 0 1 {2 * body} 0V84Z" fill="#111" stroke="#fff" stroke-width="1.5"/>'
                  f'<circle cx="{x}" cy="{top - head * .9}" r="{head}" fill="#111" stroke="#fff" stroke-width="1.5"/>')
    svg = f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 100 100">{parts}</svg>'
    png = subprocess.run(["rsvg-convert", "-w", str(size), "-h", str(size)], input=svg.encode(), check=True,
                         stdout=subprocess.PIPE).stdout
    return Image.open(io.BytesIO(png)).convert("RGBA")


def ico(images):
    """One .ico of them all, each drawn for its size; bitmaps, and PNG only for 128 points and more."""
    entries, data = b"", b""
    for image in images:
        n = image.width
        if n >= 128:
            out = io.BytesIO()
            image.save(out, "PNG", optimize=True)
            body = out.getvalue()
        else:
            flipped = ImageOps.flip(image)
            alpha = flipped.getchannel("A")
            row = (n + 31) // 32 * 4  # the mask for old programs: 1 where nothing is drawn
            mask = b"".join(int("".join("0" if alpha.getpixel((x, y)) else "1" for x in range(n)).ljust(row * 8, "0"), 2)
                            .to_bytes(row, "big") for y in range(n))
            pixels = flipped.tobytes("raw", "BGRA") + mask
            body = struct.pack("<IiiHHIIiiII", 40, n, 2 * n, 1, 32, 0, len(pixels), 0, 0, 0, 0) + pixels
        entries += struct.pack("<4B2H2I", n % 256, n % 256, 0, 0, 1, 32, len(body), 6 + 16 * len(images) + len(data))
        data += body
    return struct.pack("<3H", 0, 1, len(images)) + entries + data


if __name__ == "__main__":
    icon = draw(100)
    icon.save(os.path.join(root, "assets/icon.bmp"))
    icon.save(os.path.join(root, "catalog/icons/market.png"), optimize=True)
    icon.save(os.path.join(root, "docs/images/icon.png"), optimize=True)
    ImageOps.invert(icon).save(os.path.join(root, "assets/icon_f.bmp"))
    data = draw(128).tobytes()
    with open(os.path.join(root, "src/ui/app_icon_data.inc"), "w", newline="\n") as f:
        f.write("// Generated by tools/make_icon.py\n{\n")
        for i in range(0, len(data), 32):
            f.write(",".join(map(str, data[i:i + 32])) + ",\n")
        f.write("},\n")
    with open(os.path.join(root, "tools/windows/market.ico"), "wb") as f:
        f.write(ico([draw_color(n) for n in (16, 20, 24, 32, 40, 48, 64, 96, 128, 256)]))
    side = Image.new("RGB", (328, 628), "white")  # twice the 164x314 of NSIS, for dense screens
    tile = draw_color(232)
    side.paste(tile, (48, 198), tile)
    side.quantize(64).save(os.path.join(root, "tools/windows/side.bmp"))
