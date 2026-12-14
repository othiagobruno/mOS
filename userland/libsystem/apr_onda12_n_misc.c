/*
 * mOS libSystem — libapr-1, o resto do núcleo: apr_strerror, versão, apr_getopt/apr_getopt_long (com interleave),
 * ambiente, apr_filepath_* (merge com as flags NOTABOVEROOT/SECUREROOT/NOTRELATIVE/NOTABSOLUTE), diretório
 * temporário, codificações, usuários e grupos, senha, DSO (dlopen) e sinais. Código original do mOS.
 */
#include "apr_onda12_n.h"

#ifndef W_OK
#define W_OK 2
#endif
#ifndef RPP_ECHO_OFF
#define RPP_ECHO_OFF 0
#endif
extern void *__stderrp;

/* ================================================================ apr_strerror */
static const char *msg_erro(apr_status_t s) {
    switch (s) {
    case APR_ENOSTAT: return "Could not perform a stat on the file.";
    case APR_ENOPOOL: return "A new pool could not be created.";
    case APR_EBADDATE: return "An invalid date has been provided";
    case APR_EINVALSOCK: return "An invalid socket was returned";
    case APR_ENOPROC: return "No process was provided and one was required.";
    case APR_ENOTIME: return "No time was provided and one was required.";
    case APR_ENODIR: return "No directory was provided and one was required.";
    case APR_ENOLOCK: return "No lock was provided and one was required.";
    case APR_ENOPOLL: return "No poll structure was provided and one was required.";
    case APR_ENOSOCKET: return "No socket was provided and one was required.";
    case APR_ENOTHREAD: return "No thread was provided and one was required.";
    case APR_ENOTHDKEY: return "No thread key structure was provided and one was required.";
    case APR_EGENERAL: return "Internal error (specific information not available)";
    case APR_ENOSHMAVAIL: return "No shared memory is currently available";
    case APR_EBADIP: return "The specified IP address is invalid.";
    case APR_EBADMASK: return "The specified network mask is invalid.";
    case APR_EDSOOPEN: return "DSO load failed";
    case APR_EABSOLUTE: return "The given path is absolute";
    case APR_ERELATIVE: return "The given path is relative";
    case APR_EINCOMPLETE: return "The given path is incomplete";
    case APR_EABOVEROOT: return "The given path was above the root path";
    case APR_EBADPATH: return "The given path is misformatted or contained invalid characters";
    case APR_EPATHWILD: return "The given path contained wildcard characters";
    case APR_ESYMNOTFOUND: return "Could not find the requested symbol.";
    case APR_EPROC_UNKNOWN: return "The process is not recognized.";
    case APR_ENOTENOUGHENTROPY: return "Not enough entropy to continue.";
    case APR_INCHILD: return "Your code just forked, and you are currently executing in the child process";
    case APR_INPARENT: return "Your code just forked, and you are currently executing in the parent process";
    case APR_DETACH: return "The specified thread is detached";
    case APR_NOTDETACH: return "The specified thread is not detached";
    case APR_CHILD_DONE: return "The specified child process is done executing";
    case APR_CHILD_NOTDONE: return "The specified child process is not done executing";
    case APR_TIMEUP: return "The timeout specified has expired";
    case APR_INCOMPLETE: return "Partial results are valid but processing is incomplete";
    case APR_BADCH: return "Bad character specified on command line";
    case APR_BADARG: return "Missing parameter for the specified command line option";
    case APR_EOF: return "End of file found";
    case APR_NOTFOUND: return "Could not find specified socket in poll list.";
    case APR_ANONYMOUS: return "Shared memory is implemented anonymously";
    case APR_FILEBASED: return "Shared memory is implemented using files";
    case APR_KEYBASED: return "Shared memory is implemented using a key system";
    case APR_EINIT: return "There is no error, this value signifies an initialized error code";
    case APR_ENOTIMPL: return "This function has not been implemented on this platform";
    case APR_EMISMATCH: return "passwords do not match";
    case APR_EBUSY: return "The given lock was busy.";
    }
    return "Error string not specified yet";
}

