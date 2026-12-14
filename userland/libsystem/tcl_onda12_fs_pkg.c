/*
 * mOS libSystem — Tcl.framework (Tcl 8.5 do macOS), onda 12: pacotes, load, Tcl_Init e configuração embutida.
 * Código original do mOS (MIT), escrito a partir de tcl.h / tclDecls.h do SDK e do comportamento documentado.
 *   - pacotes por interpretador (vaga MOS_TCL12_VAGA_PKG): provide/require/present com as regras de versão do 8.5
 *     (TIP 268: "min", "min-", "min-max", a/b como -2/-1, -exact), package unknown, prefer stable|latest;
 *   - Tcl_StaticPackage e o comando load (pacotes estáticos e dylibs, Pkg_Init / Pkg_SafeInit);
 *   - Tcl_Init: tcl_library, tcl_pkgPath e auto_path; lê o init.tcl se houver um, senão usa o script de partida
 *     embutido deste arquivo (unknown, auto_load, auto_execok, tclPkgUnknown, tcl_findLibrary, parray);
 *   - Tcl_RegisterConfig (o comando <pkg>::pkgconfig) e o ::tcl::pkgconfig do próprio mOS;
 *   - Tcl_MacOSXOpen(Versioned)BundleResources: procura o framework pelo CFBundleIdentifier do Info.plist;
 *   - Tcl_SetMainLoop.
 */
#include "tcl_onda12_fs_int.h"

/* ================================================================ versões */
/* componentes de uma versão; 'a' vira -2 e 'b' vira -1, como no Tcl 8.5. Devolve 0 se a versão é inválida. */
static int versao_partes(const char *v, int *p, int max, int *n) {
    int k = 0;
    const char *s = v;
    if (!*s || !(*s >= '0' && *s <= '9')) return 0;
    while (*s) {
        if (*s >= '0' && *s <= '9') {
            long x = 0;
            while (*s >= '0' && *s <= '9') { x = x * 10 + (*s - '0'); if (x > 100000000) x = 100000000; s++; }
            if (k < max) p[k++] = (int)x;
            if (!*s) break;
            if (*s == '.' || *s == 'a' || *s == 'b') {
                if (*s != '.' && k < max) p[k++] = *s == 'a' ? -2 : -1;
                s++;
                if (!(*s >= '0' && *s <= '9')) return 0;
                continue;
            }
            return 0;
        }
        return 0;
    }
    *n = k;
    return 1;
}
static int versao_ok(Tcl_Interp *interp, const char *v) {
    int p[64], n;
    if (versao_partes(v, p, 64, &n)) return 1;
    mos_tcl12f_erro(interp, "expected version number but got \"%s\"", v);
    return 0;
}
/* -1, 0, 1; *maior = 1 se a primeira parte difere */
static int compara_versoes(const char *a, const char *b, int *maior) {
    int pa[64], pb[64], na = 0, nb = 0;
    versao_partes(a, pa, 64, &na);
    versao_partes(b, pb, 64, &nb);
    if (maior) *maior = (na && nb && pa[0] != pb[0]);
    for (int i = 0; i < na && i < nb; i++)
        if (pa[i] != pb[i]) return pa[i] < pb[i] ? -1 : 1;
    if (na == nb) return 0;
    /* a mais longa é a mais nova, salvo quando a parte seguinte é a/b (8.5a1 < 8.5) */
    if (na > nb) return pa[nb] < 0 ? -1 : 1;
    return pb[na] < 0 ? 1 : -1;
}
static int versao_estavel(const char *v) { return !strchr(v, 'a') && !strchr(v, 'b'); }

/* requisito "min", "min-" ou "min-max" válido? */
static int req_ok(Tcl_Interp *interp, const char *r) {
    const char *h = strchr(r, '-');
    if (!h) return versao_ok(interp, r);
    char *min = strdup(r);
    min[h - r] = 0;
    int ok = 1, p[64], n;
    if (!versao_partes(min, p, 64, &n)) ok = 0;
    if (ok && h[1] && !versao_partes(h + 1, p, 64, &n)) ok = 0;
    if (ok && strchr(h + 1, '-')) ok = 0;
    free(min);
    if (!ok) mos_tcl12f_erro(interp, "expected versionMin-versionMax but got \"%s\"", r);
    return ok;
}
static int satisfaz_um(const char *v, const char *r) {
    const char *h = strchr(r, '-');
    int maior;
    if (!h) {
        int c = compara_versoes(r, v, &maior);
        return c <= 0 && !maior;
    }
    char *min = strdup(r);
    min[h - r] = 0;
    int ok;
    if (compara_versoes(min, v, 0) > 0) ok = 0;
    else if (!h[1]) ok = 1;
    else {
        int cm = compara_versoes(min, h + 1, 0);
        if (cm == 0) ok = compara_versoes(v, min, 0) == 0;
        else ok = compara_versoes(v, h + 1, 0) < 0;
    }
    free(min);
    return ok;
}
static int satisfaz(const char *v, int nr, Tcl_Obj *const rs[]) {
    if (nr == 0) return 1;
    for (int i = 0; i < nr; i++) if (satisfaz_um(v, Tcl_GetString(rs[i]))) return 1;
    return 0;
}

/* ================================================================ estado dos pacotes */
typedef struct Disp { char *versao; Tcl_Obj *script; struct Disp *prox; } Disp;
typedef struct {
    char *versao;               /* fornecida (NULL se não) */
    ClientData cd;
    Disp *disp;                 /* package ifneeded */
} Pacote;
typedef struct {
    Tcl_HashTable pacotes;
    Tcl_Obj *desconhecido;      /* package unknown */
    int prefere_ultima;
    struct Carregado *carregados;
} EstadoPkg;
typedef struct Carregado {
    char *arquivo, *prefixo;
    struct Carregado *prox;
} Carregado;

static void livra_pacote(Pacote *p) {
    free(p->versao);
    for (Disp *d = p->disp, *n; d; d = n) {
        n = d->prox;
        free(d->versao);
        Tcl_DecrRefCount(d->script);
        free(d);
    }
    free(p);
}
static void livra_estado_pkg(ClientData cd, Tcl_Interp *interp) {
    EstadoPkg *e = (EstadoPkg *)cd;
    void **v = mos_tcl12_vaga(interp, MOS_TCL12_VAGA_PKG);
    if (v && *v == e) *v = 0;
    Tcl_HashSearch b;
    for (Tcl_HashEntry *h = Tcl_FirstHashEntry(&e->pacotes, &b); h; h = Tcl_NextHashEntry(&b))
        livra_pacote((Pacote *)Tcl_GetHashValue(h));
    Tcl_DeleteHashTable(&e->pacotes);
    if (e->desconhecido) Tcl_DecrRefCount(e->desconhecido);
    for (Carregado *c = e->carregados, *n; c; c = n) { n = c->prox; free(c->arquivo); free(c->prefixo); free(c); }
    free(e);
}
static EstadoPkg *estado_pkg(Tcl_Interp *interp) {
    void **v = mos_tcl12_vaga(interp, MOS_TCL12_VAGA_PKG);
    if (!v) return 0;
    if (!*v) {
        EstadoPkg *e = calloc(1, sizeof *e);
        Tcl_InitHashTable(&e->pacotes, TCL_STRING_KEYS);
        const char *pl = getenv("TCL_PKG_PREFER_LATEST");
        e->prefere_ultima = pl != 0;
        *v = e;
        Tcl_CallWhenDeleted(interp, livra_estado_pkg, e);
    }
    return (EstadoPkg *)*v;
}
static Pacote *pacote(EstadoPkg *e, const char *nome, int cria) {
    Tcl_HashEntry *h;
    if (!cria) {
        h = Tcl_FindHashEntry(&e->pacotes, nome);
        return h ? (Pacote *)Tcl_GetHashValue(h) : 0;
    }
    int novo;
    h = Tcl_CreateHashEntry(&e->pacotes, nome, &novo);
    if (novo) Tcl_SetHashValue(h, calloc(1, sizeof(Pacote)));
    return (Pacote *)Tcl_GetHashValue(h);
}

