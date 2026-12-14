/*
 * mOS libSystem — Tcl 8.5 (onda 12): o comando binary (format e scan) sobre bytearray, com os campos a A b B h H
 * c s S t i I n w W m f r R d q Q x X @ e as contagens (número e *). Código original do mOS.
 */
#include "tcl_onda12_expr.h"

/* ------------------------------------------------------------------ inteiros de qualquer tamanho para bits */
static int inteiro_baixo(Tcl_Interp *in, Tcl_Obj *o, unsigned long *u) {
    mos_tcl12x_num n;
    if (!mos_tcl12x_obj_num(o, &n)) { mos_tcl12x_erro(in, "expected integer but got \"%s\"", Tcl_GetString(o)); return TCL_ERROR; }
    if (n.k == MOS_N_INT) { *u = (unsigned long)n.i; return TCL_OK; }
    if (n.k == MOS_N_DBL) {
        double d = n.d;
        if (d != d || d - d != 0) { mos_tcl12x_erro(in, "expected integer but got \"%s\"", Tcl_GetString(o)); return TCL_ERROR; }
        *u = d < 0 ? (unsigned long)(long)d : (unsigned long)d;
        return TCL_OK;
    }
    /* bignum: os 64 bits de baixo, em complemento de dois */
    unsigned long v = 0;
    for (int i = n.b.used - 1; i >= 0; i--) v = (v << DIGIT_BIT) | n.b.dp[i];
    if (n.b.sign == MP_NEG) v = 0UL - v;
    mos_tcl12x_num_livra(&n);
    *u = v;
    return TCL_OK;
}
static int real_de(Tcl_Interp *in, Tcl_Obj *o, double *d) {
    mos_tcl12x_num n;
    if (!mos_tcl12x_obj_num(o, &n)) { mos_tcl12x_erro(in, "expected floating-point number but got \"%s\"", Tcl_GetString(o)); return TCL_ERROR; }
    if (n.k == MOS_N_DBL) *d = n.d;
    else if (n.k == MOS_N_INT) *d = (double)n.i;
    else { double v = 0; for (int i = n.b.used - 1; i >= 0; i--) v = v * (double)(1 << DIGIT_BIT) + n.b.dp[i]; *d = n.b.sign ? -v : v; mos_tcl12x_num_livra(&n); }
    return TCL_OK;
}
static int tam_tipo(int c) {
    switch (c) {
    case 'c': return 1;
    case 's': case 'S': case 't': return 2;
    case 'i': case 'I': case 'n': case 'f': case 'r': case 'R': return 4;
    case 'w': case 'W': case 'm': case 'd': case 'q': case 'Q': return 8;
    }
    return 0;
}
/* ordem: 0 little, 1 big; os nativos são little-endian no x86_64 e no arm64 */
static int ordem_tipo(int c) { return c == 'S' || c == 'I' || c == 'W' || c == 'R' || c == 'Q'; }
static void poe_num(unsigned char *p, int tipo, Tcl_Obj *o, unsigned long u, double d) {
    (void)o;
    int t = tam_tipo(tipo), be = ordem_tipo(tipo);
    unsigned char b[8];
    if (tipo == 'f' || tipo == 'r' || tipo == 'R') { float f = (float)d; memcpy(b, &f, 4); u = 0; for (int i = 3; i >= 0; i--) u = (u << 8) | b[i]; }
    else if (tipo == 'd' || tipo == 'q' || tipo == 'Q') { memcpy(b, &d, 8); u = 0; for (int i = 7; i >= 0; i--) u = (u << 8) | b[i]; }
    for (int i = 0; i < t; i++) p[be ? t - 1 - i : i] = (unsigned char)(u >> (8 * i));
}
static Tcl_Obj *tira_num(const unsigned char *p, int tipo) {
    int t = tam_tipo(tipo), be = ordem_tipo(tipo);
    unsigned long u = 0;
    for (int i = t - 1; i >= 0; i--) u = (u << 8) | p[be ? t - 1 - i : i];
    if (tipo == 'f' || tipo == 'r' || tipo == 'R') { unsigned v = (unsigned)u; float f; memcpy(&f, &v, 4); return Tcl_NewDoubleObj(f); }
    if (tipo == 'd' || tipo == 'q' || tipo == 'Q') { double d; memcpy(&d, &u, 8); return Tcl_NewDoubleObj(d); }
    long s = t == 1 ? (long)(signed char)u : t == 2 ? (long)(short)u : t == 4 ? (long)(int)u : (long)u;
    return Tcl_NewWideIntObj(s);
}