char *apr_strerror(apr_status_t statcode, char *buf, apr_size_t bufsize) {
    const char *m;
    char sis[128];
    if (statcode < APR_OS_START_ERROR) {
        if (strerror_r(statcode, sis, sizeof sis) != 0 && !sis[0]) snprintf(sis, sizeof sis, "Unknown error: %d", statcode);
        m = sis;
    } else if (statcode < APR_OS_START_USERERR) {
        m = msg_erro(statcode);
    } else if (statcode < APR_OS_START_EAIERR) {
        m = "APR does not understand this error code";
    } else if (statcode < APR_OS_START_SYSERR) {
        int e = statcode - APR_OS_START_EAIERR;
        m = e >= 1 && e <= 14 ? gai_strerror(e) : "Unknown error";
    } else {
        /* faixa SYSERR: no Unix, os códigos do resolvedor (h_errno) */
        int e = statcode - APR_OS_START_SYSERR;
        m = e == 1 ? "Unknown host" : e == 4 ? "No address for host" : "Unrecognized resolver error";
    }
    apr_cpystrn(buf, m, bufsize);
    return buf;
}

/* ================================================================ versão */
void apr_version(apr_version_t *pvsn) {
    pvsn->major = APR_MAJOR_VERSION;
    pvsn->minor = APR_MINOR_VERSION;
    pvsn->patch = APR_PATCH_VERSION;
    pvsn->is_dev = 0;
}
const char *apr_version_string(void) {
    static char v[16];
    if (!v[0]) snprintf(v, sizeof v, "%d.%d.%d", APR_MAJOR_VERSION, APR_MINOR_VERSION, APR_PATCH_VERSION);
    return v;
}

/* ================================================================ getopt */
apr_status_t apr_getopt_init(apr_getopt_t **os, apr_pool_t *cont, int argc, const char *const *argv) {
    apr_getopt_t *o = apr_pcalloc(cont, sizeof *o);
    if (!o) return APR_ENOMEM;
    o->cont = cont;
    o->reset = 0;
    o->errfn = (apr_getopt_err_fn_t *)fprintf;
    o->errarg = __stderrp;
    o->place = "";
    o->argc = argc;
    /* cópia do argv: o interleave reordena os argumentos sem mexer no vetor de quem chamou */
    const char **v = apr_palloc(cont, sizeof(char *) * (size_t)(argc + 1));
    for (int i = 0; i < argc; i++) v[i] = argv[i];
    v[argc] = NULL;
    o->argv = v;
    o->interleave = 0;
    o->ind = o->skip_start = o->skip_end = 1;
    *os = o;
    return APR_SUCCESS;
}

static const char *nome_prog(apr_getopt_t *os) { return apr_filepath_name_get(os->argv[0]); }

static apr_status_t err_curto(apr_getopt_t *os, const char *msg, int ch, apr_status_t st) {
    if (os->errfn) os->errfn(os->errarg, "%s: %s -- %c\n", nome_prog(os), msg, ch);
    return st;
}
/* no getopt_long a opção curta errada sai como "prog: msg: c" */
static apr_status_t err_char_longo(apr_getopt_t *os, const char *msg, int ch, apr_status_t st) {
    if (os->errfn) os->errfn(os->errarg, "%s: %s: %c\n", nome_prog(os), msg, ch);
    return st;
}
static apr_status_t err_longo(apr_getopt_t *os, const char *msg, const char *opt, apr_status_t st) {
    if (os->errfn) os->errfn(os->errarg, "%s: %s: %s\n", nome_prog(os), msg, opt);
    return st;
}

