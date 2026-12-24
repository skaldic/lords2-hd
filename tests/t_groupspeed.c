/* t_groupspeed.c - 1.8.0 A4 group speed ([Game] GroupSpeed) and A5 waits after chokes ([Game] ChokeWait): a group on
 * a march goes at its slowest unit's pace and its stragglers catch up; past a bridge, gate or gap its front waits
 * until 3/4 of it is through. Both off by default, single player only. */

static int t_gsSeenDelay, t_gsSeenState;
static int __cdecl t_gs_mover(int p1)   // the game's mover: what delay the unit had while it ran
{
	(void)p1; t_calls++;
	t_gsSeenDelay = FIG(FIG_CUR)[0x189]; t_gsSeenState = FIG(FIG_CUR)[0x31];
	return 1;
}

static BYTE *t_gs_march(int i, int side, int x, int y, int gx, int gy, int group, int delay)
{
	BYTE *f = t_unit(i, side, x, y, group);
	f[0x31] = ST_MARCH; f[0x189] = (BYTE)delay;
	FIG_S(i, 0x24) = (short)gx; FIG_S(i, 0x26) = (short)gy;
	return f;
}

// the switches as a battle's start takes them, the game's own mover behind the hook, JitterFix out of the way
static void t_gs_start(BOOL speed, BOOL choke)
{
	g_fixGroupSpeed = speed; g_fixChokeWait = choke;
	o_mover = t_gs_mover;
	battle_reset();
	g_fixJitter = FALSE;
}

TEST(group_speed_off_leaves_the_mover_alone)
{
	t_gs_march(1, 1, 10, 10, 30, 10, 4, 0);   // a knight and a pikeman in one group
	t_gs_march(2, 1, 10, 12, 30, 12, 4, 4);
	t_gs_start(FALSE, FALSE);
	CHECK(!g_gsOn); CHECK(!g_cwOn);
	FIG_CUR = 1;
	CHECK_EQ(h_mover(0), 1);
	CHECK_EQ(t_calls, 1);                     // the game's mover, once
	CHECK_EQ(t_gsSeenDelay, 0);               // at the knight's own speed
	CHECK_EQ(FIG(1)[0x189], 0);
	CHECK_EQ(g_gsEff[1], -1);
}

TEST(group_speed_marches_at_the_slowest_units_pace)
{
	t_gs_march(1, 1, 10, 10, 30, 10, 4, 0);   // knights
	t_gs_march(2, 1, 10, 11, 30, 11, 4, 0);
	t_gs_march(3, 1, 10, 12, 30, 12, 4, 4);   // pikemen
	t_gs_march(4, 1, 10, 13, 30, 13, 4, 2);   // archers
	t_gs_march(5, 1, 10, 20, 30, 20, 6, 0);   // a knight alone in its group
	t_gs_start(TRUE, FALSE);
	REQUIRE(g_gsOn);
	g_btick = 10; gs_track(); gs_step();
	CHECK_EQ(g_gsEff[1], 4); CHECK_EQ(g_gsEff[2], 4); CHECK_EQ(g_gsEff[4], 4);
	CHECK_EQ(g_gsEff[3], -1);                 // the slowest: its own
	CHECK_EQ(g_gsEff[5], -1);                 // a group of one: its own
	FIG_CUR = 1;
	h_mover(0);
	CHECK_EQ(t_gsSeenDelay, 4);               // the mover ran at the pikemen's pace
	CHECK_EQ(FIG(1)[0x189], 0);               // and the knight's own delay is back
	FIG(1)[0x31] = ST_CHASE;                  // chasing: its own speed
	h_mover(0);
	CHECK_EQ(t_gsSeenDelay, 0);
	CHECK_EQ(t_gsSeenState, ST_CHASE);
	FIG(1)[0x31] = ST_MARCH;
	h_mover(1);                               // (the melee handler's call: its own)
	CHECK_EQ(t_gsSeenDelay, 0);
	CHECK_EQ(t_calls, 3);
	*(int *)0x00553030 = 1; battle_reset();   // never in a multiplayer game
	CHECK(!g_gsOn);
	*(int *)0x00553030 = 0;
}

