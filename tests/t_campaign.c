/* t_campaign.c - tier 2: the campaign game fixes on made-up counties and armies in fake game memory. Our own code.
 * Included by tests.c. These check the patch's arithmetic and bookkeeping only; no game rules are changed here.
 *
 * Counties: records of 0x300 bytes; +0x5b1 wheat fields now (0x0053fbb1), +0x5b2 as planted, +0x5b6 with grain,
 * +0x56c garrison army (0x0053fb6c), +0x572 the "skip" flag the computer's garrison steps read (0x0053fb72).
 * Armies: records of 0x1a4 bytes; besieger link at 0x0052f24a. Players: records of 0x160; castles being built at
 * 0x0057bf4d. */

#define COUNTY_B(c, addr) (*(BYTE *)((addr) + (c) * 0x300))
#define COUNTY_GARRISON(c) (*(int *)(0x0053fb6c + (c) * 0x300))
#define ARMY_B(a, addr) (*(BYTE *)((addr) + (a) * 0x1a4))
#define BUILDING(p) (*(BYTE *)(0x0057bf4d + (p) * 0x160))

/* ================================ wheat fix */

static int __cdecl t_game_wheat_scale(int county, int grain)   // the game's FUN_0044d281: now / as planted
{
	t_calls++;
	return grain * COUNTY_B(county, 0x0053fbb1) / COUNTY_B(county, 0x0053fbb2);
}
TEST(wheat_lost_field_charged_once)
{
	o_wheat_scale = t_game_wheat_scale;
	COUNTY_B(5, 0x0053fbb1) = 10;               // 11 planted, one lost: its share already taken out of the pile
	COUNTY_B(5, 0x0053fbb2) = 11;
	COUNTY_B(5, 0x0053fbb6) = 10;
	CHECK_EQ(h_wheat_scale(5, 1100), 1100);     // not charged again
	g_fixWheat = FALSE;
	CHECK_EQ(h_wheat_scale(5, 1100), 1000);     // the game's own: charged twice
	g_fixWheat = TRUE;
	COUNTY_B(5, 0x0053fbb1) = 9;                // a field gone without its share: counted
	CHECK_EQ(h_wheat_scale(5, 1100), 990);
	MP_SESSION = 1;                             // multiplayer with no rules from the host: the game's own
	CHECK_EQ(h_wheat_scale(5, 1100), 900);
}

/* ================================ ration fix (Jen With a B's Food Ration Fix, our code) */

TEST(ration_share_makes_up_a_short_food)
{
	int c, g;
	ration_share(100, 1000, 50, 500, 50, 10, 6, &c, &g);    // both in store: as wanted
	CHECK_EQ(c, 50); CHECK_EQ(g, 500);
	ration_share(100, 0, 50, 500, 50, 10, 6, &c, &g);       // no grain: 500 grain = 3000 food = 300 cattle, 50 more left
	CHECK_EQ(c, 100); CHECK_EQ(g, 0);
	ration_share(1000, 0, 50, 7, 50, 10, 6, &c, &g);        // 7 grain = 42 food: 5 cattle (rounded up)
	CHECK_EQ(c, 55); CHECK_EQ(g, 0);
	ration_share(0, 1000, 5, 100, 50, 10, 6, &c, &g);       // no cattle: 5 cattle = 50 food: 9 grain (rounded up)
	CHECK_EQ(c, 0); CHECK_EQ(g, 109);
	ration_share(0, 1000, 5, 100, 100, 10, 6, &c, &g);      // slider at an end: the player chose one food
	CHECK_EQ(c, 0); CHECK_EQ(g, 100);
	ration_share(0, 1000, 5, 100, 0, 10, 6, &c, &g);
	CHECK_EQ(c, 0); CHECK_EQ(g, 100);
	ration_share(0, 0, 5, 100, 50, 10, 6, &c, &g);          // nothing in store
	CHECK_EQ(c, 0); CHECK_EQ(g, 0);
}
TEST(ration_step_writes_the_county)
{
	int frame[16] = { 0 };
	BYTE *ebp = (BYTE *)&frame[12];
	*(int *)(ebp + 8) = 3;                      // county
	*(int *)(ebp - 4) = 40;                     // cattle wanted
	*(int *)(ebp - 0x2c) = 300;                 // grain wanted
	*(int *)0x00567594 = 10; *(int *)0x0057cb30 = 6;
	*(int *)(0x0053fb34 + 3 * 0x300) = 500;     // cattle in store
	*(int *)(0x0053fb30 + 3 * 0x300) = 100;     // grain in store: 200 short = 1200 food = 120 cattle
	COUNTY_B(3, 0x0053fb0f) = 40;
	MP_SESSION = 0;
	g_jenMods = FALSE;                          // Jen With a B's Mods off: the game's own cut
	l2hd_ration_step(ebp);
	CHECK_EQ(*(int *)(0x0053fb2c + 3 * 0x300), 40);
	g_jenMods = TRUE;
	l2hd_ration_step(ebp);
	CHECK_EQ(*(int *)(0x0053fb2c + 3 * 0x300), 160);
	CHECK_EQ(*(int *)(0x0053fb28 + 3 * 0x300), 100);
	g_fixRation = FALSE;                        // off: the game's own cut
	l2hd_ration_step(ebp);
	CHECK_EQ(*(int *)(0x0053fb2c + 3 * 0x300), 40);
	CHECK_EQ(*(int *)(0x0053fb28 + 3 * 0x300), 100);
	g_fixRation = TRUE;
	MP_SESSION = 1;                             // multiplayer with no rules from the host: the game's own
	l2hd_ration_step(ebp);
	CHECK_EQ(*(int *)(0x0053fb2c + 3 * 0x300), 40);
	MP_SESSION = 0;
	g_jenMods = FALSE;
}

/* ================================ castle cap fix */

static int t_starts;
static void __cdecl t_castle_start(int county, int kind) { (void)county; (void)kind; t_starts++; }
static void __cdecl t_ai_build_three(unsigned player) { (void)player; for (int c = 1; c <= 3; c++) h_castle_start(c, 1); }
TEST(castle_cap_counts_each_start)
{
	o_castle_start = t_castle_start; o_ai_build = t_ai_build_three;
	BUILDING(2) = 1;
	t_starts = 0;
	h_ai_build(2);
	CHECK_EQ(t_starts, 3);
	CHECK_EQ(BUILDING(2), 4);                   // each start raises the count the limit is checked against
	CHECK_EQ(g_aiBuilding, 0);
	g_fixCastleCap = FALSE; BUILDING(2) = 1;
	h_ai_build(2);
	CHECK_EQ(BUILDING(2), 1);                   // the game's own: only at the season's end
	g_fixCastleCap = TRUE; BUILDING(3) = 254;
	h_ai_build(3);
	CHECK_EQ(BUILDING(3), 255);                 // a byte: stops at 255
	BUILDING(2) = 1;
	h_castle_start(1, 1);                       // a start outside a computer lord's building step
	CHECK_EQ(BUILDING(2), 1);
}

/* ================================ castle upgrades */

