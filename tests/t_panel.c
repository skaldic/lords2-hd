/* t_panel.c - the county map's side panel in HD (h_place_sprite: FUN_0040a567, the game's place_sprite). Our own code.
 * Included by tests.c. A made-up misc_cty in the game's format with its HD set, a 640 x 480 frame, and a stand-in for
 * the game's place_sprite: a whole-frame copy, index 0 too, at x and y as given (FUN_004b432e does not clip). */

static Surface t_pnBack;
static BYTE t_pnBits[640 * 480];
static BYTE t_pnSpr[256];                  // the game's file: frame records from byte 8, pixels after them
static BYTE *t_pnHd;                       // its HD set
static int t_pnCalls;
#define T_PN_W 5
#define T_PN_H 4
#define T_PN_GROUND 0x11

static void __cdecl t_pn_place(const BYTE *buf, int frame, int x, int y)
{
	t_pnCalls++;
	const short *rec = (const short *)(buf + 8 + frame * 16);
	const BYTE *px = buf + *(const int *)(rec + 2);
	for (int r = 0; r < rec[1]; r++) memcpy(t_pnBits + (y + r) * 640 + x, px + r * rec[0], rec[0]);
}
// One frame: every pixel 0x60 + row + col, but its top left pixel index 0.
static void t_pn_setup(void)
{
	memset(t_pnBits, T_PN_GROUND, sizeof t_pnBits);
	t_pnBack.w = 640; t_pnBack.h = 480; t_pnBack.pitch = 640; t_pnBack.bits = t_pnBits; t_pnBack.org = 0;
	g_back = &t_pnBack; g_primary = NULL; g_ownScroll = FALSE; g_czPass = FALSE;
	memset(t_pnSpr, 0, sizeof t_pnSpr);
	short *rec = (short *)(t_pnSpr + 8);
	rec[0] = T_PN_W; rec[1] = T_PN_H;
	*(int *)(rec + 2) = 64;
	for (int r = 0; r < T_PN_H; r++) for (int c = 0; c < T_PN_W; c++) t_pnSpr[64 + r * T_PN_W + c] = r || c ? (BYTE)(0x60 + r + c) : 0;
	int size = 8 + 4 + T_PN_W * T_PN_H * 17;
	free(t_pnHd);
	t_pnHd = calloc(1, size);
	((int *)t_pnHd)[0] = 1; ((int *)t_pnHd)[1] = 8;
	BYTE *p = t_pnHd + 8;
	((WORD *)p)[0] = T_PN_W; ((WORD *)p)[1] = T_PN_H;
	memcpy(p + 4, t_pnSpr + 64, T_PN_W * T_PN_H);
	DWORD *hd = (DWORD *)(p + 4 + T_PN_W * T_PN_H);
	for (int i = 0; i < 4 * T_PN_W * T_PN_H; i++) hd[i] = 0x00c0ffee;
	memset(g_spriteSets, 0, sizeof g_spriteSets);
	g_spriteSets[0].buf = t_pnSpr; g_spriteSets[0].data = t_pnHd; lstrcpyA(g_spriteSets[0].name, "misc_cty_seasonal");
	if (!g_sprLayer) {
		g_sprLayer = malloc((size_t)(2 * GAME_H) * (2 * MAX_W) * 4);
		g_sprShadow = malloc(MAX_W * GAME_H); g_sprValid = calloc(1, MAX_W * GAME_H);
	}
	memset(g_sprValid, 0, MAX_W * GAME_H);
	g_lateN = 0;
	o_place_sprite = t_pn_place;
	t_pnCalls = 0;
	// what the clipping blitters leave behind: place_sprite never sets them, so they must not move the stamp
	*(int *)0x0058fd50 = 7; *(int *)0x0058feac = 3;
	*(int *)0x00591524 = 1; *(int *)0x00591528 = 2;
}
static void t_pn_teardown(void)
{
	memset(g_spriteSets, 0, sizeof g_spriteSets);
	o_place_sprite = NULL;
	g_back = NULL;
	*(int *)0x0058fd50 = 0; *(int *)0x0058feac = 0;
}
static BOOL t_pn_stamped(int x, int y) { return g_sprValid[y * MAX_W + x] && g_sprLayer[(2 * y) * (2 * MAX_W) + 2 * x] == 0x00c0ffee; }

