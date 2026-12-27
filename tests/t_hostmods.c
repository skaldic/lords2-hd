/* t_hostmods.c - the F11 mods the host decides in a multiplayer game (1.10.2): JenShared, jen_sync, the panel.
 * Our own code. Included from tests.c (after t_battle.c: t_rules_get stands in for dplayx's LF_NetRulesGet). */

static JenShared t_hm; static DWORD t_hmLen;
static DWORD WINAPI t_hm_get(void *p, DWORD cap) { if (t_hmLen && t_hmLen <= cap) memcpy(p, &t_hm, t_hmLen); return t_hmLen; }
static void t_hm_lobby(BOOL open, BOOL host, BOOL started) { g_ml.open = open; g_ml.host = host; g_ml.started = started; }
static void t_hm_start(void)
{
	MP_SESSION = 0; t_shipped_settings(); jen_sync();
	jen_shared_none(&t_hm); t_hmLen = sizeof t_hm;
	g_rulesGet = t_rules_get; t_rulesHave = 1; t_rulesV = 1u << RU_HOSTMODS; g_cfgGet = t_hm_get;
	t_hm_lobby(TRUE, FALSE, TRUE);
}
static void t_hm_end(void)
{
	MP_SESSION = 0; g_rulesGet = NULL; g_cfgGet = NULL; t_hm_lobby(FALSE, FALSE, FALSE);
	t_shipped_settings(); jen_sync();
}

TEST(host_mods_are_everyones_in_multiplayer)
{
	int *live = (int *)(0x005532a0 + 16 * kUnitPrice[1]);
	t_hm_start();
	g_jenResMul = 3; g_jenUncap = 1; g_jenPlague = 1; g_unitSet[1][US_RANGE] = 20; g_unitSet[1][UC_SELL] = 30; g_jenDoorIn = 10000; g_jenArmy = 2000;
	*live = 77;                                                // left by an earlier game on this PC
	jen_sync(); CHECK_EQ(g_liveResMul, 3);
	t_hm.spear = 1; t_hm.resMul = 10; t_hm.uncap = 1; t_hm.plague = 2; t_hm.work = 400; t_hm.men = 800; t_hm.fieldOff = t_hm.pillageOff = 1;
	t_hm.unit[1][US_RSTR] = 150; t_hm.unit[1][UC_SELL] = 8; t_hm.unit[1][UC_BUY] = 40;
	MP_SESSION = 1; mp_cfg_changed();
	CHECK_EQ(g_liveSpear, 1); CHECK_EQ(g_liveResMul, 10); CHECK_EQ(g_liveUncap, 1); CHECK_EQ(*(BYTE *)0x00448f83, 0x90);
	CHECK_EQ(*(DWORD *)0x0044c187, 400); CHECK_EQ(*(DWORD *)0x0044c15a, 800);
	CHECK_EQ(*(BYTE *)0x00449c79, 0xE9); CHECK_EQ(*(BYTE *)0x00466814, 0xE9);
	CHECK(unit_holds(1, US_RSTR, 150)); CHECK(unit_holds(1, US_RANGE, 15));   // the host's, and not this player's own 20
	CHECK(unit_holds(1, UC_SELL, 8)); CHECK_EQ(*live, 8); CHECK_EQ(g_liveBuy[kUnitPrice[1]], 40);
	CHECK_EQ(*(DWORD *)0x00483aeb, DOOR_IN); CHECK_EQ(*(DWORD *)0x004a97c4, ARMY_SIZE);   // the host's, and not this player's 10000 and 2000
	g_jenMods = FALSE; g_jenResMul = 5; jen_sync(); CHECK_EQ(g_liveResMul, 10);   // this player's switches change nothing
	g_jenMods = TRUE; g_jenResMul = 3;
	MP_SESSION = 0; jen_sync();                                // back in single player: this player's own
	CHECK_EQ(g_liveResMul, 3); CHECK(unit_holds(1, US_RANGE, 20)); CHECK(unit_holds(1, US_RSTR, 50)); CHECK_EQ(*live, 30);
	CHECK_EQ(*(DWORD *)0x00483aeb, 10000);
	t_hm_end();
	CHECK(unit_holds(1, UC_SELL, 16)); CHECK_EQ(*(BYTE *)0x00449c79, 0x0F);
}

