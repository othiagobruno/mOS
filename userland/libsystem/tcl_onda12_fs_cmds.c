/*
 * mOS libSystem — Tcl.framework (Tcl 8.5 do macOS), onda 12: os comandos file, glob, cd, pwd, source e clock, e o
 * mos_tcl12_cmds_fs que registra todos os comandos desta parte (o F1 chama no Tcl_CreateInterp).
 * Código original do mOS (MIT), escrito a partir da documentação dos comandos do Tcl 8.5.
 *   - file e glob vão pela camada Tcl_FS* (tcl_onda12_fs.c), então valem para sistemas de arquivos registrados;
 *   - clock: seconds, milliseconds, microseconds, clicks e format/scan/add feitos em C (no Tcl de verdade eles
 *     estão no clock.tcl da biblioteca de scripts), com a localidade C e os fusos :localtime, :UTC/:GMT e ±hhmm.
 */
#include "tcl_onda12_fs_int.h"

/* ================================================================ apoio */
static int existe(Tcl_Obj *p, Tcl_StatBuf *st) { return Tcl_FSLstat(p, st) == 0; }
static int e_dir(Tcl_Obj *p) {
    Tcl_StatBuf st;
    return Tcl_FSStat(p, &st) == 0 && S_ISDIR(st.st_mode);
}
static const char *tipo_arquivo(unsigned m) {
    if (S_ISREG(m)) return "file";
    if (S_ISDIR(m)) return "directory";
    if (S_ISCHR(m)) return "characterSpecial";
    if (S_ISBLK(m)) return "blockSpecial";
    if (S_ISFIFO(m)) return "fifo";
    if (S_ISLNK(m)) return "link";
    if (S_ISSOCK(m)) return "socket";
    return "unknown";
}
static int erro_le(Tcl_Interp *interp, Tcl_Obj *p) {
    return mos_tcl12f_erro_posix(interp, "could not read \"%s\"", Tcl_GetString(p));
}
static int poe_stat(Tcl_Interp *interp, Tcl_Obj *var, Tcl_StatBuf *st) {
    struct { const char *k; Tcl_Obj *v; } c[] = {
        {"dev", Tcl_NewLongObj((long)st->st_dev)},
        {"ino", Tcl_NewWideIntObj((Tcl_WideInt)st->st_ino)},
        {"nlink", Tcl_NewLongObj((long)st->st_nlink)},
        {"uid", Tcl_NewLongObj((long)st->st_uid)},
        {"gid", Tcl_NewLongObj((long)st->st_gid)},
        {"size", Tcl_NewWideIntObj((Tcl_WideInt)st->st_size)},
        {"atime", Tcl_NewLongObj((long)st->st_atimespec.tv_sec)},
        {"mtime", Tcl_NewLongObj((long)st->st_mtimespec.tv_sec)},
        {"ctime", Tcl_NewLongObj((long)st->st_ctimespec.tv_sec)},
        {"mode", Tcl_NewIntObj((int)(st->st_mode & 07777))},
        {"type", Tcl_NewStringObj(tipo_arquivo(st->st_mode), -1)},
        {"blksize", Tcl_NewLongObj((long)st->st_blksize)},
        {"blocks", Tcl_NewWideIntObj((Tcl_WideInt)st->st_blocks)},
    };
    for (size_t i = 0; i < sizeof c / sizeof c[0]; i++) {
        Tcl_Obj *k = Tcl_NewStringObj(c[i].k, -1);
        Tcl_IncrRefCount(k);
        Tcl_Obj *r = Tcl_ObjSetVar2(interp, var, k, c[i].v, TCL_LEAVE_ERR_MSG);
        Tcl_DecrRefCount(k);
        if (!r) {
            for (size_t j = i + 1; j < sizeof c / sizeof c[0]; j++) { Tcl_IncrRefCount(c[j].v); Tcl_DecrRefCount(c[j].v); }
            return TCL_ERROR;
        }
    }
    return TCL_OK;
}

/* dirname / tail / extension / rootname, com as regras do Tcl */
static Tcl_Obj *dirname_de(Tcl_Obj *p) {
    int n;
    Tcl_Obj *l = Tcl_FSSplitPath(p, &n);
    Tcl_IncrRefCount(l);
    Tcl_Obj *r;
    if (n <= 1) {
        const char *s = Tcl_GetString(p);
        if (n == 1 && (s[0] == '/' || s[0] == '~')) Tcl_ListObjIndex(0, l, 0, &r);
        else r = Tcl_NewStringObj(".", 1);
    } else r = Tcl_FSJoinPath(l, n - 1);
    Tcl_IncrRefCount(r);
    Tcl_Obj *res = Tcl_NewStringObj(Tcl_GetString(r), -1);   /* cópia própria: r pode ser da lista */
    Tcl_DecrRefCount(r);
    Tcl_DecrRefCount(l);
    return res;
}
static Tcl_Obj *tail_de(Tcl_Obj *p) {
    int n;
    Tcl_Obj *l = Tcl_FSSplitPath(p, &n);
    Tcl_IncrRefCount(l);
    Tcl_Obj *r = Tcl_NewObj();
    if (n > 0) {
        Tcl_Obj *u;
        Tcl_ListObjIndex(0, l, n - 1, &u);
        const char *s = Tcl_GetString(u);
        if (!(n == 1 && (s[0] == '/' || s[0] == '~'))) {
            if (s[0] == '.' && s[1] == '/' && s[2] == '~') s += 2;
            Tcl_SetStringObj(r, s, -1);
        }
    }
    Tcl_DecrRefCount(l);
    return r;
}
static const char *ext_em(const char *s) {          /* ponteiro para o '.' da extensão ou NULL */
    const char *barra = strrchr(s, '/');
    const char *t = barra ? barra + 1 : s;
    const char *p = strrchr(t, '.');
    return p;
}

