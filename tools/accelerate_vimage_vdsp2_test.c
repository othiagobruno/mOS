/* Host: vImage e vDSP que faltavam no corpus (docs/lacunas/isabela.md), nos arquivos do Accelerate do libSystem:
 * vImageScale_ARGBFFFF/ARGB16U, vImageRotate90_PlanarF, vImageConvolveWithBias_ARGB8888,
 * vImageConvert_Planar8toPlanar16F/ARGBFFFFtoRGBFFF/ARGB16UtoRGB16U, vDSP_vsort/vlint/vintb/vfix16/vclipD/vaddi/meamgv.
 * cc -O1 -w -o /tmp/avv2 tools/accelerate_vimage_vdsp2_test.c userland/libsystem/accelerate_mais.c \
 *   userland/libsystem/accelerate_corpus.c userland/libsystem/accelerate_corpus2.c userland/libsystem/accelerate_wa.c -lm
 * → "accelerate_vimage_vdsp2: N/N ok". As funções de CoreGraphics/CoreVideo que esses arquivos chamam em outras
 * rotinas ficam como stubs aqui (não são usadas pelo teste). */
#include <math.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

#define STUB(n) void n(void) {}
STUB(CGColorSpaceRelease) STUB(CGColorSpaceRetain) STUB(CGDataProviderCreateWithData) STUB(CGDataProviderRelease)
STUB(CGImageCreate) STUB(CVPixelBufferGetBaseAddress) STUB(CVPixelBufferGetBytesPerRow) STUB(CVPixelBufferGetHeight)
STUB(CVPixelBufferGetPixelFormatType) STUB(CVPixelBufferGetWidth) STUB(CVPixelBufferLockBaseAddress)
STUB(CVPixelBufferUnlockBaseAddress) STUB(cx_cgimage_src) STUB(dgelsd_) STUB(dpotrf_) STUB(vDSP_fft_zrip)
STUB(vImageConvert_AnyToAny) STUB(vImageConverter_CreateWithCGImageFormat) STUB(vImageConverter_Release)

typedef struct { void *data; unsigned long height, width, rowBytes; } vimg_t;
long vImageScale_ARGBFFFF(const vimg_t *, const vimg_t *, void *, unsigned);
long vImageScale_ARGB16U(const vimg_t *, const vimg_t *, void *, unsigned);
long vImageRotate90_PlanarF(const vimg_t *, const vimg_t *, uint8_t, float, unsigned);
long vImageConvolveWithBias_ARGB8888(const vimg_t *, const vimg_t *, void *, unsigned long, unsigned long, const int16_t *,
                                     uint32_t, uint32_t, int32_t, int32_t, const uint8_t *, unsigned);
long vImageConvolve_ARGB8888(const vimg_t *, const vimg_t *, void *, unsigned long, unsigned long, const int16_t *,
                             uint32_t, uint32_t, int32_t, const uint8_t *, unsigned);
long vImageConvert_Planar8toPlanar16F(const vimg_t *, const vimg_t *, unsigned);
long vImageConvert_Planar16FtoPlanarF(const vimg_t *, const vimg_t *, unsigned);
long vImageConvert_ARGBFFFFtoRGBFFF(const vimg_t *, const vimg_t *, unsigned);
long vImageConvert_ARGB16UtoRGB16U(const vimg_t *, const vimg_t *, unsigned);
void vDSP_vsort(float *, unsigned long, int);
void vDSP_vlint(const float *, const float *, long, float *, long, unsigned long, unsigned long);
void vDSP_vintb(const float *, long, const float *, long, const float *, float *, long, unsigned long);
void vDSP_vfix16(const float *, long, short *, long, unsigned long);
void vDSP_vclipD(const double *, long, const double *, const double *, double *, long, unsigned long);
void vDSP_vaddi(const int *, long, const int *, long, int *, long, unsigned long);
void vDSP_meamgv(const float *, long, float *, unsigned long);

static int ok, tot;
static void chk(int c, const char *m) { tot++; if (c) ok++; else printf("FALHA: %s\n", m); }

