# Offline 2.5D mockup of a battlefield: the field's HD ground rebuilt from a BattleLog dump (frame+3 per
# cell, all from t32_bat1), heights taken from its geography (ground rolls down to the rivers, banks,
# woods as a raised canopy, bridges as decks), lit by a sun and drawn isometric or tilted.
# Nothing here goes into the game: it's a picture to judge the look before any in-game work.
#   python iso_mockup.py <lords2hd-battle.txt> <t32_bat1.bin> <out folder> [season]
import sys, os, struct
import numpy as np
from PIL import Image
from scipy import ndimage

log, sheet, out = sys.argv[1], sys.argv[2], sys.argv[3]
season = sys.argv[4] if len(sys.argv) > 4 else "summer"
os.makedirs(out, exist_ok=True)
C = 64          # an HD cell
N = 80          # cells a side

# --- the cell grid -------------------------------------------------------------------------------
lines = open(log, encoding="latin-1").read().splitlines()
i = next(k for k, l in enumerate(lines) if l.startswith("map frame+3"))
frame = np.array([[int(lines[i + 1 + y][5 + 2 * x:7 + 2 * x], 16) for x in range(N)] for y in range(N)])

# --- the HD ground -------------------------------------------------------------------------------
b = open(sheet, "rb").read()
count = struct.unpack_from("<i", b, 0)[0]
offs = struct.unpack_from("<%di" % count, b, 4)
tiles = {}
for f in np.unique(frame):
    o = offs[f] if f < count else 0
    if not o:
        continue
    w, h = struct.unpack_from("<HH", b, o)
    hd = np.frombuffer(b, np.uint8, (2 * w) * (2 * h) * 4, o + 4 + w * h).reshape(2 * h, 2 * w, 4)
    tiles[f] = hd[:, :, [2, 1, 0]].astype(np.float32) / 255.0   # BGRA -> RGB
albedo = np.zeros((N * C, N * C, 3), np.float32)
for y in range(N):
    for x in range(N):
        t = tiles.get(frame[y, x])
        if t is not None:
            albedo[y * C:(y + 1) * C, x * C:(x + 1) * C] = t[:C, :C]