/* ================================================================ file */
static int file_copia_ou_move(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int move) {
    int i = 2, forca = 0;
    for (; i < objc; i++) {
        const char *a = Tcl_GetString(objv[i]);
        if (a[0] != '-') break;
        if (!strcmp(a, "-force")) forca = 1;
        else if (!strcmp(a, "--")) { i++; break; }
        else { mos_tcl12f_erro(interp, "bad option \"%s\": should be -force or --", a); return TCL_ERROR; }
    }
    if (objc - i < 2) {
        Tcl_WrongNumArgs(interp, 2, objv, "?options? source ?source ...? target");
        return TCL_ERROR;
    }
    const char *verbo = move ? "renaming" : "copying";
    Tcl_Obj *alvo = objv[objc - 1];
    int alvo_dir = e_dir(alvo);
    if (objc - i > 2 && !alvo_dir) {
        Tcl_StatBuf st;
        if (Tcl_FSStat(alvo, &st) != 0) MOS_ERRNO = ENOENT;
        else MOS_ERRNO = ENOTDIR;
        return mos_tcl12f_erro_posix(interp, "error %s: target \"%s\" is not a directory", verbo, Tcl_GetString(alvo));
    }
    for (int k = i; k < objc - 1; k++) {
        Tcl_Obj *src = objv[k];
        Tcl_Obj *dst = alvo;
        if (alvo_dir) {
            Tcl_Obj *t = tail_de(src);
            Tcl_IncrRefCount(t);
            dst = Tcl_FSJoinToPath(alvo, 1, &t);
            Tcl_DecrRefCount(t);
        }
        Tcl_IncrRefCount(dst);
        Tcl_StatBuf ss, ds;
        int r = TCL_OK;
        if (!existe(src, &ss)) {
            r = mos_tcl12f_erro_posix(interp, "error %s \"%s\"", verbo, Tcl_GetString(src));
            goto fim;
        }
        if (Tcl_FSEqualPaths(src, dst)) {
            if (!move) {
                MOS_ERRNO = EEXIST;
                r = mos_tcl12f_erro_posix(interp, "error copying \"%s\" to \"%s\"", Tcl_GetString(src), Tcl_GetString(dst));
            }
            goto fim;
        }
        if (existe(dst, &ds)) {
            if (!forca) {
                mos_tcl12f_erro(interp, "error %s \"%s\" to \"%s\": file already exists", verbo, Tcl_GetString(src),
                                Tcl_GetString(dst));
                Tcl_SetErrorCode(interp, "POSIX", "EEXIST", "file already exists", (char *)0);
                r = TCL_ERROR;
                goto fim;
            }
            if (S_ISDIR(ds.st_mode) && !S_ISDIR(ss.st_mode)) {
                mos_tcl12f_erro(interp, "can't overwrite directory \"%s\" with file \"%s\"", Tcl_GetString(dst), Tcl_GetString(src));
                r = TCL_ERROR;
                goto fim;
            }
            if (!S_ISDIR(ds.st_mode) && S_ISDIR(ss.st_mode)) {
                mos_tcl12f_erro(interp, "can't overwrite file \"%s\" with directory \"%s\"", Tcl_GetString(dst), Tcl_GetString(src));
                r = TCL_ERROR;
                goto fim;
            }
            if (S_ISDIR(ds.st_mode)) {
                if (Tcl_FSRemoveDirectory(dst, 0, 0) != 0) {
                    MOS_ERRNO = EEXIST;
                    r = mos_tcl12f_erro_posix(interp, "error %s \"%s\" to \"%s\"", verbo, Tcl_GetString(src), Tcl_GetString(dst));
                    goto fim;
                }
            } else if (!move && Tcl_FSDeleteFile(dst) != 0) {
                r = mos_tcl12f_erro_posix(interp, "error copying \"%s\" to \"%s\"", Tcl_GetString(src), Tcl_GetString(dst));
                goto fim;
            }
        }
        if (move) {
            if (S_ISDIR(ss.st_mode)) {                 /* um diretório não pode ir para dentro de si mesmo */
                Tcl_Obj *ns = Tcl_FSGetNormalizedPath(interp, src), *nd;
                if (ns) {
                    Tcl_IncrRefCount(ns);
                    nd = Tcl_FSGetNormalizedPath(interp, dst);
                    size_t l = strlen(Tcl_GetString(ns));
                    if (nd && !strncmp(Tcl_GetString(nd), Tcl_GetString(ns), l) && Tcl_GetString(nd)[l] == '/') {
                        Tcl_DecrRefCount(ns);
                        mos_tcl12f_erro(interp, "error renaming \"%s\" to \"%s\": trying to rename a volume or move a directory into itself",
                                        Tcl_GetString(src), Tcl_GetString(dst));
                        r = TCL_ERROR;
                        goto fim;
                    }
                    Tcl_DecrRefCount(ns);
                }
            }
            if (Tcl_FSRenameFile(src, dst) == 0) goto fim;
            if (MOS_ERRNO != EXDEV) {
                r = mos_tcl12f_erro_posix(interp, "error renaming \"%s\" to \"%s\"", Tcl_GetString(src), Tcl_GetString(dst));
                goto fim;
            }
            /* entre sistemas de arquivos: copia e apaga */
            Tcl_Obj *err = 0;
            int c = S_ISDIR(ss.st_mode) ? Tcl_FSCopyDirectory(src, dst, &err) : Tcl_FSCopyFile(src, dst);
            if (err) Tcl_DecrRefCount(err);
            if (c == 0) c = S_ISDIR(ss.st_mode) ? Tcl_FSRemoveDirectory(src, 1, 0) : Tcl_FSDeleteFile(src);
            if (c != 0) r = mos_tcl12f_erro_posix(interp, "error renaming \"%s\" to \"%s\"", Tcl_GetString(src), Tcl_GetString(dst));
        } else {
            Tcl_Obj *err = 0;
            int c = S_ISDIR(ss.st_mode) ? Tcl_FSCopyDirectory(src, dst, &err) : Tcl_FSCopyFile(src, dst);
            if (c != 0) {
                if (err && strcmp(Tcl_GetString(err), Tcl_GetString(src)) && strcmp(Tcl_GetString(err), Tcl_GetString(dst)))
                    r = mos_tcl12f_erro_posix(interp, "error copying \"%s\" to \"%s\": \"%s\"", Tcl_GetString(src),
                                              Tcl_GetString(dst), Tcl_GetString(err));
                else r = mos_tcl12f_erro_posix(interp, "error copying \"%s\" to \"%s\"", Tcl_GetString(src), Tcl_GetString(dst));
            }
            if (err) Tcl_DecrRefCount(err);
        }
    fim:
        Tcl_DecrRefCount(dst);
        if (r != TCL_OK) return r;
    }
    return TCL_OK;
}
static int file_apaga(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    int i = 2, forca = 0;
    for (; i < objc; i++) {
        const char *a = Tcl_GetString(objv[i]);
        if (a[0] != '-') break;
        if (!strcmp(a, "-force")) forca = 1;
        else if (!strcmp(a, "--")) { i++; break; }
        else { mos_tcl12f_erro(interp, "bad option \"%s\": should be -force or --", a); return TCL_ERROR; }
    }
    for (; i < objc; i++) {
        Tcl_StatBuf st;
        Tcl_Obj *p = objv[i];
        if (!existe(p, &st)) continue;
        if (S_ISDIR(st.st_mode)) {
            Tcl_Obj *err = 0;
            if (Tcl_FSRemoveDirectory(p, forca, &err) != 0) {
                int e = MOS_ERRNO;
                if (e == EEXIST) e = ENOTEMPTY;
                MOS_ERRNO = e;
                const char *q = err ? Tcl_GetString(err) : Tcl_GetString(p);
                if (!forca && e == ENOTEMPTY)
                    mos_tcl12f_erro(interp, "error deleting \"%s\": directory not empty", Tcl_GetString(p));
                else mos_tcl12f_erro_posix(interp, "error deleting \"%s\"", q);
                if (err) Tcl_DecrRefCount(err);
                return TCL_ERROR;
            }
        } else if (Tcl_FSDeleteFile(p) != 0)
            return mos_tcl12f_erro_posix(interp, "error deleting \"%s\"", Tcl_GetString(p));
    }
    return TCL_OK;
}
static int file_mkdir(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    for (int i = 2; i < objc; i++) {
        int n;
        Tcl_Obj *l = Tcl_FSSplitPath(objv[i], &n);
        Tcl_IncrRefCount(l);
        for (int k = 1; k <= n; k++) {
            Tcl_Obj *p = Tcl_FSJoinPath(l, k);
            Tcl_IncrRefCount(p);
            Tcl_StatBuf st;
            int r = 0;
            if (Tcl_FSStat(p, &st) == 0) {
                if (!S_ISDIR(st.st_mode)) {
                    MOS_ERRNO = EEXIST;
                    r = -1;
                }
            } else if (MOS_ERRNO != ENOENT) r = -1;
            else if (Tcl_FSCreateDirectory(p) != 0) {
                /* outro processo pode ter criado no meio do caminho */
                if (!(MOS_ERRNO == EEXIST && Tcl_FSStat(p, &st) == 0 && S_ISDIR(st.st_mode))) r = -1;
            }
            if (r) {
                mos_tcl12f_erro_posix(interp, "can't create directory \"%s\"", Tcl_GetString(p));
                Tcl_DecrRefCount(p);
                Tcl_DecrRefCount(l);
                return TCL_ERROR;
            }
            Tcl_DecrRefCount(p);
        }
        Tcl_DecrRefCount(l);
    }
    return TCL_OK;
}
static int file_tempo(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int mtime) {
    if (objc != 3 && objc != 4) { Tcl_WrongNumArgs(interp, 2, objv, "name ?time?"); return TCL_ERROR; }
    Tcl_StatBuf st;
    if (Tcl_FSStat(objv[2], &st) != 0) return erro_le(interp, objv[2]);
    if (objc == 4) {
        long t;
        if (Tcl_GetLongFromObj(interp, objv[3], &t) != TCL_OK) return TCL_ERROR;
        struct utimbuf u = {st.st_atimespec.tv_sec, st.st_mtimespec.tv_sec};
        if (mtime) u.modtime = t;
        else u.actime = t;
        if (Tcl_FSUtime(objv[2], &u) != 0)
            return mos_tcl12f_erro_posix(interp, "could not set %s time for file \"%s\"", mtime ? "modification" : "access",
                                         Tcl_GetString(objv[2]));
        if (Tcl_FSStat(objv[2], &st) != 0) return erro_le(interp, objv[2]);
    }
    Tcl_SetObjResult(interp, Tcl_NewLongObj((long)(mtime ? st.st_mtimespec.tv_sec : st.st_atimespec.tv_sec)));
    return TCL_OK;
}
static int file_atributos(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    if (objc < 3) { Tcl_WrongNumArgs(interp, 2, objv, "name ?option? ?value? ?option value ...?"); return TCL_ERROR; }
    Tcl_Obj *p = objv[2];
    Tcl_StatBuf st;
    if (Tcl_FSLstat(p, &st) != 0) return erro_le(interp, p);
    Tcl_Obj *ref = 0;
    const char **nomes = Tcl_FSFileAttrStrings(p, &ref);
    const char **lista = nomes;
    if (!nomes && ref) {                            /* sistema de arquivos que devolve a lista como objeto */
        int n;
        Tcl_Obj **e;
        Tcl_IncrRefCount(ref);
        Tcl_ListObjGetElements(0, ref, &n, &e);
        lista = (const char **)Tcl_Alloc(sizeof(char *) * (unsigned)(n + 1));
        for (int i = 0; i < n; i++) lista[i] = Tcl_GetString(e[i]);
        lista[n] = 0;
    }
    int r = TCL_OK;
    if (!lista || !lista[0]) {
        if (objc > 3) {
            mos_tcl12f_erro(interp, "bad option \"%s\", there are no file attributes in this filesystem.", Tcl_GetString(objv[3]));
            r = TCL_ERROR;
        }
        goto fim;
    }
    if (objc == 3) {
        Tcl_Obj *res = Tcl_NewListObj(0, 0);
        for (int i = 0; lista[i]; i++) {
            Tcl_Obj *v = 0;
            if (Tcl_FSFileAttrsGet(interp, i, p, &v) != TCL_OK) { Tcl_IncrRefCount(res); Tcl_DecrRefCount(res); r = TCL_ERROR; goto fim; }
            Tcl_ListObjAppendElement(0, res, Tcl_NewStringObj(lista[i], -1));
            Tcl_ListObjAppendElement(0, res, v);
        }
        Tcl_SetObjResult(interp, res);
        goto fim;
    }
    if (objc == 4) {
        int idx;
        if (mos_tcl12f_indice(interp, objv[3], lista, "option", 0, &idx) != TCL_OK) { r = TCL_ERROR; goto fim; }
        Tcl_Obj *v = 0;
        if (Tcl_FSFileAttrsGet(interp, idx, p, &v) != TCL_OK) { r = TCL_ERROR; goto fim; }
        Tcl_SetObjResult(interp, v);
        goto fim;
    }
    if ((objc - 3) % 2) {
        mos_tcl12f_erro(interp, "value for \"%s\" missing", Tcl_GetString(objv[objc - 1]));
        r = TCL_ERROR;
        goto fim;
    }
    for (int i = 3; i + 1 < objc; i += 2) {
        int idx;
        if (mos_tcl12f_indice(interp, objv[i], lista, "option", 0, &idx) != TCL_OK) { r = TCL_ERROR; goto fim; }
        if (Tcl_FSFileAttrsSet(interp, idx, p, objv[i + 1]) != TCL_OK) { r = TCL_ERROR; goto fim; }
    }
fim:
    if (!nomes && ref) { Tcl_Free((char *)lista); Tcl_DecrRefCount(ref); }
    return r;
}
static int file_link(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    int i = 2, tipo = TCL_CREATE_SYMBOLIC_LINK | TCL_CREATE_HARD_LINK, opt = 0;
    if (objc > 2) {
        const char *a = Tcl_GetString(objv[2]);
        if (a[0] == '-') {
            if (!strcmp(a, "-symbolic")) tipo = TCL_CREATE_SYMBOLIC_LINK;
            else if (!strcmp(a, "-hard")) tipo = TCL_CREATE_HARD_LINK;
            else { mos_tcl12f_erro(interp, "bad switch \"%s\": must be -symbolic or -hard", a); return TCL_ERROR; }
            i++;
            opt = 1;
        }
    }
    if (objc - i < 1 || objc - i > 2 || (opt && objc - i != 2)) {
        Tcl_WrongNumArgs(interp, 2, objv, "?-linktype? linkname ?target?");
        return TCL_ERROR;
    }
    Tcl_Obj *nome = objv[i];
    if (objc - i == 1) {
        Tcl_Obj *r = Tcl_FSLink(nome, 0, 0);
        if (!r) return mos_tcl12f_erro_posix(interp, "could not read link \"%s\"", Tcl_GetString(nome));
        Tcl_SetObjResult(interp, r);
        Tcl_DecrRefCount(r);
        return TCL_OK;
    }
    Tcl_Obj *alvo = objv[i + 1];
    Tcl_StatBuf st;
    if (existe(nome, &st)) {
        mos_tcl12f_erro(interp, "could not create new link \"%s\": that path already exists", Tcl_GetString(nome));
        return TCL_ERROR;
    }
    if (Tcl_FSStat(alvo, &st) != 0) {
        mos_tcl12f_erro(interp, "could not create new link \"%s\" since target \"%s\" doesn't exist",
                        Tcl_GetString(nome), Tcl_GetString(alvo));
        return TCL_ERROR;
    }
    Tcl_Obj *r = Tcl_FSLink(nome, alvo, tipo);
    if (!r) return mos_tcl12f_erro_posix(interp, "could not create new link \"%s\" pointing to \"%s\"",
                                        Tcl_GetString(nome), Tcl_GetString(alvo));
    Tcl_SetObjResult(interp, r);
    Tcl_DecrRefCount(r);
    return TCL_OK;
}

