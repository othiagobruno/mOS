/* mOS — Photo Booth: fotos com a webcam (UVC, kernel/dev/uvc.c via uvc_k.h), com a imagem ao vivo espelhada,
 * disparo com contagem 3-2-1 e flash na tela, modos Foto e Sequência de 4 (montada numa grade 2×2) e nove efeitos
 * com prévias ao vivo (Normal, Sépia, Preto e Branco, Cores Invertidas, Quadrinhos, Lápis de Cor, Espelho, Olho de
 * Peixe, Redemoinho). As fotos ficam em ~/Imagens/Photo Booth (PNG) e aparecem na tira de baixo; clicar abre a foto,
 * com Apagar (vai para a Lixeira) e Mostrar no Arquivos. Sem câmera, o app avisa e continua mostrando as fotos.
 *
 * A primeira parte (conversão de cor, tabelas Huffman do MJPEG e efeitos) não depende do kernel e é testada no host
 * por tools/photobooth_host.c (compila este arquivo com -DMOS_HOST_TEST). Código original do mOS (MIT). */
#ifdef MOS_HOST_TEST
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
typedef uint8_t u8;
typedef uint16_t u16;
typedef uint32_t u32;
typedef int32_t i32;
typedef uint64_t u64;
typedef int64_t i64;
typedef size_t usize;
#else
#include "kit.h"
#include "uvc_k.h"
#include "syscall.h"
#endif

/* ============================================================ parte pura (host e kernel) */
#define PB_RGB(r, g, b) (0xFF000000u | (u32)(r) << 16 | (u32)(g) << 8 | (u32)(b))
static inline int pb_clamp8(int v) { return v < 0 ? 0 : v > 255 ? 255 : v; }

/* ------------------------------------------------------------ YUV (BT.601, faixa limitada) -> RGB, inteiros */
static inline u32 pb_yuv(int y, int u, int v) {
    int c = 298 * (y - 16), d = u - 128, e = v - 128;
    return PB_RGB(pb_clamp8((c + 409 * e + 128) >> 8), pb_clamp8((c - 100 * d - 208 * e + 128) >> 8), pb_clamp8((c + 516 * d + 128) >> 8));
}
/* YUY2 (Y0 U Y1 V) sw×sh -> RGB (sw/step)×(sh/step), espelhado na horizontal se mirror; step 1, 2 ou 4 */
static void pb_yuy2_rgb(const u8 *src, int sw, int sh, int step, bool mirror, u32 *dst, int dstride) {
    int dw = sw / step, dh = sh / step;
    for (int y = 0; y < dh; y++) {
        const u8 *row = src + (usize)(y * step) * sw * 2;
        u32 *o = dst + (usize)y * dstride;
        for (int x = 0; x < dw; x++) {
            int sx = x * step;
            const u8 *p = row + (sx & ~1) * 2;
            int yy = (sx & 1) ? p[2] : p[0];
            o[mirror ? dw - 1 - x : x] = pb_yuv(yy, p[1], p[3]);
        }
    }
}
/* NV12 (plano Y, depois U V intercalados em meia resolução) -> RGB */
static void pb_nv12_rgb(const u8 *src, int sw, int sh, int step, bool mirror, u32 *dst, int dstride) {
    int dw = sw / step, dh = sh / step;
    const u8 *uv = src + (usize)sw * sh;
    for (int y = 0; y < dh; y++) {
        int sy = y * step;
        const u8 *yr = src + (usize)sy * sw, *cr = uv + (usize)(sy / 2) * sw;
        u32 *o = dst + (usize)y * dstride;
        for (int x = 0; x < dw; x++) {
            int sx = x * step;
            o[mirror ? dw - 1 - x : x] = pb_yuv(yr[sx], cr[sx & ~1], cr[(sx & ~1) + 1]);
        }
    }
}

/* ------------------------------------------------------------ MJPEG: as câmeras UVC costumam mandar o JPEG sem DHT
 * (as tabelas ficam implícitas, as do anexo K.3 da ISO/IEC 10918-1). pb_jpeg_fix insere essas tabelas antes do SOS. */
