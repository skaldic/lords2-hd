/* battle_record.h - the campaign's army events, hooked once for two listeners, and the first of them: the battle record
 * ([Debug] BattleRecord=1, off by default), raw facts about armies and battles in single player campaigns, added to
 * lords2hd-record.txt beside the game and never emptied; tools\captain_record.py reads it, applies the captain rules and
 * checks the captains the patch keeps against its own working. The second listener is captains.h ([Game] Captains),
 * included before this file. Our own code; included by lords2hd.c.
 *
 * The record only reads the game: it writes nothing into army records, saves or any other game variable. With both
 * switches off no hook here goes in. Custom battles and multiplayer games are skipped by both. No names: lords are
 * their numbers, and a loaded save's file name isn't written either.
 *
 * The battle's result (FUN_004ab383) and a load (FUN_004adfe6) are hooked already by other fixes (h_sf_battle_end,
 * h_save_read): those call ev_result_in/out and ev_load_in/out here.
 *
 * Format 1: one event a line, "event key=value ...", numbers in decimal, code addresses and the CRC in hex. Every line
 * but "start" has y= (year, 0x553edc) and s= (season, 0x57c934). An army is 22 numbers (REC_FIELDS), comma separated,
 * as its record in the game holds them at that moment ("-": no such slot), then its 7 captain bytes (+0x19d..+0x1a3)
 * as 14 hex digits. from= is the game's return address (which code called), in= the hooked event it happened inside. */

#define REC_FIELDS "slot,owner,human,kind,county,home,name,formed,levy,total,peasants,crossbows,maces,swords,pikes,archers,knights,htype,hmen,hcompany,held,besieging,captain"
#define REC_SLOTS 150                                  // army (unit) records 1..150 at 0x52f0b0, 0x1a4 bytes each
#define REC_UNIT(i) ((const BYTE *)0x0052f0b0 + (i) * 0x1a4)
#define REC_I(a) (*(const int *)(a))

static BOOL g_evOn;                 // the army events are hooked (a listener is on)
static BOOL g_recOn;                // the record's switch is on and every hook went in
static int g_recQuestion;           // the last of "Autocalc battle?" (9), "Surrender castle?" (11), "Retreat from field?" (12) opened
static int g_recInNew;              // inside the new campaign's set-up
static const char *g_recIn[8];      // the hooked events being run, innermost last
static int g_recDepth;
static char g_recBuf[32768];
static int g_recLen;
static int g_recFailed;             // the file couldn't be written (logged once)

static BOOL g_moreFigures;          // (More figures: declared with its code, below)
static DWORD crc_file(const char *path);

static void rec_flush(void)
{
	char path[MAX_PATH + 32];
	if (!g_recLen) return;
	snprintf(path, sizeof path, "%s\\lords2hd-record.txt", g_gameDir);
	FILE *f = fopen(path, "ab");
	BOOL ok = f && fwrite(g_recBuf, 1, g_recLen, f) == (size_t)g_recLen;
	if (f && fclose(f)) ok = FALSE;
	if (!ok && !g_recFailed) { g_recFailed = 1; logf_("battle record: %s can't be written", path); }
	g_recLen = 0;
}

static void rec_add(const char *fmt, ...)
{
	if (g_recLen > (int)sizeof g_recBuf - 1024) rec_flush();
	va_list ap;
	va_start(ap, fmt);
	int n = vsnprintf(g_recBuf + g_recLen, sizeof g_recBuf - g_recLen, fmt, ap);
	va_end(ap);
	if (n > 0) g_recLen += min(n, (int)sizeof g_recBuf - g_recLen - 1);
}

static BOOL rec_gate(void)   // a single player campaign (0x553030: multiplayer; 0x57a0f0: a custom battle)
{
	return g_recOn && !REC_I(0x00553030) && !REC_I(0x0057a0f0);
}
static const char *rec_parent(void) { return g_recDepth > 0 && g_recDepth <= 8 ? g_recIn[g_recDepth - 1] : "-"; }
static void rec_push(const char *what) { if (g_recDepth >= 0 && g_recDepth < 8) g_recIn[g_recDepth] = what; g_recDepth++; }
static void rec_pop(void) { if (g_recDepth > 0) g_recDepth--; }

static void rec_start_line(const char *event) { rec_add("%s y=%d s=%d", event, REC_I(0x00553edc), REC_I(0x0057c934)); }
static void rec_end_line(void) { rec_add("\n"); }

