/* troop_cards.h - the battle's troop cards ([Display] ArmyBar=2): your groups at the foot of the battle as soldiers
 * and siege engines cut out on the battlefield, each over a strip with its number of men and their health, and above
 * them four orders for the selected groups: Hold, Mop up, Formation and Split. Our own code; included by lords2hd.c after
 * the army bar (ab_*), whose reading of the figures, cards and selecting it uses.
 *
 * They are drawn as a layer of their own, last, over the finished picture (after the scaling, the wheel zoom and the
 * tilt): see-through edges stay right in every view and the pictures are as sharp as the screen. tc_gpu on the card,
 * tc_cpu without one. The pictures: lords2hd\sprites\troopcards.bin (tools\troop_cards_art.py). Without that file
 * the text bar is shown.
 *
 * Units: the battle picture's (2 * GAME_H = 960 high, the field fw wide), as the army bar's. */

enum { TCF_STRIP = 11, TCF_HOLD, TCF_MOP, TCF_LINE, TCF_COLUMN, TCF_SPLIT, TCF_N };   // (before them 0-6 the troop types, 7-10 the engines)
#define TC_W 88            // a card's width (about 100 pixels on a 1920x1080 screen), and the least it shrinks to
#define TC_WMIN 48
#define TC_GAP 5
#define TC_STRIP 25        // the strip's height
#define TC_PIC 134         // the tallest picture at the full width (the packer's TALLEST / 3)
#define TC_ICON 44         // an order icon's width
#define TC_ICONGAP 26
#define TC_LABEL 18
enum { TC_HOLD, TC_MOP, TC_FORM, TC_SPLIT, TC_ICONS };
#define TC_ON_HOLD 1       // ab_view.ord: 0 no icons, else TC_SHOWN and what the selected groups are doing
#define TC_ON_MOP 2
#define TC_IS_LINE 4       // they stand in a line: the button makes a column
#define TC_SHOWN 8
#define TC_MEN 16          // soldiers among them: the first three orders can be given
#define TC_CAN_SPLIT 32

typedef struct { int w, h; const DWORD *px; } tc_pic;
static tc_pic g_tcPic[TCF_N];
static volatile LONG g_tcReady;     // 1 the pictures are in g_tcPic, -1 there are none

// The file as read (kept): TRUE when every frame lies inside it.
static BOOL tc_parse(const BYTE *d, long n, tc_pic out[TCF_N])
{
	if (!d || n < 8 + 8 * TCF_N || memcmp(d, "L2TC", 4) || *(const int *)(d + 4) != TCF_N) return FALSE;
	for (int i = 0; i < TCF_N; i++) {
		const BYTE *e = d + 8 + 8 * i;
		int w = *(const WORD *)e, h = *(const WORD *)(e + 2), at = *(const int *)(e + 4);
		if (w < 1 || h < 1 || w > 2048 || h > 2048 || at < 8 + 8 * TCF_N || at > n || (long long)w * h * 4 > n - at) return FALSE;
		out[i].w = w; out[i].h = h; out[i].px = (const DWORD *)(d + at);
	}
	return TRUE;
}
static void tc_load(void)   // (the game's thread, once, when first wanted)
{
	if (g_tcReady) return;
	char path[MAX_PATH + 40];
	snprintf(path, sizeof path, "%s\\lords2hd\\sprites\\troopcards.bin", g_gameDir);
	long n = 0;
	BYTE *d = NULL;
	AFILE *f = afopen(path);
	if (f) { d = sprite_set_read(f, -1, &n); afclose(f); }
	BOOL ok = tc_parse(d, n, g_tcPic);
	if (!ok) free(d);
	logf_("troop cards: %s", ok ? "ready" : "no pictures (lords2hd\\sprites\\troopcards.bin): the text bar instead");
	InterlockedExchange(&g_tcReady, ok ? 1 : -1);
}
static BOOL tc_on(void) { return g_abBar == 2 && g_tcReady == 1; }

// ---- where they are, in units ----
static int tc_layout(int fw, int n, int k, RECT *r)   // card k's strip; returns how many cards fit
{
	if (n <= 0 || fw < 100) return 0;
	int room = fw - 12 - (battle_zoom_on() ? 210 : 0);   // (zoomed out: clear of "Battle Paused" and its arrow at the right; its lettering is too wide for that close up)
	int cw = (room - (n - 1) * TC_GAP) / n;
	cw = max(TC_WMIN, min(TC_W, cw));
	int shown = min(n, (room + TC_GAP) / (cw + TC_GAP)), w = shown * cw + (shown - 1) * TC_GAP, x0 = min((fw - w) / 2, 6 + room - w);
	if (r) { r->left = x0 + k * (cw + TC_GAP); r->right = r->left + cw; r->bottom = 2 * GAME_H - 6; r->top = r->bottom - TC_STRIP; }
	return shown;
}
static int tc_frame(const ab_card *c) { return c->kind < 7 ? c->kind : ab_engine_known(c->engine) ? c->engine : 7; }
static void tc_pic_rect(const RECT *strip, int frame, RECT *r)   // the picture standing on its strip
{
	int cw = strip->right - strip->left;
	*r = *strip;
	r->bottom = strip->top + 1;
	r->top = r->bottom - MulDiv(cw, g_tcPic[frame].h, max(1, g_tcPic[TCF_STRIP].w));
	int w = MulDiv(cw, g_tcPic[frame].w, max(1, g_tcPic[TCF_STRIP].w));   // (an engine's may be narrower)
	r->left += (cw - w) / 2; r->right = r->left + w;
}
static void tc_icon_rect(int fw, int n, int i, RECT *r)
{
	RECT s;
	tc_layout(fw, n, 0, &s);
	int w = TC_ICONS * TC_ICON + (TC_ICONS - 1) * TC_ICONGAP;
	r->left = (fw - w) / 2 + i * (TC_ICON + TC_ICONGAP); r->right = r->left + TC_ICON;
	r->bottom = s.top - (s.right - s.left) * TC_PIC / TC_W - 6; r->top = r->bottom - TC_ICON;
}

