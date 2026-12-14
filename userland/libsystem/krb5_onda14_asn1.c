/*
 * mOS libSystem — Kerberos.framework, onda 14, parte 1: o DER das mensagens do Kerberos 5 (RFC 4120, seção 5 e
 * apêndice A): Ticket, EncTicketPart, Authenticator, AP-REQ/AP-REP, KRB-SAFE, KRB-PRIV, KRB-CRED, KRB-ERROR,
 * KDC-REQ/KDC-REP, PA-ENC-TS-ENC e ETYPE-INFO(2). Codificação DER estrita na escrita; na leitura, o que o DER aceita
 * (comprimento curto ou longo definido). Erros de leitura com os códigos da tabela asn1 do krb5.
 */
#include "krb5_onda14.h"

/* ===================================================================================================== escritor */
static void w_grow(k5w *w, size_t add) {
    if (w->err) return;
    if (w->n + add <= w->cap) return;
    size_t nc = w->cap ? w->cap * 2 : 64;
    while (nc < w->n + add) nc *= 2;
    u8 *b = realloc(w->b, nc);
    if (!b) { w->err = 1; return; }
    w->b = b; w->cap = nc;
}
void k5w_raw(k5w *w, const void *p, size_t n) {
    w_grow(w, n);
    if (w->err) return;
    if (n) memcpy(w->b + w->n, p, n);
    w->n += n;
}
static void w_len(k5w *w, size_t n) {
    u8 t[9];
    if (n < 0x80) { t[0] = (u8)n; k5w_raw(w, t, 1); return; }
    int k = 0;
    for (size_t v = n; v; v >>= 8) k++;
    t[0] = (u8)(0x80 | k);
    for (int i = 0; i < k; i++) t[1 + i] = (u8)(n >> (8 * (k - 1 - i)));
    k5w_raw(w, t, (size_t)k + 1);
}
void k5w_tlv(k5w *w, u8 tag, const void *v, size_t n) { k5w_raw(w, &tag, 1); w_len(w, n); k5w_raw(w, v, n); }
void k5w_wrap(k5w *dst, u8 tag, k5w *src) {
    if (src->err) dst->err = 1;
    k5w_tlv(dst, tag, src->b, src->n);
    k5w_free(src);
}
void k5w_free(k5w *w) { free(w->b); w->b = 0; w->n = w->cap = 0; }
krb5_error_code k5w_done(k5w *w, krb5_data *out) {
    if (w->err) { k5w_free(w); return ENOMEM_; }
    out->magic = KV5M_(2);
    out->length = (unsigned)w->n;
    out->data = (char *)(w->b ? w->b : (u8 *)malloc(1));
    if (!out->data) return ENOMEM_;
    w->b = 0; w->n = w->cap = 0;
    return 0;
}

/* ===================================================================================================== leitor */
int k5r_tlv(k5r *r, u8 *tag, k5r *val) {
    if (r->n < 2) return ASN1_OVERRUN;
    u8 t = r->p[0];
    if ((t & 0x1f) == 0x1f) return ASN1_BAD_ID;                         /* tags altas não aparecem no Kerberos */
    size_t i = 1, len;
    u8 l = r->p[i++];
    if (l < 0x80) len = l;
    else {
        int k = l & 0x7f;
        if (k == 0 || k > 4) return K5ASN1(15);                         /* indefinido: não é DER */
        if (r->n < i + (size_t)k) return ASN1_OVERRUN;
        len = 0;
        for (int j = 0; j < k; j++) len = (len << 8) | r->p[i++];
    }
    if (r->n - i < len) return ASN1_OVERRUN;
    if (tag) *tag = t;
    if (val) { val->p = r->p + i; val->n = len; }
    r->p += i + len;
    r->n -= i + len;
    return 0;
}
int k5r_peek(const k5r *r) { return r->n ? r->p[0] : -1; }
int k5r_take(k5r *r, u8 tag, k5r *val) {
    if (!r->n) return ASN1_MISSING_FIELD;
    if (r->p[0] != tag) return ASN1_BAD_ID;
    return k5r_tlv(r, 0, val);
}
int k5r_ctx(k5r *r, int n, k5r *val) {
    if (k5r_peek(r) != 0xa0 + n) return 0;
    return k5r_tlv(r, 0, val) ? -1 : 1;
}

/* ===================================================================================================== tempo */
static i64 days_from_civil(i64 y, unsigned m, unsigned d) {
    y -= m <= 2;
    i64 era = (y >= 0 ? y : y - 399) / 400;
    unsigned yoe = (unsigned)(y - era * 400);
    unsigned doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    unsigned doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + (i64)doe - 719468;
}
static void civil_from_days(i64 z, i64 *y, unsigned *m, unsigned *d) {
    z += 719468;
    i64 era = (z >= 0 ? z : z - 146096) / 146097;
    unsigned doe = (unsigned)(z - era * 146097);
    unsigned yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    unsigned doy = doe - (365 * yoe + yoe / 4 - yoe / 100);
    unsigned mp = (5 * doy + 2) / 153;
    *d = doy - (153 * mp + 2) / 5 + 1;
    *m = mp < 10 ? mp + 3 : mp - 9;
    *y = (i64)yoe + era * 400 + (*m <= 2);
}

