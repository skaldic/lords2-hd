# Seasonal battlefields, art draft: spring, autumn and winter versions of the battle tile sheets
# (t32_bat1 the open field; t32_stn1/stn2 the stone castle, t32_wod1/wod2 the wooden castle: the
# exe's sheet table at 0x4da550, loader FUN_004987b7). Only the 2x pixels change: every frame's size and
# 1x indices stay byte for byte, so the game draws and stamps the tiles exactly as before (in spring and
# autumn the frame table too; winter's is longer, see below).
# The grass, stone and roofs are recoloured by the pixel's own colour, so tiles still join each other and
# the open field's grass matches the castles' grass. What looks further than one pixel (the winter's cast
# shadows and evened-out snow, the banks and marsh) stays inside its own tile.
# The patch already picks lords2hd\sprites\<sheet>_<season>.bin by the season (season_name in
# hd\lords2hd.c) when Seasons is on, so DO NOT write these into a game's lords2hd\sprites folder
# before the art is approved: they would show in campaign battles at once.
# Winter has two looks of every tile with grass on it: snow, and bare (frosted dead grass on frozen earth).
# The patch blends them by a pattern fixed to the battlefield (gp_ground in hd\lords2hd.c), so the bare
# patches run across tiles and never repeat. Drawn into the tiles instead they could only be stamps of one
# cell: a map's open ground is 16 grass tiles laid at random. The winter file keeps the game's frames first,
# then the bare looks, with a short header after the frame table that also says how much is bare.
# The colours come from measuring every lord's troops against the ground (CIELAB): half their outline is
# near-black and a quarter steel or white cloth (L* about 78). On snow at L* 72 the pale parts melted into
# it; on dark mud (L* 30) the dark troops do. So the snow is a softer grey, L* 65 to 70 (medium 66), and
# the bare ground is frosty, L* about 47, and only ever a part of the field.
# Spring, summer and autumn have two looks too (season_details.py): the season as here (summer: the original),
# and the same with its details (flowers and blossom; meadow grass going to seed; fallen leaves and softer
# woods), blended in patches by the same pattern. -nodetails writes 1.9.0's single-look spring and autumn
# and no summer sheet.
# usage: season_battle.py <lords2hd.pak or a folder of t32_*.bin> <out folder> [-winter light|medium|heavy] [-nodetails] [-preview]
#   writes <out>\<sheet>_<season>.bin for spring, summer, autumn, winter; -winter: how much snow (default medium);
#   -preview also writes <out>\preview\<sheet>.png: the sheet in summer | spring | autumn | winter | bare
#   winter, side by side.
# Needs Python with numpy and scipy (and Pillow for -preview).
import sys, os, struct
import numpy as np

SHEETS = ['t32_bat1', 't32_stn1', 't32_stn2', 't32_wod1', 't32_wod2']
SEASONS = ['spring', 'autumn', 'winter']

# The winter looks: the snow's two colours (its shaded and its lit parts) and the share of the open ground
# that is bare.
WINTER = {
    'light':  dict(cold=(0.518, 0.570, 0.643), white=(0.782, 0.835, 0.900), bare=0.34),
    'medium': dict(cold=(0.530, 0.582, 0.655), white=(0.800, 0.852, 0.918), bare=0.22),
    'heavy':  dict(cold=(0.580, 0.632, 0.706), white=(0.850, 0.895, 0.955), bare=0.10),
}
winter_look = WINTER['medium']

def read_sheets(src):
    """{sheet: bytes} from a pak (v2: magic, count, index offset, version; 56-byte entries) or a folder"""
    out = {}
    if os.path.isdir(src):
        for n in SHEETS:
            p = os.path.join(src, n + '.bin')
            if os.path.exists(p): out[n] = open(p, 'rb').read()
        return out
    with open(src, 'rb') as f:
        _, count, index, version = struct.unpack('<4I', f.read(16))
        if version != 2: raise SystemExit('pak version %d, not 2' % version)
        f.seek(index)
        ents = {}
        for _ in range(count):
            e = f.read(56)
            ents[e[:48].split(b'\0')[0].decode()] = struct.unpack('<2I', e[48:])
        for n in SHEETS:
            if 'sprites/%s.bin' % n in ents:
                off, size = ents['sprites/%s.bin' % n]
                f.seek(off); out[n] = f.read(size)
    return out

