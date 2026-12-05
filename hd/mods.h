/* mods.h - the mods\ folder: files that stand in for the game's and the HD art's, in a load order. Included by
 * lords2hd.c (before the art pack). Our own code.
 *
 * Each mod is a folder in <game>\mods\, holding files with the game's own names (L2.eng, Title.pl8, s011_02.wav,
 * AXMEN.SMK...) and, in its own lords2hd\ folder, HD art with the names the art pack uses (lords2hd\sprites\x.bin...).
 * lords2hd.ini [Mods] lists the mods that are on, one line each, "folder=1" (0 = off without deleting the line); a
 * mod higher in the list wins a file over the ones below it. A folder not in the list stays off. The list is read
 * once at the start: a change needs a restart.
 *
 * Where the files are read:
 *   - the game's file loader (h_load_file, FUN_004af8d9: pictures, palettes, L2.eng, the .ENG lists, maps...) and its
 *     file-size function (h_file_size, FUN_004af70c: BATTLES.ENG and the TROOPS lists, which are read whole);
 *   - the HD art (afopen, aexists: lords2hd\ under the game, or the art pack), the sounds (h_mmioOpenA) and the
 *     videos (h_SmackOpen).
 * Never from a mod: saves (*.sav, *.svb, *.sg2), castles.dat (read with the game's own open, and in every save),
 * score.dat, lords2.inf, the ini files and the programs (mods_reserved).
 *
 * A mod's picture hides the HD art made from the game's own: when a mod has Title.pl8, lords2hd\...\title*.bin comes
 * only from that mod or one above it (mods_hd_file), else the mod's own 1x picture shows.
 *
 * Multiplayer: every PC must read the same files. mods_hash() sums the files that win (their names and contents, not
 * the mods' names or order); our dplayx compares it between the players (rules.c). With the same hash the mods are on
 * in the game; otherwise, or without our dplayx, they are off for it (mods_on: the files read from then on are the
 * game's), and the host's rules fall back to the original game, as for players with different patches. */

#define MODS_MAX 32             // mods on at once
#define MOD_FILES_MAX 16384     // files in all of them (the winning one for each name)
#define MOD_NAME 64
#define MOD_REL 120             // a file's name in its mod: lower case, '/' between folders

typedef struct { char dir[MOD_NAME], title[MOD_NAME]; int files; } MOD;
typedef struct { char rel[MOD_REL]; WORD mod; BYTE logged, pad; DWORD size, crc; } MOD_FILE;
static MOD g_mods[MODS_MAX];
static int g_modN;
static MOD_FILE *g_modFiles;    // sorted by rel
static int g_modFileN;
static DWORD g_modHash;         // 0 = no files from mods
static char g_modsDir[MAX_PATH];
static BOOL mods_mp_ok(void);   // (lords2hd.c, by the multiplayer rules: the players' mods match)
static DWORD mp_rules_why(void); // (lords2hd.c: why the host's rules are the original game's, as dplayx says)
#define RU_WHY_OTHER 1          // a player with another patch, or none
#define RU_WHY_MODS 2           // a player with other mods
static DWORD crc_block(DWORD h, const BYTE *p, size_t n);

// A mod's folder name as the ini gives it: a plain name, never a path out of mods\.
static BOOL mods_name_ok(const char *s)
{
	int n = lstrlenA(s);
	if (n <= 0 || n >= MOD_NAME || s[0] == '.' || s[0] == ' ' || s[n - 1] == ' ' || s[n - 1] == '.') return FALSE;
	for (const char *c = s; *c; c++) if ((BYTE)*c < 0x20 || strchr("\\/:*?\"<>|", *c)) return FALSE;
	return TRUE;
}

