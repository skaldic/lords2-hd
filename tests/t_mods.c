/* t_mods.c - the mods\ folder (hd\mods.h): the load order from lords2hd.ini [Mods], which file wins, the files a mod
 * may never replace, the HD art a mod's picture hides, the multiplayer hash, and the loader and file-size hooks
 * reading a mod's file. Our own code. Included by tests.c. */

static void t_mods_ini(const char *mods)   // lords2hd.ini with this [Mods] section ("a=1\nb=0\n")
{
	char s[1024];
	snprintf(s, sizeof s, "[Display]\nEnabled=1\n\n[Mods]\n%s", mods);
	t_write("lords2hd.ini", s, strlen(s));
}
static void t_mods_file(const char *rel, const char *text) { t_write(rel, text, strlen(text)); }
static BOOL t_mods_read(const char *path, char *out, int cap)   // a whole small file as text
{
	FILE *f = fopen(path, "rb");
	if (!f) return FALSE;
	int n = (int)fread(out, 1, cap - 1, f);
	fclose(f);
	out[n < 0 ? 0 : n] = 0;
	return TRUE;
}
static void t_mods_off(void) { maps_free(); g_modN = g_modFileN = 0; g_modHash = 0; free(g_modFiles); g_modFiles = NULL; *(int *)0x00553030 = 0; }

TEST(mods_list_keeps_the_ini_order_and_skips_off_lines_and_bad_names)
{
	static const char sec[] = "BetterText=1\0Off=0\0 RedShields = 1 \0;Note=1\0bettertext=1\0..\\up=1\0a/b=1\0Yes=on\0\0";
	char names[8][MOD_NAME];
	int n = mods_parse_list(sec, names, 8);
	REQUIRE(n == 3);
	CHECK(!strcmp(names[0], "BetterText"));
	CHECK(!strcmp(names[1], "RedShields"));   // (spaces round the key and value)
	CHECK(!strcmp(names[2], "Yes"));          // ("on" counts; the repeat of BetterText and the paths don't)
	CHECK(!mods_name_ok("."));
	CHECK(!mods_name_ok("a:b"));
	CHECK(mods_name_ok("My Mod 2"));
}

TEST(mods_names_saves_and_settings_never_come_from_a_mod)
{
	char rel[MOD_REL];
	CHECK(mods_rel("L2.ENG", rel, sizeof rel) && !strcmp(rel, "l2.eng"));
	CHECK(mods_rel(".\\Title.pl8", rel, sizeof rel) && !strcmp(rel, "title.pl8"));
	CHECK(!mods_rel("C:\\x\\l2.eng", rel, sizeof rel));
	CHECK(!mods_rel("..\\l2.eng", rel, sizeof rel));
	CHECK(!mods_rel("\\l2.eng", rel, sizeof rel));
	CHECK(mods_reserved("castles.dat"));
	CHECK(mods_reserved("game1.sav"));
	CHECK(mods_reserved("lastturn.svb"));
	CHECK(mods_reserved("l2.sg2"));
	CHECK(mods_reserved("lords2.inf"));
	CHECK(mods_reserved("score.dat"));
	CHECK(mods_reserved("lords2hd.ini"));
	CHECK(mods_reserved("ddraw.dll"));
	CHECK(!mods_reserved("l2_maps.dat"));      // (maps are data a mod may change)
	CHECK(!mods_reserved("l2.eng"));
	CHECK(!mods_reserved("lords2hd/sprites/x.bin"));
}

TEST(mods_a_mod_higher_in_the_list_wins_a_file)
{
	t_mods_off();
	t_mods_ini("Top=1\nBottom=1\nUnlisted=0\n");
	t_mods_file("mods\\Top\\L2.eng", "top text");
	t_mods_file("mods\\Top\\mod.ini", "[Mod]\nName=Top Mod\n");
	t_mods_file("mods\\Bottom\\l2.eng", "bottom text");
	t_mods_file("mods\\Bottom\\BATTLES.ENG", "bottom battles");
	t_mods_file("mods\\Bottom\\castles.dat", "never");
	t_mods_file("mods\\Bottom\\game1.sav", "never");
	t_mods_file("mods\\Unlisted\\troops.eng", "never");
	mods_init(g_iniPath);
	CHECK_EQ(g_modN, 2);
	CHECK_EQ(g_modFileN, 2);   // l2.eng (Top's) and battles.eng; not castles.dat, the save, mod.ini or the unlisted mod's
	CHECK(!strcmp(g_mods[0].title, "Top Mod"));
	CHECK(!strcmp(g_mods[1].title, "Bottom"));
	char p[MAX_PATH], s[64];
	REQUIRE(mods_game_file("L2.ENG", p, sizeof p));
	CHECK(t_mods_read(p, s, sizeof s) && !strcmp(s, "top text"));
	REQUIRE(mods_game_file("battles.eng", p, sizeof p));
	CHECK(t_mods_read(p, s, sizeof s) && !strcmp(s, "bottom battles"));
	CHECK(!mods_game_file("castles.dat", p, sizeof p));
	CHECK(!mods_game_file("game1.sav", p, sizeof p));
	CHECK(!mods_game_file("troops.eng", p, sizeof p));
	CHECK(!mods_game_file("title.pl8", p, sizeof p));
	char list[100];
	mods_list_text(list, sizeof list);
	CHECK(!strcmp(list, "Top Mod, Bottom"));
	t_mods_off();
}

