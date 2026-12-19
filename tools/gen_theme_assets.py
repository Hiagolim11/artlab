#!/usr/bin/env python3
"""Gera as imagens pixel art dos temas do ArtLab (determinístico).

Uso:
    python3 tools/gen_theme_assets.py resources/themes            # grava os PNGs
    python3 tools/gen_theme_assets.py resources/themes --check    # compara com os PNGs gravados
    python3 tools/gen_theme_assets.py resources/themes --preview prévia.png

Tudo é desenhado em "pixels de arte" e ampliado 2x (vizinho mais próximo) ao salvar.
Os ícones também saem em @2x (4x). Mesma versão do script = mesmos pixels.
"""

import argparse
import random
import sys
from pathlib import Path

from PIL import Image

SCALE = 2

# ---------------------------------------------------------------------------
# Paletas por tema. Os papéis dos desenhos em texto usam estas chaves.

THEMES = {
    "cripta": {
        "o": "#0b0908",  # contorno
        "m": "#c9bfb2",  # metal claro
        "M": "#7a6d62",  # metal escuro
        "w": "#b0743c",  # madeira
        "W": "#6e4321",  # madeira escura
        "a": "#f2a43c",  # destaque
        "A": "#b0661c",  # destaque escuro
        "l": "#ffe9c2",  # luz
        "r": "#d98c8c",  # borracha
        "R": "#9c5555",  # borracha escura
        "bone": "#e6dccb",
        "bone2": "#a89a86",
        "eye": "#f2a43c",
    },
    "grimorio": {
        "o": "#0d0506",
        "m": "#e3bd63",
        "M": "#8a6a2c",
        "w": "#8a4630",
        "W": "#4a1f16",
        "a": "#e0434f",
        "A": "#8e1f2a",
        "l": "#fff0d0",
        "r": "#e8b8a8",
        "R": "#a06a5a",
        "bone": "#f0e2cf",
        "bone2": "#b39a80",
        "eye": "#ff4d5a",
    },
}

# ---------------------------------------------------------------------------
# Ícones 16x16 (papéis: . transparente, o m M w W a A l r R).

ICONS = {
    "pencil": [
        "................",
        "...........oo...",
        "..........orro..",
        ".........orRRo..",
        "........oMmMo...",
        ".......owwMo....",
        "......owwWo.....",
        ".....owwWo......",
        "....owwWo.......",
        "...olwWo........",
        "...ollo.........",
        "..oAlo..........",
        "..oAo...........",
        "..oo............",
        "................",
        "................",
    ],
    "eraser": [
        "................",
        "................",
        "........ooo.....",
        ".......orrRo....",
        "......orrrRRo...",
        ".....orrrrRRo...",
        "....omrrrrRo....",
        "...ommmrrRo.....",
        "..ommmmmRo......",
        "..oMmmmMo.......",
        "..oMMmMo........",
        "...oMMo.........",
        "....oo..........",
        "........aaaaa...",
        "................",
        "................",
    ],
    "bucket": [
        "................",
        ".....oooooo.....",
        "....oM....Mo....",
        "...oM......Mo...",
        "..oooooooooooo..",
        "..oaaaaaaaaaAo..",
        "..omlmmmmaamMo..",
        "...omlmmmamMo...",
        "...omlmmmamMo...",
        "...ommmmmmmMo...",
        "....ommmmmMo....",
        "....ommmmmMo....",
        "....oMMMMMMo....",
        ".....oooooo.....",
        "................",
        "................",
    ],
    "line": [
        "................",
        "............ooo.",
        "............olo.",
        "...........oaoo.",
        "..........oao...",
        ".........oao....",
        "........oao.....",
        ".......oao......",
        "......oao.......",
        ".....oao........",
        "....oao.........",
        "..ooao..........",
        "..olo...........",
        "..ooo...........",
        "................",
        "................",
    ],
    "rectangle": [
        "................",
        "................",
        "..oooooooooooo..",
        "..olaaaaaaaaAo..",
        "..oaooooooooAo..",
        "..oao......oAo..",
        "..oao......oAo..",
        "..oao......oAo..",
        "..oao......oAo..",
        "..oao......oAo..",
        "..oaooooooooAo..",
        "..oAAAAAAAAAAo..",
        "..oooooooooooo..",
        "................",
        "................",
        "................",
    ],
    "ellipse": [
        "................",
        "................",
        ".....oooooo.....",
        "...oolaaaaaoo...",
        "..oaaooooooaAo..",
        "..oao......oAo..",
        ".oao........oAo.",
        ".oao........oAo.",
        ".oao........oAo.",
        ".oao........oAo.",
        "..oao......oAo..",
        "..oAAooooooAAo..",
        "...ooAAAAAAoo...",
        ".....oooooo.....",
        "................",
        "................",
    ],
    "eyedropper": [
        "................",
        "...........ooo..",
        "..........orrRo.",
        "..........orRRo.",
        "........oooRRo..",
        ".......oMmMoo...",
        "........omMo....",
        ".......olooMo...",
        "......olo..o....",
        ".....olo........",
        "....olo.........",
        "...oao..........",
        "..oao...........",
        "..oo............",
        "................",
        "................",
    ],
}


