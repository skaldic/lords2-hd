// siege_ai.h - the computer in sieges (Enemy tactics, [Game] BattleAI, Hard and Legendary; single player). Our own code.
// Included from lords2hd.c after the engine wait. The game's own rules go by a fixed timetable:
//   - its storming groups (FUN_0048d6fc maces and swords, FUN_0048d412 peasants and pikes) stand or gather for their
//     first thinks (a think = 200 steps, 2.4 s) even while arrows fall on them, and once a way in is open only every
//     third think of ALL of them together sends one in, so with some numbers of groups the same ones never go;
//   - a garrison comes out only when it is about 3.6 times as strong as the besiegers (0x552ff0 = 260).
// Here: a storming group sets to work at once when it is hit, and skips the idle start; once there is a way in each of
// them goes in at its next think; and a garrison comes out when it is SA_SORTIE_* (its strength over the enemy's in
// percent, less 100) stronger. How it storms, fills the moat and opens its gate stays the game's.
#define SA_SORTIE_HARD 150     // 2.5 times as strong
#define SA_SORTIE_LEGEND 100   // twice
#define SA_SORTIE_GAME 0x104
#define SA_MACES 0x0f          // the think at which maces and swords go to work on the moat (the game: after 36 s)
#define SA_MACES_GO 6          // the think at which they leave their place
#define SA_PIKES 8             // peasants and pikes: the same (after 20 s)
#define SA_WAY_IN (*(int *)0x00553fb0 >= 3 && *(int *)0x0053e990 != 0)
static void (__cdecl *o_sa_maces)(void), (__cdecl *o_sa_pikes)(void);
static BOOL g_saOk;
static BYTE g_saSaid[0x51];
static BOOL siege_ai_on(void) { return g_saOk && g_aiLevel >= 1 && fix_on(TRUE) && *(int *)0x0053e8fc != 0; }
static void sa_reset(void)   // a battle begins (battle_reset): when the garrison comes out
{
	memset(g_saSaid, 0, sizeof g_saSaid);
	*(int *)0x00552ff0 = !siege_ai_on() ? SA_SORTIE_GAME : g_aiLevel >= 2 ? SA_SORTIE_LEGEND : SA_SORTIE_HARD;
}
static void sa_say(int g, int what, const char *text)
{
	if (g_saSaid[g] & what) return;
	g_saSaid[g] |= (BYTE)what;
	if (g_blog) blog("ai %s g%d %s: %s", kAiLevel[g_aiLevel], g, ai_kind_name(GRP_B(g, 0x08)), text);
}
static void sa_think(int first, int work, int *turn, int goes)
{
	int g = *(int *)0x00568458;
	if (!siege_ai_on() || g < 1 || g > 0x50 || GRP_B(g, 0x0d)) return;
	short *think = &GRP_S(g, 0x1a);
	if (*think < first) *think = (short)first;
	if (GRP_B(g, 0x0c) && *think < work && !SA_WAY_IN) {
		*think = (short)work; GRP_S(g, 0x1c) = 199;
		sa_say(g, 1, "under fire, sets to work");
	}
	if (SA_WAY_IN && GRP_S(g, 0x1c) >= 199) { *turn = goes; sa_say(g, 2, "a way in, goes"); }
}
static void __cdecl h_sa_maces(void) { sa_think(SA_MACES_GO, SA_MACES, (int *)0x004d9c84, 5); o_sa_maces(); }   // (5: its next is 0, the turn that goes in)
static void __cdecl h_sa_pikes(void)
{
	sa_think(0, SA_PIKES, (int *)0x004d9c80, 2);
	int g = *(int *)0x00568458;
	if (siege_ai_on() && g >= 1 && g <= 0x50 && SA_WAY_IN && GRP_S(g, 0x1c) >= 199 && *(int *)0x005440a8 < 7) *(int *)0x005440a8 = 7;   // (its seven turns of waiting are over)
	o_sa_pikes();
}
static void sa_install(void)
{
	static const BYTE k[] = { 0x55, 0x8B, 0xEC, 0x53, 0x56, 0x57 };   // push ebp; mov ebp,esp; push ebx/esi/edi
	g_saOk = hook_code((BYTE *)0x0048d6fc, k, sizeof k, h_sa_maces, &o_sa_maces) && hook_code((BYTE *)0x0048d412, k, sizeof k, h_sa_pikes, &o_sa_pikes);
	logf_("enemy tactics in sieges %s", g_saOk ? "ready" : "hooks failed: off");
}
