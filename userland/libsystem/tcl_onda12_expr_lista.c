/*
 * mOS libSystem — Tcl 8.5 (onda 12): os comandos de lista (list llength lindex lrange linsert lreplace lsearch
 * lsort lset lassign lrepeat lreverse concat join split), com as opções do 8.5. Código original do mOS.
 */
#include "tcl_onda12_expr.h"

static int elementos(Tcl_Interp *in, Tcl_Obj *o, int *n, Tcl_Obj ***el) {
    if (Tcl_ListObjGetElements(in, o, n, el) != TCL_OK) {
        mos_tcl12x_erro(in, "unmatched open brace in list");
        return TCL_ERROR;
    }
    return TCL_OK;
}

/* ------------------------------------------------------------------ comparação "dictionary" */
int mos_tcl12x_cmp_dicionario(const char *a, const char *b) {
    int desempate = 0;
    for (;;) {
        if ((*a >= '0' && *a <= '9') && (*b >= '0' && *b <= '9')) {
            /* números pelo valor; com valores iguais, mais zeros à esquerda vem depois */
            int za = 0, zb = 0;
            while (*a == '0' && a[1] >= '0' && a[1] <= '9') { a++; za++; }
            while (*b == '0' && b[1] >= '0' && b[1] <= '9') { b++; zb++; }
            if (!desempate) desempate = za - zb;
            const char *ia = a, *ib = b;
            while (*a >= '0' && *a <= '9') a++;
            while (*b >= '0' && *b <= '9') b++;
            int la = (int)(a - ia), lb = (int)(b - ib);
            if (la != lb) return la < lb ? -1 : 1;
            int c = memcmp(ia, ib, (size_t)la);
            if (c) return c < 0 ? -1 : 1;
            continue;
        }
        if (!*a || !*b) break;
        Tcl_UniChar x, y;
        a += Tcl_UtfToUniChar(a, &x);
        b += Tcl_UtfToUniChar(b, &y);
        int lx = Tcl_UniCharToLower(x), ly = Tcl_UniCharToLower(y);
        if (lx != ly) return lx < ly ? -1 : 1;
        if (!desempate && x != y) desempate = Tcl_UniCharIsUpper(x) ? -1 : 1;
    }
    if (*a || *b) {
        Tcl_UniChar x = 0, y = 0;
        if (*a) Tcl_UtfToUniChar(a, &x);
        if (*b) Tcl_UtfToUniChar(b, &y);
        return Tcl_UniCharToLower(x) < Tcl_UniCharToLower(y) ? -1 : 1;
    }
    return desempate < 0 ? -1 : desempate > 0;
}

