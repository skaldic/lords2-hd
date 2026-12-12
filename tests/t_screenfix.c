/* t_screenfix.c - the screen and sound fixes ([Game] ScreenSoundFixes): the won battle's fanfare (B62), typing over a
 * field's default (B79), No on "Cannot garrison castle" (B94), a castle-less county's barracks (B105), the levy slider
 * (B13) and the music after a county is taken (B293), on made-up state in fake game memory, the game's functions
 * behind the hooks played by stand-ins written from the decompilation. Our own code. Included by tests.c after
 * t_hooks.c (its install helpers). */

static char t_sfPlayed[8][16];
static int t_sfPlays, t_sfOrig, t_sfCloses, t_sfMusicShare;
static void __cdecl t_sf_play(const char *name, int kind, int x) { (void)kind, (void)x; if (t_sfPlays < 8) lstrcpynA(t_sfPlayed[t_sfPlays], name, 16); t_sfPlays++; }
static void __cdecl t_sf_battle_end(int resumed) { (void)resumed; t_sfOrig++; }
static void t_sf_start(void)
{
	g_screenFixes = TRUE;
	t_sfPlays = t_sfOrig = t_sfCloses = 0;
	t_sfMusicShare = -1;
	memset(t_sfPlayed, 0, sizeof t_sfPlayed);
	g_sfPlay = t_sf_play;
	o_sf_battle_end = t_sf_battle_end;
}
static void t_sf_end(void)   // the game's own functions back, the switch as shipped
{
	g_sfPlay = (void (__cdecl *)(const char *, int, int))0x00427990;
	g_sfMsgClose = (void (__cdecl *)(void))0x00476768;
	g_sfPercent = (int (__cdecl *)(int, int))0x00404dc1;
	g_sfMusic = (void (__cdecl *)(void))0x00499aca;
	g_screenFixes = TRUE;
	g_sfEdit.fresh = FALSE;
}
static void t_sf_battle(int a, int lordA, int b, int lordB, int winner, int me)
{
	SF_ARMY_A = a; SF_ARMY_B = b; SF_WINNER = winner; SF_ME = me;
	*(signed char *)(0x0052f0b0 + a * 0x1a4) = (signed char)lordA;
	*(signed char *)(0x0052f0b0 + b * 0x1a4) = (signed char)lordB;
}

TEST(screenfix_won_battle_plays_the_fanfare)
{
	t_sf_start();
	t_sf_battle(3, 1, 7, 2, 3, 1);              // army 3 (lord 1, this player) beat army 7
	h_sf_battle_end(0);
	CHECK_EQ(t_sfPlays, 1); CHECK(!strcmp(t_sfPlayed[0], "Ff_win.wav"));
	CHECK_EQ(t_sfOrig, 1);                      // and the game's own after it
	t_sf_start();
	t_sf_battle(3, 2, 7, 1, 7, 1);              // the winner is army B, this player's
	h_sf_battle_end(1);
	CHECK_EQ(t_sfPlays, 1); CHECK_EQ(t_sfOrig, 1);
	t_sf_start();
	t_sf_battle(3, 1, 7, 2, 7, 1);              // this player lost: only the game's own ff_lose.wav
	h_sf_battle_end(0);
	CHECK_EQ(t_sfPlays, 0); CHECK_EQ(t_sfOrig, 1);
	t_sf_start();
	t_sf_battle(3, 2, 7, 4, 3, 1);              // two other lords: nothing
	h_sf_battle_end(0);
	CHECK_EQ(t_sfPlays, 0);
	t_sf_start();
	t_sf_battle(3, 1, 7, 2, 0, 1);              // no winner named: nothing
	h_sf_battle_end(0);
	CHECK_EQ(t_sfPlays, 0);
	t_sf_start();
	g_screenFixes = FALSE;                      // switched off: the game's own (silence)
	t_sf_battle(3, 1, 7, 2, 3, 1);
	h_sf_battle_end(0);
	CHECK_EQ(t_sfPlays, 0); CHECK_EQ(t_sfOrig, 1);
	t_sf_end();
}

