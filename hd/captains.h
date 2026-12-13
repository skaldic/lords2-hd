/* captains.h - army captains ([Game] Captains=1, off by default): every lord's army is led by a named captain with
 * experience, levels and traits. Build 1: the traits and the background are titles, they change nothing in the game.
 * Single player campaigns only: nothing is written when off, in multiplayer or in a custom battle.
 * Our own code; included by lords2hd.c before battle_record.h, whose hooks call the cap_on_* functions here.
 *
 * A captain is the army record's 7 spare bytes (+0x19d..+0x1a3), so it is saved, loaded, zeroed with a new record and
 * gone with a removed one by the game itself. As one little-endian number:
 *   bits 0-1   1 = a captain (0 = none, as every record the game makes)
 *   bit 2      maimed
 *   bits 6-11  experience in half points (0..63)
 *   bits 12-15 battles won (0..15)
 *   bits 16-18 background (the troop kind: 0 peasants .. 6 knights, 7 hired men)
 *   bits 19-21 face (0: the background's portrait)
 *   bits 22-28 name (0..127)
 *   bits 29-44 four traits of 4 bits (0 = none, 1..9, as CAP_TRAITS)
 * The rest (3-5, 45-55) is free and left as it is. */

#define CAP_AT 0x19d
#define CAP_ARMIES 150              // unit records 1..150 at 0x52f0b0, 0x1a4 bytes each
#define CAP_NAMES 128
#define CAP_TRAITS 9
enum { CAP_CASTLE_TAKER = 1, CAP_CASTELLAN, CAP_BOLD, CAP_HORSE_BREAKER, CAP_STUBBORN, CAP_WARY, CAP_AMBUSHER,
	CAP_RAIDER, CAP_OLD_CAMPAIGNER };

typedef struct { int mark, maimed, xp2, wins, bg, face, name, trait[4]; } captain_t;   // xp2: half points

static BOOL g_capOn;                 // the switch is on and every hook went in (battle_record.h)
static int g_capDebugXp;             // [Debug] CaptainXP: the experience a new captain of yours starts with
static int g_capDebugTrait[4];       // [Debug] CaptainTraits: the traits (1..9) a new captain of yours starts with
static int g_capQuestion;            // the last of "Autocalc battle?", "Surrender castle?", "Retreat from field?" opened

// The open battle's armies as it began: the result changes their records before it can be judged.
typedef struct { int slot, owner, name, formed, human, men[8], htype; } cap_side_t;
static struct { int on, calc, quit, thrown, cowner; cap_side_t side[2]; } g_capBattle;   // side 0: the attacker

static BYTE *cap_army(int slot) { return (BYTE *)0x0052f0b0 + slot * 0x1a4; }
static BOOL cap_is_army(int slot) { return slot >= 1 && slot <= CAP_ARMIES && cap_army(slot)[0] && cap_army(slot)[8] == 1; }
static BOOL cap_eligible(int slot)   // a lord's army, not a county's own defenders (+0x167: 1) raised for one battle
{
	if (!cap_is_army(slot)) return FALSE;
	int owner = (signed char)cap_army(slot)[0];
	return owner >= 1 && owner <= 5 && cap_army(slot)[0x167] != 1;
}
static BOOL cap_gate(void)   // 0x553030: multiplayer; 0x57a0f0: a custom battle
{
	return g_capOn && !*(const int *)0x00553030 && !*(const int *)0x0057a0f0;
}

/* ---- the 7 bytes ---- */

