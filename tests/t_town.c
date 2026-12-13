/* t_town.c - the Town Center's peasants in front of its animations ([Display] TownPeasantsOnTop; h_tc_tick). Our own
 * code. Included by tests.c. A made-up Town Center: one job's places in the game's tables, a peasant sprite file in the
 * game's format with its HD set, a 640 x 480 frame, and stand-ins for the game's tick (an animation drawn as a solid
 * rectangle, as FUN_00412421 does) and for its write_sprite (which, like the real one through h_blit, stamps the HD
 * layer). */

static Surface t_tcBack;
static BYTE t_tcBits[640 * 480];
static BYTE t_tcSpr[512];                  // the game's misc_cty: frame records from byte 8, pixels after them
static BYTE *t_tcHd;                       // its HD set (count, offsets, then w, h, the 1x pixels and the 2x ones)
static int t_tcSprites;                    // write_sprite calls
static RECT t_tcAnimRect;                  // what the stand-in tick draws
static BOOL t_tcTickDrew;
#define T_TC_W 6
#define T_TC_H 8
#define T_TC_ANIM 0x77                     // the animation's solid colour
#define T_TC_GROUND 0x11

static void __cdecl t_tc_write_sprite(int buf, int frame, int x, int y)
{
	t_tcSprites++;
	const BYTE *b = (const BYTE *)(INT_PTR)buf;
	const short *rec = (const short *)(b + 8 + frame * 16);
	const BYTE *px = b + *(const int *)(rec + 2);
	for (int r = 0; r < rec[1]; r++) for (int c = 0; c < rec[0]; c++)
		if (px[r * rec[0] + c]) t_tcBits[(y + r) * 640 + x + c] = px[r * rec[0] + c];
	stamp_sprite(b, frame, x, y);          // (the real one stamps through h_blit, after the game's blit)
}
static void __cdecl t_tc_tick(void)
{
	t_tcTickDrew = TRUE;
	RECT a = t_tcAnimRect;
	for (int y = a.top; y < a.bottom; y++) memset(t_tcBits + y * 640 + a.left, T_TC_ANIM, a.right - a.left);
	if (g_tcRec) tc_note_blit(a.left, a.top, a.right - a.left, a.bottom - a.top); // (as h_blit does)
}
// Frame f (0 or 1) of the made-up peasant file: every pixel 0x40 + f + row, but its first column empty.
static void t_tc_setup(void)
{
	memset(t_tcBits, T_TC_GROUND, sizeof t_tcBits);
	t_tcBack.w = 640; t_tcBack.h = 480; t_tcBack.pitch = 640; t_tcBack.bits = t_tcBits; t_tcBack.org = 0;
	g_back = &t_tcBack; g_primary = NULL; g_ownScroll = FALSE;
	memset(t_tcSpr, 0, sizeof t_tcSpr);
	for (int f = 0; f < 2; f++) {
		short *rec = (short *)(t_tcSpr + 8 + f * 16);
		rec[0] = T_TC_W; rec[1] = T_TC_H;
		*(int *)(rec + 2) = 64 + f * T_TC_W * T_TC_H;
		for (int r = 0; r < T_TC_H; r++) for (int c = 0; c < T_TC_W; c++)
			t_tcSpr[64 + f * T_TC_W * T_TC_H + r * T_TC_W + c] = c ? (BYTE)(0x40 + f + r) : 0;
	}
	*(BYTE **)0x005530c8 = t_tcSpr;
	// its HD set, as sprite_set_bind keeps it: 2 frames, each w, h, the 1x pixels and 4 HD pixels a 1x one
	int one = 4 + T_TC_W * T_TC_H + 4 * T_TC_W * T_TC_H * 4, size = 12 + 2 * one;
	free(t_tcHd);
	t_tcHd = calloc(1, size);
	((int *)t_tcHd)[0] = 2;
	for (int f = 0; f < 2; f++) {
		int off = 12 + f * one;
		((int *)t_tcHd)[1 + f] = off;
		BYTE *p = t_tcHd + off;
		((WORD *)p)[0] = T_TC_W; ((WORD *)p)[1] = T_TC_H;
		memcpy(p + 4, t_tcSpr + 64 + f * T_TC_W * T_TC_H, T_TC_W * T_TC_H);
		DWORD *hd = (DWORD *)(p + 4 + T_TC_W * T_TC_H);
		for (int i = 0; i < 4 * T_TC_W * T_TC_H; i++) hd[i] = 0x00abcd00 + f;
	}
	memset(g_spriteSets, 0, sizeof g_spriteSets);
	g_spriteSets[0].buf = t_tcSpr; g_spriteSets[0].data = t_tcHd; lstrcpyA(g_spriteSets[0].name, "misc_cty_seasonal");
	if (!g_sprLayer) {
		g_sprLayer = malloc((size_t)(2 * GAME_H) * (2 * MAX_W) * 4);
		g_sprShadow = malloc(MAX_W * GAME_H); g_sprValid = calloc(1, MAX_W * GAME_H);
	}
	memset(g_sprValid, 0, MAX_W * GAME_H);
	g_lateN = 0;
	g_tcSprite = t_tc_write_sprite;
	o_tc_tick = t_tc_tick;
	g_tcOnTop = TRUE; g_tcClipOn = FALSE; g_tcRec = FALSE; g_tcAnimN = 0;
	t_tcSprites = 0; t_tcTickDrew = FALSE;
	*(int *)0x0057c908 = 0x40;             // the picture's top
}
static void t_tc_teardown(void)
{
	memset(g_spriteSets, 0, sizeof g_spriteSets);
	g_tcSprite = (tc_sprite_t)0x0040a21a;
	o_tc_tick = NULL;
	g_back = NULL;
	g_tcOnTop = TRUE;
}
// Job g's corner and place s's offset, and who stands there (frame + 1).
static void t_tc_place(int g, int s, int gx, int gy, int dx, int dy, int frame1)
{
	((int *)0x004d85a8)[g * 2] = gx; ((int *)0x004d85ac)[g * 2] = gy;
	((BYTE *)0x004d85e8)[s * 2] = (BYTE)dx; ((BYTE *)0x004d85e9)[s * 2] = (BYTE)dy;
	((BYTE *)0x005540a0)[g * TC_PLACES + s] = (BYTE)frame1;
}
static BYTE t_tc_px(int x, int y) { return t_tcBits[y * 640 + x]; }

