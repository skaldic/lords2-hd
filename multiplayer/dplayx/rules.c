/* rules.c - the host decides which game fixes a multiplayer game runs (Lords2 HD, 2026-11-27). Included by dplayx.c.
 * Our own code. ASCII only.
 *
 * The HD ddraw.dll has game fixes that change what happens in the game (the food ration fix, the wheat fix, ...).
 * Every PC works out every county itself and the PCs must agree, so a fix may run in a multiplayer game only when
 * every player runs it. ddraw tells this DLL (LF_NetRulesSet) who it is (an id: its version and build) and, as a bit
 * mask, which fixes it can run (their code went in) and which it wants (its settings; only the host's count). The
 * host works out the game's rules and sends them to every joiner that said who it is; ddraw reads them back
 * (LF_NetRulesGet) and runs exactly those fixes.
 *
 *   rules = host's want & host's can & every joiner's can, when every player in the session has the host's id;
 *           0 (the original game) when any player has another id or never said: an older dplayx or Windows DirectPlay
 *           (it sends no T_CAPS), or another HD ddraw build (another id). Such a PC runs whatever its own ddraw does
 *           with no rules (an older HD ddraw: its fixes off in multiplayer; this one: LF_NetRulesGet says 0, so off),
 *           which is the original game, so the others must play it too.
 *
 * Wire, compatible both ways with a dplayx that has none of this (no PROTO change):
 *   T_INFO   host -> joiner at the join: 92 bytes as before, then "L2RU" + u32 RU_VER (8 bytes). An older joiner reads
 *            only the 92; a joiner that sees the marker knows the host listens for T_CAPS.
 *   T_CAPS   joiner -> host, right after that INFO (before its CREATEPL): id[RU_ID], u32 can, lobby.c's part ("L2LV",
 *            version[16], features: RU_CAPS_LV bytes), u32 mods. Only to a host that sent the marker, and only when
 *            ddraw said who it is. mods: the hash of the files its mods\ folder serves (LF_NetModsSet; 0 when the
 *            frame has no "L2LV" part or stops before it: an older dplayx). Then (2026-12-21) u32 exe: the CRC-32 of
 *            the joiner's Lords2.exe file, the number session.txt shows (an older host reads only up to mods).
 *   T_RULES  host -> each joiner that sent T_CAPS: u32 rules, u32 locked, u32 why (RU_WHY_*: why the rules are 0; an
 *            older joiner reads the first 8), then (2026-12-23, when the host's ddraw gave settings) u32 n and n bytes:
 *            the host's settings (LF_NetCfgSet; opaque here). Sent whenever the rules change before the
 *            game starts (a player made, a player gone, the host's settings) - each one before any game message that
 *            follows it on that conn, so a joiner always has the rules the host has when the game's start message
 *            comes. An older dplayx ignores the frame type.
 * The game sends its start message (type 0x04, 12 bytes) just BEFORE it locks the session (FUN_004329ec, then
 * FUN_004b7514 -> SetSessionDesc). The host freezes the rules as that message goes out and sends them once more with
 * locked = 1 ahead of it; a joiner keeps them from then on. After that they never change (a player leaving, a host
 * hand-over, a resync rollback): every PC keeps what it had. The lock freezes them too, should the start message not
 * have been seen. A new session (Open, Close) starts over with no rules.
 *
 * Mods (2026-12-05): a player whose mods' hash differs from the host's counts as another patch: the original rules for
 * everyone, and ddraw loads no mod files in that game (its RU_MODS bit is then 0). The host logs which conn, and why
 * (RU_WHY_MODS) goes to every joiner with the rules, so each PC can say why (LF_NetRulesWhy).
 *
 * Lords2.exe (2026-12-21): exepatch.c knows the 5 Jun 1997 exe by its header (date stamp and image size), so a
 * byte-patched copy (a 2023 mod pack's, say) passes it, gets our fixes and plays - and every county it works out can
 * come out other than on the host: AllYourBases' games went out of sync on turn 1 and the repair could not hold. Each
 * joiner now sends the CRC-32 of its Lords2.exe file; the host compares it with its own and marks a joiner whose file
 * differs in the roster (lobby.c LV_EXEDIFF), so both lobbies say so and the start banner warns. The rules stay as
 * they are: a warning, not a refusal (a copy that differs only where nothing is worked out would still play).
 *
 * The host's settings (2026-12-23): some rules need numbers too (the mods of the F11 panel). The host's ddraw gives them
 * as bytes (LF_NetCfgSet); they go in the same frame as the rules, so the two always belong together, and freeze with
 * them. Every PC, the host too, plays what LF_NetCfgGet says, never its own copy. They must be in the game before it
 * reads the start message that follows them on the conn: ddraw's callback (LF_NetCfgHook) runs on the game thread, from
 * Receive before the next message is handed over, and on the host as its start message has gone out. */
