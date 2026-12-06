/* t_county.c - the county map's information views (co_*: [Display] CountyOverlay, CountyHover, CountyLedger) on made-up
 * counties in fake game memory. Our own code. Included by tests.c (after t_settings.c: its helpers).
 *
 * County record C(c, off) = 0x53f9b0 + c * 0x300 (CO_CTY): +5 owner, +0x0c happiness, +0x24 people, +0x70 the town's
 * cell record, +0x178 grain eaten this season, +0x22c the season's change in it, +0x1bc garrison army, +0x1c0 castle, +0x1ff..+0x203 fields, +0x224 grain,
 * +0x250 herd. The local player: 0x57c8cc. The views only read these: the tests check what they show and that other
 * lords' counties never show. */

#define CO_B(c, off) (*(BYTE *)CO_CTY(c, off))
#define CO_I(c, off) (*(int *)CO_CTY(c, off))

static void t_co_county(int c, int owner, int people, int happy, int grain, int eat, int herd)
{
	memset((void *)CO_CTY(c, 0), 0, 0x300);
	CO_B(c, 5) = (BYTE)owner; CO_I(c, 0x24) = people; *(signed char *)CO_CTY(c, 0x0c) = (signed char)happy;
	CO_I(c, 0x224) = grain; CO_I(c, 0x178) = eat; CO_I(c, 0x250) = herd;
	CO_I(c, 0x70) = 0x100 + c * 8;   // its town's cell record
}
static int t_co_centred;
static int __cdecl t_co_centre(int rec) { t_co_centred = rec; return 1; }
/* Five counties: 1, 2, 4 the local player's (2), 3 the computer's (3), 5 nobody's. */
static void t_co_setup(void)
{
	t_shipped_settings();
	*(int *)0x0056d5dc = 5;              // counties
	*(int *)0x0057c8cc = 2;              // the local player
	t_co_county(1, 2, 800, 60, 1000, 250, 40);
	t_co_county(2, 2, 2400, 20, 0, 0, 10);
	t_co_county(3, 3, 1500, 90, 9000, 300, 80);
	t_co_county(4, 2, 300, 80, 500, 0, 120);
	t_co_county(5, 0, 100, 50, 0, 0, 0);
	CO_B(1, 0x1c0) = 2; CO_I(1, 0x1bc) = 7;              // county 1: a castle, army 7 (yours, 150 men) in it
	*(signed char *)(0x0052f0b0 + 7 * 0x1a4) = 2; *(int *)(0x0052f218 + 7 * 0x1a4) = 150;
	CO_B(4, 0x1c0) = 1; CO_I(4, 0x1bc) = 9;              // county 4: a castle held by army 9, another lord's
	*(signed char *)(0x0052f0b0 + 9 * 0x1a4) = 3; *(int *)(0x0052f218 + 9 * 0x1a4) = 400;
	CO_B(1, 0x1ff) = 1; CO_B(1, 0x200) = 2; CO_B(1, 0x201) = 3; CO_B(1, 0x203) = 4;
	*(int *)0x0052af94 = 3; *(int *)0x0057c8fc = 0; *(BYTE *)0x004eac50 = 0; *(int *)0x0057cb18 = 0; *(int *)0x0053e910 = 0;
	*(int *)0x005aeb78 = 0;
	g_mapSticky = TRUE; g_menuOpen = FALSE;
	g_coFindText = NULL;                 // (names: "County n")
	g_coNameKey = -1; memset(g_coName, 0, sizeof g_coName);
	g_coCentre = t_co_centre; t_co_centred = 0;
	g_coLedgerUp = FALSE; g_coEatUp = g_coEatRUp = FALSE; g_coSort = 1; g_coSortDesc = 1;
	g_off = 0; g_showX = 0;
}
static void t_co_done(void)
{
	g_coView = 0; g_coHover = g_coKeys = FALSE; g_coLedgerUp = FALSE; g_czPass = FALSE; g_coCzCur = -1;
	g_coFindText = (void (__cdecl *)(int, int))0x004018d7; g_coCentre = (int (__cdecl *)(int))0x0043278b;
	t_shipped_settings();
}

