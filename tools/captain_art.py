"""Packs the captains' portraits and trait pictures into lords2hd\\sprites\\captains.bin, in the game's colours, for the
captain panel (hd\\captain_panel.h).

  captain_art.py <pictures folder> <Base01.256> <out.bin>

The folder holds p-<name>.png (portraits) and e-<name>.png (traits), as docs\\ideas\\captain-art\\build. The file is in
the HD sprite format: int count, int offsets[count], then per frame WORD w, WORD h, w*h 1x palette indices (none of
them 0, which is see-through) and 4*w*h bytes of BGRA 2x pixels."""
import os
import struct
import sys

from PIL import Image

PORTRAITS = ("reeve", "crossbow", "mace", "serjeant", "pikeman", "archer", "banneret", "mercenary")   # frames 0..7
TRAITS = ("castletaker", "castellan", "bold", "horse", "stubborn", "wary", "ambusher", "raider", "old",  # 8..16
          "maimed")                                                                                    # 17


def cut(im, w, h):
    """The middle of a wide picture, or the top of a tall one, in the shape w x h."""
    if im.width * h > im.height * w:
        part = im.height * w // h
        left = (im.width - part) // 2
        return im.crop((left, 0, left + part, im.height))
    return im.crop((0, 0, im.width, im.width * h // w))


def frame(path, w, h, pal):
    """One frame's bytes: the picture at 1x (indices) and 2x (BGRA), dithered to the palette."""
    pal_img = Image.new("P", (1, 1))
    pal_img.putpalette(pal[3:6] + pal[3:])   # entry 0 stands in for entry 1: nothing is quantized to see-through
    im = cut(Image.open(path).convert("RGB"), w, h)
    small = im.resize((w, h), Image.LANCZOS).quantize(palette=pal_img, dither=Image.FLOYDSTEINBERG)
    indices = bytes(v or 1 for v in small.tobytes())
    big = im.resize((2 * w, 2 * h), Image.LANCZOS).quantize(palette=pal_img, dither=Image.FLOYDSTEINBERG)
    bgra = big.convert("RGBA").tobytes("raw", "BGRA")
    return struct.pack("<2H", w, h) + indices + bgra


def pack(folder, palette):
    pal = [min(255, v * 4) for v in palette[:768]]   # 6-bit values
    frames = [frame(os.path.join(folder, "p-%s.png" % n), 80, 102, pal) for n in PORTRAITS]
    frames += [frame(os.path.join(folder, "e-%s.png" % n), 32, 32, pal) for n in TRAITS]
    frames += [frame(os.path.join(folder, "p-%s.png" % n), 56, 72, pal) for n in PORTRAITS]       # 18..25: the army's window
    frames += [frame(os.path.join(folder, "e-%s.png" % n), 64, 64, pal) for n in TRAITS]          # 26..35: the trait box
    frames += [frame(os.path.join(folder, "p-%s.png" % n), 34, 44, pal) for n in PORTRAITS]       # 36..43: the battle screens
    at = 4 + 4 * len(frames)
    head = [len(frames)]
    for f in frames:
        head.append(at)
        at += len(f)
    return struct.pack("<%di" % len(head), *head) + b"".join(frames)


def main():
    if len(sys.argv) != 4:
        sys.exit(__doc__)
    folder, palette, out = sys.argv[1:]
    with open(palette, "rb") as f:
        data = pack(folder, f.read())
    os.makedirs(os.path.dirname(os.path.abspath(out)), exist_ok=True)
    with open(out, "wb") as f:
        f.write(data)
    print("%s: %d bytes" % (out, len(data)))


if __name__ == "__main__":
    main()
