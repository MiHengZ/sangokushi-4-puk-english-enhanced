/* English text for 三國志IV: lettering, program strings, messages and names.
   Only the running copy in memory is changed; Koei's files are read, never written. */
#ifndef I
#define I(a) (*(int *)(a))
#endif
#undef THIS
#define THIS __attribute__((thiscall))
#define FN(t, a) ((t)(a))

static int g_en;                               /* English data found and fitting this game */
static BYTE *g_dat;                            /* San4_EN.dat */

/* ------------------------------------------------------------- patching */
static void poke(DWORD at, const void *b, int n)
{
    DWORD o; VirtualProtect((void *)at, n, PAGE_EXECUTE_READWRITE, &o); memcpy((void *)at, b, n);
    VirtualProtect((void *)at, n, o, &o); FlushInstructionCache(GetCurrentProcess(), (void *)at, n);
}
static void poke_jmp(DWORD at, void *to) { BYTE b[5] = { 0xe9 }; *(DWORD *)(b + 1) = (DWORD)to - (at + 5); poke(at, b, 5); }
static void poke_call(DWORD at, void *to) { BYTE b[5] = { 0xe8 }; *(DWORD *)(b + 1) = (DWORD)to - (at + 5); poke(at, b, 5); }
static void *keep_start(DWORD at, int n)       /* callable copy of a function whose first n bytes get replaced */
{
    BYTE *m = VirtualAlloc(NULL, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    memcpy(m, (void *)at, n); m[n] = 0xe9; *(DWORD *)(m + n + 1) = at + n - (DWORD)(m + n + 5); return m;
}

/* ------------------------------------------------------------- the map and the windows as two pictures */
static void (__cdecl *size_old)(void); static void (__cdecl *open_old)(void); static int (__cdecl *wait_old)(void); static int (__cdecl *centre_old)(int, int); static int (__cdecl *menu_old)(void);
static void __cdecl screen_size(void) { size_old(); if (g_ready) { I(0x57b690) = 96; I(0x57b694) = 80; I(0x57b684) = I(0x57828c); I(0x57bce0) = I(0x577e84); } }
static const char *name_en(const char *s); static const char *name_text(int c); static int text_w(const char *s); static int glyph_w(int c);
static BYTE *g_fill; static int g_fill_n;
/* The map picture has the Japanese city names painted in.  Every pixel of them gets the colour of a ground pixel nearby
   (tr/map_fill.bin: pixels to skip, distance to the right, distance down), then the English name is drawn below the city. */
static void map_label(BYTE *m, const char *s, int cx, int y)
{
    int w = text_w(s), x = cx - w / 2, pass, i, j, dx, dy, k; if (x < 2) x = 2; if (x + w > MAP_W - 2) x = MAP_W - 2 - w;
    for (pass = 0; pass < 2; pass++) for (i = 0, k = x; s[i]; k += s[i] == ' ' ? 5 : glyph_w((BYTE)s[i]), i++) for (j = 0; j < 16; j++) {
        unsigned r = g_font[(BYTE)s[i] - 32].r[j]; int b;
        for (b = 0; b < 16; b++) if (r & (0x8000 >> b)) {
            if (pass) { m[(y + j) * MAP_W + k + b] = 0x1f; continue; }
            for (dy = -1; dy <= 1; dy++) for (dx = -1; dx <= 1; dx++) m[(y + j + dy) * MAP_W + k + b + dx] = 0x10;
        }
    }
}
/* the bars beside the cities: short words where the game has one Chinese character (0x4e1f7c: troops, training ... captives) */
#include "stats.h"
static int g_stat = -1;
static int __cdecl stat_which(int code) { int i; g_stat = -1; for (i = 0; i < 9; i++) if (((WORD *)0x4e1f7c)[i] == (WORD)code) g_stat = i; return FN(int (__cdecl *)(int), 0x4790db)(code); }
static void __cdecl stat_label(int px, BYTE *d, int pitch)
{
    int y, x, u, v; if (g_stat < 0) { FN(void (__cdecl *)(int, BYTE *, int), 0x421ed5)(px, d, pitch); return; }
    #define S_BIT(x, y) ((x) >= 0 && (x) < 16 && (y) >= 0 && (y) < 10 && g_stat_px[g_stat][y] >> (15 - (x)) & 1)
    for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) { int on = 0; if (S_BIT(x, y - 4)) { d[y * pitch + x] = 0x1f; continue; } for (v = -1; v <= 1; v++) for (u = -1; u <= 1; u++) on |= S_BIT(x + u, y - 4 + v); if (on) d[y * pitch + x] = 0x10; }
}
/* a city with a delegate (0xfe20) or an unfinished battle (0xfe40) had one Chinese character (0x42206f) on its name: a small plate beside the name */
static int g_mark;
static int __cdecl mark_city(int c) { g_mark = (BYTE)c;
#ifdef MARKTEST
    return c & 1; }
static int __cdecl mark_yes(int c) { return 1; }
static int __cdecl mark_city0(int c) {
#endif
    return FN(int (__cdecl *)(int), 0x4c88b5)(c); }
static int name_left(const char *n, int i)
{
    static const int g_tight = 11;           /* Hongnong, bars on both sides: stays in the middle */
    int w = text_w(n), left = w - w / 2 - 23; return left < 0 || i == g_tight ? 0 : left;      /* long names end where the bars begin */
}
static void mark_plate(int px, BYTE *d, int pitch, int k)
{
    BYTE *r = (BYTE *)0x4f2090 + 37 * g_mark; const char *n = name_en((char *)r); int t, x, y, x0, i, j, w = 17;
    for (t = 0; t < 96 * 80; t++) if (((BYTE *)0x5342a8)[t] == g_mark && ((BYTE *)0x5360a8)[t] == 12) break;
    if (n == (char *)r || t == 96 * 80 || g_mark > 42 || !(n = name_text((BYTE)n[0] << 8 | (BYTE)n[1]))) { FN(void (__cdecl *)(int, BYTE *, int), 0x42206f)(px, d, pitch); return; }
    x0 = r[0x22] * 16 + 24 - name_left(n, g_mark) - text_w(n) / 2; x = x0 - w - 3; if (x < 2) x = max(x0, 2) + text_w(n) + 3; y = r[0x23] * 16 + 33;
    d += (y - t / 96 * 16) * pitch + x - t % 96 * 16;
    for (j = -1; j < 13; j++) for (i = -1; i <= w; i++) d[j * pitch + i] = i < 0 || j < 0 || i == w || j == 12 || (i && j > 0 && j < 11 && g_stat_px[k][j - 1] >> (16 - i) & 1) ? 0x10 : 0x1f;
}
static void __cdecl mark_war(int px, BYTE *d, int pitch) { mark_plate(px, d, pitch, 9); }
static void __cdecl mark_delegate(int px, BYTE *d, int pitch) { mark_plate(px, d, pitch, 10); }
static void map_names(void)
{
    BYTE *m = FN(BYTE *(THIS *)(int), 0x41a3c0)(0x533f88), *q = g_fill, *e = q + g_fill_n; int a = -1, i;
    if (!m || !g_fill) return;
    while (q < e) { while (q < e && *q == 255) { a += 255; q++; } a += *q + 1; if (a >= MAP_W * MAP_H) return; m[a] = m[a + (signed char)q[1] + (signed char)q[2] * MAP_W]; q += 3; }
    for (i = 0; i < 43; i++) {
        BYTE *r = (BYTE *)0x4f2090 + 37 * i; const char *n = name_en((char *)r); if (n == (char *)r) continue;
        n = name_text((BYTE)n[0] << 8 | (BYTE)n[1]); if (!n) continue;
        map_label(m, n, r[0x22] * 16 + 24 - name_left(n, i), r[0x23] * 16 + 32);
    }
}
static int __cdecl map_picture(int w, int h) { map_names(); return FN(int (__cdecl *)(int, int), 0x421be0)(MAP_W, MAP_H); }
static void __cdecl map_dims(int *w, int *h) { *w = I(0x533f80); *h = I(0x537eb8); }
static void __cdecl map_open(void)           /* the map appears: at once in the size the player uses */
{
    static int once; int W, H, k = ui_size(&W, &H), z = g_zoom, f[2];
    if (!once) { once = 1; z = ini_get("View", -1); if (z < 0) { z = ini_get("Zoom", 0); if (z > 0) z++; } }
    if (z < 0 || z >= VIEWS || !view_size(z, &f[0], &f[1])) z = 0;
    if (SEEN(PANEL)) hide_windows();
    g_plain = 0; g_end = 0; if (W != I(0x57b684) || H != I(0x57bce0)) set_screen(W, H);
    EnterCriticalSection(&g_cs); g_us = k; LeaveCriticalSection(&g_cs); map_size(z); place_saved();
    if (I(0x57b688) != 0xffff) { if (I(0x57b688) > 96 - I(0x57b690)) I(0x57b688) = 96 - I(0x57b690); if (I(0x57b68c) > 80 - I(0x57b694)) I(0x57b68c) = 80 - I(0x57b694); }
    FN(int *(__cdecl *)(int *), 0x484833)(f); I(PANEL + 0xc2) = f[0]; I(PANEL + 0xc6) = f[1]; FN(void (TC *)(int, int), 0x49be48)(PANEL, PANEL + 0xc2);
    fetch_tile(); open_old();
}
static void __cdecl ending(int who) { g_end = 1; FN(void (__cdecl *)(int), 0x48f06b)(who); }
#ifdef MSGTEST

