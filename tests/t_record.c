/* t_record.c - the battle record ([Debug] BattleRecord, hd\battle_record.h): its lines, its limits and its hooks.
 * Our own code. Included by tests.c, after t_hooks.c (whose helpers the install tests use).
 *
 * The scripted campaign below runs the record's hooks round stand-ins for the game's functions on made-up armies; the
 * stand-ins do roughly what the game's do. What it writes must be tests\record_golden.txt (but for the code addresses,
 * which here are the tests' own: the file has the game's), which tests\test_captain_record.py reads too, so the format
 * can't drift between the patch and the reader. With L2HD_RECORD_OUT set, the file written is copied there.
 * record_captains_golden.txt is the same campaign with [Game] Captains on: the patch's captain rules run on it, and the
 * reader works them out again from the raw lines and compares (L2HD_RECORD_CAP_OUT copies that one). */

#define RA(i) ((BYTE *)0x0052f0b0 + (i) * 0x1a4)
#define RI(a) (*(int *)(a))

static int t_recMen[7], t_recMade;
static const char *t_rec_string(int table, int idx) { (void)table, (void)idx; return "The Lions."; }
static BYTE t_recSave[0x200000];   // a "save": the fake game memory as it was

static void t_rec_set_men(int a, int b, int c, int d, int e, int f, int g)
{
	int m[7] = { a, b, c, d, e, f, g };
	memcpy(t_recMen, m, sizeof m);
}
static int t_rec_total(int slot) { return RI(RA(slot) + 0x168); }
static void t_rec_count(int slot)
{
	int n = RA(slot)[0x196];
	for (int k = 0; k < 7; k++) n += *(short *)(RA(slot) + 0x16c + 2 * k);
	RI(RA(slot) + 0x168) = n;
}
static int t_rec_slot(int owner, int county)   // the first free record, made an army of t_recMen
{
	for (int i = 1; i <= 150; i++) {
		BYTE *r = RA(i);
		if (r[0]) continue;
		memset(r, 0, 0x1a4);
		r[0] = (BYTE)(owner ? owner : 6); r[1] = owner == 1; r[8] = 1; r[0x10] = r[0x11] = (BYTE)county;
		r[0x14f] = (BYTE)(++t_recMade); *(short *)(r + 0x164) = (short)RI(0x00553edc);
		for (int k = 0; k < 7; k++) *(short *)(r + 0x16c + 2 * k) = (short)t_recMen[k];
		t_rec_count(i);
		return i;
	}
	return 0;
}
static int __cdecl t_game_raise(int lord, int county, int hired, int cost)
{
	(void)hired; (void)cost;
	int s = t_rec_slot(lord, county);
	RI(0x0052afe0) = s;
	return s != 0;
}
static int __cdecl t_game_free(int slot) { memset(RA(slot), 0, 0x1a4); return 0; }
static int __cdecl t_game_remove(int slot) { h_rec_free(slot); return 0; }
static int __cdecl t_game_split(int lord, int old, int a3, int a4)   // the new army takes the swordsmen
{
	(void)a3; (void)a4;
	t_rec_set_men(0, 0, 0, *(short *)(RA(old) + 0x172), 0, 0, 0);
	int s = t_rec_slot(lord, RA(old)[0x10]);
	*(short *)(RA(old) + 0x172) = 0;
	t_rec_count(old);
	RI(0x0052afe0) = s;
	return 0;
}
static int __cdecl t_game_join(int a, int b)
{
	if (t_rec_total(a) + t_rec_total(b) > 1500) return 0;
	for (int k = 0; k < 7; k++) *(short *)(RA(a) + 0x16c + 2 * k) += *(short *)(RA(b) + 0x16c + 2 * k);
	t_rec_count(a);
	h_rec_remove(b);
	return 0;
}
static int t_rec_score(int slot)
{
	int s = 0;
	for (int k = 0; k < 7; k++) s += *(short *)(RA(slot) + 0x16c + 2 * k) * RI(0x004d4b98 + 4 * k);
	if (RA(slot)[0x196]) s += RI(0x004d4b98 + 4 * RA(slot)[0x195]) * RA(slot)[0x196];
	return s < 1 ? 1 : s + 20;
}
static int __cdecl t_game_calc(void)
{
	static const int step[][2] = { { 110, 10 }, { 130, 20 }, { 160, 30 }, { 180, 40 }, { 220, 50 }, { 270, 65 }, { 360, 80 }, { 500, 90 }, { 700, 95 }, { 900, 98 } };
	static const int castle[5] = { 160, 200, 250, 320, 400 };
	int a = RI(0x00568210), d = RI(0x00568218), sa = t_rec_score(a), sd = t_rec_score(d), keep = 100;
	if (RI(0x0053e8fc)) sd = castle[RI(0x0055401c)] * sd / 100;
	int ratio = sa < sd ? sd * 100 / sa : sa * 100 / sd;
	for (int i = 0; i < 10; i++) if (ratio < step[i][0]) { keep = step[i][1]; break; }
	int w = sa < sd ? d : a, l = sa < sd ? a : d;
	for (int k = 0; k < 7; k++) {
		short *m = (short *)(RA(w) + 0x16c + 2 * k);
		*m = (short)(keep * *m / 100);
		*(short *)(RA(l) + 0x16c + 2 * k) = 0;
	}
	RA(w)[0x196] = (BYTE)(keep * RA(w)[0x196] / 100); RA(l)[0x196] = 0;
	t_rec_count(w); t_rec_count(l);
	RI(0x0057c924) = w;
	RI(0x0056d5c8) = 0;
	return 0;
}
static void __cdecl t_game_result(int fought)
{
	(void)fought;
	int a = RI(0x00568210), d = RI(0x00568218), l = RI(0x0057c924) == a ? d : a;
	if (RA(l)[0x199] && t_rec_total(l)) RA(l)[0x199] = 0;           // a besieger thrown back
	else if (RI(0x0056d5c8) == 1 && t_rec_total(l) >= 50) {         // got away: halved
		for (int k = 0; k < 7; k++) *(short *)(RA(l) + 0x16c + 2 * k) /= 2;
		t_rec_count(l);
	}
	else h_rec_remove(l);
}
static int __cdecl t_game_season(void)
{
	if (RI(0x0057c934) == 4) { RI(0x0057c934) = 1; RI(0x00553edc)++; }
	else RI(0x0057c934)++;
	RI(0x00553240)++;
	return 0;
}
static int __cdecl t_rec_load(const char *path)
{
	if (!path) return 1;
	memcpy(t_gameLo, t_recSave, t_gameHi - t_gameLo);
	return 0;
}
static int t_recA, t_recB;
static int __cdecl t_game_new(void)
{
	RI(0x00553edc) = 1267; RI(0x0057c934) = 3; RI(0x00553240) = 0;
	t_rec_set_men(100, 0, 0, 80, 120, 0, 0);
	h_rec_raise(1, 5, 0, 0); t_recA = RI(0x0052afe0);
	t_rec_set_men(0, 0, 0, 40, 0, 0, 60);
	h_rec_raise(2, 3, 0, 0); t_recB = RI(0x0052afe0);
	h_rec_season();
	return 0;
}
static int __cdecl t_game_battle(void) { return RA(RI(0x00568210))[1] || RA(RI(0x00568218))[1]; }

