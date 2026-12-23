/* captain_boxes.h - the patch's captain screens ([Game] Captains): the profile (captain_panel.h), the list of traits,
 * the questions (a new captain's background, a trait, who leads joined armies, which half keeps the captain), the
 * farewell lines, and the captains on the game's own "fight or calculate" and battle report screens. One at a time, on a
 * scroll drawn with the game's frame and lettering; while one is up the game waits and gets no input.
 * A question opens when the county map is free. Its no-box answer is already written (captains.h), so a box that never
 * opens loses nothing but the choice. Our own code; included by lords2hd.c after captain_panel.h. */

#define CS_W 640
#define CS_H 480
#define CS_LIST_FRAMES 8      // captains.bin: the traits at 32x32 (and maimed)
#define CS_BIG_FRAMES 26      // at 64x64
#define CS_SMALL_FRAMES 18    // the portraits at 56x72
#define CS_FACE_FRAMES 36     // at 34x44

enum { CS_PROFILE = 1, CS_LIST, CS_ASK };
enum { CB_TRAITS = 1, CB_CLOSE, CB_LATER, CB_PICK = 16, CB_ENTRY = 32 };   // (a button's id; PICK + which)

static int g_csKind;                 // what is up (g_capUi: something is)
static cap_ask_t g_csAsk;            // CS_ASK: the question
static cp_show_t g_csShown;          // CS_PROFILE, CS_LIST: the captain
static int g_csArmy;                 // the profile's army, to follow its bytes (0: a picture of it, from a battle screen)
static int g_csSel;                  // CS_LIST: the trait whose effects show
static int g_csW, g_csH, g_csGen;
static BYTE g_csScreen;              // the game's screen when it opened
static BYTE g_csSnap[CS_W * CS_H], g_csUnder[CS_W * CS_H];
static struct { int x, y, w, h, id; } g_csHit[16];
static int g_csHits;
static int g_csFree;                 // frames the map has been free
// The two captains on a battle screen, to click (game coordinates), while that screen is the game's.
static struct { int on, x, y, w, h; BYTE screen; cp_show_t show; } g_csFace[2];

typedef void (__cdecl *cs_text_t)(const char *, int, int, void *, int);
typedef void (__cdecl *cs_ctext_t)(const char *, int, int, int, void *, int);
#define CS_TEXT ((cs_text_t)0x00402637)
#define CS_CTEXT ((cs_ctext_t)0x004025d7)
#define CS_WIDTH ((int (__cdecl *)(const char *, void *))0x004014f0)
#define CS_TITLE ((void *)0x005b2fa0)
#define CS_BODY ((void *)0x005af8f0)
#define CS_SMALL ((void *)0x005c9a90)
#define CS_INK 0x3f
#define CS_RED 0xf9
// The scroll's rolls are its first and last 16 rows, and a line of the small lettering is 14 high with its tails: the
// title starts under the top roll, the last line ends over the bottom one.
#define CS_TITLE_Y 20
#define CS_LAST 31
#define CS_COLUMN 236          // the trait, join and split boxes' columns (the widest line in one: 224)
// The lettering has no closing quotation mark, its one is an opening one; two apostrophes look like it.
#define CS_QUOTED "\"%s''"

static const char *const kCsQuirk[CAP_TRAITS + 2] = { "", "First up the ladder.", "Loves a thick wall.",
	"Leads from the front.", "Knows how horses fall.", "Will not give a yard.", "Keeps clear of volleys.",
	"Strikes from nowhere.", "Always on the move.", "Seen it all. Feels it.", "Still walks with a limp." };
static const char *const kCsEffect[CAP_TRAITS + 2][3] = {
	{ "" },
	{ "Storming walls: takes 5% less" },
	{ "Own castle: takes 10% less hand", "to hand, 5% less from arrows", "Open field: deals 5% less" },
	{ "Deals 5% more", "Takes 5% more" },
	{ "Deals 5% more to knights" },
	{ "Takes 5% less hand to hand" },
	{ "Takes 5% less from arrows", "Charge deals 5% less" },
	{ "Attacking: 5% more charge", "Castle fights: deals 5% less" },
	{ "Marches 1 move more", "Own castle: takes 5% more" },
	{ "Takes 5% less hand to hand", "Marches 1 move less" },
	{ "Marches 1 move less" },
};
// why the trait is offered, in two lines
static const char *const kCsWhy[CAP_TRAITS + 1][2] = { { "" }, { "You stormed a castle." }, { "You held your castle." },
	{ "You beat a stronger army." }, { "The enemy had many knights." }, { "A quarter of your men,", "or fewer, were left." },
	{ "Two thirds of your men,", "or more, came through." }, { "You fell on a weaker army." },
	{ "You won in another", "lord's land." }, { "Six battles won or more." } };