#define RU_VER 1
#define RU_CFG_MAX 256
#define RU_INFO 100   /* T_INFO bytes with the marker */
#define RU_WHY_OTHER 1   /* a player with another id, or none (another patch, an older dplayx, Windows DirectPlay) */
#define RU_WHY_MODS 2    /* a player with other mods */
#define RU_CAPS_LV 24    /* lobby.c's part of T_CAPS after id and can: "L2LV", version[16], features (lv_caps_tail) */
#define RU_CAPS_MODS (RU_ID + 4 + RU_CAPS_LV)   /* where T_CAPS has our mods' hash */

static char ru_id[RU_ID];       /* ours, from ddraw (zero-padded) */
static DWORD ru_can, ru_want, ru_mods;   /* ru_mods: our mods' hash (LF_NetModsSet), 0 none */
static int ru_set;              /* ddraw said who it is */
static volatile LONG ru_rules, ru_have, ru_why;   /* this session's rules; 1 once they are known (host: open; joiner: a T_RULES) */
static int ru_host_aware;       /* joiner: the host sent the marker */
static int ru_frozen;           /* the session locked: the rules stay as they are */
static BYTE ru_cfg[RU_CFG_MAX], ru_gcfg[RU_CFG_MAX];   /* our own settings (LF_NetCfgSet); this session's, the host's */
static DWORD ru_cfgn, ru_gcfgn;
static volatile LONG ru_gen;    /* bumped as the session's rules or settings change */
static LONG ru_seen;            /* game thread: the one the callback has been told of */
static void (WINAPI *ru_hook)(void);

/* cs held: the session's settings are these now */
static void ru_cfg_take(const BYTE *p, DWORD n)
{
    if (n == ru_gcfgn && !memcmp(p, ru_gcfg, n)) return;
    memcpy(ru_gcfg, p, n); ru_gcfgn = n;
    InterlockedIncrement(&ru_gen);
}
/* host, cs held: the rules and the settings to every joiner that said who it is */
static void ru_send(DWORD locked)
{
    BYTE f[16 + RU_CFG_MAX];
    DWORD n = 12;
    int i;
    *(DWORD *)f = (DWORD)ru_rules; *(DWORD *)(f + 4) = locked; *(DWORD *)(f + 8) = (DWORD)ru_why;
    if (ru_gcfgn) { *(DWORD *)(f + 12) = ru_gcfgn; memcpy(f + 16, ru_gcfg, ru_gcfgn); n = 16 + ru_gcfgn; }
    for (i = 0; i < MAXCONN; i++) if (G.conns[i].used && G.conns[i].ru_has) osend(G.conns[i].o, T_RULES, f, n);
}
/* game thread, cs not held: ddraw puts the session's settings in, if they changed since it last did */
static void ru_notify(void)
{
    LONG g = ru_gen;
    if (g == ru_seen) return;
    ru_seen = g;
    if (ru_hook) ru_hook();
}

/* The CRC-32 of this process's exe file (ddraw's crc_file: the same number session.txt shows), read once; 0 when it
 * can't be read (then nothing is compared). */
