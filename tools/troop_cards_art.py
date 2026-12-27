"""Packs the battle's troop cards into lords2hd\\sprites\\troopcards.bin (hd\\troop_cards.h).

  troop_cards_art.py <pictures folder> <out.bin>

The folder holds transparent PNGs, one a frame, named as in FRAMES: the seven troops and four siege engines cut out
on no background, the strip under them, and the order icons. The file: "L2TC", int count, then per frame WORD w,
WORD h, int offset; at each offset w*h BGRA pixels, the colours already multiplied by the alpha."""
import os
import struct
import sys

from PIL import Image, ImageChops

WIDTH = 264          # a card at the largest size it is shown (88 units, three pixels each: a 5K screen)
TALLEST = 402        # a pikeman with his halberd
ENGINE = 320
FRAMES = ("peasant", "crossbow", "mace", "sword", "pike", "archer", "knight",      # 0..6: the game's troop types
          "catapult", "tower", "ram", "oil",                                       # 7..10: its siege engines
          "strip", "icon-hold", "icon-mop", "icon-line", "icon-column", "icon-split")   # 11..16


def frame(path, tallest):
    im = Image.open(path).convert("RGBA")
    r, g, b, a = im.split()
    # multiplied by the alpha before the picture is made smaller: no dark or light rim from the hidden pixels
    im = Image.merge("RGBA", [ImageChops.multiply(c, a) for c in (r, g, b)] + [a])
    if tallest:
        k = min(WIDTH / im.width, tallest / im.height)
        im = im.resize((max(1, round(im.width * k)), max(1, round(im.height * k))), Image.LANCZOS)
    r, g, b, a = im.split()   # (Lanczos may ring past the alpha)
    im = Image.merge("RGBA", [ImageChops.darker(c, a) for c in (r, g, b)] + [a])
    return im.width, im.height, im.tobytes("raw", "BGRA")


def pack(folder):
    frames = [frame(os.path.join(folder, n + ".png"), TALLEST if i < 7 else ENGINE if i < 11 else 0) for i, n in enumerate(FRAMES)]
    at = 8 + 8 * len(frames)
    head = b"L2TC" + struct.pack("<i", len(frames))
    for w, h, px in frames:
        head += struct.pack("<2Hi", w, h, at)
        at += len(px)
    return head + b"".join(px for _, _, px in frames)


def main():
    if len(sys.argv) != 3:
        sys.exit(__doc__)
    data = pack(sys.argv[1])
    os.makedirs(os.path.dirname(os.path.abspath(sys.argv[2])), exist_ok=True)
    with open(sys.argv[2], "wb") as f:
        f.write(data)
    print("%s: %d bytes" % (sys.argv[2], len(data)))


if __name__ == "__main__":
    main()
