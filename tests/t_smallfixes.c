/* t_smallfixes.c - a player's small requests for 1.10.0: Jen's castle doors in finer steps, the battle result scroll
 * held a few seconds, the hover box kept over the zoomed-out county map, the hold-position order, the county map's middle zoom level. Our own code. Included by tests.c. */

TEST(castle_doors_every_5000_up_to_80000)
{
	CHECK_EQ(step_next(5000, kDoorInSteps, (int)ARRAYSIZE(kDoorInSteps)), 10000);
	CHECK_EQ(step_next(10000, kDoorInSteps, (int)ARRAYSIZE(kDoorInSteps)), 15000);
	CHECK_EQ(step_next(75000, kDoorInSteps, (int)ARRAYSIZE(kDoorInSteps)), 80000);
	CHECK_EQ(step_next(80000, kDoorInSteps, (int)ARRAYSIZE(kDoorInSteps)), 100000);
	CHECK_EQ(step_next(100000, kDoorInSteps, (int)ARRAYSIZE(kDoorInSteps)), 1000);   // round again
	CHECK_EQ(step_next(20000, kDoorOutSteps, (int)ARRAYSIZE(kDoorOutSteps)), 25000);
	CHECK_EQ(step_next(100000, kDoorOutSteps, (int)ARRAYSIZE(kDoorOutSteps)), 5000);
	for (int i = 1; i < (int)ARRAYSIZE(kDoorInSteps); i++) CHECK(kDoorInSteps[i] > kDoorInSteps[i - 1]);
	for (int i = 1; i < (int)ARRAYSIZE(kDoorOutSteps); i++) CHECK(kDoorOutSteps[i] > kDoorOutSteps[i - 1]);
	CHECK(kDoorInSteps[ARRAYSIZE(kDoorInSteps) - 1] <= DOOR_MAX && kDoorOutSteps[ARRAYSIZE(kDoorOutSteps) - 1] <= DOOR_MAX);
}

TEST(battle_result_scroll_held_unless_clicked)
{
	int was = g_resultHold;
	*(int *)0x00553030 = 0;                         // single player
	*(int *)0x0057c8fc = 2; *(BYTE *)0x004eac50 = 0x2b; g_resultSince = 0; g_resultHold = 6;
	RESULT_COUNT = 4995;
	result_hold(10000);                             // the scroll opens: held
	CHECK_EQ(g_resultSince, 10000); CHECK_EQ(RESULT_COUNT, 0);
	RESULT_COUNT = 5000; result_hold(15999); CHECK_EQ(RESULT_COUNT, 0);   // still under 6 s
	*(BYTE *)0x004eac50 = 0x22; RESULT_COUNT = 300; result_hold(15000); CHECK_EQ(g_resultSince, 0);   // its video (screen 34)
	*(BYTE *)0x004eac50 = 0x2b; result_hold(15100); CHECK_EQ(g_resultSince, 15100); CHECK_EQ(RESULT_COUNT, 0);   // held from now
	g_resultSince = 10000;
	RESULT_COUNT = 0x1389; result_hold(12000); CHECK_EQ(RESULT_COUNT, 0x1389);   // a click or a key: closes at once
	RESULT_COUNT = 40; result_hold(16000); CHECK_EQ(RESULT_COUNT, 5001);     // 6 s gone: the scroll goes
	*(BYTE *)0x004eac50 = 0x13; result_hold(17000); CHECK_EQ(g_resultSince, 0);   // closed
	*(BYTE *)0x004eac50 = 0x2b; g_resultHold = 0; RESULT_COUNT = 5000;
	result_hold(20000); CHECK_EQ(RESULT_COUNT, 5000);                        // 0: the game's own
	g_resultHold = 6; g_resultSince = 0; *(int *)0x00553030 = 1; RESULT_COUNT = 5000;
	result_hold(20000); CHECK_EQ(RESULT_COUNT, 5000);                        // multiplayer: the game's own
	*(int *)0x00553030 = 0; *(int *)0x0057c8fc = 0; *(BYTE *)0x004eac50 = 0; RESULT_COUNT = 0;
	g_resultSince = 0; g_resultHold = was;
}

