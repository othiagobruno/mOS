/*
 * mOS libSystem — libnetsnmp.25: BER/ASN.1 (asn1.h), contas de 64 bits (int64.h), MD5 (md5.h), var_op e cabeçalho
 * de comunidade (snmp.h, snmp_impl.h). Escrito a partir das assinaturas do SDK e das regras do BER (X.690) e do
 * SNMP (RFC 1157/3416). A construção para frente usa o cabeçalho de SEQUENCE com 0x82 e dois bytes, a construção
 * reversa (asn_realloc_rbuild_*) escreve do fim do buffer para o começo com o comprimento mínimo.
 */
#include "netsnmp_onda13.h"

#define NS_I32_MAX 2147483647L
#define NS_I32_MIN (-2147483647L - 1)

static long ns_chk_s(long v)
{
    if (v > NS_I32_MAX) return v & 0xffffffffL;
    if (v < NS_I32_MIN) return 0 - (v & 0xffffffffL);
    return v;
}

static u_long ns_chk_u(u_long v) { return v & 0xffffffffUL; }

/* ------------------------------------------------------------------ comprimento e cabeçalho */
u_char *asn_build_length(u_char *data, size_t *datalength, size_t length)
{
    if (!data || !datalength) return NULL;
    if (length < 0x80) {
        if (*datalength < 1) return NULL;
        *data++ = (u_char)length;
        *datalength -= 1;
    } else if (length <= 0xff) {
        if (*datalength < 2) return NULL;
        *data++ = (u_char)(0x01 | ASN_LONG_LEN);
        *data++ = (u_char)length;
        *datalength -= 2;
    } else {
        /* como no macOS: comprimentos acima de 0xffff ficam com os 16 bits de baixo */
        if (*datalength < 3) return NULL;
        *data++ = (u_char)(0x02 | ASN_LONG_LEN);
        *data++ = (u_char)(length >> 8);
        *data++ = (u_char)length;
        *datalength -= 3;
    }
    return data;
}

u_char *asn_build_header(u_char *data, size_t *datalength, u_char type, size_t length)
{
    if (!data || !datalength || *datalength < 1) return NULL;
    *data++ = type;
    (*datalength)--;
    return asn_build_length(data, datalength, length);
}

u_char *asn_build_sequence(u_char *data, size_t *datalength, u_char type, size_t length)
{
    if (!data || !datalength || *datalength < 4 || length > 0xffff) return NULL;
    *datalength -= 4;
    *data++ = type;
    *data++ = (u_char)(0x02 | ASN_LONG_LEN);
    *data++ = (u_char)((length >> 8) & 0xff);
    *data++ = (u_char)(length & 0xff);
    return data;
}

u_char *asn_parse_length(u_char *data, u_long *length)
{
    u_char lb;
    if (!data || !length) return NULL;
    lb = *data;
    if (lb & ASN_LONG_LEN) {
        unsigned n = lb & ~ASN_LONG_LEN;
        u_long v = 0;
        if (n == 0 || n > sizeof(long)) return NULL;
        data++;
        while (n--) v = (v << 8) | *data++;
        if ((long)v < 0) return NULL;
        *length = v;
        return data;
    }
    *length = lb;
    return data + 1;
}

/* comprimento com o limite do que sobra no buffer */
static u_char *ns_parse_nlength(u_char *data, size_t avail, u_long *length)
{
    if (avail < 1) return NULL;
    if (*data & ASN_LONG_LEN) {
        size_t n = *data & ~ASN_LONG_LEN;
        if (avail < n + 1) return NULL;
    }
    return asn_parse_length(data, length);
}

static int ns_len_bad(const u_char *bufp, const u_char *data, u_long plen, size_t dlen)
{
    size_t hdr;
    if (!bufp) return 1;
    hdr = (size_t)(bufp - data);
    if (hdr > dlen || plen > dlen - hdr) return 1;
    return 0;
}

static int ns_is_opaque_special(u_char t)
{
    return t == ASN_OPAQUE_COUNTER64 || t == ASN_OPAQUE_U64 || t == ASN_OPAQUE_FLOAT || t == ASN_OPAQUE_DOUBLE ||
           t == ASN_OPAQUE_I64;
}

u_char *asn_parse_header(u_char *data, size_t *datalength, u_char *type)
{
    u_char *bufp;
    u_long len = 0;
    if (!data || !datalength || !type || *datalength < 2) return NULL;
    if ((*data & ASN_EXTENSION_ID) == ASN_EXTENSION_ID && *data != ASN_OPAQUE_TAG1) return NULL;
    *type = *data;
    bufp = ns_parse_nlength(data + 1, *datalength - 1, &len);
    if (ns_len_bad(bufp, data, len, *datalength)) return NULL;
    if (*type == ASN_OPAQUE && len >= 3 && bufp[0] == ASN_OPAQUE_TAG1 && ns_is_opaque_special(bufp[1])) {
        u_char *outer_end = bufp + len;
        *type = bufp[1];
        bufp = ns_parse_nlength(bufp + 2, len - 2, &len);
        if (!bufp || bufp + len > outer_end) return NULL;
    }
    *datalength = (size_t)len;
    return bufp;
}

u_char *asn_parse_sequence(u_char *data, size_t *datalength, u_char *type, u_char expected_type, const char *estr)
{
    u_char *p = asn_parse_header(data, datalength, type);
    if (p && *type != expected_type) return NULL;
    return p;
}

int asn_check_packet(u_char *pkt, size_t len)
{
    u_long asn_length;
    if (len < 2) return 0;
    if (*pkt != (ASN_SEQUENCE | ASN_CONSTRUCTOR)) return -1;
    if (pkt[1] & ASN_LONG_LEN) {
        size_t n = pkt[1] & ~ASN_LONG_LEN;
        if (len < n + 2) return 0;
        if (!asn_parse_length(pkt + 1, &asn_length)) return -1;
        return (int)(asn_length + n + 2);
    }
    return (int)(pkt[1] + 2);
}

/* ------------------------------------------------------------------ construção para frente */
static int ns_int_bytes_s(long v, u_char out[9])
{
    /* complemento de dois mínimo, do byte mais alto para o mais baixo */
    int n = (int)sizeof(long), i;
    u_char tmp[sizeof(long)];
    for (i = 0; i < n; i++) tmp[i] = (u_char)(v >> (8 * (n - 1 - i)));
    i = 0;
    while (i < n - 1 && ((tmp[i] == 0x00 && !(tmp[i + 1] & 0x80)) || (tmp[i] == 0xff && (tmp[i + 1] & 0x80)))) i++;
    memcpy(out, tmp + i, (size_t)(n - i));
    return n - i;
}