/* The game's FUN_00401d26 in its overwrite mode: the character over the one at the caret, the caret on */
static void __cdecl t_sf_put(BYTE c) { SF_EDIT_BUF[SF_EDIT_CARET++] = (char)c; }
static void t_sf_field(const char *text)   // a field begun with text (FUN_00402009 through h_edit_text)
{
	memset(SF_EDIT_BUF, 0, 2000);
	lstrcpyA(SF_EDIT_BUF, text);
	SF_EDIT_CARET = 0; SF_EDIT_INSERT = 0; SF_EDIT_ON = 1;
	sf_edit_begun(text, 0x10, 0xc0, 0);
}
static void t_sf_type(const char *s) { for (; *s; s++) h_sf_edit_put((BYTE)*s); }

TEST(screenfix_typing_replaces_the_default)
{
	t_sf_start();
	o_sf_edit_put = t_sf_put;
	t_sf_field("Player1");
	t_sf_type("Ed");
	CHECK(!strcmp(SF_EDIT_BUF, "Ed"));          // not "Edayer1"
	t_sf_type("mund");
	CHECK(!strcmp(SF_EDIT_BUF, "Edmund"));
	t_sf_field("Player1");                      // a longer name the same
	t_sf_type("Richard the Bold");
	CHECK(!strcmp(SF_EDIT_BUF, "Richard the Bold"));
	t_sf_field("Player1");                      // End first: the game's own editing (types over from there)
	SF_EDIT_CARET = 7;
	t_sf_type("X");
	CHECK(!strcmp(SF_EDIT_BUF, "Player1X"));
	t_sf_field("Player1");                      // Delete first (the text changed): the game's own
	memmove(SF_EDIT_BUF, SF_EDIT_BUF + 1, 7);
	t_sf_type("K");
	CHECK(!strcmp(SF_EDIT_BUF, "Kayer1"));      // (over "layer1")
	t_sf_field("Player1");                      // Insert mode: the player means to add
	SF_EDIT_INSERT = 1;
	t_sf_type("E");
	CHECK(!strcmp(SF_EDIT_BUF, "Elayer1"));     // (the stand-in only overwrites)
	t_sf_field("Player1");                      // only the first character: Home and type again overwrites
	t_sf_type("Ed");
	SF_EDIT_CARET = 0;
	t_sf_type("T");
	CHECK(!strcmp(SF_EDIT_BUF, "Td"));
	t_sf_field("Player1");                      // switched off: the game's own
	g_screenFixes = FALSE;
	t_sf_type("Ed");
	CHECK(!strcmp(SF_EDIT_BUF, "Edayer1"));
	g_screenFixes = TRUE;
	t_sf_field("");                             // an empty field: nothing to clear
	t_sf_type("Ab");
	CHECK(!strcmp(SF_EDIT_BUF, "Ab"));
	char *letter = (char *)0x0053f380;          // a diplomatic letter (the insult): the game's own editing
	lstrcpyA(letter, "Your lands are poor");
	memset(SF_EDIT_BUF, 0, 2000);
	lstrcpyA(SF_EDIT_BUF, letter);
	SF_EDIT_CARET = 0; SF_EDIT_INSERT = 0; SF_EDIT_ON = 1;
	sf_edit_begun(letter, 0xc8, 0x180, 0);
	t_sf_type("M");
	CHECK(!strcmp(SF_EDIT_BUF, "Mour lands are poor"));
	t_sf_end();
}

static void __cdecl t_sf_close(void) { t_sfCloses++; }
static void __cdecl t_sf_garrison_box(void) { t_sfOrig++; }
TEST(screenfix_no_closes_the_garrison_box)
{
	t_sf_start();
	g_sfMsgClose = t_sf_close;
	o_sf_garrison_box = t_sf_garrison_box;
	SF_HOTSPOT = 0;                             // No
	h_sf_garrison_box();
	CHECK_EQ(t_sfCloses, 1); CHECK_EQ(t_sfOrig, 1);
	SF_HOTSPOT = 1;                             // Yes: the game closes it itself (and opens the divide screen)
	h_sf_garrison_box();
	CHECK_EQ(t_sfCloses, 1); CHECK_EQ(t_sfOrig, 2);
	g_screenFixes = FALSE;
	SF_HOTSPOT = 0;
	h_sf_garrison_box();
	CHECK_EQ(t_sfCloses, 1); CHECK_EQ(t_sfOrig, 3);
	t_sf_end();
}