apr_status_t apr_getopt(apr_getopt_t *os, const char *opts, char *optch, const char **optarg) {
    if (os->reset) { os->place = ""; os->ind = 1; os->reset = 0; }
    if (!*os->place) {
        const char *a = os->ind < os->argc ? os->argv[os->ind] : NULL;
        /* fim: sem argumentos, um operando ou "-" sozinho; "--" é consumido */
        /* no fim, *optch devolve a última opção vista (os->opt); "-" sozinho vira a opção '-' */
        if (!a || a[0] != '-') { *optarg = NULL; *optch = (char)os->opt; return APR_EOF; }
        if (!a[1]) { os->opt = '-'; *optarg = NULL; *optch = '-'; return APR_EOF; }
        if (a[1] == '-' && !a[2]) { ++os->ind; *optarg = NULL; *optch = (char)os->opt; return APR_EOF; }
        os->place = a + 1;
    }
    os->opt = (unsigned char)*os->place++;
    const char *o = os->opt == ':' ? NULL : strchr(opts, os->opt);
    if (!o) {
        if (!*os->place) ++os->ind;
        *optch = (char)os->opt;
        *optarg = NULL;
        return err_curto(os, "illegal option", os->opt, APR_BADCH);
    }
    if (o[1] != ':') {
        *optarg = NULL;
        if (!*os->place) ++os->ind;
    } else {
        if (*os->place) *optarg = os->place;
        else if (os->argc <= ++os->ind) {
            os->place = "";
            *optch = (char)os->opt;
            *optarg = NULL;
            return err_curto(os, "option requires an argument", os->opt, APR_BADCH);
        } else *optarg = os->argv[os->ind];
        os->place = "";
        ++os->ind;
    }
    *optch = (char)os->opt;
    return APR_SUCCESS;
}

static void inverte(const char **v, int a, int b) {   /* inverte v[a..b) */
    for (b--; a < b; a++, b--) { const char *t = v[a]; v[a] = v[b]; v[b] = t; }
}
/* troca de lugar o bloco pulado [skip_start, skip_end) e a opção que acabou de ser lida [skip_end, ind),
 * mantendo a ordem dentro de cada bloco. Uma opção com erro não passa por aqui: fica dentro do bloco pulado. */
static void permuta(apr_getopt_t *os) {
    int nopc = os->ind - os->skip_end;
    if (os->interleave && nopc > 0 && os->skip_end > os->skip_start) {
        inverte(os->argv, os->skip_start, os->ind);
        inverte(os->argv, os->skip_start, os->skip_start + nopc);
        inverte(os->argv, os->skip_start + nopc, os->ind);
    }
    os->skip_start += nopc;
    os->skip_end += nopc;
}

apr_status_t apr_getopt_long(apr_getopt_t *os, const apr_getopt_option_t *opts, int *optch, const char **optarg) {
    if (os->reset) { os->place = ""; os->ind = os->skip_start = os->skip_end = 1; os->reset = 0; }
    *optarg = NULL;
    const char *p;
    if (!*os->place) {
        if (os->interleave) {
            while (os->ind < os->argc && *os->argv[os->ind] != '-') os->ind++;
            os->skip_end = os->ind;
        }
        if (os->ind >= os->argc || *os->argv[os->ind] != '-') { os->ind = os->skip_start; return APR_EOF; }
        p = os->argv[os->ind++] + 1;
        if (*p == '-' && p[1]) {
            /* opção longa: --nome ou --nome=valor */
            const char *nome = ++p;
            size_t len = strcspn(nome, "=");
            const apr_getopt_option_t *o = NULL;
            for (int i = 0; opts[i].optch; i++)
                if (opts[i].name && strlen(opts[i].name) == len && !strncmp(opts[i].name, nome, len)) { o = &opts[i]; break; }
            if (!o) return err_longo(os, "invalid option", nome - 2, APR_BADCH);
            *optch = o->optch;
            if (o->has_arg) {
                if (nome[len] == '=') *optarg = nome + len + 1;
                else if (os->ind >= os->argc) return err_longo(os, "missing argument", nome - 2, APR_BADARG);
                else *optarg = os->argv[os->ind++];
            } else if (nome[len] == '=') return err_longo(os, "erroneous argument", nome - 2, APR_BADARG);
            permuta(os);
            return APR_SUCCESS;
        }
        if (*p == '-') {                 /* "--": fim das opções */
            permuta(os);
            os->ind = os->skip_start;
            return APR_EOF;
        }
        if (!*p) return err_longo(os, "invalid option", p, APR_BADCH);   /* "-" sozinho */
    } else p = os->place;

    /* opção curta, possivelmente agrupada ("-ab") */
    int c = (unsigned char)*p++;
    const apr_getopt_option_t *o = NULL;
    for (int i = 0; opts[i].optch; i++)
        if (opts[i].optch == c) { o = &opts[i]; break; }
    if (!o) { os->place = *p ? p : ""; return err_char_longo(os, "invalid option character", c, APR_BADCH); }
    *optch = c;
    if (o->has_arg) {
        if (*p) *optarg = p;
        else if (os->ind >= os->argc) { os->place = ""; return err_char_longo(os, "missing argument", c, APR_BADARG); }
        else *optarg = os->argv[os->ind++];
        os->place = "";
    } else os->place = p;
    if (!*os->place) permuta(os);
    return APR_SUCCESS;
}

