// Settings profiles: the rules and battle settings saved under a name and loaded again (Settings > Profiles).
// Each is a small text file of its own in the game's profiles folder, so players can send them to each other.
// A profile holds what changes how a game plays: Jen With a B's Mods, the unit stats and costs, the castles and the
// battle fixes and tactics (kProf). It never holds how this PC shows or controls the game (display, keys, alerts,
// Run as administrator), nor what only concerns this player's screen (MpMessageFix), so another player's profile
// can't break anybody's picture. Included by lords2hd.c after every switch it names.
//
// A file is another PC's: every value is held to what the ini may hold (prof_clean), a key it lacks takes the
// patch's default, keys it has beyond these are ignored, and its name has to be a plain one (prof_name_ok).
#define PROF_FILES 60     // the most the list shows
#define PROF_NAME PROF_NAME_MAX
#define PROF_BUILTIN 2    // the first two of the list: not files
static const char *const kProfBuiltin[PROF_BUILTIN] = { "Original game", "Recommended" };
enum { PV_PLAIN, PV_POP, PV_SIEGE };   // how a value is held: lo to hi; the population target's hundreds; EnemySieges' 0, 2, 3
// def: what the patch ships with (Recommended, and a key a file lacks); orig: the 1996 game (Original game).
static const struct { const char *key; int *var, lo, hi, def, orig, kind; } kProf[] = {
	// Jen With a B's Mods (the Game rules pages)
	{ "JenMods", &g_jenMods, 0, 1, 1, 0, 0 }, { "RationFix", &g_fixRation, 0, 1, 1, 0, 0 },
	{ "FieldDestruction", &g_jenFieldLoss, 0, 1, 1, 1, 0 }, { "Pillaging", &g_jenPillage, 0, 2, 1, 1, 0 },
	{ "NeutralSpearmen", &g_jenSpear, 0, 1, 0, 0, 0 },
	{ "InnerDoor", &g_jenDoorIn, 1, DOOR_MAX, DOOR_IN, DOOR_IN, 0 }, { "OuterDoor", &g_jenDoorOut, 1, DOOR_MAX, DOOR_OUT, DOOR_OUT, 0 },
	{ "ReclaimWork", &g_jenWork, 1, RECLAIM_MAX, RECLAIM_WORK, RECLAIM_WORK, 0 },
	{ "ReclaimPerSeason", &g_jenMen, 1, RECLAIM_MAX, RECLAIM_MEN, RECLAIM_MEN, 0 },
	{ "GarrisonLimits", &g_jenGarrison, 0, 1, 0, 0, 0 }, { "UncappedSpeed", &g_jenSpeed, 0, 1, 0, 0, 0 },
	{ "BlackDeath", &g_jenPlague, 0, 2, 0, 0, 0 }, { "PopulationTarget", &g_jenPop, 0, POP_MAX, 0, 0, PV_POP },
	{ "UncappedResources", &g_jenUncap, 0, 1, 0, 0, 0 }, { "ResourceMultiplier", &g_jenResMul, 1, RESMUL_MAX, 1, 1, 0 },
	{ "ArmySize", &g_jenArmy, ARMY_MIN, ARMY_MAX, ARMY_SIZE, ARMY_SIZE, 0 }, { "ScaledArmyIcons", &g_jenIcons, 0, 3, 0, 0, 0 },
	// the castles
	{ "OwnGarrisons", &g_garOwn, 0, 1, 0, 0, 0 }, { "PalisadeGarrison", &g_garMen[0], 1, GARRISON_MAX, 150, 150, 0 },
	{ "MotteGarrison", &g_garMen[1], 1, GARRISON_MAX, 200, 200, 0 }, { "KeepGarrison", &g_garMen[2], 1, GARRISON_MAX, 200, 200, 0 },
	{ "StoneCastleGarrison", &g_garMen[3], 1, GARRISON_MAX, 400, 400, 0 }, { "RoyalCastleGarrison", &g_garMen[4], 1, GARRISON_MAX, 600, 600, 0 },
	{ "FlagVictory", &g_flagWins, 0, 1, 1, 1, 0 }, { "CastleUpgrades", &g_castleUp, 0, 1, 0, 0, 0 }, { "SmarterLords", &g_lordsSet, 0, 1, 0, 0, 0 },
	{ "MercenariesHiredOnce", &g_fixMercs, 0, 1, 0, 0, 0 },
	// the battles
	{ "BattleAI", &g_aiLevelSet, 0, AI_LEVELS - 1, 0, 0, 0 }, { "EnemySieges", &g_lsiegeSet, 0, 3, 0, 0, PV_SIEGE },
	{ "JitterFix", &g_bfSet[BF_PATH], 0, 1, 1, 0, 0 }, { "GroupMoveFix", &g_bfSet[BF_GROUP], 0, 1, 1, 0, 0 },
	{ "EngageFix", &g_bfSet[BF_ENGAGE], 0, 1, 1, 0, 0 }, { "MopUpFix", &g_bfSet[BF_MOPUP], 0, 1, 1, 0, 0 },
	{ "PathAStar", &g_fixAStar, 0, 1, 1, 0, 0 }, { "GroupSpeed", &g_fixGroupSpeed, 0, 1, 1, 0, 0 },
	{ "GroupLanes", &g_fixGroupLanes, 0, 1, 1, 0, 0 }, { "ChokeWait", &g_fixChokeWait, 0, 1, 1, 0, 0 },
	{ "CatapultStop", &g_fixCatStop, 0, 1, 1, 0, 0 }, { "EngineWait", &g_fixEngineWait, 0, 1, 1, 0, 0 },
	{ "MoatMud", &g_moatMud, 0, 1, 1, 0, 0 }, { "MopUpArchers", &g_fixMopUpArchers, 0, 1, 0, 0, 0 },
};   // (all [Game] keys; the castle designs and [Units] have forms of their own: ProfVals)
#define PROF_KEYS ((int)(sizeof kProf / sizeof *kProf))
typedef struct { int v[PROF_KEYS], design[5], unit[UNITS][US_COUNT]; } ProfVals;   // (ints only: compared whole)
static int prof_clean(int k, int v)
{
	if (kProf[k].kind == PV_POP) return v <= 0 ? 0 : max(POP_MIN, min(POP_MAX, v)) / 100 * 100;
	if (kProf[k].kind == PV_SIEGE) return v == 2 || v == 3 ? v : 0;
	return max(kProf[k].lo, min(kProf[k].hi, v));
}
static int prof_key(const char *key) { for (int k = 0; k < PROF_KEYS; k++) if (!strcmp(kProf[k].key, key)) return k; return -1; }
static void prof_tidy(ProfVals *p)   // (2x resources and more need them uncapped, as the row's click has it)
{
	if (p->v[prof_key("ResourceMultiplier")] > 1) p->v[prof_key("UncappedResources")] = 1;
}
static void prof_builtin(ProfVals *p, int which)   // 0 the 1996 game, 1 what the patch ships with
{
	memset(p, 0, sizeof *p);
	for (int k = 0; k < PROF_KEYS; k++) p->v[k] = which ? kProf[k].def : kProf[k].orig;
	for (int u = 0; u < UNITS; u++) for (int s = 0; s < US_COUNT; s++) p->unit[u][s] = -1;
}
static void prof_live(ProfVals *p)   // the settings as they are now
{
	memset(p, 0, sizeof *p);
	for (int k = 0; k < PROF_KEYS; k++) p->v[k] = prof_clean(k, *kProf[k].var);
	for (int k = 0; k < 5; k++) p->design[k] = g_jenDesign[k];
	for (int u = 0; u < UNITS; u++) for (int s = 0; s < US_COUNT; s++) p->unit[u][s] = unit_clean(u, s, g_unitSet[u][s]);
	prof_tidy(p);
}

