/*
 * mOS — teste de host da lógica da Máquina do Tempo (kernel/apps/maquinatempo_motor.h), sem o kernel:
 * nomes de instantâneo, retenção com datas sintéticas, manifesto (gravação, parse e escapes), decisão de reaproveitar
 * o hash, conjunto de hashes e coleta de lixo dos objetos, exclusões e caminhos do navegador de restauração.
 *
 *   cc -O2 -Wall -Wextra -DMOS_HOST_TEST -Ikernel/apps -o build/maquinatempo_host tools/maquinatempo_host.c && build/maquinatempo_host
 */
#include "maquinatempo_motor.h"

static int ok_n, fail_n;
#define CHECK(c) do { if (c) ok_n++; else { fail_n++; printf("FALHA %s:%d: %s\n", __FILE__, __LINE__, #c); } } while (0)

static i64 T0(int y, int m, int d, int h, int mi, int s) { return mt_days(y, m, d) * MT_DIA + h * 3600 + mi * 60 + s; }

static void t_nomes(void) {
    char n[18];
    i64 t = T0(2026, 12, 13, 9, 5, 7), back;
    mt_snap_name(t, n);
    CHECK(!strcmp(n, "2026-12-13-090507"));
    CHECK(mt_snap_parse(n, &back) && back == t);
    mt_snap_name(T0(2000, 2, 29, 23, 59, 59), n);
    CHECK(!strcmp(n, "2000-02-29-235959"));
    CHECK(!mt_snap_parse("2026-13-01-000000", &back));
    CHECK(!mt_snap_parse("2026-12-13-09050", &back));
    CHECK(!mt_snap_parse("2026-12-13-0905077", &back));
    CHECK(!mt_snap_parse("2026-12-13x090507", &back));
    CHECK(!mt_snap_parse(".tmp-2026-12-13-0", &back));
    /* ordem dos nomes = ordem cronológica */
    char a[18], b[18];
    mt_snap_name(T0(2026, 1, 9, 23, 0, 0), a);
    mt_snap_name(T0(2026, 1, 10, 1, 0, 0), b);
    CHECK(strcmp(a, b) < 0);
    CHECK(mt_days(1970, 1, 1) == 0);
}

static int count(const bool *k, int n) { int c = 0; for (int i = 0; i < n; i++) c += k[i]; return c; }