/* ===================================================================================================== primitivos */
void k5o_e_int(k5w *w, i64 v) {
    u8 b[9];
    int n = 8;
    for (int i = 0; i < 8; i++) b[1 + i] = (u8)(v >> (8 * (7 - i)));
    int s = 1;
    while (n > 1 && ((b[s] == 0 && !(b[s + 1] & 0x80)) || (b[s] == 0xff && (b[s + 1] & 0x80)))) { s++; n--; }
    k5w_tlv(w, 0x02, b + s, (size_t)n);
}
void k5o_e_ctx_int(k5w *w, int n, i64 v) { k5w t = {0}; k5o_e_int(&t, v); k5w_wrap(w, (u8)(0xa0 + n), &t); }
void k5o_e_ctx_str(k5w *w, int n, const char *s, size_t len) { k5w t = {0}; k5w_tlv(&t, 0x1b, s, len); k5w_wrap(w, (u8)(0xa0 + n), &t); }
void k5o_e_ctx_oct(k5w *w, int n, const void *s, size_t len) { k5w t = {0}; k5w_tlv(&t, 0x04, s, len); k5w_wrap(w, (u8)(0xa0 + n), &t); }
void k5o_e_ctx_time(k5w *w, int n, krb5_timestamp ts) {
    i64 t = (i64)(u32)ts;                                               /* krb5_timestamp vai até 2106 sem sinal */
    i64 days = t / 86400, rem = t % 86400, y;
    unsigned m, d;
    civil_from_days(days, &y, &m, &d);
    char s[24];
    snprintf(s, sizeof s, "%04d%02u%02u%02d%02d%02dZ", (int)y, m, d, (int)(rem / 3600), (int)(rem / 60 % 60), (int)(rem % 60));
    k5w x = {0};
    k5w_tlv(&x, 0x18, s, 15);
    k5w_wrap(w, (u8)(0xa0 + n), &x);
}
void k5o_e_ctx_flags(k5w *w, int n, u32 f) {
    u8 b[5] = {0, (u8)(f >> 24), (u8)(f >> 16), (u8)(f >> 8), (u8)f};
    k5w t = {0};
    k5w_tlv(&t, 0x03, b, 5);
    k5w_wrap(w, (u8)(0xa0 + n), &t);
}
void k5o_e_ctx_princ(k5w *w, int n, krb5_const_principal p) {
    k5w seq = {0}, names = {0};
    k5o_e_ctx_int(&seq, 0, p->type);
    for (int i = 0; i < p->length; i++) k5w_tlv(&names, 0x1b, p->data[i].data, p->data[i].length);
    k5w s2 = {0};
    k5w_wrap(&s2, 0x30, &names);
    k5w_wrap(&seq, 0xa1, &s2);
    k5w o = {0};
    k5w_wrap(&o, 0x30, &seq);
    k5w_wrap(w, (u8)(0xa0 + n), &o);
}
void k5o_e_ctx_encdata(k5w *w, int n, const krb5_enc_data *e) {
    k5w s = {0};
    k5o_e_ctx_int(&s, 0, e->enctype);
    if (e->kvno) k5o_e_ctx_int(&s, 1, (i64)e->kvno);
    k5o_e_ctx_oct(&s, 2, e->ciphertext.data, e->ciphertext.length);
    k5w o = {0};
    k5w_wrap(&o, 0x30, &s);
    k5w_wrap(w, (u8)(0xa0 + n), &o);
}
static void e_key(k5w *w, const krb5_keyblock *k) {
    k5w s = {0};
    k5o_e_ctx_int(&s, 0, k->enctype);
    k5o_e_ctx_oct(&s, 1, k->contents, k->length);
    k5w_wrap(w, 0x30, &s);
}
void k5o_e_ctx_key(k5w *w, int n, const krb5_keyblock *k) { k5w o = {0}; e_key(&o, k); k5w_wrap(w, (u8)(0xa0 + n), &o); }
static void e_addr(k5w *w, const krb5_address *a) {
    k5w s = {0};
    k5o_e_ctx_int(&s, 0, a->addrtype);
    k5o_e_ctx_oct(&s, 1, a->contents, a->length);
    k5w_wrap(w, 0x30, &s);
}
void k5o_e_ctx_addr(k5w *w, int n, const krb5_address *a) { k5w o = {0}; e_addr(&o, a); k5w_wrap(w, (u8)(0xa0 + n), &o); }
void k5o_e_ctx_addrs(k5w *w, int n, krb5_address *const *v) {
    k5w s = {0};
    for (; v && *v; v++) e_addr(&s, *v);
    k5w o = {0};
    k5w_wrap(&o, 0x30, &s);
    k5w_wrap(w, (u8)(0xa0 + n), &o);
}
void k5o_e_ctx_cksum(k5w *w, int n, const krb5_checksum *c) {
    k5w s = {0};
    k5o_e_ctx_int(&s, 0, c->checksum_type);
    k5o_e_ctx_oct(&s, 1, c->contents, c->length);
    k5w o = {0};
    k5w_wrap(&o, 0x30, &s);
    k5w_wrap(w, (u8)(0xa0 + n), &o);
}
void k5o_e_ctx_authdata(k5w *w, int n, krb5_authdata *const *v) {
    k5w s = {0};
    for (; v && *v; v++) {
        k5w e = {0};
        k5o_e_ctx_int(&e, 0, (*v)->ad_type);
        k5o_e_ctx_oct(&e, 1, (*v)->contents, (*v)->length);
        k5w_wrap(&s, 0x30, &e);
    }
    k5w o = {0};
    k5w_wrap(&o, 0x30, &s);
    k5w_wrap(w, (u8)(0xa0 + n), &o);
}
static void e_realm(k5w *w, int n, const krb5_data *r) { k5o_e_ctx_str(w, n, r->data, r->length); }
void k5o_e_ticket(k5w *w, const krb5_ticket *t) {
    k5w s = {0};
    k5o_e_ctx_int(&s, 0, 5);
    e_realm(&s, 1, &t->server->realm);
    k5o_e_ctx_princ(&s, 2, t->server);
    k5o_e_ctx_encdata(&s, 3, &t->enc_part);
    k5w q = {0};
    k5w_wrap(&q, 0x30, &s);
    k5w_wrap(w, 0x61, &q);
}

