/* t_runasadmin.c - the game started as administrator by Steam's compatibility settings restarts as the player's own
 * account (hd\run_as_admin.h). Our own code. Included by tests.c. The restart itself (the registry, a new process, Steam's
 * overlay) is checked in the game; these test the parts that decide what it does. */

static int da_drop(const WCHAR *in, WCHAR *out)   // admin_layers_drop with a roomy buffer
{
	return admin_layers_drop(in, out, 256);
}

TEST(runasadmin_removes_steams_two_admin_layers)
{
	WCHAR out[256];
	CHECK_EQ(da_drop(L"256COLOR WINXPSP3 RUNASADMIN HIGHDPIAWARE", out), DROP_CHANGED);   // what Steam writes
	CHECK(!wcscmp(out, L"256COLOR HIGHDPIAWARE"));
	CHECK_EQ(da_drop(L"RUNASADMIN", out), DROP_EMPTY);
	CHECK_EQ(da_drop(L"WINXPSP3", out), DROP_EMPTY);
}

TEST(runasadmin_keeps_layers_that_dont_ask_for_admin)
{
	WCHAR out[256];
	CHECK_EQ(da_drop(L"256COLOR HIGHDPIAWARE", out), DROP_SAME);
	CHECK(!wcscmp(out, L"256COLOR HIGHDPIAWARE"));
	CHECK_EQ(da_drop(L"$ DWM8And16BitMitigation", out), DROP_SAME);   // Windows' own entry for the game
	CHECK(!wcscmp(out, L"$ DWM8And16BitMitigation"));
	CHECK_EQ(da_drop(L"RUNASADMINX WINXPSP31", out), DROP_SAME);      // only whole names
}

TEST(runasadmin_matches_names_in_any_case_and_tidies_spaces)
{
	WCHAR out[256];
	CHECK_EQ(da_drop(L"  runasadmin   HighDpiAware winxpsp3 ", out), DROP_CHANGED);
	CHECK(!wcscmp(out, L"HighDpiAware"));
}

TEST(runasadmin_keeps_the_leading_marker_but_not_alone)
{
	WCHAR out[256];
	CHECK_EQ(da_drop(L"~ RUNASADMIN HIGHDPIAWARE", out), DROP_CHANGED);
	CHECK(!wcscmp(out, L"~ HIGHDPIAWARE"));
	CHECK_EQ(da_drop(L"$ RUNASADMIN", out), DROP_EMPTY);              // a marker with no layer: the value goes
	CHECK(!wcscmp(out, L""));
}

TEST(runasadmin_too_long_a_value_is_left_alone)
{
	WCHAR out[8];
	CHECK_EQ(admin_layers_drop(L"256COLOR WINXPSP3 RUNASADMIN HIGHDPIAWARE", out, 8), DROP_SAME);
}

TEST(runasadmin_knows_a_steam_copy_by_its_folder)
{
	CHECK(steam_copy(L"D:\\SteamLibrary\\steamapps\\common\\Lords of the Realm II\\English\\Lords of the Realm II\\Lords2.exe"));
	CHECK(steam_copy(L"C:\\Program Files (x86)\\Steam\\SteamApps\\Common\\Lords of the Realm II\\English\\Lords of the Realm II\\Lords2.exe"));
	CHECK(!steam_copy(L"C:\\GOG Games\\Lords of the Realm II\\Lords2.exe"));
	CHECK(!steam_copy(L"D:\\L2HD-test\\Lords of the Realm II\\Lords2.exe"));
}

TEST(runasadmin_restarts_only_an_elevated_steam_start_with_run_as_administrator_off)
{
	//          elevated setting steam restarted busy
	CHECK_EQ(da_plan(TRUE,  TRUE,  TRUE,  FALSE, FALSE), DA_RESTART);
	CHECK_EQ(da_plan(FALSE, TRUE,  TRUE,  FALSE, FALSE), DA_NOTHING);   // not elevated: nothing to do
	CHECK_EQ(da_plan(TRUE,  FALSE, TRUE,  FALSE, FALSE), DA_NOTHING);   // RunAsAdmin=1
	CHECK_EQ(da_plan(TRUE,  TRUE,  FALSE, FALSE, FALSE), DA_NOTHING);   // not Steam's copy: the player's own choice
	CHECK_EQ(da_plan(TRUE,  TRUE,  TRUE,  TRUE,  TRUE),  DA_NOTHING);   // the restarted copy, still elevated: no loop
}

TEST(runasadmin_a_second_start_while_the_game_runs_says_so)
{
	CHECK_EQ(da_plan(TRUE, TRUE, TRUE, FALSE, TRUE), DA_ALREADY_RUNNING);
	CHECK_EQ(da_plan(FALSE, TRUE, TRUE, FALSE, TRUE), DA_NOTHING);   // not elevated: it runs, as without the patch
}