TEST(group_speed_stragglers_catch_up_and_the_front_closes_up)
{
	// one pace (archers): ways left 20, 20, 20, 30 and 10; the middle is 20
	t_gs_march(1, 1, 10, 10, 30, 10, 4, 2);
	t_gs_march(2, 1, 10, 11, 30, 11, 4, 2);
	t_gs_march(3, 1, 10, 12, 30, 12, 4, 2);
	t_gs_march(4, 1, 0, 13, 30, 13, 4, 2);    // 10 behind
	t_gs_march(5, 1, 20, 14, 30, 14, 4, 2);   // 10 in front
	t_gs_start(TRUE, FALSE);
	g_btick = 10; gs_track(); gs_step();
	CHECK_EQ(g_gsEff[1], -1); CHECK_EQ(g_gsEff[4], -1);
	CHECK_EQ(g_gsEff[5], 2 * 2 + 1);          // half the pace, never a stop
	CHECK_EQ(g_gsHalf, 1);
	// a knight behind a group of pikemen walks at its own speed until it has caught up
	t_gs_march(4, 1, 0, 13, 30, 13, 4, 0);
	t_gs_march(1, 1, 10, 10, 30, 10, 4, 4); t_gs_march(2, 1, 10, 11, 30, 11, 4, 4); t_gs_march(3, 1, 10, 12, 30, 12, 4, 4);
	t_gs_march(5, 1, 10, 14, 30, 14, 4, 4);
	g_gsHurried = 0;
	gs_step();
	CHECK_EQ(g_gsEff[4], -1);
	CHECK_EQ(g_gsHurried, 1);
	t_unit_at(4, 9, 13);                      // caught up: the group's pace again
	gs_step();
	CHECK_EQ(g_gsEff[4], 4);
	// the way left follows its route when it has one: 25 waypoints to go makes it a straggler
	BYTE *f = FIG(4);
	f[0x164] = 1; FIG_S(4, 0x36) = 25; f[0x38] = 30; f[0x39] = 13;
	gs_step();
	CHECK_EQ(g_gsEff[4], -1);
}

TEST(group_speed_blocked_units_dont_hold_the_group)
{
	t_gs_march(1, 1, 10, 10, 30, 10, 4, 0);
	t_gs_march(2, 1, 10, 11, 30, 11, 4, 0);
	t_gs_march(3, 1, 10, 12, 30, 12, 4, 4);   // a pikeman that can't get on
	t_gs_start(TRUE, FALSE);
	g_btick = 0; gs_track();
	g_btick = GS_STUCK + 20;
	t_unit_at(1, 11, 10); t_unit_at(2, 11, 11);
	gs_track(); gs_step();
	CHECK_EQ(g_gsEff[1], -1); CHECK_EQ(g_gsEff[2], -1);   // the knights go on at their own pace
	t_unit_at(3, 11, 12);                                   // it moves again: it sets the pace again
	g_btick++; gs_track(); gs_step();
	CHECK_EQ(g_gsEff[1], 4);
}

TEST(choke_map_marks_bridges_gates_and_gaps)
{
	t_flags(30, 0, 31, 79, FL_BLOCKED); BCELL(30, 40)[1] = BCELL(30, 41)[1] = BCELL(30, 42)[1] = 0;   // a gap of 3
	BCELL(31, 40)[1] = BCELL(31, 41)[1] = BCELL(31, 42)[1] = 0;
	t_flags(50, 0, 50, 79, FL_BLOCKED); for (int y = 50; y <= 55; y++) BCELL(50, y)[1] = 0;            // a gap of 6
	t_flags(0, 20, 79, 25, FL_WATER); for (int y = 20; y <= 25; y++) for (int x = 60; x <= 62; x++) BCELL(x, y)[1] = 0;   // a bridge
	cw_map();
	CHECK(g_cwNarrow[41 * 80 + 30]); CHECK(g_cwNarrow[40 * 80 + 31]);
	CHECK(g_cwNarrow[22 * 80 + 61]); CHECK(g_cwNarrow[25 * 80 + 60]);
	CHECK(!g_cwNarrow[52 * 80 + 50]);         // 6 wide is open ground
	CHECK(!g_cwNarrow[10 * 80 + 10]);
	CHECK(!g_cwNarrow[41 * 80 + 32]);         // the way out of the gap
	CHECK(!g_cwNarrow[41 * 80 + 29]);
	CHECK(!g_cwNarrow[0 * 80 + 30]);          // (a blocked cell isn't a choke)
}

