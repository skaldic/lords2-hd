/* t_controls.c - battle controls ([Game] BattleControls): Classic or Modern, taken as a battle starts, and Modern's
 * input mapping (whole groups, Shift, right-click orders kept in place, Esc, control groups, the scroll keys). Our
 * own code. Included by tests.c. */

#define BC_SIDE 1                     // you: player 1 (DAT_0057c8cc), your bit in a figure's +0x0a
#define BC_BIT  0x02
static void t_bc_battle(BOOL modern)  // a single player battle on the field, the scheme taken as it starts
{
	g_fixMopUp = g_fixGroupMove = FALSE;
	*(int *)0x0057c8cc = BC_SIDE;
	((BYTE *)0x0057bfee)[BC_SIDE * 0x160] = BC_BIT;
	*(int *)0x0057c8fc = 0; bc_sync();   // (on the map first)
	g_bcSet = modern; g_bcOk = TRUE;
	*(int *)0x0057c8fc = 2;              // the battle
	*(BYTE *)0x004eac50 = 41; *(int *)0x0052af94 = 3;
	bc_sync();
}
static int t_bc_orders, t_bc_og[8], t_bc_ox[8], t_bc_oy[8], t_bc_ot[8], t_bc_sounds, t_bc_selects, t_bc_recalls, t_bc_boxes;
static int t_bc_boxFinal;
static BYTE t_bc_boxFigs[0x51];      // the figures the game's box "finds"
static int t_bc_of[8];
static void __cdecl t_bc_order(int g, int x, int y, int target, int fire, int formation)
{
	(void)fire;
	if (t_bc_orders < 8) { t_bc_og[t_bc_orders] = g; t_bc_ox[t_bc_orders] = x; t_bc_oy[t_bc_orders] = y; t_bc_ot[t_bc_orders] = target; t_bc_of[t_bc_orders] = formation; }
	t_bc_orders++;
}
static void __cdecl t_bc_sound(int k) { (void)k; t_bc_sounds++; }
static void __cdecl t_bc_select_stub(unsigned p) { (void)p; t_bc_selects++; }
static void __cdecl t_bc_recall(int k) { (void)k; t_bc_recalls++; }
static void __cdecl t_bc_box(unsigned p, int final, int vc, int vr, int x0, int y0, int x1, int y1)
{
	(void)vc; (void)vr; (void)x0; (void)y0; (void)x1; (void)y1;
	t_bc_boxes++; t_bc_boxFinal = final;
	for (int i = 1; i < 0x51; i++) { if (FIG(i)[0x09] == (BYTE)p) FIG(i)[0x09] = 0; FIG(i)[0x0a] = 0; }   // as FUN_00479a71 + FUN_00479b58
	for (int i = 1; i < 0x51; i++) if (t_bc_boxFigs[i]) { FIG(i)[0x0a] |= BC_BIT; if (FIG(i)[0x2c] == p) FIG(i)[0x09] = (BYTE)p; }
}
static int __cdecl t_bc_int(void) { t_calls++; return 7; }
/* Your groups 5 (figures 1-3 at 10,10..12,10) and 6 (4-5 at 20,10 and 21,10), the enemy's group 7 (figure 6). */
static void t_bc_army(void)
{
	t_unit(1, BC_SIDE, 10, 10, 5); t_unit(2, BC_SIDE, 11, 10, 5); t_unit(3, BC_SIDE, 12, 10, 5);
	t_unit(4, BC_SIDE, 20, 10, 6); t_unit(5, BC_SIDE, 21, 10, 6);
	t_unit(6, 2, 40, 30, 7);
	for (int g = 5; g <= 7; g++) GRP_B(g, 2) = 1;
	t_bc_orders = t_bc_sounds = t_bc_selects = t_bc_recalls = t_bc_boxes = 0;
	memset(t_bc_boxFigs, 0, sizeof t_bc_boxFigs);
	memset(g_bcPrev, 0, sizeof g_bcPrev);
	gp_order = t_bc_order; gp_sound = t_bc_sound; gp_select = h_select; gp_recall = t_bc_recall;
	o_select = t_bc_select_stub; o_bc_box = t_bc_box; o_click_order = t_bc_int; o_right_click = t_bc_int;
	g_remote = FALSE; g_remoteMods = 0;
}
static BOOL t_bc_sel(int i) { return FIG(i)[0x09] == BC_SIDE && (FIG(i)[0x0a] & BC_BIT); }
static void t_bc_end(void)
{
	g_bcSet = g_bcOk = g_bcModern = g_bcInBattle = FALSE;
	g_bcClickT = 0; g_bcViewW = g_bcViewH = 0; g_bcFigN = g_bcOrdN = g_bcMkN = 0;
	gp_order = (void *)0x00479e90; gp_select = (void *)0x00478987; gp_sound = (void *)0x00499cb1; gp_recall = NULL;
	o_select = NULL; o_bc_box = NULL; o_click_order = o_right_click = NULL; o_bc_draw = NULL; o_bc_bar = NULL;
	g_remote = FALSE; g_remoteMods = 0;
	g_bcArmed = g_bcDrag = g_bcTook = g_bcRightDown = g_bcLeft = FALSE; g_bcRight = 0;
}

TEST(controls_classic_is_the_default_and_modern_waits_for_the_next_battle)
{
	t_bc_battle(FALSE);
	CHECK(!bc_modern());                          // Classic: nothing of Modern's
	g_bcSet = TRUE;                               // chosen during the battle ...
	CHECK(!bc_modern());                          // ... not this one
	*(int *)0x0057c8fc = 0; bc_sync();            // the battle ends
	CHECK(!bc_modern());                          // (and never outside a battle)
	*(int *)0x0057c8fc = 2;
	CHECK(bc_modern());                           // the next one is Modern
	g_bcSet = FALSE;
	CHECK(bc_modern());                           // and stays so to its end
	*(int *)0x0057c8fc = 0; bc_sync();
	g_bcSet = TRUE;
	*(int *)0x00553030 = 1;                       // a multiplayer battle: Classic
	*(int *)0x0057c8fc = 2;
	CHECK(!bc_modern());
	*(int *)0x00553030 = 0;
	*(int *)0x0057c8fc = 0; bc_sync();
	CHECK(bc_ini_modern("Modern") && bc_ini_modern(" modern ; x") && bc_ini_modern("1"));   // the ini's forms
	CHECK(!bc_ini_modern("Classic") && !bc_ini_modern("0") && !bc_ini_modern("") && !bc_ini_modern("12"));
	g_bcSet = TRUE; g_bcOk = FALSE;               // its hooks failed at start-up: Classic
	*(int *)0x0057c8fc = 2;
	CHECK(!bc_modern());
	t_bc_end();
}

TEST(controls_modern_scrolls_with_the_arrows_not_wasd)
{
	BOOL wasd = g_wasdOn, arrows = g_arrowsOn;
	g_wasdOn = TRUE; g_arrowsOn = FALSE;
	t_bc_battle(FALSE);
	CHECK_EQ(wasd_letter('A'), 1);                // Classic: WASD as set
	CHECK_EQ(wasd_bit(VK_LEFT), 0);               // and the arrows off as set
	*(int *)0x0057c8fc = 0; bc_sync();
	t_bc_battle(TRUE);
	CHECK_EQ(wasd_letter('A'), 0);
	CHECK_EQ(wasd_letter('S'), 0);
	CHECK_EQ(wasd_bit('W'), 0);
	CHECK_EQ(wasd_bit(VK_LEFT), 1);
	CHECK_EQ(wasd_bit(VK_DOWN), 8);
	CHECK(wasd_screen());
	*(int *)0x0057c8fc = 0;                       // on the county map WASD is as set
	CHECK_EQ(wasd_letter('D'), 2);
	g_wasdOn = wasd; g_arrowsOn = arrows;
	t_bc_end();
}

TEST(controls_classic_hooks_pass_everything_on)
{
	t_bc_battle(FALSE);
	t_bc_army();
	t_bc_boxFigs[2] = 1;
	h_bc_box(BC_SIDE, 1, 0, 0, 0, 0, 100, 100);
	CHECK_EQ(t_bc_boxes, 1); CHECK_EQ(t_bc_boxFinal, 1);   // the game's own, its regroup with it
	CHECK(t_bc_sel(2)); CHECK(!t_bc_sel(1));
	t_calls = 0;
	CHECK_EQ(h_click_order(), 7); CHECK_EQ(h_right_click(), 7); CHECK_EQ(t_calls, 2);
	CHECK(!bc_key(VK_ESCAPE, FALSE)); CHECK(!bc_key('1', FALSE));
	t_bc_end();
}

TEST(controls_modern_click_and_box_select_whole_groups)
{
	t_bc_battle(TRUE);
	t_bc_army();
	t_bc_boxFigs[2] = 1;                          // a click on one man of group 5
	*(int *)0x00553f90 = 2;                       // (under the cursor)
	h_bc_box(BC_SIDE, 1, 0, 0, 100, 100, 116, 116);
	CHECK_EQ(t_bc_boxFinal, 0);                   // the game's box without its regroup
	CHECK(t_bc_sel(1) && t_bc_sel(2) && t_bc_sel(3));
	CHECK(!t_bc_sel(4) && !t_bc_sel(5) && !t_bc_sel(6));
	CHECK_EQ(t_bc_selects, 1);                    // one whole group: the game's own (it keeps the group)
	for (int i = 1; i <= 5; i++) CHECK_EQ(FIG_S(i, 0x178), i <= 3 ? 5 : 6);

	t_bc_selects = 0;
	*(int *)0x00553f90 = 0;
	t_bc_boxFigs[4] = 1; t_bc_boxFigs[6] = 1;     // a box over a man of each group and an enemy
	h_bc_box(BC_SIDE, 1, 0, 0, 100, 100, 300, 300);
	for (int i = 1; i <= 5; i++) CHECK(t_bc_sel(i));
	CHECK(!t_bc_sel(6));
	CHECK_EQ(t_bc_selects, 0);                    // two groups: the game never sees them (no new group)
	CHECK_EQ(*(int *)0x0053e984, 5);

	t_bc_boxFigs[2] = 0;                          // a click on group 6's man, with a man of 5 in the 16 pixels
	t_bc_boxFigs[3] = 1;
	*(int *)0x0057cac8 = 4;
	h_bc_box(BC_SIDE, 1, 0, 0, 100, 100, 116, 116);
	CHECK(t_bc_sel(4) && t_bc_sel(5));
	CHECK(!t_bc_sel(1) && !t_bc_sel(3));          // only the group under the cursor
	t_bc_end();
}

TEST(controls_modern_shift_adds_and_takes_away)
{
	BYTE prev[0x51] = { 0 }, box[0x51] = { 0 }, out[0x51];
	prev[5] = 1; box[6] = 1;
	bc_combine(prev, box, FALSE, out); CHECK(!out[5] && out[6]);    // without Shift: the box's
	bc_combine(prev, box, TRUE, out); CHECK(out[5] && out[6]);      // Shift: added
	prev[6] = 1;
	bc_combine(prev, box, TRUE, out); CHECK(out[5] && !out[6]);     // all of them already in: taken away
	box[7] = 1;
	bc_combine(prev, box, TRUE, out); CHECK(out[5] && out[6] && out[7]);   // some new: all added

	t_bc_battle(TRUE);
	t_bc_army();
	g_remote = TRUE; g_remoteMods = RMOD_SHIFT;   // (the driver's Shift)
	t_bc_boxFigs[1] = 1;
	h_bc_box(BC_SIDE, 1, 0, 0, 0, 0, 200, 200);   // group 5
	bc_press(FALSE);                                   // the next press: what is selected now
	memset(t_bc_boxFigs, 0, sizeof t_bc_boxFigs); t_bc_boxFigs[5] = 1;
	h_bc_box(BC_SIDE, 0, 0, 0, 0, 0, 200, 200);   // held: shown added already
	CHECK(t_bc_sel(1) && t_bc_sel(4));
	h_bc_box(BC_SIDE, 1, 0, 0, 0, 0, 200, 200);
	for (int i = 1; i <= 5; i++) CHECK(t_bc_sel(i));
	bc_press(FALSE);
	h_bc_box(BC_SIDE, 1, 0, 0, 0, 0, 200, 200);   // Shift on group 6 again: off
	CHECK(t_bc_sel(1) && !t_bc_sel(4) && !t_bc_sel(5));
	t_bc_end();
}