TEST(runasadmin_only_the_first_new_copy_is_the_restarted_one)
{
	static const WCHAR name[] = L"Local\\Lords2HD-RunAsAdmin-test";
	CHECK(!da_busy(name));
	HANDLE h;
	volatile LONG *slot = da_offer(name, &h);   // the administrator copy, before it starts the game again
	REQUIRE(slot != NULL);
	CHECK(da_busy(name));                         // a copy started meanwhile sees the game running
	CHECK(da_take_offer(name));                   // the new copy
	CHECK_EQ((DWORD)*slot, GetCurrentProcessId());
	CHECK(!da_take_offer(name));                  // any other copy: not the restarted one
	CHECK_EQ(da_wait_taken(slot, 0), GetCurrentProcessId());
	da_close_offer(slot, h);
	CHECK(!da_busy(name));                        // gone with the administrator copy
}

TEST(runasadmin_a_new_copy_too_late_is_not_the_restarted_one)
{
	static const WCHAR name[] = L"Local\\Lords2HD-RunAsAdmin-test";
	HANDLE h;
	volatile LONG *slot = da_offer(name, &h);
	REQUIRE(slot != NULL);
	CHECK_EQ(da_wait_taken(slot, 0), 0);          // nobody took it in time: the administrator copy plays itself
	CHECK(!da_take_offer(name));                  // and a copy that comes later doesn't count as restarted
	da_close_offer(slot, h);
}

TEST(runasadmin_puts_the_compatibility_entries_back_when_the_restart_fails)
{
	static const WCHAR key[] = L"Software\\Lords2HD-test\\Layers";
	lstrcpyW(g_daExe, L"D:\\SteamLibrary\\steamapps\\common\\Lords2.exe");
	HKEY h;
	REQUIRE(RegCreateKeyExW(HKEY_CURRENT_USER, key, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &h, NULL) == ERROR_SUCCESS);
	static const WCHAR steam[] = L"~ 256COLOR WINXPSP3 RUNASADMIN HIGHDPIAWARE";
	RegSetValueExW(h, g_daExe, 0, REG_SZ, (const BYTE *)steam, sizeof steam);
	RegSetValueExW(h, L"C:\\other.exe", 0, REG_SZ, (const BYTE *)L"RUNASADMIN", sizeof L"RUNASADMIN");
	CHECK_EQ(da_clear_layers_at(key), 1);         // only the game's entry
	WCHAR v[128]; DWORD n = sizeof v;
	REQUIRE(RegGetValueW(h, NULL, g_daExe, RRF_RT_REG_SZ, NULL, v, &n) == ERROR_SUCCESS);
	CHECK(!wcscmp(v, L"~ 256COLOR HIGHDPIAWARE"));
	da_restore_layers();                          // the restart failed: as Steam left it
	n = sizeof v;
	REQUIRE(RegGetValueW(h, NULL, g_daExe, RRF_RT_REG_SZ, NULL, v, &n) == ERROR_SUCCESS);
	CHECK(!wcscmp(v, steam));
	RegSetValueExW(h, g_daExe, 0, REG_SZ, (const BYTE *)L"RUNASADMIN", sizeof L"RUNASADMIN");
	CHECK_EQ(da_clear_layers_at(key), 1);         // nothing else in it: the entry goes
	n = sizeof v;
	CHECK(RegGetValueW(h, NULL, g_daExe, RRF_RT_REG_SZ, NULL, v, &n) == ERROR_FILE_NOT_FOUND);
	da_restore_layers();                          // and comes back
	n = sizeof v;
	REQUIRE(RegGetValueW(h, NULL, g_daExe, RRF_RT_REG_SZ, NULL, v, &n) == ERROR_SUCCESS);
	CHECK(!wcscmp(v, L"RUNASADMIN"));
	RegCloseKey(h);
	RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\Lords2HD-test");
	g_daExe[0] = 0;
}