// a wall 2 thick at x 30-31 with a gap of 3 at y 39-41; group 7 marches through it from x 25 to x 45
static void t_cw_field(void)
{
	t_flags(30, 0, 31, 79, FL_BLOCKED);
	for (int y = 39; y <= 41; y++) BCELL(30, y)[1] = BCELL(31, y)[1] = 0;
	for (int i = 1; i <= 4; i++) t_gs_march(i, 1, 25, 39 + (i & 1), 45, 38 + i, 7, 2);
	t_gs_start(FALSE, TRUE);
	cw_map();
}
static void t_cw_walk(int i, int x0, int x1, int y)   // one cell a step, as the mover would
{
	for (int x = x0; x <= x1; x++) { t_unit_at(i, x, y); g_btick++; cw_step(); }
}
static BOOL t_cw_centre(int i)   // at a cell centre on its march: does it wait?
{
	BYTE *f = FIG(i);
	f[0x31] = ST_MARCH; f[0x34] = 1;
	int before = t_calls;
	FIG_CUR = i;
	h_mover(0);
	return t_calls == before && f[0x31] == ST_WAIT && f[0x2f] == ST_MARCH;
}

TEST(choke_wait_front_waits_for_three_quarters)
{
	t_cw_field();
	REQUIRE(g_cwOn);
	g_btick = 1;
	t_cw_walk(1, 26, 32, 40);
	CHECK(g_cwThrough[1]);
	CHECK_EQ(g_cwEX[1], 32);
	CHECK(!t_cw_centre(1));                   // right at the way out: it walks on to leave it free
	t_cw_walk(1, 33, 35, 40);
	CHECK(t_cw_centre(1));                    // 3 cells on: it waits (1 of 4 through)
	t_cw_walk(2, 26, 33, 39);
	CHECK(t_cw_centre(1));                    // 2 of 4
	t_cw_walk(3, 26, 33, 40);
	CHECK(!t_cw_centre(1));                   // 3 of 4: the front goes on
	CHECK(g_cwReleased[1]); CHECK(g_cwReleased[2]); CHECK(g_cwReleased[3]);
	CHECK_EQ(g_cwReleases, 1);
	t_cw_walk(2, 34, 36, 39);
	CHECK(!t_cw_centre(2));                   // its groupmates that were through go on too
	CHECK(!t_cw_centre(4));                   // the last one never came through: nothing to wait for
	t_gs_start(FALSE, FALSE);                 // off: never waits
	t_cw_walk(4, 26, 36, 40);
	CHECK(!t_cw_centre(4));
}