static void t_retencao(void) {
    i64 now = T0(2026, 12, 13, 12, 0, 0);
    /* um backup por hora durante 90 dias */
    enum { H = 90 * 24 };
    static i64 t[H];
    static bool keep[H];
    for (int i = 0; i < H; i++) t[i] = now - (i64)i * 3600 - 60;   /* t[0] é o mais novo, 1 min atrás */
    int kept = mt_retain(t, H, now, keep);
    /* últimas 24 h: idades 60 s .. 23 h 01 min → 24 instantâneos */
    int last24 = 0;
    for (int i = 0; i < H; i++) if (now - t[i] < MT_DIA) { CHECK(keep[i]); last24++; }
    CHECK(last24 == 24);
    /* entre 24 h e 30 dias: no máximo um por dia de calendário */
    int perday[200] = {0};
    i64 d0 = mt_floordiv(now, MT_DIA);
    for (int i = 0; i < H; i++) {
        i64 age = now - t[i];
        if (age >= MT_DIA && age < 30 * MT_DIA && keep[i]) perday[d0 - mt_floordiv(t[i], MT_DIA)]++;
    }
    int days = 0;
    for (int d = 0; d < 200; d++) { CHECK(perday[d] <= 1); days += perday[d]; }
    CHECK(days >= 29 && days <= 31);
    /* o mantido de cada dia é o mais novo daquele dia (faixa diária) */
    for (int i = 1; i < H; i++) {
        i64 age = now - t[i];
        if (age >= MT_DIA && age < 30 * MT_DIA && keep[i]) {
            i64 dd = mt_floordiv(t[i], MT_DIA);
            bool newer_same_day_in_band = false;
            for (int j = 0; j < i; j++) {
                i64 aj = now - t[j];
                if (aj >= MT_DIA && mt_floordiv(t[j], MT_DIA) == dd) newer_same_day_in_band = true;
            }
            CHECK(!newer_same_day_in_band);
        }
    }
    /* antes de 30 dias: no máximo um por semana (segunda a domingo) */
    int perweek[64] = {0};
    i64 w0 = mt_floordiv(d0 + 3, 7);
    for (int i = 0; i < H; i++)
        if (now - t[i] >= 30 * MT_DIA && keep[i]) perweek[w0 - mt_floordiv(mt_floordiv(t[i], MT_DIA) + 3, 7)]++;
    int weeks = 0;
    for (int w = 0; w < 64; w++) { CHECK(perweek[w] <= 1); weeks += perweek[w]; }
    CHECK(weeks >= 8 && weeks <= 10);
    CHECK(kept == count(keep, H));
    CHECK(kept == last24 + days + weeks);
    /* uma semana sintética: 13/12/2026 é domingo; 7/12 (segunda) começa a semana */
    CHECK(mt_floordiv(mt_days(2026, 12, 7) + 3, 7) == mt_floordiv(mt_days(2026, 12, 13) + 3, 7));
    CHECK(mt_floordiv(mt_days(2026, 12, 6) + 3, 7) != mt_floordiv(mt_days(2026, 12, 7) + 3, 7));

    /* o mais novo fica sempre, mesmo velho; e um do futuro também */
    i64 t2[3] = {now - 400 * MT_DIA, now - 401 * MT_DIA, now + 3600};
    bool k2[3];
    mt_retain(t2, 3, now, k2);
    CHECK(k2[2] && k2[0]);
    i64 t3[2] = {now - 400 * MT_DIA, now - 399 * MT_DIA};
    bool k3[2];
    CHECK(mt_retain(t3, 2, now, k3) >= 1 && k3[1]);
    /* ordem de entrada embaralhada dá o mesmo resultado */
    i64 t4[5] = {now - 3 * MT_DIA - 100, now - 60, now - 3 * MT_DIA - 50, now - 2 * MT_DIA, now - 3 * MT_DIA - 10};
    bool k4[5];
    mt_retain(t4, 5, now, k4);
    CHECK(k4[1] && k4[3] && k4[4] && !k4[0] && !k4[2]);
    CHECK(mt_retain(t4, 0, now, k4) == 0);

    /* disco cheio: o mais velho sai, nunca o único/mais novo */
    CHECK(mt_oldest(t4, 5) == 0);
    CHECK(mt_oldest(t4, 1) == -1);
    i64 t5[2] = {now, now};
    CHECK(mt_oldest(t5, 2) == -1 || mt_oldest(t5, 2) >= 0);
}

static const char *H1 = "9f86d081884c7d659a2feaa0c55ad015a3bf4f1b2b0b822cd15d6c15b0f00a08";
static const char *H2 = "60303ae22b998861bce3b28f33eec1be758a213c86c93c076dbe9f558c11c752";

