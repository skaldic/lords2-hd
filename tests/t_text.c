/* t_text.c - the sharp letters' soft edges (text_stamp, text_overlay). Our own code. Included by tests.c.
 * A 640 x 480 back buffer and frame, a letter stamped the way glyph_common does it (the game's pixels
 * drawn, then text_stamp), and the frame composed as the sprite layer would show it (HD under the
 * letter, a plain colour elsewhere). */

#define T_TX_BG 0x30        // what the letter is drawn over
#define T_TX_INK 0x40       // its colour
#define T_TX_INK2 0x41      // a second colour of its own (a shadow)
#define T_TX_HD 0x00102030u // the HD art under it (the sprite layer's)
static Surface t_txBack;
static BYTE t_txBits[640 * 480];

static void t_tx_setup(void)
{
	memset(t_txBits, T_TX_BG, sizeof t_txBits);
	t_txBack.w = 640; t_txBack.h = 480; t_txBack.pitch = 640; t_txBack.bits = t_txBits; t_txBack.org = 0;
	g_back = &t_txBack; g_czPass = FALSE; g_hdText = TRUE;
	for (int i = 0; i < 256; i++) g_lut[i] = (DWORD)(i * 0x010101);
	g_lut[T_TX_BG] = 0x00e0e0e0; g_lut[T_TX_INK] = 0x00000000; g_lut[T_TX_INK2] = 0x0000ff00;
	if (g_txtValid) { memset(g_txtValid, 0, (size_t)g_txtW * g_txtH); }
	if (!g_sprLayer) {
		g_sprLayer = malloc((size_t)(2 * GAME_H) * (2 * MAX_W) * 4);
		g_sprShadow = malloc(MAX_W * GAME_H); g_sprValid = calloc(1, MAX_W * GAME_H);
	}
	memset(g_sprValid, 0, MAX_W * GAME_H);
	// the HD art under the letters' corner of the screen: 100..139 x 50..69
	for (int y = 50; y < 70; y++) for (int x = 100; x < 140; x++) {
		g_sprValid[y * MAX_W + x] = 1; g_sprShadow[y * MAX_W + x] = T_TX_BG;
		for (int q = 0; q < 4; q++) g_sprLayer[(2 * y + (q >> 1)) * (2 * MAX_W) + 2 * x + (q & 1)] = T_TX_HD;
	}
}
static void t_tx_teardown(void) { g_back = NULL; g_ovlSpr = 0; g_ovlTl = FALSE; }
// A letter of w x h pixels (rows of '#' ink, '+' its second colour, '.' none) at x, y: the game's pixels, then the stamp.
static void t_tx_letter(const char *rows, int w, int h, int x, int y)
{
	BYTE src[64], before[64];
	int own = strchr(rows, '+') != NULL;
	for (int i = 0; i < w * h; i++) {
		src[i] = rows[i] == '#' ? T_TX_INK : rows[i] == '+' ? T_TX_INK2 : 0;
		before[i] = t_txBits[(y + i / w) * 640 + x + i % w];
		if (src[i]) t_txBits[(y + i / w) * 640 + x + i % w] = src[i];
	}
	text_stamp(src, w, h, x, y, own ? -1 : T_TX_INK, before, FALSE);
}
// The frame on screen before the letters' layer: the game's picture doubled, the HD art where its pixels still show.
static void t_tx_compose(void)
{
	memcpy(g_frame8, t_txBits, sizeof t_txBits);
	for (int y = 0; y < 480; y++) for (int x = 0; x < 640; x++) {
		int i = y * MAX_W + x;
		BOOL hd = g_sprValid[i] && g_sprShadow[i] == t_txBits[y * 640 + x];
		for (int q = 0; q < 4; q++)
			g_frame2x[(2 * y + (q >> 1)) * 1280 + 2 * x + (q & 1)] = hd ? g_sprLayer[(2 * y + (q >> 1)) * (2 * MAX_W) + 2 * x + (q & 1)] : g_lut[t_txBits[y * 640 + x]];
	}
	g_ovlSpr = 1; g_ovlTl = FALSE;
}
static DWORD t_tx_px(int X, int Y) { return g_frame2x[Y * 1280 + X]; }
static const char kTxBox[] = "####" "####" "####" "####"; // a 4 x 4 square: straight sides, its corners rounded by the EPX rule

TEST(text_soft_letter_inside_is_its_colour_and_a_straight_side_stays_put)
{
	t_tx_setup();
	t_tx_letter(kTxBox, 4, 4, 110, 55);
	t_tx_compose();
	text_overlay(0, 640);
	CHECK_EQ(t_tx_px(2 * 111 + 1, 2 * 56 + 1), g_lut[T_TX_INK]);   // inside
	// a straight side keeps its place: its own pixels nearly the letter's colour, the art just past it nearly untouched
	DWORD in = t_tx_px(2 * 110, 2 * 57), out = t_tx_px(2 * 110 - 1, 2 * 57);
	CHECK_NEAR((int)(in & 255), 0, 0x10);
	CHECK_NEAR((int)(out & 255), (int)(T_TX_HD & 255), 0x08);
	CHECK_NEAR((int)(out >> 16 & 255), (int)(T_TX_HD >> 16 & 255), 0x08);
	CHECK_EQ(t_tx_px(2 * 110 - 3, 2 * 57), T_TX_HD);               // two pixels past it: untouched
	CHECK_EQ(t_tx_px(2 * 120, 2 * 60), T_TX_HD);                   // far away
	t_tx_teardown();
}

