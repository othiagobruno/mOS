/*
 * mOS libSystem — CFFTPStream.h: CFReadStreamCreateWithFTPURL, CFWriteStreamCreateWithFTPURL e
 * CFFTPCreateParsedResourceListing.
 *
 * Os streams seguem o desenho do stream HTTP de cfhttp.c: o app recebe uma ponta de um par do mnet_stream e,
 * no open, um fio faz a sessão FTP (RFC 959) por dois sockets do mnet (controle e dados):
 *   USER/PASS (o usuário e a senha da URL, das propriedades kCFStreamPropertyFTPUserName/Password, ou
 *   "anonymous"), TYPE I, SIZE quando kCFStreamPropertyFTPFetchResourceInfo está ligado (fica em
 *   kCFStreamPropertyFTPResourceSize), REST com kCFStreamPropertyFTPFileTransferOffset, PASV (ou EPSV, RFC 2428),
 *   e RETR — ou LIST quando a URL termina em '/', como no CFNetwork, e o app passa as linhas para
 *   CFFTPCreateParsedResourceListing — ou STOR no stream de escrita. QUIT no fim.
 * O modo ativo (PORT) não existe aqui: kCFStreamPropertyFTPUsePassiveMode = NO é recusado. Proxy FTP não é
 * suportado (as propriedades kCFStreamPropertyFTPProxy* são aceitas antes do open e ignoradas — a conexão é direta).
 * Erro de protocolo: domínio kCFStreamErrorDomainFTP (6) com o código da resposta do servidor; erro de rede no
 * domínio do mnet (POSIX/NetDB), como no CFNetwork.
 *
 * CFFTPCreateParsedResourceListing lê uma linha de listagem no formato do ls -l do Unix ou no do IIS/DOS e devolve
 * o dicionário com kCFFTPResourceName/Type/Mode/Size/Owner/Group/Link/ModDate (as chaves de cfnet_consts.c).
 */
#include "foundation.h"
#include "libc.h"
#include "mnet.h"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
void *objc_autoreleasePoolPush(void);
void objc_autoreleasePoolPop(void *p);
int pthread_create(unsigned long *t, const void *attr, void *(*fn)(void *), void *arg);
int pthread_detach(unsigned long t);
void os_unfair_lock_lock(void *l);
void os_unfair_lock_unlock(void *l);
typedef struct {
    id (*get)(void *ext, id key);
    int (*set)(void *ext, id key, id v);
    void (*release)(void *ext);
} cx_stream_ext_t;
id cx_netstream_new_input(mnet_stream_t *m, void *ext, const cx_stream_ext_t *ops);
id cx_netstream_new_output(mnet_stream_t *m);
char *strpbrk(const char *s, const char *accept);

extern const void *kCFStreamPropertyFTPUserName, *kCFStreamPropertyFTPPassword, *kCFStreamPropertyFTPUsePassiveMode,
    *kCFStreamPropertyFTPFetchResourceInfo, *kCFStreamPropertyFTPFileTransferOffset, *kCFStreamPropertyFTPResourceSize,
    *kCFStreamPropertyFTPAttemptPersistentConnection, *kCFStreamPropertyFTPProxy, *kCFStreamPropertyFTPProxyHost,
    *kCFStreamPropertyFTPProxyPort, *kCFStreamPropertyFTPProxyUser, *kCFStreamPropertyFTPProxyPassword;
extern const void *kCFFTPResourceMode, *kCFFTPResourceName, *kCFFTPResourceOwner, *kCFFTPResourceGroup,
    *kCFFTPResourceLink, *kCFFTPResourceSize, *kCFFTPResourceType, *kCFFTPResourceModDate;

enum { SD_FTP = 6 };
static id cls(const char *n) { return (id)cx_class_named(n); }
static int str_eq(id a, const void *b) { return a && b && (a == (id)b || MSG(BOOL, a, "isEqual:", (id)b)); }
static char *dupc(const char *s) { size_t n = s ? strlen(s) : 0; char *d = malloc(n + 1); if (d) { if (s) memcpy(d, s, n); d[n] = 0; } return d; }
static char *dup_obj(id s) { return s && cx_is_str(s) ? dupc(cx_cstr(s)) : 0; }

