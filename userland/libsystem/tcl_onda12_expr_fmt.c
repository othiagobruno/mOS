/*
 * mOS libSystem — Tcl 8.5 (onda 12): format e scan. Tcl_Format e Tcl_AppendFormatToObj com %n$ do XPG, flags,
 * largura e precisão (também *), modificadores h, l e ll (bignum) e as conversões d u i o x X b c s e E f g G %;
 * o comando scan com %d %i %o %x %u %c %s %e %f %g %[...] %n, supressão com * e %n$. Código original do mOS.
 */
#include "tcl_onda12_expr.h"

/* ------------------------------------------------------------------ format */
static void anexa_pad(Tcl_Obj *r, int c, int n) {
    char b[64];
    memset(b, c, sizeof b);
    while (n > 0) { int k = n > 64 ? 64 : n; Tcl_AppendToObj(r, b, k); n -= k; }
}
/* anexa texto com largura (em caracteres) */
static void anexa_campo(Tcl_Obj *r, const char *s, int nbytes, int nchars, int largura, int esq, int zero, int pos_sinal) {
    int pad = largura > nchars ? largura - nchars : 0;
    if (!pad) { Tcl_AppendToObj(r, s, nbytes); return; }
    if (esq) { Tcl_AppendToObj(r, s, nbytes); anexa_pad(r, ' ', pad); return; }
    if (zero) {
        Tcl_AppendToObj(r, s, pos_sinal);             /* sinal e prefixo antes dos zeros */
        anexa_pad(r, '0', pad);
        Tcl_AppendToObj(r, s + pos_sinal, nbytes - pos_sinal);
        return;
    }
    anexa_pad(r, ' ', pad);
    Tcl_AppendToObj(r, s, nbytes);
}
static int erro_fmt(Tcl_Interp *in, const char *msg) {
    if (in) { Tcl_SetObjResult(in, Tcl_NewStringObj(msg, -1)); Tcl_SetErrorCode(in, "TCL", "FORMAT", (char *)0); }
    return TCL_ERROR;
}
static int pega_int(Tcl_Interp *in, Tcl_Obj *o, int *v) {
    mos_tcl12x_num n;
    if (!mos_tcl12x_obj_num(o, &n) || n.k != MOS_N_INT || n.i > 0x7fffffff || n.i < -0x7fffffff) {
        mos_tcl12x_num_livra(&n);
        mos_tcl12x_erro(in, "expected integer but got \"%s\"", Tcl_GetString(o));
        return TCL_ERROR;
    }
    *v = (int)n.i;
    return TCL_OK;
}