static int t_upCounty, t_upKind;
static void __cdecl t_up_start(int county, int kind) { t_starts++; t_upCounty = county; t_upKind = kind; }
static int t_upBusy; static void __cdecl t_ai_build_limit(unsigned player) { t_upBusy = BUILDING(player); }   // the count the limit is held against
static void __cdecl t_ai_build_none(unsigned player) { (void)player; }
static void __cdecl t_ai_build_one(unsigned player) { (void)player; h_castle_start(9, 1); }
#define UPC(c, off, type) (*(type *)(0x0053f900 + (off) + (c) * 0x300))
static void t_up_lord(int title, int crowns)   // player 2, with counties 3 (a keep) and 4 (a palisade), both big
{
	*(int *)0x0056d5dc = 5; *(BYTE *)(0x0057bf07 + 2 * 0x160) = (BYTE)title; *(int *)(0x0057c018 + 2 * 0x160) = crowns; BUILDING(2) = 0;
	for (int c = 1; c <= 5; c++) { memset(&UPC(c, 0x26c, BYTE), 0, 12); UPC(c, 0xb5, BYTE) = c == 3 || c == 4 ? 2 : 1; UPC(c, 0xd4, int) = 900; UPC(c, 0x270, BYTE) = 1; }
	UPC(3, 0x270, BYTE) = 3; t_starts = t_upCounty = 0; t_upKind = -1;
}
TEST(castle_upgrades_follow_the_lords_crowns)
{
	// the exe's own table (0x4d8b20, 0xf0 a title: the least population, then the crowns for a palisade to a royal castle)
	static const int kNeed[4][6] = { { 700, 200, 0, 1000, 0, 10000 }, { 650, 0, 500, 0, 4000, 0 }, { 600, 0, 300, 0, 2000, 0 }, { 600, 0, 0, 100, 0, 2000 } };
	for (int t = 0; t < 4; t++) memcpy((void *)(0x004d8b20 + t * 0xf0), kNeed[t], sizeof kNeed[t]);
	*(int *)0x00553030 = 0;
	CHECK_EQ(castle_for(1, 199), 0); CHECK_EQ(castle_for(1, 200), 1); CHECK_EQ(castle_for(1, 9999), 3); CHECK_EQ(castle_for(1, 10000), 5);
	CHECK_EQ(castle_for(2, 3999), 2); CHECK_EQ(castle_for(2, 4000), 4); CHECK_EQ(castle_for(3, 2000), 4); CHECK_EQ(castle_for(4, 1999), 3);
	o_castle_start = t_up_start; o_ai_build = t_ai_build_none;
	g_castleUp = FALSE; t_up_lord(1, 1000); h_ai_build(2); CHECK_EQ(t_starts, 0);          // off: the original
	g_castleUp = TRUE; h_ai_build(2);
	CHECK_EQ(t_starts, 1); CHECK_EQ(t_upCounty, 4); CHECK_EQ(t_upKind, 2);                 // the palisade, to a keep
	CHECK_EQ(BUILDING(2), 1);                                                              // counted as any start
	h_ai_build(2); CHECK_EQ(t_starts, 1);                                                  // one at a time
	t_up_lord(1, 999); h_ai_build(2); CHECK_EQ(t_starts, 0);                               // no better one yet
	t_up_lord(2, 700); h_ai_build(2); CHECK_EQ(t_upCounty, 4); CHECK_EQ(t_upKind, 1);      // the Baron: a motte; never the keep down to one
	t_up_lord(2, 4000); UPC(4, 0xd4, int) = 649; h_ai_build(2); CHECK_EQ(t_upCounty, 3);   // too few people in one: the other
	t_up_lord(4, 5000); UPC(4, 0x272, BYTE) = 1; UPC(3, 0x273, BYTE) = 2; h_ai_build(2); CHECK_EQ(t_starts, 0);   // damaged, being repaired
	t_up_lord(4, 5000); UPC(3, 0x270, BYTE) = 5; UPC(4, 0x26c, int) = 7;                   // its garrison under siege
	*(BYTE *)(0x0052f24a + 7 * 0x1a4) = 9; h_ai_build(2); CHECK_EQ(t_starts, 0);
	*(BYTE *)(0x0052f24a + 7 * 0x1a4) = 0; h_ai_build(2); CHECK_EQ(t_upCounty, 4); CHECK_EQ(t_upKind, 4);
	t_up_lord(4, 5000); o_ai_build = t_ai_build_one; h_ai_build(2); CHECK_EQ(t_starts, 1); CHECK_EQ(t_upCounty, 9);   // a new castle first
	o_ai_build = t_ai_build_none;
	t_up_lord(4, 100); BUILDING(2) = 1; UPC(3, 0x270, BYTE) = 5; UPC(3, 0x271, BYTE) = 3; UPC(3, 0x273, BYTE) = 1;   // rebuilding one, and
	o_ai_build = t_ai_build_limit; h_ai_build(2); CHECK_EQ(t_upBusy, 0); CHECK_EQ(BUILDING(2), 1);     // a new one may start: not counted
	UPC(3, 0x271, BYTE) = 0; h_ai_build(2); CHECK_EQ(t_upBusy, 1);                                     // (a new castle is)
	g_castleUp = FALSE; UPC(3, 0x271, BYTE) = 3; h_ai_build(2); CHECK_EQ(t_upBusy, 1); g_castleUp = TRUE;
	o_ai_build = t_ai_build_none;
	t_up_lord(6, 5000); h_ai_build(2); CHECK_EQ(t_starts, 0);                              // no lord's title
	t_up_lord(4, 5000); *(int *)0x00553030 = 1; h_ai_build(2); CHECK_EQ(t_starts, 0);      // multiplayer: the original
	*(int *)0x00553030 = 0; g_castleUp = FALSE;
}

/* ================================ besieged castles */

static void t_siege(void)   // 10 counties; county 4's castle is held by army 7, which is besieged; county 6's by army 8
{
	*(int *)0x0056d5dc = 10;
	COUNTY_GARRISON(4) = 7; ARMY_B(7, 0x0052f24a) = 1;
	COUNTY_GARRISON(6) = 8;
}
static BYTE t_seen4, t_seen6;
static int __cdecl t_ai_step(unsigned a, int b)   // a computer garrison step, looking at the skip flags
{
	(void)a; (void)b; t_calls++;
	t_seen4 = COUNTY_B(4, 0x0053fb72); t_seen6 = COUNTY_B(6, 0x0053fb72);
	return 5;
}
TEST(siege_besieged_counties)
{
	t_siege();
	CHECK(county_besieged(4));
	CHECK(!county_besieged(6));
	CHECK(!county_besieged(3));                 // no garrison
	COUNTY_GARRISON(3) = 0x97;                  // not an army number
	CHECK(!county_besieged(3));
}

TEST(siege_ai_steps_skip_besieged_castles)
{
	t_siege();
	o_ai_reinforce = t_ai_step; o_ai_pick_castle = t_ai_step; o_ai_march = t_ai_step;
	COUNTY_B(6, 0x0053fb72) = 1;                // (whatever was there is put back)
	CHECK_EQ(h_ai_reinforce(2, 0), 5);
	CHECK_EQ(t_seen4, 1); CHECK_EQ(t_seen6, 1);
	CHECK_EQ(COUNTY_B(4, 0x0053fb72), 0);       // only for the length of the step
	CHECK_EQ(COUNTY_B(6, 0x0053fb72), 1);
	h_ai_pick_castle(2, 3); CHECK_EQ(t_seen4, 1);
	h_ai_march(9, 0); CHECK_EQ(t_seen4, 1);
	g_fixSiegeGarrison = FALSE;
	h_ai_reinforce(2, 0); CHECK_EQ(t_seen4, 0);
	CHECK_EQ(t_calls, 4);
}