static INT_PTR CALLBACK about(HWND w, UINT m, WPARAM a, LPARAM b);
static void __cdecl month_test(void);
static void poke_call(DWORD at, void *to); static void month_hook(void) { poke_call(0x494b52, month_test); }
static void __cdecl month_test(void) { char b[600] = "", *q = b; int n = 0; FILE *f = fopen("Z:\\tmp\\month", "r"); if (f) { n = fread(b, 1, 599, f); b[n] = 0; fclose(f); DeleteFileA("Z:\\tmp\\month"); while (n) { unsigned a = strtoul(q, &q, 16); if (!a) break; logmsg("month %x", a);
    if (a == 0x113) { int k, r = 0; for (k = 0; k < 20; k++) { r = FN(int (__cdecl *)(int), 0x479190)(k); if (FN(int (__cdecl *)(int), 0x40463c)(r)) break; } logmsg("clan %d ruler %d", k, r);
        FN(void (__cdecl *)(int), 0x4313fb)(1); FN(void (__cdecl *)(int), 0x433294)(0); FN(void (__cdecl *)(int), 0x423f90)(0); I(0x4e9bc4) = 9; I(0x4e9bc0) = 9;
        ending(r); FN(void (__cdecl *)(void), 0x48f3f9)(); FN(void (__cdecl *)(void), 0x48f450)(); FN(void (__cdecl *)(void), 0x490723)(); logmsg("end"); FN(BYTE *(__cdecl *)(int), 0x4c6d44)(0)[0x2d] = k; FN(void (__cdecl *)(void), 0x48dfd4)(); logmsg("credits done"); continue; }
    ((void (__cdecl *)(void))a)(); } logmsg("month done"); } FN(void (__cdecl *)(void), 0x493c55)(); }
#else
#define month_hook()
#endif
static int __cdecl waiting(void)
{
    int r;
#ifdef MSGTEST
    { char b[64] = ""; static int skip; FILE *f = skip-- > 0 ? NULL : fopen("Z:\\tmp\\call", "r"); unsigned a = 0; int x = 0, sk = 0; if (f) { fgets(b, 60, f); fclose(f); DeleteFileA("Z:\\tmp\\call"); if (sscanf(b, "%x %d", &a, &x) == 1 && a < 100) skip = a; else if (a == 0x112) FN(int (__cdecl *)(int, int), 0x4ac58c)(9, x); else if (a == 0x115) DialogBoxParamA((HINSTANCE)I(0x57fa60), "AppVersion", (HWND)I(0x57fa64), about, 0); else if (a == 0x116) { int k; for (k = x; k < x + 12; k++) FN(void (__cdecl *)(int, const char *, int, int), 0x415bb7)(60, FN(char *(__cdecl *)(int, int, int, int), 0x48bb62)(k, 0, 0, 0), 0xffff, 0xffff); } else if (a == 0x114) { unsigned p[5] = { 9, 60, 120, 78, 200 }, q[5] = { 33, 71, 150, 180, 12 }; char m[8] = { 1, 2, 3, 0, 0 }, r[8] = { 2, 1, 3, 0, 0 }; FN(void (__cdecl *)(void *, void *, void *, void *, int), 0x45926b)(p, q, m, r, x); } else if (a == 0x111) { int o[60], k; for (k = x; k < x + 40; k += 5) { FN(void (THIS *)(int), 0x41ac00)((int)o); FN(void (__cdecl *)(int, int, int, int), 0x46ca40)((int)o, k % 24, 0xd0, 0x5e); FN(void (__cdecl *)(void), 0x49a9bd)(); FN(void (__cdecl *)(void), 0x49a9cd)(); FN(void (__cdecl *)(int), 0x46cb3c)((int)o); FN(void (THIS *)(int), 0x41ac20)((int)o); } } else if (a) { logmsg("call %x", a); ((int (__cdecl *)(int, int))a)(x, 0); } } }
#endif
    g_waits++; r = wait_old(); g_waits--; return r;
}
static int __cdecl centre_on(int city, int draw)      /* counts with the size of the map, not of the windows */
{
    int w = I(0x57b684), h = I(0x57bce0), r; I(0x57b684) = I(0x533f80); I(0x57bce0) = I(0x537eb8); r = centre_old(city, 0); I(0x57b684) = w; I(0x57bce0) = h;
    if (r && draw) FN(void (__cdecl *)(int, int), 0x484602)(I(0x57b688), I(0x57b68c));
    return r;
}
static int __cdecl free_tile(int x, int y) { return 1; }
static BYTE __cdecl map_hit(int x, int y)     /* the city at this place, 255 for none */
{
    POINT p; int mx, my;
    if (!g_two) return FN(BYTE (__cdecl *)(int, int), 0x484541)(x, y);
    if (x < 0 || y < 0 || x >= g_uw || y >= g_uh || g_ui[y * SCR_W + x] != g_key) return 255;
    GetCursorPos(&p); ScreenToClient(g_wnd, &p); if (abs(p.x * 100 / g_us - x) > 1 || abs(p.y * 100 / g_us - y) > 1) { p.x = (2 * x + 1) * g_us / 200; p.y = (2 * y + 1) * g_us / 200; }
    if (!map_point(p.x, p.y, &mx, &my)) return 255;
    return FN(BYTE (__cdecl *)(int, int), 0x484541)(mx, my);
}
static char *g_mm[6], g_mm_quit[] = "Quit Game";
static int __cdecl main_menu(void)            /* back from a game: the menus' own size */
{
    static char ask[] = "Do you want to quit the game?"; int w, h; menu_size(&w, &h); g_plain = 1; g_end = 0; if (w != I(0x57b684) || h != I(0x57bce0)) { if (SEEN(PANEL)) hide_windows(); set_screen(w, h); FN(void (__cdecl *)(int), 0x4a5d60)(1); EnterCriticalSection(&g_cs); if (!g_two) { g_sw = w; g_sh = h; } LeaveCriticalSection(&g_cs); mark(NULL); }
    memcpy(g_mm, (void *)0x4edad8, 20); g_mm[5] = g_mm_quit;       /* the game's five entries and one more */
    for (;;) { int r = menu_old(); if (r != 5) return r;
        if (FN(int (__cdecl *)(const char *), 0x41578f)(ask) != 1) continue;
        save_window(); FN(void (__cdecl *)(void), 0x4b1a56)(); FN(void (__cdecl *)(void), 0x4b1a67)(); { DWORD ds = 30; poke(0x48a15e, &ds, 4); } FN(void (__cdecl *)(int), 0x48a11d)(0); FN(void (__cdecl *)(int, int), 0x49a556)(1, 1); }      /* the end of 0x4cc757, which is what the X of the window does; the Koei logo stays 3 seconds here, not 42 */
}
static void __cdecl unit_place(int *x, int *y) { FN(void (__cdecl *)(int *, int *), 0x449017)(x, y); *x += I(0x57b240); *y += I(0x57b244); }      /* the attack menu forgot where the battlefield is */
#ifdef ALLYTEST
static void (__cdecl *ai_old)(void); static void __cdecl ai_test(void); static int (__cdecl *ask_old)(int); static int __cdecl ask_auto(int);
#endif
static void layers_start(void)
{
    { DWORD a; for (a = 0x43f764; a < 0x43f842; a++) if (*(BYTE *)a == 0xe8 && a + 5 + *(int *)(a + 1) == 0x449017) poke_call(a, unit_place); }
    size_old = keep_start(0x484850, 8); poke_jmp(0x484850, screen_size); poke_call(0x423e80, map_picture); poke_call(0x4848e3, map_dims);
    open_old = keep_start(0x4848d5, 6); poke_jmp(0x4848d5, map_open); wait_old = keep_start(0x41373f, 6); poke_jmp(0x41373f, waiting);
    centre_old = keep_start(0x484724, 6); poke_jmp(0x484724, centre_on); poke_jmp(0x4840e0, free_tile); poke_call(0x49cab8, map_hit);
    open_window_old = keep_start(0x413d45, 6); poke_jmp(0x413d45, open_window);
    menu_old = keep_start(0x4aa259, 6); poke_jmp(0x4aa259, main_menu);
    poke_call(0x42285f, stat_which); poke_call(0x423034, mark_city); poke_call(0x423054, mark_delegate);
#ifdef MARKTEST
    poke_call(0x423065, mark_yes);
#endif
    poke_call(0x423086, mark_war); poke_call(0x42287c, stat_label); poke_jmp(0x414352, drag_window);
    { BYTE r = 0xc3; poke(0x484046, &r, 1); }                           /* the game's list of covered map squares is not needed any more */
}

