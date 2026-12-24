/* t_saves.c - the load fix (B108) and the quicksave, quickload and battle save, in fake game memory. Our own code.
 * Included by tests.c (after t_battle.c: its stand-in for dplayx's rules, t_rules_get). The game's save and load
 * routines and its move-cost map builder are stand-ins here: these check when the patch calls them, with what, and
 * what it leaves for the game; the game's own save format is the game's. */

#define SAVE_PHASE   (*(int *)0x00569584)   // the season's phase (4: the player's own)
#define GAME_MODE_V  (*(int *)0x0052af94)   // 3: a game is running
#define BATTLE_FLAG  (*(int *)0x0057c8fc)   // 2: a battle
#define CUSTOM_FLAG  (*(int *)0x0057a0f0)   // a custom battle (not the campaign's)
#define SCREEN_V     (*(BYTE *)0x004eac50)
#define LOAD_FAILED  (*(char *)0x00591548)
#define REDRAW_V     (*(int *)0x0057d340)

/* ================================ load fix */

static int t_loadResult, t_loads, t_builds;
static char t_lastFile[MAX_PATH];
static int __cdecl t_game_load(const char *name) { t_loads++; lstrcpynA(t_lastFile, name, sizeof t_lastFile); return t_loadResult; }
static void t_game_build_cost_map(void) { t_builds++; }

TEST(load_fix_builds_the_move_map_after_a_load)
{
	save_read_t oldLoad = o_save_read;
	void (*oldBuild)(void) = g_buildCostMap;
	o_save_read = t_game_load; g_buildCostMap = t_game_build_cost_map;
	t_loads = t_builds = 0; t_loadResult = 0;
	g_fixLoadMap = TRUE;
	CHECK_EQ(h_save_read("game1.sav"), 0);          // single player, the fix on: built after the game's own load
	CHECK_EQ(t_loads, 1); CHECK_EQ(t_builds, 1);
	CHECK(!strcmp(t_lastFile, "game1.sav"));
	t_loadResult = 1;                               // the load failed: the game's result, nothing built
	CHECK_EQ(h_save_read("missing.sav"), 1);
	CHECK_EQ(t_builds, 1);
	t_loadResult = 0;
	g_fixLoadMap = FALSE;                           // the switch off: the original
	h_save_read("game1.sav");
	CHECK_EQ(t_builds, 1);
	MP_SESSION = 1;                                 // multiplayer: the host decides, whatever this player's switch says
	g_rulesGet = NULL;                              // not our dplayx: the original
	g_fixLoadMap = TRUE;
	h_save_read("game1.sva");
	CHECK_EQ(t_builds, 1);
	g_rulesGet = t_rules_get; t_rulesHave = 1; t_rulesV = 1u << RU_WHEAT;   // the host's rules without it
	h_save_read("game1.sva");
	CHECK_EQ(t_builds, 1);
	t_rulesV = 1u << RU_LOADMAP; g_fixLoadMap = FALSE;                       // with it: on here too
	h_save_read("lastturn.svb");
	CHECK_EQ(t_builds, 2);
	MP_SESSION = 0; g_rulesGet = NULL; g_fixLoadMap = TRUE;
	o_save_read = oldLoad; g_buildCostMap = oldBuild;
}

TEST(load_fix_has_its_own_rule_bit)
{
	CHECK(RU_LOADMAP < RU_COUNT);
	CHECK(RU_LOADMAP < RU_BC_MODERN);               // clear of the battle controls' bits
	CHECK(!strcmp(kRuleName[RU_LOADMAP], "load fix"));
}

/* ================================ save names */

