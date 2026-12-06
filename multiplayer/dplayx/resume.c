/* resume.c - resuming a saved multiplayer game (Lords2 HD, 2026-12-05). Included by dplayx.c after lobby.c. Our own
 * code. ASCII only.
 *
 * HOW THE GAME DOES IT (recon of Lords2.exe, 2026-12-05): a multiplayer save is made on every PC at once (msg 0x18):
 * the host writes <name>.sva, each joiner <name>.svb, each from its own memory, so the files differ in the bytes
 * that are each PC's own (resync.c's local bytes: the player's lord 0x57c8cc, the camera, the map grid's view bits
 * 0x61, ...; a real pair differs in about 500 bytes, all of those). To resume, the host presses Load on the game's
 * setup screen (or File > Load in a game): its game sends msg 0x1d with the 16-byte name (FUN_004430d5), waits 250 ms,
 * loads its own .sva and waits up to 60 s for every human lord's answer, msg 0x1c (lord, 2 = loaded, 1 = failed;
 * FUN_004adcf6). Each joiner's game loads its own <name>.svb the moment it takes the 0x1d (FUN_00443143) and answers.
 * So every joiner needs its own copy; without one its game answers "failed", stays on the setup screen and the host's
 * game never starts, and nobody is told why. The load works under our dplayx as it is: the rules freeze at the
 * start message that follows (rules.c), and the turn-end sync check passes after it (tested 2026-12-05).
 *
 * WHAT THIS ADDS: the host checks every joiner's copy by a hash of the shared bytes (the bytes resync.c treats as
 * shared, plus castles.dat), and sends the host's own file to a joiner whose copy is missing or different, before
 * that joiner's game takes the 0x1d:
 *   1. host, as its game sends 0x1d (dp2_Send, before the message is queued): read <name>.sva, check it as resync.c
 *      checks a file (rs_check_img), keep it, and send T_SAVE Q (name, size, shared hash) to every joiner that said it
 *      checks saves (lobby.c LV_FEAT_RESUME). The Q leaves ahead of the 0x1d on the same FIFO.
 *   2. joiner, when the 0x1d arrives (reader thread, before it is queued for the game): hash its own <name>.svb. The
 *      same hash: the 0x1d goes to the game as before (T_SAVE OK to the host, for its log). Missing, unreadable or
 *      another hash: the 0x1d and every game message after it are held back, and T_SAVE NEED goes to the host.
 *   3. host: the file in SV_CHUNK pieces (DATA), then END (size, FNV of the whole file); FAIL if it has none.
 *   4. joiner: the whole file, its FNV checked and rs_check_img passed: the host's file with this PC's own bytes put
 *      back (from its old copy when that was readable; the lord byte always from this PC's lobby slot, 0x57c8cc, the
 *      lord its 0x1c answer names), written as <name>.svb (an old different copy is kept as <name>.svb.old). Then the
 *      held messages go to the game in order; its own load path does the rest.
 * Bounds: one file per joiner per Q; a hold lasts at most SV_HOLD_MS (then the messages go on and the game loads
 * whatever it has); a name the game sends must be 1-12 letters, digits, space, '_' or '-' (no path).
 * Wire: T_SAVE (18) only between DLLs that said they read it: a 1.8.0 / 1.9.0 joiner is never asked and loads its
 * own copy as before. NOT DONE: a save does not record the rules it was played under (the lobby's rules apply). */
#define T_SAVE 18
enum { SV_Q = 1, SV_NEED, SV_DATA, SV_END, SV_FAIL, SV_OK };
#define SV_NAME 16
#define SV_CHUNK 32768u
#define SV_HOLD_MS 30000u
#define SV_SHOW_MS 60000u
#define VA_OWNLORD 0x57c8ccu

typedef struct SvMsg { struct SvMsg *next; DWORD n; BYTE f[4]; } SvMsg;
/* host */
static struct { int on; char name[SV_NAME]; BYTE *img; DWORD hash, fnv; int sent[MAXCONN]; } svh;
/* joiner */
static struct { int on; char name[SV_NAME]; DWORD size, hash, fnv; } sve;            /* the host's last Q (reader thread) */
static struct { int on; DWORD t; SvMsg *h, *tl; int n; } svhold;                     /* held game messages (cs) */
static struct { BYTE *buf; DWORD got; int on, why; char name[SV_NAME]; } svdn;      /* download (reader thread) */
/* both: the last thing that happened, for ddraw */
static char sv_last[160];
static volatile DWORD sv_last_t;

