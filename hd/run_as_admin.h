/* run_as_admin.h - Run as administrator off: Steam's copy of the game restarts as the player. Included by lords2hd.c
 * (before DllMain: it uses logf_, code_put and known_build).
 *
 * Steam's install script for the game sets Windows compatibility settings for Lords2.exe that ask for administrator
 * rights: RUNASADMIN, and WINXPSP3 (Windows XP mode needs them too). Steam writes them again before each launch, so a
 * player clicks Yes on a Windows prompt and the whole game, multiplayer included, runs as administrator.
 *
 * Only for Steam's copy, and only when the player turns Run as administrator off ([Display] RunAsAdmin=0; the shipped
 * ini says why). Then an elevated start doesn't run the game: DllMain points the exe's entry point at da_entry, so not
 * one instruction of the game's own code (its C runtime included) runs elevated. da_entry:
 * - takes the two settings out of the exe's compatibility entries, keeping the old values (Windows would ask for
 *   administrator rights again while they are there; Steam writes them again at its next launch anyway). When a
 *   standard account typed an administrator's password, the player's own entry too (da_find_player): this copy runs
 *   as the administrator, the restarted game as the player. If one can't be changed, there's no restart;
 * - offers the restart (DA_OFFER: a few bytes in memory that the new copy claims with its process id);
 * - asks Explorer to start the game, as a double-click on Lords2.exe would (the documented way to start a program
 *   as the desktop's own account from an administrator's: IShellDispatch2::ShellExecute on the desktop's folder view);
 * - waits for the new copy to claim the offer, then for the game to end: Steam's launcher waits for this process, so
 *   Steam keeps showing the game as running.
 * Not when the player can't write to the game's folder (a library in Program Files, say): Windows would put the
 * restarted game's saves and settings in the player's VirtualStore folder, where the game started as administrator
 * doesn't look, and Run as administrator couldn't be turned back on from the game. That game runs as administrator.
 * The new copy, a Steam one, loads Steam's overlay itself before its entry point (with SteamGameId set: Explorer's
 * environment doesn't have Steam's variables). Nothing is written into another process.
 * It never restarts twice: the restarted copy doesn't restart (it took the offer), and an elevated start while the
 * offer exists says the game is running. If the new copy doesn't come, the entries go back as they were and the game
 * starts as administrator with the patch working, as with RunAsAdmin=1. */

#include <shlobj.h>
#include <exdisp.h>
#include <shldisp.h>
#include <tlhelp32.h>
#include <sddl.h>

static void mod_start(void);   // lords2hd.c: the patch's setup
static void link_run(void);    // weblink.h: the map of a web link this copy was started with (none: nothing)
static BOOL g_linkLater;       // weblink.h: da_entry_overlay runs it, then the patch's setup

#define DA_STEAM_APPID L"397350"              // Lords of the Realm II on Steam
#define DA_OFFER L"Local\\Lords2HD-RunAsAdmin"  // the administrator copy's offer, while it restarts the game and waits
#define DA_WAIT_MS 60000                      // for the new copy to take it (Explorer may be slow to start it)

enum { DROP_SAME, DROP_CHANGED, DROP_EMPTY };
static const WCHAR *const kAdminLayers[] = { L"RUNASADMIN", L"WINXPSP3" };

/* A compatibility entry's layers without the ones asking for administrator rights. A leading "~" or "$" (Windows'
 * markers) is kept; with no layer left the entry should go (DROP_EMPTY). DROP_SAME: out is the input unchanged. */
static int admin_layers_drop(const WCHAR *in, WCHAR *out, int cap)
{
	int len = (int)wcslen(in);
	if (cap <= 0) return DROP_SAME;
	out[0] = 0;
	if (len >= cap) return DROP_SAME;
	int n = 0, layers = 0;
	BOOL dropped = FALSE;
	for (const WCHAR *p = in; *p;) {
		while (*p == L' ' || *p == L'\t') p++;
		const WCHAR *t = p;
		while (*p && *p != L' ' && *p != L'\t') p++;
		int tl = (int)(p - t);
		if (!tl) break;
		BOOL admin = FALSE;
		for (int i = 0; i < (int)(sizeof kAdminLayers / sizeof *kAdminLayers); i++)
			if ((int)wcslen(kAdminLayers[i]) == tl && !_wcsnicmp(t, kAdminLayers[i], tl)) admin = TRUE;
		if (admin) { dropped = TRUE; continue; }
		if (!(tl == 1 && (*t == L'~' || *t == L'$'))) layers++;
		if (n) out[n++] = L' ';
		memcpy(out + n, t, tl * sizeof *t);
		n += tl;
	}
	out[n] = 0;
	if (!dropped) { memcpy(out, in, (len + 1) * sizeof *in); return DROP_SAME; }
	if (!layers) { out[0] = 0; return DROP_EMPTY; }
	return DROP_CHANGED;
}

