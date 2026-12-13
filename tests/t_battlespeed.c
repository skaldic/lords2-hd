/* t_battlespeed.c - 1.8.0 battle speed keys ([Game] BattleSpeedKeys): each of the game's logic steps becomes half a
 * step, 1, 2 or 3 in a single-player battle; the keys, the note, back to 1x after the battle. Our own code. Included
 * by tests.c. */

static void t_bs_start(BOOL on)   // a single-player battle running, the speed keys on or off, at 1x
{
	*(int *)0x0057c8fc = 2;    // a battle
	*(int *)0x0052af94 = 3;    // a game running
	*(BYTE *)0x004eac50 = 41;  // the battlefield
	*(int *)0x0057c998 = 1;    // the game's step count
	*(int *)0x00553030 = 0;    // no multiplayer session
	g_bsKeys = on;
	g_bsLevel = BS_NORMAL; g_bsAcc = 0; g_bsNoteT = 0; g_bsEatChar = FALSE;
	InterlockedExchange(&g_menuOpen, 0);
	bspeed_steps(0);           // (it notes the battle is on)
}
static int t_bs_run(int frames, int stepsEach)   // the steps run over that many frames with the game's count each
{
	int sum = 0;
	for (int i = 0; i < frames; i++) sum += bspeed_steps(stepsEach);
	return sum;
}

TEST(battle_speed_steps_at_each_level)
{
	t_bs_start(TRUE);
	CHECK_EQ(t_bs_run(100, 1), 100);    // 1x: the game's own count, frame by frame
	for (int i = 0; i < 10; i++) CHECK_EQ(bspeed_steps(1), 1);
	CHECK_EQ(bspeed_steps(0), 0);       // a frame without a step (the slider's wait, or paused) stays one
	g_bsLevel = 2;                      // 2x
	CHECK_EQ(bspeed_steps(1), 2); CHECK_EQ(bspeed_steps(0), 0);
	CHECK_EQ(t_bs_run(100, 1), 200);
	g_bsLevel = 3;                      // 3x
	CHECK_EQ(bspeed_steps(1), 3);
	CHECK_EQ(t_bs_run(100, 1), 300);
	g_bsLevel = 0;                      // 0.5x: every other one left out
	g_bsAcc = 0;
	CHECK_EQ(bspeed_steps(1), 0); CHECK_EQ(bspeed_steps(1), 1); CHECK_EQ(bspeed_steps(0), 0); CHECK_EQ(bspeed_steps(1), 0);
	CHECK_EQ(bspeed_steps(1), 1);
	CHECK_EQ(t_bs_run(100, 1), 50);
	CHECK_EQ(bspeed_steps(2), 1);       // (the game's catch-up count of 2: one step)
	*(int *)0x0057c8fc = 0;
}

TEST(battle_speed_off_multiplayer_and_outside_battles)
{
	t_bs_start(FALSE);                  // the switch off (the default): the game's count whatever the level says
	g_bsLevel = 3;
	CHECK_EQ(t_bs_run(50, 1), 50);
	CHECK(!bspeed_key(VK_ADD, 0));
	t_bs_start(TRUE);
	g_bsLevel = 3;
	*(int *)0x00553030 = 1;             // a multiplayer game: every PC at one pace
	CHECK_EQ(t_bs_run(50, 1), 50);
	CHECK(!bspeed_key(VK_ADD, 0));
	CHECK_EQ(strcmp(bspeed_name(), "1x"), 0);
	t_bs_start(TRUE);
	*(int *)0x0057c8fc = 0;             // the county map
	CHECK(!bspeed_key(VK_ADD, 0));
	CHECK_EQ(t_bs_run(50, 1), 50);
}