static int ns_int_bytes_u64(u_long high, u_long low, u_char out[9])
{
    u_char tmp[9];
    int i, n = 0;
    tmp[0] = 0;
    for (i = 0; i < 4; i++) tmp[1 + i] = (u_char)(high >> (24 - 8 * i));
    for (i = 0; i < 4; i++) tmp[5 + i] = (u_char)(low >> (24 - 8 * i));
    i = 0;
    while (i < 8 && tmp[i] == 0 && !(tmp[i + 1] & 0x80)) i++;
    n = 9 - i;
    memcpy(out, tmp + i, (size_t)n);
    return n;
}

static int ns_int_bytes_s64(u_long high, u_long low, u_char out[9])
{
    u_char tmp[8];
    int i;
    for (i = 0; i < 4; i++) tmp[i] = (u_char)(high >> (24 - 8 * i));
    for (i = 0; i < 4; i++) tmp[4 + i] = (u_char)(low >> (24 - 8 * i));
    i = 0;
    while (i < 7 && ((tmp[i] == 0x00 && !(tmp[i + 1] & 0x80)) || (tmp[i] == 0xff && (tmp[i + 1] & 0x80)))) i++;
    memcpy(out, tmp + i, (size_t)(8 - i));
    return 8 - i;
}

static u_char *ns_build_bytes(u_char *data, size_t *datalength, u_char type, const u_char *b, size_t n)
{
    data = asn_build_header(data, datalength, type, n);
    if (!data || *datalength < n) return NULL;
    if (n) {
        if (b) memmove(data, b, n);
        else memset(data, 0, n);
    }
    *datalength -= n;
    return data + n;
}

u_char *asn_build_int(u_char *data, size_t *datalength, u_char type, const long *intp, size_t intsize)
{
    u_char b[9];
    int n;
    if (!intp || intsize != sizeof(long)) return NULL;
    n = ns_int_bytes_s(ns_chk_s(*intp), b);
    return ns_build_bytes(data, datalength, type, b, (size_t)n);
}

u_char *asn_build_unsigned_int(u_char *data, size_t *datalength, u_char type, const u_long *intp, size_t intsize)
{
    u_char b[9];
    int n;
    if (!intp || intsize != sizeof(long)) return NULL;
    n = ns_int_bytes_u64(0, ns_chk_u(*intp), b);
    return ns_build_bytes(data, datalength, type, b, (size_t)n);
}

u_char *asn_build_string(u_char *data, size_t *datalength, u_char type, const u_char *str, size_t strlength)
{
    return ns_build_bytes(data, datalength, type, str, strlength);
}

u_char *asn_build_bitstring(u_char *data, size_t *datalength, u_char type, const u_char *str, size_t strlength)
{
    if (strlength < 1 || (str && *str > 7)) return NULL;
    return ns_build_bytes(data, datalength, type, str, strlength);
}

u_char *asn_build_null(u_char *data, size_t *datalength, u_char type)
{
    return asn_build_header(data, datalength, type, 0);
}

static int ns_subid_len(u_long v)
{
    int n = 1;
    while (v >>= 7) n++;
    return n;
}

static u_char *ns_put_subid(u_char *p, u_long v)
{
    int n = ns_subid_len(v), i;
    for (i = n - 1; i >= 0; i--) *p++ = (u_char)(((v >> (7 * i)) & 0x7f) | (i ? 0x80 : 0));
    return p;
}

/* primeiro subidentificador combinado (X.690 8.19.4) */
static int ns_objid_first(const oid *objid, size_t len, u_long *first)
{
    if (len == 0) { *first = 0; return 0; }
    if (objid[0] > 2) return -1;
    if (len == 1) { *first = objid[0] * 40; return 1; }
    if (objid[0] < 2 && objid[1] >= 40) return -1;
    *first = objid[0] * 40 + ns_chk_u(objid[1]);
    return 2;
}

u_char *asn_build_objid(u_char *data, size_t *datalength, u_char type, oid *objid, size_t objidlength)
{
    u_long first;
    size_t i, total;
    int used;
    u_char *p;
    if (objidlength > MAX_OID_LEN) return NULL;
    used = ns_objid_first(objid, objidlength, &first);
    if (used < 0) return NULL;
    total = (size_t)ns_subid_len(first);
    for (i = (size_t)(used ? used : 0); i < objidlength; i++) total += (size_t)ns_subid_len(ns_chk_u(objid[i]));
    p = asn_build_header(data, datalength, type, total);
    if (!p || *datalength < total) return NULL;
    p = ns_put_subid(p, first);
    for (i = (size_t)(used ? used : 0); i < objidlength; i++) p = ns_put_subid(p, ns_chk_u(objid[i]));
    *datalength -= total;
    return p;
}

static u_char *ns_build_opaque_wrap(u_char *data, size_t *datalength, u_char inner, const u_char *b, size_t n)
{
    data = asn_build_header(data, datalength, ASN_OPAQUE, n + 3);
    if (!data || *datalength < n + 3) return NULL;
    *data++ = ASN_OPAQUE_TAG1;
    *data++ = inner;
    *data++ = (u_char)n;
    memmove(data, b, n);
    *datalength -= n + 3;
    return data + n;
}

u_char *asn_build_unsigned_int64(u_char *data, size_t *datalength, u_char type, const struct counter64 *cp, size_t countersize)
{
    u_char b[9];
    int n;
    if (!cp || countersize != sizeof(struct counter64)) return NULL;
    n = ns_int_bytes_u64(ns_chk_u(cp->high), ns_chk_u(cp->low), b);
    if (type == ASN_OPAQUE_COUNTER64 || type == ASN_OPAQUE_U64)
        return ns_build_opaque_wrap(data, datalength, type, b, (size_t)n);
    return ns_build_bytes(data, datalength, type, b, (size_t)n);
}

