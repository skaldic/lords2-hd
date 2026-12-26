// ---------------------------------------------------------------------------------------------
// Coats of arms: a player's own crest on his lord's shields. A PNG from the crests folder in the game's folder (made for
// the ones Korvus's coat of arms page saves), chosen on F10's Coats of arms tab, goes on the shields that show arms: the title's and the setup's big ones, the
// skirmish's, a battle's, and the banners of the nobles' hall. The 13 x 16 chips on the county map are plain colour in
// the game too and stay.
// Only our 2x pictures change, as they are stamped (stamp_sprite): the game's files and buffers are not touched, and
// where the HD art is off the game's own shield shows. The crest sits in a rim of the lord's colour, and its clear parts
// show that colour, so who is who stays plain; troops, flags and counties keep their colours.
// In a multiplayer game our dplayx.dll sends each player's crest to the others (multiplayer/dplayx/crest.c): the fixed
// size picture below, never the file.
#define CREST_W 120
#define CREST_H 136
#define CREST_BYTES (CREST_W * CREST_H * 4)
#define CREST_MAX_FILE (16 << 20)
#define CREST_MAX_SIDE 4096
typedef struct { DWORD hash; DWORD px[CREST_W * CREST_H]; } CREST;   // hash 0: none. px: BGRA, not premultiplied
static CREST g_crestOwn, g_crestOf[6];   // ours; the other players' by lord (1-5) in a multiplayer game
static BOOL g_shieldBlued;               // the game's buffer holds our blue battle shield (shield_loaded)

static DWORD crest_hash(const void *p, size_t n)   // FNV-1a, never 0 (crest.c has the same)
{
	DWORD h = 0x811c9dc5u;
	for (size_t i = 0; i < n; i++) h = (h ^ ((const BYTE *)p)[i]) * 0x01000193u;
	return h ? h : 1;
}

// The mean colour of a rectangle of a picture (sw x sh BGRA): out = B, G, R times its alpha, and the alpha (0-1).
static void crest_sample(const DWORD *src, int sw, int sh, float x0, float y0, float x1, float y1, float out[4])
{
	out[0] = out[1] = out[2] = out[3] = 0;
	x0 = max(x0, 0); y0 = max(y0, 0); x1 = min(x1, (float)sw); y1 = min(y1, (float)sh);
	if (x1 <= x0 || y1 <= y0) return;
	float total = 0;
	for (int y = (int)y0; y < sh && y < y1; y++) {
		float wy = min(y1, y + 1.0f) - max(y0, (float)y);
		for (int x = (int)x0; x < sw && x < x1; x++) {
			float wt = wy * (min(x1, x + 1.0f) - max(x0, (float)x));
			DWORD p = src[y * sw + x];
			float a = (p >> 24) / 255.0f * wt;
			out[0] += (p & 255) * a; out[1] += (p >> 8 & 255) * a; out[2] += (p >> 16 & 255) * a; out[3] += a;
			total += wt;
		}
	}
	if (total > 0) for (int i = 0; i < 4; i++) out[i] /= total;
}

// A picture of any size into a crest: what is drawn on it (alpha over 16) stretched to CREST_W x CREST_H.
static BOOL crest_from_pixels(const DWORD *src, int sw, int sh, CREST *c)
{
	int x0 = sw, y0 = sh, x1 = 0, y1 = 0;
	for (int y = 0; y < sh; y++) for (int x = 0; x < sw; x++) if (src[y * sw + x] >> 24 > 16) {
		x0 = min(x0, x); x1 = max(x1, x + 1); y0 = min(y0, y); y1 = max(y1, y + 1);
	}
	if (x1 - x0 < 8 || y1 - y0 < 8) return FALSE;
	float fx = (float)(x1 - x0) / CREST_W, fy = (float)(y1 - y0) / CREST_H;
	for (int y = 0; y < CREST_H; y++) for (int x = 0; x < CREST_W; x++) {
		float s[4];
		crest_sample(src, sw, sh, x0 + x * fx, y0 + y * fy, x0 + (x + 1) * fx, y0 + (y + 1) * fy, s);
		DWORD v = 0;
		if (s[3] > 0.002f) for (int k = 0; k < 3; k++) v |= (DWORD)min(255, (int)(s[k] / s[3] + 0.5f)) << (8 * k);
		c->px[y * CREST_W + x] = v | (DWORD)(s[3] * 255 + 0.5f) << 24;
	}
	c->hash = crest_hash(c->px, CREST_BYTES);
	return TRUE;
}

