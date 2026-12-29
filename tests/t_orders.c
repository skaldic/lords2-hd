/* t_orders.c - the new battle orders (1.8.0 B2): stop, hold, attack-move, the queue, skirmish and hold fire, carried in
 * the order's facing byte (ORD_*). Our own code. Included by tests.c.
 * The game's order function is a stand-in here (t_order_stub): it notes each call and, as FUN_00479e90 does, sets the
 * group's destination and its re-form flag (+0x13). */

static int t_ordCalls, t_ordG, t_ordX, t_ordY, t_ordFacing;
static void __cdecl t_order_stub(int g, int x, int y, int target, int fire, int facing)
{
	(void)target; (void)fire;
	t_ordCalls++; t_ordG = g; t_ordX = x; t_ordY = y; t_ordFacing = facing;
	if (g >= 1 && g < 0x51) { GRP_S(g, 0x22) = (short)x; GRP_S(g, 0x24) = (short)y; GRP_B(g, 0x13) = 1; }
}
/* A group record: side, yours (human) or the computer's, kind (1 archers, 2-4 melee), units, centre. */
static void t_ogroup(int g, int side, int human, int kind, int units, int cx, int cy)
{
	GRP_B(g, 0x00) = (BYTE)side; GRP_B(g, 0x01) = (BYTE)human; GRP_B(g, 0x02) = (BYTE)units; GRP_B(g, 0x08) = (BYTE)kind;
	GRP_S(g, 0x1e) = (short)cx; GRP_S(g, 0x20) = (short)cy;
}
static void t_orders_setup(void)
{
	o_order = t_order_stub; t_ordCalls = 0; t_ordFacing = -1;
	g_ordOn = TRUE; g_btick = 100;
}
/* n steps of the orders (the battle loop's part before the units' own), the step count going on */
static void t_ord_steps(int n) { for (int k = 0; k < n; k++) { ord_step(); g_btick++; } }

TEST(orders_game_values_pass_through)   // facing 0-2 (a click, H, V) reach the game as before
{
	t_orders_setup();
	t_ogroup(3, 1, 1, 3, 1, 20, 20); t_unit(1, 1, 20, 20, 3);
	h_order(3, 30, 31, 0, 0, 0);
	CHECK_EQ(t_ordCalls, 1); CHECK_EQ(t_ordFacing, 0); CHECK_EQ(t_ordX, 30);
	h_order(3, 30, 31, 0, 0, 2);
	CHECK_EQ(t_ordCalls, 2); CHECK_EQ(t_ordFacing, 2);
	CHECK(!g_ordAny);                           // no state of ours: nothing runs
}

TEST(orders_never_reach_the_game_as_a_formation)
{
	t_orders_setup();
	t_ogroup(3, 1, 1, 3, 1, 20, 20); t_unit(1, 1, 20, 20, 3);
	for (int v = ORD_FIRST; v <= 0xff; v++) {
		t_ordFacing = -1;
		h_order(3, 30, 30, 0, 0, v);
		CHECK(t_ordFacing < ORD_FIRST);          // the game got 0 (an order to a cell) or nothing
		memset(&g_ord[3], 0, sizeof g_ord[3]);
	}
	t_ordCalls = 0;                             // unknown orders (0xa0 up, an argument where there is none) do nothing
	h_order(3, 30, 30, 0, 0, 0xa0); h_order(3, 30, 30, 0, 0, 0x11); h_order(3, 30, 30, 0, 0, 0x62);
	CHECK_EQ(t_ordCalls, 0); CHECK(!ord_has(&g_ord[3]));
	h_order(7, 30, 30, 0, 0, ORD_HOLD);         // no such group
	CHECK_EQ(t_ordCalls, 0); CHECK(!g_ordAny);
}