/* The Steam copy of the game: its exe is in a Steam library. */
static BOOL steam_copy(const WCHAR *exe)
{
	WCHAR low[MAX_PATH];
	lstrcpynW(low, exe, MAX_PATH);
	CharLowerW(low);
	return wcsstr(low, L"\\steamapps\\common\\") != NULL;
}

/* What a start does. DA_ALREADY_RUNNING: an administrator copy is waiting for the game (busy: the offer exists). */
enum { DA_NOTHING, DA_RESTART, DA_ALREADY_RUNNING };
static int da_plan(BOOL elevated, BOOL setting, BOOL steam, BOOL restarted, BOOL busy)
{
	if (!elevated || !setting || !steam || restarted) return DA_NOTHING;
	return busy ? DA_ALREADY_RUNNING : DA_RESTART;
}

static BOOL process_elevated(HANDLE proc)
{
	HANDLE t;
	TOKEN_ELEVATION e = { 0 };
	DWORD got;
	if (!OpenProcessToken(proc, TOKEN_QUERY, &t)) return FALSE;
	BOOL ok = GetTokenInformation(t, TokenElevation, &e, sizeof e, &got);
	CloseHandle(t);
	return ok && e.TokenIsElevated;
}

static WCHAR g_daExe[MAX_PATH];
static BYTE *g_daEntry, g_daEntrySaved[5];

/* The offer: a LONG, 0 until the new copy writes its process id in it. An administrator's objects are closed to the
 * player's programs, so it says who may open it: everyone, and programs of any integrity level. */
static volatile LONG *da_offer(const WCHAR *name, HANDLE *h)
{
	SECURITY_ATTRIBUTES sa = { sizeof sa, NULL, FALSE };
	ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:(A;;GA;;;WD)S:(ML;;NW;;;LW)", SDDL_REVISION_1,
		&sa.lpSecurityDescriptor, NULL);
	*h = CreateFileMappingW(INVALID_HANDLE_VALUE, &sa, PAGE_READWRITE, 0, sizeof(LONG), name);
	DWORD err = GetLastError();
	if (sa.lpSecurityDescriptor) LocalFree(sa.lpSecurityDescriptor);
	if (!*h) return NULL;
	if (err == ERROR_ALREADY_EXISTS) { CloseHandle(*h); *h = NULL; SetLastError(err); return NULL; }
	volatile LONG *slot = MapViewOfFile(*h, FILE_MAP_WRITE, 0, 0, sizeof(LONG));
	if (!slot) { CloseHandle(*h); *h = NULL; }
	return slot;
}
static void da_close_offer(volatile LONG *slot, HANDLE h)
{
	if (slot) UnmapViewOfFile((void *)slot);
	if (h) CloseHandle(h);
}
/* A starting copy: TRUE = it is the restarted one (it took the offer). */
static BOOL da_take_offer(const WCHAR *name)
{
	HANDLE h = OpenFileMappingW(FILE_MAP_WRITE, FALSE, name);
	if (!h) return FALSE;
	volatile LONG *slot = MapViewOfFile(h, FILE_MAP_WRITE, 0, 0, sizeof(LONG));
	BOOL took = slot && InterlockedCompareExchange(slot, (LONG)GetCurrentProcessId(), 0) == 0;
	if (slot) UnmapViewOfFile((void *)slot);
	CloseHandle(h);
	return took;
}
/* The administrator copy: the new copy's process id, or 0 if none took the offer in time (then none can any more). */
static DWORD da_wait_taken(volatile LONG *slot, DWORD ms)
{
	for (DWORD waited = 0;; waited += 50) {
		LONG pid = InterlockedCompareExchange(slot, 0, 0);
		if (pid && pid != -1) return (DWORD)pid;
		if (waited >= ms) break;
		Sleep(50);
	}
	LONG pid = InterlockedCompareExchange(slot, -1, 0);   // closed: a copy that comes later isn't the restarted one
	return pid && pid != -1 ? (DWORD)pid : 0;
}
/* A starting copy: an administrator copy is waiting for the game. */
static BOOL da_busy(const WCHAR *name)
{
	HANDLE h = OpenFileMappingW(FILE_MAP_READ, FALSE, name);
	if (h) { CloseHandle(h); return TRUE; }
	return GetLastError() == ERROR_ACCESS_DENIED;   // there, but not ours to open
}

/* The exe's compatibility entries without the administrator layers: the account's own, the computer's (both registry
 * views: Steam, a 32-bit program, writes the 32-bit one), and the player's own when the administrator is another
 * account (da_set_player_key). The old values are kept for da_restore_layers. */
