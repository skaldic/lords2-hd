/* t_battle.c - tier 2: the battle fixes on a made-up battlefield in fake game memory. Our own code. Included by
 * tests.c. Each test starts with the battlefield empty and flat, no figures, every battle fix on, single player. */

/* ================================ walking distances (dm_*: by the game's movement rules) */

static void t_clear_flags(void) { for (int c = 0; c < 6400; c++) ((BYTE *)0x005440e1)[c * 8] = 0; }

TEST(distance_open_field)
{
	t_unit(1, 1, 10, 10, 1);
	CHECK_EQ(dm_from(1, 10 * 80 + 20), 10);    // straight
	CHECK_EQ(dm_from(1, 15 * 80 + 15), 5);     // diagonal steps count one
	dm_from(1, -1);                            // the whole map
	CHECK_EQ(g_dscratch[79 * 80 + 79], 69);
	CHECK_EQ(g_dscratch[10 * 80 + 10], 0);
}

TEST(distance_round_walls_and_through_nothing_else)
{
	t_unit(1, 1, 10, 10, 1);
	t_flags(15, 0, 15, 79, FL_BLOCKED);
	BCELL(15, 40)[1] = 0;                      // one gap
	CHECK_EQ(dm_from(1, 10 * 80 + 20), 60);    // down to the gap and back up
	static const BYTE stops[] = { FL_BLOCKED, FL_WATER, FL_GATE, FL_SIEGE };
	for (int i = 0; i < 4; i++) {
		t_clear_flags();
		t_flags(15, 0, 15, 79, stops[i]);
		CHECK_EQ(dm_from(1, 10 * 80 + 20), DM_FAR);
	}
	t_clear_flags();
	t_flags(15, 0, 15, 79, FL_MOAT);           // moats are crossed (the game fills them)
	CHECK_EQ(dm_from(1, 10 * 80 + 20), 10);
}

TEST(distance_height_steps)
{
	int a = 10 * 80 + 10, b = 10 * 80 + 11;
	t_height(10, 10, 10, 10, 0);
	t_height(11, 10, 11, 10, 1); CHECK(dm_height_ok(a, b));    // one level up
	t_height(11, 10, 11, 10, 2); CHECK(!dm_height_ok(a, b));   // two: a cliff
	CHECK(!dm_height_ok(b, a));                                 // and down it
	t_height(11, 10, 11, 10, 5); CHECK(dm_height_ok(a, b));    // level 5 is entered from any level
	CHECK(!dm_height_ok(b, a));                                 // but not left two levels down
	t_height(10, 10, 10, 10, 4); CHECK(dm_height_ok(a, b) && dm_height_ok(b, a));
	// a plateau two levels up, reached only by a ramp of level 1 on its far side
	t_unit(1, 1, 10, 40, 1);
	t_height(20, 30, 40, 50, 2);
	t_height(41, 39, 41, 41, 1);
	int d = dm_from(1, 40 * 80 + 30);
	CHECK(d != DM_FAR && d > 30);               // round to the ramp, not straight up
}

TEST(distance_to_a_target_counts_its_own_cell)
{
	t_unit(1, 1, 10, 10, 1);
	t_unit(2, 2, 20, 10, 2);
	BCELL(20, 10)[1] = FL_GATE;                 // the enemy stands on a cell a walk can't enter (a gate)
	CHECK_EQ(dm_dist(2, 1), 10);                // reached from the cell beside it
	CHECK_EQ(dm_dist(0, 1), DM_FAR);
	CHECK_EQ(dm_dist(0x51, 1), DM_FAR);
	FIG(2)[0x2c] = 0;                           // an empty slot
	CHECK_EQ(dm_dist(2, 1), DM_FAR);
}

TEST(distance_depth_cap)
{
	t_unit(1, 1, 10, 10, 1);
	g_dmMaxDepth = 3;
	CHECK_EQ(dm_from(1, 10 * 80 + 13), 3);
	CHECK_EQ(dm_from(1, 10 * 80 + 15), DM_FAR);
	g_dmMaxDepth = 0x7fff;
}

TEST(target_pick_by_walking_distance)
{
	t_unit(1, 1, 10, 40, 1);
	t_unit(2, 2, 14, 40, 2);                    // 4 cells away, behind a wall
	t_unit(3, 2, 10, 48, 3);                    // 8 cells away, open ground
	t_flags(12, 20, 12, 60, FL_BLOCKED);
	CHECK_EQ(dm_pick(1), 3);
	t_clear_flags();
	CHECK_EQ(dm_pick(1), 2);
}

TEST(target_pick_rules)
{
	t_unit(1, 1, 20, 20, 1);
	t_unit(2, 2, 25, 20, 2);                    // foot soldier, 5 steps
	t_archer(3, 2, 28, 20, 3);                  // archer, 8 steps: counts as 4
	CHECK_EQ(dm_pick(1), 3);
	FIG(3)[0x31] = ST_DYING;                    // dying ones are skipped
	CHECK_EQ(dm_pick(1), 2);
	FIG(3)[0x31] = ST_IDLE; FIG(3)[0x12] = 7;   // so are siege engines
	CHECK_EQ(dm_pick(1), 2);
	FIG(3)[0x12] = 1; FIG(3)[0x2c] = 1;         // and friends
	CHECK_EQ(dm_pick(1), 2);
	g_cAvoid[1][0] = 2; g_cAvoidUntil[1][0] = 100; g_btick = 50;   // just given up on: ignored for a while
	CHECK_EQ(dm_pick(1), 0);
	g_btick = 100;
	CHECK_EQ(dm_pick(1), 2);
	t_unit(4, 2, 26, 20, 4);                    // 6 steps but already crowded (+2 per chaser)
	FIG(2)[0x175] = 1;
	CHECK_EQ(dm_pick(1), 2);                    // 5 + 1 = 6: a tie keeps the first
	FIG(2)[0x175] = 2;
	CHECK_EQ(dm_pick(1), 4);                    // 5 + 2 = 7 > 6
}

/* ================================ Mop-Up */

TEST(mopup_target_hook)
{
	t_unit(1, 1, 20, 20, 1);
	t_unit(2, 2, 25, 20, 2);
	FIG_CUR = 1;
	t_stub_ret = 77;
	CHECK_EQ(h_target(), 2);
	CHECK_EQ(*(int *)0x0056d5d0, 2);
	CHECK_EQ(FIG(2)[0x175], 2);                 // one more chaser on it
	CHECK_EQ(t_calls, 0);
	g_fixMopUp = FALSE;                         // off: the game's own pick
	CHECK_EQ(h_target(), 77);
	g_fixMopUp = TRUE;
	MP_SESSION = 1;                             // multiplayer: the game's own (battle fixes are single player only)
	CHECK_EQ(h_target(), 77);
	MP_SESSION = 0;
	g_dmFullThisStep = DM_FULL_PER_STEP;       // over this step's search cap: the game's quick pick
	CHECK_EQ(h_target(), 77);
	g_dmFullThisStep = 0;
	FIG(1)[0x16a] = 1;                          // archers keep the game's pick
	CHECK_EQ(h_target(), 77);
}

TEST(mopup_lets_go_of_a_fallen_target)
{
	t_unit(1, 1, 20, 20, 3);
	t_unit(2, 2, 21, 20, 4);
	GROUP_HUNTING(3) = 1;
	FIG(1)[0x31] = ST_CHASE; FIG(1)[0x174] = 2;
	FIG(2)[0x31] = ST_DYING;
	FIG_CUR = 1;
	h_chase();
	CHECK_EQ(FIG(1)[0x174], 0);                 // let go, so the game's own search picks the next one
	CHECK_EQ(t_calls, 1);
	FIG(1)[0x174] = 2; GROUP_HUNTING(3) = 0;    // not hunting: as the game
	h_chase();
	CHECK_EQ(FIG(1)[0x174], 2);
	GROUP_HUNTING(3) = 1; FIG(2)[0x31] = ST_MELEE;   // a live target is kept
	h_chase();
	CHECK_EQ(FIG(1)[0x174], 2);
}

TEST(mopup_gives_up_on_an_unreachable_target)
{
	t_unit(16, 1, 20, 20, 3);
	t_unit(2, 2, 40, 40, 4);
	t_flags(38, 38, 42, 42, FL_WATER);
	BCELL(40, 40)[1] = 0;                       // on an island
	FIG(16)[0x31] = ST_CHASE; FIG(16)[0x174] = 2;
	g_btick = 0; chase_progress(16);
	g_btick = 160; chase_progress(16);
	CHECK_EQ(FIG(16)[0x174], 2);                // not yet two seconds
	g_btick = 176; chase_progress(16);
	CHECK_EQ(FIG(16)[0x174], 0);
	CHECK_EQ(g_cAvoid[16][0], 2);
	CHECK_EQ(g_cAvoidUntil[16][0], 176 + 328);
}

TEST(mopup_keeps_chasing_a_far_target)
{
	t_unit(16, 1, 10, 20, 3);
	t_unit(2, 2, 40, 20, 4);                    // 30 steps, keeping its distance
	FIG(16)[0x31] = ST_CHASE; FIG(16)[0x174] = 2;
	for (g_btick = 0; g_btick <= 800; g_btick += 16) chase_progress(16);
	CHECK_EQ(FIG(16)[0x174], 2);
}

/* ================================ reading the battlefield (crossings) */

/* a river across the map at rows 39-41, a bridge 2 cells wide at x 20-21 and a wide ford at the east edge */
static void t_river(void)
{
	t_flags(0, 39, 79, 41, FL_WATER);
	for (int y = 39; y <= 41; y++) { BCELL(20, y)[1] = 0; BCELL(21, y)[1] = 0; for (int x = 75; x <= 79; x++) BCELL(x, y)[1] = 0; }
	t_unit(1, 1, 20, 30, 1);
	t_unit(2, 2, 20, 60, 2);
}
TEST(map_finds_the_bridge_and_the_way_round)
{
	t_river();
	map_read();
	REQUIRE(g_ncross == 1);                     // the ford is 5 wide and at the map's edge: open ground
	map_cross *m = &g_cross[0];
	CHECK(m->x == 20 || m->x == 21); CHECK_EQ(m->y, 40);
	CHECK_EQ(m->width, 2); CHECK_EQ(m->cells, 6); CHECK_EQ(m->water, 1);
	CHECK(m->detour > 90);                      // round by the ford
	CHECK_EQ(g_mapSide[0], 1); CHECK_EQ(g_mapSide[1], 2);
	CHECK_EQ(m->dist[0], 9); CHECK_EQ(m->dist[1], 19);
	for (int y = 39; y <= 41; y++) for (int x = 75; x <= 79; x++) BCELL(x, y)[1] = FL_WATER;
	map_read();                                 // no ford: the only way
	REQUIRE(g_ncross == 1);
	CHECK_EQ(g_cross[0].detour, -1);
}
TEST(map_open_field_and_short_detours_are_no_crossings)
{
	t_unit(1, 1, 10, 10, 1);
	map_read();
	CHECK_EQ(g_ncross, 0);
	t_flags(30, 30, 34, 31, FL_BLOCKED);        // two small blocks with a gap: round them is a few steps
	t_flags(37, 30, 41, 31, FL_BLOCKED);
	map_read();
	CHECK_EQ(g_ncross, 0);
}
TEST(map_a_gap_in_a_line_of_stakes)
{
	t_flags(0, 50, 79, 50, FL_BLOCKED);
	BCELL(40, 50)[1] = 0;                       // one cell wide, the only way through
	t_unit(1, 1, 40, 45, 1);
	map_read();
	REQUIRE(g_ncross == 1);
	CHECK_EQ(g_cross[0].width, 1); CHECK_EQ(g_cross[0].water, 0); CHECK_EQ(g_cross[0].detour, -1);
	CHECK_EQ(g_cross[0].dist[0], 5); CHECK_EQ(g_cross[0].dist[1], -1);   // no side 2 on the field
}
TEST(map_watch_tells_who_holds_the_bridge)
{
	t_river();
	map_read();
	REQUIRE(g_ncross == 1);
	g_btick = 0; map_watch();
	CHECK_EQ(g_cross[0].holder, 0);
	t_unit(3, 1, 20, 37, 1);                    // yours, 2 cells from it
	g_btick = 100; map_watch();
	CHECK_EQ(g_cross[0].holder, 0);             // looked at every 200 steps
	g_btick = 200; map_watch();
	CHECK_EQ(g_cross[0].holder, 1);
	t_unit(4, 2, 21, 43, 2);
	g_btick = 400; map_watch();
	CHECK_EQ(g_cross[0].holder, 3);             // fought over
	FIG(3)[0x31] = ST_DYING;
	g_btick = 600; map_watch();
	CHECK_EQ(g_cross[0].holder, 2);
}

/* an archer 8 cells away behind a wall with a gap 20 cells down (a walk of about 40), and a foot soldier 30
 * cells away on open ground: the archer counts half, so the original pick took it */
