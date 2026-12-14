/* Só macOS: mede no AudioToolbox os layouts de canal padrão e grava userland/libsystem/audio_layout_tab.inc.
 *   cc -O1 tools/audio_layout_gen.c -framework AudioToolbox -o /tmp/alg && /tmp/alg > userland/libsystem/audio_layout_tab.inc
 * Percorre as tags hi<<16|n (hi 2..4095, n 0..64), fica com as de rótulos fixos (as de canais livres, Discrete e
 * HOA, o audio_layout.c gera), e grava de cada uma o bitmap (BitmapForLayoutTag) e, por canal, o rótulo e as
 * coordenadas esféricas que o ChannelLayoutForTag devolve. Depois, os rótulos e coordenadas de cada bit do
 * kAudioChannelBit_* (ChannelLayoutForBitmap de um bit só). Os dados são do comportamento medido, não de código. */
#include <AudioToolbox/AudioToolbox.h>
#include <stdio.h>
#include <stdlib.h>

static void desc(const AudioChannelDescription *d) {
    if (d->mChannelFlags != 0 && d->mChannelFlags != kAudioChannelFlags_SphericalCoordinates) { fprintf(stderr, "flag inesperada\n"); exit(1); }
    if (d->mChannelFlags && (d->mCoordinates[0] != (int)d->mCoordinates[0] || d->mCoordinates[1] != (int)d->mCoordinates[1] || d->mCoordinates[2] != 1)) {
        fprintf(stderr, "coordenada não inteira\n");
        exit(1);
    }
    printf("{%u, %d, %d, %d},", d->mChannelLabel == 0xFFFFFFFFu ? 0xFFFFu : d->mChannelLabel, (int)d->mCoordinates[0], (int)d->mCoordinates[1],
           d->mChannelFlags ? 1 : 0);
}

int main(void) {
    static unsigned char buf[1 << 16];
    static struct { UInt32 tag, bm, off, n; } rows[512];
    int nr = 0;
    UInt32 off = 0;
    printf("/* Gerado por tools/audio_layout_gen.c num macOS 27.2 (13 dez. 2026): os layouts de canal padrão que o\n"
           " * AudioToolbox expande (kAudioFormatProperty_ChannelLayoutForTag), o bitmap de cada um\n"
           " * (kAudioFormatProperty_BitmapForLayoutTag, 0 = sem bitmap) e, por canal, o rótulo e as coordenadas esféricas\n"
           " * (azimute, elevação; distância 1) que o macOS preenche. Em ordem crescente de tag: a busca reversa\n"
           " * (TagForChannelLayout) devolve a primeira que casa, como o macOS. Não edite à mão. */\n");
    printf("typedef struct { u16 label; i16 az; i8 el; u8 sph; } lay_ch_t;\n");
    printf("static const lay_ch_t lay_labels[] = {\n");
    for (UInt32 hi = 2; hi < 4096; hi++)
        for (UInt32 n = 0; n <= 64; n++) {
            AudioChannelLayoutTag t = hi << 16 | n;
            if (hi == 147 || hi == 190 || hi == 191 || hi == 0xFFFF) continue;   /* canais livres */
            UInt32 sz = sizeof buf;
            if (AudioFormatGetProperty(kAudioFormatProperty_ChannelLayoutForTag, 4, &t, &sz, buf)) continue;
            AudioChannelLayout *l = (AudioChannelLayout *)buf;
            UInt32 bm = 0, os = 4;
            if (AudioFormatGetProperty(kAudioFormatProperty_BitmapForLayoutTag, 4, &t, &os, &bm)) bm = 0;
            printf("    ");
            for (UInt32 k = 0; k < l->mNumberChannelDescriptions; k++) { desc(&l->mChannelDescriptions[k]); printf(" "); }
            printf("/* 0x%08X */\n", t);
            rows[nr].tag = t, rows[nr].bm = bm, rows[nr].off = off, rows[nr].n = l->mNumberChannelDescriptions;
            off += l->mNumberChannelDescriptions;
            nr++;
        }
    printf("};\n");
    printf("static const struct { u32 tag, bitmap; u16 off; u8 n; } lay_tab[] = {\n");
    for (int i = 0; i < nr; i++) printf("    {0x%08X, 0x%X, %u, %u},\n", rows[i].tag, rows[i].bm, rows[i].off, rows[i].n);
    printf("};\n");
    printf("/* rótulo e coordenadas de cada kAudioChannelBit_* (ChannelLayoutForBitmap de um bit; 0xFFFF = Unknown) */\n");
    printf("static const lay_ch_t lay_bits[32] = {\n");
    for (int b = 0; b < 32; b++) {
        UInt32 bm = 1u << b, sz = sizeof buf;
        if (AudioFormatGetProperty(kAudioFormatProperty_ChannelLayoutForBitmap, 4, &bm, &sz, buf)) { fprintf(stderr, "bit %d\n", b); return 1; }
        printf(b % 6 ? " " : "    ");
        desc(&((AudioChannelLayout *)buf)->mChannelDescriptions[0]);
        if (b % 6 == 5 || b == 31) printf("\n");
    }
    printf("};\n");
    return 0;
}
