"""Repaints the field battles' bridge (t32_bat1 frames 140-159, one block of 4 x 5 tiles) from the sheet's own wood, water
and grass: a clear shadow in place of the black one with holes in it, planks lit evenly from end to end, and ends as
wide as the deck (worn planks or trodden earth) instead of the narrow grey ones. Frame sizes and the 1x pictures stay.
The season recolouring takes a shadow on water for dead leaves or ice, so it gets the bridge without its shadows, and they are
laid over every finished sheet:
  python tools/bridge_repaint.py <t32_bat1.bin> <in folder>/t32_bat1.bin [planks|earth]
  python tools/season_battle.py <in folder> <out folder>
  python tools/bridge_repaint.py -shadows <in folder>/t32_bat1.bin <out folder>/t32_bat1*.bin"""
import sys, os
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import numpy as np
from scipy import ndimage
import season_battle as sb
S, FIRST = 64, 140

def tiles(b):
    return {f: np.frombuffer(b, np.uint8, w * h * 16, p).reshape(2 * h, 2 * w, 4)[..., 2::-1].astype(np.float32) / 255
            for f, w, h, p in sb.frames(b)}
def block(t): return np.vstack([np.hstack([t[FIRST + 4 * r + c] for c in range(4)]) for r in range(5)])
def poly(points, soft):   # 1 inside, softened
    from PIL import Image, ImageDraw
    im = Image.new('L', (256 * 4, 320 * 4)); ImageDraw.Draw(im).polygon([(x * 4, y * 4) for x, y in points], fill=255)
    return ndimage.gaussian_filter(np.asarray(im.resize((256, 320), Image.LANCZOS), np.float32) / 255, soft)
def noise(shape, wave, seed):
    y, x = np.mgrid[0:shape[0], 0:shape[1]]
    return sb.gp_noise(x, y, wave, seed).astype(np.float32)

