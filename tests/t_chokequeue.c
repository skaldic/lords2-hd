/* t_chokequeue.c - the jitter fix's queue rules (8 and 9 in hd\lords2hd.c): a held unit waits in the wait
 * handler (h_wait) without a walking step for as long as the friend in front walks or queues, goes on the step its
 * next cell frees, and gives up only behind a friend that stands, a queue that hasn't moved for 2 s or a friend
 * head on; no swapping a waiting friend in a choke zone. Our own code. Included from tests.c. */

static void t_q_route(int me, int nx, int ny, int lx, int ly)   // at a cell centre, next waypoint nx,ny, then lx,ly
{
	BYTE *f = FIG(me);
	f[0x34] = 1; f[0x164] = 1;
	FIG_S(me, 0x36) = 2;
	f[0x38] = (BYTE)lx; f[0x39] = (BYTE)ly;
	f[0x3a] = (BYTE)nx; f[0x3b] = (BYTE)ny;
	FIG_S(me, 0x24) = (short)lx; FIG_S(me, 0x26) = (short)ly;
}
static void t_q_held(int me)   // waiting, held by the queue rule since now (as h_mover leaves it)
{
	FIG(me)[0x31] = ST_WAIT; FIG(me)[0x2f] = ST_MARCH; FIG(me)[0x30] = 1;
	jq_start(me);
}
static void t_q_queued(int i) { FIG(i)[0x31] = ST_WAIT; FIG(i)[0x2f] = ST_MARCH; }
static int t_q_step(int me)   // one logic step of the wait handler for me; its state after it
{
	g_btick++;
	FIG_CUR = me;
	h_wait();
	return FIG(me)[0x31];
}

TEST(queue_hold_starts_in_the_mover)
{
	g_fixGroupMove = FALSE;
	t_unit(1, 1, 20, 20, 2); t_unit(2, 1, 21, 20, 2); t_q_queued(2);
	FIG(1)[0x31] = ST_MARCH; t_q_route(1, 21, 20, 22, 20);
	FIG_CUR = 1; g_btick = 1000;
	h_mover(0);
	CHECK_EQ(FIG(1)[0x31], ST_WAIT);
	CHECK(jq_holding(1));
	CHECK_EQ(g_jHoldT[1], 1000);
	g_btick = 1005;                             // not looked at for a while: no longer counts as held
	CHECK(!jq_holding(1));
}

TEST(queue_waits_without_a_walking_step)
{
	t_unit(1, 1, 20, 20, 2); t_unit(2, 1, 21, 20, 2); t_q_queued(2);
	t_q_route(1, 21, 20, 22, 20);
	g_btick = 1000; g_jPosT[2] = 1000;
	t_q_held(1);
	int walking = 0;
	for (int s = 1; s < JIT_QUEUE_STEPS; s++) if (t_q_step(1) != ST_WAIT) walking++;
	CHECK_EQ(walking, 0);                       // every step waiting (the old way: a walking step every 4-8)
	CHECK_EQ(FIG(1)[0x30], 2);                  // its count set back, never over 5 (a ranged unit shoots over 5)
	CHECK_EQ(t_calls, JIT_QUEUE_STEPS - 1);     // the game's handler still ran each step (the standing picture)
	CHECK_EQ(g_jWaits[1], 0);                   // and none of it counted towards giving up
}

TEST(queue_goes_on_the_step_the_cell_frees)
{
	t_unit(1, 1, 20, 20, 2); t_unit(2, 1, 21, 20, 2); FIG(2)[0x31] = ST_MARCH;
	t_q_route(1, 21, 20, 22, 20);
	g_btick = 1000; g_jPosT[2] = 1000;
	t_q_held(1);
	CHECK_EQ(t_q_step(1), ST_WAIT);
	t_unit_at(2, 22, 21);                       // the friend walks on
	CHECK_EQ(t_q_step(1), ST_MARCH);            // the game's own end of a wait: back to the saved state
	CHECK_EQ(FIG(1)[0x30], 5);
	CHECK(FIG(1)[0x34] & 1);
	CHECK(!g_jHold[1]);
	CHECK_EQ(g_jWaits[1], 0);
}

TEST(queue_gives_up_when_the_queue_has_not_moved_for_2s)
{
	t_unit(1, 1, 20, 20, 2); t_unit(2, 1, 21, 20, 2); t_q_queued(2);
	t_q_route(1, 21, 20, 22, 20);
	g_btick = 1000; g_jPosT[2] = 900;           // the friend stopped before this unit came
	t_q_held(1);
	for (int s = 1; s < JIT_QUEUE_STEPS; s++) REQUIRE(t_q_step(1) == ST_WAIT);   // counted from the hold's start
	CHECK_EQ(t_q_step(1), ST_MARCH);
	CHECK_EQ(g_jWaits[1], JIT_MAX_WAITS);       // the old way out: a detour, or the game's own handling
	CHECK_EQ(g_bqTimeouts, 1);
	CHECK_EQ(g_bqTimeoutsQueued, 1);
}

