/* mOS — Máquina do Tempo: a lógica sem interface.
 *
 * Manifesto (parse e gravação), nomes de instantâneo, retenção, decisão de reaproveitar o hash, conjunto de hashes
 * (deduplicação e coleta de lixo dos objetos) e exclusões. Não toca no VFS nem na tela: o kernel/apps/maquinatempo.c
 * usa estas funções, e o tools/maquinatempo_host.c as testa no host (cc -DMOS_HOST_TEST).
 * O formato do backup está documentado no topo do maquinatempo.c. */
#pragma once

#ifdef MOS_HOST_TEST
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
typedef uint8_t u8;
typedef uint32_t u32;
typedef uint64_t u64;
typedef int64_t i64;
typedef size_t usize;
#define MT_ALLOC(n) malloc(n)
#define MT_REALLOC(p, n) realloc(p, n)
#define MT_FREE(p) free(p)
#else
#include "kernel.h"
#define MT_ALLOC(n) kmalloc(n)
#define MT_REALLOC(p, n) krealloc(p, n)
#define MT_FREE(p) kfree(p)
#endif

#define MT_MAGIC "#mosbackup"
#define MT_VERSAO 1
#define MT_DIA 86400LL

/* ================================================================== buffer de texto que cresce */
typedef struct { char *p; usize len, cap; bool err; } mt_buf_t;

static inline void mt_buf_put(mt_buf_t *b, const char *s, usize n) {
    if (b->err) return;
    if (b->len + n + 1 > b->cap) {
        usize nc = b->cap ? b->cap * 2 : 4096;
        while (nc < b->len + n + 1) nc *= 2;
        char *np = MT_REALLOC(b->p, nc);
        if (!np) { b->err = true; return; }
        b->p = np;
        b->cap = nc;
    }
    memcpy(b->p + b->len, s, n);
    b->len += n;
    b->p[b->len] = 0;
}
static inline void mt_buf_puts(mt_buf_t *b, const char *s) { mt_buf_put(b, s, strlen(s)); }
static inline void mt_buf_putc(mt_buf_t *b, char c) { mt_buf_put(b, &c, 1); }
static inline void mt_buf_u64(mt_buf_t *b, u64 v) {
    char t[24];
    int k = 0;
    do { t[k++] = (char)('0' + v % 10); v /= 10; } while (v);
    while (k) mt_buf_putc(b, t[--k]);
}
static inline void mt_buf_i64(mt_buf_t *b, i64 v) {
    if (v < 0) { mt_buf_putc(b, '-'); mt_buf_u64(b, (u64)0 - (u64)v); }
    else mt_buf_u64(b, (u64)v);
}
static inline void mt_buf_free(mt_buf_t *b) { MT_FREE(b->p); b->p = NULL; b->len = b->cap = 0; b->err = false; }

/* campo de texto: \ vira \\, tab vira \t e quebra de linha vira \n (o caminho pode ter qualquer coisa menos NUL) */
static inline void mt_buf_esc(mt_buf_t *b, const char *s) {
    for (; *s; s++) {
        if (*s == '\\') mt_buf_puts(b, "\\\\");
        else if (*s == '\t') mt_buf_puts(b, "\\t");
        else if (*s == '\n') mt_buf_puts(b, "\\n");
        else if (*s == '\r') mt_buf_puts(b, "\\r");
        else mt_buf_putc(b, *s);
    }
}
static inline void mt_unesc(char *s) {
    char *o = s;
    for (; *s; s++) {
        if (*s == '\\' && s[1]) {
            s++;
            *o++ = *s == 't' ? '\t' : *s == 'n' ? '\n' : *s == 'r' ? '\r' : *s;
        } else *o++ = *s;
    }
    *o = 0;
}

/* números sem libc */
static inline bool mt_parse_u64(const char *s, u64 *out) {
    if (!s || !*s) return false;
    u64 v = 0;
    for (; *s; s++) {
        if (*s < '0' || *s > '9') return false;
        u64 dg = (u64)(*s - '0');
        if (v > (~(u64)0 - dg) / 10) return false;
        v = v * 10 + dg;
    }
    *out = v;
    return true;
}
static inline bool mt_parse_i64(const char *s, i64 *out) {
    bool neg = s && *s == '-';
    u64 v;
    if (!mt_parse_u64(neg ? s + 1 : s, &v) || v > (u64)1 << 62) return false;
    *out = neg ? -(i64)v : (i64)v;
    return true;
}

