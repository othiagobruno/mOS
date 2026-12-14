/*
 * mOS libSystem — AppleArchive (libAppleArchive.dylib): os blobs AAEntryACLBlob (a ACL de uma entrada, campo "ACL")
 * e AEAAuthData (os dados de autenticação de um AppleEncryptedArchive), com os formatos do SDK.
 *
 * Formatos (comentados no SDK e medidos no macOS 27.2 com a libAppleArchive do sistema):
 *   AuthData  por entrada: u32 LE com o tamanho do registro (4 + chave + NUL + valor), a chave com NUL, o valor.
 *             Chave vazia e chave repetida são aceitas.
 *   ACL       por ACE: u32 LE com o tamanho (22 + qualificador), o tipo ('A' permitir, 'D' negar), u64 LE das
 *             flags, u64 LE das permissões, o tipo do qualificador ('U' usuário, 'G' grupo, 'S' SID, 'I' UUID) e o
 *             qualificador, sem NUL. As permissões e as flags guardadas são os valores do <sys/acl.h> do macOS:
 *             permissões nos bits 1..13 e 20; flags INHERITED, FILE/DIRECTORY/LIMIT/ONLY_INHERIT e NO_INHERIT.
 *             Tag fora de ALLOW/DENY, bit fora dessas máscaras (inclusive ACL_FLAG_DEFER_INHERIT) ou qualificador
 *             de outro tipo: -1, como no Mac.
 *   Erros     índice fora do intervalo, capacidade curta (chave: precisa caber o NUL; dados e qualificador: o
 *             tamanho exato basta) e blob malformado: -1 / NULL. Capacidade 0 só devolve o tamanho.
 *
 * O disco do mOS não guarda ACL: AAEntryACLBlobCreateWithPath devolve a ACL vazia de um caminho que existe (como num
 * arquivo sem ACL no Mac) e NULL se o caminho não existe; AAEntryACLBlobApplyToPath aplica a ACL vazia (0, como no
 * Mac, inclusive com AA_FLAG_REPLACE_ATTRIBUTES) e recusa (-1) uma ACL com entradas, como um volume sem suporte a ACL.
 * Código próprio; só os nomes e as assinaturas vêm do SDK. MOS_HOST_TEST compila no host com o prefixo aax_ para o
 * teste contra a libAppleArchive do sistema.
 */
#ifdef MOS_HOST_TEST
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#define AAX(n) aax_##n
typedef struct stat acl_stat_t;
#else
typedef unsigned char uint8_t;
typedef unsigned int uint32_t;
typedef unsigned long long uint64_t;
typedef unsigned long size_t;
#define AAX(n) n
typedef struct { uint64_t opaco[32]; } acl_stat_t;   /* só o retorno do lstat interessa */
void *malloc(size_t n);
void *realloc(void *p, size_t n);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
void *memmove(void *d, const void *s, size_t n);
size_t strlen(const char *s);
int lstat(const char *p, acl_stat_t *st);
#endif

typedef uint64_t AAFlagSet;
typedef struct AEAContext_impl *AEAContext;
typedef uint32_t AEAContextField;
typedef uint32_t AEAContextFieldRepresentation;
int AEAContextGetFieldBlob(AEAContext c, AEAContextField f, AEAContextFieldRepresentation rep, size_t cap,
                                 uint8_t *buf, size_t *n);

/* ------------------------------------------------------------------------------------- blob de registros (comum)
 * Os dois blobs são uma sequência de registros que começam pelo u32 LE do próprio tamanho. */
typedef struct {
    uint8_t *b;        /* registros codificados, na ordem */
    size_t n, cap;
    uint32_t cont;
} acl_blob_t;

static uint32_t rd32(const uint8_t *p) { return (uint32_t)p[0] | (uint32_t)p[1] << 8 | (uint32_t)p[2] << 16 | (uint32_t)p[3] << 24; }
static uint64_t rd64(const uint8_t *p) { return (uint64_t)rd32(p) | (uint64_t)rd32(p + 4) << 32; }
static void wr32(uint8_t *p, uint32_t v) { p[0] = (uint8_t)v; p[1] = (uint8_t)(v >> 8); p[2] = (uint8_t)(v >> 16); p[3] = (uint8_t)(v >> 24); }
static void wr64(uint8_t *p, uint64_t v) { wr32(p, (uint32_t)v); wr32(p + 4, (uint32_t)(v >> 32)); }

