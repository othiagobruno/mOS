/*
 * mOS libSystem — Tcl 8.5 (onda 12): dicionários. O tipo "dict" guarda os pares na ordem de inserção com um índice
 * de espalhamento por texto da chave; a API Tcl_DictObj* e o comando dict com todos os subcomandos do 8.5.
 * Código original do mOS.
 */
#include "tcl_onda12_expr.h"

typedef struct { Tcl_Obj *k, *v; unsigned h; } ent_t;
typedef struct {
    int refs;
    int nvivos, nusados, cap;       /* pares vivos, posições usadas (com as removidas), capacidade */
    ent_t *e;
    int *idx, nidx;                 /* posição + 1 em cada balde (0 = vazio, -1 = apagado) */
    int epoca;
} dict_t;

static unsigned d_hash(const char *s, int n) {
    unsigned h = 2166136261u;
    for (int i = 0; i < n; i++) { h ^= (unsigned char)s[i]; h *= 16777619u; }
    return h;
}
static dict_t *d_novo(int cap) {
    dict_t *d = (dict_t *)Tcl_Alloc(sizeof *d);
    memset(d, 0, sizeof *d);
    d->refs = 1;
    d->cap = cap < 4 ? 4 : cap;
    d->e = (ent_t *)Tcl_Alloc((unsigned)d->cap * sizeof(ent_t));
    d->nidx = 8;
    while (d->nidx < d->cap * 2) d->nidx *= 2;
    d->idx = (int *)Tcl_Alloc((unsigned)d->nidx * sizeof(int));
    memset(d->idx, 0, (size_t)d->nidx * sizeof(int));
    return d;
}
static void d_solta(dict_t *d) {
    if (--d->refs > 0) return;
    for (int i = 0; i < d->nusados; i++)
        if (d->e[i].k) { Tcl_DecrRefCount(d->e[i].k); Tcl_DecrRefCount(d->e[i].v); }
    Tcl_Free((char *)d->e);
    Tcl_Free((char *)d->idx);
    Tcl_Free((char *)d);
}
static void d_reindexa(dict_t *d) {
    memset(d->idx, 0, (size_t)d->nidx * sizeof(int));
    for (int i = 0; i < d->nusados; i++) {
        if (!d->e[i].k) continue;
        unsigned b = d->e[i].h & (unsigned)(d->nidx - 1);
        while (d->idx[b] > 0) b = (b + 1) & (unsigned)(d->nidx - 1);
        d->idx[b] = i + 1;
    }
}
/* tira os buracos deixados pelas remoções */
static void d_compacta(dict_t *d) {
    int j = 0;
    for (int i = 0; i < d->nusados; i++) if (d->e[i].k) d->e[j++] = d->e[i];
    d->nusados = j;
    d_reindexa(d);
}
static int d_acha(dict_t *d, Tcl_Obj *k, unsigned *hp) {
    int n;
    const char *s = Tcl_GetStringFromObj(k, &n);
    unsigned h = d_hash(s, n);
    if (hp) *hp = h;
    unsigned b = h & (unsigned)(d->nidx - 1);
    for (;;) {
        int x = d->idx[b];
        if (x == 0) return -1;
        if (x > 0) {
            ent_t *e = &d->e[x - 1];
            if (e->h == h) {
                int m;
                const char *t = Tcl_GetStringFromObj(e->k, &m);
                if (m == n && !memcmp(s, t, (size_t)n)) return x - 1;
            }
        }
        b = (b + 1) & (unsigned)(d->nidx - 1);
    }
}
static void d_poe(dict_t *d, Tcl_Obj *k, Tcl_Obj *v) {
    unsigned h;
    int i = d_acha(d, k, &h);
    Tcl_IncrRefCount(v);
    if (i >= 0) { Tcl_DecrRefCount(d->e[i].v); d->e[i].v = v; return; }
    if (d->nusados == d->cap) {
        if (d->nvivos < d->nusados / 2) d_compacta(d);
        if (d->nusados == d->cap) {
            d->cap *= 2;
            d->e = (ent_t *)Tcl_Realloc((char *)d->e, (unsigned)d->cap * sizeof(ent_t));
        }
    }
    if ((d->nusados + 1) * 2 > d->nidx) {
        while ((d->nusados + 1) * 2 > d->nidx) d->nidx *= 2;
        Tcl_Free((char *)d->idx);
        d->idx = (int *)Tcl_Alloc((unsigned)d->nidx * sizeof(int));
        d_reindexa(d);
    }
    Tcl_IncrRefCount(k);
    ent_t *e = &d->e[d->nusados];
    e->k = k; e->v = v; e->h = h;
    unsigned b = h & (unsigned)(d->nidx - 1);
    while (d->idx[b] > 0) b = (b + 1) & (unsigned)(d->nidx - 1);
    d->idx[b] = ++d->nusados;
    d->nvivos++;
    d->epoca++;
}
static int d_tira(dict_t *d, Tcl_Obj *k) {
    int i = d_acha(d, k, 0);
    if (i < 0) return 0;
    unsigned b = d->e[i].h & (unsigned)(d->nidx - 1);
    while (d->idx[b] != i + 1) b = (b + 1) & (unsigned)(d->nidx - 1);
    d->idx[b] = -1;
    Tcl_DecrRefCount(d->e[i].k); Tcl_DecrRefCount(d->e[i].v);
    d->e[i].k = d->e[i].v = 0;
    d->nvivos--;
    d->epoca++;
    if (d->nvivos * 4 < d->nusados && d->nusados > 16) d_compacta(d);
    return 1;
}

