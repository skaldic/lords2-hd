/* t_mpcontrols.c - the multiplayer order pacer (mp_order_*), which sends the unit cards' orders. Our own code. Included
 * by tests.c after t_battle.c. */

static mp_order t_sent[64];
static int t_nsent, t_refuse;   // t_refuse: the sender says "not now" that many times first
static BOOL t_send(const mp_order *o)
{
	if (t_refuse > 0) { t_refuse--; return FALSE; }
	if (t_nsent < 64) t_sent[t_nsent] = *o;
	t_nsent++;
	return TRUE;
}
static mp_order t_order(int group, int x, int y) { mp_order o = { 0 }; o.group = group; o.x = x; o.y = y; return o; }
static void t_pacer_reset(void) { mp_order_clear(); g_mpo.dropped = 0; t_nsent = 0; t_refuse = 0; g_mpOrderSend = ord_mp_send; }

TEST(mp_orders_one_group_a_frame)
{
	t_pacer_reset();
	for (int g = 1; g <= 10; g++) { mp_order o = t_order(g, g * 10, g * 20); CHECK(mp_order_enqueue(&o)); }
	CHECK_EQ(mp_order_pending(), 10);
	for (int frame = 1; frame <= 10; frame++) {
		CHECK_EQ(mp_order_drain(t_send), 1);
		CHECK_EQ(t_nsent, frame);                        // never two in a frame
		CHECK_EQ(t_sent[frame - 1].group, frame);        // in the order given
		CHECK_EQ(t_sent[frame - 1].x, frame * 10); CHECK_EQ(t_sent[frame - 1].y, frame * 20);
	}
	CHECK_EQ(mp_order_drain(t_send), 0);                 // empty: nothing more
	CHECK_EQ(t_nsent, 10);
	CHECK_EQ(mp_order_pending(), 0);
	t_pacer_reset();
}

TEST(mp_orders_given_while_the_battle_waits_at_its_start_survive_its_first_step)
{
	t_pacer_reset();
	*(int *)0x0057c8fc = 0; bc_sync();                   // the map
	for (int g = 1; g <= 3; g++) { mp_order o = t_order(g, g, g); CHECK(mp_order_enqueue(&o)); }
	*(int *)0x0057c8fc = 2; bc_sync();                   // a new battle opens: the last battle's orders go
	CHECK_EQ(mp_order_pending(), 0);
	for (int g = 1; g <= 6; g++) { mp_order o = t_order(g, g, g); CHECK(mp_order_enqueue(&o)); }   // F2 + right click, paused
	battle_reset();                                      // its first step
	CHECK_EQ(mp_order_pending(), 6);                     // still all six
	*(int *)0x0057c8fc = 0; bc_sync();
	g_bcInBattle = FALSE;
	t_pacer_reset();
}

TEST(mp_orders_a_new_order_replaces_the_groups_waiting_one)
{
	t_pacer_reset();
	mp_order a = t_order(1, 5, 5), b = t_order(2, 6, 6), c = t_order(3, 7, 7), a2 = t_order(1, 50, 50);
	mp_order_enqueue(&a); mp_order_enqueue(&b); mp_order_enqueue(&c);
	CHECK(mp_order_enqueue(&a2));                        // group 1 again before its first order went out
	CHECK_EQ(mp_order_pending(), 3);
	mp_order_drain(t_send);
	CHECK_EQ(t_sent[0].group, 1); CHECK_EQ(t_sent[0].x, 50);   // the newest, in the first one's place
	mp_order_drain(t_send); mp_order_drain(t_send);
	CHECK_EQ(t_sent[1].group, 2); CHECK_EQ(t_sent[2].group, 3);
	CHECK_EQ(t_nsent, 3);
	t_pacer_reset();
}

