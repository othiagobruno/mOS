/*
 * mOS — vImage (onda 13): o objeto vImageCVImageFormatRef completo (nomes e descrições de canal por
 * formato do CoreVideo, matriz RGB -> Y'CbCr, posição do croma, dica de alfa, dados do usuário, cópia
 * e contagem de referências), os utilitários de vImage_CGImageFormat e de vImage_Buffer, as consultas
 * de ordem de buffers do vImageConverterRef, a inicialização de buffers a partir de um CVPixelBuffer,
 * a criação de espaços de cor RGB e cinza a partir de primárias e função de transferência e a
 * constante kvImageDecodeArray_16Q12Format.
 *
 * A tabela de formatos (canais, faixas e o comportamento da dica de alfa) foi medida no Accelerate do
 * macOS, formato a formato, para todos os kCVPixelFormatType_ que o vImageCVImageFormat_Create aceita lá.
 * O começo do objeto (magic, fourcc, space, opaque) é o mesmo que o accelerate_corpus2.c lê nos
 * conversores CV <-> CG.
 *
 * Divergências conhecidas:
 *  - vImageBuffer_InitForCopy{From,To}CVPixelBuffer aceitam também conversores criados só entre
 *    formatos CG (o macOS devolve kvImageInvalidParameter); sem kvImageNoAllocate só os formatos de
 *    32 bits por pixel ganham buffer próprio (o header documenta kvImageInvalidParameter nesse caso,
 *    o macOS aloca);
 *  - vImageCreate{RGB,Monochrome}ColorSpace... criam um espaço calibrado (CGColorSpaceCreateCalibrated*)
 *    com as primárias e o branco exatos; uma função de transferência que não é potência pura vira a
 *    potência que melhor a aproxima (o macOS gera um perfil ICC com curva paramétrica);
 *  - primárias que não formam matriz inversível e branco com y = 0 dão kvImageInvalidParameter, como o
 *    header documenta (o macOS cria o espaço assim mesmo, medido);
 *  - vImageConverter_CreateWithCGColorConversionInfo cria o conversor de formatos do mOS, que, como o
 *    vImageConverter_CreateWithCGImageFormat daqui, não aplica gerência de cor.
 * Código original do mOS (MIT).
 */
#include "vimage_onda13_comum.h"

typedef double cgf_t;   /* CGFloat */
typedef struct { cgf_t min, zero, full, max; } desc_t;
typedef struct { float R_Yp, G_Yp, B_Yp, R_Cb, G_Cb, B_Cb_R_Cr, G_Cr, B_Cr; } ymat_t;
typedef struct { cgf_t c0, c1, c2, c3, gamma, cutoff, c4, c5; } tfun_t;
typedef struct { float red_x, green_x, blue_x, white_x, red_y, green_y, blue_y, white_y; } prim_t;
typedef struct { float white_x, white_y; } branco_t;
typedef struct { uint32_t bpc, bpp; void *space; uint32_t bitmap, version; const cgf_t *decode; int intent; } cgfmt_t;
typedef struct { cgf_t w, h; } tam_t;

void *CFRetain(const void *);
void CFRelease(const void *);
unsigned char CFEqual(const void *, const void *);
void *CGColorSpaceRetain(void *s);
void *CGColorSpaceCreateDeviceRGB(void);
void CGColorSpaceRelease(void *s);
int CGColorSpaceGetModel(void *s);
size_t CGColorSpaceGetNumberOfComponents(void *s);
void *CGColorSpaceCreateCalibratedRGB(const cgf_t wp[3], const cgf_t bp[3], const cgf_t gamma[3], const cgf_t m[9]);
void *CGColorSpaceCreateCalibratedGray(const cgf_t wp[3], const cgf_t bp[3], cgf_t gamma);
uint32_t CVPixelBufferGetPixelFormatType(void *p);
void *CVPixelBufferGetBaseAddress(void *p);
size_t CVPixelBufferGetBytesPerRow(void *p);
size_t CVPixelBufferGetWidth(void *p);
size_t CVPixelBufferGetHeight(void *p);
unsigned char CVPixelBufferIsPlanar(void *p);
void *CVPixelBufferGetBaseAddressOfPlane(void *p, size_t i);
size_t CVPixelBufferGetBytesPerRowOfPlane(void *p, size_t i);
size_t CVPixelBufferGetWidthOfPlane(void *p, size_t i);
size_t CVPixelBufferGetHeightOfPlane(void *p, size_t i);
void *CVImageBufferGetColorSpace(void *p);
void *CVBufferGetAttachment(void *b, const void *key, uint32_t *modo);
long vImageBuffer_Init(vb_t *b, unsigned long h, unsigned long w, uint32_t bits, unsigned flags);
void *vImageConverter_CreateWithCGImageFormat(const cgfmt_t *s, const cgfmt_t *d, const cgf_t *bg, unsigned flags, long *err);
extern const void *kCVImageBufferChromaLocation_Left, *kCVImageBufferChromaLocation_Center, *kCVImageBufferChromaLocation_TopLeft,
    *kCVImageBufferChromaLocation_Top, *kCVImageBufferChromaLocation_BottomLeft, *kCVImageBufferChromaLocation_Bottom,
    *kCVImageBufferChromaLocation_DV420;
