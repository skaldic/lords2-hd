/* t_qty.c - typed numbers and Shift/Ctrl clicks for the game's arrow quantity selectors. Our own code. Included by
 * tests.c. */

/* A made-up selector: a value from lo to hi, moved by step a click (the send-supplies screen moves 10 a click while
 * the other side holds 11 or more, the way t_fake_supply does). */
typedef struct { int v, lo, hi, step, calls; BOOL supply; int other; } t_fake_qty;
static int t_fake_read(void *c) { return ((t_fake_qty *)c)->v; }
static void t_fake_step(void *c, int dir)
{
	t_fake_qty *q = c;
	q->calls++;
	if (q->supply) {   // as FUN_0043b1ca/0043b27a: the side giving holds 11 or more: 10 move, else 1
		int *from = dir > 0 ? &q->other : &q->v, *to = dir > 0 ? &q->v : &q->other;
		int n = *from >= 11 ? 10 : *from > 0 ? 1 : 0;
		*from -= n; *to += n;
		return;
	}
	q->v += dir * q->step;
	if (q->v > q->hi) q->v = q->hi;
	if (q->v < q->lo) q->v = q->lo;
}

TEST(qty_steps_to_a_typed_number_both_ways)
{
	t_fake_qty q = { 0, -100, 2000, 1 };
	CHECK_EQ(qty_step_to(1542, t_fake_read, t_fake_step, &q, 100000), 1542);
	CHECK_EQ(q.v, 1542);
	CHECK_EQ(q.calls, 1542);
	CHECK_EQ(qty_step_to(-40, t_fake_read, t_fake_step, &q, 100000), -40);
	CHECK_EQ(q.v, -40);
}

/* A number past the game's own limit stops at the limit: the game's step stops changing the value. */
TEST(qty_stops_at_the_games_limit)
{
	t_fake_qty q = { 5, 0, 120, 1 };
	CHECK_EQ(qty_step_to(9999, t_fake_read, t_fake_step, &q, 100000), 120);
	CHECK_EQ(q.calls, 116);   // 115 steps up, one that changed nothing
	CHECK_EQ(qty_step_to(-3, t_fake_read, t_fake_step, &q, 100000), 0);
}

/* Steps bigger than one (a letter's gift of gold: 10 crowns a click) can't land on every number: it stops at the
 * nearest the game's own clicks reach. */
TEST(qty_big_steps_stop_at_the_nearest_reachable_number)
{
	t_fake_qty q = { 0, 0, 500, 10 };
	CHECK_EQ(qty_step_to(23, t_fake_read, t_fake_step, &q, 100000), 20);   // 10, 20, 30 is further: back to 20
	t_fake_qty r = { 0, 0, 500, 10 };
	CHECK_EQ(qty_step_to(27, t_fake_read, t_fake_step, &r, 100000), 30);
	t_fake_qty s = { 0, 0, 0, 0, 0, TRUE, 50 };
	CHECK_EQ(qty_step_to(45, t_fake_read, t_fake_step, &s, 100000), 45);   // supplies: 40, then the last 10 one by one
	CHECK_EQ(s.v + s.other, 50);                                             // nothing lost on the way
}

/* A runaway selector (a value the steps never settle on) ends after the step limit. */
TEST(qty_step_limit_ends_a_runaway)
{
	t_fake_qty q = { 0, -1000000, 1000000, 1 };
	CHECK_EQ(qty_step_to(500000, t_fake_read, t_fake_step, &q, 1000), 1000);
	CHECK_EQ(q.calls, 1000);
}

/* Editing, as in a text box: typing replaces the selection; up to 7 digits; a minus only first, and only where the
 * number goes below 0. */
static void t_buf(QtyBuf *b, const char *s, int caret, int anchor) { qty_buf_set(b, s); b->caret = caret; b->anchor = anchor; }
TEST(qty_edit_typing_replaces_the_selection)
{
	QtyBuf b = { 0 };
	CHECK(qty_buf_insert(&b, '1', FALSE)); CHECK(qty_buf_insert(&b, '5', FALSE));
	CHECK(strcmp(b.s, "15") == 0); CHECK_EQ(b.caret, 2);
	t_buf(&b, "1542", 4, 0);                      // all selected
	CHECK(qty_buf_insert(&b, '9', FALSE));
	CHECK(strcmp(b.s, "9") == 0); CHECK_EQ(b.caret, 1); CHECK_EQ(b.anchor, 1);
	t_buf(&b, "1542", 1, 3);                      // "54" selected
	CHECK(qty_buf_insert(&b, '0', FALSE));
	CHECK(strcmp(b.s, "102") == 0); CHECK_EQ(b.caret, 2);
	t_buf(&b, "1234567", 7, 7);
	CHECK(!qty_buf_insert(&b, '8', FALSE));       // 7 digits at most
	CHECK(strcmp(b.s, "1234567") == 0);
	CHECK(!qty_buf_insert(&b, 'x', FALSE));
}

TEST(qty_edit_minus_only_first)
{
	QtyBuf b = { 0 };
	t_buf(&b, "25", 0, 0);
	CHECK(!qty_buf_insert(&b, '-', FALSE));       // not at this selector
	CHECK(qty_buf_insert(&b, '-', TRUE));
	CHECK(strcmp(b.s, "-25") == 0);
	b.caret = b.anchor = 3;
	CHECK(!qty_buf_insert(&b, '-', TRUE));        // a second, or not first
	b.caret = b.anchor = 0;
	CHECK(!qty_buf_insert(&b, '1', TRUE));        // nothing before the minus
	t_buf(&b, "-1234567", 8, 8);
	CHECK(!qty_buf_insert(&b, '8', TRUE));        // the minus doesn't count among the 7
}

/* The caret: Left, Right, Home, End; Ctrl jumps between the minus and the digits; Shift selects; Left or Right with
 * a selection goes to its start or end. */
TEST(qty_edit_caret_moves_and_selects)
{
	QtyBuf b = { 0 };
	t_buf(&b, "-1234", 5, 5);
	qty_buf_key(&b, QE_LEFT, FALSE); CHECK_EQ(b.caret, 4); CHECK_EQ(b.anchor, 4);
	qty_buf_key(&b, QE_WORD_LEFT, FALSE); CHECK_EQ(b.caret, 1);
	qty_buf_key(&b, QE_WORD_LEFT, FALSE); CHECK_EQ(b.caret, 0);
	qty_buf_key(&b, QE_WORD_LEFT, FALSE); CHECK_EQ(b.caret, 0);
	qty_buf_key(&b, QE_WORD_RIGHT, FALSE); CHECK_EQ(b.caret, 1);
	qty_buf_key(&b, QE_WORD_RIGHT, TRUE); CHECK_EQ(b.caret, 5); CHECK_EQ(b.anchor, 1);   // Ctrl+Shift: selects
	qty_buf_key(&b, QE_LEFT, FALSE); CHECK_EQ(b.caret, 1); CHECK_EQ(b.anchor, 1);         // to the selection's start
	qty_buf_key(&b, QE_END, TRUE); qty_buf_key(&b, QE_RIGHT, FALSE); CHECK_EQ(b.caret, 5); CHECK_EQ(b.anchor, 5);
	qty_buf_key(&b, QE_HOME, TRUE); CHECK_EQ(b.caret, 0); CHECK_EQ(b.anchor, 5);
	qty_buf_key(&b, QE_RIGHT, FALSE); CHECK_EQ(b.caret, 5);
	qty_buf_key(&b, QE_RIGHT, FALSE); CHECK_EQ(b.caret, 5);                               // stays at the end
	qty_buf_key(&b, QE_ALL, FALSE); CHECK_EQ(b.anchor, 0); CHECK_EQ(b.caret, 5);
}

