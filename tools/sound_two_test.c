/* The game keeps background music and an event sound open at once (0x4da118 and 0x4da124).  Needs no sound card:
 * i686-w64-mingw32-gcc -DNULLSND ... sound_two_test.c, run in the game folder.  Everything must print 1. */
#include "../src/ddraw.c"
static int ok, bad, notes[2]; static UINT music, event_;
static LRESULT CALLBACK wp(HWND w, UINT m, WPARAM a, LPARAM b) { if (m == MM_MCINOTIFY) { if ((UINT)b == music) notes[a == MCI_NOTIFY_SUCCESSFUL ? 0 : 1]++; return 0; } return DefWindowProcA(w, m, a, b); }
static void pump(int ms) { DWORD t = GetTickCount(); MSG m; while (GetTickCount() - t < (DWORD)ms) { while (PeekMessageA(&m, 0, 0, 0, PM_REMOVE)) DispatchMessageA(&m); Sleep(2); } }
static int MCI(UINT d, UINT m, DWORD f, void *p) { return h_mciSendCommandA(d, m, f, (DWORD_PTR)p) & 0xffff; }
static UINT open_(const char *n) { DWORD p[8] = { 0 }; p[2] = (DWORD)"waveaudio"; p[3] = (DWORD)n; return MCI(0, MCI_OPEN, MCI_OPEN_TYPE | MCI_OPEN_ELEMENT, p) ? 0 : p[1]; }
static int playing(UINT d) { DWORD p[8] = { 0 }; p[2] = MCI_STATUS_MODE; return !MCI(d, MCI_STATUS, MCI_STATUS_ITEM, p) && p[1] == MCI_MODE_PLAY; }
static void is(const char *what, int v) { printf("%d %s\n", v, what); fflush(stdout); if (v) ok++; else bad++; }
int main(void)
{
    WNDCLASSA k = { 0 }; HWND w; DWORD p[8] = { 0 }, t; int i;
    GetModuleFileNameA(NULL, g_dir, MAX_PATH); *strrchr(g_dir, '\\') = 0; k.lpfnWndProc = wp; k.lpszClassName = "s"; RegisterClassA(&k); w = CreateWindowA("s", "s", 0, 0, 0, 1, 1, 0, 0, 0, 0);
    music = open_("bgm_a.wav"); p[0] = (DWORD)w; MCI(music, MCI_PLAY, MCI_NOTIFY, p); pump(200); is("music plays", playing(music));
    event_ = open_("ev.wav"); is("the event sound has a number of its own", event_ && event_ != music); p[0] = 0; MCI(event_, MCI_PLAY, 0, p); pump(100);
    is("event sound plays", playing(event_)); is("music still plays", playing(music)); is("music was not told to stop", !notes[1]);
    for (t = GetTickCount(); playing(event_) && GetTickCount() - t < 3000; ) pump(5);
    is("event sound ends by itself (0.5 s)", GetTickCount() - t < 1200); is("music goes on after it", playing(music));
    MCI(music, MCI_STOP, 0, 0); MCI(music, MCI_CLOSE, 0, 0); is("event sound still known after the music is closed", !playing(event_)); music = open_("bgm_a.wav"); p[0] = (DWORD)w; MCI(music, MCI_PLAY, MCI_NOTIFY, p); pump(50);
    is("a new piece is not taken for the event sound", playing(music) && !playing(event_));
    MCI(event_, MCI_CLOSE, 0, 0); is("closing the event sound leaves the music alone", playing(music)); notes[0] = 0; pump(3300); is("the end of the music is announced once", notes[0] == 1);
    for (i = 0; i < 40; i++) { UINT a = open_("bgm_a.wav"), b = open_("ev.wav"); if (!a || !b || a == b) bad++; p[0] = 0; MCI(a, MCI_PLAY, 0, p); MCI(b, MCI_PLAY, 0, p); pump(i % 4 * 5); MCI(a, MCI_CLOSE, 0, 0); MCI(b, MCI_CLOSE, 0, 0); } is("40 quick changes", 1);
    MCI(music, MCI_CLOSE, 0, 0); printf("%d ok, %d wrong\n", ok, bad); return bad;
}