static void __cdecl t_castle_enter(unsigned army, int county) { (void)army; (void)county; t_calls++; }
static void __cdecl t_season_enters(void) { h_castle_enter(9, 4); }
TEST(siege_reinforcements_turned_away)
{
	t_siege();
	o_castle_enter = t_castle_enter; o_season_castles = t_season_enters;
	h_castle_enter(9, 4);                       // another army into a besieged castle: kept out
	CHECK_EQ(t_calls, 0);
	CHECK_EQ(ARMY_B(9, 0x0052f200), 1);         // as the game leaves an army the full castle turned away
	CHECK_EQ(ARMY_B(9, 0x0052f0ca), 2);
	CHECK_EQ(ARMY_B(9, 0x0052f1fc), 0);
	h_castle_enter(7, 4);                       // the garrison itself
	CHECK_EQ(t_calls, 1);
	h_castle_enter(9, 6);                       // a castle not under siege
	CHECK_EQ(t_calls, 2);
	h_season_castles();                         // a finished upgrade raises its garrison inside, siege or not
	CHECK_EQ(t_calls, 3);
	CHECK_EQ(g_inUpgrade, 0);
	MP_SESSION = 1;
	h_castle_enter(9, 4);
	CHECK_EQ(t_calls, 4);
}

/* ================================ march fix: the end of a turn finishes half steps */

static void __cdecl t_turn_marches(void)   // the game's FUN_004651b9: every march stopped, no moves used
{
	t_calls++;
	for (int a = 1; a < 0x97; a++) ARMY_B(a, 0x0052f1fc) = 0, ARMY_B(a, 0x0052f203) = 0;
}
static void t_stuck_army(int a)   // as a stuck army was saved: one tick into a step, its march ended
{
	ARMY_B(a, 0x0052f0b8) = 1;                  // an army
	ARMY_B(a, 0x0052f1f9) = 1; ARMY_B(a, 0x0052f1fa) = 2; ARMY_B(a, 0x0052f1fb) = 0x08;
	ARMY_B(a, 0x0052f0cb) = 1;                  // its walking picture
	ARMY_B(a, 0x0052f1fc) = 0;
}
/* the game's joining, as far as the band goes: handed over, the other army removed and its band sent home */
static BOOL t_joins;
static int __cdecl t_combine(int a, int b)
{
	t_calls++;
	if (!t_joins) return 0;
	int band = ARMY_B(b, 0x0052f247);
	if (band) { ARMY_B(a, 0x0052f247) = (BYTE)band; ARMY_B(b, 0x0052f247) = 0; MERC_ARMY(band) = 0; }
	return 0;
}
static void t_band(int a, int b)   // army 6 has band a, army 7 band b (0: none)
{
	ARMY_B(6, 0x0052f247) = (BYTE)a; ARMY_B(7, 0x0052f247) = (BYTE)b;
	for (int i = 1; i <= 12; i++) MERC_ARMY(i) = 0;
	if (a) MERC_ARMY(a) = 6;
	if (b) MERC_ARMY(b) = 7;
}
TEST(mercenaries_stay_hired_when_armies_join)
{
	g_fixMercs = TRUE; o_combine = t_combine; t_joins = TRUE;
	t_band(0, 4); h_combine(6, 7); CHECK_EQ(MERC_ARMY(4), 6);            // the band's army joins another
	t_band(4, 0); h_combine(6, 7); CHECK_EQ(MERC_ARMY(4), 6);            // another joins the band's army
	t_band(0, 0); h_combine(6, 7); for (int i = 1; i <= 12; i++) CHECK_EQ(MERC_ARMY(i), 0);
	t_joins = FALSE;
	t_band(3, 4); h_combine(6, 7); CHECK_EQ(MERC_ARMY(3), 6); CHECK_EQ(MERC_ARMY(4), 7);   // refused: two bands, too many men
	t_joins = TRUE; g_fixMercs = FALSE;
	t_band(0, 4); h_combine(6, 7); CHECK_EQ(MERC_ARMY(4), 0);            // off: the game's own
	g_fixMercs = TRUE; MP_SESSION = 1;
	t_band(0, 4); h_combine(6, 7); CHECK_EQ(MERC_ARMY(4), 0);            // multiplayer without the host's rule
	MP_SESSION = 0;
	CHECK_EQ(t_calls, 6);
}

TEST(march_turn_end_finishes_half_steps)
{
	g_fixMarch = TRUE;
	o_turn_marches = t_turn_marches;
	t_stuck_army(10);
	ARMY_B(11, 0x0052f0b8) = 1; ARMY_B(11, 0x0052f1fb) = 1; ARMY_B(11, 0x0052f0cb) = 5;   // at rest: left alone
	ARMY_B(12, 0x0052f1fc) = 2; ARMY_B(12, 0x0052f203) = 7;                                // marching: stopped (the game's)
	h_turn_marches();
	CHECK_EQ(t_calls, 1);
	CHECK_EQ(ARMY_B(10, 0x0052f1f9), 0);        // as the step's end leaves it: at rest on its square
	CHECK_EQ(ARMY_B(10, 0x0052f1fa), 0);
	CHECK_EQ(ARMY_B(10, 0x0052f1fb), 0x09);
	CHECK_EQ(ARMY_B(10, 0x0052f0cb), 0);
	CHECK_EQ(ARMY_B(11, 0x0052f1fb), 1); CHECK_EQ(ARMY_B(11, 0x0052f0cb), 5);
	CHECK_EQ(ARMY_B(12, 0x0052f1fc), 0); CHECK_EQ(ARMY_B(12, 0x0052f203), 0);
	CHECK_EQ(ARMY_B(13, 0x0052f1fb), 0);        // an empty slot: nothing made up
	g_fixMarch = FALSE;                         // off, and multiplayer without the host's rule: the game's own
	t_stuck_army(10);
	h_turn_marches();
	CHECK_EQ(ARMY_B(10, 0x0052f1f9), 1); CHECK_EQ(ARMY_B(10, 0x0052f1fb), 0x08);
	g_fixMarch = TRUE; MP_SESSION = 1;
	h_turn_marches();
	CHECK_EQ(ARMY_B(10, 0x0052f1f9), 1);
	CHECK_EQ(t_calls, 3);
}

/* ================================ Enemy sieges: twice the garrison (LSIEGE_FACTOR; F9 Battles: 2x, 3x, Any army) */

/* 10 counties along a line (centre cell x = +0x6c). Lord 1 is human, lords 2 and 3 the computer; every lord is at war
 * with every other and borders everything. County 2 (x 10): lord 2's home. County 4 (x 12): lord 1's royal castle,
 * held by army 7 with 600 men. County 6 (x 14): lord 3's castle, held by army 8 with 100 men. County 5 (x 60): lord 1's,
 * no castle. Army 9: lord 2's, in county 2, 1000 men. Army limit 1500. Legendary, single player. */