/* ------------------------------------------------------------- lettering
   The game prints one character at a time in 8-pixel cells (0x426D16, print position at +4/+8).
   Letters get their natural width.  Two or more blanks in a row mean "next column": the text then
   continues where it would stand in 8-pixel cells, so the game's tables keep their columns. */
static void (THIS *put_old)(int o, unsigned c);
static int g_half;
static const char *name_text(int c); static const char *name_text1(int c);
static struct { int o, x, y, start, col, blanks; } g_run;
static int plain(int c)                         /* wide digits and letters -> normal ones */
{
    return c >= 0x824f && c <= 0x8258 ? c - 0x824f + '0' : c >= 0x8260 && c <= 0x8279 ? c - 0x8260 + 'A' : c >= 0x8281 && c <= 0x829a ? c - 0x8281 + 'a' : 0;
}
static const char *const g_months[13] = { "?", "Jan", "Feb", "Mar", "Apr", "May", "Jun", "Jul", "Aug", "Sep", "Oct", "Nov", "Dec" };
static int g_tab;                              /* \x0f + character: go to that column */
static int g_mon = -1;                         /* \x0e before a number: write it as a month */
static int glyph_w(int c) { return c >= 32 && c < 127 ? g_font[c - 32].w : 8; }
static int text_w(const char *s)               /* same rules as put() */
{
    int x = 0, col = 0, blanks = 1;
    for (; *s; s++) {
        int c = (BYTE)*s;
        if (c == 15 && s[1]) { s++; if (x < 8 * ((BYTE)*s - 32)) x = 8 * ((BYTE)*s - 32); col = (BYTE)*s - 32; blanks = 1; continue; }
        if (c == 14) { int m = 0; while (s[1] == ' ' || (s[1] >= '0' && s[1] <= '9')) { if (s[1] != ' ') m = m * 10 + s[1] - '0'; else if (m) break; s++; }
            x += text_w(g_months[m <= 12 ? m : 0]); col += 3; blanks = 0; continue; }
        if (c == 27) { if (!s[1] || !s[2]) break; s += 2; continue; }
        if (c >= 0x81 && !(c > 0xa0 && c < 0xe0) && s[1]) { int k = c << 8 | (BYTE)s[1]; const char *n = name_text(k); x += n ? text_w(n) : plain(k) ? glyph_w(plain(k)) : 16; s++; col += 2; blanks = 0; continue; }
        if (c == ' ') { if (blanks) { if (x < 8 * (col + 1)) x = 8 * (col + 1); } else x += 5; blanks++; }
        else { if (blanks == 1 && col && c >= '0' && c <= '9') x += 3; x += glyph_w(c); blanks = 0; }
        col++;
    }
    return x;
}
static void THIS get_glyph(int o, int c, BYTE *out)
{
    int y; const unsigned short *r;
    if (c < 32 || c > 126) c = ' ';           /* 127: a fixed 8-pixel blank */
    r = g_font[c - 32].r; for (y = 0; y < 16; y++) out[y] = g_half ? r[y] & 255 : r[y] >> 8;
}
static void put_wide(int o, int c, int w)
{
    int x, r;
    FN(int (__fastcall *)(int), 0x425a91)(o);              /* next line at the right edge */
    x = I(o + 4); r = I(o + 0x14); I(o + 0x14) = 0x7fffff;
    put_old(o, c);
    if (w > 8) { I(o + 4) = x + 8; g_half = 1; put_old(o, c); g_half = 0; }
    I(o + 4) = x + w; I(o + 0x14) = r;
}
static void put_to(int o, int x) { int w; while ((w = x - I(o + 4)) > 0) put_wide(o, ' ', w < 8 ? w : 8); }
static void THIS put(int o, unsigned c)
{
    if (I(o + 0x30) || *(char *)0x576fec || c == 27) { put_old(o, c); return; }
    if (g_tab) { g_tab = 0; put_to(o, g_run.start + 8 * (c - 32)); g_run.col = c - 32; g_run.blanks = 1; g_run.x = I(o + 4); return; }
    if (c == 14) { g_mon = 0; return; }
    if (g_mon >= 0) {
        const char *n; if (c >= '0' && c <= '9') { g_mon = g_mon * 10 + c - '0'; return; }
        if (c == ' ' && !g_mon) return;
        n = g_months[g_mon <= 12 ? g_mon : 0]; g_mon = -1; while (*n) put(o, *n++);
    }
    if (c == 15) { g_tab = 1; return; }
    if (g_run.o != o || g_run.x != I(o + 4) || g_run.y != I(o + 8)) { g_run.start = I(o + 4); g_run.col = 0; g_run.blanks = 1; }
    if (c > 255 && name_text(c)) {
        const char *n; for (n = name_text(c); *n; n++) put_wide(o, (BYTE)*n, glyph_w(*n));
        g_run.col += 2; g_run.blanks = 0;
    } else if (c > 255 && plain(c)) {
        put_wide(o, plain(c), glyph_w(plain(c))); g_run.col += 2; g_run.blanks = 0;
    } else if (c < 32 || c > 127) {
        put_old(o, c);
        if (c > 255) { g_run.col += 2; g_run.blanks = 0; } else if (c < 32) { g_run.start = I(o + 4); g_run.col = 0; g_run.blanks = 1; }
        else g_run.col++;
    } else {
        if (c == ' ') {
            if (g_run.blanks) put_to(o, g_run.start + 8 * (g_run.col + 1));
            else put_wide(o, c, 5);
            g_run.blanks++;
        } else {
            if (g_run.blanks == 1 && g_run.col && c >= '0' && c <= '9') put_to(o, I(o + 4) + 3);
            put_wide(o, c, glyph_w(c)); g_run.blanks = 0;
        }
        g_run.col++;
    }
    g_run.o = o; g_run.x = I(o + 4); g_run.y = I(o + 8);
}

