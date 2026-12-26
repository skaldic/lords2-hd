/* t_weblink.c - links that bring a map from the map editor's site (hd\weblink.h), and saves finding their own map again
 * (hd\mods.h, maps_for_save). No test uses the network: the site's answer is made up (t_link_get). */

TEST(link_only_a_map_name_is_taken)
{
	static const char *const kBad[] = { "lords2hd:", "lords2hd://map/", "lords2hd://mods/a", "lords2hd://map/../x", "lords2hd://map/a/b",
		"lords2hd://map/A", "lords2hd://map/a%2e", "lords2hd://map/a&slug=b", "lords2hd://map/a.l2map", "lords2hd://map/a\\b",
		"lords2hd://map/-a", "lords2hd://map/http://x", "https://map/a", "" };
	char s[LINK_SLUG + 1];
	for (int i = 0; i < (int)(sizeof kBad / sizeof *kBad); i++) { CHECK(!link_parse(kBad[i], s, sizeof s)); CHECK(!s[0]); }
	CHECK(link_parse("lords2hd://map/four-tress-06ea0d", s, sizeof s) && !strcmp(s, "four-tress-06ea0d"));
	CHECK(link_parse("LORDS2HD://map/four-tress-06ea0d/\"", s, sizeof s) && !strcmp(s, "four-tress-06ea0d"));
	CHECK(link_parse("lords2hd:map/a1", s, sizeof s) && !strcmp(s, "a1"));
	char longUrl[300] = "lords2hd://map/";
	memset(longUrl + 15, 'a', 200); longUrl[215] = 0;
	CHECK(!link_parse(longUrl, s, sizeof s));
}

TEST(link_is_found_on_the_command_line)
{
	CHECK(link_from_command_line("\"D:\\Games\\Lords of the Realm II\\Lords2.exe\" \"lords2hd://map/abc-1\""));
	CHECK(!g_linkBad && !strcmp(g_linkSlug, "abc-1"));
	CHECK(link_from_command_line("Lords2.exe lords2hd://other/abc"));
	CHECK(g_linkBad && !g_linkSlug[0]);
	CHECK(!link_from_command_line("\"D:\\lords2hd\\Lords2.exe\""));
	CHECK(!link_from_command_line("Lords2.exe xlords2hd://map/a"));
	CHECK(!g_linkBad && !g_linkSlug[0]);
}

TEST(link_folder_fits_a_mods_name)
{
	char f[MOD_NAME], slug[LINK_SLUG + 1];
	link_folder("four-tress-06ea0d", f, sizeof f);
	CHECK(!strcmp(f, "web-four-tress-06ea0d"));
	memset(slug, 'a', LINK_SLUG); slug[LINK_SLUG] = 0;
	memcpy(slug + LINK_SLUG - 7, "-06ea0d", 7);
	link_folder(slug, f, sizeof f);
	CHECK(mods_name_ok(f));
	CHECK(!strcmp(f + lstrlenA(f) - 7, "-06ea0d"));
}

static BYTE t_linkB[LINK_MAX + 10];
static int t_linkN, t_linkCalls;
static DWORD t_linkStatus;
static char t_linkPath[256];
static int t_link_get(const char *path, BYTE *buf, int cap, DWORD *status)
{
	t_linkCalls++;
	lstrcpynA(t_linkPath, path, sizeof t_linkPath);
	*status = t_linkStatus;
	if (t_linkN > 0) memcpy(buf, t_linkB, min(t_linkN, cap));
	return t_linkN;
}
// The site gives a map with these counties (shift moves their borders) and this name.
static void t_link_map(BYTE tag, int shift, const char *name)
{
	memset(t_linkB, 0, sizeof t_linkB);
	t_linkB[0] = tag;
	for (int i = 0; i < 4096; i++) t_linkB[0x5000 + i] = (BYTE)(i < 1000 + shift ? 1 : i < 2000 ? 2 : 0);
	memset(t_linkB + L2MAP_REC, tag, L2MAP_MINI);
	lstrcpyA((char *)t_linkB + L2MAP_BIN, name);
	t_linkN = L2MAP_BIN + lstrlenA(name) + 1;
	t_linkStatus = 200;
}
static int t_link_on(const char *folder) { return GetPrivateProfileIntA("Mods", folder, -1, g_iniPath); }

