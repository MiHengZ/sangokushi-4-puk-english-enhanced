/* Window layouts for English: the game measures text as (number of characters) x 8 pixels. */
static int cells(const char *s) { return (text_w(s) + 7) / 8; }
static int __cdecl len_px(const char *s) { return text_w(s); }
static int __cdecl len_cells(const char *s) { return cells(s); }
static BYTE __cdecl box_cells(int *lines, const char *s)   /* 0x483238: lines and widest line of a text */
{
    char b[600]; int n = 0, w = 0; *lines = 1;
    for (;; s++) {
        if (*s == 10 || !*s) { b[n] = 0; if (cells(b) > w) w = cells(b); n = 0; if (!*s) break; ++*lines; }
        else if (n < 599) b[n++] = *s;
    }
    return w;
}
static int __cdecl menu_px(const char *s)                  /* centring in a menu; tables (wide gaps) all start at the left */
{
    int bp = *(int *)__builtin_frame_address(0), o = I(bp - 0x5c); while (*s == ' ') s++;
    return strstr(s, "   ") && strstr(s, "   ")[strspn(strstr(s, "   "), " ")] ? I(o + 0xbc) - 8 : text_w(s);
}
static void px_call(DWORD at, void *f)                     /* call strlen; add esp,4; ...; shl eax,3 */
{
    int i; poke_call(at, f);
    for (i = 5; i < 20; i++) if (((BYTE *)at)[i] == 0xc1 && ((BYTE *)at)[i + 1] == 0xe0 && ((BYTE *)at)[i + 2] == 3) { BYTE z = 0; poke(at + i + 2, &z, 1); return; }
    logmsg("layout: no width at %lx", at);
}
static void b1(DWORD at, int old, int new) { BYTE v = new; if (*(BYTE *)at != old) logmsg("layout: %lx is %x", at, *(BYTE *)at); else poke(at, &v, 1); }
static void d4(DWORD at, DWORD old, DWORD new) { if (*(DWORD *)at != old) logmsg("layout: %lx is %lx", at, *(DWORD *)at); else poke(at, &new, 4); }
/* the painted box for "city, ruler" above the small map is made 56 pixels wider: its right edge moves, one column of its inside is repeated */
static void THIS choice_map(int o)
{
    int x, y, i, k, r[4]; FN(void (THIS *)(int), 0x4a9279)(o);
    x = I(o + 0x62 + 0x18) + I(o + 0x1af) + 0x29; y = I(o + 0x62 + 0x1c) + I(o + 0x1b3) + 10;
    if (x < 0 || y < 4 || x + 180 > I(0x57828c)) return;
    if (!FN(int (__cdecl *)(void), 0x4347e7)()) return;
    for (i = y - 4; i < y + 20; i++) for (k = 0; k < 2; k++) {
        BYTE *p = FN(BYTE *(__cdecl *)(int, int), k ? 0x434db6 : 0x434d9c)(x + 104, i), *q = p; int c = p[-1], j; for (j = 7; j >= 0; j--) q[j + 56] = p[j]; memset(q, c, 56);
    }
    FN(void (__cdecl *)(void), 0x434885)();
    r[0] = x; r[1] = y - 4; r[2] = x + 170; r[3] = y + 20; FN(void (__cdecl *)(int *), 0x434bf6)(r);
}
static void THIS choice_clear(int w, int x, int y, int cx, int cy, int a, int b) { FN(void (THIS *)(int, int, int, int, int, int, int), 0x424467)(w, x, y, 160, cy, a, b); }
/* an empty place gets the pattern back, in line with the one around it (the game starts it at the window's corner) */
static void THIS choice_wipe(int c, int x, int y, int w, int h, int f, int b, int k) { FN(void (THIS *)(int, int, int, int, int, int, int, int), 0x4249c7)(0x57f340, x + I(c + 0x18), y + I(c + 0x1c), w, h, f, b, k); }
static int __cdecl choice_face(int c, int x, int y, int who, int kind) { return FN(int (__cdecl *)(int, int, int, int, int), 0x48558e)(c, x + 8, y, who, kind); }
static void layout_ruler_choice(void)                      /* portraits 112 pixels apart (80), name buttons 94 wide (68), portraits in the middle above them */
{
    d4(0x4a94d2, 0x50, 0x70); b1(0x4a94f4, 0x50, 0x70); b1(0x4a9741, 0x50, 0x70); b1(0x4a9707, 0x44, 0x5e);
    b1(0x4a90fb, 4, -8 + 4); b1(0x4a9116, 4, -8 + 4); b1(0x4a9aa9, 4, -8 + 4); poke_call(0x4a9172, choice_face); b1(0x4a935d, 0x50, 0x70); poke_call(0x4a9372, choice_wipe);
    b1(0x4a983e, 0x28, 0x34); b1(0x4a9846, 0x38, 0x44); b1(0x4a9852, 0x28, 0x34);   /* OK, Next, Cancel */
    d4(0x4a8c33, 0xe4, 0xf0); d4(0x4a8c4b, 0xe2, 0xee); d4(0x4a8c68, 0xed, 0xf9); d4(0x4a8c6f, 0xed, 0xf9); d4(0x4a8c88, 0xed, 0xf9); b1(0x4a8c47, 1, 9);   /* scenario name: wider, one colour */
    poke_call(0x4aa18d, choice_clear); b1(0x4aa236, 0x49, 0x71); { static char f[] = "%s", *name = f; poke(0x4aa21a, &name, 4); }     /* not const: the game writes into format texts */
    { DWORD a; for (a = 0x4a93fc; a < 0x4a9470; a++) if (*(BYTE *)a == 0xe8 && a + 5 + *(int *)(a + 1) == 0x4a9279) poke_call(a, choice_map); }
    d4(0x4a8daf, 0x14b, 0x160);                            /* number of chosen rulers */
}
/* ---- entering a name: letters instead of kana, by mouse or keyboard.  Family name 8 letters, given name 9 */
static const char g_board[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZ'-. abcdefghijklmnopqrstuvwxyz";
static int g_edit, g_rank;                                 /* g_rank: the window names a rank, letters only */
#define IS_AZ(c) (((c) | 32) >= 'a' && ((c) | 32) <= 'z')
static unsigned THIS board_cell(int o, int x, int y, unsigned n)
{
    int c = (n &= 255) < sizeof g_board - 1 ? g_board[n] : ' ', i, l; BYTE b[32]; if (g_rank && !IS_AZ(c)) c = ' '; l = (16 - glyph_w(c)) / 2;
    for (i = 0; i < 16; i++) { unsigned v = g_font[c - 32].r[i] >> l; b[2 * i] = v >> 8; b[2 * i + 1] = v; }
    FN(void (THIS *)(int, int, int, int, int, int, const BYTE *), 0x4246f3)(o + 0x62, x + n % 10 * 24, y + n / 10 * 24, 16, 16, 0x40f, b); return c;
}
static void edit_event(int code) { if (g_edit) { I(0x4e0ee0) = code; if (code == 0xffff) I(0x4e0edc) = 1; PostMessageA(g_wnd, WM_MOUSEMOVE, 0, 0); } }
static int edit_key(UINT m, WPARAM k)                      /* 1: the key was ours */
{
    const char *p; if (!g_edit) return 0;
    if (m == WM_KEYDOWN) { if (k == VK_LEFT) edit_event(2); else if (k == VK_RIGHT) edit_event(3); else if (k == VK_ESCAPE) edit_event(0xffff); else return k >= '0' && k <= 'Z'; return 1; }
    if (k == 13) edit_event(0); else if (k == 8) edit_event(1); else if (k < 127 && k >= 32 && (p = strchr(g_board, (int)k))) edit_event(p - g_board + 10);
    return 1;
}
static void rank_caps(char *s) { int i; for (i = 0; s[i]; i++) if (IS_AZ(s[i])) s[i] = i && s[i - 1] != ' ' ? s[i] | 32 : s[i] & ~32; }
static int edit(char *out, int max, int wx, int wy)
{
    char o[2048], s[16], b[16]; int w = (int)o + 0x62, pos = 0, r; memset(o, 0, sizeof o); memset(s, 0, sizeof s);
    FN(void (THIS *)(char *), 0x489c70)(o); I(0x57f3c4) = 1; I(0x57f3bc) = 0;
    FN(void (THIS *)(char *, int, int), 0x4a71a7)(o, wx, wy); g_edit = 1;
    for (;;) {
        FN(void (THIS *)(int, int, int), 0x4243e6)(w, 0xf, I(0x4e9bc0)); FN(void (THIS *)(int, int), 0x42442b)(w, 0);
        FN(void (THIS *)(int, int, int, int, int, int, int, int), 0x4249c7)(w, 0x58, 0xc, 0x70, 0x10, I(0x4e9bc4), I(0x4e9bc0), 0);
        FN(void (THIS *)(int, int), 0x42442b)(w, 4);
        memcpy(b, s, 16); b[pos] = 0; if (pos < max) FN(void (__cdecl *)(int, int, int, const char *), 0x424380)(w, 0x58 + text_w(b), 0xc, "_");
        FN(void (THIS *)(char *, const char *), 0x4a7246)(o, s);
        r = FN(int (__cdecl *)(void), 0x41373f)();
        if (r == 0xffff) break;
        if (r == 0) {
            if (*s && g_rank) {                            /* the game's own question */
                int yes, n = strlen(s); while (n && s[n - 1] == ' ') s[--n] = 0; if (pos > n) pos = n; if (!n) continue;
                I(0x57f3bc) = 1; g_edit = 0; FN(void (__cdecl *)(char *, ...), 0x49a8b5)((char *)I(0x4888c5), s); yes = FN(int (__cdecl *)(char *), 0x4158f0)((char *)0x57c470); I(0x57f3bc) = 0; g_edit = 1; if (!yes) continue;
            }
            if (*s) { r = 1; break; }
        }
        else if (r == 1) { if (pos) { memmove(s + pos - 1, s + pos, 15 - pos); pos--; } }
        else if (r == 2) { if (pos) pos--; }
        else if (r == 3) { if (s[pos]) pos++; }
        else if (r >= 10 && r < 10 + (int)sizeof g_board - 1 && (int)strlen(s) < max && (pos || g_board[r - 10] != ' ') && (!g_rank || IS_AZ(g_board[r - 10]) || g_board[r - 10] == ' ')) { memmove(s + pos + 1, s + pos, 14 - pos); s[pos++] = g_board[r - 10]; }
        if (g_rank) rank_caps(s);
    }
    g_edit = 0; FN(void (THIS *)(char *), 0x4a7228)(o); FN(void (THIS *)(char *), 0x489c90)(o);
    if (r == 0xffff) return 0; for (pos = strlen(s); pos && s[pos - 1] == ' '; ) s[--pos] = 0; strcpy(out, s); return 1;
}
static int __cdecl edit_family(char *s) { return edit(s, 8, 0x140, 0x98); }
static int __cdecl edit_given(char *s) { return edit(s, 9, 0x140, 0x98); }
/* "Name": the rank of a general.  The save has 4 letters and a 0 for it (two Chinese characters).  Up to 4 letters are kept as
   they are; 5 to 7 are packed into two Chinese characters and one more letter in place of the 0, which Japanese names never
   use.  In the Japanese version such a rank reads as those characters, the save itself stays good. */
#define R_LAST 155
static int rank_last(int i) { int c; for (c = 0x21; c < 0xe0; c++) if (c != '%' && c != '\\' && (c < 0x7f || c > 0xa0) && !i--) return c; return 0; }
static void rank_pack(const char *s, BYTE *b)
{
    int n = strlen(s), i, k, c; unsigned long long v = 0, base = 0, p = 1; memset(b, 0, 5); if (n <= 4) { memcpy(b, s, n); return; }
    for (i = 0; i < 5; i++) p *= 27; for (i = 5; i < n; i++) { base += p; p *= 27; }
    for (i = 0; i < n; i++) v = v * 27 + (s[i] == ' ' ? 0 : (s[i] & 31));
    v += base; b[4] = rank_last(v % R_LAST); v /= R_LAST;
    for (k = 2; k >= 0; k -= 2) { c = v % 8836; v /= 8836; i = c / 188; b[k] = i < 31 ? 0x81 + i : 0xe0 + i - 31; i = c % 188 + 0x40; b[k + 1] = i >= 0x7f ? i + 1 : i; }
}
static char *rank_text(const BYTE *b, char *s)
{
    int n, i, k; unsigned long long v = 0, p = 1; memcpy(s, b, 5); if (!b[0] || !b[4]) return s;
    for (k = 0; k < 4; k += 2) v = v * 8836 + (b[k] < 0xe0 ? b[k] - 0x81 : b[k] - 0xe0 + 31) * 188 + b[k + 1] - 0x40 - (b[k + 1] > 0x7f);
    for (i = 0; i < R_LAST && rank_last(i) != b[4]; i++) ; v = v * R_LAST + i;
    for (i = 0; i < 5; i++) p *= 27; for (n = 5; n < 7 && v >= p; n++) { v -= p; p *= 27; }
    for (s[n] = 0, i = n - 1; i >= 0; i--) { s[i] = v % 27 ? 'a' + v % 27 - 1 : ' '; v /= 27; }
    rank_caps(s); return s;
}
static char *__cdecl rank_name(int i) { static char t[4][12]; static int k; k = (k + 1) & 3; return rank_text(FN(BYTE *(__cdecl *)(int), 0x402f9b)(i) + 8, t[k]); }
static char *__cdecl rank_enter(void)
{
    static BYTE b[8]; char s[16]; int ok; g_rank = 1;
    ok = edit(s, 7, I(0x57b240) + (I(0x57b248) - 0x100) / 2, I(0x57b244) + (I(0x57b24c) - 0xe8) / 2); g_rank = 0; if (!ok) return NULL; rank_pack(s, b); return (char *)b;
}
static void plain_size(int w, int h)
{
    set_screen(w, h); FN(void (__cdecl *)(int), 0x4a5d60)(1); EnterCriticalSection(&g_cs); g_sw = w; g_sh = h; LeaveCriticalSection(&g_cs); mark(NULL);
}
static void (__cdecl *create_old)(void);
static void __cdecl create_officers(void)                  /* its windows are made for 640 x 480: that size, in the middle of the menu picture */
{
    int w = I(0x57b684), h = I(0x57bce0); plain_size(640, 480); create_old(); plain_size(w, h);
}
static void layout_names(void)
{
    create_old = keep_start(0x4a5a38, 6); poke_jmp(0x4a5a38, create_officers);
    b1(0x4a1426, 0x26, 0x3c); b1(0x4a145b, 0x3c, 0x26); b1(0x4a080d, 0x28, 0x34); d4(0x4ecc88, 192, 180);
    poke_jmp(0x4a64b7, board_cell); poke_jmp(0x4a737f, edit_family); poke_jmp(0x4a7691, edit_given); poke_jmp(0x4886f1, rank_enter); poke_jmp(0x403bc8, rank_name);
    b1(0x4a6990, 12, 6); b1(0x4a6ae7, 12, 6);                                   /* no kanji/kana/symbol buttons */
    d4(0x4a68e9, 0xe8, 0xd0); d4(0x4a6a91, 0xe8, 0xd0);
    {   BYTE sp[15] = { 0xc7, 0x05, 0xe0, 0x0e, 0x4e, 0, 39, 0, 0, 0, 0xe9 };   /* "Next page" becomes "Space" */
        *(DWORD *)(sp + 11) = 0x4a7122 - 0x4a6ebd; poke(0x4a6eae, sp, 15); }
    b1(0x416c0b, 0x28, 0x34); b1(0x416c0f, 0x60, 0x54);    /* number window: Cancel */
    d4(0x4a1960, 0x3c, 0x26); d4(0x4a1969, 0x26, 0x3c);    /* family name first, given name below */
}
/* ---- lists of officers, cities and rulers: column widths and headings.  '>' = over a number, ends at pixel 25 */
typedef struct { int w; const char *t; } Col;
static const Col g_col_officer[45] = {
    {104,"Name"},{80,"City"},{104,"Ruler"},{72,"Status"},{32,"Age"},{32,"Svc"},{88,"Action"},{64,"Task"},{32,">LOY"},{40,">LDR"},{40,">STR"},{40,">INT"},{40,">POL"},{40,">CHR"},
    {40,">Com-\n>pat."},{40,"Duty"},{40,"Am-\nbition"},{40,"Calm"},{40,"Brave"},{40,"War-\nlike"},{40,"Life"},
    {40,"Diplo-\nmacy"},{40,"Info"},{40,"Re-\ncruit"},{40,"Build"},{40,"Sub-\nvert"},{40,"Incite"},{40,"Ru-\nmor"},{40,"Arson"},{40,"Spy"},{40,"Inf."},{40,"Cav."},{40,"Bow"},{40,"Naval"},
    {40,"Fire"},{40,"Rocks"},{40,"In-\nfight"},{40,"Wea-\nther"},{40,"Wind"},{40,"Con-\nfuse"},{40,"Chain"},{40,"Light-\nning"},{40,"Re-\npair"},{40,"Jeer"},{40,"False\nRpt"} };
static const Col g_col_city[25] = {
    {80,"City"},{104,"Province"},{104,"Ruler"},{104,"Prefect"},{64,"Rule"},{64,"Population"},{32,">LOY"},{48,"  Gold"},{48,"  Food"},{40,"Farm"},{40,"Flood"},{40,"Com-\nmerce"},{40,"Tech"},
    {40,"Offi-\ncers"},{40,"Cap-\ntives"},{40,"Free"},{40,"Mo-\nrale"},{40,"Trai-\nning"},{48,"Troops"},{48,"Horses"},{48,"Cross-\nbow"},{48,"Strong\nXbow"},{48,"Repeat\nXbow"},{48,"Cata-\npult"},{40,"Ram"} };
static const Col g_col_ruler[7] = { {104,"Name"},{80,"City"},{40,"Cities"},{40,"Offi-\ncers"},{40,"Adja-\ncent"},{88,"Alliance"},{40,"Hosti-\nlity"} };
static void THIS list_head(int o, int x, int y, int n)
{
    int h = I(o + 0xee); const Col *c = h == 0x4e7d1c ? g_col_officer : h == 0x4e7b14 ? g_col_city : g_col_ruler; const char *t = c[n].t; char b[24]; int k, two = strchr(t, 10) != NULL, r;
    int over = 0, i, w = 0, m = 0; for (i = 0; t[i]; i += k + (t[i + k] == 10)) { for (k = 0; t[i + k] && t[i + k] != 10; k++) b[k] = t[i + k]; b[k] = 0; w = text_w(b); if (w > m) m = w; }
    over = n ? x + m - I(o + 0xba) : 0; if (over < 0) over = 0; if (over > 6) over = 6; y += two ? 1 : 12;         /* the last one on show may be a little cut */
    for (;;) {
        r = *t == '>'; t += r; for (k = 0; t[k] && t[k] != 10 && k < 23; k++) b[k] = t[k]; b[k] = 0;
        FN(void (THIS *)(int, int, int, const char *), 0x42431f)(o + 0x62, r ? x + 25 - text_w(b) : x - over, y, b);
        if (!t[k]) break; t += k + 1; y += 15;
    }
}
static int g_lists[8], g_list_n;
static int names_wide(void)
{   /* long names among the officers added to the game: wider name columns */
    int k; for (k = 284; k <= 400; k++) { const char *s = officer_old(k); if ((BYTE)*s > ' ' && text_w(officer_code(k)) > 98) return 1; } return 0;
}
static int THIS list_setup(int o, int a, int b, int c, int d, int e, int f, int g, int h, int i, int j)
{
    int w = names_wide() ? 136 : 104;
    poke(0x4e7c68, &w, 4); poke(0x4e7c70, &w, 4); poke(0x4e7ab8, &w, 4); poke(0x4e7abc, &w, 4); poke(0x4e7a78, &w, 4);
    if (g_list_n < 8) g_lists[g_list_n++] = o;
    return FN(int (THIS *)(int, int, int, int, int, int, int, int, int, int, int), 0x4746f6)(o, a, b, c, d, e, f, g, h, i, j);
}
static void list_size(int o, int *r, int *want, int *z, int first)      /* in the menus outside the map: in the middle, short ones beside the small map */
{
    FN(void (THIS *)(int, int *, int *, int *), 0x4768ad)(o, r, want, z);
    if (g_plain && first) { int w = I(0x57b684), m = (w - 960) / 2 + 390; r[0] = (w - r[2]) / 2; r[1] = (I(0x57bce0) - r[3]) / 2; if (w > 800 && r[0] < m && r[2] < 300) r[0] = m; r[0] &= ~7; }
}
static void THIS list_inside(int o, int x, int y, int w, int h)      /* the list in the army window: clear of the frame */
{
    FN(void (THIS *)(int, int, int, int, int), 0x473fdc)(o, x, y, w, h); if (!I(o + 0xb2)) { I(o + 0xb2) += 5; I(o + 0xb6) += 5; I(o + 0xba) -= 4; }
}
static void THIS list_open(int o, int *r, int *want, int *z) { list_size(o, r, want, z, 1); }
static void THIS list_move(int o, int *r, int *want, int *z) { list_size(o, r, want, z, 0); }
/* ---- smooth scrolling in lists: all rows needed are drawn into one long strip, which slides under the list's frame.
 *      Table: first row on show +0xca, rows on show +0xd2, all rows +0xda, scroll bar +0x9a */
#define ROW 20
static struct { int o, x, y, w, h; BYTE *have; } g_st;
static void strip_rows(double p)
{
    int r, i, a = (int)(p / ROW), n = I(g_st.o + 0xda); Surf *s = WINS;
    for (r = a < 0 ? 0 : a; r <= a + g_st.h / ROW && r < n; r++) if (!g_st.have[r]) {
        FN(void (THIS *)(int, int, int, int), 0x4734af)(g_st.o, r, 0, 0); GdiFlush();
        for (i = 0; i < ROW; i++) memcpy(g_sp.px + (r * ROW + i) * g_st.w, s->px + (g_st.y + i) * s->pitch + g_st.x, g_st.w);
        g_st.have[r] = 1;
    }
}
static void strip_begin(int o)
{
    int n = I(o + 0xda), x = I(o + 0x62 + 0x18) + I(o + 0xb2), y = I(o + 0x62 + 0x1c) + I(o + 0xc2); BYTE *b; double k;
    g_st.o = o; g_st.x = x; g_st.y = y; g_st.w = I(o + 0xba) - I(o + 0xb2); g_st.h = I(o + 0xd2) * ROW; g_st.have = calloc(n + 1, 1);
    FN(void (THIS *)(int, int), 0x48c107)(0x57fa58, 0); compose(); k = ui_scale();
    b = malloc(n * ROW * g_st.w + 1); memset(b, I(0x4e9bc0) & 15, n * ROW * g_st.w);
    EnterCriticalSection(&g_cs); free(g_sp.px); g_sp.px = b; g_sp.w = g_st.w; g_sp.h = I(o + 0xc6) - I(o + 0xc2) < g_st.h ? I(o + 0xc6) - I(o + 0xc2) : g_st.h; g_sp.rows = n * ROW; g_sp.key = -1; g_sp.off = I(o + 0xca) * ROW;
    if (g_two == 2) { Win *w = battle_window(o); if (w) { x += w->ux - w->x; y += w->uy - w->y; } }
    if (g_two) { g_sp.x = x * g_us / 100; g_sp.y = y * g_us / 100; } else { RECT v; view_rect(&v); g_sp.x = v.left + (int)((x - g_part.left) * k); g_sp.y = v.top + (int)((y - g_part.top) * k); }
    LeaveCriticalSection(&g_cs); strip_rows(g_sp.off); g_sp.on = 1;
    if (!g_shown) g_shown = CreateEventA(NULL, FALSE, FALSE, NULL);
}
static void strip_show(double p) { strip_rows(p); EnterCriticalSection(&g_cs); g_sp.off = p; LeaveCriticalSection(&g_cs); ResetEvent(g_shown); SetEvent(g_ev); WaitForSingleObject(g_shown, 40); Sleep(1); }
static void bar_draw(int bar, double p, int n, int page)     /* the slider, also between two rows */
{
    int f[5], i; for (i = 0; i < 5; i++) f[i] = I(bar + 0x1d + 4 * i);
    I(bar + 0x1d) = 0; I(bar + 0x21) = I(bar + 0x2d) = n * 64; I(bar + 0x29) = page * 64; I(bar + 0x25) = (int)(p / ROW * 64);
    FN(void (__cdecl *)(void), 0x4255e9)(); FN(void (__cdecl *)(int, int), 0x49f195)(bar, 0);
    for (i = 0; i < 5; i++) I(bar + 0x1d + 4 * i) = f[i];
}
static void strip_glide(double p, int to)                    /* on to a full row; the mouse wheel can add to it */
{
    LARGE_INTEGER a, b, f; MSG m; int max = I(g_st.o + 0xda) - I(g_st.o + 0xd2); double dt, d; int held = 0; QueryPerformanceFrequency(&f); QueryPerformanceCounter(&a);
    for (;;) {
        while (PeekMessageA(&m, g_wnd, 0x20a, 0x20a, PM_REMOVE)) to += (short)HIWORD(m.wParam) > 0 ? -3 : 3;
        while (PeekMessageA(&m, g_wnd, WM_KEYDOWN, WM_CHAR, PM_REMOVE)) ;
        { int kx, ky; if (pan_keys(&kx, &ky) && ky) { held = 1; to = (int)floor(p / ROW + .5) + 2 * ky; } else if (held) { held = 0; to = (int)(p / ROW + (to * ROW > p ? .999 : 0)); } }       /* W and S: on while the key is down, then to the next row */
        if (to > max) to = max; if (to < 0) to = 0;
        QueryPerformanceCounter(&b); dt = (double)(b.QuadPart - a.QuadPart) / f.QuadPart; a = b; if (dt > .05) dt = .05;
        d = (to * ROW - p) * (1 - exp(-dt * 16)); if (fabs(d) < 50 * dt) d = to * ROW > p ? 50 * dt : -50 * dt;
        if (fabs(to * ROW - p) <= fabs(d) || fabs(to * ROW - p) < .4) break;
        p += d; if (I(g_st.o + 0x9a)) { bar_draw(I(g_st.o + 0x9a), p, I(g_st.o + 0xda), I(g_st.o + 0xd2)); compose(); } strip_show(p);
    }
    g_hold = 1; I(g_st.o + 0xca) = to; if (I(g_st.o + 0x9a)) { FN(void (THIS *)(int, int), 0x478ba0)(I(g_st.o + 0x9a), to); bar_draw(I(g_st.o + 0x9a), to * ROW, I(g_st.o + 0xda), I(g_st.o + 0xd2)); }
    FN(void (THIS *)(int), 0x4736bc)(g_st.o); compose(); g_hold = 0; free(g_st.have); g_st.have = NULL; drop(); FN(void (THIS *)(int), 0x48c0f7)(0x57fa58);
}
static int scrolls(int o) { return I(o + 0xda) > I(o + 0xd2) && I(o + 0xd2) > 0; }
static void THIS list_scroll(int o, short *e)                /* arrows and page areas of the scroll bars */
{
    int c = e[0] == 1 ? (WORD)e[1] : 0, to = I(o + 0xca), bar = I(o + 0x9a);
    if (!scrolls(o) || c < 0xf00b || c > 0xf011 || c == 0xf00e || c == 0xf00f) { FN(void (THIS *)(int, short *), 0x4754c6)(o, e); return; }
    if (c == 0xf00c) to++; else if (c == 0xf00d) to--; else to = FN(int (THIS *)(int), 0x478c10)(bar);
    e[0] = 0; strip_begin(o); strip_glide(I(o + 0xca) * ROW, to);
}
#define HELD (GetAsyncKeyState(GetSystemMetrics(SM_SWAPBUTTON) ? VK_RBUTTON : VK_LBUTTON) < 0)
static void column_drag(int o, int bar, short *e)            /* the lower slider: whole columns, at once */
{
    int c, range = I(bar + 0x2d) - I(bar + 0x29), travel = I(bar + 8 + 8) - 48, p0 = I(bar + 0x25), low = I(bar + 0x1d); double p, k = ui_scale(); POINT a, m; MSG msg;
    if (travel < 1) travel = 1; GetCursorPos(&a); SetCapture(g_wnd); FN(void (THIS *)(int, int), 0x48c107)(0x57fa58, 0);
    for (;;) {
        int held = HELD; while (PeekMessageA(&msg, NULL, WM_MOUSEFIRST, WM_MOUSELAST, PM_REMOVE)) ;
        GetCursorPos(&m); p = p0 + (m.x - a.x) / k / travel * range; if (p < low) p = low; if (p > low + range) p = low + range;
        c = FN(int (THIS *)(int, int), 0x472fa8)(o, (int)(p + .5)); I(bar + 0x25) = held ? (int)(p + .5) : FN(int (THIS *)(int, int), 0x472f40)(o, c);
        g_hold = 1; if (c != I(o + 0xce)) { I(o + 0xce) = c; FN(void (THIS *)(int), 0x4736bc)(o); }
        FN(void (__cdecl *)(void), 0x4255e9)(); FN(void (__cdecl *)(int, int), 0x49f195)(bar, 1); compose(); g_hold = 0; if (!held) break; Sleep(8);
    }
    ReleaseCapture(); FN(void (THIS *)(int), 0x48c0f7)(0x57fa58); e[1] = -1;
}
static void __cdecl bar_drag(int bar, int flat, int win, short *e)     /* the slider: the list follows at once */
{
    int o = 0, i, max, n; double p, p0, k, travel; POINT a, m; MSG msg;
    for (i = 0; i < g_list_n; i++) if (I(g_lists[i] + 0x9a) == bar) o = g_lists[i];
    if (o || !flat) ; else for (i = 0; i < g_list_n; i++) if (I(g_lists[i] + 0x9e) == bar) { column_drag(g_lists[i], bar, e); return; }
    if (!o || flat || !scrolls(o)) { FN(void (__cdecl *)(int, int, int, short *), 0x49f55b)(bar, flat, win, e); return; }
    n = I(o + 0xda); max = n - I(o + 0xd2); travel = I(bar + 8 + 12) - 48; if (travel < 1) travel = 1;
    strip_begin(o); p = p0 = I(o + 0xca) * ROW; k = ui_scale(); GetCursorPos(&a); SetCapture(g_wnd);
    while (HELD) {
        while (PeekMessageA(&msg, NULL, WM_MOUSEFIRST, WM_MOUSELAST, PM_REMOVE)) ;
        GetCursorPos(&m); p = p0 + (m.y - a.y) / k / travel * max * ROW; if (p < 0) p = 0; if (p > max * ROW) p = max * ROW;
        bar_draw(bar, p, n, I(o + 0xd2)); compose(); strip_show(p);
    }
    ReleaseCapture(); strip_glide(p, (int)(p / ROW + .5)); e[1] = -1;
}
/* the list that the wheel and the keys work on: the window on top, or one built into it (army window) */
static int list_on_top(int mouse)
{
    int o, w, top = I(0x57fa54), x, y, cx, cy; POINT p; if (!g_list_n || g_waits < 1 || g_sp.on || (I(0x579a88) & 0x10000) || !top) return 0;
    o = g_lists[g_list_n - 1]; for (w = top; w; w = I(w + 0x26)) if (w == o && w != top) return 0;
    if (!mouse) return o;
    x = I(o + 0x62 + 0x18); y = I(o + 0x62 + 0x1c); cx = I(o + 16); cy = I(o + 20);
    GetCursorPos(&p); h_ScreenToClient(g_wnd, &p); return p.x >= x && p.y >= y && p.x < x + cx && p.y < y + cy ? o : 0;
}
static int side_scrolls(int o) { return I(o + 0x9e) && I(o + 0xde) > I(o + 0xd6); }
static void list_side(int o, int step)                       /* one column further */
{
    int c, max, bar; if (!side_scrolls(o)) return;
    bar = I(o + 0x9e); max = I(o + 0xde) - I(o + 0xd6); c = I(o + 0xce) + step; if (c > max) c = max; if (c < 0) c = 0; if (c == I(o + 0xce)) return;
    FN(void (THIS *)(int, int), 0x48c107)(0x57fa58, 0); g_hold = 1; I(o + 0xce) = c; I(bar + 0x25) = FN(int (THIS *)(int, int), 0x472f40)(o, c);
    FN(void (THIS *)(int), 0x4736bc)(o); FN(void (__cdecl *)(void), 0x4255e9)(); FN(void (__cdecl *)(int, int), 0x49f195)(bar, 1); compose(); g_hold = 0; SetEvent(g_ev);
    FN(void (THIS *)(int), 0x48c0f7)(0x57fa58);
}
static int list_wheel(int rows)
{
    int o = list_on_top(1); if (!o) return 0;
    if (!scrolls(o)) return 1;
    strip_begin(o); strip_glide(I(o + 0xca) * ROW, I(o + 0xca) + rows); return 1;
}
static int list_key(int k)                                   /* W A S D while a list is open */
{
    static DWORD last; int o = list_on_top(0); DWORD t = GetTickCount(); if (!o) return 0;
    if (k == 'A' || k == 'D') { if (t - last >= 60) { list_side(o, k == 'D' ? 1 : -1); last = GetTickCount(); } }
    else if ((k == 'W' || k == 'S') && scrolls(o)) { strip_begin(o); strip_glide(I(o + 0xca) * ROW, I(o + 0xca) + (k == 'S' ? 1 : -1)); }
    return 1;
}
static void (THIS *list_end_old)(int);
static void THIS list_end(int o) { int i; for (i = 0; i < g_list_n; i++) if (g_lists[i] == o) { memmove(g_lists + i, g_lists + i + 1, (7 - i) * 4); g_list_n--; break; } list_end_old(o); }
static void layout_lists(void)
{
    static const DWORD at[3] = { 0x4e7c68, 0x4e7ab0, 0x4e7a78 }; static const Col *const c[3] = { g_col_officer, g_col_city, g_col_ruler }; static const int n[3] = { 45, 25, 7 }; int i, k;
    for (i = 0; i < 3; i++) for (k = 0; k < n[i]; k++) poke(at[i] + 4 * k, &c[i][k].w, 4);
    list_end_old = keep_start(0x474fa8, 6); poke_jmp(0x474fa8, list_end); poke_call(0x4a0399, bar_drag); poke_call(0x49f54d, bar_drag);
    { DWORD a; void *f = list_scroll; for (a = 0x4d6680; a < 0x4d6a00; a += 4) if (*(DWORD *)a == 0x4754c6) poke(a, &f, 4); }
    poke_jmp(0x47322f, list_head); poke_call(0x476af9, list_open); poke_call(0x476cfe, list_move); poke_call(0x45dd28, list_inside);
    { DWORD a; for (a = 0x475be9; a < 0x4768ad; a++) if (*(BYTE *)a == 0xe8 && a + 5 + *(int *)(a + 1) == 0x4746f6) poke_call(a, list_setup); }
    {   /* Close/Cancel, Map and OK above the list: 52 wide instead of 40 */
        static const DWORD w[4] = { 0x474c54, 0x474cc9, 0x474d8f, 0x474e5b }, gap[3] = { 0x474d1e, 0x474de4, 0x474ebc }; BYTE b;
        for (b = 52, i = 0; i < 4; i++) poke(w[i] + 1, &b, 1);
        for (b = 56, i = 0; i < 3; i++) poke(gap[i] + 1, &b, 1);
    }
}
static const char *__cdecl box_ruler(int i) { i &= 0xffff; return i == 0xffff ? "" : short_name(officer_code(i), i); }
static const char *__cdecl box_city(int i) { i &= 255; return i == 255 ? "" : name_en(city_old(i)); }
static void layout_map(void)
{
    poke_call(0x483de2, box_ruler); poke_call(0x483c6f, box_city);
    b1(0x417e03, 0x40, 0x60); b1(0x417df4, 8, 6);                               /* choosing a city: 6 columns of 96 instead of 8 of 64 */
    /* date box: 16 pixels wider, names left of the season picture, all of the old name is wiped */
    d4(0x483cb3, 0x90, 0xa0); b1(0x483cd4, 8, 9); d4(0x483cea, 0x80, 0x90); d4(0x483d11, 0x80, 0x90); b1(0x483d4b, 0x2a, 0x32); b1(0x483d6a, 0x56, 0x5e);
    b1(0x483c34, 0x40, 0x60); b1(0x483da5, 0x40, 0x60); b1(0x483c60, 0x28, 0x18); b1(0x483e7c, 0x68, 0x78);
}

/* ---- the windows about a city and an officer: 360 pixels wide (280), labels in full, values in columns */
#define TEXT FN(void (__cdecl *)(int, int, int, const char *, ...), 0x424380)
#define INK(c, f) FN(void (THIS *)(int, int, int), 0x4243e6)(c, f, I(0x4e9bc0))
#define INFO_W 360
static char g_f_s[] = "%s", g_f_3d[] = "%3d", g_f_5u[] = "%5u", g_f_pop[] = "%5u00", g_f_gen[] = "%s General", g_none[] = "---", g_f_prov[] = "%s";
static void info_num(int c, int right, int y, char *f, int digits, unsigned v) { TEXT(c, right - 8 * digits, y, f, v); }
static void info_post(int c, int x, int y, const char *label, int who)
{
    const char *n = who == 0xffff ? g_none : officer_code(who); TEXT(c, x, y, g_f_s, label); TEXT(c, x + 72, y, g_f_s, who == 0xffff ? n : text_w(n) > 88 ? short_name(n, who) : n);
}
static void (__cdecl *city_info_old)(int, BYTE, BYTE);
static void __cdecl city_info(int c, BYTE id, BYTE level)
{
    static const char *const label[16] = { "Population", "Morale", "Gold", "Training", "Food", "Troops", "Public Loyalty", "Horses", "Farming", "Crossbows", "Flood Control", "Strong Crossbows", "Commerce", "Officers", "Technology", "Captives" };
    int i, x, y;
    if (FN(int (__cdecl *)(int), 0x4c8055)(id)) { city_info_old(c, id, level); return; }
    FN(void (THIS *)(int, int), 0x42440d)(c, 0x14); FN(void (THIS *)(int, int), 0x424449)(c, 8); INK(c, 15);
    TEXT(c, 0x10, 0x10, g_f_s, name_en(city_old(id))); TEXT(c, 0x68, 0x10, g_f_prov, FN(const char *(__cdecl *)(int), 0x475f49)(id));
    if (!FN(int (__cdecl *)(int), 0x4c8081)(id)) {
        int r = FN(int (__cdecl *)(int), 0x4c88f5)(id);
        info_post(c, 0x10, 0x2c, FN(int (__cdecl *)(int), 0x4037c1)(r) ? "Emperor" : "Ruler", r); info_post(c, 0xb8, 0x2c, "Prefect", FN(int (__cdecl *)(int), 0x4c8930)(id));
        info_post(c, 0x10, 0x40, "Strategist", FN(int (__cdecl *)(int), 0x4c6e89)(id)); info_post(c, 0xb8, 0x40, "Attendant", FN(int (__cdecl *)(int), 0x4c6e5e)(id));
    } else TEXT(c, 0x10, 0x38, g_f_s, "Unclaimed");
    for (i = 0; i < 16; i++) {
        int f = ((BYTE *)0x4e7a40)[i], known = level; x = i & 1 ? 0xb8 : 0x10; y = i / 2 * 0x14 + 0x58;
        if (level == 1 && (f == 6 || f == 7 || (f >= 0x12 && f <= 0x15))) known = 0;
        TEXT(c, x, y, g_f_s, label[i]);
        if (i == 13 || i == 15) { if (level) info_num(c, x + 0x90, y, g_f_3d, 3, i == 13 ? FN(int (__cdecl *)(int), 0x4c963c)(id) : FN(int (__cdecl *)(int, int, int), 0x405c8c)(0x80, id, 0)); else TEXT(c, x + 0x78, y, g_none); }
        else if (!known) TEXT(c, x + 0x78, y, g_none);
        else if (f == 15) info_num(c, x + 0x90, y, g_f_pop, 7, FN(int (__cdecl *)(int), 0x4c6eb4)(id));
        else if (f != 255) info_num(c, x + 0x90, y, g_f_5u, 5, FN(int (__cdecl *)(int, int), 0x4c8555)(id, f) & 0xffff);
    }
}
/* the four pages of the city panel: 256 pixels wide, picture of the officer on the left above y 0x68 */
#define CITYVAL(f, id) FN(unsigned (__cdecl *)(int), f)(id)
static void page_row(int c, int col, int row, const char *label, char *f, int digits, unsigned v, int ink)
{
    int x = col ? 132 : 4; INK(c, ink); TEXT(c, x, 0x68 + row * 17, g_f_s, label); info_num(c, x + 120, 0x68 + row * 17, f, digits, v); INK(c, 15);
}
static void page_name(int c, int y, const char *label, int who)
{
    const char *n = who == 0xffff ? g_none : officer_code(who); TEXT(c, 0x54, y, g_f_s, label); TEXT(c, 0x54 + 65, y, g_f_s, who == 0xffff ? n : text_w(n) > 88 ? short_name(n, who) : n);
}
static void __cdecl page_head(int c, BYTE id)
{
    int r = CITYVAL(0x4c88f5, id), p = CITYVAL(0x4c8930, id), a = CITYVAL(0x4c6e89, id), b = CITYVAL(0x4c6e5e, id);
    INK(c, 14); TEXT(c, 0x54, 4, g_f_s, name_en(city_old(id))); INK(c, 11);
    page_name(c, 0x18, CITYVAL(0x4037c1, r) ? "Emperor" : "Ruler", r); page_name(c, 0x2c, "Prefect", p); page_name(c, 0x40, "Strategist", a); page_name(c, 0x54, "Attendant", b); INK(c, 15);
}
static void price(int c, int x, int y, int w, const char *label, unsigned v) { TEXT(c, x, y, g_f_s, label); info_num(c, x + w, y, g_f_3d, 3, v); }
static void __cdecl page_civil(int c, BYTE id)
{
    page_row(c, 0, 0, "Population", g_f_pop, 7, CITYVAL(0x4c6eb4, id), 15); page_row(c, 1, 0, "Farming", g_f_3d, 3, CITYVAL(0x4c7142, id) & 255, 15);
    page_row(c, 0, 1, "Gold", g_f_5u, 5, CITYVAL(0x4c6f27, id), 15); page_row(c, 1, 1, "Flood Control", g_f_3d, 3, CITYVAL(0x4c71b5, id) & 255, 15);
    page_row(c, 0, 2, "Food", g_f_5u, 5, CITYVAL(0x4c6f9a, id), 15); page_row(c, 1, 2, "Commerce", g_f_3d, 3, CITYVAL(0x4c7228, id) & 255, 15);
    page_row(c, 0, 3, "Public Loyalty", g_f_3d, 3, CITYVAL(0x4c7381, id) & 255, 15); page_row(c, 1, 3, "Technology", g_f_3d, 3, CITYVAL(0x4c729b, id) & 255, 15);
    INK(c, 14); price(c, 4, 0xac, 74, "Sell Food", CITYVAL(0x4c778c, id) & 255); price(c, 92, 0xac, 74, "Buy Food", CITYVAL(0x4c7830, id) & 255); price(c, 180, 0xac, 72, "Horse", CITYVAL(0x4c7a01, id) & 255);
    price(c, 4, 0xbd, 74, "Crossbow", CITYVAL(0x4c78cb, id) & 255); price(c, 92, 0xbd, 160, "Strong Crossbow", CITYVAL(0x4c7966, id) & 255); INK(c, 15);
}
static int men(int mask, int id) { return FN(int (__cdecl *)(int, int, int), 0x405c8c)(mask, id, 0); }
static void __cdecl page_army(int c, BYTE id)
{
    page_row(c, 0, 0, "Troops", g_f_5u, 5, CITYVAL(0x4c700d, id), 15); page_row(c, 1, 0, "Horses", g_f_5u, 5, CITYVAL(0x4c7719, id), 15);
    page_row(c, 0, 1, "Training", g_f_5u, 5, CITYVAL(0x4c7467, id) & 255, 15); page_row(c, 1, 1, "Crossbows", g_f_5u, 5, CITYVAL(0x4c74da, id), 15);
    page_row(c, 0, 2, "Morale", g_f_5u, 5, CITYVAL(0x4c73f4, id) & 255, 15); page_row(c, 1, 2, "Str. Xbows", g_f_5u, 5, CITYVAL(0x4c754d, id), 15);
    page_row(c, 0, 3, "Officers", g_f_3d, 3, men(0x10, id), 15); page_row(c, 1, 3, "Rep. Xbows", g_f_5u, 5, CITYVAL(0x4c75c0, id), 15);
    page_row(c, 0, 4, "Free Officers", g_f_3d, 3, men(0x40, id), 15); page_row(c, 1, 4, "Rams", g_f_5u, 5, CITYVAL(0x4c76a6, id) & 255, 15);
    page_row(c, 0, 5, "Captives", g_f_3d, 3, men(0x80, id), 15); page_row(c, 1, 5, "Catapults", g_f_5u, 5, CITYVAL(0x4c7633, id) & 255, 15);
}
static void __cdecl page_gold(int c, BYTE id)
{
    static char minus[] = "-%5u"; int k;
    for (k = 0; k < 2; k++) {
        int have = CITYVAL(k ? 0x4c6f9a : 0x4c6f27, id), in = CITYVAL(k ? 0x4c92c5 : 0x4c9113, id), out = CITYVAL(k ? 0x4c939c : 0x4c9234, id), top = FN(int (__cdecl *)(int), 0x4c8646)(0x10 + k), left = have + in - out, ink = in < out ? 14 : 15;
        INK(c, 14); TEXT(c, k ? 132 : 4, 0x68, g_f_s, k ? "Food (July)" : "Gold (January)"); INK(c, 15);
        page_row(c, k, 1, "In stock", g_f_5u, 5, have, 15); page_row(c, k, 2, "Income", g_f_5u, 5, in, ink); page_row(c, k, 3, "Spending", g_f_5u, 5, out, ink);
        if (left < 0) page_row(c, k, 4, "Forecast", minus, 6, -left, 15); else page_row(c, k, 4, "Forecast", g_f_5u, 5, left > top ? top : left, 15);
    }
}
/* a city at war: both sides in two columns (0x471be8) */
static void war_row(int c, int y, const char *label, char *f, int digits, unsigned a, unsigned b)
{
    INK(c, 14); TEXT(c, 0x10, y, g_f_s, label); INK(c, 15); info_num(c, 196, y, f, digits, a); info_num(c, 308, y, f, digits, b);
}
static int war_men(int k) { return FN(int (__cdecl *)(int, int, int), 0x44e631)(k, 0, 0) & 255; }
static unsigned war_troops(int k) { return FN(unsigned (__cdecl *)(int, int), 0x440fdf)(k, 0); }
static void __cdecl war_info(int c, BYTE id)
{
    static char f6[] = "%6ld", vs[] = "vs."; BYTE *r = (BYTE *)0x57a248 + id * 12; int a = *(int *)r, b = *(int *)(r + 4); unsigned t[4]; const char *n;
    FN(void (__cdecl *)(void), 0x44ed0b)(); FN(void (__cdecl *)(int), 0x44ed81)(id);
    FN(void (THIS *)(int, int), 0x42440d)(c, 0x14); FN(void (THIS *)(int, int), 0x424449)(c, 8); INK(c, 15);
    TEXT(c, 0x10, 0x10, g_f_s, name_en(city_old(id))); TEXT(c, 0x68, 0x10, g_f_s, FN(const char *(__cdecl *)(int), 0x475f49)(id)); INK(c, 11); TEXT(c, 0x10, 0x26, g_f_s, "Prolonged Battle"); INK(c, 15);
    TEXT(c, 136, 0x40, g_f_s, FN(const char *(__cdecl *)(int), 0x479963)(r[8])); TEXT(c, 248, 0x40, g_f_s, FN(const char *(__cdecl *)(int), 0x479963)(r[10])); INK(c, 11); TEXT(c, 224, 0x40, vs); INK(c, 14);
    TEXT(c, 0x10, 0x40, g_f_s, "Armies"); TEXT(c, 0x10, 0x56, g_f_s, "Commander"); INK(c, 15);
    n = officer_code(a); TEXT(c, 136, 0x56, g_f_s, text_w(n) > 96 ? short_name(n, a) : n); n = officer_code(b); TEXT(c, 248, 0x56, g_f_s, text_w(n) > 88 ? short_name(n, b) : n);
    t[0] = war_troops(0); t[1] = war_troops(3); t[2] = war_troops(1) + war_troops(2); t[3] = war_troops(4) + war_troops(5);
    war_row(c, 0x6c, "Gold", g_f_5u, 5, FN(unsigned (__cdecl *)(int), 0x44c533)(0), FN(unsigned (__cdecl *)(int), 0x44c533)(1)); war_row(c, 0x80, "Food", g_f_5u, 5, FN(unsigned (__cdecl *)(int), 0x44c656)(0), FN(unsigned (__cdecl *)(int), 0x44c656)(1));
    war_row(c, 0x94, "Officers", g_f_3d, 3, war_men(0), war_men(3)); war_row(c, 0xa8, "Troops", f6, 6, t[0], t[1]);
    war_row(c, 0xbe, "Allied Officers", g_f_3d, 3, war_men(1) + war_men(2), war_men(4) + war_men(5)); war_row(c, 0xd2, "Allied Troops", f6, 6, t[2], t[3]); war_row(c, 0xe8, "All Troops", f6, 6, t[0] + t[2], t[1] + t[3]);
    FN(void (__cdecl *)(void), 0x44ed27)();
}
/* ------------------------------------------------------------- the duel screen */
static void __cdecl duel_name(int c, int x, int y, const char *f, const char *name)       /* in the middle of its plate (88 x 16) */
{
    int i = FN(int *(__cdecl *)(int), 0x44f296)(1)[1], w; if (name != officer_code(i)) i = FN(int *(__cdecl *)(int), 0x44f296)(0)[1];
    if (text_w(name) > 88) name = short_name(name, i); w = text_w(name); TEXT(c, x + (89 - w) / 2, y, g_f_s, name);
}
/* the painted plates: 24 pixels more for the names, and an English label */
static void duel_plates(BYTE *px, int pitch)       /* px: where the picture starts */
{
    int y; BYTE *p;
    for (y = 95; y < 120; y++) { p = px + y * pitch; memmove(p + 208, p + 184, 86); memset(p + 184, p[183], 24); if (y >= 100 && y < 116) memset(p + 224, 0x1a, 30); }
    for (y = 279; y < 304; y++) { p = px + y * pitch; memmove(p + 346, p + 370, 86); memset(p + 432, p[456], 24); if (y >= 284 && y < 300) memset(p + 352, 0x1a, 30); }
}
static void THIS duel_picture(int c, int x, int y, int w, int h, int pic)
{
    static const char war[] = "STR"; int d;
    FN(void (THIS *)(int, int, int, int, int, int), 0x42485c)(c, x, y, w, h, pic); GdiFlush();
    x = I(c + 0x18); y = I(c + 0x1c); if (x < 0 || y < 0 || x + 640 > WINS->w || y + 400 > WINS->h) return;
    duel_plates(WINS->px + y * WINS->pitch + x, WINS->pitch);
    { BYTE *p = FN(BYTE *(__cdecl *)(int, int), 0x434d9c)(x, y); if (I(0x578298) && p != WINS->px + y * WINS->pitch + x) duel_plates(p, I(0x5782b0)); }      /* the game's own copy: texts are laid over that one */
    d = (30 - text_w(war)) / 2; FN(void (THIS *)(int, int, int), 0x4243e6)(c, 15, 0); TEXT(c, 224 + d, 100, g_f_s, war); TEXT(c, 352 + d, 284, g_f_s, war);
}
static void THIS card_text(int c, int x, int y, const char *t) { FN(void (THIS *)(int, int, int, const char *), 0x42431f)(c, x - text_w(t) / 2, y, t); }
static void (__cdecl *duel_old)(int, int);
static void __cdecl duel(int a, int b) { g_duel = 1; duel_old(a, b); g_duel = 0; }
/* talks with an envoy (0x4bd62e).  0x42f730: the terms (mine = 1) or the player's answer, at the right end of the title line */
static const char *full_name(const char *s) { const char *t = strlen(s) == 2 ? name_text((BYTE)s[0] << 8 | (BYTE)s[1]) : NULL; return t ? t : s; }
static int (__cdecl *talks_old)(int); static int g_terms_w;
static int __cdecl talks(int who) { int r; g_terms_w = 0; g_talks = 1; r = talks_old(who); g_talks = 0; return r; }
static void THIS talk_terms(int o, int theirs)
{
    static char f[] = "\x1b" "B5%s\x1b" "B0"; char b[96], v[64]; int k = !theirs, what = ((BYTE *)0x4faee1)[k], n = ((int *)0x4faee3)[k], w, pad;
    if (*(BYTE *)0x4faef3 == 5) { if (!I(0x4faec0)) lstrcpynA(v, full_name(FN(const char *(__cdecl *)(int), 0x403c56)(I(0x4faeb8))), 64); else _snprintf(v, 64, "%d gold", I(0x4faec0)); }
    else if (what == 8) lstrcpynA(v, full_name(item_name(n)), 64); else _snprintf(v, 64, "%s %u", ((char **)0x4e1268)[what], n);
    _snprintf(b, 96, "%s: %s", k ? "Answer" : "Terms", v); if (text_w(b) > (*(BYTE *)0x4faef3 == 2 || *(BYTE *)0x4faef3 == 6 ? 184 : 240)) lstrcpynA(b, v, 96);
    w = text_w(b); pad = g_terms_w > w ? (g_terms_w - w + 4) / 5 : 0; memmove(b + pad, b, strlen(b) + 1); memset(b, ' ', pad); g_terms_w = w;
    FN(void (THIS *)(int, int, int, int, int), 0x4275b3)(0x576fb0, 0, 5, I(0x4e9bc4), 0); TEXT(o + 0x3d, 624 - w - pad * 5, 16, f, b);
}
static int __cdecl talk_info(int city, int kind, int c, int d, int x, int y)       /* the city window in the middle of the picture, not where it was on the map */
{
    int ox = I(0x4e1174), oy = I(0x4e1178), r = FN(int (__cdecl *)(int, int, int, int, int, int), 0x41997c)(city, kind, c, d, (I(0x57828c) - 360) / 2, (I(0x577e84) - 264) / 2); I(0x4e1174) = ox; I(0x4e1178) = oy; return r;
}
static void __cdecl talk_years(int c, const char *was, int n) { static char one[] = "\x1b" "B5for 1 year \x1b" "B0", more[] = "\x1b" "B5for %d years \x1b" "B0"; FN(void (__cdecl *)(int, const char *, int), 0x424348)(c, n == 1 ? one : more, n); }
static void info_stat(int c, int x, int y, int who, int k, const char *label, int level)      /* 0x47226b */
{
    int known = level >= 3;
    if (known && (FN(int (__cdecl *)(int), 0x404621)(who) || FN(int (__cdecl *)(int), 0x403927)(who) || (FN(int (__cdecl *)(int), 0x403041)(who) & 255) == 255 || level == 3) && k == 5) known = 0;
    TEXT(c, x, y, g_f_s, label); if (known) info_num(c, x + 96, y, g_f_3d, 3, FN(int (__cdecl *)(int, int), 0x404304)(who, k)); else TEXT(c, x + 78, y, g_none);
}
static void info_line(int c, int x0, int y0, int x1, int y1) { FN(void (THIS *)(int, int, int, int, int, int, int), 0x4248e9)(c, x0, y0, x1, y1, 15, 0xffff); }
static void __cdecl officer_info(int c, int who, BYTE level, unsigned flags)
{
    int h, i, v, y = 0xaa; const char *t; INK(c, 15); FN(void (__cdecl *)(int, int, int, int, int), 0x48558e)(c, 0x10, 0x10, who, 1);
    TEXT(c, 0x68, 0x20, g_f_s, officer_code(who));
    if ((FN(int (__cdecl *)(int), 0x40318e)(who) & 255) == 1 && *(t = FN(const char *(__cdecl *)(int), 0x403bc8)(who))) TEXT(c, 0x68, 0x38, g_f_gen, t);
    v = FN(int (__cdecl *)(int), 0x4039bf)(who) & 255; h = !v ? 0 : v >= 5 ? 2 : 1;
    TEXT(c, 0x10, 0x6c, g_f_s, "Status"); TEXT(c, 0x40, 0x6c, g_f_s, ((char **)0x4e12fc)[FN(int (__cdecl *)(int), 0x40652c)(who) & 255]);
    TEXT(c, 0x10, 0x80, g_f_s, "City"); i = FN(int (__cdecl *)(int), 0x402f22)(who) & 255; TEXT(c, 0x40, 0x80, g_f_s, i < 43 ? name_en(city_old(i)) : g_none);
    TEXT(c, 0x10, 0x94, g_f_s, "Health"); TEXT(c, 0x40, 0x94, g_f_s, h == 0 ? "Good" : h == 1 ? "Unwell" : "Critical");
    info_stat(c, 0x88, 0x58, who, 5, "Loyalty", level); info_stat(c, 0x88, 0x6c, who, 1, "Strength", level); info_stat(c, 0x88, 0x80, who, 2, "Intelligence", level);
    info_stat(c, 0xf8, 0x58, who, 0, "Leadership", level); info_stat(c, 0xf8, 0x6c, who, 3, "Politics", level); info_stat(c, 0xf8, 0x80, who, 4, "Charisma", level);
    TEXT(c, 0x88, 0x94, g_f_s, "Age"); info_num(c, 0x88 + 96, 0x94, g_f_3d, 3, FN(int (__cdecl *)(int), 0x4040bb)(who) & 255);
    if (flags & 1) { TEXT(c, 0xf8, 0x94, g_f_s, "Stamina"); info_num(c, 0xf8 + 96, 0x94, g_f_3d, 3, FN(int (__cdecl *)(int), 0x466a1a)(who) & 255); }
    else {
        TEXT(c, 0xf8, 0x94, g_f_s, "Service");
        if (FN(int (__cdecl *)(int), 0x404621)(who) || FN(int (__cdecl *)(int), 0x403927)(who) || (FN(int (__cdecl *)(int), 0x403041)(who) & 255) == 255) TEXT(c, 0xf8 + 78, 0x94, g_none);
        else info_num(c, 0xf8 + 96, 0x94, g_f_3d, 3, FN(int (__cdecl *)(int), 0x4030f7)(who) & 255);
    }
    if (level == 5) {                         /* abilities: 4 columns (6), so that the words fit */
        for (i = 0; i <= 4; i++) info_line(c, 0x10 + i * 82, 0xaa, 0x10 + i * 82, 0xaa + 6 * 19);
        for (i = 0; i <= 6; i++) info_line(c, 0x10, 0xaa + i * 19, 0x10 + 328, 0xaa + i * 19);
        for (i = 0; i < 24; i++) {
            int x = 0x18 + i % 4 * 82, yy = 0xac + i / 4 * 19, has = FN(int (__cdecl *)(int, int), 0x404304)(who, i + 0x12);
            if (has) { FN(void (THIS *)(int, int, int, int, int, int), 0x4244cd)(c, x - 7, yy - 1, 81, 18, 13); FN(void (THIS *)(int, int, int), 0x4243e6)(c, 15, 13); } else INK(c, 10);
            TEXT(c, x - max(text_w(((char **)0x4e133c)[i]) - 71, 0), yy, g_f_s, ((char **)0x4e133c)[i]);
        }
        INK(c, 15); y += 6 * 19 + 10;
    }
    if (!(flags & 2)) FN(void (__cdecl *)(int, int, int), 0x4724b4)(c, who, y);
}
/* the Info map: the city stays in the painted box, its ruler gets a box in the empty corner below (both do not fit above) */
static BYTE *g_corner; static int g_corner_o;
static int g_info_c, g_info_col;                           /* drawing area of the Info map while it is open */
#define CX 10
#define CW 104
#define CH (g_info_c ? 36 : 20)                            /* Info: city and ruler */
#define CY (g_info_c ? 304 : 316)
static void corner(int c, int save)
{
    Surf *s = WINS; int x = I(c + 0x18) + CX, y = I(c + 0x1c) + CY, i; GdiFlush(); if (x < 0 || y < 0 || x + CW > s->w || y + CH > s->h) return;
    if (!g_corner) g_corner = malloc(CW * 36);
    for (i = 0; i < CH; i++) if (save) memcpy(g_corner + i * CW, s->px + (y + i) * s->pitch + x, CW); else memcpy(s->px + (y + i) * s->pitch + x, g_corner + i * CW, CW);
    g_corner_o = save ? c : 0;
}
static void THIS hover_clear(int c, int x, int y, int w, int h, int a, int b) { if (g_corner_o == c) corner(c, 0); if (g_info_c == c) return; FN(void (THIS *)(int, int, int, int, int, int, int), 0x424467)(c, x, y, w, h, a, b); }
static void corner_box(int c)
{
    corner(c, 1); FN(void (THIS *)(int, int, int, int, int, int), 0x4244cd)(c, CX, CY, CW, CH, 8);
    info_line(c, CX, CY, CX + CW - 1, CY); info_line(c, CX, CY + CH - 1, CX + CW - 1, CY + CH - 1); info_line(c, CX, CY, CX, CY + CH - 1); info_line(c, CX + CW - 1, CY, CX + CW - 1, CY + CH - 1);
}
static void __cdecl hover_ruler(int c, int x, int y, const char *f, const char *name) { if (g_info_c != c) corner_box(c); TEXT(c, CX + 6, CY + CH - 18, g_f_s, name); }
/* The Info map has five buttons with words above it, too many for the painted line.  There the painted boxes for colour and name
 * give way to the buttons (the line's own pattern is put over them) and both names stand in the corner. */
static void __cdecl hover_colour(int x, int y, int w, int h, int col) { g_info_col = col; if (!g_info_c) FN(void (__cdecl *)(int, int, int, int, int), 0x421e55)(x, y, w, h, col); }
static void __cdecl hover_city(int c, int x, int y, const char *name)
{
    if (g_info_c != c) { TEXT(c, x, y, g_f_s, name); return; }
    corner_box(c); TEXT(c, CX + 20, CY + 2, g_f_s, name);
    FN(void (THIS *)(int, int, int, int, int, int), 0x4244cd)(c, CX + 5, CY + 5, 11, 11, 15); FN(void (THIS *)(int), 0x424018)(c); FN(void (__cdecl *)(int, int, int, int, int), 0x421e55)(CX + 6, CY + 6, 9, 9, g_info_col);
}
static void info_plain(BYTE *px, int pitch) { int y; for (y = 4, px += 4 * pitch; y < 32; y++, px += pitch) memcpy(px + 6, px + 6 + 152, 144); }
static void __cdecl info_picture(int c, int x, int y)
{
    BYTE *px, *p2; int x0 = I(c + 0x18), y0 = I(c + 0x1c); Surf *s = WINS;
    FN(void (__cdecl *)(int, int, int), 0x4773e4)(c, x, y); g_info_c = c; g_corner_o = 0; GdiFlush();
    if (x0 < 0 || y0 < 0 || x0 + 368 > s->w || y0 + 352 > s->h) return;
    px = s->px + y0 * s->pitch + x0; p2 = FN(BYTE *(__cdecl *)(int, int), 0x434d9c)(x0, y0); info_plain(px, s->pitch); if (I(0x578298) && p2 != px) info_plain(p2, I(0x5782b0));
}
static void __cdecl city_picture(int c, int x, int y) { g_info_c = g_corner_o = 0; FN(void (__cdecl *)(int, int, int), 0x4773e4)(c, x, y); }
static int THIS info_map_button(int o, int id, int x, int y, int w, int h, const char *label)
{
    static const int left[5] = { 304, 200, 140, 70, 10 }, wide[5] = { 56, 100, 56, 66, 56 }; int i;      /* Close, Events, Cities, Officers, Rulers */
    for (i = 0; i < 5; i++) if (((int *)0x4e7e6c)[i] == id) { x = left[i]; w = wide[i]; break; }
    return FN(int (THIS *)(int, int, int, int, int, int, const char *), 0x41aa30)(o, id, x, y, w, h, label);
}
static void info_button(DWORD at, int old, int x) { d4(at, old, x); }
static void THIS place_window(int o, int x, int y, int w, int h);
static void THIS bio_plate(int c, int x, int y, int w, int h, int f, BYTE *pic)      /* the plate above a biography: 112 x 24 pixels, 4 planes, 1 byte each in turn */
{
    static const char t[] = "Biography"; int i, r;
    for (r = 5; r < 19; r++) for (i = 1; i < 13; i++) { BYTE *q = pic + r * 56 + i * 4; q[0] = 0; q[1] = q[2] = q[3] = 255; }
    FN(void (THIS *)(int, int, int, int, int, int, BYTE *), 0x424649)(c, x, y, w, h, f, pic); INK(c, 0); TEXT(c, x + (w - text_w(t)) / 2, y + 4, g_f_s, t); INK(c, 15);
}
#define ITEM_W 272
static void __cdecl item_picture(int item, int c, int x, int y) { FN(void (__cdecl *)(int, int, int, int), 0x46c9d0)(item, c, x + ITEM_W - 0xe0, y); }
static void THIS item_window(int o, int x, int y, int w, int h) { place_window(o, (I(0x57b684) - w) / 2, y, w, h); }
/* a prisoner and what to do with him: the officer window is wider now, the menu stands to its right */
static int side(void) { return I(0x57b684) > 640 ? (I(0x57b684) - 640) / 2 & ~7 : 0; }
static void THIS prisoner(int o, int x, int y, int who, int level, int a, int b) { FN(void (THIS *)(int, int, int, int, int, int, int), 0x472b10)(o, side() + 32, y, who, level, a, b); }
static int *THIS prisoner_menu(int *p, int x, int y) { p[0] = side() + 392; p[1] = y; return p; }
/* ------------------------------------------------------------- the editors of the Power Up Kit: wider, for whole words */
#define ED_W 488
#define ED_C 76                                            /* a square of the table of skills */
static int *THIS ed_second(int *p, int x, int y) { p[0] = 148; p[1] = y; return p; }
static void THIS ed_skill(int o, unsigned i)
{
    int c = o + 0x62, x = 0x10 + i % 6 * ED_C, y = 0xc0 + i / 6 * 24, on = I(0x577028 + i * 4); const char *t = ((const char **)0x4e133c)[i];
    FN(void (THIS *)(int, int, int, int, int, int), 0x4244cd)(c, x + 1, y + 1, ED_C - 1, 23, on ? 13 : I(0x4e9bc0));
    FN(void (THIS *)(int, int), 0x4243c8)(c, on ? 15 : 10); TEXT(c, x + (ED_C + 1 - text_w(t)) / 2, y + 4, g_f_s, t);
}
static void THIS ed_click(int o, int x, int y)
{
    int i = x / ED_C + y / 24 * 6; if (x < 0 || y < 0 || x >= 6 * ED_C || i > 23) return;
    I(0x577028 + i * 4) ^= 1; ed_skill(o, i); FN(void (__cdecl *)(void), 0x49a9cd)();
}
/* speech balloons never leave their window: a text too wide for it is broken again */
static void __cdecl balloon(int c, int x, int y, const char *s)
{
    static char b[640]; int n, w = I(c + 0x20) - x - 0x28, l, cells = box_cells(&n, s);
#ifdef MSGTEST
    logmsg("balloon: window %d x %d, at %d, %d, %d cells of %d, %d lines", I(c + 0x20), I(c + 0x24), x, y, cells, w / 8, n);
#endif
    if (cells * 8 > w && w > 96 && strlen(s) < 600) {
        char *p; strcpy(b, s); for (p = b; *p; p++) if ((BYTE)*p >= 0x81 && !((BYTE)*p > 0xa0 && (BYTE)*p < 0xe0) && p[1]) p++; else if (*p == '\n') *p = ' ';
        w &= ~7; while ((l = wrap(b, w, 0)) > 3 && y + l * 20 + 12 > I(c + 0x24)) w += 8;
        while (w > 60 && wrap(b, w - 4, 0) <= l) w -= 4;
        wrap(b, w, 1); s = b; cells = box_cells(&n, s);
    }
    FN(void (__cdecl *)(int, int, int, int, int), 0x484fdd)(c, x, y, cells, n); FN(void (__cdecl *)(int, const char *), 0x424348)(c, s); FN(void (__cdecl *)(void), 0x485cb0)();
}
/* words in a duel (0x44fc10): the game keeps 272 x 64 pixels of the picture behind a balloon of two lines; here enough for a wider one of three */
#define SAY_W 352
static void (__cdecl *duel_say_old)(int, int, int);
static void say_area(int right, BYTE *b, int back)
{
    int x = right ? 0x210 - SAY_W : 0x68, y = (right ? 0x130 : 0x24) - 20, i;
    for (i = 0; i < 3; i++, y += 28, b += SAY_W * 28 / 2)
        if (back) FN(void (THIS *)(int, int, int, int, int, int, BYTE *), 0x424649)(0x57af48, x, y, SAY_W, 28, 0, b); else FN(void (THIS *)(int, int, int, int, int, BYTE *), 0x424748)(0x57af48, x, y, SAY_W, 28, b);
}
static void __cdecl duel_say(int side, int id, int wait)
{
    static BYTE b[SAY_W * 84 / 2]; int right = !((BYTE *)FN(int *(__cdecl *)(int), 0x44f296)(side & 255))[28];
    say_area(right, b, 0); duel_say_old(side, id, wait); say_area(right, b, 1);
}
/* ------------------------------------------------------------- Duel Mode: cards of a duel, tournament tree, teams, winners
 * The game lays these out for names of 8 cells. Here every name has 126 pixels, enough for "Kamiizumi Nobutsuna". */
#define T_PIC 0x57af78                                                  /* the 640 x 400 picture behind it all */
#define T_ORDER(i) (((const char **)0x4e4564)[i])                       /* First ... Fifth */
static const int g_640 = 640, g_400 = 400; static int g_team;           /* g_team: the tree on screen is one of teams */
static const char *t_name(int id) { const char *n = officer_code(id); return text_w(n) > 126 ? short_name(n, id) : n; }
static void t_ink(int c, int ink) { FN(void (THIS *)(int, int, int), 0x4243e6)(c, ink, 0); }
static void t_line(int c, int x0, int y0, int x1, int y1) { FN(void (THIS *)(int, int, int, int, int, int, int), 0x4248e9)(c, x0, y0, x1, y1, 15, 0xffff); }
static int t_window(int o, int w, int h, int low)                       /* in the middle of the picture, or under the scene */
{
    FN(void (THIS *)(int), 0x41ac00)(o); place_window(o, (I(0x57b684) - w) / 2, I(0x57b244) + (I(0x57b24c) - 400) / 2 + (low ? 0xb0 : (400 - h) / 2), w, h);
    FN(void (THIS *)(int, int), 0x42442b)(o + 0x62, 4); t_ink(o + 0x62, 15); return o + 0x62;
}
static void t_close(int o, int stay)
{
    FN(void (__cdecl *)(void), 0x46d817)(); FN(void (__cdecl *)(int), 0x49aab1)(5); if (!stay) FN(void (__cdecl *)(void), 0x483b08)();
    FN(void (THIS *)(int), 0x413eec)(o); if (!stay) FN(void (THIS *)(int, int), 0x424554)(0x57f340, 0); FN(void (THIS *)(int), 0x41ac20)(o);
}
static void __cdecl t_versus(int a, int b, const char *title, int result, int tour, int low)          /* 0x46de1c */
{
    BYTE obj[512]; int o = (int)obj, up = low ? 16 : 0, c = t_window(o, 304, 160 - up, low); const char *won = *(char **)0x4e787c, *lost = *(char **)0x4e7880, *drawn = *(char **)0x4e7884;
    if (!low) card_text(c, 152, 16, title); card_text(c, 152, 0x58 - up, "vs.");
    FN(void (__cdecl *)(int, int, int, int, int), 0x48558e)(c, 44, 0x28 - up, a, 0); FN(void (__cdecl *)(int, int, int, int, int), 0x48558e)(c, 196, 0x28 - up, b, 0);
    card_text(c, 76, 0x80 - up, t_name(a)); card_text(c, 228, 0x80 - up, t_name(b));
    if (result) { card_text(c, 24, 0x48 - up, result == 1 ? won : result == 2 ? lost : drawn); card_text(c, 280, 0x48 - up, result == 2 ? won : result == 1 ? lost : drawn); }
    t_close(o, tour);
}
static void __cdecl t_teams(int a, int b, int round, int low)            /* 0x46f2f6: two teams of five */
{
    BYTE obj[512], *m; int o = (int)obj, up = low ? 16 : 0, c = t_window(o, 416, 160 - up, low), i, k; char t[96];
    if (!low) { sprintf(t, "Team Match: %s", ((const char **)0x4e790c)[round]); card_text(c, 208, 16, t); }
    card_text(c, 208, 0x28 - up, "vs.");
    for (k = 0; k < 2; k++) {
        int team = k ? b : a; sprintf(t, "Team %s", t_name(I(0x57b014 + team * 20))); card_text(c, k ? 312 : 104, 0x28 - up, t);
        for (i = 0; i < 5; i++) {
            int id = I(0x57b004 + team * 20 + i * 4), y = i * 16 + 0x40 - up; const char *n = t_name(id), *l = T_ORDER(i);
            t_ink(c, 15); TEXT(c, k ? 406 - text_w(l) : 10, y, g_f_s, l);
            t_ink(c, FN(char (__cdecl *)(int), 0x466a1a)(id) ? 15 : 10); TEXT(c, k ? 232 : 184 - text_w(n), y, g_f_s, n);
        }
    }
    t_ink(c, 15); for (i = 0, m = (BYTE *)0x57b0a4; i < 10 && m[0] != 0xff; i++, m += 2) t_line(c, 189, m[0] * 16 + 0x48 - up, 227, m[1] * 16 + 0x48 - up);
    t_close(o, 0);
}
/* the tree: names end where its lines begin; the tree of teams stands 48 pixels further right, there is nothing on that side */
static void __cdecl t_one(int i)                                         /* 0x46e6fa */
{
    const char *n = t_name(I(0x57afb4 + i * 4)); int w = text_w(n), x = i < 8 ? 124 - w : 516;
    if (x < 1) x = 1; if (x + w > 639) x = 639 - w; t_ink(T_PIC, *(BYTE *)(0x57aff4 + i) ? 15 : 10); TEXT(T_PIC, x, (i & 7) * 32 + 0x50, g_f_s, n);
}
static void __cdecl t_team(int i)                                        /* 0x46edc9 */
{
    char t[64]; int x; sprintf(t, "Team %s", t_name(I(0x57b014 + i * 20))); x = 172 - text_w(t);
    t_ink(T_PIC, *(BYTE *)(0x57aff4 + i) ? 15 : 10); TEXT(T_PIC, x < 1 ? 1 : x, i * 32 + 0x50, g_f_s, t);
}
static void __cdecl t_across(int x0, int x1, int y, int won) { FN(void (__cdecl *)(int, int, int, int), 0x46cb69)(x0 + 48, x1 + 48, y, won); }
static void __cdecl t_down(int y0, int y1, int x, int won) { FN(void (__cdecl *)(int, int, int, int), 0x46cbec)(y0, y1, x + 48, won); }
static void THIS t_title(int c, int x, int y, const char *s) { g_team = strstr(s, "Team") != NULL; card_text(c, 320, y, s); }
/* Start, Auto, Cancel: 56 wide like the others; the picture is drawn again when they go, or a black patch stays */
static void WINAPI t_bar(int o, int x, int y) { FN(void (THIS *)(int, int, int, int, int, int, int), (*(DWORD **)o)[7])(o, 0x106, 0, x, y, 168, 24); }
static void THIS t_bar_off(int o)
{
    FN(void (THIS *)(int), 0x4708b0)(o);
    if (g_team) { FN(void (__cdecl *)(void), 0x46ed3b)(); FN(void (__cdecl *)(void), 0x46ee43)(); FN(void (__cdecl *)(void), 0x46d7e5)(); }
    else { FN(void (__cdecl *)(void), 0x46e802)(); FN(void (__cdecl *)(void), 0x46e79e)(); FN(void (__cdecl *)(void), 0x46d3bf)(); }
}
/* the table of teams: 704 wide, cells of 127 x 24 from 56, 64 */
static void THIS t_set_title(int c, int x, int y, const char *s) { card_text(c, 352, y, s); }
static void THIS t_cell(int c, int x, int y, const char *s) { card_text(c, 56 + (x - 56) / 127 * 127 + 64, y, s); }
static void THIS t_won_name(int c, int x, int y, const char *s) { card_text(c, 72, y, s); }
static void THIS t_won_under(int c, int x, int y, const char *s) { card_text(c, 320, y, s); }
static void THIS t_won_title(int c, int x, int y, const char *s) { card_text(c, 204, y, s); }
static void THIS t_won_face(int c, int x, int y, const char *s) { card_text(c, x + 32, y, s); }
/* the big gold title before the semifinals and the final: the game loads it in pieces of 112 x 112 (16 colours, 4 planes taking turns), shaded from the middle row outwards */
#include "titles.h"
static void t_piece(int k, const BYTE *art, int wide, int part)
{
    BYTE *o = FN(BYTE *(THIS *)(int), 0x41a3c0)(0x57ea48); int x, y, p; FN(void (__cdecl *)(int), 0x46d853)(k);
    if (!o) return; memset(o, 0, 112 * 56);
    for (y = 0; y < 112; y++) for (x = 0; x < 112; x++) {
        const BYTE *a = art + y * wide + part * 14 + (x >> 3); int bit = 0x80 >> (x & 7), v, d; unsigned h = (unsigned)(x + part * 112) * 374761393u + (unsigned)y * 668265263u; if (!(*a & bit)) continue;
        h = (h ^ (h >> 13)) * 1274126177u; h = (h >> 16) & 31; d = abs(y - 56) + (int)h - 16;
        v = d < 10 ? 15 : d < 30 ? 14 : 11;
        for (p = 0; p < 4; p++) if (v >> p & 1) o[y * 56 + (x >> 3) * 4 + p] |= bit;
    }
}
static void __cdecl t_semi(int k) { k &= 255; t_piece(k, g_t_semi[0], 42, k); }                 /* 0, 1, 2: left, middle, right */
static void __cdecl t_final(int k) { k &= 255; t_piece(k, g_t_final[0], 28, k - 1); }           /* 1, 2 */
#ifdef MSGTEST
static int __cdecl t_fast(int a, int b, int c, int d) { int w = rand() & 1 ? a : b; Sleep(300); if (!c) FN(void (__cdecl *)(int, int), 0x466b1c)(w == a ? b : a, 0); return w; }
#endif
static void layout_tournament(void)
{
    static const DWORD across[7] = { 0x46d42b, 0x46d469, 0x46d4aa, 0x46d4c5, 0x46d5d7, 0x46d66e, 0x46d72c }, down[6] = { 0x46d50c, 0x46d558, 0x46d573, 0x46d632, 0x46d6e4, 0x46d7ac };
    static const BYTE bar[19] = { 0x8b, 0x45, 0x0c, 0x50, 0x8b, 0x4d, 0x08, 0x51, 0x8b, 0x55, 0xe4, 0x52, 0xe8, 0, 0, 0, 0, 0xeb, 0x0b }, nop[6] = { 0x90, 0x90, 0x90, 0x90, 0x90, 0x90 }; int i;
#ifdef MSGTEST
    if (GetFileAttributesA("Z:\\tmp\\fast") != INVALID_FILE_ATTRIBUTES) poke_jmp(0x452975, t_fast);
#endif
    poke(0x4e7944, "Which match?\0\0", 15);                             /* copied to the stack in pieces, so it is replaced where it is */
    poke_jmp(0x46de1c, t_versus); poke_jmp(0x46f2f6, t_teams); poke_jmp(0x46e6fa, t_one); poke_jmp(0x46edc9, t_team);
    for (i = 0; i < 7; i++) poke_call(across[i], t_across); poke_call(0x46d7d9, t_across); for (i = 0; i < 6; i++) poke_call(down[i], t_down);
    poke_call(0x46e847, t_title); poke_call(0x46ed80, t_title);
    poke(0x47071e, bar, 19); poke_call(0x47072a, t_bar); b1(0x470777, 0x28, 56); b1(0x47077f, 0x28, 56); d4(0x46e3e8, 0x1c8, 464); poke_call(0x46e41e, t_bar_off);
    d4(0x4709e8, 0x1a0, 704); b1(0x470a3d, 0x28, 56); b1(0x470a45, 0x28, 56); d4(0x470a48, 0x148, 584); d4(0x470b1f, 0x170, 640); d4(0x470b4a, 0x1a0, 704); d4(0x470b6e, 0x1a0, 704); d4(0x470b8b, 0x1a0, 704);
    poke_call(0x470bd4, t_set_title); d4(0x470be1, 0x168, 635); b1(0x470be8, 0x30, 56); b1(0x470c24, 0x40, 0x44); d4(0x470c49, 0x197, 690); b1(0x470c58, 0x30, 56);
    d4(0x470c73, 0x198, 691); b1(0x470c7d, 0x30, 56); b1(0x470cb3, 0x48, 127); b1(0x470cb6, 0x40, 120); poke_call(0x470cbe, card_text);
    b1(0x470cd4, 0x48, 127); b1(0x470cd7, 0x30, 56); b1(0x470ce0, 0x48, 127); b1(0x470ce3, 0x30, 56); d4(0x470cff, 0x198, 691); d4(0x470d06, 0x198, 691);
    b1(0x470d54, 0x48, 127); b1(0x470d57, 0x31, 57); b1(0x470d97, 0x47, 126); b1(0x470dd6, 0x48, 127); b1(0x470dd9, 0x30, 56); poke_call(0x470e56, t_cell);
    b1(0x470fac, 0x30, 56); d4(0x470faf, 0x48, 127); d4(0x47104a, 0x168, 635); b1(0x471051, 0x30, 56);
    poke_call(0x46d899, t_semi); poke_call(0x46d9dc, t_semi); poke_call(0x46da0e, t_semi); poke_call(0x46dac1, t_final); poke_call(0x46db15, t_final);
    /* winner of a tournament */
    poke_call(0x46e9d4, t_won_under); d4(0x46e9e6, 0x60, 144); poke_call(0x46ea38, t_won_name); b1(0x46ea65, 0x10, 40); poke_call(0x46ea91, t_won_name);
    d4(0x46e898, 0x57b684, (DWORD)&g_640); d4(0x46e8a8, 0x57bce0, (DWORD)&g_400); d4(0x46fef3, 0x57bce0, (DWORD)&g_400);
    d4(0x46fb20, 0x16e, 288); d4(0x46fb4c, 0x108, 408); poke_call(0x46fb8a, t_won_title);
    b1(0x46fbcf, 0x50, 126); d4(0x46fbd1, 0xc8, 330); poke_call(0x46fc00, card_text); b1(0x46fc3b, 0x50, 126); d4(0x46fc3d, 0xb8, 298); b1(0x46fca1, 0x50, 126); d4(0x46fca3, 0xb8, 298); poke(0x46fced, nop, 6); poke_call(0x46fd14, t_won_face);
    b1(0x46fd4e, 0x70, 126); d4(0x46fd50, 0xac, 267); poke_call(0x46fd7f, card_text); b1(0x46fdba, 0x70, 126); d4(0x46fdbc, 0x9c, 235); b1(0x46fe20, 0x70, 126); d4(0x46fe22, 0x9c, 235); poke(0x46fe6c, nop, 6); poke_call(0x46fe93, t_won_face);
}
/* ------------------------------------------------------------- duels that settle a battle: table of the matches, 336 wide */
static const int g_vs_w = 336; static int g_vs_one; static char g_f_vs[] = "vs";
static const char *army_of(char *b, const char *n) { strcpy(b, n); strcat(b, "'s Army"); return b; }
static void __cdecl vs_head(int c, int x, int y, const char *f, const char *a, const char *vs, const char *b)
{
    char p[40], q[40]; int w = 336, d = w / 2 - 24; g_vs_one = x < 40; army_of(p, a); army_of(q, b);
    TEXT(c, 16 + (d - 8 - text_w(p)) / 2, y, g_f_s, p); TEXT(c, (w - text_w("vs")) / 2, y, g_f_vs); TEXT(c, w / 2 + 24 + (d - 24 - text_w(q)) / 2, y, g_f_s, q);
}
static void __cdecl vs_title(int c, int x, int y, const char *s) { TEXT(c, (g_vs_w - text_w(s)) / 2, y, g_f_s, s); }
static void __cdecl vs_right(int c, int x, int y, const char *s) { TEXT(c, g_vs_w - 32 - text_w(s), y, g_f_s, s); }
static void __cdecl vs_row(int c, int x, int y, const char *f, const char *a, const char *vs, const char *b)
{
    int m = g_vs_w / 2, l = g_vs_one ? 24 : 74, d = m - 14 - l;
    TEXT(c, l + (d - text_w(a)) / 2, y, g_f_s, a); TEXT(c, m - text_w("vs") / 2, y, g_f_vs); TEXT(c, m + 14 + (d - text_w(b)) / 2, y, g_f_s, b);
}
/* ------------------------------------------------------------- the end: officers rolling past, and the last picture */
#include "end.h"
static const char *g_roll[4]; static int g_rolls;
static void __cdecl roll_print(int ctx, const char *s)                    /* one line of the roll, 304 x 16 */
{
    static char f[] = "%s"; int i;                                     /* the game writes into the format while it reads it */
    for (i = 0; i < g_rolls; i++) { FN(void (THIS *)(int, int, int), 0x425190)(ctx, (304 - (g_rolls - 1) * 100) / 2 + i * 100 - text_w(g_roll[i]) / 2, 0); FN(void (__cdecl *)(int, const char *, ...), 0x42662d)(ctx, f, g_roll[i]); }
}
static void roll(int n) { static char line[] = " "; g_rolls = n; FN(void (__cdecl *)(const char *), 0x48e40e)(n ? line : NULL); }
static void __cdecl roll_name(const char *s) { g_roll[0] = officer_code(FN(int (__cdecl *)(int), 0x479190)(FN(BYTE (__cdecl *)(int), 0x4c70f4)(0))); roll(1); roll(0); }
static void __cdecl roll_head(const char *s)
{
    g_roll[0] = s + strspn(s, " \x7f"); { static char b[24]; int n; strncpy(b, g_roll[0], 23); for (n = strlen(b); n && (b[n - 1] == ' ' || b[n - 1] == 127); n--) b[n - 1] = 0; g_roll[0] = b; } roll(1); roll(0); }
static void __cdecl roll_men(char clan, char rank, const char *head)
{
    int i, n = 0; char b[32]; for (i = 0; i < 400; i++) n += FN(char (__cdecl *)(int), 0x403041)(i) == clan && FN(char (__cdecl *)(int), 0x40318e)(i) == rank;
    head += strspn(head, " \x7f"); strncpy(b, head, 23); b[23] = 0; b[strcspn(b, " \x7f")] = 0; if (n != 1) strcat(b, "s"); n = 0; roll_head(b);
    for (i = 0; i < 400; i++) if (FN(char (__cdecl *)(int), 0x403041)(i) == clan && FN(char (__cdecl *)(int), 0x40318e)(i) == rank) { const char *t = officer_code(i); g_roll[n++] = text_w(t) > 96 ? short_name(t, i) : t; if (n == 3) { roll(n); n = 0; } }
    if (n) roll(n); roll(0);
}
static int end_dot(int x, int y) { return x >= 0 && y >= 0 && x < END_W && y < END_H && g_end_px[y][x >> 3] >> (7 - (x & 7)) & 1; }
static void THIS end_picture(int c, int x, int y, int w, int h, int pic)
{
    static const BYTE r[5] = { 5, 4, 3, 2, 0 }, col[5] = { 0x1a, 0x19, 0x18, 0x1c, 0x1b }; int k, i, j, a, b, x0 = 320 - END_W / 2, y0 = 200 - END_H / 2;
    for (k = 0; k < 5; k++) for (j = -r[k]; j < END_H + r[k]; j++) { int from = -99;
        for (i = -r[k]; i <= END_W + r[k]; i++) { int on = 0; for (b = -r[k]; b <= r[k] && !on; b++) for (a = -r[k]; a <= r[k]; a++) if (abs(a) + abs(b) < r[k] * 2 - (r[k] > 2) + !r[k] && end_dot(i + a, j + b)) { on = 1; break; }
            if (on && from == -99) from = i; if (!on && from != -99) { FN(void (THIS *)(int, int, int, int, int, int), 0x4244cd)(c, x0 + from, y0 + j, i - from, 1, col[k]); from = -99; } } }
}
/* ------------------------------------------------------------- Sound Mode */
static void THIS sound_half(int c, int x, int y, int w, int h, int f, BYTE *pic)      /* the picture comes in two halves of 200 rows, 4 planes, 1 byte each in turn */
{
    static const char *const t[4] = { "Select Tune", "Play", "Stop", "Exit Sound Mode" }; int i, r, k;
    for (i = 0; i < 4; i++) for (r = 101 + 40 * i; r < 124 + 40 * i; r++) if (r >= y && r < y + h) for (k = 51; k < 74; k++) { BYTE *q = pic + (r - y) * 320 + k * 4; q[0] = q[1] = q[3] = 255; q[2] = 0; }
    FN(void (THIS *)(int, int, int, int, int, int, BYTE *), 0x424649)(c, x, y, w, h, f, pic); if (!y) return; FN(void (THIS *)(int, int), 0x42442b)(c, 4);
    for (i = 0; i < 4; i++) { FN(void (THIS *)(int, int), 0x4243c8)(c, 1); TEXT(c, 413, 104 + 40 * i, g_f_s, t[i]); FN(void (THIS *)(int, int), 0x4243c8)(c, 2); TEXT(c, 412, 104 + 40 * i, g_f_s, t[i]); }
    FN(void (THIS *)(int, int), 0x4243c8)(c, 15);
}
static void __fastcall sound_title(int o)
{
    static const char *const t[11][2] = { { "Opening: Soaring" }, { "Bamboo Sage" }, { "Drifting - Uprising -", "Blue Sky" }, { "Palace of the", "Purple Swallow" }, { "Drunken Moon" }, { "Dragon Fort - Fiery Steed -", "Falling Petals - Battlefield" },
        { "Balmy Breeze" }, { "Emerald Ripples" }, { "Sea God - Dark River -", "Funeral" }, { "Diaochan" }, { "Flower Banquet -", "Ending: Horizon of Light" } };
    const char *const *q = t[(unsigned)I(o + 0x8e) % 11]; int c = o + 0x62, i;
    FN(void (THIS *)(int, int, int, int, int, int), 0x4244cd)(c, 0x48, 287, 0xc0, 33, 0);
    for (i = 0; i < 2 && q[i]; i++) TEXT(c, 0x48 + (0xc0 - text_w(q[i])) / 2, q[1] ? 287 + 16 * i : 296, g_f_s, q[i]);
}
static void __cdecl sound_mode(void) { g_end = 1; FN(void (__cdecl *)(void), 0x4b1488)(); g_end = 0; mark(NULL); }
static void layout_editors(void)
{
    /* officers */
    d4(0x42a0e2, 0x110, ED_W); d4(0x42a0f7, 0xb8, (640 - ED_W) / 2); d4(0x42a14e, 0xb0, ED_W - 108); b1(0x42a134, 0x28, 48); b1(0x42a141, 0x24, 44);
    b1(0x42a195, 0x28, 80); b1(0x42a1e5, 0x28, 88); poke_call(0x42a1f6, ed_second); d4(0x42a246, 0xb8, ED_W - 88); d4(0x42a29e, 0xf0, 6 * ED_C);
    b1(0x429dbc, 0x40, 104); d4(0x429def, 0x90, 244); d4(0x429e31, 0x90, 244); d4(0x429fd6, 0xb8, ED_W - 88); d4(0x429d57, 0xb0, ED_W - 96);
    b1(0x42a035, 0x28, ED_C); b1(0x42a044, 0x28, ED_C); d4(0x42a06e, 0x100, 0x10 + 6 * ED_C);
    poke_jmp(0x429e47, ed_skill); poke_jmp(0x42a421, ed_click);
    /* portraits: the small buttons a little wider */
    d4(0x4295eb, 0x118, 0x113); b1(0x4295d1, 0x28, 43); b1(0x4295de, 0x24, 41); d4(0x429680, 0x118, 0x113); b1(0x429663, 0x28, 43); b1(0x429670, 0x24, 41); d4(0x4296d5, 0x124, 0x113); b1(0x4296c5, 0x34, 84);
    /* cities */
    b1(0x42b08c, 0x38, 0x60); b1(0x42b0e2, 0x38, 0x10); b1(0x42b138, 0x38, 0x10);
    d4(0x42b181, 0x130, ED_W); d4(0x42b196, 0xa8, (640 - ED_W) / 2); d4(0x42b1e4, 0xd0, ED_W - 108); b1(0x42b1ca, 0x28, 48); b1(0x42b1d7, 0x24, 44);
    b1(0x42b225, 0x28, 80); b1(0x42b26f, 0x28, 88); b1(0x42b2bd, 0x28, 88); d4(0x42b27c, 0x80, 168); d4(0x42b2ca, 0xd0, 316);
    b1(0x42af30, 0x40, 100); b1(0x42af70, 0x50, 116); d4(0x42afad, 0xb0, 264); d4(0x42afe7, 0x100, 412);
}
/* Army window: where the screen has room for it, the list of officers is 128 pixels wider (160 with long names) and shows all of its columns.  All that
 * stands right of the list moves with it; the places are set anew when the window opens, as the size of the screen can change. */
static int g_army;
static void THIS army_open(int o)
{
    static const DWORD at[34] = { 0x45c140, 0x45c162, 0x45c184, 0x45c1a5, 0x45c1c7, 0x45ca98, 0x45cabd, 0x45d21f, 0x45d5a6, 0x45d263, 0x45d2eb, 0x45d3b9, 0x45d482, 0x45d4fe, 0x45d790, 0x45d858,
        0x45d872, 0x45d88d, 0x45d8a8, 0x45d8c3, 0x45d8de, 0x45d8fc, 0x45d91a, 0x45d938, 0x45d956, 0x45d974, 0x45d992, 0x45da4d };
    int more = two() && I(0x57b240) >= 80 ? names_wide() ? 160 : 128 : 0, d = more - g_army, i, v; BYTE left = -more / 2;
    if (d) { for (i = 0; at[i]; i++) { v = I(at[i]) + d; poke(at[i], &v, 4); } v = I(0x45d789) - d; poke(0x45d789, &v, 4); poke(0x45d1ec, &left, 1); g_army = more; }
    FN(void (THIS *)(int), 0x45d1c7)(o);
}
static void layout_info(void)
{
    layout_editors(); poke_jmp(0x4851c9, balloon); b1(0x4592af, 0x0c, 0); b1(0x4592b2, 0x1c, 0x28); poke_call(0x459392, vs_head); poke_call(0x4593b7, vs_title); poke_call(0x459451, vs_right); poke_call(0x459510, vs_row); poke_call(0x49acd6, dragons_load); poke_call(0x431487, clip_dirty); poke(0x43148c, "\x90", 1); poke_call(0x49adb8, dragons_come); poke_call(0x49adc0, dragons_flash); poke_call(0x49adcd, dragons_clash); poke_call(0x49addd, dragons_end); poke_call(0x48e47a, roll_print); poke_call(0x48e37b, roll_head); poke_call(0x48e390, roll_name); poke_jmp(0x48e549, roll_men); poke_call(0x48e762, end_picture); poke_call(0x4b0f12, sound_half); poke_jmp(0x4b0fb4, sound_title); poke_call(0x4ab372, sound_mode);
    { static const DWORD at[3][2] = { { 0x45ab57, 0x45ab9e }, { 0x4ac5de, 0x4ac632 }, { 0x4ad07c, 0x4ad0c7 } }; int k; for (k = 0; k < 3; k++) { poke_call(at[k][0], prisoner); poke_call(at[k][1], prisoner_menu); } }
    d4(0x46ca4c, 0xe0, ITEM_W); poke_call(0x46ca98, item_picture); d4(0x46cabf, 0x70, 0xa0); poke_call(0x46ca5b, item_window);      /* treasures: room for the description */
    static const DWORD w[3] = { 0x472736, 0x472a82, 0x472c70 }, x[3] = { 0x472754, 0x4729ff, 0x472bec }; int i;
    for (i = 0; i < 3; i++) { d4(w[i] + 1, 0x118, INFO_W); info_button(x[i], 0xe0, INFO_W - 0x10 - 56); }
    b1(0x472799, 0x28, 56); b1(0x472caf, 0x56, 6 * 19 + 10);
    b1(0x47253b, 0x44, 0x68); b1(0x472563, 0x54, 0x7c); d4(0x47257b, 0x104, 0x154); d4(0x472587, 0xd4, 0xfc);      /* the line above the biography */
    { DWORD a; for (a = 0x477467; a < 0x4775b7; a++) if (*(BYTE *)a == 0xe8 && a + 5 + *(int *)(a + 1) == 0x424467) { poke_call(a, hover_clear); break; } }
    poke_call(0x47759e, hover_ruler); poke_call(0x47877e, info_map_button);
    poke_call(0x477512, hover_colour); poke_call(0x47755a, hover_city); poke_call(0x4788b7, info_picture); poke_call(0x477c60, city_picture);
    city_info_old = keep_start(0x471821, 6); poke_jmp(0x471821, city_info); poke_jmp(0x471efc, officer_info);
    {
        static const struct { DWORD at; int old; } r[18] = { {0x48c77f, 0xe4}, {0x48c7bb, 0xe4}, {0x48c7e1, 0xd5}, {0x48c80e, 0xd5}, {0x48c94b, 0xb0}, {0x48c973, 0xb0}, {0x48c998, 0xb0}, {0x48c9ca, 0xd8}, {0x48c9f2, 0xd8},
            {0x48ca17, 0xd8}, {0x48cac7, 0x9c}, {0x48cb01, 0x9c}, {0x48cba6, 0x9c}, {0x48cc23, 0xb0}, {0x48cc86, 0xd8}, {0x48cdf4, 0x9c}, {0x48cbdf, 0x110}, {0x48ce4d, 0x110} };
        static const DWORD plate[5] = { 0x48c8b5, 0x48ca7b, 0x48caad, 0x48cb5b, 0x48cb8a }; int i;
        for (i = 0; i < 18; i++) d4(r[i].at + 1, r[i].old, r[i].old + 16);
        for (i = 0; i < 5; i++) poke_call(plate[i], invest_plate);
        b1(0x48cd02, 0x44, 0x5a); b1(0x48cd76, 0x44, 0x5a); poke_call(0x48c8db, new_button);
    }      /* domestic window */
    poke_call(0x45e584, army_open);
    {   /* army window: headings centred over their columns, short names for the kinds of troops */
        static const struct { DWORD at; int old, x; } h[11] = { {0x45d871, 0x128, 283}, {0x45d88c, 0x168, 386}, {0x45d8a7, 0x1b0, 479}, {0x45d8c2, 0x1e8, 552}, {0x45d8dd, 0x210, 590}, {0x45d8fb, 0x148, 348}, {0x45d919, 0x178, 396}, {0x45d937, 0x1a8, 449}, {0x45d955, 0x1d8, 493}, {0x45d973, 0x208, 541}, {0x45d991, 0x118, 312} };
        static const struct { DWORD at; int old, x; } wide[10] = { {0x45d21f, 0x240, 0x280}, {0x45d5a6, 0x240, 0x280}, {0x45ca91, 0xd8, 280}, {0x45d263, 0x1e4, 548}, {0x45d858, 0x144, 348}, {0x45c140, 0x148, 352}, {0x45c162, 0x178, 400}, {0x45c184, 0x1a8, 448}, {0x45c1a5, 0x1d8, 496}, {0x45c1c7, 0x208, 544} };
        static const char *const kind[7] = { "Inf.", "Cav.", "Xbow", "Strong", "Repeat", "Ram", "Catap." }; int i;
        for (i = 0; i < 11; i++) d4(h[i].at + 1, h[i].old, h[i].x);
        /* 64 pixels wider (640, as wide as the game's smallest screen): name buttons of 93 instead of 72, the longest Three Kingdoms name takes 86 */
        for (i = 0; i < 10; i++) d4(wide[i].at, wide[i].old, wide[i].x);
        b1(0x45d1ec, 0x20, 0); b1(0x45d3a7, 0x48, 93); b1(0x45d3b7, 0x48, 93); poke_call(0x45c814, new_button); poke_call(0x45db4d, new_button);
        b1(0x45d25f, 0x28, 0x20); b1(0x45d2e7, 0x28, 0x31); d4(0x45d2eb, 0x210, 583);      /* OK narrower, Cancel wider */
        d4(0x45d482, 0x1e8, 549); b1(0x45d476, 0x20, 28); d4(0x45d4fe, 0x20c, 580); b1(0x45d4f2, 0x28, 48);       /* Men narrower, Type wide enough for all kinds */
        d4(0x45bec2, 0x4e12c4, (int)kind); d4(0x45cd15, 0x4e12c4, (int)kind); d4(0x45d133, 0x4e12c4, (int)kind); d4(0x45dbdd, 0x4e12c4, (int)kind);
    }
    d4(0x46a4d6, 0xd0, 0x100); b1(0x46a2d5, 0x28, 46); b1(0x46a39e, 0x44, 94); poke(0x46a40a, "\xb8\x2e\0\0\0\x83\x7d\xd8\x02\x7c\x02\xb0\x8e\x90\x90", 15);     /* second deputy at 142, the others at 46 */
     b1(0x46a7c6, 0x68, 0x72); poke_call(0x46a919, new_button); b1(0x46a8c7, 0x38, 0x3e); b1(0x46aab8, 0x38, 0x3e);      /* unit window in battles: room for "Rep. Xbowmen", wider Cancel */
    {   /* line above the battlefield: room for longer names and labels */
/* left part 28 pixels narrower (its pictures stand closer), so that two names of 86 fit */
        static const struct { DWORD at; int old, x; } h[21] = { {0x44c167 + 2, 0xf0, 210}, {0x44c17d + 2, 0xf0, 210}, {0x44c204, 0x108, 237}, {0x44c23f, 0x108, 237}, {0x44c195, 0x1a0, 418}, {0x44c2fe, 0x1b4, 441}, {0x44c32f, 0x1b4, 441}, {0x44c1ab, 0x1e8, 492}, {0x44c397, 0x204, 520}, {0x44c3c6, 0x204, 520}, {0x44c1c1, 0x230, 563}, {0x44c42e, 0x24c, 590}, {0x44c45d, 0x24c, 590}, {0x44c272, 0x15c, 328}, {0x44c2a0, 0x15c, 328},
            {0x44c082, 0xa0, 135}, {0x44c0b2, 0xc4, 168}, {0x44c0d9, 0xc4, 168}, {0x46b72c, 0xec, 208}, {0x46b741, 0x198, 436}, {0x46b748, 0xe8, 204} }; int i;
        for (i = 0; i < 21; i++) d4(h[i].at + 1, h[i].old, h[i].x); b1(0x44c263, 0x40, 88); b1(0x44c1f5, 0x50, 88); b1(0x44c04f, 0x7c, 102); b1(0x44bfee, 0x20, 0x10); b1(0x44bff2, 0x58, 84); b1(0x44c018, 0x58, 84);
    }
    poke_call(0x472567, bio_plate); poke_call(0x4508fc, duel_name); poke_call(0x450989, duel_name); poke_call(0x4524b1, duel_picture);
    layout_tournament(); d4(0x4aa262, 5, 6); d4(0x4aa26f, 0x4edad8, (DWORD)g_mm);          /* main menu with a sixth entry */
    b1(0x4508d2, 0x40, 0x58); b1(0x450953, 0x40, 0x58); d4(0x45095a, 0x1c8, 0x1b0); d4(0x450980, 0x1c8, 0x1b0); d4(0x45092a, 0xe8, 0x100); d4(0x45093b, 0xf0, 0x108); d4(0x4509b3, 0x198, 0x180); d4(0x4509c7, 0x1a0, 0x188);
    talks_old = keep_start(0x4bd62e, 6); poke_jmp(0x4bd62e, talks); poke_jmp(0x42f730, talk_terms); poke_call(0x42e747, talk_years); poke_call(0x4bcf9d, talk_info);
    duel_say_old = keep_start(0x44fc10, 6); poke_jmp(0x44fc10, duel_say);
    duel_old = keep_start(0x451a25, 6); poke_jmp(0x451a25, duel);
    poke_jmp(0x471be8, war_info); poke_jmp(0x49d1f0, page_head); poke_jmp(0x49d4ed, page_civil); poke_jmp(0x49d672, page_army); poke_jmp(0x49d75f, page_gold);
}
static void layout_start(void)
{
    static const DWORD px[] = { 0x4073d4, 0x413818, 0x46cab3, 0x47b48c, 0x47b4dc }, ce[] = { 0x4168d5, 0x4168f5, 0x499a18 }; int i;
    for (i = 0; i < 5; i++) px_call(px[i], len_px);
    for (i = 0; i < 3; i++) poke_call(ce[i], len_cells);
    px_call(0x416252, menu_px);
    poke_jmp(0x483238, box_cells);
    layout_ruler_choice(); layout_names(); layout_lists(); layout_map(); layout_info();
}

#ifdef ALLYTEST
/* a ruler of the computer proposes something to the player: file Z:\\tmp\\ally holds the kind (0 alliance, 1 joint attack, 2 gift) */
/* ai_old: english.h */
static int g_stress, g_reply; static int __cdecl reply(int a) { return g_reply; } static void __cdecl no_wait(int n) { }
static void stress(void)
{
    int i, p, k, t, r; DWORD o; static const int kinds[] = { 0, 1, 2, 3, 0, 0 };
    for (p = 0; p < 21 && !FN(int (__cdecl *)(int), 0x47982c)(p); p++) ; poke_jmp(0x4bce10, reply); poke_jmp(0x49aab1, no_wait);
    for (i = 0; i < g_stress; i++) {
        k = kinds[i % 6]; t = i / 6 % 10; g_reply = i / 60 % 3 == 2;
        FN(void (__cdecl *)(void), 0x4b6cc1)(); FN(void (__cdecl *)(void), 0x4bf774)(); *(BYTE *)0x4faef3 = k; *(BYTE *)0x4faeb1 = p; *(BYTE *)0x4faeb0 = FN(int (__cdecl *)(int), 0x479ec3)(p); *(BYTE *)0x4faee0 = 1 + i % 5; *(BYTE *)0x4faeb2 = i % 43;
        r = FN(int (__cdecl *)(int, int, int, int, DWORD *), 0x4091b1)(3, 16, 18, 1, (DWORD *)0x57b698); o = *(DWORD *)0x57b698; { static DWORD had[64]; static int hn; if (r && hn < 64) had[hn++] = o; if (!r) { if (!hn) { logmsg("no envoy"); break; } o = had[i % hn]; } }
        *(BYTE *)0x4e9bbc = FN(int (__cdecl *)(int), 0x402f22)(o); *(DWORD *)0x4faebc = o; *(BYTE *)0x4faeef = FN(int (__cdecl *)(int), 0x4c0203)(k); FN(int (__cdecl *)(int, int), 0x4c07a8)(0, 0);
        if (t) { *(BYTE *)0x4faee1 = t - 1; *(DWORD *)0x4faee3 = t == 9 ? i % 20 : 1 + i; }
        logmsg("stress %d: kind %d terms %d %lu reply %d", i, k, *(BYTE *)0x4faee1, *(DWORD *)0x4faee3, g_reply);
        r = FN(int (__cdecl *)(void), 0x4bda6f)(); if (r && !k) FN(void (__cdecl *)(int, int, int, int), 0x4bf5ba)(*(BYTE *)0x4e9bb4, p, 1 + i % 5, 1);
    }
    logmsg("stress over"); *(BYTE *)0x4e9bbc = 0xff;
}
static int __cdecl ask_auto(int a) { logmsg("offer: ruler %d kind %d officer %lu terms %d %lu, turn %d", *(BYTE *)0x4faeb1, *(BYTE *)0x4faef3, *(DWORD *)0x4faebc, *(BYTE *)0x4faee1, *(DWORD *)0x4faee3, *(BYTE *)0x4e9bb4); return GetFileAttributesA("Z:\\tmp\\auto") != 0xffffffff ? 0 : ask_old(a); }
static void __cdecl ai_test(void)
{
    FILE *f = fopen("Z:\\tmp\\ally", "r"); int k = 0, p, t = 0, r, years = 3, who = -1, n = 0; DWORD o;
    if (f) {
        fscanf(f, "%d %d %d %d", &k, &t, &who, &g_stress); fclose(f); f = NULL; if (who < 0 || who == *(BYTE *)0x4e9bb4) n = 1;
        logmsg("test: turn of %d", *(BYTE *)0x4e9bb4);
    }
    if (n && g_stress) stress(); else if (n) { DeleteFileA("Z:\\tmp\\ally");
        for (p = 0; p < 21 && !FN(int (__cdecl *)(int), 0x47982c)(p); p++) ;
        logmsg("test: ruler %d to %d kind %d", *(BYTE *)0x4e9bb4, p, k);
        FN(void (__cdecl *)(void), 0x4b6cc1)(); FN(void (__cdecl *)(void), 0x4bf774)(); *(BYTE *)0x4faef3 = k; *(BYTE *)0x4faeb1 = p; *(BYTE *)0x4faeb0 = FN(int (__cdecl *)(int), 0x479ec3)(p); *(BYTE *)0x4faee0 = years; *(BYTE *)0x4faeb2 = 20;
        r = FN(int (__cdecl *)(int, int, int, int, DWORD *), 0x4091b1)(3, 16, 18, 1, (DWORD *)0x57b698); o = *(DWORD *)0x57b698; logmsg("test: %d officer %lu", r, (unsigned long)o);
        if (r) {
            *(BYTE *)0x4e9bbc = FN(int (__cdecl *)(int), 0x402f22)(o); *(DWORD *)0x4faebc = o; *(BYTE *)0x4faeef = FN(int (__cdecl *)(int), 0x4c0203)(k); FN(int (__cdecl *)(int, int), 0x4c07a8)(0, 0);
            if (t) { *(BYTE *)0x4faee1 = t - 1; *(DWORD *)0x4faee3 = t == 9 ? 3 : 12345; }
            logmsg("test: terms %d %lu", *(BYTE *)0x4faee1, *(DWORD *)0x4faee3);
            r = FN(int (__cdecl *)(void), 0x4bda6f)(); logmsg("test: answer %d", r);
            if (r && !k) FN(void (__cdecl *)(int, int, int, int), 0x4bf5ba)(*(BYTE *)0x4e9bb4, p, years, 1);
            logmsg("test: done");
        }
        *(BYTE *)0x4e9bbc = 0xff;
    }
    ai_old();
}
#endif