TEST(queue_that_moves_is_never_given_up)
{
	t_unit(1, 1, 20, 20, 2); t_unit(2, 1, 21, 20, 2); t_q_queued(2);
	t_unit(3, 1, 22, 20, 2); t_q_queued(3);
	t_q_route(1, 21, 20, 22, 20);
	g_btick = 1000; g_jPosT[2] = g_jPosT[3] = 1000;
	t_q_held(1);
	for (int s = 1; s <= 500; s++) {
		if (s % 120 == 0) {                     // every 1.5 s another friend of the queue steps into the cell
			int in = s / 120 % 2 ? 3 : 2, out = 5 - in;
			t_unit_at(out, 30, 30 + s / 120);
			t_unit_at(in, 21, 20);
			g_jPosT[in] = g_btick + 1;
		}
		REQUIRE(t_q_step(1) == ST_WAIT);
	}
	CHECK_EQ(g_bqTimeouts, 0);
}

TEST(queue_gives_up_behind_a_standing_friend_after_a_second)
{
	t_unit(1, 1, 20, 20, 2); t_unit(2, 1, 21, 20, 2);   // idle: stands
	t_q_route(1, 21, 20, 22, 20);
	g_btick = 1000; g_jPosT[2] = 1000;
	t_q_held(1);
	for (int s = 1; s < JIT_STAND_STEPS; s++) REQUIRE(t_q_step(1) == ST_WAIT);
	CHECK_EQ(t_q_step(1), ST_MARCH);
	CHECK_EQ(g_jWaits[1], JIT_MAX_WAITS);
	CHECK_EQ(g_bqTimeoutsQueued, 0);
}

TEST(queue_head_on_gives_up_at_once)
{
	t_unit(1, 1, 20, 20, 2); t_unit(2, 1, 21, 20, 2);
	t_q_route(1, 21, 20, 22, 20);               // 1 wants 2's cell...
	t_q_route(2, 20, 20, 19, 20);               // ...and 2 wants 1's
	g_btick = 1000; g_jPosT[1] = g_jPosT[2] = 1000;
	t_q_held(2); t_q_held(1);
	CHECK_EQ(t_q_step(1), ST_MARCH);            // the first looked at goes (a swap or a detour next)
	CHECK_EQ(g_jWaits[1], JIT_MAX_WAITS);
}

TEST(queue_lets_go_for_an_enemy_or_a_lost_route)
{
	t_unit(1, 1, 20, 20, 2); t_unit(2, 1, 21, 20, 2); t_q_queued(2);
	t_q_route(1, 21, 20, 22, 20);
	g_btick = 1000; g_jPosT[2] = 1000;
	t_q_held(1);
	t_unit(3, 2, 19, 21, 5);                    // an enemy beside it: the game's own handling (a fight)
	CHECK_EQ(t_q_step(1), ST_MARCH);
	CHECK_EQ(g_jWaits[1], 0);
	FIG(3)[0x2c] = 0; BCELL(19, 21)[5] = 0;
	t_q_held(1);
	FIG(1)[0x164] = 0;                          // no route any more
	CHECK_EQ(t_q_step(1), ST_MARCH);
}

TEST(queue_off_is_the_games_wait)
{
	t_unit(1, 1, 20, 20, 2); t_unit(2, 1, 21, 20, 2); t_q_queued(2);
	t_q_route(1, 21, 20, 22, 20);
	g_btick = 1000;
	t_q_held(1);
	g_fixJitter = FALSE;
	CHECK_EQ(t_q_step(1), ST_WAIT);
	CHECK_EQ(FIG(1)[0x30], 1);                  // untouched: the game counts it down
	CHECK_EQ(t_calls, 1);
	g_fixJitter = TRUE;
	g_jHold[1] = FALSE;                         // a wait of the game's own: untouched too
	CHECK_EQ(t_q_step(1), ST_WAIT);
	CHECK_EQ(FIG(1)[0x30], 1);
	MP_SESSION = 1;                             // multiplayer: the game's own
	t_q_held(1);
	CHECK_EQ(t_q_step(1), ST_WAIT);
	CHECK_EQ(FIG(1)[0x30], 1);
	MP_SESSION = 0;
}

