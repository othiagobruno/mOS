/*
 * mOS libSystem — Tcl 8.5 (onda 12): o comando string com todos os subcomandos do 8.5, em caracteres Unicode
 * (Tcl_UniChar), com as regras de índice do Tcl (inteiro, end, end-N, N+M). Código original do mOS.
 */
#include "tcl_onda12_expr.h"

static const char *const g_sub_string[] = {
    "bytelength", "compare", "equal", "first", "index", "is", "last", "length", "map", "match", "range", "repeat",
    "replace", "reverse", "tolower", "totitle", "toupper", "trim", "trimleft", "trimright", "wordend", "wordstart", 0
};
enum { S_BYTELENGTH, S_COMPARE, S_EQUAL, S_FIRST, S_INDEX, S_IS, S_LAST, S_LENGTH, S_MAP, S_MATCH, S_RANGE, S_REPEAT,
       S_REPLACE, S_REVERSE, S_TOLOWER, S_TOTITLE, S_TOUPPER, S_TRIM, S_TRIMLEFT, S_TRIMRIGHT, S_WORDEND, S_WORDSTART };

static Tcl_UniChar *uni(Tcl_Obj *o, int *n) { return Tcl_GetUnicodeFromObj(o, n); }
/* cópia própria: dois argumentos podem ser o mesmo objeto */
static Tcl_UniChar *uni_copia(Tcl_Obj *o, int *n) {
    Tcl_UniChar *u = Tcl_GetUnicodeFromObj(o, n);
    Tcl_UniChar *c = (Tcl_UniChar *)Tcl_Alloc((unsigned)(*n + 1) * sizeof(Tcl_UniChar));
    memcpy(c, u, (size_t)(*n + 1) * sizeof(Tcl_UniChar));
    return c;
}
static int cmp_uni(const Tcl_UniChar *a, int na, const Tcl_UniChar *b, int nb, int nocase, int lim) {
    if (lim >= 0) { if (na > lim) na = lim; if (nb > lim) nb = lim; }
    int n = na < nb ? na : nb;
    for (int i = 0; i < n; i++) {
        int x = a[i], y = b[i];
        if (nocase) { x = Tcl_UniCharToLower(x); y = Tcl_UniCharToLower(y); }
        if (x != y) return x < y ? -1 : 1;
    }
    return na < nb ? -1 : na > nb;
}
static int eh_branco_trim(int c, const Tcl_UniChar *chars, int nc) {
    if (!chars) return c == ' ' || c == '\t' || c == '\n' || c == '\r' || c == 0x0b || c == 0x0c || c == 0;
    for (int i = 0; i < nc; i++) if (chars[i] == c) return 1;
    return 0;
}
static int eh_palavra(int c) { return c == '_' || Tcl_UniCharIsAlnum(c); }

/* ------------------------------------------------------------------ string is */
static const char *const g_classes[] = {
    "alnum", "alpha", "ascii", "boolean", "control", "digit", "double", "false", "graph", "integer", "list", "lower",
    "print", "punct", "space", "true", "upper", "wideinteger", "wordchar", "xdigit", 0
};
enum { I_ALNUM, I_ALPHA, I_ASCII, I_BOOLEAN, I_CONTROL, I_DIGIT, I_DOUBLE, I_FALSE, I_GRAPH, I_INTEGER, I_LIST, I_LOWER,
       I_PRINT, I_PUNCT, I_SPACE, I_TRUE, I_UPPER, I_WIDEINTEGER, I_WORDCHAR, I_XDIGIT };