// What is at a point: a card (0 up), an icon (100 + TC_*), TC_BETWEEN, -1 nothing. Of a picture only the soldier himself counts:
// a click beside his head is the battlefield's.
static int tc_hit(const ab_view *v, int fw, int px, int py)
{
	int shown = tc_layout(fw, v->n, 0, NULL);
	if (v->ord && shown) for (int i = 0; i < TC_ICONS; i++) {
		RECT r; tc_icon_rect(fw, v->n, i, &r);
		int dx = 2 * px + 1 - r.left - r.right, dy = 2 * py + 1 - r.top - r.bottom;
		if (dx * dx + dy * dy <= TC_ICON * TC_ICON) return 100 + i;
	}
	for (int k = 0; k < shown; k++) {
		RECT r, p; tc_layout(fw, v->n, k, &r);
		if (px < r.left || px >= r.right) continue;
		if (py >= r.top && py < r.bottom) return k;
		int f = tc_frame(&v->c[k]);
		tc_pic_rect(&r, f, &p);
		if (px < p.left || px >= p.right || py < p.top || py >= p.bottom) continue;
		const tc_pic *q = &g_tcPic[f];
		int x = (px - p.left) * q->w / (p.right - p.left), y = (py - p.top) * q->h / (p.bottom - p.top);
		if (q->px[(size_t)y * q->w + x] >> 24 >= 128) return k;
	}
	if (shown) {
		RECT a, b;
		tc_layout(fw, v->n, 0, &a); tc_layout(fw, v->n, shown - 1, &b);
		if (px >= a.left && px < b.right && py >= a.top) return TC_BETWEEN;
		tc_icon_rect(fw, v->n, 0, &a); tc_icon_rect(fw, v->n, TC_ICONS - 1, &b);
		if (v->ord && px >= a.left && px < b.right && py >= a.top - 4 && py < a.bottom + 4) return TC_BETWEEN;
	}
	return -1;
}

