/* t_captains.c - army captains ([Game] Captains, hd\captains.h and the pure parts of hd\captain_panel.h).
 * Our own code. Included by tests.c, after t_record.c (whose made-up armies and stand-ins it uses). */

static int t_cap_give(int owner, int county, int kind, int n)   // an army of n men of one kind, with no captain
{
	t_rec_set_men(0, 0, 0, 0, 0, 0, 0);
	t_recMen[kind] = n;
	return t_rec_slot(owner, county);
}
static const char *t_cap_string(int table, int idx) { (void)table, (void)idx; return "The Lions."; }
static void t_cap_start(void)
{
	g_capString = t_cap_string;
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
		cap_on_join(a, b, both); cap_on_joined(a, b, both, TRUE);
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
		cap_on_joined(a, b, both, TRUE);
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

/* ---- builds 2 and 3: bynames, offers, the questions and their answers ---- */

TEST(captain_bynames_and_the_name_on_two_lines)
{
	captain_t c = { 0 };
	c.name = 0;
	char a[40], b[40], s[80];
	cap_two_lines(&c, a, b);
	CHECK(!strcmp(a, "Adam") && !strcmp(b, "of Ashby"));
	CHECK(!*cap_byname(&c));
	cap_short_name(&c, s, sizeof s);
	CHECK(!strcmp(s, "Adam of Ashby"));
	c.trait[0] = CAP_WARY; c.trait[1] = CAP_RAIDER;          // the first trait names him, for good
	cap_two_lines(&c, a, b);
	CHECK(!strcmp(b, "the Wary"));
	cap_short_name(&c, s, sizeof s);
	CHECK(!strcmp(s, "Adam the Wary"));
}

TEST(captain_the_offer_is_two_of_what_the_win_earned)
{
	captain_t c = { 0 };
	int o[2];
	int earned = 1 << CAP_CASTLE_TAKER | 1 << CAP_BOLD | 1 << CAP_WARY | 1 << CAP_RAIDER;
	c.xp2 = 0;
	CHECK_EQ(cap_offer(&c, earned, o), 0);                   // level 1: none owed
	c.xp2 = 2;
	CHECK_EQ(cap_offer(&c, earned, o), 2);
	CHECK(o[0] == CAP_CASTLE_TAKER && o[1] == CAP_BOLD);
	CHECK_EQ(cap_offer(&c, 0, o), 0);
	c.trait[0] = CAP_WARY; c.xp2 = 10;                       // owed another: Bold is shut out by Wary
	CHECK_EQ(cap_offer(&c, earned, o), 2);
	CHECK(o[0] == CAP_CASTLE_TAKER && o[1] == CAP_RAIDER);
}

TEST(captain_backgrounds_offered_are_the_fifths)
{
	t_cap_start();
	int s = t_cap_give(1, 3, 3, 60), k[8];
	BYTE *r = cap_army(s);
	CHECK_EQ(cap_backgrounds(r, k), 1);
	CHECK_EQ(k[0], 3);
	cap_on_raise(s, 0x00435c44);
	CHECK_EQ(g_capAsks, 0);                                  // one kind: nothing to ask
	*(short *)(r + 0x16c) = 20; *(short *)(r + 0x16c + 2 * 4) = 19;   // 60 swords, 20 peasants, 19 pikes of 99
	CHECK_EQ(cap_backgrounds(r, k), 2);
	CHECK(k[0] == 0 && k[1] == 3);
	r[0x196] = 100;                                          // hired men are a kind of their own
	CHECK_EQ(cap_backgrounds(r, k), 2);
	CHECK(k[0] == 3 && k[1] == 7);
	t_rec_off();
}

TEST(captain_the_background_box_only_for_your_own_raising)
{
	t_cap_start();
	int a = t_cap_give(1, 3, 3, 60);
	*(short *)(cap_army(a) + 0x16c) = 60;
	cap_on_raise(a, 0x004a5088);                             // the game's own raising
	CHECK_EQ(g_capAsks, 0);
	int b = t_cap_give(2, 3, 3, 60);
	*(short *)(cap_army(b) + 0x16c) = 60;
	cap_on_raise(b, 0x00435c44);                             // another lord's
	CHECK_EQ(g_capAsks, 0);
	cap_on_raise(a, 0x00435c44);
	REQUIRE(g_capAsks == 1);
	CHECK_EQ(g_capAsk[0].kind, CAP_ASK_BG);
	captain_t c;
	cap_answer_background(&g_capAsk[0], 0);
	REQUIRE(cap_read(a, &c));
	CHECK_EQ(c.bg, 0);
	cap_army(a)[0x14f]++;                                    // another army now: the answer goes nowhere
	cap_answer_background(&g_capAsk[0], 3);
	REQUIRE(cap_read(a, &c));
	CHECK_EQ(c.bg, 0);
	t_rec_off();
}

TEST(captain_your_trait_is_asked_and_later_keeps_it_owed)
{
	t_cap_start();
	int a = t_cap_give(1, 3, 3, 100), b = t_cap_give(2, 3, 3, 130);
	t_cap_won(a, b, a, 0, 0, 1);                             // beat a stronger army: level 2, a trait owed
	captain_t c;
	REQUIRE(cap_read(a, &c));
	CHECK_EQ(c.trait[0], 0);                                 // not taken for you
	REQUIRE(g_capAsks == 1);
	CHECK_EQ(g_capAsk[0].kind, CAP_ASK_TRAIT);
	CHECK_EQ(g_capAsk[0].trait[0], CAP_BOLD);
	cap_answer_trait(&g_capAsk[0], 0);                       // later
	REQUIRE(cap_read(a, &c));
	CHECK_EQ(c.trait[0], 0);
	cap_answer_trait(&g_capAsk[0], CAP_CASTELLAN);           // not one of the offered
	REQUIRE(cap_read(a, &c));
	CHECK_EQ(c.trait[0], 0);
	cap_answer_trait(&g_capAsk[0], CAP_BOLD);
	REQUIRE(cap_read(a, &c));
	CHECK_EQ(c.trait[0], CAP_BOLD);
	t_rec_off();
}

TEST(captain_joined_armies_ask_which_captain)
{
	for (int mode = 0; mode < 5; mode++) {   // asked; both new of one background; another lord's; the game's own; the other chosen
		t_cap_start();
		int owner = mode == 2 ? 2 : 1;
		int a = t_cap_give(owner, 3, 3, 80), b = t_cap_give(owner, 3, mode == 1 ? 3 : 4, 60);
		cap_sweep();
		captain_t c, d;
		REQUIRE(cap_read(a, &c) && cap_read(b, &d));
		BYTE both[2][7];
		cap_on_join(a, b, both);
		memset(cap_army(b), 0, 0x1a4);
		cap_on_joined(a, b, both, mode != 3);
		CHECK_EQ(g_capAsks, mode == 0 || mode == 4 ? 1 : 0);
		if (mode == 4 && g_capAsks) {
			CHECK_EQ(g_capAsk[0].kind, CAP_ASK_JOIN);
			cap_answer_join(&g_capAsk[0], 1);
			captain_t e;
			REQUIRE(cap_read(a, &e));
			CHECK(e.name == d.name && e.bg == 4);
		}
		t_rec_off();
	}
}

TEST(captain_a_split_asks_which_half_then_the_others_background)
{
	for (int which = 0; which < 2; which++) {
		t_cap_start();
		int a = t_cap_give(1, 3, 3, 80);
		cap_on_new_army(a);
		captain_t c, d, e, f;
		REQUIRE(cap_read(a, &c));
		c.xp2 = 9; cap_encode(cap_army(a) + CAP_AT, &c);
		int b = t_cap_give(1, 3, 4, 60);
		*(short *)(cap_army(b) + 0x16c) = 60;                // pikes and peasants: a background to pick
		*(short *)(cap_army(a) + 0x16c) = 80;
		cap_on_split(a, b, 0x00437d5d);
		REQUIRE(g_capAsks == 1);
		CHECK_EQ(g_capAsk[0].kind, CAP_ASK_SPLIT);
		REQUIRE(cap_read(b, &d));
		cap_ask_t q = g_capAsk[0];
		g_capAsks = 0;
		cap_answer_split(&q, which);
		REQUIRE(cap_read(a, &e) && cap_read(b, &f));
		CHECK_EQ(e.name, which ? d.name : c.name);
		CHECK_EQ(f.name, which ? c.name : d.name);
		CHECK_EQ((which ? f : e).xp2, 9);
		REQUIRE(g_capAsks == 1);                             // the new captain's background
		CHECK_EQ(g_capAsk[0].kind, CAP_ASK_BG);
		CHECK_EQ(g_capAsk[0].a.slot, which ? a : b);
		t_rec_off();
	}
}

TEST(captain_farewells_only_for_yours_who_have_won)
{
	const struct { unsigned long from; int owner, wins, said; } k[] = { { 0x004ad0db, 1, 2, 1 }, { 0x004ad301, 1, 1, 1 },
		{ 0x0043888d, 1, 3, 1 }, { 0x0043888d, 1, 0, 0 }, { 0x004ad0db, 2, 2, 0 }, { 0x004ad38d, 1, 2, 0 }, { 0x004aa6c2, 1, 2, 0 } };
	for (int i = 0; i < 7; i++) {
		t_cap_start();
		int a = t_cap_give(k[i].owner, 3, 3, 80);
		cap_on_new_army(a);
		captain_t c;
		REQUIRE(cap_read(a, &c));
		c.wins = k[i].wins; cap_encode(cap_army(a) + CAP_AT, &c);
		cap_on_remove(a, k[i].from, "The Lions");
		CHECK_EQ(g_capAsks, k[i].said);
		if (g_capAsks) { CHECK_EQ(g_capAsk[0].kind, CAP_ASK_NOTE); CHECK(g_capAsk[0].line[0][0] && (k[i].from == 0x004ad301 ? strstr(g_capAsk[0].line[0], ", and is gone from your service.") != NULL : g_capAsk[0].line[1][0] != 0)); }
		t_rec_off();
	}
}

TEST(captain_one_who_fell_is_kept_for_the_report)
{
	t_cap_start();
	int a = t_cap_give(2, 3, 3, 100), b = t_cap_give(1, 3, 3, 40);
	cap_sweep();
	captain_t c;
	REQUIRE(cap_read(b, &c));
	c.wins = 2; cap_encode(cap_army(b) + CAP_AT, &c);
	t_cap_won(a, b, a, 0, 0, 1);
	cap_on_fallen(b);
	CHECK(g_capBattle.side[1].fallen && !g_capBattle.side[1].told);
	CHECK_EQ(g_capBattle.side[1].c.wins, 2);
	CHECK(g_capBattle.side[0].c.wins == 1);                  // the winner's as he now is
	t_rec_off();
}

TEST(captain_right_click_on_a_split_keeps_the_half_that_stays)
{
	t_cap_start();
	int a = t_cap_give(1, 3, 3, 80);
	cap_on_new_army(a);
	captain_t c, d;
	REQUIRE(cap_read(a, &c));
	int b = t_cap_give(1, 3, 4, 60);
	*(short *)(cap_army(b) + 0x16c) = 60;
	cap_on_split(a, b, 0x00437d5d);
	REQUIRE(g_capAsks == 1);
	cap_pop(&g_csAsk);
	g_csKind = CS_ASK; g_capUi = 1;
	cap_ui_close();
	CHECK(!g_capUi);
	REQUIRE(cap_read(a, &d));
	CHECK_EQ(d.name, c.name);
	REQUIRE(g_capAsks == 1);
	CHECK_EQ(g_capAsk[0].kind, CAP_ASK_BG);
	t_rec_off();
}

TEST(captain_hook_on_the_battle_screens_is_where_the_game_has_it)
{
	if (!t_map_game()) return;
	if (known_build()) {
		static const BYTE k[] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x10 };
		CHECK(!memcmp((void *)0x004224e7, k, 6));
		g_capOn = TRUE;
		o_side_men = NULL;                      // (a fresh copy of the game: nothing of it hooked)
		cap_screens_install();
		CHECK_EQ(*(BYTE *)0x004224e7, 0xE9);
		for (int i = 0; i < 2; i++) {           // both screens' scroll: a CALL still, now to ours
			DWORD at = i ? 0x00423022 : 0x00422d58;
			CHECK_EQ(*(BYTE *)at, 0xE8);
			CHECK_EQ(at + 5 + *(DWORD *)(at + 1), (DWORD)(DWORD_PTR)h_battle_scroll);
		}
		g_capOn = FALSE;
		o_side_men = NULL;
	}
	t_unmap_game();
}

