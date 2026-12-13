/* captain_panel.h - the captain's panel ([Game] Captains): a scroll drawn with the game's own frame, lettering and
 * troop icons, opened from the captain's name on the army scroll, or from his portrait in the army's own window.
 * While it is up the game waits and gets no input; a right-click or Escape closes it. Our own code; included by
 * lords2hd.c after menu_scroll_keep.
 *
 * Portraits and trait pictures: lords2hd\sprites\captains.bin (tools\captain_art.py), in the sprite format of the
 * HD sets: frames 0..7 the backgrounds' portraits (80x102), 8..16 the traits 1..9 (32x32), 17 maimed, 18..25 the
 * portraits again, small (56x72). */

#define CP_W (38 * 16)
#define CP_H (28 * 16)
#define CP_ART_MAIMED 17

static BYTE g_cpSnap[CP_W * CP_H], g_cpUnder[CP_W * CP_H];
static int g_cpX, g_cpY;
static BOOL g_cpDrawn;
static int g_cpSig;
static BYTE *g_cpArt;          // captains.bin as read (NULL: none)
static long g_cpArtBytes;
static BOOL g_cpArtTried;
static BYTE g_cpArtKey;        // stands for the game's buffer the HD set is bound to

static void cp_art_load(void)
{
	char path[MAX_PATH + 40];
	if (!g_cpArtTried) {
		g_cpArtTried = TRUE;
		snprintf(path, sizeof path, "%s\\lords2hd\\sprites\\captains.bin", g_gameDir);
		AFILE *f = afopen(path);
		if (f) {
			g_cpArt = sprite_set_read(f, -1, &g_cpArtBytes);
			afclose(f);
		}
		if (!g_cpArt) logf_("captain panel: no pictures (lords2hd\\sprites\\captains.bin)");
	}
	if (g_cpArt) sprite_set_bind("captains.pl8", -1, &g_cpArtKey);   // (the HD pixels; with HD art off it lets go)
}

// A w x h block of one colour into the game's picture.
static void cp_fill(int x, int y, int w, int h, int colour)
{
	for (int r = 0; r < h; r++) memset(g_back->bits + (y + r) * g_back->pitch + g_back->org + x, colour, w);
}
static void cp_box(int x, int y, int w, int h)   // the thin sunken frame of the game's info scroll
{
	cp_fill(x, y, w, 1, 0x3f);
	cp_fill(x, y, 1, h, 0x3f);
	cp_fill(x, y + h - 1, w, 1, 0x10);
	cp_fill(x + w - 1, y, 1, h, 0x10);
}
// A picture of captains.bin: the game's colours first (colour 0 is see-through), then its HD pixels over them.
static void cp_picture(int frame, int x, int y, int w, int h)
{
	cp_fill(x - 2, y - 2, w + 4, h + 4, 0x10);
	cp_fill(x - 1, y - 1, w + 2, h + 2, 0x3f);
	if (!g_cpArt || g_cpArtBytes < 8 || frame < 0 || frame >= *(const int *)g_cpArt) return;
	long off = ((const int *)g_cpArt)[1 + frame];
	if (off <= 0 || off + 4 > g_cpArtBytes) return;
	const WORD *wh = (const WORD *)(g_cpArt + off);
	if (wh[0] != w || wh[1] != h || off + 4 + (long)w * h * 17 > g_cpArtBytes) return;
	const BYTE *src = g_cpArt + off + 4;
	for (int r = 0; r < h; r++) {
		BYTE *p = g_back->bits + (y + r) * g_back->pitch + g_back->org + x;
		for (int c = 0; c < w; c++) if (src[r * w + c]) p[c] = src[r * w + c];
	}
	if (g_hdTiles) stamp_sprite(&g_cpArtKey, frame, x, y);
}

/* ---- the words ---- */

// Half points as the player reads them: "2" or "2.5".
static const char *cp_points(int xp2, char *out)
{
	wsprintfA(out, xp2 & 1 ? "%d.5" : "%d", xp2 / 2);
	return out;
}

static const char *const kCpTroops[8] = { "Peasants", "Crossbowmen", "Macemen", "Swordsmen", "Pikemen", "Archers",
	"Knights", "Hired men" };