TEST(panel_place_sprite_stamps_its_hd_art_where_the_game_put_the_frame)
{
	t_pn_setup();
	h_place_sprite(t_pnSpr, 0, 478 + 3, 100);
	CHECK_EQ(t_pnCalls, 1);
	CHECK_EQ(t_pnBits[100 * 640 + 482], 0x61);   // the game's own copy ran
	int stamped = 0;
	for (int r = 0; r < T_PN_H; r++)
		for (int c = 0; c < T_PN_W; c++) {
			BOOL want = r || c;                       // index 0 is not stamped (the 1x pixel stays)
			CHECK_EQ(t_pn_stamped(481 + c, 100 + r), want);
			stamped += t_pn_stamped(481 + c, 100 + r);
		}
	CHECK_EQ(stamped, T_PN_W * T_PN_H - 1);
	CHECK(!g_sprValid[100 * MAX_W + 480] && !g_sprValid[99 * MAX_W + 481]);   // nothing around it
	CHECK(!g_sprValid[(100 - 3) * MAX_W + 481 - 7]);                           // not where the clip globals point
	t_pn_teardown();
}

// A copy that leaves one pixel as something else (the game drew over it): the stamp skips that pixel.
static void __cdecl t_pn_place_but_one(const BYTE *buf, int frame, int x, int y)
{
	t_pn_place(buf, frame, x, y);
	t_pnBits[(y + 1) * 640 + x + 1] = 0x99;
}

TEST(panel_place_sprite_stamps_only_pixels_that_match_the_frame)
{
	t_pn_setup();
	o_place_sprite = t_pn_place_but_one;
	h_place_sprite(t_pnSpr, 0, 300, 200);
	CHECK(!t_pn_stamped(301, 201));
	CHECK(t_pn_stamped(302, 201));
	CHECK(t_pn_stamped(301, 202));
	t_pn_teardown();
}

TEST(panel_place_sprite_in_the_zoomed_out_maps_pass_is_only_recorded)
{
	t_pn_setup();
	int n = g_czStampN;
	g_czPass = TRUE;
	h_place_sprite(t_pnSpr, 0, 481, 100);
	g_czPass = FALSE;
	CHECK_EQ(t_pnCalls, 1);
	CHECK_EQ(g_czStampN, n + 1);                       // replayed with the rest of that pass
	CHECK(!g_sprValid[100 * MAX_W + 482]);
	g_czStampN = n;
	t_pn_teardown();
}

TEST(panel_place_sprite_without_hd_art_changes_nothing)
{
	t_pn_setup();
	memset(g_spriteSets, 0, sizeof g_spriteSets);   // no HD set bound to this buffer (HDTiles=0, or no file)
	h_place_sprite(t_pnSpr, 0, 481, 100);
	CHECK_EQ(t_pnCalls, 1);
	CHECK(!g_sprValid[100 * MAX_W + 482]);
	t_pn_teardown();
}

TEST(panel_place_sprite_clears_the_letters_it_covers)
{
	t_pn_setup();
	BYTE *txt = calloc(640, 480);
	BYTE *keep = g_txtValid;
	g_txtValid = txt;
	memset(txt + 100 * 640 + 470, 1, 30);           // letters across the frame's first row and beyond it
	h_place_sprite(t_pnSpr, 0, 481, 100);
	CHECK(!txt[100 * 640 + 481] && !txt[100 * 640 + 485]);
	CHECK(txt[100 * 640 + 480] && txt[100 * 640 + 486]);
	memset(txt + 100 * 640 + 470, 1, 30);
	int n = g_czStampN;
	g_czPass = TRUE;                                 // the zoomed-out map's own pass: not the frame's letters
	h_place_sprite(t_pnSpr, 0, 481, 100);
	CHECK(txt[100 * 640 + 481]);
	g_czPass = FALSE;
	g_czStampN = n;
	g_txtValid = keep;
	free(txt);
	t_pn_teardown();
}