extern const void *kCVImageBufferYCbCrMatrixKey, *kCVImageBufferYCbCrMatrix_ITU_R_709_2, *kCVImageBufferYCbCrMatrix_ITU_R_601_4,
    *kCVImageBufferChromaLocationTopFieldKey;
extern const ymat_t *kvImage_ARGBToYpCbCrMatrix_ITU_R_709_2, *kvImage_ARGBToYpCbCrMatrix_ITU_R_601_4;

/* ---------------- kvImageDecodeArray_16Q12Format ---------------- */
/* 0 .. 65535 lido como 0 .. 65535 / 4096 em todos os canais (o alfa também passa pela decodificação) */
static const cgf_t vimage_onda13_dec16q12[8] = {0, 65535.0 / 4096, 0, 65535.0 / 4096, 0, 65535.0 / 4096, 0, 65535.0 / 4096};
const cgf_t *kvImageDecodeArray_16Q12Format = vimage_onda13_dec16q12;

/* ---------------- tabela de formatos do CoreVideo ---------------- */
enum { NOME_FIM = 0, NOME_R = 1, NOME_A = 17, NOME_IDX = 18, NOME_CROMA = 21, NOME_CB = 22, NOME_CR = 23, NOME_CG = 24 };
#define INFv __builtin_inf()
typedef struct {
    uint32_t fc;
    uint8_t ycc;    /* precisa de matriz e posição do croma */
    uint8_t alfa;   /* 0: guarda a dica; 1: guarda, padrão 1; 2: sem alfa (a dica é sempre 2); 3: o Create ignora, o Set guarda */
    uint8_t nch;
    int8_t nomes[4];
    desc_t d[4];
} cvent_t;
static const cvent_t vimage_onda13_cvtab[] = {
    {0x52476641u, 0, 0, 4, {1, 2, 3, 17}, {{-INFv, 0, 1, INFv}, {-INFv, 0, 1, INFv}, {-INFv, 0, 1, INFv}, {-INFv, 0, 1, INFv}}},   /* 128RGBAFloat */
    {0x00000010u, 0, 3, 3, {1, 2, 3}, {{0, 0, 31, 31}, {0, 0, 31, 31}, {0, 0, 31, 31}}},   /* 16BE555 */
    {0x42353635u, 0, 2, 3, {1, 2, 3}, {{0, 0, 31, 31}, {0, 0, 63, 63}, {0, 0, 31, 31}}},   /* 16BE565 */
    {0x62313667u, 0, 2, 1, {1}, {{0, 0, 65535, 65535}}},   /* 16Gray */
    {0x4c353535u, 0, 3, 3, {1, 2, 3}, {{0, 0, 31, 31}, {0, 0, 31, 31}, {0, 0, 31, 31}}},   /* 16LE555 */
    {0x35353531u, 0, 0, 4, {1, 2, 3, 17}, {{0, 0, 31, 31}, {0, 0, 31, 31}, {0, 0, 31, 31}, {0, 0, 1, 1}}},   /* 16LE5551 */
    {0x4c353635u, 0, 2, 3, {1, 2, 3}, {{0, 0, 31, 31}, {0, 0, 63, 63}, {0, 0, 31, 31}}},   /* 16LE565 */
    {0x00000021u, 0, 2, 1, {18}, {{0, 0, 0, 0}}},   /* 1IndexedGray_WhiteIsZero */
    {0x00000001u, 0, 2, 1, {1}, {{0, 0, 1, 1}}},   /* 1Monochrome */
    {0x32344247u, 0, 2, 3, {3, 2, 1}, {{0, 0, 255, 255}, {0, 0, 255, 255}, {0, 0, 255, 255}}},   /* 24BGR */
    {0x00000018u, 0, 2, 3, {1, 2, 3}, {{0, 0, 255, 255}, {0, 0, 255, 255}, {0, 0, 255, 255}}},   /* 24RGB */
    {0x00000002u, 0, 2, 1, {18}, {{0, 0, 1, 1}}},   /* 2Indexed */
    {0x00000022u, 0, 2, 1, {18}, {{0, 1, 0, 1}}},   /* 2IndexedGray_WhiteIsZero */
    {0x5231306bu, 0, 1, 4, {1, 2, 3, 17}, {{0, 0, 1023, 1023}, {0, 0, 1023, 1023}, {0, 0, 1023, 1023}, {0, 0, 3, 3}}},   /* 30RGB */
    {0x41424752u, 0, 0, 4, {17, 3, 2, 1}, {{0, 0, 255, 255}, {0, 0, 255, 255}, {0, 0, 255, 255}, {0, 0, 255, 255}}},   /* 32ABGR */
    {0x00000020u, 0, 0, 4, {17, 1, 2, 3}, {{0, 0, 255, 255}, {0, 0, 255, 255}, {0, 0, 255, 255}, {0, 0, 255, 255}}},   /* 32ARGB */
    {0x62333261u, 0, 0, 2, {17, 1}, {{0, 0, 65535, 65535}, {0, 0, 65535, 65535}}},   /* 32AlphaGray */
    {0x42475241u, 0, 0, 4, {3, 2, 1, 17}, {{0, 0, 255, 255}, {0, 0, 255, 255}, {0, 0, 255, 255}, {0, 0, 255, 255}}},   /* 32BGRA */
    {0x52474241u, 0, 0, 4, {1, 2, 3, 17}, {{0, 0, 255, 255}, {0, 0, 255, 255}, {0, 0, 255, 255}, {0, 0, 255, 255}}},   /* 32RGBA */
    {0x34323066u, 1, 2, 3, {20, 22, 23}, {{0, 0, 255, 255}, {0, 128, 255, 255}, {0, 128, 255, 255}}},   /* 420YpCbCr8BiPlanarFullRange */
    {0x34323076u, 1, 2, 3, {20, 22, 23}, {{0, 16, 235, 255}, {0, 128, 240, 255}, {0, 128, 240, 255}}},   /* 420YpCbCr8BiPlanarVideoRange */
    {0x79343230u, 1, 2, 3, {20, 22, 23}, {{0, 16, 235, 255}, {0, 128, 240, 255}, {0, 128, 240, 255}}},   /* 420YpCbCr8Planar */
    {0x66343230u, 1, 2, 3, {20, 22, 23}, {{0, 0, 255, 255}, {0, 128, 255, 255}, {0, 128, 255, 255}}},   /* 420YpCbCr8PlanarFullRange */
    {0x76323130u, 1, 2, 3, {23, 20, 22}, {{0, 512, 960, 1023}, {0, 64, 940, 1023}, {0, 512, 960, 1023}}},   /* 422YpCbCr10 */
    {0x76323136u, 1, 2, 3, {22, 20, 23}, {{0, 32768, 61440, 65535}, {0, 4096, 60160, 65535}, {0, 32768, 61440, 65535}}},   /* 422YpCbCr16 */
    {0x32767579u, 1, 2, 3, {22, 20, 23}, {{0, 128, 240, 255}, {0, 16, 235, 255}, {0, 128, 240, 255}}},   /* 422YpCbCr8 */
    {0x79757666u, 1, 2, 3, {20, 22, 23}, {{0, 0, 255, 255}, {0, 128, 255, 255}, {0, 128, 255, 255}}},   /* 422YpCbCr8FullRange */
    {0x79757673u, 1, 2, 3, {20, 22, 23}, {{0, 16, 235, 255}, {0, 128, 240, 255}, {0, 128, 240, 255}}},   /* 422YpCbCr8_yuvs */
    {0x61327679u, 1, 3, 4, {22, 20, 23, 17}, {{0, 128, 240, 255}, {0, 16, 235, 255}, {0, 128, 240, 255}, {0, 0, 255, 255}}},   /* 422YpCbCr_4A_8BiPlanar */
    {0x79343136u, 1, 3, 4, {17, 20, 22, 23}, {{0, 0, 65535, 65535}, {0, 4096, 60160, 65535}, {0, 32768, 61440, 65535}, {0, 32768, 61440, 65535}}},   /* 4444AYpCbCr16 */
    {0x79343038u, 1, 3, 4, {17, 20, 22, 23}, {{0, 0, 255, 255}, {0, 16, 235, 255}, {0, 128, 240, 255}, {0, 128, 240, 255}}},   /* 4444AYpCbCr8 */
    {0x76343038u, 1, 3, 4, {22, 20, 23, 17}, {{0, 128, 240, 255}, {0, 16, 235, 255}, {0, 128, 240, 255}, {0, 16, 235, 255}}},   /* 4444YpCbCrA8 */
    {0x72343038u, 1, 3, 4, {17, 20, 22, 23}, {{0, 0, 255, 255}, {0, 0, 219, 255}, {0, 128, 240, 255}, {0, 128, 240, 255}}},   /* 4444YpCbCrA8R */
    {0x76343130u, 1, 2, 3, {23, 20, 22}, {{0, 512, 960, 1023}, {0, 64, 940, 1023}, {0, 512, 960, 1023}}},   /* 444YpCbCr10 */
    {0x76333038u, 1, 2, 3, {23, 20, 22}, {{0, 128, 240, 255}, {0, 16, 235, 255}, {0, 128, 240, 255}}},   /* 444YpCbCr8 */
    {0x62343872u, 0, 2, 3, {1, 2, 3}, {{0, 0, 65535, 65535}, {0, 0, 65535, 65535}, {0, 0, 65535, 65535}}},   /* 48RGB */
    {0x00000004u, 0, 2, 1, {18}, {{0, 0, 3, 3}}},   /* 4Indexed */
    {0x00000024u, 0, 2, 1, {18}, {{0, 3, 0, 3}}},   /* 4IndexedGray_WhiteIsZero */
    {0x52476841u, 0, 0, 4, {1, 2, 3, 17}, {{-INFv, 0, 1, INFv}, {-INFv, 0, 1, INFv}, {-INFv, 0, 1, INFv}, {-INFv, 0, 1, INFv}}},   /* 64RGBAHalf */
    {0x00000008u, 0, 2, 1, {18}, {{0, 0, 7, 7}}},   /* 8Indexed */
    {0x00000028u, 0, 2, 1, {18}, {{0, 7, 0, 7}}},   /* 8IndexedGray_WhiteIsZero */
    {0x4c303068u, 0, 2, 1, {1}, {{-INFv, 0, 1, INFv}}},   /* OneComponent16Half */
    {0x4c303066u, 0, 2, 1, {1}, {{-INFv, 0, 1, INFv}}},   /* OneComponent32Float */
    {0x4c303038u, 0, 2, 1, {1}, {{0, 0, 255, 255}}},   /* OneComponent8 */
    {0x32433068u, 0, 3, 2, {1, 2}, {{-INFv, 0, 1, INFv}, {-INFv, 0, 1, INFv}}},   /* TwoComponent16Half */
    {0x32433066u, 0, 3, 2, {1, 2}, {{-INFv, 0, 1, INFv}, {-INFv, 0, 1, INFv}}},   /* TwoComponent32Float */
    {0x32433038u, 0, 2, 2, {1, 2}, {{0, 0, 255, 255}, {0, 0, 255, 255}}},   /* TwoComponent8 */
};

