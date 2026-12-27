// lords_ai.h - the computer lords on the campaign map ([Game] SmarterLords, F9 > County map, Off = the game's own).
// Our own code. Single player. Included from lords2hd.c before the enemy sieges, whose hooks and gathering it shares
// (lsiege_*).
//
// The game's lords pick a county by distance, cattle, grain and whether it has a garrison at all, never by the men who
// defend it; call up a fixed share of a county's people whatever the weapons (half of them peasants); chase any army
// within 5 squares; and march on from a county they took, leaving nobody. On:
//   - strength: a county whose defenders are stronger than the army (sl_def, LA_NEED percent) isn't attacked; the
//     army takes another, or gathers with the lord's other armies until they are strong enough (lsiege_gather). Each
//     turn it waits it asks LA_EASE less, down to LA_LEAST. A human lord's castle, where the siege is played, falls to
//     less than its walls suggest: twice its garrison's men (or Enemy sieges' factor), stronger man for man, will do;
//   - the levy: as many men as there are weapons and an eighth more, at most the game's share;
//   - chases: a stronger army is left alone;
//   - guards: an army that has taken a county next to a rival's stays there while the lord has another army to attack
//     with (at most one guard for every three counties);
//   - relief: an army marches on a besieger of one of the lord's castles when it is about as strong;
//   - and two repairs of their diplomacy (h_la_war, h_la_leader).
#define LA_NEED 120
#define LA_EASE 10
#define LA_LEAST 60
#define LA_WAITS 3        // the lord's campaign passes over every county this many times, then goes as the game would
#define LA_RELIEF 20      // relief: at most this many squares away
static BYTE g_slWait[0x97];        // turns an army has waited to gather (sl_wait; the slot can be another army's by now)
static DWORD g_slWho[0x97];        // the army that waited: its lord, name and season raised, as the captains know one
static int lsiege_rally(int a, unsigned owner, int home, BYTE in[0x97]);
static BYTE g_slPass[6];           // campaigns in a row in which the lord found no county weak enough
static int g_slSeason;             // the season played last (sl_season)
static int g_slCampaign;           // the lord whose campaign step (FUN_0049f977) runs
static BOOL lords_on(void) { return g_lordsOk && g_lordsSet && fix_on(TRUE); }
static BOOL ally_on(void) { return g_allyOk && g_lordsSet && fix_on(TRUE); }

#define SL_SEASONS (*(int *)0x00553240)   // seasons played, 0 at a new game (FUN_00448440 counts them)
static DWORD sl_who(int a) { return S3_ARMY(a, 0) | (DWORD)S3_ARMY(a, 0x14f) << 8 | (DWORD)*(WORD *)(0x0052f0b0 + a * 0x1a4 + 0x164) << 16; }
static int sl_wait(int a) { return a > 0 && a < 0x97 && S3_ARMY(a, 8) == 1 && g_slWho[a] == sl_who(a) ? g_slWait[a] : 0; }
static void sl_wait_set(int a, int turns) { if (a > 0 && a < 0x97) g_slWait[a] = (BYTE)turns, g_slWho[a] = sl_who(a); }
// Another game: nobody has waited yet. After a load (h_save_read), and when the seasons played go back (a new campaign).
static void sl_forget(void)
{
	memset(g_slWait, 0, sizeof g_slWait); memset(g_slWho, 0, sizeof g_slWho); memset(g_slPass, 0, sizeof g_slPass);
	g_slSeason = 0;
}
static void sl_season(void)
{
	int now = SL_SEASONS;
	if (now < g_slSeason) sl_forget();
	g_slSeason = now;
}

static int (__cdecl *g_armyStr)(int) = (int (__cdecl *)(int))0x004ab2aa;   // FUN_004ab2aa: men by type and weight
#define SL_LORD(p, off) (*(BYTE *)(0x0057bf00 + (p) * 0x160 + (off)))
#define SL_PEOPLE(c) (*(int *)(0x0053f9d4 + (c) * 0x300))
#define SL_WEAPONS(p) (*(int *)(0x0057c038 + (p) * 0x160))
#define SL_ARMS 12         // what an armed man counts on average (0x4d4b98: bow, sword 13, pike 9, mace 8, crossbow 16)
#define SL_PEASANT 2