static DWORD lv_features(void) { return g_exe_ok && rs_validate() ? LV_FEAT_RESUME : 0; }

static void sv_note(const char *fmt, ...)
{
    va_list a;
    char s[160];
    va_start(a, fmt);
    vsnprintf(s, sizeof s, fmt, a);
    va_end(a);
    EnterCriticalSection(&logcs);   /* (a leaf lock: only to keep the text whole for LF_NetLobbyGet) */
    lstrcpynA(sv_last, s, sizeof sv_last);
    { DWORD t = GetTickCount(); sv_last_t = t ? t : 1; }   /* (not "| 1": see lobby.c lv_refused_t) */
    LeaveCriticalSection(&logcs);
}
static void sv_describe(char *s, int cap)
{
    s[0] = 0;
    EnterCriticalSection(&logcs);
    if (sv_last_t && GetTickCount() - sv_last_t < SV_SHOW_MS) lstrcpynA(s, sv_last, cap);
    LeaveCriticalSection(&logcs);
}

/* the game's 16 name bytes -> the save's base name (no extension); 0 when it is not a plain name */
static int sv_name(const BYTE *p, char *out)
{
    int i, k = 0;
    for (i = 0; i < 16 && p[i] && p[i] != '.'; i++) {
        BYTE c = p[i];
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '_' || c == '-' || c == ' ')) return 0;
        if (k >= 12) return 0;
        out[k++] = (char)c;
    }
    out[k] = 0;
    return k > 0;
}

/* the hash two copies of one save share: every shared byte of the image (resync.c's mask 0, and the map grid's flags
 * without this PC's view bits 0x61) and castles.dat */
static DWORD sv_hash(const BYTE *img)
{
    DWORD i, h = 0x811c9dc5u;
    for (i = 0; i < RS_IMG; i++)
        if (rs_mask[i] == 0) { h ^= img[i]; h *= 0x01000193u; }
        else if (rs_mask[i] == 2) { h ^= (BYTE)(img[i] & ~0x61); h *= 0x01000193u; }
    return rs_fnv(img + RS_IMG, RS_CAST, h);
}

/* a save file from the game's folder, when it is exactly RS_FILE bytes (NULL otherwise; *why says which) */
static BYTE *sv_read(const char *name, const char **why)
{
    char p[MAX_PATH + 32];
    FILE *f;
    BYTE *b;
    long n;
    rs_path(p, name);
    if (!(f = fopen(p, "rb"))) { *why = "missing"; return NULL; }
    fseek(f, 0, SEEK_END); n = ftell(f); fseek(f, 0, SEEK_SET);
    if (n != (long)RS_FILE || !(b = (BYTE *)malloc(RS_FILE))) { fclose(f); *why = "not a save of this size"; return NULL; }
    if (fread(b, 1, RS_FILE, f) != RS_FILE) { fclose(f); free(b); *why = "unreadable"; return NULL; }
    fclose(f);
    *why = "";
    return b;
}

static void sv_frame(Out *o, BYTE sub, const void *p, DWORD n)   /* cs held */
{
    BYTE b[8 + SV_CHUNK + 8];
    memset(b, 0, 4);
    b[0] = sub;
    if (n) memcpy(b + 4, p, n);
    osend(o, T_SAVE, b, 4 + n);
}