/* contagem depois do tipo: -1 sem contagem, -2 para "*" */
static int le_contagem(const char **pp) {
    const char *p = *pp;
    if (*p == '*') { *pp = p + 1; return -2; }
    if (*p >= '0' && *p <= '9') {
        long v = 0;
        while (*p >= '0' && *p <= '9') { v = v * 10 + (*p++ - '0'); if (v > 0x7fffffff) v = 0x7fffffff; }
        *pp = p;
        return (int)v;
    }
    return -1;
}
static int erro_campo(Tcl_Interp *in, int c) {
    char b[8];
    int k = Tcl_UniCharToUtf(c, b);
    b[k] = 0;
    mos_tcl12x_erro(in, "bad field specifier \"%s\"", b);
    return TCL_ERROR;
}

static int binary_format(Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    if (objc < 3) { Tcl_WrongNumArgs(in, 2, objv, "formatString ?arg arg ...?"); return TCL_ERROR; }
    const char *f = Tcl_GetString(objv[2]);
    int arg = 3, cap = 64, pos = 0, tam = 0;
    unsigned char *buf = (unsigned char *)Tcl_Alloc((unsigned)cap);
    memset(buf, 0, (size_t)cap);
#define GARANTE(n) do { if ((n) > cap) { int nc = cap; while (nc < (n)) nc *= 2; buf = (unsigned char *)Tcl_Realloc((char *)buf, (unsigned)nc); memset(buf + cap, 0, (size_t)(nc - cap)); cap = nc; } } while (0)
    while (*f) {
        if (*f == ' ' || *f == '\t' || *f == '\n') { f++; continue; }
        int c = (unsigned char)*f++;
        int cnt = le_contagem(&f);
        switch (c) {
        case 'a': case 'A': case 'b': case 'B': case 'h': case 'H': {
            if (arg >= objc) goto faltam;
            Tcl_Obj *o = objv[arg++];
            if (c == 'a' || c == 'A') {
                int n;
                unsigned char *s = Tcl_GetByteArrayFromObj(o, &n);
                int k = cnt == -2 ? n : cnt == -1 ? 1 : cnt;
                GARANTE(pos + k);
                for (int i = 0; i < k; i++) buf[pos + i] = i < n ? s[i] : (c == 'A' ? ' ' : 0);
                pos += k;
            } else {
                int n;
                const char *s = Tcl_GetStringFromObj(o, &n);
                int k = cnt == -2 ? n : cnt == -1 ? 1 : cnt;
                int porbyte = c == 'b' || c == 'B' ? 8 : 2;
                int nb = (k + porbyte - 1) / porbyte;
                GARANTE(pos + nb);
                memset(buf + pos, 0, (size_t)nb);
                for (int i = 0; i < k && i < n; i++) {
                    int ch = s[i], v;
                    if (porbyte == 8) {
                        if (ch != '0' && ch != '1') { mos_tcl12x_erro(in, "binary string contains invalid character \"%c\"", ch); goto falha; }
                        v = ch - '0';
                        int bit = c == 'b' ? i % 8 : 7 - i % 8;
                        buf[pos + i / 8] |= (unsigned char)(v << bit);
                    } else {
                        v = ch >= '0' && ch <= '9' ? ch - '0' : ch >= 'a' && ch <= 'f' ? ch - 'a' + 10 : ch >= 'A' && ch <= 'F' ? ch - 'A' + 10 : -1;
                        if (v < 0) { mos_tcl12x_erro(in, "hexadecimal string contains invalid character \"%c\"", ch); goto falha; }
                        int alto = c == 'H' ? i % 2 == 0 : i % 2 == 1;
                        buf[pos + i / 2] |= (unsigned char)(alto ? v << 4 : v);
                    }
                }
                pos += nb;
            }
            break;
        }
        case 'c': case 's': case 'S': case 't': case 'i': case 'I': case 'n': case 'w': case 'W': case 'm':
        case 'f': case 'r': case 'R': case 'd': case 'q': case 'Q': {
            if (arg >= objc) goto faltam;
            Tcl_Obj *o = objv[arg++];
            int t = tam_tipo(c), real = c == 'f' || c == 'r' || c == 'R' || c == 'd' || c == 'q' || c == 'Q';
            Tcl_Obj **el = &o;
            int n = 1;
            if (cnt != -1) {
                if (Tcl_ListObjGetElements(in, o, &n, &el) != TCL_OK) { mos_tcl12x_erro(in, "unmatched open brace in list"); goto falha; }
                if (cnt >= 0) {
                    if (cnt > n) { mos_tcl12x_erro(in, "number of elements in list does not match count"); goto falha; }
                    n = cnt;
                }
            }
            GARANTE(pos + n * t);
            for (int i = 0; i < n; i++) {
                unsigned long u = 0;
                double d = 0;
                if (real ? real_de(in, el[i], &d) != TCL_OK : inteiro_baixo(in, el[i], &u) != TCL_OK) goto falha;
                poe_num(buf + pos + i * t, c, el[i], u, d);
            }
            pos += n * t;
            break;
        }
        case 'x': {
            int k = cnt == -1 ? 1 : cnt;
            if (cnt == -2) { mos_tcl12x_erro(in, "cannot use \"*\" in format string with \"x\""); goto falha; }
            GARANTE(pos + k);
            memset(buf + pos, 0, (size_t)k);
            pos += k;
            break;
        }
        case 'X': {
            int k = cnt == -1 ? 1 : cnt == -2 ? pos : cnt;
            pos = k > pos ? 0 : pos - k;
            break;
        }
        case '@': {
            if (cnt == -1) { mos_tcl12x_erro(in, "missing count for \"@\" field specifier"); goto falha; }
            int k = cnt == -2 ? tam : cnt;
            GARANTE(k);
            pos = k;
            break;
        }
        default: erro_campo(in, c); goto falha;
        }
        if (pos > tam) tam = pos;
    }
    Tcl_SetObjResult(in, Tcl_NewByteArrayObj(buf, tam));
    Tcl_Free((char *)buf);
    return TCL_OK;
faltam:
    mos_tcl12x_erro(in, "not enough arguments for all format specifiers");
falha:
    Tcl_Free((char *)buf);
    return TCL_ERROR;
#undef GARANTE
}