TEST(mp_orders_append_queues_behind_and_a_plain_order_clears_them)
{
	t_pacer_reset();
	mp_order a = t_order(1, 1, 1), b = t_order(2, 2, 2), a2 = t_order(1, 3, 3), a3 = t_order(1, 4, 4);
	a2.append = a3.append = TRUE;                        // Shift: waypoints after the first
	mp_order_enqueue(&a); mp_order_enqueue(&b); mp_order_enqueue(&a2); mp_order_enqueue(&a3);
	CHECK_EQ(mp_order_pending(), 4);
	mp_order p = t_order(1, 9, 9);                       // a plain order for group 1: the waiting waypoints go
	mp_order_enqueue(&p);
	CHECK_EQ(mp_order_pending(), 2);
	while (mp_order_drain(t_send)) {}
	CHECK_EQ(t_nsent, 2);
	CHECK_EQ(t_sent[0].group, 1); CHECK_EQ(t_sent[0].x, 9);
	CHECK_EQ(t_sent[1].group, 2);
	t_pacer_reset();
	mp_order_enqueue(&a); mp_order_enqueue(&a2); mp_order_enqueue(&a3);   // appends alone: all of them, in order
	while (mp_order_drain(t_send)) {}
	CHECK_EQ(t_nsent, 3);
	CHECK_EQ(t_sent[0].x, 1); CHECK_EQ(t_sent[1].x, 3); CHECK_EQ(t_sent[2].x, 4);
	t_pacer_reset();
}

TEST(mp_orders_refused_one_is_kept_then_dropped)
{
	t_pacer_reset();
	mp_order a = t_order(1, 1, 1), b = t_order(2, 2, 2);
	mp_order_enqueue(&a); mp_order_enqueue(&b);
	t_refuse = 3;                                        // the game won't take it for three frames
	for (int i = 0; i < 3; i++) CHECK_EQ(mp_order_drain(t_send), 0);
	CHECK_EQ(mp_order_pending(), 2);                     // still waiting, still first
	CHECK_EQ(mp_order_drain(t_send), 1);
	CHECK_EQ(t_sent[0].group, 1);
	t_refuse = 1000;                                     // never taken: dropped after MP_ORDER_TRIES frames
	for (int i = 0; i < MP_ORDER_TRIES - 1; i++) mp_order_drain(t_send);
	CHECK_EQ(mp_order_pending(), 1);
	mp_order_drain(t_send);
	CHECK_EQ(mp_order_pending(), 0);
	CHECK_EQ(g_mpo.dropped, 1);
	CHECK_EQ(t_nsent, 1);
	t_pacer_reset();
}

TEST(mp_orders_full_queue_refuses)
{
	t_pacer_reset();
	for (int g = 0; g < MP_ORDER_MAX; g++) { mp_order o = t_order(g, 0, 0); o.append = TRUE; CHECK(mp_order_enqueue(&o)); }
	mp_order x = t_order(500, 0, 0); x.append = TRUE;
	CHECK(!mp_order_enqueue(&x));
	mp_order y = t_order(7, 70, 70);                     // a plain order for a waiting group still fits: it replaces
	CHECK(mp_order_enqueue(&y));
	CHECK_EQ(mp_order_pending(), MP_ORDER_MAX);
	CHECK_EQ(mp_order_drain(NULL), 0);                   // no sender: nothing goes, nothing is lost
	CHECK_EQ(mp_order_pending(), MP_ORDER_MAX);
	t_pacer_reset();
}

TEST(mp_orders_go_with_the_battle)
{
	t_pacer_reset();
	g_mpOrderSend = t_send;
	mp_order a = t_order(1, 1, 1), b = t_order(2, 2, 2);
	mp_order_enqueue(&a); mp_order_enqueue(&b);
	*(int *)0x0057c8fc = 2;                              // in a battle: one a frame
	mp_order_frame();
	CHECK_EQ(t_nsent, 1); CHECK_EQ(mp_order_pending(), 1);
	*(int *)0x0057c8fc = 0;                              // the battle is over: the rest go unsent
	mp_order_frame();
	CHECK_EQ(t_nsent, 1); CHECK_EQ(mp_order_pending(), 0);
	bc_sync();                                           // (on the map)
	mp_order_enqueue(&a);
	*(int *)0x0057c8fc = 2; bc_sync();                   // a new battle opens empty too
	CHECK_EQ(mp_order_pending(), 0);
	*(int *)0x0057c8fc = 0; bc_sync();
	t_pacer_reset();
}
