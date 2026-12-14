/* mOS — teste de host do RTC CMOS (kernel/dev/rtc.c), com o MC146818 emulado em tools/rtc_host/kernel.h.
 *   gcc -O1 -fsanitize=address,undefined -Itools/rtc_host tools/rtc_host.c -o /tmp/rtc && /tmp/rtc   -> "rtc: ok"
 * Cobre: BCD e binário, 12 h e 24 h (meia-noite e meio-dia), século pelo índice da FADT (0x32) e sem ele, espera
 * do UIP, fuso (UTC-3) atravessando dia, mês, ano e 29 de fevereiro, dia da semana, escrita e leitura de volta
 * nos quatro modos e o alarme (regs. 1/3/5 e AIE). O hardware de verdade (o FCH do PC) não passa por aqui. */
#include <stdio.h>
#include <string.h>
#include "../kernel/dev/rtc.c"

u8 g_cmos[128];
u8 g_cmos_idx;
u8 g_century_idx;
int g_uip_reads;

static int fails, checks;
static void ok(int c, const char *m) { checks++; if (!c) { fails++; printf("FALHOU: %s\n", m); } }
static u8 bcd(int v) { return (u8)(((v / 10) << 4) | (v % 10)); }

/* põe uma hora no CMOS no modo pedido (reg. B: bit 2 = binário, bit 1 = 24 h) */
static void poke(int Y, int M, int D, int h, int m, int s, int bin, int h24) {
    memset(g_cmos, 0, sizeof g_cmos);
    g_cmos[0x0B] = (u8)((bin ? 4 : 0) | (h24 ? 2 : 0));
    int hh = h, pm = 0;
    if (!h24) { pm = h >= 12; hh = h % 12; if (!hh) hh = 12; }
    g_cmos[0] = bin ? (u8)s : bcd(s);
    g_cmos[2] = bin ? (u8)m : bcd(m);
    g_cmos[4] = (u8)((bin ? (u8)hh : bcd(hh)) | (pm ? 0x80 : 0));
    g_cmos[7] = bin ? (u8)D : bcd(D);
    g_cmos[8] = bin ? (u8)M : bcd(M);
    g_cmos[9] = bin ? (u8)(Y % 100) : bcd(Y % 100);
    if (g_century_idx) g_cmos[g_century_idx] = bin ? (u8)(Y / 100) : bcd(Y / 100);
}
static int is(const datetime_t *d, int Y, int M, int D, int h, int m, int s) {
    return d->year == Y && d->month == M && d->day == D && d->hour == h && d->minute == m && d->second == s;
}