TEST(orders_split_takes_only_its_own_two_flags)   // a byte from the network with others set is ignored whole
{
	t_orders_setup();
	t_ogroup(3, 1, 1, 3, 1, 20, 20); t_unit(1, 1, 20, 20, 3);
	GROUP_HUNTING(3) = 0;
	static const int kBad[] = { ORD_SPLIT | 4, ORD_SPLIT | 7, ORD_SPLIT | 8, ORD_SPLIT | 15, 0x100 | ORD_SPLIT | 3 };
	for (int k = 0; k < (int)(sizeof kBad / sizeof *kBad); k++) {
		ord_verb(3, 20, 20, kBad[k]);
		CHECK(!g_ord[3].hold); CHECK(!g_ord[3].mop); CHECK_EQ(GROUP_HUNTING(3), 0); CHECK(!g_ordAny);
	}
	ord_verb(3, 20, 20, ORD_SPLIT | 1); CHECK(g_ord[3].hold); CHECK(!g_ord[3].mop);       // the group it came from held
	ord_verb(3, 20, 20, ORD_SPLIT); CHECK(!g_ord[3].hold);
	ord_verb(3, 20, 20, ORD_SPLIT | 2); CHECK(g_ord[3].mop); CHECK_EQ(GROUP_HUNTING(3), 1);   // ... or hunted
	CHECK_EQ(t_ordCalls, 0);                                                             // nobody is sent anywhere
}

TEST(orders_stop_stands_at_the_centre)   // FUN_0048b386: +0x10 cleared, an order to the group's centre
{
	t_orders_setup();
	t_ogroup(3, 1, 1, 3, 2, 24, 26); t_unit(1, 1, 24, 26, 3); t_unit(2, 1, 25, 26, 3);
	GRP_B(3, 0x10) = 5; GROUP_HUNTING(3) = 1;
	h_order(3, 70, 70, 0, 0, ORD_STOP);         // (the x,y of the message don't matter)
	CHECK_EQ(t_ordCalls, 1); CHECK_EQ(t_ordG, 3); CHECK_EQ(t_ordX, 24); CHECK_EQ(t_ordY, 26); CHECK_EQ(t_ordFacing, 0);
	CHECK_EQ(GRP_B(3, 0x10), 0); CHECK_EQ(GROUP_HUNTING(3), 0);
	CHECK(!g_ord[3].hold);
}

TEST(orders_hold_stops_the_chase)
{
	t_orders_setup();
	t_ogroup(3, 1, 1, 3, 3, 20, 20);
	t_unit(1, 1, 20, 20, 3); t_unit(2, 1, 21, 20, 3); t_unit(4, 1, 22, 20, 3);
	t_ogroup(5, 1, 1, 3, 1, 40, 20); t_unit(5, 1, 40, 20, 5);   // another group of yours
	t_ogroup(9, 2, 0, 3, 2, 26, 20); t_unit(9, 2, 26, 20, 9); t_unit(10, 2, 23, 20, 9);
	h_order(3, 0, 0, 0, 0, ORD_HOLD);
	CHECK(g_ord[3].hold); CHECK(g_ordAny);
	BYTE *a = FIG(1), *b = FIG(2), *c = FIG(4), *o = FIG(5);
	a[0x31] = ST_CHASE; a[0x174] = 9;              // after a fight, going for an enemy 6 cells off
	b[0x31] = ST_WAIT; b[0x2f] = ST_CHASE; b[0x174] = 9; b[0x30] = 4;   // waiting on its way to one
	c[0x31] = ST_CHASE; c[0x174] = 10;             // right beside it: a fight, left alone
	o[0x31] = ST_CHASE; o[0x174] = 9;              // not on hold
	t_ord_steps(1);
	CHECK_EQ(a[0x31], ST_IDLE); CHECK_EQ(a[0x174], 0);
	CHECK_EQ(b[0x31], ST_IDLE); CHECK_EQ(b[0x2f], 0); CHECK_EQ(b[0x30], 0);
	CHECK_EQ(c[0x31], ST_CHASE); CHECK_EQ(c[0x174], 10);
	CHECK_EQ(o[0x31], ST_CHASE);
	a[0x16a] = 1; a[0x31] = 17; FIG_S(1, 0x1a4) = 0;   // an archer on a fire order stands and shoots
	t_ord_steps(1);
	CHECK_EQ(a[0x31], 17); CHECK_EQ(FIG_S(1, 0x1a4), 1);
	GROUP_HUNTING(3) = 1;                          // Charge: the hold ends
	a[0x31] = ST_CHASE; a[0x174] = 9;
	t_ord_steps(1);
	CHECK(!g_ord[3].hold); CHECK_EQ(a[0x31], ST_CHASE);
}