// The [Mods] lines (GetPrivateProfileSection's: "key=value\0...\0\0") that are on, in order, without repeats.
// Returns how many went into names.
static int mods_parse_list(const char *sec, char names[][MOD_NAME], int max)
{
	int n = 0;
	for (const char *p = sec; *p && n < max; p += lstrlenA(p) + 1) {
		char key[MOD_NAME + 16], *eq;
		while (*p == ' ' || *p == '\t') p++;
		if (*p == ';' || *p == '#') continue;
		lstrcpynA(key, p, sizeof key);
		eq = strchr(key, '=');
		if (!eq) continue;
		const char *v = eq + 1;
		while (eq > key && (eq[-1] == ' ' || eq[-1] == '\t')) eq--;
		*eq = 0;
		while (*v == ' ' || *v == '\t') v++;
		if (atoi(v) == 0 && lstrcmpiA(v, "on") && lstrcmpiA(v, "yes") && lstrcmpiA(v, "true")) continue;
		if (!mods_name_ok(key)) { logf_("mods: [Mods] %s - not a folder name, skipped", key); continue; }
		BOOL dup = FALSE;
		for (int i = 0; i < n; i++) if (!lstrcmpiA(names[i], key)) dup = TRUE;
		if (!dup) lstrcpynA(names[n++], key, MOD_NAME);
	}
	return n;
}

// A file name the game asks for, as a mod's file name ("l2.eng", "lords2hd/sprites/x.bin"): lower case, '/' between
// folders. FALSE: no name a mod may have (a drive, a path out of the folder, too long).
static BOOL mods_rel(const char *name, char *rel, int cap)
{
	while (name[0] == '.' && (name[1] == '\\' || name[1] == '/')) name += 2;
	if (!name[0] || name[0] == '\\' || name[0] == '/' || strchr(name, ':')) return FALSE;
	int n = 0;
	for (const char *c = name; *c; c++) {
		if (n >= cap - 1) return FALSE;
		rel[n++] = *c == '\\' ? '/' : (char)tolower((BYTE)*c);
	}
	rel[n] = 0;
	return !strstr(rel, "..") && !strstr(rel, "//");
}

// Files the game never reads from a mod: the saves, the files that go into them, settings and programs.
static BOOL mods_reserved(const char *rel)
{
	static const char *const kName[] = { "castles.dat", "score.dat", "lords2.inf", "l2.ini", "status.txt", "diverged.txt", "mod.ini" };
	static const char *const kExt[] = { ".sav", ".svb", ".sg2", ".ini", ".dll", ".exe", ".log", ".pak" };
	if (strchr(rel, '/')) return FALSE;   // (in a folder: HD art, the game reads nothing there)
	for (int i = 0; i < (int)(sizeof kName / sizeof *kName); i++) if (!strcmp(rel, kName[i])) return TRUE;
	const char *dot = strrchr(rel, '.');
	for (int i = 0; dot && i < (int)(sizeof kExt / sizeof *kExt); i++) if (!strcmp(dot, kExt[i])) return TRUE;
	return !strncmp(rel, "lords2hd", 8);   // lords2hd.ini, .log, .pak...
}

static int mods_cmp(const void *a, const void *b) { return strcmp(((const MOD_FILE *)a)->rel, ((const MOD_FILE *)b)->rel); }
static const MOD_FILE *mods_find(const char *rel)
{
	if (!g_modFileN) return NULL;
	MOD_FILE key;
	lstrcpynA(key.rel, rel, sizeof key.rel);
	return bsearch(&key, g_modFiles, g_modFileN, sizeof *g_modFiles, mods_cmp);
}
static void mods_path(const MOD_FILE *f, char *out, int cap)
{
	int n = snprintf(out, cap, "%s\\%s\\", g_modsDir, g_mods[f->mod].dir);
	for (const char *c = f->rel; *c && n < cap - 1; c++) out[n++] = *c == '/' ? '\\' : *c;
	if (n < cap) out[n] = 0;
}