/* ================================================================== hash em hexadecimal */
static inline void mt_hex(const u8 h[32], char out[65]) {
    static const char d[] = "0123456789abcdef";
    for (int i = 0; i < 32; i++) { out[2 * i] = d[h[i] >> 4]; out[2 * i + 1] = d[h[i] & 15]; }
    out[64] = 0;
}
static inline int mt_hexval(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}
/* só minúsculas: o nome do objeto é exatamente o que mt_hex produz */
static inline bool mt_unhex(const char *s, u8 out[32]) {
    for (int i = 0; i < 32; i++) {
        int a = mt_hexval(s[2 * i]), b = a < 0 ? -1 : mt_hexval(s[2 * i + 1]);
        if (a < 0 || b < 0) return false;
        out[i] = (u8)(a << 4 | b);
    }
    return s[64] == 0;
}
static inline bool mt_is_hex64(const char *s) { u8 t[32]; return s && mt_unhex(s, t); }

/* ================================================================== datas (segundos desde 1970, hora local do RTC) */
static inline i64 mt_days(int y, int m, int d) {
    y -= m <= 2;
    i64 era = (y >= 0 ? y : y - 399) / 400;
    i64 yoe = y - era * 400;
    i64 doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    i64 doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}
static inline void mt_from_days(i64 z, int *y, int *m, int *d) {
    z += 719468;
    i64 era = (z >= 0 ? z : z - 146096) / 146097;
    i64 doe = z - era * 146097;
    i64 yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    i64 yy = yoe + era * 400;
    i64 doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    i64 mp = (5 * doy + 2) / 153;
    *d = (int)(doy - (153 * mp + 2) / 5 + 1);
    *m = (int)(mp < 10 ? mp + 3 : mp - 9);
    *y = (int)(yy + (*m <= 2));
}
static inline i64 mt_floordiv(i64 a, i64 b) { i64 q = a / b; return (a % b && (a < 0) != (b < 0)) ? q - 1 : q; }

static inline void mt_put2(char *o, int v) { o[0] = (char)('0' + v / 10 % 10); o[1] = (char)('0' + v % 10); }
/* "AAAA-MM-DD-HHMMSS" (17 caracteres + NUL) */
static inline void mt_snap_name(i64 t, char out[18]) {
    i64 day = mt_floordiv(t, MT_DIA), sec = t - day * MT_DIA;
    int y, m, d;
    mt_from_days(day, &y, &m, &d);
    mt_put2(out, y / 100); mt_put2(out + 2, y % 100); out[4] = '-';
    mt_put2(out + 5, m); out[7] = '-';
    mt_put2(out + 8, d); out[10] = '-';
    mt_put2(out + 11, (int)(sec / 3600)); mt_put2(out + 13, (int)(sec / 60 % 60)); mt_put2(out + 15, (int)(sec % 60));
    out[17] = 0;
}
static inline bool mt_snap_parse(const char *s, i64 *t) {
    static const char pat[] = "dddd-dd-dd-dddddd";
    for (int i = 0; i < 17; i++) {
        if (pat[i] == 'd' ? (s[i] < '0' || s[i] > '9') : s[i] != '-') return false;
    }
    if (s[17]) return false;
#define MT_N(a, n) ({ int _v = 0; for (int _i = 0; _i < (n); _i++) _v = _v * 10 + (s[(a) + _i] - '0'); _v; })
    int y = MT_N(0, 4), mo = MT_N(5, 2), d = MT_N(8, 2), h = MT_N(11, 2), mi = MT_N(13, 2), se = MT_N(15, 2);
#undef MT_N
    if (mo < 1 || mo > 12 || d < 1 || d > 31 || h > 23 || mi > 59 || se > 59) return false;
    *t = mt_days(y, mo, d) * MT_DIA + h * 3600 + mi * 60 + se;
    return true;
}

