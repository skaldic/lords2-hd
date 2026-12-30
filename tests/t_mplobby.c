/* t_mplobby.c - the multiplayer lobby info (ml_box_lines, ml_fallback_text): what each player's portrait box says and
 * the banner when a game falls back to the original rules. Our own code. Included by
 * tests.c after t_mpcontrols.c. */

#include <stddef.h>   /* offsetof */
#define T_FIX3 ((1u << RU_RATION) | (1u << RU_WHEAT) | (1u << RU_CASTLECAP))
static MlPlayer t_ml_player(const char *name, DWORD lord, int kind, DWORD can, const char *ver, int you, int host)
{
	MlPlayer p;
	memset(&p, 0, sizeof p);
	snprintf(p.name, sizeof p.name, "%s", name);
	snprintf(p.ver, sizeof p.ver, "%s", ver);
	p.lord = lord; p.kind = (DWORD)kind; p.can = can; p.you = you; p.host = host;
	return p;
}
/* a lobby the host sees: itself and one joiner; want = fixes */
static MlLobby t_ml_lobby(DWORD rules, int joinerKind, DWORD joinerCan, const char *joinerVer)
{
	MlLobby L;
	memset(&L, 0, sizeof L);
	L.size = sizeof L;
	L.open = 1; L.host = 1; L.rules_known = 1; L.host_aware = 1;
	L.want = T_FIX3;
	L.fixmask = RU_FIX_MASK & ~(1u << RU_ORDERS);
	L.rules = rules;
	L.n = 2;
	L.pl[0] = t_ml_player("Anna", 1, ML_SAME, L.fixmask, "1.9.1", 1, 1);
	L.pl[1] = t_ml_player("Bert", 2, joinerKind, joinerCan, joinerVer, 0, 0);
	return L;
}

TEST(ml_layout_matches_dplayx)
{
	CHECK_EQ(sizeof(MlPlayer), 80);
	CHECK_EQ(sizeof(MlLobby), 1044);
	CHECK_EQ(offsetof(MlLobby, pl), 40);
	CHECK_EQ(offsetof(MlLobby, refused), 680);
	CHECK_EQ(offsetof(MlLobby, exediff), 1040);   // (an older dplayx fills the first 1040 bytes)
}

TEST(ml_other_exe_is_red_and_warned)
{
	MlLobby L = t_ml_lobby(T_FIX3, ML_SAME, RU_FIX_MASK, "1.9.1");
	char ln[3][24], s[240]; int bad[3];
	L.pl[0].dpid = 0x1000; L.pl[1].dpid = 0x1001;
	CHECK_EQ(ml_fallback_text(&L, s, sizeof s), 0);   // the same exe: nothing to say
	L.exediff = 2;                                    // the joiner's exe is not the host's
	ml_box_lines(&L, &L.pl[1], ln, bad);
	CHECK(!strcmp(ln[2], "other exe"));
	CHECK(bad[2]);
	MlPlayer copy = L.pl[1];                          // (ml_poll passes a copy)
	ml_box_lines(&L, &copy, ln, bad);
	CHECK(!strcmp(ln[2], "other exe"));
	ml_box_lines(&L, &L.pl[0], ln, bad);              // the host's own box stays as it was
	CHECK(!strcmp(ln[2], "fixes on"));
	CHECK(!bad[2]);
	CHECK_EQ(ml_fallback_text(&L, s, sizeof s), 1);   // the host's banner names the joiner
	CHECK(strstr(s, "Bert's Lords2.exe is not the same file as the host's") != NULL);
	CHECK(strstr(s, "out of sync") != NULL);
	L.host = 0; L.pl[0].you = 0; L.pl[1].you = 1;     // the joiner's own banner tells it what to do
	CHECK_EQ(ml_fallback_text(&L, s, sizeof s), 1);
	CHECK(strstr(s, "Your Lords2.exe") != NULL);
	CHECK(strstr(s, "Copy the host's Lords2.exe") != NULL);
}

TEST(ml_box_same_build)
{
	MlLobby L = t_ml_lobby(T_FIX3, ML_SAME, RU_FIX_MASK, "1.9.1");
	char ln[3][24]; int bad[3];
	L.pl[1].rtt_ms = 23;
	ml_box_lines(&L, &L.pl[1], ln, bad);
	CHECK(!strcmp(ln[0], "HD 1.9.1"));
	CHECK(!strcmp(ln[1], "23 ms"));
	CHECK(!strcmp(ln[2], "same build"));
	CHECK(!bad[0] && !bad[1] && !bad[2]);
	ml_box_lines(&L, &L.pl[0], ln, bad);   // the host, this PC
	CHECK(!strcmp(ln[1], "you, host"));
	CHECK(!strcmp(ln[2], "fixes on"));
}