/* ================================================================ API pública */
int Tcl_PkgProvideEx(Tcl_Interp *interp, const char *nome, const char *versao, ClientData cd) {
    EstadoPkg *e = estado_pkg(interp);
    if (!e || !nome || !versao) return TCL_ERROR;
    Pacote *p = pacote(e, nome, 1);
    if (!p->versao) {
        p->versao = strdup(versao);
        p->cd = cd;
        return TCL_OK;
    }
    if (compara_versoes(p->versao, versao, 0) == 0) {
        if (cd) p->cd = cd;
        return TCL_OK;
    }
    mos_tcl12f_erro(interp, "conflicting versions provided for package \"%s\": %s, then %s", nome, p->versao, versao);
    return TCL_ERROR;
}
int Tcl_PkgProvide(Tcl_Interp *interp, const char *nome, const char *versao) {
    return Tcl_PkgProvideEx(interp, nome, versao, 0);
}

static void msg_reqs(Tcl_Obj *r, int nr, Tcl_Obj *const rs[]) {
    for (int i = 0; i < nr; i++) Tcl_AppendStringsToObj(r, " ", Tcl_GetString(rs[i]), (char *)0);
}
static void erro_conflito(Tcl_Interp *interp, const char *nome, const char *tem, int nr, Tcl_Obj *const rs[]) {
    Tcl_Obj *r = Tcl_NewObj();
    Tcl_AppendStringsToObj(r, "version conflict for package \"", nome, "\": have ", tem, ", need", (char *)0);
    if (nr > 1) Tcl_AppendToObj(r, " one of:", -1);
    msg_reqs(r, nr, rs);
    Tcl_SetObjResult(interp, r);
}

/* escolhe o ifneeded que mais convém */
static Disp *escolhe(EstadoPkg *e, Pacote *p, int nr, Tcl_Obj *const rs[]) {
    Disp *melhor = 0, *melhor_est = 0;
    for (Disp *d = p->disp; d; d = d->prox) {
        if (!satisfaz(d->versao, nr, rs)) continue;
        if (!melhor || compara_versoes(d->versao, melhor->versao, 0) > 0) melhor = d;
        if (versao_estavel(d->versao) && (!melhor_est || compara_versoes(d->versao, melhor_est->versao, 0) > 0))
            melhor_est = d;
    }
    if (!e->prefere_ultima && melhor_est) return melhor_est;
    return melhor;
}

int Tcl_PkgRequireProc(Tcl_Interp *interp, const char *nome, int nr, Tcl_Obj *const rs[], ClientData *cdp) {
    EstadoPkg *e = estado_pkg(interp);
    if (!e) return TCL_ERROR;
    for (int i = 0; i < nr; i++) if (!req_ok(interp, Tcl_GetString(rs[i]))) return TCL_ERROR;
    for (int volta = 0; volta < 2; volta++) {
        Pacote *p = pacote(e, nome, 0);
        if (p && p->versao) break;
        Disp *d = p ? escolhe(e, p, nr, rs) : 0;
        if (d) {
            /* o script pode mexer na lista de ifneeded: guarda o que precisa antes */
            char *v = strdup(d->versao);
            Tcl_Obj *sc = d->script;
            Tcl_IncrRefCount(sc);
            int r = Tcl_EvalObjEx(interp, sc, TCL_EVAL_GLOBAL);
            Tcl_DecrRefCount(sc);
            p = pacote(e, nome, 1);
            if (r == TCL_OK) {
                if (!p->versao) {
                    Tcl_Obj *m = Tcl_NewObj();
                    Tcl_AppendStringsToObj(m, "attempt to provide package ", nome, " ", v,
                                           " failed: no version of package ", nome, " provided", (char *)0);
                    Tcl_SetObjResult(interp, m);
                    r = TCL_ERROR;
                } else if (compara_versoes(p->versao, v, 0) != 0) {
                    Tcl_Obj *m = Tcl_NewObj();
                    Tcl_AppendStringsToObj(m, "attempt to provide package ", nome, " ", v, " failed: package ", nome,
                                           " ", p->versao, " provided instead", (char *)0);
                    Tcl_SetObjResult(interp, m);
                    r = TCL_ERROR;
                } else Tcl_ResetResult(interp);
            } else if (r != TCL_ERROR) {
                Tcl_Obj *m = Tcl_NewObj();
                Tcl_AppendStringsToObj(m, "attempt to provide package ", nome, " ", v, " failed: bad return code: ",
                                       (char *)0);
                Tcl_AppendObjToObj(m, Tcl_NewIntObj(r));
                Tcl_SetObjResult(interp, m);
                r = TCL_ERROR;
            }
            if (r == TCL_ERROR) {
                char b[300];
                snprintf(b, sizeof b, "\n    (\"package ifneeded %.100s %.50s\" script)", nome, v);
                Tcl_AddErrorInfo(interp, b);
                if (p->versao && compara_versoes(p->versao, v, 0) != 0) { free(p->versao); p->versao = 0; }
                free(v);
                return TCL_ERROR;
            }
            free(v);
            break;
        }
        if (volta == 1 || !e->desconhecido) break;
        /* package unknown name ?req...? */
        Tcl_Obj *cmd = Tcl_DuplicateObj(e->desconhecido);
        Tcl_IncrRefCount(cmd);
        Tcl_ListObjAppendElement(interp, cmd, Tcl_NewStringObj(nome, -1));
        for (int i = 0; i < nr; i++) Tcl_ListObjAppendElement(interp, cmd, rs[i]);
        int r = Tcl_EvalObjEx(interp, cmd, TCL_EVAL_GLOBAL);
        Tcl_DecrRefCount(cmd);
        if (r == TCL_ERROR) {
            Tcl_AddErrorInfo(interp, "\n    (\"package unknown\" script)");
            return TCL_ERROR;
        }
        Tcl_ResetResult(interp);
    }
    Pacote *p = pacote(e, nome, 0);
    if (!p || !p->versao) {
        Tcl_Obj *m = Tcl_NewObj();
        Tcl_AppendStringsToObj(m, "can't find package ", nome, (char *)0);
        msg_reqs(m, nr, rs);
        Tcl_SetObjResult(interp, m);
        Tcl_SetErrorCode(interp, "TCL", "PACKAGE", "UNFOUND", (char *)0);
        return TCL_ERROR;
    }
    if (!satisfaz(p->versao, nr, rs)) {
        erro_conflito(interp, nome, p->versao, nr, rs);
        Tcl_SetErrorCode(interp, "TCL", "PACKAGE", "VERSIONCONFLICT", (char *)0);
        return TCL_ERROR;
    }
    if (cdp) *cdp = p->cd;
    Tcl_SetObjResult(interp, Tcl_NewStringObj(p->versao, -1));
    return TCL_OK;
}