/* ================================================================== retenção (como o Time Machine)
 * Guarda todos os instantâneos das últimas 24 horas, o mais novo de cada dia do último mês (30 dias) e o mais novo de
 * cada semana (de segunda a domingo) antes disso. O mais novo de todos fica sempre; um instantâneo "do futuro"
 * (relógio atrasado depois do backup) também. t[] em qualquer ordem; keep[i] diz se t[i] fica. Devolve quantos ficam. */
static inline int mt_retain(const i64 *t, int n, i64 now, bool *keep) {
    int kept = 0;
    for (int i = 0; i < n; i++) keep[i] = false;
    /* do mais novo para o mais velho, sem alterar t[]: escolhe a cada passo o maior ainda não visitado */
    bool *seen = MT_ALLOC((usize)(n ? n : 1));
    if (!seen) { for (int i = 0; i < n; i++) keep[i] = true; return n; }
    for (int i = 0; i < n; i++) seen[i] = false;
    i64 last_day = (i64)1 << 62, last_week = (i64)1 << 62;
    for (int step = 0; step < n; step++) {
        int b = -1;
        for (int i = 0; i < n; i++) if (!seen[i] && (b < 0 || t[i] > t[b])) b = i;
        seen[b] = true;
        i64 age = now - t[b];
        bool k;
        if (step == 0 || age < MT_DIA) k = true;
        else if (age < 30 * MT_DIA) {
            i64 day = mt_floordiv(t[b], MT_DIA);
            k = day != last_day;
            last_day = day;
        } else {
            i64 week = mt_floordiv(mt_floordiv(t[b], MT_DIA) + 3, 7);   /* 1/1/1970 foi quinta: +3 começa na segunda */
            k = week != last_week;
            last_week = week;
        }
        if (k) { keep[b] = true; kept++; }
    }
    MT_FREE(seen);
    return kept;
}
/* disco cheio: o mais velho que pode sair (nunca o mais novo); -1 se só há um */
static inline int mt_oldest(const i64 *t, int n) {
    if (n < 2) return -1;
    int o = 0, nw = 0;
    for (int i = 1; i < n; i++) { if (t[i] < t[o]) o = i; if (t[i] > t[nw]) nw = i; }
    return o == nw ? -1 : o;
}

/* ================================================================== manifesto
 * Primeira linha:  #mosbackup \t 1 \t <quando, segundos> \t <pasta de origem>
 * Depois, uma linha por item:  caminho \t tipo \t tamanho \t mtime \t sha256
 *   caminho  relativo à pasta de origem, sem "/" no começo, escapado (\\ \t \n \r)
 *   tipo     "d" pasta, "f" arquivo
 *   tamanho  bytes (0 nas pastas)
 *   mtime    ns desde 1970 do VFS (vnode.mtime_ns); 0 = desconhecido
 *   sha256   64 dígitos hexadecimais minúsculos; "-" nas pastas */
typedef struct { char *path; char type; u64 size; i64 mtime; char hash[65]; } mt_entry_t;
typedef struct {
    mt_entry_t *e;
    int n, cap;
    int *idx;              /* índices ordenados por caminho (mt_man_index) */
    i64 when;
    char origem[256];
    u64 bytes;             /* soma dos tamanhos dos arquivos */
} mt_man_t;

