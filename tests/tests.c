/* tests.c - the test DLL: the patch's own source and the tests, in one file so the tests can call its static
 * functions. Our own code. Built and run by tests\run.ps1 (host.c loads it).
 *
 * The patch's DllMain (its start-up: settings, hooks into the game) is renamed away and never runs: a test sets
 * up only what it needs. The shipped DLL is built from hd\lords2hd.c alone and is not changed by any of this. */
#define DllMain l2hd_DllMain_off
/* The patch finds the game's exe (its PE headers, the import table) with GetModuleHandleA(NULL). In the tests that
 * is the host; while a game exe is copied into the fake memory (t_hooks.c) it answers that copy instead. */
#define COBJMACROS                  /* (as the patch's source sets it before its own windows.h) */
#include <windows.h>
static HMODULE t_gameModule;
static HMODULE WINAPI t_GetModuleHandleA(LPCSTR name) { return !name && t_gameModule ? t_gameModule : GetModuleHandleA(name); }
#define GetModuleHandleA t_GetModuleHandleA
#include "../hd/lords2hd.c"
#include "out/tramps.h"
#include "t.h"
#include "game_mem.h"
#include <shellapi.h>

static BYTE *t_gameLo, *t_gameHi;   // the game's address range the host provides (fake game memory)
static char t_root[MAX_PATH];       // this run's temp folder
static char t_exeDir[MAX_PATH];     // where the test DLL is (and l2pak.exe)

/* ---- helpers for tests ---- */
static void t_path(char *out, size_t n, const char *rel) { snprintf(out, n, "%s\\%s", g_gameDir, rel); }
static void t_mkdirs(const char *path)   // every folder of path (up to its last backslash)
{
	char p[MAX_PATH];
	lstrcpynA(p, path, sizeof p);
	for (char *c = p + 3; *c; c++) if (*c == '\\') { *c = 0; CreateDirectoryA(p, NULL); *c = '\\'; }
}
static BOOL t_write(const char *rel, const void *data, size_t n)   // a file under the test's game folder
{
	char p[MAX_PATH];
	t_path(p, sizeof p, rel);
	t_mkdirs(p);
	FILE *f = fopen(p, "wb");
	if (!f) return FALSE;
	BOOL ok = fwrite(data, 1, n, f) == n;
	fclose(f);
	return ok;
}
static unsigned t_rand_state = 12345;
static unsigned t_rand(void) { t_rand_state = t_rand_state * 1103515245u + 12345u; return t_rand_state >> 8; }
static void t_rmtree(const char *dir)
{
	char from[MAX_PATH + 2] = { 0 };
	lstrcpynA(from, dir, MAX_PATH);
	SHFILEOPSTRUCTA op = { 0 };
	op.wFunc = FO_DELETE; op.pFrom = from; op.fFlags = FOF_NO_UI;
	SHFileOperationA(&op);
}
/* Runs a program, returns its exit code (-1 if it couldn't start). */
static int t_exec(const char *cmd)
{
	char line[1024];
	lstrcpynA(line, cmd, sizeof line);
	STARTUPINFOA si = { sizeof si };
	PROCESS_INFORMATION pi;
	if (!CreateProcessA(NULL, line, NULL, NULL, FALSE, CREATE_NO_WINDOW, NULL, NULL, &si, &pi)) return -1;
	WaitForSingleObject(pi.hProcess, 60000);
	DWORD code = (DWORD)-1;
	GetExitCodeProcess(pi.hProcess, &code);
	CloseHandle(pi.hProcess); CloseHandle(pi.hThread);
	return (int)code;
}

/* Before each test: fake game memory cleared, a fresh game folder, the patch's file state forgotten. */
static void t_reset(void)
{
	memset(t_gameLo, 0, t_gameHi - t_gameLo);
	snprintf(g_gameDir, sizeof g_gameDir, "%s\\%s", t_root, t_current);
	CreateDirectoryA(g_gameDir, NULL);
	snprintf(g_iniPath, sizeof g_iniPath, "%s\\lords2hd.ini", g_gameDir);
	free(g_pak); g_pak = NULL; g_pakN = 0; g_pakPath[0] = 0;
	hv_free_file(); g_hv.smk = NULL; g_hv.dest = NULL; InterlockedExchange(&g_hv.on, 0);
	g_hdVideos = TRUE;
	g_modN = g_modFileN = 0; g_modHash = 0; maps_free();   // (no mods: t_mods.c sets them up itself)
	g_off = 0; g_frameW = GAME_W; g_frameH = GAME_H; g_extra = 0; g_winShift = 0;   // (4:3: a widescreen hook test left its frame)
	t_rand_state = 12345;
	t_battle_reset();
}