static const struct { HKEY root; REGSAM view; const char *name; } kDaKeys[] = {
	{ HKEY_CURRENT_USER, 0, "the account's" },
	{ HKEY_LOCAL_MACHINE, KEY_WOW64_32KEY, "the computer's (32-bit)" },
	{ HKEY_LOCAL_MACHINE, KEY_WOW64_64KEY, "the computer's (64-bit)" },
};
#define DA_KEYS ((int)(sizeof kDaKeys / sizeof *kDaKeys))
#define DA_SLOTS (DA_KEYS + 1)   // (the last: the player's)
static struct { BOOL changed; WCHAR name[MAX_PATH + 1], data[512]; } g_daSaved[DA_SLOTS];
static WCHAR g_daSavedKey[128];
static HKEY g_daPlayerRoot;           // the player's registry, when the administrator is another account: HKEY_USERS,
static WCHAR g_daPlayerPrefix[128];   // under the player's SID (NULL root: the administrator is the player)
static BOOL g_daLayersFailed;         // an entry that asks for administrator rights couldn't be changed
static void da_set_player_key(HKEY root, const WCHAR *prefix)
{
	g_daPlayerRoot = root;
	lstrcpynW(g_daPlayerPrefix, prefix ? prefix : L"", 128);
}
static BOOL da_layers_failed(void) { return g_daLayersFailed; }
/* The player's registry under HKEY_USERS (their SID), when the administrator (admin) is another account than the
 * player (player: Explorer's). FALSE = the same account: its own registry is HKEY_CURRENT_USER. */
static BOOL da_player_prefix(PSID admin, PSID player, WCHAR *out, int cap)
{
	WCHAR *str = NULL;
	if (EqualSid(admin, player) || !ConvertSidToStringSidW(player, &str)) return FALSE;
	lstrcpynW(out, str, cap);
	LocalFree(str);
	return TRUE;
}
static const char *da_layers_name(int k) { return k < DA_KEYS ? kDaKeys[k].name : "the player's"; }
static LONG da_open_layers(int k, const WCHAR *subkey, REGSAM access, HKEY *h)
{
	if (k < DA_KEYS) return RegOpenKeyExW(kDaKeys[k].root, subkey, 0, access | kDaKeys[k].view, h);
	if (!g_daPlayerRoot) return ERROR_FILE_NOT_FOUND;
	WCHAR path[256];
	_snwprintf(path, 256, L"%ls\\%ls", g_daPlayerPrefix, subkey);
	path[255] = 0;
	return RegOpenKeyExW(g_daPlayerRoot, path, 0, access, h);
}
static int da_clear_layers_at(const WCHAR *subkey)
{
	int changed = 0;
	lstrcpynW(g_daSavedKey, subkey, 128);
	g_daLayersFailed = FALSE;
	for (int k = 0; k < DA_SLOTS; k++) {
		g_daSaved[k].changed = FALSE;
		HKEY h;
		LONG o = da_open_layers(k, subkey, KEY_QUERY_VALUE | KEY_SET_VALUE, &h);
		if (o != ERROR_SUCCESS) {
			if (k == DA_KEYS && g_daPlayerRoot && o != ERROR_FILE_NOT_FOUND) {   // (Steam's entry may be there)
				g_daLayersFailed = TRUE;
				logf_("RunAsAdmin: couldn't open the player's compatibility entries (error %ld)", o);
			}
			continue;
		}
		for (DWORD i = 0;; i++) {
			WCHAR name[MAX_PATH + 1], data[512], out[512];
			DWORD nl = MAX_PATH + 1, dl = sizeof data - sizeof *data, type;
			LONG r = RegEnumValueW(h, i, name, &nl, NULL, &type, (BYTE *)data, &dl);
			if (r == ERROR_NO_MORE_ITEMS) break;
			if (r != ERROR_SUCCESS || type != REG_SZ || lstrcmpiW(name, g_daExe)) continue;
			data[dl / sizeof *data] = 0;
			int d = admin_layers_drop(data, out, 512);
			if (d == DROP_SAME) { logf_("RunAsAdmin: %s compatibility entry for the game: \"%ls\", kept", da_layers_name(k), data); continue; }
			LONG w = d == DROP_EMPTY ? RegDeleteValueW(h, name)
				: RegSetValueExW(h, name, 0, REG_SZ, (const BYTE *)out, (DWORD)((wcslen(out) + 1) * sizeof *out));
			logf_("RunAsAdmin: %s compatibility entry for the game: \"%ls\" -> %s%ls%s%s", da_layers_name(k), data,
				d == DROP_EMPTY ? "removed" : "\"", d == DROP_EMPTY ? L"" : out, d == DROP_EMPTY ? "" : "\"",
				w == ERROR_SUCCESS ? "" : " (FAILED to write)");
			if (w != ERROR_SUCCESS) g_daLayersFailed = TRUE;
			else {
				g_daSaved[k].changed = TRUE;
				lstrcpyW(g_daSaved[k].name, name);
				lstrcpyW(g_daSaved[k].data, data);
				changed++;
			}
			if (d == DROP_EMPTY && w == ERROR_SUCCESS) i--;   // (the next value moved into this index)
		}
		RegCloseKey(h);
	}
	return changed;
}
static int da_clear_layers(void) { return da_clear_layers_at(L"Software\\Microsoft\\Windows NT\\CurrentVersion\\AppCompatFlags\\Layers"); }
/* The entries as they were before da_clear_layers: the restart failed, and the game runs as administrator. */
static void da_restore_layers(void)
{
	for (int k = 0; k < DA_SLOTS; k++) {
		if (!g_daSaved[k].changed) continue;
		g_daSaved[k].changed = FALSE;
		HKEY h;
		LONG w = da_open_layers(k, g_daSavedKey, KEY_SET_VALUE, &h);
		if (w == ERROR_SUCCESS) {
			w = RegSetValueExW(h, g_daSaved[k].name, 0, REG_SZ, (const BYTE *)g_daSaved[k].data,
				(DWORD)((wcslen(g_daSaved[k].data) + 1) * sizeof(WCHAR)));
			RegCloseKey(h);
		}
		logf_("RunAsAdmin: %s compatibility entry for the game put back: \"%ls\"%s", da_layers_name(k), g_daSaved[k].data,
			w == ERROR_SUCCESS ? "" : " (FAILED to write)");
	}
}

