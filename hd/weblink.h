/* weblink.h - "Play this map" links: a map from the community map editor's site, straight into the game. Included by
 * lords2hd.c after run_as_admin.h (it uses its way of running before the game's own code). Our own code.
 *
 * The installer registers the link type lords2hd: with Windows, as  "<game>\Lords2.exe" "%1".  A link is
 *     lords2hd://map/four-tress-06ea0d
 * and holds only the map's name on the site (its "slug": a-z, 0-9 and '-'). The address is made here, always
 * https://lord-editor.200.work/roadmap/api/maps.php?action=download&slug=<slug>, and a redirect is not followed: a link
 * can't make the game read anything from anywhere else.
 *
 * Any page can hold such a link, so nothing is fetched or written before the player says Yes. Then the file is checked
 * as every .l2map is (its size, its counties) and goes into a mod of its own, mods\web-<slug>\<slug>.l2map. The mod is
 * turned on in lords2hd.ini [Mods] and the maps of earlier links are turned off (their files stay): in a multiplayer
 * game every player's mods must be the same, so players who open the same link match, whatever they opened before.
 * Campaigns begun on an earlier map find it by themselves (mods.h, maps_for_save).
 *
 * All this happens at the exe's entry point (not in DllMain, where Windows allows no network or window), before the
 * patch's setup reads the mods. With the game already running in this folder, the map is put in place, a message says
 * to start the game again, and this second copy ends. */

#include <winhttp.h>

#define LINK_SCHEME "lords2hd:"
#define LINK_HOST "lord-editor.200.work"
#define LINK_PATH "/roadmap/api/maps.php?action=download&slug="
#define LINK_SLUG 100
#define LINK_MAX (L2MAP_BIN + 4096)   // the largest file maps_init takes
#define LINK_TITLE "Lords of the Realm II HD"

static char g_linkSlug[LINK_SLUG + 1];   // the map asked for; "" with g_linkBad: a link we don't know
static BOOL g_linkBad;