/* ---- soft edges for the panel's icons (soft_stamp) ---- */
static BYTE t_soSpr[1024];
static BYTE *t_soHd;
#define T_SO_PW 16                         // the plate: 16 x 12, all index 0x30, HD 0x00102030
#define T_SO_PH 12
#define T_SO_IW 8                          // the icon: 8 x 8, a 4 x 4 square of 0x50 in its middle, HD 0x00f0f0f0
#define T_SO_IH 8
#define T_SO_PLATE_HD 0x00102030
#define T_SO_ICON_HD 0x00f0f0f0
static BOOL t_so_icon_px(int r, int c) { return r >= 2 && r < 6 && c >= 2 && c < 6; }
static void t_so_setup(void)
{
	t_pn_setup();
	memset(t_soSpr, 0, sizeof t_soSpr);
	short *r0 = (short *)(t_soSpr + 8), *r1 = (short *)(t_soSpr + 24);
	r0[0] = T_SO_PW; r0[1] = T_SO_PH; *(int *)(r0 + 2) = 64;
	r1[0] = T_SO_IW; r1[1] = T_SO_IH; *(int *)(r1 + 2) = 64 + T_SO_PW * T_SO_PH;
	memset(t_soSpr + 64, 0x30, T_SO_PW * T_SO_PH);
	BYTE *ic = t_soSpr + 64 + T_SO_PW * T_SO_PH;
	for (int r = 0; r < T_SO_IH; r++) for (int c = 0; c < T_SO_IW; c++) ic[r * T_SO_IW + c] = t_so_icon_px(r, c) ? 0x50 : 0;
	int one0 = 4 + T_SO_PW * T_SO_PH * 17, one1 = 4 + T_SO_IW * T_SO_IH * 17;
	free(t_soHd);
	t_soHd = calloc(1, 12 + one0 + one1);
	((int *)t_soHd)[0] = 2; ((int *)t_soHd)[1] = 12; ((int *)t_soHd)[2] = 12 + one0;
	BYTE *p = t_soHd + 12;
	((WORD *)p)[0] = T_SO_PW; ((WORD *)p)[1] = T_SO_PH;
	memcpy(p + 4, t_soSpr + 64, T_SO_PW * T_SO_PH);
	for (int i = 0; i < 4 * T_SO_PW * T_SO_PH; i++) ((DWORD *)(p + 4 + T_SO_PW * T_SO_PH))[i] = T_SO_PLATE_HD;
	p = t_soHd + 12 + one0;
	((WORD *)p)[0] = T_SO_IW; ((WORD *)p)[1] = T_SO_IH;
	memcpy(p + 4, ic, T_SO_IW * T_SO_IH);
	for (int i = 0; i < 4 * T_SO_IW * T_SO_IH; i++) ((DWORD *)(p + 4 + T_SO_IW * T_SO_IH))[i] = 0xff000000 | T_SO_ICON_HD; // (opaque art, as the paks have it)
	g_spriteSets[0].buf = t_soSpr; g_spriteSets[0].data = t_soHd; g_spriteSets[0].used = 7;
	lstrcpyA(g_spriteSets[0].name, "misc_cty_seasonal_dark");
	*(int *)0x0052af94 = 3;                // GAME_MODE: the campaign; the county map (county_map_on)
	g_mapSticky = TRUE;
}
static void t_so_teardown(void)
{
	*(int *)0x0052af94 = 0;
	g_mapSticky = FALSE;
	t_pn_teardown();
}
// The plate at 500,100 and the icon on it at 504,102, as the game draws the panel (plate first)
static void t_so_draw(BOOL plate)
{
	if (plate) h_place_sprite(t_soSpr, 0, 500, 100);
	const BYTE *ic = t_soSpr + 64 + T_SO_PW * T_SO_PH;
	for (int r = 0; r < T_SO_IH; r++) for (int c = 0; c < T_SO_IW; c++) if (ic[r * T_SO_IW + c]) t_pnBits[(102 + r) * 640 + 504 + c] = ic[r * T_SO_IW + c];
	stamp_sprite(t_soSpr, 1, 504, 102);    // (as h_blit does after the game's transparent copy)
}
static DWORD t_so_hd(int x2, int y2) { return g_sprLayer[y2 * (2 * MAX_W) + x2] & 0xffffff; }