static unsigned long long cap_word(const BYTE *p)
{
	unsigned long long v = 0;
	for (int i = 6; i >= 0; i--) v = v << 8 | p[i];
	return v;
}
static int cap_bits(unsigned long long v, int at, int n) { return (int)(v >> at) & ((1 << n) - 1); }
static void cap_set_bits(unsigned long long *v, int at, int n, int x)
{
	unsigned long long mask = (unsigned long long)((1u << n) - 1) << at;
	*v = (*v & ~mask) | ((unsigned long long)x << at & mask);
}
static BOOL cap_decode(const BYTE *p, captain_t *c)   // FALSE: no captain in these bytes
{
	unsigned long long v = cap_word(p);
	c->mark = cap_bits(v, 0, 2);
	c->maimed = cap_bits(v, 2, 1);
	c->xp2 = cap_bits(v, 6, 6);
	c->wins = cap_bits(v, 12, 4);
	c->bg = cap_bits(v, 16, 3);
	c->face = cap_bits(v, 19, 3);
	c->name = cap_bits(v, 22, 7);
	for (int i = 0; i < 4; i++) c->trait[i] = cap_bits(v, 29 + 4 * i, 4);
	return c->mark == 1;
}
static void cap_encode(BYTE *p, const captain_t *c)
{
	unsigned long long v = cap_word(p);
	cap_set_bits(&v, 0, 2, c->mark);
	cap_set_bits(&v, 2, 1, c->maimed);
	cap_set_bits(&v, 6, 6, c->xp2);
	cap_set_bits(&v, 12, 4, c->wins);
	cap_set_bits(&v, 16, 3, c->bg);
	cap_set_bits(&v, 19, 3, c->face);
	cap_set_bits(&v, 22, 7, c->name);
	for (int i = 0; i < 4; i++) cap_set_bits(&v, 29 + 4 * i, 4, c->trait[i]);
	for (int i = 0; i < 7; i++) p[i] = (BYTE)(v >> (8 * i));
}
static BOOL cap_read(int slot, captain_t *c)   // the captain of army slot; FALSE: not an army, or none
{
	return cap_is_army(slot) && cap_decode(cap_army(slot) + CAP_AT, c);
}

/* ---- levels, backgrounds, names ---- */

static const int kCapLevels[8] = { 0, 2, 6, 10, 16, 20, 24, 30 };   // half points for levels 1..8
static int cap_level(int xp2) { int l = 1; while (l < 8 && xp2 >= kCapLevels[l]) l++; return l; }
static int cap_rank(int level) { return level >= 7 ? 3 : level >= 4 ? 2 : 1; }   // the background's: 3, 5, 7%

static const char *const kCapBackground[8] = { "Reeve of the levy", "Pavise captain", "Mace captain",
	"Serjeant-at-arms", "Schiltron master", "Master bowman", "Banneret", "Free company captain" };
static const char *const kCapTraitName[CAP_TRAITS + 1] = { "", "Castle taker", "Castellan", "Bold", "Horse breaker",
	"Stubborn", "Wary", "Ambusher", "Raider", "Old campaigner" };

static int cap_kind_men(const BYTE *r, int k) { return k < 7 ? ((const short *)(r + 0x16c))[k] : r[0x196]; }
static int cap_background(const BYTE *r)   // the largest troop kind, hired men a kind of their own; ties to the first
{
	int best = 0;
	for (int k = 1; k < 8; k++) if (cap_kind_men(r, k) > cap_kind_men(r, best)) best = k;
	return best;
}

static const char *const kCapGiven[32] = { "Adam", "Aldous", "Alan", "Bertram", "Brand", "Edric", "Edwin", "Elias",
	"Fulk", "Gerard", "Giles", "Godwin", "Hamon", "Harold", "Hugh", "Ivo", "Jocelyn", "Lambert", "Martin", "Miles",
	"Odo", "Osric", "Piers", "Ralph", "Ranulf", "Robert", "Roger", "Simon", "Thomas", "Walter", "Warin", "Wymond" };
static const char *const kCapPlace[32] = { "Ashby", "Bramley", "Calder", "Coldham", "Denby", "Eastry", "Elton",
	"Farne", "Fenby", "Garth", "Harby", "Holme", "Ilsley", "Kelby", "Ledsham", "Lowick", "Marlow", "Mickley",
	"Norbury", "Orme", "Penrith", "Raby", "Rydal", "Selby", "Stow", "Thorne", "Ulden", "Upton", "Welby", "Wragby",
	"Yarm", "Yelden" };
