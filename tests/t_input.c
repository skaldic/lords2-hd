/* t_input.c - 1.5.1 and 1.5.2 fixes: the scroll keys, the zoomed battle's frame numbers and start-up hold, and the
 * windows moved to the middle of the wide map (the Town Center). Our own code. Included by tests.c. */

/* The test driver's typed characters (remote 28) and held Shift/Ctrl (remote 29): the game sees WM_CHAR and the
 * modifier's key-down and key-up, and mod_down() sees them held. */
static UINT t_recMsg[8]; static WPARAM t_recWp[8]; static int t_recN;
static LRESULT CALLBACK t_record_proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
	(void)h; (void)l;
	if (t_recN < 8) { t_recMsg[t_recN] = m; t_recWp[t_recN] = w; t_recN++; }
	return 0;
}
TEST(remote_driver_types_characters_and_holds_modifiers)
{
	WNDPROC proc = g_gameProc; BOOL remote = g_remote;
	g_gameProc = t_record_proc; g_remote = TRUE; g_remoteMods = 0; t_recN = 0;
	remote_message(NULL, WM_REMOTE + 28, 'v', 0);
	CHECK_EQ(t_recN, 1); CHECK_EQ(t_recMsg[0], WM_CHAR); CHECK_EQ(t_recWp[0], 'v');
	t_recN = 0;
	remote_message(NULL, WM_REMOTE + 29, RMOD_CTRL, 0);          // Ctrl down
	CHECK_EQ(t_recN, 1); CHECK_EQ(t_recMsg[0], WM_KEYDOWN); CHECK_EQ(t_recWp[0], VK_CONTROL);
	CHECK(mod_down(VK_CONTROL)); CHECK(!mod_down(VK_SHIFT) || GetKeyState(VK_SHIFT) < 0);
	t_recN = 0;
	remote_message(NULL, WM_REMOTE + 29, RMOD_CTRL | RMOD_SHIFT, 0);   // Shift too: only Shift's key-down is new
	CHECK_EQ(t_recN, 1); CHECK_EQ(t_recWp[0], VK_SHIFT);
	t_recN = 0;
	remote_message(NULL, WM_REMOTE + 29, 0, 0);                   // let go of both
	CHECK_EQ(t_recN, 2); CHECK_EQ(t_recMsg[0], WM_KEYUP); CHECK_EQ(t_recMsg[1], WM_KEYUP);
	CHECK_EQ(g_remoteMods, 0);
	g_gameProc = proc; g_remote = remote;
}

/* An army on another square of a castle than its first (a player's report): the click was the castle's. The game's own
 * lookup finds nobody there; the square clicked counts too, for your own armies and with nothing selected. */
static void __cdecl t_no_army(void) { *(int *)0x0052afbc = 0; }
static void __cdecl t_other_army(void) { *(int *)0x0052afbc = 9; }
TEST(army_on_a_castles_ground_is_clicked)
{
	cell_info_t was = o_cell_info; BOOL on = g_fixMarch;
	o_cell_info = t_no_army; g_fixMarch = TRUE;
	int rec = (30 * 64 + 13) * 8;
	BYTE *a = (BYTE *)0x0052f0b0 + 14 * 0x1a4, *w = (BYTE *)0x0052f0b0 + 20 * 0x1a4;
	*(int *)0x0057c8cc = 1; *(BYTE *)0x004eac50 = 0; *(int *)0x0056795c = rec;
	a[0] = 1; a[8] = 1; *(short *)(a + 4) = 0;
	((BYTE *)0x00522f95)[rec] = 14;
	h_cell_info(); CHECK_EQ(*(int *)0x0052afbc, 14);
	g_fixMarch = FALSE; h_cell_info(); CHECK_EQ(*(int *)0x0052afbc, 0); g_fixMarch = TRUE;   // the switch off
	*(int *)0x0056795c = rec - 8; h_cell_info(); CHECK_EQ(*(int *)0x0052afbc, 0);   // the castle's other squares
	*(int *)0x0056795c = rec;
	*(BYTE *)0x004eac50 = 16; h_cell_info(); CHECK_EQ(*(int *)0x0052afbc, 0);       // an army selected: as ever
	*(BYTE *)0x004eac50 = 0;
	a[0] = 2; h_cell_info(); CHECK_EQ(*(int *)0x0052afbc, 0);                       // not yours
	a[0] = 1;
	((BYTE *)0x00522f95)[rec] = 20; w[0] = 0; w[8] = 3; *(short *)(w + 4) = 14;     // under a cart: next in the list
	h_cell_info(); CHECK_EQ(*(int *)0x0052afbc, 14);
	*(short *)(w + 4) = 20; h_cell_info(); CHECK_EQ(*(int *)0x0052afbc, 0);         // a list that goes round ends
	o_cell_info = t_other_army; h_cell_info(); CHECK_EQ(*(int *)0x0052afbc, 9);     // what the game found stays
	o_cell_info = was; g_fixMarch = on;
}

/* WASD and the arrow keys, each on its own switch; only the letters are kept from the game as typed characters. */
TEST(scroll_keys_letters_and_arrows)
{
	BOOL w = g_wasdOn, a = g_arrowsOn;
	g_wasdOn = TRUE; g_arrowsOn = TRUE;
	CHECK_EQ(wasd_bit('A'), 1); CHECK_EQ(wasd_bit('D'), 2); CHECK_EQ(wasd_bit('W'), 4); CHECK_EQ(wasd_bit('S'), 8);
	CHECK_EQ(wasd_bit(VK_LEFT), 1); CHECK_EQ(wasd_bit(VK_RIGHT), 2); CHECK_EQ(wasd_bit(VK_UP), 4); CHECK_EQ(wasd_bit(VK_DOWN), 8);
	CHECK_EQ(wasd_bit('Q'), 0);
	g_arrowsOn = FALSE;
	CHECK_EQ(wasd_bit(VK_LEFT), 0); CHECK_EQ(wasd_bit('A'), 1);
	g_wasdOn = FALSE; g_arrowsOn = TRUE;
	CHECK_EQ(wasd_bit('A'), 0); CHECK_EQ(wasd_bit(VK_UP), 4);
	// a typed character is only swallowed for the letters: VK_LEFT is 0x25, the code of '%'
	g_wasdOn = TRUE;
	CHECK_EQ(wasd_letter('%'), 0); CHECK_EQ(wasd_letter('A'), 1);
	g_wasdOn = w; g_arrowsOn = a;
}

/* Left in a battle: the field starts left of the game's x = 0, so the cursor goes to the field's real edge and the
 * edge scroll is told (g_battleLeftEdge). 1.5.1 put it at x = 0, the middle of the field: A didn't scroll left. */
TEST(scroll_left_in_a_battle_reaches_the_field_edge)
{
	int off = g_off; BOOL w = g_wasdOn; LONG menu = g_menuOpen;
	g_off = 960; g_wasdOn = TRUE; g_menuOpen = 0;
	*(int *)0x0052af94 = 3;          // the map mode
	*(BYTE *)0x004eac50 = 41;        // the battlefield
	*(int *)0x0057c8fc = 2;          // in a battle
	*(int *)0x004e6558 = -896;       // the view's left edge
	POINT p = { 300, 200 };
	g_wasd = 1; g_battleLeftEdge = FALSE;
	wasd_edges(&p, 600, 400);
	CHECK_EQ(p.x, -896);
	CHECK(g_battleLeftEdge);
	g_wasd = 2; p.x = 300; g_battleLeftEdge = FALSE;
	wasd_edges(&p, 600, 400);
	CHECK_EQ(p.x, 600);
	// on the county map x = 0 is the left edge, as before
	*(BYTE *)0x004eac50 = 0; *(int *)0x0057c8fc = 0;
	g_wasd = 1; p.x = 300;
	wasd_edges(&p, 600, 400);
	CHECK_EQ(p.x, 0);
	g_wasd = 0; g_off = off; g_wasdOn = w; g_menuOpen = menu; g_battleLeftEdge = FALSE;
}

/* Every frame copy needs a new number when Timing is off: the zoomed battle's presenter skips a read while the
 * number stays the same. 1.5.0 numbered copies only with Timing=1, and zoomed battles froze on their first picture. */
TEST(frame_copies_get_new_numbers_without_timing)
{
	BOOL t = g_timing;
	g_timing = FALSE;
	LONG a = pace_copy_seq(), b = pace_copy_seq();
	CHECK(b != a);
	g_timing = TRUE;   // (with Timing the frame's hash counts the changes: no change, the same number)
	a = pace_copy_seq(); b = pace_copy_seq();
	CHECK_EQ(a, b);
	g_timing = t;
}

/* A new frame too late for the coming refresh lets the last picture have it, once. Up to 1.7.0 the test after that
 * refresh was the same one, so above 60 Hz the last picture could come again and again. */
TEST(late_frame_gets_one_repeat_at_most)
{
	const double hz[] = { 60, 74, 75, 120, 144, 165, 240 };
	for (int i = 0; i < 7; i++) {
		double period = 1000.0 / hz[i];
		for (double take = 0.5; take <= 10.0; take += 0.25) {   // (g_presentEma stays within 10 ms)
			// it has waited for one refresh: drawn now, however little time is left
			for (double left = 0.1; left < period; left += 0.1) CHECK(!repeat_first(left, period, take, TRUE));
			// back from a refresh (up to REFRESH_WAKE late): drawn at once, as there won't be more time than now
			for (double late = 0; late <= REFRESH_WAKE; late += 0.25) CHECK(!repeat_first(period - late, period, take, FALSE));
		}
	}
}

/* At 60 Hz, what the pacing was made for, the first decision is the one it always was. */
TEST(late_frame_repeat_unchanged_at_60_hz)
{
	double period = 1000.0 / 60;
	for (double take = 0.5; take <= 10.0; take += 0.25)
		for (double left = -1; left < period; left += 0.1)
			CHECK_EQ(repeat_first(left, period, take, FALSE), left < take + SUBMIT_LEAD && left > 0);
	CHECK(repeat_first(8, period, 6, FALSE));    // 8 ms left for a 6 ms picture and the hand-off: the last one again
	CHECK(!repeat_first(12, period, 6, FALSE));  // time enough
	CHECK(!repeat_first(13.4, 1000.0 / 74, 8.6, FALSE));   // (74 Hz, just after a refresh)
	CHECK(!repeat_first(5, 1000.0 / 144, 6, FALSE));       // 144 Hz: a refresh is never long enough
}

/* The monitor's own clock (MonitorClock=1), fed with made-up waits for a display whose refreshes are known. */
static struct { double t, hz; unsigned seed; } t_vb;   // the display: one of its refreshes, its rate
static double t_rnd(void) { t_vb.seed = t_vb.seed * 1103515245u + 12345u; return (t_vb.seed >> 16 & 0x7fff) / 32768.0; }
/* n waits, one a refresh; each returns up to early ms before it or jitter ms after it, one in lateEvery 3 ms late. How
 * many of them said the waits don't fit. */
static int t_waits(vclock *c, int n, double early, double jitter, int lateEvery)
{
	int bad = 0;
	for (int i = 0; i < n; i++) {
		double from = t_vb.t + 2;
		t_vb.t += 1000.0 / t_vb.hz;
		double to = t_vb.t - early + t_rnd() * (early + jitter);
		if (lateEvery && i % lateEvery == lateEvery - 1) to += 3;
		bad += vclock_wake(c, from, to);
	}
	return bad;
}
/* How far the clock's next refresh is from the display's, in ms (positive: the clock's comes later). */
static double t_clock_off(const vclock *c)
{
	double p = 1000.0 / t_vb.hz;
	return next_refresh(t_vb.t + p / 2, c->at, c->period) - (t_vb.t + p);
}
static void t_display(double hz) { t_vb.t = 5000; t_vb.hz = hz; t_vb.seed = 7; }