// The picture read with Windows' own decoder, on a thread of its own (COM is set up and let go there).
typedef struct { char path[2 * MAX_PATH]; DWORD *px; UINT w, h; const char *why; } crest_job;
static DWORD WINAPI crest_decode(LPVOID arg)
{
	crest_job *j = arg;
	j->why = "Windows can't read it as a picture";
	WCHAR wp[2 * MAX_PATH];
	if (!MultiByteToWideChar(CP_ACP, 0, j->path, -1, wp, 2 * MAX_PATH)) return 0;
	if (FAILED(CoInitializeEx(NULL, COINIT_MULTITHREADED))) return 0;
	IWICImagingFactory *wic = NULL; IWICBitmapDecoder *dec = NULL; IWICBitmapFrameDecode *fr = NULL; IWICFormatConverter *cv = NULL;
	GUID fmt;
	if (SUCCEEDED(CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&wic)) &&
		SUCCEEDED(IWICImagingFactory_CreateDecoderFromFilename(wic, wp, NULL, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &dec)) &&
		SUCCEEDED(IWICBitmapDecoder_GetContainerFormat(dec, &fmt)) && SUCCEEDED(IWICBitmapDecoder_GetFrame(dec, 0, &fr)) &&
		SUCCEEDED(IWICBitmapFrameDecode_GetSize(fr, &j->w, &j->h))) {
		if (!IsEqualGUID(&fmt, &GUID_ContainerFormatPng)) j->why = "not a PNG picture";
		else if (j->w < 16 || j->h < 16 || j->w > CREST_MAX_SIDE || j->h > CREST_MAX_SIDE) j->why = "it must be 16 to 4096 pixels wide and tall";
		else if (SUCCEEDED(IWICImagingFactory_CreateFormatConverter(wic, &cv)) &&
			SUCCEEDED(IWICFormatConverter_Initialize(cv, (IWICBitmapSource *)fr, &GUID_WICPixelFormat32bppBGRA, WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom)) &&
			(j->px = malloc((size_t)j->w * j->h * 4)) != NULL) {
			if (SUCCEEDED(IWICFormatConverter_CopyPixels(cv, NULL, j->w * 4, j->w * j->h * 4, (BYTE *)j->px))) j->why = NULL;
			else { free(j->px); j->px = NULL; }
		}
	}
	if (cv) IWICFormatConverter_Release(cv);
	if (fr) IWICBitmapFrameDecode_Release(fr);
	if (dec) IWICBitmapDecoder_Release(dec);
	if (wic) IWICImagingFactory_Release(wic);
	CoUninitialize();
	return 0;
}
static void crest_read(const char *path, CREST *c)   // c->hash 0: no crest in it (the log says why)
{
	static crest_job j;
	memset(&j, 0, sizeof j);
	c->hash = 0;
	lstrcpynA(j.path, path, sizeof j.path);
	HANDLE t = CreateThread(NULL, 0, crest_decode, &j, 0, NULL);
	if (!t) return;
	WaitForSingleObject(t, INFINITE);
	CloseHandle(t);
	if (j.px && !crest_from_pixels(j.px, (int)j.w, (int)j.h, c)) j.why = "nothing is drawn on it";
	free(j.px);
	if (c->hash) logf_("coat of arms: %s, %ux%u", path, j.w, j.h);
	else logf_("coat of arms: %s is not used: %s", path, j.why ? j.why : "no memory");
}

