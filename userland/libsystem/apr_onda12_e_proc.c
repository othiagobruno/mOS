/*
 * mOS libSystem — libapr-1 (APR 1.x do macOS): atributos de processo (apr_procattr_*), apr_proc_create (posix_spawn;
 * fork + exec quando precisa trocar usuário, grupo ou limites, ou chamar o errfn no filho), apr_proc_fork,
 * apr_proc_wait / wait_all_procs, apr_proc_kill, apr_proc_detach e os "other child" (apr_proc_other_child_*).
 * Código original do mOS escrito a partir de apr_thread_proc.h.
 */
#include "apr_onda12_e.h"

#define MOS_SHELL "/bin/sh"

struct apr_procattr_t {
    apr_pool_t *pool;
    apr_file_t *parent_in, *child_in, *parent_out, *child_out, *parent_err, *child_err;
    char *currdir;
    apr_int32_t cmdtype, detached, errchk, addrspace;
    struct rlimit *limite[4];                             /* CPU, MEM, NPROC, NOFILE */
    apr_child_errfn_t *errfn;
    uid_t uid;
    gid_t gid;
    int tem_uid, tem_gid;
    char *usuario;
    apr_perms_setfn_t *perms_fn;
    void *perms_dado;
    apr_fileperms_t perms;
};

/* APR_NO_FILE: o filho fica sem o descritor */
static apr_file_t sem_arquivo = {.filedes = -1};

apr_status_t apr_procattr_create(apr_procattr_t **new_attr, apr_pool_t *cont) {
    apr_procattr_t *a = apr_pcalloc(cont, sizeof *a);
    a->pool = cont;
    a->cmdtype = APR_PROGRAM;
    *new_attr = a;
    return APR_SUCCESS;
}

static apr_status_t cria_pipe(apr_file_t **leitura, apr_file_t **escrita, apr_int32_t modo, apr_pool_t *p) {
    return apr_file_pipe_create_ex(leitura, escrita, modo, p);
}
apr_status_t apr_procattr_io_set(apr_procattr_t *attr, apr_int32_t in, apr_int32_t out, apr_int32_t err) {
    apr_status_t rv;
    if (in == APR_NO_FILE) attr->child_in = &sem_arquivo;
    else if (in != APR_NO_PIPE) {
        /* no stdin a ponta do filho é a de leitura: troca CHILD/PARENT_BLOCK */
        if (in == APR_CHILD_BLOCK) in = APR_READ_BLOCK;
        else if (in == APR_PARENT_BLOCK) in = APR_WRITE_BLOCK;
        if ((rv = cria_pipe(&attr->child_in, &attr->parent_in, in, attr->pool)) != APR_SUCCESS) return rv;
    }
    if (out == APR_NO_FILE) attr->child_out = &sem_arquivo;
    else if (out != APR_NO_PIPE) {
        if ((rv = cria_pipe(&attr->parent_out, &attr->child_out, out, attr->pool)) != APR_SUCCESS) return rv;
    }
    if (err == APR_NO_FILE) attr->child_err = &sem_arquivo;
    else if (err != APR_NO_PIPE) {
        if ((rv = cria_pipe(&attr->parent_err, &attr->child_err, err, attr->pool)) != APR_SUCCESS) return rv;
    }
    return APR_SUCCESS;
}

