/* t_enginewait.c - siege towers and rams wait for a way over the moat ([Game] EngineWait): the 3 x 3 route, the wait,
 * towers after the ram, the men filling on past the game's 16 points. Our own code. Included from tests.c. */

static int t_ewOrders, t_ewG, t_ewX, t_ewY, t_ewGame;
static void __cdecl t_ew_order(int g, int x, int y, int a, int b, int c) { (void)a; (void)b; (void)c; t_ewOrders++; t_ewG = g; t_ewX = x; t_ewY = y; }
static void __cdecl t_ew_game(void) { t_ewGame++; }

static int t_ewSx, t_ewSy;
static void __cdecl t_ew_slot(int x, int y, int fig, int group) { (void)fig; (void)group; t_ewSx = x; t_ewSy = y; }
static order_t t_ewOrderWas; static slot_t t_ewSlotWas;
/* A moat three rows deep (40-42) right across the field, the gate at 39-41,30 in a wall along row 30 (blocked); the ram
 * (fig 1, group 1) at 40,60, a tower (fig 2, group 2) at 60,60, men (fig 3, group 3). */
static void t_ew_start(void)
{
	t_clear_flags();
	for (int i = 0; i < 6400; i++) ((BYTE *)0x005440e7)[i * 8] = 1;
	t_flags(0, 40, 79, 42, FL_BLOCKED);
	for (int y = 40; y <= 42; y++) for (int x = 0; x < 80; x++) BCELL(x, y)[7] = 2;
	t_flags(0, 30, 79, 30, FL_BLOCKED);
	for (int x = 39; x <= 41; x++) BCELL(x, 30)[1] = FL_WATER;
	t_unit(1, 4, 40, 60, 1); FIG(1)[0x12] = 9; FIG(1)[0x31] = 0x0b;
	t_unit(2, 4, 60, 60, 2); FIG(2)[0x12] = 8; FIG(2)[0x31] = 0x0b;
	t_unit(3, 4, 20, 60, 3);
	for (int g = 1; g <= 3; g++) { GRP_B(g, 0x03) = 4; GRP_B(g, 0x01) = 0; GRP_S(g, 0x1a) = 20; GRP_S(g, 0x1c) = 199; }
	*(int *)0x0053e8fc = 1; *(int *)0x00553fb0 = 0; *(int *)0x0053e990 = 0; *(int *)0x00569588 = 0;
	*(int *)0x0056d6b0 = 0; *(int *)(0x0055cd90 + 2 * 0x20) = 40; *(int *)(0x0055cd94 + 2 * 0x20) = 30;
	battle_reset();
	g_ewOk = g_fixEngineWait = TRUE;
	o_ew_tower = o_ew_ram = o_ew_fill = o_ew_gather = t_ew_game;
	t_ewOrderWas = o_order; o_order = t_ew_order; t_ewSlotWas = o_slot; o_slot = t_ew_slot;
	t_ewOrders = t_ewGame = 0;
}
static void t_ew_end(void) { o_order = t_ewOrderWas; o_slot = t_ewSlotWas; *(int *)0x0053e8fc = 0; g_fixEngineWait = g_ewOk = FALSE; }
static void t_ew_dug(int x0, int x1) { for (int y = 40; y <= 42; y++) for (int x = x0; x <= x1; x++) { BCELL(x, y)[1] = 0; BCELL(x, y)[7] = 1; } }
static void t_ew_think(int g, void (__cdecl *f)(void)) { *(int *)0x00568458 = g; GRP_S(g, 0x1c) = 199; f(); }

TEST(engine_wait_ram_needs_a_gap_of_three)
{
	t_ew_start();
	t_ew_think(1, h_ew_ram);
	CHECK_EQ(t_ewOrders, 0); CHECK_EQ(t_ewGame, 0);          // it waits, and the game doesn't send it either
	CHECK_EQ(GRP_S(1, 0x1a), 21); CHECK_EQ(GRP_S(1, 0x1c), 0);
	CHECK(g_ewWay.found); CHECK(g_ewWay.moat > 0);
	*(int *)0x00553fb0 = 30;                                 // points enough for the game, a gap of two cells
	t_ew_dug(40, 41);
	t_ew_think(1, h_ew_ram);
	CHECK_EQ(t_ewOrders, 0);
	t_ew_dug(39, 39);                                        // three: it goes, straight up at the gate
	t_ew_think(1, h_ew_ram);
	CHECK_EQ(t_ewOrders, 1); CHECK_EQ(t_ewG, 1); CHECK_EQ(t_ewX, 40); CHECK(t_ewY < 60);
	CHECK_EQ(g_ewWay.moat, 0); CHECK_EQ(g_ewWay.gx, 40); CHECK_EQ(g_ewWay.gy, 32); CHECK_EQ(g_ewWay.dir, 0);
	t_unit_at(1, 40, 32);                                    // at its post: on into the gate
	t_ew_think(1, h_ew_ram);
	CHECK_EQ(t_ewOrders, 2); CHECK_EQ(t_ewX, 40); CHECK(t_ewY < 30);
	t_ew_end();
}