TEST(orders_a_plain_order_ends_hold_attack_and_queue_but_not_the_modes)
{
	t_orders_setup();
	t_ogroup(3, 1, 1, 1, 1, 20, 20); t_archer(1, 1, 20, 20, 3);
	h_order(3, 0, 0, 0, 0, ORD_SKIRMISH | 1);
	h_order(3, 0, 0, 0, 0, ORD_HOLDFIRE | 1);
	h_order(3, 0, 0, 0, 0, ORD_HOLD);
	h_order(3, 40, 40, 0, 0, ORD_QUEUE);           // (it was just ordered: waits its turn)
	CHECK(g_ord[3].hold); CHECK_EQ(g_ord[3].qn, 1);
	h_order(3, 50, 50, 0, 0, 0);                   // your click
	CHECK(!g_ord[3].hold); CHECK_EQ(g_ord[3].qn, 0);
	CHECK(g_ord[3].skirmish); CHECK(g_ord[3].holdFire);
	h_order(3, 0, 0, 0, 0, ORD_SKIRMISH); h_order(3, 0, 0, 0, 0, ORD_HOLDFIRE);
	CHECK(!g_ordAny);
}

TEST(orders_queue_takes_the_next_waypoint_on_arrival)
{
	t_orders_setup();
	t_ogroup(3, 1, 1, 3, 1, 20, 20); t_unit(1, 1, 20, 20, 3);
	h_order(3, 30, 20, 0, 0, ORD_QUEUE);           // standing: at once
	CHECK_EQ(t_ordCalls, 1); CHECK_EQ(t_ordX, 30); CHECK(g_ord[3].moving); CHECK_EQ(g_ord[3].qn, 0);
	h_order(3, 30, 30, 0, 0, ORD_QUEUE);
	h_order(3, 20, 30, 0, 0, ORD_QATTACK);
	CHECK_EQ(g_ord[3].qn, 2); CHECK_EQ(t_ordCalls, 1);
	FIG(1)[0x31] = ST_MARCH;
	t_ord_steps(40);                               // walking: nothing new
	CHECK_EQ(t_ordCalls, 1);
	FIG(1)[0x31] = ST_IDLE; t_unit_at(1, 30, 20); GRP_B(3, 0x13) = 0;   // there, re-formed
	t_ord_steps(1);
	CHECK_EQ(t_ordCalls, 2); CHECK_EQ(t_ordX, 30); CHECK_EQ(t_ordY, 30); CHECK_EQ(g_ord[3].qn, 1);
	t_ord_steps(5);                                // just ordered: its units haven't set off, it isn't there
	CHECK_EQ(t_ordCalls, 2);
	GRP_B(3, 0x13) = 0; t_ord_steps(ORD_ARRIVE);
	CHECK_EQ(t_ordCalls, 3); CHECK_EQ(t_ordX, 20); CHECK_EQ(t_ordY, 30);
	CHECK_EQ(g_ord[3].am, AM_WALK); CHECK_EQ(g_ord[3].qn, 0);
	for (int k = 0; k < 10; k++) h_order(3, 10 + k, 10, 0, 0, ORD_QUEUE);   // at most 8 wait
	CHECK_EQ(g_ord[3].qn, ORD_QMAX);
	h_order(3, 0, 0, 0, 0, ORD_STOP);              // stop empties it
	CHECK_EQ(g_ord[3].qn, 0); CHECK_EQ(g_ord[3].am, AM_NONE);
}