// ---- the files
static void prof_dir(char *out, int n) { snprintf(out, n, "%s\\profiles", g_gameDir); }
static BOOL prof_name_ok(const char *s)   // a plain file name in the letters the game's lettering has, and none of the built-in ones
{
	static const char *const kDevice[] = { "CON", "PRN", "AUX", "NUL", "COM", "LPT" };
	int n = lstrlenA(s);
	if (n < 1 || n >= PROF_NAME || s[0] == ' ' || s[n - 1] == ' ' || s[0] == '.' || s[n - 1] == '.') return FALSE;
	for (int i = 0; i < n; i++) if (s[i] < 32 || s[i] > 126 || strchr("\\/:*?\"<>|", s[i])) return FALSE;
	for (int i = 0; i < 6; i++) {   // (Windows' device names, COM1 and "con.x" too)
		int l = i < 4 ? 3 : 4;
		if (!_strnicmp(s, kDevice[i], 3) && (i < 4 || (s[3] >= '0' && s[3] <= '9')) && (!s[l] || s[l] == '.')) return FALSE;
	}
	for (int i = 0; i < PROF_BUILTIN; i++) if (!lstrcmpiA(s, kProfBuiltin[i])) return FALSE;
	return TRUE;
}
static BOOL prof_path(const char *name, char *out, int n)
{
	if (!prof_name_ok(name)) return FALSE;
	char dir[MAX_PATH];
	prof_dir(dir, sizeof dir);
	return snprintf(out, n, "%s\\%s.ini", dir, name) < n;
}
static BOOL prof_exists(const char *name)
{
	char p[2 * MAX_PATH];
	DWORD a = prof_path(name, p, sizeof p) ? GetFileAttributesA(p) : INVALID_FILE_ATTRIBUTES;
	return a != INVALID_FILE_ATTRIBUTES && !(a & FILE_ATTRIBUTE_DIRECTORY);
}
static char g_profList[PROF_FILES][PROF_NAME];   // the player's own, by name
static int g_profN;
static int prof_cmp(const void *a, const void *b) { return lstrcmpiA((const char *)a, (const char *)b); }
static void prof_scan(void)
{
	char pat[MAX_PATH + 16];
	prof_dir(pat, MAX_PATH);
	lstrcatA(pat, "\\*.ini");
	g_profN = 0;
	WIN32_FIND_DATAA fd;
	HANDLE h = FindFirstFileA(pat, &fd);
	if (h == INVALID_HANDLE_VALUE) return;
	do {
		int len = lstrlenA(fd.cFileName) - 4;
		if ((fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || len < 1 || len >= PROF_NAME || lstrcmpiA(fd.cFileName + len, ".ini")) continue;
		lstrcpynA(g_profList[g_profN], fd.cFileName, len + 1);
		if (prof_name_ok(g_profList[g_profN])) g_profN++;
	} while (g_profN < PROF_FILES && FindNextFileA(h, &fd));
	FindClose(h);
	qsort(g_profList, g_profN, sizeof *g_profList, prof_cmp);
}
static BOOL prof_read(const char *name, ProfVals *p)   // a built-in one or a file; FALSE: there is none
{
	for (int i = 0; i < PROF_BUILTIN; i++) if (!lstrcmpiA(name, kProfBuiltin[i])) { prof_builtin(p, i); return TRUE; }
	char path[2 * MAX_PATH];
	if (!prof_exists(name) || !prof_path(name, path, sizeof path)) return FALSE;
	prof_builtin(p, 1);
	for (int k = 0; k < PROF_KEYS; k++) p->v[k] = prof_clean(k, (int)GetPrivateProfileIntA("Game", kProf[k].key, kProf[k].def, path));
	for (int k = 0; k < 5; k++) {
		char s[32];
		GetPrivateProfileStringA("Game", kCdKey[k], "Original", s, sizeof s, path);
		for (int c = 0; c < cd_count(k); c++) if (!lstrcmpiA(s, kCdName[kCdChoices[k][c]])) p->design[k] = c + 1;
	}
	for (int u = 0; u < UNITS; u++)
		for (int s = 0; s < US_COUNT; s++) {
			char key[48]; snprintf(key, sizeof key, "%s%s", kUnitKey[u], kStatKey[s]);
			p->unit[u][s] = unit_clean(u, s, (int)GetPrivateProfileIntA("Units", key, -1, path));
		}
	prof_tidy(p);
	return TRUE;
}
static BOOL prof_write(const char *name, const ProfVals *p)   // whole or not at all: beside it first, then in its place
{
	char dir[MAX_PATH], path[2 * MAX_PATH], tmp[2 * MAX_PATH + 8];
	if (!prof_path(name, path, sizeof path)) return FALSE;
	prof_dir(dir, sizeof dir);
	CreateDirectoryA(dir, NULL);
	snprintf(tmp, sizeof tmp, "%s.new", path);
	FILE *f = fopen(tmp, "wb");
	if (!f) { logf_("profiles: %s can't be written (error %lu)", tmp, GetLastError()); return FALSE; }
	fprintf(f, "; Lords of the Realm II HD: a settings profile (rules and battles).\r\n"
		"; Put it in the profiles folder in the game's folder; it is then in Settings, Profiles (F10).\r\n[Game]\r\n");
	for (int k = 0; k < PROF_KEYS; k++) fprintf(f, "%s=%d\r\n", kProf[k].key, p->v[k]);
	for (int k = 0; k < 5; k++) fprintf(f, "%s=%s\r\n", kCdKey[k], p->design[k] > 0 && p->design[k] <= cd_count(k) ? kCdName[kCdChoices[k][p->design[k] - 1]] : "Original");
	fprintf(f, "[Units]\r\n");
	for (int u = 0; u < UNITS; u++) for (int s = 0; s < US_COUNT; s++) if (p->unit[u][s] >= 0) fprintf(f, "%s%s=%d\r\n", kUnitKey[u], kStatKey[s], p->unit[u][s]);
	BOOL ok = !ferror(f);
	ok = !fclose(f) && ok && MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING);
	if (!ok) { logf_("profiles: %s can't be written (error %lu)", path, GetLastError()); DeleteFileA(tmp); }
	return ok;
}

