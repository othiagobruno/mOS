/*
 * mOS libSystem — Tcl.framework (Tcl 8.5 do macOS), onda 12: a camada virtual de sistema de arquivos (Tcl_FS*).
 * Código original do mOS (MIT), escrito a partir de tcl.h / tclDecls.h do SDK.
 *   - o tipo de objeto "path": guarda o caminho traduzido (~ e ~user expandidos), o normalizado (absoluto, sem
 *     "." e "..", com os links resolvidos em tudo menos no último componente, como o file normalize do Tcl), o
 *     sistema de arquivos dono e a representação interna dele; o cache cai quando a lista de sistemas de arquivos
 *     muda (Tcl_FSRegister, Tcl_FSMountsChanged) e, para caminhos relativos, quando o diretório atual muda;
 *   - a lista de Tcl_Filesystem registrados (o último registrado é consultado primeiro, o nativo fica no fim);
 *   - o sistema de arquivos nativo sobre o libc do libSystem (stat, opendir, mkdir, rename, symlink, dlopen...);
 *   - as rotinas públicas que despacham para o sistema de arquivos do caminho, com as cópias entre sistemas de
 *     arquivos diferentes (canais) e o load de biblioteca de um sistema de arquivos virtual por arquivo temporário;
 *   - Tcl_FSEvalFileEx / Tcl_EvalFile, o script de partida (Tcl_Get/SetStartupScript) e Tcl_SourceRCFile.
 */
#include "tcl_onda12_fs_int.h"

static Tcl_Filesystem g_nativo;

