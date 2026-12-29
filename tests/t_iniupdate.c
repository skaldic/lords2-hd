/* t_iniupdate.c - new settings added to a player's lords2hd.ini at the start (hd\ini_update.h). Our own code. Included
 * by tests.c (after t_settings.c: its t_slurp and t_shipped). tests\inis\ has the ini of each release since 1.5.0. */

static char *iu_crlf(const char *rel)   // a repository file as the game writes it, with \r\n (free it)
{
	char *s = t_slurp(rel);
	if (!s) return NULL;
	char *out = malloc(2 * strlen(s) + 1), *w = out;
	for (char *p = s; *p; p++) {
		if (*p == '\r') continue;
		if (*p == '\n') *w++ = '\r';
		*w++ = *p;
	}
	*w = 0;
	free(s);
	return out;
}
static char *iu_ini(int *n)   // the test's lords2hd.ini (free it), NULL = there is none
{
	FILE *f = fopen(g_iniPath, "rb");
	if (!f) return NULL;
	fseek(f, 0, SEEK_END); long len = ftell(f); fseek(f, 0, SEEK_SET);
	char *s = malloc(len + 1);
	int got = (int)fread(s, 1, len, f);
	s[got] = 0;
	if (n) *n = got;
	fclose(f);
	return s;
}
static BOOL iu_is(const char *text, int n)   // the ini is exactly this
{
	int m = 0;
	char *s = iu_ini(&m);
	BOOL same = s && m == n && !memcmp(s, text, n);
	free(s);
	return same;
}
static BOOL iu_no_temp(void)   // nothing of the update is left beside the ini
{
	char p[MAX_PATH + 8];
	snprintf(p, sizeof p, "%s.new", g_iniPath);
	return GetFileAttributesA(p) == INVALID_FILE_ATTRIBUTES;
}
static BOOL iu_get(const char *sec, const char *key, const char *want)   // want NULL = not there
{
	char v[256];
	GetPrivateProfileStringA(sec, key, "\x01", v, sizeof v, g_iniPath);
	if (want ? !strcmp(v, want) : v[0] == '\x01') return TRUE;
	printf("    [%s] %s is '%s', not '%s'\n", sec, key, v[0] == '\x01' ? "(missing)" : v, want ? want : "(missing)");
	return FALSE;
}
static BOOL iu_keeps_lines(const char *was, const char *now)   // every line of was is in now, in the same order
{
	while (*was) {
		int len = (int)strcspn(was, "\r\n");
		for (;;) {
			int m = (int)strcspn(now, "\r\n");
			BOOL same = m == len && !memcmp(was, now, len);
			now += m; if (*now == '\r') now++; if (*now == '\n') now++;
			if (same) break;
			if (!*now) { printf("    lost or moved: %.*s\n", len, was); return FALSE; }
		}
		was += len; if (*was == '\r') was++; if (*was == '\n') was++;
	}
	return TRUE;
}
static void iu_put_ini(const char *text) { t_write("lords2hd.ini", text, strlen(text)); }

TEST(ini_update_without_an_ini_writes_the_shipped_one)
{
	char *ship = iu_crlf("hd\\lords2hd.ini");
	REQUIRE(ship);
	CHECK(ini_add_missing() > 50);
	CHECK(iu_is(ship, (int)strlen(ship)));      // byte for byte
	CHECK(iu_get("Patch", "IniVersion", "1.5.0"));   // so the installer never takes it for an old one
	CHECK(iu_no_temp());
	CHECK_EQ(ini_add_missing(), 0);
	CHECK(iu_is(ship, (int)strlen(ship)));
	free(ship);
}

TEST(ini_update_leaves_an_up_to_date_ini_alone)
{
	char *ship = iu_crlf("hd\\lords2hd.ini");
	REQUIRE(ship);
	iu_put_ini(ship);
	SetFileAttributesA(g_iniPath, FILE_ATTRIBUTE_READONLY);   // (not even opened for writing: no complaint)
	CHECK_EQ(ini_add_missing(), 0);
	CHECK(iu_is(ship, (int)strlen(ship)));
	SetFileAttributesA(g_iniPath, FILE_ATTRIBUTE_NORMAL);
	free(ship);
}

