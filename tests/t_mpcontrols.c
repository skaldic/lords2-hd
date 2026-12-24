/* t_mpcontrols.c - battle controls in multiplayer: the host's BattleControls rule (two bits of the host-decided rules),
 * battle_controls_effective(), and the order pacer Modern uses in multiplayer. Our own code. Included by tests.c after
 * t_battle.c (its t_rules_get stands in for dplayx's LF_NetRulesGet). */

/* the rules dplayx works out: the host's want & the host's can & every joiner's can, 0 with any other id */
static DWORD t_bc_rules(int host, BOOL hostCan, BOOL joinerCan, BOOL sameId)
{
	return sameId ? bc_rule_want(host) & bc_rule_can(hostCan) & bc_rule_can(joinerCan) : 0;
}

TEST(bc_ini_values)
{
	CHECK_EQ(bc_parse("Classic"), BC_CLASSIC);
	CHECK_EQ(bc_parse("Modern"), BC_MODERN);
	CHECK_EQ(bc_parse("modern"), BC_MODERN);
	CHECK_EQ(bc_parse(" Modern"), BC_MODERN);
	CHECK_EQ(bc_parse("1"), BC_MODERN);      // the first Modern slice's BattleControls=1
	CHECK_EQ(bc_parse("0"), BC_CLASSIC);
	CHECK_EQ(bc_parse("10"), BC_CLASSIC);
	CHECK_EQ(bc_parse(""), BC_CLASSIC);      // the default
	CHECK_EQ(bc_parse("Classical"), BC_CLASSIC);
	CHECK_EQ(bc_parse_host("Any"), BC_HOST_ANY);
	CHECK_EQ(bc_parse_host(""), BC_HOST_ANY);
	CHECK_EQ(bc_parse_host("Classic"), BC_HOST_CLASSIC);
	CHECK_EQ(bc_parse_host("CLASSIC"), BC_HOST_CLASSIC);
	CHECK_EQ(bc_parse_host("Modern"), BC_HOST_MODERN);
	CHECK_EQ(bc_parse_host("whatever"), BC_HOST_ANY);
}

TEST(bc_ini_read_at_start_up)
{
	static const char ini[] = "[Game]\r\nBattleControls=Modern\r\nHostBattleControls=Classic\r\n";
	REQUIRE(t_write("lords2hd.ini", ini, sizeof ini - 1));
	char s[32];
	GetPrivateProfileStringA("Game", "BattleControls", "Classic", s, sizeof s, g_iniPath);
	CHECK_EQ(bc_parse(s), BC_MODERN);
	GetPrivateProfileStringA("Game", "HostBattleControls", "Any", s, sizeof s, g_iniPath);
	CHECK_EQ(bc_parse_host(s), BC_HOST_CLASSIC);
	DeleteFileA(g_iniPath);   // no ini: the defaults
	GetPrivateProfileStringA("Game", "BattleControls", "Classic", s, sizeof s, g_iniPath);
	CHECK_EQ(bc_parse(s), BC_CLASSIC);
	GetPrivateProfileStringA("Game", "HostBattleControls", "Any", s, sizeof s, g_iniPath);
	CHECK_EQ(bc_parse_host(s), BC_HOST_ANY);
}

TEST(bc_rule_bits_stay_clear_of_the_campaign_fixes)
{
	DWORD all = bc_rule_can(TRUE) | bc_rule_want(BC_HOST_ANY) | bc_rule_want(BC_HOST_CLASSIC) | bc_rule_want(BC_HOST_MODERN);
	CHECK_EQ(all & RU_FIX_MASK, 0);
	CHECK_EQ(RU_FIX_MASK, 0x7ff);                                   // ration, wheat, castle cap, siege garrison, new orders, load fix, march, mud, F11 mods, castle designs
	CHECK_EQ(bc_rule_can(FALSE) & 1u << RU_BC_MODERN, 0);          // Modern's hooks failed: it can't
	CHECK(bc_rule_can(FALSE) & 1u << RU_BC_LOCK);                   // but it can follow a lock
}

TEST(bc_single_player_plays_its_own)
{
	CHECK_EQ(bc_decide(FALSE, FALSE, 0, BC_MODERN), BC_MODERN);
	CHECK_EQ(bc_decide(FALSE, FALSE, 0, BC_CLASSIC), BC_CLASSIC);
	CHECK_EQ(bc_decide(FALSE, TRUE, 1u << RU_BC_LOCK, BC_MODERN), BC_MODERN);   // (rules of an old session don't count)
}

TEST(bc_host_any_each_player_plays_its_own)
{
	DWORD v = t_bc_rules(BC_HOST_ANY, TRUE, TRUE, TRUE);
	CHECK_EQ(v, 1u << RU_BC_MODERN);
	CHECK_EQ(bc_decide(TRUE, TRUE, v, BC_MODERN), BC_MODERN);
	CHECK_EQ(bc_decide(TRUE, TRUE, v, BC_CLASSIC), BC_CLASSIC);
}