static int cmd_file(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    static const char *const subs[] = {"atime", "attributes", "channels", "copy", "delete", "dirname", "executable",
                                       "exists", "extension", "isdirectory", "isfile", "join", "link", "lstat",
                                       "mtime", "mkdir", "nativename", "normalize", "owned", "pathtype", "readable",
                                       "readlink", "rename", "rootname", "separator", "size", "split", "stat",
                                       "system", "tail", "type", "volumes", "writable", 0};
    enum { ATIME, ATTRIBUTES, CHANNELS, COPY, DELETE, DIRNAME, EXECUTABLE, EXISTS, EXTENSION, ISDIRECTORY, ISFILE,
           JOIN, LINK, LSTAT, MTIME, MKDIR, NATIVENAME, NORMALIZE, OWNED, PATHTYPE, READABLE, READLINK, RENAME,
           ROOTNAME, SEPARATOR, SIZE, SPLIT, STAT, SYSTEM, TAIL, TYPE, VOLUMES, WRITABLE };
    if (objc < 2) { Tcl_WrongNumArgs(interp, 1, objv, "option ?arg ...?"); return TCL_ERROR; }
    int sub;
    if (mos_tcl12f_indice(interp, objv[1], subs, "option", 0, &sub) != TCL_OK) return TCL_ERROR;
#define UM_NOME() do { if (objc != 3) { Tcl_WrongNumArgs(interp, 2, objv, "name"); return TCL_ERROR; } } while (0)
    Tcl_StatBuf st;
    switch (sub) {
    case ATIME: return file_tempo(interp, objc, objv, 0);
    case MTIME: return file_tempo(interp, objc, objv, 1);
    case ATTRIBUTES: return file_atributos(interp, objc, objv);
    case CHANNELS:
        if (objc > 3) { Tcl_WrongNumArgs(interp, 2, objv, "?pattern?"); return TCL_ERROR; }
        return Tcl_GetChannelNamesEx(interp, objc == 3 ? Tcl_GetString(objv[2]) : 0);
    case COPY: return file_copia_ou_move(interp, objc, objv, 0);
    case RENAME: return file_copia_ou_move(interp, objc, objv, 1);
    case DELETE: return file_apaga(interp, objc, objv);
    case MKDIR: return file_mkdir(interp, objc, objv);
    case DIRNAME: UM_NOME(); Tcl_SetObjResult(interp, dirname_de(objv[2])); return TCL_OK;
    case TAIL: UM_NOME(); Tcl_SetObjResult(interp, tail_de(objv[2])); return TCL_OK;
    case EXTENSION: {
        UM_NOME();
        const char *s = Tcl_GetString(objv[2]), *e = ext_em(s);
        Tcl_SetObjResult(interp, Tcl_NewStringObj(e ? e : "", -1));
        return TCL_OK;
    }
    case ROOTNAME: {
        UM_NOME();
        const char *s = Tcl_GetString(objv[2]), *e = ext_em(s);
        Tcl_SetObjResult(interp, e ? Tcl_NewStringObj(s, (int)(e - s)) : objv[2]);
        return TCL_OK;
    }
    case EXECUTABLE: case EXISTS: case READABLE: case WRITABLE: {
        UM_NOME();
        int m = sub == EXECUTABLE ? X_OK : sub == EXISTS ? F_OK : sub == READABLE ? R_OK : W_OK;
        Tcl_SetObjResult(interp, Tcl_NewBooleanObj(Tcl_FSAccess(objv[2], m) == 0));
        return TCL_OK;
    }
    case ISDIRECTORY: case ISFILE: {
        UM_NOME();
        int ok = Tcl_FSStat(objv[2], &st) == 0 && (sub == ISDIRECTORY ? S_ISDIR(st.st_mode) : S_ISREG(st.st_mode));
        Tcl_SetObjResult(interp, Tcl_NewBooleanObj(ok));
        return TCL_OK;
    }
    case OWNED: {
        UM_NOME();
        int ok = Tcl_FSStat(objv[2], &st) == 0 && st.st_uid == geteuid();
        Tcl_SetObjResult(interp, Tcl_NewBooleanObj(ok));
        return TCL_OK;
    }
    case JOIN: {
        if (objc < 3) { Tcl_WrongNumArgs(interp, 2, objv, "name ?name ...?"); return TCL_ERROR; }
        Tcl_SetObjResult(interp, Tcl_FSJoinToPath(0, objc - 2, objv + 2));
        return TCL_OK;
    }
    case SPLIT: UM_NOME(); Tcl_SetObjResult(interp, Tcl_FSSplitPath(objv[2], 0)); return TCL_OK;
    case LINK: return file_link(interp, objc, objv);
    case LSTAT: case STAT: {
        if (objc != 4) { Tcl_WrongNumArgs(interp, 2, objv, "name varName"); return TCL_ERROR; }
        int r = sub == LSTAT ? Tcl_FSLstat(objv[2], &st) : Tcl_FSStat(objv[2], &st);
        if (r != 0) return mos_tcl12f_erro_posix(interp, "could not read \"%s\"", Tcl_GetString(objv[2]));
        return poe_stat(interp, objv[3], &st);
    }
    case NATIVENAME: {
        UM_NOME();
        Tcl_Obj *t = Tcl_FSGetTranslatedPath(interp, objv[2]);
        if (!t) return TCL_ERROR;
        Tcl_SetObjResult(interp, t);
        Tcl_DecrRefCount(t);
        return TCL_OK;
    }
    case NORMALIZE: {
        UM_NOME();
        Tcl_Obj *n = Tcl_FSGetNormalizedPath(interp, objv[2]);
        if (!n) return TCL_ERROR;
        Tcl_SetObjResult(interp, Tcl_NewStringObj(Tcl_GetString(n), -1));
        return TCL_OK;
    }
    case PATHTYPE: {
        UM_NOME();
        Tcl_PathType t = Tcl_FSGetPathType(objv[2]);
        Tcl_SetObjResult(interp, Tcl_NewStringObj(t == TCL_PATH_ABSOLUTE ? "absolute" :
                                                  t == TCL_PATH_RELATIVE ? "relative" : "volumerelative", -1));
        return TCL_OK;
    }
    case READLINK: {
        UM_NOME();
        Tcl_Obj *r = Tcl_FSLink(objv[2], 0, 0);
        if (!r) return mos_tcl12f_erro_posix(interp, "could not readlink \"%s\"", Tcl_GetString(objv[2]));
        Tcl_SetObjResult(interp, r);
        Tcl_DecrRefCount(r);
        return TCL_OK;
    }
    case SEPARATOR: {
        if (objc > 3) { Tcl_WrongNumArgs(interp, 2, objv, "?name?"); return TCL_ERROR; }
        if (objc == 2) { Tcl_SetObjResult(interp, Tcl_NewStringObj("/", 1)); return TCL_OK; }
        Tcl_Obj *s = Tcl_FSPathSeparator(objv[2]);
        if (!s) { mos_tcl12f_erro(interp, "Unrecognised path"); return TCL_ERROR; }
        Tcl_SetObjResult(interp, s);
        return TCL_OK;
    }
    case SIZE: {
        UM_NOME();
        if (Tcl_FSStat(objv[2], &st) != 0) return erro_le(interp, objv[2]);
        Tcl_SetObjResult(interp, Tcl_NewWideIntObj((Tcl_WideInt)st.st_size));
        return TCL_OK;
    }
    case SYSTEM: {
        UM_NOME();
        Tcl_Obj *r = Tcl_FSFileSystemInfo(objv[2]);
        if (!r) { mos_tcl12f_erro(interp, "Unrecognised path"); return TCL_ERROR; }
        Tcl_SetObjResult(interp, r);
        return TCL_OK;
    }
    case TYPE: {
        UM_NOME();
        if (Tcl_FSLstat(objv[2], &st) != 0) return erro_le(interp, objv[2]);
        Tcl_SetObjResult(interp, Tcl_NewStringObj(tipo_arquivo(st.st_mode), -1));
        return TCL_OK;
    }
    case VOLUMES:
        if (objc != 2) { Tcl_WrongNumArgs(interp, 2, objv, 0); return TCL_ERROR; }
        Tcl_SetObjResult(interp, Tcl_FSListVolumes());
        return TCL_OK;
    }
#undef UM_NOME
    return TCL_ERROR;
}