TEST(ini_update_puts_each_setting_back_where_it_ships)
{
	// each setting in turn taken out with its notes: the update must give back exactly the shipped file
	char *ship = iu_crlf("hd\\lords2hd.ini");
	REQUIRE(ship);
	const char *end = ship + strlen(ship), *next, *notes = ship;
	char sec[64] = "", name[64], *cut = malloc(strlen(ship) + 1);
	int tried = 0, off = 0;
	for (const char *p = ship; p < end; p = next) {
		int kind = ini_line(p, end, name, sizeof name, &next);
		if (kind == INI_NOTE) continue;
		if (kind == INI_SECTION) lstrcpynA(sec, name, sizeof sec);
		if (kind == INI_KEY && strcmp(sec, "Patch")) {
			memcpy(cut, ship, notes - ship);
			strcpy(cut + (notes - ship), next);
			iu_put_ini(cut);
			int added = ini_add_missing();
			if (added != 1 || !iu_is(ship, (int)strlen(ship))) { printf("    [%s] %s: %d added\n", sec, name, added); off++; }
			tried++;
		}
		notes = next;
	}
	CHECK(tried > 50);
	CHECK_EQ(off, 0);
	free(cut); free(ship);
}

TEST(ini_update_keeps_every_choice_in_older_inis)
{
	static const char *const kOld[] = { "1.5.0", "1.6.0", "1.7.0" };
	char *ship = iu_crlf("hd\\lords2hd.ini");
	REQUIRE(ship);
	for (int k = 0; k < 3; k++) {
		char rel[64];
		snprintf(rel, sizeof rel, "tests\\inis\\lords2hd-%s.ini", kOld[k]);
		char *old = iu_crlf(rel);
		REQUIRE(old);
		// every value changed, lines of the player's own added
		char *mine = malloc(4 * strlen(old) + 512), name[64], sec[64] = "", key[64], v[256], want[256];
		const char *end = old + strlen(old), *next;
		int w = 0;
		for (const char *p = old; p < end; p = next) {
			int kind = ini_line(p, end, name, sizeof name, &next), len = (int)strcspn(p, "\r\n");
			if (kind == INI_SECTION) lstrcpynA(sec, name, sizeof sec);
			w += sprintf(mine + w, "%.*s%s\r\n", len, p, kind == INI_KEY && strcmp(sec, "Patch") ? "77" : "");
			if (kind == INI_SECTION && !strcmp(sec, "Display")) w += sprintf(mine + w, "; my own note\r\nMyOwnKey=5\r\n");
		}
		sprintf(mine + w, "\r\n[Tutorial]\r\nSeen=3\r\n\r\n[My section]\r\nWide=12\r\n");
		iu_put_ini(mine);

		int added = ini_add_missing(), total = 0, kept = 0;
		CHECK(added > 0);
		char *now = iu_ini(NULL);
		REQUIRE(now);
		CHECK(iu_keeps_lines(mine, now));
		CHECK(iu_get("Display", "MyOwnKey", "5"));
		CHECK(iu_get("Tutorial", "Seen", "3"));
		CHECK(iu_get("My section", "Wide", "12"));
		CHECK(iu_get("Patch", "IniVersion", "1.5.0"));
		// every shipped setting is there: the player's value if they had it, else the default
		end = ship + strlen(ship);
		char oldPath[MAX_PATH];
		t_repo(oldPath, sizeof oldPath, rel);
		for (const char *p = ship; p < end; p = next) {
			int kind = ini_line(p, end, key, sizeof key, &next);
			if (kind == INI_SECTION) lstrcpynA(sec, key, sizeof sec);
			if (kind != INI_KEY || !strcmp(sec, "Patch")) continue;
			GetPrivateProfileStringA(sec, key, "\x01", v, sizeof v, oldPath);
			BOOL had = v[0] != '\x01';
			if (had) { snprintf(want, sizeof want, "%s77", v); kept++; }
			else t_shipped(sec, key, want, sizeof want);
			CHECK(iu_get(sec, key, want));
			total++;
		}
		CHECK(kept > 30);
		CHECK_EQ(added, total - kept);
		// the next start changes nothing
		CHECK_EQ(ini_add_missing(), 0);
		CHECK(iu_is(now, (int)strlen(now)));
		CHECK(iu_no_temp());
		free(now); free(mine); free(old);
	}
	free(ship);
}

/* 1.10.3 shipped MercenaryFix=1: after an update the fix is off for those players too, and their line stays as it was. */
TEST(ini_update_the_mercenary_fix_starts_off)
{
	iu_put_ini("[Game]\r\nMercenaryFix=1\r\nWheatFix=1\r\n");
	CHECK(ini_add_missing() > 0);
	CHECK(iu_get("Game", "MercenaryFix", "1"));
	CHECK(iu_get("Game", "MercenariesHiredOnce", "0"));
	t_fix_sites(); install_game_fixes();
	CHECK(g_canMercs && !g_fixMercs);
	menu_change(M_MERCS);
	CHECK(g_fixMercs && iu_get("Game", "MercenariesHiredOnce", "1"));   // and the window's row turns it on
	t_shipped_settings();
}