static const u8 pb_dht[] = {
    0xFF, 0xC4, 0x01, 0xA2,
    /* DC luminância */
    0x00, 0, 1, 5, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11,
    /* DC crominância */
    0x01, 0, 3, 1, 1, 1, 1, 1, 1, 1, 1, 1, 0, 0, 0, 0, 0, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11,
    /* AC luminância */
    0x10, 0, 2, 1, 3, 3, 2, 4, 3, 5, 5, 4, 4, 0, 0, 1, 0x7d,
    0x01, 0x02, 0x03, 0x00, 0x04, 0x11, 0x05, 0x12, 0x21, 0x31, 0x41, 0x06, 0x13, 0x51, 0x61, 0x07,
    0x22, 0x71, 0x14, 0x32, 0x81, 0x91, 0xa1, 0x08, 0x23, 0x42, 0xb1, 0xc1, 0x15, 0x52, 0xd1, 0xf0,
    0x24, 0x33, 0x62, 0x72, 0x82, 0x09, 0x0a, 0x16, 0x17, 0x18, 0x19, 0x1a, 0x25, 0x26, 0x27, 0x28,
    0x29, 0x2a, 0x34, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48, 0x49,
    0x4a, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5a, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68, 0x69,
    0x6a, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7a, 0x83, 0x84, 0x85, 0x86, 0x87, 0x88, 0x89,
    0x8a, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9a, 0xa2, 0xa3, 0xa4, 0xa5, 0xa6, 0xa7,
    0xa8, 0xa9, 0xaa, 0xb2, 0xb3, 0xb4, 0xb5, 0xb6, 0xb7, 0xb8, 0xb9, 0xba, 0xc2, 0xc3, 0xc4, 0xc5,
    0xc6, 0xc7, 0xc8, 0xc9, 0xca, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xd8, 0xd9, 0xda, 0xe1, 0xe2,
    0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9, 0xea, 0xf1, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7, 0xf8,
    0xf9, 0xfa,
    /* AC crominância */
    0x11, 0, 2, 1, 2, 4, 4, 3, 4, 7, 5, 4, 4, 0, 1, 2, 0x77,
    0x00, 0x01, 0x02, 0x03, 0x11, 0x04, 0x05, 0x21, 0x31, 0x06, 0x12, 0x41, 0x51, 0x07, 0x61, 0x71,
    0x13, 0x22, 0x32, 0x81, 0x08, 0x14, 0x42, 0x91, 0xa1, 0xb1, 0xc1, 0x09, 0x23, 0x33, 0x52, 0xf0,
    0x15, 0x62, 0x72, 0xd1, 0x0a, 0x16, 0x24, 0x34, 0xe1, 0x25, 0xf1, 0x17, 0x18, 0x19, 0x1a, 0x26,
    0x27, 0x28, 0x29, 0x2a, 0x35, 0x36, 0x37, 0x38, 0x39, 0x3a, 0x43, 0x44, 0x45, 0x46, 0x47, 0x48,
    0x49, 0x4a, 0x53, 0x54, 0x55, 0x56, 0x57, 0x58, 0x59, 0x5a, 0x63, 0x64, 0x65, 0x66, 0x67, 0x68,
    0x69, 0x6a, 0x73, 0x74, 0x75, 0x76, 0x77, 0x78, 0x79, 0x7a, 0x82, 0x83, 0x84, 0x85, 0x86, 0x87,
    0x88, 0x89, 0x8a, 0x92, 0x93, 0x94, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9a, 0xa2, 0xa3, 0xa4, 0xa5,
    0xa6, 0xa7, 0xa8, 0xa9, 0xaa, 0xb2, 0xb3, 0xb4, 0xb5, 0xb6, 0xb7, 0xb8, 0xb9, 0xba, 0xc2, 0xc3,
    0xc4, 0xc5, 0xc6, 0xc7, 0xc8, 0xc9, 0xca, 0xd2, 0xd3, 0xd4, 0xd5, 0xd6, 0xd7, 0xd8, 0xd9, 0xda,
    0xe2, 0xe3, 0xe4, 0xe5, 0xe6, 0xe7, 0xe8, 0xe9, 0xea, 0xf2, 0xf3, 0xf4, 0xf5, 0xf6, 0xf7, 0xf8,
    0xf9, 0xfa,
};
/* posição do SOS (0xFFDA) se o JPEG não tem DHT antes dele; 0 se já tem ou não é JPEG */
static u32 pb_jpeg_needs_dht(const u8 *d, u32 n) {
    if (n < 4 || d[0] != 0xFF || d[1] != 0xD8) return 0;
    u32 pos = 2;
    while (pos + 4 <= n) {
        if (d[pos] != 0xFF) return 0;
        u8 m = d[pos + 1];
        if (m == 0xFF) { pos++; continue; }
        if (m == 0xC4) return 0;
        if (m == 0xDA) return pos;
        if (m == 0xD9) return 0;
        if ((m >= 0xD0 && m <= 0xD7) || m == 0x01) { pos += 2; continue; }
        pos += 2 + ((u32)d[pos + 2] << 8 | d[pos + 3]);
    }
    return 0;
}
/* copia o JPEG para out com as tabelas inseridas antes do SOS; devolve o tamanho novo (0 = não precisa ou não cabe) */
static u32 pb_jpeg_fix(const u8 *d, u32 n, u8 *out, u32 cap) {
    u32 sos = pb_jpeg_needs_dht(d, n);
    if (!sos || n + sizeof pb_dht > cap) return 0;
    memcpy(out, d, sos);
    memcpy(out + sos, pb_dht, sizeof pb_dht);
    memcpy(out + sos + sizeof pb_dht, d + sos, n - sos);
    return n + (u32)sizeof pb_dht;
}

/* ------------------------------------------------------------ efeitos */
enum { FX_NORMAL, FX_SEPIA, FX_PB, FX_INVERT, FX_COMIC, FX_PENCIL, FX_MIRROR, FX_FISHEYE, FX_TWIRL, FX_N };
static const char *const pb_fx_name[FX_N] = {"Normal", "Sépia", "Preto e Branco", "Cores Invertidas", "Quadrinhos",
                                             "Lápis de Cor", "Espelho", "Olho de Peixe", "Redemoinho"};
static inline int pb_luma(u32 p) { return (int)((((p >> 16) & 255) * 77 + ((p >> 8) & 255) * 150 + (p & 255) * 29) >> 8); }
static inline bool pb_fx_is_map(int fx) { return fx == FX_MIRROR || fx == FX_FISHEYE || fx == FX_TWIRL; }

/* matemática em double sem libm (só para montar os mapas, uma vez por tamanho) */
static double pb_sqrt(double x) {
    if (x <= 0) return 0;
    double r = x > 1 ? x : 1;
    for (int i = 0; i < 40; i++) { double n = 0.5 * (r + x / r); if (n == r) break; r = n; }
    return r;
}
static double pb_sin(double x) {
    const double pi = 3.14159265358979323846;
    while (x > pi) x -= 2 * pi;
    while (x < -pi) x += 2 * pi;
    double x2 = x * x, t = x, s = x;
    for (int i = 1; i < 12; i++) { t *= -x2 / ((2 * i) * (2 * i + 1)); s += t; }
    return s;
}
static double pb_cos(double x) { return pb_sin(x + 1.57079632679489661923); }

/* mapa de distorção: para cada pixel do destino, o índice do pixel de origem (mesmo tamanho w×h, stride w) */
static void pb_map_build(int fx, int w, int h, u32 *map) {
    double cx = (w - 1) / 2.0, cy = (h - 1) / 2.0, R = (w < h ? w : h) * 0.5;
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            double sx = x, sy = y;
            if (fx == FX_MIRROR) sx = x < w / 2 ? x : w - 1 - x;
            else {
                double dx = x - cx, dy = y - cy, r = pb_sqrt(dx * dx + dy * dy);
                if (r < R && r > 0) {
                    double t = r / R;
                    if (fx == FX_FISHEYE) {   /* o centro aumenta: a origem fica mais perto do centro */
                        double k = t * (0.35 + 0.65 * t);
                        sx = cx + dx * k / t; sy = cy + dy * k / t;
                    } else {                  /* redemoinho: gira mais perto do centro */
                        double a = 2.6 * (1 - t) * (1 - t), c = pb_cos(a), s = pb_sin(a);
                        sx = cx + dx * c - dy * s; sy = cy + dx * s + dy * c;
                    }
                }
            }
            int ix = (int)(sx + 0.5), iy = (int)(sy + 0.5);
            if (ix < 0) ix = 0;
            if (ix >= w) ix = w - 1;
            if (iy < 0) iy = 0;
            if (iy >= h) iy = h - 1;
            map[(u32)y * w + x] = (u32)iy * w + ix;
        }
}

