/*
 * mOS libSystem — Tcl.framework (Tcl 8.5), drivers de canal (onda 12): arquivos ("file"), sockets TCP ("tcp"),
 * pipelines de comandos ("pipe") com as redireções do Tcl, os canais padrão e o controle dos processos filhos
 * (Tcl_WaitPid, Tcl_DetachPids, Tcl_ReapDetachedProcs). Código original do mOS (MIT).
 */
#include "tcl_onda12_es_int.h"

extern char **environ;
void *fdopen(int fd, const char *modo);          /* stdio do libSystem: devolve FILE* */

void mos_tcl12e_erro_posix(Tcl_Interp *interp, const char *fmt, const char *arg) {
    if (!interp) return;
    int e = MOS_E;
    char b[1024];
    snprintf(b, sizeof b, fmt, arg ? arg : "");
    Tcl_ResetResult(interp);
    MOS_E = e;
    Tcl_SetErrorCode(interp, "POSIX", Tcl_ErrnoId(), Tcl_ErrnoMsg(e), (char *)0);
    Tcl_AppendResult(interp, b, ": ", Tcl_ErrnoMsg(e), (char *)0);
    MOS_E = e;
}

const char *mos_tcl12e_tmpdir(void) {
    const char *t = getenv("TMPDIR");
    return t && *t ? t : "/tmp";
}

static void sem_herdar(int fd) { if (fd >= 0) fcntl(fd, F_SETFD, FD_CLOEXEC); }
static int modo_fd(int fd, int modo) {
    int fl = fcntl(fd, F_GETFL);
    if (fl < 0) return MOS_E;
    fl = modo == TCL_MODE_NONBLOCKING ? (fl | O_NONBLOCK) : (fl & ~O_NONBLOCK);
    return fcntl(fd, F_SETFL, fl) < 0 ? MOS_E : 0;
}

/* ================================================================ arquivos */
typedef struct { int fd; int mask; Tcl_Channel canal; } Arq;

static int arq_le(ClientData cd, char *buf, int n, int *err) {
    Arq *a = cd;
    for (;;) {
        ssize_t r = read(a->fd, buf, (size_t)n);
        if (r >= 0) return (int)r;
        if (MOS_E == EINTR) continue;
        *err = MOS_E;
        return -1;
    }
}
static int arq_escreve(ClientData cd, const char *buf, int n, int *err) {
    Arq *a = cd;
    for (;;) {
        ssize_t r = write(a->fd, buf, (size_t)n);
        if (r >= 0) return (int)r;
        if (MOS_E == EINTR) continue;
        *err = MOS_E;
        return -1;
    }
}
static Tcl_WideInt arq_busca_w(ClientData cd, Tcl_WideInt off, int modo, int *err) {
    Arq *a = cd;
    off_t r = lseek(a->fd, (off_t)off, modo);
    if (r < 0) { *err = MOS_E; return -1; }
    return (Tcl_WideInt)r;
}
static int arq_busca(ClientData cd, long off, int modo, int *err) {
    Tcl_WideInt r = arq_busca_w(cd, off, modo, err);
    if (r > 0x7fffffffL) { *err = EOVERFLOW; return -1; }
    return (int)r;
}
static int arq_fecha(ClientData cd, Tcl_Interp *interp) {
    (void)interp;
    Arq *a = cd;
    Tcl_DeleteFileHandler(a->fd);
    int e = close(a->fd) < 0 ? MOS_E : 0;
    free(a);
    return e;
}
static void arq_avisa(ClientData cd, int mask) { Tcl_NotifyChannel(((Arq *)cd)->canal, mask); }
static void arq_vigia(ClientData cd, int mask) {
    Arq *a = cd;
    if (mask) Tcl_CreateFileHandler(a->fd, mask, arq_avisa, a);
    else Tcl_DeleteFileHandler(a->fd);
}
static int arq_handle(ClientData cd, int dir, ClientData *h) {
    Arq *a = cd;
    if (!(a->mask & dir)) return TCL_ERROR;
    *h = (ClientData)(intptr_t)a->fd;
    return TCL_OK;
}
static int arq_bloqueio(ClientData cd, int modo) { return modo_fd(((Arq *)cd)->fd, modo); }
static int arq_trunca(ClientData cd, Tcl_WideInt len) { return ftruncate(((Arq *)cd)->fd, (off_t)len) < 0 ? MOS_E : 0; }

static Tcl_ChannelType g_tipo_arq = {
    "file", TCL_CHANNEL_VERSION_5, arq_fecha, arq_le, arq_escreve, arq_busca, 0, 0, arq_vigia, arq_handle,
    0, arq_bloqueio, 0, 0, arq_busca_w, 0, arq_trunca,
};

static Tcl_Channel cria_arq(int fd, int mask, const char *nome) {
    Arq *a = calloc(1, sizeof *a);
    if (!a) return 0;
    a->fd = fd; a->mask = mask;
    char b[32];
    if (!nome) { snprintf(b, sizeof b, "file%d", fd); nome = b; }
    a->canal = Tcl_CreateChannel(&g_tipo_arq, nome, a, mask);
    return a->canal;
}