// The map's name in a link; FALSE: not a link to a map, or a name the site can't have.
static BOOL link_parse(const char *url, char *slug, int cap)
{
	slug[0] = 0;
	if (_strnicmp(url, LINK_SCHEME, sizeof LINK_SCHEME - 1)) return FALSE;
	const char *p = url + sizeof LINK_SCHEME - 1;
	while (*p == '/') p++;
	if (_strnicmp(p, "map/", 4)) return FALSE;
	p += 4;
	int n = 0;
	for (; (*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') || *p == '-'; p++) {
		if (n >= cap - 1) { slug[0] = 0; return FALSE; }
		slug[n++] = *p;
	}
	if (*p == '/') p++;   // (some browsers end it with one)
	if (!n || slug[0] == '-' || (*p && *p != '"' && *p != ' ')) { slug[0] = 0; return FALSE; }
	slug[n] = 0;
	return TRUE;
}
// TRUE: a link started this copy (g_linkSlug, or g_linkBad). (No folder's name can hold the ':' after lords2hd.)
static BOOL link_from_command_line(const char *cmd)
{
	g_linkSlug[0] = 0; g_linkBad = FALSE;
	for (const char *p = cmd; p && *p; p++) {
		if (_strnicmp(p, LINK_SCHEME, sizeof LINK_SCHEME - 1) || (p > cmd && p[-1] != '"' && p[-1] != ' ')) continue;
		g_linkBad = !link_parse(p, g_linkSlug, sizeof g_linkSlug);
		return TRUE;
	}
	return FALSE;
}

// The map's folder in mods\: "web-<slug>", a long slug cut in the middle (the site ends each with its own number).
static void link_folder(const char *slug, char *out, int cap)
{
	int n = lstrlenA(slug), room = min(cap, MOD_NAME) - 1 - (int)sizeof WEB_PREFIX;
	if (n <= room) snprintf(out, cap, WEB_PREFIX "%s", slug);
	else snprintf(out, cap, WEB_PREFIX "%.*s%s", room - 12, slug, slug + n - 12);
}

// The file at LINK_HOST + path into buf. Its length; -1: no connection; -2: the site answered with another status
// than 200 (*status); -3: longer than cap.
static int link_get(const char *path, BYTE *buf, int cap, DWORD *status)
{
	*status = 0;
	HMODULE dll = LoadLibraryA("winhttp.dll");
	if (!dll) return -1;
	#define LH(fn) __typeof__(fn) *p##fn = (void *)GetProcAddress(dll, #fn)
	LH(WinHttpOpen); LH(WinHttpSetTimeouts); LH(WinHttpSetOption); LH(WinHttpConnect); LH(WinHttpOpenRequest);
	LH(WinHttpSendRequest); LH(WinHttpReceiveResponse); LH(WinHttpQueryHeaders); LH(WinHttpReadData); LH(WinHttpCloseHandle);
	#undef LH
	if (!pWinHttpOpen || !pWinHttpSetTimeouts || !pWinHttpSetOption || !pWinHttpConnect || !pWinHttpOpenRequest || !pWinHttpSendRequest ||
		!pWinHttpReceiveResponse || !pWinHttpQueryHeaders || !pWinHttpReadData || !pWinHttpCloseHandle) return -1;
	WCHAR wpath[256];
	if (!MultiByteToWideChar(CP_ACP, 0, path, -1, wpath, 256)) return -1;
	int n = -1;
	HINTERNET s = pWinHttpOpen(L"Lords2HD", 4 /* AUTOMATIC_PROXY: Windows 8.1 and newer */, NULL, NULL, 0), c = NULL, r = NULL;
	if (!s) s = pWinHttpOpen(L"Lords2HD", WINHTTP_ACCESS_TYPE_DEFAULT_PROXY, NULL, NULL, 0);
	if (s) {
		DWORD tls = 0x800 | 0x2000;   // TLS 1.2 (Windows 7 leaves it off) and 1.3 (where Windows knows it)
		if (!pWinHttpSetOption(s, WINHTTP_OPTION_SECURE_PROTOCOLS, &tls, sizeof tls)) {
			tls = 0x800;
			pWinHttpSetOption(s, WINHTTP_OPTION_SECURE_PROTOCOLS, &tls, sizeof tls);
		}
		pWinHttpSetTimeouts(s, 8000, 8000, 8000, 10000);
		c = pWinHttpConnect(s, L"" LINK_HOST, INTERNET_DEFAULT_HTTPS_PORT, 0);
	}
	if (c) r = pWinHttpOpenRequest(c, L"GET", wpath, NULL, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, WINHTTP_FLAG_SECURE);
	if (r) {
		DWORD never = WINHTTP_OPTION_REDIRECT_POLICY_NEVER, len = sizeof *status;
		if (pWinHttpSetOption(r, WINHTTP_OPTION_REDIRECT_POLICY, &never, sizeof never) &&
			pWinHttpSendRequest(r, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) && pWinHttpReceiveResponse(r, NULL) &&
			pWinHttpQueryHeaders(r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, status, &len, WINHTTP_NO_HEADER_INDEX)) {
			if (*status != 200) n = -2;
			else for (n = 0;;) {
				BYTE over;
				DWORD got = 0;
				if (!pWinHttpReadData(r, n < cap ? buf + n : &over, n < cap ? (DWORD)(cap - n) : 1, &got)) { n = -1; break; }
				if (!got) break;
				if (n >= cap) { n = -3; break; }
				n += (int)got;
			}
		}
	}
	if (n == -1) logf_("map link: no answer from " LINK_HOST " (error %lu)", GetLastError());
	if (r) pWinHttpCloseHandle(r);
	if (c) pWinHttpCloseHandle(c);
	if (s) pWinHttpCloseHandle(s);
	return n;
}
static int (*g_linkGet)(const char *, BYTE *, int, DWORD *) = link_get;   // (a test's own in the tests)

// A message box; TRUE: Yes or OK. A hidden test copy ([Debug] Remote=1) shows nothing and takes Yes.
static BOOL link_box(const char *text, UINT kind)
{
	if (GetPrivateProfileIntA("Debug", "Remote", 0, g_iniPath)) { logf_("map link: (hidden copy) %s", text); return TRUE; }
	int r = MessageBoxA(NULL, text, LINK_TITLE, kind | MB_SETFOREGROUND);
	return r == IDYES || r == IDOK;
}

// Another copy of this very Lords2.exe is running.
static BOOL link_game_running(void)
{
	WCHAR me[MAX_PATH], other[MAX_PATH];
	BOOL found = FALSE;
	HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPPROCESS, 0);
	PROCESSENTRY32W e = { sizeof e };
	DWORD n = MAX_PATH;
	if (snap == INVALID_HANDLE_VALUE) return FALSE;
	if (QueryFullProcessImageNameW(GetCurrentProcess(), 0, me, &n))
		for (BOOL ok = Process32FirstW(snap, &e); ok && !found; ok = Process32NextW(snap, &e)) {
			if (e.th32ProcessID == GetCurrentProcessId() || lstrcmpiW(e.szExeFile, wcsrchr(me, L'\\') + 1)) continue;
			HANDLE p = OpenProcess(PROCESS_QUERY_LIMITED_INFORMATION, FALSE, e.th32ProcessID);
			n = MAX_PATH;
			found = p && QueryFullProcessImageNameW(p, 0, other, &n) && !lstrcmpiW(me, other);
			if (p) CloseHandle(p);
		}
	CloseHandle(snap);
	return found;
}

