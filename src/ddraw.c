/* San4 Full Map - presentation layer for "Sangokushi IV with Power Up Kit" (Steam)
 *
 * A drop-in ddraw.dll that lives in the English folder next to San4WPK_EN.exe, a copy of the
 * game that the launcher makes.  It never changes a game file:
 *   - it supplies the few DirectDraw functions the game uses, in software,
 *     and scales the finished picture to the window or to the full screen;
 *   - it makes the game open its strategy map at 1536 x 1280 (the size of the whole map)
 *     by changing a handful of instructions in memory, after checking that they are the
 *     expected ones.
 * Every other program module that asks for DirectDraw gets the real Windows one.
 */
#define DIRECTDRAW_VERSION 0x0300
#define CINTERFACE
#define COBJMACROS
#include <math.h>
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <ddraw.h>
#define NO_DSHOW_STRSAFE
#include <dshow.h>
#include <qedit.h>
static const GUID my_SampleGrabber = { 0xC1F400A0, 0x3F08, 0x11D3, { 0x9F, 0x0B, 0x00, 0x60, 0x08, 0x03, 0x9E, 0x37 } };
static const GUID my_NullRenderer  = { 0xC1F400A4, 0x3F08, 0x11D3, { 0x9F, 0x0B, 0x00, 0x60, 0x08, 0x03, 0x9E, 0x37 } };

#define MAP_W 1536
#define MAP_H 1280
#define SCR_W 2560      /* the largest "screen" the game's windows can use */
#define SCR_H 1600
#ifndef WM_DPICHANGED
#define WM_DPICHANGED 0x02E0
#endif

static HMODULE g_exe, g_self;
static char g_dir[MAX_PATH];
static HWND g_wnd, g_movie;
static WNDPROC g_proc;
static HMENU g_menu;
static int g_full, g_laid_out, g_patched, g_active;
static RECT g_restore; static DWORD g_restore_style; static int g_restore_zoomed;

/* ------------------------------------------------------------------ log / ini */
static void logmsg(const char *f, ...)
{
    char p[MAX_PATH + 32], b[600]; va_list a; FILE *h; static int first = 1;
    va_start(a, f); _vsnprintf(b, sizeof b - 1, f, a); b[sizeof b - 1] = 0; va_end(a);
    _snprintf(p, sizeof p, "%s\\San4FullMap.log", g_dir);
    h = fopen(p, first ? "w" : "a"); first = 0;
    if (h) { fprintf(h, "%s\n", b); fclose(h); }
}
static void ini_path(char *p) { _snprintf(p, MAX_PATH + 32, "%s\\San4FullMap.ini", g_dir); }
static int ini_get(const char *k, int d)
{ char p[MAX_PATH + 32]; ini_path(p); return GetPrivateProfileIntA("Window", k, d, p); }
static void ini_set(const char *k, int v)
{ char p[MAX_PATH + 32], b[16]; ini_path(p); _snprintf(b, 16, "%d", v); WritePrivateProfileStringA("Window", k, b, p); }

/* ------------------------------------------------------------------ surfaces */
typedef struct Surf {
    IDirectDrawSurfaceVtbl *v; LONG ref;
    int w, h, pitch, primary; uint8_t *px;
    HDC dc; HBITMAP bmp, old; DWORD key; int haskey;
} Surf;
typedef struct Pal { IDirectDrawPaletteVtbl *v; LONG ref; PALETTEENTRY e[256]; } Pal;
typedef struct { void *v; LONG ref; } Obj;

static CRITICAL_SECTION g_cs;            /* guards everything in this block */
static uint8_t *g_scr; static int g_sw = 640, g_sh = 480, g_spitch;
static uint32_t g_pal[256];
static int g_mode;                       /* see the picture modes below */
static RECT g_dirty; static int g_clear, g_autozoom = 1;
static RECT g_part = { 0, 0, 640, 480 };  /* the part of the game picture that is on show */
static HANDLE g_ev, g_shown; static volatile int g_panning; static int g_sx, g_sy;   /* smooth scrolling: the map is shifted by g_sx, g_sy pixels under the windows */
/* On the strategy map the game keeps its map and its windows in two pictures and only puts them together at the end.
 * That last step is done here, so that each has its own scale: the map follows the zoom, the windows keep their size. */
#define KEEP 4
static int g_two, g_uion, g_uw = 640, g_uh = 480, g_us = 100; static uint8_t *g_ui, g_key; static short g_ux0[SCR_H], g_ux1[SCR_H]; static RECT g_udirty;   /* the windows: size, scale in percent, pixels, used part of each row */
static struct { uint8_t *px; int w, h; volatile int on; int x, y; RECT was; int key; double off; int rows; } g_sp;   /* a window that is being dragged: place in pixels of the window on the desktop */
static int g_end;                        /* the closing scenes: a picture of 640 x 400 */
static int g_plain;                      /* the picture is shown as it is: no enlarging of its middle */
static volatile int g_hold;  /* g_hold: the game is being switched to another view, show nothing new */
static uint32_t *g_film; static int g_film_on, g_film_got, g_fw, g_fh;   /* the film being played, 32 bit, top row first */

static void view_rect(RECT *r)           /* where the picture sits inside the client area */
{
    RECT c; int cw, ch, w, h, sw = g_part.right - g_part.left, sh = g_part.bottom - g_part.top;
    if (!GetClientRect(g_wnd, &c)) { SetRect(r, 0, 0, 1, 1); return; }
    cw = c.right; ch = c.bottom; if (cw < 1) cw = 1; if (ch < 1) ch = 1;
    w = cw; h = MulDiv(cw, sh, sw);
    if (h > ch) { h = ch; w = MulDiv(ch, sw, sh); }
    if (ch - h <= ch / sh + 1 && cw - w <= cw / sw + 1) { w = cw; h = ch; }   /* the part was cut to this shape, bar a rounding */
    if (g_mode == 1 && cw >= sw && ch >= sh) { int k = cw / sw < ch / sh ? cw / sw : ch / sh; w = sw * k; h = sh * k; }   /* pixel perfect: 1x, 2x, 3x ... */
    if (w < 1) w = 1; if (h < 1) h = 1;
    r->left = (cw - w) / 2; r->top = (ch - h) / 2; r->right = r->left + w; r->bottom = r->top + h;
}
static void mark(const RECT *r)
{
    RECT f, t; EnterCriticalSection(&g_cs);
    SetRect(&f, 0, 0, g_sw, g_sh);
    if (r) { if (IntersectRect(&t, r, &f)) UnionRect(&g_dirty, &g_dirty, &t); }
    else { SetRect(&g_dirty, -100000, -100000, 100000, 100000); g_udirty = g_dirty; g_clear = 1; }
    LeaveCriticalSection(&g_cs); SetEvent(g_ev);
}

/* Which part of the game's picture to show.  It always gets the shape of the window: where the
 * picture is too small for that, it is continued with the game's own background pattern
 * (64 x 48 tiles counted from the top left corner), so a part can reach beyond the picture.
 * Battles, menus and ruler selection are fixed-size pictures in the middle of such a
 * background: find what is not background and show that, at least ZOOM_W x ZOOM_H. */
#define ZOOM_W 768      /* half the map: exactly 2x in a window that shows the map 1:1 */
#define ZOOM_H 640
#define TW 64
#define TH 48
#define MARGIN 16       /* the game works in steps of 16 pixels; up to that much may be cut off */
static uint8_t g_tile[TH][TW], g_maptile[TH][TW]; static int g_frame;   /* g_frame: draw a line between the map and the pattern */
static void menu_size(int *w, int *h);
static void box_part(RECT *p); static uint8_t g_btile[TH][TW]; static int g_duel, g_talks, g_dset, box_steps(int *k), duel_scale(void);      /* g_duel: the duel screen is on */
static int talk_scale(void);
static void choose_part(RECT *p)
{
    static uint8_t ref[TH][SCR_W];
    if (g_sp.on && g_part.right > g_part.left) { *p = g_part; return; }    /* nothing moves while a window is dragged */
    int cx[4], cy[4], i, j, x, y, best = -1, mg = 0, l = 0, r = g_sw, t = 0, b = g_sh, w, h, cut = 0, cw, ch; RECT c;
    cx[0] = cx[2] = 0; cx[1] = cx[3] = (g_sw / TW - 1) * TW; cy[0] = cy[1] = 0; cy[2] = cy[3] = (g_sh / TH - 1) * TH;
    if (g_two == 2) { g_frame = 0; memcpy(g_tile, g_btile, sizeof g_tile); box_part(p); return; }
#define PX(X, Y) (g_scr + (Y) * g_spitch + (X))
    for (i = 0; i < 2 && best < 0 && !g_two; i++) {           /* three of the four corners must be the same tile */
        int same = 0;
        for (j = 0; j < 4; j++) {
            for (y = 0; y < TH; y++) if (memcmp(PX(cx[i], cy[i] + y), PX(cx[j], cy[j] + y), TW)) break;
            same += y == TH;
        }
        if (same >= 3) best = i;
    }
    w = g_sw; h = g_sh;
    g_frame = best < 0;
    if (best < 0) { memcpy(g_tile, g_maptile, sizeof g_tile); cut = g_sw != MAP_W || g_sh != MAP_H; }
    else {
        for (y = 0; y < TH; y++) memcpy(g_tile[y], PX(cx[best], cy[best] + y), TW);
        if (g_autozoom && !g_plain) {
            l = g_sw; r = -1; t = g_sh; b = -1;
            for (y = 0; y < TH; y++) for (x = 0; x < SCR_W; x += TW) memcpy(ref[y] + x, g_tile[y], TW);
            for (y = 0; y < g_sh; y++) {
                const uint8_t *q = PX(0, y), *e = ref[y % TH];
                if (!memcmp(q, e, g_sw)) continue;
                if (t > y) t = y; b = y;
                for (x = 0; x < l && q[x] == e[x]; x++) ; if (x < l) l = x;
                for (x = g_sw - 1; x > r && q[x] == e[x]; x--) ; if (x > r) r = x;
            }
            if (r < 0) { l = (g_sw - ZOOM_W) / 2; r = l + ZOOM_W; t = (g_sh - ZOOM_H) / 2; b = t + ZOOM_H; }
            else { mg = 8; l -= 8; t -= 8; r += 9; b += 9; if (l < 0) l = 0; if (t < 0) t = 0; if (r > g_sw) r = g_sw; if (b > g_sh) b = g_sh; }
            w = r - l > ZOOM_W ? r - l : ZOOM_W; h = b - t > ZOOM_H ? b - t : ZOOM_H;
        }
    }
    if ((g_duel || g_end || g_talks == 1) && !g_two && GetClientRect(g_wnd, &c) && c.bottom > 0) {        /* its size is chosen with F8 */
        int k = g_end ? min(c.right * 100 / 640, c.bottom * 100 / 400) : g_talks ? talk_scale() : duel_scale(); h = MulDiv(c.bottom, 100, k); w = MulDiv(h, c.right, c.bottom); x = (g_sw - w) / 2; y = (g_sh - h) / 2; SetRect(p, x, y, x + w, y + h); return;
    }
    if (g_plain && !g_two) { int mw, mh; menu_size(&mw, &mh); if (w < mw) w = mw; if (h < mh) h = mh; }
    if (!GetClientRect(g_wnd, &c) || c.right < 1 || c.bottom < 1) { SetRect(p, 0, 0, g_sw, g_sh); return; }
    cw = c.right; ch = c.bottom; if (cw > ch * 4) cw = ch * 4; if (ch > cw * 2) ch = cw * 2;
    { int m = cut ? MARGIN - 1 : 0, k = cw / (w - m) < ch / (h - m) ? cw / (w - m) : ch / (h - m);
      if (g_mode == 1 && k >= 1) { w = cw / k; h = ch / k; }
      else if (w * ch > cw * (h + 0) && w - MulDiv(h, cw, ch) <= m) w = MulDiv(h, cw, ch);
      else if (w * ch < cw * h && h - MulDiv(w, ch, cw) <= m) h = MulDiv(w, ch, cw);
      else if (w * ch < cw * h) w = MulDiv(h, cw, ch);
      else h = MulDiv(w, ch, cw); }
    x = (g_sw - w) / 2; y = (g_sh - h) / 2;                 /* the middle, unless that would leave something out */
    if (x > l + mg) x = l; if (x + w < r - mg) x = r - w; if (y > t + mg) y = t; if (y + h < b - mg) y = b - h;
    if (w >= g_sw) x = -((w - g_sw) / 2); else { if (x < 0) x = 0; if (x + w > g_sw) x = g_sw - w; }
    if (h >= g_sh) y = -((h - g_sh) / 2); else { if (y < 0) y = 0; if (y + h > g_sh) y = g_sh - h; }
    SetRect(p, x, y, x + w, y + h);
#undef PX
}

/* ---- picture modes, switched with Shift+F11 */
enum { M_CRISP, M_WHOLE, M_BLEND, M_COUNT };
static const char *const g_mode_name[M_COUNT] = { "Crisp - fills the screen", "Pixel perfect - whole steps", "Blended edges" };
static volatile DWORD g_label_end; static char g_label[80];
static int g_messages = 1, g_canskip = 1;      /* launcher settings: the small messages; a click ends the dragons */
static void say(const char *s)
{ if (!g_messages) return; EnterCriticalSection(&g_cs); lstrcpynA(g_label, s, sizeof g_label); g_label_end = (GetTickCount() + 2000) | 1; LeaveCriticalSection(&g_cs); mark(NULL); }

/* ---- scaler: every output pixel is the exact average of the source area it covers.
 *      Sharp when enlarging, complete (no dropped lines) when shrinking.            */
typedef struct { int first, n; uint16_t w[6]; } Tap;
static void make_taps(Tap *t, int dst, int src, int mode)
{
    int i, j, k;
    if (mode != M_BLEND && dst >= src) {        /* every output pixel is exactly one game pixel */
        for (i = 0; i < dst; i++) { t[i].first = (int)(((int64_t)i * 2 + 1) * src / (dst * 2)); t[i].n = 1; t[i].w[0] = 256; }
        return;
    }
    for (i = 0; i < dst; i++) {
        double a = (double)i * src / dst, b = (double)(i + 1) * src / dst, len = b - a; int sum = 0, big = 0;
        t[i].first = (int)a; t[i].n = 0;
        for (j = (int)a; j < src && j < b - 1e-9 && t[i].n < 6; j++) {
            double l = j > a ? j : a, r = j + 1 < b ? j + 1 : b; int w = (int)((r - l) / len * 256 + .5);
            k = t[i].n++; t[i].w[k] = (uint16_t)w; sum += w; if (t[i].w[k] > t[i].w[big]) big = k;
        }
        t[i].w[big] = (uint16_t)(t[i].w[big] + 256 - sum);
        while (t[i].n > 1 && !t[i].w[t[i].n - 1]) t[i].n--;
    }
}
static Tap *g_tx, *g_ty; static int g_tmode, g_tdw, g_tdh, g_tsw, g_tsh;
static uint32_t *g_src32; static int g_src32n;
static uint8_t *g_rows; static int g_rowsn;
static uint32_t *g_out; static HBITMAP g_obmp, g_oold; static HDC g_odc; static int g_ow, g_oh;

static int first_hit(const Tap *t, int n, int s) { int i = 0; while (i < n && t[i].first + t[i].n <= s) i++; return i; }
static int last_hit(const Tap *t, int n, int s) { int i = n; while (i > 0 && t[i - 1].first >= s) i--; return i; }

#include "output.h"

