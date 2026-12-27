/* t_settings.c - the settings: lords2hd.ini, the code's defaults, the F10 panel and the README's table of it. Our own
 * code. Included by tests.c (after t_battle.c, whose kFixSites it uses). The shipped ini, the README and the patch's
 * source are read from the repository the tests were built from. */

static void t_repo(char *out, size_t n, const char *rel) { snprintf(out, n, "%s\\..\\..\\%s", t_exeDir, rel); }
static char *t_slurp(const char *rel)   // a repository file as one string (free it)
{
	char p[MAX_PATH];
	t_repo(p, sizeof p, rel);
	FILE *f = fopen(p, "rb");
	if (!f) return NULL;
	fseek(f, 0, SEEK_END); long n = ftell(f); fseek(f, 0, SEEK_SET);
	char *s = malloc(n + 1);
	if (s) { s[fread(s, 1, n, f)] = 0; }
	fclose(f);
	return s;
}

/* Every setting the patch reads: GetPrivateProfileIntA / GetPrivateProfileStringA calls with a literal section, key and
 * default, from its source. */
typedef struct { char sec[16], key[32], def[32]; BOOL isInt; } t_key;
static int t_scan_keys(t_key *out, int max)
{
	static const char *const files[] = { "hd\\lords2hd.c", "hd\\run_as_admin.h" };
	int n = 0;
	for (int f = 0; f < (int)(sizeof files / sizeof *files); f++) {
		char *src = t_slurp(files[f]);
		if (!src) return -1;
		static const char *const pat[2] = { "GetPrivateProfileIntA(\"", "GetPrivateProfileStringA(\"" };
		for (int k = 0; k < 2; k++)
			for (char *p = strstr(src, pat[k]); p; p = strstr(p + 1, pat[k])) {
				t_key t = { { 0 }, { 0 }, { 0 }, k == 0 };
				const char *q = p + strlen(pat[k]);
				int i = 0;
				while (*q && *q != '"' && i < 15) t.sec[i++] = *q++;
				if (strncmp(q, "\", \"", 4)) continue;
				q += 4; i = 0;
				while (*q && *q != '"' && i < 31) t.key[i++] = *q++;
				if (strncmp(q, "\", ", 3)) continue;
				q += 3; i = 0;
				if (!t.isInt) { if (*q != '"') continue; q++; while (*q && *q != '"' && i < 31) t.def[i++] = *q++; }
				else while (*q && *q != ',' && i < 31) t.def[i++] = *q++;
				BOOL dup = FALSE;
				for (int j = 0; j < n; j++) if (!strcmp(out[j].sec, t.sec) && !strcmp(out[j].key, t.key)) dup = TRUE;
				if (!dup && n < max) out[n++] = t;
			}
		free(src);
	}
	return n;
}
/* Read by the patch but left out of the shipped ini on purpose (and the [Debug], [Tutorial] and [Patch] sections). */
static BOOL t_hidden_key(const t_key *k)
{
	static const char *const hidden[] = {
		"SmoothScroll",   // zoomed-out battles' smooth scrolling: off until its frame rate is fixed
		"FsrFinal",       // FSR's EASU for the final stretch too: for benchmarks
		"FsrSharpness",   // RCAS strength: tuning
		"WindowHeight",   // a window of that height, for testing sizes (described in INSTALL.txt)
	};
	if (!strcmp(k->sec, "Debug") || !strcmp(k->sec, "Tutorial") || !strcmp(k->sec, "Patch")) return TRUE;
	for (int i = 0; i < (int)(sizeof hidden / sizeof *hidden); i++) if (!strcmp(k->key, hidden[i])) return TRUE;
	return FALSE;
}
static BOOL t_shipped(const char *sec, const char *key, char *val, int n)   // the shipped ini's value
{
	char p[MAX_PATH];
	t_repo(p, sizeof p, "hd\\lords2hd.ini");
	GetPrivateProfileStringA(sec, key, "\x01", val, n, p);
	return val[0] != '\x01';
}

TEST(settings_found_in_the_source)
{
	t_key k[128];
	int n = t_scan_keys(k, 128);
	CHECK(n >= 50);                             // (the scan itself works: the patch reads about 60)
	BOOL wide = FALSE, mop = FALSE, runAsAdmin = FALSE;
	for (int i = 0; i < n; i++) {
		if (!strcmp(k[i].key, "Wide") && k[i].isInt && !strcmp(k[i].def, "1")) wide = TRUE;
		if (!strcmp(k[i].sec, "Game") && !strcmp(k[i].key, "MopUpFix")) mop = TRUE;
		if (!strcmp(k[i].key, "RunAsAdmin")) runAsAdmin = TRUE;   // (read in run_as_admin.h)
	}
	CHECK(wide); CHECK(mop); CHECK(runAsAdmin);
}

TEST(settings_every_one_is_in_the_shipped_ini)
{
	t_key k[128];
	int n = t_scan_keys(k, 128), missing = 0;
	for (int i = 0; i < n; i++) {
		char v[64];
		if (t_hidden_key(&k[i]) || t_shipped(k[i].sec, k[i].key, v, sizeof v)) continue;
		printf("    not in hd\\lords2hd.ini: [%s] %s (the code's default %s)\n", k[i].sec, k[i].key, k[i].def);
		missing++;
	}
	CHECK_EQ(missing, 0);
}

TEST(settings_code_defaults_match_the_shipped_ini)
{
	// A player whose ini lacks a key gets the code's default: it must be what the shipped ini (and the README) say.
	t_key k[128];
	int n = t_scan_keys(k, 128), off = 0;
	for (int i = 0; i < n; i++) {
		char v[64];
		if (t_hidden_key(&k[i]) || !t_shipped(k[i].sec, k[i].key, v, sizeof v)) continue;
		BOOL same = k[i].isInt ? atoi(v) == atoi(k[i].def) : !lstrcmpiA(v, k[i].def);
		if (!same) { printf("    [%s] %s: the shipped ini says %s, the code's default is %s\n", k[i].sec, k[i].key, v, k[i].def); off++; }
	}
	CHECK_EQ(off, 0);
}

TEST(settings_without_an_ini_are_the_documented_defaults)
{
	// no lords2hd.ini at all (or keys missing): what the README and INSTALL.txt give as the defaults
	DeleteFileA(g_iniPath);
	read_settings();
	CHECK_EQ(g_upscaleCR, 2);                   // AMD FSR 1 (was Catmull-Rom up to 1.5.1)
	CHECK(g_gpuWanted);                         // the graphics card draws
	CHECK(!g_monClockOn);                       // paced by DWM's refreshes
	CHECK(g_wantWide); CHECK(g_battleZoom);     // widescreen, battle zoom-out
	CHECK_EQ(g_frameLimit, 120);
	CHECK_EQ(g_statsOn, 0);
	CHECK(!g_miniPop);
	CHECK(g_seasons && g_darkTown);             // the seasonal Town Center, its darker look
	CHECK(g_tcOnTop);                           // its peasants in front of its animations
	CHECK(g_blueShield);                        // the blue lord's battle shield is blue
	CHECK_EQ(g_wheelZoom, 1);                   // the wheel zooms a battle's field, up to 2x
	CHECK(g_countyZoom);                        // and the county map out
	CHECK(g_hdScreens && g_hdTiles && g_hdVideos && g_hdText && g_shoreWaves);
	CHECK(g_tutorialOnce && g_wasdOn && g_cycleOn && g_armyPanel && g_letters && g_resounded);
	CHECK_EQ(g_scale, SCALE_SMOOTH);
	CHECK(g_fullscreen);
}

TEST(settings_ini_marks_its_version_for_the_installer)
{
	char v[64];
	CHECK(t_shipped("Patch", "IniVersion", v, sizeof v) && v[0]);   // without it the installer resets the ini
	char *iss = t_slurp("tools\\lords2hd.iss");
	REQUIRE(iss);
	CHECK(strstr(iss, "GetIniString('Patch', 'IniVersion'") != NULL);
	free(iss);
}

/* ================================ the F10 panel */

TEST(f10_every_item_on_one_tab_with_a_label)
{
	int seen[M_COUNT] = { 0 };
	BOOL jen = g_jenMods; g_jenMods = TRUE;      // (off, their pages keep only the switch)
	for (int t = 0; t < MENU_TABS; t++) {
		int n = menu_tab_count(t);
		CHECK(n >= (t != TAB_CONTROLS && t != TAB_PROFILES) && n <= MENU_ROWS);   // (Controls: text only; Profiles: its list)
		CHECK_EQ(kMenuTabItems[t][n], -1);      // ends the tab
		for (int r = 0; r < n; r++) {
			int it = kMenuTabItems[t][r];
			REQUIRE(it >= 0 && it < M_COUNT);
			seen[it]++;
		}
	}
	for (int i = 0; i < M_COUNT; i++) {
		if (seen[i] != 1) printf("    item %d (%s) is on %d tabs\n", i, kMenuLabel[i] ? kMenuLabel[i] : "?", seen[i]);
		CHECK_EQ(seen[i], 1);
		REQUIRE(kMenuLabel[i] && kMenuLabel[i][0]);
		for (int j = 0; j < i; j++) CHECK(strcmp(kMenuLabel[i], kMenuLabel[j]) != 0);
	}
	g_jenMods = jen;
	for (int f = 0; f < BF_COUNT; f++) {        // the Battles switches are in the order of their fixes
		char want[64]; snprintf(want, sizeof want, "GetPrivateProfileIntA(\"Game\", \"%s\", 1,", kBfKey[f]);
		char *src = t_slurp("hd\\lords2hd.c");
		CHECK(src && strstr(src, want));         // and read at start-up under the same name
		free(src);
	}
	static const char *const k18[] = {           // the 1.8.0 battle switches: read at start-up as t_ini18 reads them
		"GetPrivateProfileIntA(\"Display\", \"ArmyBar\", 1,", "GetPrivateProfileIntA(\"Display\", \"StrengthGauge\", 1,",
		"GetPrivateProfileIntA(\"Display\", \"BattleReport\", 1,", "GetPrivateProfileIntA(\"Game\", \"BattleSpeedKeys\", 1,",
		"GetPrivateProfileStringA(\"Game\", \"BattleControls\", \"Classic\",", "GetPrivateProfileIntA(\"Game\", \"PathAStar\", 1,",
		"GetPrivateProfileIntA(\"Game\", \"GroupSpeed\", 1,", "GetPrivateProfileIntA(\"Game\", \"ChokeWait\", 1,",
		"GetPrivateProfileIntA(\"Game\", \"GroupLanes\", 1,",
		"GetPrivateProfileIntA(\"Game\", \"CatapultStop\", 1,", "GetPrivateProfileIntA(\"Game\", \"EngineWait\", 1,", "GetPrivateProfileIntA(\"Game\", \"MoatMud\", 1,", "GetPrivateProfileIntA(\"Game\", \"MopUpArchers\", 0," };
	char *src = t_slurp("hd\\lords2hd.c");
	for (int k = 0; k < (int)(sizeof k18 / sizeof *k18); k++) {
		if (!src || !strstr(src, k18[k])) printf("    not read at start-up: %s\n", k18[k]);
		CHECK(src && strstr(src, k18[k]));
	}
	free(src);
}

/* The 1.8.0 battle switches as start-up takes them from the ini when their hooks go in (the made-up game here has
 * none of those hooks, so install_game_fixes turns A* routes and Mop-Up archers off): the same keys and defaults. */
static void t_ini18(void)
{
	char s[32];
	g_bsKeys = GetPrivateProfileIntA("Game", "BattleSpeedKeys", 1, g_iniPath) != 0;
	GetPrivateProfileStringA("Game", "BattleControls", "Classic", s, sizeof s, g_iniPath);
	g_bcSet = bc_ini_modern(s); g_battleControls = bc_parse(s);
	g_fixAStar = GetPrivateProfileIntA("Game", "PathAStar", 1, g_iniPath) != 0;
	g_fixGroupSpeed = GetPrivateProfileIntA("Game", "GroupSpeed", 1, g_iniPath) != 0;
	g_fixChokeWait = GetPrivateProfileIntA("Game", "ChokeWait", 1, g_iniPath) != 0;
	g_fixGroupLanes = GetPrivateProfileIntA("Game", "GroupLanes", 1, g_iniPath) != 0;
	g_fixCatStop = GetPrivateProfileIntA("Game", "CatapultStop", 1, g_iniPath) != 0;
	g_fixMopUpArchers = GetPrivateProfileIntA("Game", "MopUpArchers", 0, g_iniPath) != 0;
	g_moatMud = GetPrivateProfileIntA("Game", "MoatMud", 1, g_iniPath) != 0;
	g_fixEngineWait = GetPrivateProfileIntA("Game", "EngineWait", 1, g_iniPath) != 0;
}