// The art the HD layer has for a game file goes by the file's name without its extension ("title" for Title.pl8);
// seasonal and darker versions add to it (town1a_winter_dark.bin).
static void mods_stem(const char *rel, char *stem, int cap)
{
	const char *b = strrchr(rel, '/');
	lstrcpynA(stem, b ? b + 1 : rel, cap);
	char *dot = strrchr(stem, '.');
	if (dot) *dot = 0;
	static const char *const kSuffix[] = { "_dark", "_seasonal", "_spring", "_summer", "_autumn", "_winter" };
	for (BOOL again = TRUE; again;) {
		again = FALSE;
		for (int i = 0; i < (int)(sizeof kSuffix / sizeof *kSuffix); i++) {
			int n = lstrlenA(stem), k = lstrlenA(kSuffix[i]);
			if (n > k && !strcmp(stem + n - k, kSuffix[i])) { stem[n - k] = 0; again = TRUE; }
		}
	}
}
// The highest mod (lowest index) that replaces a game file of this stem and extension (".pl8", ".smk", ".wav"); -1: none.
static int mods_stem_owner(const char *stem, const char *ext)
{
	int best = -1;
	char s[MOD_REL];
	for (int i = 0; i < g_modFileN; i++) {
		const MOD_FILE *f = &g_modFiles[i];
		const char *dot = strrchr(f->rel, '.');
		if (strchr(f->rel, '/') || !dot || strcmp(dot, ext)) continue;
		mods_stem(f->rel, s, sizeof s);
		if (!strcmp(s, stem) && (best < 0 || f->mod < best)) best = f->mod;
	}
	return best;
}

static BOOL mods_on(void) { return g_modFileN > 0 && (!*(int *)0x00553030 || mods_mp_ok()); }

// The game's file `name`, from the mod that wins it: TRUE and its path in out. FALSE: the game's own.
static BOOL mods_game_file(const char *name, char *out, int cap)
{
	char rel[MOD_REL];
	if (!g_modFileN || !name || !mods_rel(name, rel, sizeof rel) || strchr(rel, '/') || mods_reserved(rel) || !mods_on()) return FALSE;
	MOD_FILE *f = (MOD_FILE *)mods_find(rel);
	if (!f) return FALSE;
	mods_path(f, out, cap);
	if (!f->logged) { f->logged = 1; logf_("mods: %s from mods\\%s", rel, g_mods[f->mod].dir); }
	return TRUE;
}

// An HD art file (a path under <game>\lords2hd\): 1 = a mod's, its path in out; 0 = as before (loose or the pack);
// -1 = none, a mod's 1x picture (or video, or sound) stands in for the game file it was made from.
static int mods_hd_file(const char *path, char *out, int cap)
{
	if (!g_modFileN || !path) return 0;
	char prefix[MAX_PATH], rel[MOD_REL], stem[MOD_REL];
	int n = snprintf(prefix, sizeof prefix, "%s\\lords2hd\\", g_gameDir);
	if (_strnicmp(path, prefix, n) || !mods_on()) return 0;
	lstrcpyA(rel, "lords2hd/");
	if (!mods_rel(path + n, rel + 9, sizeof rel - 9)) return 0;
	const MOD_FILE *f = mods_find(rel);
	mods_stem(rel, stem, sizeof stem);
	// (the HD art's folder says which kind of game file it was made from)
	const char *ext = !strncmp(rel + 9, "sound/", 6) || !strncmp(rel + 9, "music/", 6) ? ".wav" : !strncmp(rel + 9, "video", 5) ? ".smk" : ".pl8";
	int owner = mods_stem_owner(stem, ext);
	if (f && (owner < 0 || f->mod <= owner)) { mods_path(f, out, cap); return 1; }
	return owner >= 0 ? -1 : 0;
}