u_char *asn_build_signed_int64(u_char *data, size_t *datalength, u_char type, const struct counter64 *cp, size_t countersize)
{
    u_char b[9];
    int n;
    if (!cp || countersize != sizeof(struct counter64) || type != ASN_OPAQUE_I64) return NULL;
    n = ns_int_bytes_s64(ns_chk_u(cp->high), ns_chk_u(cp->low), b);
    return ns_build_opaque_wrap(data, datalength, ASN_OPAQUE_I64, b, (size_t)n);
}

u_char *asn_build_float(u_char *data, size_t *datalength, u_char type, const float *floatp, size_t floatsize)
{
    union { float f; unsigned u; } v;
    u_char b[4];
    if (!floatp || floatsize != sizeof(float)) return NULL;
    v.f = *floatp;
    b[0] = (u_char)(v.u >> 24); b[1] = (u_char)(v.u >> 16); b[2] = (u_char)(v.u >> 8); b[3] = (u_char)v.u;
    return ns_build_opaque_wrap(data, datalength, ASN_OPAQUE_FLOAT, b, 4);
}

u_char *asn_build_double(u_char *data, size_t *datalength, u_char type, const double *doublep, size_t doublesize)
{
    union { double d; unsigned long long u; } v;
    u_char b[8];
    int i;
    if (!doublep || doublesize != sizeof(double)) return NULL;
    v.d = *doublep;
    for (i = 0; i < 8; i++) b[i] = (u_char)(v.u >> (56 - 8 * i));
    return ns_build_opaque_wrap(data, datalength, ASN_OPAQUE_DOUBLE, b, 8);
}

/* ------------------------------------------------------------------ leitura */
/* tipo + comprimento de um item simples; devolve o começo do conteúdo */
static u_char *ns_parse_tl(u_char *data, size_t *datalength, u_char *type, u_long *len)
{
    u_char *bufp;
    if (!data || !datalength || *datalength < 2) return NULL;
    *type = *data;
    bufp = ns_parse_nlength(data + 1, *datalength - 1, len);
    if (ns_len_bad(bufp, data, *len, *datalength)) return NULL;
    *datalength -= (size_t)(bufp - data) + *len;
    return bufp;
}

u_char *asn_parse_int(u_char *data, size_t *datalength, u_char *type, long *intp, size_t intsize)
{
    u_long len;
    long value = 0;
    u_char *p;
    if (!intp || intsize != sizeof(long)) return NULL;
    p = ns_parse_tl(data, datalength, type, &len);
    if (!p || len == 0 || len > intsize) return NULL;
    if (*p & 0x80) value = -1;
    while (len--) value = (long)(((u_long)value << 8) | *p++);
    *intp = ns_chk_s(value);
    return p;
}

u_char *asn_parse_unsigned_int(u_char *data, size_t *datalength, u_char *type, u_long *intp, size_t intsize)
{
    u_long len, value = 0;
    u_char *p;
    if (!intp || intsize != sizeof(long)) return NULL;
    p = ns_parse_tl(data, datalength, type, &len);
    if (!p || len == 0 || len > intsize + 1 || (len == intsize + 1 && *p != 0)) return NULL;
    if (*p & 0x80) value = ~value;
    while (len--) value = (value << 8) | *p++;
    *intp = ns_chk_u(value);
    return p;
}

u_char *asn_parse_string(u_char *data, size_t *datalength, u_char *type, u_char *str, size_t *strlength)
{
    u_long len;
    u_char *p = ns_parse_tl(data, datalength, type, &len);
    if (!p || !strlength || len > *strlength) return NULL;
    if (len && str) memmove(str, p, len);
    if (str && *strlength > len) str[len] = 0;
    *strlength = len;
    return p + len;
}

u_char *asn_parse_bitstring(u_char *data, size_t *datalength, u_char *type, u_char *str, size_t *strlength)
{
    u_long len;
    u_char *p = ns_parse_tl(data, datalength, type, &len);
    if (!p || !strlength || len < 1 || len > *strlength || *p > 7) return NULL;
    if (str) memmove(str, p, len);
    *strlength = len;
    return p + len;
}

u_char *asn_parse_null(u_char *data, size_t *datalength, u_char *type)
{
    u_long len;
    u_char *p = ns_parse_tl(data, datalength, type, &len);
    if (!p || len != 0) return NULL;
    return p;
}

u_char *asn_parse_objid(u_char *data, size_t *datalength, u_char *type, oid *objid, size_t *objidlength)
{
    u_long len, sub;
    u_char *p = ns_parse_tl(data, datalength, type, &len), *end;
    size_t n = 0, max;
    if (!p || !objid || !objidlength) return NULL;
    max = *objidlength;
    end = p + len;
    if (max < 2) return NULL;
    if (len == 0) {
        objid[0] = objid[1] = 0;
        *objidlength = 2;
        return p;
    }
    while (p < end) {
        sub = 0;
        do {
            if (p >= end) return NULL;
            sub = (sub << 7) | (*p & 0x7f);
        } while (*p++ & 0x80);
        if (sub > MAX_SUBID) return NULL;
        if (n == 0) {
            if (sub < 40) { objid[0] = 0; objid[1] = sub; }
            else if (sub < 80) { objid[0] = 1; objid[1] = sub - 40; }
            else { objid[0] = 2; objid[1] = sub - 80; }
            n = 2;
        } else {
            if (n >= max) return NULL;
            objid[n++] = sub;
        }
    }
    *objidlength = n;
    return end;
}

/* conteúdo de inteiro de 64 bits, com ou sem o embrulho do Opaque */
static u_char *ns_parse_64(u_char *data, size_t *datalength, u_char *type, u_char want1, u_char want2, u_long *len)
{
    u_char *p = ns_parse_tl(data, datalength, type, len);
    if (!p) return NULL;
    if (*type == ASN_OPAQUE && *len >= 3 && p[0] == ASN_OPAQUE_TAG1 && (p[1] == want1 || p[1] == want2)) {
        u_long il;
        u_char *q = ns_parse_nlength(p + 2, *len - 2, &il);
        if (!q || il > *len - (size_t)(q - p)) return NULL;
        *type = p[1];
        *len = il;
        return q;
    }
    return p;
}