static BOOL rec_is_army(int slot) { return slot >= 1 && slot <= REC_SLOTS && REC_UNIT(slot)[0] && REC_UNIT(slot)[8] == 1; }

static void rec_army(const char *key, int slot)   // " key=<REC_FIELDS>"
{
	if (slot < 0 || slot > REC_SLOTS) { rec_add(" %s=-", key); return; }
	const BYTE *r = REC_UNIT(slot);
	const short *men = (const short *)(r + 0x16c);
	rec_add(" %s=%d,%d,%d,%d,%d,%d,%d,%d,%d,%d", key, slot, (signed char)r[0], r[1], r[8], r[0x10], r[0x11], r[0x14f],
		*(const short *)(r + 0x164), r[0x167], *(const int *)(r + 0x168));
	for (int k = 0; k < 7; k++) rec_add(",%d", men[k]);
	rec_add(",%d,%d,%d,%d,%d,", r[0x195], r[0x196], r[0x197], r[0x198], r[0x199]);
	for (int k = 0; k < 7; k++) rec_add("%02x", r[CAP_AT + k]);
}
// What the player chose for a captain (captains.h): the reader applies it to its own working. With the armies it
// touched, as they are now.
static void cap_record(const char *what, int slot, int value)
{
	if (!rec_gate()) return;
	char event[24];
	wsprintfA(event, "cap.%s", what);
	rec_start_line(event);
	rec_add(" slot=%d v=%d", slot, value);
	rec_army("a", slot);
	if (!strcmp(what, "swap")) rec_army("b", value);
	rec_end_line();
	rec_flush();
}

// Every living army, between "list.begin why=" and "list.end n=".
static void rec_list(const char *why)
{
	int n = 0;
	rec_start_line("list.begin");
	rec_add(" why=%s me=%d turn=%d", why, REC_I(0x0057c8cc), REC_I(0x00553240));
	rec_end_line();
	for (int i = 1; i <= REC_SLOTS; i++) {
		if (!rec_is_army(i)) continue;
		rec_start_line("army");
		rec_army("a", i);
		rec_end_line();
		n++;
	}
	rec_start_line("list.end");
	rec_add(" n=%d", n);
	rec_end_line();
}

// The game's campaign options as they are (19 ints from 0x53f23c, the difficulty, to 0x53f284: battles fought; the
// player's name is below them and is not read), the auto-calc strength weights (0x4d4b98, one per troop kind) and the
// patch's own switches that change rules.
static void rec_rules(void)
{
	rec_add(" opts=");
	for (int k = 0; k < 19; k++) rec_add(k ? ",%d" : "%d", REC_I(0x0053f23c + 4 * k));
	rec_add(" weights=");
	for (int k = 0; k < 7; k++) rec_add(k ? ",%d" : "%d", REC_I(0x004d4b98 + 4 * k));
	rec_add(" ai=%d armymax=%lu jen=%d morefigures=%d sieges=%d jengarrison=%d owngarrison=%d", g_aiLevelSet,
		(unsigned long)army_limit(), g_jenMods, g_moreFigures, g_lsiegeSet, g_jenGarrison, g_garOwn);
	rec_add(" captains=%d capxp=%d captraits=%d,%d,%d,%d", g_capOn, g_capDebugXp, g_capDebugTrait[0], g_capDebugTrait[1],
		g_capDebugTrait[2], g_capDebugTrait[3]);
}

static void rec_mark(const char *event)   // a campaign started or a save was loaded: who plays, the turn, the rules
{
	rec_start_line(event);
	rec_add(" me=%d turn=%d", REC_I(0x0057c8cc), REC_I(0x00553240));
	rec_rules();
	rec_end_line();
}

/* ---- the hooks: each runs the game's own function; the record reads around it, captains keep their 7 bytes ---- */

typedef int (__cdecl *rec_f0_t)(void);
typedef int (__cdecl *rec_f1_t)(int);
typedef int (__cdecl *rec_f2_t)(int, int);
typedef int (__cdecl *rec_f4_t)(int, int, int, int);
static rec_f0_t o_rec_battle, o_rec_calc, o_rec_season, o_rec_new;
static rec_f1_t o_rec_remove, o_rec_free;
static rec_f2_t o_rec_join;
static rec_f4_t o_rec_raise, o_rec_split;

#define REC_FROM ((unsigned long)(DWORD_PTR)__builtin_return_address(0))