TEST(orders_attack_move_melee_charges_what_it_meets)
{
	t_orders_setup();
	t_ogroup(3, 1, 1, 3, 3, 20, 20); t_unit(1, 1, 20, 20, 3); t_unit(2, 1, 21, 20, 3); t_unit(3, 1, 22, 20, 3);
	t_ogroup(9, 2, 0, 2, 2, 20, 40); t_unit(9, 2, 20, 40, 9); t_unit(10, 2, 21, 41, 9);
	t_ogroup(11, 2, 0, 2, 1, 60, 60); t_unit(11, 2, 60, 60, 11);
	h_order(3, 20, 60, 0, 0, ORD_ATTACK);
	CHECK_EQ(t_ordCalls, 1); CHECK_EQ(t_ordX, 20); CHECK_EQ(t_ordY, 60); CHECK_EQ(g_ord[3].am, AM_WALK);
	FIG(1)[0x31] = ST_MARCH; FIG(2)[0x31] = ST_MARCH; FIG(3)[0x31] = ST_MARCH;
	t_ord_steps(16);                               // nobody near
	CHECK_EQ(g_ord[3].am, AM_WALK); CHECK_EQ(FIG(1)[0x31], ST_MARCH);
	t_unit_at(1, 20, 37); t_unit_at(2, 21, 36);    // 3 cells from group 9's units
	t_ord_steps(8);
	CHECK_EQ(g_ord[3].am, AM_FIGHT);
	CHECK_EQ(FIG(1)[0x31], ST_CHASE); CHECK_EQ(FIG(1)[0x174], 9);   // each at its nearest man of that group
	CHECK_EQ(FIG(2)[0x31], ST_CHASE); CHECK_EQ(FIG(2)[0x174], 9);
	CHECK_EQ(FIG(3)[0x31], ST_MARCH); CHECK_EQ(FIG(3)[0x174], 0);   // one far behind (20 cells) doesn't go
	CHECK_EQ(GROUP_HUNTING(3), 0);                 // no charge across the field (no hunting flag)
	FIG(1)[0x31] = ST_MELEE; FIG(2)[0x31] = ST_MELEE;
	FIG(9)[0x2c] = 0; FIG(10)[0x2c] = 0; GRP_B(9, 0x02) = 0;   // they won
	t_ord_steps(8);
	CHECK_EQ(g_ord[3].am, AM_FIGHT); CHECK_EQ(t_ordCalls, 1);   // still fighting
	FIG(1)[0x31] = ST_IDLE; FIG(2)[0x31] = ST_IDLE;
	t_ord_steps(8);
	CHECK_EQ(g_ord[3].am, AM_WALK); CHECK_EQ(t_ordCalls, 2); CHECK_EQ(t_ordX, 20); CHECK_EQ(t_ordY, 60);   // on its way again
}

TEST(orders_attack_move_melee_walks_past_an_enemy_across_water)
{
	t_orders_setup();
	t_ogroup(3, 1, 1, 3, 1, 20, 20); t_unit(1, 1, 20, 20, 3);
	t_ogroup(9, 2, 0, 2, 1, 20, 23); t_unit(9, 2, 20, 23, 9);
	t_flags(0, 21, 79, 22, FL_WATER);              // a river between them, no bridge
	h_order(3, 60, 20, 0, 0, ORD_ATTACK);
	FIG(1)[0x31] = ST_MARCH;
	t_ord_steps(16);
	CHECK_EQ(g_ord[3].am, AM_WALK); CHECK_EQ(FIG(1)[0x31], ST_MARCH);
}

TEST(orders_attack_move_chasers_let_runners_go)
{
	t_orders_setup();
	t_ogroup(3, 1, 1, 3, 1, 20, 20); t_unit(1, 1, 20, 20, 3);
	t_ogroup(9, 2, 0, 2, 1, 40, 40); t_unit(9, 2, 40, 40, 9);
	h_order(3, 20, 60, 0, 0, ORD_ATTACK);
	g_ord[3].am = AM_FIGHT;
	FIG(1)[0x31] = ST_CHASE; FIG(1)[0x174] = 9;    // 20 cells off
	t_ord_steps(8);
	CHECK(FIG(1)[0x31] != ST_CHASE); CHECK_EQ(FIG(1)[0x174], 0);
}

