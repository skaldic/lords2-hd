/* t_captains.c - army captains ([Game] Captains, hd\captains.h and the pure parts of hd\captain_panel.h).
 * Our own code. Included by tests.c, after t_record.c (whose made-up armies and stand-ins it uses). */

static int t_cap_give(int owner, int county, int kind, int n)   // an army of n men of one kind, with no captain
{
	t_rec_set_men(0, 0, 0, 0, 0, 0, 0);
	t_recMen[kind] = n;
	return t_rec_slot(owner, county);
}
static void t_cap_start(void)
{
	t_rec_forget();
	t_rec_memory();
	g_capOn = TRUE;
}

TEST(captain_bytes_round_trip_and_keep_the_free_bits)
{
	captain_t c = { 1, 1, 63, 15, 7, 5, 127, { 9, 4, 6, 2 } }, d;
	BYTE p[7];
	memset(p, 0xff, 7);
	cap_encode(p, &c);
	CHECK(cap_decode(p, &d));
	CHECK(d.maimed == 1 && d.xp2 == 63 && d.wins == 15 && d.bg == 7 && d.face == 5 && d.name == 127);
	CHECK(d.trait[0] == 9 && d.trait[1] == 4 && d.trait[2] == 6 && d.trait[3] == 2);
	unsigned long long v = cap_word(p);
	CHECK_EQ(cap_bits(v, 3, 3), 7);                          // free: left as it was
	CHECK_EQ(cap_bits(v, 45, 11), 0x7ff);
	memset(&c, 0, sizeof c);
	cap_encode(p, &c);
	CHECK(!cap_decode(p, &d));                               // no captain
	memset(p, 0, 7);
	CHECK(!cap_decode(p, &d));                               // as the game makes a record
}

TEST(captain_names_are_128_different_ones)
{
	static char names[CAP_NAMES][40];
	for (int i = 0; i < CAP_NAMES; i++) {
		cap_name(i, names[i], sizeof names[i]);
		CHECK(strstr(names[i], " of ") != NULL);
		for (int j = 0; j < i; j++) CHECK(strcmp(names[i], names[j]));
	}
}

TEST(captain_levels_and_backgrounds)
{
	const int half[] = { 0, 1, 2, 6, 10, 16, 20, 24, 30, 63 }, level[] = { 1, 1, 2, 3, 4, 5, 6, 7, 8, 8 };
	for (int i = 0; i < 10; i++) CHECK_EQ(cap_level(half[i]), level[i]);
	CHECK(cap_rank(3) == 1 && cap_rank(4) == 2 && cap_rank(6) == 2 && cap_rank(7) == 3);
	t_cap_start();
	int s = t_cap_give(1, 3, 3, 50);
	BYTE *r = cap_army(s);
	CHECK_EQ(cap_background(r), 3);
	*(short *)(r + 0x16c + 2 * 1) = 50;                      // a tie: the first
	CHECK_EQ(cap_background(r), 1);
	r[0x196] = 60;                                           // hired men are a kind of their own
	CHECK_EQ(cap_background(r), 7);
	t_rec_off();
}

TEST(captain_every_lords_army_and_no_county_defenders)
{
	t_cap_start();
	int mine = t_cap_give(1, 3, 3, 80), theirs = t_cap_give(2, 3, 6, 40), nobody = t_cap_give(0, 4, 0, 100);
	int levy = t_cap_give(3, 4, 0, 100);
	cap_army(levy)[0x167] = 1;
	cap_sweep();
	captain_t c, d;
	CHECK(cap_read(mine, &c) && c.bg == 3 && c.xp2 == 0 && c.wins == 0);
	CHECK(cap_read(theirs, &d) && d.bg == 6);
	CHECK(!cap_read(nobody, &c) && !cap_read(levy, &c));
	cap_army(mine)[0x167] = 1;                               // marked a county's defenders after all: stripped
	cap_sweep();
	CHECK(!cap_read(mine, &c));
	t_rec_off();
}