// FUN_004a6a30: a battle begins (attacker 0x568210, defender 0x568218, county 0x56822c); every path into one calls it.
static int __cdecl h_rec_battle(void)
{
	unsigned long from = REC_FROM;
	int r = o_rec_battle();
	cap_on_battle();
	if (rec_gate()) {
		int county = REC_I(0x0056822c);
		g_recQuestion = 0;
		rec_start_line("battle.begin");
		rec_add(" from=%lx att=%d def=%d county=%d cowner=%d me=%d ret=%d view=%d both=%d", from, REC_I(0x00568210),
			REC_I(0x00568218), county, county >= 0 && county <= 16 ? *(const BYTE *)(0x0053f9b5 + county * 0x300) : -1,
			REC_I(0x0057c8cc), r, REC_I(0x005533d0), REC_I(0x004ee89c));
		rec_rules();
		rec_end_line();
		rec_list("battle");
		rec_flush();
	}
	return r;
}

// FUN_004aad07: auto-calc. q: the last question opened since the battle began; chose: the retreat (1) or surrender (2)
// answered yes (0x5653f4, cleared when a fought battle is set up: older otherwise).
static int __cdecl h_rec_calc(void)
{
	unsigned long from = REC_FROM;
	int att = REC_I(0x00568210), def = REC_I(0x00568218);
	cap_on_calc(from);
	if (rec_gate()) {
		rec_start_line("calc.in");
		rec_add(" from=%lx att=%d def=%d county=%d assault=%d castle=%d q=%d chose=%d", from, att, def, REC_I(0x0056822c),
			REC_I(0x0053e8fc), REC_I(0x0055401c), g_recQuestion, REC_I(0x005653f4));
		rec_army("a", att);
		rec_army("d", def);
		rec_end_line();
		rec_flush();
	}
	int r = o_rec_calc();
	if (rec_gate()) {
		rec_start_line("calc.out");
		rec_army("a", att);
		rec_army("d", def);
		rec_end_line();
		rec_flush();
	}
	return r;
}

// FUN_004ab383: the result is applied (winner 0x57c924, assault 0x53e8fc, castle 0x55401c, retreat 0x56d5c8). Called by
// h_sf_battle_end, before and after the game's own.
static int g_evAtt, g_evDef;   // the battle's armies, as the result found them
static void ev_result_in(unsigned long from, int fought)
{
	if (!g_evOn) return;
	int att = g_evAtt = REC_I(0x00568210), def = g_evDef = REC_I(0x00568218), county = REC_I(0x0056822c);
	if (rec_gate()) {
		rec_start_line("result.in");
		rec_add(" from=%lx flag=%d att=%d def=%d county=%d cowner=%d winner=%d assault=%d castle=%d retreat=%d", from, fought,
			att, def, county, county >= 0 && county <= 16 ? *(const BYTE *)(0x0053f9b5 + county * 0x300) : -1,
			REC_I(0x0057c924), REC_I(0x0053e8fc), REC_I(0x0055401c), REC_I(0x0056d5c8));
		rec_army("a", att);
		rec_army("d", def);
		rec_end_line();
		rec_flush();
	}
	cap_on_result();   // (before the game's own: the men still as the battle left them)
	rec_push("result");
}
static void ev_result_out(void)
{
	if (!g_evOn) return;
	rec_pop();
	cap_on_result_done();
	if (rec_gate()) {
		rec_start_line("result.out");
		rec_army("a", g_evAtt);
		rec_army("d", g_evDef);
		rec_end_line();
		rec_flush();
	}
}

static void rec_taken(BYTE *taken) { for (int i = 1; i <= REC_SLOTS; i++) taken[i] = REC_UNIT(i)[0] != 0; }
static int rec_new_army(const BYTE *taken)   // the army in a slot that was free before; 0 = none
{
	for (int i = 1; i <= REC_SLOTS; i++) if (!taken[i] && rec_is_army(i)) return i;
	return 0;
}

// FUN_004a9a9a: an army is raised (returns 1; the game's number of it is in 0x52afe0).
static int __cdecl h_rec_raise(int lord, int county, int hired, int cost)
{
	unsigned long from = REC_FROM;
	BYTE taken[REC_SLOTS + 1];
	rec_taken(taken);
	rec_push("raise");
	int r = o_rec_raise(lord, county, hired, cost);
	rec_pop();
	if (r) cap_on_raise(rec_new_army(taken), from);
	if (r && rec_gate()) {
		int slot = rec_new_army(taken);
		rec_start_line("raise");
		rec_add(" from=%lx in=%s lord=%d slot=%d game=%d", from, rec_parent(), lord, slot, REC_I(0x0052afe0));
		rec_army("a", slot ? slot : -1);
		rec_end_line();
		rec_flush();
	}
	return r;
}

