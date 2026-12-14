/*
 * Teste de host do núcleo do AVAudioMixInputParameters (userland/libsystem/avaudiomix_core.c) contra o AVFoundation do
 * macOS, no mesmo processo. O CMTime é o do mOS (userland/libsystem/cmtime.c), ligado ao executável.
 *  0. CMTimeAdd e CMTimeSubtract do mOS contra os do CoreMedia (chamados por dlsym), em escalas variadas;
 *  1. sequências aleatórias de setVolume:atTime: e setVolumeRamp... nos dois; cada exceção do macOS tem de ser um
 *     conflito ou um tempo não numérico do mOS, e getVolumeRampForTime: tem de dar a mesma resposta em vários tempos;
 *  2. a curva de volume aplicada: um WAV de amplitude constante lido pelo AVAssetReaderAudioMixOutput do macOS com
 *     várias misturas, comparado quadro a quadro com amx_gains (tolerância 0,02; o macOS suaviza por blocos, ver o .c).
 *   clang -fobjc-arc -O1 -w -Iuserland/libsystem tools/avaudiomix_test.m userland/libsystem/avaudiomix_core.c \
 *       userland/libsystem/cmtime.c -framework AVFoundation -framework CoreMedia -framework Foundation -o t && ./t DIR
 * Saída: "avaudiomix: N/N ok"
 */
#import <AVFoundation/AVFoundation.h>
#include "avaudiomix_core.h"
#include <dlfcn.h>

static int ok, n;
static void chk(const char *what, int cond) { n++; if (cond) ok++; else if (n - ok < 40) printf("FALHA: %s\n", what); }
static amx_time_t A(CMTime t) { amx_time_t r; memcpy(&r, &t, sizeof r); return r; }
static int same_time(CMTime a, amx_time_t b) { return a.value == b.value && a.timescale == b.timescale && a.flags == b.flags && a.epoch == b.epoch; }
static unsigned rs = 12345;
static unsigned rnd(unsigned m) { rs = rs * 1103515245u + 12345u; return (rs >> 8) % m; }
static CMTime rtime(void) {
    static const int32_t sc[] = {1, 2, 10, 600, 1000, 44100};
    int k = rnd(20);
    if (k == 0) return kCMTimeInvalid;
    if (k == 1) return kCMTimePositiveInfinity;
    int32_t s = sc[rnd(6)];
    return CMTimeMake((int64_t)rnd(12 * s) - s, s);
}

static void fuzz(void) {
    char msg[256];
    for (int seq = 0; seq < 3000; seq++) {
        AVMutableAudioMixInputParameters *p = [AVMutableAudioMixInputParameters audioMixInputParameters];
        amx_list_t l = {0};
        int ops = 1 + rnd(7);
        for (int o = 0; o < ops; o++) {
            int ramp = rnd(2);
            float v0 = rnd(11) / 10.f, v1 = rnd(11) / 10.f;
            CMTime s = rtime(), d = rnd(6) ? CMTimeMake((int64_t)rnd(8) - 1, rnd(2) ? 1 : 4) : rtime();
            int exc = 0, mine;
            @try {
                if (ramp) [p setVolumeRampFromStartVolume:v0 toEndVolume:v1 timeRange:(CMTimeRange){s, d}];   /* sem CMTimeRangeMake: o do mOS recusa duração negativa */
                else [p setVolume:v0 atTime:s];
            } @catch (NSException *e) { exc = 1; }
            mine = ramp ? amx_set_ramp(&l, v0, v1, A(s), A(d)) : amx_set_volume(&l, v0, A(s));
            snprintf(msg, sizeof msg, "seq %d op %d (%s %lld/%d dur %lld/%d f%u): exc %d mos %d", seq, o, ramp ? "rampa" : "volume",
                     s.value, s.timescale, d.value, d.timescale, d.flags, exc, mine);
            chk(msg, exc == (mine != AMX_OK));
            if (getenv("AMX_VERB")) printf("%s\n", msg);
        }
        for (int q = -4; q <= 48; q++) {
            CMTime t = CMTimeMake(q, 4);
            float a = -7, b = -7, x = -7, y = -7;
            CMTimeRange r = {kCMTimeInvalid, kCMTimeInvalid};
            amx_time_t ms = {0}, md = {0};
            BOOL got = [p getVolumeRampForTime:t startVolume:&a endVolume:&b timeRange:&r];
            int mg = amx_get(&l, A(t), &x, &y, &ms, &md);
            snprintf(msg, sizeof msg, "seq %d t=%d/4: macOS %d %g %g {%lld/%d f%u, %lld/%d f%u} mOS %d %g %g {%lld/%d f%u, %lld/%d f%u}", seq, q,
                     got, a, b, r.start.value, r.start.timescale, r.start.flags, r.duration.value, r.duration.timescale, r.duration.flags,
                     mg, x, y, ms.value, ms.timescale, ms.flags, md.value, md.timescale, md.flags);
            chk(msg, got == mg && (!got || (a == x && b == y && same_time(r.start, ms) && same_time(r.duration, md))));
        }
        amx_free(&l);
    }
}