TEST(mods_no_section_or_no_folder_means_no_mods)
{
	t_mods_off();
	t_write("lords2hd.ini", "[Display]\nEnabled=1\n", 20);
	t_mods_file("mods\\Some\\l2.eng", "x");
	mods_init(g_iniPath);
	CHECK_EQ(g_modN, 0);
	CHECK_EQ(g_modHash, 0);
	t_mods_ini("Missing=1\n");
	mods_init(g_iniPath);
	CHECK_EQ(g_modN, 0);
	char p[MAX_PATH];
	CHECK(!mods_game_file("l2.eng", p, sizeof p));
	t_mods_off();
}

TEST(mods_hash_goes_by_the_winning_files_not_the_mods_names)
{
	t_mods_off();
	t_mods_ini("A=1\n");
	t_mods_file("mods\\A\\l2.eng", "same");
	t_mods_file("mods\\A\\lords2hd\\sprites\\x.bin", "art");
	mods_init(g_iniPath);
	DWORD h1 = g_modHash;
	CHECK(h1 != 0);
	t_mods_ini("B=1\n");                           // the same files in another folder: the same hash
	t_mods_file("mods\\B\\L2.ENG", "same");
	t_mods_file("mods\\B\\lords2hd\\sprites\\X.bin", "art");
	mods_init(g_iniPath);
	CHECK_EQ(g_modHash, h1);
	t_mods_file("mods\\B\\L2.ENG", "Same");       // one letter changed
	mods_init(g_iniPath);
	CHECK(g_modHash != h1);
	t_mods_ini("A=1\nB=1\n");                      // A wins both names: A's files, A's hash
	mods_init(g_iniPath);
	CHECK_EQ(g_modHash, h1);
	t_mods_off();
}

static BOOL t_art_is(const char *want)
{
	char p[MAX_PATH], w[MAX_PATH];
	BOOL late = art_2026(p, sizeof p, "screens", "title");
	snprintf(w, sizeof w, "%s\\lords2hd\\screens\\%s.bin", g_gameDir, want);
	return !lstrcmpiA(p, w) && late == (strstr(want, "_2026") != NULL);
}
TEST(painted_screens_fall_back_to_the_original_look)
{
	BOOL wasScreens = g_hdScreens, wasNew = g_newArt;
	t_mods_off();
	g_hdScreens = g_newArt = TRUE;
	t_mods_file("lords2hd\\screens\\title.bin", "pak title");
	CHECK(t_art_is("title"));                       // no new painting of it
	t_mods_file("lords2hd\\screens\\title_2026.bin", "pak new title");
	CHECK(t_art_is("title_2026"));
	g_newArt = FALSE; CHECK(t_art_is("title")); g_newArt = TRUE;         // the switch on Original look
	g_hdScreens = FALSE; CHECK(t_art_is("title")); g_hdScreens = TRUE;   // AI art off
	t_mods_ini("Pics=1\n");
	t_mods_file("mods\\Pics\\Title.pl8", "1x title");
	mods_init(g_iniPath);
	CHECK(t_art_is("title"));                       // a mod's own picture: not our painting over it
	t_mods_off();
	DeleteFileA("lords2hd\\screens\\title_2026.bin");
	g_hdScreens = wasScreens; g_newArt = wasNew;
}