static int t_s3Walk[2], t_s3Pick;
static int __cdecl t_s3_war(unsigned a, unsigned b) { return a != b && b != 0; }
static int __cdecl t_s3_borders(unsigned p, int c) { (void)p; (void)c; return 1; }
static int __cdecl t_s3_dist(int x0, int y0, int x1, int y1) { return abs(x1 - x0) + abs(y1 - y0); }
static void __cdecl t_s3_centre(int a, unsigned c) { (void)a; *(int *)0x00569570 = COUNTY_B(c, 0x0053fa1c); *(int *)0x00569578 = 3; t_calls++; }
static void __cdecl t_s3_walk(int a, unsigned c) { t_s3Walk[0] = a; t_s3Walk[1] = (int)c; t_calls++; }
static int __cdecl t_s3_target(unsigned p, int from) { (void)p; (void)from; t_calls++; return 77; }
static int __cdecl t_s3_roam(int a) { (void)a; t_s3Pick = h_ai_target(2, 2); return 1; }
static void __cdecl t_s3_start(int a, unsigned c) { t_s3Walk[0] = a; t_s3Walk[1] = (int)c; t_calls++; }
static void __cdecl t_s3_campaign(int p, int a) { (void)p; ARMY_B(a, 0x0052f201) = 4; ARMY_B(a, 0x0052f0ca) = 6; t_calls++; }
#define T_MEN(a) (*(int *)(0x0052f218 + (a) * 0x1a4))
static void t_s3(void)
{
	*(int *)0x0056d5dc = 10;
	*(DWORD *)0x004a97c4 = 1500;
	*(BYTE *)(0x0057bf05 + 1 * 0x160) = 1;
	static const BYTE kX[11] = { 0, 1, 10, 3, 12, 60, 14, 7, 8, 9, 99 };
	for (int c = 1; c <= 10; c++) COUNTY_B(c, 0x0053fa1c) = kX[c];
	COUNTY_B(2, 0x0053f9b5) = 2;
	COUNTY_B(4, 0x0053f9b5) = 1; COUNTY_B(4, 0x0053fb70) = 5; COUNTY_GARRISON(4) = 7;
	ARMY_B(7, 0x0052f0b0) = 1; T_MEN(7) = 600; ARMY_B(7, 0x0052f248) = 4;
	COUNTY_B(6, 0x0053f9b5) = 3; COUNTY_B(6, 0x0053fb70) = 1; COUNTY_GARRISON(6) = 8;
	ARMY_B(8, 0x0052f0b0) = 3; T_MEN(8) = 100; ARMY_B(8, 0x0052f248) = 6;
	COUNTY_B(5, 0x0053f9b5) = 1;
	ARMY_B(9, 0x0052f0b0) = 2; T_MEN(9) = 1000; ARMY_B(9, 0x0052f0c0) = 2;
	g_atWar = t_s3_war; g_bordersOwn = t_s3_borders; g_cellDist = t_s3_dist; g_walkCentre = t_s3_centre;
	o_siege_start = t_s3_start; o_ai_walk = t_s3_walk; o_ai_target = t_s3_target; o_ai_roam = t_s3_roam; o_ai_campaign = t_s3_campaign;
	g_lsiegeOk = TRUE; g_aiLevelSet = 2; g_lsiegeSet = LSIEGE_FACTOR; g_lsiegeArmy = 0;
	t_s3Walk[0] = t_s3Walk[1] = 0;
}
TEST(lsiege_men_needed)
{
	t_s3();
	CHECK_EQ(LSIEGE_FACTOR, 2);
	CHECK_EQ(lsiege_need(200), 400);
	CHECK_EQ(lsiege_need(600), 1200);
	CHECK_EQ(lsiege_need(675), 1350);
	CHECK_EQ(lsiege_need(676), 1350);           // 9/10 of the army limit at most: merges can reach it
	CHECK_EQ(lsiege_need(800), 1350);
	CHECK_EQ(lsiege_need(0), 0);
	*(DWORD *)0x004a97c4 = 2000;                  // a larger army limit (Jen With a B's Army Size)
	CHECK_EQ(lsiege_need(800), 1600);
	CHECK_EQ(lsiege_need(1000), 1800);          // (9/10 of 2000)
}
TEST(lsiege_too_weak_only_for_the_computer_at_every_level)
{
	t_s3();
	CHECK(lsiege_weak(9, 4));                    // 1000 against 600: needs 1200
	CHECK(!lsiege_weak(9, 6));                   // 1000 against 100: needs 200
	T_MEN(9) = 199; CHECK(lsiege_weak(9, 6));
	T_MEN(9) = 200; CHECK(!lsiege_weak(9, 6));
	T_MEN(9) = 1200; CHECK(!lsiege_weak(9, 4));  // twice the royal castle's 600
	T_MEN(7) = 800; T_MEN(9) = 1349; CHECK(lsiege_weak(9, 4));
	T_MEN(9) = 1350; CHECK(!lsiege_weak(9, 4));  // 9/10 of a full army may besiege any castle
	T_MEN(7) = 600;
	T_MEN(9) = 1000;
	CHECK(!lsiege_weak(9, 5));                   // no castle
	CHECK(!lsiege_weak(9, 2));                   // its own county
	ARMY_B(10, 0x0052f0b0) = 1; T_MEN(10) = 10;   // the human lord's army: the game's own rules
	CHECK(!lsiege_weak(10, 6));
	g_aiLevelSet = 1; CHECK(lsiege_weak(9, 4));  // Hard too
	g_aiLevelSet = 0; CHECK(lsiege_weak(9, 4));  // and Normal
	g_aiLevelSet = 2; MP_SESSION = 1; CHECK(!lsiege_weak(9, 4)); MP_SESSION = 0;
	g_lsiegeOk = FALSE; CHECK(!lsiege_weak(9, 4)); g_lsiegeOk = TRUE;
	g_lsiegeSet = 0; CHECK(!lsiege_weak(9, 4)); T_MEN(9) = 10; CHECK(!lsiege_weak(9, 6)); T_MEN(9) = 1000;   // F9: Off
	g_lsiegeSet = LSIEGE_FACTOR;
	ARMY_B(7, 0x0052f24a) = 11; CHECK(!lsiege_weak(9, 4)); ARMY_B(7, 0x0052f24a) = 0;   // already besieged: no siege starts
	COUNTY_B(4, 0x0053fb73) = 1; CHECK(!lsiege_weak(9, 4));                            // a new castle being built
	COUNTY_B(4, 0x0053fb71) = 3; CHECK(lsiege_weak(9, 4));                             // (an old one stands)
	COUNTY_GARRISON(4) = 0; CHECK(!lsiege_weak(9, 4));                                 // nobody in it
}
TEST(lsiege_three_times_from_f9)
{
	t_s3();
	g_lsiegeSet = 3;
	CHECK_EQ(lsiege_need(100), 300);
	CHECK_EQ(lsiege_need(400), 1200);
	CHECK_EQ(lsiege_need(600), 1350);   // 1800: 9/10 of a full army (Owen's royal castle at 3x)
	T_MEN(9) = 299; CHECK(lsiege_weak(9, 6));
	T_MEN(9) = 300; CHECK(!lsiege_weak(9, 6));
	T_MEN(9) = 1349; CHECK(lsiege_weak(9, 4));
	T_MEN(9) = 1350; CHECK(!lsiege_weak(9, 4));
	CHECK_EQ(lsiege_next(2), 3); CHECK_EQ(lsiege_next(3), 0); CHECK_EQ(lsiege_next(0), 2);   // the F9 row: 2x, 3x, Off
	g_lsiegeSet = LSIEGE_FACTOR;
}
TEST(lsiege_start_turns_a_weak_army_away)
{
	t_s3();
	ARMY_B(9, 0x0052f201) = 4; ARMY_B(9, 0x0052f0ca) = 2; ARMY_B(9, 0x0052f1fc) = 1;
	h_siege_start(9, 4);
	CHECK_EQ(t_calls, 0);                         // no siege
	CHECK_EQ(ARMY_B(9, 0x0052f201), 0);           // the target dropped
	CHECK_EQ(ARMY_B(9, 0x0052f0ca), 2);
	CHECK_EQ(ARMY_B(9, 0x0052f200), 1);
	CHECK_EQ(ARMY_B(9, 0x0052f1fc), 0);
	h_siege_start(9, 6);                          // strong enough
	CHECK_EQ(t_calls, 1); CHECK_EQ(t_s3Walk[1], 6);
	g_lsiegeSet = 0;
	h_siege_start(9, 4);                          // Any army: the game's own
	CHECK_EQ(t_calls, 2); CHECK_EQ(t_s3Walk[1], 4);
}
TEST(lsiege_pick_leaves_out_castles_too_strong)
{
	t_s3();
	CHECK_EQ(lsiege_pick(2, 2, 0), 4);           // the game's scores: county 4 at 2+40, 6 at 4+40, 5 at 50
	CHECK_EQ(lsiege_pick(2, 2, 9), 6);           // 1000 men: not the royal castle
	T_MEN(9) = 199; CHECK_EQ(lsiege_pick(2, 2, 9), 5);    // nor lord 3's: the county without a castle
	T_MEN(9) = 1500; CHECK_EQ(lsiege_pick(2, 2, 9), 4);
	*(int *)(0x0053fc00 + 5 * 0x300) = 300; *(int *)(0x0053fbd4 + 5 * 0x300) = 2000;  // rich: 50 - 20 - 10 = 20
	CHECK_EQ(lsiege_pick(2, 2, 9), 5);
	T_MEN(9) = 1000; h_ai_roam(9);                // the roaming step picks for its army
	CHECK_EQ(t_s3Pick, 5);
	COUNTY_B(5, 0x0053f9b5) = 0;
	h_ai_roam(9); CHECK_EQ(t_s3Pick, 6);
	CHECK_EQ(g_lsiegeArmy, 0);
	CHECK_EQ(h_ai_target(2, 2), 77);              // not from a roaming step: the game's own
	g_lsiegeSet = 0; h_ai_roam(9); CHECK_EQ(t_s3Pick, 77);   // Any army: the game's own
}
TEST(lsiege_walk_goes_elsewhere_or_home)
{
	t_s3();
	h_ai_walk(9, 6);                              // strong enough: as the game
	CHECK_EQ(t_s3Walk[1], 6);
	h_ai_walk(9, 4);                              // too weak for the royal castle: lord 3's castle instead
	CHECK_EQ(t_s3Walk[0], 9); CHECK_EQ(t_s3Walk[1], 6);
	CHECK_EQ(ARMY_B(9, 0x0052f201), 6);
	T_MEN(9) = 199; t_calls = 0; t_s3Walk[1] = 0;
	ARMY_B(9, 0x0052f0c0) = 4;                    // standing in county 4, county 5 nobody's: nothing it can take
	COUNTY_B(5, 0x0053f9b5) = 0;
	h_ai_walk(9, 4);
	CHECK_EQ(t_s3Walk[1], 0);                     // no walk to a castle
	CHECK_EQ(t_calls, 1);                         // to the centre of its own nearest county (county 2)
	CHECK_EQ(ARMY_B(9, 0x0052f0c6), 10); CHECK_EQ(ARMY_B(9, 0x0052f0c7), 3);
	CHECK_EQ(ARMY_B(9, 0x0052f201), 0); CHECK_EQ(ARMY_B(9, 0x0052f200), 0);
	COUNTY_B(2, 0x0053f9b5) = 0; t_calls = 0;     // no county left: it stays where it is
	ARMY_B(9, 0x0052f0ba) = 33; ARMY_B(9, 0x0052f0bb) = 44;
	h_ai_walk(9, 4);
	CHECK_EQ(t_calls, 0); CHECK_EQ(ARMY_B(9, 0x0052f0c6), 33); CHECK_EQ(ARMY_B(9, 0x0052f0c7), 44);
	g_lsiegeSet = 0; h_ai_walk(9, 4);             // Any army: the game's own
	CHECK_EQ(t_s3Walk[1], 4);
}
TEST(lsiege_campaign_attack_changes_target)
{
	t_s3();
	h_ai_campaign(2, 9);                          // the lord sends army 9 at its royal castle target
	CHECK_EQ(ARMY_B(9, 0x0052f0ca), 2);
	CHECK_EQ(ARMY_B(9, 0x0052f201), 6);
	CHECK_EQ(t_s3Walk[1], 6);
	T_MEN(9) = 1500; h_ai_campaign(2, 9);         // a full army: as the game sent it
	CHECK_EQ(ARMY_B(9, 0x0052f0ca), 6); CHECK_EQ(ARMY_B(9, 0x0052f201), 4);
	T_MEN(9) = 1000; g_lsiegeSet = 0; h_ai_campaign(2, 9);   // Any army: the game's own
	CHECK_EQ(ARMY_B(9, 0x0052f0ca), 6); CHECK_EQ(ARMY_B(9, 0x0052f201), 4);
}

