/* t_hooks.c - tier 3: the patch's start-up (install) on a real Lords2.exe copied into the fake memory. Our own code.
 * Included by tests.c, last. Needs a copy of the game's exe (tests\run.ps1 -GameExe, or L2HD_GAME_EXE): it is read,
 * never changed, and nothing of it goes into the repository. Without one these tests say so and pass.
 *
 * - every hook site holds the code the patch expects and every hook goes in, with Wide=0 and Wide=1;
 * - a trampoline (o_*) left NULL in a mode is never called, unguarded, from code that runs without its hook: the
 *   1.4.0 crash, where every yes/no box in 4:3 called o_yesno_draw (only made with the wide hooks) through
 *   yesno_keep. */

static BOOL t_map_game(void)
{
	const char *path = getenv("L2HD_GAME_EXE");
	if (!path || !*path) { printf("    skipped: no game exe given (tests\\run.ps1 -GameExe <copy of Lords2.exe>)\n"); return FALSE; }
	FILE *f = fopen(path, "rb");
	if (!f) { printf("    skipped: can't read %s\n", path); return FALSE; }
	fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
	BYTE *b = malloc(n);
	BOOL ok = b && fread(b, 1, n, f) == (size_t)n;
	fclose(f);
	IMAGE_NT_HEADERS *nt = ok && n > 0x400 ? (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew) : NULL;
	if (!nt || nt->Signature != IMAGE_NT_SIGNATURE || nt->OptionalHeader.ImageBase != 0x00400000 ||
		nt->OptionalHeader.SizeOfImage > 0x001e9000) {
		printf("    skipped: %s is not the game's exe\n", path); free(b); return FALSE;
	}
	BYTE *base = (BYTE *)0x00400000;
	memset(base, 0, nt->OptionalHeader.SizeOfImage);
	memcpy(base, b, nt->OptionalHeader.SizeOfHeaders);
	IMAGE_SECTION_HEADER *s = IMAGE_FIRST_SECTION(nt);
	for (int i = 0; i < nt->FileHeader.NumberOfSections; i++, s++) {
		DWORD raw = min(s->SizeOfRawData, s->Misc.VirtualSize ? s->Misc.VirtualSize : s->SizeOfRawData);
		if (s->PointerToRawData + raw <= (DWORD)n) memcpy(base + s->VirtualAddress, b + s->PointerToRawData, raw);
	}
	free(b);
	t_gameModule = (HMODULE)base;
	return TRUE;
}
static void t_unmap_game(void) { t_gameModule = NULL; memset((void *)0x00400000, 0, 0x00410000 - 0x00400000); }

static long t_log_size(void) { FILE *f = fopen(g_logPath, "rb"); if (!f) return 0; fseek(f, 0, SEEK_END); long n = ftell(f); fclose(f); return n; }
static char *t_log_since(long at)
{
	FILE *f = fopen(g_logPath, "rb");
	if (!f) return calloc(1, 1);
	fseek(f, 0, SEEK_END); long n = ftell(f) - at; fseek(f, at, SEEK_SET);
	char *s = calloc(1, n > 0 ? n + 1 : 1);
	if (n > 0) fread(s, 1, n, f);
	fclose(f);
	return s;
}
static int t_count_lines(const char *log, const char *what)   // prints them
{
	int k = 0;
	for (const char *p = strstr(log, what); p; p = strstr(p + 1, what)) {
		const char *a = p; while (a > log && a[-1] != '\n') a--;
		const char *e = strchr(p, '\n'); int len = e ? (int)(e - a) : (int)strlen(a);
		printf("    log: %.*s\n", len > 160 ? 160 : len, a);
		k++;
	}
	return k;
}

/* The last install's trampolines (make_trampoline: a VirtualAlloc each, 64 KB of address space): freed before the
 * next install, or a run of a few hundred installs fills the 32-bit test process (malloc of the exe then fails, a
 * "not the game's exe" skip, or a trampoline does, a hook "failed"). Only an allocation's own executable base. */