def frames(b):
    """(frame, w, h, offset of the 2x pixels) of every frame in a sprite-format sheet"""
    count = struct.unpack_from('<I', b)[0]
    for i, o in enumerate(struct.unpack_from('<%dI' % count, b, 4)):
        if o:
            w, h = struct.unpack_from('<HH', b, o)
            yield i, w, h, o + 4 + w * h

def smooth(e0, e1, x):
    t = np.clip((x - e0) / (e1 - e0), 0, 1)
    return t * t * (3 - 2 * t)

def hsv(rgb):
    r, g, b = rgb[..., 0], rgb[..., 1], rgb[..., 2]
    mx = rgb.max(-1); mn = rgb.min(-1); c = mx - mn
    h = np.zeros_like(mx)
    m = c > 1e-6
    rr = m & (mx == r); gg = m & (mx == g) & ~rr; bb = m & ~rr & ~gg
    h[rr] = ((g - b)[rr] / c[rr]) % 6
    h[gg] = (b - r)[gg] / c[gg] + 2
    h[bb] = (r - g)[bb] / c[bb] + 4
    return h * 60, np.where(mx > 0, c / np.maximum(mx, 1e-6), 0), mx

def from_hsv(h, s, v):
    h = (h % 360) / 60; c = v * s; x = c * (1 - np.abs(h % 2 - 1)); z = np.zeros_like(h)
    i = np.floor(h).astype(int) % 6
    r = np.choose(i, [c, x, z, z, x, c]); g = np.choose(i, [x, c, c, x, z, z]); b = np.choose(i, [z, z, x, c, c, x])
    return np.stack([r, g, b], -1) + (v - c)[..., None]

def luma(rgb): return rgb[..., 0] * 0.299 + rgb[..., 1] * 0.587 + rgb[..., 2] * 0.114

def weights(rgb):
    """soft masks from the colour alone, measured on t32_bat1: open grass is bright yellow-green (hue 50-94,
    v ~0.26), the woods' leaves dark blue-green (hue 112-148, v ~0.08), water teal (hue 153-171) and never
    darker than v ~0.19 - so dark blue-green is leaves, bright blue-green is water"""
    h, s, v = hsv(rgb)
    lit = smooth(0.006, 0.02, v)                                   # near-black has no hue to trust
    water = smooth(146, 153, h) * (1 - smooth(196, 210, h)) * smooth(0.13, 0.18, v) * smooth(0.40, 0.55, s)
    # from hue 44-52: the grass's yellow blade highlights are hue 50-58; thatch, roofs and stakes 24-46
    green = smooth(44, 52, h) * (1 - smooth(178, 192, h)) * smooth(0.12, 0.28, s) * lit * (1 - water)
    # 0 grass ... 1 woods: blue-green AND dark (the castles' grass is as blue in the walls' shadow, but lighter)
    leaf = smooth(98, 114, h) * (1 - smooth(0.11, 0.20, v))
    grey = 1 - smooth(0.10, 0.22, s)
    # thatch and light timber (roofs, stakes, bridge planks): bright orange-tan
    straw = smooth(18, 26, h) * (1 - smooth(50, 58, h)) * smooth(0.35, 0.55, s) * smooth(0.45, 0.70, v) * (1 - green)
    return h, s, v, green, water, grey, leaf, straw

def cast_shadow_mask(v, green, leaf, dark=0.05):
    """(cast, specks): cast, near-black next to open grass (not woods), a shadow cast on the ground, fading
    back to black within ~5-16 2x pixels so the crevices between rocks stay dark (dark = 0.10 in the castle
    sheets, whose boulders cast dark green shadows, with no woods to confuse); specks, grass pixels too few
    and scattered to be open ground (inside a shadow), which count as shadow"""
    from scipy import ndimage
    grass_all = (green > 0.5) & (leaf < 0.3)
    n = 4   # past the tile's edge counts as more of the same: without this the opening took every tile's
    # corners off the grass, and they showed as a grid of blue dots on the snow
    grass = ndimage.binary_opening(np.pad(grass_all, n, mode='edge'), iterations=2)[n:-n, n:-n]
    specks = (grass_all & ~grass).astype(np.float32)
    blk = (v < dark) | (specks > 0)
    if not blk.any() or not grass.any(): return np.zeros(v.shape, np.float32), specks
    d = ndimage.distance_transform_edt(~grass)
    return (blk * (1 - smooth(5.0, 16.0, d))).astype(np.float32), specks

