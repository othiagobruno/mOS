/*
 * mOS libSystem — SecCertificate: o resto da API (SecCertificatePriv.h e SecCertificateInternal.h) e as verificações
 * por certificado SecPolicyCheckCert* (SecPolicyInternal.h).
 *
 * O SecCertificateRef do mOS é o próprio DER num CFData (security.c). Tudo aqui é lido do DER: o x509_parse do kernel
 * (kernel/net/x509.c, compilado em sectrust.c) dá os campos principais e um leitor DER pequeno, deste arquivo, percorre
 * os nomes X.501, a lista de extensões e os GeneralNames. Os resumos SHA-1/SHA-256 são as funções do TLS do kernel
 * (ck_crypto.c).
 *
 * As funções "Get" do macOS devolvem um objeto que pertence ao certificado (sem +1). Aqui o objeto fica associado ao
 * próprio CFData do certificado (objc_setAssociatedObject, retido) e é solto junto com ele.
 *
 * Diferenças medidas contra o comportamento documentado:
 *  - GetNormalizedIssuerContent/SubjectContent são o conteúdo do Name normalizado de seccert.c (PrintableString em
 *    maiúsculas, espaços compactados); CopyIssuerSHA1/SHA256Digest são o hash do emissor como está, com o cabeçalho
 *    do SEQUENCE (medido no macOS 26, tools/secnormtest.sh);
 *  - os algoritmos de assinatura reconhecidos são os de PKCS#1 (MD2, MD4, MD5, SHA-1, SHA-2) e de ECDSA (SHA-1, SHA-2).
 */
#define MOS_HOST_TEST 1
#include "sys.h"
#include "kshim/crypto.h"
#include "kshim/x509.h"

typedef void *id_;
typedef int OSStatus;
typedef unsigned char Boolean;
void *malloc(size_t n);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);
int memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
int cx_snprintf(char *buf, size_t n, const char *fmt, ...);

extern const char kCFTypeArrayCallBacks[];
extern const char kCFTypeDictionaryKeyCallBacks[];
extern const char kCFTypeDictionaryValueCallBacks[];
id_ objc_msgSend(id_ self, void *op, ...);
void *sel_registerName(const char *name);
void *cx_class_named(const char *name);
id_ objc_retain(id_ o);
void objc_setAssociatedObject(id_ o, const void *k, id_ v, u64 policy);
id_ objc_getAssociatedObject(id_ o, const void *k);
#define MSG0(T, o, s) ((T (*)(id_, void *))objc_msgSend)((id_)(o), sel_registerName(s))
#define MSG1(T, o, s, a) ((T (*)(id_, void *, __typeof__(a)))objc_msgSend)((id_)(o), sel_registerName(s), (a))
id_ CFDictionaryGetValue(id_ d, id_ key);
id_ CFDictionaryCreateMutable(void *alloc, long cap, const void *kcb, const void *vcb);
void CFDictionarySetValue(id_ d, id_ key, id_ val);
id_ CFArrayCreateMutable(void *alloc, long cap, const void *cb);
void CFArrayAppendValue(id_ a, id_ v);
long CFArrayGetCount(id_ a);
id_ CFArrayGetValueAtIndex(id_ a, long i);
u8 CFEqual(id_ a, id_ b);
u64 CFGetTypeID(id_ o);
u64 CFDataGetTypeID(void);
u64 CFArrayGetTypeID(void);
u64 CFStringGetTypeID(void);
u64 CFNumberGetTypeID(void);
u64 CFDateGetTypeID(void);
u64 CFDictionaryGetTypeID(void);
long CFDataGetLength(id_ d);
const u8 *CFDataGetBytePtr(id_ d);
id_ cx_data_new(const void *b, u64 n);
u8 CFNumberGetValue(id_ n, long type, void *out);
id_ CFNumberCreate(void *alloc, long type, const void *p);
double CFDateGetAbsoluteTime(id_ d);
double CFAbsoluteTimeGetCurrent(void);
id_ CFURLCreateWithBytes(void *alloc, const u8 *b, long n, u32 enc, id_ base);
void CFRelease(id_ o);
id_ CFRetain(id_ o);
id_ SecCertificateCopyKey(id_ cert);
id_ SecCertificateCopySerialNumberData(id_ cert, id_ *err);
id_ SecCertificateCopySubjectSummary(id_ cert);
id_ SecCertificateCreateWithData(void *alloc, id_ der);
extern void *kCFBooleanTrue;
extern const void *kSecClass, *kSecClassCertificate, *kSecAttrCertificateType, *kSecAttrCertificateEncoding,
    *kSecAttrLabel, *kSecAttrSubject, *kSecAttrIssuer, *kSecAttrSerialNumber, *kSecAttrSubjectKeyID,
    *kSecAttrPublicKeyHash, *kSecValueData, *kSecAttrKeyTypeRSA, *kSecAttrKeyTypeEC, *kSecAttrKeyTypeECSECPrimeRandom;
#define K_(v) ((id_)(v))
#define errSecSuccess 0
#define errSecParam (-50)

#define CF_NUMBER_SINT64 4
#define CF_NUMBER_SINT32 3
#define CF_NUMBER_DOUBLE 13
#define UTF8_ENC 0x08000100u

/* ================================================================ leitor DER */
typedef struct { const u8 *p, *end; } dr;
/* um TLV com tag de um byte e comprimento definido (até 4 bytes); o conteúdo em v e n e, se pedido, o TLV inteiro */
static int dget(dr *r, u8 *tag, const u8 **v, u32 *n, const u8 **whole, u32 *wn) {
    if (r->end - r->p < 2) return 0;
    const u8 *s = r->p;
    u8 t = *r->p++;
    if ((t & 0x1f) == 0x1f) return 0;
    u32 len = *r->p++;
    if (len & 0x80) {
        int k = (int)(len & 0x7f);
        if (k < 1 || k > 4 || r->end - r->p < k) return 0;
        len = 0;
        while (k--) len = len << 8 | *r->p++;
    }
    if ((u32)(r->end - r->p) < len) return 0;
    if (tag) *tag = t;
    if (v) *v = r->p;
    if (n) *n = len;
    r->p += len;
    if (whole) *whole = s;
    if (wn) *wn = (u32)(r->p - s);
    return 1;
}
static int dexpect(dr *r, u8 tag, dr *in) {
    dr save = *r;
    u8 t;
    const u8 *v;
    u32 n;
    if (!dget(r, &t, &v, &n, 0, 0) || t != tag) { *r = save; return 0; }
    if (in) { in->p = v; in->end = v + n; }
    return 1;
}

/* as partes do certificado que o x509_cert_t não guarda */
typedef struct {
    const u8 *tbs, *tbs_end;
    int version;                       /* 1, 2 ou 3 */
    const u8 *sigalg_oid; u32 sigalg_oid_len;
    const u8 *ext, *ext_end;           /* conteúdo de SEQUENCE OF Extension (NULL sem extensões) */
    int has_uids;
} cert_parts;
static int is_cert(id_ c) { return c && CFGetTypeID(c) == CFDataGetTypeID() && CFDataGetLength(c) > 4 && CFDataGetBytePtr(c)[0] == 0x30; }
static int parts_of(id_ c, cert_parts *cp) {
    memset(cp, 0, sizeof *cp);
    if (!is_cert(c)) return 0;
    dr r = {CFDataGetBytePtr(c), CFDataGetBytePtr(c) + CFDataGetLength(c)}, cert, tbs, alg;
    if (!dexpect(&r, 0x30, &cert) || !dexpect(&cert, 0x30, &tbs)) return 0;
    cp->tbs = tbs.p; cp->tbs_end = tbs.end;
    if (dexpect(&cert, 0x30, &alg)) {
        u8 t; const u8 *v; u32 n;
        if (dget(&alg, &t, &v, &n, 0, 0) && t == 0x06) { cp->sigalg_oid = v; cp->sigalg_oid_len = n; }
    }
    dr ver;
    cp->version = 1;
    if (dexpect(&tbs, 0xa0, &ver)) {
        u8 t; const u8 *v; u32 n;
        if (dget(&ver, &t, &v, &n, 0, 0) && t == 0x02 && n == 1) cp->version = v[0] + 1;
    }
    for (int i = 0; i < 6; i++) if (!dget(&tbs, 0, 0, 0, 0, 0)) return 0;   /* serial, alg, issuer, validity, subject, spki */
    while (tbs.p < tbs.end) {
        u8 t; const u8 *v; u32 n;
        if (!dget(&tbs, &t, &v, &n, 0, 0)) break;
        if (t == 0x81 || t == 0xa1 || t == 0x82 || t == 0xa2) cp->has_uids = 1;
        if (t == 0xa3) {
            dr e = {v, v + n}, seq;
            if (dexpect(&e, 0x30, &seq)) { cp->ext = seq.p; cp->ext_end = seq.end; }
        }
    }
    return 1;
}
static int parse_x(id_ c, x509_cert_t *x) { return is_cert(c) && !x509_parse(x, CFDataGetBytePtr(c), (u32)CFDataGetLength(c)); }