/* ------------------------------------------------------------- messages
   Koei's messages come from the player's MESSAGE.S4/PREMSG.S4; English entries take their place. */
#define MSG_BLOCKS 40
static BYTE *g_msg; static int g_msg_n, *g_msg_at[MSG_BLOCKS], g_msg_cnt[MSG_BLOCKS]; static int g_pre;   /* block 39 = PREMSG */
static const BYTE *g_bits; static int g_bit;
static int bit(void) { int b = g_bits[g_bit >> 3] >> (7 - (g_bit & 7)) & 1; g_bit++; return b; }
static int code(void) { int k = 1, v = 0, i; while (bit()) k++; for (i = 0; i < k; i++) v = v * 2 + bit(); return (1 << k) - 2 + v; }
static DWORD be(const BYTE *p) { return p[0] << 24 | p[1] << 16 | p[2] << 8 | p[3]; }
static BYTE *whole(const char *path, DWORD *n)
{
    HANDLE h = CreateFileA(path, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL); BYTE *b; DWORD got = 0;
    if (h == INVALID_HANDLE_VALUE) return NULL;
    *n = GetFileSize(h, NULL); b = malloc(*n + 16); if (b) { ReadFile(h, b, *n, &got, NULL); memset(b + got, 0, 16); } CloseHandle(h); return b;
}
static int add_msg(const BYTE *p, int n) { int a = g_msg_n; g_msg = realloc(g_msg, a + n + 8); memcpy(g_msg + a, p, n); memset(g_msg + a + n, 5, 3); g_msg_n += n + 3; return a; }
static int load_messages(const char *file, int first, int max)
{
    DWORD n; BYTE *b = whole(file, &n); int k;
    if (!b || memcmp(b, "LS11", 4)) return 0;
    for (k = 0; k < max; k++) {
        const BYTE *e = b + 272 + 12 * k; DWORD c = be(e), u = be(e + 4), o = be(e + 8), i = 0, j; BYTE *t;
        if (!c) break;
        if (o + c > n || u > 0xffff) return 0;
        t = malloc(u + 1100); g_bits = b + o; g_bit = 0;
        while (i < u) { int v = code(); if (v < 256) t[i++] = b[16 + v]; else { int d = v - 256, m = code() + 3; if (d > (int)i || m > 1000) return 0; while (m--) { t[i] = t[i - d]; i++; } } }
        g_msg_cnt[first + k] = *(WORD *)t / 2; g_msg_at[first + k] = malloc(4 * g_msg_cnt[first + k]);
        for (j = 0; j < (DWORD)g_msg_cnt[first + k]; j++) {
            DWORD s = ((WORD *)t)[j], q = j + 1 < (DWORD)g_msg_cnt[first + k] ? ((WORD *)t)[j + 1] : u;
            if (s > q || q > u) return 0;
            g_msg_at[first + k][j] = add_msg(t + s, q - s);
        }
        free(t);
    }
    free(b); return k;
}
#define MPOS I(0x57ca28)
static BYTE __cdecl msg_byte(void) { unsigned p = MPOS++; return p < (unsigned)g_msg_n ? g_msg[p] : 5; }
static void __cdecl msg_seek(unsigned id)
{
    int b, i; id &= 0xffff; b = id / 1000; i = id % 1000; I(0x57ca24) = b; if (!b && g_pre) b = MSG_BLOCKS - 1;
    MPOS = b < MSG_BLOCKS && i < g_msg_cnt[b] ? g_msg_at[b][i] : g_msg_n;
}
static void __cdecl msg_block(int b) { if (!b) g_pre = 0; }
static void __cdecl msg_ending(void) { g_pre = 1; I(0x57ca24) = 0; }

/* The English messages have no line breaks of their own: once a message is put together (names filled in) it gets
   capital letters at the start of its sentences and is broken into lines of even length. */
#define MSG_BUF 0x57c470
static int text_n(const char *s, int n) { char b[640]; if (n > 639) n = 639; memcpy(b, s, n); b[n] = 0; return text_w(b); }
static int wrap(char *s, int w, int set)       /* number of lines at width w; set: write the breaks (a blank becomes a line feed) */
{
    int a = 0, i, last = -1, n = 1;
    for (i = 0; ; i++) {
        if (s[i] && s[i] != ' ' && s[i] != '\n') { if ((BYTE)s[i] >= 0x81 && !((BYTE)s[i] > 0xa0 && (BYTE)s[i] < 0xe0) && s[i + 1]) i++; continue; }
        if (last > a && text_n(s + a, i - a) > w) { if (set) s[last] = '\n'; n++; a = last + 1; }
        if (!s[i]) return n;
        if (s[i] == '\n') { n++; a = i + 1; last = -1; }
        else { int j = i; while (j > a && s[j - 1] != ' ' && s[j - 1] != '\n') j--; if (i - j > 3 || j - 2 < a || !strchr(".!?", s[j - 2])) last = i; }      /* "... I" does not end a line */
    }
}
static const struct { int lo, hi, w, n; } g_msg_box[] = {
    { 5000, 5999, 0, 0 }, { 6000, 6999, 0, 0 }, { 7000, 7999, 190, 3 }, { 9000, 9026, 232, 2 }, { 15000, 15999, 232, 2 },
    { 16003, 16026, 360, 2 }, { 17003, 17003, 360, 2 }, { 17012, 17012, 360, 2 }, { 17016, 17017, 0, 0 }, { 17020, 17020, 0, 0 }, { 17023, 17023, 0, 0 }, { 17025, 17025, 0, 0 },
    { 24000, 33999, 304, 4 }, { 34000, 34999, 240, 4 },
    { 35000, 35000, 360, 2 }, { 35005, 35007, 360, 2 }, { 35016, 35016, 360, 2 }, { 35036, 35036, 360, 2 }, { 35040, 35042, 360, 2 }, { 35049, 35051, 360, 2 },
    { 35057, 35057, 360, 2 }, { 35061, 35061, 360, 2 }, { 35064, 35064, 360, 2 }, { 35067, 35068, 400, 2 }, { 35075, 35075, 360, 2 }, { 35078, 35078, 360, 2 }, { 35083, 35084, 360, 2 },
    { 35091, 35091, 360, 2 }, { 35094, 35095, 360, 2 }, { 35100, 35100, 360, 2 }, { 35102, 35102, 360, 2 }, { 36000, 36999, 0, 0 }, { 37000, 37999, 200, 3 } };
static char *(__cdecl *msg_old)(int, int, int, int);
#ifdef MSGTEST
static void msg_dump(void);
#endif
static char *__cdecl msg_text(int id, int a, int b, int c)
{
    char *s, *p; int i, w = 232, n = 3, k, up = 1;
#ifdef MSGTEST
    if (DeleteFileA("Z:\\tmp\\msgtest")) msg_dump();
#endif
    s = msg_old(id, a, b, c); id &= 0xffff;
    for (i = 0; i < (int)(sizeof g_msg_box / sizeof *g_msg_box); i++) if (id >= g_msg_box[i].lo && id <= g_msg_box[i].hi) { w = g_msg_box[i].w; n = g_msg_box[i].n; }
    if (!w || s != (char *)MSG_BUF || (g_pre && id < 15)) return s;
#ifdef THREETEST
    if (id >= 15000 && id < 16000 && GetFileAttributesA("Z:\\tmp\\three") != 0xffffffff) return strcpy(s, "Do you not know Huang\nZhong? Come on, if you do\nnot value your own life!");
#endif
    for (p = s; *p; p++) {
        BYTE ch = *p;
        if (ch >= 0x81 && !(ch > 0xa0 && ch < 0xe0) && p[1]) { p++; up = 0; }
        else if (ch == '.' || ch == '!' || ch == '?') { up = p[1] == ' ' ? 1 : up && p == s + strspn(s, ".") ; }
        else if (ch >= 'a' && ch <= 'z') { if (up == 1) *p = ch - 32; up = 0; }
        else if (ch != ' ' && ch != '"' && ch != '\n') up = 0;
    }
    k = wrap(s, w, 0); while (k > n && w < 420) { w += 8; k = wrap(s, w, 0); }
    if (k > 1) { while (w > 60 && wrap(s, w - 4, 0) <= k) w -= 4; if (id < 24000 || id > 33999) wrap(s, w, 1); else wrap(s, 304 > w ? 304 : w, 1); }
    return s;
}