TEST(county_views_off_as_shipped)
{
	t_co_setup();
	CHECK_EQ(g_coView, 0); CHECK(!g_coHover); CHECK(!g_coKeys);
	CHECK(!co_key(WM_KEYDOWN, 'L')); CHECK(!g_coLedgerUp);   // the keys are the game's while off
	CHECK(!co_key(WM_KEYDOWN, 'O')); CHECK_EQ(g_coView, 0);
	CHECK(!co_key(WM_CHAR, 'l'));
	CHECK(!co_mouse(WM_LBUTTONDOWN, 100, 200));
	t_co_done();
}

TEST(county_views_food_seasons)
{
	CHECK_EQ(co_food_seasons(0, 0, 0), 0);        // nothing in store
	CHECK_EQ(co_food_seasons(0, 300, -300), 0);
	CHECK_EQ(co_food_seasons(500, 0, 0), -1);     // none eaten: they live on the herd
	CHECK_EQ(co_food_seasons(1000, 250, -250), 4);
	CHECK_EQ(co_food_seasons(1000, 300, -300), 3);   // whole seasons only
	CHECK_EQ(co_food_seasons(300, 300, -300), 1);
	CHECK_EQ(co_food_seasons(100, 300, -100), 0); // less than a season's eating: gone this season
	CHECK_EQ(co_food_seasons(1000000, 1, -1), 99);
	// The side panel's change loses more than they eat (the sowing season): this season with it, then what they eat
	CHECK_EQ(co_food_seasons(3838, 127, -183), 29);   // (Munster, winter 1277: 3655 left after it, 28 more)
	CHECK_EQ(co_food_seasons(300, 250, -400), 0);     // gone within this season
	CHECK_EQ(co_food_seasons(400, 250, -400), 1);
	CHECK_EQ(co_food_seasons(1000, 250, 600), 4);     // a harvest coming in: what they eat
}

TEST(county_views_read_your_own_counties_only)
{
	t_co_setup();
	CHECK(co_own(1)); CHECK(co_own(2)); CHECK(!co_own(3)); CHECK(co_own(4)); CHECK(!co_own(5));
	CHECK(!co_own(0)); CHECK(!co_own(6));      // past the map's counties
	*(int *)0x0057c8cc = 0;                    // no local lord: nobody's counties are not "yours"
	CHECK(!co_own(5)); CHECK(!co_own(1));
	*(int *)0x0057c8cc = 2;
	co_row r;
	co_read(1, &r);
	CHECK_EQ(r.people, 800); CHECK_EQ(r.happy, 60); CHECK_EQ(r.grain, 1000); CHECK_EQ(r.food, 4); CHECK_EQ(r.herd, 40);
	CHECK_EQ(r.fallow, 1); CHECK_EQ(r.cattle, 2); CHECK_EQ(r.wheat, 3); CHECK_EQ(r.barren, 4); CHECK_EQ(r.fields, 10);
	CHECK_EQ(r.garrison, 150);
	CHECK(!strcmp(r.name, "County 1"));
	CO_I(1, 0x22c) = -400;                     // the side panel's change loses more than they eat (sowing): once
	co_read(1, &r); CHECK_EQ(r.net, -400); CHECK_EQ(r.food, 3);   // 1000: this season with it, 600 left, 2 more
	CO_I(1, 0x22c) = 600;                      // a harvest: what they eat counts
	co_read(1, &r); CHECK_EQ(r.food, 4);
	CO_I(1, 0x22c) = 0;
	co_read(2, &r); CHECK_EQ(r.garrison, -1);  // no castle
	co_read(4, &r); CHECK_EQ(r.garrison, 0);   // the army in its castle isn't yours: none of its men counted
	co_row rows[64];
	MP_SESSION = 1;                            // multiplayer: the same, your counties only
	int n = co_ledger_list(rows);
	CHECK_EQ(n, 3);
	for (int i = 0; i < n; i++) CHECK(rows[i].c != 3 && rows[i].c != 5);
	MP_SESSION = 0;
	t_co_done();
}