/* aplica o efeito: src e dst w×h com stride w (dst ≠ src); map só para os efeitos de distorção (pb_map_build) */
static void pb_fx_apply(int fx, const u32 *src, int w, int h, u32 *dst, const u32 *map) {
    u32 n = (u32)w * h;
    switch (fx) {
    case FX_SEPIA:
        for (u32 i = 0; i < n; i++) {
            int l = pb_luma(src[i]);
            dst[i] = PB_RGB(pb_clamp8(l * 280 / 256 + 20), pb_clamp8(l * 230 / 256 + 10), pb_clamp8(l * 170 / 256));
        }
        break;
    case FX_PB:
        for (u32 i = 0; i < n; i++) {
            int l = pb_clamp8((pb_luma(src[i]) - 128) * 300 / 256 + 128);   /* um pouco mais de contraste */
            dst[i] = PB_RGB(l, l, l);
        }
        break;
    case FX_INVERT:
        for (u32 i = 0; i < n; i++) dst[i] = 0xFF000000u | (~src[i] & 0xFFFFFFu);
        break;
    case FX_COMIC:
    case FX_PENCIL:
        for (int y = 0; y < h; y++)
            for (int x = 0; x < w; x++) {
                int xl = x ? x - 1 : x, xr = x + 1 < w ? x + 1 : x, yu = y ? y - 1 : y, yd = y + 1 < h ? y + 1 : y;
                int gx = pb_luma(src[(u32)y * w + xr]) - pb_luma(src[(u32)y * w + xl]);
                int gy = pb_luma(src[(u32)yd * w + x]) - pb_luma(src[(u32)yu * w + x]);
                int e = (gx < 0 ? -gx : gx) + (gy < 0 ? -gy : gy);   /* 0..510 */
                u32 p = src[(u32)y * w + x];
                int r = (p >> 16) & 255, g = (p >> 8) & 255, b = p & 255;
                if (fx == FX_COMIC) {   /* cores em 4 níveis e contorno preto */
                    if (e > 60) { dst[(u32)y * w + x] = PB_RGB(0, 0, 0); continue; }
                    r = (r >> 6) * 85; g = (g >> 6) * 85; b = (b >> 6) * 85;
                    dst[(u32)y * w + x] = PB_RGB(r, g, b);
                } else {                /* papel branco, traço com a cor do pixel onde há borda */
                    int k = e * 3 > 255 ? 255 : e * 3;
                    dst[(u32)y * w + x] = PB_RGB(255 - ((255 - r) * k >> 8), 255 - ((255 - g) * k >> 8), 255 - ((255 - b) * k >> 8));
                }
            }
        break;
    case FX_MIRROR:
    case FX_FISHEYE:
    case FX_TWIRL:
        if (map) { for (u32 i = 0; i < n; i++) dst[i] = src[map[i]]; break; }
        /* fallthrough */
    default:
        memcpy(dst, src, (usize)n * 4);
        break;
    }
}

#ifndef MOS_HOST_TEST
/* ============================================================ app (kernel) */
u8 *png_encode_rgba(const u8 *rgba, int w, int h, usize *len);   /* kernel/web/canvas.c */

extern app_t app_photobooth;
#define MAXP 256
#define PREV_MAXW 640
#define FULL_MAXW 1280
#define THUMB_H 64
#define STRIP_H 92
#define BAR_H 64

typedef struct { char path[220], name[100]; u64 mtime; surface_t *thumb; bool failed; } pbphoto_t;
typedef struct { int w, h, fx; u32 *map; } pbmap_t;
enum { ST_IDLE, ST_COUNT, ST_SEQ };

static struct {
    window_t *w;
    /* câmera */
    int ncam, cam_sel, hd;          /* hd: identificador do uvc_k_open (-1 = fechada) */
    int cam_err;                    /* último erro do open (para a mensagem) */
    u64 next_try;
    u8 *rbuf, *raw;                 /* leitura e o último quadro completo */
    u32 rcap, raw_len, raw_fourcc, raw_w, raw_h;
    u8 *jfix;                       /* JPEG com DHT inserido */
    u32 jcap;
    surface_t *prev;                /* prévia espelhada (largura <= PREV_MAXW) */
    surface_t *fxout;               /* prévia com o efeito */
    surface_t *small, *grid[FX_N];  /* grade de efeitos */
    u64 seq, fx_seq, grid_seq;
    pbmap_t map_prev, map_grid[FX_N];   /* um mapa por efeito de distorção na grade */
    char cam_names[4][64];
    const char *cam_items[4];
    /* estado */
    int fx, mode;                   /* mode 0 foto, 1 sequência de 4 */
    bool effects;                   /* grade de efeitos aberta */
    int state, shot;
    u64 t0, next_shot, flash_t;
    surface_t *shots[4];
    /* fotos */
    pbphoto_t p[MAXP];
    int n, view, scroll;            /* view: foto aberta (-1 = câmera) */
    surface_t *big;
    int big_for;
} V = {.hd = -1, .view = -1, .big_for = -1};

static const char *photo_dir(void) {
    static char d[200];
    snprintf(d, sizeof d, "%s/Imagens/Photo Booth", CUR_HOME);
    vfs_mkdir(d);
    return d;
}

