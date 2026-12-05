/* t_morefigures.c - more figures in large battles ([Game] MoreFigures, a prototype, off as shipped): the men per figure
 * it picks at every limit, mixed types, small armies, hired men, sieges, the 12 starting places; the damage tiers, the
 * engines' men and the strength bar that go with it; nothing in multiplayer or switched off. Our own code. Included
 * from tests.c, after t_hooks.c (its install tests use its helpers). */

static const int t_mfMen[9] = { 4, 8, 16, 32, 64, 128, 256, 512, 1024 };
static const int t_mfLimit[8] = { 305, 609, 1217, 2433, 4865, 9729, 19457, 38913 };
static const int t_mfGroup[11] = { 12, 8, 8, 8, 10, 12, 6, 2, 2, 2, 1 };   // figures in a full group, by type

static void t_mf_start(BOOL on)
{
	for (int i = 0; i < 9; i++) ((int *)0x004d9658)[i] = t_mfMen[i];
	for (int t = 0; t < 11; t++) *(int *)(0x004d96d0 + t * 0x14) = t_mfGroup[t];
	g_moreFigures = on; g_mfParts = MF_ALL; g_mfBuilding = FALSE; g_mfTest[0] = 0;
	memset(&g_mfPlan, 0, sizeof g_mfPlan);
	MP_SESSION = 0;
}
static void t_mf_end(void) { g_moreFigures = FALSE; g_mfTest[0] = 0; memset(&g_mfPlan, 0, sizeof g_mfPlan); o_mf_tiers = NULL; o_mf_build = NULL; MP_SESSION = 0; }
static void t_mf_total(MfArmy *a) { a->total = a->merc; for (int t = 0; t < 7; t++) a->total += a->n[t]; }
static int t_mf_step(int men) { int s = 0; while (s < 8 && men >= t_mfLimit[s]) s++; return s; }
static void t_mf_pick(MfArmy a[2], MfPlan *p)   // as the game's step for both armies' men would have it (no engines)
{
	t_mf_total(&a[0]); t_mf_total(&a[1]);
	int s = t_mf_step(a[0].total + a[1].total);
	mf_choose(a, s ? t_mfMen[s - 1] : 0, t_mfMen[s], p);
}
/* The game's own way, group by group (FUN_0047fea7, FUN_004801f8, FUN_00480662): how many figures, groups and men. */
static int t_mf_build(const MfArmy *a, int per, int *groups, int *men)
{
	static const int field[11] = { 9, 10, 6, 3, 2, 4, 1, 5, 0, 8, 7 }, garrison[8] = { 10, 5, 1, 6, 0, 3, 2, 4 };
	int figs = 0;
	*groups = *men = 0;
	for (int k = 0; k <= (a->garrison ? 8 : 11); k++) {
		BOOL hired = k == (a->garrison ? 8 : 11);
		int t = hired ? a->mercType : a->garrison ? garrison[k] : field[k];
		int left = hired ? a->merc : a->n[t] * (t > 6 ? per : 1);
		int size = a->garrison && (t == 1 || t == 5) ? 3 : t_mfGroup[t];
		while (left > 0) {
			int g = left < size * per ? left : size * per;
			figs += g / per + (g % per != 0);
			if (t < 7) *men += g;
			++*groups;
			left -= g;
		}
	}
	return figs;
}

TEST(more_figures_first_step_stays)   // up to 304 men: 4 a figure, as in the game
{
	t_mf_start(TRUE);
	MfArmy a[2] = { { .n = { 152 } }, { .n = { 152 } } };
	MfPlan p;
	t_mf_pick(a, &p);
	CHECK_EQ(p.orig, 4); CHECK_EQ(p.value, 4); CHECK_EQ(p.figs, 76);
	t_mf_end();
}

TEST(more_figures_below_and_above_each_limit)
{
	t_mf_start(TRUE);
	for (int s = 0; s < 8; s++) {
		for (int over = 0; over < 2; over++) {
			int men = t_mfLimit[s] - 1 + over;
			MfArmy a[2] = { { .n = { 0 } }, { .n = { 0 } } };
			a[0].n[3] = (men + 1) / 2; a[1].n[4] = men / 2;
			MfPlan p;
			t_mf_pick(a, &p);
			CHECK_EQ(p.orig, t_mfMen[s + over]);
			CHECK(p.value <= p.orig);
			CHECK(s + over == 0 || p.value >= t_mfMen[s + over - 1]);
			CHECK(p.figs <= MF_SLOTS && p.figs >= p.origFigs);
			if (over) {   // one man over the limit: the game has about 39 figures, this stays near 76
				CHECK(p.origFigs <= 40);
				CHECK(p.figs >= 76);
				CHECK_EQ(p.value, t_mfMen[s]);
			}
		}
	}
	t_mf_end();
}

