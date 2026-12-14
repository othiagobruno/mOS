/*
 * mOS libSystem — libnetsnmp.25: SNMPv3. Criptografia (scapi.h, sobre o CommonCrypto do libSystem), chaves
 * (keytools.h, RFC 3414 A.2), tempo dos engines remotos (lcd_time.h), registro dos modelos de segurança
 * (snmp_secmod.h), engineID e configuração local (snmpv3.h), o modelo USM (snmpusm.h: HMAC-MD5-96,
 * HMAC-SHA-96, DES-CBC e AES-CFB128) e a mensagem v3 (RFC 3412: cabeçalho, scopedPDU, Report).
 * Escrito a partir das assinaturas do SDK.
 */
#include "netsnmp_onda13.h"

/* CommonCrypto do libSystem */
void CCHmac(unsigned alg, const void *key, size_t klen, const void *d, size_t n, void *mac);
int CC_MD5_Init(void *c);
int CC_MD5_Update(void *c, const void *d, unsigned n);
int CC_MD5_Final(unsigned char *md, void *c);
int CC_SHA1_Init(void *c);
int CC_SHA1_Update(void *c, const void *d, unsigned n);
int CC_SHA1_Final(unsigned char *md, void *c);
int CCCrypt(unsigned op, unsigned alg, unsigned options, const void *key, size_t klen, const void *iv, const void *in, size_t inlen, void *out,
            size_t outcap, size_t *moved);
int CCCryptorCreateWithMode(unsigned op, unsigned mode, unsigned alg, unsigned padding, const void *iv, const void *key, size_t klen,
                            const void *tweak, size_t tlen, int rounds, unsigned options, void **ref);
int CCCryptorUpdate(void *ref, const void *in, size_t n, void *out, size_t avail, size_t *moved);
int CCCryptorRelease(void *ref);
#define NS_CC_HMAC_SHA1 0
#define NS_CC_HMAC_MD5 1
#define NS_CC_ENCRYPT 0
#define NS_CC_DECRYPT 1
#define NS_CC_AES 0
#define NS_CC_DES 1
#define NS_CC_MODE_CFB 3

oid usmNoAuthProtocol[10] = {1, 3, 6, 1, 6, 3, 10, 1, 1, 1};
oid usmHMACMD5AuthProtocol[10] = {1, 3, 6, 1, 6, 3, 10, 1, 1, 2};
oid usmHMACSHA1AuthProtocol[10] = {1, 3, 6, 1, 6, 3, 10, 1, 1, 3};
oid usmNoPrivProtocol[10] = {1, 3, 6, 1, 6, 3, 10, 1, 2, 1};
oid usmDESPrivProtocol[10] = {1, 3, 6, 1, 6, 3, 10, 1, 2, 2};
oid usmAESPrivProtocol[10] = {1, 3, 6, 1, 6, 3, 10, 1, 2, 4};
oid usmAES128PrivProtocol[10] = {1, 3, 6, 1, 6, 3, 10, 1, 2, 4};

#define NS_IS_PROTO(p, l, ref) ((p) && (l) == USM_LENGTH_OID_TRANSFORM && snmp_oid_compare((p), (l), (ref), USM_LENGTH_OID_TRANSFORM) == 0)
#define NS_IS_MD5(p, l) NS_IS_PROTO(p, l, usmHMACMD5AuthProtocol)
#define NS_IS_SHA(p, l) NS_IS_PROTO(p, l, usmHMACSHA1AuthProtocol)
#define NS_IS_DES(p, l) NS_IS_PROTO(p, l, usmDESPrivProtocol)
#define NS_IS_AES(p, l) NS_IS_PROTO(p, l, usmAESPrivProtocol)

/* ------------------------------------------------------------------ previsão de tamanho BER (snmpusm.h) */
int asn_predict_int_length(int type, long number, size_t len)
{
    u_long mask;
    (void)type;
    if (len != sizeof(long)) return -1;
    mask = ((u_long)0x1FF) << ((8 * (sizeof(long) - 1)) - 1);
    while ((((u_long)number & mask) == 0 || ((u_long)number & mask) == mask) && len > 1) {
        len--;
        number = (long)((u_long)number << 8);
    }
    return (int)len;
}

int asn_predict_length(int type, u_char *ptr, size_t u_char_len)
{
    (void)ptr;
    if (type & ASN_SEQUENCE) return 1 + 3 + (int)u_char_len;
    if (type & ASN_INTEGER) {
        u_long value;
        if (u_char_len > sizeof(long)) return -1;
        memcpy(&value, ptr, u_char_len);
        u_char_len = (size_t)asn_predict_int_length(type, (long)value, u_char_len);
    }
    if (u_char_len < 0x80) return 1 + 1 + (int)u_char_len;
    if (u_char_len < 0xFF) return 1 + 2 + (int)u_char_len;
    return 1 + 3 + (int)u_char_len;
}

/* ------------------------------------------------------------------ scapi.h */
int sc_init(void)
{
    /* o CommonCrypto não pede inicialização */
    return SNMPERR_SUCCESS;
}

int sc_random(u_char *buf, size_t *buflen)
{
    if (!buf || !buflen) return SNMPERR_SC_GENERAL_FAILURE;
    arc4random_buf(buf, *buflen);
    return SNMPERR_SUCCESS;
}

int sc_get_properlength(const oid *hashtype, u_int hashtype_len)
{
    if (NS_IS_MD5(hashtype, hashtype_len)) return 16;
    if (NS_IS_SHA(hashtype, hashtype_len)) return 20;
    return SNMPERR_GENERR;
}

int sc_get_proper_priv_length(const oid *privtype, u_int privtype_len)
{
    if (NS_IS_DES(privtype, privtype_len)) return 16;
    if (NS_IS_AES(privtype, privtype_len)) return 16;
    return 0;
}

int sc_generate_keyed_hash(const oid *authtype, size_t authtypelen, const u_char *key, u_int keylen, const u_char *message, u_int msglen, u_char *MAC,
                           size_t *maclen)
{
    u_char buf[20];
    int pl = sc_get_properlength(authtype, (u_int)authtypelen);
    if (pl < 0 || !key || !MAC || !maclen || *maclen == 0 || (int)keylen < pl) return SNMPERR_GENERR;
    CCHmac(pl == 16 ? NS_CC_HMAC_MD5 : NS_CC_HMAC_SHA1, key, keylen, message, msglen, buf);
    if (*maclen > (size_t)pl) *maclen = (size_t)pl;
    memcpy(MAC, buf, *maclen);
    return SNMPERR_SUCCESS;
}

int sc_check_keyed_hash(const oid *authtype, size_t authtypelen, const u_char *key, u_int keylen, const u_char *message, u_int msglen, const u_char *MAC,
                        u_int maclen)
{
    u_char buf[20];
    size_t bl = sizeof(buf);
    int pl = sc_get_properlength(authtype, (u_int)authtypelen);
    if (pl < 0 || !MAC || maclen == 0 || maclen > (u_int)pl) return SNMPERR_GENERR;
    if (sc_generate_keyed_hash(authtype, authtypelen, key, keylen, message, msglen, buf, &bl) != SNMPERR_SUCCESS) return SNMPERR_GENERR;
    return memcmp(buf, MAC, maclen) == 0 ? SNMPERR_SUCCESS : SNMPERR_GENERR;
}

int sc_hash(const oid *hashtype, size_t hashtypelen, const u_char *buf, size_t buf_len, u_char *MAC, size_t *MAC_len)
{
    unsigned long long ctx[64];
    int pl = sc_get_properlength(hashtype, (u_int)hashtypelen);
    if (pl < 0 || !MAC || !MAC_len || *MAC_len < (size_t)pl) return SNMPERR_GENERR;
    if (pl == 16) {
        CC_MD5_Init(ctx);
        CC_MD5_Update(ctx, buf, (unsigned)buf_len);
        CC_MD5_Final(MAC, ctx);
    } else {
        CC_SHA1_Init(ctx);
        CC_SHA1_Update(ctx, buf, (unsigned)buf_len);
        CC_SHA1_Final(MAC, ctx);
    }
    *MAC_len = (size_t)pl;
    return SNMPERR_SUCCESS;
}

static int ns_aes_cfb(int op, const u_char *key, const u_char *iv, const u_char *in, size_t n, u_char *out)
{
    void *ref = NULL;
    size_t moved = 0;
    int rc;
    if (CCCryptorCreateWithMode((unsigned)op, NS_CC_MODE_CFB, NS_CC_AES, 0, iv, key, 16, NULL, 0, 0, 0, &ref) != 0 || !ref) return -1;
    rc = CCCryptorUpdate(ref, in, n, out, n, &moved);
    CCCryptorRelease(ref);
    return rc == 0 && moved == n ? 0 : -1;
}

int sc_encrypt(const oid *privtype, size_t privtypelen, u_char *key, u_int keylen, u_char *iv, u_int ivlen, const u_char *plaintext, u_int ptlen,
               u_char *ciphertext, size_t *ctlen)
{
    if (!key || !iv || !plaintext || !ciphertext || !ctlen) return SNMPERR_SC_GENERAL_FAILURE;
    if (NS_IS_DES(privtype, privtypelen)) {
        size_t padded = ((size_t)ptlen + 7) & ~(size_t)7, moved = 0;
        u_char *tmp;
        if (keylen < 8 || ivlen < 8 || *ctlen < padded) return SNMPERR_SC_GENERAL_FAILURE;
        tmp = (u_char *)calloc(1, padded ? padded : 8);
        if (!tmp) return SNMPERR_SC_GENERAL_FAILURE;
        memcpy(tmp, plaintext, ptlen);
        if (CCCrypt(NS_CC_ENCRYPT, NS_CC_DES, 0, key, 8, iv, tmp, padded, ciphertext, *ctlen, &moved) != 0) {
            free(tmp);
            return SNMPERR_SC_GENERAL_FAILURE;
        }
        free(tmp);
        *ctlen = moved;
        return SNMPERR_SUCCESS;
    }
    if (NS_IS_AES(privtype, privtypelen)) {
        if (keylen < 16 || ivlen < 16 || *ctlen < ptlen) return SNMPERR_SC_GENERAL_FAILURE;
        if (ns_aes_cfb(NS_CC_ENCRYPT, key, iv, plaintext, ptlen, ciphertext) != 0) return SNMPERR_SC_GENERAL_FAILURE;
        *ctlen = ptlen;
        return SNMPERR_SUCCESS;
    }
    return SNMPERR_SC_NOT_CONFIGURED;
}

int sc_decrypt(const oid *privtype, size_t privtypelen, u_char *key, u_int keylen, u_char *iv, u_int ivlen, u_char *ciphertext, u_int ctlen,
               u_char *plaintext, size_t *ptlen)
{
    if (!key || !iv || !ciphertext || !plaintext || !ptlen) return SNMPERR_SC_GENERAL_FAILURE;
    if (NS_IS_DES(privtype, privtypelen)) {
        size_t moved = 0;
        if (keylen < 8 || ivlen < 8 || (ctlen % 8) != 0 || *ptlen < ctlen) return SNMPERR_SC_GENERAL_FAILURE;
        if (CCCrypt(NS_CC_DECRYPT, NS_CC_DES, 0, key, 8, iv, ciphertext, ctlen, plaintext, *ptlen, &moved) != 0) return SNMPERR_SC_GENERAL_FAILURE;
        *ptlen = moved;
        return SNMPERR_SUCCESS;
    }
    if (NS_IS_AES(privtype, privtypelen)) {
        if (keylen < 16 || ivlen < 16 || *ptlen < ctlen) return SNMPERR_SC_GENERAL_FAILURE;
        if (ns_aes_cfb(NS_CC_DECRYPT, key, iv, ciphertext, ctlen, plaintext) != 0) return SNMPERR_SC_GENERAL_FAILURE;
        *ptlen = ctlen;
        return SNMPERR_SUCCESS;
    }
    return SNMPERR_SC_NOT_CONFIGURED;
}

/* ------------------------------------------------------------------ keytools.h (RFC 3414 A.2) */
int generate_Ku(const oid *hashtype, u_int hashtype_len, const u_char *P, size_t pplen, u_char *Ku, size_t *kulen)
{
    unsigned long long ctx[64];
    u_char buf[USM_LENGTH_KU_HASHBLOCK];
    size_t nbytes = USM_LENGTH_EXPANDED_PASSPHRASE, pindex = 0;
    int pl = sc_get_properlength(hashtype, hashtype_len), i;
    if (!P || !Ku || !kulen || pl < 0 || *kulen < (size_t)pl) return SNMPERR_GENERR;
    if (pplen < USM_LENGTH_P_MIN) {
        snmp_set_detail("The supplied password length is too short.");
        return SNMPERR_GENERR;
    }
    if (pl == 16) CC_MD5_Init(ctx);
    else CC_SHA1_Init(ctx);
    while (nbytes > 0) {
        for (i = 0; i < USM_LENGTH_KU_HASHBLOCK; i++) buf[i] = P[pindex++ % pplen];
        if (pl == 16) CC_MD5_Update(ctx, buf, USM_LENGTH_KU_HASHBLOCK);
        else CC_SHA1_Update(ctx, buf, USM_LENGTH_KU_HASHBLOCK);
        nbytes -= USM_LENGTH_KU_HASHBLOCK;
    }
    if (pl == 16) CC_MD5_Final(Ku, ctx);
    else CC_SHA1_Final(Ku, ctx);
    *kulen = (size_t)pl;
    memset(buf, 0, sizeof(buf));
    return SNMPERR_SUCCESS;
}

int generate_kul(const oid *hashtype, u_int hashtype_len, const u_char *engineID, size_t engineID_len, const u_char *Ku, size_t ku_len, u_char *Kul,
                 size_t *kul_len)
{
    u_char buf[SNMP_MAXBUF];
    size_t n;
    int pl = sc_get_properlength(hashtype, hashtype_len);
    if (!engineID || !Ku || !Kul || !kul_len || pl < 0 || ku_len != (size_t)pl || *kul_len < (size_t)pl) return SNMPERR_GENERR;
    if (engineID_len + 2 * ku_len > sizeof(buf)) return SNMPERR_GENERR;
    memcpy(buf, Ku, ku_len);
    memcpy(buf + ku_len, engineID, engineID_len);
    memcpy(buf + ku_len + engineID_len, Ku, ku_len);
    n = ku_len * 2 + engineID_len;
    *kul_len = (size_t)pl;
    return sc_hash(hashtype, hashtype_len, buf, n, Kul, kul_len);
}

int encode_keychange(const oid *hashtype, u_int hashtype_len, u_char *oldkey, size_t oldkey_len, u_char *newkey, size_t newkey_len, u_char *kcstring,
                     size_t *kcstring_len)
{
    u_char tmp[2 * 64], digest[20];
    size_t r_len, dlen, off;
    int pl = sc_get_properlength(hashtype, hashtype_len), i;
    if (!oldkey || !newkey || !kcstring || !kcstring_len || pl < 0 || oldkey_len == 0 || oldkey_len != newkey_len || oldkey_len > 64 ||
        *kcstring_len < 2 * oldkey_len)
        return SNMPERR_GENERR;
    r_len = oldkey_len;
    sc_random(kcstring, &r_len);
    /* delta = H(oldkey || random) por blocos, XOR newkey */
    memcpy(tmp, oldkey, oldkey_len);
    for (off = 0; off < newkey_len; off += (size_t)pl) {
        if (off == 0) memcpy(tmp + oldkey_len, kcstring, r_len);
        else memcpy(tmp + oldkey_len, digest, (size_t)pl);
        dlen = sizeof(digest);
        if (sc_hash(hashtype, hashtype_len, tmp, oldkey_len + (off == 0 ? r_len : (size_t)pl), digest, &dlen) != SNMPERR_SUCCESS) return SNMPERR_GENERR;
        for (i = 0; i < pl && off + (size_t)i < newkey_len; i++) kcstring[oldkey_len + off + (size_t)i] = digest[i] ^ newkey[off + (size_t)i];
        memcpy(tmp, oldkey, oldkey_len);
    }
    *kcstring_len = 2 * oldkey_len;
    return SNMPERR_SUCCESS;
}

