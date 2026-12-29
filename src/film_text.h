/* ------------------------------------------------------------------ English in the opening film
 * San4_op.wmv is played untouched.  Its Japanese story text is painted into the pictures, so every decoded
 * picture is corrected here before it is shown: the ground behind a text is taken from the film itself, from the moment
 * just before the text appears (the scenes stand still), and the English is drawn on it with the fades of the original.
 * The opening credits and the title logo stay as they are.  Times are seconds from the first picture. */
#include "font.h"
#include "film_mask.h"
#define FT_W 640
#define FT_H 480
typedef struct { float on, full, off, gone; short x, y; BYTE st; const char *s; } FtLine;
typedef struct { float take, from, to; short x0, y0, x1, y1; float on, full; short low; } FtPatch;     /* on/full: a darkened box fades in, down to low; low -1: the ground is black */
static const DWORD ft_col[] = { 0xfee8d9, 0xcc6026, 0xb2b599, 0xb0b3a9, 0xb4b69c }, ft_edge[] = { 0x55200f, 0, 0x302e13, 0, 0x302e13 };
#define FT_END 9999.f
static const FtPatch ft_patch[] = {
    { 32.9f, 33.1f, 78.80f, 76, 176, 564, 312 },            /* the sunset */
    { 109.6f, 109.6f, 112.9f, 100, 226, 540, 252, 0, 0, -1 },         /* the flame */
    { 163.5f, 164.0f, 192.80f, 72, 322, 564, 412 },         /* below the map */
    { 193.10f, 193.12f, 197.80f, 198, 39, 380, 124, 193.13f, 193.57f, 109 },     /* Cao Cao */
    { 198.03f, 198.06f, 202.74f, 132, 199, 304, 284, 198.07f, 198.50f, 284 },    /* Yuan Shao */
    { 203.00f, 203.03f, 209.65f, 198, 357, 376, 440, 203.04f, 203.47f, 440 },    /* Yuan Shu */
    { 209.88f, 209.91f, 216.56f, 258, 39, 446, 124, 209.91f, 210.35f, 124 },     /* Sun Jian */
    { 216.75f, 216.78f, 223.46f, 338, 199, 516, 284, 216.78f, 217.22f, 284 },    /* Ma Teng */
    { 223.69f, 223.72f, 230.37f, 262, 357, 446, 440, 223.72f, 224.16f, 440 },    /* Gongsun Zan */
    { 235.24f, 235.24f, 246.36f, 76, 196, 564, 290, 0, 0, -1 },         /* the river */
};
#define FT_PATCHES (int)(sizeof ft_patch / sizeof *ft_patch)
static const FtLine ft_line[] = {
    { 33.30f, 34.60f, FT_END, 0, 82, 178, 0, "At the end of the 2nd century, the sun began to set on the once glorious Han." },
    { 40.07f, 41.33f, FT_END, 0, 82, 200, 0, "At court, eunuchs and the empresses' kin fought over the seat of power," },
    { 46.80f, 48.08f, FT_END, 0, 82, 222, 0, "and the rot at the center spread unrest to every corner of the land." },
    { 53.52f, 54.80f, FT_END, 0, 82, 244, 0, "The downtrodden people gathered around Zhang Jiao, leader of the Way of" },
    { 53.52f, 54.80f, FT_END, 0, 82, 266, 0, "Peace, and rose up as one..." },             /* with the line above: one phrase */
    { 60.28f, 61.53f, FT_END, 0, 255, 266, 0, "This was the \"Yellow Turban Rebellion\"." },
    { 67.00f, 68.22f, FT_END, 0, 82, 288, 0, "Its power spread like wildfire, shaking court and country alike." },
    { 109.90f, 110.22f, 112.32f, 112.62f, 126, 231, 1, "The flames shone with ambition and leapt into the souls of men." },
    { 164.12f, 165.60f, 173.93f, 173.94f, 96, 325, 2, "With the help of the lords, the Yellow Turbans were put down," },
    { 165.55f, 167.00f, 173.93f, 173.94f, 96, 347, 2, "but the authority of the Han lay in the dust," },
    { 167.00f, 168.55f, 173.93f, 173.94f, 96, 369, 2, "and nothing could halt the decline of the realm any longer." },
    { 174.20f, 175.12f, FT_END, 0, 96, 325, 2, "The Ten Eunuchs slew He Jin, the empress's kinsman. Luoyang was in chaos." },
    { 176.80f, 177.74f, FT_END, 0, 96, 347, 2, "Dong Zhuo of Xiliang saw his chance and marched his army on the capital." },
    { 179.62f, 180.54f, FT_END, 0, 96, 369, 2, "Backed by his great might, he enthroned Emperor Xian and seized all power." },
    { 182.78f, 183.74f, FT_END, 0, 96, 391, 2, "The worst tyranny since the founding of the Han was about to begin." },
    { 193.13f, 193.57f, FT_END, 0, 204, 43, 4, "\"An able minister in peace,\na crafty hero in chaos\",\nwho rose fighting the Yellow\nTurbans: Cao Cao of Chenliu." },
    { 198.07f, 198.50f, FT_END, 0, 136, 203, 4, "Son of a noble house that\ngave the realm its Three\nExcellencies for four\ngenerations:\nYuan Shao of Nanpi." },
    { 203.04f, 203.47f, FT_END, 0, 204, 361, 4, "With his cousin Yuan Shao\nhe played a great part in\nslaying the Ten Eunuchs:\nYuan Shu of Wan." },
    { 209.91f, 210.35f, FT_END, 0, 262, 43, 4, "Descendant of Sun Wu, the\nmaster of the art of war,\nand famed as a mighty hero:\nSun Jian of Changsha." },
    { 216.78f, 217.22f, FT_END, 0, 342, 203, 4, "Descendant of Ma Yuan,\nwho helped to found\nthe Later Han:\nMa Teng of Xiliang." },
    { 223.72f, 224.16f, FT_END, 0, 266, 361, 4, "Victor over the Wuhuan\nand Xianbei, known as the\n\"White Horse General\":\nGongsun Zan of Beiping." },
    { 235.30f, 235.84f, 245.95f, 246.33f, 104, 209, 3, "On the bed of the eternal river, others too awaited their time to soar:" },
    { 237.60f, 237.97f, 245.95f, 246.33f, 104, 231, 3, "the jiaolong, dragons of the deep." },
    { 239.90f, 240.33f, 245.95f, 246.33f, 104, 253, 3, "They too gathered strength to ride wind and cloud as dragons of the heavens..." },
};
/* place names on the map: x, y, w, h of the Japanese, then the English */
static const struct { const unsigned long long *m; short x, y, w, h, tx, ty; DWORD col; const char *s; } ft_name[] = {
    { g_fm_xiliang, 158, 94, 32, 12, 153, 92, 0x745a30, "Xiliang" }, { g_fm_nanpi, 340, 109, 32, 13, 339, 107, 0xb0b69c, "Nanpi" },
    { g_fm_chenliu, 326, 199, 31, 14, 321, 198, 0xb0b69c, "Chenliu" }, { g_fm_changan, 239, 217, 32, 14, 232, 217, 0xb0b69c, "Chang'an" },
    { g_fm_wan, 295, 231, 15, 14, 296, 229, 0xb0b69c, "Wan" }, { g_fm_changsha, 335, 301, 32, 14, 325, 300, 0xb0b1a8, "Changsha" },
    { g_fm_beiping, 370, 64, 33, 16, 362, 61, 0xb0b69c, "Beiping" },
};
#define FT_NAMES 7
#define FT_NW 64
#define FT_NH 24
static struct { DWORD *end[2]; DWORD *save[FT_PATCHES]; BYTE taken[FT_PATCHES], have_map; double shift, last; int shift_known; DWORD map[FT_NAMES][FT_NH][FT_NW]; } T;