/* posição do registro i, ou -1 */
static long blob_pos(const acl_blob_t *x, uint32_t i) {
    if (!x || i >= x->cont) return -1;
    size_t o = 0;
    for (uint32_t k = 0; k < i; k++) o += rd32(x->b + o);
    return (long)o;
}
static int blob_reserva(acl_blob_t *x, size_t extra) {
    if (x->n + extra <= x->cap) return 0;
    size_t c = x->cap ? x->cap * 2 : 64;
    while (c < x->n + extra) c *= 2;
    uint8_t *nb = (uint8_t *)realloc(x->b, c);
    if (!nb) return -1;
    x->b = nb; x->cap = c;
    return 0;
}
/* troca o registro i (ou acrescenta, i == cont) pelo registro rec de tamanho k */
static int blob_poe(acl_blob_t *x, uint32_t i, const uint8_t *rec, size_t k) {
    if (i > x->cont) return -1;
    size_t o = i == x->cont ? x->n : (size_t)blob_pos(x, i);
    size_t velho = i == x->cont ? 0 : rd32(x->b + o);
    if (k > velho && blob_reserva(x, k - velho) < 0) return -1;
    memmove(x->b + o + k, x->b + o + velho, x->n - o - velho);
    memcpy(x->b + o, rec, k);
    x->n = x->n - velho + k;
    if (i == x->cont) x->cont++;
    return 0;
}
static int blob_tira(acl_blob_t *x, uint32_t i) {
    long o = blob_pos(x, i);
    if (o < 0) return -1;
    size_t k = rd32(x->b + o);
    memmove(x->b + o, x->b + o + k, x->n - (size_t)o - k);
    x->n -= k; x->cont--;
    return 0;
}
static void blob_limpa(acl_blob_t *x) { x->n = 0; x->cont = 0; }
static acl_blob_t *blob_novo(void) {
    acl_blob_t *x = (acl_blob_t *)malloc(sizeof *x);
    if (x) { x->b = 0; x->n = x->cap = 0; x->cont = 0; }
    return x;
}
static void blob_fim(acl_blob_t *x) { if (x) { free(x->b); free(x); } }

/* ----------------------------------------------------------------------------------------------- AEAAuthData */
typedef acl_blob_t *AEAAuthData;

/* registro: tamanho >= 5, cabe no resto, e a chave termina com NUL dentro dele */
static int auth_valida(const uint8_t *d, size_t n, uint32_t *cont) {
    size_t o = 0; uint32_t c = 0;
    while (o < n) {
        if (n - o < 4) return -1;
        uint32_t k = rd32(d + o);
        if (k < 5 || k > n - o) return -1;
        size_t j = 4;
        while (j < k && d[o + j]) j++;
        if (j == k) return -1;
        o += k; c++;
    }
    *cont = c;
    return 0;
}

AEAAuthData AAX(AEAAuthDataCreate)(void) { return blob_novo(); }
void AAX(AEAAuthDataDestroy)(AEAAuthData a) { blob_fim(a); }

AEAAuthData AAX(AEAAuthDataCreateWithContext)(AEAContext c) {
    if (!c) return 0;
    AEAAuthData a = blob_novo();
    if (!a) return 0;
    size_t n = 0;
    if (AEAContextGetFieldBlob(c, 5 /* AEA_CONTEXT_FIELD_AUTH_DATA */, 0, 0, 0, &n) < 0 || n == 0) return a;
    uint32_t cont = 0;
    if (blob_reserva(a, n) < 0 || AEAContextGetFieldBlob(c, 5, 0, n, a->b, &n) < 0 ||
        auth_valida(a->b, n, &cont) < 0) {
        blob_fim(a);
        return 0;
    }
    a->n = n; a->cont = cont;
    return a;
}

uint32_t AAX(AEAAuthDataGetEntryCount)(AEAAuthData a) { return a ? a->cont : 0; }

int AAX(AEAAuthDataGetEntry)(AEAAuthData a, uint32_t i, size_t key_cap, char *key, size_t *key_len,
                             size_t data_cap, uint8_t *data, size_t *data_size) {
    long o = blob_pos(a, i);
    if (o < 0) return -1;
    const uint8_t *r = a->b + o;
    uint32_t k = rd32(r);
    size_t kl = strlen((const char *)r + 4), dl = k - 5 - kl;
    if (key_cap && key_cap <= kl) return -1;
    if (data_cap && data_cap < dl) return -1;
    if (key_len) *key_len = kl;
    if (data_size) *data_size = dl;
    if (key_cap && key) memcpy(key, r + 4, kl + 1);
    if (data_cap && data && dl) memcpy(data, r + 5 + kl, dl);
    return 0;
}

