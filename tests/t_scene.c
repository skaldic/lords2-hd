/* t_scene.c - tier 1: the scene renderer's pure parts (docs/scene). The blitter strays (sc_strays_of): the byte past
 * a run of 3 that the game's blitter FUN_004b4537 leaves behind. Our own code. Included by tests.c. */

TEST(scene_strays_run_of_3_then_skip_leaves_one)
{
	// one row, 8 wide: a run of 3, a skip of 5. The 4th byte the blitter writes is the skip's opcode (0).
	static const BYTE rle[] = { 3, 7, 8, 9, 0, 5 };
	sc_stray out[8];
	int n = sc_strays_of(rle, 8, 1, 0, 1, out, 8);
	REQUIRE(n == 1);
	CHECK_EQ(out[0].r, 0);
	CHECK_EQ(out[0].c, 3);
	CHECK_EQ(out[0].v, 0);
}

TEST(scene_strays_a_run_after_writes_over_it)
{
	// a run of 3 then a run of 2: the second run covers the stray pixel
	static const BYTE rle[] = { 3, 7, 8, 9, 2, 4, 5 };
	sc_stray out[8];
	CHECK_EQ(sc_strays_of(rle, 5, 1, 0, 1, out, 8), 0);
}

TEST(scene_strays_at_a_rows_end_take_the_next_opcode)
{
	// two rows, 3 wide: each a run of 3; row 0's stray (column 3, past the stamp) is row 1's opcode (3)
	static const BYTE rle[] = { 3, 1, 2, 3, 3, 4, 5, 6, 0, 0 };
	sc_stray out[8];
	int n = sc_strays_of(rle, 3, 2, 0, 2, out, 8);
	REQUIRE(n == 2);
	CHECK_EQ(out[0].r, 0); CHECK_EQ(out[0].c, 3); CHECK_EQ(out[0].v, 3);
	CHECK_EQ(out[1].r, 1); CHECK_EQ(out[1].c, 3); CHECK_EQ(out[1].v, 0);
}

TEST(scene_strays_rows_clipped_at_the_top_leave_none)
{
	// the same two rows with the first clipped off: only row 1's stray
	static const BYTE rle[] = { 3, 1, 2, 3, 3, 4, 5, 6, 0, 0 };
	sc_stray out[8];
	int n = sc_strays_of(rle, 3, 2, 1, 1, out, 8);
	REQUIRE(n == 1);
	CHECK_EQ(out[0].r, 1);
}

TEST(scene_strays_a_skip_of_0_ends_the_decoding)
{
	// a skip of 0 is not run data: the decoding stops there and keeps what it found
	static const BYTE rle[] = { 3, 1, 2, 3, 0, 0, 3, 9, 9, 9 };
	sc_stray out[8];
	CHECK_EQ(sc_strays_of(rle, 10, 2, 0, 2, out, 8), 1);
}

TEST(scene_strays_more_than_the_cap_say_so)
{
	// four strays a row of 16 (run of 3, skip 1, four times), cap 3: -1, the list counts as overflowed
	static const BYTE rle[] = { 3, 1, 1, 1, 0, 1, 3, 1, 1, 1, 0, 1, 3, 1, 1, 1, 0, 1, 3, 1, 1, 1, 0, 1 };
	sc_stray out[4];
	CHECK_EQ(sc_strays_of(rle, 16, 1, 0, 1, out, 3), -1);
	CHECK_EQ(sc_strays_of(rle, 16, 1, 0, 1, out, 4), 4);
}

TEST(scene_published_strays_stay_inside_the_list)
{
	// sc_strays reads a published job's strays from its list's own copy, and never past it
	sc_stray base[4] = { { 0, 3, 7 }, { 1, 3, 8 }, { 2, 3, 9 }, { 3, 3, 1 } }, out[4];
	sc_job j = { 0 };
	j.blit = 3; j.strayAt = 1; j.strayN = 2;
	REQUIRE(sc_strays(&j, base, 4, out, 4) == 2);
	CHECK_EQ(out[0].v, 8); CHECK_EQ(out[1].v, 9);
	j.strayN = 4;
	CHECK_EQ(sc_strays(&j, base, 4, out, 4), 0);   // (would read past the list's strays)
	j.strayN = 2; j.blit = 5;
	CHECK_EQ(sc_strays(&j, base, 4, out, 4), 0);   // (another blitter leaves none)
}

TEST(scene_strays_data_that_is_not_the_blitters_says_so)
{
	// a run past the stamp's width, or more bytes than its rows can hold: -2 (not the run data being drawn)
	static const BYTE wide[] = { 5, 1, 1, 1, 1, 1 };
	sc_stray out[4];
	CHECK_EQ(sc_strays_of(wide, 4, 1, 0, 1, out, 4), -2);
	static const BYTE skips[] = { 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1, 0, 1 };   // (skips of 1: two fill the row, the rest is not read)
	CHECK_EQ(sc_strays_of(skips, 2, 1, 0, 1, out, 4), 0);
	static const BYTE fine[] = { 1, 9, 1, 9 };   // (runs of 1: 2 bytes a pixel, still inside the bound)
	CHECK_EQ(sc_strays_of(fine, 2, 1, 0, 1, out, 4), 0);
}