static void __cdecl t_co_find(int group, int index)   // the game's FUN_004018d7: the text's place in 0x5c9270
{
	*(BYTE **)0x005c9270 = (BYTE *)(group == 100 && index == 1 * 0x14 + 1 ? 0x005918a0 : 0x005918b0);
}
TEST(county_views_names_from_the_game_text)
{
	t_co_setup();
	*(int *)0x0053f034 = 1;                    // the map: its names are group 100's texts 20 on
	memcpy((void *)0x005918a0, "Kent\x02xx", 7);   // (a control byte ends a text)
	memcpy((void *)0x005918b0, "Sussex", 7);
	*(DWORD *)0x005c9270 = 0x12345678;
	g_coFindText = t_co_find;
	co_names();
	CHECK(!strcmp(g_coName[1], "Kent")); CHECK(!strcmp(g_coName[2], "Sussex"));
	CHECK_EQ(*(DWORD *)0x005c9270, 0x12345678);   // the game's text pointer as it was
	co_row r; co_read(1, &r); CHECK(!strcmp(r.name, "Kent"));
	g_coFindText = NULL;
	co_names();                                // (looked up again only after two seconds)
	CHECK(!strcmp(g_coName[1], "Kent"));
	// The ledger alone (no overlay, no hover) still has the names; all off: the game's text is never looked up.
	g_coFindText = t_co_find; g_coNameKey = -1; memset(g_coName, 0, sizeof g_coName);
	co_redraw_begin(); co_redraw_end();
	CHECK_EQ(g_coName[1][0], 0);               // views off, the ledger shut: nothing read
	g_coLedgerUp = TRUE;
	co_redraw_begin(); co_redraw_end();
	CHECK(!strcmp(g_coName[1], "Kent"));
	g_coLedgerUp = FALSE;
	t_co_done();
}

TEST(county_views_overlay_bands)
{
	co_row r = { 0 };
	r.happy = 24; CHECK_EQ(co_band(1, &r), 0);   // the game's revolt line
	r.happy = 25; CHECK_EQ(co_band(1, &r), 1);
	r.happy = 50; CHECK_EQ(co_band(1, &r), 1);
	r.happy = 51; CHECK_EQ(co_band(1, &r), 2);
	r.happy = 76; CHECK_EQ(co_band(1, &r), 3);
	r.food = -1; CHECK_EQ(co_band(2, &r), 5);
	r.food = 0; CHECK_EQ(co_band(2, &r), 0);
	r.food = 2; CHECK_EQ(co_band(2, &r), 2);
	r.food = 4; CHECK_EQ(co_band(2, &r), 3);
	r.food = 5; CHECK_EQ(co_band(2, &r), 4);
	r.people = 249; CHECK_EQ(co_band(3, &r), 0);
	r.people = 2000; CHECK_EQ(co_band(3, &r), 4);
	r.garrison = -1; CHECK_EQ(co_band(4, &r), 5);
	CHECK_EQ(kCoBandRgb[4][5], 0);               // no castle: not tinted
	r.garrison = 0; CHECK_EQ(co_band(4, &r), 0);
	r.garrison = 400; CHECK_EQ(co_band(4, &r), 4);
	CHECK_EQ(co_band(0, &r), -1);
	for (int v = 1; v < CO_VIEWS; v++)
		for (int b = 0; b < kCoBands[v]; b++) CHECK(kCoBandName[v][b] != NULL);
}

