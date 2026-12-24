/* t_catapults.c - the computer's catapults stop at their range (BattleAI Legendary, sieges). Our own code. Included from
 * tests.c. */

/* A wall along row 30 (height 2), the map's point for the catapults at 40,40; a catapult (fig 1, group 1) at 40,60
 * walking there, the player's own (fig 2, group 2) beside it. */
static order_t t_clOrderWas; static slot_t t_clSlotWas; static ai_fn_t t_clThinkWas;
static void t_cl_start(int level)
{
	t_ai_battle(level);
	t_clear_flags();
	for (int i = 0; i < 6400; i++) { ((BYTE *)0x005440e7)[i * 8] = 1; ((BYTE *)0x005440e4)[i * 8] = 0; }
	for (int x = 0; x < 80; x++) { BCELL(x, 30)[7] = 4; BCELL(x, 30)[4] = 2; }
	for (int i = 1; i <= 2; i++) {
		t_unit(i, i == 1 ? 4 : 1, 40, 60, i); FIG(i)[0x12] = 7; FIG(i)[0x31] = 10; FIG_S(i, 0x170) = 160;
		FIG_S(i, 0x24) = 40; FIG_S(i, 0x26) = 40;
		GRP_B(i, 0x00) = i == 1 ? 4 : 1; GRP_B(i, 0x01) = i == 2; GRP_S(i, 0x1a) = 10; GRP_S(i, 0x1c) = 199; GRP_S(i, 0x14) = 300;
	}
	*(int *)0x0053e8fc = 1; *(int *)0x0056d6b0 = 0;
	*(int *)(0x0055cd90 + 5 * 0x20) = 40; *(int *)(0x0055cd94 + 5 * 0x20) = 40;
	g_clOk = TRUE;
	t_clThinkWas = o_cl_think; o_cl_think = t_ew_game;
	t_clOrderWas = o_order; o_order = t_ew_order; t_clSlotWas = o_slot; o_slot = t_ew_slot;
	t_ewOrders = t_ewGame = 0; memset(g_clShot, 0, sizeof g_clShot);
}
static void t_cl_end(void)
{
	o_order = t_clOrderWas; o_slot = t_clSlotWas; o_cl_think = t_clThinkWas; g_clOk = FALSE;
	*(int *)0x0053e8fc = 0; *(int *)0x00553030 = 0; g_aiParts = AI_ALL;
}
static BOOL t_cl_stops(int fig, int y)
{
	t_unit_at(fig, 40, y); FIG_S(fig, 0x24) = 40; FIG_S(fig, 0x26) = 40; FIG(fig)[0x31] = 10;
	cl_check(fig, 0);
	return FIG_S(fig, 0x26) == y;
}

TEST(catapults_legendary_stop_when_the_wall_is_in_range)
{
	t_cl_start(2);
	CHECK(!t_cl_stops(1, 60));                              // 30 squares away: walks on
	CHECK(!t_cl_stops(1, 51));
	CHECK(t_cl_stops(1, 50));                               // 20: here
	CHECK(!t_cl_stops(2, 50));                              // yours goes where you sent it
	FIG(1)[0x12] = 8; CHECK(!t_cl_stops(1, 50));            // a tower has to reach the wall
	t_cl_end();
}

TEST(catapults_keep_the_games_walk_elsewhere)
{
	t_cl_start(1); CHECK(!t_cl_stops(1, 50)); t_cl_end();   // Hard
	t_cl_start(0); CHECK(!t_cl_stops(1, 50)); t_cl_end();   // Normal
	t_cl_start(2); *(int *)0x00553030 = 1; CHECK(!t_cl_stops(1, 50)); t_cl_end();   // multiplayer
	t_cl_start(2); *(int *)0x0053e8fc = 0; CHECK(!t_cl_stops(1, 50)); t_cl_end();   // a field battle
	t_cl_start(2); g_aiParts = AI_ALL & ~AI_CATS; CHECK(!t_cl_stops(1, 50)); t_cl_end();
	t_cl_start(1); t_unit_at(1, 40, 50); GRP_S(1, 0x1a) = 40; t_ew_think(1, h_cl_think);
	CHECK_EQ(t_ewOrders, 0); CHECK_EQ(t_ewGame, 1); t_cl_end();                     // Hard: the game's own think
}