def repaint(t, ends='planks'):   # the picture without the shadows, and the shadows (what to multiply it by)
    old = block(t)
    # the ground without the bridge: grass, the two banks and the water, whole tiles, so they join any neighbour
    rows = [(3, 6, 8, 5), (168, 169, 170, 169), (160, 161, 162, 163), (181, 180, 182, 181), (9, 2, 7, 4)]
    out = np.vstack([np.hstack([t[f] for f in r]) for r in rows])
    # the deck: its own lit planks (the lower third was nearly black), without the rail's shadow
    deck = old[64:262, 52:192].copy()
    deck[132:198] = old[96:162, 52:192]
    deck[:, :34] = deck[:, 34:68][:, ::-1]
    deck[132:198] = deck[132:198, ::-1]
    L = sb.luma(deck).mean(1)
    gain = 0.40 / np.maximum(ndimage.gaussian_filter1d(L, 12, mode='nearest'), 0.05)
    arch = 1.0 - 0.22 * np.abs(np.linspace(-1, 1, 198)) ** 2.2
    deck = np.clip(deck * (1 + 0.8 * (gain - 1))[:, None, None] * arch[:, None, None], 0, 1)
    # the ends, as wide as the deck
    y, x = np.mgrid[0:320, 0:256].astype(np.float32)
    rag = 5 * noise((320, 256), 19, 11) + 3 * noise((320, 256), 6, 12)
    for top in (True, False):
        d = (64 - y) if top else (y - 261)                  # pixels out from the deck
        length = 34 if ends == 'planks' else 42
        side = 4 + 0.0 * d if ends == 'planks' else 2 + 0.10 * d
        a = sb.smooth(-1.5, 2.5, np.minimum(x - 54 + side, 190 + side - x) + (0.5 if ends == 'planks' else 1.0) * rag * np.clip(d / 25, 0, 1))
        a = a * sb.smooth(-3, 4, length - d + rag * (0.8 if ends == 'planks' else 1.6)) * (d > 0)
        if ends == 'planks':
            wood = np.zeros((320, 256, 3), np.float32)
            src = deck[70:70 + 64]
            wy = (d.astype(int) % 64) if not top else (63 - d.astype(int) % 64)
            wood = src[np.clip(wy, 0, 63), np.clip(x.astype(int) - 52, 0, 139)]
            grey = sb.luma(wood)[..., None] * np.array([1.02, 0.94, 0.82])
            fill = (0.45 * wood + 0.55 * grey) * (0.86 - 0.006 * np.clip(d, 0, 40))[..., None]
            moss = sb.smooth(0.25, 0.75, noise((320, 256), 11, 21) + 0.6 * noise((320, 256), 4, 22) + np.clip(d, 0, 40) / 60 - 0.35)
            a = a * (1 - 0.75 * moss)
        else:
            Lg = sb.luma(out); grain = noise((320, 256), 2.5, 31) * 0.05 + noise((320, 256), 9, 32) * 0.05
            fill = np.clip(np.array([0.335, 0.262, 0.172]) * (0.72 + 0.9 * Lg + grain)[..., None], 0, 1)
            stone = sb.smooth(0.72, 0.86, noise((320, 256), 4.5, 41))[..., None] * 0.35
            fill = fill * (1 - stone) + np.array([0.44, 0.40, 0.34]) * stone
        out = out * (1 - a[..., None]) + fill * a[..., None]
    # the shadows on the ground and the water: what lies under them, darker
    sh = poly([(216, 70), (222, 66), (238, 84), (238, 116), (245, 124), (238, 134), (238, 179), (245, 187), (238, 197), (238, 262), (246, 272), (240, 281), (222, 266), (200, 262)], 1.6)
    sh = np.maximum(sh, poly([(20, 262), (44, 262), (62, 279), (56, 288), (42, 284)], 1.6))
    sh = np.maximum(sh, poly([(44, 260), (200, 260), (204, 268), (50, 268)], 1.8) * 0.8)
    shade = 1 - sh[..., None] * (1 - np.array([0.36, 0.39, 0.44]))
    # the bridge over it: deck, the left rail's shadow on the deck, the rails and posts as they were
    out[64:262, 52:192] = deck; shade[64:262, 52:192] = 1
    ds = poly([(50, 64), (63, 72), (63, 112), (69, 120), (63, 130), (63, 175), (69, 183), (63, 193), (63, 238), (71, 248), (63, 262), (50, 262)], 1.4)
    ds[:, 192:] = 0; ds[262:] = 0; ds[:64] = 0
    shade = shade * (1 - ds[..., None] * (1 - np.array([0.42, 0.42, 0.46])))
    for x0, x1, p0, p1 in ((20, 52, 17, 41), (192, 220, 197, 221)):
        out[64:262, x0:x1] = old[64:262, x0:x1]
        out[56:82, p0:p1] = old[56:82, p0:p1]; out[236:265, p0:p1] = old[236:265, p0:p1]
        shade[64:262, x0:x1] = 1; shade[56:82, p0:p1] = 1; shade[236:265, p0:p1] = 1
    return np.clip(out, 0, 1), shade

def change(b, fn):   # fn(tile's row, column, picture) for the bridge's tiles, in a sheet with one look or two
    out, looks = bytearray(b), 252
    for f, w, h, p in sb.frames(b):
        if not FIRST <= f % looks < FIRST + 20: continue
        r, c = divmod(f % looks - FIRST, 4)
        px = np.frombuffer(b, np.uint8, w * h * 16, p).reshape(2 * h, 2 * w, 4).copy()
        new = fn(np.s_[r * S:r * S + S, c * S:c * S + S], px[..., 2::-1].astype(np.float32) / 255)
        px[..., 2::-1] = np.round(np.clip(new, 0, 1) * 255).astype(np.uint8)
        out[p:p + w * h * 16] = px.tobytes()
    sb_same(b, out)
    return bytes(out)
def sb_same(a, b):   # the frame table and the 1x pictures stay byte for byte
    assert len(a) == len(b)
    for _, w, h, p in sb.frames(a): assert a[p - w * h - 4:p] == b[p - w * h - 4:p]

if __name__ == '__main__':
    if sys.argv[1] == '-shadows':
        shade = repaint(tiles(open(sys.argv[2], 'rb').read()))[1]
        for f in sys.argv[2:]:
            b = open(f, 'rb').read()
            open(f, 'wb').write(change(b, lambda at, px: px * shade[at]))
    else:
        b = open(sys.argv[1], 'rb').read()
        pic = repaint(tiles(b), sys.argv[3] if len(sys.argv) > 3 else 'planks')[0]
        open(sys.argv[2], 'wb').write(change(b, lambda at, px: pic[at]))