/* ================================ the ground's tiles on the card (sg_tab) */

TEST(scene_tiles_one_slot_each)
{
	static sg_tab t;
	static const DWORD px[3000];
	int at;
	t.cap = 0; sg_reset(&t);
	CHECK_EQ(t.cap, SG_SLOTS);
	for (int i = 0; i < 3000; i++) { CHECK_EQ(sg_find(&t, px + i, 0, &at), -1); CHECK_EQ(sg_add(&t, at, px + i, 0), i); }
	for (int i = 0; i < 3000; i++) CHECK_EQ(sg_find(&t, px + i, 0, &at), i);   // (every one found again, neighbours in the table or not)
	CHECK_EQ(t.used, 3000);
	sg_reset(&t);
	CHECK_EQ(sg_find(&t, px + 7, 0, &at), -1);
	CHECK_EQ(t.used, 0);
}

TEST(scene_tiles_a_cell_mixed_again_is_another_tile)
{
	// a season cell is written again in the same memory: the same address with a new number is not the old tile
	static sg_tab t;
	static const DWORD px[1];
	int at;
	t.cap = 0; sg_reset(&t);
	CHECK_EQ(sg_find(&t, px, 5, &at), -1); CHECK_EQ(sg_add(&t, at, px, 5), 0);
	CHECK_EQ(sg_find(&t, px, 6, &at), -1); CHECK_EQ(sg_add(&t, at, px, 6), 1);
	CHECK_EQ(sg_find(&t, px, 5, &at), 0);
	CHECK_EQ(sg_find(&t, px, 6, &at), 1);
}

TEST(scene_tiles_a_full_atlas_says_so)
{
	static sg_tab t;
	static const DWORD px[8];
	int at;
	t.cap = 4; sg_reset(&t);
	for (int i = 0; i < 4; i++) { sg_find(&t, px + i, 0, &at); CHECK_EQ(sg_add(&t, at, px + i, 0), i); }
	CHECK_EQ(sg_find(&t, px + 4, 0, &at), -1);
	CHECK_EQ(sg_add(&t, at, px + 4, 0), -1);
	CHECK_EQ(sg_find(&t, px + 4, 0, &at), -1);   // (and nothing was put in)
	CHECK_EQ(sg_find(&t, px + 3, 0, &at), 3);
}

TEST(scene_tiles_a_season_cell_is_numbered_each_time_it_is_mixed)
{
	BYTE *d = t_gp_sheet(4, 350, TRUE);
	int c, r;
	REQUIRE(t_gp_mixed(d, &c, &r));
	const DWORD *m = t_gp_cell(d, 0, c, r);
	DWORD v = g_gpCell[r][c].ver;
	CHECK(m == g_gpCell[r][c].mix);
	CHECK(v != 0);
	t_gp_cell(d, 0, c, r);
	CHECK_EQ(g_gpCell[r][c].ver, v);              // drawn again: the same pixels, the same number
	CHECK(t_gp_cell(d, 2, c, r) == m);            // another tile in that cell: the same memory
	CHECK(g_gpCell[r][c].ver != v);
	t_gp_free(d);
}

/* ================================ the stamps sorted into the cells (sg_bin_*), and a sprite frame as the card keeps it */

static sc_job t_sg_job(const BYTE *idx, const DWORD *hd, int w, int h, int kind, int blit)
{
	sc_job j;
	memset(&j, 0, sizeof j);
	j.idx = idx; j.hd = hd; j.w = w; j.h = h; j.kind = kind; j.blit = (short)blit;
	return j;
}
static sg_bins t_sgB;
static sg_sort t_sgS;

TEST(scene_stamps_over_a_cell_stay_in_the_order_drawn)
{
	static const BYTE px[64 * 64]; static const DWORD hd[4 * 64 * 64];
	sc_job a = t_sg_job(px, hd, 40, 10, BT_TROOP, 0), b = t_sg_job(px, hd, 8, 8, BT_OTHER, 0);
	sg_bin_begin(&t_sgB, &t_sgS, 0, 0, 3, 3);
	CHECK(sg_bin_add(&t_sgB, &t_sgS, &b, 36, 4));    // the newest first
	CHECK(sg_bin_add(&t_sgB, &t_sgS, &a, 10, 0));    // over cells 0,0 and 1,0
	CHECK(sg_bin_add(&t_sgB, &t_sgS, &b, 500, 4));   // out of view: not kept
	CHECK(sg_bin_end(&t_sgB, &t_sgS));
	CHECK_EQ(t_sgB.nJob, 2); CHECK_EQ(t_sgB.nEnt, 3); CHECK_EQ(t_sgB.deep, 2);
	CHECK_EQ(t_sgB.bin[0] & 4095, 1); CHECK_EQ(t_sgB.job[t_sgB.ent[t_sgB.bin[0] >> 12]].w, 40);
	DWORD at = t_sgB.bin[1] >> 12;
	CHECK_EQ(t_sgB.bin[1] & 4095, 2);
	CHECK_EQ(t_sgB.job[t_sgB.ent[at]].w, 40); CHECK_EQ(t_sgB.job[t_sgB.ent[at + 1]].w, 8);
	CHECK_EQ(t_sgB.bin[80], 0);
}