/* ================================================================ sessão */
typedef struct {
    unsigned lock;
    int refs, started, upload;
    volatile int cancel;
    char *host, *path, *user, *pass;
    int port;
    long long offset, size;
    int fetch_info, passive, persistent;
    mnet_stream_t *app;        /* a ponta que o fio usa: w (download) ou r (upload) do par */
} ftp_t;

static void ftp_unref(ftp_t *f) {
    os_unfair_lock_lock(&f->lock);
    int last = --f->refs == 0;
    os_unfair_lock_unlock(&f->lock);
    if (!last) return;
    free(f->host); free(f->path); free(f->user); free(f->pass);
    free(f);
}

typedef struct { mnet_stream_t *r, *w; char buf[1024]; size_t n, p; } ctl_t;
static int ctl_getc(ctl_t *c) {
    if (c->p == c->n) {
        long k = mnet_stream_read(c->r, (u8 *)c->buf, sizeof c->buf);
        if (k <= 0) return -1;
        c->n = (size_t)k; c->p = 0;
    }
    return (u8)c->buf[c->p++];
}
static int ctl_line(ctl_t *c, char *out, size_t cap) {
    size_t n = 0;
    for (;;) {
        int ch = ctl_getc(c);
        if (ch < 0) return -1;
        if (ch == '\n') break;
        if (ch != '\r' && n + 1 < cap) out[n++] = (char)ch;
    }
    out[n] = 0;
    return (int)n;
}
/* resposta (multilinha "123-...\r\n123 ...") -> código; o texto da última linha em msg */
static int ctl_reply(ctl_t *c, char *msg, size_t cap) {
    char line[1024];
    if (ctl_line(c, line, sizeof line) < 0) return -1;
    if (strlen(line) < 3) return -1;
    int code = (line[0] - '0') * 100 + (line[1] - '0') * 10 + (line[2] - '0');
    if (line[3] == '-') {
        char end[5] = {line[0], line[1], line[2], ' ', 0};
        do { if (ctl_line(c, line, sizeof line) < 0) return -1; } while (strncmp(line, end, 4));
    }
    if (msg) { snprintf(msg, cap, "%s", line); }
    return code;
}
static int ctl_cmd(ctl_t *c, const char *cmd, const char *arg, char *msg, size_t cap) {
    char b[1200];
    int n = arg ? snprintf(b, sizeof b, "%s %s\r\n", cmd, arg) : snprintf(b, sizeof b, "%s\r\n", cmd);
    if (n <= 0 || mnet_stream_write(c->w, (const u8 *)b, (size_t)n) != n) return -1;
    return ctl_reply(c, msg, cap);
}
/* 227 Entering Passive Mode (h1,h2,h3,h4,p1,p2) / 229 Entering Extended Passive Mode (|||port|) */
static int pasv_port(const char *msg, int ext) {
    const char *p = ext ? strstr(msg, "|||") : strchr(msg, '(');
    if (!p) { if (ext) return -1; p = msg + 4; while (*p && (*p < '0' || *p > '9')) p++; }
    else p += ext ? 3 : 1;
    if (ext) return (int)strtol(p, 0, 10);
    long v[6];
    for (int i = 0; i < 6; i++) {
        char *e;
        v[i] = strtol(p, &e, 10);
        if (e == p) return -1;
        p = *e == ',' ? e + 1 : e;
    }
    return (int)(v[4] * 256 + v[5]);
}