/* ------------------------------------------------------------ fotos */
static void free_photos(void) {
    for (int i = 0; i < V.n; i++) if (V.p[i].thumb) { surface_free(V.p[i].thumb); V.p[i].thumb = NULL; }
    V.n = 0;
    if (V.big) { surface_free(V.big); V.big = NULL; }
    V.big_for = -1;
}
static void scan(void) {
    char keep[220] = "";
    if (V.view >= 0 && V.view < V.n) snprintf(keep, sizeof keep, "%s", V.p[V.view].path);
    /* as miniaturas já feitas continuam (casadas pelo caminho) */
    static pbphoto_t old[MAXP];
    int nold = V.n;
    memcpy(old, V.p, sizeof(pbphoto_t) * nold);
    V.n = 0;
    if (V.big) { surface_free(V.big); V.big = NULL; }
    V.big_for = -1;
    vnode_t *d = vfs_lookup(photo_dir());
    for (vnode_t *c = d && d->dir ? d->child : NULL; c && V.n < MAXP; c = c->next) {
        if (c->dir || c->name[0] == '.' || !kit_is_image(c->name)) continue;
        pbphoto_t *ph = &V.p[V.n++];
        memset(ph, 0, sizeof *ph);
        vfs_path(c, ph->path, sizeof ph->path);
        snprintf(ph->name, sizeof ph->name, "%s", c->name);
        ph->mtime = c->mtime;
        for (int k = 0; k < nold; k++)
            if (old[k].thumb && !strcmp(old[k].path, ph->path)) { ph->thumb = old[k].thumb; old[k].thumb = NULL; break; }
    }
    for (int k = 0; k < nold; k++) if (old[k].thumb) surface_free(old[k].thumb);
    /* mais antigas à esquerda, como a tira do macOS */
    for (int i = 1; i < V.n; i++) {
        pbphoto_t t = V.p[i];
        int j = i - 1;
        while (j >= 0 && (V.p[j].mtime > t.mtime || (V.p[j].mtime == t.mtime && strcmp(V.p[j].name, t.name) > 0))) { V.p[j + 1] = V.p[j]; j--; }
        V.p[j + 1] = t;
    }
    V.view = -1;
    if (keep[0]) for (int i = 0; i < V.n; i++) if (!strcmp(V.p[i].path, keep)) V.view = i;
}
static surface_t *thumb_of(pbphoto_t *ph) {
    if (ph->thumb || ph->failed) return ph->thumb;
    surface_t *s = kit_load_image(ph->path);
    if (!s) { ph->failed = true; return NULL; }
    int tw = s->w * THUMB_H / (s->h ? s->h : 1);
    if (tw < 8) tw = 8;
    if (tw > THUMB_H * 3) tw = THUMB_H * 3;
    ph->thumb = image_scale(s, tw, THUMB_H);
    surface_free(s);
    if (!ph->thumb) ph->failed = true;
    return ph->thumb;
}

static bool save_png(const char *path, const surface_t *s) {
    usize npx = (usize)s->w * s->h;
    u8 *rgba = kmalloc(npx * 4);
    if (!rgba) return false;
    for (int y = 0; y < s->h; y++)
        for (int x = 0; x < s->w; x++) {
            u32 p = s->px[(usize)y * s->stride + x];
            u8 *o = rgba + ((usize)y * s->w + x) * 4;
            o[0] = (u8)(p >> 16); o[1] = (u8)(p >> 8); o[2] = (u8)p; o[3] = 255;
        }
    usize len = 0;
    u8 *png = png_encode_rgba(rgba, s->w, s->h, &len);
    kfree(rgba);
    if (!png) return false;
    bool ok = vfs_write_file(path, png, len) != NULL;
    kfree(png);
    return ok;
}
/* "Foto 2026-12-13 às 14.05.33.png" (com " (2)" se já existe) */
static bool save_photo(const surface_t *s) {
    datetime_t t;
    rtc_now(&t);
    char base[120], path[260];
    snprintf(base, sizeof base, "Foto %04d-%02d-%02d às %02d.%02d.%02d", t.year, t.month, t.day, t.hour, t.minute, t.second);
    snprintf(path, sizeof path, "%s/%s.png", photo_dir(), base);
    for (int k = 2; vfs_lookup(path) && k < 100; k++) snprintf(path, sizeof path, "%s/%s (%d).png", photo_dir(), base, k);
    bool ok = save_png(path, s) || (strcpy(path + strlen(path) - 3, "bmp"), kit_save_bmp(path, s));
    if (!ok) { notify("Photo Booth", "Não foi possível salvar a foto."); return false; }
    scan();
    V.scroll = 1 << 28;   /* rola a tira até o fim (a mais nova) */
    return true;
}
static void delete_view(void) {
    if (V.view < 0 || V.view >= V.n) return;
    vnode_t *v = vfs_lookup(V.p[V.view].path);
    if (v) {
        vfs_mkdir(CUR_TRASH);
        char nm[120];
        snprintf(nm, sizeof nm, "%s", V.p[V.view].name);
        for (int k = 2; k < 100; k++) {
            char tp[300];
            snprintf(tp, sizeof tp, "%s/%s", CUR_TRASH, nm);
            if (!vfs_lookup(tp)) break;
            snprintf(nm, sizeof nm, "%d %s", k, V.p[V.view].name);
        }
        vfs_move(v, vfs_lookup(CUR_TRASH), nm);
    }
    int was = V.view;
    V.view = -1;
    scan();
    if (V.n) V.view = was < V.n ? was : V.n - 1;
}

/* ------------------------------------------------------------ câmera */
static void cam_close(void) {
    if (V.hd >= 0) uvc_k_close(V.hd);
    V.hd = -1;
    kfree(V.rbuf); kfree(V.raw); kfree(V.jfix);
    V.rbuf = V.raw = V.jfix = NULL;
    V.rcap = V.raw_len = V.jcap = 0;
    if (V.prev) { surface_free(V.prev); V.prev = NULL; }
    if (V.fxout) { surface_free(V.fxout); V.fxout = NULL; }
    if (V.small) { surface_free(V.small); V.small = NULL; }
    for (int i = 0; i < FX_N; i++) if (V.grid[i]) { surface_free(V.grid[i]); V.grid[i] = NULL; }
    kfree(V.map_prev.map);
    for (int i = 0; i < FX_N; i++) kfree(V.map_grid[i].map);
    memset(&V.map_prev, 0, sizeof V.map_prev);
    memset(V.map_grid, 0, sizeof V.map_grid);
}
static void cam_list(void) {
    V.ncam = uvc_k_count();
    if (V.ncam > 4) V.ncam = 4;
    gui_camera_info_t *info = kcalloc(1, sizeof *info);
    for (int i = 0; i < V.ncam; i++) {
        if (info && uvc_k_info(i, info)) snprintf(V.cam_names[i], 64, "%s", info->name);
        else snprintf(V.cam_names[i], 64, "Câmera %d", i + 1);
        V.cam_items[i] = V.cam_names[i];
    }
    kfree(info);
    if (V.cam_sel >= V.ncam) V.cam_sel = 0;
}
static void cam_try_open(void) {
    if (V.hd >= 0 || timer_ticks() < V.next_try) return;
    V.next_try = timer_ticks() + 1000;
    int before = V.ncam;
    cam_list();
    if (V.ncam != before && V.w) wm_invalidate(V.w);
    if (!V.ncam) { V.cam_err = 0; return; }
    int hd = uvc_k_open(V.cam_sel, 1280, 720, 0);
    if (hd < 0) { V.cam_err = hd; return; }
    V.cam_err = 0;
    V.hd = hd;
    V.rcap = uvc_k_frame_cap(hd);
    V.rbuf = kmalloc(V.rcap);
    V.raw = kmalloc(V.rcap);
    if (!V.rbuf || !V.raw) { cam_close(); V.cam_err = -MOS_ENOMEM; }
}