// ---- the orders (the game's thread) ----
static BYTE g_tcForm[0x51];   // the formation last given to a group here (1 line, 2 column), 0 none
static BYTE g_tcHome[0x51];   // the group each unit was in when the battle began: what Split goes back to
static BYTE g_tcKey[9][11];   // the stored selections (keys 1-9) as tc_numbers left them
static void tc_new_battle(void) { memset(g_tcKey, 0, sizeof g_tcKey); memset(g_tcForm, 0, sizeof g_tcForm); memset(g_tcHome, 0, sizeof g_tcHome); }
static void tc_homes(void) { for (int i = 1; i < 0x51; i++) if (!g_tcHome[i] && FIG(i)[0x2c]) g_tcHome[i] = (BYTE)bc_group_of(i); }
// Every unit has one number, and its key selects that unit and no other (the stored selections, this PC's own, in
// multiplayer too). Units made one take the lowest of their numbers, the others are free again; a unit parted keeps its
// number for the first part, and a unit without one gets the lowest free. A number the player stores (Ctrl + 1-9) wins.
static void tc_numbers(void)
{
	int size[0x51] = { 0 }, first[0x51] = { 0 }, in[9][0x51], n[9] = { 0 }, own[0x51];
	memset(in, 0, sizeof in); memset(own, 0xff, sizeof own);
	for (int i = 1; i < 0x51; i++) {
		int g = bc_group_of(i);
		if (!bc_own(i) || FIG(i)[0x31] == 2 || g < 1 || g > 0x50) continue;
		size[g]++;
		if (!first[g]) first[g] = i;
		for (int k = 0; k < 9; k++) {
			const BYTE *s = BC_STORED(k);
			if (s[0x0a] && (s[(i - 1) >> 3] >> ((i - 1) & 7) & 1)) { in[k][g]++; n[k]++; }
		}
	}
	int to[9] = { 0 };   // the unit key k is to select
	BOOL keep[9] = { 0 };
	#define TC_ALL(k, g) (size[g] && in[k][g] == size[g])
	for (int pass = 0; pass < 2; pass++) for (int k = 0; k < 9; k++)   // keys that select one whole unit: a newly stored one first
		for (int g = 1; g < 0x51; g++) if (TC_ALL(k, g) && n[k] == size[g] && own[g] < 0 && (pass || memcmp(g_tcKey[k], BC_STORED(k), 11))) { own[g] = k; to[k] = g; }
	for (int k = 0; k < 9; k++) if (!to[k]) for (int g = 1; g < 0x51; g++)   // units made one: the lowest key of a part
		if (in[k][g] && in[k][g] == n[k] && own[g] < 0) { own[g] = k; to[k] = g; break; }
	for (int k = 0; k < 9; k++) if (!to[k] && n[k]) {   // a key over more units: theirs who has none, the first of them
		int f = 0, held = 0;
		for (int g = 1; g < 0x51; g++) if (in[k][g]) { if (own[g] >= 0) held++; else if (!f || first[g] < first[f]) f = g; }
		if (f) { own[f] = k; to[k] = f; }
		else keep[k] = held > 1;   // (each has its own: the player stored them together, before an order makes them one)
	}
	for (;;) {   // and the rest
		int f = 0, k = 0;
		for (int g = 1; g < 0x51; g++) if (size[g] && own[g] < 0 && (!f || first[g] < first[f])) f = g;
		while (k < 9 && (to[k] || keep[k])) k++;
		if (!f || k > 8) break;
		own[f] = k; to[k] = f;
	}
	#undef TC_ALL
	for (int k = 0; k < 9; k++) {
		BYTE *s = BC_STORED(k), want[11] = { 0 };
		if (!keep[k]) {
			for (int i = 1; to[k] && i < 0x51; i++) if (bc_own(i) && FIG(i)[0x31] != 2 && bc_group_of(i) == to[k]) want[(i - 1) >> 3] |= (BYTE)(1 << ((i - 1) & 7));
			want[10] = to[k] != 0;
			if (memcmp(s, want, 11)) memcpy(s, want, 11);
		}
		memcpy(g_tcKey[k], s, 11);
	}
}
static int tc_groups(BYTE sel[0x51])   // the selected groups with soldiers in them (engines take none of these orders)
{
	BYTE men[0x51] = { 0 };
	int n = 0;
	bc_groups(sel);
	for (int i = 1; i < 0x51; i++) if (bc_own(i) && FIG(i)[0x12] < 7 && FIG(i)[0x31] != 2) men[bc_group_of(i)] = 1;
	for (int g = 0; g < 0x51; g++) if (sel[g] && !(g && men[g])) sel[g] = 0;
	for (int g = 1; g < 0x51; g++) n += sel[g];
	return n;
}
static BOOL tc_holding(int g) { return fix_on(g_holdOn) ? hold_on(g) : order_holding(g); }
static BOOL tc_in_line(int g)   // as it was last told; else as its men stand: wider than deep
{
	if (g_tcForm[g]) return g_tcForm[g] == 1;
	int x0 = 99, x1 = -1, y0 = 99, y1 = -1;
	for (int i = 1; i < 0x51; i++) if (ord_member(i, g)) {
		int x = FIG_S(i, 0x20), y = FIG_S(i, 0x22);
		x0 = min(x0, x); x1 = max(x1, x); y0 = min(y0, y); y1 = max(y1, y);
	}
	return x1 - x0 >= y1 - y0;
}
// Selecting groups together makes them one (the game's FUN_00478987). Split takes them apart: part[i] is 0 for a unit
// that stays in its group, else the new group it goes to (1 up). Units that began the battle in different groups, or of
// different kinds, part along that; a selection that is all one unit parts in two halves, across its longer side.
// Returns how many new groups (0: nothing to split).
static int tc_split_plan(BYTE part[0x51])
{
	BYTE sel[0x51];
	int key[0x51], first = -1, n = 0;
	BOOL kinds = FALSE;
	bc_groups(sel);
	memset(part, 0, 0x51);
	for (int i = 1; i < 0x51; i++) {
		key[i] = bc_own(i) && sel[bc_group_of(i)] && FIG(i)[0x31] != 2 ? g_tcHome[i] << 4 | (FIG(i)[0x12] & 15) : -1;
		if (key[i] < 0) continue;
		if (first < 0) first = key[i];
		else if (key[i] != first) kinds = TRUE;
	}
	for (int g = 1; g < 0x51; g++) {
		if (!sel[g]) continue;
		int m[0x51], c = 0;
		for (int i = 1; i < 0x51; i++) if (key[i] >= 0 && bc_group_of(i) == g) m[c++] = i;
		if (kinds) for (int a = 1; a < c; a++) {
			int b = 0;
			while (key[m[b]] != key[m[a]]) b++;
			part[m[a]] = b < a ? part[m[b]] : (BYTE)++n;
		}
		else if (c > 1) {
			int x0 = 99, x1 = -1, y0 = 99, y1 = -1;
			for (int a = 0; a < c; a++) {
				int x = FIG_S(m[a], 0x20), y = FIG_S(m[a], 0x22);
				x0 = min(x0, x); x1 = max(x1, x); y0 = min(y0, y); y1 = max(y1, y);
			}
			int along = x1 - x0 >= y1 - y0 ? 0x20 : 0x22, across = 0x42 - along;
			for (int a = 1; a < c; a++) for (int b = a; b > 0; b--) {
				int p = m[b - 1], q = m[b];
				if (FIG_S(p, along) * 100 + FIG_S(p, across) <= FIG_S(q, along) * 100 + FIG_S(q, across)) break;
				m[b - 1] = q; m[b] = p;
			}
			n++;
			for (int a = (c + 1) / 2; a < c; a++) part[m[a]] = (BYTE)n;
		}
	}
	return n;
}
static int tc_split(void)   // returns how many new groups it made (multiplayer: asked for)
{
	BYTE part[0x51], sel[0x51], one[0x51] = { 0 }, me = (BYTE)BC_PLAYER;
	int n = tc_split_plan(part), made = 0;
	if (!n) return 0;
	bc_groups(sel);
	for (int g = 1; g < 0x51; g++) if (sel[g]) { one[g] = 1; break; }   // the first group's own part stays selected
	for (int k = 1; k <= n; k++) {
		int g = 0;
		for (int i = 1; i < 0x51 && !g; i++) if (part[i] == k) g = bc_group_of(i);
		BOOL hold = tc_holding(g), mop = GRP_B(g, 0x2a) != 0;
		if (BC_MP) {   // an order for those units only: every PC makes them a group of their own as it takes it
			mp_order o = { 0 };
			o.group = g; o.x = GRP_S(g, 0x1e); o.y = GRP_S(g, 0x20); o.keep = o.some = TRUE;
			o.facing = ORD_SPLIT | (hold ? 1 : 0) | (mop ? 2 : 0);
			for (int i = 1; i < 0x51; i++) if (part[i] == k) o.mask[(i - 1) >> 3] |= (BYTE)(1 << ((i - 1) & 7));
			made += mp_order_enqueue(&o);
			continue;
		}
		for (int i = 1; i < 0x51; i++) {
			BYTE *f = FIG(i);
			if (part[i] == k) { f[0x09] = me; f[0x0a] |= BC_MASK; }
			else if (f[0x09] == me) { f[0x09] = 0; f[0x0a] &= (BYTE)~BC_MASK; }
		}
		gp_select(me);   // (part of a group selected: the game makes it a group)
		int to = 0;
		for (int i = 1; i < 0x51 && !to; i++) if (part[i] == k) to = bc_group_of(i);
		if (!to || to == g) continue;   // (no group free)
		made++;
		g_tcForm[to] = g_tcForm[g];
		g_ord[to].hold = g_ord[g].hold; g_ord[to].mop = g_ord[g].mop;
		if (mop) GRP_B(to, 0x2a) = 1;
		g_hold[to] = (BYTE)(hold && fix_on(g_holdOn));
		hold_dest(to, &g_holdX[to], &g_holdY[to]);
	}
	ord_recount();
	bc_apply(one, FALSE);
	bc_select_done(me);
	return made;
}
static int tc_state(void)   // ab_view.ord
{
	BYTE sel[0x51], part[0x51];
	int split = tc_split_plan(part) ? TC_SHOWN | TC_CAN_SPLIT : 0;
	if (!tc_groups(sel)) return split;
	int s = split | TC_SHOWN | TC_MEN | TC_ON_HOLD | TC_ON_MOP | TC_IS_LINE;
	for (int g = 1; g < 0x51; g++) if (sel[g]) {
		if (!tc_holding(g)) s &= ~TC_ON_HOLD;
		if (!GRP_B(g, 0x2a)) s &= ~TC_ON_MOP;
		if (!tc_in_line(g)) s &= ~TC_IS_LINE;
	}
	return s;
}
static void tc_order(int icon)
{
	BYTE sel[0x51], after[0x51] = { 0 };
	int n = tc_groups(sel), s = tc_state();
	if (*(int *)0x00553c6c) return;   // (0x00553c6c: the game takes no orders)
	if (icon == TC_SPLIT) {
		if (BC_MP && !rule_on(RU_ORDERS, FALSE)) { battle_note("Not possible: every player needs this same version"); return; }
		int made = tc_split();
		if (!made) { battle_note("This unit can't be split"); return; }
		gp_sound(1);
		battle_note("Unit split");
		logf_("troop cards: split, %d new group%s", made, made == 1 ? "" : "s");
		if (g_blog && g_battleLog >= 1) blog("troop cards: split, %d new groups", made);
		return;
	}
	if (!n) return;
	const char *what = "";
	if (icon == TC_FORM) {
		int form = s & TC_IS_LINE ? 2 : 1;
		BOOL first = TRUE;
		*(int *)0x0059154c = form;
		for (int g = 1; g < 0x51; g++) if (sel[g]) {   // as the game's H and V keys (FUN_0043c77a), each group where it stands
			int x = GRP_S(g, 0x1e), y = GRP_S(g, 0x20);
			if (first) { *(int *)0x00553f14 = x; *(int *)0x00553f18 = y; first = FALSE; }
			bc_send(g, x, y, 0, 0, form, after);
			g_tcForm[g] = (BYTE)form;
		}
		bc_apply(after, FALSE);
		bc_select_done((unsigned)BC_PLAYER);
		what = form == 1 ? "Form a line" : "Form a column";
	}
	else {
		if (BC_MP && !rule_on(RU_ORDERS, FALSE)) { battle_note("Not possible: every player needs this same version"); return; }
		BOOL on = icon == TC_HOLD ? !(s & TC_ON_HOLD) : !(s & TC_ON_MOP);
		if (icon == TC_HOLD && fix_on(g_holdOn)) hold_toggle();   // (as the H key)
		else for (int g = 1; g < 0x51; g++) if (sel[g]) {
			if (!on) order_stop(g);
			else if (icon == TC_HOLD) order_hold(g);
			else order_mop_up(g);
		}
		what = icon == TC_HOLD ? on ? "Hold position" : "Hold released" : on ? "Mop up: they hunt down the enemy" : "Mop up ended";
	}
	gp_sound(1);
	battle_note(what);
	logf_("troop cards: %s (%d group%s)", what, n, n == 1 ? "" : "s");
	if (g_blog && g_battleLog >= 1) blog("troop cards: %s (%d groups)", what, n);
}