TEST(mods_a_mods_picture_hides_the_hd_art_made_from_the_original)
{
	t_mods_off();
	t_mods_file("lords2hd\\screens\\title.bin", "pak title");
	t_mods_file("lords2hd\\screens\\start.bin", "pak start");
	t_mods_file("lords2hd\\sprites\\town1a_winter_dark.bin", "pak town");
	t_mods_file("lords2hd\\sound\\merchant.wav", "pak voice");
	t_mods_ini("Pics=1\n");
	t_mods_file("mods\\Pics\\Title.pl8", "1x title");
	t_mods_file("mods\\Pics\\Town1a.pl8", "1x town");
	t_mods_file("mods\\Pics\\Merchant.pl8", "1x merchant");   // (a picture: the merchant's voice keeps its HD sound)
	mods_init(g_iniPath);
	char p[MAX_PATH], s[64];
	snprintf(p, sizeof p, "%s\\lords2hd\\screens\\title.bin", g_gameDir);
	CHECK(!aexists(p));
	CHECK(afopen(p) == NULL);
	snprintf(p, sizeof p, "%s\\lords2hd\\screens\\start.bin", g_gameDir);
	CHECK(aexists(p));                              // not replaced: the HD painting stays
	snprintf(p, sizeof p, "%s\\lords2hd\\sprites\\town1a_winter_dark.bin", g_gameDir);
	CHECK(!aexists(p));                             // the seasonal and darker versions too
	snprintf(p, sizeof p, "%s\\lords2hd\\sound\\merchant.wav", g_gameDir);
	CHECK(aexists(p));
	// a mod that brings its HD painting along: that one
	t_mods_file("mods\\Pics\\lords2hd\\screens\\Title.bin", "mod title");
	mods_init(g_iniPath);
	snprintf(p, sizeof p, "%s\\lords2hd\\screens\\title.bin", g_gameDir);
	AFILE *a = afopen(p);
	REQUIRE(a != NULL);
	size_t n = afread(s, 1, sizeof s - 1, a); s[n] = 0;
	afclose(a);
	CHECK(!strcmp(s, "mod title"));
	// a mod below it with its own HD title: hidden too (the 1x picture above is another one)
	t_mods_file("mods\\Low\\lords2hd\\screens\\title.bin", "low title");
	t_path(p, sizeof p, "mods\\Pics\\lords2hd\\screens\\Title.bin");
	DeleteFileA(p);
	t_mods_ini("Pics=1\nLow=1\n");
	mods_init(g_iniPath);
	snprintf(p, sizeof p, "%s\\lords2hd\\screens\\title.bin", g_gameDir);
	CHECK(!aexists(p));
	t_mods_ini("Low=1\nPics=1\n");                  // Low above: its HD title over Pics' 1x one
	mods_init(g_iniPath);
	CHECK(aexists(p));
	// in a multiplayer game without the players' mods matching: none of it, the game's own and the pack's art
	*(int *)0x00553030 = 1;
	t_mods_ini("Pics=1\n");
	mods_init(g_iniPath);
	CHECK(aexists(p));
	CHECK(!mods_game_file("title.pl8", s, sizeof s));
	t_mods_off();
}

TEST(mods_hd_art_of_another_kind_of_file_stays)
{
	t_mods_off();
	t_mods_file("lords2hd\\sprites\\merchant.bin", "pak merchant");
	t_mods_ini("Voices=1\n");
	t_mods_file("mods\\Voices\\Merchant.wav", "a voice");   // a sound of that name hides no picture
	mods_init(g_iniPath);
	char p[MAX_PATH];
	snprintf(p, sizeof p, "%s\\lords2hd\\sprites\\merchant.bin", g_gameDir);
	CHECK(aexists(p));
	snprintf(p, sizeof p, "%s\\lords2hd\\sound\\merchant.wav", g_gameDir);
	CHECK_EQ(mods_hd_file(p, p, sizeof p), -1);   // but the restored voice of it
	t_mods_off();
}

static char t_modsLoaded[MAX_PATH];
static int __cdecl t_mods_load_stub(const char *name, void *buffer, unsigned size, long offset)
{
	lstrcpynA(t_modsLoaded, name, sizeof t_modsLoaded);
	FILE *f = fopen(name, "rb");
	if (!f) return 0;
	fseek(f, offset, SEEK_SET);
	int n = (int)fread(buffer, 1, size, f);
	fclose(f);
	return n;
}
static long __cdecl t_mods_size_stub(const char *name)
{
	lstrcpynA(t_modsLoaded, name, sizeof t_modsLoaded);
	WIN32_FILE_ATTRIBUTE_DATA fa;
	return GetFileAttributesExA(name, GetFileExInfoStandard, &fa) ? (long)fa.nFileSizeLow : 0;
}