TEST(battle_speed_keys_change_the_level)
{
	t_bs_start(TRUE);
	CHECK(bspeed_key(VK_ADD, 0)); CHECK_EQ(g_bsLevel, 2); CHECK_EQ(strcmp(bspeed_name(), "2x"), 0);
	CHECK(bspeed_key(VK_ADD, 0)); CHECK_EQ(g_bsLevel, 3);
	CHECK(bspeed_key(VK_ADD, 0)); CHECK_EQ(g_bsLevel, 3);             // 3x is the fastest
	CHECK(bspeed_key(VK_MULTIPLY, 0)); CHECK_EQ(g_bsLevel, BS_NORMAL); // back to 1x
	CHECK(bspeed_key(VK_SUBTRACT, 0)); CHECK_EQ(g_bsLevel, 0); CHECK_EQ(strcmp(bspeed_name(), "0.5x"), 0);
	CHECK(bspeed_key(VK_SUBTRACT, 0)); CHECK_EQ(g_bsLevel, 0);        // 0.5x the slowest
	CHECK(bspeed_key(VK_OEM_PLUS, 0)); CHECK_EQ(g_bsLevel, 1);        // = and - on the main keys too
	CHECK(bspeed_key(VK_OEM_MINUS, 0)); CHECK_EQ(g_bsLevel, 0);
	CHECK(bspeed_key(VK_ADD, 0x40000000)); CHECK_EQ(g_bsLevel, 0);    // a key held down: taken, one level a press
	CHECK(!bspeed_key('H', 0)); CHECK(!bspeed_key('1', 0)); CHECK(!bspeed_key(VK_ESCAPE, 0)); CHECK(!bspeed_key(VK_LEFT, 0));
	InterlockedExchange(&g_menuOpen, 1);                              // the F10 panel has the keys
	CHECK(!bspeed_key(VK_ADD, 0)); CHECK_EQ(g_bsLevel, 0);
	InterlockedExchange(&g_menuOpen, 0);
	*(int *)0x0057c8fc = 0;
}

TEST(battle_speed_key_character_kept_from_the_game)
{
	t_bs_start(TRUE);
	CHECK(!bspeed_char('+'));            // no key of ours before it: the game's
	CHECK(bspeed_key(VK_ADD, 0));
	CHECK(bspeed_char('+'));             // the character that key types: ours
	CHECK(!bspeed_char('+'));            // only that one
	CHECK(bspeed_key(VK_OEM_MINUS, 0));
	CHECK(!bspeed_char('h'));            // something else typed next: the game's, and the flag is gone
	CHECK(!bspeed_char('-'));
	*(int *)0x0057c8fc = 0;
}

TEST(battle_speed_back_to_1x_after_the_battle)
{
	t_bs_start(TRUE);
	CHECK(bspeed_key(VK_ADD, 0)); CHECK(bspeed_key(VK_ADD, 0));
	CHECK_EQ(bspeed_steps(1), 3);
	*(int *)0x0057c8fc = 0;              // the battle is over: the county map or the menu
	CHECK_EQ(bspeed_steps(1), 1);
	CHECK_EQ(g_bsLevel, BS_NORMAL);
	*(int *)0x0057c8fc = 2;              // the next battle at 1x
	CHECK_EQ(bspeed_steps(1), 1);
	g_bsLevel = 0; g_bsAcc = 1;          // a half step left over at 0.5x isn't carried into the next battle
	*(int *)0x0057c8fc = 0; bspeed_steps(0);
	CHECK_EQ(g_bsAcc, 0);
	*(int *)0x0057c8fc = 0;
}

/* The battle flag is 2 on the custom battle screen before the battle (mode 2) and on the results after it: no keys
 * there, the game's steps, and the next battle at 1x. On the end scroll (screen 43, mode 3) no keys either. */
TEST(battle_speed_only_on_the_battlefield)
{
	t_bs_start(TRUE);
	*(int *)0x0052af94 = 2; *(BYTE *)0x004eac50 = 31;   // the custom battle screen
	CHECK(!bspeed_key(VK_ADD, 0)); CHECK(!bspeed_char('+'));
	CHECK_EQ(g_bsLevel, BS_NORMAL);
	*(int *)0x0052af94 = 3; *(BYTE *)0x004eac50 = 41;   // the battle
	CHECK(bspeed_key(VK_ADD, 0)); CHECK(bspeed_key(VK_ADD, 0));
	CHECK_EQ(bspeed_steps(1), 3);
	*(BYTE *)0x004eac50 = 0x2b;                         // its end scroll: the keys aren't ours, the note goes
	CHECK(!bspeed_key(VK_SUBTRACT, 0)); CHECK_EQ(g_bsLevel, 3);
	CHECK(!bspeed_note_on());
	*(BYTE *)0x004eac50 = 46; *(int *)0x0052af94 = 2;   // the results, still with the battle flag
	CHECK_EQ(bspeed_steps(1), 1);
	CHECK_EQ(g_bsLevel, BS_NORMAL);
	*(BYTE *)0x004eac50 = 41; *(int *)0x0052af94 = 3;   // the next battle
	CHECK_EQ(bspeed_steps(1), 1);
	*(int *)0x0057c8fc = 0;
}