/* 1.9.1: a lord whose armies are all too weak for the castles in reach (a player's report: at 3x and 2x the computer's
 * armies stood apart and never moved again). Lord 2's armies 9 (500 men, cell 10,11) and 11 (700, cell 20,21) roam in
 * his county 2 with no target; 3x the garrison; lord 3's castle holds 400 (needs 1200), the royal castle 600 (1350);
 * county 5 is nobody's. The stand-in roaming step does what the game's does: the target pick, walking there if found. */
static int __cdecl t_s3_roam_pick(int a) { t_s3Pick = h_ai_target(2, ARMY_B(a, 0x0052f0c0)); return t_s3Pick != 0; }
static int __cdecl t_s3_roam_castle(int a) { h_ai_walk(a, 4); return 1; }   // (it walks at the royal castle)
static int __cdecl t_s3_none(unsigned p, int from) { (void)p; (void)from; return 0; }
static void t_s3_wait(int a, int men, int x, int y)
{
	ARMY_B(a, 0x0052f0b8) = 1; ARMY_B(a, 0x0052f0b0) = 2; T_MEN(a) = men; ARMY_B(a, 0x0052f0c0) = 2;
	ARMY_B(a, 0x0052f0ca) = 2; ARMY_B(a, 0x0052f0ba) = (BYTE)x; ARMY_B(a, 0x0052f0bb) = (BYTE)y;
}
static void t_s3_gather(void)
{
	t_s3();
	g_lsiegeSet = 3; T_MEN(8) = 400; COUNTY_B(5, 0x0053f9b5) = 0;
	t_s3_wait(9, 500, 10, 11); t_s3_wait(11, 700, 20, 21);
	o_ai_roam = t_s3_roam_pick;
}
TEST(lsiege_weak_armies_gather_and_merge)
{
	t_s3_gather();
	CHECK_EQ(h_ai_roam(9), 1);                    // nothing in reach: it walks onto the lord's bigger waiting army
	CHECK_EQ(t_s3Pick, 0);
	CHECK_EQ(ARMY_B(9, 0x0052f0c6), 20); CHECK_EQ(ARMY_B(9, 0x0052f0c7), 21);
	CHECK_EQ(ARMY_B(9, 0x0052f200), 0);           // (walking, as the game's own walks leave it)
	CHECK_EQ(ARMY_B(9, 0x0052f201), 0);
	CHECK_EQ(h_ai_roam(11), 0);                   // the biggest waits where it stands, free for the lord's orders
	CHECK_EQ(ARMY_B(11, 0x0052f200), 1);
	CHECK_EQ(ARMY_B(11, 0x0052f0c6), 20); CHECK_EQ(ARMY_B(11, 0x0052f0c7), 21);
	T_MEN(9) = 700;                               // as big: they meet at the first of them
	CHECK_EQ(h_ai_roam(9), 0); CHECK_EQ(ARMY_B(9, 0x0052f0c6), 10);
	CHECK_EQ(h_ai_roam(11), 1); CHECK_EQ(ARMY_B(11, 0x0052f0c6), 10);
	T_MEN(9) = 900;                               // 1600 together: more than an army may hold, so they wait apart
	CHECK_EQ(h_ai_roam(9), 0); CHECK_EQ(ARMY_B(9, 0x0052f200), 1);
	CHECK_EQ(ARMY_B(9, 0x0052f0c6), 10); CHECK_EQ(ARMY_B(9, 0x0052f0c7), 11);
	CHECK_EQ(h_ai_roam(11), 0); CHECK_EQ(ARMY_B(11, 0x0052f0c6), 20);
	T_MEN(9) = 500; ARMY_B(9, 0x0052f0c0) = 4;     // in an enemy county, nobody waiting at home: to county 2's centre
	ARMY_B(11, 0x0052f0ca) = 3;                   // (11 is not waiting: it has the lord's orders)
	t_calls = 0;
	CHECK_EQ(h_ai_roam(9), 1); CHECK_EQ(t_calls, 1);
	CHECK_EQ(ARMY_B(9, 0x0052f0c6), 10); CHECK_EQ(ARMY_B(9, 0x0052f0c7), 3);
	ARMY_B(11, 0x0052f0ca) = 2; ARMY_B(9, 0x0052f0c0) = 2;
	T_MEN(9) = 1200;                              // strong enough for lord 3's castle: as the game, it goes there
	CHECK_EQ(h_ai_roam(9), 1); CHECK_EQ(t_s3Pick, 6);
	T_MEN(9) = 500;
	ARMY_B(9, 0x0052f249) = 6; ARMY_B(9, 0x0052f0c6) = 0;   // besieging: left alone
	CHECK_EQ(h_ai_roam(9), 0); CHECK_EQ(ARMY_B(9, 0x0052f0c6), 0);
	ARMY_B(9, 0x0052f249) = 0;
	ARMY_B(9, 0x0052f0b0) = 1;                     // the human lord's army: the game's own pick, nothing changed
	CHECK_EQ(h_ai_roam(9), 1); CHECK_EQ(t_s3Pick, 77); CHECK_EQ(ARMY_B(9, 0x0052f0c6), 0);
}
TEST(lsiege_armies_gather_across_the_lords_counties)
{
	t_s3_gather();                                // 9 (500 men) and 11 (700) in counties 2 and 5, both his and neighbours
	COUNTY_B(5, 0x0053f9b5) = 2; ARMY_B(11, 0x0052f0c0) = 5;
	*(BYTE *)(0x0053fa0c + 2 * 0x300) = 5; *(BYTE *)(0x0053fa0c + 5 * 0x300) = 2;
	CHECK_EQ(h_ai_roam(11), 0); CHECK_EQ(ARMY_B(11, 0x0052f200), 1);   // the biggest waits
	CHECK_EQ(h_ai_roam(9), 1);                    // the other walks to it, in the next county
	CHECK_EQ(ARMY_B(9, 0x0052f0c6), 20); CHECK_EQ(ARMY_B(9, 0x0052f0c7), 21);
	t_s3_wait(12, 400, 30, 31);                   // a third, which fits with 11 but not with both: the bigger one goes
	CHECK_EQ(h_ai_roam(12), 0); CHECK_EQ(ARMY_B(12, 0x0052f0c6), 30);
	CHECK_EQ(h_ai_roam(9), 1); CHECK_EQ(ARMY_B(9, 0x0052f0c6), 20);
	T_MEN(12) = 300;                              // all three fit
	CHECK_EQ(h_ai_roam(12), 1); CHECK_EQ(ARMY_B(12, 0x0052f0c6), 20);
	*(BYTE *)(0x0053fa0c + 2 * 0x300) = 0;        // no way over his own land: 9 waits at home, 12 joins it
	CHECK_EQ(h_ai_roam(9), 0); CHECK_EQ(ARMY_B(9, 0x0052f0c6), 10);
	CHECK_EQ(h_ai_roam(12), 1); CHECK_EQ(ARMY_B(12, 0x0052f0c6), 10);
	ARMY_B(12, 0x0052f0b8) = 0; *(BYTE *)(0x0053fa0c + 5 * 0x300) = 0;
}
TEST(lsiege_gathering_only_because_of_the_rule)
{
	t_s3_gather();
	g_lsiegeSet = 0; o_ai_target = t_s3_none;    // Any army: the game's own roaming step, nothing changed
	ARMY_B(9, 0x0052f200) = 7; ARMY_B(9, 0x0052f0c6) = 55;
	CHECK_EQ(h_ai_roam(9), 0);
	CHECK_EQ(ARMY_B(9, 0x0052f200), 7); CHECK_EQ(ARMY_B(9, 0x0052f0c6), 55);
	g_lsiegeSet = 3;
	COUNTY_B(4, 0x0053f9b5) = 0; COUNTY_B(6, 0x0053f9b5) = 0;   // no enemy county at all: nothing left out, the game's own
	CHECK_EQ(h_ai_roam(9), 0);
	CHECK_EQ(ARMY_B(9, 0x0052f200), 7); CHECK_EQ(ARMY_B(9, 0x0052f0c6), 55);
}
TEST(lsiege_turned_away_army_waits_without_walking)
{
	t_s3_gather();
	o_ai_roam = t_s3_roam_castle;
	CHECK_EQ(h_ai_roam(11), 0);                   // its own roaming step marched it at the royal castle: it waits instead
	CHECK_EQ(ARMY_B(11, 0x0052f200), 1);
	CHECK_EQ(ARMY_B(11, 0x0052f0c6), 20); CHECK_EQ(ARMY_B(11, 0x0052f0c7), 21);
	CHECK_EQ(h_ai_roam(9), 1);                    // the smaller one joins it
	CHECK_EQ(ARMY_B(9, 0x0052f0c6), 20);
	h_ai_campaign(2, 9);                          // the lord sends it at the royal castle: it joins army 11 (no walk yet)
	CHECK_EQ(ARMY_B(9, 0x0052f0ca), 2); CHECK_EQ(ARMY_B(9, 0x0052f201), 0);
	CHECK_EQ(ARMY_B(9, 0x0052f0c6), 20); CHECK_EQ(ARMY_B(9, 0x0052f200), 0);
}