TEST(scene_stamps_before_a_cell_drawn_again_are_let_go)
{
	static const BYTE px[64 * 64]; static const DWORD hd[4 * 64 * 64];
	sc_job a = t_sg_job(px, hd, 40, 10, BT_TROOP, 0), cell = t_sg_job(px, hd, 32, 32, BT_GROUND, 8), bare = t_sg_job(px, NULL, 10, 10, BT_TROOP, 0);
	sg_bin_begin(&t_sgB, &t_sgS, 0, 0, 3, 3);
	CHECK(sg_bin_add(&t_sgB, &t_sgS, &bare, 40, 4));   // no HD art: the layer stays as it is
	CHECK(sg_bin_add(&t_sgB, &t_sgS, &cell, 32, 0));
	CHECK(sg_bin_add(&t_sgB, &t_sgS, &a, 10, 0));
	CHECK(sg_bin_end(&t_sgB, &t_sgS));
	CHECK_EQ(t_sgB.nJob, 1);
	CHECK_EQ(t_sgB.bin[0] & 4095, 1);                  // kept over the cell beside it
	CHECK_EQ(t_sgB.bin[1], 0);
}

TEST(scene_stamps_too_many_for_the_lists_say_so)
{
	static const BYTE px[4]; static const DWORD hd[16];
	sc_job a = t_sg_job(px, hd, 2, 2, BT_OTHER, 0);
	BOOL ok = TRUE;
	sg_bin_begin(&t_sgB, &t_sgS, 0, 0, 1, 1);
	for (int i = 0; i < SG_DEEP; i++) ok = ok && sg_bin_add(&t_sgB, &t_sgS, &a, 4, 4);
	CHECK(ok); CHECK(sg_bin_end(&t_sgB, &t_sgS));
	sg_bin_begin(&t_sgB, &t_sgS, 0, 0, 1, 1);
	for (int i = 0; i <= SG_DEEP; i++) ok = ok && sg_bin_add(&t_sgB, &t_sgS, &a, 4, 4);
	CHECK(ok); CHECK(!sg_bin_end(&t_sgB, &t_sgS));      // more over one cell than its count can hold
	sg_bin_begin(&t_sgB, &t_sgS, 0, 0, 1, 1);
	for (int i = 0; i < SG_JOBS; i++) ok = ok && sg_bin_add(&t_sgB, &t_sgS, &a, 4, 4);
	CHECK(ok); CHECK(!sg_bin_add(&t_sgB, &t_sgS, &a, 4, 4));
}

TEST(scene_sprite_frame_packed_for_the_card)
{
	static const BYTE px[2] = { 7, 0 }, map[2] = { 1, 0 };
	static const DWORD hd[8] = { 0xff010203, 0xff040506, 1, 2, 0xff070809, 0xff0a0b0c, 3, 4 };
	BOOL halo = g_shHalo; g_shHalo = FALSE;
	DWORD out[8];
	sg_job j = { px, hd, map, 0, 0, 2, 1, BT_TROOP, 0 };
	int sh = troop_shade(px, hd, map, 2, 1, 0, 0);
	sg_pack(&j, out);
	CHECK_EQ(out[0], 0x07010203); CHECK_EQ(out[1], (DWORD)sh << 24 | 0x040506); CHECK_EQ(out[2], 0x070809); CHECK_EQ(out[3], 0x0a0b0c);
	for (int k = 4; k < 8; k++) CHECK_EQ(out[k], 0);    // (index 0: nothing, whatever its HD art holds)
	j.map = NULL; sg_pack(&j, out);
	CHECK_EQ(out[1], 0x040506);
	g_shHalo = halo;
}

static DWORD t_ink(DWORD u, DWORD ink, int k) { return bc_mix(u & 0xffffff, ink, k); }
/* One pixel as the card's shader (hd) goes through it, with today's bt_put on the layer in use: whether HD art shows. */
static BOOL t_sg_pixel(const BYTE *frame, int S, int x, int y, const sc_job *g)
{
	int f = y * S + x, k = y / 32 * 80 + x / 32;
	BYTE v = g->idx[(y & 31) * 32 + (x & 31)]; BOOL st = FALSE;
	const DWORD *h = g->hd + (y & 31) * 128 + (x & 31) * 2;
	if (v) bt_put(f, v, h, h + 64, frame[f] == v, BT_GROUND, 0);
	for (DWORD e = t_sgB.bin[k] >> 12, m = t_sgB.bin[k] & 4095; m; e++, m--) {
		const sg_job *j = &t_sgB.job[t_sgB.ent[e]];
		int c = x - j->x, r = y - j->y;
		if (c < 0 || r < 0 || c >= j->w || r >= j->h) continue;
		if (j->mark) {
			DWORD o = g_scOv[j->mark == SG_RING].px[j->at - (j->mark == SG_RING ? SC_OVPX : 0) + r * j->w + c], *p = g_btLayer + (size_t)f * 4;
			if (!o) continue;
			if (j->mark == SG_MARK) { if (!st) { st = TRUE; g_btValid[f] = g_btValid[f] && (o & 255) == frame[f]; } continue; }
			for (int b = 0; b < 4; b++) p[b] = t_ink(g_btValid[f] ? p[b] : frame[f] * 0x010203u, j->ink, o >> (8 * b) & 255);
			g_btValid[f] = 1; continue;
		}
		if (!(v = j->idx[r * j->w + c])) continue;
		if (j->kind == BT_OTHER && frame[f] != v) continue;
		if (frame[f] == v) st = FALSE;
		const DWORD *q = j->hd + r * 4 * j->w + 2 * c;
		bt_put(f, v, q, q + 2 * j->w, frame[f] == v, j->kind, j->kind == BT_TROOP && frame[f] == v ? troop_shade(j->idx, j->hd, j->map, j->w, j->h, r, c) : 0);
	}
	return g_btValid[f];
}

