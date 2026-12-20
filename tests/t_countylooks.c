/* t_countylooks.c - County looks ([Experimental] CountyLooks 0/1/2): each county's look from happiness (one's own
 * counties only) and enemy armies or burning industries (anyone's), the tint key of a cell, its neighbours from the
 * map's table, the scars, the county's colour and where it eases off, the tile cache, and the fires.
 * Counties: records of 0x300 bytes at 0x0053f9b0; +5 owner, +0x0c happiness, +0x296 + k*0x18 an industry's burning.
 * Map objects: 0x1a4 bytes at 0x0052f0b0; +0 lord, +8 type (1 army), +0x10 county, +0x168 men.
 * Cells: 8 bytes at 0x00522f90; +0 state, +1 flags (0x20 field), +7 county. Map table: 0x0055cea0, 65 columns x 129 rows. */

#define CL_C(c, off) (*(BYTE *)(0x0053f9b0 + (c) * 0x300 + (off)))
#define CL_OBJ(a, off) (*(BYTE *)(0x0052f0b0 + (a) * 0x1a4 + (off)))

static void t_cl_world(void)   // three counties: 1 and 2 the player's (lord 1), 3 lord 2's; no armies
{
	*(int *)0x0056d5dc = 3;
	*(int *)0x0057c8cc = 1;
	for (int c = 1; c <= 3; c++) {
		memset((BYTE *)0x0053f9b0 + c * 0x300, 0, 0x300);
		CL_C(c, 5) = c == 3 ? 2 : 1;
		CL_C(c, 0x0c) = 60;
	}
	for (int a = 1; a <= 150; a++) memset((BYTE *)0x0052f0b0 + a * 0x1a4, 0, 0x1a4);
	g_countyLooks = 2;
}

TEST(county_looks_happiness_bands_own_counties)
{
	t_cl_world();
	int h[] = { 0, 24, 25, 50, 51, 75, 76, 100 }, want[] = { CL_RUINED, CL_RUINED, CL_STRUGGLING, CL_STRUGGLING, CL_NORMAL,
		CL_NORMAL, CL_THRIVING, CL_THRIVING };
	for (int i = 0; i < 8; i++) {
		CL_C(1, 0x0c) = (BYTE)h[i];
		cl_update();
		CHECK_EQ(g_clLook[1], want[i]);
	}
	g_countyLooks = FALSE;
	CL_C(1, 0x0c) = 5;
	cl_update();
	CHECK_EQ(g_clLook[1], 0);   // off: nothing
	g_countyLooks = 2;
}

TEST(county_looks_stay_off_without_the_widened_redraw)   // Wide=0: h_redraw_map is not hooked, so nothing would reset them
{
	t_cl_world();
	CL_C(1, 0x0c) = 5;
	g_clNoWide = TRUE;
	cl_update();
	CHECK_EQ(g_clLook[1], 0);
	char v[64]; BOOL rs = FALSE;
	menu_value(M_CLOOKS, v, sizeof v, &rs);
	CHECK(strstr(v, "Medium") && strstr(v, "needs widescreen"));
	g_clNoWide = FALSE;
	cl_update();
	CHECK_EQ(g_clLook[1], CL_RUINED);
	menu_value(M_CLOOKS, v, sizeof v, &rs);
	CHECK(!strstr(v, "needs widescreen"));
}

TEST(county_looks_never_read_another_lords_happiness)
{
	t_cl_world();
	CL_C(3, 0x0c) = 3;          // lord 2's county in revolt: hidden from the player, so no look
	cl_update();
	CHECK_EQ(g_clLook[3], CL_NORMAL);
	CL_C(3, 0x0c) = 95;
	cl_update();
	CHECK_EQ(g_clLook[3], CL_NORMAL);
	CL_C(2, 5) = 0;             // nobody's county: the same
	CL_C(2, 0x0c) = 3;
	cl_update();
	CHECK_EQ(g_clLook[2], CL_NORMAL);
	*(int *)0x0057c8cc = 2;     // seen by lord 2 (another PC in multiplayer): its own county's look, not the first lord's
	CL_C(1, 0x0c) = 3;
	cl_update();
	CHECK_EQ(g_clLook[3], CL_THRIVING);
	CHECK_EQ(g_clLook[1], CL_NORMAL);
}

