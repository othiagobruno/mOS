/*
 * mOS libSystem — libapr-1 (APR 1.x do macOS): apr_socket_* (criação, bind/listen/accept/connect com tempo limite,
 * envio e recepção, sendfile, opções), multicast (apr_mcast_*) e apr_os_sock_*. Código original do mOS escrito a
 * partir de apr_network_io.h e apr_portable.h. Tempo limite: < 0 bloqueia, 0 não bloqueia, > 0 espera até t µs.
 */
#include "apr_onda12_e.h"

#ifndef IPPROTO_IP
#define IPPROTO_IP 0
#endif
#ifndef IPPROTO_IPV6
#define IPPROTO_IPV6 41
#endif
#ifndef IPPROTO_TCP
#define IPPROTO_TCP 6
#endif

static int ligado(apr_socket_t *s, apr_int32_t o) { return (s->options & o) != 0; }
static void marca(apr_socket_t *s, apr_int32_t o, int on) { if (on) s->options |= o; else s->options &= ~o; }

static apr_status_t sock_limpa(void *d) {
    apr_socket_t *s = d;
    if (s->socketdes < 0) return APR_SUCCESS;
    int r = close(s->socketdes);
    s->socketdes = -1;
    return r == 0 ? APR_SUCCESS : mos_apr12e_erro();
}
static apr_status_t sock_limpa_filho(void *d) {
    apr_socket_t *s = d;
    if (s->socketdes >= 0 && !s->inherit) close(s->socketdes);
    return APR_SUCCESS;
}

static apr_sockaddr_t *sa_nova(apr_pool_t *p, int family) {
    apr_sockaddr_t *sa = apr_pcalloc(p, sizeof *sa);
    sa->pool = p;
    mos_apr12e_sa_vars(sa, family, 0);
    return sa;
}
static apr_socket_t *sock_novo(apr_pool_t *p, int fd, int family, int type, int protocol) {
    apr_socket_t *s = apr_pcalloc(p, sizeof *s);
    s->pool = p;
    s->socketdes = fd;
    s->type = type;
    s->protocol = protocol;
    s->timeout = -1;
    s->local_addr = sa_nova(p, family);
    s->remote_addr = sa_nova(p, family);
    s->local_port_unknown = s->local_interface_unknown = s->remote_addr_unknown = 1;
    return s;
}
static void prepara_fd(int fd) {
    int fl = fcntl(fd, F_GETFD, 0);
    if (fl >= 0) fcntl(fd, F_SETFD, fl | FD_CLOEXEC);
    int um = 1;
    setsockopt(fd, SOL_SOCKET, SO_NOSIGPIPE, &um, sizeof um);  /* sem SIGPIPE ao escrever num socket fechado */
}

apr_status_t apr_socket_create(apr_socket_t **new_sock, int family, int type, int protocol, apr_pool_t *cont) {
    int fam = family == APR_UNSPEC ? AF_INET6 : family;
    int fd = socket(fam, type, protocol);
    if (fd < 0 && family == APR_UNSPEC) { fam = AF_INET; fd = socket(fam, type, protocol); }
    if (fd < 0) return mos_apr12e_erro();
    prepara_fd(fd);
    apr_socket_t *s = sock_novo(cont, fd, fam, type, protocol);
    apr_pool_cleanup_register(cont, s, sock_limpa, sock_limpa_filho);
    *new_sock = s;
    return APR_SUCCESS;
}
apr_status_t apr_socket_close(apr_socket_t *thesocket) {
    apr_pool_cleanup_kill(thesocket->pool, thesocket, sock_limpa);
    return sock_limpa(thesocket);
}
apr_status_t apr_socket_shutdown(apr_socket_t *thesocket, apr_shutdown_how_e how) {
    int h = how == APR_SHUTDOWN_READ ? SHUT_RD : how == APR_SHUTDOWN_WRITE ? SHUT_WR : SHUT_RDWR;
    return shutdown(thesocket->socketdes, h) == 0 ? APR_SUCCESS : mos_apr12e_erro();
}