u_char *asn_parse_unsigned_int64(u_char *data, size_t *datalength, u_char *type, struct counter64 *cp, size_t countersize)
{
    u_long len, hi = 0, lo = 0;
    u_char *p, *start = data;
    size_t total = datalength ? *datalength : 0;
    if (!cp || countersize != sizeof(struct counter64)) return NULL;
    p = ns_parse_64(data, datalength, type, ASN_OPAQUE_COUNTER64, ASN_OPAQUE_U64, &len);
    if (!p || len == 0 || len > 9 || (len == 9 && *p != 0)) return NULL;
    if (*p & 0x80) { hi = 0xffffffffUL; lo = 0xffffffffUL; }
    while (len--) {
        hi = ((hi << 8) | (lo >> 24)) & 0xffffffffUL;
        lo = ((lo << 8) | *p++) & 0xffffffffUL;
    }
    cp->high = hi;
    cp->low = lo;
    if (datalength && p > start + total) return NULL;
    return p;
}

u_char *asn_parse_signed_int64(u_char *data, size_t *datalength, u_char *type, struct counter64 *cp, size_t countersize)
{
    u_long len, hi = 0, lo = 0;
    u_char *p;
    if (!cp || countersize != sizeof(struct counter64)) return NULL;
    p = ns_parse_64(data, datalength, type, ASN_OPAQUE_I64, ASN_OPAQUE_I64, &len);
    if (!p || len == 0 || len > 8) return NULL;
    if (*p & 0x80) { hi = 0xffffffffUL; lo = 0xffffffffUL; }
    while (len--) {
        hi = ((hi << 8) | (lo >> 24)) & 0xffffffffUL;
        lo = ((lo << 8) | *p++) & 0xffffffffUL;
    }
    cp->high = hi;
    cp->low = lo;
    return p;
}

u_char *asn_parse_float(u_char *data, size_t *datalength, u_char *type, float *floatp, size_t floatsize)
{
    u_long len;
    union { float f; unsigned u; } v;
    u_char *p;
    if (!floatp || floatsize != sizeof(float)) return NULL;
    p = ns_parse_64(data, datalength, type, ASN_OPAQUE_FLOAT, ASN_OPAQUE_FLOAT, &len);
    if (!p || len != sizeof(float)) return NULL;
    v.u = ((unsigned)p[0] << 24) | ((unsigned)p[1] << 16) | ((unsigned)p[2] << 8) | p[3];
    *floatp = v.f;
    return p + 4;
}

u_char *asn_parse_double(u_char *data, size_t *datalength, u_char *type, double *doublep, size_t doublesize)
{
    u_long len;
    union { double d; unsigned long long u; } v;
    u_char *p;
    int i;
    if (!doublep || doublesize != sizeof(double)) return NULL;
    p = ns_parse_64(data, datalength, type, ASN_OPAQUE_DOUBLE, ASN_OPAQUE_DOUBLE, &len);
    if (!p || len != sizeof(double)) return NULL;
    v.u = 0;
    for (i = 0; i < 8; i++) v.u = (v.u << 8) | p[i];
    *doublep = v.d;
    return p + 8;
}

/* ------------------------------------------------------------------ construção reversa */
int asn_realloc(u_char **pkt, size_t *pkt_len)
{
    size_t old, inc;
    u_char *n;
    if (!pkt || !pkt_len) return 0;
    old = *pkt_len;
    inc = old > 256 ? old : 256;
    n = (u_char *)realloc(*pkt, old + inc);
    if (!n) return 0;
    if (old) memmove(n + inc, n, old);
    *pkt = n;
    *pkt_len = old + inc;
    return 1;
}

static int ns_rput(u_char **pkt, size_t *pkt_len, size_t *offset, int allow_realloc, u_char b)
{
    while (*pkt_len - *offset < 1) {
        if (!allow_realloc || !asn_realloc(pkt, pkt_len)) return 0;
    }
    (*pkt)[*pkt_len - ++(*offset)] = b;
    return 1;
}

static int ns_rputn(u_char **pkt, size_t *pkt_len, size_t *offset, int allow_realloc, const u_char *b, size_t n)
{
    while (*pkt_len - *offset < n) {
        if (!allow_realloc || !asn_realloc(pkt, pkt_len)) return 0;
    }
    *offset += n;
    if (n) {
        if (b) memmove(*pkt + *pkt_len - *offset, b, n);
        else memset(*pkt + *pkt_len - *offset, 0, n);
    }
    return 1;
}

int asn_realloc_rbuild_length(u_char **pkt, size_t *pkt_len, size_t *offset, int allow_realloc, size_t length)
{
    size_t start;
    if (!pkt || !pkt_len || !offset) return 0;
    start = *offset;
    if (length < 0x80) return ns_rput(pkt, pkt_len, offset, allow_realloc, (u_char)length);
    do {
        if (!ns_rput(pkt, pkt_len, offset, allow_realloc, (u_char)(length & 0xff))) return 0;
        length >>= 8;
    } while (length);
    return ns_rput(pkt, pkt_len, offset, allow_realloc, (u_char)(0x80 | (*offset - start)));
}

int asn_realloc_rbuild_header(u_char **pkt, size_t *pkt_len, size_t *offset, int allow_realloc, u_char type, size_t data_size)
{
    if (!asn_realloc_rbuild_length(pkt, pkt_len, offset, allow_realloc, data_size)) return 0;
    return ns_rput(pkt, pkt_len, offset, allow_realloc, type);
}

int asn_realloc_rbuild_sequence(u_char **pkt, size_t *pkt_len, size_t *offset, int allow_realloc, u_char type, size_t data_size)
{
    return asn_realloc_rbuild_header(pkt, pkt_len, offset, allow_realloc, type, data_size);
}

static int ns_rbuild_bytes(u_char **pkt, size_t *pkt_len, size_t *offset, int allow_realloc, u_char type, const u_char *b, size_t n)
{
    if (!pkt || !pkt_len || !offset) return 0;
    if (!ns_rputn(pkt, pkt_len, offset, allow_realloc, b, n)) return 0;
    return asn_realloc_rbuild_header(pkt, pkt_len, offset, allow_realloc, type, n);
}

int asn_realloc_rbuild_int(u_char **pkt, size_t *pkt_len, size_t *offset, int allow_realloc, u_char type, const long *data, size_t data_size)
{
    u_char b[9];
    int n;
    if (!data || data_size != sizeof(long)) return 0;
    n = ns_int_bytes_s(ns_chk_s(*data), b);
    return ns_rbuild_bytes(pkt, pkt_len, offset, allow_realloc, type, b, (size_t)n);
}