TEST(controls_modern_right_click_orders_each_group_in_place)
{
	t_bc_battle(TRUE);
	t_bc_army();
	BYTE both[0x51] = { 0 }; both[5] = both[6] = 1;
	bc_apply(both, TRUE);
	*(int *)0x005651d0 = 1;                       // on the field
	*(BYTE *)0x004e6900 = 1;                      // the right button let go
	*(int *)0x00553f88 = 40; *(int *)0x00553f94 = 40;
	*(int *)0x0053f238 = 1;                       // paused: the orders still go
	t_calls = 0;
	CHECK_EQ(h_right_click(), 1);
	CHECK_EQ(t_calls, 0);                         // not the game's deselect
	REQUIRE(t_bc_orders == 2);
	CHECK_EQ(t_bc_sounds, 1);                     // one acknowledgement
	// group 5's middle 11,10 and 6's 20,10: the selection's 15,10; each keeps its place to it
	CHECK_EQ(t_bc_og[0], 5); CHECK_EQ(t_bc_ox[0], 36); CHECK_EQ(t_bc_oy[0], 40); CHECK_EQ(t_bc_ot[0], 0);
	CHECK_EQ(t_bc_og[1], 6); CHECK_EQ(t_bc_ox[1], 45); CHECK_EQ(t_bc_oy[1], 40);
	for (int i = 1; i <= 5; i++) CHECK(t_bc_sel(i));   // still selected, still two groups
	CHECK_EQ(((short *)0x00553100)[BC_SIDE], 2);   // the order number, once a group
	CHECK_EQ(*(int *)0x00553f14, 40);             // the game's mark where it goes

	t_bc_orders = 0;                              // water where group 6 would stand: as near to it as the ground allows
	t_flags(43, 40, 47, 40, FL_WATER);
	h_right_click();
	CHECK_EQ(t_bc_ox[1], 42); CHECK_EQ(t_bc_oy[1], 40);
	CHECK_EQ(t_bc_ox[0], 36);

	t_bc_orders = 0;                              // on an enemy: every group attacks it, at its cell
	*(int *)0x005533b8 = 6;
	*(int *)0x00553f88 = 40; *(int *)0x00553f94 = 30;
	h_right_click();
	REQUIRE(t_bc_orders == 2);
	for (int k = 0; k < 2; k++) { CHECK_EQ(t_bc_ox[k], 40); CHECK_EQ(t_bc_oy[k], 30); CHECK_EQ(t_bc_ot[k], 6); }

	t_bc_orders = 0;                              // one group: exactly the clicked cell, as the game's
	BYTE one[0x51] = { 0 }; one[6] = 1;
	bc_apply(one, TRUE);
	*(int *)0x005533b8 = 0;
	*(int *)0x00553f88 = 30; *(int *)0x00553f94 = 50;
	h_right_click();
	REQUIRE(t_bc_orders == 1);
	CHECK_EQ(t_bc_og[0], 6); CHECK_EQ(t_bc_ox[0], 30); CHECK_EQ(t_bc_oy[0], 50);

	t_bc_orders = 0;                              // nothing selected: nothing
	bc_deselect();
	h_right_click();
	CHECK_EQ(t_bc_orders, 0);
	t_bc_end();
}

TEST(controls_modern_left_click_on_the_ground_and_esc_deselect)
{
	t_bc_battle(TRUE);
	t_bc_army();
	BYTE g5[0x51] = { 0 }; g5[5] = 1;
	bc_apply(g5, TRUE);
	*(int *)0x005651d0 = 1; *(BYTE *)0x004e65d8 = 1; *(int *)0x00553078 = 3;
	t_calls = 0;
	CHECK_EQ(h_click_order(), 1);                 // not the Classic move order
	CHECK_EQ(t_calls, 0);
	CHECK_EQ(t_bc_orders, 0);
	for (int i = 1; i <= 5; i++) CHECK(!t_bc_sel(i));

	bc_apply(g5, TRUE);
	CHECK(bc_key(VK_ESCAPE, FALSE));              // Esc with a selection: deselects
	for (int i = 1; i <= 3; i++) CHECK(!t_bc_sel(i));
	CHECK(!bc_key(VK_ESCAPE, FALSE));             // and with none: the game's battle menu
	*(BYTE *)0x004eac50 = 43;                     // (not on the field: the game's)
	bc_apply(g5, TRUE);
	CHECK(!bc_key(VK_ESCAPE, FALSE));
	t_bc_end();
}

/* A left click on the battle minimap: Classic's (the game's own) sends the selected men there; Modern's only moves
 * the view, and the selection stays. In multiplayer the game's order merged the selected groups. */
static int t_mc_orders, t_mc_views, t_mc_sel;
static int __cdecl t_mc_game(void)   // as FUN_00432443 on the minimap: an order with men selected, unless paused
{
	t_mc_sel = BC_SEL_N;
	if (BC_SEL_N && !*(int *)0x0053f238) t_mc_orders++;
	else t_mc_views++;
	return 1;
}
TEST(controls_modern_minimap_click_only_moves_the_view)
{
	mini_click_t keep = o_mini_click;
	int mp = *(int *)0x00553030, paused = *(int *)0x0053f238;
	*(int *)0x0053f238 = 0;
	for (int modern = 0; modern < 2; modern++) {
		t_bc_battle(modern);
		t_bc_army();
		o_mini_click = t_mc_game;
		BYTE both[0x51] = { 0 }; both[5] = both[6] = 1;
		bc_apply(both, TRUE);
		*(int *)0x00553078 = 5;
		t_mc_orders = t_mc_views = 0;
		CHECK_EQ(h_mini_click(), 1);
		CHECK_EQ(t_mc_orders, !modern); CHECK_EQ(t_mc_views, modern);
		CHECK_EQ(t_mc_sel, modern ? 0 : 5);
		CHECK_EQ(*(int *)0x00553078, 5);           // put back
		for (int i = 1; i <= 5; i++) CHECK(t_bc_sel(i));
		CHECK_EQ(t_bc_orders, 0);                  // and no order of ours
		*(int *)0x00553078 = 0;                    // nothing selected: the view, in both
		t_mc_orders = t_mc_views = 0;
		h_mini_click();
		CHECK_EQ(t_mc_orders, 0); CHECK_EQ(t_mc_views, 1);
		t_bc_end();
	}
	t_bc_battle(TRUE);
	t_bc_army();
	o_mini_click = t_mc_game;
	*(int *)0x00553030 = 1;                        // in multiplayer too (the battle is already Modern)
	if (bc_modern()) {
		*(int *)0x00553078 = 5;
		t_mc_orders = t_mc_views = 0;
		h_mini_click();
		CHECK_EQ(t_mc_orders, 0); CHECK_EQ(t_mc_views, 1);
		CHECK_EQ(*(int *)0x00553078, 5);
	}
	else CHECK(!"the battle stays Modern");
	*(int *)0x00553078 = 0;
	*(int *)0x00553030 = mp; *(int *)0x0053f238 = paused;
	o_mini_click = keep;
	t_bc_end();
}
TEST(controls_modern_control_groups)
{
	t_bc_battle(TRUE);
	t_bc_army();
	BYTE *slot = BC_STORED(0), *slot2 = BC_STORED(1);
	*(int *)0x004df3a8 = 1;
	CHECK(!bc_key('1', FALSE));                   // Ctrl+1: the game's own store
	*(int *)0x004df3a8 = 0;
	slot[0] = 0x02; slot[0x0a] = 1;               // stored: figure 2 only (a man of group 5)
	CHECK(bc_key('1', FALSE));                    // 1: the whole group, the view where it is
	CHECK(t_bc_sel(1) && t_bc_sel(2) && t_bc_sel(3) && !t_bc_sel(4));
	CHECK_EQ(t_bc_recalls, 0);
	CHECK(bc_key('1', FALSE));                    // 1 again at once: the game's recall, which centres
	CHECK_EQ(t_bc_recalls, 1);
	CHECK(bc_key('1', TRUE));                     // (a held key's repeats: nothing)
	CHECK_EQ(t_bc_recalls, 1);

	CHECK(bc_key('2', FALSE));                    // an empty slot: nothing changes
	CHECK(t_bc_sel(1));
	g_remote = TRUE; g_remoteMods = RMOD_SHIFT;
	CHECK(bc_key('2', FALSE));                    // Shift+2: the selection added to slot 2
	CHECK_EQ(slot2[0x0a], 1); CHECK_EQ(slot2[0], 0x07);
	BYTE g6[0x51] = { 0 }; g6[6] = 1;
	bc_apply(g6, TRUE);
	CHECK(bc_key('2', FALSE));
	CHECK_EQ(slot2[0], 0x1f);                     // figures 1-5
	g_remoteMods = 0;
	bc_deselect();
	t_bc_selects = 0;
	CHECK(bc_key('2', FALSE));
	for (int i = 1; i <= 5; i++) CHECK(t_bc_sel(i));
	CHECK_EQ(t_bc_selects, 0);                    // two groups: no regroup
	t_bc_end();
}

TEST(controls_modern_hooks_go_in)   // Modern's hooks go in on the exe whatever the ini says (a battle may be Modern)
{
	BOOL on;
	char *log = t_install_with(0, "[Game]\r\nBattleControls=Modern\r\n", &on);
	if (!log) return;
	CHECK_EQ(t_count_lines(log, "not hooked"), 0);
	// two lines: the player's choice beside the host's rule (install_game_fixes), and the hooks' own (install)
	CHECK_EQ(t_count_lines(log, "battle controls Modern; when hosting a multiplayer game: each player's own\r\n"), 1);
	CHECK_EQ(t_count_lines(log, "battle controls Modern (in multiplayer as the host's rules say)\r\n"), 1);
	CHECK(g_bcSet && g_bcOk && g_bcMarksOk);
	CHECK(o_bc_box != NULL && o_click_order != NULL && o_right_click != NULL && o_select != NULL);
	CHECK(o_bc_draw != NULL && o_bc_bar != NULL);
	free(log);
	t_unmap_game();
	log = t_install_with(0, "[Game]\r\nBattleControls=1\r\n", &on);   // (the first slice's form)
	if (!log) return;
	CHECK(g_bcSet);
	free(log);
	t_unmap_game();
	log = t_install(0, &on);   // the shipped ini: Classic, the hooks in all the same
	if (!log) return;
	CHECK_EQ(t_count_lines(log, "battle controls Classic; when hosting a multiplayer game: each player's own\r\n"), 1);
	CHECK_EQ(t_count_lines(log, "battle controls Classic\r\n"), 1);   // (the whole line: no hook failed)
	CHECK(!g_bcSet && g_bcOk && o_bc_box != NULL && o_click_order != NULL && o_right_click != NULL);
	CHECK_EQ(g_off, 0);
	CHECK(o_mini_click != NULL);   // the minimap click's too, not only in widescreen
	free(log);
	t_unmap_game();
	t_bc_end();
}