apr_status_t apr_socket_bind(apr_socket_t *sock, apr_sockaddr_t *sa) {
    if (bind(sock->socketdes, (struct sockaddr *)&sa->sa, sa->salen) != 0) return mos_apr12e_erro();
    apr_sockaddr_t *l = apr_pmemdup(sock->pool, sa, sizeof *sa);
    l->pool = sock->pool;
    l->next = 0;
    mos_apr12e_sa_vars(l, sa->family, sa->port);
    sock->local_addr = l;
    sock->local_port_unknown = sa->port == 0;
    sock->local_interface_unknown = apr_sockaddr_is_wildcard(sa);
    return APR_SUCCESS;
}
apr_status_t apr_socket_listen(apr_socket_t *sock, apr_int32_t backlog) {
    return listen(sock->socketdes, backlog) == 0 ? APR_SUCCESS : mos_apr12e_erro();
}

static void sa_de_os(apr_sockaddr_t *sa, const struct sockaddr *os, socklen_t n) {
    if (n > sizeof sa->sa) n = sizeof sa->sa;
    memset(&sa->sa, 0, sizeof sa->sa);
    memcpy(&sa->sa, os, n);
    int fam = os->sa_family;
    apr_port_t port = 0;
    if (fam == AF_INET) port = mos_apr12e_hs(((const struct sockaddr_in *)os)->sin_port);
    else if (fam == AF_INET6) port = mos_apr12e_hs(((const struct sockaddr_in6 *)os)->sin6_port);
    mos_apr12e_sa_vars(sa, fam, port);
}

apr_status_t apr_socket_accept(apr_socket_t **new_sock, apr_socket_t *sock, apr_pool_t *connection_pool) {
    struct sockaddr_storage ss;
    socklen_t n;
    int fd;
    for (;;) {
        n = sizeof ss;
        fd = accept(sock->socketdes, (struct sockaddr *)&ss, &n);
        if (fd >= 0) break;
        int e = *__error();
        if (e == EINTR) continue;
        if (e == EAGAIN && sock->timeout > 0) {
            apr_status_t rv = mos_apr12e_espera(sock->socketdes, 1, sock->timeout);
            if (rv != APR_SUCCESS) return rv;
            continue;
        }
        return e;
    }
    prepara_fd(fd);
    apr_socket_t *s = sock_novo(connection_pool, fd, ss.ss_family, sock->type, sock->protocol);
    sa_de_os(s->remote_addr, (struct sockaddr *)&ss, n);
    s->remote_addr_unknown = 0;
    /* no BSD o socket aceito herda o O_NONBLOCK do que escuta */
    int fl = fcntl(fd, F_GETFL, 0);
    s->timeout = sock->timeout;
    if (fl >= 0 && (fl & O_NONBLOCK)) {
        if (s->timeout < 0) s->options |= APR_SO_NONBLOCK;
    } else if (s->timeout >= 0) {
        mos_apr12e_bloqueio(fd, 0);
    }
    if (ligado(sock, APR_SO_NONBLOCK)) s->options |= APR_SO_NONBLOCK;
    if (!sock->local_port_unknown && !sock->local_interface_unknown) {
        s->local_addr = apr_pmemdup(connection_pool, sock->local_addr, sizeof *sock->local_addr);
        s->local_addr->pool = connection_pool;
        mos_apr12e_sa_vars(s->local_addr, sock->local_addr->family, sock->local_addr->port);
        s->local_port_unknown = s->local_interface_unknown = 0;
    }
    apr_pool_cleanup_register(connection_pool, s, sock_limpa, sock_limpa_filho);
    *new_sock = s;
    return APR_SUCCESS;
}

apr_status_t apr_socket_connect(apr_socket_t *sock, apr_sockaddr_t *sa) {
    int r;
    do r = connect(sock->socketdes, (struct sockaddr *)&sa->sa, sa->salen);
    while (r < 0 && *__error() == EINTR);
    if (r < 0) {
        int e = *__error();
        if ((e == EINPROGRESS || e == EALREADY) && sock->timeout != 0) {
            apr_status_t rv = mos_apr12e_espera(sock->socketdes, 0, sock->timeout);
            if (rv != APR_SUCCESS) return rv;
            int erro = 0;
            socklen_t n = sizeof erro;
            if (getsockopt(sock->socketdes, SOL_SOCKET, SO_ERROR, &erro, &n) < 0) return mos_apr12e_erro();
            if (erro) return erro;
        } else if (e != EISCONN) {
            return e;
        }
    }
    apr_sockaddr_t *rem = apr_pmemdup(sock->pool, sa, sizeof *sa);
    rem->pool = sock->pool;
    rem->next = 0;
    mos_apr12e_sa_vars(rem, sa->family, sa->port);
    sock->remote_addr = rem;
    sock->remote_addr_unknown = 0;
    sock->local_port_unknown = sock->local_interface_unknown = 1;   /* o sistema escolheu porta e interface */
    return APR_SUCCESS;
}