static int classe_char(int cl, int c) {
    switch (cl) {
    case I_ALNUM: return Tcl_UniCharIsAlnum(c);
    case I_ALPHA: return Tcl_UniCharIsAlpha(c);
    case I_ASCII: return c < 0x80;
    case I_CONTROL: return Tcl_UniCharIsControl(c);
    case I_DIGIT: return Tcl_UniCharIsDigit(c);
    case I_GRAPH: return Tcl_UniCharIsGraph(c);
    case I_LOWER: return Tcl_UniCharIsLower(c);
    case I_PRINT: return Tcl_UniCharIsPrint(c);
    case I_PUNCT: return Tcl_UniCharIsPunct(c);
    case I_SPACE: return Tcl_UniCharIsSpace(c);
    case I_UPPER: return Tcl_UniCharIsUpper(c);
    case I_WORDCHAR: return eh_palavra(c);
    case I_XDIGIT: return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F');
    }
    return 0;
}
/* posição até onde o texto é um prefixo válido de número (para o -failindex) */
static int prefixo_num(const char *s, int n) {
    int k = n;
    while (k > 0) {
        mos_tcl12x_num x;
        if (mos_tcl12x_le_num(s, k, &x)) { mos_tcl12x_num_livra(&x); return k; }
        k--;
    }
    return 0;
}
static int string_is(Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    if (objc < 4 || objc > 7) { Tcl_WrongNumArgs(in, 2, objv, "class ?-strict? ?-failindex var? str"); return TCL_ERROR; }
    int cl;
    if (mos_tcl12x_opcao(in, objv[2], g_classes, "class", &cl) != TCL_OK) return TCL_ERROR;
    int estrito = 0;
    Tcl_Obj *varfalha = 0;
    for (int i = 3; i < objc - 1; i++) {
        const char *o = Tcl_GetString(objv[i]);
        if (!strcmp(o, "-strict")) estrito = 1;
        else if (!strcmp(o, "-failindex") && i + 1 < objc - 1) varfalha = objv[++i];
        else {
            static const char *const ops[] = {"-strict", "-failindex", 0};
            int x;
            if (mos_tcl12x_opcao(in, objv[i], ops, "option", &x) != TCL_OK) return TCL_ERROR;
            if (x == 0) estrito = 1; else { Tcl_WrongNumArgs(in, 2, objv, "class ?-strict? ?-failindex var? str"); return TCL_ERROR; }
        }
    }
    Tcl_Obj *o = objv[objc - 1];
    int nb;
    const char *s = Tcl_GetStringFromObj(o, &nb);
    int res = 1, falha = -1;
    if (nb == 0) res = !estrito;
    else switch (cl) {
    case I_BOOLEAN: case I_TRUE: case I_FALSE: {
        int b = 0, ok;
        mos_tcl12x_num n;
        if (mos_tcl12x_le_num(s, nb, &n)) {
            ok = n.k == MOS_N_INT && (n.i == 0 || n.i == 1);   /* número só vale como 0 e 1 */
            if (ok) b = (int)n.i;
            mos_tcl12x_num_livra(&n);
        } else ok = Tcl_GetBoolean(0, s, &b) == TCL_OK;
        res = cl == I_BOOLEAN ? ok : ok && (cl == I_TRUE ? b : !b);
        if (!res) falha = 0;
        break;
    }
    case I_INTEGER: case I_WIDEINTEGER: case I_DOUBLE: {
        mos_tcl12x_num n;
        if (!mos_tcl12x_le_num(s, nb, &n)) { res = 0; falha = Tcl_NumUtfChars(s, prefixo_num(s, nb)); break; }
        if (cl == I_DOUBLE) res = 1;
        else if (n.k == MOS_N_DBL) res = 0;
        else if (cl == I_INTEGER) res = n.k == MOS_N_INT && n.i >= -2147483648L && n.i <= 4294967295L;
        else res = n.k == MOS_N_INT;
        if (!res) falha = 0;
        mos_tcl12x_num_livra(&n);
        break;
    }
    case I_LIST: {
        int k;
        Tcl_Obj **el;
        Tcl_Obj *c = Tcl_DuplicateObj(o);
        Tcl_IncrRefCount(c);
        res = Tcl_ListObjGetElements(0, c, &k, &el) == TCL_OK;
        Tcl_DecrRefCount(c);
        if (!res) falha = 0;
        break;
    }
    default: {
        int n;
        Tcl_UniChar *u = uni(o, &n);
        for (int i = 0; i < n; i++) if (!classe_char(cl, u[i])) { res = 0; falha = i; break; }
    }
    }
    if (!res && varfalha) {
        if (falha < 0) falha = 0;
        if (!Tcl_ObjSetVar2(in, varfalha, 0, Tcl_NewIntObj(falha), TCL_LEAVE_ERR_MSG)) return TCL_ERROR;
    }
    Tcl_SetObjResult(in, Tcl_NewIntObj(res));
    return TCL_OK;
}