TEST(controls_modern_l_and_c_reform_every_selected_group)
{
	t_bc_battle(TRUE);
	t_bc_army();
	GRP_S(5, 0x1e) = 11; GRP_S(5, 0x20) = 10; GRP_S(6, 0x1e) = 20; GRP_S(6, 0x20) = 10;   // where each stands
	*(int *)0x0057a0cc = 0; *(int *)0x00553c6c = 0;
	BYTE both[0x51] = { 0 }; both[5] = both[6] = 1;
	bc_apply(both, TRUE);
	CHECK(bc_char('l'));
	REQUIRE(t_bc_orders == 2);
	CHECK_EQ(t_bc_og[0], 5); CHECK_EQ(t_bc_ox[0], 11); CHECK_EQ(t_bc_oy[0], 10); CHECK_EQ(t_bc_of[0], 1);
	CHECK_EQ(t_bc_og[1], 6); CHECK_EQ(t_bc_ox[1], 20); CHECK_EQ(t_bc_oy[1], 10); CHECK_EQ(t_bc_of[1], 1);
	CHECK_EQ(t_bc_sounds, 1);
	CHECK_EQ(*(int *)0x0059154c, 1);
	for (int i = 1; i <= 5; i++) CHECK(t_bc_sel(i));   // still both selected
	t_bc_orders = 0;
	CHECK(bc_char('C'));
	CHECK_EQ(t_bc_orders, 2); CHECK_EQ(t_bc_of[0], 2); CHECK_EQ(t_bc_of[1], 2);
	t_bc_orders = 0;
	CHECK(bc_char('v'));                          // V: a column too, as in Classic
	CHECK_EQ(t_bc_orders, 2); CHECK_EQ(t_bc_of[0], 2);
	CHECK(!bc_char('x'));                         // other letters: the game's
	t_bc_orders = 0;
	BYTE one[0x51] = { 0 }; one[5] = 1;
	bc_apply(one, TRUE);
	CHECK(bc_char('l'));                          // one group: ours too (L isn't the game's)
	CHECK_EQ(t_bc_orders, 1); CHECK_EQ(t_bc_of[0], 1);
	BYTE none[0x51] = { 0 };
	bc_apply(none, TRUE);
	CHECK(!bc_char('v'));                         // nothing selected: the game gets V
	CHECK(bc_char('h'));                          // and none of ours
	t_bc_end();
	t_bc_battle(FALSE);                           // Classic: the game's
	t_bc_army();
	bc_apply(both, TRUE);
	CHECK(!bc_char('h'));
	CHECK(!bc_char('l'));
	t_bc_end();
}

TEST(controls_modern_letters_send_the_new_orders)   // S stop, H hold, F hold fire, K skirmish, A attack-move, Shift waypoints
{
	order_t keepOrder = o_order;
	BOOL keepOn = g_ordOn;
	t_bc_battle(TRUE);
	t_bc_army();
	o_order = t_order_stub; g_ordOn = TRUE; ord_reset();
	GRP_S(5, 0x1e) = 11; GRP_S(5, 0x20) = 10; GRP_S(6, 0x1e) = 20; GRP_S(6, 0x20) = 10;
	*(int *)0x0057a0cc = 0; *(int *)0x00553c6c = 0;
	BYTE both[0x51] = { 0 }; both[5] = both[6] = 1;
	bc_apply(both, TRUE);
	CHECK(bc_char('h'));
	CHECK(g_ord[5].hold); CHECK(g_ord[6].hold); CHECK(!g_ord[7].hold);   // (7: the enemy's, not selected)
	CHECK(bc_char('S'));
	CHECK(!g_ord[5].hold); CHECK(!g_ord[6].hold);
	CHECK(bc_char('f'));
	CHECK(order_holding_fire(5)); CHECK(order_holding_fire(6));
	CHECK(bc_char('f'));                          // again: both had it, so off
	CHECK(!order_holding_fire(5)); CHECK(!order_holding_fire(6));
	ord_verb(5, 0, 0, ORD_SKIRMISH | 1);          // one has it: K puts it on for both
	CHECK(bc_char('k'));
	CHECK(order_skirmishing(5)); CHECK(order_skirmishing(6));
	CHECK(bc_char('a'));                          // A waits for a click
	CHECK(g_bcArmed);
	CHECK(bc_key(VK_ESCAPE, FALSE));              // Esc: no attack-move, the selection stays
	CHECK(!g_bcArmed); CHECK(t_bc_sel(1));
	CHECK(bc_char('A'));
	BC_CELL_X = 30; BC_CELL_Y = 20; *(int *)0x005533b8 = 0;
	t_bc_orders = 0;
	bc_command();                                 // the click: an attack-move each, no plain order
	CHECK(!g_bcArmed);
	CHECK_EQ(t_bc_orders, 0);
	int ax = 0, ay = 0;
	CHECK(order_attacking(5, &ax, &ay)); CHECK(order_attacking(6, NULL, NULL));
	CHECK(abs(ax - 30) <= 6 && abs(ay - 20) <= 6);
	CHECK(t_bc_sel(1)); CHECK(t_bc_sel(4));        // still both selected
	g_remoteMods = RMOD_SHIFT; g_remote = TRUE;   // Shift + right: a waypoint after the attack-move
	bc_command();
	CHECK_EQ(order_queued(5, NULL, NULL), 1); CHECK_EQ(order_queued(6, NULL, NULL), 1);
	g_remoteMods = 0; g_remote = FALSE;
	ord_reset();
	o_order = keepOrder; g_ordOn = keepOn;
	t_bc_end();
}

// One frame of the game's battle screen (lords2_00420000.c, state ')'): click-order, and the right click only when
// click-order returned 0. Called every frame, with or without a click.
static int __cdecl t_bc_zero(void) { return 0; }
static void t_bc_frame(BOOL leftUp, BOOL rightUp)
{
	*(BYTE *)0x004e65d8 = (BYTE)leftUp; *(BYTE *)0x004e6900 = (BYTE)rightUp; *(BYTE *)0x004eafb4 = 0;
	if (!h_click_order()) h_right_click();
	*(BYTE *)0x004e65d8 = *(BYTE *)0x004e6900 = 0;
}
TEST(controls_modern_attack_move_waits_for_its_click_and_right_clicks_still_work)
{
	order_t keepOrder = o_order;
	BOOL keepOn = g_ordOn;
	t_bc_battle(TRUE);
	t_bc_army();
	o_order = t_order_stub; g_ordOn = TRUE; ord_reset();
	o_click_order = o_right_click = t_bc_zero;    // (the game's, without a click of theirs)
	GRP_S(5, 0x1e) = 11; GRP_S(5, 0x20) = 10;
	*(int *)0x0057a0cc = 0; *(int *)0x00553c6c = 0;
	BYTE g5[0x51] = { 0 }; g5[5] = 1;
	bc_apply(g5, TRUE);
	*(int *)0x005651d0 = 1; *(int *)0x00553078 = 3; *(int *)0x005533b8 = 0;
	BC_CELL_X = 60; BC_CELL_Y = 20;
	bc_press(TRUE);                               // a right press whose let-go never came: its drag start is left
	CHECK(g_bcDrag);
	BC_CELL_X = 30; BC_CELL_Y = 20;
	CHECK(bc_char('a'));
	for (int i = 0; i < 5; i++) t_bc_frame(FALSE, FALSE);   // frames without a click: no attack-move yet
	CHECK(g_bcArmed); CHECK(!order_attacking(5, NULL, NULL));
	bc_press(FALSE);
	t_bc_frame(TRUE, FALSE);                      // the click let go: to the clicked cell, not a line from the old one
	int ax = 0, ay = 0;
	CHECK(order_attacking(5, &ax, &ay));
	CHECK_EQ(ax, 30); CHECK_EQ(ay, 20);
	CHECK(!g_bcArmed); CHECK(!g_bcDrag); CHECK(t_bc_sel(1));
	for (int i = 0; i < 5; i++) t_bc_frame(FALSE, FALSE);
	CHECK(t_bc_sel(1));                           // the selection stays
	g_remoteMods = RMOD_SHIFT; g_remote = TRUE;   // Shift + a right click straight after it: the waypoint
	BC_CELL_X = 40; BC_CELL_Y = 25;
	bc_press(TRUE);
	t_bc_frame(FALSE, TRUE);
	CHECK_EQ(order_queued(5, NULL, NULL), 1);
	g_remoteMods = 0; g_remote = FALSE;
	t_bc_orders = 0;                              // and a plain one: a move
	bc_press(TRUE);
	t_bc_frame(FALSE, TRUE);
	CHECK_EQ(t_bc_orders, 1);
	bc_apply(g5, TRUE);
	*(int *)0x00553078 = 3;
	CHECK(bc_char('a'));                          // the box's way (a click on a man): the same
	g_bcDrag = TRUE; g_bcDragX = 60; g_bcDragY = 20;
	BC_CELL_X = 30; BC_CELL_Y = 20;
	h_bc_box(BC_SIDE, 1, 0, 0, 100, 100, 116, 116);
	CHECK(order_attacking(5, &ax, &ay));
	CHECK_EQ(ax, 30); CHECK_EQ(ay, 20);
	CHECK(t_bc_sel(1));
	*(int *)0x00553078 = 3;
	bc_press(FALSE);                              // the next left click on the ground deselects, however soon
	t_bc_frame(TRUE, FALSE);
	for (int i = 1; i <= 5; i++) CHECK(!t_bc_sel(i));
	ord_reset();
	o_order = keepOrder; g_ordOn = keepOn;
	t_bc_end();
}

/* The game's own mouse: its window keeps the buttons and the cursor's last place (FUN_004b29be), and each frame reads
 * them once (FUN_004b191e) and takes the left button as a box or a click (FUN_0043bf07), then the click and the right
 * click (lords2_00420000.c). The messages of a late frame all come before it. */