// The background's three lines (r: 3, 5 or 7 percent, by its rank).
static void cp_background_lines(int bg, int r, int level, char line[3][64])
{
	static const char *const text[8][3] = {
		{ "Peasants: deal %d%% more", "Peasants: take %d%% less hand to hand", "Nothing for other troops" },
		{ "Crossbowmen: take %d%% less from arrows", "Crossbowmen: bolts deal %d%% more", "But the army marches 1 move less" },
		{ "Macemen: deal %d%% more to knights and swords", "", "But arrows hurt them %d%% more" },
		{ "Swordsmen: take %d%% less hand to hand", "Swordsmen: deal %d%% more to peasants and bowmen", "But their charge is %d%% weaker" },
		{ "Pikemen: deal %d%% more to knights", "Pikemen: take %d%% less hand to hand", "But arrows hurt them %d%% more" },
		{ "Archers: arrows deal %d%% more", "Archers: shoot one cell further", "But they deal %d%% less hand to hand" },
		{ "Knights: charge is %d%% harder", "Knights: deal %d%% more to bowmen", "But pikemen hurt them %d%% more" },
		{ "Hired men: deal %d%% more", "Hired men: take %d%% less hand to hand", "Nothing for your own men" },
	};
	for (int i = 0; i < 3; i++) {
		const char *t = text[bg & 7][i];
		if (bg == 5 && i == 1 && level < 7) t = "";   // (the range: from level 7)
		if (strstr(t, "%d")) snprintf(line[i], 64, t, r);
		else snprintf(line[i], 64, "%s", t);
	}
}

static const char *const kCpTraitLines[CAP_TRAITS + 1][3] = {
	{ "", "" },
	{ "Storming walls: take 5% less", "" },
	{ "Own castle: take 10% less", "hand to hand, 5% from arrows", "Open field: deal 5% less" },
	{ "Deal 5% more", "But take 5% more" },
	{ "Deal 5% more to knights", "" },
	{ "Take 5% less hand to hand", "" },
	{ "5% less from arrows and bolts", "But their charge is 5% weaker" },
	{ "Attacking: charge 5% harder", "But castle fights: deal 5% less" },
	{ "March 1 move more", "But own castle: take 5% more" },
	{ "Take 5% less hand to hand", "But march 1 move less" },
};

static BOOL cp_has(const captain_t *c, int trait)
{
	for (int i = 0; i < 4; i++) if (c->trait[i] == trait) return TRUE;
	return FALSE;
}
static int cp_cap(int v) { return v > 10 ? 10 : v < -10 ? -10 : v; }

/* "Effects": what the background and the traits that always count add up to. Own: the background's troops; other: the
 * rest; army: charge and moves. A trait that counts only in some battles is on its own line under "Traits". */