/* Backspace and Delete: a character, or the selection; with Ctrl, to the minus or the end of the digits. */
TEST(qty_edit_backspace_and_delete)
{
	QtyBuf b = { 0 };
	t_buf(&b, "1542", 2, 2);
	qty_buf_key(&b, QE_BACK, FALSE); CHECK(strcmp(b.s, "142") == 0); CHECK_EQ(b.caret, 1);
	qty_buf_key(&b, QE_DEL, FALSE); CHECK(strcmp(b.s, "12") == 0); CHECK_EQ(b.caret, 1);
	b.caret = b.anchor = 0;
	qty_buf_key(&b, QE_BACK, FALSE); CHECK(strcmp(b.s, "12") == 0);                     // nothing before
	t_buf(&b, "-1234", 4, 2);
	qty_buf_key(&b, QE_DEL, FALSE); CHECK(strcmp(b.s, "-14") == 0); CHECK_EQ(b.caret, 2);  // the selection
	t_buf(&b, "-1234", 3, 3);
	qty_buf_key(&b, QE_WORD_BACK, FALSE); CHECK(strcmp(b.s, "-34") == 0); CHECK_EQ(b.caret, 1);
	qty_buf_key(&b, QE_WORD_DEL, FALSE); CHECK(strcmp(b.s, "-") == 0);
	qty_buf_key(&b, QE_WORD_BACK, FALSE); CHECK(strcmp(b.s, "") == 0); CHECK_EQ(b.n, 0);
}

/* The number held: none while empty or a lone minus. */
TEST(qty_edit_value)
{
	QtyBuf b = { 0 };
	int v = 99;
	CHECK(!qty_buf_value(&b, &v));
	qty_buf_set(&b, "-");
	CHECK(!qty_buf_value(&b, &v));
	qty_buf_set(&b, "-30");
	CHECK(qty_buf_value(&b, &v)); CHECK_EQ(v, -30);
	qty_buf_set(&b, "007");
	CHECK(qty_buf_value(&b, &v)); CHECK_EQ(v, 7);
}

/* ---- the selectors on made-up screens: the game's button tables and a stand-in for its arrow functions ---- */
static void t_button(DWORD table, int i, int x, int y, int size, DWORD fn, int arg1)
{
	BYTE *e = (BYTE *)table + i * 24;
	memset(e, 0, 24);
	*(short *)e = (short)x; *(short *)(e + 2) = (short)y; *(short *)(e + 6) = (short)size;
	*(DWORD *)(e + 8) = fn; e[0xf] = 4; *(int *)(e + 0x10) = arg1;
}
#define T_MOUSE(x, y) (*(int *)0x004e65fc = (x), *(int *)0x004e65f4 = (y))
static int t_qcalls, t_qmsgs, t_qmsg, t_qmsgTo, t_qhold;
/* What the game's functions do to its memory, for the ones the selectors call. */
static void __cdecl t_qty_game(DWORD fn, int arg)
{
	int pl = *(int *)0x0057c8cc, cty = *(int *)0x0057c93c, row = *(int *)0x0059154c;
	int *q = (int *)0x00554170;
	t_qcalls++;
	if (*(int *)0x00591554) t_qhold++;
	switch (fn) {
	case 0x00435339: *q += 1; if (*q > *(int *)0x0057a0fc) *q = *(int *)0x0057a0fc; break;   // merchant up
	case 0x0043543d: *q -= 1; if (*q < *(int *)0x0053e9e4) *q = *(int *)0x0053e9e4; break;   // merchant down
	case 0x00437d65: case 0x00437e9e: {   // army division: left takes from the right column, right the other way
		int *l = (int *)(0x0053f6a0 + pl * 0x80 + row * 0x10), *r = l + 1;
		int *from = fn == 0x00437d65 ? r : l, *to = fn == 0x00437d65 ? l : r;
		if (*from) { (*from)--; (*to)++; }
		break;
	}
	case 0x0043b1ca: case 0x0043b27a: {   // supplies: left takes from the right, right the other way; 10 while the
		int *l = (int *)(0x005678c0 + pl * 0x18 + row * 8), *r = l + 1;   // giving side holds 11 or more, else 1
		int *from = fn == 0x0043b1ca ? r : l, *to = fn == 0x0043b1ca ? l : r;
		int n = *from >= 11 ? 10 : *from > 0 ? 1 : 0;
		*from -= n; *to += n;
		break;
	}
	case 0x0043aa83: { BYTE *t = (BYTE *)(0x0053fa69 + arg * 0x300); if (*t < 50) (*t)++; break; }   // tax up (county)
	case 0x0043ab25: { BYTE *t = (BYTE *)(0x0053fa69 + arg * 0x300); if (*t) (*t)--; break; }        // tax down
	}
	(void)cty;
}
/* The game's message sender, FUN_0043eda0(type, to): to 0 = every player. */
static void __cdecl t_qty_send(int type, int to) { t_qmsgs++; t_qmsg = type; t_qmsgTo = to; }
static char t_clip[32];
static int t_clip_get(char *s, int n) { lstrcpynA(s, t_clip, n); return lstrlenA(s); }
static void t_clip_set(const char *s) { lstrcpynA(t_clip, s, sizeof t_clip); }
static void t_qty_setup(void)
{
	g_qtyCall = t_qty_game;
	g_qtySend = t_qty_send;
	g_qtyClipGet = t_clip_get; g_qtyClipSet = t_clip_set;
	g_qtyOn = TRUE;
	qty_cancel();
	t_qcalls = t_qmsgs = t_qmsg = t_qhold = 0;
	t_qmsgTo = -1;
	*(int *)0x00553030 = 0;   // single player
}

TEST(qty_modifier_clicks_count_ten_hundred_thousand)
{
	CHECK_EQ(qty_mult(FALSE, FALSE), 1);
	CHECK_EQ(qty_mult(TRUE, FALSE), 10);
	CHECK_EQ(qty_mult(FALSE, TRUE), 100);
	CHECK_EQ(qty_mult(TRUE, TRUE), 1000);
}

/* The merchant (screen 12): its field sits on the number the game draws at 96,224 (FUN_0041635f), left of the arrows
 * (table 0x4dd838, 0x30,0x50 off: 144,216). */
TEST(qty_merchant_field_sits_on_the_number)
{
	t_qty_setup();
	SCREEN_ID = 0x0c;
	*(int *)0x00553f58 = 6;
	t_button(0x004dd838, 0, 96, 136, 0x18, 0x00435339, 0);
	t_button(0x004dd838, 1, 120, 136, 0x18, 0x0043543d, 0);
	QtyField f;
	REQUIRE(qty_field_at(100, 230, &f));
	CHECK_EQ(f.hit.sel->kind, QK_MERCHANT);
	CHECK_EQ(f.r.left, 92); CHECK_EQ(f.r.top, 221); CHECK_EQ(f.r.right, 140); CHECK_EQ(f.r.bottom, 240);
	CHECK(qty_field_at(139, 239, &f));     // its last pixel
	CHECK(!qty_field_at(140, 230, &f));    // one past it
	CHECK(!qty_field_at(150, 220, &f));    // the arrows aren't the field
	QtyField all[8];
	CHECK_EQ(qty_fields(all, 8), 1);       // one field, though two arrows
	SCREEN_ID = 0x0d;
	CHECK(!qty_field_at(100, 230, &f));    // another screen
}

