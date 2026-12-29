// Films: a video whose lords2hd\videohd\<name>.bin says it has a film (the header's last number: its pictures) also has
// <name>.mp4 there: the same scene at FM_W x FM_H and more pictures a second (the castle films: 30, the game's have 12).
// The game's video keeps playing as before, for the sound, the timing and what of it is on screen (hv_*); a thread
// decodes the film (Windows' own decoder, Media Foundation, loaded by hand) and keeps to the video's clock. Its pictures
// go over the doubled frame at 2x (hv_overlay) and, with the graphics card drawing, at their full size (fm_gpu).
// No decoder, or anything that fails: the .bin's pictures, as for every other video.
#define FM_W 1280
#define FM_H 800

// The film's place, in the game's video frames. The video's own frames come unevenly (a message loop shows them), so
// the clock runs on by itself and is only nudged at each of them.
typedef struct { double base, t0, ms, target; BOOL going; } fm_clock;
static double fm_pos(const fm_clock *c, double now)
{
	if (!c->going) return 0;
	double p = c->base + (now - c->t0) / c->ms;
	return max(0.0, min(p, c->target + 2));   // (the game stopped showing frames: no further)
}
// Frame k was just decoded: the one before it is on screen.
static void fm_tick(fm_clock *c, int k, double ms, double now)
{
	double target = max(0, k - 1), p = fm_pos(c, now), err = target - p;
	c->base = !c->going || err > 1.5 || err < -1.5 ? target : p + err * 0.15;
	c->ms = ms >= 10 && ms <= 1000 ? ms : 83.3;
	c->t0 = now; c->target = target; c->going = TRUE;
}
static int fm_pic(double pos, int frames, int pics)   // which of the film's pictures
{
	int k = frames > 0 ? (int)(pos * pics / frames) : 0;
	return max(0, min(pics - 1, k));
}

// NV12 (BT.709, 16-235), the decoder's own format, into BGRX; the colour planes smoothed between their samples.
static void fm_nv12(const BYTE *y, int stride, DWORD *out, int w, int h)
{
	const BYTE *uv = y + (size_t)stride * h;
	int cw = w / 2, chh = h / 2;
	for (int j = 0; j < h; j++) {
		int c0 = j / 2, c1 = max(0, min(chh - 1, c0 + ((j & 1) ? 1 : -1)));
		const BYTE *a = uv + (size_t)stride * c0, *b = uv + (size_t)stride * c1, *l = y + (size_t)stride * j;
		DWORD *o = out + (size_t)w * j;
		for (int i = 0; i < w; i++) {
			int x0 = i / 2, x1 = max(0, min(cw - 1, x0 + ((i & 1) ? 1 : 0)));   // (chroma sits on the even columns)
			int u = (3 * (a[2 * x0] + a[2 * x1]) + b[2 * x0] + b[2 * x1]) - 1024, v = (3 * (a[2 * x0 + 1] + a[2 * x1 + 1]) + b[2 * x0 + 1] + b[2 * x1 + 1]) - 1024;
			int Y = (l[i] - 16) * 76309 + 32768;                                // (u, v: eight times too large)
			int R = (Y + v * 14686) >> 16, G = (Y - u * 1747 - v * 4366) >> 16, B = (Y + u * 17305) >> 16;
			o[i] = (DWORD)(R < 0 ? 0 : R > 255 ? 255 : R) << 16 | (DWORD)(G < 0 ? 0 : G > 255 ? 255 : G) << 8 | (DWORD)(B < 0 ? 0 : B > 255 ? 255 : B);
		}
	}
}
static void fm_half(const DWORD *in, DWORD *out)   // FM_W x FM_H to half of it, each four averaged
{
	for (int y = 0; y < FM_H / 2; y++) {
		const DWORD *a = in + (size_t)2 * y * FM_W, *b = a + FM_W;
		for (int x = 0; x < FM_W / 2; x++, a += 2, b += 2) {
			DWORD rb = (a[0] & 0xff00ff) + (a[1] & 0xff00ff) + (b[0] & 0xff00ff) + (b[1] & 0xff00ff) + 0x20002;
			DWORD g = (a[0] & 0xff00) + (a[1] & 0xff00) + (b[0] & 0xff00) + (b[1] & 0xff00) + 0x200;
			*out++ = ((rb >> 2) & 0xff00ff) | ((g >> 2) & 0xff00);
		}
	}
}