// BATTLES.ENG and the TROOPS lists are read whole into the game's own fixed buffers (FUN_0042aa90, FUN_0042ab9f):
// a mod's longer file is cut to fit (one byte short: the zero after the text stays). 0 = no limit known.
static long mods_size_cap(const char *name)
{
	const char *b = strrchr(name, '\\');
	b = b ? b + 1 : name;
	if (!lstrcmpiA(b, "battles.eng")) return 0x521c90 - 0x51fd50 - 1;   // 8000 bytes at 0x51fd50 (the original 7150)
	if (!lstrcmpiA(b, "troops.eng") || !lstrcmpiA(b, "troops2.eng") || !lstrcmpiA(b, "troops3.eng"))
		return 0x51f3f0 - 0x519a10 - 1;                                   // 23008 at 0x519a10 (the original 22764)
	return 0;
}

// Size and CRC-32 of a file; FALSE if it can't be read.
static BOOL mods_file_crc(const char *path, DWORD *size, DWORD *crc)
{
	HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL);
	if (h == INVALID_HANDLE_VALUE) return FALSE;
	static BYTE buf[1 << 16];
	DWORD got, total = 0, c = ~0u;
	BOOL ok = TRUE;
	while ((ok = ReadFile(h, buf, sizeof buf, &got, NULL)) && got) { c = crc_block(c, buf, got); total += got; }
	CloseHandle(h);
	*size = total; *crc = ~c;
	return ok;
}

static int s_modSorted;   // (mods_init: the files of the mods above the one being read, sorted)
// Every file of mod m under folder (its path) / rel (the name so far, "" or "x/"); the first mod to have a name wins it.
static void mods_walk(int m, const char *folder, const char *rel, int depth)
{
	char pat[MAX_PATH];
	WIN32_FIND_DATAA fd;
	snprintf(pat, sizeof pat, "%s\\*", folder);
	HANDLE h = FindFirstFileA(pat, &fd);
	if (h == INVALID_HANDLE_VALUE) return;
	do {
		if (!strcmp(fd.cFileName, ".") || !strcmp(fd.cFileName, "..") || (fd.dwFileAttributes & FILE_ATTRIBUTE_HIDDEN)) continue;
		char name[MOD_REL], sub[MAX_PATH];
		if (snprintf(name, sizeof name, "%s%s", rel, fd.cFileName) >= (int)sizeof name) continue;
		CharLowerA(name);
		snprintf(sub, sizeof sub, "%s\\%s", folder, fd.cFileName);
		if (fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) {
			if (depth < 6) { lstrcatA(name, "/"); mods_walk(m, sub, name, depth + 1); }
			continue;
		}
		if (!strcmp(name, "mod.ini") || !strncmp(name, "readme", 6)) continue;   // (the mod's own: not the game's)
		if (mods_reserved(name)) { logf_("mods: mods\\%s\\%s - the game never reads this one from a mod, skipped", g_mods[m].dir, fd.cFileName); continue; }
		MOD_FILE key;
		lstrcpynA(key.rel, name, sizeof key.rel);
		if (s_modSorted && bsearch(&key, g_modFiles, s_modSorted, sizeof *g_modFiles, mods_cmp)) continue;   // (a mod above has it)
		if (g_modFileN >= MOD_FILES_MAX) { logf_("mods: more than %d files, the rest skipped", MOD_FILES_MAX); break; }
		MOD_FILE *f = &g_modFiles[g_modFileN];
		memset(f, 0, sizeof *f);
		lstrcpynA(f->rel, name, sizeof f->rel);
		f->mod = (WORD)m;
		if (!mods_file_crc(sub, &f->size, &f->crc)) { logf_("mods: can't read %s, skipped", sub); continue; }
		g_modFileN++;
		g_mods[m].files++;
	} while (FindNextFileA(h, &fd));
	FindClose(h);
}