static void t_cl_table(void);
static int t_cl_rec(int c, int r);
TEST(county_looks_pillaged_by_another_lords_army_or_a_burning_industry)
{
	t_cl_world();
	t_cl_table();
	for (int c = 6; c <= 8; c++) ((BYTE *)0x00522f90)[t_cl_rec(c, 18) + 1] = 0x20;   // county 1's fields, all barren
	CL_OBJ(1, 0) = 2; CL_OBJ(1, 8) = 1; CL_OBJ(1, 0x10) = 1; *(int *)(0x0052f0b0 + 1 * 0x1a4 + 0x168) = 200;
	CL_OBJ(2, 0) = 1; CL_OBJ(2, 8) = 1; CL_OBJ(2, 0x10) = 2; *(int *)(0x0052f0b0 + 2 * 0x1a4 + 0x168) = 200;   // own army at home
	CL_OBJ(3, 0) = 1; CL_OBJ(3, 8) = 3; CL_OBJ(3, 0x10) = 3; *(int *)(0x0052f0b0 + 3 * 0x1a4 + 0x168) = 200;   // not an army
	CL_C(1, 0x0c) = 90;
	cl_update();
	CHECK_EQ(g_clLook[1], CL_PILLAGED);   // enemy inside: no longer thriving
	CHECK_EQ(g_clLook[2], CL_NORMAL);
	CHECK_EQ(g_clLook[3], CL_NORMAL);
	*(int *)(0x0052f0b0 + 1 * 0x1a4 + 0x168) = 0;   // an empty army record
	CL_C(3, 0x296 + 2 * 0x18) = 3;                    // lord 2's mine burns: seen on the map by everyone
	cl_update();
	CHECK_EQ(g_clLook[1], CL_THRIVING);
	CHECK_EQ(g_clLook[3], CL_PILLAGED);
	CL_C(3, 0x296 + 2 * 0x18) = 2;                    // a season later the fire is out
	cl_update();
	CHECK_EQ(g_clLook[3], CL_NORMAL);
}

static int t_cl_key(int rec) { cl_update(); return cl_key(rec); }   // (keys are kept for a redraw: cl_update starts one)

TEST(county_looks_cell_keys)
{
	t_cl_world();
	BYTE *cell = (BYTE *)0x00522f90 + 0x100;
	memset(cell, 0, 8);
	cell[7] = 1;
	*(int *)(0x0053fa20 + 1 * 0x300) = 0x200;          // the county's town is another cell
	CL_C(1, 0x0c) = 60;
	CHECK_EQ(t_cl_key(0x100), 0);                      // a normal county: nothing
	CL_C(1, 0x0c) = 10;
	CHECK_EQ(t_cl_key(0x100), CL_RUINED | CK_OPEN << 3 | 1 << 8);
	CHECK(cl_scarred(t_cl_key(0x100)));
	cell[1] = 0x20; cell[0] = 0;                        // barren field
	CHECK_EQ(CL_KEY_KIND(t_cl_key(0x100)), CK_SCORCH);
	cell[0] = 0x1a;                                     // being reclaimed
	CHECK_EQ(CL_KEY_KIND(t_cl_key(0x100)), CK_SCORCH);
	cell[0] = 1;
	CHECK_EQ(CL_KEY_KIND(t_cl_key(0x100)), CK_FALLOW);
	cell[0] = 0x14;                                     // a meadow in a ruined county: no tint of its own, but the county's colour
	CHECK_EQ(t_cl_key(0x100), CL_RUINED | CK_CROP << 3 | 1 << 8);
	CHECK(!cl_scarred(t_cl_key(0x100)));
	cell[1] = 0; cell[0] = 0;
	*(int *)(0x0053fa20 + 1 * 0x300) = 0x100;          // the town's own cell: no scars on it
	CHECK_EQ(CL_KEY_KIND(t_cl_key(0x100)), CK_PLAIN);
	CHECK(!cl_scarred(t_cl_key(0x100)));
	*(int *)(0x0053fa20 + 1 * 0x300) = 0x200;
	CL_C(1, 0x0c) = 40;                                 // struggling: open land untouched
	CHECK_EQ(t_cl_key(0x100), 0);
	cell[1] = 0x20; cell[0] = 1;
	CHECK_EQ(t_cl_key(0x100), CL_STRUGGLING | CK_FALLOW << 3 | 1 << 8);
	CL_C(1, 0x0c) = 90;                                 // thriving: crops only
	CHECK_EQ(t_cl_key(0x100), 0);
	cell[1] = 0;
	CHECK_EQ(t_cl_key(0x100), 0);
	cell[1] = 0x20; cell[0] = 5;
	CHECK_EQ(t_cl_key(0x100), CL_THRIVING | CK_CROP << 3 | 1 << 8);
}