/* ================================ the county minimap: a custom map under a stock map's file name */

#define T_MINI_PIC ((BYTE *)0x00569590)
static void __cdecl t_game_mini_load(unsigned which) { (void)which; }          // (the test puts the picture there itself)
static void __cdecl t_game_mini_paint(unsigned player, int x, int y, int mode) { (void)player; (void)x; (void)y; (void)mode; }

// lords2hd\sprites\map01.bin with 2 frames: frame 1, England's minimap, made from the 1x picture pic
static void t_mini_file(const BYTE *pic)
{
	enum { HEAD = 4 + 2 * 4, SIZE = HEAD + 4 + 128 * 128 + 256 * 256 * 4 };
	BYTE *b = calloc(1, SIZE);
	((int *)b)[0] = 2; ((int *)b)[2] = HEAD;
	((WORD *)(b + HEAD))[0] = 128; ((WORD *)(b + HEAD))[1] = 128;
	memcpy(b + HEAD + 4, pic, 128 * 128);
	memset(b + HEAD + 4 + 128 * 128, 0x5a, 256 * 256 * 4);
	t_write("lords2hd\\sprites\\map01.bin", b, SIZE);
	free(b);
	strcpy((char *)0x004d6af8, "map01.pl8");
}

TEST(county_minimap_hd_only_for_its_own_picture)
{
	static BYTE pic[128 * 128];
	for (int i = 0; i < 128 * 128; i++) pic[i] = (BYTE)(i % 5 ? 11 + i % 3 : 0);
	t_mini_file(pic);
	o_mini_load = t_game_mini_load;
	memcpy(T_MINI_PIC, pic, sizeof pic);
	h_mini_load(0);                             // the stock map: in HD
	REQUIRE(g_miniHD != NULL);
	CHECK_EQ(g_miniHD[0], 0x5a5a5a5a);
	CHECK_EQ(g_miniHD[256 * 256 - 1], 0x5a5a5a5a);   // read from the right place, to the end
	T_MINI_PIC[128 * 128 - 1] ^= 1;             // another map under its name: the stock picture is not used
	h_mini_load(0);
	CHECK(g_miniHD == NULL);
	T_MINI_PIC[128 * 128 - 1] ^= 1;             // and back
	h_mini_load(0);
	CHECK(g_miniHD != NULL);
	free(g_miniHD); g_miniHD = NULL;
}