static void cs_hit(int x, int y, int w, int h, int id)
{
	if (g_csHits < 16) { g_csHit[g_csHits].x = x; g_csHit[g_csHits].y = y; g_csHit[g_csHits].w = w; g_csHit[g_csHits].h = h; g_csHit[g_csHits++].id = id; }
}
static void cs_button(int x, int y, int w, const char *label, int id)
{
	cp_box(x, y, w, 22);
	cp_box(x + 1, y + 1, w - 2, 20);
	CS_CTEXT(label, x, y + 4, w, CS_BODY, CS_INK);
	cs_hit(x, y, w, 22, id);
}
static void cs_centre(const char *s, int x, int y, int w, void *font, int colour) { CS_CTEXT(s, x, y, w, font, colour); }
// A name in the large lettering, unless its first letter is one that reads as another there (W as M).
static void cs_title(const char *s, int x, int y, int w)
{
	cs_centre(s, x, *s == 'W' ? y + 4 : y, w, *s == 'W' ? CS_BODY : CS_TITLE, CS_INK);
}
static void cs_frame(int x, int y, int w, int h)
{
	((void (__cdecl *)(int, int, int, int))0x004093e0)(x, y, w / 16, h / 16);
}

/* ---- the questions ---- */

static void cs_draw_background(int x0, int y0)
{
	captain_t c;
	if (!cap_read(g_csAsk.a.slot, &c)) return;
	int kinds[8], n = cap_backgrounds(cap_army(g_csAsk.a.slot), kinds), rank = cap_rank(cap_level(c.xp2));
	char name[40], army[48], s[96];
	cap_name(c.name, name, sizeof name);
	cap_army_name(g_csAsk.a.slot, army, sizeof army);
	cs_title(name, x0, y0 + CS_TITLE_Y, g_csW);
	snprintf(s, sizeof s, "leads %s. What was this captain before?", army);
	cs_centre(s, x0, y0 + 46, g_csW, CS_SMALL, CS_INK);
	for (int i = 0; i < n && i < 5; i++) {
		int bg = kinds[i], y = y0 + 64 + i * 76;
		cp_picture(CS_SMALL_FRAMES + bg, x0 + 24, y, 56, 72);
		CS_TEXT(kCapBackground[bg], x0 + 92, y + 2, CS_BODY, CS_INK);
		snprintf(s, sizeof s, "%d %s", cap_kind_men(cap_army(g_csAsk.a.slot), bg), bg < 7 ? kCpTroops[bg] : "hired men");
		CS_TEXT(s, x0 + 92 + CS_WIDTH(kCapBackground[bg], CS_BODY) + 14, y + 4, CS_SMALL, CS_RED);
		char line[3][64];
		cp_background_lines(bg, 1 + 2 * rank, cap_level(c.xp2), line);
		for (int k = 0; k < 3; k++) CS_TEXT(line[k], x0 + 92, y + 23 + k * 14, CS_SMALL, CS_INK);
		cs_button(x0 + g_csW - 88, y + 24, 66, "Choose", CB_PICK + bg);
	}
	captain_t now = c;
	snprintf(s, sizeof s, "Titles only for now. Right-click: %s.", kCapBackground[now.bg & 7]);
	cs_centre(s, x0, y0 + g_csH - CS_LAST, g_csW, CS_SMALL, CS_INK);
}

static void cs_draw_trait(int x0, int y0)
{
	captain_t c;
	if (!cap_read(g_csAsk.a.slot, &c)) return;
	char name[40];
	cap_name(c.name, name, sizeof name);
	cs_title(name, x0, y0 + CS_TITLE_Y, g_csW);
	cs_centre("has a trait to choose.", x0, y0 + 48, g_csW, CS_SMALL, CS_INK);
	int n = g_csAsk.trait[1] ? 2 : 1;
	for (int i = 0; i < n; i++) {
		int t = g_csAsk.trait[i], w = CS_COLUMN, x = n == 1 ? x0 + (g_csW - w) / 2 : x0 + 14 + i * (w + 12), y = y0 + 66;
		cp_box(x, y, w, 236);
		cp_picture(CS_BIG_FRAMES + t - 1, x + (w - 64) / 2, y + 10, 64, 64);
		cs_centre(kCapTraitName[t], x, y + (t == CAP_WARY ? 87 : 82), w, t == CAP_WARY ? CS_SMALL : CS_TITLE, CS_INK);
		char q[64];
		snprintf(q, sizeof q, CS_QUOTED, kCsQuirk[t]);
		cs_centre(q, x, y + 114, w, CS_SMALL, CS_INK);
		for (int k = 0; k < 3; k++) if (kCsEffect[t][k]) cs_centre(kCsEffect[t][k], x, y + 134 + k * 13, w, CS_SMALL, CS_INK);
		for (int k = 0; k < 2; k++) if (kCsWhy[t][k]) cs_centre(kCsWhy[t][k], x, y + 178 + k * 13, w, CS_SMALL, CS_RED);
		cs_button(x + (w - 86) / 2, y + 208, 86, "Take it", CB_PICK + t);
	}
	cs_button(x0 + (g_csW - 86) / 2, y0 + 307, 86, "Later", CB_LATER);
	cs_centre("Titles only for now: traits change nothing yet.", x0, y0 + g_csH - CS_LAST - 2, g_csW, CS_SMALL, CS_INK);
}