// ---- which shield a frame is ----
enum { CR_SHIELD, CR_STONE, CR_SCROLL, CR_BANNER };   // cut out (index 0 round it); on the battle panel's stone; on a scroll's parchment; a banner's cloth
typedef struct { const char *file; int first, step, kind, rim, slot; BOOL greys, chooser; } crest_sheet;
static const crest_sheet kCrestSheet[] = {
	{ "panels2",  205, 2, CR_SHIELD, 5, 0,  TRUE,  TRUE },    // the title's row of shields: colour, grey (taken) by turns
	{ "misc_sel",   0, 2, CR_SHIELD, 5, 10, TRUE,  FALSE },   // the setup's lords
	{ "misc_ske",   9, 1, CR_SHIELD, 5, 20, FALSE, FALSE },   // the skirmish: big
	{ "misc_ske",  14, 1, CR_SHIELD, 3, 25, FALSE, FALSE },   // and small
	{ "misc_bat",   7, 1, CR_STONE,  3, 30, FALSE, FALSE },
	{ "flags",      0, 1, CR_BANNER, 2, 35, FALSE, FALSE },
	{ "icon_tmp",  49, 1, CR_SCROLL, 3, 40, FALSE, FALSE },   // the scroll before a battle on the county map
};
#define CREST_SLOTS 45
// The sheet of a set (its name: file.pl8), the shield (1-5) frame index is and whether it is the grey one. NULL: none.
static const crest_sheet *crest_which(const char *name, int index, int *shield, BOOL *grey)
{
	const char *b = name;
	for (const char *p = name; *p; p++) if (*p == '\\' || *p == '/' || *p == ':') b = p + 1;
	for (int i = 0; i < (int)(sizeof kCrestSheet / sizeof *kCrestSheet); i++) {
		const crest_sheet *s = &kCrestSheet[i];
		int len = lstrlenA(s->file), k = index - s->first;
		if (k < 0 || k >= 5 * s->step || _strnicmp(b, s->file, len) || (b[len] && lstrcmpiA(b + len, ".pl8"))) continue;
		*shield = k / s->step + 1;
		*grey = s->greys && (k & 1);
		return s;
	}
	return NULL;
}

// Whose shield it is: the lord (1-5), or 0. The title's row goes by who took a shield, the rest by each lord's own.
static int crest_lord(int shield, BOOL chooser)
{
	if (chooser) { int l = *(const BYTE *)(0x0057cb40 + shield); return l <= 5 ? l : 0; }
	int me = *(const int *)0x0057c8cc;
	if (me >= 1 && me <= 5 && *(const BYTE *)(0x0057bf0a + me * 0x160) == shield) return me;
	for (int l = 1; l <= 5; l++) if (*(const BYTE *)(0x0057bf0a + l * 0x160) == shield) return l;
	return 0;
}
static const CREST *crest_of(int lord)
{
	if (!g_crests || lord < 1 || lord > 5) return NULL;
	const CREST *c = lord == *(const int *)0x0057c8cc ? &g_crestOwn : g_crests == 1 && *(const int *)0x00553030 ? &g_crestOf[lord] : NULL;
	return c && c->hash ? c : NULL;
}

// ---- the picture ----
static const BYTE kCrestLord[6][3] = { { 0 }, { 176, 16, 16 }, { 236, 186, 20 }, { 62, 60, 60 }, { 128, 34, 160 }, { 30, 60, 170 } };   // R, G, B

// Which pixels of a frame are the shield. A battle's is painted on the panel's stone: its outline is the skirmish's small
// one's, cut out and the same size (its rows' first and last columns); a scroll's is measured from its five. A cut-out
// one is its own; a banner's cloth is what hangs under its rod.
static const BYTE kStoneRow[35][2] = {
	{ 6, 21 }, { 0, 27 }, { 0, 27 }, { 0, 27 }, { 0, 27 }, { 0, 27 }, { 0, 27 }, { 0, 27 }, { 0, 27 }, { 0, 27 }, { 0, 27 }, { 0, 27 },
	{ 0, 27 }, { 0, 27 }, { 0, 27 }, { 0, 27 }, { 0, 27 }, { 0, 27 }, { 1, 26 }, { 1, 26 }, { 1, 26 }, { 2, 25 }, { 2, 24 }, { 3, 24 },
	{ 4, 23 }, { 4, 22 }, { 5, 22 }, { 6, 20 }, { 7, 19 }, { 8, 18 }, { 9, 18 }, { 10, 17 }, { 11, 16 }, { 12, 15 }, { 13, 14 } };
static const BYTE kScrollRow[36][2] = {
	{ 1, 0 }, { 1, 0 }, { 8, 25 }, { 3, 30 }, { 3, 30 }, { 3, 30 }, { 3, 30 }, { 3, 30 }, { 3, 30 }, { 3, 30 }, { 3, 30 }, { 3, 30 },
	{ 3, 30 }, { 3, 30 }, { 3, 30 }, { 3, 30 }, { 3, 30 }, { 3, 30 }, { 3, 30 }, { 3, 30 }, { 4, 29 }, { 5, 29 }, { 5, 28 }, { 6, 27 },
	{ 7, 27 }, { 8, 26 }, { 8, 25 }, { 8, 25 }, { 9, 24 }, { 10, 23 }, { 11, 22 }, { 12, 21 }, { 13, 20 }, { 14, 19 }, { 15, 19 }, { 1, 0 } };