static void *ftp_thread(void *arg) {
    ftp_t *f = arg;
    void *pool = objc_autoreleasePoolPush();
    ctl_t c;
    memset(&c, 0, sizeof c);
    mnet_stream_t *dr = 0, *dw = 0;
    char msg[512] = "";
    int dom = SD_FTP;
    long code = 0;
    if (mnet_stream_socket(cx_mnet_io(), f->host, f->port, &c.r, &c.w)) { dom = MNET_SD_POSIX; code = 61; goto fail; }
    mnet_stream_open(c.r); mnet_stream_open(c.w);
    int r = ctl_reply(&c, msg, sizeof msg);
    if (r != 220) goto proto;
    r = ctl_cmd(&c, "USER", f->user ? f->user : "anonymous", msg, sizeof msg);
    if (r == 331 || r == 332) r = ctl_cmd(&c, "PASS", f->pass ? f->pass : "anonymous@", msg, sizeof msg);
    if (r != 230 && r != 202) goto proto;
    if ((r = ctl_cmd(&c, "TYPE", "I", msg, sizeof msg)) != 200) goto proto;
    int listing = !f->upload && f->path[0] && f->path[strlen(f->path) - 1] == '/';
    if (f->fetch_info && !listing && !f->upload) {
        if (ctl_cmd(&c, "SIZE", f->path, msg, sizeof msg) == 213) {
            long long sz = strtoll(msg + 4, 0, 10);
            os_unfair_lock_lock(&f->lock); f->size = sz; os_unfair_lock_unlock(&f->lock);
        }
    }
    if (f->offset > 0) {
        char o[32];
        snprintf(o, sizeof o, "%lld", f->offset);
        if ((r = ctl_cmd(&c, "REST", o, msg, sizeof msg)) != 350) goto proto;
    }
    int dport = -1;
    r = ctl_cmd(&c, "EPSV", 0, msg, sizeof msg);
    if (r == 229) dport = pasv_port(msg, 1);
    else if ((r = ctl_cmd(&c, "PASV", 0, msg, sizeof msg)) == 227) dport = pasv_port(msg, 0);
    if (dport <= 0 || dport > 65535) goto proto;
    if (mnet_stream_socket(cx_mnet_io(), f->host, dport, &dr, &dw)) { dom = MNET_SD_POSIX; code = 61; goto fail; }
    mnet_stream_open(dr); mnet_stream_open(dw);
    r = ctl_cmd(&c, f->upload ? "STOR" : listing ? "LIST" : "RETR", f->path, msg, sizeof msg);
    if (r != 150 && r != 125) goto proto;
    u8 buf[16384];
    if (f->upload) {
        /* o app escreve na ponta dele; aqui lê do par e manda pelo socket de dados */
        for (long k; !f->cancel && (k = mnet_stream_read(f->app, buf, sizeof buf)) > 0;)
            if (mnet_stream_write(dw, buf, (size_t)k) != k) { dom = MNET_SD_POSIX; code = 32; goto fail; }   /* EPIPE */
        mnet_stream_close(dw);
    } else {
        for (long k; !f->cancel && (k = mnet_stream_read(dr, buf, sizeof buf)) > 0;) {
            if (mnet_stream_peer_gone(f->app)) { f->cancel = 1; break; }
            if (mnet_stream_write(f->app, buf, (size_t)k) != k) { f->cancel = 1; break; }
        }
    }
    mnet_stream_close(dr);
    if (!f->cancel) {
        r = ctl_reply(&c, msg, sizeof msg);
        if (r != 226 && r != 250) goto proto;
    }
    ctl_cmd(&c, "QUIT", 0, msg, sizeof msg);
    goto done;
proto:
    code = r > 0 ? r : 0;
    if (r < 0) { dom = MNET_SD_POSIX; code = 54; }   /* ECONNRESET: o controle caiu */
fail:
    if (!f->cancel) {
        if (f->upload) mnet_stream_fail(f->app, dom, code, msg);
        else if (!mnet_stream_peer_gone(f->app)) mnet_stream_fail_peer(f->app, dom, code, msg);
    }
done:
    if (dr) mnet_stream_free(dr);
    if (dw) mnet_stream_free(dw);
    if (c.r) { mnet_stream_close(c.r); mnet_stream_free(c.r); }
    if (c.w) { mnet_stream_close(c.w); mnet_stream_free(c.w); }
    if (!f->upload) mnet_stream_close(f->app);   /* fim dos dados: o leitor chega ao fim */
    objc_autoreleasePoolPop(pool);
    ftp_unref(f);
    return 0;
}
static void ftp_open(void *ctx, mnet_stream_t *s) {
    (void)s;
    ftp_t *f = ctx;
    os_unfair_lock_lock(&f->lock);
    int go = !f->started;
    f->started = 1;
    if (go) f->refs++;
    os_unfair_lock_unlock(&f->lock);
    if (!go) return;
    if (!f->upload) mnet_stream_open(f->app);
    unsigned long t;
    if (pthread_create(&t, 0, ftp_thread, f)) {
        if (f->upload) mnet_stream_fail(f->app, MNET_SD_POSIX, 35, "sem fio");
        else { mnet_stream_fail_peer(f->app, MNET_SD_POSIX, 35, "sem fio"); mnet_stream_close(f->app); }
        ftp_unref(f);
        return;
    }
    pthread_detach(t);
}
static id num_ll(long long v) { return MSG(id, cls("NSNumber"), "numberWithLongLong:", v); }
static id num_b(int v) { return MSG(id, cls("NSNumber"), "numberWithBool:", (BOOL)(v != 0)); }
static id ftp_get(void *ext, id key) {
    ftp_t *f = ext;
    if (str_eq(key, kCFStreamPropertyFTPResourceSize)) {
        os_unfair_lock_lock(&f->lock); long long s = f->size; os_unfair_lock_unlock(&f->lock);
        return s >= 0 ? num_ll(s) : 0;
    }
    if (str_eq(key, kCFStreamPropertyFTPFileTransferOffset)) return num_ll(f->offset);
    if (str_eq(key, kCFStreamPropertyFTPUsePassiveMode)) return num_b(f->passive);
    if (str_eq(key, kCFStreamPropertyFTPFetchResourceInfo)) return num_b(f->fetch_info);
    if (str_eq(key, kCFStreamPropertyFTPAttemptPersistentConnection)) return num_b(f->persistent);
    if (str_eq(key, kCFStreamPropertyFTPUserName)) return f->user ? objc_autorelease(cx_str(f->user)) : 0;
    return 0;
}
static long long llv(id v) { return v && MSG(BOOL, v, "respondsToSelector:", sel_registerName("longLongValue")) ? MSG0(long long, v, "longLongValue") : 0; }
static int bv(id v) { return v && MSG(BOOL, v, "respondsToSelector:", sel_registerName("boolValue")) && MSG0(BOOL, v, "boolValue"); }
static int ftp_set(void *ext, id key, id v) {
    ftp_t *f = ext;
    os_unfair_lock_lock(&f->lock);
    int before = !f->started, r = -1;
    os_unfair_lock_unlock(&f->lock);
    if (str_eq(key, kCFStreamPropertyFTPUserName)) { if (before) { free(f->user); f->user = dup_obj(v); } r = before; }
    else if (str_eq(key, kCFStreamPropertyFTPPassword)) { if (before) { free(f->pass); f->pass = dup_obj(v); } r = before; }
    else if (str_eq(key, kCFStreamPropertyFTPFileTransferOffset)) { if (before) f->offset = llv(v); r = before; }
    else if (str_eq(key, kCFStreamPropertyFTPFetchResourceInfo)) { if (before) f->fetch_info = bv(v); r = before; }
    else if (str_eq(key, kCFStreamPropertyFTPAttemptPersistentConnection)) { if (before) f->persistent = bv(v); r = before; }
    else if (str_eq(key, kCFStreamPropertyFTPUsePassiveMode)) r = before && bv(v);   /* só passivo (topo do arquivo) */
    else if (str_eq(key, kCFStreamPropertyFTPProxy) || str_eq(key, kCFStreamPropertyFTPProxyHost) ||
             str_eq(key, kCFStreamPropertyFTPProxyPort) || str_eq(key, kCFStreamPropertyFTPProxyUser) ||
             str_eq(key, kCFStreamPropertyFTPProxyPassword)) r = before;
    else if (str_eq(key, kCFStreamPropertyFTPResourceSize)) r = 0;
    return r;
}
static void ftp_release(void *ext) { ftp_t *f = ext; f->cancel = 1; ftp_unref(f); }
static const cx_stream_ext_t ftp_ops = {ftp_get, ftp_set, ftp_release};

