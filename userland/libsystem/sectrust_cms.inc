/* mOS — conferência da assinatura CMS (SignedData destacado) da assinatura de código e montagem da cadeia que vem
 * dentro dela. Usa o x509.c e o pk.c do kernel (x509_parse, x509_verify_with_key). Incluído por sectrust.c
 * (libSystem) e por tools/secreqtest.c (teste de host contra o codesign do macOS).
 *
 * O que é conferido, na ordem:
 *   1. o SignerInfo aponta (emissor + serial) para um dos certificados do CMS;
 *   2. o atributo messageDigest é o hash (digestAlgorithm) do conteúdo destacado, o CodeDirectory do tipo 0;
 *   3. a assinatura do SignerInfo sobre os atributos assinados (re-codificados como SET) bate com a chave da folha;
 *   4. cada certificado da cadeia foi assinado pelo seguinte (emissor = sujeito), até um autoassinado ou até faltar o
 *      emissor. A assinatura da raiz sobre si mesma não é conferida: a confiança na raiz é decidida por quem chama
 *      (hash da raiz da Apple, lista de raízes do sistema).
 * O que não é conferido: datas (o macOS usa a hora da assinatura ou o carimbo de tempo), revogação, o carimbo de tempo
 * (atributo não assinado) e o atributo de hashes alternativos da Apple (1.2.840.113635.100.9.2). Digest SHA-1 no
 * SignerInfo dá CMS_E_UNSUPPORTED. */

enum { CMS_OK = 0, CMS_E_PARSE, CMS_E_NOSIGNER, CMS_E_DIGEST, CMS_E_SIG, CMS_E_CHAIN, CMS_E_UNSUPPORTED };
#define CMS_MAX_CERTS 16

/* um TLV em DER ou em BER (o codesign grava o envelope do CMS com comprimento indefinido, 0x80 ... 00 00) */
static const u8 *cms_tlv_d(const u8 *p, const u8 *end, u8 *tag, u32 *n, const u8 **next, int depth) {
    if (!p || end - p < 2 || depth > 32) return 0;
    *tag = p[0];
    u32 l = p[1];
    p += 2;
    if (l == 0x80) {
        if (!(*tag & 0x20)) return 0;                       /* só construído pode ser indefinido */
        const u8 *q = p;
        for (;;) {
            if (end - q < 2) return 0;
            if (q[0] == 0 && q[1] == 0) break;
            u8 t; u32 m; const u8 *nx;
            if (!cms_tlv_d(q, end, &t, &m, &nx, depth + 1)) return 0;
            q = nx;
        }
        *n = (u32)(q - p);
        if (next) *next = q + 2;
        return p;
    }
    if (l & 0x80) {
        u32 k = l & 0x7f;
        if (k == 0 || k > 4 || (u32)(end - p) < k) return 0;
        l = 0;
        while (k--) l = (l << 8) | *p++;
    }
    if (l > (u32)(end - p)) return 0;
    *n = l;
    if (next) *next = p + l;
    return p;
}
static const u8 *cms_tlv(const u8 *p, const u8 *end, u8 *tag, u32 *n, const u8 **next) {
    return cms_tlv_d(p, end, tag, n, next, 0);
}

static int cms_oid_eq(const u8 *p, u32 n, const u8 *oid, u32 on) { return n == on && !memcmp(p, oid, on); }