TEST(version_shown_on_the_main_menu_and_in_f10)
{
	BYTE screen = *(BYTE *)0x004eac50; int panel = *(int *)0x005530f0;
	*(BYTE *)0x004eac50 = 0x1f; *(int *)0x005530f0 = 1; CHECK(ver_on());     // the front panel
	*(BYTE *)0x004eac50 = 0; CHECK(!ver_on());                               // the county map
	g_scrollScreen = 0x1f; CHECK(ver_on()); g_scrollScreen = 0;              // F10's scroll being drawn over the menu
	*(BYTE *)0x004eac50 = 0x1f;
	*(int *)0x005530f0 = 4; CHECK(!ver_on());                                // a panel behind it
	*(BYTE *)0x004eac50 = 0x13; *(int *)0x005530f0 = 1; CHECK(!ver_on());    // in a game
	CHECK(!strcmp(menu_title(), "Lords II HD  " L2HD_VERSION));
	*(BYTE *)0x004eac50 = screen; *(int *)0x005530f0 = panel;
}

TEST(battle_result_video_held_on_its_last_picture)
{
	int was = g_resultHold; BYTE back = *(BYTE *)0x005169b0;
	*(int *)0x00553030 = 0; *(int *)0x0057c8fc = 2; *(BYTE *)0x004eac50 = 0x22; *(BYTE *)0x005169b0 = 0x2b;
	g_resultHold = 6; g_vidHeldSince = 0;
	CHECK(!video_held(1000, FALSE)); CHECK_EQ(g_vidHeldSince, 0);       // playing
	CHECK(video_held(2000, TRUE)); CHECK_EQ(g_vidHeldSince, 2000);      // its last picture: held
	CHECK(video_held(7999, TRUE)); CHECK(!video_held(8000, TRUE));      // 6 s: it ends, and the scroll with it
	*(BYTE *)0x004eac50 = 0x2b; CHECK(!video_held(8001, TRUE)); CHECK_EQ(g_vidHeldSince, 0);   // a click ended it
	*(BYTE *)0x004eac50 = 0x22; *(BYTE *)0x005169b0 = 0; CHECK(!video_held(9000, TRUE));       // another video (a county taken)
	*(BYTE *)0x005169b0 = 0x2b; g_resultHold = 0; CHECK(!video_held(9000, TRUE));              // 0: the game's own
	g_resultHold = 6; *(int *)0x00553030 = 1; CHECK(!video_held(9000, TRUE));                  // multiplayer: the game's own
	*(int *)0x00553030 = 0; *(int *)0x0057c8fc = 0; *(BYTE *)0x004eac50 = 0; *(BYTE *)0x005169b0 = back;
	g_vidHeldSince = 0; g_resultHold = was;
}

TEST(hover_box_found_by_its_outline)
{
	enum { SW = 100 };
	static BYTE f[SW * GAME_H];
	memset(f, 5, sizeof f);
	int w = 0, h = 0;
	CHECK(!tip_find(f, SW, 10, 20, &w, &h));                 // no box
	for (int x = 10; x < 10 + 48; x++) f[20 * SW + x] = f[(20 + 22 - 1) * SW + x] = 0x3f;
	for (int y = 20; y < 20 + 22; y++) f[y * SW + 10] = f[y * SW + 10 + 48 - 1] = 0x3f;
	CHECK(tip_find(f, SW, 10, 20, &w, &h)); CHECK_EQ(w, 48); CHECK_EQ(h, 22);
	CHECK(!tip_find(f, SW, 11, 21, &w, &h));                 // not at its corner
	CHECK(!tip_find(f, SW, -1, 20, &w, &h)); CHECK(!tip_find(f, SW, 10, GAME_H, &w, &h));
	f[(20 + 22 - 1) * SW + 10 + 48 - 1] = 5;                  // no far corner: not a box
	CHECK(!tip_find(f, SW, 10, 20, &w, &h));
}