int Tcl_AppendFormatToObj(Tcl_Interp *in, Tcl_Obj *res, const char *fmt, int objc, Tcl_Obj *const objv[]) {
    if (Tcl_IsShared(res)) Tcl_Panic("%s called with shared object", "Tcl_AppendFormatToObj");
    int prox = 0, xpg = 0, modo = 0;               /* modo: 0 indefinido, 1 sequencial, 2 XPG */
    const char *p = fmt;
    int compr_ini;
    Tcl_GetStringFromObj(res, &compr_ini);
    while (*p) {
        const char *q = p;
        while (*q && *q != '%') q++;
        if (q > p) Tcl_AppendToObj(res, p, (int)(q - p));
        if (!*q) break;
        p = q + 1;
        if (*p == '%') { Tcl_AppendToObj(res, "%", 1); p++; continue; }
        /* %n$ */
        int arg;
        const char *r = p;
        int num = 0;
        while (*r >= '0' && *r <= '9') num = num * 10 + (*r++ - '0');
        if (r > p && *r == '$') {
            if (modo == 1) goto mistura;
            modo = 2;
            xpg = num - 1;
            if (xpg < 0 || xpg >= objc) { erro_fmt(in, "\"%n$\" argument index out of range"); goto falha; }
            arg = xpg;
            p = r + 1;
        } else {
            if (modo == 2) goto mistura;
            modo = 1;
            arg = -1;
        }
#define PROX_ARG(dst) do { int _a = arg >= 0 ? arg++ : prox++; if (_a >= objc) { erro_fmt(in, arg >= 0 ? "\"%n$\" argument index out of range" : "not enough arguments for all format specifiers"); goto falha; } dst = objv[_a]; } while (0)
        int esq = 0, mais = 0, espaco = 0, zero = 0, alt = 0;
        for (;; p++) {
            if (*p == '-') esq = 1;
            else if (*p == '+') mais = 1;
            else if (*p == ' ') espaco = 1;
            else if (*p == '0') zero = 1;
            else if (*p == '#') alt = 1;
            else break;
        }
        int largura = 0, prec = -1;
        if (*p == '*') {
            Tcl_Obj *o;
            PROX_ARG(o);
            if (pega_int(in, o, &largura) != TCL_OK) goto falha;
            if (largura < 0) { largura = -largura; esq = 1; }
            p++;
        } else while (*p >= '0' && *p <= '9') { largura = largura * 10 + (*p++ - '0'); if (largura > 100000000) { erro_fmt(in, "max size for a Tcl value exceeded"); goto falha; } }
        if (*p == '.') {
            p++;
            prec = 0;
            if (*p == '*') {
                Tcl_Obj *o;
                PROX_ARG(o);
                if (pega_int(in, o, &prec) != TCL_OK) goto falha;
                if (prec < 0) prec = 0;
                p++;
            } else while (*p >= '0' && *p <= '9') { prec = prec * 10 + (*p++ - '0'); if (prec > 100000000) prec = 100000000; }
        }
        int tam = 0;                                 /* 0 long, 1 short, 2 wide, 3 bignum */
        if (*p == 'h') { tam = 1; p++; }
        else if (*p == 'l') { p++; if (*p == 'l') { tam = 3; p++; } else tam = 2; }
        else if (*p == 'L') { tam = 3; p++; }
        char conv = *p;
        if (!conv) { erro_fmt(in, "format string ended in middle of field specifier"); goto falha; }
        p++;
        Tcl_Obj *o;
        switch (conv) {
        case 's': {
            PROX_ARG(o);
            int nb;
            const char *s = Tcl_GetStringFromObj(o, &nb);
            int nc = Tcl_NumUtfChars(s, nb);
            if (prec >= 0 && prec < nc) { nb = (int)(Tcl_UtfAtIndex(s, prec) - s); nc = prec; }
            anexa_campo(res, s, nb, nc, largura, esq, 0, 0);
            break;
        }
        case 'c': {
            PROX_ARG(o);
            mos_tcl12x_num n;
            if (!mos_tcl12x_obj_num(o, &n) || n.k == MOS_N_DBL) {
                mos_tcl12x_num_livra(&n);
                mos_tcl12x_erro(in, "expected integer but got \"%s\"", Tcl_GetString(o));
                goto falha;
            }
            long v = n.k == MOS_N_INT ? n.i : 0;
            mos_tcl12x_num_livra(&n);
            char b[8];
            int k = Tcl_UniCharToUtf((int)(v & 0xffff), b);
            anexa_campo(res, b, k, 1, largura, esq, 0, 0);
            break;
        }
        case 'd': case 'i': case 'u': case 'o': case 'x': case 'X': case 'b': {
            PROX_ARG(o);
            mos_tcl12x_num n;
            if (!mos_tcl12x_obj_num(o, &n)) { mos_tcl12x_erro(in, "expected integer but got \"%s\"", Tcl_GetString(o)); goto falha; }
            if (n.k == MOS_N_DBL) {      /* o 8.5 recusa double nas conversões inteiras, mesmo 3.0 */
                mos_tcl12x_erro(in, "expected integer but got \"%s\"", Tcl_GetString(o));
                goto falha;
            }
            int base = conv == 'o' ? 8 : conv == 'x' || conv == 'X' ? 16 : conv == 'b' ? 2 : 10;
            mp_int v;
            if (n.k == MOS_N_INT) {
                TclBN_mp_init(&v);
                unsigned long u = n.i < 0 ? 0UL - (unsigned long)n.i : (unsigned long)n.i;
                for (int i = 0; u; i++) { TclBN_mp_grow(&v, i + 1); v.dp[i] = (mp_digit)(u & MP_MASK); u >>= DIGIT_BIT; v.used = i + 1; }
                if (n.i < 0 && v.used) v.sign = MP_NEG;
            } else v = n.b;
            /* tamanho: corta nos bits do tipo (complemento de dois) salvo no ll */
            int neg = v.sign == MP_NEG;
            if (tam != 3) {
                int bits = tam == 1 ? 16 : 64;
                mp_int m;
                TclBN_mp_init(&m);
                if (neg) {
                    /* 2^bits - |v| mod 2^bits */
                    mp_int t;
                    TclBN_mp_init(&t);
                    v.sign = MP_ZPOS;
                    TclBN_mp_mod_2d(&v, bits, &m);
                    TclBN_mp_set(&t, 1);
                    TclBN_mp_mul_2d(&t, bits, &t);
                    if (m.used) TclBN_mp_sub(&t, &m, &m); else TclBN_mp_zero(&m);
                    TclBN_mp_clear(&t);
                } else TclBN_mp_mod_2d(&v, bits, &m);
                TclBN_mp_clear(&v);
                v = m;
                neg = 0;
                if (conv == 'd' || conv == 'i') {
                    /* com sinal: o bit de cima volta a ser o sinal */
                    if (TclBN_mp_count_bits(&v) == bits) {
                        mp_int t;
                        TclBN_mp_init(&t);
                        TclBN_mp_set(&t, 1);
                        TclBN_mp_mul_2d(&t, bits, &t);
                        TclBN_mp_sub(&t, &v, &v);
                        neg = 1;
                        TclBN_mp_clear(&t);
                    }
                }
            } else v.sign = MP_ZPOS;
            int nd;
            TclBN_mp_radix_size(&v, base, &nd);
            char pilha[96], *dig = nd + 4 <= (int)sizeof pilha ? pilha : Tcl_Alloc((unsigned)nd + 4);
            TclBN_mp_toradix_n(&v, dig, base, nd);
            TclBN_mp_clear(&v);
            if (conv != 'X') for (char *c = dig; *c; c++) if (*c >= 'A' && *c <= 'Z') *c += 32;
            int ld = (int)strlen(dig);
            int zero_val = ld == 1 && dig[0] == '0';
            if (prec == 0 && zero_val) ld = 0;
            char pre[4];
            int lp = 0;
            if (neg) pre[lp++] = '-';
            else if ((conv == 'd' || conv == 'i') && mais) pre[lp++] = '+';
            else if ((conv == 'd' || conv == 'i') && espaco) pre[lp++] = ' ';
            if (alt && !zero_val) {
                if (conv == 'o') pre[lp++] = '0';
                else if (conv == 'x') { pre[lp++] = '0'; pre[lp++] = 'x'; }
                else if (conv == 'X') { pre[lp++] = '0'; pre[lp++] = 'X'; }
                else if (conv == 'b') { pre[lp++] = '0'; pre[lp++] = 'b'; }
            }
            int zeros = prec > ld ? prec - ld : 0;
            int tot = lp + zeros + ld;
            char *buf = Tcl_Alloc((unsigned)tot + 1);
            memcpy(buf, pre, (size_t)lp);
            memset(buf + lp, '0', (size_t)zeros);
            memcpy(buf + lp + zeros, dig, (size_t)ld);
            anexa_campo(res, buf, tot, tot, largura, esq, zero && prec < 0, lp);
            Tcl_Free(buf);
            if (dig != pilha) Tcl_Free(dig);
            break;
        }
        case 'e': case 'E': case 'f': case 'g': case 'G': {
            PROX_ARG(o);
            mos_tcl12x_num n;
            if (!mos_tcl12x_obj_num(o, &n)) { mos_tcl12x_erro(in, "expected floating-point number but got \"%s\"", Tcl_GetString(o)); goto falha; }
            double d = n.k == MOS_N_DBL ? n.d : n.k == MOS_N_INT ? (double)n.i : 0;
            if (n.k == MOS_N_BIG) { for (int i = n.b.used - 1; i >= 0; i--) d = d * (double)(1 << DIGIT_BIT) + n.b.dp[i]; if (n.b.sign == MP_NEG) d = -d; }
            mos_tcl12x_num_livra(&n);
            if (d != d || d - d != 0) {
                /* Inf e NaN com o texto do Tcl */
                const char *t = d != d ? "NaN" : d > 0 ? (mais ? "+Inf" : espaco ? " Inf" : "Inf") : "-Inf";
                int k = (int)strlen(t);
                anexa_campo(res, t, k, k, largura, esq, 0, 0);
                break;
            }
            char spec[16];
            int k = 0;
            spec[k++] = '%';
            if (mais) spec[k++] = '+';
            if (espaco) spec[k++] = ' ';
            if (alt) spec[k++] = '#';
            spec[k++] = '.'; spec[k++] = '*';
            spec[k++] = conv; spec[k] = 0;
            int pr = prec < 0 ? 6 : prec;
            int cap = pr + 400;
            char *buf = Tcl_Alloc((unsigned)cap);
            int len = snprintf(buf, (size_t)cap, spec, pr, d);
            if (len >= cap) { Tcl_Free(buf); cap = len + 1; buf = Tcl_Alloc((unsigned)cap); len = snprintf(buf, (size_t)cap, spec, pr, d); }
            int ps = (buf[0] == '-' || buf[0] == '+' || buf[0] == ' ') ? 1 : 0;
            anexa_campo(res, buf, len, len, largura, esq, zero, ps);
            Tcl_Free(buf);
            break;
        }
        default: {
            char m[64];
            if ((unsigned char)conv < 0x80) snprintf(m, sizeof m, "bad field specifier \"%c\"", conv);
            else snprintf(m, sizeof m, "bad field specifier \"%.*s\"", (int)(Tcl_UtfNext(p - 1) - (p - 1)), p - 1);
            erro_fmt(in, m);
            goto falha;
        }
        }
#undef PROX_ARG
    }
    return TCL_OK;
mistura:
    erro_fmt(in, "cannot mix \"%\" and \"%n$\" conversion specifiers");
falha:
    Tcl_SetObjLength(res, compr_ini);
    return TCL_ERROR;
}
Tcl_Obj *Tcl_Format(Tcl_Interp *in, const char *fmt, int objc, Tcl_Obj *const objv[]) {
    Tcl_Obj *r = Tcl_NewObj();
    if (Tcl_AppendFormatToObj(in, r, fmt, objc, objv) != TCL_OK) { Tcl_IncrRefCount(r); Tcl_DecrRefCount(r); return 0; }
    return r;
}
static int cmd_format(ClientData cd, Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc < 2) { Tcl_WrongNumArgs(in, 1, objv, "formatString ?arg arg ...?"); return TCL_ERROR; }
    Tcl_Obj *r = Tcl_Format(in, Tcl_GetString(objv[1]), objc - 2, objv + 2);
    if (!r) return TCL_ERROR;
    Tcl_SetObjResult(in, r);
    return TCL_OK;
}