TEST(monitor_clock_follows_its_display)
{
	const double hz[] = { 50, 59.94, 60, 74, 75, 120, 144, 165, 240 };
	for (int i = 0; i < 9; i++) {
		vclock c;
		t_display(hz[i]);
		vclock_start(&c, 1000.0 / hz[i]);
		CHECK(!vclock_usable(&c, t_vb.t));                        // not before its waits were seen to fit
		CHECK_EQ(t_waits(&c, 20, 0.04, 0.1, 0), 0);
		CHECK(!vclock_usable(&c, t_vb.t));
		CHECK_EQ(t_waits(&c, 60, 0.04, 0.1, 0), 0);
		CHECK(vclock_usable(&c, t_vb.t));
		for (int k = 0; k < 500; k++) {
			t_waits(&c, 1, 0.04, 0.1, 0);
			CHECK(c.ok);
			CHECK(fabs(t_clock_off(&c)) < 0.15);
		}
	}
}

TEST(monitor_clock_not_moved_by_late_waits)
{
	// one wait in 8 returns 3 ms late: still used, and the refreshes aren't expected later
	const double hz[] = { 60, 74, 144 };
	for (int i = 0; i < 3; i++) {
		vclock c;
		t_display(hz[i]);
		vclock_start(&c, 1000.0 / hz[i]);
		t_waits(&c, 100, 0.04, 0.1, 8);
		for (int k = 0; k < 100; k++) {
			CHECK_EQ(t_waits(&c, 8, 0.04, 0.1, 8), 0);
			CHECK(c.ok);
			CHECK(t_clock_off(&c) < 0.15 && t_clock_off(&c) > -0.15);
		}
	}
	// the very first wait late: started wrong, put right
	vclock c;
	t_display(74);
	vclock_start(&c, 1000.0 / 74);
	vclock_wake(&c, t_vb.t, t_vb.t + 9);
	t_waits(&c, 100, 0.04, 0.1, 0);
	CHECK(c.ok);
	CHECK(fabs(t_clock_off(&c)) < 0.15);
}

TEST(monitor_clock_rate_a_little_off)
{
	for (int i = -1; i <= 1; i += 2) {   // the display 0.1% slower, then faster, than Windows says
		vclock c;
		t_display(60 * (1 + i * 0.001));
		vclock_start(&c, 1000.0 / 60);
		t_waits(&c, 2000, 0.04, 0.1, 0);
		CHECK(c.ok);
		CHECK(fabs(t_clock_off(&c)) < 0.3);
	}
}

TEST(monitor_clock_not_used_when_the_waits_dont_fit)
{
	const double pair[][2] = { { 74, 60 }, { 60, 74 }, { 60, 75 }, { 144, 60 }, { 60, 144 }, { 120, 144 }, { 144, 165 }, { 60, 120 }, { 120, 60 } };
	for (int i = 0; i < 9; i++) {   // the rate looked up, and the display's
		vclock c;
		t_display(pair[i][1]);
		vclock_start(&c, 1000.0 / pair[i][0]);
		int bad = 0;
		for (int k = 0; k < 400; k++) { bad += t_waits(&c, 1, 0.04, 0.1, 0); CHECK(!vclock_usable(&c, t_vb.t)); }
		CHECK(bad > 0);              // (what the log's line comes from)
	}
	// a variable rate (G-SYNC), 60 to 144 Hz from refresh to refresh
	vclock c;
	t_display(144);
	vclock_start(&c, 1000.0 / 144);
	for (int k = 0; k < 1000; k++) { t_vb.hz = 60 + t_rnd() * 84; t_waits(&c, 1, 0.04, 0.1, 0); CHECK(!c.ok); }
	// a rate that isn't known
	vclock_start(&c, 0);
	CHECK_EQ(t_waits(&c, 100, 0.04, 0.1, 0), 0);
	CHECK(!vclock_usable(&c, t_vb.t));
}

TEST(monitor_clock_lets_go_when_the_rate_changes)
{
	vclock c;
	t_display(74);
	vclock_start(&c, 1000.0 / 74);
	t_waits(&c, 100, 0.04, 0.1, 0);
	CHECK(c.ok);
	t_vb.hz = 60;
	int n = 0;
	while (c.ok && n < 1000) { t_waits(&c, 1, 0.04, 0.1, 0); n++; }
	CHECK(n <= 2 * VCLOCK_N);            // about a second
	vclock_start(&c, 1000.0 / 60);       // looked up again
	t_waits(&c, 2 * VCLOCK_N + 1, 0.04, 0.1, 0);
	CHECK(c.ok);
	CHECK(fabs(t_clock_off(&c)) < 0.15);
}

TEST(monitor_clock_goes_stale_without_waits)
{
	vclock c;
	t_display(74);
	vclock_start(&c, 1000.0 / 74);
	t_waits(&c, 100, 0.04, 0.1, 0);
	CHECK(vclock_usable(&c, c.last + VCLOCK_STALE - 1));
	CHECK(!vclock_usable(&c, c.last + VCLOCK_STALE + 1));
	t_vb.t += 1000.3;                    // nothing for a second, and the refreshes elsewhere
	CHECK_EQ(t_waits(&c, 1, 0, 0, 0), 0);
	CHECK(!vclock_usable(&c, t_vb.t));   // not at once: the waits have to fit again
	t_waits(&c, 2 * VCLOCK_N, 0.04, 0.1, 0);
	CHECK(vclock_usable(&c, t_vb.t));
	CHECK(fabs(t_clock_off(&c)) < 0.15);
}

TEST(monitor_clock_only_with_its_switch_and_the_gpu)
{
	int on = g_monClockOn, want = g_gpuWanted, scale = g_scale, state = g_gpu.state;
	vclock keep = g_mc.c;
	double refresh = g_perf.refresh, now = perf_now();
	g_gpuWanted = 1; g_scale = SCALE_SMOOTH; g_gpu.state = 1;
	vclock_start(&g_mc.c, 7.7);          // (no display's period)
	g_mc.c.ok = TRUE; g_mc.c.at = now - 1; g_mc.c.last = now;
	g_monClockOn = 1;
	CHECK(fabs(perf_next_refresh(now) - (now + 6.7)) < 0.001);
	CHECK(g_perf.refresh == 7.7);
	g_mc.c.ok = FALSE;                   // the waits don't fit: DWM
	perf_next_refresh(now);
	CHECK(g_perf.refresh != 7.7);
	g_mc.c.ok = TRUE;
	g_gpuWanted = 0;                     // the processor draws: DWM
	perf_next_refresh(now);
	CHECK(g_perf.refresh != 7.7);
	g_gpuWanted = 1; g_monClockOn = 0;   // off: DWM
	perf_next_refresh(now);
	CHECK(g_perf.refresh != 7.7);
	CHECK(display_period(L"\\\\.\\NO SUCH DISPLAY") == 0);
	g_mc.c = keep; g_perf.refresh = refresh;
	g_monClockOn = on; g_gpuWanted = want; g_scale = scale; g_gpu.state = state;
}

/* The half-drawn first picture of a zoomed battle is held only while entering the battle, and never long. */
TEST(battle_half_drawn_hold_only_while_entering)
{
	int off = g_off, extra = g_extra;
	g_off = 960; g_extra = 0;
	static BYTE frame[1600 * 480];   // all black: nothing drawn yet
	PALETTEENTRY pal[256] = { { 0 } };
	int mapW = battle_map_w();
	CHECK(!battle_half_drawn(frame, 1600, 480, pal, mapW, FALSE));   // after the start: never held
	CHECK(battle_half_drawn(frame, 1600, 480, pal, mapW, TRUE));     // entering: held
	Sleep(550);
	CHECK(!battle_half_drawn(frame, 1600, 480, pal, mapW, TRUE));    // but at most half a second
	battle_half_drawn(frame, 1600, 480, pal, mapW, FALSE);           // (its clock back to the start)
	g_off = off; g_extra = extra;
}

/* ================================ the wheel zoom in battles (WheelZoom) */

/* Zooming keeps the field point under the cursor where it is, and the shown part stays inside the field. */
TEST(wheel_zoom_keeps_the_point_under_the_cursor)
{
	int fw = 1000, fh = 900;
	float x = 0, y = 0;
	wz_zoom_about(1.0f, 2.0f, 300, 600, fw, fh, &x, &y);
	CHECK(fabsf(x - 150.25f) < 0.01f); CHECK(fabsf(y - 300.25f) < 0.01f);
	int px = 300, py = 600;                    // the same screen point shows the same field point
	wz_map(2.0f, x, y, fw, fh, &px, &py);
	CHECK_EQ(px, 300); CHECK_EQ(py, 600);
	x = 700; y = 600;                          // near the field's corner: kept inside it
	wz_zoom_about(2.0f, 4.0f, 999, 899, fw, fh, &x, &y);
	CHECK(fabsf(x - 750) < 0.01f); CHECK(fabsf(y - 675) < 0.01f);
	wz_zoom_about(4.0f, 1.0f, 500, 400, fw, fh, &x, &y);   // back out: the whole field
	CHECK_EQ(x, 0.0f); CHECK_EQ(y, 0.0f);
	x = -50; y = 2000;
	wz_clamp(2.0f, fw, fh, &x, &y);
	CHECK_EQ(x, 0.0f); CHECK_EQ(y, 450.0f);
}

/* A zoomed-out battle on a 640x480 window (no wide columns): the picture is 1280x960, the field 1:1 left of the
 * side panel from row 48 down. */
static struct { HWND hwnd; int extra, showW, scale; BOOL integer; } t_wzKeep;
static void t_zoomed_battle(void)
{
	t_wzKeep.hwnd = g_hwnd; t_wzKeep.extra = g_extra; t_wzKeep.showW = g_showW; t_wzKeep.scale = g_scale; t_wzKeep.integer = g_integerScale;
	g_hwnd = NULL; g_extra = 0; g_showW = GAME_W; g_scale = SCALE_SMOOTH; g_integerScale = FALSE;
	g_off = 960; g_battleZoom = TRUE; g_wheelZoom = 2; g_mapSticky = TRUE;   // (up to 4x) g_menuOpen = 0; g_fieldDrag = FALSE;
	*(int *)0x0052af94 = 3;          // the map mode
	*(BYTE *)0x004eac50 = 41;        // the battlefield
	*(int *)0x0057c8fc = 2;          // in a battle
	InterlockedExchange(&g_wzLevel, 0); g_wzAcc = 0; g_wzX = g_wzY = 0;
}
static void t_zoomed_battle_end(void)
{
	InterlockedExchange(&g_wzLevel, 0); g_wzAcc = 0;
	g_off = 0; g_battleZoom = FALSE; g_mapSticky = FALSE;
	*(BYTE *)0x004eac50 = 0; *(int *)0x0057c8fc = 0;
	g_hwnd = t_wzKeep.hwnd; g_extra = t_wzKeep.extra; g_showW = t_wzKeep.showW; g_scale = t_wzKeep.scale; g_integerScale = t_wzKeep.integer;
}

/* The wheel over the field: a notch a step (x1.25, x1.5, x2 ...), the field point under the cursor still under it
 * for the game's mouse, and back out to the whole field. Half notches add up. */