/* ---- leitura */
krb5_error_code k5o_d_int(k5r *r, i64 *v) {
    k5r x;
    int rc = k5r_take(r, 0x02, &x);
    if (rc) return rc;
    if (!x.n || x.n > 8) return ASN1_OVERFLOW;
    i64 a = (x.p[0] & 0x80) ? -1 : 0;
    for (size_t i = 0; i < x.n; i++) a = (i64)(((u64)a << 8) | x.p[i]);
    *v = a;
    return 0;
}
static krb5_error_code d_ctx(k5r *r, int n, k5r *val, int opt) {
    int h = k5r_ctx(r, n, val);
    if (h < 0) return ASN1_OVERRUN;
    if (!h) return opt ? -1 : ASN1_MISSING_FIELD;
    return 0;
}
krb5_error_code k5o_d_ctx_int(k5r *r, int n, i64 *v, int opt, int *has) {
    k5r x;
    krb5_error_code rc = d_ctx(r, n, &x, opt);
    if (has) *has = rc == 0;
    if (rc == -1) return 0;
    if (rc) return rc;
    return k5o_d_int(&x, v);
}
krb5_error_code k5o_d_ctx_i32(k5r *r, int n, krb5_int32 *v) {
    i64 x = 0;
    krb5_error_code rc = k5o_d_ctx_int(r, n, &x, 0, 0);
    if (!rc) *v = (krb5_int32)x;
    return rc;
}
krb5_error_code k5o_d_ctx_time(k5r *r, int n, krb5_timestamp *t, int opt) {
    k5r x, s;
    krb5_error_code rc = d_ctx(r, n, &x, opt);
    if (rc == -1) { *t = 0; return 0; }
    if (rc) return rc;
    if ((rc = k5r_take(&x, 0x18, &s))) return rc;
    if (s.n < 15 || s.p[s.n - 1] != 'Z') return ASN1_BAD_TIMEFORMAT;
    int v[6], pos = 0;
    static const int w[6] = {4, 2, 2, 2, 2, 2};
    for (int i = 0; i < 6; i++) {
        v[i] = 0;
        for (int j = 0; j < w[i]; j++, pos++) {
            u8 ch = s.p[pos];
            if (ch < '0' || ch > '9') return ASN1_BAD_TIMEFORMAT;
            v[i] = v[i] * 10 + (ch - '0');
        }
    }
    i64 days = days_from_civil(v[0], (unsigned)v[1], (unsigned)v[2]);
    *t = (krb5_timestamp)(u32)(days * 86400 + v[3] * 3600 + v[4] * 60 + v[5]);
    return 0;
}
krb5_error_code k5o_d_ctx_flags(k5r *r, int n, krb5_flags *f, int opt) {
    k5r x, s;
    krb5_error_code rc = d_ctx(r, n, &x, opt);
    if (rc == -1) { *f = 0; return 0; }
    if (rc) return rc;
    if ((rc = k5r_take(&x, 0x03, &s))) return rc;
    if (s.n < 1) return ASN1_BAD_FORMAT;
    u32 v = 0;
    for (size_t i = 1; i < 5; i++) v = (v << 8) | (i < s.n ? s.p[i] : 0);
    *f = (krb5_flags)v;
    return 0;
}
static krb5_error_code d_oct_any(k5r *x, u8 tag, krb5_data *d) {
    k5r s;
    krb5_error_code rc = k5r_take(x, tag, &s);
    if (rc) return rc;
    return k5o_data_dup(d, s.p, s.n);
}
krb5_error_code k5o_d_ctx_oct(k5r *r, int n, krb5_data *d, int opt) {
    k5r x;
    memset(d, 0, sizeof *d);
    krb5_error_code rc = d_ctx(r, n, &x, opt);
    if (rc == -1) return 0;
    if (rc) return rc;
    return d_oct_any(&x, 0x04, d);
}
krb5_error_code k5o_d_ctx_str(k5r *r, int n, krb5_data *d, int opt) {
    k5r x;
    memset(d, 0, sizeof *d);
    krb5_error_code rc = d_ctx(r, n, &x, opt);
    if (rc == -1) return 0;
    if (rc) return rc;
    return d_oct_any(&x, 0x1b, d);
}
krb5_error_code k5o_d_ctx_princ(k5r *r, int n, krb5_principal *out, const krb5_data *realm, int opt) {
    k5r x, s, names, nm;
    *out = 0;
    krb5_error_code rc = d_ctx(r, n, &x, opt);
    if (rc == -1) return 0;
    if (rc) return rc;
    if ((rc = k5r_take(&x, 0x30, &s))) return rc;
    i64 type = 0;
    if ((rc = k5o_d_ctx_int(&s, 0, &type, 0, 0))) return rc;
    if ((rc = d_ctx(&s, 1, &nm, 0))) return rc;
    if ((rc = k5r_take(&nm, 0x30, &names))) return rc;
    krb5_principal p = calloc(1, sizeof *p);
    if (!p) return ENOMEM_;
    p->magic = KV5M_(1);
    p->type = (krb5_int32)type;
    while (names.n) {
        krb5_data d;
        if ((rc = d_oct_any(&names, 0x1b, &d))) { krb5_free_principal(0, p); return rc; }
        krb5_data *nv = realloc(p->data, (size_t)(p->length + 1) * sizeof *nv);
        if (!nv) { free(d.data); krb5_free_principal(0, p); return ENOMEM_; }
        p->data = nv;
        p->data[p->length++] = d;
    }
    if ((rc = k5o_data_dup(&p->realm, realm ? realm->data : "", realm ? realm->length : 0))) { krb5_free_principal(0, p); return rc; }
    *out = p;
    return 0;
}
krb5_error_code k5o_d_ctx_encdata(k5r *r, int n, krb5_enc_data *e) {
    k5r x, s;
    memset(e, 0, sizeof *e);
    krb5_error_code rc = d_ctx(r, n, &x, 0);
    if (rc) return rc;
    if ((rc = k5r_take(&x, 0x30, &s))) return rc;
    i64 et = 0, kv = 0;
    if ((rc = k5o_d_ctx_int(&s, 0, &et, 0, 0)) || (rc = k5o_d_ctx_int(&s, 1, &kv, 1, 0))) return rc;
    e->magic = KV5M_(6);
    e->enctype = (krb5_enctype)et;
    e->kvno = (krb5_kvno)kv;
    return k5o_d_ctx_oct(&s, 2, &e->ciphertext, 0);
}
static krb5_error_code d_key(k5r *x, krb5_keyblock **out) {
    k5r s;
    krb5_error_code rc = k5r_take(x, 0x30, &s);
    if (rc) return rc;
    i64 et = 0;
    if ((rc = k5o_d_ctx_int(&s, 0, &et, 0, 0))) return rc;
    krb5_data d;
    if ((rc = k5o_d_ctx_oct(&s, 1, &d, 0))) return rc;
    krb5_keyblock *k = calloc(1, sizeof *k);
    if (!k) { free(d.data); return ENOMEM_; }
    k->magic = KV5M_(3);
    k->enctype = (krb5_enctype)et;
    k->length = d.length;
    k->contents = (krb5_octet *)d.data;
    *out = k;
    return 0;
}
krb5_error_code k5o_d_ctx_key(k5r *r, int n, krb5_keyblock **k, int opt) {
    k5r x;
    *k = 0;
    krb5_error_code rc = d_ctx(r, n, &x, opt);
    if (rc == -1) return 0;
    if (rc) return rc;
    return d_key(&x, k);
}
static krb5_error_code d_addr(k5r *x, krb5_address **out) {
    k5r s;
    krb5_error_code rc = k5r_take(x, 0x30, &s);
    if (rc) return rc;
    i64 t = 0;
    if ((rc = k5o_d_ctx_int(&s, 0, &t, 0, 0))) return rc;
    krb5_data d;
    if ((rc = k5o_d_ctx_oct(&s, 1, &d, 0))) return rc;
    krb5_address *a = calloc(1, sizeof *a);
    if (!a) { free(d.data); return ENOMEM_; }
    a->magic = KV5M_(34);
    a->addrtype = (krb5_addrtype)t;
    a->length = d.length;
    a->contents = (krb5_octet *)d.data;
    *out = a;
    return 0;
}
krb5_error_code k5o_d_ctx_addr(k5r *r, int n, krb5_address **a, int opt) {
    k5r x;
    *a = 0;
    krb5_error_code rc = d_ctx(r, n, &x, opt);
    if (rc == -1) return 0;
    if (rc) return rc;
    return d_addr(&x, a);
}
krb5_error_code k5o_d_ctx_addrs(k5r *r, int n, krb5_address ***v) {
    k5r x, s;
    *v = 0;
    krb5_error_code rc = d_ctx(r, n, &x, 1);
    if (rc == -1) return 0;
    if (rc) return rc;
    if ((rc = k5r_take(&x, 0x30, &s))) return rc;
    int cnt = 0;
    krb5_address **out = calloc(1, sizeof *out);
    if (!out) return ENOMEM_;
    while (s.n) {
        krb5_address *a;
        if ((rc = d_addr(&s, &a))) { krb5_free_addresses(0, out); return rc; }
        krb5_address **nv = realloc(out, (size_t)(cnt + 2) * sizeof *nv);
        if (!nv) { free(a->contents); free(a); krb5_free_addresses(0, out); return ENOMEM_; }
        out = nv;
        out[cnt++] = a;
        out[cnt] = 0;
    }
    *v = out;
    return 0;
}
krb5_error_code k5o_d_ctx_cksum(k5r *r, int n, krb5_checksum **out, int opt) {
    k5r x, s;
    *out = 0;
    krb5_error_code rc = d_ctx(r, n, &x, opt);
    if (rc == -1) return 0;
    if (rc) return rc;
    if ((rc = k5r_take(&x, 0x30, &s))) return rc;
    i64 t = 0;
    if ((rc = k5o_d_ctx_int(&s, 0, &t, 0, 0))) return rc;
    krb5_data d;
    if ((rc = k5o_d_ctx_oct(&s, 1, &d, 0))) return rc;
    krb5_checksum *c = calloc(1, sizeof *c);
    if (!c) { free(d.data); return ENOMEM_; }
    c->magic = KV5M_(4);
    c->checksum_type = (krb5_cksumtype)t;
    c->length = d.length;
    c->contents = (krb5_octet *)d.data;
    *out = c;
    return 0;
}
krb5_error_code k5o_d_ctx_authdata(k5r *r, int n, krb5_authdata ***v) {
    k5r x, s;
    *v = 0;
    krb5_error_code rc = d_ctx(r, n, &x, 1);
    if (rc == -1) return 0;
    if (rc) return rc;
    if ((rc = k5r_take(&x, 0x30, &s))) return rc;
    int cnt = 0;
    krb5_authdata **out = calloc(1, sizeof *out);
    if (!out) return ENOMEM_;
    while (s.n) {
        k5r e;
        i64 t = 0;
        krb5_data d;
        if ((rc = k5r_take(&s, 0x30, &e)) || (rc = k5o_d_ctx_int(&e, 0, &t, 0, 0)) || (rc = k5o_d_ctx_oct(&e, 1, &d, 0))) {
            krb5_free_authdata(0, out);
            return rc;
        }
        krb5_authdata *a = calloc(1, sizeof *a);
        krb5_authdata **nv = a ? realloc(out, (size_t)(cnt + 2) * sizeof *nv) : 0;
        if (!nv) { free(a); free(d.data); krb5_free_authdata(0, out); return ENOMEM_; }
        a->magic = KV5M_(10);
        a->ad_type = (krb5_authdatatype)t;
        a->length = d.length;
        a->contents = (krb5_octet *)d.data;
        out = nv;
        out[cnt++] = a;
        out[cnt] = 0;
    }
    *v = out;
    return 0;
}
krb5_error_code k5o_d_ticket(k5r *r, krb5_ticket **out) {
    k5r app, s;
    *out = 0;
    krb5_error_code rc = k5r_take(r, 0x61, &app);
    if (rc) return rc;
    if ((rc = k5r_take(&app, 0x30, &s))) return rc;
    i64 vno = 0;
    if ((rc = k5o_d_ctx_int(&s, 0, &vno, 0, 0))) return rc;
    if (vno != 5) return KRB5KRB_AP_ERR_BADVERSION;
    krb5_data realm;
    if ((rc = k5o_d_ctx_str(&s, 1, &realm, 0))) return rc;
    krb5_ticket *t = calloc(1, sizeof *t);
    if (!t) { free(realm.data); return ENOMEM_; }
    t->magic = KV5M_(13);
    rc = k5o_d_ctx_princ(&s, 2, &t->server, &realm, 0);
    free(realm.data);
    if (!rc) rc = k5o_d_ctx_encdata(&s, 3, &t->enc_part);
    if (rc) { krb5_free_ticket(0, t); return rc; }
    *out = t;
    return 0;
}