/* modo de abertura do open: "r", "w+", "a"... ou a lista RDONLY CREAT... */
static int modo_abertura(Tcl_Interp *interp, const char *m, int *busca, int *bin) {
    *busca = 0; *bin = 0;
    if (m[0] >= 'a' && m[0] <= 'z') {
        int modo;
        switch (m[0]) {
        case 'r': modo = O_RDONLY; break;
        case 'w': modo = O_WRONLY | O_CREAT | O_TRUNC; break;
        case 'a': modo = O_WRONLY | O_CREAT | O_APPEND; *busca = 1; break;
        default: goto ruim;
        }
        int i = 1;
        while (i < 3 && m[i]) {
            if (m[i] == m[i - 1]) goto ruim;
            switch (m[i++]) {
            case '+': modo &= ~(O_RDONLY | O_WRONLY); modo |= O_RDWR; break;
            case 'b': *bin = 1; break;
            default: goto ruim;
            }
        }
        if (m[i]) goto ruim;
        return modo;
    ruim:
        *busca = *bin = 0;
        if (interp) Tcl_AppendResult(interp, "illegal access mode \"", m, "\"", (char *)0);
        return -1;
    }
    int n; const char **v;
    if (Tcl_SplitList(interp, m, &n, &v) != TCL_OK) {
        if (interp) Tcl_AddErrorInfo(interp, "\n    while processing open access modes \"");
        if (interp) { Tcl_AddErrorInfo(interp, m); Tcl_AddErrorInfo(interp, "\""); }
        return -1;
    }
    int modo = 0, rw = 0;
    for (int i = 0; i < n; i++) {
        const char *f = v[i];
        if (!strcmp(f, "RDONLY")) { modo = (modo & ~(O_WRONLY | O_RDWR)) | O_RDONLY; rw = 1; }
        else if (!strcmp(f, "WRONLY")) { modo = (modo & ~(O_RDONLY | O_RDWR)) | O_WRONLY; rw = 1; }
        else if (!strcmp(f, "RDWR")) { modo = (modo & ~(O_RDONLY | O_WRONLY)) | O_RDWR; rw = 1; }
        else if (!strcmp(f, "APPEND")) { modo |= O_APPEND; *busca = 1; }
        else if (!strcmp(f, "CREAT")) modo |= O_CREAT;
        else if (!strcmp(f, "EXCL")) modo |= O_EXCL;
        else if (!strcmp(f, "NOCTTY")) modo |= O_NOCTTY;
        else if (!strcmp(f, "NONBLOCK")) modo |= O_NONBLOCK;
        else if (!strcmp(f, "TRUNC")) modo |= O_TRUNC;
        else if (!strcmp(f, "BINARY")) *bin = 1;
        else {
            if (interp) Tcl_AppendResult(interp, "invalid access mode \"", f, "\": must be RDONLY, WRONLY, RDWR, APPEND, BINARY, CREAT, EXCL, NOCTTY, NONBLOCK, or TRUNC", (char *)0);
            Tcl_Free((char *)v);
            *busca = *bin = 0;
            return -1;
        }
    }
    Tcl_Free((char *)v);
    if (!rw) {
        if (interp) Tcl_AppendResult(interp, "access mode must include either RDONLY, WRONLY, or RDWR", (char *)0);
        *busca = *bin = 0;
        return -1;
    }
    return modo;
}

Tcl_Channel Tcl_OpenFileChannel(Tcl_Interp *interp, const char *nome, const char *modo, int perm) {
    int busca, bin;
    int fl = modo_abertura(interp, modo, &busca, &bin);
    if (fl < 0) return 0;
    Tcl_DString ds;
    const char *nat = Tcl_TranslateFileName(interp, nome, &ds);
    if (!nat) return 0;
    int fd = open(nat, fl, perm);
    Tcl_DStringFree(&ds);
    if (fd < 0) { mos_tcl12e_erro_posix(interp, "couldn't open \"%s\"", nome); return 0; }
    sem_herdar(fd);
    int acc = fl & (O_RDONLY | O_WRONLY | O_RDWR);
    int mask = acc == O_RDWR ? (TCL_READABLE | TCL_WRITABLE) : acc == O_WRONLY ? TCL_WRITABLE : TCL_READABLE;
    if (busca && lseek(fd, 0, SEEK_END) < 0) {
        mos_tcl12e_erro_posix(interp, "could not seek to end of file while opening \"%s\"", nome);
        close(fd);
        return 0;
    }
    Tcl_Channel c = cria_arq(fd, mask, 0);
    if (c && bin) Tcl_SetChannelOption(0, c, "-translation", "binary");
    return c;
}

/* ================================================================ TCP */
typedef struct Sock {
    int fd, mask;
    int servidor, conectando, querBloq, erroAsync;
    Tcl_TcpAcceptProc *aceita;
    ClientData acd;
    Tcl_Channel canal;
} Sock;

static int sock_espera(Sock *s, int bloqueia) {
    if (!s->conectando) return 0;
    struct pollfd p = { s->fd, POLLOUT, 0 };
    int r;
    do r = poll(&p, 1, bloqueia ? -1 : 0); while (r < 0 && MOS_E == EINTR);
    if (r <= 0) return EAGAIN;
    int e = 0; socklen_t l = sizeof e;
    getsockopt(s->fd, SOL_SOCKET, SO_ERROR, &e, &l);
    s->conectando = 0;
    if (e) s->erroAsync = e;
    modo_fd(s->fd, s->querBloq ? TCL_MODE_BLOCKING : TCL_MODE_NONBLOCKING);
    return e;
}
static int sock_le(ClientData cd, char *buf, int n, int *err) {
    Sock *s = cd;
    int e = sock_espera(s, s->querBloq);
    if (e) { *err = e; return -1; }
    for (;;) {
        ssize_t r = recv(s->fd, buf, (size_t)n, 0);
        if (r >= 0) return (int)r;
        if (MOS_E == EINTR) continue;
        if (MOS_E == ECONNRESET) return 0;           /* o Tcl trata o reset como fim */
        *err = MOS_E;
        return -1;
    }
}
static int sock_escreve(ClientData cd, const char *buf, int n, int *err) {
    Sock *s = cd;
    int e = sock_espera(s, s->querBloq);
    if (e) { *err = e; return -1; }
    for (;;) {
        ssize_t r = send(s->fd, buf, (size_t)n, 0);
        if (r >= 0) return (int)r;
        if (MOS_E == EINTR) continue;
        *err = MOS_E;
        return -1;
    }
}
static int sock_fecha(ClientData cd, Tcl_Interp *interp) {
    (void)interp;
    Sock *s = cd;
    Tcl_DeleteFileHandler(s->fd);
    int e = close(s->fd) < 0 ? MOS_E : 0;
    free(s);
    return e;
}
static void sock_avisa(ClientData cd, int mask) {
    Sock *s = cd;
    if (s->conectando && (mask & TCL_WRITABLE)) sock_espera(s, 0);
    Tcl_NotifyChannel(s->canal, mask);
}
static void sock_vigia(ClientData cd, int mask) {
    Sock *s = cd;
    if (s->servidor) return;                          /* o servidor só vigia o accept */
    if (mask) Tcl_CreateFileHandler(s->fd, mask, sock_avisa, s);
    else Tcl_DeleteFileHandler(s->fd);
}
static int sock_handle(ClientData cd, int dir, ClientData *h) { (void)dir; *h = (ClientData)(intptr_t)((Sock *)cd)->fd; return TCL_OK; }
static int sock_bloqueio(ClientData cd, int modo) {
    Sock *s = cd;
    s->querBloq = modo == TCL_MODE_BLOCKING;
    if (s->conectando) return 0;                      /* aplicado quando a conexão terminar */
    return modo_fd(s->fd, modo);
}