static void crest_mask(int kind, const BYTE *idx, int w, int h, BYTE *m)
{
	for (int y = 0; y < h; y++) for (int x = 0; x < w; x++)
		m[y * w + x] = kind == CR_STONE ? w == 28 && h == 35 && x >= kStoneRow[y][0] && x <= kStoneRow[y][1] :
			kind == CR_SCROLL ? w == 32 && h == 36 && x >= kScrollRow[y][0] && x <= kScrollRow[y][1] : idx[y * w + x] && (kind != CR_BANNER || y >= 28);
}
static float crest_noise(int x, int y)   // -1 to 1
{
	DWORD n = (DWORD)x * 374761393u + (DWORD)y * 668265263u;
	n = (n ^ (n >> 13)) * 1274126177u;
	n ^= n >> 16;
	return ((n & 255) + (n >> 8 & 255)) / 255.0f - 1;
}
// The half width (0-1) of a shield at t (0 its top, 1 its point).
static float crest_shape(float t) { return t < 0 || t > 1 ? 0 : t < 0.35f ? 1 : powf(cosf((t - 0.35f) / 0.65f * 1.5707f), 0.8f); }

// A frame's 2x picture with the crest: hd (2w x 2h) is the game's shield. FALSE: no shield found in it.
static BOOL crest_draw(const CREST *c, const crest_sheet *s, int shield, BOOL grey, const BYTE *idx, int w, int h, const DWORD *hd, DWORD *out)
{
	int W = 2 * w, H = 2 * h, x0 = W, y0 = H, x1 = 0, y1 = 0, R = s->rim + 1;
	BYTE *m = malloc(w * h);
	if (!m) return FALSE;
	crest_mask(s->kind, idx, w, h, m);
	for (int y = 0; y < h; y++) for (int x = 0; x < w; x++) if (m[y * w + x]) {
		x0 = min(x0, 2 * x); x1 = max(x1, 2 * x + 2); y0 = min(y0, 2 * y); y1 = max(y1, 2 * y + 2);
	}
	if (x1 - x0 < 16 || y1 - y0 < 16) { free(m); return FALSE; }
	float ax = (float)x0, ay = (float)y0, aw = (float)(x1 - x0), ah = (float)(y1 - y0);   // where the crest goes
	if (s->kind == CR_BANNER) { float cx = (x0 + x1) / 2.0f; aw = min(58.0f, aw); ax = cx - aw / 2; ay = y0 + 22.0f; ah = min(70.0f, y1 - ay); }
	const BYTE *lord = kCrestLord[shield];
	for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
		if (!m[(y / 2) * w + x / 2]) { out[y * W + x] = hd[y * W + x]; continue; }
		float in, edge = 1;   // how much of the crest: 0 on the rim, 1 inside it; the outline is darker, as on the game's own
		if (s->kind == CR_BANNER) {
			float half = crest_shape((y + 0.5f - ay) / ah) * aw / 2 - s->rim, d = min(half - fabsf(x + 0.5f - ax - aw / 2), y + 0.5f - ay - s->rim);
			in = max(0, min(1, d + 0.5f));
		}
		else {
			int best = R * R;   // the nearest pixel outside, squared
			for (int dy = -R; dy <= R; dy++) for (int dx = -R; dx <= R; dx++) {
				int d2 = dx * dx + dy * dy, X = x + dx, Y = y + dy;
				if (d2 < best && (X < 0 || Y < 0 || X >= W || Y >= H || !m[(Y / 2) * w + X / 2])) best = d2;
			}
			in = max(0, min(1, sqrtf((float)best) - s->rim + 0.5f));
			edge = best < 2 ? 0.45f : best < 4 ? 0.7f : 1;
		}
		float px[4], col[3], u = (x - ax) / aw - 0.33f, v = ((y - ay) / ah - 0.25f) * 0.8f;
		float fx = CREST_W / aw, fy = CREST_H / ah;
		crest_sample(c->px, CREST_W, CREST_H, (x - ax) * fx, (y - ay) * fy, (x + 1 - ax) * fx, (y + 1 - ay) * fy, px);
		float light = s->kind == CR_BANNER && in <= 0 ? 0.8f : max(0.47f, 0.98f - 0.59f * sqrtf(u * u + v * v));   // lit from the upper left, matt
		light = (light + crest_noise(x, y) * 0.035f) * edge;
		for (int k = 0; k < 3; k++) {   // B, G, R
			float base = lord[2 - k];
			col[k] = (base + (px[k] + base * (1 - px[3]) - base) * in) * light;
		}
		if (grey) col[0] = col[1] = col[2] = (0.114f * col[0] + 0.587f * col[1] + 0.299f * col[2]) * 0.6f + 45;
		DWORD o = 0xff000000u;
		for (int k = 0; k < 3; k++) o |= (DWORD)max(0, min(255, (int)(col[k] + 0.5f))) << (8 * k);
		out[y * W + x] = o;
	}
	free(m);
	return TRUE;
}