static void ft_reset(void) { int i; for (i = 0; i < FT_PATCHES; i++) free(T.save[i]); free(T.end[0]); free(T.end[1]); memset(&T, 0, sizeof T); }
static DWORD ft_mix(DWORD a, DWORD b, int k)     /* k 0..256 of b */
{ return (((a & 0xff00ff) * (256 - k) + (b & 0xff00ff) * k) >> 8 & 0xff00ff) | (((a & 0xff00) * (256 - k) + (b & 0xff00) * k) >> 8 & 0xff00); }
static int ft_sum(DWORD a) { return (a & 255) + (a >> 8 & 255) + (a >> 16 & 255); }
static int ft_far(DWORD a, DWORD b) { return abs((int)(a & 255) - (int)(b & 255)) + abs((int)(a >> 8 & 255) - (int)(b >> 8 & 255)) + abs((int)(a >> 16 & 255) - (int)(b >> 16 & 255)); }
static int ft_ramp(float a, float b, double t) { return t <= a ? 0 : t >= b ? 256 : (int)((t - a) / (b - a) * 256); }
/* one bit per pixel of a line, so that letters and their edge can be told apart */
static BYTE ft_bits[24][FT_W];
static void ft_draw(DWORD *px, int x, int y, const char *s, DWORD col, DWORD edge, int k, int edged)
{
    int i, j, b, x0 = x, w; const char *p;
    while (*s) {
        memset(ft_bits, 0, sizeof ft_bits);
        for (p = s, w = x0; *p && *p != '\n'; p++) {
            int c = (BYTE)*p - 32, open = *p == '"' && (p == s || p[-1] == ' '), gw = g_font[c].w - 1;       /* an opening quotation mark leans the other way */
            for (j = 0; j < 16; j++) for (b = 0; b < 16; b++) if (g_font[c].r[j] & (0x8000 >> (open && b < gw ? gw - 1 - b : b)) && w + b > 0 && w + b < FT_W - 1) {
                int u, v; ft_bits[j + 1][w + b] = 2;
                if (edged) for (v = 0; v < 3; v++) for (u = -1; u < 2; u++) ft_bits[j + v][w + b + u] |= 1;
            }
            w += c ? g_font[c].w : 5;
        }
        for (j = 0; j < 18; j++) if (y + j - 1 >= 0 && y + j - 1 < FT_H) for (i = 0; i < FT_W; i++) if (ft_bits[j][i]) {
            DWORD *q = px + (y + j - 1) * FT_W + i; if (edged == 2 && !(ft_bits[j][i] & 2) && ft_sum(*q) < 12) continue; *q = ft_mix(*q, ft_bits[j][i] & 2 ? col : edge, k); }
        y += 16; s = *p ? p + 1 : p;
    }
}
static int ft_masked(int n, int x, int y)        /* a pixel of the Japanese name, or right beside one */
{
    int u; if (y < 0 || y >= ft_name[n].h) return 0;
    for (u = -1; u <= 1; u++) if (x + u >= 0 && x + u < ft_name[n].w && ft_name[n].m[y] >> (x + u) & 1) return 1;
    return 0;
}
static BYTE ft_keep[FT_NH][FT_NW];               /* pixels where something else stands in front of the map now */
static int ft_free(int a, int b, int part)        /* is the map really what one sees around here?  part: tenths that may differ */
{
    int u, v, c = 0, all = 0; if (ft_keep[b][a]) return 0;
    for (v = -2; v <= 2; v++) for (u = -2; u <= 2; u++) if (a + u >= 0 && a + u < FT_NW && b + v >= 0 && b + v < FT_NH) { all++; c += ft_keep[b + v][a + u]; }
    return c * 10 < all * part;
}
static void ft_names(DWORD *px, double t)
{
    static const signed char way[][2] = { {2,0},{-2,0},{0,2},{0,-2},{2,2},{-2,-2},{2,-2},{-2,2},{4,0},{-4,0},{0,4},{0,-4},{4,2},{-4,2},{4,-2},{-4,-2},{2,4},{-2,4},{2,-4},{-2,-4},{4,4},{-4,-4},{4,-4},{-4,4},{6,0},{-6,0},{0,6},{0,-6},{6,2},{-6,2},{6,-2},{-6,-2},{8,0},{-8,0},{0,8},{0,-8},{10,0},{-10,0},{0,10},{0,-10} };
    static DWORD work[FT_NH][FT_NW];
    int n, x, y, i, light = 256;
    if (t < 163.10 || t > 233.5) {                  /* the whole map fades: how bright is it now?  a piece of the sea below, against its full light */
        int s = 0; for (y = 340; y < 420; y += 2) for (x = 242; x < 288; x++) s += ft_sum(px[y * FT_W + x]);
        light = s / (40 * 46) * 256 / 205; if (light > 256) light = 256; if (light < 6) return;
    }
    for (n = 0; n < FT_NAMES; n++) {
        int ox = ft_name[n].x - 14, oy = ft_name[n].y - 6; DWORD (*map)[FT_NW] = T.map[n];
        for (y = 0; y < FT_NH; y++) memcpy(work[y], px + (oy + y) * FT_W + ox, FT_NW * 4);
        if (T.have_map) for (y = 0; y < FT_NH; y++) for (x = 0; x < FT_NW; x++) ft_keep[y][x] = ft_far(work[y][x], ft_mix(0, map[y][x], light)) > 100 * light / 256;
        else memset(ft_keep, 0, sizeof ft_keep);
        if (!T.have_map && t > 163.2 && t < 164) for (y = 0; y < FT_NH; y++) memcpy(map[y], work[y], FT_NW * 4);
        if ((n == 2 || n == 4) && t > 186) continue;            /* Dong Zhuo sits on them for good */
        if (n == 0 && t > 192.8) { for (i = 0, y = 0; y < FT_NH; y++) for (x = 14; x < 54; x++) i += ft_keep[y][x]; if (i > FT_NH * 40 / 4) continue; }      /* Cao Cao's portrait stands on it */
        /* something in front of the name (Dong Zhuo, a portrait): where most of the surroundings changed, nothing is touched */
        for (y = 0; y < ft_name[n].h; y++) for (x = -1; x <= ft_name[n].w; x++) if (ft_masked(n, x, y)) {
            DWORD *q = px + (ft_name[n].y + y) * FT_W + ft_name[n].x + x;
            if (!ft_free(x + 14, y + 6, 3)) continue;
            for (i = 0; i < (int)(sizeof way / sizeof *way); i++) {
                int u = x + way[i][0], v = y + way[i][1], a = u + 14, b = v + 6;
                if (a < 0 || a >= FT_NW || b < 0 || b >= FT_NH || ft_masked(n, u, v) || ft_keep[b][a]) continue;
                *q = work[b][a]; break;
            }
        }
        {
            const char *s; int w = ft_name[n].tx; DWORD col = ft_mix(0, ft_name[n].col, light);
            if (n == 6) ft_draw(px, w, ft_name[n].ty, ft_name[n].s, col, ft_mix(0, 0x302e13, light), 256, 1);     /* on a busy ground: with an edge */
            for (s = ft_name[n].s; *s && n != 6; w += g_font[(BYTE)*s++ - 32].w) for (y = 0; y < 16; y++) for (x = 0; x < 16; x++) if (g_font[(BYTE)*s - 32].r[y] & (0x8000 >> x)) {
                int a = w + x - ox, b = ft_name[n].ty + y - oy;
                if (a < 0 || a >= FT_NW || b < 0 || b >= FT_NH) continue;
                if (ft_free(a, b, 3)) px[(ft_name[n].ty + y) * FT_W + w + x] = col;
            }
        }
    }
    if (t > 163.3 && t < 164) T.have_map = 1;
}
/* px: 640 x 480, first row on top, 0x00rrggbb */
static void film_text(DWORD *px, double t)
{
    int i, x, y;
    if (t < T.last - 1) ft_reset();                 /* played from the start again */
    T.last = t;
    if (!T.shift_known && t > 3 && t < 7.2) {       /* is the clock of the film right?  the first credit line is half lit at 5.27 */
        int s = 0; for (x = 125; x < 512; x += 3) for (y = 190; y < 208; y += 3) s += ft_sum(px[y * FT_W + x]);
        if (s > 130 * 6 * 160 && T.have_map == 2) { T.have_map = 0; T.shift_known = 1; T.shift = t - 5.27; if (T.shift > 1.5 || T.shift < -1.5) T.shift = 0; }
        else if (s < 130 * 6 * 20) T.have_map = 2;  /* seen dark before */
    }
    if (T.have_map == 2 && t > 7.2) T.have_map = 0;
    t -= T.shift + .001; if (t < 30 || t > 250) return;
    if (t > 162.4 && t < 235.4) ft_names(px, t);
    for (i = 0; i < FT_PATCHES; i++) {
        const FtPatch *p = ft_patch + i; int w = p->x1 - p->x0, h = p->y1 - p->y0, dark;
        if (t < p->take || t > p->to) continue;
        if (!T.taken[i] && p->low >= 0 && t > p->from + .15) continue;                 /* too late: better the original than a wrong ground */
        if (!T.save[i] && !(T.save[i] = malloc(w * h * 4))) continue;
        if (p->low < 0 && !T.taken[i]) { memset(T.save[i], 0, w * h * 4); T.taken[i] = 1; }
        if (t < p->from || !T.taken[i]) { for (y = 0; y < h; y++) memcpy(T.save[i] + y * w, px + (p->y0 + y) * FT_W + p->x0, w * 4); T.taken[i] = 1; }
        if (t < p->from) continue;
        dark = p->full ? ft_ramp(p->on, p->full, t) * 118 / 256 : 0;
        for (y = 0; y < h; y++) for (x = 0; x < w; x++) px[(p->y0 + y) * FT_W + p->x0 + x] = dark && p->y0 + y < p->low ? ft_mix(T.save[i][y * w + x], 0, dark) : T.save[i][y * w + x];
        for (x = 0; x < (int)(sizeof ft_line / sizeof *ft_line); x++) {
            const FtLine *l = ft_line + x; int k;
            if (l->on < p->from || l->on > p->to || t < l->on || (l->gone && t >= l->gone)) continue;
            k = ft_ramp(l->on, l->full, t); if (l->gone) k = min(k, 256 - ft_ramp(l->off, l->gone, t));
            ft_draw(px, l->x, l->y, l->s, ft_col[l->st], ft_edge[l->st], k, l->st != 1 && l->st != 3);
        }
    }
}

