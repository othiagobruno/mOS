/*
 * mOS libSystem — XDR (RFC 4506, <rpc/xdr.h> do macOS): fluxos em memória (xdrmem), em FILE (xdrstdio) e de
 * registros sobre uma função de leitura/escrita (xdrrec, o enquadramento do RPC sobre TCP), e os filtros dos tipos.
 * Código próprio. O layout de XDR e de xdr_ops é o do SDK (LP64: x_getlong/x_putlong com int *), porque as macros
 * XDR_GETLONG/XDR_PUTBYTES... chamam as operações direto pela tabela.
 * Unidade do XDR: 4 bytes em big-endian; opacos e strings completam com zeros até múltiplo de 4.
 */
#include "sys.h"

typedef int bool_t;
typedef int enum_t;
enum xdr_op { XDR_ENCODE = 0, XDR_DECODE = 1, XDR_FREE = 2 };
typedef struct xdr_s XDR;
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
struct xdr_s {
    enum xdr_op x_op;
    const struct xdr_ops *x_ops;
    char *x_public;
    void *x_private;
    char *x_base;
    unsigned x_handy;
};
typedef bool_t (*xdrproc_t)(XDR *, void *, unsigned);
struct xdr_discrim { int value; xdrproc_t proc; };
struct netobj { unsigned n_len; char *n_bytes; };

void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void *realloc(void *p, size_t n);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);
size_t strlen(const char *s);
size_t fread(void *p, size_t s, size_t n, void *f);
size_t fwrite(const void *p, size_t s, size_t n, void *f);
long ftell(void *f);
int fseek(void *f, long o, int w);
int fflush(void *f);

static u32 be32(u32 v) { return __builtin_bswap32(v); }
#define UNIDADE 4u
static unsigned arred(unsigned n) { return (n + 3u) & ~3u; }

/* ================================================================ xdrmem: buffer em memória */
static bool_t mem_getlong(XDR *x, int *v) {
    if (x->x_handy < 4) return 0;
    u32 t; memcpy(&t, x->x_private, 4);
    *v = (int)be32(t);
    x->x_private = (char *)x->x_private + 4; x->x_handy -= 4;
    return 1;
}
static bool_t mem_putlong(XDR *x, const int *v) {
    if (x->x_handy < 4) return 0;
    u32 t = be32((u32)*v);
    memcpy(x->x_private, &t, 4);
    x->x_private = (char *)x->x_private + 4; x->x_handy -= 4;
    return 1;
}
static bool_t mem_getbytes(XDR *x, char *b, unsigned n) {
    if (x->x_handy < n) return 0;
    memcpy(b, x->x_private, n);
    x->x_private = (char *)x->x_private + n; x->x_handy -= n;
    return 1;
}
static bool_t mem_putbytes(XDR *x, const char *b, unsigned n) {
    if (x->x_handy < n) return 0;
    memcpy(x->x_private, b, n);
    x->x_private = (char *)x->x_private + n; x->x_handy -= n;
    return 1;
}
static unsigned mem_getpos(XDR *x) { return (unsigned)((char *)x->x_private - x->x_base); }
static bool_t mem_setpos(XDR *x, unsigned pos) {
    char *fim = (char *)x->x_private + x->x_handy;
    char *novo = x->x_base + pos;
    if (novo > fim || novo < x->x_base) return 0;
    x->x_private = novo;
    x->x_handy = (unsigned)(fim - novo);
    return 1;
}
static i32 *mem_inline(XDR *x, unsigned n) {
    if (x->x_handy < n || ((unsigned long)x->x_private & 3)) return 0;
    i32 *r = x->x_private;
    x->x_private = (char *)x->x_private + n; x->x_handy -= n;
    return r;
}
static void mem_destroy(XDR *x) { (void)x; }
static bool_t mem_control(XDR *x, int req, void *info) {
    /* XDR_GET_BYTES_AVAIL (1): bytes restantes; o macOS devolve { xc_is_last_record, xc_num_avail } */
    if (req == 1 && info) { ((int *)info)[0] = 1; ((long *)info)[1] = (long)x->x_handy; return 1; }
    return 0;
}
static const struct xdr_ops ops_mem = {mem_getlong, mem_putlong, mem_getbytes, mem_putbytes, mem_getpos, mem_setpos, mem_inline, mem_destroy, mem_control};
void xdrmem_create(XDR *x, char *addr, unsigned size, enum xdr_op op) {
    x->x_op = op;
    x->x_ops = &ops_mem;
    x->x_private = x->x_base = addr;
    x->x_handy = size;
    x->x_public = 0;
}