TEST(no_swapping_a_waiting_friend_in_a_choke)
{
	t_unit(1, 1, 20, 20, 2); t_unit(2, 1, 21, 20, 2); t_q_queued(2);
	*(int *)0x0052eff4 = 2;
	FIG_CUR = 1; t_stub_ret = 2; g_btick = 100;
	g_jChoke[20 * 80 + 21] = 1;
	CHECK_EQ(h_swapq(), 0);                     // waits instead
	CHECK_EQ(t_calls, 0);
	CHECK_EQ(g_bqSwapNo, 1);
	FIG(2)[0x31] = ST_IDLE;                     // not waiting: the game's own swap
	CHECK_EQ(h_swapq(), 2);
	CHECK_EQ(t_calls, 1);
}

TEST(swap_in_a_choke_with_a_friend_waiting_for_this_cell)
{
	t_unit(1, 1, 20, 20, 2); t_unit(2, 1, 21, 20, 2);
	t_q_route(2, 20, 20, 19, 20);               // 2 waits for 1's cell: swapping gets both on
	g_btick = 100; t_q_held(2);
	*(int *)0x0052eff4 = 2;
	FIG_CUR = 1; t_stub_ret = 2;
	g_jChoke[20 * 80 + 20] = 1;
	CHECK_EQ(h_swapq(), 2);
	CHECK_EQ(t_calls, 1);
}

TEST(swap_outside_a_choke_as_before)
{
	t_unit(1, 1, 20, 20, 2); t_unit(2, 1, 21, 20, 2); t_q_queued(2);
	*(int *)0x0052eff4 = 2;
	FIG_CUR = 1; t_stub_ret = 2; g_btick = 100;
	CHECK_EQ(h_swapq(), 2);
	CHECK_EQ(t_calls, 1);
}

TEST(choke_zones_round_gates_and_narrow_ground)
{
	t_flags(40, 0, 40, 79, FL_BLOCKED);         // a wall down the field...
	t_flags(40, 30, 40, 30, FL_GATE);           // ...with a gate
	t_flags(60, 10, 60, 79, FL_BLOCKED);        // and two lines of stakes with a gap one cell wide
	t_flags(62, 10, 62, 79, FL_BLOCKED);
	map_read();
	CHECK(g_jChoke[30 * 80 + 37]);              // 3 cells from the gate
	CHECK(!g_jChoke[30 * 80 + 36]);
	CHECK(g_jChoke[40 * 80 + 61]);              // the gap between the stakes
	CHECK(g_jChoke[40 * 80 + 63]);
	CHECK(!g_jChoke[60 * 80 + 10]);             // open ground
}

TEST(queue_held_again_at_once_keeps_its_standing_picture)
{
	g_fixGroupMove = FALSE;
	t_unit(1, 1, 20, 20, 2); t_unit(2, 1, 21, 20, 2); FIG(2)[0x31] = ST_MARCH;
	t_q_route(1, 21, 20, 22, 20);
	g_btick = 1000; g_jPosT[2] = 1000;
	t_q_held(1);
	FIG(1)[0x10] = 31; FIG(1)[0x0d] = 3;        // its standing picture
	t_unit_at(2, 22, 21);
	CHECK_EQ(t_q_step(1), ST_MARCH);            // let go: the cell is free...
	t_unit(3, 1, 21, 20, 2); FIG(3)[0x31] = ST_MARCH;   // ...but another friend walks in after it
	g_btick++;
	FIG(1)[0x10] = 30; FIG(1)[0x0d] = 2;        // the walk handler has drawn it walking
	FIG_CUR = 1;
	h_mover(0);
	CHECK_EQ(FIG(1)[0x31], ST_WAIT);
	CHECK_EQ(FIG(1)[0x10], 31);                 // standing again, as it was
	CHECK_EQ(FIG(1)[0x0d], 3);
	CHECK_EQ(g_bqRehold, 1);
}

TEST(refused_swap_waits_without_walking_steps)
{
	t_unit(1, 1, 20, 20, 2); t_unit(2, 1, 21, 20, 2); t_q_queued(2);
	*(int *)0x0052eff4 = 2;
	FIG_CUR = 1; t_stub_ret = 2; g_btick = 1000; g_jPosT[2] = 1000;
	g_jChoke[20 * 80 + 21] = 1;
	CHECK_EQ(h_swapq(), 0);                     // refused...
	FIG(1)[0x2f] = ST_MARCH; FIG(1)[0x31] = ST_WAIT; FIG(1)[0x30] = 1;   // ...so the mover has it wait
	for (int s = 1; s < JIT_QUEUE_STEPS; s++) REQUIRE(t_q_step(1) == ST_WAIT);   // no walking steps behind it
	CHECK_EQ(t_q_step(1), ST_MARCH);            // 2 s and the friend hasn't moved: given up...
	FIG_CUR = 1;
	CHECK_EQ(h_swapq(), 2);                     // ...and the swap is let through
	CHECK_EQ(g_bqTimeouts, 1);
}