static void t_manifesto(void) {
    mt_man_t m;
    mt_man_init(&m);
    m.when = T0(2026, 12, 13, 10, 0, 0);
    strcpy(m.origem, "/Users/Visitante");
    CHECK(mt_man_add(&m, "Documentos", 'd', 0, 5, NULL));
    CHECK(mt_man_add(&m, "Documentos/nota.txt", 'f', 4, 1765620000000000000LL, H1));
    CHECK(mt_man_add(&m, "Documentos/com\ttab e\nquebra\\barra.txt", 'f', 9, 0, H2));
    CHECK(mt_man_add(&m, "a.txt", 'f', 4, -7, H1));
    CHECK(m.bytes == 17);
    mt_buf_t b = {0};
    CHECK(mt_man_write(&m, &b));
    /* uma linha por item + o cabeçalho; nenhuma quebra dentro de caminho */
    int lines = 0;
    for (usize i = 0; i < b.len; i++) lines += b.p[i] == '\n';
    CHECK(lines == 5);
    CHECK(!strncmp(b.p, "#mosbackup\t1\t", 13));
    CHECK(strstr(b.p, "Documentos\td\t0\t5\t-\n") != NULL);
    CHECK(strstr(b.p, "com\\ttab e\\nquebra\\\\barra.txt\tf\t9\t0\t") != NULL);

    mt_man_t r;
    char *copy = malloc(b.len + 1);
    memcpy(copy, b.p, b.len + 1);
    CHECK(mt_man_parse(&r, copy, b.len));
    CHECK(r.n == 4 && r.when == m.when && !strcmp(r.origem, "/Users/Visitante") && r.bytes == 17);
    mt_entry_t *e = mt_man_find(&r, "Documentos/com\ttab e\nquebra\\barra.txt");
    CHECK(e && e->type == 'f' && e->size == 9 && e->mtime == 0 && !strcmp(e->hash, H2));
    e = mt_man_find(&r, "a.txt");
    CHECK(e && e->mtime == -7);
    e = mt_man_find(&r, "Documentos");
    CHECK(e && e->type == 'd' && !e->hash[0]);
    CHECK(mt_man_find(&r, "nada") == NULL);
    CHECK(mt_man_find(&r, "Documentos/nota.txt") && mt_man_find(&r, "Documentos/nota.txt")->size == 4);
    /* grava de novo e compara byte a byte */
    mt_buf_t b2 = {0};
    mt_man_write(&r, &b2);
    CHECK(b2.len == b.len && !memcmp(b2.p, b.p, b.len));
    mt_buf_free(&b2);
    mt_man_free(&r);
    free(copy);

    /* linhas quebradas são puladas; cabeçalho errado recusa */
    char bad[] = "#mosbackup\t1\t100\t/U\nok.txt\tf\t1\t2\t" "9f86d081884c7d659a2feaa0c55ad015a3bf4f1b2b0b822cd15d6c15b0f00a08\n"
                 "ruim\tf\tx\t2\t-\nsemhash\tf\t1\t2\t-\nx\tq\t0\t0\t-\ncurta\tf\t1\n\r\n";
    CHECK(mt_man_parse(&r, bad, strlen(bad)) && r.n == 1 && !strcmp(r.e[0].path, "ok.txt"));
    mt_man_free(&r);
    char v2[] = "#mosbackup\t2\t100\t/U\n";
    CHECK(!mt_man_parse(&r, v2, strlen(v2)));
    char nomagic[] = "ola\n";
    CHECK(!mt_man_parse(&r, nomagic, strlen(nomagic)));
    /* CRLF */
    char crlf[] = "#mosbackup\t1\t100\t/U\r\nd\td\t0\t0\t-\r\n";
    CHECK(mt_man_parse(&r, crlf, strlen(crlf)) && r.n == 1 && r.e[0].type == 'd');
    mt_man_free(&r);

    /* índice com muitos itens fora de ordem */
    mt_man_t big;
    mt_man_init(&big);
    char p[32];
    for (int i = 0; i < 5000; i++) { snprintf(p, sizeof p, "d%d/f%d", (i * 7919) % 5000, i); mt_man_add(&big, p, 'f', (u64)i, i + 1, H1); }
    int found = 0;
    for (int i = 0; i < 5000; i++) {
        snprintf(p, sizeof p, "d%d/f%d", (i * 7919) % 5000, i);
        mt_entry_t *x = mt_man_find(&big, p);
        found += x && x->size == (u64)i;
    }
    CHECK(found == 5000);
    mt_man_free(&big);
    mt_buf_free(&b);
    mt_man_free(&m);
}

