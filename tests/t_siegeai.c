/* t_siegeai.c - the computer in sieges (hd\siege_ai.h, Enemy tactics Hard and Legendary). Our own code. */
static void __cdecl t_sa_game(void) { t_calls++; }
static void t_sa(int level)
{
	g_saOk = TRUE; g_aiLevel = level; *(int *)0x0053e8fc = 1; *(int *)0x00553030 = 0;
	o_sa_maces = o_sa_pikes = t_sa_game;
	*(int *)0x00568458 = 4; memset((void *)(0x566520 + 4 * 0x34), 0, 0x34); GRP_B(4, 0x00) = 2;
	*(int *)0x00553fb0 = 0; *(int *)0x0053e990 = 0; *(int *)0x004d9c84 = 1; *(int *)0x004d9c80 = 1; *(int *)0x005440a8 = 0;
	sa_reset();
}
TEST(siege_men_under_fire_set_to_work)
{
	t_sa(1);
	h_sa_maces(); CHECK_EQ(GRP_S(4, 0x1a), 6); CHECK_EQ(GRP_S(4, 0x1c), 0);   // the idle start skipped
	GRP_B(4, 0x0c) = 1; h_sa_maces(); CHECK_EQ(GRP_S(4, 0x1a), 15); CHECK_EQ(GRP_S(4, 0x1c), 199);
	GRP_S(4, 0x1a) = 40; GRP_S(4, 0x1c) = 10; h_sa_maces(); CHECK_EQ(GRP_S(4, 0x1a), 40); CHECK_EQ(GRP_S(4, 0x1c), 10);   // at work already
	t_sa(2); GRP_B(4, 0x0c) = 1; h_sa_pikes(); CHECK_EQ(GRP_S(4, 0x1a), 8);
	CHECK(t_calls > 0);
}
TEST(siege_everyone_goes_in_once_there_is_a_way)
{
	t_sa(1); *(int *)0x00553fb0 = 4; *(int *)0x0053e990 = 4;
	h_sa_maces(); CHECK_EQ(*(int *)0x004d9c84, 1);                          // not its think
	GRP_S(4, 0x1c) = 199; h_sa_maces(); CHECK_EQ(*(int *)0x004d9c84, 5);
	h_sa_pikes(); CHECK_EQ(*(int *)0x004d9c80, 2); CHECK_EQ(*(int *)0x005440a8, 7);
}
TEST(siege_garrison_comes_out_sooner)
{
	t_sa(0); CHECK_EQ(*(int *)0x00552ff0, 0x104);
	t_sa(1); CHECK_EQ(*(int *)0x00552ff0, 150);
	t_sa(2); CHECK_EQ(*(int *)0x00552ff0, 100);
	*(int *)0x00553030 = 1; sa_reset(); CHECK_EQ(*(int *)0x00552ff0, 0x104); *(int *)0x00553030 = 0;   // multiplayer
	*(int *)0x0053e8fc = 0; sa_reset(); CHECK_EQ(*(int *)0x00552ff0, 0x104);                         // a field battle
	t_sa(0); GRP_B(4, 0x0c) = 1; h_sa_maces(); CHECK_EQ(GRP_S(4, 0x1a), 0);                         // Normal: the game's own
	g_saOk = FALSE; g_aiLevel = 0;
}