/* San4_ed.wmv, the closing film: five captions at the bottom edge and three in a box, all of them simply switched on
 * and off over a ground that stands still.  The Japanese always comes on a darkened plate, so the picture itself tells
 * when: while the plate is not there the ground is kept, and while it is there the kept ground is darkened and
 * lettered in English.  The time only chooses the text. */
static void film_text_end(DWORD *px, double t)
{
    static const struct { short x0, y0, x1, y1, light; float from, to; } pl[2] = { { 160, 420, 480, 440, 320, 21.0f, 69.0f }, { 215, 328, 423, 364, 390, 158.2f, 180.8f } };
    static const struct { float mid; const char *s; } say[8] = {
        { 26.5f, "The envoys, who broke every deadlock with wit and eloquence..." },
        { 35.6f, "The warriors, who crushed the enemy like raging demons..." },
        { 44.7f, "The strategists, whose careful schemes led the way to victory..." },
        { 53.8f, "The nameless soldiers, who endured the cruelest of battles..." },
        { 63.0f, "Countless glories, won by talents of every kind under one banner." },
        { 162.1f, "The victorious army\nreturns home in triumph." },
        { 169.1f, "The officials at home,\nwho gave them steady support..." },
        { 176.1f, "Gratitude to everyone who\nhelped to bring peace..." },
    };
    int k, i, x, y, w, h, s = 0, best = 0; if (t < T.last - 1) ft_reset(); T.last = t;
    k = t < 100 ? 0 : 1; if (t < pl[k].from || t > pl[k].to) return;
    w = pl[k].x1 - pl[k].x0; h = pl[k].y1 - pl[k].y0;
    for (y = 1; y < h - 1; y++) for (x = 10; x < w - 10; x++) s += ft_sum(px[(pl[k].y0 + y) * FT_W + pl[k].x0 + x]);
    if (s / ((h - 2) * (w - 20)) >= pl[k].light) {
        if (!T.end[k]) T.end[k] = malloc(w * h * 4);
        if (T.end[k]) for (y = 0; y < h; y++) memcpy(T.end[k] + y * w, px + (pl[k].y0 + y) * FT_W + pl[k].x0, w * 4);
        return;
    }
    if (!T.end[k]) return;
    if (!k) for (y = pl[k].y0; y < pl[k].y1; y++) for (x = 100; x < 540; x++) px[y * FT_W + x] = 0;        /* the lines are wider than the picture */
    for (y = 0; y < h; y++) for (x = 0; x < w; x++) px[(pl[k].y0 + y) * FT_W + pl[k].x0 + x] = ft_mix(T.end[k][y * w + x], 0, 128);
    for (i = 1; i < 8; i++) if (fabs(t - say[i].mid) < fabs(t - say[best].mid)) best = i;
    if (k) ft_draw(px, 222, 330, say[best].s, 0xfbf7ce, 0x433e1a, 256, 1);
    else { const char *c; for (w = 0, c = say[best].s; *c; c++) w += *c == ' ' ? 5 : g_font[(BYTE)*c - 32].w; ft_draw(px, 320 - w / 2, 422, say[best].s, 0xfeefee, 0x430906, 256, 2); }
}