static ftp_t *ftp_new(id url, int upload) {
    if (!url) return 0;
    id scheme = MSG0(id, url, "scheme");
    if (!scheme || strcasecmp(cx_cstr(scheme), "ftp")) return 0;
    id host = MSG0(id, url, "host");
    if (!host || !MSG0(u64, host, "length")) return 0;
    ftp_t *f = calloc(1, sizeof *f);
    if (!f) return 0;
    f->refs = 1; f->upload = upload; f->passive = 1; f->persistent = 1; f->size = -1;
    f->host = dup_obj(host);
    id port = MSG0(id, url, "port");
    f->port = port ? MSG0(int, port, "intValue") : 21;
    f->user = dup_obj(MSG0(id, url, "user"));
    f->pass = dup_obj(MSG0(id, url, "password"));
    /* o caminho sem o '/' da raiz da URL (relativo ao diretório de login), mantendo a barra do fim */
    id abs = MSG0(id, url, "absoluteString");
    const char *a = abs ? cx_cstr(abs) : "";
    const char *p = strstr(a, "://");
    p = p ? strchr(p + 3, '/') : 0;
    id raw = p ? cx_str(p + 1) : 0;
    id path = raw ? MSG0(id, raw, "stringByRemovingPercentEncoding") : 0;
    f->path = path ? dup_obj(path) : dupc("");
    if (raw) objc_release(raw);
    if (f->path) { char *q = strpbrk(f->path, ";?#"); if (q) *q = 0; }
    return f;
}
id CFReadStreamCreateWithFTPURL(void *alloc, id url) {
    (void)alloc;
    ftp_t *f = ftp_new(url, 0);
    mnet_stream_t *r = 0, *w = 0;
    if (!f) return 0;
    if (mnet_stream_pair(256 * 1024, &r, &w)) { ftp_unref(f); return 0; }
    f->app = w;
    mnet_stream_set_on_open(r, ftp_open, f);
    return cx_netstream_new_input(r, f, &ftp_ops);
}
id CFWriteStreamCreateWithFTPURL(void *alloc, id url) {
    (void)alloc;
    ftp_t *f = ftp_new(url, 1);
    mnet_stream_t *r = 0, *w = 0;
    if (!f) return 0;
    if (mnet_stream_pair(256 * 1024, &r, &w)) { ftp_unref(f); return 0; }
    f->app = r;
    mnet_stream_open(r);
    mnet_stream_set_on_open(w, ftp_open, f);
    /* o stream de escrita não tem propriedades próprias no núcleo: as do FTP ficam com o padrão
     * (anônimo, passivo, sem deslocamento) ou com usuário e senha da URL */
    return cx_netstream_new_output(w);
}