// A map table round column 10, row 20 (records 8 apart from 0x400), every cell open land of county 1.
static void t_cl_table(void)
{
	memset((void *)0x0055cea0, 0xff, 65 * 4 * 129);   // (0xffffffff: as sea, 0xfff0000 and up)
	for (int r = 16; r <= 24; r++)
		for (int c = 6; c <= 14; c++) {
			int rec = 0x400 + (r * 16 + c) * 8;
			*(int *)(0x0055cea0 + c * 4 + r * 0x104) = rec;
			memset((BYTE *)0x00522f90 + rec, 0, 8);
			((BYTE *)0x00522f90)[rec + 7] = 1;
		}
}
static int t_cl_rec(int c, int r) { return 0x400 + (r * 16 + c) * 8; }

// An army of another lord makes a county look pillaged only once a third of its fields, two at least, are wrecked.
TEST(county_looks_an_army_alone_ruins_nothing)
{
	t_cl_world();
	t_cl_table();
	BYTE *cells = (BYTE *)0x00522f90;
	for (int c = 6; c <= 14; c++) { cells[t_cl_rec(c, 18) + 1] = 0x20; cells[t_cl_rec(c, 18)] = 2; }   // nine fields in use
	CL_OBJ(1, 0) = 2; CL_OBJ(1, 8) = 1; CL_OBJ(1, 0x10) = 1; *(int *)(0x0052f0b0 + 1 * 0x1a4 + 0x168) = 200;
	cl_update();
	CHECK_EQ(g_clLook[1], CL_NORMAL);
	CL_C(1, 0x0c) = 90;
	cl_update();
	CHECK_EQ(g_clLook[1], CL_THRIVING);
	cells[t_cl_rec(6, 18)] = cells[t_cl_rec(7, 18)] = 0;
	cl_update();
	CHECK_EQ(g_clLook[1], CL_THRIVING);   // two of nine
	cells[t_cl_rec(8, 18)] = 0x17;        // being reclaimed
	cl_update();
	CHECK_EQ(g_clLook[1], CL_PILLAGED);
	*(int *)(0x0052f0b0 + 1 * 0x1a4 + 0x168) = 0;   // the army gone: not pillaged
	cl_update();
	CHECK_EQ(g_clLook[1], CL_THRIVING);
	memset((void *)0x0055cea0, 0xff, 65 * 4 * 129);
}

TEST(county_looks_neighbours_come_from_the_map_table)
{
	t_cl_world();
	*(int *)(0x0053fa20 + 1 * 0x300) = 0;
	CL_C(1, 0x0c) = 10;                                  // county 1 ruined; county 2 normal
	t_cl_table();
	*(int *)0x005651b8 = 20;                             // row 20 drawn first: rows 19 and 21 lie half a cell left
	int me = t_cl_rec(10, 20);
	((BYTE *)0x00522f90)[t_cl_rec(11, 19) + 1] = 0x20;  // NE (row 19, column 11): a field
	((BYTE *)0x00522f90)[t_cl_rec(11, 20) + 7] = 2;     // E: county 2's
	*(int *)(0x0055cea0 + 9 * 4 + 20 * 0x104) = 0xfff0003;   // W: the sea
	int key = t_cl_key(me), nb = cl_neighbours(me, key, 10, 20);
	CHECK_EQ(nb & 255, 1 | 1 << 6 | 1 << 7);             // scars keep clear of the field, the other county and the sea
	for (int k = 0; k < 8; k++) {
		int cls = (nb >> (8 + 2 * k)) & 3;
		CHECK_EQ(cls, k == 6 || k == 7 ? 0 : 3);         // the colour eases off towards the other county and the sea only
	}
	*(int *)0x005651b8 = 21;                             // row 21 drawn first: row 20 lies half a cell left, so NE is column 10
	nb = cl_neighbours(me, key, 10, 20);
	CHECK_EQ(nb & 1, 0);                                  // (10, 19): open land of the county
	((BYTE *)0x00522f90)[t_cl_rec(10, 19) + 1] = 0x20;
	CHECK_EQ(cl_neighbours(me, t_cl_key(me), 10, 20) & 1, 1);
	CHECK_EQ(cl_neighbours(me, key, 11, 20), CL_NB_NONE);   // not the cell at that place: nothing known
	CHECK_EQ(cl_neighbours(me, 0, 10, 20), CL_NB_NONE);
}

