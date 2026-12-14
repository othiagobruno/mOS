/* Teste de host da parte pura do Photo Booth (kernel/apps/photobooth.c): YUY2/NV12 -> RGB espelhado, tabelas
 * Huffman padrão do MJPEG (anexo K.3) e os nove efeitos sobre imagens sintéticas.
 *
 *   cc -std=gnu11 -O1 -Wall -o /tmp/photobooth_host tools/photobooth_host.c && /tmp/photobooth_host [pasta-temporária]
 *
 * Se cjpeg e djpeg (libjpeg) estiverem no PATH, o teste também grava um JPEG baseline com as tabelas padrão, tira o DHT
 * (como as câmeras UVC mandam), põe de volta com pb_jpeg_fix e confere que o djpeg decodifica os mesmos pixels. */
#ifndef MOS_HOST_TEST
#define MOS_HOST_TEST
#endif
#include "../kernel/apps/photobooth.c"
#include <stdio.h>
#include <stdlib.h>

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALHA %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static int R(u32 p) { return (p >> 16) & 255; }
static int G(u32 p) { return (p >> 8) & 255; }
static int B(u32 p) { return p & 255; }
static int near(int a, int b, int tol) { return a - b <= tol && b - a <= tol; }

static void test_yuv(void) {
    u32 p = pb_yuv(16, 128, 128);
    CHECK(R(p) == 0 && G(p) == 0 && B(p) == 0, "preto: %06x", p & 0xFFFFFF);
    p = pb_yuv(235, 128, 128);
    CHECK(R(p) == 255 && G(p) == 255 && B(p) == 255, "branco: %06x", p & 0xFFFFFF);
    p = pb_yuv(81, 90, 240);   /* vermelho 601 */
    CHECK(near(R(p), 255, 3) && near(G(p), 0, 3) && near(B(p), 0, 3), "vermelho: %d %d %d", R(p), G(p), B(p));
    p = pb_yuv(145, 54, 34);   /* verde */
    CHECK(near(R(p), 0, 3) && near(G(p), 255, 3) && near(B(p), 0, 3), "verde: %d %d %d", R(p), G(p), B(p));
    p = pb_yuv(41, 240, 110);  /* azul */
    CHECK(near(R(p), 0, 3) && near(G(p), 0, 3) && near(B(p), 255, 3), "azul: %d %d %d", R(p), G(p), B(p));
    CHECK((p >> 24) == 0xFF, "alfa opaco");

    /* YUY2 4x2: Y crescente, croma neutro; espelhado inverte a linha */
    u8 yuy2[4 * 2 * 2];
    for (int y = 0; y < 2; y++)
        for (int x = 0; x < 4; x += 2) {
            u8 *q = yuy2 + (y * 4 + x) * 2;
            q[0] = (u8)(16 + 40 * x + 10 * y); q[1] = 128; q[2] = (u8)(16 + 40 * (x + 1) + 10 * y); q[3] = 128;
        }
    u32 o[8];
    pb_yuy2_rgb(yuy2, 4, 2, 1, false, o, 4);
    for (int x = 0; x < 4; x++) CHECK(R(o[x]) == G(o[x]) && G(o[x]) == B(o[x]) && R(o[x]) == pb_clamp8((298 * (40 * x) + 128) >> 8), "yuy2 x=%d -> %d", x, R(o[x]));
    u32 m[8];
    pb_yuy2_rgb(yuy2, 4, 2, 1, true, m, 4);
    for (int y = 0; y < 2; y++) for (int x = 0; x < 4; x++) CHECK(m[y * 4 + x] == o[y * 4 + 3 - x], "espelho yuy2 %d,%d", x, y);
    u32 h[2];
    pb_yuy2_rgb(yuy2, 4, 2, 2, false, h, 2);
    CHECK(h[0] == o[0] && h[1] == o[2], "yuy2 passo 2");

    /* NV12 4x2: Y + UV (vermelho na metade esquerda, azul na direita) */
    u8 nv[4 * 2 + 4];
    for (int i = 0; i < 8; i++) nv[i] = (i & 3) < 2 ? 81 : 41;
    nv[8] = 90; nv[9] = 240; nv[10] = 240; nv[11] = 110;
    u32 c[8];
    pb_nv12_rgb(nv, 4, 2, 1, false, c, 4);
    CHECK(R(c[0]) > 250 && B(c[0]) < 5 && R(c[5]) > 250, "nv12 vermelho à esquerda: %06x", c[0] & 0xFFFFFF);
    CHECK(B(c[3]) > 250 && R(c[3]) < 5 && B(c[6]) > 250, "nv12 azul à direita: %06x", c[3] & 0xFFFFFF);
    pb_nv12_rgb(nv, 4, 2, 1, true, c, 4);
    CHECK(B(c[0]) > 250 && R(c[3]) > 250, "nv12 espelhado");
}