/* ------------------------------------------------------------------ o tipo */
static void dt_livra(Tcl_Obj *o) { d_solta((dict_t *)o->internalRep.otherValuePtr); o->internalRep.otherValuePtr = 0; }
static void dt_dup(Tcl_Obj *src, Tcl_Obj *dst) {
    dict_t *s = (dict_t *)src->internalRep.otherValuePtr, *d = d_novo(s->nvivos);
    for (int i = 0; i < s->nusados; i++) if (s->e[i].k) d_poe(d, s->e[i].k, s->e[i].v);
    dst->internalRep.otherValuePtr = d;
    dst->typePtr = src->typePtr;
}
static void dt_str(Tcl_Obj *o) {
    dict_t *d = (dict_t *)o->internalRep.otherValuePtr;
    Tcl_Obj *l = Tcl_NewListObj(0, 0);
    Tcl_IncrRefCount(l);
    for (int i = 0; i < d->nusados; i++)
        if (d->e[i].k) { Tcl_ListObjAppendElement(0, l, d->e[i].k); Tcl_ListObjAppendElement(0, l, d->e[i].v); }
    int n;
    const char *s = Tcl_GetStringFromObj(l, &n);
    o->bytes = Tcl_Alloc((unsigned)n + 1);
    memcpy(o->bytes, s, (size_t)n + 1);
    o->length = n;
    Tcl_DecrRefCount(l);
}
static int dt_de(Tcl_Interp *interp, Tcl_Obj *o);
static Tcl_ObjType g_tipo_dict = {"dict", dt_livra, dt_dup, dt_str, dt_de};
static int dt_de(Tcl_Interp *interp, Tcl_Obj *o) {
    if (o->typePtr == &g_tipo_dict) return TCL_OK;
    int n;
    Tcl_Obj **el;
    Tcl_GetString(o);
    if (Tcl_ListObjGetElements(interp, o, &n, &el) != TCL_OK) {
        mos_tcl12x_erro(interp, "unmatched open brace in list");
        return TCL_ERROR;
    }
    if (n & 1) {
        mos_tcl12x_erro(interp, "missing value to go with key");
        if (interp) Tcl_SetErrorCode(interp, "TCL", "VALUE", "DICTIONARY", (char *)0);
        return TCL_ERROR;
    }
    dict_t *d = d_novo(n / 2);
    for (int i = 0; i < n; i += 2) d_poe(d, el[i], el[i + 1]);
    if (o->typePtr && o->typePtr->freeIntRepProc) o->typePtr->freeIntRepProc(o);
    o->internalRep.otherValuePtr = d;
    o->typePtr = &g_tipo_dict;
    return TCL_OK;
}
static int g_dict_reg;
Tcl_ObjType *mos_tcl12x_tipo_dict(void) {
    if (!g_dict_reg) { g_dict_reg = 1; Tcl_RegisterObjType(&g_tipo_dict); }
    return &g_tipo_dict;
}
static dict_t *dict_de(Tcl_Interp *interp, Tcl_Obj *o) {
    mos_tcl12x_tipo_dict();
    if (dt_de(interp, o) != TCL_OK) return 0;
    return (dict_t *)o->internalRep.otherValuePtr;
}