/* ---- CMTimeAdd/CMTimeSubtract do mOS (cmtime.c, no executável) contra os do CoreMedia (dlsym) */
static void cm_arith(void) {
    void *h = dlopen("/System/Library/Frameworks/CoreMedia.framework/CoreMedia", RTLD_NOW);
    CMTime (*add)(CMTime, CMTime) = h ? dlsym(h, "CMTimeAdd") : 0, (*sub)(CMTime, CMTime) = h ? dlsym(h, "CMTimeSubtract") : 0;
    chk("dlsym do CoreMedia", add && sub && add != CMTimeAdd);
    if (!add || !sub) return;
    static const int32_t sc[] = {1, 2, 3, 4, 6, 10, 600, 1000, 44100, 48000, 90000, 1000000000, 999999937};
    char msg[200];
    for (int i = 0; i < 20000; i++) {
        CMTime a = CMTimeMake((int64_t)rnd(2000000) - 1000000, sc[rnd(13)]), b = CMTimeMake((int64_t)rnd(2000000) - 1000000, sc[rnd(13)]);
        if (rnd(8) == 0) a.value = 0;
        if (rnd(8) == 0) b.value = 0;
        if (rnd(16) == 0) a.flags |= kCMTimeFlags_HasBeenRounded;
        CMTime x = add(a, b), y = CMTimeAdd(a, b), z = sub(a, b), w = CMTimeSubtract(a, b);
        snprintf(msg, sizeof msg, "%lld/%d +- %lld/%d: macOS %lld/%d f%u, %lld/%d f%u; mOS %lld/%d f%u, %lld/%d f%u", a.value, a.timescale,
                 b.value, b.timescale, x.value, x.timescale, x.flags, z.value, z.timescale, z.flags, y.value, y.timescale, y.flags, w.value,
                 w.timescale, w.flags);
        chk(msg, !memcmp(&x, &y, sizeof x) && !memcmp(&z, &w, sizeof z));
    }
}