// ---- the settings from one
// Every switch set and written to lords2hd.ini as its own row's click does it (menu_change), then what those clicks run.
static void prof_apply(const ProfVals *p)
{
	BOOL jen = g_jenMods;
	for (int k = 0; k < PROF_KEYS; k++) {
		if (*kProf[k].var == p->v[k]) continue;
		*kProf[k].var = p->v[k];
		ini_set("Game", kProf[k].key, p->v[k]);
	}
	for (int k = 0; k < 5; k++) {
		if (g_jenDesign[k] == p->design[k]) continue;
		g_jenDesign[k] = p->design[k];
		WritePrivateProfileStringA("Game", kCdKey[k], g_jenDesign[k] ? kCdName[kCdChoices[k][g_jenDesign[k] - 1]] : "Original", g_iniPath);
	}
	for (int u = 0; u < UNITS; u++) for (int s = 0; s < US_COUNT; s++)
		if (g_unitSet[u][s] != p->unit[u][s]) { g_unitSet[u][s] = p->unit[u][s]; unit_write_ini(u, s); }
	mpmsg_apply(g_jenMods && g_mpMsgFix);
	if (jen != g_jenMods) *(int *)0x0056d6a0 = 1;   // (the menu bar's Mods title comes or goes)
	jen_sync();
}
static BOOL prof_locked(void) { return jen_mp_state() == 2; }   // a multiplayer game's rules are the host's