/* percorre o DHT como o decodificador do kernel (kernel/web/image.c) */
static void test_dht_tables(void) {
    CHECK(pb_dht[0] == 0xFF && pb_dht[1] == 0xC4, "marcador DHT");
    unsigned len = pb_dht[2] << 8 | pb_dht[3];
    CHECK(len == sizeof pb_dht - 2, "tamanho do segmento %u vs %zu", len, sizeof pb_dht - 2);
    const u8 *p = pb_dht + 4;
    unsigned k = 0, ntab = 0, want_cls[4] = {0x00, 0x01, 0x10, 0x11}, want_tot[4] = {12, 12, 162, 162};
    while (k + 17 <= len - 2) {
        unsigned tot = 0;
        for (int i = 0; i < 16; i++) tot += p[k + 1 + i];
        if (ntab < 4) {
            CHECK(p[k] == want_cls[ntab], "tabela %u classe/id %02x", ntab, p[k]);
            CHECK(tot == want_tot[ntab], "tabela %u com %u símbolos", ntab, tot);
            /* os símbolos de cada tabela são distintos */
            int seen[256] = {0}, dup = 0;
            for (unsigned i = 0; i < tot; i++) if (seen[p[k + 17 + i]]++) dup = 1;
            CHECK(!dup, "tabela %u com símbolo repetido", ntab);
            /* código de Huffman canônico válido (soma de Kraft <= 1) */
            double kraft = 0;
            for (int i = 0; i < 16; i++) kraft += p[k + 1 + i] / (double)(1 << (i + 1));
            CHECK(kraft < 1.0, "tabela %u Kraft %.4f", ntab, kraft);
        }
        k += 17 + tot;
        ntab++;
    }
    CHECK(ntab == 4 && k == len - 2, "4 tabelas que fecham o segmento (%u, %u)", ntab, k);

    /* JPEG mínimo sem DHT: SOI, DQT, SOF0, SOS, dados, EOI */
    u8 j[64] = {0xFF, 0xD8, 0xFF, 0xDB, 0x00, 0x04, 0x00, 0x01, 0xFF, 0xC0, 0x00, 0x04, 8, 0, 0xFF, 0xDA, 0x00, 0x04, 1, 0, 0x12, 0x34, 0xFF, 0xD9};
    u32 jn = 24;
    CHECK(pb_jpeg_needs_dht(j, jn) == 14, "SOS em 14: %u", pb_jpeg_needs_dht(j, jn));
    u8 out[1024];
    u32 n = pb_jpeg_fix(j, jn, out, sizeof out);
    CHECK(n == jn + sizeof pb_dht, "tamanho depois do DHT: %u", n);
    CHECK(!memcmp(out, j, 14) && !memcmp(out + 14, pb_dht, sizeof pb_dht) && !memcmp(out + 14 + sizeof pb_dht, j + 14, jn - 14), "DHT antes do SOS");
    CHECK(pb_jpeg_needs_dht(out, n) == 0, "com DHT não precisa de mais");
    CHECK(pb_jpeg_fix(j, jn, out, 30) == 0, "sem espaço devolve 0");
    u8 notj[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    CHECK(pb_jpeg_needs_dht(notj, 8) == 0, "não JPEG");
}

/* cjpeg (tabelas padrão, sem -optimize) -> tira o DHT -> pb_jpeg_fix -> djpeg igual ao original */
static void test_dht_libjpeg(const char *tmp) {
    if (system("command -v cjpeg >/dev/null 2>&1 && command -v djpeg >/dev/null 2>&1") != 0) { printf("aviso: cjpeg/djpeg ausentes, pulei a decodificação real do MJPEG\n"); return; }
    char ppm[512], jpg[512], fixed[512], a[512], b[512], cmd[2048];
    snprintf(ppm, sizeof ppm, "%s/pb_in.ppm", tmp);
    snprintf(jpg, sizeof jpg, "%s/pb_in.jpg", tmp);
    snprintf(fixed, sizeof fixed, "%s/pb_fixed.jpg", tmp);
    snprintf(a, sizeof a, "%s/pb_a.ppm", tmp);
    snprintf(b, sizeof b, "%s/pb_b.ppm", tmp);
    FILE *f = fopen(ppm, "wb");
    if (!f) { CHECK(0, "não abri %s", ppm); return; }
    int W = 96, H = 64;
    fprintf(f, "P6\n%d %d\n255\n", W, H);
    u32 rnd = 12345;   /* gradiente com ruído: usa quase todos os símbolos das tabelas AC e DC */
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            u8 px[3];
            for (int c = 0; c < 3; c++) { rnd = rnd * 1103515245u + 12345u; px[c] = (u8)pb_clamp8((c == 0 ? x * 255 / W : c == 1 ? y * 255 / H : (x ^ y) * 4) + (int)((rnd >> 16) % 61) - 30); }
            fwrite(px, 1, 3, f);
        }
    fclose(f);
    snprintf(cmd, sizeof cmd, "cjpeg -quality 85 -baseline -sample 2x1 -outfile '%s' '%s'", jpg, ppm);
    CHECK(system(cmd) == 0, "cjpeg");
    f = fopen(jpg, "rb");
    if (!f) { CHECK(0, "não li %s", jpg); return; }
    static u8 d[1 << 20], s[1 << 20], o[1 << 20];
    u32 n = (u32)fread(d, 1, sizeof d, f);
    fclose(f);
    /* tira todos os segmentos DHT (o que sobra é o MJPEG de uma câmera UVC) */
    u32 m = 0, pos = 2, ndht = 0;
    memcpy(s, d, 2); m = 2;
    while (pos + 4 <= n) {
        u8 mk = d[pos + 1];
        u32 len = (u32)d[pos + 2] << 8 | d[pos + 3];
        if (mk == 0xDA) { memcpy(s + m, d + pos, n - pos); m += n - pos; break; }
        if (mk == 0xC4) ndht++;
        else { memcpy(s + m, d + pos, 2 + len); m += 2 + len; }
        pos += 2 + len;
    }
    CHECK(ndht > 0, "o cjpeg gravou DHT");
    CHECK(pb_jpeg_needs_dht(s, m) != 0, "sem DHT precisa de tabelas");
    u32 k = pb_jpeg_fix(s, m, o, sizeof o);
    CHECK(k == m + sizeof pb_dht, "pb_jpeg_fix");
    f = fopen(fixed, "wb");
    fwrite(o, 1, k, f);
    fclose(f);
    snprintf(cmd, sizeof cmd, "djpeg -pnm -outfile '%s' '%s' && djpeg -pnm -outfile '%s' '%s' && cmp -s '%s' '%s'", a, jpg, b, fixed, a, b);
    CHECK(system(cmd) == 0, "djpeg do JPEG com as tabelas do anexo K difere do original");
}