TEST(save_names_are_ones_no_player_can_type)
{
	CHECK(!save_name_typeable(SAVE_QUICK));         // '_' isn't taken by the save box
	CHECK(!save_name_typeable(SAVE_BATTLE));
	CHECK(save_name_typeable("Lords2.sav"));        // the box's default name
	CHECK(save_name_typeable("LASTTURN.sav"));      // the game's own season save: a name a player could type too
	CHECK(save_name_typeable("my game"));
	CHECK(save_name_typeable("A-1"));
	CHECK(!save_name_typeable("123456789.sav"));    // 9 letters: the box takes 8
	CHECK(!save_name_typeable(".sav"));
	CHECK(save_name_typeable("a.b"));               // (one letter is fine)
	CHECK(lstrcmpiA(SAVE_QUICK, "lastturn.sav") && lstrcmpiA(SAVE_QUICK, "old_turn.sav") && lstrcmpiA(SAVE_QUICK, "safeturn.sav"));
	CHECK(lstrcmpiA(SAVE_BATTLE, "lastturn.sav") && lstrcmpiA(SAVE_BATTLE, "old_turn.sav") && lstrcmpiA(SAVE_BATTLE, "safeturn.sav"));
	char base[16];
	lstrcpynA(base, SAVE_BATTLE, sizeof base);
	*strchr(base, '.') = 0;
	CHECK(strlen(base) <= 8);                       // the game's file names: 8 letters and .sav
}

/* ================================ when a save may run */

static void t_map_ready(void) { GAME_MODE_V = 3; BATTLE_FLAG = 0; SCREEN_V = 0; SAVE_PHASE = 4; }

TEST(save_only_on_the_map_in_the_players_turn)
{
	SaveState s = { 0, 3, 0, 0, 4, 0, 0, 0 };
	CHECK(save_map_ready(&s));
	s.screen = 16; CHECK(save_map_ready(&s));       // the map with an army chosen
	s.screen = 0x35; CHECK(!save_map_ready(&s)); s.screen = 0;
	s.phase = 5; CHECK(!save_map_ready(&s));        // the computer lords' moves
	s.phase = 7; CHECK(!save_map_ready(&s)); s.phase = 4;
	s.mp = 1; CHECK(!save_map_ready(&s)); s.mp = 0;
	s.mode = 2; CHECK(!save_map_ready(&s)); s.mode = 3;
	s.battle = 2; CHECK(!save_map_ready(&s)); s.battle = 0;
	s.msg = 1; CHECK(!save_map_ready(&s)); s.msg = 0;
	s.panel = 1; CHECK(!save_map_ready(&s)); s.panel = 0;
	s.qty = 1; CHECK(!save_map_ready(&s)); s.qty = 0;
	t_map_ready();
	s = save_state_now();
	CHECK(save_map_ready(&s));                      // as read from the game's memory
	MP_SESSION = 1; s = save_state_now(); CHECK(!save_map_ready(&s)); MP_SESSION = 0;
}

TEST(battle_save_once_as_each_campaign_battle_starts)
{
	BOOL done = FALSE;
	SaveState s = { 0, 3, 0, 0, 4, 0, 0, 0 };
	CHECK(!save_battle_due(&s, 0, &done));          // the map
	s.battle = 2; s.screen = 0x29;
	CHECK(save_battle_due(&s, 0, &done));           // the battlefield's first frame
	CHECK(!save_battle_due(&s, 0, &done));          // once
	s.screen = 0x2a; CHECK(!save_battle_due(&s, 0, &done));
	s.battle = 0; s.screen = 0;
	CHECK(!save_battle_due(&s, 0, &done)); CHECK(!done);   // over: the next one saves again
	s.battle = 2; s.screen = 0x28;
	CHECK(save_battle_due(&s, 0, &done));
	done = FALSE;
	CHECK(!save_battle_due(&s, 1, &done));          // a custom battle: no campaign to go back to
	s.mp = 1; CHECK(!save_battle_due(&s, 0, &done)); s.mp = 0;
	s.mode = 2; CHECK(!save_battle_due(&s, 0, &done)); s.mode = 3;   // the custom battle screens
	s.screen = 0x2b; CHECK(!save_battle_due(&s, 0, &done));          // its end scroll
	CHECK(!done);
}

/* ================================ keys and the frame's work */

