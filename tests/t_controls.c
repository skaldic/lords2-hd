/* t_controls.c - the battle's selection and the unit cards (troop_cards.h): the army bar's double click, splitting a unit,
 * the cards' orders, numbers and places. Our own code. Included by tests.c. */

#define BC_SIDE 1                     // you: player 1 (DAT_0057c8cc), your bit in a figure's +0x0a
#define BC_BIT  0x02
static void t_bc_battle(void)         // a single player battle on the field
{
	g_fixMopUp = g_fixGroupMove = FALSE;
	*(int *)0x0057c8cc = BC_SIDE;
	((BYTE *)0x0057bfee)[BC_SIDE * 0x160] = BC_BIT;
	*(int *)0x0057c8fc = 0; bc_sync();   // (on the map first)
	*(int *)0x0057c8fc = 2;              // the battle
	*(BYTE *)0x004eac50 = 41; *(int *)0x0052af94 = 3;
	bc_sync();
}
static int t_gmLeft;   // the left button's messages the game got
static LRESULT CALLBACK t_gm_proc(HWND h, UINT m, WPARAM w, LPARAM l)
{
	(void)h; (void)w;
	BYTE *held = (BYTE *)0x004eabc2, *dbl = (BYTE *)0x004eada1;
	if (m == WM_LBUTTONDOWN || m == WM_LBUTTONUP || m == WM_LBUTTONDBLCLK) t_gmLeft++;
	switch (m) {
	case WM_MOUSEMOVE: *(short *)0x004eabbe = (short)LOWORD(l); *(short *)0x004eabc0 = (short)HIWORD(l); break;
	case WM_LBUTTONDOWN: *held |= 1; break;
	case WM_LBUTTONUP: *held &= ~1; break;
	case WM_LBUTTONDBLCLK: *dbl |= 1; break;
	case WM_RBUTTONDOWN: *held |= 2; break;
	case WM_RBUTTONUP: *held &= ~2; break;
	}
	return 0;
}
/* #33: a double click on an army bar card, the mouse kept still. Its second press comes as WM_LBUTTONDBLCLK, which the
 * bar didn't take: it went to the game, and the view never jumped to the group. Now it is the bar's second click. (Player 0, so the selection itself, the game's code, isn't run here: the bar's double click is
 * seen in its click memory, g_abClickGroup, which a double click clears.) */
TEST(controls_double_click_on_an_army_bar_card_is_the_bars)
{
	WNDPROC proc = g_gameProc;
	HWND keepHwnd = g_hwnd; int keepShow = g_showW, keepExtra = g_extra, keepScale = g_scale; BOOL keepInt = g_integerScale;
	int keepBar = g_abBar; BOOL keepReport = g_abReport, keepRemote = g_remote;
	g_remote = FALSE;                              // (an earlier test may leave it on: the window then drops the mouse)
	BYTE keys[256];
	GetKeyboardState(keys);
	g_gameProc = t_gm_proc;
	g_hwnd = NULL; g_showW = GAME_W; g_extra = 0; g_scale = SCALE_SMOOTH; g_integerScale = FALSE;
	g_abBar = 1; g_abReport = FALSE;
	ab_view v;
	memset(&v, 0, sizeof v);
	v.bar = 1; v.n = 1;
	v.c[0].group = 5; v.c[0].groups = 1; v.c[0].first = 1;
	ab_publish(&v);
	RECT r;
	ab_layout(2 * PANEL_X, 1, 0, &r);              // the card in the picture (twice the game's size), and in the window
	int cx = (r.left + r.right) / 4, cy = (r.top + r.bottom) / 4;
	{
		t_bc_battle();
		keys[VK_SHIFT] = keys[VK_CONTROL] = 0; SetKeyboardState(keys);
		*(int *)0x0057c8cc = 0;                      // (no player: ab_select stops before the game's code)
		*(BYTE *)0x004eada1 = 0; *(BYTE *)0x004eabc2 = 0;
		g_abClickGroup = -1; g_abEatUp = FALSE; t_gmLeft = 0;
		window_proc(NULL, WM_MOUSEMOVE, 0, MAKELPARAM(cx, cy));
		window_proc(NULL, WM_LBUTTONDOWN, 0, MAKELPARAM(cx, cy));
		window_proc(NULL, WM_LBUTTONUP, 0, MAKELPARAM(cx, cy));
		CHECK_EQ(g_abClickGroup, 5);                // the first click: the bar's
		window_proc(NULL, WM_LBUTTONDBLCLK, 0, MAKELPARAM(cx, cy));
		CHECK_EQ(g_abClickGroup, -1);               // the second: the bar's double click
		window_proc(NULL, WM_LBUTTONUP, 0, MAKELPARAM(cx, cy));
		CHECK_EQ(t_gmLeft, 0);                      // the game got none of the four
		CHECK_EQ(*(BYTE *)0x004eada1, 0);
		/* off the cards, a double click is still the game's own */
		{
			window_proc(NULL, WM_LBUTTONDBLCLK, 0, MAKELPARAM(100, 100));
			CHECK_EQ(t_gmLeft, 1); CHECK_EQ(*(BYTE *)0x004eada1, 1);
			window_proc(NULL, WM_LBUTTONUP, 0, MAKELPARAM(100, 100));
		}
	}
	memset(&v, 0, sizeof v); ab_publish(&v);
	g_abBar = keepBar; g_abReport = keepReport; g_remote = keepRemote;
	g_hwnd = keepHwnd; g_showW = keepShow; g_extra = keepExtra; g_scale = keepScale; g_integerScale = keepInt;
	SetKeyboardState(keys);
	g_gameProc = proc;
}