/* ===================================================================================================== utilitários */
krb5_error_code k5o_data_dup(krb5_data *d, const void *p, size_t n) {
    d->magic = KV5M_(2);
    d->length = (unsigned)n;
    d->data = malloc(n + 1);
    if (!d->data) { d->length = 0; return ENOMEM_; }
    if (n) memcpy(d->data, p, n);
    d->data[n] = 0;
    return 0;
}
char *k5o_data_str(const krb5_data *d) { return d ? k5_strndup(d->data ? d->data : "", d->length) : 0; }
krb5_int32 k5o_nonce(void) { u32 v; arc4random_buf(&v, sizeof v); return (krb5_int32)(v & 0x7fffffff); }
krb5_error_code k5o_decrypt(krb5_context c, const krb5_keyblock *key, krb5_keyusage u, const krb5_enc_data *e, krb5_data *out) {
    out->magic = KV5M_(2);
    out->length = e->ciphertext.length;
    out->data = malloc(e->ciphertext.length + 1);
    if (!out->data) return ENOMEM_;
    krb5_error_code rc = krb5_c_decrypt(c, key, u, 0, e, out);
    if (rc) { free(out->data); out->data = 0; out->length = 0; }
    return rc;
}
krb5_error_code k5o_encrypt(krb5_context c, const krb5_keyblock *key, krb5_keyusage u, const krb5_data *in, krb5_enc_data *out) {
    size_t n = 0;
    krb5_error_code rc = krb5_c_encrypt_length(c, key->enctype, in->length, &n);
    if (rc) return rc;
    memset(out, 0, sizeof *out);
    out->ciphertext.length = (unsigned)n;
    out->ciphertext.data = malloc(n ? n : 1);
    if (!out->ciphertext.data) return ENOMEM_;
    rc = krb5_c_encrypt(c, key, u, 0, in, out);
    if (rc) { free(out->ciphertext.data); out->ciphertext.data = 0; }
    return rc;
}
int k5o_msg_type(const krb5_data *d) {
    if (!d || d->length < 2) return -1;
    u8 t = (u8)d->data[0];
    if ((t & 0xe0) != 0x60) return -1;
    return t & 0x1f;
}
static krb5_error_code open_app(const krb5_data *in, u8 app, k5r *seq) {
    k5r r = {(const u8 *)in->data, in->length}, a;
    if (!in->data || !in->length) return ASN1_OVERRUN;
    if (r.p[0] != app) return ASN1_BAD_ID;
    krb5_error_code rc = k5r_tlv(&r, 0, &a);
    if (rc) return rc;
    return k5r_take(&a, 0x30, seq);
}
static krb5_error_code close_app(k5w *s, u8 app, krb5_data *out) {
    k5w q = {0}, o = {0};
    k5w_wrap(&q, 0x30, s);
    k5w_wrap(&o, app, &q);
    return k5w_done(&o, out);
}
static krb5_error_code d_pvno_type(k5r *s, int pn, int tn, int want) {
    i64 v = 0, t = 0;
    krb5_error_code rc = k5o_d_ctx_int(s, pn, &v, 0, 0);
    if (rc) return rc;
    if (v != 5) return KRB5KRB_AP_ERR_BADVERSION;
    if ((rc = k5o_d_ctx_int(s, tn, &t, 0, 0))) return rc;
    return t == want ? 0 : KRB5KRB_AP_ERR_MSG_TYPE;
}

/* ===================================================================================================== EncTicketPart */
krb5_error_code k5o_enc_enc_tkt_part(const krb5_enc_tkt_part *e, krb5_data *out) {
    k5w s = {0};
    k5o_e_ctx_flags(&s, 0, (u32)e->flags);
    k5o_e_ctx_key(&s, 1, e->session);
    e_realm(&s, 2, &e->client->realm);
    k5o_e_ctx_princ(&s, 3, e->client);
    k5w tr = {0};
    k5o_e_ctx_int(&tr, 0, e->transited.tr_type);
    k5o_e_ctx_oct(&tr, 1, e->transited.tr_contents.data, e->transited.tr_contents.length);
    k5w trs = {0};
    k5w_wrap(&trs, 0x30, &tr);
    k5w_wrap(&s, 0xa4, &trs);
    k5o_e_ctx_time(&s, 5, e->times.authtime);
    if (e->times.starttime) k5o_e_ctx_time(&s, 6, e->times.starttime);
    k5o_e_ctx_time(&s, 7, e->times.endtime);
    if (e->times.renew_till) k5o_e_ctx_time(&s, 8, e->times.renew_till);
    if (e->caddrs && e->caddrs[0]) k5o_e_ctx_addrs(&s, 9, e->caddrs);
    if (e->authorization_data && e->authorization_data[0]) k5o_e_ctx_authdata(&s, 10, e->authorization_data);
    return close_app(&s, 0x63, out);
}
void k5o_free_enc_tkt_part(krb5_enc_tkt_part *e) {
    if (!e) return;
    krb5_free_keyblock(0, e->session);
    krb5_free_principal(0, e->client);
    free(e->transited.tr_contents.data);
    krb5_free_addresses(0, e->caddrs);
    krb5_free_authdata(0, e->authorization_data);
    free(e);
}
krb5_error_code k5o_dec_enc_tkt_part(const krb5_data *in, krb5_enc_tkt_part **out) {
    k5r s;
    *out = 0;
    krb5_error_code rc = open_app(in, 0x63, &s);
    if (rc) return rc;
    krb5_enc_tkt_part *e = calloc(1, sizeof *e);
    if (!e) return ENOMEM_;
    e->magic = KV5M_(12);
    krb5_data realm = {0};
    k5r tr, trs;
    i64 trt = 0;
    if ((rc = k5o_d_ctx_flags(&s, 0, &e->flags, 0)) || (rc = k5o_d_ctx_key(&s, 1, &e->session, 0))
        || (rc = k5o_d_ctx_str(&s, 2, &realm, 0)) || (rc = k5o_d_ctx_princ(&s, 3, &e->client, &realm, 0))
        || (rc = d_ctx(&s, 4, &tr, 0)) || (rc = k5r_take(&tr, 0x30, &trs)) || (rc = k5o_d_ctx_int(&trs, 0, &trt, 0, 0))
        || (rc = k5o_d_ctx_oct(&trs, 1, &e->transited.tr_contents, 0))
        || (rc = k5o_d_ctx_time(&s, 5, &e->times.authtime, 0)) || (rc = k5o_d_ctx_time(&s, 6, &e->times.starttime, 1))
        || (rc = k5o_d_ctx_time(&s, 7, &e->times.endtime, 0)) || (rc = k5o_d_ctx_time(&s, 8, &e->times.renew_till, 1))
        || (rc = k5o_d_ctx_addrs(&s, 9, &e->caddrs)) || (rc = k5o_d_ctx_authdata(&s, 10, &e->authorization_data))) {
        free(realm.data);
        k5o_free_enc_tkt_part(e);
        return rc;
    }
    free(realm.data);
    e->transited.magic = KV5M_(11);
    e->transited.tr_type = (krb5_octet)trt;
    *out = e;
    return 0;
}