TEST(link_puts_the_map_in_a_mod_and_the_last_one_is_on)
{
	char name[MOD_NAME];
	BOOL old;
	t_mods_off();
	t_mods_ini("Mine=1\nweb-by-hand=1\n");
	g_linkGet = t_link_get;
	t_link_map(0x11, 0, "First Map With A Long Name");
	CHECK(!link_install("first-map-000001", name, sizeof name, &old));
	CHECK(!old);
	CHECK(!strcmp(t_linkPath, "/roadmap/api/maps.php?action=download&slug=first-map-000001"));
	CHECK(!strcmp(name, "First Map With A Long Name"));
	CHECK_EQ(t_link_on("web-first-map-000001"), 1);
	CHECK_EQ(t_link_on("web-by-hand"), 0);
	CHECK_EQ(t_link_on("Mine"), 1);                       // (the player's own mods: untouched)
	CHECK_EQ(link_others("web-first-map-000001", FALSE), 0);
	CHECK_EQ(link_others("web-second", FALSE), 1);
	mods_init(g_iniPath);
	REQUIRE(g_mapN == 1);
	CHECK_EQ(g_maps[0].data[0], 0x11);
	DWORD hash = g_modHash;
	t_link_map(0x22, 50, "Second");
	CHECK(!link_install("second-000002", name, sizeof name, &old));
	CHECK_EQ(t_link_on("web-first-map-000001"), 0);
	mods_init(g_iniPath);
	REQUIRE(g_mapN == 1);
	CHECK_EQ(g_maps[0].data[0], 0x22);
	CHECK(g_modHash != hash);
	// the first again: as a player who only ever opened that one
	t_link_map(0x11, 0, "First Map With A Long Name");
	CHECK(!link_install("first-map-000001", name, sizeof name, &old));
	mods_init(g_iniPath);
	CHECK_EQ(g_modHash, hash);
	g_linkGet = link_get;
	t_mods_off();
}

TEST(link_what_is_not_a_map_changes_nothing)
{
	char name[MOD_NAME];
	BOOL old;
	t_mods_off();
	t_mods_ini("web-kept=1\n");
	g_linkGet = t_link_get;
	t_linkStatus = 200; t_linkN = 20; memcpy(t_linkB, "{\"error\":\"no map\"}   ", 20);
	CHECK(link_install("bad-000003", name, sizeof name, &old) != NULL);
	t_link_map(0x33, 0, "X"); t_linkB[0x5000] = 200;      // a county the game doesn't have
	CHECK(link_install("bad-000003", name, sizeof name, &old) != NULL);
	t_linkN = -3;
	CHECK(link_install("bad-000003", name, sizeof name, &old) != NULL);
	t_linkN = -2; t_linkStatus = 404;
	CHECK(strstr(link_install("bad-000003", name, sizeof name, &old), "doesn't have this map") != NULL);
	t_linkN = -1; t_linkStatus = 0;
	CHECK(strstr(link_install("bad-000003", name, sizeof name, &old), "internet") != NULL);
	CHECK_EQ(t_link_on("web-kept"), 1);
	CHECK_EQ(t_link_on("web-bad-000003"), -1);
	// a map already here, the site away: the copy here
	t_link_map(0x44, 0, "Here");
	CHECK(!link_install("here-000004", name, sizeof name, &old) && !old);
	t_linkN = -1; t_linkStatus = 0; name[0] = 0;
	CHECK(!link_install("here-000004", name, sizeof name, &old));
	CHECK(old && !strcmp(name, "Here"));
	g_linkGet = link_get;
	t_mods_off();
}

static void t_save_on(const BYTE *map, int slot)   // the cells and the slot as a save on this map leaves them
{
	BYTE *g = (BYTE *)0x00522f90;
	for (int i = 0; i < 4096; i++) g[i * 8 + 7] = map[0x5000 + i];
	*(int *)0x0053f034 = slot;
}

// The game's save reader: the cells and the slot, then the minimap, all in one function.
static BYTE t_saveMap[L2MAP_REC];
static int t_miniSlot;
static void __cdecl t_mini_load(unsigned which) { (void)which; t_miniSlot = g_saveSlot; }
static int __cdecl t_save_load(const char *name) { (void)name; t_save_on(t_saveMap, 24); h_mini_load(24); return 0; }