static void t_free_tramps(void)
{
	for (int i = 0; i < (int)(sizeof t_tramps / sizeof *t_tramps); i++) {
		if (!strcmp(t_tramps[i].name, "o_setup_call")) continue;
		for (int k = 0; k < t_tramps[i].n; k++) {
			void *p = t_tramps[i].p[k];
			MEMORY_BASIC_INFORMATION m;
			if (p && VirtualQuery(p, &m, sizeof m) == sizeof m && m.AllocationBase == p && m.Type == MEM_PRIVATE &&
				m.State == MEM_COMMIT && m.Protect == PAGE_EXECUTE_READWRITE) VirtualFree(p, 0, MEM_RELEASE);
		}
	}
}
/* The patch's start-up on the copied exe with Wide=wide; the log lines it wrote. NULL: no exe (skipped). */
static char *t_install_with(int wide, const char *debug, BOOL *wideOn)
{
	if (!t_map_game()) return NULL;
	char ini[256];
	snprintf(ini, sizeof ini, "[Display]\r\nWide=%d\r\nBattleZoom=1\r\n[Multiplayer]\r\nMpLogs=0\r\n[Debug]\r\nRemote=0\r\n%s", wide, debug);
	t_write("lords2hd.ini", ini, strlen(ini));
	read_settings();
	t_free_tramps();
	for (int i = 0; i < (int)(sizeof t_tramps / sizeof *t_tramps); i++)
		if (strcmp(t_tramps[i].name, "o_setup_call")) memset(t_tramps[i].p, 0, t_tramps[i].n * sizeof(void *));
	g_chaseHookFailed = FALSE; g_dmapOn = FALSE;
	g_off = 0; g_frameW = GAME_W; g_frameH = GAME_H; g_extra = 0;
	if (!known_build()) { printf("    skipped: not the GOG build the patch was made for\n"); t_unmap_game(); return NULL; }
	long at = t_log_size();
	install();
	*wideOn = g_off > 0;
	return t_log_since(at);
}
static char *t_install(int wide, BOOL *wideOn) { return t_install_with(wide, "", wideOn); }