typedef struct cvf_s {
    uint32_t magic, fourcc; void *space; int opaque;   /* prefixo lido pelo accelerate_corpus2.c */
    int32_t ref;
    const cvent_t *e;
    int tem_mat;
    ymat_t mat;
    const void *siting;
    uint32_t nomes[5];
    desc_t d[4];
    void *ud;
    void (*ud_cb)(void *, void *);
} cvf_t;
#define CVF_MAGIC 0x43564654u
static cvf_t *cvf(const void *p) { return p && ((const cvf_t *)p)->magic == CVF_MAGIC ? (cvf_t *)p : 0; }

/* 1, 2, 4 e 8 bits: o canal se chama Monochrome com espaço cinza e Indexed com espaço indexado (medido) */
static void nome_mono(cvf_t *f) {
    uint32_t fc = f->fourcc;
    if ((fc == 1 || fc == 2 || fc == 4 || fc == 8) && f->space) f->nomes[0] = CGColorSpaceGetModel(f->space) == 0 ? NOME_R : NOME_IDX;
}
static const cvent_t *acha_fmt(uint32_t fc) {
    for (size_t i = 0; i < sizeof vimage_onda13_cvtab / sizeof vimage_onda13_cvtab[0]; i++)
        if (vimage_onda13_cvtab[i].fc == fc) return &vimage_onda13_cvtab[i];
    return 0;
}
/* modelo de espaço que o formato aceita (medido): RGB, cinza, ou cinza/indexado */
static int espaco_ok(const cvent_t *e, void *sp) {
    if (!sp) return 1;
    int m = CGColorSpaceGetModel(sp);
    if (e->ycc || e->nch >= 3) return m == 1;
    if (e->fc >= 0x21 && e->fc <= 0x28) return m == 5;   /* indexados WhiteIsZero: só espaço indexado */
    if (e->nomes[0] == NOME_IDX || e->fc == 1) return m == 0 || m == 5;
    return m == 0;
}
/* croma subamostrado: só nele a posição do croma é guardada (nos 4:4:4 fica NULL, medido) */
static int subamostra(const cvent_t *e) {
    switch (e->fc) {
    case 0x72343038u: case 0x76333038u: case 0x76343038u: case 0x76343130u: case 0x79343038u: case 0x79343136u: return 0;
    }
    return e->ycc;
}
static int siting_ok(const void *s) {
    const void *v[] = {kCVImageBufferChromaLocation_Left, kCVImageBufferChromaLocation_Center, kCVImageBufferChromaLocation_TopLeft,
                       kCVImageBufferChromaLocation_Top, kCVImageBufferChromaLocation_BottomLeft, kCVImageBufferChromaLocation_Bottom,
                       kCVImageBufferChromaLocation_DV420};
    for (int i = 0; i < 7; i++) if (v[i] && (s == v[i] || CFEqual(s, v[i]))) return 1;
    return 0;
}
static int mat_inversivel(const ymat_t *m) {
    double a = m->R_Yp, b = m->G_Yp, c = m->B_Yp, d = m->R_Cb, e = m->G_Cb, f = m->B_Cb_R_Cr, g = m->B_Cb_R_Cr, h = m->G_Cr, i = m->B_Cr;
    double det = a * (e * i - f * h) - b * (d * i - f * g) + c * (d * h - e * g);
    return det == det && (det > 1e-9 || det < -1e-9);
}