/* The sorted lists, gone through a pixel at a time with bt_put's rules, leave the battle layer bt_apply leaves going
 * through the whole list: random tiles, stamps and cells drawn again, over a frame that mostly shows the last one drawn. */
TEST(scene_stamps_sorted_give_the_layer_todays_queue_gives)
{
	enum { N = 5, S = N * 32, SPR = 12, JOBS = 260 };
	static BYTE frame[S * S], tile[4][1024], spr[SPR][48 * 48], map[SPR][48 * 48], sha[3][S * S], val[3][S * S], gnd[3][S * S];
	static DWORD thd[4][4096], shd[SPR][4 * 48 * 48], lay[3][4 * S * S], want[4 * S * S];
	static sc_job list[N * N + JOBS];
	Surface *back = g_back; static Surface sf;
	int fw = g_frameW, fh = g_frameH; DWORD *kl = g_btLayer; BYTE *ks = g_btShadow, *kv = g_btValid, *kg = g_btGnd; BOOL halo = g_shHalo;
	int mul[3]; memcpy(mul, g_shMul, sizeof mul);
	memset(&sf, 0, sizeof sf); sf.bits = frame; sf.pitch = S;
	g_back = &sf; g_frameW = g_frameH = S; g_shMul[0] = 116; g_shMul[1] = 120; g_shMul[2] = 124;
	static const BYTE val6[6] = { 0, 1, 2, 59, 105, 231 };   // (59: shadow; 105 and 231: winter's halo)
	srand(4);
	long long bad = 0, hd = 0, shaded = 0, badOv = 0, hidden = 0;
	for (int round = 0; round < 12; round++) {
		g_shHalo = round & 1;
		for (int i = 0; i < 4; i++) for (int k = 0; k < 4096; k++) { thd[i][k] = rand() * 977u & 0xffffff; if (k < 1024) tile[i][k] = val6[rand() % 6]; }
		for (int i = 0; i < SPR; i++) for (int k = 0; k < 4 * 48 * 48; k++) { shd[i][k] = rand() % 3 ? rand() * 1301u & 0xffffff : rand() & 0x0f; if (k < 48 * 48) { spr[i][k] = val6[rand() % 6]; map[i][k] = spr[i][k] && rand() % 2; } }
		int n = 0;
		for (int i = 0; i < N * N + JOBS; i++) {
			BOOL cell = i < N * N || rand() % 8 == 0;
			int c = i < N * N ? i % N : rand() % N, r = i < N * N ? i / N : rand() % N, k = rand() % 4, s = rand() % SPR, kind = rand() % 3;
			list[n] = cell ? t_sg_job(tile[k], thd[k], 32, 32, BT_GROUND, 8) : t_sg_job(spr[s], shd[s], 1 + rand() % 48, 1 + rand() % 48, kind, 0);
			list[n].x = cell ? c * 32 : rand() % (S + 40) - 40; list[n].y = cell ? r * 32 : rand() % (S + 40) - 40;
			if (!cell && kind == BT_TROOP) list[n].map = map[s];
			n++;
		}
		memset(frame, 0, sizeof frame);
		for (int i = 0; i < n; i++) for (int r = 0; r < list[i].h; r++) for (int c = 0; c < list[i].w; c++) {
			int x = list[i].x + c, y = list[i].y + r; BYTE v = list[i].idx[r * list[i].w + c];
			if (v && x >= 0 && y >= 0 && x < S && y < S) frame[y * S + x] = rand() % 10 ? v : val6[rand() % 6];
		}
		for (int t = 0; t < 2; t++) {
			memset(sha[t], 0, sizeof sha[t]); memset(val[t], 0, sizeof val[t]); memset(gnd[t], 0, sizeof gnd[t]); memset(lay[t], 0, sizeof lay[t]);
			g_btLayer = lay[t]; g_btShadow = sha[t]; g_btValid = val[t]; g_btGnd = gnd[t];
			if (!t) {
				for (int i = 0; i < n; i++) {
					bt_job j = { list[i].idx, list[i].hd, list[i].map, list[i].x, list[i].y, list[i].w, list[i].h, list[i].kind };
					if (list[i].blit == 8) { bt_job e = j; e.idx = NULL; bt_apply(&e, 0, S); }
					bt_apply(&j, 0, S);
				}
				continue;
			}
			int last[N * N];   // the cell record: the tile each cell was last drawn with
			for (int i = 0; i < n; i++) if (list[i].blit == 8) last[list[i].y / 32 * N + list[i].x / 32] = i;
			sg_bin_begin(&t_sgB, &t_sgS, 0, 0, N - 1, N - 1);
			for (int i = n - 1; i >= 0; i--) REQUIRE(sg_bin_add(&t_sgB, &t_sgS, &list[i], list[i].x, list[i].y));
			REQUIRE(sg_bin_end(&t_sgB, &t_sgS));
			for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) {
				t_sg_pixel(frame, S, x, y, &list[last[y / 32 * N + x / 32]]);
			}
		}
		{   // letters drawn over the finished field, some over others, then rings: what today shows of the layer, and the card's
			static BYTE f1[S * S], was[32 * 32];
			memcpy(f1, frame, sizeof f1);
			sc_ov_none(0); sc_ov_none(1);
			for (int q = 0; q < 60; q++) {
				int w = 4 + rand() % 28, h = 4 + rand() % 28, x = rand() % (S - w), y = rand() % (S - h);
				for (int r = 0; r < h; r++) for (int c = 0; c < w; c++) { was[r * w + c] = f1[(y + r) * S + x + c]; if (rand() % 3) f1[(y + r) * S + x + c] = val6[rand() % 6]; }
				sc_ov_diff(x, y, w, h, f1 + y * S + x, S, was, w, 0, 0, 0);
			}
			memset(sha[2], 0, sizeof sha[2]); memset(val[2], 0, sizeof val[2]); memset(gnd[2], 0, sizeof gnd[2]); memset(lay[2], 0, sizeof lay[2]);
			for (int f = 0; f < S * S; f++) {   // today: the layer as it is, where its index is still the frame's
				BOOL on = val[0][f] && sha[0][f] == f1[f];
				if (!on && val[0][f]) hidden++;
				want[f * 4] = 0xffffffff;
				if (on) memcpy(want + f * 4, lay[0] + f * 4, 16);
			}
			for (int q = 0; q < 12; q++) {
				int w = 20, h = 10, x = rand() % (S - w), y = rand() % (S - h); DWORD ink = rand() * 977u & 0xffffff;
				DWORD *o = sc_ov_new(1, x, y, w, h, ink, 0); REQUIRE(o);
				for (int i = 0; i < w * h; i++) if (rand() % 2) {
					int f = (y + i / w) * S + x + i % w; BOOL on = want[f * 4] != 0xffffffff;
					for (int b = 0; b < 4; b++) { int cov = rand() % 231; o[i] |= (DWORD)cov << (8 * b); want[f * 4 + b] = t_ink(on ? want[f * 4 + b] : f1[f] * 0x010203u, ink, cov); }
					if (!o[i]) o[i] = 0, want[f * 4] = want[f * 4];   // (no share at all: not recorded, bc_ring leaves it out)
				}
			}
			g_btLayer = lay[2]; g_btShadow = sha[2]; g_btValid = val[2]; g_btGnd = gnd[2];
			int last[N * N];
			for (int i = 0; i < n; i++) if (list[i].blit == 8) last[list[i].y / 32 * N + list[i].x / 32] = i;
			sg_bin_begin(&t_sgB, &t_sgS, 0, 0, N - 1, N - 1);
			for (int i = g_scOv[1].n - 1; i >= 0; i--) REQUIRE(sg_bin_mark(&t_sgB, &t_sgS, &g_scOv[1].o[i], SG_RING, 0, 0, NULL));
			for (int i = g_scOv[0].n - 1; i >= 0; i--) REQUIRE(sg_bin_mark(&t_sgB, &t_sgS, &g_scOv[0].o[i], SG_MARK, 0, 0, NULL));
			for (int i = n - 1; i >= 0; i--) REQUIRE(sg_bin_add(&t_sgB, &t_sgS, &list[i], list[i].x, list[i].y));
			REQUIRE(sg_bin_end(&t_sgB, &t_sgS));
			for (int y = 0; y < S; y++) for (int x = 0; x < S; x++) {
				int f = y * S + x; BOOL on = t_sg_pixel(f1, S, x, y, &list[last[y / 32 * N + x / 32]]);
				if (on != (want[f * 4] != 0xffffffff)) badOv++;
				else if (on) for (int b = 0; b < 4; b++) if ((lay[2][f * 4 + b] ^ want[f * 4 + b]) & 0xffffff) { badOv++; break; }
			}
			sc_ov_none(0); sc_ov_none(1);
		}
		for (int f = 0; f < S * S; f++) {
			if (val[0][f] != val[1][f] || (val[0][f] && (memcmp(lay[0] + 4 * f, lay[1] + 4 * f, 16) || sha[0][f] != sha[1][f] || gnd[0][f] != gnd[1][f]))) bad++;
			hd += val[0][f]; shaded += val[0][f] && gnd[0][f] >= 2;
		}
	}
	CHECK_EQ(bad, 0); CHECK_EQ(badOv, 0);
	CHECK(hidden > 10000);                              // (letters did hide HD art)
	CHECK(hd > 100000); CHECK(shaded > 5000);          // (the frames do show the stamps and their shadows)
	g_back = back; g_frameW = fw; g_frameH = fh; g_btLayer = kl; g_btShadow = ks; g_btValid = kv; g_btGnd = kg; g_shHalo = halo; memcpy(g_shMul, mul, sizeof mul);
}