// ---- drawing (the presenter's thread): premultiplied BGRA ----
typedef struct { DWORD *px; int w, h, x0, y0; float s; } tc_cv;   // a part of the screen's picture from pixel x0, y0; s pixels a unit
static int tc_px(const tc_cv *c, float u) { return (int)floorf(u * c->s + 0.5f); }
static inline DWORD tc_over(DWORD d, DWORD s)
{
	DWORD a = 255 - (s >> 24);
	if (a == 255) return d;
	if (!a) return s;
	DWORD rb = (d & 0xff00ff) * a + 0x800080, ag = (d >> 8 & 0xff00ff) * a + 0x800080;
	rb = (rb + (rb >> 8 & 0xff00ff)) >> 8 & 0xff00ff; ag = (ag + (ag >> 8 & 0xff00ff)) & 0xff00ff00;
	return s + (rb | ag);
}
static DWORD tc_pre(DWORD rgb, int a)   // a colour at alpha a of 255, premultiplied
{
	return (DWORD)a << 24 | (rgb >> 16 & 255) * a / 255 << 16 | (rgb >> 8 & 255) * a / 255 << 8 | (rgb & 255) * a / 255;
}
static void tc_fill(const tc_cv *c, int x0, int y0, int x1, int y1, DWORD col)   // screen pixels
{
	x0 = max(0, x0 - c->x0); x1 = min(c->w, x1 - c->x0); y0 = max(0, y0 - c->y0); y1 = min(c->h, y1 - c->y0);
	for (int y = y0; y < y1; y++) for (int x = x0; x < x1; x++) { DWORD *p = c->px + (size_t)y * c->w + x; *p = tc_over(*p, col); }
}
static void tc_box(const tc_cv *c, int x0, int y0, int x1, int y1, int t, DWORD col)
{
	tc_fill(c, x0, y0, x1, y0 + t, col); tc_fill(c, x0, y1 - t, x1, y1, col);
	tc_fill(c, x0, y0 + t, x0 + t, y1 - t, col); tc_fill(c, x1 - t, y0 + t, x1, y1 - t, col);
}
// A picture at the size shown: each pixel the mean of those it covers (larger than drawn: between its neighbours).
static void tc_scale(const DWORD *s, int sw, int sh, DWORD *d, int dw, int dh)
{
	float *row = malloc((size_t)dw * sh * 4 * sizeof *row);
	if (!row) { memset(d, 0, (size_t)dw * dh * 4); return; }
	for (int pass = 0; pass < 2; pass++) {
		int n = pass ? dh : dw, from = pass ? sh : sw, lines = pass ? dw : sh;
		float k = (float)from / n, half = max(k, 1.0f) / 2;
		for (int i = 0; i < n; i++) {
			float mid = (i + 0.5f) * k, a = mid - half, b = mid + half;
			int j0 = (int)floorf(a), j1 = (int)ceilf(b);
			for (int l = 0; l < lines; l++) {
				float t[4] = { 0, 0, 0, 0 }, sum = 0;
				for (int j = j0; j < j1; j++) {
					float w = min(b, j + 1.0f) - max(a, (float)j);
					if (w <= 0) continue;
					int q = max(0, min(from - 1, j));
					sum += w;
					if (pass) { const float *p = row + ((size_t)q * dw + l) * 4; for (int c = 0; c < 4; c++) t[c] += p[c] * w; }
					else { DWORD p = s[(size_t)l * sw + q]; for (int c = 0; c < 4; c++) t[c] += (p >> 8 * c & 255) * w; }
				}
				if (!pass) { float *o = row + ((size_t)l * dw + i) * 4; for (int c = 0; c < 4; c++) o[c] = t[c] / sum; continue; }
				DWORD o = 0;
				for (int c = 0; c < 4; c++) o |= (DWORD)min(255, (int)(t[c] / sum + 0.5f)) << 8 * c;
				d[(size_t)i * dw + l] = o;
			}
		}
	}
	free(row);
}
static DWORD tc_dim(DWORD p, int of)   // of 256
{
	return of >= 256 ? p : ((p & 0xff00ff) * of >> 8 & 0xff00ff) | ((p >> 8 & 0xff00ff) * of & 0xff00ff00);
}
static void tc_put(const tc_cv *c, int frame, int x0, int y0, int w, int h, int of)   // screen pixels; of 256: how solid
{
	static struct { int w, h; DWORD *px; } got[TCF_N];   // each at the size last shown
	if (w < 1 || h < 1 || w > 4096 || h > 4096) return;
	if (!got[frame].px || got[frame].w != w || got[frame].h != h) {
		free(got[frame].px);
		got[frame].px = malloc((size_t)w * h * 4); got[frame].w = w; got[frame].h = h;
		if (!got[frame].px) return;
		tc_scale(g_tcPic[frame].px, g_tcPic[frame].w, g_tcPic[frame].h, got[frame].px, w, h);
	}
	for (int y = 0; y < h; y++) {
		int cy = y0 + y - c->y0;
		if (cy < 0 || cy >= c->h) continue;
		for (int x = 0; x < w; x++) {
			int cx = x0 + x - c->x0;
			if (cx < 0 || cx >= c->w) continue;
			DWORD *p = c->px + (size_t)cy * c->w + cx;
			*p = tc_over(*p, tc_dim(got[frame].px[(size_t)y * w + x], of));
		}
	}
}
// Words centred on cx, cy (units), edge: a dark outline. GDI writes no alpha: white on black into a small bitmap, whose
// brightness is how much of the ink each pixel takes.
static void tc_text(const tc_cv *c, float cx, float cy, const char *t, float size, DWORD ink, BOOL edge)
{
	static HDC dc; static HBITMAP bmp; static DWORD *bits; static int bw, bh;
	static HFONT font[2]; static int fontPx[2];
	int px = max(8, tc_px(c, size)), o = edge ? max(1, tc_px(c, 1.7f)) : 0, w = tc_px(c, 120), h = px * 2 + 2 * o, k = edge;
	if (!dc || w > bw || h > bh) {
		if (dc) { DeleteDC(dc); DeleteObject(bmp); dc = NULL; }
		bw = max(w, bw); bh = max(h, bh);
		BITMAPINFOHEADER bi = { sizeof bi, bw, -bh, 1, 32, BI_RGB };
		bmp = CreateDIBSection(NULL, (BITMAPINFO *)&bi, DIB_RGB_COLORS, (void **)&bits, NULL, 0);
		if (!bmp) { bw = bh = 0; return; }
		dc = CreateCompatibleDC(NULL);
		SelectObject(dc, bmp); SetBkMode(dc, TRANSPARENT); SetTextColor(dc, RGB(255, 255, 255));
	}
	if (fontPx[k] != px) {
		SelectObject(dc, GetStockObject(SYSTEM_FONT));
		if (font[k]) DeleteObject(font[k]);
		font[k] = CreateFontA(-px, 0, 0, 0, FW_BOLD, 0, 0, 0, ANSI_CHARSET, 0, 0, ANTIALIASED_QUALITY, 0, "Georgia");
		fontPx[k] = px;
	}
	SelectObject(dc, font[k]);
	for (int pass = edge ? 0 : 1; pass < 2; pass++) {
		GdiFlush();
		for (int y = 0; y < h; y++) memset(bits + (size_t)y * bw, 0, (size_t)w * 4);
		for (int d = pass ? 8 : 0; d < 9; d++) {
			static const float ring[9][2] = { { 1, 0 }, { .7f, .7f }, { 0, 1 }, { -.7f, .7f }, { -1, 0 }, { -.7f, -.7f }, { 0, -1 }, { .7f, -.7f }, { 0, 0 } };
			int ox = (int)lroundf(ring[d][0] * o), oy = (int)lroundf(ring[d][1] * o);
			RECT r = { ox, oy, w + ox, h + oy };
			DrawTextA(dc, t, -1, &r, DT_CENTER | DT_SINGLELINE | DT_VCENTER | DT_NOPREFIX | DT_NOCLIP);
		}
		GdiFlush();
		int x0 = tc_px(c, cx) - w / 2 - c->x0, y0 = tc_px(c, cy) - h / 2 - c->y0;
		for (int y = max(0, -y0); y < h && y0 + y < c->h; y++) for (int x = max(0, -x0); x < w && x0 + x < c->w; x++) {
			int a = bits[(size_t)y * bw + x] >> 8 & 255;
			if (a) { DWORD *p = c->px + (size_t)(y0 + y) * c->w + x0 + x; *p = tc_over(*p, tc_pre(pass ? ink : 0x1c1208, a)); }
		}
	}
}
static const char *tc_roman(int key)   // its number: the key 1-9 that selects it; "" none
{
	static const char *const r[10] = { "", "I", "II", "III", "IV", "V", "VI", "VII", "VIII", "IX" };
	return key >= 1 && key <= 9 ? r[key] : "";
}
static void tc_draw_card(const tc_cv *c, const ab_card *d, const RECT *r, int flash)
{
	int x0 = tc_px(c, r->left), y0 = tc_px(c, r->top), x1 = tc_px(c, r->right), y1 = tc_px(c, r->bottom), one = max(1, tc_px(c, 1));
	int f = tc_frame(d);
	RECT p;
	tc_pic_rect(r, f, &p);
	int px0 = tc_px(c, p.left), py0 = tc_px(c, p.top);
	tc_put(c, f, px0, py0, tc_px(c, p.right) - px0, y0 + one - py0, 256);
	tc_put(c, TCF_STRIP, x0, y0, x1 - x0, y1 - y0, 256);
	if (flash) tc_fill(c, x0, y0, x1, y1, tc_pre(0xd02818, flash));   // it has just lost men
	if (d->sel) {
		int t = max(2, tc_px(c, 2.4f)), o = max(1, tc_px(c, 1.6f)), e = max(1, one / 2);   // a thin dull gold frame
		tc_box(c, x0 - o - e, y0 - o - e, x1 + o + e, y1 + o + e, e, 0xff1e1810);
		tc_box(c, x0 - o, y0 - o, x1 + o, y1 + o, t, 0xffceaa60);
		tc_box(c, x0 - o + t, y0 - o + t, x1 + o - t, y1 + o - t, e, 0xff281e12);
	}
	else tc_box(c, x0, y0, x1, y1, one, 0xff2e2822);
	char s[16];
	snprintf(s, sizeof s, "%d", d->men);
	tc_text(c, (r->left + r->right) / 2.0f, r->top + 9.5f, s, 14, 0x1c1610, FALSE);
	const char *num = tc_roman(d->key);   // across his chest
	if (num[0]) tc_text(c, (r->left + r->right) / 2.0f, r->top - 11.0f, num, 17, d->sel ? 0xe2c07a : 0xfff6de, TRUE);
	int fr = d->full > 0 ? max(0, min(100, d->men * 100 / d->full)) : 100;
	int bx0 = tc_px(c, r->left + 6), bx1 = tc_px(c, r->right - 6), by0 = tc_px(c, r->bottom - 7), by1 = max(by0 + 1, tc_px(c, r->bottom - 4));
	tc_fill(c, bx0, by0, bx1, by1, 0xff3c2c1a);
	tc_fill(c, bx0, by0, bx0 + (bx1 - bx0) * fr / 100, by1, fr > 60 ? 0xff4e7c34 : fr > 30 ? 0xffd8a020 : 0xffc83c28);
}
static int tc_flash(const ab_card *c, DWORD now)   // in steps, so the layer isn't drawn again for every picture
{
	return ab_flashing(c, now) ? 160 * (8 - (int)(8 * (now - c->flash) / AB_FLASH_MS)) / 8 : 0;
}
static void tc_draw(const tc_cv *c, const ab_view *v, int fw, DWORD now)
{
	int shown = tc_layout(fw, v->n, 0, NULL);
	for (int sel = 0; sel < 2; sel++)   // (the gold frames over their neighbours)
		for (int k = 0; k < shown; k++) if (!v->c[k].sel == !sel) { RECT r; tc_layout(fw, v->n, k, &r); tc_draw_card(c, &v->c[k], &r, tc_flash(&v->c[k], now)); }
	if (shown < v->n && shown) {   // groups that don't fit
		RECT r; char t[16];
		tc_layout(fw, v->n, shown - 1, &r);
		snprintf(t, sizeof t, "+%d", v->n - shown);
		tc_text(c, r.right - 12.0f, r.top - 10.0f, t, 13, 0xfff6de, TRUE);
	}
	if (!v->ord || !shown) return;
	static const char *const name[TC_ICONS] = { "Hold", "Mop up", "Formation", "Split" };
	for (int i = 0; i < TC_ICONS; i++) {
		RECT r; tc_icon_rect(fw, v->n, i, &r);
		int x0 = tc_px(c, r.left), y0 = tc_px(c, r.top), w = tc_px(c, r.right) - x0;
		int f = i == TC_HOLD ? TCF_HOLD : i == TC_MOP ? TCF_MOP : i == TC_SPLIT ? TCF_SPLIT : v->ord & TC_IS_LINE ? TCF_COLUMN : TCF_LINE;   // (what a click makes of them)
		BOOL can = v->ord & (i == TC_SPLIT ? TC_CAN_SPLIT : TC_MEN);
		tc_put(c, f, x0, y0, w, w, can ? 256 : 110);   // (one that can't be given now: faint)
		if ((i == TC_HOLD && v->ord & TC_ON_HOLD) || (i == TC_MOP && v->ord & TC_ON_MOP)) {   // on: a gold ring
			float R = w / 2.0f, t = max(2.0f, 2.6f * c->s);
			for (int y = 0; y < w; y++) for (int x = 0; x < w; x++) {
				float d = sqrtf((x + .5f - R) * (x + .5f - R) + (y + .5f - R) * (y + .5f - R)), a = min(1.0f, min(R - d, d - (R - t) + .5f));
				if (a > 0) tc_fill(c, x0 + x, y0 + y, x0 + x + 1, y0 + y + 1, tc_pre(0xceaa60, (int)(a * 255)));
			}
		}
		tc_text(c, (r.left + r.right) / 2.0f, r.top - 9.0f, name[i], 12, can ? 0xfff6de : 0xa89c84, TRUE);
	}
}
// The layer for a picture shown vw x vh: drawn again only when something on it changed. FALSE: nothing to show.
static struct { tc_cv c; size_t cap; ab_view v; int vw, vh, fw, flash; BOOL ok; unsigned made; } g_tcL;
static BOOL tc_layer(int vw, int vh)
{
	ab_view v;
	if (!tc_on() || g_menuOpen || !IN_BATTLE_NOW() || vw <= 0 || vh <= 0 || !ab_read(&v) || v.bar != 2 || !v.n) return FALSE;
	int pw = battle_zoom_on() ? 2 * (GAME_W + g_extra) : 2 * g_showW, fw = pw - 2 * (GAME_W - PANEL_X), flash = 0;
	if (fw < 300) return FALSE;
	DWORD now = GetTickCount();
	for (int k = 0; k < v.n; k++) flash = flash * 9 + tc_flash(&v.c[k], now);
	if (g_tcL.ok && vw == g_tcL.vw && vh == g_tcL.vh && fw == g_tcL.fw && flash == g_tcL.flash && !memcmp(&v, &g_tcL.v, sizeof v)) return TRUE;
	tc_cv *c = &g_tcL.c;
	RECT a, z, i0;
	int shown = tc_layout(fw, v.n, 0, &a);
	tc_layout(fw, v.n, shown - 1, &z);
	tc_icon_rect(fw, v.n, 0, &i0);
	c->s = (float)vw / pw;
	int ux0 = max(0, min(a.left, i0.left) - 34), uy0 = v.ord ? i0.top - TC_LABEL - 4 : i0.bottom - 4;
	c->x0 = tc_px(c, ux0); c->y0 = max(0, tc_px(c, uy0));
	c->w = min(vw, tc_px(c, fw - ux0)) - c->x0; c->h = vh - c->y0;
	g_tcL.ok = FALSE;
	if (c->w <= 0 || c->h <= 0) return FALSE;
	size_t need = (size_t)c->w * c->h;
	if (need > g_tcL.cap) {
		free(c->px); c->px = malloc(need * 4); g_tcL.cap = c->px ? need : 0;
		if (!c->px) return FALSE;
	}
	memset(c->px, 0, need * 4);
	tc_draw(c, &v, fw, now);
	g_tcL.v = v; g_tcL.vw = vw; g_tcL.vh = vh; g_tcL.fw = fw; g_tcL.flash = flash; g_tcL.ok = TRUE; g_tcL.made++;
	return TRUE;
}
static struct { ID3D11Texture2D *t; ID3D11ShaderResourceView *v; ID3D11BlendState *bs; int w, h; unsigned made; } g_tcG;
static void tc_gpu_release(void) { REL(g_tcG.v); REL(g_tcG.t); REL(g_tcG.bs); g_tcG.w = g_tcG.h = 0; }
static void tc_gpu(ID3D11RenderTargetView *bv, const RECT *v, int vw, int vh)
{
	if (!tc_layer(vw, vh)) return;
	const tc_cv *c = &g_tcL.c;
	if (!g_tcG.bs) {
		D3D11_BLEND_DESC bl;
		memset(&bl, 0, sizeof bl);
		bl.RenderTarget[0].BlendEnable = TRUE;
		bl.RenderTarget[0].SrcBlend = bl.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
		bl.RenderTarget[0].DestBlend = bl.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_INV_SRC_ALPHA;
		bl.RenderTarget[0].BlendOp = bl.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
		bl.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
		if (FAILED(ID3D11Device_CreateBlendState(g_gpu.dev, &bl, &g_tcG.bs))) { g_tcG.bs = NULL; return; }
	}
	if (g_tcG.w != c->w || g_tcG.h != c->h) {
		g_tcG.w = 0;
		if (!gpu_tex(&g_tcG.t, &g_tcG.v, NULL, c->w, c->h, TRUE)) return;
		g_tcG.w = c->w; g_tcG.h = c->h; g_tcG.made = 0;
	}
	if (g_tcG.made != g_tcL.made) {
		if (!gpu_upload(g_tcG.t, c->px, c->w, c->h, c->w)) return;
		g_tcG.made = g_tcL.made;
	}
	ID3D11DeviceContext_OMSetBlendState(g_gpu.ctx, g_tcG.bs, NULL, 0xffffffff);
	gpu_pass(GP_OVER, g_tcG.v, c->w, c->h, bv, v->left + c->x0, v->top + c->y0, c->w, c->h, 0);
	ID3D11DeviceContext_OMSetBlendState(g_gpu.ctx, NULL, NULL, 0xffffffff);
}
static void tc_cpu(DWORD *px, int vw, int vh)   // the finished picture, vw x vh
{
	if (!tc_layer(vw, vh)) return;
	const tc_cv *c = &g_tcL.c;
	for (int y = 0; y < c->h; y++) {
		DWORD *p = px + (size_t)(c->y0 + y) * vw + c->x0;
		const DWORD *q = c->px + (size_t)y * c->w;
		for (int x = 0; x < c->w; x++) if (q[x]) p[x] = tc_over(p[x], q[x]);
	}
}
