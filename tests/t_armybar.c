/* t_armybar.c - the battle's army bar, strength gauge and battle report ([Display] ArmyBar, StrengthGauge,
 * BattleReport): counting the men, the cards' groups and states, the report's losses, the layout, and that the
 * drawing touches only its own rows. Our own code. Included by tests.c. */

/* a figure of side in group: type (0 peasants .. 6 knights, 7+ siege), men, state */
static BYTE *t_ab_fig(int i, int side, int type, int group, int men, int state)
{
	BYTE *f = FIG(i);
	memset(f, 0, 0x1b0);
	f[0x2c] = (BYTE)side; f[0x12] = (BYTE)type; f[0x31] = (BYTE)state;
	f[0x16a] = type == 1 ? 2 : type == 5 ? 1 : 0;   // crossbowmen and archers shoot
	FIG_S(i, 0x178) = (short)group; FIG_S(i, 0x1a0) = (short)men;
	FIG_S(i, 0x20) = (short)(10 + i); FIG_S(i, 0x22) = 20;
	return f;
}
static void t_ab_off(void) { g_abBar = g_abGauge = g_abReport = FALSE; }

TEST(armybar_switches_are_on_by_default_and_off_do_nothing)
{
	DeleteFileA(g_iniPath);
	read_settings();
	CHECK(g_abBar); CHECK(g_abGauge); CHECK(g_abReport);   // (on by default since 2026-11-28)
	t_ab_off();
	*(int *)0x0057c8fc = 2; *(int *)0x0052af94 = 3; *(BYTE *)0x004eac50 = 41; *(int *)0x0057c8cc = 1;   // a battle on the field
	t_ab_fig(1, 1, 3, 7, 32, ST_IDLE);
	LONG seq = g_abSeq;
	ab_frame();                                         // off: nothing read, nothing handed on
	CHECK_EQ(g_abSeq, seq);
	CHECK(!ab_mouse(WM_LBUTTONDOWN, 400, 925, 1696));  // nor any click taken
	CHECK(!ab_mouse(WM_LBUTTONUP, 400, 925, 1696));
	static DWORD pic[1696 * 960];
	for (int i = 0; i < 1696 * 960; i++) pic[i] = (DWORD)i * 2654435761u;
	DWORD sum0 = cz_sum((BYTE *)pic, sizeof pic);
	ab_draw(pic, 1696, 960, 1, FALSE);                  // nor drawn
	CHECK_EQ(cz_sum((BYTE *)pic, sizeof pic), sum0);
	*(int *)0x0057c8fc = 0;
}

TEST(armybar_one_card_per_group_of_your_side)
{
	t_ab_fig(1, 1, 3, 3, 32, ST_IDLE);
	t_ab_fig(2, 1, 3, 3, 20, ST_IDLE);
	t_ab_fig(3, 1, 3, 3, 5, ST_DYING);    // falling: not counted
	t_ab_fig(4, 2, 4, 4, 32, ST_IDLE);    // the enemy's: no card
	t_ab_fig(5, 1, 5, 5, 32, ST_IDLE);
	t_ab_fig(6, 1, 0, 6, 10, ST_IDLE);    // a mixed group: peasants and swordsmen
	t_ab_fig(7, 1, 3, 6, 32, ST_IDLE);
	FIG(5)[0x09] = 1;                     // selected by player 1
	static ab_fig f[81];
	ab_take(f, 1);
	ab_card c[AB_MAX];
	int n = ab_cards(NULL, f, 1, c, AB_MAX);
	REQUIRE(n == 3);
	CHECK_EQ(c[0].group, 3); CHECK_EQ(c[0].men, 52); CHECK_EQ(c[0].figs, 2); CHECK_EQ(c[0].kind, 3); CHECK(!c[0].mixed);
	CHECK_EQ(c[0].first, 1); CHECK(!c[0].sel);
	CHECK_EQ(c[1].group, 5); CHECK_EQ(c[1].kind, 5); CHECK(c[1].sel);
	CHECK_EQ(c[2].group, 6); CHECK_EQ(c[2].kind, 3); CHECK(c[2].mixed); CHECK_EQ(c[2].men, 42);
	CHECK_EQ(ab_cards(NULL, f, 2, c, AB_MAX), 1);   // the other side's view
	CHECK_EQ(ab_cards(NULL, f, 1, c, 2), 2);        // never more than room
	t_ab_fig(8, 1, 8, 9, 0, ST_IDLE);               // a siege engine counts as one
	ab_take(f, 1);
	n = ab_cards(NULL, f, 1, c, AB_MAX);
	CHECK_EQ(c[n - 1].group, 9); CHECK_EQ(c[n - 1].kind, 7); CHECK_EQ(c[n - 1].men, 1);
}