/* ================================================================ xdrstdio: FILE */
static bool_t sio_getlong(XDR *x, int *v) {
    u32 t;
    if (fread(&t, 4, 1, x->x_private) != 1) return 0;
    *v = (int)be32(t);
    return 1;
}
static bool_t sio_putlong(XDR *x, const int *v) { u32 t = be32((u32)*v); return fwrite(&t, 4, 1, x->x_private) == 1; }
static bool_t sio_getbytes(XDR *x, char *b, unsigned n) { return n == 0 || fread(b, n, 1, x->x_private) == 1; }
static bool_t sio_putbytes(XDR *x, const char *b, unsigned n) { return n == 0 || fwrite(b, n, 1, x->x_private) == 1; }
static unsigned sio_getpos(XDR *x) { return (unsigned)ftell(x->x_private); }
static bool_t sio_setpos(XDR *x, unsigned p) { return fseek(x->x_private, (long)p, 0) == 0; }
static i32 *sio_inline(XDR *x, unsigned n) { (void)x; (void)n; return 0; }   /* sem buffer contíguo: o chamador usa a rota lenta */
static void sio_destroy(XDR *x) { fflush(x->x_private); }
static bool_t sio_control(XDR *x, int r, void *i) { (void)x; (void)r; (void)i; return 0; }
static const struct xdr_ops ops_sio = {sio_getlong, sio_putlong, sio_getbytes, sio_putbytes, sio_getpos, sio_setpos, sio_inline, sio_destroy, sio_control};
void xdrstdio_create(XDR *x, void *file, enum xdr_op op) {
    x->x_op = op;
    x->x_ops = &ops_sio;
    x->x_private = file;
    x->x_handy = 0;
    x->x_base = 0;
}

/* ================================================================ xdrrec: registros (marcador de 4 bytes: bit 31 =
 * último fragmento, bits 0-30 = tamanho do fragmento) sobre readit/writeit(handle, buf, n) */