/* ===================================================================================================== Authenticator */
krb5_error_code k5o_enc_authenticator(const krb5_authenticator *a, krb5_data *out) {
    k5w s = {0};
    k5o_e_ctx_int(&s, 0, 5);
    e_realm(&s, 1, &a->client->realm);
    k5o_e_ctx_princ(&s, 2, a->client);
    if (a->checksum) k5o_e_ctx_cksum(&s, 3, a->checksum);
    k5o_e_ctx_int(&s, 4, a->cusec);
    k5o_e_ctx_time(&s, 5, a->ctime);
    if (a->subkey) k5o_e_ctx_key(&s, 6, a->subkey);
    if (a->seq_number) k5o_e_ctx_int(&s, 7, (i64)a->seq_number);
    if (a->authorization_data && a->authorization_data[0]) k5o_e_ctx_authdata(&s, 8, a->authorization_data);
    return close_app(&s, 0x62, out);
}
krb5_error_code k5o_dec_authenticator(const krb5_data *in, krb5_authenticator **out) {
    k5r s;
    *out = 0;
    krb5_error_code rc = open_app(in, 0x62, &s);
    if (rc) return rc;
    i64 vno = 0, seq = 0, cusec = 0;
    if ((rc = k5o_d_ctx_int(&s, 0, &vno, 0, 0))) return rc;
    if (vno != 5) return KRB5KRB_AP_ERR_BADVERSION;
    krb5_authenticator *a = calloc(1, sizeof *a);
    if (!a) return ENOMEM_;
    a->magic = KV5M_(14);
    krb5_data realm = {0};
    if ((rc = k5o_d_ctx_str(&s, 1, &realm, 0)) || (rc = k5o_d_ctx_princ(&s, 2, &a->client, &realm, 0))
        || (rc = k5o_d_ctx_cksum(&s, 3, &a->checksum, 1)) || (rc = k5o_d_ctx_int(&s, 4, &cusec, 0, 0))
        || (rc = k5o_d_ctx_time(&s, 5, &a->ctime, 0)) || (rc = k5o_d_ctx_key(&s, 6, &a->subkey, 1))
        || (rc = k5o_d_ctx_int(&s, 7, &seq, 1, 0)) || (rc = k5o_d_ctx_authdata(&s, 8, &a->authorization_data))) {
        free(realm.data);
        krb5_free_authenticator(0, a);
        return rc;
    }
    free(realm.data);
    a->cusec = (krb5_int32)cusec;
    a->seq_number = (krb5_ui_4)seq;
    *out = a;
    return 0;
}

/* ===================================================================================================== AP-REQ / AP-REP */
krb5_error_code k5o_enc_ap_req(const k5o_ap_req *a, krb5_data *out) {
    k5w s = {0};
    k5o_e_ctx_int(&s, 0, 5);
    k5o_e_ctx_int(&s, 1, 14);
    k5o_e_ctx_flags(&s, 2, a->ap_options);
    k5w t = {0};
    k5o_e_ticket(&t, a->ticket);
    k5w_wrap(&s, 0xa3, &t);
    k5o_e_ctx_encdata(&s, 4, &a->authenticator);
    return close_app(&s, 0x6e, out);
}
krb5_error_code k5o_dec_ap_req(const krb5_data *in, k5o_ap_req *a) {
    k5r s, t;
    memset(a, 0, sizeof *a);
    krb5_error_code rc = open_app(in, 0x6e, &s);
    if (rc) return rc;
    krb5_flags f = 0;
    if ((rc = d_pvno_type(&s, 0, 1, 14)) || (rc = k5o_d_ctx_flags(&s, 2, &f, 0)) || (rc = d_ctx(&s, 3, &t, 0))
        || (rc = k5o_d_ticket(&t, &a->ticket)) || (rc = k5o_d_ctx_encdata(&s, 4, &a->authenticator))) {
        krb5_free_ticket(0, a->ticket);
        a->ticket = 0;
        free(a->authenticator.ciphertext.data);
        return rc;
    }
    a->ap_options = (u32)f;
    return 0;
}
krb5_error_code k5o_enc_ap_rep(const krb5_enc_data *e, krb5_data *out) {
    k5w s = {0};
    k5o_e_ctx_int(&s, 0, 5);
    k5o_e_ctx_int(&s, 1, 15);
    k5o_e_ctx_encdata(&s, 2, e);
    return close_app(&s, 0x6f, out);
}
krb5_error_code k5o_dec_ap_rep(const krb5_data *in, krb5_enc_data *e) {
    k5r s;
    krb5_error_code rc = open_app(in, 0x6f, &s);
    if (rc) return rc;
    if ((rc = d_pvno_type(&s, 0, 1, 15))) return rc;
    return k5o_d_ctx_encdata(&s, 2, e);
}
krb5_error_code k5o_enc_ap_rep_part(const krb5_ap_rep_enc_part *p, krb5_data *out) {
    k5w s = {0};
    k5o_e_ctx_time(&s, 0, p->ctime);
    k5o_e_ctx_int(&s, 1, p->cusec);
    if (p->subkey) k5o_e_ctx_key(&s, 2, p->subkey);
    if (p->seq_number) k5o_e_ctx_int(&s, 3, (i64)p->seq_number);
    return close_app(&s, 0x7b, out);
}
krb5_error_code k5o_dec_ap_rep_part(const krb5_data *in, krb5_ap_rep_enc_part **out) {
    k5r s;
    *out = 0;
    krb5_error_code rc = open_app(in, 0x7b, &s);
    if (rc) return rc;
    krb5_ap_rep_enc_part *p = calloc(1, sizeof *p);
    if (!p) return ENOMEM_;
    p->magic = KV5M_(25);
    i64 cusec = 0, seq = 0;
    if ((rc = k5o_d_ctx_time(&s, 0, &p->ctime, 0)) || (rc = k5o_d_ctx_int(&s, 1, &cusec, 0, 0))
        || (rc = k5o_d_ctx_key(&s, 2, &p->subkey, 1)) || (rc = k5o_d_ctx_int(&s, 3, &seq, 1, 0))) {
        krb5_free_ap_rep_enc_part(0, p);
        return rc;
    }
    p->cusec = (krb5_int32)cusec;
    p->seq_number = (krb5_ui_4)seq;
    *out = p;
    return 0;
}

/* ===================================================================================================== KRB-SAFE / KRB-PRIV */
static void e_body(k5w *s, const k5o_body *b) {
    k5o_e_ctx_oct(s, 0, b->user_data.data, b->user_data.length);
    if (b->has_ts) k5o_e_ctx_time(s, 1, b->timestamp);
    if (b->has_usec) k5o_e_ctx_int(s, 2, b->usec);
    if (b->has_seq) k5o_e_ctx_int(s, 3, (i64)b->seq);
    k5o_e_ctx_addr(s, 4, b->s_addr);
    if (b->r_addr) k5o_e_ctx_addr(s, 5, b->r_addr);
}
static krb5_error_code d_body(k5r *s, k5o_body *b) {
    i64 usec = 0, seq = 0;
    krb5_error_code rc;
    if ((rc = k5o_d_ctx_oct(s, 0, &b->user_data, 0))) return rc;
    if (k5r_peek(s) == 0xa1) { b->has_ts = 1; if ((rc = k5o_d_ctx_time(s, 1, &b->timestamp, 0))) return rc; }
    if ((rc = k5o_d_ctx_int(s, 2, &usec, 1, &b->has_usec)) || (rc = k5o_d_ctx_int(s, 3, &seq, 1, &b->has_seq))
        || (rc = k5o_d_ctx_addr(s, 4, &b->s_addr, 0)) || (rc = k5o_d_ctx_addr(s, 5, &b->r_addr, 1)))
        return rc;
    b->usec = (krb5_int32)usec;
    b->seq = (krb5_ui_4)seq;
    return 0;
}
static void free_addr1(krb5_address *a) { if (a) { free(a->contents); free(a); } }
void k5o_free_body(k5o_body *b) {
    free(b->user_data.data);
    free_addr1(b->s_addr);
    free_addr1(b->r_addr);
    memset(b, 0, sizeof *b);
}
krb5_error_code k5o_enc_safe_body(const k5o_body *b, krb5_data *out) {
    k5w s = {0}, o = {0};
    e_body(&s, b);
    k5w_wrap(&o, 0x30, &s);
    return k5w_done(&o, out);
}
krb5_error_code k5o_enc_safe(const k5o_body *b, const krb5_checksum *ck, krb5_data *out) {
    k5w s = {0}, body = {0}, bs = {0};
    k5o_e_ctx_int(&s, 0, 5);
    k5o_e_ctx_int(&s, 1, 20);
    e_body(&body, b);
    k5w_wrap(&bs, 0x30, &body);
    k5w_wrap(&s, 0xa2, &bs);
    k5o_e_ctx_cksum(&s, 3, ck);
    return close_app(&s, 0x74, out);
}
krb5_error_code k5o_dec_safe(const krb5_data *in, k5o_body *b, krb5_checksum **ck) {
    k5r s, x, bs;
    memset(b, 0, sizeof *b);
    *ck = 0;
    krb5_error_code rc = open_app(in, 0x74, &s);
    if (rc) return rc;
    if ((rc = d_pvno_type(&s, 0, 1, 20)) || (rc = d_ctx(&s, 2, &x, 0)) || (rc = k5r_take(&x, 0x30, &bs))
        || (rc = d_body(&bs, b)) || (rc = k5o_d_ctx_cksum(&s, 3, ck, 0))) {
        k5o_free_body(b);
        return rc;
    }
    return 0;
}
krb5_error_code k5o_enc_priv_part(const k5o_body *b, krb5_data *out) {
    k5w s = {0};
    e_body(&s, b);
    return close_app(&s, 0x7c, out);
}
krb5_error_code k5o_dec_priv_part(const krb5_data *in, k5o_body *b) {
    k5r s;
    memset(b, 0, sizeof *b);
    krb5_error_code rc = open_app(in, 0x7c, &s);
    if (rc) return rc;
    if ((rc = d_body(&s, b))) k5o_free_body(b);
    return rc;
}
krb5_error_code k5o_enc_priv(const krb5_enc_data *e, krb5_data *out) {
    k5w s = {0};
    k5o_e_ctx_int(&s, 0, 5);
    k5o_e_ctx_int(&s, 1, 21);
    k5o_e_ctx_encdata(&s, 3, e);
    return close_app(&s, 0x75, out);
}
krb5_error_code k5o_dec_priv(const krb5_data *in, krb5_enc_data *e) {
    k5r s;
    krb5_error_code rc = open_app(in, 0x75, &s);
    if (rc) return rc;
    if ((rc = d_pvno_type(&s, 0, 1, 21))) return rc;
    return k5o_d_ctx_encdata(&s, 3, e);
}