static void t_rec_memory(void)   // the made-up campaign's fixed data: weights, options, counties
{
	static const int w[7] = { 2, 16, 8, 13, 9, 13, 22 };
	for (int k = 0; k < 7; k++) RI(0x004d4b98 + 4 * k) = w[k];
	*(DWORD *)0x004a97c4 = 1500;
	RI(0x0057c8cc) = 1;
	RI(0x0053f23c) = 1; RI(0x0053f284) = 1;
	*(BYTE *)(0x0053f9b5 + 3 * 0x300) = 2;   // county 3: lord 2's
	*(BYTE *)(0x0053f9b5 + 5 * 0x300) = 1;
	*(BYTE *)(0x0053f9b5 + 6 * 0x300) = 3;
}
static void t_rec_stubs(void)
{
	o_rec_battle = t_game_battle; o_rec_calc = t_game_calc; o_sf_battle_end = t_game_result;
	o_rec_raise = t_game_raise; o_rec_split = t_game_split; o_rec_join = t_game_join;
	o_rec_remove = t_game_remove; o_rec_free = t_game_free; o_rec_season = t_game_season;
	o_save_read = t_rec_load; o_rec_new = t_game_new;
	g_screenFixes = g_fixLoadMap = FALSE;   // (those two hooks' own fixes call the game: t_rec_off puts them back)
}
static void t_rec_on(void) { g_evOn = g_recOn = TRUE; }
static void t_rec_off(void) { g_evOn = g_recOn = g_capOn = g_capSet = FALSE; g_screenFixes = g_fixLoadMap = TRUE; }
static void t_rec_forget(void) { g_evOn = g_recOn = g_capOn = FALSE; g_screenFixes = g_fixLoadMap = TRUE; g_capQuestion = g_capDebugXp = 0; memset(g_capDebugTrait, 0, sizeof g_capDebugTrait); memset(&g_capBattle, 0, sizeof g_capBattle); g_capAsks = 0; g_capString = t_rec_string; g_capUi = 0; g_csKind = 0; g_csHits = 0; g_recQuestion = g_recInNew = g_recDepth = g_recLen = g_recFailed = 0; t_recMade = 0; g_jenMods = FALSE; g_aiLevelSet = 0; g_moreFigures = FALSE; g_lsiegeSet = 0; g_jenGarrison = 0; g_garOwn = FALSE; }