/* host, game thread, cs NOT held: its game sends the load message (0x1d, 20 bytes, to everyone) */
static void sv_host_send(DPID to, const BYTE *buf, DWORD size)
{
    char nm[SV_NAME], file[32], why[96];
    const char *rw;
    BYTE *img, q[SV_NAME + 12];
    DWORD h, fv;
    int i, asked = 0, old = 0;
    if (!G.host || G.ghost || to != 0 || size != 20 || buf[0] != 0x1d) return;
    memset(nm, 0, sizeof nm);
    if (!sv_name(buf + 4, nm)) { SLOG("RESUME: the game loads '%.16s' - not a plain name, its copies are not checked", (const char *)buf + 4); return; }
    if (!lv_features()) { SLOG("RESUME: %s - the joiners load their own copies unchecked", rs_ok == 0 ? rs_why : "no game here"); return; }
    snprintf(file, sizeof file, "%s.sva", nm);
    if (!(img = sv_read(file, &rw))) { SLOG("RESUME: %s is %s - the joiners load their own copies unchecked", file, rw); return; }
    if (!rs_check_img(img, why, sizeof why)) { SLOG("RESUME: %s fails the save check (%s) - not offered", file, why); free(img); return; }
    h = sv_hash(img);
    fv = rs_fnv(img, RS_FILE, 0x811c9dc5u);
    memcpy(q, nm, SV_NAME);
    *(DWORD *)(q + SV_NAME) = RS_FILE;
    *(DWORD *)(q + SV_NAME + 4) = h;
    *(DWORD *)(q + SV_NAME + 8) = fv;
    EnterCriticalSection(&cs);
    free(svh.img);
    svh.img = img; svh.on = 1; svh.hash = h; svh.fnv = fv;
    memcpy(svh.name, nm, SV_NAME);
    memset(svh.sent, 0, sizeof svh.sent);
    for (i = 0; i < MAXCONN; i++) if (G.conns[i].used && G.conns[i].haveplayer) {
        if (G.conns[i].lv_has && (G.conns[i].lv_feat & LV_FEAT_RESUME)) { sv_frame(G.conns[i].o, SV_Q, q, sizeof q); asked++; }
        else old++;
    }
    LeaveCriticalSection(&cs);
    SLOG("RESUME: the game loads %s (shared hash %08lx): %d joiner%s asked to check their copy%s", file, (unsigned long)h, asked, asked == 1 ? "" : "s",
         old ? ", the rest load their own unchecked (an older patch)" : "");
    if (!old) sv_note("Resuming '%s': checking every player's copy", nm);
    else if (asked) sv_note("Resuming '%s': checking the copies of the players on this version (the others load their own unchecked)", nm);
    else sv_note("Resuming '%s': the other players run an older patch and load their own copies unchecked", nm);
}

/* host, cs held: a joiner's T_SAVE (NEED or OK) */
static void sv_on_host_frame(int ci, const BYTE *f, DWORD n)
{
    DWORD off, why;
    BYTE end[8];
    char nm[SV_NAME + 1];
    if (n < 4 + SV_NAME + 4) return;
    memcpy(nm, f + 4, SV_NAME); nm[SV_NAME] = 0;
    why = *(const DWORD *)(f + 4 + SV_NAME);
    if (!svh.on || memcmp(nm, svh.name, SV_NAME)) { if (f[0] == SV_NEED) sv_frame(G.conns[ci].o, SV_FAIL, NULL, 0); return; }
    if (f[0] == SV_OK) {
        SLOG("RESUME: conn %d has %s with the same shared bytes", ci, nm);
        sv_note("Resuming '%s': a player's copy matched yours", nm);
        return;
    }
    if (f[0] != SV_NEED || svh.sent[ci]++) return;   /* one file per joiner per load */
    for (off = 0; off < RS_FILE; off += SV_CHUNK) {
        BYTE b[4 + SV_CHUNK];
        DWORD k = RS_FILE - off < SV_CHUNK ? RS_FILE - off : SV_CHUNK;
        *(DWORD *)b = off;
        memcpy(b + 4, svh.img + off, k);
        sv_frame(G.conns[ci].o, SV_DATA, b, 4 + k);
    }
    *(DWORD *)end = RS_FILE; *(DWORD *)(end + 4) = svh.fnv;
    sv_frame(G.conns[ci].o, SV_END, end, 8);
    SLOG("RESUME: sent %s.sva to conn %d (its copy was %s)", nm, ci, why == 1 ? "missing" : why == 2 ? "different" : "unreadable");
    sv_note("Resuming '%s': sent your save to a player whose copy was %s", nm, why == 1 ? "missing" : "different");
}

/* joiner, cs held: let the held game messages go to the game, in order */
static void sv_release(Out *o, int gen, const char *why)
{
    SvMsg *m, *nx;
    int n = svhold.n, q;
    if (!svhold.on) return;
    svhold.on = 0;
    for (m = svhold.h, svhold.h = svhold.tl = NULL, svhold.n = 0; m; m = nx) {
        nx = m->next;
        q = G.gen == gen ? queue_push_wait(((DWORD *)m->f)[0], ((DWORD *)m->f)[1], m->f + 8, m->n - 8, o, gen, "host link (resume)") : 3;
        if (q && q != 3) { logf_("receive queue full or no memory - treating it as host lost"); InterlockedExchange(&o->dead, 1); kill_sock(o->s); }
        free(m);
    }
    SLOG("RESUME: %d held game message%s go to the game (%s)", n, n == 1 ? "" : "s", why);
}