/* Steam's folder, for its overlay DLL. (HKLM: the DLL is 32-bit, so it reads the 32-bit view, where Steam keeps it.) */
static BOOL da_steam_dir(WCHAR *dir, DWORD cap)
{
	DWORD n = cap * sizeof *dir;
	if (RegGetValueW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", L"SteamPath", RRF_RT_REG_SZ, NULL, dir, &n) != ERROR_SUCCESS) {
		n = cap * sizeof *dir;
		if (RegGetValueW(HKEY_LOCAL_MACHINE, L"Software\\Valve\\Steam", L"InstallPath", RRF_RT_REG_SZ,
				NULL, dir, &n) != ERROR_SUCCESS) return FALSE;
	}
	for (WCHAR *p = dir; *p; p++) if (*p == L'/') *p = L'\\';
	return TRUE;
}

/* Steam's overlay DLLs, in load order, and the ones of them in Steam's folder: only those are loaded. */
static const WCHAR *const kOverlayDlls[] = { L"steamclient.dll", L"GameOverlayRenderer.dll" };
#define OVERLAY_DLLS ((int)(sizeof kOverlayDlls / sizeof *kOverlayDlls))
static int da_overlay_dlls(const WCHAR *steamDir, WCHAR out[][MAX_PATH])
{
	int n = 0;
	for (int i = 0; i < OVERLAY_DLLS; i++) {
		WCHAR p[MAX_PATH];
		_snwprintf(p, MAX_PATH, L"%ls\\%ls", steamDir, kOverlayDlls[i]);
		p[MAX_PATH - 1] = 0;
		if (GetFileAttributesW(p) != INVALID_FILE_ATTRIBUTES) lstrcpynW(out[n++], p, MAX_PATH);
		else logf_("RunAsAdmin: Steam's %ls isn't in %ls: not loaded", kOverlayDlls[i], steamDir);
	}
	return n;
}

/* Loads one of Steam's DLLs by its full path, and the DLLs it needs from its own folder (steamclient.dll needs
 * tier0_s.dll and vstdlib_s.dll, which aren't where Windows looks for this game). NULL = not loaded (GetLastError). */
static HMODULE da_load(const WCHAR *path) { return LoadLibraryExW(path, NULL, LOAD_WITH_ALTERED_SEARCH_PATH); }

/* Whether the account of imp (an identification token) has the access want to path, as its permissions stand. */
static BOOL da_may(HANDLE imp, const WCHAR *path, DWORD want)
{
	const SECURITY_INFORMATION si = OWNER_SECURITY_INFORMATION | GROUP_SECURITY_INFORMATION | DACL_SECURITY_INFORMATION
		| LABEL_SECURITY_INFORMATION;
	DWORD need = 0;
	GetFileSecurityW(path, si, NULL, 0, &need);
	PSECURITY_DESCRIPTOR sd = need ? LocalAlloc(LPTR, need) : NULL;
	BOOL ok = FALSE;
	if (sd && GetFileSecurityW(path, si, sd, need, &need)) {
		GENERIC_MAPPING map = { FILE_GENERIC_READ, FILE_GENERIC_WRITE, FILE_GENERIC_EXECUTE, FILE_ALL_ACCESS };
		PRIVILEGE_SET ps;
		DWORD psLen = sizeof ps, granted = 0;
		MapGenericMask(&want, &map);
		if (!AccessCheck(sd, imp, want, &map, &ps, &psLen, &granted, &ok)) ok = FALSE;
	}
	LocalFree(sd);
	return ok;
}