TEST(wheel_zoom_clicks_reach_the_point_shown)
{
	t_zoomed_battle();
	int mapW = battle_map_w();
	int cx = 100, cy = 200, x = cx, y = cy;
	client_to_game(&x, &y);
	CHECK_EQ(x, PANEL_X - mapW + 200); CHECK_EQ(y, 24 + 352);   // 1x: the picture's field point 200, 352
	REQUIRE(wz_wheel(MAKEWPARAM(0, 3 * WHEEL_DELTA), MAKELPARAM(cx, cy)));   // three notches in: x2
	CHECK_EQ(g_wzLevel, 3);
	CHECK(wz_shown());
	int zx = cx, zy = cy;
	client_to_game(&zx, &zy);
	CHECK(abs(zx - x) <= 1 && abs(zy - y) <= 1);   // the point under the cursor didn't move
	zx = cx + 20; zy = cy;                         // 20 window px right: 40 picture px, 20 field px at x2
	client_to_game(&zx, &zy);
	CHECK(abs(zx - (x + 20)) <= 1);
	wz_wheel(MAKEWPARAM(0, -WHEEL_DELTA / 2), MAKELPARAM(cx, cy));   // half a notch: nothing yet
	CHECK_EQ(g_wzLevel, 3);
	wz_wheel(MAKEWPARAM(0, -WHEEL_DELTA / 2), MAKELPARAM(cx, cy));
	CHECK_EQ(g_wzLevel, 2);
	wz_wheel(MAKEWPARAM(0, 20 * WHEEL_DELTA), MAKELPARAM(cx, cy));   // far in: stops at x4
	CHECK_EQ(g_wzLevel, WZ_STEPS - 1);
	wz_wheel(MAKEWPARAM(0, -20 * WHEEL_DELTA), MAKELPARAM(cx, cy));  // far out: the whole field
	CHECK_EQ(g_wzLevel, 0);
	int bx = cx, by = cy;
	client_to_game(&bx, &by);
	CHECK_EQ(bx, x); CHECK_EQ(by, y);
	t_zoomed_battle_end();
}

/* Over anything but the bare battlefield the zoom isn't shown and the wheel is the game's; with the switch off too. */
TEST(wheel_zoom_only_on_the_bare_battlefield)
{
	t_zoomed_battle();
	wz_wheel(MAKEWPARAM(0, 3 * WHEEL_DELTA), MAKELPARAM(100, 200));
	REQUIRE(g_wzLevel == 3);
	*(BYTE *)0x004eac50 = 0x1e;          // a yes/no question over the battle
	CHECK(!wz_shown());
	CHECK(!wz_wheel(MAKEWPARAM(0, WHEEL_DELTA), MAKELPARAM(100, 200)));
	int x = 100, y = 200;
	client_to_game(&x, &y);
	CHECK_EQ(x, PANEL_X - battle_map_w() + 200); CHECK_EQ(y, 24 + 352);   // clicks as at 1x
	*(BYTE *)0x004eac50 = 41;            // gone: the zoom is back
	CHECK(wz_shown());
	int zx = 300, zy = 300;
	client_to_game(&zx, &zy);
	*(BYTE *)0x004eac50 = 42;            // a mouse button held on the field (a selection box): still zoomed
	CHECK(wz_shown());
	int dx = 300, dy = 300;
	client_to_game(&dx, &dy);
	CHECK_EQ(dx, zx); CHECK_EQ(dy, zy);  // (mapped as on 41, not as at 1x)
	*(BYTE *)0x004eac50 = 41;
	g_menuOpen = 1;                      // the F10 panel
	CHECK(!wz_shown());
	g_menuOpen = 0;
	g_wheelZoom = 0;                     // switched off
	CHECK(!wz_shown());
	CHECK(!wz_wheel(MAKEWPARAM(0, WHEEL_DELTA), MAKELPARAM(100, 200)));
	g_wheelZoom = 2;
	g_battleZoom = FALSE;                // battles at normal size: nothing to zoom
	CHECK(!wz_shown());
	t_zoomed_battle_end();
}

/* WheelZoom=1 (the default) stops at x2, the game's normal size; 2 goes on to x4. The F10 switch goes 2x -> 4x -> off
 * -> 2x, and from 4x down to 2x a part zoomed in further is shown at x2. */
TEST(wheel_zoom_stops_at_the_setting)
{
	t_zoomed_battle();
	g_wheelZoom = 1;
	wz_wheel(MAKEWPARAM(0, 20 * WHEEL_DELTA), MAKELPARAM(100, 200));
	CHECK_EQ(kWzStep[g_wzLevel], 2.0f);
	g_wheelZoom = 2;
	wz_wheel(MAKEWPARAM(0, 20 * WHEEL_DELTA), MAKELPARAM(100, 200));
	CHECK_EQ(kWzStep[g_wzLevel], 4.0f);
	menu_change(M_WHEEL);                // 4x -> off
	CHECK_EQ(g_wheelZoom, 0);
	CHECK(!wz_shown());
	menu_change(M_WHEEL);                // off -> 2x
	CHECK_EQ(g_wheelZoom, 1);
	CHECK_EQ(kWzStep[g_wzLevel], 2.0f);
	CHECK(wz_shown());
	menu_change(M_WHEEL);                // 2x -> 4x
	CHECK_EQ(g_wheelZoom, 2);
	t_zoomed_battle_end();
}

/* A new battle starts with the whole field. */
TEST(wheel_zoom_new_battle_starts_whole)
{
	t_zoomed_battle();
	*(int *)0x0057c998 = 500; wz_battle_check();
	wz_wheel(MAKEWPARAM(0, 2 * WHEEL_DELTA), MAKELPARAM(100, 200));
	*(int *)0x0057c998 = 900; wz_battle_check();
	CHECK_EQ(g_wzLevel, 2);              // the same battle going on
	*(int *)0x0057c998 = 3; wz_battle_check();
	CHECK_EQ(g_wzLevel, 0);              // the next one
	t_zoomed_battle_end();
}

/* ================================ the county map zoomed out (CountyZoom) */

/* The wide county map, nothing over it. */
static void t_county_map(void)
{
	g_off = 960; g_extra = 208; g_battleZoom = TRUE; g_countyZoom = TRUE; g_mapSticky = TRUE; g_menuOpen = 0;
	g_wideScreen = 1; g_scale = SCALE_SMOOTH;
	*(int *)0x0052af94 = 3;          // the map mode
	*(BYTE *)0x004eac50 = 0;         // the county map's screen
	*(int *)0x0057c8fc = 0;          // not in a battle
	*(int *)0x0057cb18 = 0;          // the map at its normal scale
	*(int *)0x0053e910 = 0;          // no message from the game's queue over it
	InterlockedExchange(&g_czOut, 0);
	g_czMiddle = FALSE;              // (a notch goes straight out; the middle level: county_zoom_wheel_stops_half_way)
}
static void t_county_map_end(void)
{
	InterlockedExchange(&g_czOut, 0); g_czShowing = 0; g_czMiddle = TRUE;
	g_off = 0; g_extra = 0; g_battleZoom = FALSE; g_countyZoom = TRUE; g_mapSticky = FALSE; g_wideScreen = 0;
	*(int *)0x0052af94 = 0;
}

/* The wheel back (down) shows it zoomed out, forward the normal view; half notches add up. Each zoom out starts a
 * new picture (an older one is not shown). */
TEST(county_zoom_wheel_out_and_back)
{
	t_county_map();
	LONG gen = g_czGen;
	CHECK(cz_wheel(MAKEWPARAM(0, -WHEEL_DELTA / 2), 0));   // half a notch: ours, nothing yet
	CHECK_EQ(g_czOut, 0);
	CHECK(cz_wheel(MAKEWPARAM(0, -WHEEL_DELTA / 2), 0));
	CHECK_EQ(g_czOut, 1);
	CHECK_EQ(g_czGen, gen + 1);
	cz_wheel(MAKEWPARAM(0, -3 * WHEEL_DELTA), 0);           // further out: as far as it goes
	CHECK_EQ(g_czOut, 1);
	CHECK_EQ(g_czGen, gen + 1);
	CHECK(cz_wheel(MAKEWPARAM(0, WHEEL_DELTA), 0));
	CHECK_EQ(g_czOut, 0);
	cz_wheel(MAKEWPARAM(0, -WHEEL_DELTA), 0);
	CHECK_EQ(g_czGen, gen + 2);
	t_county_map_end();
}

/* Only on the bare county map at its normal scale, with BattleZoom (the frame as wide as the doubled field) and the
 * switch on; the F10 switch turned off shows the normal view at once. */
/* CountyZoomMiddle (as shipped): a notch out stops half way, the next goes out; back the same way. The middle level
 * shows the same zoomed-out picture: no new one. */
TEST(county_zoom_wheel_stops_half_way)
{
	t_county_map();
	g_czMiddle = TRUE;
	LONG gen = g_czGen;
	CHECK(cz_wheel(MAKEWPARAM(0, -WHEEL_DELTA), 0));
	CHECK_EQ(g_czOut, CZ_MIDDLE); CHECK_EQ(g_czGen, gen + 1);
	CHECK(cz_wheel(MAKEWPARAM(0, -WHEEL_DELTA), 0));
	CHECK_EQ(g_czOut, 1); CHECK_EQ(g_czGen, gen + 1);
	cz_wheel(MAKEWPARAM(0, -WHEEL_DELTA), 0);
	CHECK_EQ(g_czOut, 1);
	CHECK(cz_wheel(MAKEWPARAM(0, WHEEL_DELTA), 0));
	CHECK_EQ(g_czOut, CZ_MIDDLE); CHECK_EQ(g_czGen, gen + 1);
	CHECK(cz_wheel(MAKEWPARAM(0, WHEEL_DELTA), 0));
	CHECK_EQ(g_czOut, 0);
	t_county_map_end();
}
TEST(county_zoom_only_on_the_bare_county_map)
{
	t_county_map();
	*(BYTE *)0x004eac50 = 0x1e;          // a yes/no question over the map
	CHECK(!cz_wheel(MAKEWPARAM(0, -WHEEL_DELTA), 0));
	*(BYTE *)0x004eac50 = 0;
	*(int *)0x0057cb18 = 2;              // the kingdom overview
	CHECK(!cz_wheel(MAKEWPARAM(0, -WHEEL_DELTA), 0));
	*(int *)0x0057cb18 = 0;
	g_menuOpen = 1;                      // the F10 panel
	CHECK(!cz_wheel(MAKEWPARAM(0, -WHEEL_DELTA), 0));
	g_menuOpen = 0;
	g_battleZoom = FALSE;
	CHECK(!cz_wheel(MAKEWPARAM(0, -WHEEL_DELTA), 0));
	g_battleZoom = TRUE;
	g_off = 0;                           // 4:3
	CHECK(!cz_wheel(MAKEWPARAM(0, -WHEEL_DELTA), 0));
	g_off = 960;
	g_scale = SCALE_SHARP;               // square pixels: the picture isn't built, so the wheel stays the game's
	CHECK(!cz_wheel(MAKEWPARAM(0, -WHEEL_DELTA), 0));
	g_scale = SCALE_SMOOTH;
	CHECK_EQ(g_czOut, 0);
	REQUIRE(cz_wheel(MAKEWPARAM(0, -WHEEL_DELTA), 0));
	REQUIRE(g_czOut == 1);
	menu_change(M_COUNTY);               // off in the F10 panel: the normal view, and the wheel is the game's
	CHECK(!g_countyZoom);
	CHECK_EQ(g_czOut, 0);
	CHECK(!cz_wheel(MAKEWPARAM(0, -WHEEL_DELTA), 0));
	CHECK_EQ(g_czOut, 0);
	menu_change(M_COUNTY);
	CHECK(g_countyZoom);
	CHECK(cz_wheel(MAKEWPARAM(0, -WHEEL_DELTA), 0));
	CHECK_EQ(g_czOut, 1);
	t_county_map_end();
}

