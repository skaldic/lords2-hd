/* t_lanes.c - group lanes ([Game] GroupLanes): an ordered group's units planned together along one way, in lanes side
 * by side, squeezed to fewer where the ground narrows, single file on a bridge or a narrow wall walk. */

static void t_ln_on(BOOL on)
{
	o_slot = t_slot_game;
	g_fixGroupLanes = on; g_lnOn = on;
}

/* n units of group g in a block of `cols` columns from (x0, y0) (one row per `cols` units), all sent to the group's
 * destination (gx, gy), their places a block of the same shape there; each place handed out as the game's formation does. */
static void t_ln_group(int n, int cols, int x0, int y0, int g, int gx, int gy)
{
	for (int i = 1; i <= n; i++) t_unit(i, 1, x0 + (i - 1) % cols, y0 + (i - 1) / cols, g);
	GROUP_DEST_X(g) = (short)gx; GROUP_DEST_Y(g) = (short)gy;
	for (int i = 1; i <= n; i++) h_slot(gx + (i - 1) % cols, gy + (i - 1) / cols, i, g);
}

/* the cells of unit me's route in walking order (first step first) */
static int t_ln_route(int me, int *cells)
{
	int n = FIG_S(me, 0x36);
	for (int k = 0; k < n; k++) cells[k] = FIG(me)[0x38 + 2 * (n - 1 - k)] + 80 * FIG(me)[0x39 + 2 * (n - 1 - k)];
	return n;
}

/* the y where unit me's route crosses column x (-1: it doesn't) */
static int t_ln_cross_y(int me, int x)
{
	int c[200], n = t_ln_route(me, c);
	for (int k = 0; k < n; k++) if (c[k] % 80 == x) return c[k] / 80;
	return -1;
}

TEST(lanes_open_field_side_by_side)
{
	t_ln_on(TRUE);
	t_ln_group(8, 2, 10, 38, 4, 40, 38);          // 2 deep, 4 wide across the way: east along clear ground
	CHECK_EQ(g_grQLen, 8);                        // a clear line still queued: lanes plan every unit with some way to go
	gr_step();
	CHECK_EQ(g_grQLen, 0);                        // the whole group in one step
	int ys[8], distinct = 0;
	for (int i = 1; i <= 8; i++) {
		REQUIRE(FIG_S(i, 0x36) > 0);
		CHECK(t_route_legal(i) > 0);
		CHECK_EQ(FIG(i)[0x38], 40 + (i - 1) % 2); CHECK_EQ(FIG(i)[0x39], 38 + (i - 1) / 2);   // ends at its own place
		ys[i - 1] = t_ln_cross_y(i, 25);
		CHECK(ys[i - 1] >= 0);
		int k;
		for (k = 0; k < i - 1 && ys[k] != ys[i - 1]; k++) {}
		if (k == i - 1) distinct++;
	}
	CHECK_EQ(distinct, 4);                        // half way: 4 lanes side by side, 2 units in each
	CHECK_EQ(g_lnNarrow, 4);
	t_ln_on(FALSE);
}

TEST(lanes_off_leaves_the_old_rules)
{
	t_ln_on(FALSE);
	t_ln_group(8, 2, 10, 38, 4, 40, 38);
	CHECK_EQ(g_grQLen, 0);                        // a clear line: the game's own walk, as before
	t_flags(20, 30, 22, 50, FL_BLOCKED);          // a forest in the way: queued and planned the GroupMoveFix way
	t_ln_group(8, 2, 10, 38, 4, 40, 38);
	CHECK_EQ(g_grQLen, 8);
	gr_step();
	CHECK_EQ(g_grQLen, 5);                        // 3 a step, unit by unit
}

TEST(lanes_squeeze_through_a_gap)
{
	t_ln_on(TRUE);
	for (int y = 0; y < 80; y++) if (y != 39 && y != 40) BCELL(25, y)[1] |= FL_BLOCKED;   // a wall with a gap 2 wide
	t_ln_group(8, 2, 10, 38, 4, 40, 38);
	gr_step();
	CHECK_EQ(g_lnNarrow, 2);                      // 4 lanes, 2 in the gap
	int at39 = 0, at40 = 0;
	for (int i = 1; i <= 8; i++) {
		REQUIRE(FIG_S(i, 0x36) > 0);
		CHECK(t_route_legal(i) > 0);
		int y = t_ln_cross_y(i, 25);
		CHECK(y == 39 || y == 40);
		at39 += y == 39; at40 += y == 40;
	}
	CHECK(at39 >= 2 && at40 >= 2);                // both cells of the gap used
	t_ln_on(FALSE);
}

TEST(lanes_single_file_on_a_bridge)
{
	t_ln_on(TRUE);
	t_flags(20, 0, 30, 79, FL_WATER);
	for (int x = 20; x <= 30; x++) BCELL(x, 40)[1] = 0;   // a bridge one cell wide
	t_ln_group(6, 3, 10, 39, 4, 40, 39);
	gr_step();
	CHECK_EQ(g_lnNarrow, 1);
	for (int i = 1; i <= 6; i++) {
		REQUIRE(FIG_S(i, 0x36) > 0);
		CHECK(t_route_legal(i) > 0);
		CHECK_EQ(t_ln_cross_y(i, 25), 40);
	}
	t_ln_on(FALSE);
}