/* requisito do -exact: "v-v'" onde v' é v com a última parte + 1 (1.2 -> 1.2-1.3), como no Tcl */
static Tcl_Obj *req_exato(const char *v) {
    Tcl_Obj *r = Tcl_NewStringObj(v, -1);
    Tcl_AppendToObj(r, "-", 1);
    size_t n = strlen(v);
    size_t i = n;
    while (i > 0 && v[i - 1] >= '0' && v[i - 1] <= '9') i--;
    Tcl_AppendToObj(r, v, (int)i);
    long ult = strtol(v + i, 0, 10) + 1;
    Tcl_AppendObjToObj(r, Tcl_NewLongObj(ult));
    return r;
}
const char *Tcl_PkgRequireEx(Tcl_Interp *interp, const char *nome, const char *versao, int exato, ClientData *cdp) {
    Tcl_Obj *r = 0;
    int nr = 0;
    if (versao) {
        if (!versao_ok(interp, versao)) return 0;
        r = exato ? req_exato(versao) : Tcl_NewStringObj(versao, -1);
        Tcl_IncrRefCount(r);
        nr = 1;
    }
    int c = Tcl_PkgRequireProc(interp, nome, nr, nr ? &r : 0, cdp);
    if (r) Tcl_DecrRefCount(r);
    if (c != TCL_OK) return 0;
    Pacote *p = pacote(estado_pkg(interp), nome, 0);
    return p ? p->versao : 0;
}
const char *Tcl_PkgRequire(Tcl_Interp *interp, const char *nome, const char *versao, int exato) {
    return Tcl_PkgRequireEx(interp, nome, versao, exato, 0);
}
const char *Tcl_PkgPresentEx(Tcl_Interp *interp, const char *nome, const char *versao, int exato, ClientData *cdp) {
    EstadoPkg *e = estado_pkg(interp);
    if (!e) return 0;
    Pacote *p = pacote(e, nome, 0);
    if (!p || !p->versao) {
        if (versao) mos_tcl12f_erro(interp, "package %s %s is not present", nome, versao);
        else mos_tcl12f_erro(interp, "package %s is not present", nome);
        return 0;
    }
    if (versao) {
        if (!versao_ok(interp, versao)) return 0;
        Tcl_Obj *r = exato ? req_exato(versao) : Tcl_NewStringObj(versao, -1);
        Tcl_IncrRefCount(r);
        int ok = satisfaz(p->versao, 1, &r);
        if (!ok) erro_conflito(interp, nome, p->versao, 1, &r);
        Tcl_DecrRefCount(r);
        if (!ok) return 0;
    }
    if (cdp) *cdp = p->cd;
    return p->versao;
}
const char *Tcl_PkgPresent(Tcl_Interp *interp, const char *nome, const char *versao, int exato) {
    return Tcl_PkgPresentEx(interp, nome, versao, exato, 0);
}