TEST(choke_wait_ends_with_an_enemy_near_a_new_order_or_when_the_rest_dont_come)
{
	t_cw_field();
	g_btick = 1;
	t_cw_walk(1, 26, 35, 40);
	REQUIRE(t_cw_centre(1));
	t_unit(9, 2, 40, 40, 20);                 // an enemy 5 cells away
	CHECK(!t_cw_centre(1));
	CHECK(g_cwReleased[1]);
	t_unit_at(9, 70, 70);
	t_cw_field();
	g_btick = 1;
	t_cw_walk(1, 26, 35, 40);
	REQUIRE(t_cw_centre(1));
	g_btick += CW_STALL - 10;
	t_cw_walk(2, 26, 33, 39);                 // one more through: still coming, it waits on (2 of 4)
	CHECK(t_cw_centre(1));
	g_btick += CW_STALL + 1;
	CHECK(!t_cw_centre(1));                   // nobody for 5 s: the rest are stuck or went another way
	CHECK_EQ(g_cwTimeouts, 1);
	t_cw_field();
	g_btick = 1;
	t_cw_walk(1, 26, 35, 40);
	REQUIRE(t_cw_centre(1));
	for (int k = 0; k < 8 && g_btick < CW_MAX + 50; k++) {   // a trickle of the others, one every 4 s: 30 s at most
		g_btick += 328;
		g_cwThrough[2] = 1; g_cwReleased[2] = 0; g_cwEX[2] = 32; g_cwEY[2] = 39; g_cwExitT[2] = g_btick;
		if (!t_cw_centre(1)) break;
	}
	CHECK(g_btick > CW_MAX);
	CHECK(g_cwReleased[1]);
	CHECK_EQ(g_cwTimeouts, 1);
	t_cw_field();
	g_btick = 1;
	t_cw_walk(1, 26, 35, 40);
	REQUIRE(t_cw_centre(1));
	FIG_S(1, 0x24) = 60; FIG_S(1, 0x26) = 10; // a new order: the choke is forgotten
	CHECK(!t_cw_centre(1));
	CHECK(!g_cwThrough[1]);
	t_cw_field();
	g_btick = 1;
	FIG_S(1, 0x24) = 37; FIG_S(1, 0x26) = 40; // its place 2 cells on: it walks to it
	t_cw_walk(1, 26, 35, 40);
	CHECK(!t_cw_centre(1));
}

TEST(hooks_group_speed_and_choke_waits)   // [Game] GroupSpeed and ChokeWait: on as shipped, decided at a battle's start
{
	BOOL on;
	char *log = t_install(0, &on);
	if (!log) return;
	CHECK_EQ(t_count_lines(log, "group speed on, choke waits on"), 1);   // on by default
	free(log);
	CHECK(g_fixGroupSpeed); CHECK(g_fixChokeWait);
	CHECK(o_mover != NULL);
	battle_reset(); CHECK(g_gsOn); CHECK(g_cwOn);
	t_unmap_game();
	log = t_install_with(0, "[Game]\r\nGroupSpeed=0\r\nChokeWait=0\r\n", &on);
	if (!log) return;
	CHECK_EQ(t_count_lines(log, "group speed"), 0);   // both off: nothing about them
	free(log);
	CHECK(!g_fixGroupSpeed); CHECK(!g_fixChokeWait);
	CHECK(o_mover != NULL);                   // (JitterFix's hook)
	battle_reset(); CHECK(!g_gsOn); CHECK(!g_cwOn);
	t_unmap_game();
	log = t_install_with(0, "[Game]\r\nGroupSpeed=1\r\nChokeWait=1\r\nJitterFix=0\r\n", &on);
	if (!log) return;
	CHECK_EQ(t_count_lines(log, "group speed on, choke waits on"), 1);
	free(log);
	CHECK(o_mover != NULL);                   // the mover hooked for them alone
	CHECK(!g_fixJitter);
	int mp = *(int *)0x00553030;
	*(int *)0x00553030 = 0; battle_reset(); CHECK(g_gsOn); CHECK(g_cwOn);
	*(int *)0x00553030 = 1; battle_reset(); CHECK(!g_gsOn); CHECK(!g_cwOn);
	*(int *)0x00553030 = mp;
	g_fixGroupSpeed = g_fixChokeWait = FALSE;
	t_unmap_game();
}

TEST(choke_map_ignores_scattered_rocks)
{
	for (int y = 10; y < 40; y += 3) for (int x = 10; x < 40; x += 3) BCELL(x, y)[1] = FL_BLOCKED;   // strewn with rocks
	t_flags(50, 20, 51, 21, FL_BLOCKED);      // a clump of 4 beside a wall: open; one of 5 isn't
	t_flags(54, 0, 54, 79, FL_BLOCKED);
	t_flags(57, 40, 57, 44, FL_BLOCKED);
	cw_map();
	int n = 0;
	for (int y = 9; y < 41; y++) for (int x = 9; x < 41; x++) n += g_cwNarrow[y * 80 + x];
	CHECK_EQ(n, 0);
	CHECK(!g_cwNarrow[20 * 80 + 52]);
	CHECK(g_cwNarrow[42 * 80 + 55]);
}