int main(void) {
    /* escala 2x1 -> 4x1 de ARGBFFFF: mesmos pesos que o Planar */
    float src[8] = {0, 0, 0, 0, 1, 2, 3, 4}, dst[16];
    vimg_t s = {src, 1, 2, 32}, d = {dst, 1, 4, 64};
    chk(vImageScale_ARGBFFFF(&s, &d, 0, 0) == 0, "vImageScale_ARGBFFFF");
    int mono = 1;
    for (int c = 0; c < 4; c++)
        for (int x = 1; x < 4; x++) mono &= dst[x * 4 + c] >= dst[(x - 1) * 4 + c];
    chk(mono && dst[0] == 0 && fabsf(dst[15] - 4) < 1e-6f, "ARGBFFFF interpolado e monótono nos 4 canais");
    uint16_t s16[8] = {0, 0, 0, 0, 1000, 2000, 3000, 4000}, d16[8];
    vimg_t a16 = {s16, 1, 2, 16}, b16 = {d16, 1, 2, 16};
    chk(vImageScale_ARGB16U(&a16, &b16, 0, 0) == 0 && d16[4] == 1000 && d16[7] == 4000, "vImageScale_ARGB16U tamanho igual");

    float r[6] = {1, 2, 3, 4, 5, 6}, rr[6];   /* 2 linhas x 3 colunas */
    vimg_t rs = {r, 2, 3, 12}, rd = {rr, 3, 2, 8};
    chk(vImageRotate90_PlanarF(&rs, &rd, 1, 0, 0) == 0, "vImageRotate90_PlanarF");
    /* 90° como o rot90 do mOS: destino(x, y) = origem(y, H-1-x) */
    chk(rr[0] == 4 && rr[1] == 1 && rr[2] == 5 && rr[5] == 3, "rotação de 90° em float");

    /* convolução 3x3 de soma com viés: (soma + bias) / divisor */
    uint8_t px[3 * 3 * 4], out[3 * 3 * 4], out2[3 * 3 * 4];
    for (int i = 0; i < 36; i++) px[i] = (uint8_t)(i * 7);
    int16_t k[9] = {0, 0, 0, 0, 2, 0, 0, 0, 0};
    vimg_t cs = {px, 3, 3, 12}, cd = {out, 3, 3, 12}, cd2 = {out2, 3, 3, 12};
    chk(vImageConvolveWithBias_ARGB8888(&cs, &cd, 0, 0, 0, k, 3, 3, 4, 40, 0, 8 /* kvImageEdgeExtend */) == 0, "ConvolveWithBias");
    int good = 1;
    for (int i = 0; i < 36; i++) good &= out[i] == (uint8_t)((px[i] * 2 + 40) / 4 > 255 ? 255 : (px[i] * 2 + 40) / 4);
    chk(good, "(2p + 40) / 4 em todos os canais");
    vImageConvolve_ARGB8888(&cs, &cd2, 0, 0, 0, k, 3, 3, 2, 0, 8);
    chk(memcmp(out2, px, 36) == 0, "Convolve sem viés segue igual (2p / 2 = p)");

    uint8_t p8[3] = {0, 255, 51};
    uint16_t h[3];
    float hf[3];
    vimg_t p8b = {p8, 1, 3, 3}, hb = {h, 1, 3, 6}, hfb = {hf, 1, 3, 12};
    vImageConvert_Planar8toPlanar16F(&p8b, &hb, 0);
    vImageConvert_Planar16FtoPlanarF(&hb, &hfb, 0);
    chk(h[0] == 0 && h[1] == 0x3c00 && fabsf(hf[2] - 0.2f) < 1e-3f, "Planar8 -> Planar16F em [0, 1]");

    float af[8] = {9, 1, 2, 3, 9, 4, 5, 6}, rgbf[6];
    vimg_t afb = {af, 1, 2, 32}, rgbfb = {rgbf, 1, 2, 24};
    vImageConvert_ARGBFFFFtoRGBFFF(&afb, &rgbfb, 0);
    chk(rgbf[0] == 1 && rgbf[2] == 3 && rgbf[3] == 4 && rgbf[5] == 6, "ARGBFFFF -> RGBFFF tira o alfa");
    uint16_t a6[8] = {9, 1, 2, 3, 9, 4, 5, 6}, rgb6[6];
    vimg_t a6b = {a6, 1, 2, 16}, rgb6b = {rgb6, 1, 2, 12};
    vImageConvert_ARGB16UtoRGB16U(&a6b, &rgb6b, 0);
    chk(rgb6[0] == 1 && rgb6[5] == 6, "ARGB16U -> RGB16U");

    float so[7] = {3, -1, 7, 0, 2, 2, -5};
    vDSP_vsort(so, 7, 1);
    int asc = 1;
    for (int i = 1; i < 7; i++) asc &= so[i - 1] <= so[i];
    vDSP_vsort(so, 7, -1);
    chk(asc && so[0] == 7 && so[6] == -5, "vDSP_vsort crescente e decrescente");
    float tab[4] = {0, 10, 20, 40}, idx[3] = {0.5f, 2.25f, 1}, li[3];
    vDSP_vlint(tab, idx, 1, li, 1, 3, 4);
    chk(li[0] == 5 && li[1] == 25 && li[2] == 10, "vDSP_vlint");
    float A[2] = {0, 10}, B[2] = {10, 20}, t = 0.25f, D[2];
    vDSP_vintb(A, 1, B, 1, &t, D, 1, 2);
    chk(D[0] == 2.5f && D[1] == 12.5f, "vDSP_vintb");
    float fx[4] = {1.9f, -1.9f, 1e6f, -40000.f};
    short fs[4];
    vDSP_vfix16(fx, 1, fs, 1, 4);
    chk(fs[0] == 1 && fs[1] == -1 && fs[2] == 32767 && fs[3] == -32768, "vDSP_vfix16 trunca para zero");
    double cl[3] = {-2, 0.5, 9}, lo = 0, hi = 1, co[3];
    vDSP_vclipD(cl, 1, &lo, &hi, co, 1, 3);
    chk(co[0] == 0 && co[1] == 0.5 && co[2] == 1, "vDSP_vclipD");
    int ia[3] = {1, 2, 3}, ib[3] = {10, 20, 30}, ic[3];
    vDSP_vaddi(ia, 1, ib, 1, ic, 1, 3);
    chk(ic[0] == 11 && ic[2] == 33, "vDSP_vaddi");
    float mg[4] = {-1, 2, -3, 4}, mv;
    vDSP_meamgv(mg, 1, &mv, 4);
    chk(mv == 2.5f, "vDSP_meamgv");

    printf("accelerate_vimage_vdsp2: %d/%d ok\n", ok, tot);
    return ok == tot ? 0 : 1;
}