/* A typed 1542 at the merchant: 1542 clicks of the up arrow, each a fresh click (hold counter 0: steps of one). */
TEST(qty_merchant_typed_number_clicks_the_games_arrow)
{
	t_qty_setup();
	SCREEN_ID = 0x0c;
	*(int *)0x00553f58 = 6;
	t_button(0x004dd838, 0, 96, 136, 0x18, 0x00435339, 0);
	t_button(0x004dd838, 1, 120, 136, 0x18, 0x0043543d, 0);
	*(int *)0x00554170 = 0; *(int *)0x0057a0fc = 5000; *(int *)0x0053e9e4 = -300;
	*(int *)0x00591554 = 40;   // left from a held arrow
	QtyField f;
	REQUIRE(qty_field_at(100, 230, &f));
	QtyHit h = f.hit;
	CHECK_EQ(qty_set(&h, 1542), 1542);
	CHECK_EQ(*(int *)0x00554170, 1542);
	CHECK_EQ(t_qhold, 0);
	CHECK_EQ(qty_set(&h, -9999), -300);    // selling: down to the game's limit
	CHECK_EQ(t_qmsgs, 0);
}

/* Splitting an army (screen 17): two numbers a row (FUN_00419354: at 216 and 392, the row's y + 8), a field on each.
 * The last row moves all at once and takes no number. */
TEST(qty_army_division_has_a_field_on_each_column)
{
	t_qty_setup();
	SCREEN_ID = 0x11;
	*(int *)0x0055321c = 18;
	*(int *)0x0057c8cc = 1;
	for (int r = 0; r < 8; r++) {
		t_button(0x004dd388, 2 + 2 * r, 256, 120 + 32 * r, 0x18, 0x00437d65, r);
		t_button(0x004dd388, 3 + 2 * r, 288, 120 + 32 * r, 0x18, 0x00437e9e, r);
	}
	int *l = (int *)(0x0053f6a0 + 1 * 0x80 + 2 * 0x10), *r = l + 1;
	*l = 100; *r = 0;
	QtyField f;
	REQUIRE(qty_field_at(220, 128 + 64 + 4, &f));   // row 2, the left number
	CHECK_EQ(f.hit.sel->kind, QK_DIVISION_L);
	CHECK_EQ(f.hit.arg, 2);
	CHECK_EQ(qty_set(&f.hit, 60), 60);
	CHECK_EQ(*l, 60); CHECK_EQ(*r, 40);
	REQUIRE(qty_field_at(396, 128 + 64 + 4, &f));   // row 2, the right number
	CHECK_EQ(f.hit.sel->kind, QK_DIVISION_R);
	CHECK_EQ(qty_set(&f.hit, 75), 75);
	CHECK_EQ(*l, 25); CHECK_EQ(*r, 75);
	CHECK(!qty_field_at(220, 128 + 7 * 32 + 4, &f));   // row 7
	QtyField all[32];
	CHECK_EQ(qty_fields(all, 32), 14);                 // rows 0 to 6, two each
}

/* Tax (screen 21): stepped by the game's own tax change; in a multiplayer game one message at the end, not one a
 * step (the message holds the rate itself, and the game sleeps 3 ms between messages). */
TEST(qty_tax_sends_one_message_in_multiplayer)
{
	t_qty_setup();
	SCREEN_ID = 0x15;
	*(int *)0x0057c93c = 4;
	t_button(0x004dd790, 0, 192, 162, 0x18, 0x0043aa32, 0);
	t_button(0x004dd790, 1, 224, 162, 0x18, 0x0043aad5, 0);
	BYTE *tax = (BYTE *)(0x0053fa69 + 4 * 0x300);
	*tax = 8;
	QtyField f;
	REQUIRE(qty_field_at(260, 170, &f));   // the rate, drawn at 256,168 (FUN_0041152f)
	QtyHit h = f.hit;
	CHECK_EQ(qty_set(&h, 30), 30);
	CHECK_EQ(*tax, 30);
	CHECK_EQ(t_qmsgs, 0);                  // single player: no message
	*(int *)0x00553030 = 1;
	CHECK_EQ(qty_set(&h, 99), 50);         // the game's top rate
	CHECK_EQ(t_qmsgs, 1);
	CHECK_EQ(t_qmsg, 0x23);
	CHECK_EQ(t_qmsgTo, 0);                 // to every player, as the game's arrow (FUN_0043aa32: FUN_0043eda0(0x23, 0))
	t_qmsgs = 0;
	CHECK_EQ(qty_set(&h, 50), 50);         // nothing changed: nothing sent
	CHECK_EQ(t_qmsgs, 0);
}

/* Shift on a merchant arrow: the game's click and 9 more. */
TEST(qty_shift_click_repeats_the_arrow)
{
	t_qty_setup();
	SCREEN_ID = 0x0c;
	*(int *)0x00553f58 = 6;
	t_button(0x004dd838, 0, 96, 136, 0x18, 0x00435339, 0);
	*(int *)0x00554170 = 1; *(int *)0x0057a0fc = 5000;   // the game's own click already made it 1
	qty_more_clicks((BYTE *)0x004dd838, 0, 10);
	CHECK_EQ(*(int *)0x00554170, 10);
	CHECK_EQ(t_qcalls, 9);
}

/* Sending supplies (screen 24): an arrow moves 10 while the side it takes from holds 11 or more, so clicking straight
 * at a number stepped over it (9 typed from 0 of 15 gave 3, 23 from 0 of 100 gave 20). Every number in 0 .. the total
 * is reached now, from any start, on either side, and nothing is lost on the way. */
static void t_qty_supplies(int row, int left, int right)   // the screen, its 3 rows' arrows; the row's two numbers
{
	t_qty_setup();
	SCREEN_ID = 0x18;
	*(int *)0x0057c8cc = 0;
	for (int r = 0; r < 3; r++) {
		t_button(0x004dd538, 2 * r, 120, 262 + 18 * r, 16, 0x0043b1ca, r);
		t_button(0x004dd538, 2 * r + 1, 300, 262 + 18 * r, 16, 0x0043b27a, r);
	}
	int *pair = (int *)(0x005678c0 + row * 8);
	pair[0] = left; pair[1] = right;
}
TEST(qty_supplies_reach_every_typed_number)
{
	QtyField fl, fr;
	t_qty_supplies(1, 0, 15);
	REQUIRE(qty_field_at(160, 265 + 18 + 5, &fl)); CHECK_EQ(fl.hit.sel->kind, QK_SUPPLY_L); CHECK_EQ(fl.hit.arg, 1);
	REQUIRE(qty_field_at(340, 265 + 18 + 5, &fr)); CHECK_EQ(fr.hit.sel->kind, QK_SUPPLY_R);
	int *pair = (int *)(0x005678c0 + 8);
	CHECK_EQ(qty_set(&fl.hit, 9), 9); CHECK_EQ(pair[0], 9); CHECK_EQ(pair[1], 6);
	pair[0] = 0; pair[1] = 100;
	CHECK_EQ(qty_set(&fl.hit, 23), 23); CHECK_EQ(pair[1], 77);
	CHECK_EQ(qty_set(&fr.hit, 41), 41); CHECK_EQ(pair[0], 59);   // the right number typed
	CHECK_EQ(qty_set(&fl.hit, 500), 100);                        // more than there is: all of it
	CHECK_EQ(qty_set(&fl.hit, -5), 0);
	static const int totals[] = { 0, 1, 5, 10, 11, 12, 15, 19, 20, 21, 29, 50, 101, 237 };
	int wrong = 0, lost = 0, cases = 0;
	for (int t = 0; t < (int)(sizeof totals / sizeof *totals); t++) {
		int total = totals[t], starts[] = { 0, total / 2, total, total - 7, 13, total - 13 };
		for (int s = 0; s < (int)(sizeof starts / sizeof *starts); s++) {
			if (starts[s] < 0 || starts[s] > total) continue;
			for (int side = 0; side < 2; side++)
				for (int want = 0; want <= total; want++) {
					pair[0] = starts[s]; pair[1] = total - starts[s];
					const QtyHit *h = side ? &fr.hit : &fl.hit;
					if (qty_supply_to(h, want) != want || pair[side] != want) wrong++;
					if (pair[0] + pair[1] != total) lost++;
					cases++;
				}
		}
	}
	CHECK(cases > 2000);
	CHECK_EQ(wrong, 0);
	CHECK_EQ(lost, 0);
}