static apr_status_t poe_lado(apr_procattr_t *attr, apr_file_t **destino, apr_file_t *f) {
    if (*destino && *destino != &sem_arquivo && (*destino)->filedes != -1) return apr_file_dup2(*destino, f, attr->pool);
    *destino = 0;
    return apr_file_dup(destino, f, attr->pool);
}
static apr_status_t lado_filho(apr_procattr_t *attr, apr_file_t **cf, apr_file_t **pf, apr_file_t *child,
                               apr_file_t *parent, int eh_entrada) {
    apr_status_t rv = APR_SUCCESS;
    if (!*cf && !*pf && !child && !parent)
        rv = eh_entrada ? apr_file_pipe_create(cf, pf, attr->pool) : apr_file_pipe_create(pf, cf, attr->pool);
    if (child && rv == APR_SUCCESS) rv = poe_lado(attr, cf, child);
    if (parent && rv == APR_SUCCESS) rv = poe_lado(attr, pf, parent);
    return rv;
}
apr_status_t apr_procattr_child_in_set(struct apr_procattr_t *attr, apr_file_t *child_in, apr_file_t *parent_in) {
    return lado_filho(attr, &attr->child_in, &attr->parent_in, child_in, parent_in, 1);
}
apr_status_t apr_procattr_child_out_set(struct apr_procattr_t *attr, apr_file_t *child_out, apr_file_t *parent_out) {
    return lado_filho(attr, &attr->child_out, &attr->parent_out, child_out, parent_out, 0);
}
apr_status_t apr_procattr_child_err_set(struct apr_procattr_t *attr, apr_file_t *child_err, apr_file_t *parent_err) {
    return lado_filho(attr, &attr->child_err, &attr->parent_err, child_err, parent_err, 0);
}
apr_status_t apr_procattr_dir_set(apr_procattr_t *attr, const char *dir) {
    attr->currdir = apr_pstrdup(attr->pool, dir);
    return attr->currdir ? APR_SUCCESS : APR_ENOMEM;
}
apr_status_t apr_procattr_cmdtype_set(apr_procattr_t *attr, apr_cmdtype_e cmd) { attr->cmdtype = cmd; return APR_SUCCESS; }
apr_status_t apr_procattr_detach_set(apr_procattr_t *attr, apr_int32_t detach) { attr->detached = detach; return APR_SUCCESS; }
apr_status_t apr_procattr_child_errfn_set(apr_procattr_t *attr, apr_child_errfn_t *errfn) {
    attr->errfn = errfn;
    return APR_SUCCESS;
}
apr_status_t apr_procattr_error_check_set(apr_procattr_t *attr, apr_int32_t chk) { attr->errchk = chk; return APR_SUCCESS; }
apr_status_t apr_procattr_addrspace_set(apr_procattr_t *attr, apr_int32_t addrspace) {
    attr->addrspace = addrspace;                          /* sem efeito no Unix: o filho sempre tem espaço próprio */
    return APR_SUCCESS;
}
apr_status_t apr_procattr_limit_set(apr_procattr_t *attr, apr_int32_t what, struct rlimit *limit) {
    if (what < APR_LIMIT_CPU || what > APR_LIMIT_NOFILE) return APR_ENOTIMPL;
    struct rlimit *l = apr_palloc(attr->pool, sizeof *l);
    *l = *limit;
    attr->limite[what] = l;
    return APR_SUCCESS;
}
apr_status_t apr_procattr_user_set(apr_procattr_t *attr, const char *username, const char *password) {
    (void)password;                                       /* só o Windows usa a senha */
    *__error() = 0;
    struct passwd *pw = getpwnam(username);
    if (!pw) return *__error() ? mos_apr12e_erro() : APR_ENOENT;
    attr->uid = pw->pw_uid;
    attr->tem_uid = 1;
    if (!attr->tem_gid) { attr->gid = pw->pw_gid; attr->tem_gid = 1; }
    attr->usuario = apr_pstrdup(attr->pool, username);
    return APR_SUCCESS;
}
apr_status_t apr_procattr_group_set(apr_procattr_t *attr, const char *groupname) {
    *__error() = 0;
    struct group *gr = getgrnam(groupname);
    if (!gr) return *__error() ? mos_apr12e_erro() : APR_ENOENT;
    attr->gid = gr->gr_gid;
    attr->tem_gid = 1;
    return APR_SUCCESS;
}
apr_status_t apr_procattr_perms_set_register(apr_procattr_t *attr, apr_perms_setfn_t *perms_set_fn, void *data,
                                             apr_fileperms_t perms) {
    attr->perms_fn = perms_set_fn;
    attr->perms_dado = data;
    attr->perms = perms;
    return APR_SUCCESS;
}
apr_status_t apr_procattr_perms_set(void *d, apr_fileperms_t perms, apr_uid_t uid, apr_gid_t gid) {
    /* o procattr não tem objeto no sistema de arquivos */
    (void)d; (void)perms; (void)uid; (void)gid;
    return APR_ENOTIMPL;
}

/* ---------------------------------------------------------------- criação */
static int arq_fd(apr_file_t *f) { return f && f != &sem_arquivo ? f->filedes : -1; }

