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
