/* rsdiff.h - which shared bytes two copies of the game's save image disagree on, named, for the log.
 *
 * Why: a desync report says only which regions' hashes differ ("county 1, noble 2"), never which values, so a
 * player's logs could not tell what drifted (AllYourBases 2026-12-14: the same counties differed again within
 * 100 ticks after every repair). A joiner that takes the host's repair file holds both images of the same turn
 * end - the host's and its own - so it can list the differences before it loads the host's (resync.c, RS_DN_END).
 *
 * Pure: no game memory, no globals; resync.c fills an rsd_layout from the save table, the tests their own. */
#ifndef RSDIFF_H
#define RSDIFF_H
#include <stdio.h>
#include <string.h>

typedef struct {
    DWORD county, army, noble;   /* image offsets of record 0 of each table (17 x 0x300, 151 x 0x1a4, 6 x 0x160) */
    int nent;                    /* the save table: entry i is at image offset eoff[i], eptr[i] in the game, esz[i] bytes */
    const DWORD *eptr, *esz, *eoff;
} rsd_layout;

#define RSD_GRID 0x8000u         /* entry 0: the map grid, 64 x 64 cells of 8 bytes (cell = (y << 6) + x) */

/* Where an image offset is: "county 3 +0x1c4", "army 12 +0x10", "noble 2 +0x24", "map cell 5,9 +2",
 * else "entry 7 (0057c93c) +0x4". */
static void rsd_where(const rsd_layout *L, DWORD off, char *out, int cap)
{
    int i;
    if (off < RSD_GRID) { DWORD c = off / 8; snprintf(out, cap, "map cell %lu,%lu +%lu", c & 63, c >> 6, off % 8); return; }
    if (off >= L->county && off < L->county + 17 * 0x300) { snprintf(out, cap, "county %lu +0x%lx", (off - L->county) / 0x300, (off - L->county) % 0x300); return; }
    if (off >= L->army && off < L->army + 151 * 0x1a4) { snprintf(out, cap, "army %lu +0x%lx", (off - L->army) / 0x1a4, (off - L->army) % 0x1a4); return; }
    if (off >= L->noble && off < L->noble + 6 * 0x160) { snprintf(out, cap, "noble %lu +0x%lx", (off - L->noble) / 0x160, (off - L->noble) % 0x160); return; }
    for (i = 0; i < L->nent; i++)
        if (off >= L->eoff[i] && off < L->eoff[i] + L->esz[i]) { snprintf(out, cap, "entry %d (%08lx) +0x%lx", i, L->eptr[i] + (off - L->eoff[i]), off - L->eoff[i]); return; }
    snprintf(out, cap, "image +0x%lx", off);
}

/* The record (or entry) an offset belongs to, so a run never spans two of them: its start. */
static DWORD rsd_unit(const rsd_layout *L, DWORD off)
{
    int i;
    if (off < RSD_GRID) return off & ~7u;
    if (off >= L->county && off < L->county + 17 * 0x300) return off - (off - L->county) % 0x300;
    if (off >= L->army && off < L->army + 151 * 0x1a4) return off - (off - L->army) % 0x1a4;
    if (off >= L->noble && off < L->noble + 6 * 0x160) return off - (off - L->noble) % 0x160;
    for (i = 0; i < L->nent; i++) if (off >= L->eoff[i] && off < L->eoff[i] + L->esz[i]) return L->eoff[i];
    return 0;
}

/* Does byte k differ in what the peers share? mask (resync.c rs_mask): 0 shared, 2 shared but bits 0x61 local,
 * 1 and 3 local (each peer keeps its own). */
static int rsd_differs(const BYTE *a, const BYTE *b, const BYTE *mask, DWORD k)
{
    BYTE m = mask ? mask[k] : 0;
    if (m == 1 || m == 3) return 0;
    return m == 2 ? ((a[k] ^ b[k]) & ~0x61) != 0 : a[k] != b[k];
}

/* Calls line() with up to max lines, one per run of differing bytes (bytes at most 3 apart within one record join
 * a run): "county 1 +0x1c4 (2 bytes): host 0a 00, ours 09 00" (at most 8 bytes shown); a last line says how many
 * runs were left out. Returns the number of differing bytes. host / ours: the two images, n bytes each. */
static DWORD rsd_list(const rsd_layout *L, const BYTE *host, const BYTE *ours, const BYTE *mask, DWORD n, int max,
                      void (*line)(void *ctx, const char *text), void *ctx)
{
    DWORD k = 0, bytes = 0;
    int runs = 0;
    while (k < n) {
        DWORD s, e, j, u;
        char where[64], text[200];
        int p;
        if (!rsd_differs(host, ours, mask, k)) { k++; continue; }
        s = e = k; u = rsd_unit(L, k);
        for (j = k + 1; j < n && j <= e + 3 && rsd_unit(L, j) == u; j++)
            if (rsd_differs(host, ours, mask, j)) e = j;
        for (j = s; j <= e; j++) bytes += rsd_differs(host, ours, mask, j);
        if (runs++ < max && line) {
            rsd_where(L, s, where, sizeof where);
            p = snprintf(text, sizeof text, "%s (%lu byte%s): host", where, e - s + 1, e > s ? "s" : "");
            for (j = s; j <= e && j < s + 8; j++) p += snprintf(text + p, sizeof text - p, " %02x", host[j]);
            p += snprintf(text + p, sizeof text - p, "%s, ours", e - s >= 8 ? " ..." : "");
            for (j = s; j <= e && j < s + 8; j++) p += snprintf(text + p, sizeof text - p, " %02x", ours[j]);
            if (e - s >= 8) snprintf(text + p, sizeof text - p, " ...");
            line(ctx, text);
        }
        k = e + 1;
    }
    if (runs > max && line) {
        char text[96];
        snprintf(text, sizeof text, "... and %d more run(s) not listed", runs - max);
        line(ctx, text);
    }
    return bytes;
}
#endif
