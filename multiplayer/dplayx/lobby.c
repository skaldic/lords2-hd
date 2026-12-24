/* lobby.c - what a multiplayer lobby shows (Lords2 HD, 2026-12-05). Included by dplayx.c after rules.c. Our own code.
 * ASCII only.
 *
 * Before this, a joiner with another version of the patch (a 1.7.0 joiner in a 1.9.0 game, say) silently switched
 * every player to the original rules and Classic battle controls, and a refused join showed only in dplayx.log. Now
 * every PC knows, and the HD ddraw shows (LF_NetLobbyGet):
 *   - each player's patch version ("1.9.0"; a build that does not say is named from its build id, below), whether it
 *     is this same build, what it can run, and this PC's round trip to it (diag.c);
 *   - whether the host offers fixes (its want), the rules the game will play (rules.c), so who causes a fallback;
 *   - in the session list of a typed address or the LAN, the host's version and whether its game plays the fixes;
 *   - why the host refused a join (another version, other multiplayer settings, the game started, full).
 *
 * Wire: everything is appended to frames older DLLs already read with a length check, or sent only to a peer that said
 * it reads it, so 1.8.0 / 1.9.0 players still play with this one (no PROTO change):
 *   T_CAPS    joiner -> host: + "L2LV", version[16], features (u32). An older host reads only the id and can.
 *   T_INFO    host -> joiner (join and enum answers): + "L2LI", version[16], want, rules, flags, fixmask (u32 each):
 *             136 bytes in all; the "L2RU" marker stays at 92. An older joiner reads 92 (of up to 256).
 *   T_REJECT  host -> joiner: + "L2RJ", the host's PROTO (u32), version[16], why (u32). An older joiner reads the code.
 *   T_ROSTER  host -> each joiner that sent "L2LV": every player of the session (dpid, lord, kind, can, version), with
 *             the host's want, the rules and whether they are frozen; sent whenever rules.c works the rules out
 *             (ru_recompute / ru_lock), so each joiner knows what the host knows. An older joiner never gets one.
 * The rules mask stays opaque here; ddraw names the bits (it passes which ones are campaign fixes, for the session
 * list's words). */
#include <stddef.h>   /* offsetof */
#define T_ROSTER 17
#define LV_LEN 16                  /* version text bytes, zero padded (not always zero ended) */
#define LV_INFO (RU_INFO + 36)     /* T_INFO with our part: 136 bytes ("L2LI", version[16], 4 words) */
#define LV_FEAT_RESUME 1           /* this player checks a resumed save by its hash (resume.c) */
#define LV_FEAT_CREST 2            /* this player takes other players' coats of arms (crest.c) */
#define LV_ROS_CREST 4             /* a roster's flags: the host passes coats of arms on (crest.c) */
#define LV_REJ_VERSION 1           /* another PROTO: version, exe or multiplayer settings */
#define LV_REJ_STARTED 2
#define LV_REJ_FULL 3
enum { LV_SAME = 0, LV_OTHER = 1, LV_NOINFO = 2, LV_UNKNOWN = 3 };   /* a player's kind, as the host sees it */
#define LV_HOSTROW 0x100           /* in a roster row's kind: the host's own player */
#define LV_EXEDIFF 0x200           /* in a roster row's kind: its Lords2.exe is not the host's file (rules.c ru_exe_differs;
                                      an older joiner keeps kind & 0xff, so it never sees this) */

typedef struct { DPID dpid; DWORD lord, kind, can; char ver[LV_LEN]; } LvEntry;   /* 32 bytes on the wire */
static char lv_ver[LV_LEN];       /* ours, from ddraw (LF_NetVersionSet); empty: ddraw did not say */
static DWORD lv_fixmask;          /* which rule bits are campaign fixes (ddraw), for the session list's words */
static struct { int have; char ver[LV_LEN]; DWORD want, rules, flags, fixmask; } lv_host;   /* joiner: the host's T_INFO part */
static struct { int have; DWORD rules, want, flags; int n; LvEntry e[MAXPL]; } lv_ros;     /* joiner: the last T_ROSTER */
static char lv_refused[200];      /* why the last join was refused, for ddraw (empty: none) */
static volatile DWORD lv_refused_t;   /* when (GetTickCount, never 0; 0 = never) */
static DWORD lv_exe_last;      /* joiner: the roster rows flagged LV_EXEDIFF last time (a bit each) */