/* Siege engines (screen 29): in a multiplayer game an arrow only sends the host a message (the number changes when
 * the answer comes), so there typing and Shift/Ctrl stay the game's. */
/* A custom battle's troops (screen 31, sub-screen 12): a field on each of the 7 rows' numbers, drawn from x 170 (up to
 * 4 digits with 7000 gold, to 206) right of the "none" arrow (150..165), before the panel's edge at 208. Seen in game. */
TEST(qty_battle_setup_field_sits_on_the_number)
{
	t_qty_setup();
	SCREEN_ID = 0x1f;
	*(int *)0x005530f0 = 12;
	*(int *)0x0056899c = 1;
	*(int *)0x0056d5c0 = 14;
	for (int r = 0; r < 7; r++) {
		t_button(0x004de000, 2 * r, 95, 106 + 30 * r, 16, 0x0043d6a7, r);
		t_button(0x004de000, 2 * r + 1, 111, 106 + 30 * r, 16, 0x0043d78b, r);
	}
	QtyField f;
	REQUIRE(qty_field_at(170, 115, &f));
	CHECK_EQ(f.hit.sel->kind, QK_SETUP);
	CHECK_EQ(f.hit.arg, 0);
	CHECK(f.r.left <= 168 && f.r.left >= 166);   // not on the arrow (its last column 165)
	CHECK(f.r.right >= 207 && f.r.right <= 208);
	CHECK(!qty_field_at(165, 115, &f));
	REQUIRE(qty_field_at(205, 145, &f));         // row 1, a 4th digit's place
	CHECK_EQ(f.hit.arg, 1);
	REQUIRE(qty_field_at(180, 106 + 30 * 6 + 9, &f));
	CHECK_EQ(f.hit.arg, 6);
	CHECK(!qty_field_at(180, 106 + 30 * 7 + 9, &f));   // the siege engines' rows: no number
}

/* In multiplayer the troops change by the game's own step, then one message for the lot goes to every player, as the
 * game's arrow sends it (FUN_0043d6a7: FUN_0043eda0(0x52, 0)), with the row in DAT_0059154c. A message sent to no one
 * (to = whatever was on the stack) left the other PCs behind: out of sync at the turn's end. */
TEST(qty_battle_setup_sends_one_message_to_every_player)
{
	t_qty_setup();
	SCREEN_ID = 0x1f;
	*(int *)0x005530f0 = 12;
	*(int *)0x0056899c = 1;
	*(int *)0x0056d5c0 = 14;
	for (int r = 0; r < 7; r++) {
		t_button(0x004de000, 2 * r, 95, 106 + 30 * r, 16, 0x0043d6a7, r);
		t_button(0x004de000, 2 * r + 1, 111, 106 + 30 * r, 16, 0x0043d78b, r);
	}
	QtyField f;
	REQUIRE(qty_field_at(180, 145, &f));   // row 1
	QtyHit h = f.hit;
	*(int *)0x00553030 = 1;
	short *men = (short *)(0x0052f21c + 1 * 2 + *(int *)0x00553efc * 0x1a4);
	*men = 0;
	qty_set(&h, 1);                        // (the stand-in game has no troop arrows: the number stays, nothing sent)
	CHECK_EQ(t_qmsgs, 0);
	qty_done(&h, TRUE);
	CHECK_EQ(t_qmsgs, 1);
	CHECK_EQ(t_qmsg, 0x52);
	CHECK_EQ(t_qmsgTo, 0);
	CHECK_EQ(*(int *)0x0059154c, 1);
}

TEST(qty_siege_takes_no_number_in_multiplayer)
{
	t_qty_setup();
	SCREEN_ID = 0x1d;
	t_button(0x004ddf10, 0, 38, 184, 0x18, 0x0043b681, 0);
	t_button(0x004ddf10, 1, 38, 210, 0x18, 0x0043b741, 0);
	QtyField f;
	CHECK(qty_field_at(148, 220, &f));     // row 0's number, drawn at 144,217 (FUN_00421f14)
	*(int *)0x00553030 = 1;
	CHECK(!qty_field_at(148, 220, &f));
	qty_more_clicks((BYTE *)0x004ddf10, 0, 10);
	CHECK_EQ(t_qcalls, 0);
}

/* ---- the field: clicked or typed into, Enter gives the number, Esc or a click elsewhere drops it ---- */
static void t_qty_merchant(void)   // the merchant's screen, its field on 92..140, 221..240, -300 to 5000; the mouse on it
{
	t_qty_setup();
	SCREEN_ID = 0x0c;
	*(int *)0x00553f58 = 6;
	t_button(0x004dd838, 0, 96, 136, 0x18, 0x00435339, 0);
	t_button(0x004dd838, 1, 120, 136, 0x18, 0x0043543d, 0);
	*(int *)0x00554170 = 0; *(int *)0x0057a0fc = 5000; *(int *)0x0053e9e4 = -300;
	T_MOUSE(100, 230);
}

static DWORD t_ms;
static BOOL t_click(void) { return qty_mouse_down(*(int *)0x004e65fc, *(int *)0x004e65f4, FALSE, t_ms += 5000); }   // a click at the mouse

/* A click on the field selects it (the game doesn't get the click); digits, the row's or the keypad's, go in; the
 * mouse may leave; Enter gives the number and closes the field. */
TEST(qty_click_selects_the_field_and_enter_gives_the_number)
{
	t_qty_merchant();
	CHECK(!g_qtyShow.on);
	CHECK(t_click());
	CHECK(g_qtyShow.on);
	CHECK_EQ(g_qtyShow.s[0], 0);
	CHECK(qty_key('1', FALSE, FALSE));
	CHECK(qty_key('2', FALSE, FALSE));
	CHECK(qty_key(VK_NUMPAD5, FALSE, FALSE));
	CHECK(strcmp((const char *)g_qtyShow.s, "125") == 0);
	T_MOUSE(5, 5);
	CHECK(qty_key(VK_RETURN, FALSE, FALSE));
	CHECK_EQ(*(int *)0x00554170, 125);
	CHECK(!g_qtyShow.on);
	CHECK(!qty_key(VK_RETURN, FALSE, FALSE));   // closed: the game's Enter
	T_MOUSE(100, 230);
	CHECK(!qty_key('7', TRUE, FALSE));          // Shift+7 is no digit
	CHECK(!qty_key('A', FALSE, FALSE));
	g_qtyOn = FALSE;
	CHECK(!t_click());            // switched off
	CHECK(!qty_key('7', FALSE, FALSE));
}