/* ================================================================ listagem */
static const char *const MONTHS[] = {"jan", "feb", "mar", "apr", "may", "jun", "jul", "aug", "sep", "oct", "nov", "dec"};
static int month_of(const char *s) {
    for (int i = 0; i < 12; i++)
        if ((s[0] | 32) == MONTHS[i][0] && (s[1] | 32) == MONTHS[i][1] && (s[2] | 32) == MONTHS[i][2]) return i;
    return -1;
}
/* dias desde 1970-01-01 (calendário gregoriano proléptico) */
static long long days_civil(long long y, unsigned m, unsigned d) {
    y -= m <= 2;
    long long era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (long long)doe - 719468;
}
static void year_now(int *y, int *m) {
    long long t = time(0), days = t / 86400;
    long long z = days + 719468, era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned doe = (unsigned)(z - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    unsigned mm = mp + (mp < 10 ? 3 : -9);
    *y = (int)(yoe + era * 400 + (mm <= 2)); *m = (int)mm;
}
static id date_of(long long secs) {
    /* hora local do servidor: tratada como a do fuso do sistema (o ls -l não traz o fuso) */
    id tz = MSG0(id, cls("NSTimeZone"), "localTimeZone");
    long off = tz ? MSG0(long, tz, "secondsFromGMT") : 0;
    return MSG(id, cls("NSDate"), "dateWithTimeIntervalSince1970:", (double)(secs - off));
}
static const char *skip_ws(const char *p, const char *e) { while (p < e && (*p == ' ' || *p == '\t')) p++; return p; }
static const char *tok(const char *p, const char *e, const char **ts, size_t *tn) {
    p = skip_ws(p, e);
    *ts = p;
    while (p < e && *p != ' ' && *p != '\t') p++;
    *tn = (size_t)(p - *ts);
    return p;
}
static void put(id d, const void *k, id v) { if (v) MSG(void, d, "setObject:forKey:", v, (id)k); }
static id str_n(const char *s, size_t n) { id o = cx_str_n(s, n); return o ? objc_autorelease(o) : 0; }

/* drwxr-xr-x  2 dono grupo 4096 Jan  1 12:34 nome [-> destino] */
static id parse_unix(const char *p, const char *e) {
    const char *t; size_t n;
    p = tok(p, e, &t, &n);
    if (n < 10) return 0;
    int type;
    switch (t[0]) {
    case 'd': type = 4; break; case '-': type = 8; break; case 'l': type = 10; break; case 'c': type = 2; break;
    case 'b': type = 6; break; case 'p': type = 1; break; case 's': type = 12; break; default: return 0;
    }
    int mode = 0;
    static const char rwx[] = "rwxrwxrwx";
    for (int i = 0; i < 9; i++) {
        char ch = t[1 + i];
        if (ch == rwx[i] || (i % 3 == 2 && (ch == 's' || ch == 't'))) mode |= 1 << (8 - i);
        if (i == 2 && (ch == 's' || ch == 'S')) mode |= 04000;
        if (i == 5 && (ch == 's' || ch == 'S')) mode |= 02000;
        if (i == 8 && (ch == 't' || ch == 'T')) mode |= 01000;
    }
    /* campos até a data: [links] dono [grupo] tamanho (alguns servidores omitem links ou grupo) */
    const char *f[6]; size_t fl[6]; int nf = 0;
    const char *q = p;
    int mon = -1;
    while (nf < 6) {
        const char *ts; size_t tn;
        const char *nq = tok(q, e, &ts, &tn);
        if (!tn) return 0;
        if (tn == 3 && (mon = month_of(ts)) >= 0 && nf >= 2) { q = nq; break; }
        f[nf] = ts; fl[nf] = tn; nf++;
        q = nq;
    }
    if (mon < 0 || nf < 2) return 0;
    const char *ds, *ys; size_t dn, yn;
    q = tok(q, e, &ds, &dn);
    q = tok(q, e, &ys, &yn);
    if (!dn || !yn) return 0;
    int day = (int)strtol(ds, 0, 10), year, hh = 0, mm = 0;
    if (memchr(ys, ':', yn)) {
        int ny, nm;
        year_now(&ny, &nm);
        hh = (int)strtol(ys, 0, 10); mm = (int)strtol(memchr(ys, ':', yn) + 1, 0, 10);
        year = ny - (mon + 1 > nm + 1 ? 1 : 0);   /* sem ano: os últimos 6 meses; mês adiante = ano passado */
    } else year = (int)strtol(ys, 0, 10);
    q = q < e && (*q == ' ' || *q == '\t') ? q + 1 : q;
    if (q >= e) return 0;
    const char *name = q, *ne = e, *link = 0;
    if (type == 10) {
        for (const char *a = name; a + 4 <= e; a++) if (!memcmp(a, " -> ", 4)) { ne = a; link = a + 4; break; }
    }
    id d = MSG0(id, cls("NSMutableDictionary"), "dictionary");
    put(d, kCFFTPResourceName, str_n(name, (size_t)(ne - name)));
    if (link) put(d, kCFFTPResourceLink, str_n(link, (size_t)(e - link)));
    put(d, kCFFTPResourceType, MSG(id, cls("NSNumber"), "numberWithInt:", type));
    put(d, kCFFTPResourceMode, MSG(id, cls("NSNumber"), "numberWithInt:", mode));
    const char *sz = f[nf - 1];
    put(d, kCFFTPResourceSize, num_ll(strtoll(sz, 0, 10)));
    /* com 4+ campos: links dono grupo tamanho; com 3: dono grupo tamanho ou links dono tamanho */
    int owner = nf >= 4 ? 1 : (nf == 3 && (f[0][0] < '0' || f[0][0] > '9')) ? 0 : 1;
    if (owner < nf - 1) put(d, kCFFTPResourceOwner, str_n(f[owner], fl[owner]));
    if (owner + 1 < nf - 1) put(d, kCFFTPResourceGroup, str_n(f[owner + 1], fl[owner + 1]));
    long long secs = days_civil(year, (unsigned)mon + 1, (unsigned)day) * 86400 + hh * 3600 + mm * 60;
    put(d, kCFFTPResourceModDate, date_of(secs));
    return d;
}
/* 01-31-24  09:15PM  <DIR>  nome   |   01-31-24  09:15PM  1234 nome */
static id parse_dos(const char *p, const char *e) {
    const char *ds, *ts, *ss; size_t dn, tn, sn;
    p = tok(p, e, &ds, &dn);
    p = tok(p, e, &ts, &tn);
    p = tok(p, e, &ss, &sn);
    if (dn < 8 || !tn || !sn || ds[2] != '-' || ds[5] != '-') return 0;
    int mon = (int)strtol(ds, 0, 10), day = (int)strtol(ds + 3, 0, 10), year = (int)strtol(ds + 6, 0, 10);
    if (year < 100) year += year < 70 ? 2000 : 1900;
    int hh = (int)strtol(ts, 0, 10), mm = memchr(ts, ':', tn) ? (int)strtol(memchr(ts, ':', tn) + 1, 0, 10) : 0;
    if (tn >= 2 && (ts[tn - 2] | 32) == 'p' && hh < 12) hh += 12;
    if (tn >= 2 && (ts[tn - 2] | 32) == 'a' && hh == 12) hh = 0;
    p = skip_ws(p, e);
    if (p >= e || mon < 1 || mon > 12) return 0;
    int dir = sn == 5 && !memcmp(ss, "<DIR>", 5);
    id d = MSG0(id, cls("NSMutableDictionary"), "dictionary");
    put(d, kCFFTPResourceName, str_n(p, (size_t)(e - p)));
    put(d, kCFFTPResourceType, MSG(id, cls("NSNumber"), "numberWithInt:", dir ? 4 : 8));
    if (!dir) put(d, kCFFTPResourceSize, num_ll(strtoll(ss, 0, 10)));
    long long secs = days_civil(year, (unsigned)mon, (unsigned)day) * 86400 + hh * 3600 + mm * 60;
    put(d, kCFFTPResourceModDate, date_of(secs));
    return d;
}
/* devolve os bytes consumidos (a linha com o fim), 0 sem linha completa, -1 se a linha não é uma listagem */
long CFFTPCreateParsedResourceListing(void *alloc, const u8 *buffer, long len, id *parsed) {
    (void)alloc;
    if (parsed) *parsed = 0;
    if (!buffer || len <= 0) return 0;
    const char *b = (const char *)buffer;
    const char *nl = memchr(b, '\n', (size_t)len);
    if (!nl) return 0;
    long used = (long)(nl - b) + 1;
    const char *e = nl;
    if (e > b && e[-1] == '\r') e--;
    const char *p = skip_ws(b, e);
    if (p == e || (e - p >= 5 && !strncmp(p, "total", 5))) return used;   /* linha vazia ou "total N": sem item */
    id d = (*p >= '0' && *p <= '9') ? parse_dos(p, e) : parse_unix(p, e);
    if (!d) return -1;
    if (parsed) *parsed = MSG0(id, d, "copy");
    return used;
}
