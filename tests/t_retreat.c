/* t_retreat.c - leaving a battle early ([Game] RetreatFix, open-lords2 B76): Retreat, Surrender and Autocalc pressed in
 * the middle of a single-player battle keep the battle's losses, and Retreat withdraws. The game's functions are
 * stand-ins that note the order they were called in. Our own code. Included by tests.c (after t_hooks.c: its setting
 * test installs the hooks). */

static char t_gu_calls[128];
static void t_gu_note(const char *s) { if (t_gu_calls[0]) strcat(t_gu_calls, " "); strcat(t_gu_calls, s); }
static int t_gu_outcomeArg;
static void __cdecl t_gu_give_up(void) { t_gu_note("game"); }
static void __cdecl t_gu_castle(void) { t_gu_note("castle"); }
static void __cdecl t_gu_write(void) { t_gu_note("write"); *(int *)(0x0052f218 + 3 * 0x1a4) = 40; }   // the attacker's men now
static void __cdecl t_gu_outcome(int a) { t_gu_note("outcome"); t_gu_outcomeArg = a; }
static void __cdecl t_gu_campaign(void) { t_gu_note("campaign"); }
static void __cdecl t_gu_score(void) { t_gu_note("score"); }

/* A single-player campaign battle: the player's lord 2 has army 3 (attacker), lord 5 army 7 (defender); switch on. */
static void t_gu_start(void)
{
	t_gu_calls[0] = 0; t_gu_outcomeArg = -1;
	o_give_up = t_gu_give_up; gp_castle_damage = t_gu_castle; gp_write_back = t_gu_write;
	gp_outcome = t_gu_outcome; gp_to_campaign = t_gu_campaign; gp_custom_score = t_gu_score;
	g_fixRetreat = TRUE;
	memset((void *)(0x0052f0b0 + 3 * 0x1a4), 0, 0x1a4); memset((void *)(0x0052f0b0 + 7 * 0x1a4), 0, 0x1a4);
	*(BYTE *)(0x0052f0b0 + 3 * 0x1a4) = 2; *(BYTE *)(0x0052f0b0 + 7 * 0x1a4) = 5;
	*(int *)(0x0052f218 + 3 * 0x1a4) = 78; *(int *)(0x0052f218 + 7 * 0x1a4) = 60;
	GU_ATT = 3; GU_DEF = 7;
	*(int *)0x0057c8cc = 2;        // the player's lord
	*(int *)0x0057c8fc = 2;        // a battle
	*(int *)0x00553030 = 0;        // single player
	*(int *)0x0057a0f0 = 0;        // a campaign battle
	*(int *)0x005653f4 = 1;        // Retreat's box (2: Surrender's)
	*(BYTE *)0x004eac50 = 41;      // the battlefield
	*(int *)0x0056d5c8 = 0; *(int *)0x005656f8 = 0; *(int *)0x0057c924 = 0; *(int *)0x005440cc = 0;
	*(int *)0x00553c70 = 0; *(int *)0x00553d20 = 0; *(int *)0x0057d340 = 0; *(int *)0x0052af94 = 3;
}
static void t_gu_end(void)
{
	g_fixRetreat = FALSE; o_give_up = NULL;
	gp_castle_damage = (void *)0x004784ca; gp_write_back = (void *)0x0047f474; gp_outcome = (void *)0x004ab383;
	gp_to_campaign = (void *)0x004788c6; gp_custom_score = (void *)0x0042c64f;
	*(int *)0x0057c8fc = 0;
}

TEST(retreat_fix_off_or_multiplayer_is_the_games_own)
{
	t_gu_start();
	g_fixRetreat = FALSE;                              // off (with the hook in, as after a change in the ini)
	gu_run(GU_RET_RETREAT); gu_run(GU_RET_AUTOCALC);
	CHECK(!strcmp(t_gu_calls, "game game"));
	CHECK_EQ(*(int *)0x0056d5c8, 0);
	t_gu_start();
	*(int *)0x00553030 = 1;                            // a multiplayer game: the game's own, whatever the switch
	gu_run(GU_RET_RETREAT); gu_run(GU_RET_AUTOCALC);
	CHECK(!strcmp(t_gu_calls, "game game"));
	t_gu_start();
	*(int *)0x0057c8fc = 0;                            // not in a battle
	gu_run(GU_RET_AUTOCALC);
	CHECK(!strcmp(t_gu_calls, "game"));
	t_gu_start();
	gu_run((const void *)0x00444c80);                  // another caller (the multiplayer messages)
	CHECK(!strcmp(t_gu_calls, "game"));
	t_gu_end();
}