// "Horse breaker, Wary" (or "No traits yet"), broken for a narrow column
static void cs_trait_names(const captain_t *c, char *out, size_t size)
{
	int at = 0;
	out[0] = 0;
	for (int i = 0; i < 4; i++)
		if (c->trait[i] >= 1 && c->trait[i] <= CAP_TRAITS)
			at += snprintf(out + at, size - at, at ? ", %s" : "%s", kCapTraitName[c->trait[i]]);
	if (!at) snprintf(out, size, "No traits yet");
}

static void cs_draw_join(int x0, int y0)
{
	char army[48], s[96];
	cap_army_name(g_csAsk.a.slot, army, sizeof army);
	cs_centre("Two armies are one", x0, y0 + CS_TITLE_Y, g_csW, CS_TITLE, CS_INK);
	snprintf(s, sizeof s, "Which captain leads %s?", army);
	cs_centre(s, x0, y0 + 48, g_csW, CS_SMALL, CS_INK);
	captain_t c[2];
	if (!cap_decode(g_csAsk.cap[0], &c[0]) || !cap_decode(g_csAsk.cap[1], &c[1])) return;
	int keeps = c[1].xp2 > c[0].xp2;   // (as cap_on_joined)
	for (int i = 0; i < 2; i++) {
		int w = CS_COLUMN, x = x0 + 14 + i * (w + 12), y = y0 + 66, level = cap_level(c[i].xp2);
		cp_box(x, y, w, 250);
		cp_picture(c[i].bg, x + (w - 80) / 2, y + 8, 80, 102);
		char first[40], second[40];
		cap_two_lines(&c[i], first, second);
		cap_name(c[i].name, s, sizeof s);
		cs_centre(s, x, y + 118, w, CS_BODY, CS_INK);
		if (*cap_byname(&c[i])) cs_centre(cap_byname(&c[i]), x, y + 136, w, CS_SMALL, CS_RED);
		snprintf(s, sizeof s, "Level %d, %d %s won", level, c[i].wins, c[i].wins == 1 ? "battle" : "battles");
		cs_centre(s, x, y + 150, w, CS_SMALL, CS_INK);
		cs_centre(kCapBackground[c[i].bg & 7], x, y + 163, w, CS_SMALL, CS_INK);
		char traits[96];
		cs_trait_names(&c[i], traits, sizeof traits);
		const char *wrapped[4];
		char wbuf[4][64];
		int nl = cp_wrap(traits, w - 12, wrapped, wbuf, 0, 3);
		for (int k = 0; k < nl; k++) cs_centre(wrapped[k], x, y + 179 + k * 13, w, CS_SMALL, CS_INK);
		if (c[i].maimed) cs_centre("Maimed", x, y + 179 + nl * 13, w, CS_SMALL, CS_RED);
		cs_button(x + (w - 86) / 2, y + 219, 86, "Leads", CB_PICK + i);
	}
	cap_name(c[keeps].name, army, sizeof army);
	cs_centre("The other captain leaves your service.", x0, y0 + g_csH - CS_LAST - 16, g_csW, CS_SMALL, CS_INK);
	snprintf(s, sizeof s, "Right-click: %s leads.", army);
	cs_centre(s, x0, y0 + g_csH - CS_LAST - 2, g_csW, CS_SMALL, CS_INK);
}

static void cs_draw_split(int x0, int y0)
{
	captain_t c;
	if (!cap_read(g_csAsk.a.slot, &c)) return;
	char s[96], name[40];
	cap_name(c.name, name, sizeof name);
	cp_picture(CS_FACE_FRAMES + c.bg, x0 + 28, y0 + 19, 34, 44);
	cs_title(name, x0, y0 + CS_TITLE_Y, g_csW);
	cs_centre("Which half does this captain lead?", x0, y0 + 48, g_csW, CS_SMALL, CS_INK);
	for (int i = 0; i < 2; i++) {
		int slot = i ? g_csAsk.b.slot : g_csAsk.a.slot;
		int w = CS_COLUMN, x = x0 + 14 + i * (w + 12), y = y0 + 67;
		cp_box(x, y, w, 216);
		cs_centre(i ? "The half marching off" : "The half that stays", x, y + 8, w, CS_BODY, CS_INK);
		cap_army_name(slot, s, sizeof s);
		cs_centre(s, x, y + 26, w, CS_SMALL, CS_RED);
		int total = 0, row = 0;
		for (int k = 0; k < 8; k++) {
			int men = cap_kind_men(cap_army(slot), k);
			if (!men) continue;
			total += men;
			snprintf(s, sizeof s, "%d %s", men, k < 7 ? kCpTroops[k] : "hired men");
			cs_centre(s, x, y + 46 + row++ * 13, w, CS_SMALL, CS_INK);
		}
		snprintf(s, sizeof s, "%d men in all", total);
		cs_centre(s, x, y + 160, w, CS_BODY, CS_INK);
		cs_button(x + (w - 140) / 2, y + 184, 140, "Leads this half", CB_PICK + i);
	}
	cs_centre("Right-click: the half that stays. The other half gets a new captain.", x0, y0 + g_csH - CS_LAST, g_csW, CS_SMALL, CS_INK);
}