TEST(orders_attack_move_archers_stop_to_shoot)
{
	t_orders_setup();
	t_ogroup(3, 1, 1, 1, 2, 20, 20);
	t_archer(1, 1, 20, 20, 3); t_archer(2, 1, 21, 20, 3);
	FIG_S(1, 0x170) = 8 * 10; FIG_S(2, 0x170) = 8 * 10;   // range 10
	t_ogroup(9, 2, 0, 3, 1, 20, 50); t_unit(9, 2, 20, 50, 9);
	h_order(3, 20, 60, 0, 0, ORD_ATTACK);
	FIG(1)[0x31] = ST_MARCH; FIG(2)[0x31] = ST_MARCH;
	t_ord_steps(8);
	CHECK_EQ(g_ord[3].am, AM_WALK);
	t_unit_at(1, 20, 41); t_unit_at(2, 21, 42); GRP_S(3, 0x1e) = 20; GRP_S(3, 0x20) = 41;   // 9 and 8 cells
	t_ord_steps(8);
	CHECK_EQ(g_ord[3].am, AM_SHOOT);
	CHECK_EQ(FIG(1)[0x31], ST_IDLE); CHECK_EQ(FIG_S(1, 0x24), 20); CHECK_EQ(FIG_S(1, 0x26), 41);   // stand where they are
	CHECK_EQ(GRP_S(3, 0x22), 20); CHECK_EQ(GRP_S(3, 0x24), 41);
	int calls = t_ordCalls;
	FIG(9)[0x2c] = 0; GRP_B(9, 0x02) = 0;          // gone
	t_ord_steps(40);
	CHECK_EQ(t_ordCalls, calls);                   // not before a second without an enemy
	t_ord_steps(AM_QUIET);
	CHECK_EQ(g_ord[3].am, AM_WALK); CHECK_EQ(t_ordCalls, calls + 1); CHECK_EQ(t_ordY, 60);
}

TEST(orders_hold_fire_keeps_the_shot)
{
	t_orders_setup();
	t_ogroup(3, 1, 1, 1, 2, 20, 20); t_archer(1, 1, 20, 20, 3); t_archer(2, 1, 21, 20, 3);
	t_ogroup(5, 1, 1, 1, 1, 30, 20); t_archer(5, 1, 30, 20, 5);
	h_order(3, 0, 0, 0, 0, ORD_HOLDFIRE | 1);
	FIG_S(1, 0x180) = 30; FIG_S(5, 0x180) = 30;    // the shot counter (FUN_00483337)
	FIG(2)[0x31] = 17; FIG(2)[0x174] = 40;         // on a fire order
	t_ord_steps(1);
	CHECK_EQ(FIG_S(1, 0x180), 0); CHECK_EQ(FIG(2)[0x31], ST_IDLE); CHECK_EQ(FIG(2)[0x174], 0);
	CHECK_EQ(FIG_S(5, 0x180), 30);                 // another group fires at will
	h_order(3, 0, 0, 0, 0, ORD_HOLDFIRE);          // fire at will
	FIG_S(1, 0x180) = 30;
	t_ord_steps(1);
	CHECK_EQ(FIG_S(1, 0x180), 30);
}

TEST(orders_skirmish_steps_back_from_melee)
{
	t_orders_setup();
	t_ogroup(3, 1, 1, 1, 1, 20, 20); t_archer(1, 1, 20, 20, 3);
	t_ogroup(9, 2, 0, 3, 1, 20, 23); BYTE *e = t_unit(9, 2, 20, 23, 9);
	e[0x31] = ST_MARCH;                            // coming at it, 3 cells off
	t_ord_steps(8);
	CHECK_EQ(FIG(1)[0x31], ST_IDLE);               // no skirmish: it stands (EngageFix's own needs 2 cells)
	h_order(3, 0, 0, 0, 0, ORD_SKIRMISH | 1);
	t_ord_steps(8);
	CHECK_EQ(FIG(1)[0x31], ST_MARCH);
	CHECK(FIG_S(1, 0x26) < 20);                    // away from it
	CHECK_EQ(cheb(20, 20, FIG_S(1, 0x24), FIG_S(1, 0x26)), 3);
	// no room behind (a wall of stakes): it stands
	t_battle_reset(); t_orders_setup();
	t_ogroup(3, 1, 1, 1, 1, 20, 20); t_archer(1, 1, 20, 20, 3);
	t_ogroup(9, 2, 0, 3, 1, 20, 23); e = t_unit(9, 2, 20, 23, 9); e[0x31] = ST_MARCH;
	t_flags(10, 10, 30, 19, FL_BLOCKED);
	t_flags(10, 20, 18, 20, FL_BLOCKED); t_flags(22, 20, 30, 20, FL_BLOCKED);
	h_order(3, 0, 0, 0, 0, ORD_SKIRMISH | 1);
	t_ord_steps(8);
	CHECK_EQ(FIG(1)[0x31], ST_IDLE);
	CHECK(g_aNext[1] > g_btick);                   // looks again in a second
}

