/* t_rsdiff.c - the joiner's list of what the host's repair file and its own copy disagree on
 * (multiplayer/dplayx/rsdiff.h, logged by resync.c as "RESYNC differ:"). Our own code. Included from tests.c. */
#include "../multiplayer/dplayx/rsdiff.h"

/* A small save image: entry 0 the map grid, then the counties, the nobles, one 16-byte entry and the armies */
#define TRD_COUNTY RSD_GRID
#define TRD_NOBLE (TRD_COUNTY + 17 * 0x300)
#define TRD_ONE (TRD_NOBLE + 6 * 0x160)
#define TRD_ARMY (TRD_ONE + 16)
#define TRD_N (TRD_ARMY + 151 * 0x1a4)
static const DWORD trd_ptr[5] = { 0x522f90, 0x53f9b0, 0x57bf00, 0x57c93c, 0x52f0b0 };
static const DWORD trd_sz[5] = { RSD_GRID, 17 * 0x300, 6 * 0x160, 16, 151 * 0x1a4 };
static const DWORD trd_off[5] = { 0, TRD_COUNTY, TRD_NOBLE, TRD_ONE, TRD_ARMY };
static const rsd_layout trd_L = { TRD_COUNTY, TRD_ARMY, TRD_NOBLE, 5, trd_ptr, trd_sz, trd_off };
static BYTE *trd_host, *trd_ours, *trd_mask;   // (on the heap: the test host must stay below the game's image at 0x400000)
static char trd_lines[8][200];
static int trd_n;
static void trd_line(void *ctx, const char *t) { (void)ctx; if (trd_n < 8) lstrcpynA(trd_lines[trd_n], t, 200); trd_n++; }
static DWORD trd_list(int max) { trd_n = 0; return rsd_list(&trd_L, trd_host, trd_ours, trd_mask, TRD_N, max, trd_line, NULL); }
static void trd_clear(void)
{
	if (!trd_host) { trd_host = calloc(TRD_N, 1); trd_ours = calloc(TRD_N, 1); trd_mask = calloc(TRD_N, 1); }
	memset(trd_host, 0, TRD_N); memset(trd_ours, 0, TRD_N); memset(trd_mask, 0, TRD_N);
}

TEST(rsdiff_names_the_values_that_differ)
{
	char w[64];
	trd_clear();
	CHECK_EQ(trd_list(40), 0); CHECK_EQ(trd_n, 0);   // (the same: no lines)
	trd_host[TRD_COUNTY + 0x300 + 0x1c4] = 0x0a; trd_ours[TRD_COUNTY + 0x300 + 0x1c4] = 0x09;   // county 1: one value, 2 bytes apart
	trd_host[TRD_COUNTY + 0x300 + 0x1c6] = 0x01;
	trd_host[TRD_NOBLE + 2 * 0x160 + 0x24] = 0x64;                                               // noble 2
	CHECK_EQ(trd_list(40), 3); CHECK_EQ(trd_n, 2);
	CHECK(!strcmp(trd_lines[0], "county 1 +0x1c4 (3 bytes): host 0a 00 01, ours 09 00 00"));
	CHECK(!strcmp(trd_lines[1], "noble 2 +0x24 (1 byte): host 64, ours 00"));
	rsd_where(&trd_L, (9 * 64 + 5) * 8 + 2, w, sizeof w); CHECK(!strcmp(w, "map cell 5,9 +2"));
	rsd_where(&trd_L, TRD_ONE + 4, w, sizeof w); CHECK(!strcmp(w, "entry 3 (0057c940) +0x4"));
	rsd_where(&trd_L, TRD_ARMY + 12 * 0x1a4 + 0x10, w, sizeof w); CHECK(!strcmp(w, "army 12 +0x10"));
}

TEST(rsdiff_leaves_out_local_bytes_and_keeps_runs_in_one_record)
{
	trd_clear();
	trd_host[TRD_ONE] = 5; trd_mask[TRD_ONE] = 1;          // a local value (each peer keeps its own)
	trd_host[TRD_ONE + 1] = 5; trd_mask[TRD_ONE + 1] = 3;
	trd_host[2] = 0x61; trd_mask[2] = 2;                     // a grid byte's local bits only
	CHECK_EQ(trd_list(40), 0);
	trd_host[2] = 0x63;                                      // and one shared bit
	CHECK_EQ(trd_list(40), 1); CHECK(!strcmp(trd_lines[0], "map cell 0,0 +2 (1 byte): host 63, ours 00"));
	trd_clear();
	trd_host[TRD_COUNTY + 2 * 0x300 - 1] = 1; trd_host[TRD_COUNTY + 2 * 0x300] = 2;   // the last byte of county 1, the first of county 2
	CHECK_EQ(trd_list(40), 2); CHECK_EQ(trd_n, 2);
	CHECK(!strcmp(trd_lines[0], "county 1 +0x2ff (1 byte): host 01, ours 00"));
	CHECK(!strcmp(trd_lines[1], "county 2 +0x0 (1 byte): host 02, ours 00"));
	for (int i = 0; i < 20; i++) trd_host[TRD_ARMY + i * 0x1a4] = 3;   // more runs than lines: the rest counted
	CHECK_EQ(trd_list(4), 22); CHECK_EQ(trd_n, 5);
	CHECK(!strcmp(trd_lines[4], "... and 18 more run(s) not listed"));
	trd_clear();
	memset(trd_host + TRD_ARMY + 0x1a4, 7, 12);              // a long run: 8 bytes shown
	CHECK_EQ(trd_list(40), 12);
	CHECK(!strcmp(trd_lines[0], "army 1 +0x0 (12 bytes): host 07 07 07 07 07 07 07 07 ..., ours 00 00 00 00 00 00 00 00 ..."));
}