/* The window has CS_DBLCLKS, so a double click's second press comes as WM_LBUTTONDBLCLK: it selects the number, and
 * the game doesn't get it. */
TEST(qty_double_click_selects_the_number)
{
	t_qty_merchant();
	*(int *)0x00554170 = 345;
	CHECK(qty_mouse(WM_LBUTTONDOWN, 100, 230));
	CHECK(qty_mouse(WM_LBUTTONUP, 100, 230));
	CHECK(qty_key(VK_END, FALSE, FALSE));   // (the first click selected it: the caret to the end)
	CHECK_EQ(g_qtyShow.anchor, 3);
	CHECK(qty_mouse(WM_LBUTTONDBLCLK, 100, 230));
	CHECK(qty_mouse(WM_LBUTTONUP, 100, 230));
	CHECK(!strcmp((const char *)g_qtyShow.s, "345"));
	CHECK_EQ(g_qtyShow.anchor, 0); CHECK_EQ(g_qtyShow.caret, 3);
	CHECK(qty_key('7', FALSE, FALSE));      // typing replaces it
	CHECK(!strcmp((const char *)g_qtyShow.s, "7"));
	qty_cancel();
	CHECK(!qty_mouse(WM_LBUTTONDBLCLK, 300, 300));   // elsewhere: the game's
}

/* With Scale=sharp or none the patch draws nothing over the game's picture, the fields neither: there the field takes
 * no clicks or keys (they would type into a box nobody sees). Shift/Ctrl clicks on the arrows still count. */
TEST(qty_fields_only_where_they_are_drawn)
{
	t_qty_merchant();
	int scale = g_scale;
	g_scale = SCALE_SHARP;
	CHECK(!t_click());
	CHECK(!qty_key('7', FALSE, FALSE));
	*(int *)0x00554170 = 1;
	qty_more_clicks((BYTE *)0x004dd838, 0, 10);
	CHECK_EQ(*(int *)0x00554170, 10);
	g_scale = SCALE_NONE;
	CHECK(!t_click());
	g_scale = scale;
	CHECK(t_click());
	qty_cancel();
}

/* A digit typed with the mouse on a field selects it too; on an arrow (or nowhere) it is the game's. */
TEST(qty_digit_on_the_field_selects_it_not_on_an_arrow)
{
	t_qty_merchant();
	T_MOUSE(150, 220);                   // the up arrow
	CHECK(!qty_key('7', FALSE, FALSE));
	T_MOUSE(300, 300);
	CHECK(!qty_key('7', FALSE, FALSE));
	T_MOUSE(100, 230);
	CHECK(qty_key('7', FALSE, FALSE));
	CHECK(g_qtyShow.on);
	CHECK(strcmp((const char *)g_qtyShow.s, "7") == 0);
	CHECK(qty_key(VK_RETURN, FALSE, FALSE));
	CHECK_EQ(*(int *)0x00554170, 7);
}

/* Enter, Esc or Backspace in a selected field with nothing typed close or keep it, but never reach the game (Esc
 * would close the merchant). Esc drops what was typed. */
TEST(qty_keys_in_an_empty_field_stay_ours)
{
	t_qty_merchant();
	CHECK(t_click());
	CHECK(qty_key(VK_BACK, FALSE, FALSE));
	CHECK(g_qtyShow.on);
	CHECK(qty_key(VK_RETURN, FALSE, FALSE));
	CHECK(!g_qtyShow.on);
	CHECK(t_click());
	CHECK(qty_key('4', FALSE, FALSE));
	CHECK(qty_key(VK_ESCAPE, FALSE, FALSE));
	CHECK(!g_qtyShow.on);
	CHECK_EQ(t_qcalls, 0);
	CHECK_EQ(*(int *)0x00554170, 0);
}

/* A minus only where the number goes below 0 (the merchant: selling). */
TEST(qty_keys_minus_only_at_the_merchant)
{
	t_qty_merchant();
	CHECK(qty_key(VK_SUBTRACT, FALSE, FALSE));
	CHECK(qty_key('4', FALSE, FALSE));
	CHECK(qty_key(VK_RETURN, FALSE, FALSE));
	CHECK_EQ(*(int *)0x00554170, -4);
	SCREEN_ID = 0x15;
	t_button(0x004dd790, 0, 192, 162, 0x18, 0x0043aa32, 0);
	T_MOUSE(260, 170);
	CHECK(!qty_key(VK_OEM_MINUS, FALSE, FALSE));
	CHECK(t_click());
	CHECK(qty_key(VK_OEM_MINUS, FALSE, FALSE));   // in the tax's field: swallowed, not added
	CHECK_EQ(g_qtyShow.s[0], 0);
}

/* A field whose screen has gone is dropped: nothing given. */
TEST(qty_field_dropped_when_its_screen_goes)
{
	t_qty_merchant();
	CHECK(qty_key('4', FALSE, FALSE));
	SCREEN_ID = 0x0d;
	CHECK(!qty_key(VK_RETURN, FALSE, FALSE));
	CHECK(!g_qtyShow.on);
	CHECK_EQ(t_qcalls, 0);
}

/* A click elsewhere (left or right; the game still gets it) gives the number typed, as Enter does; with nothing
 * typed it gives nothing. */
TEST(qty_click_elsewhere_gives_the_number)
{
	t_qty_merchant();
	CHECK(qty_key('4', FALSE, FALSE));
	T_MOUSE(150, 220);
	CHECK(!t_click());                      // the arrow's click is still the game's
	CHECK(!g_qtyShow.on);
	CHECK_EQ(*(int *)0x00554170, 4);
	T_MOUSE(100, 230);
	CHECK(qty_key('9', FALSE, FALSE));
	CHECK(!qty_mouse(WM_RBUTTONDOWN, 5, 5));
	CHECK(!g_qtyShow.on);
	CHECK_EQ(*(int *)0x00554170, 9);
	T_MOUSE(100, 230);
	CHECK(t_click());
	CHECK(qty_key('A', FALSE, TRUE));
	CHECK(qty_key(VK_BACK, FALSE, FALSE));         // "9" emptied
	t_qcalls = 0;
	T_MOUSE(300, 300);
	CHECK(!t_click());
	CHECK_EQ(*(int *)0x00554170, 9);
	CHECK_EQ(t_qcalls, 0);
}

/* A click on the field starts from the number it shows (a sale's with its minus), to be changed with Backspace and
 * digits; a digit typed with the mouse only pointing at it starts a new number. */
TEST(qty_click_starts_from_the_number_shown)
{
	t_qty_merchant();
	int *q = (int *)0x00554170;
	*q = 7;
	CHECK(t_click());                       // selected: typing replaces it (seen in game: 7, then 15 gave 715)
	CHECK(qty_key('1', FALSE, FALSE)); CHECK(qty_key('5', FALSE, FALSE));
	CHECK(strcmp((const char *)g_qtyShow.s, "15") == 0);
	qty_cancel();
	*q = 25;
	CHECK(t_click());
	CHECK(strcmp((const char *)g_qtyShow.s, "25") == 0);
	CHECK(qty_key(VK_END, FALSE, FALSE));
	CHECK(qty_key('0', FALSE, FALSE));
	CHECK(strcmp((const char *)g_qtyShow.s, "250") == 0);
	CHECK(qty_key(VK_BACK, FALSE, FALSE)); CHECK(qty_key(VK_BACK, FALSE, FALSE));
	CHECK(qty_key(VK_RETURN, FALSE, FALSE));
	CHECK_EQ(*q, 2);
	*q = -25;
	CHECK(t_click());
	CHECK(strcmp((const char *)g_qtyShow.s, "-25") == 0);
	t_qcalls = 0;
	CHECK(qty_key(VK_RETURN, FALSE, FALSE));
	CHECK_EQ(*q, -25);
	CHECK_EQ(t_qcalls, 0);
	*q = 25;
	CHECK(qty_key('7', FALSE, FALSE));
	CHECK(strcmp((const char *)g_qtyShow.s, "7") == 0);
}