// ---- which one is in use ([Game] Profile: the one loaded or saved last)
static char g_profCur[PROF_NAME];
static void prof_settings(void)
{
	GetPrivateProfileStringA("Game", "Profile", "", g_profCur, sizeof g_profCur, g_iniPath);
	BOOL builtin = FALSE;
	for (int i = 0; i < PROF_BUILTIN; i++) builtin |= !lstrcmpiA(g_profCur, kProfBuiltin[i]);
	if (!builtin && !prof_name_ok(g_profCur)) g_profCur[0] = 0;
}
static void prof_use(const char *name)
{
	char s[PROF_NAME];
	lstrcpynA(s, name, sizeof s);   // (name may be g_profCur)
	lstrcpynA(g_profCur, s, sizeof g_profCur);
	WritePrivateProfileStringA("Game", "Profile", g_profCur, g_iniPath);
}
// The one in use and whether a setting was changed since; none loaded yet: the built-in one these settings are, if any.
static const char *prof_now(BOOL *changed)
{
	ProfVals live, p;
	prof_live(&live);
	*changed = FALSE;
	if (g_profCur[0] && prof_read(g_profCur, &p)) { *changed = memcmp(&live, &p, sizeof p) != 0; return g_profCur; }
	for (int i = PROF_BUILTIN - 1; i >= 0; i--) { prof_builtin(&p, i); if (!memcmp(&live, &p, sizeof p)) return kProfBuiltin[i]; }
	return NULL;
}
static BOOL prof_load(const char *name)
{
	ProfVals p;
	if (prof_locked() || !prof_read(name, &p)) return FALSE;
	prof_apply(&p);
	prof_use(name);
	logf_("profiles: loaded \"%s\"", name);
	return TRUE;
}
static BOOL prof_save(const char *name)
{
	ProfVals p;
	prof_live(&p);
	if (!prof_write(name, &p)) return FALSE;
	prof_use(name);
	logf_("profiles: saved \"%s\"", name);
	prof_scan();   // (last: name may be the list's)
	return TRUE;
}
static BOOL prof_new_name(char *out)   // the first free "Profile 1", "Profile 2" ..
{
	for (int i = 1; i < 1000; i++) { snprintf(out, PROF_NAME, "Profile %d", i); if (!prof_exists(out)) return TRUE; }
	return FALSE;
}
static BOOL prof_rename(const char *from, const char *to)   // (never over another one; a change of capitals only is fine)
{
	char a[2 * MAX_PATH], b[2 * MAX_PATH];
	if (!strcmp(from, to)) return TRUE;
	if (!prof_path(from, a, sizeof a) || !prof_path(to, b, sizeof b) || (lstrcmpiA(from, to) && prof_exists(to))) return FALSE;
	BOOL cur = !lstrcmpiA(g_profCur, from);
	if (!MoveFileA(a, b)) return FALSE;
	if (cur) prof_use(to);
	prof_scan();
	logf_("profiles: \"%s\" renamed \"%s\"", a, to);
	return TRUE;
}
static BOOL prof_delete(const char *name)
{
	char a[2 * MAX_PATH];
	if (!prof_path(name, a, sizeof a) || !DeleteFileA(a)) return FALSE;
	if (!lstrcmpiA(g_profCur, name)) prof_use("");
	logf_("profiles: deleted \"%s\"", name);
	prof_scan();   // (last: name may be the list's)
	return TRUE;
}