static int auth_poe(AEAAuthData a, uint32_t i, const char *key, const uint8_t *data, size_t dn) {
    if (!a || !key || (dn && !data)) return -1;
    size_t kl = strlen(key), k = 5 + kl + dn;
    if (k > 0xffffffffu) return -1;
    uint8_t *rec = (uint8_t *)malloc(k);
    if (!rec) return -1;
    wr32(rec, (uint32_t)k);
    memcpy(rec + 4, key, kl + 1);
    if (dn) memcpy(rec + 5 + kl, data, dn);
    int r = blob_poe(a, i, rec, k);
    free(rec);
    return r;
}
int AAX(AEAAuthDataAppendEntry)(AEAAuthData a, const char *key, const uint8_t *data, size_t dn) {
    return a ? auth_poe(a, a->cont, key, data, dn) : -1;
}
int AAX(AEAAuthDataSetEntry)(AEAAuthData a, uint32_t i, const char *key, const uint8_t *data, size_t dn) {
    if (!a || i >= a->cont) return -1;
    return auth_poe(a, i, key, data, dn);
}
int AAX(AEAAuthDataClear)(AEAAuthData a) { if (!a) return -1; blob_limpa(a); return 0; }
int AAX(AEAAuthDataRemoveEntry)(AEAAuthData a, uint32_t i) { return blob_tira(a, i); }
size_t AAX(AEAAuthDataGetEncodedSize)(AEAAuthData a) { return a ? a->n : 0; }
const uint8_t *AAX(AEAAuthDataGetEncodedData)(AEAAuthData a) { return a ? a->b : 0; }

/* -------------------------------------------------------------------------------------------- AAEntryACLBlob */
typedef acl_blob_t *AAEntryACLBlob;
typedef struct {
    uint32_t tag;              /* ACL_EXTENDED_ALLOW (1) ou ACL_EXTENDED_DENY (2) */
    uint64_t perms;
    uint64_t flags;
    uint32_t qualifier_type;   /* 'U' 'G' 'S' 'I' */
} AAAccessControlEntry;

enum {
    ACE_PERMS_OK = 0x103ffe,          /* ACL_READ_DATA (1 << 1) .. ACL_CHANGE_OWNER (1 << 13), ACL_SYNCHRONIZE (1 << 20) */
    ACE_FLAGS_OK = 0x201f0,           /* INHERITED, FILE/DIRECTORY/LIMIT/ONLY_INHERIT, ACL_FLAG_NO_INHERIT */
    ACE_FIXO = 22,                    /* u32 + tipo + u64 + u64 + tipo do qualificador */
};
static int ace_qual_ok(uint32_t q) { return q == 'U' || q == 'G' || q == 'S' || q == 'I'; }

static int acl_valida(const uint8_t *d, size_t n, uint32_t *cont) {
    size_t o = 0; uint32_t c = 0;
    while (o < n) {
        if (n - o < ACE_FIXO) return -1;
        uint32_t k = rd32(d + o);
        if (k < ACE_FIXO || k > n - o) return -1;
        if ((d[o + 4] != 'A' && d[o + 4] != 'D') || !ace_qual_ok(d[o + 21]) ||
            (rd64(d + o + 5) & ~(uint64_t)ACE_FLAGS_OK) || (rd64(d + o + 13) & ~(uint64_t)ACE_PERMS_OK))
            return -1;
        o += k; c++;
    }
    *cont = c;
    return 0;
}

AAEntryACLBlob AAX(AAEntryACLBlobCreate)(void) { return blob_novo(); }
void AAX(AAEntryACLBlobDestroy)(AAEntryACLBlob l) { blob_fim(l); }

AAEntryACLBlob AAX(AAEntryACLBlobCreateWithEncodedData)(const uint8_t *d, size_t n) {
    if (n && !d) return 0;
    uint32_t cont = 0;
    if (acl_valida(d, n, &cont) < 0) return 0;
    AAEntryACLBlob l = blob_novo();
    if (!l) return 0;
    if (n && blob_reserva(l, n) < 0) { blob_fim(l); return 0; }
    if (n) memcpy(l->b, d, n);
    l->n = n; l->cont = cont;
    return l;
}