TEST(host_mods_need_the_rule_and_the_whole_block)
{
	t_hm_start();
	g_jenResMul = 7; t_hm.resMul = 10; MP_SESSION = 1;
	jen_sync(); CHECK_EQ(g_liveResMul, 10);
	t_rulesV = 0; jen_sync(); CHECK_EQ(g_liveResMul, 1);       // a player can't run them: the original for everyone
	t_rulesV = ~0u; t_hmLen = 0; jen_sync(); CHECK_EQ(g_liveResMul, 1);
	t_hmLen = sizeof t_hm - 2; jen_sync(); CHECK_EQ(g_liveResMul, 1);
	t_hm.spear = 1; g_jenSpear = 1;                            // a host of another release: its block has another size
	t_hmLen = sizeof t_hm - 2 * US_COUNT; jen_sync();           // (1.10.4's: no stats for the neutral spearmen)
	CHECK_EQ(g_liveResMul, 1); CHECK_EQ(g_liveSpear, 0); CHECK(unit_holds(1, US_RANGE, 15));
	t_hmLen = sizeof t_hm; jen_sync(); CHECK_EQ(g_liveSpear, 1);
	t_hm.spear = 0; g_jenSpear = 0;
	t_hmLen = sizeof t_hm; g_cfgGet = NULL; jen_sync(); CHECK_EQ(g_liveResMul, 1); CHECK(!jen_host_can());
	g_cfgGet = t_hm_get; CHECK(jen_host_can());
	g_jeOk[JE_UNITS] = FALSE; CHECK(!jen_host_can()); g_jeOk[JE_UNITS] = TRUE;
	t_hm_end();
}

TEST(host_mods_from_the_wire_are_held_within_bounds)
{
	JenShared j;
	memset(&j, 0x7f, sizeof j); jen_shared_clean(&j);
	CHECK_EQ(j.pillageOff, PIL_NORAIDS); CHECK_EQ(j.resMul, RESMUL_MAX); CHECK_EQ(j.plague, 2); CHECK_EQ(j.work, RECLAIM_MAX); CHECK_EQ(j.uncap, 1);
	CHECK_EQ(j.unit[1][US_SPEED], 100); CHECK_EQ(j.unit[1][US_RANGE], 50); CHECK_EQ(j.unit[0][UC_SELL], -1);   // (peasants have no price)
	memset(&j, 0x80, sizeof j); jen_shared_clean(&j);
	CHECK_EQ(j.pillageOff, PIL_ON);
	CHECK_EQ(j.resMul, 1); CHECK_EQ(j.plague, 0); CHECK_EQ(j.work, 1); CHECK_EQ(j.men, 1); CHECK_EQ(j.unit[6][US_MELEE], -1);
}

