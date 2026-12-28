"""Builds the game bitmap fonts from the free fonts in tools/fonts.
Run from the repo root: python3 tools/make_fonts.py (needs Pillow)."""
from PIL import Image, ImageDraw, ImageFont

CHARS = [*range(32, 127), 0x401, 0x404, 0x406, 0x407, *range(0x410, 0x450),
         0x451, 0x454, 0x456, 0x457, 0x490, 0x491,
         0xAB, 0xBB, 0x2013, 0x2014, 0x2019, 0x2026, 0x2116]

# All sizes are in UHD pixels. cap = height of a capital without the outline.
FONTS = {
    "dlBig":  dict(ttf="MPlusRounded", weight=None, caps=True, cap=78, line=134, baseline=111,
                   stroke=7, shadow=6, fill=((255, 255, 255), (255, 255, 255))),
    "dlGold": dict(ttf="MPlusRounded", weight=None, caps=True, cap=72, line=110, baseline=99,
                   stroke=7, shadow=5, fill=((255, 232, 80), (255, 142, 0))),
    "dlChat": dict(ttf="Arimo", weight="Regular", cap=42, line=66, baseline=58,
                   stroke=0, shadow=0, fill=((255, 255, 255), (255, 255, 255))),
}

def load(cfg, scale=1.0):
    size = 100
    for _ in range(2):
        f = ImageFont.truetype(f"tools/fonts/{cfg['ttf']}.ttf", size)
        if cfg["weight"]:
            f.set_variation_by_name(cfg["weight"])
        box = f.getbbox("H", anchor="ls")
        size = round(size * cfg["cap"] / -box[1])
    f = ImageFont.truetype(f"tools/fonts/{cfg['ttf']}.ttf", round(size * scale))
    if cfg["weight"]:
        f.set_variation_by_name(cfg["weight"])
    return f

def glyph(f, cfg, ch):
    st, sh = cfg["stroke"], cfg["shadow"]
    adv = f.getlength(ch)
    x0, y0, x1, y1 = f.getbbox(ch, anchor="ls", stroke_width=st)
    if x1 <= x0 or y1 <= y0 or ch == " ":
        return None, 0, 0, adv
    size = (int(x1 - x0) + sh + 2, int(y1 - y0) + sh + 2)
    at = (-x0 + 1, -y0 + 1)
    out = Image.new("RGBA", size, (0, 0, 0, 0))
    if sh:
        m = Image.new("L", size, 0)
        ImageDraw.Draw(m).text((at[0] + sh, at[1] + sh), ch, font=f, anchor="ls",
                               fill=110, stroke_width=st, stroke_fill=110)
        out.paste((0, 0, 0, 255), (0, 0), m)
        out.putalpha(m)
    if st:
        layer = Image.new("RGBA", size, (0, 0, 0, 0))
        ImageDraw.Draw(layer).text(at, ch, font=f, anchor="ls", fill=(0, 0, 0, 255),
                                   stroke_width=st, stroke_fill=(0, 0, 0, 255))
        out.alpha_composite(layer)
    # fill, with a top-to-bottom gradient over the capital height
    top, bottom = cfg["fill"]
    grad = Image.new("RGBA", size)
    gd = ImageDraw.Draw(grad)
    for y in range(size[1]):
        t = min(max((y - at[1] + cfg["cap"]) / cfg["cap"], 0), 1)
        gd.line([(0, y), (size[0], y)],
                fill=tuple(round(a + (b - a) * t) for a, b in zip(top, bottom)) + (255,))
    mask = Image.new("L", size, 0)
    ImageDraw.Draw(mask).text(at, ch, font=f, anchor="ls", fill=255)
    grad.putalpha(mask)
    out.alpha_composite(grad)
    return out, x0 - 1, y0 - 1, adv

def build(name, cfg):
    f = load(cfg)
    # The game's Pusab draws lowercase letters as small capitals; do the same.
    small = load(cfg, 0.82) if cfg.get("caps") else None

    def draw(c):
        ch = chr(c)
        if small and ch.islower():
            return glyph(small, cfg, ch.upper())
        return glyph(f, cfg, ch)

    glyphs = [(c, *draw(c)) for c in CHARS]
    for suffix, div, width in (("-uhd", 1, 2048), ("-hd", 2, 1024), ("", 4, 512)):
        x = y = row = 2
        row = 0
        placed = []
        for code, im, ox, oy, adv in glyphs:
            if im is not None and div > 1:
                im = im.resize((max(1, round(im.width / div)), max(1, round(im.height / div))),
                               Image.LANCZOS)
            w, h = (im.size if im else (0, 0))
            if x + w + 2 > width:
                x, y, row = 2, y + row + 2, 0
            placed.append((code, im, x, y, w, h, ox, oy, adv))
            x, row = x + w + 2, max(row, h)
        height = 1
        while height < y + row + 2:
            height *= 2
        atlas = Image.new("RGBA", (width, height), (0, 0, 0, 0))
        lines = [f'info face="{name}" size={round(cfg["cap"] / div)} bold=0 italic=0 '
                 f'charset="" unicode=1 stretchH=100 smooth=1 aa=1 padding=0,0,0,0 spacing=1,1',
                 f'common lineHeight={round(cfg["line"] / div)} base={round(cfg["baseline"] / div)} '
                 f'scaleW={width} scaleH={height} pages=1 packed=0',
                 f'page id=0 file="{name}{suffix}.png"',
                 f'chars count={len(placed)}']
        for code, im, px, py, w, h, ox, oy, adv in placed:
            if im:
                atlas.paste(im, (px, py))
            lines.append(f"char id={code} x={px} y={py} width={w} height={h} "
                         f"xoffset={round(ox / div)} yoffset={round((cfg['baseline'] + oy) / div)} "
                         f"xadvance={round(adv / div)} page=0 chnl=0")
        atlas.save(f"resources/fonts/{name}{suffix}.png", optimize=True)
        with open(f"resources/fonts/{name}{suffix}.fnt", "w", newline="\n") as out:
            out.write("\n".join(lines) + "\n")

for n, c in FONTS.items():
    build(n, c)