/* The unit cards are on for players who update as well: their ini has ArmyBar=1 from before them. Off stays off, and what
 * the window's row is turned to is kept by the next start. */
TEST(ini_update_turns_the_unit_cards_on_but_not_a_bar_that_is_off)
{
	static const struct { const char *ini; int bar; } k[] = { { "1", 2 }, { "0", 0 }, { "2", 2 } };
	for (int i = 0; i < 3; i++) {
		char s[64]; snprintf(s, sizeof s, "[Display]\r\nWide=1\r\nArmyBar=%s\r\n", k[i].ini);
		iu_put_ini(s);
		CHECK(ini_add_missing() > 0);
		CHECK(iu_get("Display", "ArmyBar", k[i].ini)); CHECK(iu_get("Display", "UnitCards", "1"));
		read_settings();
		CHECK_EQ(g_abBar, k[i].bar);
	}
	for (int n = 0; n < 4; n++) {        // each choice of the row
		menu_change(M_ABAR);
		int was = g_abBar;
		CHECK_EQ(ini_add_missing(), 0);
		read_settings();
		CHECK_EQ(g_abBar, was);
	}
	t_shipped_settings();
}

TEST(ini_update_reads_the_ini_as_windows_does)
{
	// other letter case, spaces, a key twice (the first one counts), no line end after the last line
	static const char odd[] = "[DISPLAY]\r\n  wide = 0\r\nWIDE=1\r\nhdtext=1\r\n [game] \r\nmopupfix=0";
	iu_put_ini(odd);
	CHECK(ini_add_missing() > 0);
	char *now = iu_ini(NULL);
	REQUIRE(now);
	CHECK(iu_keeps_lines(odd, now));
	CHECK(iu_get("Display", "Wide", "0"));
	CHECK(iu_get("Game", "MopUpFix", "0"));
	CHECK(iu_get("Display", "BlueShield", "1"));
	CHECK(strstr(now, "\nWide=") == NULL);          // (no second one)
	CHECK(strstr(now, "\nMopUpFix=") == NULL);
	CHECK(strstr(now, "\n[Display]") == NULL);
	free(now);
	CHECK_EQ(ini_add_missing(), 0);

	// \n line ends stay \n
	iu_put_ini("[Display]\nWide=0\n");
	CHECK(ini_add_missing() > 0);
	now = iu_ini(NULL);
	REQUIRE(now);
	CHECK(strchr(now, '\r') == NULL);
	CHECK(iu_get("Display", "Wide", "0"));
	free(now);
	CHECK_EQ(ini_add_missing(), 0);

	// an empty file is an ini without settings
	iu_put_ini("");
	CHECK(ini_add_missing() > 50);
	CHECK(iu_get("Patch", "IniVersion", NULL));
	CHECK_EQ(ini_add_missing(), 0);
}

TEST(ini_update_utf8_mark)
{
	// saved by Notepad as UTF-8 with its mark: whatever Windows makes of it, no value changes and it doesn't grow at
	// every start
	static const char text[] = "\xEF\xBB\xBF; my settings\r\n[Display]\r\nWide=0\r\n";
	iu_put_ini(text);
	ini_add_missing();
	CHECK(iu_get("Display", "Wide", "0"));
	int n = 0;
	char *now = iu_ini(&n);
	REQUIRE(now);
	CHECK(iu_keeps_lines(text, now));
	ini_add_missing();
	CHECK(iu_is(now, n));
	free(now);
}

TEST(ini_update_never_marks_an_old_ini_as_new)
{
	// from before 1.5.0: without IniVersion the installer still replaces it once (lords2hd.iss)
	iu_put_ini("[Display]\r\nWide=0\r\n");
	CHECK(ini_add_missing() > 0);
	CHECK(iu_get("Patch", "IniVersion", NULL));
	CHECK(iu_get("Display", "Wide", "0"));
	iu_put_ini("[Patch]\r\n\r\n[Display]\r\nWide=0\r\n");
	CHECK(ini_add_missing() > 0);
	CHECK(iu_get("Patch", "IniVersion", NULL));
}

