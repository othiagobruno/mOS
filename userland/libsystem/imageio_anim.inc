/* mOS ImageIO — CGAnimateImageAtURLWithBlock e CGAnimateImageDataWithBlock (CGImageAnimation.h).
 * Incluído no fim do imageio_cf.inc, fora do teste de host (usa a fila principal do dispatch.c e blocos).
 * A animação anda na fila principal: cada quadro vira um CGImage, o bloco recebe (índice, imagem, &stop) e o próximo
 * quadro é agendado com o atraso do quadro atual (o mesmo piso de 100 ms do GIF para atraso < 11 ms), ou com o
 * kCGImageAnimationDelayTime das opções. O laço segue o número de repetições do arquivo (0 = para sempre; sem a
 * marca no arquivo, toca uma vez) ou o kCGImageAnimationLoopCount das opções (kCFNumberPositiveInfinity = para sempre). */

IIOK(kCGImageAnimationStartIndex, "StartIndex")
IIOK(kCGImageAnimationDelayTime, "DelayTime")
IIOK(kCGImageAnimationLoopCount, "LoopCount")

void *_Block_copy(const void *b);
void _Block_release(const void *b);
void dispatch_after_f(u64 when, void *q, void *ctx, void (*fn)(void *));
void dispatch_async_f(void *q, void *ctx, void (*fn)(void *));
u64 dispatch_time(u64 when, long delta);
extern char _dispatch_main_q[];

enum {
    kAnimParamErr = -22140, kAnimCorrupt = -22141, kAnimUnsupported = -22142, kAnimIncomplete = -22143, kAnimAlloc = -22144
};

typedef struct { void *isa; int flags, reserved; void (*invoke)(void *blk, size_t index, void *image, bool *stop); } iio_anim_blk;
typedef struct {
    void *src;           /* CGImageSource retida */
    void *block;         /* cópia do bloco */
    size_t i, n;
    long plays_left;     /* voltas que faltam depois da atual; < 0 = para sempre */
    double delay;        /* > 0: atraso fixo das opções, em segundos */
} iio_anim;

static void anim_end(iio_anim *a) {
    CFRelease(a->src);
    _Block_release(a->block);
    free(a);
}
static void anim_tick(void *ctx) {
    iio_anim *a = ctx;
    isrc_t *s = as_src(a->src);
    void *img = CGImageSourceCreateImageAtIndex(a->src, a->i, 0);
    bool stop = 0;
    if (!img) { anim_end(a); return; }
    ((iio_anim_blk *)a->block)->invoke(a->block, a->i, img, &stop);
    CFRelease(img);
    if (stop) { anim_end(a); return; }
    double d = a->delay > 0 ? a->delay : clamp_delay(s->img.f[a->i].delay_ms);
    if (++a->i >= a->n) {
        /* fim de uma volta: um quadro só não tem o que repetir */
        if (a->n < 2 || a->plays_left == 0) { anim_end(a); return; }
        if (a->plays_left > 0) a->plays_left--;
        a->i = 0;
    }
    dispatch_after_f(dispatch_time(0, (long)(d * 1e9)), _dispatch_main_q, a, anim_tick);
}

static int anim_start(void *src, void *opts, void *block) {
    isrc_t *s = as_src(src);
    if (!s) return kAnimCorrupt;
    int st = CGImageSourceGetStatus(src);
    if (st == ST_INCOMPLETE) return kAnimIncomplete;
    const char *u = src_uti(s);
    if (u && strcmp(u, "com.compuserve.gif") && strcmp(u, "public.png") && strcmp(u, "org.webmproject.webp")) return kAnimUnsupported;
    if (st != ST_COMPLETE || !src_ensure(s) || s->img.nframes < 1) return kAnimCorrupt;
    iio_anim *a = calloc(1, sizeof *a);
    if (!a) return kAnimAlloc;
    a->block = _Block_copy(block);
    if (!a->block) { free(a); return kAnimAlloc; }
    a->src = CFRetain(src);
    a->n = (size_t)s->img.nframes;
    double v;
    if (opt_num(opts, kCGImageAnimationStartIndex, &v) && v >= 0 && v < (double)a->n) a->i = (size_t)v;
    if (opt_num(opts, kCGImageAnimationDelayTime, &v) && v > 0) a->delay = v;
    long plays;
    if (opt_num(opts, kCGImageAnimationLoopCount, &v)) plays = v > 1e15 ? -1 : v < 1 ? 1 : (long)v;
    else plays = s->img.loop_count == 0 ? -1 : s->img.loop_count < 0 ? 1 : s->img.loop_count;
    a->plays_left = plays < 0 ? -1 : plays - 1;
    /* o primeiro quadro também sai na fila principal: a função volta antes de o bloco rodar */
    dispatch_async_f(_dispatch_main_q, a, anim_tick);
    return 0;
}

int CGAnimateImageAtURLWithBlock(void *url, void *opts, void *block) {
    if (!url || !block) return kAnimParamErr;
    void *src = CGImageSourceCreateWithURL(url, 0);
    if (!src) return kAnimCorrupt;
    int r = anim_start(src, opts, block);
    CFRelease(src);
    return r;
}
int CGAnimateImageDataWithBlock(void *data, void *opts, void *block) {
    if (!data || !block) return kAnimParamErr;
    void *src = CGImageSourceCreateWithData(data, 0);
    if (!src) return kAnimCorrupt;
    int r = anim_start(src, opts, block);
    CFRelease(src);
    return r;
}
