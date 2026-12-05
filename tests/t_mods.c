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
static void t_mods_off(void) { g_modN = g_modFileN = 0; g_modHash = 0; free(g_modFiles); g_modFiles = NULL; *(int *)0x00553030 = 0; }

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