int decode_keychange(const oid *hashtype, u_int hashtype_len, u_char *oldkey, size_t oldkey_len, u_char *kcstring, size_t kcstring_len, u_char *newkey,
                     size_t *newkey_len)
{
    u_char tmp[2 * 64], digest[20];
    size_t half, dlen, off;
    int pl = sc_get_properlength(hashtype, hashtype_len), i;
    if (!oldkey || !kcstring || !newkey || !newkey_len || pl < 0 || oldkey_len == 0 || oldkey_len > 64 || kcstring_len != 2 * oldkey_len ||
        *newkey_len < oldkey_len)
        return SNMPERR_GENERR;
    half = kcstring_len / 2;
    memcpy(tmp, oldkey, oldkey_len);
    for (off = 0; off < half; off += (size_t)pl) {
        if (off == 0) memcpy(tmp + oldkey_len, kcstring, half);
        else memcpy(tmp + oldkey_len, digest, (size_t)pl);
        dlen = sizeof(digest);
        if (sc_hash(hashtype, hashtype_len, tmp, oldkey_len + (off == 0 ? half : (size_t)pl), digest, &dlen) != SNMPERR_SUCCESS) return SNMPERR_GENERR;
        for (i = 0; i < pl && off + (size_t)i < half; i++) newkey[off + (size_t)i] = digest[i] ^ kcstring[half + off + (size_t)i];
        memcpy(tmp, oldkey, oldkey_len);
    }
    *newkey_len = half;
    return SNMPERR_SUCCESS;
}

/* ------------------------------------------------------------------ lcd_time.h: tempo dos engines remotos */
static Enginetime ns_etimelist[ETIMELIST_SIZE];

int hash_engineID(const u_char *engineID, u_int engineID_len)
{
    u_int h = 0, i;
    if (!engineID || engineID_len == 0) return -1;
    for (i = 0; i < engineID_len; i++) h = h * 31 + engineID[i];
    return (int)(h % ETIMELIST_SIZE);
}

Enginetime search_enginetime_list(const u_char *engineID, u_int engineID_len)
{
    int h = hash_engineID(engineID, engineID_len);
    Enginetime e;
    if (h < 0) return NULL;
    for (e = ns_etimelist[h]; e; e = e->next)
        if (e->engineID_len == engineID_len && !memcmp(e->engineID, engineID, engineID_len)) return e;
    return NULL;
}

static int ns_is_local_engine(const u_char *engineID, u_int len);

int get_enginetime_ex(u_char *engineID, u_int engineID_len, u_int *engine_boot, u_int *engine_time, u_int *last_engine_time, u_int authenticated)
{
    Enginetime e;
    time_t now = time(NULL);
    if (!engine_boot || !engine_time) return SNMPERR_GENERR;
    *engine_boot = *engine_time = 0;
    if (last_engine_time) *last_engine_time = 0;
    if (!engineID || engineID_len == 0) return SNMPERR_GENERR;
    if (ns_is_local_engine(engineID, engineID_len)) {
        *engine_boot = (u_int)snmpv3_local_snmpEngineBoots();
        *engine_time = (u_int)snmpv3_local_snmpEngineTime();
        if (last_engine_time) *last_engine_time = *engine_time;
        return SNMPERR_SUCCESS;
    }
    e = search_enginetime_list(engineID, engineID_len);
    if (!e) return SNMPERR_GENERR;
    if (authenticated && !e->authenticatedFlag) return SNMPERR_SUCCESS;
    *engine_boot = e->engineBoot;
    *engine_time = e->engineTime + (u_int)(now - e->lastReceivedEngineTime);
    if (last_engine_time) *last_engine_time = e->engineTime;
    if (*engine_time > 0x7fffffffU) {
        /* RFC 3414 2.2.2: o relógio passou de 2^31-1, conta como um boot novo */
        *engine_boot = e->engineBoot + 1;
        *engine_time -= 0x7fffffffU;
    }
    return SNMPERR_SUCCESS;
}

int get_enginetime(const u_char *engineID, u_int engineID_len, u_int *engine_boot, u_int *engine_time, u_int authenticated)
{
    return get_enginetime_ex((u_char *)engineID, engineID_len, engine_boot, engine_time, NULL, authenticated);
}

int set_enginetime(const u_char *engineID, u_int engineID_len, u_int engine_boot, u_int engine_time, u_int authenticated)
{
    Enginetime e;
    int h = hash_engineID(engineID, engineID_len);
    if (h < 0) return SNMPERR_GENERR;
    e = search_enginetime_list(engineID, engineID_len);
    if (!e) {
        e = (Enginetime)calloc(1, sizeof(*e));
        if (!e) return SNMPERR_GENERR;
        e->engineID = (u_char *)mos_ns13_memdup(engineID, engineID_len);
        if (!e->engineID) {
            free(e);
            return SNMPERR_GENERR;
        }
        e->engineID_len = engineID_len;
        e->next = ns_etimelist[h];
        ns_etimelist[h] = e;
    } else if (e->authenticatedFlag && !authenticated) {
        /* um valor sem autenticação não substitui um autenticado */
        return SNMPERR_SUCCESS;
    }
    e->engineBoot = engine_boot;
    e->engineTime = engine_time;
    e->lastReceivedEngineTime = time(NULL);
    e->authenticatedFlag = authenticated ? 1 : 0;
    return SNMPERR_SUCCESS;
}

void free_enginetime(unsigned char *engineID, size_t engineID_len)
{
    int h = hash_engineID(engineID, (u_int)engineID_len);
    Enginetime *pp, e;
    if (h < 0) return;
    for (pp = &ns_etimelist[h]; (e = *pp) != NULL; pp = &e->next)
        if (e->engineID_len == engineID_len && !memcmp(e->engineID, engineID, engineID_len)) {
            *pp = e->next;
            free(e->engineID);
            free(e);
            return;
        }
}

void free_etimelist(void)
{
    int i;
    for (i = 0; i < ETIMELIST_SIZE; i++)
        while (ns_etimelist[i]) {
            Enginetime n = ns_etimelist[i]->next;
            free(ns_etimelist[i]->engineID);
            free(ns_etimelist[i]);
            ns_etimelist[i] = n;
        }
}

/* ------------------------------------------------------------------ snmp_secmod.h */
struct ns_secmod {
    int id;
    char *name;
    struct snmp_secmod_def *def;
    struct ns_secmod *next;
};
static struct ns_secmod *ns_secmods;

int register_sec_mod(int secmod, const char *modname, struct snmp_secmod_def *newdef)
{
    struct ns_secmod *s;
    for (s = ns_secmods; s; s = s->next)
        if (s->id == secmod) return s->def == newdef ? SNMPERR_SUCCESS : SNMPERR_GENERR;
    s = (struct ns_secmod *)calloc(1, sizeof(*s));
    if (!s) return SNMPERR_GENERR;
    s->id = secmod;
    s->name = mos_ns13_strdup(modname);
    s->def = newdef;
    s->next = ns_secmods;
    ns_secmods = s;
    se_add_pair_to_slist("snmp_secmods", mos_ns13_strdup(modname), secmod);
    return SNMPERR_SUCCESS;
}

struct snmp_secmod_def *find_sec_mod(int secmod)
{
    struct ns_secmod *s;
    for (s = ns_secmods; s; s = s->next)
        if (s->id == secmod) return s->def;
    return NULL;
}

int unregister_sec_mod(int secmod)
{
    struct ns_secmod **pp, *s;
    for (pp = &ns_secmods; (s = *pp) != NULL; pp = &s->next)
        if (s->id == secmod) {
            *pp = s->next;
            free(s->name);
            free(s->def);
            free(s);
            return SNMPERR_SUCCESS;
        }
    return SNMPERR_GENERR;
}

void clear_sec_mod(void)
{
    while (ns_secmods) {
        struct ns_secmod *n = ns_secmods->next;
        free(ns_secmods->name);
        free(ns_secmods->def);
        free(ns_secmods);
        ns_secmods = n;
    }
}

static void ns_defsecmodel_conf(const char *word, char *cptr)
{
    int m = se_find_value_in_slist("snmp_secmods", cptr);
    (void)word;
    if (m < 0 && cptr) m = atoi(cptr);
    if (m <= 0) {
        config_perror("unknown security model");
        return;
    }
    netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_SECMODEL, m);
}

void init_secmod(void)
{
    static int feito;
    if (feito) return;
    feito = 1;
    register_config_handler("snmp", "defSecurityModel", ns_defsecmodel_conf, NULL, "securityModel");
    init_usm();
}

/* ------------------------------------------------------------------ snmpv3.h: engine local */
#define NS_ENGINEID_TYPE_IPV4 1
#define NS_ENGINEID_TYPE_IPV6 2
#define NS_ENGINEID_TYPE_MACADDR 3
#define NS_ENGINEID_TYPE_TEXT 4
#define NS_ENGINEID_TYPE_NETSNMP_RND 128
#define NS_ENTERPRISE 8072

static u_char *ns_engineID;
static size_t ns_engineIDLen;
static u_char *ns_oldEngineID;
static size_t ns_oldEngineIDLen;
static int ns_engineIDType = NS_ENGINEID_TYPE_NETSNMP_RND;
static char *ns_engineIDNic;
static int ns_engineIDIsSet;
static u_long ns_engineBoots = 1;
static struct timeval ns_snmpv3starttime;
static const oid *ns_defaultAuthType;
static size_t ns_defaultAuthTypeLen;
static const oid *ns_defaultPrivType;
static size_t ns_defaultPrivTypeLen;

static int ns_is_local_engine(const u_char *engineID, u_int len)
{
    return ns_engineID && ns_engineIDLen == len && !memcmp(ns_engineID, engineID, len);
}

int setup_engineID(u_char **eidp, const char *text)
{
    u_char buf[SNMP_MAXBUF_SMALL];
    size_t len = 5;
    u_long ent = NS_ENTERPRISE;
    int type = ns_engineIDType;
    buf[0] = (u_char)(0x80 | ((ent >> 24) & 0xff));
    buf[1] = (u_char)((ent >> 16) & 0xff);
    buf[2] = (u_char)((ent >> 8) & 0xff);
    buf[3] = (u_char)(ent & 0xff);
    if (text) type = NS_ENGINEID_TYPE_TEXT;
    switch (type) {
    case NS_ENGINEID_TYPE_TEXT: {
        size_t tl = text ? strlen(text) : 0;
        if (tl > SNMP_MAX_ENG_SIZE - 5) tl = SNMP_MAX_ENG_SIZE - 5;
        buf[4] = NS_ENGINEID_TYPE_TEXT;
        memcpy(buf + 5, text ? text : "", tl);
        len = 5 + tl;
        break;
    }
    case NS_ENGINEID_TYPE_IPV4: {
        char host[256];
        struct in_addr a;
        a.s_addr = ns_htonl(0x7f000001U);
        if (gethostname(host, sizeof(host)) == 0) {
            struct addrinfo hints, *res = NULL;
            memset(&hints, 0, sizeof(hints));
            hints.ai_family = AF_INET;
            if (getaddrinfo(host, NULL, &hints, &res) == 0 && res && res->ai_addr) {
                a = ((struct sockaddr_in *)res->ai_addr)->sin_addr;
            }
            if (res) freeaddrinfo(res);
        }
        buf[4] = NS_ENGINEID_TYPE_IPV4;
        memcpy(buf + 5, &a, 4);
        len = 9;
        break;
    }
    default: {
        /* engineID aleatório no formato do Net-SNMP: 4 bytes aleatórios e a hora */
        u_int r = arc4random();
        u_int t = (u_int)time(NULL);
        buf[4] = NS_ENGINEID_TYPE_NETSNMP_RND;
        memcpy(buf + 5, &r, 4);
        memcpy(buf + 9, &t, 4);
        len = 13;
        break;
    }
    }
    if (eidp) {
        *eidp = (u_char *)mos_ns13_memdup(buf, len);
        if (!*eidp) return -1;
        return (int)len;
    }
    free(ns_engineID);
    ns_engineID = (u_char *)mos_ns13_memdup(buf, len);
    ns_engineIDLen = ns_engineID ? len : 0;
    return ns_engineID ? (int)len : -1;
}

int free_engineID(int majorid, int minorid, void *serverarg, void *clientarg)
{
    (void)majorid;
    (void)minorid;
    (void)serverarg;
    (void)clientarg;
    free(ns_engineID);
    ns_engineID = NULL;
    ns_engineIDLen = 0;
    free(ns_oldEngineID);
    ns_oldEngineID = NULL;
    ns_oldEngineIDLen = 0;
    free(ns_engineIDNic);
    ns_engineIDNic = NULL;
    ns_engineIDIsSet = 0;
    return 0;
}

void engineBoots_conf(const char *word, char *cptr)
{
    (void)word;
    ns_engineBoots = cptr ? (u_long)strtol(cptr, NULL, 10) + 1 : 1;
}

void engineIDType_conf(const char *word, char *cptr)
{
    int t = cptr ? atoi(cptr) : 0;
    (void)word;
    if (t == NS_ENGINEID_TYPE_IPV4 || t == NS_ENGINEID_TYPE_IPV6 || t == NS_ENGINEID_TYPE_MACADDR || t == NS_ENGINEID_TYPE_NETSNMP_RND) {
        ns_engineIDType = t;
    } else {
        config_perror("Unsupported enginedIDType, forcing IPv4");
        ns_engineIDType = NS_ENGINEID_TYPE_IPV4;
    }
}

void engineIDNic_conf(const char *word, char *cptr)
{
    (void)word;
    if (ns_engineIDNic) return;
    if (cptr) ns_engineIDNic = mos_ns13_strdup(cptr);
}

void engineID_conf(const char *word, char *cptr)
{
    (void)word;
    if (ns_engineIDIsSet) return;
    setup_engineID(NULL, cptr);
    ns_engineIDIsSet = 1;
}

static void ns_oldengineID_conf(const char *word, char *cptr)
{
    (void)word;
    free(ns_oldEngineID);
    ns_oldEngineID = NULL;
    ns_oldEngineIDLen = 0;
    read_config_read_octet_string(cptr, &ns_oldEngineID, &ns_oldEngineIDLen);
}

static void ns_exactEngineID_conf(const char *word, char *cptr)
{
    u_char *b = NULL;
    size_t l = 0;
    (void)word;
    read_config_read_octet_string(cptr, &b, &l);
    if (!b || l == 0 || l > SNMP_MAX_ENG_SIZE) {
        config_perror("exactEngineID is invalid");
        free(b);
        return;
    }
    free(ns_engineID);
    ns_engineID = b;
    ns_engineIDLen = l;
    ns_engineIDIsSet = 1;
}

int parse_secLevel_conf(const char *word, char *cptr)
{
    (void)word;
    if (!cptr) return -1;
    if (!strcasecmp(cptr, "noAuthNoPriv") || !strcmp(cptr, "1") || !strcasecmp(cptr, "nanp")) return SNMP_SEC_LEVEL_NOAUTH;
    if (!strcasecmp(cptr, "authNoPriv") || !strcmp(cptr, "2") || !strcasecmp(cptr, "anp")) return SNMP_SEC_LEVEL_AUTHNOPRIV;
    if (!strcasecmp(cptr, "authPriv") || !strcmp(cptr, "3") || !strcasecmp(cptr, "ap")) return SNMP_SEC_LEVEL_AUTHPRIV;
    return -1;
}