/* ================================================================ o comando package */
static int cmd_package(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    static const char *const subs[] = {"forget", "ifneeded", "names", "prefer", "present", "provide", "require",
                                       "unknown", "vcompare", "versions", "vsatisfies", 0};
    enum { FORGET, IFNEEDED, NAMES, PREFER, PRESENT, PROVIDE, REQUIRE, UNKNOWN, VCOMPARE, VERSIONS, VSATISFIES };
    if (objc < 2) { Tcl_WrongNumArgs(interp, 1, objv, "option ?arg arg ...?"); return TCL_ERROR; }
    int sub;
    if (mos_tcl12f_indice(interp, objv[1], subs, "option", 0, &sub) != TCL_OK) return TCL_ERROR;
    EstadoPkg *e = estado_pkg(interp);
    if (!e) return TCL_ERROR;
    switch (sub) {
    case FORGET:
        for (int i = 2; i < objc; i++) {
            Tcl_HashEntry *h = Tcl_FindHashEntry(&e->pacotes, Tcl_GetString(objv[i]));
            if (!h) continue;
            livra_pacote((Pacote *)Tcl_GetHashValue(h));
            Tcl_DeleteHashEntry(h);
        }
        return TCL_OK;
    case IFNEEDED: {
        if (objc < 4 || objc > 5) { Tcl_WrongNumArgs(interp, 2, objv, "package version ?script?"); return TCL_ERROR; }
        const char *v = Tcl_GetString(objv[3]);
        if (!versao_ok(interp, v)) return TCL_ERROR;
        Pacote *p = pacote(e, Tcl_GetString(objv[2]), objc == 5);
        if (!p) return TCL_OK;
        Disp **pp = &p->disp;
        for (; *pp; pp = &(*pp)->prox) if (compara_versoes((*pp)->versao, v, 0) == 0) break;
        if (objc == 4) {
            if (*pp) Tcl_SetObjResult(interp, (*pp)->script);
            return TCL_OK;
        }
        if (!*pp) {
            *pp = calloc(1, sizeof(Disp));
            (*pp)->versao = strdup(v);
        } else Tcl_DecrRefCount((*pp)->script);
        (*pp)->script = objv[4];
        Tcl_IncrRefCount(objv[4]);
        return TCL_OK;
    }
    case NAMES: {
        if (objc != 2) { Tcl_WrongNumArgs(interp, 2, objv, 0); return TCL_ERROR; }
        Tcl_Obj *r = Tcl_NewListObj(0, 0);
        Tcl_HashSearch b;
        for (Tcl_HashEntry *h = Tcl_FirstHashEntry(&e->pacotes, &b); h; h = Tcl_NextHashEntry(&b)) {
            Pacote *p = (Pacote *)Tcl_GetHashValue(h);
            if (p->versao || p->disp)
                Tcl_ListObjAppendElement(0, r, Tcl_NewStringObj(Tcl_GetHashKey(&e->pacotes, h), -1));
        }
        Tcl_SetObjResult(interp, r);
        return TCL_OK;
    }
    case PREFER: {
        static const char *const pref[] = {"latest", "stable", 0};
        if (objc > 3) { Tcl_WrongNumArgs(interp, 2, objv, "?latest|stable?"); return TCL_ERROR; }
        if (objc == 3) {
            int i;
            if (mos_tcl12f_indice(interp, objv[2], pref, "preference", 0, &i) != TCL_OK) return TCL_ERROR;
            if (i == 0) e->prefere_ultima = 1;     /* uma vez latest, não volta a stable (como no Tcl) */
        }
        Tcl_SetObjResult(interp, Tcl_NewStringObj(e->prefere_ultima ? "latest" : "stable", -1));
        return TCL_OK;
    }
    case PRESENT: {
        int i = 2, exato = 0;
        if (objc > 2 && !strcmp(Tcl_GetString(objv[2]), "-exact")) { exato = 1; i++; }
        if (objc - i < 1 || (exato && objc - i != 2)) {
            Tcl_WrongNumArgs(interp, 2, objv, "?-exact? package ?requirement...?");
            return TCL_ERROR;
        }
        const char *nome = Tcl_GetString(objv[i]);
        Pacote *p = pacote(e, nome, 0);
        if (!p || !p->versao) {
            Tcl_Obj *m = Tcl_NewObj();
            Tcl_AppendStringsToObj(m, "package ", nome, (char *)0);
            msg_reqs(m, objc - i - 1, objv + i + 1);
            Tcl_AppendToObj(m, " is not present", -1);
            Tcl_SetObjResult(interp, m);
            return TCL_ERROR;
        }
        int nr = objc - i - 1;
        Tcl_Obj *ex = 0;
        Tcl_Obj *const *rs = objv + i + 1;
        if (exato) { ex = req_exato(Tcl_GetString(objv[i + 1])); Tcl_IncrRefCount(ex); rs = &ex; }
        for (int k = 0; k < nr; k++) if (!req_ok(interp, Tcl_GetString(rs[k]))) { if (ex) Tcl_DecrRefCount(ex); return TCL_ERROR; }
        int ok = satisfaz(p->versao, nr, rs);
        if (!ok) erro_conflito(interp, nome, p->versao, nr, rs);
        if (ex) Tcl_DecrRefCount(ex);
        if (!ok) return TCL_ERROR;
        Tcl_SetObjResult(interp, Tcl_NewStringObj(p->versao, -1));
        return TCL_OK;
    }
    case PROVIDE: {
        if (objc != 3 && objc != 4) { Tcl_WrongNumArgs(interp, 2, objv, "package ?version?"); return TCL_ERROR; }
        const char *nome = Tcl_GetString(objv[2]);
        if (objc == 3) {
            Pacote *p = pacote(e, nome, 0);
            if (p && p->versao) Tcl_SetObjResult(interp, Tcl_NewStringObj(p->versao, -1));
            return TCL_OK;
        }
        const char *v = Tcl_GetString(objv[3]);
        if (!versao_ok(interp, v)) return TCL_ERROR;
        return Tcl_PkgProvideEx(interp, nome, v, 0);
    }
    case REQUIRE: {
        int i = 2, exato = 0;
        if (objc > 2 && !strcmp(Tcl_GetString(objv[2]), "-exact")) { exato = 1; i++; }
        if (objc - i < 1 || (exato && objc - i != 2)) {
            Tcl_WrongNumArgs(interp, 2, objv, "?-exact? package ?requirement...?");
            return TCL_ERROR;
        }
        const char *nome = Tcl_GetString(objv[i]);
        if (exato) {
            const char *v = Tcl_GetString(objv[i + 1]);
            if (!versao_ok(interp, v)) return TCL_ERROR;
            Tcl_Obj *ex = req_exato(v);
            Tcl_IncrRefCount(ex);
            int r = Tcl_PkgRequireProc(interp, nome, 1, &ex, 0);
            Tcl_DecrRefCount(ex);
            return r;
        }
        return Tcl_PkgRequireProc(interp, nome, objc - i - 1, objv + i + 1, 0);
    }
    case UNKNOWN:
        if (objc > 3) { Tcl_WrongNumArgs(interp, 2, objv, "?command?"); return TCL_ERROR; }
        if (objc == 2) {
            if (e->desconhecido) Tcl_SetObjResult(interp, e->desconhecido);
            return TCL_OK;
        }
        if (e->desconhecido) Tcl_DecrRefCount(e->desconhecido);
        e->desconhecido = 0;
        if (*Tcl_GetString(objv[2])) { e->desconhecido = objv[2]; Tcl_IncrRefCount(objv[2]); }
        return TCL_OK;
    case VCOMPARE: {
        if (objc != 4) { Tcl_WrongNumArgs(interp, 2, objv, "version1 version2"); return TCL_ERROR; }
        const char *a = Tcl_GetString(objv[2]), *b = Tcl_GetString(objv[3]);
        if (!versao_ok(interp, a) || !versao_ok(interp, b)) return TCL_ERROR;
        Tcl_SetObjResult(interp, Tcl_NewIntObj(compara_versoes(a, b, 0)));
        return TCL_OK;
    }
    case VERSIONS: {
        if (objc != 3) { Tcl_WrongNumArgs(interp, 2, objv, "package"); return TCL_ERROR; }
        Tcl_Obj *r = Tcl_NewListObj(0, 0);
        Pacote *p = pacote(e, Tcl_GetString(objv[2]), 0);
        if (p) for (Disp *d = p->disp; d; d = d->prox) Tcl_ListObjAppendElement(0, r, Tcl_NewStringObj(d->versao, -1));
        Tcl_SetObjResult(interp, r);
        return TCL_OK;
    }
    case VSATISFIES: {
        if (objc < 4) { Tcl_WrongNumArgs(interp, 2, objv, "version requirement requirement..."); return TCL_ERROR; }
        const char *v = Tcl_GetString(objv[2]);
        if (!versao_ok(interp, v)) return TCL_ERROR;
        for (int i = 3; i < objc; i++) if (!req_ok(interp, Tcl_GetString(objv[i]))) return TCL_ERROR;
        Tcl_SetObjResult(interp, Tcl_NewBooleanObj(satisfaz(v, objc - 3, objv + 3)));
        return TCL_OK;
    }
    }
    return TCL_ERROR;
}

/* ================================================================ pacotes estáticos e load */
typedef struct Estatico {
    char *prefixo;
    Tcl_PackageInitProc *init, *init_seguro;
    struct Estatico *prox;
} Estatico;
static Estatico *g_estaticos;
static Tcl_Mutex g_mest;

typedef struct Biblioteca {                         /* dylibs carregadas no processo, por caminho normalizado */
    char *arquivo, *prefixo;
    Tcl_PackageInitProc *init, *init_seguro;
    Tcl_LoadHandle h;
    Tcl_FSUnloadFileProc *desc;
    struct Biblioteca *prox;
} Biblioteca;
static Biblioteca *g_bibs;