static DWORD ru_exe(void)
{
    static DWORD crc;
    static int done;
    char path[MAX_PATH];
    BYTE buf[16384];
    DWORD n, c = 0xffffffffu, k;
    HANDLE h;
    if (done) return crc;
    done = 1;
    if (!GetModuleFileNameA(NULL, path, sizeof path)) return 0;
    h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return 0;
    while (ReadFile(h, buf, sizeof buf, &n, NULL) && n)
        for (k = 0; k < n; k++) {
            int b;
            c ^= buf[k];
            for (b = 0; b < 8; b++) c = c & 1 ? c >> 1 ^ 0xEDB88320u : c >> 1;
        }
    CloseHandle(h);
    crc = ~c;
    logf_("rules: our Lords2.exe crc %08lx", (unsigned long)crc);
    return crc;
}

static void ru_reset(void)   /* cs held: a new session */
{
    InterlockedExchange(&ru_rules, 0);
    InterlockedExchange(&ru_have, 0);
    InterlockedExchange(&ru_why, 0);
    ru_host_aware = 0;
    ru_frozen = 0;
    ru_gcfgn = 0;
    InterlockedIncrement(&ru_gen);
}

/* host, cs held: the rules from everyone in the session now, sent to every joiner that said who it is */
static void ru_recompute(const char *why)
{
    DWORD v, w = 0;
    int i, who = 0, other = 0, mods = 0;
    if (!G.open || !G.host || G.ghost || ru_frozen || G.locked) return;
    v = ru_set ? ru_want & ru_can : 0;
    for (i = 0; i < MAXCONN; i++) if (G.conns[i].used && G.conns[i].haveplayer) {
        who++;
        if (!G.conns[i].ru_has || memcmp(G.conns[i].ru_id, ru_id, RU_ID)) other++;
        else if (G.conns[i].ru_mods != ru_mods) mods++;   /* the same patch, other mods: the same fallback */
        else v &= G.conns[i].ru_can;
    }
    if (other) w |= RU_WHY_OTHER;
    if (mods) w |= RU_WHY_MODS;
    if (w) v = 0;
    if ((DWORD)ru_rules != v || !ru_have || (DWORD)ru_why != w)
        SLOG("rules: %08lx (%s; %d joiner%s, %d without this patch, %d with other mods)", (unsigned long)v, why, who, who == 1 ? "" : "s", other, mods);
    if ((DWORD)ru_rules != v || !ru_have) InterlockedIncrement(&ru_gen);
    InterlockedExchange(&ru_rules, (LONG)v);
    InterlockedExchange(&ru_why, (LONG)w);
    InterlockedExchange(&ru_have, 1);
    ru_cfg_take(ru_cfg, ru_cfgn);
    ru_send(0);
    lv_roster_send();   /* lobby.c: who is in, with what, to the joiners that show it */
}

/* host: this joiner said its Lords2.exe, and it is not the host's file */
static int ru_exe_differs(const Conn *c)
{
    return c->ru_has && c->ru_exe && ru_exe() && c->ru_exe != ru_exe();
}

/* host, cs held: the joiner's T_CAPS */
static void ru_on_caps(int ci, const BYTE *f, DWORD n)
{
    char id[RU_ID + 1];
    if (n < RU_ID + 4 || G.conns[ci].haveplayer || G.locked || ru_frozen) return;   /* only before its player: the rules are settled by the start */
    memcpy(G.conns[ci].ru_id, f, RU_ID);
    G.conns[ci].ru_can = *(const DWORD *)(f + RU_ID);
    G.conns[ci].ru_mods = n >= RU_CAPS_MODS + 4 && !memcmp(f + RU_ID + 4, "L2LV", 4) ? *(const DWORD *)(f + RU_CAPS_MODS) : 0;
    G.conns[ci].ru_exe = n >= RU_CAPS_MODS + 8 && !memcmp(f + RU_ID + 4, "L2LV", 4) ? *(const DWORD *)(f + RU_CAPS_MODS + 4) : 0;
    G.conns[ci].ru_has = 1;
    memcpy(id, f, RU_ID); id[RU_ID] = 0;
    SLOG("rules: conn %d is '%s', can %08lx, mods %08lx, exe %08lx%s", ci, id, (unsigned long)G.conns[ci].ru_can, (unsigned long)G.conns[ci].ru_mods,
         (unsigned long)G.conns[ci].ru_exe,
         memcmp(f, ru_id, RU_ID) ? " - not this patch: the original rules" :
         G.conns[ci].ru_mods != ru_mods ? " - other mods than the host's: the original rules, no mods" : "");
    if (ru_exe_differs(&G.conns[ci])) SLOG("rules: conn %d's Lords2.exe (crc %08lx) is not the host's (%08lx): the game will go out of sync - both lobbies warn",
         ci, (unsigned long)G.conns[ci].ru_exe, (unsigned long)ru_exe());
    lv_on_caps(ci, f, n);   /* lobby.c: its version, after id and can */
}