/* ------------------------------------------------------------- names
   The game copies names into 9-byte fields everywhere.  It therefore gets a 2-byte code (F040...) in place of
   the name, and put() writes the English name when the code reaches the screen.  Saves keep the original names. */
typedef struct { const char *jp, *en; int i; } Name;
static int g_code_n; static Name *g_names; static const char **g_name_txt; static int g_name_n; static char (*g_name_code)[3]; static short *g_name_short;
static int name_cmp(const void *a, const void *b) { return strcmp(((const Name *)a)->jp, ((const Name *)b)->jp); }
static const char *record_name(int i)          /* created officers: family name in the name field, given name in the reading field */
{
    static char b[4][24]; static int k; char *r = FN(char *(__cdecl *)(int), 0x403ccf)(i <= 400 ? i : 0), *p = b[k = (k + 1) & 3];
    if (i > 400) { r = FN(char *(__cdecl *)(int), 0x403ccf)(i - 163); if (r[9] > ' ') _snprintf(p, 23, "%.9s", r + 9); else _snprintf(p, 23, "%.8s", r); return p; }      /* given name alone */
    if (r[9] > ' ') _snprintf(p, 23, "%.8s %.9s", r, r + 9); else _snprintf(p, 23, "%.8s", r); return p;
}
static const char *name_text(int c)
{
    static char one[96][2]; int i;
    if (c >> 8 == 0xf9 && (c & 255) >= 0x80 && (c & 255) < 0xe0) { i = (c & 255) - 0x80; one[i][0] = i + 32; return one[i]; }   /* single letters */
    if (c >> 8 >= 0xf6 && c >> 8 < 0xf9 && (i = ((c >> 8) - 0xf6) * 188 + (c & 255) - 0x40 - ((c & 255) > 0x7f)) > 0 && i <= 563) return record_name(i);
    return name_text1(c);
}
static const char *name_text1(int c) { int i = ((c >> 8) - 0xf0) * 188 + (c & 255) - 0x40 - ((c & 255) > 0x7f); return (c >> 8) >= 0xf0 && (c >> 8) < 0xf6 && i >= 0 && i < g_code_n ? g_name_txt[i] : NULL; }
static const char *name_en(const char *s)
{
    Name k = { s }, *r; if (!s || (BYTE)*s < 0x81 || !g_names) return s;
    r = bsearch(&k, g_names, g_name_n, sizeof k, name_cmp); return r ? g_name_code[r->i] : s;
}
static const char *(__cdecl *officer_old)(int); static const char *(__cdecl *city_old)(int);
static const char *officer_code(int i)
{
#ifdef NAMETEST                              /* every officer has the longest Three Kingdoms name */
    { static const char *t; int k; if (!t && g_names) for (k = 0; k < g_code_n; k++) if (g_name_txt[k] && !strcmp(g_name_txt[k], NAMETEST)) { static char q[3]; int n = k % 188 + 0x40; q[0] = 0xf0 + k / 188; q[1] = n >= 0x7f ? n + 1 : n; t = q; break; } if (t && (BYTE)*officer_old(i) > ' ') return t; }
#endif
    static char b[4][3]; static int k; const char *s = officer_old(i);
    if ((BYTE)*s > ' ' && (BYTE)*s < 0x80) { char *p = b[k = (k + 1) & 3]; int t = i % 188 + 0x40; p[0] = 0xf6 + i / 188; p[1] = t >= 0x7f ? t + 1 : t; p[2] = 0; return p; }
    return name_en(s);
}
static int g_raw;
static const char *__cdecl officer_name(int i)
{
    if (g_raw) return officer_old(i);
    DWORD ra = (DWORD)__builtin_return_address(0);          /* the map flags show the ruler's own character */
    if (ra >= 0x422263 && ra < 0x4227b1 + 0x700) {
        static char f[3]; const char *s = officer_old(i); int c = (BYTE)*s & 0xdf;
        if ((BYTE)*s >= 0x80 || c < 'A' || c > 'Z') return s; f[0] = 0x82; f[1] = 0x60 + c - 'A'; return f;
    }
    if (ra >= 0x4a1511 && ra < 0x4a1880) return officer_old(i);   /* the creation form shows both parts itself */
    return officer_code(i);
}
static const char *__cdecl item_name(BYTE i) { return name_en((char *)0x4ee2a8 + 22 * i); }
static const char *__cdecl city_name(int i) { return name_en(city_old(i)); }