static void cs_draw_note(int x0, int y0)
{
	cp_picture(CS_SMALL_FRAMES + (g_csAsk.face & 7), x0 + 22, y0 + 26, 56, 72);
	const char *wrapped[6];
	char wbuf[6][64];
	int n = 0;
	for (int i = 0; i < 3; i++) {
		if (!g_csAsk.line[i][0]) continue;
		n = cp_wrap_font(g_csAsk.line[i], g_csW - 130, CS_BODY, wrapped, wbuf, n, 5);
	}
	for (int i = 0; i < n; i++) CS_TEXT(wrapped[i], x0 + 96, y0 + 34 + i * 18, CS_BODY, CS_INK);
	cs_centre("Click to close", x0, y0 + g_csH - CS_LAST, g_csW, CS_SMALL, CS_INK);
	cs_hit(-1000, -1000, 3000, 3000, CB_CLOSE);   // a note: any click
}

/* ---- the list of traits ---- */

static BOOL cs_holds(const captain_t *c, int t) { return t > CAP_TRAITS ? c->maimed : cp_has(c, t); }

static void cs_draw_list(int x0, int y0)
{
	const captain_t *c = &g_csShown.c;
	cs_centre("A captain's traits", x0, y0 + CS_TITLE_Y, g_csW, CS_TITLE, CS_INK);
	for (int i = 0; i < CAP_TRAITS + 1; i++) {
		int t = i + 1, x = x0 + (i < 5 ? 28 : 296), y = y0 + 60 + i % 5 * 52;
		cp_picture(CS_LIST_FRAMES + i, x, y, 32, 32);
		if (cs_holds(c, t)) for (int e = 2; e <= 3; e++) {   // the captain's own, framed in red
			cp_fill(x - e, y - e, 32 + 2 * e, 1, CS_RED); cp_fill(x - e, y + 31 + e, 32 + 2 * e, 1, CS_RED);
			cp_fill(x - e, y - e, 1, 32 + 2 * e, CS_RED); cp_fill(x + 31 + e, y - e, 1, 32 + 2 * e, CS_RED);
		}
		const char *name = t > CAP_TRAITS ? "Maimed" : kCapTraitName[t];
		CS_TEXT(name, x + 44, *name == 'W' ? y + 3 : y, *name == 'W' ? CS_SMALL : CS_BODY, g_csSel == t ? CS_RED : CS_INK);
		char q[64];
		snprintf(q, sizeof q, CS_QUOTED, kCsQuirk[t]);
		CS_TEXT(q, x + 44, y + 18, CS_SMALL, CS_INK);
		cs_hit(x - 4, y - 4, 240, 42, CB_ENTRY + t);
	}
	cp_box(x0 + 24, y0 + 328, g_csW - 48, 58);
	if (g_csSel >= 1 && g_csSel <= CAP_TRAITS + 1)
		for (int k = 0; k < 3; k++) if (kCsEffect[g_csSel][k]) cs_centre(kCsEffect[g_csSel][k], x0, y0 + 335 + k * 15, g_csW, CS_SMALL, CS_INK);
	cs_centre("Not yet in effect. Right-click to go back.", x0, y0 + g_csH - CS_LAST, g_csW, CS_SMALL, CS_INK);
}

/* ---- the screen ---- */

