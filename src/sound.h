/* ------------------------------------------------------------------ sound
 * The game plays its music through MCI and its effects through waveOut.  On some PCs these old ways
 * stutter as soon as any program opens the microphone, which Nvidia's recorder does, while everything
 * that uses WASAPI stays clean.  So the few functions the game calls are answered here: one thread mixes
 * all sounds and hands them to Windows through WASAPI, marked as media.  Sound=0 in the settings, or
 * a WASAPI that does not start, leaves everything to Windows as before.  Films keep their own sound.
 * The recordings showed what goes wrong: mono, cut at 8 kHz, music fading away - the noise cancelling for
 * calls, applied to the game.  So the stream is asked for "raw", without such effects (SoundRaw=0: with them). */
#include <mmreg.h>
#include <mmdeviceapi.h>
#include <audioclient.h>
static const GUID s_enum = { 0xBCDE0395, 0xE52F, 0x467C, { 0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E } }, s_ienum = { 0xA95664D2, 0x9614, 0x4F35, { 0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6 } },
    s_client = { 0x1CB9AD4C, 0xDBFA, 0x4C32, { 0xB1, 0x78, 0xC2, 0xF5, 0x68, 0xA7, 0x03, 0xB2 } }, s_client2 = { 0x726778CD, 0xF60A, 0x4EDA, { 0x82, 0xDE, 0xE4, 0x76, 0x10, 0xCD, 0x78, 0xAA } },
    s_render = { 0xF294ACFC, 0x3146, 0x4483, { 0xA7, 0xBF, 0xAD, 0xDC, 0xA7, 0xC2, 0x60, 0xE2 } };
#define SND_AHEAD 90            /* milliseconds of sound kept ready */
#define TAPS 16
#define PHASES 256
typedef struct { int rate, ch, bits; } Fmt;
typedef struct { Fmt f; double pos; float hist[TAPS][2]; int hn; } Rs;      /* resampler: the last TAPS source frames */
typedef struct Wave { struct Wave *next; Fmt f; Rs r; WAVEHDR *head, *cur; DWORD off, loops; WAVEHDR *loop; DWORD cb, inst, how; int closing, left; } Wave;
typedef struct Note { struct Note *next; Wave *w; DWORD cb, inst, how; UINT msg; WAVEHDR *h; } Note;
#define MUSIC_DEV 0x5a5
static struct {
    CRITICAL_SECTION cs; volatile int up, failed; HANDLE ready; Wave *waves; Note *notes, **tail; float tab[PHASES + 1][TAPS]; int tabrate, tabsrc;
    float (*mix)[2]; int mixn; LONG gaps;
} S;
typedef struct {
    volatile int open; char name[MAX_PATH]; Fmt f; BYTE *data; DWORD size, base; volatile DWORD got; volatile LONG gen; LONG loading; HANDLE file; Rs r; DWORD pos, end; int mode, tf; HWND note; int wants; HANDLE thread;
} Deck;                            /* one opened music file; positions in source frames */
/* The game keeps two open at once: the piece in the background and the sound of an event.  Each needs a number of its own. */
#define DECKS 6
static Deck g_deck[DECKS];