/* ---- curva aplicada */
static NSString *dcpath;
static void make_dc(NSString *dir) {
    dcpath = [dir stringByAppendingPathComponent:@"avaudiomix_dc.wav"];
    int frames = 44100 * 10;
    unsigned char h[44];
    memcpy(h, "RIFF", 4); *(uint32_t *)(h + 4) = 36 + frames * 2; memcpy(h + 8, "WAVEfmt ", 8);
    *(uint32_t *)(h + 16) = 16; *(uint16_t *)(h + 20) = 1; *(uint16_t *)(h + 22) = 1; *(uint32_t *)(h + 24) = 44100;
    *(uint32_t *)(h + 28) = 88200; *(uint16_t *)(h + 32) = 2; *(uint16_t *)(h + 34) = 16; memcpy(h + 36, "data", 4);
    *(uint32_t *)(h + 40) = frames * 2;
    FILE *f = fopen([dcpath fileSystemRepresentation], "wb");
    fwrite(h, 1, 44, f);
    short v = 16384;
    for (int i = 0; i < frames; i++) fwrite(&v, 2, 1, f);
    fclose(f);
}
typedef struct { int ramp; float v0, v1; double s, d; } op_t;
static void curve(const char *name, const op_t *ops, int nops) {
    AVURLAsset *a = [AVURLAsset URLAssetWithURL:[NSURL fileURLWithPath:dcpath] options:nil];
    AVAssetTrack *t = [[a tracksWithMediaType:AVMediaTypeAudio] firstObject];
    AVMutableAudioMixInputParameters *p = [AVMutableAudioMixInputParameters audioMixInputParametersWithTrack:t];
    amx_list_t l = {0};
    for (int i = 0; i < nops; i++) {
        CMTime s = CMTimeMakeWithSeconds(ops[i].s, 44100), d = CMTimeMakeWithSeconds(ops[i].d, 44100);
        if (ops[i].ramp) { [p setVolumeRampFromStartVolume:ops[i].v0 toEndVolume:ops[i].v1 timeRange:CMTimeRangeMake(s, d)]; amx_set_ramp(&l, ops[i].v0, ops[i].v1, A(s), A(d)); }
        else { [p setVolume:ops[i].v0 atTime:s]; amx_set_volume(&l, ops[i].v0, A(s)); }
    }
    AVMutableAudioMix *m = [AVMutableAudioMix audioMix];
    m.inputParameters = @[p];
    NSError *e = nil;
    AVAssetReader *r = [AVAssetReader assetReaderWithAsset:a error:&e];
    NSDictionary *st = @{AVFormatIDKey: @(kAudioFormatLinearPCM), AVLinearPCMBitDepthKey: @32, AVLinearPCMIsFloatKey: @YES,
                         AVLinearPCMIsNonInterleaved: @NO, AVLinearPCMIsBigEndianKey: @NO};
    AVAssetReaderAudioMixOutput *o = [AVAssetReaderAudioMixOutput assetReaderAudioMixOutputWithAudioTracks:@[t] audioSettings:st];
    o.audioMix = m;
    [r addOutput:o];
    [r startReading];
    amx_render_t rs = {0};
    long at = 0;
    double worst = 0, wt = 0;
    CMSampleBufferRef sb;
    while ((sb = [o copyNextSampleBuffer])) {
        CMItemCount k = CMSampleBufferGetNumSamples(sb);
        float *mac = malloc(k * 4), *mos = malloc(k * 4);
        CMBlockBufferCopyDataBytes(CMSampleBufferGetDataBuffer(sb), 0, k * 4, mac);
        amx_gains(&l, &rs, at / 44100.0, 44100, (unsigned)k, mos);
        for (long i = 0; i < k; i++) {
            double dlt = fabs(mac[i] / 0.5f - mos[i]);
            if (dlt > worst) { worst = dlt; wt = (at + i) / 44100.0; }
        }
        free(mac); free(mos);
        at += k;
        CFRelease(sb);
    }
    char msg[200];
    snprintf(msg, sizeof msg, "curva %s: %ld quadros, maior diferença %.5f em t=%.5f s", name, at, worst, wt);
    chk(msg, at == 441000 && worst < 0.02);
    printf("  %s\n", msg);
    amx_free(&l);
}

int main(int argc, char **argv) {
    @autoreleasepool {
        cm_arith();
        printf("  CMTimeAdd/Subtract: %d/%d\n", ok, n);
        fuzz();
        printf("  sequências aleatórias (com as anteriores): %d/%d\n", ok, n);
        make_dc(argc > 1 ? [NSString stringWithUTF8String:argv[1]] : NSTemporaryDirectory());
        static const op_t c1[] = {{0, 0.5f, 0, 1, 0}, {1, 1, 0, 3, 2}, {1, 0.2f, 0.8f, 7, 1}};
        static const op_t c2[] = {{1, 0.2f, 0.8f, 2, 1}, {0, 0.3f, 0, 5, 0}};
        static const op_t c3[] = {{0, 0.2f, 0, 1, 0}, {0, 0.8f, 0, 3, 0}};
        static const op_t c4[] = {{0, 0.0f, 0, 0, 0}, {1, 0, 1, 1, 0.5}, {1, 1, 0.25f, 4, 3}, {0, 1.5f, 0, 8, 0}};
        static const op_t c5[] = {{1, 0.3f, 0.6f, 0.5, 0.01}, {1, 0.9f, 0.1f, 0.6, 2.4}, {0, 0.05f, 0, 9.5, 0}};
        curve("abre/rampa/rampa", c1, 3);
        curve("rampa/abre", c2, 2);
        curve("abre/abre", c3, 2);
        curve("zero, rampas e 1,5", c4, 4);
        curve("rampa curta", c5, 3);
        /* fora: salto seguido de rampa no sentido contrário (1,0 -> 0,5 subindo a 10/s; 0,2 -> 0,9 descendo a 20/s): o
         * macOS muda de uma execução para outra (0,02 a 0,13 de diferença), o bloco em que o salto cai não é fixo */
        static const op_t c6[] = {{1, 0.5f, 0, 2, 0.05}, {1, 0, 0.8f, 6, 0.002}};
        curve("rampas de 10 e 400 por segundo", c6, 2);
        curve("sem entradas", 0, 0);
        printf("avaudiomix: %d/%d ok\n", ok, n);
    }
    return ok == n ? 0 : 1;
}