static void ns_seclevel_conf(const char *word, char *cptr)
{
    int l = parse_secLevel_conf(word, cptr);
    if (l < 0) {
        config_perror("unknown security level");
        return;
    }
    netsnmp_ds_set_int(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_SECLEVEL, l);
}

void snmpv3_authtype_conf(const char *word, char *cptr)
{
    (void)word;
    if (!cptr) return;
    if (!strcasecmp(cptr, "MD5")) ns_defaultAuthType = usmHMACMD5AuthProtocol;
    else if (!strcasecmp(cptr, "SHA") || !strcasecmp(cptr, "SHA1")) ns_defaultAuthType = usmHMACSHA1AuthProtocol;
    else {
        config_perror("Unknown authentication type");
        return;
    }
    ns_defaultAuthTypeLen = USM_LENGTH_OID_TRANSFORM;
}

void snmpv3_privtype_conf(const char *word, char *cptr)
{
    (void)word;
    if (!cptr) return;
    if (!strcasecmp(cptr, "DES")) ns_defaultPrivType = usmDESPrivProtocol;
    else if (!strcasecmp(cptr, "AES") || !strcasecmp(cptr, "AES128")) ns_defaultPrivType = usmAESPrivProtocol;
    else {
        config_perror("Unknown privacy type");
        return;
    }
    ns_defaultPrivTypeLen = USM_LENGTH_OID_TRANSFORM;
}

const oid *get_default_authtype(size_t *len)
{
    if (!ns_defaultAuthType) {
        ns_defaultAuthType = usmHMACMD5AuthProtocol;
        ns_defaultAuthTypeLen = USM_LENGTH_OID_TRANSFORM;
    }
    if (len) *len = ns_defaultAuthTypeLen;
    return ns_defaultAuthType;
}

const oid *get_default_privtype(size_t *len)
{
    if (!ns_defaultPrivType) {
        ns_defaultPrivType = usmDESPrivProtocol;
        ns_defaultPrivTypeLen = USM_LENGTH_OID_TRANSFORM;
    }
    if (len) *len = ns_defaultPrivTypeLen;
    return ns_defaultPrivType;
}

size_t snmpv3_get_engineID(u_char *buf, size_t buflen)
{
    if (!buf || buflen < ns_engineIDLen) return 0;
    if (!ns_engineID) return 0;
    memcpy(buf, ns_engineID, ns_engineIDLen);
    return ns_engineIDLen;
}

u_char *snmpv3_generate_engineID(size_t *length)
{
    u_char *n;
    if (!ns_engineID) setup_engineID(NULL, NULL);
    n = (u_char *)mos_ns13_memdup(ns_engineID, ns_engineIDLen);
    if (length) *length = n ? ns_engineIDLen : 0;
    return n;
}

int snmpv3_clone_engineID(u_char **dest, size_t *destlen, u_char *src, size_t srclen)
{
    if (!dest || !destlen) return 0;
    free(*dest);
    *dest = NULL;
    *destlen = 0;
    if (src && srclen) {
        *dest = (u_char *)mos_ns13_memdup(src, srclen);
        if (!*dest) return 0;
        *destlen = srclen;
    }
    return (int)*destlen;
}

u_long snmpv3_local_snmpEngineBoots(void) { return ns_engineBoots; }

u_long snmpv3_local_snmpEngineTime(void)
{
    struct timeval now;
    mos_ns13_now(&now);
    return (u_long)(calculate_time_diff(&now, &ns_snmpv3starttime) / 100);
}

int snmpv3_store(int majorID, int minorID, void *serverarg, void *clientarg)
{
    char line[SNMP_MAXBUF_SMALL];
    u_char eid[SNMP_MAXBUF_SMALL];
    size_t l;
    const char *type = (const char *)clientarg;
    (void)majorID;
    (void)minorID;
    (void)serverarg;
    if (!type) type = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_APPTYPE);
    snprintf(line, sizeof(line), "engineBoots %ld", (long)ns_engineBoots);
    read_config_store(type, line);
    l = snmpv3_get_engineID(eid, sizeof(eid));
    if (l) {
        char *cp;
        strcpy(line, "oldEngineID ");
        cp = read_config_save_octet_string(line + strlen(line), eid, l);
        (void)cp;
        read_config_store(type, line);
    }
    return SNMPERR_SUCCESS;
}

int init_snmpv3_post_premib_config(int majorid, int minorid, void *serverarg, void *clientarg)
{
    (void)majorid;
    (void)minorid;
    (void)serverarg;
    (void)clientarg;
    if (!ns_engineIDIsSet) setup_engineID(NULL, NULL);
    return SNMPERR_SUCCESS;
}

int init_snmpv3_post_config(int majorid, int minorid, void *serverarg, void *clientarg)
{
    (void)majorid;
    (void)minorid;
    (void)serverarg;
    (void)clientarg;
    if (!ns_engineID || ns_engineIDLen == 0) setup_engineID(NULL, NULL);
    /* engineID novo: o contador de boots recomeça (RFC 3414 2.2.2) */
    if (ns_oldEngineID && (ns_oldEngineIDLen != ns_engineIDLen || memcmp(ns_oldEngineID, ns_engineID, ns_engineIDLen))) ns_engineBoots = 1;
    if (ns_engineBoots >= 0x7fffffffUL) ns_engineBoots = 0x7fffffffUL;
    mos_ns13_now(&ns_snmpv3starttime);
    snmp_store_needed(NULL);
    return SNMPERR_SUCCESS;
}

void usm_parse_create_usmUser(const char *token, char *line);

void init_snmpv3(const char *type)
{
    mos_ns13_now(&ns_snmpv3starttime);
    if (!type) type = "__snmpapp__";
    register_config_handler(type, "engineID", engineID_conf, NULL, "string");
    register_config_handler(type, "oldEngineID", ns_oldengineID_conf, NULL, NULL);
    register_config_handler(type, "exactEngineID", ns_exactEngineID_conf, NULL, "octet string");
    register_config_handler(type, "engineIDType", engineIDType_conf, NULL, "num");
    register_config_handler(type, "engineIDNic", engineIDNic_conf, NULL, "string");
    register_config_handler(type, "engineBoots", engineBoots_conf, NULL, NULL);
    netsnmp_ds_register_config(ASN_OCTET_STR, "snmp", "defSecurityName", NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_SECNAME);
    netsnmp_ds_register_config(ASN_OCTET_STR, "snmp", "defContext", NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_CONTEXT);
    netsnmp_ds_register_config(ASN_OCTET_STR, "snmp", "defPassphrase", NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_PASSPHRASE);
    netsnmp_ds_register_config(ASN_OCTET_STR, "snmp", "defAuthPassphrase", NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_AUTHPASSPHRASE);
    netsnmp_ds_register_config(ASN_OCTET_STR, "snmp", "defPrivPassphrase", NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_PRIVPASSPHRASE);
    netsnmp_ds_register_config(ASN_OCTET_STR, "snmp", "defAuthMasterKey", NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_AUTHMASTERKEY);
    netsnmp_ds_register_config(ASN_OCTET_STR, "snmp", "defPrivMasterKey", NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_PRIVMASTERKEY);
    netsnmp_ds_register_config(ASN_OCTET_STR, "snmp", "defAuthLocalizedKey", NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_AUTHLOCALIZEDKEY);
    netsnmp_ds_register_config(ASN_OCTET_STR, "snmp", "defPrivLocalizedKey", NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_PRIVLOCALIZEDKEY);
    register_config_handler("snmp", "defAuthType", snmpv3_authtype_conf, NULL, "MD5|SHA");
    register_config_handler("snmp", "defPrivType", snmpv3_privtype_conf, NULL, "DES|AES");
    register_config_handler("snmp", "defSecurityLevel", ns_seclevel_conf, NULL, "noAuthNoPriv|authNoPriv|authPriv");
    register_config_handler(type, "createUser", usm_parse_create_usmUser, NULL,
                            "username [-e ENGINEID] (MD5|SHA) authpassphrase [DES|AES] [privpassphrase]");
    snmp_register_callback(SNMP_CALLBACK_LIBRARY, SNMP_CALLBACK_POST_PREMIB_READ_CONFIG, init_snmpv3_post_premib_config, NULL);
    snmp_register_callback(SNMP_CALLBACK_LIBRARY, SNMP_CALLBACK_POST_READ_CONFIG, init_snmpv3_post_config, NULL);
    snmp_register_callback(SNMP_CALLBACK_LIBRARY, SNMP_CALLBACK_STORE_DATA, snmpv3_store, (void *)type);
    snmp_register_callback(SNMP_CALLBACK_LIBRARY, SNMP_CALLBACK_SHUTDOWN, free_engineID, NULL);
    init_secmod();
}

/* ------------------------------------------------------------------ snmpusm.h: usuários */
static struct usmUser *ns_userList;
static u_int ns_salt_des;
static unsigned long long ns_salt_aes;
static int ns_salt_init;

struct usmUser *usm_get_userList(void) { return ns_userList; }

struct usmStateReference *usm_malloc_usmStateReference(void) { return (struct usmStateReference *)calloc(1, sizeof(struct usmStateReference)); }

void usm_free_usmStateReference(void *old)
{
    struct usmStateReference *r = (struct usmStateReference *)old;
    if (!r) return;
    free(r->usr_name);
    free(r->usr_engine_id);
    free(r->usr_auth_protocol);
    free(r->usr_priv_protocol);
    if (r->usr_auth_key) memset(r->usr_auth_key, 0, r->usr_auth_key_length);
    if (r->usr_priv_key) memset(r->usr_priv_key, 0, r->usr_priv_key_length);
    free(r->usr_auth_key);
    free(r->usr_priv_key);
    free(r);
}

static int ns_set_mem(void **dst, size_t *dlen, const void *src, size_t n, size_t unit)
{
    void *c = NULL;
    if (!dst || !dlen) return -1;
    if (src && n) {
        c = mos_ns13_memdup(src, n * unit);
        if (!c) return -1;
    }
    free(*dst);
    *dst = c;
    *dlen = c ? n : 0;
    return 0;
}

int usm_set_usmStateReference_name(struct usmStateReference *ref, char *name, size_t name_len)
{
    if (!ref) return -1;
    if (ns_set_mem((void **)&ref->usr_name, &ref->usr_name_length, name, name_len + 1, 1) != 0) return -1;
    if (ref->usr_name) {
        ref->usr_name[name_len] = 0;
        ref->usr_name_length = name_len;
    }
    return 0;
}

int usm_set_usmStateReference_engine_id(struct usmStateReference *ref, u_char *engine_id, size_t engine_id_len)
{
    return ref ? ns_set_mem((void **)&ref->usr_engine_id, &ref->usr_engine_id_length, engine_id, engine_id_len, 1) : -1;
}

int usm_set_usmStateReference_auth_protocol(struct usmStateReference *ref, oid *auth_protocol, size_t auth_protocol_len)
{
    return ref ? ns_set_mem((void **)&ref->usr_auth_protocol, &ref->usr_auth_protocol_length, auth_protocol, auth_protocol_len, sizeof(oid)) : -1;
}

int usm_set_usmStateReference_auth_key(struct usmStateReference *ref, u_char *auth_key, size_t auth_key_len)
{
    return ref ? ns_set_mem((void **)&ref->usr_auth_key, &ref->usr_auth_key_length, auth_key, auth_key_len, 1) : -1;
}

int usm_set_usmStateReference_priv_protocol(struct usmStateReference *ref, oid *priv_protocol, size_t priv_protocol_len)
{
    return ref ? ns_set_mem((void **)&ref->usr_priv_protocol, &ref->usr_priv_protocol_length, priv_protocol, priv_protocol_len, sizeof(oid)) : -1;
}

int usm_set_usmStateReference_priv_key(struct usmStateReference *ref, u_char *priv_key, size_t priv_key_len)
{
    return ref ? ns_set_mem((void **)&ref->usr_priv_key, &ref->usr_priv_key_length, priv_key, priv_key_len, 1) : -1;
}

int usm_set_usmStateReference_sec_level(struct usmStateReference *ref, int sec_level)
{
    if (!ref) return -1;
    ref->usr_sec_level = (u_int)sec_level;
    return 0;
}

int usm_clone_usmStateReference(struct usmStateReference *from, struct usmStateReference **to)
{
    struct usmStateReference *n;
    if (!from || !to) return -1;
    n = usm_malloc_usmStateReference();
    if (!n) return -1;
    if (usm_set_usmStateReference_name(n, from->usr_name, from->usr_name_length) ||
        usm_set_usmStateReference_engine_id(n, from->usr_engine_id, from->usr_engine_id_length) ||
        usm_set_usmStateReference_auth_protocol(n, from->usr_auth_protocol, from->usr_auth_protocol_length) ||
        usm_set_usmStateReference_auth_key(n, from->usr_auth_key, from->usr_auth_key_length) ||
        usm_set_usmStateReference_priv_protocol(n, from->usr_priv_protocol, from->usr_priv_protocol_length) ||
        usm_set_usmStateReference_priv_key(n, from->usr_priv_key, from->usr_priv_key_length)) {
        usm_free_usmStateReference(n);
        return -1;
    }
    n->usr_sec_level = from->usr_sec_level;
    *to = n;
    return 0;
}

struct usmUser *usm_create_user(void)
{
    struct usmUser *u = (struct usmUser *)calloc(1, sizeof(*u));
    if (!u) return NULL;
    u->authProtocol = (oid *)mos_ns13_memdup(usmNoAuthProtocol, sizeof(usmNoAuthProtocol));
    u->authProtocolLen = u->authProtocol ? USM_LENGTH_OID_TRANSFORM : 0;
    u->privProtocol = (oid *)mos_ns13_memdup(usmNoPrivProtocol, sizeof(usmNoPrivProtocol));
    u->privProtocolLen = u->privProtocol ? USM_LENGTH_OID_TRANSFORM : 0;
    u->userStorageType = ST_NONVOLATILE;
    u->userStatus = RS_ACTIVE;
    return u;
}

struct usmUser *usm_free_user(struct usmUser *user)
{
    if (!user) return NULL;
    free(user->engineID);
    free(user->name);
    free(user->secName);
    free(user->cloneFrom);
    free(user->userPublicString);
    free(user->authProtocol);
    free(user->privProtocol);
    if (user->authKey) memset(user->authKey, 0, user->authKeyLen);
    if (user->privKey) memset(user->privKey, 0, user->privKeyLen);
    free(user->authKey);
    free(user->privKey);
    if (user->prev) user->prev->next = user->next;
    if (user->next) user->next->prev = user->prev;
    if (ns_userList == user) ns_userList = user->next;
    free(user);
    return NULL;
}

struct usmUser *usm_create_initial_user(const char *name, const oid *authProtocol, size_t authProtocolLen, const oid *privProtocol, size_t privProtocolLen)
{
    struct usmUser *u = usm_create_user();
    if (!u) return NULL;
    u->name = mos_ns13_strdup(name);
    u->secName = mos_ns13_strdup(name);
    u->engineID = snmpv3_generate_engineID(&u->engineIDLen);
    u->cloneFrom = (oid *)malloc(sizeof(oid) * 2);
    if (!u->name || !u->secName || !u->engineID || !u->cloneFrom) return usm_free_user(u);
    u->cloneFrom[0] = 0;
    u->cloneFrom[1] = 0;
    u->cloneFromLen = 2;
    ns_set_mem((void **)&u->authProtocol, &u->authProtocolLen, authProtocol, authProtocolLen, sizeof(oid));
    ns_set_mem((void **)&u->privProtocol, &u->privProtocolLen, privProtocol, privProtocolLen, sizeof(oid));
    u->userStorageType = ST_READONLY;
    return u;
}