/* host, cs held: the game starts (its start message, or the lock if that never came): the rules stay as they are, and
 * every joiner that said who it is gets them once more with locked = 1, before the start message on its conn, so it
 * keeps them too (a host hand-over or a late frame can't change them afterwards). */
static void ru_lock(const char *why)
{
    if (!G.open || !G.host || G.ghost || ru_frozen) return;
    ru_frozen = 1;
    InterlockedIncrement(&ru_gen);
    SLOG("rules: %08lx for this game (%s)%s", (unsigned long)ru_rules, why, ru_why & RU_WHY_MODS ? " - a player has other mods" : "");
    ru_send(1);
    lv_roster_send();   /* lobby.c: frozen */
}

/* host, cs held, before the game's message is queued: the game's start message freezes the rules. It is message type
 * 0x04, 12 bytes, to everyone: FUN_004329ec sends it (FUN_0043eda0(4, 0), the game's only sender of type 4) just
 * before it locks the session; the lobby's own messages are other types (0x09, 0x0e, 0x54). From the freeze on the
 * host takes no new player (conn_thread), so every player in the game has the rules. */
static void ru_on_send(DPID to, const BYTE *buf, DWORD size)
{
    if (to == 0 && size == 12 && buf[0] == 0x04 && !G.locked) ru_lock("the game starts");
}

/* host: T_INFO for a joiner, with the marker */
static void ru_info(BYTE *info)
{
    memcpy(info + 92, "L2RU", 4);
    *(DWORD *)(info + 96) = RU_VER;
}

/* joiner, cs held, the host's INFO in hand and G.jout set: tell a host that listens who we are */
static void ru_join(const BYTE *info, DWORD n)
{
    BYTE b[RU_ID + 4 + 32 + 8];   /* + lobby.c's version part, then our mods and exe (an older host reads id and can) */
    int k;
    ru_host_aware = n >= RU_INFO && !memcmp(info + 92, "L2RU", 4) && *(const DWORD *)(info + 96) == RU_VER;
    if (!ru_host_aware || !ru_set) {
        SLOG("rules: %s - the original rules", !ru_host_aware ? "the host does not decide them (an older dplayx)" : "no HD ddraw here");
        return;
    }
    memcpy(b, ru_id, RU_ID);
    *(DWORD *)(b + RU_ID) = ru_can;
    k = lv_caps_tail(b + RU_ID + 4);   /* RU_CAPS_LV bytes */
    *(DWORD *)(b + RU_ID + 4 + k) = ru_mods;
    *(DWORD *)(b + RU_ID + 4 + k + 4) = ru_exe();
    jsend(T_CAPS, b, RU_ID + 4 + k + 8);
}