/* ------------------------------------------------------------------ API */
Tcl_Obj *Tcl_NewDictObj(void) {
    mos_tcl12x_tipo_dict();
    Tcl_Obj *o = Tcl_NewObj();
    Tcl_InvalidateStringRep(o);
    o->internalRep.otherValuePtr = d_novo(4);
    o->typePtr = &g_tipo_dict;
    return o;
}
Tcl_Obj *Tcl_DbNewDictObj(const char *arq, int linha) { (void)arq; (void)linha; return Tcl_NewDictObj(); }
int Tcl_DictObjPut(Tcl_Interp *interp, Tcl_Obj *o, Tcl_Obj *k, Tcl_Obj *v) {
    if (Tcl_IsShared(o)) Tcl_Panic("%s called with shared object", "Tcl_DictObjPut");
    dict_t *d = dict_de(interp, o);
    if (!d) return TCL_ERROR;
    Tcl_InvalidateStringRep(o);
    d_poe(d, k, v);
    return TCL_OK;
}
int Tcl_DictObjGet(Tcl_Interp *interp, Tcl_Obj *o, Tcl_Obj *k, Tcl_Obj **v) {
    dict_t *d = dict_de(interp, o);
    if (!d) { *v = 0; return TCL_ERROR; }
    int i = d_acha(d, k, 0);
    *v = i < 0 ? 0 : d->e[i].v;
    return TCL_OK;
}
int Tcl_DictObjRemove(Tcl_Interp *interp, Tcl_Obj *o, Tcl_Obj *k) {
    if (Tcl_IsShared(o)) Tcl_Panic("%s called with shared object", "Tcl_DictObjRemove");
    dict_t *d = dict_de(interp, o);
    if (!d) return TCL_ERROR;
    if (d_tira(d, k)) Tcl_InvalidateStringRep(o);
    return TCL_OK;
}
int Tcl_DictObjSize(Tcl_Interp *interp, Tcl_Obj *o, int *n) {
    dict_t *d = dict_de(interp, o);
    if (!d) return TCL_ERROR;
    *n = d->nvivos;
    return TCL_OK;
}
static void busca_passo(Tcl_DictSearch *s, Tcl_Obj **k, Tcl_Obj **v, int *fim) {
    dict_t *d = (dict_t *)s->dictionaryPtr;
    if (!d) { *fim = 1; return; }
    if (d->epoca != s->epoch) Tcl_Panic("concurrent dictionary modification and search");
    int i = (int)(intptr_t)s->next;
    while (i < d->nusados && !d->e[i].k) i++;
    if (i >= d->nusados) {
        *fim = 1;
        d_solta(d);
        s->dictionaryPtr = 0;
        return;
    }
    if (k) *k = d->e[i].k;
    if (v) *v = d->e[i].v;
    *fim = 0;
    s->next = (void *)(intptr_t)(i + 1);
}
int Tcl_DictObjFirst(Tcl_Interp *interp, Tcl_Obj *o, Tcl_DictSearch *s, Tcl_Obj **k, Tcl_Obj **v, int *fim) {
    dict_t *d = dict_de(interp, o);
    if (!d) return TCL_ERROR;
    d->refs++;
    s->dictionaryPtr = (Tcl_Dict)d;
    s->epoch = d->epoca;
    s->next = 0;
    busca_passo(s, k, v, fim);
    return TCL_OK;
}
void Tcl_DictObjNext(Tcl_DictSearch *s, Tcl_Obj **k, Tcl_Obj **v, int *fim) { busca_passo(s, k, v, fim); }
void Tcl_DictObjDone(Tcl_DictSearch *s) {
    if (s->dictionaryPtr) { d_solta((dict_t *)s->dictionaryPtr); s->dictionaryPtr = 0; }
}
/* desce pelas chaves keyv[0..n-1]; com cria, faz os níveis que faltam e desfaz o compartilhamento */
static Tcl_Obj *desce(Tcl_Interp *interp, Tcl_Obj *o, int n, Tcl_Obj *const *keyv, int cria) {
    for (int i = 0; i < n; i++) {
        dict_t *d = dict_de(interp, o);
        if (!d) return 0;
        int j = d_acha(d, keyv[i], 0);
        Tcl_Obj *sub;
        if (j < 0) {
            if (!cria) {
                mos_tcl12x_erro(interp, "key \"%s\" not known in dictionary", Tcl_GetString(keyv[i]));
                if (interp) Tcl_SetErrorCode(interp, "TCL", "LOOKUP", "DICT", Tcl_GetString(keyv[i]), (char *)0);
                return 0;
            }
            sub = Tcl_NewDictObj();
            d_poe(d, keyv[i], sub);
        } else {
            sub = d->e[j].v;
            if (cria && Tcl_IsShared(sub)) {
                sub = Tcl_DuplicateObj(sub);
                d_poe(d, keyv[i], sub);
            }
        }
        if (cria) Tcl_InvalidateStringRep(o);
        o = sub;
    }
    return o;
}
int Tcl_DictObjPutKeyList(Tcl_Interp *interp, Tcl_Obj *o, int keyc, Tcl_Obj *const *keyv, Tcl_Obj *v) {
    if (Tcl_IsShared(o)) Tcl_Panic("%s called with shared object", "Tcl_DictObjPutKeyList");
    if (keyc < 1) Tcl_Panic("%s called with empty key list", "Tcl_DictObjPutKeyList");
    Tcl_Obj *alvo = desce(interp, o, keyc - 1, keyv, 1);
    if (!alvo) return TCL_ERROR;
    dict_t *d = dict_de(interp, alvo);
    if (!d) return TCL_ERROR;
    Tcl_InvalidateStringRep(alvo);
    d_poe(d, keyv[keyc - 1], v);
    return TCL_OK;
}
int Tcl_DictObjRemoveKeyList(Tcl_Interp *interp, Tcl_Obj *o, int keyc, Tcl_Obj *const *keyv) {
    if (Tcl_IsShared(o)) Tcl_Panic("%s called with shared object", "Tcl_DictObjRemoveKeyList");
    if (keyc < 1) Tcl_Panic("%s called with empty key list", "Tcl_DictObjRemoveKeyList");
    /* os níveis do meio precisam existir; depois é a mesma descida que desfaz o compartilhamento */
    Tcl_Obj *t = o;
    for (int i = 0; i < keyc - 1; i++) {
        Tcl_Obj *v;
        if (Tcl_DictObjGet(interp, t, keyv[i], &v) != TCL_OK) return TCL_ERROR;
        if (!v) {
            mos_tcl12x_erro(interp, "key \"%s\" not known in dictionary", Tcl_GetString(keyv[i]));
            if (interp) Tcl_SetErrorCode(interp, "TCL", "LOOKUP", "DICT", Tcl_GetString(keyv[i]), (char *)0);
            return TCL_ERROR;
        }
        t = v;
    }
    Tcl_Obj *alvo = desce(interp, o, keyc - 1, keyv, 1);
    if (!alvo) return TCL_ERROR;
    dict_t *d = dict_de(interp, alvo);
    if (!d) return TCL_ERROR;
    if (d_tira(d, keyv[keyc - 1])) Tcl_InvalidateStringRep(alvo);
    return TCL_OK;
}