TEST(lanes_stay_on_a_wall_walk)
{
	t_ln_on(TRUE);
	t_height(5, 40, 70, 40, 2);                   // a wall walk one cell wide, height 2
	t_height(5, 41, 70, 41, 1);                   // the step beside it inside (a legal move, but not the wall)
	for (int i = 1; i <= 6; i++) t_unit(i, 1, 10 + i, 40, 4);   // strung out along the wall
	GROUP_DEST_X(4) = 50; GROUP_DEST_Y(4) = 40;
	for (int i = 1; i <= 6; i++) h_slot(44 + i, 40, i, 4);
	gr_step();
	CHECK_EQ(g_lnNarrow, 1);                      // 2 lanes for 6 units, but the wall has room for one
	for (int i = 1; i <= 6; i++) {
		REQUIRE(FIG_S(i, 0x36) > 0);
		int c[200], n = t_ln_route(i, c);
		for (int k = 0; k < n; k++) CHECK_EQ(c[k] / 80, 40);   // never off the wall onto the step
	}
	t_ln_on(FALSE);
}

TEST(lanes_keep_off_the_edge_the_way_hugs)
{
	t_ln_on(TRUE);
	t_flags(20, 0, 40, 37, FL_BLOCKED);           // a forest down to row 37: the straight way east runs along its edge
	t_ln_group(8, 2, 10, 38, 4, 50, 38);
	gr_step();
	CHECK_EQ(g_lnNarrow, 4);                      // the lanes shift away from the forest: still 4 beside it
	int distinct = 0, seen[8];
	for (int i = 1; i <= 8; i++) {
		CHECK(t_route_legal(i) > 0);
		int y = t_ln_cross_y(i, 30), k;
		CHECK(y >= 38);
		seen[i - 1] = y;
		for (k = 0; k < i - 1 && seen[k] != y; k++) {}
		if (k == i - 1) distinct++;
	}
	CHECK_EQ(distinct, 4);
	t_ln_on(FALSE);
}

TEST(lanes_are_the_same_every_time)
{
	static BYTE first[8][300];
	for (int run = 0; run < 2; run++) {
		t_battle_reset();
		memset((void *)0x005440e0, 0, 80 * 80 * 8);
		t_ln_on(TRUE);
		t_flags(22, 20, 26, 45, FL_BLOCKED);
		t_ln_group(8, 2, 10, 38, 4, 40, 36);
		gr_step();
		for (int i = 1; i <= 8; i++) {
			if (!run) memcpy(first[i - 1], FIG(i) + 0x38, 300);
			else CHECK(!memcmp(first[i - 1], FIG(i) + 0x38, 300));
		}
	}
	t_ln_on(FALSE);
}

TEST(lanes_fall_back_when_there_is_no_way)
{
	t_ln_on(TRUE);
	t_flags(38, 34, 44, 44, FL_WATER);            // the destination on an island
	BCELL(40, 38)[1] = 0;
	t_ln_group(8, 2, 10, 38, 4, 40, 38);
	gr_step();
	CHECK_EQ(g_grQLen, 0);                        // handed to the GroupMoveFix routes (which find none either)
	t_ln_on(FALSE);
}

TEST(lanes_of_two_groups_sent_together_lie_side_by_side)
{
	t_ln_on(TRUE);
	for (int i = 1; i <= 8; i++) t_unit(i, 1, 10 + (i - 1) % 2, 32 + (i - 1) / 2, 4);    // group 4: 4 across, rows 32-35
	for (int i = 9; i <= 16; i++) t_unit(i, 1, 5 + (i - 9) % 2, 32 + (i - 9) / 2, 5);    // group 5 right behind it
	GROUP_DEST_X(4) = 50; GROUP_DEST_Y(4) = 34; GROUP_DEST_X(5) = 50; GROUP_DEST_Y(5) = 34;   // both to one place
	for (int i = 1; i <= 16; i++) h_slot(50 + (i - 1) % 4, 30 + (i - 1) / 4, i, i <= 8 ? 4 : 5);
	gr_step();                                    // group 4
	static BYTE used4[6400];
	memset(used4, 0, sizeof used4);
	for (int i = 1; i <= 8; i++) { int c[200], n = t_ln_route(i, c); for (int k = 0; k < n; k++) used4[c[k]] = 1; }
	gr_step();                                    // group 5, a step later
	int shared = 0, half = 0;
	for (int i = 9; i <= 16; i++) {
		REQUIRE(FIG_S(i, 0x36) > 0);
		CHECK(t_route_legal(i) > 0);
		int y = t_ln_cross_y(i, 30);
		half += used4[y * 80 + 30];
		int c[200], n = t_ln_route(i, c);
		for (int k = 0; k < n; k++) if (c[k] % 80 >= 20 && c[k] % 80 <= 40) shared += used4[c[k]];
	}
	CHECK_EQ(half, 0);                            // half way, none of group 5 walks in group 4's lanes
	CHECK(shared < 8);
	t_ln_on(FALSE);
}