/* Where a word follows the number (the armoury's "0 Swordsmen" in the big font, 17 a digit; the gift's "1500
 * Crowns", 9 a digit) the field is as wide as the number shown, or as what is typed and the caret. */
TEST(qty_field_fits_the_number_where_a_word_follows)
{
	t_qty_setup();
	SCREEN_ID = 0x0d;
	t_button(0x004dd8c8, 0, 176, 44, 0x20, 0x0043593a, 0);
	*(int *)0x00553f20 = 2;
	int *men = (int *)(0x0053f6a0 + 2 * 0x10);
	*men = 0;
	QtyField f;
	REQUIRE(qty_field_at(240, 20, &f));
	CHECK_EQ(f.hit.sel->kind, QK_ARMOURY);
	CHECK_EQ(f.r.left, 232); CHECK_EQ(f.r.right, 232 + 10 + 17);
	*men = 125;
	REQUIRE(qty_field_at(240, 20, &f));
	CHECK_EQ(f.r.right, 232 + 10 + 3 * 17);
	*men = 0;
	T_MOUSE(240, 20);
	CHECK(t_click());
	CHECK(qty_key('1', FALSE, FALSE)); CHECK(qty_key('2', FALSE, FALSE)); CHECK(qty_key('3', FALSE, FALSE)); CHECK(qty_key('4', FALSE, FALSE));
	REQUIRE(qty_field_at(240, 20, &f));
	CHECK_EQ(f.r.right, 232 + 10 + 5 * 17);
	qty_cancel();
	SCREEN_ID = 0x1a;
	*(int *)0x005651cc = 0;
	t_button(0x004dd9d0, 0, 184, 240, 0x20, 0x00436372, 1);
	*(int *)0x0057a0f8 = 1500;
	REQUIRE(qty_field_at(256, 250, &f));
	CHECK_EQ(f.hit.sel->kind, QK_GIFT);
	CHECK_EQ(f.r.left, 252); CHECK_EQ(f.r.right, 252 + 11 + 4 * 9);
}

/* Rations (screen 25) show a word, not a number: no field (their arrows keep Shift/Ctrl). */
TEST(qty_ration_has_no_field)
{
	t_qty_setup();
	SCREEN_ID = 0x19;
	t_button(0x004dd7c0, 0, 344, 130, 0x18, 0x0043a1e9, 0);
	t_button(0x004dd7c0, 1, 368, 130, 0x18, 0x0043a2b2, 0);
	QtyField all[4];
	CHECK_EQ(qty_fields(all, 4), 0);
}

/* The fields in the doubled frame: always there, a sunken box on the number with the game's number showing through;
 * under the mouse lit; selected, an opaque box holding what is typed. Nothing outside the box. */
static const DWORD kTParch = 0xc8a46e;
static void t_qty_frame(void) { for (int i = 0; i < 2 * GAME_W * 2 * GAME_H; i++) g_frame2x[i] = kTParch; }
static int t_qty_outside(void)   // pixels changed outside the merchant field's box, doubled (184..280, 442..480)
{
	int n = 0;
	for (int y = 0; y < 2 * GAME_H; y++)
		for (int x = 0; x < 2 * GAME_W; x++)
			if (g_frame2x[y * 2 * GAME_W + x] != kTParch && !(x >= 184 && x < 280 && y >= 442 && y < 480)) n++;
	return n;
}
#define T_PX(x, y) g_frame2x[(y) * 2 * GAME_W + (x)]
/* A sale at the merchant: the game draws the number without its sign (FUN_0041635f: -quantity); the box adds the
 * minus left of it (game 93..99, the digits' middle row). */
TEST(qty_merchant_sale_shows_its_minus)
{
	t_qty_merchant();
	g_off = 0; g_winShift = 0;
	T_MOUSE(300, 300);
	int dark = 0;
	*(int *)0x00554170 = -25;
	t_qty_frame();
	qty_fields_draw(g_frame2x, GAME_W, 0);
	CHECK_EQ(t_qty_outside(), 0);
	for (int y = 456; y < 466; y++) for (int x = 186; x < 199; x++) dark += (T_PX(x, y) & 0xff) < 0x30;
	CHECK(dark > 10);
	*(int *)0x00554170 = 25;
	t_qty_frame();
	qty_fields_draw(g_frame2x, GAME_W, 0);
	dark = 0;
	for (int y = 456; y < 466; y++) for (int x = 186; x < 199; x++) dark += (T_PX(x, y) & 0xff) < 0x30;
	CHECK_EQ(dark, 0);
}
TEST(qty_fields_draw_on_the_number)
{
	t_qty_merchant();
	g_off = 0; g_winShift = 0;
	T_MOUSE(300, 300);
	t_qty_frame();
	qty_fields_draw(g_frame2x, GAME_W, 0);
	CHECK_EQ(t_qty_outside(), 0);
	DWORD edge = T_PX(184, 461), inside = T_PX(232, 461);
	CHECK(edge != kTParch);                          // its edge
	CHECK(inside != kTParch);                        // tinted, not covered: the game's number shows
	CHECK((inside & 0xff) > 0x30 && (inside & 0xff) < (kTParch & 0xff));
	T_MOUSE(100, 230);                               // under the mouse: lit
	t_qty_frame();
	qty_fields_draw(g_frame2x, GAME_W, 0);
	CHECK_EQ(t_qty_outside(), 0);
	CHECK(T_PX(184, 461) != edge);
	t_click();                                // selected: opaque, the typed digits on it
	qty_key('8', FALSE, FALSE);
	t_qty_frame();
	qty_fields_draw(g_frame2x, GAME_W, 0);
	CHECK_EQ(t_qty_outside(), 0);
	DWORD fill = T_PX(274, 446);
	int ink = 0;
	for (int y = 446; y < 476; y++) for (int x = 188; x < 276; x++) ink += T_PX(x, y) != fill && (T_PX(x, y) & 0xff) < 0x80;
	CHECK(ink > 20);                                 // the 8 and the caret
	qty_key(VK_ESCAPE, FALSE, FALSE);
	T_MOUSE(300, 300);
	t_qty_frame();
	qty_fields_draw(g_frame2x, GAME_W, 0);
	CHECK_EQ(T_PX(232, 461), inside);                // idle again
	SCREEN_ID = 0x0d;
	t_qty_frame();
	qty_fields_draw(g_frame2x, GAME_W, 0);
	CHECK_EQ(t_qty_outside() + (T_PX(184, 461) != kTParch), 0);   // another screen: none
}

/* A screen with a wider room (the custom battle's troops, "skircust") shows the room's picture, not the doubled
 * frame: the fields are drawn on the picture shown, where the game's columns sit in it. */