/* ------------------------------------------------------------------ comparador comum de lsort e lsearch */
enum { M_ASCII, M_DICT, M_INT, M_REAL, M_CMD };
typedef struct {
    Tcl_Interp *in;
    int modo, nocase, desc;
    Tcl_Obj *cmd;
    int nidx, *idx;           /* -index (vários níveis) */
    int erro;
} ord_t;
static Tcl_Obj *por_indice(ord_t *o, Tcl_Obj *x) {
    for (int k = 0; k < o->nidx; k++) {
        int n;
        Tcl_Obj **el;
        if (elementos(o->in, x, &n, &el) != TCL_OK) { o->erro = 1; return 0; }
        int i = o->idx[k] >= 0 ? o->idx[k] : n + o->idx[k];   /* negativo: a partir do fim (end = -1) */
        if (i < 0 || i >= n) {
            mos_tcl12x_erro(o->in, "element %d missing from sublist \"%s\"", i, Tcl_GetString(x));
            o->erro = 1;
            return 0;
        }
        x = el[i];
    }
    return x;
}
static int cmp_num_obj(ord_t *o, Tcl_Obj *a, Tcl_Obj *b) {
    mos_tcl12x_num x, y;
    if (!mos_tcl12x_obj_num(a, &x) || (o->modo == M_INT && x.k == MOS_N_DBL)) {
        mos_tcl12x_erro(o->in, o->modo == M_INT ? "expected integer but got \"%s\"" : "expected floating-point number but got \"%s\"", Tcl_GetString(a));
        o->erro = 1;
        return 0;
    }
    if (!mos_tcl12x_obj_num(b, &y) || (o->modo == M_INT && y.k == MOS_N_DBL)) {
        mos_tcl12x_num_livra(&x);
        mos_tcl12x_erro(o->in, o->modo == M_INT ? "expected integer but got \"%s\"" : "expected floating-point number but got \"%s\"", Tcl_GetString(b));
        o->erro = 1;
        return 0;
    }
    int r;
    if (o->modo == M_REAL || x.k == MOS_N_DBL || y.k == MOS_N_DBL) {
        double p = x.k == MOS_N_DBL ? x.d : x.k == MOS_N_INT ? (double)x.i : 0, q = y.k == MOS_N_DBL ? y.d : y.k == MOS_N_INT ? (double)y.i : 0;
        Tcl_GetDoubleFromObj(0, a, &p);
        Tcl_GetDoubleFromObj(0, b, &q);
        if (x.k == MOS_N_BIG || y.k == MOS_N_BIG) {
            mp_int m;
            if (x.k == MOS_N_BIG) { p = 0; m = x.b; for (int i = m.used - 1; i >= 0; i--) p = p * (double)(1 << DIGIT_BIT) + m.dp[i]; if (m.sign) p = -p; }
            if (y.k == MOS_N_BIG) { q = 0; m = y.b; for (int i = m.used - 1; i >= 0; i--) q = q * (double)(1 << DIGIT_BIT) + m.dp[i]; if (m.sign) q = -q; }
        }
        r = p < q ? -1 : p > q;
    } else if (x.k == MOS_N_INT && y.k == MOS_N_INT) r = x.i < y.i ? -1 : x.i > y.i;
    else {
        mp_int p, q;
        Tcl_GetBignumFromObj(0, a, &p);
        Tcl_GetBignumFromObj(0, b, &q);
        r = TclBN_mp_cmp(&p, &q);
        TclBN_mp_clear(&p); TclBN_mp_clear(&q);
    }
    mos_tcl12x_num_livra(&x); mos_tcl12x_num_livra(&y);
    return r;
}
static int cmp_texto(const char *a, const char *b, int nocase) {
    if (!nocase) { int r = strcmp(a, b); return r < 0 ? -1 : r > 0; }
    for (;;) {
        if (!*a || !*b) return !*a && !*b ? 0 : !*a ? -1 : 1;
        Tcl_UniChar x, y;
        a += Tcl_UtfToUniChar(a, &x);
        b += Tcl_UtfToUniChar(b, &y);
        int lx = Tcl_UniCharToLower(x), ly = Tcl_UniCharToLower(y);
        if (lx != ly) return lx < ly ? -1 : 1;
    }
}
static int compara(ord_t *o, Tcl_Obj *a, Tcl_Obj *b) {
    if (o->erro) return 0;
    if (o->nidx) { a = por_indice(o, a); if (!a) return 0; b = por_indice(o, b); if (!b) return 0; }
    int r = 0;
    switch (o->modo) {
    case M_ASCII: r = cmp_texto(Tcl_GetString(a), Tcl_GetString(b), o->nocase); break;
    case M_DICT: r = mos_tcl12x_cmp_dicionario(Tcl_GetString(a), Tcl_GetString(b)); break;
    case M_INT: case M_REAL: r = cmp_num_obj(o, a, b); break;
    case M_CMD: {
        Tcl_Obj *c = Tcl_DuplicateObj(o->cmd);
        Tcl_IncrRefCount(c);
        Tcl_ListObjAppendElement(0, c, a);
        Tcl_ListObjAppendElement(0, c, b);
        if (Tcl_EvalObjEx(o->in, c, 0) != TCL_OK) { o->erro = 1; Tcl_DecrRefCount(c); return 0; }
        Tcl_DecrRefCount(c);
        mos_tcl12x_num n;
        if (!mos_tcl12x_obj_num(Tcl_GetObjResult(o->in), &n) || n.k != MOS_N_INT) {
            mos_tcl12x_num_livra(&n);
            Tcl_ResetResult(o->in);
            mos_tcl12x_erro(o->in, "-compare command returned non-integer result");
            o->erro = 1;
            return 0;
        }
        r = n.i < 0 ? -1 : n.i > 0;
        break;
    }
    }
    return o->desc ? -r : r;
}
static void ordena(ord_t *o, Tcl_Obj **v, int *ix, int n, Tcl_Obj **tv, int *ti) {
    if (n < 2 || o->erro) return;
    int m = n / 2;
    ordena(o, v, ix, m, tv, ti);
    ordena(o, v + m, ix + m, n - m, tv, ti);
    int i = 0, j = m, k = 0;
    while (i < m && j < n) {
        if (compara(o, v[j], v[i]) < 0) { tv[k] = v[j]; ti[k++] = ix[j++]; }
        else { tv[k] = v[i]; ti[k++] = ix[i++]; }
    }
    while (i < m) { tv[k] = v[i]; ti[k++] = ix[i++]; }
    while (j < n) { tv[k] = v[j]; ti[k++] = ix[j++]; }
    memcpy(v, tv, (size_t)n * sizeof(Tcl_Obj *));
    memcpy(ix, ti, (size_t)n * sizeof(int));
}
/* lista de índices de -index: "end-N" vira -1-N */
static int le_indices(Tcl_Interp *in, Tcl_Obj *o, int **idx, int *n) {
    int k;
    Tcl_Obj **el;
    if (elementos(in, o, &k, &el) != TCL_OK) return TCL_ERROR;
    *idx = (int *)Tcl_Alloc((unsigned)(k + 1) * sizeof(int));
    for (int i = 0; i < k; i++) {
        const char *s = Tcl_GetString(el[i]);
        int v;
        if (!strncmp(s, "end", 3)) {
            if (mos_tcl12x_indice(in, el[i], -1, &v) != TCL_OK) { Tcl_Free((char *)*idx); return TCL_ERROR; }
            (*idx)[i] = v;                            /* end = -1, end-1 = -2 ... */
        } else {
            if (mos_tcl12x_indice(in, el[i], 0, &v) != TCL_OK) { Tcl_Free((char *)*idx); return TCL_ERROR; }
            if (v < 0) { mos_tcl12x_erro(in, "index \"%s\" cannot select an element from any list", s); Tcl_Free((char *)*idx); return TCL_ERROR; }
            (*idx)[i] = v;
        }
    }
    *n = k;
    return TCL_OK;
}