TEST(county_minimap_without_hd_drops_the_last_maps)
{
	t_minimap_setup();
	DWORD *layer = g_layer, one = 0;
	if (!g_layer) g_layer = &one;               // (only checked: the map's art is there)
	o_mini_paint = t_game_mini_paint;
	free(g_miniHD); g_miniHD = NULL;
	T_MINI_PIC[0] = 12;                         // a county's shade: whatever colour it was drawn in
	T_MINI_PIC[1] = 0x11;                       // drawn as it is in the picture
	T_MINI_PIC[2] = 0x22;                       // something else is drawn there (the frame holds 0x11)
	int at = 30 * MAX_W + 20 + t_mmBack.org;
	for (int i = -1; i <= 2; i++) g_sprValid[at + i] = 1;
	g_sprDirty[30] = 0;
	LONG gen = g_layerGen;
	h_mini_paint(1, 20, 30, 0);
	CHECK_EQ(g_sprValid[at], 0);
	CHECK_EQ(g_sprValid[at + 1], 0);
	CHECK_EQ(g_sprValid[at + 2], 1);            // not the minimap's
	CHECK_EQ(g_sprValid[at - 1], 1);            // nor beside it
	CHECK_EQ(g_sprDirty[30], 1);
	CHECK(g_layerGen != gen);
	h_mini_paint(1, -60, GAME_H - 40, 0);       // partly off the frame: nothing written outside it
	for (int i = -1; i <= 2; i++) g_sprValid[at + i] = 0;
	g_layer = layer;
}