static void marca_carregado(Tcl_Interp *interp, const char *arq, const char *pre) {
    EstadoPkg *e = estado_pkg(interp);
    if (!e) return;
    for (Carregado *c = e->carregados; c; c = c->prox)
        if (!strcmp(c->arquivo, arq) && !strcmp(c->prefixo, pre)) return;
    Carregado *c = malloc(sizeof *c);
    c->arquivo = strdup(arq);
    c->prefixo = strdup(pre);
    c->prox = e->carregados;
    e->carregados = c;
}
static int ja_carregado(Tcl_Interp *interp, const char *arq, const char *pre) {
    EstadoPkg *e = estado_pkg(interp);
    if (!e) return 0;
    for (Carregado *c = e->carregados; c; c = c->prox)
        if (!strcmp(c->arquivo, arq) && (!pre || !strcasecmp(c->prefixo, pre))) return 1;
    return 0;
}

void Tcl_StaticPackage(Tcl_Interp *interp, const char *prefixo, Tcl_PackageInitProc *init, Tcl_PackageInitProc *seguro) {
    if (!prefixo) return;
    Tcl_MutexLock(&g_mest);
    Estatico *s = 0;
    for (s = g_estaticos; s; s = s->prox) if (s->init == init && s->init_seguro == seguro && !strcmp(s->prefixo, prefixo)) break;
    if (!s) {
        s = malloc(sizeof *s);
        s->prefixo = strdup(prefixo);
        s->init = init;
        s->init_seguro = seguro;
        s->prox = g_estaticos;
        g_estaticos = s;
    }
    Tcl_MutexUnlock(&g_mest);
    if (interp) marca_carregado(interp, "", prefixo);     /* já inicializado neste interp pelo chamador */
}

/* "libfoo1.2.dylib" -> "Foo" */
static void prefixo_de_arquivo(const char *arq, char *out, size_t cap) {
    const char *t = strrchr(arq, '/');
    t = t ? t + 1 : arq;
    if (!strncmp(t, "lib", 3)) t += 3;
    size_t k = 0;
    while (*t && k + 1 < cap) {
        char c = *t;
        if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || c == '_')) break;
        out[k++] = c;
        t++;
    }
    out[k] = 0;
}
static void normaliza_prefixo(const char *in, char *out, size_t cap) {
    size_t k = 0;
    for (; in[k] && k + 1 < cap; k++) {
        char c = in[k];
        if (k == 0 && c >= 'a' && c <= 'z') c = (char)(c - 32);
        else if (k > 0 && c >= 'A' && c <= 'Z') c = (char)(c + 32);
        out[k] = c;
    }
    out[k] = 0;
}

static int cmd_load(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc < 2 || objc > 4) { Tcl_WrongNumArgs(interp, 1, objv, "fileName ?packageName? ?interp?"); return TCL_ERROR; }
    Tcl_Interp *alvo = interp;
    if (objc == 4) {
        alvo = Tcl_GetSlave(interp, Tcl_GetString(objv[3]));
        if (!alvo) return TCL_ERROR;
    }
    const char *arq = Tcl_GetString(objv[1]);
    const char *pkg = objc >= 3 ? Tcl_GetString(objv[2]) : "";
    if (!*arq && !*pkg) {
        mos_tcl12f_erro(interp, "must specify either file name or package name");
        return TCL_ERROR;
    }
    char pre[128];
    Tcl_PackageInitProc *init = 0, *seguro = 0;
    char *chave_arq = 0;
    if (!*arq) {                                       /* pacote estático */
        Estatico *s;
        Tcl_MutexLock(&g_mest);
        for (s = g_estaticos; s; s = s->prox) if (!strcasecmp(s->prefixo, pkg)) break;
        Tcl_MutexUnlock(&g_mest);
        if (!s) {
            mos_tcl12f_erro(interp, "package \"%s\" isn't loaded statically", pkg);
            return TCL_ERROR;
        }
        snprintf(pre, sizeof pre, "%s", s->prefixo);
        init = s->init;
        seguro = s->init_seguro;
        chave_arq = strdup("");
    } else {
        Tcl_Obj *n = Tcl_FSGetNormalizedPath(interp, objv[1]);
        if (!n) return TCL_ERROR;
        chave_arq = strdup(Tcl_GetString(n));
        char bruto[128];
        if (*pkg) snprintf(bruto, sizeof bruto, "%s", pkg);
        else prefixo_de_arquivo(arq, bruto, sizeof bruto);
        if (!*bruto) {
            mos_tcl12f_erro(interp, "couldn't figure out package name for %s", arq);
            free(chave_arq);
            return TCL_ERROR;
        }
        normaliza_prefixo(bruto, pre, sizeof pre);
        Biblioteca *b;
        Tcl_MutexLock(&g_mest);
        for (b = g_bibs; b; b = b->prox) if (!strcmp(b->arquivo, chave_arq) && !strcmp(b->prefixo, pre)) break;
        Tcl_MutexUnlock(&g_mest);
        if (!b) {
            char s1[160], s2[160];
            snprintf(s1, sizeof s1, "%s_Init", pre);
            snprintf(s2, sizeof s2, "%s_SafeInit", pre);
            Tcl_LoadHandle h = 0;
            Tcl_FSUnloadFileProc *desc = 0;
            if (Tcl_FSLoadFile(interp, objv[1], s1, s2, &init, &seguro, &h, &desc) != TCL_OK) { free(chave_arq); return TCL_ERROR; }
            if (!init) {
                mos_tcl12f_erro(interp, "couldn't find procedure %s", s1);
                if (desc) desc(h);
                free(chave_arq);
                return TCL_ERROR;
            }
            b = malloc(sizeof *b);
            b->arquivo = strdup(chave_arq);
            b->prefixo = strdup(pre);
            b->init = init;
            b->init_seguro = seguro;
            b->h = h;
            b->desc = desc;
            Tcl_MutexLock(&g_mest);
            b->prox = g_bibs;
            g_bibs = b;
            Tcl_MutexUnlock(&g_mest);
        } else { init = b->init; seguro = b->init_seguro; }
    }
    if (ja_carregado(alvo, chave_arq, pre)) { free(chave_arq); return TCL_OK; }
    int r;
    if (Tcl_IsSafe(alvo)) {
        if (!seguro) {
            mos_tcl12f_erro(interp, "can't use package in a safe interpreter: no %s_SafeInit procedure", pre);
            free(chave_arq);
            return TCL_ERROR;
        }
        r = seguro(alvo);
    } else {
        if (!init) {
            mos_tcl12f_erro(interp, "can't attach package to interpreter: no %s_Init procedure", pre);
            free(chave_arq);
            return TCL_ERROR;
        }
        r = init(alvo);
    }
    if (r != TCL_OK) {
        if (alvo != interp) {
            Tcl_SetObjResult(interp, Tcl_GetObjResult(alvo));
            Tcl_ResetResult(alvo);
        }
        free(chave_arq);
        return TCL_ERROR;
    }
    marca_carregado(alvo, chave_arq, pre);
    free(chave_arq);
    if (alvo != interp) Tcl_ResetResult(alvo);
    return TCL_OK;
}

