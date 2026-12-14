/* captains.h - army captains ([Game] Captains=1, off by default): every lord's army is led by a named captain with
 * experience, levels and traits. The traits and the background are titles: they change nothing in the game yet.
 * The player is asked (a box of the patch's) about a new army's background, a trait after a win, which captain leads
 * joined armies and which half of a split one. Whatever happens, the no-box answer is written first; the box changes it.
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
// (the captain and the army's name too: the battle screens show them, and the report after an army is gone)
typedef struct { int slot, owner, name, formed, human, men[8], htype, has, fallen, told; captain_t c; } cap_side_t;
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

// A byname from the first trait earned, shown with the name from then on (traits are never lost).
static const char *const kCapByname[CAP_TRAITS + 1] = { "", "the Stormer", "the Castellan", "the Bold",
	"the Horsebreaker", "the Stubborn", "the Wary", "the Fox", "the Raider", "the Old" };
static const char *cap_byname(const captain_t *c)   // "" = none
{
	return c->trait[0] >= 1 && c->trait[0] <= CAP_TRAITS ? kCapByname[c->trait[0]] : "";
}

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

// The name on two lines: the given name, then the byname or else the place.
static void cap_two_lines(const captain_t *c, char *first, char *second)   // each at least 40
{
	char who[40];
	cap_name(c->name, who, sizeof who);
	char *of = strstr(who, " of ");
	lstrcpynA(second, *cap_byname(c) ? cap_byname(c) : of ? of + 1 : "", 40);
	if (of) *of = 0;
	lstrcpynA(first, who, 40);
}
// Where one line is short of room: "Walter the Wary", else "Walter of Ashby".
static void cap_short_name(const captain_t *c, char *out, size_t size)
{
	char a[40], b[40];
	cap_two_lines(c, a, b);
	snprintf(out, size, *b ? "%s %s" : "%s", a, b);
}

/* ---- what the player is still to be asked ---- */

enum { CAP_ASK_BG = 1, CAP_ASK_TRAIT, CAP_ASK_JOIN, CAP_ASK_SPLIT, CAP_ASK_NOTE };
// An army as it was when the question came up: a slot is reused, and a captain can move.
typedef struct { int slot, owner, name, formed, captain; } cap_id_t;
typedef struct {
	int kind;
	cap_id_t a, b;        // the army; a split's other half
	int trait[2];         // the trait box's offer (the second 0: one only)
	BYTE cap[2][7];       // a join's two captains: the joined army's own before, and the other
	int face;             // a line's picture: the captain's background
	char line[3][96];     // a line's words
} cap_ask_t;
#define CAP_ASKS 16
static cap_ask_t g_capAsk[CAP_ASKS];
static int g_capAsks;
// The battle record's line about what the player chose (battle_record.h).
static void cap_record(const char *what, int slot, int value);

static void cap_reset_asks(void) { g_capAsks = 0; }
static void cap_push(const cap_ask_t *q) { if (g_capAsks < CAP_ASKS) g_capAsk[g_capAsks++] = *q; }
static void cap_push_first(const cap_ask_t *q)
{
	if (g_capAsks >= CAP_ASKS) g_capAsks--;
	memmove(g_capAsk + 1, g_capAsk, g_capAsks * sizeof *g_capAsk);
	g_capAsk[0] = *q;
	g_capAsks++;
}
static BOOL cap_pop(cap_ask_t *q)
{
	if (!g_capAsks) return FALSE;
	*q = g_capAsk[0];
	memmove(g_capAsk, g_capAsk + 1, --g_capAsks * sizeof *g_capAsk);
	return TRUE;
}
static void cap_identify(cap_id_t *id, int slot)
{
	captain_t c;
	const BYTE *r = cap_army(slot);
	memset(id, 0, sizeof *id);
	id->slot = slot;
	id->owner = r[0]; id->name = r[0x14f]; id->formed = *(const short *)(r + 0x164);
	id->captain = cap_read(slot, &c) ? c.name : -1;
}
static BOOL cap_still(const cap_id_t *id)   // the same army, led by the same captain
{
	cap_id_t now;
	if (!cap_is_army(id->slot)) return FALSE;
	cap_identify(&now, id->slot);
	return now.owner == id->owner && now.name == id->name && now.formed == id->formed && now.captain == id->captain;
}
static BOOL cap_mine(int slot)   // an army of the player's own
{
	const BYTE *r = cap_army(slot);
	return cap_is_army(slot) && r[1] && (signed char)r[0] == *(const int *)0x0057c8cc;
}