static void cs_size(void)
{
	static const int size[6][2] = { { 0, 0 }, { 560, 0 }, { 512, 368 }, { 512, 368 }, { 512, 320 }, { 416, 160 } };
	if (g_csKind == CS_PROFILE) { g_csW = CP_W; g_csH = CP_H; }
	else if (g_csKind == CS_LIST) { g_csW = 576; g_csH = 432; }
	else {
		g_csW = size[g_csAsk.kind][0];
		g_csH = size[g_csAsk.kind][1];
		if (g_csAsk.kind == CAP_ASK_BG) {
			int kinds[8], n = cap_backgrounds(cap_army(g_csAsk.a.slot), kinds);
			g_csH = min((62 + min(n, 5) * 76 + CS_LAST + 15) / 16 * 16, 30 * 16);
		}
	}
}
static void cs_place(void)   // over the map left of the side panel; a game window under it: covering that
{
	int map = PANEL_X + g_extra;   // (what shows left of the side panel; g_off has hidden columns too)
	g_cpX = map >= g_csW ? -g_extra + (map - g_csW) / 2 : (GAME_W - g_csW) / 2;
	g_cpY = max(0, min(GAME_H - g_csH - 6, max(24, (GAME_H - g_csH) / 2)));
	BYTE screen = *(BYTE *)0x004eac50;
	// (a game window keeps its own place while ours is up: window_shift)
	if (screen == 4) {   // (the army's window, FUN_0041b19d: from x 8, its bottom always at 464)
		g_cpX = max(8 + 0x1c * 16 - g_csW, min(g_cpX, 8));
		g_cpY = max(g_cpY, 464 - g_csH);
	}
	if (screen == 0x12 || screen == 0x13) {
		g_cpX = max(0x20 + 0x1a * 16 - g_csW, min(g_cpX, 0x20));
		g_cpY = max(0, min(GAME_H - g_csH, 0x30));
	}
}
static void cap_ui_cursor(void)   // the cursor is changed at once, not at the next move
{
	HCURSOR c = *(HCURSOR *)0x004ea514;   // the game's current one (FUN_004b1cf3)
	if (c) h_SetCursor(c);
}
static void cs_open(int kind)   // (g_csAsk or g_csShown set)
{
	cp_art_load();
	g_csKind = kind;
	g_csScreen = *(BYTE *)0x004eac50;
	g_csGen++;
	g_capUi = 1;
	InterlockedExchange(&g_ovl[0].on, 0);   // (the army scroll goes under it)
	cap_ui_cursor();
	InterlockedExchange(&g_forcePresent, 1); mark_dirty();
}
static void cs_open_profile(int army, const cp_show_t *show)
{
	g_csArmy = army;
	g_csShown = *show;
	char name[40];
	cap_name(g_csShown.c.name, name, sizeof name);
	logf_("captain panel: %s (%s)", name, g_csShown.army);
	cs_open(CS_PROFILE);
}
static BOOL cs_show_of(int slot, cp_show_t *s)   // the profile of the captain of army slot
{
	memset(s, 0, sizeof *s);
	if (!cap_read(slot, &s->c)) return FALSE;
	cap_army_name(slot, s->army, sizeof s->army);
	s->htype = cap_army(slot)[0x195];
	return TRUE;
}
static void cs_open_army(int slot)
{
	cp_show_t s;
	if (cs_show_of(slot, &s)) cs_open_profile(slot, &s);
}

static void cs_down(void)
{
	g_capUi = 0;
	g_csKind = 0;
	cap_ui_cursor();
	InterlockedExchange(&g_forcePresent, 1); mark_dirty();
}
// Right-click and Escape: a question takes its no-box answer (written already; a split's other half is still asked
// about), the list goes back to the profile.
static void cap_ui_close(void)
{
	if (!g_capUi) return;
	if (g_csKind == CS_LIST) { g_csKind = CS_PROFILE; g_csGen++; InterlockedExchange(&g_forcePresent, 1); mark_dirty(); return; }
	if (g_csKind == CS_ASK && g_csAsk.kind == CAP_ASK_SPLIT) cap_answer_split(&g_csAsk, 0);
	cs_down();
}

static void cs_press(int id)
{
	if (g_csKind == CS_PROFILE && id == CB_TRAITS) {
		g_csKind = CS_LIST;
		g_csSel = g_csShown.c.trait[0];
		if (!g_csSel) g_csSel = 1;
		g_csGen++;
	} else if (g_csKind == CS_LIST && id >= CB_ENTRY) {
		g_csSel = id - CB_ENTRY;
		g_csGen++;
	} else if (g_csKind == CS_ASK) {
		if (id >= CB_PICK && id < CB_ENTRY) {
			int which = id - CB_PICK;
			if (g_csAsk.kind == CAP_ASK_BG) cap_answer_background(&g_csAsk, which);
			else if (g_csAsk.kind == CAP_ASK_TRAIT) cap_answer_trait(&g_csAsk, which);
			else if (g_csAsk.kind == CAP_ASK_JOIN) cap_answer_join(&g_csAsk, which);
			else if (g_csAsk.kind == CAP_ASK_SPLIT) cap_answer_split(&g_csAsk, which);
			cs_down();
		} else if (id == CB_LATER || id == CB_CLOSE) cs_down();
		return;
	} else return;
	InterlockedExchange(&g_forcePresent, 1); mark_dirty();
}