TEST(captain_two_lords_take_different_names_while_there_are_enough)
{
	t_cap_start();
	for (int i = 0; i < 120; i++) t_cap_give(1 + i % 5, 3, 3, 50);
	cap_sweep();
	int used[CAP_NAMES] = { 0 };
	captain_t c;
	for (int i = 1; i <= 120; i++) { REQUIRE(cap_read(i, &c)); CHECK_EQ(used[c.name], 0); used[c.name]++; }
	t_rec_off();
}

TEST(captain_no_two_of_a_lord_share_a_name)
{
	t_cap_start();
	for (int i = 0; i < 100; i++) t_cap_give(1, 3, 3, 50);
	cap_sweep();
	int used[CAP_NAMES] = { 0 };
	captain_t c;
	for (int i = 1; i <= 100; i++) { REQUIRE(cap_read(i, &c)); CHECK_EQ(used[c.name], 0); used[c.name]++; }
	t_rec_off();
}

TEST(captain_nothing_written_when_off_in_multiplayer_or_a_custom_battle)
{
	for (int mode = 0; mode < 3; mode++) {
		t_cap_start();
		int a = t_cap_give(1, 3, 3, 80), b = t_cap_give(2, 3, 3, 40);
		g_capOn = mode != 0;
		RI(0x00553030) = mode == 1;
		RI(0x0057a0f0) = mode == 2;
		DWORD was = t_rec_game_crc();
		cap_sweep();
		cap_on_new_army(a);
		cap_on_load();
		RI(0x00568210) = a; RI(0x00568218) = b; RI(0x0057c924) = a;
		DWORD begun = t_rec_game_crc();
		cap_on_battle(); cap_on_calc(0x43be6a); cap_on_result(); cap_on_result_done();
		BYTE both[2][7];
		cap_on_join(a, b, both); cap_on_joined(a, b, both);
		CHECK(t_rec_game_crc() == begun);
		CHECK(was != 0);
		captain_t c;
		CHECK(!cap_read(a, &c) && !cap_read(b, &c));
		RI(0x00553030) = RI(0x0057a0f0) = 0;
		t_rec_off();
	}
}

TEST(captain_the_new_halfs_captain_is_new_and_the_first_halfs_stays)
{
	t_cap_start();
	int a = t_cap_give(1, 3, 3, 80);
	cap_on_new_army(a);
	captain_t c, d;
	REQUIRE(cap_read(a, &c));
	c.xp2 = 9; cap_encode(cap_army(a) + CAP_AT, &c);
	int b = t_cap_give(1, 3, 4, 60);
	cap_on_new_army(b);
	REQUIRE(cap_read(a, &c) && cap_read(b, &d));
	CHECK(c.xp2 == 9 && d.xp2 == 0 && d.bg == 4 && d.name != c.name);
	t_rec_off();
}

TEST(captain_a_join_keeps_the_more_experienced)
{
	for (int second = 0; second < 3; second++) {   // the removed army's captain: less, the same, more
		t_cap_start();
		int a = t_cap_give(1, 3, 3, 80), b = t_cap_give(1, 3, 4, 60);
		cap_sweep();
		captain_t c, d;
		REQUIRE(cap_read(a, &c) && cap_read(b, &d));
		c.xp2 = 4; d.xp2 = second == 0 ? 3 : second == 1 ? 4 : 5;
		cap_encode(cap_army(a) + CAP_AT, &c);
		cap_encode(cap_army(b) + CAP_AT, &d);
		BYTE both[2][7];
		cap_on_join(a, b, both);
		memset(cap_army(b), 0, 0x1a4);
		cap_on_joined(a, b, both);
		captain_t e;
		REQUIRE(cap_read(a, &e));
		CHECK_EQ(e.name, second == 2 ? d.name : c.name);
		CHECK_EQ(e.xp2, second == 2 ? 5 : 4);
		t_rec_off();
	}
}