// The frame's picture with its lord's crest, or NULL (none: the game's shield). Kept until something it is made from
// changes; its memory stays where it is, as a battle's queue of stamps holds it for the length of a redraw. *idx: the
// indices the game's own picture has on the screen (our blue battle shield's are not the set's).
static void shield_recolour(BYTE *px);
// The setup dims the row of a player who isn't ready, in place (FUN_004b13ed: each index through its table at 0x4eac60):
// the shield just drawn there is stamped once more, grey, over the indices the table made of its own (h_dim_box).
static struct { const BYTE *buf; int index, x, y; } g_crestSel;   // the last setup shield stamped with a crest (buf NULL: none)
static BOOL g_crestDim;
static const DWORD *crest_frame(const char *name, const BYTE *data, int index, const BYTE **idx, int w, int h, const DWORD *hd)
{
	static struct { const BYTE *data; DWORD hash; int w, h; BOOL ok; DWORD *px; BYTE blue[28 * 35]; } kept[CREST_SLOTS];
	int shield;
	BOOL grey;
	if (!g_crests) return NULL;
	const crest_sheet *s = crest_which(name, index, &shield, &grey);
	const CREST *c = s ? crest_of(crest_lord(shield, s->chooser)) : NULL;
	if (!c) return NULL;
	const BYTE *own = *idx;
	if (g_crestDim) {
		static BYTE dim[64 * 72];
		if (grey || w * h > (int)sizeof dim) return NULL;
		for (int i = 0; i < w * h; i++) dim[i] = (*idx)[i] ? ((const BYTE *)0x004eac60)[(*idx)[i]] : 0;
		*idx = dim;
		grey = TRUE; index++;
	}
	int slot = s->slot + index - s->first;
	if (kept[slot].data != data || kept[slot].hash != c->hash || kept[slot].w != w || kept[slot].h != h) {
		if (kept[slot].w * kept[slot].h != w * h) { free(kept[slot].px); kept[slot].px = malloc((size_t)w * h * 16); }
		kept[slot].data = data; kept[slot].hash = c->hash; kept[slot].w = w; kept[slot].h = h;
		kept[slot].ok = kept[slot].px && crest_draw(c, s, shield, grey, own, w, h, hd, kept[slot].px);
		if (s->kind == CR_STONE && w == 28 && h == 35) { memcpy(kept[slot].blue, *idx, sizeof kept[slot].blue); shield_recolour(kept[slot].blue); }
	}
	if (!kept[slot].ok) return NULL;
	if (s->kind == CR_STONE && shield == 5 && g_shieldBlued && w == 28 && h == 35) *idx = kept[slot].blue;
	return kept[slot].px;
}

// The screen has the palette the game last set (else it is fading to it).
static BOOL crest_pal_shown(const PALETTEENTRY *e)
{
	for (int i = 1; i < 256; i++) if (e[i].peRed >> 2 != GAME_PAL[i * 3] >> 2 || e[i].peGreen >> 2 != GAME_PAL[i * 3 + 1] >> 2 || e[i].peBlue >> 2 != GAME_PAL[i * 3 + 2] >> 2) return FALSE;
	return TRUE;
}