/* ------------------------------------------------------------------ lsort */
static const char *const g_op_lsort[] = {
    "-ascii", "-command", "-decreasing", "-dictionary", "-increasing", "-index", "-indices", "-integer", "-nocase",
    "-real", "-unique", 0
};
static int cmd_lsort(ClientData cd, Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc < 2) { Tcl_WrongNumArgs(in, 1, objv, "?options? list"); return TCL_ERROR; }
    ord_t o;
    memset(&o, 0, sizeof o);
    o.in = in;
    int unico = 0, indices = 0, rc = TCL_OK;
    for (int i = 1; i < objc - 1; i++) {
        int op;
        if (mos_tcl12x_opcao(in, objv[i], g_op_lsort, "option", &op) != TCL_OK) { rc = TCL_ERROR; goto fim; }
        switch (op) {
        case 0: o.modo = M_ASCII; break;
        case 1:
            if (i + 1 >= objc - 1) { mos_tcl12x_erro(in, "\"-command\" option must be followed by comparison command"); rc = TCL_ERROR; goto fim; }
            o.modo = M_CMD; o.cmd = objv[++i];
            break;
        case 2: o.desc = 1; break;
        case 3: o.modo = M_DICT; break;
        case 4: o.desc = 0; break;
        case 5:
            if (i + 1 >= objc - 1) { mos_tcl12x_erro(in, "\"-index\" option must be followed by list index"); rc = TCL_ERROR; goto fim; }
            if (o.idx) Tcl_Free((char *)o.idx);
            o.idx = 0;
            if (le_indices(in, objv[++i], &o.idx, &o.nidx) != TCL_OK) { rc = TCL_ERROR; goto fim; }
            break;
        case 6: indices = 1; break;
        case 7: o.modo = M_INT; break;
        case 8: o.nocase = 1; break;
        case 9: o.modo = M_REAL; break;
        case 10: unico = 1; break;
        }
    }
    {
        Tcl_Obj *l = objv[objc - 1];
        Tcl_IncrRefCount(l);
        int n;
        Tcl_Obj **el;
        if (elementos(in, l, &n, &el) != TCL_OK) { Tcl_DecrRefCount(l); rc = TCL_ERROR; goto fim; }
        Tcl_Obj **v = (Tcl_Obj **)Tcl_Alloc((unsigned)(2 * n + 1) * sizeof(Tcl_Obj *));
        int *ix = (int *)Tcl_Alloc((unsigned)(2 * n + 1) * sizeof(int));
        for (int i = 0; i < n; i++) { v[i] = el[i]; Tcl_IncrRefCount(v[i]); ix[i] = i; }
        if (o.cmd) Tcl_IncrRefCount(o.cmd);
        ordena(&o, v, ix, n, v + n, ix + n);
        if (o.cmd) Tcl_DecrRefCount(o.cmd);
        if (o.erro) rc = TCL_ERROR;
        else {
            Tcl_Obj *r = Tcl_NewListObj(0, 0);
            for (int i = 0; i < n; i++) {
                /* -unique: dos iguais fica o último */
                if (unico && i + 1 < n && compara(&o, v[i], v[i + 1]) == 0) continue;
                Tcl_ListObjAppendElement(0, r, indices ? Tcl_NewIntObj(ix[i]) : v[i]);
            }
            if (o.erro) { Tcl_IncrRefCount(r); Tcl_DecrRefCount(r); rc = TCL_ERROR; }
            else Tcl_SetObjResult(in, r);
        }
        for (int i = 0; i < n; i++) Tcl_DecrRefCount(v[i]);
        Tcl_Free((char *)v); Tcl_Free((char *)ix);
        Tcl_DecrRefCount(l);
    }