void *vImageCVImageFormat_Create(uint32_t fc, const void *matrix, const void *siting, void *space, int alfa1) {
    const cvent_t *e = acha_fmt(fc);
    if (!e || !espaco_ok(e, space)) return 0;
    if (e->ycc && matrix && !mat_inversivel(matrix)) return 0;
    if (siting && !siting_ok(siting)) return 0;
    cvf_t *f = calloc(1, sizeof *f);
    if (!f) return 0;
    f->magic = CVF_MAGIC; f->fourcc = fc; f->ref = 1; f->e = e;
    f->opaque = e->alfa == 1 ? 1 : e->alfa == 3 ? 0 : alfa1 != 0;
    f->space = space ? CGColorSpaceRetain(space) : 0;
    if (e->ycc && matrix) { memcpy(&f->mat, matrix, sizeof f->mat); f->tem_mat = 1; }
    if (subamostra(e) && siting) f->siting = CFRetain(siting);
    for (int i = 0; i < e->nch; i++) { f->nomes[i] = (uint32_t)e->nomes[i]; f->d[i] = e->d[i]; }
    nome_mono(f);
    return f;
}
void *vImageCVImageFormat_CreateWithCVPixelBuffer(void *pb) {
    if (!pb) return 0;
    uint32_t fc = CVPixelBufferGetPixelFormatType(pb);
    const cvent_t *e = acha_fmt(fc);
    if (!e) return 0;
    void *sp = CVImageBufferGetColorSpace(pb);
    if (sp && !espaco_ok(e, sp)) sp = 0;
    const void *mat = 0, *sit = 0;
    if (e->ycc) {
        const void *m = CVBufferGetAttachment(pb, kCVImageBufferYCbCrMatrixKey, 0);
        if (m && CFEqual(m, kCVImageBufferYCbCrMatrix_ITU_R_709_2)) mat = kvImage_ARGBToYpCbCrMatrix_ITU_R_709_2;
        else if (m && CFEqual(m, kCVImageBufferYCbCrMatrix_ITU_R_601_4)) mat = kvImage_ARGBToYpCbCrMatrix_ITU_R_601_4;
        sit = CVBufferGetAttachment(pb, kCVImageBufferChromaLocationTopFieldKey, 0);
        if (sit && !siting_ok(sit)) sit = 0;
    }
    return vImageCVImageFormat_Create(fc, mat, sit, sp, 0);
}
void *vImageCVImageFormat_Copy(const void *p) {
    cvf_t *f = cvf(p);
    if (!f) return 0;
    cvf_t *c = malloc(sizeof *c);
    if (!c) return 0;
    *c = *f;
    c->ref = 1; c->ud = 0; c->ud_cb = 0;   /* os dados do usuário não vão para a cópia (medido) */
    if (c->space) CGColorSpaceRetain(c->space);
    if (c->siting) CFRetain(c->siting);
    return c;
}
void vImageCVImageFormat_Retain(void *p) { cvf_t *f = cvf(p); if (f) __atomic_add_fetch(&f->ref, 1, __ATOMIC_RELAXED); }
void vImageCVImageFormat_Release(void *p) {
    cvf_t *f = cvf(p);
    if (!f || __atomic_sub_fetch(&f->ref, 1, __ATOMIC_ACQ_REL) > 0) return;
    if (f->ud_cb) f->ud_cb(f, f->ud);
    if (f->space) CGColorSpaceRelease(f->space);
    if (f->siting) CFRelease(f->siting);
    f->magic = 0;
    free(f);
}
uint32_t vImageCVImageFormat_GetFormatCode(const void *p) { cvf_t *f = cvf(p); return f ? f->fourcc : 0; }
uint32_t vImageCVImageFormat_GetChannelCount(const void *p) { cvf_t *f = cvf(p); return f ? f->e->nch : 0; }
const uint32_t *vImageCVImageFormat_GetChannelNames(const void *p) { cvf_t *f = cvf(p); return f ? f->nomes : 0; }
void *vImageCVImageFormat_GetColorSpace(const void *p) { cvf_t *f = cvf(p); return f ? f->space : 0; }
long vImageCVImageFormat_SetColorSpace(void *p, void *space) {
    cvf_t *f = cvf(p);
    if (!f) return V_NULL;
    if (!espaco_ok(f->e, space)) return V_FORMATO;   /* kvImageInvalidImageFormat (medido) */
    if (space) CGColorSpaceRetain(space);
    if (f->space) CGColorSpaceRelease(f->space);
    f->space = space;
    nome_mono(f);
    return 0;
}
const void *vImageCVImageFormat_GetChromaSiting(const void *p) { cvf_t *f = cvf(p); return f ? f->siting : 0; }
long vImageCVImageFormat_SetChromaSiting(void *p, const void *siting) {
    cvf_t *f = cvf(p);
    if (!f) return V_FORMATO;
    if (siting && !siting_ok(siting)) return V_PARAM;
    if (!subamostra(f->e)) return 0;   /* formato sem croma subamostrado: sem efeito */
    if (siting) CFRetain(siting);
    if (f->siting) CFRelease(f->siting);
    f->siting = siting;
    return 0;
}
const void *vImageCVImageFormat_GetConversionMatrix(const void *p, uint32_t *tipo) {
    cvf_t *f = cvf(p);
    if (tipo) *tipo = f && f->e->ycc ? 1u : 0u;
    return f && f->tem_mat ? &f->mat : 0;
}
long vImageCVImageFormat_CopyConversionMatrix(void *p, const void *matrix, uint32_t tipo) {
    cvf_t *f = cvf(p);
    if (!f || !matrix) return V_NULL;
    if (tipo == 0) return 0;   /* kvImageMatrixType_None: ignorado */
    if (!f->e->ycc || tipo > 1) return V_PARAM;
    if (!mat_inversivel(matrix)) return V_PARAM;
    memcpy(&f->mat, matrix, sizeof f->mat);
    f->tem_mat = 1;
    return 0;
}
int vImageCVImageFormat_GetAlphaHint(const void *p) { cvf_t *f = cvf(p); return !f ? 0 : f->e->alfa == 2 ? 2 : f->opaque; }
long vImageCVImageFormat_SetAlphaHint(void *p, int alfa1) {
    cvf_t *f = cvf(p);
    if (!f) return V_NULL;
    if (f->e->alfa != 2) f->opaque = alfa1 != 0;
    return 0;
}
static int idx_nome(const cvf_t *f, uint32_t t) {
    for (int i = 0; i < f->e->nch; i++) if (f->nomes[i] == t) return i;
    return -1;
}
const desc_t *vImageCVImageFormat_GetChannelDescription(const void *p, uint32_t t) {
    cvf_t *f = cvf(p);
    if (!f) return 0;
    int i = idx_nome(f, t);
    if (i < 0 && t == NOME_CROMA) { i = idx_nome(f, NOME_CB); if (i < 0) i = idx_nome(f, NOME_CR); }   /* croma: a do Cb (medido) */
    return i < 0 ? 0 : &f->d[i];
}
long vImageCVImageFormat_CopyChannelDescription(void *p, const desc_t *d, uint32_t t) {
    cvf_t *f = cvf(p);
    if (!f || !d) return V_NULL;
    int i = idx_nome(f, t);
    if (i < 0) return V_PARAM;
    f->d[i] = *d;
    return 0;
}
void *vImageCVImageFormat_GetUserData(const void *p) { cvf_t *f = cvf(p); return f ? f->ud : 0; }
long vImageCVImageFormat_SetUserData(void *p, void *ud, void (*cb)(void *, void *)) {
    cvf_t *f = cvf(p);
    if (!f) return V_NULL;
    if (f->ud_cb) f->ud_cb(f, f->ud);   /* o dado anterior é liberado na troca (medido) */
    f->ud = ud; f->ud_cb = cb;
    return 0;
}