TEST(host_mods_panel_says_who_decides)
{
	char v[96]; BOOL rs;
	t_hm_start();
	g_jenResMul = 3; t_hm.resMul = 10; t_hm.unit[1][US_RSTR] = 150; g_unitSel = 1;
	menu_value(M_JEN_RESMUL, v, sizeof v, &rs); CHECK(!strcmp(v, "3x"));
	MP_SESSION = 1;
	menu_value(M_JEN_RESMUL, v, sizeof v, &rs); CHECK(!strcmp(v, "Host: 10x"));
	menu_value(M_JEN_STAT + US_RSTR, v, sizeof v, &rs); CHECK(!strcmp(v, "Host: 150"));
	menu_value(M_JEN_DOOR_IN, v, sizeof v, &rs); CHECK(!strcmp(v, "Host: 5000 (original)"));
	menu_change(M_JEN_RESMUL); CHECK_EQ(g_jenResMul, 3); CHECK_EQ(g_liveResMul >= 1, 1);   // a joiner's click does nothing
	menu_change(M_JEN_DOOR_IN); CHECK_EQ(g_jenDoorIn, DOOR_IN);
	menu_reset_jen(); CHECK_EQ(g_jenResMul, 3);
	BOOL mud = g_moatMud; menu_change(M_MOATMUD); CHECK_EQ(g_moatMud, mud);
	menu_value(M_MOATMUD, v, sizeof v, &rs); CHECK(!strcmp(v, "Host: Off"));
	BOOL mercs = g_fixMercs; menu_change(M_MERCS); CHECK_EQ(g_fixMercs, mercs);   // the mercenary fix: the host's too
	menu_value(M_MERCS, v, sizeof v, &rs); CHECK(!strncmp(v, "Host: ", 6));
	t_hm_lobby(TRUE, TRUE, FALSE);                             // the host before the start: its own, to change
	menu_value(M_JEN_RESMUL, v, sizeof v, &rs); CHECK(!strcmp(v, "3x"));
	menu_change(M_JEN_RESMUL); CHECK_EQ(g_jenResMul, 4);
	menu_change(M_JEN_DOOR_IN); CHECK_EQ(g_jenDoorIn, 10000);
	t_hm_lobby(TRUE, TRUE, TRUE);                              // and once the game has started
	menu_change(M_JEN_RESMUL); CHECK_EQ(g_jenResMul, 4);
	menu_change(M_JEN_DOOR_IN); CHECK_EQ(g_jenDoorIn, 10000);
	for (int i = 0; i < M_COUNT; i++) { menu_value(i, v, sizeof v, &rs); if (menu_mp_locked(i)) CHECK(strlen(v) <= 32); }
	t_hm_end();
}

TEST(host_mods_armies_castles_and_speed)   // (1.10.3: the ones that were single player only)
{
	t_hm_start();
	g_jenArmy = 2000; g_jenPop = 500; g_garOwn = TRUE; g_garMen[4] = 900;
	jen_sync(); CHECK_EQ(CASTLE_CAP[4], 900);
	t_hm.army = 3000; t_hm.icons = 2; t_hm.pop = 2500; t_hm.speed = 1; t_hm.doorIn = 80000; t_hm.doorOut = 100000; t_hm.gar = GAR_ARMY;
	MP_SESSION = 1; mp_cfg_changed();
	CHECK_EQ(*(DWORD *)0x004a97c4, 3000); CHECK_EQ(*(DWORD *)0x004aa1b5, 3000); CHECK_EQ(g_livePop, 2500);
	CHECK_EQ(*(DWORD *)0x00465257, 1200); CHECK_EQ(*(DWORD *)0x004652b7, 1800);
	CHECK_EQ(*(DWORD *)0x00483aeb, 80000); CHECK_EQ(*(DWORD *)0x00484ac7, 100000);
	for (int k = 0; k < 5; k++) CHECK_EQ(CASTLE_CAP[k], 3000);
	CHECK_EQ(*(DWORD *)(AI_CAP_READ + 3), (DWORD)g_aiCap); CHECK_EQ(g_aiCap[4], 600);
	CHECK(l2hd_speed_free(GAME_SPEED)); *GAME_SPEED = 150; jen_sync(); CHECK_EQ(*GAME_SPEED, 150);
	t_hm.speed = 0; jen_sync(); CHECK(!l2hd_speed_free(GAME_SPEED)); CHECK_EQ(*GAME_SPEED, 100);
	t_hm.gar = GAR_OWN; for (int k = 0; k < 5; k++) t_hm.garMen[k] = (short)(100 * (k + 1)); t_hm.garMen[4] = 9000;
	jen_sync(); CHECK_EQ(CASTLE_CAP[0], 100); CHECK_EQ(CASTLE_CAP[3], 400); CHECK_EQ(CASTLE_CAP[4], 3000);   // (held to the army size)
	char v[96]; BOOL rs;
	menu_value(M_GARRISON, v, sizeof v, &rs); CHECK(!strcmp(v, "Host: Own sizes"));
	g_garSel = 3; menu_value(M_GMEN, v, sizeof v, &rs); CHECK(!strcmp(v, "Host: 400")); g_garSel = 0;
	menu_value(M_JEN_ARMY, v, sizeof v, &rs); CHECK(!strcmp(v, "Host: 3000"));
	t_rulesV = 0; jen_sync();                                  // a player can't: the original game for everyone
	CHECK_EQ(*(DWORD *)0x004a97c4, ARMY_SIZE); CHECK_EQ(CASTLE_CAP[4], 600); CHECK_EQ(g_livePop, 0); CHECK_EQ(*(DWORD *)0x00483aeb, DOOR_IN);
	MP_SESSION = 0; jen_sync(); CHECK_EQ(*(DWORD *)0x004a97c4, 2000); CHECK_EQ(CASTLE_CAP[4], 900); CHECK_EQ(g_livePop, 500);
	JenShared j, none;                                         // what a host offers
	jen_shared_none(&none);
	g_jenMods = FALSE; jen_shared_run(&j); CHECK_EQ(j.gar, GAR_OWN); CHECK_EQ(j.garMen[4], 900); CHECK_EQ(j.army, ARMY_SIZE);
	g_garOwn = FALSE; jen_shared_run(&j); CHECK(!memcmp(&j, &none, sizeof j));   // his mods off: nothing
	g_jenMods = TRUE;
	t_hm_end();
	CHECK_EQ(*(DWORD *)0x004a97c4, ARMY_SIZE); CHECK_EQ(CASTLE_CAP[4], 600);
}