static int fmt_ok(Fmt f) { return (f.ch == 1 || f.ch == 2) && (f.bits == 8 || f.bits == 16) && f.rate >= 4000 && f.rate <= 192000; }
static void snd_frame(const Fmt *f, const BYTE *p, float *o)
{
    int c; for (c = 0; c < f->ch; c++) o[c] = f->bits == 8 ? (p[c] - 128) / 128.f : ((const short *)p)[c] / 32768.f;
    if (f->ch == 1) o[1] = o[0];
}
static void rs_reset(Rs *r, Fmt f) { memset(r, 0, sizeof *r); r->f = f; r->pos = 1; }
static void rs_table(float (*tab)[TAPS], double cut)     /* windowed sinc */
{
    int p, t; for (p = 0; p <= PHASES; p++) { double s = 0; for (t = 0; t < TAPS; t++) {
        double x = t - (TAPS / 2 - 1) - (double)p / PHASES, w = .5 + .5 * cos(M_PI * x / (TAPS / 2)); if (fabs(x) >= TAPS / 2) w = 0;
        tab[p][t] = (float)(w * (fabs(x) < 1e-9 ? cut : sin(M_PI * x * cut) / (M_PI * x))); s += tab[p][t]; }
        for (t = 0; t < TAPS; t++) tab[p][t] /= (float)s; }
}
/* Adds n frames at the rate out; next() gives one source frame, 0 when there is none.  Result: frames made */
static int rs_mix(Rs *r, float (*o)[2], int n, int out, int (*next)(void *, float *), void *u)
{
    double step = (double)r->f.rate / out; int i, t;
    for (i = 0; i < n; i++) {
        while (r->pos >= 1) { float s[2]; if (!next(u, s)) return i; memmove(r->hist, r->hist + 1, sizeof r->hist - sizeof r->hist[0]); r->hist[TAPS - 1][0] = s[0]; r->hist[TAPS - 1][1] = s[1]; r->pos -= 1; }
        if (step == 1) { o[i][0] += r->hist[TAPS - 1][0]; o[i][1] += r->hist[TAPS - 1][1]; }
        else { double q = r->pos * PHASES; int p = (int)q; float k = (float)(q - p), a = 0, b = 0;
            for (t = 0; t < TAPS; t++) { float w = S.tab[p][t] + (S.tab[p + 1][t] - S.tab[p][t]) * k; a += r->hist[t][0] * w; b += r->hist[t][1] * w; }
            o[i][0] += a; o[i][1] += b; }
        r->pos += step;
    }
    return n;
}
static void snd_note(Wave *w, UINT msg, WAVEHDR *h)          /* told to the game outside the lock */
{
    Note *n; if (!w->how) return; n = calloc(1, sizeof *n); n->w = w; n->cb = w->cb; n->inst = w->inst; n->how = w->how; n->msg = msg; n->h = h;
    if (!S.tail) S.tail = &S.notes; *S.tail = n; S.tail = &n->next;
}
static void snd_tell(void)
{
    Note *n, *x; EnterCriticalSection(&S.cs); n = S.notes; S.notes = NULL; S.tail = &S.notes; LeaveCriticalSection(&S.cs);
    for (; n; n = x) { x = n->next;
        if (n->how == CALLBACK_WINDOW) PostMessageA((HWND)n->cb, n->msg, (WPARAM)n->w, (LPARAM)n->h);
        else if (n->how == CALLBACK_THREAD) PostThreadMessageA(n->cb, n->msg, (WPARAM)n->w, (LPARAM)n->h);
        else if (n->how == CALLBACK_EVENT) SetEvent((HANDLE)n->cb);
        else if (n->how == CALLBACK_FUNCTION) ((void (CALLBACK *)(HWAVEOUT, UINT, DWORD, DWORD, DWORD))n->cb)((HWAVEOUT)n->w, n->msg, n->inst, (DWORD)n->h, 0);
        free(n); }
}
static void snd_done(Wave *w, WAVEHDR *h) { h->dwFlags = (h->dwFlags & ~WHDR_INQUEUE) | WHDR_DONE; snd_note(w, MM_WOM_DONE, h); }
static int wave_next(void *u, float *o)
{
    Wave *w = u; int fs = w->f.ch * w->f.bits / 8;
    for (;;) {
        WAVEHDR *h = w->cur;
        if (!h) { if (w->left > 0) { w->left--; o[0] = o[1] = 0; return 1; } return 0; }          /* let the resampler ring out */
        if (!w->off && (h->dwFlags & WHDR_BEGINLOOP) && w->loop != h) { w->loop = h; w->loops = h->dwLoops ? h->dwLoops : 1; }
        if (w->off + fs <= h->dwBufferLength) { snd_frame(&w->f, (BYTE *)h->lpData + w->off, o); w->off += fs; w->left = TAPS; return 1; }
        w->off = 0;
        if ((h->dwFlags & WHDR_ENDLOOP) && w->loop && --w->loops) { w->cur = w->loop; continue; }
        if (w->loop && !(h->dwFlags & WHDR_ENDLOOP)) { w->cur = h->lpNext; if (w->cur) continue; }
        w->loop = NULL; w->cur = h->lpNext;
        while (w->head != w->cur) { WAVEHDR *d = w->head; w->head = d->lpNext; d->lpNext = NULL; snd_done(w, d); }
    }
}
static int music_next(void *u, float *o)
{
    Deck *M = u;
    int fs = M->f.ch * M->f.bits / 8; if (M->pos >= M->end || (M->pos + 1) * fs > M->got) return 0;
    snd_frame(&M->f, M->data + M->pos * fs, o); M->pos++; return 1;
}
static int deck_id(Deck *M) { return MUSIC_DEV + (int)(M - g_deck); }
static void music_note(Deck *M, int what) { if (M->wants) { M->wants = 0; PostMessageA(M->note, MM_MCINOTIFY, what, deck_id(M)); } }
static void snd_mix(int n, int rate)
{
    Wave *w; Deck *M; if (n > S.mixn) { S.mix = realloc(S.mix, n * sizeof *S.mix); S.mixn = n; } memset(S.mix, 0, n * sizeof *S.mix);
    EnterCriticalSection(&S.cs);
    for (M = g_deck; M < g_deck + DECKS; M++) if (M->open && M->mode == MCI_MODE_PLAY) { rs_mix(&M->r, S.mix, n, rate, music_next, M); if (M->pos >= M->end) { M->mode = MCI_MODE_STOP; music_note(M, MCI_NOTIFY_SUCCESSFUL); } }
    for (w = S.waves; w; w = w->next) if (w->cur || w->left) rs_mix(&w->r, S.mix, n, rate, wave_next, w);
    LeaveCriticalSection(&S.cs); snd_tell();
}
static void snd_put(BYTE *b, int n, const WAVEFORMATEX *f, int fl)
{
    int i, c; for (i = 0; i < n; i++) for (c = 0; c < f->nChannels; c++, b += f->wBitsPerSample / 8) {
        float v = f->nChannels == 1 ? (S.mix[i][0] + S.mix[i][1]) / 2 : c < 2 ? S.mix[i][c] : 0; if (v > 1) v = 1; if (v < -1) v = -1;
        if (fl) *(float *)b = v; else if (f->wBitsPerSample == 16) *(short *)b = (short)(v * 32767); else if (f->wBitsPerSample == 24) { int k = (int)(v * 8388607); memcpy(b, &k, 3); } else *(int *)b = (int)(v * 2147483000.); }
}
static WCHAR *default_id(IMMDeviceEnumerator *e)
{
    IMMDevice *d; WCHAR *s = NULL; if (FAILED(IMMDeviceEnumerator_GetDefaultAudioEndpoint(e, eRender, eConsole, &d))) return NULL; IMMDevice_GetId(d, &s); IMMDevice_Release(d); return s;
}
/* ---- sound effects that Windows or the driver applies to our stream (Windows 11 tells) */
typedef struct { GUID id; BOOL can; int on; } Effect;
typedef struct Efx { struct { HRESULT (WINAPI *qi)(struct Efx *, REFIID, void **); ULONG (WINAPI *add)(struct Efx *); ULONG (WINAPI *rel)(struct Efx *); HRESULT (WINAPI *reg)(struct Efx *, void *); HRESULT (WINAPI *unreg)(struct Efx *, void *);
    HRESULT (WINAPI *get)(struct Efx *, Effect **, UINT32 *); HRESULT (WINAPI *set)(struct Efx *, GUID, int); } *v; } Efx;