/* ================================================================ ambiente */
apr_status_t apr_env_get(char **value, const char *envvar, apr_pool_t *pool) {
    const char *v = getenv(envvar);
    if (!v) return APR_ENOENT;
    *value = apr_pstrdup(pool, v);
    return APR_SUCCESS;
}
apr_status_t apr_env_set(const char *envvar, const char *value, apr_pool_t *pool) {
    (void)pool;
    return setenv(envvar, value, 1) ? errno : APR_SUCCESS;
}
apr_status_t apr_env_delete(const char *envvar, apr_pool_t *pool) {
    (void)pool;
    return unsetenv(envvar) ? errno : APR_SUCCESS;
}

/* ================================================================ apr_filepath */
apr_status_t apr_filepath_root(const char **rootpath, const char **inpath, apr_int32_t flags, apr_pool_t *p) {
    (void)flags;
    if (**inpath != '/') return APR_ERELATIVE;
    *rootpath = apr_pstrdup(p, "/");
    while (**inpath == '/') ++*inpath;
    return APR_SUCCESS;
}

apr_status_t apr_filepath_get(char **path, apr_int32_t flags, apr_pool_t *p) {
    (void)flags;
    char buf[1024];
    if (!getcwd(buf, sizeof buf)) return errno == ERANGE ? APR_ENAMETOOLONG : errno;
    *path = apr_pstrdup(p, buf);
    return APR_SUCCESS;
}
apr_status_t apr_filepath_set(const char *path, apr_pool_t *p) {
    (void)p;
    return chdir(path) ? errno : APR_SUCCESS;
}

const char *apr_filepath_name_get(const char *pathname) {
    const char *s = strrchr(pathname, '/');
    return s ? s + 1 : pathname;
}

/*
 * Junta addpath ao rootpath: '.' e barras repetidas somem, '..' tira o último componente (ou fica como "../"
 * num caminho relativo; num absoluto, não passa da raiz). A barra final de addpath é mantida, e uma raiz não vazia
 * termina sempre em '/'.
 */