static const u8 CMS_OID_SIGNED[] = {0x2a, 0x86, 0x48, 0x86, 0xf7, 0x0d, 0x01, 0x07, 0x02};
static const u8 CMS_OID_MSGDIGEST[] = {0x2a, 0x86, 0x48, 0x86, 0xf7, 0x0d, 0x01, 0x09, 0x04};
static const u8 CMS_OID_SHA1[] = {0x2b, 0x0e, 0x03, 0x02, 0x1a};
static const u8 CMS_OID_SHA256[] = {0x60, 0x86, 0x48, 0x01, 0x65, 0x03, 0x04, 0x02, 0x01};
static const u8 CMS_OID_SHA384[] = {0x60, 0x86, 0x48, 0x01, 0x65, 0x03, 0x04, 0x02, 0x02};
static const u8 CMS_OID_SHA512[] = {0x60, 0x86, 0x48, 0x01, 0x65, 0x03, 0x04, 0x02, 0x03};
static const u8 CMS_OID_RSA[] = {0x2a, 0x86, 0x48, 0x86, 0xf7, 0x0d, 0x01, 0x01, 0x01};
static const u8 CMS_OID_RSA_SHA256[] = {0x2a, 0x86, 0x48, 0x86, 0xf7, 0x0d, 0x01, 0x01, 0x0b};
static const u8 CMS_OID_RSA_SHA384[] = {0x2a, 0x86, 0x48, 0x86, 0xf7, 0x0d, 0x01, 0x01, 0x0c};
static const u8 CMS_OID_RSA_SHA512[] = {0x2a, 0x86, 0x48, 0x86, 0xf7, 0x0d, 0x01, 0x01, 0x0d};
static const u8 CMS_OID_EC_PUB[] = {0x2a, 0x86, 0x48, 0xce, 0x3d, 0x02, 0x01};
static const u8 CMS_OID_ECDSA_SHA256[] = {0x2a, 0x86, 0x48, 0xce, 0x3d, 0x04, 0x03, 0x02};
static const u8 CMS_OID_ECDSA_SHA384[] = {0x2a, 0x86, 0x48, 0xce, 0x3d, 0x04, 0x03, 0x03};
static const u8 CMS_OID_ECDSA_SHA512[] = {0x2a, 0x86, 0x48, 0xce, 0x3d, 0x04, 0x03, 0x04};
#define CMS_OID_IS(p, n, o) cms_oid_eq(p, n, o, sizeof(o))

/* SHA-1 das raízes da Apple (Apple Root CA, G2, G3): o hash do certificado público */
static const u8 CMS_APPLE_ROOTS[3][20] = {
    {0x61, 0x1e, 0x5b, 0x66, 0x2c, 0x59, 0x3a, 0x08, 0xff, 0x58, 0xd1, 0x4a, 0xe2, 0x24, 0x52, 0xd1, 0x98, 0xdf, 0x6c, 0x60},
    {0x14, 0x69, 0x89, 0x89, 0xbf, 0xb2, 0x95, 0x09, 0x21, 0xa4, 0x24, 0x52, 0x64, 0x6d, 0x37, 0xb5, 0x0a, 0xf0, 0x17, 0xe2},
    {0xb5, 0x2c, 0xb0, 0x2f, 0xd5, 0x67, 0xe0, 0x35, 0x9f, 0xe8, 0xfa, 0x4d, 0x4c, 0x41, 0x03, 0x79, 0x70, 0xfe, 0x01, 0xb0},
};
static int cms_is_apple_root(const u8 *der, u32 n) {
    u8 h[20];
    sha1(der, n, h);
    for (int i = 0; i < 3; i++) if (!memcmp(h, CMS_APPLE_ROOTS[i], 20)) return 1;
    return 0;
}

/* AlgorithmIdentifier -> OID */
static const u8 *cms_alg(const u8 *p, u32 n, u32 *on) {
    u8 t;
    const u8 *o = cms_tlv(p, p + n, &t, on, 0);
    return o && t == 0x06 ? o : 0;
}

/* Verifica o CMS contra o conteúdo destacado e monta a cadeia (folha primeiro) em chain/lens (até max).
 * Devolve CMS_OK ou um CMS_E_*; *nchain recebe o número de certificados da cadeia mesmo em erro de assinatura. */