typedef struct {
    void *h;
    int (*ler)(void *, void *, int);
    int (*escrever)(void *, void *, int);
    char *sbuf; unsigned scap, sn;     /* saída: o fragmento em montagem (sem o marcador) */
    char *rbuf; unsigned rcap, rpos, rlen;   /* entrada: bytes já lidos do transporte */
    unsigned frag_resta;               /* bytes que faltam no fragmento corrente */
    int ultimo;                        /* o fragmento corrente é o último do registro */
    unsigned pos;                      /* posição lógica, para x_getpostn */
} rec_t;
static int rec_flush(rec_t *r, int ultimo) {
    u32 m = be32((ultimo ? 0x80000000u : 0) | r->sn);
    char *b = malloc(r->sn + 4);
    if (!b) return 0;
    memcpy(b, &m, 4);
    memcpy(b + 4, r->sbuf, r->sn);
    int n = (int)r->sn + 4, ok = r->escrever(r->h, b, n) == n;
    free(b);
    r->sn = 0;
    return ok;
}
static int rec_enche(rec_t *r) {
    int n = r->ler(r->h, r->rbuf, (int)r->rcap);
    if (n <= 0) return 0;
    r->rpos = 0; r->rlen = (unsigned)n;
    return 1;
}
static int rec_bruto(rec_t *r, char *b, unsigned n) {
    while (n) {
        if (r->rpos == r->rlen && !rec_enche(r)) return 0;
        unsigned k = r->rlen - r->rpos < n ? r->rlen - r->rpos : n;
        memcpy(b, r->rbuf + r->rpos, k);
        r->rpos += k; b += k; n -= k;
    }
    return 1;
}
static int rec_proximo_frag(rec_t *r) {
    u32 m;
    if (!rec_bruto(r, (char *)&m, 4)) return 0;
    m = be32(m);
    r->ultimo = (m & 0x80000000u) != 0;
    r->frag_resta = m & 0x7fffffffu;
    return 1;
}
static bool_t rec_getbytes(XDR *x, char *b, unsigned n) {
    rec_t *r = x->x_private;
    while (n) {
        if (!r->frag_resta) {
            if (r->ultimo) return 0;   /* fim do registro */
            if (!rec_proximo_frag(r)) return 0;
            continue;
        }
        unsigned k = r->frag_resta < n ? r->frag_resta : n;
        if (!rec_bruto(r, b, k)) return 0;
        r->frag_resta -= k; r->pos += k; b += k; n -= k;
    }
    return 1;
}
static bool_t rec_putbytes(XDR *x, const char *b, unsigned n) {
    rec_t *r = x->x_private;
    while (n) {
        if (r->sn == r->scap && !rec_flush(r, 0)) return 0;
        unsigned k = r->scap - r->sn < n ? r->scap - r->sn : n;
        memcpy(r->sbuf + r->sn, b, k);
        r->sn += k; r->pos += k; b += k; n -= k;
    }
    return 1;
}
static bool_t rec_getlong(XDR *x, int *v) { u32 t; if (!rec_getbytes(x, (char *)&t, 4)) return 0; *v = (int)be32(t); return 1; }
static bool_t rec_putlong(XDR *x, const int *v) { u32 t = be32((u32)*v); return rec_putbytes(x, (const char *)&t, 4); }
static unsigned rec_getpos(XDR *x) { return ((rec_t *)x->x_private)->pos; }
static bool_t rec_setpos(XDR *x, unsigned p) { (void)x; (void)p; return 0; }   /* um fluxo não volta atrás */
static i32 *rec_inline(XDR *x, unsigned n) {
    rec_t *r = x->x_private;
    if (x->x_op == XDR_ENCODE && r->scap - r->sn >= n && !((unsigned long)(r->sbuf + r->sn) & 3)) {
        i32 *p = (i32 *)(r->sbuf + r->sn); r->sn += n; r->pos += n; return p;
    }
    if (x->x_op == XDR_DECODE && r->frag_resta >= n && r->rlen - r->rpos >= n && !((unsigned long)(r->rbuf + r->rpos) & 3)) {
        i32 *p = (i32 *)(r->rbuf + r->rpos); r->rpos += n; r->frag_resta -= n; r->pos += n; return p;
    }
    return 0;
}
static void rec_destroy(XDR *x) { rec_t *r = x->x_private; if (r) { free(r->sbuf); free(r->rbuf); free(r); } x->x_private = 0; }
static bool_t rec_control(XDR *x, int req, void *info) {
    rec_t *r = x->x_private;
    if (req == 1 && info) { ((int *)info)[0] = r->ultimo; ((long *)info)[1] = (long)r->frag_resta; return 1; }
    return 0;
}
static const struct xdr_ops ops_rec = {rec_getlong, rec_putlong, rec_getbytes, rec_putbytes, rec_getpos, rec_setpos, rec_inline, rec_destroy, rec_control};
void xdrrec_create(XDR *x, unsigned sendsize, unsigned recvsize, void *h, int (*ler)(void *, void *, int), int (*esc)(void *, void *, int)) {
    rec_t *r = calloc(1, sizeof *r);
    x->x_ops = &ops_rec;
    x->x_private = r;
    x->x_public = 0;
    x->x_base = 0;
    x->x_handy = 0;
    if (!r) return;
    r->h = h; r->ler = ler; r->escrever = esc;
    r->scap = sendsize < 100 ? 4000 : arred(sendsize);
    r->rcap = recvsize < 100 ? 4000 : arred(recvsize);
    r->sbuf = malloc(r->scap);
    r->rbuf = malloc(r->rcap);
    /* nada lido ainda (frag_resta 0, ultimo 0): o primeiro getbytes lê o marcador do primeiro fragmento */
    if (!r->sbuf || !r->rbuf) { free(r->sbuf); free(r->rbuf); free(r); x->x_private = 0; }
}
bool_t xdrrec_endofrecord(XDR *x, int sendnow) { (void)sendnow; rec_t *r = x->x_private; return r && rec_flush(r, 1); }
/* descarta o resto do registro corrente e posiciona no início do próximo */
bool_t xdrrec_skiprecord(XDR *x) {
    rec_t *r = x->x_private;
    if (!r) return 0;
    for (;;) {
        char lixo[256];
        while (r->frag_resta) { unsigned k = r->frag_resta < sizeof lixo ? r->frag_resta : (unsigned)sizeof lixo; if (!rec_bruto(r, lixo, k)) return 0; r->frag_resta -= k; }
        if (r->ultimo) break;
        if (!rec_proximo_frag(r)) return 0;
    }
    r->ultimo = 0;
    return 1;
}
/* fim do registro corrente (TRUE quando não há mais dados nele) */
bool_t xdrrec_eof(XDR *x) {
    rec_t *r = x->x_private;
    if (!r) return 1;
    while (!r->frag_resta) {
        if (r->ultimo) return 1;
        if (!rec_proximo_frag(r)) return 1;
    }
    return 0;
}
unsigned xdrrec_readbytes(XDR *x, char *b, unsigned n) {
    rec_t *r = x->x_private;
    unsigned feito = 0;
    while (feito < n) {
        if (!r->frag_resta) { if (r->ultimo || !rec_proximo_frag(r)) break; continue; }
        unsigned k = r->frag_resta < n - feito ? r->frag_resta : n - feito;
        if (!rec_bruto(r, b + feito, k)) return feito ? feito : (unsigned)-1;
        r->frag_resta -= k; r->pos += k; feito += k;
    }
    return feito;
}