/* The captain's screens share one overlay and differ in size: a bigger one not yet whole in the frame must not be
   laid on from the smaller one's copy (it read past its end: the game crashed as the join box opened). */
TEST(captain_screen_of_another_size_never_uses_the_last_copy)
{
	static BYTE small[32 * 16], big[64 * 48];
	const int sw = 640;
	SCROLL_OVL *o = &g_ovl[2];
	memset(g_frame8, 0, (size_t)sw * 64);
	memset(big, 1, sizeof big);
	g_off = 0;
	o->x = o->y = 0; o->w = 32; o->h = 16; o->snap = small; o->under = NULL; o->mapPal = 0; o->on = 1; o->gen = 1;
	scroll_overlays_catch(0, sw);
	CHECK(g_ovlShow[2]);
	o->w = 64; o->h = 48; o->snap = big; o->gen = 2;   /* the next box, the frame still as it was */
	scroll_overlays_catch(0, sw);
	CHECK(!g_ovlShow[2]);
	for (int r = 0; r < 48; r++) memcpy(g_frame8 + r * sw, big + r * 64, 64);
	scroll_overlays_catch(0, sw);
	CHECK(g_ovlShow[2]);
	CHECK_EQ(o->cacheW, 64);
	CHECK_EQ(o->cacheH, 48);
	scroll_overlays_lay(sw);
	free(o->cache);
	memset(o, 0, sizeof *o);
	g_ovlShow[2] = FALSE;
	memset(g_frame8, 0, (size_t)sw * 64);
}

