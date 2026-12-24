/* crest.c - the players' coats of arms (ddraw's hd/crest.h), before the game starts.
 *
 * What travels is one picture of a fixed size (CR_BYTES, 120 x 136 BGRA), never a file: nothing a player sends is
 * decoded, only drawn. It changes nothing in the game itself, so it is no part of the rules or the mods' hash.
 *
 * Wire: T_CREST (19): u32 dpid (host -> joiner: whose; joiner -> host: ignored, the connection says who), u32 hash
 * (FNV-1a of the whole, never 0), u32 offset, u32 total, then up to CR_CHUNK bytes. total 0: that player has none.
 *   joiner -> host: only when the host's T_ROSTER flags have LV_ROS_CREST (an older host never gets one)
 *   host -> joiner: its own and the other joiners', to those whose T_CAPS features have LV_FEAT_CREST
 * Both stop once the game starts (ru_frozen, the roster's flag 1): a 64 KB picture must not hold up a running game. */
#define T_CREST 19
#define CR_BYTES (120u * 136u * 4u)
#define CR_CHUNK 16384u
#define CR_HDR 16u
#define CR_UPLOADS 24              /* new pictures one connection may start in a session */
#define CR_OWN MAXPL               /* cr_sent's slot for the host's own */

static struct { DWORD hash; BYTE px[CR_BYTES]; } cr_own;                                    /* ddraw's (hash 0: none); kept between sessions */
static struct { DPID id; DWORD hash, coming, got; BYTE *px; } cr_st[MAXPL];                  /* other players': hash 0 until whole */
static DWORD cr_sent[MAXCONN][MAXPL + 1];   /* host: which picture each connection has, by cr_st slot */
static int cr_starts[MAXCONN];
static DWORD cr_told;                       /* joiner: which of ours the host has */

static DWORD cr_hash(const BYTE *p, DWORD n)
{
    DWORD h = 0x811c9dc5u, i;
    for (i = 0; i < n; i++) h = (h ^ p[i]) * 0x01000193u;
    return h ? h : 1;
}

static void cr_send(Out *o, DPID id, DWORD hash, const BYTE *px)   /* cs held; hash 0: that player has none */
{
    BYTE b[CR_HDR + CR_CHUNK];
    DWORD off = 0, k;
    do {
        k = !hash ? 0 : CR_BYTES - off < CR_CHUNK ? CR_BYTES - off : CR_CHUNK;
        ((DWORD *)b)[0] = id; ((DWORD *)b)[1] = hash; ((DWORD *)b)[2] = off; ((DWORD *)b)[3] = hash ? CR_BYTES : 0;
        if (k) memcpy(b + CR_HDR, px + off, k);
        if (osend(o, T_CREST, b, CR_HDR + k)) return;
        off += k;
    } while (hash && off < CR_BYTES);
}

/* host, cs held: every connection gets the pictures it does not have yet */
static void cr_pump(void)
{
    int i, k;
    if (!G.open || !G.host || G.ghost || ru_frozen || G.locked) return;
    for (i = 0; i < MAXCONN; i++) {
        if (!G.conns[i].used || !G.conns[i].haveplayer || !(G.conns[i].lv_feat & LV_FEAT_CREST)) continue;
        if (G.myid && cr_sent[i][CR_OWN] != cr_own.hash) { cr_send(G.conns[i].o, G.myid, cr_own.hash, cr_own.px); cr_sent[i][CR_OWN] = cr_own.hash; }
        for (k = 0; k < MAXPL; k++) {
            Player *p = cr_st[k].id ? pl_find(cr_st[k].id) : NULL;
            if (!p || p->conn == i || cr_st[k].coming || cr_sent[i][k] == cr_st[k].hash) continue;
            cr_send(G.conns[i].o, cr_st[k].id, cr_st[k].hash, cr_st[k].px);
            cr_sent[i][k] = cr_st[k].hash;
        }
    }
}

/* joiner, cs held: ours to a host that passes them on */
static void cr_tell_host(void)
{
    if (!G.open || G.host || !G.connected || !G.myid || !lv_ros.have || !(lv_ros.flags & LV_ROS_CREST) || (lv_ros.flags & 1) || cr_told == cr_own.hash) return;
    cr_send(G.jout, G.myid, cr_own.hash, cr_own.px);
    cr_told = cr_own.hash;
}