apr_status_t apr_filepath_merge(char **newpath, const char *rootpath, const char *addpath, apr_int32_t flags,
                                apr_pool_t *p) {
    char cwd[1024];
    if (!addpath) addpath = "";
    /* sem raiz, a raiz é o diretório atual (também para o NOTABOVEROOT de um caminho absoluto) */
    if (!rootpath && !(flags & APR_FILEPATH_NOTABSOLUTE)) {
        if (!getcwd(cwd, sizeof cwd)) return errno;
        rootpath = cwd;
    }
    if (*addpath == '/') {
        /* o SECUREROOTTEST não aceita caminho absoluto nenhum, nem dentro da raiz (vem antes do NOTABSOLUTE) */
        if (flags & APR_FILEPATH_SECUREROOTTEST) return APR_EABOVEROOT;
        if (flags & APR_FILEPATH_NOTABSOLUTE) return APR_EABSOLUTE;
        if ((flags & APR_FILEPATH_NOTABOVEROOT) && rootpath) {
            size_t lr = strlen(rootpath);
            if (strncmp(addpath, rootpath, lr) || (addpath[lr] && addpath[lr] != '/' && rootpath[lr - 1] != '/'))
                return APR_EABOVEROOT;
        }
    }
    if (!rootpath) rootpath = "";
    if (*rootpath == '/' && (flags & APR_FILEPATH_NOTABSOLUTE) && *addpath != '/') return APR_EABSOLUTE;
    int absoluto = *addpath == '/' || *rootpath == '/';
    if (!absoluto && (flags & APR_FILEPATH_NOTRELATIVE)) return APR_ERELATIVE;

    size_t cap = strlen(rootpath) + strlen(addpath) + 4;
    char *r = apr_palloc(p, cap);
    size_t n = 0;
    size_t base;                         /* tamanho da raiz no resultado: o NOTABOVEROOT compara com ele */
    int acima = 0;
    if (*addpath == '/') {
        r[n++] = '/';
        while (*addpath == '/') addpath++;
        base = 1;
    } else {
        /* a raiz entra normalizada pelo mesmo processo, sem contar como "acima" */
        size_t lr = strlen(rootpath);
        memcpy(r, rootpath, lr);
        n = lr;
        if (n && r[n - 1] != '/') r[n++] = '/';
        base = n;
    }
    const char *s = addpath;
    while (*s) {
        const char *fim = s;
        while (*fim && *fim != '/') fim++;
        size_t ln = (size_t)(fim - s);
        if (ln == 0 || (ln == 1 && s[0] == '.')) {
            /* nada */
        } else if (ln == 2 && s[0] == '.' && s[1] == '.') {
            /* acha o começo do último componente (r termina em '/' ou está vazio) */
            size_t k = n;
            if (k && r[k - 1] == '/') k--;
            size_t ini = k;
            while (ini && r[ini - 1] != '/') ini--;
            int ultimo_pp = k - ini == 2 && r[ini] == '.' && r[ini + 1] == '.';
            if (n == 1 && r[0] == '/') {
                acima = 1;               /* já na raiz do sistema: fica */
            } else if (k == ini || ultimo_pp) {
                /* relativo sem nada para tirar: sobe com "../" */
                acima = 1;
                memcpy(r + n, "../", 3);
                n += 3;
            } else {
                n = ini;
                if (n < base) acima = 1;
            }
        } else {
            memcpy(r + n, s, ln);
            n += ln;
            if (*fim == '/') r[n++] = '/';
        }
        s = *fim ? fim + 1 : fim;
    }
    r[n] = 0;
    if ((flags & APR_FILEPATH_SECUREROOTTEST) && acima) return APR_EABOVEROOT;
    if ((flags & APR_FILEPATH_NOTABOVEROOT) && (n < base || strncmp(r, rootpath, base > strlen(rootpath) ? strlen(rootpath) : base)))
        return APR_EABOVEROOT;
    if ((flags & APR_FILEPATH_NOTABSOLUTE) && r[0] == '/') return APR_EABSOLUTE;
    if ((flags & APR_FILEPATH_NOTRELATIVE) && r[0] != '/') return APR_ERELATIVE;
    *newpath = r;
    return APR_SUCCESS;
}

apr_status_t apr_filepath_list_split(apr_array_header_t **pathelts, const char *liststr, apr_pool_t *p) {
    *pathelts = apr_cstr_split(liststr, ":", 0, p);
    return APR_SUCCESS;
}
apr_status_t apr_filepath_list_merge(char **liststr, apr_array_header_t *pathelts, apr_pool_t *p) {
    if (pathelts->elt_size != (int)sizeof(char *)) return APR_EINVAL;
    const char **e = (const char **)pathelts->elts;
    apr_size_t tot = 0;
    for (int i = 0; i < pathelts->nelts; i++) {
        if (strchr(e[i], ':')) return APR_EPATHWILD;   /* o separador dentro de um elemento */
        tot += strlen(e[i]) + 1;
    }
    if (!pathelts->nelts) { *liststr = NULL; return APR_SUCCESS; }
    char *r = apr_palloc(p, tot), *d = r;
    for (int i = 0; i < pathelts->nelts; i++) {
        size_t n = strlen(e[i]);
        if (i) *d++ = ':';
        memcpy(d, e[i], n);
        d += n;
    }
    *d = 0;
    *liststr = r;
    return APR_SUCCESS;
}

/* os nomes de arquivo no macOS são UTF-8 */
apr_status_t apr_filepath_encoding(int *style, apr_pool_t *p) {
    (void)p;
    *style = APR_FILEPATH_ENCODING_UTF8;
    return APR_SUCCESS;
}

apr_status_t apr_temp_dir_get(const char **temp_dir, apr_pool_t *p) {
    static const char *const vars[] = {"TMPDIR", "TMP", "TEMP"};
    static const char *const fixos[] = {"/tmp", "/usr/tmp", "/var/tmp"};
    for (int i = 0; i < 3; i++) {
        const char *v = getenv(vars[i]);
        if (v && *v && access(v, W_OK) == 0) { *temp_dir = apr_pstrdup(p, v); return APR_SUCCESS; }
    }
    for (int i = 0; i < 3; i++)
        if (access(fixos[i], W_OK) == 0) { *temp_dir = apr_pstrdup(p, fixos[i]); return APR_SUCCESS; }
    char cwd[1024];
    if (getcwd(cwd, sizeof cwd) && access(cwd, W_OK) == 0) { *temp_dir = apr_pstrdup(p, cwd); return APR_SUCCESS; }
    return APR_EGENERAL;
}