static void t_far_field(int delay)
{
	t_unit(16, 1, 20, 40, 3); FIG(16)[0x189] = (BYTE)delay;
	t_archer(2, 2, 28, 40, 4);
	t_unit(3, 2, 20, 70, 5);
	t_flags(25, 0, 25, 59, FL_BLOCKED);
}
TEST(far_targets_only_for_fast_units)
{
	t_far_field(4);                             // pikemen: a walk over twice the straight line + 10 is too far
	CHECK_EQ(dm_pick(16), 3);
	t_far_field(3); CHECK_EQ(dm_pick(16), 3);   // swordsmen
	t_far_field(2); CHECK_EQ(dm_pick(16), 3);   // peasants
	t_far_field(1); CHECK_EQ(dm_pick(16), 2);   // macemen go round (up to 60)
	t_far_field(0); CHECK_EQ(dm_pick(16), 2);   // knights
	t_far_field(4); FIG(3)[0x2c] = 0;           // nothing nearer: the far one still
	CHECK_EQ(dm_pick(16), 2);
}
TEST(far_target_swapped_for_one_within_reach)
{
	t_far_field(4);
	FIG(16)[0x31] = ST_CHASE; FIG(16)[0x174] = 2; FIG(16)[0x164] = 1;   // the game's straight-line pick
	g_btick = 0; chase_progress(16);
	CHECK_EQ(FIG(16)[0x174], 3);
	CHECK_EQ(FIG(16)[0x164], 0);                // plans its way anew
	CHECK_EQ(FIG(3)[0x175], 2);
	t_far_field(0);                             // knights keep it
	FIG(16)[0x31] = ST_CHASE; FIG(16)[0x174] = 2; g_cTarget[16] = 0;
	g_btick = 16; chase_progress(16);
	CHECK_EQ(FIG(16)[0x174], 2);
	t_far_field(4);                             // over this step's search cap: tried again later
	FIG(16)[0x31] = ST_CHASE; FIG(16)[0x174] = 2; g_cTarget[16] = 0; g_dmFullThisStep = DM_FULL_PER_STEP;
	g_btick = 32; chase_progress(16);
	CHECK_EQ(FIG(16)[0x174], 2);
	g_dmFullThisStep = 0;
}

TEST(mopup_wakes_idle_hunters)
{
	g_fixEngage = FALSE;
	t_unit(16, 1, 20, 20, 3);
	t_unit(2, 2, 30, 20, 4);
	GROUP_HUNTING(3) = 1;
	FIG_CUR = 16; g_btick = 0;
	h_idle();
	CHECK_EQ(t_calls, 1);                       // the game's idle step ran first
	CHECK_EQ(FIG(16)[0x31], ST_CHASE);
	t_unit(16, 1, 20, 20, 5);                   // a group not on Mop-Up stays idle
	h_idle();
	CHECK_EQ(FIG(16)[0x31], ST_IDLE);
}

static void __cdecl t_select_regroups(unsigned player)   // the game making a new group 9 of figures 1 and 2
{
	(void)player; t_calls++;
	FIG_S(1, 0x178) = 9; FIG_S(2, 0x178) = 9;
}
TEST(mopup_survives_a_new_selection)
{
	t_unit(1, 1, 20, 20, 3);
	t_unit(2, 1, 21, 20, 3);
	GROUP_HUNTING(3) = 1;
	o_select = t_select_regroups;
	h_select(0);
	CHECK_EQ(GROUP_HUNTING(9), 1);
	FIG_S(1, 0x178) = 3; FIG_S(2, 0x178) = 3; GROUP_HUNTING(9) = 0;
	g_fixMopUp = FALSE;
	h_select(0);
	CHECK_EQ(GROUP_HUNTING(9), 0);
}

/* ================================ idle units engage (EngageFix) */

TEST(engage_a_close_enemy)
{
	t_unit(8, 1, 20, 20, 2);
	t_unit(9, 2, 22, 20, 3);
	g_btick = 0;
	engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_CHASE);
	CHECK_EQ(FIG(8)[0x174], 9);
	CHECK_EQ(g_eTarget[8], 9);
}

TEST(engage_range_by_kind)
{
	t_unit(8, 1, 20, 20, 2);
	t_unit(9, 2, 24, 20, 3);                    // 4 cells: too far for a foot soldier
	engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_IDLE);
	FIG(8)[0x12] = 6;                           // a knight reaches 4
	engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_CHASE);
	t_unit(8, 1, 20, 20, 2);
	t_archer(9, 2, 25, 20, 3);                  // enemy archers shooting at it: 5
	engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_CHASE);
}

TEST(engage_never_past_the_leash)
{
	t_unit(8, 1, 20, 20, 2);
	g_btick = 0; engage_idle(8);                // its place: 20,20
	t_unit_at(8, 24, 20);                       // pushed 4 cells on, idle every step since
	for (g_btick = 1; g_btick < 8; g_btick++) engage_idle(8);
	t_unit(9, 2, 27, 20, 3);                    // 3 from it, 7 from its place
	engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_IDLE);
	t_unit_at(9, 25, 22);                       // 5 from its place: fair game
	g_btick = 16;
	for (unsigned t = 9; t <= 16; t++) { g_btick = t; engage_idle(8); }
	CHECK_EQ(FIG(8)[0x31], ST_CHASE);
}

TEST(engage_at_most_two_on_one_enemy)
{
	t_unit(8, 1, 20, 20, 2);
	t_unit(10, 1, 20, 22, 2); t_unit(11, 1, 20, 18, 2);
	t_unit(9, 2, 22, 20, 3);
	g_eTarget[10] = 9; g_eTarget[11] = 9;
	engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_IDLE);            // two of ours are on it already
	FIG(9)[0x31] = ST_MELEE;                    // locked in a fight: no bait in that
	engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_CHASE);
	t_unit(8, 1, 20, 20, 2); g_eTarget[10] = 9; g_eTarget[11] = 9;
	FIG(9)[0x31] = ST_IDLE; t_unit_at(9, 21, 20);   // right beside it
	engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_CHASE);
}

TEST(engage_only_with_the_odds)
{
	t_unit(8, 1, 20, 20, 2); FIG_S(8, 0x1a0) = 30;                 // our pikemen, 30 men
	t_unit(9, 2, 22, 20, 3); FIG_S(9, 0x1a0) = 30;                 // two enemy units, 60 men
	t_unit(10, 2, 23, 21, 3); FIG_S(10, 0x1a0) = 30;
	g_btick = 0;
	engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_IDLE);                                // outnumbered: holds its ground
	t_unit(11, 1, 20, 22, 2); FIG_S(11, 0x1a0) = 30;               // a friend 2 cells from the enemy: 60 to 60
	engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_CHASE);
	t_unit(8, 1, 20, 20, 2); FIG_S(8, 0x1a0) = 30; FIG_S(11, 0x1a0) = 0;
	t_archer(10, 2, 23, 21, 3); FIG_S(10, 0x1a0) = 30;             // archers count half: 30 to 45
	engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_IDLE);
	FIG_S(10, 0x1a0) = 0;                                           // 30 to 30: it goes
	engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_CHASE);
	t_unit(8, 1, 20, 20, 2); FIG_S(8, 0x1a0) = 30; FIG_S(10, 0x1a0) = 90;
	t_unit_at(9, 21, 20);                                           // right beside it: fought whatever the odds
	engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_CHASE);
}

TEST(engage_holds_the_line_next_to_an_obstacle)
{
	t_unit(8, 1, 20, 20, 2);                                        // pikemen in a gap, stakes beside them
	t_flags(19, 21, 19, 21, FL_BLOCKED);
	t_unit(9, 2, 23, 20, 3);                                        // a lone knight 3 cells off
	g_btick = 0;
	engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_IDLE);                                // they stay in the gap
	t_unit_at(9, 21, 20);                                           // right beside them: fought
	engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_CHASE);
	BCELL(19, 21)[1] = 0;                                           // in the open: they go for one 3 cells off
	t_unit(8, 1, 20, 20, 2); t_unit_at(9, 23, 20);
	engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_CHASE);
}

TEST(engage_the_whole_formation_holds_by_an_obstacle)
{
	t_unit(10, 1, 20, 20, 2);                                       // a pikeman beside the stakes...
	t_flags(19, 21, 19, 21, FL_BLOCKED);
	t_unit(8, 1, 21, 20, 2);                                        // ...and its neighbour in the open
	t_unit(9, 2, 24, 20, 3);                                        // an enemy 3 cells from the neighbour
	g_btick = 0;
	engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_IDLE);                                // the formation holds
	FIG_S(10, 0x178) = 4; FIG_S(8, 0x178) = 2;                      // the one at the stakes in another group
	engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_CHASE);                               // nothing holds this one
	BCELL(19, 21)[1] = 0;
}

TEST(archers_back_up_a_fight_of_their_side)
{
	t_archer(8, 1, 20, 20, 2);
	t_unit(9, 2, 23, 20, 3);                                        // the nearest enemy, standing
	t_unit(10, 2, 26, 20, 4); FIG(10)[0x31] = ST_MELEE;             // fighting our pikeman 11
	t_unit(11, 1, 27, 20, 5); FIG(11)[0x31] = ST_MELEE;
	FIG(10)[0x17e] = 11; FIG(11)[0x17e] = 10;
	CHECK_EQ(support_target(8, 8), 10);                             // it shoots the one fighting ours
	CHECK_EQ(support_target(8, 5), 0);                              // out of range: the game's pick
	FIG(10)[0x17e] = 9;                                             // in a fight, but not with one of ours
	CHECK_EQ(support_target(8, 8), 0);
}

TEST(player_groups_reform_only_after_an_order)
{
	g_fixGroupMove = TRUE;
	GRP_B(11, 0x01) = 1; GRP_B(11, 0x13) = 0;                       // your archers, no order since
	CHECK_EQ(reform_filter(11, 1), 0);                              // left where you put them
	GRP_B(11, 0x13) = 1;                                            // just ordered: the order's formation
	CHECK_EQ(reform_filter(11, 1), 1);
	GRP_B(3, 0x01) = 0; GRP_B(3, 0x13) = 0;                         // the computer's group: as the game
	CHECK_EQ(reform_filter(3, 1), 1);
	g_fixGroupMove = FALSE; GRP_B(11, 0x13) = 0;                    // fix off: as the game
	CHECK_EQ(reform_filter(11, 1), 1);
	GRP_B(11, 0x01) = 0;
}

static void __cdecl t_select_forms_up(unsigned player)   // the game: a box selection makes your group 9, forming up in 20 steps
{
	(void)player; t_calls++;
	GRP_B(9, 0x00) = 1; GRP_B(9, 0x01) = 1; GRP_S(9, 0x14) = 20;
}
TEST(a_box_selection_brings_your_units_together)
{
	g_fixGroupMove = TRUE; g_fixMopUp = FALSE;
	GRP_B(11, 0x01) = 1; GRP_S(11, 0x14) = 20;                      // another group of yours whose timer is at 20 anyway
	o_select = t_select_forms_up;
	h_select(0);
	CHECK_EQ(t_calls, 1);
	CHECK_EQ(reform_filter(9, 1), 1);                               // the selection's form-up goes through
	CHECK_EQ(reform_filter(9, 1), 0);                               // once: the next ones, 500 steps on, don't
	CHECK_EQ(reform_filter(11, 1), 0);                              // a group the selection didn't touch stays put
	GRP_S(9, 0x14) = 400; g_fixGroupMove = FALSE;                   // fix off: nothing marked, the game's answer
	h_select(0);
	CHECK_EQ(reform_filter(9, 0), 0);
	CHECK_EQ(reform_filter(9, 1), 1);
}

TEST(archers_shoot_instead_of_chasing_after_a_fight)
{
	g_fixEngage = TRUE;
	t_archer(8, 1, 20, 20, 2);
	t_unit(9, 2, 24, 20, 3);                                        // an enemy 4 cells off after the fight
	t_unit(12, 1, 30, 30, 6);                                       // a pikeman of ours
	CHECK_EQ(pick_filter(PICK_AFTER_FIGHT, 5, 8, 0, 0x1201), 0);     // the archer: no chase, it stands
	CHECK_EQ(pick_filter(PICK_AFTER_FIGHT, 5, 12, 0, 0x1201), 0x1201);   // a soldier: the game's answer
	CHECK_EQ(pick_filter((void *)0x0048c9e7, 40, 8, 0, 0x1201), 0x1201); // the AI's fire order: untouched
	t_unit(10, 2, 26, 20, 4); FIG(10)[0x31] = ST_MELEE;             // the shot: an enemy fighting ours
	t_unit(11, 1, 27, 20, 5); FIG(11)[0x31] = ST_MELEE; FIG(10)[0x17e] = 11;
	CHECK_EQ(pick_filter(PICK_SHOT, 8, 8, 0, 0x1201), 1);
	CHECK_EQ(*(int *)0x0052eff4, 10);
	g_fixEngage = FALSE;
	CHECK_EQ(pick_filter(PICK_AFTER_FIGHT, 5, 8, 0, 0x1201), 0x1201);   // fix off: the game as it was
}