TEST(orders_a_gone_or_new_group_forgets)
{
	t_orders_setup();
	t_ogroup(3, 1, 1, 3, 1, 20, 20); t_unit(1, 1, 20, 20, 3);
	h_order(3, 0, 0, 0, 0, ORD_HOLD);
	GRP_B(3, 0x02) = 0;                            // all dead
	t_ord_steps(1);
	CHECK(!ord_has(&g_ord[3])); CHECK(!g_ordAny);
	GRP_B(3, 0x02) = 1;
	h_order(3, 0, 0, 0, 0, ORD_HOLD);
	BYTE before[0x51] = { 0 };
	before[3] = 1; GRP_B(3, 0x02) = 3;             // a selection made it a new group
	ord_regrouped(before);
	CHECK(!ord_has(&g_ord[3]));
}

TEST(orders_nothing_changes_without_them)   // Classic: with no order of ours the step touches nothing
{
	t_orders_setup();
	t_ogroup(3, 1, 1, 3, 2, 20, 20); t_unit(1, 1, 20, 20, 3); t_unit(2, 1, 21, 20, 3);
	t_ogroup(9, 2, 0, 3, 1, 22, 20); t_unit(9, 2, 22, 20, 9);
	FIG(1)[0x31] = ST_CHASE; FIG(1)[0x174] = 9;
	static BYTE figs[81 * 0x1b0], grps[0x51 * 0x34];
	memcpy(figs, FIG(0), sizeof figs); memcpy(grps, (void *)0x00566520, sizeof grps);
	h_order(3, 40, 40, 0, 0, 0);                   // (a plain order: the stand-in changes the destination)
	memcpy(grps, (void *)0x00566520, sizeof grps);
	t_ord_steps(200);
	CHECK(!memcmp(figs, FIG(0), sizeof figs)); CHECK(!memcmp(grps, (void *)0x00566520, sizeof grps));
	CHECK_EQ(t_ordCalls, 1);
}