/* F10's row (cap_switch): in and out in the middle of a campaign. */
TEST(captain_switched_on_mid_campaign_every_lords_army_gets_one)
{
	t_cap_start();
	g_capOn = FALSE;
	g_evOn = TRUE;                              // the sites' hooks: in already (their install has a test of its own)
	int a = t_cap_give(1, 3, 3, 80), b = t_cap_give(2, 3, 3, 40);
	captain_t c;
	CHECK(!cap_read(a, &c));
	g_capSet = TRUE; cap_switch();
	CHECK(g_capOn);
	CHECK(cap_read(a, &c) && cap_read(b, &c));
	cap_read(a, &c);
	int name = c.name;
	g_capBattle.on = 1; g_capAsks = 1; g_capQuestion = 11;

	g_capSet = FALSE; cap_switch();             // off: nothing pending, nothing written, the captains left as they are
	CHECK(!g_capOn && !g_capBattle.on && !g_capAsks && !g_capQuestion);
	DWORD was = t_rec_game_crc();
	cap_sweep(); cap_on_new_army(a); cap_on_load();
	cap_on_battle(); cap_on_calc(0x43be6a); cap_on_result(); cap_on_result_done();
	CHECK(t_rec_game_crc() == was);
	int made = t_cap_give(1, 3, 3, 30);         // one raised while they were off has none, until they are on again
	CHECK(!cap_read(made, &c));

	g_capSet = TRUE; cap_switch();
	CHECK(cap_read(a, &c) && c.name == name);   // the same man
	CHECK(cap_read(made, &c));
	g_capSet = FALSE; cap_switch();
	t_rec_off();
}