fim:
    if (o.idx) Tcl_Free((char *)o.idx);
    return rc;
}

/* ------------------------------------------------------------------ lsearch */
static const char *const g_op_lsearch[] = {
    "-all", "-ascii", "-decreasing", "-dictionary", "-exact", "-glob", "-increasing", "-index", "-inline", "-integer",
    "-nocase", "-not", "-real", "-regexp", "-sorted", "-start", "-subindices", 0
};
static int cmd_lsearch(ClientData cd, Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc < 3) { Tcl_WrongNumArgs(in, 1, objv, "?options? list pattern"); return TCL_ERROR; }
    ord_t o;
    memset(&o, 0, sizeof o);
    o.in = in;
    int todos = 0, inl = 0, nao = 0, sorted = 0, subidx = 0, rc = TCL_OK, modo_casa = 1;   /* 0 exact, 1 glob, 2 regexp */
    Tcl_Obj *start = 0;
    int tipo_dado = 0;
    for (int i = 1; i < objc - 2; i++) {
        int op;
        if (mos_tcl12x_opcao(in, objv[i], g_op_lsearch, "option", &op) != TCL_OK) { rc = TCL_ERROR; goto fim; }
        switch (op) {
        case 0: todos = 1; break;
        case 1: o.modo = M_ASCII; tipo_dado = 1; break;
        case 2: o.desc = 1; break;
        case 3: o.modo = M_DICT; tipo_dado = 1; break;
        case 4: modo_casa = 0; break;
        case 5: modo_casa = 1; break;
        case 6: o.desc = 0; break;
        case 7:
            if (i + 1 >= objc - 2) { mos_tcl12x_erro(in, "\"-index\" option must be followed by list index"); rc = TCL_ERROR; goto fim; }
            if (o.idx) Tcl_Free((char *)o.idx);
            o.idx = 0;
            if (le_indices(in, objv[++i], &o.idx, &o.nidx) != TCL_OK) { rc = TCL_ERROR; goto fim; }
            break;
        case 8: inl = 1; break;
        case 9: o.modo = M_INT; tipo_dado = 1; break;
        case 10: o.nocase = 1; break;
        case 11: nao = 1; break;
        case 12: o.modo = M_REAL; tipo_dado = 1; break;
        case 13: modo_casa = 2; break;
        case 14: sorted = 1; break;
        case 15:
            if (i + 1 >= objc - 2) { mos_tcl12x_erro(in, "missing starting index"); rc = TCL_ERROR; goto fim; }
            start = objv[++i];
            break;
        case 16: subidx = 1; break;
        }
    }
    if (subidx && !o.nidx) { mos_tcl12x_erro(in, "-subindices cannot be used without -index option"); rc = TCL_ERROR; goto fim; }
    (void)tipo_dado;
    {
        Tcl_Obj *l = objv[objc - 2], *pat = objv[objc - 1];
        Tcl_IncrRefCount(l); Tcl_IncrRefCount(pat);
        int n;
        Tcl_Obj **el;
        if (elementos(in, l, &n, &el) != TCL_OK) { Tcl_DecrRefCount(l); Tcl_DecrRefCount(pat); rc = TCL_ERROR; goto fim; }
        int ini = 0;
        if (start) {
            if (mos_tcl12x_indice(in, start, n - 1, &ini) != TCL_OK) { Tcl_DecrRefCount(l); Tcl_DecrRefCount(pat); rc = TCL_ERROR; goto fim; }
            if (ini < 0) ini = 0;
        }
        Tcl_RegExp re = 0;
        if (modo_casa == 2 && !sorted) {
            re = Tcl_GetRegExpFromObj(in, pat, TCL_REG_ADVANCED | (o.nocase ? TCL_REG_NOCASE : 0));
            if (!re) { Tcl_DecrRefCount(l); Tcl_DecrRefCount(pat); rc = TCL_ERROR; goto fim; }
        }
        Tcl_Obj *r = todos ? Tcl_NewListObj(0, 0) : 0;
        int achado = -1;
        if (sorted && !nao && modo_casa != 2) {
            /* busca binária pela ordem do -ascii/-integer/... ; entre iguais, o primeiro */
            int a = ini, b = n - 1;
            ord_t o2 = o;
            o2.nidx = 0;
            while (a <= b && !o.erro) {
                int m = (a + b) / 2;
                Tcl_Obj *x = o.nidx ? por_indice(&o, el[m]) : el[m];
                if (!x) break;
                int c = compara(&o2, x, pat);
                if (o2.erro) { o.erro = 1; break; }
                if (c == 0) { achado = m; b = m - 1; }
                else if (c < 0) a = m + 1;
                else b = m - 1;
            }
            if (achado >= 0 && todos) {
                for (int i = achado; i < n; i++) {
                    Tcl_Obj *x = o.nidx ? por_indice(&o, el[i]) : el[i];
                    if (!x || compara(&o2, x, pat) != 0) break;
                    Tcl_ListObjAppendElement(0, r, inl ? el[i] : Tcl_NewIntObj(i));
                }
            }
            if (o2.erro) o.erro = 1;
        } else {
            for (int i = ini; i < n && !o.erro; i++) {
                Tcl_Obj *x = o.nidx ? por_indice(&o, el[i]) : el[i];
                if (!x) break;
                int casa;
                if (modo_casa == 2) {
                    casa = Tcl_RegExpExecObj(in, re, x, 0, 0, 0);
                    if (casa < 0) { o.erro = 1; break; }
                    re = Tcl_GetRegExpFromObj(in, pat, TCL_REG_ADVANCED | (o.nocase ? TCL_REG_NOCASE : 0));
                } else if (modo_casa == 1 && o.modo == M_ASCII) casa = Tcl_StringCaseMatch(Tcl_GetString(x), Tcl_GetString(pat), o.nocase);
                else {
                    ord_t o2 = o;
                    o2.nidx = 0; o2.desc = 0;
                    if (o.modo == M_INT || o.modo == M_REAL) casa = compara(&o2, x, pat) == 0;
                    else casa = cmp_texto(Tcl_GetString(x), Tcl_GetString(pat), o.nocase) == 0;
                    if (o2.erro) { o.erro = 1; break; }
                }
                if (casa == nao) continue;
                if (!todos) { achado = i; break; }
                Tcl_ListObjAppendElement(0, r, inl ? (subidx ? x : el[i]) : Tcl_NewIntObj(i));
            }
        }
        if (o.erro) { rc = TCL_ERROR; if (r) { Tcl_IncrRefCount(r); Tcl_DecrRefCount(r); } }
        else if (todos) Tcl_SetObjResult(in, r);
        else if (inl) {
            Tcl_Obj *x = achado < 0 ? Tcl_NewObj() : subidx ? por_indice(&o, el[achado]) : el[achado];
            Tcl_SetObjResult(in, x ? x : Tcl_NewObj());
        } else Tcl_SetObjResult(in, Tcl_NewIntObj(achado));
        Tcl_DecrRefCount(l); Tcl_DecrRefCount(pat);
    }