// A battle won by the attacker or the defender, the result applied as the game would leave the men.
static void t_cap_won(int att, int def, int winner, int assault, int castle, int calc)
{
	RI(0x00568210) = att; RI(0x00568218) = def; RI(0x0056822c) = 3;
	RI(0x0055401c) = castle; RI(0x0053e8fc) = 0;
	cap_on_battle();
	RI(0x0053e8fc) = assault; RI(0x0057c924) = winner;
	if (calc) cap_on_calc(0x43b630);
	cap_on_result();
}

TEST(captain_experience_by_the_strength_beaten)
{
	// swordsmen weigh 13: a score is 13 n + 20
	const struct { int mine, theirs, gain; } k[] = { { 100, 130, 4 }, { 100, 100, 2 }, { 200, 100, 2 }, { 300, 100, 1 } };
	for (int i = 0; i < 4; i++) {
		t_cap_start();
		int a = t_cap_give(1, 3, 3, k[i].mine), b = t_cap_give(2, 3, 3, k[i].theirs);
		t_cap_won(a, b, a, 0, 0, 1);
		captain_t c;
		REQUIRE(cap_read(a, &c));
		CHECK_EQ(c.xp2, k[i].gain);
		CHECK_EQ(c.wins, 1);
		REQUIRE(cap_read(b, &c));
		CHECK(c.xp2 == 0 && c.wins == 0);
		t_rec_off();
	}
	t_cap_start();                                           // a castle makes its defender the stronger army
	int a = t_cap_give(1, 3, 3, 100), b = t_cap_give(2, 3, 3, 70);
	t_cap_won(a, b, a, 1, 4, 0);
	captain_t c;
	REQUIRE(cap_read(a, &c));
	CHECK_EQ(c.xp2, 4);
	t_rec_off();
}

TEST(captain_a_retreat_or_surrender_wins_you_nothing)
{
	for (int q = 9; q <= 12; q++) {
		if (q == 10) continue;
		t_cap_start();
		int a = t_cap_give(1, 3, 3, 200), b = t_cap_give(2, 3, 3, 50);
		RI(0x00568210) = a; RI(0x00568218) = b;
		cap_on_battle();
		g_capQuestion = q;
		cap_on_calc(0x43be6a);
		RI(0x0057c924) = a;
		cap_on_result();
		captain_t c;
		REQUIRE(cap_read(a, &c));
		CHECK_EQ(c.wins, q == 9 ? 1 : 0);                    // "Autocalc battle?" is a win like any other
		t_rec_off();
	}
}

TEST(captain_a_thrown_back_assault_with_under_half_left_maims)
{
	for (int left = 29; left <= 30; left++) {
		t_cap_start();
		int a = t_cap_give(1, 3, 3, 60), b = t_cap_give(2, 3, 5, 60);
		t_cap_won(a, b, b, 1, 0, 0);
		*(short *)(cap_army(a) + 0x16c + 2 * 3) = (short)left;
		cap_on_result_done();
		captain_t c;
		REQUIRE(cap_read(a, &c));
		CHECK_EQ(c.maimed, left == 29);
		t_rec_off();
	}
}

TEST(captain_debug_experience_and_traits_are_for_your_captains_only)
{
	t_cap_start();
	t_write("lords2hd.ini", "[Game]\r\nCaptains=1\r\n[Debug]\r\nCaptainXP=5\r\nCaptainTraits=6, 4,99\r\n", 67);
	CHECK(cap_read_settings());
	CHECK_EQ(g_capDebugXp, 5);
	CHECK(g_capDebugTrait[0] == CAP_WARY && g_capDebugTrait[1] == CAP_HORSE_BREAKER && !g_capDebugTrait[2]);
	int a = t_cap_give(1, 3, 3, 80), b = t_cap_give(2, 3, 3, 40);
	cap_sweep();
	captain_t c, d;
	REQUIRE(cap_read(a, &c) && cap_read(b, &d));
	CHECK(c.xp2 == 10 && cap_level(c.xp2) == 4 && c.trait[0] == CAP_WARY);
	CHECK(d.xp2 == 0 && d.trait[0] == 0);
	t_rec_off();
}