/* joiner, cs held: the host's T_RULES */
static void ru_on_rules(const BYTE *f, DWORD n)
{
    DWORD v, locked, w;
    if (n < 8 || !ru_host_aware || ru_frozen) return;
    v = *(const DWORD *)f; locked = *(const DWORD *)(f + 4);
    w = n >= 12 ? *(const DWORD *)(f + 8) : 0;   /* (an older host sends no why) */
    if ((DWORD)ru_rules != v || !ru_have || locked || (DWORD)ru_why != w)
        SLOG("rules: %08lx from the host%s%s", (unsigned long)v, locked ? " for this game" : "",
             w & RU_WHY_MODS ? " - a player has other mods" : w & RU_WHY_OTHER ? " - a player without this same patch" : "");
    if ((DWORD)ru_rules != v || !ru_have || locked) InterlockedIncrement(&ru_gen);
    InterlockedExchange(&ru_why, (LONG)w);
    InterlockedExchange(&ru_rules, (LONG)v);
    InterlockedExchange(&ru_have, 1);
    if (n >= 16 && *(const DWORD *)(f + 12) <= RU_CFG_MAX && n == 16 + *(const DWORD *)(f + 12)) ru_cfg_take(f + 16, n - 16);
    else ru_cfg_take(f, 0);   /* none, or not a frame we know: no settings (ddraw then plays the original ones) */
    if (locked) ru_frozen = 1;
}

/* ddraw: who we are, what we can run, what we want (the host's want decides). Before a session and whenever it changes;
 * the host works the rules out again until the game starts. */
__declspec(dllexport) void WINAPI LF_NetRulesSet(const char *id, DWORD can, DWORD want)
{
    EnterCriticalSection(&cs);
    memset(ru_id, 0, sizeof ru_id);
    if (id) lstrcpynA(ru_id, id, sizeof ru_id);
    ru_can = can; ru_want = want; ru_set = id != NULL;
    if (G.open && G.host) ru_recompute("the host's settings");
    LeaveCriticalSection(&cs);
}

/* ddraw: this session's rules. 1 = known (*rules is the mask), 0 = not (no session, or no rules from the host yet:
 * play the original rules). No lock: two words written in order. */
__declspec(dllexport) int WINAPI LF_NetRulesGet(DWORD *rules)
{
    if (!ru_have || !G.open) { if (rules) *rules = 0; return 0; }
    if (rules) *rules = (DWORD)ru_rules;
    return 1;
}

/* ddraw: this player's settings for the rules that need numbers (only a host's count). Before LF_NetRulesSet; the same
 * bytes again change nothing, and after the game's start they change nothing in it. */
__declspec(dllexport) void WINAPI LF_NetCfgSet(const void *p, DWORD n)
{
    if (n > RU_CFG_MAX || (n && !p)) return;
    EnterCriticalSection(&cs);
    if (n != ru_cfgn || memcmp(p, ru_cfg, n)) {
        if (n) memcpy(ru_cfg, p, n);
        ru_cfgn = n;
        if (G.open && G.host) ru_recompute("the host's settings");
    }
    LeaveCriticalSection(&cs);
}

/* ddraw: this session's settings, the host's. Their size (copied when they fit in cap), 0 = none. */
__declspec(dllexport) DWORD WINAPI LF_NetCfgGet(void *p, DWORD cap)
{
    DWORD n;
    EnterCriticalSection(&cs);
    n = ru_have && G.open ? ru_gcfgn : 0;
    if (n && p && n <= cap) memcpy(p, ru_gcfg, n);
    LeaveCriticalSection(&cs);
    return n;
}

/* ddraw: called on the game thread when the session's rules or settings changed, before the game gets the next message */
__declspec(dllexport) void WINAPI LF_NetCfgHook(void (WINAPI *fn)(void)) { ru_hook = fn; }

/* ddraw: the hash of the files its mods\ folder serves (0 = none). Sent with T_CAPS when joining; the host compares it
 * with its own. Before LF_NetRulesSet, once; the host works the rules out again if it changes. */
__declspec(dllexport) void WINAPI LF_NetModsSet(DWORD hash)
{
    EnterCriticalSection(&cs);
    ru_mods = hash;
    SLOG("rules: our mods' hash %08lx", (unsigned long)hash);
    if (G.open && G.host) ru_recompute("the host's mods");
    LeaveCriticalSection(&cs);
}

/* ddraw: why this session's rules are the original game's (RU_WHY_*; 0 = not known, or they aren't). */
__declspec(dllexport) DWORD WINAPI LF_NetRulesWhy(void)
{
    return ru_have && G.open ? (DWORD)ru_why : 0;
}
