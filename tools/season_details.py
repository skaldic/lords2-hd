# Seasonal battlefields, the extra details for spring, summer and autumn: a second look of every tile
# (look B), blended in patches by the same battlefield-fixed pattern as winter's bare ground (gp_ground in
# hd\lords2hd.c reads any season's sheet with the two-look header; no DLL change).
#   look A: spring and autumn exactly as season_battle.recolour_sheet makes them (1.9.0's art, byte for
#           byte); summer the original sheet.
#   look B: spring  meadow flowers on the open grass; the woods' crowns a fresher green with dotted blossom
#                   on their sunlit tops (white on the bluer crowns, pink on the yellower); most bushes too
#           summer  tall meadow grass going to seed: a little warmer, golden blade tips, seed heads, a few
#                   poppies, ox-eye daisies and cornflowers
#           autumn  sparse muted fallen leaves; the woods a soft brown-gold where look A is red-brown
# The looks were agreed with the user on 2026-12-05 from offline renders (spring at once, autumn softened
# twice, summer reworked and softened once): keep the numbers unless the user asks.
# Everything is drawn from the tile's own pixels (colour masks, its crowns' light) or as small marks inside
# the tile, so tiles still join; the big shapes come from the pattern. Procedural only, no AI repaint.
# Used by season_battle.py (it writes these unless -nodetails); on its own:
#   season_details.py <lords2hd.pak or a folder of t32_*.bin> <out folder> [sheets...]
# Needs numpy and scipy.
import sys, os, struct
import numpy as np
from scipy import ndimage
import season_battle as sb

SEASONS = ('spring', 'summer', 'autumn')
SHARE = {'spring': 0.40, 'summer': 0.35, 'autumn': 0.45}   # of the open ground in look B
# gp_weight's "bite" pivots on brightness 150 (tuned for snow). Grass is darker (look A's grass tiles: mean
# 52-62), so the bite always takes its limit, GP_BITE * GP_BITE_MAX = 1.6 * 0.15, and moves every patch edge
# out by that much: the level is written that much higher so the share comes out as asked (measured on the
# real tiles over an 80 x 80 field: 40%, 35%, 45%).
BITE_SHIFT = 1.6 * 0.15

def rng_for(sheet, frame, season):
    return np.random.default_rng(sum(map(ord, sheet)) * 1009 + frame * 7919 + SEASONS.index(season) + 1)

def stamp(out, ys, xs, colours, shape_fn, lum_ref):
    """small marks: shape_fn(i) gives the (dy, dx, weight) pixels of mark i; a negative weight darkens
    (its shadow, towards the bottom right as the game's light falls)"""
    H, W = out.shape[:2]
    for i, (y, x) in enumerate(zip(ys, xs)):
        c = np.asarray(colours[i])
        shade = float(np.clip(0.80 + 1.4 * (lum_ref[y, x] - 0.20), 0.65, 1.15))
        for dy, dx, w in shape_fn(i):
            yy, xx = y + dy, x + dx
            if 0 <= yy < H and 0 <= xx < W:
                out[yy, xx] = out[yy, xx] * (1 + w) if w < 0 else out[yy, xx] * (1 - w) + c * shade * w
    return out

def on_stone(rgb):
    """0..1: the moss on a boulder or a wall, green as grass but duller: nothing grows tall or flowers there"""
    h, s, v = sb.hsv(ndimage.gaussian_filter(rgb, (2.5, 2.5, 0), mode='nearest'))
    return 1 - sb.smooth(0.62, 0.74, s)

def open_grass(rgb, sheet, frame):
    """where small things may lie: open grass, not woods, not deep shadow, not a wet bank or marsh"""
    h, s, v, green, water, grey, leaf, straw = sb.weights(rgb)
    if sheet not in sb.WOODS: leaf = np.zeros_like(leaf)
    m = sb.open_ground(green, leaf) if sheet in sb.WOODS else green * (1 - leaf)
    bank, rim, marsh, shelf = sb.wet_maps(rgb, sheet, frame)
    return m * (1 - np.clip(bank * 2, 0, 1)) * (1 - marsh) * sb.smooth(0.10, 0.18, v)