static inline void mt_man_init(mt_man_t *m) { memset(m, 0, sizeof *m); }
static inline void mt_man_free(mt_man_t *m) {
    for (int i = 0; i < m->n; i++) MT_FREE(m->e[i].path);
    MT_FREE(m->e);
    MT_FREE(m->idx);
    mt_man_init(m);
}
static inline bool mt_man_add(mt_man_t *m, const char *path, char type, u64 size, i64 mtime, const char *hash) {
    if (m->n == m->cap) {
        int nc = m->cap ? m->cap * 2 : 256;
        mt_entry_t *ne = MT_REALLOC(m->e, sizeof(mt_entry_t) * (usize)nc);
        if (!ne) return false;
        m->e = ne;
        m->cap = nc;
    }
    usize l = strlen(path);
    char *p = MT_ALLOC(l + 1);
    if (!p) return false;
    memcpy(p, path, l + 1);
    mt_entry_t *e = &m->e[m->n++];
    e->path = p;
    e->type = type;
    e->size = type == 'f' ? size : 0;
    e->mtime = mtime;
    if (type == 'f' && hash && strlen(hash) == 64) memcpy(e->hash, hash, 65);
    else e->hash[0] = 0;
    if (type == 'f') m->bytes += size;
    MT_FREE(m->idx);
    m->idx = NULL;
    return true;
}
static inline bool mt_man_write(const mt_man_t *m, mt_buf_t *b) {
    mt_buf_puts(b, MT_MAGIC "\t");
    mt_buf_u64(b, MT_VERSAO);
    mt_buf_putc(b, '\t');
    mt_buf_i64(b, m->when);
    mt_buf_putc(b, '\t');
    mt_buf_esc(b, m->origem);
    mt_buf_putc(b, '\n');
    for (int i = 0; i < m->n; i++) {
        const mt_entry_t *e = &m->e[i];
        mt_buf_esc(b, e->path);
        mt_buf_putc(b, '\t');
        mt_buf_putc(b, e->type);
        mt_buf_putc(b, '\t');
        mt_buf_u64(b, e->size);
        mt_buf_putc(b, '\t');
        mt_buf_i64(b, e->mtime);
        mt_buf_putc(b, '\t');
        mt_buf_puts(b, e->type == 'f' && e->hash[0] ? e->hash : "-");
        mt_buf_putc(b, '\n');
    }
    return !b->err;
}
/* divide em até max campos por tab (modifica) */
static inline int mt_split(char *line, char **f, int max) {
    int n = 0;
    f[n++] = line;
    for (char *p = line; *p && n < max; p++)
        if (*p == '\t') { *p = 0; f[n++] = p + 1; }
    return n;
}
/* text: o arquivo inteiro (modificado no lugar). false = não é um manifesto desta versão. Linhas quebradas são puladas. */
static inline bool mt_man_parse(mt_man_t *m, char *text, usize len) {
    mt_man_init(m);
    char *p = text, *end = text + len;
    bool head = false;
    while (p < end && *p) {
        char *nl = p;
        while (nl < end && *nl && *nl != '\n') nl++;
        char *next = nl < end && *nl ? nl + 1 : nl;
        *nl = 0;
        if (nl > p && nl[-1] == '\r') nl[-1] = 0;
        char *f[6];
        int nf = mt_split(p, f, 6);
        if (!head) {
            u64 ver;
            if (nf < 4 || strcmp(f[0], MT_MAGIC) || !mt_parse_u64(f[1], &ver) || ver != MT_VERSAO || !mt_parse_i64(f[2], &m->when))
                return false;
            mt_unesc(f[3]);
            usize l = strlen(f[3]);
            if (l >= sizeof m->origem) l = sizeof m->origem - 1;
            memcpy(m->origem, f[3], l);
            m->origem[l] = 0;
            head = true;
        } else if (nf == 5 && f[0][0] && (f[1][0] == 'd' || f[1][0] == 'f') && !f[1][1]) {
            u64 size;
            i64 mt;
            bool okh = f[1][0] == 'd' || mt_is_hex64(f[4]);
            if (mt_parse_u64(f[2], &size) && mt_parse_i64(f[3], &mt) && okh) {
                mt_unesc(f[0]);
                if (!mt_man_add(m, f[0], f[1][0], size, mt, f[1][0] == 'f' ? f[4] : NULL)) { mt_man_free(m); return false; }
            }
        }
        p = next;
    }
    return head;
}