// A scar's heart and bare ground, found on the noise.
static void t_cl_spots(float thr, int *hx, int *hy, int *cx, int *cy)
{
	*hx = *cx = -1;
	for (int y = 0; y < 2048 && (*hx < 0 || *cx < 0); y += 37)
		for (int x = 0; x < 2048 && (*hx < 0 || *cx < 0); x += 41) {
			float n = cl_tex_n(x, y);
			if (n > thr + 0.25f && *hx < 0) *hx = x, *hy = y;
			if (n < thr - 0.15f && *cx < 0) *cx = x, *cy = y;
		}
}

TEST(county_looks_scars_fields_and_colour)
{
	g_countyLooks = 2;
	REQUIRE(cl_tex_build());
	float thr = cl_thr(CL_LV->cover_r);
	CHECK(thr > cl_thr(CL_LV->cover_p));                 // more of a pillaged county is scarred
	int hx, hy, cx, cy;
	t_cl_spots(thr, &hx, &hy, &cx, &cy);
	REQUIRE(hx >= 0 && cx >= 0);
	DWORD grass = 0x8a7a2a, water = 0x203c8c;
	int open = CL_RUINED | CK_OPEN << 3, scorch = CL_RUINED | CK_SCORCH << 3, crop = CL_THRIVING | CK_CROP << 3;
	DWORD burnt = cl_px(grass, 0, open, hx, hy, cl_tex_n(hx, hy), 0);
	CHECK(((burnt >> 8) & 255) < ((grass >> 8) & 255) * 7 / 10);   // a scar's heart: dark
	CHECK_EQ(cl_px(grass, 0, open, cx, cy, cl_tex_n(cx, cy), 0), grass);   // between the scars: untouched
	CHECK_EQ(cl_px(water, 0, open, hx, hy, cl_tex_n(hx, hy), 0), water);   // water keeps its colour
	CHECK(((cl_px(grass, 0, scorch, cx, cy, 0, 0) >> 8) & 255) < ((grass >> 8) & 255) * 9 / 10);   // barren fields burnt everywhere
	DWORD rich = cl_px(grass, 0, crop, 0, 0, 0, 0);
	CHECK((int)((rich >> 16) & 255) - (int)(rich & 255) > (int)((grass >> 16) & 255) - (int)(grass & 255));   // thriving crops: more colour
	DWORD dim = cl_px(grass, 0, CL_PILLAGED | CK_PLAIN << 3, 0, 0, 0, 0.9f);   // the county's colour on a town's cell
	CHECK(((dim >> 8) & 255) < ((grass >> 8) & 255) * 85 / 100);
	CHECK((int)((dim >> 16) & 255) - (int)(dim & 255) < (int)((grass >> 16) & 255) - (int)(grass & 255));   // greyer
	CHECK_EQ(cl_px(grass, 0, CL_PILLAGED | CK_PLAIN << 3, 0, 0, 0, 0), grass);
	g_countyLooks = 1;                                    // light: less of it
	CHECK(cl_thr(CL_LV->cover_r) > thr);
	CHECK(CL_LV->grade == 0 && kClLevel[2].grade > 0 && CL_LV->fires_open == 0);
	CHECK(cl_grade_at(CL_PILLAGED | CK_OPEN << 3 | 1 << 8, CL_NB_NONE, 0, 0) == 0);   // no colour over the whole county: no edge at its border
	g_countyLooks = 2;
}

TEST(county_looks_scars_keep_clear_and_match_across_cells)
{
	g_countyLooks = 2;
	REQUIRE(cl_tex_build());
	// cell A at the map's 2x point 1000, 600 (its centre); B its NE neighbour; K, north of A and north-west of B, a field
	int nbA = 1 << 4, nbB = 1 << 1;
	for (int i = 0; i <= 8; i++) {   // along the edge A and B share
		float ua = 60.0f * i / 8, va = -30 + 30.0f * i / 8;   // from A's top corner (0, -30) to its right corner (60, 0)
		int X = 1000 + (int)ua, Y = 600 + (int)va;
		float ub = ua - 60, vb = va + 30;
		CHECK_NEAR(cl_scar_n(X, Y, ua, va, nbA), cl_scar_n(X, Y, ub, vb, nbB), 1e-4);
	}
	CHECK(cl_scar_n(1000, 570, 0, -29, nbA) < cl_scar_n(1000, 570, 0, -29, 0) - 0.2f);   // next to the field: scars shrink
	CHECK_NEAR(cl_scar_n(1000, 620, 0, 20, nbA), cl_scar_n(1000, 620, 0, 20, 0), 0.01);   // across the cell from it: as they are
	CHECK_NEAR(cl_scar_n(1000, 600, 0, 0, CL_NB_NONE), cl_tex_n(1000, 600), 1e-6);
}