TEST(retreat_fix_autocalc_writes_the_battle_back_first)
{
	t_gu_start();
	CHECK_EQ(gu_kind(GU_RET_AUTOCALC), GU_AUTOCALC);
	gu_run(GU_RET_AUTOCALC);
	CHECK(!strcmp(t_gu_calls, "castle write game"));  // the siege's damage, the men, then the game's autocalc of them
	CHECK_EQ(*(int *)0x0056d5c8, 0);                   // no retreat
	t_gu_start();
	*(int *)0x0057a0f0 = 1;                            // a custom battle: no castle record to keep
	gu_run(GU_RET_AUTOCALC);
	CHECK(!strcmp(t_gu_calls, "write game"));
	t_gu_end();
}

TEST(retreat_fix_surrender_hands_the_castle_over)
{
	t_gu_start();
	GU_ATT = 7; GU_DEF = 3;                            // the player holds the besieged castle
	*(BYTE *)(0x0052f0b0 + 3 * 0x1a4 + 0x198) = 12;    // its garrison
	*(int *)0x005653f4 = 2;                            // Surrender's box
	*(int *)0x0056d5c8 = 1; *(int *)0x00553f3c = 0;
	CHECK_EQ(gu_kind(GU_RET_RETREAT), GU_SURRENDER);
	gu_run(GU_RET_RETREAT);
	CHECK(!strcmp(t_gu_calls, "castle write outcome campaign"));   // no autocalc: the attacker wins
	CHECK_EQ(*(int *)0x0057c924, 7);                   // the attacker
	CHECK_EQ(*(int *)0x005440cc, 5);
	CHECK_EQ(*(int *)0x0056d5c8, 0);                   // not a retreat
	CHECK_EQ(*(int *)0x00553f3c, 1);                   // the castle taken, as at its flag
	CHECK_EQ(t_gu_outcomeArg, 1);
	CHECK_EQ(*(BYTE *)0x004eac50, 0x13);
	t_gu_start();                                      // (Surrender's box, but the player isn't the defender: Autocalc)
	*(int *)0x005653f4 = 2;
	CHECK_EQ(gu_kind(GU_RET_RETREAT), GU_AUTOCALC);
	t_gu_start();                                      // a custom siege
	GU_ATT = 7; GU_DEF = 3; *(int *)0x005653f4 = 2; *(int *)0x0057a0f0 = 1;
	gu_run(GU_RET_RETREAT);
	CHECK(!strcmp(t_gu_calls, "write score"));
	CHECK_EQ(*(int *)0x00553f3c, 1);
	CHECK_EQ(*(int *)0x0057c924, 7);
	t_gu_end();
}

TEST(retreat_fix_retreat_withdraws_as_the_games_own_retreat)
{
	t_gu_start();                                      // you attack (army 3) and retreat
	CHECK_EQ(gu_kind(GU_RET_RETREAT), GU_RETREAT);
	gu_run(GU_RET_RETREAT);
	CHECK(!strcmp(t_gu_calls, "castle write outcome campaign"));   // no autocalc: the battle's men, then its result
	CHECK_EQ(*(int *)0x0056d5c8, 1);                   // a retreat (FUN_004ab383 halves the loser, FUN_004ad8cc)
	CHECK_EQ(*(int *)0x005656f8, 2);                   // by the player's lord
	CHECK_EQ(*(int *)0x0057c924, 7);                   // the defender wins
	CHECK_EQ(*(int *)0x005440cc, 5);
	CHECK_EQ(t_gu_outcomeArg, 1);
	CHECK_EQ(*(BYTE *)0x004eac50, 0x13);               // as FUN_0043be65 after its autocalc
	CHECK_EQ(*(int *)0x00553c70, 3); CHECK_EQ(*(int *)0x00553d20, 7);
	CHECK_EQ(*(int *)0x0057d340, 2);
	CHECK_EQ(*(int *)(0x0052f218 + 3 * 0x1a4), 40);   // the men written back (not the 78 that marched in)

	t_gu_start();                                      // you defend in a field battle (army 7 is yours) and retreat
	*(int *)0x0057c8cc = 5;
	gu_run(GU_RET_RETREAT);
	CHECK(!strcmp(t_gu_calls, "castle write outcome campaign"));
	CHECK_EQ(*(int *)0x0057c924, 3);                   // the attacker wins
	CHECK_EQ(*(int *)0x005440cc, 2);
	CHECK_EQ(*(int *)0x005656f8, 5);
	t_gu_end();
}