/* índice ordenado por caminho (merge sort estável) */
static inline bool mt_man_index(mt_man_t *m) {
    if (m->idx) return true;
    int n = m->n;
    int *a = MT_ALLOC(sizeof(int) * (usize)(n ? n : 1)), *t = MT_ALLOC(sizeof(int) * (usize)(n ? n : 1));
    if (!a || !t) { MT_FREE(a); MT_FREE(t); return false; }
    for (int i = 0; i < n; i++) a[i] = i;
    for (int w = 1; w < n; w *= 2) {
        for (int lo = 0; lo < n; lo += 2 * w) {
            int mid = lo + w < n ? lo + w : n, hi = lo + 2 * w < n ? lo + 2 * w : n, i = lo, j = mid, k = lo;
            while (i < mid && j < hi) t[k++] = strcmp(m->e[a[j]].path, m->e[a[i]].path) < 0 ? a[j++] : a[i++];
            while (i < mid) t[k++] = a[i++];
            while (j < hi) t[k++] = a[j++];
        }
        int *x = a; a = t; t = x;
    }
    MT_FREE(t);
    m->idx = a;
    return true;
}
static inline mt_entry_t *mt_man_find(mt_man_t *m, const char *path) {
    if (!m || !m->n || !mt_man_index(m)) return NULL;
    int lo = 0, hi = m->n - 1;
    while (lo <= hi) {
        int mid = (lo + hi) / 2, c = strcmp(m->e[m->idx[mid]].path, path);
        if (!c) return &m->e[m->idx[mid]];
        if (c < 0) lo = mid + 1; else hi = mid - 1;
    }
    return NULL;
}

/* Um arquivo que não mudou reaproveita o hash do backup anterior sem ser relido: mesmo tipo, mesmo tamanho e mesmo
 * mtime. mtime 0 (desconhecido) nunca é "igual": o arquivo é relido. */
static inline bool mt_reuse(const mt_entry_t *prev, u64 size, i64 mtime) {
    return prev && prev->type == 'f' && prev->hash[0] && prev->size == size && mtime != 0 && prev->mtime == mtime;
}

/* ================================================================== caminhos */
/* rel está excluído se é igual a uma exclusão ou fica dentro dela ("Biblioteca/Caches" tira "Biblioteca/Caches/x") */
static inline bool mt_excluded(const char *rel, const char *const *ex, int n) {
    for (int i = 0; i < n; i++) {
        const char *e = ex[i];
        while (*e == '/') e++;
        usize l = strlen(e);
        while (l && e[l - 1] == '/') l--;
        if (!l) continue;
        if (!strncmp(rel, e, l) && (rel[l] == 0 || rel[l] == '/')) return true;
    }
    return false;
}
/* rel é filho direto da pasta dir ("" = raiz)? */
static inline bool mt_is_child(const char *rel, const char *dir) {
    usize l = strlen(dir);
    if (l) {
        if (strncmp(rel, dir, l) || rel[l] != '/') return false;
        rel += l + 1;
    }
    return *rel && !strchr(rel, '/');
}
/* rel é dir ou fica dentro de dir */
static inline bool mt_under(const char *rel, const char *dir) {
    usize l = strlen(dir);
    if (!l) return true;
    return !strncmp(rel, dir, l) && (rel[l] == 0 || rel[l] == '/');
}
/* "Docs/a.txt" -> "Docs/a (original).txt"; "Docs/.bashrc" -> "Docs/.bashrc (original)". k > 1 numera: "a (original 2).txt".
 * Não cabe em cap: out vazio. */
static inline void mt_both_name_k(const char *rel, int k, char *out, usize cap) {
    const char *base = strrchr(rel, '/');
    base = base ? base + 1 : rel;
    const char *dot = strrchr(base, '.');
    if (!dot || dot == base) dot = rel + strlen(rel);
    usize pre = (usize)(dot - rel);
    char suf[32];
    if (k > 1) snprintf(suf, sizeof suf, " (original %d)", k);
    else snprintf(suf, sizeof suf, " (original)");
    usize sl = strlen(suf);
    if (pre + sl + strlen(dot) + 1 > cap) { if (cap) out[0] = 0; return; }
    memcpy(out, rel, pre);
    memcpy(out + pre, suf, sl);
    strcpy(out + pre + sl, dot);
}
static inline void mt_both_name(const char *rel, char *out, usize cap) { mt_both_name_k(rel, 1, out, cap); }

/* ================================================================== conjunto de hashes (tabela aberta, chave de 32 bytes)
 * Objetos já no disco (deduplicação) e hashes que algum manifesto usa (coleta de lixo). */
typedef struct { u8 (*k)[32]; u8 *used; usize cap, n; } mt_hset_t;