/* A message from the game's queue (an envoy's letter, an event) shows on the map's own screen 0: the wheel stays the
 * game's while it is up, and a map already zoomed out stays zoomed out under it (its scroll laid over the zoomed-out
 * picture, county_zoom_message_scroll_found_by_its_draw): the picture is not dropped. */
TEST(county_zoom_not_over_a_message)
{
	t_county_map();
	*(int *)0x0053e910 = 170;            // the Baron's letter, on screen 0
	CHECK(map_message_up());
	CHECK(!cz_wheel(MAKEWPARAM(0, -WHEEL_DELTA), 0));
	CHECK_EQ(g_czOut, 0);
	*(int *)0x0053e910 = 0;              // closed
	CHECK(!map_message_up());
	REQUIRE(cz_wheel(MAKEWPARAM(0, -WHEEL_DELTA), 0));
	REQUIRE(g_czOut == 1);
	*(int *)0x0053e910 = 170;            // a letter comes in with the map zoomed out
	CHECK(!cz_wheel(MAKEWPARAM(0, WHEEL_DELTA), 0));   // the wheel is the game's, the zoom stays for after it
	CHECK_EQ(g_czOut, 1);
	LONG gen = g_czGen;
	cz_draw();                           // the game's redraw under the letter: the zoomed-out picture kept
	CHECK_EQ(g_czGen, gen);
	*(int *)0x0053e910 = 0;
	t_county_map_end();
}

/* A click on the zoomed-out map: the game's pick runs with the picture's view and the mouse's point in it, and what
 * it leaves is turned back into the game's own view; the game's view and mouse are as before. */
static struct { int cols, firstX, firstCol, row, firstY, rows, mx, my; } t_czSaw;
static int __cdecl t_cz_pick_stub(int arg)
{
	t_czSaw.cols = MAP_COLUMNS; t_czSaw.firstX = MAP_FIRST_X; t_czSaw.firstCol = MAP_FIRST_COL;
	t_czSaw.row = *(int *)0x005651b8; t_czSaw.firstY = *(int *)0x00553244; t_czSaw.rows = *(int *)0x0056d67c;
	t_czSaw.mx = *(int *)0x004e65fc; t_czSaw.my = *(int *)0x004e65f4;
	PICKED_COL = 7; *(int *)0x005681f4 = 9;     // column 7, half-row 9 of the picture's view
	*(int *)0x00553ff8 = 600; *(int *)0x00553fe8 = 400;
	*(int *)0x00568974 = 42;                    // the cell's record
	return arg + 1;
}
TEST(county_zoom_click_picks_the_cell_shown)
{
	t_county_map();
	static BYTE pix[1];
	cz_buf v = { 0 };
	v.pix = pix; v.gen = g_czGen; v.nc = 23; v.nr = 66; v.fc = 10; v.fr = 20; v.fx = -30; v.fy = -5; v.dx = 500; v.dy = 228;
	cz_buf *keepShown = g_czShown;
	pick_cell_t keepPick = o_pick_cell;
	g_czShown = &v; o_pick_cell = t_cz_pick_stub;
	InterlockedExchange(&g_czOut, 1); g_czShowing = 1; g_czMouse.on = FALSE;
	MAP_COLUMNS = 12; MAP_FIRST_X = -10; MAP_FIRST_COL = 15; *(int *)0x005651b8 = 30; *(int *)0x00553244 = 7; *(int *)0x0056d67c = 34;
	*(int *)0x004e65fc = 100; *(int *)0x004e65f4 = 200;   // the game's mouse
	int r = h_pick_cell(1);
	CHECK_EQ(r, 2);
	CHECK_EQ(t_czSaw.cols, 23); CHECK_EQ(t_czSaw.firstX, -30); CHECK_EQ(t_czSaw.firstCol, 10);
	CHECK_EQ(t_czSaw.row, 20); CHECK_EQ(t_czSaw.firstY, -5); CHECK_EQ(t_czSaw.rows, 66);
	CHECK_EQ(t_czSaw.mx, 2 * (100 + 208) + 1); CHECK_EQ(t_czSaw.my, 2 * 200 - 24 + 1);   // its point in the picture
	CHECK_EQ(MAP_COLUMNS, 12); CHECK_EQ(MAP_FIRST_X, -10); CHECK_EQ(MAP_FIRST_COL, 15);   // the game's view as it was
	CHECK_EQ(*(int *)0x005651b8, 30); CHECK_EQ(*(int *)0x00553244, 7); CHECK_EQ(*(int *)0x0056d67c, 34);
	CHECK_EQ(*(int *)0x004e65fc, 100); CHECK_EQ(*(int *)0x004e65f4, 200);
	CHECK_EQ(MAP_FIRST_COL + PICKED_COL, 10 + 7);                  // the same cell, from the game's view
	CHECK_EQ(*(int *)0x005651b8 + *(int *)0x005681f4, 20 + 9);
	CHECK_EQ(*(int *)0x00553ff8, 100); CHECK_EQ(*(int *)0x00553fe8, 172);
	CHECK_EQ(*(int *)0x00568974, 42);
	// the window's precise point (client_to_game) when it is for the same game point
	g_czMouse.on = TRUE; g_czMouse.x = 700; g_czMouse.y = 300; g_czMouse.gx = 100; g_czMouse.gy = 200;
	h_pick_cell(0);
	CHECK_EQ(t_czSaw.mx, 700); CHECK_EQ(t_czSaw.my, 300);
	g_czMouse.gx = 101;                  // a stale one: from the game's mouse
	h_pick_cell(0);
	CHECK_EQ(t_czSaw.mx, 2 * (100 + 208) + 1);
	// over the side panel, the normal view, or an old picture: the game's own pick
	t_czSaw.mx = 0;
	*(int *)0x004e65fc = PANEL_X + 10;
	h_pick_cell(0);
	CHECK_EQ(t_czSaw.mx, PANEL_X + 10);
	*(int *)0x004e65fc = 100;
	g_czShowing = 0;
	h_pick_cell(0);
	CHECK_EQ(t_czSaw.mx, 100);
	g_czShowing = 1; v.gen = g_czGen - 1;
	h_pick_cell(0);
	CHECK_EQ(t_czSaw.mx, 100);
	g_czShown = keepShown; o_pick_cell = keepPick;
	t_county_map_end();
}

/* The zoomed picture: the field enlarged from the shown part, the top bar and the side panel untouched. A field
 * of 400x300 picture px, its left half one colour and its right half another, under a bar of 48 rows. */
TEST(wheel_zoom_picture_enlarges_only_the_field)
{
	t_zoomed_battle();
	enum { W = 500, H = 348, FW = 400, A = 0x112233, B = 0x445566, BAR = 0x778899, PANEL = 0xaabbcc };
	static DWORD pic[W * H];
	for (int y = 0; y < H; y++) for (int x = 0; x < W; x++)
		pic[y * W + x] = y < 48 ? BAR : x >= FW ? PANEL : x < FW / 2 ? A : B;
	InterlockedExchange(&g_wzLevel, 3); g_wzX = 0; g_wzY = 0;   // x2 from the field's top-left: its left half
	const DWORD *out = wz_apply(pic, W, H, 1, FW);
	REQUIRE(out != pic);
	CHECK_EQ(out[10 * W + 250], (DWORD)BAR);
	CHECK_EQ(out[100 * W + 10], (DWORD)A); CHECK_EQ(out[100 * W + 390], (DWORD)A);   // all of it the left half
	CHECK_EQ(out[300 * W + 450], (DWORD)PANEL);
	g_wzX = 200;                                                // its right half
	out = wz_apply(pic, W, H, 1, FW);
	CHECK_EQ(out[100 * W + 10], (DWORD)B); CHECK_EQ(out[340 * W + 399], (DWORD)B);
	g_wzX = 900; g_wzY = -40;                                   // asked beyond the field: kept inside it
	out = wz_apply(pic, W, H, 1, FW);
	CHECK_EQ(out[60 * W + 5], (DWORD)B);
	t_zoomed_battle_end();
}

/* Zoomed in, a screen edge or a scroll key first slides the shown part across the field; the game scrolls the
 * battlefield only once the part is at the field's edge on that side. Before, the part stayed where it was and the
 * field beside it couldn't be reached where the game's view was already at the end of the battlefield. */
/* The battle minimap's frame: zoomed in, the marks go round the shown part; the game's frame round the whole field
 * and the part's last frame get their ground back (bit 0, for the minimap's call only). A battle of 60 x 50 cells, the
 * view's 43 x 29 cells from cell 10, 5. */
enum { T_CW = 60, T_CH = 50, T_ST = 8 };
static BYTE t_cells[T_CW * T_CH * T_ST], t_seen[T_CW * T_CH];   // t_seen: byte 2 of each cell as the minimap saw it
static void __cdecl t_mini_rows(int row0, int n)
{
	for (int row = row0; row < row0 + n; row++) for (int c = 0; c < T_CW; c++) {
		t_seen[row * T_CW + c] = t_cells[(row * T_CW + c) * T_ST + 2];
		t_cells[(row * T_CW + c) * T_ST + 2] &= ~2;   // (as the game: a frame drawn, its mark taken off)
	}
}
static BYTE t_flag(int c, int row) { return t_cells[(row * T_CW + c) * T_ST + 2]; }
static void t_game_frame(void)   // the game's battlefield marks the edge of the view it drew, every frame
{
	for (int c = 10; c < 53; c++) { t_cells[(5 * T_CW + c) * T_ST + 2] |= 2; t_cells[(33 * T_CW + c) * T_ST + 2] |= 2; }
	for (int row = 5; row < 34; row++) { t_cells[(row * T_CW + 10) * T_ST + 2] |= 2; t_cells[(row * T_CW + 52) * T_ST + 2] |= 2; }
}
static void t_frame(void) { t_game_frame(); h_mini_rows(0, T_CH); }
TEST(wheel_zoom_minimap_frame_round_the_shown_part)
{
	t_zoomed_battle();
	mini_rows_t keep = o_mini_rows;
	o_mini_rows = t_mini_rows;
	memset(t_cells, 0, sizeof t_cells);
	*(BYTE **)0x004e6574 = t_cells; *(int *)0x004e5d50 = T_ST; *(int *)0x004e6578 = T_CW; *(int *)0x004e6570 = T_CH;
	*(int *)0x004e5d5c = 43; *(int *)0x004e5d4c = 29; *(int *)0x004e657c = 10; *(int *)0x004e6580 = 5;
	int fw = battle_map_w();
	*(int *)0x004e6558 = PANEL_X - fw; *(int *)0x004e6554 = 24;   // the view's first cell at the field's top-left
	t_frame();                                      // not zoomed: the game's frame as it is
	CHECK_EQ(t_seen[5 * T_CW + 52] & 3, 2);
	InterlockedExchange(&g_wzLevel, 3); g_wzX = 0; g_wzY = 0;  // x2 at the field's top-left
	int r[4];
	wz_mini_rect(r);
	CHECK_EQ(r[0], 10); CHECK_EQ(r[1], 5);
	CHECK(abs((r[2] - r[0] + 1) - (fw / 2 + 31) / 32) <= 1);   // half the field's width in cells
	CHECK(abs((r[3] - r[1] + 1) - ((2 * GAME_H - 48) / 2 + 31) / 32) <= 1);
	t_frame();
	CHECK_EQ(t_seen[5 * T_CW + 10] & 2, 2);                    // the part's corner (also the field's): framed
	CHECK_EQ(t_seen[r[3] * T_CW + r[2]] & 2, 2);               // its far corner, inside the field: framed
	CHECK_EQ(t_seen[5 * T_CW + 52] & 3, 1);                    // the field's far corner: its ground drawn, no frame
	CHECK_EQ(t_flag(52, 5) & 3, 0);                            // (bit 0 only for the minimap's call)
	CHECK_EQ(t_seen[20 * T_CW + 30] & 3, 0);                   // inside the part: nothing
	g_wzX = 300;                                               // the part moves right: its last frame gets its ground
	t_frame();
	CHECK_EQ(t_seen[r[3] * T_CW + 10] & 3, 1);
	int r2[4];
	wz_mini_rect(r2);
	REQUIRE(r2[0] > r[0]);
	InterlockedExchange(&g_wzLevel, 0);                        // zoomed out: the part's frame gets its ground, then as the game
	t_frame();
	CHECK_EQ(t_seen[r2[3] * T_CW + r2[2]] & 3, 1);             // (it stayed beside the game's frame at first)
	memset(t_seen, 0, sizeof t_seen);
	t_frame();
	CHECK_EQ(t_seen[20 * T_CW + 30] & 3, 0);
	*(BYTE **)0x004e6574 = NULL;
	o_mini_rows = keep;
	t_zoomed_battle_end();
}