/* Whether the account of token (a process's) can create files in the game's folder dir and change its lords2hd.ini.
 * Without that, Windows would quietly move what the restarted game writes there (saves, settings, the log) to the
 * player's VirtualStore, where a game started as administrator doesn't look. */
static BOOL da_can_write(HANDLE token, const WCHAR *dir)
{
	HANDLE imp = NULL;
	if (!DuplicateToken(token, SecurityIdentification, &imp)) return FALSE;
	WCHAR ini[MAX_PATH];
	_snwprintf(ini, MAX_PATH, L"%ls\\lords2hd.ini", dir);
	ini[MAX_PATH - 1] = 0;
	BOOL ok = da_may(imp, dir, FILE_ADD_FILE)
		&& (GetFileAttributesW(ini) == INVALID_FILE_ATTRIBUTES || da_may(imp, ini, FILE_WRITE_DATA));
	CloseHandle(imp);
	return ok;
}

/* The arguments in a command line: what follows the program's name. */
static const WCHAR *da_args(const WCHAR *cmd)
{
	if (*cmd == L'"') { cmd++; while (*cmd && *cmd != L'"') cmd++; if (*cmd) cmd++; }
	else while (*cmd && *cmd != L' ' && *cmd != L'\t') cmd++;
	while (*cmd == L' ' || *cmd == L'\t') cmd++;
	return cmd;
}

/* Starts the game again through Explorer: the desktop's folder view starts it, as a double-click would, so it runs as
 * the desktop's own account. (oleaut32 is loaded here, not linked: only this needs it.) */
static const GUID kDaClsidShellWindows = { 0x9BA05972, 0xF6A8, 0x11CF, { 0xA4, 0x42, 0x00, 0xA0, 0xC9, 0x0A, 0x8F, 0x39 } };
static const GUID kDaIidShellWindows = { 0x85CB6900, 0x4D95, 0x11CF, { 0x96, 0x0C, 0x00, 0x80, 0xC7, 0xF4, 0xEE, 0x85 } };
static const GUID kDaIidServiceProvider = { 0x6D5140C1, 0x7436, 0x11CE, { 0x80, 0x34, 0x00, 0xAA, 0x00, 0x60, 0x09, 0xFA } };
static const GUID kDaSidTopLevelBrowser = { 0x4C96BE40, 0x915C, 0x11CF, { 0x99, 0xD3, 0x00, 0xAA, 0x00, 0x4A, 0xE8, 0x37 } };
static const GUID kDaIidShellBrowser = { 0x000214E2, 0x0000, 0x0000, { 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46 } };
static const GUID kDaIidDispatch = { 0x00020400, 0x0000, 0x0000, { 0xC0, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x46 } };
static const GUID kDaIidFolderViewDual = { 0xE7A1AF80, 0x4D96, 0x11CF, { 0x96, 0x0C, 0x00, 0x80, 0xC7, 0xF4, 0xEE, 0x85 } };
static const GUID kDaIidShellDispatch2 = { 0xA4C6892C, 0x3BA9, 0x11D2, { 0x9D, 0xEA, 0x00, 0xC0, 0x4F, 0xB1, 0x61, 0x62 } };
static HRESULT da_explorer_start(const WCHAR *exe, const WCHAR *args, const WCHAR *dir)
{
	HMODULE oa = LoadLibraryW(L"oleaut32.dll");
	BSTR (WINAPI *alloc)(const OLECHAR *) = oa ? (void *)GetProcAddress(oa, "SysAllocString") : NULL;
	void (WINAPI *release)(BSTR) = oa ? (void *)GetProcAddress(oa, "SysFreeString") : NULL;
	if (!alloc || !release) return E_NOINTERFACE;
	IShellWindows *windows = NULL;
	IDispatch *desk = NULL, *bg = NULL, *app = NULL;
	IServiceProvider *sp = NULL;
	IShellBrowser *browser = NULL;
	IShellView *view = NULL;
	IShellFolderViewDual *folder = NULL;
	IShellDispatch2 *shell = NULL;
	BSTR bExe = alloc(exe), bArgs = alloc(args), bDir = alloc(dir);
	VARIANT loc, root, vArgs, vDir, vVerb, vShow;
	memset(&loc, 0, sizeof loc); memset(&root, 0, sizeof root); memset(&vVerb, 0, sizeof vVerb);
	loc.vt = VT_I4; loc.lVal = CSIDL_DESKTOP;   // (root, vVerb: VT_EMPTY, so "open")
	memset(&vArgs, 0, sizeof vArgs); vArgs.vt = VT_BSTR; vArgs.bstrVal = bArgs;
	memset(&vDir, 0, sizeof vDir); vDir.vt = VT_BSTR; vDir.bstrVal = bDir;
	memset(&vShow, 0, sizeof vShow); vShow.vt = VT_I4; vShow.lVal = SW_SHOWNORMAL;
	long hwnd = 0;
	HRESULT hr = bExe && bArgs && bDir ? S_OK : E_OUTOFMEMORY;
	if (SUCCEEDED(hr)) hr = CoCreateInstance(&kDaClsidShellWindows, NULL, CLSCTX_LOCAL_SERVER, &kDaIidShellWindows, (void **)&windows);
	if (SUCCEEDED(hr)) hr = windows->lpVtbl->FindWindowSW(windows, &loc, &root, SWC_DESKTOP, &hwnd, SWFO_NEEDDISPATCH, &desk);
	if (SUCCEEDED(hr) && !desk) hr = E_FAIL;   // (S_FALSE: no desktop window)
	if (SUCCEEDED(hr)) hr = desk->lpVtbl->QueryInterface(desk, &kDaIidServiceProvider, (void **)&sp);
	if (SUCCEEDED(hr)) hr = sp->lpVtbl->QueryService(sp, &kDaSidTopLevelBrowser, &kDaIidShellBrowser, (void **)&browser);
	if (SUCCEEDED(hr)) hr = browser->lpVtbl->QueryActiveShellView(browser, &view);
	if (SUCCEEDED(hr)) hr = view->lpVtbl->GetItemObject(view, SVGIO_BACKGROUND, &kDaIidDispatch, (void **)&bg);
	if (SUCCEEDED(hr)) hr = bg->lpVtbl->QueryInterface(bg, &kDaIidFolderViewDual, (void **)&folder);
	if (SUCCEEDED(hr)) hr = folder->lpVtbl->get_Application(folder, &app);
	if (SUCCEEDED(hr)) hr = app->lpVtbl->QueryInterface(app, &kDaIidShellDispatch2, (void **)&shell);
	if (SUCCEEDED(hr)) hr = shell->lpVtbl->ShellExecute(shell, bExe, vArgs, vDir, vVerb, vShow);
	if (shell) shell->lpVtbl->Release(shell);
	if (app) app->lpVtbl->Release(app);
	if (folder) folder->lpVtbl->Release(folder);
	if (bg) bg->lpVtbl->Release(bg);
	if (view) view->lpVtbl->Release(view);
	if (browser) browser->lpVtbl->Release(browser);
	if (sp) sp->lpVtbl->Release(sp);
	if (desk) desk->lpVtbl->Release(desk);
	if (windows) windows->lpVtbl->Release(windows);
	if (bExe) release(bExe);
	if (bArgs) release(bArgs);
	if (bDir) release(bDir);
	return hr;
}