int main(void) {
    datetime_t d;
    g_century_idx = 0x32;              /* o índice da FADT no PC */
    g_rtc_is_utc = true;
    g_tz_offset_min = -180;

    /* leitura nos quatro modos, com meia-noite, meio-dia e a tarde em 12 h */
    static const int hs[] = {0, 12, 13, 23, 1};
    for (int mode = 0; mode < 4; mode++) {
        int bin = mode & 1, h24 = (mode >> 1) & 1;
        for (unsigned i = 0; i < sizeof hs / sizeof hs[0]; i++) {
            poke(2026, 12, 13, hs[i], 34, 56, bin, h24);
            rtc_now_utc(&d);
            char m[96];
            snprintf(m, sizeof m, "leitura %s %s %02d:34:56", bin ? "bin" : "bcd", h24 ? "24h" : "12h", hs[i]);
            ok(is(&d, 2026, 12, 13, hs[i], 34, 56), m);
        }
    }
    /* 2026-12-13 é domingo */
    poke(2026, 12, 13, 10, 0, 0, 0, 1);
    rtc_now_utc(&d);
    ok(d.weekday == 0, "domingo 2026-12-13");
    poke(2000, 2, 29, 10, 0, 0, 0, 1);
    rtc_now_utc(&d);
    ok(d.weekday == 2, "terça 2000-02-29");

    /* século: pelo índice; sem índice ou com valor fora de 19..30, 20xx */
    poke(1999, 12, 31, 23, 59, 59, 0, 1);
    rtc_now_utc(&d);
    ok(d.year == 1999, "século 19 pelo índice 0x32");
    g_century_idx = 0;
    poke(2031, 1, 1, 0, 0, 0, 0, 1);
    rtc_now_utc(&d);
    ok(d.year == 2031, "sem índice de século: 20xx");
    g_century_idx = 0x32;
    poke(2026, 1, 1, 0, 0, 0, 0, 1);
    g_cmos[0x32] = 0x45;               /* lixo no campo do século */
    rtc_now_utc(&d);
    ok(d.year == 2026, "século inválido: 20xx");

    /* espera o fim do ciclo de atualização (UIP) */
    poke(2026, 6, 1, 8, 0, 0, 0, 1);
    g_uip_reads = 50;
    rtc_now_utc(&d);
    ok(is(&d, 2026, 6, 1, 8, 0, 0) && g_uip_reads == 0, "espera o UIP");

    /* fuso UTC-3 atravessando dia, mês, ano e o 29 de fevereiro */
    poke(2027, 1, 1, 1, 30, 0, 0, 1);
    rtc_now(&d);
    ok(is(&d, 2026, 12, 31, 22, 30, 0), "UTC-3 volta o ano");
    poke(2024, 3, 1, 2, 0, 0, 0, 1);
    rtc_now(&d);
    ok(is(&d, 2024, 2, 29, 23, 0, 0), "UTC-3 cai em 29/02 (bissexto)");
    poke(2023, 3, 1, 2, 0, 0, 0, 1);
    rtc_now(&d);
    ok(is(&d, 2023, 2, 28, 23, 0, 0), "UTC-3 cai em 28/02");
    poke(2100, 3, 1, 0, 0, 0, 0, 1);
    rtc_now(&d);
    ok(is(&d, 2100, 2, 28, 21, 0, 0), "2100 não é bissexto");
    g_tz_offset_min = 330;             /* UTC+5:30 */
    poke(2026, 12, 31, 20, 0, 0, 0, 1);
    rtc_now(&d);
    ok(is(&d, 2027, 1, 1, 1, 30, 0), "UTC+5:30 avança o ano");
    g_tz_offset_min = -180;

    /* RTC em hora local (Windows): rtc_now_utc devolve o UTC */
    g_rtc_is_utc = false;
    poke(2026, 12, 31, 22, 0, 0, 0, 1);
    rtc_now_utc(&d);
    ok(is(&d, 2027, 1, 1, 1, 0, 0), "RTC local: UTC = local + 3 h");
    g_rtc_is_utc = true;

    /* escrita e leitura de volta nos quatro modos; o SET (reg. B bit 7) sai desligado e o modo fica */
    for (int mode = 0; mode < 4; mode++) {
        int bin = mode & 1, h24 = (mode >> 1) & 1;
        for (unsigned i = 0; i < sizeof hs / sizeof hs[0]; i++) {
            poke(2000, 1, 1, 0, 0, 0, bin, h24);
            datetime_t w = {2031, 7, 4, hs[i], 5, 9, 0};
            rtc_set_utc(&w);
            rtc_now_utc(&d);
            char m[96];
            snprintf(m, sizeof m, "escrita %s %s %02d:05:09", bin ? "bin" : "bcd", h24 ? "24h" : "12h", hs[i]);
            ok(is(&d, 2031, 7, 4, hs[i], 5, 9) && g_cmos[0x0B] == (u8)((bin ? 4 : 0) | (h24 ? 2 : 0)), m);
            ok(g_cmos[0x32] == (bin ? 20 : 0x20), "escrita grava o século");
            ok(g_cmos[6] == 6, "escrita grava o dia da semana (sexta = 6)");
        }
    }
    /* RTC em hora local: a escrita converte UTC para local */
    g_rtc_is_utc = false;
    poke(2000, 1, 1, 0, 0, 0, 0, 1);
    datetime_t w = {2027, 1, 1, 1, 0, 0, 0};
    rtc_set_utc(&w);
    g_rtc_is_utc = true;
    rtc_now_utc(&d);
    ok(is(&d, 2026, 12, 31, 22, 0, 0), "escrita em RTC local grava a hora local");

    /* alarme: regs. 1/3/5 no modo do RTC, AIE ligado; desligar tira o AIE */
    poke(2026, 1, 1, 0, 0, 0, 0, 0);                         /* BCD, 12 h */
    ok(rtc_alarm_set_utc(18, 45, 30, true), "alarme aceito");
    ok(g_cmos[1] == 0x30 && g_cmos[3] == 0x45 && g_cmos[5] == (0x06 | 0x80) && (g_cmos[0x0B] & 0x20), "alarme 18:45:30 em BCD 12 h");
    ok(rtc_alarm_set_utc(0, 0, 0, false) && !(g_cmos[0x0B] & 0x20), "alarme desligado");
    poke(2026, 1, 1, 0, 0, 0, 1, 1);                         /* binário, 24 h */
    ok(rtc_alarm_set_utc(0, 7, 8, true) && g_cmos[1] == 8 && g_cmos[3] == 7 && g_cmos[5] == 0, "alarme 00:07:08 binário 24 h");

    /* CMOS com lixo (bateria fraca): cada campo fora da faixa vira o mínimo, sem ler fora da tabela de meses */
    poke(2026, 1, 1, 0, 0, 0, 0, 1);                         /* BCD, 24 h */
    g_cmos[8] = 0x13; g_cmos[7] = 0x45; g_cmos[4] = 0x29; g_cmos[2] = 0x61; g_cmos[0] = 0x99;
    rtc_now_utc(&d);
    ok(is(&d, 2026, 1, 1, 0, 0, 0), "lixo no CMOS: mês, dia, hora, minuto e segundo no mínimo");
    poke(2026, 1, 1, 0, 0, 0, 0, 1);
    g_cmos[8] = 0x00; g_cmos[7] = 0x01; g_cmos[9] = 0xFA;     /* mês 0, ano BCD inválido */
    rtc_now(&d);                                              /* UTC-3 recua o dia: precisa de mês válido */
    ok(d.month == 12 && d.day == 31 && d.year == 1999 && d.hour == 21, "mês 0 e ano inválido: 2000-01-01 menos 3 h");
    poke(2026, 2, 1, 12, 0, 0, 1, 1);                         /* binário: 31/02 não existe */
    g_cmos[7] = 31;
    rtc_now_utc(&d);
    ok(d.month == 2 && d.day == 1, "31 de fevereiro vira 1º de fevereiro");

    if (fails) { printf("rtc: %d de %d verificações falharam\n", fails, checks); return 1; }
    printf("rtc: ok (%d verificações)\n", checks);
    return 0;
}