/* ================================================================== o comando dict */
static Tcl_Obj *le_var(Tcl_Interp *in, Tcl_Obj *nome) { return Tcl_ObjGetVar2(in, nome, 0, 0); }
/* valor da variável pronto para mudar: cria um dict vazio ou duplica o compartilhado */
static Tcl_Obj *var_para_mudar(Tcl_Interp *in, Tcl_Obj *nome) {
    Tcl_Obj *d = le_var(in, nome);
    if (!d) return Tcl_NewDictObj();
    if (Tcl_IsShared(d)) d = Tcl_DuplicateObj(d);
    return d;
}
static int grava(Tcl_Interp *in, Tcl_Obj *nome, Tcl_Obj *d) {
    Tcl_IncrRefCount(d);
    Tcl_Obj *r = Tcl_ObjSetVar2(in, nome, 0, d, TCL_LEAVE_ERR_MSG);
    Tcl_DecrRefCount(d);
    if (!r) return TCL_ERROR;
    Tcl_SetObjResult(in, r);
    return TCL_OK;
}
static void solta_se_livre(Tcl_Obj *o) { if (o->refCount == 0) { Tcl_IncrRefCount(o); Tcl_DecrRefCount(o); } }

/* soma inteira (com bignum) para o dict incr */
static int soma_inteira(Tcl_Interp *in, Tcl_Obj *a, Tcl_Obj *b, Tcl_Obj **r) {
    mos_tcl12x_num x, y;
    if (!mos_tcl12x_obj_num(a, &x) || x.k == MOS_N_DBL) {
        if (x.k == MOS_N_DBL) x.k = 0;
        mos_tcl12x_erro(in, "expected integer but got \"%s\"", Tcl_GetString(a));
        return TCL_ERROR;
    }
    if (!mos_tcl12x_obj_num(b, &y) || y.k == MOS_N_DBL) {
        mos_tcl12x_num_livra(&x);
        mos_tcl12x_erro(in, "expected integer but got \"%s\"", Tcl_GetString(b));
        return TCL_ERROR;
    }
    long s;
    if (x.k == MOS_N_INT && y.k == MOS_N_INT && !__builtin_add_overflow(x.i, y.i, &s)) { *r = Tcl_NewWideIntObj(s); return TCL_OK; }
    mp_int p, q, t;
    if (Tcl_GetBignumFromObj(in, a, &p) != TCL_OK) { mos_tcl12x_num_livra(&x); mos_tcl12x_num_livra(&y); return TCL_ERROR; }
    Tcl_GetBignumFromObj(in, b, &q);
    TclBN_mp_init(&t);
    TclBN_mp_add(&p, &q, &t);
    TclBN_mp_clear(&p); TclBN_mp_clear(&q);
    mos_tcl12x_num_livra(&x); mos_tcl12x_num_livra(&y);
    *r = Tcl_NewBignumObj(&t);
    return TCL_OK;
}

static const char *const g_sub_dict[] = {
    "append", "create", "exists", "filter", "for", "get", "incr", "info", "keys", "lappend", "merge", "remove",
    "replace", "set", "size", "unset", "update", "values", "with", 0
};
enum { D_APPEND, D_CREATE, D_EXISTS, D_FILTER, D_FOR, D_GET, D_INCR, D_INFO, D_KEYS, D_LAPPEND, D_MERGE, D_REMOVE,
       D_REPLACE, D_SET, D_SIZE, D_UNSET, D_UPDATE, D_VALUES, D_WITH };