static void t_rec_fight(int att, int def, int county, int assault, int castle)
{
	RI(0x00568210) = att; RI(0x00568218) = def; RI(0x0056822c) = county;
	RI(0x0055401c) = castle;
	h_rec_battle();
	RI(0x0053e8fc) = assault;
}
static void t_rec_script(void)
{
	t_rec_memory();
	h_rec_new();                                                       // A (yours) and B (lord 2)
	// 1: A takes the unowned county 4: its defenders, raised for the battle, calculated; they are sent home... dead
	t_rec_set_men(100, 0, 0, 0, 0, 0, 0);
	h_rec_raise(0, 4, 0, 0);
	int levy = RI(0x0052afe0);
	RA(levy)[0x167] = 1;
	RA(t_recA)[0x10] = 4;
	t_rec_fight(t_recA, levy, 4, 0, 0);
	h_rec_calc();
	h_sf_battle_end(0);
	h_rec_season();
	// split the swordsmen off, a refused join (too many men), then joined back
	h_rec_split(1, t_recA, 0, 0);
	int c = RI(0x0052afe0);
	t_rec_set_men(1400, 0, 0, 0, 0, 0, 0);
	h_rec_raise(1, 5, 0, 0);
	int big = RI(0x0052afe0);
	h_rec_join(t_recA, big);
	h_rec_remove(big);                                                 // (disbanded)
	h_rec_join(t_recA, c);
	// 2: B attacks A in county 4: A wins calculated, as the defender
	RA(t_recB)[0x10] = 4;
	t_rec_fight(t_recB, t_recA, 4, 0, 0);
	h_rec_calc();
	h_sf_battle_end(0);
	h_rec_season();
	memcpy(t_recSave, t_gameLo, t_gameHi - t_gameLo);                  // saved here
	// 3: A assaults lord 2's castle in county 3; the battle is fought, then "Retreat from field?" yes
	t_rec_set_men(0, 0, 0, 0, 0, 40, 0);
	h_rec_raise(2, 3, 0, 0);
	int gar = RI(0x0052afe0);
	RA(gar)[0x198] = 3;
	RA(t_recA)[0x10] = 3;
	RA(t_recA)[0x199] = 0;
	t_rec_fight(t_recA, gar, 3, 1, 0);
	RI(0x005653f4) = 0;                                                // (the fought battle's set-up)
	g_recQuestion = 12; RI(0x005653f4) = 1;
	h_rec_calc();
	h_sf_battle_end(1);
	// back to the save: that battle never happened. A load that fails writes nothing
	h_save_read(NULL);
	h_save_read("x");
	// 4: A assaults the castle again, besieging it, and is thrown back with under half its men
	t_rec_set_men(0, 0, 0, 0, 0, 40, 0);
	h_rec_raise(2, 3, 0, 0);
	gar = RI(0x0052afe0);
	RA(gar)[0x198] = 3;
	RA(t_recA)[0x10] = 3;
	RA(t_recA)[0x199] = 3;
	t_rec_fight(t_recA, gar, 3, 1, 0);
	*(short *)(RA(t_recA) + 0x16c) = 4; *(short *)(RA(t_recA) + 0x170) = 0; *(short *)(RA(t_recA) + 0x172) = 3;
	*(short *)(RA(t_recA) + 0x174) = 5;
	t_rec_count(t_recA);
	RI(0x0057c924) = gar; RI(0x0056d5c8) = 0;
	h_sf_battle_end(1);
	h_rec_season();
	// 5: computer against computer: lord 2 marches on lord 3's army in county 6; the loser gets away
	t_rec_set_men(0, 0, 0, 0, 200, 0, 0);
	h_rec_raise(3, 6, 0, 0);
	int e = RI(0x0052afe0);
	t_rec_set_men(0, 0, 0, 0, 0, 0, 150);
	h_rec_raise(2, 6, 0, 0);
	int f = RI(0x0052afe0);
	t_rec_fight(f, e, 6, 0, 0);
	h_rec_calc();
	h_sf_battle_end(0);
	// another unit (kind 4) freed
	BYTE *u = RA(100);
	u[0] = 2; u[8] = 4;
	h_rec_free(100);
	h_rec_season();
}

