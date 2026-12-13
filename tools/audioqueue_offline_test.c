/* Host: renderização offline do AudioQueue (AudioQueueSetOfflineRenderFormat / AudioQueueOfflineRender) e
 * MusicDeviceSysEx, no coreaudio.c de verdade. Compila como o tools/midia_audio_test.sh (stubs que abortam no
 * que este caminho não chama; o decodificador fica de fora com stubs próprios):
 *   gcc -std=gnu11 -O1 -w -fno-builtin -Iuserland/libsystem/kshim -Iuserland/libsystem -Ikernel/include \
 *       -c userland/libsystem/coreaudio.c -o /tmp/ca.o
 *   gcc -O1 -w tools/audioqueue_offline_test.c /tmp/ca.o tools/audioconverter_host_stubs.c -lm -lpthread -o /tmp/aqo
 * → "audioqueue_offline: N/N ok". */
#include <stdint.h>
#include <stdio.h>
#include <string.h>

typedef struct {
    double mSampleRate;
    uint32_t mFormatID, mFormatFlags, mBytesPerPacket, mFramesPerPacket, mBytesPerFrame, mChannelsPerFrame, mBitsPerChannel, mReserved;
} asbd_t;
typedef struct {
    uint32_t mAudioDataBytesCapacity, pad0;
    void *mAudioData;
    uint32_t mAudioDataByteSize, pad1;
    void *mUserData;
    uint32_t mPacketDescriptionCapacity, pad2;
    void *mPacketDescriptions;
    uint32_t mPacketDescriptionCount, pad3;
} aqbuf_t;
int AudioQueueNewOutput(const asbd_t *, void *, void *, void *, void *, uint32_t, void **);
int AudioQueueAllocateBuffer(void *, uint32_t, aqbuf_t **);
int AudioQueueEnqueueBuffer(void *, aqbuf_t *, uint32_t, const void *);
int AudioQueueSetOfflineRenderFormat(void *, const asbd_t *, const void *);
int AudioQueueOfflineRender(void *, const void *, aqbuf_t *, uint32_t);
int AudioQueueStart(void *, const void *);
int AudioQueueDispose(void *, uint8_t);
int MusicDeviceSysEx(void *, const uint8_t *, uint32_t);
/* o decodificador não entra neste teste */
void *cx_pdec_open(void) { return 0; }
int cx_pdec_decode(void) { return -1; }
void cx_pdec_close(void) {}
int cx_media_tcc(const char *s) { (void)s; return 0; }
int cx_pcm_s16_resample(void) { return 0; }

static int ok, tot, devolvidos;
static void chk(int c, const char *m) { tot++; if (c) ok++; else printf("FALHA: %s\n", m); }
static void cb(void *ud, void *q, aqbuf_t *b) { (void)ud; (void)q; (void)b; devolvidos++; }

int main(void) {
    asbd_t f = {44100, 0x6C70636D, 1 | 8, 8, 1, 8, 2, 32, 0};   /* float32 estéreo intercalado */
    void *q = 0;
    chk(AudioQueueNewOutput(&f, (void *)cb, 0, 0, 0, 0, &q) == 0 && q, "AudioQueueNewOutput");
    aqbuf_t *in = 0, *out = 0;
    AudioQueueAllocateBuffer(q, 64 * 8, &in);
    AudioQueueAllocateBuffer(q, 64 * 4, &out);
    float *s = in->mAudioData;
    for (int i = 0; i < 64; i++) { s[i * 2] = 0.5f; s[i * 2 + 1] = -0.25f; }
    in->mAudioDataByteSize = 64 * 8;
    chk(AudioQueueOfflineRender(q, 0, out, 16) == -66626, "OfflineRender sem modo offline: InvalidOfflineMode");
    asbd_t o48 = {48000, 0x6C70636D, 4 | 8, 4, 1, 4, 2, 16, 0};
    chk(AudioQueueSetOfflineRenderFormat(q, &o48, 0) != 0, "taxa diferente da fila é recusada (sem reamostrar)");
    asbd_t o = {44100, 0x6C70636D, 4 | 8, 4, 1, 4, 2, 16, 0};     /* s16 estéreo */
    chk(AudioQueueSetOfflineRenderFormat(q, &o, 0) == 0, "SetOfflineRenderFormat s16");
    AudioQueueEnqueueBuffer(q, in, 0, 0);
    chk(AudioQueueStart(q, 0) == 0, "Start offline");
    chk(AudioQueueOfflineRender(q, 0, out, 0) == 0 && out->mAudioDataByteSize == 0, "primeira chamada com 0 quadros");
    chk(AudioQueueOfflineRender(q, 0, out, 40) == 0 && out->mAudioDataByteSize == 160, "40 quadros s16 estéreo");
    int16_t *r = out->mAudioData;
    chk(r[0] > 16000 && r[0] < 16500 && r[1] < -8000 && r[1] > -8300, "amostras convertidas (0.5, -0.25)");
    chk(devolvidos == 0, "buffer ainda não acabou");
    chk(AudioQueueOfflineRender(q, 0, out, 64) == 0 && out->mAudioDataByteSize == 256, "pede além do enfileirado");
    r = out->mAudioData;
    chk(r[2 * 23] > 16000 && r[2 * 24] == 0 && r[2 * 63] == 0, "24 quadros restantes e silêncio depois");
    chk(devolvidos == 1, "buffer consumido volta pelo callback");
    chk(MusicDeviceSysEx(0, (const uint8_t *)"\xf0\xf7", 2) == -50, "MusicDeviceSysEx sem unidade: paramErr");
    printf("audioqueue_offline: %d/%d ok\n", ok, tot);
    return ok == tot ? 0 : 1;
}