TEST(more_figures_the_values_between)   // 2433 men and up: 64 a figure in the game
{
	t_mf_start(TRUE);
	MfPlan p;
	MfArmy a[2] = { { .n = { [3] = 1280 } }, { .n = { [4] = 1280 } } };
	t_mf_pick(a, &p);
	CHECK_EQ(p.value, 32); CHECK_EQ(p.figs, 80);          // exactly full
	a[0].n[3] = 1281;
	t_mf_pick(a, &p);
	CHECK_EQ(p.value, 33); CHECK_EQ(p.figs, 39 + 39);     // 81 figures at 32
	a[0].n[3] = a[1].n[4] = 2432;                         // 4864 men, the step's last
	t_mf_pick(a, &p);
	CHECK_EQ(p.orig, 64); CHECK_EQ(p.value, 61); CHECK_EQ(p.figs, 80);
	a[0].n[3] = 2433;                                     // 4865: 128 in the game
	t_mf_pick(a, &p);
	CHECK_EQ(p.orig, 128); CHECK_EQ(p.value, 64); CHECK_EQ(p.figs, 39 + 38);
	t_mf_end();
}

/* Made-up armies of every size and mix: what the switch counts is what the game's own loop makes, everyone has a
 * figure, no smaller value would do, and no army has more men per figure than the game gives it. */
TEST(more_figures_counts_as_the_game_builds)
{
	t_mf_start(TRUE);
	DWORD r = 12345;
#define T_RND(n) ((int)((r = r * 1103515245u + 12345u) >> 16 & 0x7fff) % (n))
	int more = 0, kept = 0, over = 0, badCount = 0, badFit = 0, badCap = 0, badMen = 0, notLeast = 0;
	for (int k = 0; k < 4000; k++) {
		MfArmy a[2];
		memset(a, 0, sizeof a);
		for (int s = 0; s < 2; s++) {
			int scale = 1 << T_RND(11);
			for (int t = 0; t < 7; t++) if (T_RND(2)) a[s].n[t] = T_RND(scale + 1) * 2;
			if (!T_RND(3)) { a[s].mercType = T_RND(7); a[s].merc = T_RND(256); }
			if (!T_RND(4)) for (int t = 7; t < 11; t++) a[s].n[t] = T_RND(3);
			t_mf_total(&a[s]);
		}
		a[1].garrison = T_RND(2);
		int st = t_mf_step(a[0].total + a[1].total), prev = st ? t_mfMen[st - 1] : 0;
		MfPlan p;
		mf_choose(a, prev, t_mfMen[st], &p);
		int figs = 0, figsOrig = 0;
		for (int s = 0; s < 2; s++) {
			int g, m, want;
			figs += t_mf_build(&a[s], p.per[s], &g, &m);
			if (!a[s].garrison && g != p.groups[s]) badCount++;
			if (!a[s].garrison && g > 12 && g > p.origGroups[s]) badFit++;
			want = a[s].total;
			if (m != want) badMen++;
			if (p.per[s] > p.origPer[s] || p.per[s] < 1) badCap++;
			figsOrig += t_mf_build(&a[s], p.origPer[s], &g, &m);
		}
		if (figs != p.figs || figsOrig != p.origFigs) badCount++;
		if (figsOrig > 80) over++;
		if (p.value == p.orig) { kept++; continue; }
		more++;
		if (p.figs > 80) badFit++;
		for (int v = prev; v < p.value; v++) {   // every smaller value leaves someone out or runs out of places
			int f = 0, full = 0;
			for (int s = 0; s < 2; s++) {
				int g, m, per = min(mf_per(a[s].total, v), p.origPer[s]);
				f += t_mf_build(&a[s], per, &g, &m);
				if (!a[s].garrison && g > max(12, p.origGroups[s])) full = 1;
			}
			if (f <= 80 && !full) notLeast++;
		}
	}
#undef T_RND
	CHECK_EQ(badCount, 0); CHECK_EQ(badFit, 0); CHECK_EQ(badCap, 0); CHECK_EQ(badMen, 0); CHECK_EQ(notLeast, 0);
	CHECK(more > 500); CHECK(kept > 100);
	CHECK(over > 0);   // (the game's own value passes 80 figures for some of them)
	t_mf_end();
}