def thatch_mask(h, s, v, green, straw):
    """thatch, lit and shaded: the straw mask plus the roofs' shaded half, a deep saturated tan (hue 31-42,
    saturation 0.78-0.97); earth patches are duller (0.52-0.68) and redder, the stakes' dark sides darker"""
    shaded = smooth(29, 33, h) * (1 - smooth(42, 48, h)) * smooth(0.68, 0.78, s) * smooth(0.25, 0.38, v) * (1 - green)
    return np.maximum(straw, shaded)

def mix(a, b, w): return a * (1 - w[..., None]) + b * w[..., None]

WOODS = {'t32_bat1'}  # the sheets with woods; in the castle sheets dark blue-green is grass in a wall's shadow

def bare_ground(L, snow):
    """frozen ground where the snow is thin: cold grey-brown earth in the grass's gaps, frosted dead grass
    on its blades, and a little snow still lying on the brightest of them"""
    earth = np.array([0.370, 0.350, 0.325]); grass = np.array([0.565, 0.545, 0.490])
    k = smooth(0.08, 0.34, L)[..., None]
    g = earth * (1 - k) + grass * k
    t = 0.75 * smooth(0.24, 0.42, L)[..., None]
    return g * (1 - t) + snow * t

def open_ground(green, leaf):
    """where the bare look may show, 0..1: the green that isn't leaves. In a woods tile the sunlit leaves are
    as green as grass: there only green in one piece counts (the tile's edge counts as more of the same, so
    open ground still joins the next tile)"""
    w = (green * (1 - leaf)).astype(np.float32)
    if float(leaf.mean()) <= 0.15: return w
    from scipy import ndimage
    n = 8
    m = np.pad((green > 0.5) & (leaf < 0.3), n, mode='edge')
    m = ndimage.binary_dilation(ndimage.binary_opening(m, iterations=4), iterations=1)
    return w * m[n:-n, n:-n]