def marquee_icon():
    rows = [["."] * 16 for _ in range(16)]
    x0, y0, x1, y1 = 2, 2, 13, 13
    border = []
    for x in range(x0, x1 + 1):
        border.append((x, y0))
    for y in range(y0 + 1, y1 + 1):
        border.append((x1, y))
    for x in range(x1 - 1, x0 - 1, -1):
        border.append((x, y1))
    for y in range(y1 - 1, y0, -1):
        border.append((x0, y))
    for i, (x, y) in enumerate(border):
        rows[y][x] = "l" if (i // 2) % 2 == 0 else "o"
    # Cantos em destaque.
    for (x, y) in ((x0, y0), (x1, y0), (x0, y1), (x1, y1)):
        rows[y][x] = "a"
    return ["".join(r) for r in rows]


ICONS["select"] = marquee_icon()


def move_icon():
    """Cruz de setas; o contorno sai sozinho em volta das células preenchidas."""
    cells = set()
    for y in range(3, 13):
        cells |= {(7, y), (8, y)}
    for x in range(3, 13):
        cells |= {(x, 7), (x, 8)}
    for i, (a, b) in enumerate(((7, 8), (6, 9), (5, 10))):
        for t in range(a, b + 1):
            cells |= {(t, i), (t, 15 - i), (i, t), (15 - i, t)}
    rows = [["."] * 16 for _ in range(16)]
    for (x, y) in cells:
        rows[y][x] = "a" if x + y < 15 else "A"
    rows[0][7] = rows[7][0] = "l"
    for y in range(16):
        for x in range(16):
            if rows[y][x] == "." and any((x + dx, y + dy) in cells
                                         for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                rows[y][x] = "o"
    return ["".join(r) for r in rows]


ICONS["move"] = move_icon()

def outlined_icon(cells):
    """cells: {(x, y): papel}. O contorno "o" sai sozinho nas casas vazias encostadas (4 lados)."""
    rows = [["."] * 16 for _ in range(16)]
    for (x, y), ch in cells.items():
        rows[y][x] = ch
    for y in range(16):
        for x in range(16):
            if rows[y][x] == "." and any((x + dx, y + dy) in cells
                                         for dx, dy in ((1, 0), (-1, 0), (0, 1), (0, -1))):
                rows[y][x] = "o"
    return rows


def wand_icon():
    """Varinha na diagonal com ponta de metal e uma estrela brilhando."""
    cells = {}
    for t in range(7):
        y = 13 - t
        tip = t >= 5
        cells[(2 + t, y)] = "M" if tip else "W"
        cells[(3 + t, y)] = "m" if tip else "w"
    rows = outlined_icon(cells)
    star = {(12, 3): "l", (12, 2): "a", (12, 4): "a", (11, 3): "a", (13, 3): "a",
            (12, 1): "A", (12, 5): "A", (10, 3): "A", (14, 3): "A", (8, 2): "l", (14, 7): "l"}
    for (x, y), ch in star.items():
        rows[y][x] = ch
    return ["".join(r) for r in rows]


def lasso_icon():
    """Laço de corda: argola em cima e a ponta descendo até o nó."""
    cells = {}
    cx, cy, rx, ry = 8.5, 5.5, 5.6, 3.6
    for y in range(16):
        for x in range(16):
            d = ((x + 0.5 - cx) / rx) ** 2 + ((y + 0.5 - cy) / ry) ** 2
            if 0.52 <= d <= 1.0:
                cells[(x, y)] = "w" if y + 0.5 < cy else "W"
    for (x, y) in ((5, 9), (4, 10), (4, 11), (3, 12), (3, 13)):
        cells[(x, y)] = "w"
    cells[(2, 14)] = "a"
    cells[(3, 14)] = "A"
    rows = outlined_icon(cells)
    for (x, y) in ((7, 2), (8, 2)):
        if rows[y][x] == "w":
            rows[y][x] = "l"
    return ["".join(r) for r in rows]


def gradient_icon():
    """Caixa com degradê pontilhado: claro à esquerda, escuro à direita, e o arrasto por cima."""
    cells = {}
    for y in range(3, 12):
        for x in range(2, 14):
            band = (x - 2) * 5 // 12  # 0..4
            if band == 0:
                ch = "l"
            elif band == 1:
                ch = "l" if (x + y) % 2 == 0 else "a"
            elif band == 2:
                ch = "a"
            elif band == 3:
                ch = "a" if (x + y) % 2 == 0 else "A"
            else:
                ch = "A"
            cells[(x, y)] = ch
    rows = outlined_icon(cells)
    for x in range(3, 13):
        rows[13][x] = "m"
    rows[13][13] = "M"
    rows[12][12] = rows[14][12] = "M"
    return ["".join(r) for r in rows]


ICONS["wand"] = wand_icon()
ICONS["lasso"] = lasso_icon()
ICONS["gradient"] = gradient_icon()

SKULL = [
    "..oooooo..",
    ".obbbbbbo.",
    "obbbbbbbbo",
    "obooboobBo",
    "oboeboebBo",
    "obbboobbBo",
    ".obbbbbBo.",
    "..obobBo..",
    "..oooooo..",
    "..........",
]

TOOL_KEYS = ["pencil", "eraser", "bucket", "line", "rectangle", "ellipse", "select", "move", "eyedropper",
             "wand", "lasso", "gradient"]

# ---------------------------------------------------------------------------


def hex_rgb(h):
    h = h.lstrip("#")
    return tuple(int(h[i:i + 2], 16) for i in (0, 2, 4))


def shade(rgb, d):
    return tuple(max(0, min(255, c + d)) for c in rgb)


def from_art(rows, palette, extra=None):
    w, h = len(rows[0]), len(rows)
    img = Image.new("RGBA", (w, h), (0, 0, 0, 0))
    roles = dict(palette)
    if extra:
        roles.update(extra)
    for y, row in enumerate(rows):
        assert len(row) == w, (row, len(row))
        for x, ch in enumerate(row):
            if ch == ".":
                continue
            img.putpixel((x, y), hex_rgb(roles[ch]) + (255,))
    return img


def upscale(img, factor):
    return img.resize((img.width * factor, img.height * factor), Image.NEAREST)


def noise_fill(img, box, base, rng, amount):
    x0, y0, x1, y1 = box
    for y in range(y0, y1):
        for x in range(x0, x1):
            img.putpixel((x, y), shade(base, rng.randint(-amount, amount)) + (255,))


# ---------------------------------------------------------------------------
# Fundos


def cripta_backdrop(rng):
    w, h = 64, 32  # arte (128x64 na tela)
    img = Image.new("RGBA", (w, h))
    mortar = hex_rgb("#0c0a09")
    for y in range(h):
        for x in range(w):
            img.putpixel((x, y), mortar + (255,))
    bricks = []
    for row in range(2):
        offset = 0 if row == 0 else 16
        for i in range(-1, 3):
            bricks.append((i * 32 + offset, row * 16))
    for bx, by in bricks:
        base = shade(hex_rgb("#1a1613"), rng.randint(-5, 7))
        for y in range(by + 1, by + 16):
            for x in range(bx + 1, bx + 32):
                xx = x % w
                c = shade(base, rng.randint(-2, 2))
                if y == by + 1 or x == bx + 1:
                    c = shade(c, 6)  # aresta de cima/esquerda
                if y == by + 15 or x == bx + 31:
                    c = shade(c, -5)
                img.putpixel((xx, y), c + (255,))
        # Rachadura ocasional.
        if rng.random() < 0.45:
            cx, cy = bx + rng.randint(6, 25), by + rng.randint(3, 8)
            for _ in range(rng.randint(3, 6)):
                img.putpixel((cx % w, cy), shade(base, -9) + (255,))
                cx += rng.choice((-1, 0, 1))
                cy += 1
                if cy >= by + 15:
                    break
    return img


def grimorio_backdrop(rng):
    w, h = 64, 64  # arte (128x128 na tela)
    base = hex_rgb("#1d0c0e")
    img = Image.new("RGBA", (w, h))
    for y in range(h):
        for x in range(w):
            img.putpixel((x, y), shade(base, rng.randint(-2, 2)) + (255,))
    # Manchas do couro (com volta nas bordas para ladrilhar).
    for _ in range(18):
        cx, cy, r = rng.randrange(w), rng.randrange(h), rng.randint(3, 7)
        d = rng.choice((-3, 3, 4))
        for y in range(-r, r + 1):
            for x in range(-r, r + 1):
                if x * x + y * y <= r * r and rng.random() < 0.8:
                    px, py = (cx + x) % w, (cy + y) % h
                    c = img.getpixel((px, py))[:3]
                    img.putpixel((px, py), shade(c, d) + (255,))
    # Poros.
    for _ in range(120):
        px, py = rng.randrange(w), rng.randrange(h)
        img.putpixel((px, py), shade(base, -6) + (255,))
    return img


# ---------------------------------------------------------------------------
# Peças 9-slice


def bevel(img, box, light, dark):
    x0, y0, x1, y1 = box
    for x in range(x0, x1):
        img.putpixel((x, y0), light + (255,))
        img.putpixel((x, y1 - 1), dark + (255,))
    for y in range(y0, y1):
        img.putpixel((x0, y), light + (255,))
        img.putpixel((x1 - 1, y), dark + (255,))


def outline(img, color):
    w, h = img.size
    for x in range(w):
        img.putpixel((x, 0), color + (255,))
        img.putpixel((x, h - 1), color + (255,))
    for y in range(h):
        img.putpixel((0, y), color + (255,))
        img.putpixel((w - 1, y), color + (255,))


def rivet(img, x, y):
    img.putpixel((x, y), hex_rgb("#a89a8c") + (255,))
    img.putpixel((x + 1, y), hex_rgb("#7a6d62") + (255,))
    img.putpixel((x, y + 1), hex_rgb("#7a6d62") + (255,))
    img.putpixel((x + 1, y + 1), hex_rgb("#3a322c") + (255,))


def gold_corner(img, x, y, fx, fy):
    """Cantoneira em L de 3x3 (cabe no 9-slice de 8 px); fx/fy = 1 ou -1 dizem para onde o L abre."""
    gold, dark, light = hex_rgb("#e3bd63"), hex_rgb("#8a6a2c"), hex_rgb("#fff0b0")
    for i in range(3):
        img.putpixel((x + fx * i, y), gold + (255,))
        img.putpixel((x, y + fy * i), gold + (255,))
    img.putpixel((x + fx, y + fy), dark + (255,))
    img.putpixel((x, y), light + (255,))


def cripta_panel(rng):
    img = Image.new("RGBA", (24, 24))
    noise_fill(img, (0, 0, 24, 24), hex_rgb("#2a2420"), rng, 2)
    bevel(img, (1, 1, 23, 23), hex_rgb("#4f443b"), hex_rgb("#151210"))
    outline(img, hex_rgb("#000000"))
    for x, y in ((2, 2), (20, 2), (2, 20), (20, 20)):
        rivet(img, x, y)
    return img


def grimorio_panel(rng):
    img = Image.new("RGBA", (24, 24))
    noise_fill(img, (0, 0, 24, 24), hex_rgb("#2a1315"), rng, 2)
    outline(img, hex_rgb("#0d0506"))
    gold = hex_rgb("#8a6a2c")
    for i in range(2, 22):
        for (x, y) in ((i, 2), (i, 21), (2, i), (21, i)):
            img.putpixel((x, y), gold + (255,))
    gold_corner(img, 1, 1, 1, 1)
    gold_corner(img, 22, 1, -1, 1)
    gold_corner(img, 1, 22, 1, -1)
    gold_corner(img, 22, 22, -1, -1)
    return img


def cripta_title(rng):
    img = Image.new("RGBA", (24, 16))
    noise_fill(img, (0, 0, 24, 16), hex_rgb("#1b1715"), rng, 2)
    bevel(img, (1, 1, 23, 15), hex_rgb("#0c0a09"), hex_rgb("#4f443b"))  # entalhe: luz embaixo
    outline(img, hex_rgb("#000000"))
    return img


def grimorio_title(rng):
    img = Image.new("RGBA", (24, 16))
    noise_fill(img, (0, 0, 24, 16), hex_rgb("#1a0a0c"), rng, 1)
    outline(img, hex_rgb("#0d0506"))
    gold, light = hex_rgb("#8a6a2c"), hex_rgb("#e3bd63")
    for x in range(1, 23):
        img.putpixel((x, 2), gold + (255,))
        img.putpixel((x, 13), gold + (255,))
    for y in range(2, 14):
        img.putpixel((1, y), gold + (255,))
        img.putpixel((22, y), gold + (255,))
    for (x, y) in ((1, 2), (22, 2), (1, 13), (22, 13)):
        img.putpixel((x, y), light + (255,))
    return img


def cripta_button(rng):
    img = Image.new("RGBA", (12, 12))
    noise_fill(img, (0, 0, 12, 12), hex_rgb("#332c27"), rng, 2)
    bevel(img, (1, 1, 11, 11), hex_rgb("#5e5147"), hex_rgb("#1b1715"))
    outline(img, hex_rgb("#000000"))
    return img


def grimorio_button(rng):
    img = Image.new("RGBA", (12, 12))
    noise_fill(img, (0, 0, 12, 12), hex_rgb("#33181b"), rng, 2)
    outline(img, hex_rgb("#8a6a2c"))
    bevel(img, (1, 1, 11, 11), hex_rgb("#4a2326"), hex_rgb("#1d0c0e"))
    return img


# ---------------------------------------------------------------------------


def build(theme_id):
    """Devolve {caminho relativo: imagem final}."""
    pal = THEMES[theme_id]
    rng = random.Random(theme_id)
    out = {}
    if theme_id == "cripta":
        out["backdrop.png"] = upscale(cripta_backdrop(rng), SCALE)
        out["panel.png"] = upscale(cripta_panel(rng), SCALE)
        out["title.png"] = upscale(cripta_title(rng), SCALE)
        out["button.png"] = upscale(cripta_button(rng), SCALE)
    else:
        out["backdrop.png"] = upscale(grimorio_backdrop(rng), SCALE)
        out["panel.png"] = upscale(grimorio_panel(rng), SCALE)
        out["title.png"] = upscale(grimorio_title(rng), SCALE)
        out["button.png"] = upscale(grimorio_button(rng), SCALE)
    skull = from_art(SKULL, pal, {"b": pal["bone"], "B": pal["bone2"], "e": pal["eye"]})
    out["skull.png"] = upscale(skull, SCALE)
    for key in TOOL_KEYS:
        art = from_art(ICONS[key], pal)
        out[f"icons/{key}.png"] = upscale(art, SCALE)
        out[f"icons/{key}@2x.png"] = upscale(art, SCALE * 2)
    return out


def same_pixels(path, img):
    if not path.exists():
        return False
    old = Image.open(path).convert("RGBA")
    return old.size == img.size and old.tobytes() == img.convert("RGBA").tobytes()


def preview(all_images, path):
    tiles = [img for imgs in all_images.values() for img in imgs.values()]
    width = sum(t.width for t in tiles[:12]) + 12 * 4
    pad = 4
    x = y = pad
    row_h = 0
    placed = []
    for t in tiles:
        if x + t.width > max(width, 400):
            x = pad
            y += row_h + pad
            row_h = 0
        placed.append((t, x, y))
        x += t.width + pad
        row_h = max(row_h, t.height)
    sheet = Image.new("RGBA", (max(width, 400) + pad, y + row_h + pad), (40, 40, 40, 255))
    for t, px, py in placed:
        sheet.alpha_composite(t, (px, py))
    sheet = upscale(sheet, 2)
    sheet.save(path)


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("outdir")
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--preview")
    args = ap.parse_args()
    root = Path(args.outdir)
    all_images = {t: build(t) for t in THEMES}
    if args.preview:
        preview(all_images, args.preview)
        return 0
    diffs = []
    for theme_id, images in all_images.items():
        for rel, img in images.items():
            path = root / theme_id / rel
            if args.check:
                if not same_pixels(path, img):
                    diffs.append(str(path))
            else:
                path.parent.mkdir(parents=True, exist_ok=True)
                img.save(path, optimize=True)
    if args.check:
        if diffs:
            print("diferenças:\n  " + "\n  ".join(diffs))
            return 1
        print("sem diferenças")
    return 0


if __name__ == "__main__":
    sys.exit(main())