static void endereco(const struct sockaddr *sa, socklen_t l, Tcl_DString *ds, int comNome) {
    char h[256], nome[1025], p[32];
    if (getnameinfo(sa, l, h, sizeof h, p, sizeof p, NI_NUMERICHOST | NI_NUMERICSERV)) { snprintf(h, sizeof h, "%s", "?"); snprintf(p, sizeof p, "%s", "0"); }
    mos_tcl12e_ds_elem(ds, h);
    if (comNome) {
        if (getnameinfo(sa, l, nome, sizeof nome, 0, 0, NI_NAMEREQD)) snprintf(nome, sizeof nome, "%s", h);
        mos_tcl12e_ds_elem(ds, nome);
    }
    mos_tcl12e_ds_elem(ds, p);
}

static int sock_getopt(ClientData cd, Tcl_Interp *interp, const char *opt, Tcl_DString *ds) {
    Sock *s = cd;
    int len = opt ? (int)strlen(opt) : 0;
    if (len > 1 && opt[1] == 'e' && !strncmp(opt, "-error", (size_t)len)) {
        int e = s->erroAsync;
        s->erroAsync = 0;
        if (!e && !s->conectando) { socklen_t l = sizeof e; getsockopt(s->fd, SOL_SOCKET, SO_ERROR, &e, &l); }
        if (e) Tcl_DStringAppend(ds, Tcl_ErrnoMsg(e), -1);
        return TCL_OK;
    }
    struct sockaddr_storage a;
    socklen_t l;
    if (len == 0 || (len > 1 && opt[1] == 'p' && !strncmp(opt, "-peername", (size_t)len))) {
        l = sizeof a;
        if (getpeername(s->fd, (struct sockaddr *)&a, &l) == 0) {
            if (!len) { mos_tcl12e_ds_elem(ds, "-peername"); Tcl_DStringStartSublist(ds); }
            endereco((struct sockaddr *)&a, l, ds, 1);
            if (!len) Tcl_DStringEndSublist(ds);
            else return TCL_OK;
        } else if (len) {
            if (interp) { Tcl_ResetResult(interp); Tcl_AppendResult(interp, "can't get peername: ", Tcl_PosixError(interp), (char *)0); }
            return TCL_ERROR;
        }
    }
    if (len == 0 || (len > 1 && opt[1] == 's' && !strncmp(opt, "-sockname", (size_t)len))) {
        l = sizeof a;
        if (getsockname(s->fd, (struct sockaddr *)&a, &l) == 0) {
            if (!len) { mos_tcl12e_ds_elem(ds, "-sockname"); Tcl_DStringStartSublist(ds); }
            endereco((struct sockaddr *)&a, l, ds, 1);
            if (!len) Tcl_DStringEndSublist(ds);
            else return TCL_OK;
        } else {
            if (interp) { Tcl_ResetResult(interp); Tcl_AppendResult(interp, "can't get sockname: ", Tcl_PosixError(interp), (char *)0); }
            return TCL_ERROR;
        }
    }
    if (len > 0) return Tcl_BadChannelOption(interp, opt, "peername sockname");
    return TCL_OK;
}

static Tcl_ChannelType g_tipo_tcp = {
    "tcp", TCL_CHANNEL_VERSION_5, sock_fecha, sock_le, sock_escreve, 0, 0, sock_getopt, sock_vigia, sock_handle,
    0, sock_bloqueio, 0, 0, 0, 0, 0,
};

static Tcl_Channel cria_sock(int fd, int mask, int conectando, int servidor) {
    Sock *s = calloc(1, sizeof *s);
    if (!s) return 0;
    s->fd = fd; s->mask = mask; s->conectando = conectando; s->servidor = servidor; s->querBloq = 1;
    int um = 1;
    setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &um, sizeof um);
    char b[32];
    snprintf(b, sizeof b, "sock%d", fd);
    s->canal = Tcl_CreateChannel(&g_tipo_tcp, b, s, mask);
    if (!servidor) Tcl_SetChannelOption(0, s->canal, "-translation", "auto crlf");
    return s->canal;
}

static void erro_sock(Tcl_Interp *interp) {
    if (!interp) return;
    int e = MOS_E;
    Tcl_ResetResult(interp);
    Tcl_SetErrorCode(interp, "POSIX", Tcl_ErrnoId(), Tcl_ErrnoMsg(e), (char *)0);
    Tcl_AppendResult(interp, "couldn't open socket: ", Tcl_ErrnoMsg(e), (char *)0);
    MOS_E = e;
}

static struct addrinfo *resolve(const char *host, int porta, int passivo) {
    struct addrinfo hints, *res = 0;
    memset(&hints, 0, sizeof hints);
    hints.ai_family = host ? AF_UNSPEC : AF_INET;
    hints.ai_socktype = SOCK_STREAM;
    hints.ai_flags = passivo ? AI_PASSIVE : 0;
    char p[16];
    snprintf(p, sizeof p, "%d", porta);
    if (getaddrinfo(host, p, &hints, &res) != 0) { MOS_E = EHOSTUNREACH; return 0; }
    return res;
}