TEST(more_figures_the_game_can_leave_men_out)   // every type on both sides, just under 2433: 84 figures for 80 slots
{
	t_mf_start(TRUE);
	MfArmy a[2] = { { .n = { 161, 161, 161, 161, 161, 161, 161 } }, { .n = { 161, 161, 161, 161, 161, 161, 161 } } };
	MfPlan p;
	t_mf_pick(a, &p);
	CHECK_EQ(a[0].total + a[1].total, 2254);
	CHECK_EQ(p.orig, 32); CHECK_EQ(p.origFigs, 84);
	CHECK_EQ(p.value, 32);   // nothing smaller fits, and it may not go above the game's value: as in the game
	t_mf_end();
}

TEST(more_figures_small_armies)
{
	t_mf_start(TRUE);
	for (int v = 8; v <= 64; v *= 2) CHECK_EQ(mf_per(v * 9 - 1, v), v / 2);   // the game's own rule
	CHECK_EQ(mf_per(9 * 64, 64), 64);
	CHECK_EQ(mf_per(100, 4), 4);
	CHECK_EQ(mf_per(1000, 128), 64); CHECK_EQ(mf_per(1000, 256), 64); CHECK_EQ(mf_per(1000, 1024), 64);
	CHECK_EQ(mf_per(290, 33), 16); CHECK_EQ(mf_per(300, 33), 33);
	MfArmy a[2] = { { .n = { [3] = 2300 } }, { .n = { [3] = 300 } } };   // 300 men: 32 a figure in the game
	MfPlan p;
	t_mf_pick(a, &p);
	CHECK_EQ(p.origPer[0], 64); CHECK_EQ(p.origPer[1], 32);
	CHECK(p.value < 64);
	CHECK_EQ(p.per[0], p.value);
	CHECK(p.per[1] <= 32);                                               // never above the game's 32
	CHECK(p.figs <= 80);
	t_mf_end();
}

TEST(more_figures_hired_men_and_engines)
{
	t_mf_start(TRUE);
	MfArmy a = { .n = { [3] = 100, [7] = 2, [8] = 1, [9] = 1, [10] = 3 }, .mercType = 3, .merc = 40 };
	t_mf_total(&a);
	CHECK_EQ(a.total, 140);
	CHECK_EQ(mf_army_figs(&a, 33), 4 + 2 + 7);             // the hired swordsmen round up on their own; an engine is one
	CHECK_EQ(mf_army_groups(&a, 33), 1 + 1 + 1 + 1 + 1 + 3);
	a.garrison = TRUE;
	CHECK_EQ(mf_army_figs(&a, 33), 4 + 2 + 3);             // a castle's garrison: only the oil
	t_mf_end();
}

TEST(more_figures_twelve_starting_places)   // FUN_0048169e reads past the list for a 13th group
{
	t_mf_start(TRUE);
	MfArmy a[2] = { { .n = { [6] = 2560 } }, { .n = { [3] = 0 } } };   // knights, 6 figures a group
	MfPlan p;
	t_mf_pick(a, &p);
	CHECK_EQ(p.orig, 64); CHECK_EQ(p.origGroups[0], 7);
	CHECK_EQ(p.value, 36);                                             // 32 fits the 80 slots, but with 14 groups
	CHECK(p.groups[0] <= 12);
	a[0].garrison = TRUE;
	mf_choose(a, 32, 64, &p);
	CHECK_EQ(p.value, 32); CHECK_EQ(p.figs, 80);                       // a garrison is placed by type
	t_mf_end();
}

/* ---- in the battle: army 1 (side 1) attacks army 2 (side 2) ---- */
static int t_mfTiers[3];
static void __cdecl t_mf_game_tiers(void)
{
	*(int *)0x0053e86c = t_mfTiers[0]; *(int *)0x00522f54 = t_mfTiers[1]; *(int *)0x00522f5c = t_mfTiers[2];
}
static void t_mf_armies(int swords, int pikes)
{
	*(int *)0x00568210 = 1; *(int *)0x00568218 = 2;
	for (int s = 0; s < 2; s++) {
		BYTE *r = mf_rec(1 + s);
		memset(r, 0, 0x1a4);
		r[0] = (BYTE)(1 + s);
		*(int *)(r + 0x168) = s ? pikes : swords;
		*(short *)(r + 0x16c + 2 * (s ? 4 : 3)) = (short)(s ? pikes : swords);
	}
	*(int *)0x00522f6c = t_mf_step(swords + pikes);
	t_mfTiers[0] = 48; t_mfTiers[1] = 32; t_mfTiers[2] = 12;   // the game's at 64 men a figure
	o_mf_tiers = t_mf_game_tiers;
}