/* The elevated start: restart the game as the player's own account and wait for it. FALSE = it didn't start. */
static BOOL da_restart(DWORD *exitCode)
{
	HANDLE offer;
	volatile LONG *slot = da_offer(DA_OFFER, &offer);
	if (!slot) { logf_("RunAsAdmin: couldn't prepare the restart (error %lu)", GetLastError()); return FALSE; }
	da_clear_layers();
	if (da_layers_failed()) {   // the new copy would ask for administrator rights again
		logf_("RunAsAdmin: a compatibility entry that asks for administrator rights couldn't be changed: not restarted");
		da_restore_layers();
		InterlockedCompareExchange(slot, -1, 0);   // (closed: a copy that comes later isn't the restarted one)
		return FALSE;
	}
	WCHAR dir[MAX_PATH];
	if (!GetCurrentDirectoryW(MAX_PATH, dir)) dir[0] = 0;
	HRESULT hr = CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
	BOOL com = SUCCEEDED(hr);
	hr = com ? da_explorer_start(g_daExe, da_args(GetCommandLineW()), dir) : hr;
	if (com) CoUninitialize();
	DWORD pid = SUCCEEDED(hr) ? da_wait_taken(slot, DA_WAIT_MS) : 0;
	HANDLE game = pid ? OpenProcess(SYNCHRONIZE | PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid) : NULL;
	if (!game) {
		if (FAILED(hr)) logf_("RunAsAdmin: Explorer couldn't start the game (error 0x%08lx)", (unsigned long)hr);
		else if (!pid) logf_("RunAsAdmin: the game didn't start again within %d seconds", DA_WAIT_MS / 1000);
		else logf_("RunAsAdmin: couldn't wait for the new copy, process %lu (error %lu)", pid, GetLastError());
		if (pid) { *exitCode = 0; return TRUE; }   // the game runs as the player, but Steam may stop showing it as running
		da_restore_layers();
		return FALSE;   // (the offer stays, closed, while this copy runs the game: a copy that comes later doesn't restart)
	}
	logf_("RunAsAdmin: the game restarted as your own account (process %lu), this administrator copy waits for it", pid);
	WaitForSingleObject(game, INFINITE);
	*exitCode = 0;
	GetExitCodeProcess(game, exitCode);
	CloseHandle(game);
	da_close_offer(slot, offer);
	logf_("RunAsAdmin: the game ended (exit code %lu)", *exitCode);
	return TRUE;
}

