/* Settings > Profiles (hd/profiles.h) and the numbers typed in the window. */

static void t_prof_path(char *out, int n, const char *name) { snprintf(out, n, "%s\\profiles\\%s", g_gameDir, name); }
static void t_prof_clear(void)   /* an empty profiles folder */
{
	char pat[MAX_PATH], p[2 * MAX_PATH]; WIN32_FIND_DATAA fd;
	snprintf(pat, sizeof pat, "%s\\profiles", g_gameDir); CreateDirectoryA(pat, NULL);
	snprintf(pat, sizeof pat, "%s\\profiles\\*", g_gameDir);
	HANDLE h = FindFirstFileA(pat, &fd);
	if (h != INVALID_HANDLE_VALUE) { do { t_prof_path(p, sizeof p, fd.cFileName); DeleteFileA(p); } while (FindNextFileA(h, &fd)); FindClose(h); }
	g_profCur[0] = 0; g_profN = 0;
}
static void t_prof_file(const char *name, const char *text)
{
	char p[2 * MAX_PATH]; t_prof_path(p, sizeof p, name);
	FILE *f = fopen(p, "wb"); if (f) { fputs(text, f); fclose(f); }
}
static void t_type(const char *s) { for (; *s; s++) menu_char(*s); }
static BOOL t_same_as(const char *name) { ProfVals a, b; prof_live(&a); return prof_read(name, &b) && !memcmp(&a, &b, sizeof a); }