TEST(host_mods_castle_designs)
{
	BYTE buf[CD_REC];
	char p[MAX_PATH]; t_path(p, sizeof p, "STNFIEL2.PL8");
	t_write_stnfiel2();
	t_hm_start();
	*(int *)0x0057a0f0 = 0; *(int *)0x00553528 = 4;
	CHECK(cd_ok()); CHECK(!g_cdStock);                         // (the tests' own file isn't the game's: this player couldn't)
	g_jenDesign[4] = 1; t_hm.design[4] = 3;                    // Chambers here, Goodrich at the host's
	CHECK_EQ(t_first(buf), CD_REC); CHECK_EQ(g_cdLayout, 9); t_second(buf);
	MP_SESSION = 1;
	CHECK_EQ(t_first(buf), -1);                                // a player without the game's file: every castle its own map
	t_rulesV |= 1u << RU_DESIGNS;
	CHECK_EQ(t_first(buf), CD_REC); CHECK_EQ(buf[0], 2 * 12 + 1); CHECK_EQ(t_second(buf), CD_REC); CHECK_EQ(g_cdLastLayout, 12);
	char v[96]; BOOL rs;
	menu_value(M_JEN_DESIGN + 4, v, sizeof v, &rs); CHECK(!strcmp(v, "Host: Goodrich"));
	menu_change(M_JEN_DESIGN + 4); CHECK_EQ(g_jenDesign[4], 1);
	*(int *)0x00553528 = 3; CHECK_EQ(t_first(buf), -1); t_second(buf);   // a kind the host left alone
	t_hm_end();
	DeleteFileA(p); t_shipped_settings();
}

TEST(host_mods_wire_bounds_for_armies_and_castles)
{
	JenShared j;
	memset(&j, 0x7f, sizeof j); jen_shared_clean(&j);
	CHECK_EQ(j.doorIn, DOOR_MAX); CHECK_EQ(j.army, ARMY_MAX); CHECK_EQ(j.pop, POP_MAX); CHECK_EQ(j.icons, 3); CHECK_EQ(j.speed, 1);
	CHECK_EQ(j.gar, GAR_OWN); CHECK_EQ(j.garMen[0], GARRISON_MAX);
	for (int k = 0; k < 5; k++) CHECK_EQ(j.design[k], cd_count(k));
	memset(&j, 0x80, sizeof j); jen_shared_clean(&j);
	CHECK_EQ(j.doorOut, 1); CHECK_EQ(j.army, ARMY_MIN); CHECK_EQ(j.pop, 0); CHECK_EQ(j.icons, 0); CHECK_EQ(j.gar, GAR_ORIGINAL); CHECK_EQ(j.design[4], 0);
	j.pop = 760; jen_shared_clean(&j); CHECK_EQ(j.pop, 700);   // (in hundreds, as Jen's)
}