def season_rgb(rgb, season, sheet='t32_bat1', bare=False):
    """rgb: float 0..1, (..., 3) -> the season's colours; bare (winter): the look where the snow is thin"""
    h, s, v, green, water, grey, leaf, straw = weights(rgb)
    woods = float(leaf.mean()) > 0.15  # a woods tile: its black is the depth between the trees, not a cast shadow
    if sheet not in WOODS:
        leaf = np.zeros_like(leaf)  # (autumn turned the castles' shadowed grass rust, as if it were leaves)
    L = luma(rgb)
    out = rgb.copy()
    if season == 'spring':
        # young green: lighter and more yellow on the grass, fresher and lighter in the woods
        nh = h + (84 - h) * 0.45 * (1 - leaf) + (104 - h) * 0.35 * leaf
        nv = np.clip(v * (1.14 + 0.16 * leaf) + 0.01, 0, 1)
        g2 = from_hsv(nh, np.clip(s * (0.97 + 0.10 * leaf), 0, 1), nv)
        out = mix(out, g2, green)
        out = mix(out, from_hsv(h - 4, s, np.clip(v * 1.05, 0, 1)), water)
    elif season == 'autumn':
        # grass: straw and olive; woods: orange to red, yellow where the sun is on them
        gh = 50 - (h - 80) * 0.45
        wh = 32 - (h - 112) * 0.55 + 16 * smooth(0.10, 0.30, v)
        nh = np.clip(gh * (1 - leaf) + wh * leaf, 6, 62)
        ns = np.clip(s * (0.70 * (1 - leaf)) + 0.88 * leaf, 0, 1)
        nv = np.clip(v * (1.04 * (1 - leaf) + 2.1 * leaf) + 0.025 * leaf, 0, 1)
        out = mix(out, from_hsv(nh, ns, nv), green)
        out = mix(out, from_hsv(h - 6, s * 0.72, v * 0.88), water)  # colder, duller water
    elif season == 'winter':
        # snow on the grass, its brightness following the grass's (its shading stays); the woods stay dark
        # and blue-grey under the trees, snow on the sunlit tops of the leaves
        cold = np.array(winter_look['cold']); white = np.array(winter_look['white'])
        # gain 1.1: more made the grass tiles' small differences in brightness show as bands in the snow; and
        # each tile's snow is evened out to the open field's mean grass brightness (0.199; tiles differ by ~0.017,
        # which on white showed every tile with a hut or a rock on it as a square of another white)
        g = (green > 0.8) & (leaf < 0.2)
        shift = float(np.clip(0.199 - L[g].mean(), -0.04, 0.04)) * float(smooth(0.05, 0.25, g.mean())) if g.any() else 0.0
        k = np.clip(0.70 + 1.1 * (L + shift - 0.12), 0.45, 1.0) * (1 - 0.12 * leaf)
        t = smooth(0.55, 0.95, k)[..., None]
        snow = (0.30 + 0.70 * k)[..., None] * (cold * (1 - t) + white * t)
        if bare:
            b = (open_ground(green, leaf) if sheet in WOODS else 1 - leaf)[..., None]
            snow = snow * (1 - b) + bare_ground(L + shift, snow) * b
        shade = np.array([0.30, 0.36, 0.45]) * (0.55 + 2.2 * v)[..., None] + rgb * 0.25
        if bare:   # (the grass's darkest gaps: dark earth, not the snow's blue shade)
            shade = shade * (1 - b) + (np.array([0.215, 0.205, 0.190]) * (0.8 + 2.2 * v)[..., None] + rgb * 0.1) * b
        out = mix(out, mix(shade, snow, smooth(0.07, 0.22, v) * (1 - 0.25 * leaf)), green)
        out = mix(out, from_hsv(h + 8, s * 0.55, v * 0.80), water)  # dark grey winter water (not frozen)
        # stone, rock, wood and thatch: colder, with snow on the brightest (sunlit, upward) faces
        rest = (1 - green - water)[..., None]
        white = np.array([0.95, 0.97, 1.0])
        cool = rgb * np.array([0.94, 0.97, 1.03])
        dust = (smooth(0.50, 0.80, L) * (0.35 + 0.35 * grey))[..., None]
        out = out * (1 - rest) + (cool * (1 - dust) + white * dust) * rest
        # the rocks', logs' and huts' cast shadows are drawn black, which on snow looked like holes: a black
        # pixel near the grass is a shadow on the snow, blue-grey; deeper in, by the rock (a crevice), it stays.
        # Lone grass pixels inside such a shadow (which the snow had turned into white specks) go with it.
        if not woods:
            cast, specks = cast_shadow_mask(v, green, leaf, 0.05 if sheet in WOODS else 0.10)
            out = mix(out, cool, 0.9 * specks * (1 - cast))
            tint = np.array([0.30, 0.285, 0.265] if bare else [0.40, 0.46, 0.58])   # (on bare ground: dark earth)
            out = mix(out, tint * (0.85 + 0.3 * smooth(0.0, 0.05, v))[..., None], 0.9 * cast)
        # thatch roofs: snow over the whole roof, its own shading kept (the straw mask alone missed the shaded
        # half of a hut's roof, which left the roofs half white, half brown)
        roof = thatch_mask(h, s, v, green, straw)
        if roof.any():
            cold, white = np.array([0.70, 0.77, 0.90]), np.array([0.95, 0.97, 1.0])
            kr = np.clip(0.40 + 0.95 * L, 0.35, 1.0)
            tr = smooth(0.55, 0.95, kr)[..., None]
            out = mix(out, kr[..., None] * (cold * (1 - tr) + white * tr), 0.85 * roof)
    return np.clip(out, 0, 1)

# Where the ground is wet. Two sources, both inside the one tile (so nothing depends on the tile's neighbours):
#  - the water in the tile: land within a few pixels of it is the bank, water within a few pixels of land is
#    the river's edge (where ice forms first);
#  - the open field's dark wet patches (t32_bat1 16-31 and 249-251: marsh or rough ground, dark with glints
#    of water), whose edges are plain grass, so whatever is done inside them joins the tiles around.
MARSH = {'t32_bat1': set(range(16, 32)) | {249, 250, 251}}
BRIDGE = {'t32_bat1': set(range(144, 156))}  # the bridge's tiles (wood over water)