TEST(town_peasant_place_from_the_games_tables)
{
	t_tc_setup();
	t_tc_place(3, 7, 100, 20, 30, 40, 5);
	int x, y, f;
	REQUIRE(tc_peasant_at(3, 7, &x, &y, &f));
	CHECK_EQ(x, 100 + 0x40 + 30 - 2);      // as FUN_00412666 / FUN_004126c9 draw it
	CHECK_EQ(y, 20 + 0x40 + 40 - 0x18);
	CHECK_EQ(f, 4);
	*(BYTE *)0x0053e9a0 = 4;               // job 3 selected (the byte holds job + 1) ...
	tc_peasant_at(3, 7, &x, &y, &f);
	CHECK_EQ(f, 4);                        // ... but not this place
	((BYTE *)0x00553040)[7] = 1;           // the place marked too: the next frame, as the game draws it
	tc_peasant_at(3, 7, &x, &y, &f);
	CHECK_EQ(f, 5);
	*(BYTE *)0x0053e9a0 = 3;               // another job selected
	tc_peasant_at(3, 7, &x, &y, &f);
	CHECK_EQ(f, 4);
	CHECK(!tc_peasant_at(3, 8, &x, &y, &f)); // nobody there
	t_tc_teardown();
}

TEST(town_peasant_frame_size_guards_like_write_sprite)
{
	t_tc_setup();
	int w, h;
	CHECK(tc_frame_size(t_tcSpr, 1, &w, &h));
	CHECK_EQ(w, T_TC_W); CHECK_EQ(h, T_TC_H);
	CHECK(!tc_frame_size(t_tcSpr, 2, &w, &h));          // no data: the game would stop with "write_sprite no data"
	*(int *)(t_tcSpr + 8 + 16 + 4) = 0x4baf1;
	CHECK(!tc_frame_size(t_tcSpr, 1, &w, &h));          // "bad data"
	CHECK(!tc_frame_size(NULL, 0, &w, &h));
	CHECK(!tc_frame_size(t_tcSpr, -1, &w, &h));
	t_tc_teardown();
}

TEST(town_peasant_cut_by_an_animation_is_drawn_again_inside_it_only)
{
	t_tc_setup();
	// a peasant at 200,100 (6 x 8), its first column empty; the animation covers its right half and lower rows
	t_tc_place(0, 0, 200 - 0x40 + 2, 100 - 0x40 + 0x18, 0, 0, 1);
	t_tc_write_sprite((int)(INT_PTR)t_tcSpr, 0, 200, 100);   // the game's own drawing when the Town Center opened
	t_tcBits[100 * 640 + 201] = 0x99;     // something on top of it, outside the animation (the cursor, say)
	t_tcAnimRect = (RECT){ 203, 104, 240, 140 };
	t_tcSprites = 0;
	memset(g_sprValid, 0, MAX_W * GAME_H);
	h_tc_tick();
	CHECK(t_tcTickDrew);
	CHECK_EQ(t_tcSprites, 1);
	CHECK(!g_tcRec && !g_tcClipOn);
	for (int r = 0; r < T_TC_H; r++)
		for (int c = 0; c < T_TC_W; c++) {
			int x = 200 + c, y = 100 + r;
			BOOL in = x >= 203 && y >= 104;
			BYTE want = in ? (c ? (BYTE)(0x40 + r) : T_TC_ANIM) : (x == 201 && y == 100 ? 0x99 : c ? (BYTE)(0x40 + r) : T_TC_GROUND);
			CHECK_EQ(t_tc_px(x, y), want);  // in front inside the rectangle; outside it, the frame as it was
			CHECK_EQ(g_sprValid[y * MAX_W + x], in && c ? 1 : 0); // the HD layer stamped only there as well
		}
	CHECK_EQ(t_tc_px(239, 139), T_TC_ANIM); // the rest of the animation untouched
	CHECK_EQ(t_tc_px(202, 108), T_TC_GROUND); // below the peasant, left of the rectangle
	t_tc_teardown();
}