/* The settings as a player who just installed has them: the shipped ini, the panel opened. */
static void t_fix_sites(void)
{
	memset((void *)0x00436000, 0, 0x004b0000 - 0x00436000);
	for (int i = 0; i < (int)(sizeof kFixSites / sizeof *kFixSites); i++) memcpy((void *)kFixSites[i].at, kFixSites[i].code, 6);
	static const BYTE ration[] = { 0x39, 0x8C, 0x40, 0x34, 0xFB, 0x53, 0x00 }, rationOn[] = { 0x8B, 0x45, 0xE0 },
		msg[] = { 0x0F, 0x85, 0x17, 0x00, 0x00, 0x00 };   // Jen With a B's Mods: the ration cut and the message close, as in the exe
	memcpy((void *)0x0044e4a2, ration, sizeof ration); memcpy((void *)0x0044e523, rationOn, sizeof rationOn);
	memcpy((void *)0x00472f20, msg, sizeof msg);
	for (int i = 0; i < 2; i++) {               // Jen With a B's castle and field mods: the game's code at their sites
		memcpy((void *)kFieldLossSites[i].at, kFieldLossSites[i].game, kFieldLossSites[i].n);
		memcpy((void *)kPillageSites[i].at, kPillageSites[i].game, kPillageSites[i].n);
		*(DWORD *)kDoorInSites[i] = DOOR_IN; *(DWORD *)kDoorOutSites[i] = DOOR_OUT;
	}
	memcpy((void *)NEUTRAL_CALL, "\xE8\x32\x47\x00\x00", 5);
	memcpy((void *)kRaidSite[0].at, kRaidSite[0].game, 5); memcpy((void *)0x00490c2f, "\xC7\x05\x3C\x3F\x55\x00\x01\x00\x00\x00", 10);
	memcpy((void *)0x00449c5e, "\x50\xE8\xC8\xF7\x01\x00", 6);
	for (int i = 0; i < 7; i++) *(DWORD *)kReclaimWorkSites[i] = RECLAIM_WORK;
	for (int i = 0; i < 10; i++) *(DWORD *)kReclaimMenSites[i] = RECLAIM_MEN;
	for (int k = 0; k < 3; k++) *(DWORD *)kReclaimStageSites[k] = 200 * (k + 1);
	memcpy(CASTLE_CAP, kCastleCap, sizeof kCastleCap);   // the castles' room, the AI's read of it, the army limit
	memcpy((void *)AI_CAP_READ, "\x8B\x04\x85\x10\x8A\x4D\x00", 7);
	memcpy((void *)0x004a97c1, "\x81\x7D\xFC\xDC\x05\x00\x00", 7);
	memcpy((void *)0x0047c5e4, "\xE8\xF0\x32\x03\x00", 5);   // castle design: the two siege map reads, the troops' free-cell search
	memcpy((void *)0x0047cf9d, "\xE8\x37\x29\x03\x00", 5);
	memcpy((void *)FREE_SPOT_CALL, "\xE8\x14\x7A\x02\x00", 5);
	// Jen With a B's game, economy and unit mods: the game's code at the hooks and patches, its unit tables
	for (int h = 0; h < JEN_HOOKS; h++) memcpy((void *)kJenHooks[h].at, kJenHooks[h].game, kJenHooks[h].n);
	memcpy((void *)kPlagueOff[0].at, kPlagueOff[0].game, 6);
	for (int i = 0; i < 7; i++) *(BYTE *)kPlagueMild[i].at = kPlagueMild[i].game[0];
	*(BYTE *)(RES_CAP_AT - 3) = 0xC7; *(DWORD *)RES_CAP_AT = RES_CAP;
	*(DWORD *)kArmySites[1] = ARMY_SIZE;   // (the first: the cmp above)
	*(DWORD *)kIconSites[0] = ICON_1; *(DWORD *)kIconSites[1] = ICON_2;
	for (int u = 0; u < UNIT_SPEAR; u++) {
		memcpy((void *)unit_at(u, US_MELEE), kMeleeGame[u], 8);
		BYTE *r = (BYTE *)kUnitRdefAt[u];
		r[-6] = 0xC6; r[-5] = 0x80; *(DWORD *)(r - 4) = 0x005545f2; *r = (BYTE)kUnitGame[u][US_RDEF];
		*(DWORD *)unit_at(u, US_AUTO) = kUnitGame[u][US_AUTO];
		if (kUnitRanged[u] >= 0) {
			*(DWORD *)unit_at(u, US_RANGE) = kUnitGame[u][US_RANGE] * 8; *(DWORD *)unit_at(u, US_SPEED) = kUnitGame[u][US_SPEED];
			*(DWORD *)(unit_at(u, US_RANGE) + 8) = kRangedRest[u]; *(DWORD *)unit_at(u, US_RSTR) = kUnitGame[u][US_RSTR];
		}
		if (kUnitCost[u] >= 0) { *(DWORD *)unit_at(u, UC_WOOD) = kUnitGame[u][UC_WOOD]; *(DWORD *)unit_at(u, UC_IRON) = kUnitGame[u][UC_IRON]; }
		if (kUnitPrice[u] >= 0) { *(DWORD *)unit_at(u, UC_SELL) = kUnitGame[u][UC_SELL]; *(int *)(0x005532a0 + 16 * kUnitPrice[u]) = kUnitGame[u][UC_SELL]; }
	}
	*GAME_SPEED = 50;
	g_chaseHookFailed = FALSE; g_dmapOn = FALSE;
}
#include "t_crest_png.h"
/* A coat of arms in the test's crests folder: a small PNG (kind 0), or no picture at all (1). */
static void t_crest_file(const char *name, int kind)
{
	static const BYTE kPng[] = { T_CREST_PNG };
	char p[MAX_PATH];
	snprintf(p, sizeof p, "%s\\crests", g_gameDir);
	CreateDirectoryA(p, NULL);
	snprintf(p, sizeof p, "%s\\crests\\%s", g_gameDir, name);
	FILE *f = fopen(p, "wb");
	if (!f) return;
	if (kind) fputs("no picture", f); else fwrite(kPng, 1, sizeof kPng, f);
	fclose(f);
}
static void t_shipped_settings(void)
{
	char p[MAX_PATH];
	t_repo(p, sizeof p, "hd\\lords2hd.ini");
	CopyFileA(p, g_iniPath, FALSE);
	SetFileAttributesA(g_iniPath, FILE_ATTRIBUTE_NORMAL);
	WritePrivateProfileStringA("Multiplayer", "MpLogs", "0", g_iniPath);
	WritePrivateProfileStringA("Debug", "Remote", "1", g_iniPath);   // (mutes the Lords2Resounded sample)
	read_settings();
	t_fix_sites();
	install_game_fixes();
	g_showScreens = g_hdScreens; g_showTiles = g_hdTiles;
	g_wantWideSet = g_wantWide; g_battleZoomSet = g_battleZoom;
	*(int *)0x0053f24c = 1;                     // the game's own tutorial option: on, as it ships
	cap_read_settings(); g_capOn = FALSE;       // (rec_install, at start-up: army captains off)
	g_unitSel = 1;                              // the unit rows show archers, as at start-up
	g_garSel = 0;                               // the garrison rows show the wooden palisade, as at start-up
	for (int k = 0; k < 5; k++) g_garMen[k] = (int)kCastleCap[k];
	t_ini18();
}
/* The panel's value of an item, as an int. */
static int t_panel(int i)
{
	if (menu_design(i)) return g_jenDesign[i - M_JEN_DESIGN];
	if (menu_unit_row(i)) return g_unitSet[g_unitSel][menu_unit_stat(i)];
	switch (i) {
	case M_UPSCALE: return g_upscaleCR;   case M_SCREENS: return g_showScreens; case M_TILES: return g_showTiles;
	case M_TEXT: return g_hdText;         case M_WAVES: return g_shoreWaves;    case M_LIMIT: return g_frameLimit;
	case M_TUTORIAL: return g_tutorialOnce; case M_WASD: return g_wasdOn;      case M_CYCLE: return g_cycleOn;
	case M_WIDE: return g_wantWideSet;    case M_ZOOM: return g_battleZoomSet;  case M_ARMY: return g_armyPanel;
	case M_LETTERS: return g_letters;     case M_RESOUND: return g_resounded;   case M_RENDERER: return g_gpuWantedSet;
	case M_FPS: return g_statsOn;         case M_MINIPOP: return g_miniPop;     case M_ARROWS: return g_arrowsOn;
	case M_WHEEL: return g_wheelZoom;     case M_AI: return g_aiLevelSet;       case M_COUNTY: return g_countyZoom;
	case M_SEASONS: return g_seasons;     case M_DARKTOWN: return g_darkTown; case M_TOWNART: return g_town190; case M_NEWART: return g_newArt;
	case M_ABAR: return g_abBar;          case M_AGAUGE: return g_abGauge;      case M_AREPORT: return g_abReport;
	case M_BSKEYS: return g_bsKeys;       case M_BCTRL: return g_bcSet;         case M_ASTAR: return g_fixAStar;
	case M_GSPEED: return g_fixGroupSpeed; case M_CHOKE: return g_fixChokeWait; case M_CATSTOP: return g_fixCatStop; case M_ENGWAIT: return g_fixEngineWait; case M_MOATMUD: return g_moatMud;
	case M_MUARCH: return g_fixMopUpArchers; case M_LANES: return g_fixGroupLanes; case M_LSIEGE: return g_lsiegeSet;
	case M_MOREFIG: return g_moreFigures;
	case M_DBG_25D: return g_b25dSet;     case M_DBG_TILT: return g_tiltSet;   case M_DBG_HG: return g_hgSet;   case M_CLOOKS: return g_countyLooks; case M_CREST: return g_crests;
	case M_AL_GOTO: return g_alGoTo;     case M_AL_HIST: return g_alHist;     case M_AL_ENEMY: return g_alEnemy;     case M_AL_REPORT: return g_armyReports;
	case M_AL_FOOD: return g_alFood;     case M_AL_TIPFIX: return g_alTipFix; case M_AL_PAUSE: return g_alPause;
	case M_CO_VIEW: return g_coView;      case M_CO_HOVER: return g_coHover;    case M_CO_KEYS: return g_coKeys;
	case M_JEN: return g_jenMods;         case M_JEN_RATION: return g_fixRation; case M_JEN_MPMSG: return g_mpMsgFix;
	case M_JEN_FIELDS: return g_jenFieldLoss; case M_JEN_PILLAGE: return g_jenPillage;
	case M_JEN_DOOR_IN: return g_jenDoorIn; case M_JEN_DOOR_OUT: return g_jenDoorOut;
	case M_JEN_WORK: return g_jenWork;    case M_JEN_MEN: return g_jenMen;      case M_JEN_GARRISON: return g_jenGarrison;
	case M_JEN_SPEED: return g_jenSpeed;  case M_JEN_PLAGUE: return g_jenPlague;  case M_JEN_POP: return g_jenPop;
	case M_JEN_UNCAP: return g_jenUncap;  case M_JEN_RESMUL: return g_jenResMul; case M_JEN_ARMY: return g_jenArmy;
	case M_JEN_NEUTRAL: return g_jenSpear;
	case M_JEN_ICONS: return g_jenIcons;  case M_JEN_UNIT: case M_JEN_UNIT_C: return g_unitSel;
	case M_QSAVE: return g_saveKeys;      case M_BSAVE: return g_saveBattle;   case M_CAPTAINS: return g_capSet;
	case M_GARRISON: return g_garOwn; case M_GKIND: return g_garSel;   case M_GMEN: return g_garMen[g_garSel]; case M_FLAG: return g_flagWins; case M_CASTLEUP: return g_castleUp; case M_LORDS: return g_lordsSet; case M_MERCS: return g_fixMercs;
	case M_RUNASADMIN: return g_runAsAdminSet; case M_MODS: return g_modN;   // (Mods: only shows them)
	default: return g_bfSet[i - M_BF_PATH];
	}
}
/* The same setting as the patch reads it at start-up from the ini the panel wrote. */
static int t_read_back(int i)
{
	read_settings();
	t_fix_sites();
	install_game_fixes();
	t_ini18();
	switch (i) {
	case M_CAPTAINS: return cap_read_settings();   // (rec_install, after the others)
	case M_SCREENS: return g_hdScreens; case M_TILES: return g_hdTiles; case M_WIDE: return g_wantWide;
	case M_ZOOM: return g_battleZoom;   case M_RENDERER: return g_gpuWanted;
	case M_MOREFIG: return GetPrivateProfileIntA("Game", "MoreFigures", 0, g_iniPath) != 0;   // (its hooks need the game's code)
	default: return t_panel(i);         // (the same variable: read_settings / install_game_fixes set it)
	}
}

/* Every sixth row from the first given: six tests, for run.ps1's parts. */
static void t_saved_and_read_back(int from)
{
	t_shipped_settings();
	for (int i = from; i < M_COUNT; i += 6) {
		if (i == M_MODS) continue;   // (it only lists the mods: [Mods] is edited by hand)
		if (i == M_CREST_PICK || i == M_CREST_DIR) continue;   // (a file's name, and a folder to open: t_crest.c)
		int states = menu_design(i) ? cd_count(i - M_JEN_DESIGN) + 1 : i == M_UPSCALE || i == M_FPS || i == M_AI || i == M_WHEEL || i == M_LSIEGE || i == M_CLOOKS || i == M_CREST || i == M_JEN_PILLAGE ? 3 : i == M_CO_VIEW ? CO_VIEWS : i == M_JEN_DOOR_IN ? (int)ARRAYSIZE(kDoorInSteps) :
			i == M_JEN_DOOR_OUT ? (int)ARRAYSIZE(kDoorOutSteps) : i == M_JEN_ICONS ? 4 : i == M_JEN_WORK ? 5 : i == M_JEN_MEN ? 4 : i == M_JEN_PLAGUE ? 3 : i == M_JEN_POP ? 9 :
			i == M_JEN_RESMUL ? RESMUL_MAX : i == M_JEN_ARMY ? 7 : i == M_JEN_UNIT || i == M_JEN_UNIT_C ? UNITS : i == M_JEN_GARRISON ? 2 :
			i == M_GKIND ? 5 : i == M_GMEN ? GAR_STEPS : 2;
		if (menu_unit_row(i)) { states = menu_unit_stat(i) == US_SPEED ? 3 : 1; }
		int first = t_panel(i);
		for (int s = 0; s < states; s++) {
			if (i == M_TUTORIAL && s == 1) break;   // (Every time -> Off is fine; Off -> Once calls the game)
			menu_change(i);
			int now = t_panel(i);
			if (s == 0 && now == first) printf("    %s: a change didn't change it\n", kMenuLabel[i]);
			CHECK(s != 0 || now != first);
			int back = t_read_back(i);
			if (back != now) printf("    %s: the panel has %d, the ini gives %d at start-up\n", kMenuLabel[i], now, back);
			CHECK_EQ(back, now);
			t_shipped_settings();                // (read_settings above set every variable from the ini)
			for (int k = 0; k <= s; k++) menu_change(i);
		}
		if (i != M_TUTORIAL) {
			t_shipped_settings();
			for (int s = 0; s < states; s++) menu_change(i);
			if (menu_unit_row(i) && states == 1) menu_change_by(i, -1);   // (one up, one down: no round)
			CHECK_EQ(t_panel(i), first);         // round the choices, back to the start
		}
		t_shipped_settings();
	}
}
TEST(f10_changes_are_saved_and_read_back_1) { t_saved_and_read_back(0); }
TEST(f10_changes_are_saved_and_read_back_2) { t_saved_and_read_back(1); }
TEST(f10_changes_are_saved_and_read_back_3) { t_saved_and_read_back(2); }
TEST(f10_changes_are_saved_and_read_back_4) { t_saved_and_read_back(3); }
TEST(f10_changes_are_saved_and_read_back_5) { t_saved_and_read_back(4); }
TEST(f10_changes_are_saved_and_read_back_6) { t_saved_and_read_back(5); }