static int t_due = 1;   // the game's scroll clock, played by the test
static int __cdecl t_scroll_due(void) { return t_due; }
TEST(wheel_zoom_edges_slide_the_shown_part_first)
{
	t_zoomed_battle();
	int (__cdecl *due)(void) = wz_scroll_due;
	wz_scroll_due = t_scroll_due; t_due = 1;
	int fw = battle_map_w();
	float maxX = fw - fw / 4.0f;
	InterlockedExchange(&g_wzLevel, WZ_STEPS - 1); g_wzX = 0; g_wzY = 0;   // x4, at the field's top-left
	*(int *)0x0055ce70 = 10; *(int *)0x005678a0 = 5;            // the game's view (col, row)
	CHECK_EQ(wz_pan(1), 1);                                      // left: already there, the game scrolls
	CHECK_EQ(g_wzHeld, 0);
	CHECK_EQ(wz_pan(2), 0);                                      // right: the part slides, the game doesn't scroll
	CHECK_EQ(g_wzHeld, 2);
	wz_pan_frame(0, 0);
	CHECK(fabsf(g_wzX - 8) < 0.01f);                             // a cell on the screen a frame: 32 / 4 field px
	t_due = 0;                                                   // between the game's scroll steps: still
	wz_pan_frame(0, 0);
	CHECK(fabsf(g_wzX - 8) < 0.01f);
	t_due = 1;
	CHECK_EQ(wz_pan(2 | 8), 0);                                  // diagonal
	wz_pan_frame(0, 0);
	CHECK(fabsf(g_wzX - 16) < 0.01f); CHECK(fabsf(g_wzY - 8) < 0.01f);
	// at the right edge the game scrolls a cell; the part goes back a cell less a frame's slide, so the field goes on
	// at a cell on the screen a frame and the game scrolls again every 4th frame (it rushed past at x4 before)
	g_wzX = maxX; g_wzY = 0;
	CHECK_EQ(wz_pan(2), 2);
	*(int *)0x0055ce70 = 11;
	wz_pan_frame(1, 0);
	CHECK(fabsf(g_wzX - (maxX - 24)) < 0.01f);
	CHECK_EQ(g_wzPendView, 11 + 5 * 256);                        // frames of the old view: the part where it was
	CHECK(fabsf(g_wzPendX - 32) < 0.01f);
	for (int f = 0; f < 3; f++) { CHECK_EQ(wz_pan(2), 0); wz_pan_frame(0, 0); }
	CHECK(fabsf(g_wzX - maxX) < 0.01f);
	CHECK_EQ(wz_pan(2), 2);                                      // the 4th frame: the game's scroll again
	enum { W = 500, H = 348 };                                   // a frame of the new view reaches the screen: caught up
	static DWORD pic[W * H];
	InterlockedExchange(&g_primaryView, 11 + 5 * 256);
	wz_apply(pic, W, H, 1, 400);
	CHECK_EQ(g_wzPendView, -1); CHECK_EQ(g_wzPendX, 0.0f);
	InterlockedExchange(&g_primaryView, -1);
	// the scroll keys: a key panning the part isn't passed on as an edge
	BOOL w = g_wasdOn; g_wasdOn = TRUE;
	POINT p = { 300, 200 };
	g_wasd = 1; wz_pan(1);
	REQUIRE(g_wzHeld == 1);
	wasd_edges(&p, 600, 400);
	CHECK_EQ(p.x, 300);
	g_wasd = 2; wz_pan(2);                                       // at the right edge: the game's scroll again
	wasd_edges(&p, 600, 400);
	CHECK_EQ(p.x, 600);
	g_wasd = 0; g_wasdOn = w;
	InterlockedExchange(&g_wzLevel, 0);                          // not zoomed: every edge is the game's
	CHECK_EQ(wz_pan(15), 15);
	*(int *)0x0055ce70 = 0; *(int *)0x005678a0 = 0;
	wz_scroll_due = due;
	t_zoomed_battle_end();
}

/* Zoomed in, a minimap click (or a group's number key) shows the spot jumped to: the game puts it in the middle of
 * its view, and the shown part goes round it. Before, the part kept its place in the field and showed somewhere
 * else. A click that sends the selected units there moves nothing. */
static int t_clickCol, t_clickRow, t_clickOrders;
static void __cdecl t_game_clamp(void)   // the game's scroll limit (FUN_0047ed34)
{
	if (BATTLE_COL < 0) BATTLE_COL = 0;
	if (BATTLE_ROW < 0) BATTLE_ROW = 0;
	if (BATTLE_COL > 0x41) BATTLE_COL = 0x41;
	if (BATTLE_ROW > 0x42) BATTLE_ROW = 0x42;
}
static int __cdecl t_mini_click(void)   // the game's minimap click (FUN_00432443), with the jump moved to the middle
{
	if (t_clickOrders) return 1;
	BATTLE_COL = t_clickCol - (7 + BATTLE_MORE_COLS / 2);
	BATTLE_ROW = t_clickRow - (7 + BATTLE_MORE_ROWS / 2);
	h_battle_clamp();
	return 1;
}
TEST(wheel_zoom_minimap_click_shows_the_spot)
{
	t_zoomed_battle();
	mini_click_t keepClick = o_mini_click;
	battle_clamp_t keepClamp = o_battle_clamp;
	int k = g_battleK, r = g_battleR;
	o_mini_click = t_mini_click; o_battle_clamp = t_game_clamp;
	g_battleK = BATTLE_MORE_COLS; g_battleR = BATTLE_MORE_ROWS;
	int fw = battle_map_w(), fh = 2 * GAME_H - 48;
	*(int *)0x004e6558 = PANEL_X - fw; *(int *)0x004e6554 = 24;   // the view's first cell at the field's top-left
	InterlockedExchange(&g_wzLevel, WZ_STEPS - 1); g_wzX = 0; g_wzY = 0;   // x4, at the field's top-left
	t_clickCol = 40; t_clickRow = 40; t_clickOrders = 0;
	CHECK_EQ(h_mini_click(), 1);
	float cx = (40 - BATTLE_COL) * 32 + 16, cy = (40 - BATTLE_ROW) * 32 + 16;   // the cell's middle in the field
	CHECK(fabsf(g_wzX + fw / 8.0f - cx) < 0.5f); CHECK(fabsf(g_wzY + fh / 8.0f - cy) < 0.5f);   // the part round it
	CHECK_EQ(g_wzPendView, BATTLE_VIEW_NOW());                     // the old view's frames: the part where it was
	CHECK(fabsf(g_wzPendX + g_wzX) < 0.01f);
	CHECK_EQ(g_wzJump, -1);
	t_clickCol = 79; t_clickRow = 79;                              // the battlefield's far corner: its view stops short
	h_mini_click();
	CHECK_EQ(BATTLE_COL, 0x41 - BATTLE_MORE_COLS);
	cx = (79 - BATTLE_COL) * 32; cy = (79 - BATTLE_ROW) * 32;     // the cell's top-left (the last row is half drawn)
	CHECK(cx >= g_wzX && cx < g_wzX + fw / 4.0f); CHECK(cy >= g_wzY && cy < g_wzY + fh / 4.0f);   // still shown
	float x = g_wzX, y = g_wzY;
	t_clickOrders = 1; t_clickCol = 10; t_clickRow = 10;           // the units sent there: nothing moves
	h_mini_click();
	CHECK_EQ(g_wzX, x); CHECK_EQ(g_wzY, y);
	h_battle_clamp();                                              // the game's scroll limit every frame: nothing
	CHECK_EQ(g_wzX, x);
	InterlockedExchange(&g_wzLevel, 0);                            // not zoomed: nothing to move
	t_clickOrders = 0;
	h_mini_click();
	CHECK_EQ(g_wzX, x);
	InterlockedExchange(&g_wzPendView, -1); g_wzPendX = g_wzPendY = 0;
	BATTLE_COL = 0; BATTLE_ROW = 0;
	o_mini_click = keepClick; o_battle_clamp = keepClamp; g_battleK = k; g_battleR = r;
	t_zoomed_battle_end();
}

/* A made-up wide map 1100 columns wide (game x 0 at column 600): a window at columns 900..999, rows 100..299, and a
 * wider scroll over it (columns 850..1049, rows 150..199). The 2x picture holds each map pixel's own column number,
 * so a map pixel moved to the wrong place shows. */
enum { TW_SW = 1100, TW_WIN = 0xab0000, TW_SCROLL = 0xcd0000 };
static void t_window_scene(BOOL window, BOOL scroll, BOOL flag)
{
	memset(g_frame8, 0, TW_SW * GAME_H); memset(g_snap8, 0, TW_SW * GAME_H);
	for (int y = 0; y < 2 * GAME_H; y++) for (int x = 0; x < 2 * TW_SW; x++)
		g_frame2x[y * 2 * TW_SW + x] = g_snap2x[y * 2 * TW_SW + x] = (DWORD)x;
	for (int y = 0; y < GAME_H; y++) for (int x = 0; x < TW_SW; x++) {
		DWORD v = 0;
		if (window && y >= 100 && y < 300 && x >= 900 && x < 1000) v = TW_WIN;
		if (scroll && y >= 150 && y < 200 && x >= 850 && x < 1050) v = TW_SCROLL;
		if (flag && y >= 40 && y < 52 && x >= 300 && x < 312) v = 0x00ee00;   // a flag waving elsewhere on the map
		if (!v) continue;
		g_frame8[y * TW_SW + x] = (BYTE)(v >> 16 | v >> 8);
		for (int r = 0; r < 2; r++) for (int c = 0; c < 2; c++) g_frame2x[(2 * y + r) * 2 * TW_SW + 2 * x + c] = v;
	}
}
#define TW_PX(x, y) g_frame2x[(2 * (y)) * 2 * TW_SW + 2 * (x)]