TEST(ml_box_other_build_is_red)
{
	MlLobby L = t_ml_lobby(0, ML_OTHER, 0x0f, "1.7.0");
	char ln[3][24]; int bad[3];
	ml_box_lines(&L, &L.pl[1], ln, bad);
	CHECK(!strcmp(ln[0], "HD 1.7.0"));
	CHECK(!strcmp(ln[2], "other build"));
	CHECK(bad[0] && bad[2]);
	ml_box_lines(&L, &L.pl[0], ln, bad);
	CHECK(!strcmp(ln[2], "original"));
	L.pl[1] = t_ml_player("Bert", 2, ML_NOINFO, 0, "", 0, 0);   // no version at all: an older patch
	ml_box_lines(&L, &L.pl[1], ln, bad);
	CHECK(!strcmp(ln[0], "older patch"));
	CHECK(bad[0]);
	L.want = 0;   // the host offers no fixes: another build is no fault of the fixes
	ml_box_lines(&L, &L.pl[1], ln, bad);
	CHECK(!ln[2][0] && !bad[2]);
}

static DWORD WINAPI t_ml_why_mods(void) { return RU_WHY_MODS; }
TEST(ml_says_when_the_mods_differ)   // (another map, or a mod only one player has on: the original rules for all)
{
	RulesWhyFn keep = g_rulesWhy;
	BOOL looked = g_rulesWhyLooked;
	MlLobby L = t_ml_lobby(0, ML_SAME, RU_FIX_MASK, "1.9.1");
	char ln[3][24], s[240]; int bad[3];
	g_rulesWhyLooked = TRUE; g_rulesWhy = t_ml_why_mods;
	ml_box_lines(&L, &L.pl[0], ln, bad);
	CHECK(!strcmp(ln[2], "other mods"));
	CHECK(bad[2]);
	ml_box_lines(&L, &L.pl[1], ln, bad);
	CHECK(!strcmp(ln[2], "same build"));
	CHECK_EQ(ml_fallback_text(&L, s, sizeof s), 1);
	CHECK(strstr(s, "mods or maps are not the same") != NULL);
	L = t_ml_lobby(T_FIX3, ML_SAME, RU_FIX_MASK, "1.9.1");   // the fixes run: nothing about mods
	ml_box_lines(&L, &L.pl[0], ln, bad);
	CHECK(!strcmp(ln[2], "fixes on"));
	g_rulesWhy = NULL;                                        // another reason, or none known: as before
	L = t_ml_lobby(0, ML_SAME, RU_FIX_MASK, "1.9.1");
	ml_box_lines(&L, &L.pl[0], ln, bad);
	CHECK(!strcmp(ln[2], "original"));
	g_rulesWhy = keep; g_rulesWhyLooked = looked;
}

TEST(ml_fallback_none_when_rules_as_offered)
{
	char s[240];
	MlLobby L = t_ml_lobby(T_FIX3, ML_SAME, RU_FIX_MASK, "1.9.1");
	CHECK_EQ(ml_fallback_text(&L, s, sizeof s), 0);
	CHECK(!s[0]);
	L.want = 0; L.rules = 0;   // the host offered nothing: nothing fell back
	CHECK_EQ(ml_fallback_text(&L, s, sizeof s), 0);
	L.rules_known = 0;          // no rules yet
	CHECK_EQ(ml_fallback_text(&L, s, sizeof s), 0);
	L.open = 0;
	CHECK_EQ(ml_fallback_text(&L, s, sizeof s), 0);
}

TEST(ml_fallback_names_the_other_version)
{
	char s[240];
	MlLobby L = t_ml_lobby(0, ML_OTHER, 0x0f, "1.7.0");
	CHECK_EQ(ml_fallback_text(&L, s, sizeof s), 1);
	CHECK(!strcmp(s, "This game plays the original rules: Bert runs Lords2 HD 1.7.0 (every player needs the same)."));
	L.pl[1] = t_ml_player("Bert", 2, ML_OTHER, 0, "", 0, 0);   // a build no version names
	ml_fallback_text(&L, s, sizeof s);
	CHECK(strstr(s, "Bert runs another Lords2 HD build") != NULL);
	L.pl[1] = t_ml_player("", 3, ML_NOINFO, 0, "", 0, 0);      // no name, no rules exchange
	ml_fallback_text(&L, s, sizeof s);
	CHECK(strstr(s, "player 3 runs an older patch") != NULL);
}