/* The README's table of the F10 settings: | Tab | Setting | Choices | Default | `key` | */
TEST(f10_readme_table_matches_the_panel)
{
	t_shipped_settings();
	char *md = t_slurp("README.md");
	REQUIRE(md);
	int rows = 0, tab = 0, row = 0;
	for (char *line = strstr(md, "\n| "); line; line = strstr(line + 1, "\n| ")) {
		char cell[5][96] = { { 0 } };
		const char *q = line + 1;
		int c = 0;
		while (c < 5 && *q == '|') {
			q++;
			while (*q == ' ') q++;
			int i = 0;
			while (*q && *q != '|' && *q != '\n' && i < 95) cell[c][i++] = *q++;
			while (i > 0 && cell[c][i - 1] == ' ') cell[c][--i] = 0;
			c++;
		}
		if (c < 5 || *q != '|') continue;
		int t;
		for (t = 0; t < MENU_TABS && strcmp(cell[0], kMenuTab[t]); t++) {}
		if (t == MENU_TABS) continue;            // the header, or another table
		if (t != tab) { CHECK_EQ(t, tab + 1 + (tab + 1 == TAB_CONTROLS)); CHECK_EQ(row, menu_tab_count(tab)); tab = t; row = 0; }   // (Controls has no rows)
		REQUIRE(row < menu_tab_count(t));
		int it = kMenuTabItems[t][row++];
		rows++;
		char lab[96]; snprintf(lab, sizeof lab, "%s *", kMenuLabel[it]);
		BOOL labelOk = !strcmp(cell[1], kMenuLabel[it]) || !strcmp(cell[1], lab);
		if (!labelOk) printf("    README row %d: \"%s\", the panel's \"%s\"\n", rows, cell[1], kMenuLabel[it]);
		CHECK(labelOk);
		char v[96]; BOOL rs;
		menu_value(it, v, sizeof v, &rs);
		BOOL defOk = !strncmp(v, cell[3], strlen(cell[3]));
		if (!defOk) printf("    README: %s defaults to \"%s\", the panel shows \"%s\" after an install\n", cell[1], cell[3], v);
		CHECK(defOk);
		// the key: changing the setting in the panel writes it
		char key[64] = { 0 };
		if (cell[4][0] == '`') { lstrcpynA(key, cell[4] + 1, sizeof key); char *e = strchr(key, '`'); if (e) *e = 0; }
		const char *sec = menu_unit_row(it) ? "Units" : it >= M_DBG_25D && it <= M_CLOOKS ? "Experimental" : (it >= M_CO_VIEW && it <= M_CO_KEYS) || it == M_CREST || it == M_CREST_PICK ? "Display" : it >= M_BF_PATH ? "Game" : "Display";
		if (!strncmp(key, "<Unit>", 6)) { char k2[64]; snprintf(k2, sizeof k2, "%s%s", kUnitKey[g_unitSel], key + 6); lstrcpynA(key, k2, sizeof key); }
		if (!strncmp(key, "<Castle>", 8)) { char k2[64]; lstrcpynA(k2, kGarKey[g_garSel], sizeof k2); lstrcpynA(key, k2, sizeof key); }
		if (!key[0]) { CHECK(it == M_JEN_UNIT || it == M_JEN_UNIT_C || it == M_GKIND || it == M_MODS || it == M_CREST_DIR); t_shipped_settings(); continue; }   // (the unit and castle rows' choice: not saved)
		char before[64], after[64];
		GetPrivateProfileStringA(sec, key, "?", before, sizeof before, g_iniPath);
		if (it == M_CREST_PICK) t_crest_file("one.png", 0);   // (an empty folder has nothing to choose)
		if (it != M_TUTORIAL || *(int *)0x0053f24c) menu_change(it);
		GetPrivateProfileStringA(sec, key, "?", after, sizeof after, g_iniPath);
		if (!strcmp(before, after)) printf("    README: changing %s didn't write [%s] %s\n", cell[1], sec, key);
		CHECK(strcmp(before, after) != 0);
		t_shipped_settings();
	}
	CHECK_EQ(rows, M_COUNT);
	free(md);
}


TEST(f10_system_tab_run_as_administrator)
{
	t_shipped_settings();
	CHECK_EQ(TAB_SYSTEM, 3);                    // F10's fourth page, after General
	REQUIRE(!strcmp(kMenuTab[TAB_SYSTEM], "System"));
	CHECK(menu_tab_shown(TAB_SYSTEM));
	CHECK_EQ(kMenuTabItems[TAB_SYSTEM][0], M_RUNASADMIN); CHECK_EQ(kMenuTabItems[TAB_SYSTEM][1], M_MODS); CHECK_EQ(kMenuTabItems[TAB_SYSTEM][2], -1);
	CHECK(!strcmp(kMenuLabel[M_RUNASADMIN], "Run as administrator *"));
	char v[96]; BOOL rs;
	menu_value(M_RUNASADMIN, v, sizeof v, &rs); CHECK(!strcmp(v, "On")); CHECK(!rs);    // as it ships: as Windows starts it
	menu_change(M_RUNASADMIN);                  // from the next start: the panel asks for a restart
	menu_value(M_RUNASADMIN, v, sizeof v, &rs); CHECK(!strcmp(v, "Off")); CHECK(rs);
	char shown[96]; t_value_waits(M_RUNASADMIN, shown, sizeof shown); CHECK(!strcmp(shown, "Off"));
	CHECK_EQ(GetPrivateProfileIntA("Display", "RunAsAdmin", -1, g_iniPath), 0);
	menu_change(M_RUNASADMIN);                  // back to how the game started: nothing to restart for
	menu_value(M_RUNASADMIN, v, sizeof v, &rs); CHECK(!strcmp(v, "On")); CHECK(!rs);
	CHECK_EQ(GetPrivateProfileIntA("Display", "RunAsAdmin", -1, g_iniPath), 1);
	t_shipped_settings();
}
TEST(f10_run_as_administrator_off_says_when_it_cant_apply)
{
	// Steam's copy started as administrator in a folder the player can't write to: Off can't restart it (run_as_admin.h)
	t_shipped_settings();
	g_daNoWrite = TRUE;
	char shown[96];
	t_value_waits(M_RUNASADMIN, shown, sizeof shown); CHECK(!strcmp(shown, "On"));   // On: as it is, nothing to say
	CHECK(!menu_system_cant_apply());
	menu_change(M_RUNASADMIN);
	CHECK(!t_value_waits(M_RUNASADMIN, shown, sizeof shown));     // Off: no restart would apply it
	CHECK(!strcmp(shown, "Off (can't apply here)"));
	CHECK(menu_system_cant_apply());                                  // and the System tab says why
	for (int k = 0; k < SYSTEM_NOWRITE_LINES; k++) CHECK(strlen(kSystemNoWrite[k]) <= 50);   // (the scroll's width)
	g_daNoWrite = FALSE;
	t_value_waits(M_RUNASADMIN, shown, sizeof shown); CHECK(!strcmp(shown, "Off"));
	CHECK(!menu_system_cant_apply());
	t_shipped_settings();
}
TEST(settings_blue_shield)
{
	// [Display] BlueShield: the blue lord's battle shield, recoloured in memory as misc_bat.pl8 is read
	t_shipped_settings();
	CHECK(g_blueShield);                        // on as shipped
	BYTE px[SHIELD_W * SHIELD_H];
	memset(px, 0x33, sizeof px);                // a grey field's
	shield_recolour(px);
	int n = 0;
	for (int i = 0; i < (int)sizeof px; i++) {
		BOOL in = shield_field(i % SHIELD_W, i / SHIELD_W);
		CHECK_EQ(px[i], in ? 123 : 0x33);       // only the fields: the bars and the stone as they were
		n += in;
	}
	CHECK(n > 0 && n < (int)sizeof px);
	static const BYTE keep[] = { 0x23, 0x29, 0x2e, 0x3c, 0x3f, 0x5d, 0x8e, 0xba };   // white, shine, black, the lions, the stone
	for (int k = 0; k < (int)sizeof keep; k++) {
		memset(px, keep[k], sizeof px);
		shield_recolour(px);
		for (int i = 0; i < (int)sizeof px; i++) if (px[i] != keep[k]) { CHECK_EQ(px[i], keep[k]); break; }
	}
	// other art, other files, a cut one, a part of one: left as they are
	int size = 8 + 12 * 16 + SHIELD_W * SHIELD_H, rec = 8 + SHIELD_FRAME * 16;
	BYTE *f = calloc(1, size), *was = malloc(size);
	REQUIRE(f && was);
	*(WORD *)(f + 2) = 12; *(WORD *)(f + rec) = SHIELD_W; *(WORD *)(f + rec + 2) = SHIELD_H; *(DWORD *)(f + rec + 4) = 8 + 12 * 16;
	memset(f + 8 + 12 * 16, 0x33, SHIELD_W * SHIELD_H);
	memcpy(was, f, size);
	CHECK(!shield_loaded("misc_bat.PL8", f, size, 0));       // (its checksum isn't the original's)
	CHECK(!shield_loaded("misc_bat.PL8", f, size - 1, 0));
	CHECK(!shield_loaded("misc_bat.PL8", f, 100, 0));
	CHECK(!shield_loaded("misc_bat.PL8", f, 0, 0));
	*(DWORD *)(f + rec + 4) = 0xfffffff0u;                   // an offset past its end
	CHECK(!shield_loaded("misc_bat.PL8", f, size, 0));
	*(DWORD *)(f + rec + 4) = 8 + 12 * 16;
	CHECK(!memcmp(f, was, size));
	free(f); free(was);
	// the real file, where the tests have the game (run.ps1 -GameExe)
	char path[MAX_PATH] = { 0 };
	GetEnvironmentVariableA("L2HD_GAME_EXE", path, sizeof path - 16);
	char *e = strrchr(path, '\\');
	FILE *g = NULL;
	if (e) { lstrcpyA(e + 1, "misc_bat.pl8"); g = fopen(path, "rb"); }
	if (g) {
		fseek(g, 0, SEEK_END); long len = ftell(g); fseek(g, 0, SEEK_SET);
		BYTE *d = malloc(len), *o = malloc(len);
		REQUIRE(d && o && fread(d, 1, len, g) == (size_t)len);
		memcpy(o, d, len);
		g_blueShield = FALSE;                   // off: the original
		CHECK(!shield_loaded("misc_bat.PL8", d, len, 0)); CHECK(!memcmp(d, o, len));
		g_blueShield = TRUE;
		CHECK(!shield_loaded("misc_cty.PL8", d, len, 0));      // another file
		CHECK(!shield_loaded("misc_bat.PL8", d, len, 16));     // a part of it
		CHECK(!memcmp(d, o, len));
		CHECK(shield_loaded("D:\\Game\\misc_bat.PL8", d, len, 0));
		long at = *(DWORD *)(o + rec + 4), changed = 0, outside = 0;
		for (long i = 0; i < len; i++)
			if (d[i] != o[i]) { if (i < at || i >= at + SHIELD_W * SHIELD_H) outside++; else changed++; }
		CHECK_EQ(outside, 0);                   // nothing but that picture
		CHECK_EQ(changed, 475);
		CHECK(!shield_loaded("misc_bat.PL8", d, len, 0));      // blue already: once is enough
		free(d); free(o);
		fclose(g);
	}
	else printf("    (no game folder: not tried on the real file)\n");
	WritePrivateProfileStringA("Display", "BlueShield", "0", g_iniPath);
	read_settings();
	CHECK(!g_blueShield);
	t_shipped_settings();
	CHECK(g_blueShield);
}