static int t_gmX0, t_gmY0, t_gmLeft;   // where the box started; the left button's messages the game got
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
static void __cdecl t_gm_hover(void)   // FUN_0047ed9b: the field is 480 x 448 px from 0,24, the cells 32 px
{
	int x = *(int *)0x004e65fc, y = *(int *)0x004e65f4;
	BC_TARGET = BC_FIRE = BC_HOVER_SEL = BC_HOVER = 0;
	BC_ON_FIELD = x >= 0 && x < 480 && y >= 24 && y < 472;
	if (BC_ON_FIELD) { BC_CELL_X = x / 32; BC_CELL_Y = (y - 24) / 32; }
}
static BOOL t_gm_box(void)   // FUN_0043bf07
{
	BYTE *state = (BYTE *)0x004eac50;
	int x = *(int *)0x004e65fc, y = *(int *)0x004e65f4;
	BOOL wide = abs(x - t_gmX0) >= 0x19 || abs(y - t_gmY0) >= 0x19;   // FUN_00479cf7 (no man under the cursor here)
	if (*(BYTE *)0x004eafb4) {
		if (!BC_ON_FIELD || *state == '*') return FALSE;
		t_gmX0 = x; t_gmY0 = y; *state = '*';
		return TRUE;
	}
	if (*state != '*') return FALSE;
	if (*(BYTE *)0x004e65cc) {
		if (wide) h_bc_box(BC_SIDE, 0, 0, 0, t_gmX0, t_gmY0, x, y);
		return wide;
	}
	if (!*(BYTE *)0x004e65d8 && !*(BYTE *)0x004eabc5) return FALSE;
	*state = ')';
	if (wide) h_bc_box(BC_SIDE, 1, 0, 0, t_gmX0, t_gmY0, x, y);
	return wide;
}
static int __cdecl t_gm_steps(void) { return 0; }
static BOOL t_gmScroll;   // the cursor at the screen's edge: the scroll uses up the frame's clicks (FUN_00432221)
static void t_gm_frame(void)   // in FUN_004b99c0's order
{
	BC_SEL_N = 0;   // FUN_00481b9a
	for (int i = 1; i < 0x51; i++) BC_SEL_N += t_bc_sel(i);
	h_logic_steps();
	BYTE held = *(BYTE *)0x004eabc2, *left = (BYTE *)0x004e65cc, *right = (BYTE *)0x004e8780;
	BYTE wasLeft = *left, wasRight = *right;
	*(int *)0x004e65fc = *(short *)0x004eabbe; *(int *)0x004e65f4 = *(short *)0x004eabc0;
	*left = held & 1; *right = (held & 2) != 0;
	*(BYTE *)0x004eabc5 = *(BYTE *)0x004eada1 & 1; *(BYTE *)0x004eada1 = 0;
	*(BYTE *)0x004eafb4 = !wasLeft && *left; *(BYTE *)0x004e65d8 = wasLeft && !*left;
	*(BYTE *)0x004e6900 = wasRight && !*right;
	t_gm_hover();
	*(int *)0x0053e910 = 0;   // FUN_00472e46: in a battle a message window still open is closed, before the clicks
	if (t_gmScroll || *(BYTE *)0x004eac50 == 0x1e) return;   // ("Exit the game?" has its own clicks)
	if (t_gm_box() || h_click_order()) return;
	if (*(BYTE *)0x004eac50 == ')') h_right_click();
	else if (*(BYTE *)0x004e6900) *(BYTE *)0x004eac50 = ')';
}
static BOOL t_gmReal;   // the messages: the player's (window_proc), else the test driver's (remote_message)
static void t_gm_shift(BOOL down)
{
	BYTE keys[256];
	GetKeyboardState(keys);   // (this thread's own)
	keys[VK_SHIFT] = t_gmReal && down ? 0x80 : 0;
	SetKeyboardState(keys);
	g_remoteMods = !t_gmReal && down ? RMOD_SHIFT : 0;
}
static void t_gm_msg(UINT m, int x, int y)
{
	static const UINT driver[] = { 0, WM_MOUSEMOVE, WM_LBUTTONDOWN, WM_LBUTTONUP, 0, WM_RBUTTONDOWN, WM_RBUTTONUP };
	if (t_gmReal) { window_proc(NULL, m, 0, MAKELPARAM(x, y)); return; }
	for (UINT n = 1; n <= 6; n++) if (driver[n] == m) remote_message(NULL, WM_REMOTE + n, 0, MAKELPARAM(x, y));
}
static void t_gm_button(BOOL right, int x, int y)   // the cursor there, the button down and let go
{
	t_gm_msg(WM_MOUSEMOVE, x, y);
	t_gm_msg(right ? WM_RBUTTONDOWN : WM_LBUTTONDOWN, x, y);
	t_gm_msg(right ? WM_RBUTTONUP : WM_LBUTTONUP, x, y);
}
/* A fresh battle for each case: group 5 selected, the cursor at 400,300, a frame, then A. */
static void t_gm_start(BOOL modern)
{
	t_gm_shift(FALSE);
	t_bc_battle(modern);
	t_bc_army();
	ord_reset();
	*(int *)0x004ea180 = *(int *)0x004ea184 = 0;
	*(int *)0x004ea188 = *(int *)0x004eb274 = 640; *(int *)0x004ea18c = *(int *)0x004eac4c = 480;
	*(BYTE *)0x004eabc2 = *(BYTE *)0x004eada1 = *(BYTE *)0x004e65cc = *(BYTE *)0x004e8780 = 0;
	GRP_S(5, 0x1e) = 11; GRP_S(5, 0x20) = 10;
	BYTE g5[0x51] = { 0 }; g5[5] = 1;
	bc_apply(g5, TRUE);
	o_click_order = o_right_click = t_bc_zero;
	gp_hover = t_gm_hover;
	g_remote = !t_gmReal;
	t_gm_msg(WM_MOUSEMOVE, 400, 300);
	t_gm_frame();
	t_bc_orders = t_gmLeft = 0;
	if (modern) CHECK(bc_char('a'));
}
static void t_gm_attack_at(int cx, int cy)   // group 5 attack-moves there, still selected; A is done
{
	int ax = -1, ay = -1;
	CHECK(order_attacking(5, &ax, &ay));
	CHECK_EQ(ax, cx); CHECK_EQ(ay, cy);
	CHECK(!g_bcArmed); CHECK(t_bc_sel(1));
}
static void t_gm_late_clicks(void)
{
	/* a late frame: the click at 100,100 (cell 3,2), the cursor then on to 300,250 with Shift down */
	t_gm_start(TRUE);
	t_gm_msg(WM_MOUSEMOVE, 100, 100); t_gm_msg(WM_LBUTTONDOWN, 100, 100);
	t_gm_frame();                                 // the press seen in one frame, the let-go and the rest in the next
	t_gm_msg(WM_LBUTTONUP, 104, 102);
	t_gm_shift(TRUE);
	t_gm_msg(WM_MOUSEMOVE, 300, 250);
	t_gm_frame();
	t_gm_attack_at(3, 2);
	CHECK_EQ(order_queued(5, NULL, NULL), 0);     // (Shift came after the click)
	CHECK_EQ(*(int *)0x004e65fc, 300);            // the game's cursor is its own
	t_gm_msg(WM_RBUTTONDOWN, 300, 250); t_gm_frame();
	t_gm_msg(WM_RBUTTONUP, 300, 250); t_gm_frame();
	CHECK_EQ(order_queued(5, NULL, NULL), 1);     // Shift + the right click: a waypoint
	t_gm_shift(FALSE);

	/* all of it between two frames, no frame seeing the button down */
	t_gm_start(TRUE);
	t_gm_button(FALSE, 100, 100);
	CHECK_EQ(*(int *)0x004e65fc, 400);            // (the cursor of the last frame put back)
	t_gm_msg(WM_MOUSEMOVE, 300, 250);
	t_gm_frame(); t_gm_frame();
	t_gm_attack_at(3, 2);
	CHECK_EQ(t_gmLeft, 0);                        // the game got nothing of the click: no box, no deselect

	/* Shift held as the button is let go, and not after it: an attack-move waypoint */
	t_gm_start(TRUE);
	CHECK(order_attack_move(5, 8, 8));
	t_gm_shift(TRUE);
	t_gm_button(FALSE, 100, 100);
	t_gm_shift(FALSE);
	t_gm_msg(WM_MOUSEMOVE, 300, 250);
	t_gm_frame();
	CHECK_EQ(order_queued(5, NULL, NULL), 1);
	CHECK(!g_bcArmed);

	/* a real drag, in one late frame or over two, and a let-go off the field: no attack-move, the selection stays */
	for (int k = 0; k < 3; k++) {
		t_gm_start(TRUE);
		t_gm_msg(WM_MOUSEMOVE, 100, k == 2 ? 30 : 100);
		t_gm_msg(WM_LBUTTONDOWN, 100, k == 2 ? 30 : 100);
		if (k == 1) t_gm_frame();
		if (k == 2) { t_gm_msg(WM_MOUSEMOVE, 100, 10); t_gm_msg(WM_LBUTTONUP, 100, 10); }   // (20 px, but the menu bar)
		else { t_gm_msg(WM_MOUSEMOVE, 100 + BC_CLICK_PX, 100); t_gm_msg(WM_LBUTTONUP, 100 + BC_CLICK_PX, 100); }
		t_gm_frame(); t_gm_frame();
		CHECK(!order_attacking(5, NULL, NULL)); CHECK(!g_bcArmed); CHECK(t_bc_sel(1)); CHECK_EQ(t_bc_orders, 0);
	}

	/* Esc while the button is down: the let-go does nothing, and is no click for the game */
	t_gm_start(TRUE);
	t_gm_msg(WM_MOUSEMOVE, 100, 100); t_gm_msg(WM_LBUTTONDOWN, 100, 100);
	CHECK(bc_key(VK_ESCAPE, FALSE));
	t_gm_msg(WM_LBUTTONUP, 100, 100);
	t_gm_frame();
	CHECK(!order_attacking(5, NULL, NULL)); CHECK(t_bc_sel(1)); CHECK_EQ(t_gmLeft, 0);
	/* the next left click is the game's again (on the ground it deselects) */
	t_gm_msg(WM_LBUTTONDOWN, 100, 100); t_gm_frame();
	t_gm_msg(WM_LBUTTONUP, 100, 100); t_gm_frame();
	CHECK_EQ(t_gmLeft, 2); CHECK(!t_bc_sel(1));

	/* a press off the field (the side panel) is the game's, and A still waits */
	t_gm_start(TRUE);
	t_gm_button(FALSE, 560, 300);
	t_gm_frame();
	CHECK_EQ(t_gmLeft, 2); CHECK(g_bcArmed);

	/* a right click let go just before A's click, both before a late frame: the attack-move replaces it ... */
	for (int after = 0; after < 2; after++) {
		t_gm_start(TRUE);
		g_bcArmed = FALSE;
		t_gm_msg(WM_MOUSEMOVE, 200, 200); t_gm_msg(WM_RBUTTONDOWN, 200, 200); t_gm_frame();
		t_gm_msg(WM_RBUTTONUP, 200, 200);
		CHECK(bc_char('a'));
		t_gm_button(FALSE, 100, 100);
		t_gm_attack_at(3, 2);
		if (after) t_gm_button(TRUE, 300, 250);   // ... but one after it is obeyed
		CHECK_EQ(t_bc_orders, 1 + after);         // (the right click's move went out first)
		t_gm_frame();
		CHECK_EQ(t_bc_orders, 1 + after);
		if (!after) {                             // and so is the next one
			t_gm_attack_at(3, 2);
			t_gm_msg(WM_RBUTTONDOWN, 300, 250); t_gm_frame();
			t_gm_msg(WM_RBUTTONUP, 300, 250); t_gm_frame();
			CHECK_EQ(t_bc_orders, 2);
		}
	}

	/* Classic: the game gets every message */
	t_gm_start(FALSE);
	t_gm_button(FALSE, 100, 100);
	CHECK_EQ(t_gmLeft, 2); CHECK(!g_bcTook);
}
/* #33: a double click on an army bar card, the mouse kept still. Its second press comes as WM_LBUTTONDBLCLK, which the
 * bar didn't take: it went to the game, and the view never jumped to the group. Now it is the bar's second click, in
 * Classic and Modern. (Player 0, so the selection itself, the game's code, isn't run here: the bar's double click is
 * seen in its click memory, g_abClickGroup, which a double click clears.) */
TEST(controls_double_click_on_an_army_bar_card_is_the_bars)
{
	WNDPROC proc = g_gameProc;
	HWND keepHwnd = g_hwnd; int keepShow = g_showW, keepExtra = g_extra, keepScale = g_scale; BOOL keepInt = g_integerScale;
	BOOL keepBar = g_abBar, keepReport = g_abReport;
	BYTE keys[256];
	GetKeyboardState(keys);
	g_gameProc = t_gm_proc;
	g_hwnd = NULL; g_showW = GAME_W; g_extra = 0; g_scale = SCALE_SMOOTH; g_integerScale = FALSE;
	g_abBar = TRUE; g_abReport = FALSE;
	ab_view v;
	memset(&v, 0, sizeof v);
	v.bar = 1; v.n = 1;
	v.c[0].group = 5; v.c[0].groups = 1; v.c[0].first = 1;
	ab_publish(&v);
	RECT r;
	ab_layout(2 * PANEL_X, 1, 0, &r);              // the card in the picture (twice the game's size), and in the window
	int cx = (r.left + r.right) / 4, cy = (r.top + r.bottom) / 4;
	for (int modern = 0; modern < 2; modern++) {
		t_bc_battle(modern);
		t_gm_shift(FALSE);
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
		/* off the cards, Classic's double click is still the game's own */
		if (!modern) {
			window_proc(NULL, WM_LBUTTONDBLCLK, 0, MAKELPARAM(100, 100));
			CHECK_EQ(t_gmLeft, 1); CHECK_EQ(*(BYTE *)0x004eada1, 1);
			window_proc(NULL, WM_LBUTTONUP, 0, MAKELPARAM(100, 100));
		}
		t_bc_end();
	}
	memset(&v, 0, sizeof v); ab_publish(&v);
	g_abBar = keepBar; g_abReport = keepReport;
	g_hwnd = keepHwnd; g_showW = keepShow; g_extra = keepExtra; g_scale = keepScale; g_integerScale = keepInt;
	SetKeyboardState(keys);
	g_gameProc = proc;
}