static int t_writes;
static char t_written[MAX_PATH];
static int t_writeResult;
static int __cdecl t_game_save(const char *name) { t_writes++; lstrcpynA(t_written, name, sizeof t_written); return t_writeResult; }
static void t_saves_setup(void)
{
	g_saveWrite = t_game_save; g_saveLoad = t_game_load;
	t_writes = t_loads = 0; t_writeResult = t_loadResult = 0; t_written[0] = t_lastFile[0] = 0;
	g_saveOk = TRUE; g_saveKeys = TRUE; g_saveBattle = FALSE; g_savePending = SAVE_NONE; g_loadAskT = 0; g_battleSaved = FALSE;
	lstrcpynA((char *)0x0058fe30, g_gameDir, MAX_PATH);   // the game's save folder
}
static void t_saves_done(void)
{
	g_saveWrite = (save_file_t)0x004ade93; g_saveLoad = (save_file_t)0x004adfe6;
	g_saveOk = g_saveKeys = g_saveBattle = FALSE; g_savePending = SAVE_NONE; g_loadAskT = 0;
}

TEST(quicksave_key_saves_at_the_next_frame)
{
	t_saves_setup();
	t_map_ready();
	CHECK(save_key(SAVE_KEY, 0));
	CHECK_EQ(t_writes, 0);                          // not in the key's message: at the frame's start
	save_frame();
	CHECK_EQ(t_writes, 1);
	CHECK(!strcmp(t_written, SAVE_QUICK));
	CHECK_EQ(g_savePending, SAVE_NONE);
	SCREEN_V = 0x35;                                // not on the map: said, not saved, and not kept for later
	CHECK(save_key(SAVE_KEY, 0));
	save_frame();
	CHECK_EQ(t_writes, 1);
	SCREEN_V = 0; save_frame();
	CHECK_EQ(t_writes, 1);
	CHECK(save_key(SAVE_KEY, 0x40000000));          // held down: no second save
	CHECK_EQ(g_savePending, SAVE_NONE);
	g_saveKeys = FALSE;                             // off: the key stays the game's
	CHECK(!save_key(SAVE_KEY, 0));
	g_saveKeys = TRUE;
	MP_SESSION = 1; CHECK(!save_key(SAVE_KEY, 0)); MP_SESSION = 0;
	CHECK(!save_key('S', 0));
	g_saveOk = FALSE; CHECK(!save_key(SAVE_KEY, 0));
	t_saves_done();
}

TEST(quickload_asks_then_loads_as_the_game_does)
{
	t_saves_setup();
	t_map_ready();
	CHECK(save_key(LOAD_KEY, 0));                   // no quicksave yet: said, nothing to load
	CHECK_EQ(g_savePending, SAVE_NONE); CHECK_EQ(g_loadAskT, 0);
	REQUIRE(t_write(SAVE_QUICK, "x", 1));
	CHECK(save_key(LOAD_KEY, 0));                   // the first press asks
	CHECK_EQ(g_savePending, SAVE_NONE); CHECK(g_loadAskT != 0);
	save_frame(); CHECK_EQ(t_loads, 0);
	CHECK(save_key(LOAD_KEY, 0));                   // the second loads, at the next frame
	CHECK_EQ(g_savePending, SAVE_DO_LOAD);
	LOAD_FAILED = 1; REDRAW_V = 0;
	save_frame();
	CHECK_EQ(t_loads, 1);
	CHECK(!strcmp(t_lastFile, SAVE_QUICK));
	CHECK_EQ(LOAD_FAILED, 0);                       // the game's Load: its result and a redraw
	CHECK_EQ(REDRAW_V, 2);
	g_loadAskT = GetTickCount() - LOAD_ASK_MS - 1;  // asked too long ago: asks again
	CHECK(save_key(LOAD_KEY, 0));
	CHECK_EQ(g_savePending, SAVE_NONE);
	CHECK(save_key(SAVE_KEY, 0));                   // F6 in between forgets the question
	CHECK_EQ(g_loadAskT, 0);
	t_saves_done();
}

TEST(battle_save_written_once_when_on)
{
	t_saves_setup();
	GAME_MODE_V = 3; BATTLE_FLAG = 2; SCREEN_V = 0x29;
	save_frame();
	CHECK_EQ(t_writes, 0);                          // the switch off
	g_battleSaved = FALSE; g_saveBattle = TRUE;
	save_frame();
	CHECK_EQ(t_writes, 1);
	CHECK(!strcmp(t_written, SAVE_BATTLE));
	save_frame(); save_frame();
	CHECK_EQ(t_writes, 1);
	BATTLE_FLAG = 0; SCREEN_V = 0; save_frame();    // the battle over, a new one
	BATTLE_FLAG = 2; SCREEN_V = 0x29; save_frame();
	CHECK_EQ(t_writes, 2);
	BATTLE_FLAG = 0; save_frame();
	CUSTOM_FLAG = 1; BATTLE_FLAG = 2; save_frame(); // a custom battle
	CHECK_EQ(t_writes, 2);
	t_saves_done();
}