static int t_netCalls, t_netType, t_netVerb, t_netX, t_maskCalls;
static BYTE t_netSel[0x51];
static void __cdecl t_net_stub(int type, int to)
{
	(void)to; t_netCalls++; t_netType = type; t_netVerb = *(int *)0x0059154c; t_netX = *(int *)0x00553f14;
	for (int i = 1; i < 0x51; i++) t_netSel[i] = FIG(i)[0x09];   // the selection the message is built from
}
static void __cdecl t_mask_stub(unsigned p) { (void)p; t_maskCalls++; }
TEST(orders_send_single_player_and_multiplayer)
{
	t_orders_setup();
	t_ogroup(3, 1, 1, 3, 2, 20, 20); t_unit(1, 1, 20, 20, 3); t_unit(2, 1, 21, 20, 3);
	t_ogroup(4, 1, 1, 3, 1, 30, 20); t_unit(5, 1, 30, 20, 4);
	CHECK(order_hold(3)); CHECK(g_ord[3].hold);                 // single player: at once
	CHECK(order_attack_move(4, 30, 60)); CHECK_EQ(g_ord[4].am, AM_WALK);
	CHECK(!order_send(3, 1, 1, 5));                              // not an order
	g_ordOn = FALSE; CHECK(!order_stop(3)); g_ordOn = TRUE;
	ord_reset();
	g_ordNetSend = t_net_stub; g_ordMask = t_mask_stub; t_netCalls = 0;
	mp_order_clear(); g_mpOrderSend = ord_mp_send;
	MP_SESSION = 1; *(int *)0x0057c8cc = 1;
	g_rulesGet = NULL;
	CHECK(!order_hold(3)); CHECK_EQ(mp_order_pending(), 0);    // not every PC runs this DLL: not sent
	CHECK(order_send(3, 25, 25, 0));                             // (a plain move is the game's own: always)
	CHECK_EQ(t_netCalls, 0); CHECK_EQ(mp_order_pending(), 1);   // to the pacer, sent the next frame
	CHECK_EQ(mp_order_drain(g_mpOrderSend), 1); CHECK_EQ(t_netCalls, 1);
	g_rulesGet = t_rules_get; t_rulesHave = 1; t_rulesV = 1u << RU_ORDERS;
	FIG(5)[0x09] = 1;                                            // your selection: group 4
	FIG(2)[0x31] = ST_DYING;                                     // (a dying unit is still in the group: selected too,
	                                                             // or the game would make the rest a new group)
	short n0 = ((short *)0x00553100)[1];
	*(int *)0x00553f14 = 77;
	CHECK(order_attack_move(3, 40, 50));
	CHECK_EQ(((short *)0x00553100)[1], n0);                      // (the number is counted when it goes out)
	*(unsigned *)0x0053f238 = 1;                                 // paused: the sender doesn't take it
	CHECK_EQ(mp_order_drain(g_mpOrderSend), 0); CHECK_EQ(t_netCalls, 1); CHECK_EQ(mp_order_pending(), 1);
	*(unsigned *)0x0053f238 = 0;
	CHECK_EQ(mp_order_drain(g_mpOrderSend), 1);
	CHECK_EQ(t_netCalls, 2); CHECK_EQ(t_netType, 0x43); CHECK_EQ(t_netVerb, ORD_ATTACK); CHECK_EQ(t_netX, 40);
	CHECK_EQ(t_netSel[1], 1); CHECK_EQ(t_netSel[2], 1); CHECK_EQ(t_netSel[5], 0);   // sent as group 3's units
	CHECK_EQ(FIG(5)[0x09], 1); CHECK_EQ(FIG(1)[0x09], 0);       // your selection back
	CHECK_EQ(*(int *)0x00553f14, 77);
	CHECK_EQ(((short *)0x00553100)[1], n0 + 1);                  // one order number
	CHECK(!ord_has(&g_ord[3]));                                  // carried out when the message comes back, not here
	CHECK(t_maskCalls >= 1);
	// hold fire is a setting: a move given after it doesn't take its place, and queued waypoints go behind
	CHECK(order_hold_fire(3, TRUE)); CHECK(order_send(3, 30, 30, 0)); CHECK(order_queue_add(3, 35, 35));
	CHECK_EQ(mp_order_pending(), 3);
	CHECK(order_send(3, 31, 31, 0));                             // a new move: the waiting move and waypoint go
	CHECK_EQ(mp_order_pending(), 2);
	mp_order_drain(g_mpOrderSend); CHECK_EQ(t_netVerb, ORD_HOLDFIRE | 1);
	mp_order_drain(g_mpOrderSend); CHECK_EQ(t_netVerb, 0); CHECK_EQ(t_netX, 31);
	// a group that is gone: nothing goes out, the order is used up
	int calls = t_netCalls;
	CHECK(order_send(9, 10, 10, 0)); CHECK_EQ(mp_order_drain(g_mpOrderSend), 1); CHECK_EQ(t_netCalls, calls);
	mp_order_clear();
	MP_SESSION = 0; g_rulesGet = NULL; g_ordNetSend = (ord_net_t)0x0043eda0; g_ordMask = (ord_mask_t)0x00479276;
}