/* ---------------- vImage_CGImageFormat e vImage_Buffer ---------------- */
uint32_t vImageCGImageFormat_GetComponentCount(const cgfmt_t *g) {
    if (!g) return 0;
    uint32_t n = g->space ? (uint32_t)CGColorSpaceGetNumberOfComponents(g->space) : 3;   /* sem espaço: RGB (medido) */
    uint32_t ai = g->bitmap & 0x1f;
    return n + (ai >= 1 && ai <= 6 ? 1 : 0);
}
/* medido: compara bitsPerComponent, bitmapInfo e o espaço (NULL vale DeviceRGB); bitsPerPixel, versão,
 * decode e intenção não contam */
unsigned char vImageCGImageFormat_IsEqual(const cgfmt_t *a, const cgfmt_t *b) {
    if (!a || !b) return 0;
    if (a->bpc != b->bpc || a->bitmap != b->bitmap) return 0;
    if (a->space == b->space) return 1;
    void *rgb = (!a->space || !b->space) ? CGColorSpaceCreateDeviceRGB() : 0;
    unsigned char r = CFEqual(a->space ? a->space : rgb, b->space ? b->space : rgb);
    if (rgb) CGColorSpaceRelease(rgb);
    return r;
}
tam_t vImageBuffer_GetSize(const vb_t *b) {
    tam_t t = {0, 0};
    if (b) { t.w = (cgf_t)b->width; t.h = (cgf_t)b->height; }
    return t;
}