/* uma extensão pelo OID (conteúdo DER do OID); valor = conteúdo do OCTET STRING extnValue. Devolve quantas achou. */
static int find_ext(const cert_parts *cp, const u8 *oid, u32 on, const u8 **val, u32 *vn, int *crit) {
    if (!cp->ext) return 0;
    dr r = {cp->ext, cp->ext_end}, e;
    int found = 0;
    while (dexpect(&r, 0x30, &e)) {
        u8 t; const u8 *v; u32 n;
        if (!dget(&e, &t, &v, &n, 0, 0) || t != 0x06) continue;
        if (n != on || memcmp(v, oid, on)) continue;
        int c = 0;
        u8 t2; const u8 *v2; u32 n2;
        if (!dget(&e, &t2, &v2, &n2, 0, 0)) continue;
        if (t2 == 0x01) { c = n2 == 1 && v2[0]; if (!dget(&e, &t2, &v2, &n2, 0, 0)) continue; }
        if (t2 != 0x04) continue;
        if (!found) { if (val) *val = v2; if (vn) *vn = n2; if (crit) *crit = c; }
        found++;
    }
    return found;
}

static const u8 OID_CN[] = {0x55, 0x04, 0x03}, OID_C[] = {0x55, 0x04, 0x06}, OID_O[] = {0x55, 0x04, 0x0a},
                OID_OU[] = {0x55, 0x04, 0x0b}, OID_EMAIL[] = {0x2a, 0x86, 0x48, 0x86, 0xf7, 0x0d, 0x01, 0x09, 0x01};
static const u8 OID_SKI[] = {0x55, 0x1d, 0x0e}, OID_SAN[] = {0x55, 0x1d, 0x11}, OID_CRLDP[] = {0x55, 0x1d, 0x1f},
                OID_CERTPOL[] = {0x55, 0x1d, 0x20}, OID_AKI[] = {0x55, 0x1d, 0x23}, OID_EKU[] = {0x55, 0x1d, 0x25},
                OID_AIA[] = {0x2b, 0x06, 0x01, 0x05, 0x05, 0x07, 0x01, 0x01},
                OID_AD_OCSP[] = {0x2b, 0x06, 0x01, 0x05, 0x05, 0x07, 0x30, 0x01},
                OID_AD_CAISSUERS[] = {0x2b, 0x06, 0x01, 0x05, 0x05, 0x07, 0x30, 0x02},
                OID_OCSP_NOCHECK[] = {0x2b, 0x06, 0x01, 0x05, 0x05, 0x07, 0x30, 0x01, 0x05},
                OID_NT_PRINCIPAL[] = {0x2b, 0x06, 0x01, 0x04, 0x01, 0x82, 0x37, 0x14, 0x02, 0x03};

/* ================================================================ texto */
static id_ str_bytes(const u8 *b, u32 n) {
    char *t = malloc(n + 1);
    if (!t) return 0;
    memcpy(t, b, n);
    t[n] = 0;
    id_ r = MSG1(id_, (id_)cx_class_named("NSString"), "stringWithUTF8String:", t);
    free(t);
    return r ? objc_retain(r) : 0;
}
static id_ str_c(const char *s) { return str_bytes((const u8 *)s, (u32)strlen(s)); }
/* uma string de diretório (UTF8, Printable, IA5, T61/Teletex, Visible, BMP, Universal) como CFString */
static id_ dirstring(u8 tag, const u8 *v, u32 n) {
    if (tag == 0x1e || tag == 0x1c) {                      /* BMPString (UCS-2 BE) e UniversalString (UCS-4 BE) */
        u32 w = tag == 0x1e ? 2 : 4;
        char *o = malloc(n * 2 + 4);
        if (!o) return 0;
        u32 k = 0;
        for (u32 i = 0; i + w <= n; i += w) {
            u32 c = w == 2 ? (u32)v[i] << 8 | v[i + 1] : (u32)v[i] << 24 | (u32)v[i + 1] << 16 | (u32)v[i + 2] << 8 | v[i + 3];
            if (c < 0x80) o[k++] = (char)c;
            else if (c < 0x800) { o[k++] = (char)(0xc0 | c >> 6); o[k++] = (char)(0x80 | (c & 0x3f)); }
            else if (c < 0x10000) { o[k++] = (char)(0xe0 | c >> 12); o[k++] = (char)(0x80 | (c >> 6 & 0x3f)); o[k++] = (char)(0x80 | (c & 0x3f)); }
            else { o[k++] = (char)(0xf0 | c >> 18); o[k++] = (char)(0x80 | (c >> 12 & 0x3f)); o[k++] = (char)(0x80 | (c >> 6 & 0x3f)); o[k++] = (char)(0x80 | (c & 0x3f)); }
        }
        id_ r = str_bytes((const u8 *)o, k);
        free(o);
        return r;
    }
    if (tag == 0x14) {                                     /* T61String: tratado como Latin-1, como faz o macOS */
        char *o = malloc(n * 2 + 1);
        if (!o) return 0;
        u32 k = 0;
        for (u32 i = 0; i < n; i++) {
            if (v[i] < 0x80) o[k++] = (char)v[i];
            else { o[k++] = (char)(0xc0 | v[i] >> 6); o[k++] = (char)(0x80 | (v[i] & 0x3f)); }
        }
        id_ r = str_bytes((const u8 *)o, k);
        free(o);
        return r;
    }
    return str_bytes(v, n);
}
/* os valores do atributo `oid` num Name (TLV completo do Name), na ordem do certificado */
static void name_values(const u8 *name, u32 nl, const u8 *oid, u32 on, id_ out) {
    dr r = {name, name + nl}, seq, set, atv;
    if (!dexpect(&r, 0x30, &seq)) return;
    while (dexpect(&seq, 0x31, &set))
        while (dexpect(&set, 0x30, &atv)) {
            u8 t; const u8 *v; u32 n;
            if (!dget(&atv, &t, &v, &n, 0, 0) || t != 0x06 || n != on || memcmp(v, oid, on)) continue;
            if (!dget(&atv, &t, &v, &n, 0, 0)) continue;
            id_ s = dirstring(t, v, n);
            if (s) { CFArrayAppendValue(out, s); CFRelease(s); }
        }
}
static id_ new_array(void) { return CFArrayCreateMutable(0, 0, &kCFTypeArrayCallBacks); }
static id_ nonempty(id_ a) {
    if (a && !CFArrayGetCount(a)) { CFRelease(a); return 0; }
    return a;
}
static id_ subject_values(id_ cert, const u8 *oid, u32 on) {
    x509_cert_t x;
    if (!parse_x(cert, &x)) return 0;
    id_ a = new_array();
    name_values(x.subject, x.subject_len, oid, on, a);
    return nonempty(a);
}