TEST(mods_the_loader_and_the_size_function_read_the_mods_file)
{
	t_mods_off();
	t_mods_ini("Text=1\n");
	t_mods_file("mods\\Text\\l2.eng", "modded strings");
	static char big[9000];
	memset(big, 'x', sizeof big);
	t_write("mods\\Text\\BATTLES.ENG", big, sizeof big);
	mods_init(g_iniPath);
	load_file_t keepLoad = o_load_file;
	file_size_t keepSize = o_file_size;
	o_load_file = t_mods_load_stub;
	o_file_size = t_mods_size_stub;
	char buf[64] = "";
	int n = h_load_file("l2.eng", buf, sizeof buf - 1, 0);
	CHECK_EQ(n, 14);
	buf[n > 0 ? n : 0] = 0;
	CHECK(!strcmp(buf, "modded strings"));
	CHECK(strstr(t_modsLoaded, "\\mods\\Text\\l2.eng") != NULL);
	CHECK_EQ(h_file_size("l2.eng"), 14);
	CHECK_EQ(h_file_size("battles.eng"), 7999);        // cut to the game's 8000-byte buffer
	h_file_size("troops.eng");                         // not in the mod: the game's own name
	CHECK(!strcmp(t_modsLoaded, "troops.eng"));
	*(int *)0x00553030 = 1;                            // multiplayer, no rules: the game's own file
	h_load_file("l2.eng", buf, sizeof buf - 1, 0);
	CHECK(!strcmp(t_modsLoaded, "l2.eng"));
	o_load_file = keepLoad;
	o_file_size = keepSize;
	t_mods_off();
}

static int WINAPI t_mods_rules_get(DWORD *v) { *v = (1u << RU_MODS) | 1; return 1; }
TEST(mods_load_in_multiplayer_only_when_every_player_has_the_same)
{
	t_mods_off();
	t_mods_ini("Text=1\n");
	t_mods_file("mods\\Text\\l2.eng", "modded");
	mods_init(g_iniPath);
	char p[MAX_PATH];
	RulesGetFn keep = g_rulesGet;
	*(int *)0x00553030 = 1;
	g_rulesGet = NULL;                                 // not our dplayx
	CHECK(!mods_game_file("l2.eng", p, sizeof p));
	g_rulesGet = t_mods_rules_get;                     // the host's rules say the mods match
	CHECK(mods_game_file("l2.eng", p, sizeof p));
	*(int *)0x00553030 = 0;                            // single player: always
	g_rulesGet = NULL;
	CHECK(mods_game_file("l2.eng", p, sizeof p));
	g_rulesGet = keep;
	t_mods_off();
}

// ---- campaign maps from the map editor (.l2map) ----

TEST(maps_long_names_fit_the_list)
{
	static const char *const kC[][2] = {
		{ "Slovenia", "Slovenia" },
		{ "Centreville", "Centreville" },
		{ "Central Am.", "Central Am." },
		{ "VoncamSea5Player 2", "VoncamSe 2" },
		{ "VoncamSea5Player 13", "Voncam 13" },
		{ "The Long Island", "The Long I" },
		{ "Four Tress of X", "Four Tress" },
		{ "Winter 1268-1300", "Winter 1268" },
		{ "MMMMMMMM 7", "MMMM 7" },
		{ "", "" },
	};
	for (int i = 0; i < (int)(sizeof kC / sizeof *kC); i++) {
		char s[L2MAP_NAME];
		lstrcpynA(s, kC[i][0], sizeof s);
		l2map_short(s);
		CHECK(!strcmp(s, kC[i][1]));
		CHECK(l2map_width(s, lstrlenA(s)) <= L2MAP_SHOWN);
	}
}

// A .l2map as the editor writes it: one record whose counties are 1-3 (tag in its first byte), the minimap quarter
// filled with tag, then the names given ("Name\0Outside\0County 1\0...").
static void t_l2map_write(const char *rel, BYTE tag, const char *names, int namesLen)
{
	BYTE *b = calloc(1, L2MAP_BIN + 512);
	b[0] = tag;
	for (int i = 0; i < 4096; i++) b[0x5000 + i] = (BYTE)(i < 1000 ? 1 : i < 2000 ? 2 : i < 3000 ? 3 : 0);
	b[L2MAP_REC - 1] = tag;                         // (the record's last byte, in the 65x129 layer)
	memset(b + L2MAP_REC, tag, L2MAP_MINI);
	memcpy(b + L2MAP_BIN, names, namesLen);
	t_write(rel, b, L2MAP_BIN + namesLen);
	free(b);
}