/* monta argv/env finais conforme o cmdtype; usa_env: 1 = env pedido, 0 = environ */
static apr_status_t monta(apr_procattr_t *attr, const char *progname, const char *const *args, const char *const *env,
                          const char **prog, char *const **argv, char *const **envp, int *busca, apr_pool_t *p) {
    static const char *const vazio[] = {0};
    int shell = attr->cmdtype == APR_SHELLCMD || attr->cmdtype == APR_SHELLCMD_ENV;
    int herda = attr->cmdtype == APR_PROGRAM_ENV || attr->cmdtype == APR_PROGRAM_PATH || attr->cmdtype == APR_SHELLCMD_ENV;
    *busca = attr->cmdtype == APR_PROGRAM_PATH;
    *envp = herda ? environ : (char *const *)(env ? env : vazio);
    if (!shell) {
        *prog = progname;
        *argv = (char *const *)(args ? args : vazio);
        return APR_SUCCESS;
    }
    /* /bin/sh -c "args juntos por espaço" */
    const char **na = apr_palloc(p, sizeof *na * 4);
    na[0] = MOS_SHELL;
    na[1] = "-c";
    int n = 0;
    size_t tam = 0;
    while (args && args[n]) tam += strlen(args[n++]) + 1;
    if (n == 0) na[2] = 0;
    else if (n == 1) na[2] = args[0];
    else {
        char *um = apr_palloc(p, tam), *q = um;
        for (int i = 0; i < n; i++) {
            size_t l = strlen(args[i]);
            memcpy(q, args[i], l);
            q += l;
            *q++ = i + 1 < n ? ' ' : 0;
        }
        na[2] = um;
    }
    na[3] = 0;
    *prog = MOS_SHELL;
    *argv = (char *const *)na;
    return APR_SUCCESS;
}

static void fecha_lados_filho(apr_procattr_t *attr) {
    apr_file_t **l[3] = {&attr->child_in, &attr->child_out, &attr->child_err};
    for (int i = 0; i < 3; i++) {
        if (*l[i] && *l[i] != &sem_arquivo) apr_file_close(*l[i]);
    }
}

static int rl_de(int what) {
    switch (what) {
    case APR_LIMIT_CPU: return RLIMIT_CPU;
    case APR_LIMIT_MEM: return RLIMIT_AS;
    case APR_LIMIT_NPROC: return RLIMIT_NPROC;
    default: return RLIMIT_NOFILE;
    }
}

static apr_status_t por_fork(pid_t *pid, apr_procattr_t *attr, const char *prog, char *const *argv, char *const *envp,
                             int busca, int herda) {
    pid_t f = fork();
    if (f < 0) return mos_apr12e_erro();
    if (f > 0) { *pid = f; return APR_SUCCESS; }
    /* filho */
    const char *desc = 0;
    int fds[3] = {arq_fd(attr->child_in), arq_fd(attr->child_out), arq_fd(attr->child_err)};
    apr_file_t *cs[3] = {attr->child_in, attr->child_out, attr->child_err};
    if (attr->detached) setsid();
    for (int i = 0; i < 3; i++) {
        if (cs[i] == &sem_arquivo) close(i);
        else if (fds[i] >= 0 && fds[i] != i && dup2(fds[i], i) < 0) { desc = "dup2 falhou"; goto falha; }
    }
    signal(SIGCHLD, SIG_DFL);
    if (attr->currdir && chdir(attr->currdir) != 0) { desc = "chdir falhou"; goto falha; }
    for (int w = 0; w < 4; w++)
        if (attr->limite[w] && setrlimit(rl_de(w), attr->limite[w]) != 0) { desc = "setrlimit falhou"; goto falha; }
    if (attr->tem_gid) {
        if (setgid(attr->gid) != 0) { desc = "setgid falhou"; goto falha; }
        if (attr->usuario) initgroups(attr->usuario, (int)attr->gid);
    }
    if (attr->tem_uid && setuid(attr->uid) != 0) { desc = "setuid falhou"; goto falha; }
    if (busca) execvp(prog, argv);
    else if (herda) execv(prog, argv);
    else execve(prog, argv, envp);
    desc = "exec falhou";
falha:
    if (attr->errfn) attr->errfn(attr->pool, *__error(), desc);
    _exit(-1);                                            /* como o APR: o pai vê saída 255 */
    return APR_EGENERAL;
}