/* GeneralNames (conteúdo): cada nome com a tag de contexto `want` (0x80|n primitivo, 0xa0|n construído) */
typedef void (*gn_fn)(u8 tag, const u8 *v, u32 n, id_ out);
static void general_names(const u8 *gn, u32 n, u8 want, gn_fn fn, id_ out) {
    dr r = {gn, gn + n};
    u8 t; const u8 *v; u32 vn;
    while (dget(&r, &t, &v, &vn, 0, 0)) if (t == want) fn(t, v, vn, out);
}
static void gn_string(u8 t, const u8 *v, u32 n, id_ out) { (void)t; id_ s = str_bytes(v, n); if (s) { CFArrayAppendValue(out, s); CFRelease(s); } }
static void gn_data(u8 t, const u8 *v, u32 n, id_ out) { (void)t; id_ d = cx_data_new(v, n); if (d) { CFArrayAppendValue(out, d); CFRelease(d); } }
static void gn_ip(u8 t, const u8 *v, u32 n, id_ out) {
    (void)t;
    char b[64];
    if (n == 4) cx_snprintf(b, sizeof b, "%u.%u.%u.%u", v[0], v[1], v[2], v[3]);
    else if (n == 16) {
        /* forma completa com zeros à esquerda tirados, sem compressão "::" (a mesma que o macOS mostra) */
        int k = 0;
        for (int i = 0; i < 8; i++) k += cx_snprintf(b + k, sizeof b - (size_t)k, i ? ":%x" : "%x", (unsigned)(v[2 * i] << 8 | v[2 * i + 1]));
    } else return;
    gn_string(0, (const u8 *)b, (u32)strlen(b), out);
}
/* otherName { type-id OID, [0] EXPLICIT valor }: o UPN do Windows (1.3.6.1.4.1.311.20.2.3) como UTF8String */
static void gn_ntprincipal(u8 t, const u8 *v, u32 n, id_ out) {
    (void)t;
    dr r = {v, v + n}, ex;
    u8 tg; const u8 *o; u32 on;
    if (!dget(&r, &tg, &o, &on, 0, 0) || tg != 0x06 || on != sizeof OID_NT_PRINCIPAL || memcmp(o, OID_NT_PRINCIPAL, on)) return;
    if (!dexpect(&r, 0xa0, &ex)) return;
    const u8 *sv; u32 sn;
    if (!dget(&ex, &tg, &sv, &sn, 0, 0)) return;
    id_ s = dirstring(tg, sv, sn);
    if (s) { CFArrayAppendValue(out, s); CFRelease(s); }
}
static id_ san_values(id_ cert, u8 want, gn_fn fn) {
    x509_cert_t x;
    if (!parse_x(cert, &x) || !x.san) return 0;
    id_ a = new_array();
    general_names(x.san, x.san_len, want, fn, a);
    return nonempty(a);
}

/* objeto "Get" (sem +1) guardado no próprio certificado */
static id_ keep(id_ cert, const void *key, id_ v) {
    if (!v) return 0;
    objc_setAssociatedObject(cert, key, v, 1 /* OBJC_ASSOCIATION_RETAIN_NONATOMIC */);
    CFRelease(v);
    return v;
}
#define CACHED(cert, key) do { id_ c_ = objc_getAssociatedObject((cert), (key)); if (c_) return c_; } while (0)

/* ================================================================ bytes, PEM, resumos */
long SecCertificateGetLength(id_ cert) { return is_cert(cert) ? CFDataGetLength(cert) : 0; }
const u8 *SecCertificateGetBytePtr(id_ cert) { return is_cert(cert) ? CFDataGetBytePtr(cert) : 0; }
id_ SecCertificateCreateWithBytes(void *alloc, const u8 *b, long n) {
    if (!b || n < 4) return 0;
    id_ d = cx_data_new(b, (u64)n);
    id_ c = d ? SecCertificateCreateWithData(alloc, d) : 0;
    if (d) CFRelease(d);
    return c;
}
static int b64v(int c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}
/* o primeiro bloco "-----BEGIN CERTIFICATE-----" (ou TRUSTED/X509 CERTIFICATE) do texto PEM */
id_ SecCertificateCreateWithPEM(void *alloc, id_ pem) {
    if (!pem || CFGetTypeID(pem) != CFDataGetTypeID()) return 0;
    const u8 *p = CFDataGetBytePtr(pem), *end = p + CFDataGetLength(pem);
    const u8 *s = 0;
    for (const u8 *q = p; q + 11 <= end; q++)
        if (!memcmp(q, "-----BEGIN ", 11)) {
            const u8 *e = q + 11;
            while (e < end && *e != '\n') e++;
            u32 ln = (u32)(e - q);
            for (u32 i = 0; i + 11 <= ln; i++) if (!memcmp(q + i, "CERTIFICATE", 11)) { s = e; break; }
            if (s) break;
        }
    if (!s) return 0;
    u8 *out = malloc((size_t)(end - s));
    if (!out) return 0;
    u32 k = 0, acc = 0;
    int bits = 0;
    for (const u8 *q = s; q < end; q++) {
        if (*q == '-') break;
        int v = b64v(*q);
        if (v < 0) continue;
        acc = acc << 6 | (u32)v;
        bits += 6;
        if (bits >= 8) { bits -= 8; out[k++] = (u8)(acc >> bits); }
    }
    id_ c = SecCertificateCreateWithBytes(alloc, out, k);
    free(out);
    return c;
}
static id_ sha1_data(const u8 *b, u32 n) { u8 h[20]; sha1(b, n, h); return cx_data_new(h, 20); }
static id_ sha256_data(const u8 *b, u32 n) { u8 h[32]; sha256(b, n, h); return cx_data_new(h, 32); }
id_ SecCertificateCopySHA256Digest(id_ cert) { return is_cert(cert) ? sha256_data(CFDataGetBytePtr(cert), (u32)CFDataGetLength(cert)) : 0; }
static const char k_sha1;
id_ SecCertificateGetSHA1Digest(id_ cert) {
    if (!is_cert(cert)) return 0;
    CACHED(cert, &k_sha1);
    return keep(cert, &k_sha1, sha1_data(CFDataGetBytePtr(cert), (u32)CFDataGetLength(cert)));
}
id_ SecCertificateCopySHA1Digest(id_ cert) { id_ d = SecCertificateGetSHA1Digest(cert); return d ? CFRetain(d) : 0; }
/* conteúdo do Name (sem o cabeçalho do SEQUENCE) */
static int name_content(const u8 *name, u32 nl, const u8 **c, u32 *cn) {
    dr r = {name, name + nl}, in;
    if (!dexpect(&r, 0x30, &in)) return 0;
    *c = in.p;
    *cn = (u32)(in.end - in.p);
    return 1;
}
id_ SecCertificateCopyIssuerSHA1Digest(id_ cert) { x509_cert_t x; return parse_x(cert, &x) ? sha1_data(x.issuer, x.issuer_len) : 0; }
id_ SecCertificateCopyIssuerSHA256Digest(id_ cert) { x509_cert_t x; return parse_x(cert, &x) ? sha256_data(x.issuer, x.issuer_len) : 0; }
id_ SecCertificateCopySubjectPublicKeyInfoSHA1Digest(id_ cert) { x509_cert_t x; return parse_x(cert, &x) ? sha1_data(x.spki, x.spki_len) : 0; }
id_ SecCertificateCopySubjectPublicKeyInfoSHA256Digest(id_ cert) { x509_cert_t x; return parse_x(cert, &x) ? sha256_data(x.spki, x.spki_len) : 0; }
/* a chave pública "pura": o conteúdo do BIT STRING subjectPublicKey sem o byte de bits não usados */
static int spk_bits(const x509_cert_t *x, const u8 **b, u32 *n) {
    dr r = {x->spki, x->spki + x->spki_len}, in;
    if (!dexpect(&r, 0x30, &in) || !dget(&in, 0, 0, 0, 0, 0)) return 0;
    u8 t; const u8 *v; u32 vn;
    if (!dget(&in, &t, &v, &vn, 0, 0) || t != 0x03 || vn < 1) return 0;
    *b = v + 1;
    *n = vn - 1;
    return 1;
}
id_ SecCertificateCopyPublicKeySHA1Digest(id_ cert) {
    x509_cert_t x; const u8 *b; u32 n;
    return parse_x(cert, &x) && spk_bits(&x, &b, &n) ? sha1_data(b, n) : 0;
}
id_ SecCertificateCopyPublicKeySHA1DigestFromCertificateData(void *alloc, id_ der) {
    (void)alloc;
    return SecCertificateCopyPublicKeySHA1Digest(der);
}
id_ SecCertificateCopyIssuerSequence(id_ cert) { x509_cert_t x; return parse_x(cert, &x) ? cx_data_new(x.issuer, x.issuer_len) : 0; }
id_ SecCertificateCopySubjectSequence(id_ cert) { x509_cert_t x; return parse_x(cert, &x) ? cx_data_new(x.subject, x.subject_len) : 0; }
static const char k_niss, k_nsub, k_ski, k_aki, k_caiss, k_ocsp, k_crldp;
id_ SecCertificateCopyNormalizedIssuerSequence(id_ cert);
id_ SecCertificateCopyNormalizedSubjectSequence(id_ cert);
/* o conteúdo (sem o cabeçalho do SEQUENCE) da sequência normalizada */
static id_ norm_content(id_ seq) {
    const u8 *c; u32 n;
    id_ r = seq && name_content(CFDataGetBytePtr(seq), (u32)CFDataGetLength(seq), &c, &n) ? cx_data_new(c, n) : 0;
    if (seq) CFRelease(seq);
    return r;
}
id_ SecCertificateGetNormalizedIssuerContent(id_ cert) {
    x509_cert_t x;
    if (!parse_x(cert, &x)) return 0;
    CACHED(cert, &k_niss);
    id_ d = norm_content(SecCertificateCopyNormalizedIssuerSequence(cert));
    return d ? keep(cert, &k_niss, d) : 0;
}
id_ SecCertificateGetNormalizedSubjectContent(id_ cert) {
    x509_cert_t x;
    if (!parse_x(cert, &x)) return 0;
    CACHED(cert, &k_nsub);
    id_ d = norm_content(SecCertificateCopyNormalizedSubjectSequence(cert));
    return d ? keep(cert, &k_nsub, d) : 0;
}
id_ SecCertificateCopySerialNumber_ios(id_ cert) { return SecCertificateCopySerialNumberData(cert, 0); }
id_ SecCertificateCopyPublicKey_ios(id_ cert) { return SecCertificateCopyKey(cert); }