/* ================================================================ codificações */
const char *apr_os_default_encoding(apr_pool_t *pool) {
    (void)pool;
    return "ISO-8859-1";
}
const char *apr_os_locale_encoding(apr_pool_t *pool) {
    const char *c = nl_langinfo(0);      /* CODESET */
    if (c && *c) return apr_pstrdup(pool, c);
    return apr_os_default_encoding(pool);
}

/* ================================================================ usuários e grupos */
apr_status_t apr_uid_current(apr_uid_t *userid, apr_gid_t *groupid, apr_pool_t *p) {
    (void)p;
    *userid = getuid();
    *groupid = getgid();
    return APR_SUCCESS;
}
static apr_status_t sem_entrada(void) { return errno ? errno : APR_ENOENT; }
apr_status_t apr_uid_name_get(char **username, apr_uid_t userid, apr_pool_t *p) {
    errno = 0;
    struct passwd *pw = getpwuid(userid);
    if (!pw) return sem_entrada();
    *username = apr_pstrdup(p, pw->pw_name);
    return APR_SUCCESS;
}
apr_status_t apr_uid_get(apr_uid_t *userid, apr_gid_t *groupid, const char *username, apr_pool_t *p) {
    (void)p;
    errno = 0;
    struct passwd *pw = getpwnam(username);
    if (!pw) return sem_entrada();
    *userid = pw->pw_uid;
    *groupid = pw->pw_gid;
    return APR_SUCCESS;
}
apr_status_t apr_uid_homepath_get(char **dirname, const char *username, apr_pool_t *p) {
    errno = 0;
    struct passwd *pw = getpwnam(username);
    if (!pw) return sem_entrada();
    *dirname = apr_pstrdup(p, pw->pw_dir);
    return APR_SUCCESS;
}
apr_status_t apr_gid_name_get(char **groupname, apr_gid_t groupid, apr_pool_t *p) {
    errno = 0;
    struct group *g = getgrgid(groupid);
    if (!g) return sem_entrada();
    *groupname = apr_pstrdup(p, g->gr_name);
    return APR_SUCCESS;
}
apr_status_t apr_gid_get(apr_gid_t *groupid, const char *groupname, apr_pool_t *p) {
    (void)p;
    errno = 0;
    struct group *g = getgrnam(groupname);
    if (!g) return sem_entrada();
    *groupid = g->gr_gid;
    return APR_SUCCESS;
}

/* lê sem eco do terminal; uma senha que encheu o buffer pode ter sido cortada */
apr_status_t apr_password_get(const char *prompt, char *pwbuf, apr_size_t *bufsize) {
    if (!readpassphrase(prompt, pwbuf, *bufsize, RPP_ECHO_OFF)) return errno ? errno : APR_EINVAL;
    if (*bufsize && strlen(pwbuf) >= *bufsize - 1) return APR_ENAMETOOLONG;
    *bufsize = strlen(pwbuf);
    return APR_SUCCESS;
}

/* ================================================================ DSO */
struct apr_dso_handle_t {
    apr_pool_t *pool;
    void *handle;
    const char *errormsg;
};

static apr_status_t dso_limpa(void *d) {
    apr_dso_handle_t *h = d;
    if (!h->handle) return APR_SUCCESS;
    if (dlclose(h->handle)) { h->errormsg = dlerror(); return APR_EINIT; }
    h->handle = NULL;
    return APR_SUCCESS;
}