// A small L2.eng: groups 0-102, the empty map slots' names as the game's ("map no 25", "CTY0"...).
static int t_eng_build(BYTE *buf, int cap)
{
	const int groups = 103;
	int n = 8 + groups * 4;
	memcpy(buf, "Textfile", 8);
	for (int g = 0; g < groups; g++) {
		*(DWORD *)(buf + 8 + g * 4) = (DWORD)n;
		int k = g == 100 ? 60 * 20 : g == 101 ? 60 : 2;
		for (int i = 0; i < k; i++) {
			char s[32];
			if (g == 100) snprintf(s, sizeof s, "CTY%d", i % 20);
			else if (g == 101) snprintf(s, sizeof s, "map no %d", i + 1);
			else snprintf(s, sizeof s, "\x02g%d.%d", g, i);   // (a control byte before it, as some of the game's have)
			n += snprintf((char *)buf + n, cap - n, "%s", s) + 1;
		}
	}
	return n;
}
// String index of group, the way the game finds it (FUN_004018d7).
static const char *t_eng_get(const BYTE *buf, int group, int index)
{
	const BYTE *p = buf + (*(const DWORD *)(buf + 8 + group * 4) & 0xffffff);
	while (index > 0) { if (!*p && (p[-1] > 0x1f || !p[-1])) index--; p++; }
	while (*p < 0x20) p++;
	return (const char *)p;
}

TEST(maps_eng_set_replaces_one_string_and_moves_the_groups_after_it)
{
	static BYTE buf[40000];
	int n = t_eng_build(buf, sizeof buf);
	CHECK(!strcmp(t_eng_get(buf, 101, 24), "map no 25"));
	CHECK(!strcmp(t_eng_get(buf, 5, 1), "g5.1"));
	int m = eng_set(buf, n, sizeof buf, 101, 24, "Austria and Hungary");
	CHECK_EQ(m, n + 10);
	CHECK(!strcmp(t_eng_get(buf, 101, 24), "Austria and Hungary"));
	CHECK(!strcmp(t_eng_get(buf, 101, 23), "map no 24"));
	CHECK(!strcmp(t_eng_get(buf, 101, 25), "map no 26"));
	CHECK(!strcmp(t_eng_get(buf, 102, 1), "g102.1"));   // the group after it found where it went
	m = eng_set(buf, m, sizeof buf, 100, 24 * 20 + 3, "Up");   // shorter
	CHECK(!strcmp(t_eng_get(buf, 100, 24 * 20 + 3), "Up"));
	CHECK(!strcmp(t_eng_get(buf, 100, 24 * 20 + 4), "CTY4"));
	CHECK(!strcmp(t_eng_get(buf, 101, 24), "Austria and Hungary"));
	CHECK(!strcmp(t_eng_get(buf, 5, 0), "g5.0"));     // a group before it as it was
	CHECK_EQ(eng_set(buf, m, m + 3, 101, 30, "Much too long for the room left"), m);   // no room: unchanged
	CHECK(!strcmp(t_eng_get(buf, 101, 30), "map no 31"));
	CHECK_EQ(eng_set(buf, m, sizeof buf, 400, 0, "x"), m);                             // no such group
}

// Two players with the same maps under other file names (a second download is "Alaska (1).l2map") and in other folders:
// the same hash, the same slots. The same map twice is one map. Another map, or the same with one byte changed: another hash.
TEST(maps_go_by_whats_in_them_not_by_the_file_names)
{
	static const char kA[] = "Alaska\0Sea\0Nome\0", kB[] = "Zeeland\0Sea\0", kC[] = "Alaska\0Sea\0Nome\0";
	t_mods_off();
	t_mods_ini("One=1\n");
	t_l2map_write("mods\\One\\z.l2map", 0x41, kA, sizeof kA);
	t_l2map_write("mods\\One\\a.l2map", 0x42, kB, sizeof kB);
	mods_init(g_iniPath);
	REQUIRE(g_mapN == 2);
	DWORD h1 = g_modHash;
	CHECK_EQ(g_maps[0].data[0], 0x41);               // Alaska, then Zeeland
	CHECK_EQ(g_maps[1].data[0], 0x42);
	t_mods_ini("Two=1\nThree=1\n");
	t_l2map_write("mods\\Two\\maps\\Alaska (1) (1).l2map", 0x41, kA, sizeof kA);
	t_l2map_write("mods\\Two\\maps\\Alaska.l2map", 0x41, kA, sizeof kA);
	t_l2map_write("mods\\Three\\zeeland.l2map", 0x42, kB, sizeof kB);
	mods_init(g_iniPath);
	REQUIRE(g_mapN == 2);
	CHECK_EQ(g_modHash, h1);
	CHECK_EQ(g_maps[0].data[0], 0x41);
	CHECK_EQ(g_maps[1].data[0], 0x42);
	t_l2map_write("mods\\Three\\zeeland.l2map", 0x43, kB, sizeof kB);
	mods_init(g_iniPath);
	CHECK(g_modHash != h1);
	// two different maps of one name: their contents decide, whatever the files are called
	t_mods_ini("Four=1\n");
	t_l2map_write("mods\\Four\\1.l2map", 0x51, kA, sizeof kA);
	t_l2map_write("mods\\Four\\2.l2map", 0x52, kC, sizeof kC);
	mods_init(g_iniPath);
	REQUIRE(g_mapN == 2);
	BYTE first = g_maps[0].data[0];
	DWORD h4 = g_modHash;
	t_mods_ini("Five=1\n");
	t_l2map_write("mods\\Five\\1.l2map", 0x52, kC, sizeof kC);
	t_l2map_write("mods\\Five\\2.l2map", 0x51, kA, sizeof kA);
	mods_init(g_iniPath);
	REQUIRE(g_mapN == 2);
	CHECK_EQ(g_maps[0].data[0], first);
	CHECK_EQ(g_modHash, h4);
	t_mods_off();
}

