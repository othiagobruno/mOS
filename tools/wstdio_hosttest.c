/*
 * mOS — teste de host de userland/libsystem/libc_wstdio.c (fputwc, getwc, ungetwc, fputws) contra a libc do macOS.
 * As funções do mOS (prefixo mos_) rodam sobre o fgetc/ungetc/fputc/fwrite do host; o cx_stdio_seterr do teste liga
 * o __SERR (0x40) do FILE do macOS, que é o mesmo bit que o stdio.c do mOS usa. Locale LC_CTYPE en_US.UTF-8.
 * Cada caso roda a mesma sequência de operações nos dois lados, em fluxos fmemopen/open_memstream iguais, e compara
 * retorno, errno, feof/ferror e os bytes escritos.
 */
#include <errno.h>
#include <locale.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

int mos_fputwc(wchar_t, FILE *);
int mos_getwc(FILE *);
int mos_ungetwc(int, FILE *);
int mos_fputws(const wchar_t *, FILE *);
void cx_stdio_seterr(FILE *f) { f->_flags |= 0x40; }

static long total, fails;
#define CK(cond, ...) do { total++; if (!(cond)) { fails++; if (fails < 40) { printf("FALHA: "); printf(__VA_ARGS__); printf("\n"); } } } while (0)

/* lê o fluxo inteiro com getwc/ungetwc num roteiro; ops: 'g' = getwc, 'u' = ungetwc do último lido, 'U' = ungetwc de
 * um caractere fixo (U+1F600), 'v' = ungetwc de substituto (inválido) */
static const char *hexs(const char *d, size_t n) {
    static char b[128]; size_t k = 0;
    for (size_t i = 0; i < n && k + 4 < sizeof b; i++) k += (size_t)snprintf(b + k, sizeof b - k, "%02x", (unsigned char)d[i]);
    b[k] = 0; return b;
}
static void roteiro_le(const char *dados, size_t n, const char *ops) {
    FILE *a = fmemopen((void *)dados, n, "r"), *b = fmemopen((void *)dados, n, "r");
    int la = 0, lb = 0;
    for (int i = 0; ops[i]; i++) {
        int ra, rb, ea, eb;
        errno = 0;
        switch (ops[i]) {
        case 'g': ra = mos_getwc(a); ea = errno; errno = 0; rb = (int)getwc(b); eb = errno; la = ra; lb = rb; break;
        case 'u': ra = mos_ungetwc(la, a); ea = errno; errno = 0; rb = (int)ungetwc((wint_t)lb, b); eb = errno; break;
        case 'U': ra = mos_ungetwc(0x1F600, a); ea = errno; errno = 0; rb = (int)ungetwc(0x1F600, b); eb = errno; break;
        default: ra = mos_ungetwc(0xD800, a); ea = errno; errno = 0; rb = (int)ungetwc(0xD800, b); eb = errno; break;
        }
        CK(ra == rb && (ra != -1 || ea == eb) && !!feof(a) == !!feof(b) && !!ferror(a) == !!ferror(b),
           "le [%s] \"%s\" op %d '%c': mos %x errno %d eof %d err %d | macOS %x errno %d eof %d err %d", hexs(dados, n), ops, i, ops[i],
           ra, ea, !!feof(a), !!ferror(a), rb, eb, !!feof(b), !!ferror(b));
    }
    fclose(a); fclose(b);
}

static void escreve(const wchar_t *ws, int use_fputws) {
    char *pa = 0, *pb = 0; size_t la = 0, lb = 0;
    FILE *a = open_memstream(&pa, &la), *b = open_memstream(&pb, &lb);
    int ra = 0, rb = 0, ea = 0, eb = 0;
    if (use_fputws) { errno = 0; ra = mos_fputws(ws, a); ea = errno; errno = 0; rb = fputws(ws, b); eb = errno; }
    else for (const wchar_t *p = ws; *p; p++) {
        errno = 0; int x = mos_fputwc(*p, a); int xe = errno; errno = 0; int y = (int)fputwc(*p, b); int ye = errno;
        if (x != y || (x == -1 && xe != ye)) { ra = x; rb = y; ea = xe; eb = ye; break; }
    }
    int fa = !!ferror(a), fb = !!ferror(b);
    fclose(a); fclose(b);
    CK(ra == rb && (ra != -1 || ea == eb) && fa == fb && la == lb && memcmp(pa, pb, la) == 0,
       "%s \"%ls\": mos r=%d errno=%d err=%d [%.*s] | macOS r=%d errno=%d err=%d [%.*s]", use_fputws ? "fputws" : "fputwc",
       ws, ra, ea, fa, (int)la, pa, rb, eb, fb, (int)lb, pb);
    free(pa); free(pb);
}

static unsigned long long rng = 0x9E3779B97F4A7C15ull;
static unsigned long long rnd(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return rng; }

int main(void) {
    if (!setlocale(LC_CTYPE, "en_US.UTF-8")) { printf("sem en_US.UTF-8\n"); return 1; }
    roteiro_le("\xc3\xa7z\xff", 4, "gugggg");
    roteiro_le("\xc3", 1, "gg");
    roteiro_le("ab", 2, "gUugggg");
    roteiro_le("a\xe2\x82\xac" "b", 5, "ggugug");
    roteiro_le("\xf0\x9f\x98\x80", 4, "gugg");
    roteiro_le("\xed\xa0\x80x", 4, "gg");             /* substituto codificado: inválido */
    roteiro_le("\xc0\xafx", 3, "gg");                 /* codificação longa demais */
    roteiro_le("\xf4\x90\x80\x80", 4, "g");           /* acima de U+10FFFF */
    roteiro_le("x", 1, "vg");
    roteiro_le("\0a", 2, "ggg");
    roteiro_le("\xe2\x82", 2, "g");
    escreve(L"ação", 0); escreve(L"ação", 1);
    escreve(L"ab\xd800" L"cd", 0); escreve(L"ab\xd800" L"cd", 1);
    escreve(L"\x1F600 €", 0); escreve(L"\x1F600 €", 1);
    escreve(L"", 1);
    { wchar_t big[3000]; for (int i = 0; i < 2999; i++) big[i] = 0x4E00 + i; big[2999] = 0; escreve(big, 1); escreve(big, 0); }
    { wchar_t bad[] = { 'a', 0x110000, 0 }; escreve(bad, 0); escreve(bad, 1); }
    long fixos = total;
    /* sorteio: bytes aleatórios (metade UTF-8 válido) lidos com getwc/ungetwc */
    for (int it = 0; it < 20000; it++) {
        char d[24]; size_t n = 0;
        while (n < 16) {
            unsigned long long r = rnd();
            if (r % 2) {
                unsigned cp = (unsigned)(r >> 8) % 0x110000; if (cp >= 0xD800 && cp <= 0xDFFF) cp = 0x41;
                char t[8]; mbstate_t st; memset(&st, 0, sizeof st);
                size_t k = wcrtomb(t, (wchar_t)cp, &st); if (k == (size_t)-1 || n + k > 16) break;
                memcpy(d + n, t, k); n += k;
            } else d[n++] = (char)(r >> 16);
        }
        char ops[24]; int k = 0;
        for (int i = 0; i < 20; i++) ops[k++] = rnd() % 4 ? 'g' : 'u';
        ops[k] = 0;
        roteiro_le(d, n, ops);
    }
    printf("wstdio_hosttest: %ld/%ld ok (%ld fixos, %ld sorteados)\n", total - fails, total, fixos, total - fixos);
    return fails ? 1 : 0;
}