/* ================================================================ glob */
static int tem_meta(const char *s, int n) {
    for (int i = 0; i < n; i++) {
        if (s[i] == '\\' && i + 1 < n) { i++; continue; }
        if (s[i] == '*' || s[i] == '?' || s[i] == '[') return 1;
    }
    return 0;
}
static Tcl_Obj *sem_escape(const char *s, int n) {
    Tcl_Obj *r = Tcl_NewObj();
    for (int i = 0; i < n; i++) {
        if (s[i] == '\\' && i + 1 < n) i++;
        Tcl_AppendToObj(r, s + i, 1);
    }
    return r;
}
/* expande {a,b} (aninhado) em vários padrões */
static int expande_chaves(Tcl_Interp *interp, const char *p, Tcl_Obj *saida) {
    const char *a = 0;
    for (const char *q = p; *q; q++) {
        if (*q == '\\' && q[1]) { q++; continue; }
        if (*q == '{') { a = q; break; }
    }
    if (!a) { Tcl_ListObjAppendElement(0, saida, Tcl_NewStringObj(p, -1)); return TCL_OK; }
    int nivel = 0;
    const char *f = 0;
    for (const char *q = a; *q; q++) {
        if (*q == '\\' && q[1]) { q++; continue; }
        if (*q == '{') nivel++;
        else if (*q == '}' && --nivel == 0) { f = q; break; }
    }
    if (!f) { mos_tcl12f_erro(interp, "unmatched open-brace in file name"); return TCL_ERROR; }
    const char *ini = a + 1;
    nivel = 0;
    for (const char *q = a + 1;; q++) {
        if (*q == '\\' && q + 1 < f) { q++; continue; }
        if (*q == '{') nivel++;
        else if (*q == '}' && q != f) nivel--;
        if ((*q == ',' && nivel == 0) || q == f) {
            Tcl_Obj *novo = Tcl_NewStringObj(p, (int)(a - p));
            Tcl_AppendToObj(novo, ini, (int)(q - ini));
            Tcl_AppendToObj(novo, f + 1, -1);
            Tcl_IncrRefCount(novo);
            int r = expande_chaves(interp, Tcl_GetString(novo), saida);
            Tcl_DecrRefCount(novo);
            if (r != TCL_OK) return r;
            ini = q + 1;
            if (q == f) break;
        }
    }
    return TCL_OK;
}
/* um padrão sem chaves, a partir de base (vazio = diretório atual); acrescenta em res */
static int glob_um(Tcl_Interp *interp, Tcl_Obj *base, const char *pad, Tcl_GlobTypeData *tipos, Tcl_Obj *res) {
    Tcl_Obj *bases = Tcl_NewListObj(0, 0);
    Tcl_IncrRefCount(bases);
    const char *p = pad;
    if (*p == '/') {
        Tcl_ListObjAppendElement(0, bases, Tcl_NewStringObj("/", 1));
        while (*p == '/') p++;
    } else if (*p == '~') {
        const char *f = strchr(p, '/');
        int n = f ? (int)(f - p) : (int)strlen(p);
        Tcl_Obj *u = Tcl_NewStringObj(p, n);
        Tcl_IncrRefCount(u);
        Tcl_Obj *t = Tcl_FSGetTranslatedPath(interp, u);
        Tcl_DecrRefCount(u);
        if (!t) { Tcl_DecrRefCount(bases); return TCL_ERROR; }
        Tcl_ListObjAppendElement(0, bases, t);
        Tcl_DecrRefCount(t);
        p += n;
        while (*p == '/') p++;
        if (!*p) {                                  /* só "~": o próprio diretório */
            Tcl_ListObjAppendElement(0, res, Tcl_NewStringObj(pad, -1));
            Tcl_DecrRefCount(bases);
            return TCL_OK;
        }
    } else Tcl_ListObjAppendElement(0, bases, base ? base : Tcl_NewObj());
    int barra_final = strlen(pad) > 0 && pad[strlen(pad) - 1] == '/';
    Tcl_GlobTypeData so_dir = {TCL_GLOB_TYPE_DIR, 0, 0, 0};
    while (*p) {
        const char *f = p;
        while (*f && *f != '/') f++;
        int n = (int)(f - p);
        const char *prox = f;
        while (*prox == '/') prox++;
        int ultimo = !*prox;
        Tcl_GlobTypeData *t = ultimo ? (barra_final ? &so_dir : tipos) : &so_dir;
        Tcl_Obj *novas = Tcl_NewListObj(0, 0);
        Tcl_IncrRefCount(novas);
        int nb;
        Tcl_Obj **bv;
        Tcl_ListObjGetElements(0, bases, &nb, &bv);
        char *comp = malloc((size_t)n + 1);
        memcpy(comp, p, (size_t)n);
        comp[n] = 0;
        for (int i = 0; i < nb; i++) {
            if (tem_meta(p, n)) {
                if (Tcl_FSMatchInDirectory(interp, novas, bv[i], comp, t) != TCL_OK) {
                    free(comp);
                    Tcl_DecrRefCount(novas);
                    Tcl_DecrRefCount(bases);
                    return TCL_ERROR;
                }
            } else {
                Tcl_Obj *c = sem_escape(p, n);
                Tcl_IncrRefCount(c);
                int lb;
                Tcl_GetStringFromObj(bv[i], &lb);
                Tcl_Obj *j = lb ? Tcl_FSJoinToPath(bv[i], 1, &c) : c;
                Tcl_IncrRefCount(j);
                if (ultimo) Tcl_FSMatchInDirectory(interp, novas, j, 0, t);
                else Tcl_ListObjAppendElement(0, novas, j);
                Tcl_DecrRefCount(j);
                Tcl_DecrRefCount(c);
            }
        }
        free(comp);
        Tcl_DecrRefCount(bases);
        bases = novas;
        p = prox;
    }
    int nb;
    Tcl_Obj **bv;
    Tcl_ListObjGetElements(0, bases, &nb, &bv);
    for (int i = 0; i < nb; i++) {
        if (barra_final) {
            Tcl_Obj *c = Tcl_DuplicateObj(bv[i]);
            Tcl_AppendToObj(c, "/", 1);
            Tcl_ListObjAppendElement(0, res, c);
        } else Tcl_ListObjAppendElement(0, res, bv[i]);
    }
    Tcl_DecrRefCount(bases);
    return TCL_OK;
}
static int le_tipos(Tcl_Interp *interp, Tcl_Obj *l, Tcl_GlobTypeData *t) {
    int n;
    Tcl_Obj **e;
    if (Tcl_ListObjGetElements(interp, l, &n, &e) != TCL_OK) return TCL_ERROR;
    memset(t, 0, sizeof *t);
    for (int i = 0; i < n; i++) {
        const char *s = Tcl_GetString(e[i]);
        if (!strcmp(s, "b")) t->type |= TCL_GLOB_TYPE_BLOCK;
        else if (!strcmp(s, "c")) t->type |= TCL_GLOB_TYPE_CHAR;
        else if (!strcmp(s, "d")) t->type |= TCL_GLOB_TYPE_DIR;
        else if (!strcmp(s, "p")) t->type |= TCL_GLOB_TYPE_PIPE;
        else if (!strcmp(s, "f")) t->type |= TCL_GLOB_TYPE_FILE;
        else if (!strcmp(s, "l")) t->type |= TCL_GLOB_TYPE_LINK;
        else if (!strcmp(s, "s")) t->type |= TCL_GLOB_TYPE_SOCK;
        else if (!strcmp(s, "r")) t->perm |= TCL_GLOB_PERM_R;
        else if (!strcmp(s, "w")) t->perm |= TCL_GLOB_PERM_W;
        else if (!strcmp(s, "x")) t->perm |= TCL_GLOB_PERM_X;
        else if (!strcmp(s, "readonly")) t->perm |= TCL_GLOB_PERM_RONLY;
        else if (!strcmp(s, "hidden")) t->perm |= TCL_GLOB_PERM_HIDDEN;
        else if (strlen(s) == 4) {                  /* tipo do Finder de 4 letras */
            if (!t->macType) { t->macType = e[i]; Tcl_IncrRefCount(e[i]); }
            else if (!t->macCreator) { t->macCreator = e[i]; Tcl_IncrRefCount(e[i]); }
            else goto ruim;
        } else if (!strcmp(s, "macintosh")) {
            continue;
        } else {
            int m;
            Tcl_Obj **me;
            if (Tcl_ListObjGetElements(0, e[i], &m, &me) == TCL_OK && m == 2) {
                const char *k = Tcl_GetString(me[0]);
                if (!strcmp(k, "macintosh")) continue;
                if (!strcmp(k, "-creator") || !strcmp(k, "-type")) {
                    Tcl_Obj **dst = k[1] == 'c' ? &t->macCreator : &t->macType;
                    if (*dst) Tcl_DecrRefCount(*dst);
                    *dst = me[1];
                    Tcl_IncrRefCount(me[1]);
                    continue;
                }
            }
            goto ruim;
        }
        continue;
    ruim:
        mos_tcl12f_erro(interp, "bad argument to \"-types\": %s", s);
        if (t->macType) Tcl_DecrRefCount(t->macType);
        if (t->macCreator) Tcl_DecrRefCount(t->macCreator);
        return TCL_ERROR;
    }
    return TCL_OK;
}
static int cmd_glob(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    static const char *const ops[] = {"-directory", "-join", "-nocomplain", "-path", "-tails", "-types", "--", 0};
    enum { DIRECTORY, JOIN, NOCOMPLAIN, PATH, TAILS, TYPES, FIM };
    Tcl_Obj *dir = 0, *prefixo = 0, *tipos_obj = 0;
    int juntar = 0, quieto = 0, caudas = 0, i = 1;
    for (; i < objc; i++) {
        const char *a = Tcl_GetString(objv[i]);
        if (a[0] != '-') break;
        int o;
        if (mos_tcl12f_indice(interp, objv[i], ops, "option", 0, &o) != TCL_OK) {
            Tcl_ResetResult(interp);
            mos_tcl12f_erro(interp, "bad option \"%s\": must be -directory, -join, -nocomplain, -path, -tails, -types, or --", a);
            return TCL_ERROR;
        }
        if (o == FIM) { i++; break; }
        if (o == DIRECTORY || o == PATH || o == TYPES) {
            if (i + 1 >= objc) {
                mos_tcl12f_erro(interp, "missing argument to \"%s\"", ops[o]);
                return TCL_ERROR;
            }
            i++;
            if (o == DIRECTORY) dir = objv[i];
            else if (o == PATH) prefixo = objv[i];
            else tipos_obj = objv[i];
            if (dir && prefixo) { mos_tcl12f_erro(interp, "\"-directory\" and \"-path\" cannot both be specified"); return TCL_ERROR; }
        } else if (o == JOIN) juntar = 1;
        else if (o == NOCOMPLAIN) quieto = 1;
        else caudas = 1;
    }
    if (i >= objc) { Tcl_WrongNumArgs(interp, 1, objv, "?switches? name ?name ...?"); return TCL_ERROR; }
    if (caudas && !dir && !prefixo) {
        mos_tcl12f_erro(interp, "\"-tails\" must be used with either \"-directory\" or \"-path\"");
        return TCL_ERROR;
    }
    Tcl_GlobTypeData td, *tp = 0;
    if (tipos_obj) {
        if (le_tipos(interp, tipos_obj, &td) != TCL_OK) return TCL_ERROR;
        tp = &td;
    }
    /* os padrões, já com -join e -path aplicados */
    Tcl_Obj *pads = Tcl_NewListObj(0, 0);
    Tcl_IncrRefCount(pads);
    Tcl_Obj *base = dir, *base_tails = dir;
    Tcl_Obj *pref_cauda = 0;
    if (prefixo) {
        base = dirname_de(prefixo);
        Tcl_IncrRefCount(base);
        base_tails = base;
        Tcl_Obj *t = tail_de(prefixo);
        Tcl_IncrRefCount(t);
        pref_cauda = Tcl_NewObj();                  /* a cauda do prefixo entra no padrão escapada */
        Tcl_IncrRefCount(pref_cauda);
        for (const char *s = Tcl_GetString(t); *s; s++) {
            if (strchr("*?[]{}\\", *s)) Tcl_AppendToObj(pref_cauda, "\\", 1);
            Tcl_AppendToObj(pref_cauda, s, 1);
        }
        Tcl_DecrRefCount(t);
        if (!strcmp(Tcl_GetString(base), ".") && Tcl_GetString(prefixo)[0] != '.') {
            Tcl_DecrRefCount(base);
            base = 0;
            base_tails = 0;
        }
    }
    if (juntar) {
        Tcl_Obj *j = Tcl_NewObj();
        for (int k = i; k < objc; k++) {
            if (k > i) Tcl_AppendToObj(j, "/", 1);
            Tcl_AppendObjToObj(j, objv[k]);
        }
        Tcl_ListObjAppendElement(0, pads, j);
    } else for (int k = i; k < objc; k++) Tcl_ListObjAppendElement(0, pads, objv[k]);
    Tcl_Obj *res = Tcl_NewListObj(0, 0);
    Tcl_IncrRefCount(res);
    int np, r = TCL_OK;
    Tcl_Obj **pv;
    Tcl_ListObjGetElements(0, pads, &np, &pv);
    for (int k = 0; k < np && r == TCL_OK; k++) {
        Tcl_Obj *p = pv[k];
        if (pref_cauda) { p = Tcl_DuplicateObj(pref_cauda); Tcl_AppendObjToObj(p, pv[k]); }
        Tcl_IncrRefCount(p);
        Tcl_Obj *exp = Tcl_NewListObj(0, 0);
        Tcl_IncrRefCount(exp);
        r = expande_chaves(interp, Tcl_GetString(p), exp);
        int ne;
        Tcl_Obj **ev;
        if (r == TCL_OK) {
            Tcl_ListObjGetElements(0, exp, &ne, &ev);
            for (int m = 0; m < ne && r == TCL_OK; m++) r = glob_um(interp, base, Tcl_GetString(ev[m]), tp, res);
        }
        Tcl_DecrRefCount(exp);
        Tcl_DecrRefCount(p);
    }
    if (r == TCL_OK && caudas && base_tails) {
        Tcl_Obj *cau = Tcl_NewListObj(0, 0);
        int n;
        Tcl_Obj **e;
        Tcl_ListObjGetElements(0, res, &n, &e);
        int lb;
        const char *bs = Tcl_GetStringFromObj(base_tails, &lb);
        for (int k = 0; k < n; k++) {
            const char *s = Tcl_GetString(e[k]);
            if (lb && !strncmp(s, bs, (size_t)lb)) { s += lb; if (*s == '/') s++; }
            Tcl_ListObjAppendElement(0, cau, Tcl_NewStringObj(s, -1));
        }
        Tcl_DecrRefCount(res);
        res = cau;
        Tcl_IncrRefCount(res);
    }
    if (r == TCL_OK) {
        int n;
        Tcl_ListObjLength(0, res, &n);
        if (n == 0 && !quieto) {
            Tcl_Obj *m = Tcl_NewStringObj(np > 1 ? "no files matched glob patterns \"" : "no files matched glob pattern \"", -1);
            for (int k = i; k < objc; k++) {
                if (k > i) Tcl_AppendToObj(m, juntar ? "/" : " ", 1);
                Tcl_AppendObjToObj(m, objv[k]);
            }
            Tcl_AppendToObj(m, "\"", 1);
            Tcl_SetObjResult(interp, m);
            r = TCL_ERROR;
        } else Tcl_SetObjResult(interp, res);
    }
    Tcl_DecrRefCount(res);
    Tcl_DecrRefCount(pads);
    if (prefixo && base) Tcl_DecrRefCount(base);
    if (pref_cauda) Tcl_DecrRefCount(pref_cauda);
    if (tp) {
        if (td.macType) Tcl_DecrRefCount(td.macType);
        if (td.macCreator) Tcl_DecrRefCount(td.macCreator);
    }
    return r;
}