TEST(armybar_card_says_what_the_group_does)
{
	CHECK_EQ(ab_card_state(4, 0, 0, 0, 0), AB_IDLE);
	CHECK_EQ(ab_card_state(4, 1, 4, 4, 0), AB_FIGHTING);   // one man in melee: the group fights
	CHECK_EQ(ab_card_state(4, 0, 2, 1, 0), AB_MOVING);     // half or more walking
	CHECK_EQ(ab_card_state(4, 0, 1, 1, 0), AB_SHOOTING);   // a straggler walks while the rest shoot
	CHECK_EQ(ab_card_state(4, 0, 1, 0, 0), AB_MOVING);
	// from the figures: marching, chasing and waiting to step are moving; a shot in the last 120 steps is shooting
	static ab_fig f[81];
	ab_card c[AB_MAX];
	t_ab_fig(1, 1, 3, 1, 32, ST_MARCH); t_ab_fig(2, 1, 3, 1, 32, ST_CHASE);
	t_ab_fig(3, 1, 5, 2, 32, ST_IDLE); FIG(3)[0x182] = 60;
	t_ab_fig(4, 1, 3, 3, 32, ST_IDLE); t_ab_fig(5, 1, 3, 3, 32, ST_MELEE);
	t_ab_fig(6, 1, 5, 4, 32, ST_IDLE);
	t_ab_fig(7, 1, 5, 5, 32, 17);                        // the ordered shot
	ab_take(f, 1);
	int n = ab_cards(NULL, f, 1, c, AB_MAX);
	REQUIRE(n == 5);
	CHECK_EQ(c[0].state, AB_MOVING); CHECK_EQ(c[1].state, AB_SHOOTING); CHECK_EQ(c[2].state, AB_FIGHTING);
	CHECK_EQ(c[3].state, AB_IDLE); CHECK_EQ(c[4].state, AB_SHOOTING);
}


TEST(armybar_digging_mixed_names_and_keys)
{
	CHECK_EQ(ab_card_state(4, 0, 1, 0, 2), AB_DIGGING);   // half or more at the moat
	CHECK_EQ(ab_card_state(4, 1, 0, 0, 4), AB_FIGHTING);  // a fight first
	CHECK_EQ(ab_card_state(4, 0, 0, 1, 1), AB_SHOOTING);
	for (int k = 0; k < 10; k++) memset(BC_STORED(k), 0, 0x18);
	for (int i = 1; i < 0x51; i++) FIG(i)[0x2c] = 0;
	t_ab_fig(1, 1, 0, 1, 20, 9);                         // peasants at the moat
	t_ab_fig(2, 1, 0, 1, 20, ST_WAIT); FIG(2)[0x2f] = 9; // waiting to step, from digging
	t_ab_fig(3, 1, 2, 2, 30, ST_IDLE); t_ab_fig(4, 1, 3, 2, 32, ST_IDLE);    // swords and maces
	t_ab_fig(5, 1, 0, 3, 5, ST_IDLE); t_ab_fig(6, 1, 3, 3, 5, ST_IDLE); t_ab_fig(7, 1, 6, 3, 5, ST_IDLE);   // three kinds
	t_ab_fig(8, 1, 3, 4, 30, ST_IDLE);
	// stored selections: key 1 holds group 1; key 2 groups 2 and 4 (as Ctrl+2 after selecting both); key 3 only half of group 3
	BYTE *s = BC_STORED(0); s[0] = 0x03; s[0x0a] = 1;
	s = BC_STORED(1); s[0] = (BYTE)(0x04 | 0x08 | 0x80); s[0x0a] = 1;
	s = BC_STORED(2); s[0] = 0x10; s[0x0a] = 1;
	s = BC_STORED(4); s[0] = 0x01;                       // not in use: no key
	static ab_fig f[81];
	ab_card c[AB_MAX];
	ab_take(f, 1);
	int n = ab_cards(NULL, f, 1, c, AB_MAX);
	REQUIRE(n == 3);                                    // groups 2 and 4 share key 2: one card
	CHECK_EQ(c[0].state, AB_DIGGING); CHECK_EQ(c[0].key, 1);
	CHECK_EQ(c[1].mixed, 2); CHECK_EQ(c[1].kind, 3); CHECK_EQ(c[1].kind2, 2); CHECK_EQ(c[1].key, 2);
	CHECK_EQ(c[1].groups, 2); CHECK_EQ(c[1].group, 2); CHECK_EQ(c[1].men, 92); CHECK_EQ(c[1].figs, 3); CHECK_EQ(c[1].gm[0], 0x14);
	CHECK_EQ(c[2].mixed, 3); CHECK_EQ(c[2].key, 0);
	char name[40];
	ab_card_name(&c[0], name, sizeof name); CHECK(!strcmp(name, "Peasants"));
	ab_card_name(&c[1], name, sizeof name); CHECK(!strcmp(name, "Swords + maces"));
	ab_card_name(&c[2], name, sizeof name); CHECK(!strcmp(name, "Mixed"));
	FIG(2)[0x2f] = 5;                                    // waiting, but not from digging: walking
	t_ab_fig(1, 1, 0, 1, 20, ST_MARCH);
	ab_take(f, 1);
	ab_cards(NULL, f, 1, c, AB_MAX);
	CHECK_EQ(c[0].state, AB_MOVING);
	for (int k = 0; k < 10; k++) memset(BC_STORED(k), 0, 0x18);
}