fim:
    if (o.idx) Tcl_Free((char *)o.idx);
    return rc;
}

/* ------------------------------------------------------------------ lindex e lset */
static int indices_de(Tcl_Interp *in, int objc, Tcl_Obj *const objv[], Tcl_Obj ***iv, int *ni, Tcl_Obj **dono) {
    *dono = 0;
    if (objc == 1) {
        /* um argumento só: lista de índices */
        Tcl_Obj *c = Tcl_DuplicateObj(objv[0]);
        Tcl_IncrRefCount(c);
        if (elementos(in, c, ni, iv) != TCL_OK) { Tcl_DecrRefCount(c); return TCL_ERROR; }
        *dono = c;
        return TCL_OK;
    }
    *iv = (Tcl_Obj **)objv; *ni = objc;
    return TCL_OK;
}
static int cmd_lindex(ClientData cd, Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc < 2) { Tcl_WrongNumArgs(in, 1, objv, "list ?index...?"); return TCL_ERROR; }
    if (objc == 2) { Tcl_SetObjResult(in, objv[1]); return TCL_OK; }
    Tcl_Obj **iv, *dono;
    int ni;
    if (indices_de(in, objc - 2, objv + 2, &iv, &ni, &dono) != TCL_OK) return TCL_ERROR;
    Tcl_Obj *x = objv[1];
    Tcl_IncrRefCount(x);
    int rc = TCL_OK;
    for (int k = 0; k < ni; k++) {
        int n;
        Tcl_Obj **el;
        if (elementos(in, x, &n, &el) != TCL_OK) { rc = TCL_ERROR; break; }
        int i;
        if (mos_tcl12x_indice(in, iv[k], n - 1, &i) != TCL_OK) { rc = TCL_ERROR; break; }
        Tcl_Obj *y = i >= 0 && i < n ? el[i] : Tcl_NewObj();
        Tcl_IncrRefCount(y);
        Tcl_DecrRefCount(x);
        x = y;
        if (i < 0 || i >= n) break;
    }
    if (rc == TCL_OK) Tcl_SetObjResult(in, x);
    Tcl_DecrRefCount(x);
    if (dono) Tcl_DecrRefCount(dono);
    return rc;
}
static int cmd_lset(ClientData cd, Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc < 3) { Tcl_WrongNumArgs(in, 1, objv, "listVar index ?index...? value"); return TCL_ERROR; }
    Tcl_Obj *atual = Tcl_ObjGetVar2(in, objv[1], 0, TCL_LEAVE_ERR_MSG);
    if (!atual) return TCL_ERROR;
    Tcl_Obj **iv, *dono;
    int ni;
    if (objc == 3) { iv = 0; ni = 0; dono = 0; }
    else if (indices_de(in, objc - 3, objv + 2, &iv, &ni, &dono) != TCL_OK) return TCL_ERROR;
    Tcl_Obj *valor = objv[objc - 1];
    if (ni == 0) {
        Tcl_Obj *r = Tcl_ObjSetVar2(in, objv[1], 0, valor, TCL_LEAVE_ERR_MSG);
        if (dono) Tcl_DecrRefCount(dono);
        if (!r) return TCL_ERROR;
        Tcl_SetObjResult(in, r);
        return TCL_OK;
    }
    /* raiz sem outro dono além da variável: muda no lugar */
    Tcl_Obj *raiz = Tcl_IsShared(atual) ? Tcl_DuplicateObj(atual) : atual;
    Tcl_Obj *x = raiz;
    int rc = TCL_OK;
    for (int k = 0; k < ni && rc == TCL_OK; k++) {
        int n;
        Tcl_Obj **el;
        if (elementos(in, x, &n, &el) != TCL_OK) { rc = TCL_ERROR; break; }
        int i;
        if (mos_tcl12x_indice(in, iv[k], n - 1, &i) != TCL_OK) { rc = TCL_ERROR; break; }
        if (i < 0 || i >= n) { mos_tcl12x_erro(in, "list index out of range"); rc = TCL_ERROR; break; }
        Tcl_InvalidateStringRep(x);
        if (k == ni - 1) {
            Tcl_ListObjReplace(in, x, i, 1, 1, &valor);
        } else {
            Tcl_Obj *filho = el[i];
            if (Tcl_IsShared(filho)) {
                filho = Tcl_DuplicateObj(filho);
                Tcl_ListObjReplace(in, x, i, 1, 1, &filho);
            }
            x = filho;
        }
    }
    /* os níveis tocados perdem o texto velho */
    if (rc == TCL_OK) {
        Tcl_Obj *y = raiz;
        Tcl_InvalidateStringRep(y);
        for (int k = 0; k < ni - 1; k++) {
            int n, i;
            Tcl_Obj **el;
            Tcl_ListObjGetElements(0, y, &n, &el);
            mos_tcl12x_indice(0, iv[k], n - 1, &i);
            y = el[i];
            Tcl_InvalidateStringRep(y);
        }
        Tcl_Obj *r = Tcl_ObjSetVar2(in, objv[1], 0, raiz, TCL_LEAVE_ERR_MSG);
        if (!r) rc = TCL_ERROR; else Tcl_SetObjResult(in, r);
    }
    if (raiz->refCount == 0) { Tcl_IncrRefCount(raiz); Tcl_DecrRefCount(raiz); }
    if (dono) Tcl_DecrRefCount(dono);
    return rc;
}