Tcl_Channel Tcl_OpenTcpClient(Tcl_Interp *interp, int porta, const char *host, const char *meu, int minhaPorta, int async) {
    struct addrinfo *res = resolve(host ? host : "127.0.0.1", porta, 0);
    if (!res) { erro_sock(interp); return 0; }
    struct addrinfo *local = 0;
    if (meu || minhaPorta) {
        local = resolve(meu, minhaPorta, 1);
        if (!local) { freeaddrinfo(res); erro_sock(interp); return 0; }
    }
    int fd = -1, err = ECONNREFUSED, conectando = 0;
    for (struct addrinfo *a = res; a; a = a->ai_next) {
        fd = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
        if (fd < 0) { err = MOS_E; continue; }
        sem_herdar(fd);
        if (local) {
            int um = 1;
            setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &um, sizeof um);
            if (bind(fd, local->ai_addr, local->ai_addrlen) < 0) { err = MOS_E; close(fd); fd = -1; continue; }
        }
        if (async) modo_fd(fd, TCL_MODE_NONBLOCKING);
        int r;
        do r = connect(fd, a->ai_addr, a->ai_addrlen); while (r < 0 && MOS_E == EINTR);
        if (r == 0) break;
        if (async && MOS_E == EINPROGRESS) { conectando = 1; break; }
        err = MOS_E;
        close(fd); fd = -1;
    }
    freeaddrinfo(res);
    if (local) freeaddrinfo(local);
    if (fd < 0) { MOS_E = err; erro_sock(interp); return 0; }
    if (async && !conectando) modo_fd(fd, TCL_MODE_BLOCKING);
    return cria_sock(fd, TCL_READABLE | TCL_WRITABLE, conectando, 0);
}

static void sock_aceita(ClientData cd, int mask) {
    (void)mask;
    Sock *s = cd;
    struct sockaddr_storage a;
    socklen_t l = sizeof a;
    int fd = accept(s->fd, (struct sockaddr *)&a, &l);
    if (fd < 0) return;
    sem_herdar(fd);
    modo_fd(fd, TCL_MODE_BLOCKING);                   /* no BSD o socket aceito herda o O_NONBLOCK */
    Tcl_Channel c = cria_sock(fd, TCL_READABLE | TCL_WRITABLE, 0, 0);
    if (!c) { close(fd); return; }
    if (s->aceita) {
        char h[256], p[32];
        if (getnameinfo((struct sockaddr *)&a, l, h, sizeof h, p, sizeof p, NI_NUMERICHOST | NI_NUMERICSERV)) { snprintf(h, sizeof h, "%s", "0.0.0.0"); snprintf(p, sizeof p, "%s", "0"); }
        s->aceita(s->acd, c, h, atoi(p));
    }
}

Tcl_Channel Tcl_OpenTcpServer(Tcl_Interp *interp, int porta, const char *host, Tcl_TcpAcceptProc *proc, ClientData cd) {
    struct addrinfo *res = resolve(host, porta, 1);
    if (!res) { erro_sock(interp); return 0; }
    int fd = -1, err = EADDRNOTAVAIL;
    for (struct addrinfo *a = res; a; a = a->ai_next) {
        fd = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
        if (fd < 0) { err = MOS_E; continue; }
        sem_herdar(fd);
        int um = 1;
        setsockopt(fd, SOL_SOCKET, SO_REUSEADDR, &um, sizeof um);
        if (bind(fd, a->ai_addr, a->ai_addrlen) == 0 && listen(fd, SOMAXCONN) == 0) break;
        err = MOS_E;
        close(fd); fd = -1;
    }
    freeaddrinfo(res);
    if (fd < 0) { MOS_E = err; erro_sock(interp); return 0; }
    modo_fd(fd, TCL_MODE_NONBLOCKING);
    Tcl_Channel c = cria_sock(fd, 0, 0, 1);
    if (!c) { close(fd); return 0; }
    Sock *s = Tcl_GetChannelInstanceData(c);
    s->aceita = proc; s->acd = cd;
    Tcl_CreateFileHandler(fd, TCL_READABLE, sock_aceita, s);
    return c;
}

Tcl_Channel Tcl_MakeTcpClientChannel(ClientData sock) {
    return cria_sock((int)(intptr_t)sock, TCL_READABLE | TCL_WRITABLE, 0, 0);
}

Tcl_Channel Tcl_MakeFileChannel(ClientData h, int mode) {
    int fd = (int)(intptr_t)h;
    mode &= TCL_READABLE | TCL_WRITABLE;
    if (!mode || fd < 0) return 0;
    struct stat st;
    if (fstat(fd, &st) == 0 && S_ISSOCK(st.st_mode)) {
        struct sockaddr_storage a; socklen_t l = sizeof a;
        if (getsockname(fd, (struct sockaddr *)&a, &l) == 0) return cria_sock(fd, mode, 0, 0);
    }
    return cria_arq(fd, mode, 0);
}

Tcl_Channel mos_tcl12e_cria_std(int tipo) {
    int fd = tipo == TCL_STDIN ? 0 : tipo == TCL_STDOUT ? 1 : 2;
    if (fcntl(fd, F_GETFL) < 0) return 0;
    int mask = tipo == TCL_STDIN ? TCL_READABLE : TCL_WRITABLE;
    const char *nome = tipo == TCL_STDIN ? "stdin" : tipo == TCL_STDOUT ? "stdout" : "stderr";
    Tcl_Channel c = cria_arq(fd, mask, nome);
    if (!c) return 0;
    Tcl_SetChannelOption(0, c, "-translation", "auto");
    Tcl_SetChannelOption(0, c, "-buffering", tipo == TCL_STDERR ? "none" : "line");
    return c;
}