TEST(captain_hooks_write_only_the_seven_bytes)
{
	t_rec_forget();
	t_rec_made_up();
	t_rec_still();
	g_evOn = g_capOn = TRUE;
	BYTE *all = malloc(t_gameHi - t_gameLo);
	REQUIRE(all != NULL);
	memcpy(all, t_gameLo, t_gameHi - t_gameLo);
	t_rec_all_hooks_loose();
	for (BYTE *p = t_gameLo; p < t_gameHi; p++) {
		if (*p == all[p - t_gameLo]) continue;
		long at = (long)(p - cap_army(1));
		CHECK(at >= 0 && at < 150 * 0x1a4 && at % 0x1a4 >= CAP_AT);
		break;
	}
	free(all);
	char *got = t_rec_read();
	CHECK(got == NULL);                                      // (captains alone write no record)
	free(got);
	t_rec_off();
}

TEST(captain_panel_keys_are_the_panel_s)
{
	g_capUi = 0;
	CHECK(!cap_ui_key(WM_KEYDOWN, VK_RETURN));
	g_capUi = 1;
	CHECK(cap_ui_key(WM_KEYDOWN, VK_RETURN) && g_capUi == 1);
	CHECK(cap_ui_key(WM_CHAR, 'e') && g_capUi == 1);
	CHECK(!cap_ui_key(WM_SYSKEYDOWN, VK_F4) && g_capUi == 1);
	CHECK(cap_ui_key(WM_KEYDOWN, VK_ESCAPE) && g_capUi == 0);
	g_capUi = 1;
	CHECK(cap_ui_key(WM_SYSKEYDOWN, VK_F10) && g_capUi == 0);
}

TEST(captain_in_the_armys_own_window)   // your captain's portrait and name there; a click on them is the panel's
{
	t_cap_start();
	int mine = t_cap_give(1, 3, 3, 80), theirs = t_cap_give(2, 3, 6, 40);
	cap_sweep();
	*(BYTE *)0x004eac50 = 4; RI(0x0052af94) = 3; RI(0x0057c8fc) = 0; RI(0x00553d2c) = 2;
	RI(0x0052afbc) = mine;
	CHECK_EQ(cap_window_army(), mine);
	CHECK(cap_window_at(CW_X + 10, CW_Y + 10) && cap_window_at(CW_X + 10, CW_Y + CW_H + 20));   // portrait, name
	CHECK(!cap_window_at(CW_X - 20, CW_Y + 10) && !cap_window_at(CW_X + 10, CW_Y + CW_H + 40));
	RI(0x0052afbc) = theirs;                     // another lord's army
	CHECK_EQ(cap_window_army(), 0);
	RI(0x0052afbc) = mine; *(BYTE *)0x004eac50 = 16;   // the window closed
	CHECK_EQ(cap_window_army(), 0);
	*(BYTE *)0x004eac50 = 4; g_capOn = FALSE;
	CHECK(!cap_window_captain() && !cap_window_at(CW_X + 10, CW_Y + 10));
	*(BYTE *)0x004eac50 = 0; RI(0x0052afbc) = RI(0x00553d2c) = RI(0x0052af94) = 0;
	t_rec_off();
}

TEST(captain_panel_numbers_stay_in_range)
{
	for (int bg = 0; bg < 8; bg++)
		for (int a = 0; a <= CAP_TRAITS; a++)
			for (int b = 0; b <= CAP_TRAITS; b++) {
				captain_t c = { 1, 1, 30, 0, bg, 0, 0, { a, b, CAP_OLD_CAMPAIGNER, CAP_STUBBORN } };
				int out[3];
				cp_ratings(&c, out);
				for (int i = 0; i < 3; i++) CHECK(out[i] >= 0 && out[i] <= 5);
				cp_lines_t own, other, army;
				cp_effects(&c, &own, &other, &army);
				CHECK(own.n >= 1 && own.n <= 6 && other.n >= 1 && army.n >= 2);
				for (int i = 0; i < own.n; i++) CHECK(!strstr(own.line[i], "-") || strstr(own.line[i], "hand-") != NULL);
			}
}