/* ================================================================ Tcl_RegisterConfig */
typedef struct { Tcl_Obj *dict; } Config;     /* lista chave valor */
static void livra_config(ClientData cd) {
    Config *c = (Config *)cd;
    Tcl_DecrRefCount(c->dict);
    free(c);
}
static int cmd_pkgconfig(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    Config *c = (Config *)cd;
    static const char *const subs[] = {"get", "list", 0};
    if (objc < 2) { Tcl_WrongNumArgs(interp, 1, objv, "subcommand ?argument?"); return TCL_ERROR; }
    int s;
    if (mos_tcl12f_indice(interp, objv[1], subs, "subcommand", 0, &s) != TCL_OK) return TCL_ERROR;
    int n;
    Tcl_Obj **e;
    Tcl_ListObjGetElements(0, c->dict, &n, &e);
    if (s == 1) {
        if (objc != 2) { Tcl_WrongNumArgs(interp, 2, objv, 0); return TCL_ERROR; }
        Tcl_Obj *r = Tcl_NewListObj(0, 0);
        for (int i = 0; i + 1 < n; i += 2) Tcl_ListObjAppendElement(0, r, e[i]);
        Tcl_SetObjResult(interp, r);
        return TCL_OK;
    }
    if (objc != 3) { Tcl_WrongNumArgs(interp, 2, objv, "key"); return TCL_ERROR; }
    const char *k = Tcl_GetString(objv[2]);
    for (int i = 0; i + 1 < n; i += 2)
        if (!strcmp(Tcl_GetString(e[i]), k)) { Tcl_SetObjResult(interp, e[i + 1]); return TCL_OK; }
    mos_tcl12f_erro(interp, "key not known");
    return TCL_ERROR;
}
void Tcl_RegisterConfig(Tcl_Interp *interp, const char *pkg, Tcl_Config *cfg, const char *enc) {
    if (!interp || !pkg || !cfg) return;
    Config *c = malloc(sizeof *c);
    c->dict = Tcl_NewListObj(0, 0);
    Tcl_IncrRefCount(c->dict);
    Tcl_Encoding en = enc ? Tcl_GetEncoding(0, enc) : 0;
    for (Tcl_Config *p = cfg; p->key; p++) {
        Tcl_ListObjAppendElement(0, c->dict, Tcl_NewStringObj(p->key, -1));
        const char *v = p->value ? p->value : "";
        if (en) {
            Tcl_DString ds;
            Tcl_ExternalToUtfDString(en, v, -1, &ds);
            Tcl_ListObjAppendElement(0, c->dict, Tcl_NewStringObj(Tcl_DStringValue(&ds), Tcl_DStringLength(&ds)));
            Tcl_DStringFree(&ds);
        } else Tcl_ListObjAppendElement(0, c->dict, Tcl_NewStringObj(v, -1));
    }
    if (en) Tcl_FreeEncoding(en);
    char ns[300], nome[320];
    snprintf(ns, sizeof ns, "::%s", pkg);
    if (!Tcl_FindNamespace(interp, ns, 0, 0)) Tcl_CreateNamespace(interp, ns, 0, 0);
    snprintf(nome, sizeof nome, "::%s::pkgconfig", pkg);
    Tcl_CreateObjCommand(interp, nome, cmd_pkgconfig, c, livra_config);
}

#define MOS_TCL_FW "/System/Library/Frameworks/Tcl.framework/Versions/8.5"
static Tcl_Config g_cfg_tcl[] = {
    {"debug", "0"}, {"threaded", "1"}, {"profiled", "0"}, {"64bit", "1"}, {"optimized", "1"},
    {"mem_debug", "0"}, {"compile_debug", "0"}, {"compile_stats", "0"},
    {"libdir,runtime", MOS_TCL_FW}, {"bindir,runtime", "/usr/bin"},
    {"scriptdir,runtime", MOS_TCL_FW "/Resources/Scripts"}, {"includedir,runtime", MOS_TCL_FW "/Headers"},
    {"docdir,runtime", "/usr/share/man"},
    {"libdir,install", MOS_TCL_FW}, {"bindir,install", "/usr/bin"},
    {"scriptdir,install", MOS_TCL_FW "/Resources/Scripts"}, {"includedir,install", MOS_TCL_FW "/Headers"},
    {"docdir,install", "/usr/share/man"},
    {0, 0},
};

/* ================================================================ Tcl_MacOSXOpen(Versioned)BundleResources */
/* <key>CFBundleIdentifier</key> <string>x</string> num Info.plist em XML */
static int plist_id(const char *arq, char *out, size_t cap) {
    int fd = open(arq, O_RDONLY);
    if (fd < 0) return 0;
    char *b = malloc(65537);
    ssize_t n = read(fd, b, 65536);
    close(fd);
    if (n <= 0) { free(b); return 0; }
    b[n] = 0;
    int ok = 0;
    char *k = strstr(b, "<key>CFBundleIdentifier</key>");
    if (k) {
        char *s = strstr(k, "<string>");
        if (s) {
            s += 8;
            char *f = strstr(s, "</string>");
            if (f && (size_t)(f - s) < cap) {
                while (s < f && (*s == ' ' || *s == '\n' || *s == '\t')) s++;
                while (f > s && (f[-1] == ' ' || f[-1] == '\n' || f[-1] == '\t')) f--;
                memcpy(out, s, (size_t)(f - s));
                out[f - s] = 0;
                ok = 1;
            }
        }
    }
    free(b);
    return ok;
}
static int existe_dir(const char *p) { struct stat st; return stat(p, &st) == 0 && S_ISDIR(st.st_mode); }
/* acha o framework cujo identificador é id; escreve o caminho do .framework */
static int acha_bundle(const char *id, char *out, size_t cap) {
    char raizes[4][1024];
    int nr = 0;
    const char *casa = getenv("HOME");
    if (casa) snprintf(raizes[nr++], 1024, "%s/Library/Frameworks", casa);
    snprintf(raizes[nr++], 1024, "/Library/Frameworks");
    snprintf(raizes[nr++], 1024, "/System/Library/Frameworks");
    const char *exe = Tcl_GetNameOfExecutable();
    if (exe && *exe) {                                 /* Contents/MacOS/x -> Contents/Frameworks */
        char b[1024];
        snprintf(b, sizeof b, "%s", exe);
        char *u = strrchr(b, '/');
        if (u) {
            *u = 0;
            u = strrchr(b, '/');
            if (u && !strcmp(u, "/MacOS")) { *u = 0; snprintf(raizes[nr++], 1024, "%s/Frameworks", b); }
        }
    }
    for (int i = 0; i < nr; i++) {
        DIR *d = opendir(raizes[i]);
        if (!d) continue;
        struct dirent *e;
        while ((e = readdir(d))) {
            size_t l = strlen(e->d_name);
            if (l < 11 || strcmp(e->d_name + l - 10, ".framework")) continue;
            char fw[2048], pl[2300], v[512];
            snprintf(fw, sizeof fw, "%s/%s", raizes[i], e->d_name);
            static const char *const locais[] = {"/Resources/Info.plist", "/Versions/Current/Resources/Info.plist",
                                                 "/Contents/Info.plist", 0};
            int achou = 0;
            for (int k = 0; locais[k] && !achou; k++) {
                snprintf(pl, sizeof pl, "%s%s", fw, locais[k]);
                if (plist_id(pl, v, sizeof v) && !strcmp(v, id)) achou = 1;
            }
            if (achou && strlen(fw) < cap) {
                strcpy(out, fw);
                closedir(d);
                return 1;
            }
        }
        closedir(d);
    }
    return 0;
}
int Tcl_MacOSXOpenVersionedBundleResources(Tcl_Interp *interp, const char *id, const char *ver, int temRecursos,
                                           int max, char *caminho) {
    (void)interp;
    /* temRecursos pede o arquivo de recursos do Carbon (Resource Manager), que o mOS não tem; o caminho dos
       recursos é devolvido do mesmo jeito, como no Mac quando o bundle não tem .rsrc */
    (void)temRecursos;
    if (!id || !caminho || max <= 0) return TCL_ERROR;
    char fw[1024], r[1400];
    if (!acha_bundle(id, fw, sizeof fw)) return TCL_ERROR;
    if (ver && *ver) snprintf(r, sizeof r, "%s/Versions/%s/Resources", fw, ver);
    else {
        snprintf(r, sizeof r, "%s/Resources", fw);
        if (!existe_dir(r)) snprintf(r, sizeof r, "%s/Versions/Current/Resources", fw);
    }
    if (!existe_dir(r)) return TCL_ERROR;
    char real[1024];
    const char *f = realpath(r, real) ? real : r;
    if ((int)strlen(f) >= max) return TCL_ERROR;
    strcpy(caminho, f);
    return TCL_OK;
}
int Tcl_MacOSXOpenBundleResources(Tcl_Interp *interp, const char *id, int temRecursos, int max, char *caminho) {
    return Tcl_MacOSXOpenVersionedBundleResources(interp, id, 0, temRecursos, max, caminho);
}