typedef struct { int n; char line[6][64]; } cp_lines_t;
static void cp_add(cp_lines_t *l, const char *fmt, ...)
{
	if (l->n >= 6) return;
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(l->line[l->n++], 64, fmt, ap);
	va_end(ap);
}
static const char *cp_full(int v) { return v >= 10 || v <= -10 ? " (cap)" : ""; }
// "Take 5% less hand to hand": v is what is taken, + more, - less (capped)
static void cp_taken(cp_lines_t *l, int v, const char *how)
{
	v = cp_cap(v);
	if (v) cp_add(l, "Take %d%% %s %s%s", abs(v), v < 0 ? "less" : "more", how, cp_full(v));
}
static void cp_effects(const captain_t *c, cp_lines_t *own, cp_lines_t *other, cp_lines_t *army)
{
	int bg = c->bg & 7, r = 1 + 2 * cap_rank(cap_level(c->xp2));
	int bold = cp_has(c, CAP_BOLD) ? 5 : 0, horse = cp_has(c, CAP_HORSE_BREAKER) ? 5 : 0, wary = cp_has(c, CAP_WARY) ? 5 : 0;
	int less = (cp_has(c, CAP_STUBBORN) ? 5 : 0) + (cp_has(c, CAP_OLD_CAMPAIGNER) ? 5 : 0);   // taken hand to hand
	int hth = bold - less, arrows = bold - wary;   // taken: + more, - less
	own->n = other->n = army->n = 0;
	// what the background's troops deal: most backgrounds add to everyone they fight
	int all = bg == 0 || bg == 1 || bg == 5 || bg == 7 ? r : 0;
	int dealt = cp_cap(all + bold), knights = cp_cap(all + (bg == 2 || bg == 4 ? r : 0) + bold + horse);
	if (bg == 1) cp_add(own, "Bolts deal %d%% more%s", dealt, cp_full(dealt));
	else if (bg == 5) cp_add(own, "Arrows deal %d%% more%s", dealt, cp_full(dealt));
	else if (dealt) cp_add(own, "Deal %d%% more%s", dealt, cp_full(dealt));
	if (bg == 2) cp_add(own, "Deal %d%% more to swordsmen", cp_cap(r + bold));
	if (bg == 3) cp_add(own, "Deal %d%% more to peasants and bowmen", cp_cap(r + bold));
	if (bg == 6) cp_add(own, "Deal %d%% more to bowmen", cp_cap(r + bold));
	if (knights != dealt) cp_add(own, "Deal %d%% more to knights%s", knights, cp_full(knights));
	// what they take
	cp_taken(own, hth - (bg == 0 || bg == 3 || bg == 4 || bg == 7 ? r : 0), "hand to hand");
	if (bg == 5 && r - bold) cp_add(own, "Deal %d%% %s hand to hand", abs(r - bold), r > bold ? "less" : "more");
	if (bg == 6) cp_taken(own, r + hth, "from pikemen");
	if (bg == 6) cp_add(own, "Charge %d%% harder", r);
	if (bg == 3) cp_add(own, "Charge %d%% weaker", r);
	if (bg == 5 && cap_level(c->xp2) >= 7) cp_add(own, "Shoot one cell further");
	int shot = cp_cap(arrows + (bg == 2 || bg == 4 ? r : bg == 1 ? -r : 0));
	if (shot) cp_taken(own, shot, "from arrows");
	else if (own->n < 4) cp_add(own, "From arrows: no change");
	// everyone else
	if (bold) cp_add(other, "Deal %d%% more", bold);
	if (horse) cp_add(other, "Deal %d%% more to knights", cp_cap(horse + bold));
	cp_taken(other, hth, "hand to hand");
	cp_taken(other, arrows, "from arrows");
	if (!other->n) cp_add(other, "No change");
	// the army
	if (wary) {
		cp_add(army, "Charge 5%% weaker (maces,");
		cp_add(army, "swords and knights)");
	} else cp_add(army, "Charge: no change");
	int moves = (cp_has(c, CAP_RAIDER) ? 1 : 0) - (bg == 1) - cp_has(c, CAP_OLD_CAMPAIGNER) - c->maimed;
	cp_add(army, "Moves on the map: %s", moves > 0 ? "1 more" : moves < 0 ? "1 fewer" : "no change");
}

// Attack, Defence and March out of 5: 2 each, one more for each thing the background or a trait improves, one less for
// each cost (a suggestion of the plan's, not agreed with the user).
static void cp_ratings(const captain_t *c, int out[3])
{
	static const signed char bg[8][3] = { { 1, 1, 0 }, { 1, 1, -1 }, { 1, -1, 0 }, { 0, 1, 0 }, { 1, 0, 0 },
		{ 0, 0, 0 }, { 2, -1, 0 }, { 1, 1, 0 } };
	static const signed char trait[CAP_TRAITS + 1][3] = { { 0, 0, 0 }, { 0, 1, 0 }, { -1, 1, 0 }, { 1, -1, 0 }, { 1, 0, 0 },
		{ 0, 1, 0 }, { -1, 1, 0 }, { 0, 0, 0 }, { 0, -1, 1 }, { 0, 1, -1 } };
	for (int k = 0; k < 3; k++) {
		int v = 2 + bg[c->bg & 7][k];
		if (k == 0 && (c->bg & 7) == 5 && cap_level(c->xp2) >= 7) v++;
		for (int i = 0; i < 4; i++) if (c->trait[i] <= CAP_TRAITS) v += trait[c->trait[i]][k];
		if (k == 2) v -= c->maimed;
		out[k] = v < 0 ? 0 : v > 5 ? 5 : v;
	}
}

// The army's name as the panel writes it: without the game's quotes and full stop.
static void cp_army_name(int id, char *out, int size)
{
	const BYTE *o = cap_army(id);
	char raw[64];
	lstrcpynA(raw, game_str((signed char)o[0] + 0x5d, o[0x14f]), sizeof raw);
	char *a = raw, *e;
	while (*a && (strchr("\"'.", *a) || (BYTE)*a >= 0x80)) a++;
	e = a + lstrlenA(a);
	while (e > a && (strchr("\"'. ", e[-1]) || (BYTE)e[-1] >= 0x80)) e--;
	*e = 0;
	lstrcpynA(out, a, size);
}