static DWORD lv_features(void);   /* resume.c */
static void cr_pump(void);        /* crest.c */
static void cr_tell_host(void);

/* The versions of the builds that sent only their id (ddraw's CRC: "Lords2 HD <crc>") before T_CAPS carried a
 * version: the released ddraw.dll files. */
static const struct { const char *crc, *ver; } lv_known[] = {
    { "6f8bdef5", "1.7.0" }, { "50857943", "1.8.0" }, { "8ddc9d77", "1.9.0" },
};
static void lv_name_id(const char *id, char *ver)   /* id[RU_ID] -> a version, or "" */
{
    int i;
    char s[RU_ID + 1];
    memcpy(s, id, RU_ID); s[RU_ID] = 0;
    memset(ver, 0, LV_LEN);
    if (strncmp(s, "Lords2 HD ", 10)) return;
    for (i = 0; i < (int)(sizeof lv_known / sizeof *lv_known); i++)
        if (!strcmp(s + 10, lv_known[i].crc)) { lstrcpynA(ver, lv_known[i].ver, LV_LEN); return; }
}

/* joiner: the bytes for our T_CAPS after id and can: "L2LV", version, features. Returns their count. */
static int lv_caps_tail(BYTE *b)
{
    memcpy(b, "L2LV", 4);
    memcpy(b + 4, lv_ver, LV_LEN);
    *(DWORD *)(b + 4 + LV_LEN) = lv_features() | LV_FEAT_CREST;
    return 8 + LV_LEN;
}

/* host, cs held: the joiner's T_CAPS (rules.c ru_on_caps took id and can) */
static void lv_on_caps(int ci, const BYTE *f, DWORD n)
{
    Conn *c = &G.conns[ci];
    c->lv_has = 0; c->lv_feat = 0;
    memset(c->lv_ver, 0, LV_LEN);
    if (n >= RU_ID + 4 + 8 + LV_LEN && !memcmp(f + RU_ID + 4, "L2LV", 4)) {
        c->lv_has = 1;
        memcpy(c->lv_ver, f + RU_ID + 8, LV_LEN);
        c->lv_feat = *(const DWORD *)(f + RU_ID + 8 + LV_LEN);
        SLOG("lobby: conn %d runs Lords2 HD %.16s (features %lx)", ci, c->lv_ver[0] ? c->lv_ver : "?", (unsigned long)c->lv_feat);
    } else if (n >= RU_ID + 4) {
        lv_name_id((const char *)f, c->lv_ver);
        SLOG("lobby: conn %d sent no version (an older patch%s%.16s)", ci, c->lv_ver[0] ? ": by its build id " : "", c->lv_ver);
    }
}

/* host, cs held: our part of T_INFO (b has room for LV_INFO bytes; the first RU_INFO are filled). flags: bit 0 the
 * rules are frozen (the game started), bit 1 a player without this same build is in (so: the original rules) */
static void lv_info(BYTE *b)
{
    int i, other = 0;
    for (i = 0; i < MAXCONN; i++) if (G.conns[i].used && G.conns[i].haveplayer && (!G.conns[i].ru_has || memcmp(G.conns[i].ru_id, ru_id, RU_ID))) other++;
    memcpy(b + RU_INFO, "L2LI", 4);
    memcpy(b + RU_INFO + 4, lv_ver, LV_LEN);
    *(DWORD *)(b + RU_INFO + 4 + LV_LEN) = ru_set ? ru_want : 0;
    *(DWORD *)(b + RU_INFO + 8 + LV_LEN) = (DWORD)ru_rules;
    *(DWORD *)(b + RU_INFO + 12 + LV_LEN) = (ru_frozen ? 1u : 0) | (other ? 2u : 0);
    *(DWORD *)(b + RU_INFO + 16 + LV_LEN) = lv_fixmask;
}