/* ================================ the letters, the box and the rings over the field (sc_ov_*) */

TEST(scene_marks_keep_only_the_pixels_that_changed)
{
	static const BYTE was[8] = { 1, 2, 3, 4, 5, 6, 7, 8 }, now[8] = { 1, 9, 3, 4, 5, 6, 7, 0 };
	sc_ov_none(0);
	sc_ov_diff(10, 20, 4, 2, was, 4, was, 4, 0, 0, 0);
	CHECK_EQ(g_scOv[0].n, 0);                    // the same letter again: nothing
	sc_ov_diff(10, 20, 4, 2, now, 4, was, 4, 3, 0, 0);
	CHECK_EQ(g_scOv[0].n, 1); CHECK_EQ(g_scOv[0].used, 8); CHECK_EQ(g_scOv[0].o[0].out, 3);
	for (int i = 0; i < 8; i++) CHECK_EQ(g_scOv[0].px[i], (DWORD)(i == 1 ? 256 | 2 | 9 << 16 : i == 7 ? 256 | 8 : 0));
	sc_ov_none(0);
}

TEST(scene_marks_too_many_say_so)
{
	sc_ov_none(1);
	CHECK(sc_ov_new(1, 0, 0, 256, 255, 0, 0) != NULL);
	CHECK(sc_ov_new(1, 0, 0, 256, 2, 0, 0) == NULL);
	CHECK(g_scOv[1].over); CHECK_EQ(g_scOv[1].n, 1);
	sc_ov_none(1);
	CHECK(!g_scOv[1].over);
	for (int i = 0; i < SC_OVN; i++) sc_ov_new(1, 0, 0, 1, 1, 0, 0);
	CHECK(!g_scOv[1].over);
	CHECK(sc_ov_new(1, 0, 0, 1, 1, 0, 0) == NULL); CHECK(g_scOv[1].over);
	sc_ov_none(1);
}