/* The window closed and at Display, as at start-up, every section at its first page. */
static void t_window_reset(void)
{
	static const int first[SECTIONS] = { TAB_PROFILES, 0, 2, TAB_COUNTY, TAB_BATTLES, TAB_CASTLES, TAB_GAME, TAB_STATS, TAB_SYSTEM, TAB_DEBUG };
	g_menuOpen = FALSE; g_menuHist = FALSE; g_menuTab = 0; g_menuSel = 0; g_msDrawn = 0;
	menu_type_stop(); menu_prof_quiet();
	for (int s = 0; s < SECTIONS; s++) { CHECK_EQ(kSection[s].page[0], first[s]); g_secPage[s] = first[s]; }
}
TEST(settings_window_every_page_in_one_section)
{
	int seen[MENU_TABS] = { 0 };
	for (int s = 0; s < SECTIONS; s++) {
		CHECK(kSection[s].name && kSection[s].name[0]);
		for (int p = 0; kSection[s].page[p] >= 0; p++) { REQUIRE(p < SEC_PAGES); seen[(int)kSection[s].page[p]]++; CHECK_EQ(menu_section_of(kSection[s].page[p]), s); }
	}
	for (int t = 0; t < MENU_TABS; t++) CHECK_EQ(seen[t], 1);
	for (int i = 0; i < M_COUNT; i++) {              // every row says what it does, in lines that fit
		REQUIRE(menu_desc(i, 0) && menu_desc(i, 1)); CHECK(menu_desc(i, 0)[0] != 0);
		for (int l = 0; l < 2; l++) { if (strlen(menu_desc(i, l)) > 62) printf("    %s: %s\n", kMenuLabel[i], menu_desc(i, l)); CHECK(strlen(menu_desc(i, l)) <= 62); }
	}
}
TEST(settings_window_keys_go_to_its_sections)
{
	t_shipped_settings();
	Surface *back = g_back; g_back = NULL;      // (the window isn't drawn: no game to draw it)
	t_window_reset();
	CHECK(menu_key(VK_F9)); CHECK(g_menuOpen); CHECK_EQ(g_menuTab, TAB_BATTLES);      // F9: Battles
	menu_step_tab(1); CHECK_EQ(g_menuTab, TAB_MOVEMENT);
	CHECK(menu_key(VK_F9)); CHECK(!g_menuOpen);                                    // its own key closes it
	CHECK(menu_key(VK_F9)); CHECK_EQ(g_menuTab, TAB_MOVEMENT);                       // back where it was left
	CHECK(menu_key(VK_F11)); CHECK(g_menuOpen); CHECK_EQ(g_menuTab, TAB_GAME);       // F11 from it: Game rules, the window stays
	CHECK(menu_key(VK_F9)); CHECK(g_menuOpen); CHECK_EQ(g_menuTab, TAB_MOVEMENT);
	CHECK(menu_key(VK_F10)); CHECK(!g_menuOpen);                                   // F10 closes it from anywhere
	CHECK(menu_key(VK_F10)); CHECK(g_menuOpen); CHECK_EQ(g_menuTab, TAB_MOVEMENT);   // and opens it where it was left
	menu_set_tab(TAB_PROFILES);
	int was[MENU_TABS] = { 0 }, n = 0;                                             // Tab: through every page once, and round
	do { was[g_menuTab]++; menu_step_tab(1); } while (++n < 40 && g_menuTab != TAB_PROFILES);
	for (int t = 0; t < MENU_TABS; t++) CHECK_EQ(was[t], menu_tab_shown(t));
	menu_step_tab(-1); CHECK_EQ(g_menuTab, TAB_DEBUG);
	CHECK(menu_key(VK_NEXT)); CHECK_EQ(g_menuTab, TAB_PROFILES);                      // Page Down and Up: the sections
	CHECK(menu_key(VK_NEXT)); CHECK_EQ(menu_section(), SEC_DISPLAY);
	CHECK(menu_key(VK_PRIOR)); CHECK_EQ(menu_section(), SEC_PROFILES);
	menu_set_tab(TAB_CASTLES); menu_set_tab(TAB_PROFILES);
	g_msDrawn = 1; SetRect(&g_menuBox, 0, 0, 600, 400);                             // the sections and pages clicked
	SetRect(&g_menuNav[SEC_CASTLES], 10, 100, 100, 120); menu_click(50, 110); CHECK_EQ(g_menuTab, TAB_CASTLES);
	SetRectEmpty(&g_menuNav[SEC_CASTLES]);
	SetRect(&g_menuTabRect[TAB_BUILDINGS], 200, 50, 260, 70); menu_click(210, 60); CHECK_EQ(g_menuTab, TAB_BUILDINGS);
	SetRectEmpty(&g_menuTabRect[TAB_BUILDINGS]);
	menu_click(300, 300); CHECK(g_menuOpen);                                       // on it, on nothing: stays
	menu_click(700, 300); CHECK(!g_menuOpen);                                      // outside: closes
	SetRectEmpty(&g_menuBox);
	t_window_reset(); g_back = back;
	t_shipped_settings();
}
TEST(f9_controls_tab_only_with_modern)
{
	t_shipped_settings();
	Surface *back = g_back; g_back = NULL;      // (the panel isn't drawn: no game to draw it)
	BOOL set = g_bcSet, ok = g_bcOk, modern = g_bcModern, in = g_bcInBattle;
	int state = *(int *)0x0057c8fc, mp = *(int *)0x00553030;
	g_bcOk = TRUE; g_bcSet = g_bcModern = g_bcInBattle = FALSE;
	*(int *)0x0057c8fc = 0; *(int *)0x00553030 = 0;
	t_window_reset();
	CHECK(menu_key(VK_F9));
	CHECK(!menu_tab_shown(TAB_CONTROLS));       // Classic: no tab
	g_bcSet = TRUE;                             // Modern chosen: there at once
	CHECK(menu_tab_shown(TAB_CONTROLS));
	menu_set_tab(TAB_BSCREEN);
	menu_step_tab(1); CHECK_EQ(g_menuTab, TAB_CONTROLS);
	menu_step_tab(1); CHECK_EQ(g_menuTab, TAB_CASTLES);   // Tab goes through it
	menu_step_tab(-1); CHECK_EQ(g_menuTab, TAB_CONTROLS);
	CHECK_EQ(menu_tab_count(TAB_CONTROLS), 0);  // no rows: these keys turn its pages and change nothing
	char *before = NULL, *after = NULL;
	FILE *f = fopen(g_iniPath, "rb");
	REQUIRE(f);
	before = calloc(1, 65536); after = calloc(1, 65536);
	REQUIRE(before && after);
	fread(before, 1, 65535, f); fclose(f);
	static const int keys[] = { VK_UP, VK_DOWN, VK_LEFT, VK_RIGHT, VK_RETURN, VK_SPACE };
	static const int turn[] = { -1, 1, -1, 1, 1, 1 };
	int page = g_helpPage = 0;
	for (int i = 0; i < 6; i++) {
		CHECK(menu_key(keys[i])); CHECK_EQ(g_menuSel, 0); CHECK_EQ(g_menuTab, TAB_CONTROLS);
		page = (page + turn[i] + HELP_PAGES) % HELP_PAGES;
		CHECK_EQ(g_helpPage, page);
	}
	g_helpPage = 0;
	CHECK(menu_key(VK_UP)); CHECK_EQ(g_helpPage, HELP_PAGES - 1);   // round from the first to the last, and back
	CHECK(menu_key(VK_DOWN)); CHECK_EQ(g_helpPage, 0);
	menu_wheel(-WHEEL_DELTA); CHECK_EQ(g_helpPage, 1);        // the wheel: down is the next page
	menu_wheel(WHEEL_DELTA); CHECK_EQ(g_helpPage, 0);
	menu_wheel(-WHEEL_DELTA / 2); CHECK_EQ(g_helpPage, 0);    // a fine wheel: a page a whole notch
	menu_wheel(-WHEEL_DELTA / 2); CHECK_EQ(g_helpPage, 1);
	menu_wheel(-WHEEL_DELTA / 2); menu_wheel(WHEEL_DELTA); CHECK_EQ(g_helpPage, 0);   // turned back
	RECT box = g_menuBox, b0 = g_helpBtn[0], b1 = g_helpBtn[1];   // Previous and Next clicked
	SetRect(&g_menuBox, 0, 0, 500, 500); SetRect(&g_helpBtn[0], 10, 400, 90, 420); SetRect(&g_helpBtn[1], 400, 400, 490, 420);
	menu_click(450, 410); CHECK_EQ(g_helpPage, 1);
	menu_click(50, 410); CHECK_EQ(g_helpPage, 0);
	menu_click(250, 410); CHECK_EQ(g_helpPage, 0); CHECK(g_menuOpen);   // (between them: nothing)
	menu_set_tab(TAB_BATTLES); menu_wheel(-WHEEL_DELTA); CHECK_EQ(g_helpPage, 0);   // the other tabs have no pages
	menu_set_tab(TAB_CONTROLS);
	g_menuBox = box; g_helpBtn[0] = b0; g_helpBtn[1] = b1;
	f = fopen(g_iniPath, "rb");
	REQUIRE(f);
	fread(after, 1, 65535, f); fclose(f);
	CHECK(before[0] && !strcmp(before, after));
	free(before); free(after);
	g_bcSet = FALSE;                            // Classic again while it is open: hidden, the window at Battles' first page
	CHECK(!menu_tab_shown(g_menuTab));
	menu_set_tab(g_menuTab); CHECK_EQ(g_menuTab, TAB_BATTLES);    // (as the panel does when drawn)
	*(int *)0x0057c8fc = 2; g_bcInBattle = TRUE;   // in a battle
	g_bcModern = TRUE; CHECK(menu_tab_shown(TAB_CONTROLS));    // one on Modern, Classic chosen for the next
	*(int *)0x00553030 = 1; CHECK(menu_tab_shown(TAB_CONTROLS));   // multiplayer, the host locked Modern
	g_bcModern = FALSE; g_bcSet = TRUE;
	CHECK(!menu_tab_shown(TAB_CONTROLS));       // multiplayer on Classic: the host locked it
	*(int *)0x00553030 = 0; CHECK(menu_tab_shown(TAB_CONTROLS));   // single player: chosen for the next battle
	g_bcOk = FALSE; CHECK(!menu_tab_shown(TAB_CONTROLS));      // Modern's hooks failed at start-up
	for (int p = 0; p < HELP_PAGES; p++) {      // every page: a heading and lines without a gap
		CHECK(kHelp[p].head && kHelp[p].head[0]);
		CHECK(help_rows(p) > 0 && kHelp[p].row[0][0][0]);
		for (int i = 0; i < HELP_ROWS; i++) {
			CHECK_EQ(kHelp[p].row[i][0] != NULL, i < help_rows(p));
			if (i < help_rows(p)) CHECK(kHelp[p].row[i][1][0] != 0);
		}
	}
	g_helpPage = 0;
	g_bcSet = set; g_bcOk = ok; g_bcModern = modern; g_bcInBattle = in;
	*(int *)0x0057c8fc = state; *(int *)0x00553030 = mp;
	t_window_reset(); g_back = back;
	t_shipped_settings();
}
TEST(f11_jen_pages_only_with_their_switch)
{
	t_shipped_settings();
	Surface *back = g_back; g_back = NULL;      // (the window isn't drawn: no game to draw it)
	t_window_reset();
	CHECK(g_jenMods);                           // on as shipped: the message fix in
	CHECK_EQ(*(BYTE *)0x00472f20, 0x75);
	CHECK(g_rationHooked);
	CHECK(menu_key(VK_F11)); CHECK(g_menuOpen); CHECK_EQ(g_menuTab, TAB_GAME);   // Jen's groups, his fixes
	menu_step_tab(1); CHECK_EQ(g_menuTab, TAB_ECONOMY);
	menu_step_tab(1); CHECK_EQ(g_menuTab, TAB_UNITS);
	menu_step_tab(1); CHECK_EQ(g_menuTab, TAB_FIXES);
	menu_step_tab(1); CHECK_EQ(g_menuTab, TAB_STATS); CHECK(menu_reset_shown());
	menu_step_tab(1); CHECK_EQ(g_menuTab, TAB_COSTS);
	menu_step_tab(1); CHECK_EQ(g_menuTab, TAB_SYSTEM); CHECK(!menu_reset_shown());
	CHECK(menu_key(VK_ESCAPE)); CHECK(!g_menuOpen);
	CHECK_EQ(menu_tab_count(TAB_GAME), 5); CHECK_EQ(kMenuTabItems[TAB_GAME][0], M_JEN);
	menu_change(M_JEN);                         // off: only the switch is left of them (F11 is the game's), the game's own code
	CHECK(!g_jenMods);
	CHECK_EQ(*(BYTE *)0x00472f20, 0x0F);
	CHECK(!menu_key(VK_F11)); CHECK(!g_menuOpen);
	for (int k = 0; k < MENU_TABS; k++) CHECK_EQ(menu_tab_shown(k), k != TAB_CONTROLS && (k <= TAB_GAME || k >= TAB_DEBUG));
	CHECK_EQ(menu_tab_count(TAB_GAME), 1);
	menu_set_section(SEC_UNITS); CHECK_EQ(menu_section(), SEC_SYSTEM);   // (no page: not gone to)
	menu_set_tab(TAB_BUILDINGS); CHECK_EQ(g_menuTab, TAB_CASTLES);
	menu_change(M_JEN);                         // on: the message fix goes in at once
	CHECK(g_jenMods);
	CHECK_EQ(*(BYTE *)0x00472f20, 0x75); CHECK_EQ(*(BYTE *)0x00472f21, 0x35); CHECK_EQ(*(BYTE *)0x00472f25, 0x90);
	menu_change(M_JEN_MPMSG);                   // its own switch: the game's code back
	CHECK_EQ(*(BYTE *)0x00472f20, 0x0F); CHECK_EQ(*(DWORD *)0x00472f22, 0x17);
	menu_change(M_JEN_MPMSG);
	CHECK_EQ(*(BYTE *)0x00472f20, 0x75);
	t_window_reset(); g_back = back;
	t_shipped_settings();
}
TEST(jen_castle_mods_go_in_and_out)
{
	*(int *)0x00553030 = 0;                     // single player
	t_shipped_settings();
	for (int j = 0; j < JC_COUNT; j++) CHECK(g_jcOk[j]);
	CHECK_EQ(*(BYTE *)0x00449c79, 0x0F);        // as shipped: the game's own everywhere
	CHECK_EQ(*(BYTE *)0x00466814, 0x0F); CHECK_EQ(*(BYTE *)0x0049f95f, 0xE8);
	CHECK_EQ(*(DWORD *)0x00483aeb, DOOR_IN); CHECK_EQ(*(DWORD *)0x00484ac7, DOOR_OUT);
	menu_change(M_JEN_FIELDS);                  // weather: both jne now jmp to where they went
	CHECK_EQ(*(BYTE *)0x00449c79, 0xE9); CHECK_EQ(0x00449c79 + 5 + *(DWORD *)0x00449c7a, 0x00449cc7);
	CHECK_EQ(*(BYTE *)0x00449cd9, 0xE9); CHECK_EQ(0x00449cd9 + 5 + *(DWORD *)0x00449cda, 0x00449d27);
	menu_change(M_JEN_PILLAGE);                 // no raiding parties: only their call nopped, armies still destroy fields
	CHECK_EQ(*(DWORD *)0x0049a865, 0x90909090); CHECK_EQ(*(BYTE *)0x0049a869, 0x90);
	CHECK_EQ(*(BYTE *)0x00466814, 0x0F); CHECK_EQ(*(BYTE *)0x0049f95f, 0xE8);
	CHECK_EQ(GetPrivateProfileIntA("Game", "Pillaging", 0, g_iniPath), 2);
	menu_change(M_JEN_PILLAGE);                 // off: to the function's end; the AI's call nopped, and no parties
	CHECK_EQ(*(DWORD *)0x0049a865, 0x90909090);
	CHECK_EQ(*(BYTE *)0x00466814, 0xE9); CHECK_EQ(0x00466814 + 5 + *(DWORD *)0x00466815, 0x0046688e);
	CHECK_EQ(*(DWORD *)0x0049f95f, 0x90909090); CHECK_EQ(*(BYTE *)0x0049f963, 0x90);
	menu_change(M_JEN_DOOR_IN);                 // 5000 -> 10000
	CHECK_EQ(g_jenDoorIn, 10000); CHECK_EQ(*(DWORD *)0x00483aeb, 10000); CHECK_EQ(*(DWORD *)0x00484a5c, 10000);
	CHECK_EQ(*(DWORD *)0x00483b41, DOOR_OUT);
	menu_change(M_JEN_WORK);                    // 800 -> 1600: every site, the picture's steps a quarter each
	CHECK_EQ(*(DWORD *)0x0044c187, 1600); CHECK_EQ(*(DWORD *)0x0044c4c6, 1600);
	CHECK_EQ(*(DWORD *)0x0044c19f, 400); CHECK_EQ(*(DWORD *)0x0044c1c1, 800); CHECK_EQ(*(DWORD *)0x0044c1e3, 1200);
	CHECK_EQ(*(DWORD *)0x0044c15a, RECLAIM_MEN);
	menu_change(M_JEN_MEN);                     // 200 -> 400
	CHECK_EQ(*(DWORD *)0x0044c15a, 400); CHECK_EQ(*(DWORD *)0x0044c502, 400);
	CHECK(!g_jenGarrison); CHECK_EQ(CASTLE_CAP[4], 600);
	menu_change(M_JEN_GARRISON);                // every castle as an army; the AI plans from the original sizes
	for (int k = 0; k < 5; k++) { CHECK_EQ(CASTLE_CAP[k], 1500); CHECK_EQ(g_aiCap[k], kCastleCap[k]); }
	CHECK_EQ(*(DWORD *)(AI_CAP_READ + 3), (DWORD)g_aiCap); CHECK_EQ(*(BYTE *)AI_CAP_READ, 0x8B);
	g_jenArmy = 300;                            // a smaller army limit (Jen's Army Size): followed, the AI capped by it
	jen_sync();
	CHECK_EQ(*(DWORD *)0x004a97c4, 300); CHECK_EQ(*(DWORD *)0x004aa1b5, 300);
	CHECK_EQ(CASTLE_CAP[0], 300); CHECK_EQ(g_aiCap[0], 150); CHECK_EQ(g_aiCap[3], 300); CHECK_EQ(g_aiCap[4], 300);
	g_jenArmy = ARMY_SIZE;
	jen_sync();
	CHECK_EQ(CASTLE_CAP[2], 1500); CHECK_EQ(g_aiCap[4], 600);
	g_garOwn = TRUE; jen_sync();                // Own sizes (F9 Castles) with Jen's Army size on: Army size wins
	CHECK_EQ(CASTLE_CAP[1], 1500); CHECK_EQ(*(DWORD *)(AI_CAP_READ + 3), (DWORD)g_aiCap);
	g_garOwn = FALSE;
	menu_change(M_JEN_GARRISON); CHECK_EQ(g_jenGarrison, GAR_ORIGINAL);   // Jen's row: two ways only
	menu_change(M_GARRISON);                    // Own sizes, all at the originals: the game's table, its own AI read
	CHECK(g_garOwn);
	CHECK(memcmp(CASTLE_CAP, kCastleCap, sizeof kCastleCap) == 0); CHECK_EQ(*(DWORD *)(AI_CAP_READ + 3), 0x004d8a10);
	g_garSel = 1; menu_change(M_GMEN);      // the motte 200 -> 250
	g_garSel = 2; menu_change(M_GMEN); menu_change(M_GMEN); // the keep 200 -> 250 -> 300
	CHECK_EQ(CASTLE_CAP[0], 150); CHECK_EQ(CASTLE_CAP[1], 250); CHECK_EQ(CASTLE_CAP[2], 300);
	CHECK_EQ(CASTLE_CAP[3], 400); CHECK_EQ(CASTLE_CAP[4], 600); CHECK_EQ(*(DWORD *)(AI_CAP_READ + 3), 0x004d8a10);
	CHECK_EQ(GetPrivateProfileIntA("Game", "KeepGarrison", 0, g_iniPath), 300);
	CHECK_EQ(GetPrivateProfileIntA("Game", "OwnGarrisons", 0, g_iniPath), 1);
	CHECK_EQ(GetPrivateProfileIntA("Game", "GarrisonLimits", 1, g_iniPath), 0);
	g_garMen[4] = 2000;                      // more than an army may: held to the army limit
	jen_sync();
	CHECK_EQ(CASTLE_CAP[4], 1500); CHECK_EQ(CASTLE_CAP[2], 300);
	g_jenMods = FALSE; jen_sync();              // without Jen's mods: the own sizes stay (not one of his)
	CHECK_EQ(CASTLE_CAP[2], 300); CHECK_EQ(*(BYTE *)0x00449c79, 0x0F);
	*(int *)0x00553030 = 1; jen_sync();         // a multiplayer game: the original sizes
	CHECK(memcmp(CASTLE_CAP, kCastleCap, sizeof kCastleCap) == 0);
	*(int *)0x00553030 = 0; g_jenMods = TRUE; jen_sync();
	CHECK_EQ(CASTLE_CAP[2], 300);
	g_garOwn = FALSE; g_jenGarrison = GAR_ARMY;  // back to Army size: every castle as an army, the AI from g_aiCap
	jen_sync();
	CHECK_EQ(CASTLE_CAP[1], 1500); CHECK_EQ(CASTLE_CAP[4], 1500); CHECK_EQ(*(DWORD *)(AI_CAP_READ + 3), (DWORD)g_aiCap);
	for (int k = 0; k < 5; k++) g_garMen[k] = (int)kCastleCap[k];
	g_garSel = 0;

	*(int *)0x00553030 = 1;                     // a multiplayer game: the game's own, the switches kept
	jen_sync();
	CHECK_EQ(*(BYTE *)0x00449c79, 0x0F); CHECK_EQ(*(BYTE *)0x00466814, 0x0F); CHECK_EQ(*(BYTE *)0x0049f95f, 0xE8);
	CHECK_EQ(*(DWORD *)0x00483aeb, DOOR_IN); CHECK_EQ(*(DWORD *)0x0044c187, RECLAIM_WORK);
	CHECK_EQ(*(DWORD *)0x0044c19f, 200); CHECK_EQ(*(DWORD *)0x0044c15a, RECLAIM_MEN);
	CHECK(memcmp(CASTLE_CAP, kCastleCap, sizeof kCastleCap) == 0); CHECK_EQ(*(DWORD *)(AI_CAP_READ + 3), 0x004d8a10);
	CHECK(!g_jenFieldLoss && g_jenDoorIn == 10000 && g_jenGarrison);
	*(int *)0x00553030 = 0;                     // back to single player: in again
	jen_sync();
	CHECK_EQ(*(BYTE *)0x00449c79, 0xE9); CHECK_EQ(*(DWORD *)0x00483aeb, 10000); CHECK_EQ(*(DWORD *)0x0044c1e3, 1200);
	CHECK_EQ(CASTLE_CAP[1], 1500);
	menu_change(M_JEN);                         // Jen With a B's Mods off: all the game's own
	CHECK_EQ(*(BYTE *)0x00449cd9, 0x0F); CHECK_EQ(*(DWORD *)0x00484a5c, DOOR_IN); CHECK_EQ(*(DWORD *)0x0044c502, RECLAIM_MEN);
	CHECK(memcmp(CASTLE_CAP, kCastleCap, sizeof kCastleCap) == 0); CHECK_EQ(*(DWORD *)(AI_CAP_READ + 3), 0x004d8a10);
	for (int j = 0; j < JC_COUNT; j++) CHECK(g_jcOk[j]);

	t_shipped_settings();                       // code that isn't the game's: that mod stays out, the rest work
	*(BYTE *)0x00466815 = 0x06;
	read_settings(); install_game_fixes();
	CHECK(!g_jcOk[JC_PILLAGE]); CHECK(g_jcOk[JC_FIELD]);
	char v[96]; BOOL rs;
	menu_value(M_JEN_PILLAGE, v, sizeof v, &rs); CHECK(strstr(v, "unavailable") != NULL);
	menu_change(M_JEN_PILLAGE);
	CHECK_EQ(*(BYTE *)0x00466814, 0x0F); CHECK_EQ(*(BYTE *)0x00466815, 0x06);
	WritePrivateProfileStringA("Game", "InnerDoor", "999999", g_iniPath);   // the ini's numbers: kept in range
	WritePrivateProfileStringA("Game", "ReclaimWork", "0", g_iniPath);
	t_fix_sites(); install_game_fixes();
	CHECK_EQ(g_jenDoorIn, DOOR_MAX); CHECK_EQ(g_jenWork, 1);
	CHECK_EQ(*(DWORD *)0x00483aeb, DOOR_MAX); CHECK_EQ(*(DWORD *)0x0044c19f, 1);
	t_shipped_settings();
}
TEST(jen_econ_mods_go_in_and_out)
{
	*(int *)0x00553030 = 0;                     // single player
	t_shipped_settings();
	for (int j = 0; j < JE_COUNT; j++) CHECK(g_jeOk[j]);
	// Uncapped game speed: the game speed's slider only; off again: back to 10
	CHECK(!l2hd_speed_free(GAME_SPEED));
	menu_change(M_JEN_SPEED);
	CHECK(l2hd_speed_free(GAME_SPEED)); CHECK(!l2hd_speed_free((const int *)0x0053f234));
	*GAME_SPEED = 150;
	menu_change(M_JEN_SPEED);
	CHECK(!l2hd_speed_free(GAME_SPEED)); CHECK_EQ(*GAME_SPEED, 100);
	// Black Death: milder (Jen's 7 bytes), off (the "under 100?" jge nopped, the milder bytes back), the original
	menu_change(M_JEN_PLAGUE);
	CHECK_EQ(*(BYTE *)0x00448fc6, 0xEC); CHECK_EQ(*(BYTE *)0x00449037, 0x0A); CHECK_EQ(*(BYTE *)0x00449069, 0x3F); CHECK_EQ(*(BYTE *)0x00448f83, 0x0F);
	menu_change(M_JEN_PLAGUE);
	CHECK_EQ(*(BYTE *)0x00448fc6, 0xD8); CHECK_EQ(*(DWORD *)0x00448f83, 0x90909090); CHECK_EQ(*(WORD *)0x00448f87, 0x9090);
	menu_change(M_JEN_PLAGUE);
	CHECK_EQ(*(BYTE *)0x00448f83, 0x0F); CHECK_EQ(*(BYTE *)0x00448f84, 0x8D); CHECK_EQ(*(BYTE *)0x00449055, 0x19);
	// Resource multiplier 2x: Uncapped resources on with it; wood, iron and stone doubled, not the weapons (industry 2)
	menu_change(M_JEN_RESMUL);
	CHECK(g_jenUncap); CHECK_EQ(*(DWORD *)RES_CAP_AT, RES_UNCAPPED); CHECK_EQ(g_liveResMul, 2);
	int fr[16] = { 0 }; BYTE *ebp = (BYTE *)&fr[8];
	*(int *)(ebp + 0xc) = 0; *(int *)(ebp - 0xc) = 600; l2hd_res_prod(ebp); CHECK_EQ(*(int *)(ebp - 0xc), 1200);
	*(int *)(ebp + 0xc) = 2; *(int *)(ebp - 0xc) = 600; l2hd_res_prod(ebp); CHECK_EQ(*(int *)(ebp - 0xc), 600);
	*(int *)(ebp + 0xc) = 3; *(int *)(ebp - 0x18) = 700; l2hd_res_ui(ebp); CHECK_EQ(*(int *)(ebp - 0x18), 1400);
	menu_change(M_JEN_UNCAP);                   // capped again: 999 a season, the forecast too
	CHECK_EQ(*(DWORD *)RES_CAP_AT, RES_CAP);
	*(int *)(ebp + 0xc) = 1; *(int *)(ebp - 0xc) = 600; l2hd_res_prod(ebp); CHECK_EQ(*(int *)(ebp - 0xc), 999);
	*(int *)(ebp - 0x18) = 700; l2hd_res_ui(ebp); CHECK_EQ(*(int *)(ebp - 0x18), 999);
	// Population average: Jen's formula (worked by hand), and the hook's county
	CHECK_EQ(pop_births(0, 1000, 100, 50, 0, 0), 100);              // off
	CHECK_EQ(pop_births(1000, 1000, 100, 50, 0, 0), 32);            // 100 * 35000 / 111000: fewer
	CHECK_EQ(pop_births(1000, 100, 10, 0, 0, 0), 16);               // 10 * 48500 / 31000: more, at most +250
	CHECK_EQ(pop_births(1000, 100, 10, 0, 0, 5885), 10 + 5);        // more, but under 6000 people
	CHECK_EQ(pop_births(3000, 1000, 20, 0, 0, 0), 20 + 105);        // from 2000: (120000 - 15000 + 500) / 1000 more
	CHECK_EQ(pop_births(3000, 8000 / 1, 20, 0, 0, 0), 20);          // (more than 5999: left alone)
	CHECK_EQ(pop_births(1050, 1000, 100, 50, 0, 0), 100);           // (below 2000 only in hundreds)
	while (g_jenPop != 1000) menu_change(M_JEN_POP);
	CHECK_EQ(g_livePop, 1000);
	*(int *)0x0056d5dc = 3;
	BYTE *k2 = (BYTE *)0x0053f9d4 + 2 * 0x300;
	*(int *)k2 = 1000; *(int *)(k2 + 0xc) = 100; *(int *)(k2 + 0x10) = 50; *(int *)(k2 + 0x18) = 0; *(int *)(k2 + 0x1c) = 0;
	*(int *)(ebp - 4) = 2; l2hd_pop_step(ebp); CHECK_EQ(*(int *)(k2 + 0xc), 32);
	*(int *)(ebp - 4) = 4; *(int *)(k2 + 0xc) = 100; l2hd_pop_step(ebp); CHECK_EQ(*(int *)(k2 + 0xc), 100);   // (past the counties)
	// Army size 2000 and scaled icons (a fifth and two fifths of it); the garrisons follow the army size
	menu_change(M_JEN_ARMY);
	CHECK_EQ(*(DWORD *)0x004a97c4, 2000); CHECK_EQ(*(DWORD *)0x004aa1b5, 2000);
	CHECK_EQ(*(DWORD *)0x00465257, ICON_1);
	menu_change(M_JEN_ICONS);
	CHECK_EQ(*(DWORD *)0x00465257, 400); CHECK_EQ(*(DWORD *)0x004652b7, 800);
	menu_change(M_JEN_ICONS);                   // 2/5 and 3/5
	CHECK_EQ(*(DWORD *)0x00465257, 800); CHECK_EQ(*(DWORD *)0x004652b7, 1200);
	menu_change(M_JEN_ICONS);                   // 3/5 and 4/5
	CHECK_EQ(*(DWORD *)0x00465257, 1200); CHECK_EQ(*(DWORD *)0x004652b7, 1600);
	{ char iv[96]; BOOL irs; menu_value(M_JEN_ICONS, iv, sizeof iv, &irs); CHECK(!strcmp(iv, "3/5 and 4/5 (1200 and 1600)")); }
	menu_change(M_JEN_ICONS);                   // off: the game's own
	CHECK_EQ(*(DWORD *)0x00465257, ICON_1); CHECK_EQ(*(DWORD *)0x004652b7, ICON_2);
	menu_change(M_JEN_ICONS);                   // (back to 1/5 and 2/5)
	CHECK_EQ(*(DWORD *)0x00465257, 400);
	menu_change(M_JEN_GARRISON); CHECK_EQ(CASTLE_CAP[0], 2000);
	// Unit stats and costs (archers): melee scaled as Jen's, the range in cells x 8, the sell price at once, a buy price
	CHECK_EQ(g_unitSel, 1);
	menu_change(M_JEN_STAT + US_MELEE);         // 5 -> 6: 6, 5, 4, 2
	WORD *mw = (WORD *)unit_at(1, US_MELEE);
	CHECK_EQ(mw[0], 6); CHECK_EQ(mw[1], 5); CHECK_EQ(mw[2], 4); CHECK_EQ(mw[3], 2);
	menu_change(M_JEN_STAT + US_RANGE); CHECK_EQ(*(DWORD *)0x004d97c4, 16 * 8);   // 15 -> 16 cells
	CHECK(menu_num_set(M_JEN_STAT + US_RANGE, 19));
	CHECK_EQ(*(DWORD *)0x004d97c4, 19 * 8);
	menu_change(M_JEN_STAT + US_SPEED);         // 50 -> 100: 2x slower
	CHECK_EQ(*(DWORD *)0x004d97c8, 100);
	char v[96]; BOOL rs;
	menu_value(M_JEN_STAT + US_SPEED, v, sizeof v, &rs); CHECK(!strcmp(v, "2x slower"));
	menu_change(M_JEN_COST + UC_SELL - UNIT_STATS); CHECK_EQ(*(DWORD *)0x004d8938, 17);   // 16 -> 17
	CHECK(menu_num_set(M_JEN_COST + UC_SELL - UNIT_STATS, 20));
	CHECK_EQ(*(DWORD *)0x004d8938, 20); CHECK_EQ(*(int *)(0x005532a0 + 16 * 10), 20);
	CHECK_EQ(l2hd_buy_price(10), 0);            // the game's own buy price
	menu_change(M_JEN_COST + UC_BUY - UNIT_STATS);    // a price of its own: from the sell price as set now
	CHECK_EQ(g_unitSet[1][UC_BUY], 20); CHECK_EQ(l2hd_buy_price(10), 20); CHECK_EQ(l2hd_buy_price(4), 0);
	menu_change(M_JEN_COST + UC_BUY - UNIT_STATS); CHECK_EQ(g_unitSet[1][UC_BUY], 21);
	g_unitSet[1][UC_BUY] = 12; jen_sync();          // below the sell price (the ini, or the sell price raised since): held at it
	CHECK_EQ(l2hd_buy_price(10), 20);
	menu_value(M_JEN_COST + UC_BUY - UNIT_STATS, v, sizeof v, &rs); CHECK(!strcmp(v, "20 (the sell price)"));
	*(int *)(0x005532a0 + 16 * 10) = 8; CHECK_EQ(l2hd_buy_price(10), 12);   // (an old save's lower sell price: the set price)
	*(int *)(0x005532a0 + 16 * 10) = 20;
	g_unitSet[1][UC_BUY] = 16; jen_sync();
	char key[48]; snprintf(key, sizeof key, "ArcherMeleeStrength");
	CHECK_EQ((int)GetPrivateProfileIntA("Units", key, -1, g_iniPath), 6);
	g_unitSel = 6;                              // knights: a ranged defence in the code (imm8 at 0x482b56)
	menu_change(M_JEN_STAT + US_RDEF);          // 25 -> 26
	CHECK_EQ(*(BYTE *)0x00482b56, 26);
	menu_value(M_JEN_STAT + US_RANGE, v, sizeof v, &rs); CHECK(!strcmp(v, "-"));   // no ranged stats
	g_unitSel = UNIT_SPEAR;                     // the neutral counties' spearmen: ours, not in the game's tables
	menu_value(M_JEN_STAT + US_MELEE, v, sizeof v, &rs); CHECK(!strcmp(v, "Default (7)"));
	CHECK(strstr(menu_desc(M_JEN_UNIT, 0), "Neutral") != NULL);
	WORD pike = *(WORD *)unit_at(4, US_MELEE);
	CHECK(menu_num_set(M_JEN_STAT + US_MELEE, 14)); CHECK_EQ(g_mil.melee[0], 14); CHECK_EQ(g_mil.melee[1], 12); CHECK_EQ(g_mil.melee[3], 6);
	menu_change(M_JEN_STAT + US_RDEF); CHECK_EQ(g_mil.rdef, 18); CHECK(menu_num_set(M_JEN_STAT + US_AUTO, 9)); CHECK_EQ(militia_calc(), 9);
	CHECK_EQ(*(WORD *)unit_at(4, US_MELEE), pike); CHECK_EQ((int)GetPrivateProfileIntA("Units", "SpearmanMeleeStrength", -1, g_iniPath), 14);
	menu_value(M_JEN_COST + UC_SELL - UNIT_STATS, v, sizeof v, &rs); CHECK(!strcmp(v, "-"));          // no price
	*(int *)0x00553030 = 1; jen_sync(); CHECK_EQ(g_mil.melee[0], 7); *(int *)0x00553030 = 0; jen_sync(); CHECK_EQ(g_mil.melee[0], 14);   // (multiplayer: the host's)
	g_unitSel = 0;
	menu_change(M_JEN_COST + UC_SELL - UNIT_STATS); CHECK_EQ(g_unitSet[0][UC_SELL], -1);   // peasants: no price
	g_unitSel = 1;

	*(int *)0x00553030 = 1;                     // a multiplayer game: all the game's own, the settings kept
	jen_sync();
	CHECK(!l2hd_speed_free(GAME_SPEED)); CHECK_EQ(g_liveResMul, 1); CHECK_EQ(g_livePop, 0); CHECK_EQ(l2hd_buy_price(10), 0);
	CHECK_EQ(*(DWORD *)0x004a97c4, ARMY_SIZE); CHECK_EQ(*(DWORD *)0x00465257, ICON_1); CHECK_EQ(*(DWORD *)0x004652b7, ICON_2);
	CHECK_EQ(mw[0], 5); CHECK_EQ(mw[1], 4); CHECK_EQ(*(DWORD *)0x004d97c4, 120); CHECK_EQ(*(BYTE *)0x00482b56, 25);
	CHECK_EQ(*(DWORD *)0x004d8938, 16); CHECK_EQ(*(int *)(0x005532a0 + 16 * 10), 16);
	CHECK_EQ(CASTLE_CAP[0], 150);              // the garrisons: the original sizes
	CHECK(g_jenArmy == 2000 && g_jenIcons && g_unitSet[1][US_MELEE] == 6);
	*(int *)0x00553030 = 0;                     // back to single player: in again
	jen_sync();
	CHECK_EQ(*(DWORD *)0x004a97c4, 2000); CHECK_EQ(mw[0], 6); CHECK_EQ(*(int *)(0x005532a0 + 16 * 10), 20); CHECK_EQ(l2hd_buy_price(10), 20);
	CHECK_EQ(*(DWORD *)0x004652b7, 800);
	t_shipped_settings();                       // the ini's [Units]: read back; anything in range, attack speed one of Jen's three
	WritePrivateProfileStringA("Units", "KnightMeleeStrength", "500", g_iniPath);
	WritePrivateProfileStringA("Units", "CrossbowmanAttackSpeed", "60", g_iniPath);
	WritePrivateProfileStringA("Units", "PeasantSellPrice", "10", g_iniPath);
	WritePrivateProfileStringA("Units", "ArcherBuyPrice", "0", g_iniPath);   // 0: the game's own price, not 1 crown
	t_fix_sites(); install_game_fixes();
	CHECK_EQ(g_unitSet[6][US_MELEE], 100); CHECK_EQ(g_unitSet[5][US_SPEED], 50); CHECK_EQ(g_unitSet[0][UC_SELL], -1);
	CHECK_EQ(g_unitSet[1][UC_BUY], -1); CHECK_EQ(l2hd_buy_price(10), 0);
	CHECK_EQ(*(WORD *)unit_at(6, US_MELEE), 100); CHECK_EQ(*(DWORD *)0x004d97dc, 50);
	t_shipped_settings();                       // data that isn't the game's: the unit mods stay out, the rest work
	*(BYTE *)0x00482b56 = 26;
	read_settings(); install_game_fixes();
	CHECK(!g_jeOk[JE_UNITS]); CHECK(g_jeOk[JE_ARMY]);
	menu_value(M_JEN_STAT + US_MELEE, v, sizeof v, &rs); CHECK(strstr(v, "unavailable") != NULL);
	t_shipped_settings();
}
TEST(jen_unit_values_and_reclaim_steps)
{
	WORD w[4];
	for (int u = 0; u < UNITS; u++) {           // a unit's original melee strength gives back the game's own four words
		melee_words(u, kMeleeGame[u][0], w);
		CHECK(memcmp(w, kMeleeGame[u], sizeof w) == 0);
	}
	melee_words(6, 40, w);                      // knights doubled: 20 15 11 6 -> 40 30 22 12
	CHECK_EQ(w[0], 40); CHECK_EQ(w[1], 30); CHECK_EQ(w[2], 22); CHECK_EQ(w[3], 12);
	melee_words(2, 1, w);                       // the least: 1 and the rest in proportion, rounded
	CHECK_EQ(w[0], 1); CHECK_EQ(w[1], 1); CHECK_EQ(w[2], 1); CHECK_EQ(w[3], 0);
	// a reclaimed field's picture steps at a quarter, half and three quarters of the work, rounded up
	CHECK_EQ(reclaim_stage(1, 800), 200); CHECK_EQ(reclaim_stage(2, 800), 400); CHECK_EQ(reclaim_stage(3, 800), 600);
	CHECK_EQ(reclaim_stage(1, 1), 1); CHECK_EQ(reclaim_stage(3, 1), 1); CHECK_EQ(reclaim_stage(3, 10000), 7500);
	CHECK_EQ(reclaim_stage(1, 2), 1); CHECK_EQ(reclaim_stage(2, 2), 1); CHECK_EQ(reclaim_stage(3, 2), 2);
	// [Units]: attack speed snaps to Jen's 25, 50 or 100; the original value is the game's own (-1); out of range clamped
	static const struct { const char *val; int want; } kSpeed[] = { { "1", 25 }, { "37", 25 }, { "38", 50 }, { "74", 50 }, { "75", -1 }, { "500", -1 } };
	t_shipped_settings();
	for (int i = 0; i < (int)(sizeof kSpeed / sizeof kSpeed[0]); i++) {
		WritePrivateProfileStringA("Units", "CrossbowmanAttackSpeed", kSpeed[i].val, g_iniPath);   // (crossbowmen: 100)
		unit_read_ini();
		CHECK_EQ(g_unitSet[5][US_SPEED], kSpeed[i].want);
	}
	WritePrivateProfileStringA("Units", "ArcherMeleeStrength", "5", g_iniPath);      // the original
	WritePrivateProfileStringA("Units", "SwordsmanMeleeStrength", "0", g_iniPath);   // below the least (1)
	WritePrivateProfileStringA("Units", "KnightBuyPrice", "99999", g_iniPath);       // above the most (10000)
	WritePrivateProfileStringA("Units", "KnightSellPrice", "44", g_iniPath);         // the original
	WritePrivateProfileStringA("Units", "PeasantAttackRange", "20", g_iniPath);      // peasants have none: ignored
	WritePrivateProfileStringA("Units", "MacemanRangedDefence", "-5", g_iniPath);    // negative: not set
	unit_read_ini();
	CHECK_EQ(g_unitSet[1][US_MELEE], -1); CHECK_EQ(g_unitSet[2][US_MELEE], 1);
	CHECK_EQ(g_unitSet[6][UC_BUY], 10000); CHECK_EQ(g_unitSet[6][UC_SELL], -1);
	CHECK_EQ(g_unitSet[0][US_RANGE], -1); CHECK_EQ(g_unitSet[3][US_RDEF], -1);
	t_shipped_settings();
}