// ---- the skirmish's screens and a battle's side panel ----
// The sprite layer is not shown while a battle is on (screen_sprites), which the skirmish's screens count as, and the
// panel's shields are drawn before the battle's own layer is there. So the few shields drawn then are kept here and laid
// on the picture where the game's pixels of them still are (so nothing is emptied for a new screen: a battle loads more
// pictures after its panel is drawn).
#define CREST_LAY 8
#define CREST_LAY_PX (65 * 74)
typedef struct { int lord, x, y, w, h; DWORD hash; BYTE idx[CREST_LAY_PX]; DWORD px[CREST_LAY_PX * 4]; } crest_lay;
static crest_lay g_crestLay[CREST_LAY];   // hash 0: free. Under g_lock
static int g_crestLayN;                   // (the next one to take)
// A stamp at x, y of the frame (idx w x h, px and the game's own picture hd 2w x 2h).
static void crest_lay_add(int lord, const BYTE *idx, int w, int h, int x, int y, const DWORD *px, const DWORD *hd)
{
	const CREST *c = crest_of(lord);
	if (!c || w * h > CREST_LAY_PX) return;
	EnterCriticalSection(&g_lock);
	int n = -1;
	for (int i = 0; i < CREST_LAY && n < 0; i++) if (g_crestLay[i].hash && g_crestLay[i].x == x && g_crestLay[i].y == y) n = i;
	if (n < 0) n = g_crestLayN, g_crestLayN = (g_crestLayN + 1) % CREST_LAY;
	crest_lay *l = &g_crestLay[n];
	l->lord = lord; l->x = x; l->y = y; l->w = w; l->h = h; l->hash = c->hash;
	memcpy(l->px, px, (size_t)w * h * 16);
	for (int r = 0; r < h; r++) for (int q = 0; q < w; q++) {   // (not the stone round a battle's shield)
		int a = 2 * r * 2 * w + 2 * q, b = a + 2 * w;
		l->idx[r * w + q] = px[a] == hd[a] && px[a + 1] == hd[a + 1] && px[b] == hd[b] && px[b + 1] == hd[b + 1] ? 0 : idx[r * w + q];
	}
	LeaveCriticalSection(&g_lock);
}
// The colours a shield uses are the ones the game last set (else the screen is fading).
static BOOL crest_lay_lit(const crest_lay *l, const PALETTEENTRY *e)
{
	for (int i = 0; i < l->w * l->h; i++) {
		int v = l->idx[i];
		if (v && (abs((e[v].peRed >> 2) - (GAME_PAL[v * 3] >> 2)) > 1 || abs((e[v].peGreen >> 2) - (GAME_PAL[v * 3 + 1] >> 2)) > 1 || abs((e[v].peBlue >> 2) - (GAME_PAL[v * 3 + 2] >> 2)) > 1)) return FALSE;
	}
	return TRUE;
}
// frame: the game's picture, pitch bytes a row, its columns from to end - 1 those of the frame from sx on; out: the 2x
// picture, stride pixels a row, column c of frame at 2 * c + ox.
static void crest_overlay(const BYTE *frame, int pitch, int from, int end, int sx, DWORD *out, int stride, int ox, const PALETTEENTRY *pal)
{
	EnterCriticalSection(&g_lock);
	for (int i = 0; i < CREST_LAY; i++) {
		const crest_lay *l = &g_crestLay[i];
		const CREST *c = l->hash ? crest_of(l->lord) : NULL;
		if (!c || c->hash != l->hash || !crest_lay_lit(l, pal)) continue;
		int all = 0, hit = 0;
		for (int pass = 0; pass < 2; pass++) {
			for (int r = 0; r < l->h; r++) for (int q = 0; q < l->w; q++) {
				int v = l->idx[r * l->w + q], fx = l->x - sx + q, fy = l->y + r;
				if (!v) continue;
				if (!pass) all++;
				if (fx < from || fx >= end || fy < 0 || fy >= GAME_H || frame[fy * pitch + fx] != v) continue;
				if (!pass) { hit++; continue; }
				int at = 2 * fx + ox;
				if (at < 0 || at + 1 >= stride) continue;
				DWORD *o = out + 2 * fy * stride + at;
				const DWORD *p = l->px + 2 * r * 2 * l->w + 2 * q;
				o[0] = p[0]; o[1] = p[1]; o[stride] = p[2 * l->w]; o[stride + 1] = p[2 * l->w + 1];
			}
			if (hit * 3 < all) break;   // (drawn over: another screen, or a window; a few equal pixels are not the shield)
		}
	}
	LeaveCriticalSection(&g_lock);
}

// A shield drawn without a crest where one was stamped before (None chosen, or switched off): the old one is let go, as
// the game's pixels under both are the same and our own picture of the shield may not be stamped there at all.
static void crest_unstamp(const DWORD *crest, const char *name, int index, int x, int y, int w, int h)
{
	static BOOL any;
	int shield;
	BOOL grey;
	if (crest) { any = TRUE; return; }
	if (!any || !g_sprValid || !crest_which(name, index, &shield, &grey)) return;
	for (int r = max(0, y); r < min(GAME_H, y + h); r++)
		for (int c = max(0, x); c < min(MAX_W, x + w); c++) g_sprValid[r * MAX_W + c] = 0;
	rows_dirty(g_sprDirty, y, y + h);
}