TEST(armybar_names_each_siege_engine)
{
	for (int k = 0; k < 10; k++) memset(BC_STORED(k), 0, 0x18);
	for (int i = 1; i < 0x51; i++) FIG(i)[0x2c] = 0;
	t_ab_fig(1, 1, 7, 1, 0, ST_IDLE); t_ab_fig(2, 1, 7, 1, 0, ST_IDLE);   // two catapults
	t_ab_fig(3, 1, 8, 2, 0, ST_IDLE);                                     // a siege tower
	t_ab_fig(4, 1, 9, 3, 0, ST_IDLE);                                     // a battering ram
	t_ab_fig(5, 1, 10, 4, 0, ST_IDLE);                                    // the defender's boiling oil
	t_ab_fig(6, 1, 3, 5, 30, ST_IDLE);                                    // swordsmen: no engine
	static ab_fig f[81];
	ab_card c[AB_MAX];
	ab_take(f, 1);
	REQUIRE(ab_cards(NULL, f, 1, c, AB_MAX) == 5);
	CHECK_EQ(c[0].engine, 7); CHECK_EQ(c[0].men, 2); CHECK_EQ(c[1].engine, 8); CHECK_EQ(c[2].engine, 9);
	CHECK_EQ(c[3].engine, 10); CHECK_EQ(c[4].engine, 0);
	char name[40];
	ab_card_name(&c[0], name, sizeof name); CHECK(!strcmp(name, "Catapults"));
	ab_card_name(&c[1], name, sizeof name); CHECK(!strcmp(name, "Siege towers"));
	ab_card_name(&c[2], name, sizeof name); CHECK(!strcmp(name, "Battering rams"));
	ab_card_name(&c[3], name, sizeof name); CHECK(!strcmp(name, "Boiling oil"));
	ab_card_name(&c[4], name, sizeof name); CHECK(!strcmp(name, "Swordsmen"));
}

