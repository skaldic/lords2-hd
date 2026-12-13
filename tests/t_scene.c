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

/* The sorted lists, gone through a pixel at a time with bt_put's rules, leave the battle layer bt_apply leaves going
 * through the whole list: random tiles, stamps and cells drawn again, over a frame that mostly shows the last one drawn. */
TEST(scene_stamps_sorted_give_the_layer_todays_queue_gives)
{
	enum { N = 5, S = N * 32, SPR = 12, JOBS = 260 };
	static BYTE frame[S * S], tile[4][1024], spr[SPR][48 * 48], map[SPR][48 * 48], sha[2][S * S], val[2][S * S], gnd[2][S * S];
	static DWORD thd[4][4096], shd[SPR][4 * 48 * 48], lay[2][4 * S * S];
	static sc_job list[N * N + JOBS];
	Surface *back = g_back; static Surface sf;
	int fw = g_frameW, fh = g_frameH; DWORD *kl = g_btLayer; BYTE *ks = g_btShadow, *kv = g_btValid, *kg = g_btGnd; BOOL halo = g_shHalo;
	int mul[3]; memcpy(mul, g_shMul, sizeof mul);
	memset(&sf, 0, sizeof sf); sf.bits = frame; sf.pitch = S;
	g_back = &sf; g_frameW = g_frameH = S; g_shMul[0] = 116; g_shMul[1] = 120; g_shMul[2] = 124;
	static const BYTE val6[6] = { 0, 1, 2, 59, 105, 231 };   // (59: shadow; 105 and 231: winter's halo)
	srand(4);
	long long bad = 0, hd = 0, shaded = 0;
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
				int f = y * S + x, k = y / 32 * 80 + x / 32;
				const sc_job *g = &list[last[y / 32 * N + x / 32]];
				BYTE v = g->idx[(y & 31) * 32 + (x & 31)];
				const DWORD *h = g->hd + (y & 31) * 128 + (x & 31) * 2;
				if (v) bt_put(f, v, h, h + 64, frame[f] == v, BT_GROUND, 0);
				for (DWORD e = t_sgB.bin[k] >> 12, m = t_sgB.bin[k] & 4095; m; e++, m--) {
					const sg_job *j = &t_sgB.job[t_sgB.ent[e]];
					int c = x - j->x, r = y - j->y;
					if (c < 0 || r < 0 || c >= j->w || r >= j->h || !(v = j->idx[r * j->w + c])) continue;
					if (j->kind == BT_OTHER && frame[f] != v) continue;
					const DWORD *q = j->hd + r * 4 * j->w + 2 * c;
					bt_put(f, v, q, q + 2 * j->w, frame[f] == v, j->kind, j->kind == BT_TROOP && frame[f] == v ? troop_shade(j->idx, j->hd, j->map, j->w, j->h, r, c) : 0);
				}
			}
		}
		for (int f = 0; f < S * S; f++) {
			if (val[0][f] != val[1][f] || (val[0][f] && (memcmp(lay[0] + 4 * f, lay[1] + 4 * f, 16) || sha[0][f] != sha[1][f] || gnd[0][f] != gnd[1][f]))) bad++;
			hd += val[0][f]; shaded += val[0][f] && gnd[0][f] >= 2;
		}
	}
	CHECK_EQ(bad, 0);
	CHECK(hd > 100000); CHECK(shaded > 5000);          // (the frames do show the stamps and their shadows)
	g_back = back; g_frameW = fw; g_frameH = fh; g_btLayer = kl; g_btShadow = ks; g_btValid = kv; g_btGnd = kg; g_shHalo = halo; memcpy(g_shMul, mul, sizeof mul);
}