/* ================================================================ cd, pwd, source */
static int cmd_cd(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc > 2) { Tcl_WrongNumArgs(interp, 1, objv, "?dirName?"); return TCL_ERROR; }
    Tcl_Obj *d = objc == 2 ? objv[1] : Tcl_NewStringObj("~", 1);
    Tcl_IncrRefCount(d);
    int r = TCL_OK;
    if (!Tcl_FSGetNormalizedPath(interp, d)) r = TCL_ERROR;
    else if (Tcl_FSChdir(d) != 0)
        r = mos_tcl12f_erro_posix(interp, "couldn't change working directory to \"%s\"", Tcl_GetString(d));
    Tcl_DecrRefCount(d);
    return r;
}
static int cmd_pwd(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    if (objc != 1) { Tcl_WrongNumArgs(interp, 1, objv, 0); return TCL_ERROR; }
    Tcl_Obj *c = Tcl_FSGetCwd(interp);
    if (!c) return TCL_ERROR;
    Tcl_SetObjResult(interp, c);
    Tcl_DecrRefCount(c);
    return TCL_OK;
}
static int cmd_source(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    const char *enc = 0;
    if (objc == 4 && !strcmp(Tcl_GetString(objv[1]), "-encoding")) enc = Tcl_GetString(objv[2]);
    else if (objc != 2) { Tcl_WrongNumArgs(interp, 1, objv, "?-encoding name? fileName"); return TCL_ERROR; }
    if (objc == 2 && Tcl_GetString(objv[1])[0] == '-' && !strcmp(Tcl_GetString(objv[1]), "-encoding")) {
        Tcl_WrongNumArgs(interp, 1, objv, "?-encoding name? fileName");
        return TCL_ERROR;
    }
    return Tcl_FSEvalFileEx(interp, objv[objc - 1], enc);
}

/* ================================================================ clock */
static const char *const g_dias[] = {"Sunday", "Monday", "Tuesday", "Wednesday", "Thursday", "Friday", "Saturday"};
static const char *const g_meses[] = {"January", "February", "March", "April", "May", "June", "July", "August",
                                      "September", "October", "November", "December"};