TEST(runasadmin_also_changes_the_players_own_entry_when_the_administrator_is_another_account)
{
	// A standard account typed an administrator's password: Steam wrote the entry in the player's registry, which an
	// administrator reaches under HKEY_USERS (here a stand-in under HKCU), not in the administrator's own
	static const WCHAR key[] = L"Software\\Lords2HD-test\\Layers";
	lstrcpyW(g_daExe, L"D:\\SteamLibrary\\steamapps\\common\\Lords2.exe");
	HKEY h;
	REQUIRE(RegCreateKeyExW(HKEY_CURRENT_USER, L"Software\\Lords2HD-test\\Player\\Software\\Lords2HD-test\\Layers", 0, NULL, 0,
		KEY_ALL_ACCESS, NULL, &h, NULL) == ERROR_SUCCESS);
	static const WCHAR steam[] = L"256COLOR WINXPSP3 RUNASADMIN HIGHDPIAWARE";
	RegSetValueExW(h, g_daExe, 0, REG_SZ, (const BYTE *)steam, sizeof steam);
	CHECK_EQ(da_clear_layers_at(key), 0);         // the administrator's own registry only: the player's stays
	da_set_player_key(HKEY_CURRENT_USER, L"Software\\Lords2HD-test\\Player");
	CHECK_EQ(da_clear_layers_at(key), 1);         // with the player's: changed
	CHECK(!da_layers_failed());
	WCHAR v[128]; DWORD n = sizeof v;
	REQUIRE(RegGetValueW(h, NULL, g_daExe, RRF_RT_REG_SZ, NULL, v, &n) == ERROR_SUCCESS);
	CHECK(!wcscmp(v, L"256COLOR HIGHDPIAWARE"));
	da_restore_layers();                          // the restart failed: as Steam left it
	n = sizeof v;
	REQUIRE(RegGetValueW(h, NULL, g_daExe, RRF_RT_REG_SZ, NULL, v, &n) == ERROR_SUCCESS);
	CHECK(!wcscmp(v, steam));
	RegCloseKey(h);
	da_set_player_key(HKEY_CURRENT_USER, L"Software\\Lords2HD-test\\NoSuchPlayer");
	CHECK_EQ(da_clear_layers_at(key), 0);         // a player without the entry: nothing to change, nothing wrong
	CHECK(!da_layers_failed());
	da_set_player_key(NULL, NULL);
	RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\Lords2HD-test");
	g_daExe[0] = 0;
}