// A left click: on a button of ours while something is up (anywhere else it is eaten); else on a captain's name or
// portrait, which opens the profile.
static BOOL cap_ui_click(int x, int y)
{
	if (g_capUi) {
		for (int i = g_csHits - 1; i >= 0; i--)
			if (x >= g_csHit[i].x && x < g_csHit[i].x + g_csHit[i].w && y >= g_csHit[i].y && y < g_csHit[i].y + g_csHit[i].h) {
				cs_press(g_csHit[i].id);
				break;
			}
		return TRUE;
	}
	if (cap_row_at(x, y)) { cs_open_army(panel_army()); return TRUE; }
	if (cap_window_at(x, y)) { cs_open_army(cap_window_army()); return TRUE; }
	for (int i = 0; i < 2 && cap_gate(); i++)
		if (g_csFace[i].on && g_csFace[i].screen == *(BYTE *)0x004eac50
			&& ((x >= g_csFace[i].x && x < g_csFace[i].x + g_csFace[i].w && y >= g_csFace[i].y && y < g_csFace[i].y + g_csFace[i].h)
				|| (x >= (i ? 388 : 54) && x < (i ? 426 : 92) && y >= 174 && y < 222))) {   // the name, or the face
			cs_open_profile(0, &g_csFace[i].show);
			return TRUE;
		}
	return FALSE;
}

// A key while ours is up: ours, never the game's. TRUE: eaten.
static BOOL cap_ui_key(UINT msg, WPARAM wp)
{
	if (!g_capUi) return FALSE;
	if ((msg == WM_KEYDOWN || msg == WM_SYSKEYDOWN) && (wp == VK_ESCAPE || wp == VK_F9 || wp == VK_F10 || wp == VK_F11)) cap_ui_close();
	return msg != WM_SYSKEYDOWN || wp == VK_F10;   // (Alt+F4 and the like still work)
}

static BOOL cs_region(BYTE *buf, int op)   // 0 compare, 1 save, 2 put back
{
	for (int r = 0; r < g_csH; r++) {
		BYTE *p = g_back->bits + (g_cpY + r) * g_back->pitch + g_back->org + g_cpX;
		if (op == 1) memcpy(buf + r * g_csW, p, g_csW);
		else if (op == 2) memcpy(p, buf + r * g_csW, g_csW);
		else if (memcmp(buf + r * g_csW, p, g_csW)) return FALSE;
	}
	return TRUE;
}

static void cs_draw(void)
{
	int x0 = g_cpX, y0 = g_cpY;
	g_csHits = 0;
	if (g_csKind == CS_PROFILE) {
		cp_draw(&g_csShown);
		cs_hit(x0 + 24, y0 + 198, 274, 214, CB_TRAITS);
		return;
	}
	cs_frame(x0, y0, g_csW, g_csH);
	if (g_csKind == CS_LIST) cs_draw_list(x0, y0);
	else if (g_csAsk.kind == CAP_ASK_BG) cs_draw_background(x0, y0);
	else if (g_csAsk.kind == CAP_ASK_TRAIT) cs_draw_trait(x0, y0);
	else if (g_csAsk.kind == CAP_ASK_JOIN) cs_draw_join(x0, y0);
	else if (g_csAsk.kind == CAP_ASK_SPLIT) cs_draw_split(x0, y0);
	else cs_draw_note(x0, y0);
}

// The county map, nothing of the game's over it: the time for a question.
static BOOL cap_map_free(void)   // (county_map_on is widescreen's; in 4:3 the map is screen 0 not at the overview's zoom)
{
	return cap_gate() && *(int *)0x0052af94 == 3 && *(int *)0x0057c8fc == 0 && *(BYTE *)0x004eac50 == 0
		&& (o_redraw_map ? county_map_on() : MAP_ZOOM_NOW() != 2) && !g_menuOpen && !*(int *)0x0053e910;   // (0x53e910: the letter on screen)
}
static BOOL cs_still(const cap_ask_t *q)
{
	if (q->kind == CAP_ASK_NOTE) return TRUE;
	if (q->kind == CAP_ASK_JOIN) return cap_is_army(q->a.slot) && (signed char)cap_army(q->a.slot)[0] == q->a.owner
		&& cap_army(q->a.slot)[0x14f] == q->a.name;
	return cap_still(&q->a) && (q->kind != CAP_ASK_SPLIT || cap_still(&q->b));
}
// Yours who fell in battle and no report said so: a line of their own.
static void cs_farewells(void)
{
	for (int i = 0; i < 2; i++) {
		cap_side_t *s = &g_capBattle.side[i];
		if (!s->fallen || s->told) continue;
		s->told = 1;
		cap_ask_t q = { CAP_ASK_NOTE };
		char name[40];
		cap_short_name(&s->c, name, sizeof name);
		q.face = s->c.bg;
		char army[48];
		cap_army_name_of((signed char)s->owner, s->name, army, sizeof army);
		snprintf(q.line[0], 96, "%s has fallen, and %s with their captain.", name, army);
		snprintf(q.line[1], 96, "Battles won: %d.", s->c.wins);
		cap_push(&q);
	}
}
static void cs_next(void)   // (the map free: the next question, after a few frames so it doesn't flash up between screens)
{
	if (!cap_map_free()) { g_csFree = 0; return; }
	cs_farewells();
	if (!g_capAsks) return;
	if (++g_csFree < 8) { InterlockedExchange(&g_forcePresent, 1); return; }
	g_csFree = 0;
	cap_ask_t q;
	while (cap_pop(&q)) {
		if (!cs_still(&q)) continue;
		g_csAsk = q;
		logf_("captain box: %d (army %d)", q.kind, q.a.slot);
		cs_open(CS_ASK);
		break;
	}
}