/* quadro cru -> superfície espelhada, reduzida até caber em maxw */
static surface_t *raw_to_surface(int maxw) {
    if (!V.raw_len || !V.raw_w || !V.raw_h) return NULL;
    int sw = (int)V.raw_w, sh = (int)V.raw_h;
    if (V.raw_fourcc == UVC_FOURCC_YUY2 || V.raw_fourcc == UVC_FOURCC_NV12) {
        u32 need = V.raw_fourcc == UVC_FOURCC_YUY2 ? (u32)sw * sh * 2 : (u32)sw * sh * 3 / 2;
        if (V.raw_len < need) return NULL;
        int step = 1;
        while (sw / step > maxw && step < 4) step *= 2;
        surface_t *s = surface_new(sw / step, sh / step);
        if (!s || !s->px) { surface_free(s); return NULL; }
        if (V.raw_fourcc == UVC_FOURCC_YUY2) pb_yuy2_rgb(V.raw, sw, sh, step, true, s->px, s->stride);
        else pb_nv12_rgb(V.raw, sw, sh, step, true, s->px, s->stride);
        return s;
    }
    if (V.raw_fourcc != UVC_FOURCC_MJPG) return NULL;
    const u8 *jd = V.raw;
    u32 jn = V.raw_len;
    if (pb_jpeg_needs_dht(V.raw, V.raw_len)) {
        if (V.jcap < V.raw_len + sizeof pb_dht) {
            kfree(V.jfix);
            V.jcap = V.raw_len + (u32)sizeof pb_dht + 4096;
            V.jfix = kmalloc(V.jcap);
            if (!V.jfix) { V.jcap = 0; return NULL; }
        }
        u32 m = pb_jpeg_fix(V.raw, V.raw_len, V.jfix, V.jcap);
        if (m) { jd = V.jfix; jn = m; }
    }
    surface_t *dec = image_decode(jd, jn);
    if (!dec) return NULL;
    int dw = dec->w, dh = dec->h;
    if (dw > maxw) { dh = dh * maxw / dw; dw = maxw; }
    surface_t *s = (dw == dec->w) ? dec : image_scale(dec, dw, dh);
    if (s != dec) surface_free(dec);
    if (!s) return NULL;
    for (int y = 0; y < s->h; y++) {   /* espelha */
        u32 *r = s->px + (usize)y * s->stride;
        for (int a = 0, b = s->w - 1; a < b; a++, b--) { u32 t = r[a]; r[a] = r[b]; r[b] = t; }
    }
    return s;
}

static u32 *map_for(pbmap_t *m, int fx, int w, int h) {
    if (!pb_fx_is_map(fx)) return NULL;
    if (m->map && m->w == w && m->h == h && m->fx == fx) return m->map;
    kfree(m->map);
    m->map = kmalloc((usize)w * h * 4);
    m->w = w; m->h = h; m->fx = fx;
    if (m->map) pb_map_build(fx, w, h, m->map);
    return m->map;
}
/* superfície nova com o efeito (stride = w) */
static surface_t *apply_fx(int fx, const surface_t *src, pbmap_t *cache) {
    surface_t *o = surface_new(src->w, src->h);
    if (!o || !o->px) { surface_free(o); return NULL; }
    pbmap_t tmp = {0};
    pbmap_t *m = cache ? cache : &tmp;
    pb_fx_apply(fx, src->px, src->w, src->h, o->px, map_for(m, fx, src->w, src->h));
    if (!cache) kfree(tmp.map);
    return o;
}

static void cam_pump(void) {
    if (!V.w) return;
    if (V.hd < 0) { cam_try_open(); return; }
    if (!uvc_k_alive(V.hd)) { cam_close(); V.next_try = 0; wm_invalidate(V.w); return; }
    u32 fc = 0, w = 0, h = 0;
    int n = uvc_k_read(V.hd, V.rbuf, V.rcap, &fc, &w, &h);
    if (n == -MOS_ENXIO) { cam_close(); V.next_try = 0; wm_invalidate(V.w); return; }
    if (n <= 0) return;
    u8 *t = V.raw; V.raw = V.rbuf; V.rbuf = t;
    V.raw_len = (u32)n; V.raw_fourcc = fc; V.raw_w = w; V.raw_h = h;
    surface_t *p = raw_to_surface(PREV_MAXW);
    if (!p) return;
    if (V.prev) surface_free(V.prev);
    V.prev = p;
    V.seq++;
    wm_invalidate(V.w);
}

/* ------------------------------------------------------------ disparo */
static surface_t *capture_frame(void) {
    surface_t *s = raw_to_surface(FULL_MAXW);
    if (!s) return NULL;
    if (V.fx == FX_NORMAL) return s;
    surface_t *o = apply_fx(V.fx, s, NULL);
    surface_free(s);
    return o;
}
static void free_shots(void) { for (int i = 0; i < 4; i++) if (V.shots[i]) { surface_free(V.shots[i]); V.shots[i] = NULL; } }
/* 2×2 com moldura branca */
static surface_t *compose4(void) {
    int w = V.shots[0]->w, h = V.shots[0]->h, g = 8;
    surface_t *o = surface_new(2 * w + 3 * g, 2 * h + 3 * g);
    if (!o || !o->px) { surface_free(o); return NULL; }
    for (int i = 0; i < o->w * o->h; i++) o->px[i] = 0xFFFFFFFFu;
    for (int k = 0; k < 4; k++) {
        surface_t *s = V.shots[k];
        if (!s) continue;
        int ox = g + (k & 1) * (w + g), oy = g + (k >> 1) * (h + g);
        for (int y = 0; y < h && y < s->h; y++) memcpy(o->px + (usize)(oy + y) * o->stride + ox, s->px + (usize)y * s->stride, (usize)MIN(w, s->w) * 4);
    }
    return o;
}
static void shutter(void) {
    if (V.state != ST_IDLE) return;
    if (V.view >= 0) { V.view = -1; return; }   /* com uma foto aberta, o botão volta para a câmera */
    if (V.hd < 0 || !V.raw_len) return;
    V.effects = false;
    V.state = ST_COUNT;
    V.t0 = timer_ticks();
    free_shots();
}
static void take_one(void) {
    surface_t *s = capture_frame();
    V.flash_t = timer_ticks();
    if (V.mode == 0) {
        if (s) { save_photo(s); surface_free(s); }
        else notify("Photo Booth", "A câmera não mandou nenhum quadro.");
        V.state = ST_IDLE;
        return;
    }
    if (V.shot < 4) V.shots[V.shot++] = s;
    if (V.shot >= 4) {
        surface_t *o = V.shots[0] ? compose4() : NULL;
        if (o) { save_photo(o); surface_free(o); }
        else notify("Photo Booth", "A câmera não mandou nenhum quadro.");
        free_shots();
        V.state = ST_IDLE;
        return;
    }
    V.next_shot = timer_ticks() + 900;
}
static void run_state(void) {
    u64 now = timer_ticks();
    if (V.state == ST_COUNT && now - V.t0 >= 3000) {
        V.shot = 0;
        V.state = ST_SEQ;
        take_one();
    } else if (V.state == ST_SEQ && V.mode == 1 && V.shot > 0 && now >= V.next_shot) take_one();
    if (V.hd < 0 && V.state != ST_IDLE) { free_shots(); V.state = ST_IDLE; }
}