TEST(town_peasants_redrawn_in_the_games_order)
{
	t_tc_setup();
	// job 1 place 0 and job 2 place 0 overlap at the same spot: job 2 is drawn later, so it stays in front
	t_tc_place(1, 0, 300 - 0x40 + 2, 50 - 0x40 + 0x18, 0, 0, 1);
	t_tc_place(2, 0, 300 - 0x40 + 2, 50 - 0x40 + 0x18, 0, 0, 2);
	t_tcAnimRect = (RECT){ 290, 40, 330, 80 };
	h_tc_tick();
	CHECK_EQ(t_tcSprites, 2);
	CHECK_EQ(t_tc_px(302, 52), 0x41 + 2);  // frame 1 (job 2) on top
	CHECK_EQ(t_tc_px(300, 52), T_TC_ANIM); // their empty column: the animation shows through
	t_tc_teardown();
}

TEST(town_peasants_away_from_the_animations_are_not_drawn)
{
	t_tc_setup();
	t_tc_place(0, 0, 10, 100, 0, 0, 1);    // far from it
	t_tc_place(0, 1, 10, 100, 60, 0, 1);   // the next place, just right of the rectangle's edge
	int x, y, f;
	tc_peasant_at(0, 1, &x, &y, &f);
	t_tcAnimRect = (RECT){ x - 20, y, x, y + 10 };   // ends where that peasant starts
	h_tc_tick();
	CHECK_EQ(t_tcSprites, 0);
	CHECK_EQ(t_tc_px(x + 1, y), T_TC_GROUND);
	t_tc_teardown();
}

TEST(town_peasants_on_top_off_is_the_original)
{
	t_tc_setup();
	t_tc_place(0, 0, 200 - 0x40 + 2, 100 - 0x40 + 0x18, 0, 0, 1);
	t_tcAnimRect = (RECT){ 190, 90, 240, 140 };
	g_tcOnTop = FALSE;
	h_tc_tick();
	CHECK(t_tcTickDrew);
	CHECK_EQ(t_tcSprites, 0);
	CHECK_EQ(g_tcAnimN, 0);                // nothing recorded either
	CHECK_EQ(t_tc_px(203, 103), T_TC_ANIM); // cut, as the original
	t_tc_teardown();
}

TEST(town_peasant_redraw_keeps_write_sprites_globals)
{
	t_tc_setup();
	t_tc_place(0, 0, 200 - 0x40 + 2, 100 - 0x40 + 0x18, 0, 0, 1);
	t_tcAnimRect = (RECT){ 190, 90, 240, 140 };
	BLOCK_X = 11; BLOCK_Y = 22; TILE_FRAME = 33; *(short *)0x005c9258 = 44; *(short *)0x005aeb70 = 55;
	h_tc_tick();
	CHECK_EQ(t_tcSprites, 1);
	CHECK_EQ(BLOCK_X, 11); CHECK_EQ(BLOCK_Y, 22); CHECK_EQ(TILE_FRAME, 33);
	CHECK_EQ(*(short *)0x005c9258, 44); CHECK_EQ(*(short *)0x005aeb70, 55);
	t_tc_teardown();
}

TEST(town_peasant_clip_keeps_late_stamps_out)
{
	// a peasant drawn again in part never waits for a palette: its first, whole drawing does already
	t_tc_setup();
	static Surface prim; static Palette pal;
	memset(&pal, 0, sizeof pal);           // a black palette: the art fits neither it nor GAME_PAL (zeroed)
	for (int i = 0; i < 768; i++) g_spriteSets[0].pal[i] = 40;
	prim.pal = &pal; g_primary = &prim;
	g_tcClipOn = TRUE; g_tcClip = (RECT){ 0, 0, 640, 480 };
	stamp_sprite(t_tcSpr, 0, 200, 100);
	CHECK_EQ(g_lateN, 0);
	g_tcClipOn = FALSE;
	stamp_sprite(t_tcSpr, 0, 200, 100);
	CHECK_EQ(g_lateN, 1);                  // (the ordinary drawing does wait)
	g_lateN = 0; g_primary = NULL;
	t_tc_teardown();
}