TEST(hooks_moved_exe_is_not_patched)   // Mandatory ASLR loaded Lords2.exe away from 0x00400000: no hooks, no fixed reads
{
	if (!t_map_game()) return;
	BOOL here = known_build();
	if (!here) { printf("    skipped: not the GOG build the patch was made for\n"); t_unmap_game(); return; }
	CHECK(!exe_moved());
	// The same headers somewhere else, the game's code still at its old address: by the headers and LOAD_FILE alone
	// it would pass, so only the base-address check refuses it.
	BYTE *moved = VirtualAlloc(NULL, 0x1000, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
	REQUIRE(moved != NULL);
	memcpy(moved, (BYTE *)0x00400000, 0x1000);
	t_gameModule = (HMODULE)moved;
	CHECK(exe_moved());
	CHECK(!known_build());
	VirtualFree(moved, 0, MEM_RELEASE);
	t_unmap_game();
}

TEST(hooks_battle_log_goes_in)   // [Debug] BattleLog=1: its own hooks too, the computer AI's group tick among them
{
	BOOL on;
	char *log = t_install_with(0, "BattleLog=1\r\n", &on);
	if (!log) return;
	CHECK_EQ(t_count_lines(log, "not hooked"), 0);
	CHECK_EQ(t_count_lines(log, "battle log on"), 1);
	CHECK(o_group_tick != NULL);
	CHECK(o_path_search != NULL);
	free(log);
	t_unmap_game();
}

TEST(hooks_all_go_in_4_3)
{
	BOOL on;
	char *log = t_install(0, &on);
	if (!log) return;
	CHECK_EQ(t_count_lines(log, "not hooked"), 0);
	CHECK_EQ(t_count_lines(log, "import not found"), 0);
	CHECK(!on);
	for (int f = 0; f < BF_COUNT; f++) CHECK(g_bfOk[f]);   // every battle fix can be switched in F10
	CHECK(o_yesno_open != NULL);                            // the Esc-twice yes/no fix in 4:3 too
	CHECK(o_qty_buttons != NULL);                           // Shift/Ctrl clicks on the quantity arrows
	CHECK_EQ(*(BYTE *)0x00472f20, 0x75);                    // Jen With a B's Mods on by default: messages kept up
	CHECK(g_rationHooked && g_jenMods);
	CHECK(g_lsiegeOk && g_canSiege);                       // Enemy sieges: their five hooks and the garrison fix's
	CHECK(g_canMarch && g_fixMarch && o_turn_marches != NULL);   // the march fix: halfway steps, the turn's end
	CHECK(g_canMercs && g_fixMercs && o_combine != NULL);        // the mercenary fix
	free(log);
	t_unmap_game();
}

TEST(hooks_path_counters_fix)   // [Game] PathCountersFix: Path_Search clears all 6400 step counters, single player only
{
	BOOL on;
	char *log = t_install(0, &on);
	if (!log) return;
	CHECK_EQ(t_count_lines(log, "path counters fix on"), 1);   // on as shipped
	free(log);
	// the site in the game's exe: push 1000h; push 4F6470h; call FUN_004b3e51 (which clears that many BYTES)
	BYTE *at = (BYTE *)0x004709de;
	CHECK_EQ(at[0], 0x68); CHECK_EQ(*(DWORD *)(at + 1), 0x1000);
	CHECK_EQ(at[5], 0x68); CHECK_EQ(*(DWORD *)(at + 6), 0x004f6470);
	CHECK_EQ(at[10], 0xE8); CHECK_EQ(*(DWORD *)(at + 11) + 0x004709ed, 0x004b3e51);
	CHECK_EQ(0x004f6470 + 80 * 80, 0x004f7d70);   // all 80 x 80 counters, up to the next global the search writes
	// switched only at a battle's start, and never in a multiplayer game
	int mp = *(int *)0x00553030;
	g_fixPathCounters = TRUE;
	*(int *)0x00553030 = 0; battle_reset(); CHECK_EQ(*(DWORD *)(at + 1), 0x1900);
	*(int *)0x00553030 = 1; battle_reset(); CHECK_EQ(*(DWORD *)(at + 1), 0x1000);
	*(int *)0x00553030 = 0; g_fixPathCounters = FALSE; battle_reset(); CHECK_EQ(*(DWORD *)(at + 1), 0x1000);
	*(DWORD *)(at + 1) = 0x1234; CHECK(!pathcounters_apply(TRUE)); CHECK_EQ(*(DWORD *)(at + 1), 0x1234);   // not the code we know: left alone
	*(DWORD *)(at + 1) = 0x1000;
	*(int *)0x00553030 = mp;
	t_unmap_game();
}

TEST(hooks_all_go_in_widescreen)
{
	BOOL on;
	char *log = t_install(1, &on);
	if (!log) return;
	CHECK_EQ(t_count_lines(log, "not hooked"), 0);
	CHECK_EQ(t_count_lines(log, "import not found"), 0);
	CHECK_EQ(t_count_lines(log, "wide mode off"), 0);       // every pitch, frame and y*640 site as expected
	if (t_count_lines(log, "is not wider than 4:3")) printf("    (this PC's monitor is 4:3: the wide hooks weren't tried)\n");
	else CHECK(on);
	free(log);
	t_unmap_game();
}

TEST(hooks_jen_fixes_go_in)   // Jen With a B's Mods (on by default): the ration and multiplayer message fixes
{
	BOOL on;
	char *log = t_install(0, &on);
	if (!log) return;
	CHECK_EQ(t_count_lines(log, "Jen With a B's Mods on; ration fix on"), 1);
	CHECK_EQ(t_count_lines(log, "multiplayer message fix on"), 1);
	CHECK_EQ(*(BYTE *)0x0044e4a2, 0xE9);                   // jumps to ration_stub
	CHECK_EQ(*(DWORD *)0x0044e4a3 + 0x0044e4a7, (DWORD)ration_stub);
	CHECK_EQ(*(BYTE *)0x0044e4a7, 0x90); CHECK_EQ(*(BYTE *)0x0044e4a8, 0x90);
	static const BYTE keep[] = { 0x75, 0x35, 0x90, 0x90, 0x90, 0x90 };
	CHECK(memcmp((BYTE *)0x00472f20, keep, sizeof keep) == 0);
	CHECK_EQ(0x00472f22 + 0x35, 0x00472f13 + 6 + 0x3e);    // where kind 14's je goes (0x472f13: je +3Eh)
	CHECK_EQ(*(WORD *)0x00472f13, 0x840F);
	CHECK_EQ(*(DWORD *)0x00472f15, 0x3e);
	// the other mods: every site holds what they expect in the game's exe (code and data), the hooks in
	for (int j = 0; j < JC_COUNT; j++) CHECK(g_jcOk[j]);
	for (int j = 0; j < JE_COUNT; j++) { if (!g_jeOk[j]) printf("    Jen mod %d not in with the game's exe\n", j); CHECK(g_jeOk[j]); }
	for (int u = 0; u < UNITS; u++) {   // each unit's ranged defence in its own type's battle set-up handler (0x4d9140 + 4 type)
		int type = kUnitAuto[u];
		DWORD fn = *(const DWORD *)(0x004d9140 + 4 * type), end = type < 6 ? *(const DWORD *)(0x004d9140 + 4 * (type + 1)) : fn + 0xd9;
		CHECK(kUnitRdefAt[u] > fn && kUnitRdefAt[u] < end); CHECK_EQ(kUnitMelee[u], type);
		CHECK_EQ(kUnitCost[u], type - 1);   // the weapons: type - 1
	}
	for (int h = 0; h < JEN_HOOKS; h++) {
		CHECK_EQ(*(BYTE *)kJenHooks[h].at, 0xE9);
		CHECK_EQ(*(DWORD *)(kJenHooks[h].at + 1) + kJenHooks[h].at + 5, (DWORD)kJenHooks[h].stub);
		for (int i = 5; i < kJenHooks[h].n; i++) CHECK_EQ(*(BYTE *)(kJenHooks[h].at + i), 0x90);
	}
	CHECK_EQ(*(DWORD *)0x004a97c4, ARMY_SIZE); CHECK_EQ(*(DWORD *)0x004aa1b5, ARMY_SIZE); CHECK_EQ(*(DWORD *)RES_CAP_AT, RES_CAP);
	CHECK_EQ(*(BYTE *)0x00448f83, 0x0F);                   // shipped: the game's own
	free(log);
	t_unmap_game();
}

TEST(hooks_menu_bar_mods_and_hd)   // the menu bar: Help named Mods (Mod Menu first) while Jen With a B's Mods is on, and HD
{
	BOOL on;
	char *log = t_install(0, &on);
	if (!log) return;
	CHECK_EQ(t_count_lines(log, "menu bar: File, Options, Help, Mods"), 1);
	CHECK(g_barOk);
	static const DWORD sites[4] = { 0x0041a0bf, 0x00430010, 0x004314d5, 0x00431911 };
	for (int i = 0; i < 4; i++) { CHECK_EQ(*(BYTE *)(sites[i] - 2), BAR_TITLES); CHECK_EQ(*(DWORD *)sites[i], (DWORD)g_bar); }
	static const DWORD texts[4] = { 0x0040c6b6, 0x0040c6e2, 0x0040c86e, 0x0040c89f };
	for (int i = 0; i < 4; i++) CHECK_EQ(texts[i] + 5 + *(int *)(texts[i] + 1), (DWORD)menu_text);
	CHECK_EQ(0x0040c632 + 5 + *(int *)0x0040c633, (DWORD)menu_text_find);
	CHECK_EQ(*(BYTE *)0x0040c6fc, BAR_GAP);
	CHECK_EQ(*(BYTE *)(BAR_BOX_ADD + 2), 1);
	CHECK_EQ(BAR_DRAW_CALL + 5 + *(int *)(BAR_DRAW_CALL + 1), (DWORD)menu_bar_draw);
	CHECK(g_jenMods);
	// in a battle (no lords' shields on the bar): File, Options, Help (the game's), Mods, HD
	*(int *)0x0057c8fc = 1; g_bar[0].x = 10;
	CHECK_EQ(menu_bar_layout(), 5);
	CHECK_EQ(g_bar[0].text, 1); CHECK_EQ(g_bar[1].text, 2); CHECK_EQ(g_bar[2].text, TXT_HELP); CHECK_EQ(g_bar[3].text, TXT_MODS); CHECK_EQ(g_bar[4].text, TXT_HD);
	CHECK_EQ((DWORD)g_bar[2].items, 0x004dc3d0); CHECK_EQ(g_bar[2].count, 7);
	CHECK(menu_bar_text(TXT_HELP, 0) == NULL);                // Help keeps its name
	CHECK(g_bar[3].items == g_modsItems && g_bar[3].count == MODS_LINES && g_modsItems[6].fn == bar_mods6 && g_modsItems[6].y == 120);
	CHECK(!strcmp(menu_bar_text(TXT_MODS, 0), "Mods"));
	CHECK(!strcmp(menu_bar_text(TXT_MODS, 3), "Building Mods")); CHECK(!strcmp(menu_bar_text(TXT_MODS, 7), "Fixes"));
	CHECK(!strcmp(menu_bar_text(TXT_HD, 0), "HD"));
	CHECK(!strcmp(menu_bar_text(TXT_HD, 3), "Quality of life"));
	CHECK(!strcmp(menu_bar_text(TXT_HD, 4), "System")); CHECK(!strcmp(menu_bar_text(TXT_HD, 5), "Battles"));
	CHECK(g_barHd.items == g_hdItems && g_barHd.count == HD_LINES && HD_LINES == 5);
	CHECK(g_hdItems[4].fn == bar_hd4 && g_hdItems[4].y == 80);
	// the 4:3 county map (the shields from x 270): Help named Mods, Mod Menu first, then HD; the fifth unclickable
	*(int *)0x0057c8fc = 0;
	CHECK_EQ(menu_bar_layout(), 4);
	CHECK_EQ(g_bar[2].text, TXT_HELP); CHECK_EQ(g_bar[3].text, TXT_HD);
	CHECK(g_bar[2].items == g_helpItems && g_bar[2].count == 8);
	CHECK(g_helpItems[0].fn == bar_mod_menu);
	CHECK_EQ((DWORD)g_helpItems[7].fn, 0x00434d60);          // the game's About, last
	CHECK_EQ(g_helpItems[7].y, 140);
	CHECK(!strcmp(menu_bar_text(TXT_HELP, 0), "Mods"));
	CHECK(!strcmp(menu_bar_text(TXT_HELP, TXT_MOD_MENU), "Mod Menu"));
	CHECK(menu_bar_text(TXT_HELP, 7) == NULL);                // About: the game's own text
	CHECK(g_bar[4].x >= g_bar[4].xEnd);
	g_bar[0].x = 10 - 104;                                    // the wide county map (16:9): room for all five
	CHECK_EQ(menu_bar_layout(), 5);
	CHECK(MENU_FIRST_X == g_bar[0].x && g_bar[0].x == 10 - 104);
	g_bar[0].x = 10;
	g_jenMods = FALSE;                                        // off: the game's three and HD, everywhere
	CHECK_EQ(menu_bar_layout(), 4);
	CHECK_EQ((DWORD)g_bar[2].items, 0x004dc3d0); CHECK_EQ(g_bar[3].text, TXT_HD);
	CHECK(menu_bar_text(TXT_HELP, 0) == NULL);
	*(int *)0x0057c8fc = 1;
	CHECK_EQ(menu_bar_layout(), 4);
	g_jenMods = TRUE; *(int *)0x0057c8fc = 0;
	*(void **)0x00522cac = &g_bar[2];                         // a list open: the layout stays
	*(int *)0x0057c8fc = 1; CHECK_EQ(menu_bar_layout(), 4); *(int *)0x0057c8fc = 0;
	*(void **)0x00522cac = NULL;
	// HD > Quality of life: the panel opens at that tab once the button is up, a few frames on
	Surface *back = g_back; g_back = NULL;
	BOOL remote = g_remote; g_remote = TRUE; g_lbDown = TRUE;
	g_menuOpen = FALSE;
	bar_hd2();
	for (int i = 0; i < 6; i++) menu_pending_tick();
	CHECK(!g_menuOpen);                                       // the button still down
	g_lbDown = FALSE;
	for (int i = 0; i < 6; i++) menu_pending_tick();
	CHECK(g_menuOpen && !g_menuMods); CHECK_EQ(g_menuTab, 2);
	menu_toggle();
	bar_hd3();                                                // HD > System: the F10 panel's fourth tab
	for (int i = 0; i < 6; i++) menu_pending_tick();
	CHECK(g_menuOpen && !g_menuBattle && !g_menuMods); CHECK_EQ(g_menuTab, TAB_SYSTEM);
	menu_toggle();
	bar_hd4();                                                // HD > Battles: the battle settings panel
	for (int i = 0; i < 6; i++) menu_pending_tick();
	CHECK(g_menuOpen && g_menuBattle); CHECK_EQ(g_menuTab, TAB_BATTLES);
	menu_toggle();
	bar_mod_menu();                                           // (Help as) Mods > Mod Menu: the Jen With a B's Mods panel
	for (int i = 0; i < 6; i++) menu_pending_tick();
	CHECK(g_menuOpen && g_menuMods);
	menu_toggle();
	bar_mods2();                                              // Mods > Building Mods: that tab
	for (int i = 0; i < 6; i++) menu_pending_tick();
	CHECK(g_menuOpen && g_menuMods); CHECK_EQ(g_menuTab, TAB_BUILDINGS);
	menu_toggle();
	bar_mods6();                                              // Mods > Fixes, the last line: the last tab
	for (int i = 0; i < 6; i++) menu_pending_tick();
	CHECK(g_menuOpen && g_menuMods); CHECK_EQ(g_menuTab, TAB_FIXES);
	menu_toggle();
	g_menuMods = g_menuBattle = FALSE; g_menuTab = 0; g_remote = remote; g_back = back;
	free(log);
	t_unmap_game();
}

TEST(jen_reset_all_to_default)
{
	t_shipped_settings();
	menu_change(M_JEN_RATION); menu_change(M_JEN_FIELDS); menu_change(M_JEN_DOOR_IN); menu_change(M_JEN_WORK);
	menu_change(M_JEN_GARRISON); menu_change(M_JEN_DESIGN + 4);
	menu_change(M_JEN_SPEED); menu_change(M_JEN_PLAGUE); menu_change(M_JEN_POP); menu_change(M_JEN_RESMUL); menu_change(M_JEN_ARMY);
	menu_change(M_JEN_ICONS); menu_change(M_JEN_STAT + US_MELEE); menu_change(M_JEN_COST + UC_BUY - UNIT_STATS);
	CHECK(!g_fixRation && !g_jenFieldLoss && g_jenGarrison && g_jenDesign[4]);
	CHECK(g_jenSpeed && g_jenPlague && g_jenPop && g_jenUncap && g_jenResMul == 2 && g_jenArmy == 2000 && g_jenIcons);
	CHECK(g_unitSet[g_unitSel][US_MELEE] > 0 && g_unitSet[g_unitSel][UC_BUY] > 0);
	menu_reset_jen();
	CHECK(!g_jenSpeed && !g_jenPlague && !g_jenPop && !g_jenUncap && g_jenResMul == 1 && g_jenArmy == ARMY_SIZE && !g_jenIcons);
	for (int u = 0; u < UNITS; u++) for (int s = 0; s < US_COUNT; s++) CHECK_EQ(g_unitSet[u][s], -1);
	{ char k[48]; snprintf(k, sizeof k, "%sMeleeStrength", kUnitKey[g_unitSel]); CHECK_EQ((int)GetPrivateProfileIntA("Units", k, -7, g_iniPath), -7); }
	CHECK(g_fixRation && g_mpMsgFix && g_jenFieldLoss && g_jenPillage && !g_jenGarrison);
	CHECK_EQ(g_jenDoorIn, DOOR_IN); CHECK_EQ(g_jenDoorOut, DOOR_OUT); CHECK_EQ(g_jenWork, RECLAIM_WORK); CHECK_EQ(g_jenMen, RECLAIM_MEN);
	for (int k = 0; k < 5; k++) CHECK_EQ(g_jenDesign[k], 0);
	char v[32];
	GetPrivateProfileStringA("Game", "RoyalCastleDesign", "?", v, sizeof v, g_iniPath); CHECK(!strcmp(v, "Original"));
	CHECK_EQ(GetPrivateProfileIntA("Game", "RationFix", 0, g_iniPath), 1);
	CHECK_EQ(GetPrivateProfileIntA("Game", "InnerDoor", 0, g_iniPath), DOOR_IN);
	CHECK(g_jenMods);                                         // the switch itself stays
	for (int i = M_JEN_RATION; i <= M_JEN_COST_LAST; i++) CHECK(menu_desc(i, 0) != NULL && menu_desc(i, 1) != NULL); // every row described (the Mods panel's)
	t_shipped_settings();
}

/* ---- the 1.4.0 crash: a NULL trampoline called from code that runs without its hook ---- */

static BOOL t_ident(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_'; }
static const char *t_line_start(const char *src, const char *p) { while (p > src && p[-1] != '\n') p--; return p; }
/* The function a position in the source is in: its header line ("static ... name(" at the start of a line, not a
 * prototype). Writes its name; returns the header's position. */
static const char *t_enclosing(const char *src, const char *p, char *name, int n)
{
	for (const char *l = t_line_start(src, p); l > src; l = t_line_start(src, l - 1)) {
		if (strncmp(l, "static ", 7) && strncmp(l, "BOOL WINAPI ", 12) && strncmp(l, "HRESULT WINAPI ", 15)) continue;
		const char *e = strchr(l, '\n'), *paren = strchr(l, '(');
		if (!paren || (e && paren > e)) continue;
		const char *last = e ? e - 1 : l + strlen(l) - 1;
		while (last > l && (*last == '\r' || *last == ' ')) last--;
		if (*last == ';') continue;                 // a prototype or a variable
		const char *a = paren; while (a > l && a[-1] == ' ') a--;
		const char *b = a; while (b > l && t_ident(b[-1])) b--;
		int k = (int)(a - b); if (k >= n) k = n - 1;
		memcpy(name, b, k); name[k] = 0;
		return l;
	}
	name[0] = 0;
	return src;
}
static BOOL t_called_directly(const char *src, const char *fn)   // fn( anywhere but its own header and prototypes
{
	size_t n = strlen(fn);
	for (const char *p = strstr(src, fn); p; p = strstr(p + 1, fn)) {
		if ((p > src && t_ident(p[-1])) || p[n] != '(') continue;
		const char *l = t_line_start(src, p);
		if (!strncmp(l, "static ", 7)) continue;
		return TRUE;
	}
	return FALSE;
}
/* Calls of trampoline tr (NULL in this mode) not guarded by a check of it, in functions the patch calls itself. */
static int t_unguarded(const char *src, const char *tr, int wide)
{
	size_t n = strlen(tr);
	int bad = 0;
	for (const char *p = strstr(src, tr); p; p = strstr(p + 1, tr)) {
		if ((p > src && t_ident(p[-1])) || t_ident(p[n])) continue;
		const char *q = p + n;
		if (*q == '[') { while (*q && *q != ']') q++; if (*q) q++; }
		if (*q != '(') continue;                    // not a call
		char fn[64];
		const char *h = t_enclosing(src, p, fn, sizeof fn);
		if (!fn[0] || !t_called_directly(src, fn)) continue;   // runs only from the game, through its hook
		char g[5][80];
		snprintf(g[0], 80, "if (%s)", tr); snprintf(g[1], 80, "if (!%s)", tr); snprintf(g[2], 80, "%s ?", tr);
		snprintf(g[3], 80, "%s &&", tr); snprintf(g[4], 80, "!%s ||", tr);
		BOOL guarded = FALSE;
		for (int k = 0; k < 5 && !guarded; k++) { const char *x = strstr(h, g[k]); guarded = x && x < p; }
		if (guarded) continue;
		const char *l = t_line_start(src, p);
		int line = 1; for (const char *c = src; c < l; c++) if (*c == '\n') line++;
		printf("    Wide=%d: %s is NULL, and %s (which the patch calls itself) calls it unguarded at lords2hd.c:%d\n", wide, tr, fn, line);
		bad++;
	}
	return bad;
}
static int t_null_calls(int wide)
{
	BOOL on;
	char *log = t_install(wide, &on);
	if (!log) return -1;
	free(log);
	char *src = t_slurp("hd\\lords2hd.c");
	int bad = 0, nulls = 0;
	for (int i = 0; i < (int)(sizeof t_tramps / sizeof *t_tramps); i++)
		for (int k = 0; k < t_tramps[i].n; k++)
			if (!t_tramps[i].p[k]) { nulls++; bad += t_unguarded(src, t_tramps[i].name, wide); break; }
	printf("    Wide=%d: %d trampolines NULL after start-up\n", wide, nulls);
	free(src);
	t_unmap_game();
	return bad;
}
/* The game's march tick, FUN_00465d28, run on the copied exe for army 10 halfway into a step on square (12,12).
 * Mid-step the game handed its direction check two locals it never set; whatever an earlier call left in them (12,12
 * in a saved game) made the check say "already there", and the march ended with the step half done: the army
 * stuck for good, drawn half a square away from where a click picks it.
 * The stack under the call is filled with 12s here, so the old code meets those leftovers every time. */
__attribute__((naked)) static void t_march_tick_stale12(void)
{
	__asm__("pushl %edi\n\t" "leal -0x84(%esp), %edi\n\t" "movl $32, %ecx\n\t" "movl $0x0c, %eax\n\t" "cld\n\t" "rep stosl\n\t"
		"popl %edi\n\t" "movl $0x00465d28, %eax\n\t" "call *%eax\n\t" "ret");
}
static void t_army_half_step(int a, int b)   // army 10, the one the tick is for, one tick into a step onto (a,b)
{
	*(int *)0x005533e8 = 10;
	ARMY_B(10, 0x0052f0ba) = (BYTE)a; ARMY_B(10, 0x0052f0bb) = (BYTE)b;
	ARMY_B(10, 0x0052f0b9) = 4;                 // facing
	ARMY_B(10, 0x0052f1f9) = 1;                 // step 1 of 16
	ARMY_B(10, 0x0052f1fa) = 0;
	ARMY_B(10, 0x0052f1fb) = 0;                 // not at rest
	ARMY_B(10, 0x0052f1fc) = 2;                 // marching
	ARMY_B(10, 0x0052f1fd) = 1;                 // on a road: a step every tick
	ARMY_B(10, 0x0052f200) = 0;
}
TEST(hooks_march_finishes_a_step_on_any_square)
{
	BOOL on;
	char *log = t_install(0, &on);
	if (!log) return;
	free(log);
	DWORD old;
	REQUIRE(VirtualProtect((void *)0x00401000, 0x000e8000, PAGE_EXECUTE_READWRITE, &old));   // the game's code, to run it
	t_army_half_step(12, 12);
	t_march_tick_stale12();
	CHECK_EQ(ARMY_B(10, 0x0052f1fc), 2);        // still marching
	CHECK_EQ(ARMY_B(10, 0x0052f1f9), 3);        // the step goes on
	CHECK_EQ(ARMY_B(10, 0x0052f200), 0);
	CHECK_EQ(ARMY_B(10, 0x0052f0b9), 4);        // facing as it was
	for (int i = 0; i < 6; i++) t_march_tick_stale12();
	CHECK_EQ(ARMY_B(10, 0x0052f1f9), 15);
	t_march_tick_stale12();                     // step 16: arrived, at rest on its square
	CHECK_EQ(ARMY_B(10, 0x0052f1f9), 0);
	CHECK_EQ(ARMY_B(10, 0x0052f1fb) & 1, 1);
	// at rest the jump still goes to the game's own code: no route left, so its march ends there
	ARMY_B(10, 0x0052f204) = 15;                // moves allowed
	ARMY_B(10, 0x0052f0b6) = 1;                 // (no new route asked for)
	ARMY_B(10, 0x0052f1fb) = 1; ARMY_B(10, 0x0052f1fc) = 2; ARMY_B(10, 0x0052f0cc) = 0;
	t_march_tick_stale12();
	CHECK_EQ(ARMY_B(10, 0x0052f1fc), 0);
	CHECK_EQ(ARMY_B(10, 0x0052f200), 1);
	CHECK_EQ(ARMY_B(10, 0x0052f1f9), 0);
	// MarchFix=0, and a multiplayer game without the host's rule: the game's own (the army stuck)
	g_fixMarch = FALSE;
	t_army_half_step(12, 12);
	t_march_tick_stale12();
	CHECK_EQ(ARMY_B(10, 0x0052f1fc), 0); CHECK_EQ(ARMY_B(10, 0x0052f1f9), 1);
	g_fixMarch = TRUE; MP_SESSION = 1;
	t_army_half_step(12, 12);
	t_march_tick_stale12();
	CHECK_EQ(ARMY_B(10, 0x0052f1fc), 0); CHECK_EQ(ARMY_B(10, 0x0052f1f9), 1);
	MP_SESSION = 0;
	t_unmap_game();
}

TEST(hooks_no_null_trampoline_called_4_3) { int bad = t_null_calls(0); if (bad >= 0) CHECK_EQ(bad, 0); }
TEST(hooks_no_null_trampoline_called_widescreen) { int bad = t_null_calls(1); if (bad >= 0) CHECK_EQ(bad, 0); }

// The game's own rules for moat tiles: where three arms meet, the tile shows water in a corner only if it is there.
static int t_mm_tile(const BYTE *rules, const char *nb)   // FUN_0046c2de
{
	for (int r = 0; r < 0x31; r++) {
		int i = 0;
		for (; i < 8; i++) if (rules[r * 12 + i] != 2 && rules[r * 12 + i] != nb[i] - '0') break;
		if (i == 8) return rules[r * 12 + 8];
	}
	return -1;
}
TEST(moat_tiles_where_three_arms_meet)
{
	BYTE rules[0x31 * 12];
	if (!t_map_game()) return;
	memcpy(rules, (const void *)0x004d7610, sizeof rules);
	t_unmap_game();
	REQUIRE(t_mm_tile(rules, "00101010") == 0xcc);    // moat E, S and W, both corners dry: the game's tile had water SW
	CHECK(moat_tiles_fix(rules));
	CHECK_EQ(t_mm_tile(rules, "00101010"), 0xcd); CHECK_EQ(t_mm_tile(rules, "10001010"), 0xd0);
	CHECK_EQ(t_mm_tile(rules, "10100010"), 0xd3); CHECK_EQ(t_mm_tile(rules, "10101000"), 0xd6);
	CHECK_EQ(t_mm_tile(rules, "00101110"), 0xcc); CHECK_EQ(t_mm_tile(rules, "00111010"), 0xcb);
	CHECK_EQ(t_mm_tile(rules, "00111110"), 0xa8); CHECK_EQ(t_mm_tile(rules, "11111111"), 0xa0);
	for (int m = 0; m < 256; m++) {   // every set of neighbours still has a tile
		char nb[9] = { 0 };
		for (int i = 0; i < 8; i++) nb[i] = '0' + (m >> i & 1);
		CHECK(t_mm_tile(rules, nb) > 0);
	}
	CHECK(!moat_tiles_fix(rules));   // once only
}
