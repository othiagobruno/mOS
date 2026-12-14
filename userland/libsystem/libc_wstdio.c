/*
 * mOS libSystem — stdio largo: fputwc, getwc, ungetwc e fputws (frente runtime C). Saíram do vscode_libc.c, onde
 * o getwc aceitava UTF-8 inválido, o ungetwc só devolvia ASCII e o fputwc codificava substituto UTF-16; o fputws (do libc_corpus3.c) escrevia o código cru de um
 * caractere que não codifica e devolvia 1 em vez de 0.
 * fgetwc/getwchar/putwc/putwchar/fgetws (libc_corpus4.c) e os *_l (libc_locale_l.c) passam por estas.
 */
#include "sys.h"

typedef int wchar_t_;
int fputc(int c, void *f);
int fgetc(void *f);
int ungetc(int c, void *f);
#define WS_EILSEQ 92

/* stdio largo como o da libc do macOS (FreeBSD __fgetwc/__fputwc/ungetwc), sobre o mbrtowc/wcrtomb estritos de
 * multibyte.c. Erro de codificação marca o erro do fluxo (ferror) e dá EILSEQ; os bytes de uma sequência inválida
 * voltam para o fluxo, e uma sequência cortada pelo fim do arquivo também é EILSEQ. Teste: tools/wstdio_hosttest.sh */
size_t mbrtowc(wchar_t_ *pwc, const char *s, size_t n, void *ps);
size_t wcrtomb(char *s, wchar_t_ wc, void *ps);
void cx_stdio_seterr(void *f);
int fputwc(wchar_t_ wc, void *f) {
    char b[8];
    size_t k = wcrtomb(b, wc, 0);
    if (k == (size_t)-1) { cx_stdio_seterr(f); return -1; }
    for (size_t i = 0; i < k; i++) if (fputc((unsigned char)b[i], f) < 0) return -1;
    return wc;
}
int getwc(void *f) {
    struct { union { char c[128]; long long a; } u; } st;
    for (int i = 0; i < 128; i++) st.u.c[i] = 0;
    unsigned char got[8]; int n = 0;
    for (;;) {
        int c = fgetc(f);
        if (c < 0) {
            if (n) { cx_stdio_seterr(f); cx_errno = WS_EILSEQ; }
            return -1;
        }
        got[n++] = (unsigned char)c;
        char cb = (char)c;
        wchar_t_ w;
        size_t r = mbrtowc(&w, &cb, 1, &st);
        if (r == (size_t)-2 && n < 4) continue;
        if (r == (size_t)-1 || r == (size_t)-2) {
            /* o macOS não consome a sequência inválida: devolve os bytes ao fluxo */
            while (n) ungetc(got[--n], f);
            cx_stdio_seterr(f);
            cx_errno = WS_EILSEQ;
            return -1;
        }
        return r == 0 ? 0 : w;
    }
}
int ungetwc(int wc, void *f) {
    if (wc == -1) return -1;
    char b[8];
    size_t k = wcrtomb(b, wc, 0);
    if (k == (size_t)-1) { cx_stdio_seterr(f); return -1; }
    for (size_t i = k; i-- > 0; ) if (ungetc((unsigned char)b[i], f) < 0) return -1;
    return wc;
}

/* fputws: converte tudo antes de escrever (como o macOS: um caractere que não codifica dá -1/EILSEQ e nada sai) */
size_t fwrite(const void *p, size_t sz, size_t n, void *f);
void *malloc(size_t n);
void free(void *p);
int fputws(const wchar_t_ *ws, void *f) {
    char sb[512], *b = sb;
    size_t cap = sizeof sb, n = 0;
    for (; *ws; ws++) {
        if (n + 8 > cap) {
            char *nb = malloc(cap * 2);
            if (!nb) { if (b != sb) free(b); return -1; }
            for (size_t i = 0; i < n; i++) nb[i] = b[i];
            if (b != sb) free(b);
            b = nb; cap *= 2;
        }
        size_t k = wcrtomb(b + n, *ws, 0);
        if (k == (size_t)-1) { if (b != sb) free(b); return -1; }   /* errno = EILSEQ do wcrtomb */
        n += k;
    }
    int r = n && fwrite(b, 1, n, f) != n ? -1 : 0;
    if (b != sb) free(b);
    return r;
}