TEST(panel_soft_icon_edges_blend_into_the_plate)
{
	t_so_setup();
	t_so_draw(TRUE);
	// deep inside the icon: its art; far outside it on the plate: the plate's
	CHECK_EQ(t_so_hd(2 * 508, 2 * 105), T_SO_ICON_HD);
	CHECK_EQ(t_so_hd(2 * 500, 2 * 100), T_SO_PLATE_HD);
	// across the icon's left edge (x 506 at 1x = 2x 1012): plate, then a mix, then the icon
	DWORD out = t_so_hd(2 * 505 + 1, 2 * 105), in = t_so_hd(2 * 506, 2 * 105);
	CHECK(out != T_SO_PLATE_HD && out != T_SO_ICON_HD);   // the edge reaches past the 1x outline ...
	CHECK(in != T_SO_ICON_HD);                             // ... and into it
	CHECK((in & 0xff) > (out & 0xff));                     // getting lighter towards the icon
	// the edge outside the outline keeps the plate's 1x index, so it shows while the plate's pixel is there
	CHECK_EQ(g_sprShadow[105 * MAX_W + 505], 0x30);
	CHECK(g_sprValid[105 * MAX_W + 505]);
	CHECK_EQ(g_sprShadow[105 * MAX_W + 506], 0x50);
	t_so_teardown();
}

TEST(panel_soft_icon_stamped_again_gives_the_same_pixels)
{
	t_so_setup();
	t_so_draw(TRUE);
	static DWORD first[24 * 2 * 20 * 2];
	for (int y = 0; y < 40; y++) for (int x = 0; x < 48; x++) first[y * 48 + x] = t_so_hd(2 * 498 + x, 2 * 98 + y);
	t_so_draw(FALSE);                      // the icon again, the plate not (its edges must not harden)
	t_so_draw(FALSE);
	int same = 0;
	for (int y = 0; y < 40; y++) for (int x = 0; x < 48; x++) same += first[y * 48 + x] == t_so_hd(2 * 498 + x, 2 * 98 + y);
	CHECK_EQ(same, 40 * 48);
	t_so_draw(TRUE);                       // and the whole panel again
	same = 0;
	for (int y = 0; y < 40; y++) for (int x = 0; x < 48; x++) same += first[y * 48 + x] == t_so_hd(2 * 498 + x, 2 * 98 + y);
	CHECK_EQ(same, 40 * 48);
	t_so_teardown();
}

TEST(panel_soft_edges_only_on_the_county_maps_panel)
{
	// off the county map (and left of the panel) the icon is stamped as before: its art in its 1x outline, nothing past it
	for (int k = 0; k < 2; k++) {
		t_so_setup();
		if (k == 0) { *(int *)0x0052af94 = 0; g_mapSticky = FALSE; }
		h_place_sprite(t_soSpr, 0, k ? 300 : 500, 100);
		const BYTE *ic = t_soSpr + 64 + T_SO_PW * T_SO_PH;
		int x0 = k ? 304 : 504;
		for (int r = 0; r < T_SO_IH; r++) for (int c = 0; c < T_SO_IW; c++) if (ic[r * T_SO_IW + c]) t_pnBits[(102 + r) * 640 + x0 + c] = ic[r * T_SO_IW + c];
		stamp_sprite(t_soSpr, 1, x0, 102);
		CHECK_EQ(t_so_hd(2 * (x0 + 2), 2 * 105), T_SO_ICON_HD);       // the outline's first column: the art itself
		CHECK_EQ(t_so_hd(2 * (x0 + 1) + 1, 2 * 105), T_SO_PLATE_HD);  // just outside it: the plate
		t_so_teardown();
	}
}