/* ===================================================================================================== KRB-CRED */
krb5_error_code k5o_enc_cred_part(const k5o_credpart *p, krb5_data *out) {
    k5w s = {0}, infos = {0};
    for (int i = 0; i < p->ninfo; i++) {
        const k5o_credinfo *ci = &p->info[i];
        k5w e = {0};
        k5o_e_ctx_key(&e, 0, &ci->key);
        if (ci->client) { e_realm(&e, 1, &ci->client->realm); k5o_e_ctx_princ(&e, 2, ci->client); }
        k5o_e_ctx_flags(&e, 3, (u32)ci->flags);
        if (ci->times.authtime) k5o_e_ctx_time(&e, 4, ci->times.authtime);
        if (ci->times.starttime) k5o_e_ctx_time(&e, 5, ci->times.starttime);
        if (ci->times.endtime) k5o_e_ctx_time(&e, 6, ci->times.endtime);
        if (ci->times.renew_till) k5o_e_ctx_time(&e, 7, ci->times.renew_till);
        if (ci->server) { e_realm(&e, 8, &ci->server->realm); k5o_e_ctx_princ(&e, 9, ci->server); }
        if (ci->caddrs && ci->caddrs[0]) k5o_e_ctx_addrs(&e, 10, ci->caddrs);
        k5w_wrap(&infos, 0x30, &e);
    }
    k5w is = {0};
    k5w_wrap(&is, 0x30, &infos);
    k5w_wrap(&s, 0xa0, &is);
    if (p->has_nonce) k5o_e_ctx_int(&s, 1, p->nonce);
    if (p->has_ts) { k5o_e_ctx_time(&s, 2, p->timestamp); k5o_e_ctx_int(&s, 3, p->usec); }
    if (p->s_addr) k5o_e_ctx_addr(&s, 4, p->s_addr);
    if (p->r_addr) k5o_e_ctx_addr(&s, 5, p->r_addr);
    return close_app(&s, 0x7d, out);
}
void k5o_free_credpart(k5o_credpart *p) {
    for (int i = 0; i < p->ninfo; i++) {
        free(p->info[i].key.contents);
        krb5_free_principal(0, p->info[i].client);
        krb5_free_principal(0, p->info[i].server);
        krb5_free_addresses(0, p->info[i].caddrs);
    }
    free(p->info);
    free_addr1(p->s_addr);
    free_addr1(p->r_addr);
    memset(p, 0, sizeof *p);
}
krb5_error_code k5o_dec_cred_part(const krb5_data *in, k5o_credpart *p) {
    k5r s, x, infos;
    memset(p, 0, sizeof *p);
    krb5_error_code rc = open_app(in, 0x7d, &s);
    if (rc) return rc;
    if ((rc = d_ctx(&s, 0, &x, 0)) || (rc = k5r_take(&x, 0x30, &infos))) return rc;
    while (infos.n) {
        k5r e;
        if ((rc = k5r_take(&infos, 0x30, &e))) goto fail;
        k5o_credinfo *nv = realloc(p->info, (size_t)(p->ninfo + 1) * sizeof *nv);
        if (!nv) { rc = ENOMEM_; goto fail; }
        p->info = nv;
        k5o_credinfo *ci = &p->info[p->ninfo++];
        memset(ci, 0, sizeof *ci);
        krb5_keyblock *k = 0;
        krb5_data pr = {0}, sr = {0};
        rc = k5o_d_ctx_key(&e, 0, &k, 0);
        if (k) { ci->key = *k; free(k); }
        if (!rc) rc = k5o_d_ctx_str(&e, 1, &pr, 1);
        if (!rc) rc = k5o_d_ctx_princ(&e, 2, &ci->client, &pr, 1);
        if (!rc) { ci->has_flags = k5r_peek(&e) == 0xa3; rc = k5o_d_ctx_flags(&e, 3, &ci->flags, 1); }
        if (!rc) rc = k5o_d_ctx_time(&e, 4, &ci->times.authtime, 1);
        if (!rc) rc = k5o_d_ctx_time(&e, 5, &ci->times.starttime, 1);
        if (!rc) rc = k5o_d_ctx_time(&e, 6, &ci->times.endtime, 1);
        if (!rc) rc = k5o_d_ctx_time(&e, 7, &ci->times.renew_till, 1);
        if (!rc) rc = k5o_d_ctx_str(&e, 8, &sr, 1);
        if (!rc) rc = k5o_d_ctx_princ(&e, 9, &ci->server, &sr, 1);
        if (!rc) rc = k5o_d_ctx_addrs(&e, 10, &ci->caddrs);
        free(pr.data);
        free(sr.data);
        if (rc) goto fail;
    }
    i64 nonce = 0, usec = 0;
    if ((rc = k5o_d_ctx_int(&s, 1, &nonce, 1, &p->has_nonce))) goto fail;
    p->has_ts = k5r_peek(&s) == 0xa2;
    if ((rc = k5o_d_ctx_time(&s, 2, &p->timestamp, 1)) || (rc = k5o_d_ctx_int(&s, 3, &usec, 1, 0))
        || (rc = k5o_d_ctx_addr(&s, 4, &p->s_addr, 1)) || (rc = k5o_d_ctx_addr(&s, 5, &p->r_addr, 1)))
        goto fail;
    p->nonce = (krb5_int32)nonce;
    p->usec = (krb5_int32)usec;
    return 0;
fail:
    k5o_free_credpart(p);
    return rc;
}
krb5_error_code k5o_enc_cred(krb5_ticket *const *tickets, const krb5_enc_data *e, krb5_data *out) {
    k5w s = {0}, ts = {0};
    k5o_e_ctx_int(&s, 0, 5);
    k5o_e_ctx_int(&s, 1, 22);
    for (; tickets && *tickets; tickets++) k5o_e_ticket(&ts, *tickets);
    k5w tq = {0};
    k5w_wrap(&tq, 0x30, &ts);
    k5w_wrap(&s, 0xa2, &tq);
    k5o_e_ctx_encdata(&s, 3, e);
    return close_app(&s, 0x76, out);
}
krb5_error_code k5o_dec_cred(const krb5_data *in, krb5_ticket ***tickets, krb5_enc_data *e) {
    k5r s, x, ts;
    *tickets = 0;
    krb5_error_code rc = open_app(in, 0x76, &s);
    if (rc) return rc;
    if ((rc = d_pvno_type(&s, 0, 1, 22)) || (rc = d_ctx(&s, 2, &x, 0)) || (rc = k5r_take(&x, 0x30, &ts))) return rc;
    int n = 0;
    krb5_ticket **v = calloc(1, sizeof *v);
    if (!v) return ENOMEM_;
    while (ts.n) {
        krb5_ticket *t;
        krb5_ticket **nv;
        if ((rc = k5o_d_ticket(&ts, &t))) goto fail;
        if (!(nv = realloc(v, (size_t)(n + 2) * sizeof *nv))) { krb5_free_ticket(0, t); rc = ENOMEM_; goto fail; }
        v = nv;
        v[n++] = t;
        v[n] = 0;
    }
    if ((rc = k5o_d_ctx_encdata(&s, 3, e))) goto fail;
    *tickets = v;
    return 0;
fail:
    for (int i = 0; i < n; i++) krb5_free_ticket(0, v[i]);
    free(v);
    return rc;
}