apr_status_t apr_proc_create(apr_proc_t *new_proc, const char *progname, const char *const *args,
                             const char *const *env, apr_procattr_t *attr, apr_pool_t *pool) {
    const char *prog;
    char *const *argv, *const *envp;
    int busca;
    new_proc->in = attr->parent_in;
    new_proc->out = attr->parent_out;
    new_proc->err = attr->parent_err;
    apr_status_t rv = monta(attr, progname, args, env, &prog, &argv, &envp, &busca, pool);
    if (rv != APR_SUCCESS) return rv;
    if (attr->errchk) {
        /* confere no pai o que dá para conferir antes de criar o filho */
        if (attr->currdir && access(attr->currdir, X_OK) != 0) return mos_apr12e_erro();
        if ((attr->cmdtype == APR_PROGRAM || attr->cmdtype == APR_PROGRAM_ENV || progname[0] == '/') &&
            access(progname, X_OK) != 0)
            return mos_apr12e_erro();
    }
    if (attr->perms_fn && (attr->tem_uid || attr->tem_gid)) {
        rv = attr->perms_fn(attr->perms_dado, attr->perms, attr->tem_uid ? attr->uid : (uid_t)-1,
                            attr->tem_gid ? attr->gid : (gid_t)-1);
        if (rv != APR_SUCCESS) return rv;
    }
    int herda = envp == environ && !busca;
    pid_t pid = 0;
    int precisa_fork = attr->tem_uid || attr->tem_gid || attr->errfn || attr->limite[0] || attr->limite[1] ||
                       attr->limite[2] || attr->limite[3];
    if (precisa_fork) {
        rv = por_fork(&pid, attr, prog, argv, envp, busca, herda);
    } else {
        posix_spawn_file_actions_t fa;
        posix_spawnattr_t sa;
        int e = posix_spawn_file_actions_init(&fa);
        if (e) return e;
        if ((e = posix_spawnattr_init(&sa))) { posix_spawn_file_actions_destroy(&fa); return e; }
        apr_file_t *cs[3] = {attr->child_in, attr->child_out, attr->child_err};
        for (int i = 0; i < 3 && !e; i++) {
            if (cs[i] == &sem_arquivo) e = posix_spawn_file_actions_addclose(&fa, i);
            else if (cs[i] && cs[i]->filedes >= 0) e = posix_spawn_file_actions_adddup2(&fa, cs[i]->filedes, i);
        }
        if (!e && attr->currdir) e = posix_spawn_file_actions_addchdir_np(&fa, attr->currdir);
        sigset_t def;
        sigemptyset(&def);
        sigaddset(&def, SIGCHLD);
        short fl = POSIX_SPAWN_SETSIGDEF;
        if (attr->detached) fl |= POSIX_SPAWN_SETSID;
        if (!e) e = posix_spawnattr_setflags(&sa, fl);
        if (!e) e = posix_spawnattr_setsigdefault(&sa, &def);
        if (!e) {
            if (busca) e = posix_spawnp(&pid, prog, &fa, &sa, argv, environ);
            else e = posix_spawn(&pid, prog, &fa, &sa, argv, envp);
        }
        posix_spawnattr_destroy(&sa);
        posix_spawn_file_actions_destroy(&fa);
        rv = e;
    }
    if (rv != APR_SUCCESS) return rv;
    new_proc->pid = pid;
    fecha_lados_filho(attr);                              /* as pontas do filho já estão nele */
    return APR_SUCCESS;
}

apr_status_t apr_proc_fork(apr_proc_t *proc, apr_pool_t *cont) {
    (void)cont;
    pid_t p = fork();
    if (p < 0) return mos_apr12e_erro();
    if (p == 0) {
        proc->pid = getpid();
        return APR_INCHILD;
    }
    proc->pid = p;
    return APR_INPARENT;
}

apr_status_t apr_proc_wait(apr_proc_t *proc, int *exitcode, apr_exit_why_e *exitwhy, apr_wait_how_e waithow) {
    int st = 0;
    pid_t r;
    do r = waitpid(proc->pid, &st, waithow == APR_NOWAIT ? WNOHANG : 0);
    while (r < 0 && *__error() == EINTR);
    if (r == 0) return APR_CHILD_NOTDONE;
    if (r < 0) return mos_apr12e_erro();
    proc->pid = r;
    if (WIFEXITED(st)) {
        if (exitwhy) *exitwhy = APR_PROC_EXIT;
        if (exitcode) *exitcode = WEXITSTATUS(st);
    } else if (WIFSIGNALED(st)) {
        if (exitwhy) *exitwhy = (st & WCOREFLAG) ? (apr_exit_why_e)(APR_PROC_SIGNAL | APR_PROC_SIGNAL_CORE) : APR_PROC_SIGNAL;
        if (exitcode) *exitcode = WTERMSIG(st);
    } else {
        return APR_CHILD_NOTDONE;                         /* parado: ainda não acabou */
    }
    return APR_CHILD_DONE;
}
apr_status_t apr_proc_wait_all_procs(apr_proc_t *proc, int *exitcode, apr_exit_why_e *exitwhy, apr_wait_how_e waithow,
                                     apr_pool_t *p) {
    (void)p;
    proc->pid = -1;
    return apr_proc_wait(proc, exitcode, exitwhy, waithow);
}
apr_status_t apr_proc_kill(apr_proc_t *proc, int sig) {
    return kill(proc->pid, sig) == 0 ? APR_SUCCESS : mos_apr12e_erro();
}