TEST(engine_wait_every_step_until_its_think)
{
	t_ew_start();
	t_ew_dug(39, 41);
	*(int *)0x00568458 = 1; GRP_S(1, 0x1c) = 5;
	h_ew_ram();
	CHECK_EQ(GRP_S(1, 0x1c), 6); CHECK_EQ(t_ewOrders, 0); CHECK_EQ(t_ewGame, 0);
	t_ew_end();
}

TEST(engine_wait_route_goes_round_to_the_gap)   // an engine asks for no route of its own: it is led in straight stretches
{
	t_ew_start();
	t_ew_dug(59, 61);
	ew_plan(1, 0, &g_ewWay);
	CHECK(g_ewWay.found); CHECK_EQ(g_ewWay.moat, 0);
	int x = 40, y = 60;
	for (int k = 0; k < 12 && !(x == 40 && y == 32); k++) {  // each stretch clear for its 3 x 3 cells all along
		int nx, ny;
		ew_plan(1, 0, &g_ewWay);
		ew_next(&g_ewWay, 0, &nx, &ny);
		while (x != nx || y != ny) {
			x += (nx > x) - (nx < x); y += (ny > y) - (ny < y);
			if (y == 32 && x == 40) break;
			CHECK_EQ(ew_foot(x, y, 0), 0);
		}
		t_unit_at(1, x, y);
	}
	CHECK_EQ(x, 40); CHECK_EQ(y, 32);
	t_ew_end();
}

TEST(engine_wait_towers_let_the_ram_go_first)
{
	t_ew_start();
	for (int x = 55; x <= 65; x++) { BCELL(x, 30)[7] = 4; BCELL(x, 30)[4] = 2; }   // a wall to dock at
	t_ew_think(2, h_ew_tower);
	CHECK_EQ(t_ewOrders, 0); CHECK_EQ(t_ewGame, 0);
	t_ew_dug(39, 41);
	t_ew_think(2, h_ew_tower);                               // the gap is there, the ram isn't through
	CHECK_EQ(t_ewOrders, 0);
	t_unit_at(1, 40, 32); FIG(1)[0x31] = 14;                 // the ram at work on the gate
	t_ew_think(2, h_ew_tower);
	CHECK_EQ(t_ewOrders, 1); CHECK_EQ(t_ewG, 2);
	CHECK(g_ewWay.gx >= 55); CHECK_EQ(g_ewWay.gy, 32); CHECK_EQ(g_ewWay.moat, 0);
	GRP_S(2, 0x1a) = 5;                                      // its first thinks, to its waiting place: the game's
	t_ew_think(2, h_ew_tower);
	CHECK_EQ(t_ewGame, 1);
	t_ew_end();
}

TEST(engine_wait_men_fill_on)
{
	t_ew_start();
	*(int *)0x00553fb0 = 15;                                 // the game's own filling
	t_ew_think(3, h_ew_fill);
	CHECK_EQ(t_ewGame, 1); CHECK_EQ(t_ewOrders, 0);
	*(int *)0x00553fb0 = 16;                                 // where it stopped for good
	t_ew_think(3, h_ew_fill);
	CHECK_EQ(t_ewGame, 1); CHECK_EQ(t_ewOrders, 1); CHECK_EQ(t_ewG, 3);
	CHECK_EQ(BCELL(t_ewX, t_ewY)[7], 2); CHECK_EQ(t_ewY, 42);   // a moat cell on the ram's way, the near row first
	CHECK(abs(t_ewX - g_ewWay.gx) <= 22);
	t_ew_think(3, h_ew_gather);
	CHECK_EQ(t_ewOrders, 2);
	t_ew_dug(39, 41);                                        // open: the game's own again
	t_ew_think(3, h_ew_fill);
	CHECK_EQ(t_ewOrders, 2); CHECK_EQ(t_ewGame, 2);
	FIG(1)[0x2c] = FIG(2)[0x2c] = 0;                         // no engine left to fill for
	for (int y = 40; y <= 42; y++) for (int x = 39; x <= 41; x++) { BCELL(x, y)[7] = 2; BCELL(x, y)[1] = FL_BLOCKED; }
	t_ew_think(3, h_ew_fill);
	CHECK_EQ(t_ewOrders, 2); CHECK_EQ(t_ewGame, 3);
	t_ew_end();
}