TEST(maps_from_mods_take_the_empty_slots_by_their_names)
{
	t_mods_off();
	t_mods_ini("Pack=1\n");
	static const char kA[] = "Austria\0Wilds\0Tyrol\0Vienna\0Styria\0";
	t_l2map_write("mods\\Pack\\maps\\b_austria.l2map", 0xA1, kA, sizeof kA);
	static const char kB[] = "\0";                    // no names: the file's
	t_l2map_write("mods\\Pack\\maps\\a_first.l2map", 0xB2, kB, sizeof kB);
	t_write("mods\\Pack\\maps\\broken.l2map", "short", 5);
	mods_init(g_iniPath);
	REQUIRE(g_mapN == 2);
	CHECK(!strcmp(g_maps[0].name, "a_first"));       // slot 24 (the list's 25th)
	CHECK(!strcmp(g_maps[1].name, "Austria"));       // slot 25
	CHECK(!strcmp(g_maps[1].county[0], "Wilds"));
	CHECK(!strcmp(g_maps[1].county[3], "Styria"));
	CHECK(!strcmp(g_maps[1].county[4], "CTY4"));     // (counties the file doesn't name keep the editor's)
	CHECK_EQ(g_maps[1].data[0], 0xA1);
	// the record over L2_maps.dat's empty slot 25, and only there
	static BYTE dat[L2MAP_REC + 100];
	memset(dat, 0xEE, sizeof dat);
	maps_dat_overlay("L2_maps.dat", dat, sizeof dat, 25L * L2MAP_REC - 50);
	CHECK_EQ(dat[49], 0xB2);                          // the last byte of slot 24's (a_first's) record
	CHECK_EQ(dat[50], 0xA1);                          // slot 25's first: Austria's
	CHECK_EQ(dat[50 + 0x5000], 1);                    // its counties
	CHECK_EQ(dat[50 + L2MAP_REC - 1], 0xA1);
	CHECK_EQ(dat[50 + L2MAP_REC], 0xEE);              // slot 26: none came in, as the game read it
	memset(dat, 0xEE, sizeof dat);
	maps_dat_overlay("l2.eng", dat, sizeof dat, 25L * L2MAP_REC);   // another file: nothing
	CHECK_EQ(dat[0], 0xEE);
	// in a multiplayer game whose players' mods differ: none (the game's own empty slots)
	*(int *)0x00553030 = 1;
	maps_dat_overlay("L2_maps.dat", dat, sizeof dat, 25L * L2MAP_REC);
	CHECK_EQ(dat[0], 0xEE);
	CHECK_EQ(maps_pl8_file("map07.pl8"), -1);
	t_mods_off();
}

