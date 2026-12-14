/* mOS — Captura de Tela: a parte sem tela nem disco (seleção, recorte, nome do arquivo, miniatura,
 * cantos da janela, escala da gravação e preferências). O kernel usa em ui/captura.c; o teste de host
 * (tools/captura_host.c) inclui este arquivo com -DMOS_HOST_TEST. */
#pragma once

#ifdef MOS_HOST_TEST
#include <stdio.h>
#include <string.h>
#endif

typedef struct { int x, y, w, h; } cm_rect;

/* destinos de "Salvar em" e temporizadores do menu Opções */
enum { CM_MESA, CM_DOCUMENTOS, CM_IMAGENS, CM_PREVIEW, CM_NDEST };
static const char *const cm_dest_nome[CM_NDEST] = {"Mesa", "Documentos", "Imagens", "Pré-Visualização"};
static const int cm_timer_s[3] = {0, 5, 10};

typedef struct {
    int destino;          /* CM_* */
    int timer;            /* índice em cm_timer_s */
    int miniatura;        /* miniatura flutuante no canto (padrão: sim) */
    int lembrar;          /* lembrar a última seleção (padrão: sim) */
    int ponteiro;         /* desenhar o ponteiro do mouse na imagem (padrão: não) */
    int modo;             /* último modo da barra (1 tela, 2 janela, 3 seleção, 4/5 gravação) */
} cm_prefs;

static inline void cm_prefs_padrao(cm_prefs *p) {
    p->destino = CM_MESA; p->timer = 0; p->miniatura = 1; p->lembrar = 1; p->ponteiro = 0; p->modo = 3;
}

/* arrastar de (ax,ay) até (bx,by): retângulo com largura e altura >= 1 */
static inline cm_rect cm_normaliza(int ax, int ay, int bx, int by) {
    cm_rect r;
    r.x = ax < bx ? ax : bx;
    r.y = ay < by ? ay : by;
    r.w = ax < bx ? bx - ax : ax - bx;
    r.h = ay < by ? by - ay : ay - by;
    if (r.w < 1) r.w = 1;
    if (r.h < 1) r.h = 1;
    return r;
}

/* parte de r dentro da tela sw×sh; w = h = 0 se não sobrar nada */
static inline cm_rect cm_recorta(cm_rect r, int sw, int sh) {
    int x0 = r.x < 0 ? 0 : r.x, y0 = r.y < 0 ? 0 : r.y;
    int x1 = r.x + r.w > sw ? sw : r.x + r.w, y1 = r.y + r.h > sh ? sh : r.y + r.h;
    cm_rect o = {x0, y0, x1 - x0, y1 - y0};
    if (o.w <= 0 || o.h <= 0) { o.w = o.h = 0; }
    return o;
}

/* "Captura de Tela 2026-12-14 às 09.05.03.png"; n > 1 acrescenta " (n)" antes da extensão, como o Finder */
static inline void cm_nome(char *out, int cap, const char *base, int ano, int mes, int dia, int h, int mi, int s,
                           int n, const char *ext) {
    if (n > 1) snprintf(out, cap, "%s %04d-%02d-%02d às %02d.%02d.%02d (%d).%s", base, ano, mes, dia, h, mi, s, n, ext);
    else snprintf(out, cap, "%s %04d-%02d-%02d às %02d.%02d.%02d.%s", base, ano, mes, dia, h, mi, s, ext);
}

/* tamanho da miniatura: cabe em maxw×maxh sem distorcer, nunca maior que a imagem, mínimo 1 */
static inline void cm_mini_tam(int w, int h, int maxw, int maxh, int *tw, int *th) {
    if (w <= 0 || h <= 0) { *tw = *th = 1; return; }
    long a = (long)maxw * h, b = (long)maxh * w;      /* compara maxw/w com maxh/h sem ponto flutuante */
    int ow, oh;
    if (a <= b) { ow = maxw; oh = (int)((long)h * maxw / w); }
    else { oh = maxh; ow = (int)((long)w * maxh / h); }
    if (ow > w || oh > h) { ow = w; oh = h; }
    *tw = ow < 1 ? 1 : ow;
    *th = oh < 1 ? 1 : oh;
}

/* cobertura (0..255) do pixel (x,y) num retângulo w×h de cantos com raio r: 255 dentro, 0 fora.
 * A captura de janela usa isto para os cantos ficarem transparentes no PNG, com borda suave. */
static inline int cm_canto_alpha(int x, int y, int w, int h, int r) {
    if (r <= 0) return 255;
    int cx, cy;
    if (x < r) cx = r; else if (x >= w - r) cx = w - r - 1; else return 255;
    if (y < r) cy = r; else if (y >= h - r) cy = h - r - 1; else return 255;
    /* 4×4 amostras no pixel: conta quantas caem dentro do círculo */
    int dentro = 0;
    for (int sy = 0; sy < 4; sy++)
        for (int sx = 0; sx < 4; sx++) {
            int px = x * 8 + sx * 2 + 1 - (cx * 8 + 4), py = y * 8 + sy * 2 + 1 - (cy * 8 + 4);
            if ((long)px * px + (long)py * py <= (long)(r * 8) * (r * 8)) dentro++;
        }
    return dentro * 255 / 16;
}

/* gravação de tela: passo da amostragem para o quadro caber em ~640 px de largura (1 = tamanho real) */
static inline int cm_grav_passo(int w, int h) {
    int p = (w + 639) / 640, q = (h + 479) / 480;
    if (q > p) p = q;
    return p < 1 ? 1 : p;
}

/* preferências em "chave=valor" por linha; valores fora da faixa ficam com o padrão */
static inline int cm_prefs_escreve(char *out, int cap, const cm_prefs *p) {
    return snprintf(out, cap, "destino=%d\ntimer=%d\nminiatura=%d\nlembrar=%d\nponteiro=%d\nmodo=%d\n",
                    p->destino, p->timer, p->miniatura, p->lembrar, p->ponteiro, p->modo);
}
static inline void cm_prefs_le(const char *t, int n, cm_prefs *p) {
    cm_prefs_padrao(p);
    int i = 0;
    while (i < n) {
        char k[16]; int kn = 0, v = 0, neg = 0, tem = 0;
        while (i < n && t[i] != '=' && t[i] != '\n') { if (kn < 15) k[kn++] = t[i]; i++; }
        k[kn] = 0;
        if (i < n && t[i] == '=') {
            i++;
            if (i < n && t[i] == '-') { neg = 1; i++; }
            while (i < n && t[i] >= '0' && t[i] <= '9') { v = v * 10 + (t[i] - '0'); tem = 1; i++; if (v > 1000) v = 1000; }
        }
        while (i < n && t[i] != '\n') i++;
        i++;
        if (!tem) continue;
        if (neg) v = -v;
        if (!strcmp(k, "destino") && v >= 0 && v < CM_NDEST) p->destino = v;
        else if (!strcmp(k, "timer") && v >= 0 && v < 3) p->timer = v;
        else if (!strcmp(k, "miniatura")) p->miniatura = v != 0;
        else if (!strcmp(k, "lembrar")) p->lembrar = v != 0;
        else if (!strcmp(k, "ponteiro")) p->ponteiro = v != 0;
        else if (!strcmp(k, "modo") && v >= 1 && v <= 5) p->modo = v;
    }
}