TEST(engage_counts_the_column_behind_the_first_enemy)
{
	t_unit(8, 1, 20, 20, 2); FIG_S(8, 0x1a0) = 30;                 // two of our pikemen at a gap, 60 men
	t_unit(11, 1, 20, 21, 2); FIG_S(11, 0x1a0) = 30;
	t_unit(9, 2, 23, 20, 3); FIG_S(9, 0x1a0) = 30;                 // the head of a column 3 cells off
	t_unit(10, 2, 27, 20, 3); FIG_S(10, 0x1a0) = 30;               // the next 4 cells behind it
	t_unit(12, 2, 28, 21, 3); FIG_S(12, 0x1a0) = 30;               // and 5 behind: 60 to 90
	g_btick = 0;
	engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_IDLE);                                // they hold the gap
	t_unit_at(10, 40, 20); t_unit_at(12, 40, 22);                  // the head alone: 60 to 30
	engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_CHASE);
}

TEST(engage_skips_walls_the_dying_and_siege)
{
	t_unit(8, 1, 20, 20, 2);
	t_unit(9, 2, 22, 20, 3);
	BCELL(20, 20)[4] = 1;                       // on a wall
	engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_IDLE);
	BCELL(20, 20)[4] = 0;
	FIG(9)[0x31] = ST_DYING;
	engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_IDLE);
	FIG(9)[0x31] = ST_IDLE; FIG(9)[0x12] = 7;
	engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_IDLE);
	FIG(9)[0x12] = 1;
	t_flags(21, 0, 21, 79, FL_WATER);           // across a river
	engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_IDLE);
}

static void t_engaged(int me, int ax, int ay, int target)   // me engaged target from its place ax,ay
{
	g_eTarget[me] = target; FIG(me)[0x174] = (BYTE)target; FIG(me)[0x31] = ST_CHASE;
	g_eAnchorX[me] = (short)ax; g_eAnchorY[me] = (short)ay; g_eAnchorOk[me] = 1;
	g_eBestD[me] = 99; g_eSince[me] = g_btick;
}
TEST(engage_chase_leash)
{
	t_unit(8, 1, 25, 20, 2);
	t_unit(9, 2, 27, 20, 3);
	g_btick = 1000;
	t_engaged(8, 20, 20, 9);                    // 5 cells from its place
	CHECK(engage_chase(8));
	CHECK_EQ(FIG(8)[0x31], ST_MARCH);
	CHECK_EQ(FIG_S(8, 0x24), 20); CHECK_EQ(FIG_S(8, 0x26), 20);   // walks back
	CHECK_EQ(g_eIgnore[8], 9);
	CHECK_EQ(g_eIgnoreUntil[8], 1000 + 246);
}

TEST(engage_chase_lets_a_runner_go)
{
	t_unit(8, 1, 21, 20, 2);
	t_unit(9, 2, 24, 20, 3);
	g_btick = 0;
	t_engaged(8, 20, 20, 9);
	CHECK(!engage_chase(8));                    // 3 away: the best so far
	g_btick = 100; CHECK(!engage_chase(8));
	g_btick = 164; CHECK(engage_chase(8));      // no closer for 2 s
	CHECK_EQ(g_eIgnore[8], 9);
	t_unit(9, 2, 24, 20, 3); FIG(9)[0x16a] = 1; // an archer stepping back inside the leash is still chased
	g_btick = 200; t_engaged(8, 20, 20, 9); engage_chase(8);
	g_btick = 400;
	CHECK(!engage_chase(8));
	FIG(9)[0x31] = ST_DYING;                    // target down: back, nothing to ignore
	g_eIgnore[8] = 0;
	CHECK(engage_chase(8));
	CHECK_EQ(g_eIgnore[8], 0);
}

TEST(archer_steps_back_from_a_charge)
{
	t_archer(8, 1, 20, 20, 2);
	t_unit(9, 2, 22, 20, 3);
	FIG(9)[0x31] = ST_MARCH;
	g_btick = 0;
	archer_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_MARCH);
	CHECK_EQ(FIG_S(8, 0x24), 17); CHECK_EQ(FIG_S(8, 0x26), 20);   // 3 cells straight away
	CHECK_EQ(g_aNext[8], 246);
}

TEST(archer_step_back_rules)
{
	t_archer(8, 1, 20, 20, 2);
	t_unit(9, 2, 22, 20, 3);
	FIG(9)[0x31] = ST_IDLE;                     // an enemy standing still is no threat
	archer_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_IDLE);
	FIG(9)[0x31] = ST_MARCH;
	t_unit(10, 1, 17, 20, 2);                   // a friend stands where it would go: beside that instead
	archer_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_MARCH);
	CHECK(!(FIG_S(8, 0x24) == 17 && FIG_S(8, 0x26) == 20));
	CHECK(BCELL(FIG_S(8, 0x24), FIG_S(8, 0x26))[5] == 0);
	CHECK(cheb(20, 20, FIG_S(8, 0x24), FIG_S(8, 0x26)) >= 2);
}

TEST(archer_cornered_stands_and_fights)
{
	t_archer(8, 1, 20, 20, 2);
	t_unit(9, 2, 22, 20, 3);
	FIG(9)[0x31] = ST_MARCH;
	t_flags(16, 15, 18, 25, FL_WATER);          // water behind it
	g_btick = 0;
	archer_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_IDLE);
	CHECK_EQ(g_aNext[8], 82);                   // looks again in a second
}

TEST(archer_behind_stakes_stays_put)
{
	t_archer(8, 1, 20, 53, 2);
	t_unit(9, 2, 20, 51, 3); FIG(9)[0x31] = ST_MARCH;           // 2 cells off, coming at it
	t_flags(0, 52, 79, 52, FL_BLOCKED);                          // a row of stakes between them
	g_btick = 0;
	archer_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_IDLE);                             // it can't walk up: the archer stays and shoots
	CHECK(can_reach_soon(9, 8) == FALSE);
	BCELL(21, 52)[1] = 0;                                        // a gap right beside it: now it can
	archer_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_MARCH);
	for (int x = 0; x < 80; x++) BCELL(x, 52)[1] = 0;
}

TEST(archer_leaves_melee_once_covered)
{
	t_archer(8, 1, 20, 20, 2);
	t_unit(9, 2, 21, 20, 3);
	FIG(8)[0x31] = ST_MELEE; FIG(8)[0x17e] = 9; FIG(9)[0x31] = ST_MELEE;
	FIG_CUR = 8; g_btick = 0;
	h_melee();                                  // alone: keeps fighting
	CHECK_EQ(FIG(8)[0x31], ST_MELEE);
	CHECK_EQ(t_calls, 1);
	t_unit(10, 1, 22, 21, 2); FIG(10)[0x31] = ST_MELEE;   // a friend beside its enemy
	h_melee();
	CHECK_EQ(FIG(8)[0x31], ST_MARCH);
	CHECK_EQ(t_calls, 1);                       // stepped out instead of the game's melee step
}

/* ================================ group routes (GroupMoveFix) */

TEST(group_line_clear)
{
	CHECK(gr_line_clear(10, 40, 30, 40));
	CHECK(gr_line_clear(10, 40, 30, 55));
	t_flags(18, 30, 22, 50, FL_BLOCKED);        // a forest
	CHECK(!gr_line_clear(10, 40, 30, 40));
	CHECK(gr_line_clear(10, 60, 30, 60));       // passing below it
}

TEST(group_route_round_a_forest)
{
	t_unit(1, 1, 10, 40, 4);
	t_flags(18, 30, 22, 50, FL_BLOCKED);
	g_grSolo = TRUE;
	int n = gr_plan(1, 30, 40);
	REQUIRE(n > 0);
	CHECK_EQ(FIG_S(1, 0x36), n);
	CHECK_EQ(FIG(1)[0x164], 1);
	CHECK_EQ(t_route_legal(1), n);              // every step a legal move, none into the forest
	CHECK_EQ(FIG(1)[0x38], 30); CHECK_EQ(FIG(1)[0x39], 40);   // entry 0 is the goal
	CHECK(n >= 26 && n <= 32);                  // the short way round (26 steps)
}

TEST(group_routes_keep_lanes_together)
{
	t_unit(1, 1, 10, 40, 4);
	t_unit(2, 1, 10, 42, 4);
	t_flags(18, 30, 22, 50, FL_BLOCKED);
	int n1 = gr_plan(1, 30, 40);                // the first sets the group's corridor
	int lead[200], ln = FIG_S(1, 0x36);
	for (int k = 0; k < ln; k++) lead[k] = FIG(1)[0x38 + 2 * k] + 80 * FIG(1)[0x39 + 2 * k];
	int n2 = gr_plan(2, 30, 42);
	REQUIRE(n1 > 0 && n2 > 0);
	CHECK_EQ(t_route_legal(2), n2);
	int outside = 0, shared = 0;
	for (int k = 0; k < FIG_S(2, 0x36); k++) {
		int x = FIG(2)[0x38 + 2 * k], y = FIG(2)[0x39 + 2 * k], closest = 99;
		for (int j = 0; j < ln; j++) { int d = cheb(x, y, lead[j] % 80, lead[j] / 80); if (d < closest) closest = d; }
		if (closest > 3) outside++;
		if (closest == 0) shared++;
	}
	CHECK_EQ(outside, 0);                       // same side of the forest, beside the first
	CHECK(shared * 2 < n2);                     // in its own lane, mostly
}

TEST(group_detour_cells_only)
{
	t_unit(1, 1, 10, 40, 4);
	int out[24];
	g_grSolo = TRUE; g_grAvoid = 40 * 80 + 11; g_grOut = out; g_grOutMax = 14;
	int n = gr_plan(1, 14, 40);
	REQUIRE(n >= 4);
	CHECK_EQ(out[0], 40 * 80 + 14);             // goal first
	int avoided = 1;
	for (int k = 0; k < n; k++) if (out[k] == g_grAvoid) avoided = 0;
	CHECK(avoided);
	CHECK_EQ(FIG_S(1, 0x36), 0);                // the unit's own waypoints untouched
	CHECK_EQ(FIG(1)[0x164], 0);
	g_grOutMax = 2;
	CHECK_EQ(gr_plan(1, 14, 40), 0);            // longer than wanted
	g_grOut = NULL; g_grAvoid = -1; g_grSolo = FALSE;
}

TEST(group_route_when_there_is_none)
{
	t_unit(1, 1, 10, 40, 4);
	t_flags(28, 38, 32, 42, FL_WATER);
	BCELL(30, 40)[1] = 0;
	CHECK_EQ(gr_plan(1, 30, 40), 0);            // an island
	CHECK_EQ(gr_plan(1, 10, 40), 0);            // already there
	CHECK_EQ(gr_plan(1, 80, 40), 0);            // off the field
	CHECK_EQ(gr_plan(1, 5, -1), 0);
}

TEST(group_followers_take_the_leaders_way)
{
	t_unit(1, 1, 10, 40, 4);
	t_unit(2, 1, 10, 42, 4);
	t_flags(18, 30, 22, 50, FL_BLOCKED);
	for (int i = 1; i <= 2; i++) { FIG(i)[0x31] = ST_MARCH; FIG_S(i, 0x24) = 30; FIG_S(i, 0x26) = (short)(38 + 2 * i); }
	gr_route(1);
	gr_route(2);
	REQUIRE(FIG_S(1, 0x36) > 0 && FIG_S(2, 0x36) > 0);
	CHECK(t_route_legal(1) > 0);
	CHECK(t_route_legal(2) > 0);
	// both go round the same end of the forest
	int y1 = 40, y2 = 40;
	for (int k = 0; k < FIG_S(1, 0x36); k++) if (FIG(1)[0x38 + 2 * k] == 20) y1 = FIG(1)[0x39 + 2 * k];
	for (int k = 0; k < FIG_S(2, 0x36); k++) if (FIG(2)[0x38 + 2 * k] == 20) y2 = FIG(2)[0x39 + 2 * k];
	CHECK((y1 < 30) == (y2 < 30));
}

static void __cdecl t_slot_game(int x, int y, int fig, int group)   // the game handing out a formation place
{
	(void)group; t_calls++;
	FIG_S(fig, 0x24) = (short)x; FIG_S(fig, 0x26) = (short)y;
	FIG(fig)[0x31] = ST_MARCH; FIG(fig)[0x164] = 0;
}
TEST(group_slots_queue_only_blocked_walks)
{
	o_slot = t_slot_game;
	t_flags(18, 30, 22, 50, FL_BLOCKED);
	for (int i = 1; i <= 6; i++) t_unit(i, 1, 10, 33 + 2 * i, 4);
	h_slot(30, 40, 1, 4);                       // through the forest: queued for a planned route
	CHECK_EQ(g_grQLen, 1);
	h_slot(30, 60, 6, 4);                       // a clear line (below the forest): the game's own walk
	CHECK_EQ(g_grQLen, 1);
	h_slot(12, 37, 2, 4);                       // 2 cells: the game's own walk
	CHECK_EQ(g_grQLen, 1);
	for (int i = 2; i <= 5; i++) h_slot(30, 33 + 2 * i, i, 4);
	h_slot(30, 40, 1, 4);                       // already queued: once
	CHECK_EQ(g_grQLen, 5);
	gr_step();
	CHECK_EQ(g_grQLen, 2);                      // at most 3 routes a logic step
	CHECK(FIG_S(1, 0x36) > 0);
}