static char *t_rec_read(void)
{
	char p[MAX_PATH];
	t_path(p, sizeof p, "lords2hd-record.txt");
	FILE *f = fopen(p, "rb");
	if (!f) return NULL;
	fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
	char *s = calloc(1, n + 1);
	if (s) s[fread(s, 1, n, f)] = 0;
	fclose(f);
	return s;
}
/* The text without carriage returns, every code address and the opening "start" line's build as "*". */
static char *t_rec_plain(const char *s)
{
	char *out = calloc(1, strlen(s) + 1), *w = out;
	while (*s) {
		if (!strncmp(s, "from=", 5)) {
			memcpy(w, "from=*", 6); w += 6; s += 5;
			while (*s && *s != ' ' && *s != '\n' && *s != '\r') s++;
			continue;
		}
		if (*s != '\r') *w++ = *s;
		s++;
	}
	return out;
}

static void t_rec_golden(const char *file, const char *copyTo, BOOL captains)
{
	t_rec_forget();
	t_rec_stubs();
	t_rec_on();
	g_capOn = captains;
	t_rec_script();
	t_rec_off();
	char *got = t_rec_read();
	REQUIRE(got != NULL);
	const char *copy = getenv(copyTo);
	if (copy && *copy) { FILE *f = fopen(copy, "wb"); if (f) { fputs(got, f); fclose(f); } }
	char *want = t_slurp(file);
	REQUIRE(want != NULL);
	char *a = t_rec_plain(got), *b = t_rec_plain(want);
	if (strcmp(a, b)) {
		int line = 1, i = 0;
		while (a[i] && a[i] == b[i]) line += a[i++] == '\n';
		int s = i; while (s && a[s - 1] != '\n') s--;
		printf("    line %d differs:\n    wrote  %.200s\n    golden %.200s\n", line, a + s, b + s);
	}
	CHECK(!strcmp(a, b));
	free(a); free(b); free(got); free(want);
}
TEST(record_the_scripted_campaign_is_the_golden_file)
{
	t_rec_golden("tests\\record_golden.txt", "L2HD_RECORD_OUT", FALSE);
}
TEST(record_the_campaign_with_captains_on_is_its_golden_file)
{
	t_rec_golden("tests\\record_captains_golden.txt", "L2HD_RECORD_CAP_OUT", TRUE);
}