int asn_realloc_rbuild_unsigned_int(u_char **pkt, size_t *pkt_len, size_t *offset, int allow_realloc, u_char type, const u_long *data, size_t data_size)
{
    u_char b[9];
    int n;
    if (!data || data_size != sizeof(long)) return 0;
    n = ns_int_bytes_u64(0, ns_chk_u(*data), b);
    return ns_rbuild_bytes(pkt, pkt_len, offset, allow_realloc, type, b, (size_t)n);
}

int asn_realloc_rbuild_string(u_char **pkt, size_t *pkt_len, size_t *offset, int allow_realloc, u_char type, const u_char *data, size_t data_size)
{
    return ns_rbuild_bytes(pkt, pkt_len, offset, allow_realloc, type, data, data_size);
}

int asn_realloc_rbuild_bitstring(u_char **pkt, size_t *pkt_len, size_t *offset, int allow_realloc, u_char type, const u_char *data, size_t data_size)
{
    if (data_size < 1 || (data && *data > 7)) return 0;
    return ns_rbuild_bytes(pkt, pkt_len, offset, allow_realloc, type, data, data_size);
}

int asn_realloc_rbuild_null(u_char **pkt, size_t *pkt_len, size_t *offset, int allow_realloc, u_char type)
{
    return asn_realloc_rbuild_header(pkt, pkt_len, offset, allow_realloc, type, 0);
}

int asn_realloc_rbuild_objid(u_char **pkt, size_t *pkt_len, size_t *offset, int allow_realloc, u_char type, const oid *objid, size_t objidlength)
{
    u_char tmp[MAX_OID_LEN * 5 + 10], *p = tmp;
    u_long first;
    size_t i;
    int used;
    if (objidlength > MAX_OID_LEN) return 0;
    used = ns_objid_first(objid, objidlength, &first);
    if (used < 0) return 0;
    /* com um só subidentificador a lib do macOS escreve o valor dele sem combinar (medido no teste de host) */
    if (objidlength == 1) first = objid[0];
    p = ns_put_subid(p, first);
    for (i = (size_t)used; i < objidlength; i++) p = ns_put_subid(p, ns_chk_u(objid[i]));
    return ns_rbuild_bytes(pkt, pkt_len, offset, allow_realloc, type, tmp, (size_t)(p - tmp));
}

static int ns_rbuild_wrap(u_char **pkt, size_t *pkt_len, size_t *offset, int allow_realloc, u_char inner, const u_char *b, size_t n)
{
    u_char tmp[12];
    tmp[0] = ASN_OPAQUE_TAG1;
    tmp[1] = inner;
    tmp[2] = (u_char)n;
    memcpy(tmp + 3, b, n);
    return ns_rbuild_bytes(pkt, pkt_len, offset, allow_realloc, ASN_OPAQUE, tmp, n + 3);
}

int asn_realloc_rbuild_unsigned_int64(u_char **pkt, size_t *pkt_len, size_t *offset, int allow_realloc, u_char type, struct counter64 const *cp, size_t countersize)
{
    u_char b[9];
    int n;
    if (!cp || countersize != sizeof(struct counter64)) return 0;
    n = ns_int_bytes_u64(ns_chk_u(cp->high), ns_chk_u(cp->low), b);
    if (type == ASN_OPAQUE_COUNTER64 || type == ASN_OPAQUE_U64)
        return ns_rbuild_wrap(pkt, pkt_len, offset, allow_realloc, type, b, (size_t)n);
    return ns_rbuild_bytes(pkt, pkt_len, offset, allow_realloc, type, b, (size_t)n);
}

int asn_realloc_rbuild_signed_int64(u_char **pkt, size_t *pkt_len, size_t *offset, int allow_realloc, u_char type, const struct counter64 *cp, size_t countersize)
{
    u_char b[9];
    int n;
    if (!cp || countersize != sizeof(struct counter64) || type != ASN_OPAQUE_I64) return 0;
    n = ns_int_bytes_s64(ns_chk_u(cp->high), ns_chk_u(cp->low), b);
    return ns_rbuild_wrap(pkt, pkt_len, offset, allow_realloc, ASN_OPAQUE_I64, b, (size_t)n);
}

int asn_realloc_rbuild_float(u_char **pkt, size_t *pkt_len, size_t *offset, int allow_realloc, u_char type, const float *data, size_t data_size)
{
    union { float f; unsigned u; } v;
    u_char b[4];
    if (!data || data_size != sizeof(float)) return 0;
    v.f = *data;
    b[0] = (u_char)(v.u >> 24); b[1] = (u_char)(v.u >> 16); b[2] = (u_char)(v.u >> 8); b[3] = (u_char)v.u;
    return ns_rbuild_wrap(pkt, pkt_len, offset, allow_realloc, ASN_OPAQUE_FLOAT, b, 4);
}

int asn_realloc_rbuild_double(u_char **pkt, size_t *pkt_len, size_t *offset, int allow_realloc, u_char type, const double *data, size_t data_size)
{
    union { double d; unsigned long long u; } v;
    u_char b[8];
    int i;
    if (!data || data_size != sizeof(double)) return 0;
    v.d = *data;
    for (i = 0; i < 8; i++) b[i] = (u_char)(v.u >> (56 - 8 * i));
    return ns_rbuild_wrap(pkt, pkt_len, offset, allow_realloc, ASN_OPAQUE_DOUBLE, b, 8);
}

/* ------------------------------------------------------------------ var_op (VarBind) */
static u_char *ns_build_value(u_char *data, size_t *len, u_char type, size_t vlen, u_char *val)
{
    switch (type) {
    case ASN_INTEGER:
        return asn_build_int(data, len, type, (long *)val, vlen);
    case ASN_GAUGE: case ASN_COUNTER: case ASN_TIMETICKS: case ASN_UINTEGER:
        return asn_build_unsigned_int(data, len, type, (u_long *)val, vlen);
    case ASN_COUNTER64: case ASN_OPAQUE_COUNTER64: case ASN_OPAQUE_U64:
        return asn_build_unsigned_int64(data, len, type, (struct counter64 *)val, vlen);
    case ASN_OCTET_STR: case ASN_IPADDRESS: case ASN_OPAQUE: case ASN_NSAP:
        return asn_build_string(data, len, type, val, vlen);
    case ASN_OBJECT_ID:
        return asn_build_objid(data, len, type, (oid *)val, vlen / sizeof(oid));
    case ASN_NULL: case SNMP_NOSUCHOBJECT: case SNMP_NOSUCHINSTANCE: case SNMP_ENDOFMIBVIEW:
        return asn_build_null(data, len, type);
    case ASN_BIT_STR:
        return asn_build_bitstring(data, len, type, val, vlen);
    case ASN_OPAQUE_FLOAT:
        return asn_build_float(data, len, type, (float *)val, vlen);
    case ASN_OPAQUE_DOUBLE:
        return asn_build_double(data, len, type, (double *)val, vlen);
    case ASN_OPAQUE_I64:
        return asn_build_signed_int64(data, len, type, (struct counter64 *)val, vlen);
    default:
        return NULL;
    }
}