struct usmUser *usm_cloneFrom_user(struct usmUser *from, struct usmUser *to)
{
    if (!from || !to) return to;
    if (ns_set_mem((void **)&to->authProtocol, &to->authProtocolLen, from->authProtocol, from->authProtocolLen, sizeof(oid)) ||
        ns_set_mem((void **)&to->authKey, &to->authKeyLen, from->authKey, from->authKeyLen, 1) ||
        ns_set_mem((void **)&to->privProtocol, &to->privProtocolLen, from->privProtocol, from->privProtocolLen, sizeof(oid)) ||
        ns_set_mem((void **)&to->privKey, &to->privKeyLen, from->privKey, from->privKeyLen, 1))
        return NULL;
    return to;
}

/* ordem da lista: engineID, depois nome (como a tabela usmUserTable) */
static int ns_user_cmp(const struct usmUser *a, const struct usmUser *b)
{
    size_t l = a->engineIDLen < b->engineIDLen ? a->engineIDLen : b->engineIDLen;
    int c;
    if (a->engineIDLen != b->engineIDLen) return a->engineIDLen < b->engineIDLen ? -1 : 1;
    c = l ? memcmp(a->engineID, b->engineID, l) : 0;
    if (c) return c;
    return strcmp(a->name ? a->name : "", b->name ? b->name : "");
}

struct usmUser *usm_add_user_to_list(struct usmUser *user, struct usmUser *userList)
{
    struct usmUser *p, *last = NULL;
    if (!user) return userList;
    if (!userList) {
        user->next = user->prev = NULL;
        return user;
    }
    for (p = userList; p && ns_user_cmp(p, user) < 0; p = p->next) last = p;
    user->next = p;
    user->prev = last;
    if (p) p->prev = user;
    if (last) {
        last->next = user;
        return userList;
    }
    return user;
}

struct usmUser *usm_add_user(struct usmUser *user)
{
    ns_userList = usm_add_user_to_list(user, ns_userList);
    return user;
}

struct usmUser *usm_remove_user_from_list(struct usmUser *user, struct usmUser **userList)
{
    struct usmUser *p;
    if (!user || !userList) return NULL;
    for (p = *userList; p && p != user; p = p->next)
        ;
    if (!p) return NULL;
    if (p->prev) p->prev->next = p->next;
    else *userList = p->next;
    if (p->next) p->next->prev = p->prev;
    p->next = p->prev = NULL;
    return *userList;
}

struct usmUser *usm_remove_user(struct usmUser *user) { return usm_remove_user_from_list(user, &ns_userList); }

void clear_user_list(void)
{
    while (ns_userList) {
        struct usmUser *u = ns_userList;
        ns_userList = u->next;
        u->next = u->prev = NULL;
        usm_free_user(u);
    }
}

struct usmUser *usm_get_user_from_list(u_char *engineID, size_t engineIDLen, char *name, struct usmUser *userList, int use_default)
{
    struct usmUser *p;
    if (!name) name = "";
    for (p = userList; p; p = p->next)
        if (p->name && !strcmp(p->name, name) && p->engineIDLen == engineIDLen && (engineIDLen == 0 || !memcmp(p->engineID, engineID, engineIDLen)))
            return p;
    /* usuário sem nome: o que vale para a descoberta do engineID */
    if (use_default && !strcmp(name, "")) {
        for (p = userList; p; p = p->next)
            if (p->name && !*p->name && p->engineIDLen == 0) return p;
    }
    return NULL;
}

struct usmUser *usm_get_user(u_char *engineID, size_t engineIDLen, char *name) { return usm_get_user_from_list(engineID, engineIDLen, name, ns_userList, 1); }

int usm_check_secLevel(int level, struct usmUser *user)
{
    if (!user || user->userStatus != RS_ACTIVE) return -1;
    if (level == SNMP_SEC_LEVEL_AUTHPRIV && NS_IS_PROTO(user->privProtocol, user->privProtocolLen, usmNoPrivProtocol)) return 1;
    if ((level == SNMP_SEC_LEVEL_AUTHPRIV || level == SNMP_SEC_LEVEL_AUTHNOPRIV) &&
        NS_IS_PROTO(user->authProtocol, user->authProtocolLen, usmNoAuthProtocol))
        return 1;
    return 0;
}

/* cria (ou atualiza) o usuário com as chaves da sessão, localizadas no engineID */
int create_user_from_session(netsnmp_session *session)
{
    struct usmUser *user;
    int user_just_created = 0;
    if (!session || !session->securityEngineID || session->securityEngineIDLen == 0) return SNMPERR_GENERR;
    user = usm_get_user_from_list(session->securityEngineID, session->securityEngineIDLen, session->securityName, ns_userList, 0);
    if (!user) {
        user = usm_create_user();
        if (!user) return SNMPERR_GENERR;
        user->name = mos_ns13_strdup(session->securityName ? session->securityName : "");
        user->secName = mos_ns13_strdup(session->securityName ? session->securityName : "");
        user->engineID = (u_char *)mos_ns13_memdup(session->securityEngineID, session->securityEngineIDLen);
        if (!user->name || !user->secName || !user->engineID) {
            usm_free_user(user);
            return SNMPERR_GENERR;
        }
        user->engineIDLen = session->securityEngineIDLen;
        user->userStorageType = ST_READONLY;
        user_just_created = 1;
    }
    if (session->securityAuthProto && session->securityAuthProtoLen)
        ns_set_mem((void **)&user->authProtocol, &user->authProtocolLen, session->securityAuthProto, session->securityAuthProtoLen, sizeof(oid));
    if (session->securityAuthLocalKey && session->securityAuthLocalKeyLen) {
        ns_set_mem((void **)&user->authKey, &user->authKeyLen, session->securityAuthLocalKey, session->securityAuthLocalKeyLen, 1);
    } else if (session->securityAuthKeyLen) {
        u_char k[SNMP_MAXBUF_SMALL];
        size_t kl = sizeof(k);
        if (generate_kul(user->authProtocol, (u_int)user->authProtocolLen, session->securityEngineID, session->securityEngineIDLen, session->securityAuthKey,
                         session->securityAuthKeyLen, k, &kl) != SNMPERR_SUCCESS) {
            if (user_just_created) usm_free_user(user);
            return SNMPERR_GENERR;
        }
        ns_set_mem((void **)&user->authKey, &user->authKeyLen, k, kl, 1);
    }
    if (session->securityPrivProto && session->securityPrivProtoLen)
        ns_set_mem((void **)&user->privProtocol, &user->privProtocolLen, session->securityPrivProto, session->securityPrivProtoLen, sizeof(oid));
    if (session->securityPrivLocalKey && session->securityPrivLocalKeyLen) {
        ns_set_mem((void **)&user->privKey, &user->privKeyLen, session->securityPrivLocalKey, session->securityPrivLocalKeyLen, 1);
    } else if (session->securityPrivKeyLen) {
        u_char k[SNMP_MAXBUF_SMALL];
        size_t kl = sizeof(k);
        /* a chave de privacidade é localizada com o hash da autenticação */
        if (generate_kul(user->authProtocol, (u_int)user->authProtocolLen, session->securityEngineID, session->securityEngineIDLen, session->securityPrivKey,
                         session->securityPrivKeyLen, k, &kl) != SNMPERR_SUCCESS) {
            if (user_just_created) usm_free_user(user);
            return SNMPERR_GENERR;
        }
        ns_set_mem((void **)&user->privKey, &user->privKeyLen, k, kl, 1);
    }
    if (user_just_created) usm_add_user(user);
    return SNMPERR_SUCCESS;
}

/* ------------------------------------------------------------------ USM: persistência e configuração */
void usm_save_user(struct usmUser *user, const char *token, const char *type)
{
    char line[4096], *cptr;
    if (!user) return;
    snprintf(line, sizeof(line), "%s %d %d ", token, user->userStatus, user->userStorageType);
    cptr = line + strlen(line);
    cptr = read_config_save_octet_string(cptr, user->engineID, user->engineIDLen);
    *cptr++ = ' ';
    cptr = read_config_save_octet_string(cptr, (u_char *)user->name, user->name ? strlen(user->name) : 0);
    *cptr++ = ' ';
    cptr = read_config_save_octet_string(cptr, (u_char *)user->secName, user->secName ? strlen(user->secName) : 0);
    *cptr++ = ' ';
    cptr = read_config_save_objid(cptr, user->cloneFrom, user->cloneFromLen);
    *cptr++ = ' ';
    cptr = read_config_save_objid(cptr, user->authProtocol, user->authProtocolLen);
    *cptr++ = ' ';
    cptr = read_config_save_octet_string(cptr, user->authKey, user->authKeyLen);
    *cptr++ = ' ';
    cptr = read_config_save_objid(cptr, user->privProtocol, user->privProtocolLen);
    *cptr++ = ' ';
    cptr = read_config_save_octet_string(cptr, user->privKey, user->privKeyLen);
    *cptr++ = ' ';
    cptr = read_config_save_octet_string(cptr, user->userPublicString, user->userPublicStringLen);
    *cptr = 0;
    read_config_store(type, line);
}

void usm_save_users_from_list(struct usmUser *user, const char *token, const char *type)
{
    for (; user; user = user->next)
        if (user->userStorageType == ST_NONVOLATILE) usm_save_user(user, token, type);
}

void usm_save_users(const char *token, const char *type) { usm_save_users_from_list(ns_userList, token, type); }

struct usmUser *usm_read_user(const char *line)
{
    struct usmUser *u = usm_create_user();
    char *cp = (char *)line;
    size_t l;
    if (!u || !cp) return usm_free_user(u);
    u->userStatus = atoi(cp);
    cp = skip_token(cp);
    if (!cp) return usm_free_user(u);
    u->userStorageType = atoi(cp);
    cp = skip_token(cp);
    if (!cp) return usm_free_user(u);
    cp = read_config_read_octet_string(cp, &u->engineID, &u->engineIDLen);
    l = 0;
    cp = read_config_read_octet_string(cp, (u_char **)&u->name, &l);
    l = 0;
    cp = read_config_read_octet_string(cp, (u_char **)&u->secName, &l);
    free(u->cloneFrom);
    u->cloneFrom = NULL;
    u->cloneFromLen = 0;
    cp = read_config_read_objid(cp, &u->cloneFrom, &u->cloneFromLen);
    free(u->authProtocol);
    u->authProtocol = NULL;
    u->authProtocolLen = 0;
    cp = read_config_read_objid(cp, &u->authProtocol, &u->authProtocolLen);
    cp = read_config_read_octet_string(cp, &u->authKey, &u->authKeyLen);
    free(u->privProtocol);
    u->privProtocol = NULL;
    u->privProtocolLen = 0;
    cp = read_config_read_objid(cp, &u->privProtocol, &u->privProtocolLen);
    cp = read_config_read_octet_string(cp, &u->privKey, &u->privKeyLen);
    if (cp) read_config_read_octet_string(cp, &u->userPublicString, &u->userPublicStringLen);
    if (!u->name || !u->secName) return usm_free_user(u);
    /* as configurações lidas viram não voláteis de novo */
    if (u->userStorageType == ST_VOLATILE) u->userStorageType = ST_NONVOLATILE;
    return u;
}

void usm_parse_config_usmUser(const char *token, char *line)
{
    struct usmUser *u = usm_read_user(line);
    (void)token;
    if (u) usm_add_user(u);
}

/* troca a chave a partir de uma senha ou chave: "userSetAuthPass secname engineIDLen engineID pass" e afins */
void usm_set_user_password(struct usmUser *user, const char *token, char *line)
{
    char *cp = line;
    u_char *engineID = user ? user->engineID : NULL;
    size_t engineIDLen = user ? user->engineIDLen : 0;
    u_char **key;
    size_t *keyLen;
    u_char userKey[SNMP_MAXBUF_SMALL];
    size_t userKeyLen = sizeof(userKey);
    int type;
    if (!user || !token || !cp) return;
    if (!strcmp(token, "userSetAuthPass")) {
        key = &user->authKey;
        keyLen = &user->authKeyLen;
        type = 0;
    } else if (!strcmp(token, "userSetPrivPass")) {
        key = &user->privKey;
        keyLen = &user->privKeyLen;
        type = 0;
    } else if (!strcmp(token, "userSetAuthKey")) {
        key = &user->authKey;
        keyLen = &user->authKeyLen;
        type = 1;
    } else if (!strcmp(token, "userSetPrivKey")) {
        key = &user->privKey;
        keyLen = &user->privKeyLen;
        type = 1;
    } else if (!strcmp(token, "userSetAuthLocalKey")) {
        key = &user->authKey;
        keyLen = &user->authKeyLen;
        type = 2;
    } else if (!strcmp(token, "userSetPrivLocalKey")) {
        key = &user->privKey;
        keyLen = &user->privKeyLen;
        type = 2;
    } else {
        return;
    }
    if (*key) {
        memset(*key, 0, *keyLen);
        free(*key);
        *key = NULL;
        *keyLen = 0;
    }
    if (type == 0) {
        if (generate_Ku(user->authProtocol, (u_int)user->authProtocolLen, (u_char *)cp, strlen(cp), userKey, &userKeyLen) != SNMPERR_SUCCESS) {
            config_perror("setting key failed (in sc_genKu())");
            return;
        }
    } else if (type == 1) {
        u_char *b = userKey;
        size_t off = 0;
        userKeyLen = sizeof(userKey);
        if (!snmp_hex_to_binary(&b, &userKeyLen, &off, 0, cp)) {
            config_perror("invalid user key");
            return;
        }
        userKeyLen = off;
    }
    if (type < 2) {
        u_char lk[SNMP_MAXBUF_SMALL];
        size_t lkl = sizeof(lk);
        if (generate_kul(user->authProtocol, (u_int)user->authProtocolLen, engineID, engineIDLen, userKey, userKeyLen, lk, &lkl) != SNMPERR_SUCCESS) {
            config_perror("setting key failed (in generate_kul())");
            return;
        }
        *key = (u_char *)mos_ns13_memdup(lk, lkl);
        *keyLen = *key ? lkl : 0;
    } else {
        u_char *b = NULL;
        size_t bl = 0, off = 0;
        if (!snmp_hex_to_binary(&b, &bl, &off, 1, cp)) {
            free(b);
            config_perror("invalid localized user key");
            return;
        }
        *key = b;
        *keyLen = off;
    }
}

void usm_set_password(const char *token, char *line)
{
    char nameBuf[SNMP_MAXBUF_SMALL];
    u_char *engineID = NULL;
    size_t engineIDLen = 0;
    struct usmUser *user;
    char *cp = copy_nword(line, nameBuf, sizeof(nameBuf));
    if (!cp) {
        config_perror("invalid name specifier");
        return;
    }
    if (*cp == '-') {
        cp = skip_token(cp);
    } else if (cp) {
        cp = read_config_read_octet_string(cp, &engineID, &engineIDLen);
    }
    if (!engineID) engineID = snmpv3_generate_engineID(&engineIDLen);
    user = usm_get_user(engineID, engineIDLen, nameBuf);
    free(engineID);
    if (!user) {
        config_perror("not a valid user/engineID pair");
        return;
    }
    usm_set_user_password(user, token, cp);
}