int Tcl_GetOpenFile(Tcl_Interp *interp, const char *id, int escrita, int checa, ClientData *fp) {
    int modo;
    Tcl_Channel c = Tcl_GetChannel(interp, id, &modo);
    if (!c) return TCL_ERROR;
    if (checa && escrita && !(modo & TCL_WRITABLE)) {
        Tcl_AppendResult(interp, "\"", id, "\" wasn't opened for writing", (char *)0);
        return TCL_ERROR;
    }
    if (checa && !escrita && !(modo & TCL_READABLE)) {
        Tcl_AppendResult(interp, "\"", id, "\" wasn't opened for reading", (char *)0);
        return TCL_ERROR;
    }
    const char *t = Tcl_GetChannelType(c)->typeName;
    ClientData h;
    if (t && (!strcmp(t, "file") || !strcmp(t, "tcp") || !strcmp(t, "pipe")) &&
        Tcl_GetChannelHandle(c, escrita ? TCL_WRITABLE : TCL_READABLE, &h) == TCL_OK) {
        /* no Unix o Tcl devolve um FILE* sobre o descritor do canal */
        void *f = fdopen((int)(intptr_t)h, escrita ? "w" : "r");
        if (!f) {
            Tcl_AppendResult(interp, "cannot get a FILE * for \"", id, "\"", (char *)0);
            return TCL_ERROR;
        }
        *fp = (ClientData)f;
        return TCL_OK;
    }
    Tcl_AppendResult(interp, "\"", id, "\" cannot be used to get a FILE *", (char *)0);
    return TCL_ERROR;
}

/* ================================================================ processos */
typedef struct Desligado { pid_t pid; struct Desligado *prox; } Desligado;
static pthread_mutex_t g_mproc = PTHREAD_MUTEX_INITIALIZER;
static Desligado *g_desligados;

Tcl_Pid Tcl_WaitPid(Tcl_Pid pid, int *st, int opcoes) {
    int s0 = 0;
    pid_t r;
    do r = waitpid((pid_t)(intptr_t)pid, st ? st : &s0, opcoes); while (r < 0 && MOS_E == EINTR);
    return (Tcl_Pid)(intptr_t)r;
}

void Tcl_DetachPids(int n, Tcl_Pid *pids) {
    pthread_mutex_lock(&g_mproc);
    for (int i = 0; i < n; i++) {
        Desligado *d = malloc(sizeof *d);
        if (!d) break;
        d->pid = (pid_t)(intptr_t)pids[i];
        d->prox = g_desligados; g_desligados = d;
    }
    pthread_mutex_unlock(&g_mproc);
}

void Tcl_ReapDetachedProcs(void) {
    pthread_mutex_lock(&g_mproc);
    for (Desligado **pp = &g_desligados; *pp;) {
        int st;
        pid_t r = (pid_t)(intptr_t)Tcl_WaitPid((Tcl_Pid)(intptr_t)(*pp)->pid, &st, WNOHANG);
        if (r == 0 || (r < 0 && MOS_E != ECHILD)) { pp = &(*pp)->prox; continue; }
        Desligado *d = *pp;
        *pp = d->prox;
        free(d);
    }
    pthread_mutex_unlock(&g_mproc);
}

/* espera os filhos e monta o erro do Tcl (CHILDSTATUS, CHILDKILLED, CHILDSUSP e o stderr capturado) */
int mos_tcl12e_limpa_filhos(Tcl_Interp *interp, int n, Tcl_Pid *pids, int fdErr) {
    int res = TCL_OK, anormal = 0, info = 0;
    for (int i = 0; i < n; i++) {
        int st = 0;
        pid_t p = (pid_t)(intptr_t)pids[i];
        pid_t r = (pid_t)(intptr_t)Tcl_WaitPid(pids[i], &st, 0);
        if (r < 0) {
            res = TCL_ERROR;
            if (interp) Tcl_AppendResult(interp, "error waiting for process to exit: ", Tcl_PosixError(interp), (char *)0);
            continue;
        }
        if (WIFEXITED(st) && WEXITSTATUS(st) == 0) continue;
        res = TCL_ERROR;
        char m1[32], m2[32];
        snprintf(m1, sizeof m1, "%ld", (long)p);
        if (WIFEXITED(st)) {
            if (interp) { snprintf(m2, sizeof m2, "%d", WEXITSTATUS(st)); Tcl_SetErrorCode(interp, "CHILDSTATUS", m1, m2, (char *)0); }
            anormal = 1;
        } else if (WIFSIGNALED(st)) {
            if (interp) {
                const char *q = Tcl_SignalMsg(WTERMSIG(st));
                Tcl_SetErrorCode(interp, "CHILDKILLED", m1, Tcl_SignalId(WTERMSIG(st)), q, (char *)0);
                Tcl_AppendResult(interp, "child killed: ", q, "\n", (char *)0);
            }
            info = 1;
        } else if (WIFSTOPPED(st)) {
            if (interp) {
                const char *q = Tcl_SignalMsg(WSTOPSIG(st));
                Tcl_SetErrorCode(interp, "CHILDSUSP", m1, Tcl_SignalId(WSTOPSIG(st)), q, (char *)0);
                Tcl_AppendResult(interp, "child suspended: ", q, "\n", (char *)0);
            }
            info = 1;
        } else {
            if (interp) Tcl_AppendResult(interp, "child wait status didn't make sense\n", (char *)0);
            info = 1;
        }
    }
    if (fdErr >= 0) {
        if (interp) {
            Tcl_DString b;
            Tcl_DStringInit(&b);
            lseek(fdErr, 0, SEEK_SET);
            char t[4096];
            ssize_t k;
            while ((k = read(fdErr, t, sizeof t)) > 0) Tcl_DStringAppend(&b, t, (int)k);
            if (k < 0) {
                res = TCL_ERROR;
                Tcl_ResetResult(interp);
                Tcl_AppendResult(interp, "error reading stderr output file: ", Tcl_PosixError(interp), (char *)0);
            } else if (Tcl_DStringLength(&b) > 0) {
                Tcl_DString u;
                Tcl_ExternalToUtfDString(0, Tcl_DStringValue(&b), Tcl_DStringLength(&b), &u);
                Tcl_SetObjResult(interp, Tcl_NewStringObj(Tcl_DStringValue(&u), Tcl_DStringLength(&u)));
                Tcl_DStringFree(&u);
                info = 1;
                res = TCL_ERROR;
            }
            Tcl_DStringFree(&b);
        }
        close(fdErr);
    }
    if (anormal && !info && interp) Tcl_AppendResult(interp, "child process exited abnormally", (char *)0);
    return res;
}