u_char *snmp_build_var_op(u_char *data, oid *var_name, size_t *var_name_len, u_char var_val_type, size_t var_val_len, u_char *var_val, size_t *listlength)
{
    size_t dummy = 4;
    u_char *start = data, *p;
    if (!data || !listlength || !var_name_len) return NULL;
    p = asn_build_sequence(data, listlength, (u_char)(ASN_SEQUENCE | ASN_CONSTRUCTOR), 0);
    if (!p) return NULL;
    p = asn_build_objid(p, listlength, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_OBJECT_ID), var_name, *var_name_len);
    if (!p) return NULL;
    p = ns_build_value(p, listlength, var_val_type, var_val_len, var_val);
    if (!p) return NULL;
    asn_build_sequence(start, &dummy, (u_char)(ASN_SEQUENCE | ASN_CONSTRUCTOR), (size_t)(p - start - 4));
    return p;
}

u_char *snmp_parse_var_op(u_char *data, oid *var_name, size_t *var_name_len, u_char *var_val_type, size_t *var_val_len, u_char **var_val, size_t *listlength)
{
    u_char type, *start = data, *p;
    size_t oplen;
    if (!data || !listlength) return NULL;
    oplen = *listlength;
    p = asn_parse_sequence(data, &oplen, &type, (u_char)(ASN_SEQUENCE | ASN_CONSTRUCTOR), "var_op");
    if (!p) return NULL;
    p = asn_parse_objid(p, &oplen, &type, var_name, var_name_len);
    if (!p || type != (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_OBJECT_ID)) return NULL;
    *var_val = p;
    {
        u_char *v = asn_parse_header(p, &oplen, var_val_type);
        if (!v) return NULL;
        *var_val_len = oplen;
        p = v + oplen;
    }
    *listlength -= (size_t)(p - start);
    return p;
}

int snmp_realloc_rbuild_var_op(u_char **pkt, size_t *pkt_len, size_t *offset, int allow_realloc, const oid *var_name, size_t *var_name_len, u_char var_val_type, u_char *var_val, size_t var_val_len)
{
    size_t start = *offset;
    int rc;
    switch (var_val_type) {
    case ASN_INTEGER:
        rc = asn_realloc_rbuild_int(pkt, pkt_len, offset, allow_realloc, var_val_type, (long *)var_val, var_val_len);
        break;
    case ASN_GAUGE: case ASN_COUNTER: case ASN_TIMETICKS: case ASN_UINTEGER:
        rc = asn_realloc_rbuild_unsigned_int(pkt, pkt_len, offset, allow_realloc, var_val_type, (u_long *)var_val, var_val_len);
        break;
    case ASN_COUNTER64: case ASN_OPAQUE_COUNTER64: case ASN_OPAQUE_U64:
        rc = asn_realloc_rbuild_unsigned_int64(pkt, pkt_len, offset, allow_realloc, var_val_type, (struct counter64 *)var_val, var_val_len);
        break;
    case ASN_OCTET_STR: case ASN_IPADDRESS: case ASN_OPAQUE: case ASN_NSAP:
        rc = asn_realloc_rbuild_string(pkt, pkt_len, offset, allow_realloc, var_val_type, var_val, var_val_len);
        break;
    case ASN_OBJECT_ID:
        rc = asn_realloc_rbuild_objid(pkt, pkt_len, offset, allow_realloc, var_val_type, (oid *)var_val, var_val_len / sizeof(oid));
        break;
    case ASN_NULL: case SNMP_NOSUCHOBJECT: case SNMP_NOSUCHINSTANCE: case SNMP_ENDOFMIBVIEW:
        rc = asn_realloc_rbuild_null(pkt, pkt_len, offset, allow_realloc, var_val_type);
        break;
    case ASN_BIT_STR:
        rc = asn_realloc_rbuild_bitstring(pkt, pkt_len, offset, allow_realloc, var_val_type, var_val, var_val_len);
        break;
    case ASN_OPAQUE_FLOAT:
        rc = asn_realloc_rbuild_float(pkt, pkt_len, offset, allow_realloc, var_val_type, (float *)var_val, var_val_len);
        break;
    case ASN_OPAQUE_DOUBLE:
        rc = asn_realloc_rbuild_double(pkt, pkt_len, offset, allow_realloc, var_val_type, (double *)var_val, var_val_len);
        break;
    case ASN_OPAQUE_I64:
        rc = asn_realloc_rbuild_signed_int64(pkt, pkt_len, offset, allow_realloc, var_val_type, (struct counter64 *)var_val, var_val_len);
        break;
    default:
        return 0;
    }
    if (!rc) return 0;
    if (!asn_realloc_rbuild_objid(pkt, pkt_len, offset, allow_realloc, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_OBJECT_ID), var_name, *var_name_len))
        return 0;
    return asn_realloc_rbuild_sequence(pkt, pkt_len, offset, allow_realloc, (u_char)(ASN_SEQUENCE | ASN_CONSTRUCTOR), *offset - start);
}

/* ------------------------------------------------------------------ cabeçalho v1/v2c */
u_char *snmp_comstr_build(u_char *data, size_t *length, u_char *psid, size_t *slen, long *version, size_t messagelen)
{
    u_char *h1 = data, *h1e;
    size_t hlen = 4;
    data = asn_build_sequence(data, length, (u_char)(ASN_SEQUENCE | ASN_CONSTRUCTOR), 0);
    if (!data) return NULL;
    h1e = data;
    data = asn_build_int(data, length, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_INTEGER), version, sizeof(*version));
    if (!data) return NULL;
    data = asn_build_string(data, length, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_OCTET_STR), psid, *slen);
    if (!data) return NULL;
    asn_build_sequence(h1, &hlen, (u_char)(ASN_SEQUENCE | ASN_CONSTRUCTOR), (size_t)(data - h1e) + messagelen);
    return data;
}

