/* t_crest.c - coats of arms (hd\crest.h): a picture into a crest, which frame is whose shield, what is drawn on it and
 * what is left alone, the switch, and the shields laid on a battle's picture. Our own code. Included by tests.c. */

static void t_crest_lords(void)   // lord 1 (us) red, 2 yellow, 3 blue
{
	*(int *)0x0057c8cc = 1;
	*(BYTE *)(0x0057bf0a + 1 * 0x160) = 1; *(BYTE *)(0x0057bf0a + 2 * 0x160) = 2; *(BYTE *)(0x0057bf0a + 3 * 0x160) = 5;
}
static void t_crest_fill(CREST *c, DWORD colour)
{
	for (int i = 0; i < CREST_W * CREST_H; i++) c->px[i] = colour;
	c->hash = crest_hash(c->px, CREST_BYTES);
}
static void t_crest_off(void) { g_crests = 1; g_crestOwn.hash = 0; for (int i = 0; i < 6; i++) g_crestOf[i].hash = 0; for (int i = 0; i < CREST_LAY; i++) g_crestLay[i].hash = 0; }

TEST(crest_picture_is_cut_to_what_is_drawn_and_keeps_its_colours)
{
	static DWORD px[200 * 100];
	static CREST c;
	memset(px, 0, sizeof px);
	CHECK(!crest_from_pixels(px, 200, 100, &c));                       // nothing on it
	for (int y = 20; y < 80; y++) for (int x = 50; x < 150; x++) px[y * 200 + x] = x < 100 ? 0xffff0000u : 0xff0000ffu;   // red, blue
	REQUIRE(crest_from_pixels(px, 200, 100, &c));
	CHECK(c.hash != 0);
	CHECK_EQ(c.px[0], 0xffff0000u);                                    // its edges are the drawing's, not the picture's
	CHECK_EQ(c.px[CREST_W - 1], 0xff0000ffu);
	CHECK_EQ(c.px[CREST_W * CREST_H - 1], 0xff0000ffu);
	DWORD was = c.hash;
	px[50 * 200 + 60] = 0xff00ff00u;
	REQUIRE(crest_from_pixels(px, 200, 100, &c));
	CHECK(c.hash != was);
	memset(px, 0, sizeof px);
	for (int y = 0; y < 5; y++) for (int x = 0; x < 5; x++) px[y * 200 + x] = ~0u;
	CHECK(!crest_from_pixels(px, 200, 100, &c));                       // a dot
}

TEST(crest_a_file_that_is_no_png_is_not_used)
{
	char p[MAX_PATH];
	static CREST c;
	t_write("crest.png", "not a picture at all", 20);
	snprintf(p, sizeof p, "%s\\crest.png", g_gameDir);
	c.hash = 5;
	crest_read(p, &c);
	CHECK_EQ(c.hash, 0);
}

TEST(crest_frames_with_arms_and_no_others)
{
	int sh; BOOL grey;
	REQUIRE(crest_which("panels2.pl8", 205, &sh, &grey)); CHECK(sh == 1 && !grey);
	REQUIRE(crest_which("panels2.pl8", 214, &sh, &grey)); CHECK(sh == 5 && grey);
	REQUIRE(crest_which("C:\\Game\\MISC_SKE.PL8", 9, &sh, &grey)); CHECK(sh == 1 && !grey);
	REQUIRE(crest_which("misc_bat.PL8", 11, &sh, &grey)); CHECK(sh == 5);
	REQUIRE(crest_which("icon_tmp.pl8", 53, &sh, &grey)); CHECK(sh == 5);
	REQUIRE(crest_which("flags.pl8", 0, &sh, &grey)); CHECK(sh == 1);
	CHECK(!crest_which("panels2.pl8", 204, &sh, &grey) && !crest_which("panels2.pl8", 215, &sh, &grey));
	CHECK(!crest_which("misc_bat.pl8", 12, &sh, &grey) && !crest_which("icon_tmp.pl8", 48, &sh, &grey));
	CHECK(!crest_which("flags1a.pl8", 0, &sh, &grey));                 // the county map's flags
	CHECK(!crest_which("misc_cty.pl8", 86, &sh, &grey));               // the small chips
	for (int i = 0; i < (int)(sizeof kCrestSheet / sizeof *kCrestSheet); i++) CHECK(kCrestSheet[i].slot + 5 * kCrestSheet[i].step <= CREST_SLOTS);
}

TEST(crest_goes_to_its_own_lord_and_the_switch_hides_the_others)
{
	t_crest_off(); t_crest_lords();
	t_crest_fill(&g_crestOwn, 0xff112233u);
	t_crest_fill(&g_crestOf[2], 0xff445566u);
	CHECK_EQ(crest_lord(1, FALSE), 1);
	CHECK_EQ(crest_lord(5, FALSE), 3);
	CHECK_EQ(crest_lord(4, FALSE), 0);
	*(BYTE *)(0x0057cb40 + 4) = 2;                                     // the title's row: who took it, not the lords' shields
	CHECK_EQ(crest_lord(4, TRUE), 2);
	CHECK(crest_of(1) == &g_crestOwn);
	CHECK(!crest_of(2));                                               // alone: a computer lord never has one
	*(int *)0x00553030 = 1;
	CHECK(crest_of(2) == &g_crestOf[2]);
	CHECK(!crest_of(3) && !crest_of(0) && !crest_of(6));
	g_crests = 2; CHECK(crest_of(1) && !crest_of(2));                  // Mine only
	g_crests = 0; CHECK(!crest_of(1) && !crest_of(2));                 // Off
	*(int *)0x00553030 = 0;
	t_crest_off();
}