static char *acl_junta(const char *dir, const char *path) {
    size_t a = dir ? strlen(dir) : 0, b = path ? strlen(path) : 0;
    char *r = (char *)malloc(a + b + 2);
    if (!r) return 0;
    size_t n = 0;
    if (a) { memcpy(r, dir, a); n = a; }
    if (b) { if (n && r[n - 1] != '/') r[n++] = '/'; memcpy(r + n, path, b); n += b; }
    if (!n) r[n++] = '.';
    r[n] = 0;
    return r;
}
static int acl_existe(const char *dir, const char *path) {
    char *f = acl_junta(dir, path);
    if (!f) return 0;
    acl_stat_t st;
    int r = lstat(f, &st) == 0;
    free(f);
    return r;
}

AAEntryACLBlob AAX(AAEntryACLBlobCreateWithPath)(const char *dir, const char *path, AAFlagSet flags) {
    (void)flags;
    if (!acl_existe(dir, path)) return 0;
    return blob_novo();   /* o disco do mOS não guarda ACL: o objeto existe e a lista é vazia */
}

int AAX(AAEntryACLBlobApplyToPath)(AAEntryACLBlob l, const char *dir, const char *path, AAFlagSet flags) {
    (void)flags;
    if (!l || !acl_existe(dir, path)) return -1;
    return l->cont ? -1 : 0;   /* sem suporte a ACL no volume, só a lista vazia se aplica */
}

uint32_t AAX(AAEntryACLBlobGetEntryCount)(AAEntryACLBlob l) { return l ? l->cont : 0; }

int AAX(AAEntryACLBlobGetEntry)(AAEntryACLBlob l, uint32_t i, AAAccessControlEntry *ace, size_t qcap, uint8_t *qv,
                                size_t *qsize) {
    long o = blob_pos(l, i);
    if (o < 0 || !ace) return -1;
    const uint8_t *r = l->b + o;
    size_t qn = rd32(r) - ACE_FIXO;
    if (qcap && qcap < qn) return -1;
    ace->tag = r[4] == 'A' ? 1 : 2;
    ace->flags = rd64(r + 5);
    ace->perms = rd64(r + 13);
    ace->qualifier_type = r[21];
    if (qsize) *qsize = qn;
    if (qcap && qv && qn) memcpy(qv, r + ACE_FIXO, qn);
    return 0;
}

static int acl_poe(AAEntryACLBlob l, uint32_t i, const AAAccessControlEntry *ace, const uint8_t *qv, size_t qn) {
    if (!l || !ace || (qn && !qv)) return -1;
    if ((ace->tag != 1 && ace->tag != 2) || (ace->perms & ~(uint64_t)ACE_PERMS_OK) ||
        (ace->flags & ~(uint64_t)ACE_FLAGS_OK) || !ace_qual_ok(ace->qualifier_type))
        return -1;
    size_t k = ACE_FIXO + qn;
    if (k > 0xffffffffu) return -1;
    uint8_t *rec = (uint8_t *)malloc(k);
    if (!rec) return -1;
    wr32(rec, (uint32_t)k);
    rec[4] = ace->tag == 1 ? 'A' : 'D';
    wr64(rec + 5, ace->flags);
    wr64(rec + 13, ace->perms);
    rec[21] = (uint8_t)ace->qualifier_type;
    if (qn) memcpy(rec + ACE_FIXO, qv, qn);
    int r = blob_poe(l, i, rec, k);
    free(rec);
    return r;
}
int AAX(AAEntryACLBlobAppendEntry)(AAEntryACLBlob l, const AAAccessControlEntry *ace, const uint8_t *qv, size_t qn) {
    return l ? acl_poe(l, l->cont, ace, qv, qn) : -1;
}
int AAX(AAEntryACLBlobSetEntry)(AAEntryACLBlob l, uint32_t i, const AAAccessControlEntry *ace, const uint8_t *qv,
                                size_t qn) {
    if (!l || i >= l->cont) return -1;
    return acl_poe(l, i, ace, qv, qn);
}
int AAX(AAEntryACLBlobClear)(AAEntryACLBlob l) { if (!l) return -1; blob_limpa(l); return 0; }
int AAX(AAEntryACLBlobRemoveEntry)(AAEntryACLBlob l, uint32_t i) { return blob_tira(l, i); }
size_t AAX(AAEntryACLBlobGetEncodedSize)(AAEntryACLBlob l) { return l ? l->n : 0; }
const uint8_t *AAX(AAEntryACLBlobGetEncodedData)(AAEntryACLBlob l) { return l ? l->b : 0; }