/* ---------------- vImageConverterRef: ordem dos buffers ---------------- */
/* os conversores do mOS (accelerate_vimage.c) trabalham sempre com um buffer intercalado no formato CG */
#define CONV_MAGIC 0x56434e56u
static const uint32_t vimage_onda13_ordem_cg[2] = {NOME_CG, NOME_FIM};
static int conv_ok(const void *c) { return c && *(const uint32_t *)c == CONV_MAGIC; }
unsigned long vImageConverter_GetNumberOfSourceBuffers(const void *c) { return conv_ok(c) ? 1 : 0; }
unsigned long vImageConverter_GetNumberOfDestinationBuffers(const void *c) { return conv_ok(c) ? 1 : 0; }
const uint32_t *vImageConverter_GetSourceBufferOrder(const void *c) { return conv_ok(c) ? vimage_onda13_ordem_cg : 0; }
const uint32_t *vImageConverter_GetDestinationBufferOrder(const void *c) { return conv_ok(c) ? vimage_onda13_ordem_cg : 0; }
void *vImageConverter_CreateWithCGColorConversionInfo(const void *info, const cgfmt_t *s, const cgfmt_t *d, const cgf_t *bg, unsigned fl,
                                                      long *err) {
    if (!info) { if (err) *err = V_NULL; return 0; }
    return vImageConverter_CreateWithCGImageFormat(s, d, bg, fl, err);
}