static void t_reuso(void) {
    mt_entry_t e = {.path = "a", .type = 'f', .size = 10, .mtime = 123};
    strcpy(e.hash, H1);
    CHECK(mt_reuse(&e, 10, 123));
    CHECK(!mt_reuse(&e, 11, 123));      /* tamanho mudou */
    CHECK(!mt_reuse(&e, 10, 124));      /* mtime mudou */
    CHECK(!mt_reuse(NULL, 10, 123));    /* arquivo novo */
    e.mtime = 0;
    CHECK(!mt_reuse(&e, 10, 0));        /* mtime desconhecido: relê */
    e.mtime = 123;
    e.hash[0] = 0;
    CHECK(!mt_reuse(&e, 10, 123));      /* sem hash */
    strcpy(e.hash, H1);
    e.type = 'd';
    CHECK(!mt_reuse(&e, 10, 123));      /* era pasta */
}

static void t_hashes_gc(void) {
    u8 h[32];
    char hx[65];
    CHECK(mt_unhex(H1, h));
    mt_hex(h, hx);
    CHECK(!strcmp(hx, H1));
    CHECK(!mt_is_hex64("9F86D081884C7D659A2FEAA0C55AD015A3BF4F1B2B0B822CD15D6C15B0F00A08"));   /* maiúsculas: não é nosso */
    CHECK(!mt_is_hex64("abc"));
    CHECK(!mt_is_hex64("9f86d081884c7d659a2feaa0c55ad015a3bf4f1b2b0b822cd15d6c15b0f00a0800"));

    mt_hset_t s;
    mt_hset_init(&s);
    /* 20000 hashes sintéticos: crescimento e busca */
    int added = 0;
    for (int i = 0; i < 20000; i++) {
        memset(h, 0, 32);
        h[0] = (u8)(i >> 8); h[1] = (u8)i; h[31] = (u8)(i * 3);
        added += mt_hset_add(&s, h);
    }
    CHECK(added == 20000);
    for (int i = 0; i < 20000; i += 997) { memset(h, 0, 32); h[0] = (u8)(i >> 8); h[1] = (u8)i; h[31] = (u8)(i * 3); mt_hset_add(&s, h); }
    CHECK(s.n == 20000);
    int hits = 0;
    for (int i = 0; i < 20000; i++) { memset(h, 0, 32); h[0] = (u8)(i >> 8); h[1] = (u8)i; h[31] = (u8)(i * 3); hits += mt_hset_has(&s, h); }
    CHECK(hits == 20000);
    memset(h, 0xEE, 32);
    CHECK(!mt_hset_has(&s, h));
    mt_hset_free(&s);

    /* coleta de lixo: dois manifestos ficam, um saiu pela retenção */
    mt_man_t a, b, gone;
    mt_man_init(&a); mt_man_init(&b); mt_man_init(&gone);
    mt_man_add(&a, "x", 'f', 1, 1, H1);
    mt_man_add(&b, "x", 'f', 1, 1, H1);
    mt_man_add(&b, "pasta", 'd', 0, 1, NULL);
    const char *H3 = "1111111111111111111111111111111111111111111111111111111111111111";
    mt_man_add(&gone, "y", 'f', 1, 1, H3);
    mt_man_add(&gone, "x", 'f', 1, 1, H1);
    mt_hset_t ref;
    mt_hset_init(&ref);
    CHECK(mt_hset_add_man(&ref, &a) && mt_hset_add_man(&ref, &b));
    CHECK(ref.n == 1);
    CHECK(!mt_gc_delete(&ref, H1));                 /* usado */
    CHECK(mt_gc_delete(&ref, H3));                  /* só o manifesto apagado usava */
    CHECK(mt_gc_delete(&ref, H2));                  /* ninguém usa */
    CHECK(mt_gc_delete(&ref, ".tmp-3"));            /* sobra de backup interrompido */
    CHECK(!mt_gc_delete(&ref, "LEIAME.txt"));       /* não é nosso */
    CHECK(!mt_gc_delete(&ref, ".DS_Store"));
    mt_hset_free(&ref);
    /* conjunto vazio: tudo que é hash sai */
    CHECK(mt_gc_delete(&ref, H1));
    mt_man_free(&a); mt_man_free(&b); mt_man_free(&gone);
}