/* ================================================================ filtros */
#define GET(x, v) (x)->x_ops->x_getlong((x), (v))
#define PUT(x, v) (x)->x_ops->x_putlong((x), (v))
bool_t xdr_int(XDR *x, int *v) {
    switch (x->x_op) { case XDR_ENCODE: return PUT(x, v); case XDR_DECODE: return GET(x, v); default: return 1; }
}
bool_t xdr_u_int(XDR *x, unsigned *v) { return xdr_int(x, (int *)v); }
/* LP64: long do XDR é de 32 bits (int *), como no SDK */
bool_t xdr_long(XDR *x, int *v) { return xdr_int(x, v); }
bool_t xdr_u_long(XDR *x, unsigned *v) { return xdr_int(x, (int *)v); }
bool_t xdr_int32_t(XDR *x, i32 *v) { return xdr_int(x, v); }
bool_t xdr_u_int32_t(XDR *x, u32 *v) { return xdr_int(x, (int *)v); }
bool_t xdr_u_int32(XDR *x, u32 *v) { return xdr_int(x, (int *)v); }
bool_t xdr_enum(XDR *x, enum_t *v) { return xdr_int(x, v); }
bool_t xdr_bool(XDR *x, bool_t *v) {
    int t;
    switch (x->x_op) {
    case XDR_ENCODE: t = *v ? 1 : 0; return PUT(x, &t);
    case XDR_DECODE: if (!GET(x, &t)) return 0; *v = t ? 1 : 0; return 1;
    default: return 1;
    }
}
#define PEQ(nome, T, sinal) \
    bool_t nome(XDR *x, T *v) { \
        int t; \
        switch (x->x_op) { \
        case XDR_ENCODE: t = sinal ? (int)*v : (int)(unsigned)*v; return PUT(x, &t); \
        case XDR_DECODE: if (!GET(x, &t)) return 0; *v = (T)t; return 1; \
        default: return 1; \
        } \
    }
PEQ(xdr_short, short, 1)
PEQ(xdr_u_short, unsigned short, 0)
PEQ(xdr_int16_t, short, 1)
PEQ(xdr_u_int16_t, unsigned short, 0)
PEQ(xdr_char, char, 1)
PEQ(xdr_u_char, unsigned char, 0)
/* hyper: dois inteiros, a metade alta primeiro */
bool_t xdr_int64_t(XDR *x, i64 *v) {
    int a, b;
    switch (x->x_op) {
    case XDR_ENCODE: a = (int)((u64)*v >> 32); b = (int)(u32)*v; return PUT(x, &a) && PUT(x, &b);
    case XDR_DECODE: if (!GET(x, &a) || !GET(x, &b)) return 0; *v = (i64)(((u64)(u32)a << 32) | (u32)b); return 1;
    default: return 1;
    }
}
bool_t xdr_u_int64_t(XDR *x, u64 *v) { return xdr_int64_t(x, (i64 *)v); }
bool_t xdr_hyper(XDR *x, i64 *v) { return xdr_int64_t(x, v); }
bool_t xdr_u_hyper(XDR *x, u64 *v) { return xdr_int64_t(x, (i64 *)v); }
bool_t xdr_longlong_t(XDR *x, i64 *v) { return xdr_int64_t(x, v); }
bool_t xdr_u_longlong_t(XDR *x, u64 *v) { return xdr_int64_t(x, (i64 *)v); }
/* IEEE 754 em big-endian */
bool_t xdr_float(XDR *x, float *v) { return xdr_int(x, (int *)v); }
bool_t xdr_double(XDR *x, double *v) { return xdr_int64_t(x, (i64 *)v); }