apr_status_t apr_dso_load(apr_dso_handle_t **res_handle, const char *path, apr_pool_t *ctx) {
    apr_dso_handle_t *h = apr_pcalloc(ctx, sizeof *h);
    *res_handle = h;
    h->pool = ctx;
    h->handle = dlopen(path, RTLD_NOW | RTLD_GLOBAL);
    if (!h->handle) {
        const char *e = dlerror();
        h->errormsg = e ? apr_pstrdup(ctx, e) : "DSO load failed";
        return APR_EDSOOPEN;
    }
    apr_pool_cleanup_register(ctx, h, dso_limpa, apr_pool_cleanup_null);
    return APR_SUCCESS;
}
apr_status_t apr_dso_unload(apr_dso_handle_t *handle) { return apr_pool_cleanup_run(handle->pool, handle, dso_limpa); }

apr_status_t apr_dso_sym(apr_dso_handle_sym_t *ressym, apr_dso_handle_t *handle, const char *symname) {
    void *s = dlsym(handle->handle, symname);
    if (!s) {
        const char *e = dlerror();
        handle->errormsg = e ? apr_pstrdup(handle->pool, e) : "Could not find the requested symbol.";
        return APR_ESYMNOTFOUND;
    }
    *ressym = s;
    return APR_SUCCESS;
}
const char *apr_dso_error(apr_dso_handle_t *dso, char *buf, apr_size_t bufsize) {
    if (dso->errormsg) { apr_cpystrn(buf, dso->errormsg, bufsize); return dso->errormsg; }
    return "No Error";
}

apr_status_t apr_os_dso_handle_put(apr_dso_handle_t **aprdso, apr_os_dso_handle_t osdso, apr_pool_t *pool) {
    apr_dso_handle_t *h = apr_pcalloc(pool, sizeof *h);
    h->pool = pool;
    h->handle = (void *)osdso;
    *aprdso = h;
    return APR_SUCCESS;
}
apr_status_t apr_os_dso_handle_get(apr_os_dso_handle_t *osdso, apr_dso_handle_t *aprdso) {
    *osdso = (apr_os_dso_handle_t)aprdso->handle;
    return APR_SUCCESS;
}

/* ================================================================ sinais */
#define N_SINAIS 32
static const char *const g_siglist[N_SINAIS] = {
    "Signal 0", "Hangup", "Interrupt", "Quit", "Illegal instruction", "Trace/BPT trap", "Abort trap", "EMT trap",
    "Floating point exception", "Killed", "Bus error", "Segmentation fault", "Bad system call", "Broken pipe",
    "Alarm clock", "Terminated", "Urgent I/O condition", "Suspended (signal)", "Suspended", "Continued",
    "Child exited", "Stopped (tty input)", "Stopped (tty output)", "I/O possible", "Cputime limit exceeded",
    "Filesize limit exceeded", "Virtual timer expired", "Profiling timer expired", "Window size changes",
    "Information request", "User defined signal 1", "User defined signal 2"};
static const char *g_desc[N_SINAIS];

apr_sigfunc_t *apr_signal(int signo, apr_sigfunc_t *func) {
    struct sigaction novo, velho;
    memset(&novo, 0, sizeof novo);
    novo.__sigaction_u.__sa_handler = func;
    sigemptyset(&novo.sa_mask);
    /* o SIGALRM interrompe as chamadas (é o que os temporizadores esperam); os outros reiniciam */
    novo.sa_flags = signo == SIGALRM ? 0 : SA_RESTART;
    if (sigaction(signo, &novo, &velho) < 0) return SIG_ERR;
    return velho.__sigaction_u.__sa_handler;
}

/* monta a tabela de descrições; um sinal sem nome conhecido fica como "unknown signal (number)" */
void apr_signal_init(apr_pool_t *pglobal) {
    (void)pglobal;
    for (int i = 0; i < N_SINAIS; i++) g_desc[i] = g_siglist[i] ? g_siglist[i] : "unknown signal (number)";
}
const char *apr_signal_description_get(int signum) {
    if (signum < 0 || signum >= N_SINAIS) return "unknown signal (number)";
    return g_desc[signum] ? g_desc[signum] : g_siglist[signum];
}

static apr_status_t muda_mascara(int how, int signum) {
    sigset_t s;
    sigemptyset(&s);
    sigaddset(&s, signum);
    int r = pthread_sigmask(how, &s, NULL);
    return r ? r : APR_SUCCESS;
}
apr_status_t apr_signal_block(int signum) { return muda_mascara(SIG_BLOCK, signum); }
apr_status_t apr_signal_unblock(int signum) { return muda_mascara(SIG_UNBLOCK, signum); }