/* ---- the panel ---- */

// s in the small lettering, broken in two at a space where it is wider than maxw. Adds to out[] from n; the new n.
static int cp_wrap(const char *s, int maxw, const char **out, char buf[][64], int n, int most)
{
	int (__cdecl *width)(const char *, void *) = (void *)0x004014f0;
	void *small = (void *)0x005c9a90;
	if (!*s || n >= most) return n;
	lstrcpynA(buf[n], s, 64);
	out[n] = buf[n];
	if (width(buf[n], small) <= maxw || n + 1 >= most) return n + 1;
	for (int i = lstrlenA(buf[n]) - 1; i > 0; i--) {
		if (buf[n][i] != ' ') continue;
		buf[n][i] = 0;
		if (width(buf[n], small) <= maxw) {
			lstrcpynA(buf[n + 1], s + i + 1, 64);
			out[n + 1] = buf[n + 1];
			return n + 2;
		}
		buf[n][i] = ' ';
	}
	return n + 1;
}

static void cp_draw(int id)
{
	typedef void (__cdecl *text_t)(const char *, int, int, void *, int);
	typedef void (__cdecl *ctext_t)(const char *, int, int, int, void *, int);
	typedef void (__cdecl *sprite_t)(int, int, int, int);
	text_t text = (text_t)0x00402637;
	ctext_t ctext = (ctext_t)0x004025d7;
	sprite_t icon = (sprite_t)0x0040a21a;
	int (__cdecl *width)(const char *, void *) = (void *)0x004014f0;
	void *title = (void *)0x005b2fa0, *body = (void *)0x005af8f0, *small = (void *)0x005c9a90;
	const int ink = 0x3f;
	const BYTE *o = cap_army(id);
	captain_t c;
	if (!cap_read(id, &c)) return;
	int x0 = g_cpX, y0 = g_cpY, level = cap_level(c.xp2), rank = cap_rank(level), r = 1 + 2 * rank;
	char s[96], name[40], army[48], a[16], b[16];
	cap_name(c.name, name, sizeof name);
	((void (__cdecl *)(int, int, int, int))0x004093e0)(x0, y0, CP_W / 16, CP_H / 16);
	ctext(name, x0, y0 + 22, CP_W, title, ink);
	// level and the way to the next
	wsprintfA(s, "Level %d", level);
	text(s, x0 + 30, y0 + 46, body, ink);
	cp_box(x0 + 102, y0 + 48, 104, 10);
	int fill = 100;
	if (level < 8) {
		int from = kCapLevels[level - 1], to = kCapLevels[level];
		fill = 100 * (c.xp2 - from) / (to - from);
		snprintf(s, sizeof s, "%s of %s to level %d", cp_points(c.xp2 - from, a), cp_points(to - from, b), level + 1);
	} else snprintf(s, sizeof s, "The highest level");
	if (fill > 0) cp_fill(x0 + 104, y0 + 50, fill > 100 ? 100 : fill, 6, 0xf9);
	text(s, x0 + 214, y0 + 49, small, ink);
	cp_army_name(id, army, sizeof army);
	snprintf(s, sizeof s, "Captain of %s", army);
	text(s, x0 + 578 - width(s, body), y0 + 46, body, ink);
	// who he was
	cp_box(x0 + 24, y0 + 68, 560, 122);
	cp_picture(c.bg, x0 + 34, y0 + 78, 80, 102);
	snprintf(s, sizeof s, "%s.", kCapBackground[c.bg & 7]);
	text(s, x0 + 128, y0 + 74, title, ink);
	wsprintfA(s, "Background rank %d", rank);
	text(s, x0 + 128, y0 + 104, body, ink);
	char line[3][64];
	cp_background_lines(c.bg, r, level, line);
	const char *wrapped[6];
	char wbuf[6][64];
	int nl = 0;
	for (int i = 0; i < 3; i++) nl = cp_wrap(line[i], 304, wrapped, wbuf, nl, 4);   // (the ratings start at 440)
	for (int i = 0; i < nl; i++) text(wrapped[i], x0 + 128, y0 + 124 + i * (nl > 3 ? 13 : 14), small, ink);
	snprintf(s, sizeof s, c.maimed ? "Battles won: %d.  Maimed: 1 move less" : "Battles won: %d", c.wins);
	text(s, x0 + 128, y0 + (nl > 3 ? 177 : 170), small, ink);
	int rating[3];
	cp_ratings(&c, rating);
	static const char *const kRating[3] = { "Attack", "Defence", "March" };
	for (int i = 0; i < 3; i++) {
		int y = y0 + 106 + i * 22;
		text(kRating[i], x0 + 440, y, body, ink);
		for (int p = 0; p < 5; p++) {
			int x = x0 + 510 + p * 12;
			cp_box(x, y + 2, 9, 9);
			if (p < rating[i]) cp_fill(x + 2, y + 4, 5, 5, 0xf9);
		}
	}
	ctext("Not yet in effect", x0 + 440, y0 + 174, 130, small, ink);
	// traits
	cp_box(x0 + 24, y0 + 198, 274, 214);
	ctext("Traits (all men)", x0 + 24, y0 + 204, 274, body, ink);
	int ty = y0 + 224;
	for (int i = 0; i < 4; i++) {
		int y = ty, t = c.trait[i] <= CAP_TRAITS ? c.trait[i] : 0;
		if (t) cp_picture(7 + t, x0 + 36, y, 32, 32);
		else cp_box(x0 + 35, y - 1, 34, 34);
		const char *head = t ? kCapTraitName[t] : "Empty", *first = t ? kCpTraitLines[t][0] : s,
			*second = t ? kCpTraitLines[t][1] : "", *third = t ? kCpTraitLines[t][2] : NULL;
		if (!t && cap_level(c.xp2) >= 2 * (i + 1)) wsprintfA(s, "Earned. Choosing comes later");
		else if (!t) wsprintfA(s, "Offered at level %d", 2 * (i + 1));
		// (the large lettering's W reads as M: "Wary" would be "Mary")
		text(head, x0 + 76, y + (*head == 'W' ? 4 : 0), *head == 'W' ? small : body, ink);
		int three = third && *third;
		text(first, x0 + 76, y + (three ? 15 : 17), small, ink);
		if (*second) text(second, x0 + 76, y + (three ? 28 : 31), small, ink);
		if (three) text(third, x0 + 76, y + 41, small, ink);
		ty += three ? 55 : 44;
	}
	if (ty <= y0 + 400) ctext("Not yet in effect", x0 + 24, y0 + 400, 274, small, ink);
	// effects
	cp_box(x0 + 306, y0 + 198, 278, 214);
	ctext("Effects (not yet in effect)", x0 + 306, y0 + 204, 278, body, ink);
	cp_lines_t own, other, all;
	cp_effects(&c, &own, &other, &all);
	int sheet = *(int *)0x005530c8;
	int ownKind = (c.bg & 7) < 7 ? c.bg & 7 : o[0x195] < 7 ? o[0x195] : 0;
	int otherKind = ownKind == 3 ? 4 : 3, armyKind = ownKind == 2 ? 6 : 2;
	const struct { int kind; const char *head; const cp_lines_t *l; } group[3] = {
		{ ownKind, kCpTroops[c.bg & 7], &own },
		{ otherKind, "All other troops", &other },
		{ armyKind, "The army", &all },
	};
	const char *show[3][8];
	char sbuf[3][8][64];
	int count[3], lines = 0;
	for (int g = 0; g < 3; g++) {
		count[g] = 0;
		for (int i = 0; i < group[g].l->n; i++) count[g] = cp_wrap(group[g].l->line[i], 232, show[g], sbuf[g], count[g], 8);
		lines += count[g];
	}
	// a long list (several traits) takes smaller headings, so that no two lines run into each other
	BOOL tight = lines > 8;
	int head = tight ? 13 : 19, gap = tight ? 3 : 7, step = !tight ? 14 : 145 / lines < 13 ? 145 / lines : 13;
	int gy = y0 + (tight ? 220 : 224);
	for (int g = 0; g < 3; g++) {
		icon(sheet, 0x2f + group[g].kind, x0 + 314, gy);
		text(group[g].head, x0 + 348, gy + (tight ? 0 : 2), tight ? small : body, tight ? 0xf9 : ink);
		for (int i = 0; i < count[g]; i++) text(show[g][i], x0 + 348, gy + head + i * step, small, ink);
		gy += head + count[g] * step + gap;
	}
	ctext("Right-click to close", x0, y0 + 419, CP_W, small, ink);
}