// FUN_00437fd7: an army is split (a new army, if the game made one).
static int __cdecl h_rec_split(int lord, int slot, int a3, int a4)
{
	unsigned long from = REC_FROM;
	BYTE taken[REC_SLOTS + 1];
	rec_taken(taken);
	if (rec_gate()) {
		rec_start_line("split.in");
		rec_add(" from=%lx slot=%d", from, slot);
		rec_army("a", slot);
		rec_end_line();
		rec_flush();
	}
	rec_push("split");
	int r = o_rec_split(lord, slot, a3, a4);
	rec_pop();
	cap_on_split(slot, rec_new_army(taken), from);   // (the half split off; the captain stays with the first)
	if (rec_gate()) {
		int made = rec_new_army(taken);
		rec_start_line("split.out");
		rec_add(" ok=%d", made != 0);
		rec_army("a", slot);
		rec_army("b", made ? made : -1);
		rec_end_line();
		rec_flush();
	}
	return r;
}

// FUN_004aa181: army b is joined to army a (which removes it), or the join is refused (b stays).
static int __cdecl h_rec_join(int a, int b)
{
	unsigned long from = REC_FROM;
	if (rec_gate()) {
		rec_start_line("join.in");
		rec_add(" from=%lx in=%s", from, rec_parent());
		rec_army("a", a);
		rec_army("b", b);
		rec_end_line();
		rec_flush();
	}
	BYTE both[2][7];
	BOOL inSeason = !strcmp(rec_parent(), "season");   // (the game's own joining: no box)
	cap_on_join(a, b, both);
	rec_push("join");
	int r = o_rec_join(a, b);
	rec_pop();
	cap_on_joined(a, b, both, !inSeason);
	if (rec_gate()) {
		rec_start_line("join.out");
		rec_add(" ok=%d", !rec_is_army(b));
		rec_army("a", a);
		rec_army("b", b);
		rec_end_line();
		rec_flush();
	}
	return r;
}

// FUN_004aa039: an army is removed (before it is: its record is cleared inside).
static int __cdecl h_rec_remove(int slot)
{
	unsigned long from = REC_FROM;
	if (rec_gate()) {
		rec_start_line("remove");
		rec_add(" from=%lx in=%s", from, rec_parent());
		rec_army("a", slot);
		rec_end_line();
		rec_flush();
	}
	if (cap_gate() && cap_is_army(slot)) {
		char army[48];
		cap_army_name(slot, army, sizeof army);
		if (!strcmp(rec_parent(), "result")) cap_on_fallen(slot);
		else cap_on_remove(slot, from, army);
	}
	rec_push("remove");
	int r = o_rec_remove(slot);
	rec_pop();
	return r;
}

// FUN_0046f0a9: a unit record is freed (armies, and the game's other units: kind 1 is an army).
static int __cdecl h_rec_free(int slot)
{
	unsigned long from = REC_FROM;
	if (rec_gate() && slot >= 0 && slot <= REC_SLOTS) {
		rec_start_line("free");
		rec_add(" from=%lx in=%s slot=%d kind=%d owner=%d", from, rec_parent(), slot, REC_UNIT(slot)[8],
			(signed char)REC_UNIT(slot)[0]);
		if (REC_UNIT(slot)[8] == 1) rec_army("a", slot);
		rec_end_line();
		rec_flush();
	}
	return o_rec_free(slot);
}

// FUN_00448440: the season moves on.
static int __cdecl h_rec_season(void)
{
	rec_push("season");
	int r = o_rec_season();
	rec_pop();
	cap_on_season();
	if (!g_recInNew && rec_gate()) {
		rec_list("season");
		rec_flush();
	}
	return r;
}

// FUN_004adfe6: a save is loaded (0 = it was). The game's mode flags are read after: the save holds the custom one.
// Called by h_save_read, before and after the game's own.
static void ev_load_in(void) { if (g_evOn) rec_push("load"); }
static void ev_load_out(int r)
{
	if (!g_evOn) return;
	rec_pop();
	if (!r) cap_on_load();
	if (!r && rec_gate()) {
		g_recQuestion = 0;
		rec_mark("load");
		rec_list("load");
		rec_flush();
	}
}