static int binary_scan(Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    if (objc < 4) { Tcl_WrongNumArgs(in, 2, objv, "value formatString ?varName varName ...?"); return TCL_ERROR; }
    Tcl_Obj *dado = Tcl_DuplicateObj(objv[2]);
    Tcl_IncrRefCount(dado);
    int n;
    unsigned char *s = Tcl_GetByteArrayFromObj(dado, &n);
    const char *f = Tcl_GetString(objv[3]);
    int arg = 4, pos = 0, feitos = 0, rc = TCL_OK;
    while (*f && rc == TCL_OK) {
        if (*f == ' ' || *f == '\t' || *f == '\n') { f++; continue; }
        int c = (unsigned char)*f++;
        int cnt = le_contagem(&f);
        Tcl_Obj *v = 0;
        switch (c) {
        case 'a': case 'A': case 'b': case 'B': case 'h': case 'H': {
            if (arg >= objc) goto faltam;
            if (c == 'a' || c == 'A') {
                int k = cnt == -2 ? n - pos : cnt == -1 ? 1 : cnt;
                if (k > n - pos) goto acabou;
                int e = k;
                if (c == 'A') while (e > 0 && (s[pos + e - 1] == ' ' || s[pos + e - 1] == 0)) e--;
                v = Tcl_NewByteArrayObj(s + pos, e);
                pos += k;
            } else {
                int porbyte = c == 'b' || c == 'B' ? 8 : 2;
                int k = cnt == -2 ? (n - pos) * porbyte : cnt == -1 ? 1 : cnt;
                if ((k + porbyte - 1) / porbyte > n - pos) goto acabou;
                char *t = Tcl_Alloc((unsigned)k + 1);
                for (int i = 0; i < k; i++) {
                    unsigned char b = s[pos + i / porbyte];
                    if (porbyte == 8) t[i] = (char)('0' + ((b >> (c == 'b' ? i % 8 : 7 - i % 8)) & 1));
                    else { int alto = c == 'H' ? i % 2 == 0 : i % 2 == 1; t[i] = "0123456789abcdef"[alto ? b >> 4 : b & 15]; }
                }
                v = Tcl_NewStringObj(t, k);
                Tcl_Free(t);
                pos += (k + porbyte - 1) / porbyte;
            }
            break;
        }
        case 'c': case 's': case 'S': case 't': case 'i': case 'I': case 'n': case 'w': case 'W': case 'm':
        case 'f': case 'r': case 'R': case 'd': case 'q': case 'Q': {
            if (arg >= objc) goto faltam;
            int t = tam_tipo(c);
            if (cnt == -1) {
                if (t > n - pos) goto acabou;
                v = tira_num(s + pos, c);
                pos += t;
            } else {
                int k = cnt == -2 ? (n - pos) / t : cnt;
                if (k * t > n - pos) goto acabou;
                v = Tcl_NewListObj(0, 0);
                for (int i = 0; i < k; i++) Tcl_ListObjAppendElement(0, v, tira_num(s + pos + i * t, c));
                pos += k * t;
            }
            break;
        }
        case 'x': {
            int k = cnt == -1 ? 1 : cnt == -2 ? n - pos : cnt;
            pos = pos + k > n ? n : pos + k;
            continue;
        }
        case 'X': {
            int k = cnt == -1 ? 1 : cnt == -2 ? pos : cnt;
            pos = k > pos ? 0 : pos - k;
            continue;
        }
        case '@': {
            if (cnt == -1) { mos_tcl12x_erro(in, "missing count for \"@\" field specifier"); rc = TCL_ERROR; continue; }
            pos = cnt == -2 || cnt > n ? n : cnt;
            continue;
        }
        default: rc = erro_campo(in, c); continue;
        }
        Tcl_IncrRefCount(v);
        if (!Tcl_ObjSetVar2(in, objv[arg++], 0, v, TCL_LEAVE_ERR_MSG)) rc = TCL_ERROR;
        else feitos++;
        Tcl_DecrRefCount(v);
        continue;
    acabou:
        break;
    faltam:
        mos_tcl12x_erro(in, "not enough arguments for all format specifiers");
        rc = TCL_ERROR;
    }
    Tcl_DecrRefCount(dado);
    if (rc == TCL_OK) Tcl_SetObjResult(in, Tcl_NewIntObj(feitos));
    return rc;
}
static int cmd_binary(ClientData cd, Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    static const char *const subs[] = {"format", "scan", 0};
    if (objc < 2) { Tcl_WrongNumArgs(in, 1, objv, "option ?arg arg ...?"); return TCL_ERROR; }
    int sub;
    if (mos_tcl12x_opcao(in, objv[1], subs, "option", &sub) != TCL_OK) return TCL_ERROR;
    return sub == 0 ? binary_format(in, objc, objv) : binary_scan(in, objc, objv);
}
void mos_tcl12x_cmds_bin(Tcl_Interp *interp) { Tcl_CreateObjCommand(interp, "binary", cmd_binary, 0, 0); }