/* A settings row's value; TRUE: a change waits for the next start (the window marks it with a *). */
static BOOL t_value_waits(int i, char *v, int n) { BOOL r; menu_value(i, v, n, &r); return r; }
#include "t_core.c"
#include "t_battle.c"
#include "t_lanes.c"      /* (after t_battle.c: its stand-in formation step) */
#include "t_chokequeue.c"
#include "t_mopup.c"
#include "t_mpcontrols.c"
#include "t_mplobby.c"     /* (after t_mpcontrols.c) */
#include "t_ai.c"
#include "t_orders.c"
#include "t_campaign.c"
#include "t_saves.c"      /* (after t_battle.c: its stand-in for dplayx's rules) */
#include "t_lists.c"      /* (the map list and the save lists by wheel and page keys) */
#include "t_alerts.c"
#include "t_countylooks.c"
#include "t_settings.c"
#include "t_profiles.c"      /* (after t_settings.c: its helpers) */
#include "t_hostmods.c"      /* (after t_settings.c: its helpers) */
#include "t_iniupdate.c"   /* (after t_settings.c: its helpers) */
#include "t_input.c"
#include "t_qty.c"
#include "t_hooks.c"
#include "t_panel.c"
#include "t_text.c"
#include "t_astar.c"
#include "t_groupspeed.c"
#include "t_siegeai.c"
#include "t_catstop.c"     /* (after t_groupspeed.c: its stand-in mover) */
#include "t_enginewait.c"
#include "t_catapults.c"
#include "t_moatmud.c"
#include "t_controls.c"
#include "t_armybar.c"
#include "t_battlespeed.c"
#include "t_mopuparchers.c"   /* (after t_hooks.c: its setting test installs the hooks) */
#include "t_runasadmin.c"
#include "t_rsdiff.c"
#include "t_morefigures.c"    /* (after t_hooks.c: its install test uses its helpers) */
#include "t_scene.c"
#include "t_county.c"         /* (after t_settings.c: its helpers) */
#include "t_town.c"
#include "t_retreat.c"        /* (after t_hooks.c: its setting test installs the hooks) */
#include "t_screenfix.c"      /* (after t_hooks.c: its install test uses its helpers) */
#include "t_mods.c"           /* (after t_hooks.c: its install test uses its helpers) */
#include "t_weblink.c"
#include "t_smallfixes.c"
#include "t_crest.c"
#include "t_record.c"         /* (after t_hooks.c and t_settings.c: their helpers; last: its install tests
                               *  fragment the 32-bit test process further, and the mods tests need big blocks) */
#include "t_captains.c"       /* (after t_record.c: its made-up armies) */

__declspec(dllexport) int run_tests(const char *filter, void *gameLo, void *gameHi)
{
	t_gameLo = gameLo; t_gameHi = gameHi;
	HMODULE me = NULL;
	GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCSTR)run_tests, &me);
	GetModuleFileNameA(me, t_exeDir, sizeof t_exeDir);
	char *slash = strrchr(t_exeDir, '\\');
	if (slash) *slash = 0;
	char tmp[MAX_PATH];
	GetTempPathA(sizeof tmp, tmp);
	snprintf(t_root, sizeof t_root, "%sl2hd-tests-%lu", tmp, GetCurrentProcessId());
	t_rmtree(t_root);          // (a failed run's, with the same process number)
	CreateDirectoryA(t_root, NULL);
	snprintf(g_logPath, sizeof g_logPath, "%s\\lords2hd.log", t_root);   // the patch's log lines, for a failing test
	InitializeCriticalSection(&g_lock);
	InitializeCriticalSection(&g_composeLock);
	InitializeCriticalSection(&g_recentLock);
	o_mmioOpenA = mmioOpenA;   // (the patch hooks it in the game; here the plain one)
	int failed = t_run(filter);
	if (failed) printf("the patch's log of this run: %s\n", g_logPath);
	else { Sleep(200); t_rmtree(t_root); }   // (let the video read-ahead threads close their files)
	return failed;
}