/* arquivo temporário já apagado, aberto para leitura e escrita */
static int temp_fd(const char *conteudo, int n) {
    char p[1024];
    snprintf(p, sizeof p, "%s/tcl_XXXXXX", mos_tcl12e_tmpdir());
    int fd = mkstemp(p);
    if (fd < 0) return -1;
    unlink(p);
    sem_herdar(fd);
    if (conteudo) {
        Tcl_DString ds;
        Tcl_UtfToExternalDString(0, conteudo, n, &ds);
        const char *q = Tcl_DStringValue(&ds);
        int falta = Tcl_DStringLength(&ds);
        while (falta > 0) { ssize_t w = write(fd, q, (size_t)falta); if (w <= 0) break; q += w; falta -= (int)w; }
        Tcl_DStringFree(&ds);
        lseek(fd, 0, SEEK_SET);
    }
    return fd;
}

/* um alvo de redireção: arquivo pelo nome ou canal (@canal) */
static int alvo_redir(Tcl_Interp *interp, const char *spec, int canal, int escrita, int flags, int *fecha) {
    *fecha = 0;
    if (canal) {
        int modo;
        Tcl_Channel c = Tcl_GetChannel(interp, spec, &modo);
        if (!c) return -1;
        if (!(modo & (escrita ? TCL_WRITABLE : TCL_READABLE))) {
            Tcl_ResetResult(interp);
            Tcl_AppendResult(interp, "channel \"", spec, escrita ? "\" wasn't opened for writing" : "\" wasn't opened for reading", (char *)0);
            return -1;
        }
        if (escrita) Tcl_Flush(c);
        ClientData h;
        if (Tcl_GetChannelHandle(c, escrita ? TCL_WRITABLE : TCL_READABLE, &h) != TCL_OK) {
            Tcl_ResetResult(interp);
            Tcl_AppendResult(interp, "channel \"", spec, "\" does not support OS handles", (char *)0);
            return -1;
        }
        return (int)(intptr_t)h;
    }
    Tcl_DString ds;
    const char *nat = Tcl_TranslateFileName(interp, spec, &ds);
    if (!nat) return -1;
    int fd = open(nat, flags, 0666);
    Tcl_DStringFree(&ds);
    if (fd < 0) { mos_tcl12e_erro_posix(interp, escrita ? "couldn't write file \"%s\"" : "couldn't read file \"%s\"", spec); return -1; }
    sem_herdar(fd);
    if (escrita && (flags & O_APPEND)) lseek(fd, 0, SEEK_END);
    *fecha = 1;
    return fd;
}

static int ultima_palavra(Tcl_Interp *interp, const char *w) {
    Tcl_ResetResult(interp);
    Tcl_AppendResult(interp, "can't specify \"", w, "\" as last word in command", (char *)0);
    return -1;
}