TEST(more_figures_damage_tiers_and_the_armies_value)
{
	t_mf_start(TRUE);
	t_mf_armies(1281, 1280);
	g_mfBuilding = TRUE;
	h_mf_tiers();
	CHECK_EQ(g_mfPlan.value, 33);
	CHECK_EQ(*(int *)0x0053e86c, 24); CHECK_EQ(*(int *)0x00522f54, 16); CHECK_EQ(*(int *)0x00522f5c, 6);
	*(int *)0x004eea9c = 64;
	l2hd_mf_set(1);
	CHECK_EQ(*(int *)0x004eea9c, 33);
	g_mfParts = MF_ALL & ~MF_TIERS;
	h_mf_tiers();
	CHECK_EQ(g_mfPlan.value, 33);
	CHECK_EQ(*(int *)0x0053e86c, 48);
	t_mf_end();
}

TEST(more_figures_off_or_in_multiplayer_nothing_changes)
{
	for (int k = 0; k < 2; k++) {
		t_mf_start(k == 1);
		t_mf_armies(1281, 1280);
		MP_SESSION = k;                                     // k = 1: the switch is on, in a multiplayer game
		g_mfBuilding = TRUE;
		h_mf_tiers();
		CHECK_EQ(*(int *)0x0053e86c, 48); CHECK_EQ(*(int *)0x00522f54, 32); CHECK_EQ(*(int *)0x00522f5c, 12);
		*(int *)0x004eea9c = 64;
		l2hd_mf_set(1);
		CHECK_EQ(*(int *)0x004eea9c, 64);
		t_unit(1, 1, 10, 10, 1);
		FIG_S(1, 0x1a0) = 33;
		CHECK_EQ(l2hd_mf_bar(0x1b0), 33);
		t_mf_end();
	}
	// a plan left from a single player battle does nothing once a multiplayer game is open
	t_mf_start(TRUE);
	t_mf_armies(1281, 1280);
	g_mfBuilding = TRUE;
	h_mf_tiers();
	CHECK(mf_on());
	MP_SESSION = 1;
	CHECK(!mf_on());
	*(int *)0x004eea9c = 64;
	l2hd_mf_set(1);
	CHECK_EQ(*(int *)0x004eea9c, 64);
	t_mf_end();
}

TEST(more_figures_strength_bar)   // a full figure's bar is full: the game's shift takes 64 men to 16 pictures
{
	t_mf_start(TRUE);
	g_mfPlan.orig = 64; g_mfPlan.value = 33;
	t_unit(1, 1, 10, 10, 1);
	FIG_S(1, 0x1a0) = 33;
	CHECK_EQ(l2hd_mf_bar(0x1b0), 64);
	FIG_S(1, 0x1a0) = 1;
	CHECK_EQ(l2hd_mf_bar(0x1b0), 1);
	for (int m = 1; m <= 33; m++) { FIG_S(1, 0x1a0) = (short)m; CHECK(l2hd_mf_bar(0x1b0) <= 64); }
	FIG(1)[0x12] = 7; FIG_S(1, 0x1a0) = 64;               // an engine keeps the game's men, so its bar too
	CHECK_EQ(l2hd_mf_bar(0x1b0), 64);
	FIG_S(1, 0x1a0) = 20;
	CHECK_EQ(l2hd_mf_bar(0x1b0), 20);
	t_mf_end();
}

static void __cdecl t_mf_game_build(void)   // makes a swordsman and a catapult for the attacker
{
	t_calls++;
	h_mf_tiers();
	int per = 64;
	if (mf_on()) per = g_mfPlan.per[0];
	t_unit(1, 1, 10, 10, 1)[0x12] = 3; FIG_S(1, 0x1a0) = (short)per;
	t_unit(2, 1, 20, 20, 2)[0x12] = 7; FIG_S(2, 0x1a0) = (short)per;
}
TEST(more_figures_engines_keep_their_men)
{
	t_mf_start(TRUE);
	t_mf_armies(1281, 1280);
	o_mf_build = t_mf_game_build;
	h_mf_build();
	CHECK_EQ(t_calls, 1);
	CHECK(!g_mfBuilding);
	CHECK_EQ(FIG_S(1, 0x1a0), 33);
	CHECK_EQ(FIG_S(2, 0x1a0), 64);
	g_mfParts = MF_ALL & ~MF_ENGINES;
	h_mf_build();
	CHECK_EQ(FIG_S(2, 0x1a0), 33);
	t_mf_end();
}