// ---- the window's page (menu_prof_draw)
static int prof_count(void) { return PROF_BUILTIN + g_profN; }
static BOOL prof_mine(int k) { return k >= PROF_BUILTIN && k < prof_count(); }
static const char *prof_name(int k) { return k < PROF_BUILTIN ? kProfBuiltin[max(k, 0)] : prof_mine(k) ? g_profList[k - PROF_BUILTIN] : ""; }
static void menu_prof_find(const char *name)   // chooses it in the list
{
	for (int k = 0; k < prof_count(); k++) if (!lstrcmpiA(prof_name(k), name)) { menu_prof_pick(k); return; }
	menu_prof_pick(0);
}
static void menu_prof_open(void)
{
	BOOL changed;
	prof_scan();
	const char *now = prof_now(&changed);
	menu_prof_find(now ? now : kProfBuiltin[1]);
}
// How many of a profile's settings that are on wait for the next start (their part of the patch wasn't put in at this one).
static int prof_waits(void)
{
	static const BYTE kRow[] = { M_BF_PATH, M_BF_GROUP, M_BF_ENGAGE, M_BF_MOPUP, M_AI, M_LSIEGE, M_ASTAR, M_GSPEED, M_LANES, M_CHOKE,
		M_CATSTOP, M_ENGWAIT, M_MOATMUD, M_MUARCH };
	int n = 0;
	for (int k = 0; k < (int)ARRAYSIZE(kRow); k++) { char v[96]; BOOL r; menu_value(kRow[k], v, sizeof v, &r); n += r != 0; }
	return n;
}
static void menu_prof_do(int b)
{
	char name[PROF_NAME];
	int k = g_menuSel;
	lstrcpynA(name, prof_name(k), sizeof name);
	BOOL again = g_profAsk == b;
	menu_prof_quiet();
	if (b >= PB_SAVE && !prof_mine(k)) return;   // (the built-in ones stay as they are)
	switch (b) {
	case PB_LOAD:
		if (prof_locked()) { snprintf(g_profMsg, sizeof g_profMsg, "Not in this game: the host decides the rules"); return; }
		{ // settings no profile has: gone once another is loaded, so asked first
			BOOL changed;
			if ((!prof_now(&changed) || changed) && !again) { g_profAsk = b; snprintf(g_profMsg, sizeof g_profMsg, "What is set now isn't saved: load again to replace it"); return; }
		}
		if (!prof_load(name)) snprintf(g_profMsg, sizeof g_profMsg, "Can't be read: %s", name);
		else snprintf(g_profMsg, sizeof g_profMsg, prof_waits() ? "%s loaded; some of it after a restart" : "Loaded: %s", name);
		return;
	case PB_NEW:   // saved under a free name at once, and that one ready to be typed over
		if (prof_count() >= PROF_BUILTIN + PROF_FILES) { snprintf(g_profMsg, sizeof g_profMsg, "The list is full: delete one first"); return; }
		if (!prof_new_name(name) || !prof_save(name)) break;
		menu_prof_find(name);
		menu_type_name(name);
		return;
	case PB_FOLDER: { char d[MAX_PATH]; prof_dir(d, sizeof d); folder_open(d); return; }
	case PB_SAVE:
		if (!again) { g_profAsk = b; return; }
		if (!prof_save(name)) break;
		menu_prof_find(name);
		snprintf(g_profMsg, sizeof g_profMsg, "Saved: %s", name);
		return;
	case PB_RENAME: menu_type_name(name); return;
	case PB_DELETE:
		if (!again) { g_profAsk = b; return; }
		if (!prof_delete(name)) break;
		menu_prof_pick(k - 1);
		snprintf(g_profMsg, sizeof g_profMsg, "Deleted: %s", name);
		return;
	}
	snprintf(g_profMsg, sizeof g_profMsg, "Windows doesn't let the game write to its folder");
}
static void menu_prof_named(void)   // Enter on a new name: kept if it can be one, else typed on
{
	char from[PROF_NAME], to[PROF_NAME];
	lstrcpynA(from, prof_name(g_menuSel), sizeof from);
	lstrcpynA(to, g_mt.s, sizeof to);
	for (int n = lstrlenA(to); n > 0 && to[n - 1] == ' '; n--) to[n - 1] = 0;
	BOOL ok = prof_rename(from, to);
	menu_type_stop();
	if (ok) menu_prof_find(to);
	snprintf(g_profMsg, sizeof g_profMsg, ok ? "Its name is now: %s" : "That name can't be used: %s", to);
}
