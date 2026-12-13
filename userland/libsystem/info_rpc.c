/*
 * mOS libSystem — ONC RPC (<rpc/auth.h>, <rpc/auth_unix.h>, <rpc/clnt.h>): autenticação AUTH_NONE e AUTH_UNIX
 * (credencial codificada em XDR, info_xdr.c), _null_auth, rpc_createerr e as mensagens de clnt_sperrno/clnt_sperror.
 * Os transportes (clnttcp/clntudp/svc*) e o portmapper não estão aqui: o mOS não roda portmap/rpcbind.
 */
#include "sys.h"

typedef int bool_t;
typedef struct xdr_s XDR;
enum { XDR_ENCODE = 0, XDR_DECODE = 1, XDR_FREE = 2 };
struct xdr_ops;
struct xdr_s { int x_op; const struct xdr_ops *x_ops; char *x_public; void *x_private; char *x_base; unsigned x_handy; };
struct xdr_ops {
    bool_t (*x_getlong)(XDR *, int *);
    bool_t (*x_putlong)(XDR *, const int *);
    bool_t (*x_getbytes)(XDR *, char *, unsigned);
    bool_t (*x_putbytes)(XDR *, const char *, unsigned);
    unsigned (*x_getpostn)(XDR *);
    bool_t (*x_setpostn)(XDR *, unsigned);
    i32 *(*x_inline)(XDR *, unsigned);
    void (*x_destroy)(XDR *);
    bool_t (*x_control)(XDR *, int, void *);
};
bool_t xdr_int(XDR *, int *);
bool_t xdr_u_int(XDR *, unsigned *);
bool_t xdr_enum(XDR *, int *);
bool_t xdr_bytes(XDR *, char **, unsigned *, unsigned);
bool_t xdr_opaque(XDR *, char *, unsigned);
bool_t xdr_string(XDR *, char **, unsigned);
bool_t xdr_array(XDR *, char **, unsigned *, unsigned, unsigned, bool_t (*)(XDR *, void *, unsigned));
void xdrmem_create(XDR *, char *, unsigned, int);

void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
size_t strlen(const char *s);
int snprintf(char *b, size_t n, const char *fmt, ...);
int fprintf(void *f, const char *fmt, ...);
extern void *__stderrp;
const char *strerror(int e);
long time(long *t);
int gethostname(char *b, size_t n);
u32 getuid(void);
u32 getgid(void);
int getgroups(int n, u32 *g);

#define MAX_AUTH_BYTES 400
#define MAX_MACHINE_NAME 255
#define NGRPS 16

/* ================================================================ estruturas do SDK (LP64) */
struct opaque_auth { int oa_flavor; char *oa_base; unsigned oa_length; };
typedef union { struct { u32 high, low; } key; char c[8]; } des_block;
typedef struct auth_s AUTH;
struct auth_ops {
    void (*ah_nextverf)(AUTH *);
    int (*ah_marshal)(AUTH *, XDR *);
    int (*ah_validate)(AUTH *, struct opaque_auth *);
    int (*ah_refresh)(AUTH *);
    void (*ah_destroy)(AUTH *);
};
struct auth_s { struct opaque_auth ah_cred, ah_verf; des_block ah_key; const struct auth_ops *ah_ops; char *ah_private; };
struct authunix_parms { unsigned aup_time; char *aup_machname; int aup_uid, aup_gid; unsigned aup_len; int *aup_gids; };
struct rpc_err { int re_status; union { int RE_errno; int RE_why; struct { u32 low, high; } RE_vers; struct { i32 s1, s2; } RE_lb; } ru; };
struct rpc_createerr_ { int cf_stat; struct rpc_err cf_error; };
typedef struct client_s CLIENT;
struct clnt_ops {
    int (*cl_call)(CLIENT *, u32, void *, void *, void *, void *, long, long);   /* timeval por valor: 2 longs */
    void (*cl_abort)(CLIENT *);
    void (*cl_geterr)(CLIENT *, struct rpc_err *);
    bool_t (*cl_freeres)(CLIENT *, void *, void *);
    void (*cl_destroy)(CLIENT *);
    bool_t (*cl_control)(CLIENT *, unsigned, void *);
};
struct client_s { AUTH *cl_auth; const struct clnt_ops *cl_ops; char *cl_private; };