TEST(captain_f10_row_in_multiplayer_changes_nothing)
{
	t_cap_start();
	g_capOn = FALSE; g_capSet = FALSE; g_evOn = TRUE;
	t_cap_give(1, 3, 3, 80);
	RI(0x00553030) = 1;
	jen_sync();   // (1.10.2 puts the host's weapon prices in at every message of a multiplayer game: not ours)
	DWORD was = t_rec_game_crc();
	char v[64]; BOOL restart;
	menu_change(M_CAPTAINS);
	CHECK(!g_capSet && !g_capOn);
	menu_value(M_CAPTAINS, v, sizeof v, &restart);
	CHECK(!strcmp(v, "Off in multiplayer"));
	CHECK(t_rec_game_crc() == was);
	RI(0x00553030) = 0;
	menu_value(M_CAPTAINS, v, sizeof v, &restart);
	CHECK(!strcmp(v, "Off") && !restart);
	t_rec_off();
}

TEST(captain_switched_on_later_hooks_the_game_then)
{
	t_rec_forget();
	if (!t_map_game()) return;
	if (!known_build()) { t_unmap_game(); return; }
	o_sf_battle_end = t_still_end; o_save_read = t_still_load;   // (the two hooked at every start)
	t_write("lords2hd.ini", "[Game]\r\nCaptains=0\r\n", 22);
	o_side_men = NULL;                          // (a fresh copy of the game: nothing of it hooked)
	army_info_t info = o_army_info; BOOL rep = g_repHooked;
	o_army_info = NULL; g_repHooked = FALSE;    // (4:3: the campaign alerts never hook the army's window)
	rec_install();
	CHECK(!g_evOn && !g_capOn);
	for (int i = 0; i < 9; i++) CHECK(*(BYTE *)t_recSites[i] == 0x55);   // off: the game's code untouched
	g_capSet = TRUE; cap_switch();
	CHECK(g_evOn && g_capOn);
	for (int i = 0; i < 9; i++) CHECK(*(BYTE *)t_recSites[i] == 0xE9);
	g_capSet = FALSE; cap_switch();
	CHECK(g_evOn && !g_capOn);
	g_capSet = TRUE; cap_switch();               // (not hooked a second time)
	CHECK(g_capOn);
	CHECK_EQ(*(BYTE *)0x004224e7, 0xE9);        // the names on the battle screens too
	CHECK_EQ(*(BYTE *)0x0041b19d, 0xE9);        // and the army's window, in 4:3 as well (it showed no captain)
	CHECK(o_army_info && !g_repHooked);         // without the alerts' army reports, which are widescreen's
	o_army_info = info; g_repHooked = rep;
	g_capSet = FALSE; cap_switch();
	t_rec_off();
	o_side_men = NULL;
	t_unmap_game();
}