static const char *middle(const char *s, int slots)        /* centred in a field of so many 8-pixel cells, never more bytes than cells */
{
    static char b[4][32]; static int k; char *p = b[k = (k + 1) & 3]; int w = text_w(s), n = strlen(s), l = (slots * 8 - w) / 16, r;
    if (l < 0) l = 0; if (l + n > slots) l = slots > n ? slots - n : 0;
    r = slots - (w + 7) / 8 - l; if (r > slots - n - l) r = slots - n - l; if (r < 0) r = 0;
    memset(p, 127, l); memcpy(p + l, s, n); memset(p + l + n, 127, r); p[l + n + r] = 0; return p;
}
#define NAME_MAX 86          /* longer names (the Nobunaga officers, some created ones) show the given name alone in small fields */
static const char *given_name(const char *t)
{
    static const char *title[][2] = { { "Wise King of the Left", "Wise King" }, { "Shanyue King", "Shanyue" }, { "Dailai Dongzhu", "Dailai" }, { "Jinhuan Sanjie", "Jinhuan" } };
    int i; const char *e = strchr(t, ' '); for (i = 0; i < 4; i++) if (!strcmp(t, title[i][0])) return title[i][1];
    return e && e[1] ? e + 1 : t;
}
/* sorting by name: the game compares the Japanese readings; here the officers' places in the alphabet */
static struct { char t[32]; int i; } g_abc[401]; static WORD g_abc_at[401];
static int abc_cmp(const void *a, const void *b) { int r = _stricmp(a, b); return r ? r : *(int *)((char *)a + 32) - *(int *)((char *)b + 32); }
static int abc(int id)
{
    static DWORD last; DWORD now = GetTickCount(); int i; if (id < 1 || id > 400) return id;
    if (!last || now - last > 1000) {
        for (i = 1; i <= 400; i++) { const char *c = officer_code(i), *t = c[0] && c[1] ? name_text((BYTE)c[0] << 8 | (BYTE)c[1]) : NULL; lstrcpynA(g_abc[i].t, t ? t : c, 32); g_abc[i].i = i; }
        qsort(g_abc + 1, 400, sizeof *g_abc, abc_cmp); for (i = 1; i <= 400; i++) g_abc_at[g_abc[i].i] = i;
    }
    last = now ? now : 1; return g_abc_at[id];
}
static int __cdecl name_after(int a, int b) { return a != b && b != 0xffff && (a == 0xffff || abc(a) > abc(b)); }      /* 0x473988 */
/* columns with a city: the game's key is 255 - number of the city (plus a group * 256 in some lists), highest first */
static int city_key(int r)
{
    static BYTE at[43]; int c = 255 - (r & 255), i, k; const char *n[43], *t;
    if (c > 42) return r;
    if (at[0] == at[1]) for (i = 0; i < 43; i++) { t = city_old(i); n[i] = (t = name_en(t)) && t[0] && t[1] && name_text((BYTE)t[0] << 8 | (BYTE)t[1]) ? name_text((BYTE)t[0] << 8 | (BYTE)t[1]) : ""; }
    if (at[0] == at[1]) for (i = 42; i >= 0; i--) { int p = 0; for (k = 0; k < 43; k++) { int q = _stricmp(n[k], n[i]); if (q < 0 || (!q && k < i)) p++; } at[i] = p; }
    return r + c - at[c];
}
static int province_key(int r)                     /* 255 - number of the province */
{
    const char **names = (const char **)0x4e7ba4; const BYTE *of = (const BYTE *)0x4e7b78; int a = 255 - r, i, p = 0; if (a < 0 || a > 42) return r;
    for (i = 0; i < 43; i++) if (_stricmp(names[of[i]], names[a]) < 0) p++;
    return 255 - p;
}
static int __fastcall key_officers(int o, int edx, int n, int col) { int r = FN(int (THIS *)(int, int, int), 0x476694)(o, n, col); return col == 1 ? city_key(r) : r; }
static int __fastcall key_rulers(int o, int edx, int n, int col) { int r = FN(int (THIS *)(int, int, int), 0x475a88)(o, n, col); return col == 1 ? city_key(r) : r; }
static int __fastcall key_cities(int o, int edx, int n, int col) { int r = FN(int (THIS *)(int, int, int), 0x475f65)(o, n, col); return col == 0 ? city_key(r) : col == 1 ? province_key(r) : r; }
static void code_at(char *p, int lead, int i) { int t = i % 188 + 0x40; p[0] = lead + i / 188; p[1] = t >= 0x7f ? t + 1 : t; p[2] = 0; }
static const char *short_name(const char *s, int i)
{
    static char b[4][3]; static int k; char *p; int c, n; if (text_w(s) <= NAME_MAX) return s;
    c = (BYTE)s[0] << 8 | (BYTE)s[1]; p = b[k = (k + 1) & 3];
    if (c >> 8 >= 0xf6) { if (i < 238 || i > 400) return s; code_at(p, 0xf6, i + 163); return p; }
    n = ((c >> 8) - 0xf0) * 188 + (c & 255) - 0x40 - ((c & 255) > 0x7f); if (n < 0 || n >= g_name_n || !g_name_short[n]) return s;
    code_at(p, 0xf0, g_name_short[n]); return p;
}
static const char *small_name(int i, DWORD ra)          /* full name in the lists, one that fits elsewhere */
{
    const char *s = i == 0xffff ? "" : officer_code(i); if (ra >= 0x475000 && ra < 0x477000) return s; return middle(*s ? short_name(s, i) : s, 8);
}
static const char *__cdecl officer_middle(int i) { return small_name(i, (DWORD)__builtin_return_address(0)); }
static const char *__cdecl ruler_middle(BYTE r) { return small_name(r == 0xff ? 0xffff : FN(int (__cdecl *)(BYTE), 0x479190)(r), (DWORD)__builtin_return_address(0)); }
static const char *__cdecl new_button(int i) { return short_name(officer_code(i), i); }
static const char *__cdecl ruler_button(BYTE r) { int i = r == 0xff ? 0xffff : FN(int (__cdecl *)(BYTE), 0x479190)(r); return i == 0xffff ? officer_old(i) : short_name(officer_code(i), i); }
static char *__cdecl next_line(char *b, const char *s) { strcat(b, "\n"); return strcat(b, s); }
static const char *__cdecl city_middle(int i) { DWORD ra = (DWORD)__builtin_return_address(0); const char *s = name_en(city_old(i)); return ra >= 0x475000 && ra < 0x477000 ? s : middle(s, 4); }

/* the save slots: the file keeps the ruler's Japanese name, the list shows the English one */
static const char *__cdecl save_name(BYTE ruler) { const char *s; g_raw = 1; s = FN(const char *(__cdecl *)(BYTE), 0x479963)(ruler); g_raw = 0; return s; }
static int __cdecl slot_text(char *b, const char *f, int y, int m, const char *sc, const char *name) { return _snprintf(b, 49, f, y & 0xffff, m & 255, sc, name_en(name)); }

/* ------------------------------------------------------------- captions of the picture buttons, season pictures
   tr/icons.bin: per picture one operation per pixel (tools/make_icons.py) */
static BYTE *g_icons;
static int pix(const BYTE *b, int wb, int pl, int x, int y) { const BYTE *p = b + (y * wb + x / 8) * pl; int i, v = 0; for (i = 0; i < pl; i++) v |= (p[i] >> (7 - (x & 7)) & 1) << i; return v; }
static void put_icons(int file, BYTE *base, int from, int to)
{
    BYTE *q = g_icons, old[512]; int n, i, x, y, k; if (!q || !base) return; n = *(WORD *)q; q += 2;
    for (i = 0; i < n; i++) {
        int at = *(WORD *)(q + 1), wb = q[3], h = q[4], pl = q[5], len = *(WORD *)(q + 6), size = wb * h * pl; BYTE *e = q + 8, *b = base + at; int f = q[0]; q = e + len;
        if (f != file || at < from || at >= to || size > 512) continue;
        memcpy(old, b, size);
        for (y = 0; y < h; y++) for (x = 0; x < wb * 8; x++) {
            int v = *e++; if (v == 253) { v = pix(old, wb, pl, x + (signed char)e[0], y + (signed char)e[1]); e += 2; }
            if (v < 16) for (k = 0; k < pl; k++) { BYTE *p = b + (y * wb + x / 8) * pl + k, m = 0x80 >> (x & 7); *p = v >> k & 1 ? *p | m : *p & ~m; }
        }
    }
}
#define PICTURES FN(BYTE *(THIS *)(int), 0x41a3c0)(0x57e908)
static int THIS map_icons(int o, BYTE *src, int off, int len) { put_icons(0, src, 0, 0xffff); return FN(int (THIS *)(int, BYTE *, int, int), 0x42fae7)(o, src, off, len); }
static void __cdecl battle_icons(void) { FN(void (__cdecl *)(void), 0x452e81)(); put_icons(1, PICTURES, 0, 0xffff); }
static void __cdecl battle_season(void) { int at = 0x3600 + *(BYTE *)0x4ee295 * 0x200; FN(void (__cdecl *)(void), 0x452e44)(); put_icons(2, PICTURES + 0x2a60 - at, at, at + 1); }

static const char *__cdecl area_name(int i) { static const char *const n[8] = { "You, Ji and Bing", "Qing and Xu", "Yan and Yu", "Yang", "Sili, Yong and Liang", "Northern Jing", "Southern Jing", "Yi" }; i &= 0xff; return i < 8 ? n[i] : ""; }
/* the domestic window is 16 pixels wider (288) and the plates with the names 22 (94, room for 86): right half of everything moved, what is between comes from the picture itself */
#define INV_CUT 104
#define INV_BOX(f) { BYTE *px, *p2; int pitch = WINS->pitch, x0 = I(c + 0x18), y0 = I(c + 0x1c); GdiFlush(); \
    if (x0 >= 0 && y0 >= 0 && x0 + 288 <= WINS->w && y0 + 352 <= WINS->h) { px = WINS->px + y0 * pitch + x0; p2 = FN(BYTE *(__cdecl *)(int, int), 0x434d9c)(x0, y0); f(px, pitch); if (I(0x578298) && p2 != px) f(p2, I(0x5782b0)); } }