// On F10's Experimental tab, after the 2.5D rows and County looks. F10 shows seven tabs (on two lines): the patch's
// four, Experimental, Alerts and County map; the menu bar's HD list keeps a line for each of the four, then Battles.
TEST(saves_rows_are_on_f10s_experimental_tab)
{
	BOOL mods = g_menuMods, battle = g_menuBattle;
	g_menuMods = g_menuBattle = FALSE;
	CHECK_EQ(MENU_TABS, 20);
	CHECK_EQ(menu_tabs_shown(), 8);
	CHECK(menu_tab_shown(TAB_DEBUG));
	CHECK_EQ(menu_tab_count(TAB_DEBUG), 7);
	CHECK_EQ(kMenuTabItems[TAB_DEBUG][0], M_DBG_25D);
	CHECK_EQ(kMenuTabItems[TAB_DEBUG][1], M_DBG_TILT);
	CHECK_EQ(kMenuTabItems[TAB_DEBUG][3], M_CLOOKS);
	CHECK_EQ(kMenuTabItems[TAB_DEBUG][4], M_QSAVE);
	CHECK_EQ(kMenuTabItems[TAB_DEBUG][5], M_BSAVE);
	CHECK_EQ(kMenuTabItems[TAB_DEBUG][6], M_CAPTAINS);
	CHECK(!strcmp(kMenuLabel[M_QSAVE], "Quicksave keys"));
	CHECK(!strcmp(kMenuLabel[M_BSAVE], "Save before battles"));
	g_menuMods = TRUE; CHECK(!menu_tab_shown(TAB_DEBUG));
	g_menuMods = FALSE; g_menuBattle = TRUE; CHECK(!menu_tab_shown(TAB_DEBUG));
	g_menuMods = mods; g_menuBattle = battle;
	char v[64]; BOOL r;
	// 2.5D switched on after a start with it off: the rows say it waits for a restart
	{
		BOOL b = g_b25dSet, t = g_tiltSet, h = g_hgSet, hh = g_hgHooked, gp = g_gpuWanted, sc = g_scCan, z = g_battleZoomSet; int k = g_scKey;
		g_b25dSet = g_tiltSet = g_hgSet = g_hgHooked = g_gpuWanted = g_battleZoomSet = TRUE; g_scCan = FALSE; g_scKey = -1;
		for (int i = 0; i < 3; i++) { CHECK(menu_value_shown(kMenuTabItems[TAB_DEBUG][i], v, sizeof v)); CHECK(!strcmp(v, "On (restart to apply)")); }
		g_tiltSet = FALSE; CHECK(!menu_value_shown(M_DBG_TILT, v, sizeof v)); CHECK(!strcmp(v, "Off")); g_tiltSet = TRUE;
		g_b25dSet = FALSE; for (int i = 0; i < 3; i++) CHECK(!menu_value_shown(kMenuTabItems[TAB_DEBUG][i], v, sizeof v));
		g_b25dSet = g_scCan = TRUE; for (int i = 0; i < 3; i++) { CHECK(!menu_value_shown(kMenuTabItems[TAB_DEBUG][i], v, sizeof v)); CHECK(!strcmp(v, "On")); }
		g_b25dSet = b; g_tiltSet = t; g_hgSet = h; g_hgHooked = hh; g_gpuWanted = gp; g_scCan = sc; g_battleZoomSet = z; g_scKey = k;
	}
	g_saveOk = TRUE; g_saveKeys = FALSE;
	menu_value(M_QSAVE, v, sizeof v, &r); CHECK(!strcmp(v, "Off"));
	g_saveKeys = TRUE;
	menu_value(M_QSAVE, v, sizeof v, &r); CHECK(!strcmp(v, "On (F6 save, F7 load)"));
	g_saveOk = g_saveKeys = FALSE;
}