int mos_tcl12e_pipeline(Tcl_Interp *interp, int argc, const char **argv, int *npidOut, Tcl_Pid **pidsOut,
                        int *inPipe, int *outPipe, int *errFile) {
    int entFd = -1, entFecha = 0, saiFd = -1, saiFecha = 0, errFd = -1, errFecha = 0, errParaSai = 0;
    const char *literal = 0;
    char *usado = calloc((size_t)argc + 1, 1);       /* 1 = redireção (fora do comando), 2 = separador */
    int precisaCmd = 1, nseg = 1, i;
    if (inPipe) *inPipe = -1;
    if (outPipe) *outPipe = -1;
    if (errFile) *errFile = -1;
    Tcl_Pid *pids = 0;
    int npid = 0;
    int criadoEnt = -1, criadoSai = -1;
    for (i = 0; i < argc; i++) {
        const char *p = argv[i];
        if (p[0] == '|' && (p[1] == 0 || (p[1] == '&' && p[2] == 0))) {
            if (precisaCmd || i == argc - 1) goto barra;
            precisaCmd = 1; usado[i] = 2; nseg++;
            continue;
        }
        if (p[0] == '<') {
            int canal = 0;
            const char *w = p;
            p++;
            if (*p == '<') { p++; usado[i] = 1; if (!*p) { if (++i >= argc) { ultima_palavra(interp, w); goto erro; } p = argv[i]; usado[i] = 1; } literal = p; if (entFecha) close(entFd); entFd = -1; entFecha = 0; continue; }
            if (*p == '@') { p++; canal = 1; }
            usado[i] = 1;
            if (!*p) { if (++i >= argc) { ultima_palavra(interp, w); goto erro; } p = argv[i]; usado[i] = 1; }
            if (entFecha) close(entFd);
            literal = 0;
            entFd = alvo_redir(interp, p, canal, 0, O_RDONLY, &entFecha);
            if (entFd < 0) goto erro;
            continue;
        }
        int ehErr = p[0] == '2' && p[1] == '>';
        if (p[0] == '>' || ehErr) {
            const char *w = p;
            p += ehErr ? 2 : 1;
            int fl = O_WRONLY | O_CREAT | O_TRUNC, ambos = 0, canal = 0;
            if (*p == '>') { p++; fl = O_WRONLY | O_CREAT | O_APPEND; }
            if (!ehErr && *p == '&') { p++; ambos = 1; }
            if (*p == '@') { p++; canal = 1; }
            usado[i] = 1;
            if (ehErr && canal && !strcmp(p, "1")) { errParaSai = 1; if (errFecha) close(errFd); errFd = -1; errFecha = 0; continue; }
            if (!*p) { if (++i >= argc) { ultima_palavra(interp, w); goto erro; } p = argv[i]; usado[i] = 1; }
            int fecha;
            int fd = alvo_redir(interp, p, canal, 1, fl, &fecha);
            if (fd < 0) goto erro;
            if (ehErr) { if (errFecha) close(errFd); errFd = fd; errFecha = fecha; errParaSai = 0; }
            else {
                if (saiFecha && saiFd != errFd) close(saiFd);
                saiFd = fd; saiFecha = fecha;
                if (ambos) { if (errFecha && errFd != saiFd) close(errFd); errFd = fd; errFecha = 0; errParaSai = 0; }
            }
            continue;
        }
        precisaCmd = 0;
    }
    if (precisaCmd) {
        int algum = 0;
        for (i = 0; i < argc; i++) if (!usado[i]) algum = 1;
        if (algum) goto barra;
        Tcl_ResetResult(interp);
        Tcl_AppendResult(interp, "didn't specify command to execute", (char *)0);
        goto erro;
    }
    /* entrada do primeiro comando */
    if (literal) { entFd = temp_fd(literal, -1); if (entFd < 0) { mos_tcl12e_erro_posix(interp, "%scouldn't create input file for command", ""); goto erro; } entFecha = 1; }
    else if (entFd < 0 && inPipe) {
        int pp[2];
        if (pipe(pp) < 0) { mos_tcl12e_erro_posix(interp, "%scouldn't create input pipe for command", ""); goto erro; }
        sem_herdar(pp[0]); sem_herdar(pp[1]);
        entFd = pp[0]; entFecha = 1; criadoEnt = pp[1];
    } else if (entFd < 0) entFd = 0;
    /* saída do último */
    if (saiFd < 0 && outPipe) {
        int pp[2];
        if (pipe(pp) < 0) { mos_tcl12e_erro_posix(interp, "%scouldn't create output pipe for command", ""); goto erro; }
        sem_herdar(pp[0]); sem_herdar(pp[1]);
        saiFd = pp[1]; saiFecha = 1; criadoSai = pp[0];
    } else if (saiFd < 0) saiFd = 1;
    /* erro de todos */
    if (errParaSai) errFd = saiFd;
    else if (errFd < 0 && errFile) {
        errFd = temp_fd(0, 0);
        if (errFd < 0) { mos_tcl12e_erro_posix(interp, "%scouldn't create error file for command", ""); goto erro; }
        errFecha = 1;
        *errFile = dup(errFd);
        sem_herdar(*errFile);
    } else if (errFd < 0) errFd = 2;

    pids = malloc(sizeof(Tcl_Pid) * (size_t)nseg);
    int atual = entFd, atualFecha = 0;
    i = 0;
    for (int seg = 0; seg < nseg; seg++) {
        const char **av = malloc(sizeof(char *) * (size_t)(argc + 1));
        int ac = 0, comErr = 0;
        for (; i < argc; i++) {
            if (usado[i] == 2) { comErr = argv[i][1] == '&'; i++; break; }
            if (!usado[i]) av[ac++] = argv[i];
        }
        av[ac] = 0;
        int ultimo = seg == nseg - 1;
        int out, prox = -1;
        if (ultimo) out = saiFd;
        else {
            int pp[2];
            if (pipe(pp) < 0) { free(av); mos_tcl12e_erro_posix(interp, "%scouldn't create pipe", ""); if (atualFecha) close(atual); goto erro; }
            sem_herdar(pp[0]); sem_herdar(pp[1]);
            out = pp[1]; prox = pp[0];
        }
        int err = comErr ? out : errFd;
        if (!ac) { free(av); if (prox >= 0) { close(prox); close(out); } if (atualFecha) close(atual); goto barra; }
        posix_spawn_file_actions_t fa;
        posix_spawn_file_actions_init(&fa);
        posix_spawn_file_actions_adddup2(&fa, atual, 0);
        posix_spawn_file_actions_adddup2(&fa, out, 1);
        posix_spawn_file_actions_adddup2(&fa, err, 2);
        pid_t pid;
        int r = posix_spawnp(&pid, av[0], &fa, 0, (char *const *)av, environ);
        posix_spawn_file_actions_destroy(&fa);
        if (r != 0) {
            MOS_E = r;
            mos_tcl12e_erro_posix(interp, "couldn't execute \"%s\"", av[0]);
            free(av);
            if (prox >= 0) { close(prox); close(out); }
            if (atualFecha) close(atual);
            goto erro;
        }
        free(av);
        pids[npid++] = (Tcl_Pid)(intptr_t)pid;
        if (atualFecha) close(atual);
        if (!ultimo) close(out);
        atual = prox; atualFecha = 1;
    }
    if (entFecha) close(entFd);
    if (saiFecha) close(saiFd);
    if (errFecha) close(errFd);
    if (inPipe) *inPipe = criadoEnt;
    if (outPipe) *outPipe = criadoSai;
    free(usado);
    *npidOut = npid;
    *pidsOut = pids;
    return npid;

barra:
    Tcl_ResetResult(interp);
    Tcl_AppendResult(interp, "illegal use of | or |& in command", (char *)0);
erro:
    if (entFecha && entFd >= 0) close(entFd);
    if (saiFecha && saiFd >= 0) close(saiFd);
    if (errFecha && errFd >= 0 && errFd != saiFd) close(errFd);
    if (criadoEnt >= 0) close(criadoEnt);
    if (criadoSai >= 0) close(criadoSai);
    if (errFile && *errFile >= 0) { close(*errFile); *errFile = -1; }
    if (npid) Tcl_DetachPids(npid, pids);
    free(pids);
    free(usado);
    return -1;
}

/* ================================================================ canais de comando */
typedef struct Pipe { int fdEnt, fdSai, fdErr; int npid; Tcl_Pid *pids; int bloq; Tcl_Channel canal; } Pipe;

