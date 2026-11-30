#!/usr/bin/env python3
"""make_art.py <fonts dir> <banner picture> <social picture> <out dir>: the README's art, in the style of the
NFS Most Wanted 2012 port's. make_art.py steps <fonts dir> <out dir>: only the install steps. make_art.py thanks
<fonts dir> <out dir>: only the downloads milestone's thank-you.

  banner.jpg            2560x800, the title over a frame of the game fading into the dark
  social-preview.jpg    1280x640, for GitHub's social preview (Settings, General, Social preview)
  install-steps.png     2400x760, the four install steps (and install-steps.es.png, in Spanish)
  thanks-1000.jpg       2400x720, the thank-you for 1,000 downloads (and thanks-1000.es.jpg, in Spanish)

The pictures are frames from the port's PC test build (cap/gl_*.tga). The font is Barlow Condensed (SIL Open Font
License 1.1), not included: the fonts dir holds BarlowCondensed-<weight>-<normal|italic>.ttf, e.g. from the
@fontsource/barlow-condensed package converted with fontTools."""
import os
import sys

from PIL import Image, ImageDraw, ImageEnhance, ImageFilter, ImageFont

BG = (10, 13, 24)          # night navy, near black
PANEL = (20, 25, 40)
LINE = (52, 60, 84)
RED = (220, 30, 46)
WHITE = (255, 255, 255)
LIGHT = (222, 226, 236)
GRAY = (150, 158, 178)

FONTS = ""


def font(weight, italic, size):
    return ImageFont.truetype(os.path.join(FONTS, f"BarlowCondensed-{weight}-{'italic' if italic else 'normal'}.ttf"), size)


def spaced(d, xy, text, f, fill, spacing):
    x, y = xy
    for ch in text:
        d.text((x, y), ch, font=f, fill=fill)
        x += d.textlength(ch, font=f) + spacing
    return x


def frame_picture(path, w, h, crop_top=0.0, crop_bottom=0.0, crop_left=0.0, crop_right=0.0):
    """the game frame cut to its region of interest and scaled to cover w x h"""
    im = Image.open(path).convert("RGB")
    W, H = im.size
    im = im.crop((int(W * crop_left), int(H * crop_top), int(W * (1 - crop_right)), int(H * (1 - crop_bottom))))
    s = max(w / im.width, h / im.height)
    im = im.resize((int(im.width * s + 0.5), int(im.height * s + 0.5)), Image.LANCZOS)
    x, y = (im.width - w) // 2, (im.height - h) // 2
    im = im.crop((x, y, x + w, y + h))
    im = im.filter(ImageFilter.UnsharpMask(radius=2, percent=60, threshold=2))
    return ImageEnhance.Contrast(ImageEnhance.Color(im).enhance(1.08)).enhance(1.05)


def fade_mask(w, h, start, end, power=1.6):
    """0 left of start, 255 right of end, eased between"""
    m = Image.new("L", (w, h))
    row = []
    for x in range(w):
        t = min(max((x - start) / max(end - start, 1), 0.0), 1.0)
        row.append(int(255 * (t ** power)))
    line = Image.new("L", (w, 1))
    line.putdata(row)
    return line.resize((w, h))


def vignette(img, strength=0.55):
    """darker toward the top and bottom edges"""
    w, h = img.size
    m = Image.new("L", (1, h))
    m.putdata([int(255 * strength * (abs(y / (h - 1) - 0.5) * 2) ** 2.2) for y in range(h)])
    shade = Image.new("RGB", (w, h), BG)
    img.paste(shade, (0, 0), m.resize((w, h)))