/* ================================================================ Tcl_SetMainLoop */
static Tcl_MainLoopProc *g_laco;
void Tcl_SetMainLoop(Tcl_MainLoopProc *p) { g_laco = p; }
/* para o Tcl_Main: o laço que uma extensão (Tk) registrou, ou NULL */
Tcl_MainLoopProc *mos_tcl12f_laco_principal(void) { return g_laco; }

/* ================================================================ Tcl_Init */
/* Script de partida embutido do mOS (original): usado quando não há init.tcl em tcl_library. */
static const char g_init_embutido[] =
    "if {![info exists auto_path]} {\n"
    "    if {[info exists env(TCLLIBPATH)]} {set auto_path $env(TCLLIBPATH)} else {set auto_path {}}\n"
    "}\n"
    "foreach __d [list $tcl_library [file dirname $tcl_library]] {\n"
    "    if {[lsearch -exact $auto_path $__d] < 0} {lappend auto_path $__d}\n"
    "}\n"
    "if {[info exists tcl_pkgPath]} {\n"
    "    foreach __d $tcl_pkgPath {if {[lsearch -exact $auto_path $__d] < 0} {lappend auto_path $__d}}\n"
    "}\n"
    "unset -nocomplain __d\n"
    "namespace eval ::tcl {}\n"
    "proc unknown {args} {\n"
    "    global auto_noexec auto_noload env tcl_interactive\n"
    "    set cmd [lindex $args 0]\n"
    "    if {![info exists auto_noload]} {\n"
    "        if {[auto_load $cmd [uplevel 1 {namespace current}]]} {\n"
    "            set code [catch {uplevel 1 $args} msg opts]\n"
    "            if {$code == 1} {return -code error -errorcode [dict get $opts -errorcode] $msg}\n"
    "            return -code $code $msg\n"
    "        }\n"
    "    }\n"
    "    if {![info exists auto_noexec] && [info exists tcl_interactive] && $tcl_interactive\n"
    "            && [info level] == 1 && [info script] eq \"\"} {\n"
    "        set nome [auto_execok $cmd]\n"
    "        if {$nome ne \"\"} {\n"
    "            return [uplevel 1 [list ::exec >&@stdout <@stdin >@stdout] $nome [lrange $args 1 end]]\n"
    "        }\n"
    "    }\n"
    "    return -code error \"invalid command name \\\"$cmd\\\"\"\n"
    "}\n"
    "proc auto_load_index {} {\n"
    "    global auto_index auto_path\n"
    "    if {[info exists ::tcl::auto_oldpath] && $::tcl::auto_oldpath eq $auto_path} {return 0}\n"
    "    set ::tcl::auto_oldpath $auto_path\n"
    "    for {set i [expr {[llength $auto_path] - 1}]} {$i >= 0} {incr i -1} {\n"
    "        set dir [lindex $auto_path $i]\n"
    "        set f [file join $dir tclIndex]\n"
    "        if {![file readable $f]} continue\n"
    "        if {[catch {set fd [open $f]}]} continue\n"
    "        set txt [read $fd]\n"
    "        close $fd\n"
    "        catch {eval $txt}\n"
    "    }\n"
    "    return 1\n"
    "}\n"
    "proc auto_load {cmd {namespace {}}} {\n"
    "    global auto_index\n"
    "    set nomes [list $cmd]\n"
    "    if {![string match ::* $cmd] && $namespace ne \"\" && $namespace ne \"::\"} {\n"
    "        set nomes [list ${namespace}::$cmd $cmd]\n"
    "    }\n"
    "    for {set volta 0} {$volta < 2} {incr volta} {\n"
    "        foreach n $nomes {\n"
    "            if {[info exists auto_index($n)]} {\n"
    "                namespace eval :: $auto_index($n)\n"
    "                if {[namespace which -command $n] ne \"\"} {return 1}\n"
    "            }\n"
    "        }\n"
    "        if {$volta == 0 && ![auto_load_index]} break\n"
    "    }\n"
    "    return 0\n"
    "}\n"
    "proc auto_reset {} {\n"
    "    global auto_execs auto_index\n"
    "    unset -nocomplain auto_execs auto_index ::tcl::auto_oldpath\n"
    "}\n"
    "proc auto_execok {name} {\n"
    "    global auto_execs env\n"
    "    if {[info exists auto_execs($name)]} {return $auto_execs($name)}\n"
    "    set auto_execs($name) \"\"\n"
    "    if {[string first / $name] >= 0} {\n"
    "        if {[file executable $name] && ![file isdirectory $name]} {set auto_execs($name) [list $name]}\n"
    "        return $auto_execs($name)\n"
    "    }\n"
    "    if {![info exists env(PATH)]} {return \"\"}\n"
    "    foreach dir [split $env(PATH) :] {\n"
    "        if {$dir eq \"\"} {set dir .}\n"
    "        set f [file join $dir $name]\n"
    "        if {[file executable $f] && ![file isdirectory $f]} {\n"
    "            set auto_execs($name) [list $f]\n"
    "            return $auto_execs($name)\n"
    "        }\n"
    "    }\n"
    "    return \"\"\n"
    "}\n"
    "proc tclPkgUnknown {name args} {\n"
    "    global auto_path env\n"
    "    if {![info exists auto_path]} return\n"
    "    set vistos {}\n"
    "    foreach raiz $auto_path {\n"
    "        set cands [list [file join $raiz pkgIndex.tcl]]\n"
    "        foreach f [glob -nocomplain -directory $raiz -join * pkgIndex.tcl] {lappend cands $f}\n"
    "        foreach f [glob -nocomplain -directory $raiz -join *.framework Resources Scripts pkgIndex.tcl] {\n"
    "            lappend cands $f\n"
    "        }\n"
    "        foreach f $cands {\n"
    "            if {[lsearch -exact $vistos $f] >= 0 || ![file readable $f]} continue\n"
    "            lappend vistos $f\n"
    "            set dir [file dirname $f]\n"
    "            if {[catch {::tcl::source_indice $f $dir} msg]} {\n"
    "                catch {puts stderr \"error reading package index file $f: $msg\"}\n"
    "            }\n"
    "        }\n"
    "    }\n"
    "}\n"
    "proc ::tcl::source_indice {f dir} {source $f}\n"
    "package unknown tclPkgUnknown\n"
    "proc tcl_findLibrary {basename version patch initScript enVarName varName} {\n"
    "    upvar #0 $varName the_library\n"
    "    global env\n"
    "    set dirs {}\n"
    "    if {[info exists the_library] && $the_library ne \"\"} {lappend dirs $the_library}\n"
    "    if {[info exists env($enVarName)]} {lappend dirs $env($enVarName)}\n"
    "    foreach d $::auto_path {\n"
    "        lappend dirs [file join $d $basename$version] [file join $d $basename]\n"
    "    }\n"
    "    set exe [file dirname [info nameofexecutable]]\n"
    "    lappend dirs [file join [file dirname $exe] lib $basename$version]\n"
    "    foreach d $dirs {\n"
    "        set f [file join $d $initScript]\n"
    "        if {[file exists $f]} {\n"
    "            set the_library $d\n"
    "            if {[catch {uplevel #0 [list source $f]} msg]} {return -code error $msg}\n"
    "            return\n"
    "        }\n"
    "    }\n"
    "    return -code error \"Can't find a usable $initScript in the following directories: \\n    $dirs\\n\\n\"\n"
    "}\n"
    "proc parray {a {pattern *}} {\n"
    "    upvar 1 $a array\n"
    "    if {![array exists array]} {return -code error \"\\\"$a\\\" isn't an array\"}\n"
    "    set maxl 0\n"
    "    set names [lsort [array names array $pattern]]\n"
    "    foreach name $names {if {[string length $name] > $maxl} {set maxl [string length $name]}}\n"
    "    set maxl [expr {$maxl + [string length $a] + 2}]\n"
    "    foreach name $names {\n"
    "        set nameString [format %s(%s) $a $name]\n"
    "        puts stdout [format \"%-*s = %s\" $maxl $nameString $array($name)]\n"
    "    }\n"
    "}\n";