/* ================================================================ nomes */
id_ SecCertificateCopyCommonNames(id_ cert) { return subject_values(cert, OID_CN, sizeof OID_CN); }
id_ SecCertificateCopyOrganization(id_ cert) { return subject_values(cert, OID_O, sizeof OID_O); }
id_ SecCertificateCopyOrganizationalUnit(id_ cert) { return subject_values(cert, OID_OU, sizeof OID_OU); }
id_ SecCertificateCopyCountry(id_ cert) { return subject_values(cert, OID_C, sizeof OID_C); }
/* o nome da empresa é o primeiro O do assunto */
id_ SecCertificateCopyCompanyName(id_ cert) {
    id_ a = SecCertificateCopyOrganization(cert);
    id_ s = a ? CFRetain(CFArrayGetValueAtIndex(a, 0)) : 0;
    if (a) CFRelease(a);
    return s;
}
id_ SecCertificateCopyIssuerSummary(id_ cert) {
    x509_cert_t x;
    if (!parse_x(cert, &x)) return 0;
    id_ a = new_array();
    name_values(x.issuer, x.issuer_len, OID_CN, sizeof OID_CN, a);
    if (!CFArrayGetCount(a)) name_values(x.issuer, x.issuer_len, OID_O, sizeof OID_O, a);
    if (!CFArrayGetCount(a)) name_values(x.issuer, x.issuer_len, OID_OU, sizeof OID_OU, a);
    id_ s = CFArrayGetCount(a) ? CFRetain(CFArrayGetValueAtIndex(a, CFArrayGetCount(a) - 1)) : 0;
    CFRelease(a);
    return s;
}
/* o rótulo de um certificado no Keychain: o resumo do assunto (CN, e-mail, SAN, O, OU) */
id_ SecCertificateInferLabel(id_ cert) { return SecCertificateCopySubjectSummary(cert); }
id_ SecCertificateCopyDNSNamesFromSAN(id_ cert) { return san_values(cert, 0x82, gn_string); }
/* sem dNSName no SAN, o CN que tem forma de nome de host (só letras, dígitos, '-', '.', '*' e ao menos um '.') */
static int hostish(const char *s) {
    int dot = 0;
    if (!s || !*s) return 0;
    for (; *s; s++) {
        char c = *s;
        if (c == '.') dot = 1;
        else if (!((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '-' || c == '*')) return 0;
    }
    return dot;
}
id_ SecCertificateCopyDNSNames(id_ cert) {
    id_ a = SecCertificateCopyDNSNamesFromSAN(cert);
    if (a) return a;
    id_ cns = SecCertificateCopyCommonNames(cert);
    if (!cns) return 0;
    a = new_array();
    for (long i = 0; i < CFArrayGetCount(cns); i++) {
        id_ s = CFArrayGetValueAtIndex(cns, i);
        if (hostish(MSG0(const char *, s, "UTF8String"))) CFArrayAppendValue(a, s);
    }
    CFRelease(cns);
    return nonempty(a);
}
id_ SecCertificateCopyRFC822NamesFromSAN(id_ cert) { return san_values(cert, 0x81, gn_string); }
id_ SecCertificateCopyRFC822NamesFromSubject(id_ cert) { return subject_values(cert, OID_EMAIL, sizeof OID_EMAIL); }
id_ SecCertificateCopyRFC822Names(id_ cert) {
    id_ a = new_array(), s = SecCertificateCopyRFC822NamesFromSAN(cert), j = SecCertificateCopyRFC822NamesFromSubject(cert);
    for (long i = 0; s && i < CFArrayGetCount(s); i++) CFArrayAppendValue(a, CFArrayGetValueAtIndex(s, i));
    for (long i = 0; j && i < CFArrayGetCount(j); i++) CFArrayAppendValue(a, CFArrayGetValueAtIndex(j, i));
    if (s) CFRelease(s);
    if (j) CFRelease(j);
    return nonempty(a);
}
id_ SecCertificateCopyIPAddresses(id_ cert) { return san_values(cert, 0x87, gn_ip); }
id_ SecCertificateCopyIPAddressDatas(id_ cert) { return san_values(cert, 0x87, gn_data); }
id_ SecCertificateCopyURIs(id_ cert) { return san_values(cert, 0x86, gn_string); }
id_ SecCertificateCopyNTPrincipalNames(id_ cert) { return san_values(cert, 0xa0, gn_ntprincipal); }

/* ================================================================ extensões */
/* OID: CFData com o conteúdo DER, ou CFString com a forma pontuada */
static int oid_from_string(const char *s, u8 *out, u32 cap, u32 *n) {
    u64 arc[64];
    int na = 0;
    if (!s || !*s) return 0;
    while (*s && na < 64) {
        if (*s < '0' || *s > '9') return 0;
        u64 v = 0;
        while (*s >= '0' && *s <= '9') { v = v * 10 + (u64)(*s - '0'); if (v >> 56) return 0; s++; }
        arc[na++] = v;
        if (*s == '.') { s++; if (!*s) return 0; }
        else if (*s) return 0;
    }
    if (na < 2 || arc[0] > 2 || (arc[0] < 2 && arc[1] > 39)) return 0;
    u32 k = 0;
    for (int i = 1; i < na; i++) {
        u64 v = i == 1 ? arc[0] * 40 + arc[1] : arc[i];
        u8 tmp[10];
        int t = 0;
        do { tmp[t++] = (u8)(v & 0x7f); v >>= 7; } while (v);
        if (k + (u32)t > cap) return 0;
        while (t--) out[k++] = (u8)(tmp[t] | (t ? 0x80 : 0));
    }
    *n = k;
    return 1;
}
static int oid_arg(id_ o, u8 *buf, u32 cap, const u8 **b, u32 *n) {
    if (!o) return 0;
    if (CFGetTypeID(o) == CFDataGetTypeID()) { *b = CFDataGetBytePtr(o); *n = (u32)CFDataGetLength(o); return *n > 0; }
    if (CFGetTypeID(o) == CFStringGetTypeID() && oid_from_string(MSG0(const char *, o, "UTF8String"), buf, cap, n)) { *b = buf; return 1; }
    return 0;
}
id_ SecCertificateCreateOidDataFromString(void *alloc, id_ s) {
    (void)alloc;
    u8 b[256]; u32 n;
    if (!s || CFGetTypeID(s) != CFStringGetTypeID() || !oid_from_string(MSG0(const char *, s, "UTF8String"), b, sizeof b, &n)) return 0;
    return cx_data_new(b, n);
}
Boolean SecCertificateIsOidString(id_ s) {
    u8 b[256]; u32 n;
    return s && CFGetTypeID(s) == CFStringGetTypeID() && oid_from_string(MSG0(const char *, s, "UTF8String"), b, sizeof b, &n);
}
id_ SecCertificateCopyExtensionValue(id_ cert, id_ oid, Boolean *critical) {
    cert_parts cp; u8 buf[256]; const u8 *o, *v; u32 on, vn; int c = 0;
    if (critical) *critical = 0;
    if (!parts_of(cert, &cp) || !oid_arg(oid, buf, sizeof buf, &o, &on) || !find_ext(&cp, o, on, &v, &vn, &c)) return 0;
    if (critical) *critical = (Boolean)c;
    return cx_data_new(v, vn);
}
/* "Get": o valor fica associado ao certificado, um por OID pedido (a chave é o OID num CFString interno) */
id_ SecCertificateGetExtensionValue(id_ cert, id_ oid) {
    id_ v = SecCertificateCopyExtensionValue(cert, oid, 0);
    if (!v) return 0;
    static const char k_ext;
    id_ tab = objc_getAssociatedObject(cert, &k_ext);
    if (!tab) {
        tab = CFDictionaryCreateMutable(0, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        keep(cert, &k_ext, tab);
    }
    CFDictionarySetValue(tab, oid, v);
    CFRelease(v);
    return CFDictionaryGetValue(tab, oid);
}
Boolean SecCertificateHasExtensions(id_ cert) { cert_parts cp; return parts_of(cert, &cp) && cp.ext && cp.ext < cp.ext_end; }
Boolean SecCertificateHasUniqueIdentifiers(id_ cert) { cert_parts cp; return parts_of(cert, &cp) && cp.has_uids; }
Boolean SecCertificateHasUnknownCriticalExtension(id_ cert) { x509_cert_t x; return parse_x(cert, &x) && x.unknown_critical; }
Boolean SecCertificateHasCriticalSubjectAltName(id_ cert) {
    cert_parts cp; int c = 0;
    return parts_of(cert, &cp) && find_ext(&cp, OID_SAN, sizeof OID_SAN, 0, 0, &c) && c;
}
Boolean SecCertificateHasOCSPNoCheckMarkerExtension(id_ cert) {
    cert_parts cp;
    return parts_of(cert, &cp) && find_ext(&cp, OID_OCSP_NOCHECK, sizeof OID_OCSP_NOCHECK, 0, 0, 0);
}
/* extensão repetida: o mesmo OID duas vezes na lista (RFC 5280 4.2 proíbe) */
Boolean SecCertificateGetDuplicateExtension(id_ cert) {
    cert_parts cp;
    if (!parts_of(cert, &cp) || !cp.ext) return 0;
    dr r = {cp.ext, cp.ext_end}, e;
    while (dexpect(&r, 0x30, &e)) {
        u8 t; const u8 *v; u32 n;
        if (dget(&e, &t, &v, &n, 0, 0) && t == 0x06 && find_ext(&cp, v, n, 0, 0, 0) > 1) return 1;
    }
    return 0;
}
/* marcador: a extensão de qualquer um dos OIDs (CFString/CFData ou um CFArray deles) */
Boolean SecCertificateHasMarkerExtension(id_ cert, id_ oids) {
    cert_parts cp;
    if (!parts_of(cert, &cp) || !oids) return 0;
    long n = CFGetTypeID(oids) == CFArrayGetTypeID() ? CFArrayGetCount(oids) : -1;
    for (long i = n < 0 ? -1 : 0; i < (n < 0 ? 0 : n); i++) {
        id_ o = n < 0 ? oids : CFArrayGetValueAtIndex(oids, i);
        u8 buf[256]; const u8 *b; u32 bn;
        if (oid_arg(o, buf, sizeof buf, &b, &bn) && find_ext(&cp, b, bn, 0, 0, 0)) return 1;
    }
    return 0;
}
/* identificadores de chave: SubjectKeyIdentifier ::= OCTET STRING; AuthorityKeyIdentifier ::= SEQUENCE {[0] keyId} */
id_ SecCertificateGetSubjectKeyID(id_ cert) {
    cert_parts cp; const u8 *v; u32 n;
    if (!parts_of(cert, &cp) || !find_ext(&cp, OID_SKI, sizeof OID_SKI, &v, &n, 0)) return 0;
    CACHED(cert, &k_ski);
    dr r = {v, v + n}, in;
    if (!dexpect(&r, 0x04, &in)) return 0;
    return keep(cert, &k_ski, cx_data_new(in.p, (u64)(in.end - in.p)));
}
id_ SecCertificateGetAuthorityKeyID(id_ cert) {
    cert_parts cp; const u8 *v; u32 n;
    if (!parts_of(cert, &cp) || !find_ext(&cp, OID_AKI, sizeof OID_AKI, &v, &n, 0)) return 0;
    CACHED(cert, &k_aki);
    dr r = {v, v + n}, seq, kid;
    if (!dexpect(&r, 0x30, &seq) || !dexpect(&seq, 0x80, &kid)) return 0;
    return keep(cert, &k_aki, cx_data_new(kid.p, (u64)(kid.end - kid.p)));
}
/* EKU: CFArray de CFData (conteúdo DER de cada KeyPurposeId) */
id_ SecCertificateCopyExtendedKeyUsage(id_ cert) {
    cert_parts cp; const u8 *v; u32 n;
    if (!parts_of(cert, &cp) || !find_ext(&cp, OID_EKU, sizeof OID_EKU, &v, &n, 0)) return 0;
    dr r = {v, v + n}, seq;
    if (!dexpect(&r, 0x30, &seq)) return 0;
    id_ a = new_array();
    u8 t; const u8 *o; u32 on;
    while (dget(&seq, &t, &o, &on, 0, 0)) if (t == 0x06) gn_data(0, o, on, a);
    return a;
}
static id_ url_of(const u8 *b, u32 n) { return CFURLCreateWithBytes(0, b, n, UTF8_ENC, 0); }
/* AuthorityInfoAccess: as URIs de um método (OCSP ou caIssuers) */
static id_ aia_urls(id_ cert, const u8 *method, u32 mn) {
    cert_parts cp; const u8 *v; u32 n;
    if (!parts_of(cert, &cp) || !find_ext(&cp, OID_AIA, sizeof OID_AIA, &v, &n, 0)) return 0;
    dr r = {v, v + n}, seq, ad;
    if (!dexpect(&r, 0x30, &seq)) return 0;
    id_ a = new_array();
    while (dexpect(&seq, 0x30, &ad)) {
        u8 t; const u8 *o, *l; u32 on, ln;
        if (!dget(&ad, &t, &o, &on, 0, 0) || t != 0x06 || on != mn || memcmp(o, method, mn)) continue;
        if (!dget(&ad, &t, &l, &ln, 0, 0) || t != 0x86) continue;
        id_ u = url_of(l, ln);
        if (u) { CFArrayAppendValue(a, u); CFRelease(u); }
    }
    return nonempty(a);
}
id_ SecCertificateGetOCSPResponders(id_ cert) {
    if (!is_cert(cert)) return 0;
    CACHED(cert, &k_ocsp);
    return keep(cert, &k_ocsp, aia_urls(cert, OID_AD_OCSP, sizeof OID_AD_OCSP));
}
id_ SecCertificateGetCAIssuers(id_ cert) {
    if (!is_cert(cert)) return 0;
    CACHED(cert, &k_caiss);
    return keep(cert, &k_caiss, aia_urls(cert, OID_AD_CAISSUERS, sizeof OID_AD_CAISSUERS));
}
/* CRLDistributionPoints: as URIs de distributionPoint [0] fullName [0] GeneralNames */
id_ SecCertificateGetCRLDistributionPoints(id_ cert) {
    cert_parts cp; const u8 *v; u32 n;
    if (!parts_of(cert, &cp) || !find_ext(&cp, OID_CRLDP, sizeof OID_CRLDP, &v, &n, 0)) return 0;
    CACHED(cert, &k_crldp);
    dr r = {v, v + n}, seq, dp, dpn, full;
    if (!dexpect(&r, 0x30, &seq)) return 0;
    id_ a = new_array();
    while (dexpect(&seq, 0x30, &dp)) {
        if (!dexpect(&dp, 0xa0, &dpn) || !dexpect(&dpn, 0xa0, &full)) continue;
        u8 t; const u8 *l; u32 ln;
        while (dget(&full, &t, &l, &ln, 0, 0))
            if (t == 0x86) { id_ u = url_of(l, ln); if (u) { CFArrayAppendValue(a, u); CFRelease(u); } }
    }
    return keep(cert, &k_crldp, nonempty(a));
}

/* ================================================================ chave, assinatura, validade */
u32 SecCertificateGetKeyUsage(id_ cert) { x509_cert_t x; return parse_x(cert, &x) && x.has_ku ? x.ku : 0; }   /* SecKeyUsage: bit i = KeyUsage(i) */
Boolean SecCertificateIsCA(id_ cert) { x509_cert_t x; return parse_x(cert, &x) && x.has_bc && x.ca; }
long SecCertificateVersion(id_ cert) { cert_parts cp; return parts_of(cert, &cp) ? cp.version : -1; }
Boolean SecCertificateHasSubject(id_ cert) {
    x509_cert_t x; const u8 *c; u32 n;
    return parse_x(cert, &x) && name_content(x.subject, x.subject_len, &c, &n) && n > 0;
}
/* autoassinado: assunto = emissor e a assinatura confere com a própria chave */
static int self_signed(const x509_cert_t *x) {
    if (x->subject_len != x->issuer_len || memcmp(x->subject, x->issuer, x->issuer_len)) return 0;
    return !x509_verify_with_key(x, x->sig_kind, x->sig_hash, x->pss_salt, x->tbs, x->tbs_len, x->sig, x->sig_len);
}
OSStatus SecCertificateIsSelfSigned(id_ cert, Boolean *out) {
    x509_cert_t x;
    if (!out) return errSecParam;
    *out = 0;
    if (!parse_x(cert, &x)) return errSecParam;
    *out = (Boolean)self_signed(&x);
    return errSecSuccess;
}
Boolean SecCertificateIsSelfSignedCA(id_ cert) { x509_cert_t x; return parse_x(cert, &x) && x.has_bc && x.ca && self_signed(&x); }
static double abs_time(u64 t) {
    i64 y = (i64)(t / 10000000000ull), mo = (i64)(t / 100000000ull % 100), d = (i64)(t / 1000000ull % 100);
    i64 h = (i64)(t / 10000 % 100), mi = (i64)(t / 100 % 100), s = (i64)(t % 100);
    y -= mo <= 2;
    i64 era = (y >= 0 ? y : y - 399) / 400, yoe = y - era * 400;
    i64 doy = (153 * (mo + (mo > 2 ? -3 : 9)) + 2) / 5 + d - 1, doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return (double)((era * 146097 + doe - 719468) * 86400 + h * 3600 + mi * 60 + s - 978307200);
}
Boolean SecCertificateIsValid(id_ cert, double at) {
    x509_cert_t x;
    return parse_x(cert, &x) && at >= abs_time(x.not_before) && at <= abs_time(x.not_after);
}
/* SecCertificateIsValidX: a mesma pergunta com o instante da API antiga (CFAbsoluteTime) */
Boolean SecCertificateIsValidX(id_ cert, double at) { return SecCertificateIsValid(cert, at); }

/* kSecNullAlgorithmID 0, kSecRSAAlgorithmID 1, kSecDSAAlgorithmID 2, kSecECDSAAlgorithmID 3 */
long SecCertificateGetPublicKeyAlgorithm(id_ cert) {
    x509_cert_t x;
    if (!parse_x(cert, &x)) return 0;
    return x.key_type == X509_KEY_RSA ? 1 : x.key_type == X509_KEY_EC ? 3 : 0;
}
static u32 key_bits(const x509_cert_t *x) {
    if (x->key_type == X509_KEY_RSA) return rsa_modulus_bits(x->rsa_n, x->rsa_n_len);
    if (x->key_type == X509_KEY_EC) return x->curve == EC_P256 ? 256 : x->curve == EC_P384 ? 384 : x->curve == EC_P521 ? 521 : 0;
    return 0;
}
/* tamanhos mínimos: dicionário {kSecAttrKeyTypeRSA: bits, kSecAttrKeyTypeEC: bits} */
Boolean SecCertificateIsAtLeastMinKeySize(id_ cert, id_ sizes) {
    x509_cert_t x;
    if (!parse_x(cert, &x) || !sizes) return 0;
    id_ n = x.key_type == X509_KEY_RSA ? CFDictionaryGetValue(sizes, K_(kSecAttrKeyTypeRSA))
          : x.key_type == X509_KEY_EC ? CFDictionaryGetValue(sizes, K_(kSecAttrKeyTypeEC)) : 0;
    if (!n && x.key_type == X509_KEY_EC) n = CFDictionaryGetValue(sizes, K_(kSecAttrKeyTypeECSECPrimeRandom));
    long long min = 0;
    if (!n || !CFNumberGetValue(n, CF_NUMBER_SINT64, &min)) return 0;
    return key_bits(&x) >= (u64)min;
}
/* fraca: RSA < 1024 ou EC < 224; forte: RSA >= 2048 ou EC >= 256 (os limites que o Security usa) */
Boolean SecCertificateIsWeakKey(id_ cert) {
    x509_cert_t x;
    if (!parse_x(cert, &x)) return 1;
    u32 b = key_bits(&x);
    return x.key_type == X509_KEY_RSA ? b < 1024 : x.key_type == X509_KEY_EC ? b < 224 : 1;
}
Boolean SecCertificateIsStrongKey(id_ cert) {
    x509_cert_t x;
    if (!parse_x(cert, &x)) return 0;
    u32 b = key_bits(&x);
    return x.key_type == X509_KEY_RSA ? b >= 2048 : x.key_type == X509_KEY_EC ? b >= 256 : 0;
}
/* SecSignatureHashAlgorithm: Unknown 0, MD2 1, MD4 2, MD5 3, SHA1 4, SHA224 5, SHA256 6, SHA384 7, SHA512 8 */
long SecCertificateGetSignatureHashAlgorithm(id_ cert) {
    cert_parts cp;
    if (!parts_of(cert, &cp) || !cp.sigalg_oid) return 0;
    static const u8 pkcs1[] = {0x2a, 0x86, 0x48, 0x86, 0xf7, 0x0d, 0x01, 0x01}, ecdsa[] = {0x2a, 0x86, 0x48, 0xce, 0x3d, 0x04};
    const u8 *o = cp.sigalg_oid;
    u32 n = cp.sigalg_oid_len;
    if (n == 9 && !memcmp(o, pkcs1, 8)) {
        switch (o[8]) {
        case 2: return 1;  case 3: return 2;  case 4: return 3;  case 5: return 4;
        case 14: return 5; case 11: return 6; case 12: return 7; case 13: return 8;
        }
        return 0;
    }
    if (n == 7 && !memcmp(o, ecdsa, 6) && o[6] == 1) return 4;                     /* ecdsa-with-SHA1 */
    if (n == 8 && !memcmp(o, ecdsa, 6) && o[6] == 3) {                              /* ecdsa-with-SHA2 */
        switch (o[7]) { case 1: return 5; case 2: return 6; case 3: return 7; case 4: return 8; }
    }
    return 0;
}
/* fraco: MD2, MD4, MD5 e SHA-1 (ou algoritmo desconhecido) */
Boolean SecCertificateIsWeakHash(id_ cert) { long h = SecCertificateGetSignatureHashAlgorithm(cert); return h == 0 || h <= 4; }

/* dicionário de atributos do item no Keychain (classe cert) */
id_ SecCertificateCopyAttributeDictionary(id_ cert) {
    x509_cert_t x;
    if (!parse_x(cert, &x)) return 0;
    id_ d = CFDictionaryCreateMutable(0, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    int ty = 3, enc = 3;                               /* CSSM_CERT_X_509v3, CSSM_CERT_ENCODING_DER */
    id_ n1 = CFNumberCreate(0, CF_NUMBER_SINT32, &ty), n2 = CFNumberCreate(0, CF_NUMBER_SINT32, &enc);
    CFDictionarySetValue(d, K_(kSecClass), K_(kSecClassCertificate));
    if (n1) { CFDictionarySetValue(d, K_(kSecAttrCertificateType), n1); CFRelease(n1); }
    if (n2) { CFDictionarySetValue(d, K_(kSecAttrCertificateEncoding), n2); CFRelease(n2); }
    id_ v;
    if ((v = SecCertificateCopySubjectSummary(cert))) { CFDictionarySetValue(d, K_(kSecAttrLabel), v); CFRelease(v); }
    if ((v = SecCertificateCopySubjectSequence(cert))) { CFDictionarySetValue(d, K_(kSecAttrSubject), v); CFRelease(v); }
    if ((v = SecCertificateCopyIssuerSequence(cert))) { CFDictionarySetValue(d, K_(kSecAttrIssuer), v); CFRelease(v); }
    if ((v = SecCertificateCopySerialNumberData(cert, 0))) { CFDictionarySetValue(d, K_(kSecAttrSerialNumber), v); CFRelease(v); }
    if ((v = SecCertificateGetSubjectKeyID(cert))) CFDictionarySetValue(d, K_(kSecAttrSubjectKeyID), v);
    if ((v = SecCertificateCopyPublicKeySHA1Digest(cert))) { CFDictionarySetValue(d, K_(kSecAttrPublicKeyHash), v); CFRelease(v); }
    CFDictionarySetValue(d, K_(kSecValueData), cert);
    return d;
}
id_ SecCertificateCreateFromAttributeDictionary(id_ attrs) {
    id_ v = attrs ? CFDictionaryGetValue(attrs, K_(kSecValueData)) : 0;
    return v && CFGetTypeID(v) == CFDataGetTypeID() ? SecCertificateCreateWithData(0, v) : 0;
}

/* ================================================================ SecPolicyCheckCert*: uma regra de política num certificado
 * (cert, valor da regra) -> true se o certificado cumpre */
static int str_in(id_ s, id_ list) {
    if (!s || !list) return 0;
    if (CFGetTypeID(list) != CFArrayGetTypeID()) return CFEqual(s, list);
    for (long i = 0; i < CFArrayGetCount(list); i++) if (CFEqual(s, CFArrayGetValueAtIndex(list, i))) return 1;
    return 0;
}
static const char *cstr(id_ s) { return s && CFGetTypeID(s) == CFStringGetTypeID() ? MSG0(const char *, s, "UTF8String") : 0; }
Boolean SecPolicyCheckCertSSLHostname(id_ cert, id_ value) {
    x509_cert_t x;
    const char *h = cstr(value);
    return h && parse_x(cert, &x) && x509_match_host(&x, h);
}
static int ieq(const char *a, const char *b) {
    for (; *a && *b; a++, b++) {
        char x = *a >= 'A' && *a <= 'Z' ? (char)(*a + 32) : *a, y = *b >= 'A' && *b <= 'Z' ? (char)(*b + 32) : *b;
        if (x != y) return 0;
    }
    return *a == *b;
}
static int any_ieq(id_ arr, const char *want) {
    for (long i = 0; arr && i < CFArrayGetCount(arr); i++) {
        const char *s = cstr(CFArrayGetValueAtIndex(arr, i));
        if (s && ieq(s, want)) return 1;
    }
    return 0;
}
Boolean SecPolicyCheckCertEmail(id_ cert, id_ value) {
    const char *e = cstr(value);
    if (!e) return 0;
    id_ a = SecCertificateCopyRFC822Names(cert);
    int ok = any_ieq(a, e);
    if (a) CFRelease(a);
    return (Boolean)ok;
}
Boolean SecPolicyCheckCertEmailSAN(id_ cert, id_ value) {
    const char *e = cstr(value);
    if (!e) return 0;
    id_ a = SecCertificateCopyRFC822NamesFromSAN(cert);
    int ok = any_ieq(a, e);
    if (a) CFRelease(a);
    return (Boolean)ok;
}
/* KeyUsage: o número (ou qualquer um de uma lista) tem de estar todo contido no uso do certificado; sem a extensão vale */
static int ku_ok(u32 have, int has, id_ want) {
    long long w = 0;
    if (!want || CFGetTypeID(want) != CFNumberGetTypeID() || !CFNumberGetValue(want, CF_NUMBER_SINT64, &w)) return 0;
    return !has || ((u32)w & have) == (u32)w;
}
Boolean SecPolicyCheckCertKeyUsage(id_ cert, id_ value) {
    x509_cert_t x;
    if (!parse_x(cert, &x) || !value) return 0;
    if (CFGetTypeID(value) != CFArrayGetTypeID()) return (Boolean)ku_ok(x.ku, x.has_ku, value);
    for (long i = 0; i < CFArrayGetCount(value); i++) if (ku_ok(x.ku, x.has_ku, CFArrayGetValueAtIndex(value, i))) return 1;
    return 0;
}
/* EKU: o propósito pedido (OID em CFString/CFData; vazio = anyExtendedKeyUsage aceito) tem de estar no certificado.
 * Sem a extensão, qualquer propósito vale (RFC 5280). */
static int eku_has(id_ cert, id_ want) {
    id_ have = SecCertificateCopyExtendedKeyUsage(cert);
    if (!have) return 1;
    u8 buf[256]; const u8 *w; u32 wn;
    static const u8 any[] = {0x55, 0x1d, 0x25, 0x00};
    int ok = 0;
    if (want && CFGetTypeID(want) == CFDataGetTypeID() && !CFDataGetLength(want)) ok = 1;
    else if (oid_arg(want, buf, sizeof buf, &w, &wn))
        for (long i = 0; !ok && i < CFArrayGetCount(have); i++) {
            id_ h = CFArrayGetValueAtIndex(have, i);
            u32 hn = (u32)CFDataGetLength(h);
            const u8 *hb = CFDataGetBytePtr(h);
            ok = (hn == wn && !memcmp(hb, w, wn)) || (hn == sizeof any && !memcmp(hb, any, hn));
        }
    CFRelease(have);
    return ok;
}
Boolean SecPolicyCheckCertExtendedKeyUsage(id_ cert, id_ value) {
    if (!is_cert(cert) || !value) return 0;
    if (CFGetTypeID(value) != CFArrayGetTypeID()) return (Boolean)eku_has(cert, value);
    for (long i = 0; i < CFArrayGetCount(value); i++) if (eku_has(cert, CFArrayGetValueAtIndex(value, i))) return 1;
    return 0;
}
/* filtrado: um certificado sem EKU não passa (a regra exige o propósito explícito) */
Boolean SecPolicyCheckCertExtendedKeyUsageFiltered(id_ cert, id_ value) {
    id_ have = SecCertificateCopyExtendedKeyUsage(cert);
    if (!have) return 0;
    CFRelease(have);
    return SecPolicyCheckCertExtendedKeyUsage(cert, value);
}
Boolean SecPolicyCheckCertNonEmptySubject(id_ cert, id_ value) {
    (void)value;
    if (SecCertificateHasSubject(cert)) return 1;
    cert_parts cp; int c = 0;                              /* assunto vazio só com SAN crítico (RFC 5280 4.1.2.6) */
    return parts_of(cert, &cp) && find_ext(&cp, OID_SAN, sizeof OID_SAN, 0, 0, &c) && c;
}
Boolean SecPolicyCheckCertNotCA(id_ cert, id_ value) { (void)value; return is_cert(cert) && !SecCertificateIsCA(cert); }
Boolean SecPolicyCheckCertCriticalExtensions(id_ cert, id_ value) { (void)value; return is_cert(cert) && !SecCertificateHasUnknownCriticalExtension(cert); }
Boolean SecPolicyCheckCertDuplicateExtension(id_ cert, id_ value) { (void)value; return is_cert(cert) && !SecCertificateGetDuplicateExtension(cert); }
/* extensões que o leitor não consegue percorrer: o TLV de algum Extension está quebrado */
Boolean SecPolicyCheckCertUnparseableExtension(id_ cert, id_ value) {
    (void)value;
    cert_parts cp;
    if (!parts_of(cert, &cp)) return 0;
    if (!cp.ext) return 1;
    dr r = {cp.ext, cp.ext_end}, e;
    while (r.p < r.end) {
        if (!dexpect(&r, 0x30, &e)) return 0;
        u8 t; const u8 *v; u32 n;
        if (!dget(&e, &t, &v, &n, 0, 0) || t != 0x06) return 0;
    }
    return 1;
}
Boolean SecPolicyCheckCertTemporalValidity(id_ cert, id_ value) {
    double at = value && CFGetTypeID(value) == CFDateGetTypeID() ? CFDateGetAbsoluteTime(value) : CFAbsoluteTimeGetCurrent();
    return SecCertificateIsValid(cert, at);
}
/* não pode ter sido emitido antes da data dada */
Boolean SecPolicyCheckCertNotValidBefore(id_ cert, id_ value) {
    x509_cert_t x;
    if (!parse_x(cert, &x) || !value || CFGetTypeID(value) != CFDateGetTypeID()) return 0;
    return abs_time(x.not_before) >= CFDateGetAbsoluteTime(value);
}
static int names_match(id_ cert, const u8 *oid, u32 on, id_ value, int prefix) {
    id_ a = subject_values(cert, oid, on);
    int ok = 0;
    for (long i = 0; a && !ok && i < CFArrayGetCount(a); i++) {
        id_ s = CFArrayGetValueAtIndex(a, i);
        if (!prefix) ok = str_in(s, value);
        else {
            const char *have = cstr(s), *p = cstr(value);
            ok = have && p && !memcmp(have, p, strlen(p));
        }
    }
    if (a) CFRelease(a);
    return ok;
}
Boolean SecPolicyCheckCertSubjectCommonName(id_ cert, id_ value) { return (Boolean)names_match(cert, OID_CN, sizeof OID_CN, value, 0); }
Boolean SecPolicyCheckCertSubjectCommonNamePrefix(id_ cert, id_ value) { return (Boolean)names_match(cert, OID_CN, sizeof OID_CN, value, 1); }
/* o CN de teste: o nome pedido seguido de " TEST" */
Boolean SecPolicyCheckCertSubjectCommonNameTEST(id_ cert, id_ value) {
    const char *p = cstr(value);
    if (!p) return 0;
    char b[512];
    cx_snprintf(b, sizeof b, "%s TEST", p);
    id_ t = str_c(b);
    int ok = names_match(cert, OID_CN, sizeof OID_CN, value, 0) || names_match(cert, OID_CN, sizeof OID_CN, t, 0);
    if (t) CFRelease(t);
    return (Boolean)ok;
}
Boolean SecPolicyCheckCertSubjectOrganization(id_ cert, id_ value) { return (Boolean)names_match(cert, OID_O, sizeof OID_O, value, 0); }
Boolean SecPolicyCheckCertSubjectOrganizationalUnit(id_ cert, id_ value) { return (Boolean)names_match(cert, OID_OU, sizeof OID_OU, value, 0); }
Boolean SecPolicyCheckCertSubjectCountry(id_ cert, id_ value) { return (Boolean)names_match(cert, OID_C, sizeof OID_C, value, 0); }
/* marcador de folha: a extensão com o OID pedido (CFString, ou dicionário {OID: valor} cujo valor não é conferido aqui) */
Boolean SecPolicyCheckCertLeafMarkerOidWithoutValueCheck(id_ cert, id_ value) {
    if (!value) return 0;
    if (CFGetTypeID(value) == CFDictionaryGetTypeID()) {
        id_ keys = MSG0(id_, value, "allKeys");
        return keys && SecCertificateHasMarkerExtension(cert, keys);
    }
    return SecCertificateHasMarkerExtension(cert, value);
}
/* com conferência: a forma dicionário exige que o extnValue seja igual ao valor dado (CFString UTF-8 ou CFData) */
Boolean SecPolicyCheckCertLeafMarkerOid(id_ cert, id_ value) {
    if (!value || CFGetTypeID(value) != CFDictionaryGetTypeID()) return SecPolicyCheckCertLeafMarkerOidWithoutValueCheck(cert, value);
    id_ keys = MSG0(id_, value, "allKeys");
    for (long i = 0; keys && i < CFArrayGetCount(keys); i++) {
        id_ k = CFArrayGetValueAtIndex(keys, i), want = CFDictionaryGetValue(value, k);
        id_ have = SecCertificateCopyExtensionValue(cert, k, 0);
        if (!have) continue;
        const u8 *wb = 0; u32 wn = 0;
        if (want && CFGetTypeID(want) == CFDataGetTypeID()) { wb = CFDataGetBytePtr(want); wn = (u32)CFDataGetLength(want); }
        else if ((wb = (const u8 *)cstr(want))) wn = (u32)strlen((const char *)wb);
        int ok = wb && (u32)CFDataGetLength(have) == wn && !memcmp(CFDataGetBytePtr(have), wb, wn);
        CFRelease(have);
        if (ok) return 1;
    }
    return 0;
}
/* marcadores de produção e de QA: {"ProductionMarker": OID, "QAMarker": OID} (ou um array de dicionários) */
Boolean SecPolicyCheckCertLeafMarkersProdAndQA(id_ cert, id_ value) {
    if (!value) return 0;
    long n = CFGetTypeID(value) == CFArrayGetTypeID() ? CFArrayGetCount(value) : -1;
    id_ kp = str_c("ProductionMarker"), kq = str_c("QAMarker");
    int ok = 0;
    for (long i = n < 0 ? -1 : 0; !ok && i < (n < 0 ? 0 : n); i++) {
        id_ d = n < 0 ? value : CFArrayGetValueAtIndex(value, i);
        if (!d || CFGetTypeID(d) != CFDictionaryGetTypeID()) continue;
        id_ p = CFDictionaryGetValue(d, kp), q = CFDictionaryGetValue(d, kq);
        ok = (p && SecCertificateHasMarkerExtension(cert, p)) || (q && SecCertificateHasMarkerExtension(cert, q));
    }
    if (kp) CFRelease(kp);
    if (kq) CFRelease(kq);
    return (Boolean)ok;
}
/* política de certificado: o OID pedido em certificatePolicies (ou anyPolicy 2.5.29.32.0) */
Boolean SecPolicyCheckCertCertificatePolicy(id_ cert, id_ value) {
    cert_parts cp; const u8 *v; u32 n; u8 buf[256]; const u8 *w; u32 wn;
    if (!parts_of(cert, &cp) || !oid_arg(value, buf, sizeof buf, &w, &wn) || !find_ext(&cp, OID_CERTPOL, sizeof OID_CERTPOL, &v, &n, 0)) return 0;
    static const u8 anyp[] = {0x55, 0x1d, 0x20, 0x00};
    dr r = {v, v + n}, seq, pi;
    if (!dexpect(&r, 0x30, &seq)) return 0;
    while (dexpect(&seq, 0x30, &pi)) {
        u8 t; const u8 *o; u32 on;
        if (!dget(&pi, &t, &o, &on, 0, 0) || t != 0x06) continue;
        if ((on == wn && !memcmp(o, w, wn)) || (on == sizeof anyp && !memcmp(o, anyp, on))) return 1;
    }
    return 0;
}
/* tamanho de chave: dicionário {tipo: bits mínimos}; "fraco" usa os limites de SecCertificateIsWeakKey */
Boolean SecPolicyCheckCertKeySize(id_ cert, id_ value) { return SecCertificateIsAtLeastMinKeySize(cert, value); }
Boolean SecPolicyCheckCertWeakKeySize(id_ cert, id_ value) { (void)value; return is_cert(cert) && !SecCertificateIsWeakKey(cert); }
Boolean SecPolicyCheckCertWeakSignature(id_ cert, id_ value) { (void)value; return is_cert(cert) && !SecCertificateIsWeakHash(cert); }
/* algoritmos de hash aceitos: array de nomes ("SHA1", "SHA224", "SHA256", "SHA384", "SHA512", "MD5"...) */
Boolean SecPolicyCheckCertSignatureHashAlgorithms(id_ cert, id_ value) {
    static const char *const names[] = {"", "MD2", "MD4", "MD5", "SHA1", "SHA224", "SHA256", "SHA384", "SHA512"};
    long h = SecCertificateGetSignatureHashAlgorithm(cert);
    if (h <= 0 || h > 8 || !value || CFGetTypeID(value) != CFArrayGetTypeID()) return 0;
    for (long i = 0; i < CFArrayGetCount(value); i++) {
        const char *s = cstr(CFArrayGetValueAtIndex(value, i));
        if (s && ieq(s, names[h])) return 1;
    }
    return 0;
}
/* folha válida: não é CA e está dentro da validade agora */
Boolean SecPolicyCheckCertValidLeaf(id_ cert, id_ value) {
    (void)value;
    return is_cert(cert) && !SecCertificateIsCA(cert) && SecCertificateIsValid(cert, CFAbsoluteTimeGetCurrent());
}
/* EAP: o nome do servidor tem de bater com um dos nomes confiáveis (com curinga "*." na frente) */
static int eap_name_ok(const char *host, const char *pat) {
    if (pat[0] == '*' && pat[1] == '.') {
        size_t hl = strlen(host), pl = strlen(pat + 1);
        return hl > pl && ieq(host + hl - pl, pat + 1);
    }
    return ieq(host, pat);
}
Boolean SecPolicyCheckCertEAPTrustedServerNames(id_ cert, id_ value) {
    if (!value || CFGetTypeID(value) != CFArrayGetTypeID()) return 0;
    if (!CFArrayGetCount(value)) return 1;                 /* lista vazia: sem restrição */
    id_ names = SecCertificateCopyDNSNames(cert);
    int ok = 0;
    for (long i = 0; names && !ok && i < CFArrayGetCount(names); i++) {
        const char *h = cstr(CFArrayGetValueAtIndex(names, i));
        for (long j = 0; h && !ok && j < CFArrayGetCount(value); j++) {
            const char *p = cstr(CFArrayGetValueAtIndex(value, j));
            ok = p && eap_name_ok(h, p);
        }
    }
    if (names) CFRelease(names);
    return (Boolean)ok;
}
Boolean SecPolicyCheckCertURI(id_ cert, id_ value) {
    id_ a = SecCertificateCopyURIs(cert);
    int ok = 0;
    for (long i = 0; a && !ok && i < CFArrayGetCount(a); i++) ok = str_in(CFArrayGetValueAtIndex(a, i), value);
    if (a) CFRelease(a);
    return (Boolean)ok;
}