static BOOL cp_region(BYTE *buf, int op)   // 0 compare, 1 save, 2 put back
{
	for (int r = 0; r < CP_H; r++) {
		BYTE *p = g_back->bits + (g_cpY + r) * g_back->pitch + g_back->org + g_cpX;
		if (op == 1) memcpy(buf + r * CP_W, p, CP_W);
		else if (op == 2) memcpy(p, buf + r * CP_W, CP_W);
		else if (memcmp(buf + r * CP_W, p, CP_W)) return FALSE;
	}
	return TRUE;
}

// The place on the army scroll where the captain's name is.
static BOOL cap_row_at(int x, int y)
{
	captain_t c;
	int id = g_capOn ? panel_army() : 0;
	return id && cap_gate() && cap_read(id, &c) && x >= AP_X + 4 && x < AP_X + AP_W - 4 && y >= AP_Y + 31 && y < AP_Y + 58;
}

/* The army's own window (a right click on an army: screen 4, FUN_0041b19d, its top in 16 pixel steps at 0x553d2c):
 * your captain's portrait and name in its empty top right corner. A click there opens the panel, drawn over the whole
 * window; closed, the window is there again. */
#define CW_ART 18
#define CW_W 56
#define CW_H 72
#define CW_X (8 + 0x1c * 16 - CW_W - 28)
#define CW_Y (*(int *)0x00553d2c * 16 + 0x30)