TEST(maps_from_mods_make_up_their_minimap_file_and_show_in_the_list)
{
	t_mods_off();
	t_mods_ini("Pack=1\n");
	static const char kA[] = "One\0", kB[] = "Two\0";
	t_l2map_write("mods\\Pack\\one.l2map", 0x11, kA, sizeof kA);
	t_l2map_write("mods\\Pack\\two.l2map", 0x22, kB, sizeof kB);
	mods_init(g_iniPath);
	REQUIRE(g_mapN == 2);                             // slots 24 and 25: both in map07.pl8
	CHECK_EQ(maps_pl8_file("map07.pl8"), 0);
	CHECK_EQ(maps_pl8_file("MAP07.PL8"), 0);
	CHECK_EQ(maps_pl8_file("map08.pl8"), -1);         // (no map in slots 28-31)
	CHECK_EQ(maps_pl8_file("map01.pl8"), -1);
	// the header as the game's own map01.pl8 has it
	static BYTE f[L2MAP_PL8_SIZE + 10];
	CHECK_EQ(maps_pl8_read(0, f, sizeof f, 0), L2MAP_PL8_SIZE);
	CHECK_EQ(*(WORD *)(f + 2), 20);
	CHECK_EQ(*(DWORD *)(f + 8 + 0 * 16 + 4), 328u);
	CHECK_EQ(*(DWORD *)(f + 8 + 5 * 16 + 4), 49673u);
	CHECK_EQ(*(DWORD *)(f + 8 + 19 * 16 + 4), 189323u);
	CHECK_EQ(*(WORD *)(f + 8 + 19 * 16), 65);
	CHECK_EQ(*(WORD *)(f + 8 + 19 * 16 + 2), 129);
	CHECK_EQ(*(WORD *)(f + 8 + 15 * 16 + 8), 0x19b);
	CHECK_EQ(*(WORD *)(f + 8 + 4 * 16 + 10), 0x14c);
	CHECK_EQ(f[328], 0x11);                            // quarter 0: one's minimap
	CHECK_EQ(f[328 + L2MAP_MINI], 0x22);               // quarter 1: two's
	CHECK_EQ(f[328 + 2 * L2MAP_MINI], 0);              // quarters 2 and 3: none
	// the way the game reads a frame: its offset from the header, then its pixels
	DWORD at = 0;
	CHECK_EQ(maps_pl8_read(0, (BYTE *)&at, 4, (1 * 5 + 1) * 16 + 12), 4);
	BYTE px[16];
	CHECK_EQ(maps_pl8_read(0, px, sizeof px, at), 16);
	CHECK_EQ(px[0], 0x22);
	CHECK_EQ(maps_pl8_read(0, px, sizeof px, L2MAP_PL8_SIZE), 0);
	// the map list: map07.pl8 "exists", so the game lists 24-27; the empty 26 and 27 go
	BYTE *list = (BYTE *)0x0050a460;
	int *count = (int *)0x00554018, k = 0;
	for (int s = 0; s < 24; s++) list[k++] = (BYTE)s;
	for (int s = 24; s < 28; s++) list[k++] = (BYTE)s;
	for (int s = 40; s < 60; s++) list[k++] = (BYTE)s;
	*count = k;
	maps_list_filter();
	CHECK_EQ(*count, 24 + 2 + 20);
	CHECK_EQ(list[23], 23);
	CHECK_EQ(list[24], 24);
	CHECK_EQ(list[25], 25);
	CHECK_EQ(list[26], 40);
	CHECK_EQ(list[45], 59);
	CHECK_EQ(list[46], 0);
	t_mods_off();
}

static int __cdecl t_maps_exists_stub(const char *name) { lstrcpynA(t_modsLoaded, name, sizeof t_modsLoaded); return 0x12345600; }
TEST(maps_from_mods_reach_the_game_through_the_loader_and_the_file_check)
{
	t_mods_off();
	t_mods_ini("Pack=1\n");
	static const char kA[] = "Testland\0Wilds\0North\0";
	t_l2map_write("mods\\Pack\\t.l2map", 0x33, kA, sizeof kA);
	t_mods_file("mods\\Pack\\extra.pl8", "a picture only the mod has");
	static BYTE eng[40000];
	int engN = t_eng_build(eng, sizeof eng);
	t_write("L2.eng", eng, engN);
	static BYTE dat[26 * L2MAP_REC];
	t_write("L2_maps.dat", dat, sizeof dat);
	mods_init(g_iniPath);
	REQUIRE(g_mapN == 1);
	load_file_t keepLoad = o_load_file;
	file_exists_t keepExists = o_file_exists;
	o_load_file = t_mods_load_stub;
	o_file_exists = t_maps_exists_stub;
	char p[MAX_PATH];
	// the loader reads the game folder's files by their full path here (the stub opens what it is given)
	t_path(p, sizeof p, "L2.eng");
	static BYTE buf[60000];
	int n = h_load_file(p, buf, sizeof buf, 0);
	CHECK(n > engN);
	CHECK(!strcmp(t_eng_get(buf, 101, 24), "Testland"));
	CHECK(!strcmp(t_eng_get(buf, 100, 24 * 20 + 0), "Wilds"));
	CHECK(!strcmp(t_eng_get(buf, 100, 24 * 20 + 1), "North"));
	CHECK(!strcmp(t_eng_get(buf, 100, 24 * 20 + 2), "CTY2"));
	CHECK(!strcmp(t_eng_get(buf, 101, 25), "map no 26"));
	t_path(p, sizeof p, "L2_maps.dat");
	CHECK_EQ(h_load_file(p, buf, L2MAP_REC, 24L * L2MAP_REC), L2MAP_REC);
	CHECK_EQ(buf[0], 0x33);
	t_modsLoaded[0] = 0;
	CHECK_EQ(h_load_file("map07.pl8", buf, 16, L2MAP_PL8_HEAD), 16);
	CHECK_EQ(buf[0], 0x33);
	CHECK_EQ(t_modsLoaded[0], 0);                     // made up: the game's loader never asked
	CHECK_EQ(h_file_exists("map07.pl8"), 1);
	CHECK_EQ(h_file_exists("extra.pl8"), 1);          // a file only a mod has
	CHECK_EQ(h_file_exists("map08.pl8"), 0);          // the game's answer, in AL only: 0x00 of 0x12345600
	CHECK(!strcmp(t_modsLoaded, "map08.pl8"));
	o_load_file = keepLoad;
	o_file_exists = keepExists;
	t_mods_off();
}

