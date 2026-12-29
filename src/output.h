/* ------------------------------------------------------------------ the way to the desktop
 * Everything is drawn into one picture of the window's inner size (the canvas).  It then goes to the
 * window through Direct3D (11, or 9 where that fails), about 60 times a second even when nothing changes: Steam's overlay and
 * the recorders of graphics drivers attach to Direct3D's Present and never see a program that copies
 * its picture with GDI.  Direct3D=0 in the settings, or a Direct3D that fails, brings back GDI; 2 is Direct3D 9.
 * Only the presenting thread uses this block, apart from out_stop. */
#include <d3d9.h>
#include <mmsystem.h>
static struct {
    volatile int on, stop, stopped; int api, fresh, all, paused, fails, told, w, h; LONG frames; RECT dirty; DWORD born; LARGE_INTEGER shown;
    HDC dc; HBITMAP bmp, old; uint32_t *px;
    IDirect3D9 *d3d; IDirect3DDevice9 *dev; IDirect3DTexture9 *sys, *tex; int tw, th;
} X;
static void e_gone(void);
static void out_textures_gone(void)
{
    if (X.tex) IDirect3DTexture9_Release(X.tex); if (X.sys) IDirect3DTexture9_Release(X.sys); X.tex = X.sys = NULL; X.tw = X.th = 0;
}
static void out_device_gone(void)
{
    e_gone(); out_textures_gone(); if (X.dev) IDirect3DDevice9_Release(X.dev); X.dev = NULL;
}
static void out_gdi(const char *why, HRESULT h)          /* give up on Direct3D for this session */
{
    logmsg("Direct3D: %s (%08lx), using GDI instead", why, h);
    out_device_gone(); if (X.d3d) IDirect3D9_Release(X.d3d); X.d3d = NULL; X.on = 0; mark(NULL);
}
static void out_params(D3DPRESENT_PARAMETERS *p)
{
    memset(p, 0, sizeof *p); p->Windowed = TRUE; p->SwapEffect = D3DSWAPEFFECT_DISCARD; p->hDeviceWindow = g_wnd; p->BackBufferCount = 1;
    p->BackBufferWidth = X.w; p->BackBufferHeight = X.h; p->BackBufferFormat = D3DFMT_X8R8G8B8; p->PresentationInterval = D3DPRESENT_INTERVAL_IMMEDIATE;
}
/* The device context to draw with: the canvas, or the window itself with GDI. */
static HDC out_dc(void)
{
    RECT c; BITMAPINFO bi; int w, h;
    if (!X.on) return GetDC(g_wnd);
    GetClientRect(g_wnd, &c); w = c.right < 1 ? 1 : c.right; h = c.bottom < 1 ? 1 : c.bottom;
    if (X.dc && w == X.w && h == X.h) return X.dc;
    if (X.dc) { SelectObject(X.dc, X.old); DeleteObject(X.bmp); DeleteDC(X.dc); X.dc = NULL; }
    memset(&bi, 0, sizeof bi); bi.bmiHeader.biSize = sizeof bi.bmiHeader; bi.bmiHeader.biWidth = w; bi.bmiHeader.biHeight = -h; bi.bmiHeader.biPlanes = 1; bi.bmiHeader.biBitCount = 32;
    X.dc = CreateCompatibleDC(NULL); X.bmp = CreateDIBSection(X.dc, &bi, DIB_RGB_COLORS, (void **)&X.px, NULL, 0);
    if (!X.bmp) { DeleteDC(X.dc); X.dc = NULL; out_gdi("no memory for the picture", 0); return GetDC(g_wnd); }
    X.old = SelectObject(X.dc, X.bmp); X.w = w; X.h = h; X.fresh = 1; mark(NULL);          /* not shown before all of it is drawn */
    return X.dc;
}
static void out_release(HDC dc) { if (dc != X.dc) ReleaseDC(g_wnd, dc); }
static void out_touch(const RECT *r)                     /* this part of the canvas changed; NULL: all of it is new */
{
    X.paused = 0; if (!r) { X.all = 1; X.fresh = 0; } else UnionRect(&X.dirty, &X.dirty, r);
}
static int out_ready(void)                               /* a working device and textures of the right size */
{
    D3DPRESENT_PARAMETERS p; HRESULT h; int i;
    if (!X.d3d) {
        IDirect3D9 *(WINAPI *make)(UINT) = NULL; HMODULE m = LoadLibraryA("d3d9.dll"); if (m) make = (void *)GetProcAddress(m, "Direct3DCreate9");
        if (!make || !(X.d3d = make(D3D_SDK_VERSION))) { out_gdi("not available", 0); return 0; }
    }
    if (X.dev && (h = IDirect3DDevice9_TestCooperativeLevel(X.dev)) != D3D_OK) {
        if (h == D3DERR_DEVICELOST) return 0;             /* locked screen and the like: wait */
        out_textures_gone(); out_params(&p);
        if (h != D3DERR_DEVICENOTRESET || FAILED(IDirect3DDevice9_Reset(X.dev, &p))) out_device_gone();
        X.all = 1;
    }
    if (!X.dev) {
        static const DWORD vp[2] = { D3DCREATE_HARDWARE_VERTEXPROCESSING, D3DCREATE_SOFTWARE_VERTEXPROCESSING };
        UINT a = 0, n = IDirect3D9_GetAdapterCount(X.d3d), k; HMONITOR mon = MonitorFromWindow(g_wnd, MONITOR_DEFAULTTONEAREST); D3DADAPTER_IDENTIFIER9 id;
        for (k = 0; k < n; k++) if (IDirect3D9_GetAdapterMonitor(X.d3d, k) == mon) a = k;
        for (i = 0, h = E_FAIL; i < 2 && FAILED(h); i++) { out_params(&p);
            h = IDirect3D9_CreateDevice(X.d3d, a, D3DDEVTYPE_HAL, g_wnd, vp[i] | D3DCREATE_FPU_PRESERVE | D3DCREATE_MULTITHREADED | D3DCREATE_NOWINDOWCHANGES, &p, &X.dev); }
        if (FAILED(h)) { X.dev = NULL; if (++X.fails > 20) out_gdi("no device", h); return 0; }
        X.all = 1;
        if (!X.born) { X.born = GetTickCount() | 1; if (SUCCEEDED(IDirect3D9_GetAdapterIdentifier(X.d3d, a, 0, &id))) logmsg("Direct3D 9 on %s, %dx%d", id.Description, X.w, X.h); }
        out_textures_gone();
    } else if (X.tw && (X.tw != X.w || X.th != X.h)) {
        out_textures_gone(); out_params(&p); h = IDirect3DDevice9_Reset(X.dev, &p); X.all = 1;
        if (FAILED(h)) { out_device_gone(); if (++X.fails > 20) out_gdi("no new size", h); return 0; }
    }
    if (!X.tex) {
        if (FAILED(h = IDirect3DDevice9_CreateTexture(X.dev, X.w, X.h, 1, 0, D3DFMT_X8R8G8B8, D3DPOOL_SYSTEMMEM, &X.sys, NULL)) ||
            FAILED(h = IDirect3DDevice9_CreateTexture(X.dev, X.w, X.h, 1, 0, D3DFMT_X8R8G8B8, D3DPOOL_DEFAULT, &X.tex, NULL))) {
            out_device_gone(); if (++X.fails > 20) out_gdi("no texture", h); return 0; }
        X.tw = X.w; X.th = X.h; X.all = 1;
    }
    return 1;
}
#include "output11.h"
static void out_modules(void)                            /* for the log: which of them came along */
{
    static const char *const m[][2] = { { "GameOverlayRenderer.dll", "Steam overlay" }, { "nvspcap.dll", "Nvidia capture" }, { "graphics-hook32.dll", "OBS game capture" }, { "RTSSHooks.dll", "RivaTuner" } }; int i;
    if (X.told || GetTickCount() - X.born < 8000) return;
    X.told = 1; for (i = 0; i < 4; i++) if (i < 2 || GetModuleHandleA(m[i][0])) logmsg("%s: %s", m[i][1], GetModuleHandleA(m[i][0]) ? "loaded in the game" : "not loaded in the game");
}
static void out_flip(void)                               /* canvas -> texture -> window */
{
    struct { float x, y, z, r, u, v; } q[4]; IDirect3DDevice9 *d; D3DLOCKED_RECT l; RECT c, r; HRESULT h; int y, i;
    if (!X.on || !X.dc || X.fresh || X.paused || IsIconic(g_wnd) || !IsWindowVisible(g_wnd)) return;
    QueryPerformanceCounter(&X.shown);
    GetClientRect(g_wnd, &c); if (c.right != X.w || c.bottom != X.h) { if (c.right > 0 && c.bottom > 0) mark(NULL); return; }
    if (X.api == 11) { e_flip(); if (X.api == 11) { out_modules(); return; } }
    if (!out_ready()) return;
    d = X.dev; SetRect(&c, 0, 0, X.w, X.h); r = X.dirty; if (X.all) r = c;
    if (IntersectRect(&r, &r, &c)) {
        GdiFlush();
        if (FAILED(h = IDirect3DTexture9_LockRect(X.sys, 0, &l, &r, 0))) { out_device_gone(); if (++X.fails > 20) out_gdi("no access", h); return; }
        for (y = r.top; y < r.bottom; y++) memcpy((char *)l.pBits + (y - r.top) * l.Pitch, X.px + y * X.w + r.left, (r.right - r.left) * 4);
        IDirect3DTexture9_UnlockRect(X.sys, 0);
        IDirect3DDevice9_UpdateTexture(d, (IDirect3DBaseTexture9 *)X.sys, (IDirect3DBaseTexture9 *)X.tex);
    }
    SetRectEmpty(&X.dirty); X.all = 0;
    for (i = 0; i < 4; i++) { q[i].x = (i & 1 ? X.w : 0) - .5f; q[i].y = (i & 2 ? X.h : 0) - .5f; q[i].z = 0; q[i].r = 1; q[i].u = i & 1; q[i].v = i >> 1; }
    IDirect3DDevice9_Clear(d, 0, NULL, D3DCLEAR_TARGET, 0, 1, 0);
    if (SUCCEEDED(IDirect3DDevice9_BeginScene(d))) {
        IDirect3DDevice9_SetRenderState(d, D3DRS_ZENABLE, FALSE); IDirect3DDevice9_SetRenderState(d, D3DRS_LIGHTING, FALSE); IDirect3DDevice9_SetRenderState(d, D3DRS_CULLMODE, D3DCULL_NONE);
        IDirect3DDevice9_SetRenderState(d, D3DRS_ALPHABLENDENABLE, FALSE); IDirect3DDevice9_SetRenderState(d, D3DRS_ALPHATESTENABLE, FALSE); IDirect3DDevice9_SetRenderState(d, D3DRS_SCISSORTESTENABLE, FALSE);
        IDirect3DDevice9_SetTextureStageState(d, 0, D3DTSS_COLOROP, D3DTOP_SELECTARG1); IDirect3DDevice9_SetTextureStageState(d, 0, D3DTSS_COLORARG1, D3DTA_TEXTURE);
        IDirect3DDevice9_SetSamplerState(d, 0, D3DSAMP_MINFILTER, D3DTEXF_POINT); IDirect3DDevice9_SetSamplerState(d, 0, D3DSAMP_MAGFILTER, D3DTEXF_POINT);
        IDirect3DDevice9_SetSamplerState(d, 0, D3DSAMP_ADDRESSU, D3DTADDRESS_CLAMP); IDirect3DDevice9_SetSamplerState(d, 0, D3DSAMP_ADDRESSV, D3DTADDRESS_CLAMP);
        IDirect3DDevice9_SetVertexShader(d, NULL); IDirect3DDevice9_SetPixelShader(d, NULL);
        IDirect3DDevice9_SetTexture(d, 0, (IDirect3DBaseTexture9 *)X.tex); IDirect3DDevice9_SetFVF(d, D3DFVF_XYZRHW | D3DFVF_TEX1);
        IDirect3DDevice9_DrawPrimitiveUP(d, D3DPT_TRIANGLESTRIP, 2, q, sizeof q[0]);
        IDirect3DDevice9_EndScene(d);
    }
    h = IDirect3DDevice9_Present(d, NULL, NULL, NULL, NULL); if (SUCCEEDED(h)) { X.fails = 0; X.frames++; }   /* a lost device is dealt with next time */
    out_modules();
}
static DWORD out_wait(void)                              /* how long the presenting thread may sleep, in milliseconds */
{
    static LARGE_INTEGER f; LARGE_INTEGER n; double left;
    if (!X.on) return g_label_end ? 100 : INFINITE;
    if (IsIconic(g_wnd) || X.paused) return 100;
    if (!f.QuadPart) QueryPerformanceFrequency(&f);
    QueryPerformanceCounter(&n); left = 1000 / 60. - (double)(n.QuadPart - X.shown.QuadPart) * 1000 / f.QuadPart;       /* since the last picture */
    return left > 0 && left < 17 ? (DWORD)(left + .5) : 0;
}
static void out_stop(void)                               /* the window goes away: end Direct3D first, but never hang on it */
{
    DWORD t = GetTickCount(); MSG m;
    if (!X.on) return;
    X.stop = 1; SetEvent(g_ev);
    while (!X.stopped && GetTickCount() - t < 1000) { PeekMessageA(&m, NULL, 0, 0, PM_NOREMOVE | PM_QS_SENDMESSAGE); Sleep(2); }
}
/* Steam puts its overlay into the program that it starts, here the launcher, but it does not reach the game
 * that the launcher starts.  So fetch it from Steam's own folder, before the window and Direct3D exist. */