TEST(battle_speed_new_battle_by_its_step_count)   // a battle straight after another: 1x again
{
	t_bs_start(TRUE);
	*(int *)0x0057c998 = 5000;
	bspeed_steps(0);
	g_bsLevel = 3;
	*(int *)0x0057c998 = 5003;
	CHECK_EQ(bspeed_steps(1), 3);        // the same battle going on
	*(int *)0x0057c998 = 2;              // the count started again
	CHECK_EQ(bspeed_steps(1), 1);
	CHECK_EQ(g_bsLevel, BS_NORMAL);
	*(int *)0x0057c8fc = 0;
}

TEST(battle_speed_note_shows_for_a_moment)
{
	t_bs_start(TRUE);
	CHECK(!bspeed_note_on());
	InterlockedExchange(&g_forcePresent, 0);
	CHECK(bspeed_key(VK_ADD, 0));
	CHECK(bspeed_note_on());
	CHECK_EQ(g_forcePresent, 1);         // shown at once, on a still (paused) picture too
	InterlockedExchange(&g_forcePresent, 0);
	bspeed_steps(1);
	CHECK(g_bsNoteT != 0); CHECK_EQ(g_forcePresent, 0);
	g_bsNoteT = (GetTickCount() - BS_NOTE_MS - 100) | 1;   // its time is up
	CHECK(!bspeed_note_on());
	bspeed_steps(0);                     // (every frame, paused too): taken off the picture
	CHECK_EQ(g_bsNoteT, 0); CHECK_EQ(g_forcePresent, 1);
	InterlockedExchange(&g_forcePresent, 0);
	CHECK(bspeed_key(VK_SUBTRACT, 0));
	*(int *)0x0057c8fc = 0;              // the battle ends with the note up: gone with it
	CHECK(!bspeed_note_on());
	bspeed_steps(0);
	CHECK_EQ(g_bsNoteT, 0);
}

TEST(battle_speed_note_drawn_at_the_top_middle)
{
	t_bs_start(TRUE);
	g_bsLevel = 2;
	const int w = 1280, h = 720;
	BITMAPINFOHEADER bi = { sizeof bi, w, -h, 1, 32, BI_RGB };
	DWORD *px = NULL;
	HBITMAP bmp = CreateDIBSection(NULL, (BITMAPINFO *)&bi, DIB_RGB_COLORS, (void **)&px, NULL, 0);
	REQUIRE(bmp && px);
	HDC dc = CreateCompatibleDC(NULL);
	HGDIOBJ old = SelectObject(dc, bmp);
	for (int i = 0; i < w * h; i++) px[i] = 0xff00ff;   // see-through, as the GPU's overlay
	bspeed_note_draw(dc, w, h);
	GdiFlush();
	CHECK(px[(h / 14 + 4) * w + w / 2] != 0xff00ff);    // the label at the top, in the middle
	CHECK_EQ(px[(h / 14 + 4) * w + 8], 0xff00ff);       // nothing at the sides or lower down
	CHECK_EQ(px[(h / 14 + 4) * w + w - 8], 0xff00ff);
	CHECK_EQ(px[(h / 2) * w + w / 2], 0xff00ff);
	int y1 = 0;                                         // within the GPU overlay's height (vh / 7)
	for (int y = 0; y < h; y++) if (px[y * w + w / 2] != 0xff00ff) y1 = y;
	CHECK(y1 > h / 14 && y1 < h / 7);
	int x0 = w, x1 = 0, ink = 0;                        // centred, with the red letters on the parchment
	for (int x = 0; x < w; x++) { DWORD c = px[(h / 14 + 4) * w + x]; if (c != 0xff00ff) { if (x < x0) x0 = x; x1 = x; } }
	for (int y = h / 14; y < y1; y++) for (int x = x0; x <= x1; x++) { DWORD c = px[y * w + x]; if (((c >> 16) & 0xff) > 100 && (c & 0xff) < 60 && ((c >> 8) & 0xff) < 60) ink++; }
	CHECK(abs((x0 + x1) / 2 - w / 2) <= 2);
	CHECK(ink > 20);
	SelectObject(dc, old); DeleteDC(dc); DeleteObject(bmp);
	*(int *)0x0057c8fc = 0;
}