static const GUID s_efx = { 0x4460B3AE, 0x4B44, 0x4527, { 0x86, 0x76, 0x75, 0x48, 0xA8, 0xAC, 0xD2, 0x60 } };
static void effects(Efx *x)                              /* logs the list whenever it changes; switches off what is meant for calls */
{
    static const char *const name[] = { "echo cancellation", "noise suppression", "automatic gain", "beamforming", "tone removal", "equalizer", "loudness", "bass boost", "virtual surround", "virtual headphones", "speaker fill", "room correction",
        "bass management", "environment", "speaker protection", "speaker compensation", "compression", "far field beamforming", "deep noise suppression" };
    static char last[400] = "?"; char b[400] = ""; Effect *e = NULL; UINT32 n = 0, i; static int lines;
    if (!x || FAILED(x->v->get(x, &e, &n))) return;
    for (i = 0; i < n; i++) { DWORD k = e[i].id.Data1 - 0x6f64adbe; int call = k <= 2 || k == 18;
        if (strlen(b) < 330) sprintf(b + strlen(b), "%s%s%s", *b ? ", " : "", k < 19 ? name[k] : "unknown", e[i].on ? "" : " (off)");
        if (call && e[i].on && e[i].can) x->v->set(x, e[i].id, 0); }
    if (e) CoTaskMemFree(e); if (strcmp(b, last) && lines++ < 40) { strcpy(last, b); logmsg("sound effects on the game: %s", *b ? b : "none"); }
}
static void device_name(IMMDevice *d, char *o, int n)
{
    static const PROPERTYKEY k = { { 0xa45c254e, 0xdf1c, 0x4efd, { 0x80, 0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0 } }, 14 }; IPropertyStore *s; PROPVARIANT v; *o = 0; if (FAILED(IMMDevice_OpenPropertyStore(d, STGM_READ, &s))) return;
    PropVariantInit(&v); if (SUCCEEDED(IPropertyStore_GetValue(s, &k, &v)) && v.vt == VT_LPWSTR) WideCharToMultiByte(CP_UTF8, 0, v.pwszVal, -1, o, n, NULL, NULL); o[n - 1] = 0; PropVariantClear(&v); IPropertyStore_Release(s);
}
/* one life of the output; returns when the device goes away or another one becomes the default */
static HRESULT snd_play(IMMDeviceEnumerator *en)
{
    IMMDevice *d = NULL; IAudioClient *c = NULL; IAudioClient2 *c2; IAudioRenderClient *r = NULL; WAVEFORMATEX *f = NULL; WCHAR *id = NULL, *now; HANDLE ev = CreateEventA(NULL, FALSE, FALSE, NULL);
    HRESULT h; UINT32 size, pad, want; BYTE *b; int fl, raw, started = 0, idle = 0; Efx *fx = NULL; char dn[120]; DWORD look = GetTickCount(); static int told;
#define DO(x) if (FAILED(h = (x))) goto out
    DO(IMMDeviceEnumerator_GetDefaultAudioEndpoint(en, eRender, eConsole, &d)); IMMDevice_GetId(d, &id);
    for (raw = ini_get("SoundRaw", 1) != 0; ; raw = 0) {      /* first without effects; not every device can do that */
        DO(IMMDevice_Activate(d, &s_client, CLSCTX_ALL, NULL, (void **)&c)); h = E_FAIL;
        if (SUCCEEDED(IAudioClient_QueryInterface(c, &s_client2, (void **)&c2))) {
            struct { UINT32 cb; BOOL offload; int cat; int opt; } p = { 16, FALSE, 11 /* media, like a browser */, raw }; h = IAudioClient2_SetClientProperties(c2, (void *)&p); IAudioClient2_Release(c2); }
        if (!raw || SUCCEEDED(h)) {
            DO(IAudioClient_GetMixFormat(c, &f));
            fl = f->wFormatTag == WAVE_FORMAT_IEEE_FLOAT || (f->wFormatTag == WAVE_FORMAT_EXTENSIBLE && ((WAVEFORMATEXTENSIBLE *)f)->SubFormat.Data1 == WAVE_FORMAT_IEEE_FLOAT);
            h = IAudioClient_Initialize(c, AUDCLNT_SHAREMODE_SHARED, AUDCLNT_STREAMFLAGS_EVENTCALLBACK, 2000000, 0, f, NULL); if (SUCCEEDED(h)) break;
        }
        if (told < 5) logmsg("sound: %s stream refused (%08lx)", raw ? "raw" : "normal", h); if (!raw) goto out;
        IAudioClient_Release(c); c = NULL; if (f) CoTaskMemFree(f); f = NULL;
    }
    DO(IAudioClient_SetEventHandle(c, ev)); DO(IAudioClient_GetBufferSize(c, &size)); DO(IAudioClient_GetService(c, &s_render, (void **)&r));
    want = f->nSamplesPerSec * SND_AHEAD / 1000; if (want > size) want = size;
    if (FAILED(IAudioClient_GetService(c, &s_efx, (void **)&fx))) fx = NULL; device_name(d, dn, sizeof dn);
    S.up = 1; SetEvent(S.ready); if (told < 5) { told++; logmsg("sound: WASAPI, %lu Hz, %d channels, %d bit%s, buffer %u of %u, %s, on %s", f->nSamplesPerSec, f->nChannels, f->wBitsPerSample, fl ? " float" : "", want, size, raw ? "raw" : "with effects", dn); if (!fx) logmsg("sound: Windows does not tell about effects"); }
    for (;;) {
        DO(IAudioClient_GetCurrentPadding(c, &pad)); if (started && !pad && !idle) { if (InterlockedIncrement(&S.gaps) < 10) logmsg("sound: gap"); }
        if (pad < want) { UINT32 n = want - pad; DO(IAudioRenderClient_GetBuffer(r, n, &b)); snd_mix(n, f->nSamplesPerSec); snd_put(b, n, f, fl); DO(IAudioRenderClient_ReleaseBuffer(r, n, 0)); }
        if (!started) { DO(IAudioClient_Start(c)); started = 1; }
        WaitForSingleObject(ev, 100);
        if (GetTickCount() - look > 1000) { look = GetTickCount(); effects(fx); now = default_id(en); if (now && id && lstrcmpW(now, id)) { CoTaskMemFree(now); h = S_OK; goto out; } if (now) CoTaskMemFree(now); }
    }
out:
    if (fx) fx->v->rel(fx); if (started) IAudioClient_Stop(c); if (r) IAudioRenderClient_Release(r); if (c) IAudioClient_Release(c); if (f) CoTaskMemFree(f); if (id) CoTaskMemFree(id); if (d) IMMDevice_Release(d); CloseHandle(ev); return h;
#undef DO
}
static DWORD WINAPI sound_thread(void *u)
{
    IMMDeviceEnumerator *en = NULL; HRESULT h; HMODULE m = LoadLibraryA("avrt.dll"); DWORD task = 0; HANDLE (WINAPI *av)(LPCSTR, DWORD *) = m ? (void *)GetProcAddress(m, "AvSetMmThreadCharacteristicsA") : NULL; int n = 0;
#ifdef NULLSND                                             /* tests without a sound card: time runs, nothing is heard */
    logmsg("sound: silent test output"); S.up = 1; SetEvent(S.ready); { DWORD t = GetTickCount(), done = 0, now; for (;;) { now = (GetTickCount() - t) * 48; if (now > done) { snd_mix(now - done, 48000); done = now; } Sleep(10); } }
#endif
    CoInitializeEx(NULL, COINIT_MULTITHREADED); if (!av || !av("Pro Audio", &task)) SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_TIME_CRITICAL);
    h = CoCreateInstance(&s_enum, NULL, CLSCTX_ALL, &s_ienum, (void **)&en);
    while (SUCCEEDED(h)) {
        HRESULT p = snd_play(en); if (!S.up) { h = p; break; }
        if (FAILED(p)) { if (n++ < 5) logmsg("sound: output lost (%08lx)", p); DWORD t = GetTickCount(); while (GetTickCount() - t < 250) { snd_mix(480, 48000); Sleep(10); } }      /* time goes on for the game meanwhile */
    }
    logmsg("sound: WASAPI did not start (%08lx), left to Windows", h); S.failed = 1; SetEvent(S.ready); return 0;
}
static int sound_on(void)                                /* 0: leave it to Windows */
{
    static LONG once; if (S.failed) return 0; if (S.up) return 1;
    if (!InterlockedExchange(&once, 1)) {
        if (!ini_get("Sound", 1)) { S.failed = 1; logmsg("sound: left to Windows"); return 0; }
        InitializeCriticalSection(&S.cs); S.tail = &S.notes; rs_table(S.tab, .92); S.ready = CreateEventA(NULL, TRUE, FALSE, NULL); CloseHandle(CreateThread(NULL, 0, sound_thread, NULL, 0, NULL)); }
    if (WaitForSingleObject(S.ready, 3000) != WAIT_OBJECT_0) { S.failed = 1; logmsg("sound: WASAPI does not answer, left to Windows"); }
    return !S.failed;
}
/* ---- effects: waveOut.  The first call decides; a handle that is not ours goes to Windows */
static Wave *ours(HWAVEOUT h) { Wave *w; if (!S.up) return NULL; EnterCriticalSection(&S.cs); for (w = S.waves; w && w != (Wave *)h; w = w->next) ; LeaveCriticalSection(&S.cs); return w; }
static MMRESULT WINAPI h_waveOutOpen(LPHWAVEOUT o, UINT dev, LPCWAVEFORMATEX f, DWORD_PTR cb, DWORD_PTR inst, DWORD fl)
{
    Fmt k; Wave *w; if (!f || f->wFormatTag != WAVE_FORMAT_PCM || !sound_on()) return waveOutOpen(o, dev, f, cb, inst, fl);
    k.rate = f->nSamplesPerSec; k.ch = f->nChannels; k.bits = f->wBitsPerSample; if (!fmt_ok(k)) return waveOutOpen(o, dev, f, cb, inst, fl);
    if (fl & WAVE_FORMAT_QUERY) return 0; if (!o) return MMSYSERR_INVALPARAM;
    w = calloc(1, sizeof *w); w->f = k; rs_reset(&w->r, k); w->cb = cb; w->inst = inst; w->how = fl & CALLBACK_TYPEMASK; *o = (HWAVEOUT)w;
    EnterCriticalSection(&S.cs); w->next = S.waves; S.waves = w; snd_note(w, MM_WOM_OPEN, NULL); LeaveCriticalSection(&S.cs); snd_tell(); return 0;
}
static MMRESULT WINAPI h_waveOutPrepareHeader(HWAVEOUT o, LPWAVEHDR h, UINT n) { if (!ours(o)) return waveOutPrepareHeader(o, h, n); h->dwFlags = (h->dwFlags & (WHDR_BEGINLOOP | WHDR_ENDLOOP)) | WHDR_PREPARED; h->lpNext = NULL; return 0; }
static MMRESULT WINAPI h_waveOutUnprepareHeader(HWAVEOUT o, LPWAVEHDR h, UINT n) { if (!ours(o)) return waveOutUnprepareHeader(o, h, n); if (h->dwFlags & WHDR_INQUEUE) return WAVERR_STILLPLAYING; h->dwFlags = (h->dwFlags & ~WHDR_PREPARED) | WHDR_DONE; return 0; }
static MMRESULT WINAPI h_waveOutWrite(HWAVEOUT o, LPWAVEHDR h, UINT n)
{
    Wave *w = ours(o); WAVEHDR **p; if (!w) return waveOutWrite(o, h, n); if (!(h->dwFlags & WHDR_PREPARED)) return WAVERR_UNPREPARED; if (h->dwFlags & WHDR_INQUEUE) return WAVERR_STILLPLAYING;
    EnterCriticalSection(&S.cs); h->lpNext = NULL; h->dwFlags = (h->dwFlags & ~WHDR_DONE) | WHDR_INQUEUE; for (p = &w->head; *p; p = &(*p)->lpNext) ; *p = h; if (!w->cur) { w->cur = h; w->off = 0; } LeaveCriticalSection(&S.cs); return 0;
}
static MMRESULT WINAPI h_waveOutReset(HWAVEOUT o)
{
    Wave *w = ours(o); WAVEHDR *h, *x; if (!w) return waveOutReset(o);
    EnterCriticalSection(&S.cs); h = w->head; w->head = w->cur = w->loop = NULL; w->off = 0; w->left = 0; rs_reset(&w->r, w->f); for (; h; h = x) { x = h->lpNext; h->lpNext = NULL; snd_done(w, h); } LeaveCriticalSection(&S.cs); snd_tell(); return 0;
}
static MMRESULT WINAPI h_waveOutClose(HWAVEOUT o)
{
    Wave *w = ours(o), **p; if (!w) return waveOutClose(o);
    EnterCriticalSection(&S.cs); if (w->head) { LeaveCriticalSection(&S.cs); return WAVERR_STILLPLAYING; }
    for (p = &S.waves; *p != w; p = &(*p)->next) ; *p = w->next; snd_note(w, MM_WOM_CLOSE, NULL); LeaveCriticalSection(&S.cs); snd_tell(); free(w); return 0;
}
/* ---- music: MCI "waveaudio" */
static DWORD WINAPI music_load(void *u)
{
    Deck *M = u; LONG gen = M->loading; BYTE *b = M->data; DWORD size = M->size, got = 0, n; HANDLE f = M->file;      /* music_close waits for this thread before it frees the memory */
    while (M->gen == gen && got < size && ReadFile(f, b + got, size - got < 0x40000 ? size - got : 0x40000, &n, NULL) && n) { got += n; EnterCriticalSection(&S.cs); if (M->gen == gen) M->got = got; LeaveCriticalSection(&S.cs); }
    CloseHandle(f);
    EnterCriticalSection(&S.cs); n = M->gen == gen; if (n && got < size) { M->end = min(M->end, got / (M->f.ch * M->f.bits / 8)); M->size = got; } LeaveCriticalSection(&S.cs);
    return 0;
}
static void music_close(Deck *M)
{
    BYTE *b; EnterCriticalSection(&S.cs); music_note(M, MCI_NOTIFY_ABORTED); M->open = 0; M->mode = MCI_MODE_STOP; M->gen++; b = M->data; M->data = NULL; M->got = 0; LeaveCriticalSection(&S.cs);
    if (M->thread) { WaitForSingleObject(M->thread, INFINITE); CloseHandle(M->thread); M->thread = NULL; } free(b);
}
static Deck *music_open(const char *name)
{
    Deck *M; HANDLE f; DWORD n, c[2], hd[3]; WAVEFORMATEX w; int have = 0; Fmt k;
    for (M = g_deck; M < g_deck + DECKS && M->open; M++) ; if (M == g_deck + DECKS) return NULL;
    f = CreateFileA(name, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_FLAG_SEQUENTIAL_SCAN, NULL); if (f == INVALID_HANDLE_VALUE) return NULL;
    if (!ReadFile(f, hd, 12, &n, NULL) || n < 12 || hd[0] != 0x46464952 || hd[2] != 0x45564157) goto no;
    for (;;) {
        if (!ReadFile(f, c, 8, &n, NULL) || n < 8) goto no;
        if (c[0] == 0x20746d66 && c[1] >= 16) { memset(&w, 0, sizeof w); if (!ReadFile(f, &w, 16, &n, NULL) || n < 16) goto no; SetFilePointer(f, c[1] - 16 + (c[1] & 1), NULL, FILE_CURRENT); have = 1; }
        else if (c[0] == 0x61746164) break; else SetFilePointer(f, c[1] + (c[1] & 1), NULL, FILE_CURRENT);
    }
    k.rate = w.nSamplesPerSec; k.ch = w.nChannels; k.bits = w.wBitsPerSample; if (!have || w.wFormatTag != WAVE_FORMAT_PCM || !fmt_ok(k)) goto no;
    n = GetFileSize(f, NULL) - SetFilePointer(f, 0, NULL, FILE_CURRENT); if (c[1] < n) n = c[1]; if (!(M->data = malloc(n + 16))) goto no;
    EnterCriticalSection(&S.cs); M->f = k; M->size = n; M->got = 0; M->file = f; M->pos = 0; M->end = n / (k.ch * k.bits / 8); M->mode = MCI_MODE_STOP; M->tf = MCI_FORMAT_MILLISECONDS; M->wants = 0; rs_reset(&M->r, k); lstrcpynA(M->name, name, sizeof M->name); M->loading = ++M->gen; M->open = 1; LeaveCriticalSection(&S.cs);
    M->thread = CreateThread(NULL, 0, music_load, M, 0, NULL); return M;
no: CloseHandle(f); return NULL;
}
static DWORD m_len(Deck *M) { return M->size / (M->f.ch * M->f.bits / 8); }
static DWORD to_time(Deck *M, DWORD fr) { return M->tf == MCI_FORMAT_BYTES ? fr * (M->f.ch * M->f.bits / 8) : M->tf == MCI_FORMAT_SAMPLES ? fr : MulDiv(fr, 1000, M->f.rate); }
static DWORD to_frame(Deck *M, DWORD t) { t = M->tf == MCI_FORMAT_BYTES ? t / (M->f.ch * M->f.bits / 8) : M->tf == MCI_FORMAT_SAMPLES ? t : MulDiv(t, M->f.rate, 1000); return min(t, m_len(M)); }
static Deck *deck_of(UINT dev) { return dev - MUSIC_DEV < DECKS && g_deck[dev - MUSIC_DEV].open ? g_deck + (dev - MUSIC_DEV) : NULL; }
/* 1: answered here.  p[0] is always the window to notify */
static int music_command(UINT dev, UINT msg, DWORD fl, DWORD *p, DWORD *res)
{
    Deck *M; int i; *res = 0;
    if (msg == MCI_OPEN && !(fl & (MCI_OPEN_TYPE_ID | MCI_OPEN_ELEMENT_ID)) && (fl & MCI_OPEN_ELEMENT) && p && p[3]) {
        const char *e = strrchr((char *)p[3], '.'); if ((fl & MCI_OPEN_TYPE) && p[2] && lstrcmpiA((char *)p[2], "waveaudio")) return 0;
        if (!e || lstrcmpiA(e, ".wav") || !sound_on()) return 0;
        if (!(M = music_open((char *)p[3]))) { logmsg("sound: %s left to Windows", (char *)p[3]); return 0; }
        p[1] = deck_id(M); if (fl & MCI_NOTIFY) PostMessageA((HWND)p[0], MM_MCINOTIFY, MCI_NOTIFY_SUCCESSFUL, deck_id(M)); return 1;
    }
    if (dev == 0xffff && msg == MCI_CLOSE) { for (i = 0; i < DECKS; i++) if (g_deck[i].open) music_close(g_deck + i); return 0; }       /* all devices: Windows closes the rest */
    if (!(M = deck_of(dev))) return 0;
    if (msg == MCI_CLOSE) { music_close(M); if ((fl & MCI_NOTIFY) && p) PostMessageA((HWND)p[0], MM_MCINOTIFY, MCI_NOTIFY_SUCCESSFUL, dev); return 1; }
    EnterCriticalSection(&S.cs);
    switch (msg) {
    case MCI_PLAY: music_note(M, MCI_NOTIFY_SUPERSEDED); if (p && (fl & MCI_FROM)) { M->pos = to_frame(M, p[1]); rs_reset(&M->r, M->f); } M->end = p && (fl & MCI_TO) ? to_frame(M, p[2]) : m_len(M);
        if (p && (fl & MCI_NOTIFY)) { M->note = (HWND)p[0]; M->wants = 1; } M->mode = MCI_MODE_PLAY; break;
    case MCI_STOP: music_note(M, MCI_NOTIFY_ABORTED); M->mode = MCI_MODE_STOP; goto say;
    case MCI_PAUSE: if (M->mode == MCI_MODE_PLAY) M->mode = MCI_MODE_PAUSE; goto say;
    case MCI_RESUME: if (M->mode == MCI_MODE_PAUSE) M->mode = MCI_MODE_PLAY; goto say;
    case MCI_SEEK: music_note(M, MCI_NOTIFY_ABORTED); M->mode = MCI_MODE_STOP; M->pos = fl & MCI_SEEK_TO_START ? 0 : fl & MCI_SEEK_TO_END ? m_len(M) : p && (fl & MCI_TO) ? to_frame(M, p[1]) : M->pos; rs_reset(&M->r, M->f); goto say;
    case MCI_SET: if (p && (fl & MCI_SET_TIME_FORMAT)) { if (p[1] == MCI_FORMAT_MILLISECONDS || p[1] == MCI_FORMAT_BYTES || p[1] == MCI_FORMAT_SAMPLES) M->tf = p[1]; else *res = MCIERR_BAD_TIME_FORMAT; } goto say;
    case MCI_STATUS: if (p && (fl & MCI_STATUS_ITEM)) switch (p[2]) {
        case MCI_STATUS_LENGTH: p[1] = to_time(M, m_len(M)); break; case MCI_STATUS_POSITION: p[1] = fl & MCI_STATUS_START ? 0 : to_time(M, M->pos); break; case MCI_STATUS_NUMBER_OF_TRACKS: case MCI_STATUS_CURRENT_TRACK: p[1] = 1; break;
        case MCI_STATUS_MODE: p[1] = M->mode; break; case MCI_STATUS_TIME_FORMAT: p[1] = M->tf; break; case MCI_STATUS_READY: case MCI_STATUS_MEDIA_PRESENT: p[1] = TRUE; break; default: *res = MCIERR_UNSUPPORTED_FUNCTION; } goto say;
    case MCI_GETDEVCAPS: if (p && (fl & MCI_GETDEVCAPS_ITEM)) p[1] = p[2] == MCI_GETDEVCAPS_DEVICE_TYPE ? MCI_DEVTYPE_WAVEFORM_AUDIO : p[2] == MCI_GETDEVCAPS_HAS_AUDIO || p[2] == MCI_GETDEVCAPS_USES_FILES || p[2] == MCI_GETDEVCAPS_COMPOUND_DEVICE || p[2] == MCI_GETDEVCAPS_CAN_PLAY; goto say;
    case MCI_CUE: goto say;
    default: *res = MCIERR_UNSUPPORTED_FUNCTION; { static int n; if (n++ < 10) logmsg("sound: music command %x (%lx) unknown", msg, fl); } break;
    }
    LeaveCriticalSection(&S.cs);
    if (msg == MCI_PLAY && (fl & MCI_WAIT)) while (M->open && M->mode == MCI_MODE_PLAY) Sleep(5);
    return 1;
say:
    if (p && (fl & MCI_NOTIFY) && !*res) PostMessageA((HWND)p[0], MM_MCINOTIFY, MCI_NOTIFY_SUCCESSFUL, dev);
    LeaveCriticalSection(&S.cs); return 1;
}
static MCIDEVICEID WINAPI h_mciGetDeviceIDA(LPCSTR n)
{
    int i; for (i = 0; n && i < DECKS; i++) if (g_deck[i].open && (!lstrcmpiA(n, g_deck[i].name) || !lstrcmpiA(n, "waveaudio"))) return deck_id(g_deck + i);
    return mciGetDeviceIDA(n);
}