TEST(hold_position_fights_only_an_enemy_beside_it)
{
	MP_SESSION = 0; *(int *)0x0057c8cc = 1; *(int *)0x0057c998 = 100;
	memset(g_hold, 0, sizeof g_hold); g_holdStep = 0; g_fixEngage = TRUE; g_holdOn = TRUE;
	t_unit(8, 1, 20, 20, 2);
	t_unit(9, 2, 22, 20, 3);                        // 2 cells away: an idle unit would go for it
	CHECK_EQ(hold_toggle(), 0);                     // nothing selected
	FIG(8)[0x09] = 1;                               // selected by the player
	CHECK_EQ(hold_toggle(), 1); CHECK(hold_on(2));
	g_btick = 0; engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_IDLE);                // it holds
	t_unit_at(9, 21, 20); engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_CHASE);               // one right beside it is fought
	t_unit(8, 1, 20, 20, 2); FIG(8)[0x09] = 1;
	GROUP_DEST_X(2) = 30;                           // a new order: the hold ends
	CHECK(!hold_on(2));
	t_unit(9, 2, 22, 20, 3); engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_CHASE);
	CHECK_EQ(hold_toggle(), 1); CHECK_EQ(hold_toggle(), -1); CHECK(!hold_on(2));   // H again lets it go
	CHECK_EQ(hold_toggle(), 1);
	*(int *)0x0057c998 = 5; CHECK(!hold_on(2));     // a new battle: nothing held
	CHECK_EQ(hold_toggle(), 1);
	MP_SESSION = 1; CHECK(!hold_on(2)); MP_SESSION = 0;   // single player only
	memset(g_hold, 0, sizeof g_hold);
}

/* A player's knights held at first, but left their place once the fight began: the game sends a unit whose
 * opponent fell after the nearest enemy on the field (state 8). */
TEST(hold_position_lasts_through_a_fight)
{
	MP_SESSION = 0; *(int *)0x0057c8cc = 1; *(int *)0x0057c998 = 100;
	memset(g_hold, 0, sizeof g_hold); g_holdStep = 0; g_fixEngage = TRUE; g_holdOn = TRUE; g_btick = 1000;
	t_unit(8, 1, 20, 20, 2); FIG(8)[0x09] = 1;
	t_unit(9, 2, 30, 20, 3); t_unit(10, 2, 40, 20, 3);
	CHECK_EQ(hold_toggle(), 1);
	FIG(8)[0x31] = ST_CHASE; FIG(8)[0x174] = 9;       // its opponent fell: the game's chase
	CHECK(hold_chase(8)); CHECK_EQ(FIG(8)[0x31], ST_IDLE); CHECK_EQ(FIG(8)[0x174], 0);
	*(int *)0x0052eff4 = 9;                           // after a fight, an enemy within 5 cells
	CHECK_EQ(pick_filter(PICK_AFTER_FIGHT, 5, 8, 0, 0x1201), 0);
	t_unit_at(10, 21, 20);                            // one right beside it is fought, not the far one
	FIG(8)[0x31] = ST_CHASE; FIG(8)[0x174] = 9;
	CHECK(!hold_chase(8)); CHECK_EQ(FIG(8)[0x31], ST_CHASE); CHECK_EQ(FIG(8)[0x174], 10);
	t_unit_at(10, 40, 20);
	*(BYTE *)(0x0056654a + 2 * 0x34) = 1;             // a charge ends the hold
	FIG(8)[0x31] = ST_CHASE; CHECK(!hold_chase(8)); CHECK(!g_hold[2]);
	CHECK_EQ(hold_toggle(), 1);                       // and H ends a charge
	CHECK_EQ(*(BYTE *)(0x0056654a + 2 * 0x34), 0); CHECK(hold_chase(8));
	GROUP_DEST_X(2) = 33;                             // a new order: it chases as ever
	FIG(8)[0x31] = ST_CHASE; CHECK(!hold_chase(8));
	GROUP_DEST_X(2) = 0;
	memset(g_hold, 0, sizeof g_hold);
}