// ---- the crests folder ----
// [Display] Crest: the chosen file's name; "none": the game's own shield; empty: nothing chosen yet, so the first picture
// that turns up in the folder is taken (and its name written down: a later one doesn't push it out).
#define CREST_FILES 200
static char g_crestPick[MAX_PATH];
static int g_crestCount;       // pictures in the folder, as last looked
static BOOL g_crestBad;        // the chosen file is there, but is no picture we can use
static BOOL g_crestMissing;    // and it is not there
static BOOL g_crestNews;       // something the panel shows changed

static void crest_dir(char *out, int n) { snprintf(out, n, "%s\\crests", g_gameDir); }
static BOOL crest_name_ok(const char *f)   // a plain name of a PNG (a '?': letters this Windows can't name in its own code page)
{
	int len = lstrlenA(f);
	return len > 4 && len < 200 && f[0] != ' ' && !strpbrk(f, "\\/:*?\"<>|") && !lstrcmpiA(f + len - 4, ".png");
}
static int crest_cmp(const void *a, const void *b) { return lstrcmpiA((const char *)a, (const char *)b); }
static int crest_list(char (*out)[MAX_PATH])   // in the order of their names
{
	char pat[MAX_PATH + 16];
	int n = 0;
	crest_dir(pat, MAX_PATH);
	lstrcatA(pat, "\\*.png");
	WIN32_FIND_DATAA fd;
	HANDLE h = FindFirstFileA(pat, &fd);
	if (h == INVALID_HANDLE_VALUE) return 0;
	do if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) && crest_name_ok(fd.cFileName)) lstrcpynA(out[n++], fd.cFileName, MAX_PATH);
	while (n < CREST_FILES && FindNextFileA(h, &fd));
	FindClose(h);
	qsort(out, n, sizeof *out, crest_cmp);
	return n;
}
static void crest_settings(void)
{
	GetPrivateProfileStringA("Display", "Crest", "", g_crestPick, sizeof g_crestPick, g_iniPath);
	if (lstrcmpiA(g_crestPick, "none") && !crest_name_ok(g_crestPick)) g_crestPick[0] = 0;
}
static void crest_pick(const char *name)
{
	lstrcpynA(g_crestPick, name, sizeof g_crestPick);
	WritePrivateProfileStringA("Display", "Crest", g_crestPick, g_iniPath);
}
// The panel's row: the next picture, after the last one none, then the first again. An empty folder leaves it as it is.
static void crest_next(void)
{
	static char f[CREST_FILES][MAX_PATH];
	int n = crest_list(f), k = 0;
	if (!n) return;
	while (k < n && lstrcmpiA(f[k], g_crestPick)) k++;
	crest_pick(k >= n ? f[0] : k + 1 < n ? f[k + 1] : "none");
}
// What the row says: the name without .png, in letters the game's lettering has.
static void crest_pick_text(char *v, int n)
{
	if (!g_crestPick[0] || !lstrcmpiA(g_crestPick, "none")) {
		snprintf(v, n, "%s", g_crestCount ? "None (the game's shield)" : "None (no pictures in the folder)");
		return;
	}
	char b[24];
	int len = lstrlenA(g_crestPick) - 4;
	lstrcpynA(b, g_crestPick, min(len + 1, (int)sizeof b));
	if (len >= (int)sizeof b) memcpy(b + sizeof b - 3, "..", 3);
	for (char *p = b; *p; p++) if (*p < 32 || *p > 126) *p = '-';
	snprintf(v, n, "%s%s", b, g_crestMissing ? " (not found)" : g_crestBad ? " (no usable PNG)" : "");
}
// Opens a folder of the player's in Explorer (made if it isn't there); on a thread of its own: Explorer may take its time.
static DWORD WINAPI folder_open_thread(LPVOID arg)
{
	char *dir = arg;
	HMODULE sh = LoadLibraryA("shell32.dll");
	HINSTANCE (WINAPI *run)(HWND, LPCSTR, LPCSTR, LPCSTR, LPCSTR, INT) = sh ? (void *)GetProcAddress(sh, "ShellExecuteA") : NULL;
	if (SUCCEEDED(CoInitializeEx(NULL, COINIT_APARTMENTTHREADED))) {
		INT_PTR r = run ? (INT_PTR)run(NULL, "open", dir, NULL, NULL, SW_SHOWNORMAL) : 0;
		if (r <= 32) logf_("folder: %s did not open (%d)", dir, (int)r);
		CoUninitialize();
	}
	free(dir);
	return 0;
}
static void folder_open(const char *dir)
{
	if (!CreateDirectoryA(dir, NULL) && GetLastError() != ERROR_ALREADY_EXISTS) logf_("folder: %s can't be made (error %lu)", dir, GetLastError());
	logf_("folder: opening %s", dir);
	if (g_remote) return;   // (a hidden test copy shows nothing on the desktop)
	char *own = _strdup(dir);
	HANDLE t = own ? CreateThread(NULL, 0, folder_open_thread, own, 0, NULL) : NULL;
	if (t) CloseHandle(t); else free(own);
}
static void crest_open_folder(void) { char dir[MAX_PATH]; crest_dir(dir, sizeof dir); folder_open(dir); }
// Our own picture read again when another is chosen or its file changes. TRUE: the shield is another now.
static BOOL crest_own_tick(void)
{
	static char f[CREST_FILES][MAX_PATH], was[MAX_PATH];
	static FILETIME when;
	static DWORD size;
	int n = crest_list(f);
	if (n != g_crestCount) { g_crestCount = n; g_crestNews = TRUE; }
	if (!g_crestPick[0] && n) { crest_pick(f[0]); g_crestNews = TRUE; }
	WIN32_FILE_ATTRIBUTE_DATA a;
	char path[2 * MAX_PATH] = "";
	BOOL named = g_crestPick[0] && lstrcmpiA(g_crestPick, "none");
	if (named) { crest_dir(path, MAX_PATH); lstrcatA(path, "\\"); lstrcatA(path, g_crestPick); }
	if (!named || !GetFileAttributesExA(path, GetFileExInfoStandard, &a) || (a.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) memset(&a, 0, sizeof a);
	if (!lstrcmpiA(was, g_crestPick) && a.nFileSizeLow == size && !CompareFileTime(&a.ftLastWriteTime, &when)) return FALSE;
	lstrcpynA(was, g_crestPick, sizeof was);
	size = a.nFileSizeLow; when = a.ftLastWriteTime;
	DWORD had = g_crestOwn.hash;
	g_crestOwn.hash = 0;
	g_crestMissing = named && !when.dwLowDateTime && !when.dwHighDateTime;
	if (named && !g_crestMissing) {
		if (a.nFileSizeHigh || size > CREST_MAX_FILE) logf_("coat of arms: %s is not used: over 16 MB", path);
		else crest_read(path, &g_crestOwn);
	}
	g_crestBad = named && !g_crestMissing && !g_crestOwn.hash;
	g_crestNews = TRUE;
	return g_crestOwn.hash != had;
}

// ---- kept up to date (the game's thread, about twice a second) ----
typedef void (WINAPI *CrestSetFn)(const void *, DWORD);
typedef DWORD (WINAPI *CrestGetFn)(DWORD lord, void *out, DWORD cap);
static void crest_tick(BOOL nowAlready)   // nowAlready: the player just chose one
{
	static DWORD last;
	static BOOL looked;
	static CrestSetFn set;
	static CrestGetFn get;
	DWORD now = GetTickCount();
	if (!nowAlready && last && now - last < 500) return;
	last = now ? now : 1;
	BOOL changed = crest_own_tick();
	if (!looked) {
		looked = TRUE;
		HMODULE dp = GetModuleHandleA("dplayx.dll");
		set = dp ? (CrestSetFn)GetProcAddress(dp, "LF_NetCrestSet") : NULL;
		get = dp ? (CrestGetFn)GetProcAddress(dp, "LF_NetCrestGet") : NULL;
	}
	static DWORD told;
	DWORD mine = g_crests ? g_crestOwn.hash : 0;
	if (set && mine != told) { set(mine ? g_crestOwn.px : NULL, mine ? CREST_BYTES : 0); told = mine; }
	BOOL game = *(const int *)0x00553030 != 0;
	for (int l = 1; l <= 5; l++) {
		CREST *c = &g_crestOf[l];
		DWORD h = game && get && l != *(const int *)0x0057c8cc ? get(l, NULL, 0) : 0;
		if (h == c->hash) continue;
		if (h && get(l, c->px, CREST_BYTES) != h) continue;   // (changed in between: the next time)
		c->hash = h;
		changed = TRUE;
		if (h) logf_("coat of arms: lord %d's came from its player", l);
	}
	if (changed) g_layerGen++;   // (the map's shields at its next redraw; other screens as they are drawn)
}