/* A note's line is measured in the font it is drawn in (it ran past the scroll's edge) and never cut short. */
static void *t_capFont;
static int __cdecl t_cap_width(const char *s, void *font) { t_capFont = font; return 8 * lstrlenA(s); }
TEST(captain_note_wraps_in_its_own_font_and_keeps_every_word)
{
	int (__cdecl *was)(const char *, void *) = g_cpWidth;
	g_cpWidth = t_cap_width;
	static const char *const text[] = { "The Dragons have perished for want of food.", "Aldous the Horsebreaker has fallen, and The Yellow Dragons with their captain.", "Short.", "" };
	static const int lines[] = { 2, 3, 1, 0 };
	for (int t = 0; t < 4; t++) {
		const char *out[6]; char buf[6][64], all[128] = "";
		int n = cp_wrap_font(text[t], 8 * 30, CS_BODY, out, buf, 0, 5);
		CHECK_EQ(n, lines[t]);
		for (int i = 0; i < n; i++) {
			CHECK(lstrlenA(out[i]) <= 30);
			if (i) strcat(all, " ");
			strcat(all, out[i]);
		}
		CHECK(!strcmp(all, text[t]));
	}
	CHECK(t_capFont == CS_BODY);
	g_cpWidth = was;
}

/* In 4:3 (Wide=0) nothing marks the map as widescreen's county_map_on wants it: no captain box ever came. */
TEST(captain_boxes_come_on_the_map_in_4_3_too)
{
	t_cap_start();
	redraw_map_t was = o_redraw_map; BOOL sticky = g_mapSticky, menu = g_menuOpen;
	int mode = RI(0x0052af94), dlg = RI(0x0057c8fc), zoom = MAP_ZOOM, letter = RI(0x0053e910); BYTE screen = *(BYTE *)0x004eac50;
	RI(0x0052af94) = 3; RI(0x0057c8fc) = 0; RI(0x0053e910) = 0; *(BYTE *)0x004eac50 = 0; MAP_ZOOM = 0; g_menuOpen = FALSE; g_mapSticky = FALSE;
	o_redraw_map = NULL;
	CHECK(cap_map_free());
	*(BYTE *)0x004eac50 = 39; CHECK(!cap_map_free());    // a painted screen
	*(BYTE *)0x004eac50 = 0; MAP_ZOOM = 2; CHECK(!cap_map_free());
	MAP_ZOOM = 0; RI(0x0053e910) = 1; CHECK(!cap_map_free());
	RI(0x0053e910) = 0; o_redraw_map = (redraw_map_t)1; CHECK(!cap_map_free());   // widescreen: its own test
	g_mapSticky = TRUE; CHECK(cap_map_free());
	o_redraw_map = was; g_mapSticky = sticky; g_menuOpen = menu;
	RI(0x0052af94) = mode; RI(0x0057c8fc) = dlg; MAP_ZOOM = zoom; RI(0x0053e910) = letter; *(BYTE *)0x004eac50 = screen;
	t_rec_off();
}

