/* mOS — teste de host do mixer do kernel (kernel/dev/sound.c) com um backend HD Audio de mentira.
 *
 *   cc -O1 -g -fsanitize=address,undefined -DMOS_HOST_TEST -Itools/sound_host tools/sound_host.c -lm -o /tmp/snd && /tmp/snd
 *
 * Confere: curva de volume em dB e rampa do ganho mestre, streams dos apps (escrita até o anel encher, tocados,
 * underrun, ganho, pausa, descarte, fechamento na saída do processo), AudioDeviceDuck, limitador suave, captura com
 * ganho de entrada, a mistura do sistema (ScreenCaptureKit) e o que entrou com os jacks do hda.c: um volume por
 * saída (alto-falantes e fones guardam cada um o seu, o mudo do codec segue) e o nome da entrada que muda junto com
 * o jack, inclusive com um microfone USB por cima. */
#include <stdarg.h>
#include "kernel.h"

static u64 ticks = 1000;
u64 timer_ticks(void) { return ticks; }
u32 rand32(void) { static u32 s = 1; s = s * 1664525u + 1013904223u; return s; }
static char logbuf[1 << 14];
static usize logn;
void kprintf(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    char tmp[512];
    int n = vsnprintf(tmp, sizeof tmp, fmt, ap);
    va_end(ap);
    if (n > 0 && logn + (usize)n < sizeof logbuf) { memcpy(logbuf + logn, tmp, (usize)n); logn += (usize)n; logbuf[logn] = 0; }
}

/* backend de mentira: o que o hda.c diria */
static int port = 0;                                         /* HDA_PORT_*: 0 alto-falantes, 1 fones */
static const char *port_name[] = {"Alto-falantes internos", "Fones de ouvido"};
static const char *in_name = "Microfone interno";
static int mute_calls, last_mute = -1;
bool hda_probe(char *name, usize n) { snprintf(name, n, "Áudio HD AMD (codec 10ec:0269)"); return true; }
void hda_service(void) {}
void hda_set_mute(bool mute) { mute_calls++; last_mute = mute; }
bool hda_input_available(void) { return true; }
const char *hda_input_name(void) { return in_name; }
int hda_output_port(void) { return port; }
const char *hda_output_port_name(void) { return port_name[port]; }
bool ac97_probe(char *name, usize n) { (void)name; (void)n; return false; }
void ac97_service(void) {}
void ac97_set_mute(bool mute) { (void)mute; }
bool ac97_input_available(void) { return false; }
const char *ac97_input_name(void) { return ""; }

#include "../kernel/dev/sound.c"

static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALHA %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

static i16 out[48000 * 2];
static void render(u32 n) { snd_render(out, n); }
static void settle(void) { for (int i = 0; i < 200; i++) render(BLOCK); }  /* a rampa do ganho mestre chega ao alvo */
static i16 *fill(u32 n, i16 l, i16 r) {
    static i16 buf[30000 * 2];
    for (u32 i = 0; i < n; i++) { buf[i * 2] = l; buf[i * 2 + 1] = r; }
    return buf;
}