apr_status_t apr_socket_addr_get(apr_sockaddr_t **sa, apr_interface_e which, apr_socket_t *sock) {
    struct sockaddr_storage ss;
    socklen_t n = sizeof ss;
    if (which == APR_LOCAL) {
        if (sock->local_port_unknown || sock->local_interface_unknown) {
            if (getsockname(sock->socketdes, (struct sockaddr *)&ss, &n) != 0) return mos_apr12e_erro();
            sa_de_os(sock->local_addr, (struct sockaddr *)&ss, n);
            sock->local_port_unknown = sock->local_interface_unknown = 0;
        }
        *sa = sock->local_addr;
    } else if (which == APR_REMOTE) {
        if (sock->remote_addr_unknown) {
            if (getpeername(sock->socketdes, (struct sockaddr *)&ss, &n) != 0) return mos_apr12e_erro();
            sa_de_os(sock->remote_addr, (struct sockaddr *)&ss, n);
            sock->remote_addr_unknown = 0;
        }
        *sa = sock->remote_addr;
    } else {
        *sa = 0;
        return APR_EINVAL;
    }
    return APR_SUCCESS;
}

/* ---------------------------------------------------------------- envio e recepção */
apr_status_t apr_socket_send(apr_socket_t *sock, const char *buf, apr_size_t *len) {
    ssize_t r;
    if (ligado(sock, APR_INCOMPLETE_WRITE)) {
        sock->options &= ~APR_INCOMPLETE_WRITE;
        goto espera;
    }
    for (;;) {
        r = write(sock->socketdes, buf, *len);
        if (r >= 0) break;
        if (*__error() == EINTR) continue;
        if (*__error() == EAGAIN && sock->timeout > 0) {
        espera:;
            apr_status_t rv = mos_apr12e_espera(sock->socketdes, 0, sock->timeout);
            if (rv != APR_SUCCESS) { *len = 0; return rv; }
            continue;
        }
        *len = 0;
        return mos_apr12e_erro();
    }
    if (sock->timeout > 0 && (apr_size_t)r < *len) sock->options |= APR_INCOMPLETE_WRITE;
    *len = (apr_size_t)r;
    return APR_SUCCESS;
}
apr_status_t apr_socket_recv(apr_socket_t *sock, char *buf, apr_size_t *len) {
    ssize_t r;
    if (ligado(sock, APR_INCOMPLETE_READ)) {
        sock->options &= ~APR_INCOMPLETE_READ;
        goto espera;
    }
    for (;;) {
        r = read(sock->socketdes, buf, *len);
        if (r >= 0) break;
        if (*__error() == EINTR) continue;
        if (*__error() == EAGAIN && sock->timeout > 0) {
        espera:;
            apr_status_t rv = mos_apr12e_espera(sock->socketdes, 1, sock->timeout);
            if (rv != APR_SUCCESS) { *len = 0; return rv; }
            continue;
        }
        *len = 0;
        return mos_apr12e_erro();
    }
    if (sock->timeout > 0 && (apr_size_t)r < *len) sock->options |= APR_INCOMPLETE_READ;
    *len = (apr_size_t)r;
    if (r == 0) return APR_EOF;
    return APR_SUCCESS;
}
apr_status_t apr_socket_sendv(apr_socket_t *sock, const struct iovec *vec, apr_int32_t nvec, apr_size_t *len) {
    apr_size_t quer = 0;
    if (nvec > IOV_MAX) nvec = IOV_MAX;
    for (int i = 0; i < nvec; i++) quer += vec[i].iov_len;
    ssize_t r;
    if (ligado(sock, APR_INCOMPLETE_WRITE)) {
        sock->options &= ~APR_INCOMPLETE_WRITE;
        goto espera;
    }
    for (;;) {
        r = writev(sock->socketdes, vec, nvec);
        if (r >= 0) break;
        if (*__error() == EINTR) continue;
        if (*__error() == EAGAIN && sock->timeout > 0) {
        espera:;
            apr_status_t rv = mos_apr12e_espera(sock->socketdes, 0, sock->timeout);
            if (rv != APR_SUCCESS) { *len = 0; return rv; }
            continue;
        }
        *len = 0;
        return mos_apr12e_erro();
    }
    if (sock->timeout > 0 && (apr_size_t)r < quer) sock->options |= APR_INCOMPLETE_WRITE;
    *len = (apr_size_t)r;
    return APR_SUCCESS;
}
apr_status_t apr_socket_sendto(apr_socket_t *sock, apr_sockaddr_t *where, apr_int32_t flags, const char *buf,
                               apr_size_t *len) {
    ssize_t r;
    for (;;) {
        r = sendto(sock->socketdes, buf, *len, flags, (struct sockaddr *)&where->sa, where->salen);
        if (r >= 0) break;
        if (*__error() == EINTR) continue;
        if (*__error() == EAGAIN && sock->timeout > 0) {
            apr_status_t rv = mos_apr12e_espera(sock->socketdes, 0, sock->timeout);
            if (rv != APR_SUCCESS) { *len = 0; return rv; }
            continue;
        }
        *len = 0;
        return mos_apr12e_erro();
    }
    *len = (apr_size_t)r;
    return APR_SUCCESS;
}
apr_status_t apr_socket_recvfrom(apr_sockaddr_t *from, apr_socket_t *sock, apr_int32_t flags, char *buf,
                                 apr_size_t *len) {
    ssize_t r;
    struct sockaddr_storage ss;
    socklen_t n;
    for (;;) {
        n = sizeof ss;
        r = recvfrom(sock->socketdes, buf, *len, flags, (struct sockaddr *)&ss, &n);
        if (r >= 0) break;
        if (*__error() == EINTR) continue;
        if (*__error() == EAGAIN && sock->timeout > 0) {
            apr_status_t rv = mos_apr12e_espera(sock->socketdes, 1, sock->timeout);
            if (rv != APR_SUCCESS) { *len = 0; return rv; }
            continue;
        }
        *len = 0;
        return mos_apr12e_erro();
    }
    if (n > 0 && from) {
        if (!from->pool) from->pool = sock->pool;
        sa_de_os(from, (struct sockaddr *)&ss, n);
    }
    *len = (apr_size_t)r;
    if (r == 0 && sock->type == SOCK_STREAM) return APR_EOF;
    return APR_SUCCESS;
}