TEST(moved_window_moves_only_its_own_rows)
{
	int off = g_off, snap = g_snapW;
	g_off = 600; g_snapW = TW_SW; g_winLockS = 0; g_winLeftT = 0;
	t_window_scene(TRUE, TRUE, FALSE);
	window_shift(2, 0, TW_SW, NULL);   // the Town Center (screen 2)
	int s = g_winShift;
	REQUIRE(s > 2);
	CHECK_EQ(s, (850 + 1050) / 2 - (600 + 478) / 2);    // the box's middle onto the middle of the map on screen
	CHECK_EQ(TW_PX(900 - s, 120), TW_WIN);              // the window, moved
	CHECK_EQ(TW_PX(850 - s, 170), TW_SCROLL);           // the scroll, moved with it
	// a row with only the window: the map left of the window stays where it is (1.5.1 moved it with the window)
	CHECK_EQ(TW_PX(850 - s, 120), (DWORD)(2 * (850 - s)));
	CHECK_EQ(TW_PX(1020, 120), 2040);                   // and right of it the map is the map
	CHECK_EQ(TW_PX(950, 120), 1900);                    // where the window was: the map from before
	g_off = off; g_snapW = snap; g_winLockS = 0; InterlockedExchange(&g_winShift, 0);
}

/* Closed back to the map: moved on while the frame still holds the window, and stopped at once when what differs is
 * no longer the window (flags waving elsewhere were moved and cut in pieces). */
TEST(moved_window_after_closing_only_while_still_there)
{
	int off = g_off, snap = g_snapW;
	g_off = 600; g_snapW = TW_SW; g_winLockS = 0; g_winLeftT = 0;
	t_window_scene(TRUE, FALSE, FALSE);
	window_shift(2, 0, TW_SW, NULL);                           // up: moved, its box remembered
	int s = g_winShift;
	REQUIRE(s > 2);
	g_winLeftT = GetTickCount();                         // then closed with a right-click
	t_window_scene(TRUE, FALSE, FALSE);                  // the game's frame still holds it
	window_shift(0, 0, TW_SW, NULL);
	CHECK_EQ(g_winShift, s);
	CHECK_EQ(TW_PX(900 - s, 120), TW_WIN);
	t_window_scene(FALSE, FALSE, TRUE);                  // the map redrawn; only a flag waving
	window_shift(0, 0, TW_SW, NULL);
	CHECK_EQ(g_winShift, 0);
	CHECK_EQ(g_snapW, 0);
	CHECK_EQ(TW_PX(300, 45), 0x00ee00);                  // the flag where it is
	g_off = off; g_snapW = snap; g_winLockS = 0; g_winLeftT = 0;
}

/* The county map zoomed out with a window over it (the Town Center, a field's box): the window as the game drew it,
 * moved to the middle as ever, and the zoomed-out map round it and where it was - not the kept map at normal size. */
TEST(county_zoom_window_keeps_the_zoomed_map_round_it)
{
	int off = g_off, snap = g_snapW; BOOL tiles = g_showTiles; DWORD lut7 = g_lut[7]; Surface *back = g_back;
	static Surface sb;
	sb.pitch = 2300; g_back = &sb;
	cz_buf v = { 0 };
	v.w = 2 * (600 + PANEL_X); v.h = 2 * (GAME_H - 24); v.sw = TW_SW;    // the field: frame columns 0 .. game x PANEL_X
	REQUIRE((v.pix = malloc((size_t)sb.pitch * (CZ_M + 24 + v.h + CZ_BELOW))) != NULL);
	memset(v.pix, 7, (size_t)sb.pitch * (CZ_M + 24 + v.h + CZ_BELOW));
	g_lut[7] = 0x123456; g_showTiles = FALSE;
	g_off = 600; g_snapW = TW_SW; g_winLockS = 0; g_winLeftT = 0;
	t_window_scene(TRUE, FALSE, FALSE);
	REQUIRE(cz_win_spans(0, TW_SW));
	CHECK_EQ(g_czWinA[120], 900); CHECK_EQ(g_czWinB[120], 1000);
	CHECK(g_czWinA[50] >= g_czWinB[50]);                 // a row without it
	cz_field(&v, TW_SW, TRUE);
	CHECK_EQ(TW_PX(950, 120), TW_WIN);                   // the window left as drawn
	CHECK_EQ(TW_PX(500, 120), 0x123456);                 // the zoomed-out map beside it
	CHECK_EQ(TW_PX(950, 400), 0x123456);                 // and below it
	window_shift(2, 0, TW_SW, &v);
	int s = g_winShift;
	REQUIRE(s > 2);
	CHECK_EQ(TW_PX(900 - s, 120), TW_WIN);               // moved to the middle
	CHECK_EQ(TW_PX(990, 120), 0x123456);                 // where it was: the zoomed-out map (not the kept map's 1980)
	// the map behind it moved (nearly everything differs): no window found, the normal view
	g_winLockS = 0; InterlockedExchange(&g_winShift, 0);
	memset(g_frame8, 5, TW_SW * GAME_H);
	CHECK(!cz_win_spans(0, TW_SW));
	free(v.pix);
	g_back = back; g_lut[7] = lut7; g_showTiles = tiles;
	g_off = off; g_snapW = snap; g_winLockS = 0; g_winLeftT = 0;
}

/* A message from the game's queue over the zoomed-out county map: what the scroll's draw changed is the scroll, each
 * row's span of it left to the game's drawing (cz_field), the zoomed-out map round it instead of the normal view. */
TEST(county_zoom_message_scroll_found_by_its_draw)
{
	int off = g_off, extra = g_extra, msg = *(int *)0x0053e910; LONG out = g_czOut; Surface *back = g_back;
	static Surface sb; static BYTE bits[1000 * GAME_H];
	sb.pitch = 1000; sb.w = 1000; sb.h = GAME_H; sb.bits = bits; g_back = &sb;
	g_extra = 200; g_off = 300; InterlockedExchange(&g_czOut, 1); *(int *)0x0053e910 = 174;
	memset(bits, 3, sizeof bits);
	REQUIRE(msg_spans_begin());
	for (int y = 128; y < 384; y++)   // the scroll: a ragged left edge, and inside it one pixel the same as the map
		for (int x = 120 + (y & 3); x < 568; x++) bits[y * 1000 + 100 + x] = (BYTE)(x == 300 ? 3 : 9);
	msg_spans_end();
	CHECK(g_msgOk); CHECK_EQ(g_msgId, 174); CHECK_EQ(g_msgSx, 100); CHECK_EQ(g_msgSw, 840);
	CHECK_EQ(g_msgA[201], 121); CHECK_EQ(g_msgB[201], 568);
	CHECK(g_msgA[100] >= g_msgB[100]); CHECK(g_msgA[400] >= g_msgB[400]);   // rows above and below it
	REQUIRE(msg_spans_begin()); msg_spans_end();
	CHECK(!g_msgOk);                                     // nothing drawn: not found (the normal view: it always shows)
	InterlockedExchange(&g_czOut, 0);
	CHECK(!msg_spans_begin());                           // not zoomed out: nothing to find
	g_back = back; g_off = off; g_extra = extra; InterlockedExchange(&g_czOut, out); *(int *)0x0053e910 = msg; g_msgOk = FALSE;
}

/* An army selected (screen 16) is the county map too: the wheel zooms out, and the army scroll stays over the
 * zoomed-out map (caught from the frame before the zoomed-out map takes the field, laid on after). */
TEST(county_zoom_with_an_army_selected)
{
	t_county_map();
	*(BYTE *)0x004eac50 = 16;
	CHECK(cz_wheel(MAKEWPARAM(0, -WHEEL_DELTA), 0));
	CHECK_EQ(g_czOut, 1);
	t_county_map_end();

	int off = g_off; BOOL tiles = g_showTiles; DWORD lut7 = g_lut[7]; Surface *back = g_back; SCROLL_OVL keep0 = g_ovl[0], keep1 = g_ovl[1];
	static Surface sb;
	sb.pitch = 2300; g_back = &sb;
	cz_buf v = { 0 };
	v.w = 2 * (600 + PANEL_X); v.h = 2 * (GAME_H - 24); v.sw = TW_SW;
	REQUIRE((v.pix = malloc((size_t)sb.pitch * (CZ_M + 24 + v.h + CZ_BELOW))) != NULL);
	memset(v.pix, 7, (size_t)sb.pitch * (CZ_M + 24 + v.h + CZ_BELOW));
	g_lut[7] = 0x123456; g_showTiles = FALSE; g_off = 600;
	t_window_scene(FALSE, FALSE, FALSE);
	memset(g_apUnder, 0, sizeof g_apUnder);
	memset(g_apSnap, 0, sizeof g_apSnap);
	for (int r = 20; r < AP_H - 20; r++) for (int c = 10; c < AP_W - 10; c++) {   // the scroll, ragged edges round it
		int x = 600 + AP_X + c, y = AP_Y + r;
		g_apSnap[r * AP_W + c] = g_frame8[y * TW_SW + x] = 9;
		for (int k = 0; k < 2; k++) for (int j = 0; j < 2; j++) g_frame2x[(2 * y + k) * 2 * TW_SW + 2 * x + j] = TW_SCROLL;
	}
	memset(g_ovl, 0, sizeof g_ovl);
	g_ovl[0].x = AP_X; g_ovl[0].y = AP_Y; g_ovl[0].w = AP_W; g_ovl[0].h = AP_H; g_ovl[0].snap = g_apSnap; g_ovl[0].under = g_apUnder;
	g_ovl[0].gen = 1; g_ovl[0].on = 1;
	scroll_overlays_catch(0, TW_SW);
	cz_field(&v, TW_SW, FALSE);
	scroll_overlays_lay(TW_SW);
	CHECK_EQ(TW_PX(600 + AP_X + AP_W / 2, AP_Y + AP_H / 2), TW_SCROLL);   // the scroll
	CHECK_EQ(TW_PX(600 + AP_X + 2, AP_Y + AP_H / 2), 0x123456);           // its ragged edge: the zoomed-out map
	CHECK_EQ(TW_PX(500, 120), 0x123456);
	free(g_ovl[0].cache);
	free(v.pix);
	g_ovl[0] = keep0; g_ovl[1] = keep1;
	g_back = back; g_lut[7] = lut7; g_showTiles = tiles; g_off = off;
}

/* Which screens keep the county map zoomed out: the map, its windows, the panels the game draws over the map and
 * the end of a turn; not the paintings and battles. Before, only the map and its windows did: the normal view came
 * back for as long as a top menu was open, at siege preparations and through a turn's end. */
TEST(county_zoom_screens_that_keep_it)
{
	int under = *(int *)0x004f0350;
	*(int *)0x004f0350 = 0;
	static const BYTE over[] = { 50, 53, 54, 57, 66, 67, 33, 30, 37, 49, 18, 19, 29, 9, 17, 20, 21, 22, 24, 25 };
	for (int i = 0; i < (int)sizeof over; i++) CHECK_EQ(cz_screen(over[i]), CZ_OVER);
	CHECK_EQ(cz_screen(0), CZ_MAP); CHECK_EQ(cz_screen(16), CZ_MAP);
	CHECK_EQ(cz_screen(2), CZ_WINDOW); CHECK_EQ(cz_screen(11), CZ_WINDOW);
	CHECK_EQ(cz_screen(35), CZ_FADE); CHECK_EQ(cz_screen(36), CZ_FADE);
	static const BYTE no[] = { 8, 10, 12, 23, 27, 28, 31, 32, 34, 39, 40, 41, 42, 43, 46, 69 };
	for (int i = 0; i < (int)sizeof no; i++) CHECK_EQ(cz_screen(no[i]), CZ_NO);
	*(int *)0x004f0350 = 2;              // a scroll over a window: moved with the window, as before
	CHECK_EQ(cz_screen(57), CZ_WINDOW); CHECK_EQ(cz_screen(39), CZ_WINDOW);
	*(int *)0x004f0350 = under;
}