static void test_fx(void) {
    enum { W = 64, H = 48 };
    static u32 src[W * H], dst[W * H], d2[W * H], map[W * H];
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) src[y * W + x] = PB_RGB(x * 4, y * 5, 128 + (x - y));
    pb_fx_apply(FX_NORMAL, src, W, H, dst, NULL);
    CHECK(!memcmp(dst, src, sizeof src), "normal copia");
    pb_fx_apply(FX_INVERT, src, W, H, dst, NULL);
    pb_fx_apply(FX_INVERT, dst, W, H, d2, NULL);
    CHECK(!memcmp(d2, src, sizeof src), "inverter duas vezes");
    CHECK(R(dst[0]) == 255 - R(src[0]) && (dst[0] >> 24) == 0xFF, "inverter");
    pb_fx_apply(FX_PB, src, W, H, dst, NULL);
    int gray = 1;
    for (int i = 0; i < W * H; i++) if (R(dst[i]) != G(dst[i]) || G(dst[i]) != B(dst[i])) gray = 0;
    CHECK(gray, "preto e branco sem cor");
    pb_fx_apply(FX_SEPIA, src, W, H, dst, NULL);
    int warm = 1;
    for (int i = 0; i < W * H; i++) if (!(R(dst[i]) >= G(dst[i]) && G(dst[i]) >= B(dst[i]))) warm = 0;
    CHECK(warm, "sépia: vermelho >= verde >= azul");

    /* quadrinhos e lápis num quadrado: liso por dentro, borda no contorno */
    static u32 sq[W * H];
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) sq[y * W + x] = (x >= 16 && x < 48 && y >= 12 && y < 36) ? PB_RGB(250, 250, 250) : PB_RGB(30, 90, 200);
    pb_fx_apply(FX_COMIC, sq, W, H, dst, NULL);
    CHECK(dst[24 * W + 32] == PB_RGB(255, 255, 255), "quadrinhos posteriza: %06x", dst[24 * W + 32] & 0xFFFFFF);
    CHECK(dst[24 * W + 16] == PB_RGB(0, 0, 0), "quadrinhos contorna: %06x", dst[24 * W + 16] & 0xFFFFFF);
    CHECK(dst[2 * W + 2] == PB_RGB(0, 85, 255), "quadrinhos fundo: %06x", dst[2 * W + 2] & 0xFFFFFF);
    pb_fx_apply(FX_PENCIL, sq, W, H, dst, NULL);
    CHECK(dst[24 * W + 40] == PB_RGB(255, 255, 255) && dst[2 * W + 2] == PB_RGB(255, 255, 255), "lápis: papel branco no liso");
    CHECK(dst[24 * W + 16] != PB_RGB(255, 255, 255), "lápis: traço na borda");

    /* espelho: simétrico */
    pb_map_build(FX_MIRROR, W, H, map);
    pb_fx_apply(FX_MIRROR, src, W, H, dst, map);
    int sym = 1;
    for (int y = 0; y < H; y++) for (int x = 0; x < W; x++) if (dst[y * W + x] != dst[y * W + W - 1 - x] || (x < W / 2 && dst[y * W + x] != src[y * W + x])) sym = 0;
    CHECK(sym, "espelho simétrico");

    /* olho de peixe e redemoinho: índices válidos, cantos (fora do raio) intactos, centro parado */
    for (int fx = FX_FISHEYE; fx <= FX_TWIRL; fx++) {
        pb_map_build(fx, W, H, map);
        int ok = 1, moved = 0;
        for (int i = 0; i < W * H; i++) { if (map[i] >= (u32)(W * H)) ok = 0; if (map[i] != (u32)i) moved++; }
        CHECK(ok, "%s: índices dentro da imagem", pb_fx_name[fx]);
        CHECK(map[0] == 0 && map[W - 1] == W - 1 && map[(H - 1) * W] == (u32)((H - 1) * W) && map[W * H - 1] == (u32)(W * H - 1), "%s: cantos intactos", pb_fx_name[fx]);
        CHECK(moved > W * H / 10, "%s: distorce (%d pixels)", pb_fx_name[fx], moved);
        pb_fx_apply(fx, src, W, H, dst, map);
        CHECK(dst[0] == src[0], "%s: aplica", pb_fx_name[fx]);
    }
    /* olho de peixe aumenta o centro: um pixel a 10 px do centro vem de mais perto dele */
    pb_map_build(FX_FISHEYE, W, H, map);
    u32 at = 24 * W + 42, from = map[at];
    int fxp = (int)(from % W);
    CHECK(fxp > 32 && fxp < 42, "olho de peixe puxa para o centro (x de origem %d)", fxp);
    /* sem mapa, distorção cai para cópia */
    pb_fx_apply(FX_TWIRL, src, W, H, dst, NULL);
    CHECK(!memcmp(dst, src, sizeof src), "sem mapa copia");
    for (int i = 0; i < FX_N; i++) CHECK(pb_fx_name[i] && pb_fx_name[i][0], "nome do efeito %d", i);
}

int main(int argc, char **argv) {
    const char *tmp = argc > 1 ? argv[1] : "/tmp";
    test_yuv();
    test_dht_tables();
    test_dht_libjpeg(tmp);
    test_fx();
    printf("photobooth: %d verificações, %d falha(s)\n", checks, fails);
    return fails ? 1 : 0;
}