/* The game's FUN_0041dedb as far as its numbers: the barracks DAT_004d8a0c + kind * 4, the tax DAT_004d8a24 + kind * 4 */
static DWORD t_sfBarracks, t_sfTax;
static void __cdecl t_sf_castle_block(int county, int x, int y, int row)
{
	(void)x, (void)y, (void)row;
	BYTE kind = SF_CASTLE_KIND(county);
	t_sfBarracks = *(const DWORD *)(0x004d8a0c + kind * 4);
	t_sfTax = *(const DWORD *)(0x004d8a24 + kind * 4);
}
static void __cdecl t_sf_castle_panel(void) { t_sf_castle_block(*(int *)0x005681e0, 0, 0, 0); }
TEST(screenfix_no_castle_no_barracks)
{
	static const DWORD table[12] = { 2500, 150, 200, 200, 400, 600, 0, 50, 75, 100, 125, 150 };   // the exe's, 0x4d8a0c on
	t_sf_start();
	memcpy((void *)0x004d8a0c, table, sizeof table);
	o_sf_castle_block = t_sf_castle_block;
	SF_CASTLE_KIND(9) = 0;                      // no castle
	h_sf_castle_block(9, 0, 0, 0);
	CHECK_EQ(t_sfBarracks, 0); CHECK_EQ(t_sfTax, 0);
	CHECK_EQ(*(DWORD *)0x004d8a0c, 2500);       // the word as it was after the drawing
	SF_CASTLE_KIND(9) = 4;                      // a stone castle: as the game
	h_sf_castle_block(9, 0, 0, 0);
	CHECK_EQ(t_sfBarracks, 400); CHECK_EQ(t_sfTax, 125);
	*(DWORD *)0x004d8a1c = 1500;                // a castle size changed at run time (garrison limits): read live
	h_sf_castle_block(9, 0, 0, 0);
	CHECK_EQ(t_sfBarracks, 1500);
	SF_CASTLE_KIND(9) = 0;
	g_screenFixes = FALSE;
	h_sf_castle_block(9, 0, 0, 0);
	CHECK_EQ(t_sfBarracks, 2500);               // the game's own
	g_screenFixes = TRUE;
	o_sf_castle_panel = t_sf_castle_panel;      // the castle's own panel, its county in DAT_005681e0
	*(int *)0x005681e0 = 9;
	h_sf_castle_panel();
	CHECK_EQ(t_sfBarracks, 0); CHECK_EQ(*(DWORD *)0x004d8a0c, 2500);
	SF_CASTLE_KIND(9) = 1;
	h_sf_castle_panel();
	CHECK_EQ(t_sfBarracks, 150);
	t_sf_end();
}

/* The game's FUN_00435ebc (the decompilation, lords2_00430000.c:2796): the men 0x543fd8 and the happiness cost 0x565400
 * of the percent it settles on; t_sfLevyUsed is that percent (the game keeps it only in its parameter). */