/* The logic step hook with the speed keys: h_logic_steps runs the game's FUN_004bb978 (here a stand-in) and
 * returns what bspeed_steps makes of it; the "Exit the game?" question still holds a battle. */
static int t_bs_game_steps = 1;
static int __cdecl t_bs_logic_stub(void) { return t_bs_game_steps; }
TEST(battle_speed_through_the_logic_step_hook)
{
	logic_steps_t o = o_logic_steps;
	o_logic_steps = t_bs_logic_stub;
	t_bs_start(TRUE);
	*(BYTE *)0x004eac50 = 41;            // the battlefield
	t_bs_game_steps = 1;
	CHECK_EQ(h_logic_steps(), 1);
	g_bsLevel = 3;
	CHECK_EQ(h_logic_steps(), 3);
	t_bs_game_steps = 0;
	CHECK_EQ(h_logic_steps(), 0);
	t_bs_game_steps = 1;
	*(BYTE *)0x004eac50 = 0x1e;          // "Exit the game?" over a single-player battle: no steps
	CHECK_EQ(h_logic_steps(), 0);
	*(BYTE *)0x004eac50 = 41;
	*(int *)0x00553030 = 1;              // multiplayer: the game's count
	CHECK_EQ(h_logic_steps(), 1);
	*(int *)0x00553030 = 0;
	*(int *)0x0057c8fc = 0;
	o_logic_steps = o;
}

/* The test driver's keys (remote 4) go through the speed keys as a player's do, and not on to the game. */
TEST(battle_speed_keys_from_the_test_driver)
{
	WNDPROC proc = g_gameProc; BOOL remote = g_remote;
	g_gameProc = t_record_proc; g_remote = TRUE; t_recN = 0;
	t_bs_start(TRUE);
	remote_message(NULL, WM_REMOTE + 4, VK_ADD, 0);
	CHECK_EQ(g_bsLevel, 2);
	CHECK_EQ(t_recN, 0);                 // the game never saw it
	CHECK(!g_bsEatChar);                 // (no character follows the driver's key)
	remote_message(NULL, WM_REMOTE + 4, 'J', 0);   // (not H: the hold order's)
	CHECK_EQ(t_recN, 2);                 // other keys: the game's key-down and key-up
	t_recN = 0;
	g_bsKeys = FALSE;
	remote_message(NULL, WM_REMOTE + 4, VK_ADD, 0);
	CHECK_EQ(t_recN, 2);                 // the switch off: the game's
	CHECK_EQ(g_bsLevel, 2);
	g_gameProc = proc; g_remote = remote;
	*(int *)0x0057c8fc = 0;
}

TEST(hooks_battle_speed_keys_setting)   // [Game] BattleSpeedKeys: on as shipped, with the step hook; off from the ini
{
	BOOL on;
	char *log = t_install(0, &on);
	if (!log) return;
	CHECK_EQ(t_count_lines(log, "battle speed keys on"), 1);
	CHECK(g_bsKeys);
	CHECK(o_logic_steps != NULL);
	free(log);
	t_unmap_game();
	log = t_install_with(0, "[Game]\r\nBattleSpeedKeys=0\r\n", &on);
	if (!log) return;
	CHECK_EQ(t_count_lines(log, "battle speed keys off"), 1);
	CHECK(!g_bsKeys);
	free(log);
	t_unmap_game();
	g_bsKeys = FALSE;
}