TEST(controls_modern_attack_move_takes_its_click_as_made_in_a_late_frame)
{
	WNDPROC proc = g_gameProc;
	logic_steps_t steps = o_logic_steps;
	o_logic_steps = t_gm_steps;
	order_t keepOrder = o_order;
	BOOL keepOn = g_ordOn;
	BYTE keys[256];
	GetKeyboardState(keys);
	g_gameProc = t_gm_proc;
	o_order = t_order_stub; g_ordOn = TRUE;
	for (int real = 0; real < 2; real++) {
		t_gmReal = real;
		t_gm_late_clicks();
	}
	/* a double click's second press (the player's window only): the game has no press for it */
	t_gmReal = TRUE;
	t_gm_start(TRUE);
	t_gm_msg(WM_MOUSEMOVE, 100, 100); t_gm_msg(WM_LBUTTONDBLCLK, 100, 100); t_gm_msg(WM_LBUTTONUP, 100, 100);
	t_gm_frame();
	t_gm_attack_at(3, 2);
	t_gm_start(TRUE);
	g_bcArmed = FALSE;                            // without A it is a press too (#33): the game's box only ends on the
	*(BYTE *)0x004eada1 = 0;                      // double click's message, so a double click on a man lost its second click
	t_gm_msg(WM_LBUTTONDBLCLK, 100, 100);
	CHECK_EQ(t_gmLeft, 1); CHECK_EQ(*(BYTE *)0x004eada1, 0); CHECK(*(BYTE *)0x004eabc2 & 1);
	t_gm_msg(WM_LBUTTONUP, 100, 100);
	/* a whole double click on the field, a frame after each message: the second click starts the game's box again */
	for (int modern = 1; modern >= 0; modern--) {
		t_gm_start(modern);
		g_bcArmed = FALSE;
		*(BYTE *)0x004eada1 = 0;
		t_gm_msg(WM_MOUSEMOVE, 100, 100);
		t_gm_msg(WM_LBUTTONDOWN, 100, 100); t_gm_frame();
		CHECK_EQ(*(BYTE *)0x004eac50, '*');
		t_gm_msg(WM_LBUTTONUP, 100, 100); t_gm_frame();
		CHECK_EQ(*(BYTE *)0x004eac50, ')');
		t_gm_msg(WM_LBUTTONDBLCLK, 100, 100); t_gm_frame();
		if (modern) CHECK_EQ(*(BYTE *)0x004eac50, '*');        // the second click: a click
		else CHECK_EQ(*(BYTE *)0x004eac50, ')');               // Classic: the game's own, as it was
		CHECK_EQ(*(BYTE *)0x004eabc5, !modern);                // (Classic's double click flag)
		t_gm_msg(WM_LBUTTONUP, 100, 100); t_gm_frame();
		CHECK_EQ(*(BYTE *)0x004eac50, ')');
	}
	ord_reset();
	o_logic_steps = steps;
	SetKeyboardState(keys);
	g_gameProc = proc;
	gp_hover = (void *)0x0047ed9b;
	o_order = keepOrder; g_ordOn = keepOn;
	t_bc_end();
}