def wet_maps(rgb, sheet, frame):
    from scipy import ndimage
    h, s, v, green, water, grey, leaf, straw = weights(rgb)
    wm = water > 0.5
    bank = np.zeros(rgb.shape[:2], np.float32); rim = np.zeros_like(bank); marsh = np.zeros_like(bank); shelf = np.zeros_like(bank)
    if wm.any() and not wm.all():
        dl = ndimage.distance_transform_edt(~wm)           # land: 2x pixels to the nearest water
        # water: 2x pixels to the nearest land; beside the bridge only grass counts as shore, so its timbers
        # and their shadow on the water get no rim of ice
        dw = ndimage.distance_transform_edt(~(green > 0.3) if frame in BRIDGE.get(sheet, ()) else wm)
        bank = (1 - smooth(3.0, 14.0, dl)) * ~wm * green * (1 - leaf)
        rim = (1 - smooth(1.0, 4.5, dw)) * wm                # narrow: water still blocks, so no stream may look frozen over
        # (winter) thin ice a little further out, see wet_season: only on wide water, so a stream or a ditch
        # keeps as much open water as before. Wide: a 25 px disc fits (the tile's edge counts as more of the same)
        n = 26
        wide = ndimage.distance_transform_edt(np.pad(wm, n, mode='edge')) > 12.5
        wide = (ndimage.distance_transform_edt(~wide) < 13.0)[n:-n, n:-n] if wide.any() else np.zeros_like(wm)
        shelf = (1 - smooth(3.5, 7.0, dw)) * wm * wide
    if frame in MARSH.get(sheet, ()):
        dark = (1 - smooth(0.07, 0.16, v)) * lit_mask(v)
        marsh = np.clip(ndimage.gaussian_filter(dark.astype(np.float32), 2.0, mode='nearest') * 1.6, 0, 1)
    return bank, rim, marsh, shelf

def lit_mask(v): return smooth(0.006, 0.02, v)

def mud(L, base, lo=0.6, gain=1.5):
    """earth with the original's texture: base colour scaled by the pixel's own brightness"""
    return np.clip(np.asarray(base) * (lo + gain * L)[..., None], 0, 1)

def wet_season(out, rgb, season, bank, rim, marsh, shelf):
    """the season's look where it is wet, over the season's base colours"""
    L = luma(rgb)
    glint = smooth(0.35, 0.60, L) * marsh                  # the light specks in the marsh: standing water
    if season == 'winter':
        # banks: the snow broken by frozen mud, more mud in the grass's dark gaps; river edges: a rim of ice,
        # the middle stays open; marsh: frozen puddles (pale ice) in the middle, mud round them
        m = bank * (0.55 + 0.45 * (1 - smooth(0.15, 0.30, L)))
        out = mix(out, mud(L, [0.34, 0.30, 0.255], 0.7, 1.4), m)
        ice = np.clip(np.array([0.70, 0.77, 0.84]) * (0.82 + 0.5 * L)[..., None], 0, 1)
        # (the shelf: broken by the water's own ripples, dark water showing between; never the whole stream)
        out = mix(out, ice * 0.88, shelf * 0.45 * smooth(0.12, 0.30, L))
        out = mix(out, ice, rim * 0.75)
        core = smooth(0.80, 1.0, marsh)
        out = mix(out, mud(L, [0.40, 0.365, 0.315], 0.75, 1.3), marsh * (1 - core) * 0.9)
        frozen = np.clip(np.array([0.50, 0.57, 0.645]) * (0.72 + 1.5 * L)[..., None], 0, 1)   # grey-blue ice with the patch's texture
        out = mix(out, mix(frozen, np.array([0.80, 0.85, 0.92]) + 0 * out, glint), core * 0.75)
    elif season == 'autumn':
        # banks: damp grass that stays greener, a strip of wet earth at the water; marsh: dark mud, the water
        # in it catching the light
        out = mix(out, rgb * np.array([0.92, 1.0, 0.85]), bank * smooth(0.25, 0.6, bank) * 0.75)
        out = mix(out, mud(L, [0.27, 0.21, 0.14]), smooth(0.70, 0.95, bank))
        out = mix(out, mud(L, [0.20, 0.16, 0.10], 0.5, 1.2), marsh)
        out = mix(out, np.array([0.45, 0.50, 0.48]) * (0.6 + L)[..., None], glint)
    elif season == 'spring':
        # banks: lush, deeper green, then wet mud right at the water (meltwater); marsh: brown puddles
        lush = from_hsv(*hsv_tuple(rgb, hue=96, sat=1.05, val=1.12))
        out = mix(out, lush, bank * 0.7)
        out = mix(out, mud(L, [0.24, 0.19, 0.13]), smooth(0.80, 0.98, bank))
        core = smooth(0.50, 0.90, marsh)
        out = mix(out, mud(L, [0.22, 0.18, 0.12]), marsh * (1 - core))
        out = mix(out, np.array([0.16, 0.18, 0.15]) * (0.7 + 2.5 * L)[..., None], core * 0.6)
        out = mix(out, np.array([0.55, 0.60, 0.55]) * (0.6 + L)[..., None], glint)
    return np.clip(out, 0, 1)