// What stands against an attack on county c by lord p's army, in the game's own strength (men by type and weight).
static int sl_def_walls(int c, BOOL walls)
{
	int owner = S3_CTY(c, 5), g = S3_GARRISON(c), sum = 0;
	for (int b = 1; b < 0x97; b++)   // the owner's armies in the county
		if (owner && S3_ARMY(b, 8) == 1 && (signed char)S3_ARMY(b, 0) == owner && S3_ARMY(b, 0x10) == c && !S3_ARMY(b, 0x198)) sum += g_armyStr(b);
	if (S3_CTY(c, 0x1c0) && g > 0 && g < 0x97) {   // the castle multiplies its garrison (as the game reckons a siege nobody plays)
		static const BYTE kWall[6] = { 10, 16, 20, 25, 32, 40 };
		int k = S3_CTY(c, 0x1c0);
		return sum + g_armyStr(g) * (walls ? kWall[k > 5 ? 5 : k] : 10) / 10;
	}
	if (sum) return sum;
	if (!owner) {   // a neutral county's militia: a share of its people by the difficulty, some with bows, pikes and maces (FUN_004a50ae)
		static const BYTE kShare[4] = { 25, 40, 50, 60 };
		if ((signed char)S3_CTY(c, 0x0c) < 11) return 0;
		int d = *(int *)0x0053f23c, n = SL_PEOPLE(c) * kShare[d < 0 ? 0 : d > 3 ? 3 : d] / 100;
		int armed = n >= 480 ? 300 : n >= 360 ? 170 : n >= 240 ? 120 : n >= 120 ? 60 : 0;
		return armed * SL_ARMS + (n - armed) * (g_liveSpear ? militia_calc() : SL_PEASANT);
	}
	return SL_PEOPLE(c) * 40 / 100 * SL_PEASANT;   // its people called up against the attacker
}
static int sl_def(int c) { return sl_def_walls(c, TRUE); }
// TRUE: men of strength str are enough to besiege a human lord's castle in county c (see the top).
static BOOL sl_storm(int c, int men, int str)
{
	int o = S3_CTY(c, 5), g = S3_GARRISON(c);
	if (o < 1 || o > 5 || !SL_LORD(o, 5) || !S3_CTY(c, 0x1c0) || g <= 0 || g >= 0x97) return FALSE;
	return men >= lsiege_need(S3_MEN(g)) && (long long)str * 100 >= (long long)sl_def_walls(c, FALSE) * LA_NEED;
}
// TRUE: army a is too weak for county c (another lord's or neutral), by its strength and how long it has waited.
static BOOL lords_weak(int a, int c)
{
	if (!lords_on() || !computer_army(a) || c <= 0 || c > counties_n() || S3_CTY(c, 5) == (signed char)S3_ARMY(a, 0)) return FALSE;
	if (S3_CTY(c, 5) && S3_CTY(c, 5) == SL_LORD((signed char)S3_ARMY(a, 0), 0x81)) return FALSE;   // his ally's: it goes there to help
	if (sl_storm(c, S3_MEN(a), g_armyStr(a))) return FALSE;
	int need = LA_NEED - LA_EASE * sl_wait(a);
	return (long long)g_armyStr(a) * 100 < (long long)sl_def(c) * max(need, LA_LEAST);
}