// The troop kinds a new captain may come from: each at least a fifth of the army, in the game's order (hired men last).
static int cap_backgrounds(const BYTE *r, int out[8])
{
	int total = 0, n = 0;
	for (int k = 0; k < 8; k++) total += cap_kind_men(r, k);
	for (int k = 0; k < 8; k++) if (total && 5 * cap_kind_men(r, k) >= total) out[n++] = k;
	if (!n) out[n++] = cap_background(r);
	return n;
}
static void cap_ask_background(int slot)   // nothing to ask with one kind only
{
	int kinds[8];
	cap_ask_t q = { CAP_ASK_BG };
	if (cap_backgrounds(cap_army(slot), kinds) < 2) return;
	cap_identify(&q.a, slot);
	cap_push(&q);
}

/* The answers. Each checks that the army is still the one asked about. */
static void cap_answer_background(const cap_ask_t *q, int bg)
{
	captain_t c;
	if (!cap_still(&q->a) || !cap_read(q->a.slot, &c)) return;
	c.bg = bg & 7;
	cap_encode(cap_army(q->a.slot) + CAP_AT, &c);
	cap_record("background", q->a.slot, c.bg);
	logf_("captain: army %d's captain is a %s", q->a.slot, kCapBackground[c.bg]);
}
static void cap_answer_trait(const cap_ask_t *q, int trait)   // 0: later
{
	captain_t c;
	if (!cap_still(&q->a) || !cap_read(q->a.slot, &c) || (trait != q->trait[0] && trait != q->trait[1])) return;
	for (int i = 0; trait && i < 4; i++)
		if (!c.trait[i]) {
			c.trait[i] = trait;
			cap_encode(cap_army(q->a.slot) + CAP_AT, &c);
			cap_record("trait", q->a.slot, trait);
			logf_("captain: army %d's captain takes %s", q->a.slot, kCapTraitName[trait]);
			break;
		}
}
static void cap_answer_join(const cap_ask_t *q, int which)   // 0 the joined army's own captain before it, 1 the other
{
	captain_t c;
	if (!cap_is_army(q->a.slot) || (signed char)cap_army(q->a.slot)[0] != q->a.owner || cap_army(q->a.slot)[0x14f] != q->a.name
		|| !cap_decode(q->cap[which & 1], &c)) return;
	memcpy(cap_army(q->a.slot) + CAP_AT, q->cap[which & 1], 7);
	cap_record("lead", q->a.slot, c.name);
	char name[40];
	cap_name(c.name, name, sizeof name);
	logf_("captain: %s leads army %d, as you chose", name, q->a.slot);
}
// which: 0 the half that stayed keeps the captain (as it is already), 1 the half that marched off. Then the other
// half's new captain is asked about.
static void cap_answer_split(const cap_ask_t *q, int which)
{
	int fresh = q->b.slot;
	if (!cap_still(&q->a) || !cap_still(&q->b)) return;
	if (which) {
		BYTE *a = cap_army(q->a.slot) + CAP_AT, *b = cap_army(q->b.slot) + CAP_AT, t[7];
		memcpy(t, a, 7); memcpy(a, b, 7); memcpy(b, t, 7);
		captain_t c;
		fresh = q->a.slot;
		if (cap_read(fresh, &c)) {
			c.bg = cap_background(cap_army(fresh));
			cap_encode(a, &c);
		}
		cap_record("swap", q->a.slot, q->b.slot);
		logf_("captain: army %d's captain goes with the other half (army %d)", q->a.slot, q->b.slot);
	}
	int kinds[8];
	cap_ask_t next = { CAP_ASK_BG };
	if (cap_backgrounds(cap_army(fresh), kinds) < 2) return;
	cap_identify(&next.a, fresh);
	cap_push_first(&next);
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
// Raised from your own raising screen (the call at 0x435c3f): its background is yours to pick.
static void cap_on_raise(int slot, unsigned long from)
{
	cap_on_new_army(slot);
	if (from == 0x00435c44 && cap_gate() && cap_mine(slot) && cap_eligible(slot)) cap_ask_background(slot);
}
// Your split (the call at 0x437d58): which half keeps the captain, then the other half's background.
static void cap_on_split(int old, int made, unsigned long from)
{
	cap_on_new_army(made);
	if (from != 0x00437d5d || !cap_gate() || !cap_mine(old) || !cap_mine(made) || !cap_eligible(made)) return;
	cap_ask_t q = { CAP_ASK_SPLIT };
	cap_identify(&q.a, old);
	cap_identify(&q.b, made);
	if (q.a.captain >= 0) cap_push(&q);
}
// An army of yours is about to be removed by the game (the callers' return addresses: hunger, the hired company gone,
// your disbanding). Other causes are silent, and so is a captain who never won.
static void cap_on_remove(int slot, unsigned long from, const char *army)
{
	captain_t c;
	if (!cap_gate() || !cap_mine(slot) || !cap_read(slot, &c) || !c.wins) return;
	cap_ask_t q = { CAP_ASK_NOTE };
	char name[40];
	cap_short_name(&c, name, sizeof name);
	q.face = c.bg;
	if (from == 0x004ad0db) {
		snprintf(q.line[0], 96, "%s have perished for want of food.", army);
		snprintf(q.line[1], 96, "%s is lost with them.", name);
	} else if (from == 0x004ad301) {
		snprintf(q.line[0], 96, "%s has no men left to lead,", name);
		snprintf(q.line[1], 96, "and is gone from your service.");
	} else if (from == 0x0043888d) {
		snprintf(q.line[0], 96, "%s are disbanded.", army);
		snprintf(q.line[1], 96, "%s goes home after %d %s won.", name, c.wins, c.wins == 1 ? "battle" : "battles");
	} else return;
	cap_push(&q);
}

static void cap_on_join(int a, int b, BYTE both[2][7])
{
	memset(both, 0, 2 * 7);
	if (!cap_gate()) return;
	if (cap_is_army(a)) memcpy(both[0], cap_army(a) + CAP_AT, 7);
	if (cap_is_army(b)) memcpy(both[1], cap_army(b) + CAP_AT, 7);
}
// The captain with more experience leads the joined army; on a tie the one whose army stays. The other is gone.
static void cap_on_joined(int a, int b, BYTE both[2][7], BOOL ask)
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
	// Yours, two captains, and something to choose between: two new ones of one background are as good as each other.
	if (!ask || !one || !two || !cap_mine(a)) return;
	BOOL fresh = !first.xp2 && !first.wins && !first.trait[0] && !second.xp2 && !second.wins && !second.trait[0];
	if (fresh && first.bg == second.bg) return;
	cap_ask_t q = { CAP_ASK_JOIN };
	cap_identify(&q.a, a);
	memcpy(q.cap, both, sizeof q.cap);
	cap_push(&q);
}

