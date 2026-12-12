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
	RESULT_COUNT = 0x1389; result_video_end(300); CHECK_EQ(RESULT_COUNT, 300);   // its end: not a click
	*(BYTE *)0x004eac50 = 0x2b; result_hold(15100); CHECK_EQ(g_resultSince, 15100); CHECK_EQ(RESULT_COUNT, 0);   // held from now
	RESULT_COUNT = 0x1389; result_video_end(5001); CHECK_EQ(RESULT_COUNT, 0x1389);   // (already over: left)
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