/* When it shows: (kind, message up, its scroll found, reference, kept map). */
TEST(county_zoom_shows_only_with_what_it_needs)
{
	CHECK(cz_shows(CZ_MAP, FALSE, FALSE, FALSE, FALSE));
	CHECK(!cz_shows(CZ_NO, FALSE, FALSE, TRUE, TRUE));
	CHECK(!cz_shows(CZ_MAP, TRUE, FALSE, TRUE, TRUE));       // a message whose scroll wasn't found: the normal view
	CHECK(cz_shows(CZ_MAP, TRUE, TRUE, FALSE, FALSE));
	CHECK(cz_shows(CZ_NO, TRUE, TRUE, FALSE, FALSE));        // a message's own screen (39), as before
	CHECK(cz_shows(CZ_WINDOW, FALSE, FALSE, FALSE, TRUE));
	CHECK(cz_shows(CZ_WINDOW, FALSE, FALSE, TRUE, FALSE));
	CHECK(!cz_shows(CZ_WINDOW, FALSE, FALSE, FALSE, FALSE));
	CHECK(cz_shows(CZ_OVER, FALSE, FALSE, TRUE, FALSE));
	CHECK(!cz_shows(CZ_OVER, FALSE, FALSE, FALSE, TRUE));    // nothing to find the panel with: it must always show
	CHECK(cz_shows(CZ_OVER, TRUE, FALSE, TRUE, FALSE));      // a menu over a message: found with it
	CHECK(cz_shows(CZ_FADE, FALSE, FALSE, TRUE, FALSE));
	CHECK(!cz_shows(CZ_FADE, FALSE, FALSE, FALSE, TRUE));    // the new season's map wasn't drawn: not the old season's
	CHECK(!cz_shows(CZ_FADE, TRUE, FALSE, TRUE, TRUE));
}

/* A menu stays up beside the window it opens: two shapes, in the same rows too, each left as drawn with the
 * zoomed-out map between them. Parchment the map's own colour leaves no hole; nothing over the map is no failure
 * (a menu not drawn yet), nor is a tooltip alone; a map that moved is. */
TEST(county_zoom_finds_every_shape_over_the_map)
{
	static BYTE ref[TW_SW * GAME_H];
	int off = g_off; BOOL tiles = g_showTiles; DWORD lut7 = g_lut[7]; Surface *back = g_back;
	static Surface sb;
	sb.pitch = 2300; g_back = &sb; g_off = 600;
	cz_buf v = { 0 };
	v.w = 2 * (600 + PANEL_X); v.h = 2 * (GAME_H - 24); v.sw = TW_SW;
	REQUIRE((v.pix = malloc((size_t)sb.pitch * (CZ_M + 24 + v.h + CZ_BELOW))) != NULL);
	memset(v.pix, 7, (size_t)sb.pitch * (CZ_M + 24 + v.h + CZ_BELOW));
	g_lut[7] = 0x123456; g_showTiles = FALSE;
	memset(ref, 3, sizeof ref); memset(g_frame8, 3, TW_SW * GAME_H);
	for (int i = 0; i < 2 * TW_SW * 2 * GAME_H; i++) g_frame2x[i] = 0xabcdef;
	REQUIRE(cz_over_find(ref, 0, TW_SW));                // nothing over it
	cz_field_over(&v, TW_SW);
	CHECK_EQ(TW_PX(60, 100), 0x123456);
	CHECK_EQ(TW_PX(600 + PANEL_X - 1, 400), 0x123456);
	CHECK_EQ(TW_PX(600 + PANEL_X, 400), 0xabcdef);       // (the side panel and the bar stay)
	CHECK_EQ(TW_PX(60, 10), 0xabcdef);

	for (int i = 0; i < 2 * TW_SW * 2 * GAME_H; i++) g_frame2x[i] = 0xabcdef;
	for (int y = 24; y < 180; y++) for (int x = 30; x < 220; x++) g_frame8[y * TW_SW + x] = 9;        // the menu, at the spare columns
	for (int y = 150; y < 460; y++) for (int x = 300 + (y & 3); x < 800; x++)                         // its window: a ragged
		g_frame8[y * TW_SW + x] = (BYTE)(x >= 400 && x < 520 && y >= 200 && y < 300 ? 3 : 9);          // edge, a patch like the map
	for (int y = 430; y < 440; y++) for (int x = 900; x < 960; x++) g_frame8[y * TW_SW + x] = 9;      // a tooltip
	memset(g_frame8, 9, TW_SW * 20);                                                                  // the top bar: not the map's
	REQUIRE(cz_over_find(ref, 0, TW_SW));
	cz_field_over(&v, TW_SW);
	CHECK_EQ(TW_PX(100, 160), 0xabcdef);                 // the menu
	CHECK_EQ(TW_PX(260, 160), 0x123456);                 // between it and the window, in a row of both
	CHECK_EQ(TW_PX(310, 160), 0xabcdef);                 // the window
	CHECK_EQ(TW_PX(300, 161), 0x123456);                 // its ragged edge
	CHECK_EQ(TW_PX(301, 161), 0xabcdef);
	CHECK_EQ(TW_PX(460, 250), 0xabcdef);                 // the patch of the map's colour: no hole
	CHECK_EQ(TW_PX(100, 300), 0x123456);                 // under the menu
	CHECK_EQ(TW_PX(930, 435), 0xabcdef);                 // the tooltip
	CHECK_EQ(TW_PX(850, 435), 0x123456);

	memset(g_frame8, 3, TW_SW * GAME_H);                 // the tooltip alone: the zoomed-out map round it
	for (int y = 430; y < 440; y++) for (int x = 900; x < 960; x++) g_frame8[y * TW_SW + x] = 9;
	REQUIRE(cz_over_find(ref, 0, TW_SW));
	CHECK_EQ(g_czOver[435 * TW_SW + 930], 1); CHECK_EQ(g_czOver[300 * TW_SW + 500], 0);

	memset(g_frame8, 3, TW_SW * GAME_H);                 // more shapes than it counts: each still kept
	for (int i = 0; i < 90; i++) g_frame8[(40 + 24 * (i / 30)) * TW_SW + 20 + 32 * (i % 30)] = 9;
	REQUIRE(cz_over_find(ref, 0, TW_SW));
	for (int i = 0; i < 90; i++) CHECK_EQ(g_czOver[(40 + 24 * (i / 30)) * TW_SW + 20 + 32 * (i % 30)], 1);

	memset(g_frame8, 5, TW_SW * GAME_H);                 // the map isn't what is behind: the normal view
	CHECK(!cz_over_find(ref, 0, TW_SW));
	free(v.pix);
	g_back = back; g_lut[7] = lut7; g_showTiles = tiles; g_off = off;
}

/* A turn's end fades the palette. The zoomed-out map's HD art is already in the map's colours and stayed bright, so
 * its own pixels, which fade, are shown there; in the map's palette the HD art, as before. */
TEST(county_zoom_fades_with_the_palette)
{
	PALETTEENTRY pal[256] = { { 0 } };
	BYTE keep[768];
	memcpy(keep, g_tilePal, sizeof keep);
	for (int i = 0; i < 768; i++) g_tilePal[i] = (BYTE)(20 + i % 40);
	for (int i = 0; i < 256; i++) {
		pal[i].peRed = (BYTE)(g_tilePal[i * 3] << 2); pal[i].peGreen = (BYTE)(g_tilePal[i * 3 + 1] << 2); pal[i].peBlue = (BYTE)(g_tilePal[i * 3 + 2] << 2);
	}
	CHECK(cz_map_pal(pal));
	for (int i = 0; i < 10; i++) pal[i].peRed = pal[255 - i].peRed = 0;         // Windows' own colours at both ends
	for (int i = 100; i < 120; i++) pal[i].peBlue ^= 0x40;                      // a few the game changes
	CHECK(cz_map_pal(pal));
	for (int i = 10; i < 246; i++) {                                            // the fade's first steps already
		pal[i].peRed = pal[i].peRed * 9 / 10; pal[i].peGreen = pal[i].peGreen * 9 / 10; pal[i].peBlue = pal[i].peBlue * 9 / 10;
	}
	CHECK(!cz_map_pal(pal));
	memcpy(g_tilePal, keep, sizeof keep);

	BOOL tiles = g_showTiles; DWORD lut7 = g_lut[7]; Surface *back = g_back;
	static Surface sb; static DWORD hd[4 * 4];
	sb.pitch = 2300; g_back = &sb;
	cz_buf v = { 0 };
	v.w = v.h = 4;
	REQUIRE((v.pix = malloc((size_t)sb.pitch * (CZ_M + 24 + 8))) != NULL);
	memset(v.pix, 7, (size_t)sb.pitch * (CZ_M + 24 + 8));
	for (int i = 0; i < 16; i++) hd[i] = 0x1aa5500;
	v.hd = hd; g_lut[7] = 0x010203; g_showTiles = TRUE;
	cz_span(&v, TW_SW, 48, 0, 4);
	CHECK_EQ(g_frame2x[48 * 2 * TW_SW], 0xaa5500);
	g_czHdPal = FALSE;
	cz_span(&v, TW_SW, 48, 0, 4);
	CHECK_EQ(g_frame2x[48 * 2 * TW_SW], 0x010203);
	g_czHdPal = TRUE;
	free(v.pix);
	g_back = back; g_lut[7] = lut7; g_showTiles = tiles;
}

/* The reference (the map before anything is drawn over it) goes to the presenter with its own frame, not before;
 * a redraw without a zoomed-out picture, and a battle, leave none. */
static void __cdecl t_cz_battle_stub(int col, int row) { (void)col; (void)row; }
TEST(county_zoom_reference_goes_with_its_frame)
{
	Surface *back = g_back;
	static Surface sb; static BYTE bits[1900 * GAME_H];
	t_county_map();
	sb.pitch = sb.w = 1900; sb.h = GAME_H; sb.bits = bits; g_back = &sb;
	int sx = g_off - g_extra, sw = GAME_W + g_extra;
	g_czRefNew = FALSE; g_czRefPub->sw = g_czRefPend->sw = 0; g_czPendNew = FALSE;
	memset(bits, 4, sizeof bits);
	cz_ref_save(TRUE);                                   // not zoomed out: nothing kept
	CHECK(!g_czRefNew);
	InterlockedExchange(&g_czOut, 1);
	bits[100 * 1900 + sx] = 6; bits[100 * 1900 + sx + sw - 1] = 8;
	cz_ref_save(TRUE);
	CHECK(g_czRefNew); CHECK_EQ(g_czRefPub->sw, 0);
	memset(bits, 9, sizeof bits);                        // a panel drawn over it before the copy
	cz_publish(0, 24);                                   // only the top bar was copied
	CHECK_EQ(g_czRefPub->sw, 0);
	cz_publish(0, GAME_H);
	CHECK(!g_czRefNew);
	CHECK_EQ(g_czRefPub->sw, sw); CHECK_EQ(g_czRefPub->sx, sx); CHECK_EQ(g_czRefPub->gen, g_czGen);
	CHECK_EQ(g_czRefPub->pix[100 * sw], 6); CHECK_EQ(g_czRefPub->pix[100 * sw + sw - 1], 8); CHECK_EQ(g_czRefPub->pix[101 * sw], 4);
	cz_publish(0, GAME_H);                               // copied again (a panel stays up): the same one
	CHECK_EQ(g_czRefPub->sw, sw);
	cz_ref_save(FALSE);
	cz_publish(0, GAME_H);
	CHECK_EQ(g_czRefPub->sw, 0);

	cz_ref_save(TRUE); cz_publish(0, GAME_H);
	REQUIRE(g_czRefPub->sw == sw);
	battle_draw_t keepDraw = o_battle_draw;
	g_back = NULL; o_battle_draw = t_cz_battle_stub;     // (no frame to clear)
	h_battle_draw(0, 0);
	o_battle_draw = keepDraw;
	cz_publish(0, GAME_H);
	CHECK_EQ(g_czRefPub->sw, 0);
	g_czRefNew = FALSE;
	g_back = back;
	t_county_map_end();
}