/* Right clicks in late frames: the order as the button is let go, with the place and Shift of that moment. */
static int t_gmRights, t_gmRightX;        // the game's own right click (FUN_0043c2a9): how often, with the cursor where
static int __cdecl t_gm_game_right(void)
{
	if (*(BYTE *)0x004e6900) { t_gmRights++; t_gmRightX = *(int *)0x004e65fc; }
	return 0;
}
static void t_gm_right_start(void)
{
	t_gm_start(TRUE);
	g_bcArmed = FALSE;
	o_right_click = t_gm_game_right;
	t_gmRights = t_gmRightX = 0;
}
static void t_gm_one_order(int g, int cx, int cy)
{
	CHECK_EQ(t_bc_orders, 1);
	CHECK_EQ(t_bc_og[0], g); CHECK_EQ(t_bc_ox[0], cx); CHECK_EQ(t_bc_oy[0], cy);
}
static int t_gmLooks;   // the game's own look at what is under the cursor
static void __cdecl t_gm_hover_counted(void) { t_gmLooks++; t_gm_hover(); }
static int t_gmSent; static mp_order t_gmLast;   // the orders that went out to the other players, and the last one
static BOOL t_gm_mp_send(const mp_order *o) { t_gmSent++; t_gmLast = *o; return TRUE; }
static void __cdecl t_gm_mask(unsigned player) { (void)player; }
static void t_gm_right_clicks(void)
{
	int xs[ORD_QMAX] = { 0 }, ys[ORD_QMAX] = { 0 };
	BYTE g6[0x51] = { 0 }, both[0x51] = { 0 };
	g6[6] = both[5] = both[6] = 1;

	/* all of it between two frames, the cursor then on: once, where it was clicked */
	t_gm_right_start();
	t_gm_button(TRUE, 100, 100);
	CHECK_EQ(*(int *)0x004e65fc, 400);            // (the cursor of the last frame put back)
	CHECK_EQ(BC_CELL_X, 12);
	t_gm_msg(WM_MOUSEMOVE, 300, 250);
	t_gm_frame(); t_gm_frame();
	t_gm_one_order(5, 3, 2);
	CHECK_EQ(g_bcRight, 0);

	/* the press seen by a frame, the let-go in the next with the cursor already on */
	t_gm_right_start();
	t_gm_msg(WM_MOUSEMOVE, 100, 100); t_gm_msg(WM_RBUTTONDOWN, 100, 100); t_gm_frame();
	t_gm_msg(WM_RBUTTONUP, 100, 100); t_gm_msg(WM_MOUSEMOVE, 300, 250);
	t_gm_frame(); t_gm_frame();
	t_gm_one_order(5, 3, 2);

	/* Shift only as the button is let go: a waypoint; only after it: a move */
	for (int seen = 0; seen < 2; seen++) for (int shift = 0; shift < 2; shift++) {
		t_gm_right_start();
		CHECK(order_attack_move(5, 8, 8));
		t_gm_msg(WM_MOUSEMOVE, 100, 100); t_gm_msg(WM_RBUTTONDOWN, 100, 100);
		if (seen) t_gm_frame();
		t_gm_shift(shift);
		t_gm_msg(WM_RBUTTONUP, 100, 100);
		t_gm_shift(!shift);
		t_gm_frame(); t_gm_frame();
		t_gm_shift(FALSE);
		CHECK_EQ(order_queued(5, xs, ys), shift); CHECK_EQ(t_bc_orders, !shift);
		if (shift) { CHECK_EQ(xs[0], 3); CHECK_EQ(ys[0], 2); CHECK(order_attacking(5, NULL, NULL)); }
	}

	/* Shift + a right click straight after A's click, in one late frame: the attack-move, then the waypoint */
	t_gm_start(TRUE);
	t_gm_button(FALSE, 100, 100);
	t_gm_shift(TRUE);
	t_gm_button(TRUE, 300, 250);
	t_gm_shift(FALSE);
	t_gm_frame(); t_gm_frame();
	t_gm_attack_at(3, 2);
	CHECK_EQ(order_queued(5, xs, ys), 1); CHECK_EQ(xs[0], 9); CHECK_EQ(ys[0], 7);
	CHECK_EQ(t_bc_orders, 0);

	/* a click far from the last frame's cursor is no drag; a real drag starts where the button went down */
	for (int drag = 0; drag < 2; drag++) {
		t_gm_right_start();
		bc_apply(both, TRUE);
		t_gm_msg(WM_MOUSEMOVE, 100, 100); t_gm_msg(WM_RBUTTONDOWN, 100, 100);
		CHECK(g_bcDrag); CHECK_EQ(g_bcDragX, 3); CHECK_EQ(g_bcDragY, 2);
		if (drag) t_gm_msg(WM_MOUSEMOVE, 420, 100);
		t_gm_msg(WM_RBUTTONUP, drag ? 420 : 100, 100);
		t_gm_frame();
		CHECK(!g_bcDrag);
		CHECK_EQ(t_bc_orders, 2);
		if (drag) { CHECK_EQ(t_bc_ox[0], 3); CHECK_EQ(t_bc_oy[0], 2); CHECK_EQ(t_bc_ox[1], 13); CHECK_EQ(t_bc_oy[1], 2); }
		else CHECK(t_bc_ox[0] <= 3 && t_bc_ox[1] >= 3 && t_bc_ox[1] < 10);   // (side by side round the click, no line to 12,8)
	}

	/* an enemy where it was clicked, not where the cursor is in the frame */
	t_gm_right_start();
	BCELL(3, 2)[5] = 6;
	t_gm_button(TRUE, 100, 100);
	t_gm_msg(WM_MOUSEMOVE, 300, 250);
	t_gm_frame();
	BCELL(3, 2)[5] = 0;
	t_gm_one_order(5, 3, 2);
	CHECK_EQ(t_bc_ot[0], 6);

	/* keys after the click: another group's number (the order is for the one clicked with), and A (still waits) */
	t_gm_right_start();
	t_gm_msg(WM_MOUSEMOVE, 100, 100); t_gm_msg(WM_RBUTTONDOWN, 100, 100); t_gm_frame();
	t_gm_msg(WM_RBUTTONUP, 100, 100);
	bc_apply(g6, TRUE);
	CHECK(bc_char('a'));
	t_gm_frame();
	t_gm_one_order(5, 3, 2);
	CHECK(!order_attacking(6, NULL, NULL)); CHECK(g_bcArmed);

	/* two clicks between two frames: both, each once */
	t_gm_right_start();
	t_gm_button(TRUE, 100, 100); t_gm_button(TRUE, 300, 250);
	t_gm_frame(); t_gm_frame();
	CHECK_EQ(t_bc_orders, 2);
	CHECK_EQ(t_bc_ox[0], 3); CHECK_EQ(t_bc_ox[1], 9);

	/* a fast second click (a double click's: no press for the game) is none, and the first isn't given twice */
	t_gm_right_start();
	t_gm_msg(WM_MOUSEMOVE, 100, 100); t_gm_msg(WM_RBUTTONDOWN, 100, 100); t_gm_frame();
	t_gm_msg(WM_RBUTTONUP, 100, 100);
	t_gm_msg(WM_RBUTTONDBLCLK, 100, 100); t_gm_msg(WM_RBUTTONUP, 100, 100);
	t_gm_frame(); t_gm_frame();
	t_gm_one_order(5, 3, 2);

	/* the frame's clicks used up by the edge scroll; a message window that the next frame closes */
	for (int k = 0; k < 2; k++) {
		t_gm_right_start();
		t_gmScroll = !k;
		if (k) *(int *)0x0053e910 = 5;
		t_gm_button(TRUE, 100, 100);
		t_gm_frame(); t_gm_frame();
		t_gmScroll = FALSE;
		t_gm_one_order(5, 3, 2);
	}

	/* a left click the game hasn't seen: it may change the selection, so nothing goes to the old one */
	t_gm_right_start();
	t_gm_button(FALSE, 300, 250); t_gm_button(TRUE, 100, 100);
	CHECK_EQ(t_bc_orders, 0);
	t_gm_frame(); t_gm_frame();
	CHECK_EQ(t_bc_orders, 0);                     // (neither was seen, as before)
	t_gm_button(TRUE, 100, 100);                  // the next right click is obeyed again
	t_gm_one_order(5, 3, 2);
	t_gm_frame();
	CHECK_EQ(t_bc_orders, 1);
	/* the frame that clears it can be one of "Exit the game?" */
	t_gm_right_start();
	t_gm_button(FALSE, 300, 250);
	*(BYTE *)0x004eac50 = 0x1e; h_logic_steps(); *(BYTE *)0x004eac50 = 41;
	t_gm_button(TRUE, 100, 100);
	t_gm_one_order(5, 3, 2);
	/* left to the game's frame, it still has its own place and Shift (a left press on the side panel before it, or
	 * the left button held there) */
	for (int held = 0; held < 2; held++) for (int shift = 0; shift < 2; shift++) {
		t_gm_right_start();
		CHECK(order_attack_move(5, 8, 8));
		t_gm_msg(WM_MOUSEMOVE, 560, 300);
		if (held) { t_gm_msg(WM_LBUTTONDOWN, 560, 300); t_gm_frame(); }
		t_gm_msg(WM_MOUSEMOVE, 100, 100); t_gm_msg(WM_RBUTTONDOWN, 100, 100); t_gm_frame();
		t_gm_msg(WM_MOUSEMOVE, 560, 300);
		if (!held) t_gm_msg(WM_LBUTTONDOWN, 560, 300);
		t_gm_shift(shift);
		t_gm_msg(WM_RBUTTONUP, 100, 100);
		t_gm_shift(!shift);
		CHECK_EQ(t_bc_orders, 0); CHECK_EQ(order_queued(5, NULL, NULL), 0);
		t_gm_frame();
		CHECK_EQ(*(int *)0x004e65fc, 560); CHECK(!BC_ON_FIELD);   // (the frame's cursor put back)
		t_gm_frame();
		t_gm_shift(FALSE);
		CHECK_EQ(order_queued(5, xs, ys), shift); CHECK_EQ(t_bc_orders, !shift);
		if (shift) { CHECK_EQ(xs[0], 3); CHECK_EQ(ys[0], 2); } else t_gm_one_order(5, 3, 2);
	}

	/* a box being drawn: the right click ends it, no order */
	t_gm_right_start();
	t_gm_msg(WM_MOUSEMOVE, 100, 100); t_gm_msg(WM_LBUTTONDOWN, 100, 100); t_gm_frame();
	CHECK_EQ(*(BYTE *)0x004eac50, '*');
	t_gm_msg(WM_RBUTTONDOWN, 100, 100); t_gm_frame();
	t_gm_msg(WM_RBUTTONUP, 100, 100); t_gm_frame();
	CHECK_EQ(*(BYTE *)0x004eac50, ')'); CHECK_EQ(t_bc_orders, 0);
	/* and one still open with the left button up: let go while "Exit the game?" was up, which puts back the screen it
	 * opened over (FUN_0040e6f2) */
	t_gm_right_start();
	t_gm_msg(WM_MOUSEMOVE, 100, 100); t_gm_msg(WM_LBUTTONDOWN, 100, 100); t_gm_frame();
	CHECK_EQ(*(BYTE *)0x004eac50, '*');
	*(BYTE *)0x004eac50 = 0x1e;
	t_gm_msg(WM_LBUTTONUP, 100, 100); t_gm_frame();
	*(BYTE *)0x004eac50 = '*'; t_gm_frame();
	CHECK_EQ(*(BYTE *)0x004eac50, '*'); CHECK_EQ(*(BYTE *)0x004eabc2 & 1, 0);
	t_gm_msg(WM_RBUTTONDOWN, 100, 100); t_gm_frame();
	CHECK(!g_bcLeft);
	t_gm_msg(WM_RBUTTONUP, 100, 100);
	CHECK_EQ(t_bc_orders, 0);                     // (only the screen says there is a box)
	t_gm_frame();
	CHECK_EQ(*(BYTE *)0x004eac50, ')');
	t_gm_frame();
	CHECK_EQ(t_bc_orders, 0); CHECK_EQ(g_bcRight, 0);

	/* let go off the field: the game's, there, though the cursor is on the field by the frame */
	t_gm_right_start();
	t_gm_msg(WM_MOUSEMOVE, 560, 300); t_gm_msg(WM_RBUTTONDOWN, 560, 300); t_gm_frame();
	t_gm_msg(WM_RBUTTONUP, 560, 300); t_gm_msg(WM_MOUSEMOVE, 100, 100);
	t_gm_frame();
	CHECK_EQ(t_bc_orders, 0); CHECK_EQ(t_gmRights, 1); CHECK_EQ(t_gmRightX, 560);
	CHECK_EQ(*(int *)0x004e65fc, 100);
	t_gm_frame();
	CHECK_EQ(t_gmRights, 1);

	/* the button taken as let go without a message (the game clears it), some frames after a click: as before */
	t_gm_right_start();
	t_gm_button(TRUE, 100, 100);
	t_gm_frame(); t_gm_frame();
	t_gm_msg(WM_RBUTTONDOWN, 100, 100); t_gm_frame();
	*(BYTE *)0x004eabc2 = 0; t_gm_frame();
	CHECK_EQ(t_bc_orders, 2);

	/* a double click whose first let-go was lost: its second press is none for the game, so the let-go is left to the
	 * game's frame (the test driver has no such message) */
	if (t_gmReal) {
		t_gm_right_start();
		t_gm_msg(WM_MOUSEMOVE, 100, 100); t_gm_msg(WM_RBUTTONDOWN, 100, 100); t_gm_frame();
		t_gm_msg(WM_RBUTTONDBLCLK, 100, 100); t_gm_msg(WM_RBUTTONUP, 100, 100);
		CHECK_EQ(t_bc_orders, 0);
		t_gm_frame(); t_gm_frame();
		t_gm_one_order(5, 3, 2);
	}

	/* a right click left to the frame, then A's click before that frame: the attack-move only, not the older move */
	t_gm_right_start();
	t_gm_msg(WM_MOUSEMOVE, 100, 100); t_gm_msg(WM_RBUTTONDOWN, 100, 100); t_gm_frame();
	t_gm_msg(WM_MOUSEMOVE, 560, 300); t_gm_msg(WM_LBUTTONDOWN, 560, 300);
	t_gm_msg(WM_RBUTTONUP, 100, 100);
	CHECK_EQ(g_bcRight, 1); CHECK_EQ(t_bc_orders, 0);
	t_gm_msg(WM_LBUTTONUP, 560, 300);
	CHECK(bc_char('a'));
	t_gm_button(FALSE, 300, 250);
	t_gm_frame(); t_gm_frame();
	t_gm_attack_at(9, 7);
	CHECK_EQ(t_bc_orders, 0);

	/* with nothing selected: no order, and no drag left behind (done as it was let go, then by the frame) */
	for (int late = 0; late < 2; late++) {
		BYTE none[0x51] = { 0 };
		t_gm_right_start();
		bc_apply(none, TRUE);
		t_gm_msg(WM_MOUSEMOVE, 100, 100); t_gm_msg(WM_RBUTTONDOWN, 100, 100); t_gm_frame();
		CHECK(g_bcDrag);
		if (late) { t_gm_msg(WM_MOUSEMOVE, 560, 300); t_gm_msg(WM_LBUTTONDOWN, 560, 300); }
		t_gm_msg(WM_RBUTTONUP, 100, 100);
		if (late) { CHECK_EQ(g_bcRight, 1); t_gm_frame(); }
		CHECK(!g_bcDrag); CHECK_EQ(t_bc_orders, 0);
	}

	/* the next battle starts with nothing of the last one's: a let-go there without a press here is no click */
	t_gm_right_start();
	g_bcRightDown = g_bcLeft = TRUE; g_bcRight = 1;
	*(int *)0x0057c8fc = 0; bc_sync();
	*(int *)0x0057c8fc = 2; bc_sync();
	CHECK(bc_modern());
	CHECK(!g_bcRightDown); CHECK(!g_bcLeft); CHECK_EQ(g_bcRight, 0);
	t_gm_msg(WM_RBUTTONUP, 100, 100);
	CHECK_EQ(t_bc_orders, 0); CHECK_EQ(g_bcRight, 0);

	/* multiplayer: waiting to go out as soon as it is let go, then sent by the game's frame, once */
	t_gm_right_start();
	int mp = *(int *)0x00553030, paused = *(int *)0x0053f238;
	mp_order_send_fn keepSend = g_mpOrderSend;
	void (__cdecl *keepMask)(unsigned) = gp_mask;
	gp_mask = t_gm_mask;                          // (the game's own needs its data)
	mp_order_clear();
	g_mpOrderSend = t_gm_mp_send; t_gmSent = 0;
	*(int *)0x00553030 = 1; *(int *)0x0053f238 = 0;
	t_gm_button(TRUE, 100, 100);
	CHECK_EQ(mp_order_pending(), 1); CHECK_EQ(t_gmSent, 0);
	t_gm_msg(WM_MOUSEMOVE, 300, 250);
	t_gm_frame(); t_gm_frame(); t_gm_frame();
	CHECK_EQ(t_gmSent, 1); CHECK_EQ(mp_order_pending(), 0);
	CHECK_EQ(t_gmLast.group, 5); CHECK_EQ(t_gmLast.x, 3); CHECK_EQ(t_gmLast.y, 2);
	CHECK_EQ(t_bc_orders, 0);                     // (never given on this PC alone)
	*(int *)0x00553030 = mp; *(int *)0x0053f238 = paused;
	g_mpOrderSend = keepSend;
	gp_mask = keepMask;
	mp_order_clear();

	/* Classic: the game's own click, in its frame, where its cursor is */
	t_gm_start(FALSE);
	o_right_click = t_gm_game_right;
	t_gmRights = 0;
	t_gm_msg(WM_MOUSEMOVE, 100, 100); t_gm_msg(WM_RBUTTONDOWN, 100, 100); t_gm_frame();
	t_gm_msg(WM_RBUTTONUP, 100, 100); t_gm_msg(WM_MOUSEMOVE, 300, 250);
	CHECK_EQ(t_gmRights, 0);
	t_gm_frame(); t_gm_frame();
	CHECK_EQ(t_gmRights, 1); CHECK_EQ(t_gmRightX, 300); CHECK_EQ(t_bc_orders, 0);

	/* outside a Modern battle (Classic, then the map) the patch doesn't look under the cursor: a battle's data isn't there */
	for (int map = 0; map < 2; map++) {
		int mode = *(int *)0x0052af94;
		t_gm_start(map);
		g_bcArmed = FALSE;
		if (map) *(int *)0x0052af94 = 2;
		gp_hover = t_gm_hover_counted; t_gmLooks = 0;
		t_gm_button(TRUE, 100, 100);
		CHECK_EQ(t_gmLooks, 0); CHECK_EQ(t_bc_orders, 0);
		gp_hover = t_gm_hover;
		*(int *)0x0052af94 = mode;
	}
}
TEST(controls_modern_right_click_as_made_in_a_late_frame)
{
	WNDPROC proc = g_gameProc;
	order_t keepOrder = o_order;
	logic_steps_t steps = o_logic_steps;
	BOOL keepOn = g_ordOn;
	BYTE keys[256];
	GetKeyboardState(keys);
	g_gameProc = t_gm_proc;
	o_logic_steps = t_gm_steps;
	o_order = t_order_stub; g_ordOn = TRUE;
	for (int real = 0; real < 2; real++) {
		t_gmReal = real;
		t_gm_right_clicks();
	}
	ord_reset();
	SetKeyboardState(keys);
	g_gameProc = proc;
	gp_hover = (void *)0x0047ed9b;
	o_logic_steps = steps;
	o_order = keepOrder; g_ordOn = keepOn;
	t_bc_end();
}