/* Castle design: a STNFIEL2.PL8 shaped as the game's (30 records at their offsets, record r all r + 1, Expanded Keep's
 * cells as in the game's), the free-cell search played by t_free_spot: (45,26) for (44,27), (43,24) when it is free. */
static int t_spotFree;
static int __cdecl t_free_spot(int x, int y, int ring)
{
	(void)ring;
	if (x == 0x2b && y == 0x18) { if (!t_spotFree) return 0; *(int *)0x00569570 = 0x2b; *(int *)0x00569578 = 0x18; return 1; }
	*(int *)0x00569570 = 0x2d; *(int *)0x00569578 = 0x1a;
	return 1;
}
static void t_write_stnfiel2(void)
{
	long n = 0x1e8 + 30 * CD_REC;
	BYTE *b = calloc(1, n);
	for (int r = 0; r < 30; r++) {
		long at = 0x1e8 + r * CD_REC;
		b[r * 16 + 12] = at & 255; b[r * 16 + 13] = at >> 8 & 255; b[r * 16 + 14] = at >> 16 & 255;
		memset(b + at, r + 1, CD_REC);
	}
	BYTE *a = b + 0x1e8 + 28 * CD_REC, *c = a + CD_REC;
	a[26 * 80 + 44] = 0xdb; c[26 * 80 + 44] = 0x0a; a[27 * 80 + 44] = 0x35; c[27 * 80 + 44] = 0x0a;
	a[24 * 80 + 43] = 0xb9; c[24 * 80 + 43] = 0x28;
	t_write("STNFIEL2.PL8", b, n);
	free(b);
}
static int t_first(BYTE *buf) { return castle_design_read((const void *)0x0047c5e9, "stnfield.pl8", buf, CD_REC); }
static int t_second(BYTE *buf) { return castle_design_read((const void *)0x0047cfa2, "stnfield.pl8", buf, CD_REC); }
TEST(jen_castle_design)
{
	*(int *)0x00553030 = 0; *(int *)0x0057a0f0 = 0;  // a single player campaign game
	char p[MAX_PATH]; t_path(p, sizeof p, "STNFIEL2.PL8"); DeleteFileA(p);
	t_shipped_settings();
	char v[96]; BOOL rs; BYTE buf[CD_REC];
	CHECK(!cd_ok());                                  // no STNFIEL2.PL8: unavailable, the game reads its own
	menu_value(M_JEN_DESIGN + 4, v, sizeof v, &rs); CHECK(strstr(v, "Original") == v && strstr(v, "unavailable"));
	t_write_stnfiel2();
	t_shipped_settings();
	CHECK(cd_ok()); CHECK(g_cdSpotHooked);
	CHECK_EQ(*(BYTE *)FREE_SPOT_CALL, 0xE8);          // the troops' free-cell search calls h_free_spot
	CHECK_EQ(FREE_SPOT_CALL + 5 + *(DWORD *)(FREE_SPOT_CALL + 1), (DWORD)h_free_spot);
	for (int k = 0; k < 5; k++) { menu_value(M_JEN_DESIGN + k, v, sizeof v, &rs); CHECK(!strcmp(v, "Original")); CHECK(!strcmp(kMenuLabel[M_JEN_DESIGN + k], kCastleKind[k])); }
	*(int *)0x00553528 = 4;                           // a royal castle, as shipped: its own map
	CHECK_EQ(t_first(buf), -1); CHECK_EQ(t_second(buf), -1);
	menu_change(M_JEN_DESIGN + 4); menu_change(M_JEN_DESIGN + 4); menu_change(M_JEN_DESIGN + 4);   // Chambers, Island Castle, Goodrich
	menu_value(M_JEN_DESIGN + 4, v, sizeof v, &rs); CHECK(!strcmp(v, "Goodrich"));
	char s[32]; GetPrivateProfileStringA("Game", "RoyalCastleDesign", "", s, sizeof s, g_iniPath); CHECK(!strcmp(s, "Goodrich"));
	memset(buf, 0, sizeof buf);
	CHECK_EQ(t_first(buf), CD_REC); CHECK_EQ(buf[0], 2 * 12 + 1); CHECK_EQ(buf[CD_REC - 1], 2 * 12 + 1);   // Goodrich's ground
	CHECK_EQ(castle_design_read((const void *)0x0047cfa2, "C:\\x\\STNFIELD.PL8", buf, CD_REC), CD_REC);
	CHECK_EQ(buf[0], 2 * 12 + 2);                     // and its troops' layer
	CHECK_EQ(g_cdLastKind, 4); CHECK_EQ(g_cdLastLayout, 12);
	CHECK_EQ(t_second(buf), -1);                      // a second layer without a first: the game's
	CHECK_EQ(castle_design_read((const void *)0x00401234, "stnfield.pl8", buf, CD_REC), -1);   // another caller
	CHECK_EQ(castle_design_read((const void *)0x0047c5e9, "stnfield.pl8", buf, 1000), -1);     // another read
	*(int *)0x0057a0f0 = 1; CHECK_EQ(t_first(buf), -1); CHECK_EQ(g_cdLastKind, -1); *(int *)0x0057a0f0 = 0;   // a skirmish siege
	*(int *)0x00553030 = 1; CHECK_EQ(t_first(buf), -1); *(int *)0x00553030 = 0;                                 // multiplayer, no host's values: t_hostmods.c has them
	menu_change(M_JEN); CHECK_EQ(t_first(buf), -1); menu_change(M_JEN);                                         // Jen's mods off
	t_read_back(M_JEN_DESIGN + 4); CHECK_EQ(g_jenDesign[4], 3);   // the ini's name read at start-up
	*(int *)0x00553528 = 3; CHECK_EQ(t_first(buf), -1); t_second(buf);   // the other kinds keep their own
	menu_change(M_JEN_DESIGN + 4);                    // round to Original again
	menu_value(M_JEN_DESIGN + 4, v, sizeof v, &rs); CHECK(!strcmp(v, "Original"));
	*(int *)0x00553528 = 4; CHECK_EQ(t_first(buf), -1);

	free_spot_t was = g_freeSpot; g_freeSpot = t_free_spot;   // Expanded Keep on a Norman keep: (45,26) -> (43,24)
	menu_change(M_JEN_DESIGN + 2); menu_change(M_JEN_DESIGN + 2);
	menu_value(M_JEN_DESIGN + 2, v, sizeof v, &rs); CHECK(!strcmp(v, "Expanded Keep"));
	*(int *)0x00553528 = 2;
	CHECK_EQ(t_first(buf), CD_REC); CHECK_EQ(t_second(buf), CD_REC); CHECK_EQ(g_cdLastLayout, 14);
	BYTE *cell = (BYTE *)0x005440e0;
	enum { C1 = 26 * 80 + 44, C2 = 27 * 80 + 44, C3 = 24 * 80 + 43 };
	cell[C1 * 8 + 3] = 0xdb; cell[C1 * 8 + 1] = 0x10; cell[C2 * 8 + 3] = 0x35; cell[C2 * 8 + 1] = 0x10;
	cell[C3 * 8 + 3] = 0xb9; cell[C3 * 8 + 1] = 0; cell[C3 * 8 + 5] = 0;
	*(int *)0x005530ec = 0x11; *(int *)0x0053f014 = 5;
	t_spotFree = 1;
	CHECK_EQ(h_free_spot(0x2c, 0x1b, 1), 1); CHECK_EQ(*(int *)0x00569570, 0x2b); CHECK_EQ(*(int *)0x00569578, 0x18);
	t_spotFree = 0;                                   // (43,24) taken: where the game put it
	CHECK_EQ(h_free_spot(0x2c, 0x1b, 1), 1); CHECK_EQ(*(int *)0x00569570, 0x2d); CHECK_EQ(*(int *)0x00569578, 0x1a);
	t_spotFree = 1;
	h_free_spot(0x2c, 0x1b, 2); CHECK_EQ(*(int *)0x00569570, 0x2d);   // another ring, another cell: as the game's
	h_free_spot(0x2c, 0x1a, 1); CHECK_EQ(*(int *)0x00569570, 0x2d);
	cell[C1 * 8 + 3] = 0x01;                          // another field (a battle after it): as the game's
	h_free_spot(0x2c, 0x1b, 1); CHECK_EQ(*(int *)0x00569570, 0x2d);
	cell[C1 * 8 + 3] = 0xdb;
	menu_change(M_JEN_DESIGN + 2);                    // its own map again: as the game's
	CHECK_EQ(t_first(buf), -1);
	h_free_spot(0x2c, 0x1b, 1); CHECK_EQ(*(int *)0x00569570, 0x2d);
	g_freeSpot = was;
	memset(cell, 0, 80 * 80 * 8);
	*(int *)0x005530ec = 0; *(int *)0x0053f014 = 0; *(int *)0x00553528 = 0;
	DeleteFileA(p);
	t_shipped_settings();
}