TEST(county_looks_colour_eases_off_at_the_county_edge)
{
	g_countyLooks = 2;
	int key = CL_PILLAGED | CK_OPEN << 3 | 1 << 8, nb = CL_NB_NONE & ~(3 << (8 + 2 * 0));   // NE: a county without the colour
	float full = kClLevel[2].grade;
	CHECK_NEAR(cl_grade_at(key, CL_NB_NONE, 0, 0), full, 1e-6);
	CHECK_NEAR(cl_grade_at(key, nb, 30, -15), 0, 1e-4);   // on the NE edge: as the neighbour
	CHECK_NEAR(cl_grade_at(key, nb, -30, 15), full, 1e-4);   // the far edge: all of it
	CHECK_NEAR(cl_grade_at(key, nb, 0, 0), full, 1e-4);      // the middle: a whole half cell from that edge
	float mid = cl_grade_at(key, nb, 15, -7.5f);              // half way
	CHECK(mid > 0.3f * full && mid < 0.7f * full);
	int rkey = CL_RUINED | CK_OPEN << 3 | 1 << 8;          // only ruined: 0.4 of it
	CHECK_NEAR(cl_grade_at(rkey, CL_NB_NONE, 0, 0), 0.4f * full, 1e-6);
	int nb2 = (CL_NB_NONE & ~(3 << (8 + 2 * 0))) | (1 << (8 + 2 * 0));   // a pillaged county next to a ruined one
	CHECK_NEAR(cl_grade_at(key, nb2, 30, -15), 0.4f * full, 1e-4);
	CHECK_EQ(cl_grade_at(CL_THRIVING | CK_CROP << 3 | 1 << 8, CL_NB_NONE, 0, 0), 0);
}

TEST(county_looks_tile_cache)
{
	g_countyLooks = 2;
	static DWORD hd[TILE_W * 2 * TILE_H * 2];
	for (int i = 0; i < TILE_W * 2 * TILE_H * 2; i++) hd[i] = 0x8a7a2a;
	g_clTile.look = CL_PILLAGED | CK_OPEN << 3 | 1 << 8; g_clTile.wx = 300; g_clTile.wy = 600; g_clTile.nb = CL_NB_NONE;
	const DWORD *a = cl_tile(hd);
	REQUIRE(a != hd);
	CHECK(g_clTileFx[TILE_H / 2 * TILE_W + TILE_W / 2] > 200);   // the county's colour for what stands on it
	CHECK(cl_tile(hd) == a);   // the same cell again: from the cache
	g_clTile.nb = CL_NB_NONE & ~(3 << 8);   // other neighbours: another tile
	CHECK(cl_tile(hd) != a);
	g_clTile.nb = CL_NB_NONE;
	CHECK(cl_tile(hd) == a);
	cl_forget();                // the art is let go (tiles_loaded): never served from the cache again
	CHECK(cl_tile(hd) == a);   // (the same slot, tinted again)
	int px = TILE_W, py = TILE_H;   // the middle pixel, grain 0 on even ground
	int X = 2 * 300 + px, Y = 2 * 600 + py;
	float u = px + 0.5f - TILE_W, v = py + 0.5f - TILE_H;
	CHECK_EQ(a[py * TILE_W * 2 + px], cl_px(hd[0], 0, g_clTile.look, X, Y, cl_scar_n(X, Y, u, v, CL_NB_NONE), cl_grade_at(g_clTile.look, CL_NB_NONE, u, v)));
	CHECK_EQ(a[0], hd[0]);      // a corner outside the diamond: as it was
	g_clTile.look = 0;
}

