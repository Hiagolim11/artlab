#!/usr/bin/env python3
"""Gera o ícone do ArtLab (determinístico): uma caveira de olhos acesos numa placa de pedra.

Uso:
    python3 tools/gen_app_icon.py resources/app            # grava artlab.png e artlab.ico
    python3 tools/gen_app_icon.py resources/app --check    # compara com os arquivos gravados
    python3 tools/gen_app_icon.py resources/app --preview prévia.png

A arte tem 16×16 e cada tamanho sai por escala inteira com vizinho mais próximo (nunca borrado).
"""

import argparse
import sys
from pathlib import Path

from PIL import Image

ART = [
    "..############..",
    ".#bbbbbbbbbbbb#.",
    "#bbbbbbbbbbbbbb#",
    "#bbbbWWWWWWbbbb#",
    "#bbbWWWWWWWWbbb#",
    "#bbWWWWWWWWWWbb#",
    "#bbWoOWWWWoOWbb#",
    "#bbWOOsWWsOOWbb#",
    "#bbWWWWWsWWWWbb#",
    "#bbbWWWsssWWbbb#",
    "#bbbbWWWWWWbbbb#",
    "#bbbbWbWbWbbbbb#",
    "#bbbbsWsWsWbbbb#",
    "#bbbbbbbbbbbbbb#",
    ".#bbbbbbbbbbbb#.",
    "..############..",
]

PALETTE = {
    ".": (0, 0, 0, 0),
    "#": (0x4F, 0x44, 0x3B, 255),  # borda da placa
    "b": (0x17, 0x13, 0x11, 255),  # pedra escura
    "W": (0xEC, 0xDF, 0xCC, 255),  # osso
    "s": (0xAB, 0x9D, 0x8B, 255),  # sombra do osso
    "O": (0xF2, 0xA4, 0x3C, 255),  # olho aceso
    "o": (0xFF, 0xD2, 0x7A, 255),  # brilho do olho
}

ICO_SIZES = (16, 32, 48, 64, 128, 256)


def base():
    img = Image.new("RGBA", (16, 16))
    for y, row in enumerate(ART):
        assert len(row) == 16, f"linha {y} com {len(row)} pixels"
        for x, c in enumerate(row):
            img.putpixel((x, y), PALETTE[c])
    return img


def scaled(size):
    return base().resize((size, size), Image.NEAREST)


def same_png(path, img):
    if not path.exists():
        return False
    old = Image.open(path).convert("RGBA")
    return old.size == img.size and old.tobytes() == img.tobytes()


def same_ico(path):
    if not path.exists():
        return False
    ico = Image.open(path)
    if set(ico.info.get("sizes", ())) != {(s, s) for s in ICO_SIZES}:
        return False
    for s in ICO_SIZES:
        ico.size = (s, s)
        if ico.convert("RGBA").tobytes() != scaled(s).tobytes():
            return False
    return True


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("outdir")
    ap.add_argument("--check", action="store_true")
    ap.add_argument("--preview")
    args = ap.parse_args()
    root = Path(args.outdir)
    png = scaled(256)
    if args.preview:
        pad = 10
        sheet = Image.new("RGBA", (sum(ICO_SIZES) + pad * (len(ICO_SIZES) + 1), 256 + 2 * pad), (40, 40, 40, 255))
        x = pad
        for s in ICO_SIZES:
            sheet.alpha_composite(scaled(s), (x, pad + 256 - s))
            x += s + pad
        sheet.save(args.preview)
        return 0
    if args.check:
        diffs = [str(p) for p, ok in ((root / "artlab.png", same_png(root / "artlab.png", png)),
                                      (root / "artlab.ico", same_ico(root / "artlab.ico"))) if not ok]
        if diffs:
            print("diferenças:\n  " + "\n  ".join(diffs))
            return 1
        print("sem diferenças")
        return 0
    root.mkdir(parents=True, exist_ok=True)
    png.save(root / "artlab.png", optimize=True)
    frames = [scaled(s) for s in reversed(ICO_SIZES)]
    # Quadros BMP (não PNG): é o que rc.exe, Inno Setup e versões antigas do Explorer aceitam sem surpresa.
    frames[0].save(root / "artlab.ico", sizes=[f.size for f in frames], append_images=frames[1:], bitmap_format="bmp")
    return 0


if __name__ == "__main__":
    sys.exit(main())