TEST(ml_fallback_names_a_missing_fix)
{
	char s[240];
	DWORD can = (RU_FIX_MASK & ~(1u << RU_WHEAT));   // the same build without the wheat fix's code
	MlLobby L = t_ml_lobby((T_FIX3 & ~(1u << RU_WHEAT)), ML_SAME, can, "1.9.1");
	CHECK_EQ(ml_fallback_text(&L, s, sizeof s), 1);
	CHECK(!strcmp(s, "This game plays fewer fixes: Bert's game can't run the wheat fix."));
}

TEST(ml_fallback_older_host)
{
	char s[240];
	MlLobby L = t_ml_lobby(0, ML_SAME, 0, "");
	L.host = 0; L.host_aware = 0; L.rules_known = 0;   // a joiner whose host's dplayx decides no rules
	CHECK_EQ(ml_fallback_text(&L, s, sizeof s), 1);
	CHECK(strstr(s, "the host runs an older Lords2 HD") != NULL);
}

TEST(ml_setup_panel_by_its_black_chat_box)
{
	static DWORD px[1280 * 960];
	for (int i = 0; i < 1280 * 960; i++) px[i] = 0x605040;   // stone (darker than the parchment)
	CHECK(!ml_is_setup(px, 1280, 960));
	for (int y = 40; y < 280; y++) for (int x = 340; x < 940; x++) px[y * 1280 + x] = 0x000000;   // the chat box (x 170-470, y 20-140 at 2x)
	CHECK(!ml_is_setup(px, 1280, 960));                       // stone where the parchment should be: still not it
	for (int y = 0; y < 960; y++) for (int x = 0; x < 30; x++) px[y * 1280 + x] = 0xd8c8a0;   // the left column's parchment
	CHECK(ml_is_setup(px, 1280, 960));
	for (int x = 340; x < 940; x += 3) px[100 * 1280 + x] = 0xffffff;   // a line of chat text in it
	CHECK(ml_is_setup(px, 1280, 960));
	CHECK(!ml_is_setup(px, 1280, 480));                       // the same picture read as another size: not the box
	static DWORD wide[1600 * 480];                             // a wide frame, the 640 screen in its middle
	for (int i = 0; i < 1600 * 480; i++) wide[i] = 0x605040;
	for (int y = 20; y < 140; y++) for (int x = 480 + 170; x < 480 + 470; x++) wide[y * 1600 + x] = 0;
	for (int y = 0; y < 480; y++) for (int x = 480; x < 495; x++) wide[y * 1600 + x] = 0xd8c8a0;
	static DWORD dark[1280 * 960];                             // a dark loading frame: the box is black, so is everything
	CHECK(!ml_is_setup(dark, 1280, 960));
	CHECK(ml_is_setup(wide, 1600, 480));
	CHECK(!ml_is_setup(NULL, 640, 480));
}

TEST(ml_fallback_older_host_that_decides)
{
	char s[240];
	MlLobby L = t_ml_lobby(0, ML_SAME, 0, "");
	L.host = 0; L.host_aware = 2; L.want = 0; L.n = 0;   // a 1.9.0 host: rules, but no version and no roster
	CHECK_EQ(ml_fallback_text(&L, s, sizeof s), 1);
	CHECK(strstr(s, "the host runs an older Lords2 HD (every player needs the same version)") != NULL);
	L.rules = 1u << RU_RATION;                           // it plays a fix: nothing fell back that we can name
	CHECK_EQ(ml_fallback_text(&L, s, sizeof s), 0);
}

TEST(ml_fallback_same_names_say_the_lord)
{
	char s[240];
	MlLobby L = t_ml_lobby(0, ML_OTHER, 0x0f, "1.9.0");
	snprintf(L.pl[0].name, sizeof L.pl[0].name, "Nobleman");   // the game's name for every player in the lobby
	snprintf(L.pl[1].name, sizeof L.pl[1].name, "Nobleman");
	L.pl[0].dpid = 0x1000; L.pl[1].dpid = 0x1001;
	ml_fallback_text(&L, s, sizeof s);
	CHECK(strstr(s, ": Nobleman (lord 2) runs Lords2 HD 1.9.0") != NULL);
}