/* A letter with no room holds the scene off until the game draws its own cell again, whatever letters stay elsewhere. */
TEST(scene_a_letter_with_no_room_is_forgiven_when_its_cell_is_drawn_again)
{
	static DWORD cellN[80 * 80];
	DWORD call = g_scCallNo;
	memset(cellN, 0, sizeof cellN);
	g_scCallNo = 7;
	sc_ov_none(0);
	CHECK(sc_ov_new(0, 100, 100, 20, 10, 0, 0) != NULL);                       // a help line that stays (world cells 3,3)
	CHECK(sc_ov_new(0, 200, 100, 300, 300, 0, 0) == NULL);
	g_scOv[0].nLost = 0;
	for (int i = 0; i < SC_LOST + 3; i++) CHECK(sc_ov_new(0, 320, 40, 32, SC_OVPX, 0, 0) == NULL);   // (more than are kept apart)
	CHECK_EQ(g_scOv[0].nLost, SC_LOST); CHECK(g_scOv[0].over);
	for (int i = 0; i < SC_LOST; i++) g_scOv[0].lost[i].h = 20;               // cell 10,1
	cellN[3 * 80 + 4] = 8;
	sc_ov_prune(&g_scOv[0], cellN, 0, 0);
	CHECK(g_scOv[0].over); CHECK_EQ(g_scOv[0].n, 1);                           // another cell drawn: still lost
	cellN[1 * 80 + 10] = 8;
	sc_ov_prune(&g_scOv[0], cellN, 0, 0);
	CHECK(!g_scOv[0].over); CHECK_EQ(g_scOv[0].nLost, 0); CHECK_EQ(g_scOv[0].n, 1);   // its own: known again, the help line kept
	sc_ov_none(0); g_scCallNo = call;
}

/* Two draw calls in one list: dropping what the second hides gives the card the very same lists for each cell. */
TEST(scene_joined_draw_calls_lose_only_what_is_hidden)
{
	enum { N = 6, A = 900, B = 500 };
	static sc_job a[A + B], full[A + B];
	static BYTE px[64 * 64]; static DWORD hd[4 * 64 * 64];
	static sg_job wantJ[SG_ENT]; static DWORD wantB[80 * 80];
	srand(11);
	int dropped = 0;
	for (int round = 0; round < 40; round++) {
		int dx = (rand() % 5) * 32 + 7, dy = (rand() % 5) * 32 + 3;
		for (int i = 0; i < A + B; i++) {
			BOOL cell = rand() % 3 == 0;
			full[i] = t_sg_job(px, hd, cell ? 32 : 1 + rand() % 64, cell ? 32 : 1 + rand() % 64, cell ? BT_GROUND : rand() % 3, cell ? 8 : 0);
			full[i].x = (cell ? rand() % N * 32 : rand() % (N * 32 + 60) - 60) - dx; full[i].y = (cell ? rand() % N * 32 : rand() % (N * 32 + 60) - 60) - dy;
			full[i].strayAt = i;   // (to tell them apart)
		}
		memcpy(a, full, sizeof a);
		int n = sc_fin_drop(a, A, full + A, B, dx, dy);
		dropped += A - n;
		memcpy(a + n, full + A, B * sizeof *a);
		for (int t = 0; t < 2; t++) {
			const sc_job *l = t ? a : full; int m = t ? n + B : A + B;
			sg_bin_begin(&t_sgB, &t_sgS, 0, 0, N - 1, N - 1);
			for (int i = m - 1; i >= 0; i--) REQUIRE(sg_bin_add(&t_sgB, &t_sgS, &l[i], l[i].x + dx, l[i].y + dy));
			REQUIRE(sg_bin_end(&t_sgB, &t_sgS));
			if (!t) { memcpy(wantB, t_sgB.bin, sizeof wantB); for (int e = 0; e < t_sgB.nEnt; e++) wantJ[e] = t_sgB.job[t_sgB.ent[e]]; continue; }
			CHECK(memcmp(wantB, t_sgB.bin, sizeof wantB) == 0);
			int bad = 0;
			for (int e = 0; e < t_sgB.nEnt; e++) { const sg_job *p = &wantJ[e], *q = &t_sgB.job[t_sgB.ent[e]]; bad += p->x != q->x || p->y != q->y || p->w != q->w || p->h != q->h || p->kind != q->kind || p->clear != q->clear; }
			CHECK_EQ(bad, 0);
		}
	}
	CHECK(dropped > 40 * A / 2);
}