TEST(qty_fields_draw_on_the_picture_shown)
{
	enum { PW = GAME_W + 60, DX = 30 };
	static DWORD pic[2 * PW * 2 * GAME_H];
	t_qty_merchant();
	g_off = 0; g_winShift = 0;
	T_MOUSE(300, 300);
	t_qty_frame();
	for (int i = 0; i < 2 * PW * 2 * GAME_H; i++) pic[i] = kTParch;
	qty_fields_draw(pic, PW, DX);
	int changed = 0;
	for (int i = 0; i < 2 * PW * 2 * GAME_H; i++) changed += pic[i] != kTParch;
	CHECK_EQ(t_qty_outside() + (T_PX(184, 461) != kTParch), 0);   // the doubled frame isn't touched
	CHECK(pic[461 * 2 * PW + 184 + 2 * DX] != kTParch);            // the field's edge, DX game columns on
	CHECK_EQ(pic[461 * 2 * PW + 184], kTParch);
	CHECK(changed > 0 && changed <= 96 * 38);                      // the one field (48 x 19, doubled)
}

/* The settings panel (F10, F9, F11) covers the screen: no field is drawn over it, and an open field's caret doesn't
 * wake the presenter under it. The field stays open, and shows again when the panel closes. */
TEST(qty_fields_hide_under_the_settings_panel)
{
	t_qty_merchant();
	g_off = 0; g_winShift = 0;
	T_MOUSE(100, 230);
	CHECK(t_click());
	qty_key('8', FALSE, FALSE);
	g_menuOpen = 1;
	t_qty_frame();
	qty_fields_draw(g_frame2x, GAME_W, 0);
	CHECK_EQ(t_qty_outside() + (T_PX(184, 461) != kTParch) + (T_PX(232, 461) != kTParch), 0);
	g_qtyShow.since = 1000;
	CHECK(!qty_blink_due(1000));
	CHECK(!qty_blink_due(1600));
	g_menuOpen = 0;
	CHECK(qty_blink_due(2200));
	t_qty_frame();
	qty_fields_draw(g_frame2x, GAME_W, 0);
	CHECK(T_PX(184, 461) != kTParch);                // open again, with its 8
	CHECK_EQ((int)g_qtyShow.on, 1);
	CHECK_EQ(g_qtyShow.s[0], '8');
	qty_key(VK_ESCAPE, FALSE, FALSE);
}

/* A click in the open field puts the caret by the nearest character; Shift+click selects from the caret; a drag
 * selects; a double click selects it all. */
TEST(qty_click_places_the_caret)
{
	t_qty_merchant();
	*(int *)0x00554170 = 1542;
	CHECK(qty_mouse_down(93, 230, FALSE, 10000));             // the first click: the number selected
	CHECK(strcmp((const char *)g_qtyShow.s, "1542") == 0);
	CHECK_EQ(g_qty.b.anchor, 0); CHECK_EQ(g_qty.b.caret, 4);
	CHECK(qty_mouse_down(93, 230, FALSE, 15000));             // then in the open field: the caret there
	CHECK_EQ(g_qty.b.caret, 0); CHECK_EQ(g_qty.b.anchor, 0);
	CHECK(qty_mouse_down(139, 230, FALSE, 20000));
	CHECK_EQ(g_qty.b.caret, 4); CHECK_EQ(g_qty.b.anchor, 4);
	CHECK(qty_mouse_down(108, 230, FALSE, 30000));
	CHECK(g_qty.b.caret >= 1 && g_qty.b.caret <= 3);
	int mid = g_qty.b.caret;
	CHECK(qty_mouse_down(139, 230, TRUE, 40000));            // Shift: from there
	CHECK_EQ(g_qty.b.anchor, mid); CHECK_EQ(g_qty.b.caret, 4);
	CHECK(qty_mouse_down(93, 230, FALSE, 50000));            // a drag
	CHECK(!qty_mouse(WM_MOUSEMOVE, 139, 230));
	CHECK_EQ(g_qty.b.anchor, 0); CHECK_EQ(g_qty.b.caret, 4);
	qty_mouse(WM_LBUTTONUP, 139, 230);
	qty_mouse(WM_MOUSEMOVE, 93, 230);                        // released: no more
	CHECK_EQ(g_qty.b.caret, 4);
	CHECK(qty_mouse_down(108, 230, FALSE, 60000));
	CHECK(qty_mouse_down(108, 230, FALSE, 60100));           // double click
	CHECK_EQ(g_qty.b.anchor, 0); CHECK_EQ(g_qty.b.caret, 4);
	CHECK(qty_key('7', FALSE, FALSE));                       // one key rewrites it
	CHECK(strcmp((const char *)g_qtyShow.s, "7") == 0);
}

/* The keys of a text box in the field: arrows, Home/End, Shift to select, Ctrl+A; every other key but the F keys is
 * the field's while it is open. */
TEST(qty_field_keys_edit_like_a_text_box)
{
	t_qty_merchant();
	*(int *)0x00554170 = 1542;
	CHECK(t_click());
	CHECK(qty_key(VK_END, FALSE, FALSE));
	CHECK(qty_key(VK_LEFT, FALSE, FALSE)); CHECK(qty_key(VK_LEFT, FALSE, FALSE));
	CHECK(qty_key(VK_BACK, FALSE, FALSE));
	CHECK(strcmp((const char *)g_qtyShow.s, "142") == 0);
	CHECK(qty_key(VK_HOME, FALSE, FALSE)); CHECK(qty_key(VK_DELETE, FALSE, FALSE));
	CHECK(strcmp((const char *)g_qtyShow.s, "42") == 0);
	CHECK(qty_key(VK_END, TRUE, FALSE));                     // Shift+End: selected to the end
	CHECK(qty_key('3', FALSE, FALSE));
	CHECK(strcmp((const char *)g_qtyShow.s, "3") == 0);
	CHECK(qty_key('A', FALSE, TRUE));                        // Ctrl+A
	CHECK_EQ(g_qtyShow.anchor, 0); CHECK_EQ(g_qtyShow.caret, 1);
	CHECK(qty_key('W', FALSE, FALSE));                       // not the map's scroll
	CHECK(qty_key(VK_SPACE, FALSE, FALSE));
	CHECK(!qty_key(VK_F5, FALSE, FALSE));
	CHECK(strcmp((const char *)g_qtyShow.s, "3") == 0);
	CHECK(qty_key(VK_RETURN, FALSE, FALSE));
	CHECK_EQ(*(int *)0x00554170, 3);
	CHECK(!qty_key('W', FALSE, FALSE));                      // closed: the game's
}

/* Up and Down: the number typed given, then the game's arrow once (Shift/Ctrl: 10/100/1000), the field showing the
 * result. */
TEST(qty_up_down_spin_the_number)
{
	t_qty_merchant();
	int *q = (int *)0x00554170;
	*q = 10;
	CHECK(t_click());
	CHECK(qty_key(VK_UP, FALSE, FALSE));
	CHECK_EQ(*q, 11);
	CHECK(strcmp((const char *)g_qtyShow.s, "11") == 0);
	CHECK(g_qtyShow.on);
	CHECK(qty_key(VK_UP, TRUE, FALSE));
	CHECK_EQ(*q, 21);
	CHECK(qty_key('A', FALSE, TRUE)); CHECK(qty_key('5', FALSE, FALSE)); CHECK(qty_key('0', FALSE, FALSE));
	CHECK(qty_key(VK_DOWN, FALSE, FALSE));
	CHECK_EQ(*q, 49);
	CHECK(strcmp((const char *)g_qtyShow.s, "49") == 0);
}

/* Tab gives the number and opens the next field on the screen (reading order; Shift+Tab the one before), its number
 * selected. */