/* corpo de laço: OK/CONTINUE seguem, BREAK para, o resto sobe */
static int corpo_laco(Tcl_Interp *in, Tcl_Obj *corpo, int *parar, const char *onde) {
    int rc = Tcl_EvalObjEx(in, corpo, 0);
    *parar = 0;
    if (rc == TCL_OK || rc == TCL_CONTINUE) return TCL_OK;
    *parar = 1;
    if (rc == TCL_BREAK) return TCL_OK;
    if (rc == TCL_ERROR) {
        char b[64];
        snprintf(b, sizeof b, "\n    (\"%s\" body line 1)", onde);
        Tcl_AddErrorInfo(in, b);
    }
    return rc;
}
/* pares (chave, valor) congelados para os laços */
static int pares(Tcl_Interp *in, Tcl_Obj *o, Tcl_Obj ***pv, int *n) {
    dict_t *d = dict_de(in, o);
    if (!d) return TCL_ERROR;
    Tcl_Obj **v = (Tcl_Obj **)Tcl_Alloc((unsigned)(d->nvivos * 2 + 1) * sizeof(Tcl_Obj *));
    int k = 0;
    for (int i = 0; i < d->nusados; i++)
        if (d->e[i].k) { v[k] = d->e[i].k; v[k + 1] = d->e[i].v; Tcl_IncrRefCount(v[k]); Tcl_IncrRefCount(v[k + 1]); k += 2; }
    *pv = v; *n = k;
    return TCL_OK;
}
static void solta_pares(Tcl_Obj **v, int n) { for (int i = 0; i < n; i++) Tcl_DecrRefCount(v[i]); Tcl_Free((char *)v); }

static int dict_with(Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    if (objc < 4) { Tcl_WrongNumArgs(in, 2, objv, "dictVar ?key ...? script"); return TCL_ERROR; }
    Tcl_Obj *nome = objv[2], *corpo = objv[objc - 1];
    int nk = objc - 4;
    Tcl_Obj *d = le_var(in, nome);
    if (!d) { mos_tcl12x_erro(in, "can't read \"%s\": no such variable", Tcl_GetString(nome)); return TCL_ERROR; }
    Tcl_Obj *sub = d;
    for (int i = 0; i < nk; i++) {
        Tcl_Obj *v;
        if (Tcl_DictObjGet(in, sub, objv[3 + i], &v) != TCL_OK) return TCL_ERROR;
        if (!v) { mos_tcl12x_erro(in, "key \"%s\" not known in dictionary", Tcl_GetString(objv[3 + i])); return TCL_ERROR; }
        sub = v;
    }
    Tcl_Obj **pv;
    int np;
    if (pares(in, sub, &pv, &np) != TCL_OK) return TCL_ERROR;
    for (int i = 0; i < np; i += 2)
        if (!Tcl_ObjSetVar2(in, pv[i], 0, pv[i + 1], TCL_LEAVE_ERR_MSG)) { solta_pares(pv, np); return TCL_ERROR; }
    int rc = Tcl_EvalObjEx(in, corpo, 0);
    Tcl_Obj *res = Tcl_GetObjResult(in);
    Tcl_IncrRefCount(res);
    /* volta os valores das variáveis para o dicionário */
    d = le_var(in, nome);
    if (d) {
        if (Tcl_IsShared(d)) d = Tcl_DuplicateObj(d);
        Tcl_IncrRefCount(d);
        Tcl_Obj *alvo = nk ? desce(in, d, nk, objv + 3, 1) : d;
        if (alvo && dict_de(in, alvo)) {
            Tcl_InvalidateStringRep(alvo);
            for (int i = 0; i < np; i += 2) {
                Tcl_Obj *v = Tcl_ObjGetVar2(in, pv[i], 0, 0);
                if (v) d_poe((dict_t *)alvo->internalRep.otherValuePtr, pv[i], v);
                else d_tira((dict_t *)alvo->internalRep.otherValuePtr, pv[i]);
            }
            Tcl_ObjSetVar2(in, nome, 0, d, 0);
        }
        Tcl_DecrRefCount(d);
    }
    solta_pares(pv, np);
    Tcl_SetObjResult(in, res);
    Tcl_DecrRefCount(res);
    return rc;
}
static int dict_update(Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    if (objc < 6 || (objc & 1)) { Tcl_WrongNumArgs(in, 2, objv, "dictVar key varName ?key varName ...? script"); return TCL_ERROR; }
    Tcl_Obj *nome = objv[2], *corpo = objv[objc - 1];
    Tcl_Obj *d = le_var(in, nome);
    if (!d) { mos_tcl12x_erro(in, "can't read \"%s\": no such variable", Tcl_GetString(nome)); return TCL_ERROR; }
    if (!dict_de(in, d)) return TCL_ERROR;
    for (int i = 3; i < objc - 1; i += 2) {
        Tcl_Obj *v;
        Tcl_DictObjGet(in, d, objv[i], &v);
        if (v && !Tcl_ObjSetVar2(in, objv[i + 1], 0, v, TCL_LEAVE_ERR_MSG)) return TCL_ERROR;
        if (!v) Tcl_UnsetVar2(in, Tcl_GetString(objv[i + 1]), 0, 0);
    }
    int rc = Tcl_EvalObjEx(in, corpo, 0);
    Tcl_Obj *res = Tcl_GetObjResult(in);
    Tcl_IncrRefCount(res);
    d = le_var(in, nome);
    if (d && dict_de(in, d)) {
        if (Tcl_IsShared(d)) d = Tcl_DuplicateObj(d);
        Tcl_IncrRefCount(d);
        Tcl_InvalidateStringRep(d);
        dict_t *dd = (dict_t *)d->internalRep.otherValuePtr;
        for (int i = 3; i < objc - 1; i += 2) {
            Tcl_Obj *v = Tcl_ObjGetVar2(in, objv[i + 1], 0, 0);
            if (v) d_poe(dd, objv[i], v); else d_tira(dd, objv[i]);
        }
        Tcl_ObjSetVar2(in, nome, 0, d, 0);
        Tcl_DecrRefCount(d);
    }
    Tcl_SetObjResult(in, res);
    Tcl_DecrRefCount(res);
    return rc;
}