/* The game's FUN_00478987: the selected figures become a new group (the first free number from 20 up). */
static int t_tcSelects;
static void __cdecl t_tc_select(unsigned p)
{
	int g = 0, n = 0, all = 0, to = 20;
	BOOL one = TRUE;
	t_tcSelects++;
	for (int i = 1; i < 0x51; i++) if (FIG(i)[0x2c] == p && FIG(i)[0x09] == p) { if (g && g != FIG_S(i, 0x178)) one = FALSE; g = FIG_S(i, 0x178); n++; }
	for (int i = 1; i < 0x51; i++) if (FIG(i)[0x2c] && FIG_S(i, 0x178) == g) all++;
	if (!n || (one && n == all)) return;
	for (int i = 1; i < 0x51; i++) if (FIG(i)[0x2c] && FIG_S(i, 0x178) >= to) to = FIG_S(i, 0x178) + 1;
	for (int i = 1; i < 0x51; i++) if (FIG(i)[0x2c] == p && FIG(i)[0x09] == p) FIG_S(i, 0x178) = (short)to;
}
static void __cdecl t_tc_sound(int k) { (void)k; }
static void t_tc_pick(int from, int to)   // figures from..to selected, no other
{
	for (int i = 1; i < 0x51; i++) {
		BOOL in = i >= from && i <= to;
		FIG(i)[0x09] = in ? BC_SIDE : 0; FIG(i)[0x0a] = in ? BC_BIT : 0;
	}
}
static void t_tc_key(int key, int from, int to)
{
	BYTE *s = BC_STORED(key - 1);
	memset(s, 0, 0x18);
	for (int i = from; i <= to; i++) s[(i - 1) >> 3] |= (BYTE)(1 << ((i - 1) & 7));
	s[0x0a] = 1;
}
/* Your units 5 (figures 1-4 in a row) and 6 (5-6), the enemy's 7 (figure 7); keys 1 and 2 as the game stores them. */
static void t_tc_army(void)
{
	t_bc_battle();
	for (int i = 1; i < 0x51; i++) FIG(i)[0x2c] = 0;
	for (int i = 1; i <= 4; i++) t_unit(i, BC_SIDE, 9 + i, 10, 5);
	t_unit(5, BC_SIDE, 20, 10, 6); t_unit(6, BC_SIDE, 21, 10, 6);
	t_unit(7, 2, 40, 30, 7);
	for (int i = 5; i <= 6; i++) FIG(i)[0x12] = 5;
	for (int i = 1; i <= 7; i++) FIG_S(i, 0x1a0) = 20;
	for (int g = 5; g <= 7; g++) GRP_B(g, 2) = 1;
	for (int k = 1; k <= 9; k++) BC_STORED(k - 1)[0x0a] = 0;
	t_tc_key(1, 1, 4); t_tc_key(2, 5, 6);
	tc_new_battle(); tc_homes(); ord_reset();
	gp_select = t_tc_select; gp_sound = t_tc_sound; t_tcSelects = 0;
	g_holdOn = FALSE; g_ordOn = TRUE; o_order = t_order_stub;
}
static void t_tc_end(void)
{
	gp_select = (void *)0x00478987; gp_sound = (void *)0x00499cb1;
	for (int k = 0; k < 9; k++) memset(BC_STORED(k), 0, 0x18);
	ord_reset(); tc_new_battle(); *(int *)0x0057c8fc = 0; bc_sync();
}