// before each flush (h_show_frame)
static void captain_panel_keep(void)
{
	static BOOL drawn;
	static int sig, x, y, w, h;
	if (!g_back) return;
	void (__cdecl *dirty)(int, int, int, int) = (void *)0x00452306;
	if (*(int *)0x0052af94 != 3) { cap_reset_asks(); g_csFace[0].on = g_csFace[1].on = 0; }
	// the game changed its screen under us, or the army the profile is about is gone
	if (g_capUi && (g_menuOpen || *(int *)0x0052af94 != 3 || *(BYTE *)0x004eac50 != g_csScreen)) {
		if (g_csKind == CS_ASK) cap_push_first(&g_csAsk);   // (asked again when the map is free)
		cs_down();
	}
	if (g_capUi && g_csKind != CS_ASK && g_csArmy) {   // a live army: its bytes followed
		cp_show_t now;
		if (!cs_show_of(g_csArmy, &now)) cs_down();
		else g_csShown = now;
	}
	if (g_capUi) cs_size();
	if (drawn && (!g_capUi || g_csW != w || g_csH != h)) {   // closed or another size: what it covered back
		drawn = FALSE;
		InterlockedExchange(&g_ovl[2].on, 0);
		int nw = g_csW, nh = g_csH, nx = g_cpX, ny = g_cpY;
		g_csW = w; g_csH = h; g_cpX = x; g_cpY = y;
		cs_region(g_csUnder, 2);
		// The army's window the game draws once and leaves: the bytes back are not its HD art and words, so it draws it
		// again (FUN_0041b19d, hooked: the captain with it).
		if (cap_window_up()) ((void (__cdecl *)(void))0x0041b19d)();
		dirty(x, y, x + w - 1, y + h - 1);
		if (x + w > PANEL_X) *(int *)0x0057d340 = 2;   // (it covered the side panel: drawn again)
		g_apSig = 2;   // the army scroll again
		g_csW = nw; g_csH = nh; g_cpX = nx; g_cpY = ny;
	}
	if (!g_capUi) { cs_next(); return; }
	if (!drawn) cs_place();
	int s = g_csGen * 31 + g_csKind;
	if (g_csKind == CS_PROFILE) s = s * 31 + (int)g_csShown.c.xp2 * 64 + g_csShown.c.name;
	s |= 1;
	if (drawn && s == sig && cs_region(g_csSnap, 0)) return;
	if (!drawn) cs_region(g_csUnder, 1);
	else if (s != sig) cs_region(g_csUnder, 2);   // (another picture on it: the ground first)
	sig = s;
	BOOL own = g_ownScroll;
	g_ownScroll = TRUE;   // its HD art whatever the screen's palette (stamp_sprite)
	g_drawingLeft = g_cpX < 0;
	cs_draw();
	g_drawingLeft = FALSE;
	g_ownScroll = own;
	cs_region(g_csSnap, 1);
	drawn = TRUE;
	x = g_cpX; y = g_cpY; w = g_csW; h = g_csH;
	g_ovl[2].x = x; g_ovl[2].y = y; g_ovl[2].w = w; g_ovl[2].h = h; g_ovl[2].snap = g_csSnap; g_ovl[2].under = g_csUnder;
	g_ovl[2].mapPal = 0;
	InterlockedExchange(&g_ovl[2].gen, s);
	InterlockedExchange(&g_ovl[2].on, 1);
	dirty(x, y, x + w - 1, y + h - 1);
}

/* ---- the battle screens ---- */