// The game's map list maker as it works: each slot whose mapNN.pl8 exists (through the file check, hooked).
static int __cdecl t_maps_none_exists(const char *name) { (void)name; return 0; }
static void __cdecl t_maps_list_stub(void)
{
	BYTE *list = (BYTE *)0x0050a460;
	int k = 0;
	for (int s = 0; s < 60; s++) {
		char f[16];
		snprintf(f, sizeof f, "map%02d.pl8", s / 4 + 1);
		BOOL shipped = s < 24 || s >= 40;
		if (shipped || h_file_exists(f)) list[k++] = (BYTE)s;
	}
	*(int *)0x00554018 = k;
}
TEST(maps_from_mods_leave_the_list_when_a_multiplayer_game_turns_mods_off)
{
	t_mods_off();
	t_mods_ini("Pack=1\n");
	static const char kA[] = "One\0";
	t_l2map_write("mods\\Pack\\one.l2map", 0x11, kA, sizeof kA);
	mods_init(g_iniPath);
	REQUIRE(g_mapN == 1);
	map_list_t keepList = o_map_list;
	file_exists_t keepExists = o_file_exists;
	RulesGetFn keepRules = g_rulesGet;
	o_map_list = t_maps_list_stub;
	o_file_exists = t_maps_none_exists;
	BYTE *list = (BYTE *)0x0050a460;
	int *count = (int *)0x00554018;
	*(int *)0x0053f034 = 3;            // the picked map: France (not one from a mod)
	*(int *)0x00553030 = 0;
	h_map_list();                      // made at the start, single player: 44 + 1
	CHECK_EQ(*count, 45);
	maps_mp_sync();                    // (single player: nothing changes)
	*(int *)0x00553030 = 1;            // a multiplayer session, the rules not known yet: maps off
	g_rulesGet = NULL;
	maps_mp_sync();
	CHECK_EQ(*count, 44);
	BOOL has24 = FALSE;
	for (int i = 0; i < *count; i++) has24 |= list[i] == 24;
	CHECK(!has24);
	CHECK_EQ(*(int *)0x0053f034, 3);   // the picked map stays
	g_rulesGet = t_mods_rules_get;     // every player has the same mods: back in the list
	maps_mp_sync();
	CHECK_EQ(*count, 45);
	CHECK_EQ(list[24], 24);
	CHECK_EQ(list[25], 40);
	*(int *)0x00553030 = 0;
	maps_mp_sync();
	o_map_list = keepList;
	o_file_exists = keepExists;
	g_rulesGet = keepRules;
	t_mods_off();
}

TEST(maps_from_mods_the_hooks_go_in)   // the file check and the map list, on the real exe
{
	t_mods_off();
	t_mods_ini("Pack=1\n");
	static const char kA[] = "One\0";
	t_l2map_write("mods\\Pack\\one.l2map", 0x11, kA, sizeof kA);
	mods_init(g_iniPath);
	REQUIRE(g_mapN == 1);
	BOOL on;
	char *log = t_install(0, &on);
	if (!log) { t_mods_off(); return; }
	CHECK_EQ(t_count_lines(log, "not hooked"), 0);
	CHECK_EQ(t_count_lines(log, "file checks hooked"), 1);
	CHECK_EQ(t_count_lines(log, "map list hooked"), 1);
	CHECK(o_file_exists != NULL && o_map_list != NULL);
	free(log);
	t_unmap_game();
	t_mods_off();
}
