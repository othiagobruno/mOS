/*
 * mOS — teste de host de userland/libsystem/libc_wprintf.c contra a libc do macOS (o oráculo).
 * As funções do mOS entram com prefixo mos_ (tools/wprintf_hosttest.sh). Locale LC_CTYPE en_US.UTF-8, que é o
 * que o mOS faz sempre (UTF-8); LC_NUMERIC fica "C".
 * Compara, para cada caso: valor de retorno, errno (quando -1) e o buffer inteiro (swprintf), ou os bytes escritos
 * (fwprintf num open_memstream). Depois um sorteio de formatos com flags/largura/precisão/tamanho.
 */
#include <errno.h>
#include <locale.h>
#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>
#include <stdint.h>
#include <stddef.h>
#include <sys/types.h>

int mos_vswprintf(wchar_t *, size_t, const wchar_t *, va_list);
int mos_vfwprintf(FILE *, const wchar_t *, va_list);
int mos_swprintf(wchar_t *, size_t, const wchar_t *, ...);

static long total, fails;

static void show(const char *tag, const wchar_t *fmt, int ra, int ea, const wchar_t *a, int rb, int eb, const wchar_t *b) {
    if (fails > 40) return;
    printf("FALHA %s fmt=\"%ls\": mos r=%d errno=%d \"%.80ls\" | macOS r=%d errno=%d \"%.80ls\"\n", tag, fmt, ra, ea, a, rb, eb, b);
}

/* swprintf com buffer de n; confere retorno, errno e conteúdo até o L'\0' */
static void ck_sw(size_t n, const wchar_t *fmt, ...) {
    wchar_t a[4096], b[4096];
    wmemset(a, 0x7777, 4096); wmemset(b, 0x7777, 4096);
    va_list ap, aq;
    va_start(ap, fmt); va_copy(aq, ap);
    errno = 0; int ra = mos_vswprintf(a, n, fmt, ap); int ea = errno;
    errno = 0; int rb = vswprintf(b, n, fmt, aq); int eb = errno;
    va_end(ap); va_end(aq);
    total++;
    int same = ra == rb && (ra >= 0 || ea == eb);
    if (same && n && (ra >= 0 || eb == EOVERFLOW)) {
        /* compara até o terminador do macOS (e o slot dele) */
        for (size_t i = 0; i < n; i++) { if (a[i] != b[i]) { same = 0; break; } if (!b[i]) break; }
    }
    if (!same) { fails++; show("swprintf", fmt, ra, ea, n ? a : L"", rb, eb, n ? b : L""); }
}

/* fwprintf: bytes escritos e retorno */
static void ck_fw(const wchar_t *fmt, ...) {
    char *pa = 0, *pb = 0; size_t la = 0, lb = 0;
    FILE *fa = open_memstream(&pa, &la), *fb = open_memstream(&pb, &lb);
    va_list ap, aq;
    va_start(ap, fmt); va_copy(aq, ap);
    errno = 0; int ra = mos_vfwprintf(fa, fmt, ap); int ea = errno;
    errno = 0; int rb = vfwprintf(fb, fmt, aq); int eb = errno;
    va_end(ap); va_end(aq);
    fclose(fa); fclose(fb);
    total++;
    if (!(ra == rb && (ra >= 0 || ea == eb) && la == lb && memcmp(pa, pb, la) == 0)) {
        fails++;
        if (fails <= 40) printf("FALHA fwprintf fmt=\"%ls\": mos r=%d errno=%d [%.*s] | macOS r=%d errno=%d [%.*s]\n",
                                fmt, ra, ea, (int)la, pa, rb, eb, (int)lb, pb);
    }
    free(pa); free(pb);
}

static unsigned long long rng = 88172645463325252ull;
static unsigned long long rnd(void) { rng ^= rng << 13; rng ^= rng >> 7; rng ^= rng << 17; return rng; }

