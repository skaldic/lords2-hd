/* t_lists.c - the map list and the save lists by wheel and page keys (list_scroll), in fake game memory. Our own code. The
 * game's routines that pick a map and step a file list are stand-ins here. */

static int t_picks, t_pickArg, t_steps;
static void __cdecl t_map_pick(void) { t_picks++; t_pickArg = LIST_ARG; *(int *)0x0057cacc = LIST_ARG - 1; }
static void __cdecl t_files_step(void)   // (as the game's, FUN_00434346)
{
	int *top = (int *)0x004ea1a0, n = *(int *)0x004eb25c, kind = *(int *)0x00591550;
	t_steps++;
	*top += LIST_ARG;
	if (*top < 0) *top = 0;
	if (kind == 1) { if (n - 15 < *top) *top -= 3; if (n < 30) *top = 0; }
	else if (kind == 2) { if (n - 5 < *top) *top -= 1; if (n < 10) *top = 0; }
}
static void t_lists_setup(int screen, int page)
{
	g_mapPick = t_map_pick; g_filesStep = t_files_step;
	*(BYTE *)0x004eac50 = (BYTE)screen; *(int *)0x005530f0 = page;
	*(int *)0x00553248 = 0; *(int *)0x0053e90c = 0; *(int *)0x0057cacc = 0; *(int *)0x00554018 = 23; *(int *)0x004ea1a0 = 0;
	t_picks = t_steps = 0;
	g_menuOpen = FALSE;
}
static void t_lists_done(void) { t_lists_setup(0, 0); g_mapPick = NULL; g_filesStep = NULL; }

TEST(lists_map_list_pages_and_ends)
{
	t_lists_setup(0x1f, 7);
	LIST_ARG = 77;
	CHECK(list_key(VK_NEXT));
	CHECK_EQ(*(int *)0x0053e90c, 5); CHECK_EQ(t_picks, 1); CHECK_EQ(t_pickArg, 1); CHECK_EQ(LIST_ARG, 77);
	for (int i = 0; i < 3; i++) list_key(VK_NEXT);
	CHECK_EQ(*(int *)0x0053e90c, 18);                       // 23 maps: the last five rows
	list_key(VK_NEXT); CHECK_EQ(t_pickArg, 5);              // at the end: its last map
	int was = t_picks;
	list_key(VK_NEXT); CHECK_EQ(t_picks, was);              // nothing further: nothing picked or sent again
	for (int i = 0; i < 6; i++) list_key(VK_PRIOR);
	CHECK_EQ(*(int *)0x0053e90c, 0); CHECK_EQ(*(int *)0x0057cacc, 0);
	CHECK(!list_key(VK_HOME));
	*(int *)0x00554018 = 3;                                 // fewer maps than rows
	list_key(VK_NEXT); CHECK_EQ(*(int *)0x0053e90c, 0); CHECK_EQ(t_pickArg, 3);
	t_lists_done();
}
TEST(lists_map_list_wheel)
{
	t_lists_setup(0x1f, 7);
	CHECK(list_wheel(MAKEWPARAM(0, (WORD)-WHEEL_DELTA)));
	CHECK_EQ(*(int *)0x0053e90c, 3); CHECK_EQ(t_picks, 1);
	CHECK(list_wheel(MAKEWPARAM(0, (WORD)-60))); CHECK_EQ(t_picks, 1);   // half a notch
	CHECK(list_wheel(MAKEWPARAM(0, (WORD)-60))); CHECK_EQ(*(int *)0x0053e90c, 6);
	for (int i = 0; i < 5; i++) list_wheel(MAKEWPARAM(0, WHEEL_DELTA));
	CHECK_EQ(*(int *)0x0053e90c, 0);
	int was = t_picks;
	list_wheel(MAKEWPARAM(0, WHEEL_DELTA)); CHECK_EQ(t_picks, was);
	t_lists_done();
}
TEST(lists_only_where_the_player_may_pick)
{
	t_lists_setup(0x1f, 8);                                 // a multiplayer lobby: a guest
	CHECK(!list_key(VK_NEXT)); CHECK(!list_wheel(MAKEWPARAM(0, WHEEL_DELTA))); CHECK_EQ(t_picks, 0);
	*(int *)0x00553248 = 1;                                 // the host
	CHECK(list_key(VK_NEXT)); CHECK_EQ(t_picks, 1);
	g_menuOpen = TRUE; CHECK(!list_key(VK_NEXT)); g_menuOpen = FALSE;   // under the settings window
	t_lists_setup(0, 7); CHECK(!list_key(VK_NEXT));         // the county map
	t_lists_setup(0x1f, 7); g_mapPick = NULL; CHECK(!list_key(VK_NEXT));   // another build of the game: left alone
	t_lists_done();
}
TEST(lists_saves_pages)
{
	static const int kScreens[][2] = { { 0x35, 0 }, { 0x36, 0 }, { 0x1f, 3 } };
	for (int i = 0; i < 3; i++) {
		t_lists_setup(kScreens[i][0], kScreens[i][1]);
		*(int *)0x004eb25c = 70;
		CHECK(list_key(VK_NEXT)); CHECK_EQ(*(int *)0x004ea1a0, 30);
		list_wheel(MAKEWPARAM(0, (WORD)-WHEEL_DELTA)); CHECK_EQ(*(int *)0x004ea1a0, 39);
		for (int k = 0; k < 4; k++) list_key(VK_NEXT);
		CHECK(*(int *)0x004ea1a0 <= 55); CHECK(*(int *)0x004ea1a0 % 3 == 0);
		for (int k = 0; k < 4; k++) list_key(VK_PRIOR);
		CHECK_EQ(*(int *)0x004ea1a0, 0); CHECK_EQ(t_picks, 0);
	}
	t_lists_setup(0x1f, 0xd); *(int *)0x004eb25c = 40;      // skirmish armies: one a row
	list_key(VK_NEXT); CHECK_EQ(*(int *)0x004ea1a0, 10);
	*(int *)0x004ea1a0 = *(int *)0x004eb25c = 0;
	t_lists_done();
}