TEST(f10_restart_marks)
{
	t_shipped_settings();
	char v[96]; BOOL rs;
	// (the 1.8.0 battle switches' hooks, as an install puts them in: stand-ins, never called here)
	void *was[4] = { (void *)o_route_search, (void *)o_mover, (void *)o_mopup, (void *)o_logic_steps };
	BOOL bcOk = g_bcOk, lsOk = g_lsiegeOk, ewOk = g_ewOk;
	o_route_search = (route_search_t)1; o_mover = (mover_t)1; o_mopup = (mopup_t)1; o_logic_steps = (logic_steps_t)1; g_bcOk = TRUE;
	g_lsiegeOk = g_ewOk = TRUE;
	moat_filled_t mudWas = o_moat_filled; o_moat_filled = (moat_filled_t)1;
	for (int i = 0; i < M_COUNT; i++) { menu_value(i, v, sizeof v, &rs); CHECK(v[0]); CHECK(!rs); }   // nothing pending after an install
	menu_change(M_MUARCH); menu_value(M_MUARCH, v, sizeof v, &rs); CHECK(!strcmp(v, "On")); CHECK(!rs);
	o_mopup = NULL;                             // Mop-Up archers was off at start-up: its hook isn't in
	menu_value(M_MUARCH, v, sizeof v, &rs); CHECK(rs);
	menu_change(M_MUARCH); menu_value(M_MUARCH, v, sizeof v, &rs); CHECK(!rs);   // off again: nothing to wait for
	g_lsiegeSet = LSIEGE_FACTOR; g_lsiegeOk = FALSE; menu_value(M_LSIEGE, v, sizeof v, &rs); CHECK(!strcmp(v, "2x the garrison")); CHECK(rs);   // its hooks failed
	g_lsiegeSet = 0; menu_value(M_LSIEGE, v, sizeof v, &rs); CHECK(!strcmp(v, "Any army (original)")); CHECK(!rs);
	g_lsiegeOk = lsOk;   // (g_lsiegeSet 0 again: the default)
	void (__cdecl *mfWas)(void) = o_mf_tiers;   // More figures off at start-up: its hooks aren't in, so a restart
	o_mf_tiers = NULL;
	menu_change(M_MOREFIG); menu_value(M_MOREFIG, v, sizeof v, &rs); CHECK(!strcmp(v, "More")); CHECK(rs);
	CHECK_EQ(GetPrivateProfileIntA("Game", "MoreFigures", 0, g_iniPath), 1);
	o_mf_tiers = (void (__cdecl *)(void))1;     // on at start-up: from the next battle, nothing to wait for
	menu_value(M_MOREFIG, v, sizeof v, &rs); CHECK(!rs);
	menu_change(M_MOREFIG); menu_value(M_MOREFIG, v, sizeof v, &rs); CHECK(!strcmp(v, "Original")); CHECK(!rs);
	o_mf_tiers = mfWas;
	o_route_search = NULL; menu_value(M_ASTAR, v, sizeof v, &rs); CHECK(rs);
	menu_value(M_MOATMUD, v, sizeof v, &rs); CHECK(!strcmp(v, "On")); CHECK(!rs);
	o_mover = NULL; menu_value(M_CATSTOP, v, sizeof v, &rs); CHECK(rs);
	menu_value(M_MOATMUD, v, sizeof v, &rs); CHECK(rs); o_moat_filled = mudWas;
	menu_value(M_ENGWAIT, v, sizeof v, &rs); CHECK(!strcmp(v, "On")); CHECK(!rs);
	g_ewOk = FALSE; menu_value(M_ENGWAIT, v, sizeof v, &rs); CHECK(rs); g_ewOk = ewOk;
	g_bcOk = FALSE; menu_change(M_BCTRL); menu_value(M_BCTRL, v, sizeof v, &rs); CHECK(!strcmp(v, "Modern")); CHECK(rs);
	CHECK_EQ(g_battleControls, BC_MODERN);      // (the scheme it asks for in multiplayer too)
	menu_change(M_BCTRL); CHECK(!g_bcSet); CHECK_EQ(g_battleControls, BC_CLASSIC);
	o_route_search = (route_search_t)was[0]; o_mover = (mover_t)was[1]; o_mopup = (mopup_t)was[2]; o_logic_steps = (logic_steps_t)was[3];
	g_bcOk = bcOk;
	t_shipped_settings();
	menu_change(M_WIDE); menu_value(M_WIDE, v, sizeof v, &rs); CHECK(rs);       // widescreen: after a restart
	char shown[96];
	CHECK(t_value_waits(M_WIDE, shown, sizeof shown));                       // the panel says what to do
	CHECK(!strcmp(shown, "Off"));
	menu_change(M_WIDE); menu_value(M_WIDE, v, sizeof v, &rs); CHECK(!rs);
	menu_change(M_RENDERER); menu_value(M_RENDERER, v, sizeof v, &rs); CHECK(rs);
	menu_change(M_TEXT); menu_value(M_TEXT, v, sizeof v, &rs); CHECK(!rs);       // the rest at once
	CHECK(!t_value_waits(M_TEXT, shown, sizeof shown)); CHECK(!strcmp(shown, v));   // no mark
	g_bfOk[BF_ENGAGE] = FALSE;                  // its hooks never went in: switching it on needs a restart
	menu_value(M_BF_ENGAGE, v, sizeof v, &rs); CHECK(rs);
	menu_change(M_BF_ENGAGE); menu_value(M_BF_ENGAGE, v, sizeof v, &rs); CHECK(!rs);   // off: nothing to wait for
}