TEST(refused_swap_asks_again_when_the_friend_goes_on)
{
	t_unit(1, 1, 20, 20, 2); t_unit(2, 1, 21, 20, 2); t_q_queued(2);
	*(int *)0x0052eff4 = 2;
	FIG_CUR = 1; t_stub_ret = 2; g_btick = 1000; g_jPosT[2] = 1000;
	g_jChoke[20 * 80 + 21] = 1;
	CHECK_EQ(h_swapq(), 0);
	FIG(1)[0x2f] = ST_MARCH; FIG(1)[0x31] = ST_WAIT; FIG(1)[0x30] = 1;
	CHECK_EQ(t_q_step(1), ST_WAIT);
	FIG(2)[0x31] = ST_MARCH;                    // the friend walks again
	CHECK_EQ(t_q_step(1), ST_MARCH);
	CHECK_EQ(g_bqTimeouts, 0);
}

TEST(choke_zones_ignore_scattered_rocks)
{
	BCELL(20, 20)[1] = FL_BLOCKED; BCELL(22, 20)[1] = FL_BLOCKED;      // two rocks, a gap of one between them
	t_flags(60, 10, 60, 79, FL_BLOCKED); t_flags(62, 10, 62, 79, FL_BLOCKED);   // and a real gap
	map_read();
	CHECK(!g_jChoke[20 * 80 + 21]);
	CHECK(g_jChoke[40 * 80 + 61]);
}

static int t_stands;
static void __cdecl t_stand(void) { t_stands++; FIG(FIG_CUR)[0x10] = 70 + FIG(FIG_CUR)[0x0d]; }

TEST(blocked_unit_keeps_standing_and_looking_the_same_way)
{
	mover_t was = o_mover; BOOL cw = g_cwOn, gs = g_gsOn;
	g_fixGroupMove = FALSE; g_cwOn = g_gsOn = FALSE; o_stand = t_stand; t_stands = 0;
	t_unit(1, 1, 20, 20, 2); t_unit(2, 1, 21, 20, 2); FIG(2)[0x31] = ST_MARCH;
	t_q_route(1, 21, 20, 22, 20);
	g_btick = 1000; g_jStandT[1] = 999; g_jStandLook[1] = 6;   // it stood last step, looking 6
	FIG(1)[0x31] = ST_MARCH; FIG(1)[0x10] = 30; FIG(1)[0x0d] = 7;   // drawn walking by the handler, turned to 7
	FIG_CUR = 1;
	h_mover(0);
	CHECK_EQ(FIG(1)[0x31], ST_WAIT);
	CHECK_EQ(FIG(1)[0x0d], 6);
	CHECK_EQ(t_stands, 1); CHECK_EQ(FIG(1)[0x10], 76);
	// one that goes on walking is left as the handler drew it
	FIG(1)[0x31] = ST_MARCH; FIG(1)[0x0d] = 7; FIG(1)[0x10] = 30;
	jit_stand(1, 1);
	CHECK_EQ(FIG(1)[0x10], 30); CHECK_EQ(FIG(1)[0x0d], 7); CHECK_EQ(t_stands, 1);
	o_stand = NULL; o_mover = was; g_cwOn = cw; g_gsOn = gs;
}

TEST(man_at_his_place_is_shifted_once_not_again_and_again)
{
	t_unit(1, 1, 20, 20, 2); t_unit(2, 1, 21, 20, 2); t_unit(3, 1, 22, 20, 2);   // 2 stands at its own place
	*(int *)0x0052eff4 = 2; t_stub_ret = 2;
	FIG_CUR = 1; FIG(1)[0x31] = ST_MARCH; FIG_S(1, 0x24) = 23; g_btick = 1000;
	CHECK_EQ(h_swapq(), 2);                     // the first time it makes way
	FIG_CUR = 3; FIG(3)[0x31] = ST_MARCH; FIG_S(3, 0x24) = 20; g_btick = 1100;
	CHECK_EQ(h_swapq(), 0);                     // 100 steps later it stays, and the other stops there
	CHECK_EQ(FIG_S(3, 0x24), 22);
	FIG_S(3, 0x24) = 10; g_btick = 1110;        // one that is only passing still gets by
	CHECK_EQ(h_swapq(), 2);
	FIG(3)[0x31] = ST_MARCH; FIG_S(3, 0x24) = 20; g_jSwapWith[3] = 0; g_btick = 1110 + 410;   // and so does anyone 5 s later
	CHECK_EQ(h_swapq(), 2);
}