static int cms_verify(const u8 *cms, u32 len, const u8 *content, u32 clen, const u8 **chain, u32 *lens, u32 max,
                      u32 *nchain) {
    u8 t;
    u32 n;
    const u8 *nx, *end = cms + len;
    *nchain = 0;
    const u8 *ci = cms_tlv(cms, end, &t, &n, 0);
    if (!ci || t != 0x30) return CMS_E_PARSE;
    const u8 *ciend = ci + n;
    const u8 *oid = cms_tlv(ci, ciend, &t, &n, &nx);
    if (!oid || t != 0x06 || !CMS_OID_IS(oid, n, CMS_OID_SIGNED)) return CMS_E_PARSE;
    const u8 *ex = cms_tlv(nx, ciend, &t, &n, 0);
    if (!ex || t != 0xa0) return CMS_E_PARSE;
    const u8 *sd = cms_tlv(ex, ex + n, &t, &n, 0);
    if (!sd || t != 0x30) return CMS_E_PARSE;
    const u8 *sdend = sd + n, *q = sd;
    const u8 *certs[CMS_MAX_CERTS];
    u32 clens[CMS_MAX_CERTS], ncert = 0;
    const u8 *si = 0;
    u32 sin = 0;
    int idx = 0;
    while (q < sdend) {
        const u8 *v = cms_tlv(q, sdend, &t, &n, &nx);
        if (!v) return CMS_E_PARSE;
        if (t == 0xa0) {                                   /* [0] certificates */
            const u8 *r = v, *rend = v + n, *rn;
            while (r < rend) {
                u8 t2; u32 n2;
                if (!cms_tlv(r, rend, &t2, &n2, &rn)) return CMS_E_PARSE;
                if (t2 == 0x30 && ncert < CMS_MAX_CERTS) { certs[ncert] = r; clens[ncert] = (u32)(rn - r); ncert++; }
                r = rn;
            }
        } else if (t == 0x31 && idx >= 2) { si = v; sin = n; }   /* o último SET é o signerInfos */
        idx++;
        q = nx;
    }
    if (!si || !ncert) return CMS_E_NOSIGNER;
    /* o primeiro SignerInfo */
    const u8 *s = cms_tlv(si, si + sin, &t, &n, 0);
    if (!s || t != 0x30) return CMS_E_PARSE;
    const u8 *send = s + n, *p = s;
    const u8 *ver = cms_tlv(p, send, &t, &n, &p);               /* version */
    if (!ver || t != 0x02) return CMS_E_PARSE;
    const u8 *sid = cms_tlv(p, send, &t, &n, &p);
    if (!sid || t != 0x30) return CMS_E_UNSUPPORTED;           /* [0] subjectKeyIdentifier: não suportado */
    const u8 *sidend = sid + n, *snx;
    const u8 *iss = cms_tlv(sid, sidend, &t, &n, &snx);
    if (!iss || t != 0x30) return CMS_E_PARSE;
    u32 snlen;
    const u8 *serial = cms_tlv(snx, sidend, &t, &snlen, 0);
    if (!serial || t != 0x02) return CMS_E_PARSE;
    const u8 *dalg = cms_tlv(p, send, &t, &n, &p);
    if (!dalg || t != 0x30) return CMS_E_PARSE;
    u32 don;
    const u8 *doid = cms_alg(dalg, n, &don);
    const u8 *attrs_start = p;
    const u8 *attrs = cms_tlv(p, send, &t, &n, &p);
    if (!attrs || t != 0xa0) return CMS_E_UNSUPPORTED;         /* sem atributos assinados */
    u32 attrs_len = (u32)(p - attrs_start), attrs_n = n;
    const u8 *salg = cms_tlv(p, send, &t, &n, &p);
    if (!salg || t != 0x30) return CMS_E_PARSE;
    u32 son;
    const u8 *soid = cms_alg(salg, n, &son);
    u32 siglen;
    const u8 *sig = cms_tlv(p, send, &t, &siglen, &p);
    if (!sig || t != 0x04 || !doid || !soid) return CMS_E_PARSE;

    int halg = CMS_OID_IS(doid, don, CMS_OID_SHA256) ? HASH_SHA256 : CMS_OID_IS(doid, don, CMS_OID_SHA384) ? HASH_SHA384
             : CMS_OID_IS(doid, don, CMS_OID_SHA512) ? HASH_SHA512 : 0;
    if (!halg) return CMS_E_UNSUPPORTED;
    int kind = 0;
    if (CMS_OID_IS(soid, son, CMS_OID_RSA) || CMS_OID_IS(soid, son, CMS_OID_RSA_SHA256) ||
        CMS_OID_IS(soid, son, CMS_OID_RSA_SHA384) || CMS_OID_IS(soid, son, CMS_OID_RSA_SHA512)) kind = X509_SIG_RSA_PKCS1;
    else if (CMS_OID_IS(soid, son, CMS_OID_EC_PUB) || CMS_OID_IS(soid, son, CMS_OID_ECDSA_SHA256) ||
             CMS_OID_IS(soid, son, CMS_OID_ECDSA_SHA384) || CMS_OID_IS(soid, son, CMS_OID_ECDSA_SHA512)) kind = X509_SIG_ECDSA;
    if (!kind) return CMS_E_UNSUPPORTED;

    /* os certificados, já lidos */
    x509_cert_t *xc = malloc(sizeof(x509_cert_t) * ncert);
    if (!xc) return CMS_E_PARSE;
    int ok[CMS_MAX_CERTS];
    for (u32 i = 0; i < ncert; i++) ok[i] = x509_parse(&xc[i], certs[i], clens[i]) == X509_OK;
    int leaf = -1;
    /* o Name do emissor (DER completo) é o primeiro filho do sid: de sid até snx */
    for (u32 i = 0; i < ncert && leaf < 0; i++)
        if (ok[i] && xc[i].serial_len == snlen && !memcmp(xc[i].serial, serial, snlen) &&
            xc[i].issuer_len == (u32)(snx - sid) && !memcmp(xc[i].issuer, sid, xc[i].issuer_len)) leaf = (int)i;
    int r = CMS_OK;
    if (leaf < 0) { r = CMS_E_NOSIGNER; goto out; }
    /* messageDigest */
    {
        const u8 *a = attrs, *aend = attrs + attrs_n, *an;
        const u8 *md = 0;
        u32 mdn = 0;
        while (a < aend) {
            u8 t6; u32 n6;
            const u8 *at = cms_tlv(a, aend, &t6, &n6, &an);
            if (!at || t6 != 0x30) { r = CMS_E_PARSE; goto out; }
            const u8 *ate = at + n6, *on2;
            u32 aon;
            const u8 *ao = cms_tlv(at, ate, &t6, &aon, &on2);
            if (ao && t6 == 0x06 && CMS_OID_IS(ao, aon, CMS_OID_MSGDIGEST)) {
                const u8 *set = cms_tlv(on2, ate, &t6, &n6, 0);
                if (set && t6 == 0x31) {
                    const u8 *os = cms_tlv(set, set + n6, &t6, &n6, 0);
                    if (os && t6 == 0x04) { md = os; mdn = n6; }
                }
            }
            a = an;
        }
        u8 h[HASH_MAX_LEN];
        hash_buf(halg, content, clen, h);
        if (!md || mdn != hash_len(halg) || memcmp(md, h, mdn)) { r = CMS_E_DIGEST; goto out; }
    }
    /* a assinatura cobre os atributos com a tag do SET (0x31) no lugar do [0] */
    {
        u8 *buf = malloc(attrs_len);
        if (!buf) { r = CMS_E_PARSE; goto out; }
        memcpy(buf, attrs_start, attrs_len);
        buf[0] = 0x31;
        int e = x509_verify_with_key(&xc[leaf], kind, halg, -1, buf, attrs_len, sig, siglen);
        free(buf);
        if (e) { r = CMS_E_SIG; goto out; }
    }
    /* a cadeia */
    {
        int cur = leaf;
        int used[CMS_MAX_CERTS] = {0};
        for (;;) {
            if (*nchain < max) { chain[*nchain] = certs[cur]; lens[*nchain] = clens[cur]; (*nchain)++; }
            used[cur] = 1;
            const x509_cert_t *c = &xc[cur];
            if (c->issuer_len == c->subject_len && !memcmp(c->issuer, c->subject, c->subject_len)) break;   /* raiz */
            int nexti = -1;
            for (u32 i = 0; i < ncert; i++) {
                if (!ok[i] || used[i]) continue;
                if (xc[i].subject_len == c->issuer_len && !memcmp(xc[i].subject, c->issuer, c->issuer_len)) { nexti = (int)i; break; }
            }
            if (nexti < 0) break;                                  /* emissor fora do CMS */
            if (x509_verify_with_key(&xc[nexti], c->sig_kind, c->sig_hash, c->pss_salt, c->tbs, c->tbs_len, c->sig, c->sig_len)) {
                r = CMS_E_CHAIN;
                goto out;
            }
            cur = nexti;
        }
    }
out:
    free(xc);
    return r;
}