/* ---------------- buffers apontando para um CVPixelBuffer ---------------- */
static long init_cv(vb_t *bufs, const void *conv, void *pb, unsigned fl, int de) {
    if (!bufs || !conv || !pb) return V_NULL;
    if (!conv_ok(conv)) return V_PARAM;
    int plano = CVPixelBufferIsPlanar(pb);
    uint8_t *base = plano ? CVPixelBufferGetBaseAddressOfPlane(pb, 0) : CVPixelBufferGetBaseAddress(pb);
    vb_t v = {base, plano ? CVPixelBufferGetHeightOfPlane(pb, 0) : CVPixelBufferGetHeight(pb),
              plano ? CVPixelBufferGetWidthOfPlane(pb, 0) : CVPixelBufferGetWidth(pb),
              plano ? CVPixelBufferGetBytesPerRowOfPlane(pb, 0) : CVPixelBufferGetBytesPerRow(pb)};
    if (fl & 512u) { bufs[0] = v; return 0; }   /* kvImageNoAllocate: direto no CVPixelBuffer travado */
    /* sem kvImageNoAllocate o macOS aloca um buffer próprio (e copia, na leitura) */
    switch (CVPixelBufferGetPixelFormatType(pb)) {
    case 0x20u: case 0x42475241u: case 0x52474241u: case 0x41424752u: break;
    default: return V_PARAM;
    }
    long e = vImageBuffer_Init(&bufs[0], v.height, v.width, 32, 0);
    if (e) return e;
    if (de && v.data)
        for (unsigned long y = 0; y < v.height; y++) memcpy(LINHA(&bufs[0], y), LINHA(&v, y), v.width * 4);
    return 0;
}
long vImageBuffer_InitForCopyFromCVPixelBuffer(vb_t *bufs, const void *conv, void *pb, unsigned fl) { return init_cv(bufs, conv, pb, fl, 1); }
long vImageBuffer_InitForCopyToCVPixelBuffer(vb_t *bufs, const void *conv, void *pb, unsigned fl) { return init_cv(bufs, conv, pb, fl, 0); }