TEST(runasadmin_an_entry_it_cant_change_is_a_failure)
{
	// The player's entry, there but read-only to this account: the new copy would ask for administrator rights again
	static const WCHAR key[] = L"Software\\Lords2HD-test\\Layers";
	static const WCHAR player[] = L"Software\\Lords2HD-test\\Player\\Software\\Lords2HD-test\\Layers";
	lstrcpyW(g_daExe, L"D:\\SteamLibrary\\steamapps\\common\\Lords2.exe");
	HKEY h;
	REQUIRE(RegCreateKeyExW(HKEY_CURRENT_USER, player, 0, NULL, 0, KEY_ALL_ACCESS, NULL, &h, NULL) == ERROR_SUCCESS);
	RegSetValueExW(h, g_daExe, 0, REG_SZ, (const BYTE *)L"RUNASADMIN", sizeof L"RUNASADMIN");
	PSECURITY_DESCRIPTOR sd = NULL;
	REQUIRE(ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:P(A;;KR;;;WD)", SDDL_REVISION_1, &sd, NULL));
	CHECK(RegSetKeySecurity(h, DACL_SECURITY_INFORMATION, sd) == ERROR_SUCCESS);
	LocalFree(sd);
	RegCloseKey(h);
	da_set_player_key(HKEY_CURRENT_USER, L"Software\\Lords2HD-test\\Player");
	CHECK_EQ(da_clear_layers_at(key), 0);
	CHECK(da_layers_failed());
	da_set_player_key(NULL, NULL);
	REQUIRE(RegOpenKeyExW(HKEY_CURRENT_USER, player, 0, WRITE_DAC, &h) == ERROR_SUCCESS);   // (its owner may still)
	REQUIRE(ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:P(A;;KA;;;WD)", SDDL_REVISION_1, &sd, NULL));
	RegSetKeySecurity(h, DACL_SECURITY_INFORMATION, sd);
	LocalFree(sd);
	RegCloseKey(h);
	RegDeleteTreeW(HKEY_CURRENT_USER, L"Software\\Lords2HD-test");
	g_daExe[0] = 0;
}

TEST(runasadmin_finds_the_players_registry_only_when_the_administrator_is_another_account)
{
	BYTE me[SECURITY_MAX_SID_SIZE], users[SECURITY_MAX_SID_SIZE];
	DWORD n = sizeof users;
	HANDLE tok;
	REQUIRE(OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY, &tok));
	BYTE buf[256]; DWORD got;
	REQUIRE(GetTokenInformation(tok, TokenUser, buf, sizeof buf, &got));
	CloseHandle(tok);
	REQUIRE(CopySid(sizeof me, me, ((TOKEN_USER *)buf)->User.Sid));
	REQUIRE(CreateWellKnownSid(WinBuiltinUsersSid, NULL, users, &n));   // (any other account's SID)
	WCHAR prefix[128];
	CHECK(!da_player_prefix(me, me, prefix, 128));                       // the administrator is the player
	REQUIRE(da_player_prefix(me, users, prefix, 128));                   // another account: its registry, by its SID
	CHECK(!wcscmp(prefix, L"S-1-5-32-545"));
}

TEST(runasadmin_the_new_copy_gets_the_games_arguments)
{
	CHECK(!wcscmp(da_args(L"\"C:\\Steam Games\\Lords2.exe\" -nocd  x"), L"-nocd  x"));
	CHECK(!wcscmp(da_args(L"Lords2.exe /w"), L"/w"));
	CHECK(!wcscmp(da_args(L"\"C:\\Lords2.exe\""), L""));
	CHECK(!wcscmp(da_args(L"Lords2.exe"), L""));
}

TEST(runasadmin_loads_only_the_overlay_dlls_that_are_there)
{
	WCHAR dir[MAX_PATH], p[MAX_PATH], got[OVERLAY_DLLS][MAX_PATH];
	GetTempPathW(MAX_PATH, dir);
	wcscat(dir, L"l2hd-steam-test");
	CreateDirectoryW(dir, NULL);
	for (int i = 0; i < OVERLAY_DLLS; i++) { _snwprintf(p, MAX_PATH, L"%ls\\%ls", dir, kOverlayDlls[i]); DeleteFileW(p); }
	CHECK_EQ(da_overlay_dlls(dir, got), 0);                        // neither: nothing loaded
	_snwprintf(p, MAX_PATH, L"%ls\\GameOverlayRenderer.dll", dir);
	CloseHandle(CreateFileW(p, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL));
	REQUIRE(da_overlay_dlls(dir, got) == 1);                       // only the overlay: only it
	CHECK(!wcscmp(got[0], p));
	WCHAR client[MAX_PATH];
	_snwprintf(client, MAX_PATH, L"%ls\\steamclient.dll", dir);
	CloseHandle(CreateFileW(client, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL));
	REQUIRE(da_overlay_dlls(dir, got) == 2);                       // both, steamclient.dll first
	CHECK(!wcscmp(got[0], client)); CHECK(!wcscmp(got[1], p));
	DeleteFileW(p); DeleteFileW(client); RemoveDirectoryW(dir);
}

TEST(runasadmin_loads_a_steam_dll_that_needs_others_from_its_folder)
{
	WCHAR path[MAX_PATH];
	_snwprintf(path, MAX_PATH, L"%hs\\dlls\\l2hd_needs_dep.dll", t_exeDir);   // (l2hd_dep.dll beside it, nowhere else)
	HMODULE m = da_load(path);
	CHECK_EQ(m ? 0 : (int)GetLastError(), 0);
	if (m) FreeLibrary(m);
}

/* A folder or file that only SYSTEM can write to, and everyone else (administrators too) can only read: like Program
 * Files to a player. */
static void da_make_read_only(const WCHAR *path)
{
	PSECURITY_DESCRIPTOR sd = NULL;
	REQUIRE(ConvertStringSecurityDescriptorToSecurityDescriptorW(L"D:P(A;OICI;FA;;;SY)(A;OICI;0x1200a9;;;BU)",
		SDDL_REVISION_1, &sd, NULL));
	CHECK(SetFileSecurityW(path, DACL_SECURITY_INFORMATION | PROTECTED_DACL_SECURITY_INFORMATION, sd));
	LocalFree(sd);
}

TEST(runasadmin_knows_whether_the_player_can_write_to_the_games_folder)
{
	HANDLE me = NULL;
	REQUIRE(OpenProcessToken(GetCurrentProcess(), TOKEN_QUERY | TOKEN_DUPLICATE, &me));
	WCHAR dir[MAX_PATH], ini[MAX_PATH], ro[MAX_PATH];
	GetTempPathW(MAX_PATH, dir);
	wcscat(dir, L"l2hd-write-test");
	CreateDirectoryW(dir, NULL);
	_snwprintf(ini, MAX_PATH, L"%ls\\lords2hd.ini", dir);
	DeleteFileW(ini);
	CHECK(da_can_write(me, dir));                                   // a folder of the player's: yes
	CloseHandle(CreateFileW(ini, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, 0, NULL));
	CHECK(da_can_write(me, dir));                                   // and its settings file
	da_make_read_only(ini);
	CHECK(!da_can_write(me, dir));                                  // a settings file the player can't change: no
	DeleteFileW(ini);
	_snwprintf(ro, MAX_PATH, L"%ls\\read-only", dir);
	CreateDirectoryW(ro, NULL);
	da_make_read_only(ro);
	CHECK(!da_can_write(me, ro));                                   // a folder like Program Files: no
	RemoveDirectoryW(ro); RemoveDirectoryW(dir);
	CloseHandle(me);
}