/* envia um vetor inteiro (cabeçalhos/trailers do sendfile), somando em *tot */
static apr_status_t envia_vetor(apr_socket_t *s, struct iovec *v, int nv, apr_size_t *tot) {
    for (int i = 0; i < nv; i++) {
        apr_size_t feito = 0;
        while (feito < v[i].iov_len) {
            apr_size_t n = v[i].iov_len - feito;
            apr_status_t rv = apr_socket_send(s, (char *)v[i].iov_base + feito, &n);
            feito += n;
            *tot += n;
            if (rv != APR_SUCCESS) return rv;
        }
    }
    return APR_SUCCESS;
}
apr_status_t apr_socket_sendfile(apr_socket_t *sock, apr_file_t *file, apr_hdtr_t *hdtr, apr_off_t *offset,
                                 apr_size_t *len, apr_int32_t flags) {
    (void)flags;                                          /* APR_SENDFILE_DISCONNECT_SOCKET é só uma dica */
    apr_size_t tot = 0, falta = *len;
    apr_off_t pos = offset ? *offset : 0;
    apr_status_t rv = APR_SUCCESS;
    if (file->buffered) apr_file_flush(file);
    if (hdtr && hdtr->numheaders) rv = envia_vetor(sock, hdtr->headers, hdtr->numheaders, &tot);
    char *buf = rv == APR_SUCCESS ? malloc(65536) : 0;
    if (rv == APR_SUCCESS && !buf) rv = APR_ENOMEM;
    while (rv == APR_SUCCESS && falta > 0) {
        size_t pedir = falta > 65536 ? 65536 : falta;
        ssize_t r = pread(file->filedes, buf, pedir, pos);
        if (r < 0) { if (*__error() == EINTR) continue; rv = mos_apr12e_erro(); break; }
        if (r == 0) break;                                /* o arquivo acabou antes de *len */
        apr_size_t feito = 0;
        while (feito < (apr_size_t)r) {
            apr_size_t n = (apr_size_t)r - feito;
            rv = apr_socket_send(sock, buf + feito, &n);
            feito += n;
            tot += n;
            if (rv != APR_SUCCESS) break;
        }
        pos += (apr_off_t)feito;
        falta -= feito;
    }
    free(buf);
    if (rv == APR_SUCCESS && hdtr && hdtr->numtrailers) rv = envia_vetor(sock, hdtr->trailers, hdtr->numtrailers, &tot);
    *len = tot;
    return rv;
}