TEST(retreat_fix_peasants_and_garrisons_dont_withdraw)
{
	t_gu_start();
	*(int *)0x0057c8cc = 5;                            // you defend with the county's raised peasants
	*(BYTE *)(0x0052f0b0 + 7 * 0x1a4 + 0x167) = 1;
	CHECK_EQ(gu_kind(GU_RET_RETREAT), GU_RETREAT_AUTOCALC);
	gu_run(GU_RET_RETREAT);
	CHECK(!strcmp(t_gu_calls, "castle write game"));   // Autocalc of the men left
	CHECK_EQ(*(int *)0x0056d5c8, 0);
	t_gu_start();
	*(int *)0x0057c8cc = 5;                            // a garrison
	*(BYTE *)(0x0052f0b0 + 7 * 0x1a4 + 0x198) = 9;
	CHECK_EQ(gu_kind(GU_RET_RETREAT), GU_RETREAT_AUTOCALC);
	t_gu_start();
	*(int *)0x0057c8cc = 2;                            // an army of yours defending its county (+0x167 = 2) withdraws
	*(BYTE *)(0x0052f0b0 + 3 * 0x1a4 + 0x167) = 2;
	CHECK_EQ(gu_kind(GU_RET_RETREAT), GU_RETREAT);
	t_gu_start();
	*(int *)0x0057c8cc = 9;                            // neither army is the player's
	CHECK_EQ(gu_kind(GU_RET_RETREAT), GU_RETREAT_AUTOCALC);
	t_gu_end();
}

TEST(retreat_fix_custom_battle_retreat)
{
	t_gu_start();
	*(int *)0x0057a0f0 = 1;
	gu_run(GU_RET_RETREAT);
	CHECK(!strcmp(t_gu_calls, "write score"));         // the result screen (FUN_0042c64f scores a retreat as one)
	CHECK_EQ(*(int *)0x0056d5c8, 1);
	CHECK_EQ(*(BYTE *)0x004eac50, 0x2e);
	CHECK_EQ(*(int *)0x0057c8fc, 0);
	CHECK_EQ(*(int *)0x0052af94, 2);
	CHECK_EQ(*(int *)0x0057d340, 2);
	t_gu_end();
}

TEST(hooks_retreat_fix_setting)   // [Game] RetreatFix: off as shipped (no hook), on from the ini (the exe's code checked)
{
	BOOL on;
	o_give_up = NULL;
	char *log = t_install(0, &on);
	if (!log) return;
	CHECK_EQ(t_count_lines(log, "leaving a battle early"), 0);
	CHECK(!g_fixRetreat);
	CHECK(o_give_up == NULL);
	free(log);
	t_unmap_game();
	log = t_install_with(0, "[Game]\r\nRetreatFix=1\r\n", &on);
	if (!log) return;
	CHECK_EQ(t_count_lines(log, "leaving a battle early keeps its losses on"), 1);
	CHECK_EQ(t_count_lines(log, "not hooked"), 0);
	CHECK(g_fixRetreat);
	CHECK(o_give_up != NULL);
	CHECK_EQ(*(BYTE *)0x0043be65, 0xE9);               // the hook's jump
	free(log);
	t_unmap_game();
	o_give_up = NULL;
	log = t_install_with(0, "BattleLog=1\r\n", &on);   // [Debug] BattleLog: the hook goes in to log, the switch stays off
	if (!log) return;
	CHECK_EQ(t_count_lines(log, "leaving a battle early"), 0);
	CHECK(!g_fixRetreat);
	CHECK(o_give_up != NULL);
	free(log);
	t_unmap_game();
	g_fixRetreat = FALSE; o_give_up = NULL;
}