TEST(orders_test_order_setting)
{
	CHECK(ord_test_parse("hold:melee skirmish:archers attack:archers:40,60@200 queue:7:30,30+50,30+50,50"));
	CHECK_EQ(g_ordTestN, 4);
	CHECK_EQ(g_ordTest[0].verb, ORD_HOLD); CHECK_EQ(g_ordTest[0].who, OT_MELEE); CHECK_EQ(g_ordTest[0].step, 1);
	CHECK_EQ(g_ordTest[1].verb, ORD_SKIRMISH | 1); CHECK_EQ(g_ordTest[1].who, OT_ARCHERS);
	CHECK_EQ(g_ordTest[2].verb, ORD_ATTACK); CHECK_EQ(g_ordTest[2].n, 1); CHECK_EQ(g_ordTest[2].x[0], 40);
	CHECK_EQ(g_ordTest[2].y[0], 60); CHECK_EQ(g_ordTest[2].step, 200);
	CHECK_EQ(g_ordTest[3].who, 7); CHECK_EQ(g_ordTest[3].n, 3); CHECK_EQ(g_ordTest[3].x[2], 50); CHECK_EQ(g_ordTest[3].y[2], 50);
	CHECK(!ord_test_parse("attack:all fly:all hold:nobody"));   // attack needs a cell; no such order or group
	CHECK_EQ(g_ordTestN, 0);
	t_orders_setup();                                            // given at its step, to your groups only
	t_ogroup(3, 1, 1, 3, 1, 20, 20); t_unit(1, 1, 20, 20, 3);
	t_ogroup(9, 2, 0, 3, 1, 20, 60); t_unit(9, 2, 20, 60, 9);
	ord_test_parse("hold@5");
	g_btick = 4; ord_test_step(); CHECK(!g_ord[3].hold);
	g_btick = 5; ord_test_step(); CHECK(g_ord[3].hold); CHECK(!g_ord[9].hold);
	g_ordTestN = 0;
}

/* FUN_004778a0 opens a battle: it calls the units' loop once with the step count it finds (a campaign's: the map's)
 * and then sets the count to 0; the battle waits paused; its first real step is 1. */
static BOOL t_ord_opens(int mapStep)
{
	*(int *)0x0057c998 = mapStep;
	BOOL fresh = fig_loop_begins(TRUE);
	g_btick++;
	*(int *)0x0057c998 = 0;
	return fresh;
}
static BOOL t_ord_first_step(void) { *(int *)0x0057c998 = 1; return fig_loop_begins(FALSE); }
TEST(orders_given_while_the_battle_waits_paused_at_its_start_survive_its_first_step)
{
	int keepStep = g_lastStep;
	t_orders_setup(); ord_reset();
	*(int *)0x00553030 = 0;
	t_ogroup(3, 1, 1, 3, 1, 20, 20); t_unit(1, 1, 20, 20, 3);
	t_ogroup(4, 1, 1, 3, 1, 40, 20); t_unit(2, 1, 40, 20, 4);
	g_lastStep = -1;                             // a campaign battle, the first one: new at both calls
	CHECK(t_ord_opens(1124));
	CHECK(order_hold(3)); CHECK(order_attack_move(4, 50, 20));
	CHECK(t_ord_first_step());
	CHECK(g_ord[3].hold); CHECK(order_attacking(4, NULL, NULL)); CHECK(g_ordAny);
	CHECK_EQ(g_btick, 0); CHECK_EQ(g_ordSince[4], 1);   // and their time counts on the new clock
	CHECK(ord_busy(4)); CHECK(!g_ordOpened);
	g_btick = 100; g_lastStep = 50;              // the next one: the map's count is past the last battle's, so the
	CHECK(!t_ord_opens(1500));                   // opening call doesn't look new, but the old orders still go
	CHECK(!g_ord[3].hold); CHECK(!g_ordAny);
	CHECK(order_hold(4));
	CHECK(t_ord_first_step());
	CHECK(g_ord[4].hold); CHECK(!g_ord[3].hold);
	CHECK_EQ(g_ordSince[4], 1);
	g_lastStep = 3000;                           // a custom battle: new at the opening call only
	CHECK(t_ord_opens(0));
	CHECK(!g_ordAny);
	CHECK(order_hold(3));
	CHECK(!t_ord_first_step());
	CHECK(g_ord[3].hold);
	*(int *)0x0057c998 = 0;                      // the count back in the middle of a battle: as before, all gone
	CHECK(fig_loop_begins(FALSE)); CHECK(!g_ordAny);
	*(int *)0x00553030 = 1;                      // multiplayer: the first step empties them, as before
	g_lastStep = -1;
	t_ord_opens(1124);
	ord_verb(3, 0, 0, ORD_HOLD);
	CHECK(t_ord_first_step()); CHECK(!g_ordAny);
	*(int *)0x00553030 = 0; *(int *)0x0057c998 = 0;
	ord_reset(); g_ordOpened = FALSE; g_lastStep = keepStep;
}