static const char *const g_pkgpath[] = {
    "~/Library/Tcl", "/Library/Tcl", "/System/Library/Tcl", "/System/Library/Tcl/8.5",
    "~/Library/Frameworks", "/Library/Frameworks", "/System/Library/Frameworks", 0,
};

int Tcl_Init(Tcl_Interp *interp) {
    if (!interp) return TCL_ERROR;
    /* tcl_library */
    const char *lib = Tcl_GetVar(interp, "tcl_library", TCL_GLOBAL_ONLY);
    char escolhido[1100] = "";
    if (lib && *lib) snprintf(escolhido, sizeof escolhido, "%s", lib);
    else {
        const char *ev = getenv("TCL_LIBRARY");
        char cands[4][1100];
        int nc = 0;
        if (ev && *ev) snprintf(cands[nc++], 1100, "%s", ev);
        char rb[1100];
        if (Tcl_MacOSXOpenVersionedBundleResources(interp, "com.tcltk.tcllibrary", "8.5", 0, 1024, rb) == TCL_OK)
            snprintf(cands[nc++], 1100, "%s/Scripts", rb);
        snprintf(cands[nc++], 1100, "%s", MOS_TCL_FW "/Resources/Scripts");
        snprintf(cands[nc++], 1100, "%s", "/Library/Frameworks/Tcl.framework/Versions/8.5/Resources/Scripts");
        for (int i = 0; i < nc && !*escolhido; i++) {
            char f[1200];
            snprintf(f, sizeof f, "%s/init.tcl", cands[i]);
            if (access(f, R_OK) == 0) snprintf(escolhido, sizeof escolhido, "%s", cands[i]);
        }
        if (!*escolhido) snprintf(escolhido, sizeof escolhido, "%s", ev && *ev ? ev : MOS_TCL_FW "/Resources/Scripts");
        Tcl_SetVar(interp, "tcl_library", escolhido, TCL_GLOBAL_ONLY);
    }
    /* tcl_pkgPath */
    if (!Tcl_GetVar(interp, "tcl_pkgPath", TCL_GLOBAL_ONLY)) {
        Tcl_Obj *l = Tcl_NewListObj(0, 0);
        const char *casa = getenv("HOME");
        for (int i = 0; g_pkgpath[i]; i++) {
            const char *p = g_pkgpath[i];
            if (p[0] == '~') {
                if (!casa) continue;
                Tcl_Obj *o = Tcl_NewStringObj(casa, -1);
                Tcl_AppendToObj(o, p + 1, -1);
                Tcl_ListObjAppendElement(0, l, o);
            } else Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(p, -1));
        }
        Tcl_SetVar2Ex(interp, "tcl_pkgPath", 0, l, TCL_GLOBAL_ONLY);
    }
    char init[1200];
    snprintf(init, sizeof init, "%s/init.tcl", escolhido);
    if (access(init, R_OK) == 0) return Tcl_EvalFile(interp, init);
    /* sem init.tcl: o script embutido faz o papel dele, então o "Can't find a usable init.tcl" não ocorre */
    int r = Tcl_EvalEx(interp, g_init_embutido, -1, TCL_EVAL_GLOBAL);
    if (r != TCL_OK) Tcl_AddErrorInfo(interp, "\n    (script de partida embutido do Tcl do mOS)");
    else Tcl_ResetResult(interp);
    return r;
}

/* ================================================================ registro */
void mos_tcl12f_cmds_pacote(Tcl_Interp *interp) {
    Tcl_CreateObjCommand(interp, "package", cmd_package, 0, 0);
    Tcl_CreateObjCommand(interp, "load", cmd_load, 0, 0);
    Tcl_RegisterConfig(interp, "tcl", g_cfg_tcl, "iso8859-1");
}