u_char *snmp_comstr_parse(u_char *data, size_t *length, u_char *psid, size_t *slen, long *version)
{
    u_char type;
    long ver;
    size_t origlen = *slen;
    data = asn_parse_sequence(data, length, &type, (u_char)(ASN_SEQUENCE | ASN_CONSTRUCTOR), "auth message");
    if (!data) return NULL;
    data = asn_parse_int(data, length, &type, &ver, sizeof(ver));
    if (!data || type != ASN_INTEGER) return NULL;
    *version = ver;
    if (ver != SNMP_VERSION_1 && ver != SNMP_VERSION_2c) return NULL;
    data = asn_parse_string(data, length, &type, psid, slen);
    if (!data || type != ASN_OCTET_STR) return NULL;
    if (*slen < origlen) psid[*slen] = 0;
    return data;
}

/* ------------------------------------------------------------------ int64.h */
void zeroU64(NS_U64 *p) { p->high = 0; p->low = 0; }
int isZeroU64(const NS_U64 *p) { return p->high == 0 && p->low == 0; }
void u64Copy(NS_U64 *one, const NS_U64 *two) { one->high = two->high; one->low = two->low; }

void incrByU32(NS_U64 *p, unsigned int u)
{
    u_long lo = (p->low & 0xffffffffUL) + u;
    if (lo > 0xffffffffUL) p->high = (p->high + 1) & 0xffffffffUL;
    p->low = lo & 0xffffffffUL;
}

void incrByU16(NS_U64 *p, unsigned int u) { incrByU32(p, u & 0xffff); }

void u64Incr(NS_U64 *out, const NS_U64 *one)
{
    out->high = (out->high + one->high) & 0xffffffffUL;
    incrByU32(out, (unsigned)one->low);
}

void u64Subtract(const NS_U64 *one, const NS_U64 *two, NS_U64 *out)
{
    u_long lo1 = one->low & 0xffffffffUL, lo2 = two->low & 0xffffffffUL;
    int borrow = lo1 < lo2;
    out->low = (lo1 - lo2) & 0xffffffffUL;
    out->high = (one->high - two->high - (u_long)borrow) & 0xffffffffUL;
}

void u64UpdateCounter(NS_U64 *out, const NS_U64 *one, const NS_U64 *two)
{
    NS_U64 d;
    u64Subtract(one, two, &d);
    u64Incr(out, &d);
}

void multBy10(NS_U64 in, NS_U64 *out)
{
    unsigned long long v = ((unsigned long long)(in.high & 0xffffffffUL) << 32) | (in.low & 0xffffffffUL);
    v *= 10;
    out->high = (u_long)(v >> 32);
    out->low = (u_long)(v & 0xffffffffULL);
}

void divBy10(NS_U64 in, NS_U64 *q, unsigned int *r)
{
    unsigned long long v = ((unsigned long long)(in.high & 0xffffffffUL) << 32) | (in.low & 0xffffffffUL);
    *r = (unsigned)(v % 10);
    v /= 10;
    q->high = (u_long)(v >> 32);
    q->low = (u_long)(v & 0xffffffffULL);
}

void printU64(char *buf, const NS_U64 *p)
{
    unsigned long long v = ((unsigned long long)(p->high & 0xffffffffUL) << 32) | (p->low & 0xffffffffUL);
    snprintf(buf, 21, "%llu", v);
}

void printI64(char *buf, const NS_U64 *p)
{
    unsigned long long v = ((unsigned long long)(p->high & 0xffffffffUL) << 32) | (p->low & 0xffffffffUL);
    snprintf(buf, 22, "%lld", (long long)v);
}

int read64(NS_U64 *p, const char *s)
{
    unsigned long long v = 0;
    int neg = 0;
    if (!p || !s) return 0;
    zeroU64(p);
    if (*s == '-') { neg = 1; s++; }
    if (!ns_isdigit((unsigned char)*s)) return 0;
    while (ns_isdigit((unsigned char)*s)) v = v * 10 + (unsigned)(*s++ - '0');
    if (neg) v = (unsigned long long)(-(long long)v);
    p->high = (u_long)(v >> 32);
    p->low = (u_long)(v & 0xffffffffULL);
    return 1;
}

int netsnmp_c64_check_for_32bit_wrap(NS_U64 *old_val, NS_U64 *new_val, int adjust)
{
    if (!old_val || !new_val) return -1;
    if (new_val->high == old_val->high) {
        if (new_val->low >= old_val->low) return 0;
        if (new_val->high == 0) {
            if (adjust) new_val->high = 1;
            return 32;
        }
        return -1;
    }
    if (new_val->high > old_val->high) return 0;
    if (new_val->high == 0 && old_val->high == 1 && adjust) {
        /* contador de 32 bits que já tinha sido ajustado e voltou a dar a volta */
        return 32;
    }
    return 64;
}

int netsnmp_c64_check32_and_update(struct counter64 *prev_val, struct counter64 *new_val, struct counter64 *old_prev_val, int *need_wrap_check)
{
    int rc;
    NS_U64 d;
    if (!prev_val || !new_val || !old_prev_val) return -1;
    if (!need_wrap_check || *need_wrap_check) {
        rc = netsnmp_c64_check_for_32bit_wrap(old_prev_val, new_val, 1);
        if (rc < 0) return -1;
        if (rc == 64 && need_wrap_check) *need_wrap_check = 0;
    }
    u64Subtract(new_val, old_prev_val, &d);
    u64Incr(prev_val, &d);
    return 0;
}

/* ------------------------------------------------------------------ md5.h (MD5 da RFC 1321, contagem em bits) */
static unsigned ns_rol(unsigned x, int c) { return (x << c) | (x >> (32 - c)); }