// An army gathers men in county c: the lord's guards there who stand idle join in (roaming, no target: they merge).
static void lords_call_guards(int p, int c)
{
	if (!lords_on()) return;
	for (int b = 1; b < 0x97; b++) {
		if (S3_ARMY(b, 8) != 1 || (signed char)S3_ARMY(b, 0) != p || S3_ARMY(b, 0x10) != c || S3_ARMY(b, 0x1a) != 3 ||
			!S3_ARMY(b, 0x150) || S3_ARMY(b, 0x198) || S3_ARMY(b, 0x199)) continue;
		S3_ARMY(b, 0x1a) = 2; S3_ARMY(b, 0x151) = 0; sl_wait_set(b, max(sl_wait(b), 1));
		logf_("enemy lords: army %d (lord %d, %d men) leaves its guard in county %d to join the others", b, p, S3_MEN(b), c);
	}
}

// The lord's target when his campaign step looks for one (FUN_004a03f2; not the raids', which name a rival).
typedef int (__cdecl *la_pick_fn)(unsigned, int, int, unsigned);
typedef int (__cdecl *la_levy_fn)(int, int, int, int);
typedef void (__cdecl *la_lord_fn)(int);
static la_pick_fn o_la_pick;
static la_levy_fn o_la_levy;
static la_lord_fn o_la_campaign, o_la_leader;
static army_fn o_la_nearest;
static player_county_fn o_la_war;
static BOOL sl_free(int a, unsigned p)
{
	return S3_ARMY(a, 8) == 1 && (unsigned)(signed char)S3_ARMY(a, 0) == p && !S3_ARMY(a, 0x198) && !S3_ARMY(a, 0x199) && S3_ARMY(a, 0x150);
}
// The strength the lord can send: his strongest free army, or a levy with the weapons in store, and the free armies in
// counties joined to that army's that fit with it (they gather: lsiege_rally). *men: how many they are.
static int sl_can(unsigned p, int *men)
{
	int best = SL_WEAPONS(p) * SL_ARMS, lead = 0;
	*men = SL_WEAPONS(p);
	for (int a = 1; a < 0x97; a++)
		if (sl_free(a, p)) {
			int s = g_armyStr(a);
			if (s > best) best = s, lead = a, *men = S3_MEN(a);
		}
	int at = lead ? S3_ARMY(lead, 0x10) : 0;
	if (at > 0 && at <= counties_n() && S3_CTY(at, 5) == p) {
		BYTE in[0x97];
		int sum = 0, n = 0;
		lsiege_rally(lead, p, at, in);
		for (int a = 1; a < 0x97; a++) if (in[a]) sum += g_armyStr(a), n += S3_MEN(a);
		if (sum > best) best = sum, *men = n;
	}
	return best;
}
static int __cdecl h_la_pick(unsigned p, int from, int first, unsigned rival)
{
	if (rival || !lords_on() || g_slCampaign != (int)p || p < 1 || p > 5 || from < 1 || from > counties_n()) return o_la_pick(p, from, first, rival);
	if (g_slPass[p] >= LA_WAITS) {
		int r = o_la_pick(p, from, first, rival) & 0xff;
		if (r || !first) g_slPass[p] = 0;
		return r;
	}
	int men, can = sl_can(p, &men), best = 0x80, pick = 0, n = counties_n(), strong = 0;
	for (int c = 1; c <= n; c++) {
		unsigned own = S3_CTY(c, 5);
		if (own == p || (first && SL_LORD(p, 0x48) != own) || !g_atWar(p, own) || !g_bordersOwn(p, c)) continue;
		int def = sl_def(c);
		if ((long long)can * 100 < (long long)def * LA_NEED && !sl_storm(c, men, can)) { strong++; continue; }
		int d = g_cellDist(S3_CTY(from, 0x6c), S3_CTY(from, 0x6d), S3_CTY(c, 0x6c), S3_CTY(c, 0x6d));
		int cattle = *(int *)(0x0053fc00 + c * 0x300), grain = *(int *)(0x0053fbd4 + c * 0x300);
		d -= cattle > 200 ? 20 : cattle > 100 ? 10 : 0;
		d -= grain > 2500 ? 20 : grain > 1200 ? 10 : grain > 500 ? 5 : 0;
		d += (int)((long long)def * 20 / max(can, 1));   // of two alike, the weaker
		if (d < best) best = d, pick = c;
	}
	SL_LORD(p, 0x4b) = (BYTE)pick;
	if (pick) { g_slPass[p] = 0; logf_("enemy lords: lord %u goes for county %d (its defence %d, he can send %d)", p, pick, sl_def(pick), can); }
	else if (!first && strong) { g_slPass[p]++; logf_("enemy lords: lord %u waits: %d counties in reach, all too strong for %d", p, strong, can); }
	return pick != 0;
}
static void sl_tally(int p)   // a log line a season for each lord, while the switch is on
{
	int own = 0, armies = 0, men = 0, str = 0;
	for (int c = 1; c <= counties_n(); c++) own += S3_CTY(c, 5) == p;
	for (int a = 1; a < 0x97; a++) if (S3_ARMY(a, 8) == 1 && (signed char)S3_ARMY(a, 0) == p) armies++, men += S3_MEN(a), str += g_armyStr(a);
	logf_("computer lord %d: %d counties, %d armies, %d men, strength %d, weapons %d, ally %d", p, own, armies, men, str, SL_WEAPONS(p), SL_LORD(p, 0x81));
}
static void __cdecl h_la_campaign(int p)
{
	sl_season();
	if (p > 0 && p < 6 && lords_on()) sl_tally(p);
	g_slCampaign = p; o_la_campaign(p); g_slCampaign = 0;
}
// The levy for a campaign: men for the weapons in store, and an eighth more.
static int __cdecl h_la_levy(int c, int share, int least, int mode)
{
	if (lords_on() && g_slCampaign && mode == 1 && c > 0 && c <= counties_n() && S3_CTY(c, 5) == g_slCampaign && SL_PEOPLE(c) > 0) {
		int arms = SL_WEAPONS(g_slCampaign), want = max(arms + arms / 8, 100), s = (want * 100 + SL_PEOPLE(c) - 1) / SL_PEOPLE(c);
		if (s < share) {
			logf_("enemy lords: lord %d calls up %d%% of county %d's %d people for %d weapons (the game: %d%%)", g_slCampaign, s, c, SL_PEOPLE(c), arms, share);
			share = max(s, 1);
		}
	}
	return o_la_levy(c, share, least, mode);
}
// The nearest enemy army (its distance; 0x00553f8c its number), for a roaming army's chase: a stronger one is left alone.
static int __cdecl h_la_nearest(int a)
{
	int d = o_la_nearest(a), b = *(int *)0x00553f8c;
	return d < 6 && lords_on() && computer_army(a) && b > 0 && b < 0x97 && g_armyStr(b) > g_armyStr(a) ? 1000 : d;
}