/* ------------------------------------------------------------ desenho */
/* desenha img preenchendo r (corta o que sobra, como a prévia do macOS) */
static void draw_cover(surface_t *s, const surface_t *img, rect_t r) {
    if (!img || img->w <= 0 || img->h <= 0) return;
    int dw = r.w, dh = img->h * r.w / img->w;
    if (dh < r.h) { dh = r.h; dw = img->w * r.h / img->h; }
    rect_t pc = surface_push_clip(s, r);
    gfx_blit_scaled(s, img, r.x + (r.w - dw) / 2, r.y + (r.h - dh) / 2, dw, dh, 255);
    surface_pop_clip(s, pc);
}
/* desenha img inteira dentro de r (com faixas) */
static rect_t draw_fit(surface_t *s, const surface_t *img, rect_t r) {
    if (!img || img->w <= 0 || img->h <= 0) return r;
    int dw = r.w, dh = img->h * r.w / img->w;
    if (dh > r.h) { dh = r.h; dw = img->w * r.h / img->h; }
    rect_t o = rect_make(r.x + (r.w - dw) / 2, r.y + (r.h - dh) / 2, dw, dh);
    gfx_blit_scaled(s, img, o.x, o.y, o.w, o.h, 255);
    return o;
}

static void glyph_single(surface_t *s, int x, int y, int sz, u32 c) {
    gfx_round_rect_stroke(s, x + sz * 0.15f, y + sz * 0.2f, sz * 0.7f, sz * 0.6f, 2, 1.5f, c);
}
static void glyph_four(surface_t *s, int x, int y, int sz, u32 c) {
    float q = sz * 0.3f, g = sz * 0.08f, x0 = x + sz * 0.5f - q - g / 2, y0 = y + sz * 0.5f - q - g / 2;
    for (int k = 0; k < 4; k++) gfx_round_rect(s, x0 + (k & 1) * (q + g), y0 + (k >> 1) * (q + g), q, q, 1.5f, c);
}

static void paint_camera(ui_t *u, rect_t a) {
    surface_t *s = u->s;
    if (V.hd < 0 || !V.prev) {
        gfx_fill(s, a.x, a.y, a.w, a.h, RGB(18, 18, 20));
        const char *t1, *t2;
        if (V.hd >= 0) { t1 = "Ligando a câmera…"; t2 = ""; }
        else if (!V.ncam) { t1 = "Nenhuma câmera conectada"; t2 = "Ligue uma câmera USB. As fotos já tiradas continuam na tira abaixo."; }
        else if (V.cam_err == -MOS_EBUSY) { t1 = "A câmera está em uso"; t2 = "Outro app está usando a câmera. Feche-o para tirar fotos aqui."; }
        else { t1 = "Não foi possível ligar a câmera"; t2 = "O mOS tenta de novo a cada segundo."; }
        ui_label_center(u, rect_make(a.x, a.y + a.h / 2 - 30, a.w, 30), t1, FONT_SEMIBOLD, 20, RGB(235, 235, 240));
        if (t2[0]) ui_label_center(u, rect_make(a.x, a.y + a.h / 2 + 6, a.w, 20), t2, FONT_REGULAR, 13, RGB(150, 150, 158));
        return;
    }
    if (V.effects) {
        /* grade 3×3 de prévias ao vivo */
        if (V.grid_seq != V.seq) {
            int gw = MAX(32, V.prev->w / 3), gh = MAX(24, V.prev->h / 3);
            if (V.small) surface_free(V.small);
            V.small = image_scale(V.prev, gw, gh);
            for (int i = 0; i < FX_N; i++) {
                if (V.grid[i]) surface_free(V.grid[i]);
                V.grid[i] = V.small ? apply_fx(i, V.small, pb_fx_is_map(i) ? &V.map_grid[i] : NULL) : NULL;
            }
            V.grid_seq = V.seq;
        }
        gfx_fill(s, a.x, a.y, a.w, a.h, RGB(18, 18, 20));
        int g = 4, cw = (a.w - 2 * g) / 3, chh = (a.h - 2 * g) / 3;
        for (int i = 0; i < FX_N; i++) {
            rect_t c = rect_make(a.x + (i % 3) * (cw + g), a.y + (i / 3) * (chh + g), cw, chh);
            draw_cover(s, V.grid[i], c);
            if (V.fx == i) gfx_round_rect_stroke(s, c.x + 1, c.y + 1, c.w - 2, c.h - 2, 3, 3, T.accent);
            gfx_fill(s, c.x, c.y + c.h - 24, c.w, 24, RGBA(0, 0, 0, 110));
            ui_label_center(u, rect_make(c.x, c.y + c.h - 24, c.w, 24), pb_fx_name[i], FONT_MEDIUM, 13, RGB(255, 255, 255));
            if (ui_clicked(u, 120000 + i, c)) { V.fx = i; V.effects = false; V.fx_seq = 0; }
        }
        return;
    }
    if (V.fx_seq != V.seq || !V.fxout) {
        if (V.fxout) surface_free(V.fxout);
        V.fxout = V.fx == FX_NORMAL ? NULL : apply_fx(V.fx, V.prev, &V.map_prev);
        V.fx_seq = V.seq;
    }
    gfx_fill(s, a.x, a.y, a.w, a.h, RGB(0, 0, 0));
    draw_cover(s, V.fxout ? V.fxout : V.prev, a);
    if (V.fx != FX_NORMAL) {
        int tw = text_width(font_get(FONT_MEDIUM), 12, pb_fx_name[V.fx]) + 20;
        gfx_round_rect(s, a.x + 12, a.y + 12, tw, 22, 11, RGBA(0, 0, 0, 120));
        ui_label_center(u, rect_make(a.x + 12, a.y + 12, tw, 22), pb_fx_name[V.fx], FONT_MEDIUM, 12, RGB(255, 255, 255));
    }
    /* contagem 3-2-1 */
    if (V.state == ST_COUNT) {
        u64 el = timer_ticks() - V.t0;
        int num = 3 - (int)(el / 1000);
        if (num < 1) num = 1;
        float fr = (el % 1000) / 1000.0f;
        float cx = a.x + a.w / 2.0f, cy = a.y + a.h / 2.0f, r = 64 - 10 * fr;
        gfx_circle(s, cx, cy, r, RGBA(0, 0, 0, 120));
        gfx_ring_arc(s, cx, cy, r - 4, 4, 0, 6.2831853f * (1 - fr), RGB(255, 59, 48));
        char d[4];
        snprintf(d, sizeof d, "%d", num);
        text_draw_center(s, font_get(FONT_BOLD), 64, rect_make((int)(cx - r), (int)(cy - r), (int)(2 * r), (int)(2 * r)), RGB(255, 255, 255), d);
        u->repaint = true;
    } else if (V.state == ST_SEQ && V.mode == 1) {
        char d[24];
        snprintf(d, sizeof d, "%d de 4", V.shot + 1 > 4 ? 4 : V.shot + 1);
        gfx_round_rect(s, a.x + a.w / 2 - 50, a.y + a.h - 44, 100, 28, 14, RGBA(0, 0, 0, 130));
        ui_label_center(u, rect_make(a.x + a.w / 2 - 50, a.y + a.h - 44, 100, 28), d, FONT_SEMIBOLD, 14, RGB(255, 255, 255));
        u->repaint = true;
    }
}