/* joiner: the host's T_INFO part (a join or an enum answer); 0 when it has none */
static int lv_parse_info(const BYTE *f, DWORD n, char *ver, DWORD *want, DWORD *rules, DWORD *flags, DWORD *fixmask)
{
    if (n < LV_INFO || memcmp(f + RU_INFO, "L2LI", 4)) return 0;
    memcpy(ver, f + RU_INFO + 4, LV_LEN);
    *want = *(const DWORD *)(f + RU_INFO + 4 + LV_LEN);
    *rules = *(const DWORD *)(f + RU_INFO + 8 + LV_LEN);
    *flags = *(const DWORD *)(f + RU_INFO + 12 + LV_LEN);
    *fixmask = *(const DWORD *)(f + RU_INFO + 16 + LV_LEN);
    return 1;
}

/* joiner, cs held: the host's join answer */
static void lv_join(const BYTE *f, DWORD n)
{
    memset(&lv_host, 0, sizeof lv_host);
    memset(&lv_ros, 0, sizeof lv_ros);
    lv_host.have = lv_parse_info(f, n, lv_host.ver, &lv_host.want, &lv_host.rules, &lv_host.flags, &lv_host.fixmask);
    if (lv_host.have) SLOG("lobby: the host runs Lords2 HD %.16s, offers %08lx", lv_host.ver[0] ? lv_host.ver : "?", (unsigned long)lv_host.want);
    else SLOG("lobby: the host sent no version (an older patch)");
    lv_refused_t = 0;
}

/* The session list's name for a host that answered with our part: "<name>  (HD 1.9.0, fixes on, 12 ms)". name is
 * the host's session name, rtt the list query's round trip in ms; out gets at most cap bytes, the host's name cut to
 * leave room for the rest. A host without our part keeps its name. */
static void lv_list_name(const char *name, const BYTE *info, DWORD n, DWORD rtt, char *out, int cap)
{
    char ver[LV_LEN + 1] = "", tail[80];
    DWORD want, rules, flags, fixmask;
    const char *what;
    int room;
    if (!lv_parse_info(info, n, ver, &want, &rules, &flags, &fixmask)) { lstrcpynA(out, name, cap); return; }
    ver[LV_LEN] = 0;
    if (!fixmask) what = "";
    else if (rules & fixmask) what = ", fixes on";
    else if (!(want & fixmask)) what = ", original rules";
    else what = ", original: mixed versions";
    if (rtt > 999) rtt = 999;
    snprintf(tail, sizeof tail, "  (HD %s%s, %lu ms)", ver[0] ? ver : "?", what, (unsigned long)rtt);
    room = cap - 1 - (int)strlen(tail);
    if (room < 8) room = 8;
    if (room > 24) room = 24;
    snprintf(out, cap, "%.*s%s", room, name, tail);   /* "lvtest  (HD 1.9.0, original: mixed versions, 999 ms)" */
}

/* host, cs held: the roster now, as LvEntry rows. Returns the count. */
static int lv_rows(LvEntry *e)
{
    int i, n = 0;
    for (i = 0; i < MAXPL && n < MAXPL; i++) if (G.pl[i].used) {
        LvEntry *r = &e[n++];
        memset(r, 0, sizeof *r);
        r->dpid = G.pl[i].id;
        r->lord = G.pl[i].lord;
        if (G.pl[i].conn < 0) {   /* the host's own player */
            r->kind = (ru_set ? LV_SAME : LV_NOINFO) | LV_HOSTROW;
            r->can = ru_can;
            r->lord = rs_lord();
            memcpy(r->ver, lv_ver, LV_LEN);
        } else {
            Conn *c = &G.conns[G.pl[i].conn];
            r->kind = !c->ru_has ? LV_NOINFO : memcmp(c->ru_id, ru_id, RU_ID) ? LV_OTHER : LV_SAME;
            if (ru_exe_differs(c)) r->kind |= LV_EXEDIFF;
            r->can = c->ru_has ? c->ru_can : 0;
            memcpy(r->ver, c->lv_ver, LV_LEN);
        }
    }
    return n;
}

/* host, cs held: the roster to every joiner that reads it (rules.c calls this each time it works the rules out, and
 * trust.c's lord binding changes a row) */