TEST(record_army_line_is_the_record_s_fields)
{
	t_rec_forget();
	t_rec_memory();
	RI(0x00553edc) = 1270; RI(0x0057c934) = 2;
	BYTE *r = RA(7);
	r[0] = 2; r[1] = 0; r[8] = 1; r[0x10] = 3; r[0x11] = 4; r[0x14f] = 9; *(short *)(r + 0x164) = 1268; r[0x167] = 2;
	RI(r + 0x168) = 91;
	for (int k = 0; k < 7; k++) *(short *)(r + 0x16c + 2 * k) = (short)(k + 1);
	r[0x195] = 6; r[0x196] = 63; r[0x197] = 5; r[0x198] = 3; r[0x199] = 0;
	rec_start_line("army");
	rec_army("a", 7);
	rec_army("b", -1);
	rec_end_line();
	CHECK(!strcmp(g_recBuf, "army y=1270 s=2 a=7,2,0,1,3,4,9,1268,2,91,1,2,3,4,5,6,7,6,63,5,3,0,00000000000000 b=-\n"));
	int fields = 1;
	for (const char *p = REC_FIELDS; *p; p++) fields += *p == ',';
	CHECK_EQ(fields, 23);
	g_recLen = 0;
}

static int t_recCalls, t_recArgs[4];
static int __cdecl t_still0(void) { t_recCalls++; return 7; }
static int __cdecl t_still1(int a) { t_recCalls++; t_recArgs[0] = a; return 7; }
static int __cdecl t_still2(int a, int b) { t_recCalls++; t_recArgs[0] = a; t_recArgs[1] = b; return 7; }
static int __cdecl t_still4(int a, int b, int c, int d) { t_recCalls++; t_recArgs[0] = a; t_recArgs[1] = b; t_recArgs[2] = c; t_recArgs[3] = d; return 7; }
static int __cdecl t_still_load(const char *p) { t_recCalls++; return p ? 0 : 1; }
static void __cdecl t_still_end(int a) { t_recCalls++; t_recArgs[0] = a; }
static void t_rec_still(void)
{
	o_rec_battle = o_rec_calc = o_rec_season = o_rec_new = t_still0;
	o_rec_remove = o_rec_free = t_still1;
	o_sf_battle_end = t_still_end;
	o_rec_join = t_still2;
	o_rec_raise = o_rec_split = t_still4;
	o_save_read = t_still_load;
	g_screenFixes = g_fixLoadMap = FALSE;
	t_recCalls = 0;
}
static DWORD t_rec_game_crc(void) { return crc_block(~0u, t_gameLo, t_gameHi - t_gameLo); }
static void t_rec_made_up(void)   // armies, a battle and noise to read
{
	t_rec_memory();
	for (BYTE *p = (BYTE *)0x0052f0b0; p < (BYTE *)0x0052f0b0 + 151 * 0x1a4; p++) *p = (BYTE)t_rand();
	t_rec_set_men(10, 20, 30, 40, 50, 60, 70);
	t_recMade = 0;
	memset(RA(1), 0, 0x1a4); memset(RA(2), 0, 0x1a4);
	t_rec_slot(1, 3); t_rec_slot(2, 3);
	RI(0x00568210) = 1; RI(0x00568218) = 2; RI(0x0056822c) = 3; RI(0x0052afe0) = 2;
}
/* Every hook: it runs the game's function once with the same arguments, gives back its answer, and by itself writes
 * nothing in the game: its whole memory is the same before and after. */
#define T_REC_QUIET(call, want) do {                                          \
		DWORD t_c = t_rec_game_crc(); int t_n = t_recCalls;                   \
		int t_r = (call);                                                     \
		CHECK_EQ(t_r, (want)); CHECK_EQ(t_recCalls, t_n + 1);                 \
		CHECK(t_rec_game_crc() == t_c);                                       \
	} while (0)