static int t_clipL, t_clipR;
static void __cdecl t_clip_x(int l, int r) { t_clipL = l; t_clipR = r; }
/* The seasons left on a siege's tent: letters, clipped to the game's 640 columns, so none showed on a tent in the
 * wide map's extra columns on the left. */
TEST(map_letters_reach_the_wide_columns)
{
	clip_x_t was = o_clip_x; int off = g_off, ex = g_extra;
	o_clip_x = t_clip_x; g_off = 960; g_extra = 208;
	g_wideRedraw = TRUE; h_clip_x(0, 640); CHECK_EQ(t_clipL, -208); CHECK_EQ(t_clipR, 640);
	h_clip_x(-230, 478); CHECK_EQ(t_clipL, -230);      // the map's own limits as they are
	g_wideRedraw = FALSE; h_clip_x(0, 640); CHECK_EQ(t_clipL, 0);   // other letters as ever
	o_clip_x = was; g_off = off; g_extra = ex;
}

/* The middle level keeps the full-size art's detail: lines one art pixel wide, which the half-size picture averages
 * to plain grey, still show. */
TEST(county_map_middle_zoom_keeps_the_arts_detail)
{
	enum { N = 24 };
	BOOL tiles = g_showTiles, hp = g_czHdPal; Surface *back = g_back; LONG out = g_czOut; DWORD lut7 = g_lut[7];
	static Surface sb; static DWORD hd2[4 * N * N];
	sb.pitch = 2300; g_back = &sb;
	cz_buf v = { 0 };
	v.w = v.h = N; v.mid = TRUE; v.seq = 99999; v.hd2 = hd2;
	REQUIRE((v.pix = malloc((size_t)sb.pitch * (CZ_M + 24 + N))) != NULL);
	memset(v.pix, 7, (size_t)sb.pitch * (CZ_M + 24 + N));
	int mw = cz_mid_n(N);
	CHECK_EQ(mw, 16);
	for (int i = 0; i < 4 * mw * mw; i++) hd2[i] = (i % (2 * mw)) % 4 < 2 ? 0x1ffffff : 0x1000000;   // 2 white, 2 black
	g_lut[7] = 0x00ff00; g_showTiles = TRUE; g_czHdPal = TRUE; g_czOut = CZ_MIDDLE; g_czMidOk = FALSE;
	cz_mid_build(&v);
	CHECK(g_czMidOk);
	cz_span(&v, TW_SW, 48 + 8, 0, N);
	int lo = 255, hi = 0;
	for (int x = 4; x < N - 4; x++) { int g = g_frame2x[(48 + 8) * 2 * TW_SW + x] >> 8 & 255; lo = min(lo, g); hi = max(hi, g); }
	CHECK(lo < 40); CHECK(hi > 215);
	g_showTiles = FALSE; cz_mid_build(&v);               // HD art off: the game's own pixels
	cz_span(&v, TW_SW, 48 + 8, 0, N);
	DWORD px = g_frame2x[(48 + 8) * 2 * TW_SW + 9]; CHECK((px >> 8 & 255) > 250); CHECK((px & 255) < 5);
	g_czMidOk = FALSE; free(v.pix);
	g_back = back; g_lut[7] = lut7; g_showTiles = tiles; g_czHdPal = hp; g_czOut = out;
}