def hsv_tuple(rgb, hue, sat, val):
    h, s, v = hsv(rgb)
    return h + (hue - h) * 0.3, np.clip(s * sat, 0, 1), np.clip(v * val, 0, 1)

def recolour_sheet(b, season, sheet='', bare=False):
    out = bytearray(b)
    for frame, w, h, p in frames(b):
        px = np.frombuffer(b, np.uint8, w * h * 16, p).reshape(2 * h, 2 * w, 4)
        rgb = px[..., 2::-1].astype(np.float32) / 255
        new = season_rgb(rgb, season, sheet, bare)
        new = wet_season(new, rgb, season, *wet_maps(rgb, sheet, frame))
        o = px.copy()
        o[..., 2::-1] = np.round(new * 255).astype(np.uint8)
        out[p:p + w * h * 16] = o.tobytes()
    return bytes(out)

# The winter patches' pattern, as hd\lords2hd.c computes it (gp_corner, gp_noise, gp_field).
GP_MAGIC = 0x50473242

def gp_noise(x, y, wave, seed):
    x = np.asarray(x, np.float64) / wave; y = np.asarray(y, np.float64) / wave
    ix = np.floor(x).astype(np.int64); iy = np.floor(y).astype(np.int64)
    tx = x - ix; ty = y - iy
    tx = tx * tx * (3 - 2 * tx); ty = ty * ty * (3 - 2 * ty)
    def corner(cx, cy):
        h = (cx * 374761393 + cy * 668265263 + seed * 2246822519) & 0xffffffff
        h = ((h ^ (h >> 13)) * 1274126177) & 0xffffffff
        return ((h ^ (h >> 16)) & 0xffff) / 32767.5 - 1
    a, b, c, d = corner(ix, iy), corner(ix + 1, iy), corner(ix, iy + 1), corner(ix + 1, iy + 1)
    return (a + (b - a) * tx) * (1 - ty) + (c + (d - c) * tx) * ty

def gp_field(x, y):
    """the pattern at battlefield positions in HD pixels (64 a cell)"""
    return gp_noise(x, y, 430, 1) + 0.55 * gp_noise(x, y, 170, 2) + 0.30 * gp_noise(x, y, 62, 3) + 0.16 * gp_noise(x, y, 27, 4)

def gp_level(share):
    """the level above which `share` of an 80 x 80 cell battlefield lies"""
    y, x = np.mgrid[0:80 * 64:8, 0:80 * 64:8]
    return float(np.quantile(gp_field(x, y), 1 - share))

def two_looks(a, b, share):
    """one sheet from two looks of it: a's frames as they are, then b's of the tiles that differ"""
    n = struct.unpack_from('<I', a)[0]
    offs = struct.unpack_from('<%dI' % n, a, 4)
    head = 4 + 4 * 2 * n + 16
    table, body = [0] * (2 * n), bytearray()
    for src, base in ((a, 0), (b, n)):
        for i, o in enumerate(offs):
            if not o: continue
            w, h = struct.unpack_from('<HH', src, o)
            data = src[o:o + 4 + w * h * 17]
            if base and data == a[o:o + len(data)]: continue   # no grass on it: the same either way
            table[base + i] = head + len(body)
            body += data
    return struct.pack('<I', 2 * n) + struct.pack('<%dI' % (2 * n), *table) + \
        struct.pack('<IIii', GP_MAGIC, n, round(1000 * gp_level(share)), 0) + bytes(body)