TEST(bc_host_lock_everyone_plays_the_hosts)
{
	DWORD v = t_bc_rules(BC_HOST_MODERN, TRUE, TRUE, TRUE);
	CHECK_EQ(v, 1u << RU_BC_MODERN | 1u << RU_BC_LOCK);
	CHECK_EQ(bc_decide(TRUE, TRUE, v, BC_CLASSIC), BC_MODERN);     // a Classic joiner plays Modern
	CHECK_EQ(bc_decide(TRUE, TRUE, v, BC_MODERN), BC_MODERN);
	v = t_bc_rules(BC_HOST_CLASSIC, TRUE, TRUE, TRUE);
	CHECK_EQ(v, 1u << RU_BC_LOCK);
	CHECK_EQ(bc_decide(TRUE, TRUE, v, BC_MODERN), BC_CLASSIC);     // a Modern joiner plays Classic
	CHECK_EQ(bc_decide(TRUE, TRUE, v, BC_CLASSIC), BC_CLASSIC);
}

TEST(bc_classic_for_everyone_when_modern_cant_be_played)
{
	// another id (another build, an older dplayx, the Windows DirectPlay): the rules are 0
	for (int h = BC_HOST_ANY; h <= BC_HOST_MODERN; h++) {
		DWORD v = t_bc_rules(h, TRUE, TRUE, FALSE);
		CHECK_EQ(v, 0);
		CHECK_EQ(bc_decide(TRUE, TRUE, v, BC_MODERN), BC_CLASSIC);
	}
	// a joiner whose Modern hooks failed: Modern is out, a lock to Modern too
	CHECK_EQ(bc_decide(TRUE, TRUE, t_bc_rules(BC_HOST_ANY, TRUE, FALSE, TRUE), BC_MODERN), BC_CLASSIC);
	CHECK_EQ(bc_decide(TRUE, TRUE, t_bc_rules(BC_HOST_MODERN, TRUE, FALSE, TRUE), BC_MODERN), BC_CLASSIC);
	CHECK_EQ(bc_decide(TRUE, TRUE, t_bc_rules(BC_HOST_MODERN, FALSE, TRUE, TRUE), BC_MODERN), BC_CLASSIC);
	// no rules from the host yet
	CHECK_EQ(bc_decide(TRUE, FALSE, 1u << RU_BC_MODERN | 1u << RU_BC_LOCK, BC_MODERN), BC_CLASSIC);
}

TEST(bc_effective_reads_the_hosts_rules)
{
	int own = g_battleControls;
	g_battleControls = BC_MODERN;
	CHECK_EQ(battle_controls_effective(), BC_MODERN);   // single player
	MP_SESSION = 1;
	g_rulesGet = NULL;                                  // not our dplayx
	CHECK_EQ(battle_controls_effective(), BC_CLASSIC);
	g_rulesGet = t_rules_get; t_rulesHave = 0; t_rulesV = ~0u;   // no rules from the host yet
	CHECK_EQ(battle_controls_effective(), BC_CLASSIC);
	t_rulesHave = 1; t_rulesV = 1u << RU_RATION | t_bc_rules(BC_HOST_ANY, TRUE, TRUE, TRUE);
	CHECK_EQ(battle_controls_effective(), BC_MODERN);
	CHECK(rule_on(RU_RATION, FALSE));                   // the fixes still read their own bits
	CHECK(!rule_on(RU_WHEAT, TRUE));
	t_rulesV = t_bc_rules(BC_HOST_CLASSIC, TRUE, TRUE, TRUE);
	CHECK_EQ(battle_controls_effective(), BC_CLASSIC);
	CHECK(!rule_on(RU_RATION, TRUE));                   // the battle controls' bits are no fix
	g_battleControls = BC_CLASSIC;
	t_rulesV = t_bc_rules(BC_HOST_MODERN, TRUE, TRUE, TRUE);
	CHECK_EQ(battle_controls_effective(), BC_MODERN);
	MP_SESSION = 0; g_rulesGet = NULL;
	CHECK_EQ(battle_controls_effective(), BC_CLASSIC);
	g_battleControls = own;
}

TEST(bc_describe_says_who_decided)
{
	char s[160];
	bc_describe(s, sizeof s, TRUE, t_bc_rules(BC_HOST_MODERN, TRUE, TRUE, TRUE), BC_CLASSIC);
	CHECK(strstr(s, "Modern for everyone") && strstr(s, "locked by the host") && strstr(s, "your own setting: Classic"));
	bc_describe(s, sizeof s, TRUE, t_bc_rules(BC_HOST_CLASSIC, TRUE, TRUE, TRUE), BC_MODERN);
	CHECK(strstr(s, "Classic for everyone") && strstr(s, "locked by the host") && strstr(s, "your own setting: Modern"));
	bc_describe(s, sizeof s, TRUE, t_bc_rules(BC_HOST_ANY, TRUE, TRUE, TRUE), BC_MODERN);
	CHECK(strstr(s, "each player's own (you: Modern)"));
	bc_describe(s, sizeof s, TRUE, 0, BC_MODERN);
	CHECK(strstr(s, "Classic for everyone") && strstr(s, "not every player"));
	bc_describe(s, sizeof s, FALSE, 0, BC_MODERN);
	CHECK(strstr(s, "no rules from the host"));
}

/* ---- the order pacer ---- */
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