static void steam_overlay(void)
{
    char id[32], p[MAX_PATH + 40]; DWORD n = MAX_PATH; HKEY k; LONG e; HMODULE m;
    if (!ini_get("Direct3D", 1) || !ini_get("SteamOverlay", 1)) return;
    if (GetModuleHandleA("GameOverlayRenderer.dll")) { logmsg("Steam overlay: came with the game"); return; }
    if (!GetEnvironmentVariableA("SteamOverlayGameId", id, sizeof id) && !GetEnvironmentVariableA("SteamGameId", id, sizeof id)) { logmsg("Steam overlay: not started by Steam"); return; }
    if (RegOpenKeyExA(HKEY_CURRENT_USER, "Software\\Valve\\Steam", 0, KEY_READ, &k)) { logmsg("Steam overlay: Steam not found"); return; }
    e = RegQueryValueExA(k, "SteamPath", NULL, NULL, (BYTE *)p, &n); RegCloseKey(k); if (e || !n) { logmsg("Steam overlay: Steam's folder not found"); return; }
    p[n < MAX_PATH ? n : MAX_PATH - 1] = 0; for (n = 0; p[n]; n++) if (p[n] == '/') p[n] = '\\';
    lstrcatA(p, "\\GameOverlayRenderer.dll"); m = LoadLibraryA(p); logmsg("Steam overlay: %s for game %s (%lu)", m ? "loaded" : "could not be loaded", id, m ? 0 : GetLastError());
}
