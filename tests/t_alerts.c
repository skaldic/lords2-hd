/* t_alerts.c - the campaign alerts (F10 Alerts tab: go there, message history, enemy and food warnings, the invasion
 * tip fix, auto-pause) on made-up letters, counties, cells and armies in fake game memory. Our own code. Included by
 * tests.c. Nothing here changes a game rule: the alerts only read what the map already shows.
 *
 * Letter ring: 50 entries of 0x18 bytes at 0x568480 (+8 the message id), read index 0x553ec4, write index 0x543fd0;
 * the letter shown 0x53e910, its countdown 0x57c954. Counties: records of 0x300, owner 0x53f9b5, food 0x53fb28..
 * Cells: 0x522f90 + i * 8 (byte 2 bit 0x20 explored, byte 5 the first object, byte 7 the county). Objects: records of
 * 0x1a4 at 0x52f0b0 (+0 owner, +8 type: 1 an army), chained at 0x52f0b4. */

#define TA_STR_EQ(a, b) do { const char *t_s = (a); if (!t_s || strcmp(t_s, (b))) { char t_m[256]; snprintf(t_m, sizeof t_m, "%s == \"%s\" (got \"%s\")", #a, (b), t_s ? t_s : "(null)"); t_fail(__FILE__, __LINE__, t_m); } } while (0)
#define TA_I(addr) (*(int *)(addr))
#define TA_CELL(r, q) ((BYTE *)0x00522f90 + ((r) * 64 + (q)) * 8)
#define TA_OBJ(o) ((BYTE *)0x0052f0b0 + (o) * 0x1a4)

static void ta_reset(void)   // the alerts' own state forgotten, all off; a campaign on the county map
{
	g_alGoTo = g_alHist = g_alEnemy = g_alFood = g_alPause = g_alTipFix = FALSE;
	g_alYS = -1; g_alMe = 0;
	al_reset(NULL);
	TA_I(0x0052af94) = 3;          // the campaign
	TA_I(0x0057c8fc) = 0;          // the county map, not a battle
	TA_I(0x0057c8cc) = 1;          // you are lord 1
	TA_I(0x0056d5dc) = 3;          // three counties
	TA_I(0x00553edc) = 1268; TA_I(0x0057c934) = 2; TA_I(0x00553240) = 5;   // summer 1268, five seasons played
}

/* A made-up L2.eng: 8 bytes of header, three-byte offsets at 8 + group * 4, NUL-separated strings. */
static int ta_eng(BYTE *f, int size)
{
	memset(f, 0, size);
	int p = 8 + 101 * 4;
	#define TA_GROUP(g) (f[8 + (g) * 4] = (BYTE)p, f[9 + (g) * 4] = (BYTE)(p >> 8), f[10 + (g) * 4] = (BYTE)(p >> 16))
	#define TA_STR(s) (memcpy(f + p, s, sizeof s), p += (int)sizeof s)
	TA_GROUP(5);   TA_STR("Low Morale"); TA_STR("\x01The people of this county#are unhappy.");
	TA_GROUP(6);   TA_STR("FREE"); TA_STR("Your county has been taken by the enemy! You must win it back.");
	TA_GROUP(7);   TA_STR("Invasion of"); TA_STR("An army marches in.");
	TA_GROUP(100); TA_STR("Kent"); TA_STR("Essex"); TA_STR("Sussex"); TA_STR("Surrey");
	#undef TA_GROUP
	#undef TA_STR
	return p;
}

TEST(alerts_eng_reads_strings_of_a_group)
{
	static BYTE f[2048];
	int n = ta_eng(f, sizeof f);
	char s[64];
	TA_STR_EQ(al_eng(s, sizeof s, f, n, 5, 0), "Low Morale");
	TA_STR_EQ(al_eng(s, sizeof s, f, n, 5, 1), "The people of this county are unhappy.");   // control codes skipped, # a space
	TA_STR_EQ(al_eng(s, sizeof s, f, n, 100, 2), "Sussex");
	TA_STR_EQ(al_eng(s, 5, f, n, 100, 1), "Esse");                                       // cut to the buffer
	CHECK(al_eng(s, sizeof s, f, n, 50, 0) == NULL && !s[0]);                             // a group with no strings
	CHECK(al_eng(s, sizeof s, f, n, 5000, 0) == NULL);                                    // off the file
	CHECK(al_eng(s, sizeof s, NULL, 0, 5, 0) == NULL);
}