TEST(ini_update_unit_stats_stay_the_players)
{
	// a missing [Units] key is the game's own value (the F9 panel deletes them): none is ever added
	iu_put_ini("[Units]\r\nKnightMeleeStrength=30\r\n");
	CHECK(ini_add_missing() > 0);
	char keys[512] = "";
	GetPrivateProfileStringA("Units", NULL, "", keys, sizeof keys, g_iniPath);
	CHECK(!strcmp(keys, "KnightMeleeStrength"));
	CHECK_EQ((int)strlen(keys) + 2, (int)GetPrivateProfileStringA("Units", NULL, "", keys, sizeof keys, g_iniPath) + 1);   // (only one)
	CHECK(iu_get("Units", "KnightMeleeStrength", "30"));
}

TEST(ini_update_multiplayer_waits_for_lotr2net)
{
	// dplayx.dll moves in only the lotr2net.ini settings lords2hd.ini doesn't have: none is added before that
	static const char net[] = "mpfix=0\r\n";
	char p[MAX_PATH];
	REQUIRE(t_write("lotr2net.ini", net, sizeof net - 1));
	iu_put_ini("[Display]\r\nWide=0\r\n\r\n[Multiplayer]\r\nhost=example\r\n");
	CHECK(ini_add_missing() > 0);
	CHECK(iu_get("Multiplayer", "MpLogs", NULL));
	CHECK(iu_get("Multiplayer", "host", "example"));
	DeleteFileA(g_iniPath);
	CHECK(ini_add_missing() > 0);               // no ini: the rest is written
	CHECK(iu_get("Multiplayer", "MpLogs", NULL));
	CHECK(iu_get("Patch", "IniVersion", "1.5.0"));
	t_path(p, sizeof p, "lotr2net.ini");
	DeleteFileA(p);
	CHECK_EQ(ini_add_missing(), 1);
	CHECK(iu_get("Multiplayer", "MpLogs", "1"));
}

TEST(ini_update_failures_leave_the_ini_as_it_was)
{
	static const char text[] = "[Display]\r\nWide=0\r\n";
	int n = sizeof text - 1;
	char p[MAX_PATH + 8];
	snprintf(p, sizeof p, "%s.new", g_iniPath);

	iu_put_ini(text);                           // read-only
	SetFileAttributesA(g_iniPath, FILE_ATTRIBUTE_READONLY);
	CHECK_EQ(ini_add_missing(), -1);
	CHECK(iu_is(text, n)); CHECK(iu_no_temp());
	SetFileAttributesA(g_iniPath, FILE_ATTRIBUTE_NORMAL);

	CreateDirectoryA(p, NULL);                  // the new file can't be made
	CHECK_EQ(ini_add_missing(), -1);
	CHECK(iu_is(text, n));
	RemoveDirectoryA(p);

	// another program has the ini open: it can't be replaced
	HANDLE h = CreateFileA(g_iniPath, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
	REQUIRE(h != INVALID_HANDLE_VALUE);
	CHECK_EQ(ini_add_missing(), -1);
	CloseHandle(h);
	CHECK(iu_is(text, n)); CHECK(iu_no_temp());

	static const char utf16[] = "\xFF\xFE[\0D\0]\0\r\0\n";   // saved as Unicode
	t_write("lords2hd.ini", utf16, sizeof utf16 - 1);
	CHECK_EQ(ini_add_missing(), -1);
	CHECK(iu_is(utf16, sizeof utf16 - 1)); CHECK(iu_no_temp());

	static const char nul[] = "[Display]\r\n\0Wide=0\r\n";   // damaged
	t_write("lords2hd.ini", nul, sizeof nul - 1);
	CHECK_EQ(ini_add_missing(), -1);
	CHECK(iu_is(nul, sizeof nul - 1)); CHECK(iu_no_temp());

	iu_put_ini(text);                           // and once nothing is in the way, it works
	CHECK(ini_add_missing() > 0);
	CHECK(iu_get("Display", "Wide", "0"));
}

TEST(ini_update_release_zip_has_no_ini)
{
	// the default ini is staged only after the zip is made (it would replace a player's when unzipped), for the installer
	char *rel = t_slurp("tools\\make_release.ps1");
	REQUIRE(rel);
	const char *zip = strstr(rel, "::CreateFromDirectory($stage, $zip"), *ini = strstr(rel, "\"$stage\\lords2hd.ini\""), *setup = strstr(rel, "& $iscc ");
	CHECK(zip && ini && setup);
	CHECK(zip < ini && ini < setup);
	CHECK(strstr(rel, "the zip has a lords2hd.ini") != NULL);
	free(rel);
}