# The bushes with green on them. The other tiles of 124-143 are brown mounds that read as rocks (124, 128-130, 132),
# mossy rocks (131, 138), planks (140-143) or plain grass: blossom on those looked like rocks in bloom (a player, 2026-12-13).
BUSHES = {'t32_bat1': (125, 127, 134, 135, 136, 137, 139)}

def canopy_map(rgb, sheet, frame):
    """(canopy 0..1, crown light 0..1, v), or (None, None, v) where there is none: the woods' crowns in a
    woods tile (not its open grass, nor the woods' shadow cast on the grass), or a bush. The crown light is
    the tile's own smoothed brightness, so it is continuous wherever the tiles join"""
    h, s, v, green, water, grey, leaf, straw = sb.weights(rgb)
    bush = frame in BUSHES.get(sheet, ())
    if sheet not in sb.WOODS or (leaf.mean() <= 0.15 and not bush):
        return None, None, v
    if bush:
        # the bush: what differs from the grass round it (the grass's colour taken at the tile's border)
        border = np.concatenate([rgb[:3].reshape(-1, 3), rgb[-3:].reshape(-1, 3), rgb[:, :3].reshape(-1, 3), rgb[:, -3:].reshape(-1, 3)])
        d = np.abs(ndimage.gaussian_filter(rgb, (1.5, 1.5, 0)) - np.median(border, 0)).sum(-1)
        c = ndimage.binary_opening(d > 0.12, iterations=2)
        c = ndimage.binary_fill_holes(ndimage.binary_closing(c, iterations=2))
        if c.mean() > 0.6: c[:] = False   # (not a bush on grass after all: an earlier mask turned such tiles white)
        c = c.astype(np.float32)
    else:
        cast, _ = sb.cast_shadow_mask(v, green, leaf, 0.05)
        c = (1 - sb.open_ground(green, leaf)) * (1 - cast)
    c = ndimage.gaussian_filter(c.astype(np.float32), 0.8) * sb.smooth(0.01, 0.03, v)
    light = sb.smooth(0.035, 0.17, ndimage.gaussian_filter(v, 1.0))
    return np.clip(c, 0, 1), light, v