TEST(alerts_letter_county_only_where_the_scroll_names_one)
{
	for (int kind = 0; kind < 20; kind++) {
		BOOL names = kind == 0 || kind == 1 || kind == 2 || kind == 3 || kind == 13 || kind == 15 || kind == 16 || kind == 18;
		CHECK_EQ(al_letter_county(0x92, kind, 2, 0, 3), names ? 2 : 0);
	}
	CHECK_EQ(al_letter_county(0x92, 3, 0, 0, 3), 0);      // no county byte
	CHECK_EQ(al_letter_county(0x92, 3, 4, 0, 3), 0);      // past the counties
	CHECK_EQ(al_letter_county(0xd3, 5, 0, 3, 3), 3);      // the invasion tip: the county your army crossed into
	CHECK_EQ(al_letter_county(0xd3, 5, 0, 0, 3), 0);
	CHECK(al_letter_important(0xaa) && al_letter_important(0x73) && al_letter_important(0x98));
	CHECK(!al_letter_important(0x92) && !al_letter_important(0xd3));
}

TEST(alerts_letter_text_headline_and_county)
{
	static BYTE f[2048];
	int n = ta_eng(f, sizeof f);
	char s[AL_TEXT];
	TA_I(0x0053f034) = 0;                                  // the first map's names (group 100, 20 a map)
	al_letter_text(s, sizeof s, f, n, 5, 2);
	TA_STR_EQ(s, "Low Morale - Sussex");
	al_letter_text(s, sizeof s, f, n, 7, 1);               // "Invasion of" takes the name
	TA_STR_EQ(s, "Invasion of Essex");
	al_letter_text(s, sizeof s, f, n, 6, 0);               // FREE: the text's first sentence
	TA_STR_EQ(s, "Your county has been taken by the enemy!");
	al_letter_text(s, sizeof s, f, n, 5, 0);
	TA_STR_EQ(s, "Low Morale");
}

TEST(alerts_food_seasons_first_food_to_run_out)
{
	CHECK_EQ(al_food_seasons(1000, 500, 100, 100), 5);     // cattle first
	CHECK_EQ(al_food_seasons(150, 500, 100, 0), 1);        // no cattle eaten: grain only
	CHECK_EQ(al_food_seasons(50, 0, 100, 0), 0);           // not even this season
	CHECK_EQ(al_food_seasons(-5, 900, 10, 0), 0);
	CHECK_EQ(al_food_seasons(900, 900, 0, 0), -1);         // eats nothing
}

TEST(alerts_history_keeps_the_last_12)
{
	ta_reset();
	char s[32];
	CHECK_EQ(AL_HIST, 12);                                 // (the lines the history scroll holds)
	for (int i = 0; i < 30; i++) { snprintf(s, sizeof s, "letter %d", i); al_push(AL_LETTER, 0, 0, FALSE, s, FALSE); }
	CHECK_EQ(g_alHN, AL_HIST);
	TA_STR_EQ(g_alH[0].text, "letter 18");                 // oldest first, the first 18 gone
	TA_STR_EQ(g_alH[AL_HIST - 1].text, "letter 29");
	CHECK_EQ(g_alH[0].year, 1268); CHECK_EQ(g_alH[0].season, 2);
	CHECK(!g_alBanner.text[0]);                            // letters: no banner
	al_reset(NULL);
	CHECK_EQ(g_alHN, 0);
}

TEST(alerts_frame_takes_letters_from_the_ring)
{
	ta_reset();
	g_alHist = TRUE;
	TA_I(0x00553ec4) = 4;
	alerts_frame();                                        // first look: the read index noted, nothing taken
	CHECK_EQ(g_alHN, 0);
	TA_I(0x00553ec4) = 5; TA_I(0x0053e910) = 0x92; TA_I(0x005440a4) = 3; TA_I(0x0055ce54) = 2; TA_I(0x0057c954) = 2000;
	alerts_frame();
	REQUIRE(g_alHN == 1);
	CHECK_EQ(g_alH[0].county, 2);
	CHECK_EQ(g_alH[0].what, AL_LETTER);
	alerts_frame();                                        // the same letter: not again
	CHECK_EQ(g_alHN, 1);
	TA_I(0x00553ec4) = 6; TA_I(0x0053e910) = 200; TA_I(0x005440a4) = 7;   // a tutorial tip ("Game Objectives"): not kept
	alerts_frame();
	CHECK_EQ(g_alHN, 1);
	TA_I(0x00553ec4) = 7; TA_I(0x0053e910) = 0xd3; TA_I(0x005440a4) = 5; g_alCrossed = 3;   // the invasion tip: kept, with its county
	alerts_frame();
	REQUIRE(g_alHN == 2);
	CHECK_EQ(g_alH[1].county, 3);
	g_alHN = 1;
	TA_I(0x00553ec4) = 8; TA_I(0x0057c954) = 1500;         // not its first frame: not taken
	alerts_frame();
	CHECK_EQ(g_alHN, 1);
	TA_I(0x00553240) = 4;                                  // an earlier season: a load, the history cleared
	alerts_frame();
	CHECK_EQ(g_alHN, 0);
	g_alHN = 3; TA_I(0x0052af94) = 0;                      // left the campaign: cleared
	alerts_frame();
	CHECK_EQ(g_alHN, 0);
}