/* createUser [-e ENGINEID] nome (MD5|SHA) senha [DES|AES] [senha] (ou -m/-l para chave em hexa) */
void usm_parse_create_usmUser(const char *token, char *line)
{
    char *cp = line, buf[SNMP_MAXBUF_MEDIUM];
    struct usmUser *u;
    u_char *eid = NULL;
    size_t eidlen = 0;
    int keytype = 0;
    u_char ku[SNMP_MAXBUF_SMALL];
    size_t kul;
    (void)token;
    if (!cp) return;
    u = usm_create_user();
    if (!u) return;
    cp = copy_nword(cp, buf, sizeof(buf));
    if (!strcmp(buf, "-e")) {
        u_char *b = NULL;
        size_t bl = 0, off = 0;
        if (!cp) {
            config_perror("missing engineID");
            usm_free_user(u);
            return;
        }
        cp = copy_nword(cp, buf, sizeof(buf));
        if (!snmp_hex_to_binary(&b, &bl, &off, 1, buf)) {
            free(b);
            config_perror("invalid EngineID argument to -e");
            usm_free_user(u);
            return;
        }
        eid = b;
        eidlen = off;
        if (!cp) {
            usm_free_user(u);
            free(eid);
            return;
        }
        cp = copy_nword(cp, buf, sizeof(buf));
    }
    u->name = mos_ns13_strdup(buf);
    u->secName = mos_ns13_strdup(buf);
    if (eid) {
        u->engineID = eid;
        u->engineIDLen = eidlen;
    } else {
        u->engineID = snmpv3_generate_engineID(&u->engineIDLen);
    }
    if (!u->name || !u->secName || !u->engineID) {
        usm_free_user(u);
        return;
    }
    if (!cp) goto adiciona;
    cp = copy_nword(cp, buf, sizeof(buf));
    if (!strncasecmp(buf, "MD5", 3)) {
        ns_set_mem((void **)&u->authProtocol, &u->authProtocolLen, usmHMACMD5AuthProtocol, USM_LENGTH_OID_TRANSFORM, sizeof(oid));
    } else if (!strncasecmp(buf, "SHA", 3)) {
        ns_set_mem((void **)&u->authProtocol, &u->authProtocolLen, usmHMACSHA1AuthProtocol, USM_LENGTH_OID_TRANSFORM, sizeof(oid));
    } else {
        config_perror("Unknown authentication protocol");
        usm_free_user(u);
        return;
    }
    if (!cp) {
        config_perror("no authentication pass phrase");
        usm_free_user(u);
        return;
    }
    cp = copy_nword(cp, buf, sizeof(buf));
    if (!strcmp(buf, "-m")) keytype = 1;
    else if (!strcmp(buf, "-l")) keytype = 2;
    if (keytype) {
        if (!cp) {
            config_perror("missing key");
            usm_free_user(u);
            return;
        }
        cp = copy_nword(cp, buf, sizeof(buf));
    }
    if (keytype == 0) {
        kul = sizeof(ku);
        if (generate_Ku(u->authProtocol, (u_int)u->authProtocolLen, (u_char *)buf, strlen(buf), ku, &kul) != SNMPERR_SUCCESS) {
            config_perror("could not generate the authentication key from the supplied pass phrase.");
            usm_free_user(u);
            return;
        }
    } else {
        u_char *b = ku;
        size_t bl = sizeof(ku), off = 0;
        if (!snmp_hex_to_binary(&b, &bl, &off, 0, buf)) {
            config_perror("invalid key value argument");
            usm_free_user(u);
            return;
        }
        kul = off;
    }
    if (keytype == 2) {
        ns_set_mem((void **)&u->authKey, &u->authKeyLen, ku, kul, 1);
    } else {
        u_char lk[SNMP_MAXBUF_SMALL];
        size_t lkl = sizeof(lk);
        if (generate_kul(u->authProtocol, (u_int)u->authProtocolLen, u->engineID, u->engineIDLen, ku, kul, lk, &lkl) != SNMPERR_SUCCESS) {
            config_perror("could not generate localized authentication key (Kul) from the master key (Ku).");
            usm_free_user(u);
            return;
        }
        ns_set_mem((void **)&u->authKey, &u->authKeyLen, lk, lkl, 1);
    }
    if (!cp) goto adiciona;
    cp = copy_nword(cp, buf, sizeof(buf));
    if (!strncasecmp(buf, "DES", 3)) {
        ns_set_mem((void **)&u->privProtocol, &u->privProtocolLen, usmDESPrivProtocol, USM_LENGTH_OID_TRANSFORM, sizeof(oid));
    } else if (!strncasecmp(buf, "AES", 3)) {
        ns_set_mem((void **)&u->privProtocol, &u->privProtocolLen, usmAESPrivProtocol, USM_LENGTH_OID_TRANSFORM, sizeof(oid));
    } else {
        config_perror("Unknown privacy protocol");
        usm_free_user(u);
        return;
    }
    /* sem a senha de privacidade, vale a da autenticação */
    keytype = 0;
    if (cp) {
        cp = copy_nword(cp, buf, sizeof(buf));
        if (!strcmp(buf, "-m")) keytype = 1;
        else if (!strcmp(buf, "-l")) keytype = 2;
        if (keytype && cp) cp = copy_nword(cp, buf, sizeof(buf));
        if (keytype == 0) {
            kul = sizeof(ku);
            if (generate_Ku(u->authProtocol, (u_int)u->authProtocolLen, (u_char *)buf, strlen(buf), ku, &kul) != SNMPERR_SUCCESS) {
                config_perror("could not generate privacy key from the supplied pass phrase.");
                usm_free_user(u);
                return;
            }
        } else {
            u_char *b = ku;
            size_t bl = sizeof(ku), off = 0;
            if (!snmp_hex_to_binary(&b, &bl, &off, 0, buf)) {
                config_perror("invalid key value argument");
                usm_free_user(u);
                return;
            }
            kul = off;
        }
    }
    if (keytype == 2) {
        ns_set_mem((void **)&u->privKey, &u->privKeyLen, ku, kul, 1);
    } else {
        u_char lk[SNMP_MAXBUF_SMALL];
        size_t lkl = sizeof(lk);
        if (generate_kul(u->authProtocol, (u_int)u->authProtocolLen, u->engineID, u->engineIDLen, ku, kul, lk, &lkl) != SNMPERR_SUCCESS) {
            config_perror("could not generate localized privacy key (Kul) from the master key (Ku).");
            usm_free_user(u);
            return;
        }
        ns_set_mem((void **)&u->privKey, &u->privKeyLen, lk, lkl, 1);
    }
    /* chave DES: 16 bytes (8 de chave e 8 de pré-IV); AES-128: 16 */
    if (u->privKeyLen > 16) u->privKeyLen = 16;
adiciona:
    usm_add_user(u);
}

/* ------------------------------------------------------------------ USM: sal e tempo */
static void ns_salt_setup(void)
{
    if (ns_salt_init) return;
    ns_salt_init = 1;
    ns_salt_des = arc4random();
    arc4random_buf(&ns_salt_aes, sizeof(ns_salt_aes));
}

static void ns_put32(u_char *p, u_int v)
{
    p[0] = (u_char)(v >> 24);
    p[1] = (u_char)(v >> 16);
    p[2] = (u_char)(v >> 8);
    p[3] = (u_char)v;
}

int usm_set_salt(u_char *iv, size_t *iv_length, u_char *priv_salt, size_t priv_salt_length, u_char *msgSalt)
{
    u_char salt[8];
    int i;
    if (!iv || !iv_length || !priv_salt || !msgSalt || *iv_length < 8 || priv_salt_length < 8) return -1;
    ns_salt_setup();
    ns_put32(salt, (u_int)snmpv3_local_snmpEngineBoots());
    ns_put32(salt + 4, ns_salt_des++);
    memcpy(msgSalt, salt, 8);
    for (i = 0; i < 8; i++) iv[i] = priv_salt[i] ^ salt[i];
    *iv_length = 8;
    return 0;
}

int usm_check_and_update_timeliness(u_char *secEngineID, size_t secEngineIDLen, u_int boots_uint, u_int time_uint, int *error)
{
    u_int myBoots, myTime, theirLast = 0;
    if (ns_is_local_engine(secEngineID, (u_int)secEngineIDLen)) {
        myBoots = (u_int)snmpv3_local_snmpEngineBoots();
        myTime = (u_int)snmpv3_local_snmpEngineTime();
        if (boots_uint == 0x7fffffffU || boots_uint != myBoots || (time_uint > myTime ? time_uint - myTime : myTime - time_uint) > USM_TIME_WINDOW) {
            snmp_increment_statistic(STAT_USMSTATSNOTINTIMEWINDOWS);
            if (error) *error = SNMPERR_USM_NOTINTIMEWINDOW;
            return -1;
        }
        if (error) *error = SNMPERR_SUCCESS;
        return 0;
    }
    if (get_enginetime_ex(secEngineID, (u_int)secEngineIDLen, &myBoots, &myTime, &theirLast, 1) != SNMPERR_SUCCESS) {
        if (error) *error = SNMPERR_USM_GENERICERROR;
        return -1;
    }
    /* RFC 3414 3.2.7b: aceita e guarda o tempo mais novo do engine remoto */
    if (boots_uint > myBoots || (boots_uint == myBoots && time_uint > theirLast)) {
        if (set_enginetime(secEngineID, (u_int)secEngineIDLen, boots_uint, time_uint, 1) != SNMPERR_SUCCESS) {
            if (error) *error = SNMPERR_USM_GENERICERROR;
            return -1;
        }
    }
    if (myBoots != 0 && (boots_uint == 0x7fffffffU || boots_uint < myBoots || (boots_uint == myBoots && time_uint + USM_TIME_WINDOW < myTime))) {
        if (error) *error = SNMPERR_USM_NOTINTIMEWINDOW;
        return -1;
    }
    if (error) *error = SNMPERR_SUCCESS;
    return 0;
}

/* ------------------------------------------------------------------ USM: montagem da mensagem */
static int ns_rgrow(u_char **pkt, size_t *pkt_len, size_t offset, size_t need)
{
    size_t nl;
    u_char *nb;
    if (*pkt && *pkt_len >= offset + need) return 1;
    nl = *pkt_len ? *pkt_len : 256;
    while (nl < offset + need) nl *= 2;
    nb = (u_char *)malloc(nl);
    if (!nb) return 0;
    if (*pkt && offset) memcpy(nb + nl - offset, *pkt + *pkt_len - offset, offset);
    free(*pkt);
    *pkt = nb;
    *pkt_len = nl;
    return 1;
}

static int ns_rraw(u_char **pkt, size_t *pkt_len, size_t *offset, const u_char *data, size_t n)
{
    if (!ns_rgrow(pkt, pkt_len, *offset, n)) return 0;
    *offset += n;
    memcpy(*pkt + *pkt_len - *offset, data, n);
    return 1;
}

struct ns_usm_keys {
    char *name;
    size_t nameLen;
    oid *authProto;
    size_t authProtoLen;
    u_char *authKey;
    size_t authKeyLen;
    oid *privProto;
    size_t privProtoLen;
    u_char *privKey;
    size_t privKeyLen;
};

static int ns_usm_find_keys(void *secStateRef, u_char *secEngineID, size_t secEngineIDLen, char *secName, size_t secNameLen, int secLevel,
                            struct ns_usm_keys *k)
{
    memset(k, 0, sizeof(*k));
    if (secStateRef) {
        struct usmStateReference *r = (struct usmStateReference *)secStateRef;
        k->name = r->usr_name;
        k->nameLen = r->usr_name_length;
        k->authProto = r->usr_auth_protocol;
        k->authProtoLen = r->usr_auth_protocol_length;
        k->authKey = r->usr_auth_key;
        k->authKeyLen = r->usr_auth_key_length;
        k->privProto = r->usr_priv_protocol;
        k->privProtoLen = r->usr_priv_protocol_length;
        k->privKey = r->usr_priv_key;
        k->privKeyLen = r->usr_priv_key_length;
        return SNMPERR_SUCCESS;
    }
    k->name = secName;
    k->nameLen = secNameLen;
    if (secLevel == SNMP_SEC_LEVEL_NOAUTH) return SNMPERR_SUCCESS;
    {
        struct usmUser *u = usm_get_user_from_list(secEngineID, secEngineIDLen, secName, ns_userList, 0);
        if (!u) return SNMPERR_USM_UNKNOWNSECURITYNAME;
        if (usm_check_secLevel(secLevel, u) != 0) return SNMPERR_USM_UNSUPPORTEDSECURITYLEVEL;
        k->authProto = u->authProtocol;
        k->authProtoLen = u->authProtocolLen;
        k->authKey = u->authKey;
        k->authKeyLen = u->authKeyLen;
        k->privProto = u->privProtocol;
        k->privProtoLen = u->privProtocolLen;
        k->privKey = u->privKey;
        k->privKeyLen = u->privKeyLen;
    }
    return SNMPERR_SUCCESS;
}