static void lv_roster_send(void)
{
    BYTE b[20 + MAXPL * sizeof(LvEntry)];
    LvEntry e[MAXPL];
    int i, n;
    if (!G.open || !G.host || G.ghost) return;
    n = lv_rows(e);
    *(DWORD *)b = 1;   /* roster version */
    *(DWORD *)(b + 4) = (DWORD)ru_rules;
    *(DWORD *)(b + 8) = ru_set ? ru_want : 0;
    *(DWORD *)(b + 12) = (ru_frozen ? 1u : 0) | (ru_have ? 2u : 0) | LV_ROS_CREST;
    *(DWORD *)(b + 16) = (DWORD)n;
    memcpy(b + 20, e, n * sizeof(LvEntry));
    for (i = 0; i < MAXCONN; i++) if (G.conns[i].used && G.conns[i].lv_has && G.conns[i].haveplayer)
        osend(G.conns[i].o, T_ROSTER, b, 20 + n * sizeof(LvEntry));
    cr_pump();   /* crest.c: a new player gets the others' coats of arms */
}

/* joiner, cs held: the host's T_ROSTER */
static void lv_on_roster(const BYTE *f, DWORD n)
{
    DWORD k;
    if (n < 20 || *(const DWORD *)f != 1) return;
    k = *(const DWORD *)(f + 16);
    if (k > MAXPL || n < 20 + k * sizeof(LvEntry)) return;
    lv_ros.rules = *(const DWORD *)(f + 4);
    lv_ros.want = *(const DWORD *)(f + 8);
    lv_ros.flags = *(const DWORD *)(f + 12);
    lv_ros.n = (int)k;
    memcpy(lv_ros.e, f + 20, k * sizeof(LvEntry));
    lv_ros.have = 1;
    cr_tell_host();   /* crest.c */
    {   /* the host says a player's Lords2.exe is not its own: log it when that changes */
        DWORD i, mask = 0;
        for (i = 0; i < k; i++) if (lv_ros.e[i].kind & LV_EXEDIFF) mask |= 1u << i;
        if (mask != lv_exe_last) {
            for (i = 0; i < k; i++) if (mask >> i & 1)
                SLOG("lobby: the host says player %08lx%s has another Lords2.exe than the host's (ours: crc %08lx) - the game will go out of sync",
                     (unsigned long)lv_ros.e[i].dpid, lv_ros.e[i].dpid == G.myid ? " (this PC)" : "", (unsigned long)ru_exe());
            if (!mask) SLOG("lobby: every player has the host's Lords2.exe again");
            lv_exe_last = mask;
        }
    }
}

/* host: a refusal with our reason (an older joiner reads the code only) */
static void lv_reject(SOCKET s, DWORD code, DWORD why)
{
    BYTE b[16 + LV_LEN];
    *(DWORD *)b = code;
    memcpy(b + 4, "L2RJ", 4);
    *(DWORD *)(b + 8) = PROTO;
    memcpy(b + 12, lv_ver, LV_LEN);
    *(DWORD *)(b + 12 + LV_LEN) = why;
    sendf(s, T_REJECT, b, sizeof b);
}

/* PROTO digits (dplayx.c): what differs between the host's and ours, in words */
static void lv_proto_diff(DWORD host, DWORD mine, char *s, int cap)
{
    int n = 0;
    DWORD ht = host / 10 % 10, mt = mine / 10 % 10;
    s[0] = 0;
    if (host / 1000 != mine / 1000) n = snprintf(s, cap, "its multiplayer layer is v%lu, yours v%lu", host / 1000, mine / 1000);
    else {
        if (host / 100 % 10 != mine / 100 % 10) n += snprintf(s + n, cap - n, "%sthe game's pace patch differs", n ? "; " : "");
        if ((ht >> 1) != (mt >> 1)) n += snprintf(s + n, cap - n, "%sanother Lords2.exe", n ? "; " : "");
        if ((ht & 1) != (mt & 1)) n += snprintf(s + n, cap - n, "%sslowlink is %s on the host", n ? "; " : "", ht & 1 ? "on" : "off");
        if (host % 10 != mine % 10) n += snprintf(s + n, cap - n, "%smpfix=%lu on the host, mpfix=%lu here", n ? "; " : "", host % 10, mine % 10);
    }
    if (n <= 0 || n >= cap) lstrcpynA(s, "other multiplayer settings", cap);
}