TEST(more_figures_a_loaded_battle_keeps_its_figures)
{
	t_mf_start(TRUE);
	t_mf_armies(1281, 1280);
	t_unit(1, 1, 10, 10, 1);
	FIG_S(1, 0x1a0) = 60;                                 // built with the game's 64
	h_mf_tiers();                                         // (not from the build: FUN_00477c89, a loaded battle)
	CHECK(!mf_on());
	CHECK_EQ(*(int *)0x0053e86c, 48);
	FIG_S(1, 0x1a0) = 33;                                 // built with the switch on
	h_mf_tiers();
	CHECK(mf_on());
	CHECK_EQ(*(int *)0x0053e86c, 24);
	t_mf_end();
}

TEST(more_figures_test_armies)   // [Debug] TestArmies: custom battles in single player only
{
	t_mf_start(FALSE);
	MfArmy a[2];
	CHECK(mf_test_parse("0,0,0,1217,0,0,0,0,0,0,0/0,0,0,0,1216,0,0,0,0,0,0", a));
	CHECK_EQ(a[0].total, 1217); CHECK_EQ(a[1].n[4], 1216);
	CHECK(mf_test_parse("1,2,3,4,5,6,7,1,1,1,0,3,200/0,0,0,0,9,0,0,0,0,0,2", a));
	CHECK_EQ(a[0].total, 28 + 200); CHECK_EQ(a[0].mercType, 3); CHECK_EQ(a[1].n[10], 2);
	CHECK(!mf_test_parse("", a));
	CHECK(!mf_test_parse("1,2,3/4,5,6", a));
	CHECK(!mf_test_parse("0,0,0,1,0,0,0,0,0,0,0", a));
	CHECK(!mf_test_parse("0,0,0,-1,0,0,0,0,0,0,0/0,0,0,1,0,0,0,0,0,0,0", a));
	t_mf_armies(100, 100);
	lstrcpyA(g_mfTest, "0,0,0,1217,0,0,0,0,0,0,0/0,0,0,0,1216,0,0,0,0,0,0");
	*(int *)0x0057a0f0 = 0;                               // a campaign battle: left alone
	mf_test_armies();
	CHECK_EQ(*(int *)(mf_rec(1) + 0x168), 100);
	*(int *)0x0057a0f0 = 1; MP_SESSION = 1;               // multiplayer: left alone
	mf_test_armies();
	CHECK_EQ(*(int *)(mf_rec(1) + 0x168), 100);
	MP_SESSION = 0;
	mf_test_armies();
	CHECK_EQ(*(int *)(mf_rec(1) + 0x168), 1217);
	CHECK_EQ(*(short *)(mf_rec(2) + 0x16c + 8), 1216);
	t_mf_end();
}

TEST(hooks_more_figures)   // on the game's exe: every site as expected with the switch on, untouched without it
{
	static const DWORD at[] = { 0x0047efee, 0x0047f42d, 0x0047ff89, 0x004802da, 0x004be1d0, 0x004be1f6 };
	BOOL wide;
	char *log = t_install_with(0, "[Game]\r\nMoreFigures=1\r\n", &wide);
	if (!log) return;
	CHECK_EQ(t_count_lines(log, "more figures on (parts 7)"), 1);
	CHECK_EQ(t_count_lines(log, "not hooked"), 0);
	for (int i = 0; i < 6; i++) CHECK_EQ(*(BYTE *)at[i], 0xE9);
	CHECK(o_mf_tiers != NULL && o_mf_build != NULL);
	// the tables this file's made-up ones copy
	CHECK(!memcmp((void *)0x004d9658, t_mfMen, sizeof t_mfMen));
	for (int s = 0; s < 8; s++) CHECK_EQ(((int *)0x004d95d8)[2 * s], t_mfLimit[s]);
	for (int t = 0; t < 11; t++) CHECK_EQ(*(int *)(0x004d96d0 + t * 0x14), t_mfGroup[t]);
	free(log);
	t_unmap_game();
	log = t_install_with(0, "", &wide);
	if (!log) return;
	CHECK_EQ(t_count_lines(log, "more figures off"), 1);
	for (int i = 0; i < 6; i++) CHECK(*(BYTE *)at[i] != 0xE9);
	CHECK(o_mf_tiers == NULL && o_mf_build == NULL);
	free(log);
	t_unmap_game();
	t_mf_end();
}