# --- what each pixel is --------------------------------------------------------------------------
r, g, bl = albedo[..., 0], albedo[..., 1], albedo[..., 2]
water = (bl > r + 0.12) & (g > r + 0.08)                          # the teal of the water tiles
water = ndimage.binary_opening(water, iterations=2)
cellk = np.repeat(np.repeat(frame, C, 0), C, 1)
bridge = (cellk >= 0x8c) & (cellk <= 0x9f)
woods = (cellk >= 0x40) & (cellk <= 0x7b)
# the woods' own pixels: the dark canopy inside and on the edge cells of a wood
lum = 0.3 * r + 0.59 * g + 0.11 * bl
woods = ndimage.binary_dilation(woods, iterations=C // 2) & (ndimage.gaussian_filter(lum, 4) < 0.13) & ~water   # grass is ~0.20, woods ~0.07
woods = ndimage.binary_closing(woods, iterations=3)
water &= ~bridge

# --- heights from the geography (in HD pixels) --------------------------------------------------
S = 4                                                            # worked out at 1/4 size, then smoothed up
ws = water[::S, ::S]
d = ndimage.distance_transform_edt(~ws) * S / C                  # cells from the nearest water
bank = 34.0 * (1 - np.exp(-d / 0.8))                             # a short, firm bank
valley = 150.0 * (1 - np.exp(-d / 9.0))                           # then the ground rolls up from the river
rng = np.random.default_rng(7)
noise = ndimage.gaussian_filter(rng.standard_normal(ws.shape), 9 * C / S / 2)
noise = noise / (np.abs(noise).max() + 1e-6)
rolling = 70.0 * noise * np.clip(d / 5.0, 0, 1)                   # gentle rolls, flat beside the water
hgt = bank + valley + rolling
hgt[ws] = -6.0                                                   # the water surface, below the banks
hgt = ndimage.gaussian_filter(hgt, 1.2)
hgt[ws] = -6.0
hgt = ndimage.zoom(hgt, S, order=1)[:N * C, :N * C]
can = ndimage.gaussian_filter(woods.astype(np.float32), 2.5) * ndimage.binary_dilation(woods, iterations=2)
bumps = ndimage.gaussian_filter(rng.standard_normal(hgt.shape), 5); bumps /= bumps.std()
canopy = can * (34.0 + 9.0 * bumps)
hgt = hgt + np.clip(canopy, 0, None)
deck = ndimage.binary_dilation(bridge, iterations=2)
hgt[bridge] = 30.0                                               # a level deck at the banks' top
hgt = np.where(deck & ~bridge, ndimage.gaussian_filter(hgt, 4), hgt)

# --- light ---------------------------------------------------------------------------------------
suns = {   # direction the light comes from (x right, y down, up), sun colour, sky colour
    "summer": ((-0.55, -0.45, 0.70), (1.00, 0.96, 0.86), (0.55, 0.62, 0.75)),
    "autumn": ((-0.70, -0.30, 0.45), (1.00, 0.84, 0.62), (0.50, 0.52, 0.62)),
    "winter": ((-0.60, -0.55, 0.35), (0.90, 0.92, 1.00), (0.60, 0.66, 0.78)),
    "spring": ((-0.50, -0.50, 0.65), (1.00, 0.98, 0.90), (0.56, 0.64, 0.74)),
}
L, sun, sky = suns[season]
L = np.array(L) / np.linalg.norm(L)
gy, gx = np.gradient(ndimage.gaussian_filter(hgt, 1.5) * 1.6)   # (light a little steeper than the shape: it reads better from above)
nrm = np.dstack([-gx, -gy, np.ones_like(hgt)])
nrm /= np.linalg.norm(nrm, axis=2, keepdims=True)
lam = np.clip((nrm * L).sum(2), 0, 1)
# cast shadows: march toward the sun on a smaller grid
Q = 4
hs = hgt[::Q, ::Q]
lit = np.ones_like(hs)
step = np.array([L[0], L[1]]) / np.hypot(L[0], L[1])
rise = L[2] / np.hypot(L[0], L[1]) * Q                           # height gained per small-grid step
yy, xx = np.mgrid[0:hs.shape[0], 0:hs.shape[1]].astype(np.float32)
for k in range(1, 40):
    sx = np.clip(xx + step[0] * k, 0, hs.shape[1] - 1).astype(int)
    sy = np.clip(yy + step[1] * k, 0, hs.shape[0] - 1).astype(int)
    lit = np.minimum(lit, np.clip(1 - (hs[sy, sx] - (hs + rise * k)) / 6.0, 0, 1))
lit = ndimage.zoom(ndimage.gaussian_filter(lit, 1), Q, order=1)[:N * C, :N * C]
amb = 0.55 + 0.15 * nrm[..., 2]
shade = (amb[..., None] * np.array(sky)) + (lam * lit)[..., None] * np.array(sun) * 0.85
col = albedo * shade
# water: a little sky in it, darker in the middle of the river
dw = ndimage.distance_transform_edt(water[::S, ::S]) * S / C
dw = ndimage.zoom(dw, S, order=1)[:N * C, :N * C]
col = np.where(water[..., None], col * (0.85 - 0.12 * np.clip(dw / 3, 0, 1))[..., None] + 0.08 * np.array(sky), col)
if season == "winter":
    snow = (~water & ~woods)[..., None]
    col = np.where(snow, col * 0.35 + 0.62 * shade * np.array([0.95, 0.97, 1.0]), col)
col = np.clip(col, 0, 1)

def save(img, name, maxw=None):
    im = Image.fromarray((np.clip(img, 0, 1) * 255).astype(np.uint8))
    if maxw and im.width > maxw:
        im = im.resize((maxw, round(im.height * maxw / im.width)), Image.LANCZOS)
    im.save(os.path.join(out, name), quality=90)
    print("wrote", name, im.size)

# --- projection ---------------------------------------------------------------------------------
def project(col, hgt, mode, k=2):
    """Splat every k-th pixel; each draws a short vertical span so slopes leave no holes."""
    c = col[::k, ::k]; h = hgt[::k, ::k] / k
    H, W = h.shape
    yy, xx = np.mgrid[0:H, 0:W]
    if mode == "iso":       # turned 45 degrees, 2:1
        sx = (xx - yy) + H
        sy = (xx + yy) * 0.5 - h
        depth = xx + yy
    else:                   # tilted: the game's axes, the far side squashed
        sx = xx.astype(np.float32)
        sy = yy * 0.72 - h * 0.9
        depth = yy
    sy = sy - sy.min() + 2
    ow, oh = int(sx.max()) + 3, int(sy.max()) + 12
    img = np.zeros((oh, ow, 3), np.float32) + np.array([0.06, 0.07, 0.08])
    order = np.argsort(depth, axis=None, kind="stable")
    fx = sx.ravel()[order].astype(int); fy = sy.ravel()[order]; fc = c.reshape(-1, 3)[order]
    # front neighbour's height decides how far down this pixel's span goes
    hf = np.roll(h, -1, 0); hf[-1] = h[-1]
    span = np.clip(np.ceil(h - hf).ravel()[order] + 1, 1, 8).astype(int)
    for s in range(8):
        m = span > s
        img[(fy[m] + s).astype(int), fx[m]] = fc[m]
        if mode == "iso":
            img[(fy[m] + s).astype(int), fx[m] + 1] = fc[m]
    return img

save(col, f"t25d-flat-lit-{season}.jpg", 2400)
save(albedo, "t25d-flat-original.jpg", 2400)
iso = project(col, hgt, "iso", 2)
save(iso, f"t25d-iso-{season}.jpg", 3000)
tilt = project(col, hgt, "tilt", 2)
save(tilt, f"t25d-tilt-{season}.jpg", 2400)
# a close look at the middle bridge, at full HD size
y0, x0 = 30 * C, 18 * C
crop = project(col[y0:y0 + 20 * C, x0:x0 + 26 * C], hgt[y0:y0 + 20 * C, x0:x0 + 26 * C], "iso", 1)
save(crop, f"t25d-iso-close-{season}.jpg", 2400)