static int pipe_le(ClientData cd, char *buf, int n, int *err) {
    Pipe *p = cd;
    for (;;) {
        ssize_t r = read(p->fdSai, buf, (size_t)n);
        if (r >= 0) return (int)r;
        if (MOS_E == EINTR) continue;
        *err = MOS_E;
        return -1;
    }
}
static int pipe_escreve(ClientData cd, const char *buf, int n, int *err) {
    Pipe *p = cd;
    for (;;) {
        ssize_t r = write(p->fdEnt, buf, (size_t)n);
        if (r >= 0) return (int)r;
        if (MOS_E == EINTR) continue;
        *err = MOS_E;
        return -1;
    }
}
static int pipe_fecha(ClientData cd, Tcl_Interp *interp) {
    Pipe *p = cd;
    int e = 0;
    if (p->fdEnt >= 0) { Tcl_DeleteFileHandler(p->fdEnt); if (close(p->fdEnt) < 0) e = MOS_E; }
    if (p->fdSai >= 0) { Tcl_DeleteFileHandler(p->fdSai); if (close(p->fdSai) < 0 && !e) e = MOS_E; }
    int r = TCL_OK;
    if (!p->bloq) {                                   /* não bloqueante: os filhos ficam desligados */
        if (p->npid) Tcl_DetachPids(p->npid, p->pids);
        Tcl_ReapDetachedProcs();
        if (p->fdErr >= 0) close(p->fdErr);
    } else r = mos_tcl12e_limpa_filhos(interp, p->npid, p->pids, p->fdErr);
    free(p->pids);
    free(p);
    if (e) return e;
    return r == TCL_OK ? 0 : TCL_ERROR;
}
static void pipe_avisa(ClientData cd, int mask) { Tcl_NotifyChannel(((Pipe *)cd)->canal, mask); }
static void pipe_vigia(ClientData cd, int mask) {
    Pipe *p = cd;
    if (p->fdSai >= 0) {
        int m = mask & (TCL_READABLE | TCL_EXCEPTION);
        if (m) Tcl_CreateFileHandler(p->fdSai, m, pipe_avisa, p); else Tcl_DeleteFileHandler(p->fdSai);
    }
    if (p->fdEnt >= 0) {
        int m = mask & (TCL_WRITABLE | TCL_EXCEPTION);
        if (m) Tcl_CreateFileHandler(p->fdEnt, m, pipe_avisa, p); else Tcl_DeleteFileHandler(p->fdEnt);
    }
}
static int pipe_handle(ClientData cd, int dir, ClientData *h) {
    Pipe *p = cd;
    int fd = dir == TCL_READABLE ? p->fdSai : dir == TCL_WRITABLE ? p->fdEnt : -1;
    if (fd < 0) return TCL_ERROR;
    *h = (ClientData)(intptr_t)fd;
    return TCL_OK;
}
static int pipe_bloqueio(ClientData cd, int modo) {
    Pipe *p = cd;
    int e = 0;
    if (p->fdEnt >= 0) e = modo_fd(p->fdEnt, modo);
    if (p->fdSai >= 0 && !e) e = modo_fd(p->fdSai, modo);
    p->bloq = modo == TCL_MODE_BLOCKING;
    return e;
}
static Tcl_ChannelType g_tipo_pipe = {
    "pipe", TCL_CHANNEL_VERSION_5, pipe_fecha, pipe_le, pipe_escreve, 0, 0, 0, pipe_vigia, pipe_handle,
    0, pipe_bloqueio, 0, 0, 0, 0, 0,
};

int mos_tcl12e_e_pipe(Tcl_Channel c) { return mos_tcl12e_estado(c)->base->tipo == &g_tipo_pipe; }
void mos_tcl12e_pids(Tcl_Channel c, Tcl_Obj *l, int desliga) {
    if (!mos_tcl12e_e_pipe(c)) return;
    Pipe *p = mos_tcl12e_estado(c)->base->dados;
    for (int i = 0; i < p->npid; i++) Tcl_ListObjAppendElement(0, l, Tcl_NewLongObj((long)(intptr_t)p->pids[i]));
    if (desliga && p->npid) { Tcl_DetachPids(p->npid, p->pids); p->npid = 0; }
}

Tcl_Channel Tcl_OpenCommandChannel(Tcl_Interp *interp, int argc, const char **argv, int flags) {
    int fdE = -1, fdS = -1, fdErr = -1, npid = 0;
    Tcl_Pid *pids = 0;
    int n = mos_tcl12e_pipeline(interp, argc, argv, &npid, &pids, (flags & TCL_STDIN) ? &fdE : 0,
                                (flags & TCL_STDOUT) ? &fdS : 0, (flags & TCL_STDERR) ? &fdErr : 0);
    if (n < 0) return 0;
    const char *msg = 0;
    if (flags & TCL_ENFORCE_MODE) {
        if ((flags & TCL_STDOUT) && fdS < 0) msg = "can't read output from command: standard output was redirected";
        else if ((flags & TCL_STDIN) && fdE < 0) msg = "can't write input to command: standard input was redirected";
    }
    Pipe *p = msg ? 0 : calloc(1, sizeof *p);
    if (!p) {
        if (interp && msg) { Tcl_ResetResult(interp); Tcl_AppendResult(interp, msg, (char *)0); }
        if (fdE >= 0) close(fdE);
        if (fdS >= 0) close(fdS);
        if (fdErr >= 0) close(fdErr);
        Tcl_DetachPids(npid, pids);
        free(pids);
        return 0;
    }
    p->fdEnt = fdE; p->fdSai = fdS; p->fdErr = fdErr; p->npid = npid; p->pids = pids; p->bloq = 1;
    int mask = (fdS >= 0 ? TCL_READABLE : 0) | (fdE >= 0 ? TCL_WRITABLE : 0);
    char nome[32];
    snprintf(nome, sizeof nome, "file%d", fdS >= 0 ? fdS : fdE >= 0 ? fdE : fdErr >= 0 ? fdErr : 0);
    p->canal = Tcl_CreateChannel(&g_tipo_pipe, nome, p, mask);
    return p->canal;
}