/* multiplayer: what the game's order message 0x43 would carry (FUN_00445063 reads these as it writes it) */
static int t_bcn_calls, t_bcn_x[8], t_bcn_y[8], t_bcn_t[8], t_bcn_f[8], t_bcn_num[8], t_bcn_masks;
static BYTE t_bcn_sel[8][0x51];
static void __cdecl t_bcn_send(int type, int to)
{
	(void)to;
	if (type != 0x43) return;
	int k = t_bcn_calls++ & 7;
	t_bcn_x[k] = *(int *)0x00553f14; t_bcn_y[k] = *(int *)0x00553f18; t_bcn_t[k] = *(int *)0x005533b8;
	t_bcn_f[k] = *(int *)0x0059154c; t_bcn_num[k] = *(int *)0x00591550;
	for (int i = 1; i < 0x51; i++) t_bcn_sel[k][i] = FIG(i)[0x09];
}
static void __cdecl t_bcn_mask(unsigned p) { (void)p; t_bcn_masks++; }
TEST(controls_modern_in_multiplayer_sends_the_games_order_message)
{
	order_t keepOrder = o_order;
	BOOL keepOn = g_ordOn;
	int own = g_battleControls;
	g_fixMopUp = g_fixGroupMove = FALSE;
	*(int *)0x0057c8cc = BC_SIDE; ((BYTE *)0x0057bfee)[BC_SIDE * 0x160] = BC_BIT;
	*(int *)0x0057c8fc = 0; bc_sync();
	MP_SESSION = 1; g_rulesGet = t_rules_get; t_rulesHave = 1;
	t_rulesV = 1u << RU_ORDERS | (bc_rule_want(BC_HOST_MODERN) & bc_rule_can(TRUE));   // the host locked Modern
	g_battleControls = BC_CLASSIC; g_bcSet = FALSE; g_bcOk = TRUE;                     // (your own: Classic)
	*(int *)0x0057c8fc = 2; *(BYTE *)0x004eac50 = 41; *(int *)0x0052af94 = 3;
	bc_sync();
	CHECK(bc_modern());
	t_bc_army();
	o_order = t_order_stub; g_ordOn = TRUE; ord_reset();
	g_ordNetSend = t_bcn_send; g_ordMask = t_bcn_mask; gp_mask = t_bcn_mask;
	mp_order_clear(); g_mpOrderSend = ord_mp_send;
	t_bcn_calls = t_bcn_masks = 0;
	((short *)0x00553100)[BC_SIDE] = 0;
	*(int *)0x0053f238 = 0; *(int *)0x00553c6c = 0; *(int *)0x0057a0cc = 0;

	// a box round a man of each group, let go (in multiplayer the game passes 0 then too: screen 41 again)
	t_bc_boxFigs[1] = t_bc_boxFigs[4] = 1;
	*(BYTE *)0x004eac50 = 42;
	h_bc_box(BC_SIDE, 0, 0, 0, 0, 0, 300, 300);   // held: live, nothing more
	CHECK_EQ(t_bcn_masks, 0);
	*(BYTE *)0x004eac50 = 41;
	h_bc_box(BC_SIDE, 0, 0, 0, 0, 0, 300, 300);   // let go
	for (int i = 1; i <= 5; i++) CHECK(t_bc_sel(i));   // whole groups
	CHECK_EQ(t_bc_selects, 0);                    // no regroup on this PC
	CHECK(t_bcn_masks >= 1);                      // the player's mask from the figures

	// right click on the ground: nothing carried out here, one message per group, one a frame
	*(int *)0x005651d0 = 1; *(BYTE *)0x004e6900 = 1;
	*(int *)0x00553f88 = 40; *(int *)0x00553f94 = 40; *(int *)0x005533b8 = 0;
	CHECK_EQ(h_right_click(), 1);
	CHECK_EQ(t_bc_orders, 0); CHECK_EQ(t_bcn_calls, 0); CHECK_EQ(mp_order_pending(), 2);
	for (int i = 1; i <= 5; i++) CHECK(t_bc_sel(i));   // still selected
	mp_order_frame();
	REQUIRE(t_bcn_calls == 1);
	CHECK_EQ(t_bcn_x[0], 36); CHECK_EQ(t_bcn_y[0], 40); CHECK_EQ(t_bcn_f[0], 0); CHECK_EQ(t_bcn_num[0], 1);
	for (int i = 1; i <= 3; i++) CHECK_EQ(t_bcn_sel[0][i], BC_SIDE);   // the message: group 5's men only
	CHECK_EQ(t_bcn_sel[0][4], 0); CHECK_EQ(t_bcn_sel[0][5], 0);
	for (int i = 1; i <= 5; i++) CHECK(t_bc_sel(i));   // your selection put back
	mp_order_frame();
	REQUIRE(t_bcn_calls == 2);
	CHECK_EQ(t_bcn_x[1], 45); CHECK_EQ(t_bcn_num[1], 2);
	CHECK_EQ(t_bcn_sel[1][1], 0); CHECK_EQ(t_bcn_sel[1][4], BC_SIDE);
	CHECK_EQ(*(int *)0x00553f14, 40);             // the game's mark where it goes, as before the sends

	// between two frames, the button messages alone: in the queue at once, and A's click after it replaces it
	{
		WNDPROC proc = g_gameProc;
		logic_steps_t steps = o_logic_steps;
		int calls = t_bcn_calls;
		o_logic_steps = t_gm_steps;
		*(BYTE *)0x004e6900 = 0;
		g_gameProc = t_gm_proc; gp_hover = t_gm_hover; t_gmReal = FALSE; g_remote = TRUE;
		*(int *)0x004ea180 = *(int *)0x004ea184 = 0;
		*(int *)0x004ea188 = *(int *)0x004eb274 = 640; *(int *)0x004ea18c = *(int *)0x004eac4c = 480;
		*(BYTE *)0x004eabc2 = 0;
		t_gm_button(TRUE, 100, 100);
		CHECK_EQ(t_bc_orders, 0); CHECK_EQ(t_bcn_calls, calls); CHECK_EQ(mp_order_pending(), 2);
		CHECK_EQ(g_mpo.q[0].facing, 0);
		CHECK(bc_char('a'));
		t_gm_button(FALSE, 300, 250);
		CHECK_EQ(mp_order_pending(), 2);
		CHECK_EQ(g_mpo.q[0].facing, ORD_ATTACK); CHECK_EQ(g_mpo.q[1].facing, ORD_ATTACK);
		mp_order_clear();
		for (int i = 1; i <= 5; i++) CHECK(t_bc_sel(i));
		h_logic_steps(); h_logic_steps();         // (two frames start: the click is over)
		o_logic_steps = steps;
		g_gameProc = proc; gp_hover = (void *)0x0047ed9b; g_remote = FALSE;
		*(BYTE *)0x004e6900 = 1; *(int *)0x005651d0 = 1;
	}

	// on an enemy: the target goes in the message
	*(int *)0x005533b8 = 6; *(int *)0x00553f88 = 40; *(int *)0x00553f94 = 30;
	h_right_click(); mp_order_frame(); mp_order_frame();
	REQUIRE(t_bcn_calls == 4);
	CHECK_EQ(t_bcn_t[2], 6); CHECK_EQ(t_bcn_t[3], 6); CHECK_EQ(t_bcn_x[2], 40); CHECK_EQ(t_bcn_y[3], 30);
	CHECK_EQ(*(int *)0x005533b8, 6);              // (put back)

	// paused: they wait, however long, then go
	*(int *)0x005533b8 = 0; *(int *)0x00553f88 = 20; *(int *)0x00553f94 = 20;
	*(int *)0x0053f238 = 1;
	h_right_click();
	for (int f = 0; f < MP_ORDER_TRIES + 10; f++) mp_order_frame();
	CHECK_EQ(t_bcn_calls, 4); CHECK_EQ(mp_order_pending(), 2);
	*(int *)0x0053f238 = 0;
	mp_order_frame(); mp_order_frame();
	CHECK_EQ(t_bcn_calls, 6);

	// the letters: the new orders as messages too, nothing carried out here
	CHECK(bc_char('h'));
	CHECK(!g_ord[5].hold);
	mp_order_frame(); mp_order_frame();
	REQUIRE(t_bcn_calls == 8);
	CHECK_EQ(t_bcn_f[6], ORD_HOLD); CHECK_EQ(t_bcn_f[7], ORD_HOLD);
	CHECK(bc_char('l'));                          // L: the game's own line, formation 1
	mp_order_frame(); mp_order_frame();
	CHECK_EQ(t_bcn_calls, 10); CHECK_EQ(t_bcn_f[0], 1); CHECK_EQ(t_bcn_f[1], 1);
	t_rulesV &= ~(1u << RU_ORDERS);               // not every PC runs this DLL: no new orders, the game's still go
	CHECK(bc_char('s'));
	CHECK_EQ(mp_order_pending(), 0);
	CHECK(bc_char('c'));
	CHECK_EQ(mp_order_pending(), 2);
	mp_order_clear();
	t_rulesV |= 1u << RU_ORDERS;

	// the order message carried out: the game's own select for the sender on every PC, never Modern's
	t_bc_selects = 0;
	h_select(BC_SIDE);
	CHECK_EQ(t_bc_selects, 1);

	// the side panel's list: a left press on a man takes his whole group off, on this PC (not the game's message)
	BYTE both[0x51] = { 0 }; both[5] = both[6] = 1;
	bc_apply(both, TRUE);
	*(int *)0x00553078 = 5;                       // five selected: the list's first slots
	int *rc = (int *)(0x004d31f4 + 3 * 0x1c);     // the fourth slot: figure 4 (group 6)
	rc[0] = 500; rc[1] = 100; rc[2] = 30; rc[3] = 20;
	*(int *)0x004e65fc = 510; *(int *)0x004e65f4 = 105;
	*(BYTE *)0x004e6900 = 0; *(BYTE *)0x004eafb4 = 1;
	t_calls = 0;
	CHECK_EQ(h_right_click(), 1);
	CHECK_EQ(t_calls, 0);                         // the game's own (its message 0x42) not called
	CHECK(t_bc_sel(1) && t_bc_sel(3)); CHECK(!t_bc_sel(4) && !t_bc_sel(5));
	CHECK_EQ(*(int *)0x0056d5d0, 4);
	*(int *)0x004e65fc = 10;                      // a press on no man's slot: nothing
	CHECK_EQ(h_right_click(), 0);
	CHECK(t_bc_sel(1));
	memset(rc, 0, 16); *(BYTE *)0x004eafb4 = 0; *(int *)0x00553078 = 0;

	// Esc deselects, and the mask follows
	int masks = t_bcn_masks;
	CHECK(bc_key(VK_ESCAPE, FALSE));
	CHECK(!t_bc_sel(1)); CHECK(t_bcn_masks > masks);

	*(int *)0x0057c8fc = 0; bc_sync();
	MP_SESSION = 0; g_rulesGet = NULL; g_battleControls = own;
	g_ordNetSend = (ord_net_t)0x0043eda0; g_ordMask = (ord_mask_t)0x00479276; gp_mask = (void *)0x00479276;
	ord_reset();
	o_order = keepOrder; g_ordOn = keepOn;
	t_bc_end();
}

TEST(controls_modern_double_click_selects_that_kind_on_the_screen)
{
	t_bc_battle(TRUE);
	t_bc_army();
	FIG(4)[0x12] = FIG(5)[0x12] = 1;              // group 6: the same kind as 5's men
	t_unit(7, BC_SIDE, 30, 12, 8); FIG(7)[0x12] = 3; GRP_B(8, 2) = 1;   // group 8: another kind
	t_unit(8, BC_SIDE, 70, 70, 9); GRP_B(9, 2) = 1;                     // group 9: 5's kind, off the screen
	g_bcViewC = 0; g_bcViewR = 0; g_bcViewW = 40; g_bcViewH = 30;
	t_bc_boxFigs[2] = 1;
	*(int *)0x00553f90 = 2;
	h_bc_box(BC_SIDE, 1, 0, 0, 100, 100, 116, 116);   // a click on a man of 5
	CHECK(t_bc_sel(1) && !t_bc_sel(4));
	bc_press(FALSE);
	h_bc_box(BC_SIDE, 1, 0, 0, 100, 100, 116, 116);   // and again at once
	CHECK(t_bc_sel(1) && t_bc_sel(4) && t_bc_sel(5));
	CHECK(!t_bc_sel(7));                          // not another kind
	CHECK(!t_bc_sel(8));                          // nor off the screen
	bc_press(FALSE);
	h_bc_box(BC_SIDE, 1, 0, 0, 100, 100, 116, 116);   // a third click: one group again
	CHECK(t_bc_sel(1) && !t_bc_sel(4));
	t_bc_end();
}