TEST(county_views_map_of_counties_zoomed_out)
{
	t_co_setup();
	g_coView = 1;
	co_cz_begin(1, 200, 120);
	REQUIRE(g_coCz[1].ok && g_coCzCur == 1);
	g_czPass = TRUE;
	*(BYTE *)0x0057d384 = 1;                   // a cell of your county 1 drawn at game 50, 40
	co_cell(50, 40);
	*(BYTE *)0x0057d384 = 3;                   // and one of the computer's beside it
	co_cell(110, 40);
	g_czPass = FALSE;
	const BYTE *m = g_coCz[1].m;
	// the diamond's top row: 2 pixels at its middle (x 50 + 28, 29), field row 40 - 24 = 16; its widest rows 58
	CHECK_EQ(m[16 * 200 + 78], 1); CHECK_EQ(m[16 * 200 + 79], 1);
	CHECK_EQ(m[16 * 200 + 77], 0); CHECK_EQ(m[16 * 200 + 80], 0);
	CHECK_EQ(m[(16 + 14) * 200 + 50], 1); CHECK_EQ(m[(16 + 14) * 200 + 107], 1); CHECK_EQ(m[(16 + 14) * 200 + 108], 0);
	CHECK_EQ(m[(16 + 15) * 200 + 49], 0);
	for (int i = 0; i < 200 * 120; i++) if (m[i] == 3) { CHECK(!"another lord's county in the map"); break; }
	// the picture: the zoomed-out field starts at row 48, one game pixel a picture pixel
	CHECK_EQ(co_county_px(78, 48 + 16, 0, 1), 1);
	CHECK_EQ(co_county_px(140, 48 + 16, 0, 1), 0);
	CHECK_EQ(co_county_px(78, 10, 0, 1), 0);   // the top bar
	CHECK_EQ(co_county_px(78, 48 + 16, 0, -2), 0);
	g_coView = 0;                              // all off: no map filled
	co_cz_begin(1, 200, 120);
	CHECK(!g_coCz[1].ok); CHECK_EQ(g_coCzCur, -1);
	t_co_done();
}

TEST(county_views_ledger_sorts_and_goes_to_a_county)
{
	t_co_setup();
	g_coKeys = TRUE;
	CHECK(co_key(WM_KEYDOWN, 'L')); CHECK(g_coLedgerUp);
	CHECK(co_key(WM_CHAR, 'l'));               // its character isn't typed into anything
	co_row rows[64];
	int n = co_ledger_list(rows);              // by people, the most first
	REQUIRE(n == 3);
	CHECK_EQ(rows[0].c, 2); CHECK_EQ(rows[1].c, 1); CHECK_EQ(rows[2].c, 4);
	int fw = co_field_w(0), col, row;
	RECT b;
	co_ledger_box(fw, n, &b);
	CHECK(b.left >= 0 && b.right <= fw && b.top >= 48 && b.bottom <= 2 * GAME_H);
	// a click on the Happiness head (the picture's point is twice the game's)
	int hx = b.left + kCoColR[2] - 10, hy = b.top + CO_LTOP + 40;
	CHECK_EQ(co_ledger_hit(hx, hy, fw, n, &col, &row), CO_HIT_HEAD); CHECK_EQ(col, 2);
	CHECK(co_mouse(WM_LBUTTONDOWN, hx / 2, hy / 2));
	CHECK(co_mouse(WM_LBUTTONUP, hx / 2, hy / 2));   // its release isn't the game's either
	CHECK_EQ(g_coSort, 2); CHECK(g_coSortDesc);
	n = co_ledger_list(rows);
	CHECK_EQ(rows[0].c, 4); CHECK_EQ(rows[1].c, 1); CHECK_EQ(rows[2].c, 2);
	CHECK(co_mouse(WM_LBUTTONDOWN, hx / 2, hy / 2)); co_mouse(WM_LBUTTONUP, 0, 0);   // again: the other way
	CHECK(!g_coSortDesc);
	n = co_ledger_list(rows);
	CHECK_EQ(rows[0].c, 2);
	// a click on the second row: the map centred on that county's town, the county chosen, the ledger closed
	int ry = b.top + CO_LTOP + 54 + CO_LROW + CO_LROW / 2;
	CHECK_EQ(co_ledger_hit(b.left + 100, ry, fw, n, &col, &row), CO_HIT_ROW); CHECK_EQ(row, 1);
	CHECK(co_mouse(WM_LBUTTONDOWN, (b.left + 100) / 2, ry / 2));
	CHECK_EQ(t_co_centred, CO_I(rows[1].c, 0x70)); CHECK_EQ(*(int *)0x0057c93c, rows[1].c);
	CHECK(!g_coLedgerUp);
	CHECK(co_mouse(WM_LBUTTONUP, 0, 0));
	CHECK(!co_mouse(WM_LBUTTONUP, 0, 0));      // (only that one)
	// a click beside it is the game's
	CHECK(co_key(WM_KEYDOWN, 'L'));
	CHECK(!co_mouse(WM_LBUTTONDOWN, 2, 30));
	CHECK(co_key(WM_KEYDOWN, VK_ESCAPE)); CHECK(!g_coLedgerUp);   // Esc closes it (and isn't the game's menu)
	CHECK(!co_key(WM_KEYDOWN, VK_ESCAPE));     // then it is
	t_co_done();
}