static void cap_on_season(void) { cap_sweep(); }

/* ---- battles ---- */

static const char *game_str(int table, int idx);
static const char *(*g_capString)(int, int) = game_str;   // (the game's words; the tests give their own)
// An army's name as the patch writes it: without the game's quotes and full stop. From its lord and its name's number,
// so it can still be written when the army is gone.
static void cap_army_name_of(int owner, int name, char *out, int size)
{
	char raw[64];
	lstrcpynA(raw, g_capString(owner + 0x5d, name), sizeof raw);
	char *a = raw, *e;
	while (*a && (strchr("\"'.", *a) || (BYTE)*a >= 0x80)) a++;
	e = a + lstrlenA(a);
	while (e > a && (strchr("\"'. ", e[-1]) || (BYTE)e[-1] >= 0x80)) e--;
	*e = 0;
	lstrcpynA(out, a, size);
}
static void cap_army_name(int slot, char *out, int size)
{
	cap_army_name_of((signed char)cap_army(slot)[0], cap_army(slot)[0x14f], out, size);
}

static void cap_take_side(cap_side_t *s, int slot)
{
	memset(s, 0, sizeof *s);
	s->slot = slot;
	if (!cap_is_army(slot)) return;
	const BYTE *r = cap_army(slot);
	s->owner = r[0]; s->name = r[0x14f]; s->formed = *(const short *)(r + 0x164); s->human = r[1]; s->htype = r[0x195];
	for (int k = 0; k < 8; k++) s->men[k] = cap_kind_men(r, k);
	s->has = cap_read(slot, &s->c);
}
// The army in slot is being removed by the battle's result: its side keeps what it was, and says it fell.
static void cap_on_fallen(int slot)
{
	captain_t c;
	for (int i = 0; i < 2; i++) {
		cap_side_t *s = &g_capBattle.side[i];
		if (s->slot != slot || !s->has) continue;
		if (cap_read(slot, &c)) s->c = c;
		s->fallen = 1;
		s->told = !(s->human && s->c.wins);   // (yours, with a battle won: owed a farewell)
	}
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

// The traits this win offers: up to two of those it earned, in order, if the captain is owed one. Bold and Wary shut
// each other out.
static int cap_offer(const captain_t *c, int earned, int out[2])
{
	int held = 0, have = 0, n = 0;
	out[0] = out[1] = 0;
	for (int i = 0; i < 4; i++) if (c->trait[i]) { held++; have |= 1 << c->trait[i]; }
	if (cap_level(c->xp2) / 2 - held <= 0) return 0;
	for (int t = 1; t <= CAP_TRAITS && n < 2; t++) {
		if (!(earned & (1 << t)) || have & (1 << t)) continue;
		if ((t == CAP_BOLD && have & (1 << CAP_WARY)) || (t == CAP_WARY && have & (1 << CAP_BOLD))) continue;
		out[n++] = t;
	}
	return n;
}
// A computer lord's captain takes the first one offered.
static void cap_take_trait(captain_t *c, int earned)
{
	int offer[2];
	if (!cap_offer(c, earned, offer)) return;
	for (int i = 0; i < 4; i++) if (!c->trait[i]) { c->trait[i] = offer[0]; return; }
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
	{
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
		if (!w->human) cap_take_trait(&c, earned);
		cap_encode(cap_army(winner) + CAP_AT, &c);
		g_capBattle.side[attacking ? 0 : 1].c = c;
		int offer[2];
		if (w->human && cap_mine(winner) && cap_offer(&c, earned, offer)) {
			cap_ask_t q = { CAP_ASK_TRAIT };
			cap_identify(&q.a, winner);
			q.trait[0] = offer[0]; q.trait[1] = offer[1];
			cap_push(&q);
		}
	}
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
	if (!cap_mine(att->slot)) return;
	cap_ask_t q = { CAP_ASK_NOTE };
	cap_short_name(&c, name, sizeof name);
	q.face = c.bg;
	snprintf(q.line[0], 96, "%s was carried from the walls", name);
	snprintf(q.line[1], 96, "sorely hurt.");
	cap_push(&q);
}

// A save made during a battle goes straight back into it, so the armies are taken again (as the battle began).
static void cap_on_load(void)
{
	g_capQuestion = 0;
	g_capBattle.on = 0;
	cap_reset_asks();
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