def details(look_a, rgb, season, sheet, frame):
    """look B of one tile (float RGB 0..1), from look A and the original (summer) rgb"""
    out = look_a.copy()
    m = open_grass(rgb, sheet, frame)
    rng = rng_for(sheet, frame, season)
    H, W = out.shape[:2]
    def scatter(density):
        cand = rng.random((H, W)) < density * m
        clump = ndimage.gaussian_filter(rng.random((H, W)), 4)   # flowers and leaves gather a little
        cand &= clump > np.quantile(clump, 0.50)
        return np.nonzero(cand)
    if season != 'autumn': m = m * (1 - on_stone(rgb))   # (leaves do fall on rocks)
    if season == 'spring':
        out = sb.mix(out, np.clip(out * np.array([1.04, 1.07, 0.96]), 0, 1), m * 0.8)   # the meadow a touch fresher
        L = sb.luma(look_a)
        ys, xs = scatter(0.045)
        kinds = rng.choice(4, len(ys), p=[0.42, 0.38, 0.12, 0.08])   # buttercup, daisy, clover pink, speedwell blue
        pal = [(0.88, 0.76, 0.16), (0.90, 0.90, 0.84), (0.80, 0.47, 0.62), (0.50, 0.60, 0.90)]
        big = rng.random(len(ys)) < 0.55
        out = stamp(out, ys, xs, [pal[k] for k in kinds],
                    lambda i: [(0, 0, 1), (0, 1, 1), (1, 0, 1), (1, 1, 1), (2, 2, -0.35), (1, 2, -0.25), (2, 1, -0.25)]
                    if big[i] else [(0, 0, 1), (0, 1, 0.6), (1, 1, -0.30)], L)
        for i, (y, x) in enumerate(zip(ys, xs)):   # the bigger daisies' yellow hearts
            if big[i] and kinds[i] == 1 and y + 1 < H and x + 1 < W:
                out[y + 1, x + 1] = out[y + 1, x + 1] * 0.3 + np.array([0.85, 0.70, 0.15]) * 0.7
        can, light, v0 = canopy_map(rgb, sheet, frame)
        if can is not None:
            hue, sat0, _ = sb.hsv(rgb)
            # young leaves: the crowns a fresher, lighter green
            out = sb.mix(out, sb.from_hsv(hue + (84 - hue) * 0.6, np.clip(sat0 * 1.05, 0, 1), np.clip(v0 * 1.55 + 0.01, 0, 1)), can * 0.85)
            # blossom on the upper, sunlit part of each crown, as florets (dotted), not a sheet
            pinkness = sb.smooth(96, 78, hue) * 0.85
            col = np.array([0.98, 0.96, 0.92]) * (1 - pinkness[..., None]) + np.array([0.98, 0.76, 0.86]) * pinkness[..., None]
            # (lighter after the in-game check, 2026-12-12: only the sunniest tops, sparser florets, about half the cover)
            shade = np.clip(0.50 + 2.0 * v0, 0.50, 0.92)[..., None]
            up = sb.smooth(0.10, 0.26, ndimage.gaussian_filter(v0, 1.0))
            g = ndimage.gaussian_filter(rng.random((H, W)), 0.7)
            grain = sb.smooth(np.quantile(g, 0.55), np.quantile(g, 0.80), g)
            out = sb.mix(out, np.clip(col * shade, 0, 1), np.clip(can * up * (0.15 + 0.85 * grain) * 0.75, 0, 0.6))
    elif season == 'summer':
        h, s, v = sb.hsv(out)
        out = sb.mix(out, sb.from_hsv(h + (62 - h) * 0.30, np.clip(s * 0.95, 0, 1), np.clip(v * 1.05 + 0.005, 0, 1)), m * 0.6)
        Lb = sb.luma(out)
        tips = sb.smooth(0.01, 0.06, Lb - ndimage.gaussian_filter(Lb, 2.0))   # the blades' bright tips
        straw = np.array([0.74, 0.62, 0.28]) * np.clip(0.75 + 1.6 * (Lb - 0.2), 0.7, 1.1)[..., None]
        out = sb.mix(out, np.clip(straw, 0, 1), m * tips * 0.33)
        ys, xs = scatter(0.009)   # seed heads, short strokes
        orient = rng.integers(0, 3, len(ys))
        heads = ([(0, 0, 0.9), (1, 0, 0.8), (2, 0, 0.5), (2, 1, -0.2)], [(0, 0, 0.9), (1, 1, 0.8), (2, 2, 0.5), (2, 3, -0.2)],
                 [(0, 1, 0.9), (1, 0, 0.8), (2, -1, 0.5), (3, -1, -0.2)])
        out = stamp(out, ys, xs, [(0.80, 0.70, 0.40)] * len(ys), lambda i: heads[orient[i]], sb.luma(out))
        ys, xs = scatter(0.0045)   # poppy, ox-eye daisy, cornflower
        kinds = rng.choice(3, len(ys), p=[0.5, 0.3, 0.2])
        pal = [(0.76, 0.16, 0.10), (0.90, 0.90, 0.84), (0.36, 0.48, 0.86)]
        out = stamp(out, ys, xs, [pal[k] for k in kinds], lambda i: [(0, 0, 1), (0, 1, 0.8), (1, 0, 0.8), (1, 1, -0.3)], sb.luma(out))
    elif season == 'autumn':
        out = sb.mix(out, np.clip(out * np.array([1.02, 0.98, 0.92]), 0, 1), m * 0.6)   # the grass a little faded
        ys, xs = scatter(0.013)   # fallen leaves
        pal = np.array([(0.64, 0.42, 0.18), (0.52, 0.28, 0.14), (0.66, 0.55, 0.26), (0.44, 0.31, 0.17)])
        kinds = rng.choice(4, len(ys), p=[0.35, 0.25, 0.20, 0.20])
        orient = rng.integers(0, 3, len(ys))
        leaves = ([(0, 0, 1), (0, 1, 1), (0, 2, 0.7), (1, 0, 0.8), (1, 1, 1), (2, 1, -0.35), (2, 2, -0.3), (1, 2, -0.2)],
                  [(0, 0, 1), (1, 0, 1), (2, 0, 0.7), (0, 1, 0.8), (1, 1, 1), (1, 2, -0.35), (2, 2, -0.3), (2, 1, -0.2)],
                  [(0, 0, 1), (0, 1, 0.8), (1, 0, 0.8), (1, 1, 1), (2, 2, -0.35), (1, 2, -0.25), (2, 1, -0.25)])
        out = stamp(out, ys, xs, [pal[k] * (0.85 + 0.3 * rng.random()) for k in kinds], lambda i: leaves[orient[i]], sb.luma(out))
        # the woods: a soft brown-gold, warmer on the crowns' lit tops; look A shows through about half
        can, light, v0 = canopy_map(rgb, sheet, frame)
        if can is not None:
            gold = sb.from_hsv(18 + 22 * light, 0.58 - 0.14 * light, np.clip(v0 * (1.5 + 0.5 * light) + 0.008, 0, 1))
            out = sb.mix(out, gold, np.clip(can * 0.7, 0, 0.55))
    return np.clip(out, 0, 1)