static void cap_name(int n, char *out, size_t size)   // 128 different pairs
{
	n &= CAP_NAMES - 1;
	snprintf(out, size, "%s of %s", kCapGiven[n % 32], kCapPlace[(n + 9 * (n / 32)) % 32]);
}
// A name no living captain has, the same lord's above all (else the least used), picked from the record so a reload
// gives the same.
static int cap_new_name(int slot)
{
	int used[CAP_NAMES] = { 0 };
	const BYTE *r = cap_army(slot);
	captain_t c;
	for (int i = 1; i <= CAP_ARMIES; i++)
		if (i != slot && cap_read(i, &c)) used[c.name] += cap_army(i)[0] == r[0] ? CAP_ARMIES + 1 : 1;
	unsigned h = 2166136261u;
	const unsigned seed[] = { r[0], r[0x14f], r[0x11], (unsigned)*(const short *)(r + 0x164), (unsigned)slot,
		(unsigned)*(const int *)0x00553240 };
	for (int i = 0; i < 6; i++) h = (h ^ seed[i]) * 16777619u;
	int best = -1;
	for (int k = 0; k < CAP_NAMES; k++) {
		int n = (int)((h >> 8) + 37u * k) & (CAP_NAMES - 1);   // (37 is odd: every name once)
		if (best < 0 || used[n] < used[best]) best = n;
		if (!used[best]) break;
	}
	return best;
}

/* ---- giving and keeping ---- */

static void cap_give(int slot)
{
	BYTE *r = cap_army(slot);
	captain_t c = { 0 };
	c.mark = 1;
	c.bg = cap_background(r);
	c.name = cap_new_name(slot);
	if (r[1]) {   // yours
		c.xp2 = g_capDebugXp > 31 ? 63 : g_capDebugXp > 0 ? 2 * g_capDebugXp : 0;
		for (int i = 0; i < 4; i++) c.trait[i] = g_capDebugTrait[i];
	}
	cap_encode(r + CAP_AT, &c);
	char name[40];
	cap_name(c.name, name, sizeof name);
	logf_("captain: army %d of lord %d is led by %s, %s", slot, (signed char)r[0], name, kCapBackground[c.bg]);
}

// Every army of a lord has a captain, a county's defenders none: after a load, a season, a new campaign and at a battle.
static void cap_sweep(void)
{
	captain_t c;
	if (!cap_gate()) return;
	for (int i = 1; i <= CAP_ARMIES; i++) {   // first those who must not have one, so their names are free
		BYTE *r = cap_army(i);
		if (cap_is_army(i) && !cap_eligible(i) && cap_decode(r + CAP_AT, &c)) memset(r + CAP_AT, 0, 7);
	}
	for (int i = 1; i <= CAP_ARMIES; i++)
		if (cap_eligible(i) && !cap_decode(cap_army(i) + CAP_AT, &c)) cap_give(i);
}

static void cap_on_new_army(int slot)   // raised, or the half split off (the captain stays with the first)
{
	if (!cap_gate() || !cap_eligible(slot)) return;
	memset(cap_army(slot) + CAP_AT, 0, 7);
	cap_give(slot);
}

static void cap_on_join(int a, int b, BYTE both[2][7])
{
	memset(both, 0, 2 * 7);
	if (!cap_gate()) return;
	if (cap_is_army(a)) memcpy(both[0], cap_army(a) + CAP_AT, 7);
	if (cap_is_army(b)) memcpy(both[1], cap_army(b) + CAP_AT, 7);
}
// The captain with more experience leads the joined army; on a tie the one whose army stays. The other is gone.
static void cap_on_joined(int a, int b, BYTE both[2][7])
{
	captain_t first, second;
	if (!cap_gate() || cap_is_army(b) || !cap_eligible(a)) return;   // (b still there: the join was refused)
	BOOL one = cap_decode(both[0], &first), two = cap_decode(both[1], &second);
	if (two && (!one || second.xp2 > first.xp2)) memcpy(cap_army(a) + CAP_AT, both[1], 7);
	captain_t c;
	if (!cap_read(a, &c)) { cap_give(a); return; }
	char name[40];
	cap_name(c.name, name, sizeof name);
	logf_("captain: %s leads the joined army %d", name, a);
}

static void cap_on_season(void) { cap_sweep(); }

/* ---- battles ---- */