/* ------------------------------------------------------------------ os mais simples */
static int cmd_list(ClientData cd, Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    Tcl_SetObjResult(in, Tcl_NewListObj(objc - 1, objv + 1));
    return TCL_OK;
}
static int cmd_llength(ClientData cd, Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc != 2) { Tcl_WrongNumArgs(in, 1, objv, "list"); return TCL_ERROR; }
    int n;
    Tcl_Obj **el;
    if (elementos(in, objv[1], &n, &el) != TCL_OK) return TCL_ERROR;
    Tcl_SetObjResult(in, Tcl_NewIntObj(n));
    return TCL_OK;
}
static int cmd_lrange(ClientData cd, Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc != 4) { Tcl_WrongNumArgs(in, 1, objv, "list first last"); return TCL_ERROR; }
    Tcl_Obj *l = objv[1];
    Tcl_IncrRefCount(l);
    int n, a, b, rc = TCL_OK;
    Tcl_Obj **el;
    if (elementos(in, l, &n, &el) != TCL_OK || mos_tcl12x_indice(in, objv[2], n - 1, &a) != TCL_OK ||
        mos_tcl12x_indice(in, objv[3], n - 1, &b) != TCL_OK) rc = TCL_ERROR;
    else {
        Tcl_ListObjGetElements(0, l, &n, &el);
        if (a < 0) a = 0;
        if (b >= n) b = n - 1;
        Tcl_SetObjResult(in, a > b ? Tcl_NewObj() : Tcl_NewListObj(b - a + 1, el + a));
    }
    Tcl_DecrRefCount(l);
    return rc;
}
static int cmd_linsert(ClientData cd, Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc < 3) { Tcl_WrongNumArgs(in, 1, objv, "list index ?element ...?"); return TCL_ERROR; }
    int n;
    Tcl_Obj **el;
    if (elementos(in, objv[1], &n, &el) != TCL_OK) return TCL_ERROR;
    int i;
    if (mos_tcl12x_indice(in, objv[2], n, &i) != TCL_OK) return TCL_ERROR;   /* aqui "end" é depois do último */
    if (i < 0) i = 0;
    if (i > n) i = n;
    Tcl_Obj *r = Tcl_DuplicateObj(objv[1]);
    Tcl_ListObjReplace(in, r, i, 0, objc - 3, objv + 3);
    Tcl_SetObjResult(in, r);
    return TCL_OK;
}
static int cmd_lreplace(ClientData cd, Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc < 4) { Tcl_WrongNumArgs(in, 1, objv, "list first last ?element element ...?"); return TCL_ERROR; }
    int n;
    Tcl_Obj **el;
    if (elementos(in, objv[1], &n, &el) != TCL_OK) return TCL_ERROR;
    int a, b;
    if (mos_tcl12x_indice(in, objv[2], n - 1, &a) != TCL_OK || mos_tcl12x_indice(in, objv[3], n - 1, &b) != TCL_OK) return TCL_ERROR;
    if (a < 0) a = 0;
    if (a >= n && n > 0) { mos_tcl12x_erro(in, "list doesn't contain element %s", Tcl_GetString(objv[2])); return TCL_ERROR; }
    if (a > n) a = n;
    if (b >= n) b = n - 1;
    int conta = b >= a ? b - a + 1 : 0;
    Tcl_Obj *r = Tcl_DuplicateObj(objv[1]);
    Tcl_ListObjReplace(in, r, a, conta, objc - 4, objv + 4);
    Tcl_SetObjResult(in, r);
    return TCL_OK;
}
static int cmd_lassign(ClientData cd, Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc < 3) { Tcl_WrongNumArgs(in, 1, objv, "list varName ?varName ...?"); return TCL_ERROR; }
    Tcl_Obj *l = Tcl_DuplicateObj(objv[1]);
    Tcl_IncrRefCount(l);
    int n;
    Tcl_Obj **el;
    if (elementos(in, l, &n, &el) != TCL_OK) { Tcl_DecrRefCount(l); return TCL_ERROR; }
    for (int i = 2; i < objc; i++)
        if (!Tcl_ObjSetVar2(in, objv[i], 0, i - 2 < n ? el[i - 2] : Tcl_NewObj(), TCL_LEAVE_ERR_MSG)) { Tcl_DecrRefCount(l); return TCL_ERROR; }
    int usados = objc - 2;
    Tcl_SetObjResult(in, usados < n ? Tcl_NewListObj(n - usados, el + usados) : Tcl_NewObj());
    Tcl_DecrRefCount(l);
    return TCL_OK;
}
static int cmd_lrepeat(ClientData cd, Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc < 3) { Tcl_WrongNumArgs(in, 1, objv, "positiveCount value ?value ...?"); return TCL_ERROR; }
    mos_tcl12x_num k;
    if (!mos_tcl12x_obj_num(objv[1], &k) || k.k != MOS_N_INT) { mos_tcl12x_num_livra(&k); mos_tcl12x_erro(in, "expected integer but got \"%s\"", Tcl_GetString(objv[1])); return TCL_ERROR; }
    if (k.i < 1) { mos_tcl12x_erro(in, "must have a count of at least 1"); return TCL_ERROR; }
    long tot = k.i * (objc - 2);
    if (tot > 0x3fffffff / 8) { mos_tcl12x_erro(in, "max length of a Tcl list (%d elements) exceeded", 0x3fffffff / 8); return TCL_ERROR; }
    Tcl_Obj **v = (Tcl_Obj **)Tcl_Alloc((unsigned)tot * sizeof(Tcl_Obj *));
    for (long i = 0; i < tot; i++) v[i] = objv[2 + i % (objc - 2)];
    Tcl_SetObjResult(in, Tcl_NewListObj((int)tot, v));
    Tcl_Free((char *)v);
    return TCL_OK;
}
static int cmd_lreverse(ClientData cd, Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc != 2) { Tcl_WrongNumArgs(in, 1, objv, "list"); return TCL_ERROR; }
    int n;
    Tcl_Obj **el;
    if (elementos(in, objv[1], &n, &el) != TCL_OK) return TCL_ERROR;
    Tcl_Obj **v = (Tcl_Obj **)Tcl_Alloc((unsigned)(n + 1) * sizeof(Tcl_Obj *));
    for (int i = 0; i < n; i++) v[i] = el[n - 1 - i];
    Tcl_SetObjResult(in, Tcl_NewListObj(n, v));
    Tcl_Free((char *)v);
    return TCL_OK;
}
static int cmd_concat(ClientData cd, Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    Tcl_SetObjResult(in, Tcl_ConcatObj(objc - 1, objv + 1));
    return TCL_OK;
}
static int cmd_join(ClientData cd, Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc != 2 && objc != 3) { Tcl_WrongNumArgs(in, 1, objv, "list ?joinString?"); return TCL_ERROR; }
    Tcl_Obj *l = objv[1];
    Tcl_IncrRefCount(l);
    int n;
    Tcl_Obj **el;
    if (elementos(in, l, &n, &el) != TCL_OK) { Tcl_DecrRefCount(l); return TCL_ERROR; }
    int ns;
    const char *sep = objc == 3 ? Tcl_GetStringFromObj(objv[2], &ns) : " ";
    if (objc != 3) ns = 1;
    Tcl_Obj *r = Tcl_NewObj();
    for (int i = 0; i < n; i++) {
        if (i) Tcl_AppendToObj(r, sep, ns);
        Tcl_AppendObjToObj(r, el[i]);
    }
    Tcl_DecrRefCount(l);
    Tcl_SetObjResult(in, r);
    return TCL_OK;
}
static int cmd_split(ClientData cd, Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc != 2 && objc != 3) { Tcl_WrongNumArgs(in, 1, objv, "string ?splitChars?"); return TCL_ERROR; }
    int n, nc;
    Tcl_UniChar *u0 = Tcl_GetUnicodeFromObj(objv[1], &n);
    Tcl_UniChar *u = (Tcl_UniChar *)Tcl_Alloc((unsigned)(n + 1) * sizeof(Tcl_UniChar));
    memcpy(u, u0, (size_t)n * sizeof(Tcl_UniChar));
    Tcl_UniChar padrao[4] = {' ', '\t', '\n', '\r'};
    Tcl_UniChar *c;
    if (objc == 3) {
        Tcl_UniChar *c0 = Tcl_GetUnicodeFromObj(objv[2], &nc);
        c = (Tcl_UniChar *)Tcl_Alloc((unsigned)(nc + 1) * sizeof(Tcl_UniChar));
        memcpy(c, c0, (size_t)nc * sizeof(Tcl_UniChar));
    } else { c = padrao; nc = 4; }
    Tcl_Obj *r = Tcl_NewListObj(0, 0);
    if (n) {
        if (nc == 0) for (int i = 0; i < n; i++) Tcl_ListObjAppendElement(0, r, Tcl_NewUnicodeObj(u + i, 1));
        else {
            int ini = 0;
            for (int i = 0; i < n; i++) {
                int sep = 0;
                for (int j = 0; j < nc && !sep; j++) sep = u[i] == c[j];
                if (sep) { Tcl_ListObjAppendElement(0, r, Tcl_NewUnicodeObj(u + ini, i - ini)); ini = i + 1; }
            }
            Tcl_ListObjAppendElement(0, r, Tcl_NewUnicodeObj(u + ini, n - ini));
        }
    }
    Tcl_Free((char *)u);
    if (c != padrao) Tcl_Free((char *)c);
    Tcl_SetObjResult(in, r);
    return TCL_OK;
}

void mos_tcl12x_cmds_lista(Tcl_Interp *interp) {
    static const struct { const char *nome; Tcl_ObjCmdProc *f; } t[] = {
        {"list", cmd_list}, {"llength", cmd_llength}, {"lindex", cmd_lindex}, {"lrange", cmd_lrange},
        {"linsert", cmd_linsert}, {"lreplace", cmd_lreplace}, {"lsearch", cmd_lsearch}, {"lsort", cmd_lsort},
        {"lset", cmd_lset}, {"lassign", cmd_lassign}, {"lrepeat", cmd_lrepeat}, {"lreverse", cmd_lreverse},
        {"concat", cmd_concat}, {"join", cmd_join}, {"split", cmd_split}, {0, 0}};
    for (int i = 0; t[i].nome; i++) Tcl_CreateObjCommand(interp, t[i].nome, t[i].f, 0, 0);
}