/* ------------------------------------------------------------------ scan */
typedef struct { int tipo, alvo; Tcl_Obj *v; } campo_t;   /* v: valor convertido (NULL = não atribuído) */

static int sc_branco(int c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == '\v' || c == '\f'; }
static int sc_dig(int c, int base) {
    int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'z' ? c - 'a' + 10 : c >= 'A' && c <= 'Z' ? c - 'A' + 10 : 99;
    return v < base;
}
/* conjunto %[...]: devolve o fim do conjunto no formato (UniChar) ou -1 */
static int sc_conjunto(const Tcl_UniChar *f, int nf, int i, int c, int *neg) {
    int j = i;
    *neg = 0;
    if (j < nf && f[j] == '^') { *neg = 1; j++; }
    int ini = j, achou = 0;
    if (j < nf && f[j] == ']') j++;
    for (; j < nf && f[j] != ']'; j++) {
        if (j + 2 < nf && f[j + 1] == '-' && f[j + 2] != ']') {
            int a = f[j], b = f[j + 2];
            if (a > b) { int t = a; a = b; b = t; }
            if (c >= a && c <= b) achou = 1;
            j += 2;
        } else if (f[j] == c) achou = 1;
    }
    if (ini < nf && f[ini] == ']' && c == ']') achou = 1;
    if (j >= nf) return -1;
    return achou ? j : -(j + 2);                     /* codifica o fim e o resultado */
}
static int cmd_scan(ClientData cd, Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc < 3) { Tcl_WrongNumArgs(in, 1, objv, "string format ?varName varName ...?"); return TCL_ERROR; }
    int ns, nf;
    Tcl_Obj *so = Tcl_DuplicateObj(objv[1]), *fo = Tcl_DuplicateObj(objv[2]);
    Tcl_IncrRefCount(so); Tcl_IncrRefCount(fo);
    const Tcl_UniChar *s = Tcl_GetUnicodeFromObj(so, &ns), *f = Tcl_GetUnicodeFromObj(fo, &nf);
    int nvars = objc - 3;
    /* primeira passada: valida o formato e conta os campos */
    int ncampos = 0, modo = 0, maxalvo = -1, rc = TCL_OK;
    for (int i = 0; i < nf && rc == TCL_OK; i++) {
        if (f[i] != '%') continue;
        i++;
        if (i < nf && f[i] == '%') continue;
        int sup = 0, num = 0, j = i;
        if (i < nf && f[i] == '*') { sup = 1; i++; }
        else {
            while (j < nf && f[j] >= '0' && f[j] <= '9') num = num * 10 + (f[j++] - '0');
            if (j > i && j < nf && f[j] == '$') {
                if (modo == 1) { mos_tcl12x_erro(in, "cannot mix \"%%\" and \"%%n$\" conversion specifiers"); rc = TCL_ERROR; break; }
                modo = 2;
                if (num < 1 || (nvars && num > nvars)) { mos_tcl12x_erro(in, "\"%%n$\" argument index out of range"); rc = TCL_ERROR; break; }
                if (num - 1 > maxalvo) maxalvo = num - 1;
                i = j + 1;
            } else if (modo == 2) { mos_tcl12x_erro(in, "cannot mix \"%%\" and \"%%n$\" conversion specifiers"); rc = TCL_ERROR; break; }
            else modo = 1;
        }
        int larg = 0;
        while (i < nf && f[i] >= '0' && f[i] <= '9') { larg = 1; i++; }
        if (i < nf && (f[i] == 'l' || f[i] == 'L' || f[i] == 'h')) { i++; if (i < nf && f[i] == 'l') i++; }
        if (i >= nf) { mos_tcl12x_erro(in, "unmatched [ in format string"); rc = TCL_ERROR; break; }
        int c = f[i];
        if (c == 'c' && larg) { mos_tcl12x_erro(in, "field width may not be specified in %%c conversion"); rc = TCL_ERROR; break; }
        if (c == '[') {
            int neg, e = sc_conjunto(f, nf, i + 1, -1, &neg);
            if (e == -1) { mos_tcl12x_erro(in, "unmatched [ in format string"); rc = TCL_ERROR; break; }
            i = e < 0 ? -e - 2 : e;
        } else if (!strchr("dioxXucsefgEGn", c) || c > 127) {
            char b[8];
            int k = Tcl_UniCharToUtf(c, b);
            b[k] = 0;
            mos_tcl12x_erro(in, "bad scan conversion character \"%s\"", b);
            rc = TCL_ERROR;
            break;
        }
        if (!sup) ncampos++;
    }
    if (rc == TCL_OK && nvars && modo != 2 && ncampos != nvars) {
        mos_tcl12x_erro(in, "different numbers of variable names and field specifiers");
        rc = TCL_ERROR;
    }
    if (rc == TCL_OK && nvars && modo == 2 && maxalvo + 1 > nvars) {
        mos_tcl12x_erro(in, "\"%%n$\" argument index out of range");
        rc = TCL_ERROR;
    }
    int nalvos = nvars ? nvars : (modo == 2 ? maxalvo + 1 : ncampos);
    Tcl_Obj **val = (Tcl_Obj **)Tcl_Alloc((unsigned)(nalvos + 1) * sizeof(Tcl_Obj *));
    for (int k = 0; k < nalvos; k++) val[k] = 0;
    int pos = 0, convertidos = 0, seq = 0, sem_entrada = 0;
    for (int i = 0; rc == TCL_OK && i < nf; i++) {
        int c = f[i];
        if (sc_branco(c)) { while (pos < ns && sc_branco(s[pos])) pos++; continue; }
        if (c != '%') {
            if (pos >= ns) { sem_entrada = 1; break; }
            if (s[pos] != c) break;
            pos++;
            continue;
        }
        i++;
        if (f[i] == '%') {
            while (pos < ns && sc_branco(s[pos])) pos++;
            if (pos >= ns) { sem_entrada = 1; break; }
            if (s[pos] != '%') break;
            pos++;
            continue;
        }
        int sup = 0, alvo = -1, larg = 0;
        if (f[i] == '*') { sup = 1; i++; }
        else {
            int j = i, num = 0;
            while (j < nf && f[j] >= '0' && f[j] <= '9') num = num * 10 + (f[j++] - '0');
            if (j > i && j < nf && f[j] == '$') { alvo = num - 1; i = j + 1; }
            else alvo = seq++;
        }
        while (i < nf && f[i] >= '0' && f[i] <= '9') larg = larg * 10 + (f[i++] - '0');
        int grande = 0;
        if (f[i] == 'l' || f[i] == 'L' || f[i] == 'h') { if (f[i] == 'L') grande = 1; i++; if (i < nf && f[i] == 'l') { grande = 1; i++; } }
        c = f[i];
        Tcl_Obj *v = 0;
        if (c == 'n') {
            v = Tcl_NewIntObj(pos);
        } else {
            if (c != 'c' && c != '[') while (pos < ns && sc_branco(s[pos])) pos++;
            if (pos >= ns) { sem_entrada = 1; break; }
            int lim = larg ? (pos + larg < ns ? pos + larg : ns) : ns;
            if (c == 'c') { v = Tcl_NewIntObj(s[pos]); pos++; }
            else if (c == 's') {
                int a = pos;
                while (pos < lim && !sc_branco(s[pos])) pos++;
                v = Tcl_NewUnicodeObj(s + a, pos - a);
            } else if (c == '[') {
                int a = pos, neg, fimc = 0;
                while (pos < lim) {
                    int e = sc_conjunto(f, nf, i + 1, s[pos], &neg);
                    int dentro = e >= 0;
                    fimc = e >= 0 ? e : -e - 2;
                    if (dentro == neg) break;
                    pos++;
                }
                if (pos == a) { int e = sc_conjunto(f, nf, i + 1, -1, &neg); i = e < 0 ? -e - 2 : e; break; }
                if (!fimc) { int e = sc_conjunto(f, nf, i + 1, -1, &neg); fimc = e < 0 ? -e - 2 : e; }
                i = fimc;
                v = Tcl_NewUnicodeObj(s + a, pos - a);
            } else if (c == 'e' || c == 'f' || c == 'g' || c == 'E' || c == 'G') {
                int a = pos, j = pos;
                if (j < lim && (s[j] == '+' || s[j] == '-')) j++;
                int d0 = j;
                while (j < lim && s[j] >= '0' && s[j] <= '9') j++;
                if (j < lim && s[j] == '.') { j++; while (j < lim && s[j] >= '0' && s[j] <= '9') j++; }
                int temdig = j > d0 && !(j == d0 + 1 && s[d0] == '.');
                if (temdig && j < lim && (s[j] == 'e' || s[j] == 'E')) {
                    int k = j + 1;
                    if (k < lim && (s[k] == '+' || s[k] == '-')) k++;
                    if (k < lim && s[k] >= '0' && s[k] <= '9') { while (k < lim && s[k] >= '0' && s[k] <= '9') k++; j = k; }
                }
                if (!temdig) {
                    /* Inf, NaN */
                    static const char *const pal[] = {"infinity", "inf", "nan", 0};
                    int ok = 0;
                    for (int w = 0; pal[w] && !ok; w++) {
                        int L = (int)strlen(pal[w]), m = 0;
                        while (m < L && d0 + m < lim && (s[d0 + m] | 32) == pal[w][m]) m++;
                        if (m == L) { j = d0 + L; ok = 1; }
                    }
                    if (!ok) break;
                }
                char b[128];
                int k = 0;
                for (int t = a; t < j && k < 127; t++) b[k++] = (char)s[t];
                b[k] = 0;
                mos_tcl12x_num n;
                if (!mos_tcl12x_le_num(b, k, &n)) break;
                double d = n.k == MOS_N_DBL ? n.d : n.k == MOS_N_INT ? (double)n.i : strtod(b, 0);
                mos_tcl12x_num_livra(&n);
                v = Tcl_NewDoubleObj(d);
                pos = j;
            } else {
                int base = c == 'o' ? 8 : (c == 'x' || c == 'X') ? 16 : 10, a = pos, j = pos, neg = 0;
                if (j < lim && (s[j] == '+' || s[j] == '-')) { neg = s[j] == '-'; j++; }
                if (c == 'i') {
                    base = 10;
                    if (j < lim && s[j] == '0') {
                        base = 8;
                        if (j + 1 < lim && (s[j + 1] == 'x' || s[j + 1] == 'X') && j + 2 < lim && sc_dig(s[j + 2], 16)) { base = 16; j += 2; }
                    }
                } else if (c == 'x' && j + 2 < lim && s[j] == '0' && (s[j + 1] == 'x' || s[j + 1] == 'X') && sc_dig(s[j + 2], 16)) j += 2;
                int d0 = j;
                while (j < lim && sc_dig(s[j], base)) j++;
                if (j == d0) break;
                mp_int m;
                TclBN_mp_init(&m);
                for (int t = d0; t < j; t++) {
                    int dv = s[t] <= '9' ? s[t] - '0' : (s[t] | 32) - 'a' + 10;
                    TclBN_mp_mul_d(&m, (mp_digit)base, &m);
                    TclBN_mp_add_d(&m, (mp_digit)dv, &m);
                }
                if (neg && m.used) m.sign = MP_NEG;
                if (c == 'u' && neg && !grande) {
                    /* sem sinal: o negativo dá a volta em 64 bits */
                    mp_int t;
                    TclBN_mp_init(&t);
                    TclBN_mp_set(&t, 1);
                    TclBN_mp_mul_2d(&t, 64, &t);
                    TclBN_mp_add(&t, &m, &m);
                    TclBN_mp_clear(&t);
                }
                (void)a;
                v = Tcl_NewBignumObj(&m);
                pos = j;
            }
        }
        if (!sup) {
            if (alvo >= 0 && alvo < nalvos) {
                if (val[alvo]) Tcl_DecrRefCount(val[alvo]);
                val[alvo] = v;
                Tcl_IncrRefCount(v);
            } else if (v) { Tcl_IncrRefCount(v); Tcl_DecrRefCount(v); }
            if (c != 'n') convertidos++;
        } else if (v) { Tcl_IncrRefCount(v); Tcl_DecrRefCount(v); }
    }
    if (rc == TCL_OK) {
        if (nvars) {
            for (int k = 0; k < nvars && rc == TCL_OK; k++)
                if (val[k] && !Tcl_ObjSetVar2(in, objv[3 + k], 0, val[k], TCL_LEAVE_ERR_MSG)) rc = TCL_ERROR;
            if (rc == TCL_OK) Tcl_SetObjResult(in, Tcl_NewIntObj(convertidos == 0 && sem_entrada ? -1 : convertidos));
        } else {
            Tcl_Obj *l = Tcl_NewListObj(0, 0);
            if (!(convertidos == 0 && sem_entrada))
                for (int k = 0; k < nalvos; k++) Tcl_ListObjAppendElement(0, l, val[k] ? val[k] : Tcl_NewObj());
            Tcl_SetObjResult(in, convertidos == 0 && sem_entrada ? Tcl_NewIntObj(-1) : l);
            if (convertidos == 0 && sem_entrada) { Tcl_IncrRefCount(l); Tcl_DecrRefCount(l); }
        }
    }
    for (int k = 0; k < nalvos; k++) if (val[k]) Tcl_DecrRefCount(val[k]);
    Tcl_Free((char *)val);
    Tcl_DecrRefCount(so); Tcl_DecrRefCount(fo);
    return rc;
}
void mos_tcl12x_cmds_fmt(Tcl_Interp *interp) {
    Tcl_CreateObjCommand(interp, "format", cmd_format, 0, 0);
    Tcl_CreateObjCommand(interp, "scan", cmd_scan, 0, 0);
}