/* joiner, cs held: keep a game message back */
static void sv_hold_add(const BYTE *f, DWORD n)
{
    SvMsg *m = (SvMsg *)malloc(sizeof(SvMsg) + n);
    if (!m) return;   /* (the next frame's timeout check lets the rest go) */
    m->next = NULL; m->n = n; memcpy(m->f, f, n);
    if (svhold.tl) svhold.tl->next = m; else svhold.h = m;
    svhold.tl = m;
    svhold.n++;
}

/* joiner, reader thread, cs NOT held: a game message from the host. 1 = it is the load message and this PC needs the
 * host's file (hold it: sv_hold_begin), 0 = let it go as always */
static int sv_join_pre(const BYTE *f, DWORD n)
{
    char nm[SV_NAME], file[32], why[96];
    const char *rw;
    BYTE *own;
    DWORD h;
    if (!sve.on || n != 8 + 20 || f[8] != 0x1d) return 0;
    memset(nm, 0, sizeof nm);
    if (!sv_name(f + 12, nm) || memcmp(nm, sve.name, SV_NAME)) { sve.on = 0; SLOG("RESUME: the game loads '%.16s', not the save the host checked", (const char *)f + 12); return 0; }
    sve.on = 0;
    snprintf(file, sizeof file, "%s.svb", nm);
    own = sv_read(file, &rw);
    if (own && !rs_check_img(own, why, sizeof why)) { snprintf(file, sizeof file, "%s.svb fails the save check (%s)", nm, why); rw = "unusable"; free(own); own = NULL; }
    h = own ? sv_hash(own) : 0;
    free(own);
    svdn.why = !own ? (strcmp(rw, "missing") ? 3 : 1) : h == sve.hash ? 0 : 2;
    memcpy(svdn.name, nm, SV_NAME);
    if (!svdn.why) {
        SLOG("RESUME: %s.svb has the host's shared bytes (hash %08lx) - loaded as it is", nm, (unsigned long)h);
        sv_note("Resumed '%s': your copy matches the host's", nm);
        return -1;   /* (the caller sends OK) */
    }
    SLOG("RESUME: %s.svb is %s (hash %08lx, the host's %08lx) - asking the host for its copy; the load waits", nm,
         svdn.why == 1 ? "missing" : svdn.why == 2 ? "different" : rw, (unsigned long)h, (unsigned long)sve.hash);
    return 1;
}

/* joiner, cs held: start holding (the load message first) and ask the host; or answer OK (r = -1) */
static void sv_hold_begin(int r, const BYTE *f, DWORD n)
{
    BYTE b[SV_NAME + 8];
    memset(b, 0, sizeof b);
    memcpy(b, svdn.name, SV_NAME);
    *(DWORD *)(b + SV_NAME) = r < 0 ? 0 : (DWORD)svdn.why;
    if (r < 0) { BYTE x[4 + SV_NAME + 4] = { SV_OK }; memcpy(x + 4, b, SV_NAME + 4); jsend(T_SAVE, x, sizeof x); return; }
    svhold.on = 1; svhold.t = GetTickCount();
    sv_hold_add(f, n);
    { BYTE x[4 + SV_NAME + 4] = { SV_NEED }; memcpy(x + 4, b, SV_NAME + 4); jsend(T_SAVE, x, sizeof x); }
    free(svdn.buf);
    svdn.buf = (BYTE *)malloc(RS_FILE); svdn.got = 0; svdn.on = svdn.buf != NULL;
}