static int cap_window_captain(void)   // the army the window is about, if it is yours and has a captain (0: not)
{
	int id = *(int *)0x0052afbc;
	captain_t c;
	if (id <= 0 || id > CAP_ARMIES || !cap_gate() || !cap_read(id, &c)) return 0;
	const BYTE *o = cap_army(id);
	return o[8] == 1 && (signed char)o[0] == *(int *)0x0057c8cc ? id : 0;
}
static int cap_window_army(void)   // the same while the window is on screen
{
	BOOL up = *(BYTE *)0x004eac50 == 4 && *(int *)0x0052af94 == 3 && *(int *)0x0057c8fc == 0;
	return up ? cap_window_captain() : 0;
}
static BOOL cap_window_at(int x, int y)   // the portrait and the name under it
{
	return cap_window_army() && x >= CW_X - 14 && x < CW_X + CW_W + 14 && y >= CW_Y - 4 && y < CW_Y + CW_H + 32;
}
static void cap_window_draw(void)   // (h_army_info, after the game's own window)
{
	typedef void (__cdecl *text_t)(const char *, int, int, void *, int);
	text_t text = (text_t)0x00402637;
	int (__cdecl *width)(const char *, void *) = (void *)0x004014f0;
	void *body = (void *)0x005af8f0, *small = (void *)0x005c9a90;
	captain_t c;
	int id = cap_window_captain();
	if (!id || !g_back || !cap_read(id, &c)) return;
	cp_art_load();
	BOOL own = g_ownScroll;
	g_ownScroll = TRUE;
	cp_picture(CW_ART + (c.bg & 7), CW_X, CW_Y, CW_W, CW_H);
	g_ownScroll = own;
	char who[40], *of;
	cap_name(c.name, who, sizeof who);
	const char *line[2] = { who, "" };
	if ((of = strstr(who, " of ")) != NULL) { *of = 0; line[1] = of + 1; }
	for (int i = 0; i < 2; i++) {   // centred under the portrait, kept inside the window's edge
		if (!*line[i]) continue;
		int w = width(line[i], small), x = min(CW_X + CW_W / 2 - w / 2, 8 + 0x1c * 16 - 10 - w);
		// With Army Foraging the window has a third line from x 104 on the second name line's height: a long one (a
		// diseased army's) would run into it, and then only the first name is written.
		if (i && *(int *)0x0053f260 == 1 && x < 104 + width(game_str(0x1f, 0x1b + cap_army(id)[0x155]), body) + 6) continue;
		text(line[i], x, CW_Y + CW_H + 5 + i * 13, small, 0xf9);
	}
}

static void cap_ui_cursor(void)   // the cursor is changed at once, not at the next move
{
	HCURSOR c = *(HCURSOR *)0x004ea514;   // the game's current one (FUN_004b1cf3)
	if (c) h_SetCursor(c);
}