struct opaque_auth _null_auth;
struct rpc_createerr_ rpc_createerr;

/* ================================================================ XDR dos tipos de autenticação */
bool_t xdr_opaque_auth(XDR *x, struct opaque_auth *a) {
    return xdr_enum(x, &a->oa_flavor) && xdr_bytes(x, &a->oa_base, &a->oa_length, MAX_AUTH_BYTES);
}
bool_t xdr_des_block(XDR *x, des_block *b) { return xdr_opaque(x, b->c, 8); }
static bool_t xdr_int_cb(XDR *x, void *p, unsigned n) { (void)n; return xdr_int(x, p); }
bool_t xdr_authunix_parms(XDR *x, struct authunix_parms *p) {
    return xdr_u_int(x, &p->aup_time) && xdr_string(x, &p->aup_machname, MAX_MACHINE_NAME) &&
           xdr_int(x, &p->aup_uid) && xdr_int(x, &p->aup_gid) &&
           xdr_array(x, (char **)&p->aup_gids, &p->aup_len, NGRPS, sizeof(int), xdr_int_cb);
}

/* ================================================================ AUTH_NONE: credencial e verificador vazios */
static void none_nextverf(AUTH *a) { (void)a; }
static int none_marshal(AUTH *a, XDR *x) { return xdr_opaque_auth(x, &a->ah_cred) && xdr_opaque_auth(x, &a->ah_verf); }
static int none_validate(AUTH *a, struct opaque_auth *v) { (void)a; (void)v; return 1; }
static int none_refresh(AUTH *a) { (void)a; return 0; }
static void none_destroy(AUTH *a) { (void)a; }   /* o AUTH_NONE é um só, estático, como no libinfo */
static const struct auth_ops ops_none = {none_nextverf, none_marshal, none_validate, none_refresh, none_destroy};
AUTH *authnone_create(void) {
    static AUTH a;
    a.ah_cred = a.ah_verf = _null_auth;
    a.ah_ops = &ops_none;
    return &a;
}

/* ================================================================ AUTH_UNIX (flavor 1) */
typedef struct { char cred[MAX_AUTH_BYTES]; unsigned cred_len; } unix_priv_t;
static void unix_nextverf(AUTH *a) { (void)a; }
static int unix_marshal(AUTH *a, XDR *x) { return xdr_opaque_auth(x, &a->ah_cred) && xdr_opaque_auth(x, &a->ah_verf); }
/* o servidor pode devolver AUTH_SHORT (2): guarda como credencial dali em diante */
static int unix_validate(AUTH *a, struct opaque_auth *v) {
    unix_priv_t *p = (unix_priv_t *)a->ah_private;
    if (v && v->oa_flavor == 2 && v->oa_length <= MAX_AUTH_BYTES) {
        memcpy(p->cred, v->oa_base, v->oa_length);
        a->ah_cred.oa_flavor = 2;
        a->ah_cred.oa_base = p->cred;
        a->ah_cred.oa_length = p->cred_len = v->oa_length;
    }
    return 1;
}
static int unix_refresh(AUTH *a) { (void)a; return 0; }
static void unix_destroy(AUTH *a) { free(a->ah_private); free(a); }
static const struct auth_ops ops_unix = {unix_nextverf, unix_marshal, unix_validate, unix_refresh, unix_destroy};
AUTH *authunix_create(char *machname, int uid, int gid, int len, int *gids) {
    AUTH *a = calloc(1, sizeof *a);
    unix_priv_t *p = calloc(1, sizeof *p);
    if (!a || !p) { free(a); free(p); return 0; }
    struct authunix_parms parms = {(unsigned)time(0), machname, uid, gid, (unsigned)(len < 0 ? 0 : len > NGRPS ? NGRPS : len), gids};
    XDR x;
    xdrmem_create(&x, p->cred, MAX_AUTH_BYTES, XDR_ENCODE);
    if (!xdr_authunix_parms(&x, &parms)) { free(a); free(p); return 0; }
    p->cred_len = x.x_ops->x_getpostn(&x);
    a->ah_cred.oa_flavor = 1;
    a->ah_cred.oa_base = p->cred;
    a->ah_cred.oa_length = p->cred_len;
    a->ah_verf = _null_auth;
    a->ah_ops = &ops_unix;
    a->ah_private = (char *)p;
    return a;
}
AUTH *authunix_create_default(void) {
    char maq[MAX_MACHINE_NAME + 1];
    if (gethostname(maq, sizeof maq) != 0) maq[0] = 0;
    maq[MAX_MACHINE_NAME] = 0;
    u32 g[NGRPS];
    int n = getgroups(NGRPS, g);
    if (n < 0) n = 0;
    int gi[NGRPS];
    for (int i = 0; i < n; i++) gi[i] = (int)g[i];
    return authunix_create(maq, (int)getuid(), (int)getgid(), n, gi);
}