/* ================================ jitter fixes */

TEST(swaps_are_not_repeated)
{
	t_unit(1, 1, 20, 20, 2); t_unit(2, 1, 21, 20, 2);
	*(int *)0x0052eff4 = 2;                     // the unit the game would swap with
	FIG_CUR = 1; t_stub_ret = 2;                // the game's answer: swapped
	g_btick = 100;
	CHECK_EQ(h_swapq(), 2);
	CHECK_EQ(g_jSwapWith[1], 2);
	g_btick = 110;
	CHECK_EQ(h_swapq(), 0);                     // too soon: waits instead
	g_btick = 300;
	CHECK_EQ(h_swapq(), 0);                     // the same two: not within 5 s
	CHECK_EQ(t_calls, 1);
	g_btick = 600;
	CHECK_EQ(h_swapq(), 2);
	g_fixJitter = FALSE; g_btick = 601;
	CHECK_EQ(h_swapq(), 2);                     // off: the game's own
	CHECK_EQ(t_calls, 3);
}

TEST(adjacent_enemy_skips_the_dying)
{
	int *off = (int *)0x004d8588;               // the game's table of the 8 neighbours' byte offsets
	static const int ndx[8] = { 0, 1, 1, 1, 0, -1, -1, -1 }, ndy[8] = { -1, -1, 0, 1, 1, 1, 0, -1 };
	for (int k = 0; k < 8; k++) off[k] = (ndy[k] * 80 + ndx[k]) * 8;
	t_unit(1, 1, 20, 20, 2);
	t_unit(2, 2, 21, 20, 3); FIG(2)[0x31] = ST_DYING;   // east: dying
	t_unit(3, 2, 20, 21, 3);                             // south: alive
	FIG_CUR = 1;
	int cell = (20 * 80 + 20) * 8;
	CHECK_EQ(h_adj_enemy(20, 20, cell), 4);
	BCELL(20, 21)[4] = 1;                       // a level up: not beside it for a fight
	CHECK_EQ(h_adj_enemy(20, 20, cell), 8);
	CHECK_EQ(h_adj_enemy(0, 20, cell), 8);      // at the edge
}

static void t_marching(int me, int x, int y, int nx, int ny, int lx, int ly)   // at a cell centre, next waypoint nx,ny
{
	BYTE *f = FIG(me);
	f[0x31] = ST_MARCH; f[0x34] = 1; f[0x164] = 1;
	FIG_S(me, 0x36) = 2;
	f[0x38] = (BYTE)lx; f[0x39] = (BYTE)ly;     // entry 0: the last
	f[0x3a] = (BYTE)nx; f[0x3b] = (BYTE)ny;     // entry 1: the next
	FIG_S(me, 0x24) = (short)lx; FIG_S(me, 0x26) = (short)ly;
	(void)x; (void)y;
}
TEST(mover_waits_for_a_walking_friend)
{
	g_fixGroupMove = FALSE;
	t_unit(1, 1, 20, 20, 2);
	t_unit(2, 1, 21, 20, 3); FIG(2)[0x31] = ST_MARCH;
	FIG_CUR = 1; g_btick = 1000;
	int waited = 0;
	for (int i = 0; i < JIT_MAX_WAITS + 2; i++) {
		t_marching(1, 20, 20, 21, 20, 22, 20);
		int before = t_calls;
		h_mover(0);
		if (t_calls == before && FIG(1)[0x31] == ST_WAIT) waited++;
	}
	CHECK_EQ(waited, JIT_MAX_WAITS);            // then the game's own handling takes over
	CHECK_EQ(FIG(1)[0x2f], ST_MARCH);
	g_jWaits[1] = 0;
	t_unit(3, 2, 19, 19, 5);                    // an enemy beside it: no waiting
	t_marching(1, 20, 20, 21, 20, 22, 20);
	h_mover(0);
	CHECK_EQ(FIG(1)[0x31], ST_MARCH);
}

TEST(mover_stops_beside_a_taken_destination)
{
	t_unit(1, 1, 20, 20, 2);
	t_unit(2, 1, 21, 20, 2);                    // a friend standing on its destination
	FIG(1)[0x31] = ST_MARCH; FIG_S(1, 0x24) = 21; FIG_S(1, 0x26) = 20;
	FIG_CUR = 1;
	h_mover(0);
	CHECK_EQ(FIG_S(1, 0x24), 20);               // stops where it is instead of sidestepping round it
	CHECK_EQ(FIG_S(1, 0x26), 20);
	CHECK_EQ(t_calls, 1);
}

/* ================================ the battle minimap's outlines (MinimapPop; the 1.5.0 crash) */

static Surface t_mmBack, t_mmPrim;
static Palette t_mmPal;
static BYTE *t_mmCells, t_mmSpr[4200];
static void t_minimap_setup(void)
{
	if (!g_sprLayer) {
		g_sprLayer = malloc((size_t)(2 * GAME_H) * (2 * MAX_W) * 4);
		g_sprShadow = malloc(MAX_W * GAME_H); g_sprValid = calloc(1, MAX_W * GAME_H);
		t_mmBack.bits = malloc(640 * 480);
		t_mmCells = malloc(80 * 80 * 8);
	}
	g_ringN = 0; g_miniW = 0;
	t_mmBack.w = 640; t_mmBack.h = 480; t_mmBack.pitch = 640;
	memset(t_mmBack.bits, 0x11, 640 * 480);
	t_mmPrim.pal = &t_mmPal;
	for (int i = 0; i < 256; i++) { t_mmPal.e[i].peRed = (BYTE)i; t_mmPal.e[i].peGreen = (BYTE)i; t_mmPal.e[i].peBlue = (BYTE)i; }
	g_back = &t_mmBack; g_primary = &t_mmPrim;
	g_miniPop = TRUE; g_battleZoom = FALSE;
	*(int *)0x0057c8fc = 2;                     // in a battle
	*(int *)0x004e5d58 = 2;                     // the minimap shown
	*(BYTE **)0x004ea1a8 = t_mmBack.bits;      // the game's frame
	*(int *)0x004eb274 = 640;                   // its pitch
	memset(t_mmCells, 0, 80 * 80 * 8);
	*(BYTE **)0x004e6574 = t_mmCells;          // the cell table, 80x80 records of 8 bytes
	*(int *)0x004e5d50 = 8; *(int *)0x004e6578 = 80; *(int *)0x004e6570 = 80;
	*(int *)0x004e5d68 = 10; *(int *)0x004e5d60 = 300;   // where the minimap is drawn
	memset(t_mmSpr, 0, sizeof t_mmSpr);
	for (int f = 1; f <= 6; f++) { *(int *)(t_mmSpr + f * 16 + 12) = 200 + f; t_mmSpr[200 + f] = (BYTE)(0x40 + f); }
	*(BYTE **)0x004e5d40 = t_mmSpr;            // the dots' sprite file (t2_spri.pl8)
	t_unit(5, 1, 10, 10, 2);
	t_mmCells[(10 * 80 + 10) * 8 + 5] = 5;      // figure 5 (side 1) on the minimap's cell 10,10
	*(BYTE *)(0x0057bf0a + 1 * 0x160) = 3;      // side 1 draws with frame 3
}

TEST(minimap_outlines_drawn)
{
	t_minimap_setup();
	minimap_dots_paint();
	CHECK_EQ(g_miniW, 160);
	CHECK(g_ringN > 0 && g_ringN <= 12);        // the ring round one dot
	for (int i = 0; i < g_ringN; i++) {          // none of it on the dot itself (minimap pixels 20..21, 20..21)
		int x = g_ringFx[i] - 10, y = g_ringFy[i] - 300;
		CHECK(!(x >= 20 && x <= 21 && y >= 20 && y <= 21));
		CHECK(x >= 19 && x <= 22 && y >= 19 && y <= 22);
	}
	minimap_dots_restore();
	g_miniPop = FALSE;                          // off: nothing
	minimap_dots_paint();
	CHECK_EQ(g_ringN, 0);
}