static void invest_wide(BYTE *px, int pitch)
{
    BYTE old[272]; int y, k; for (y = 0; y < 352; y++, px += pitch) {
        k = (y - 47) % 76; memcpy(old, px, 272);
        if (y >= 47 && y < 47 + 76 * 4 && (k < 27 || (k >= 36 && k < 63))) { memcpy(px + 166, old + 150, 122); memcpy(px + 112, old + 90, 54); }
        else { memcpy(px + INV_CUT + 16, old + INV_CUT, 272 - INV_CUT); memcpy(px + INV_CUT, old + INV_CUT - 16, 16); }
    }
}
static BYTE g_inv[2][20][22]; static int g_inv_y, g_inv_n;
static void inv_keep(BYTE *px, int pitch) { int y; for (y = 0; y < 20; y++) memcpy(g_inv[g_inv_n][y], px + (g_inv_y + y) * pitch + 90, 22); g_inv_n++; }
static void inv_back(BYTE *px, int pitch) { int y; for (y = 0; y < 20; y++) memcpy(px + (g_inv_y + y) * pitch + 90, g_inv[g_inv_n][y], 22); g_inv_n++; }
static void THIS invest_plate(int c, int x, int y, int w, int h, int a, int b)      /* drawn twice, 22 apart; the left one shows up to its middle */
{
    FN(void (THIS *)(int, int, int, int, int, int, int), 0x4245ce)(c, x, y, w, h, a, b); g_inv_y = y; g_inv_n = 0; INV_BOX(inv_keep)
    FN(void (THIS *)(int, int, int, int, int, int, int), 0x4245ce)(c, x + 22, y, w, h, a, b); g_inv_n = 0; INV_BOX(inv_back)
}
static void invest_labels(int c)      /* the painted labels get their English over the finished picture */
{
    BYTE *q = g_icons; int n, wx = I(c + 0x18), wy = I(c + 0x1c); Surf *s = WINS;
    GdiFlush(); if (!q || wx < 0 || wy < 0 || wx + 288 > s->w || wy + 352 > s->h) return;
    for (n = *(WORD *)q, q += 2; n--; q += 8 + *(WORD *)(q + 6)) {
        int at = *(WORD *)(q + 1) * 2, i, k, x = at % 272; if (q[0] != 3) continue; if (x >= INV_CUT) x += 16;
        for (i = 0; i < q[4]; i++) for (k = 0; k < q[3] * 8; k++) if (q[8 + i * q[3] * 8 + k] < 16) s->px[(wy + at / 272 + i) * s->pitch + wx + x + k] = 0x10 + q[8 + i * q[3] * 8 + k];
    }
}
static void THIS invest_panel(int c, int x, int y, int w, int h, int pic) { FN(void (THIS *)(int, int, int, int, int, int), 0x42485c)(c, x, y, w, h, pic); INV_BOX(invest_wide) invest_labels(c); }
static void THIS invest_up(int c, int x, int y, int w, int h, int a, int b) { FN(void (THIS *)(int, int, int, int, int, int, int), 0x424649)(c, x, y, w, h, a, b); invest_labels(c); }