TEST(armybar_groups_under_one_key_share_a_card)
{
	for (int k = 0; k < 10; k++) memset(BC_STORED(k), 0, 0x18);
	for (int i = 1; i < 0x51; i++) FIG(i)[0x2c] = 0;
	t_ab_fig(1, 1, 6, 1, 32, ST_IDLE); t_ab_fig(2, 1, 6, 1, 32, ST_IDLE);   // three knight groups
	t_ab_fig(3, 1, 6, 2, 32, ST_MARCH); t_ab_fig(4, 1, 6, 3, 12, ST_IDLE);
	t_ab_fig(5, 1, 3, 4, 30, ST_IDLE);                                     // swordsmen
	// at the start the game stores each group under a key of its own (1-4); then Ctrl+1 with the knights selected
	BYTE *s;
	s = BC_STORED(0); s[0] = 0x0f; s[0x0a] = 1;          // key 1: all the knights (figures 1-4)
	s = BC_STORED(1); s[0] = 0x04; s[0x0a] = 1;          // key 2: group 2, from the start
	s = BC_STORED(2); s[0] = 0x08; s[0x0a] = 1;          // key 3: group 3
	s = BC_STORED(3); s[0] = 0x10; s[0x0a] = 1;          // key 4: the swordsmen
	FIG(3)[0x09] = 1;                                    // one of them selected
	static ab_fig f[81];
	ab_card c[AB_MAX];
	ab_take(f, 1);
	int n = ab_cards(NULL, f, 1, c, AB_MAX);
	REQUIRE(n == 2);
	CHECK_EQ(c[0].groups, 3); CHECK_EQ(c[0].key, 1); CHECK_EQ(c[0].group, 1); CHECK_EQ(c[0].first, 1);
	CHECK_EQ(c[0].men, 108); CHECK_EQ(c[0].figs, 4); CHECK_EQ(c[0].kind, 6); CHECK(!c[0].mixed); CHECK(c[0].sel);
	CHECK_EQ(c[0].gm[0], 0x0e);                          // groups 1, 2 and 3
	CHECK_EQ(c[0].state, AB_MOVING);                     // (one of four figures marching, no one shooting)
	CHECK_EQ(c[1].groups, 1); CHECK_EQ(c[1].key, 4); CHECK_EQ(c[1].group, 4);
	char name[40];
	ab_card_name(&c[0], name, sizeof name); CHECK(!strcmp(name, "Knights (3)"));
	ab_card_name(&c[1], name, sizeof name); CHECK(!strcmp(name, "Swordsmen"));
	BC_STORED(0)[0x0a] = 0;                              // key 1 forgotten: a card for each group again
	ab_take(f, 1);
	n = ab_cards(NULL, f, 1, c, AB_MAX);
	REQUIRE(n == 4);
	CHECK_EQ(c[0].key, 0); CHECK_EQ(c[1].key, 2); CHECK_EQ(c[2].key, 3);
	for (int k = 0; k < 10; k++) memset(BC_STORED(k), 0, 0x18);
}
TEST(armybar_full_strength_keeps_the_fallen_until_the_group_is_gone)
{
	static ab_track t;
	static ab_fig f[81];
	ab_card c[AB_MAX];
	ab_track_reset(&t, 1);
	t_ab_fig(1, 1, 3, 3, 32, ST_IDLE); t_ab_fig(2, 1, 3, 3, 32, ST_IDLE); t_ab_fig(3, 2, 3, 4, 30, ST_IDLE);
	ab_take(f, 1); ab_track_step(&t, f);
	FIG_S(1, 0x1a0) = 20;                               // losses
	FIG(2)[0x2c] = 0;                                   // a figure fallen and its slot emptied
	ab_take(f, 1); ab_track_step(&t, f);
	REQUIRE(ab_cards(&t, f, 1, c, AB_MAX) == 1);
	CHECK_EQ(c[0].men, 20); CHECK_EQ(c[0].full, 64);
	FIG(1)[0x2c] = 0;                                   // the whole group gone
	ab_take(f, 1); ab_track_step(&t, f);
	CHECK_EQ(ab_cards(&t, f, 1, c, AB_MAX), 0);
	t_ab_fig(5, 1, 0, 3, 25, ST_IDLE);                  // its number again: a new group, its own strength
	ab_take(f, 1); ab_track_step(&t, f);
	REQUIRE(ab_cards(&t, f, 1, c, AB_MAX) == 1);
	CHECK_EQ(c[0].men, 25); CHECK_EQ(c[0].full, 25);
	// a regroup takes the figure's starting men along
	t_ab_fig(6, 1, 0, 8, 30, ST_IDLE);
	ab_take(f, 1); ab_track_step(&t, f);
	FIG_S(6, 0x178) = 3; FIG_S(6, 0x1a0) = 10;
	ab_take(f, 1); ab_track_step(&t, f);
	REQUIRE(ab_cards(&t, f, 1, c, AB_MAX) == 1);
	CHECK_EQ(c[0].men, 35); CHECK_EQ(c[0].full, 55);
}