/* joiner: Open(join) was refused (f = the T_REJECT payload, or NULL: no answer) */
static void lv_on_refused(const BYTE *f, DWORD n, DWORD code)
{
    char ver[LV_LEN + 1], d[120];
    if (f && n >= 16 + LV_LEN && !memcmp(f + 4, "L2RJ", 4)) {
        DWORD hp = *(const DWORD *)(f + 8), why = *(const DWORD *)(f + 12 + LV_LEN);
        memcpy(ver, f + 12, LV_LEN); ver[LV_LEN] = 0;
        if (why == LV_REJ_VERSION) {
            char mine[LV_LEN + 1];
            memcpy(mine, lv_ver, LV_LEN); mine[LV_LEN] = 0;
            if (ver[0] && strcmp(ver, mine))
                snprintf(lv_refused, sizeof lv_refused, "The host refused: it runs Lords2 HD %s, you run %s. Every player needs the same version.", ver, mine[0] ? mine : "another");
            else {
                lv_proto_diff(hp, PROTO, d, sizeof d);
                snprintf(lv_refused, sizeof lv_refused, "The host refused: %s. Every player needs the same settings.", d);
            }
        } else if (why == LV_REJ_STARTED) lstrcpynA(lv_refused, "The host refused: that game has already started.", sizeof lv_refused);
        else if (why == LV_REJ_FULL) lstrcpynA(lv_refused, "The host refused: that game is full.", sizeof lv_refused);
        else snprintf(lv_refused, sizeof lv_refused, "The host refused the join (code %08lx).", (unsigned long)code);
    } else if (f) {
        if (code == (DWORD)DPERR_UNAVAILABLE)
            lstrcpynA(lv_refused, "The host refused: it runs another version of Lords2 HD or other multiplayer settings (too old to say which).", sizeof lv_refused);
        else if (code == (DWORD)DPERR_ACTIVEPLAYERS) lstrcpynA(lv_refused, "The host refused: the game has started or is full.", sizeof lv_refused);
        else snprintf(lv_refused, sizeof lv_refused, "The host refused the join (code %08lx).", (unsigned long)code);
    } else lstrcpynA(lv_refused, "The host did not answer.", sizeof lv_refused);
    { DWORD t = GetTickCount(); lv_refused_t = t ? t : 1; }   /* (not "| 1": read in the same tick, now - t would wrap) */
    SLOG("lobby: %s", lv_refused);
}

static void lv_reset(void)   /* cs held: a new session */
{
    memset(&lv_host, 0, sizeof lv_host);
    memset(&lv_ros, 0, sizeof lv_ros);
    lv_exe_last = 0;
}

/* ---- for the HD ddraw ---- */
#define LV_SHOW 8
typedef struct {
    DWORD dpid, lord, kind, can, rtt_ms;   /* rtt_ms: this PC's round trip to it (0 = none yet, or itself) */
    int you, host;                         /* this PC's player; the session's host */
    char name[32], ver[LV_LEN + 4];
} LvPlayer;
typedef struct {
    DWORD size;                 /* the caller's sizeof(LvLobby) */
    int open, host, started, rules_known, host_aware;   /* host_aware: the host decides the rules (always so on the host); 2: an older host that says no version */
    DWORD rules, want, fixmask; /* want: what the host offers (0 when unknown) */
    int n;
    LvPlayer pl[LV_SHOW];
    char refused[200];          /* why the last join was refused, while that is under 30 s old ("" otherwise) */
    char resume[160];           /* resume.c: what happened to the last resumed save ("" none) */
    DWORD exediff;              /* bit i: pl[i]'s Lords2.exe is not the host's file (LV_EXEDIFF; 2026-12-21: an older ddraw's
                                 * LvLobby stops before this word, and gets the rest as before) */
} LvLobby;
#define LV_LOBBY_OLD offsetof(LvLobby, exediff)

static void sv_describe(char *s, int cap);   /* resume.c */