TEST(saves_have_their_own_map_before_the_game_reads_its_minimap)
{
	char name[MOD_NAME];
	BOOL old;
	save_read_t oldLoad = o_save_read;
	__typeof__(o_mini_load) oldMini = o_mini_load;
	__typeof__(g_buildCostMap) oldBuild = g_buildCostMap;
	t_mods_off();
	t_mods_ini("");
	g_linkGet = t_link_get;
	t_link_map(0x61, 0, "Old");
	memcpy(t_saveMap, t_linkB, sizeof t_saveMap);
	CHECK(!link_install("old-000007", name, sizeof name, &old));
	t_link_map(0x62, 90, "New");
	CHECK(!link_install("new-000008", name, sizeof name, &old));
	mods_init(g_iniPath);
	o_save_read = t_save_load; o_mini_load = t_mini_load; g_buildCostMap = t_game_build_cost_map;
	t_miniSlot = -5;
	h_save_read("a.sav");
	CHECK_EQ(t_miniSlot, 0);          // the save's map was in place when the minimap was read
	memcpy(t_saveMap, t_linkB, sizeof t_saveMap);
	h_save_read("b.sav");
	CHECK_EQ(t_miniSlot, -1);         // and gone again for a save on the map that is on
	h_mini_load(24);
	CHECK(!g_mapsReading);
	o_save_read = oldLoad; o_mini_load = oldMini; g_buildCostMap = oldBuild;
	g_linkGet = link_get;
	t_mods_off();
}

TEST(saves_find_their_own_map_again)
{
	char name[MOD_NAME];
	BOOL old;
	static BYTE eng[40000], dat[L2MAP_REC], first[L2MAP_REC];
	t_mods_off();
	t_mods_ini("");
	g_linkGet = t_link_get;
	t_link_map(0x51, 0, "Old One");
	memcpy(first, t_linkB, sizeof first);
	CHECK(!link_install("old-one-000005", name, sizeof name, &old));
	t_link_map(0x52, 70, "New One");
	CHECK(!link_install("new-one-000006", name, sizeof name, &old));
	mods_init(g_iniPath);
	REQUIRE(g_mapN == 1);
	int n = maps_eng("l2.eng", eng, t_eng_build(eng, sizeof eng), sizeof eng, 0);
	CHECK(n > 0 && !strcmp(t_eng_get(eng, 101, 24), "New One"));
	// a save on the map that is on: nothing to do
	t_save_on(t_linkB, 24);
	maps_for_save();
	CHECK_EQ(g_saveSlot, -1);
	// a save on the earlier link's map: its record, its minimap and its names
	t_save_on(first, 24);
	maps_for_save();
	CHECK_EQ(g_saveSlot, 0);
	CHECK(!strcmp(t_eng_get(eng, 101, 24), "Old One"));
	maps_dat_overlay("l2_maps.dat", dat, sizeof dat, 24L * L2MAP_REC);
	CHECK(!memcmp(dat, first, sizeof dat));
	BYTE px = 0;
	maps_pl8_read(0, &px, 1, L2MAP_PL8_HEAD);
	CHECK_EQ(px, 0x51);
	// a new game: the map that is on
	maps_save_clear();
	CHECK_EQ(g_saveSlot, -1);
	CHECK(!strcmp(t_eng_get(eng, 101, 24), "New One"));
	maps_dat_overlay("l2_maps.dat", dat, sizeof dat, 24L * L2MAP_REC);
	CHECK_EQ(dat[0], 0x52);
	// a map no one has, one of the game's own slots, and a multiplayer game: left alone
	first[0x5000] = 9;
	t_save_on(first, 24); maps_for_save(); CHECK_EQ(g_saveSlot, -1);
	first[0x5000] = 1;
	t_save_on(first, 3); maps_for_save(); CHECK_EQ(g_saveSlot, -1);
	t_save_on(first, 24);
	*(int *)0x00553030 = 1; maps_for_save(); *(int *)0x00553030 = 0;
	CHECK_EQ(g_saveSlot, -1);
	g_linkGet = link_get;
	t_mods_off();
}