TEST(controls_modern_f2_selects_the_whole_army_and_groups_form_up)
{
	t_bc_battle(TRUE);
	t_bc_army();
	g_fixGroupMove = TRUE;
	memset(g_grSelected, 0, sizeof g_grSelected);
	GRP_S(5, 0x14) = 0; GRP_S(6, 0x14) = 0; GRP_B(5, 0x01) = GRP_B(6, 0x01) = 1;
	CHECK(bc_key(VK_F2, FALSE));
	for (int i = 1; i <= 5; i++) CHECK(t_bc_sel(i));
	CHECK(!t_bc_sel(6));                          // not the enemy
	CHECK_EQ(t_bc_selects, 0);                    // two groups: no regroup ...
	CHECK_EQ(GRP_S(5, 0x14), 20); CHECK_EQ(GRP_S(6, 0x14), 20);   // ... but each gets the re-form timer
	CHECK(g_grSelected[5] && g_grSelected[6]);
	CHECK(bc_key(VK_F2, TRUE));                   // (repeats: nothing more)
	t_bc_end();
	t_bc_battle(FALSE);
	CHECK(!bc_key(VK_F2, FALSE));                 // Classic: the game's F2
	g_fixGroupMove = FALSE;
	t_bc_end();
}

TEST(controls_modern_marks_in_the_hd_layer)
{
	t_bc_battle(TRUE);
	t_bc_army();
	BYTE g5[0x51] = { 0 }; g5[5] = 1;
	bc_apply(g5, TRUE);
	FIG(6)[0x0a] |= BC_BIT;                       // (an enemy with the highlight too)
	*(int *)0x004e657c = 3; *(int *)0x004e6580 = 4; *(int *)0x004e6558 = 10; *(int *)0x004e6554 = 24;
	h_bc_draw();                                  // the battlefield's draw: the view noted
	CHECK_EQ(g_bcViewC, 3); CHECK_EQ(g_bcBaseX, 10);
	*(int *)0x00591524 = 100; *(int *)0x00591528 = 60;
	h_bc_bar(2); h_bc_bar(6); h_bc_bar(4);         // a selected man of yours, the enemy, one not selected
	REQUIRE(g_bcFigN == 1);
	CHECK_EQ(g_bcFigX[0], 100 + *(int *)(0x004e4030 + (signed char)FIG(2)[0x18] * 0x88 + (signed char)FIG(2)[0x32] * 8));
	h_bc_draw();                                  // the next draw starts a new list
	CHECK_EQ(g_bcFigN, 0);
	// a ring in the sprite layer, and the pixels as they were after it
	DWORD *lay = calloc((size_t)4 * MAX_W * GAME_H, sizeof(DWORD)); BYTE *sh = calloc(MAX_W * GAME_H, 1), *va = calloc(MAX_W * GAME_H, 1);
	BYTE *fb = calloc(640 * 480, 1);
	REQUIRE(lay && sh && va && fb);
	DWORD *l0 = g_sprLayer; BYTE *s0 = g_sprShadow, *v0 = g_sprValid;
	g_sprLayer = lay; g_sprShadow = sh; g_sprValid = va;
	PALETTEENTRY pe[256] = { { 0 } };
	int hx = 200, hy = 103;                       // a pixel on the ring's front (its middle 200,100, 3 pixels down)
	DWORD *q = lay + (size_t)(2 * hy) * (2 * MAX_W) + 2 * hx;
	q[0] = 0x123456; va[hy * MAX_W + hx] = 1; sh[hy * MAX_W + hx] = 0;   // an HD pixel there
	g_bcMkN = 0; g_bcMkBt = FALSE;
	bc_ring(FALSE, fb, 640, 0, 0, 200, 100, 17, 7, TRUE, 0xf0d050, 0, 24, 478, 480, pe);
	CHECK(g_bcMkN > 10);
	CHECK(q[0] != 0x123456);                      // inked
	int top = 0;                                  // the back half (behind his legs) left alone
	for (int i = 0; i < g_bcMkN; i++) if (g_bcMkFy[i] < 98) top++;
	CHECK_EQ(top, 0);
	int fx0 = g_bcMkFx[0], fy0 = g_bcMkFy[0];
	CHECK(fx0 != hx || fy0 != hy);
	CHECK_EQ(va[fy0 * MAX_W + fx0], 1);
	bc_marks_clear();
	CHECK_EQ(q[0], 0x123456);                     // put back
	CHECK_EQ(va[hy * MAX_W + hx], 1);
	CHECK_EQ(va[fy0 * MAX_W + fx0], 0);           // (and the ones it made valid, invalid again)
	g_sprLayer = l0; g_sprShadow = s0; g_sprValid = v0;
	free(lay); free(sh); free(va); free(fb);
	bc_mark_order(40, 30, TRUE);                  // an order's rings: one per group, a new order replaces them
	bc_mark_order(41, 30, TRUE);
	CHECK_EQ(g_bcOrdN, 2);
	t_bc_end();
}

/* Two rings that cross: cleared, every pixel is what it was before them (they were put back first drawn first, and a trace of the first one stayed). */
TEST(bc_rings_that_cross_leave_no_trace)
{
	enum { X0 = 150, X1 = 260, Y0 = 80, Y1 = 130 };
	static BYTE fb[640 * 480]; static PALETTEENTRY pe[256];
	static DWORD was[Y1 - Y0][X1 - X0][4];
	DWORD *l0 = g_sprLayer, *lay = calloc((size_t)4 * MAX_W * GAME_H, sizeof(DWORD)); BYTE *s0 = g_sprShadow, *v0 = g_sprValid, *ms = calloc(MAX_W * GAME_H, 1), *mv = calloc(MAX_W * GAME_H, 1);
	REQUIRE(lay && ms && mv);
	g_sprLayer = lay; g_sprShadow = ms; g_sprValid = mv;
	memset(fb, 7, sizeof fb); memset(pe, 0, sizeof pe); pe[7].peGreen = 90;
	DWORD *q[4]; BYTE *sh, *va; int both = 0, bad = 0;
	for (int y = Y0; y < Y1; y++) for (int x = X0; x < X1; x++) {
		CHECK(bc_mk_at(FALSE, x, y, q, &sh, &va));
		for (int b = 0; b < 4; b++) *q[b] = was[y - Y0][x - X0][b] = (DWORD)(x * 977 + y * 131 + b);
		*sh = 7; *va = 1;
	}
	g_bcMkN = 0; g_bcMkBt = FALSE;
	bc_ring(FALSE, fb, 640, 0, 0, 200, 100, 34, 14, FALSE, 0xf0d050, 0, 24, 478, 480, pe);
	int first = g_bcMkN;
	bc_ring(FALSE, fb, 640, 0, 0, 212, 103, 34, 14, FALSE, 0xd04030, 0, 24, 478, 480, pe);
	for (int i = first; i < g_bcMkN; i++) for (int k = 0; k < first; k++) both += g_bcMkFx[i] == g_bcMkFx[k] && g_bcMkFy[i] == g_bcMkFy[k];
	CHECK(both > 0);
	bc_marks_clear();
	for (int y = Y0; y < Y1; y++) for (int x = X0; x < X1; x++) {
		bc_mk_at(FALSE, x, y, q, &sh, &va);
		for (int b = 0; b < 4; b++) bad += *q[b] != was[y - Y0][x - X0][b];
	}
	CHECK_EQ(bad, 0);
	g_sprLayer = l0; g_sprShadow = s0; g_sprValid = v0;
	free(lay); free(ms); free(mv);
}

TEST(controls_modern_right_drag_lines_the_groups_up)
{
	t_bc_battle(TRUE);
	t_bc_army();
	BYTE both[0x51] = { 0 }; both[5] = both[6] = 1;
	bc_apply(both, TRUE);
	*(int *)0x005651d0 = 1;
	*(int *)0x00553f88 = 50; *(int *)0x00553f94 = 40;   // the right button down at 50,40 ...
	bc_press(TRUE);
	*(int *)0x00553f88 = 30; *(int *)0x00553f94 = 44;   // ... let go at 30,44
	*(BYTE *)0x004e6900 = 1;
	h_right_click();
	REQUIRE(t_bc_orders == 2);
	// group 6 (east of 5) takes the east end, 5 the west: neither crosses the other's way
	CHECK_EQ(t_bc_og[0], 5); CHECK_EQ(t_bc_ox[0], 30); CHECK_EQ(t_bc_oy[0], 44);
	CHECK_EQ(t_bc_og[1], 6); CHECK_EQ(t_bc_ox[1], 50); CHECK_EQ(t_bc_oy[1], 40);
	CHECK(!g_bcDrag);

	t_unit(7, BC_SIDE, 15, 10, 8); GRP_B(8, 2) = 1;      // three groups: one in the middle
	BYTE three[0x51] = { 0 }; three[5] = three[6] = three[8] = 1;
	bc_apply(three, TRUE);
	t_bc_orders = 0;
	*(int *)0x00553f88 = 30; *(int *)0x00553f94 = 40; bc_press(TRUE);
	*(int *)0x00553f88 = 50; h_right_click();
	REQUIRE(t_bc_orders == 3);
	CHECK_EQ(t_bc_ox[0], 30); CHECK_EQ(t_bc_ox[1], 50); CHECK_EQ(t_bc_ox[2], 40);   // groups 5, 6, 8
	for (int k = 0; k < 3; k++) CHECK_EQ(t_bc_oy[k], 40);

	t_bc_orders = 0;                                     // a short drag is a click: places kept
	bc_apply(both, TRUE);
	*(int *)0x00553f88 = 40; bc_press(TRUE);
	*(int *)0x00553f88 = 41; h_right_click();
	REQUIRE(t_bc_orders == 2);
	CHECK_EQ(t_bc_ox[0], 37); CHECK_EQ(t_bc_ox[1], 46);
	t_bc_end();
}

TEST(controls_modern_side_panel_and_target_tolerance)
{
	t_bc_battle(TRUE);
	t_bc_army();
	BYTE both[0x51] = { 0 }; both[5] = both[6] = 1;
	bc_apply(both, TRUE);
	*(BYTE *)0x004e6900 = 0; *(BYTE *)0x004eafb4 = 1;   // a left press on the side panel's list ...
	*(int *)0x0056d5d0 = 4;                             // ... on a man of group 6
	o_right_click = t_bc_int;                           // (the game's: it took him off and says so)
	CHECK_EQ(h_right_click(), 7);
	CHECK(t_bc_sel(1) && t_bc_sel(2) && t_bc_sel(3));
	CHECK(!t_bc_sel(4) && !t_bc_sel(5));                // his whole group off
	*(BYTE *)0x004eafb4 = 0;

	CHECK_EQ(bc_target(40, 30), 6);                     // the enemy on the cell
	CHECK_EQ(bc_target(40, 29), 6);                     // a click on his upper half: the cell above his
	CHECK_EQ(bc_target(40, 31), 0);
	CHECK_EQ(bc_target(11, 9), 0);                      // never one of yours
	FIG(6)[0x31] = ST_DYING;
	CHECK_EQ(bc_target(40, 30), 0);                     // nor a dying man
	*(int *)0x005533b8 = 6;
	CHECK_EQ(bc_target(1, 1), 6);                       // the game's own target first

	InterlockedExchange(&g_wasd, 1);                    // a scroll key held as the battle ends: let go
	*(int *)0x0057c8fc = 0; bc_sync();
	CHECK_EQ(g_wasd, 0);
	t_bc_end();
}