static void t_rec_all_hooks(void)
{
	T_REC_QUIET(h_rec_battle(), 7);
	T_REC_QUIET(h_rec_calc(), 7);
	{ DWORD c = t_rec_game_crc(); int n = t_recCalls; h_sf_battle_end(1); CHECK_EQ(t_recCalls, n + 1); CHECK(t_rec_game_crc() == c); }
	CHECK_EQ(t_recArgs[0], 1);
	T_REC_QUIET(h_rec_raise(1, 3, 4, 5), 7);    CHECK(t_recArgs[0] == 1 && t_recArgs[1] == 3 && t_recArgs[2] == 4 && t_recArgs[3] == 5);
	T_REC_QUIET(h_rec_split(1, 2, 6, 8), 7);    CHECK(t_recArgs[0] == 1 && t_recArgs[1] == 2 && t_recArgs[2] == 6 && t_recArgs[3] == 8);
	T_REC_QUIET(h_rec_join(1, 2), 7);           CHECK(t_recArgs[0] == 1 && t_recArgs[1] == 2);
	T_REC_QUIET(h_rec_remove(2), 7);            CHECK_EQ(t_recArgs[0], 2);
	T_REC_QUIET(h_rec_free(2), 7);              CHECK_EQ(t_recArgs[0], 2);
	T_REC_QUIET(h_rec_free(5000), 7);           CHECK_EQ(t_recArgs[0], 5000);   // (not a slot: nothing read)
	T_REC_QUIET(h_rec_season(), 7);
	T_REC_QUIET(h_save_read("x"), 0);
	T_REC_QUIET(h_save_read(NULL), 1);
	T_REC_QUIET(h_rec_new(), 7);
}
static void t_rec_all_hooks_loose(void)
{
	h_rec_battle(); h_rec_calc(); h_sf_battle_end(1); h_rec_raise(1, 3, 4, 5); h_rec_split(1, 2, 6, 8); h_rec_join(1, 2);
	h_rec_remove(2); h_rec_free(2); h_rec_season(); h_save_read("x"); h_save_read(NULL); h_rec_new();
}
TEST(record_hooks_only_read_the_game)
{
	t_rec_forget();
	t_rec_made_up();
	t_rec_still();
	t_rec_on();
	t_rec_all_hooks();
	t_rec_off();
	char *got = t_rec_read();
	REQUIRE(got != NULL);
	CHECK(strstr(got, "battle.begin ") && strstr(got, "calc.out ") && strstr(got, "free ") && strstr(got, "new.end "));
	CHECK_EQ(g_recDepth, 0); CHECK_EQ(g_recInNew, 0);
	free(got);
}

TEST(record_writes_nothing_when_off_in_multiplayer_or_a_custom_battle)
{
	for (int mode = 0; mode < 3; mode++) {
		t_rec_forget();
		t_rec_made_up();
		t_rec_still();
		g_evOn = g_recOn = mode != 0;
		RI(0x00553030) = mode == 1;
		RI(0x0057a0f0) = mode == 2;
		t_rec_all_hooks();
		t_rec_off();
		char *got = t_rec_read();
		CHECK(got == NULL);
		free(got);
		RI(0x00553030) = RI(0x0057a0f0) = 0;
	}
}

TEST(record_is_added_to_never_emptied)
{
	t_rec_forget();
	t_write("lords2hd-record.txt", "earlier\n", 8);
	t_rec_memory();
	t_rec_still();
	t_rec_on();
	h_rec_season();
	t_rec_off();
	char *got = t_rec_read();
	REQUIRE(got != NULL);
	CHECK(!strncmp(got, "earlier\nlist.begin ", 19));
	free(got);
}

TEST(record_notes_the_question_that_was_opened)
{
	t_rec_forget();
	o_yesno_open = (yesno_open_t)t_still4;
	g_off = 0;
	*(BYTE *)0x004eac50 = 0;
	h_yesno_open(12, 160, 160, 0);
	CHECK_EQ(g_recQuestion, 0);                 // off: not noted
	g_evOn = g_recOn = TRUE;
	h_yesno_open(12, 160, 160, 0); CHECK_EQ(g_recQuestion, 12);
	h_yesno_open(30, 160, 160, 0); CHECK_EQ(g_recQuestion, 12);   // another question
	h_yesno_open(9, 160, 160, 0); CHECK_EQ(g_recQuestion, 9);
	t_rec_off();
}