int usm_rgenerate_out_msg(int msgProcModel, u_char *globalData, size_t globalDataLen, int maxMsgSize, int secModel, u_char *secEngineID,
                          size_t secEngineIDLen, char *secName, size_t secNameLen, int secLevel, u_char *scopedPdu, size_t scopedPduLen, void *secStateRef,
                          u_char **wholeMsg, size_t *wholeMsgLen, size_t *offset)
{
    struct ns_usm_keys k;
    u_int boots = 0, etime = 0;
    u_char salt[8], iv[16];
    size_t saltLen = 0, sp_start, auth_from_end = 0, msg_start;
    long v;
    int rc;
    (void)msgProcModel;
    (void)maxMsgSize;
    (void)secModel;
    (void)scopedPdu;
    rc = ns_usm_find_keys(secStateRef, secEngineID, secEngineIDLen, secName, secNameLen, secLevel, &k);
    if (rc != SNMPERR_SUCCESS) return rc;
    if (ns_is_local_engine(secEngineID, (u_int)secEngineIDLen)) {
        boots = (u_int)snmpv3_local_snmpEngineBoots();
        etime = (u_int)snmpv3_local_snmpEngineTime();
    } else if (secEngineIDLen) {
        get_enginetime(secEngineID, (u_int)secEngineIDLen, &boots, &etime, 1);
    }
    msg_start = *offset - scopedPduLen;
    /* cifra o scopedPDU que já está no fim do buffer */
    if (secLevel == SNMP_SEC_LEVEL_AUTHPRIV) {
        u_char *plain = *wholeMsg + *wholeMsgLen - *offset, *ct;
        size_t ctl = scopedPduLen + 16;
        size_t ivl = sizeof(iv);
        if (!k.privKey || k.privKeyLen < 16) return SNMPERR_USM_ENCRYPTIONERROR;
        if (NS_IS_DES(k.privProto, k.privProtoLen)) {
            if (usm_set_salt(iv, &ivl, k.privKey + 8, k.privKeyLen - 8, salt) != 0) return SNMPERR_USM_ENCRYPTIONERROR;
            saltLen = 8;
        } else if (NS_IS_AES(k.privProto, k.privProtoLen)) {
            ns_salt_setup();
            ns_salt_aes++;
            ns_put32(iv, boots);
            ns_put32(iv + 4, etime);
            ns_put32(salt, (u_int)(ns_salt_aes >> 32));
            ns_put32(salt + 4, (u_int)ns_salt_aes);
            memcpy(iv + 8, salt, 8);
            ivl = 16;
            saltLen = 8;
        } else {
            return SNMPERR_USM_ENCRYPTIONERROR;
        }
        ct = (u_char *)malloc(ctl);
        if (!ct) return SNMPERR_USM_ENCRYPTIONERROR;
        if (sc_encrypt(k.privProto, k.privProtoLen, k.privKey, (u_int)k.privKeyLen, iv, (u_int)ivl, plain, (u_int)scopedPduLen, ct, &ctl) !=
            SNMPERR_SUCCESS) {
            free(ct);
            return SNMPERR_USM_ENCRYPTIONERROR;
        }
        *offset -= scopedPduLen;
        rc = asn_realloc_rbuild_string(wholeMsg, wholeMsgLen, offset, 1, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_OCTET_STR), ct, ctl);
        free(ct);
        if (!rc) return SNMPERR_TOO_LONG;
    }
    sp_start = *offset;
    /* msgSecurityParameters (RFC 3414 2.4), de trás para a frente */
    if (!asn_realloc_rbuild_string(wholeMsg, wholeMsgLen, offset, 1, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_OCTET_STR), salt, saltLen))
        return SNMPERR_TOO_LONG;
    {
        u_char zeros[USM_MD5_AND_SHA_AUTH_LEN];
        size_t al = secLevel == SNMP_SEC_LEVEL_NOAUTH ? 0 : USM_MD5_AND_SHA_AUTH_LEN;
        memset(zeros, 0, sizeof(zeros));
        if (!asn_realloc_rbuild_string(wholeMsg, wholeMsgLen, offset, 1, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_OCTET_STR), zeros, al))
            return SNMPERR_TOO_LONG;
        auth_from_end = *offset - 2;
    }
    if (!asn_realloc_rbuild_string(wholeMsg, wholeMsgLen, offset, 1, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_OCTET_STR), (u_char *)k.name,
                                   k.name ? k.nameLen : 0))
        return SNMPERR_TOO_LONG;
    v = (long)etime;
    if (!asn_realloc_rbuild_int(wholeMsg, wholeMsgLen, offset, 1, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_INTEGER), &v, sizeof(v)))
        return SNMPERR_TOO_LONG;
    v = (long)boots;
    if (!asn_realloc_rbuild_int(wholeMsg, wholeMsgLen, offset, 1, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_INTEGER), &v, sizeof(v)))
        return SNMPERR_TOO_LONG;
    if (!asn_realloc_rbuild_string(wholeMsg, wholeMsgLen, offset, 1, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_OCTET_STR), secEngineID, secEngineIDLen))
        return SNMPERR_TOO_LONG;
    if (!asn_realloc_rbuild_sequence(wholeMsg, wholeMsgLen, offset, 1, (u_char)(ASN_SEQUENCE | ASN_CONSTRUCTOR), *offset - sp_start))
        return SNMPERR_TOO_LONG;
    if (!asn_realloc_rbuild_header(wholeMsg, wholeMsgLen, offset, 1, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_OCTET_STR), *offset - sp_start))
        return SNMPERR_TOO_LONG;
    if (!ns_rraw(wholeMsg, wholeMsgLen, offset, globalData, globalDataLen)) return SNMPERR_TOO_LONG;
    v = SNMP_VERSION_3;
    if (!asn_realloc_rbuild_int(wholeMsg, wholeMsgLen, offset, 1, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_INTEGER), &v, sizeof(v)))
        return SNMPERR_TOO_LONG;
    if (!asn_realloc_rbuild_sequence(wholeMsg, wholeMsgLen, offset, 1, (u_char)(ASN_SEQUENCE | ASN_CONSTRUCTOR), *offset - msg_start))
        return SNMPERR_TOO_LONG;
    if (secLevel != SNMP_SEC_LEVEL_NOAUTH) {
        u_char mac[USM_MD5_AND_SHA_AUTH_LEN];
        size_t ml = sizeof(mac);
        if (sc_generate_keyed_hash(k.authProto, k.authProtoLen, k.authKey, (u_int)k.authKeyLen, *wholeMsg + *wholeMsgLen - *offset, (u_int)*offset, mac,
                                   &ml) != SNMPERR_SUCCESS)
            return SNMPERR_USM_AUTHENTICATIONFAILURE;
        memcpy(*wholeMsg + *wholeMsgLen - auth_from_end, mac, USM_MD5_AND_SHA_AUTH_LEN);
    }
    return SNMPERR_SUCCESS;
}

int usm_generate_out_msg(int msgProcModel, u_char *globalData, size_t globalDataLen, int maxMsgSize, int secModel, u_char *secEngineID,
                         size_t secEngineIDLen, char *secName, size_t secNameLen, int secLevel, u_char *scopedPdu, size_t scopedPduLen, void *secStateRef,
                         u_char *secParams, size_t *secParamsLen, u_char **wholeMsg, size_t *wholeMsgLen)
{
    u_char *buf = NULL;
    size_t bl = 0, off = 0;
    int rc;
    (void)secParams;
    (void)secParamsLen;
    if (!wholeMsg || !*wholeMsg || !wholeMsgLen || !scopedPdu) return SNMPERR_USM_GENERICERROR;
    /* monta de trás para a frente e copia para o começo do buffer de quem chamou */
    if (!ns_rraw(&buf, &bl, &off, scopedPdu, scopedPduLen)) return SNMPERR_USM_GENERICERROR;
    rc = usm_rgenerate_out_msg(msgProcModel, globalData, globalDataLen, maxMsgSize, secModel, secEngineID, secEngineIDLen, secName, secNameLen, secLevel,
                               buf + bl - off, scopedPduLen, secStateRef, &buf, &bl, &off);
    if (rc == SNMPERR_SUCCESS) {
        if (off > *wholeMsgLen) {
            rc = SNMPERR_TOO_LONG;
        } else {
            memcpy(*wholeMsg, buf + bl - off, off);
            *wholeMsgLen = off;
        }
    }
    free(buf);
    return rc;
}

/* ------------------------------------------------------------------ USM: leitura da mensagem */
int usm_parse_security_parameters(u_char *secParams, size_t remaining, u_char *secEngineID, size_t *secEngineIDLen, u_int *boots_uint, u_int *time_uint,
                                  char *secName, size_t *secNameLen, u_char *signature, size_t *signature_length, u_char *salt, size_t *salt_length,
                                  u_char **data_ptr)
{
    u_char *p = secParams, type;
    size_t len = remaining, l;
    long v;
    p = asn_parse_header(p, &len, &type);
    if (!p || type != (ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_OCTET_STR)) return -1;
    p = asn_parse_sequence(p, &len, &type, (u_char)(ASN_SEQUENCE | ASN_CONSTRUCTOR), "usm params");
    if (!p) return -1;
    l = *secEngineIDLen;
    p = asn_parse_string(p, &len, &type, secEngineID, &l);
    if (!p || type != (ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_OCTET_STR)) return -1;
    *secEngineIDLen = l;
    p = asn_parse_int(p, &len, &type, &v, sizeof(v));
    if (!p || type != (ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_INTEGER) || v < 0) return -1;
    *boots_uint = (u_int)v;
    p = asn_parse_int(p, &len, &type, &v, sizeof(v));
    if (!p || type != (ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_INTEGER) || v < 0) return -1;
    *time_uint = (u_int)v;
    l = *secNameLen;
    p = asn_parse_string(p, &len, &type, (u_char *)secName, &l);
    if (!p || type != (ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_OCTET_STR) || l >= *secNameLen) return -1;
    secName[l] = 0;
    *secNameLen = l;
    if (data_ptr) *data_ptr = p;
    l = *signature_length;
    {
        u_char *q = asn_parse_string(p, &len, &type, signature, &l);
        if (!q || type != (ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_OCTET_STR)) return -1;
        /* data_ptr aponta para o conteúdo da autenticação, para zerar antes do HMAC */
        if (data_ptr) *data_ptr = q - l;
        p = q;
    }
    *signature_length = l;
    l = *salt_length;
    p = asn_parse_string(p, &len, &type, salt, &l);
    if (!p || type != (ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_OCTET_STR)) return -1;
    *salt_length = l;
    return 0;
}

int usm_process_in_msg(int msgProcModel, size_t maxMsgSize, u_char *secParams, int secModel, int secLevel, u_char *wholeMsg, size_t wholeMsgLen,
                       u_char *secEngineID, size_t *secEngineIDLen, char *secName, size_t *secNameLen, u_char **scopedPdu, size_t *scopedPduLen,
                       size_t *maxSizeResponse, void **secStateRef, netsnmp_session *sess, u_char msg_flags)
{
    u_char signature[64], salt[64], *auth_ptr = NULL, *data, type;
    size_t sigl = sizeof(signature), saltl = sizeof(salt), remaining, dl;
    u_int boots = 0, etime = 0;
    struct usmUser *user = NULL;
    struct usmStateReference *ref = NULL;
    int err = SNMPERR_SUCCESS, authoritative = sess && sess->isAuthoritative == SNMP_SESS_AUTHORITATIVE;
    (void)msgProcModel;
    (void)secModel;
    (void)msg_flags;
    if (!secParams || !secEngineID || !secName || !scopedPdu || !scopedPduLen) return SNMPERR_USM_GENERICERROR;
    remaining = wholeMsgLen - (size_t)(secParams - wholeMsg);
    if (usm_parse_security_parameters(secParams, remaining, secEngineID, secEngineIDLen, &boots, &etime, secName, secNameLen, signature, &sigl, salt, &saltl,
                                      &auth_ptr) != 0) {
        snmp_increment_statistic(STAT_SNMPINASNPARSEERRS);
        return SNMPERR_USM_PARSEERROR;
    }
    if (maxSizeResponse) *maxSizeResponse = maxMsgSize;
    /* o estado guarda o usuário, para a resposta sair com as mesmas chaves */
    if (secStateRef) {
        ref = usm_malloc_usmStateReference();
        if (!ref) return SNMPERR_USM_GENERICERROR;
        usm_set_usmStateReference_name(ref, secName, *secNameLen);
        usm_set_usmStateReference_engine_id(ref, secEngineID, *secEngineIDLen);
        *secStateRef = ref;
    }
    /* RFC 3414 3.2.3: o engine autoritativo só aceita o próprio engineID */
    if (authoritative && !ns_is_local_engine(secEngineID, (u_int)*secEngineIDLen)) {
        snmp_increment_statistic(STAT_USMSTATSUNKNOWNENGINEIDS);
        return SNMPERR_USM_UNKNOWNENGINEID;
    }
    user = usm_get_user_from_list(secEngineID, *secEngineIDLen, secName, ns_userList, authoritative ? 0 : 1);
    if (!user) {
        if (secLevel != SNMP_SEC_LEVEL_NOAUTH || authoritative) {
            snmp_increment_statistic(STAT_USMSTATSUNKNOWNUSERNAMES);
            return SNMPERR_USM_UNKNOWNSECURITYNAME;
        }
    } else if (usm_check_secLevel(secLevel, user) != 0) {
        snmp_increment_statistic(STAT_USMSTATSUNSUPPORTEDSECLEVELS);
        return SNMPERR_USM_UNSUPPORTEDSECURITYLEVEL;
    }
    if (ref && user) {
        usm_set_usmStateReference_auth_protocol(ref, user->authProtocol, user->authProtocolLen);
        usm_set_usmStateReference_auth_key(ref, user->authKey, user->authKeyLen);
        usm_set_usmStateReference_priv_protocol(ref, user->privProtocol, user->privProtocolLen);
        usm_set_usmStateReference_priv_key(ref, user->privKey, user->privKeyLen);
        usm_set_usmStateReference_sec_level(ref, secLevel);
    }
    if (secLevel != SNMP_SEC_LEVEL_NOAUTH) {
        u_char saved[USM_MD5_AND_SHA_AUTH_LEN];
        int ok;
        if (sigl != USM_MD5_AND_SHA_AUTH_LEN || !auth_ptr) {
            snmp_increment_statistic(STAT_USMSTATSWRONGDIGESTS);
            return SNMPERR_USM_AUTHENTICATIONFAILURE;
        }
        memcpy(saved, auth_ptr, sigl);
        memset(auth_ptr, 0, sigl);
        ok = sc_check_keyed_hash(user->authProtocol, user->authProtocolLen, user->authKey, (u_int)user->authKeyLen, wholeMsg, (u_int)wholeMsgLen, signature,
                                 (u_int)sigl) == SNMPERR_SUCCESS;
        memcpy(auth_ptr, saved, sigl);
        if (!ok) {
            snmp_increment_statistic(STAT_USMSTATSWRONGDIGESTS);
            return SNMPERR_USM_AUTHENTICATIONFAILURE;
        }
        if (usm_check_and_update_timeliness(secEngineID, *secEngineIDLen, boots, etime, &err) != 0) return err;
    } else if (!authoritative && *secEngineIDLen) {
        /* sem autenticação o tempo só serve de pista (descoberta) */
        set_enginetime(secEngineID, (u_int)*secEngineIDLen, boots, etime, 0);
    }
    /* msgData: texto (scopedPDU) ou OCTET STRING cifrado */
    data = auth_ptr;
    {
        size_t sl = remaining;
        u_char *p = asn_parse_header(secParams, &sl, &type);
        if (!p) return SNMPERR_USM_PARSEERROR;
        data = p + sl;
    }
    dl = wholeMsgLen - (size_t)(data - wholeMsg);
    if (secLevel == SNMP_SEC_LEVEL_AUTHPRIV) {
        u_char iv[16];
        size_t ctl = dl, ivl, outl = *scopedPduLen;
        int i;
        data = asn_parse_header(data, &ctl, &type);
        if (!data || type != (ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_OCTET_STR) || saltl != 8 || !user || !user->privKey || user->privKeyLen < 16) {
            snmp_increment_statistic(STAT_USMSTATSDECRYPTIONERRORS);
            return SNMPERR_USM_DECRYPTIONERROR;
        }
        if (NS_IS_DES(user->privProtocol, user->privProtocolLen)) {
            for (i = 0; i < 8; i++) iv[i] = user->privKey[8 + i] ^ salt[i];
            ivl = 8;
        } else {
            ns_put32(iv, boots);
            ns_put32(iv + 4, etime);
            memcpy(iv + 8, salt, 8);
            ivl = 16;
        }
        if (!*scopedPdu || sc_decrypt(user->privProtocol, user->privProtocolLen, user->privKey, (u_int)user->privKeyLen, iv, (u_int)ivl, data,
                                      (u_int)ctl, *scopedPdu, &outl) != SNMPERR_SUCCESS) {
            snmp_increment_statistic(STAT_USMSTATSDECRYPTIONERRORS);
            return SNMPERR_USM_DECRYPTIONERROR;
        }
        *scopedPduLen = outl;
    } else {
        *scopedPdu = data;
        *scopedPduLen = dl;
    }
    return SNMPERR_SUCCESS;
}

/* ------------------------------------------------------------------ USM como modelo de segurança */
static int ns_usm_secmod_rgenerate(struct snmp_secmod_outgoing_params *p)
{
    if (!p) return SNMPERR_GENERR;
    return usm_rgenerate_out_msg(p->msgProcModel, p->globalData, p->globalDataLen, p->maxMsgSize, p->secModel, p->secEngineID, p->secEngineIDLen,
                                 p->secName, p->secNameLen, p->secLevel, p->scopedPdu, p->scopedPduLen, p->secStateRef, p->wholeMsg, p->wholeMsgLen,
                                 p->wholeMsgOffset);
}