/* joiner, reader thread, cs NOT held: a T_SAVE from the host */
static void sv_on_frame(const BYTE *f, DWORD n, Out *o, int gen)
{
    char why[96], file[32], old[40];
    if (n < 4) return;
    if (f[0] == SV_Q && n >= 4 + SV_NAME + 12) {
        memcpy(sve.name, f + 4, SV_NAME);
        sve.size = *(const DWORD *)(f + 4 + SV_NAME);
        sve.hash = *(const DWORD *)(f + 8 + SV_NAME);
        sve.fnv = *(const DWORD *)(f + 12 + SV_NAME);
        sve.on = sve.size == RS_FILE && lv_features();
        SLOG("RESUME: the host loads '%.16s' (shared hash %08lx)%s", sve.name, (unsigned long)sve.hash, sve.on ? "" : " - this PC cannot check it");
        return;
    }
    if (f[0] == SV_DATA && n >= 8 && svdn.on) {
        DWORD off = *(const DWORD *)(f + 4), k = n - 8;
        if (off == svdn.got && off + k <= RS_FILE) { memcpy(svdn.buf + off, f + 8, k); svdn.got += k; }
        else { SLOG("RESUME: a piece of the host's save out of order (%lu at %lu) - dropped", (unsigned long)k, (unsigned long)off); svdn.on = 0; }
        return;
    }
    if (f[0] == SV_END && n >= 12 && svdn.on) {
        BYTE *own = NULL, *img = svdn.buf;
        const char *rw;
        long lo = rs_off(VA_OWNLORD, 4);
        DWORD i, me = rs_lord(), fl = 0;
        int ok = svdn.got == RS_FILE && *(const DWORD *)(f + 4) == RS_FILE && rs_fnv(img, RS_FILE, 0x811c9dc5u) == *(const DWORD *)(f + 8);
        svdn.on = 0;
        if (ok && !rs_check_img(img, why, sizeof why)) { SLOG("RESUME: the host's save fails the save check (%s) - not written", why); ok = 0; }
        else if (!ok) SLOG("RESUME: the host's save arrived incomplete or changed (%lu bytes) - not written", (unsigned long)svdn.got);
        if (ok) {
            snprintf(file, sizeof file, "%s.svb", svdn.name);
            own = svdn.why == 2 ? sv_read(file, &rw) : NULL;
            if (own && !rs_check_img(own, why, sizeof why)) { free(own); own = NULL; }
            if (own) for (i = 0; i < RS_IMG; i++) {   /* this PC's own bytes back from its old copy */
                if (rs_mask[i] == 1 || rs_mask[i] == 3) img[i] = own[i];
                else if (rs_mask[i] == 2) img[i] = (BYTE)((img[i] & ~0x61) | (own[i] & 0x61));
            }
            if (lo >= 0 && me >= 1 && me <= 5) { fl = *(DWORD *)(img + lo); *(DWORD *)(img + lo) = me; }
            if (own) { char a[MAX_PATH + 32], b2[MAX_PATH + 40]; snprintf(old, sizeof old, "%s.old", file); rs_path(a, file); rs_path(b2, old); MoveFileExA(a, b2, MOVEFILE_REPLACE_EXISTING); }
            if (!rs_write(file, img, RS_FILE)) { SLOG("RESUME: %s could not be written", file); ok = 0; }
            else {
                SLOG("RESUME: wrote %s from the host's save (%s; this PC's lord %lu, the file had %lu)%s", file, own ? "this PC's own bytes from its old copy" : "the host's view bytes",
                     (unsigned long)me, (unsigned long)fl, own ? ", the old one kept as .old" : "");
                sv_note("Resumed '%s': your copy was %s, the host's was used%s", svdn.name, svdn.why == 1 ? "missing" : svdn.why == 2 ? "different" : "unusable", own ? " (yours kept as .old)" : "");
            }
            free(own);
        }
        if (!ok) sv_note("Resuming '%s': the host's copy could not be used - the load may fail", svdn.name);
        EnterCriticalSection(&cs);
        if (G.gen == gen) sv_release(o, gen, ok ? "the host's save is in place" : "no usable save from the host");
        LeaveCriticalSection(&cs);
        return;
    }
    if (f[0] == SV_FAIL) {
        SLOG("RESUME: the host has no save to send");
        sv_note("Resuming: the host could not send its save - the load may fail");
        svdn.on = 0;
        EnterCriticalSection(&cs);
        if (G.gen == gen) sv_release(o, gen, "the host has none to send");
        LeaveCriticalSection(&cs);
    }
}

static void sv_reset(void)   /* cs held: a new session (a hold is dropped with the session's queue) */
{
    SvMsg *m, *nx;
    free(svh.img);
    memset(&svh, 0, sizeof svh);
    for (m = svhold.h; m; m = nx) { nx = m->next; free(m); }
    memset(&svhold, 0, sizeof svhold);
    sve.on = 0;
}