TEST(panel_soft_icon_edge_only_over_the_plates_hd)
{
	t_so_setup();
	h_place_sprite(t_soSpr, 0, 500, 100);
	t_pnBits[105 * 640 + 505] = 0x99;      // something else drawn left of the icon (a letter, say)
	g_sprValid[104 * MAX_W + 505] = 0;     // and the plate's HD gone from the pixel above it
	t_so_draw(FALSE);
	CHECK_EQ(g_sprShadow[105 * MAX_W + 505], 0x30);          // left alone: still the plate's ...
	CHECK_EQ(t_so_hd(2 * 505 + 1, 2 * 105), T_SO_PLATE_HD);  // ... HD, which the 1x 0x99 no longer shows
	CHECK(!g_sprValid[104 * MAX_W + 505]);                    // nothing written where there was no plate
	t_so_teardown();
}

/* What the game draws under the open settings window goes back when it closes (ms_drawn_over). */
TEST(window_keeps_what_the_game_draws_under_it)
{
	enum { W = 160, H = 96 };
	static BYTE now[W * H], snap[W * H], under[W * H], take[W * H], letter[W * H];
	for (int i = 0; i < W * H; i++) { snap[i] = (BYTE)(10 + t_rand() % 6); under[i] = 1; letter[i] = (BYTE)(10 + t_rand() % 6); }
	memcpy(now, snap, sizeof now);
	for (int y = 40; y < 52; y++) for (int x = 40; x < 52; x++) now[y * W + x] = 99;   // a cart: left out
	CHECK_EQ(ms_drawn_over(now, W, snap, under, take, W, H), 0); CHECK_EQ(under[45 * W + 45], 1);
	memset(now, 77, sizeof now);                                                       // the whole map drawn again
	CHECK_EQ(ms_drawn_over(now, W, snap, under, take, W, H), W * H); CHECK_EQ(under[5], 77);
	memcpy(now, snap, sizeof now);                                                     // a letter, in the window's own colours
	for (int y = 16; y < 80; y++) memcpy(now + y * W + 24, letter + y * W + 24, 104);
	CHECK(ms_drawn_over(now, W, snap, under, take, W, H) > 104 * 64 * 98 / 100);
	int wrong = 0, out = 0;
	for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) {
		if (y >= 16 && y < 80 && x >= 24 && x < 128) wrong += under[y * W + x] != letter[y * W + x]; else out += under[y * W + x] != 77;
	}
	CHECK(wrong < 104 * 64 / 100); CHECK(out <= 2 * (104 + 64));                       // nothing round it but its rim
}

/* Loading a save from the menus: the 4:3 map drawn before the wide one is not shown (load_hold). */
TEST(load_hold_keeps_the_last_picture_until_the_wide_map)
{
	memset(&g_loadHold, 0, sizeof g_loadHold);
	CHECK(!load_hold(31, 2, TRUE, FALSE, 1, 1000));    // the menus: shown
	CHECK(load_hold(0, 2, TRUE, FALSE, 2, 1100));      // the map, still in the menus' mode: held
	CHECK(load_hold(0, 3, TRUE, FALSE, 3, 1200));      // the wide map not drawn yet
	CHECK(load_hold(0, 3, TRUE, TRUE, 3, 1210));       // drawn, not copied to the screen yet
	CHECK(!load_hold(0, 3, TRUE, TRUE, 4, 1220));      // there
	CHECK(!load_hold(0, 3, TRUE, FALSE, 5, 1300));     // and never again on the running map
	CHECK(!load_hold(31, 2, TRUE, FALSE, 6, 5000));    // a game started: the mode goes first
	CHECK(load_hold(0, 3, TRUE, FALSE, 7, 5100));
	CHECK(!load_hold(50, 3, TRUE, FALSE, 8, 5110));    // a window: shown at once
}
TEST(load_hold_never_freezes_the_picture)
{
	memset(&g_loadHold, 0, sizeof g_loadHold);
	CHECK(load_hold(0, 2, TRUE, FALSE, 1, 0xfffffff0u));   // (over the clock's wrap)
	CHECK(load_hold(0, 2, TRUE, FALSE, 2, 1000));
	CHECK(!load_hold(0, 2, TRUE, FALSE, 3, 2100)); CHECK(!load_hold(0, 2, TRUE, FALSE, 4, 2200));   // the limit, once
	memset(&g_loadHold, 0, sizeof g_loadHold);
	CHECK(!load_hold(0, 2, FALSE, FALSE, 1, 100));         // 4:3, or a view without a wide form: nothing to wait for
}
