/* t_moatmud.c - mud where a moat was filled in ([Game] MoatMud): the mark, the soldiers' pace on it, the picture.
 * Our own code. Included from tests.c. */

static int t_mmDelay;
static int __cdecl t_mm_mover(int p1) { (void)p1; t_mmDelay = FIG(FIG_CUR)[0x189]; return 1; }
static void __cdecl t_mm_filled(int off) { BCELL(0, 0)[off + 7] = 1; BCELL(0, 0)[off + 1] = 0; }
static int t_mm_pace(int me, int p1) { FIG_CUR = me; t_mmDelay = -1; h_mover(p1); return t_mmDelay; }

static int (__cdecl *t_mmMoverWas)(int); static moat_filled_t t_mmFilledWas; static BOOL t_mmJitWas;
static void t_mm_start(void)
{
	t_clear_flags();
	for (int i = 0; i < 6400; i++) { BYTE *c = (BYTE *)0x005440e0 + i * 8; c[0] = 0; c[7] = 1; }
	BCELL(30, 30)[7] = 2; BCELL(30, 30)[1] = FL_BLOCKED;
	t_unit(1, 4, 30, 30, 1); FIG(1)[0x12] = 3; FIG(1)[0x31] = 5; FIG(1)[0x189] = 2;
	battle_reset();
	t_mmMoverWas = o_mover; t_mmFilledWas = o_moat_filled; t_mmJitWas = g_fixJitter;
	o_mover = t_mm_mover; o_moat_filled = t_mm_filled; g_fixJitter = FALSE; g_gsOn = g_cwOn = FALSE; g_moatMud = TRUE;
}
static void t_mm_end(void)
{
	o_mover = t_mmMoverWas; o_moat_filled = t_mmFilledWas; g_fixJitter = t_mmJitWas; g_moatMud = FALSE; BCELL(30, 30)[0] = 0;
}

TEST(moat_mud_marks_the_filled_cell_and_slows_soldiers)
{
	t_mm_start();
	CHECK(!mud_cell(30, 30)); CHECK_EQ(t_mm_pace(1, 0), 2);
	BCELL(30, 30)[0] = MUD_MARK; CHECK(!mud_cell(30, 30)); BCELL(30, 30)[0] = 0;   // (a moat cell's count of earth is no mark)
	h_moat_filled((30 * 80 + 30) * 8);
	CHECK(mud_cell(30, 30)); CHECK(!mud_cell(31, 30)); CHECK(!mud_cell(-1, 0)); CHECK(!mud_cell(80, 80));
	CHECK_EQ(t_mm_pace(1, 0), 5);                        // a step every 6 calls, not 3
	CHECK_EQ(t_mm_pace(1, 1), 5);
	CHECK_EQ(FIG(1)[0x189], 2);                          // its own is put back
	g_gsOn = TRUE; g_gsEff[1] = 4; FIG(1)[0x31] = 3;     // at its group's pace
	CHECK_EQ(t_mm_pace(1, 0), 9); CHECK_EQ(FIG(1)[0x189], 2);
	FIG_S(1, 0x20) = 31; CHECK_EQ(t_mm_pace(1, 0), 4); FIG_S(1, 0x20) = 30;
	g_gsOn = FALSE;
	FIG(1)[0x12] = 8; CHECK_EQ(t_mm_pace(1, 0), 2); FIG(1)[0x12] = 3;   // a siege tower
	t_mm_end();
}

TEST(moat_mud_off_and_in_multiplayer)
{
	t_mm_start();
	int mp = *(int *)0x00553030;
	*(int *)0x00553030 = 1;
	g_rulesGet = NULL;                                   // no rules: the original game
	h_moat_filled((30 * 80 + 30) * 8); CHECK(!mud_cell(30, 30));
	g_rulesGet = t_rules_get; t_rulesHave = 1; t_rulesV = ~0u & ~(1u << RU_MUD);   // the host has it off
	h_moat_filled((30 * 80 + 30) * 8); CHECK(!mud_cell(30, 30));
	t_rulesV = 1u << RU_MUD; g_moatMud = FALSE;          // the host has it on, this player off: on
	h_moat_filled((30 * 80 + 30) * 8); CHECK(mud_cell(30, 30)); CHECK_EQ(t_mm_pace(1, 0), 5);
	t_rulesV = 0; CHECK_EQ(t_mm_pace(1, 0), 2);
	g_rulesGet = NULL; g_moatMud = TRUE; BCELL(30, 30)[0] = 0;
	*(int *)0x00553030 = mp;
	g_moatMud = FALSE;
	h_moat_filled((30 * 80 + 30) * 8); CHECK(!mud_cell(30, 30));
	BCELL(30, 30)[0] = MUD_MARK; CHECK_EQ(t_mm_pace(1, 0), 2);
	t_mm_end();
}

TEST(moat_mud_drawn_on_grass_not_on_water)
{
	static DWORD grass[64 * 64], water[64 * 64];
	for (int i = 0; i < 64 * 64; i++) { grass[i] = 0x304A0A; water[i] = 0x08503C; }
	static BYTE set[8];
	t_mm_start();
	g_gpCol = 30; g_gpRow = 30;
	CHECK(mud_ground(set, 3, 32, 32, grass, grass) == grass);   // no mark near: the ground as it is
	h_moat_filled((30 * 80 + 30) * 8);
	const DWORD *m = mud_ground(set, 3, 32, 32, grass, grass);
	CHECK(m != grass);
	int brown = 0, changed = 0;
	for (int i = 0; i < 64 * 64; i++) brown += (m[i] >> 16 & 0xff) > (m[i] >> 8 & 0xff);
	for (int i = 0; i < 64 * 64; i++) changed += m[i] != grass[i];
	CHECK(changed > 64 * 64 * 3 / 4); CHECK(brown > 64 * 64 / 2);
	CHECK(mud_ground(set, 3, 32, 32, grass, grass) == m);       // kept
	g_gpCol = 31;
	m = mud_ground(set, 3, 32, 32, grass, grass);
	int near_ = memcmp(m, grass, 4 * 64) ? 1 : 0, far_ = 0;
	for (int y = 0; y < 64; y++) { near_ += m[y * 64] != grass[0]; far_ += m[y * 64 + 63] != grass[0]; }
	CHECK(near_ > 10); CHECK_EQ(far_, 0);                // a little way onto the grass beside it
	CHECK(!memcmp(mud_ground(set, 160, 32, 32, water, water), water, sizeof water));
	g_gpCol = -1;
	gp_forget(set); CHECK(!g_mudCell[30][30].mix); CHECK(!g_mudCell[30][31].mix);
	t_mm_end();
}