TEST(crest_changes_only_the_shield_in_a_frame)
{
	static BYTE idx[32 * 36], m[32 * 36];
	static DWORD hd[64 * 72], out[64 * 72], grey[64 * 72];
	static CREST c;
	t_crest_fill(&c, 0xffffffffu);
	memset(idx, 7, sizeof idx);
	for (int i = 0; i < 64 * 72; i++) hd[i] = 0xff123456u;
	static const struct { int kind, w, h; } kF[] = { { CR_STONE, 28, 35 }, { CR_SCROLL, 32, 36 } };
	for (int f = 0; f < 2; f++) {
		int w = kF[f].w, h = kF[f].h, kept = 0, changed = 0;
		const crest_sheet s = { "x", 0, 1, kF[f].kind, 3, 0, FALSE, FALSE };
		crest_mask(s.kind, idx, w, h, m);
		REQUIRE(crest_draw(&c, &s, 1, FALSE, idx, w, h, hd, out));
		REQUIRE(crest_draw(&c, &s, 1, TRUE, idx, w, h, hd, grey));
		for (int y = 0; y < 2 * h; y++) for (int x = 0; x < 2 * w; x++) {
			DWORD p = out[y * 2 * w + x], g = grey[y * 2 * w + x];
			if (!m[(y / 2) * w + x / 2]) { kept++; CHECK_EQ(p, 0xff123456u); continue; }
			changed++;
			CHECK(p >> 24 == 255);
			CHECK((g & 255) == (g >> 8 & 255) && (g & 255) == (g >> 16 & 255));
		}
		CHECK(kept > 200 && changed > 1500);
		DWORD rim = out[(h & ~1) * 2 * w + (f ? 7 : 1)], mid = out[(h & ~1) * 2 * w + w];
		CHECK((rim >> 16 & 255) > 2 * (rim & 255));                    // the rim is the lord's red, the crest (white) inside it
		CHECK((mid & 255) > 90 && abs((int)(mid & 255) - (int)(mid >> 16 & 255)) < 12);
	}
	memset(idx, 0, sizeof idx);                                         // a cut-out frame with nothing on it
	const crest_sheet cut = { "x", 0, 1, CR_SHIELD, 5, 0, FALSE, FALSE };
	CHECK(!crest_draw(&c, &cut, 1, FALSE, idx, 32, 36, hd, out));
}

TEST(crest_on_a_battles_panel_only_while_its_shield_is_there)
{
	static BYTE idx[28 * 35], frame[200 * 480];
	static DWORD px[56 * 70], hd[56 * 70], out[400 * 960];
	static PALETTEENTRY pal[256];
	t_crest_off(); t_crest_lords();
	t_crest_fill(&g_crestOwn, 0xff112233u);
	memset(idx, 9, sizeof idx);
	for (int i = 0; i < 56 * 70; i++) { px[i] = i % 56 < 4 ? 0xff000001u : 0xffabcdefu; hd[i] = 0xff000001u; }   // two columns of stone
	crest_lay_add(1, idx, 28, 35, 150, 400, px, hd);
	memset(frame, 0, sizeof frame);
	for (int y = 0; y < 35; y++) memset(frame + (400 + y) * 200 + 150 - 40, 9, 28);   // the picture starts at column 40
	crest_overlay(frame, 200, 0, 200, 40, out, 400, 0, pal);
	CHECK_EQ(out[800 * 400 + 2 * (110 + 10)], 0xffabcdefu);
	CHECK_EQ(out[800 * 400 + 2 * 110], 0);                             // the stone is left
	CHECK_EQ(out[799 * 400 + 2 * (110 + 10)], 0);
	memset(out, 0, sizeof out);
	crest_overlay(frame, 200, 0, 200, 40, out, 400, -100, pal);        // laid 100 further left (a battle's panel)
	CHECK_EQ(out[800 * 400 + 2 * (110 + 10) - 100], 0xffabcdefu);
	memset(out, 0, sizeof out);
	pal[9].peRed = 200;                                                // fading: not the colours the game set
	crest_overlay(frame, 200, 0, 200, 40, out, 400, 0, pal);
	CHECK_EQ(out[800 * 400 + 240], 0);
	pal[9].peRed = 0;
	g_crests = 0;
	crest_overlay(frame, 200, 0, 200, 40, out, 400, 0, pal);
	CHECK_EQ(out[800 * 400 + 240], 0);
	g_crests = 1;
	for (int y = 8; y < 35; y++) memset(frame + (400 + y) * 200 + 110, 3, 28);   // something else drawn over most of it
	crest_overlay(frame, 200, 0, 200, 40, out, 400, 0, pal);
	CHECK_EQ(out[800 * 400 + 240], 0);
	t_crest_off();
}