typedef struct { int tipo; long desloc; const char *nome; } Fuso;  /* 0 local, 1 fixo (desloc em s) */
static int le_fuso(Tcl_Interp *interp, const char *s, Fuso *f) {
    if (!*s || !strcmp(s, ":localtime")) { f->tipo = 0; return TCL_OK; }
    if (!strcmp(s, ":UTC") || !strcmp(s, "UTC") || !strcmp(s, ":GMT") || !strcmp(s, "GMT") || !strcmp(s, ":Etc/UTC") ||
        !strcmp(s, ":Etc/GMT") || !strcmp(s, "Z")) {
        f->tipo = 1;
        f->desloc = 0;
        f->nome = strstr(s, "GMT") ? "GMT" : "UTC";
        return TCL_OK;
    }
    if ((s[0] == '+' || s[0] == '-') && strlen(s) >= 5) {
        int ok = 1;
        for (int i = 1; s[i]; i++) if (!(s[i] >= '0' && s[i] <= '9')) ok = 0;
        if (ok) {
            int hh = (s[1] - '0') * 10 + (s[2] - '0'), mm = (s[3] - '0') * 10 + (s[4] - '0'), ss = 0;
            if (strlen(s) >= 7) ss = (s[5] - '0') * 10 + (s[6] - '0');
            f->tipo = 1;
            f->nome = 0;
            f->desloc = (s[0] == '-' ? -1 : 1) * (hh * 3600L + mm * 60 + ss);
            return TCL_OK;
        }
    }
    mos_tcl12f_erro(interp, "time zone \"%s\" not found", s);
    return TCL_ERROR;
}
static void quebra(long t, const Fuso *f, struct tm *tm) {
    time_t x = (time_t)t;
    if (f->tipo == 0) { localtime_r(&x, tm); return; }
    x += f->desloc;
    gmtime_r(&x, tm);
    tm->tm_gmtoff = f->desloc;
    tm->tm_zone = 0;
}
static long junta(struct tm *tm, const Fuso *f) {
    if (f->tipo == 0) { tm->tm_isdst = -1; return (long)mktime(tm); }
    return (long)timegm(tm) - f->desloc;
}
/* semana ISO 8601: a semana é a da quinta-feira dela */
static int dias_do_ano(int y) { return 365 + ((y % 4 == 0 && y % 100) || y % 400 == 0); }
static void semana_iso(const struct tm *tm, int *ano, int *sem) {
    int wd = (tm->tm_wday + 6) % 7;                 /* segunda = 0 */
    int y = tm->tm_year + 1900;
    int qui = tm->tm_yday - wd + 3;
    if (qui < 0) { y--; qui += dias_do_ano(y); }
    else if (qui >= dias_do_ano(y)) { qui -= dias_do_ano(y); y++; }
    *ano = y;
    *sem = qui / 7 + 1;
}
static void formata(Tcl_Obj *r, const char *fmt, long t, const Fuso *fu, const struct tm *tm) {
    char b[64];
    for (const char *p = fmt; *p; p++) {
        if (*p != '%' || !p[1]) { Tcl_AppendToObj(r, p, 1); continue; }
        p++;
        if ((*p == 'E' || *p == 'O') && p[1]) p++;  /* variantes da localidade: na C são as mesmas */
        int ia, isem;
        switch (*p) {
        case 'a': Tcl_AppendToObj(r, g_dias[tm->tm_wday], 3); break;
        case 'A': Tcl_AppendToObj(r, g_dias[tm->tm_wday], -1); break;
        case 'b': case 'h': Tcl_AppendToObj(r, g_meses[tm->tm_mon], 3); break;
        case 'B': Tcl_AppendToObj(r, g_meses[tm->tm_mon], -1); break;
        case 'c': formata(r, "%a %b %e %H:%M:%S %Y", t, fu, tm); break;
        case 'C': snprintf(b, sizeof b, "%02d", (tm->tm_year + 1900) / 100); Tcl_AppendToObj(r, b, -1); break;
        case 'd': snprintf(b, sizeof b, "%02d", tm->tm_mday); Tcl_AppendToObj(r, b, -1); break;
        case 'D': formata(r, "%m/%d/%Y", t, fu, tm); break;
        case 'e': snprintf(b, sizeof b, "%2d", tm->tm_mday); Tcl_AppendToObj(r, b, -1); break;
        case 'g': semana_iso(tm, &ia, &isem); snprintf(b, sizeof b, "%02d", ia % 100); Tcl_AppendToObj(r, b, -1); break;
        case 'G': semana_iso(tm, &ia, &isem); snprintf(b, sizeof b, "%04d", ia); Tcl_AppendToObj(r, b, -1); break;
        case 'H': snprintf(b, sizeof b, "%02d", tm->tm_hour); Tcl_AppendToObj(r, b, -1); break;
        case 'I': snprintf(b, sizeof b, "%02d", (tm->tm_hour + 11) % 12 + 1); Tcl_AppendToObj(r, b, -1); break;
        case 'j': snprintf(b, sizeof b, "%03d", tm->tm_yday + 1); Tcl_AppendToObj(r, b, -1); break;
        case 'J': {                                  /* dia juliano */
            long dias = (long)((t + (fu->tipo ? fu->desloc : tm->tm_gmtoff)) / 86400);
            if ((t + (fu->tipo ? fu->desloc : tm->tm_gmtoff)) < 0 && (t + (fu->tipo ? fu->desloc : tm->tm_gmtoff)) % 86400) dias--;
            snprintf(b, sizeof b, "%ld", dias + 2440588L);
            Tcl_AppendToObj(r, b, -1);
            break;
        }
        case 'k': snprintf(b, sizeof b, "%2d", tm->tm_hour); Tcl_AppendToObj(r, b, -1); break;
        case 'l': snprintf(b, sizeof b, "%2d", (tm->tm_hour + 11) % 12 + 1); Tcl_AppendToObj(r, b, -1); break;
        case 'm': snprintf(b, sizeof b, "%02d", tm->tm_mon + 1); Tcl_AppendToObj(r, b, -1); break;
        case 'M': snprintf(b, sizeof b, "%02d", tm->tm_min); Tcl_AppendToObj(r, b, -1); break;
        case 'n': Tcl_AppendToObj(r, "\n", 1); break;
        case 'N': snprintf(b, sizeof b, "%2d", tm->tm_mon + 1); Tcl_AppendToObj(r, b, -1); break;
        case 'p': Tcl_AppendToObj(r, tm->tm_hour < 12 ? "AM" : "PM", 2); break;
        case 'P': Tcl_AppendToObj(r, tm->tm_hour < 12 ? "am" : "pm", 2); break;
        case 'r': formata(r, "%I:%M:%S %p", t, fu, tm); break;
        case 'R': formata(r, "%H:%M", t, fu, tm); break;
        case 's': snprintf(b, sizeof b, "%ld", t); Tcl_AppendToObj(r, b, -1); break;
        case 'S': snprintf(b, sizeof b, "%02d", tm->tm_sec); Tcl_AppendToObj(r, b, -1); break;
        case 't': Tcl_AppendToObj(r, "\t", 1); break;
        case 'T': formata(r, "%H:%M:%S", t, fu, tm); break;
        case 'u': snprintf(b, sizeof b, "%d", tm->tm_wday ? tm->tm_wday : 7); Tcl_AppendToObj(r, b, -1); break;
        case 'U': snprintf(b, sizeof b, "%02d", (tm->tm_yday + 7 - tm->tm_wday) / 7); Tcl_AppendToObj(r, b, -1); break;
        case 'V': semana_iso(tm, &ia, &isem); snprintf(b, sizeof b, "%02d", isem); Tcl_AppendToObj(r, b, -1); break;
        case 'w': snprintf(b, sizeof b, "%d", tm->tm_wday); Tcl_AppendToObj(r, b, -1); break;
        case 'W': snprintf(b, sizeof b, "%02d", (tm->tm_yday + 7 - (tm->tm_wday + 6) % 7) / 7); Tcl_AppendToObj(r, b, -1); break;
        case 'x': formata(r, "%m/%d/%y", t, fu, tm); break;
        case 'X': formata(r, "%H:%M:%S", t, fu, tm); break;
        case 'y': snprintf(b, sizeof b, "%02d", (tm->tm_year + 1900) % 100); Tcl_AppendToObj(r, b, -1); break;
        case 'Y': snprintf(b, sizeof b, "%04d", tm->tm_year + 1900); Tcl_AppendToObj(r, b, -1); break;
        case 'z': {
            long o = fu->tipo ? fu->desloc : tm->tm_gmtoff;
            long a = o < 0 ? -o : o;
            snprintf(b, sizeof b, "%c%02ld%02ld", o < 0 ? '-' : '+', a / 3600, (a / 60) % 60);
            Tcl_AppendToObj(r, b, -1);
            break;
        }
        case 'Z':
            if (fu->tipo == 1 && fu->nome) Tcl_AppendToObj(r, fu->nome, -1);
            else if (fu->tipo == 1) {
                long o = fu->desloc, a = o < 0 ? -o : o;
                snprintf(b, sizeof b, "%c%02ld%02ld", o < 0 ? '-' : '+', a / 3600, (a / 60) % 60);
                Tcl_AppendToObj(r, b, -1);
            } else Tcl_AppendToObj(r, tm->tm_zone ? tm->tm_zone : "", -1);
            break;
        case '%': Tcl_AppendToObj(r, "%", 1); break;
        case '+': formata(r, "%a %b %e %H:%M:%S %Z %Y", t, fu, tm); break;
        default: Tcl_AppendToObj(r, p - 1, 2); break;
        }
    }
}

/* opções comuns: -format -gmt -locale -timezone -base */
typedef struct { const char *fmt; Fuso fuso; long base; int tem_base; } OpcoesClock;
static int le_opcoes_clock(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int aceita_fmt, int aceita_base,
                           OpcoesClock *o) {
    o->fmt = 0;
    o->fuso.tipo = 0;
    o->fuso.desloc = 0;
    o->fuso.nome = 0;
    o->tem_base = 0;
    if (objc % 2) {
        mos_tcl12f_erro(interp, "wrong # args: should be \"clock %s ...\"", "subcommand");
        return TCL_ERROR;
    }
    int gmt = 0;
    const char *tz = 0;
    for (int i = 0; i + 1 < objc; i += 2) {
        const char *k = Tcl_GetString(objv[i]);
        if (!strcmp(k, "-format") && aceita_fmt) o->fmt = Tcl_GetString(objv[i + 1]);
        else if (!strcmp(k, "-gmt")) { if (Tcl_GetBooleanFromObj(interp, objv[i + 1], &gmt) != TCL_OK) return TCL_ERROR; }
        else if (!strcmp(k, "-locale")) {
            const char *l = Tcl_GetString(objv[i + 1]);
            if (*l && strcmp(l, "C") && strcmp(l, "c") && strcmp(l, "current") && strcmp(l, "system") &&
                strncmp(l, "en", 2)) {
                mos_tcl12f_erro(interp, "locale \"%s\" not supported: only the C (English) locale is available", l);
                return TCL_ERROR;
            }
        } else if (!strcmp(k, "-timezone")) tz = Tcl_GetString(objv[i + 1]);
        else if (!strcmp(k, "-base") && aceita_base) {
            if (Tcl_GetLongFromObj(interp, objv[i + 1], &o->base) != TCL_OK) return TCL_ERROR;
            o->tem_base = 1;
        } else {
            mos_tcl12f_erro(interp, "bad switch \"%s\", must be %s-gmt, -locale or -timezone", k,
                            aceita_base ? "-base, -format, " : aceita_fmt ? "-format, " : "");
            return TCL_ERROR;
        }
    }
    if (gmt && tz) { mos_tcl12f_erro(interp, "cannot use -gmt and -timezone in same call"); return TCL_ERROR; }
    if (gmt) { o->fuso.tipo = 1; o->fuso.desloc = 0; o->fuso.nome = "GMT"; }
    else if (tz && le_fuso(interp, tz, &o->fuso) != TCL_OK) return TCL_ERROR;
    return TCL_OK;
}