/* Counties 1 (yours), 2 and 3 side by side on row 0: 1 borders 2, 3 borders only 2. */
static void ta_map(void)
{
	for (int q = 0; q < 64; q++) TA_CELL(0, q)[7] = q < 10 ? 1 : q < 20 ? 2 : 3;
	((BYTE *)0x0053f9b5)[1 * 0x300] = 1;
	((BYTE *)0x0053f9b5)[2 * 0x300] = 2;
	((BYTE *)0x0053f9b5)[3 * 0x300] = 2;
}
static void ta_army(int o, int owner, int r, int q)   // an army alone on a cell
{
	TA_OBJ(o)[0] = (BYTE)owner; TA_OBJ(o)[8] = 1;
	*(short *)(0x0052f0b4 + o * 0x1a4) = 0;
	TA_CELL(r, q)[5] = (BYTE)o;
}
TEST(alerts_enemy_army_next_to_your_counties)
{
	ta_reset();
	g_alEnemy = TRUE;
	ta_map();
	ta_army(5, 2, 0, 15);                                  // lord 2's army in county 2, next to yours
	al_enemy_scan();                                       // the first look: what is there already is not news
	CHECK_EQ(g_alHN, 0);
	ta_army(6, 3, 0, 25);                                  // in county 3: not next to yours
	al_enemy_scan();
	CHECK_EQ(g_alHN, 0);
	TA_CELL(0, 25)[5] = 0; ta_army(6, 3, 0, 5);            // lord 3's army walks into your county 1
	al_enemy_scan();
	REQUIRE(g_alHN == 1);
	CHECK_EQ(g_alH[0].county, 1);
	CHECK_EQ(g_alH[0].rec, 5 * 8);
	CHECK_EQ(g_alH[0].what, AL_ENEMY);
	CHECK(g_alBanner.text[0] && g_alBanner.important);
	CHECK(strstr(g_alH[0].text, "your county") != NULL);
	al_enemy_scan();                                       // still there: once
	CHECK_EQ(g_alHN, 1);
	ta_army(7, 1, 0, 12);                                  // your own army: never
	al_enemy_scan();
	CHECK_EQ(g_alHN, 1);
}
TEST(alerts_enemy_army_not_your_ally_nor_in_the_fog)
{
	ta_reset();
	g_alEnemy = TRUE;
	ta_map();
	al_enemy_scan();                                       // (seeded with nothing there)
	((BYTE *)0x0057bf81)[1 * 0x160] = 2;                   // lord 2 is your ally
	ta_army(5, 2, 0, 15);
	al_enemy_scan();
	CHECK_EQ(g_alHN, 0);
	TA_I(0x0053f264) = 1;                                  // fog of war, and the cell unexplored
	ta_army(6, 3, 0, 16);
	al_enemy_scan();
	CHECK_EQ(g_alHN, 0);
	TA_CELL(0, 16)[2] |= 0x20;                             // explored: shown, and warned
	al_enemy_scan();
	CHECK_EQ(g_alHN, 1);
	CHECK(strstr(g_alH[0].text, "next to your lands") != NULL);
	TA_OBJ(6)[8] = 2;                                      // (not an army)
	TA_CELL(0, 16)[5] = 0; ta_army(8, 3, 0, 17); TA_CELL(0, 17)[2] |= 0x20; TA_OBJ(8)[8] = 2;
	al_enemy_scan();
	CHECK_EQ(g_alHN, 1);
	g_alEnemy = FALSE;                                     // switched off: no warnings
	TA_OBJ(8)[8] = 1;
	al_enemy_scan();
	CHECK_EQ(g_alHN, 1);
}