def look_b_sheet(orig, look_a, season, sheet):
    out = bytearray(look_a)
    for frame, w, h, p in sb.frames(orig):
        rgb = np.frombuffer(orig, np.uint8, w * h * 16, p).reshape(2 * h, 2 * w, 4)[..., 2::-1].astype(np.float32) / 255
        pa = np.frombuffer(look_a, np.uint8, w * h * 16, p).reshape(2 * h, 2 * w, 4)
        new = details(pa[..., 2::-1].astype(np.float32) / 255, rgb, season, sheet, frame)
        o = pa.copy()
        o[..., 2::-1] = np.round(new * 255).astype(np.uint8)
        out[p:p + w * h * 16] = o.tobytes()
    return bytes(out)

def with_details(orig, look_a, season, sheet):
    """the season's sheet with both looks: look A's frames as they are, then look B's that differ"""
    b = look_b_sheet(orig, look_a, season, sheet)
    sb.check_same_frames(orig, b)
    two = sb.two_looks(look_a, b, SHARE[season])
    n = struct.unpack_from('<I', two)[0]
    level = 4 + 4 * n + 8   # the header's third int: the pattern's level x 1000
    two = two[:level] + struct.pack('<i', round(1000 * (sb.gp_level(SHARE[season]) + BITE_SHIFT))) + two[level + 4:]
    sb.check_two_looks(orig, two)
    return two

def main():
    src, dst = sys.argv[1:3]
    want = sys.argv[3:] or sb.SHEETS
    os.makedirs(dst, exist_ok=True)
    for n, b in sb.read_sheets(src).items():
        if n not in want: continue
        for season in SEASONS:
            a = b if season == 'summer' else sb.recolour_sheet(b, season, n)
            two = with_details(b, a, season, n)
            open(os.path.join(dst, '%s_%s.bin' % (n, season)), 'wb').write(two)
            print('%s %s: %d bytes with its details' % (n, season, len(two)))

if __name__ == '__main__':
    main()