/* ---------------------------------------------------------------- opções e tempo limite */
apr_status_t apr_socket_timeout_set(apr_socket_t *sock, apr_interval_time_t t) {
    if (t >= 0 && sock->timeout < 0) {
        if (!ligado(sock, APR_SO_NONBLOCK)) {
            apr_status_t rv = mos_apr12e_bloqueio(sock->socketdes, 0);
            if (rv != APR_SUCCESS) return rv;
            sock->options |= APR_SO_NONBLOCK;
        }
    } else if (t < 0 && sock->timeout >= 0) {
        if (ligado(sock, APR_SO_NONBLOCK)) {
            apr_status_t rv = mos_apr12e_bloqueio(sock->socketdes, 1);
            if (rv != APR_SUCCESS) return rv;
            sock->options &= ~APR_SO_NONBLOCK;
        }
    }
    if (t <= 0) sock->options &= ~(APR_INCOMPLETE_READ | APR_INCOMPLETE_WRITE);
    sock->timeout = t;
    return APR_SUCCESS;
}
apr_status_t apr_socket_timeout_get(apr_socket_t *sock, apr_interval_time_t *t) { *t = sock->timeout; return APR_SUCCESS; }

static apr_status_t liga_so(apr_socket_t *s, int nivel, int nome, int v) {
    return setsockopt(s->socketdes, nivel, nome, &v, sizeof v) == 0 ? APR_SUCCESS : mos_apr12e_erro();
}
apr_status_t apr_socket_opt_set(apr_socket_t *sock, apr_int32_t opt, apr_int32_t on) {
    apr_status_t rv;
    int um = on ? 1 : 0;
    switch (opt) {
    case APR_SO_KEEPALIVE: rv = liga_so(sock, SOL_SOCKET, SO_KEEPALIVE, um); break;
    case APR_SO_DEBUG: rv = liga_so(sock, SOL_SOCKET, SO_DEBUG, um); break;
    case APR_SO_REUSEADDR: rv = liga_so(sock, SOL_SOCKET, SO_REUSEADDR, um); break;
    case APR_SO_BROADCAST: rv = liga_so(sock, SOL_SOCKET, SO_BROADCAST, um); break;
    case APR_SO_SNDBUF: return liga_so(sock, SOL_SOCKET, SO_SNDBUF, on);
    case APR_SO_RCVBUF: return liga_so(sock, SOL_SOCKET, SO_RCVBUF, on);
    case APR_SO_LINGER: {
        struct linger li = {um, um ? APR_MAX_SECS_TO_LINGER : 0};
        rv = setsockopt(sock->socketdes, SOL_SOCKET, SO_LINGER, &li, sizeof li) == 0 ? APR_SUCCESS : mos_apr12e_erro();
        break;
    }
    case APR_SO_NONBLOCK:
        rv = mos_apr12e_bloqueio(sock->socketdes, !um);
        break;
    case APR_TCP_NODELAY:
        rv = liga_so(sock, IPPROTO_TCP, TCP_NODELAY, um);
        if (rv == APR_SUCCESS && um) sock->options &= ~APR_RESET_NODELAY;
        break;
    case APR_TCP_NOPUSH:
        /* o NOPUSH não convive com o NODELAY: desliga e lembra de religar */
        if (um && ligado(sock, APR_TCP_NODELAY)) {
            rv = liga_so(sock, IPPROTO_TCP, TCP_NODELAY, 0);
            if (rv != APR_SUCCESS) return rv;
            sock->options &= ~APR_TCP_NODELAY;
            sock->options |= APR_RESET_NODELAY;
        }
        rv = liga_so(sock, IPPROTO_TCP, TCP_NOPUSH, um);
        if (rv == APR_SUCCESS && !um && ligado(sock, APR_RESET_NODELAY)) {
            if (liga_so(sock, IPPROTO_TCP, TCP_NODELAY, 1) == APR_SUCCESS) sock->options |= APR_TCP_NODELAY;
            sock->options &= ~APR_RESET_NODELAY;
        }
        break;
    case APR_IPV6_V6ONLY:
        if (sock->local_addr->family != AF_INET6) return APR_ENOTIMPL;
        rv = liga_so(sock, IPPROTO_IPV6, IPV6_V6ONLY, um);
        break;
    case APR_INCOMPLETE_READ:
    case APR_INCOMPLETE_WRITE:
        rv = APR_SUCCESS;
        break;
    case APR_TCP_DEFER_ACCEPT:                            /* Linux; o macOS não tem */
    case APR_SO_FREEBIND:
        return APR_ENOTIMPL;
    default:
        return APR_EINVAL;
    }
    if (rv == APR_SUCCESS) marca(sock, opt, um);
    return rv;
}
apr_status_t apr_socket_opt_get(apr_socket_t *sock, apr_int32_t opt, apr_int32_t *on) {
    if (opt == APR_SO_SNDBUF || opt == APR_SO_RCVBUF) {
        int v = 0;
        socklen_t n = sizeof v;
        if (getsockopt(sock->socketdes, SOL_SOCKET, opt == APR_SO_SNDBUF ? SO_SNDBUF : SO_RCVBUF, &v, &n) != 0)
            return mos_apr12e_erro();
        *on = v;
        return APR_SUCCESS;
    }
    *on = ligado(sock, opt) ? 1 : 0;
    return APR_SUCCESS;
}
apr_status_t apr_socket_atmark(apr_socket_t *sock, int *atmark) {
    int v = 0;
    if (ioctl(sock->socketdes, SIOCATMARK, &v) != 0) return mos_apr12e_erro();
    *atmark = v != 0;
    return APR_SUCCESS;
}
apr_status_t apr_socket_atreadeof(apr_socket_t *sock, int *atreadeof) {
    struct pollfd pf = {sock->socketdes, POLLIN, 0};
    int r;
    do r = poll(&pf, 1, 0);
    while (r < 0 && *__error() == EINTR);
    if (r < 0) return mos_apr12e_erro();
    if (r == 0) { *atreadeof = 0; return APR_SUCCESS; }
    char c;
    ssize_t n;
    do n = recv(sock->socketdes, &c, 1, MSG_PEEK);
    while (n < 0 && *__error() == EINTR);
    if (n < 0) {
        int e = *__error();
        if (e == EAGAIN) { *atreadeof = 0; return APR_SUCCESS; }
        if (e == ECONNRESET) { *atreadeof = 1; return APR_SUCCESS; }
        return e;
    }
    *atreadeof = n == 0;
    return APR_SUCCESS;
}
apr_status_t apr_socket_type_get(apr_socket_t *sock, int *type) { *type = sock->type; return APR_SUCCESS; }
apr_status_t apr_socket_protocol_get(apr_socket_t *sock, int *protocol) { *protocol = sock->protocol; return APR_SUCCESS; }
apr_status_t apr_socket_data_get(void **data, const char *key, apr_socket_t *sock) {
    return apr_pool_userdata_get(data, key, sock->pool);
}
apr_status_t apr_socket_data_set(apr_socket_t *sock, void *data, const char *key, apr_status_t (*cleanup)(void *)) {
    return apr_pool_userdata_set(data, key, cleanup, sock->pool);
}
apr_pool_t *apr_socket_pool_get(const apr_socket_t *s) { return s->pool; }
apr_status_t apr_socket_inherit_set(apr_socket_t *s) {
    int fl = fcntl(s->socketdes, F_GETFD, 0);
    if (fl < 0 || fcntl(s->socketdes, F_SETFD, fl & ~FD_CLOEXEC) < 0) return mos_apr12e_erro();
    s->inherit = 1;
    return APR_SUCCESS;
}
apr_status_t apr_socket_inherit_unset(apr_socket_t *s) {
    int fl = fcntl(s->socketdes, F_GETFD, 0);
    if (fl < 0 || fcntl(s->socketdes, F_SETFD, fl | FD_CLOEXEC) < 0) return mos_apr12e_erro();
    s->inherit = 0;
    return APR_SUCCESS;
}
apr_status_t apr_socket_perms_set(void *d, apr_fileperms_t perms, apr_uid_t uid, apr_gid_t gid) {
    /* só faz sentido no socket de domínio Unix já ligado a um caminho */
    apr_socket_t *s = d;
    if (s->local_addr->family != AF_UNIX || !s->local_addr->sa.unx.sun_path[0]) return APR_ENOTIMPL;
    const char *p = s->local_addr->sa.unx.sun_path;
    if (chmod(p, mos_apr12e_perms2mode(perms)) != 0) return mos_apr12e_erro();
    if (chown(p, uid, gid) != 0 && *__error() != EPERM) return mos_apr12e_erro();
    return APR_SUCCESS;
}