int main(void) {
    if (!setlocale(LC_CTYPE, "en_US.UTF-8")) { printf("sem en_US.UTF-8\n"); return 1; }

    /* ---- casos fixos ---- */
    ck_sw(64, L"int=%d str=%s hex=%x", 42, "oi", 255);
    ck_sw(64, L"%5.2f|%c|%ld", 3.14159, 'Z', 1000000L);
    ck_sw(64, L"wide=%ls", L"abc");
    ck_sw(4, L"abcdef");
    ck_sw(4, L"abc");
    ck_sw(3, L"abc");
    ck_sw(1, L"");
    ck_sw(1, L"x");
    ck_sw(0, L"x");
    ck_sw(16, L"%d-%d-%d", 1, 22, 333);
    /* largura e precisão contam caracteres, não bytes */
    ck_sw(64, L"[%5ls]", L"ção");
    ck_sw(64, L"[%-6ls]", L"ção");
    ck_sw(64, L"[%.2ls]", L"ção");
    ck_sw(64, L"[%5s]", "ção");
    ck_sw(64, L"[%-7s]", "日本語");
    ck_sw(64, L"[%.2s]", "日本語");
    ck_sw(64, L"[%.0s]", "abc");
    ck_sw(64, L"[%05s]", "ab");
    ck_sw(64, L"[%05ls]", L"ab");
    ck_sw(64, L"[%-05s]", "ab");
    ck_sw(64, L"[%5c]", 'x');
    ck_sw(64, L"[%-5c]", 'x');
    ck_sw(64, L"[%05c]", 'x');
    ck_sw(64, L"[%lc]", (wint_t)0x00e7);
    ck_sw(64, L"[%4lc]", (wint_t)0x1F600);
    ck_sw(64, L"[%C]", (wint_t)0x20AC);
    ck_sw(64, L"[%S]", L"€uro");
    ck_sw(64, L"[%c]", 0xe7);          /* byte sozinho que não é caractere em UTF-8 */
    ck_sw(64, L"[%c]", 0);
    ck_sw(64, L"[%s]", "a\xff" "b");    /* sequência inválida */
    ck_sw(64, L"[%s]", "a\xc3");        /* incompleta */
    ck_sw(64, L"[%.1s]", "a\xc3");      /* a precisão para antes do erro */
    ck_sw(64, L"[%s]", (char *)0);
    ck_sw(64, L"[%.3s]", (char *)0);
    ck_sw(64, L"[%ls]", (wchar_t *)0);
    ck_sw(64, L"[%.2ls]", (wchar_t *)0);
    ck_sw(64, L"[%%]");
    ck_sw(64, L"[%5%]");
    ck_sw(64, L"[%y]");
    ck_sw(64, L"[%5y]");
    ck_sw(64, L"[%-5y]");
    ck_sw(64, L"abc%");
    ck_sw(64, L"[%*d]", 6, 42);
    ck_sw(64, L"[%*d]", -6, 42);
    ck_sw(64, L"[%.*d]", 4, 42);
    ck_sw(64, L"[%.*d]", -4, 42);
    ck_sw(64, L"[%*.*f]", 10, 3, 3.14159);
    ck_sw(64, L"[%*ls]", 5, L"ç");
    ck_sw(64, L"[%.*s]", 1, "ção");
    /* posicionais */
    ck_sw(64, L"%2$s %1$d", 7, "sete");
    ck_sw(64, L"%3$ls|%1$5.1f|%2$lld", 2.5, 99LL, L"três");
    ck_sw(64, L"%1$*2$d|", 42, 8);
    ck_sw(64, L"%1$.*2$f|", 3.14159, 2);
    ck_sw(64, L"%2$c%1$c", 'a', 'b');
    ck_sw(64, L"%1$d %1$d %1$x", 255);
    /* números */
    ck_sw(128, L"%hhd %hhu %hd %hu %ld %lu %lld %llu", 300, 300, 70000, 70000, -5L, 5UL, -9LL, 9ULL);
    ck_sw(128, L"%jd %zu %td %qd %zd", (intmax_t)-1, (size_t)7, (ptrdiff_t)-3, (long long)4, (ssize_t)-8);
    ck_sw(128, L"%D %O %U", 12L, 8L, 13L);
    ck_sw(128, L"%#o %#x %#X %+d % d %05d %-5d|", 8, 255, 255, 3, 3, -42, 7);
    ck_sw(128, L"%e %E %g %G %a %A", 1234.5, 1234.5, 0.0001234, 1e20, 1.0, -0.5);
    ck_sw(128, L"%f %F %.0f %#.0f %10.4f", 1e10, -1e-5, 2.5, 2.5, 3.14159);
    ck_sw(128, L"%f %f %f", 1.0 / 0.0, -1.0 / 0.0, 0.0 / 0.0);
    ck_sw(128, L"%Lf %Le %Lg", (long double)1.5, (long double)2.25, (long double)1e300);
    ck_sw(128, L"%p %p", (void *)0x1234, (void *)0);
    ck_sw(128, L"%'d", 1234567);
    ck_sw(5000, L"%.3000f", 1e300);
    ck_sw(5000, L"%f", 1e300);
    /* %n */
    { wchar_t w1[64], w2[64]; int m1 = -1, m2 = -1; long l1 = -1, l2 = -1; signed char h1 = 0, h2 = 0;
      int r1 = swprintf(w1, 64, L"ção%nab%ln%hhn", &m1, &l1, &h1);
      int r2 = mos_swprintf(w2, 64, L"ção%nab%ln%hhn", &m2, &l2, &h2);
      total++;
      if (!(r1 == r2 && m1 == m2 && l1 == l2 && h1 == h2 && wcscmp(w1, w2) == 0)) { fails++; printf("FALHA %%n\n"); } }
    /* estouro com caractere largo */
    ck_sw(3, L"%ls", L"çãõ");
    ck_sw(4, L"%s", "日本語");
    ck_sw(2, L"%d", 12345);
    /* fwprintf */
    ck_fw(L"x=%d s=%ls hex=%x", 7, L"ab", 255);
    ck_fw(L"[%5ls] [%-4s] %lc", L"ção", "日本", (wint_t)0x1F600);
    ck_fw(L"ok %ls", L"\xd800");        /* substituto: não vira UTF-8 */
    ck_fw(L"[%s]", "a\xff");
    ck_fw(L"%2$s-%1$s", "a", "b");
    ck_fw(L"%.3000f|", 1e300);
    ck_fw(L"");

    long fixos = total;
    /* ---- sorteio ---- */
    static const char *flg = "-+ #0";
    static const wchar_t *wsamp[] = { L"", L"a", L"ção", L"日本語テキスト", L"😀x", L"abcdefghij" };
    static const char *msamp[] = { "", "a", "ção", "日本語テキスト", "😀x", "abcdefghij" };
    for (int it = 0; it < 200000; it++) {
        wchar_t fmt[64]; int k = 0;
        fmt[k++] = '[';
        fmt[k++] = '%';
        int nf = (int)(rnd() % 4);
        for (int i = 0; i < nf; i++) fmt[k++] = flg[rnd() % 5];
        if (rnd() % 2) { int w = (int)(rnd() % 25); if (w) { if (w >= 10) fmt[k++] = '0' + w / 10; fmt[k++] = '0' + w % 10; } }
        if (rnd() % 2) { fmt[k++] = '.'; int pr = (int)(rnd() % 20); if (pr >= 10) fmt[k++] = '0' + pr / 10; fmt[k++] = '0' + pr % 10; }
        int kind = (int)(rnd() % 7);
        static const wchar_t ic[] = L"diouxX", fc[] = L"fFeEgGaA";
        static const wchar_t *il[] = { L"", L"hh", L"h", L"l", L"ll", L"j", L"z", L"t" };
        if (kind == 0 || kind == 1) {
            const wchar_t *L = il[rnd() % 8]; while (*L) fmt[k++] = *L++;
            fmt[k++] = ic[rnd() % 6];
        } else if (kind == 2) {
            if (rnd() % 3 == 0) fmt[k++] = 'L';
            fmt[k++] = fc[rnd() % 8];
        } else if (kind == 3) { fmt[k++] = 'l'; fmt[k++] = 's'; }
        else if (kind == 4) fmt[k++] = 's';
        else if (kind == 5) { if (rnd() % 2) fmt[k++] = 'l'; fmt[k++] = 'c'; }
        else fmt[k++] = 'p';
        fmt[k++] = ']'; fmt[k] = 0;
        wchar_t conv = fmt[k - 2];
        int lenL = k >= 4 && fmt[k - 3] == 'L';
        int lenl = k >= 4 && fmt[k - 3] == 'l';
        long long iv = (long long)rnd();
        if (rnd() % 3 == 0) iv = (long long)(rnd() % 2001) - 1000;
        size_t n = (rnd() % 8 == 0) ? 1 + rnd() % 12 : 512;
        if (conv == 's') { int i = (int)(rnd() % 6); if (lenl) ck_sw(n, fmt, wsamp[i]); else ck_sw(n, fmt, msamp[i]); }
        else if (conv == 'c') { if (lenl) ck_sw(n, fmt, (wint_t)(rnd() % 2 ? 0x41 + rnd() % 26 : 0xa0 + rnd() % 0x2000)); else ck_sw(n, fmt, (int)(0x20 + rnd() % 0x5f)); }
        else if (conv == 'p') ck_sw(n, fmt, (void *)(uintptr_t)iv);
        else if (wcschr(L"fFeEgGaA", conv)) {
            union { unsigned long long u; double d; } u; u.u = rnd();
            double d = rnd() % 3 ? (double)(iv % 100000) / 7.0 : u.d;
            if (lenL) ck_sw(n, fmt, (long double)d); else ck_sw(n, fmt, d);
        } else {
            int is64 = lenl || wcsstr(fmt, L"ll") || wcschr(fmt, 'j') || wcschr(fmt, 'z') || wcschr(fmt, 't');
            if (is64) ck_sw(n, fmt, iv); else ck_sw(n, fmt, (int)iv);
        }
    }
    printf("wprintf_hosttest: %ld/%ld ok (%ld fixos, %ld sorteados)\n", total - fails, total, fixos, total - fixos);
    return fails ? 1 : 0;
}