TEST(minimap_freed_cell_table)
{
	t_minimap_setup();
	BYTE *gone = VirtualAlloc(NULL, 80 * 80 * 8, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
	VirtualFree(gone, 0, MEM_RELEASE);
	*(BYTE **)0x004e6574 = gone;
	minimap_dots_paint();                       // must not read it
	CHECK_EQ(g_ringN, 0); CHECK_EQ(g_miniW, 0);
	memset(t_mmCells, 0xDD, 80 * 80 * 8);       // freed by the game's heap: filled with 0xDD
	*(BYTE **)0x004e6574 = t_mmCells;
	minimap_dots_paint();
	CHECK_EQ(g_ringN, 0);
}

TEST(minimap_bad_sprite_offsets)
{
	static const int bad[] = { 0, -5, 4096, (int)0xDDDDDDDD };
	for (int i = 0; i < 4; i++) {
		t_minimap_setup();
		*(int *)(t_mmSpr + 3 * 16 + 12) = bad[i];
		minimap_dots_paint();
		CHECK_EQ(g_ringN, 0); CHECK_EQ(g_miniW, 0);
	}
	// an offset that is in range but lands on memory that isn't there
	BYTE *pg = VirtualAlloc(NULL, 2 * 4096, MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
	REQUIRE(pg);
	DWORD old; VirtualProtect(pg + 4096, 4096, PAGE_NOACCESS, &old);
	BYTE *spr = pg + 4096 - 7 * 16;             // its 7 records fill the end of the readable page
	for (int f = 1; f <= 6; f++) *(int *)(spr + f * 16 + 12) = 6;
	*(int *)(spr + 3 * 16 + 12) = 200;          // past the page
	t_minimap_setup();
	*(BYTE **)0x004e5d40 = spr;
	minimap_dots_paint();
	CHECK_EQ(g_ringN, 0);
	VirtualFree(pg, 0, MEM_RELEASE);
}

TEST(minimap_odd_values)
{
	t_minimap_setup(); *(int *)0x004e5d50 = 9;  // a stride the game never sets
	minimap_dots_paint(); CHECK_EQ(g_miniW, 0);
	t_minimap_setup(); *(int *)0x004e5d50 = 0x40000001;   // (cw * ch * stride wraps)
	minimap_dots_paint(); CHECK_EQ(g_miniW, 0);
	t_minimap_setup(); *(int *)0x004e6578 = 97;
	minimap_dots_paint(); CHECK_EQ(g_miniW, 0);
	t_minimap_setup(); *(int *)0x004e5d60 = 400;          // would run off the bottom of the frame
	minimap_dots_paint(); CHECK_EQ(g_miniW, 0);
	t_minimap_setup(); FIG(5)[0x2c] = 7;                  // a side no battle has
	minimap_dots_paint(); CHECK_EQ(g_ringN, 0);
	t_minimap_setup(); t_mmCells[(10 * 80 + 10) * 8 + 5] = 0x51;   // a figure number past 80
	minimap_dots_paint(); CHECK_EQ(g_ringN, 0);
	t_minimap_setup(); *(int *)0x0057c8fc = 0;            // not in a battle
	minimap_dots_paint(); CHECK_EQ(g_miniW, 0);
}

TEST(minimap_restore_puts_the_black_dots_back)
{
	t_minimap_setup();
	t_mmSpr[203] = 0x31;                        // side 1's frame is the black player's colour: dots drawn white-ringed black
	BYTE *before = malloc(640 * 480);
	memcpy(before, t_mmBack.bits, 640 * 480);
	minimap_dots_paint();
	CHECK(memcmp(before, t_mmBack.bits, 640 * 480) != 0);   // the dot was drawn into the frame
	minimap_dots_restore();
	CHECK(memcmp(before, t_mmBack.bits, 640 * 480) == 0);
	free(before);
}

/* ================================ the battle minimap in the season (Seasons, minimap_season_paint) */

// An HD set of `n` 16x16 frames: frame f's left half colour A + f, right half B + f; frame 2's top left
// quarter transparent (a part with nothing in it).
static BYTE *t_ms_set(int n)
{
	int one = 4 + 16 * 16 + 32 * 32 * 4, head = 4 + 4 * n;
	BYTE *d = calloc(1, head + n * one);
	*(int *)d = n;
	for (int f = 0; f < n; f++) {
		((int *)d)[1 + f] = head + f * one;
		BYTE *p = d + head + f * one;
		*(WORD *)p = 16; *(WORD *)(p + 2) = 16;
		for (int y = 0; y < 16; y++) for (int x = 0; x < 16; x++) p[4 + y * 16 + x] = f == 2 && x < 8 && y < 8 ? 0 : 0x77;
		DWORD *hd = (DWORD *)(p + 4 + 256);
		for (int y = 0; y < 32; y++) for (int x = 0; x < 32; x++) hd[y * 32 + x] = x < 16 ? 0x00a0b0c0 + f : 0x00102030 + f;
	}
	return d;
}

static BYTE t_msSheet[8 + 4 * 16 + 64];          // the game's minimap sheet: frames 0..3 of 2x2 pixels
static void t_ms_setup(void)
{
	t_minimap_setup();
	g_frameW = GAME_W; g_frameH = GAME_H;
	if (!g_btLayer) { g_btLayer = calloc((size_t)g_frameW * g_frameH, 16); g_btShadow = calloc(g_frameW, g_frameH); g_btValid = calloc(g_frameW, g_frameH); }
	memset(g_btValid, 0, (size_t)g_frameW * g_frameH);
	ms_clear(); g_msW = 0;
	memset(t_msSheet, 0, sizeof t_msSheet);
	for (int f = 0; f < 4; f++) {
		BYTE *rec = t_msSheet + 8 + f * 16;
		((short *)rec)[0] = 2; ((short *)rec)[1] = 2; *(int *)(rec + 4) = 8 + 4 * 16 + f * 4;
		for (int k = 0; k < 4; k++) t_msSheet[8 + 4 * 16 + f * 4 + k] = (BYTE)(0x50 + f * 4 + k);
	}
	*(int *)0x004e6578 = 4; *(int *)0x004e6570 = 4;  // a 4x4 field
	for (int c = 0; c < 16; c++) t_mmCells[c * 8 + 3] = 1;   // every cell: frame 1 of the first sheet
	for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) for (int k = 0; k < 4; k++)   // drawn as the game would
		t_mmBack.bits[(300 + 2 * r + k / 2) * 640 + 10 + 2 * c + k % 2] = (BYTE)(0x54 + k);
}
static void t_ms_done(void)
{
	ms_clear();
	free(g_btLayer); free(g_btShadow); free(g_btValid); g_btLayer = NULL; g_btShadow = g_btValid = NULL;
	g_msData[0] = g_msData[1] = g_msSheet[0] = g_msSheet[1] = NULL;
}
static void t_ms_stamp(const BYTE *set)
{
	const BYTE *sheet[2] = { t_msSheet, NULL }, *sets[2] = { set, NULL };
	ms_stamp(t_mmBack.bits, 640, 10, 300, 0, 0, t_mmCells, 8, 4, 4, sheet, sets);
}
#define T_MS_AT(x, y) ((300 + (y)) * GAME_W + 10 + (x))   // a minimap pixel in the patch's frame

TEST(minimap_season_tile_parts)
{
	BYTE *set = t_ms_set(3);
	DWORD part[16];
	CHECK(ms_parts(set, 1, part));
	CHECK_EQ(part[0], 0x00a0b0c1u); CHECK_EQ(part[1], 0x00a0b0c1u);   // the left half
	CHECK_EQ(part[2], 0x00102031u); CHECK_EQ(part[15], 0x00102031u); // the right half
	CHECK(!ms_parts(set, 2, part));            // a part all transparent
	CHECK(!ms_parts(set, 3, part));            // no such frame
	CHECK(!ms_parts(set, -1, part));
	CHECK(!ms_parts(NULL, 0, part));
	free(set);
}

TEST(minimap_season_only_a_seasons_set)
{
	static const BYTE buf[4];
	BYTE *data = t_ms_set(1);
	static const char *names[] = { "t32_bat1_winter", "t32_bat1_AUTUMN", "t32_bat1_spring", "t32_bat1.pl8", "t32_bat1_seasonal", "t32_bat1" };
	static const BOOL want[] = { TRUE, TRUE, TRUE, FALSE, FALSE, FALSE };
	REQUIRE(!g_spriteSets[0].data && !g_spriteSets[0].buf);   // (no other test holds a set)
	for (int i = 0; i < 6; i++) {
		g_spriteSets[0].buf = buf; g_spriteSets[0].data = data; lstrcpynA(g_spriteSets[0].name, names[i], sizeof g_spriteSets[0].name);
		CHECK_EQ(season_set_of(buf) != NULL, want[i]);
	}
	CHECK(season_set_of(NULL) == NULL);
	g_spriteSets[0].buf = NULL; g_spriteSets[0].data = NULL; g_spriteSets[0].name[0] = 0;
	free(data);
}

TEST(minimap_season_stamps_the_ground)
{
	t_ms_setup();
	BYTE *set = t_ms_set(3);
	t_ms_stamp(set);
	CHECK_EQ(g_msN, 64);                       // all 8x8 minimap pixels are ground
	CHECK(g_btValid[T_MS_AT(0, 0)] && g_btShadow[T_MS_AT(0, 0)] == 0x54);
	CHECK_EQ(g_btLayer[T_MS_AT(0, 0) * 4], 0x00a0b0c1u);   // left of the tile: its left half's colour
	CHECK_EQ(g_btLayer[T_MS_AT(1, 0) * 4 + 1], 0x00102031u); // the right
	CHECK(g_btDirty[300]);
	t_mmBack.bits[T_MS_AT(2, 2)] = 0x41;       // a troop's dot drawn over the ground: the game's pixel
	t_mmCells[1 * 8 + 2] = 8;                  // a cell of no sheet (cell 1,0)
	t_ms_stamp(set);
	CHECK(!g_btValid[T_MS_AT(2, 2)]);
	CHECK(!g_btValid[T_MS_AT(2, 0)] && !g_btValid[T_MS_AT(3, 1)]);
	CHECK_EQ(g_msN, 64 - 1 - 4);
	g_btValid[T_MS_AT(0, 0)] = 0;              // the layer taken by something else: stamped again
	t_ms_stamp(set);
	CHECK(g_btValid[T_MS_AT(0, 0)]);
	t_ms_stamp(NULL);                          // no seasonal set: everything as the game drew it
	CHECK_EQ(g_msN, 0);
	CHECK(!g_btValid[T_MS_AT(0, 0)] && !g_btValid[T_MS_AT(7, 7)]);
	free(set);
	t_ms_done();
}

/* #32: a cell's frame changes (a winter moat's water starting to move) but the game doesn't redraw its minimap cell.
 * Its pixels still show the old frame, so they keep the old frame's seasonal colours, not the game's summer ones;
 * once the game draws the new frame there, the new frame's colours. */
TEST(minimap_season_cell_not_redrawn_keeps_its_old_frame)
{
	t_ms_setup();
	BYTE *set = t_ms_set(3);
	t_ms_stamp(set);
	CHECK_EQ(g_msN, 64); CHECK_EQ(g_msStale, 0);
	t_mmCells[0 * 8 + 3] = 0;                  // cell 0,0: now frame 0, its pixels still frame 1's
	t_ms_stamp(set);
	CHECK_EQ(g_msN, 64);                       // still stamped ...
	CHECK_EQ(g_msStale, 1);
	CHECK_EQ(g_btLayer[T_MS_AT(0, 0) * 4], 0x00a0b0c1u);     // ... in frame 1's colours
	CHECK_EQ(g_btLayer[T_MS_AT(1, 1) * 4 + 3], 0x00102031u);
	t_mmBack.bits[T_MS_AT(1, 1)] = 0x41;       // a troop's dot over it: that pixel is the game's
	t_ms_stamp(set);
	CHECK(!g_btValid[T_MS_AT(1, 1)]); CHECK(g_btValid[T_MS_AT(0, 0)]);
	CHECK_EQ(g_msN, 63);
	for (int k = 0; k < 4; k++) t_mmBack.bits[T_MS_AT(k % 2, k / 2)] = (BYTE)(0x50 + k);   // the game draws frame 0 there
	t_ms_stamp(set);
	CHECK_EQ(g_msN, 64); CHECK_EQ(g_msStale, 0);
	CHECK_EQ(g_btLayer[T_MS_AT(0, 0) * 4], 0x00a0b0c0u);     // frame 0's colours
	CHECK_EQ(g_btShadow[T_MS_AT(0, 0)], 0x50);
	t_mmCells[0 * 8 + 3] = 1;                  // and back to frame 1 without a redraw: frame 0 is the one kept now
	t_ms_stamp(set);
	CHECK_EQ(g_msStale, 1); CHECK_EQ(g_btLayer[T_MS_AT(0, 0) * 4], 0x00a0b0c0u);
	t_mmCells[0 * 8 + 3] = 2;                  // a frame of no use: the game's pixels, as before
	t_ms_stamp(set);
	CHECK(!g_btValid[T_MS_AT(0, 0)]); CHECK_EQ(g_msN, 60);
	ms_clear();                                // a new battle forgets the frames
	CHECK_EQ(g_msCell[0], 0);
	free(set);
	t_ms_done();
}

TEST(minimap_season_frames_it_cannot_use)
{
	t_ms_setup();
	BYTE *set = t_ms_set(3);
	for (int c = 0; c < 16; c++) t_mmCells[c * 8 + 3] = 2;   // frame 2: a part of the tile is empty
	t_ms_stamp(set);
	CHECK_EQ(g_msN, 0);
	t_ms_done(); t_ms_setup();
	((short *)(t_msSheet + 8 + 16))[0] = 3;    // the game's frame 1 is not 2x2
	t_ms_stamp(set);
	CHECK_EQ(g_msN, 0);
	t_ms_done(); t_ms_setup();
	*(int *)(t_msSheet + 8 + 16 + 4) = 0x7fffffff;   // its pixels nowhere
	t_ms_stamp(set);
	CHECK_EQ(g_msN, 0);
	free(set);
	t_ms_done();
}

TEST(minimap_season_looks_again_after_a_load)
{
	BOOL tiles = g_hdTiles;
	t_ms_setup();
	BYTE *set = t_ms_set(3);
	t_ms_stamp(set);
	CHECK_EQ(g_btLayer[T_MS_AT(0, 0) * 4], 0x00a0b0c1u);
	// another set and another minimap sheet, at the same addresses (freed and allocated again)
	DWORD *hd = (DWORD *)(set + ((int *)set)[1 + 1] + 4 + 256);
	for (int i = 0; i < 32 * 32; i++) hd[i] = 0x00405060;
	for (int k = 0; k < 4; k++) t_msSheet[8 + 4 * 16 + 4 + k] = (BYTE)(0x20 + k);
	for (int r = 0; r < 4; r++) for (int c = 0; c < 4; c++) for (int k = 0; k < 4; k++)
		t_mmBack.bits[(300 + 2 * r + k / 2) * 640 + 10 + 2 * c + k % 2] = (BYTE)(0x20 + k);
	sprite_set_bind("t2xwod1.pl8", -1, t_msSheet);   // the game loads a sheet (no HD art of its own)
	t_ms_stamp(set);
	CHECK_EQ(g_msN, 64);                       // the new sheet's ground is known
	CHECK_EQ(g_btLayer[T_MS_AT(0, 0) * 4], 0x00405060u);   // in the new set's colours
	// a frame that could not be used is looked at again too, and with the HD art off as well
	((short *)(t_msSheet + 8 + 16))[0] = 3;
	sprite_set_bind("t2xbat1.pl8", -1, t_msSheet);
	t_ms_stamp(set);
	CHECK_EQ(g_msN, 0);
	((short *)(t_msSheet + 8 + 16))[0] = 2;
	g_hdTiles = FALSE;
	sprite_set_bind("t2xbat1.pl8", -1, t_msSheet);
	t_ms_stamp(set);
	CHECK_EQ(g_msN, 64);
	g_hdTiles = tiles;
	free(set);
	t_ms_done();
}

TEST(minimap_season_off_takes_the_stamps_off)
{
	t_ms_setup();
	BYTE *set = t_ms_set(3);
	t_ms_stamp(set);
	CHECK_EQ(g_msN, 64);
	BOOL was = g_seasons;
	g_seasons = FALSE;                         // [Display] Seasons=0 (F10)
	minimap_season_paint();
	CHECK_EQ(g_msN, 0);
	CHECK(!g_btValid[T_MS_AT(0, 0)]);
	g_seasons = was;
	t_ms_stamp(set);
	*(int *)0x0057c8fc = 0;                    // the battle is over
	minimap_season_paint();
	CHECK_EQ(g_msN, 0);
	free(set);
	t_ms_done();
}

/* ================================ soft shadows: what is a troop's shadow (shadow_map, troop_shade) */

// A 12 x 9 figure: '.' transparent, 'o' the figure, '#' shadow black (63), ',' the shadow's edge colour (61).
// Left a hood's black, all inside the figure; right a shadow on the ground, open to the right.
static const char *t_shFig[9] = {
	"............",
	".oooooo.....",
	".o####o.....",
	".o####o.....",
	".o####o.###.",
	".oooooo####.",
	".oooooo####.",
	"..oooo.,##..",
	"............",
};
static void t_sh_make(const char *const *fig, int w, int h, BYTE *idx, DWORD *hd, DWORD black)
{
	for (int k = 0; k < w * h; k++) {
		char c = fig[k / w][k % w];
		idx[k] = c == '.' ? 0 : c == '#' ? 63 : c == ',' ? 61 : 200;
		DWORD px = c == '#' || c == ',' ? black : 0x00c08040;
		for (int j = 0; j < 4; j++) hd[(2 * (k / w) + j / 2) * 2 * w + 2 * (k % w) + j % 2] = px;
	}
}

TEST(soft_shadow_black_inside_a_figure_is_not_shadow)
{
	BYTE idx[12 * 9]; DWORD hd[4 * 12 * 9];
	t_sh_make(t_shFig, 12, 9, idx, hd, 0x00101010);
	CHECK(shadow_core(idx, 12, 9, 3, 3));                       // the pixel's own neighbours can't tell
	BYTE *m = shadow_map(idx, 12, 9);
	REQUIRE(m);
	for (int r = 0; r < 9; r++) for (int c = 0; c < 7; c++) CHECK_EQ(m[r * 12 + c], 0); // the hood, all of it
	CHECK_EQ(m[5 * 12 + 8], 1);                                 // the shadow: its middle, and where it touches transparency
	CHECK_EQ(m[4 * 12 + 9], 1);
	BOOL halo = g_shHalo;
	for (g_shHalo = 0; g_shHalo < 2; g_shHalo++) {              // not its rim either, nor the figure's pixels beside it
		for (int r = 1; r < 6; r++) for (int c = 1; c < 6; c++) CHECK_EQ(troop_shade(idx, hd, m, 12, 9, r, c), 0);
		CHECK_EQ(troop_shade(idx, hd, m, 12, 9, 5, 8), SH_FULL);
	}
	g_shHalo = halo;
	free(m);
}

TEST(soft_shadow_rim_joins_only_a_real_shadow)
{
	// (3, 3) and (3, 9) are corners: shadow colours with two solid neighbours, so not shadow by themselves
	static const char *fig[7] = {
		"..............",
		".ooooooo......",
		".ooooooo......",
		".oo###oo.o##..",
		".oo###oooo##..",
		".ooooooo.o##..",
		"..............",
	};
	BYTE idx[14 * 7]; DWORD hd[4 * 14 * 7];
	t_sh_make(fig, 14, 7, idx, hd, 0x00101010);
	idx[3 * 14 + 9] = 63;                                       // an edge pixel of the open one: transparency left and above
	idx[4 * 14 + 9] = 63;                                       // a notch: figure to the left, shadow round it
	BYTE *m = shadow_map(idx, 14, 7);
	REQUIRE(m);
	BOOL halo = g_shHalo;
	g_shHalo = FALSE;
	for (int c = 3; c < 6; c++) CHECK_EQ(troop_shade(idx, hd, m, 14, 7, 3, c), 0);
	CHECK_EQ(troop_shade(idx, hd, m, 14, 7, 4, 10), SH_FULL);
	CHECK_EQ(m[5 * 14 + 9], 0);                                 // the figure's pixel under the notch is the figure's
	idx[5 * 14 + 9] = 61;                                       // the same pixel as shadow, dark and beside the shadow: it joins
	for (int j = 0; j < 4; j++) hd[(10 + j / 2) * 28 + 18 + j % 2] = 0x00101010;
	free(m);
	m = shadow_map(idx, 14, 7);
	REQUIRE(m);
	CHECK_EQ(troop_shade(idx, hd, m, 14, 7, 5, 9), SH_FULL);
	g_shHalo = halo;
	free(m);
}

TEST(soft_shadow_reaches_through_the_whole_patch_and_the_frames_edge_is_open)
{
	// one patch that winds in from its single open pixel; one at the frame's edge; one that only meets a
	// transparent pixel corner to corner, which is not touching it
	static const char *fig[8] = {
		"oooooooooooooo",
		"o####oooooo###",
		"o####oooooo###",
		"oo##ooooooo###",
		"oo##ooo##ooooo",
		"oo##ooo##ooooo",
		"oo##ooooo.oooo",
		"oo..oooooooooo",
	};
	BYTE idx[14 * 8]; DWORD hd[4 * 14 * 8];
	t_sh_make(fig, 14, 8, idx, hd, 0x00101010);
	BYTE *m = shadow_map(idx, 14, 8);
	REQUIRE(m);
	int far_ = 0, edge = 0, corner = 0;
	for (int k = 0; k < 14 * 8; k++) {
		int r = k / 14, c = k % 14;
		CHECK(m[k] <= 1 && (!m[k] || shadow_core(idx, 14, 8, r, c)));
		if (r <= 2 && c >= 1 && c <= 4) far_ += m[k];
		if (c >= 11) edge += m[k];
		if (c >= 7 && c <= 8) corner += m[k];
	}
	CHECK(far_ > 0);
	CHECK(edge > 0);
	CHECK_EQ(corner, 0);
	free(m);
	CHECK(!shadow_map(idx, 0, 8));
}

TEST(soft_shadow_maps_are_kept_and_go_with_their_set)
{
	int one = 4 + 12 * 9 + 4 * 4 * 12 * 9, head = 4 + 4 * 2, slot = -1;
	for (int i = 0; i < MAX_SPRITE_SETS; i++) if (!g_spriteSets[i].data && !g_spriteSets[i].buf) { slot = i; break; }
	REQUIRE(slot >= 0);
	BYTE *d = calloc(1, head + 2 * one);
	*(int *)d = 2;
	for (int f = 0; f < 2; f++) {
		((int *)d)[1 + f] = head + f * one;
		BYTE *p = d + head + f * one;
		*(WORD *)p = 12; *(WORD *)(p + 2) = 9;
		DWORD hd[4 * 12 * 9];                                   // (the pixels aren't needed here)
		t_sh_make(t_shFig, 12, 9, p + 4, hd, 0);
	}
	g_spriteSets[slot].data = d;
	CHECK(!g_spriteSets[slot].shadow);
	const BYTE *idx = d + head + one + 4, *m = frame_shadow(slot, 1, idx, 12, 9);
	REQUIRE(m);
	CHECK_EQ(m[5 * 12 + 8], 1);
	CHECK(frame_shadow(slot, 1, idx, 12, 9) == m);              // the same one: queued stamps point at it
	CHECK(!g_spriteSets[slot].shadow[0]);                       // only the frames that were drawn
	sprite_set_free(slot);
	CHECK(!g_spriteSets[slot].shadow && !g_spriteSets[slot].data);
	sprite_set_free(slot);                                      // (an empty slot)
}

/* ================================ patches on a seasonal battlefield (gp_ground) */

// A sheet of n 32x32 frames with a bare look of each (snow 0x00a0a0a0, bare 0x00404040; frame 1 has no bare
// look), or with no header if !two. The pattern's level x 1000.
static BYTE *t_gp_sheet(int n, int level, BOOL two)
{
	int count = two ? 2 * n : n, one = 4 + 32 * 32 + 64 * 64 * 4, head = 4 + 4 * count + (two ? 16 : 0);
	BYTE *d = calloc(1, head + count * one);
	*(int *)d = count;
	for (int f = 0; f < count; f++) {
		if (two && f == n + 1) continue;
		((int *)d)[1 + f] = head + f * one;
		BYTE *p = d + head + f * one;
		*(WORD *)p = 32; *(WORD *)(p + 2) = 32;
		memset(p + 4, 0x77, 32 * 32);
		DWORD *hd = (DWORD *)(p + 4 + 32 * 32);
		for (int i = 0; i < 64 * 64; i++) hd[i] = f < n ? 0x00a0a0a0 : 0x00404040;
	}
	if (two) { int *h = (int *)(d + 4 + 4 * count); h[0] = GP_MAGIC; h[1] = n; h[2] = level; h[3] = 0; }
	return d;
}
static const DWORD *t_gp_px(const BYTE *d, int f) { return (const DWORD *)(d + ((const int *)d)[1 + f] + 4 + 32 * 32); }
static const DWORD *t_gp_cell(const BYTE *d, int f, int col, int row)
{
	g_gpCol = col; g_gpRow = row;
	const DWORD *p = gp_ground(d, f, 32, 32, t_gp_px(d, f));
	g_gpCol = -1;
	return p;
}
static int t_gp_px1(const DWORD *p, int x, int y) { return p[y * 64 + x] & 0xff; }
// The first cell (row by row) of a 24 x 24 field whose frame 0 is blended; FALSE if none.
static BOOL t_gp_mixed(const BYTE *d, int *col, int *row)
{
	for (int r = 0; r < 24; r++) for (int c = 0; c < 24; c++) {
		const DWORD *p = t_gp_cell(d, 0, c, r);
		if (p != t_gp_px(d, 0) && p != t_gp_px(d, *(const int *)d / 2)) { *col = c; *row = r; return TRUE; }
	}
	return FALSE;
}
static void t_gp_free(BYTE *d) { gp_forget(d); free(d); }

TEST(season_patches_only_in_a_sheet_made_for_them)
{
	BYTE *two = t_gp_sheet(4, 0, TRUE), *plain = t_gp_sheet(4, 0, FALSE);
	REQUIRE(gp_head(two) != NULL);
	CHECK_EQ(gp_head(two)[1], 4);
	CHECK(gp_head(plain) == NULL);                              // (an even number of frames is not enough)
	CHECK(gp_head(NULL) == NULL);
	for (int c = 0; c < 8; c++) CHECK(t_gp_cell(plain, 2, c, 3) == t_gp_px(plain, 2));
	int *h = (int *)(two + 4 + 4 * 8);
	h[0] ^= 1; CHECK(gp_head(two) == NULL); h[0] ^= 1;          // not the mark
	h[1] = 3; CHECK(gp_head(two) == NULL); h[1] = 4;            // not twice the game's frames
	((int *)two)[1] -= 16; CHECK(gp_head(two) == NULL); ((int *)two)[1] += 16;   // no room for the header
	static const int empty[3] = { 2, 0, 0 };                    // only a table: nothing is read after it
	CHECK(gp_head((const BYTE *)empty) == NULL);
	t_gp_free(two); t_gp_free(plain);
}

TEST(season_patches_not_where_a_tile_has_one_look)
{
	BYTE *d = t_gp_sheet(4, -9000, TRUE);                       // a level that makes everything bare
	CHECK(t_gp_cell(d, 0, 5, 5) == t_gp_px(d, 4));
	CHECK(t_gp_cell(d, 1, 5, 5) == t_gp_px(d, 1));              // no bare look
	CHECK(t_gp_cell(d, 4, 5, 5) == t_gp_px(d, 4));              // past the game's own frames: as it is
	CHECK(t_gp_cell(d, 0, -1, 5) == t_gp_px(d, 0));             // no cell being drawn, or off the map
	CHECK(t_gp_cell(d, 0, 5, -1) == t_gp_px(d, 0));
	CHECK(t_gp_cell(d, 0, GP_CELLS, 5) == t_gp_px(d, 0));
	g_gpCol = 5; g_gpRow = 5;
	CHECK(gp_ground(d, 0, 48, 32, t_gp_px(d, 0)) == t_gp_px(d, 0));   // not a 32 x 32 tile
	g_gpCol = -1;
	t_gp_free(d);
	d = t_gp_sheet(4, 9000, TRUE);                              // and one that leaves nothing bare
	CHECK(t_gp_cell(d, 0, 5, 5) == t_gp_px(d, 0));
	t_gp_free(d);
}

TEST(season_patches_join_from_cell_to_cell)
{
	BYTE *d = t_gp_sheet(4, 350, TRUE);
	int plain = 0, bare = 0, mixed = 0, seam = 0, inside = 0, odd = 0;
	for (int r = 0; r < 24; r++) for (int c = 0; c < 24; c++) {
		const DWORD *p = t_gp_cell(d, 0, c, r);
		if (p == t_gp_px(d, 0)) plain++; else if (p == t_gp_px(d, 4)) bare++; else mixed++;
		CHECK(t_gp_cell(d, 0, c, r) == p);                      // drawn again: the same pixels
		for (int y = 0; y < 64; y++) for (int x = 0; x < 64; x++) {
			int v = t_gp_px1(p, x, y);
			if (v < 0x40 || v > 0xa0 || p[y * 64 + x] != (DWORD)v * 0x010101) odd++;   // between the two looks, grey
			if (x < 63) inside = max(inside, abs(v - t_gp_px1(p, x + 1, y)));
			if (y < 63) inside = max(inside, abs(v - t_gp_px1(p, x, y + 1)));
		}
	}
	CHECK_EQ(odd, 0);
	CHECK(plain > 20); CHECK(bare > 5); CHECK(mixed > 20);
	for (int r = 0; r < 23; r++) for (int c = 0; c < 23; c++) { // across each edge the step is no larger than inside
		const DWORD *p = t_gp_cell(d, 0, c, r), *right = t_gp_cell(d, 0, c + 1, r), *below = t_gp_cell(d, 0, c, r + 1);
		for (int i = 0; i < 64; i++) {
			seam = max(seam, abs(t_gp_px1(p, 63, i) - t_gp_px1(right, 0, i)));
			seam = max(seam, abs(t_gp_px1(p, i, 63) - t_gp_px1(below, i, 0)));
		}
	}
	CHECK(inside > 0);
	CHECK(seam <= inside + 2);
	t_gp_free(d);
}

TEST(season_patches_the_same_when_made_again)
{
	BYTE *d = t_gp_sheet(4, 350, TRUE);
	static DWORD first[64 * 64];
	int c, r;
	REQUIRE(t_gp_mixed(d, &c, &r));
	memcpy(first, t_gp_cell(d, 0, c, r), sizeof first);
	gp_forget(d);                                               // the next battle
	CHECK(!g_gpCell[r][c].mix && !g_gpCell[r][c].data);
	CHECK(!memcmp(t_gp_cell(d, 0, c, r), first, sizeof first));
	t_gp_free(d);
}

TEST(season_patches_follow_a_changed_tile_and_go_with_their_set)
{
	BYTE *d = t_gp_sheet(4, 350, TRUE), *other = t_gp_sheet(4, 350, TRUE);
	int c, r, light = 0;
	REQUIRE(t_gp_mixed(d, &c, &r));
	t_gp_cell(d, 1, c, r);                                      // (one look: the cell's blended pixels stay)
	CHECK_EQ(g_gpCell[r][c].frame, 0);
	for (int i = 0; i < 64 * 64; i++) ((DWORD *)t_gp_px(d, 2))[i] = 0x00c0c0c0;
	const DWORD *p = t_gp_cell(d, 2, c, r);                     // a wall fell: another tile, blended again
	for (int i = 0; i < 64 * 64; i++) light += (p[i] & 0xff) > 0xa0;
	CHECK_EQ(g_gpCell[r][c].frame, 2);
	CHECK(light > 0);
	t_gp_cell(other, 0, c, r);                                  // a siege's second sheet in the same cell
	CHECK(g_gpCell[r][c].data == other);
	gp_forget(d);                                               // a set let go takes only its own cells
	gp_forget(NULL);
	CHECK(g_gpCell[r][c].data == other && g_gpCell[r][c].mix);
	t_gp_free(other); t_gp_free(d);
	int left = 0;
	for (r = 0; r < GP_CELLS; r++) for (c = 0; c < GP_CELLS; c++) left += g_gpCell[r][c].data || g_gpCell[r][c].mix;
	CHECK_EQ(left, 0);
}

TEST(season_patches_the_cell_on_the_screen)
{
	int col = BATTLE_COL, row = BATTLE_ROW;
	*(int *)0x004e6558 = -896; *(int *)0x004e6554 = 24;         // the zoomed view's first cell
	BATTLE_COL = 32; BATTLE_ROW = 51;
	gp_at(-896, 24); CHECK_EQ(g_gpCol, 32); CHECK_EQ(g_gpRow, 51);
	gp_at(-896 + 5 * 32, 24 + 7 * 32); CHECK_EQ(g_gpCol, 37); CHECK_EQ(g_gpRow, 58);
	BATTLE_COL = 34;                                            // scrolled by two: the same cell, two to the left
	gp_at(-896 + 3 * 32, 24 + 7 * 32); CHECK_EQ(g_gpCol, 37); CHECK_EQ(g_gpRow, 58);
	gp_at(-896 + 5, 24); CHECK_EQ(g_gpCol, -1);                 // off the grid, or before the view: no cell
	gp_at(-928, 24); CHECK_EQ(g_gpCol, -1);
	gp_at(-896, -8); CHECK_EQ(g_gpCol, -1);
	BATTLE_COL = col; BATTLE_ROW = row;
	g_gpCol = -1;
}

/* ================================ the F10 Battles switches */

TEST(battle_switches_take_effect_at_a_battle_start)
{
	g_bfSet[BF_PATH] = TRUE; g_bfSet[BF_GROUP] = FALSE; g_bfSet[BF_ENGAGE] = TRUE; g_bfSet[BF_MOPUP] = FALSE;
	for (int f = 0; f < BF_COUNT; f++) g_bfOk[f] = TRUE;
	battle_reset();
	CHECK(g_fixJitter); CHECK(!g_fixGroupMove); CHECK(g_fixEngage); CHECK(!g_fixMopUp);
	g_bfOk[BF_ENGAGE] = FALSE;                  // switched on, but its hooks are not in: needs a restart
	battle_reset();
	CHECK(!g_fixEngage);
	g_bfSet[BF_MOPUP] = TRUE;                   // a change in the middle of a battle waits for the next
	CHECK(!g_fixMopUp);
	battle_reset();
	CHECK(g_fixMopUp);
}

TEST(fixes_stay_off_in_multiplayer)
{
	CHECK(fix_on(TRUE));
	CHECK(!fix_on(FALSE));
	MP_SESSION = 1;                             // the battle fixes and Enemy tactics: single player only
	CHECK(!fix_on(TRUE));
	MP_SESSION = 0;
}

// The campaign fixes in a multiplayer game: what the host decided (dplayx's LF_NetRulesGet), whatever this
// player's own settings say; none without our dplayx or before the host's rules came.
static DWORD t_rulesV;
static int t_rulesHave;
static int WINAPI t_rules_get(DWORD *v) { *v = t_rulesV; return t_rulesHave; }
TEST(mp_rules_the_host_decides)
{
	CHECK(rule_on(RU_RATION, TRUE)); CHECK(!rule_on(RU_RATION, FALSE));   // single player: this player's settings
	MP_SESSION = 1;
	g_rulesGet = NULL;                          // the Windows DirectPlay or an older dplayx: the original rules
	CHECK(!rule_on(RU_RATION, TRUE)); CHECK(!rule_on(RU_WHEAT, TRUE));
	g_rulesGet = t_rules_get; t_rulesHave = 0; t_rulesV = ~0u;   // no rules from the host (yet)
	CHECK(!rule_on(RU_RATION, TRUE));
	t_rulesHave = 1; t_rulesV = 1u << RU_RATION | 1u << RU_SIEGE;  // the host's: ration and siege garrison
	CHECK(rule_on(RU_RATION, FALSE));           // on here too, though this player switched it off
	CHECK(rule_on(RU_SIEGE, FALSE));
	CHECK(!rule_on(RU_WHEAT, TRUE)); CHECK(!rule_on(RU_CASTLECAP, TRUE));
	t_rulesV = 0; CHECK(!rule_on(RU_SIEGE, TRUE));   // the original rules
	MP_SESSION = 0; g_rulesGet = NULL;
	CHECK(rule_on(RU_WHEAT, TRUE));
}

/* The fixes' hook sites with the code the patch expects there (the start of each game function). */
static const struct { DWORD at; BYTE code[6]; } kFixSites[] = {
	{ 0x004a79a3, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x0C } }, { 0x004508de, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x1C } },
	{ 0x0049f12f, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x1C } }, { 0x004a07f2, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x10 } },
	{ 0x004a6270, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x18 } }, { 0x0044d281, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x08 } },
	{ 0x004aa181, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x10 } }, { 0x0049edc7, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x08 } }, { 0x00436d02, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x0C } },
	{ 0x00483e55, { 0x55, 0x8B, 0xEC, 0x53, 0x56, 0x57 } }, { 0x004822ed, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x04 } },
	{ 0x0048f1dd, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x0C } }, { 0x0049005f, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x14 } },
	{ 0x004972f9, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x10 } }, { 0x00489b8d, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x04 } },
	{ 0x004954dd, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x0C } }, { 0x004832ea, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x04 } },
	{ 0x00479e90, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x24 } }, { 0x00478987, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x10 } },
	{ 0x004831d8, { 0x55, 0x8B, 0xEC, 0x53, 0x56, 0x57 } }, { 0x0047fc01, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x10 } },
	{ 0x0048a9d2, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x08 } }, { 0x0048acd2, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x04 } },
	{ 0x0048b02b, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x04 } }, { 0x00494908, { 0x55, 0x8B, 0xEC, 0x53, 0x56, 0x57 } },
	{ 0x004956cc, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x10 } }, { 0x00489654, { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x04 } },
	{ 0x00482f91, { 0x55, 0x8B, 0xEC, 0x53, 0x56, 0x57 } },
};
/* Runs the patch's start-up of the game fixes on fake code: every site but `missing` (0 = none) as expected. */
static void t_install_fixes(DWORD missing, const char *ini)
{
	memset((void *)0x00436000, 0, 0x004b0000 - 0x00436000);
	for (int i = 0; i < (int)(sizeof kFixSites / sizeof *kFixSites); i++)
		if (kFixSites[i].at != missing) memcpy((void *)kFixSites[i].at, kFixSites[i].code, 6);
	char text[256];
	snprintf(text, sizeof text, "[Multiplayer]\r\nMpLogs=0\r\n[Game]\r\n%s\r\n", ini ? ini : "");
	t_write("lords2hd.ini", text, strlen(text));
	g_chaseHookFailed = FALSE; g_dmapOn = FALSE;
	install_game_fixes();
}
TEST(fix_switches_know_when_a_restart_is_needed)
{
	t_install_fixes(0, NULL);
	for (int f = 0; f < BF_COUNT; f++) { CHECK(g_bfSet[f]); CHECK(g_bfOk[f]); }
	t_install_fixes(0x004831d8, NULL);          // the archers' melee hook didn't go in
	CHECK(g_bfOk[BF_PATH]); CHECK(g_bfOk[BF_GROUP]); CHECK(g_bfOk[BF_MOPUP]);
	CHECK(g_bfSet[BF_ENGAGE]); CHECK(!g_bfOk[BF_ENGAGE]);
	t_install_fixes(0x00483e55, NULL);          // nor the chase handler: no Mop-Up fix, no engaging
	CHECK(!g_fixMopUp); CHECK(g_chaseHookFailed);
	CHECK(!g_bfSet[BF_MOPUP]); CHECK(!g_bfOk[BF_MOPUP]); CHECK(!g_bfSet[BF_ENGAGE]);
	t_install_fixes(0x004822ed, NULL);          // nor the battle loop: none can run
	for (int f = 0; f < BF_COUNT; f++) CHECK(!g_bfOk[f]);
	// Mop-Up and engaging both off at start-up: their shared hooks were never put in, so switching either
	// on in F10 needs a restart; the other two can be switched at the next battle
	t_install_fixes(0, "MopUpFix=0\r\nEngageFix=0\r\nJitterFix=0");
	CHECK(!g_bfSet[BF_MOPUP]); CHECK(!g_bfOk[BF_MOPUP]);
	CHECK(!g_bfSet[BF_ENGAGE]); CHECK(!g_bfOk[BF_ENGAGE]);
	CHECK(!g_bfSet[BF_PATH]); CHECK(!g_bfOk[BF_PATH]);
	CHECK(g_bfOk[BF_GROUP]);
}