/* ---------------------------------------------------------------- scan */
static int casa_nome(const char **s, const char *const *nomes, int n) {
    for (int i = 0; i < n; i++) {
        size_t l = strlen(nomes[i]);
        if (!strncasecmp(*s, nomes[i], l)) { *s += l; return i; }
    }
    for (int i = 0; i < n; i++) if (!strncasecmp(*s, nomes[i], 3)) { *s += 3; return i; }
    return -1;
}
static int le_num(const char **s, int max, long *v) {
    const char *p = *s;
    int neg = 0;
    if (*p == '-' || *p == '+') { neg = *p == '-'; p++; }
    int k = 0;
    long x = 0;
    while (*p >= '0' && *p <= '9' && k < max) { x = x * 10 + (*p - '0'); p++; k++; }
    if (!k) return 0;
    *v = neg ? -x : x;
    *s = p;
    return 1;
}
typedef struct { long ano, mes, dia, hora, min, seg, jday, yday, epoch; int pm, tem_pm, tem_ano, tem_data, tem_hora, tem_epoch, tem_fuso; long fuso; } Campos;
static int scan_formato(const char *in, const char *fmt, Campos *c) {
    const char *s = in;
    for (const char *f = fmt; *f; f++) {
        if (*f == ' ' || *f == '\t' || *f == '\n') { while (*s == ' ' || *s == '\t' || *s == '\n') s++; continue; }
        if (*f != '%') { if (*s != *f) return 0; s++; continue; }
        f++;
        if ((*f == 'E' || *f == 'O') && f[1]) f++;
        long v;
        while (*s == ' ' && strchr("deklHIMSmyYjNs", *f)) s++;
        switch (*f) {
        case 'Y': if (!le_num(&s, 4, &v)) return 0; c->ano = v; c->tem_ano = c->tem_data = 1; break;
        case 'y': if (!le_num(&s, 2, &v)) return 0; c->ano = v < 38 ? 2000 + v : 1900 + v; c->tem_ano = c->tem_data = 1; break;
        case 'm': case 'N': if (!le_num(&s, 2, &v)) return 0; c->mes = v; c->tem_data = 1; break;
        case 'd': case 'e': if (!le_num(&s, 2, &v)) return 0; c->dia = v; c->tem_data = 1; break;
        case 'H': case 'k': if (!le_num(&s, 2, &v)) return 0; c->hora = v; c->tem_hora = 1; break;
        case 'I': case 'l': if (!le_num(&s, 2, &v)) return 0; c->hora = v % 12; c->tem_hora = 1; break;
        case 'M': if (!le_num(&s, 2, &v)) return 0; c->min = v; c->tem_hora = 1; break;
        case 'S': if (!le_num(&s, 2, &v)) return 0; c->seg = v; c->tem_hora = 1; break;
        case 'j': if (!le_num(&s, 3, &v)) return 0; c->yday = v; c->tem_data = 1; break;
        case 'J': if (!le_num(&s, 9, &v)) return 0; c->jday = v; c->tem_data = 1; break;
        case 's': if (!le_num(&s, 19, &v)) return 0; c->epoch = v; c->tem_epoch = 1; break;
        case 'p': case 'P':
            if (!strncasecmp(s, "am", 2)) { c->pm = 0; c->tem_pm = 1; s += 2; }
            else if (!strncasecmp(s, "pm", 2)) { c->pm = 1; c->tem_pm = 1; s += 2; }
            else return 0;
            break;
        case 'b': case 'B': case 'h': { int m = casa_nome(&s, g_meses, 12); if (m < 0) return 0; c->mes = m + 1; c->tem_data = 1; break; }
        case 'a': case 'A': { if (casa_nome(&s, g_dias, 7) < 0) return 0; break; }
        case 'z': {
            int sinal = *s == '-' ? -1 : *s == '+' ? 1 : 0;
            if (!sinal) return 0;
            s++;
            long hhmm;
            const char *ini = s;
            if (!le_num(&s, 4, &hhmm) || s - ini != 4) return 0;
            c->fuso = sinal * ((hhmm / 100) * 3600 + (hhmm % 100) * 60);
            c->tem_fuso = 1;
            break;
        }
        case 'Z':
            if (!strncmp(s, "UTC", 3) || !strncmp(s, "GMT", 3)) { s += 3; c->fuso = 0; c->tem_fuso = 1; }
            else { while ((*s >= 'A' && *s <= 'Z')) s++; }
            break;
        case 'D': {
            Campos t = *c;
            const char *q = s;
            if (!le_num(&q, 2, &v)) return 0; t.mes = v;
            if (*q++ != '/') return 0;
            if (!le_num(&q, 2, &v)) return 0; t.dia = v;
            if (*q++ != '/') return 0;
            if (!le_num(&q, 4, &v)) return 0; t.ano = v < 100 ? (v < 38 ? 2000 + v : 1900 + v) : v;
            t.tem_ano = t.tem_data = 1;
            *c = t;
            s = q;
            break;
        }
        case 'T': case 'R': {
            if (!le_num(&s, 2, &v)) return 0; c->hora = v;
            if (*s++ != ':') return 0;
            if (!le_num(&s, 2, &v)) return 0; c->min = v;
            if (*f == 'T') { if (*s++ != ':') return 0; if (!le_num(&s, 2, &v)) return 0; c->seg = v; }
            c->tem_hora = 1;
            break;
        }
        case '%': if (*s++ != '%') return 0; break;
        case 'n': case 't': while (*s == ' ' || *s == '\t' || *s == '\n') s++; break;
        default: return 0;
        }
    }
    while (*s == ' ' || *s == '\t' || *s == '\n') s++;
    return *s == 0;
}
/* forma livre: datas ISO e americanas, horas, now/today/yesterday/tomorrow, relativos "N unit(s) [ago]" */
static int scan_livre(const char *in, Campos *c, long *relativo_s, long *rel_dias, long *rel_meses) {
    const char *s = in;
    *relativo_s = *rel_dias = *rel_meses = 0;
    for (;;) {
        while (*s == ' ' || *s == '\t' || *s == ',') s++;
        if (!*s) break;
        long a, b, d;
        const char *q = s;
        if (!strncasecmp(s, "now", 3)) { s += 3; continue; }
        if (!strncasecmp(s, "today", 5)) { s += 5; continue; }
        if (!strncasecmp(s, "tomorrow", 8)) { *rel_dias += 1; s += 8; continue; }
        if (!strncasecmp(s, "yesterday", 9)) { *rel_dias -= 1; s += 9; continue; }
        if (!strncasecmp(s, "midnight", 8)) { c->hora = c->min = c->seg = 0; c->tem_hora = 1; s += 8; continue; }
        if (*s == 'T' && s[1] >= '0' && s[1] <= '9') { s++; continue; }
        if ((*s == 'Z' || *s == 'z') && (s[1] == 0 || s[1] == ' ')) { c->fuso = 0; c->tem_fuso = 1; s++; continue; }
        if (!strncasecmp(s, "UTC", 3) || !strncasecmp(s, "GMT", 3)) { c->fuso = 0; c->tem_fuso = 1; s += 3; continue; }
        if ((*s == '+' || *s == '-') && c->tem_hora) {
            const char *r = s + 1;
            long hhmm;
            if (le_num(&r, 4, &hhmm) && r - s == 5) {
                c->fuso = (*s == '-' ? -1 : 1) * ((hhmm / 100) * 3600 + (hhmm % 100) * 60);
                c->tem_fuso = 1;
                s = r;
                continue;
            }
        }
        if (*s >= '0' && *s <= '9') {
            if (le_num(&q, 4, &a) && q - s == 4 && *q == '-') {                    /* AAAA-MM-DD */
                q++;
                if (!le_num(&q, 2, &b) || *q != '-') return 0;
                q++;
                if (!le_num(&q, 2, &d)) return 0;
                c->ano = a; c->mes = b; c->dia = d; c->tem_ano = c->tem_data = 1;
                s = q;
                continue;
            }
            q = s;
            if (le_num(&q, 8, &a) && q - s == 8 && (*q == 0 || *q == ' ' || *q == 'T')) {   /* AAAAMMDD */
                c->ano = a / 10000; c->mes = (a / 100) % 100; c->dia = a % 100; c->tem_ano = c->tem_data = 1;
                s = q;
                continue;
            }
            q = s;
            if (le_num(&q, 2, &a) && *q == '/') {                                   /* MM/DD/AAAA ou MM/DD */
                q++;
                if (!le_num(&q, 2, &b)) return 0;
                c->mes = a; c->dia = b; c->tem_data = 1;
                if (*q == '/') {
                    q++;
                    if (!le_num(&q, 4, &d)) return 0;
                    c->ano = d < 100 ? (d < 38 ? 2000 + d : 1900 + d) : d;
                    c->tem_ano = 1;
                }
                s = q;
                continue;
            }
            q = s;
            if (le_num(&q, 2, &a) && *q == ':') {                                   /* HH:MM(:SS) */
                q++;
                if (!le_num(&q, 2, &b)) return 0;
                d = 0;
                if (*q == ':') { q++; if (!le_num(&q, 2, &d)) return 0; }
                c->hora = a; c->min = b; c->seg = d; c->tem_hora = 1;
                while (*q == ' ') q++;
                if (!strncasecmp(q, "am", 2)) { c->pm = 0; c->tem_pm = 1; q += 2; }
                else if (!strncasecmp(q, "pm", 2)) { c->pm = 1; c->tem_pm = 1; q += 2; }
                s = q;
                continue;
            }
        }
        /* relativo: [+-]N unidade [ago] */
        q = s;
        long n;
        if (le_num(&q, 12, &n)) {
            while (*q == ' ') q++;
            static const char *const un[] = {"second", "sec", "minute", "min", "hour", "day", "week", "fortnight",
                                             "month", "year", 0};
            int u = -1;
            size_t ul = 0;
            for (int i = 0; un[i]; i++) {
                size_t l = strlen(un[i]);
                if (!strncasecmp(q, un[i], l) && l > ul) { u = i; ul = l; }
            }
            if (u < 0) return 0;
            q += ul;
            if (*q == 's' || *q == 'S') q++;
            const char *r = q;
            while (*r == ' ') r++;
            if (!strncasecmp(r, "ago", 3)) { n = -n; q = r + 3; }
            switch (u) {
            case 0: case 1: *relativo_s += n; break;
            case 2: case 3: *relativo_s += n * 60; break;
            case 4: *relativo_s += n * 3600; break;
            case 5: *rel_dias += n; break;
            case 6: *rel_dias += n * 7; break;
            case 7: *rel_dias += n * 14; break;
            case 8: *rel_meses += n; break;
            case 9: *rel_meses += n * 12; break;
            }
            s = q;
            continue;
        }
        /* nome de mês: "Jan 5 2024", "5 January 2024" */
        q = s;
        int m = casa_nome(&q, g_meses, 12);
        if (m >= 0) {
            while (*q && *q != ' ' && *q != ',' && *q != '.') q++;
            while (*q == ' ' || *q == '.') q++;
            c->mes = m + 1;
            c->tem_data = 1;
            if (le_num(&q, 2, &d)) {
                c->dia = d;
                while (*q == ' ' || *q == ',') q++;
                const char *r = q;
                if (le_num(&r, 4, &a) && r - q == 4 && *r != ':') { c->ano = a; c->tem_ano = 1; q = r; }
            }
            s = q;
            continue;
        }
        q = s;
        if (casa_nome(&q, g_dias, 7) >= 0) {
            while (*q && *q != ' ' && *q != ',') q++;
            s = q;
            continue;
        }
        return 0;
    }
    return 1;
}
static int clock_scan(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    if (objc < 3) { Tcl_WrongNumArgs(interp, 2, objv, "string ?-base seconds? ?-format string? ?-gmt boolean? ?-locale LOCALE? ?-timezone ZONE?"); return TCL_ERROR; }
    OpcoesClock o;
    if (le_opcoes_clock(interp, objc - 3, objv + 3, 1, 1, &o) != TCL_OK) return TCL_ERROR;
    const char *in = Tcl_GetString(objv[2]);
    long base = o.tem_base ? o.base : (long)time(0);
    struct tm bt;
    quebra(base, &o.fuso, &bt);
    Campos c;
    memset(&c, 0, sizeof c);
    c.ano = bt.tm_year + 1900;
    c.mes = bt.tm_mon + 1;
    c.dia = bt.tm_mday;
    long rs = 0, rd = 0, rm = 0;
    if (o.fmt) {
        if (!scan_formato(in, o.fmt, &c)) {
            mos_tcl12f_erro(interp, "input string does not match supplied format");
            Tcl_SetErrorCode(interp, "CLOCK", "badInputString", (char *)0);
            return TCL_ERROR;
        }
        if (c.tem_data && !c.tem_ano) { c.ano = bt.tm_year + 1900; }
        if (!c.tem_data && !c.tem_hora && !c.tem_epoch) { /* só literais: a base no começo do dia */ }
    } else if (!scan_livre(in, &c, &rs, &rd, &rm)) {
        mos_tcl12f_erro(interp, "unable to convert date-time string \"%s\"", in);
        Tcl_SetErrorCode(interp, "CLOCK", "badInputString", (char *)0);
        return TCL_ERROR;
    }
    long r;
    if (c.tem_epoch) r = c.epoch;
    else {
        Fuso f = o.fuso;
        if (c.tem_fuso) { f.tipo = 1; f.desloc = c.fuso; f.nome = 0; }
        struct tm tm;
        memset(&tm, 0, sizeof tm);
        if (c.jday) {
            long t = (c.jday - 2440588L) * 86400;
            struct tm j;
            Fuso u = {1, 0, "UTC"};
            quebra(t, &u, &j);
            c.ano = j.tm_year + 1900; c.mes = j.tm_mon + 1; c.dia = j.tm_mday;
        }
        tm.tm_year = (int)c.ano - 1900;
        tm.tm_mon = (int)c.mes - 1 + (int)rm;
        tm.tm_mday = c.yday ? (int)c.yday : (int)c.dia;
        if (c.yday) tm.tm_mon = (int)rm;
        tm.tm_mday += (int)rd;
        if (c.tem_hora) {
            long h = c.hora;
            if (c.tem_pm) h = (h % 12) + (c.pm ? 12 : 0);
            tm.tm_hour = (int)h; tm.tm_min = (int)c.min; tm.tm_sec = (int)c.seg;
        } else if (!o.fmt && (rs || rd || rm) && !c.tem_data) {
            tm.tm_hour = bt.tm_hour; tm.tm_min = bt.tm_min; tm.tm_sec = bt.tm_sec;   /* "1 hour" a partir de agora */
        } else if (!o.fmt && !c.tem_data && !c.tem_hora && !rs && !rd && !rm && strncasecmp(in, "today", 5)) {
            tm.tm_hour = bt.tm_hour; tm.tm_min = bt.tm_min; tm.tm_sec = bt.tm_sec;   /* "now" */
        }
        r = junta(&tm, &f) + rs;
    }
    Tcl_SetObjResult(interp, Tcl_NewWideIntObj((Tcl_WideInt)r));
    return TCL_OK;
}
static int clock_add(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    if (objc < 3) { Tcl_WrongNumArgs(interp, 2, objv, "clockval ?number units?... ?-gmt boolean? ?-locale LOCALE? ?-timezone ZONE?"); return TCL_ERROR; }
    long t;
    if (Tcl_GetLongFromObj(interp, objv[2], &t) != TCL_OK) return TCL_ERROR;
    int i = 3;
    int fim = objc;
    for (int k = 3; k < objc; k++) if (Tcl_GetString(objv[k])[0] == '-' && !(Tcl_GetString(objv[k])[1] >= '0' && Tcl_GetString(objv[k])[1] <= '9')) { fim = k; break; }
    OpcoesClock o;
    if (le_opcoes_clock(interp, objc - fim, objv + fim, 0, 0, &o) != TCL_OK) return TCL_ERROR;
    if ((fim - i) % 2) {
        mos_tcl12f_erro(interp, "wrong # args: should be \"%s add clockval ?number units?... ?-gmt boolean? ?-locale LOCALE? ?-timezone ZONE?\"", Tcl_GetString(objv[0]));
        return TCL_ERROR;
    }
    static const char *const un[] = {"seconds", "minutes", "hours", "days", "weekdays", "weeks", "months", "years", 0};
    for (; i + 1 < fim; i += 2) {
        long n;
        if (Tcl_GetLongFromObj(interp, objv[i], &n) != TCL_OK) return TCL_ERROR;
        const char *u = Tcl_GetString(objv[i + 1]);
        size_t lu = strlen(u);
        int k = -1;
        for (int j = 0; un[j]; j++)
            if (lu && (!strncmp(un[j], u, lu) || (lu == strlen(un[j]) - 1 && !strncmp(un[j], u, lu)))) { k = j; break; }
        if (k < 0) {
            mos_tcl12f_erro(interp, "unknown unit \"%s\", must be days, hours, minutes, months, seconds, weekdays, weeks, or years", u);
            return TCL_ERROR;
        }
        if (k == 0) { t += n; continue; }
        if (k == 1) { t += n * 60; continue; }
        if (k == 2) { t += n * 3600; continue; }
        struct tm tm;
        quebra(t, &o.fuso, &tm);
        if (k == 3) tm.tm_mday += (int)n;
        else if (k == 5) tm.tm_mday += (int)(n * 7);
        else if (k == 4) {                           /* dias úteis */
            long passo = n < 0 ? -1 : 1, falta = n < 0 ? -n : n;
            while (falta > 0) {
                tm.tm_mday += (int)passo;
                struct tm c2 = tm;
                long x = junta(&c2, &o.fuso);
                struct tm d;
                quebra(x, &o.fuso, &d);
                tm = d;
                if (d.tm_wday != 0 && d.tm_wday != 6) falta--;
            }
        } else {
            int meses = k == 6 ? (int)n : (int)(n * 12);
            int m = tm.tm_mon + meses;
            int ano = tm.tm_year + m / 12 - (m % 12 < 0 ? 1 : 0);
            m = ((m % 12) + 12) % 12;
            static const int dm[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
            int y = ano + 1900;
            int max = dm[m] + (m == 1 && ((y % 4 == 0 && y % 100) || y % 400 == 0));
            tm.tm_year = ano;
            tm.tm_mon = m;
            if (tm.tm_mday > max) tm.tm_mday = max;      /* 31 de janeiro + 1 mês = 28/29 de fevereiro */
        }
        t = junta(&tm, &o.fuso);
    }
    Tcl_SetObjResult(interp, Tcl_NewWideIntObj((Tcl_WideInt)t));
    return TCL_OK;
}
static int cmd_clock(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    (void)cd;
    static const char *const subs[] = {"add", "clicks", "format", "microseconds", "milliseconds", "scan", "seconds", 0};
    enum { ADD, CLICKS, FORMAT, MICRO, MILLI, SCAN, SECONDS };
    if (objc < 2) { Tcl_WrongNumArgs(interp, 1, objv, "subcommand ?argument ...?"); return TCL_ERROR; }
    int sub;
    if (mos_tcl12f_indice(interp, objv[1], subs, "subcommand", 0, &sub) != TCL_OK) return TCL_ERROR;
    long long us;
    switch (sub) {
    case CLICKS: {
        int modo = 0;
        if (objc == 3) {
            static const char *const op[] = {"-microseconds", "-milliseconds", 0};
            int k;
            if (mos_tcl12f_indice(interp, objv[2], op, "option", 0, &k) != TCL_OK) return TCL_ERROR;
            modo = k ? 2 : 1;
        } else if (objc != 2) { Tcl_WrongNumArgs(interp, 2, objv, "?option?"); return TCL_ERROR; }
        us = mos_tcl12f_agora_us();
        /* sem opção: a unidade mais fina disponível (microssegundos), como no unix */
        Tcl_SetObjResult(interp, Tcl_NewWideIntObj((Tcl_WideInt)(modo == 2 ? us / 1000 : us)));
        return TCL_OK;
    }
    case MICRO: case MILLI: case SECONDS:
        if (objc != 2) { Tcl_WrongNumArgs(interp, 2, objv, 0); return TCL_ERROR; }
        us = mos_tcl12f_agora_us();
        Tcl_SetObjResult(interp, Tcl_NewWideIntObj((Tcl_WideInt)(sub == MICRO ? us : sub == MILLI ? us / 1000 : us / 1000000)));
        return TCL_OK;
    case FORMAT: {
        if (objc < 3) { Tcl_WrongNumArgs(interp, 2, objv, "clockval ?-format string? ?-gmt boolean? ?-locale LOCALE? ?-timezone ZONE?"); return TCL_ERROR; }
        Tcl_WideInt w;
        if (Tcl_GetWideIntFromObj(0, objv[2], &w) != TCL_OK) {
            mos_tcl12f_erro(interp, "expected integer but got \"%s\"", Tcl_GetString(objv[2]));
            return TCL_ERROR;
        }
        OpcoesClock o;
        if (le_opcoes_clock(interp, objc - 3, objv + 3, 1, 0, &o) != TCL_OK) return TCL_ERROR;
        struct tm tm;
        quebra((long)w, &o.fuso, &tm);
        Tcl_Obj *r = Tcl_NewObj();
        formata(r, o.fmt ? o.fmt : "%a %b %d %H:%M:%S %Z %Y", (long)w, &o.fuso, &tm);
        Tcl_SetObjResult(interp, r);
        return TCL_OK;
    }
    case SCAN: return clock_scan(interp, objc, objv);
    case ADD: return clock_add(interp, objc, objv);
    }
    return TCL_ERROR;
}

/* ================================================================ registro */
void mos_tcl12f_cmds_arquivo(Tcl_Interp *interp) {
    Tcl_CreateObjCommand(interp, "file", cmd_file, 0, 0);
    Tcl_CreateObjCommand(interp, "glob", cmd_glob, 0, 0);
    Tcl_CreateObjCommand(interp, "cd", cmd_cd, 0, 0);
    Tcl_CreateObjCommand(interp, "pwd", cmd_pwd, 0, 0);
    Tcl_CreateObjCommand(interp, "source", cmd_source, 0, 0);
    Tcl_CreateObjCommand(interp, "clock", cmd_clock, 0, 0);
}
void mos_tcl12_cmds_fs(Tcl_Interp *interp) {
    mos_tcl12f_cmds_arquivo(interp);
    mos_tcl12f_cmds_pacote(interp);
    mos_tcl12f_cmds_interp(interp);
}