// Everything here but the thread's own data is read and changed under g_lock.
static struct {
	LONG gen;                    // which film; the thread of an older one stops
	fm_clock clock;
	int frames, pics;            // the video's frames, the film's pictures
	DWORD *full, *half;          // the picture to show, both sizes
	int pic;                     // its number, -1: none yet
	unsigned made;               // counts the pictures, for the card's copy
	// where it is in the picture being drawn (present, hv_overlay): under g_lock too, but only the presenter's
	BOOL show;                   // the picture on the card has it
	int x, y;                    // its corner in the game's frame
	BYTE mask[(FM_W / 4) * (FM_H / 4)]; // the game's pixels that show it
	BOOL drawn;                  // hv_overlay drew it in the picture being made (x, y, mask)
	const DWORD *forSrc; int sx; // the finished picture it goes over (put_picture's), and its column there
	volatile LONG closed;        // the game closed the video
} g_fm;
static void fm_place(const DWORD *src, int x) { g_fm.forSrc = src; g_fm.sx = x; }

static volatile LONG g_forcePresent;
struct fm_job { LONG gen; int pics, frames; BYTE *data; DWORD size; HANDLE begun; };   // begun: the first picture is ready, or none will be
typedef HRESULT (WINAPI *MFCreateMFByteStreamOnStream_t)(IStream *, IMFByteStream **);
typedef HRESULT (WINAPI *MFCreateSourceReaderFromByteStream_t)(IMFByteStream *, IMFAttributes *, IMFSourceReader **);
static BOOL fm_current(LONG gen) { return InterlockedCompareExchange(&g_fm.gen, 0, 0) == gen; }