TEST(qty_tab_moves_to_the_next_field)
{
	t_qty_setup();
	SCREEN_ID = 0x11;
	*(int *)0x0055321c = 16;
	*(int *)0x0057c8cc = 1;
	for (int r = 0; r < 7; r++) {
		t_button(0x004dd388, 2 * r, 256, 120 + 32 * r, 0x18, 0x00437d65, r);
		t_button(0x004dd388, 1 + 2 * r, 288, 120 + 32 * r, 0x18, 0x00437e9e, r);
	}
	int *l = (int *)(0x0053f6a0 + 1 * 0x80 + 2 * 0x10), *r = l + 1;
	*l = 100; *r = 0;
	CHECK(qty_mouse_down(220, 196, FALSE, 1000));            // row 2, left
	CHECK(qty_key('A', FALSE, TRUE)); CHECK(qty_key('6', FALSE, FALSE)); CHECK(qty_key('0', FALSE, FALSE));
	CHECK(qty_key(VK_TAB, FALSE, FALSE));
	CHECK_EQ(*l, 60); CHECK_EQ(*r, 40);
	CHECK_EQ(g_qtyShow.kind, QK_DIVISION_R); CHECK_EQ(g_qtyShow.arg, 2);
	CHECK(strcmp((const char *)g_qtyShow.s, "40") == 0);
	CHECK_EQ(g_qtyShow.anchor, 0); CHECK_EQ(g_qtyShow.caret, 2);
	CHECK(qty_key(VK_TAB, TRUE, FALSE));                     // Shift+Tab: back
	CHECK_EQ(g_qtyShow.kind, QK_DIVISION_L); CHECK_EQ(g_qtyShow.arg, 2);
	CHECK(qty_key(VK_TAB, FALSE, FALSE)); CHECK(qty_key(VK_TAB, FALSE, FALSE));
	CHECK_EQ(g_qtyShow.kind, QK_DIVISION_L); CHECK_EQ(g_qtyShow.arg, 3);
}

/* Ctrl+C, Ctrl+X, Ctrl+V (the clipboard: a stand-in here), separators in a pasted number skipped; Ctrl+Z undoes the
 * last change, and again undoes the undo. */
TEST(qty_clipboard_and_undo)
{
	t_qty_merchant();
	t_clip[0] = 0;
	CHECK(t_click());
	lstrcpyA(t_clip, "1,500");
	CHECK(qty_key('V', FALSE, TRUE));
	CHECK(strcmp((const char *)g_qtyShow.s, "1500") == 0);
	CHECK(qty_key(VK_LEFT, TRUE, FALSE)); CHECK(qty_key(VK_LEFT, TRUE, FALSE));
	CHECK(qty_key('C', FALSE, TRUE));
	CHECK(strcmp(t_clip, "00") == 0);
	CHECK(qty_key('X', FALSE, TRUE));
	CHECK(strcmp((const char *)g_qtyShow.s, "15") == 0);
	CHECK(qty_key('Z', FALSE, TRUE));
	CHECK(strcmp((const char *)g_qtyShow.s, "1500") == 0);
	CHECK(qty_key('Z', FALSE, TRUE));
	CHECK(strcmp((const char *)g_qtyShow.s, "15") == 0);
	lstrcpyA(t_clip, "abc");
	CHECK(qty_key('V', FALSE, TRUE));
	CHECK(strcmp((const char *)g_qtyShow.s, "15") == 0);
}

/* The caret blinks: the presenter refreshes a still screen when its blink changes (every 530 ms), and only while a
 * field is open. */
TEST(qty_caret_blink_wakes_the_presenter)
{
	g_qtyShow.on = 0;
	CHECK(!qty_blink_due(500));
	g_qtyShow.on = 1; g_qtyShow.since = 1000;
	CHECK(qty_blink_due(1000));
	CHECK(!qty_blink_due(1200));
	CHECK(qty_blink_due(1600));
	CHECK(!qty_caret_shown(1600));
	CHECK(qty_caret_shown(2100));
	g_qtyShow.on = 0;
	CHECK(!qty_blink_due(2200));
}

/* A selection shows as cream digits on dark brown. */
TEST(qty_selection_is_drawn)
{
	t_qty_merchant();
	g_off = 0; g_winShift = 0;
	*(int *)0x00554170 = 1542;
	CHECK(t_click());
	CHECK(qty_key('A', FALSE, TRUE));
	t_qty_frame();
	qty_fields_draw(g_frame2x, GAME_W, 0);
	CHECK_EQ(t_qty_outside(), 0);
	int sel = 0;
	for (int y = 444; y < 478; y++) for (int x = 186; x < 278; x++) sel += T_PX(x, y) == 0x6a4420;
	CHECK(sel > 100);
	CHECK(qty_key(VK_END, FALSE, FALSE));
	t_qty_frame();
	qty_fields_draw(g_frame2x, GAME_W, 0);
	sel = 0;
	for (int y = 444; y < 478; y++) for (int x = 186; x < 278; x++) sel += T_PX(x, y) == 0x6a4420;
	CHECK_EQ(sel, 0);
}

/* The button routine's hook: a Shift click on an arrow is the game's click and 9 more; a plain one only the game's. */
static int t_qty_clicked;
static int __cdecl t_buttons(int xoff, int yoff, short *table, int count)
{
	(void)xoff; (void)yoff; (void)count;
	g_qtyCall(*(DWORD *)((BYTE *)table + t_qty_clicked * 24 + 8), 0);   // as the game: the arrow's function once
	return t_qty_clicked + 1;
}
TEST(qty_shift_click_through_the_button_hook)
{
	t_qty_merchant();
	o_qty_buttons = t_buttons;
	t_qty_clicked = 0;
	BYTE keys[256] = { 0 };
	GetKeyboardState(keys);
	BYTE saved[256]; memcpy(saved, keys, sizeof saved);
	keys[VK_SHIFT] = 0x80; keys[VK_CONTROL] = 0;
	SetKeyboardState(keys);
	*(char *)0x004eafb4 = 1;   // the click's first frame
	CHECK_EQ(h_qty_buttons(0x30, 0x50, (short *)0x004dd838, 6), 1);
	CHECK_EQ(*(int *)0x00554170, 10);
	*(char *)0x004eafb4 = 0;   // held: the game's repeat only
	h_qty_buttons(0x30, 0x50, (short *)0x004dd838, 6);
	CHECK_EQ(*(int *)0x00554170, 11);
	keys[VK_SHIFT] = 0;
	SetKeyboardState(keys);
	*(char *)0x004eafb4 = 1;
	h_qty_buttons(0x30, 0x50, (short *)0x004dd838, 6);
	CHECK_EQ(*(int *)0x00554170, 12);
	SetKeyboardState(saved);
}

/* The game's full redraw of a screen (DAT_0057d340) is left to the arrows' own functions: the merchant's reopens
 * the trade (FUN_00416308 -> FUN_00428daf), back to 0, so a typed number was lost there. */
TEST(qty_leaves_the_full_redraw_to_the_game)
{
	t_qty_merchant();
	QtyField f;
	REQUIRE(qty_field_at(100, 230, &f));
	CHECK_EQ(qty_set(&f.hit, 25), 25);
	CHECK_EQ(*(int *)0x0057d340, 0);
	qty_more_clicks((BYTE *)0x004dd838, 0, 10);
	CHECK_EQ(*(int *)0x00554170, 34);
	CHECK_EQ(*(int *)0x0057d340, 0);
}