TEST(county_views_keys_only_on_the_map)
{
	t_co_setup();
	g_coKeys = TRUE;
	CHECK(co_key(WM_KEYDOWN, 'O')); CHECK_EQ(g_coView, 1);
	CHECK_EQ(GetPrivateProfileIntA("Display", "CountyOverlay", -1, g_iniPath), 1);
	for (int k = 0; k < CO_VIEWS - 1; k++) co_key(WM_KEYDOWN, 'O');
	CHECK_EQ(g_coView, 0);                     // round to Off
	*(int *)0x005aeb78 = 1;                    // a text box up (a save's name): the letters are its own
	CHECK(!co_key(WM_KEYDOWN, 'O')); CHECK(!co_key(WM_CHAR, 'o'));
	*(int *)0x005aeb78 = 0;
	*(int *)0x0057c8fc = 2;                    // a battle
	CHECK(!co_key(WM_KEYDOWN, 'L'));
	*(int *)0x0057c8fc = 0;
	*(BYTE *)0x004eac50 = 9;                   // another screen (the treasury)
	CHECK(!co_key(WM_KEYDOWN, 'L'));
	*(BYTE *)0x004eac50 = 0;
	*(int *)0x0057cb18 = 2;                    // the kingdom overview
	CHECK(!co_key(WM_KEYDOWN, 'L'));
	*(int *)0x0057cb18 = 0;
	g_menuOpen = TRUE;
	CHECK(!co_key(WM_KEYDOWN, 'L'));
	g_menuOpen = FALSE;
	CHECK(!co_key(WM_KEYDOWN, 'X'));
	t_co_done();
}

TEST(county_views_f10_tab)
{
	t_co_setup();
	g_menuMods = g_menuBattle = FALSE;
	CHECK(menu_tab_shown(TAB_COUNTY));         // on F10's panel, after Experimental
	CHECK(!strcmp(kMenuTab[TAB_COUNTY], "County map"));
	CHECK_EQ(menu_tab_count(TAB_COUNTY), 3);
	CHECK_EQ(kMenuTabItems[TAB_COUNTY][0], M_CO_VIEW);
	g_menuMods = TRUE; CHECK(!menu_tab_shown(TAB_COUNTY)); g_menuMods = FALSE;
	g_menuBattle = TRUE; CHECK(!menu_tab_shown(TAB_COUNTY)); g_menuBattle = FALSE;
	char v[96]; BOOL rs;
	menu_value(M_CO_VIEW, v, sizeof v, &rs); CHECK(!strcmp(v, "Off"));
	menu_change(M_CO_VIEW); menu_value(M_CO_VIEW, v, sizeof v, &rs); CHECK(!strcmp(v, "Happiness")); CHECK(!rs);
	menu_change(M_CO_HOVER); CHECK(g_coHover); CHECK_EQ(GetPrivateProfileIntA("Display", "CountyHover", -1, g_iniPath), 1);
	menu_change(M_CO_KEYS); CHECK(g_coKeys); CHECK_EQ(GetPrivateProfileIntA("Display", "CountyLedger", -1, g_iniPath), 1);
	t_co_done();
}

TEST(menu_tabs_on_two_lines)   // F10's six tabs don't fit the scroll's line: two lines, as even as can be
{
	int six[6] = { 50, 85, 105, 45, 90, 80 };   // Display, Performance, Quality of life, System, Experimental, County map (about)
	CHECK_EQ(menu_tab_split(six, 6, 8), 3);    // 240 + 16 against 215 + 16
	int even[4] = { 40, 40, 40, 40 };
	CHECK_EQ(menu_tab_split(even, 4, 8), 2);
	int lop[3] = { 200, 10, 10 };              // one wide tab: alone on the first line
	CHECK_EQ(menu_tab_split(lop, 3, 8), 1);
	int two[2] = { 10, 300 };
	CHECK_EQ(menu_tab_split(two, 2, 8), 1);
}