TEST(engage_a_line_in_front_of_the_gate_holds_by_the_moat)
{
	t_unit(8, 1, 40, 52, 2);                                        // pikemen between the gate and the drawbridge
	t_flags(38, 53, 39, 54, FL_MOAT);                               // the moat beside the bridge
	t_unit(9, 2, 42, 54, 3);                                        // an enemy 2 cells off, coming over the bridge
	g_btick = 0;
	engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_IDLE);                                // they hold the line
	t_unit_at(9, 41, 53);                                           // right beside them: fought
	engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_CHASE);
	for (int y = 53; y <= 54; y++) for (int x = 38; x <= 39; x++) BCELL(x, y)[1] = 0;   // the moat filled
	t_unit(8, 1, 40, 52, 2); t_unit_at(9, 42, 54);
	engage_idle(8);
	CHECK_EQ(FIG(8)[0x31], ST_CHASE);                               // in the open again
}

TEST(soldiers_holding_a_line_dont_chase_after_a_fight)
{
	g_fixEngage = TRUE;
	t_unit(8, 1, 20, 20, 2); t_flags(19, 21, 19, 21, FL_BLOCKED);   // pikemen by the stakes
	t_unit(9, 2, 24, 20, 3);                                        // the next enemy 4 cells off
	*(int *)0x0052eff4 = 9;
	CHECK_EQ(pick_filter(PICK_AFTER_FIGHT, 5, 8, 0, 0x1201), 0);     // they stand at the line
	t_unit_at(9, 21, 21);                                           // one right beside them: fought
	CHECK_EQ(pick_filter(PICK_AFTER_FIGHT, 5, 8, 0, 0x1201), 0x1201);
	t_unit_at(9, 24, 20); BCELL(19, 21)[1] = 0;                     // in the open: the game's chase
	CHECK_EQ(pick_filter(PICK_AFTER_FIGHT, 5, 8, 0, 0x1201), 0x1201);
	CHECK_EQ(pick_filter(PICK_AFTER_FIGHT, 5, 8, 0, 0x1200), 0x1200);   // nothing picked: untouched
	g_fixEngage = FALSE;
}
/* ================================ high ground (h_arrow_step: arrows shot up or down the 2.5D ground) */