/* Every row is either in a profile or named here as one that stays each PC's own. */
TEST(profile_holds_every_rule_and_battle_row)
{
	static const int kOwn[] = { M_UPSCALE, M_SCREENS, M_TILES, M_TEXT, M_WAVES, M_LIMIT, M_TUTORIAL, M_WASD, M_CYCLE, M_WIDE, M_ZOOM, M_ARMY, M_LETTERS,
		M_RESOUND, M_RENDERER, M_FPS, M_MINIPOP, M_ARROWS, M_WHEEL, M_COUNTY, M_SEASONS, M_DARKTOWN, M_TOWNART, M_NEWART, M_RUNASADMIN, M_ABAR, M_AGAUGE, M_AREPORT, M_BSKEYS,
		M_BCTRL, M_MOREFIG, M_DBG_25D, M_DBG_TILT, M_DBG_HG, M_CLOOKS, M_CREST_PICK, M_CREST_DIR, M_CREST, M_AL_GOTO, M_AL_HIST, M_AL_ENEMY, M_AL_REPORT,
		M_AL_FOOD, M_AL_TIPFIX, M_AL_PAUSE, M_JEN_MPMSG, M_QSAVE, M_BSAVE, M_CAPTAINS, M_CO_VIEW, M_CO_HOVER, M_CO_KEYS, M_MODS,
		M_GKIND, M_JEN_UNIT, M_JEN_UNIT_C /* (which one the rows below show) */ };
	*(int *)0x00553030 = 0;
	for (int i = 0; i < M_COUNT; i++) {
		BOOL own = FALSE;
		for (int k = 0; k < (int)ARRAYSIZE(kOwn); k++) own |= kOwn[k] == i;
		if (i == M_CREST_DIR || i == M_MODS) continue;
		t_shipped_settings();
		ProfVals a, b;
		prof_live(&a); menu_change(i); prof_live(&b);
		BOOL in = memcmp(&a, &b, sizeof a) != 0;
		if (in == own) printf("    %s: %s\n", kMenuLabel[i], in ? "in a profile" : "not in a profile");
		CHECK(in != own);
	}
	t_shipped_settings();
}
TEST(profile_recommended_is_what_ships)
{
	*(int *)0x00553030 = 0;
	t_shipped_settings(); t_prof_clear();
	CHECK(t_same_as("Recommended"));                 // the shipped lords2hd.ini, as start-up reads it
	BOOL changed;
	const char *now = prof_now(&changed);
	CHECK(now && !strcmp(now, "Recommended") && !changed);   // so it is the one in use after an install
	WritePrivateProfileStringA("Game", NULL, NULL, g_iniPath);   // and every key gone: the defaults in the code
	read_settings(); t_fix_sites(); install_game_fixes(); t_ini18();
	CHECK(t_same_as("Recommended"));
	t_shipped_settings();
}
TEST(profile_original_turns_the_rules_off)
{
	*(int *)0x00553030 = 0;
	t_shipped_settings(); t_prof_clear();
	menu_change(M_JEN_RESMUL); menu_change(M_AI);
	CHECK(prof_load("Original game"));
	CHECK(!g_jenMods && !g_fixRation && g_jenResMul == 1 && !g_jenUncap && !g_aiLevelSet && !g_lsiegeSet && g_flagWins);
	CHECK(!g_fixAStar && !g_fixGroupLanes && !g_moatMud);
	for (int f = 0; f < BF_COUNT; f++) CHECK(!g_bfSet[f]);
	CHECK_EQ(*(BYTE *)0x00472f20, 0x0F);             // Jen's message fix out with his mods
	CHECK_EQ(GetPrivateProfileIntA("Game", "JitterFix", 1, g_iniPath), 0);
	BOOL changed;
	CHECK(!strcmp(prof_now(&changed), "Original game") && !changed);
	CHECK(prof_load("Recommended"));
	CHECK(g_jenMods && g_bfSet[0]); CHECK_EQ(*(BYTE *)0x00472f20, 0x75);
	t_shipped_settings(); t_prof_clear();
}
TEST(profile_saved_and_loaded_again)
{
	*(int *)0x00553030 = 0;
	t_shipped_settings(); t_prof_clear();
	for (int i = 0; i < M_COUNT; i++) if (i != M_JEN && i != M_CREST_DIR && i != M_MODS && i != M_RESOUND) menu_change(i);
	int wide = g_wantWideSet; ProfVals set; prof_live(&set);
	CHECK(prof_save("Friday 2v2"));
	CHECK_EQ(g_profN, 1); CHECK(!strcmp(g_profList[0], "Friday 2v2")); CHECK(t_same_as("Friday 2v2"));
	char v[64]; GetPrivateProfileStringA("Game", "Profile", "", v, sizeof v, g_iniPath); CHECK(!strcmp(v, "Friday 2v2"));
	BOOL changed; prof_now(&changed); CHECK(!changed);
	menu_change(M_JEN_ARMY); prof_now(&changed); CHECK(changed);
	menu_change_by(M_JEN_ARMY, -1); prof_now(&changed); CHECK(!changed);   // put back: not changed any more
	CHECK(prof_load("Recommended")); CHECK(!t_same_as("Friday 2v2"));
	CHECK_EQ(g_wantWideSet, wide);                   // the display stays as it is
	CHECK(prof_load("Friday 2v2"));
	ProfVals now; prof_live(&now); CHECK(!memcmp(&now, &set, sizeof now));
	CHECK_EQ(*(DWORD *)0x004a97c4, (DWORD)g_jenArmy);  // in the game's code at once (jen_sync)
	read_settings(); t_fix_sites(); install_game_fixes(); t_ini18();   // the next start reads the same from lords2hd.ini
	prof_live(&now); CHECK(!memcmp(&now, &set, sizeof now));
	CHECK(!strcmp(g_profCur, "Friday 2v2"));
	t_shipped_settings(); t_prof_clear();
}
TEST(profile_from_another_pc_is_held_to_the_limits)
{
	*(int *)0x00553030 = 0;
	t_shipped_settings(); t_prof_clear();
	t_prof_file("wild.ini", "[Game]\r\nArmySize=99999999\r\nInnerDoor=-5\r\nPopulationTarget=4321\r\nResourceMultiplier=77\r\nUncappedResources=0\r\nEnemySieges=1\r\n"
		"BattleAI=9\r\nPillaging=banana\r\nRoyalGarrison=3\r\nRoyalCastleGarrison=70000\r\nKeepDesign=..\\..\\evil\r\nMotteDesign=Wooden Palace\r\n"
		"[Units]\r\nArcherMeleeStrength=5000\r\nArcherAttackSpeed=60\r\nPeasantAttackRange=9\r\n[Display]\r\nWide=0\r\n[Debug]\r\nTiming=1\r\n");
	int wide = g_wantWideSet;
	CHECK(prof_load("wild"));
	CHECK_EQ(g_jenArmy, ARMY_MAX); CHECK_EQ(g_jenDoorIn, 1); CHECK_EQ(g_jenPop, 4300); CHECK_EQ(g_jenResMul, RESMUL_MAX);
	CHECK(g_jenUncap); CHECK_EQ(g_lsiegeSet, 0); CHECK_EQ(g_aiLevelSet, AI_LEVELS - 1); CHECK_EQ(g_jenPillage, 0);
	CHECK_EQ(g_garMen[4], GARRISON_MAX); CHECK_EQ(g_jenDesign[2], 0); CHECK_EQ(g_jenDesign[1], 1);
	CHECK_EQ(g_unitSet[1][US_MELEE], kStatMax[US_MELEE]); CHECK_EQ(g_unitSet[0][US_RANGE], -1);
	CHECK_EQ(g_jenDoorOut, DOOR_OUT); CHECK(g_jenMods);   // what it doesn't say: as the patch ships
	CHECK_EQ(g_wantWideSet, wide); CHECK_EQ(GetPrivateProfileIntA("Display", "Wide", 1, g_iniPath), 1);   // nothing but rules
	t_shipped_settings(); t_prof_clear();
}
TEST(profile_names_are_plain_file_names)
{
	static const char *const bad[] = { "", " a", "a ", ".a", "a.", "..", "..\\a", "a/b", "C:a", "a*", "a?", "a\"b", "a|b", "CON", "nul", "com1", "Lpt9.x", "aux.b",
		"recommended", "Original game", "1234567890123456789012345", "caf\xe9" };
	for (int i = 0; i < (int)ARRAYSIZE(bad); i++) { if (prof_name_ok(bad[i])) printf("    \"%s\"\n", bad[i]); CHECK(!prof_name_ok(bad[i])); }
	CHECK(prof_name_ok("Friday 2v2") && prof_name_ok("Community") && prof_name_ok("Conquest") && prof_name_ok("123456789012345678901234"));
	t_shipped_settings(); t_prof_clear();
	ProfVals p; prof_live(&p);
	CHECK(!prof_write("..\\evil", &p)); CHECK(!prof_save("Recommended")); CHECK(!prof_read("..\\lords2hd", &p)); CHECK(!prof_delete("..\\lords2hd"));
	WritePrivateProfileStringA("Game", "Profile", "..\\lords2hd", g_iniPath); prof_settings(); CHECK(!g_profCur[0]);
	t_prof_file("Zed.ini", ""); t_prof_file("abe.ini", ""); t_prof_file("notes.txt", ""); t_prof_file("this name is much too long for it.ini", "");
	prof_scan(); CHECK_EQ(g_profN, 2); CHECK(!strcmp(g_profList[0], "abe") && !strcmp(g_profList[1], "Zed"));
	CHECK(!prof_rename("abe", "zed"));               // never over another one
	CHECK(prof_rename("abe", "Abe")); CHECK(prof_rename("Abe", "Bob")); CHECK(prof_exists("Bob") && !prof_exists("abe"));
	t_shipped_settings(); t_prof_clear();
}
TEST(profiles_page_saves_names_and_deletes)
{
	*(int *)0x00553030 = 0;
	t_shipped_settings(); t_prof_clear();
	Surface *back = g_back; g_back = NULL;
	t_window_reset();
	menu_show(TAB_PROFILES);
	CHECK(g_menuOpen); CHECK_EQ(prof_count(), 2); CHECK_EQ(g_menuSel, 1);   // the one in use chosen
	menu_change(M_JEN_ARMY);
	menu_prof_do(PB_SAVE); menu_prof_do(PB_SAVE); menu_prof_do(PB_DELETE); menu_prof_do(PB_DELETE);
	CHECK_EQ(prof_count(), 2);                       // the built-in ones stay
	menu_prof_do(PB_NEW);
	CHECK(prof_exists("Profile 1")); CHECK_EQ(g_mt.mode, MT_NAME); CHECK(!strcmp(prof_name(g_menuSel), "Profile 1"));
	t_type("My game:h9"); menu_key(VK_BACK);         // typed over; a colon isn't taken, H and the F keys do nothing else
	menu_key(VK_F10); CHECK(g_menuOpen);
	CHECK(menu_key(VK_RETURN)); CHECK(prof_exists("My gameh") && !prof_exists("Profile 1")); CHECK(!g_mt.mode);
	CHECK(!strcmp(prof_name(g_menuSel), "My gameh")); CHECK(!strcmp(g_profCur, "My gameh"));
	menu_key(VK_F2); t_type("zzz"); menu_key(VK_ESCAPE); CHECK(g_menuOpen); CHECK(prof_exists("My gameh"));   // Esc: as it was
	menu_key(VK_F2); t_type("con"); menu_key(VK_RETURN); CHECK(prof_exists("My gameh")); CHECK(strstr(g_profMsg, "can't be used") != NULL);
	menu_change(M_JEN_ARMY); BOOL changed; prof_now(&changed); CHECK(changed);
	{ // changes no profile has: loading asks first, and anything between asks again
		int army = g_jenArmy, at = g_menuSel;
		menu_prof_pick(1); menu_key(VK_RETURN); CHECK_EQ(g_jenArmy, army); CHECK_EQ(g_profAsk, PB_LOAD); CHECK(strstr(g_profMsg, "isn't saved") != NULL);
		menu_prof_pick(at); menu_prof_pick(1); menu_key(VK_RETURN); CHECK_EQ(g_jenArmy, army);
		menu_key(VK_RETURN); CHECK_EQ(g_jenArmy, 1500); CHECK(!strncmp(g_profMsg, "Loaded", 6) || strstr(g_profMsg, "restart"));
		menu_prof_pick(at); menu_key(VK_RETURN); CHECK(strstr(g_profMsg, "isn't saved") == NULL);   // (nothing to lose now: at once)
		g_jenArmy = army;
	}
	menu_prof_do(PB_SAVE); prof_now(&changed); CHECK(changed);   // saving over it: asked first
	menu_prof_do(PB_SAVE); prof_now(&changed); CHECK(!changed);
	menu_prof_do(PB_DELETE); CHECK(prof_exists("My gameh"));
	menu_prof_pick(g_menuSel); menu_prof_do(PB_DELETE); CHECK(prof_exists("My gameh"));   // anything between: asked again
	menu_prof_do(PB_DELETE); CHECK(!prof_exists("My gameh")); CHECK_EQ(prof_count(), 2);
	char n[16]; for (int i = 0; i < 12; i++) { snprintf(n, sizeof n, "p%02d", i); CHECK(prof_save(n)); }   // more than fit: the list turns
	menu_prof_pick(0); CHECK_EQ(g_profTop, 0); menu_prof_pick(99); CHECK_EQ(g_menuSel, 13); CHECK_EQ(g_profTop, 14 - PROF_ROWS);
	menu_wheel(WHEEL_DELTA); CHECK_EQ(g_menuSel, 12);
	*(int *)0x00553030 = 1;                          // a multiplayer game under way: nothing loaded
	int army = g_jenArmy; CHECK(prof_locked()); menu_prof_pick(0); menu_prof_do(PB_LOAD);
	CHECK_EQ(g_jenArmy, army); CHECK(g_jenMods); CHECK(strstr(g_profMsg, "host") != NULL);
	*(int *)0x00553030 = 0;
	t_window_reset(); g_back = back;
	t_shipped_settings(); t_prof_clear();
}
/* Started with the rules off, their part of the patch isn't in: Recommended says that some of it waits for a restart. */
TEST(profile_loaded_after_a_start_without_the_rules_says_restart)
{
	*(int *)0x00553030 = 0;
	t_shipped_settings(); t_prof_clear();
	Surface *back = g_back; g_back = NULL;
	BOOL ok = g_bfOk[BF_ENGAGE]; g_bfOk[BF_ENGAGE] = TRUE;
	BOOL ew = g_ewOk; g_ewOk = FALSE;                 // (as install_game_fixes leaves it with EngineWait=0)
	t_window_reset(); menu_show(TAB_PROFILES);
	menu_prof_pick(0); menu_prof_do(PB_LOAD); CHECK_EQ(prof_waits(), 0); CHECK(!strcmp(g_profMsg, "Loaded: Original game"));   // off: nothing to wait for
	menu_prof_pick(1); menu_prof_do(PB_LOAD); CHECK(prof_waits() >= 1); CHECK(!strcmp(g_profMsg, "Recommended loaded; some of it after a restart"));
	g_bfOk[BF_ENGAGE] = ok; g_ewOk = ew;
	t_window_reset(); g_back = back;
	t_shipped_settings(); t_prof_clear();
}
TEST(window_numbers_typed)
{
	*(int *)0x00553030 = 0;
	t_shipped_settings();
	Surface *back = g_back; g_back = NULL;
	t_window_reset();
	menu_show(TAB_UNITS); g_menuSel = 1; CHECK_EQ(menu_row_item(), M_JEN_ARMY);
	t_type("1750"); CHECK_EQ(g_mt.mode, MT_NUMBER); CHECK_EQ(g_jenArmy, 1500);   // a digit starts it; nothing until Enter
	menu_key(VK_RETURN); CHECK_EQ(g_jenArmy, 1750); CHECK_EQ(*(DWORD *)0x004a97c4, 1750); CHECK_EQ(GetPrivateProfileIntA("Game", "ArmySize", 0, g_iniPath), 1750);
	menu_change_by(M_JEN_ARMY, 1); CHECK_EQ(g_jenArmy, 2000); menu_num_set(M_JEN_ARMY, 1750); menu_change_by(M_JEN_ARMY, -1); CHECK_EQ(g_jenArmy, 1500);
	t_type("3"); menu_key(VK_RETURN); CHECK_EQ(g_jenArmy, ARMY_MIN); t_type("999999"); menu_key(VK_RETURN); CHECK_EQ(g_jenArmy, ARMY_MAX);
	t_type("777"); menu_key(VK_ESCAPE); CHECK_EQ(g_jenArmy, ARMY_MAX); CHECK(g_menuOpen);
	menu_type_number(M_JEN_ARMY); menu_key(VK_BACK); menu_key(VK_RETURN); CHECK_EQ(g_jenArmy, ARMY_MAX / 10);   // Backspace: what is there, shortened
	menu_type_number(M_JEN_ARMY); for (int i = 0; i < 9; i++) menu_key(VK_BACK); menu_key(VK_RETURN); CHECK_EQ(g_jenArmy, ARMY_MAX / 10);   // emptied: as it was
	CHECK(menu_num_set(M_JEN_RESMUL, 4)); CHECK_EQ(g_jenResMul, 4); CHECK(g_jenUncap);
	CHECK(menu_num_set(M_JEN_POP, 2345)); CHECK_EQ(g_jenPop, 2300); CHECK(menu_num_set(M_JEN_POP, 0)); CHECK_EQ(g_jenPop, 0);
	g_garSel = 4; CHECK(menu_num_set(M_GMEN, 733)); CHECK_EQ(g_garMen[4], 733); CHECK(g_garOwn);
	g_unitSel = 1; CHECK(menu_num_set(M_JEN_STAT + US_MELEE, 17)); CHECK_EQ(g_unitSet[1][US_MELEE], 17);
	CHECK(menu_num_set(M_JEN_STAT + US_MELEE, unit_orig(1, US_MELEE))); CHECK_EQ(g_unitSet[1][US_MELEE], -1);   // the original's: the game's own
	int lo, hi, now; CHECK(!menu_num(M_JEN_STAT + US_SPEED, &lo, &hi, &now)); CHECK(!menu_num(M_JEN, &lo, &hi, &now));
	g_unitSel = 0; CHECK(!menu_num(M_JEN_STAT + US_RANGE, &lo, &hi, &now));   // (peasants have none)
	*(int *)0x00553030 = 1; CHECK(!menu_num_set(M_JEN_ARMY, 500)); CHECK_EQ(g_jenArmy, ARMY_MAX / 10); *(int *)0x00553030 = 0;   // the host's
	t_window_reset(); g_back = back;
	t_shipped_settings();
}
/* A row's left arrow undoes its right one, on every row and from every choice. */
TEST(window_rows_step_back)
{
	*(int *)0x00553030 = 0;
	for (int i = 0; i < M_COUNT; i++) {
		if (!menu_steps(i) || i == M_CREST_PICK || i == M_TUTORIAL) continue;   // (the tutorial's calls the game: play-tested)
		t_shipped_settings(); g_garOwn = i != M_GARRISON;   // (a size stepped turns own sizes on)
		for (int k = 0; k < 4; k++) {
			char a[96], b[96]; BOOL r;
			menu_value(i, a, sizeof a, &r); menu_change_by(i, 1); menu_change_by(i, -1); menu_value(i, b, sizeof b, &r);
			if (strcmp(a, b)) printf("    %s: %s, then %s\n", kMenuLabel[i], a, b);
			CHECK(!strcmp(a, b));
			menu_change_by(i, 1);
		}
	}
	CHECK_EQ(g_menuDir, 1);
	t_shipped_settings();
}