/* What started this copy, and the compatibility layers Windows passes to it in its environment. */
static void da_log_start(void)
{
	WCHAR layers[256] = L"(none)", parent[MAX_PATH] = L"?";
	DWORD ppid = 0, me = GetCurrentProcessId();
	GetEnvironmentVariableW(L"__COMPAT_LAYER", layers, 256);
	HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
	PROCESSENTRY32W e = { sizeof e };
	if (snap != INVALID_HANDLE_VALUE) {
		for (BOOL ok = Process32FirstW(snap, &e); ok; ok = Process32NextW(snap, &e)) if (e.th32ProcessID == me) ppid = e.th32ParentProcessID;
		e.dwSize = sizeof e;
		for (BOOL ok = Process32FirstW(snap, &e); ok && ppid; ok = Process32NextW(snap, &e))
			if (e.th32ProcessID == ppid) lstrcpynW(parent, e.szExeFile, MAX_PATH);
		CloseHandle(snap);
	}
	logf_("RunAsAdmin: process %lu, started by %lu (%ls); __COMPAT_LAYER=%ls", me, ppid, parent, layers);
}

/* Points the exe's entry point at fn: it runs after Windows has loaded the game's DLLs (this one too), before any of
 * the game's own code. fn puts the entry back (da_unhook_entry) and runs or skips the game. */
static BOOL da_hook_entry(void (__stdcall *fn)(void))
{
	BYTE *base = (BYTE *)GetModuleHandleW(NULL);
	IMAGE_NT_HEADERS *nt = (IMAGE_NT_HEADERS *)(base + ((IMAGE_DOS_HEADER *)base)->e_lfanew);
	g_daEntry = base + nt->OptionalHeader.AddressOfEntryPoint;
	memcpy(g_daEntrySaved, g_daEntry, sizeof g_daEntrySaved);
	BYTE jmp[5] = { 0xE9 };
	LONG rel = (LONG)((BYTE *)fn - (g_daEntry + 5));
	memcpy(jmp + 1, &rel, 4);
	if (code_put((DWORD)g_daEntry, jmp, sizeof jmp)) return TRUE;
	logf_("RunAsAdmin: couldn't reach the game's entry point");
	return FALSE;
}
static void da_unhook_entry(void) { code_put((DWORD)g_daEntry, g_daEntrySaved, sizeof g_daEntrySaved); }

/* The exe's entry point while the restart is armed: no game code has run. */
static void __stdcall da_entry(void)
{
	da_unhook_entry();
	DWORD code;
	if (da_restart(&code)) ExitProcess(code);
	logf_("RunAsAdmin: the game runs as administrator, as without the patch");
	link_run();
	mod_start();   // (DllMain left it for the restarted copy)
	((void (*)(void))g_daEntry)();
	ExitProcess(0);
}

/* The exe's entry point in an elevated start while an administrator copy waits for the game. */
static void __stdcall da_entry_running(void)
{
	MessageBoxW(NULL, L"Lords of the Realm II is already running.", L"Lords of the Realm II HD", MB_OK | MB_ICONINFORMATION);
	ExitProcess(0);
}

/* The exe's entry point in the restarted Steam copy: Steam's overlay, before any of the game's code (Steam only puts it
 * into what it starts itself). */
static void __stdcall da_entry_overlay(void)
{
	da_unhook_entry();
	WCHAR steamDir[MAX_PATH], dlls[OVERLAY_DLLS][MAX_PATH];
	int n = da_steam_dir(steamDir, MAX_PATH) ? da_overlay_dlls(steamDir, dlls) : 0;
	// GameOverlayRenderer.dll, loaded last, is the overlay: without it nothing is loaded
	if (n && !lstrcmpiW(wcsrchr(dlls[n - 1], L'\\') + 1, kOverlayDlls[OVERLAY_DLLS - 1])) {
		if (!GetEnvironmentVariableW(L"SteamGameId", NULL, 0)) SetEnvironmentVariableW(L"SteamGameId", DA_STEAM_APPID);
		BOOL ok = TRUE;
		for (int i = 0; i < n; i++)
			if (!da_load(dlls[i])) { ok = FALSE; logf_("RunAsAdmin: couldn't load %ls (error %lu)", dlls[i], GetLastError()); }
		if (ok) logf_("RunAsAdmin: Steam's overlay loaded");
	}
	else logf_("RunAsAdmin: no Steam overlay");
	if (g_linkLater) { link_run(); mod_start(); }
	((void (*)(void))g_daEntry)();
	ExitProcess(0);
}

/* The account Explorer runs as: the one the restarted game would run as (also when an administrator's password was
 * typed for a player's game). Its process token, or NULL. */