static int t_cl_burning(const int *recs, int n) { int k = 0; for (int i = 0; i < n; i++) k += g_clBurnField[recs[i]] != 0; return k; }
TEST(county_looks_fires_on_charred_fields)
{
	t_cl_world();
	t_cl_table();
	*(int *)0x005651b8 = 20;
	int town = t_cl_rec(10, 20), fields[9];
	*(int *)(0x0053fa20 + 1 * 0x300) = town;
	for (int c = 6; c <= 14; c++) {                       // nine barren fields in county 1
		fields[c - 6] = t_cl_rec(c, 18);
		((BYTE *)0x00522f90)[fields[c - 6] + 1] = 0x20;
	}
	CL_OBJ(1, 0) = 2; CL_OBJ(1, 8) = 1; CL_OBJ(1, 0x10) = 1; *(int *)(0x0052f0b0 + 1 * 0x1a4 + 0x168) = 200;   // an enemy army
	cl_update(); cl_pick();
	CHECK_EQ(t_cl_burning(fields, 9), 0);                // pillaged but its happiness not red: charred, no fire
	g_clFireN = 0;
	for (int i = 0; i < 9; i++) cl_fire_spot(fields[i], 160, 200);
	CHECK_EQ(g_clFireN, 0);
	CL_C(1, 0x0c) = 10;                                     // pillaged and red (under 25): six fields burn on Medium
	cl_update(); cl_pick();
	CHECK_EQ(t_cl_burning(fields, 9), 6);                // picked from the whole map
	DWORD worst = 0, best = 0xffffffff;                   // the lowest hashes burn
	for (int i = 0; i < 9; i++) {
		DWORD h = cl_hash(fields[i], 0, 9);
		if (g_clBurnField[fields[i]] && h > worst) worst = h;
		if (!g_clBurnField[fields[i]] && h < best) best = h;
	}
	CHECK(worst < best);
	g_clFireN = 0;
	cl_fire_spot(town, 100, 200);
	CHECK_EQ(g_clFireN, 0);                                // no fire on the town
	for (int i = 0; i < 9; i++) cl_fire_spot(fields[i], 160 + i, 200);
	CHECK_EQ(g_clFireN, 6);
	for (int i = 0; i < g_clFireN; i++) { CHECK_EQ(g_clFire[i].kind, CS_FIELD); CHECK(g_clBurnField[g_clFire[i].rec]); }
	cl_spots_done(40);
	cl_publish();
	CHECK_EQ(g_clSpotPubN, 6);
	CHECK_EQ(g_clSpotPub[0].x, g_clFire[0].x + 40);         // the frame's column
	g_countyLooks = 1;                                      // Light: three
	cl_update(); cl_pick();
	CHECK_EQ(t_cl_burning(fields, 9), 3);
	g_countyLooks = 2;
	*(int *)(0x0052f0b0 + 1 * 0x1a4 + 0x168) = 0;          // the army gone, still red: ruined, no fire
	cl_update(); cl_pick();
	CHECK_EQ(t_cl_burning(fields, 9), 0);
	g_clFireN = 0;
	for (int i = 0; i < 9; i++) cl_fire_spot(fields[i], 160, 200);
	CHECK_EQ(g_clFireN, 0);
	CL_C(1, 0x0c) = 60;
}

TEST(county_looks_fire_pictures)   // a small pile: flame in the middle, nothing at the corners, warm colours
{
	cl_flame f;
	for (int v = 0; v < CL_FV; v++) {
		cl_flame_make(&f, v, 12345);
		CHECK_EQ(f.px[0][0], 0); CHECK_EQ(f.px[0][CL_FW - 1], 0); CHECK_EQ(f.px[CL_FH - 1][0], 0);
		int lit = 0, warm = 1;
		for (int y = 0; y < CL_FH; y++)
			for (int x = 0; x < CL_FW; x++) {
				DWORD p = f.px[y][x];
				if ((p >> 24) < 64) continue;
				lit++;
				int r = (p >> 16) & 255, b = p & 255;
				if (r < b) warm = 0;                          // (premultiplied: red over blue all the same)
			}
		CHECK(lit > 15 && lit < CL_FW * CL_FH / 3);
		CHECK(warm);
	}
	cl_flame_make(&f, 0, 12345);                            // the same moment, the same picture; another moment, another
	DWORD a = f.px[CL_FH - 12][CL_FW / 2];
	cl_flame f2;
	cl_flame_make(&f2, 0, 12345);
	CHECK_EQ(f2.px[CL_FH - 12][CL_FW / 2], a);
	cl_flame_make(&f2, 0, 12345 + 400);
	CHECK(memcmp(f.px, f2.px, sizeof f.px) != 0);
}