TEST(army_reports_tell_more_each_season)
{
	BOOL was = g_armyReports;
	ta_reset();
	MP_SESSION = 0; g_armyReports = TRUE;
	ta_map();
	ta_army(5, 2, 0, 15); TA_OBJ(5)[0x10] = 2;             // in lord 2's own county: nobody there tells you
	ta_army(6, 3, 0, 5);  TA_OBJ(6)[0x10] = 1;             // in yours
	ta_army(7, 1, 0, 6);  TA_OBJ(7)[0x10] = 1;             // your own army
	rep_scan();
	CHECK_EQ(rep_stage(5), -1); CHECK_EQ(rep_stage(6), 0); CHECK_EQ(rep_stage(7), -1);
	TA_I(0x00553240) = 6; rep_scan(); CHECK_EQ(rep_stage(6), 1);
	TA_I(0x00553240) = 9; rep_scan(); CHECK_EQ(rep_stage(6), REP_FULL);
	TA_OBJ(6)[0x10] = 2; rep_scan(); CHECK_EQ(rep_stage(6), -1);   // left
	TA_OBJ(6)[0x10] = 1; rep_scan(); CHECK_EQ(rep_stage(6), 0);    // and back: counted anew
	TA_I(0x00553240) = 7; rep_scan(); CHECK_EQ(rep_stage(6), 0);   // an earlier season (a load)
	g_armyReports = FALSE; CHECK_EQ(rep_stage(6), -1);
	g_armyReports = TRUE; MP_SESSION = 1; CHECK_EQ(rep_stage(6), -1);   // never in multiplayer
	MP_SESSION = 0;
	TA_OBJ(5)[0x10] = TA_OBJ(6)[0x10] = TA_OBJ(7)[0x10] = 0;
	al_reset(NULL); g_armyReports = was;
	CHECK_EQ(rep_round(7), 7); CHECK_EQ(rep_round(34), 30); CHECK_EQ(rep_round(97), 100); CHECK_EQ(rep_round(326), 350);
	char s[96];
	rep_head(s, sizeof s, 0, 326); TA_STR_EQ(s, "They saw about 350 men.");
	rep_head(s, sizeof s, 1, 30);  TA_STR_EQ(s, "They saw fewer than 50 men:");
	rep_head(s, sizeof s, 2, 326); TA_STR_EQ(s, "They saw about 350 men. A rough count:");
	rep_head(s, sizeof s, 3, 326); TA_STR_EQ(s, "They have counted 326 men:");
}
TEST(alerts_food_warning_for_your_counties_only)
{
	ta_reset();
	g_alFood = TRUE;
	ta_map();
	TA_I(0x0053fb30 + 1 * 0x300) = 150; TA_I(0x0053fb28 + 1 * 0x300) = 100;   // yours: one season of grain
	TA_I(0x0053fb30 + 2 * 0x300) = 0;   TA_I(0x0053fb28 + 2 * 0x300) = 100;   // lord 2's: none, not yours
	al_food_check();
	REQUIRE(g_alHN == 1);
	CHECK_EQ(g_alH[0].county, 1);
	CHECK_EQ(g_alH[0].what, AL_FOOD);
	CHECK(strstr(g_alH[0].text, "1 season") != NULL);
	TA_I(0x0053fb30 + 1 * 0x300) = 250;                                       // two seasons: no warning
	al_food_check();
	CHECK_EQ(g_alHN, 1);
}

static int ta_tip_calls;
static void __cdecl ta_tip_update(void) { ta_tip_calls++; TA_I(0x00553210) = 0; }   // the ladder's last arm: cleared
TEST(alerts_invasion_tip_asked_again_until_shown)
{
	ta_reset();
	tip_update_t was = o_tip_update;
	o_tip_update = ta_tip_update;
	TA_I(0x00553210) = 1;                                  // your army crossed; the tip refused (another one up)
	h_tip_update();
	CHECK_EQ(TA_I(0x00553210), 0);                         // the fix off: lost, as in the game (B101)
	g_alTipFix = TRUE;
	TA_I(0x00553210) = 1;
	h_tip_update();
	CHECK_EQ(TA_I(0x00553210), 1);                         // kept for the next time
	((BYTE *)0x004f0298)[0xd3] = 1;                        // shown now
	h_tip_update();
	CHECK_EQ(TA_I(0x00553210), 0);
	CHECK_EQ(ta_tip_calls, 3);
	o_tip_update = was;
}

TEST(alerts_auto_pause_single_player_on_important_letters)
{
	ta_reset();
	TA_I(0x00553ec4) = 0; TA_I(0x00543fd0) = 1;
	*(int *)(0x00568480 + 0 * 0x18 + 8) = 0xaa;            // an invasion letter waits in the ring
	CHECK(!alerts_hold_steps());                           // off
	g_alPause = TRUE;
	CHECK(alerts_hold_steps());
	TA_I(0x00553030) = 1;                                  // multiplayer: never
	CHECK(!alerts_hold_steps());
	TA_I(0x00553030) = 0;
	TA_I(0x0057c8fc) = 2;                                  // a battle: not here
	CHECK(!alerts_hold_steps());
	TA_I(0x0057c8fc) = 0;
	*(int *)(0x00568480 + 8) = 0x92;                       // only an unhappy county: no
	CHECK(!alerts_hold_steps());
	TA_I(0x0053e910) = 0x73;                               // a county lost, on screen
	CHECK(alerts_hold_steps());
	TA_I(0x0053e910) = 0;
	al_push(AL_ENEMY, 1, 0, TRUE, "Enemy army", TRUE);     // an enemy army's banner, until it is answered
	CHECK(alerts_hold_steps());
	al_banner_off();
	CHECK(!alerts_hold_steps());
}