static HANDLE da_explorer_token(void)
{
	DWORD pid = 0;
	HWND shell = GetShellWindow();
	if (!shell || !GetWindowThreadProcessId(shell, &pid) || !pid) { SetLastError(ERROR_NOT_FOUND); return NULL; }
	HANDLE proc = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid), tok = NULL;
	if (!proc) return NULL;
	if (!OpenProcessToken(proc, TOKEN_QUERY | TOKEN_DUPLICATE, &tok)) tok = NULL;
	CloseHandle(proc);
	return tok;
}

/* Whether the player can write to the game's folder, so the restarted game's saves and settings stay there. Logs why
 * not when say. */
static BOOL da_player_can_write(HANDLE tok, BOOL say)
{
	WCHAR dir[MAX_PATH];
	lstrcpynW(dir, g_daExe, MAX_PATH);
	WCHAR *slash = wcsrchr(dir, L'\\');
	if (slash) *slash = 0;
	if (!tok) {
		if (say) logf_("RunAsAdmin: couldn't tell which account Explorer runs as (error %lu): not restarted, the game runs as "
			"administrator", GetLastError());
		return FALSE;
	}
	BOOL ok = da_can_write(tok, dir);
	if (!ok && say) logf_("RunAsAdmin: your account can't write to the game's folder (%ls), so Windows would put the restarted "
		"game's saves and settings in your VirtualStore folder instead: not restarted, the game runs as administrator", dir);
	return ok;
}

/* A standard account that typed an administrator's password: this copy runs as the administrator, the restarted game
 * will run as the player (Explorer's account), and Steam wrote its entry in the player's registry. */
static void da_find_player(HANDLE explorerTok)
{
	BYTE a[256], p[256];
	DWORD n;
	HANDLE me;
	WCHAR prefix[128];
	if (!OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &me)) return;
	BOOL ok = GetTokenInformation(me, TokenUser, a, sizeof a, &n) && GetTokenInformation(explorerTok, TokenUser, p, sizeof p, &n);
	CloseHandle(me);
	if (ok && da_player_prefix(((TOKEN_USER *)a)->User.Sid, ((TOKEN_USER *)p)->User.Sid, prefix, 128)) {
		da_set_player_key(HKEY_USERS, prefix);
		logf_("RunAsAdmin: the administrator isn't the player (another account's password was typed): the player's own "
			"compatibility entry is changed too");
	}
}

/* From DllMain, before anything else: TRUE = this copy is the one an administrator copy restarted. */
static BOOL run_as_admin_restarted(void) { return da_take_offer(DA_OFFER); }

/* From DllMain: an elevated start of Steam's copy, with the setting off, points the exe's entry point at da_entry.
 * TRUE = armed (the patch does nothing else in this process). */
static BOOL run_as_admin_arm(BOOL restarted)
{
	BOOL elevated = process_elevated(GetCurrentProcess());
	BOOL setting = GetPrivateProfileIntA("Display", "RunAsAdmin", 1, g_iniPath) == 0;   // (0: restart as the player)
	if (!GetModuleFileNameW(NULL, g_daExe, MAX_PATH) || GetLastError() == ERROR_INSUFFICIENT_BUFFER) g_daExe[0] = 0;
	BOOL steam = g_daExe[0] && steam_copy(g_daExe);
	if (restarted) logf_("RunAsAdmin: restarted by the administrator copy; %s", elevated ? "STILL administrator" : "not administrator");
	if ((elevated && setting) || restarted) da_log_start();
	if (restarted && steam && known_build()) da_hook_entry(da_entry_overlay);
	// Started as administrator where Off couldn't apply: F10 says so (with On too, should the player turn it off)
	if (elevated && steam && !restarted) {
		HANDLE tok = da_explorer_token();
		g_daNoWrite = !da_player_can_write(tok, setting);   // (the log says why with Off)
		if (tok && setting) da_find_player(tok);
		if (tok) CloseHandle(tok);
	}
	switch (da_plan(elevated, setting, steam, restarted, da_busy(DA_OFFER))) {
	case DA_ALREADY_RUNNING:
		logf_("RunAsAdmin: the game is already running (an administrator copy waits for it): this copy stops");
		return da_hook_entry(da_entry_running);
	case DA_NOTHING:
		if (elevated && !restarted) logf_(!setting ? "RunAsAdmin=1: the game runs as administrator"
			: "RunAsAdmin: not Steam's copy of the game: it runs as administrator, as Windows started it");
		return FALSE;
	}
	if (!known_build()) { logf_("RunAsAdmin: unknown Lords2.exe build: not restarted"); return FALSE; }
	if (g_daNoWrite) return FALSE;
	if (!da_hook_entry(da_entry)) return FALSE;
	logf_("RunAsAdmin: started as administrator (Windows' compatibility settings for this exe ask for it): the game will "
		"restart as your own account before any of its code runs");
	return TRUE;
}