/* ================================ Smarter lords (hd\lords_ai.h): the land of t_s3, lord 2's army 9 */
static int t_laStr[0x97], t_laShare, t_laNear;
static int __cdecl t_la_str(int a) { return t_laStr[a]; }
static int __cdecl t_la_pick(unsigned p, int f, int first, unsigned r) { (void)p; (void)f; (void)first; (void)r; t_calls++; return 1; }
static int __cdecl t_la_levy(int c, int share, int least, int mode) { (void)c; (void)least; (void)mode; t_laShare = share; return 1; }
static int __cdecl t_la_near(int a) { (void)a; *(int *)0x00553f8c = t_laNear; return 3; }
static int __cdecl t_la_war(unsigned p, int o) { (void)p; t_calls++; return o != 0; }
static void __cdecl t_la_leader(int p) { (void)p; t_calls++; }
static void t_la(void)
{
	t_s3();
	g_lsiegeSet = 0; g_lordsOk = g_allyOk = g_lordsSet = TRUE; g_armyStr = t_la_str;
	SL_SEASONS = 0; sl_forget(); memset(t_laStr, 0, sizeof t_laStr);
	o_la_pick = t_la_pick; o_la_levy = t_la_levy; o_la_nearest = t_la_near; o_la_war = t_la_war; o_la_leader = t_la_leader;
	t_laStr[7] = 1000; t_laStr[8] = 100; t_laStr[9] = 1200;
	ARMY_B(9, 0x0052f0b8) = 1; ARMY_B(9, 0x0052f0ca) = 2;
	g_slCampaign = 0; t_calls = 0;
}
TEST(lords_weigh_the_defenders)
{
	t_la();
	CHECK_EQ(sl_def(4), 4000);                    // the royal castle: its garrison times 4
	CHECK_EQ(sl_def(6), 160);                     // a palisade: times 1.6
	CHECK(lords_weak(9, 4)); CHECK(!lords_weak(9, 6));
	*(BYTE *)(0x0057bf81 + 2 * 0x160) = 1; CHECK(!lords_weak(9, 4)); *(BYTE *)(0x0057bf81 + 2 * 0x160) = 0;   // his ally's county: it comes to help
	sl_wait_set(9, 6); t_laStr[9] = 2400; CHECK(!lords_weak(9, 4));   // after six turns of waiting 60% is enough
	t_laStr[9] = 2399; CHECK(lords_weak(9, 4));
	*(int *)(0x0053f9d4 + 5 * 0x300) = 1000; CHECK_EQ(sl_def(5), 800);   // no garrison: 40% of its people, as peasants
	ARMY_B(10, 0x0052f0b0) = 1; ARMY_B(10, 0x0052f0b8) = 1; ARMY_B(10, 0x0052f0c0) = 5; t_laStr[10] = 3000;
	CHECK_EQ(sl_def(5), 3000);                    // an army of its owner's stands there
	g_lordsSet = FALSE; CHECK(!lords_weak(9, 4)); g_lordsSet = TRUE;
	MP_SESSION = 1; CHECK(!lords_weak(9, 4)); MP_SESSION = 0;
	ARMY_B(9, 0x0052f0b0) = 1; CHECK(!lords_weak(9, 6));   // the player's army: never
}
TEST(lords_storm_a_human_lords_castle_with_twice_its_men)
{
	t_la();
	*(BYTE *)(0x0057bf05 + 1 * 0x160) = 1; COUNTY_B(4, 0x0053f9b5) = 1;   // the royal castle is the player's, 600 men in it
	T_MEN(7) = 600; T_MEN(9) = 1200; t_laStr[9] = 1200;
	CHECK(!lords_weak(9, 4));                     // twice the men, and stronger man for man
	T_MEN(9) = 1199; CHECK(lords_weak(9, 4)); T_MEN(9) = 1200;
	t_laStr[9] = 1199; CHECK(lords_weak(9, 4)); t_laStr[9] = 1200;
	*(BYTE *)(0x0057bf05 + 1 * 0x160) = 0; CHECK(lords_weak(9, 4));   // a computer lord's: its walls count, as the game reckons it
	*(BYTE *)(0x0057bf05 + 1 * 0x160) = 1;
	T_MEN(9) = 700; t_laStr[9] = 700; ARMY_B(9, 0x0052f200) = 1;      // two armies together: the lord's campaign counts both
	t_s3_wait(11, 500, 20, 21); ARMY_B(11, 0x0052f200) = 1; t_laStr[11] = 500;
	int men = 0; CHECK_EQ(sl_can(2, &men), 1200); CHECK_EQ(men, 1200);
}
static int __cdecl t_la_load(const char *name) { return name ? 0 : 1; }
TEST(lords_waiting_belongs_to_one_army_in_one_game)
{
	save_read_t was = o_save_read; void (*map)(void) = g_buildCostMap; BOOL fix = g_fixLoadMap;
	t_la();
	o_save_read = t_la_load; g_fixLoadMap = FALSE;
	sl_wait_set(9, 6); g_slPass[2] = 2; CHECK_EQ(sl_wait(9), 6);
	h_save_read(NULL); CHECK_EQ(sl_wait(9), 6); CHECK_EQ(g_slPass[2], 2);   // not loaded: the same game goes on
	h_save_read("x"); CHECK_EQ(sl_wait(9), 0); CHECK_EQ(g_slPass[2], 0);    // another game
	sl_wait_set(9, 6);
	ARMY_B(9, 0x0052f0b8) = 0; CHECK_EQ(sl_wait(9), 0); ARMY_B(9, 0x0052f0b8) = 1;   // it is gone
	CHECK_EQ(sl_wait(9), 6);
	ARMY_B(9, 0x0052f1ff) ^= 1; CHECK_EQ(sl_wait(9), 0); ARMY_B(9, 0x0052f1ff) ^= 1;   // the slot holds an army of another name,
	ARMY_B(9, 0x0052f214) ^= 1; CHECK_EQ(sl_wait(9), 0); ARMY_B(9, 0x0052f214) ^= 1;   // raised in another season,
	BYTE lord = ARMY_B(9, 0x0052f0b0);
	ARMY_B(9, 0x0052f0b0) = 3; CHECK_EQ(sl_wait(9), 0); ARMY_B(9, 0x0052f0b0) = lord;  // or of another lord
	SL_SEASONS = 5; sl_season(); SL_SEASONS = 6; g_slPass[2] = 2; sl_season();
	CHECK_EQ(sl_wait(9), 6); CHECK_EQ(g_slPass[2], 2);                       // the next season
	SL_SEASONS = 0; sl_season(); CHECK_EQ(sl_wait(9), 0); CHECK_EQ(g_slPass[2], 0);   // a new campaign
	o_save_read = was; g_buildCostMap = map; g_fixLoadMap = fix;
	g_lordsSet = g_lordsOk = g_allyOk = FALSE;
}
TEST(lords_neutral_militia_by_the_difficulty)
{
	t_la();
	COUNTY_B(3, 0x0053f9bc) = 50; *(int *)(0x0053f9d4 + 3 * 0x300) = 600;
	*(int *)0x0053f23c = 0; CHECK_EQ(sl_def(3), 60 * 12 + 90 * 2);      // 25%: 150 men, 60 armed
	*(int *)0x0053f23c = 3; CHECK_EQ(sl_def(3), 170 * 12 + 190 * 2);    // 60%: 360 men, 170 armed
	COUNTY_B(3, 0x0053f9bc) = 10; CHECK_EQ(sl_def(3), 0);               // unhappy: nobody comes
	*(int *)0x0053f23c = 0;
}
TEST(lords_campaign_target_is_one_he_can_take)
{
	t_la();
	ARMY_B(9, 0x0052f200) = 1; g_slCampaign = 2;
	CHECK_EQ(h_la_pick(2, 2, 0, 0), 1); CHECK_EQ(COUNTY_B(0, 0x0053f9b5), 0);
	CHECK_EQ(*(BYTE *)(0x0057bf4b + 2 * 0x160), 6);   // the palisade, not the nearer royal castle
	CHECK_EQ(t_calls, 0);
	t_laStr[8] = 5000;                                   // that one too strong as well; county 5 has nobody
	CHECK_EQ(h_la_pick(2, 2, 0, 0), 1); CHECK_EQ(*(BYTE *)(0x0057bf4b + 2 * 0x160), 5);
	*(int *)(0x0053f9d4 + 5 * 0x300) = 100000;
	for (int i = 0; i < LA_WAITS; i++) CHECK_EQ(h_la_pick(2, 2, 0, 0), 0);
	CHECK_EQ(t_calls, 0);
	CHECK_EQ(h_la_pick(2, 2, 0, 0), 1); CHECK_EQ(t_calls, 1);   // then as the game would
	CHECK_EQ(g_slPass[2], 0);
	h_la_pick(2, 2, 1, 3); CHECK_EQ(t_calls, 2);              // the raids' target: the game's
	g_slCampaign = 0;
}
TEST(lords_levy_follows_the_weapons)
{
	t_la();
	g_slCampaign = 2; *(int *)(0x0053f9d4 + 2 * 0x300) = 1000; *(int *)(0x0057c038 + 2 * 0x160) = 160;
	h_la_levy(2, 50, 100, 1); CHECK_EQ(t_laShare, 18);        // 160 weapons: 180 men
	h_la_levy(2, 10, 100, 1); CHECK_EQ(t_laShare, 10);        // never more than the game
	h_la_levy(2, 50, 100, 0); CHECK_EQ(t_laShare, 50);        // (not a campaign's levy)
	*(int *)(0x0057c038 + 2 * 0x160) = 10; h_la_levy(2, 50, 100, 1); CHECK_EQ(t_laShare, 10);   // the least: 100 men
	g_slCampaign = 0; h_la_levy(2, 50, 100, 1); CHECK_EQ(t_laShare, 50);
}
TEST(lords_leave_a_stronger_army_alone)
{
	t_la();
	t_laNear = 8; CHECK_EQ(h_la_nearest(9), 3);
	t_laNear = 8; t_laStr[8] = 1201; CHECK_EQ(h_la_nearest(9), 1000);
	g_lordsSet = FALSE; CHECK_EQ(h_la_nearest(9), 3); g_lordsSet = TRUE;
}
TEST(lords_guard_a_border_and_relieve_a_castle)
{
	t_la();
	CHECK(!lords_duty(9));                               // the lord's only army: it goes on
	ARMY_B(11, 0x0052f0b0) = 2; ARMY_B(11, 0x0052f0b8) = 1; ARMY_B(11, 0x0052f0ca) = 2; ARMY_B(11, 0x0052f0c0) = 3; t_laStr[11] = 500;
	CHECK(!lords_duty(9));                               // no rival next door
	*(BYTE *)(0x0053fa0c + 2 * 0x300) = 4;
	ARMY_B(9, 0x0052f201) = 6; CHECK(!lords_duty(9)); ARMY_B(9, 0x0052f201) = 2;   // sent to attack: it goes; a taken target is done
	CHECK(lords_duty(9)); CHECK_EQ(ARMY_B(9, 0x0052f0ca), 3); CHECK_EQ(ARMY_B(9, 0x0052f0c1), 2);
	CHECK(!lords_duty(11));                              // the lord's last roaming army
	ARMY_B(9, 0x0052f0ca) = 2;
	COUNTY_B(2, 0x0053fb70) = 2; COUNTY_GARRISON(2) = 12; ARMY_B(12, 0x0052f0b0) = 2; ARMY_B(12, 0x0052f24a) = 13;
	ARMY_B(13, 0x0052f0b0) = 1; ARMY_B(13, 0x0052f0b8) = 1; ARMY_B(13, 0x0052f0ba) = 9; ARMY_B(13, 0x0052f0bb) = 4; t_laStr[13] = 1300;
	CHECK(lords_duty(9)); CHECK_EQ(ARMY_B(9, 0x0052f0c6), 9); CHECK_EQ(ARMY_B(9, 0x0052f0c7), 4);
	t_laStr[13] = 1400; CHECK(!lords_duty(9));           // too strong a besieger
	ARMY_B(11, 0x0052f0ca) = 3; ARMY_B(11, 0x0052f0c0) = 2; ARMY_B(11, 0x0052f200) = 1;   // an idle guard at home
	T_MEN(11) = 300; CHECK(lsiege_gather(9, 2) || ARMY_B(9, 0x0052f200)); CHECK_EQ(ARMY_B(11, 0x0052f0ca), 2);   // joins the army that gathers
	ARMY_B(9, 0x0052f0ca) = 2; COUNTY_GARRISON(2) = 0; CHECK(!lords_duty(9));   // and nobody goes on guard where they gather
}
TEST(lords_alliances_dont_wear_out_and_the_leader_is_found)
{
	t_la();
	*(BYTE *)(0x0057bf81 + 2 * 0x160) = 3;
	CHECK_EQ(h_la_war(2, 3), 0); CHECK_EQ(t_calls, 0);   // only asked: nothing counted
	CHECK_EQ(h_la_war(2, 1), 1); CHECK_EQ(t_calls, 1);
	g_lordsSet = FALSE; h_la_war(2, 3); CHECK_EQ(t_calls, 2); g_lordsSet = TRUE;
	*(BYTE *)(0x0057bf04 + 5 * 0x160) = 1; *(BYTE *)(0x0057bf2b + 5 * 0x160) = 1; *(BYTE *)(0x0057bf60 + 5 * 0x160) = 45;
	h_la_leader(2); CHECK_EQ(*(BYTE *)(0x0057bf48 + 2 * 0x160), 5);   // past the dead lords 1, 3 and 4
	*(BYTE *)(0x0057bf48 + 2 * 0x160) = 0; *(BYTE *)(0x0057bf60 + 5 * 0x160) = 39;
	h_la_leader(2); CHECK_EQ(*(BYTE *)(0x0057bf48 + 2 * 0x160), 0);
	g_lordsSet = g_lordsOk = g_allyOk = FALSE;
}