/* 1.10.2: the host's rules (F11 mods, moat mud) reach every player. Captains are none of them: with every rule on, a
 * multiplayer game still has none, whoever hosts, and this player's switch is left as it was. */
static DWORD WINAPI t_cap_all_rules(DWORD *v) { *v = ~0u; return 1; }
TEST(captain_none_in_multiplayer_whatever_the_host_rules)
{
	char v[96]; BOOL restart;
	t_cap_start();
	g_capSet = TRUE;
	int a = t_cap_give(1, 3, 3, 80), b = t_cap_give(2, 3, 3, 80);
	cap_on_new_army(a);                          // a captain from before (single player)
	BYTE had[7]; memcpy(had, cap_army(a) + CAP_AT, 7);
	CHECK(had[0]);
	g_rulesGet = (void *)t_cap_all_rules;
	RI(0x00553030) = 1;
	jen_sync();                                  // (the host's weapon prices, which 1.10.2 keeps putting in: not ours)
	DWORD in = t_rec_game_crc();
	for (int host = 0; host < 2; host++) {
		g_ml.open = TRUE; g_ml.host = host; g_ml.started = !host;
		CHECK(rule_on(RU_HOSTMODS, FALSE) && rule_on(RU_MUD, FALSE));
		CHECK(!cap_gate());
		cap_on_new_army(b); cap_sweep(); cap_on_remove(a, 0x004ad0db, "The Lions"); cap_on_load();
		CHECK(t_rec_game_crc() == in && !g_capAsks && !cap_window_captain());
		menu_value(M_CAPTAINS, v, sizeof v, &restart);
		CHECK(!strcmp(v, "Off in multiplayer"));
		menu_change(M_CAPTAINS);
		CHECK(g_capSet && g_capOn);
	}
	RI(0x00553030) = 0;
	CHECK(!memcmp(had, cap_army(a) + CAP_AT, 7) && cap_gate());   // back in single player
	g_rulesGet = NULL; g_ml.open = g_ml.host = g_ml.started = FALSE; g_capSet = FALSE;
	t_rec_off();
}