TEST(armybar_card_flashes_when_its_group_loses_men)
{
	ab_card prev[2] = { { .group = 3, .men = 50 }, { .group = 5, .men = 40, .flash = 1000 } };
	ab_card c[3] = { { .group = 3, .men = 48 }, { .group = 5, .men = 40 }, { .group = 9, .men = 30 } };
	ab_flash(c, 3, prev, 2, 5000);
	CHECK_EQ(c[0].flash, 5000);                         // lost men: from now
	CHECK_EQ(c[1].flash, 1000);                         // no loss: the flash it had goes on fading
	CHECK_EQ(c[2].flash, 0);                            // a new group doesn't flash
	CHECK(ab_flashing(&c[0], 5000 + AB_FLASH_MS - 1));
	CHECK(!ab_flashing(&c[0], 5000 + AB_FLASH_MS));
	CHECK(!ab_flashing(&c[2], 5000));
}

TEST(armybar_gauge_counts_men_by_side)
{
	static ab_fig f[81];
	int men[2];
	t_ab_fig(1, 1, 3, 1, 32, ST_IDLE); t_ab_fig(2, 1, 6, 2, 25, ST_MELEE);
	t_ab_fig(3, 1, 3, 1, 9, ST_DYING);                  // falling: gone
	t_ab_fig(4, 1, 8, 3, 1, ST_IDLE);                   // an engine: not men
	t_ab_fig(5, 2, 0, 4, 32, ST_IDLE); t_ab_fig(6, 3, 0, 5, 10, ST_IDLE);   // everyone else is the enemy
	ab_take(f, 1);
	ab_side_men(f, 1, men);
	CHECK_EQ(men[0], 57); CHECK_EQ(men[1], 42);
	ab_side_men(f, 2, men);
	CHECK_EQ(men[0], 32); CHECK_EQ(men[1], 67);
}

TEST(armybar_report_losses_by_type)
{
	static ab_track t;
	static ab_fig f[81];
	int left[2][AB_KINDS];
	ab_track_reset(&t, 1);
	t_ab_fig(1, 1, 3, 1, 32, ST_IDLE); t_ab_fig(2, 1, 3, 1, 11, ST_IDLE); t_ab_fig(3, 1, 5, 2, 32, ST_IDLE);
	t_ab_fig(4, 2, 4, 3, 32, ST_IDLE); t_ab_fig(5, 2, 9, 4, 0, ST_IDLE);
	ab_take(f, 1); ab_track_step(&t, f);
	CHECK_EQ(t.startSum[0][3], 43); CHECK_EQ(t.startSum[0][5], 32); CHECK_EQ(t.startSum[1][4], 32); CHECK_EQ(t.startSum[1][7], 1);
	FIG_S(1, 0x1a0) = 5; FIG(2)[0x31] = ST_DYING; FIG(5)[0x2c] = 0;   // losses, a falling figure, an engine destroyed
	ab_take(f, 1); ab_track_step(&t, f);
	FIG(2)[0x2c] = 0;
	t_ab_fig(2, 2, 0, 6, 20, ST_IDLE);                  // its slot filled by a new figure (the enemy's peasants)
	ab_take(f, 1); ab_track_step(&t, f);
	ab_left(f, 1, left);
	CHECK_EQ(left[0][3], 5); CHECK_EQ(t.startSum[0][3], 43);   // 38 swordsmen lost
	CHECK_EQ(left[0][5], 32);
	CHECK_EQ(left[1][7], 0); CHECK_EQ(t.startSum[1][7], 1);
	CHECK_EQ(t.startSum[1][0], 20); CHECK_EQ(left[1][0], 20);
	FIG_S(3, 0x1a0) = 40;                               // more men than it started with: never a negative loss
	ab_take(f, 1); ab_track_step(&t, f); ab_left(f, 1, left);
	CHECK_EQ(t.startSum[0][5], 40); CHECK_EQ(left[0][5], 40);
}

TEST(armybar_report_men_moved_between_figures_are_not_new_men)
{
	static ab_track t;
	static ab_fig f[81];
	int left[2][AB_KINDS];
	ab_track_reset(&t, 1);
	t_ab_fig(1, 1, 0, 1, 32, ST_IDLE); t_ab_fig(2, 1, 0, 1, 32, ST_IDLE); t_ab_fig(3, 1, 0, 1, 6, ST_IDLE);
	ab_take(f, 1); ab_track_step(&t, f);
	CHECK_EQ(t.startSum[0][0], 70);
	FIG_S(1, 0x1a0) = 20;                               // 12 men lost
	ab_take(f, 1); ab_track_step(&t, f);
	FIG_S(1, 0x1a0) = 26; FIG(3)[0x2c] = 0;             // the smallest figure tops the other up and goes
	ab_take(f, 1); ab_track_step(&t, f);
	FIG_S(1, 0x1a0) = 32; FIG_S(2, 0x1a0) = 26;         // and men move between the two left
	ab_take(f, 1); ab_track_step(&t, f); ab_left(f, 1, left);
	CHECK_EQ(t.startSum[0][0], 70); CHECK_EQ(left[0][0], 58);   // still 12 lost, as the game's own ratings count them
}