/* The arrows of a unit's stat: one at a time, held at the bounds; the original's value is no setting. */
TEST(unit_stats_step_by_one)
{
	int melee = M_JEN_STAT + US_MELEE, range = M_JEN_STAT + US_RANGE, buy = M_JEN_COST + UC_BUY - UNIT_STATS;
	*(int *)0x00553030 = 0;
	t_shipped_settings(); jen_sync(); g_unitSel = 1;
	int o = unit_orig(1, US_MELEE), sell = unit_orig(1, UC_SELL);
	menu_change_by(melee, 1); menu_change_by(melee, 1); CHECK_EQ(g_unitSet[1][US_MELEE], o + 2);
	menu_change_by(melee, -1); CHECK_EQ(GetPrivateProfileIntA("Units", "ArcherMeleeStrength", -7, g_iniPath), o + 1);
	menu_change_by(melee, -1); CHECK_EQ(g_unitSet[1][US_MELEE], -1);          // the original again: its key goes
	CHECK_EQ((int)GetPrivateProfileIntA("Units", "ArcherMeleeStrength", -7, g_iniPath), -7);
	for (int i = 0; i < o + 3; i++) menu_change_by(melee, -1);
	CHECK_EQ(g_unitSet[1][US_MELEE], kStatMin[US_MELEE]);                      // held at the least
	CHECK(unit_holds(1, US_MELEE, kStatMin[US_MELEE]));
	CHECK(menu_num_set(range, kStatMax[US_RANGE])); menu_change_by(range, 1);
	CHECK_EQ(g_unitSet[1][US_RANGE], kStatMax[US_RANGE]);                      // and at the most
	menu_change_by(buy, -1); CHECK_EQ(g_unitSet[1][UC_BUY], -1);               // the game's own price: nothing below it
	menu_change_by(buy, 1); CHECK_EQ(g_unitSet[1][UC_BUY], sell);
	menu_change_by(buy, 1); CHECK_EQ(g_unitSet[1][UC_BUY], sell + 1);
	menu_change_by(buy, -1); menu_change_by(buy, -1); CHECK_EQ(g_unitSet[1][UC_BUY], -1);
	t_shipped_settings(); jen_sync();
}