static int cmd_dict(ClientData cd, Tcl_Interp *in, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc < 2) { Tcl_WrongNumArgs(in, 1, objv, "subcommand ?argument ...?"); return TCL_ERROR; }
    int sub;
    if (mos_tcl12x_opcao(in, objv[1], g_sub_dict, 0, &sub) != TCL_OK) return TCL_ERROR;
    switch (sub) {
    case D_CREATE: {
        if (objc & 1) { Tcl_WrongNumArgs(in, 2, objv, "?key value ...?"); return TCL_ERROR; }
        Tcl_Obj *d = Tcl_NewDictObj();
        for (int i = 2; i < objc; i += 2) d_poe((dict_t *)d->internalRep.otherValuePtr, objv[i], objv[i + 1]);
        Tcl_SetObjResult(in, d);
        return TCL_OK;
    }
    case D_GET: {
        if (objc < 3) { Tcl_WrongNumArgs(in, 2, objv, "dictionary ?key ...?"); return TCL_ERROR; }
        if (objc == 3) {
            if (!dict_de(in, objv[2])) return TCL_ERROR;
            Tcl_SetObjResult(in, objv[2]);
            return TCL_OK;
        }
        Tcl_Obj *t = desce(in, objv[2], objc - 4, objv + 3, 0);
        if (!t) return TCL_ERROR;
        Tcl_Obj *v;
        if (Tcl_DictObjGet(in, t, objv[objc - 1], &v) != TCL_OK) return TCL_ERROR;
        if (!v) {
            mos_tcl12x_erro(in, "key \"%s\" not known in dictionary", Tcl_GetString(objv[objc - 1]));
            Tcl_SetErrorCode(in, "TCL", "LOOKUP", "DICT", Tcl_GetString(objv[objc - 1]), (char *)0);
            return TCL_ERROR;
        }
        Tcl_SetObjResult(in, v);
        return TCL_OK;
    }
    case D_EXISTS: {
        if (objc < 4) { Tcl_WrongNumArgs(in, 2, objv, "dictionary key ?key ...?"); return TCL_ERROR; }
        Tcl_Obj *t = objv[2];
        int ok = 1;
        for (int i = 3; i < objc && ok; i++) {
            dict_t *d = dict_de(0, t);
            int j = d ? d_acha(d, objv[i], 0) : -1;
            if (j < 0) ok = 0; else t = d->e[j].v;
        }
        Tcl_SetObjResult(in, Tcl_NewIntObj(ok));
        return TCL_OK;
    }
    case D_SIZE: {
        if (objc != 3) { Tcl_WrongNumArgs(in, 2, objv, "dictionary"); return TCL_ERROR; }
        int n;
        if (Tcl_DictObjSize(in, objv[2], &n) != TCL_OK) return TCL_ERROR;
        Tcl_SetObjResult(in, Tcl_NewIntObj(n));
        return TCL_OK;
    }
    case D_KEYS: case D_VALUES: {
        if (objc != 3 && objc != 4) { Tcl_WrongNumArgs(in, 2, objv, sub == D_KEYS ? "dictionary ?pattern?" : "dictionary ?pattern?"); return TCL_ERROR; }
        dict_t *d = dict_de(in, objv[2]);
        if (!d) return TCL_ERROR;
        const char *pat = objc == 4 ? Tcl_GetString(objv[3]) : 0;
        Tcl_Obj *r = Tcl_NewListObj(0, 0);
        for (int i = 0; i < d->nusados; i++) {
            if (!d->e[i].k) continue;
            Tcl_Obj *x = sub == D_KEYS ? d->e[i].k : d->e[i].v;
            if (!pat || Tcl_StringMatch(Tcl_GetString(x), pat)) Tcl_ListObjAppendElement(0, r, x);
        }
        Tcl_SetObjResult(in, r);
        return TCL_OK;
    }
    case D_INFO: {
        if (objc != 3) { Tcl_WrongNumArgs(in, 2, objv, "dictionary"); return TCL_ERROR; }
        dict_t *d = dict_de(in, objv[2]);
        if (!d) return TCL_ERROR;
        int usados = 0, maior = 0, corrida = 0;
        for (int i = 0; i < d->nidx; i++) {
            if (d->idx[i] > 0) { usados++; corrida++; if (corrida > maior) maior = corrida; } else corrida = 0;
        }
        Tcl_SetObjResult(in, Tcl_ObjPrintf("%d entries in table, %d buckets\nnumber of buckets in use: %d\nlongest probe sequence: %d",
                                           d->nvivos, d->nidx, usados, maior));
        return TCL_OK;
    }
    case D_MERGE: {
        if (objc == 2) { Tcl_SetObjResult(in, Tcl_NewDictObj()); return TCL_OK; }
        if (!dict_de(in, objv[2])) return TCL_ERROR;
        if (objc == 3) { Tcl_SetObjResult(in, objv[2]); return TCL_OK; }
        Tcl_Obj *r = Tcl_DuplicateObj(objv[2]);
        for (int k = 3; k < objc; k++) {
            dict_t *d = dict_de(in, objv[k]);
            if (!d) { solta_se_livre(r); return TCL_ERROR; }
            for (int i = 0; i < d->nusados; i++)
                if (d->e[i].k) Tcl_DictObjPut(0, r, d->e[i].k, d->e[i].v);
        }
        Tcl_SetObjResult(in, r);
        return TCL_OK;
    }
    case D_REMOVE: case D_REPLACE: {
        if (objc < 3 || (sub == D_REPLACE && !(objc & 1))) {
            Tcl_WrongNumArgs(in, 2, objv, sub == D_REMOVE ? "dictionary ?key ...?" : "dictionary ?key value ...?");
            return TCL_ERROR;
        }
        if (!dict_de(in, objv[2])) return TCL_ERROR;
        Tcl_Obj *r = Tcl_IsShared(objv[2]) ? Tcl_DuplicateObj(objv[2]) : objv[2];
        if (sub == D_REMOVE) for (int i = 3; i < objc; i++) Tcl_DictObjRemove(0, r, objv[i]);
        else for (int i = 3; i < objc; i += 2) Tcl_DictObjPut(0, r, objv[i], objv[i + 1]);
        Tcl_SetObjResult(in, r);
        return TCL_OK;
    }
    case D_FILTER: {
        static const char *const tipos[] = {"key", "script", "value", 0};
        if (objc < 4) { Tcl_WrongNumArgs(in, 2, objv, "dictionary filterType ?arg ...?"); return TCL_ERROR; }
        int t;
        if (mos_tcl12x_opcao(in, objv[3], tipos, "filterType", &t) != TCL_OK) return TCL_ERROR;
        if (t != 1 && objc < 5) { Tcl_WrongNumArgs(in, 2, objv, t == 0 ? "dictionary key ?pattern ...?" : "dictionary value ?pattern ...?"); return TCL_ERROR; }
        if (t == 1 && objc != 6) { Tcl_WrongNumArgs(in, 2, objv, "dictionary script {keyVarName valueVarName} filterScript"); return TCL_ERROR; }
        Tcl_Obj **pv;
        int np;
        if (pares(in, objv[2], &pv, &np) != TCL_OK) return TCL_ERROR;
        Tcl_Obj *r = Tcl_NewDictObj();
        Tcl_IncrRefCount(r);
        int rc = TCL_OK;
        if (t != 1) {
            for (int i = 0; i < np; i += 2) {
                const char *x = Tcl_GetString(pv[i + (t == 2)]);
                for (int k = 4; k < objc; k++)
                    if (Tcl_StringMatch(x, Tcl_GetString(objv[k]))) { Tcl_DictObjPut(0, r, pv[i], pv[i + 1]); break; }
            }
        } else {
            int nv;
            Tcl_Obj **vv;
            if (Tcl_ListObjGetElements(in, objv[4], &nv, &vv) != TCL_OK || nv != 2) {
                mos_tcl12x_erro(in, "must have exactly two variable names");
                rc = TCL_ERROR;
            }
            for (int i = 0; rc == TCL_OK && i < np; i += 2) {
                if (!Tcl_ObjSetVar2(in, vv[0], 0, pv[i], TCL_LEAVE_ERR_MSG) || !Tcl_ObjSetVar2(in, vv[1], 0, pv[i + 1], TCL_LEAVE_ERR_MSG)) { rc = TCL_ERROR; break; }
                rc = Tcl_EvalObjEx(in, objv[5], 0);
                if (rc == TCL_BREAK) { rc = TCL_OK; break; }
                if (rc == TCL_CONTINUE) { rc = TCL_OK; continue; }
                if (rc != TCL_OK) break;
                int b;
                if (!mos_tcl12x_booleano(Tcl_GetObjResult(in), &b)) {
                    mos_tcl12x_erro(in, "expected boolean value but got \"%s\"", Tcl_GetString(Tcl_GetObjResult(in)));
                    rc = TCL_ERROR;
                    break;
                }
                if (b) Tcl_DictObjPut(0, r, pv[i], pv[i + 1]);
            }
        }
        solta_pares(pv, np);
        if (rc == TCL_OK) Tcl_SetObjResult(in, r);
        Tcl_DecrRefCount(r);
        return rc;
    }
    case D_FOR: {
        if (objc != 5) { Tcl_WrongNumArgs(in, 2, objv, "{keyVar valueVar} dictionary script"); return TCL_ERROR; }
        int nv;
        Tcl_Obj **vv;
        if (Tcl_ListObjGetElements(in, objv[2], &nv, &vv) != TCL_OK || nv != 2) {
            mos_tcl12x_erro(in, "must have exactly two variable names");
            return TCL_ERROR;
        }
        Tcl_Obj *kv = vv[0], *vvv = vv[1];
        Tcl_IncrRefCount(kv); Tcl_IncrRefCount(vvv);
        Tcl_Obj **pv;
        int np, rc = TCL_OK;
        if (pares(in, objv[3], &pv, &np) != TCL_OK) { Tcl_DecrRefCount(kv); Tcl_DecrRefCount(vvv); return TCL_ERROR; }
        Tcl_Obj *corpo = objv[4];
        Tcl_IncrRefCount(corpo);
        for (int i = 0; i < np; i += 2) {
            if (!Tcl_ObjSetVar2(in, kv, 0, pv[i], TCL_LEAVE_ERR_MSG) || !Tcl_ObjSetVar2(in, vvv, 0, pv[i + 1], TCL_LEAVE_ERR_MSG)) { rc = TCL_ERROR; break; }
            int parar;
            rc = corpo_laco(in, corpo, &parar, "dict for");
            if (parar) break;
        }
        Tcl_DecrRefCount(corpo);
        solta_pares(pv, np);
        Tcl_DecrRefCount(kv); Tcl_DecrRefCount(vvv);
        if (rc == TCL_OK) Tcl_ResetResult(in);
        return rc;
    }
    case D_SET: {
        if (objc < 5) { Tcl_WrongNumArgs(in, 2, objv, "dictVarName key ?key ...? value"); return TCL_ERROR; }
        Tcl_Obj *d = var_para_mudar(in, objv[2]);
        int rc = Tcl_DictObjPutKeyList(in, d, objc - 4, objv + 3, objv[objc - 1]);   /* d não é compartilhado: muda no lugar */
        if (rc == TCL_OK) rc = grava(in, objv[2], d);
        else solta_se_livre(d);
        return rc;
    }
    case D_UNSET: {
        if (objc < 4) { Tcl_WrongNumArgs(in, 2, objv, "dictVarName key ?key ...?"); return TCL_ERROR; }
        Tcl_Obj *d = var_para_mudar(in, objv[2]);
        int rc = Tcl_DictObjRemoveKeyList(in, d, objc - 3, objv + 3);   /* d não é compartilhado: muda no lugar */
        if (rc == TCL_OK) rc = grava(in, objv[2], d);
        else solta_se_livre(d);
        return rc;
    }
    case D_APPEND: case D_LAPPEND: case D_INCR: {
        if (objc < 4 || (sub == D_INCR && objc > 5)) {
            Tcl_WrongNumArgs(in, 2, objv, sub == D_INCR ? "dictVarName key ?increment?" : sub == D_APPEND ? "dictVarName key ?value ...?" : "dictVarName key ?value ...?");
            return TCL_ERROR;
        }
        Tcl_Obj *d = var_para_mudar(in, objv[2]);
        Tcl_Obj *v;
        int rc = Tcl_DictObjGet(in, d, objv[3], &v);
        if (rc == TCL_OK) {
            Tcl_Obj *nv;
            if (sub == D_INCR) {
                Tcl_Obj *um = objc == 5 ? objv[4] : Tcl_NewIntObj(1);
                Tcl_IncrRefCount(um);
                if (!v) { mos_tcl12x_num n; if (!mos_tcl12x_obj_num(um, &n) || n.k == MOS_N_DBL) { mos_tcl12x_erro(in, "expected integer but got \"%s\"", Tcl_GetString(um)); rc = TCL_ERROR; } else { mos_tcl12x_num_livra(&n); nv = um; } }
                else rc = soma_inteira(in, v, um, &nv);
                if (rc == TCL_OK) rc = Tcl_DictObjPut(in, d, objv[3], nv);
                Tcl_DecrRefCount(um);
            } else {
                nv = !v ? (sub == D_APPEND ? Tcl_NewObj() : Tcl_NewListObj(0, 0)) : Tcl_IsShared(v) ? Tcl_DuplicateObj(v) : v;
                /* nv não é compartilhado (só o dicionário o segura): muda no lugar */
                for (int i = 4; i < objc && rc == TCL_OK; i++) {
                    if (sub == D_APPEND) Tcl_AppendObjToObj(nv, objv[i]);
                    else rc = Tcl_ListObjAppendElement(in, nv, objv[i]);
                }
                if (rc == TCL_OK) { Tcl_InvalidateStringRep(d); d_poe((dict_t *)d->internalRep.otherValuePtr, objv[3], nv); }
                else solta_se_livre(nv);
            }
        }
        if (rc == TCL_OK) rc = grava(in, objv[2], d);
        else solta_se_livre(d);
        return rc;
    }
    case D_WITH: return dict_with(in, objc, objv);
    case D_UPDATE: return dict_update(in, objc, objv);
    }
    return TCL_ERROR;
}
void mos_tcl12x_cmds_dict(Tcl_Interp *interp) {
    mos_tcl12x_tipo_dict();
    Tcl_CreateObjCommand(interp, "dict", cmd_dict, 0, 0);
}