TEST(cards_units_made_one_split_into_what_they_were)
{
	order_t keep = o_order; BOOL on = g_ordOn, hold = g_holdOn;
	t_tc_army();
	t_tc_pick(1, 6); gp_select(BC_SIDE);              // both selected: the game makes them one
	int one = FIG_S(1, 0x178);
	tc_numbers();                                     // one unit, one number: I selects them all, II is free
	CHECK_EQ(BC_STORED(0)[0], 0x3f); CHECK(!BC_STORED(1)[0x0a]);
	CHECK_EQ(FIG_S(6, 0x178), one); CHECK(one != 5);
	CHECK(tc_state() & TC_CAN_SPLIT);
	g_ord[one].hold = 1; GRP_B(one, 0x2a) = 1;        // (told to hold and to hunt: both parts still are)
	CHECK_EQ(tc_split(), 1);
	int a = FIG_S(1, 0x178), b = FIG_S(5, 0x178);
	CHECK(a != b);
	for (int i = 1; i <= 4; i++) CHECK_EQ(FIG_S(i, 0x178), a);
	CHECK_EQ(FIG_S(6, 0x178), b);
	CHECK(g_ord[a].hold && g_ord[b].hold); CHECK(GRP_B(b, 0x2a));
	for (int i = 1; i <= 4; i++) CHECK_EQ(FIG(i)[0x09], BC_SIDE);   // the first stays selected, so nothing joins them again
	CHECK(!FIG(5)[0x09]); CHECK(!FIG(6)[0x09]);
	tc_numbers();
	CHECK_EQ(BC_STORED(0)[0], 0x0f); CHECK_EQ(BC_STORED(1)[0], 0x30);   // keys 1 and 2 are theirs as before
	CHECK(!BC_STORED(2)[0x0a]);
	t_tc_end(); o_order = keep; g_ordOn = on; g_holdOn = hold;
}
TEST(cards_a_single_unit_splits_in_halves_with_a_new_number)
{
	order_t keep = o_order; BOOL on = g_ordOn, hold = g_holdOn;
	t_tc_army();
	t_tc_pick(1, 4);
	CHECK_EQ(tc_split(), 1);
	CHECK_EQ(FIG_S(1, 0x178), 5); CHECK_EQ(FIG_S(2, 0x178), 5);      // along the row they stand in
	CHECK(FIG_S(3, 0x178) != 5); CHECK_EQ(FIG_S(3, 0x178), FIG_S(4, 0x178));
	tc_numbers();
	CHECK_EQ(BC_STORED(0)[0], 0x03);                                  // key 1 the half that stays, 3 (the first free) the other
	CHECK(BC_STORED(2)[0x0a]); CHECK_EQ(BC_STORED(2)[0], 0x0c);
	t_tc_pick(1, 1); FIG_S(1, 0x178) = 30;                            // one figure alone: nothing to split
	CHECK_EQ(tc_split(), 0); CHECK(!(tc_state() & TC_CAN_SPLIT));
	t_tc_pick(0, 0); FIG(0)[0x09] = 0;                                // nothing selected: no icons
	CHECK_EQ(tc_state(), 0);
	t_tc_end(); o_order = keep; g_ordOn = on; g_holdOn = hold;
}
TEST(cards_split_in_multiplayer_goes_out_as_an_order_for_those_men)
{
	order_t keep = o_order; BOOL on = g_ordOn, hold = g_holdOn;
	t_tc_army();
	FIG_S(5, 0x178) = FIG_S(6, 0x178) = 5;            // made one by an earlier order
	t_tc_pick(1, 6);
	MP_SESSION = 1; g_rulesGet = t_rules_get; t_rulesHave = 1; t_rulesV = 1u << RU_ORDERS;
	mp_order_clear(); t_tcSelects = 0; t_nsent = 0; t_refuse = 0;
	void (__cdecl *mask)(unsigned) = gp_mask;
	gp_mask = (void (__cdecl *)(unsigned))t_tc_sound;
	CHECK_EQ(tc_split(), 1);
	CHECK_EQ(t_tcSelects, 0);                         // nothing changes on this PC before the order comes
	for (int i = 1; i <= 6; i++) CHECK_EQ(FIG_S(i, 0x178), 5);
	CHECK_EQ(mp_order_pending(), 1); CHECK_EQ(mp_order_drain(t_send), 1);
	CHECK(t_sent[0].some); CHECK_EQ(t_sent[0].mask[0], 0x30); CHECK_EQ(t_sent[0].group, 5);
	CHECK_EQ(t_sent[0].facing & 0xf0, ORD_SPLIT);
	gp_mask = mask; mp_order_clear(); MP_SESSION = 0; g_rulesGet = NULL;
	t_tc_end(); o_order = keep; g_ordOn = on; g_holdOn = hold;
}
// troopcards.bin: a file cut short, or with sizes or places that don't fit it, is refused whole (the text bar then)
TEST(cards_a_broken_picture_file_is_refused)
{
	enum { HEAD = 8 + 8 * TCF_N, SIZE = HEAD + TCF_N * 4 * 4 };   // every picture 2 x 2
	static BYTE d[SIZE];
	tc_pic out[TCF_N];
	memcpy(d, "L2TC", 4); *(int *)(d + 4) = TCF_N;
	for (int i = 0; i < TCF_N; i++) {
		BYTE *e = d + 8 + 8 * i;
		*(WORD *)e = 2; *(WORD *)(e + 2) = 2; *(int *)(e + 4) = HEAD + i * 16;
	}
	CHECK(tc_parse(d, SIZE, out));
	CHECK_EQ(out[TCF_N - 1].w, 2); CHECK(out[TCF_N - 1].px == (const DWORD *)(d + SIZE - 16));
	CHECK(!tc_parse(NULL, SIZE, out)); CHECK(!tc_parse(d, 0, out)); CHECK(!tc_parse(d, HEAD - 1, out));
	CHECK(!tc_parse(d, SIZE - 1, out));                       // the last picture is cut short
	BYTE *e = d + 8 + 8 * (TCF_N - 1);
	int at = *(int *)(e + 4);
	static const int kBad[] = { -1, 0, HEAD - 4, SIZE, SIZE + 1, 0x7fffffff, (int)0x80000000 };
	for (int k = 0; k < (int)(sizeof kBad / sizeof *kBad); k++) { *(int *)(e + 4) = kBad[k]; CHECK(!tc_parse(d, SIZE, out)); }
	*(int *)(e + 4) = at;
	static const WORD kSize[][2] = { { 0, 2 }, { 2, 0 }, { 3, 2 }, { 2049, 1 }, { 2048, 2048 }, { 0xffff, 0xffff }, { 0x8000, 0x8000 } };
	for (int k = 0; k < (int)(sizeof kSize / sizeof *kSize); k++) { *(WORD *)e = kSize[k][0]; *(WORD *)(e + 2) = kSize[k][1]; CHECK(!tc_parse(d, SIZE, out)); }
	*(WORD *)e = 2; *(WORD *)(e + 2) = 2; CHECK(tc_parse(d, SIZE, out));
	*(int *)(d + 4) = TCF_N - 1; CHECK(!tc_parse(d, SIZE, out));
	*(int *)(d + 4) = TCF_N; d[0] = 'X'; CHECK(!tc_parse(d, SIZE, out));
}
TEST(cards_mop_up_only_the_selected_units)
{
	order_t keep = o_order; BOOL on = g_ordOn, hold = g_holdOn;
	t_tc_army();
	GRP_B(5, 0x2a) = GRP_B(6, 0x2a) = 0;
	CHECK(order_mop_up(6));
	CHECK(GRP_B(6, 0x2a)); CHECK(!GRP_B(5, 0x2a));
	t_tc_pick(5, 6); CHECK(tc_state() & TC_ON_MOP); CHECK(tc_state() & TC_MEN);
	t_tc_pick(1, 4); CHECK(!(tc_state() & TC_ON_MOP));
	CHECK(order_stop(6)); CHECK(!GRP_B(6, 0x2a));
	for (int i = 1; i <= 4; i++) FIG(i)[0x12] = 7;    // catapults: none of the soldiers' orders
	CHECK(!(tc_state() & TC_MEN));
	t_tc_end(); o_order = keep; g_ordOn = on; g_holdOn = hold;
}
static LONG t_tcReadyWas; static int t_tcBarWas;
static void t_tc_cards_on(BOOL on)
{
	if (on) { t_tcReadyWas = g_tcReady; t_tcBarWas = g_abBar; g_tcReady = 1; g_abBar = 2; }
	else { g_tcReady = t_tcReadyWas; g_abBar = t_tcBarWas; }
}
TEST(cards_every_unit_has_one_number_whose_key_selects_it)
{
	order_t keep = o_order; BOOL on = g_ordOn, hold = g_holdOn;
	t_tc_army();
	static ab_fig f[81]; ab_card c[AB_MAX];
	t_tc_cards_on(TRUE);
	#define T_CARDS() (tc_numbers(), ab_take(f, BC_SIDE), ab_cards(NULL, f, BC_SIDE, c, AB_MAX))
	REQUIRE(T_CARDS() == 2);
	CHECK(!strcmp(tc_roman(c[0].key), "I")); CHECK(!strcmp(tc_roman(c[1].key), "II"));
	t_tc_key(3, 1, 6);                                // Ctrl+3 on both before an order makes them one: each keeps its own
	REQUIRE(T_CARDS() == 2);
	CHECK_EQ(c[0].key, 1); CHECK_EQ(c[1].key, 2); CHECK_EQ(BC_STORED(2)[0], 0x3f);
	BC_STORED(2)[0x0a] = 0;
	T_CARDS();
	t_tc_key(5, 5, 6);                                // Ctrl+5 on the second: V now, II is free
	REQUIRE(T_CARDS() == 2); CHECK_EQ(c[1].key, 5); CHECK(!BC_STORED(1)[0x0a]);
	t_tc_key(1, 5, 6);                                // Ctrl+1 on it: I, and the first unit gets the lowest free
	REQUIRE(T_CARDS() == 2); CHECK_EQ(c[0].key, 1); CHECK_EQ(c[0].group, 6); CHECK_EQ(c[1].key, 2); CHECK_EQ(BC_STORED(1)[0], 0x0f); CHECK(!BC_STORED(4)[0x0a]);
	FIG(1)[0x2c] = 0;                                 // a man falls: the numbers stay
	REQUIRE(T_CARDS() == 2); CHECK_EQ(c[0].key, 1); CHECK_EQ(c[0].group, 6); CHECK_EQ(c[1].key, 2);
	for (int i = 1; i <= 12; i++) t_unit(i, BC_SIDE, i, 10, 20 + i);
	for (int k = 0; k < 9; k++) BC_STORED(k)[0x0a] = 0;
	REQUIRE(T_CARDS() == 12);                         // twelve units: nine numbers, three without
	for (int k = 0; k < 12; k++) CHECK_EQ(c[k].key, k < 9 ? k + 1 : 0);
	CHECK(!strcmp(tc_roman(9), "IX")); CHECK(!tc_roman(0)[0]);
	#undef T_CARDS
	t_tc_cards_on(FALSE);
	t_tc_end(); o_order = keep; g_ordOn = on; g_holdOn = hold;
}
TEST(cards_fit_and_take_clicks_on_the_man_only)
{
	RECT r, z;
	CHECK_EQ(tc_layout(960, 4, 0, &r), 4); CHECK_EQ(r.right - r.left, TC_W);
	tc_layout(960, 4, 3, &z); CHECK(abs(r.left + z.right - 960) <= 1);   // in the middle
	int n = tc_layout(960, 40, 0, &r); CHECK(n > 8 && n < 40);        // too many: as many as fit
	tc_layout(960, 40, n - 1, &z); CHECK(r.left >= 0 && z.right <= 960);
	static DWORD man[88 * 100], strip[88 * 25];                       // the man fills the picture's left half
	tc_pic was[TCF_N];
	memcpy(was, g_tcPic, sizeof was);
	for (int y = 0; y < 100; y++) for (int x = 0; x < 88; x++) man[y * 88 + x] = x < 44 ? 0xff808080 : 0;
	for (int i = 0; i < TCF_N; i++) g_tcPic[i] = i == TCF_STRIP ? (tc_pic){ 88, 25, strip } : (tc_pic){ 88, 100, man };
	ab_view v; memset(&v, 0, sizeof v);
	v.n = 2; v.bar = 2; v.ord = TC_SHOWN;
	tc_layout(960, 2, 1, &r);
	CHECK_EQ(tc_hit(&v, 960, r.left + 40, r.top + 5), 1);
	CHECK_EQ(tc_hit(&v, 960, r.left + 10, r.top - 50), 1);
	CHECK_EQ(tc_hit(&v, 960, r.left + 70, r.top - 50), -1);          // beside him: the battlefield
	tc_icon_rect(960, 2, TC_SPLIT, &z);
	CHECK_EQ(tc_hit(&v, 960, (z.left + z.right) / 2, (z.top + z.bottom) / 2), 100 + TC_SPLIT);
	CHECK_EQ(tc_hit(&v, 960, z.left - 3, (z.top + z.bottom) / 2), TC_BETWEEN);   // a near miss sends no one marching
	CHECK_EQ(tc_hit(&v, 960, r.left - 2, r.top + 5), TC_BETWEEN);
	v.ord = 0; CHECK_EQ(tc_hit(&v, 960, (z.left + z.right) / 2, (z.top + z.bottom) / 2), -1);
	memcpy(g_tcPic, was, sizeof was);
	tc_pic out[TCF_N]; BYTE bad[8 + 8 * TCF_N] = "L2TC";             // a broken file isn't used
	*(int *)(bad + 4) = TCF_N; CHECK(!tc_parse(bad, sizeof bad, out)); CHECK(!tc_parse(NULL, 0, out));
}