/* F9 Castles: a siege goes on after the flag is reached. Single player only. */
TEST(flag_victory_goes_off_and_on)
{
	char v[96]; BOOL rs;
	*(int *)0x00553030 = 0;
	t_shipped_settings(); jen_sync();
	CHECK(g_flagWins); CHECK_EQ(*(DWORD *)0x00490c35, 1);
	menu_change(M_FLAG);
	CHECK_EQ(*(DWORD *)0x00490c35, 0); CHECK_EQ(*(DWORD *)0x00490c31, 0x00553f3c);
	CHECK_EQ(GetPrivateProfileIntA("Game", "FlagVictory", 1, g_iniPath), 0);
	menu_value(M_FLAG, v, sizeof v, &rs); CHECK(!strcmp(v, "Off")); CHECK(!rs);
	g_jenMods = FALSE; jen_sync(); CHECK_EQ(*(DWORD *)0x00490c35, 0); g_jenMods = TRUE;   // (not one of Jen's)
	*(int *)0x00553030 = 1; jen_sync(); CHECK_EQ(*(DWORD *)0x00490c35, 1);                // multiplayer: the game's own
	menu_value(M_FLAG, v, sizeof v, &rs); CHECK(!strcmp(v, "On (original)"));
	*(int *)0x00553030 = 0; jen_sync(); CHECK_EQ(*(DWORD *)0x00490c35, 0);
	menu_change(M_FLAG); CHECK_EQ(*(DWORD *)0x00490c35, 1);
	t_shipped_settings(); *(BYTE *)0x00490c30 = 0x06;                                     // not the game's code: left alone
	install_game_fixes(); CHECK(!g_flagOk); CHECK(g_jcOk[JC_PILLAGE]);
	menu_change(M_FLAG); CHECK_EQ(*(DWORD *)0x00490c35, 1);
	menu_value(M_FLAG, v, sizeof v, &rs); CHECK(strstr(v, "unavailable") != NULL);
	t_shipped_settings(); jen_sync();
}

/* ... and they fight between peasants and pikemen; everybody else's pikemen as they were. */
static int t_mil_did, t_mil_orig, t_mil_rest; static void __cdecl t_mil_pikes(void) { t_mil_orig++; } static void __cdecl t_mil_melee(int i) { (void)i; }
static void __cdecl t_mil_doing(void) { t_mil_did++; t_mil_rest = *(BYTE *)MIL_FIG(0x18b); }
static int __cdecl t_mil_str(int a) { (void)a; return 1000 * 9 + 20; }
TEST(neutral_spearmen_are_a_militia)
{
	void *op = (void *)o_mil_pikes, *os = (void *)o_mil_strength, *om = (void *)gp_mil_melee; BOOL hooked = g_milHooked; int live = g_liveSpear;
	DWORD table = *(DWORD *)0x004d9174; BYTE rp = *(BYTE *)0x00482640, rk = *(BYTE *)0x004829a4; int cur = *(int *)0x0053e8f8;
	WORD mp[4], mk[4]; memcpy(mp, (void *)0x004d98f8, 8); memcpy(mk, (void *)0x004d9918, 8);
	int w0 = *(int *)0x004d4b98, w4 = *(int *)0x004d4ba8;
	o_mil_pikes = t_mil_pikes; o_mil_strength = t_mil_str; gp_mil_melee = t_mil_melee; g_milHooked = TRUE; g_liveSpear = 1;
	*(DWORD *)0x004d9174 = (DWORD)t_mil_doing; *(BYTE *)0x00482640 = 0; *(BYTE *)0x004829a4 = 35;
	memcpy((void *)0x004d98f8, (WORD[4]){ 5, 4, 3, 2 }, 8); memcpy((void *)0x004d9918, (WORD[4]){ 10, 8, 6, 5 }, 8);
	*(int *)0x004d4b98 = 2; *(int *)0x004d4ba8 = 9;
	*(int *)0x0053e8f8 = 3; memset((void *)MIL_FIG(0), 0, 0x1b0);
	*(BYTE *)MIL_FIG(0x2c) = MILITIA_OWNER; *(BYTE *)MIL_FIG(0x31) = 1;
	static const int kWant[4] = { 7, 6, 4, 3 };
	for (int k = 0; k < 4; k++) { *(BYTE *)MIL_FIG(0x197) = (BYTE)k; h_mil_pikes(); CHECK_EQ(*(short *)MIL_FIG(0x19c), kWant[k]); }
	CHECK_EQ(t_mil_did, 4); CHECK_EQ(t_mil_orig, 0); CHECK_EQ(t_mil_rest, MILITIA_REST); CHECK_EQ(*(BYTE *)MIL_FIG(0x172), 17);
	*(BYTE *)MIL_FIG(0x2c) = 2; h_mil_pikes(); CHECK_EQ(t_mil_orig, 1);                                  // a lord's pikemen: the game's
	*(BYTE *)MIL_FIG(0x2c) = MILITIA_OWNER; g_liveSpear = 0; h_mil_pikes(); CHECK_EQ(t_mil_orig, 2); g_liveSpear = 1;   // the switch off
	BYTE *a = (BYTE *)(0x0052f0b0 + 7 * 0x1a4); BYTE was0 = a[0]; short was = *(short *)(a + 0x174);
	a[0] = MILITIA_OWNER; *(short *)(a + 0x174) = 1000; CHECK_EQ(h_mil_strength(7), 5020);                // 5 a man, not 9
	a[0] = 1; CHECK_EQ(h_mil_strength(7), 9020);
	a[0] = was0; *(short *)(a + 0x174) = was; memset((void *)MIL_FIG(0), 0, 0x1b0);
	*(int *)0x0053e8f8 = cur; *(DWORD *)0x004d9174 = table; *(BYTE *)0x00482640 = rp; *(BYTE *)0x004829a4 = rk;
	memcpy((void *)0x004d98f8, mp, 8); memcpy((void *)0x004d9918, mk, 8); *(int *)0x004d4b98 = w0; *(int *)0x004d4ba8 = w4;
	*(void **)&o_mil_pikes = op; *(void **)&o_mil_strength = os; *(void **)&gp_mil_melee = om; g_milHooked = hooked; g_liveSpear = live;
}

/* The county by whose name the red arrows stand: the one before the zoomed-out draw, while that draw changes it. */
TEST(county_arrows_keep_their_county_in_the_zoomed_out_draw)
{
	int was = *(int *)0x0057c93c;
	*(int *)0x0057c93c = 3; CHECK_EQ(county_shown(), 3);
	g_czCounty = 3; *(int *)0x0057c93c = 9; CHECK_EQ(county_shown(), 3);
	g_czCounty = 0; CHECK_EQ(county_shown(), 9);
	*(int *)0x0057c93c = was;
}

/* F11 Units: a neutral county's unarmed defenders as spearmen; nobody else's. */
static int t_nd[4]; static int __cdecl t_nd_raise(int r, int c, int a, int b) { t_nd[0] = r; t_nd[1] = c; t_nd[2] = a; t_nd[3] = b; return 7; }
TEST(neutral_defenders_as_spearmen)
{
	int *k = (int *)0x0053f6a0, *l = k + 0x80 / 4 * 2; void *was = (void *)gp_raise;
	*(int *)0x00553030 = 0;
	t_shipped_settings(); jen_sync();
	CHECK(!g_jenSpear); CHECK_EQ(NEUTRAL_CALL + 5 + *(DWORD *)(NEUTRAL_CALL + 1), (DWORD)h_raise_defence);
	gp_raise = t_nd_raise;
	memset(k, 0, 0x300); k[0] = 120; k[16] = 40; k[20] = 80; k[28] = 240; *(int *)0x0057c04c = 500;
	CHECK_EQ(h_raise_defence(0, 5, 0, 3), 7); CHECK_EQ(k[0], 120); CHECK_EQ(k[16], 40);         // off: the game's own
	CHECK(t_nd[0] == 0 && t_nd[1] == 5 && t_nd[2] == 0 && t_nd[3] == 3);
	menu_change(M_JEN_NEUTRAL); CHECK_EQ(g_liveSpear, 1);
	h_raise_defence(0, 5, 0, 0);
	CHECK_EQ(k[0], 0); CHECK_EQ(k[16], 160); CHECK_EQ(k[20], 80); CHECK_EQ(k[28], 240); CHECK_EQ(*(int *)0x0057c04c, 620);
	l[0] = 90; l[16] = 10; h_raise_defence(2, 6, 0, 0); CHECK_EQ(l[0], 90); CHECK_EQ(l[16], 10); // a lord's county: not
	*(int *)0x00553030 = 1; jen_sync(); CHECK_EQ(g_liveSpear, 0);                                // multiplayer: only as the host says
	*(int *)0x00553030 = 0; g_jenMods = FALSE; jen_sync(); CHECK_EQ(g_liveSpear, 0);
	g_jenMods = TRUE; jen_sync(); CHECK_EQ(g_liveSpear, 1);
	menu_reset_jen(); jen_sync(); CHECK_EQ(g_liveSpear, 0);
	memset(k, 0, 0x300); *(void **)&gp_raise = was;
	t_shipped_settings(); jen_sync();
}