/* ================================================================ utilidades comuns aos arquivos tcl_onda12_fs* */
void mos_tcl12f_erro(Tcl_Interp *interp, const char *fmt, ...) {
    if (!interp) return;
    char b[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    Tcl_SetObjResult(interp, Tcl_NewStringObj(b, -1));
}
int mos_tcl12f_erro_posix(Tcl_Interp *interp, const char *fmt, ...) {
    int e = MOS_ERRNO;
    if (!interp) return TCL_ERROR;
    char b[1024];
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(b, sizeof b, fmt, ap);
    va_end(ap);
    MOS_ERRNO = e;
    const char *m = Tcl_PosixError(interp);
    Tcl_Obj *r = Tcl_NewStringObj(b, -1);
    Tcl_AppendStringsToObj(r, ": ", m, (char *)0);
    Tcl_SetObjResult(interp, r);
    Tcl_SetErrorCode(interp, "POSIX", Tcl_ErrnoId(), m, (char *)0);
    return TCL_ERROR;
}
int mos_tcl12f_indice(Tcl_Interp *interp, Tcl_Obj *o, const char *const *tab, const char *msg, int exato, int *idx) {
    const char *s = Tcl_GetString(o);
    size_t n = strlen(s);
    int achou = -1, ambiguo = 0;
    for (int i = 0; tab[i]; i++) {
        if (!strcmp(tab[i], s)) { *idx = i; return TCL_OK; }
        if (!exato && n && !strncmp(tab[i], s, n)) { if (achou >= 0) ambiguo = 1; achou = i; }
    }
    if (achou >= 0 && !ambiguo) { *idx = achou; return TCL_OK; }
    if (interp) {
        Tcl_Obj *r = Tcl_NewObj();
        Tcl_AppendStringsToObj(r, ambiguo ? "ambiguous " : "bad ", msg, " \"", s, "\": must be ", (char *)0);
        int k = 0;
        while (tab[k]) k++;
        for (int i = 0; i < k; i++) {
            if (i) Tcl_AppendToObj(r, k > 2 ? (i == k - 1 ? ", or " : ", ") : " or ", -1);
            Tcl_AppendToObj(r, tab[i], -1);
        }
        Tcl_SetObjResult(interp, r);
    }
    return TCL_ERROR;
}
long long mos_tcl12f_agora_us(void) {
    struct timeval tv;
    gettimeofday(&tv, 0);
    return (long long)tv.tv_sec * 1000000LL + tv.tv_usec;
}

int mos_tcl12f_modo(Tcl_Interp *interp, const char *modo, int *busca, int *bin) {
    *busca = 0; *bin = 0;
    if (!modo) modo = "r";
    if (*modo >= 'a' && *modo <= 'z') {
        int m;
        switch (*modo) {
        case 'r': m = O_RDONLY; break;
        case 'w': m = O_WRONLY | O_CREAT | O_TRUNC; break;
        case 'a': m = O_WRONLY | O_CREAT | O_APPEND; *busca = 1; break;
        default: goto ruim;
        }
        const char *p = modo + 1;
        if (*p == 'b') { *bin = 1; p++; }
        if (*p == '+') { m = (m & ~(O_RDONLY | O_WRONLY | O_RDWR)) | O_RDWR; p++; }
        if (*p == 'b' && !*bin) { *bin = 1; p++; }
        if (*p) goto ruim;
        return m;
    ruim:
        mos_tcl12f_erro(interp, "illegal access mode \"%s\"", modo);
        return -1;
    }
    int argc;
    const char **argv;
    if (Tcl_SplitList(interp, modo, &argc, &argv) != TCL_OK) {
        mos_tcl12f_erro(interp, "invalid access mode \"%s\"", modo);
        return -1;
    }
    int m = 0, acesso = 0;
    for (int i = 0; i < argc; i++) {
        const char *f = argv[i];
        if (!strcmp(f, "RDONLY")) { m |= O_RDONLY; acesso = 1; }
        else if (!strcmp(f, "WRONLY")) { m |= O_WRONLY; acesso = 1; }
        else if (!strcmp(f, "RDWR")) { m |= O_RDWR; acesso = 1; }
        else if (!strcmp(f, "APPEND")) { m |= O_APPEND; *busca = 1; }
        else if (!strcmp(f, "BINARY")) *bin = 1;
        else if (!strcmp(f, "CREAT")) m |= O_CREAT;
        else if (!strcmp(f, "EXCL")) m |= O_EXCL;
        else if (!strcmp(f, "NOCTTY")) m |= O_NOCTTY;
        else if (!strcmp(f, "NONBLOCK")) m |= O_NONBLOCK;
        else if (!strcmp(f, "TRUNC")) m |= O_TRUNC;
        else {
            mos_tcl12f_erro(interp, "invalid access mode \"%s\": must be RDONLY, WRONLY, RDWR, APPEND, BINARY, CREAT, "
                            "EXCL, NOCTTY, NONBLOCK, or TRUNC", f);
            Tcl_Free((char *)argv);
            return -1;
        }
    }
    Tcl_Free((char *)argv);
    if (!acesso) {
        mos_tcl12f_erro(interp, "access mode must include either RDONLY, WRONLY, or RDWR");
        return -1;
    }
    return m;
}

/* ================================================================ registro de sistemas de arquivos */
typedef struct RegFs { Tcl_Filesystem *fs; ClientData cd; struct RegFs *prox; } RegFs;
static RegFs g_reg_nativo = {&g_nativo, 0, 0};
static RegFs *g_regs = &g_reg_nativo;
static int g_epoca_fs = 1, g_epoca_cwd = 1;
static Tcl_Mutex g_mfs;
static Tcl_Obj *g_cwd_virtual;                      /* cwd dentro de um sistema de arquivos sem chdirProc */

int Tcl_FSRegister(ClientData cd, Tcl_Filesystem *fs) {
    if (!fs) return TCL_ERROR;
    RegFs *r = (RegFs *)Tcl_Alloc(sizeof *r);
    r->fs = fs; r->cd = cd;
    Tcl_MutexLock(&g_mfs);
    r->prox = g_regs;
    g_regs = r;
    g_epoca_fs++;
    Tcl_MutexUnlock(&g_mfs);
    return TCL_OK;
}
int Tcl_FSUnregister(Tcl_Filesystem *fs) {
    int ok = TCL_ERROR;
    Tcl_MutexLock(&g_mfs);
    for (RegFs **pp = &g_regs; *pp; pp = &(*pp)->prox) {
        RegFs *r = *pp;
        if (r->fs == fs && r != &g_reg_nativo) {
            *pp = r->prox;
            Tcl_Free((char *)r);
            ok = TCL_OK;
            g_epoca_fs++;
            break;
        }
    }
    Tcl_MutexUnlock(&g_mfs);
    return ok;
}
ClientData Tcl_FSData(Tcl_Filesystem *fs) {
    ClientData cd = 0;
    Tcl_MutexLock(&g_mfs);
    for (RegFs *r = g_regs; r; r = r->prox) if (r->fs == fs) { cd = r->cd; break; }
    Tcl_MutexUnlock(&g_mfs);
    return cd;
}
void Tcl_FSMountsChanged(Tcl_Filesystem *fs) {
    (void)fs;
    Tcl_MutexLock(&g_mfs);
    g_epoca_fs++;
    Tcl_MutexUnlock(&g_mfs);
}

/* ================================================================ o tipo "path" */
typedef struct {
    Tcl_Obj *trad;                  /* traduzido (~ expandido), pode ser relativo */
    Tcl_Obj *norm;                  /* normalizado, absoluto */
    int relativo;
    int epoca_fs, epoca_cwd;
    Tcl_Filesystem *fs;             /* dono (cache) */
    ClientData nativo;              /* representação interna do dono */
} RepCaminho;

static void cam_livra(Tcl_Obj *o);
static void cam_dup(Tcl_Obj *src, Tcl_Obj *dup);
static void cam_str(Tcl_Obj *o);
static int cam_de(Tcl_Interp *interp, Tcl_Obj *o);
static Tcl_ObjType g_tipo_cam = {"path", cam_livra, cam_dup, cam_str, cam_de};
#define REP(o) ((RepCaminho *)(o)->internalRep.twoPtrValue.ptr1)

static void rep_esvazia(RepCaminho *r) {
    if (r->nativo && r->fs && r->fs->freeInternalRepProc) r->fs->freeInternalRepProc(r->nativo);
    r->nativo = 0;
    r->fs = 0;
    if (r->norm) { Tcl_DecrRefCount(r->norm); r->norm = 0; }
}
static void cam_livra(Tcl_Obj *o) {
    RepCaminho *r = REP(o);
    if (!r) return;
    rep_esvazia(r);
    if (r->trad) Tcl_DecrRefCount(r->trad);
    Tcl_Free((char *)r);
    o->internalRep.twoPtrValue.ptr1 = 0;
    o->typePtr = 0;
}
static void cam_dup(Tcl_Obj *src, Tcl_Obj *dup) {
    RepCaminho *s = REP(src), *d = (RepCaminho *)Tcl_Alloc(sizeof *d);
    memset(d, 0, sizeof *d);
    d->trad = s->trad;
    if (d->trad) Tcl_IncrRefCount(d->trad);
    d->norm = s->norm;
    if (d->norm) Tcl_IncrRefCount(d->norm);
    d->relativo = s->relativo;
    d->epoca_fs = s->epoca_fs;
    d->epoca_cwd = s->epoca_cwd;
    if (s->fs && s->nativo && s->fs->dupInternalRepProc) {
        d->fs = s->fs;
        d->nativo = s->fs->dupInternalRepProc(s->nativo);
    }
    dup->internalRep.twoPtrValue.ptr1 = d;
    dup->internalRep.twoPtrValue.ptr2 = 0;
    dup->typePtr = &g_tipo_cam;
}
static void cam_str(Tcl_Obj *o) {
    RepCaminho *r = REP(o);
    Tcl_Obj *f = r->norm ? r->norm : r->trad;
    int n = 0;
    const char *s = f ? Tcl_GetStringFromObj(f, &n) : "";
    o->bytes = Tcl_Alloc((unsigned)n + 1);
    memcpy(o->bytes, s, (size_t)n);
    o->bytes[n] = 0;
    o->length = n;
}

/* ~ e ~user; devolve objeto novo (refCount 0) ou NULL com o erro */
static Tcl_Obj *traduz(Tcl_Interp *interp, const char *s) {
    if (s[0] != '~') return Tcl_NewStringObj(s, -1);
    const char *fim = strchr(s, '/');
    size_t n = fim ? (size_t)(fim - s) : strlen(s);
    const char *casa = 0;
    if (n == 1) {
        casa = getenv("HOME");
        if (!casa) {
            mos_tcl12f_erro(interp, "couldn't find HOME environment variable to expand path");
            return 0;
        }
    } else {
        char usu[256];
        if (n - 1 >= sizeof usu) n = sizeof usu;
        memcpy(usu, s + 1, n - 1);
        usu[n - 1] = 0;
        struct passwd *pw = getpwnam(usu);
        if (!pw || !pw->pw_dir) {
            mos_tcl12f_erro(interp, "user \"%s\" doesn't exist", usu);
            return 0;
        }
        casa = pw->pw_dir;
    }
    Tcl_Obj *r = Tcl_NewStringObj(casa, -1);
    if (fim) {
        int ln = 0;
        const char *rs = Tcl_GetStringFromObj(r, &ln);
        if (ln > 0 && rs[ln - 1] == '/' && fim[0] == '/') Tcl_AppendToObj(r, fim + 1, -1);
        else Tcl_AppendToObj(r, fim, -1);
    }
    return r;
}
static int cam_de(Tcl_Interp *interp, Tcl_Obj *o) {
    const char *s = Tcl_GetString(o);
    Tcl_Obj *t = traduz(interp, s);
    if (!t) return TCL_ERROR;
    if (o->typePtr && o->typePtr->freeIntRepProc) o->typePtr->freeIntRepProc(o);
    RepCaminho *r = (RepCaminho *)Tcl_Alloc(sizeof *r);
    memset(r, 0, sizeof *r);
    r->trad = t;
    Tcl_IncrRefCount(t);
    r->relativo = Tcl_GetString(t)[0] != '/';
    r->epoca_fs = g_epoca_fs;
    r->epoca_cwd = g_epoca_cwd;
    o->internalRep.twoPtrValue.ptr1 = r;
    o->internalRep.twoPtrValue.ptr2 = 0;
    o->typePtr = &g_tipo_cam;
    return TCL_OK;
}
static RepCaminho *rep_de(Tcl_Interp *interp, Tcl_Obj *o) {
    if (!o) return 0;
    if (o->typePtr != &g_tipo_cam) {
        if (cam_de(interp, o) != TCL_OK) return 0;
    }
    RepCaminho *r = REP(o);
    if (r->epoca_fs != g_epoca_fs || (r->relativo && r->epoca_cwd != g_epoca_cwd)) {
        rep_esvazia(r);
        r->epoca_fs = g_epoca_fs;
        r->epoca_cwd = g_epoca_cwd;
    }
    return r;
}

/* ---------------------------------------------------------------- normalização em texto */
static char *rp(const char *p) {
    char b[1024];
    if (!realpath(p, b)) return 0;
    return strdup(b);
}
static void apara_ultimo(char *s) {                  /* "/a/b" -> "/a"; "/a" -> "/" */
    char *u = strrchr(s, '/');
    if (!u) return;
    if (u == s) s[1] = 0;
    else *u = 0;
}
static char *normaliza_texto(const char *abs) {
    size_t cap = strlen(abs) + 2;
    char *out = malloc(cap + 1024);
    cap += 1024;
    strcpy(out, "/");
    const char *p = abs;
    while (*p) {
        while (*p == '/') p++;
        if (!*p) break;
        const char *q = p;
        while (*q && *q != '/') q++;
        size_t n = (size_t)(q - p);
        if (n == 1 && p[0] == '.') { p = q; continue; }
        if (n == 2 && p[0] == '.' && p[1] == '.') {
            char *r = rp(out);                       /* o ".." vale sobre o caminho com os links resolvidos */
            if (r) {
                size_t ln = strlen(r);
                if (ln + 1 > cap) { cap = ln + 1024; out = realloc(out, cap); }
                strcpy(out, r);
                free(r);
            }
            apara_ultimo(out);
            p = q;
            continue;
        }
        size_t lo = strlen(out);
        if (lo + n + 2 > cap) { cap = lo + n + 1024; out = realloc(out, cap); }
        if (lo > 1) out[lo++] = '/';
        memcpy(out + lo, p, n);
        out[lo + n] = 0;
        p = q;
    }
    if (!strcmp(out, "/")) return out;
    /* resolve os links do diretório pai (o maior prefixo que existe), não do último componente */
    char *cauda = strrchr(out, '/');
    size_t corte = (size_t)(cauda - out);
    while (corte > 0) {
        char salvo = out[corte];
        out[corte] = 0;
        char *r = rp(out);
        out[corte] = salvo;
        if (r) {
            size_t lr = strlen(r), resto = strlen(out + corte);
            char *novo = malloc(lr + resto + 2);
            memcpy(novo, r, lr);
            if (lr == 1 && r[0] == '/') lr = 0;
            memcpy(novo + lr, out + corte, resto + 1);
            free(r);
            free(out);
            return novo;
        }
        while (corte > 0 && out[corte - 1] != '/') corte--;
        if (corte > 0) corte--;
    }
    return out;
}

Tcl_Obj *Tcl_FSGetCwd(Tcl_Interp *interp);
Tcl_Obj *Tcl_FSGetNormalizedPath(Tcl_Interp *interp, Tcl_Obj *p) {
    RepCaminho *r = rep_de(interp, p);
    if (!r) return 0;
    if (r->norm) return r->norm;
    const char *t = Tcl_GetString(r->trad);
    char *abs;
    if (t[0] == '/') abs = strdup(t);
    else {
        Tcl_Obj *cwd = Tcl_FSGetCwd(interp);
        if (!cwd) return 0;
        const char *c = Tcl_GetString(cwd);
        abs = malloc(strlen(c) + strlen(t) + 2);
        strcpy(abs, c);
        if (abs[0] && abs[strlen(abs) - 1] != '/') strcat(abs, "/");
        strcat(abs, t);
        Tcl_DecrRefCount(cwd);
        r = rep_de(interp, p);                       /* o cwd pode ter mudado o objeto */
        if (!r) { free(abs); return 0; }
    }
    char *n = normaliza_texto(abs);
    free(abs);
    r->norm = Tcl_NewStringObj(n, -1);
    Tcl_IncrRefCount(r->norm);
    free(n);
    return r->norm;
}
int Tcl_FSConvertToPathType(Tcl_Interp *interp, Tcl_Obj *p) { return rep_de(interp, p) ? TCL_OK : TCL_ERROR; }
Tcl_Obj *Tcl_FSGetTranslatedPath(Tcl_Interp *interp, Tcl_Obj *p) {
    RepCaminho *r = rep_de(interp, p);
    if (!r) return 0;
    Tcl_IncrRefCount(r->trad);                       /* o objeto é de quem chama (tcl 8.5) */
    return r->trad;
}
const char *Tcl_FSGetTranslatedStringPath(Tcl_Interp *interp, Tcl_Obj *p) {
    Tcl_Obj *t = Tcl_FSGetTranslatedPath(interp, p);
    if (!t) return 0;
    int n;
    const char *s = Tcl_GetStringFromObj(t, &n);
    char *c = Tcl_Alloc((unsigned)n + 1);
    memcpy(c, s, (size_t)n + 1);
    Tcl_DecrRefCount(t);
    return c;
}

/* ---------------------------------------------------------------- qual sistema de arquivos */
Tcl_Filesystem *Tcl_FSGetFileSystemForPath(Tcl_Obj *p) {
    if (!p) return 0;
    RepCaminho *r = rep_de(0, p);
    if (!r) return 0;
    if (r->fs) return r->fs;
    if (!Tcl_FSGetNormalizedPath(0, p)) return 0;
    Tcl_MutexLock(&g_mfs);
    RegFs *lista = g_regs;
    Tcl_MutexUnlock(&g_mfs);
    for (RegFs *f = lista; f; f = f->prox) {
        if (!f->fs->pathInFilesystemProc) continue;
        ClientData cd = 0;
        if (f->fs->pathInFilesystemProc(p, &cd) == TCL_OK) {
            r = rep_de(0, p);
            if (!r) return 0;
            if (r->nativo && r->fs && r->fs->freeInternalRepProc) r->fs->freeInternalRepProc(r->nativo);
            r->fs = f->fs;
            r->nativo = cd;
            return f->fs;
        }
    }
    return 0;
}
ClientData Tcl_FSGetInternalRep(Tcl_Obj *p, Tcl_Filesystem *fs) {
    Tcl_Filesystem *f = Tcl_FSGetFileSystemForPath(p);
    if (!f || f != fs) return 0;
    RepCaminho *r = REP(p);
    if (!r->nativo && fs->createInternalRepProc) {
        ClientData cd = fs->createInternalRepProc(p);
        r = rep_de(0, p);
        if (!r) return 0;
        r->fs = fs;
        r->nativo = cd;
    }
    return r->nativo;
}
const char *Tcl_FSGetNativePath(Tcl_Obj *p) { return (const char *)Tcl_FSGetInternalRep(p, &g_nativo); }
Tcl_Obj *Tcl_FSNewNativePath(Tcl_Filesystem *fs, ClientData cd) {
    if (!fs || !fs->internalToNormalizedProc) return 0;
    Tcl_Obj *n = fs->internalToNormalizedProc(cd);
    if (!n) return 0;
    Tcl_Obj *o = Tcl_DuplicateObj(n);
    Tcl_IncrRefCount(n);
    Tcl_DecrRefCount(n);
    if (cam_de(0, o) != TCL_OK) return o;
    RepCaminho *r = REP(o);
    r->norm = Tcl_NewStringObj(Tcl_GetString(o), -1);
    Tcl_IncrRefCount(r->norm);
    r->fs = fs;
    r->nativo = cd;                                  /* a representação passa a ser do objeto, como no Tcl */
    return o;
}

/* ---------------------------------------------------------------- tipo, separador, volumes, igualdade */
Tcl_PathType Tcl_FSGetPathType(Tcl_Obj *p) {
    const char *s = Tcl_GetString(p);
    if (s[0] == '/' || s[0] == '~') return TCL_PATH_ABSOLUTE;
    Tcl_MutexLock(&g_mfs);
    RegFs *lista = g_regs;
    Tcl_MutexUnlock(&g_mfs);
    for (RegFs *f = lista; f; f = f->prox) {         /* um volume de um sistema de arquivos virtual ("zip:/") */
        if (f->fs == &g_nativo || !f->fs->listVolumesProc) continue;
        Tcl_Obj *v = f->fs->listVolumesProc();
        if (!v) continue;
        int n = 0;
        Tcl_Obj **e;
        int abs = 0;
        if (Tcl_ListObjGetElements(0, v, &n, &e) == TCL_OK)
            for (int i = 0; i < n && !abs; i++) {
                int ln;
                const char *vs = Tcl_GetStringFromObj(e[i], &ln);
                if (ln && !strncmp(s, vs, (size_t)ln)) abs = 1;
            }
        Tcl_DecrRefCount(v);
        if (abs) return TCL_PATH_ABSOLUTE;
    }
    return TCL_PATH_RELATIVE;
}
Tcl_Obj *Tcl_FSPathSeparator(Tcl_Obj *p) {
    Tcl_Filesystem *f = Tcl_FSGetFileSystemForPath(p);
    if (!f) return 0;
    if (f->filesystemSeparatorProc) return f->filesystemSeparatorProc(p);
    return Tcl_NewStringObj("/", 1);
}
Tcl_Obj *Tcl_FSFileSystemInfo(Tcl_Obj *p) {
    Tcl_Filesystem *f = Tcl_FSGetFileSystemForPath(p);
    if (!f) return 0;
    Tcl_Obj *r = Tcl_NewListObj(0, 0);
    Tcl_ListObjAppendElement(0, r, Tcl_NewStringObj(f->typeName ? f->typeName : "", -1));
    if (f->filesystemPathTypeProc) {
        Tcl_Obj *t = f->filesystemPathTypeProc(p);
        if (t) Tcl_ListObjAppendElement(0, r, t);
    }
    return r;
}
Tcl_Obj *Tcl_FSListVolumes(void) {
    Tcl_Obj *r = Tcl_NewListObj(0, 0);
    Tcl_MutexLock(&g_mfs);
    RegFs *lista = g_regs;
    Tcl_MutexUnlock(&g_mfs);
    for (RegFs *f = lista; f; f = f->prox) {
        if (!f->fs->listVolumesProc) continue;
        Tcl_Obj *v = f->fs->listVolumesProc();
        if (v) { Tcl_ListObjAppendList(0, r, v); Tcl_DecrRefCount(v); }
    }
    return r;
}
int Tcl_FSEqualPaths(Tcl_Obj *a, Tcl_Obj *b) {
    if (a == b) return 1;
    if (!a || !b) return 0;
    if (!strcmp(Tcl_GetString(a), Tcl_GetString(b))) return 1;
    Tcl_Obj *na = Tcl_FSGetNormalizedPath(0, a);
    if (!na) return 0;
    Tcl_IncrRefCount(na);
    Tcl_Obj *nb = Tcl_FSGetNormalizedPath(0, b);
    int r = nb && !strcmp(Tcl_GetString(na), Tcl_GetString(nb));
    Tcl_DecrRefCount(na);
    return r;
}

/* ---------------------------------------------------------------- juntar e separar */
static void junta_elemento(Tcl_DString *ds, const char *e) {
    if (!*e) return;
    if (e[0] == '/' || e[0] == '~') Tcl_DStringSetLength(ds, 0);
    /* "./~x" em meio de caminho é um nome que começa com ~, não o diretório de um usuário */
    if (e[0] == '.' && e[1] == '/' && e[2] == '~' && Tcl_DStringLength(ds) > 0) e += 2;
    const char *p = e;
    if (p[0] == '/') {
        Tcl_DStringAppend(ds, "/", 1);
        while (*p == '/') p++;
    }
    while (*p) {
        const char *q = p;
        while (*q && *q != '/') q++;
        if (q > p) {
            int n = Tcl_DStringLength(ds);
            if (n > 0 && Tcl_DStringValue(ds)[n - 1] != '/') Tcl_DStringAppend(ds, "/", 1);
            Tcl_DStringAppend(ds, p, (int)(q - p));
        }
        while (*q == '/') q++;
        p = q;
    }
}
Tcl_Obj *Tcl_FSJoinPath(Tcl_Obj *lista, int elementos) {
    int n;
    Tcl_Obj **e;
    if (Tcl_ListObjGetElements(0, lista, &n, &e) != TCL_OK) return 0;
    if (elementos >= 0 && elementos < n) n = elementos;
    Tcl_DString ds;
    Tcl_DStringInit(&ds);
    for (int i = 0; i < n; i++) junta_elemento(&ds, Tcl_GetString(e[i]));
    Tcl_Obj *r = Tcl_NewStringObj(Tcl_DStringValue(&ds), Tcl_DStringLength(&ds));
    Tcl_DStringFree(&ds);
    return r;
}
Tcl_Obj *Tcl_FSJoinToPath(Tcl_Obj *p, int objc, Tcl_Obj *const objv[]) {
    Tcl_DString ds;
    Tcl_DStringInit(&ds);
    if (p) junta_elemento(&ds, Tcl_GetString(p));
    for (int i = 0; i < objc; i++) junta_elemento(&ds, Tcl_GetString(objv[i]));
    Tcl_Obj *r = Tcl_NewStringObj(Tcl_DStringValue(&ds), Tcl_DStringLength(&ds));
    Tcl_DStringFree(&ds);
    return r;
}
Tcl_Obj *Tcl_FSSplitPath(Tcl_Obj *p, int *lenPtr) {
    const char *s = Tcl_GetString(p);
    Tcl_Obj *r = Tcl_NewListObj(0, 0);
    int k = 0;
    if (s[0] == '/') { Tcl_ListObjAppendElement(0, r, Tcl_NewStringObj("/", 1)); k++; }
    const char *q = s;
    while (*q) {
        while (*q == '/') q++;
        if (!*q) break;
        const char *f = q;
        while (*f && *f != '/') f++;
        Tcl_Obj *c;
        if (q[0] == '~' && k > 0) { c = Tcl_NewStringObj("./", 2); Tcl_AppendToObj(c, q, (int)(f - q)); }
        else c = Tcl_NewStringObj(q, (int)(f - q));
        Tcl_ListObjAppendElement(0, r, c);
        k++;
        q = f;
    }
    if (lenPtr) *lenPtr = k;
    return r;
}

/* ================================================================ o sistema de arquivos nativo */
static const char *nat(Tcl_Obj *p) { const char *s = Tcl_FSGetNativePath(p); return s ? s : ""; }
static int nat_no_fs(Tcl_Obj *p, ClientData *cd) {
    int n;
    Tcl_GetStringFromObj(p, &n);
    if (!n) return -1;
    *cd = 0;
    return TCL_OK;
}
static ClientData nat_dup(ClientData cd) { return cd ? strdup((const char *)cd) : 0; }
static void nat_livra(ClientData cd) { free(cd); }
static Tcl_Obj *nat_para_norm(ClientData cd) { return Tcl_NewStringObj(cd ? (const char *)cd : "", -1); }
static ClientData nat_cria(Tcl_Obj *p) {
    Tcl_Obj *n = Tcl_FSGetNormalizedPath(0, p);
    return n ? strdup(Tcl_GetString(n)) : 0;
}
static int nat_normaliza(Tcl_Interp *interp, Tcl_Obj *p, int ponto) {
    (void)interp; (void)ponto;
    const char *s = Tcl_GetString(p);
    if (s[0] != '/') return 0;
    char *n = normaliza_texto(s);
    if (!Tcl_IsShared(p)) Tcl_SetStringObj(p, n, -1);
    int l = (int)strlen(n);
    free(n);
    return l;
}
static Tcl_Obj *nat_sep(Tcl_Obj *p) { (void)p; return Tcl_NewStringObj("/", 1); }
static int nat_stat(Tcl_Obj *p, Tcl_StatBuf *b) { return stat(nat(p), b); }
static int nat_lstat(Tcl_Obj *p, Tcl_StatBuf *b) { return lstat(nat(p), b); }
static int nat_acesso(Tcl_Obj *p, int m) { return access(nat(p), m); }
static Tcl_Channel nat_abre(Tcl_Interp *interp, Tcl_Obj *p, int modo, int perm) {
    char fl[96];
    int a = modo & (O_RDONLY | O_WRONLY | O_RDWR);
    strcpy(fl, a == O_RDWR ? "RDWR" : a == O_WRONLY ? "WRONLY" : "RDONLY");
    if (modo & O_CREAT) strcat(fl, " CREAT");
    if (modo & O_EXCL) strcat(fl, " EXCL");
    if (modo & O_TRUNC) strcat(fl, " TRUNC");
    if (modo & O_APPEND) strcat(fl, " APPEND");
    if (modo & O_NOCTTY) strcat(fl, " NOCTTY");
    if (modo & O_NONBLOCK) strcat(fl, " NONBLOCK");
    return Tcl_OpenFileChannel(interp, nat(p), fl, perm);
}
static int tipos_casam(const char *caminho, const char *nome, Tcl_GlobTypeData *t) {
    if (!t) return 1;
    if (t->perm) {
        if ((t->perm & TCL_GLOB_PERM_RONLY) && access(caminho, W_OK) == 0) return 0;
        if ((t->perm & TCL_GLOB_PERM_HIDDEN) && nome[0] != '.') return 0;
        if ((t->perm & TCL_GLOB_PERM_R) && access(caminho, R_OK) != 0) return 0;
        if ((t->perm & TCL_GLOB_PERM_W) && access(caminho, W_OK) != 0) return 0;
        if ((t->perm & TCL_GLOB_PERM_X) && access(caminho, X_OK) != 0) return 0;
    }
    /* tipo e criador do Finder: o libSystem do mOS não guarda FinderInfo, então nenhum arquivo os tem */
    if (t->macType || t->macCreator) return 0;
    if (t->type) {
        struct stat st;
        int ok = 0;
        if (stat(caminho, &st) == 0) {
            if ((t->type & TCL_GLOB_TYPE_BLOCK) && S_ISBLK(st.st_mode)) ok = 1;
            if ((t->type & TCL_GLOB_TYPE_CHAR) && S_ISCHR(st.st_mode)) ok = 1;
            if ((t->type & TCL_GLOB_TYPE_DIR) && S_ISDIR(st.st_mode)) ok = 1;
            if ((t->type & TCL_GLOB_TYPE_PIPE) && S_ISFIFO(st.st_mode)) ok = 1;
            if ((t->type & TCL_GLOB_TYPE_FILE) && S_ISREG(st.st_mode)) ok = 1;
            if ((t->type & TCL_GLOB_TYPE_SOCK) && S_ISSOCK(st.st_mode)) ok = 1;
        }
        if (!ok && (t->type & TCL_GLOB_TYPE_LINK) && lstat(caminho, &st) == 0 && S_ISLNK(st.st_mode)) ok = 1;
        if (!ok) return 0;
    }
    return 1;
}
static int nat_casa(Tcl_Interp *interp, Tcl_Obj *res, Tcl_Obj *p, const char *padrao, Tcl_GlobTypeData *t) {
    (void)interp;
    if (t && t->type == TCL_GLOB_TYPE_MOUNT) return TCL_OK;     /* o nativo não tem pontos de montagem a listar */
    if (!padrao || !*padrao) {
        const char *c = nat(p);
        struct stat st;
        if (lstat(c, &st) != 0) return TCL_OK;
        const char *nome = strrchr(c, '/');
        nome = nome ? nome + 1 : c;
        if (tipos_casam(c, nome, t)) Tcl_ListObjAppendElement(0, res, p);
        return TCL_OK;
    }
    int ln;
    Tcl_GetStringFromObj(p, &ln);
    const char *dir = ln ? nat(p) : ".";
    DIR *d = opendir(*dir ? dir : ".");
    if (!d) return TCL_OK;
    int ocultos = padrao[0] == '.' || (t && (t->perm & TCL_GLOB_PERM_HIDDEN));
    struct dirent *e;
    size_t ld = strlen(dir);
    while ((e = readdir(d))) {
        const char *nome = e->d_name;
        if (nome[0] == '.' && !ocultos) continue;
        if (!Tcl_StringMatch(nome, padrao)) continue;
        char *cheio = malloc(ld + strlen(nome) + 2);
        strcpy(cheio, dir);
        if (ld && dir[ld - 1] != '/') strcat(cheio, "/");
        strcat(cheio, nome);
        int ok = tipos_casam(cheio, nome, t);
        free(cheio);
        if (!ok) continue;
        Tcl_Obj *no = Tcl_NewStringObj(nome, -1);
        if (ln) {
            Tcl_IncrRefCount(no);
            Tcl_ListObjAppendElement(0, res, Tcl_FSJoinToPath(p, 1, &no));
            Tcl_DecrRefCount(no);
        } else Tcl_ListObjAppendElement(0, res, no);
    }
    closedir(d);
    return TCL_OK;
}
static int nat_utime(Tcl_Obj *p, struct utimbuf *u) {
    if (!u) return utimes(nat(p), 0);
    struct timeval tv[2] = {{u->actime, 0}, {u->modtime, 0}};
    return utimes(nat(p), tv);
}
static Tcl_Obj *nat_link(Tcl_Obj *p, Tcl_Obj *alvo, int tipo) {
    const char *c = nat(p);
    if (!alvo) {
        char b[1024];
        ssize_t n = readlink(c, b, sizeof b - 1);
        if (n < 0) return 0;
        Tcl_Obj *r = Tcl_NewStringObj(b, (int)n);
        Tcl_IncrRefCount(r);
        return r;
    }
    struct stat st;
    if (lstat(c, &st) == 0) { MOS_ERRNO = EEXIST; return 0; }
    const char *a = Tcl_GetString(alvo);
    const char *an = nat(alvo);
    if (stat(an, &st) != 0) { MOS_ERRNO = ENOENT; return 0; }
    int r;
    if (tipo & TCL_CREATE_HARD_LINK && !(tipo & TCL_CREATE_SYMBOLIC_LINK)) r = link(an, c);
    else if (tipo & TCL_CREATE_SYMBOLIC_LINK) r = symlink(a, c);
    else { r = symlink(a, c); if (r) r = link(an, c); }
    if (r) return 0;
    Tcl_IncrRefCount(alvo);
    return alvo;
}
static Tcl_Obj *nat_volumes(void) { Tcl_Obj *r = Tcl_NewStringObj("/", 1); Tcl_IncrRefCount(r); return r; }

/* atributos do unix: -group -owner -permissions */
static const char *g_atr_nat[] = {"-group", "-owner", "-permissions", 0};
static const char **nat_atr_nomes(Tcl_Obj *p, Tcl_Obj **ref) { (void)p; (void)ref; return g_atr_nat; }
static int nat_atr_le(Tcl_Interp *interp, int idx, Tcl_Obj *p, Tcl_Obj **r) {
    struct stat st;
    if (stat(nat(p), &st) != 0)
        return mos_tcl12f_erro_posix(interp, "could not read \"%s\"", Tcl_GetString(p));
    char b[64];
    if (idx == 0) {
        struct group *g = getgrgid(st.st_gid);
        if (g && g->gr_name) *r = Tcl_NewStringObj(g->gr_name, -1);
        else *r = Tcl_NewLongObj((long)st.st_gid);
    } else if (idx == 1) {
        struct passwd *pw = getpwuid(st.st_uid);
        if (pw && pw->pw_name) *r = Tcl_NewStringObj(pw->pw_name, -1);
        else *r = Tcl_NewLongObj((long)st.st_uid);
    } else {
        snprintf(b, sizeof b, "%0#5o", (unsigned)(st.st_mode & 07777));
        *r = Tcl_NewStringObj(b, -1);
    }
    return TCL_OK;
}
/* "0755", "rwxr-xr-x" ou "u+x,go-w" (sobre o modo atual) */
static int le_permissoes(const char *s, unsigned atual, unsigned *res) {
    char *e;
    if (*s >= '0' && *s <= '7') {
        unsigned long v = strtoul(s, &e, 8);
        if (*e || v > 07777) return 0;
        *res = (unsigned)v;
        return 1;
    }
    if (strlen(s) == 9 && strspn(s, "rwx-sStT") == 9) {
        unsigned m = 0;
        static const unsigned bits[9] = {0400, 0200, 0100, 040, 020, 010, 04, 02, 01};
        for (int i = 0; i < 9; i++) {
            char c = s[i];
            if (c == '-') continue;
            if (i % 3 == 2) {
                if (c == 'x') m |= bits[i];
                else if (c == 's' || c == 't') m |= bits[i] | (i == 2 ? 04000 : i == 5 ? 02000 : 01000);
                else if (c == 'S' || c == 'T') m |= (i == 2 ? 04000 : i == 5 ? 02000 : 01000);
                else return 0;
            } else if ((i % 3 == 0 && c == 'r') || (i % 3 == 1 && c == 'w')) m |= bits[i];
            else return 0;
        }
        *res = m;
        return 1;
    }
    unsigned m = atual & 07777;
    const char *p = s;
    while (*p) {
        unsigned quem = 0;
        while (*p == 'u' || *p == 'g' || *p == 'o' || *p == 'a') {
            quem |= *p == 'u' ? 04700 : *p == 'g' ? 02070 : *p == 'o' ? 01007 : 07777;
            p++;
        }
        if (!quem) quem = 07777;
        char op = *p++;
        if (op != '+' && op != '-' && op != '=') return 0;
        unsigned o = 0;
        while (*p && *p != ',') {
            if (*p == 'r') o |= 0444;
            else if (*p == 'w') o |= 0222;
            else if (*p == 'x') o |= 0111;
            else if (*p == 's') o |= 06000;
            else if (*p == 't') o |= 01000;
            else return 0;
            p++;
        }
        o &= quem;
        if (op == '+') m |= o;
        else if (op == '-') m &= ~o;
        else m = (m & ~quem) | o;
        if (*p == ',') p++;
    }
    *res = m;
    return 1;
}
static int nat_atr_poe(Tcl_Interp *interp, int idx, Tcl_Obj *p, Tcl_Obj *v) {
    const char *c = nat(p), *s = Tcl_GetString(v);
    if (idx == 0 || idx == 1) {
        long n;
        char *e;
        n = strtol(s, &e, 10);
        if (*s == 0 || *e) {
            if (idx == 0) {
                struct group *g = getgrnam(s);
                if (!g) { mos_tcl12f_erro(interp, "could not set group for file \"%s\": group \"%s\" does not exist", Tcl_GetString(p), s); return TCL_ERROR; }
                n = (long)g->gr_gid;
            } else {
                struct passwd *pw = getpwnam(s);
                if (!pw) { mos_tcl12f_erro(interp, "could not set owner for file \"%s\": user \"%s\" does not exist", Tcl_GetString(p), s); return TCL_ERROR; }
                n = (long)pw->pw_uid;
            }
        }
        int r = idx == 0 ? chown(c, (uid_t)-1, (gid_t)n) : chown(c, (uid_t)n, (gid_t)-1);
        if (r) return mos_tcl12f_erro_posix(interp, "could not set %s for file \"%s\"", idx ? "owner" : "group", Tcl_GetString(p));
        return TCL_OK;
    }
    struct stat st;
    if (stat(c, &st) != 0) return mos_tcl12f_erro_posix(interp, "could not read \"%s\"", Tcl_GetString(p));
    unsigned m;
    if (!le_permissoes(s, st.st_mode, &m)) {
        mos_tcl12f_erro(interp, "unknown permission string format \"%s\"", s);
        return TCL_ERROR;
    }
    if (chmod(c, (mode_t)m)) return mos_tcl12f_erro_posix(interp, "could not set permissions for file \"%s\"", Tcl_GetString(p));
    return TCL_OK;
}
static int nat_mkdir(Tcl_Obj *p) { return mkdir(nat(p), 0777); }
static int nat_unlink(Tcl_Obj *p) { return unlink(nat(p)); }
static int nat_rename(Tcl_Obj *a, Tcl_Obj *b) { return rename(nat(a), nat(b)); }

static int copia_arquivo(const char *s, const char *d) {
    struct stat ss, ds;
    if (lstat(s, &ss) != 0) return -1;
    if (lstat(d, &ds) == 0 && S_ISDIR(ds.st_mode)) { MOS_ERRNO = EISDIR; return -1; }
    if (S_ISDIR(ss.st_mode)) { MOS_ERRNO = EISDIR; return -1; }
    if (S_ISLNK(ss.st_mode)) {
        char b[1024];
        ssize_t n = readlink(s, b, sizeof b - 1);
        if (n < 0) return -1;
        b[n] = 0;
        unlink(d);
        return symlink(b, d);
    }
    if (S_ISFIFO(ss.st_mode)) { unlink(d); return mkfifo(d, ss.st_mode & 07777); }
    int fs = open(s, O_RDONLY);
    if (fs < 0) return -1;
    int fd = open(d, O_WRONLY | O_CREAT | O_TRUNC, 0600);
    if (fd < 0) { int e = MOS_ERRNO; close(fs); MOS_ERRNO = e; return -1; }
    char *buf = malloc(65536);
    ssize_t n;
    int erro = 0;
    while ((n = read(fs, buf, 65536)) > 0) {
        char *q = buf;
        while (n > 0) {
            ssize_t w = write(fd, q, (size_t)n);
            if (w <= 0) { erro = 1; break; }
            q += w; n -= w;
        }
        if (erro) break;
    }
    if (n < 0) erro = 1;
    int e = MOS_ERRNO;
    free(buf);
    close(fs);
    close(fd);
    if (erro) { MOS_ERRNO = e; return -1; }
    chmod(d, ss.st_mode & 07777);
    struct timeval tv[2] = {{ss.st_atimespec.tv_sec, 0}, {ss.st_mtimespec.tv_sec, 0}};
    utimes(d, tv);
    return 0;
}
static int nat_copia(Tcl_Obj *a, Tcl_Obj *b) { return copia_arquivo(nat(a), nat(b)); }
static char *junta2(const char *a, const char *b) {
    char *r = malloc(strlen(a) + strlen(b) + 2);
    strcpy(r, a);
    if (*a && a[strlen(a) - 1] != '/') strcat(r, "/");
    strcat(r, b);
    return r;
}
static int copia_arvore(const char *s, const char *d, char **falha) {
    struct stat ss;
    if (lstat(s, &ss) != 0) { *falha = strdup(s); return -1; }
    if (!S_ISDIR(ss.st_mode)) {
        if (copia_arquivo(s, d)) { *falha = strdup(d); return -1; }
        return 0;
    }
    if (mkdir(d, 0700) != 0) {
        struct stat ds;
        if (!(MOS_ERRNO == EEXIST && stat(d, &ds) == 0 && S_ISDIR(ds.st_mode))) { *falha = strdup(d); return -1; }
    }
    DIR *dir = opendir(s);
    if (!dir) { *falha = strdup(s); return -1; }
    struct dirent *e;
    int r = 0;
    while (!r && (e = readdir(dir))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char *ns = junta2(s, e->d_name), *nd = junta2(d, e->d_name);
        r = copia_arvore(ns, nd, falha);
        free(ns);
        free(nd);
    }
    int ee = MOS_ERRNO;
    closedir(dir);
    if (r) { MOS_ERRNO = ee; return -1; }
    chmod(d, ss.st_mode & 07777);
    struct timeval tv[2] = {{ss.st_atimespec.tv_sec, 0}, {ss.st_mtimespec.tv_sec, 0}};
    utimes(d, tv);
    return 0;
}
static int nat_copia_dir(Tcl_Obj *a, Tcl_Obj *b, Tcl_Obj **err) {
    char *f = 0;
    if (copia_arvore(nat(a), nat(b), &f) == 0) return 0;
    int e = MOS_ERRNO;
    if (err) { *err = Tcl_NewStringObj(f ? f : Tcl_GetString(a), -1); Tcl_IncrRefCount(*err); }
    free(f);
    MOS_ERRNO = e;
    return -1;
}
static int apaga_arvore(const char *c, char **falha) {
    struct stat st;
    if (lstat(c, &st) != 0) { *falha = strdup(c); return -1; }
    if (!S_ISDIR(st.st_mode)) {
        if (unlink(c)) { *falha = strdup(c); return -1; }
        return 0;
    }
    if (rmdir(c) == 0) return 0;
    if ((st.st_mode & 0700) != 0700) chmod(c, st.st_mode | 0700);
    DIR *d = opendir(c);
    if (!d) { *falha = strdup(c); return -1; }
    struct dirent *e;
    int r = 0;
    while (!r && (e = readdir(d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        char *n = junta2(c, e->d_name);
        r = apaga_arvore(n, falha);
        free(n);
    }
    int ee = MOS_ERRNO;
    closedir(d);
    if (r) { MOS_ERRNO = ee; return -1; }
    if (rmdir(c)) { *falha = strdup(c); return -1; }
    return 0;
}
static int nat_rmdir(Tcl_Obj *p, int rec, Tcl_Obj **err) {
    const char *c = nat(p);
    if (rmdir(c) == 0) return 0;
    int e = MOS_ERRNO;
    if (e == EEXIST) e = ENOTEMPTY;
    if (rec && e == ENOTEMPTY) {
        char *f = 0;
        if (apaga_arvore(c, &f) == 0) return 0;
        e = MOS_ERRNO;
        if (err) { *err = Tcl_NewStringObj(f ? f : c, -1); Tcl_IncrRefCount(*err); }
        free(f);
        MOS_ERRNO = e;
        return -1;
    }
    if (err) { *err = p; Tcl_IncrRefCount(p); }
    MOS_ERRNO = e;
    return -1;
}
static void nat_descarrega(Tcl_LoadHandle h) { if (h) dlclose((void *)h); }
static int nat_carrega(Tcl_Interp *interp, Tcl_Obj *p, Tcl_LoadHandle *h, Tcl_FSUnloadFileProc **desc) {
    void *d = dlopen(nat(p), RTLD_NOW | RTLD_GLOBAL);
    if (!d) {
        const char *m = dlerror();
        mos_tcl12f_erro(interp, "couldn't load file \"%s\": %s", Tcl_GetString(p), m ? m : "unknown error");
        return TCL_ERROR;
    }
    *h = (Tcl_LoadHandle)d;
    if (desc) *desc = nat_descarrega;
    return TCL_OK;
}
static Tcl_Obj *nat_cwd(Tcl_Interp *interp) {
    char b[1024];
    if (!getcwd(b, sizeof b)) {
        if (interp) mos_tcl12f_erro_posix(interp, "error getting working directory name");
        return 0;
    }
    Tcl_Obj *r = Tcl_NewStringObj(b, -1);
    Tcl_IncrRefCount(r);
    return r;
}
static int nat_chdir(Tcl_Obj *p) { return chdir(nat(p)); }

static Tcl_Filesystem g_nativo = {
    "native", sizeof(Tcl_Filesystem), TCL_FILESYSTEM_VERSION_1,
    nat_no_fs, nat_dup, nat_livra, nat_para_norm, nat_cria, nat_normaliza,
    0 /* filesystemPathType: o unix do Tcl não dá tipo */, nat_sep,
    nat_stat, nat_acesso, nat_abre, nat_casa, nat_utime, nat_link, nat_volumes,
    nat_atr_nomes, nat_atr_le, nat_atr_poe, nat_mkdir, nat_rmdir, nat_unlink, nat_copia, nat_rename, nat_copia_dir,
    nat_lstat, nat_carrega, nat_cwd, nat_chdir,
};

/* ================================================================ rotinas públicas que despacham */
#define FS_DE(p, campo, falha)                                          \
    Tcl_Filesystem *f = Tcl_FSGetFileSystemForPath(p);                  \
    if (!f || !f->campo) { MOS_ERRNO = ENOENT; return falha; }

int Tcl_FSStat(Tcl_Obj *p, Tcl_StatBuf *b) { FS_DE(p, statProc, -1) return f->statProc(p, b); }
int Tcl_FSLstat(Tcl_Obj *p, Tcl_StatBuf *b) {
    Tcl_Filesystem *f = Tcl_FSGetFileSystemForPath(p);
    if (!f) { MOS_ERRNO = ENOENT; return -1; }
    if (f->lstatProc) return f->lstatProc(p, b);
    if (f->statProc) return f->statProc(p, b);
    MOS_ERRNO = ENOENT;
    return -1;
}
int Tcl_FSAccess(Tcl_Obj *p, int m) { FS_DE(p, accessProc, -1) return f->accessProc(p, m); }
int Tcl_FSUtime(Tcl_Obj *p, struct utimbuf *u) { FS_DE(p, utimeProc, -1) return f->utimeProc(p, u); }
int Tcl_FSCreateDirectory(Tcl_Obj *p) { FS_DE(p, createDirectoryProc, -1) return f->createDirectoryProc(p); }
int Tcl_FSDeleteFile(Tcl_Obj *p) { FS_DE(p, deleteFileProc, -1) return f->deleteFileProc(p); }
Tcl_Obj *Tcl_FSLink(Tcl_Obj *p, Tcl_Obj *alvo, int tipo) { FS_DE(p, linkProc, (Tcl_Obj *)0) return f->linkProc(p, alvo, tipo); }
const char **Tcl_FSFileAttrStrings(Tcl_Obj *p, Tcl_Obj **ref) {
    FS_DE(p, fileAttrStringsProc, (const char **)0)
    return f->fileAttrStringsProc(p, ref);
}
int Tcl_FSFileAttrsGet(Tcl_Interp *interp, int idx, Tcl_Obj *p, Tcl_Obj **r) {
    FS_DE(p, fileAttrsGetProc, -1)
    return f->fileAttrsGetProc(interp, idx, p, r);
}
int Tcl_FSFileAttrsSet(Tcl_Interp *interp, int idx, Tcl_Obj *p, Tcl_Obj *v) {
    FS_DE(p, fileAttrsSetProc, -1)
    return f->fileAttrsSetProc(interp, idx, p, v);
}
int Tcl_FSRenameFile(Tcl_Obj *a, Tcl_Obj *b) {
    Tcl_Filesystem *fa = Tcl_FSGetFileSystemForPath(a), *fb = Tcl_FSGetFileSystemForPath(b);
    if (!fa || fa != fb || !fa->renameFileProc) { MOS_ERRNO = EXDEV; return -1; }
    return fa->renameFileProc(a, b);
}
int Tcl_FSCopyDirectory(Tcl_Obj *a, Tcl_Obj *b, Tcl_Obj **err) {
    Tcl_Filesystem *fa = Tcl_FSGetFileSystemForPath(a), *fb = Tcl_FSGetFileSystemForPath(b);
    if (!fa || fa != fb || !fa->copyDirectoryProc) { MOS_ERRNO = EXDEV; return -1; }
    return fa->copyDirectoryProc(a, b, err);
}
Tcl_Obj *Tcl_FSGetCwd(Tcl_Interp *interp);
int Tcl_FSRemoveDirectory(Tcl_Obj *p, int rec, Tcl_Obj **err) {
    Tcl_Filesystem *f = Tcl_FSGetFileSystemForPath(p);
    if (!f || !f->removeDirectoryProc) { MOS_ERRNO = ENOENT; return -1; }
    if (rec) {                                        /* não apague o diretório em que estamos: suba antes */
        Tcl_Obj *cwd = Tcl_FSGetCwd(0);
        Tcl_Obj *n = Tcl_FSGetNormalizedPath(0, p);
        if (cwd && n) {
            const char *c = Tcl_GetString(cwd), *d = Tcl_GetString(n);
            size_t ld = strlen(d);
            if (!strncmp(c, d, ld) && (c[ld] == 0 || c[ld] == '/')) {
                char *pai = strdup(d);
                apara_ultimo(pai);
                Tcl_Obj *po = Tcl_NewStringObj(pai, -1);
                Tcl_IncrRefCount(po);
                Tcl_FSChdir(po);
                Tcl_DecrRefCount(po);
                free(pai);
            }
        }
        if (cwd) Tcl_DecrRefCount(cwd);
    }
    return f->removeDirectoryProc(p, rec, err);
}

/* cópia por canais entre sistemas de arquivos diferentes */
static int copia_por_canais(Tcl_Obj *a, Tcl_Obj *b) {
    Tcl_Channel in = Tcl_FSOpenFileChannel(0, a, "r", 0666);
    if (!in) return -1;
    Tcl_Channel out = Tcl_FSOpenFileChannel(0, b, "w", 0666);
    if (!out) { int e = MOS_ERRNO; Tcl_Close(0, in); MOS_ERRNO = e; return -1; }
    Tcl_SetChannelOption(0, in, "-translation", "binary");
    Tcl_SetChannelOption(0, out, "-translation", "binary");
    char *buf = malloc(65536);
    int n, erro = 0;
    while ((n = Tcl_Read(in, buf, 65536)) > 0)
        if (Tcl_Write(out, buf, n) != n) { erro = 1; break; }
    if (n < 0) erro = 1;
    free(buf);
    Tcl_Close(0, in);
    if (Tcl_Close(0, out) != TCL_OK) erro = 1;
    if (erro) return -1;
    Tcl_StatBuf st;
    if (Tcl_FSStat(a, &st) == 0) {
        struct utimbuf u = {st.st_atimespec.tv_sec, st.st_mtimespec.tv_sec};
        Tcl_FSUtime(b, &u);
    }
    return 0;
}
int Tcl_FSCopyFile(Tcl_Obj *a, Tcl_Obj *b) {
    Tcl_Filesystem *fa = Tcl_FSGetFileSystemForPath(a), *fb = Tcl_FSGetFileSystemForPath(b);
    if (!fa) { MOS_ERRNO = ENOENT; return -1; }
    if (fa == fb && fa->copyFileProc) {
        int r = fa->copyFileProc(a, b);
        if (r == 0 || MOS_ERRNO != EXDEV) return r;
    }
    Tcl_StatBuf st;
    if (Tcl_FSStat(a, &st) != 0) return -1;
    if (S_ISDIR(st.st_mode)) { MOS_ERRNO = EISDIR; return -1; }
    return copia_por_canais(a, b);
}

Tcl_Obj *Tcl_FSGetCwd(Tcl_Interp *interp) {
    Tcl_MutexLock(&g_mfs);
    Tcl_Obj *v = g_cwd_virtual;
    if (v) Tcl_IncrRefCount(v);
    Tcl_MutexUnlock(&g_mfs);
    if (v) return v;
    return nat_cwd(interp);
}
int Tcl_FSChdir(Tcl_Obj *p) {
    Tcl_Filesystem *f = Tcl_FSGetFileSystemForPath(p);
    if (!f) { MOS_ERRNO = ENOENT; return -1; }
    Tcl_Obj *n = Tcl_FSGetNormalizedPath(0, p);
    if (!n) { MOS_ERRNO = ENOENT; return -1; }
    Tcl_IncrRefCount(n);
    int r;
    if (f->chdirProc) r = f->chdirProc(p);
    else {                                            /* sem chdirProc: aceita se é um diretório legível */
        Tcl_StatBuf st;
        r = -1;
        if (Tcl_FSStat(p, &st) == 0) {
            if (!S_ISDIR(st.st_mode)) MOS_ERRNO = ENOTDIR;
            else if (Tcl_FSAccess(p, R_OK) == 0) r = 0;
        }
    }
    if (r == 0) {
        Tcl_MutexLock(&g_mfs);
        if (g_cwd_virtual) Tcl_DecrRefCount(g_cwd_virtual);
        g_cwd_virtual = 0;
        if (f != &g_nativo) { g_cwd_virtual = Tcl_NewStringObj(Tcl_GetString(n), -1); Tcl_IncrRefCount(g_cwd_virtual); }
        g_epoca_cwd++;
        Tcl_MutexUnlock(&g_mfs);
    }
    Tcl_DecrRefCount(n);
    return r;
}

int Tcl_FSMatchInDirectory(Tcl_Interp *interp, Tcl_Obj *res, Tcl_Obj *p, const char *padrao, Tcl_GlobTypeData *t) {
    if (t && (t->type & TCL_GLOB_TYPE_MOUNT)) {       /* volumes dos sistemas de arquivos virtuais dentro de p */
        Tcl_Obj *base = p && *Tcl_GetString(p) ? Tcl_FSGetNormalizedPath(interp, p) : 0;
        const char *bs = base ? Tcl_GetString(base) : 0;
        Tcl_MutexLock(&g_mfs);
        RegFs *lista = g_regs;
        Tcl_MutexUnlock(&g_mfs);
        for (RegFs *f = lista; f; f = f->prox) {
            if (f->fs == &g_nativo || !f->fs->listVolumesProc) continue;
            Tcl_Obj *v = f->fs->listVolumesProc();
            if (!v) continue;
            int n;
            Tcl_Obj **e;
            if (Tcl_ListObjGetElements(0, v, &n, &e) == TCL_OK)
                for (int i = 0; i < n; i++) {
                    char *vs = strdup(Tcl_GetString(e[i]));
                    size_t lv = strlen(vs);
                    while (lv > 1 && vs[lv - 1] == '/') vs[--lv] = 0;
                    char *barra = strrchr(vs, '/');
                    const char *tail = barra ? barra + 1 : vs;
                    int dentro = !bs || (barra && (size_t)(barra - vs) == strlen(bs) && !strncmp(vs, bs, strlen(bs)))
                                 || (barra == vs && !strcmp(bs, "/"));
                    if (dentro && (!padrao || Tcl_StringMatch(tail, padrao))) Tcl_ListObjAppendElement(0, res, e[i]);
                    free(vs);
                }
            Tcl_DecrRefCount(v);
        }
        if (t->type == TCL_GLOB_TYPE_MOUNT) return TCL_OK;
    }
    int ln = 0;
    if (p) Tcl_GetStringFromObj(p, &ln);
    if (!p || !ln) {                                   /* relativo ao diretório atual; os resultados ficam relativos */
        Tcl_Obj *cwd = Tcl_FSGetCwd(interp);
        if (!cwd) return TCL_ERROR;
        Tcl_Filesystem *f = Tcl_FSGetFileSystemForPath(cwd);
        if (!f || !f->matchInDirectoryProc) { Tcl_DecrRefCount(cwd); return TCL_OK; }
        if (f == &g_nativo) {
            Tcl_DecrRefCount(cwd);
            Tcl_Obj *vazio = Tcl_NewObj();
            Tcl_IncrRefCount(vazio);
            int r = nat_casa(interp, res, vazio, padrao, t);
            Tcl_DecrRefCount(vazio);
            return r;
        }
        Tcl_Obj *tmp = Tcl_NewListObj(0, 0);
        Tcl_IncrRefCount(tmp);
        int r = f->matchInDirectoryProc(interp, tmp, cwd, padrao, t);
        int lc;
        const char *cs = Tcl_GetStringFromObj(cwd, &lc);
        int n;
        Tcl_Obj **e;
        if (r == TCL_OK && Tcl_ListObjGetElements(0, tmp, &n, &e) == TCL_OK)
            for (int i = 0; i < n; i++) {
                const char *s = Tcl_GetString(e[i]);
                if (!strncmp(s, cs, (size_t)lc)) { s += lc; while (*s == '/') s++; }
                Tcl_ListObjAppendElement(0, res, Tcl_NewStringObj(s, -1));
            }
        Tcl_DecrRefCount(tmp);
        Tcl_DecrRefCount(cwd);
        return r;
    }
    Tcl_Filesystem *f = Tcl_FSGetFileSystemForPath(p);
    if (!f || !f->matchInDirectoryProc) return TCL_OK;
    return f->matchInDirectoryProc(interp, res, p, padrao, t);
}

Tcl_Channel Tcl_FSOpenFileChannel(Tcl_Interp *interp, Tcl_Obj *p, const char *modo, int perm) {
    Tcl_Filesystem *f = Tcl_FSGetFileSystemForPath(p);
    if (!f || !f->openFileChannelProc) {
        MOS_ERRNO = ENOENT;
        if (interp) mos_tcl12f_erro_posix(interp, "couldn't open \"%s\"", Tcl_GetString(p));
        return 0;
    }
    int busca, bin;
    int m = mos_tcl12f_modo(interp, modo, &busca, &bin);
    if (m < 0) return 0;
    Tcl_Channel c = f->openFileChannelProc(interp, p, m, perm);
    if (!c) return 0;
    if (busca && Tcl_Seek(c, 0, SEEK_END) < 0) {
        if (interp) mos_tcl12f_erro_posix(interp, "could not seek to end of file while opening \"%s\"", Tcl_GetString(p));
        Tcl_Close(0, c);
        return 0;
    }
    if (bin) Tcl_SetChannelOption(interp, c, "-translation", "binary");
    return c;
}

/* ---------------------------------------------------------------- load */
static void descarrega_temp(Tcl_LoadHandle h) { if (h) dlclose((void *)h); }
static void *acha_simbolo(void *h, const char *s) {
    if (!h || !s) return 0;
    void *r = dlsym(h, s);
    if (!r) {
        char b[256];
        snprintf(b, sizeof b, "_%s", s);
        r = dlsym(h, b);
    }
    return r;
}
int Tcl_FSLoadFile(Tcl_Interp *interp, Tcl_Obj *p, const char *s1, const char *s2, Tcl_PackageInitProc **p1,
                   Tcl_PackageInitProc **p2, Tcl_LoadHandle *h, Tcl_FSUnloadFileProc **desc) {
    Tcl_Filesystem *f = Tcl_FSGetFileSystemForPath(p);
    if (!f) {
        MOS_ERRNO = ENOENT;
        return mos_tcl12f_erro_posix(interp, "couldn't load file \"%s\"", Tcl_GetString(p));
    }
    Tcl_LoadHandle lh = 0;
    Tcl_FSUnloadFileProc *dp = 0;
    int r = TCL_ERROR;
    if (f->loadFileProc) {
        r = f->loadFileProc(interp, p, &lh, &dp);
        if (r != TCL_OK && Tcl_GetErrno() != EXDEV) return r;
    }
    if (r != TCL_OK) {
        if (f == &g_nativo) return r;
        /* sistema de arquivos virtual: copia para um temporário nativo e carrega dele */
        const char *tmp = getenv("TMPDIR");
        char modelo[1024];
        snprintf(modelo, sizeof modelo, "%s/tcl_XXXXXX", tmp && *tmp ? tmp : "/tmp");
        int fd = mkstemp(modelo);
        if (fd < 0) return mos_tcl12f_erro_posix(interp, "couldn't create temporary file for \"%s\"", Tcl_GetString(p));
        close(fd);
        Tcl_Obj *to = Tcl_NewStringObj(modelo, -1);
        Tcl_IncrRefCount(to);
        if (copia_por_canais(p, to) != 0) {
            unlink(modelo);
            Tcl_DecrRefCount(to);
            return mos_tcl12f_erro_posix(interp, "couldn't load file \"%s\"", Tcl_GetString(p));
        }
        chmod(modelo, 0700);
        Tcl_ResetResult(interp);
        r = nat_carrega(interp, to, &lh, &dp);
        unlink(modelo);                               /* o dyld mantém o mapeamento */
        Tcl_DecrRefCount(to);
        if (r != TCL_OK) return r;
        dp = descarrega_temp;
    }
    if (p1) *p1 = (Tcl_PackageInitProc *)acha_simbolo((void *)lh, s1);
    if (p2) *p2 = (Tcl_PackageInitProc *)acha_simbolo((void *)lh, s2);
    if (h) *h = lh;
    if (desc) *desc = dp;
    return TCL_OK;
}

Tcl_StatBuf *Tcl_AllocStatBuf(void) {
    Tcl_StatBuf *b = (Tcl_StatBuf *)Tcl_Alloc(sizeof(Tcl_StatBuf));
    memset(b, 0, sizeof *b);
    return b;
}

/* ================================================================ source, script atual, partida */
typedef struct { Tcl_Obj *script; } EstadoFs;
static void livra_estado_fs(ClientData cd, Tcl_Interp *interp) {
    EstadoFs *e = (EstadoFs *)cd;
    void **v = mos_tcl12_vaga(interp, MOS_TCL12_VAGA_FS);
    if (v && *v == e) *v = 0;
    if (e->script) Tcl_DecrRefCount(e->script);
    Tcl_Free((char *)e);
}
static EstadoFs *estado_fs(Tcl_Interp *interp, int cria) {
    void **v = mos_tcl12_vaga(interp, MOS_TCL12_VAGA_FS);
    if (!v) return 0;
    if (!*v && cria) {
        EstadoFs *e = (EstadoFs *)Tcl_Alloc(sizeof *e);
        e->script = 0;
        *v = e;
        Tcl_CallWhenDeleted(interp, livra_estado_fs, e);
    }
    return (EstadoFs *)*v;
}
Tcl_Obj *mos_tcl12f_script(Tcl_Interp *interp) { EstadoFs *e = estado_fs(interp, 0); return e ? e->script : 0; }
void mos_tcl12f_script_def(Tcl_Interp *interp, Tcl_Obj *c) {
    EstadoFs *e = estado_fs(interp, 1);
    if (!e) return;
    if (c) Tcl_IncrRefCount(c);
    if (e->script) Tcl_DecrRefCount(e->script);
    e->script = c;
}

int mos_tcl12f_atualiza_retorno(Tcl_Interp *interp) {
    Tcl_Obj *op = Tcl_GetReturnOptions(interp, TCL_RETURN);
    if (!op) return TCL_RETURN;
    Tcl_IncrRefCount(op);
    Tcl_Obj *k = Tcl_NewStringObj("-level", -1), *v = 0;
    Tcl_IncrRefCount(k);
    int nivel = 1;
    if (Tcl_DictObjGet(0, op, k, &v) == TCL_OK && v) Tcl_GetIntFromObj(0, v, &nivel);
    nivel--;
    if (nivel < 0) nivel = 0;
    if (Tcl_IsShared(op)) {
        Tcl_Obj *d = Tcl_DuplicateObj(op);
        Tcl_DecrRefCount(op);
        op = d;
        Tcl_IncrRefCount(op);
    }
    Tcl_DictObjPut(0, op, k, Tcl_NewIntObj(nivel));
    Tcl_DecrRefCount(k);
    int r = Tcl_SetReturnOptions(interp, op);
    Tcl_DecrRefCount(op);
    return r;
}

int Tcl_FSEvalFileEx(Tcl_Interp *interp, Tcl_Obj *nome, const char *enc) {
    Tcl_StatBuf st;
    if (!Tcl_FSGetNormalizedPath(interp, nome)) return TCL_ERROR;
    if (Tcl_FSStat(nome, &st) != 0) {
        Tcl_SetErrno(MOS_ERRNO);
        return mos_tcl12f_erro_posix(interp, "couldn't read file \"%s\"", Tcl_GetString(nome));
    }
    Tcl_Channel c = Tcl_FSOpenFileChannel(interp, nome, "r", 0644);
    if (!c) {
        Tcl_ResetResult(interp);
        return mos_tcl12f_erro_posix(interp, "couldn't read file \"%s\"", Tcl_GetString(nome));
    }
    Tcl_SetChannelOption(interp, c, "-eofchar", "\032 {}");       /* ^Z encerra o script, como no Tcl */
    if (enc && Tcl_SetChannelOption(interp, c, "-encoding", enc) != TCL_OK) { Tcl_Close(interp, c); return TCL_ERROR; }
    Tcl_Obj *txt = Tcl_NewObj();
    Tcl_IncrRefCount(txt);
    if (Tcl_ReadChars(c, txt, -1, 0) < 0) {
        int e = Tcl_GetErrno();
        Tcl_Close(interp, c);
        Tcl_DecrRefCount(txt);
        Tcl_SetErrno(e);
        return mos_tcl12f_erro_posix(interp, "couldn't read file \"%s\"", Tcl_GetString(nome));
    }
    if (Tcl_Close(interp, c) != TCL_OK) { Tcl_DecrRefCount(txt); return TCL_ERROR; }
    Tcl_Obj *antigo = mos_tcl12f_script(interp);
    if (antigo) Tcl_IncrRefCount(antigo);
    mos_tcl12f_script_def(interp, nome);
    int r = Tcl_EvalObjEx(interp, txt, 0);
    mos_tcl12f_script_def(interp, antigo);
    if (antigo) Tcl_DecrRefCount(antigo);
    if (r == TCL_RETURN) r = mos_tcl12f_atualiza_retorno(interp);
    else if (r == TCL_ERROR) {
        char b[256];
        snprintf(b, sizeof b, "\n    (file \"%.150s\" line %d)", Tcl_GetString(nome), interp->errorLine);
        Tcl_AddErrorInfo(interp, b);
    }
    Tcl_DecrRefCount(txt);
    return r;
}
int Tcl_FSEvalFile(Tcl_Interp *interp, Tcl_Obj *nome) { return Tcl_FSEvalFileEx(interp, nome, 0); }
int Tcl_EvalFile(Tcl_Interp *interp, const char *nome) {
    Tcl_Obj *o = Tcl_NewStringObj(nome, -1);
    Tcl_IncrRefCount(o);
    int r = Tcl_FSEvalFileEx(interp, o, 0);
    Tcl_DecrRefCount(o);
    return r;
}

static Tcl_Obj *g_partida;
static char *g_partida_enc;
static Tcl_Mutex g_mpartida;
void Tcl_SetStartupScript(Tcl_Obj *p, const char *enc) {
    Tcl_MutexLock(&g_mpartida);
    if (p) Tcl_IncrRefCount(p);
    if (g_partida) Tcl_DecrRefCount(g_partida);
    g_partida = p;
    free(g_partida_enc);
    g_partida_enc = enc ? strdup(enc) : 0;
    Tcl_MutexUnlock(&g_mpartida);
}
Tcl_Obj *Tcl_GetStartupScript(const char **enc) {
    if (enc) *enc = g_partida_enc;
    return g_partida;
}

void Tcl_SourceRCFile(Tcl_Interp *interp) {
    const char *rc = Tcl_GetVar(interp, "tcl_rcFileName", TCL_GLOBAL_ONLY);
    if (!rc) return;
    Tcl_Obj *o = Tcl_NewStringObj(rc, -1);
    Tcl_IncrRefCount(o);
    Tcl_Obj *t = Tcl_FSGetTranslatedPath(interp, o);
    if (t) {
        if (Tcl_FSAccess(t, R_OK) == 0 && Tcl_FSEvalFile(interp, t) != TCL_OK) {
            Tcl_Channel err = Tcl_GetStdChannel(TCL_STDERR);
            if (err) {
                Tcl_WriteObj(err, Tcl_GetObjResult(interp));
                Tcl_WriteChars(err, "\n", 1);
            }
        }
        Tcl_DecrRefCount(t);
    }
    Tcl_DecrRefCount(o);
}