/* the last step: the scaled picture, the game's windows and a window being dragged, into one buffer for the desktop */
static void finish(const RECT *v, RECT d, RECT ud, int two, int clear, int sw, int sh, HDC dc)
{
    static uint32_t *fin; static HDC fdc; static HBITMAP fb, fo; static int fw, fh, tn; static int *tx, *sx; RECT c, r, sp; int x, y, w, h, us = g_us, last = -1, sa = 0, se = 0;
    GetClientRect(g_wnd, &c); w = c.right; h = c.bottom; if (w < 1 || h < 1) return;
    if (!fdc || w > fw || h > fh) {
        BITMAPINFO bi; memset(&bi, 0, sizeof bi); if (fdc) { SelectObject(fdc, fo); DeleteObject(fb); DeleteDC(fdc); }
        fw = w; fh = h; bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
        fdc = CreateCompatibleDC(NULL); fb = CreateDIBSection(fdc, &bi, DIB_RGB_COLORS, (void **)&fin, NULL, 0); if (!fb) { DeleteDC(fdc); fdc = NULL; return; } fo = SelectObject(fdc, fb); clear = 1;
    }
    if (w > tn) { tn = w; tx = realloc(tx, tn * sizeof(int)); sx = realloc(sx, tn * sizeof(int)); }
    if (clear) r = c;
    else {
        r = d;                                                             /* in pixels of the desktop window already */
        if (two && !IsRectEmpty(&ud)) { RECT t; SetRect(&t, ud.left <= 0 ? 0 : ud.left * us / 100 - 1, ud.top <= 0 ? 0 : ud.top * us / 100 - 1, ud.right > g_uw ? w : ud.right * us / 100 + 2, ud.bottom > g_uh ? h : ud.bottom * us / 100 + 2); UnionRect(&r, &r, &t); }
        UnionRect(&r, &r, &g_sp.was);
    }
    SetRectEmpty(&sp);
    if (g_sp.on) { if (two) SetRect(&sp, g_sp.x, g_sp.y, g_sp.x + g_sp.w * us / 100, g_sp.y + g_sp.h * us / 100);
        else SetRect(&sp, g_sp.x, g_sp.y, g_sp.x + MulDiv(g_sp.w, v->right - v->left, sw), g_sp.y + MulDiv(g_sp.h, v->bottom - v->top, sh));
        UnionRect(&r, &r, &sp); }
    g_sp.was = sp;
    if (!IntersectRect(&r, &r, &c)) return;
    for (x = r.left; x < r.right; x++) tx[x] = x * 100 / us;
    if (g_sp.on) { sa = sp.left > r.left ? sp.left : r.left; se = sp.right < r.right ? sp.right : r.right;
        for (x = sa; x < se; x++) { int i = two ? (x - sp.left) * 100 / us : (x - sp.left) * g_sp.w / (sp.right - sp.left); sx[x] = i < g_sp.w ? i : g_sp.w - 1; } }
    for (y = r.top; y < r.bottom; y++) {
        uint32_t *o = fin + y * fw; int a = r.left > v->left ? r.left : v->left, b = r.right < v->right ? r.right : v->right;
        if (y < v->top || y >= v->bottom || a >= b) memset(o + r.left, 0, (r.right - r.left) * 4);
        else { if (r.left < a) memset(o + r.left, 0, (a - r.left) * 4); memcpy(o + a, g_out + (y - v->top) * g_ow + a - v->left, (b - a) * 4); if (b < r.right) memset(o + b, 0, (r.right - b) * 4); }
        if (two && g_uion) {
            int u = y * 100 / us; if (u < g_uh && g_ux1[u] > g_ux0[u]) {
                const uint8_t *q = g_ui + u * SCR_W; int e = (g_ux1[u] * us + 99) / 100; x = g_ux0[u] * us / 100; if (x < r.left) x = r.left; if (e > r.right) e = r.right;
                for (; x < e; x++) { uint8_t p = q[tx[x]]; if (p != g_key) o[x] = g_pal[p]; } } }
        if (y >= sp.top && y < sp.bottom) {
            int sy = (int)(g_sp.off + (double)(y - sp.top) * g_sp.h / (sp.bottom - sp.top)); const uint8_t *q; if (sy >= g_sp.rows) sy = g_sp.rows - 1;
            if (g_sp.key < 0 && sy == last && sa < se) { memcpy(o + sa, o - fw + sa, (se - sa) * 4); continue; }      /* a list: no gaps, equal lines are copied */
            q = g_sp.px + sy * g_sp.w; last = sy; for (x = sa; x < se; x++) { uint8_t p = q[sx[x]]; if (p != g_sp.key) o[x] = g_pal[p]; } }
    }
    GdiFlush(); BitBlt(dc, r.left, r.top, r.right - r.left, r.bottom - r.top, fdc, r.left, r.top, SRCCOPY); out_touch(EqualRect(&r, &c) ? NULL : &r);
}
static void present(void)
{
    LARGE_INTEGER q0, q1, qf; static int lw, lh; RECT d, ud, v, c, part; int two, idle = 0, mode, film, clear, sw, sh, dw, dh, x, y, k, x0, x1, y0, y1, sy0, sy1, rowb; HDC dc;
    if (!g_wnd || g_hold || IsIconic(g_wnd)) return;
    QueryPerformanceCounter(&q0);
    if (g_movie && IsWindow(g_movie) && IsWindowVisible(g_movie)) {
        X.paused = 1; dc = GetDC(g_wnd); GetClientRect(g_wnd, &c);      /* the child window is clipped out */
        FillRect(dc, &c, GetStockObject(BLACK_BRUSH)); ReleaseDC(g_wnd, dc);
        EnterCriticalSection(&g_cs); SetRectEmpty(&g_dirty); g_clear = 1; LeaveCriticalSection(&g_cs);
        return;
    }
    EnterCriticalSection(&g_cs);
    d = g_dirty; ud = g_udirty; clear = g_clear; SetRectEmpty(&g_dirty); SetRectEmpty(&g_udirty); g_clear = 0;
    film = g_film_on; mode = g_mode; two = g_two && !film; if (!two) SetRectEmpty(&ud);
    if (film) { SetRect(&part, 0, 0, g_fw, g_fh); d = part; }
    else {
        if (!g_scr || (IsRectEmpty(&d) && IsRectEmpty(&ud) && !g_sp.on && IsRectEmpty(&g_sp.was))) { LeaveCriticalSection(&g_cs); return; }
        choose_part(&part);
    }
    if (!EqualRect(&part, &g_part)) { g_part = part; d = part; clear = 1; }
    sw = part.right - part.left; sh = part.bottom - part.top;
    if (!IntersectRect(&d, &d, &part)) {       /* only windows changed */
        LeaveCriticalSection(&g_cs); if (!two && !g_sp.on && IsRectEmpty(&g_sp.was)) return;
        if (sw != g_tsw || sh != g_tsh || !g_odc) { mark(NULL); return; }
        view_rect(&v); dw = v.right - v.left; dh = v.bottom - v.top; if (dw != g_tdw || dh != g_tdh) { mark(NULL); return; }
        SetRectEmpty(&d); idle = 1; dc = out_dc(); goto show;
    }
    OffsetRect(&d, -part.left, -part.top);
    if (sw * sh > g_src32n) { free(g_src32); g_src32n = sw * sh; g_src32 = malloc(g_src32n * 4); }
    for (y = d.top; y < d.bottom; y++) {
        const uint8_t *s; uint32_t *o = g_src32 + y * sw;
        if (film) { if (g_film_got) memcpy(o, g_film + y * sw, sw * 4); else memset(o, 0, sw * 4); continue; }
        { int py = y + part.top, a = -part.left, e = g_sw - part.left; const uint8_t *q = g_tile[(py + 480 * TH) % TH];   /* picture columns: a to e */
          if (py < 0 || py >= g_sh) a = e = d.right;
          if (a < d.left) a = d.left; if (a > d.right) a = d.right; if (e > d.right) e = d.right; if (e < a) e = a;
          for (x = d.left; x < a; x++) o[x] = g_pal[q[(x + part.left) & (TW - 1)]];
          if (a < e) { s = g_scr + py * g_spitch + part.left; for (; x < e; x++) o[x] = g_pal[s[x]]; }
          for (; x < d.right; x++) o[x] = g_pal[q[(x + part.left) & (TW - 1)]];
          if (g_frame && py >= -4 && py < g_sh + 4) {
              static const uint32_t line[4] = { 0x201008, 0xd08850, 0x905030, 0x100804 }; int k, up = py < 0 ? -1 - py : py >= g_sh ? py - g_sh : -1;
              for (k = 3; k > up; k--) { int xl = -1 - k - part.left, xr = g_sw + k - part.left;
                  if (xl >= d.left && xl < d.right) o[xl] = line[k]; if (xr >= d.left && xr < d.right) o[xr] = line[k]; }
              if (up >= 0) for (x = -1 - up - part.left; x <= g_sw + up - part.left; x++) if (x >= d.left && x < d.right) o[x] = line[up];
          } }
    }
    view_rect(&v);
    LeaveCriticalSection(&g_cs);
    dw = v.right - v.left; dh = v.bottom - v.top;

    if (mode != g_tmode || dw != g_tdw || dh != g_tdh || sw != g_tsw || sh != g_tsh) {
        g_tx = realloc(g_tx, dw * sizeof(Tap)); g_ty = realloc(g_ty, dh * sizeof(Tap));
        make_taps(g_tx, dw, sw, mode); make_taps(g_ty, dh, sh, mode); g_tmode = mode;
        g_tdw = dw; g_tdh = dh; g_tsw = sw; g_tsh = sh;
        if (!film && (d.left || d.top || d.right != sw || d.bottom != sh)) { mark(NULL); return; }
    }
    if (!g_odc || dw > g_ow || dh > g_oh) {
        BITMAPINFO bi; memset(&bi, 0, sizeof bi);
        if (g_odc) { SelectObject(g_odc, g_oold); DeleteObject(g_obmp); DeleteDC(g_odc); }
        g_ow = dw; g_oh = dh; bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = dw; bi.bmiHeader.biHeight = -dh;
        bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
        g_odc = CreateCompatibleDC(NULL);
        g_obmp = CreateDIBSection(g_odc, &bi, DIB_RGB_COLORS, (void **)&g_out, NULL, 0);
        if (!g_obmp) { DeleteDC(g_odc); g_odc = NULL; g_ow = g_oh = 0; return; }
        g_oold = SelectObject(g_odc, g_obmp);
    }
    x0 = first_hit(g_tx, dw, d.left); x1 = last_hit(g_tx, dw, d.right);
    y0 = first_hit(g_ty, dh, d.top);  y1 = last_hit(g_ty, dh, d.bottom);
    if (x0 >= x1 || y0 >= y1) return;
    /* pixels next to the changed area also mix in neighbours that this pass did not convert:
       those are still in g_src32 from an earlier pass, except after a palette change, which
       always marks the whole picture */
    sy0 = g_ty[y0].first; sy1 = g_ty[y1 - 1].first + g_ty[y1 - 1].n;
    rowb = (x1 - x0) * 4;
    if (rowb * sh > g_rowsn) { free(g_rows); g_rowsn = rowb * sh; g_rows = malloc(g_rowsn); }
    for (y = sy0; y < sy1; y++) {
        const uint8_t *s = (const uint8_t *)(g_src32 + y * sw); uint8_t *o = g_rows + y * rowb;
        for (x = x0; x < x1; x++, o += 4) {
            const Tap *t = &g_tx[x]; const uint8_t *p = s + t->first * 4;
            if (t->n == 1) { *(uint32_t *)o = *(const uint32_t *)p; continue; }
            { unsigned b = 128, g = 128, r = 128;
              for (k = 0; k < t->n; k++, p += 4) { b += p[0] * t->w[k]; g += p[1] * t->w[k]; r += p[2] * t->w[k]; }
              o[0] = b >> 8; o[1] = g >> 8; o[2] = r >> 8; o[3] = 0; }
        }
    }
    for (y = y0; y < y1; y++) {
        const Tap *t = &g_ty[y]; uint8_t *o = (uint8_t *)(g_out + y * g_ow + x0);
        const uint8_t *a = g_rows + t->first * rowb;
        if (t->n == 1) memcpy(o, a, rowb);
        else if (t->n == 2) { const uint8_t *b = a + rowb; unsigned wa = t->w[0], wb = t->w[1];
            for (x = 0; x < rowb; x++) o[x] = (uint8_t)((a[x] * wa + b[x] * wb + 128) >> 8); }
        else for (x = 0; x < rowb; x++) { unsigned s = 128; for (k = 0; k < t->n; k++) s += a[x + k * rowb] * t->w[k]; o[x] = (uint8_t)(s >> 8); }
    }
    GdiFlush();
    dc = out_dc(); SetRect(&d, v.left + x0, v.top + y0, v.left + x1, v.top + y1);
show:
    if (two || g_sp.on || !IsRectEmpty(&g_sp.was)) { finish(&v, d, ud, two, clear, sw, sh, dc); goto label; }
    if (clear) {
        RECT b; HBRUSH br = GetStockObject(BLACK_BRUSH); GetClientRect(g_wnd, &c);
        SetRect(&b, 0, 0, c.right, v.top); FillRect(dc, &b, br);
        SetRect(&b, 0, v.bottom, c.right, c.bottom); FillRect(dc, &b, br);
        SetRect(&b, 0, v.top, v.left, v.bottom); FillRect(dc, &b, br);
        SetRect(&b, v.right, v.top, c.right, v.bottom); FillRect(dc, &b, br);
    }
    BitBlt(dc, v.left + x0, v.top + y0, x1 - x0, y1 - y0, g_odc, x0, y0, SRCCOPY); out_touch(clear ? NULL : &d);
label:
    if (g_label_end) {
        char b[80]; HFONT f = CreateFontA(-MulDiv(18, v.bottom - v.top, 1000) - 6, 0, 0, 0, FW_BOLD, 0, 0, 0, ANSI_CHARSET, 0, 0, 0, 0, "Tahoma"), o = SelectObject(dc, f);
        _snprintf(b, sizeof b, "  %s  ", g_label); SetBkColor(dc, 0); SetTextColor(dc, 0xffffff);
        TextOutA(dc, v.left + 24, v.bottom - 48 - MulDiv(18, v.bottom - v.top, 1000), b, lstrlenA(b)); SelectObject(dc, o); DeleteObject(f); X.all = 1;
    }
    out_release(dc);
    if (!idle && x1 - x0 == dw && y1 - y0 == dh && (dw != lw || dh != lh)) {
        lw = dw; lh = dh; QueryPerformanceCounter(&q1); QueryPerformanceFrequency(&qf);
        logmsg("showing %dx%d as %dx%d, %d us per full redraw", sw, sh, dw, dh, (int)((q1.QuadPart - q0.QuadPart) * 1000000 / qf.QuadPart));
    }
}
static void watch_keys(void);
static DWORD WINAPI present_thread(void *u)
{
    X.api = ini_get("Direct3D", 1) == 2 ? 9 : 11; X.on = ini_get("Direct3D", 1) != 0; if (X.on) timeBeginPeriod(1); else logmsg("Direct3D is off, using GDI");
    for (;;) {
        WaitForSingleObject(g_ev, out_wait());
        if (X.stop) { out_device_gone(); if (X.d3d) IDirect3D9_Release(X.d3d); X.d3d = NULL; X.stopped = 1; return 0; }
        if (g_label_end && (int)(GetTickCount() - g_label_end) > 0) { g_label_end = 0; mark(NULL); }
        if (X.on) watch_keys();
        present(); out_flip(); if (g_shown) SetEvent(g_shown); if (!g_panning) Sleep(X.on ? 1 : 8);
    }
    return 0;
}

/* ------------------------------------------------------------------ window */
static void layout_movie(void)               /* 640x480 films, as large as fits; game thread only */
{
    static DWORD (WINAPI *send)(UINT, UINT, DWORD, DWORD); RECT c; int w, h; struct { DWORD cb; RECT r; } put;
    if (!g_movie || !IsWindow(g_movie) || !(*(DWORD *)0x579a88 & 0x100)) return;
    GetClientRect(g_wnd, &c); w = c.right; h = MulDiv(w, 3, 4); if (h > c.bottom) { h = c.bottom; w = MulDiv(h, 4, 3); }
    MoveWindow(g_movie, (c.right - w) / 2, (c.bottom - h) / 2, w, h, TRUE);
    if (!send) send = (void *)GetProcAddress(GetModuleHandleA("winmm"), "mciSendCommandA");
    memset(&put, 0, sizeof put); put.r.right = w; put.r.bottom = h;         /* MCI rectangles are x, y, width, height */
    if (send) { DWORD e = send(*(WORD *)0x4e2858, 0x842 /* MCI_PUT */, 0x50000 /* MCI_DGV_PUT_DESTINATION | MCI_DGV_RECT */, (DWORD)&put);
        logmsg("film stretched to %dx%d, result %lu", w, h, e); }
}
static void monitor_info(HWND w, MONITORINFO *mi)
{ mi->cbSize = sizeof *mi; GetMonitorInfoA(MonitorFromWindow(w, MONITOR_DEFAULTTONEAREST), mi); }

static void save_window(void);
static int window_dpi(void)
{
    UINT (WINAPI *f)(HWND) = (void *)GetProcAddress(GetModuleHandleA("user32"), "GetDpiForWindow"); int d = 0; HDC dc;
    if (f) d = f(g_wnd);
    if (!d) { dc = GetDC(NULL); d = GetDeviceCaps(dc, LOGPIXELSX); ReleaseDC(NULL, dc); }
    return d ? d : 96;
}
/* first placement: the map at its true size (times the Windows display scaling) or, if that
   does not fit above the task bar, the largest size that does */