/* ------------------------------------------------------------- start */
#include "layout.h"
static int same(DWORD at, const char *hex, int n) { return !IsBadReadPtr((void *)at, n) && !memcmp((void *)at, hex, n); }
static void english_window(HWND w)              /* title bar and menu */
{
    HMENU m = GetMenu(w) ? GetMenu(w) : g_menu; if (!g_en) return;
    SetWindowTextA(w, "Romance of the Three Kingdoms IV with Power Up Kit");
    if (m) { ModifyMenuA(m, 0x9c41, MF_BYCOMMAND | MF_STRING, 0x9c41, "&Quit"); ModifyMenuA(m, 0x9c45, MF_BYCOMMAND | MF_STRING, 0x9c45, "&About"); DrawMenuBar(w); }
}
static BOOL CALLBACK about_text(HWND w, LPARAM l)
{
    WCHAR t[80]; GetWindowTextW(w, t, 80);
    if (t[0] == 0x4e09) SetWindowTextA(w, "Romance of the Three Kingdoms IV with Power Up Kit"); else if (t[0] == 0xff36) SetWindowTextA(w, "Version 1.0");
    return TRUE;
}
static INT_PTR CALLBACK about(HWND w, UINT m, WPARAM a, LPARAM b)
{
    INT_PTR r = FN(INT_PTR (CALLBACK *)(HWND, UINT, WPARAM, LPARAM), 0x4cc835)(w, m, a, b); RECT q, p; HWND i;
    if (m == WM_INITDIALOG) {
        SetWindowTextA(w, "About"); EnumChildWindows(w, about_text, 0); GetClientRect(w, &q);
        for (i = GetWindow(w, GW_CHILD); i; i = GetWindow(i, GW_HWNDNEXT)) { WCHAR t[8] = L""; GetWindowTextW(i, t, 8); if (t[0] == 'R') { GetWindowRect(i, &p); MapWindowPoints(NULL, w, (POINT *)&p, 2); SetWindowPos(i, NULL, p.left, p.top, q.right - p.left - 4, p.bottom - p.top, SWP_NOZORDER); } }
        i = CreateWindowA("STATIC", "English Enhanced Patch 1.0 by Motrini (made with Claude)", WS_CHILD | WS_VISIBLE | SS_CENTER, 0, q.bottom - 2, q.right, 20, w, NULL, NULL, NULL);
        SendMessageA(i, WM_SETFONT, SendMessageA(w, WM_GETFONT, 0, 0), 0); GetWindowRect(w, &p); SetWindowPos(w, NULL, 0, 0, p.right - p.left, p.bottom - p.top + 24, SWP_NOMOVE | SWP_NOZORDER);
    }
    return r;
}
/* %2$s: the second piece, so that a sentence can use the pieces in English order; %2$L the same with a small first letter */
static void *format_old;
static void THIS format_text(int o, char *f, int *arg)
{
    char b[600], low[4][64]; int a[12], n = 0, k = 0, lows = 0; const char *p;
    if (!f || !strchr(f, '$')) { FN(void (THIS *)(int, char *, int *), format_old)(o, f, arg); return; }
    for (p = f; *p && k < 590 && n < 12; p++) {
        b[k++] = *p; if (*p != '%') continue;
        if (p[1] >= '1' && p[1] <= '9' && p[2] == '$') {
            int v = arg[p[1] - '1']; p += 3;
            if (*p == 'L') { const char *t = (const char *)v; if (t && lows < 4 && strlen(t) < 64) { char *l = strcpy(low[lows++], t); if (*l >= 'A' && *l <= 'Z') *l += 32; v = (int)l; } b[k++] = 's'; } else b[k++] = *p;
            a[n++] = v;
        } else if (p[1] == '%') b[k++] = *++p;
    }
    b[k] = 0; FN(void (THIS *)(int, char *, int *), format_old)(o, b, a);
}
/* a small window centred on an odd place was drawn beside its own area (which starts at a multiple of 8) and left its right edge behind */
static void (THIS *place_old)(int, int, int, int, int);
#ifdef MSGTEST
static void msg_dump(void)
{
    FILE *f = fopen("Z:\\tmp\\msg.txt", "w"); int b, e, k, q; if (!f) return;
    for (b = 0; b < MSG_BLOCKS; b++) for (e = 0; e < g_msg_cnt[b]; e++) for (k = 0; k < (b > 23 && b < 35 ? 1 : 24); k++) {
        BYTE save[56]; char *s, *t; int w = 0, n = 0; if (b == MSG_BLOCKS - 1) g_pre = 1;
        memcpy(save, (void *)0x4eb494, 44); for (q = 0; q < 10; q++) ((int *)0x4eb494)[q] = rand() % 340; for (q = 0; q < 4; q++) ((BYTE *)0x4eb4bc)[q] = rand() % 40;
        s = ((char *(__cdecl *)(int, int, int, int))0x48bb62)(b == MSG_BLOCKS - 1 ? e : b * 1000 + e, 0, 0, 0); memcpy((void *)0x4eb494, save, 44); g_pre = 0;
        fprintf(f, "%s%d\t%d\t", b == MSG_BLOCKS - 1 ? "P" : "", b == MSG_BLOCKS - 1 ? e : b * 1000 + e, (int)strlen(s));
        for (t = s; ; ) { char *z = strchr(t, '\n'); int l = z ? z - t : (int)strlen(t), x = text_n(t, l); n++; if (x > w) w = x; if (!z) break; t = z + 1; }
        fprintf(f, "%d\t%d\t", n, w);
        for (t = s; *t; t++) { BYTE c = *t; const char *m; if (c == '\n') fputs("|", f); else if (c >= 0x81 && !(c > 0xa0 && c < 0xe0) && t[1]) { m = name_text(c << 8 | (BYTE)t[1]); if (m) fputs(m, f); else fprintf(f, "<%02x%02x>", c, (BYTE)t[1]); t++; } else fputc(c, f); }
        fputc('\n', f);
    }
    fclose(f);
}
#endif
static void THIS place_window(int o, int x, int y, int w, int h)
{
    place_old(o, x & ~7, y, w, h);
}
static void english_start(void)
{
    char p[MAX_PATH + 32]; DWORD n, i, j; BYTE *q; int bad = 0, k;
    _snprintf(p, sizeof p, "%s\\San4_EN.dat", g_dir); g_dat = whole(p, &n);
    if (!g_dat || memcmp(g_dat, "S4EN", 4)) { logmsg("San4_EN.dat not found: Japanese text"); return; }
    if (!same(0x426d16, "\x55\x8b\xec\x81\xec\x60\x01\0\0", 9) || !same(0x426b9e, "\x55\x8b\xec\x51\x89", 5) || !same(0x48aff4, "\x55\x8b\xec", 3)
        || !same(0x403c56, "\x55\x8b\xec", 3) || !same(0x4c81b5, "\x55\x8b\xec", 3)) { logmsg("different game version: Japanese text"); return; }
    _snprintf(p, sizeof p, "%s\\..\\MESSAGE.S4", g_dir); k = load_messages(p, 0, MSG_BLOCKS - 1);
    _snprintf(p, sizeof p, "%s\\..\\PREMSG.S4", g_dir); if (k < 30 || !load_messages(p, MSG_BLOCKS - 1, 1)) { logmsg("messages could not be read: Japanese text"); return; }
    q = g_dat + 4;
    n = *(DWORD *)q; q += 4;                               /* program strings: old address, places that use it, text */
    for (i = 0; i < n; i++) {
        DWORD old = *(DWORD *)q, r = ((DWORD *)q)[1], *at = (DWORD *)q + 2; int len = *(WORD *)(at + r); char *t = (char *)(at + r) + 2;
        for (j = 0; j < r; j++) if (!IsBadReadPtr((void *)at[j], 4) && *(DWORD *)at[j] == old) { DWORD v = (DWORD)t; poke(at[j], &v, 4); } else bad++;
        q = (BYTE *)t + len;
    }
    logmsg("English: %lu strings, %d places skipped", n, bad);
    n = *(DWORD *)q; q += 4;                               /* messages: number (100000 + n for the ending), script */
    for (i = 0; i < n; i++) {
        DWORD id = *(DWORD *)q; int len = *(WORD *)(q + 4), b = id >= 100000 ? MSG_BLOCKS - 1 : id / 1000, e = id >= 100000 ? id - 100000 : id % 1000;
        if (b < MSG_BLOCKS && e < g_msg_cnt[b]) g_msg_at[b][e] = add_msg(q + 6, len);
        q += 6 + len;
    }
    logmsg("English: %lu messages", n);
    g_name_n = *(DWORD *)q; q += 4;                        /* names: Japanese as in the game, English */
    g_names = malloc(sizeof(Name) * g_name_n); g_name_txt = malloc(sizeof(char *) * g_name_n); g_name_code = malloc(3 * g_name_n);
    for (k = 0; k < g_name_n; k++) {
        int t = k % 188 + 0x40; g_names[k].i = k; g_names[k].jp = (char *)q; q += strlen((char *)q) + 1;
        g_name_txt[k] = (char *)q; q += strlen((char *)q) + 1;
        g_name_code[k][0] = 0xf0 + k / 188; g_name_code[k][1] = t >= 0x7f ? t + 1 : t; g_name_code[k][2] = 0;
    }
    g_name_short = calloc(g_name_n, 2); g_name_txt = realloc(g_name_txt, sizeof(char *) * 1128); g_code_n = g_name_n;
    for (k = 0; k < g_name_n && g_code_n < 1128; k++) { const char *t = g_name_txt[k]; if (strchr(t, ' ') && text_w(t) > NAME_MAX) { g_name_short[k] = g_code_n; g_name_txt[g_code_n++] = strdup(given_name(t)); } }
    g_fill_n = *(DWORD *)q; g_fill = q + 4; g_icons = g_fill + g_fill_n + 4;
    { DWORD a; for (a = 0x499475; a < 0x499560; a++) if (*(BYTE *)a == 0xe8 && a + 5 + *(int *)(a + 1) == 0x42fae7) { poke_call(a, map_icons); break; } }
    { DWORD a; for (a = 0x452870; a < 0x453000; a++) if (*(BYTE *)a == 0xe8) { if (a + 5 + *(int *)(a + 1) == 0x452e81) poke_call(a, battle_icons); else if (a + 5 + *(int *)(a + 1) == 0x452e44) poke_call(a, battle_season); } }
    poke_jmp(0x4c982b, area_name); poke_call(0x48d89f, invest_panel); poke_call(0x48c9a3, invest_up); poke_call(0x48ca22, invest_up); poke_call(0x48cbb1, invest_up);
    qsort(g_names, g_name_n, sizeof(Name), name_cmp);
    officer_old = keep_start(0x403c56, 10); poke_jmp(0x403c56, officer_name);
    city_old = keep_start(0x4c81b5, 10); poke_jmp(0x4c81b5, city_name);
    poke_jmp(0x473988, name_after);
#ifdef ALLYTEST
    ai_old = keep_start(0x410b7b, 6); poke_jmp(0x410b7b, ai_test); ask_old = keep_start(0x4bce10, 6); poke_jmp(0x4bce10, ask_auto);
#endif
    { DWORD f = (DWORD)key_officers; poke(0x4d6818, &f, 4); f = (DWORD)key_rulers; poke(0x4d6710, &f, 4); f = (DWORD)key_cities; poke(0x4d67c0, &f, 4); }
    poke_jmp(0x46c260, item_name); { static char f[] = "%s", *e = f; poke(0x4765dc, &e, 4); }
    poke_jmp(0x403cf8, officer_middle); poke_jmp(0x47999e, ruler_middle); poke_call(0x4a848f, next_line); poke_call(0x4a95f0, ruler_button); poke_call(0x4a8be3, new_button); { static char none[4]; char *e = none; poke(0x4a8498, &e, 4); } poke_jmp(0x4c8251, city_middle);

    put_old = keep_start(0x426d16, 9); poke_jmp(0x426d16, put); poke_jmp(0x426b9e, get_glyph);
    poke_jmp(0x48aff4, msg_byte); poke_jmp(0x48ba78, msg_seek); poke_jmp(0x48bb10, msg_block); poke_jmp(0x48f3f9, msg_ending); msg_old = keep_start(0x48bb62, 8); poke_call(0x490ad2, ending); month_hook(); poke_jmp(0x48bb62, msg_text); d4(0x48bcad, 0xfe, 0x258);
    poke_call(0x48a541, save_name); { DWORD a; for (a = 0x48a77f; a < 0x48a7a0; a++) if (*(BYTE *)a == 0xe8 && a + 5 + *(int *)(a + 1) == 0x49a86f) { poke_call(a, slot_text); break; } }
    d4(0x4cc998, 0x4cc835, (DWORD)about); format_old = keep_start(0x426293, 6); poke_jmp(0x426293, format_text);
    place_old = keep_start(0x4159ae, 6); poke_jmp(0x4159ae, place_window);
    layout_start();
    g_en = 1; logmsg("English: %d names", g_name_n);
    if (g_wnd) english_window(g_wnd);
}