TEST(county_map_middle_zoom_shows_the_middle_two_thirds)
{
	LONG was = g_czOut;
	g_czOut = 1;                                    // out: the zoomed-out picture as it is
	CHECK_EQ(cz_src3(0, 1200), 0); CHECK_EQ(cz_src3(10, 1200), 30);
	g_czOut = CZ_MIDDLE;                            // the middle level: from a sixth in, two thirds of a pixel a pixel
	CHECK_EQ(cz_src3(0, 1200), 600);                // pixel 200 (in thirds)
	CHECK_EQ(cz_src3(3, 1200), 606);                // 3 pixels on: 2 of its own
	CHECK_EQ(cz_src3(1200 - 1, 1200) / 3, 999);     // the last: 5/6 of the way, never past its edge
	g_czOut = was;
}

TEST(difficulty_help_while_its_list_is_open)
{
	int f0 = *(int *)0x005530f0, opt = *(int *)0x0055306c, bf = *(int *)0x0057c8fc;
	*(int *)0x0057c8fc = 0; g_difHelp = TRUE;
	*(int *)0x005530f0 = 9; *(int *)0x0055306c = 4; CHECK(dif_help_on());    // the Difficulty list open
	*(int *)0x0055306c = 3; CHECK(!dif_help_on());                            // another option's list
	*(int *)0x0055306c = 4; *(int *)0x005530f0 = 2; CHECK(!dif_help_on());    // closed
	*(int *)0x005530f0 = 9; g_difHelp = FALSE; CHECK(!dif_help_on());         // DifficultyHelp=0
	g_difHelp = TRUE;
	CHECK_EQ((int)(sizeof kDifHelp / sizeof kDifHelp[0]), 7);                 // a heading, the four levels, two footnotes (battles)
	*(int *)0x005530f0 = f0; *(int *)0x0055306c = opt; *(int *)0x0057c8fc = bf;
}

// The music's feeding: whole eighths played since the last one filled, round the end of the buffer too.
TEST(music_feed_counts_the_eighths_played)
{
	CHECK_EQ(stream_behind(86400, 0, 737280, 92160), 0);       // inside the one to fill next
	CHECK_EQ(stream_behind(92160, 0, 737280, 92160), 1);
	CHECK_EQ(stream_behind(572164, 0, 737280, 92160), 6);      // as after a song that began where the last one stopped
	CHECK_EQ(stream_behind(7684, 645120, 737280, 92160), 1);   // round the end
	CHECK_EQ(stream_behind(5, 0, 0, 0), 0);                    // no buffer yet
}

/* A widened painting on every screen shape: one unbroken picture, the game's columns over their own part of it, nothing
 * outside the art. The greatest nobles' painted frame (cutL, cutR) stays whole at the edges, and only it breaks off. */
TEST(room_art_stays_one_picture_on_every_screen_shape)
{
	static const int extras[] = { 208, 214, 128, 112, 64 };   /* 16:9, the whole art, 16:10, 3:2 and narrower */
	int bad = 0, frame = 0;
	for (int framed = 0; framed < 2; framed++) for (int e = 0; e < 5; e++) {
		int ex = g_room.extra = extras[e], w = 640 + ex, fl = framed ? 24 : 0, fr = framed ? 19 : 0;
		g_room.w = 854; g_room.cutL = fl; g_room.cutR = 640 - fr; g_room.floorY = framed ? 428 : 480; g_room.barY = 480;
		for (int y = 0; y < 480; y += 53)
			for (int x = 0; x < w; x++) {
				int art, g = room_col(x, y, &art), inFrame = y < 428 && (x < fl || x >= w - fr);
				bad += g != (x >= ex / 2 && x < ex / 2 + 640 ? x - ex / 2 : -1);
				if (inFrame) frame += art != (x < fl ? x : 854 - (w - x));
				else bad += art != x - ex / 2 + 107 || art < 0 || art >= 854;
			}
	}
	memset(&g_room, 0, sizeof g_room);
	CHECK_EQ(bad, 0);
	CHECK_EQ(frame, 0);
}