TEST(text_soft_letter_corner_shows_the_hd_art_under_it_not_the_doubled_colour)
{
	t_tx_setup();
	t_tx_letter(kTxBox, 4, 4, 110, 55);
	t_tx_compose();
	CHECK_EQ(t_tx_px(2 * 110, 2 * 55), g_lut[T_TX_INK]);            // (before: the game's pixel doubled)
	text_overlay(0, 640);
	// the top left corner pixel's own corner is not the letter's (the EPX rule rounds it): what was under it,
	// from the HD art, with at most a trace of the letter's edge
	DWORD c = t_tx_px(2 * 110, 2 * 55);
	CHECK(c != g_lut[T_TX_BG]);
	CHECK_NEAR((int)(c & 255), (int)(T_TX_HD & 255), 0x20);
	CHECK_NEAR((int)(c >> 8 & 255), (int)(T_TX_HD >> 8 & 255), 0x20);
	t_tx_teardown();
}

TEST(text_soft_letter_steps_are_smoothed)
{
	t_tx_setup();
	// a diagonal: its stairs at 2x are blended into the art beside them
	t_tx_letter("#..." ".#.." "..#." "...#", 4, 4, 120, 60);
	t_tx_compose();
	text_overlay(0, 640);
	int mixed = 0;
	for (int Y = 2 * 59; Y < 2 * 65; Y++) for (int X = 2 * 119; X < 2 * 125; X++) {
		DWORD p = t_tx_px(X, Y);
		if (p != T_TX_HD && p != g_lut[T_TX_INK]) mixed++;
		CHECK(p != g_lut[T_TX_BG]); // never the doubled colour under it: the HD art is known there
	}
	CHECK(mixed >= 4);
	t_tx_teardown();
}

TEST(text_soft_letter_drawn_again_gives_the_same_pixels)
{
	t_tx_setup();
	t_tx_letter("#..." ".#.." "..##" "...#", 4, 4, 120, 60);
	t_tx_compose();
	text_overlay(0, 640);
	static DWORD first[1280 * 960];
	memcpy(first, g_frame2x, sizeof first);
	t_tx_compose();
	text_overlay(0, 640);
	CHECK(memcmp(first, g_frame2x, sizeof first) == 0);
	t_tx_teardown();
}

TEST(text_soft_letter_edge_between_its_own_colours_stays_hard)
{
	t_tx_setup();
	t_tx_letter("####" "####" "++++" "++++", 4, 4, 110, 55);
	t_tx_compose();
	text_overlay(0, 640);
	for (int X = 2 * 110 + 1; X < 2 * 114 - 1; X++) {
		CHECK_EQ(t_tx_px(X, 2 * 56 + 1), g_lut[T_TX_INK]);
		CHECK_EQ(t_tx_px(X, 2 * 57), g_lut[T_TX_INK2]);
	}
	t_tx_teardown();
}

TEST(text_soft_letter_off_with_sharp_text_off)
{
	t_tx_setup();
	t_tx_letter("#..." ".#.." "..#." "...#", 4, 4, 120, 60);
	t_tx_compose();
	static DWORD first[1280 * 960];
	memcpy(first, g_frame2x, sizeof first);
	g_hdText = FALSE;
	text_overlay(0, 640);
	CHECK(memcmp(first, g_frame2x, sizeof first) == 0);
	g_hdText = TRUE;
	t_tx_teardown();
}

TEST(text_soft_letter_changes_only_pixels_next_to_letters)
{
	t_tx_setup();
	t_tx_letter("#..." ".#.." "..#." "...#", 4, 4, 120, 60);
	t_tx_letter(kTxBox, 4, 4, 300, 200); // (over no HD art: its plain colour under it)
	t_tx_compose();
	static DWORD first[1280 * 960];
	memcpy(first, g_frame2x, sizeof first);
	text_overlay(0, 640);
	for (int Y = 0; Y < 960; Y++) for (int X = 0; X < 1280; X++) {
		if (first[Y * 1280 + X] == g_frame2x[Y * 1280 + X]) continue;
		int x = X / 2, y = Y / 2;
		BOOL closeBy = (x >= 119 && x <= 124 && y >= 59 && y <= 64) || (x >= 299 && x <= 304 && y >= 199 && y <= 204);
		CHECK(closeBy);
		if (!closeBy) { t_tx_teardown(); return; }
	}
	t_tx_teardown();
}