static int t_sfLevyUsed;
static int t_sf_cost(int county, int p)
{
	int c = SF_LEVY_COST(p);
	if (p != 0) c += SF_COUNTY_COST(county);
	return c > 100 ? 100 : c < 0 ? 0 : c;
}
static void __cdecl t_sf_levy(int county, int p)
{
	int pop = *(int *)(0x0053f9d4 + county * 0x300);
	*(int *)0x00543fd8 = pop * p / 100;
	*(int *)0x00565400 = t_sf_cost(county, p);
	if (SF_HAPPY(county) < 1) { *(int *)0x00543fd8 = 0; *(int *)0x00565400 = 0; t_sfLevyUsed = 0; return; }
	while (SF_HAPPY(county) - *(int *)0x00565400 < 1) {
		p--;
		*(int *)0x00543fd8 = pop * p / 100;
		*(int *)0x00565400 = t_sf_cost(county, p);
	}
	t_sfLevyUsed = p;
}
TEST(screenfix_levy_slider_shows_what_was_taken)
{
	static const int cost[101] = { 0, 1, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 11, 13, 15, 17, 19, 21, 23,
		25, 27, 29, 31, 34, 37, 40, 44, 48, 52, 56, 60, 64, 68, 72, 75, 78, 80, 82, 84, 86, 88, 90, 91, 92, 93, 94, 95, 96, 97,
		98, 99, 100, 101, 101, 101, 101, 101, 101, 101, 101, 101, 101, 101, 101, 101, 101, 101, 101, 101, 101, 101, 101, 101,
		101, 101, 101, 101, 101, 101, 101, 101, 101, 101, 101, 101, 101, 101, 101, 101, 101, 101, 101 };   // the exe's, 0x4d8778
	t_sf_start();
	memcpy((void *)0x004d8778, cost, sizeof cost);
	o_sf_levy = t_sf_levy;
	*(int *)(0x0053f9d4 + 4 * 0x300) = 1000;    // county 4: 1000 people
	int bad = 0;
	for (int happy = -5; happy <= 100; happy += 3)
		for (int extra = -10; extra <= 10; extra += 5)
			for (int pct = 0; pct <= 100; pct += 7) {
				SF_HAPPY(4) = (signed char)happy;
				SF_COUNTY_COST(4) = extra;
				SF_LEVY_PCT = pct;
				h_sf_levy(4, pct);
				if (SF_LEVY_PCT != t_sfLevyUsed) bad++;
			}
	CHECK_EQ(bad, 0);                           // the slider is always where the game took the men from
	SF_HAPPY(4) = 60; SF_COUNTY_COST(4) = 0;    // the case in bugs.md: 80 % asked, the county allows less
	SF_LEVY_PCT = 80;
	h_sf_levy(4, 80);
	CHECK(SF_LEVY_PCT < 80); CHECK_EQ(SF_LEVY_PCT, t_sfLevyUsed);
	CHECK_EQ(*(int *)0x00543fd8, 1000 * SF_LEVY_PCT / 100);   // the men are the game's own, unchanged
	SF_LEVY_PCT = 30;                           // a call not for the slider's percent: left alone
	h_sf_levy(4, 80);
	CHECK_EQ(SF_LEVY_PCT, 30);
	g_screenFixes = FALSE;
	SF_LEVY_PCT = 80;
	h_sf_levy(4, 80);
	CHECK_EQ(SF_LEVY_PCT, 80);                  // the game's own
	t_sf_end();
}

static int __cdecl t_sf_percent(int a, int b) { return b ? a * 100 / b : 0; }   // FUN_00404dc1
static void __cdecl t_sf_music(void) { t_sfMusicShare = SF_LORD_SHARE(SF_ME); }
TEST(screenfix_music_counts_the_county_taken)
{
	t_sf_start();
	g_sfPercent = t_sf_percent;
	g_sfMusic = t_sf_music;
	SF_ME = 2; SF_COUNTIES = 50;
	SF_LORD_COUNT(2) = 4;                       // 3 counties at the recount (6 %), the one taken bumped by hand
	SF_LORD_SHARE(2) = 6;
	h_sf_music_taken();
	CHECK_EQ(t_sfMusicShare, 8);                // the music picks by 8 %: past its first step
	CHECK_EQ(SF_LORD_SHARE(2), 6);              // the stored share as the game has it
	g_screenFixes = FALSE;
	h_sf_music_taken();
	CHECK_EQ(t_sfMusicShare, 6);                // the game's own
	g_screenFixes = TRUE;
	SF_ME = 0;                                  // (no player: the game's own call)
	h_sf_music_taken();
	t_sf_end();
}

TEST(hooks_screen_fixes_go_in)   // all six sites hold the game's code; on by default
{
	BOOL on;
	char *log = t_install(0, &on);
	if (!log) return;
	CHECK_EQ(t_count_lines(log, "screen and sound fixes on (fanfare 1, typing 1, garrison box 1, barracks 1, levy 1, music 1)"), 1);
	CHECK_EQ(*(BYTE *)SF_MUSIC_CALL, 0xE8);
	CHECK_EQ(*(DWORD *)(SF_MUSIC_CALL + 1) + SF_MUSIC_CALL + 5, (DWORD)h_sf_music_taken);
	CHECK(o_sf_battle_end && o_sf_edit_put && o_sf_garrison_box && o_sf_castle_block && o_sf_castle_panel && o_sf_levy);
	CHECK_EQ(t_count_lines(log, "screen fixes: fields begun seen"), 1);   // 4:3: through its own hook
	CHECK(o_sf_edit_begin != NULL);
	free(log);
	t_unmap_game();
	log = t_install(1, &on);                    // widescreen: through the letters' hook
	if (!log) return;
	if (on) { CHECK_EQ(t_count_lines(log, "screen fixes: fields begun seen by the letters' hook"), 1); CHECK(o_sf_edit_begin == NULL); }
	free(log);
	t_unmap_game();
}