TEST(catapults_in_range_are_not_sent_closer)
{
	t_cl_start(2);
	t_unit_at(1, 40, 50);
	h_slot(41, 40, 1, 1); CHECK_EQ(t_ewSx, 40); CHECK_EQ(t_ewSy, 50);      // the walk to the map's point: stays
	h_slot(40, 30, 1, 1); CHECK_EQ(t_ewSx, 40); CHECK_EQ(t_ewSy, 30);      // the order to shoot at the wall goes through
	t_unit_at(1, 40, 55);
	h_slot(41, 40, 1, 1); CHECK_EQ(t_ewSx, 41); CHECK_EQ(t_ewSy, 40);      // out of range: on its way
	t_unit_at(2, 40, 50);
	h_slot(41, 40, 2, 2); CHECK_EQ(t_ewSx, 41); CHECK_EQ(t_ewSy, 40);      // yours
	t_cl_end();
}

TEST(catapults_shoot_when_the_game_would_at_the_wall_before_the_army)
{
	t_cl_start(2);
	t_unit_at(1, 30, 50); FIG(1)[0x31] = 0x0b;
	t_ew_think(1, h_cl_think); CHECK_EQ(t_ewOrders, 0); CHECK_EQ(t_ewGame, 1);   // think 10: not yet
	GRP_S(1, 0x1a) = 31;
	t_ew_think(1, h_cl_think);
	CHECK_EQ(t_ewOrders, 1); CHECK_EQ(t_ewX, 40); CHECK_EQ(t_ewY, 30); CHECK_EQ(GRP_S(1, 0x1c), 0); CHECK_EQ(t_ewGame, 1);
	FIG(1)[0x31] = 0x0c;                                    // shooting: left to it
	t_ew_think(1, h_cl_think); CHECK_EQ(t_ewOrders, 1); CHECK_EQ(t_ewGame, 2);
	FIG(1)[0x31] = 0x0b; t_unit_at(1, 40, 60);              // it doesn't reach: the game's own rules
	t_ew_think(1, h_cl_think); CHECK_EQ(t_ewOrders, 1); CHECK_EQ(t_ewGame, 3);
	t_cl_end();
}

TEST(catapults_shoot_again_without_the_games_pause)   // the user's siege: idle 800 to 1000 steps after every wall
{
	t_cl_start(2);
	t_unit_at(1, 40, 50); FIG(1)[0x31] = 0x0b; GRP_S(1, 0x1a) = 27;
	t_ew_think(1, h_cl_think); CHECK_EQ(t_ewOrders, 0);     // hasn't shot yet: from think 31 on
	FIG(1)[0x31] = 0x0c; GRP_S(1, 0x1a) = 35;
	t_ew_think(1, h_cl_think); CHECK_EQ(t_ewOrders, 0);
	FIG(1)[0x31] = 0x0b; GRP_S(1, 0x1a) = 27;               // its wall has fallen: the game's count is back to 27
	BCELL(40, 30)[7] = 1; BCELL(40, 30)[4] = 0;
	*(int *)0x00568458 = 1; GRP_S(1, 0x1c) = 50;
	h_cl_think(); CHECK_EQ(t_ewOrders, 0);                  // at its next think, not before
	t_ew_think(1, h_cl_think);
	CHECK_EQ(t_ewOrders, 1); CHECK_EQ(t_ewY, 30); CHECK_EQ(abs(t_ewX - 40), 1);
	FIG(1)[0x31] = 0x0b; t_unit_at(1, 40, 60);              // the next one is out of range: it walks first
	t_ew_think(1, h_cl_think); CHECK_EQ(t_ewOrders, 1);
	t_cl_end();
}

TEST(catapults_turn_to_the_next_wall_when_theirs_has_fallen)
{
	t_cl_start(2);
	t_unit_at(1, 40, 50); FIG(1)[0x31] = 0x0c; GRP_S(1, 0x22) = 40; GRP_S(1, 0x24) = 30; GRP_S(1, 0x16) = 40; GRP_S(1, 0x18) = 30;
	*(int *)0x00568458 = 1; GRP_S(1, 0x1c) = 50; GRP_S(1, 0x14) = 1;
	h_cl_think(); CHECK_EQ(t_ewOrders, 0);                  // it still stands
	BCELL(40, 30)[7] = 1; BCELL(40, 30)[4] = 0;
	GRP_S(1, 0x14) = 200; h_cl_think(); CHECK_EQ(t_ewOrders, 0);
	GRP_S(1, 0x24) = 40; GRP_S(1, 0x14) = 1; h_cl_think(); CHECK_EQ(t_ewOrders, 0);   // it brought it down itself: the game's pause
	GRP_S(1, 0x24) = 30;
	GRP_S(1, 0x14) = 1; h_cl_think();                       // the places are handed out again: the next one along
	CHECK_EQ(t_ewOrders, 1); CHECK_EQ(t_ewY, 30); CHECK_EQ(abs(t_ewX - 40), 1);
	t_cl_end();
}