static int sl_roamers(int p, int but)
{
	int n = 0;
	for (int b = 1; b < 0x97; b++) if (b != but && S3_ARMY(b, 8) == 1 && (signed char)S3_ARMY(b, 0) == p && S3_ARMY(b, 0x1a) == 2 && !S3_ARMY(b, 0x198)) n++;
	return n;
}
// A roaming army's turn: TRUE when it has its order (to a besieged castle, or to stay as a guard).
static BOOL lords_duty(int a)
{
	if (!lords_on() || !computer_army(a) || S3_ARMY(a, 0x1a) != 2 || S3_ARMY(a, 0x199) || S3_ARMY(a, 0x198)) return FALSE;
	int p = (signed char)S3_ARMY(a, 0), now = S3_ARMY(a, 0x10), n = counties_n(), bd = LA_RELIEF + 1, bb = 0, mine = 0, guards = 0;
	for (int c = 1; c <= n; c++) {
		if (S3_CTY(c, 5) != p) continue;
		mine++;
		int g = S3_GARRISON(c);
		if (g <= 0 || g >= 0x97 || !S3_ARMY(g, 0x19a)) continue;
		int b = S3_ARMY(g, 0x19a);   // the besieger
		if (b <= 0 || b >= 0x97 || S3_ARMY(b, 8) != 1 || (signed char)S3_ARMY(b, 0) == p || !g_atWar(p, (signed char)S3_ARMY(b, 0))) continue;
		int d = g_cellDist((signed char)S3_ARMY(a, 0x0a), (signed char)S3_ARMY(a, 0x0b), (signed char)S3_ARMY(b, 0x0a), (signed char)S3_ARMY(b, 0x0b));
		if (d < bd && g_armyStr(a) * 10 > g_armyStr(b) * 9) bd = d, bb = b;
	}
	if (bb) {
		logf_("enemy lords: army %d (lord %d, %d men) marches on army %d, which besieges his castle", a, p, S3_MEN(a), bb);
		S3_ARMY(a, 0x150) = 0; S3_ARMY(a, 0x16) = S3_ARMY(bb, 0x0a); S3_ARMY(a, 0x17) = S3_ARMY(bb, 0x0b);
		return TRUE;
	}
	if (now <= 0 || now > n || S3_CTY(now, 5) != p || S3_GARRISON(now) || sl_wait(a) || !sl_roamers(p, a)) return FALSE;
	int to = S3_ARMY(a, 0x151);
	if (to && to <= n && S3_CTY(to, 5) != p) return FALSE;   // it has its orders: another county
	for (int b = 1; b < 0x97; b++)   // (others gather here: no guard, they need it)
		if (b != a && sl_wait(b) && S3_ARMY(b, 8) == 1 && (signed char)S3_ARMY(b, 0) == p && S3_ARMY(b, 0x10) == now) return FALSE;
	for (int b = 1; b < 0x97; b++) if (b != a && S3_ARMY(b, 8) == 1 && (signed char)S3_ARMY(b, 0) == p && S3_ARMY(b, 0x1a) == 3) {
		if (S3_ARMY(b, 0x10) == now || S3_ARMY(b, 0x11) == now) return FALSE;
		guards++;
	}
	if (guards >= max(1, mine / 3)) return FALSE;
	BOOL border = FALSE;
	for (int k = 0; k < 16 && !border; k++) {   // its neighbours (county +0x10c, ended by 0): a rival's?
		int o = *(BYTE *)(0x0053fa0c + now * 0x300 + k);
		if (!o || o > n) break;
		border = S3_CTY(o, 5) && S3_CTY(o, 5) != p && g_atWar(p, S3_CTY(o, 5));
	}
	if (!border) return FALSE;
	logf_("enemy lords: army %d (lord %d, %d men) stays to guard county %d", a, p, S3_MEN(a), now);
	S3_ARMY(a, 0x1a) = 3; S3_ARMY(a, 0x11) = (BYTE)now;
	g_walkCentre(a, (unsigned)now);
	S3_ARMY(a, 0x150) = 0; S3_ARMY(a, 0x16) = (BYTE)*(int *)0x00569570; S3_ARMY(a, 0x17) = (BYTE)*(int *)0x00569578;
	return TRUE;
}

// The two repairs. FUN_004a16f7 (may lord p fight lord o?) added an offence against the ally each
// time it was only asked, once for every county of his in a lord's search, so alliances broke by themselves, the
// player's too (open-lords2's B74): it answers now without counting, also when the ally is the player. FUN_004a01ea (the lord all others turn on: first,
// with 40% of the map) gave up at a dead or unused lord with a lower number (B70): it looks at the living ones only.
static int __cdecl h_la_war(unsigned p, int o)
{
	if (o && p > 0 && p < 6 && ally_on() && SL_LORD(p, 0x81) == o) return 0;
	return o_la_war(p, o);
}
static void __cdecl h_la_leader(int p)
{
	o_la_leader(p);
	if (!ally_on() || p < 1 || p > 5 || SL_LORD(p, 0xeb) || SL_LORD(p, 0x48)) return;
	for (int o = 1; o < 6; o++)
		if (o != p && SL_LORD(o, 4) && SL_LORD(o, 0x2b) == 1 && SL_LORD(o, 0x60) >= 40) { SL_LORD(p, 0x48) = (BYTE)o; return; }
}