/* ================================================================ mensagens de erro */
static const char *const msgs[] = {
    "RPC: Success", "RPC: Can't encode arguments", "RPC: Can't decode result", "RPC: Unable to send",
    "RPC: Unable to receive", "RPC: Timed out", "RPC: Incompatible versions of RPC", "RPC: Authentication error",
    "RPC: Program unavailable", "RPC: Program/version mismatch", "RPC: Procedure unavailable",
    "RPC: Server can't decode arguments", "RPC: Remote system error", "RPC: Unknown host",
    "RPC: Port mapper failure", "RPC: Program not registered", "RPC: Failed (unspecified error)",
    "RPC: Unknown protocol",
};
char *clnt_sperrno(int stat) {
    return (char *)(stat >= 0 && stat < (int)(sizeof msgs / sizeof *msgs) ? msgs[stat] : "RPC: (unknown error code)");
}
void clnt_perrno(int stat) { fprintf(__stderrp, "%s\n", clnt_sperrno(stat)); }
static const char *const motivos_auth[] = {
    "Authentication OK", "Invalid client credential", "Server rejected credential", "Invalid client verifier",
    "Server rejected verifier", "Client credential too weak", "Invalid server verifier", "Failed (unspecified error)",
};
/* "<s>: <mensagem>; <detalhe>" com o rpc_err do cliente */
char *clnt_sperror(CLIENT *c, char *s) {
    static char b[512];
    struct rpc_err e = {0, {0}};
    if (c && c->cl_ops && c->cl_ops->cl_geterr) c->cl_ops->cl_geterr(c, &e);
    int n = snprintf(b, sizeof b, "%s: %s", s ? s : "", clnt_sperrno(e.re_status));
    switch (e.re_status) {
    case 3: case 4: case 12:   /* CANTSEND, CANTRECV, SYSTEMERROR: o errno */
        snprintf(b + n, sizeof b - (size_t)n, "; errno = %s", strerror(e.ru.RE_errno));
        break;
    case 6: case 9:            /* VERSMISMATCH, PROGVERSMISMATCH */
        snprintf(b + n, sizeof b - (size_t)n, "; low version = %u, high version = %u", e.ru.RE_vers.low, e.ru.RE_vers.high);
        break;
    case 7: {                  /* AUTHERROR */
        int w = e.ru.RE_why;
        snprintf(b + n, sizeof b - (size_t)n, "; why = %s", w >= 0 && w < 8 ? motivos_auth[w] : "(unknown authentication error)");
        break;
    }
    case 0: case 1: case 2: case 5: case 8: case 10: case 11: case 13: case 14: case 15: case 17:
        break;
    default:
        snprintf(b + n, sizeof b - (size_t)n, "; s1 = %d, s2 = %d", e.ru.RE_lb.s1, e.ru.RE_lb.s2);
    }
    return b;
}
void clnt_perror(CLIENT *c, char *s) { fprintf(__stderrp, "%s\n", clnt_sperror(c, s)); }