TEST(armybar_cards_fit_the_field_and_clicks_find_them)
{
	static const int fws[] = { 956, 1372, 2236 };
	for (int a = 0; a < 3; a++)
		for (int n = 1; n <= AB_MAX; n++) {
			int fw = fws[a], shown = ab_layout(fw, n, 0, NULL), prevRight = -1;
			CHECK(shown >= 1 && shown <= n);
			if (n <= 13) CHECK_EQ(shown, n);            // (13 fit the narrowest field, the 4:3 battle)
			for (int k = 0; k < shown; k++) {
				RECT r;
				ab_layout(fw, n, k, &r);
				CHECK(r.left >= 0 && r.right <= fw && r.left > prevRight);
				CHECK(r.right - r.left >= 64 && r.right - r.left <= 116);
				CHECK_EQ(r.bottom, 2 * GAME_H - 6); CHECK_EQ(r.bottom - r.top, AB_CH);
				CHECK_EQ(ab_hit(fw, n, (r.left + r.right) / 2, (r.top + r.bottom) / 2), k);
				CHECK_EQ(ab_hit(fw, n, r.right + 1, (r.top + r.bottom) / 2), -1);   // the gap
				CHECK_EQ(ab_hit(fw, n, (r.left + r.right) / 2, r.top - 1), -1);     // above
				prevRight = r.right;
			}
		}
	CHECK_EQ(ab_layout(1372, 0, 0, NULL), 0);
	CHECK_EQ(ab_hit(1372, 0, 600, 925), -1);
}

TEST(armybar_draws_only_its_rows_and_puts_them_back)
{
	static DWORD pic[1696 * 960], orig[1696 * 960];
	for (int i = 0; i < 1696 * 960; i++) orig[i] = pic[i] = (DWORD)i * 2654435761u & 0xffffff;
	g_abBar = g_abGauge = TRUE; g_abReport = FALSE; g_menuOpen = FALSE;
	ab_view v;
	memset(&v, 0, sizeof v);
	v.bar = v.gauge = 1; v.n = 2; v.col[0] = v.col[1] = -1;
	v.c[0] = (ab_card){ .group = 3, .kind = 3, .men = 40, .full = 64, .figs = 2, .first = 1, .state = AB_FIGHTING, .sel = 1 };
	v.c[1] = (ab_card){ .group = 5, .kind = 5, .men = 64, .full = 64, .figs = 2, .first = 3, .state = AB_SHOOTING };
	v.men[0] = 104; v.men[1] = 90; v.menStart[0] = 128; v.menStart[1] = 128;
	ab_publish(&v);
	ab_draw(pic, 1696, 960, 1, TRUE);
	int changedOut = 0, changedBar = 0, changedGauge = 0;
	for (int y = 0; y < 960; y++)
		for (int x = 0; x < 1696; x++) {
			BOOL diff = pic[y * 1696 + x] != orig[y * 1696 + x];
			if (!diff) continue;
			if (y >= 2 * GAME_H - 8 - AB_CH) changedBar++;
			else if (y >= 48 && y < 76) changedGauge++;
			else changedOut++;
			CHECK(x < 1696 - 324 || !diff);             // never over the side panel
		}
	CHECK_EQ(changedOut, 0);
	CHECK(changedBar > 1000); CHECK(changedGauge > 1000);
	ab_undo(pic, 1696);                                 // the picture as it was (kept for smooth scrolling)
	CHECK(!memcmp(pic, orig, sizeof pic));
	ab_draw(pic, 1696, 960, 1, FALSE);                  // not kept: drawn for good
	CHECK(memcmp(pic, orig, sizeof pic) != 0);
	// the double-size picture: the same places, twice as large
	static DWORD big[3392 * 1920];
	memset(big, 0, sizeof big);
	ab_draw(big, 3392, 1920, 2, FALSE);
	int rowsHit = 0;
	for (int y = 0; y < 1920; y++) { BOOL any = FALSE; for (int x = 0; x < 3392 && !any; x++) any = big[y * 3392 + x] != 0; rowsHit += any; }
	CHECK(rowsHit > 2 * AB_CH + 20); CHECK(rowsHit < 2 * (AB_CH + 8 + 28) + 1);
	g_menuOpen = TRUE;                                  // the settings panel open: nothing over it
	memcpy(pic, orig, sizeof pic);
	ab_draw(pic, 1696, 960, 1, FALSE);
	CHECK(!memcmp(pic, orig, sizeof pic));
	g_menuOpen = FALSE;
	memset(&v, 0, sizeof v); ab_publish(&v);
	t_ab_off();
}