static void layout_window(void)
{
    MONITORINFO mi; RECT w, c; int nw, nh, aw, ah, cw, ch, x, y, pass, dpi;
    int sw = ini_get("Width", 0), sh = ini_get("Height", 0), sx = ini_get("X", -99999), sy = ini_get("Y", -99999);
    int want_w = ini_get("NewWidth", 0), want_h = ini_get("NewHeight", 0);      /* a size chosen in the launcher: used once */
    g_laid_out = 1;
    if (want_w >= 480 && want_h >= 400) {
        ini_set("NewWidth", 0); ini_set("NewHeight", 0);
        if (sx != -99999) { RECT r; SetRect(&r, sx, sy, sx + 40, sy + 40); if (MonitorFromRect(&r, MONITOR_DEFAULTTONULL)) SetWindowPos(g_wnd, 0, sx, sy, 0, 0, SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE); }
        sw = 0;
    } else want_w = 0;
    if (sw >= 320 && sh >= 240 && sx != -99999) {
        RECT r; SetRect(&r, sx, sy, sx + sw, sy + 40);
        if (MonitorFromRect(&r, MONITOR_DEFAULTTONULL)) {
            SetWindowPos(g_wnd, 0, sx, sy, sw, sh, SWP_NOZORDER | SWP_NOACTIVATE);
            if (ini_get("Maximized", 0)) ShowWindow(g_wnd, SW_MAXIMIZE);
            return;
        }
    }
    for (pass = 0; pass < 2; pass++) {          /* twice: the menu bar can wrap or rescale */
        monitor_info(g_wnd, &mi); dpi = window_dpi();
        GetWindowRect(g_wnd, &w); GetClientRect(g_wnd, &c);
        nw = (w.right - w.left) - c.right; nh = (w.bottom - w.top) - c.bottom;
        if (!pass && c.right < 100) nw = nh = 60;
        aw = mi.rcWork.right - mi.rcWork.left - nw; ah = mi.rcWork.bottom - mi.rcWork.top - nh;
        cw = want_w ? want_w : MulDiv(MAP_W, dpi, 96); ch = want_w ? want_h : MulDiv(MAP_H, dpi, 96);
        { int rw = cw, rh = ch;
          if (ch > ah) { ch = ah; cw = MulDiv(ch, rw, rh); }
          if (cw > aw) { cw = aw; ch = MulDiv(cw, rh, rw); } }
        x = mi.rcWork.left + (aw - cw) / 2; y = mi.rcWork.top + (ah - ch) / 2;
        SetWindowPos(g_wnd, 0, x, y, cw + nw, ch + nh, SWP_NOZORDER | SWP_NOACTIVATE);
    }
    GetClientRect(g_wnd, &c);
    if (want_w) save_window();
    logmsg("window: dpi %d, picture area %ldx%ld", dpi, c.right, c.bottom);
}
static void save_window(void)
{
    WINDOWPLACEMENT p; RECT r; p.length = sizeof p;
    if (g_full || !g_laid_out || IsIconic(g_wnd) || !GetWindowPlacement(g_wnd, &p)) return;
    ini_set("Maximized", IsZoomed(g_wnd) ? 1 : 0);
    if (IsZoomed(g_wnd)) return;
    GetWindowRect(g_wnd, &r);
    ini_set("X", r.left); ini_set("Y", r.top); ini_set("Width", r.right - r.left); ini_set("Height", r.bottom - r.top);
}
static void set_full(int on)
{
    if (on == g_full) return;
    if (on) {
        MONITORINFO mi; monitor_info(g_wnd, &mi);
        save_window();
        g_restore_style = GetWindowLongA(g_wnd, GWL_STYLE); g_restore_zoomed = IsZoomed(g_wnd);
        if (g_restore_zoomed) ShowWindow(g_wnd, SW_RESTORE);
        GetWindowRect(g_wnd, &g_restore); g_full = 1; g_menu = GetMenu(g_wnd); SetMenu(g_wnd, NULL);
        SetWindowLongA(g_wnd, GWL_STYLE, (GetWindowLongA(g_wnd, GWL_STYLE) & ~(WS_CAPTION | WS_THICKFRAME | WS_MAXIMIZEBOX)) | WS_POPUP);
        SetWindowPos(g_wnd, HWND_TOP, mi.rcMonitor.left, mi.rcMonitor.top, mi.rcMonitor.right - mi.rcMonitor.left,
                     mi.rcMonitor.bottom - mi.rcMonitor.top, SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
    } else {
        SetWindowLongA(g_wnd, GWL_STYLE, (g_restore_style & ~(WS_MAXIMIZE | WS_MINIMIZE)) | (GetWindowLongA(g_wnd, GWL_STYLE) & WS_VISIBLE));
        SetMenu(g_wnd, g_menu);
        SetWindowPos(g_wnd, HWND_NOTOPMOST, g_restore.left, g_restore.top, g_restore.right - g_restore.left,
                     g_restore.bottom - g_restore.top, SWP_FRAMECHANGED | SWP_NOOWNERZORDER);
        g_full = 0;
        if (g_restore_zoomed) ShowWindow(g_wnd, SW_MAXIMIZE);
    }
    ini_set("Fullscreen", g_full); layout_movie(); mark(NULL);
}
static void film_events(void);
static void ask_zoom(int step);
static void next_ui(void);
static void refresh_view(void);
static int ask_pan(void);
static DWORD g_skip;                         /* Esc during a film, or on the farewell screen, works like a click */
static int g_sizing; static DWORD g_asked;
/* Shift+F9: give the window another shape.  Full screen has the shape of the display. */
static void next_shape(void)
{
    static const struct { int w, h; const char *name; } sh[3] = { { 16, 9, "Window: 16:9" }, { 16, 10, "Window: 16:10" }, { MAP_W, MAP_H, "Window: shape of the whole map" } };
    RECT c, w; MONITORINFO mi; int i, best = 2, cw, ch, nw, nh, aw, ah, x, y;
    if (g_full) { say("Full screen always has the shape of the display"); return; }
    if (IsZoomed(g_wnd)) ShowWindow(g_wnd, SW_RESTORE);
    GetClientRect(g_wnd, &c);
    for (i = 0; i < 3; i++) if (abs(c.bottom - MulDiv(c.right, sh[i].h, sh[i].w)) < abs(c.bottom - MulDiv(c.right, sh[best].h, sh[best].w))) best = i;   /* the nearest one */
    i = (best + 1) % 3;
    for (best = 0; best < 2; best++) {          /* twice: the menu bar can wrap */
        GetClientRect(g_wnd, &c); GetWindowRect(g_wnd, &w); monitor_info(g_wnd, &mi);
        nw = (w.right - w.left) - c.right; nh = (w.bottom - w.top) - c.bottom;
        aw = mi.rcWork.right - mi.rcWork.left - nw; ah = mi.rcWork.bottom - mi.rcWork.top - nh;
        cw = c.right; if (cw > aw) cw = aw; ch = MulDiv(cw, sh[i].h, sh[i].w);
        if (ch > ah) { ch = ah; cw = MulDiv(ch, sh[i].w, sh[i].h); }
        x = w.left + (c.right - cw) / 2; y = w.top + (c.bottom - ch) / 2;
        if (x + cw + nw > mi.rcWork.right) x = mi.rcWork.right - cw - nw; if (y + ch + nh > mi.rcWork.bottom) y = mi.rcWork.bottom - ch - nh;
        if (x < mi.rcWork.left) x = mi.rcWork.left; if (y < mi.rcWork.top) y = mi.rcWork.top;
        SetWindowPos(g_wnd, 0, x, y, cw + nw, ch + nh, SWP_NOZORDER | SWP_NOACTIVATE);
    }
    save_window(); say(sh[i].name); refresh_view();
}
static void next_mode(void)
{
    g_mode = (g_mode + 1) % M_COUNT; ini_set("Mode", g_mode); say(g_mode_name[g_mode]);
}
/* Shift+F9 and Shift+F11.  Steam's overlay, which comes along with Direct3D, puts itself in front of the functions that
 * tell which keys are down and of the message queue, so the answer can be wrong or the key can go missing.  Windows'
 * own entry points (win32u.dll) are asked as well, and the presenting thread watches the two keys besides the messages. */
#define WM_SHIFTKEY (WM_APP + 0x5a5)
static int key_down(int k)
{
    static SHORT (WINAPI *raw)(int); static int looked; SHORT a, b, c;
    if (!looked) { HMODULE m = LoadLibraryA("win32u.dll"); if (m) raw = (void *)GetProcAddress(m, "NtUserGetAsyncKeyState"); looked = 1; }
#ifdef KEYTEST
    return raw ? raw(k) < 0 : GetAsyncKeyState(k) < 0;
#endif
    a = GetKeyState(k); b = GetAsyncKeyState(k); c = raw ? raw(k) : 0;
    return a < 0 || b < 0 || c < 0;
}
static void shift_key(int k, const char *way)      /* once for each press, whichever way it was noticed first */
{
    static LONG last[2]; static int told; LONG t = GetMessageTime(); int i = k == VK_F11;
    if (last[i] && abs(t - last[i]) < 180) return;
    last[i] = t | 1; if (told < 6) { told++; logmsg("Shift+F%d (%s; shift %d %d)", i ? 11 : 9, way, GetKeyState(VK_SHIFT) < 0, GetAsyncKeyState(VK_SHIFT) < 0); }
    if (i) next_mode(); else next_shape();
}
static void watch_keys(void)                       /* presenting thread */
{
    static int was[2] = { 1, 1 }; int i, d;
    if (GetForegroundWindow() != g_wnd) { was[0] = was[1] = 1; return; }
    for (i = 0; i < 2; i++) { d = key_down(i ? VK_F11 : VK_F9); if (d && !was[i] && key_down(VK_SHIFT)) PostMessageA(g_wnd, WM_SHIFTKEY, i ? VK_F11 : VK_F9, 0); was[i] = d; }
}
static int edit_key(UINT m, WPARAM k);
static int list_wheel(int rows);
static int list_key(int k);
static BOOL WINAPI h_ScreenToClient(HWND w, LPPOINT p);
static LRESULT CALLBACK wndproc(HWND w, UINT m, WPARAM wp, LPARAM lp)
{
    if ((m == WM_KEYDOWN || m == WM_CHAR) && edit_key(m, wp)) return 0;
    switch (m) {
    case WM_KEYDOWN: if (wp == VK_F11) { if (!(lp & 0x40000000)) { if (key_down(VK_SHIFT)) shift_key(VK_F11, "message"); else set_full(!g_full); } return 0; }
        if (wp == VK_F9) { if (!(lp & 0x40000000)) { if (key_down(VK_SHIFT)) shift_key(VK_F9, "message"); else ask_zoom(0); } return 0; }
        if (wp == VK_F8) { if (!(lp & 0x40000000)) next_ui(); return 0; }
        if (wp == VK_ESCAPE) { if (!(lp & 0x40000000) && IsWindowEnabled(w) && GetTickCount() - g_asked > 300) { if (g_film_on || (g_patched && *(int *)0x57fa70)) g_skip = GetTickCount() | 1; else PostMessageA(w, WM_CLOSE, 0, 0); } return 0; }      /* like the X: the game asks first */
        if ((wp == 'W' || wp == 'A' || wp == 'S' || wp == 'D') && (list_key((int)wp) || ask_pan())) return 0;
        break;
    case WM_CHAR: if (wp == 27 && !*(int *)0x57fa70) return 0; if (wp < 128 && wp > 32 && strchr("wasdWASD", (int)wp) && (list_key(0) || ask_pan())) return 0; break;
    case 0x020A /* WM_MOUSEWHEEL */: if (!list_wheel((short)HIWORD(wp) > 0 ? -3 : 3)) ask_zoom((short)HIWORD(wp) > 0 ? 1 : -1); return 0;
    case WM_SYSKEYDOWN: if (wp == VK_RETURN && (lp & 0x20000000)) { if (!(lp & 0x40000000)) set_full(!g_full); return DefWindowProcA(w, m, wp, lp); } break;
    case WM_SYSCHAR: if (wp == VK_RETURN) return 0; break;
    case WM_GETMINMAXINFO: {
        MINMAXINFO *i = (MINMAXINFO *)lp; LRESULT r = DefWindowProcA(w, m, wp, lp);
        i->ptMinTrackSize.x = 480; i->ptMinTrackSize.y = 420; return r; }
    case WM_DISPLAYCHANGE:                      /* harmless now; the game would minimise and complain */
        mark(NULL); return 0;
    case WM_DPICHANGED: return 0;
    case WM_DESTROY: out_stop(); break;
    case WM_APP + 0x5a4: film_events(); return 0;
    case WM_SHIFTKEY: shift_key((int)wp, "watched"); return 0;
    case WM_ERASEBKGND: mark(NULL); return 1;
    case WM_PAINT: { LRESULT r = CallWindowProcA(g_proc, w, m, wp, lp); mark(NULL); return r; }
    case WM_SIZE: { LRESULT r = CallWindowProcA(g_proc, w, m, wp, lp); if (wp != SIZE_MINIMIZED) { layout_movie(); if (!g_sizing) refresh_view(); mark(NULL); } return r; }
    case WM_ENTERSIZEMOVE: g_sizing = 1; break;
    case WM_EXITSIZEMOVE: g_sizing = 0; save_window(); refresh_view(); break;
    case WM_CLOSE: { LRESULT r; save_window(); r = CallWindowProcA(g_proc, w, m, wp, lp); g_asked = GetTickCount(); return r; }
    }
    return CallWindowProcA(g_proc, w, m, wp, lp);
}

/* ------------------------------------------------------------------ film player
 * The game plays its films through MCI, which draws them at 640 x 480 whatever it is told.
 * So films are played here: Windows decodes them and plays the sound, every picture comes
 * back to us and goes through the same scaler as the game. */
#define FILM_DEV 0x5a4
#define WM_FILM (WM_APP + 0x5a4)
#define MM_NOTIFY 0x3b9
#include "film_text.h"
static int g_film_en;
static struct { IGraphBuilder *g; IMediaControl *c; IMediaEventEx *e; IMediaSeeking *s; ISampleGrabber *sg; int up, playing; } F;

static HRESULT WINAPI cb_qi(ISampleGrabberCB *t, REFIID i, void **o)
{ if (IsEqualGUID(i, &IID_IUnknown) || IsEqualGUID(i, &IID_ISampleGrabberCB)) { *o = t; return S_OK; } *o = NULL; return E_NOINTERFACE; }
static ULONG WINAPI cb_ref(ISampleGrabberCB *t) { return 2; }
static HRESULT WINAPI cb_sample(ISampleGrabberCB *t, double tm, IMediaSample *m) { return S_OK; }
static HRESULT WINAPI cb_buffer(ISampleGrabberCB *t, double tm, BYTE *b, long n)
{
    int y;
    EnterCriticalSection(&g_cs);
    if (g_film && n >= g_fw * g_fh * 4) {
        for (y = 0; y < g_fh; y++) memcpy(g_film + y * g_fw, b + (F.up ? g_fh - 1 - y : y) * g_fw * 4, g_fw * 4);
        if (g_film_en == 1) film_text((DWORD *)g_film, tm); else if (g_film_en) film_text_end((DWORD *)g_film, tm);
        if (!g_film_got) { g_film_got = 1; logmsg("film: first picture shown"); }
    }
    LeaveCriticalSection(&g_cs); SetEvent(g_ev);
    return S_OK;
}
static ISampleGrabberCBVtbl g_cbv = { cb_qi, cb_ref, cb_ref, cb_sample, cb_buffer };
static ISampleGrabberCB g_cb = { &g_cbv };

static IPin *find_pin(IBaseFilter *f, PIN_DIRECTION want, int n)
{
    IEnumPins *e; IPin *p; PIN_DIRECTION d;
    if (FAILED(IBaseFilter_EnumPins(f, &e))) return NULL;
    while (IEnumPins_Next(e, 1, &p, NULL) == S_OK) {
        if (SUCCEEDED(IPin_QueryDirection(p, &d)) && d == want && !n--) { IEnumPins_Release(e); return p; }
        IPin_Release(p);
    }
    IEnumPins_Release(e); return NULL;
}
static void film_close(void)
{
    if (F.e) IMediaEventEx_SetNotifyWindow(F.e, 0, 0, 0);
    if (F.c) IMediaControl_Stop(F.c);
    if (F.sg) { ISampleGrabber_SetCallback(F.sg, NULL, 1); ISampleGrabber_Release(F.sg); }
    if (F.s) IMediaSeeking_Release(F.s);
    if (F.e) IMediaEventEx_Release(F.e);
    if (F.c) IMediaControl_Release(F.c);
    if (F.g) IGraphBuilder_Release(F.g);
    memset(&F, 0, sizeof F);
    EnterCriticalSection(&g_cs); g_film_on = g_film_got = 0; free(g_film); g_film = NULL; LeaveCriticalSection(&g_cs);
    mark(NULL);
}
/* depending on how Windows reads the file, the sound comes straight from it or from a splitter
   behind it: play every track that is still loose */
static void film_other_tracks(IBaseFilter *skip)
{
    IBaseFilter *f[32], *x; IEnumFilters *e; IPin *p, *q; int n = 0, i, k; HRESULT h;
    if (FAILED(IGraphBuilder_EnumFilters(F.g, &e))) return;
    while (n < 32 && IEnumFilters_Next(e, 1, &x, NULL) == S_OK) f[n++] = x;
    IEnumFilters_Release(e);
    for (i = 0; i < n; i++) {
        for (k = 0; f[i] != skip && (p = find_pin(f[i], PINDIR_OUTPUT, k)) != NULL; k++) {
            if (SUCCEEDED(IPin_ConnectedTo(p, &q))) IPin_Release(q);
            else { h = IGraphBuilder_Render(F.g, p); logmsg("film: other track %s (%08lx)", SUCCEEDED(h) ? "connected" : "not played", h); }
            IPin_Release(p);
        }
        IBaseFilter_Release(f[i]);
    }
}
static int film_open(const char *name)
{
    IBaseFilter *src = NULL, *gf = NULL, *nr = NULL; IPin *p, *q; AM_MEDIA_TYPE mt; WCHAR w[MAX_PATH]; HRESULT h; int n, video = 0; const char *step;
    film_close(); CoInitialize(NULL); ft_reset(); g_film_en = 0;
#define TRY(what, x) step = what; h = (x); if (FAILED(h)) goto fail
    TRY("graph", CoCreateInstance(&CLSID_FilterGraph, NULL, CLSCTX_INPROC_SERVER, &IID_IGraphBuilder, (void **)&F.g));
    TRY("grabber", CoCreateInstance(&my_SampleGrabber, NULL, CLSCTX_INPROC_SERVER, &IID_IBaseFilter, (void **)&gf));
    TRY("null renderer", CoCreateInstance(&my_NullRenderer, NULL, CLSCTX_INPROC_SERVER, &IID_IBaseFilter, (void **)&nr));
    TRY("grabber interface", IBaseFilter_QueryInterface(gf, &IID_ISampleGrabber, (void **)&F.sg));
    memset(&mt, 0, sizeof mt); mt.majortype = MEDIATYPE_Video; mt.subtype = MEDIASUBTYPE_RGB32; mt.formattype = FORMAT_VideoInfo;
    TRY("format", ISampleGrabber_SetMediaType(F.sg, &mt));
    TRY("add grabber", IGraphBuilder_AddFilter(F.g, gf, L"pictures"));
    MultiByteToWideChar(CP_ACP, 0, name, -1, w, MAX_PATH);
    TRY("file", IGraphBuilder_AddSourceFilter(F.g, w, L"film", &src));
    for (n = 0; (p = find_pin(src, PINDIR_OUTPUT, n)) != NULL; n++) {
        IPin *in = video ? NULL : find_pin(gf, PINDIR_INPUT, 0);
        if (in && SUCCEEDED(IGraphBuilder_Connect(F.g, p, in))) video = 1;
        if (in) IPin_Release(in);
        IPin_Release(p);
    }
    TRY("picture track", video ? S_OK : E_FAIL);
    film_other_tracks(gf);
    /* only now: this end point takes anything, and the sound track would have grabbed it */
    TRY("add null renderer", IGraphBuilder_AddFilter(F.g, nr, L"end"));
    p = find_pin(gf, PINDIR_OUTPUT, 0); q = find_pin(nr, PINDIR_INPUT, 0);
    h = p && q ? IGraphBuilder_ConnectDirect(F.g, p, q, NULL) : E_FAIL;
    if (FAILED(h) && p && q) h = IGraphBuilder_Connect(F.g, p, q);
    if (FAILED(h) && p) {                       /* second route: an ordinary video window that is never shown */
        IVideoWindow *vw;
        logmsg("film: end point refused (%08lx), using a hidden window", h);
        IGraphBuilder_RemoveFilter(F.g, nr); h = IGraphBuilder_Render(F.g, p);
        if (SUCCEEDED(h) && SUCCEEDED(IGraphBuilder_QueryInterface(F.g, &IID_IVideoWindow, (void **)&vw))) {
            IVideoWindow_put_AutoShow(vw, OAFALSE); IVideoWindow_put_Visible(vw, OAFALSE); IVideoWindow_Release(vw); }
    }
    if (p) IPin_Release(p); if (q) IPin_Release(q);
    TRY("end", h);
    TRY("picture size", ISampleGrabber_GetConnectedMediaType(F.sg, &mt));
    {
        BITMAPINFOHEADER *b = &((VIDEOINFOHEADER *)mt.pbFormat)->bmiHeader; int fw = b->biWidth, fh = b->biHeight;
        F.up = fh > 0; if (fh < 0) fh = -fh; CoTaskMemFree(mt.pbFormat);
        TRY("picture size", fw > 0 && fw <= 4096 && fh > 0 && fh <= 4096 ? S_OK : E_FAIL);
        EnterCriticalSection(&g_cs); g_fw = fw; g_fh = fh; g_film = malloc(fw * fh * 4); g_film_got = 0;
        { const char *b = strrchr(name, '\\'); b = b ? b + 1 : name;
#ifdef EDTEST
          b = "San4_ed.wmv";
#endif
          g_film_en = g_fw != FT_W || g_fh != FT_H ? 0 : !lstrcmpiA(b, "San4_op.wmv") ? 1 : !lstrcmpiA(b, "San4_ed.wmv") ? 2 : 0; } LeaveCriticalSection(&g_cs);
    }
    ISampleGrabber_SetOneShot(F.sg, FALSE); ISampleGrabber_SetBufferSamples(F.sg, FALSE);
    TRY("callback", ISampleGrabber_SetCallback(F.sg, &g_cb, 1));
    TRY("control", IGraphBuilder_QueryInterface(F.g, &IID_IMediaControl, (void **)&F.c));
    TRY("events", IGraphBuilder_QueryInterface(F.g, &IID_IMediaEventEx, (void **)&F.e));
    TRY("seeking", IGraphBuilder_QueryInterface(F.g, &IID_IMediaSeeking, (void **)&F.s));
    TRY("notification", IMediaEventEx_SetNotifyWindow(F.e, (OAHWND)g_wnd, WM_FILM, 0));
    IBaseFilter_Release(src); IBaseFilter_Release(gf); IBaseFilter_Release(nr);
    EnterCriticalSection(&g_cs); g_film_on = 1; g_clear = 1; LeaveCriticalSection(&g_cs); SetEvent(g_ev);
    logmsg("film: %s, %dx%d", name, g_fw, g_fh);
    return 1;
fail:
    logmsg("film: could not play %s here (%s, %08lx), leaving it to the game", name, step, h);
    if (src) IBaseFilter_Release(src); if (gf) IBaseFilter_Release(gf); if (nr) IBaseFilter_Release(nr);
    film_close(); return 0;
}
static void film_done(void)
{
    if (F.playing) { F.playing = 0; PostMessageA(g_wnd, MM_NOTIFY, 1, FILM_DEV); }
}
static void film_events(void)
{
    LONG c; LONG_PTR a, b;
    while (F.e && IMediaEventEx_GetEvent(F.e, &c, &a, &b, 0) == S_OK) {
        IMediaEventEx_FreeEventParams(F.e, c, a, b);
        if (c == EC_COMPLETE || c == EC_USERABORT || c == EC_ERRORABORT) { logmsg("film: finished (%ld)", c); film_done(); }
    }
}
#include "sound.h"
#include "raw.h"
static DWORD WINAPI h_mciSendCommandA(UINT dev, UINT msg, DWORD fl, DWORD_PTR pp)
{
    DWORD *p = (DWORD *)pp, res; LONGLONG zero = 0;      /* p[0] is always the callback */
    if (msg == 0x803 /* MCI_OPEN: callback, id, type, element */ && !(fl & 0x1800)) {
        if (fl & 0x200) {                       /* the game opens a film by its file name alone */
            const char *e = p[3] ? strrchr((char *)p[3], '.') : NULL;
            if (e && !lstrcmpiA(e, ".wmv") && film_open((char *)p[3])) { p[1] = FILM_DEV; return 0; }
        } else if ((fl & 0x2000) && p[2] && !lstrcmpiA((char *)p[2], "mpegvideo")) return 0;   /* "can you play films?" */
    }
    if (dev == FILM_DEV && F.g) switch (msg) {
        case 0x804: film_close(); return 0;                                                    /* close */
        case 0x806: { HRESULT h = IMediaControl_Run(F.c); F.playing = 1; if (FAILED(h)) { logmsg("film: cannot run %08lx", h); film_done(); } return 0; }
        case 0x807: IMediaSeeking_SetPositions(F.s, &zero, AM_SEEKING_AbsolutePositioning, NULL, AM_SEEKING_NoPositioning); return 0;
        case 0x808: IMediaControl_Stop(F.c); film_done(); return 0;                            /* stop */
        case 0x809: IMediaControl_Pause(F.c); return 0;
        case 0x855: IMediaControl_Run(F.c); return 0;                                          /* resume */
        case 0x814: p[1] = p[2] == 0x4001 ? (DWORD)g_wnd : p[2] == 4 ? 526 /* playing */ : 0; return 0;
        case 0x843: p[1] = p[2] = 0; p[3] = 640; p[4] = 480; return 0;
        default: return 0;
    }
    if (music_command(dev, msg, fl, p, &res)) return res;
    return mciSendCommandA(dev, msg, fl, pp);
}

/* ------------------------------------------------------------------ DirectDraw objects */
static HRESULT WINAPI qi(void *t, REFIID r, void **o) { *o = NULL; return E_NOINTERFACE; }
static ULONG WINAPI addref(void *t) { return InterlockedIncrement(&((Obj *)t)->ref); }
static HRESULT WINAPI unsup0(void *t) { return DDERR_UNSUPPORTED; }
static HRESULT WINAPI unsup1(void *t, void *a) { return DDERR_UNSUPPORTED; }
static HRESULT WINAPI unsup2(void *t, void *a, void *b) { return DDERR_UNSUPPORTED; }
static HRESULT WINAPI unsup3(void *t, void *a, void *b, void *c) { return DDERR_UNSUPPORTED; }
static HRESULT WINAPI unsup4(void *t, void *a, void *b, void *c, void *d) { return DDERR_UNSUPPORTED; }
static HRESULT WINAPI unsup5(void *t, void *a, void *b, void *c, void *d, void *e) { return DDERR_UNSUPPORTED; }
static HRESULT WINAPI ok0(void *t) { return DD_OK; }
static HRESULT WINAPI ok1(void *t, void *a) { return DD_OK; }

static ULONG WINAPI s_release(IDirectDrawSurface *t)
{
    Surf *s = (Surf *)t; LONG r = InterlockedDecrement(&s->ref);
    if (!r) {
        if (s->primary) { EnterCriticalSection(&g_cs); if (g_scr == s->px) g_scr = NULL; LeaveCriticalSection(&g_cs); }
        if (s->dc) { SelectObject(s->dc, s->old); DeleteObject(s->bmp); DeleteDC(s->dc); }
        free(s);
    }
    return r;
}
#define I(a) (*(int *)(a))
#define BACK (*(Surf **)0x579a60)
#define WINS (*(Surf **)0x579a64)
#define MAPS (*(Surf **)0x576ec4)
static int g_zoom_ok, g_was_two, g_uisent;
static int two(void)                         /* the map (or one of its animations) is behind the windows */
{ DWORD c = *(DWORD *)0x579a98; return g_zoom_ok && MAPS && (c == 0x4235bc || c == 0x423560 || c == 0x41f8ba || c == 0x49aeb2); }
/* The game draws nothing when the part that changed lies outside its screen (0x577e98).  That is the size of the windows' picture;
 * the map behind them is larger, so what moved further right or below stood still: the dragons between Jianye and Xiapi. */
static BOOL WINAPI clip_dirty(RECT *o, const RECT *a, const RECT *b)
{
    RECT f = *b; if (two()) { f.right = max(f.right, I(0x533f80)); f.bottom = max(f.bottom, I(0x537eb8)); }
    return IntersectRect(o, a, &f);
}
static void changed_part(const uint8_t *o, const uint8_t *p, int w, int y, RECT *q)
{
    int x; if (q->top < 0) { q->top = y; q->left = w; q->right = 0; } q->bottom = y + 1;
    for (x = 0; x < q->left && o[x] == p[x]; x++) ; if (x < q->left) q->left = x;
    for (x = w; x > q->right && o[x - 1] == p[x - 1]; x--) ; if (x > q->right) q->right = x;
}
static void take_windows(void)               /* a copy of the picture with the windows; only what changed is drawn again */
{
    Surf *s = WINS; int x, y, w = I(0x57828c), h = I(0x577e84), all; uint8_t k = (uint8_t)s->key; RECT q = { 0, -1, 0, 0 };
    if (w > SCR_W) w = SCR_W; if (h > SCR_H) h = SCR_H;
    EnterCriticalSection(&g_cs);
    if (!g_ui) g_ui = calloc(SCR_W, SCR_H);
    all = w != g_uw || h != g_uh || k != g_key || !g_uion || !g_two; g_uw = w; g_uh = h; g_key = k; g_uion = 1;
    for (y = 0; y < h; y++) {
        const uint8_t *p = s->px + y * s->pitch; uint8_t *o = g_ui + y * SCR_W;
        if (!all) { if (!memcmp(o, p, w)) continue; changed_part(o, p, w, y, &q); }
        memcpy(o, p, w); for (x = 0; x < w && o[x] == k; x++) ; g_ux0[y] = x; for (x = w; x > g_ux0[y] && o[x - 1] == k; x--) ; g_ux1[y] = x;
    }
    if (all) SetRect(&q, 0, 0, SCR_W, SCR_H);
    if (q.top >= 0) { UnionRect(&g_udirty, &g_udirty, &q); SetEvent(g_ev); }
    LeaveCriticalSection(&g_cs);
}
static void take_map(Surf *d, Surf *s)
{
    int w = I(0x533f80), h = I(0x537eb8), y, all; RECT q = { 0, -1, 0, 0 };
    if (w > d->w) w = d->w; if (h > d->h) h = d->h;
    EnterCriticalSection(&g_cs);
    all = !g_two || g_sw != w || g_sh != h; if (!g_uisent && g_uion) { g_uion = 0; SetRect(&g_udirty, 0, 0, SCR_W, SCR_H); } g_uisent = 0;
    for (y = 0; y < h; y++) {
        const uint8_t *p = s->px + y * s->pitch; uint8_t *o = d->px + y * d->pitch;
        if (!all) { if (!memcmp(o, p, w)) continue; changed_part(o, p, w, y, &q); }
        memcpy(o, p, w);
    }
    g_sw = w; g_sh = h; g_two = 1;
    LeaveCriticalSection(&g_cs);
    if (all) mark(NULL); else if (q.top >= 0) mark(&q); else SetEvent(g_ev);
}
/* ---- battles: the battlefield (640 x 400 and its frame) at a scale of its own, F8; the windows keep their usual size.
 * The game goes on with its own positions; only here a window gets another place on the display. */
#define BOX_W 648
#define BOX_H 408
#define BOX_X (I(0x532738) - 4)
#define BOX_Y (I(0x53273c) - 4)
typedef struct { int o, x, y, w, h; uint8_t *px; } Under; static Under g_un[24]; static int g_unn;
typedef struct { int o, x, y, w, h, ux, uy; } Win;      /* object, the game's place, the place on the display in window pixels */
static Win g_bw[16], g_put[16]; static int g_bwn, g_putn, g_bset, g_hide;
static int battle(void) { return g_zoom_ok && MAPS && *(DWORD *)0x579a98 == 0x41fa10; }
static int box_steps(int *k)                 /* the scales to choose from, in percent */
{
    RECT c; int fit, i, n = 0; GetClientRect(g_wnd, &c); fit = min(c.right * 100 / BOX_W, c.bottom * 100 / BOX_H); if (fit < 20) fit = 20;
    if (g_mode == 1 && fit >= 100) { for (i = 100; i <= fit; i += 100) if (i * 2 > fit) k[n++] = i; return n; }
    for (i = 100; i <= fit && n < 30; i += 50) if (i * 2 >= fit) k[n++] = i;
    if (!n || fit - k[n - 1] >= 10) k[n++] = fit;
    return n;
}
static int box_scale(void)                   /* set by the player, or as large as leaves room for a row of windows below */
{
    int k[32], n = box_steps(k), i, b = 0; RECT c; GetClientRect(g_wnd, &c);
    for (i = 1; i < n; i++) if (g_bset ? abs(k[i] - g_bset) < abs(k[b] - g_bset) : c.bottom - BOX_H * k[i] / 100 >= 64 * g_us / 100) b = i;
    return k[b];
}
static int duel_scale(void) { int k[32], n = box_steps(k), i, b = n - 1; if (g_dset) for (i = b = 0; i < n; i++) if (abs(k[i] - g_dset) < abs(k[b] - g_dset)) b = i; return k[b]; }
/* talks with an envoy: the scale chosen for duels, as far as the picture (640 x 480, duels have 400) fits.  g_talks: 1 on, 2 a window larger than the picture is open */
static int talk_scale(void)
{
    RECT c; int k = duel_scale(), m; GetClientRect(g_wnd, &c); m = min(c.right * 100 / 648, c.bottom * 100 / 488); if (g_mode == 1 && m > 100) m -= m % 100; return min(k, m);
}
static void talk_check(void)
{
    int o, n = 0, w, h, x, y, k, l, t; RECT c; if (!g_talks) return; g_talks = 1; if (!GetClientRect(g_wnd, &c) || c.bottom < 1) return;
    k = talk_scale(); l = (g_sw - c.right * 100 / k) / 2; t = (g_sh - c.bottom * 100 / k) / 2;
    for (o = I(0x57fa54); o && n++ < 32; o = I(o + 0x26)) {
        x = I(o + 0x32) + I(o + 8); y = I(o + 0x36) + I(o + 12); w = I(o + 16); h = I(o + 20); if (w < 1 || h < 1 || x < 0 || y < 0 || w >= g_sw || h >= g_sh) continue;
        if (x < l || y < t || x + w > g_sw - l || y + h > g_sh - t) g_talks = 2;
    }
}
static void box_part(RECT *p)
{
    RECT c; int k = box_scale(), w, h; GetClientRect(g_wnd, &c); h = MulDiv(c.bottom, 100, k); w = MulDiv(h, c.right, c.bottom);
    p->left = -((w - BOX_W) / 2); p->top = (h - BOX_H) / 2;
    { int below = 62 * g_us / k; if (h - BOX_H - p->top < below) p->top = max(h - BOX_H - below, 0); if (h - BOX_H < below / 2) p->top = (h - BOX_H) / 2; p->top = -p->top; }      /* in the middle, or higher when the windows need the room */ p->right = p->left + w; p->bottom = p->top + h;
}
static int along(int g, int w, int b, int bw, double d0, double d1, double u)     /* one side of a window: the same place beside, below or in the box */
{
    double f;
    if (g >= b + bw) return (int)(d1 / u) + g - b - bw;
    if (g + w <= b) return (int)(d0 / u) - (b - g);
    f = bw > w ? (double)(g - b) / (bw - w) : .5; if (f < 0) f = 0; if (f > 1) f = 1;
    return (int)((d0 + f * (d1 - d0 - w * u)) / u);
}
#define SEEN_WIN(o) (*(BYTE *)((o) + 0x21) & 2)
static Win *battle_window(int o) { int i; for (i = 0; i < g_bwn; i++) if (g_bw[i].o == o) return &g_bw[i]; return NULL; }
static void battle_windows(void)
{
    RECT c, p; int o, i, j, uw, uh; double k, u = g_us / 100., x0, x1, y0, y1; Win *w;
    GetClientRect(g_wnd, &c); box_part(&p); k = (double)c.right / (p.right - p.left); uw = (int)(c.right / u); uh = (int)(c.bottom / u);
    x0 = -p.left * k; x1 = x0 + BOX_W * k; y0 = -p.top * k; y1 = y0 + BOX_H * k; g_bwn = 0;
    for (o = I(0x57fa54); o && g_bwn < 16; o = I(o + 0x26)) {
        w = &g_bw[g_bwn]; w->o = o; w->x = I(o + 0x32) + I(o + 8); w->y = I(o + 0x36) + I(o + 12); w->w = I(o + 16); w->h = I(o + 20);
        if (w->w < 1 || w->h < 1 || w->x < 0 || w->y < 0 || w->x + w->w > I(0x57828c) || w->y + w->h > I(0x577e84) || (w->w == I(0x57828c) && w->h == I(0x577e84))) continue;
        w->ux = along(w->x, w->w, BOX_X, BOX_W, x0, x1, u); w->uy = along(w->y, w->h, BOX_Y, BOX_H, y0, y1, u);
        for (j = 0; j < g_putn; j++) if (g_put[j].o == o) { w->ux = g_put[j].ux; w->uy = g_put[j].uy; }
        if (w->ux > uw - w->w) w->ux = uw - w->w; if (w->uy > uh - w->h) w->uy = uh - w->h; if (w->ux < 0) w->ux = 0; if (w->uy < 0) w->uy = 0;
        g_bwn++;
    }
    for (i = g_bwn - 2; i >= 0; i--) {       /* a window that lies on another one (a list or a number on the army window) keeps its place on it */
        Win *a = &g_bw[i]; int best = a->w * a->h * 2 / 5, n; for (n = 0; n < g_putn && g_put[n].o != a->o; n++) ; if (n < g_putn) continue;
        for (n = -1, j = i + 1; j < g_bwn; j++) {
            Win *b = &g_bw[j]; int ow = min(a->x + a->w, b->x + b->w) - max(a->x, b->x), oh = min(a->y + a->h, b->y + b->h) - max(a->y, b->y);
            if (ow > 0 && oh > 0 && ow * oh > best) { best = ow * oh; n = j; }
        }
        if (n >= 0) { a->ux = max(0, min(uw - a->w, g_bw[n].ux + a->x - g_bw[n].x)); a->uy = max(0, min(uh - a->h, g_bw[n].uy + a->y - g_bw[n].y)); }
    }
    for (i = 0; i < g_bwn; i++) if (g_bw[i].o == 0x57ad10 || g_bw[i].o == 0x57ae90) for (j = i + 1; j < g_bwn; j++) {      /* a message that would lie under the row of buttons goes beside it */
        Win *a = &g_bw[i], *b = &g_bw[j]; int n; for (n = 0; n < g_putn && g_put[n].o != b->o; n++) ;
        if (n < g_putn || a->uy * u < y1 - 40 * u || b->h > 90 || b->ux >= a->ux + a->w || a->ux >= b->ux + b->w || b->uy >= a->uy + a->h || a->uy >= b->uy + b->h) continue;
        if (a->ux - b->w - 4 >= 0) b->ux = a->ux - b->w - 4; else if (a->ux + a->w + 4 + b->w <= uw) b->ux = a->ux + a->w + 4;
    }
    for (i = j = 0; i < g_putn; i++) if (g_put[i].o == 0x57ad10 || g_put[i].o == 0x57ae90 || battle_window(g_put[i].o)) g_put[j++] = g_put[i];     /* the two that are always there stay where they were put */
    g_putn = j;
    for (i = j = 0; i < g_unn; i++) if (battle_window(g_un[i].o) || SEEN_WIN(g_un[i].o)) g_un[j++] = g_un[i]; else free(g_un[i].px);
    g_unn = j;
}
/* what lies behind a window: the game keeps that in its own format, so a copy is taken when the window opens (0x413d45) */
static uint8_t g_ground[BOX_W * BOX_H];     /* g_ground: the battlefield with the weather, without units */
static void (__attribute__((thiscall)) *open_window_old)(int);
static void __attribute__((thiscall)) open_window(int o)
{
    Under *n; Surf *s = WINS; int x, y, w, h, i;
    if (battle() && !(*(BYTE *)(o + 0x21) & 2)) {
        x = I(o + 0x32) + I(o + 8); y = I(o + 0x36) + I(o + 12); w = I(o + 16); h = I(o + 20);
        if (x >= 0 && y >= 0 && w > 0 && h > 0 && x + w <= s->w && y + h <= s->h) {
            for (i = 0; i < g_unn && g_un[i].o != o; i++) ; if (i == 24) i = 23; if (i < g_unn) free(g_un[i].px); else g_unn = i + 1;
            n = &g_un[i]; n->o = o; n->x = x; n->y = y; n->w = w; n->h = h; n->px = malloc(w * h); GdiFlush(); for (i = 0; i < h; i++) memcpy(n->px + i * w, s->px + (y + i) * s->pitch + x, w);
        }
    }
    open_window_old(o);
}
static Under *under(int o) { int i; for (i = 0; i < g_unn; i++) if (g_un[i].o == o) return &g_un[i]; return NULL; }
static void take_ground(const RECT *r)       /* just before the windows and units are laid over it */
{
    RECT b, q; Surf *s = BACK; int y; SetRect(&b, BOX_X, BOX_Y, BOX_X + BOX_W, BOX_Y + BOX_H);
    if (b.left < 0 || b.top < 0 || b.right > s->w || b.bottom > s->h || !IntersectRect(&q, &b, r)) return;
    for (y = q.top; y < q.bottom; y++) memcpy(g_ground + (y - b.top) * BOX_W + q.left - b.left, s->px + y * s->pitch + q.left, q.right - q.left);
}
static void take_battle(Surf *d, Surf *s)
{
    static uint8_t *tmp; int x, y, i, all = g_two != 2, bx = BOX_X, by = BOX_Y, uw, uh; RECT q = { 0, -1, 0, 0 }, uq = { 0, -1, 0, 0 }, c; const uint8_t clear = (uint8_t)WINS->key, key = clear;      /* not 0x10: the buttons have that black */
    if (bx < 0 || by < 0 || bx + BOX_W > s->w || by + BOX_H > s->h) return;
    battle_windows(); GetClientRect(g_wnd, &c); uw = min(c.right * 100 / g_us + 1, SCR_W); uh = min(c.bottom * 100 / g_us + 1, SCR_H);
    if (!tmp) tmp = malloc(SCR_W * SCR_H);
    memset(tmp, key, uh * SCR_W);
    for (i = g_bwn - 1; i >= 0; i--) if (g_bw[i].o != g_hide) for (y = 0; y < g_bw[i].h && g_bw[i].uy + y < uh; y++) {
        int n = min(g_bw[i].w, uw - g_bw[i].ux); if (n > 0) memcpy(tmp + (g_bw[i].uy + y) * SCR_W + g_bw[i].ux, s->px + (g_bw[i].y + y) * s->pitch + g_bw[i].x, n);
    }
    EnterCriticalSection(&g_cs);
    if (!g_ui) g_ui = calloc(SCR_W, SCR_H);
    if (all) for (y = 0; y < TH; y++) for (x = 0; x < TW; x++) g_btile[y][x] = s->px[(y + by) % TH * s->pitch + (x + bx) % TW];
    for (y = 0; y < BOX_H; y++) {            /* the battlefield, without the windows that lie on it in the game's picture */
        const uint8_t *p = WINS->px + (by + y) * WINS->pitch + bx, *ground = g_ground + y * BOX_W; uint8_t *o = d->px + y * d->pitch, line[BOX_W];
        memcpy(line, p, BOX_W);
        for (i = 0; i < g_bwn; i++) {        /* from the top one down */
            Under *n = under(g_bw[i].o); int v, a, e; if (!n || (v = by + y - n->y) < 0 || v >= n->h) continue;
            a = max(n->x - bx, 0); e = min(n->x + n->w - bx, BOX_W); if (a < e) memcpy(line + a, n->px + v * n->w + bx + a - n->x, e - a);
        }
        for (x = 0; x < BOX_W; x++) if (line[x] == clear) line[x] = ground[x];
        if (!all) for (i = 0; i < g_bwn; i++) if (!under(g_bw[i].o) && by + y >= g_bw[i].y && by + y < g_bw[i].y + g_bw[i].h) {
            int a = max(g_bw[i].x - bx, 0), e = min(g_bw[i].x + g_bw[i].w - bx, BOX_W); if (a < e) memcpy(line + a, o + a, e - a); }
        if (!all) { if (!memcmp(o, line, BOX_W)) continue; changed_part(o, line, BOX_W, y, &q); }
        memcpy(o, line, BOX_W);
    }
    for (y = 0; y < uh; y++) {
        const uint8_t *p = tmp + y * SCR_W; uint8_t *o = g_ui + y * SCR_W;
        if (!all) { if (!memcmp(o, p, uw)) continue; changed_part(o, p, uw, y, &uq); }
        memcpy(o, p, uw); for (x = 0; x < uw && o[x] == key; x++) ; g_ux0[y] = x; for (x = uw; x > g_ux0[y] && o[x - 1] == key; x--) ; g_ux1[y] = x;
    }
    g_uw = uw; g_uh = uh; g_key = key; g_uion = 1; g_sw = BOX_W; g_sh = BOX_H; g_two = 2;
    if (uq.top >= 0) UnionRect(&g_udirty, &g_udirty, &uq);
    LeaveCriticalSection(&g_cs);
    if (all) { mark(NULL); } else if (q.top >= 0) mark(&q); else SetEvent(g_ev);
}
static void battle_again(int all) { if (g_two == 2 && battle()) { take_battle(*(Surf **)0x579a5c, BACK); if (all) mark(NULL); } }
static int battle_point(POINT *p)            /* from the display to the game's own picture */
{
    RECT c, r; int i, x, y; double k;
    for (i = 0; i < g_bwn; i++) { x = p->x * 100 / g_us - g_bw[i].ux; y = p->y * 100 / g_us - g_bw[i].uy; if (x >= 0 && y >= 0 && x < g_bw[i].w && y < g_bw[i].h) { p->x = g_bw[i].x + x; p->y = g_bw[i].y + y; return 1; } }
    GetClientRect(g_wnd, &c); box_part(&r); k = (double)c.right / (r.right - r.left); x = (int)floor(p->x / k) + r.left; y = (int)floor(p->y / k) + r.top;
    if (x >= 0 && y >= 0 && x < BOX_W && y < BOX_H) {
        x += BOX_X; y += BOX_Y; for (i = 0; i < g_bwn; i++) if (x >= g_bw[i].x && y >= g_bw[i].y && x < g_bw[i].x + g_bw[i].w && y < g_bw[i].y + g_bw[i].h) break;
        if (i == g_bwn) { p->x = x; p->y = y; return 1; }
    }
    p->x = BOX_X + 1; p->y = BOX_Y + 1; return 0;      /* on the frame: nothing there */
}
/* the zoom into the city before a battle (0x41f720): 16 steps from the whole view to the 48 x 48 pixels of the city, the only
 * picture the game stretches. It keeps its shape here, and every step stays long enough to be seen on a fast computer. */
static void zoom_in(Surf *d, Surf *s, RECT q)
{
    static DWORD last; static int col[SCR_W]; int W = min(I(0x533f80), d->w), H = min(I(0x537eb8), d->h), w = q.right - q.left, h = q.bottom - q.top, x, y; DWORD t = timeGetTime();
    if (W < 1 || H < 1 || w < 1 || h < 1) return;
    if (w * H < h * W) { int n = MulDiv(h, W, H); q.left -= (n - w) / 2; w = n; } else { int n = MulDiv(w, H, W); q.top -= (n - h) / 2; h = n; }
    if (w > s->w) w = s->w; if (h > s->h) h = s->h;
    if (q.left > W - w) q.left = W - w; if (q.top > H - h) q.top = H - h; if (q.left < 0) q.left = 0; if (q.top < 0) q.top = 0;
    if (t - last < 30) Sleep(30 - (t - last)); last = timeGetTime();
    for (x = 0; x < W && x < SCR_W; x++) col[x] = q.left + x * w / W;
    for (y = 0; y < H; y++) { uint8_t *o = d->px + y * d->pitch; const uint8_t *p = s->px + (q.top + y * h / H) * s->pitch; for (x = 0; x < W && x < SCR_W; x++) o[x] = p[col[x]]; }
}
static HRESULT WINAPI s_blt(IDirectDrawSurface *t, LPRECT dr, IDirectDrawSurface *st, LPRECT sr, DWORD fl, LPDDBLTFX fx)
{
    Surf *d = (Surf *)t, *s = (Surf *)st; RECT D, S; int x, y, w, h, off;
    GdiFlush(); talk_check();
    if (s) { if (sr) S = *sr; else SetRect(&S, 0, 0, s->w, s->h); }
    /* The primary mirrors the back buffer, so the picture position is the source position:
       the game's own destination includes its window's place on the desktop. */
    if (d->primary && s) D = S; else if (d->primary || !dr) SetRect(&D, 0, 0, d->w, d->h); else D = *dr;
    if (!s) {
        if (fl & DDBLT_COLORFILL) {
            RECT f; SetRect(&f, 0, 0, d->w, d->h);
            if (IntersectRect(&D, &D, &f)) {
                if (d->primary) EnterCriticalSection(&g_cs);
                for (y = D.top; y < D.bottom; y++) memset(d->px + y * d->pitch + D.left, (uint8_t)fx->dwFillColor, D.right - D.left);
                if (d->primary) { LeaveCriticalSection(&g_cs); mark(&D); }
            }
            return DD_OK;
        }
        return DDERR_UNSUPPORTED;
    }
    if (d == BACK && s == MAPS && *(DWORD *)0x579a98 == 0x4235bc && g_zoom_ok) {   /* the whole map when it changed; a change of the windows does not touch it */
        if (!g_was_two || !IsRectEmpty((RECT *)0x537ea8)) { SetRect(&S, 0, 0, I(0x533f80), I(0x537eb8)); D = S; }
        else if (D.right - D.left != 16 || D.bottom - D.top != 16) return DD_OK;
    }
    if (d == BACK && s == WINS) {
        if (two()) { g_was_two = 1; g_uisent = 1; take_windows(); return DD_OK; }
        if (g_was_two) { SetRect(&S, 0, 0, I(0x57828c), I(0x577e84)); D = S; }
        if (battle()) take_ground(&S);
    }
    if (d->primary && s == BACK) {
        if (battle()) { g_was_two = 0; take_battle(d, s); return DD_OK; }
        if (two()) { g_was_two = 1; take_map(d, s); return DD_OK; }
        if (g_was_two || g_two) { g_was_two = 0; SetRect(&S, 0, 0, I(0x57828c), I(0x577e84)); D = S; EnterCriticalSection(&g_cs); g_two = 0; g_sw = S.right; g_sh = S.bottom; LeaveCriticalSection(&g_cs); mark(NULL); }
    }
    if ((g_sx | g_sy) && !d->primary) {
        if (s == *(Surf **)0x576ec4) OffsetRect(&S, g_sx, g_sy);                                             /* the map */
        else if (s == *(Surf **)0x576f2c && d == *(Surf **)0x579a60) OffsetRect(&D, -g_sx, -g_sy);           /* the waving flags on it */
    }
    if (d == BACK && s && *(DWORD *)0x579a98 == 0x41f8ba) { zoom_in(d, s, S); return DD_OK; }
    /* clip (all other blits are 1:1) */
    w = S.right - S.left; h = S.bottom - S.top;
    if (D.right - D.left < w) w = D.right - D.left; if (D.bottom - D.top < h) h = D.bottom - D.top;
    if ((off = -min(S.left, D.left)) > 0) { S.left += off; D.left += off; w -= off; }
    if ((off = -min(S.top, D.top)) > 0) { S.top += off; D.top += off; h -= off; }
    if (w > s->w - S.left) w = s->w - S.left; if (w > d->w - D.left) w = d->w - D.left;
    if (h > s->h - S.top) h = s->h - S.top; if (h > d->h - D.top) h = d->h - D.top;
    if (w <= 0 || h <= 0) return DD_OK;
    if (d->primary) EnterCriticalSection(&g_cs);
    for (y = 0; y < h; y++) {
        uint8_t *o = d->px + (D.top + y) * d->pitch + D.left; const uint8_t *p = s->px + (S.top + y) * s->pitch + S.left;
        if (fl & DDBLT_KEYSRC && s->haskey) { uint8_t k = (uint8_t)s->key; for (x = 0; x < w; x++) if (p[x] != k) o[x] = p[x]; }
        else memmove(o, p, w);
    }
    if (d->primary) { LeaveCriticalSection(&g_cs); SetRect(&D, D.left, D.top, D.left + w, D.top + h); mark(&D); }
    return DD_OK;
}
static HRESULT WINAPI s_bltfast(IDirectDrawSurface *t, DWORD x, DWORD y, IDirectDrawSurface *st, LPRECT sr, DWORD tr)
{
    RECT S, D; if (sr) S = *sr; else SetRect(&S, 0, 0, ((Surf *)st)->w, ((Surf *)st)->h);
    SetRect(&D, x, y, x + S.right - S.left, y + S.bottom - S.top);
    return s_blt(t, &D, st, &S, tr & DDBLTFAST_SRCCOLORKEY ? DDBLT_KEYSRC : 0, NULL);
}
static void fill_desc(Surf *s, LPDDSURFACEDESC d)
{
    DWORD z = d->dwSize; if (z < 0x6c || z > sizeof *d) z = 0x6c;
    memset(d, 0, z); d->dwSize = z;
    d->dwFlags = DDSD_CAPS | DDSD_WIDTH | DDSD_HEIGHT | DDSD_PITCH | DDSD_PIXELFORMAT | DDSD_LPSURFACE;
    d->dwWidth = s->w; d->dwHeight = s->h; d->lPitch = s->pitch; d->lpSurface = s->px;
    d->ddpfPixelFormat.dwSize = sizeof(DDPIXELFORMAT); d->ddpfPixelFormat.dwFlags = DDPF_PALETTEINDEXED8 | DDPF_RGB;
    d->ddpfPixelFormat.dwRGBBitCount = 8;
    d->ddsCaps.dwCaps = s->primary ? DDSCAPS_PRIMARYSURFACE : DDSCAPS_OFFSCREENPLAIN | DDSCAPS_SYSTEMMEMORY;
}
static HRESULT WINAPI s_lock(IDirectDrawSurface *t, LPRECT r, LPDDSURFACEDESC d, DWORD f, HANDLE e)
{
    Surf *s = (Surf *)t; GdiFlush(); fill_desc(s, d);
    if (r) d->lpSurface = s->px + r->top * s->pitch + r->left;
    return DD_OK;
}
static HRESULT WINAPI s_unlock(IDirectDrawSurface *t, LPVOID p) { if (((Surf *)t)->primary) mark(NULL); return DD_OK; }
static HRESULT WINAPI s_getdc(IDirectDrawSurface *t, HDC *o) { *o = ((Surf *)t)->dc; return DD_OK; }
static HRESULT WINAPI s_reldc(IDirectDrawSurface *t, HDC o) { GdiFlush(); if (((Surf *)t)->primary) mark(NULL); return DD_OK; }
static HRESULT WINAPI s_status(IDirectDrawSurface *t, DWORD f) { return DD_OK; }
static HRESULT WINAPI s_desc(IDirectDrawSurface *t, LPDDSURFACEDESC d) { fill_desc((Surf *)t, d); d->lpSurface = NULL; return DD_OK; }
static HRESULT WINAPI s_setkey(IDirectDrawSurface *t, DWORD f, LPDDCOLORKEY k)
{ Surf *s = (Surf *)t; if (f & DDCKEY_SRCBLT) { s->haskey = k != NULL; if (k) s->key = k->dwColorSpaceLowValue; } return DD_OK; }
static HRESULT WINAPI s_setpal(IDirectDrawSurface *t, IDirectDrawPalette *p)
{
    int i, ch = 0; if (!((Surf *)t)->primary || !p) return DD_OK;
    EnterCriticalSection(&g_cs);
    for (i = 0; i < 256; i++) { PALETTEENTRY *e = &((Pal *)p)->e[i]; uint32_t c = e->peRed << 16 | e->peGreen << 8 | e->peBlue; if (g_pal[i] != c) { g_pal[i] = c; ch = 1; } }
    LeaveCriticalSection(&g_cs); if (ch) mark(NULL);
    return DD_OK;
}
#define V(x) ((void *)(x))
static IDirectDrawSurfaceVtbl g_sv = {
    V(qi), V(addref), s_release, V(unsup1), V(unsup1), s_blt, V(unsup3), s_bltfast, V(unsup2), V(unsup2), V(unsup3),
    V(unsup2), V(unsup2), s_status, V(unsup1), V(unsup1), V(unsup2), s_getdc, s_status, V(unsup2), V(unsup1), V(unsup1),
    s_desc, V(unsup2), V(ok0), s_lock, s_reldc, V(ok0), V(ok1), s_setkey, V(unsup2), s_setpal, s_unlock, V(unsup5), V(unsup1), V(unsup2) };

static ULONG WINAPI p_release(IDirectDrawPalette *t) { LONG r = InterlockedDecrement(&((Pal *)t)->ref); if (!r) free(t); return r; }
static HRESULT WINAPI p_get(IDirectDrawPalette *t, DWORD f, DWORD b, DWORD n, LPPALETTEENTRY e) { if (b + n > 256) return DDERR_INVALIDPARAMS; memcpy(e, ((Pal *)t)->e + b, n * 4); return DD_OK; }
static HRESULT WINAPI p_set(IDirectDrawPalette *t, DWORD f, DWORD b, DWORD n, LPPALETTEENTRY e)
{
    Pal *p = (Pal *)t; DWORD i; int ch = 0; if (b + n > 256) return DDERR_INVALIDPARAMS;
    EnterCriticalSection(&g_cs);
    for (i = 0; i < n; i++) { uint32_t c = e[i].peRed << 16 | e[i].peGreen << 8 | e[i].peBlue; p->e[b + i] = e[i]; if (g_pal[b + i] != c) { g_pal[b + i] = c; ch = 1; } }
    LeaveCriticalSection(&g_cs); if (ch) mark(NULL);
    return DD_OK;
}
static IDirectDrawPaletteVtbl g_pv = { V(qi), V(addref), p_release, V(unsup1), p_get, V(unsup3), p_set };

static ULONG WINAPI o_release(void *t) { LONG r = InterlockedDecrement(&((Obj *)t)->ref); if (!r) free(t); return r; }
static HRESULT WINAPI ok2(void *t, void *a, void *b) { return DD_OK; }
static IDirectDrawClipperVtbl g_cv = { V(qi), V(addref), V(o_release), V(unsup3), V(unsup1), V(unsup2), V(unsup1), V(ok2), V(ok2) };

static HRESULT WINAPI d_clipper(IDirectDraw *t, DWORD f, LPDIRECTDRAWCLIPPER *o, IUnknown *u) { Obj *c = calloc(1, sizeof *c); c->v = &g_cv; c->ref = 1; *o = (void *)c; return DD_OK; }
static HRESULT WINAPI d_palette(IDirectDraw *t, DWORD f, LPPALETTEENTRY e, LPDIRECTDRAWPALETTE *o, IUnknown *u)
{ Pal *p = calloc(1, sizeof *p); p->v = &g_pv; p->ref = 1; memcpy(p->e, e, 1024); *o = (void *)p; return DD_OK; }
static HRESULT WINAPI d_surface(IDirectDraw *t, LPDDSURFACEDESC d, LPDIRECTDRAWSURFACE *o, IUnknown *u)
{
    struct { BITMAPINFOHEADER h; RGBQUAD c[256]; } bi; Surf *s = calloc(1, sizeof *s); int i;
    if (!s) return DDERR_OUTOFMEMORY;
    s->v = &g_sv; s->ref = 1; s->primary = !!(d->ddsCaps.dwCaps & DDSCAPS_PRIMARYSURFACE);
    if (s->primary) { s->w = *(int *)0x57828c; s->h = *(int *)0x577e84; if (s->w < 1 || s->w > 4096 || s->h < 1 || s->h > 4096) { s->w = 640; s->h = 480; } }
    else { s->w = d->dwWidth; s->h = d->dwHeight; }
    s->pitch = (s->w + 3) & ~3;
    memset(&bi, 0, sizeof bi); bi.h.biSize = sizeof bi.h; bi.h.biWidth = s->pitch; bi.h.biHeight = -s->h; bi.h.biPlanes = 1; bi.h.biBitCount = 8;
    for (i = 0; i < 256; i++) bi.c[i].rgbRed = bi.c[i].rgbGreen = bi.c[i].rgbBlue = (BYTE)i;   /* distinct colours: index copies stay exact */
    s->dc = CreateCompatibleDC(NULL); s->bmp = CreateDIBSection(s->dc, (BITMAPINFO *)&bi, DIB_RGB_COLORS, (void **)&s->px, NULL, 0);
    if (!s->bmp) { DeleteDC(s->dc); free(s); return DDERR_OUTOFMEMORY; }
    s->old = SelectObject(s->dc, s->bmp);
    if (s->primary) {
        EnterCriticalSection(&g_cs); g_scr = s->px; g_sw = s->w; g_sh = s->h; g_spitch = s->pitch; LeaveCriticalSection(&g_cs);
        logmsg("game picture: %dx%d", s->w, s->h); mark(NULL);
    }
    *o = (void *)s; return DD_OK;
}
static HRESULT WINAPI d_caps(IDirectDraw *t, LPDDCAPS a, LPDDCAPS b)
{
    LPDDCAPS c[2]; int i; c[0] = a; c[1] = b;
    for (i = 0; i < 2; i++) if (c[i]) { DWORD z = c[i]->dwSize; memset(c[i], 0, z); c[i]->dwSize = z;
        c[i]->dwCaps = DDCAPS_BLT | DDCAPS_COLORKEY | DDCAPS_BLTCOLORFILL | DDCAPS_PALETTE; c[i]->dwCKeyCaps = DDCKEYCAPS_SRCBLT; c[i]->dwPalCaps = DDPCAPS_8BIT; }
    return DD_OK;
}
static HRESULT WINAPI d_coop(IDirectDraw *t, HWND w, DWORD f)
{
    /* taking the display also shows and activates the window; the game waits for that */
    if ((f & DDSCL_EXCLUSIVE) && w == g_wnd && (!IsWindowVisible(w) || GetActiveWindow() != w) && !(*(DWORD *)0x579a88 & 1)) {
        ShowWindow(w, SW_SHOW); SetForegroundWindow(w); SetActiveWindow(w);
        if (!(*(DWORD *)0x579a88 & 1)) SendMessageA(w, WM_ACTIVATEAPP, 1, 0);
    }
    return DD_OK;
}
static HRESULT WINAPI d_restore(IDirectDraw *t) { return DD_OK; }
static IDirectDrawVtbl g_dv = {
    V(qi), V(addref), V(o_release), V(ok0), d_clipper, d_palette, d_surface, V(unsup2), V(unsup4), V(unsup4), V(ok0),
    d_caps, V(unsup1), V(unsup1), V(unsup2), V(unsup1), V(unsup1), V(unsup1), V(unsup1), d_restore, d_coop, V(unsup3), V(ok2) };

/* ------------------------------------------------------------------ game changes, in memory only */
#define G(t, a) ((t)(a))
/* the game's "screen" outside the map: the form for choosing a ruler needs 960 x 592 */
static void menu_size(int *w, int *h)
{
    RECT c; int cw, ch; GetClientRect(g_wnd, &c); cw = c.right; ch = c.bottom; if (cw < 100 || ch < 100) { cw = 16; ch = 10; }
    *h = 640; *w = MulDiv(*h, cw, ch); if (*w < 960) { *w = 960; *h = MulDiv(*w, ch, cw); }
    *w &= ~15; *h &= ~15; if (*w > MAP_W) *w = MAP_W; if (*h > MAP_H) *h = MAP_H; if (*h < 592) *h = 592;
}
static int g_ready;
static int __cdecl choose_size(void)          /* replaces the "choose the screen size" menu */
{
    int w = SCR_W, h = SCR_H;
    G(void (__cdecl *)(int), 0x430e6d)(7);
    G(void (__cdecl *)(void), 0x431531)();
    G(void (__fastcall *)(int), 0x421d20)(0);
    if (!G(int (__cdecl *)(int, int), 0x430929)(w, h)) {
        logmsg("could not open %dx%d, falling back to 800x592", w, h);
        w = 800; h = 592;
        if (!G(int (__cdecl *)(int, int), 0x430929)(w, h)) return 0;
    }
    if (w == SCR_W) { menu_size(&w, &h); g_ready = 1; g_plain = 1; I(0x57828c) = w; I(0x577e84) = h; EnterCriticalSection(&g_cs); g_sw = w; g_sh = h; LeaveCriticalSection(&g_cs); }
    G(void (__cdecl *)(int, int, int), 0x43096f)(w, h, 1);
    return 1;
}
static int g_en;
static unsigned __cdecl army_cols(unsigned a, unsigned b) { unsigned r = a > b ? a - b : 0; return r > (g_en ? 560 : 400) ? (g_en ? 560 : 400) : r; }   /* 5 columns */
static unsigned __cdecl army_rows(unsigned a, unsigned b) { unsigned r = a > b ? a - b : 0; return r > 480 ? 480 : r; }   /* 4 rows    */

/* ---- zoom levels of the strategy map, and moving the information panel
 * The game itself knows how to work with a smaller screen, so zooming in means telling it that
 * its screen has the original size again: it scrolls, places its windows and reads the mouse
 * for that size, and the scaler enlarges the result.  The surfaces keep their full size; only
 * their top left part is used.  This is done while the game waits for a click on the map. */
#define TC __attribute__((thiscall))
#define PANEL 0x57f150                       /* small map and command buttons */
#define CITY  0x57f068                       /* the city window, always right below the panel */
#define MENU1 0x57ef98                       /* the rows of buttons that open from them */
#define MENU2 0x57f270
#define PANEL_W 288
#define PANEL_H 112
#define COLUMN_H 400                         /* panel and city window together */
#define SEEN(o) (*(BYTE *)((o) + 0x21) & 2)
#define VIEWS 4                              /* 0 whole map, 1 full width, 2 and 3 the original views, widened to the shape of the window */
static int g_zoom, g_want = -1, g_idle, g_first = 1, g_keep, g_waits;
static int view_size(int z, int *w, int *h)  /* 0: this level makes no sense in this window */
{
    RECT c; int cw, ch, bw = z == 2 ? 800 : 640, bh = z == 2 ? 592 : 480;
    *w = MAP_W; *h = MAP_H; if (!z) return 1;
    GetClientRect(g_wnd, &c); cw = c.right; ch = c.bottom; if (cw < 1 || ch < 1) { cw = 6; ch = 5; }
#define UP(v) (((v) + 15) & ~15)
    if (z == 1) { *h = UP(MulDiv(MAP_W, ch, cw)); return *h >= 640 && *h <= 1200; }
    *h = bh; *w = UP(MulDiv(bh, cw, ch));
    if (*w < bw) { *w = bw; *h = UP(MulDiv(bw, ch, cw)); }
    if (*w > MAP_W) *w = MAP_W; if (*h > MAP_H) *h = MAP_H;
    return 1;
}
static void view_name(int z)
{
    static const char *const n[VIEWS] = { "Map: everything", "Map: full width", "Map: original view, large", "Map: original view, small" }; char b[80];
    _snprintf(b, sizeof b, "%s, %d x %d", n[z], g_sw, g_sh); say(b);
}
/* ---- the size of the windows: F8, in percent of the original pixels.  0: chosen for the display */
static int g_uset;
static int ui_fits(int k, int *w, int *h)
{
    RECT c; GetClientRect(g_wnd, &c); *w = c.right * 100 / k & ~15; *h = c.bottom * 100 / k & ~15; return *w >= 640 && *h >= 480 && *w <= SCR_W && *h <= SCR_H;
}
static int ui_size(int *w, int *h)           /* the scale in percent, and the game's "screen" that goes with it */
{
    int k, best = 0; RECT c;
    for (k = 100; k <= 1000; k += 50) if (ui_fits(k, w, h)) { if (!best || (g_uset ? abs(k - g_uset) < abs(best - g_uset) : *w >= 1130 && *h >= 700 && (k % 100 == 0 || best % 100))) best = k; }
    if (!best) {                             /* a very small or very large window */
        GetClientRect(g_wnd, &c); best = max(c.right * 100 / SCR_W, c.bottom * 100 / SCR_H) + 1; if (best < 100) best = min(c.right * 100 / 640, c.bottom * 100 / 480); if (best < 20) best = 20;
    }
    ui_fits(best, w, h); if (*w < 640) *w = 640; if (*h < 480) *h = 480; if (*w > SCR_W) *w = SCR_W; if (*h > SCR_H) *h = SCR_H;
    return best;
}
static void limit_panel(int *x, int *y)      /* on the screen (steps of 16), clear of the date */
{
    int W = I(0x57b684), H = I(0x57bce0), mx = (W - PANEL_W) & ~15, my = (H - COLUMN_H) & ~15;     /* the game wipes these windows in steps of 16 */
    *x = (*x + 8) & ~15; *y = (*y + 8) & ~15;
    if (*x > mx) *x = mx; if (*y > my) *y = my; if (*x < 0) *x = 0; if (*y < 0) *y = 0;
    if (*x < 160 && *y < 96) { if (my >= 96 && 96 - *y <= 160 - *x) *y = 96; else *x = 160; }
}
static void move_window(int o, int dx, int dy)
{ I(o + 0x32) += dx; I(o + 0x36) += dy; I(o + 0x7a) += dx; I(o + 0x7e) += dy; }
static void place_panel(int x, int y)        /* only while both windows are hidden */
{
    int dx, dy; limit_panel(&x, &y);
    dx = x - I(PANEL + 0x32); dy = y - I(PANEL + 0x36);
    move_window(PANEL, dx, dy); move_window(CITY, dx, dy);
    I(CITY + 0xc7) += dx; I(CITY + 0xcb) += dy;                         /* the picture inside the city window */
    I(0x57f260) = x; I(0x57f264) = y; I(0x57f140) += dx; I(0x57f144) += dy;
}
/* the panel's place, counted from the nearer side */
static void place_saved(void) { int x = ini_get("PanelX", -PANEL_W), y = ini_get("PanelY", 16); place_panel(x < 0 ? x + I(0x57b684) : x, y < 0 ? y + I(0x57bce0) : y); }
static void save_place(void)
{
    int x = I(PANEL + 0x32), y = I(PANEL + 0x36), W = I(0x57b684), H = I(0x57bce0);
    ini_set("PanelX", x + PANEL_W / 2 > W / 2 ? x - W : x); ini_set("PanelY", y + COLUMN_H / 2 > H / 2 + 60 ? y - H : y);
}
static int hide_windows(void)                /* returns the city on show, 255 for none */
{
    int c = SEEN(CITY) ? *(BYTE *)(CITY + 0xd7) : 255;
    if (c != 255) G(void (TC *)(int), 0x49df5a)(CITY);
    G(void (TC *)(int), 0x49c1da)(PANEL);
    return c;
}
static void show_windows(int c)
{
    G(void (TC *)(int, int), 0x49c177)(PANEL, 1);
    G(void (__cdecl *)(int), 0x483c84)(0);                              /* the date */
    if (c != 255) G(void (TC *)(int, int), 0x49dc7c)(CITY, c);
}
static void mouse(POINT *p, int *left)
{ int r = 0; *left = 0; G(void (__stdcall *)(POINT *, int *, int *), 0x41a550)(p, left, &r); }

/* tell the game that its screen has another size; its windows on the map must be hidden */
static void set_screen(int W, int H)
{
    int ox = I(0x57b240), oy = I(0x57b244), i, R[4]; static const int fixed[2] = { 0x57ad10, 0x57ae90 };
    I(0x57828c) = W; I(0x577e84) = H; I(0x57b684) = W; I(0x57bce0) = H; g_end = 0;
    G(void (TC *)(int), 0x425308)(0x576fb0);                            /* drawing limits */
    /* in steps of 16, as with the game's own sizes: it wipes the windows it places from here in steps of 16 */
    I(0x57b240) = (W - 640) / 2 & ~15; I(0x57b244) = (H - 480) / 2 & ~15; I(0x57b248) = 640; I(0x57b24c) = 480;
    I(0x57b648) = I(0x57b240); I(0x57b64c) = I(0x57b244) + 40; I(0x57b650) = 640; I(0x57b654) = 400;
    G(void (TC *)(int, int, int, int, int), 0x42417f)(0x57f340, 0, 0, W, H);
    for (i = 0; i < 2; i++) { I(fixed[i] + 0x32) += I(0x57b240) - ox; I(fixed[i] + 0x36) += I(0x57b244) - oy; }
    R[0] = R[1] = 0; R[2] = W; R[3] = H;
    G(void (TC *)(int, int, int, int *), 0x419e30)(0x57add0, 0x8106, 0, R);
    G(void (TC *)(int), 0x42e60a)(0x577198);
    I(0x4e0ee8) = I(0x4e0eec) = I(0x4e0ef0) = 0xffff;                   /* button rows open next to their button again */
    I(0x4e1044) = 0xffff;                                               /* and questions in the middle */
}
static void close_rows(void)
{
    if (SEEN(MENU1)) (*(void (TC **)(int))(I(MENU1) + 0x48))(MENU1);
    if (SEEN(MENU2)) (*(void (TC **)(int))(I(MENU2) + 0x48))(MENU2);
}
static void compose(void) { G(void (__cdecl *)(int), 0x4313fb)(0); }
static void set_windows(void)                /* the windows get another size */
{
    int W, H, k = ui_size(&W, &H), c, hadpanel = SEEN(PANEL);
    g_hold = 1; close_rows();
    c = hide_windows(); G(void (TC *)(int, int), 0x424554)(0x57f340, 0);
    set_screen(W, H); G(void (TC *)(int, int), 0x424554)(0x57f340, 0); EnterCriticalSection(&g_cs); g_us = k; LeaveCriticalSection(&g_cs);
    place_saved(); if (hadpanel) show_windows(c);
    compose(); g_hold = 0; mark(NULL);
}
static void map_size(int z)
{
    int W, H; view_size(z, &W, &H); g_zoom = z;
    I(0x533f80) = W; I(0x537eb8) = H; I(0x57b690) = W / 16; I(0x57b694) = H / 16;
}
static int map_point(int cx, int cy, int *x, int *y)                    /* from the window on the desktop to the map picture */
{
    RECT v; view_rect(&v); cx -= v.left; cy -= v.top;
    *x = g_part.left + (int)floor((double)cx * (g_part.right - g_part.left) / (v.right - v.left)); *y = g_part.top + (int)floor((double)cy * (g_part.bottom - g_part.top) / (v.bottom - v.top));
    return *x >= 0 && *y >= 0 && *x < g_sw && *y < g_sh;
}
static void small_frame(void) { if (SEEN(PANEL)) G(void (TC *)(int, int, int, int, int), 0x49c268)(PANEL, I(PANEL + 0xba), I(PANEL + 0xbe), 0, 7); }   /* on the small map, on or off */
static void small_frame_size(void)
{
    int f[2]; G(int *(__cdecl *)(int *), 0x484833)(f); I(PANEL + 0xc2) = f[0]; I(PANEL + 0xc6) = f[1]; G(void (TC *)(int, int), 0x49be48)(PANEL, PANEL + 0xc2);
}
static void show_view(int z)                 /* another part of the map; the windows stay as they are */
{
    int x, y, mx, my, tw, th, fw = I(0x533f80), fh = I(0x537eb8); POINT m;
    GetCursorPos(&m); ScreenToClient(g_wnd, &m);
    if (g_keep || !map_point(m.x, m.y, &mx, &my)) { mx = fw / 2; my = fh / 2; }
    x = I(0x57b688) + mx / 16; y = I(0x57b68c) + my / 16;               /* the place under the mouse stays there */
    g_hold = 1; small_frame();
    map_size(z); tw = I(0x57b690); th = I(0x57b694);
    small_frame_size(); small_frame();
    x -= mx * tw / fw; y -= my * th / fh;
    if (x > 96 - tw) x = 96 - tw; if (y > 80 - th) y = 80 - th; if (x < 0) x = 0; if (y < 0) y = 0;
    G(void (__cdecl *)(int, int), 0x484602)(x, y);
    compose(); g_hold = 0; mark(NULL);
}
static int only_map(void)                    /* nothing but the map's own windows is open */
{
    int o; if (!g_idle) return 0;
    for (o = I(0x57fa54); o; o = I(o + 0x26)) if (o != PANEL && o != CITY && o != MENU1 && o != MENU2) return 0;
    return 1;
}
static int on_map(void) { return g_zoom_ok && !g_film_on && two() && g_waits > 0 && !g_panning && !(I(0x579a88) & 0x10000) && !g_sp.on; }     /* the game waits for the player, the map is behind */
static void ask_zoom(int step)               /* +1 closer, -1 further, 0 next */
{
    int z, w, h;
    if (!on_map()) return;
    z = g_zoom;
    do z = step ? z + step : (z + 1) % VIEWS; while (z > 0 && z < VIEWS && !view_size(z, &w, &h));
    if (z < 0 || z >= VIEWS) return;
    g_keep = 0; show_view(z); ini_set("View", z); view_name(z);
}
static int stale_map(void) { int w, h; return !view_size(g_zoom, &w, &h) || w != I(0x533f80) || h != I(0x537eb8); }
static int stale_ui(void) { int w, h, k = ui_size(&w, &h); return k != g_us || w != I(0x57b684) || h != I(0x57bce0); }
static void refresh_view(void)               /* the window has another shape now */
{
    if (!on_map()) return;
    if (stale_map()) { int w, h; g_keep = 1; show_view(view_size(g_zoom, &w, &h) ? g_zoom : 0); }
    if (g_want < 0 && only_map() && stale_ui()) { g_want = 1; I(0x4e0edc) = 1; }                /* ends the wait below */
}
static void next_box(void)
{
    int k[32], n = box_steps(k), now = box_scale(), i; char b[80]; for (i = 0; i < n && k[i] <= now; i++) ;
    g_bset = i < n ? k[i] : k[0]; ini_set("Battle", g_bset); _snprintf(b, sizeof b, "Battlefield: %d.%d x", g_bset / 100, g_bset / 10 % 10); say(b); battle_again(1);
}
static void next_duel(void)
{
    int k[32], n = box_steps(k), now = g_talks ? talk_scale() : duel_scale(), i; char b[80]; for (i = 0; i < n && k[i] <= now; i++) ;
    if (g_talks && duel_scale() > now) i = n;                  /* the picture of the talks cannot grow any more */
    g_dset = i < n ? k[i] : k[0]; ini_set("Duel", g_dset); _snprintf(b, sizeof b, "Duel: %d.%d x", g_dset / 100, g_dset / 10 % 10); say(b); refresh_view();
}
static void next_ui(void)
{
    if ((g_duel || g_talks) && !g_two) { next_duel(); return; }
    if (g_two == 2) { if (!g_sp.on) next_box(); return; }
    int k, w, h, now = ui_size(&w, &h), first = 0, next = 0; char b[80];
    if (!on_map() || !only_map()) { say("Close the open windows first to change their size"); return; }
    for (k = 100; k <= 1000; k += 50) if (ui_fits(k, &w, &h)) { if (!first) first = k; if (k > now && !next) next = k; }
    g_uset = next ? next : first; if (!g_uset) g_uset = now; ini_set("Interface", g_uset);
    _snprintf(b, sizeof b, "Windows: %d.%d x", g_uset / 100, g_uset / 10 % 10); say(b); refresh_view();
}
/* the background pattern of the season (one bit per pixel, in the colours of the date box), for the space around the map */
static void fetch_tile(void)
{
    static int last = -1; BYTE *b, t[TH][TW]; int x, y, now = (I(0x4e9bc4) & 255) << 16 | (I(0x4e9bc0) & 255) << 8 | *(BYTE *)0x4ee295;
    if (now == last || !(b = G(BYTE *(TC *)(int), 0x41a3c0)(0x57e908))) return;
    last = now;
    b += I(0x4e1fc0 + *(BYTE *)0x4ee295 * 4);
    for (y = 0; y < TH; y++) for (x = 0; x < TW; x++) t[y][x] = b[y * TW / 8 + x / 8] & (0x80 >> (x & 7)) ? (I(0x4e9bc4) & 15) + 16 : (I(0x4e9bc0) & 15) + 16;
    EnterCriticalSection(&g_cs); memcpy(g_maptile, t, sizeof t); LeaveCriticalSection(&g_cs); mark(NULL);
}
/* ---- W A S D: smooth scrolling
 * The game scrolls in steps of 16 pixels.  Here the map layer is drawn one row and column larger
 * than the view and shifted pixel by pixel under the windows; when the keys are released it
 * glides on to the next full step, so that the game always continues on its own grid. */
static int g_pan;
static int pan_keys(int *dx, int *dy)
{
    *dx = *dy = 0; if (GetForegroundWindow() != g_wnd) return 0;
#define DOWN(k) (GetAsyncKeyState(k) < 0)
    if (DOWN(VK_CONTROL) || DOWN(VK_MENU)) return 0;
    *dx = DOWN('D') - DOWN('A'); *dy = DOWN('S') - DOWN('W');
    return *dx || *dy;
}
static int ask_pan(void)                     /* 1: the key was ours */
{
    if (g_panning) return 1;
    if (!g_zoom_ok || g_film_on || !only_map()) return 0;
    if (g_want < 0 && !g_pan && (I(0x57b690) < 96 || I(0x57b694) < 80)) { g_pan = 1; I(0x4e0edc) = 1; }
    return 1;
}
static void pan(void)
{
    static HRESULT (WINAPI *flush)(void); static int once;
    LARGE_INTEGER t0, t1, f; double p[2], v[2] = { 0, 0 }, goal[2], dt, speed; int dir[2], keys, i, moving = 1, tile[2], was[2], max[2], held = I(0x4e1d30);
    int tw = I(0x57b690), th = I(0x57b694), frames = 0; MSG m; DWORD start = GetTickCount();
    if (!once) { HMODULE h = LoadLibraryA("dwmapi.dll"); once = 1; if (h) flush = (void *)GetProcAddress(h, "DwmFlush"); }
    if (!g_shown) g_shown = CreateEventA(NULL, FALSE, FALSE, NULL);
    if (SEEN(MENU1)) (*(void (TC **)(int))(I(MENU1) + 0x48))(MENU1);
    if (SEEN(MENU2)) (*(void (TC **)(int))(I(MENU2) + 0x48))(MENU2);
    max[0] = (96 - tw) * 16; max[1] = (80 - th) * 16;
    was[0] = was[1] = -1; p[0] = I(0x57b688) * 16; p[1] = I(0x57b68c) * 16;
    i = ini_get("CameraSpeed", 1); speed = i <= 0 ? 350 : i == 1 ? 650 : 1100;
    g_panning = 1; I(0x4e1d30) = 1;                                     /* the flags do not wave meanwhile */
    QueryPerformanceFrequency(&f); QueryPerformanceCounter(&t0);
    while (moving) {
        for (i = 0; i < 20 && PeekMessageA(&m, NULL, 0, 0, PM_NOREMOVE) && m.message != WM_QUIT; i++) G(void (__cdecl *)(void), 0x4332b0)();
        keys = pan_keys(&dir[0], &dir[1]);
        QueryPerformanceCounter(&t1); dt = (double)(t1.QuadPart - t0.QuadPart) / f.QuadPart; t0 = t1; if (dt > .05) dt = .05;
        moving = keys;
        for (i = 0; i < 2; i++) {
            if (dir[i]) {
                double k = dt * 12; if (k > 1) k = 1;
                v[i] += (dir[i] * speed * (keys && dir[0] && dir[1] ? .7071 : 1) - v[i]) * k; p[i] += v[i] * dt;
            } else {                                                   /* on to the next full step in the direction of travel */
                double step, left; int g = (int)(p[i] / 16);
                goal[i] = (v[i] > 0 && p[i] > g * 16 + .01 ? g + 1 : g) * 16;
                if (v[i] == 0 && p[i] - g * 16 >= 8) goal[i] = (g + 1) * 16;
                left = goal[i] - p[i]; step = left * dt * 14; if (step > 0 && step < 60 * dt) step = 60 * dt; if (step < 0 && step > -60 * dt) step = -60 * dt;
                if (fabs(step) >= fabs(left) || fabs(left) < .3) { p[i] = goal[i]; v[i] = 0; } else { p[i] += step; moving = 1; }
            }
            if (p[i] <= 0) { p[i] = 0; v[i] = 0; } if (p[i] >= max[i]) { p[i] = max[i]; v[i] = 0; }
            tile[i] = (int)p[i] / 16;
        }
        if (tile[0] != was[0] || tile[1] != was[1]) {
            I(0x57b688) = tile[0]; I(0x57b68c) = tile[1];
            G(void (__cdecl *)(int, int, int, int, int, int), 0x422dc3)(0, 0, tile[0], tile[1], tile[0] + tw < 96 ? tw + 1 : tw, tile[1] + th < 80 ? th + 1 : th);
            G(void (TC *)(int, int, int), 0x49cc74)(PANEL, tile[0], tile[1]);
            if (tile[1] != was[1]) G(void (__cdecl *)(int), 0x484c08)(0);   /* seasonal colours go by latitude */
            was[0] = tile[0]; was[1] = tile[1];
        }
        g_sx = (int)p[0] & 15; g_sy = (int)p[1] & 15; I(0x576f34) = 0;
        SetRect((RECT *)0x537ea8, 0, 0, I(0x533f80), I(0x537eb8));
        ResetEvent(g_shown); G(void (__cdecl *)(int), 0x4313fb)(0);
        WaitForSingleObject(g_shown, 60); if (!flush || FAILED(flush())) Sleep(4);
        frames++;
    }
    g_sx = g_sy = 0; g_panning = 0; I(0x4e1d30) = held;
    G(void (__cdecl *)(int, int), 0x484602)(I(0x57b688), I(0x57b68c)); G(void (__cdecl *)(int), 0x4313fb)(0);
    { static int told; if (!told && GetTickCount() - start > 500) { told = 1; logmsg("smooth scrolling: %lu frames per second", frames * 1000 / (GetTickCount() - start)); } }
}
static int __cdecl map_wait(void)            /* replaces "wait for a click" in the map's two main loops */
{
    int r;
    fetch_tile();
    if (g_first) { g_first = 0; if (g_zoom) G(int (__cdecl *)(int, int), 0x484724)(G(BYTE (__cdecl *)(int), 0x479216)(*(BYTE *)0x4e9bb4), 1); }
    for (;;) {
        g_want = -1; g_pan = 0;
        if (stale_map()) { int w, h; g_keep = 1; show_view(view_size(g_zoom, &w, &h) ? g_zoom : 0); }      /* reshaped while the game was busy */
        if (stale_ui()) { set_windows(); G(void (TC *)(int), 0x41c2b0)(PANEL); }
        g_idle = 1; r = G(int (__cdecl *)(void), 0x41373f)(); g_idle = 0;
        if (r != 0xffff || (g_want < 0 && !g_pan)) return r;
        if (g_pan) { pan(); G(void (TC *)(int), 0x41c2b0)(PANEL); }
    }
}
/* ---- dragging windows: the window itself follows the mouse, at the full resolution of the display */
static double ui_scale(void) { RECT v; if (g_two) return g_us / 100.; view_rect(&v); return (double)(v.right - v.left) / (g_part.right - g_part.left); }
static void lift(int x, int y, int w, int h) /* take a picture of this part of the windows */
{
    Surf *s = WINS; int i; if (x < 0) { w += x; x = 0; } if (y < 0) { h += y; y = 0; } if (x + w > I(0x57828c)) w = I(0x57828c) - x; if (y + h > I(0x577e84)) h = I(0x577e84) - y;
    GdiFlush(); EnterCriticalSection(&g_cs);
    free(g_sp.px); g_sp.px = malloc(w * h + 1); g_sp.w = w; g_sp.h = g_sp.rows = h; g_sp.off = 0; g_sp.key = g_two ? g_key : 0x10;
    for (i = 0; i < h; i++) memcpy(g_sp.px + i * w, s->px + (y + i) * s->pitch + x, w);
    if (g_two) { g_sp.x = x * g_us / 100; g_sp.y = y * g_us / 100; }
    else { RECT v; double k = ui_scale(); view_rect(&v); g_sp.x = v.left + (int)((x - g_part.left) * k); g_sp.y = v.top + (int)((y - g_part.top) * k); }
    g_sp.on = 1; LeaveCriticalSection(&g_cs);
}
/* follows the mouse until the button is let go; the place is kept between the limits.  Result: movement in game pixels */
static void follow(int *dx, int *dy, int x0, int y0, int x1, int y1)
{
    POINT a, m; double k = ui_scale(); int bx = g_sp.x, by = g_sp.y, ox = 0, oy = 0; MSG msg;
    GetCursorPos(&a); SetCapture(g_wnd);
    while (GetAsyncKeyState(GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON) < 0) {
        int i; for (i = 0; i < 20 && PeekMessageA(&msg, NULL, WM_MOUSEFIRST, WM_MOUSELAST, PM_REMOVE); i++) ;
        GetCursorPos(&m); m.x -= a.x; m.y -= a.y;
        if (m.x < x0 * k) m.x = (int)(x0 * k); if (m.x > x1 * k) m.x = (int)(x1 * k); if (m.y < y0 * k) m.y = (int)(y0 * k); if (m.y > y1 * k) m.y = (int)(y1 * k);
        if (m.x != ox || m.y != oy) { ox = m.x; oy = m.y; EnterCriticalSection(&g_cs); g_sp.x = bx + ox; g_sp.y = by + oy; LeaveCriticalSection(&g_cs); SetEvent(g_ev); }
        Sleep(4);
    }
    ReleaseCapture(); *dx = (int)floor(ox / k + .5); *dy = (int)floor(oy / k + .5);
}
static void drop(void) { EnterCriticalSection(&g_cs); g_sp.on = 0; LeaveCriticalSection(&g_cs); mark(NULL); }
static void drag_panel(void)
{
    int bx = I(PANEL + 0x32), by = I(PANEL + 0x36), dx, dy, x, y, c;
    if (SEEN(MENU1)) (*(void (TC **)(int))(I(MENU1) + 0x48))(MENU1);
    if (SEEN(MENU2)) (*(void (TC **)(int))(I(MENU2) + 0x48))(MENU2);
    compose(); lift(bx, by, PANEL_W, SEEN(CITY) ? COLUMN_H : PANEL_H + 16); c = hide_windows(); compose();
    follow(&dx, &dy, -bx, -by, I(0x57b684) - PANEL_W - bx, I(0x57bce0) - COLUMN_H - by);
    x = bx + dx; y = by + dy; place_panel(x, y); g_hold = 1; show_windows(c);
    G(void (TC *)(int), 0x41c2b0)(PANEL); compose(); g_hold = 0; drop();
    if (I(PANEL + 0x32) != bx || I(PANEL + 0x36) != by) save_place();
}
/* the same for every other window that can be dragged (0x414352): it swaps itself with what lies behind it (0x432435) */
static void swap_window(int o)
{
    int R[4], q[4], i; for (i = 0; i < 4; i++) R[i] = I(o + 8 + 4 * i); R[0] += I(o + 0x32); R[1] += I(o + 0x36);
    G(int *(TC *)(int *, int *), 0x407680)(R, q); G(void (TC *)(int, int *), 0x4253cb)(0x576fb0, q);
    G(void (__cdecl *)(int, int, int, int, int), 0x432435)(R[0], R[1], R[2], R[3], I(o + 0x92));
}
static void TC drag_window(int o)
{
    int x = I(o + 0x32), y = I(o + 0x36), w = I(o + 0x10), h = I(o + 0x14), dx, dy, l = 0, t = 0, r = I(0x57b684), b = I(0x57bce0);
    if (g_two == 2 && battle()) {
        Win *v = battle_window(o); RECT c; int i; if (!v) return; GetClientRect(g_wnd, &c);
        G(void (TC *)(int, int), 0x48c107)(0x57fa58, 0); compose(); lift(v->x, v->y, w, h); EnterCriticalSection(&g_cs); g_sp.x = v->ux * g_us / 100; g_sp.y = v->uy * g_us / 100; LeaveCriticalSection(&g_cs);
        x = v->ux; y = v->uy; g_hide = o; battle_again(0);
        follow(&dx, &dy, -x, -y, c.right * 100 / g_us - w - x, c.bottom * 100 / g_us - h - y);
        for (i = 0; i < g_putn && g_put[i].o != o; i++) ; if (i == 16) i = 15; if (i >= g_putn) g_putn = i + 1; g_put[i].o = o; g_put[i].ux = x + dx; g_put[i].uy = y + dy;
        g_hide = 0; battle_again(0); drop(); G(void (TC *)(int), 0x48c0f7)(0x57fa58); return;
    }
    if (!g_two) {      /* stay in the part of the picture on show, which would move otherwise */
        RECT p = g_part; if (p.left + 8 > l) l = p.left + 8; if (p.top + 8 > t) t = p.top + 8; if (p.right - 16 < r) r = p.right - 16; if (p.bottom - 16 < b) b = p.bottom - 16;
        if (x < l) l = x; if (y < t) t = y; if (x + w > r) r = x + w; if (y + h > b) b = y + h;
    }
    G(void (TC *)(int, int), 0x48c107)(0x57fa58, 0); compose(); lift(x + I(o + 8), y + I(o + 12), w, h);
    G(void (TC *)(int, int), 0x41a420)(0x576fb0, 7); swap_window(o); G(void (TC *)(int, int), 0x41a420)(0x576fb0, 3); compose();
    follow(&dx, &dy, l - x, t - y, r - w - x, b - h - y);
    dx = ((x + dx + 4) & ~7) - x; if (x + dx < l) dx += 8; if (x + dx + w > r) dx -= 8;
    g_hold = 1; I(o + 0x32) = x + dx; I(o + 0x36) = y + dy; G(void (TC *)(int, int), 0x41a420)(0x576fb0, 7);
    (*(void (TC **)(int))(I(o) + 0x4c))(o); swap_window(o); G(void (TC *)(int, int), 0x41a420)(0x576fb0, 3);
    I(o + 0x7a) += dx; I(o + 0x7e) += dy; compose(); g_hold = 0; drop(); G(void (TC *)(int), 0x48c0f7)(0x57fa58);
}
typedef struct { short kind, id; int pt[2]; } Click;
static void TC panel_click(int o, Click *p)
{
    if (p->kind == 1 && p->id == 0x1000 && g_idle && !G(int (TC *)(int, int *), 0x49c2dd)(o, p->pt)) { drag_panel(); return; }
    G(void (TC *)(int, Click *), 0x49c6dc)(o, p);
}
static void TC city_click(int o, Click *p)
{
    if (p->kind == 1 && p->id == 0x1000 && g_idle && SEEN(PANEL) && (I(o + 0xbf) || I(o + 0xc3) == 3 || (G(int (__cdecl *)(void), 0x4b371a)() & 0xff) == 0xff)) { drag_panel(); return; }
    G(void (TC *)(int, Click *), 0x49e2e6)(o, p);
}
/* the rows of buttons open at a fixed place unless the player dragged them somewhere: make that place follow the panel */
static void open_row(int o, int n, int fn, int sx, int sy, int x, int y)
{
    int fresh = I(sx) == 0xffff;
    if (fresh) { I(sx) = x < 0 ? 0 : x; I(sy) = y; }
    G(void (TC *)(int, int), fn)(o, n);
    if (fresh) I(sx) = 0xffff;
}
static void TC open_row1(int o, int n) { open_row(o, n, 0x414895, 0x4e0ee8, 0x4e0ef4, I(PANEL + 0x32) + 32 + n * 40, I(PANEL + 0x36) + 80); }
static void TC open_row2(int o, int n) { open_row(o, n, 0x4149a0, 0x4e0eec, 0x4e0ef8, I(CITY + 0x32) - 48 + n * 40, I(CITY + 0x36) + 52); }
/* seasonal colours go by the north-south position; 0/0 when the whole map is on show */
static int __cdecl season_mix(int a, int b, int c) { fetch_tile(); return c ? a * b / c : b / 2; }

typedef struct { DWORD at; int n; BYTE old[8]; int kind; void *to; } Patch;   /* kind 0 jmp, 1 call, 2 address in a table */
static const Patch g_patches[] = {
    { 0x499ef7, 5, { 0x55, 0x8b, 0xec, 0x83, 0xec }, 0, (void *)choose_size },
    { 0x484d04, 5, { 0 }, 1, (void *)season_mix },
    { 0x4a94c7, 5, { 0 }, 1, (void *)army_cols },        /* army list keeps to the 5 x 4 cells it has room for */
    { 0x4a953a, 5, { 0 }, 1, (void *)army_rows },
    { 0x41b5f1, 5, { 0 }, 1, (void *)map_wait },
    { 0x41bfe9, 5, { 0 }, 1, (void *)map_wait },
    { 0x49c875, 5, { 0 }, 1, (void *)open_row1 },
    { 0x49e36f, 5, { 0 }, 1, (void *)open_row2 },
    { 0x4d6f24, 4, { 0xdc, 0xc6, 0x49, 0 }, 2, (void *)panel_click },
    { 0x4d6ee0, 4, { 0xe6, 0xe2, 0x49, 0 }, 2, (void *)city_click },
};
static const DWORD g_calls[] = { 0, 0x483440, 0x483774, 0x483774, 0x41373f, 0x41373f, 0x414895, 0x4149a0, 0, 0 };
static void apply_patches(void)
{
    int i, n = sizeof g_patches / sizeof *g_patches; DWORD o;
    if (g_patched) return; g_patched = 1;
    for (i = 0; i < n; i++) {
        const BYTE *p = (const BYTE *)g_patches[i].at; int good;
        if (IsBadReadPtr(p, 8)) good = 0;
        else if (g_calls[i]) good = p[0] == 0xe8 && *(DWORD *)(p + 1) + g_patches[i].at + 5 == g_calls[i];
        else good = !memcmp(p, g_patches[i].old, g_patches[i].n);
        if (!good) { logmsg("this San4WPK.exe is a different version (check %d at %lx): only scaling is active", i, g_patches[i].at); return; }
    }
    for (i = 0; i < n; i++) {
        BYTE *p = (BYTE *)g_patches[i].at;
        VirtualProtect(p, 5, PAGE_EXECUTE_READWRITE, &o);
        if (g_patches[i].kind == 2) *(DWORD *)p = (DWORD)g_patches[i].to;
        else { p[0] = g_patches[i].kind ? 0xe8 : 0xe9; *(DWORD *)(p + 1) = (DWORD)g_patches[i].to - (g_patches[i].at + 5); }
        VirtualProtect(p, 5, o, &o); FlushInstructionCache(GetCurrentProcess(), p, 5);
    }
    g_zoom_ok = 1;
    logmsg("full map (%dx%d) active", MAP_W, MAP_H);
}

/* ---- the dragons before a battle (0x49acb0): approach, flash, clash, end. Their steps wait for timeGetTime; after a click the
 * clock runs ahead for them, so every loop ends by itself, and the map is drawn again without them for the zoom that follows. */
static int g_dskip, g_dheld; static DWORD g_dfast;
static int dragon_click(void)
{
    POINT p; int held = ((GetAsyncKeyState(VK_LBUTTON) | GetAsyncKeyState(VK_RBUTTON)) & 0x8000) != 0, now = held && !g_dheld; g_dheld = held;
    return now && GetForegroundWindow() == g_wnd && GetCursorPos(&p) && SendMessageA(g_wnd, WM_NCHITTEST, 0, MAKELPARAM(p.x, p.y)) == HTCLIENT;
}
static DWORD WINAPI h_timeGetTime(void)
{
    DWORD c = (DWORD)__builtin_return_address(0);
    if (c < 0x49b048 || c >= 0x49b6e2) return timeGetTime();
    if (g_dskip) return timeGetTime() + (g_dfast += 2000);
    if (g_canskip && dragon_click()) g_dskip = 1;
    Sleep(1); return timeGetTime() + g_dfast;
}
static void dragons_gone(void)
{
    MSG m; if (G(char (__cdecl *)(int), 0x485a11)(1)) G(void (__cdecl *)(void), 0x4b19d9)();
    SetRectEmpty((RECT *)0x57ef40); SetRectEmpty((RECT *)0x57ef50); SetRectEmpty((RECT *)0x57ef60); SetRectEmpty((RECT *)0x57ef70);
    SetRect((RECT *)0x5782c8, 0, 0, max(I(0x577ea0), I(0x533f80)), max(I(0x577ea4), I(0x537eb8))); G(void (__cdecl *)(int), 0x4313fb)(0);
    while (PeekMessageA(&m, g_wnd, WM_LBUTTONDOWN, WM_RBUTTONDBLCLK, PM_REMOVE)) ;      /* the click was for the dragons only */
}
/* before they are loaded: the places of an earlier battle are forgotten, and an event sound may end first.  The game waits for that
 * sound later, when the first small balls are already on the map, and they would stand still there for seconds. */
static int __cdecl dragons_load(void)
{
    DWORD t = timeGetTime(); SetRectEmpty((RECT *)0x57ef40); SetRectEmpty((RECT *)0x57ef50); SetRectEmpty((RECT *)0x57ef60); SetRectEmpty((RECT *)0x57ef70);
    while ((G(int (__cdecl *)(void), 0x401bb8)() & 255) && timeGetTime() - t < 4000) { G(void (__cdecl *)(void), 0x4332b0)(); Sleep(5); }
    return G(int (__cdecl *)(void), 0x49ae04)();
}
static void __cdecl dragons_come(int a, int b, int c, int d) { g_dskip = 0; g_dheld = 1; G(void (__cdecl *)(int, int, int, int), 0x49b048)(a, b, c, d); if (g_dskip) dragons_gone(); }
static void __cdecl dragons_flash(void) { if (!g_dskip) G(void (__cdecl *)(void), 0x49b6e2)(); }
static void __cdecl dragons_clash(int a, int b) { if (g_dskip) return; G(void (__cdecl *)(int, int), 0x49b41f)(a, b); if (g_dskip) dragons_gone(); }
static void __cdecl dragons_end(int a, int b) { if (g_dskip) return; G(void (__cdecl *)(int, int), 0x49b646)(a, b); if (g_dskip) dragons_gone(); }

#include "english.h"

/* ------------------------------------------------------------------ Windows functions the game calls */
static HWND WINAPI h_CreateWindowExA(DWORD ex, LPCSTR c, LPCSTR n, DWORD st, int x, int y, int w, int h, HWND p, HMENU m, HINSTANCE i, void *u)
{
    HWND r; int mainw = st == 0x4a0000 && !p;
    if (mainw) st |= WS_CAPTION | WS_THICKFRAME | WS_MAXIMIZEBOX | WS_CLIPCHILDREN;
    if (mainw) { steam_overlay(); raw_sound(); }
    r = CreateWindowExA(ex, c, n, st, x, y, w, h, p, m, i, u);
    if (mainw && r) {
        g_wnd = r; g_proc = (WNDPROC)SetWindowLongA(r, GWL_WNDPROC, (LONG)wndproc); english_window(r);
        CloseHandle(CreateThread(NULL, 0, present_thread, NULL, 0, NULL));
    }
    return r;
}
static void hook_draw(void);
static BOOL WINAPI h_SetWindowPos(HWND w, HWND a, int x, int y, int cx, int cy, UINT f)
{
    if (w != g_wnd) return SetWindowPos(w, a, x, y, cx, cy, f);
    if ((f & (SWP_NOSIZE | SWP_NOMOVE)) == (SWP_NOSIZE | SWP_NOMOVE)) return SetWindowPos(w, a, x, y, cx, cy, f);
    if (!g_laid_out) { hook_draw(); layout_window(); if (ini_get("Fullscreen", 0)) set_full(1); }
    return TRUE;                                /* size and place belong to the player now */
}
static BOOL WINAPI h_MoveWindow(HWND w, int x, int y, int cx, int cy, BOOL r)
{
    /* the game only calls this to place the film inside its window */
    if (g_wnd && g_film_on) return TRUE;
    if (g_wnd) {
        g_movie = IsWindow(w) && w != g_wnd ? w : GetWindow(g_wnd, GW_CHILD);
        logmsg("film window %p", (void *)g_movie); layout_movie(); return TRUE;
    }
    return MoveWindow(w, x, y, cx, cy, r);
}
static SHORT WINAPI h_GetKeyState(int k)
{
    if (g_skip) { DWORD t = GetTickCount() - g_skip; if (t > 400) g_skip = 0; else if (k == VK_LBUTTON) return t < 200 ? (SHORT)0x8001 : 0; }
    /* while a film plays the click can go to the film's own window; ask for the real button */
    if ((k == VK_LBUTTON || k == VK_RBUTTON) && (*(DWORD *)0x579a88 & 0x200) && GetForegroundWindow() == g_wnd) return GetAsyncKeyState(k);
    return GetKeyState(k);
}
static BOOL WINAPI h_ScreenToClient(HWND w, LPPOINT p)
{
    BOOL r = ScreenToClient(w, p); RECT v, c; int dx, dy, x, y;
    if (r && w == g_wnd) {
        if (g_two == 2) { if (p->x >= 0 && p->y >= 0) { GetClientRect(g_wnd, &c); if (p->x < c.right && p->y < c.bottom) battle_point(p); else p->x = p->y = -1; } else p->x = p->y = -1; return r; }
        if (g_two) {                            /* on the map: a place among the windows (map_hit finds the place on the map) */
            GetClientRect(g_wnd, &c); x = p->x * 100 / g_us; y = p->y * 100 / g_us; if (x >= g_uw) x = p->x < c.right ? g_uw - 1 : g_uw; if (y >= g_uh) y = p->y < c.bottom ? g_uh - 1 : g_uh;
            p->x = p->x < 0 ? -1 : x; p->y = p->y < 0 ? -1 : y; return r;
        }
        EnterCriticalSection(&g_cs);
        view_rect(&v); dx = p->x - v.left; dy = p->y - v.top;
        x = g_part.left + (int)((int64_t)dx * (g_part.right - g_part.left) / (v.right - v.left)); if (dx < 0) x = -1;
        y = g_part.top + (int)((int64_t)dy * (g_part.bottom - g_part.top) / (v.bottom - v.top)); if (dy < 0) y = -1;
        GetClientRect(g_wnd, &c);
        p->x = x < 0 ? -1 : x >= g_sw ? g_sw : x; p->y = y < 0 ? -1 : y >= g_sh ? g_sh : y;
        LeaveCriticalSection(&g_cs);
    }
    return r;
}
static int WINAPI h_GetDeviceCaps(HDC dc, int i)
{
    switch (i) {                                /* the game insists on a 256-colour desktop */
    case BITSPIXEL: return 8; case PLANES: return 1; case NUMCOLORS: return 20; case NUMRESERVED: return 20;
    case SIZEPALETTE: return 256; case RASTERCAPS: return GetDeviceCaps(dc, i) | RC_PALETTE; }
    return GetDeviceCaps(dc, i);
}
static UINT WINAPI h_GetSystemPaletteEntries(HDC dc, UINT s, UINT n, LPPALETTEENTRY e)
{
    static const BYTE lo[10][3] = { {0,0,0},{128,0,0},{0,128,0},{128,128,0},{0,0,128},{128,0,128},{0,128,128},{192,192,192},{192,220,192},{166,202,240} };
    static const BYTE hi[10][3] = { {255,251,240},{160,160,164},{128,128,128},{255,0,0},{0,255,0},{255,255,0},{0,0,255},{255,0,255},{0,255,255},{255,255,255} };
    UINT i; if (!e) return 256;
    for (i = 0; i < n && s + i < 256; i++) { const BYTE *c = s + i < 10 ? lo[s + i] : s + i >= 246 ? hi[s + i - 246] : lo[0]; e[i].peRed = c[0]; e[i].peGreen = c[1]; e[i].peBlue = c[2]; e[i].peFlags = 0; }
    return i;
}
static int hook(const char *dll, const char *fn, void *to)
{
    BYTE *b = (BYTE *)g_exe; IMAGE_NT_HEADERS32 *nt = (void *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
    IMAGE_IMPORT_DESCRIPTOR *d = (void *)(b + nt->OptionalHeader.DataDirectory[1].VirtualAddress); DWORD o; int hit = 0;
    void *real = (void *)GetProcAddress(GetModuleHandleA(dll), fn);
    for (; d->Name; d++) if (!lstrcmpiA((char *)b + d->Name, dll)) {
        DWORD *t = (DWORD *)(b + d->FirstThunk), *l = d->OriginalFirstThunk ? (DWORD *)(b + d->OriginalFirstThunk) : NULL;
        for (; *t; t++, l = l ? l + 1 : l)
            if ((l && !(*l & 0x80000000) && !strcmp((char *)b + *l + 2, fn)) || *t == (DWORD)real) {
                VirtualProtect(t, 4, PAGE_READWRITE, &o); *t = (DWORD)to; VirtualProtect(t, 4, o, &o); hit = 1; }
    }
    if (!hit) logmsg("could not hook %s", fn);
    return hit;
}

/* ------------------------------------------------------------------ exports */
static HMODULE real_ddraw(void)
{
    static HMODULE h; char p[MAX_PATH];
    if (!h) { GetSystemDirectoryA(p, MAX_PATH - 12); lstrcatA(p, "\\ddraw.dll"); h = LoadLibraryA(p); }
    return h;
}
static int from_game(void *ra)
{
    HMODULE m = NULL;
    GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, ra, &m);
    return m == g_exe;
}
/* The game's own import is pointed straight here.  Overlays (Steam's among them) hook the
   exported function, so a call that comes in that way no longer looks like the game's. */
static HRESULT WINAPI game_DirectDrawCreate(GUID *g, LPDIRECTDRAW *o, IUnknown *u)
{
    Obj *d; if (!g_patched) { apply_patches(); if (g_zoom_ok) layers_start(); english_start(); }
    d = calloc(1, sizeof *d); d->v = &g_dv; d->ref = 1; *o = (void *)d; return DD_OK;
}
static void hook_draw(void) { hook("DDRAW.dll", "DirectDrawCreate", game_DirectDrawCreate); }
HRESULT WINAPI my_DirectDrawCreate(GUID *g, LPDIRECTDRAW *o, IUnknown *u)
{
    HRESULT (WINAPI *f)(GUID *, LPDIRECTDRAW *, IUnknown *);
    if (g_active && g_wnd && from_game(__builtin_return_address(0))) return game_DirectDrawCreate(g, o, u);
    f = (void *)GetProcAddress(real_ddraw(), "DirectDrawCreate"); return f ? f(g, o, u) : DDERR_GENERIC;
}
#define FWD(name, args, call) HRESULT WINAPI my_##name args { HRESULT (WINAPI *f) args = (void *)GetProcAddress(real_ddraw(), #name); return f ? f call : E_FAIL; }
FWD(DirectDrawCreateEx, (void *a, void *b, void *c, void *d), (a, b, c, d))
FWD(DirectDrawCreateClipper, (DWORD a, void *b, void *c), (a, b, c))
FWD(DirectDrawEnumerateA, (void *a, void *b), (a, b))
FWD(DirectDrawEnumerateW, (void *a, void *b), (a, b))
FWD(DirectDrawEnumerateExA, (void *a, void *b, DWORD c), (a, b, c))
FWD(DirectDrawEnumerateExW, (void *a, void *b, DWORD c), (a, b, c))
FWD(DllGetClassObject, (void *a, void *b, void *c), (a, b, c))
HRESULT WINAPI my_DllCanUnloadNow(void) { return S_FALSE; }

/* ------------------------------------------------------------------ start */
static LONG WINAPI crash_note(EXCEPTION_POINTERS *e)   /* where a crash happened, for the log */
{
    static int n; DWORD *p = (DWORD *)e->ContextRecord->Esp; int i, k = 0; char b[400]; int l = 0;
    if (n++) return EXCEPTION_CONTINUE_SEARCH;
    for (i = 0; i < 400 && k < 24 && !IsBadReadPtr(p + i, 4); i++) if ((p[i] > 0x401000 && p[i] < 0x4d6000) || (p[i] >= (DWORD)g_self + 0x1000 && p[i] < (DWORD)g_self + 0x18000)) { l += _snprintf(b + l, sizeof b - l - 1, " %lx", p[i]); k++; }
    b[l] = 0; { char f[MAX_PATH + 32]; FILE *h; SYSTEMTIME t; GetLocalTime(&t); _snprintf(f, sizeof f, "%s\\San4Crash.log", g_dir); h = fopen(f, "a");      /* the log starts anew with the next game, this one stays */
      if (h) { fprintf(h, "%04d-%02d-%02d %02d:%02d crash %lx at %lx (add-on at %p), stack:%s\n", t.wYear, t.wMonth, t.wDay, t.wHour, t.wMinute, e->ExceptionRecord->ExceptionCode, e->ContextRecord->Eip, (void *)g_self, b); fclose(h); } }
    logmsg("crash %lx at %lx (add-on at %p), stack:%s", e->ExceptionRecord->ExceptionCode, e->ContextRecord->Eip, (void *)g_self, b);
    return EXCEPTION_CONTINUE_SEARCH;
}
BOOL WINAPI DllMain(HINSTANCE i, DWORD why, void *u)
{
    char *s; HMODULE us; BOOL (WINAPI *ctx)(void *); BOOL (WINAPI *aware)(void); HDC dc; int bpp;
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(i); g_self = i; g_exe = GetModuleHandleA(NULL);
    GetModuleFileNameA(i, g_dir, MAX_PATH); if ((s = strrchr(g_dir, '\\'))) *s = 0;
    {   /* only the English side's copy of the game (San4WPK_EN.exe): the Japanese original is never touched */
        char e[MAX_PATH], *n; GetModuleFileNameA(NULL, e, MAX_PATH); n = strrchr(e, '\\'); n = n ? n + 1 : e; CharLowerA(n);
        if (strncmp(n, "san4wpk_en", 10) || strstr(n, "launcher")) return TRUE;
        g_active = 1;
    }
    InitializeCriticalSection(&g_cs); g_ev = CreateEventA(NULL, FALSE, FALSE, NULL);
    logmsg("San4WPK English Enhanced Patch 1.0");
    us = GetModuleHandleA("user32");
    ctx = (void *)GetProcAddress(us, "SetProcessDpiAwarenessContext"); aware = (void *)GetProcAddress(us, "SetProcessDPIAware");
    if (!(ctx && ctx((void *)-4)) && aware) aware();
    g_autozoom = ini_get("AutoZoom", 1); g_uset = ini_get("Interface", 0); g_bset = ini_get("Battle", 0); g_dset = ini_get("Duel", 0); g_messages = ini_get("Messages", 1); g_canskip = ini_get("SkipDragons", 1); g_mode = ini_get("Mode", M_CRISP); if (g_mode < 0 || g_mode >= M_COUNT) g_mode = M_CRISP;
    /* Steam's installer sets the "256 colours" compatibility mode, which would reduce our output too */
    dc = GetDC(NULL); bpp = GetDeviceCaps(dc, BITSPIXEL) * GetDeviceCaps(dc, PLANES); ReleaseDC(NULL, dc);
    if (bpp <= 8) {
        ChangeDisplaySettingsA(NULL, 0);
        dc = GetDC(NULL); logmsg("256-colour compatibility mode is on: %d bit before, %d bit after leaving it", bpp, GetDeviceCaps(dc, BITSPIXEL)); ReleaseDC(NULL, dc);
    } else logmsg("desktop: %d bit", bpp);
    SetUnhandledExceptionFilter(crash_note);
    hook_draw();
    hook("USER32.dll", "CreateWindowExA", h_CreateWindowExA);
    hook("USER32.dll", "SetWindowPos", h_SetWindowPos);
    hook("USER32.dll", "MoveWindow", h_MoveWindow);
    hook("USER32.dll", "GetKeyState", h_GetKeyState);
    hook("USER32.dll", "ScreenToClient", h_ScreenToClient);
    hook("WINMM.dll", "mciSendCommandA", h_mciSendCommandA); hook("WINMM.dll", "mciGetDeviceIDA", h_mciGetDeviceIDA);
    hook("WINMM.dll", "waveOutOpen", h_waveOutOpen); hook("WINMM.dll", "waveOutPrepareHeader", h_waveOutPrepareHeader); hook("WINMM.dll", "waveOutUnprepareHeader", h_waveOutUnprepareHeader);
    hook("WINMM.dll", "waveOutWrite", h_waveOutWrite); hook("WINMM.dll", "waveOutReset", h_waveOutReset); hook("WINMM.dll", "waveOutClose", h_waveOutClose);
    if (!hook("WINMM.dll", "timeGetTime", h_timeGetTime)) logmsg("dragons cannot be skipped");
    hook("GDI32.dll", "GetDeviceCaps", h_GetDeviceCaps);
    hook("GDI32.dll", "GetSystemPaletteEntries", h_GetSystemPaletteEntries);
    return TRUE;
}