def badge(d, x, y, text, f, filled, pad_x=26, h=70):
    w = int(d.textlength(text, font=f)) + 2 * pad_x
    if filled:
        d.rectangle([x, y, x + w, y + h], fill=RED)
    else:
        d.rectangle([x, y, x + w, y + h], outline=(120, 128, 150), width=2)
    bbox = d.textbbox((0, 0), text, font=f)
    d.text((x + pad_x, y + (h - (bbox[3] - bbox[1])) // 2 - bbox[1]), text, font=f, fill=WHITE)
    return x + w


# the downloads milestone, on the banner, the social preview and the thank-you
MILESTONE = {"en": "1,000+", "es": "1000+"}


def milestone_badge(d, x, y, f, pad_x=26, h=70):
    """its number in red and DOWNLOADS in white, outlined in red"""
    num, word = MILESTONE["en"], "DOWNLOADS"
    gap = d.textlength(" ", font=f)
    w = int(d.textlength(num, font=f) + gap + d.textlength(word, font=f)) + 2 * pad_x
    d.rectangle([x, y, x + w, y + h], fill=BG, outline=RED, width=2)
    bbox = d.textbbox((0, 0), num + " " + word, font=f)
    ty = y + (h - (bbox[3] - bbox[1])) // 2 - bbox[1]
    d.text((x + pad_x, ty), num, font=f, fill=RED)
    d.text((x + pad_x + d.textlength(num, font=f) + gap, ty), word, font=f, fill=WHITE)
    return x + w


def red_rule(img, y, x0, x1, thick, fade_from):
    """a red line that fades out toward x1"""
    d = ImageDraw.Draw(img)
    for x in range(x0, x1):
        t = 1.0 if x < fade_from else max(0.0, 1 - (x - fade_from) / max(x1 - fade_from, 1))
        c = tuple(int(BG[i] + (RED[i] - BG[i]) * t) for i in range(3))
        d.line([(x, y), (x, y + thick - 1)], fill=c)


def banner(picture, out):
    W, H = 2560, 800
    img = Image.new("RGB", (W, H), BG)
    pic_w = 1560
    pic = frame_picture(picture, pic_w, H, **PICTURE_CROP)
    layer = Image.new("RGB", (W, H), BG)
    layer.paste(pic, (W - pic_w, 0))
    img.paste(layer, (0, 0), fade_mask(W, H, W - pic_w - 40, W - pic_w + 640))
    vignette(img, 0.6)
    d = ImageDraw.Draw(img)
    x0 = 140
    spaced(d, (x0, 96), "UNOFFICIAL HOMEBREW PORT  ·  ORIGINAL XBOX VERSION", font(700, False, 46), RED, 9)
    d.text((x0 - 6, 150), "SPIDER-MAN 2", font=font(900, True, 268), fill=WHITE)
    x = x0
    big = font(900, True, 196)
    d.text((x, 404), "XBOX", font=big, fill=RED)
    x += int(d.textlength("XBOX", font=big)) + 34
    d.text((x, 490), "FOR NINTENDO SWITCH", font=font(700, True, 98), fill=LIGHT)
    bf = font(700, False, 40)
    by = 642
    x = badge(d, x0, by, "STATIC RECOMPILATION", bf, True) + 20
    x = badge(d, x, by, "5 LANGUAGES", bf, False) + 20
    x = badge(d, x, by, "BRING YOUR OWN COPY", bf, False) + 20
    milestone_badge(d, x, by, bf)
    red_rule(img, by + 34, 0, x0 - 24, 3, 0)
    red_rule(img, by + 100, 0, x0 + 380, 2, 60)
    red_rule(img, H - 10, 0, W, 10, int(W * 0.55))
    img.save(os.path.join(out, "banner.jpg"), quality=92)


def social(picture, out):
    W, H = 1280, 640
    img = Image.new("RGB", (W, H), BG)
    pic_w = 860
    pic = frame_picture(picture, pic_w, H, **PICTURE_CROP)
    layer = Image.new("RGB", (W, H), BG)
    layer.paste(pic, (W - pic_w, 0))
    img.paste(layer, (0, 0), fade_mask(W, H, W - pic_w - 20, W - pic_w + 420))
    vignette(img, 0.6)
    d = ImageDraw.Draw(img)
    x0 = 72
    spaced(d, (x0, 92), "UNOFFICIAL HOMEBREW PORT", font(700, False, 30), RED, 6)
    d.text((x0 - 4, 128), "SPIDER-MAN 2", font=font(900, True, 150), fill=WHITE)
    big = font(900, True, 112)
    d.text((x0, 274), "XBOX", font=big, fill=RED)
    x = x0 + int(d.textlength("XBOX", font=big)) + 20
    d.text((x, 322), "FOR NINTENDO SWITCH", font=font(700, True, 56), fill=LIGHT)
    bf = font(700, False, 27)
    x = badge(d, x0, 446, "STATIC RECOMPILATION", bf, True, 18, 50) + 14
    x = badge(d, x, 446, "BRING YOUR OWN COPY", bf, False, 18, 50) + 14
    milestone_badge(d, x, 446, bf, 18, 50)
    d.text((x0, 532), "github.com/SantiBros/SpiderMan2-2004-NX", font=font(500, False, 30), fill=GRAY)
    red_rule(img, H - 8, 0, W, 8, int(W * 0.5))
    img.save(os.path.join(out, "social-preview.jpg"), quality=92)


# the four install steps' icons, drawn as lines in a box of s pixels at (x, y)
def icon_download(d, x, y, s, c, w):
    cx = x + s / 2
    d.line([(cx, y + s * 0.08), (cx, y + s * 0.62)], fill=c, width=w)
    d.line([(cx - s * 0.24, y + s * 0.40), (cx, y + s * 0.64), (cx + s * 0.24, y + s * 0.40)], fill=c, width=w, joint="curve")
    d.line([(x + s * 0.12, y + s * 0.70), (x + s * 0.12, y + s * 0.88), (x + s * 0.88, y + s * 0.88), (x + s * 0.88, y + s * 0.70)], fill=c, width=w, joint="curve")


def icon_build(d, x, y, s, c, w):
    # a terminal window with a prompt
    d.rounded_rectangle([x + s * 0.04, y + s * 0.12, x + s * 0.96, y + s * 0.88], radius=s * 0.08, outline=c, width=w)
    d.line([(x + s * 0.04, y + s * 0.30), (x + s * 0.96, y + s * 0.30)], fill=c, width=w)
    d.line([(x + s * 0.20, y + s * 0.46), (x + s * 0.36, y + s * 0.59), (x + s * 0.20, y + s * 0.72)], fill=c, width=w, joint="curve")
    d.line([(x + s * 0.46, y + s * 0.73), (x + s * 0.74, y + s * 0.73)], fill=c, width=w)


def icon_sd(d, x, y, s, c, w):
    pts = [(x + s * 0.24, y + s * 0.06), (x + s * 0.64, y + s * 0.06), (x + s * 0.80, y + s * 0.22),
           (x + s * 0.80, y + s * 0.94), (x + s * 0.24, y + s * 0.94), (x + s * 0.24, y + s * 0.06)]
    d.line(pts, fill=c, width=w, joint="curve")
    for i in range(3):
        xx = x + s * (0.36 + i * 0.11)
        d.line([(xx, y + s * 0.18), (xx, y + s * 0.34)], fill=c, width=w)


def icon_browser(d, x, y, s, c, w):
    # a phone beside a browser window: the installer page, on either
    d.rounded_rectangle([x + s * 0.02, y + s * 0.16, x + s * 0.72, y + s * 0.80], radius=s * 0.07, outline=c, width=w)
    d.line([(x + s * 0.02, y + s * 0.32), (x + s * 0.72, y + s * 0.32)], fill=c, width=w)
    d.rounded_rectangle([x + s * 0.60, y + s * 0.34, x + s * 0.98, y + s * 0.96], radius=s * 0.07, outline=c, width=w, fill=PANEL)
    d.line([(x + s * 0.74, y + s * 0.87), (x + s * 0.84, y + s * 0.87)], fill=c, width=w)


def icon_disc(d, x, y, s, c, w):
    d.ellipse([x + s * 0.08, y + s * 0.08, x + s * 0.92, y + s * 0.92], outline=c, width=w)
    d.ellipse([x + s * 0.38, y + s * 0.38, x + s * 0.62, y + s * 0.62], outline=c, width=w)
    d.arc([x + s * 0.22, y + s * 0.22, x + s * 0.78, y + s * 0.78], 200, 250, fill=c, width=w)


def icon_play(d, x, y, s, c, w):
    d.rounded_rectangle([x + s * 0.04, y + s * 0.16, x + s * 0.96, y + s * 0.84], radius=s * 0.16, outline=c, width=w)
    d.polygon([(x + s * 0.42, y + s * 0.34), (x + s * 0.42, y + s * 0.66), (x + s * 0.66, y + s * 0.50)], outline=c, width=w)


STEPS = {
    "en": [("OPEN", [("the ", 0), ("installer page", 1), (" on your phone or computer (the link is at the top of this page)", 0)], icon_browser),
           ("UNLOCK", [("choose your disc image or ", 0), ("default.xbe", 1), (", then download the ", 0), ("SD zip", 1), (" the port is in", 0)], icon_disc),
           ("COPY TO SD", [("unzip it to the SD card, and put your game in ", 0), ("switch/SpiderMan2Xbox/game", 1)], icon_sd),
           ("PLAY", [("hold ", 0), ("R", 1), (" while starting any game, then open ", 0), ("Spider-Man 2 (Xbox)", 1)], icon_play)],
    "es": [("ABRE", [("la ", 0), ("página de instalación", 1), (" en tu móvil o computador (el enlace está arriba en esta página)", 0)], icon_browser),
           ("DESBLOQUEA", [("elige tu imagen de disco o ", 0), ("default.xbe", 1), (", y descarga el ", 0), ("zip de la SD", 1), (" con el port", 0)], icon_disc),
           ("COPIA A LA SD", [("descomprímelo en la tarjeta SD y pon tu juego en ", 0), ("switch/SpiderMan2Xbox/game", 1)], icon_sd),
           ("JUEGA", [("mantén ", 0), ("R", 1), (" al abrir un juego y elige ", 0), ("Spider-Man 2 (Xbox)", 1)], icon_play)],
}
FOOTER = {
    "en": "Your own copy of the original Xbox game and a web browser. Nothing to install on a PC; or build it yourself with build.sh.",
    "es": "Tu propia copia del juego de la Xbox original y un navegador. Nada que instalar en un PC; o compílalo tú con build.sh.",
}


def wrap_runs(d, runs, fonts, width):
    """runs of (text, bold) into lines of (text, bold) pieces no wider than width, breaking at spaces"""
    words = []
    for text, bold in runs:
        parts = text.split(" ")
        for i, p in enumerate(parts):
            if p:
                words.append([p, bold, False])
            if i < len(parts) - 1:
                if words:
                    words[-1][2] = True  # a space follows
    lines, cur, cur_w = [], [], 0
    for word, bold, space in words:
        f = fonts[bold]
        ww = d.textlength(word, font=f)
        sw = d.textlength(" ", font=f) if space else 0
        if cur and cur_w + ww > width:
            lines.append(cur)
            cur, cur_w = [], 0
        cur.append((word + (" " if space else ""), bold))
        cur_w += ww + sw
    if cur:
        lines.append(cur)
    return lines


def steps(lang, out):
    W, H = 2400, 760
    img = Image.new("RGB", (W, H), BG)
    d = ImageDraw.Draw(img)
    # a soft light from the top left
    glow = Image.new("RGB", (W, H), (26, 32, 52))
    img.paste(glow, (0, 0), fade_mask(W, H, -W, int(W * 0.9), 1.0).transpose(Image.FLIP_LEFT_RIGHT))
    d = ImageDraw.Draw(img)
    n, margin, gap = 4, 80, 66
    cw = (W - 2 * margin - (n - 1) * gap) // n
    ch, top = 476, 68
    title_f = font(800, True, 66)
    body = {0: font(500, False, 38), 1: font(700, False, 38)}
    for i, (title, runs, icon) in enumerate(STEPS[lang]):
        x = margin + i * (cw + gap)
        d.rounded_rectangle([x, top, x + cw, top + ch], radius=22, fill=PANEL, outline=LINE, width=2)
        # the number tab
        tw, th = 92, 80
        d.rounded_rectangle([x + cw - tw, top, x + cw, top + th], radius=22, fill=RED)
        d.rectangle([x + cw - tw, top + th - 22, x + cw, top + th], fill=RED)
        d.rectangle([x + cw - tw, top, x + cw - tw + 22, top + th], fill=RED)
        nf = font(800, True, 58)
        num = str(i + 1)
        nb = d.textbbox((0, 0), num, font=nf)
        d.text((x + cw - tw / 2 - (nb[2] - nb[0]) / 2 - nb[0], top + th / 2 - (nb[3] - nb[1]) / 2 - nb[1]), num, font=nf, fill=WHITE)
        icon(d, x + 44, top + 54, 96, LIGHT, 7)
        d.text((x + 44, top + 196), title, font=title_f, fill=WHITE)
        y = top + 290
        for line in wrap_runs(d, runs, body, cw - 88):
            xx = x + 44
            for text, bold in line:
                d.text((xx, y), text, font=body[bold], fill=WHITE if bold else GRAY)
                xx += d.textlength(text, font=body[bold])
            y += 48
        if i < n - 1:
            ax, ay = x + cw + gap / 2, top + ch / 2
            d.polygon([(ax - 12, ay - 22), (ax + 12, ay), (ax - 12, ay + 22), (ax - 4, ay)], fill=RED)
    fy = top + ch + 70
    d.rectangle([margin, fy + 22, margin + 46, fy + 28], fill=RED)
    d.text((margin + 70, fy), FOOTER[lang], font=font(500, False, 42), fill=LIGHT)
    red_rule(img, H - 8, 0, W, 8, int(W * 0.5))
    img.save(os.path.join(out, "install-steps.png" if lang == "en" else f"install-steps.{lang}.png"), optimize=True)


THANKS = {
    "en": {"kicker": "COMMUNITY MILESTONE", "ribbon": ("DOWNLOADS", "AND COUNTING"), "title": "THANK YOU!",
           "text": [("To everyone who played the port, tested it on their console, reported a bug with their ", 0),
                    ("logs", 1), (" folder or shared it: this milestone is yours.", 0)],
           "tags": ["PLAYED", "TESTED", "REPORTED", "SHARED"]},
    "es": {"kicker": "UN LOGRO DE LA COMUNIDAD", "ribbon": ("DESCARGAS", "Y CONTANDO"), "title": "¡GRACIAS!",
           "text": [("A todos los que jugaron el port, lo probaron en su consola, reportaron un error con su carpeta ", 0),
                    ("logs", 1), (" o lo compartieron: este logro es de ustedes.", 0)],
           "tags": ["JUGARON", "PROBARON", "REPORTARON", "COMPARTIERON"]},
}


def mix(a, b, t):
    return tuple(int(a[i] + (b[i] - a[i]) * t) for i in range(3))


def web(d, cx, cy, radius, color, width, start, end, step=11):
    """a spider web's threads from (cx, cy), its spokes from angle start to end (degrees, clockwise from the right)"""
    import math
    spokes = [math.radians(a) for a in range(start, end + 1, step)]
    for a in spokes:
        d.line([(cx, cy), (cx + radius * math.cos(a), cy + radius * math.sin(a))], fill=color, width=width)
    r = radius * 0.08
    while r < radius:
        pts = []
        for i in range(len(spokes) - 1):
            a0, a1 = spokes[i], spokes[i + 1]
            p0 = (cx + r * math.cos(a0), cy + r * math.sin(a0))
            p1 = (cx + r * math.cos(a1), cy + r * math.sin(a1))
            mid = (a0 + a1) / 2
            sag = (cx + r * 0.9 * math.cos(mid), cy + r * 0.9 * math.sin(mid))  # each thread sags toward the middle
            for k in range(9):
                t = k / 8
                pts.append(((1 - t) ** 2 * p0[0] + 2 * (1 - t) * t * sag[0] + t * t * p1[0],
                            (1 - t) ** 2 * p0[1] + 2 * (1 - t) * t * sag[1] + t * t * p1[1]))
        d.line(pts, fill=color, width=width, joint="curve")
        r = r * 1.3 + radius * 0.04


def skyline(d, W, H, K, seed, clear=()):
    """a night city's rooftops along the bottom: a far row, then a near one with water towers and lit windows (none
    in the clear rectangles, under text)"""
    import random
    rng = random.Random(seed)
    # a tall stepped tower with a spire, behind the rest
    x, w, top, color = 1010, 150, 250, (17, 21, 38)
    for inset, y0 in [(0, top + 130), (14, top + 56), (30, top), (48, top - 34)]:
        d.rectangle([(x + inset) * K, y0 * K, (x + w - inset) * K, H * K], fill=color)
    d.line([((x + w / 2) * K, (top - 120) * K), ((x + w / 2) * K, (top - 34) * K)], fill=color, width=4 * K)
    for wy in range(top + 14, H - 14, 24):
        for wx in range(x + 38, x + w - 44, 16):
            if rng.random() < 0.07:
                d.rectangle([wx * K, wy * K, (wx + 6) * K, (wy + 12) * K], fill=(40, 47, 72))
    for lo, hi, color, lit, chance in [(105, 210, (17, 21, 38), (40, 47, 72), 0.08),
                                       (40, 122, (10, 12, 22), (96, 84, 52), 0.1)]:
        x = -30
        while x < W:
            w = rng.randint(70, 180)
            top = H - rng.randint(lo, hi)
            d.rectangle([x * K, top * K, (x + w) * K, H * K], fill=color)
            roof = rng.random()
            if roof < 0.22 and w > 100:  # a water tower on its legs
                tx = x + rng.randint(14, w - 54)
                for lx in (tx + 4, tx + 26):
                    d.line([(lx * K, (top - 16) * K), (lx * K, top * K)], fill=color, width=3 * K)
                d.rectangle([tx * K, (top - 46) * K, (tx + 30) * K, (top - 16) * K], fill=color)
                d.polygon([((tx - 3) * K, (top - 46) * K), ((tx + 33) * K, (top - 46) * K),
                           ((tx + 15) * K, (top - 62) * K)], fill=color)
            elif roof < 0.38:  # a setback with an antenna
                sx0, sx1 = x + w * 0.25, x + w * 0.75
                d.rectangle([sx0 * K, (top - 26) * K, sx1 * K, top * K], fill=color)
                ax = (sx0 + sx1) / 2
                d.line([(ax * K, (top - 70) * K), (ax * K, (top - 26) * K)], fill=color, width=3 * K)
            elif roof < 0.52:  # a step back
                d.rectangle([(x + 14) * K, (top - 22) * K, (x + w - 14) * K, top * K], fill=color)
            for wy in range(top + 16, H - 14, 24):
                for wx in range(x + 12, x + w - 16, 20):
                    if rng.random() < chance and not any(c[0] < wx < c[2] and c[1] < wy < c[3] for c in clear):
                        d.rectangle([wx * K, wy * K, (wx + 8) * K, (wy + 12) * K], fill=lit)
            x += w + rng.randint(-14, 2)


def thanks(lang, out):
    """the thank-you, as a comic panel over the city at night: the number hangs from a web line, a speech balloon
    says thanks, and the rooftops run along the bottom"""
    import math
    from PIL import ImageFilter
    T = THANKS[lang]
    W, H, K = 2400, 720, 2  # drawn at twice the size, then made smaller, for smooth lines
    sky = Image.new("RGB", (1, H))
    for y in range(H):
        sky.putpixel((0, y), mix((6, 8, 17), (22, 28, 50), y / H))
    img = sky.resize((W * K, H * K))
    glow = Image.new("L", (W * K, H * K))
    ImageDraw.Draw(glow).ellipse([60 * K, 60 * K, 1000 * K, 640 * K], fill=110)
    img.paste(Image.new("RGB", img.size, (34, 42, 72)), (0, 0), glow.filter(ImageFilter.GaussianBlur(120 * K)))
    d = ImageDraw.Draw(img)
    # comic dots in the top right, behind the balloon
    for row, gy in enumerate(range(0, int(H * 0.78), 22)):
        for gx in range(int(W * 0.45), W + 22, 22):
            ox = gx + (11 if row % 2 else 0)
            r = 6.5 * (1 - math.hypot(W - ox, gy) / 1050)
            if r > 0.8:
                d.ellipse([(ox - r) * K, (gy - r) * K, (ox + r) * K, (gy + r) * K], fill=(28, 34, 58))
    web(d, -10 * K, -10 * K, 620 * K, (36, 43, 70), 2 * K, -4, 94)
    skyline(d, W, H, K, 2004, [(100, 430, 960, 620), (1280, 380, 2320, 630)])
    # the number, extruded like a comic's title, hanging from a web line and swinging a little
    num = MILESTONE[lang]
    digits, plus = num[:-1], num[-1]
    nf = font(900, True, 330 * K)
    nx, ny = 170 * K, 96 * K
    layer = Image.new("RGBA", img.size, (0, 0, 0, 0))
    ld = ImageDraw.Draw(layer)
    px = nx + ld.textlength(digits, font=nf) + 8 * K
    depth = 16
    for i in range(depth, 0, -1):
        t = 1 - i / depth
        ld.text((nx + i * K, ny + i * K), digits, font=nf, fill=mix((70, 10, 20), (176, 24, 40), t))
        ld.text((px + i * K, ny + i * K), plus, font=nf, fill=mix((36, 6, 14), (104, 14, 26), t))
    ld.text((nx, ny), digits, font=nf, fill=WHITE, stroke_width=3 * K, stroke_fill=BG)
    ld.text((px, ny), plus, font=nf, fill=RED, stroke_width=3 * K, stroke_fill=BG)
    bb = ld.textbbox((nx, ny), digits, font=nf)
    ax, ay = (bb[0] + bb[2]) // 2, bb[1] + 6 * K
    d.line([(ax, 0), (ax, ay + 10 * K)], fill=(214, 219, 232), width=3 * K)
    layer = layer.rotate(3, resample=Image.BICUBIC, center=(ax, ay))
    img.paste(layer, (0, 0), layer)
    d = ImageDraw.Draw(img)
    # the ribbon under it, with a comic's offset shadow, and the milestone's name
    word, more = T["ribbon"]
    rf, rf2 = font(900, True, 70 * K), font(900, True, 46 * K)
    rx0, ry0, ry1, skew, pad = 140 * K, 452 * K, 540 * K, 26 * K, 40 * K
    rx1 = rx0 + pad + d.textlength(word, font=rf) + 22 * K + d.textlength(more, font=rf2) + pad
    for (ox, oy), c in [((9 * K, 9 * K), (84, 12, 22)), ((0, 0), RED)]:
        d.polygon([(rx0 + skew + ox, ry0 + oy), (rx1 + skew + ox, ry0 + oy), (rx1 + ox, ry1 + oy), (rx0 + ox, ry1 + oy)],
                  fill=c)
    wb = d.textbbox((0, 0), word, font=rf)
    ty = (ry0 + ry1) // 2 - (wb[3] - wb[1]) // 2 - wb[1]
    d.text((rx0 + pad, ty), word, font=rf, fill=WHITE)
    mb = d.textbbox((0, 0), more, font=rf2)
    d.text((rx0 + pad + d.textlength(word, font=rf) + 22 * K, ty + wb[3] - mb[3]), more, font=rf2, fill=BG)
    spaced(d, (rx0 + 4 * K, 566 * K), T["kicker"], font(700, False, 34 * K), RED, 9 * K)
    # the speech balloon, tilted, with its tail toward the number
    tf = font(900, True, 124 * K)
    tw = d.textlength(T["title"], font=tf) / K
    bw, bh, bcx, bcy = tw + 230, 250, 1800, 190
    layer = Image.new("RGBA", img.size, (0, 0, 0, 0))
    bd = ImageDraw.Draw(layer)
    for (ox, oy), c in [((12, 12), RED), ((0, 0), WHITE)]:
        bd.ellipse([(bcx - bw / 2 + ox) * K, (bcy - bh / 2 + oy) * K, (bcx + bw / 2 + ox) * K, (bcy + bh / 2 + oy) * K],
                   fill=c)
        tail = [(bcx - bw * 0.30, bcy + bh * 0.30), (bcx - bw * 0.13, bcy + bh * 0.44), (1385, 372)]
        bd.polygon([((x + ox) * K, (y + oy) * K) for x, y in tail], fill=c)
    hb = bd.textbbox((0, 0), T["title"], font=tf)
    bd.text(((bcx - tw / 2) * K, bcy * K - (hb[1] + hb[3]) // 2), T["title"], font=tf, fill=BG)
    layer = layer.rotate(3, resample=Image.BICUBIC, center=(bcx * K, bcy * K))
    img.paste(layer, (0, 0), layer)
    d = ImageDraw.Draw(img)
    # the thanks, and who it's for
    tx = 1300
    for size in (40, 38, 36):  # the largest that keeps it to two lines
        body = {0: font(500, False, size * K), 1: font(700, False, size * K)}
        lines = wrap_runs(d, T["text"], body, (W - 90 - tx) * K)
        if len(lines) <= 2:
            break
    y = 408
    for line in lines:
        xx = tx * K
        for text, bold in line:
            d.text((xx, y * K), text, font=body[bold], fill=WHITE if bold else LIGHT)
            xx += d.textlength(text, font=body[bold])
        y += 54
    x, y = tx * K, (y + 24) * K
    gf = font(700, False, 32 * K)
    for i, tag in enumerate(T["tags"]):
        if i:
            cx, cy, s = x + 18 * K, y + 20 * K, 7 * K
            d.polygon([(cx, cy - s), (cx + s, cy), (cx, cy + s), (cx - s, cy)], fill=RED)
            x += 36 * K
        x = spaced(d, (x, y), tag, gf, WHITE, 3 * K)
    img = img.resize((W, H), Image.LANCZOS)
    img.save(os.path.join(out, "thanks-1000.jpg" if lang == "en" else f"thanks-1000.{lang}.jpg"), quality=90)


PICTURE_CROP = {}

if __name__ == "__main__":
    if len(sys.argv) == 4 and sys.argv[1] == "steps":
        FONTS, out = sys.argv[2:4]
        os.makedirs(out, exist_ok=True)
        for lang in STEPS:
            steps(lang, out)
        sys.exit(0)
    if len(sys.argv) == 4 and sys.argv[1] == "thanks":
        FONTS, out = sys.argv[2:4]
        os.makedirs(out, exist_ok=True)
        for lang in THANKS:
            thanks(lang, out)
        sys.exit(0)
    if len(sys.argv) < 5:
        sys.exit(__doc__)
    FONTS, banner_pic, social_pic, out = sys.argv[1:5]
    # the frame's top three quarters: the game's compass and tutorial boxes sit at the bottom
    PICTURE_CROP = {"crop_bottom": float(os.environ.get("CROP_BOTTOM", "0.22")), "crop_top": float(os.environ.get("CROP_TOP", "0"))}
    os.makedirs(out, exist_ok=True)
    banner(banner_pic, out)
    social(social_pic, out)
    for lang in STEPS:
        steps(lang, out)
    for lang in THANKS:
        thanks(lang, out)