static int ns_usm_secmod_generate(struct snmp_secmod_outgoing_params *p)
{
    if (!p) return SNMPERR_GENERR;
    return usm_generate_out_msg(p->msgProcModel, p->globalData, p->globalDataLen, p->maxMsgSize, p->secModel, p->secEngineID, p->secEngineIDLen,
                                p->secName, p->secNameLen, p->secLevel, p->scopedPdu, p->scopedPduLen, p->secStateRef, p->secParams, p->secParamsLen,
                                p->wholeMsg, p->wholeMsgLen);
}

static int ns_usm_secmod_process_in(struct snmp_secmod_incoming_params *p)
{
    if (!p) return SNMPERR_GENERR;
    return usm_process_in_msg(p->msgProcModel, p->maxMsgSize, p->secParams, p->secModel, p->secLevel, p->wholeMsg, p->wholeMsgLen, p->secEngineID,
                              p->secEngineIDLen, p->secName, p->secNameLen, p->scopedPdu, p->scopedPduLen, p->maxSizeResponse, p->secStateRef, p->sess,
                              p->msg_flags);
}

static int ns_usm_pdu_clone(netsnmp_pdu *pdu, netsnmp_pdu *new_pdu)
{
    struct usmStateReference *c = NULL;
    if (pdu->securityStateRef && usm_clone_usmStateReference((struct usmStateReference *)pdu->securityStateRef, &c) == 0) new_pdu->securityStateRef = c;
    return 0;
}

static int ns_usm_session_init(netsnmp_session *in, netsnmp_session *out)
{
    (void)in;
    (void)out;
    return SNMPERR_SUCCESS;
}

/* descoberta do engineID (RFC 3414 4): GET vazio sem autenticação, a resposta é um Report com o engineID */
static int ns_usm_probe_engineid(void *slp, netsnmp_session *session)
{
    netsnmp_pdu *pdu, *resp = NULL;
    netsnmp_session *s = snmp_sess_session(slp);
    int status;
    if (!s) return SNMPERR_GENERR;
    pdu = snmp_pdu_create(SNMP_MSG_GET);
    if (!pdu) return SNMPERR_GENERR;
    pdu->version = SNMP_VERSION_3;
    pdu->securityName = mos_ns13_strdup("");
    pdu->securityNameLen = 0;
    pdu->securityLevel = SNMP_SEC_LEVEL_NOAUTH;
    pdu->securityModel = SNMP_SEC_MODEL_USM;
    status = snmp_sess_synch_response(slp, pdu, &resp);
    if (resp) snmp_free_pdu(resp);
    if (s->securityEngineIDLen == 0) {
        session->s_snmp_errno = status == STAT_TIMEOUT ? SNMPERR_TIMEOUT : SNMPERR_BAD_ENG_ID;
        return SNMPERR_GENERR;
    }
    return SNMPERR_SUCCESS;
}

static void ns_usm_handle_report(void *sessp, netsnmp_transport *transport, netsnmp_session *session, int result, netsnmp_pdu *origpdu)
{
    (void)sessp;
    (void)transport;
    (void)origpdu;
    if (result == SNMPERR_USM_NOTINTIMEWINDOW || result == SNMPERR_NOT_IN_TIME_WINDOW) session->s_snmp_errno = SNMPERR_NOT_IN_TIME_WINDOW;
}

int init_usm_post_config(int majorid, int minorid, void *serverarg, void *clientarg)
{
    struct usmUser *u;
    (void)majorid;
    (void)minorid;
    (void)serverarg;
    (void)clientarg;
    /* o usuário sem nome responde à descoberta (RFC 3414 4) */
    if (usm_get_user_from_list(NULL, 0, "", ns_userList, 0)) return SNMPERR_SUCCESS;
    u = usm_create_initial_user("", usmNoAuthProtocol, USM_LENGTH_OID_TRANSFORM, usmNoPrivProtocol, USM_LENGTH_OID_TRANSFORM);
    if (!u) return SNMPERR_GENERR;
    free(u->engineID);
    u->engineID = NULL;
    u->engineIDLen = 0;
    usm_add_user(u);
    return SNMPERR_SUCCESS;
}

int deinit_usm_post_config(int majorid, int minorid, void *serverarg, void *clientarg)
{
    struct usmUser *u = usm_get_user_from_list(NULL, 0, "", ns_userList, 0);
    (void)majorid;
    (void)minorid;
    (void)serverarg;
    (void)clientarg;
    if (u) {
        usm_remove_user(u);
        usm_free_user(u);
    }
    return SNMPERR_SUCCESS;
}

static int ns_usm_store(int majorID, int minorID, void *serverarg, void *clientarg)
{
    const char *type = (const char *)clientarg;
    (void)majorID;
    (void)minorID;
    (void)serverarg;
    if (!type) type = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_APPTYPE);
    usm_save_users("usmUser", type);
    return SNMPERR_SUCCESS;
}

void init_usm_conf(const char *app)
{
    register_config_handler(app, "usmUser", usm_parse_config_usmUser, NULL, NULL);
    register_config_handler(app, "createUser", usm_parse_create_usmUser, NULL,
                            "username [-e ENGINEID] (MD5|SHA) authpassphrase [DES|AES] [privpassphrase]");
    register_config_handler(app, "userSetAuthPass", usm_set_password, NULL, NULL);
    register_config_handler(app, "userSetPrivPass", usm_set_password, NULL, NULL);
    register_config_handler(app, "userSetAuthKey", usm_set_password, NULL, NULL);
    register_config_handler(app, "userSetPrivKey", usm_set_password, NULL, NULL);
    register_config_handler(app, "userSetAuthLocalKey", usm_set_password, NULL, NULL);
    register_config_handler(app, "userSetPrivLocalKey", usm_set_password, NULL, NULL);
    snmp_register_callback(SNMP_CALLBACK_LIBRARY, SNMP_CALLBACK_STORE_DATA, ns_usm_store, (void *)app);
}

void init_usm(void)
{
    struct snmp_secmod_def *def;
    if (find_sec_mod(SNMP_SEC_MODEL_USM)) return;
    def = (struct snmp_secmod_def *)calloc(1, sizeof(*def));
    if (!def) return;
    def->encode_reverse = ns_usm_secmod_rgenerate;
    def->encode_forward = ns_usm_secmod_generate;
    def->decode = ns_usm_secmod_process_in;
    def->pdu_free_state_ref = usm_free_usmStateReference;
    def->pdu_clone = ns_usm_pdu_clone;
    def->session_setup = ns_usm_session_init;
    def->handle_report = ns_usm_handle_report;
    def->probe_engineid = ns_usm_probe_engineid;
    if (register_sec_mod(SNMP_SEC_MODEL_USM, "usm", def) != SNMPERR_SUCCESS) {
        free(def);
        return;
    }
    sc_init();
    snmp_register_callback(SNMP_CALLBACK_LIBRARY, SNMP_CALLBACK_POST_PREMIB_READ_CONFIG, init_usm_post_config, NULL);
    snmp_register_callback(SNMP_CALLBACK_LIBRARY, SNMP_CALLBACK_SHUTDOWN, deinit_usm_post_config, NULL);
    init_usm_conf(netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_APPTYPE));
}

/* ------------------------------------------------------------------ mensagem v3 (RFC 3412) */
static int ns_rbuild_scoped(u_char **pkt, size_t *pkt_len, size_t *offset, netsnmp_pdu *pdu, u_char *pdu_data, size_t pdu_data_len)
{
    size_t start = *offset;
    if (pdu_data) {
        if (!ns_rraw(pkt, pkt_len, offset, pdu_data, pdu_data_len)) return 0;
    } else if (!snmp_pdu_realloc_rbuild(pkt, pkt_len, offset, pdu)) {
        return 0;
    }
    if (!asn_realloc_rbuild_string(pkt, pkt_len, offset, 1, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_OCTET_STR), (u_char *)pdu->contextName,
                                   pdu->contextName ? pdu->contextNameLen : 0))
        return 0;
    if (!asn_realloc_rbuild_string(pkt, pkt_len, offset, 1, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_OCTET_STR), pdu->contextEngineID,
                                   pdu->contextEngineIDLen))
        return 0;
    return asn_realloc_rbuild_sequence(pkt, pkt_len, offset, 1, (u_char)(ASN_SEQUENCE | ASN_CONSTRUCTOR), *offset - start);
}

/* HeaderData ::= SEQUENCE { msgID, msgMaxSize, msgFlags, msgSecurityModel } */
static size_t ns_build_global(u_char *buf, size_t cap, netsnmp_pdu *pdu, netsnmp_session *session)
{
    u_char *p = buf + 4, flags = 0;
    size_t rem = cap - 4, body;
    long v;
    v = pdu->msgid;
    p = asn_build_int(p, &rem, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_INTEGER), &v, sizeof(v));
    if (!p) return 0;
    v = (long)(session->rcvMsgMaxSize ? session->rcvMsgMaxSize : SNMP_MAX_MSG_SIZE);
    if (v > 0x7fffffffL) v = 0x7fffffffL;
    p = asn_build_int(p, &rem, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_INTEGER), &v, sizeof(v));
    if (!p) return 0;
    if (pdu->securityLevel == SNMP_SEC_LEVEL_AUTHNOPRIV) flags = SNMP_MSG_FLAG_AUTH_BIT;
    else if (pdu->securityLevel == SNMP_SEC_LEVEL_AUTHPRIV) flags = SNMP_MSG_FLAG_AUTH_BIT | SNMP_MSG_FLAG_PRIV_BIT;
    if (pdu->command == SNMP_MSG_GET || pdu->command == SNMP_MSG_GETNEXT || pdu->command == SNMP_MSG_GETBULK || pdu->command == SNMP_MSG_SET ||
        pdu->command == SNMP_MSG_INFORM)
        flags |= SNMP_MSG_FLAG_RPRT_BIT;
    p = asn_build_string(p, &rem, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_OCTET_STR), &flags, 1);
    if (!p) return 0;
    v = pdu->securityModel;
    p = asn_build_int(p, &rem, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_INTEGER), &v, sizeof(v));
    if (!p) return 0;
    body = (size_t)(p - (buf + 4));
    /* cabeçalho curto da SEQUENCE na frente do corpo */
    if (body < 0x80) {
        buf[2] = (u_char)(ASN_SEQUENCE | ASN_CONSTRUCTOR);
        buf[3] = (u_char)body;
        memmove(buf, buf + 2, body + 2);
        return body + 2;
    }
    buf[0] = (u_char)(ASN_SEQUENCE | ASN_CONSTRUCTOR);
    buf[1] = 0x82;
    buf[2] = (u_char)(body >> 8);
    buf[3] = (u_char)body;
    return body + 4;
}

int snmpv3_packet_realloc_rbuild(u_char **pkt, size_t *pkt_len, size_t *offset, netsnmp_session *session, netsnmp_pdu *pdu, u_char *pdu_data,
                                 size_t pdu_data_len)
{
    u_char global[64];
    size_t glen, start = *offset;
    struct snmp_secmod_def *sptr;
    struct snmp_secmod_outgoing_params p;
    if (!session || !pdu) return -1;
    sptr = find_sec_mod(pdu->securityModel);
    if (!sptr || !sptr->encode_reverse) {
        session->s_snmp_errno = SNMPERR_UNKNOWN_SEC_MODEL;
        return -1;
    }
    if (!ns_rbuild_scoped(pkt, pkt_len, offset, pdu, pdu_data, pdu_data_len)) {
        session->s_snmp_errno = SNMPERR_TOO_LONG;
        return -1;
    }
    glen = ns_build_global(global, sizeof(global), pdu, session);
    if (!glen) return -1;
    memset(&p, 0, sizeof(p));
    p.msgProcModel = SNMP_MP_MODEL_SNMPv3;
    p.globalData = global;
    p.globalDataLen = glen;
    p.maxMsgSize = (int)(session->rcvMsgMaxSize ? session->rcvMsgMaxSize : SNMP_MAX_MSG_SIZE);
    p.secModel = pdu->securityModel;
    p.secEngineID = pdu->securityEngineID;
    p.secEngineIDLen = pdu->securityEngineIDLen;
    p.secName = pdu->securityName;
    p.secNameLen = pdu->securityNameLen;
    p.secLevel = pdu->securityLevel;
    p.scopedPdu = *pkt + *pkt_len - *offset;
    p.scopedPduLen = *offset - start;
    p.secStateRef = pdu->securityStateRef;
    p.wholeMsg = pkt;
    p.wholeMsgLen = pkt_len;
    p.wholeMsgOffset = offset;
    p.pdu = pdu;
    p.session = session;
    {
        int rc = sptr->encode_reverse(&p);
        if (rc != SNMPERR_SUCCESS) {
            session->s_snmp_errno = rc;
            return -1;
        }
    }
    return 0;
}

int snmpv3_packet_build(netsnmp_session *session, netsnmp_pdu *pdu, u_char *packet, size_t *out_length, u_char *pdu_data, size_t pdu_data_len)
{
    u_char *buf = NULL;
    size_t bl = 0, off = 0;
    int rc;
    if (!packet || !out_length) return -1;
    rc = snmpv3_packet_realloc_rbuild(&buf, &bl, &off, session, pdu, pdu_data, pdu_data_len);
    if (rc == 0) {
        if (off > *out_length) {
            rc = -1;
            session->s_snmp_errno = SNMPERR_TOO_LONG;
        } else {
            memcpy(packet, buf + bl - off, off);
            *out_length = off;
        }
    }
    free(buf);
    return rc;
}

u_char *snmpv3_scopedPDU_parse(netsnmp_pdu *pdu, u_char *cp, size_t *length)
{
    u_char tmp[SNMP_MAX_ENG_SIZE + 64], type;
    size_t l;
    cp = asn_parse_sequence(cp, length, &type, (u_char)(ASN_SEQUENCE | ASN_CONSTRUCTOR), "plaintext scopedPDU");
    if (!cp) return NULL;
    l = SNMP_MAX_ENG_SIZE;
    cp = asn_parse_string(cp, length, &type, tmp, &l);
    if (!cp || type != (ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_OCTET_STR)) return NULL;
    free(pdu->contextEngineID);
    pdu->contextEngineID = l ? (u_char *)mos_ns13_memdup(tmp, l) : NULL;
    pdu->contextEngineIDLen = pdu->contextEngineID ? l : 0;
    l = sizeof(tmp) - 1;
    cp = asn_parse_string(cp, length, &type, tmp, &l);
    if (!cp || type != (ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_OCTET_STR)) return NULL;
    tmp[l] = 0;
    free(pdu->contextName);
    pdu->contextName = (char *)mos_ns13_memdup(tmp, l + 1);
    pdu->contextNameLen = pdu->contextName ? l : 0;
    return cp;
}