/* ---------------------------------------------------------------- multicast */
static int eh_v6(apr_socket_t *s) { return s->local_addr->family == AF_INET6; }

static apr_status_t mcast_op(apr_socket_t *sock, apr_sockaddr_t *grp, apr_sockaddr_t *iface, apr_sockaddr_t *src,
                             int entra) {
    if (grp->family != sock->local_addr->family && !(eh_v6(sock) && grp->family == AF_INET6)) return APR_EINVAL;
    if (!eh_v6(sock)) {
        if (src) {
            struct ip_mreq_source m;
            memset(&m, 0, sizeof m);
            m.imr_multiaddr = grp->sa.sin.sin_addr;
            m.imr_sourceaddr = src->sa.sin.sin_addr;
            m.imr_interface.s_addr = iface ? iface->sa.sin.sin_addr.s_addr : 0;
            int op = entra ? IP_ADD_SOURCE_MEMBERSHIP : IP_DROP_SOURCE_MEMBERSHIP;
            return setsockopt(sock->socketdes, IPPROTO_IP, op, &m, sizeof m) == 0 ? APR_SUCCESS : mos_apr12e_erro();
        }
        struct ip_mreq m;
        m.imr_multiaddr = grp->sa.sin.sin_addr;
        m.imr_interface.s_addr = iface ? iface->sa.sin.sin_addr.s_addr : 0;
        int op = entra ? IP_ADD_MEMBERSHIP : IP_DROP_MEMBERSHIP;
        return setsockopt(sock->socketdes, IPPROTO_IP, op, &m, sizeof m) == 0 ? APR_SUCCESS : mos_apr12e_erro();
    }
    unsigned idx = iface && iface->family == AF_INET6 ? iface->sa.sin6.sin6_scope_id : 0;
    if (src) {
        struct group_source_req g;
        memset(&g, 0, sizeof g);
        g.gsr_interface = idx;
        memcpy(&g.gsr_group, &grp->sa.sin6, sizeof grp->sa.sin6);
        memcpy(&g.gsr_source, &src->sa.sin6, sizeof src->sa.sin6);
        int op = entra ? MCAST_JOIN_SOURCE_GROUP : MCAST_LEAVE_SOURCE_GROUP;
        return setsockopt(sock->socketdes, IPPROTO_IPV6, op, &g, sizeof g) == 0 ? APR_SUCCESS : mos_apr12e_erro();
    }
    struct ipv6_mreq m;
    m.ipv6mr_multiaddr = grp->sa.sin6.sin6_addr;
    m.ipv6mr_interface = idx;
    int op = entra ? IPV6_JOIN_GROUP : IPV6_LEAVE_GROUP;
    return setsockopt(sock->socketdes, IPPROTO_IPV6, op, &m, sizeof m) == 0 ? APR_SUCCESS : mos_apr12e_erro();
}
apr_status_t apr_mcast_join(apr_socket_t *sock, apr_sockaddr_t *join, apr_sockaddr_t *iface, apr_sockaddr_t *source) {
    return mcast_op(sock, join, iface, source, 1);
}
apr_status_t apr_mcast_leave(apr_socket_t *sock, apr_sockaddr_t *addr, apr_sockaddr_t *iface, apr_sockaddr_t *source) {
    return mcast_op(sock, addr, iface, source, 0);
}
apr_status_t apr_mcast_hops(apr_socket_t *sock, apr_byte_t ttl) {
    if (eh_v6(sock)) return liga_so(sock, IPPROTO_IPV6, IPV6_MULTICAST_HOPS, ttl);
    unsigned char v = ttl;
    return setsockopt(sock->socketdes, IPPROTO_IP, IP_MULTICAST_TTL, &v, sizeof v) == 0 ? APR_SUCCESS : mos_apr12e_erro();
}
apr_status_t apr_mcast_loopback(apr_socket_t *sock, apr_byte_t opt) {
    if (eh_v6(sock)) return liga_so(sock, IPPROTO_IPV6, IPV6_MULTICAST_LOOP, opt ? 1 : 0);
    unsigned char v = opt ? 1 : 0;
    return setsockopt(sock->socketdes, IPPROTO_IP, IP_MULTICAST_LOOP, &v, sizeof v) == 0 ? APR_SUCCESS : mos_apr12e_erro();
}
apr_status_t apr_mcast_interface(apr_socket_t *sock, apr_sockaddr_t *iface) {
    if (eh_v6(sock)) {
        unsigned idx = iface->family == AF_INET6 ? iface->sa.sin6.sin6_scope_id : 0;
        return setsockopt(sock->socketdes, IPPROTO_IPV6, IPV6_MULTICAST_IF, &idx, sizeof idx) == 0 ? APR_SUCCESS
                                                                                                   : mos_apr12e_erro();
    }
    return setsockopt(sock->socketdes, IPPROTO_IP, IP_MULTICAST_IF, &iface->sa.sin.sin_addr, sizeof(struct in_addr)) == 0
               ? APR_SUCCESS
               : mos_apr12e_erro();
}