/* cs held: a piece of player id's picture. 1: its picture changed (whole now, or gone) */
static int cr_take(DPID id, const BYTE *f, DWORD n)
{
    DWORD hash = ((const DWORD *)f)[1], off = ((const DWORD *)f)[2], total = ((const DWORD *)f)[3], k = n - CR_HDR;
    int i, s = -1;
    if (!id || id == G.myid || !pl_find(id)) return 0;
    for (i = 0; i < MAXPL && s < 0; i++) if (cr_st[i].id == id) s = i;
    for (i = 0; i < MAXPL && s < 0; i++) if (!cr_st[i].id || !pl_find(cr_st[i].id)) {
        int c;
        s = i;
        cr_st[s].id = id; cr_st[s].hash = cr_st[s].coming = cr_st[s].got = 0;
        for (c = 0; c < MAXCONN; c++) cr_sent[c][s] = 0;
    }
    if (s < 0) return 0;
    if (!total) {
        int had = cr_st[s].hash != 0;
        cr_st[s].hash = cr_st[s].coming = cr_st[s].got = 0;
        return had;
    }
    if (total != CR_BYTES || !hash || !k || k > CR_CHUNK || off > CR_BYTES || k > CR_BYTES - off) return 0;
    if (!off) {
        if (!cr_st[s].px && !(cr_st[s].px = (BYTE *)malloc(CR_BYTES))) return 0;
        cr_st[s].hash = 0; cr_st[s].coming = hash; cr_st[s].got = 0;
    }
    if (!cr_st[s].coming || cr_st[s].coming != hash || cr_st[s].got != off) { cr_st[s].coming = 0; return 0; }   /* not in order: dropped */
    memcpy(cr_st[s].px + off, f + CR_HDR, k);
    cr_st[s].got += k;
    if (cr_st[s].got < CR_BYTES) return 0;
    cr_st[s].coming = 0;
    if (cr_hash(cr_st[s].px, CR_BYTES) != hash) { SLOG("crest: player %08lx's picture did not arrive whole - dropped", (unsigned long)id); return 0; }
    cr_st[s].hash = hash;
    SLOG("crest: player %08lx's coat of arms (%08lx)", (unsigned long)id, (unsigned long)hash);
    return 1;
}

/* host, cs held: from connection ci */
static void cr_on_host_frame(int ci, const BYTE *f, DWORD n)
{
    int k;
    DPID id = 0;
    if (n < CR_HDR || ru_frozen || G.locked) return;
    if (!((const DWORD *)f)[2] && ++cr_starts[ci] > CR_UPLOADS) {
        if (cr_starts[ci] == CR_UPLOADS + 1) SLOG("conn %d: over %d coats of arms - the rest dropped", ci, CR_UPLOADS);
        return;
    }
    for (k = 0; k < MAXPL; k++) if (G.pl[k].used && G.pl[k].conn == ci) { id = G.pl[k].id; break; }
    if (cr_take(id, f, n)) cr_pump();
}
/* joiner, cs held: from the host */
static void cr_on_join_frame(const BYTE *f, DWORD n) { if (n >= CR_HDR) cr_take(((const DWORD *)f)[0], f, n); }

static void cr_conn_new(int ci) { memset(cr_sent[ci], 0, sizeof cr_sent[ci]); cr_starts[ci] = 0; }   /* cs held */
static void cr_reset(void)   /* cs held: a new session */
{
    int i;
    for (i = 0; i < MAXPL; i++) { free(cr_st[i].px); memset(&cr_st[i], 0, sizeof cr_st[i]); }
    for (i = 0; i < MAXCONN; i++) cr_conn_new(i);
    cr_told = 0;
}

/* ddraw: this player's coat of arms (CR_BYTES), or NULL, 0 for none. Any time. */
__declspec(dllexport) void WINAPI LF_NetCrestSet(const void *px, DWORD n)
{
    EnterCriticalSection(&cs);
    if (px && n == CR_BYTES) { memcpy(cr_own.px, px, n); cr_own.hash = cr_hash(cr_own.px, n); }
    else cr_own.hash = 0;
    cr_pump();
    cr_tell_host();
    LeaveCriticalSection(&cs);
}

/* ddraw: the coat of arms of the player who is lord 1-5: its hash (0: none, or nobody), and with out and room for
 * CR_BYTES the picture too. */
__declspec(dllexport) DWORD WINAPI LF_NetCrestGet(DWORD lord, void *out, DWORD cap)
{
    DWORD h = 0;
    int i;
    EnterCriticalSection(&cs);
    if (G.open && lord >= 1 && lord <= 5) {
        DPID d = g_exe_ok ? rs_tab(lord) : 0;   /* the game's own table of who is which lord, then what the host said */
        if (!d || !pl_find(d)) d = rs_dpid_of(lord);
        if (!d && !G.host) for (i = 0; i < lv_ros.n; i++) if (lv_ros.e[i].lord == lord) d = lv_ros.e[i].dpid;
        if (d && d != G.myid) for (i = 0; i < MAXPL; i++) if (cr_st[i].id == d && cr_st[i].hash) {
            h = cr_st[i].hash;
            if (out && cap >= CR_BYTES) memcpy(out, cr_st[i].px, CR_BYTES);
        }
    }
    LeaveCriticalSection(&cs);
    return h;
}