// FUN_00497ced: a new campaign is set up (its starting armies are raised and the first season begins inside).
static int __cdecl h_rec_new(void)
{
	cap_reset_asks();
	if (rec_gate()) {
		rec_start_line("new.begin");
		rec_end_line();
		rec_flush();
	}
	g_recInNew++;
	rec_push("new");
	int r = o_rec_new();
	rec_pop();
	g_recInNew--;
	cap_on_season();
	if (rec_gate()) {
		g_recQuestion = 0;
		rec_mark("new.end");
		rec_list("new");
		rec_flush();
	}
	return r;
}

// The sites of the army events hooked, once: every one checked first, then hooked. FALSE: not in, one of them
// unexpected or one of the two hooks made elsewhere missing (they stay inert while neither listener is on).
static BOOL ev_hook(void)
{
	if (g_evOn) return TRUE;
	static const BYTE kSaved[] = { 0x55, 0x8B, 0xEC, 0x53, 0x56, 0x57 };   // push ebp; mov ebp,esp; push ebx/esi/edi
	static const BYTE kSub04[] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x04 };   // push ebp; mov ebp,esp; sub esp,4
	static const BYTE kSub08[] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x08 };
	static const BYTE kSub0c[] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x0C };
	static const BYTE kSub10[] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x10 };
	static const BYTE kSub18[] = { 0x55, 0x8B, 0xEC, 0x83, 0xEC, 0x18 };
	const struct { DWORD at; const BYTE *code; void *hook, *orig; } site[] = {
		{ 0x004a6a30, kSaved, h_rec_battle, &o_rec_battle },
		{ 0x004aad07, kSub18, h_rec_calc, &o_rec_calc },
		{ 0x004a9a9a, kSub04, h_rec_raise, &o_rec_raise },
		{ 0x00437fd7, kSub08, h_rec_split, &o_rec_split },
		{ 0x004aa181, kSub10, h_rec_join, &o_rec_join },
		{ 0x004aa039, kSub0c, h_rec_remove, &o_rec_remove },
		{ 0x0046f0a9, kSaved, h_rec_free, &o_rec_free },
		{ 0x00448440, kSaved, h_rec_season, &o_rec_season },
		{ 0x00497ced, kSaved, h_rec_new, &o_rec_new },
	};
	const int n = sizeof site / sizeof *site;
	if (!o_sf_battle_end || !o_save_read) {
		logf_("army events off: the battle's result or the load isn't hooked");
		return FALSE;
	}
	// (the joining may have the mercenary fix's hook, h_combine, on it: ours then goes behind that one)
	BOOL behind = o_combine && *(const BYTE *)0x004aa181 == 0xE9;
	for (int i = 0; i < n; i++)
		if (!(behind && site[i].at == 0x004aa181) && memcmp((const void *)(DWORD_PTR)site[i].at, site[i].code, 6)) {
			logf_("army events off: unexpected code at %08lx", site[i].at);
			return FALSE;
		}
	for (int i = 0; i < n; i++)
		if (behind && site[i].at == 0x004aa181) o_rec_join = o_combine, o_combine = h_rec_join;
		else if (!hook_code((BYTE *)(DWORD_PTR)site[i].at, site[i].code, 6, site[i].hook, site[i].orig)) {
			logf_("army events off: no hook at %08lx", site[i].at);
			return FALSE;
		}
	g_evOn = TRUE;
	return TRUE;
}

// [Debug] BattleRecord=1 or [Game] Captains=1 at the start: the sites hooked; both off, none of them. (F10 can turn
// captains on later: cap_switch, which hooks them then.)
static void rec_install(void)
{
	g_evOn = g_recOn = g_capOn = FALSE;
	BOOL record = GetPrivateProfileIntA("Debug", "BattleRecord", 0, g_iniPath) != 0;
	BOOL captains = cap_read_settings();
	if (!record && !captains) return;
	if (!ev_hook()) return;
	g_recOn = record;
	g_capOn = captains;
	if (captains) logf_("captains on (single player campaigns only)");
	if (!record) return;
	char me[MAX_PATH] = "";
	HMODULE self = NULL;
	if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
		(LPCSTR)(DWORD_PTR)rec_install, &self)) GetModuleFileNameA(self, me, sizeof me);
	char built[32];
	snprintf(built, sizeof built, "%s_%s", __DATE__, __TIME__);
	for (char *c = built; *c; c++) if (*c == ' ') *c = '_';
	rec_add("start fmt=2 built=%s crc=%08lx\n", built, (unsigned long)crc_file(me));
	rec_flush();
	logf_("battle record on: lords2hd-record.txt");
}