static void cap_take_side(cap_side_t *s, int slot)
{
	memset(s, 0, sizeof *s);
	s->slot = slot;
	if (!cap_is_army(slot)) return;
	const BYTE *r = cap_army(slot);
	s->owner = r[0]; s->name = r[0x14f]; s->formed = *(const short *)(r + 0x164); s->human = r[1]; s->htype = r[0x195];
	for (int k = 0; k < 8; k++) s->men[k] = cap_kind_men(r, k);
}
static void cap_take_battle(void)
{
	memset(&g_capBattle, 0, sizeof g_capBattle);
	int att = *(const int *)0x00568210, def = *(const int *)0x00568218, county = *(const int *)0x0056822c;
	if (!cap_is_army(att) || !cap_is_army(def) || att == def) return;
	cap_take_side(&g_capBattle.side[0], att);
	cap_take_side(&g_capBattle.side[1], def);
	g_capBattle.cowner = county >= 0 && county <= 16 ? *(const BYTE *)(0x0053f9b5 + county * 0x300) : 0;
	g_capBattle.on = 1;
}
static BOOL cap_same_army(const cap_side_t *s)   // still the army the battle began with
{
	const BYTE *r = cap_army(s->slot);
	return cap_is_army(s->slot) && r[0] == s->owner && r[0x14f] == s->name && *(const short *)(r + 0x164) == s->formed;
}
static int cap_total(const int *men) { int n = 0; for (int k = 0; k < 8; k++) n += men[k]; return n; }
static int cap_strength(const cap_side_t *s)   // the game's own army score (FUN_004ab2aa)
{
	const int *weight = (const int *)0x004d4b98;
	int sum = 0;
	for (int k = 0; k < 7; k++) sum += s->men[k] * weight[k];
	if (s->men[7] && s->htype < 7) sum += weight[s->htype] * s->men[7];
	return sum < 1 ? 1 : sum + 20;
}

static void cap_on_battle(void)
{
	g_capQuestion = 0;
	g_capBattle.on = 0;
	if (!cap_gate()) return;
	cap_sweep();
	cap_take_battle();
}

// Auto-calc: from a yes box during a battle, "Retreat from field?" or "Surrender castle?" was answered (no experience).
static void cap_on_calc(unsigned long from)
{
	if (!cap_gate()) return;
	g_capBattle.calc = 1;
	if (from >= 0x0043be65 && from < 0x0043bee6 && (g_capQuestion == 11 || g_capQuestion == 12)) g_capBattle.quit = 1;
}

// A computer lord's captain who is owed a trait takes the first one this win earned (yours are offered later).
static void cap_take_trait(captain_t *c, int earned)
{
	int held = 0, have = 0;
	for (int i = 0; i < 4; i++) if (c->trait[i]) { held++; have |= 1 << c->trait[i]; }
	if (cap_level(c->xp2) / 2 - held <= 0) return;
	for (int t = 1; t <= CAP_TRAITS; t++) {
		if (!(earned & (1 << t)) || have & (1 << t)) continue;
		if ((t == CAP_BOLD && have & (1 << CAP_WARY)) || (t == CAP_WARY && have & (1 << CAP_BOLD))) continue;
		for (int i = 0; i < 4; i++) if (!c->trait[i]) { c->trait[i] = t; return; }
	}
}