/* The rows under the army bar when the card zooms: the same as the whole picture lit and zoomed by the processor. */
TEST(zoomed_rows_under_the_bar_match_the_whole_picture_zoomed)
{
	enum { W = 160, H = 130, TOP = 24, FW = 120, FH = H - TOP };
	static DWORD src[W * H], lit[W * H], want[W * H], got[W * H], map[BL_N * BL_N];
	static int xi[FW], yi[FH]; static BYTE xw[FW], yw[FH];
	srand(6);
	for (int i = 0; i < W * H; i++) src[i] = rand() * 977u & 0xffffff;
	for (int i = 0; i < BL_N * BL_N; i++) map[i] = rand() * 1301u & 0xffffff;
	for (int x = 0; x < FW; x++) { float f = 13.3f + (x + 0.5f) / 1.5f - 0.5f; xi[x] = (int)f; xw[x] = (BYTE)((f - xi[x]) * 256); }
	for (int y = 0; y < FH; y++) { float f = 30.1f + (y + 0.5f) / 1.4f - 0.5f; yi[y] = min(FH - 1, (int)f); yw[y] = (BYTE)((f - (int)f) * 256); }
	const DWORD *keepMap = g_blg.map; BOOL lean = g_scLean;
	g_scLean = FALSE;
	SetRectEmpty(&g_blMenu);
	for (int light = 0; light < 2; light++) {
		memcpy(lit, src, sizeof lit); memset(want, 0, sizeof want); memset(got, 0, sizeof got);
		g_bla.map = map; g_bla.px = lit; g_bla.w = W; g_bla.s = 2; g_bla.top = TOP; g_bla.rows = H; g_bla.cols = FW;
		g_bla.tdx = g_bla.tdy = BL_R / 64.0f; g_bla.tx0 = 40.3f; g_bla.ty0 = 55.7f;
		if (light) for (int b = 0; b * BT_BAND < H - TOP; b++) bl_rows_job(b, 0);
		g_wz = (wz_job){ lit, want, W, H, TOP, FW, FH, xi, yi, xw, yw };
		memcpy(want, src, (size_t)W * TOP * 4);
		for (int b = 0; b * BT_BAND < H; b++) wz_rows_job(b, 0);
		g_wz.src = src; g_wz.out = got; g_wzCard = TRUE; g_blg.map = light ? map : NULL;
		wz_need_rows(got, 10, 60); wz_need_rows(got, 97, H + 20);
		int bad = 0, over = 0;
		for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) { BOOL in = (y >= 10 && y < 60) || y >= 97; if (in) bad += got[y * W + x] != want[y * W + x]; else over += got[y * W + x] != 0; }
		CHECK_EQ(bad, 0); CHECK_EQ(over, 0);
		g_wzCard = FALSE;
		memset(got, 0, sizeof got); wz_need_rows(got, 0, H); CHECK_EQ(got[H / 2 * W], 0);   // (not the card's zoom: nothing made)
	}
	g_blg.map = keepMap; g_scLean = lean;
}

TEST(scene_marks_go_over_the_stamps_they_were_drawn_after)
{
	static const BYTE px[64] = { 1 }; static const DWORD hd[256] = { 0 };
	sc_job a = t_sg_job(px, hd, 8, 8, BT_TROOP, 0);
	sc_ov letter = { 2, 2, 4, 4, 0, 7, 0 }, ring = { 0, 0, 40, 6, 0xf0d050, 9, 0 };
	sg_bin_begin(&t_sgB, &t_sgS, 0, 0, 3, 3);
	CHECK(sg_bin_mark(&t_sgB, &t_sgS, &ring, SG_RING, 0, 0, NULL));     // the newest first
	CHECK(sg_bin_mark(&t_sgB, &t_sgS, &letter, SG_MARK, 0, 0, NULL));
	CHECK(sg_bin_add(&t_sgB, &t_sgS, &a, 0, 0));
	CHECK(sg_bin_end(&t_sgB, &t_sgS));
	DWORD b = t_sgB.bin[0]; const DWORD *e = t_sgB.ent + (b >> 12);
	CHECK_EQ(b & 4095, 3);
	CHECK_EQ(t_sgB.job[e[0]].mark, 0); CHECK_EQ(t_sgB.job[e[1]].mark, SG_MARK); CHECK_EQ(t_sgB.job[e[2]].mark, SG_RING);
	CHECK_EQ(t_sgB.job[e[1]].at, 7); CHECK_EQ(t_sgB.job[e[2]].at, 9 + SC_OVPX); CHECK_EQ(t_sgB.job[e[2]].ink, 0xf0d050);
	CHECK_EQ(t_sgB.bin[1] & 4095, 1);                              // the ring reaches into the next cell
}

