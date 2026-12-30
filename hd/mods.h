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
 *   - the game's does-this-file-exist (h_file_exists, FUN_004af767): a file only a mod has exists too;
 *   - campaign maps from the map editor (*.l2map, anywhere in a mod): see "Campaign maps" below.
 * Never from a mod: saves (*.sav, *.svb, *.sg2), castles.dat (read with the game's own open, and in every save),
 * score.dat, lords2.inf, the ini files and the programs (mods_reserved).
 *
 * A mod's picture hides the HD art made from the game's own: when a mod has Title.pl8, lords2hd\...\title*.bin comes
 * only from that mod or one above it (mods_hd_file), else the mod's own 1x picture shows.
 *
 * Multiplayer: every PC must read the same files. mods_hash() sums the files that win (their names and contents, not
 * the mods' names or order; a map's contents only); our dplayx compares it between the players (rules.c). With the same hash the mods are on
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
	static const char *const kSuffix[] = { "_190", "_dark", "_seasonal", "_spring", "_summer", "_autumn", "_winter" };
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

static BOOL mods_is_map(const MOD_FILE *f)   // a campaign map from the map editor
{
	int n = lstrlenA(f->rel);
	return n >= 7 && !strcmp(f->rel + n - 6, ".l2map");
}
static int mods_map_cmp(const void *a, const void *b)   // two maps by their contents
{
	const MOD_FILE *x = *(const MOD_FILE *const *)a, *y = *(const MOD_FILE *const *)b;
	return x->crc != y->crc ? (x->crc < y->crc ? -1 : 1) : x->size != y->size ? (x->size < y->size ? -1 : 1) : 0;
}

// The hash the players compare: the winning files' names, sizes and CRCs, in name order. 0 = no files. Maps go by their
// contents alone: a browser saves a second download as "Alaska (1).l2map", and that player's map was "other mods" for the
// rest, so nobody could play it (2026-12-30). The same map twice counts once.
static DWORD mods_hash(void)
{
	if (!g_modFileN) return 0;
	DWORD h = ~0u;
	const MOD_FILE **map = malloc(g_modFileN * sizeof *map);
	int maps = 0;
	for (int i = 0; map && i < g_modFileN; i++) if (mods_is_map(&g_modFiles[i])) map[maps++] = &g_modFiles[i];
	if (maps) qsort(map, maps, sizeof *map, mods_map_cmp);
	for (int i = 0; i < maps; i++) {
		if (i && !mods_map_cmp(&map[i - 1], &map[i])) continue;
		h = crc_block(h, (const BYTE *)"map", 4);
		h = crc_block(h, (const BYTE *)&map[i]->size, 4);
		h = crc_block(h, (const BYTE *)&map[i]->crc, 4);
	}
	free(map);
	for (int i = 0; i < g_modFileN; i++) {
		const MOD_FILE *f = &g_modFiles[i];
		if (mods_is_map(f)) continue;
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

// ---------------------------------------------------------------------------------------------
// Campaign maps from the community map editor (L2EditII, 2018): a mod's *.l2map files go into the game's empty map
// slots 24-39, in the order of the maps' own names (not the files'), the way a "map pack" installs
// them, without changing a file. Format (facts from open-lords2's docs/formats/l2map.md, MIT):
//   0x00000  32961 bytes  one L2_maps.dat record (six 64x64 planes, then a 65x129 layer)
//   0x080C1  49345 bytes  that map's quarter of a mapNN.pl8 (the map list's minimap: five frames' pixels)
//   0x140C2  18 strings   the map's name, county 0's (the land outside the counties), counties 1-16
// The game reads slot s from L2_maps.dat at s * 0x80C1 and its minimap from map<s/4+1>.pl8's quarter s&3, and lists a
// slot only when that .pl8 exists (FUN_0046a101); its names are L2.eng group 101 (map s) and group 100 (s*20 + n).
// So: the loader returns the record and a made-up map07-map10.pl8, the existence check says yes to those, the map
// list leaves out the made-up files' empty slots, and the names go into the L2.eng the game reads.
#define L2MAP_REC 0x80c1
#define L2MAP_MINI 49345
#define L2MAP_BIN (L2MAP_REC + L2MAP_MINI)
#define L2MAP_FIRST 24
#define L2MAP_SLOTS 16
#define L2MAP_PL8_HEAD (8 + 20 * 16)
#define L2MAP_PL8_SIZE (L2MAP_PL8_HEAD + 4 * L2MAP_MINI)
#define L2MAP_NAME 24
#define L2MAP_SHOWN 104     // as wide as a name shows in the map list (l2map_short)
#define L2MAP_COUNTY 32
typedef struct { BYTE *data; char name[L2MAP_NAME], county[17][L2MAP_COUNTY], rel[MOD_REL]; } L2MAP;
static L2MAP g_maps[L2MAP_SLOTS];   // slot 24 + i; data NULL: none
static int g_mapN;
// A loaded campaign's own map, when its slot holds another one now (maps_for_save): it stands in for that slot.
static L2MAP g_saveMap;
static int g_saveSlot = -1;   // 0-15, -1: none
static BOOL g_mapsReading;    // a save is being read and its map wasn't looked for yet (h_save_read, h_mini_load)
static BYTE *g_engBuf;        // the game's L2.eng in memory, how long it is and its room (maps_eng)
static int g_engLen, g_engCap;
static const L2MAP *map_slot(int i) { return i == g_saveSlot ? &g_saveMap : &g_maps[i]; }

static void maps_free(void)
{
	free(g_saveMap.data);
	memset(&g_saveMap, 0, sizeof g_saveMap);
	g_saveSlot = -1;
	g_engBuf = NULL; g_engLen = g_engCap = 0;
	for (int i = 0; i < L2MAP_SLOTS; i++) free(g_maps[i].data);
	memset(g_maps, 0, sizeof g_maps);
	g_mapN = 0;
}

// One string of the file's tail into out: printable, trimmed, cut to cap; def when there is none.
static const BYTE *l2map_string(const BYTE *p, const BYTE *end, char *out, int cap, const char *def)
{
	int n = 0;
	const BYTE *q = p;
	for (; q < end && *q; q++)
		if (n < cap - 1 && (n || *q != ' ')) out[n++] = *q < 0x20 ? ' ' : (char)*q;
	while (n && out[n - 1] == ' ') n--;
	out[n] = 0;
	if (!n) lstrcpynA(out, def, cap);
	return q < end ? q + 1 : end;
}

// A map's name cut to what the map list has room for (a longer one ran over its scroll bar), by the width of the list's
// letters (Fntl2_14.pl8, from the space on; the game's own names are 103 wide at most); a number at its end stays, so
// "VoncamSea5Player 2" and "... 3" are still two names: "VoncamSe 2".
static int l2map_width(const char *s, int n)
{
	static const BYTE kW[95] = { 4, 3, 8, 4, 4, 11, 4, 4, 5, 5, 6, 7, 4, 5, 3, 6, 10, 9, 9, 10, 11, 10, 10, 10, 10, 10, 3, 4, 4, 5, 4, 7, 4,
		18, 18, 15, 15, 17, 18, 16, 18, 16, 13, 18, 17, 22, 18, 16, 18, 18, 17, 16, 17, 17, 16, 22, 17, 17, 14, 4, 10, 4, 4, 4, 4,
		10, 9, 8, 9, 8, 8, 10, 10, 5, 5, 9, 5, 15, 10, 8, 9, 8, 8, 10, 7, 10, 9, 15, 10, 10, 9, 4, 4, 4, 4 };
	int w = 0;
	for (int i = 0; i < n; i++) w += (BYTE)s[i] >= 32 && (BYTE)s[i] < 127 ? kW[(BYTE)s[i] - 32] : 10;
	return w;
}
static void l2map_short(char *s)
{
	int n = lstrlenA(s), d = n;
	if (l2map_width(s, n) <= L2MAP_SHOWN) return;
	while (d && isdigit((BYTE)s[d - 1])) d--;
	int tail = n - d;                                 // digits at the end
	if (tail > 3) { tail = 0; d = n; }
	int room = L2MAP_SHOWN - (tail ? l2map_width(s + d, tail) + l2map_width(" ", 1) : 0), keep = d;
	while (keep && (s[keep - 1] == ' ' || l2map_width(s, keep) > room)) keep--;
	if (tail) { s[keep++] = ' '; memmove(s + keep, s + d, tail); keep += tail; }
	s[keep] = 0;
}

// A .l2map file read whole (b, n bytes) into m; stem: its file name, for a map without a name. FALSE: not a map.
static BOOL l2map_parse(const BYTE *b, DWORD n, const char *stem, L2MAP *m)
{
	memset(m, 0, sizeof *m);
	if (n < L2MAP_BIN) return FALSE;
	BOOL county = FALSE;
	for (int i = 0; i < 4096; i++) {   // plane 5: each tile's county, 1-16 (0 outside them; some maps mark with 32)
		BYTE c = b[0x5000 + i];
		if (c > 16 && c != 32) return FALSE;
		county |= c >= 1 && c <= 16;
	}
	if (!county) return FALSE;
	const BYTE *p = b + L2MAP_BIN, *end = b + n;
	p = l2map_string(p, end, m->name, sizeof m->name, stem);
	l2map_short(m->name);
	for (int c = 0; c <= 16; c++) {
		char def[8];
		snprintf(def, sizeof def, "CTY%d", c);
		p = l2map_string(p, end, m->county[c], sizeof m->county[c], def);
	}
	m->data = malloc(L2MAP_BIN);
	if (!m->data) return FALSE;
	memcpy(m->data, b, L2MAP_BIN);
	return TRUE;
}

// A map file read into m, its size checked; stem: its file name, for a map without a name.
static BOOL maps_load(const MOD_FILE *f, const char *stem, L2MAP *m)
{
	char path[MAX_PATH];
	mods_path(f, path, sizeof path);
	BYTE *b = malloc(f->size);
	DWORD got = 0;
	HANDLE h = b ? CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL) : INVALID_HANDLE_VALUE;
	if (h != INVALID_HANDLE_VALUE) { ReadFile(h, b, f->size, &got, NULL); CloseHandle(h); }
	BOOL ok = b && got == f->size && l2map_parse(b, got, stem, m);
	free(b);
	return ok;
}
typedef struct { char name[L2MAP_NAME]; const MOD_FILE *f; } MAP_ORDER;
static int maps_order_cmp(const void *a, const void *b)
{
	const MAP_ORDER *x = a, *y = b;
	int c = strcmp(x->name, y->name);
	return c ? c : mods_map_cmp(&x->f, &y->f);
}

// After the mods are read: their .l2map files into the slots, by the name inside the map (none: before the others), then
// by contents. So the same maps get the same slots on every PC, whatever their files are called there (mods_hash).
static void maps_init(void)
{
	maps_free();
	MAP_ORDER *order = g_modFileN ? calloc(g_modFileN, sizeof *order) : NULL;
	int n = 0;
	for (int i = 0; order && i < g_modFileN; i++) {
		const MOD_FILE *f = &g_modFiles[i];
		if (!mods_is_map(f)) continue;
		char path[MAX_PATH];
		mods_path(f, path, sizeof path);
		if (f->size < L2MAP_BIN || f->size > L2MAP_BIN + 4096) { logf_("maps: %s is %lu bytes, not a map from the map editor, skipped", path, (unsigned long)f->size); continue; }
		L2MAP m;
		if (!maps_load(f, "", &m)) { logf_("maps: %s is not a map from the map editor (its counties don't read), skipped", path); continue; }
		free(m.data);
		memcpy(order[n].name, m.name, sizeof m.name);
		order[n++].f = f;
	}
	if (n) qsort(order, n, sizeof *order, maps_order_cmp);
	for (int i = 0; i < n; i++) {
		const MOD_FILE *f = order[i].f;
		if (i && !maps_order_cmp(&order[i - 1], &order[i])) { logf_("maps: mods\\%s\\%s is the same map as %s, skipped", g_mods[f->mod].dir, f->rel, order[i - 1].f->rel); continue; }
		if (g_mapN >= L2MAP_SLOTS) { logf_("maps: mods\\%s\\%s - the 16 free map slots are full, skipped", g_mods[f->mod].dir, f->rel); continue; }
		char stem[MOD_REL];
		const char *slash = strrchr(f->rel, '/');
		lstrcpynA(stem, slash ? slash + 1 : f->rel, sizeof stem);
		stem[lstrlenA(stem) - 6] = 0;
		L2MAP *m = &g_maps[g_mapN];
		if (maps_load(f, stem, m)) {
			lstrcpynA(m->rel, f->rel, sizeof m->rel);
			int counties = 0;
			for (int c = 1; c <= 16; c++) for (int t = 0; t < 4096; t++) if (m->data[0x5000 + t] == c) { counties++; break; }
			logf_("maps: slot %d (of 0-59): %s (%d counties) from mods\\%s\\%s", L2MAP_FIRST + g_mapN, m->name, counties, g_mods[f->mod].dir, f->rel);
			g_mapN++;
		}
	}
	free(order);
}

static BOOL maps_on(void) { return g_mapN > 0 && mods_on(); }
// map07.pl8-map10.pl8 when a map came into one of its four slots: 0-3 (which file), else -1.
static int maps_pl8_file(const char *name)
{
	const char *b = strrchr(name, '\\');
	b = b ? b + 1 : name;
	if (!maps_on() || lstrlenA(b) != 9 || _strnicmp(b, "map", 3) || !isdigit((BYTE)b[3]) || !isdigit((BYTE)b[4]) || lstrcmpiA(b + 5, ".pl8")) return -1;
	int k = (b[3] - '0') * 10 + (b[4] - '0') - 1 - L2MAP_FIRST / 4;
	if (k < 0 || k >= L2MAP_SLOTS / 4) return -1;
	for (int q = 0; q < 4; q++) if (map_slot(k * 4 + q)->data) return k;
	return -1;
}

// The made-up mapNN.pl8 file k (maps_pl8_file): the game's 20-frame header (each quarter: two 128x128 minimaps, two
// 64x64 and a 65x129 frame the game doesn't read), then the four slots' quarters (an empty slot's: zeros).
static int maps_pl8_read(int k, BYTE *buf, unsigned size, long offset)
{
	static const WORD kWH[5][2] = { { 128, 128 }, { 128, 128 }, { 64, 64 }, { 64, 64 }, { 65, 129 } };
	static const WORD kXY[5][2] = { { 3, 0x01 }, { 3, 0x85 }, { 1, 0x109 }, { 0x45, 0x109 }, { 1, 0x14c } };
	BYTE head[L2MAP_PL8_HEAD];
	static const BYTE kTop[8] = { 0x00, 0x00, 0x14, 0x00, 0x11, 0x00, 0x00, 0x0e };
	memset(head, 0, sizeof head);
	memcpy(head, kTop, 8);
	DWORD at = L2MAP_PL8_HEAD;
	for (int f = 0; f < 20; f++) {
		BYTE *e = head + 8 + f * 16;
		int q = f / 5, j = f % 5;
		*(WORD *)(e + 0) = kWH[j][0];
		*(WORD *)(e + 2) = kWH[j][1];
		*(DWORD *)(e + 4) = at;
		*(WORD *)(e + 8) = (WORD)(kXY[j][0] + q * 0x88);
		*(WORD *)(e + 10) = kXY[j][1];
		at += kWH[j][0] * kWH[j][1];
	}
	if (offset < 0 || offset >= L2MAP_PL8_SIZE) return 0;
	int n = (int)min((long)size, L2MAP_PL8_SIZE - offset);
	for (int i = 0; i < n; i++) {
		long o = offset + i;
		if (o < L2MAP_PL8_HEAD) { buf[i] = head[o]; continue; }
		long r = o - L2MAP_PL8_HEAD;
		const L2MAP *m = map_slot(k * 4 + r / L2MAP_MINI);
		buf[i] = m->data ? m->data[L2MAP_REC + r % L2MAP_MINI] : 0;
	}
	return n;
}

// L2_maps.dat as read (n bytes at offset into buf): the imported slots' records over the empty ones.
static void maps_dat_overlay(const char *name, BYTE *buf, int n, long offset)
{
	const char *b = strrchr(name, '\\');
	b = b ? b + 1 : name;
	if (n <= 0 || offset < 0 || lstrcmpiA(b, "l2_maps.dat") || !maps_on()) return;
	for (int i = 0; i < L2MAP_SLOTS; i++) {
		const BYTE *rec = map_slot(i)->data;
		if (!rec) continue;
		long s = (long)(L2MAP_FIRST + i) * L2MAP_REC, from = max(offset, s), to = min(offset + n, s + L2MAP_REC);
		if (from < to) memcpy(buf + (from - offset), rec + (from - s), to - from);
	}
}

// L2.eng in memory (n bytes, room for cap): string `index` of `group` becomes text, the way the game finds it
// (FUN_004018d7: the group's offset at 8 + group*4, then index strings on, each ended by a zero). Returns the new
// length, or n when it can't (no such string, no room).
static int eng_set(BYTE *buf, int n, int cap, int group, int index, const char *text)
{
	if (n < 16 || memcmp(buf, "Textfile", 8)) return n;
	DWORD first = (DWORD)n;
	int groups = 0;
	for (int g = 0; 8 + g * 4 + 4 <= (int)first; g++) {
		DWORD o = *(DWORD *)(buf + 8 + g * 4) & 0xffffff;
		if (o && o < first) first = o;
		groups = g + 1;
	}
	if (group < 0 || group >= groups) return n;
	int p = (int)(*(DWORD *)(buf + 8 + group * 4) & 0xffffff);
	if (p < (int)first || p >= n) return n;
	for (int k = index; k > 0 && p < n; p++)
		if (!buf[p] && (buf[p - 1] > 0x1f || !buf[p - 1])) k--;
	while (p < n && buf[p] < 0x20) p++;
	int e = p;
	while (e < n && buf[e]) e++;
	if (e >= n) return n;
	int len = lstrlenA(text), d = len - (e - p);
	if (!len || n + d > cap) return n;
	memmove(buf + e + d, buf + e, n - e);
	memcpy(buf + p, text, len);
	for (int g = 0; g < groups; g++) {
		DWORD *o = (DWORD *)(buf + 8 + g * 4);
		if ((int)(*o & 0xffffff) > p) *o += d;
	}
	return n + d;
}

// The names of slot i's map (0-15) into L2.eng. Returns the new length.
static int maps_names(BYTE *buf, int n, int cap, int i)
{
	const L2MAP *m = map_slot(i);
	int s = L2MAP_FIRST + i;
	n = eng_set(buf, n, cap, 101, s, m->name);
	for (int c = 0; c <= 16; c++) n = eng_set(buf, n, cap, 100, s * 20 + c, m->county[c]);
	return n;
}

// L2.eng as the game read it whole (n bytes into a buffer of cap): the imported maps' names. Returns the new length.
static int maps_eng(const char *name, BYTE *buf, int n, int cap, long offset)
{
	const char *b = strrchr(name, '\\');
	b = b ? b + 1 : name;
	if (n <= 0 || offset || lstrcmpiA(b, "l2.eng") || !maps_on()) return n;
	for (int i = 0; i < g_mapN; i++) n = maps_names(buf, n, cap, i);
	g_engBuf = buf; g_engLen = n; g_engCap = cap;
	return n;
}

// Maps from web links (weblink.h): each in a folder of its own, mods\web-<its name on the site>.
#define WEB_PREFIX "web-"
static BOOL web_folder(const char *dir) { return !_strnicmp(dir, WEB_PREFIX, sizeof WEB_PREFIX - 1); }

// A whole .l2map file. FALSE: not there, or not a map.
static BOOL l2map_read(const char *path, const char *stem, L2MAP *m)
{
	static BYTE b[L2MAP_BIN + 4096 + 1];
	DWORD got = 0;
	HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
	if (h == INVALID_HANDLE_VALUE) return FALSE;
	BOOL ok = ReadFile(h, b, sizeof b, &got, NULL);
	CloseHandle(h);
	return ok && got < sizeof b && l2map_parse(b, got, stem, m);
}

// A save holds the map's cells and its slot, not which map that was: with another map in the slot now, the campaign
// would show that one's minimap and names. The counties of the cells tell which map it is (nothing changes them in a
// game): it is looked for among the maps that are on and those from web links that are off.
#define SAVE_GRID ((const BYTE *)0x00522f90)   // 64 x 64 cells of 8 bytes; the last is the county (L2MAP plane 5)
static BOOL save_is_on(const L2MAP *m)
{
	if (!m->data) return FALSE;
	for (int i = 0; i < 4096; i++) if (SAVE_GRID[i * 8 + 7] != m->data[0x5000 + i]) return FALSE;
	return TRUE;
}
static void maps_save_names(int slot)   // slot 0-15's names into the game's L2.eng in memory
{
	if (g_engBuf && map_slot(slot)->data) g_engLen = maps_names(g_engBuf, g_engLen, g_engCap, slot);
}
static void maps_save_clear(void)
{
	int was = g_saveSlot;
	if (was < 0) return;
	free(g_saveMap.data);
	memset(&g_saveMap, 0, sizeof g_saveMap);
	g_saveSlot = -1;
	maps_save_names(was);
}
// Through the folders of maps from web links for the save's own, into g_saveMap.
static BOOL maps_save_find(void)
{
	char pat[MAX_PATH];
	WIN32_FIND_DATAA fd, ff;
	BOOL found = FALSE;
	snprintf(pat, sizeof pat, "%s\\" WEB_PREFIX "*", g_modsDir);
	HANDLE h = FindFirstFileA(pat, &fd);
	if (h == INVALID_HANDLE_VALUE) return FALSE;
	do {
		if (!(fd.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) || !web_folder(fd.cFileName)) continue;
		snprintf(pat, sizeof pat, "%s\\%s\\*.l2map", g_modsDir, fd.cFileName);
		HANDLE f = FindFirstFileA(pat, &ff);
		if (f == INVALID_HANDLE_VALUE) continue;
		do {
			char path[MAX_PATH];
			if (snprintf(path, sizeof path, "%s\\%s\\%s", g_modsDir, fd.cFileName, ff.cFileName) >= (int)sizeof path) continue;
			if (!l2map_read(path, fd.cFileName, &g_saveMap)) continue;
			if ((found = save_is_on(&g_saveMap))) { lstrcpynA(g_saveMap.rel, fd.cFileName, sizeof g_saveMap.rel); break; }
			free(g_saveMap.data);
			memset(&g_saveMap, 0, sizeof g_saveMap);
		} while (FindNextFileA(f, &ff));
		FindClose(f);
	} while (!found && FindNextFileA(h, &fd));
	FindClose(h);
	return found;
}
// While a save is read: its cells are in, its minimap comes next (h_mini_load). (In a multiplayer game only among the maps that are
// on: those are the same for every player, the ones from web links that are off needn't be.)
static void maps_for_save(void)
{
	maps_save_clear();
	int slot = *(int *)0x0053f034 - L2MAP_FIRST;
	if (slot < 0 || slot >= L2MAP_SLOTS || !maps_on() || save_is_on(&g_maps[slot])) return;
	BOOL found = FALSE;
	for (int i = 0; i < L2MAP_SLOTS && !found; i++) {
		if (!save_is_on(&g_maps[i])) continue;
		g_saveMap = g_maps[i];
		g_saveMap.data = malloc(L2MAP_BIN);
		if (!g_saveMap.data) { memset(&g_saveMap, 0, sizeof g_saveMap); return; }
		memcpy(g_saveMap.data, g_maps[i].data, L2MAP_BIN);
		found = TRUE;
	}
	if (!found && (*(int *)0x00553030 || !maps_save_find())) {
		if (g_maps[slot].data) logf_("maps: this save is not on %s, the map in its slot %d now, and its own isn't in mods", g_maps[slot].name, L2MAP_FIRST + slot);
		return;
	}
	g_saveSlot = slot;
	maps_save_names(slot);
	logf_("maps: this save is on %s (%s): used for it in slot %d", g_saveMap.name, g_saveMap.rel, L2MAP_FIRST + slot);
}

// After the game made its map list (FUN_0046a101: the slots whose mapNN.pl8 exists, at 0x50a460, how many at
// 0x554018): the made-up files' empty slots out.
static void maps_list_filter(void)
{
	BYTE *list = (BYTE *)0x0050a460;
	int *count = (int *)0x00554018, n = 0;
	if (!maps_on()) return;
	for (int i = 0; i < *count && i < 60; i++) {
		int s = list[i];
		if (s >= L2MAP_FIRST && s < L2MAP_FIRST + L2MAP_SLOTS && !g_maps[s - L2MAP_FIRST].data) {
			char f[16];
			snprintf(f, sizeof f, "map%02d.pl8", s / 4 + 1);
			if (maps_pl8_file(f) >= 0) continue;
		}
		list[n++] = (BYTE)s;
	}
	for (int i = n; i < *count && i < 60; i++) list[i] = 0;
	*count = n;
}

// At the start: the list from the ini, each mod's files, the hash. ini: lords2hd.ini's path.
static void mods_init(const char *ini)
{
	maps_free();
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
	maps_init();
}