apr_status_t apr_proc_detach(int daemonize) {
    if (chdir("/") != 0) return mos_apr12e_erro();
    if (daemonize) {
        pid_t x = fork();
        if (x > 0) _exit(0);
        if (x < 0) return mos_apr12e_erro();
    }
    if (setsid() == -1 && daemonize) return mos_apr12e_erro();
    int nulo = open("/dev/null", O_RDWR, 0);
    if (nulo < 0) return mos_apr12e_erro();
    for (int i = 0; i < 3; i++)
        if (nulo != i && dup2(nulo, i) < 0) { apr_status_t rv = mos_apr12e_erro(); close(nulo); return rv; }
    if (nulo > 2) close(nulo);
    return APR_SUCCESS;
}

/* ---------------------------------------------------------------- other child */
struct apr_other_child_rec_t {
    apr_pool_t *p;
    struct apr_other_child_rec_t *next;
    apr_proc_t *proc;
    void (*maintenance)(int, void *, int);
    void *data;
    apr_file_t *write_fd;
};
static apr_other_child_rec_t *outros;
static pthread_mutex_t outros_trava = PTHREAD_MUTEX_INITIALIZER;

static apr_status_t outro_limpa(void *data) {
    apr_proc_other_child_unregister(data);
    return APR_SUCCESS;
}
void apr_proc_other_child_register(apr_proc_t *proc, void (*maintenance)(int reason, void *, int status), void *data,
                                   apr_file_t *write_fd, apr_pool_t *p) {
    apr_other_child_rec_t *o = apr_palloc(p, sizeof *o);
    o->p = p;
    o->proc = proc;
    o->maintenance = maintenance;
    o->data = data;
    o->write_fd = write_fd;
    pthread_mutex_lock(&outros_trava);
    o->next = outros;
    outros = o;
    pthread_mutex_unlock(&outros_trava);
    apr_pool_cleanup_register(p, data, outro_limpa, apr_pool_cleanup_null);
}
void apr_proc_other_child_unregister(void *data) {
    pthread_mutex_lock(&outros_trava);
    apr_other_child_rec_t **pp = &outros, *o;
    while ((o = *pp) && o->data != data) pp = &o->next;
    if (o) *pp = o->next;
    pthread_mutex_unlock(&outros_trava);
    if (o) apr_pool_cleanup_kill(o->p, o->data, outro_limpa);
}
apr_status_t apr_proc_other_child_alert(apr_proc_t *proc, int reason, int status) {
    pthread_mutex_lock(&outros_trava);
    apr_other_child_rec_t *o = outros;
    while (o && !(o->proc && o->proc->pid == proc->pid)) o = o->next;
    pthread_mutex_unlock(&outros_trava);
    if (!o) return APR_EPROC_UNKNOWN;
    o->maintenance(reason, o->data, status);
    return APR_SUCCESS;
}
void apr_proc_other_child_refresh(apr_other_child_rec_t *ocr, int reason) {
    if (!ocr->proc) return;
    int st = 0;
    pid_t r = waitpid(ocr->proc->pid, &st, WNOHANG);
    if (r == ocr->proc->pid) {
        ocr->proc = 0;
        ocr->maintenance(APR_OC_REASON_DEATH, ocr->data, st);
    } else if (r == 0) {
        ocr->maintenance(reason, ocr->data, -1);
    } else if (r < 0) {
        ocr->proc = 0;
        ocr->maintenance(APR_OC_REASON_LOST, ocr->data, -1);
    }
}
void apr_proc_other_child_refresh_all(int reason) {
    pthread_mutex_lock(&outros_trava);
    apr_other_child_rec_t *o = outros;
    pthread_mutex_unlock(&outros_trava);
    while (o) {
        apr_other_child_rec_t *prox = o->next;           /* o callback pode desregistrar o atual */
        apr_proc_other_child_refresh(o, reason);
        o = prox;
    }
}