/* ------------------------------------------------------------------ string map */
static int string_map(Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    int nocase = 0;
    if (objc == 5 && !strcmp(Tcl_GetString(objv[2]), "-nocase")) nocase = 1;
    else if (objc != 4) { Tcl_WrongNumArgs(in, 2, objv, "?-nocase? charMap string"); return TCL_ERROR; }
    int nm;
    Tcl_Obj **m;
    Tcl_Obj *mapa = Tcl_DuplicateObj(objv[objc - 2]);
    Tcl_IncrRefCount(mapa);
    if (Tcl_ListObjGetElements(in, mapa, &nm, &m) != TCL_OK) { Tcl_DecrRefCount(mapa); mos_tcl12x_erro(in, "unmatched open brace in list"); return TCL_ERROR; }
    if (nm & 1) { Tcl_DecrRefCount(mapa); mos_tcl12x_erro(in, "char map list unbalanced"); return TCL_ERROR; }
    int n;
    Tcl_UniChar *s = uni_copia(objv[objc - 1], &n);
    int np = nm / 2;
    Tcl_UniChar **ch = (Tcl_UniChar **)Tcl_Alloc((unsigned)(np + 1) * sizeof(Tcl_UniChar *));
    int *lc = (int *)Tcl_Alloc((unsigned)(np + 1) * sizeof(int));
    for (int i = 0; i < np; i++) ch[i] = uni_copia(m[2 * i], &lc[i]);
    Tcl_Obj *r = Tcl_NewObj();
    int ini = 0;
    for (int p = 0; p < n;) {
        int achou = -1;
        for (int i = 0; i < np; i++) {
            if (lc[i] == 0 || lc[i] > n - p) continue;
            if (!cmp_uni(s + p, lc[i], ch[i], lc[i], nocase, -1)) { achou = i; break; }
        }
        if (achou < 0) { p++; continue; }
        Tcl_AppendUnicodeToObj(r, s + ini, p - ini);
        Tcl_AppendObjToObj(r, m[2 * achou + 1]);
        p += lc[achou];
        ini = p;
    }
    Tcl_AppendUnicodeToObj(r, s + ini, n - ini);
    for (int i = 0; i < np; i++) Tcl_Free((char *)ch[i]);
    Tcl_Free((char *)ch); Tcl_Free((char *)lc); Tcl_Free((char *)s);
    Tcl_DecrRefCount(mapa);
    Tcl_SetObjResult(in, r);
    return TCL_OK;
}

static int opcoes_cmp(Tcl_Interp *in, int objc, Tcl_Obj *const objv[], int *nocase, int *lim) {
    *nocase = 0; *lim = -1;
    for (int i = 2; i < objc - 2; i++) {
        static const char *const ops[] = {"-nocase", "-length", 0};
        int x;
        if (mos_tcl12x_opcao(in, objv[i], ops, "option", &x) != TCL_OK) return TCL_ERROR;
        if (x == 0) *nocase = 1;
        else {
            if (i + 1 >= objc - 2) { mos_tcl12x_erro(in, "wrong # args: should be \"%s %s ?-nocase? ?-length int? string1 string2\"", Tcl_GetString(objv[0]), Tcl_GetString(objv[1])); return TCL_ERROR; }
            mos_tcl12x_num n;
            if (!mos_tcl12x_obj_num(objv[++i], &n) || n.k != MOS_N_INT) { mos_tcl12x_num_livra(&n); mos_tcl12x_erro(in, "expected integer but got \"%s\"", Tcl_GetString(objv[i])); return TCL_ERROR; }
            *lim = n.i > 0x7fffffff ? 0x7fffffff : (int)n.i;
        }
    }
    return TCL_OK;
}