/* ---------------------------------------------------------------- apr_os_sock_* */
apr_status_t apr_os_sock_get(apr_os_sock_t *thesock, apr_socket_t *sock) { *thesock = sock->socketdes; return APR_SUCCESS; }
apr_status_t apr_os_sock_put(apr_socket_t **sock, apr_os_sock_t *thesock, apr_pool_t *cont) {
    /* o descritor continua de quem o deu: sem limpeza no pool */
    if (!*sock) {
        struct sockaddr_storage ss;
        socklen_t n = sizeof ss;
        int fam = getsockname(*thesock, (struct sockaddr *)&ss, &n) == 0 ? ss.ss_family : AF_INET;
        int tipo = SOCK_STREAM;
        n = sizeof tipo;
        getsockopt(*thesock, SOL_SOCKET, SO_TYPE, &tipo, &n);
        *sock = sock_novo(cont, *thesock, fam, tipo, 0);
    } else {
        (*sock)->socketdes = *thesock;
    }
    return APR_SUCCESS;
}
apr_status_t apr_os_sock_make(apr_socket_t **apr_sock, apr_os_sock_info_t *info, apr_pool_t *cont) {
    apr_socket_t *s = sock_novo(cont, *info->os_sock, info->family, info->type, info->protocol);
    if (info->local) {
        sa_de_os(s->local_addr, info->local, info->local->sa_family == AF_INET6 ? sizeof(struct sockaddr_in6)
                                             : info->local->sa_family == AF_UNIX ? sizeof(struct sockaddr_un)
                                                                                  : sizeof(struct sockaddr_in));
        s->local_port_unknown = s->local_interface_unknown = 0;
    }
    if (info->remote) {
        sa_de_os(s->remote_addr, info->remote, info->remote->sa_family == AF_INET6 ? sizeof(struct sockaddr_in6)
                                               : info->remote->sa_family == AF_UNIX ? sizeof(struct sockaddr_un)
                                                                                     : sizeof(struct sockaddr_in));
        s->remote_addr_unknown = 0;
    }
    apr_pool_cleanup_register(cont, s, sock_limpa, sock_limpa_filho);
    *apr_sock = s;
    return APR_SUCCESS;
}