int main(void) {
    CHECK(audio_init(), "audio_init com o backend HDA");
    CHECK(!strcmp(audio_device_name(), "Áudio HD AMD (codec 10ec:0269)"), "nome: %s", audio_device_name());
    CHECK(audio_input_available() && !strcmp(audio_input_name(), "Microfone interno"), "entrada: %s", audio_input_name());

    /* curva de volume: 100% = 0 dB, 50% = -18 dB, 0 = mudo */
    audio_set_volume(100);
    CHECK(gm_target == 65536, "100%% = 0 dB (%d)", gm_target);
    audio_set_volume(50);
    CHECK(abs(gm_target - (i32)(powf(10.0f, -18.0f / 20.0f) * 65536.0f)) <= 2, "50%% = -18 dB (%d)", gm_target);
    mute_calls = 0;
    audio_set_volume(0);
    CHECK(gm_target == 0 && mute_calls == 1 && last_mute == 1, "0%% muta o codec");
    audio_set_volume(100);
    CHECK(mute_calls == 2 && last_mute == 0, "sair do 0%% desmuta o codec");
    settle();
    CHECK(gm_cur == 65536, "a rampa chega ao alvo (%d)", gm_cur);

    /* streams */
    int s = audio_stream_open(5);
    CHECK(s >= 0, "stream aberto (%d)", s);
    CHECK(audio_stream_write(5, s, fill(30000, 10000, -10000), 30000) == STREAM_CAP, "escrita para no anel cheio (%u quadros)", STREAM_CAP);
    CHECK(audio_stream_write(6, s, fill(10, 1, 1), 10) == 0, "outro processo não escreve no stream");
    render(1000);
    CHECK(out[0] == 10000 && out[1] == -10000 && out[999 * 2] == 10000, "o stream sai sem mudança a 0 dB (%d, %d)", out[0], out[1]);
    u32 q; u64 played, und;
    audio_stream_state(5, s, &q, &played, &und);
    CHECK(q == STREAM_CAP - 1000 && played == 1000 && und == 0, "estado: na fila %u, tocados %llu", q, (unsigned long long)played);
    audio_stream_ctl(5, s, 32768, -1, false);
    render(BLOCK);
    CHECK(out[0] == 5000, "ganho 0,5 (%d)", out[0]);
    audio_stream_ctl(5, s, 65536, 1, false);
    audio_stream_state(5, s, &q, &played, &und);
    u32 q0 = q;
    render(BLOCK);
    audio_stream_state(5, s, &q, &played, &und);
    CHECK(q == q0 && out[0] == 0, "pausado: o anel não anda e sai silêncio");
    audio_stream_ctl(5, s, -1, 0, true);
    render(BLOCK);
    audio_stream_state(5, s, &q, &played, &und);
    CHECK(q == 0 && und == 1, "descarte esvazia; anel vazio conta underrun (%llu)", (unsigned long long)und);

    /* AudioDeviceDuck: o processo 7 abaixa os outros para 1/4 */
    audio_stream_write(5, s, fill(4000, 8000, 8000), 4000);
    audio_duck(7, 16384, 0);
    render(BLOCK);
    CHECK(out[0] == 2000, "duck a 0,25 (%d)", out[0]);
    audio_duck(9, 65536, 0);
    render(BLOCK);
    CHECK(out[0] == 2000, "outro processo não desfaz o duck");
    int s7 = audio_stream_open(7);
    audio_stream_write(7, s7, fill(100, 1000, 1000), 100);
    render(BLOCK);
    CHECK(out[0] == 2000 + 1000, "quem abaixou toca cheio (%d)", out[0]);
    audio_stream_proc_exit(7);
    render(BLOCK);
    CHECK(out[0] == 8000, "a saída do processo desfaz o duck e fecha o stream (%d)", out[0]);
    CHECK(!st_of(7, s7), "stream do processo que saiu fechado");

    /* limitador suave: dois streams cheios não estouram */
    int s2 = audio_stream_open(8);
    audio_stream_ctl(5, s, -1, -1, true);
    audio_stream_write(5, s, fill(200, 30000, -30000), 200);
    audio_stream_write(8, s2, fill(200, 30000, -30000), 200);
    render(BLOCK);
    CHECK(out[0] > 24576 && out[0] <= 32767 && out[1] < -24576 && out[1] >= -32767, "60000 vira %d / %d", out[0], out[1]);
    CHECK(soft_clip(20000) == 20000 && soft_clip(24576) == 24576 && soft_clip(1000000) <= 32767, "abaixo de 0,75 FS passa sem mudança");
    audio_stream_close(8, s2);

    /* mistura do sistema (ScreenCaptureKit) */
    i16 sysb[64 * 2];
    u64 pos = 0;
    audio_system_read(sysb, 64, &pos);                       /* liga o anel e marca o agora */
    audio_stream_ctl(5, s, -1, -1, true);
    audio_stream_write(5, s, fill(64, 1234, 4321), 64);
    render(64);
    CHECK(audio_system_read(sysb, 64, &pos) == 64 && sysb[0] == 1234 && sysb[127] == 4321, "a mistura do sistema lê o que saiu");

    /* captura com ganho de entrada */
    snd_capture(fill(100, 20000, -20000), 100);
    audio_set_input_volume(50);
    snd_capture(fill(100, 20000, -20000), 100);
    i16 cap[300 * 2];
    u32 got = audio_capture_read(cap, 300);
    CHECK(got == 200 && cap[0] == 20000 && cap[200 * 2 - 2] == 10000, "captura: %u quadros, ganho 100%% e 50%% (%d, %d)", got, cap[0], cap[398]);
    audio_set_input_volume(100);

    /* volume por saída: alto-falantes a 70%, fones a 30% */
    audio_set_volume(70);
    audio_poll();                                            /* marca a saída atual */
    port = 1;
    audio_poll();
    CHECK(audio_get_volume() == 70, "fones na primeira vez herdam o volume (%d)", audio_get_volume());
    CHECK(strstr(logbuf, "Áudio: saída Fones de ouvido") != NULL, "o log diz a saída nova");
    audio_set_volume(30);
    port = 0;
    audio_poll();
    CHECK(audio_get_volume() == 70, "de volta aos alto-falantes: 70%% (%d)", audio_get_volume());
    port = 1;
    audio_poll();
    CHECK(audio_get_volume() == 30, "fones de novo: 30%% (%d)", audio_get_volume());
    CHECK(audio_output_port() == 1 && !strcmp(audio_output_port_name(), "Fones de ouvido"), "audio_output_port: %s", audio_output_port_name());
    /* alto-falantes no mudo, fones não: o mudo do codec acompanha */
    port = 0;
    audio_poll();
    audio_set_volume(0);
    mute_calls = 0;
    port = 1;
    audio_poll();
    CHECK(audio_get_volume() == 30 && mute_calls == 1 && last_mute == 0, "fones a 30%% tiram o codec do mudo");
    port = 0;
    audio_poll();
    CHECK(audio_get_volume() == 0 && last_mute == 1, "alto-falantes voltam no mudo");

    /* a entrada muda de nome com o jack */
    in_name = "Microfone";
    audio_poll();
    CHECK(!strcmp(audio_input_name(), "Microfone"), "entrada depois do jack: %s", audio_input_name());
    audio_input_attach("Microfone USB");
    in_name = "Microfone interno";
    audio_poll();
    CHECK(!strcmp(audio_input_name(), "Microfone USB"), "com microfone USB o nome do USB fica (%s)", audio_input_name());
    audio_input_detach();
    CHECK(!strcmp(audio_input_name(), "Microfone interno"), "ao tirar o USB volta a entrada atual do codec (%s)", audio_input_name());

    if (fails) { printf("sound: %d de %d verificações FALHARAM\n", fails, checks); return 1; }
    printf("sound: ok (%d verificações)\n", checks);
    return 0;
}