def check_two_looks(a, two):
    """the game's frames come first, their sizes and 1x indices as in the sheet they came from"""
    n = struct.unpack_from('<I', a)[0]
    assert struct.unpack_from('<I', two)[0] == 2 * n
    assert struct.unpack_from('<II', two, 4 + 4 * 2 * n) == (GP_MAGIC, n)
    ta, tt = struct.unpack_from('<%dI' % n, a, 4), struct.unpack_from('<%dI' % (2 * n), two, 4)
    assert next(o for o in tt if o) == 4 + 4 * 2 * n + 16
    for i, o in enumerate(ta):
        assert bool(o) == bool(tt[i])
        for t in (tt[i], tt[n + i]):
            if not t: continue
            w, h = struct.unpack_from('<HH', a, o)
            assert two[t:t + 4 + w * h] == a[o:o + 4 + w * h]

def check_same_frames(a, b):
    """the frame table and the 1x indices must stay byte for byte"""
    assert len(a) == len(b)
    count = struct.unpack_from('<I', a)[0]
    assert a[:4 + 4 * count] == b[:4 + 4 * count]
    for _, w, h, p in frames(a):
        assert a[p - w * h - 4:p] == b[p - w * h - 4:p]

def sheet_png(b):
    from PIL import Image
    tiles = []
    for _, w, h, p in frames(b):
        px = np.frombuffer(b, np.uint8, w * h * 16, p).reshape(2 * h, 2 * w, 4)
        idx = np.frombuffer(b, np.uint8, w * h, p - w * h).reshape(h, w)
        rgb = px[..., 2::-1].copy()
        rgb[~np.kron(idx != 0, np.ones((2, 2), bool))] = 40
        tiles.append(rgb)
    cols = 16; cw = max(t.shape[1] for t in tiles); ch = max(t.shape[0] for t in tiles)
    sheet = np.full(((len(tiles) + cols - 1) // cols * ch, cols * cw, 3), 40, np.uint8)
    for k, t in enumerate(tiles):
        y, x = k // cols * ch, k % cols * cw
        sheet[y:y + t.shape[0], x:x + t.shape[1]] = t
    return Image.fromarray(sheet)

def main():
    global winter_look
    args = sys.argv[1:]
    preview = '-preview' in args
    plain = '-nodetails' in args
    args = [a for a in args if a not in ('-preview', '-nodetails')]
    if not plain: import season_details
    if '-winter' in args:
        i = args.index('-winter')
        if args[i + 1] not in WINTER: raise SystemExit('-winter: ' + ', '.join(WINTER))
        winter_look = WINTER[args[i + 1]]
        del args[i:i + 2]
    src, dst = args[:2]
    os.makedirs(dst, exist_ok=True)
    sheets = read_sheets(src)
    missing = [n for n in SHEETS if n not in sheets]
    if missing: print('not found: ' + ', '.join(missing))
    for n, b in sheets.items():
        made = {'summer': b}
        if not plain:   # summer: the original with its details
            with open(os.path.join(dst, '%s_summer.bin' % n), 'wb') as f: f.write(season_details.with_details(b, b, 'summer', n))
        for season in SEASONS:
            out = recolour_sheet(b, season, n)
            check_same_frames(b, out)
            made[season] = out
            if season != 'winter' and not plain:
                out = season_details.with_details(b, out, season, n)
            if season == 'winter':
                made['bare'] = recolour_sheet(b, season, n, True)
                check_same_frames(b, made['bare'])
                two = two_looks(out, made['bare'], winter_look['bare'])
                check_two_looks(b, two)
                out = two
            with open(os.path.join(dst, '%s_%s.bin' % (n, season)), 'wb') as f: f.write(out)
        print('%s: %d bytes x %d seasons, winter with its bare looks %d' % (n, len(b), len(SEASONS), len(two)))
        if preview:
            from PIL import Image
            os.makedirs(os.path.join(dst, 'preview'), exist_ok=True)
            ims = [sheet_png(made[s]) for s in ('summer', 'spring', 'autumn', 'winter', 'bare')]
            W = sum(i.width for i in ims) + 8 * (len(ims) - 1)
            pv = Image.new('RGB', (W, ims[0].height), (20, 20, 20)); x = 0
            for i in ims: pv.paste(i, (x, 0)); x += i.width + 8
            pv.save(os.path.join(dst, 'preview', n + '.png'))

if __name__ == '__main__':
    main()