static int cmd_string(ClientData cd, Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc < 2) { Tcl_WrongNumArgs(in, 1, objv, "subcommand ?argument ...?"); return TCL_ERROR; }
    int sub;
    if (mos_tcl12x_opcao(in, objv[1], g_sub_string, 0, &sub) != TCL_OK) return TCL_ERROR;
    int n;
    switch (sub) {
    case S_BYTELENGTH: case S_LENGTH: {
        if (objc != 3) { Tcl_WrongNumArgs(in, 2, objv, "string"); return TCL_ERROR; }
        int nb;
        if (sub == S_BYTELENGTH) Tcl_GetStringFromObj(objv[2], &nb);
        else nb = Tcl_GetCharLength(objv[2]);
        Tcl_SetObjResult(in, Tcl_NewIntObj(nb));
        return TCL_OK;
    }
    case S_COMPARE: case S_EQUAL: {
        if (objc < 4 || objc > 7) { Tcl_WrongNumArgs(in, 2, objv, "?-nocase? ?-length int? string1 string2"); return TCL_ERROR; }
        int nocase, lim, na, nbb;
        if (opcoes_cmp(in, objc, objv, &nocase, &lim) != TCL_OK) return TCL_ERROR;
        Tcl_UniChar *a = uni_copia(objv[objc - 2], &na), *b = uni_copia(objv[objc - 1], &nbb);
        int c = lim == 0 ? 0 : cmp_uni(a, na, b, nbb, nocase, lim < 0 ? -1 : lim);
        Tcl_Free((char *)a); Tcl_Free((char *)b);
        Tcl_SetObjResult(in, Tcl_NewIntObj(sub == S_EQUAL ? c == 0 : c));
        return TCL_OK;
    }
    case S_FIRST: case S_LAST: {
        if (objc != 4 && objc != 5) { Tcl_WrongNumArgs(in, 2, objv, sub == S_FIRST ? "needleString haystackString ?startIndex?" : "needleString haystackString ?lastIndex?"); return TCL_ERROR; }
        int na, nh;
        Tcl_UniChar *a = uni_copia(objv[2], &na), *h = uni_copia(objv[3], &nh);
        int lim = sub == S_FIRST ? 0 : nh - 1;
        if (objc == 5 && mos_tcl12x_indice(in, objv[4], nh - 1, &lim) != TCL_OK) { Tcl_Free((char *)a); Tcl_Free((char *)h); return TCL_ERROR; }
        int r = -1;
        if (na > 0 && na <= nh) {
            if (sub == S_FIRST) {
                if (lim < 0) lim = 0;
                for (int i = lim; i + na <= nh; i++) if (!memcmp(h + i, a, (size_t)na * sizeof(Tcl_UniChar))) { r = i; break; }
            } else {
                int i = lim - na + 1;                  /* o casamento termina em lastIndex ou antes */
                if (i > nh - na) i = nh - na;
                for (; i >= 0; i--) if (!memcmp(h + i, a, (size_t)na * sizeof(Tcl_UniChar))) { r = i; break; }
            }
        }
        Tcl_Free((char *)a); Tcl_Free((char *)h);
        Tcl_SetObjResult(in, Tcl_NewIntObj(r));
        return TCL_OK;
    }
    case S_INDEX: {
        if (objc != 4) { Tcl_WrongNumArgs(in, 2, objv, "string charIndex"); return TCL_ERROR; }
        Tcl_UniChar *u = uni(objv[2], &n);
        int i;
        if (mos_tcl12x_indice(in, objv[3], n - 1, &i) != TCL_OK) return TCL_ERROR;
        u = uni(objv[2], &n);
        Tcl_SetObjResult(in, i >= 0 && i < n ? Tcl_NewUnicodeObj(u + i, 1) : Tcl_NewObj());
        return TCL_OK;
    }
    case S_IS: return string_is(in, objc, objv);
    case S_MAP: return string_map(in, objc, objv);
    case S_MATCH: {
        int nocase = 0;
        if (objc == 5 && !strcmp(Tcl_GetString(objv[2]), "-nocase")) nocase = 1;
        else if (objc != 4) { Tcl_WrongNumArgs(in, 2, objv, "?-nocase? pattern string"); return TCL_ERROR; }
        Tcl_SetObjResult(in, Tcl_NewIntObj(Tcl_StringCaseMatch(Tcl_GetString(objv[objc - 1]), Tcl_GetString(objv[objc - 2]), nocase) != 0));
        return TCL_OK;
    }
    case S_RANGE: {
        if (objc != 5) { Tcl_WrongNumArgs(in, 2, objv, "string first last"); return TCL_ERROR; }
        n = Tcl_GetCharLength(objv[2]);
        int a, b;
        if (mos_tcl12x_indice(in, objv[3], n - 1, &a) != TCL_OK || mos_tcl12x_indice(in, objv[4], n - 1, &b) != TCL_OK) return TCL_ERROR;
        if (a < 0) a = 0;
        if (b >= n) b = n - 1;
        Tcl_SetObjResult(in, a > b ? Tcl_NewObj() : Tcl_GetRange(objv[2], a, b));
        return TCL_OK;
    }
    case S_REPEAT: {
        if (objc != 4) { Tcl_WrongNumArgs(in, 2, objv, "string count"); return TCL_ERROR; }
        mos_tcl12x_num k;
        if (!mos_tcl12x_obj_num(objv[3], &k) || k.k != MOS_N_INT) { mos_tcl12x_num_livra(&k); mos_tcl12x_erro(in, "expected integer but got \"%s\"", Tcl_GetString(objv[3])); return TCL_ERROR; }
        int nb;
        const char *s = Tcl_GetStringFromObj(objv[2], &nb);
        if (k.i > 0 && (long)nb * k.i > 0x7fffffffL) { mos_tcl12x_erro(in, "result exceeds max size for a Tcl value (%d bytes)", 0x7fffffff); return TCL_ERROR; }
        Tcl_Obj *r = Tcl_NewObj();
        for (long i = 0; i < k.i; i++) Tcl_AppendToObj(r, s, nb);
        Tcl_SetObjResult(in, r);
        return TCL_OK;
    }
    case S_REPLACE: {
        if (objc != 5 && objc != 6) { Tcl_WrongNumArgs(in, 2, objv, "string first last ?string?"); return TCL_ERROR; }
        n = Tcl_GetCharLength(objv[2]);
        int a, b;
        if (mos_tcl12x_indice(in, objv[3], n - 1, &a) != TCL_OK || mos_tcl12x_indice(in, objv[4], n - 1, &b) != TCL_OK) return TCL_ERROR;
        if (b < a || a >= n || b < 0) { Tcl_SetObjResult(in, objv[2]); return TCL_OK; }
        if (a < 0) a = 0;
        if (b >= n) b = n - 1;
        Tcl_UniChar *u = uni_copia(objv[2], &n);
        Tcl_Obj *r = Tcl_NewUnicodeObj(u, a);
        if (objc == 6) Tcl_AppendObjToObj(r, objv[5]);
        Tcl_AppendUnicodeToObj(r, u + b + 1, n - b - 1);
        Tcl_Free((char *)u);
        Tcl_SetObjResult(in, r);
        return TCL_OK;
    }
    case S_REVERSE: {
        if (objc != 3) { Tcl_WrongNumArgs(in, 2, objv, "string"); return TCL_ERROR; }
        Tcl_UniChar *u = uni_copia(objv[2], &n);
        for (int i = 0, j = n - 1; i < j; i++, j--) { Tcl_UniChar t = u[i]; u[i] = u[j]; u[j] = t; }
        Tcl_SetObjResult(in, Tcl_NewUnicodeObj(u, n));
        Tcl_Free((char *)u);
        return TCL_OK;
    }
    case S_TOLOWER: case S_TOUPPER: case S_TOTITLE: {
        if (objc < 3 || objc > 5) { Tcl_WrongNumArgs(in, 2, objv, "string ?first? ?last?"); return TCL_ERROR; }
        Tcl_UniChar *u = uni_copia(objv[2], &n);
        int a = 0, b = n - 1;
        if (objc >= 4) {
            if (mos_tcl12x_indice(in, objv[3], n - 1, &a) != TCL_OK) { Tcl_Free((char *)u); return TCL_ERROR; }
            b = a;
            if (objc == 5 && mos_tcl12x_indice(in, objv[4], n - 1, &b) != TCL_OK) { Tcl_Free((char *)u); return TCL_ERROR; }
        }
        if (a < 0) a = 0;
        if (b >= n) b = n - 1;
        for (int i = a; i <= b; i++) {
            if (sub == S_TOLOWER) u[i] = (Tcl_UniChar)Tcl_UniCharToLower(u[i]);
            else if (sub == S_TOUPPER) u[i] = (Tcl_UniChar)Tcl_UniCharToUpper(u[i]);
            else u[i] = (Tcl_UniChar)(i == a ? Tcl_UniCharToTitle(u[i]) : Tcl_UniCharToLower(u[i]));
        }
        Tcl_SetObjResult(in, Tcl_NewUnicodeObj(u, n));
        Tcl_Free((char *)u);
        return TCL_OK;
    }
    case S_TRIM: case S_TRIMLEFT: case S_TRIMRIGHT: {
        if (objc != 3 && objc != 4) { Tcl_WrongNumArgs(in, 2, objv, "string ?chars?"); return TCL_ERROR; }
        int nc = 0;
        Tcl_UniChar *chars = objc == 4 ? uni_copia(objv[3], &nc) : 0;
        Tcl_UniChar *u = uni_copia(objv[2], &n);
        int a = 0, b = n;
        if (sub != S_TRIMRIGHT) while (a < b && eh_branco_trim(u[a], chars, nc)) a++;
        if (sub != S_TRIMLEFT) while (b > a && eh_branco_trim(u[b - 1], chars, nc)) b--;
        Tcl_SetObjResult(in, a == 0 && b == n ? objv[2] : Tcl_NewUnicodeObj(u + a, b - a));
        Tcl_Free((char *)u);
        if (chars) Tcl_Free((char *)chars);
        return TCL_OK;
    }
    case S_WORDEND: case S_WORDSTART: {
        if (objc != 4) { Tcl_WrongNumArgs(in, 2, objv, "string index"); return TCL_ERROR; }
        Tcl_UniChar *u = uni_copia(objv[2], &n);
        int i;
        if (mos_tcl12x_indice(in, objv[3], n - 1, &i) != TCL_OK) { Tcl_Free((char *)u); return TCL_ERROR; }
        int r;
        if (sub == S_WORDEND) {
            if (i < 0) i = 0;
            if (i >= n) r = n;
            else if (!eh_palavra(u[i])) r = i + 1;
            else { r = i; while (r < n && eh_palavra(u[r])) r++; }
        } else {
            if (i >= n) i = n - 1;
            if (i < 0) r = 0;
            else if (!eh_palavra(u[i])) r = i;
            else { r = i; while (r > 0 && eh_palavra(u[r - 1])) r--; }
        }
        Tcl_Free((char *)u);
        Tcl_SetObjResult(in, Tcl_NewIntObj(r));
        return TCL_OK;
    }
    }
    return TCL_ERROR;
}
void mos_tcl12x_cmds_string(Tcl_Interp *interp) { Tcl_CreateObjCommand(interp, "string", cmd_string, 0, 0); }