bool_t xdr_opaque(XDR *x, char *p, unsigned n) {
    static const char zeros[4] = {0, 0, 0, 0};
    char lixo[4];
    unsigned resto = arred(n) - n;
    if (!n) return 1;
    switch (x->x_op) {
    case XDR_DECODE: return x->x_ops->x_getbytes(x, p, n) && (!resto || x->x_ops->x_getbytes(x, lixo, resto));
    case XDR_ENCODE: return x->x_ops->x_putbytes(x, p, n) && (!resto || x->x_ops->x_putbytes(x, zeros, resto));
    default: return 1;
    }
}
/* opaco de tamanho variável; no DECODE com *pp NULL o buffer é alocado (e liberado no XDR_FREE) */
bool_t xdr_bytes(XDR *x, char **pp, unsigned *np, unsigned max) {
    char *p = *pp;
    if (!xdr_u_int(x, np)) return 0;
    unsigned n = *np;
    if (n > max && x->x_op != XDR_FREE) return 0;
    switch (x->x_op) {
    case XDR_DECODE:
        if (!n) return 1;
        if (!p && !(*pp = p = malloc(n))) return 0;
        return xdr_opaque(x, p, n);
    case XDR_ENCODE: return xdr_opaque(x, p, n);
    default: free(p); *pp = 0; return 1;
    }
}
bool_t xdr_netobj(XDR *x, struct netobj *o) { return xdr_bytes(x, &o->n_bytes, &o->n_len, 1024); }
bool_t xdr_string(XDR *x, char **sp, unsigned max) {
    char *s = *sp;
    unsigned n = 0;
    if (x->x_op == XDR_FREE) { free(s); *sp = 0; return 1; }
    if (x->x_op == XDR_ENCODE) { if (!s) return 0; n = (unsigned)strlen(s); }
    if (!xdr_u_int(x, &n) || n > max) return 0;
    if (x->x_op == XDR_DECODE) {
        if (n + 1 == 0) return 0;
        if (!s && !(*sp = s = malloc(n + 1))) return 0;
        s[n] = 0;
    }
    return xdr_opaque(x, s, n);
}
bool_t xdr_wrapstring(XDR *x, char **sp) { return xdr_string(x, sp, ~0u); }

/* array de tamanho variável: *np elementos de esize bytes, cada um pelo filtro elproc */
bool_t xdr_array(XDR *x, char **ap, unsigned *np, unsigned max, unsigned esize, xdrproc_t elproc) {
    char *a = *ap;
    if (!xdr_u_int(x, np)) return 0;
    unsigned n = *np;
    if ((n > max || (esize && n > ~0u / esize)) && x->x_op != XDR_FREE) return 0;
    if (!a) {
        if (x->x_op == XDR_FREE || !n) return 1;
        if (x->x_op == XDR_ENCODE) return 0;
        if (!(*ap = a = calloc(n, esize))) return 0;
    }
    bool_t ok = 1;
    for (unsigned i = 0; ok && i < n; i++) ok = elproc(x, a + (size_t)i * esize, ~0u);
    if (x->x_op == XDR_FREE) { free(a); *ap = 0; }
    return ok;
}
bool_t xdr_vector(XDR *x, char *base, unsigned n, unsigned esize, xdrproc_t elproc) {
    for (unsigned i = 0; i < n; i++) if (!elproc(x, base + (size_t)i * esize, ~0u)) return 0;
    return 1;
}
/* ponteiro que nunca é NULL */
bool_t xdr_reference(XDR *x, char **pp, unsigned size, xdrproc_t proc) {
    char *p = *pp;
    if (!p) {
        if (x->x_op == XDR_FREE) return 1;
        if (x->x_op == XDR_ENCODE) return 0;
        if (!(*pp = p = calloc(1, size))) return 0;
    }
    bool_t ok = proc(x, p, ~0u);
    if (x->x_op == XDR_FREE) { free(p); *pp = 0; }
    return ok;
}
/* ponteiro opcional: um bool "tem valor" e, se sim, o objeto (listas encadeadas do XDR) */
bool_t xdr_pointer(XDR *x, char **pp, unsigned size, xdrproc_t proc) {
    bool_t tem = *pp != 0;
    if (!xdr_bool(x, &tem)) return 0;
    if (!tem) { *pp = 0; return 1; }
    return xdr_reference(x, pp, size, proc);
}
bool_t xdr_union(XDR *x, enum_t *dscmp, char *unp, const struct xdr_discrim *choices, xdrproc_t dfault) {
    if (!xdr_enum(x, dscmp)) return 0;
    for (; choices && choices->proc; choices++) if (choices->value == *dscmp) return choices->proc(x, unp, ~0u);
    return dfault ? dfault(x, unp, ~0u) : 0;
}
/* libera o que um DECODE alocou, rodando o filtro em modo XDR_FREE */
void xdr_free(xdrproc_t proc, void *obj) {
    XDR x;
    memset(&x, 0, sizeof x);
    x.x_op = XDR_FREE;
    proc(&x, obj, 0);
}