/* The zoomed-out map is drawn on every screen that keeps it. A turn's end redraws the new season once, on screen 36:
 * drawn even straight after the last draw of the same view (that one is the old season's); with the game's sound
 * lock taken all along, it says that it isn't drawn. Never on a painting's screen. */
static int t_czRedraws;
static void __cdecl t_cz_redraw_stub(void) { t_czRedraws++; }
TEST(county_zoom_draws_the_new_season_at_once)
{
	Surface *back = g_back; BOOL tiles = g_hdTiles, check = g_czCheckAll;
	void *keepRedraw = *(void **)&o_redraw_map;
	static Surface sb; static BYTE bits[2048 * GAME_H];
	t_county_map();
	sb.pitch = sb.w = 2048; sb.h = GAME_H; sb.bits = bits; sb.org = 960; g_back = &sb;
	g_hdTiles = FALSE; g_czCheckAll = FALSE;
	*(void **)&o_redraw_map = (void *)t_cz_redraw_stub; t_czRedraws = 0;
	MAP_STEP = 60; *(int *)0x0053f65c = 15; MAP_FIRST_COL = 20; *(int *)0x005651b8 = 30; MAP_FIRST_X = 0; *(int *)0x00553244 = 24;
	volatile LONG *lock = (volatile LONG *)0x004d4764;
	*lock = 0;
	InterlockedExchange(&g_czOut, 1); InterlockedIncrement(&g_czGen);
	REQUIRE(cz_draw());
	CHECK_EQ(t_czRedraws, 1);
	CHECK_EQ(*lock, 0);
	*(BYTE *)0x004eac50 = 36;
	CHECK(cz_draw());                                    // the new season, however soon
	CHECK_EQ(t_czRedraws, 2);
	*(BYTE *)0x004eac50 = 29;                            // siege preparations
	CHECK(cz_draw());
	CHECK_EQ(t_czRedraws, 3);
	*(BYTE *)0x004eac50 = 8;                             // the merchant's painting
	CHECK(!cz_draw());
	CHECK_EQ(t_czRedraws, 3);
	*lock = 1;                                           // the game's sound streams hold it throughout
	*(BYTE *)0x004eac50 = 36;
	CHECK(!cz_draw());
	CHECK_EQ(t_czRedraws, 3);
	*(BYTE *)0x004eac50 = 29;                            // the same view and screen as the last draw: that one stays
	CHECK(cz_draw());
	CHECK_EQ(t_czRedraws, 3);
	*lock = 0;
	*(void **)&o_redraw_map = keepRedraw;
	g_hdTiles = tiles; g_czCheckAll = check; g_back = back; g_czPendNew = FALSE;
	*(BYTE *)0x004eac50 = 0;
	t_county_map_end();
}

/* The zoom stays on under the menus and panels, which are left where the game drew them: the real mouse must reach
 * them there. The game's point is the same with the zoom showing as without; the zoomed-out map's own point is only
 * kept beside it, over the map's field, for the cell under the mouse (cz_pick). Remote clicks don't come this way. */
TEST(county_zoom_real_mouse_reaches_menus_and_panels)
{
	HWND hwnd = g_hwnd; int showW = g_showW, showX = g_showX; BOOL integer = g_integerScale; LONG shift = g_winShift;
	t_county_map();
	g_hwnd = NULL; g_showW = GAME_W + g_extra; g_showX = g_off - g_extra; g_integerScale = FALSE;
	InterlockedExchange(&g_winShift, 0);     // (nothing is moved on these screens: present)
	InterlockedExchange(&g_czOut, 1);
	RECT v;
	view_rect(&v);
	static const BYTE screens[] = { 50, 53, 54, 57, 66, 67, 33, 30, 37, 49, 9, 18, 19, 29 };
	int field = 0, outside = 0;
	for (int i = 0; i < (int)sizeof screens; i++) {
		*(BYTE *)0x004eac50 = screens[i];
		for (int cy = v.top + 1; cy < v.bottom; cy += 7) for (int cx = v.left + 1; cx < v.right; cx += 7) {
			int nx = cx, ny = cy, zx = cx, zy = cy;
			g_czShowing = 0;
			client_to_game(&nx, &ny);
			CHECK(!g_czMouse.on);
			g_czShowing = 1;
			client_to_game(&zx, &zy);
			CHECK_EQ(zx, nx); CHECK_EQ(zy, ny);
			if (g_czMouse.on) { field++; CHECK_EQ(g_czMouse.gx, zx); CHECK_EQ(g_czMouse.gy, zy); }
			else { outside++; CHECK(zy <= 24 || zx >= PANEL_X - 1); }   // the top bar and the side panel
		}
	}
	CHECK(field > 1000); CHECK(outside > 1000);
	g_czMouse.on = FALSE;
	InterlockedExchange(&g_winShift, shift);
	*(BYTE *)0x004eac50 = 0;
	t_county_map_end();
	g_hwnd = hwnd; g_showW = showW; g_showX = showX; g_integerScale = integer;
}
// The game's own "Full screen" option (Options scroll, saved in lords2.inf at 0x53f228): off, the game took its
// windowed DirectDraw path, which the patch never drew (a black window). The patch does the windowing
// ([Display] Fullscreen), so the game always takes its full-screen path.
TEST(screen_mode_game_takes_its_full_screen_path_with_its_option_off)
{
	BOOL emu = g_emulate;
	g_emulate = TRUE;
	*(int *)0x0053f228 = 0;   // lords2.inf: Full screen off
	void *dd = NULL;
	REQUIRE(hd_DirectDrawCreate(NULL, &dd, NULL) == DD_OK);
	CHECK_EQ(*(int *)0x0053f228, 1);
	dd_release(dd);
	g_emulate = emu;
}

static int t_gameToggleCalls;
static void t_game_toggle(void) { t_gameToggleCalls++; }
TEST(screen_mode_game_option_switches_the_patch_window)
{
	BOOL full = g_fullscreen;
	void (*keep)(void) = o_full_screen_option;
	o_full_screen_option = t_game_toggle;
	t_gameToggleCalls = 0;
	*(int *)0x0053f228 = 1;
	*(int *)0x0057c8fc = 0;       // the county map, not a battle
	*(BYTE *)0x004eac50 = 0x43;   // the Options scroll
	*(int *)0x0057d340 = 0;
	g_fullscreen = TRUE;
	h_full_screen_option();
	CHECK(!g_fullscreen);
	CHECK_EQ(GetPrivateProfileIntA("Display", "Fullscreen", -1, g_iniPath), 0);
	CHECK_EQ(*(int *)0x0053f228, 1);       // the game stays on its full-screen path
	CHECK_EQ(t_gameToggleCalls, 0);        // (the game's own switch would take the windowed path)
	CHECK_EQ(*(BYTE *)0x004eac50, 0);      // back to the map and redrawn, as the game's switch does
	CHECK_EQ(*(int *)0x0057d340, 2);
	*(int *)0x0057c8fc = 2;                // in a battle: back to the battle
	h_full_screen_option();
	CHECK(g_fullscreen);
	CHECK_EQ(GetPrivateProfileIntA("Display", "Fullscreen", -1, g_iniPath), 1);
	CHECK_EQ(*(BYTE *)0x004eac50, 0x29);
	*(int *)0x0057c8fc = 0;
	o_full_screen_option = keep;
	g_fullscreen = full;
}

static int t_flagWhileDrawn;
static void t_options_scroll(void) { t_flagWhileDrawn = *(int *)0x0053f228; }
TEST(screen_mode_options_scroll_shows_the_patch_window_mode)
{
	BOOL full = g_fullscreen;
	void (*keep)(void) = o_options_scroll;
	o_options_scroll = t_options_scroll;
	*(int *)0x0053f228 = 1;
	g_fullscreen = FALSE;
	h_options_scroll();
	CHECK_EQ(t_flagWhileDrawn, 2);   // "Full screen: OFF", without the windowed path's "(F5 key re-sizes window to 640x480)"
	CHECK_EQ(*(int *)0x0053f228, 1);
	g_fullscreen = TRUE;
	h_options_scroll();
	CHECK_EQ(t_flagWhileDrawn, 1);   // "Full screen: ON"
	CHECK_EQ(*(int *)0x0053f228, 1);
	o_options_scroll = keep;
	g_fullscreen = full;
}

// With one of the player's armies selected (county screen 16) the game sends every left click to the march along
// the route it shows, even one on the menu bar or the side panel. Such a click now lets the army go first, as the
// game's right-click does, and reaches the game as with nothing selected.
TEST(army_selected_click_on_menu_bar_or_side_panel_lets_it_go)
{
	int mode = *(int *)0x0052af94, battle = *(int *)0x0057c8fc;
	*(int *)0x0052af94 = 3; *(int *)0x0057c8fc = 0;
	static const int off[][2] = { { -181, 12 }, { 300, 5 }, { 400, 23 }, { PANEL_X, 300 }, { 557, 469 }, { 551, 30 } };
	for (int i = 0; i < 6; i++) {
		*(BYTE *)0x004eac50 = 0x10; *(int *)0x0057d340 = 0;
		CHECK(army_click_off_field(off[i][0], off[i][1]));
		CHECK_EQ(*(BYTE *)0x004eac50, 0);
		CHECK_EQ(*(int *)0x0057d340, 2);
	}
	static const int field[][2] = { { -150, 420 }, { 200, 24 }, { PANEL_X - 1, 300 }, { 0, 470 } };
	for (int i = 0; i < 4; i++) {   // on the map the click is the game's march, as before
		*(BYTE *)0x004eac50 = 0x10; *(int *)0x0057d340 = 0;
		CHECK(!army_click_off_field(field[i][0], field[i][1]));
		CHECK_EQ(*(BYTE *)0x004eac50, 0x10);
		CHECK_EQ(*(int *)0x0057d340, 0);
	}
	*(BYTE *)0x004eac50 = 0;      // nothing selected: nothing changes
	CHECK(!army_click_off_field(-181, 12));
	*(BYTE *)0x004eac50 = 0x32;   // an open drop-down
	CHECK(!army_click_off_field(-181, 12));
	CHECK_EQ(*(BYTE *)0x004eac50, 0x32);
	*(BYTE *)0x004eac50 = 0x10; *(int *)0x0057c8fc = 1;   // (a battle: never screen 16, but not ours either)
	CHECK(!army_click_off_field(-181, 12));
	*(int *)0x0057c8fc = 0;
	// the test driver's click (remote 2) takes the same way and still reaches the game
	WNDPROC proc = g_gameProc; BOOL remote = g_remote;
	g_gameProc = t_record_proc; g_remote = TRUE; g_remoteMods = 0; t_recN = 0;
	*(BYTE *)0x004eac50 = 0x10; *(int *)0x0057d340 = 0;
	remote_message(NULL, WM_REMOTE + 2, 0, MAKELPARAM((WORD)(short)-181, 12));
	CHECK_EQ(*(BYTE *)0x004eac50, 0);
	CHECK_EQ(t_recN, 1);
	CHECK_EQ(t_recMsg[0], WM_LBUTTONDOWN);
	remote_message(NULL, WM_REMOTE + 3, 0, MAKELPARAM((WORD)(short)-181, 12));
	g_gameProc = proc; g_remote = remote;
	*(BYTE *)0x004eac50 = 0; *(int *)0x0052af94 = mode; *(int *)0x0057c8fc = battle;
}