TEST(alerts_history_is_a_page_of_the_settings_scroll)
{
	ta_reset();
	Surface *back = g_back; g_back = NULL;                 // (the scroll isn't drawn: no game to draw it)
	g_menuOpen = FALSE; g_menuHist = FALSE; g_menuMods = g_menuBattle = FALSE;
	al_push(AL_LETTER, 0, 0, FALSE, "a letter", FALSE);
	CHECK(!alerts_key(WM_KEYDOWN, 'H'));                   // history off: H is the game's
	g_alHist = TRUE;
	CHECK(alerts_key(WM_KEYDOWN, 'H'));                    // H opens it: the F10 scroll, showing the history
	CHECK(g_menuOpen && g_menuHist && AL_HIST_OPEN);
	CHECK(alerts_key(WM_CHAR, 'h'));                       // its character taken too
	CHECK(!alerts_key(WM_KEYDOWN, 'H'));                   // while it is up the keys are the menu's
	CHECK(menu_key('H'));                                  // H closes it
	CHECK(!g_menuOpen && !g_menuHist);
	CHECK(alerts_key(WM_KEYDOWN, 'H'));
	CHECK(alerts_key(WM_CHAR, 'h'));
	CHECK(menu_key(VK_ESCAPE));                            // and Esc
	CHECK(!g_menuOpen && !g_menuHist);
	CHECK(alerts_key(WM_KEYDOWN, 'H'));
	CHECK(alerts_key(WM_CHAR, 'h'));
	CHECK(menu_key(VK_F10));                               // F10 from it: the settings
	CHECK(g_menuOpen && !g_menuHist);
	CHECK(menu_key(VK_F10));
	CHECK(!g_menuOpen);
	CHECK(!alerts_key(WM_KEYDOWN, 'G'));                   // go there off
	TA_I(0x0057c8fc) = 2;                                  // in a battle: nothing
	CHECK(!alerts_key(WM_KEYDOWN, 'H'));
	g_back = back;
}

TEST(alerts_history_click_goes_there_or_closes)
{
	ta_reset();
	Surface *back = g_back; g_back = NULL;
	g_menuOpen = FALSE; g_menuHist = FALSE; g_menuMods = g_menuBattle = FALSE;
	g_alHist = g_alGoTo = TRUE;
	al_push(AL_LETTER, 2, 0, FALSE, "Low Morale - Essex", FALSE);
	al_hist_toggle();
	REQUIRE(AL_HIST_OPEN);
	g_msDrawn = 1;                                         // as drawn: one line, the scroll's box
	g_alHistRows = 1; g_alRowOf[0] = 0;
	SetRect(&g_alRowRect[0], 16, 60, 432, 75);
	SetRect(&g_menuBox, 0, 0, 448, 288);
	menu_click(-1, -1, 200, 150);                          // on the scroll, not on a line: stays
	CHECK(AL_HIST_OPEN);
	menu_click(-1, -1, 200, 66);                           // on the line: closed (and the map sent to county 2)
	CHECK(!g_menuOpen && !g_menuHist);
	al_hist_toggle();
	menu_click(-1, -1, 600, 400);                          // outside: closed
	CHECK(!g_menuOpen && !g_menuHist);
	g_msDrawn = 0;
	g_back = back;
}

TEST(alerts_tabs_on_two_lines)   // F10's six tabs don't fit the scroll's line: two lines, as even as can be
{
	int six[6] = { 50, 85, 105, 45, 90, 45 };   // Display, Performance, Quality of life, System, Experimental, Alerts (about)
	CHECK_EQ(menu_tab_split(six, 6, 8), 3);    // 240 + 16 against 180 + 16
	int even[4] = { 40, 40, 40, 40 };
	CHECK_EQ(menu_tab_split(even, 4, 8), 2);
	int lop[3] = { 200, 10, 10 };              // one wide tab: alone on the first line
	CHECK_EQ(menu_tab_split(lop, 3, 8), 1);
	int two[2] = { 10, 300 };
	CHECK_EQ(menu_tab_split(two, 2, 8), 1);
}