/* ---------------- espaços de cor a partir de primárias ---------------- */
/* a função de transferência vai do linear ao codificado; o espaço guarda a inversa como potência */
static int gama_de(const tfun_t *t, cgf_t *g) {
    if (!(t->gamma > 0 || t->gamma < 0)) return -1;
    int pura = t->c0 == 1 && t->c1 == 1 && t->c2 == 0 && t->c3 == 0 && !(t->cutoff > -1e300);
    if (pura) { *g = 1.0 / t->gamma; return 0; }
    /* potência que melhor aproxima: mínimos quadrados de log(saída) contra log(entrada) em 0,05..1 */
    double sx = 0, sy = 0, sxx = 0, sxy = 0; int n = 0;
    for (int i = 1; i <= 64; i++) {
        double r = 0.05 + 0.95 * i / 64.0;
        double v = r >= t->cutoff ? t->c0 * pow(t->c1 * r + t->c2, t->gamma) + t->c3 : t->c4 * r + t->c5;
        if (!(v > 0)) continue;
        double x = log(v), y = log(r);   /* decodificar: r = v^g */
        sx += x; sy += y; sxx += x * x; sxy += x * y; n++;
    }
    double den = n * sxx - sx * sx;
    if (n < 2 || !(den > 1e-12 || den < -1e-12)) return -1;
    *g = (n * sxy - sx * sy) / den;
    return *g > 0 ? 0 : -1;
}
static int xyz_de(double x, double y, double o[3]) {
    if (!(y > 0 || y < 0)) return -1;
    o[0] = x / y; o[1] = 1; o[2] = (1 - x - y) / y;
    return 0;
}
static int inv3(const double m[9], double r[9]) {
    double det = m[0] * (m[4] * m[8] - m[5] * m[7]) - m[1] * (m[3] * m[8] - m[5] * m[6]) + m[2] * (m[3] * m[7] - m[4] * m[6]);
    if (!(det > 1e-12 || det < -1e-12)) return -1;
    r[0] = (m[4] * m[8] - m[5] * m[7]) / det; r[1] = (m[2] * m[7] - m[1] * m[8]) / det; r[2] = (m[1] * m[5] - m[2] * m[4]) / det;
    r[3] = (m[5] * m[6] - m[3] * m[8]) / det; r[4] = (m[0] * m[8] - m[2] * m[6]) / det; r[5] = (m[2] * m[3] - m[0] * m[5]) / det;
    r[6] = (m[3] * m[7] - m[4] * m[6]) / det; r[7] = (m[1] * m[6] - m[0] * m[7]) / det; r[8] = (m[0] * m[4] - m[1] * m[3]) / det;
    return 0;
}
void *vImageCreateRGBColorSpaceWithPrimariesAndTransferFunction(const prim_t *p, const tfun_t *t, int intent, unsigned fl, long *err) {
    (void)intent; (void)fl;
    if (err) *err = 0;
    if (!p || !t) { if (err) *err = V_NULL; return 0; }
    cgf_t g;
    double w[3], cr[3], cg[3], cb[3], m[9], mi[9];
    if (gama_de(t, &g) || xyz_de(p->white_x, p->white_y, w) || xyz_de(p->red_x, p->red_y, cr) || xyz_de(p->green_x, p->green_y, cg) ||
        xyz_de(p->blue_x, p->blue_y, cb)) { if (err) *err = V_PARAM; return 0; }
    /* linhas X, Y, Z; colunas R, G, B */
    m[0] = cr[0]; m[1] = cg[0]; m[2] = cb[0]; m[3] = cr[1]; m[4] = cg[1]; m[5] = cb[1]; m[6] = cr[2]; m[7] = cg[2]; m[8] = cb[2];
    if (inv3(m, mi)) { if (err) *err = V_PARAM; return 0; }
    double s[3];
    for (int i = 0; i < 3; i++) s[i] = mi[3 * i] * w[0] + mi[3 * i + 1] * w[1] + mi[3 * i + 2] * w[2];
    /* CGColorSpaceCreateCalibratedRGB: matriz {Xr, Yr, Zr, Xg, Yg, Zg, Xb, Yb, Zb} */
    cgf_t mm[9], wp[3] = {w[0], w[1], w[2]}, bp[3] = {0, 0, 0}, gg[3] = {g, g, g};
    for (int c = 0; c < 3; c++) for (int k = 0; k < 3; k++) mm[3 * c + k] = m[3 * k + c] * s[c];
    void *sp = CGColorSpaceCreateCalibratedRGB(wp, bp, gg, mm);
    if (!sp && err) *err = V_INTERNO;
    return sp;
}
void *vImageCreateMonochromeColorSpaceWithWhitePointAndTransferFunction(const branco_t *b, const tfun_t *t, int intent, unsigned fl, long *err) {
    (void)intent; (void)fl;
    if (err) *err = 0;
    if (!b || !t) { if (err) *err = V_NULL; return 0; }
    cgf_t g;
    double w[3];
    if (gama_de(t, &g) || xyz_de(b->white_x, b->white_y, w)) { if (err) *err = V_PARAM; return 0; }
    cgf_t wp[3] = {w[0], w[1], w[2]}, bp[3] = {0, 0, 0};
    void *sp = CGColorSpaceCreateCalibratedGray(wp, bp, g);
    if (!sp && err) *err = V_INTERNO;
    return sp;
}