// Before the game applies the result: the winner's captain gains experience by how strong the loser was.
static void cap_on_result(void)
{
	if (!cap_gate() || !g_capBattle.on) return;
	const cap_side_t *att = &g_capBattle.side[0], *def = &g_capBattle.side[1];
	int winner = *(const int *)0x0057c924, assault = *(const int *)0x0053e8fc, castle = *(const int *)0x0055401c;
	if (*(const int *)0x00568210 != att->slot || *(const int *)0x00568218 != def->slot) { g_capBattle.on = 0; return; }
	if (winner != att->slot && winner != def->slot) return;
	BOOL attacking = winner == att->slot;
	const cap_side_t *w = attacking ? att : def, *l = attacking ? def : att;
	g_capBattle.thrown = !g_capBattle.calc && assault && !attacking;
	captain_t c;
	if (!cap_same_army(w) || !cap_read(winner, &c)) return;
	if (w->human && g_capBattle.quit) return;
	static const int kCastle[5] = { 160, 200, 250, 320, 400 };   // the defender's, percent, by castle (auto-calc's)
	int sa = cap_strength(att), sd = cap_strength(def);
	if (assault) sd = kCastle[castle >= 0 && castle <= 4 ? castle : 4] * sd / 100;
	int mine = attacking ? sa : sd, enemy = attacking ? sd : sa;
	int gain = enemy > mine ? 4 : 2 * enemy >= mine ? 2 : 1;
	c.xp2 = c.xp2 + gain > 63 ? 63 : c.xp2 + gain;
	if (c.wins < 15) c.wins++;
	char name[40];
	cap_name(c.name, name, sizeof name);
	logf_("captain: %s won: experience +%d.%d, now %d.%d (level %d), %d battles won", name, gain / 2, gain % 2 * 5,
		c.xp2 / 2, c.xp2 % 2 * 5, cap_level(c.xp2), c.wins);
	if (!w->human) {
		int before = cap_total(w->men), after = 0, lmen = cap_total(l->men);
		for (int k = 0; k < 8; k++) after += cap_kind_men(cap_army(winner), k);
		int knights = l->men[6] + (l->htype == 6 ? l->men[7] : 0);
		int earned = 0;
		if (attacking && assault) earned |= 1 << CAP_CASTLE_TAKER;
		if (!attacking && assault) earned |= 1 << CAP_CASTELLAN;
		if (attacking && enemy > mine) earned |= 1 << CAP_BOLD;
		if (lmen > 0 && 5 * knights >= lmen) earned |= 1 << CAP_HORSE_BREAKER;
		if (4 * after <= before) earned |= 1 << CAP_STUBBORN;
		if (3 * after >= 2 * before) earned |= 1 << CAP_WARY;
		if (attacking && 2 * enemy >= mine && 4 * enemy < 3 * mine) earned |= 1 << CAP_AMBUSHER;
		if (attacking && g_capBattle.cowner != 0 && g_capBattle.cowner != w->owner) earned |= 1 << CAP_RAIDER;
		if (c.wins >= 6) earned |= 1 << CAP_OLD_CAMPAIGNER;
		cap_take_trait(&c, earned);
	}
	cap_encode(cap_army(winner) + CAP_AT, &c);
}

// After it: an assault of yours or theirs, fought and thrown back with over half the men lost, maims the captain.
static void cap_on_result_done(void)
{
	int thrown = g_capBattle.on && g_capBattle.thrown;
	g_capBattle.on = 0;
	if (!cap_gate() || !thrown) return;
	const cap_side_t *att = &g_capBattle.side[0];
	captain_t c;
	if (!cap_same_army(att) || !cap_read(att->slot, &c) || c.maimed) return;
	int now = 0;
	for (int k = 0; k < 8; k++) now += cap_kind_men(cap_army(att->slot), k);
	if (!now || 2 * now >= cap_total(att->men)) return;
	c.maimed = 1;
	cap_encode(cap_army(att->slot) + CAP_AT, &c);
	char name[40];
	cap_name(c.name, name, sizeof name);
	logf_("captain: %s is maimed", name);
}

// A save made during a battle goes straight back into it, so the armies are taken again (as the battle began).
static void cap_on_load(void)
{
	g_capQuestion = 0;
	g_capBattle.on = 0;
	if (!cap_gate()) return;
	cap_sweep();
	cap_take_battle();
}

static BOOL cap_read_settings(void)
{
	char list[64] = "";
	g_capDebugXp = GetPrivateProfileIntA("Debug", "CaptainXP", 0, g_iniPath);
	memset(g_capDebugTrait, 0, sizeof g_capDebugTrait);
	GetPrivateProfileStringA("Debug", "CaptainTraits", "", list, sizeof list, g_iniPath);
	int t[4] = { 0 }, n = sscanf(list, "%d , %d , %d , %d", &t[0], &t[1], &t[2], &t[3]);
	for (int i = 0; i < n && i < 4; i++) g_capDebugTrait[i] = t[i] >= 1 && t[i] <= CAP_TRAITS ? t[i] : 0;
	return GetPrivateProfileIntA("Game", "Captains", 0, g_iniPath) != 0;
}