/* ===================================================================================================== KRB-ERROR */
krb5_error_code k5o_enc_error(const krb5_error *e, krb5_data *out) {
    k5w s = {0};
    k5o_e_ctx_int(&s, 0, 5);
    k5o_e_ctx_int(&s, 1, 30);
    if (e->ctime) k5o_e_ctx_time(&s, 2, e->ctime);
    if (e->cusec) k5o_e_ctx_int(&s, 3, e->cusec);
    k5o_e_ctx_time(&s, 4, e->stime);
    k5o_e_ctx_int(&s, 5, e->susec);
    k5o_e_ctx_int(&s, 6, (i64)e->error);
    if (e->client) { e_realm(&s, 7, &e->client->realm); k5o_e_ctx_princ(&s, 8, e->client); }
    if (!e->server) { k5w_free(&s); return ASN1_MISSING_FIELD; }
    e_realm(&s, 9, &e->server->realm);
    k5o_e_ctx_princ(&s, 10, e->server);
    if (e->text.length) k5o_e_ctx_str(&s, 11, e->text.data, e->text.length);
    if (e->e_data.length) k5o_e_ctx_oct(&s, 12, e->e_data.data, e->e_data.length);
    return close_app(&s, 0x7e, out);
}
krb5_error_code k5o_dec_error(const krb5_data *in, krb5_error **out) {
    k5r s;
    *out = 0;
    krb5_error_code rc = open_app(in, 0x7e, &s);
    if (rc) return rc;
    if ((rc = d_pvno_type(&s, 0, 1, 30))) return rc;
    krb5_error *e = calloc(1, sizeof *e);
    if (!e) return ENOMEM_;
    e->magic = KV5M_(22);
    i64 cusec = 0, susec = 0, code = 0;
    krb5_data cr = {0}, sr = {0};
    if ((rc = k5o_d_ctx_time(&s, 2, &e->ctime, 1)) || (rc = k5o_d_ctx_int(&s, 3, &cusec, 1, 0))
        || (rc = k5o_d_ctx_time(&s, 4, &e->stime, 0)) || (rc = k5o_d_ctx_int(&s, 5, &susec, 0, 0))
        || (rc = k5o_d_ctx_int(&s, 6, &code, 0, 0)) || (rc = k5o_d_ctx_str(&s, 7, &cr, 1))
        || (rc = k5o_d_ctx_princ(&s, 8, &e->client, &cr, 1)) || (rc = k5o_d_ctx_str(&s, 9, &sr, 0))
        || (rc = k5o_d_ctx_princ(&s, 10, &e->server, &sr, 0)) || (rc = k5o_d_ctx_str(&s, 11, &e->text, 1))
        || (rc = k5o_d_ctx_oct(&s, 12, &e->e_data, 1))) {
        free(cr.data); free(sr.data);
        krb5_free_error(0, e);
        return rc;
    }
    free(cr.data); free(sr.data);
    e->cusec = (krb5_int32)cusec;
    e->susec = (krb5_int32)susec;
    e->error = (krb5_ui_4)code;
    *out = e;
    return 0;
}