static BOOL cap_ui_click(int x, int y)   // a left click: on the captain's name or portrait, the panel opens
{
	captain_t c;
	int id = g_capUi ? 0 : cap_row_at(x, y) ? panel_army() : cap_window_at(x, y) ? cap_window_army() : 0;
	if (!id) return FALSE;
	cp_art_load();
	g_capUi = id;
	g_cpSig = 0;
	InterlockedExchange(&g_ovl[0].on, 0);   // (the army scroll goes under it)
	cap_read(g_capUi, &c);
	char name[40];
	cap_name(c.name, name, sizeof name);
	logf_("captain panel: %s (army %d)", name, (int)g_capUi);
	cap_ui_cursor();
	InterlockedExchange(&g_forcePresent, 1); mark_dirty();
	return TRUE;
}

static void cap_ui_close(void)
{
	if (!g_capUi) return;
	g_capUi = 0;
	cap_ui_cursor();
	InterlockedExchange(&g_forcePresent, 1); mark_dirty();
}

// A key while the panel is up: the panel's, never the game's. TRUE: eaten.
static BOOL cap_ui_key(UINT msg, WPARAM wp)
{
	if (!g_capUi) return FALSE;
	if ((msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) && (wp == VK_ESCAPE || wp == VK_F9 || wp == VK_F10 || wp == VK_F11)) cap_ui_close();
	return msg != WM_SYSKEYDOWN || wp == VK_F10;   // (Alt+F4 and the like still work)
}

// before each flush (h_show_frame)
static void captain_panel_keep(void)
{
	if (!g_back) return;
	void (__cdecl *dirty)(int, int, int, int) = (void *)0x00452306;
	if (g_capUi && ((panel_army() != g_capUi && cap_window_army() != g_capUi) || g_menuOpen || !county_map_on()))
		g_capUi = 0;   // gone, or the screen changed
	if (!g_capUi) {
		if (g_cpDrawn) {   // closed: what it covered back
			g_cpDrawn = 0;
			InterlockedExchange(&g_ovl[2].on, 0);
			cp_region(g_cpUnder, 2);
			// The army's window the game draws once and leaves: the bytes back are not its HD art and words, so it draws
			// it again (FUN_0041b19d, hooked: the captain with it).
			if (cap_window_army()) ((void (__cdecl *)(void))0x0041b19d)();
			dirty(g_cpX, g_cpY, g_cpX + CP_W - 1, g_cpY + CP_H - 1);
			if (g_cpX + CP_W > PANEL_X) *(int *)0x0057d340 = 2;   // (it covered the side panel: drawn again)
			g_apSig = 2;   // the army scroll again
		}
		return;
	}
	captain_t c;
	if (!cap_read(g_capUi, &c)) { cap_ui_close(); return; }
	if (!g_cpDrawn) {   // over the map left of the side panel; on a 4:3 picture, centred
		int map = PANEL_X + g_extra;   // (what shows left of the side panel; g_off has hidden columns too)
		g_cpX = map >= CP_W ? -g_extra + (map - CP_W) / 2 : (GAME_W - CP_W) / 2;
		g_cpY = GAME_H - CP_H - 6;
		if (*(BYTE *)0x004eac50 == 4) g_cpX = max(8 + 0x1c * 16 - CP_W, min(g_cpX, 8));   // over the army's window: all of it
	}
	int sig = (int)cap_word(cap_army(g_capUi) + CAP_AT) * 31 + (int)(cap_word(cap_army(g_capUi) + CAP_AT) >> 29) + g_capUi | 1;
	if (g_cpDrawn && sig == g_cpSig && cp_region(g_cpSnap, 0)) return;
	if (!g_cpDrawn) cp_region(g_cpUnder, 1);
	g_cpSig = sig;
	BOOL own = g_ownScroll;
	g_ownScroll = TRUE;   // its HD art whatever the screen's palette (stamp_sprite)
	g_drawingLeft = g_cpX < 0;
	cp_draw(g_capUi);
	g_drawingLeft = FALSE;
	g_ownScroll = own;
	cp_region(g_cpSnap, 1);
	g_cpDrawn = 1;
	g_ovl[2].x = g_cpX; g_ovl[2].y = g_cpY; g_ovl[2].w = CP_W; g_ovl[2].h = CP_H; g_ovl[2].snap = g_cpSnap; g_ovl[2].under = g_cpUnder;
	g_ovl[2].mapPal = 0;
	InterlockedExchange(&g_ovl[2].gen, sig);
	InterlockedExchange(&g_ovl[2].on, 1);
	dirty(g_cpX, g_cpY, g_cpX + CP_W - 1, g_cpY + CP_H - 1);
}