static void paint_view(ui_t *u, rect_t a) {
    surface_t *s = u->s;
    gfx_fill(s, a.x, a.y, a.w, a.h, RGB(18, 18, 20));
    if (V.big_for != V.view) {
        if (V.big) surface_free(V.big);
        V.big = kit_load_image(V.p[V.view].path);
        V.big_for = V.view;
    }
    if (!V.big) { ui_label_center(u, rect_make(a.x, a.y + a.h / 2 - 10, a.w, 20), "Não foi possível abrir a foto.", FONT_REGULAR, 13, RGB(180, 180, 186)); return; }
    draw_fit(s, V.big, rect_inset(a, 10));
}

static void paint(window_t *w, ui_t *u) {
    surface_t *s = u->s;
    cam_pump();
    run_state();
    gfx_fill(s, 0, 0, u->cw, u->ch, T.dark ? RGB(30, 30, 32) : RGB(236, 236, 238));
    /* barra de ferramentas: câmera (se houver mais de uma) */
    if (V.ncam > 1) {
        int sel = ui_popup(u, UI_ID, rect_make(u->cw - 12 - 220, TOOLBAR_Y(26), 220, 26), V.cam_items, V.ncam, V.cam_sel);
        if (sel != V.cam_sel && V.state == ST_IDLE) { V.cam_sel = sel; cam_close(); V.next_try = 0; }
    }
    int top = w->toolbar_h;
    rect_t a = rect_make(12, top, u->cw - 24, u->ch - top - BAR_H - STRIP_H);
    if (a.h < 60) a.h = 60;
    gfx_round_rect(s, a.x, a.y, a.w, a.h, 6, RGB(0, 0, 0));
    rect_t pc = surface_push_clip(s, a);
    if (V.view >= 0 && V.view < V.n) paint_view(u, a);
    else { V.view = -1; paint_camera(u, a); }
    surface_pop_clip(s, pc);

    /* barra de controles */
    int by = a.y + a.h, cy = by + BAR_H / 2;
    bool live = V.hd >= 0 && V.raw_len && V.state == ST_IDLE;
    if (V.view < 0) {
        const char *modes[2] = {"", ""};
        rect_t sr = rect_make(a.x, cy - 13, 84, 26);
        int m = ui_segmented(u, UI_ID, sr, modes, 2, V.mode);
        if (m != V.mode && V.state == ST_IDLE) V.mode = m;
        u32 gc = T.text;
        glyph_single(s, sr.x + 12, sr.y + 3, 20, gc);
        glyph_four(s, sr.x + 52, sr.y + 3, 20, gc);
        ui_tooltip(u, 120100, rect_make(sr.x, sr.y, 42, 26), "Tirar uma foto");
        ui_tooltip(u, 120101, rect_make(sr.x + 42, sr.y, 42, 26), "Tirar quatro fotos seguidas");
        if (ui_button_style(u, UI_ID, rect_make(a.x + a.w - 100, cy - 14, 100, 28), "Efeitos", V.effects ? BTN_FILLED : BTN_GRAY, V.hd >= 0 && V.prev && V.state == ST_IDLE, NULL)) V.effects = !V.effects;
    } else {
        if (ui_button_style(u, UI_ID, rect_make(a.x, cy - 14, 160, 28), "Mostrar no Arquivos", BTN_GRAY, true, NULL)) finder_open_path(photo_dir());
        if (ui_button_style(u, UI_ID, rect_make(a.x + a.w - 90, cy - 14, 90, 28), "Apagar", BTN_TINTED_RED, true, NULL)) { delete_view(); return; }
    }
    /* disparo */
    float bx = u->cw / 2.0f;
    rect_t rb = rect_make((int)bx - 24, cy - 24, 48, 48);
    bool can = V.view >= 0 || live;
    gfx_circle(s, bx, cy, 24, T.dark ? RGB(70, 70, 74) : RGB(205, 205, 210));
    u32 red = can ? (ui_hit(u, rb) && u->down ? RGB(200, 40, 32) : RGB(255, 59, 48)) : RGB(170, 120, 118);
    gfx_circle(s, bx, cy, 20, red);
    if (V.view >= 0) {   /* com a foto aberta, o botão mostra uma câmera: volta para a imagem ao vivo */
        gfx_round_rect(s, bx - 10, cy - 6, 20, 13, 2.5f, RGB(255, 255, 255));
        gfx_circle(s, bx, cy + 0.5f, 3.8f, red);
        gfx_round_rect(s, bx - 4, cy - 9, 8, 4, 1.5f, RGB(255, 255, 255));
    } else {
        gfx_round_rect(s, bx - 9, cy - 6, 18, 13, 2.5f, RGB(255, 255, 255));
        gfx_circle(s, bx, cy + 0.5f, 3.8f, red);
    }
    ui_tooltip(u, 120102, rb, V.view >= 0 ? "Voltar para a câmera" : V.mode ? "Tirar quatro fotos" : "Tirar foto");
    if (can && ui_clicked(u, UI_ID, rb)) shutter();
    if (u->key == ' ' && !u->focus && can) { shutter(); u->key_used = true; }
    if (u->key == KEY_ESC && !u->focus) { if (V.state != ST_IDLE) { free_shots(); V.state = ST_IDLE; } else if (V.effects) V.effects = false; else V.view = -1; u->key_used = true; }

    /* tira de fotos */
    rect_t st = rect_make(0, by + BAR_H, u->cw, STRIP_H);
    gfx_fill(s, st.x, st.y, st.w, st.h, T.dark ? RGB(22, 22, 24) : RGB(214, 214, 218));
    gfx_fill(s, st.x, st.y, st.w, 1, T.separator);
    if (!V.n) ui_label_center(u, rect_make(st.x, st.y, st.w, st.h), "As fotos que você tirar aparecem aqui.", FONT_REGULAR, 13, T.text3);
    int total = 12, loads = 0;
    for (int i = 0; i < V.n; i++) {
        int tw = V.p[i].thumb ? V.p[i].thumb->w : THUMB_H * 4 / 3;
        total += tw + 8;
    }
    int maxs = MAX(0, total - st.w);
    if (V.scroll > maxs) V.scroll = maxs;
    if (V.scroll < 0) V.scroll = 0;
    if (ui_hit(u, st) && (u->wheel || u->wheel_x)) { V.scroll += (u->wheel_x ? u->wheel_x : -u->wheel) * 30; V.scroll = CLAMP(V.scroll, 0, maxs); }
    rect_t spc = surface_push_clip(s, st);
    int x = st.x + 12 - V.scroll, ty = st.y + (st.h - THUMB_H) / 2;
    for (int i = 0; i < V.n; i++) {
        pbphoto_t *ph = &V.p[i];
        int tw = ph->thumb ? ph->thumb->w : THUMB_H * 4 / 3;
        if (x + tw >= st.x && x <= st.x + st.w) {
            if (!ph->thumb && !ph->failed && loads < 2) { thumb_of(ph); loads++; tw = ph->thumb ? ph->thumb->w : tw; }
            rect_t r = rect_make(x, ty, tw, THUMB_H);
            if (ph->thumb) gfx_blit(s, ph->thumb, r.x, r.y);
            else gfx_fill(s, r.x, r.y, r.w, r.h, RGB(90, 90, 96));
            if (V.view == i) gfx_round_rect_stroke(s, r.x - 3, r.y - 3, r.w + 6, r.h + 6, 4, 3, T.accent);
            if (ui_clicked(u, 121000 + i, r) && V.state == ST_IDLE) { V.view = V.view == i ? -1 : i; V.effects = false; }
        }
        x += tw + 8;
    }
    surface_pop_clip(s, spc);
    if (loads) u->repaint = true;

    /* flash branco depois do disparo */
    u64 fe = timer_ticks() - V.flash_t;
    if (V.flash_t && fe < 450) {
        int al = (int)(255 - fe * 255 / 450);
        gfx_fill(s, 0, 0, u->cw, u->ch, RGBA(255, 255, 255, al));
        u->repaint = true;
    }
    if (V.hd >= 0 || V.state != ST_IDLE) u->repaint = true;
}