static inline void mt_hset_init(mt_hset_t *s) { memset(s, 0, sizeof *s); }
static inline void mt_hset_free(mt_hset_t *s) { MT_FREE(s->k); MT_FREE(s->used); mt_hset_init(s); }
static inline usize mt_hslot(const u8 *h, usize cap) {
    u64 v = 0;
    for (int i = 0; i < 8; i++) v = v << 8 | h[i];
    return (usize)(v & (cap - 1));
}
static inline bool mt_hset_has(const mt_hset_t *s, const u8 h[32]) {
    if (!s->cap) return false;
    for (usize i = mt_hslot(h, s->cap);; i = (i + 1) & (s->cap - 1)) {
        if (!s->used[i]) return false;
        if (!memcmp(s->k[i], h, 32)) return true;
    }
}
static inline bool mt_hset_add(mt_hset_t *s, const u8 h[32]);
static inline bool mt_hset_grow(mt_hset_t *s) {
    usize nc = s->cap ? s->cap * 2 : 1024;
    mt_hset_t o = *s;
    s->k = MT_ALLOC(32 * nc);
    s->used = MT_ALLOC(nc);
    if (!s->k || !s->used) { MT_FREE(s->k); MT_FREE(s->used); *s = o; return false; }
    memset(s->used, 0, nc);
    s->cap = nc;
    s->n = 0;
    for (usize i = 0; i < o.cap; i++) if (o.used[i]) mt_hset_add(s, o.k[i]);
    MT_FREE(o.k);
    MT_FREE(o.used);
    return true;
}
static inline bool mt_hset_add(mt_hset_t *s, const u8 h[32]) {
    if ((s->n + 1) * 4 > s->cap * 3 && !mt_hset_grow(s)) return false;
    for (usize i = mt_hslot(h, s->cap);; i = (i + 1) & (s->cap - 1)) {
        if (!s->used[i]) { s->used[i] = 1; memcpy(s->k[i], h, 32); s->n++; return true; }
        if (!memcmp(s->k[i], h, 32)) return true;
    }
}
static inline bool mt_hset_add_hex(mt_hset_t *s, const char *hex) { u8 h[32]; return mt_unhex(hex, h) && mt_hset_add(s, h); }
static inline bool mt_hset_has_hex(const mt_hset_t *s, const char *hex) { u8 h[32]; return mt_unhex(hex, h) && mt_hset_has(s, h); }
/* todos os hashes de arquivo de um manifesto entram no conjunto */
static inline bool mt_hset_add_man(mt_hset_t *s, const mt_man_t *m) {
    for (int i = 0; i < m->n; i++)
        if (m->e[i].type == 'f' && m->e[i].hash[0] && !mt_hset_add_hex(s, m->e[i].hash)) return false;
    return true;
}
/* coleta de lixo: um nome na pasta objetos/ sai se é um hash que nenhum manifesto usa, ou uma cópia temporária
 * (".tmp-...") que sobrou de um backup interrompido. Qualquer outro nome fica (não é nosso). */
static inline bool mt_gc_delete(const mt_hset_t *ref, const char *name) {
    if (!strncmp(name, ".tmp-", 5)) return true;
    return mt_is_hex64(name) && !mt_hset_has_hex(ref, name);
}

/* ================================================================== texto */
/* "1,5 GB" (base 1000, como o Finder) */
static inline void mt_fmt_bytes(u64 v, char *out, usize cap) {
    static const char *const un[] = {"bytes", "KB", "MB", "GB", "TB"};
    if (v < 1000) { snprintf(out, cap, "%u %s", (unsigned)v, v == 1 ? "byte" : "bytes"); return; }
    int k = 0;
    u64 d = 1;
    while (k < 4 && v >= d * 1000) { d *= 1000; k++; }
    u64 tenth = (v * 10 + d / 2) / d;   /* uma casa decimal, arredondada */
    if (tenth >= 1000 || tenth % 10 == 0) snprintf(out, cap, "%u %s", (unsigned)((tenth + 5) / 10), un[k]);
    else snprintf(out, cap, "%u,%u %s", (unsigned)(tenth / 10), (unsigned)(tenth % 10), un[k]);
}