// The hash the players compare: the winning files' names, sizes and CRCs, in name order. 0 = no files.
static DWORD mods_hash(void)
{
	if (!g_modFileN) return 0;
	DWORD h = ~0u;
	for (int i = 0; i < g_modFileN; i++) {
		const MOD_FILE *f = &g_modFiles[i];
		h = crc_block(h, (const BYTE *)f->rel, lstrlenA(f->rel) + 1);
		h = crc_block(h, (const BYTE *)&f->size, 4);
		h = crc_block(h, (const BYTE *)&f->crc, 4);
	}
	h = ~h;
	return h ? h : 1;
}

// The mods in [Mods] that are on, highest first: "BetterText, RedShields" (each by its mod.ini Name, else its folder).
static void mods_list_text(char *out, int cap)
{
	out[0] = 0;
	for (int i = 0; i < g_modN; i++)
		snprintf(out + lstrlenA(out), cap - lstrlenA(out), "%s%s", i ? ", " : "", g_mods[i].title);
}

// At the start: the list from the ini, each mod's files, the hash. ini: lords2hd.ini's path.
static void mods_init(const char *ini)
{
	g_modN = g_modFileN = 0; g_modHash = 0;
	free(g_modFiles); g_modFiles = NULL;
	snprintf(g_modsDir, sizeof g_modsDir, "%s\\mods", g_gameDir);
	static char sec[32768];
	char names[MODS_MAX][MOD_NAME];
	DWORD got = GetPrivateProfileSectionA("Mods", sec, sizeof sec, ini);
	int n = got ? mods_parse_list(sec, names, MODS_MAX) : 0;
	// the folders that aren't on, for the log
	char pat[MAX_PATH];
	WIN32_FIND_DATAA fd;
	snprintf(pat, sizeof pat, "%s\\*", g_modsDir);
	HANDLE h = FindFirstFileA(pat, &fd);
	if (h != INVALID_HANDLE_VALUE) {
		do {
			if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || fd.cFileName[0] == '.') continue;
			BOOL on = FALSE;
			for (int i = 0; i < n; i++) on |= !lstrcmpiA(names[i], fd.cFileName);
			if (!on) logf_("mods: mods\\%s is not on (add %s=1 to [Mods] in lords2hd.ini)", fd.cFileName, fd.cFileName);
		} while (FindNextFileA(h, &fd));
		FindClose(h);
	}
	if (!n) return;
	g_modFiles = malloc(MOD_FILES_MAX * sizeof *g_modFiles);
	if (!g_modFiles) return;
	DWORD t0 = GetTickCount();
	s_modSorted = 0;
	for (int i = 0; i < n; i++) {
		char dir[MAX_PATH];
		snprintf(dir, sizeof dir, "%s\\%s", g_modsDir, names[i]);
		DWORD a = GetFileAttributesA(dir);
		if (a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_DIRECTORY)) { logf_("mods: [Mods] %s - no folder mods\\%s, skipped", names[i], names[i]); continue; }
		MOD *m = &g_mods[g_modN];
		memset(m, 0, sizeof *m);
		lstrcpynA(m->dir, names[i], sizeof m->dir);
		char modIni[MAX_PATH];
		snprintf(modIni, sizeof modIni, "%s\\mod.ini", dir);
		GetPrivateProfileStringA("Mod", "Name", names[i], m->title, sizeof m->title, modIni);
		if (!m->title[0]) lstrcpynA(m->title, names[i], sizeof m->title);
		mods_walk(g_modN, dir, "", 0);
		g_modN++;
		qsort(g_modFiles, g_modFileN, sizeof *g_modFiles, mods_cmp);
		s_modSorted = g_modFileN;
	}
	g_modHash = mods_hash();
	for (int i = 0; i < g_modN; i++) logf_("mods: %d. %s (mods\\%s): %d file%s", i + 1, g_mods[i].title, g_mods[i].dir, g_mods[i].files, g_mods[i].files == 1 ? "" : "s");
	logf_("mods: %d on, %d files, hash %08lx (%lu ms)", g_modN, g_modFileN, (unsigned long)g_modHash, GetTickCount() - t0);
}