TEST(high_ground_steps)
{
	CHECK_EQ(hg_percent(100, 100, TRUE), 100);
	CHECK_EQ(hg_percent(0, HG_STEP - 1, FALSE), 100);         // a little higher: as before
	CHECK_EQ(hg_percent(0, HG_STEP, FALSE), 90);              // shot up a step: 10% less
	CHECK_EQ(hg_percent(0, 2 * HG_STEP, TRUE), 75);           // two steps: 25% less, Legendary too
	CHECK_EQ(hg_percent(2 * HG_STEP, 0, FALSE), 100);         // shot down: only Legendary gains
	CHECK_EQ(hg_percent(HG_STEP, 0, TRUE), 110);
	CHECK_EQ(hg_percent(300, 0, TRUE), 125);
}

TEST(high_ground_rounding_comes_out_right_on_average)
{
	int sum = 0;
	for (int k = 0; k < 100; k++) sum += hg_scale(7, 110, k);   // 7.7 on average
	CHECK_EQ(sum, 770);
	sum = 0;
	for (int k = 0; k < 100; k++) sum += hg_scale(20, 75, k);
	CHECK_EQ(sum, 1500);
}

static short t_hgSeen;
static void __cdecl t_arrow_fake(void) { t_hgSeen = *(short *)(0x0057a140 + *(int *)0x0056d5b4 * 0x4c); }
static void t_arrow(int m, int fig, int kind, int tx, int ty, short dmg)
{
	memset((void *)(0x0057a100 + m * 0x4c), 0, 0x4c);
	*(short *)(0x0057a106 + m * 0x4c) = (short)fig;
	*(BYTE *)(0x0057a108 + m * 0x4c) = 1;
	*(BYTE *)(0x0057a109 + m * 0x4c) = (BYTE)kind;
	*(short *)(0x0057a10e + m * 0x4c) = (short)(tx << 5); *(short *)(0x0057a110 + m * 0x4c) = (short)(ty << 5);
	*(short *)(0x0057a140 + m * 0x4c) = dmg;
	*(int *)0x0056d5b4 = m;
}
TEST(high_ground_arrow_flies_with_the_damage_scaled_then_put_back)
{
	arrow_fn_t was = o_arrow_step;
	o_arrow_step = t_arrow_fake;
	g_highGround = TRUE; g_hgValid = TRUE; g_hgSeq = 0; g_aiLevel = 0;
	memset(g_hgCell, 0, sizeof g_hgCell);
	g_hgCell[10 * 80 + 30] = 3 * HG_STEP;                     // a hill at 30,10
	t_archer(1, 1, 10, 10, 1);
	t_arrow(5, 1, 1, 30, 10, 40);                              // shot up the hill
	h_arrow_step();
	CHECK_EQ(t_hgSeen, 30);
	CHECK_EQ(*(short *)(0x0057a140 + 5 * 0x4c), 40);           // put back
	t_arrow(5, 1, 1, 20, 10, 40);                              // level ground
	h_arrow_step();
	CHECK_EQ(t_hgSeen, 40);
	t_arrow(5, 1, 3, 30, 10, 40);                              // a siege engine's stone: never
	h_arrow_step();
	CHECK_EQ(t_hgSeen, 40);
	g_hgValid = FALSE;                                          // no ground built: as before
	t_arrow(5, 1, 1, 30, 10, 40);
	h_arrow_step();
	CHECK_EQ(t_hgSeen, 40);
	g_hgValid = TRUE;
	t_unit_at(1, 30, 10);                                      // from the hill down to 10,10
	t_arrow(5, 1, 2, 10, 10, 40);
	h_arrow_step();
	CHECK_EQ(t_hgSeen, 40);                                    // only Legendary gains
	g_aiLevel = 2;
	t_arrow(5, 1, 2, 10, 10, 40);
	h_arrow_step();
	CHECK_EQ(t_hgSeen, 50);
	*(int *)0x00553030 = 1;                                    // multiplayer: not yet
	t_arrow(5, 1, 2, 10, 10, 40);
	h_arrow_step();
	CHECK_EQ(t_hgSeen, 40);
	*(int *)0x00553030 = 0;
	g_highGround = FALSE; g_hgValid = FALSE; g_aiLevel = 0;
	o_arrow_step = was;
}
TEST(high_ground_archers_pick_the_hill_in_reach)
{
	g_highGround = TRUE; g_hgValid = TRUE; g_aiLevel = 2;
	memset(g_hgCell, 0, sizeof g_hgCell);
	for (int y = 8; y <= 12; y++) for (int x = 33; x <= 35; x++) g_hgCell[y * 80 + x] = 100;   // a rise east of 30,10
	g_hgCell[10 * 80 + 34] = 150;                              // its top
	int x = 30, y = 10;
	CHECK_EQ(ai_high_spot(&x, &y, 40, 10, 8, 40, 10), 0);      // towards the enemy at 40,10: no, it would leave its melee
	CHECK_EQ(x, 30);
	g_hgCell[6 * 80 + 29] = 150;                               // a knoll to the side, as far from the enemy
	CHECK_EQ(ai_high_spot(&x, &y, 40, 10, 11, 40, 10), 150);
	CHECK_EQ(x, 29); CHECK_EQ(y, 6);
	g_hgCell[6 * 80 + 29] = 0;
	for (int y2 = 8; y2 <= 12; y2++) for (int x2 = 33; x2 <= 35; x2++) g_hgCell[y2 * 80 + x2] = 0;
	for (int y2 = 8; y2 <= 12; y2++) for (int x2 = 25; x2 <= 27; x2++) g_hgCell[y2 * 80 + x2] = 100;   // the rise behind it instead
	g_hgCell[10 * 80 + 26] = 150;
	x = 30; y = 10;
	CHECK_EQ(ai_high_spot(&x, &y, 40, 10, 14, 40, 10), 150);   // back up the rise, still within 14 of the enemy
	CHECK_EQ(x, 26); CHECK_EQ(y, 10);
	x = 30; y = 10;
	CHECK_EQ(ai_high_spot(&x, &y, 20, 10, 12, 20, 10), 0);             // too far from what it has to reach: stays
	CHECK_EQ(x, 30);
	t_flags(25, 8, 27, 12, FL_WATER);                          // not into water
	x = 30; y = 10;
	CHECK_EQ(ai_high_spot(&x, &y, 40, 10, 14, 40, 10), 0);
	t_clear_flags();
	for (int y2 = 8; y2 <= 12; y2++) for (int x2 = 25; x2 <= 27; x2++) g_hgCell[y2 * 80 + x2] = 40;   // a small rise: not worth it
	x = 30; y = 10;
	CHECK_EQ(ai_high_spot(&x, &y, 40, 10, 14, 40, 10), 0);
	g_highGround = FALSE;                                      // the rule off: as before
	g_hgCell[10 * 80 + 26] = 300;
	CHECK_EQ(ai_high_spot(&x, &y, 40, 10, 14, 40, 10), 0);
	g_hgValid = FALSE;
}
TEST(high_ground_side_picks_the_hill_behind_not_towards_the_enemy)
{
	g_highGround = TRUE; g_hgValid = TRUE; g_aiLevel = 2; g_blog = 0;
	memset(g_hgCell, 0, sizeof g_hgCell); memset(g_aiPosSet, 0, sizeof g_aiPosSet);
	for (int i = 1; i <= 4; i++) t_unit(i, 2, 20 + i, 40, 1);       // the computer's army about 22,40
	for (int i = 5; i <= 8; i++) { t_unit(i, 1, 60, 36 + i, 2); FIG(i)[0x13] = 1; }   // the enemy about 60,42: the player's units
	for (int y = 39; y <= 41; y++) for (int x = 13; x <= 15; x++) g_hgCell[y * 80 + x] = 200;   // a hill behind it
	for (int y = 39; y <= 41; y++) for (int x = 31; x <= 33; x++) g_hgCell[y * 80 + x] = 300;   // a higher one 10 cells towards the enemy
	int px, py, ex, ey;
	g_aiLevel = 1;
	CHECK(!ai_side_position(2, &px, &py, &ex, &ey));                 // Hard: no hills (Legendary's own, the user's rule)
	CHECK_EQ(g_aiPosSet[2], 0);
	g_aiLevel = 2;
	REQUIRE(ai_side_position(2, &px, &py, &ex, &ey));
	CHECK_EQ(px, 14); CHECK_EQ(py, 40);                              // not the one in front: that would be marching at the enemy
	CHECK_EQ(ex, 60);
	g_hgCell[40 * 80 + 14] = 0;                                      // picked once: kept while the enemy stays put
	CHECK(ai_side_position(2, &px, &py, &ex, &ey));
	CHECK_EQ(px, 14);
	memset(g_hgCell, 0, sizeof g_hgCell); memset(g_aiPosSet, 0, sizeof g_aiPosSet);
	CHECK(!ai_side_position(2, &px, &py, &ex, &ey));                 // flat: no hill worth it
	CHECK_EQ(g_aiPosSet[2], 2);
	g_highGround = FALSE; g_hgValid = FALSE; g_aiLevel = 0; memset(g_aiPosSet, 0, sizeof g_aiPosSet);
	for (int i = 1; i <= 8; i++) memset(FIG(i), 0, 0x1b0);
}
TEST(high_ground_side_takes_open_ground_not_the_wood_beside_it)
{
	g_highGround = TRUE; g_hgValid = TRUE; g_aiLevel = 2; g_blog = 0;
	memset(g_hgCell, 0, sizeof g_hgCell); memset(g_aiPosSet, 0, sizeof g_aiPosSet); t_clear_flags();
	for (int i = 1; i <= 4; i++) t_unit(i, 2, 20 + i, 40, 1);       // the computer's army about 22,40
	for (int i = 5; i <= 8; i++) { t_unit(i, 1, 60, 36 + i, 2); FIG(i)[0x13] = 1; }   // the player's, about 60,42
	for (int y = 36; y <= 44; y++) for (int x = 10; x <= 16; x++) g_hgCell[y * 80 + x] = 300;   // a wood on the high ground
	t_flags(10, 36, 16, 44, FL_BLOCKED);
	for (int y = 30; y <= 32; y++) for (int x = 17; x <= 19; x++) g_hgCell[y * 80 + x] = 150;   // an open knoll
	int px, py, ex, ey;
	REQUIRE(ai_side_position(2, &px, &py, &ex, &ey));
	CHECK_EQ(px, 18); CHECK_EQ(py, 31);                              // the knoll: the trees are no place for archers
	for (int i = 1; i <= 4; i++) t_unit(i, 2, 17 + i % 3, 31 + i / 3, 1);    // the army on it, the enemy coming on (picked again)
	for (int i = 5; i <= 8; i++) { t_unit(i, 1, 40, 36 + i, 2); FIG(i)[0x13] = 1; }
	CHECK(ai_side_position(2, &px, &py, &ex, &ey));                  // keeps its hill: from on top nothing is worth climbing
	CHECK_EQ(px, 18); CHECK_EQ(py, 31); CHECK_EQ(g_aiPosSet[2], 1);
	for (int i = 5; i <= 8; i++) t_unit(i, 1, 60, 36 + i, 2);        // (moved on again) a far higher top close by: it goes there
	for (int y = 25; y <= 27; y++) for (int x = 17; x <= 19; x++) g_hgCell[y * 80 + x] = 150 + 2 * HG_STEP;
	CHECK(ai_side_position(2, &px, &py, &ex, &ey));
	CHECK_EQ(px, 18); CHECK_EQ(py, 26);
	t_flags(33, 36, 40, 46, FL_BLOCKED);                             // the reach: round a wood, not into it
	t_flags(50, 10, 54, 10, FL_BLOCKED); t_flags(50, 14, 54, 14, FL_BLOCKED); t_flags(50, 10, 50, 14, FL_BLOCKED); t_flags(54, 10, 54, 14, FL_BLOCKED);
	ai_reach_build(2);
	CHECK(g_aiReach[40 * 80 + 30]); CHECK(!g_aiReach[40 * 80 + 36]); CHECK(!g_aiReach[12 * 80 + 52]);   // (52,12: walled in)
	int x = 36, y = 41;
	REQUIRE(ai_reach_near(&x, &y, 4));
	CHECK_EQ(x, 32); CHECK_EQ(y, 41);                                // the line's place in the wood: its edge
	x = 52; y = 12;
	CHECK(!ai_reach_near(&x, &y, 1));
	g_highGround = FALSE; g_hgValid = FALSE; g_aiLevel = 0; memset(g_aiPosSet, 0, sizeof g_aiPosSet); t_clear_flags();
	for (int i = 1; i <= 8; i++) memset(FIG(i), 0, 0x1b0);
}
// The way a stuck group is sent (Hard and Legendary): along the walk round a wall, not through it.
TEST(ai_way_step_goes_round_a_wall)
{
	t_clear_flags();
	t_unit(1, 2, 30, 30, 1);
	int x = 30, y = 30;
	CHECK(ai_way_step(2, &x, &y, 38, 30)); CHECK_EQ(x, 32); CHECK_EQ(cheb(x, y, 38, 30), AI_CHARGE_DIST);   // open ground: no detour, until the charge
	t_flags(40, 1, 40, 60, FL_BLOCKED);          // a wall with its only way round at y 61
	x = 30; y = 30;
	CHECK(ai_way_step(2, &x, &y, 50, 30)); CHECK_EQ(y, 30 + AI_WAY_STEP); CHECK(x < 40);
	for (int n = 0; n < 10 && (x != 50 || y > 36); n++) {
		CHECK(ai_way_step(2, &x, &y, 50, 30));
		CHECK(ai_open(x, y));
	}
	CHECK(x > 40); CHECK(cheb(x, y, 50, 30) <= AI_CHARGE_DIST);   // step by step it comes to the other side
	t_flags(40, 61, 40, 78, FL_BLOCKED);         // the whole map shut in two: no way, and the place given stays
	x = 30; y = 30;
	CHECK(!ai_way_step(2, &x, &y, 50, 30)); CHECK_EQ(x, 30); CHECK_EQ(y, 30);
	t_clear_flags(); memset(FIG(1), 0, 0x1b0);
}