int snmpv3_parse(netsnmp_pdu *pdu, u_char *data, size_t *length, u_char **after_header, netsnmp_session *sess)
{
    u_char type, msg_flags, *cp = data, *secParams, *scoped = NULL, *outbuf = NULL;
    u_char eid[SNMP_MAX_ENG_SIZE];
    char name[SNMP_MAX_SEC_NAME_SIZE];
    size_t len = *length, msglen, l, eidlen = sizeof(eid), namelen = sizeof(name), scopedLen, maxsize = 0;
    long ver, msgid, msgmax, model;
    struct snmp_secmod_def *sptr;
    struct snmp_secmod_incoming_params p;
    int rc;
    if (!pdu || !data || !length) return SNMPERR_BAD_PARSE;
    cp = asn_parse_sequence(cp, &len, &type, (u_char)(ASN_SEQUENCE | ASN_CONSTRUCTOR), "message");
    if (!cp) return SNMPERR_ASN_PARSE_ERR;
    /* o HMAC cobre só a mensagem, sem o que vier depois no buffer */
    msglen = (size_t)(cp - data) + len;
    if (msglen > *length) return SNMPERR_ASN_PARSE_ERR;
    cp = asn_parse_int(cp, &len, &type, &ver, sizeof(ver));
    if (!cp || ver != SNMP_VERSION_3) return SNMPERR_BAD_VERSION;
    cp = asn_parse_sequence(cp, &len, &type, (u_char)(ASN_SEQUENCE | ASN_CONSTRUCTOR), "msgGlobalData");
    if (!cp) return SNMPERR_ASN_PARSE_ERR;
    cp = asn_parse_int(cp, &len, &type, &msgid, sizeof(msgid));
    if (!cp || msgid < 0) return SNMPERR_ASN_PARSE_ERR;
    cp = asn_parse_int(cp, &len, &type, &msgmax, sizeof(msgmax));
    if (!cp || msgmax < SNMP_MIN_MAX_LEN) {
        snmp_increment_statistic(STAT_SNMPINASNPARSEERRS);
        return SNMPERR_ASN_PARSE_ERR;
    }
    l = 1;
    cp = asn_parse_string(cp, &len, &type, &msg_flags, &l);
    if (!cp || l != 1) {
        snmp_increment_statistic(STAT_SNMPINVALIDMSGS);
        return SNMPERR_INVALID_MSG;
    }
    cp = asn_parse_int(cp, &len, &type, &model, sizeof(model));
    if (!cp) return SNMPERR_ASN_PARSE_ERR;
    pdu->version = SNMP_VERSION_3;
    pdu->msgid = msgid;
    pdu->msgParseModel = SNMP_MP_MODEL_SNMPv3;
    pdu->securityModel = (int)model;
    if (msg_flags & SNMP_MSG_FLAG_RPRT_BIT) pdu->flags |= SNMP_MSG_FLAG_RPRT_BIT;
    else pdu->flags &= ~SNMP_MSG_FLAG_RPRT_BIT;
    if ((msg_flags & (SNMP_MSG_FLAG_AUTH_BIT | SNMP_MSG_FLAG_PRIV_BIT)) == SNMP_MSG_FLAG_PRIV_BIT) {
        snmp_increment_statistic(STAT_SNMPINVALIDMSGS);
        return SNMPERR_INVALID_MSG;
    }
    pdu->securityLevel = (msg_flags & SNMP_MSG_FLAG_PRIV_BIT) ? SNMP_SEC_LEVEL_AUTHPRIV
                         : (msg_flags & SNMP_MSG_FLAG_AUTH_BIT) ? SNMP_SEC_LEVEL_AUTHNOPRIV
                                                                : SNMP_SEC_LEVEL_NOAUTH;
    if (after_header) *after_header = cp;
    sptr = find_sec_mod(pdu->securityModel);
    if (!sptr || !sptr->decode) {
        snmp_increment_statistic(STAT_SNMPUNKNOWNSECURITYMODELS);
        return SNMPERR_UNKNOWN_SEC_MODEL;
    }
    secParams = cp;
    if (pdu->securityLevel == SNMP_SEC_LEVEL_AUTHPRIV) {
        outbuf = (u_char *)malloc(msglen);
        if (!outbuf) return SNMPERR_MALLOC;
        scoped = outbuf;
    }
    scopedLen = msglen;
    memset(&p, 0, sizeof(p));
    p.msgProcModel = SNMP_MP_MODEL_SNMPv3;
    p.maxMsgSize = (size_t)msgmax;
    p.secParams = secParams;
    p.secModel = pdu->securityModel;
    p.secLevel = pdu->securityLevel;
    p.wholeMsg = data;
    p.wholeMsgLen = msglen;
    p.secEngineID = eid;
    p.secEngineIDLen = &eidlen;
    p.secName = name;
    p.secNameLen = &namelen;
    p.scopedPdu = &scoped;
    p.scopedPduLen = &scopedLen;
    p.maxSizeResponse = &maxsize;
    p.secStateRef = &pdu->securityStateRef;
    p.sess = sess;
    p.pdu = pdu;
    p.msg_flags = msg_flags;
    rc = sptr->decode(&p);
    /* o nome e o engineID valem também para o Report de erro */
    if (eidlen && eidlen <= sizeof(eid) && rc != SNMPERR_USM_PARSEERROR) {
        free(pdu->securityEngineID);
        pdu->securityEngineID = (u_char *)mos_ns13_memdup(eid, eidlen);
        pdu->securityEngineIDLen = pdu->securityEngineID ? eidlen : 0;
    }
    if (namelen < sizeof(name) && rc != SNMPERR_USM_PARSEERROR) {
        free(pdu->securityName);
        pdu->securityName = (char *)mos_ns13_memdup(name, namelen + 1);
        if (pdu->securityName) pdu->securityName[namelen] = 0;
        pdu->securityNameLen = pdu->securityName ? namelen : 0;
    }
    if (rc != SNMPERR_SUCCESS) {
        /* texto claro: lê o pedido mesmo assim, para o Report levar o request-id (RFC 3412 7.2) */
        if (pdu->securityLevel != SNMP_SEC_LEVEL_AUTHPRIV && rc != SNMPERR_USM_PARSEERROR) {
            u_char t;
            size_t sl = msglen - (size_t)(secParams - data);
            u_char *q = asn_parse_header(secParams, &sl, &t);
            if (q) {
                size_t rest = msglen - (size_t)((q + sl) - data);
                u_char *pp = snmpv3_scopedPDU_parse(pdu, q + sl, &rest);
                if (pp) snmp_pdu_parse(pdu, pp, &rest);
            }
        }
        free(outbuf);
        return rc;
    }
    if (!scoped) {
        free(outbuf);
        return SNMPERR_ASN_PARSE_ERR;
    }
    {
        size_t rest = scopedLen;
        u_char *pp = snmpv3_scopedPDU_parse(pdu, scoped, &rest);
        if (!pp) {
            snmp_increment_statistic(STAT_SNMPINASNPARSEERRS);
            free(outbuf);
            return SNMPERR_ASN_PARSE_ERR;
        }
        if (snmp_pdu_parse(pdu, pp, &rest) != 0) {
            snmp_increment_statistic(STAT_SNMPINASNPARSEERRS);
            free(outbuf);
            return SNMPERR_ASN_PARSE_ERR;
        }
    }
    free(outbuf);
    return SNMPERR_SUCCESS;
}

/* ------------------------------------------------------------------ Reports */
static const oid ns_rpt_unknownSecModels[] = {1, 3, 6, 1, 6, 3, 11, 2, 1, 1, 0};
static const oid ns_rpt_invalidMsgs[] = {1, 3, 6, 1, 6, 3, 11, 2, 1, 2, 0};
static const oid ns_rpt_unknownPDUHandlers[] = {1, 3, 6, 1, 6, 3, 11, 2, 1, 3, 0};
static const oid ns_rpt_unavailableContexts[] = {1, 3, 6, 1, 6, 3, 12, 1, 4, 0};
static const oid ns_rpt_unknownContexts[] = {1, 3, 6, 1, 6, 3, 12, 1, 5, 0};
static const oid ns_rpt_usmStats[] = {1, 3, 6, 1, 6, 3, 15, 1, 1, 0, 0};
#define NS_USMSTATS_LEN 11

int snmpv3_make_report(netsnmp_pdu *pdu, int error)
{
    oid name[NS_USMSTATS_LEN];
    size_t name_len = NS_USMSTATS_LEN;
    int stat, keep_auth = 0;
    long cnt;
    u_char eid[SNMP_MAX_ENG_SIZE];
    size_t eidlen;
    if (!pdu) return SNMPERR_GENERR;
    memcpy(name, ns_rpt_usmStats, sizeof(name));
    switch (error) {
    case SNMPERR_USM_UNKNOWNENGINEID:
    case SNMPERR_UNKNOWN_ENG_ID:
        stat = STAT_USMSTATSUNKNOWNENGINEIDS;
        name[9] = 4;
        break;
    case SNMPERR_USM_UNKNOWNSECURITYNAME:
    case SNMPERR_UNKNOWN_USER_NAME:
        stat = STAT_USMSTATSUNKNOWNUSERNAMES;
        name[9] = 3;
        break;
    case SNMPERR_USM_UNSUPPORTEDSECURITYLEVEL:
    case SNMPERR_UNSUPPORTED_SEC_LEVEL:
        stat = STAT_USMSTATSUNSUPPORTEDSECLEVELS;
        name[9] = 1;
        break;
    case SNMPERR_USM_AUTHENTICATIONFAILURE:
    case SNMPERR_AUTHENTICATION_FAILURE:
        stat = STAT_USMSTATSWRONGDIGESTS;
        name[9] = 5;
        break;
    case SNMPERR_USM_NOTINTIMEWINDOW:
    case SNMPERR_NOT_IN_TIME_WINDOW:
        stat = STAT_USMSTATSNOTINTIMEWINDOWS;
        name[9] = 2;
        keep_auth = 1;
        break;
    case SNMPERR_USM_DECRYPTIONERROR:
    case SNMPERR_DECRYPTION_ERR:
        stat = STAT_USMSTATSDECRYPTIONERRORS;
        name[9] = 6;
        break;
    case SNMPERR_UNKNOWN_SEC_MODEL:
        stat = STAT_SNMPUNKNOWNSECURITYMODELS;
        memcpy(name, ns_rpt_unknownSecModels, sizeof(ns_rpt_unknownSecModels));
        break;
    case SNMPERR_INVALID_MSG:
        stat = STAT_SNMPINVALIDMSGS;
        memcpy(name, ns_rpt_invalidMsgs, sizeof(ns_rpt_invalidMsgs));
        break;
    case SNMPERR_UNKNOWN_PDU:
        stat = STAT_SNMPUNKNOWNPDUHANDLERS;
        memcpy(name, ns_rpt_unknownPDUHandlers, sizeof(ns_rpt_unknownPDUHandlers));
        break;
    default:
        return SNMPERR_GENERR;
    }
    snmp_free_varbind(pdu->variables);
    pdu->variables = NULL;
    free(pdu->securityEngineID);
    eidlen = snmpv3_get_engineID(eid, sizeof(eid));
    pdu->securityEngineID = eidlen ? (u_char *)mos_ns13_memdup(eid, eidlen) : NULL;
    pdu->securityEngineIDLen = pdu->securityEngineID ? eidlen : 0;
    free(pdu->contextEngineID);
    pdu->contextEngineID = eidlen ? (u_char *)mos_ns13_memdup(eid, eidlen) : NULL;
    pdu->contextEngineIDLen = pdu->contextEngineID ? eidlen : 0;
    pdu->command = SNMP_MSG_REPORT;
    pdu->errstat = 0;
    pdu->errindex = 0;
    pdu->flags &= ~SNMP_MSG_FLAG_RPRT_BIT;
    pdu->flags |= UCD_MSG_FLAG_FORCE_PDU_COPY;
    pdu->flags &= ~UCD_MSG_FLAG_EXPECT_RESPONSE;
    /* RFC 3414 3.1.1: só o notInTimeWindow sai autenticado */
    if (!keep_auth || pdu->securityLevel == SNMP_SEC_LEVEL_NOAUTH || !pdu->securityStateRef) {
        pdu->securityLevel = SNMP_SEC_LEVEL_NOAUTH;
        mos_ns13_free_state_ref(pdu);
    } else {
        pdu->securityLevel = SNMP_SEC_LEVEL_AUTHNOPRIV;
    }
    cnt = (long)snmp_get_statistic(stat);
    /* usmStats e snmpMPDStats têm 11 subidentificadores */
    name_len = NS_USMSTATS_LEN;
    if (!snmp_pdu_add_variable(pdu, name, name_len, ASN_COUNTER, &cnt, sizeof(cnt))) return SNMPERR_GENERR;
    return SNMPERR_SUCCESS;
}

int snmpv3_get_report_type(netsnmp_pdu *pdu)
{
    netsnmp_variable_list *v;
    if (!pdu || !(v = pdu->variables)) return SNMPERR_UNKNOWN_REPORT;
    if (v->name_length == NS_USMSTATS_LEN && snmp_oid_compare(v->name, 9, ns_rpt_usmStats, 9) == 0) {
        switch (v->name[9]) {
        case 1: return SNMPERR_UNSUPPORTED_SEC_LEVEL;
        case 2: return SNMPERR_NOT_IN_TIME_WINDOW;
        case 3: return SNMPERR_UNKNOWN_USER_NAME;
        case 4: return SNMPERR_UNKNOWN_ENG_ID;
        case 5: return SNMPERR_AUTHENTICATION_FAILURE;
        case 6: return SNMPERR_DECRYPTION_ERR;
        }
        return SNMPERR_UNKNOWN_REPORT;
    }
    if (v->name_length == 11 && snmp_oid_compare(v->name, 9, ns_rpt_unknownSecModels, 9) == 0) {
        switch (v->name[9]) {
        case 1: return SNMPERR_UNKNOWN_SEC_MODEL;
        case 2: return SNMPERR_INVALID_MSG;
        case 3: return SNMPERR_UNKNOWN_PDU;
        }
    }
    if (v->name_length == 10 && (snmp_oid_compare(v->name, 10, ns_rpt_unavailableContexts, 10) == 0 ||
                                 snmp_oid_compare(v->name, 10, ns_rpt_unknownContexts, 10) == 0))
        return SNMPERR_UNKNOWN_REPORT;
    return SNMPERR_UNKNOWN_REPORT;
}

/* RFC 5343: pergunta o snmpEngineID com o contextEngineID local (0x8000000006) */
int snmpv3_probe_contextEngineID_rfc5343(void *slp, netsnmp_session *session)
{
    static const oid snmpEngineIDoid[] = {1, 3, 6, 1, 6, 3, 10, 2, 1, 1, 0};
    static const u_char probeEngineID[] = {0x80, 0, 0, 0, 6};
    netsnmp_pdu *pdu, *resp = NULL;
    int rc = SNMP_ERR_GENERR;
    if (!session) return SNMP_ERR_GENERR;
    pdu = snmp_pdu_create(SNMP_MSG_GET);
    if (!pdu) return SNMP_ERR_GENERR;
    pdu->version = SNMP_VERSION_3;
    pdu->securityName = mos_ns13_strdup("");
    pdu->securityNameLen = 0;
    pdu->securityLevel = SNMP_SEC_LEVEL_NOAUTH;
    pdu->securityModel = session->securityModel;
    pdu->contextEngineID = (u_char *)mos_ns13_memdup(probeEngineID, sizeof(probeEngineID));
    pdu->contextEngineIDLen = pdu->contextEngineID ? sizeof(probeEngineID) : 0;
    snmp_add_null_var(pdu, snmpEngineIDoid, sizeof(snmpEngineIDoid) / sizeof(oid));
    if (snmp_sess_synch_response(slp, pdu, &resp) == STAT_SUCCESS && resp && resp->variables && resp->variables->type == ASN_OCTET_STR &&
        resp->variables->val_len > 0 && resp->variables->val_len <= SNMP_MAX_ENG_SIZE) {
        free(session->contextEngineID);
        session->contextEngineID = (u_char *)mos_ns13_memdup(resp->variables->val.string, resp->variables->val_len);
        session->contextEngineIDLen = session->contextEngineID ? resp->variables->val_len : 0;
        if (!session->securityEngineIDLen && session->contextEngineID) {
            session->securityEngineID = (u_char *)mos_ns13_memdup(session->contextEngineID, session->contextEngineIDLen);
            session->securityEngineIDLen = session->securityEngineID ? session->contextEngineIDLen : 0;
        }
        rc = SNMP_ERR_NOERROR;
    }
    if (resp) snmp_free_pdu(resp);
    return rc;
}