// The next picture into out. FALSE: the end, or no good.
static BOOL fm_next(IMFSourceReader *r, DWORD *out)
{
	for (int tries = 0; tries < 200; tries++) {
		DWORD flags = 0;
		IMFSample *smp = NULL;
		if (FAILED(IMFSourceReader_ReadSample(r, (DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, NULL, &flags, NULL, &smp))) return FALSE;
		if (!smp) { if (flags & (MF_SOURCE_READERF_ENDOFSTREAM | MF_SOURCE_READERF_ERROR)) return FALSE; continue; }
		IMFMediaBuffer *b = NULL;
		BYTE *p = NULL; DWORD len = 0;
		BOOL ok = FALSE;
		if (SUCCEEDED(IMFSample_ConvertToContiguousBuffer(smp, &b)) && SUCCEEDED(IMFMediaBuffer_Lock(b, &p, NULL, &len))) {
			int stride = (int)(len / (FM_H * 3 / 2));
			if (stride >= FM_W && (DWORD)stride * (FM_H * 3 / 2) == len) { fm_nv12(p, stride, out, FM_W, FM_H); ok = TRUE; }
			IMFMediaBuffer_Unlock(b);
		}
		if (b) IMFMediaBuffer_Release(b);
		IMFSample_Release(smp);
		return ok;
	}
	return FALSE;
}

static DWORD WINAPI fm_thread(void *p)
{
	struct fm_job *j = p;
	HMODULE plat = LoadLibraryA("mfplat.dll"), rw = LoadLibraryA("mfreadwrite.dll");
	MFStartup_t start = plat ? (MFStartup_t)GetProcAddress(plat, "MFStartup") : NULL;
	MFShutdown_t stop = plat ? (MFShutdown_t)GetProcAddress(plat, "MFShutdown") : NULL;
	MFCreateMediaType_t newtype = plat ? (MFCreateMediaType_t)GetProcAddress(plat, "MFCreateMediaType") : NULL;
	MFCreateMFByteStreamOnStream_t wrap = plat ? (MFCreateMFByteStreamOnStream_t)GetProcAddress(plat, "MFCreateMFByteStreamOnStream") : NULL;
	MFCreateSourceReaderFromByteStream_t open = rw ? (MFCreateSourceReaderFromByteStream_t)GetProcAddress(rw, "MFCreateSourceReaderFromByteStream") : NULL;
	BOOL com = SUCCEEDED(CoInitializeEx(NULL, COINIT_MULTITHREADED)), mf = FALSE;
	IStream *st = NULL; IMFByteStream *bs = NULL; IMFSourceReader *r = NULL; IMFMediaType *t = NULL, *got = NULL;
	DWORD *full = NULL, *half = NULL;
	const char *why = "Windows Media Foundation is not here";
	DWORD video = (DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM;
	double t0 = perf_now();
	int have = -1, shown = 0, skipped = 0;
	if (!start || !stop || !newtype || !wrap || !open || FAILED(start(MF_VERSION, MFSTARTUP_LITE))) goto done;
	mf = TRUE;
	why = "it can't be decoded";
	ULONG put = 0;
	LARGE_INTEGER zero = { 0 };
	if (FAILED(CreateStreamOnHGlobal(NULL, TRUE, &st)) || FAILED(IStream_Write(st, j->data, j->size, &put)) || put != j->size ||
		FAILED(IStream_Seek(st, zero, STREAM_SEEK_SET, NULL)) || FAILED(wrap(st, &bs)) || FAILED(open(bs, NULL, &r))) goto done;
	free(j->data); j->data = NULL;
	IMFSourceReader_SetStreamSelection(r, (DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE);
	IMFSourceReader_SetStreamSelection(r, video, TRUE);
	if (FAILED(newtype(&t))) goto done;
	IMFMediaType_SetGUID(t, &MF_MT_MAJOR_TYPE, &MFMediaType_Video);
	IMFMediaType_SetGUID(t, &MF_MT_SUBTYPE, &MFVideoFormat_NV12);
	UINT64 size = 0;
	if (FAILED(IMFSourceReader_SetCurrentMediaType(r, video, NULL, t)) || FAILED(IMFSourceReader_GetCurrentMediaType(r, video, &got)) ||
		FAILED(IMFMediaType_GetUINT64(got, &MF_MT_FRAME_SIZE, &size)) || size != ((UINT64)FM_W << 32 | FM_H)) goto done;
	full = malloc((size_t)FM_W * FM_H * 4); half = malloc((size_t)FM_W * FM_H);
	if (!full || !half) goto done;
	BOOL ready = FALSE;   // full, half: picture `have`, decoded and not shown yet
	why = NULL;
	while (fm_current(j->gen)) {
		if (!ready) {
			if (have + 1 >= j->pics) break;
			if (!fm_next(r, full)) { why = have < 0 ? "it can't be decoded" : have + 1 < j->pics ? "it ended early" : NULL; break; }
			have++;
			EnterCriticalSection(&g_lock);
			int want = fm_pic(fm_pos(&g_fm.clock, perf_now()), j->frames, j->pics);
			LeaveCriticalSection(&g_lock);
			if (have < want && have + 1 < j->pics) { skipped++; continue; }   // (late: on to the one due)
			fm_half(full, half);
			ready = TRUE;
		}
		EnterCriticalSection(&g_lock);
		BOOL due = g_fm.gen == j->gen && (g_fm.clock.going || !have) && fm_pic(fm_pos(&g_fm.clock, perf_now()), j->frames, j->pics) >= have;
		if (due) {
			DWORD *a = g_fm.full, *b = g_fm.half;
			g_fm.full = full; g_fm.half = half; full = a; half = b;
			g_fm.pic = have; g_fm.made++;
		}
		LeaveCriticalSection(&g_lock);
		if (!due) {
			if (g_fm.closed && perf_now() - g_fm.clock.t0 > 500) break;
			Sleep(2); continue;
		}
		ready = FALSE; shown++;
		if (j->begun) { logf_("film: picture %d ready after %.0f ms", have, perf_now() - t0); SetEvent(j->begun); CloseHandle(j->begun); j->begun = NULL; }
		if (!full) full = malloc((size_t)FM_W * FM_H * 4);
		if (!half) half = malloc((size_t)FM_W * FM_H);
		InterlockedExchange(&g_forcePresent, 1);   // (the game's own frame may be the same as before)
		mark_dirty();
		if (!full || !half) break;
	}
done:
	if (j->begun) { SetEvent(j->begun); CloseHandle(j->begun); }
	if (why) {   // the .bin's pictures again
		EnterCriticalSection(&g_lock);
		if (g_fm.gen == j->gen) g_fm.pic = -1;
		LeaveCriticalSection(&g_lock);
		logf_("film: %s, the video's own HD frames instead", why);
	}
	else logf_("film: %d of %d pictures shown, %d skipped, %.1f s", shown, j->pics, skipped, (perf_now() - t0) / 1000);
	if (got) IMFMediaType_Release(got);
	if (t) IMFMediaType_Release(t);
	if (r) IMFSourceReader_Release(r);
	if (bs) IMFByteStream_Release(bs);
	if (st) IStream_Release(st);
	if (mf) stop();
	if (com) CoUninitialize();
	free(full); free(half); free(j->data); free(j);
	return 0;
}

static void fm_stop(void)   // no film for the video that plays now
{
	EnterCriticalSection(&g_lock);
	InterlockedIncrement(&g_fm.gen);
	g_fm.pic = -1; g_fm.clock.going = FALSE; InterlockedExchange(&g_fm.closed, 0);
	LeaveCriticalSection(&g_lock);
}

// The video `binPath` (its HD frames) belongs to just opened, with `frames` frames and a film of `pics` pictures.
static void fm_start(const char *binPath, int frames, int pics)
{
	fm_stop();
	if (pics <= 0 || pics > 100000 || frames <= 0) return;
	char path[MAX_PATH], mod[MAX_PATH];
	lstrcpynA(path, binPath, sizeof path);
	char *dot = strrchr(path, '.');
	if (!dot || dot - path + 5 > (int)sizeof path) return;
	lstrcpyA(dot, ".mp4");
	if (mods_hd_file(binPath, mod, sizeof mod) > 0 && mods_hd_file(path, mod, sizeof mod) <= 0) return;   // (a mod's frames, our film)
	AFILE *f = afopen(path);
	if (!f) return;
	struct fm_job *j = calloc(1, sizeof *j);
	afseek(f, 0, SEEK_END);
	long size = aftell(f);
	afseek(f, 0, SEEK_SET);
	if (j && size > 0 && size < 256 << 20) j->data = malloc(size);
	if (!j || !j->data || afread(j->data, 1, size, f) != (size_t)size) { afclose(f); if (j) free(j->data); free(j); return; }
	afclose(f);
	j->size = (DWORD)size; j->pics = pics; j->frames = frames;
	EnterCriticalSection(&g_lock);
	j->gen = g_fm.gen; g_fm.frames = frames; g_fm.pics = pics;
	LeaveCriticalSection(&g_lock);
	// The game waits here for the first picture (about 0.15 s, half a second at the most) before it starts the video: else
	// the clip opened on the .bin's half-size pictures, and the film's first ones were passed over.
	HANDLE ev = CreateEventA(NULL, TRUE, FALSE, NULL);
	if (ev && !DuplicateHandle(GetCurrentProcess(), ev, GetCurrentProcess(), &j->begun, 0, FALSE, DUPLICATE_SAME_ACCESS)) j->begun = NULL;
	BOOL wait = j->begun != NULL;
	HANDLE t = CreateThread(NULL, 0, fm_thread, j, 0, NULL);
	if (t) { CloseHandle(t); if (wait) WaitForSingleObject(ev, 500); }
	else { if (j->begun) CloseHandle(j->begun); free(j->data); free(j); }
	if (ev) CloseHandle(ev);
}