TEST(engine_wait_leaves_the_rest_alone)
{
	t_ew_start();
	int mp = *(int *)0x00553030;
	*(int *)0x00553030 = 1; t_ew_think(1, h_ew_ram); CHECK_EQ(t_ewGame, 1); *(int *)0x00553030 = mp;   // multiplayer
	g_fixEngineWait = FALSE; t_ew_think(1, h_ew_ram); CHECK_EQ(t_ewGame, 2); g_fixEngineWait = TRUE;
	*(int *)0x00553fb0 = 500; t_ew_think(1, h_ew_ram); CHECK_EQ(t_ewGame, 3); *(int *)0x00553fb0 = 0;   // no moat to fill
	*(int *)0x00569588 = 1; t_ew_think(1, h_ew_ram); CHECK_EQ(t_ewGame, 4); *(int *)0x00569588 = 0;     // the gate is down: home
	for (int y = 40; y <= 42; y++) for (int x = 0; x < 80; x++) BCELL(x, y)[7] = 1;                     // rock, not moat: no way at all
	t_ew_think(1, h_ew_ram); CHECK_EQ(t_ewGame, 5);
	CHECK_EQ(t_ewOrders, 0);
	t_ew_end();
}

TEST(engine_wait_sent_to_the_very_cell)   // the game gives the cell beside one under the engine itself
{
	t_ew_start();
	t_ew_dug(39, 41);
	t_ew_think(1, h_ew_ram);
	GRP_S(1, 0x22) = (short)t_ewX; GRP_S(1, 0x24) = (short)t_ewY;
	h_slot(t_ewX - 1, t_ewY, 1, 1);
	CHECK_EQ(t_ewSx, t_ewX); CHECK_EQ(t_ewSy, t_ewY);
	GRP_S(1, 0x22)++;                                        // sent elsewhere since, by the game: its own place
	h_slot(7, 8, 1, 1);
	CHECK_EQ(t_ewSx, 7); CHECK_EQ(t_ewSy, 8);
	h_slot(9, 8, 3, 3);                                      // men: the game's
	CHECK_EQ(t_ewSx, 9);
	t_ew_end();
}

TEST(engine_wait_two_towers_of_one_group)
{
	t_ew_start();
	for (int x = 55; x <= 65; x++) { BCELL(x, 30)[7] = 4; BCELL(x, 30)[4] = 2; }
	FIG(1)[0x2c] = 0;                                        // no ram
	t_unit(4, 4, 60, 34, 2); FIG(4)[0x12] = 8; FIG(4)[0x31] = 1;   // the second of the group, held up on the way: goes round it
	t_ew_dug(55, 65);
	ew_plan(2, 2, &g_ewWay);
	CHECK(g_ewWay.found);
	for (int k = 1; k <= g_ewWay.steps; k++) CHECK(cheb(g_ewWay.path[k] % 80, g_ewWay.path[k] / 80, 60, 34) >= 3);
	t_ew_think(2, h_ew_tower);
	CHECK_EQ(t_ewOrders, 1);                                 // one order for the group, a cell for each
	CHECK(g_ewTo[2] && g_ewTo[4] && g_ewTo[2] != g_ewTo[4]);
	t_ew_end();
}

TEST(engine_wait_gives_up_where_filling_gains_nothing)
{
	t_ew_start();
	*(int *)0x00553fb0 = 20;
	g_btick = 1000; t_ew_think(3, h_ew_fill); CHECK_EQ(t_ewOrders, 1);
	g_btick = 4900; t_ew_think(3, h_ew_fill); CHECK_EQ(t_ewOrders, 2);
	for (int x = 39; x <= 41; x++) { BCELL(x, 42)[1] = 0; BCELL(x, 42)[7] = 1; }   // a row gained: the time starts again
	g_btick = 5100; t_ew_think(3, h_ew_fill); CHECK_EQ(t_ewOrders, 3); CHECK(!g_ewGiven[1]);
	g_btick = 9200; t_ew_think(3, h_ew_fill); CHECK_EQ(t_ewOrders, 3); CHECK(g_ewGiven[1]);
	t_ew_think(1, h_ew_ram); CHECK_EQ(t_ewGame, 2);          // the ram: as the game would
	t_ew_think(3, h_ew_fill); CHECK_EQ(t_ewOrders, 3);       // no wall to dock at for the tower here
	battle_reset(); CHECK(!g_ewGiven[1]);
	t_ew_end();
}