static const unsigned ns_md5_k[64] = {
    0xd76aa478, 0xe8c7b756, 0x242070db, 0xc1bdceee, 0xf57c0faf, 0x4787c62a, 0xa8304613, 0xfd469501, 0x698098d8, 0x8b44f7af,
    0xffff5bb1, 0x895cd7be, 0x6b901122, 0xfd987193, 0xa679438e, 0x49b40821, 0xf61e2562, 0xc040b340, 0x265e5a51, 0xe9b6c7aa,
    0xd62f105d, 0x02441453, 0xd8a1e681, 0xe7d3fbc8, 0x21e1cde6, 0xc33707d6, 0xf4d50d87, 0x455a14ed, 0xa9e3e905, 0xfcefa3f8,
    0x676f02d9, 0x8d2a4c8a, 0xfffa3942, 0x8771f681, 0x6d9d6122, 0xfde5380c, 0xa4beea44, 0x4bdecfa9, 0xf6bb4b60, 0xbebfbc70,
    0x289b7ec6, 0xeaa127fa, 0xd4ef3085, 0x04881d05, 0xd9d4d039, 0xe6db99e5, 0x1fa27cf8, 0xc4ac5665, 0xf4292244, 0x432aff97,
    0xab9423a7, 0xfc93a039, 0x655b59c3, 0x8f0ccc92, 0xffeff47d, 0x85845dd1, 0x6fa87e4f, 0xfe2ce6e0, 0xa3014314, 0x4e0811a1,
    0xf7537e82, 0xbd3af235, 0x2ad7d2bb, 0xeb86d391};
static const unsigned char ns_md5_r[64] = {7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 7, 12, 17, 22, 5, 9, 14, 20, 5, 9,
    14, 20, 5, 9, 14, 20, 5, 9, 14, 20, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 4, 11, 16, 23, 6, 10, 15, 21, 6, 10,
    15, 21, 6, 10, 15, 21, 6, 10, 15, 21};

static void ns_md5_block(unsigned st[4], const unsigned char *b)
{
    unsigned w[16], a = st[0], bb = st[1], c = st[2], d = st[3], f, t;
    int i, g;
    for (i = 0; i < 16; i++)
        w[i] = (unsigned)b[4 * i] | ((unsigned)b[4 * i + 1] << 8) | ((unsigned)b[4 * i + 2] << 16) | ((unsigned)b[4 * i + 3] << 24);
    for (i = 0; i < 64; i++) {
        if (i < 16) { f = (bb & c) | (~bb & d); g = i; }
        else if (i < 32) { f = (d & bb) | (~d & c); g = (5 * i + 1) & 15; }
        else if (i < 48) { f = bb ^ c ^ d; g = (3 * i + 5) & 15; }
        else { f = c ^ (bb | ~d); g = (7 * i) & 15; }
        t = d; d = c; c = bb;
        bb = bb + ns_rol(a + f + ns_md5_k[i] + w[g], ns_md5_r[i]);
        a = t;
    }
    st[0] += a; st[1] += bb; st[2] += c; st[3] += d;
}

static void ns_md5_addbits(MDptr md, unsigned bits)
{
    unsigned long long c = 0;
    int i;
    for (i = 7; i >= 0; i--) c = (c << 8) | md->count[i];
    c += bits;
    for (i = 0; i < 8; i++) { md->count[i] = (unsigned char)c; c >>= 8; }
}

void MDbegin(MDptr md)
{
    if (!md) return;
    md->buffer[0] = 0x67452301; md->buffer[1] = 0xefcdab89; md->buffer[2] = 0x98badcfe; md->buffer[3] = 0x10325476;
    memset(md->count, 0, sizeof(md->count));
    md->done = 0;
}

int MDupdate(MDptr md, const unsigned char *x, unsigned int count)
{
    unsigned char blk[128];
    unsigned nbytes, i;
    if (!md) return -1;
    if (md->done) return -1;
    if (count > 512) return -2;
    if (count == 512) {
        ns_md5_addbits(md, 512);
        ns_md5_block(md->buffer, x);
        return 0;
    }
    /* bloco final: os 'count' bits mais altos de x, o bit 1, zeros e o comprimento em bits */
    ns_md5_addbits(md, count);
    memset(blk, 0, sizeof(blk));
    nbytes = (count + 7) / 8;
    if (nbytes) memcpy(blk, x, nbytes);
    if (count % 8) {
        blk[count / 8] &= (unsigned char)(0xff << (8 - count % 8));
        blk[count / 8] |= (unsigned char)(0x80 >> (count % 8));
    } else {
        blk[count / 8] = 0x80;
    }
    i = (count / 8 + 1 > 56) ? 64u : 0u;
    memcpy(blk + i + 56, md->count, 8);
    ns_md5_block(md->buffer, blk);
    if (i) ns_md5_block(md->buffer, blk + 64);
    md->done = 1;
    return 0;
}

void MDget(MDstruct *md, u_char *buf, size_t buflen)
{
    size_t i;
    for (i = 0; i < buflen && i < 16; i++) buf[i] = (u_char)(md->buffer[i / 4] >> (8 * (i % 4)));
}

int MDchecksum(const u_char *data, size_t len, u_char *mac, size_t maclen)
{
    MDstruct md;
    MDbegin(&md);
    while (len >= 64) {
        if (MDupdate(&md, data, 512) != 0) return -1;
        data += 64;
        len -= 64;
    }
    if (MDupdate(&md, data, (unsigned)(len * 8)) != 0) return -1;
    MDget(&md, mac, maclen);
    return 0;
}

int MDsign(const u_char *data, size_t len, u_char *mac, size_t maclen, const u_char *secret, size_t secretlen)
{
    u_char k[64], pad[64], inner[16];
    MDstruct md;
    size_t i;
    const u_char *p;
    /* HMAC-MD5 da USM: a chave localizada tem sempre 16 bytes */
    if (!mac || !secret || !data || secretlen != 16 || len == 0 || maclen == 0) return -1;
    memset(k, 0, sizeof(k));
    memcpy(k, secret, secretlen);
    for (i = 0; i < 64; i++) pad[i] = k[i] ^ 0x36;
    MDbegin(&md);
    MDupdate(&md, pad, 512);
    p = data;
    while (len >= 64) { MDupdate(&md, p, 512); p += 64; len -= 64; }
    MDupdate(&md, p, (unsigned)(len * 8));
    MDget(&md, inner, 16);
    for (i = 0; i < 64; i++) pad[i] = k[i] ^ 0x5c;
    MDbegin(&md);
    MDupdate(&md, pad, 512);
    MDupdate(&md, inner, 128);
    {
        u_char out[16];
        MDget(&md, out, 16);
        memcpy(mac, out, maclen < 16 ? maclen : 16);
    }
    return 0;
}