static void tick(app_t *a) {
    if (!V.w) return;
    cam_pump();
    run_state();
}
static void shutdown(void) {
    free_shots();
    V.state = ST_IDLE;
    cam_close();
    free_photos();
    V.w = NULL;
}
static void on_close(window_t *w) { shutdown(); }
static void on_quit(app_t *a) { if (V.w) { window_t *w = V.w; shutdown(); wm_close(w); } }
static void launch(app_t *a) {
    if (V.w) { wm_focus(V.w); return; }
    V.view = -1;
    V.effects = false;
    V.state = ST_IDLE;
    V.next_try = 0;
    V.scroll = 1 << 28;
    scan();
    cam_list();
    V.w = wm_create(&app_photobooth, "Photo Booth", -1, -1, 860, 700, WIN_RESIZABLE);
    if (!V.w) return;
    V.w->paint = paint;
    V.w->on_close = on_close;
    V.w->toolbar_h = TOOLBAR_H;
    V.w->min_w = 560;
    V.w->min_h = 480;
    cam_try_open();
}

/* ícone original: cortina vermelha com uma tira de fotos */
static void icon(surface_t *s, int x, int y, int sz) {
    float u = sz / 64.0f;
    kit_tile(s, x, y, sz, RGB(214, 46, 52), RGB(128, 14, 26));
    for (int i = 0; i < 6; i++)   /* dobras da cortina */
        gfx_fill(s, (int)(x + (9 + i * 8.6f) * u), (int)(y + 8 * u), MAX(1, (int)(1.4f * u)), (int)(48 * u), RGBA(70, 0, 10, 70));
    gfx_shadow(s, (int)(x + 22 * u), (int)(y + 12 * u), (int)(21 * u), (int)(41 * u), 2 * u, 3 * u, 80, (int)(1.5f * u));
    gfx_round_rect(s, x + 22 * u, y + 12 * u, 21 * u, 41 * u, 2 * u, RGB(250, 250, 248));
    static const u32 tone[3] = {0xFF5AA0D8u, 0xFFF2B24Cu, 0xFF6BBF7Au};
    for (int k = 0; k < 3; k++) {
        float fy = y + (15 + k * 12.6f) * u;
        gfx_round_rect_grad(s, x + 25 * u, fy, 15 * u, 10.5f * u, 1 * u, tone[k], color_mix(tone[k], RGB(40, 40, 60), 120));
        gfx_circle(s, x + 32.5f * u, fy + 4 * u, 2.2f * u, RGBA(255, 235, 210, 230));
        gfx_round_rect(s, x + 28.5f * u, fy + 6.8f * u, 8 * u, 3.7f * u, 1.8f * u, RGBA(255, 235, 210, 230));
    }
}

app_t app_photobooth = {.name = "Photo Booth", .exec = "photobooth", .draw_icon = icon, .launch = launch, .tick = tick, .on_quit = on_quit};
#endif /* MOS_HOST_TEST */
