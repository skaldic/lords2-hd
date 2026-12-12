/* t_smallfixes.c - a player's small requests for 1.10.0: Jen's castle doors in finer steps, the battle result scroll
 * held a few seconds, the hover box kept over the zoomed-out county map. Our own code. Included by tests.c. */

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