TEST(armybar_report_lines_for_the_result_scroll)
{
	int start[2][16], left[2][16], secs = 0; const char *name[16];
	g_abReport = TRUE; g_abHave = FALSE; g_abReportDone = FALSE;
	CHECK_EQ(ab_report_get(start, left, &secs, name), 0);   // no battle seen
	g_abHave = g_abReportDone = TRUE; g_abMs = 155000;
	memset(&g_abT, 0, sizeof g_abT); memset(g_abLast, 0, sizeof g_abLast);
	g_abT.me = 1; g_abT.startSum[0][3] = 75; g_abT.startSum[1][4] = 125;
	CHECK_EQ(ab_report_get(start, left, &secs, name), 2); CHECK_EQ(secs, 155);
	CHECK(!strcmp(name[0], "Swordsmen")); CHECK_EQ(start[0][0], 75); CHECK_EQ(left[0][0], 0); CHECK_EQ(start[1][0], 0);
	CHECK(!strcmp(name[1], "Pikemen")); CHECK_EQ(start[1][1], 125);
	BOOL mh = g_milHooked; int ms = g_liveSpear; g_milHooked = TRUE; g_liveSpear = 1;
	CHECK_EQ(ab_report_get(start, left, &secs, name), 2); CHECK(!strcmp(name[1], "Pikemen"));   // a lord's stay pikemen
	g_abT.side[60] = 6;                                                                          // a neutral county's: the militia
	CHECK_EQ(ab_report_get(start, left, &secs, name), 2); CHECK(!strcmp(name[1], "Spearmen")); CHECK_EQ(start[1][1], 125);
	g_abT.startSum[0][4] = 50;                                                                   // your pikemen too: a row each
	CHECK_EQ(ab_report_get(start, left, &secs, name), 3); CHECK(!strcmp(name[1], "Pikemen")); CHECK(!strcmp(name[2], "Spearmen"));
	CHECK_EQ(start[0][1], 50); CHECK_EQ(start[1][1], 0); CHECK_EQ(start[0][2], 0); CHECK_EQ(start[1][2], 125);
	g_liveSpear = 0; CHECK_EQ(ab_report_get(start, left, &secs, name), 2); CHECK(!strcmp(name[1], "Pikemen"));   // the switch off
	g_milHooked = mh; g_liveSpear = ms;
	g_abReport = FALSE; CHECK_EQ(ab_report_get(start, left, &secs, name), 0);   // switched off
	memset(&g_abT, 0, sizeof g_abT); g_abHave = g_abReportDone = FALSE; g_abMs = 0;
	t_ab_off();
}

TEST(result_scroll_tall_enough_for_the_report)
{
	be_plan p = be_layout(0, TRUE, 456);                 // no report: the game's own scroll
	CHECK_EQ(p.y, 0x30); CHECK_EQ(p.rows, 0x16); CHECK_EQ(p.video, 0x49); CHECK_EQ(p.title, 0x138); CHECK_EQ(p.body, 0x158);
	p = be_layout(0, FALSE, 456); CHECK_EQ(p.y, 0x90); CHECK_EQ(p.rows, 10);
	for (int n = 1; n <= 8; n++) for (int video = 0; video < 2; video++) for (int zoom = 0; zoom < 2; zoom++) {
		int limit = zoom ? 920 : 456;
		p = be_layout(n, video, limit);
		CHECK(p.y >= 24); CHECK(p.y + p.rows * 16 <= limit);
		CHECK(p.table >= p.body + 32);
		CHECK(p.table + (n + 2) * p.rh + 2 <= p.y + p.rows * 16 - 12);   // the lines end over the rolled end
		if (zoom) CHECK(!p.tight);
		if (video) CHECK(p.title >= p.video + 0xc2);
	}
}