static void t_caminhos(void) {
    const char *ex[] = {".Lixeira", "Biblioteca/Caches/", "/Filmes"};
    CHECK(mt_excluded(".Lixeira", ex, 3));
    CHECK(mt_excluded(".Lixeira/velho.txt", ex, 3));
    CHECK(!mt_excluded(".LixeiraX", ex, 3));
    CHECK(mt_excluded("Biblioteca/Caches", ex, 3));
    CHECK(mt_excluded("Biblioteca/Caches/a/b", ex, 3));
    CHECK(!mt_excluded("Biblioteca/Cachesx", ex, 3));
    CHECK(!mt_excluded("Biblioteca", ex, 3));
    CHECK(mt_excluded("Filmes/a.mov", ex, 3));
    const char *vazio[] = {"", "/"};
    CHECK(!mt_excluded("a", vazio, 2));

    CHECK(mt_is_child("a.txt", ""));
    CHECK(!mt_is_child("d/a.txt", ""));
    CHECK(mt_is_child("d/a.txt", "d"));
    CHECK(!mt_is_child("d/e/a.txt", "d"));
    CHECK(!mt_is_child("dd/a.txt", "d"));
    CHECK(!mt_is_child("d", "d"));
    CHECK(mt_under("d/e/a", "d") && mt_under("d", "d") && !mt_under("dd", "d") && mt_under("x", ""));

    char o[64];
    mt_both_name("Docs/a.txt", o, sizeof o);
    CHECK(!strcmp(o, "Docs/a (original).txt"));
    mt_both_name("Docs/.bashrc", o, sizeof o);
    CHECK(!strcmp(o, "Docs/.bashrc (original)"));
    mt_both_name("Pasta", o, sizeof o);
    CHECK(!strcmp(o, "Pasta (original)"));
    mt_both_name("v1.2/LEIA", o, sizeof o);
    CHECK(!strcmp(o, "v1.2/LEIA (original)"));
    mt_both_name_k("Docs/a.txt", 3, o, sizeof o);
    CHECK(!strcmp(o, "Docs/a (original 3).txt"));
    mt_both_name_k("Pasta", 2, o, sizeof o);
    CHECK(!strcmp(o, "Pasta (original 2)"));
    mt_both_name("x.tar.gz", o, 8);
    CHECK(o[0] == 0);

    mt_fmt_bytes(0, o, sizeof o); CHECK(!strcmp(o, "0 bytes"));
    mt_fmt_bytes(1, o, sizeof o); CHECK(!strcmp(o, "1 byte"));
    mt_fmt_bytes(999, o, sizeof o); CHECK(!strcmp(o, "999 bytes"));
    mt_fmt_bytes(1500, o, sizeof o); CHECK(!strcmp(o, "1,5 KB"));
    mt_fmt_bytes(2000000, o, sizeof o); CHECK(!strcmp(o, "2 MB"));
    mt_fmt_bytes(1234567890ull, o, sizeof o); CHECK(!strcmp(o, "1,2 GB"));
    mt_fmt_bytes(999999, o, sizeof o); CHECK(!strcmp(o, "1000 KB"));

    u64 u; i64 i;
    CHECK(mt_parse_u64("18446744073709551615", &u) && u == ~(u64)0);
    CHECK(!mt_parse_u64("18446744073709551616", &u));
    CHECK(!mt_parse_u64("", &u) && !mt_parse_u64("1a", &u));
    CHECK(mt_parse_i64("-42", &i) && i == -42);
    char esc[] = "a\\tb\\nc\\\\d\\x";
    mt_unesc(esc);
    CHECK(!strcmp(esc, "a\tb\nc\\dx"));
}

int main(void) {
    t_nomes();
    t_retencao();
    t_manifesto();
    t_reuso();
    t_hashes_gc();
    t_caminhos();
    printf("maquinatempo_host: %d verificações ok, %d falha(s)\n", ok_n, fail_n);
    return fail_n ? 1 : 0;
}