/* ---- on a real Lords2.exe (-GameExe) ---- */

// The events' own hooks (the battle's result and the load are the screen fixes' and the load fix's).
static const DWORD t_recSites[9] = { 0x004a6a30, 0x004aad07, 0x004a9a9a, 0x00437fd7, 0x004aa181, 0x004aa039, 0x0046f0a9,
	0x00448440, 0x00497ced };

TEST(record_hooks_go_in_only_when_switched_on)
{
	BOOL on;
	t_rec_forget();
	if (!t_map_game()) return;
	BYTE was[9][8];
	for (int i = 0; i < 9; i++) memcpy(was[i], (void *)t_recSites[i], 8);
	t_unmap_game();
	for (int wide = 0; wide < 2; wide++) {   // off (the default, not in the ini): every site as the game has it
		t_rec_forget();
		char *log = t_install(wide, &on);
		if (!log) return;
		CHECK(!g_recOn && !g_capOn && !g_evOn);
		for (int i = 0; i < 9; i++)   // (the joining: the mercenary fix's, straight to the game's own)
			if (t_recSites[i] == 0x004aa181) CHECK(g_canMercs && o_combine && o_combine != h_rec_join);
			else CHECK(!memcmp(was[i], (void *)t_recSites[i], 8));
		CHECK_EQ(t_count_lines(log, "battle record"), 0);
		CHECK_EQ(t_count_lines(log, "captains on"), 0);
		free(log);
		t_unmap_game();
	}
	for (int which = 0; which < 2; which++) {   // the record alone, then captains alone
		t_rec_forget();
		char rec[MAX_PATH];
		t_path(rec, sizeof rec, "lords2hd-record.txt");
		remove(rec);
		char *log = t_install_with(0, which ? "[Game]\r\nCaptains=1\r\n" : "BattleRecord=1\r\n", &on);
		if (!log) return;
		CHECK(g_evOn && g_recOn == !which && g_capOn == which);
		CHECK_EQ(t_count_lines(log, "battle record on"), !which);
		CHECK_EQ(t_count_lines(log, "captains on"), which);
		CHECK_EQ(t_count_lines(log, "not hooked"), 0);
		for (int i = 0; i < 9; i++) CHECK_EQ(*(BYTE *)t_recSites[i], 0xE9);
		CHECK(g_canMercs && o_combine == h_rec_join && o_rec_join != h_rec_join);   // behind the mercenary fix
		CHECK_EQ(*(BYTE *)0x004ab383, 0xE9); CHECK_EQ(*(BYTE *)0x004adfe6, 0xE9);
		CHECK(o_rec_battle && o_rec_calc && o_sf_battle_end && o_rec_raise && o_rec_split && o_rec_join && o_rec_remove &&
			o_rec_free && o_rec_season && o_save_read && o_rec_new);
		char *got = t_rec_read();
		if (which) CHECK(got == NULL);
		else { REQUIRE(got != NULL); CHECK(!strncmp(got, "start fmt=2 built=", 18)); }
		free(got);
		free(log);
		t_unmap_game();
		t_rec_off();
	}
}

TEST(record_hooks_all_or_none)
{
	t_rec_forget();
	if (!t_map_game()) return;
	if (!known_build()) { t_unmap_game(); return; }
	o_sf_battle_end = t_still_end; o_save_read = t_still_load;   // (the two hooked elsewhere: taken to be in)
	((BYTE *)0x00497ced)[5] ^= 0xFF;            // the last site isn't the game's
	t_write("lords2hd.ini", "[Debug]\r\nBattleRecord=1\r\n[Game]\r\nCaptains=1\r\n", 45);
	rec_install();
	CHECK(!g_recOn && !g_capOn && !g_evOn);
	for (int i = 0; i < 8; i++) CHECK(*(BYTE *)t_recSites[i] == 0x55);
	t_unmap_game();
}