/* A letter the game doesn't draw again stays in the frame over the next draw calls, until the cell under it is drawn. */
TEST(scene_marks_stay_until_their_cell_is_drawn_again)
{
	static DWORD cellN[80 * 80]; DWORD call = g_scCallNo;
	memset(cellN, 0, sizeof cellN);
	static const BYTE was[40] = { 0 }; BYTE now[40]; memset(now, 5, sizeof now);
	sc_ov_none(0);
	g_scCallNo = 7;
	sc_ov_diff(28, 2, 8, 1, now, 8, was, 8, 0, 0, 0);      // over cells 0 and 1
	sc_ov_diff(70, 2, 4, 1, now, 4, was, 4, 0, 0, 0);      // cell 2
	cellN[0] = 8; cellN[2] = 8;                      // the next call draws cells 0 and 2 again
	CHECK_EQ(g_scOv[0].n, 3);                        // (one a cell)
	sc_ov_prune(&g_scOv[0], cellN, 0, 0);
	CHECK_EQ(g_scOv[0].n, 1); CHECK_EQ(g_scOv[0].used, 4); CHECK_EQ(g_scOv[0].o[0].x, 32);
	sg_bin_begin(&t_sgB, &t_sgS, 0, 0, 3, 3);
	CHECK(sg_bin_mark(&t_sgB, &t_sgS, &g_scOv[0].o[0], SG_MARK, 0, 0, cellN));
	CHECK(sg_bin_end(&t_sgB, &t_sgS));
	CHECK_EQ(t_sgB.bin[0] & 4095, 0); CHECK_EQ(t_sgB.bin[1] & 4095, 1);   // gone in cell 0, still in cell 1
	cellN[1] = 9;
	sc_ov_prune(&g_scOv[0], cellN, 0, 0);
	CHECK_EQ(g_scOv[0].n, 0);
	g_scCallNo = call;
}

/* The help line is drawn over itself each frame, its shadow first: one record a pixel, with what was there before the first. */
TEST(scene_marks_drawn_over_themselves_stay_one)
{
	BYTE ground[8], shadow[8], ink[8], troop[8];
	memset(ground, 70, 8); memset(shadow, 59, 8); memset(ink, 12, 8); memset(troop, 33, 8);
	sc_ov_none(0);
	sc_ov_diff(0, 0, 8, 1, shadow, 8, ground, 8, 0, 0, 0);
	for (int i = 0; i < 5000; i++) { sc_ov_diff(0, 0, 8, 1, ink, 8, shadow, 8, 0, 0, 0); sc_ov_diff(0, 0, 8, 1, shadow, 8, ink, 8, 0, 0, 0); }
	CHECK_EQ(g_scOv[0].n, 1); CHECK(!g_scOv[0].over);
	CHECK_EQ(g_scOv[0].px[3], 256 | 70 | 59 << 16);
	sc_ov_diff(0, 0, 8, 1, ink, 8, troop, 8, 0, 0, 0);   // something else was drawn over it since: a record of its own
	CHECK_EQ(g_scOv[0].n, 2);
	CHECK_EQ(g_scOv[0].px[g_scOv[0].o[1].at], 256 | 33 | 12 << 16);
	sc_ov_none(0);
}

TEST(sieges_are_never_tilted_not_even_paused)
{
	BOOL b = g_b25dSet, t = g_tiltSet, h = g_hgSet, hh = g_hgHooked, l = g_battleLight, tl = g_tilt, hg = g_highGround, gp = g_gpuWanted, z = g_battleZoomSet;
	int was = g_b25dSiege, sg = *(int *)0x0053e8fc;
	g_b25dSet = g_tiltSet = g_hgSet = g_hgHooked = TRUE; g_gpuWanted = FALSE; g_battleZoomSet = FALSE;   // (no zoom: bl_check builds nothing)
	*(int *)0x0053e8fc = 0; g_b25dSiege = -1;
	bl_check();
	CHECK(g_battleLight); CHECK(g_highGround);
	g_tilt = TRUE;                               // as with a card
	*(int *)0x0053e8fc = 1;                      // the next battle is a siege: from its first picture on
	bl_check();
	CHECK(!g_battleLight); CHECK(!g_tilt); CHECK(!g_highGround);
	*(int *)0x0053e8fc = 0;                      // and a field battle after it has its 2.5D again
	bl_check();
	CHECK(g_battleLight); CHECK(g_highGround);
	*(int *)0x0053e8fc = sg; g_b25dSiege = was;
	g_b25dSet = b; g_tiltSet = t; g_hgSet = h; g_hgHooked = hh; g_battleLight = l; g_tilt = tl; g_highGround = hg; g_gpuWanted = gp; g_battleZoomSet = z;
}