// The file written whole or not at all: a new one takes the old one's place at the end.
static BOOL link_write(const char *path, const BYTE *b, DWORD n)
{
	char tmp[MAX_PATH];
	DWORD put = 0;
	if (snprintf(tmp, sizeof tmp, "%s.new", path) >= (int)sizeof tmp) return FALSE;
	HANDLE h = CreateFileA(tmp, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL);
	if (h == INVALID_HANDLE_VALUE) return FALSE;
	BOOL ok = WriteFile(h, b, n, &put, NULL) && put == n;
	CloseHandle(h);
	ok = ok && MoveFileExA(tmp, path, MOVEFILE_REPLACE_EXISTING);
	if (!ok) DeleteFileA(tmp);
	return ok;
}

// The maps from other links than folder's that are on in lords2hd.ini [Mods]; off: they are turned off.
static int link_others(const char *folder, BOOL off)
{
	static char sec[32768];
	int on = 0;
	GetPrivateProfileSectionA("Mods", sec, sizeof sec, g_iniPath);
	for (const char *p = sec; *p; p += lstrlenA(p) + 1) {
		char key[MOD_NAME + 16];
		lstrcpynA(key, p, sizeof key);
		char *eq = strchr(key, '=');
		if (!eq) continue;
		while (eq > key && eq[-1] == ' ') eq--;
		*eq = 0;
		if (!web_folder(key) || !lstrcmpiA(key, folder) || !GetPrivateProfileIntA("Mods", key, 0, g_iniPath)) continue;
		on++;
		if (off) WritePrivateProfileStringA("Mods", key, "0", g_iniPath);
	}
	return on;
}

// Fetches the map, checks it, puts it in mods\ and turns it on. NULL, with its name in name; else what went wrong.
// *old: the site didn't give it, the copy from an earlier link is used.
static const char *link_install(const char *slug, char *name, int cap, BOOL *old)
{
	static BYTE b[LINK_MAX];
	static char why[200];
	char path[LINK_SLUG + 80], folder[MOD_NAME], dir[MAX_PATH], file[MAX_PATH], ini[MAX_PATH];
	*old = FALSE;
	link_folder(slug, folder, sizeof folder);
	snprintf(dir, sizeof dir, "%s\\mods", g_gameDir);
	if (snprintf(ini, sizeof ini, "%s\\%s\\mod.ini", dir, folder) >= (int)sizeof ini ||
		snprintf(file, sizeof file, "%s\\%s\\%s.l2map", dir, folder, slug) >= (int)sizeof file - 4) return "The game's folder has too long a name for it.";
	snprintf(path, sizeof path, LINK_PATH "%s", slug);
	DWORD status, t0 = GetTickCount();
	int n = g_linkGet(path, b, sizeof b, &status);
	logf_("map link: %s: %d bytes, status %lu (%lu ms)", slug, n, status, GetTickCount() - t0);
	L2MAP m;
	if (n >= 0) {
		if (!l2map_parse(b, (DWORD)n, slug, &m)) return "What the site sent is not a map for this game.";
		free(m.data);
		CreateDirectoryA(dir, NULL);
		snprintf(dir, sizeof dir, "%s\\mods\\%s", g_gameDir, folder);
		CreateDirectoryA(dir, NULL);
		if (!link_write(file, b, (DWORD)n)) {
			snprintf(why, sizeof why, "It can't be written into the game's mods folder (error %lu).", GetLastError());
			return why;
		}
		char full[MOD_NAME];   // (the name uncut, for F10, System, Mods)
		l2map_string(b + L2MAP_BIN, b + n, full, sizeof full, slug);
		WritePrivateProfileStringA("Mod", "Name", full, ini);
		lstrcpynA(name, full, cap);
	}
	else if (l2map_read(file, slug, &m)) {
		free(m.data);
		GetPrivateProfileStringA("Mod", "Name", slug, name, cap, ini);
		*old = TRUE;
	}
	else if (n == -3) return "What the site sent is not a map for this game.";
	else if (status == 404) return "The site doesn't have this map (any more).";
	else if (status) { snprintf(why, sizeof why, "The site answered with an error (%lu). Try again later.", status); return why; }
	else return "The site doesn't answer. Check your internet connection and try again.";
	if (GetFileAttributesA(g_iniPath) == INVALID_FILE_ATTRIBUTES) ini_add_missing();   // (the defaults, before our line)
	link_others(folder, TRUE);
	if (!WritePrivateProfileStringA("Mods", folder, "1", g_iniPath)) return "It can't be turned on: lords2hd.ini can't be written.";
	logf_("map link: %s (mods\\%s) is on%s", name, folder, *old ? ", the copy from before" : "");
	return NULL;
}