/* ===================================================================================================== KDC-REQ / KDC-REP */
krb5_error_code k5o_enc_kdc_req_body(const k5o_kdc_req *q, krb5_data *out) {
    k5w s = {0};
    k5o_e_ctx_flags(&s, 0, q->kdc_options);
    if (q->client && q->msg_type == 10) k5o_e_ctx_princ(&s, 1, q->client);
    e_realm(&s, 2, &q->server->realm);
    k5o_e_ctx_princ(&s, 3, q->server);
    if (q->from) k5o_e_ctx_time(&s, 4, q->from);
    k5o_e_ctx_time(&s, 5, q->till);
    if (q->rtime) k5o_e_ctx_time(&s, 6, q->rtime);
    k5o_e_ctx_int(&s, 7, q->nonce);
    k5w et = {0}, es = {0};
    for (int i = 0; i < q->nktype; i++) k5o_e_int(&et, q->ktype[i]);
    k5w_wrap(&es, 0x30, &et);
    k5w_wrap(&s, 0xa8, &es);
    if (q->addresses && q->addresses[0]) k5o_e_ctx_addrs(&s, 9, q->addresses);
    if (q->second_ticket && q->second_ticket[0]) {
        k5w ts = {0}, tq = {0};
        for (krb5_ticket **t = q->second_ticket; *t; t++) k5o_e_ticket(&ts, *t);
        k5w_wrap(&tq, 0x30, &ts);
        k5w_wrap(&s, 0xab, &tq);
    }
    k5w o = {0};
    k5w_wrap(&o, 0x30, &s);
    return k5w_done(&o, out);
}
krb5_error_code k5o_enc_kdc_req(const k5o_kdc_req *q, const krb5_data *body, krb5_data *out) {
    k5w s = {0};
    k5o_e_ctx_int(&s, 1, 5);
    k5o_e_ctx_int(&s, 2, q->msg_type);
    if (q->padata && q->padata[0]) {
        k5w ps = {0};
        for (krb5_pa_data **p = q->padata; *p; p++) {
            k5w e = {0};
            k5o_e_ctx_int(&e, 1, (*p)->pa_type);
            k5o_e_ctx_oct(&e, 2, (*p)->contents, (*p)->length);
            k5w_wrap(&ps, 0x30, &e);
        }
        k5w pq = {0};
        k5w_wrap(&pq, 0x30, &ps);
        k5w_wrap(&s, 0xa3, &pq);
    }
    k5w b = {0};
    k5w_raw(&b, body->data, body->length);
    k5w_wrap(&s, 0xa4, &b);
    return close_app(&s, (u8)(0x60 + q->msg_type), out);
}
void k5o_free_padata(krb5_pa_data **v) {
    if (!v) return;
    for (krb5_pa_data **p = v; *p; p++) { free((*p)->contents); free(*p); }
    free(v);
}
static krb5_error_code d_padata(k5r *s, krb5_pa_data ***out) {
    *out = 0;
    int n = 0;
    krb5_pa_data **v = calloc(1, sizeof *v);
    if (!v) return ENOMEM_;
    while (s->n) {
        k5r e;
        i64 t = 0;
        krb5_data d = {0};
        krb5_error_code rc;
        if ((rc = k5r_take(s, 0x30, &e)) || (rc = k5o_d_ctx_int(&e, 1, &t, 0, 0)) || (rc = k5o_d_ctx_oct(&e, 2, &d, 1))) {
            k5o_free_padata(v);
            return rc;
        }
        krb5_pa_data *p = calloc(1, sizeof *p);
        krb5_pa_data **nv = p ? realloc(v, (size_t)(n + 2) * sizeof *nv) : 0;
        if (!nv) { free(p); free(d.data); k5o_free_padata(v); return ENOMEM_; }
        p->magic = KV5M_(18);
        p->pa_type = (krb5_preauthtype)t;
        p->length = d.length;
        p->contents = (krb5_octet *)d.data;
        v = nv;
        v[n++] = p;
        v[n] = 0;
    }
    *out = v;
    return 0;
}
krb5_error_code k5o_dec_padata_seq(const krb5_data *in, krb5_pa_data ***out) {
    k5r r = {(const u8 *)in->data, in->length}, s;
    *out = 0;
    krb5_error_code rc = k5r_take(&r, 0x30, &s);
    return rc ? rc : d_padata(&s, out);
}
void k5o_free_kdc_rep(krb5_kdc_rep *r) {
    if (!r) return;
    k5o_free_padata(r->padata);
    krb5_free_principal(0, r->client);
    krb5_free_ticket(0, r->ticket);
    free(r->enc_part.ciphertext.data);
    k5o_free_enc_kdc_rep_part(r->enc_part2);
    free(r);
}
krb5_error_code k5o_dec_kdc_rep(const krb5_data *in, krb5_kdc_rep **out) {
    *out = 0;
    int mt = k5o_msg_type(in);
    if (mt != 11 && mt != 13) return KRB5KRB_AP_ERR_MSG_TYPE;
    k5r s, x;
    krb5_error_code rc = open_app(in, (u8)(0x60 + mt), &s);
    if (rc) return rc;
    if ((rc = d_pvno_type(&s, 0, 1, mt))) return rc;
    krb5_kdc_rep *r = calloc(1, sizeof *r);
    if (!r) return ENOMEM_;
    r->magic = KV5M_(21);
    r->msg_type = mt;
    krb5_data cr = {0};
    int h = k5r_ctx(&s, 2, &x);
    if (h < 0) rc = ASN1_OVERRUN;
    else if (h) { k5r ps; rc = k5r_take(&x, 0x30, &ps); if (!rc) rc = d_padata(&ps, &r->padata); }
    k5r tk;
    if (!rc) rc = k5o_d_ctx_str(&s, 3, &cr, 0);
    if (!rc) rc = k5o_d_ctx_princ(&s, 4, &r->client, &cr, 0);
    if (!rc) rc = d_ctx(&s, 5, &tk, 0);
    if (!rc) rc = k5o_d_ticket(&tk, &r->ticket);
    if (!rc) rc = k5o_d_ctx_encdata(&s, 6, &r->enc_part);
    free(cr.data);
    if (rc) { k5o_free_kdc_rep(r); return rc; }
    *out = r;
    return 0;
}
void k5o_free_enc_kdc_rep_part(krb5_enc_kdc_rep_part *p) {
    if (!p) return;
    krb5_free_keyblock(0, p->session);
    if (p->last_req) { for (krb5_last_req_entry **l = p->last_req; *l; l++) free(*l); free(p->last_req); }
    krb5_free_principal(0, p->server);
    krb5_free_addresses(0, p->caddrs);
    k5o_free_padata(p->enc_padata);
    free(p);
}
krb5_error_code k5o_dec_enc_kdc_rep_part(const krb5_data *in, krb5_enc_kdc_rep_part **out) {
    *out = 0;
    int mt = k5o_msg_type(in);
    /* o MIT aceita a parte do TGS no lugar da do AS (e o contrário): alguns KDCs mandam a errada */
    if (mt != 25 && mt != 26) return ASN1_BAD_ID;
    k5r s, lr, ls;
    krb5_error_code rc = open_app(in, (u8)(0x60 + mt), &s);
    if (rc) return rc;
    krb5_enc_kdc_rep_part *p = calloc(1, sizeof *p);
    if (!p) return ENOMEM_;
    p->magic = KV5M_(20);
    p->msg_type = mt;
    krb5_data sr = {0};
    i64 nonce = 0;
    rc = k5o_d_ctx_key(&s, 0, &p->session, 0);
    if (!rc) rc = d_ctx(&s, 1, &lr, 0);
    if (!rc) rc = k5r_take(&lr, 0x30, &ls);
    int n = 0;
    if (!rc) { p->last_req = calloc(1, sizeof *p->last_req); if (!p->last_req) rc = ENOMEM_; }
    while (!rc && ls.n) {
        k5r e;
        i64 t = 0;
        krb5_last_req_entry *l = calloc(1, sizeof *l);
        if (!l) { rc = ENOMEM_; break; }
        if ((rc = k5r_take(&ls, 0x30, &e)) || (rc = k5o_d_ctx_int(&e, 0, &t, 0, 0)) || (rc = k5o_d_ctx_time(&e, 1, &l->value, 0))) { free(l); break; }
        l->magic = KV5M_(17);
        l->lr_type = (krb5_int32)t;
        krb5_last_req_entry **nv = realloc(p->last_req, (size_t)(n + 2) * sizeof *nv);
        if (!nv) { free(l); rc = ENOMEM_; break; }
        p->last_req = nv;
        p->last_req[n++] = l;
        p->last_req[n] = 0;
    }
    if (!rc) rc = k5o_d_ctx_int(&s, 2, &nonce, 0, 0);
    if (!rc) rc = k5o_d_ctx_time(&s, 3, &p->key_exp, 1);
    if (!rc) rc = k5o_d_ctx_flags(&s, 4, &p->flags, 0);
    if (!rc) rc = k5o_d_ctx_time(&s, 5, &p->times.authtime, 0);
    if (!rc) rc = k5o_d_ctx_time(&s, 6, &p->times.starttime, 1);
    if (!rc) rc = k5o_d_ctx_time(&s, 7, &p->times.endtime, 0);
    if (!rc) rc = k5o_d_ctx_time(&s, 8, &p->times.renew_till, 1);
    if (!rc) rc = k5o_d_ctx_str(&s, 9, &sr, 0);
    if (!rc) rc = k5o_d_ctx_princ(&s, 10, &p->server, &sr, 0);
    if (!rc) rc = k5o_d_ctx_addrs(&s, 11, &p->caddrs);
    k5r pd;
    int h = rc ? 0 : k5r_ctx(&s, 12, &pd);
    if (h < 0) rc = ASN1_OVERRUN;
    else if (h) { k5r ps; rc = k5r_take(&pd, 0x30, &ps); if (!rc) rc = d_padata(&ps, &p->enc_padata); }
    free(sr.data);
    if (rc) { k5o_free_enc_kdc_rep_part(p); return rc; }
    p->nonce = (krb5_int32)nonce;
    *out = p;
    return 0;
}
krb5_error_code k5o_enc_pa_enc_ts(krb5_timestamp t, krb5_int32 usec, krb5_data *out) {
    k5w s = {0}, o = {0};
    k5o_e_ctx_time(&s, 0, t);
    k5o_e_ctx_int(&s, 1, usec);
    k5w_wrap(&o, 0x30, &s);
    return k5w_done(&o, out);
}
krb5_error_code k5o_dec_etype_info(const krb5_data *in, int v2, const krb5_enctype *ok, int nok, krb5_enctype *et, krb5_data *salt) {
    k5r r = {(const u8 *)in->data, in->length}, s;
    memset(salt, 0, sizeof *salt);
    krb5_error_code rc = k5r_take(&r, 0x30, &s);
    if (rc) return rc;
    while (s.n) {
        k5r e;
        i64 t = 0;
        krb5_data sl = {0};
        if ((rc = k5r_take(&s, 0x30, &e)) || (rc = k5o_d_ctx_int(&e, 0, &t, 0, 0))) return rc;
        rc = v2 ? k5o_d_ctx_str(&e, 1, &sl, 1) : k5o_d_ctx_oct(&e, 1, &sl, 1);
        if (rc) return rc;
        for (int i = 0; i < nok; i++)
            if (ok[i] == t) {
                *et = (krb5_enctype)t;
                *salt = sl;
                if (!salt->data) salt->length = (unsigned)-1;           /* sem sal: o padrão do principal */
                return 0;
            }
        free(sl.data);
    }
    return K5E(14);                                                     /* KDC_ERR_ETYPE_NOSUPP */
}