static cap_side_t *cap_battle_side(int slot)   // its captain in this battle (NULL: a county's own defenders)
{
	for (int k = 0; k < 2; k++) if (g_capBattle.side[k].slot == slot && g_capBattle.side[k].has) return &g_capBattle.side[k];
	return NULL;
}
// The scroll of the two battle screens (FUN_00422d22, FUN_00422ff1), a tile longer when a captain shows on it: the
// game's own ends right under "Total men", and the captains' two lines ran onto its roll.
static void __cdecl h_battle_scroll(int x, int y, int w, int h)
{
	BOOL report = *(BYTE *)0x004eac50 == 0x13;
	int left = *(int *)(report ? 0x00553c70 : 0x00568210), right = *(int *)(report ? 0x00553d20 : 0x00568218);
	if (cap_gate() && (cap_battle_side(left) || cap_battle_side(right))) h++;
	((void (__cdecl *)(int, int, int, int))0x004093e0)(x, y, w, h);
}
// Under each side of "fight or calculate" (mode 0) and of the battle report (1): its captain's face and name, to click.
static void cap_battle_draw(int left, int right, int mode)
{
	if (!cap_gate() || !g_back || (mode != 0 && mode != 1)) return;
	cp_art_load();
	BOOL own = g_ownScroll;
	g_ownScroll = TRUE;
	for (int i = 0; i < 2; i++) {
		int slot = i ? right : left;
		g_csFace[i].on = 0;
		cap_side_t *s = cap_battle_side(slot);
		if (!s) continue;
		int fx = i ? 390 : 56, cx = i ? 340 : 140, fy = 176;
		cp_picture(CS_FACE_FRAMES + (s->c.bg & 7), fx, fy, 34, 44);
		char name[40], line[96];
		cap_short_name(&s->c, name, sizeof name);
		BOOL farewell = mode == 1 && s->fallen && s->human && s->c.wins;
		if (farewell) {
			snprintf(line, sizeof line, "%s has fallen.", name);
			BOOL fits = g_cpWidth(line, CS_SMALL) <= 196;   // (a long name: the rest on the second line)
			cs_centre(fits ? line : name, cx - 100, 421, 200, CS_SMALL, CS_RED);
			snprintf(line, sizeof line, fits ? "Battles won: %d." : "has fallen. Battles won: %d.", s->c.wins);
			cs_centre(line, cx - 100, 434, 200, CS_SMALL, CS_RED);
			s->told = 1;
		} else {
			cs_centre(name, cx - 100, 421, 200, CS_SMALL, CS_RED);   // two lines: on one, the two sides' run together
			snprintf(line, sizeof line, "Level %d", cap_level(s->c.xp2));
			cs_centre(line, cx - 100, 434, 200, CS_SMALL, CS_RED);
		}
		g_csFace[i].x = cx - 80; g_csFace[i].y = 418; g_csFace[i].w = 160; g_csFace[i].h = 30;
		g_csFace[i].screen = *(BYTE *)0x004eac50;
		g_csFace[i].show.c = s->c;
		cap_army_name_of((signed char)s->owner, s->name, g_csFace[i].show.army, sizeof g_csFace[i].show.army);
		g_csFace[i].show.htype = s->htype;
		g_csFace[i].on = 1;
	}
	g_ownScroll = own;
}
static void (__cdecl *o_side_men)(int, int, int, int, void *, int);
static void __cdecl h_side_men(int a, int b, int x, int y, void *font, int mode)
{
	o_side_men(a, b, x, y, font, mode);
	cap_battle_draw(a, b, mode);
}
static void cap_screens_install(void)   // (after rec_install)
{
	static const BYTE kSub10[] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x10 };
	if (!g_capOn) return;
	if (!army_info_install()) logf_("captains: none in the army window (unexpected code at 0041b19d)");   // (4:3: not hooked yet)
	if (o_side_men) return;
	if (memcmp((const void *)0x004224e7, kSub10, 6) || !hook_code((BYTE *)0x004224e7, kSub10, 6, h_side_men, &o_side_men))
		logf_("captains: no names on the battle screens (unexpected code at 004224e7)");
	else for (int i = 0; i < 2; i++) {   // (each CALL's distance: to 004093e0, now to ours)
		DWORD at = i ? 0x00423023 : 0x00422d59;
		if (!patch_dword(at, (LONG)(0x004093e0 - (at + 4)), (LONG)((DWORD_PTR)h_battle_scroll - (at + 4))))
			logf_("captains: the battle scroll stays short (unexpected code at %08lx)", (unsigned long)at);
	}
}

// F10's "Army captains", as the panel left g_capSet: in or out at once. Switched on in a campaign, every lord's army
// gets a captain (a battle already under way doesn't count for them). Switched off, nothing is shown or written and
// the captains in the armies are left alone: the game clears all of an army's bytes when it removes one or raises
// another, so none passes to a new army.
static void cap_switch(void)
{
	BOOL on = g_capSet && ev_hook();
	if (on == g_capOn) return;
	g_capOn = on;
	cap_reset_asks();
	g_capQuestion = 0;
	g_capBattle.on = 0;
	logf_("captains %s", on ? "on" : "off");
	if (!on) return;
	cap_screens_install();
	cap_sweep();
}