// Asks, then puts the map in place. Returns to start the game with it; otherwise this copy ends here.
static void link_run(void)
{
	if (!g_linkSlug[0] && !g_linkBad) return;
	BOOL (WINAPI *aware)(void) = (void *)GetProcAddress(GetModuleHandleA("user32.dll"), "SetProcessDPIAware");
	if (aware) aware();   // (as mod_start does: it must come before the first window)
	SetCurrentDirectoryA(g_gameDir);
	char text[700], name[MOD_NAME], folder[MOD_NAME];
	if (g_linkBad) {
		link_box("This link is not one this version of the patch can open.\n\nA newer version may know it.", MB_OK | MB_ICONINFORMATION);
		ExitProcess(0);
	}
	BOOL running = link_game_running(), old;
	link_folder(g_linkSlug, folder, sizeof folder);
	snprintf(text, sizeof text, "Add this map to the game?\n\n%s\nfrom " LINK_HOST ", a fan site with maps made by players%s", g_linkSlug,
		link_others(folder, FALSE) ? "\n\nIt takes the place of the map from your last link. Your campaigns on that one still work." : "");
	if (!link_box(text, MB_YESNO | MB_ICONQUESTION)) { logf_("map link: %s: the player said no", g_linkSlug); ExitProcess(0); }
	const char *why = link_install(g_linkSlug, name, sizeof name, &old);
	if (why) {
		logf_("map link: %s: %s", g_linkSlug, why);
		snprintf(text, sizeof text, "The map %s was not added.\n\n%s", g_linkSlug, why);
		link_box(text, MB_OK | MB_ICONWARNING);
		ExitProcess(0);
	}
	if (old) {
		snprintf(text, sizeof text, "The site didn't give the map, so the game uses the copy of %s you already have.\n\n"
			"For a multiplayer game, make sure the others have the same one.", name);
		link_box(text, MB_OK | MB_ICONINFORMATION);
	}
	if (running) {
		snprintf(text, sizeof text, "%s is added.\n\nThe game is running already: close it and start it again to find the map in the new game's map list.", name);
		link_box(text, MB_OK | MB_ICONINFORMATION);
		ExitProcess(0);
	}
}

// The exe's entry point in a copy a link started: the map, the patch's setup, then the game.
static void __stdcall link_entry(void)
{
	da_unhook_entry();
	link_run();
	mod_start();
	((void (*)(void))g_daEntry)();
	ExitProcess(0);
}

// From DllMain. TRUE: the map and the patch's setup come at the entry point.
static BOOL link_arm(void)
{
	SetCurrentDirectoryA(g_gameDir);   // (a browser starts it in Windows' folder; the game reads its files from the current one)
	if (!known_build()) return FALSE;
	logf_("map link: started for %s", g_linkBad ? "a link this version doesn't know" : g_linkSlug);
	if (g_daEntry) { g_linkLater = TRUE; return TRUE; }   // (da_entry_overlay is there already: it runs both)
	return da_hook_entry(link_entry);
}