/* The lobby as this PC knows it, for ddraw. Returns 1 when a session is open. */
__declspec(dllexport) int WINAPI LF_NetLobbyGet(LvLobby *dst)
{
    int i, k;
    DWORD t, cap;
    LvLobby full, *o = &full;   /* filled whole, then as much as the caller's struct holds goes back */
    if (!dst || dst->size < LV_LOBBY_OLD) return 0;
    cap = dst->size >= sizeof(LvLobby) ? sizeof(LvLobby) : LV_LOBBY_OLD;
    memset(o, 0, sizeof *o);
    o->size = cap;
    EnterCriticalSection(&cs);
    t = lv_refused_t;
    if (t && GetTickCount() - t < 30000) lstrcpynA(o->refused, lv_refused, sizeof o->refused);
    o->open = G.open && !G.ghost;
    if (o->open) {
        LvEntry e[MAXPL];
        int n = 0;
        o->host = G.host;
        o->started = G.locked || ru_frozen;
        o->rules_known = ru_have != 0;
        o->rules = (DWORD)ru_rules;
        o->fixmask = lv_fixmask;
        if (G.host) { o->host_aware = 1; o->want = ru_set ? ru_want : 0; n = lv_rows(e); }
        else {
            o->host_aware = !ru_host_aware ? 0 : lv_host.have ? 1 : 2;   /* 2: it decides, but says no version (an older patch) */
            if (lv_host.have) { o->want = lv_host.want; o->fixmask = lv_host.fixmask; }
            if (lv_ros.have) { o->want = lv_ros.want; n = lv_ros.n; memcpy(e, lv_ros.e, n * sizeof *e); }
        }
        if (!n) {   /* a joiner with no roster (an older host): itself, and the others by name only */
            for (i = 0; i < MAXPL && n < MAXPL; i++) if (G.pl[i].used) {
                memset(&e[n], 0, sizeof e[n]);
                e[n].dpid = G.pl[i].id;
                e[n].kind = LV_UNKNOWN;
                if (G.pl[i].id == G.myid) { e[n].kind = ru_set ? LV_SAME : LV_NOINFO; e[n].can = ru_can; e[n].lord = rs_lord(); memcpy(e[n].ver, lv_ver, LV_LEN); }
                n++;
            }
        }
        for (i = 0; i < n && o->n < LV_SHOW; i++) {
            LvPlayer *p = &o->pl[o->n++];
            Player *q = pl_find(e[i].dpid);
            p->dpid = e[i].dpid; p->lord = e[i].lord; p->kind = e[i].kind & 0xff; p->can = e[i].can;
            if (e[i].kind & LV_EXEDIFF) o->exediff |= 1u << (o->n - 1);
            memcpy(p->ver, e[i].ver, LV_LEN); p->ver[LV_LEN] = 0;
            p->you = e[i].dpid == G.myid;
            /* the host's player: the roster says; with no roster (an older host), the first id a host gives, or the player
             * a ghost hub named */
            p->host = (e[i].kind & LV_HOSTROW) || (!G.host && !lv_ros.have && e[i].dpid == (G.gamehost ? G.gamehost : 0x1000));
            if (q) lstrcpynA(p->name, q->name, sizeof p->name);
            if (p->you && !p->lord) p->lord = rs_lord();
        }
    }
    LeaveCriticalSection(&cs);
    EnterCriticalSection(&dgcs);
    for (i = 0; i < o->n; i++) if (!o->pl[i].you)
        for (k = 0; k < MAXPL; k++) if (D.peer[k].id == o->pl[i].dpid) { o->pl[i].rtt_ms = (D.peer[k].last_rtt_us + 999) / 1000; break; }
    LeaveCriticalSection(&dgcs);
    if (o->open) sv_describe(o->resume, sizeof o->resume);
    memcpy(dst, o, cap);
    return o->open;
}

/* ddraw: our version text ("1.9.0") and which rule bits are campaign fixes. Before a session. */
__declspec(dllexport) void WINAPI LF_NetVersionSet(const char *ver, DWORD fixmask)
{
    EnterCriticalSection(&cs);
    memset(lv_ver, 0, sizeof lv_ver);
    if (ver) lstrcpynA(lv_ver, ver, LV_LEN);
    lv_fixmask = fixmask;
    LeaveCriticalSection(&cs);
}