/* The battle screens' scroll is a tile longer only when a captain shows on it. */
static int t_capTall;
static void __cdecl t_cap_frame(int x, int y, int w, int h) { t_capTall = x == 0x20 && y == 0x30 && w == 0x1a ? h : -1; }
TEST(captain_battle_scroll_is_longer_only_for_captains)
{
	if (!t_map_game()) return;
	if (known_build()) {
		BYTE *f = (BYTE *)0x004093e0; DWORD old;
		VirtualProtect(f, 5, PAGE_EXECUTE_READWRITE, &old);
		f[0] = 0xE9; *(LONG *)(f + 1) = (LONG)((DWORD_PTR)t_cap_frame - ((DWORD_PTR)f + 5));
		g_capOn = TRUE;
		RI(0x00553030) = RI(0x0057a0f0) = 0;
		memset(&g_capBattle, 0, sizeof g_capBattle);
		g_capBattle.side[0].slot = 5; g_capBattle.side[0].has = TRUE; g_capBattle.side[1].slot = 6;
		*(BYTE *)0x004eac50 = 0x12; RI(0x00568210) = 6; RI(0x00568218) = 5; RI(0x00553c70) = RI(0x00553d20) = 0;
		h_battle_scroll(0x20, 0x30, 0x1a, 0x19); CHECK_EQ(t_capTall, 0x1a);
		*(BYTE *)0x004eac50 = 0x13;                 // the report: its own two armies
		h_battle_scroll(0x20, 0x30, 0x1a, 0x19); CHECK_EQ(t_capTall, 0x19);
		RI(0x00553c70) = 5;
		h_battle_scroll(0x20, 0x30, 0x1a, 0x19); CHECK_EQ(t_capTall, 0x1a);
		RI(0x00553030) = 1;                         // multiplayer: the game's own
		h_battle_scroll(0x20, 0x30, 0x1a, 0x19); CHECK_EQ(t_capTall, 0x19);
		RI(0x00553030) = 0; g_capOn = FALSE;
		h_battle_scroll(0x20, 0x30, 0x1a, 0x19); CHECK_EQ(t_capTall, 0x19);
		memset(&g_capBattle, 0, sizeof g_capBattle);
	}
	t_unmap_game();
}

/* Every line of a trait or join box within its column (a Castellan's ran over the frame), measured with the game's own
 * lettering; and the list of traits covers the army's window it opens on. */
TEST(captain_box_lines_fit_their_column_and_the_list_covers_the_window)
{
	int kind = g_csKind; BYTE screen = *(BYTE *)0x004eac50;
	g_csKind = CS_LIST; *(BYTE *)0x004eac50 = 4;
	cs_size(); cs_place();
	CHECK(g_cpY >= 0 && g_cpY <= 64 && g_cpY + g_csH >= 464 && g_cpY + g_csH <= GAME_H);
	g_csKind = CS_ASK; g_csAsk.kind = CAP_ASK_TRAIT; cs_size();
	CHECK(14 + 2 * CS_COLUMN + 12 + 14 <= g_csW);
	g_csKind = kind; *(BYTE *)0x004eac50 = screen; memset(&g_csAsk, 0, sizeof g_csAsk);
	char path[MAX_PATH], *slash;
	if (!GetEnvironmentVariableA("L2HD_GAME_EXE", path, sizeof path) || !(slash = strrchr(path, '\\'))) return;
	strcpy(slash + 1, "Fntl2_9.pl8");
	if (!t_map_game()) return;
	FILE *f = known_build() ? fopen(path, "rb") : NULL;
	if (f) {
		static BYTE font[65536];
		CHECK(fread(font, 1, sizeof font, f) > 8 + 16 * 100);
		fclose(f);
		DWORD old; VirtualProtect((void *)0x00401000, 0x1000, PAGE_EXECUTE_READWRITE, &old);   // (whichever test came before)
		int (__cdecl *width)(const char *, void *) = (void *)0x004014f0;
		CHECK_EQ(width("Own castle: takes 10% less hand", font), 223);
		for (int t = 1; t <= CAP_TRAITS + 1; t++) {
			char q[64];
			snprintf(q, sizeof q, CS_QUOTED, kCsQuirk[t]);
			CHECK(width(q, font) <= CS_COLUMN - 12);
			for (int k = 0; k < 3; k++) if (kCsEffect[t][k]) CHECK(width(kCsEffect[t][k], font) <= CS_COLUMN - 12);
			for (int k = 0; k < 2 && t <= CAP_TRAITS; k++) if (kCsWhy[t][k]) CHECK(width(kCsWhy[t][k], font) <= CS_COLUMN - 12);
		}
	}
	t_unmap_game();
}
