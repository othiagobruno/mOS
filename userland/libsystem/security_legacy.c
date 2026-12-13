/*
 * mOS libSystem — o resto da API antiga do Security (SecKeychain.h, SecAccess.h, SecACL.h, SecTrustedApplication.h,
 * SecCertificate.h/SecIdentity.h de preferências, SecKey.h legado, SecCode/SecTask/SecRequirement, SecureDownload.h,
 * AuthSession.h e SecSharedCredential.h).
 *
 * O Keychain do mOS é um só por usuário (security.c) e não tem ACL por aplicativo nem estado trancado. Por isso:
 *  - default, lista de busca e domínio de preferências aceitam o Keychain do mOS (é o único) e guardam o domínio;
 *  - as estruturas de ACL do CDSA (SecACL*, SecAccess* com dono/ACL) devolvem errSecUnimplemented, como o macOS faz com
 *    as que dependem do CSSM; SecAccess/ACL "simples" já respondiam assim em outro arquivo;
 *  - preferências de certificado e identidade usam os itens "mOS-pref:<nome>" de security.c (SecCertificateSetPreferred);
 *  - a identidade do sistema por domínio é a preferência "mOS-system-identity:<domínio>".
 * Chaves legadas: SecKeyGenerate (simétrica) e SecKeyCreatePair (RSA/EC) usam SecKeyGenerateSymmetric e
 * SecKeyCreateRandomKey; o handle de contexto CSSM e o SecAccess inicial não mudam nada.
 * Assinatura de código: o mOS não assina nem hospeda código (todo código é "não assinado", ver security.c), então as
 * funções de hospedagem (SecHost*) dizem errSecCSNotAHost e as de recurso assinado errSecCSUnsigned.
 * SecureDownload: os tíquetes são assinados pela Apple e o mOS não confia nessa cadeia; todo tíquete é inválido.
 */
#include "libc.h"

typedef void *id;
typedef int OSStatus;
id objc_retain(id o);
void objc_release(id o);
id CFRetain(id o);
void CFRelease(id o);
u64 CFGetTypeID(id o);
u64 CFStringGetTypeID(void);
u64 CFArrayGetTypeID(void);
u64 CFDataGetTypeID(void);
u64 CFDictionaryGetTypeID(void);
u8 CFEqual(id a, id b);
long CFArrayGetCount(id a);
id CFArrayGetValueAtIndex(id a, long i);
id CFArrayCreateMutable(void *alloc, long cap, const void *cb);
void CFArrayAppendValue(id a, id v);
id CFDictionaryCreateMutable(void *alloc, long cap, const void *kcb, const void *vcb);
void CFDictionarySetValue(id d, id k, id v);
id CFDictionaryGetValue(id d, id k);
id CFDataCreate(void *alloc, const u8 *b, long n);
const u8 *CFDataGetBytePtr(id d);
long CFDataGetLength(id d);
id CFStringCreateWithBytes(void *alloc, const u8 *b, long n, u32 enc, u8 ext);
id CFErrorCreate(void *alloc, id domain, long code, id info);
extern const char kCFTypeArrayCallBacks[];
extern const char kCFTypeDictionaryKeyCallBacks[], kCFTypeDictionaryValueCallBacks[];
extern const void *kCFErrorDomainOSStatus;
extern void *kCFBooleanTrue;
const char *cx_cstr(id o);
id cx_str(const char *s);
id cx_num_i(long v);
int cx_snprintf(char *buf, size_t n, const char *fmt, ...);
int SecRandomCopyBytes(void *rnd, size_t n, void *out);
void *_Block_copy(const void *b);
void _Block_release(const void *b);
void dispatch_async_f(void *q, void *ctx, void (*fn)(void *));
void *dispatch_get_global_queue(long prio, unsigned long flags);
#define K_(v) ((id)(v))
#define KX(n) extern const void *n;
KX(kSecAttrKeyType) KX(kSecAttrKeyTypeRSA) KX(kSecAttrKeyTypeECSECPrimeRandom) KX(kSecAttrKeyTypeAES) KX(kSecAttrKeyTypeDES)
KX(kSecAttrKeyType3DES) KX(kSecAttrKeyTypeRC2) KX(kSecAttrKeyTypeRC4) KX(kSecAttrKeyTypeCAST) KX(kSecAttrKeySizeInBits)
KX(kSecAttrIsPermanent) KX(kSecClass) KX(kSecClassInternetPassword) KX(kSecAttrServer) KX(kSecAttrAccount) KX(kSecReturnAttributes)
KX(kSecReturnData) KX(kSecMatchLimit) KX(kSecMatchLimitAll) KX(kSecValueData) KX(kSecSharedPassword)

#define errSecSuccess 0
#define errSecUnimplemented (-4)
#define errSecParam (-50)
#define errSecAllocate (-108)
#define errSecItemNotFound (-25300)
#define errSecNoSuchKeychain (-25294)
#define errSecCSUnsigned (-67062)
#define errSecCSNotAHost (-67046)
#define errAuthorizationInvalidRef (-60002)
#define errSessionInvalidAttributes (-60501)
#define errSessionAuthorizationDenied (-60502)
#define errSessionInvalidFlags (-60011)
#define errSecureDownloadInvalidTicket (-20052)
#define errSecureDownloadInvalidDownload (-20053)

static id oserr(long code) { return CFErrorCreate(0, K_(kCFErrorDomainOSStatus), code, 0); }
static int is_a(id o, u64 tid) { return o && CFGetTypeID(o) == tid; }

/* ================================================================ Keychain: default, busca, domínio, ajustes */
OSStatus SecKeychainCopyDomainDefault(int domain, id *kc);
OSStatus SecKeychainItemCopyAccess(id item, id *access);
OSStatus SecIdentitySearchCreate(id kcs, u32 keyUsage, id *search);
/* um Keychain por usuário: o default (de qualquer domínio) já é ele; NULL não é um Keychain */
OSStatus SecKeychainSetDefault(void *kc) { return kc ? errSecSuccess : errSecNoSuchKeychain; }
OSStatus SecKeychainSetDomainDefault(int domain, void *kc) {
    if (domain < 0 || domain > 3) return errSecParam;                        /* kSecPreferencesDomainUser..Dynamic */
    return kc ? errSecSuccess : errSecNoSuchKeychain;
}
/* a lista de busca é sempre o Keychain do usuário; aceita qualquer lista (CFArray) que o app passar */
OSStatus SecKeychainSetSearchList(id list) { return is_a(list, CFArrayGetTypeID()) ? errSecSuccess : errSecParam; }
OSStatus SecKeychainSetDomainSearchList(int domain, id list) {
    if (domain < 0 || domain > 3) return errSecParam;
    return SecKeychainSetSearchList(list);
}
static int g_pref_domain;                                                       /* kSecPreferencesDomainUser */
OSStatus SecKeychainGetPreferenceDomain(int *domain) { if (!domain) return errSecParam; *domain = g_pref_domain; return errSecSuccess; }
OSStatus SecKeychainSetPreferenceDomain(int domain) {
    if (domain < 0 || domain > 3) return errSecParam;
    g_pref_domain = domain;
    return errSecSuccess;
}
/* versão da API do Keychain: o valor que o macOS devolve (lido do Security do host) */
OSStatus SecKeychainGetVersion(u32 *vers) { if (!vers) return errSecParam; *vers = 0x02028000; return errSecSuccess; }
/* SecKeychainSettings {version, lockOnSleep, useLockInterval, lockInterval}: o Keychain do mOS não tranca sozinho
 * (os mesmos valores que o macOS devolve para um Keychain sem trava automática) */
typedef struct { u32 version; u8 lockOnSleep, useLockInterval; u32 lockInterval; } kc_settings_t;
OSStatus SecKeychainCopySettings(void *kc, kc_settings_t *s) {
    (void)kc;
    if (!s) return errSecParam;
    s->lockOnSleep = 0; s->useLockInterval = 0; s->lockInterval = 0x7fffffff;
    return errSecSuccess;
}
/* não há estado trancado (a chave do Keychain é o arquivo mos-keychain.key; ver SecKeychainLock em security.c) */
OSStatus SecKeychainLockAll(void) { return errSecSuccess; }
/* o acesso do Keychain inteiro: o mesmo marcador que SecKeychainItemCopyAccess devolve; trocar não tem efeito porque
 * não há ACL por aplicativo */
OSStatus SecKeychainCopyAccess(void *kc, id *access) {
    (void)kc;
    if (!access) return errSecParam;
    *access = cx_str("mOS-access");
    return *access ? errSecSuccess : errSecAllocate;
}
OSStatus SecKeychainSetAccess(void *kc, id access) { (void)kc; return access ? errSecSuccess : errSecParam; }

/* ================================================================ SecAccess / SecACL do CDSA: sem ACL no mOS */
u64 SecAccessGetTypeID(void) { return 0x5EC0D; }
id SecAccessCreateWithOwnerAndACL(u32 uid, u32 gid, u32 owner_type, id acls, id *err) {
    (void)uid; (void)gid; (void)owner_type; (void)acls;
    if (err) *err = oserr(errSecUnimplemented);
    return 0;
}
OSStatus SecAccessCreateFromOwnerAndACL(const void *owner, u32 n, const void *acls, id *access) {
    (void)owner; (void)n; (void)acls;
    if (!access) return errSecParam;
    *access = 0;
    return errSecUnimplemented;
}
OSStatus SecAccessGetOwnerAndACL(id access, void **owner, u32 *n, void **acls) {
    (void)access;
    if (owner) *owner = 0;
    if (n) *n = 0;
    if (acls) *acls = 0;
    return errSecUnimplemented;
}
OSStatus SecAccessCopyOwnerAndACL(id access, u32 *uid, u32 *gid, u32 *owner_type, id *acls) {
    (void)access;
    if (uid) *uid = 0;
    if (gid) *gid = 0;
    if (owner_type) *owner_type = 0;
    if (acls) *acls = 0;
    return errSecUnimplemented;
}
OSStatus SecAccessCopySelectedACLList(id access, int action, id *list) { (void)access; (void)action; if (list) *list = 0; return errSecUnimplemented; }
OSStatus SecACLCreateFromSimpleContents(id access, id apps, id desc, const void *prompt, id *acl) {
    (void)access; (void)apps; (void)desc; (void)prompt;
    if (acl) *acl = 0;
    return errSecUnimplemented;
}
OSStatus SecACLCreateWithSimpleContents(id access, id apps, id desc, unsigned short prompt, id *acl) {
    (void)access; (void)apps; (void)desc; (void)prompt;
    if (acl) *acl = 0;
    return errSecUnimplemented;
}
OSStatus SecACLCopySimpleContents(id acl, id *apps, id *desc, void *prompt) {
    (void)acl; (void)prompt;
    if (apps) *apps = 0;
    if (desc) *desc = 0;
    return errSecUnimplemented;
}
OSStatus SecACLSetSimpleContents(id acl, id apps, id desc, const void *prompt) { (void)acl; (void)apps; (void)desc; (void)prompt; return errSecUnimplemented; }
OSStatus SecACLRemove(id acl) { (void)acl; return errSecUnimplemented; }
OSStatus SecACLGetAuthorizations(id acl, int *tags, u32 *n) { (void)acl; (void)tags; if (n) *n = 0; return errSecUnimplemented; }
OSStatus SecACLSetAuthorizations(id acl, int *tags, u32 n) { (void)acl; (void)tags; (void)n; return errSecUnimplemented; }
id SecACLCopyAuthorizations(id acl) { (void)acl; return 0; }               /* sem ACL: nenhuma autorização */
OSStatus SecACLUpdateAuthorizations(id acl, id auths) { (void)acl; (void)auths; return errSecUnimplemented; }

/* ================================================================ SecTrustedApplication: o objeto é o CFString do caminho */
/* os dados opacos do app confiável: os bytes do caminho, ou o que o app gravou com SetData (até 32 apps) */
static struct { id app; id data; } g_tapp[32];
OSStatus SecTrustedApplicationCopyData(id app, id *data) {
    if (!app || !data) return errSecParam;
    *data = 0;
    for (int i = 0; i < 32; i++) if (g_tapp[i].app == app) { *data = CFRetain(g_tapp[i].data); return errSecSuccess; }
    if (!is_a(app, CFStringGetTypeID())) return errSecParam;
    const char *p = cx_cstr(app);
    *data = CFDataCreate(0, (const u8 *)(p ? p : ""), p ? (long)strlen(p) : 0);
    return *data ? errSecSuccess : errSecAllocate;
}
OSStatus SecTrustedApplicationSetData(id app, id data) {
    if (!app || !is_a(data, CFDataGetTypeID())) return errSecParam;
    int slot = -1;
    for (int i = 0; i < 32 && slot < 0; i++) if (g_tapp[i].app == app) slot = i;
    for (int i = 0; i < 32 && slot < 0; i++) if (!g_tapp[i].app) slot = i;
    if (slot < 0) return errSecAllocate;
    id copy = CFDataCreate(0, CFDataGetBytePtr(data), CFDataGetLength(data));
    if (!copy) return errSecAllocate;
    if (g_tapp[slot].data) CFRelease(g_tapp[slot].data);
    if (!g_tapp[slot].app) g_tapp[slot].app = CFRetain(app);
    g_tapp[slot].data = copy;
    return errSecSuccess;
}

/* ================================================================ preferências de certificado e identidade */
OSStatus SecCertificateSetPreferred(id cert, id name, id usage);
OSStatus SecIdentitySetPreferred(id ident, id name, id usage);
OSStatus SecIdentityCopyPreference(id name, u32 usage, id issuers, id *ident);
OSStatus SecKeychainFindGenericPassword(void *kc, u32 sl, const char *svc, u32 al, const char *acc, u32 *pl, void **pw, id *item);
OSStatus SecKeychainItemFreeContent(void *attrs, void *data);
id SecCertificateCreateWithData(void *alloc, id der);
/* o uso (keyUsage) e a data não separam preferências no mOS: há uma por nome, como em SecCertificateSetPreferred */
OSStatus SecCertificateSetPreference(id cert, id name, u32 usage, id date) { (void)usage; (void)date; return SecCertificateSetPreferred(cert, name, 0); }
OSStatus SecIdentitySetPreference(id ident, id name, u32 usage) { (void)usage; return SecIdentitySetPreferred(ident, name, 0); }
/* lê o DER guardado no item "mOS-pref:<nome>" (conta "cert") */
OSStatus SecCertificateCopyPreference(id name, u32 usage, id *cert) {
    (void)usage;
    if (!name || !cert) return errSecParam;
    *cert = 0;
    const char *nm = cx_cstr(name);
    char svc[300];
    int sl = cx_snprintf(svc, sizeof svc, "mOS-pref:%s", nm ? nm : "");
    if (sl < 0 || sl >= (int)sizeof svc) return errSecParam;
    u32 dl = 0;
    void *der = 0;
    OSStatus st = SecKeychainFindGenericPassword(0, (u32)sl, svc, 4, "cert", &dl, &der, 0);
    if (st) return st;
    id d = CFDataCreate(0, der, dl);
    SecKeychainItemFreeContent(0, der);
    *cert = d ? SecCertificateCreateWithData(0, d) : 0;
    if (d) CFRelease(d);
    return *cert ? errSecSuccess : errSecItemNotFound;
}
id SecCertificateCopyPreferred(id name, id usage) {
    (void)usage;
    id c = 0;
    return SecCertificateCopyPreference(name, 0, &c) == errSecSuccess ? c : 0;
}
static id sys_ident_name(id domain) {
    const char *d = domain ? cx_cstr(domain) : 0;
    char b[300];
    cx_snprintf(b, sizeof b, "mOS-system-identity:%s", d ? d : "");
    return cx_str(b);
}
OSStatus SecIdentitySetSystemIdentity(id domain, id ident) {
    if (!domain || !ident) return errSecParam;                                 /* NULL apagaria: sem API de remoção aqui */
    id n = sys_ident_name(domain);
    OSStatus st = n ? SecIdentitySetPreferred(ident, n, 0) : errSecAllocate;
    if (n) objc_release(n);
    return st;
}
OSStatus SecIdentityCopySystemIdentity(id domain, id *ident, id *actual) {
    if (!domain || !ident) return errSecParam;
    *ident = 0;
    if (actual) *actual = 0;
    id n = sys_ident_name(domain);
    OSStatus st = n ? SecIdentityCopyPreference(n, 0, 0, ident) : errSecAllocate;
    if (n) objc_release(n);
    if (!st && actual) *actual = CFRetain(domain);
    return st;
}
/* SPI: a busca de identidades por atributos; o mOS filtra só pelo Keychain (os atributos não restringem) */
OSStatus SecIdentitySearchCreateWithAttributes(id attrs, id *search) { (void)attrs; return SecIdentitySearchCreate(0, 0, search); }

/* ================================================================ chaves legadas */
id SecKeyGenerateSymmetric(id params, id *err);
id SecKeyCreateRandomKey(id params, id *err);
id SecKeyCopyPublicKey(id key);
long CFErrorGetCode(id e);
static OSStatus err_code(id e, OSStatus dflt) {
    if (!e) return dflt;
    OSStatus c = (OSStatus)CFErrorGetCode(e);
    CFRelease(e);
    return c ? c : dflt;
}
/* CSSM_ALGID_* simétrico → kSecAttrKeyType* */
static const void *sym_type(u32 alg) {
    switch (alg) {
    case 0x80000001u: return kSecAttrKeyTypeAES;
    case 14: return kSecAttrKeyTypeDES;
    case 17: return kSecAttrKeyType3DES;
    case 23: return kSecAttrKeyTypeRC2;
    case 25: return kSecAttrKeyTypeRC4;
    case 27: return kSecAttrKeyTypeCAST;
    }
    return 0;
}
static id key_params(const void *type, u32 bits, int permanent) {
    id d = CFDictionaryCreateMutable(0, 0, kCFTypeDictionaryKeyCallBacks, kCFTypeDictionaryValueCallBacks);
    if (!d) return 0;
    CFDictionarySetValue(d, K_(kSecAttrKeyType), K_(type));
    if (bits) { id n = cx_num_i((long)bits); CFDictionarySetValue(d, K_(kSecAttrKeySizeInBits), n); objc_release(n); }
    if (permanent) CFDictionarySetValue(d, K_(kSecAttrIsPermanent), (id)kCFBooleanTrue);
    return d;
}
/* chave simétrica nova; com Keychain, o macOS a gravaria lá, mas o Keychain do mOS não guarda chaves simétricas soltas
 * (só senhas, chaves assimétricas e certificados), então ela vive só na memória do processo */
OSStatus SecKeyGenerate(void *kc, u32 alg, u32 bits, u64 cc, u32 usage, u32 attr, id access, id *key) {
    (void)kc; (void)cc; (void)usage; (void)attr; (void)access;
    if (key) *key = 0;
    const void *t = sym_type(alg);
    if (!t) return errSecParam;
    id p = key_params(t, bits, 0);
    if (!p) return errSecAllocate;
    id e = 0, k = SecKeyGenerateSymmetric(p, &e);
    CFRelease(p);
    if (!k) return err_code(e, errSecParam);
    if (e) CFRelease(e);
    if (key) *key = k;
    else objc_release(k);
    return errSecSuccess;
}
/* par RSA (CSSM_ALGID_RSA) ou EC (CSSM_ALGID_ECDSA); com Keychain o par fica gravado nele (kSecAttrIsPermanent) */
OSStatus SecKeyCreatePair(void *kc, u32 alg, u32 bits, u64 cc, u32 pub_usage, u32 pub_attr, u32 priv_usage, u32 priv_attr,
                          id access, id *pub, id *priv) {
    (void)cc; (void)pub_usage; (void)pub_attr; (void)priv_usage; (void)priv_attr; (void)access;
    if (pub) *pub = 0;
    if (priv) *priv = 0;
    const void *t = alg == 42 ? kSecAttrKeyTypeRSA : alg == 73 ? kSecAttrKeyTypeECSECPrimeRandom : 0;
    if (!t) return errSecUnimplemented;                                       /* DSA, DH, FEE: sem gerador no mOS */
    id p = key_params(t, bits, kc != 0);
    if (!p) return errSecAllocate;
    id e = 0, k = SecKeyCreateRandomKey(p, &e);
    CFRelease(p);
    if (!k) return err_code(e, errSecParam);
    if (e) CFRelease(e);
    if (pub) *pub = SecKeyCopyPublicKey(k);
    if (priv) *priv = k;
    else objc_release(k);
    return errSecSuccess;
}
/* o bloco recebe (SecKeyRef pub, SecKeyRef priv, CFErrorRef) na fila pedida */
typedef struct { void *isa; int flags, reserved; void (*invoke)(void *, id, id, id); } pair_blk_t;
typedef struct { id params; void *blk; } pair_job_t;
static void pair_run(void *ctx) {
    pair_job_t *j = ctx;
    id e = 0, k = SecKeyCreateRandomKey(j->params, &e);
    id pk = k ? SecKeyCopyPublicKey(k) : 0;
    ((pair_blk_t *)j->blk)->invoke(j->blk, pk, k, k ? 0 : e);
    if (pk) objc_release(pk);
    if (k) objc_release(k);
    if (e) CFRelease(e);
    if (j->params) CFRelease(j->params);
    _Block_release(j->blk);
    free(j);
}
void SecKeyGeneratePairAsync(id params, void *queue, void *block) {
    if (!block) return;
    pair_job_t *j = malloc(sizeof *j);
    if (!j) return;
    j->params = params ? CFRetain(params) : 0;
    j->blk = _Block_copy(block);
    dispatch_async_f(queue ? queue : dispatch_get_global_queue(0, 0), j, pair_run);
}
/* o formato do embrulho simétrico destas duas funções nunca foi documentado e o macOS também não as implementa
 * (devolvem NULL com errSecUnimplemented); a troca de chave embrulhada vai por SecKeyCreateEncryptedData */
id SecKeyWrapSymmetric(id key, id wrapping, id params, id *err) {
    (void)key; (void)wrapping; (void)params;
    if (err) *err = oserr(errSecUnimplemented);
    return 0;
}
id SecKeyUnwrapSymmetric(id *wrapped, id unwrapping, id params, id *err) {
    (void)wrapped; (void)unwrapping; (void)params;
    if (err) *err = oserr(errSecUnimplemented);
    return 0;
}

/* ================================================================ assinatura de código, tarefas, requisitos */
/* SecCode, SecTask e SecRequirement são CFString no mOS (security.c, mach.c) */
u64 SecTaskGetTypeID(void) { return CFStringGetTypeID(); }
u64 SecRequirementGetTypeID(void) { return CFStringGetTypeID(); }
void *SecTaskCopyValueForEntitlement(void *task, void *entitlement, void **error);
id SecTaskCopyValuesForEntitlements(id task, id ents, id *err) {
    if (err) *err = 0;
    if (!task || !is_a(ents, CFArrayGetTypeID())) { if (err) *err = oserr(errSecParam); return 0; }
    id d = CFDictionaryCreateMutable(0, 0, kCFTypeDictionaryKeyCallBacks, kCFTypeDictionaryValueCallBacks);
    if (!d) return 0;
    long n = CFArrayGetCount(ents);
    for (long i = 0; i < n; i++) {
        id k = CFArrayGetValueAtIndex(ents, i);
        id v = SecTaskCopyValueForEntitlement(task, k, 0);
        if (v) { CFDictionarySetValue(d, k, v); CFRelease(v); }              /* ausentes não entram, como no macOS */
    }
    return d;
}
/* o anfitrião de todo processo é o próprio sistema (não há hospedagem de código no mOS) */
OSStatus SecCodeCopyHost(id guest, u32 flags, id *host) {
    (void)flags;
    if (!guest || !host) return errSecParam;
    *host = cx_str("mOS-code:kernel");
    return *host ? errSecSuccess : errSecAllocate;
}
/* recursos selados e mapeamento da assinatura só existem em código assinado */
OSStatus SecCodeMapMemory(id code, u32 flags) { (void)flags; return code ? errSecCSUnsigned : errSecParam; }
OSStatus SecCodeValidateFileResource(id code, id path, id data, u32 flags) {
    (void)flags;
    return code && path && data ? errSecCSUnsigned : errSecParam;
}
/* API de hospedagem (10.5): o processo não está registrado como anfitrião de código */
OSStatus SecHostCreateGuest(u32 host, u32 status, id path, id attrs, u32 flags, u32 *guest) {
    (void)host; (void)status; (void)path; (void)attrs; (void)flags;
    if (guest) *guest = 0;
    return errSecCSNotAHost;
}
OSStatus SecHostRemoveGuest(u32 host, u32 guest, u32 flags) { (void)host; (void)guest; (void)flags; return errSecCSNotAHost; }
OSStatus SecHostSelectGuest(u32 guest, u32 flags) { (void)guest; (void)flags; return errSecCSNotAHost; }
OSStatus SecHostSelectedGuest(u32 flags, u32 *guest) { (void)flags; if (guest) *guest = 0; return errSecCSNotAHost; }
OSStatus SecHostSetGuestStatus(u32 guest, u32 status, id attrs, u32 flags) { (void)guest; (void)status; (void)attrs; (void)flags; return errSecCSNotAHost; }
OSStatus SecHostSetHostingPort(u32 port, u32 flags) { (void)port; (void)flags; return errSecCSNotAHost; }

/* ================================================================ autorização e sessão */
/* a referência privilegiada só existe numa ferramenta lançada por AuthorizationExecuteWithPrivileges, que o mOS recusa */
OSStatus AuthorizationCopyPrivilegedReference(void **auth, u32 flags) {
    (void)flags;
    if (auth) *auth = 0;
    return errAuthorizationInvalidRef;
}
/* o processo já está na sessão de login (a única do mOS); criar outra é "reinicializar a sessão" */
OSStatus SessionCreate(u32 flags, u32 attrs) {
    if (flags & ~0x8000u) return errSessionInvalidFlags;                      /* sessionKeepCurrentBootstrap */
    if (attrs & ~(0x0010u | 0x0020u | 0x1000u)) return errSessionInvalidAttributes;
    return errSessionAuthorizationDenied;
}

/* ================================================================ SecureDownload: nenhum tíquete é aceito */
OSStatus SecureDownloadCreateWithTicket(id ticket, void *setup, void *setup_ctx, void *eval, void *eval_ctx, void **ref) {
    (void)setup; (void)setup_ctx; (void)eval; (void)eval_ctx;
    if (ref) *ref = 0;
    return ticket && ref ? errSecureDownloadInvalidTicket : errSecParam;
}
/* sem download aberto, todo SecureDownloadRef é inválido */
OSStatus SecureDownloadCopyURLs(void *ref, id *urls) { (void)ref; if (urls) *urls = 0; return errSecureDownloadInvalidDownload; }
OSStatus SecureDownloadCopyName(void *ref, id *name) { (void)ref; if (name) *name = 0; return errSecureDownloadInvalidDownload; }
OSStatus SecureDownloadCopyCreationDate(void *ref, id *date) { (void)ref; if (date) *date = 0; return errSecureDownloadInvalidDownload; }
OSStatus SecureDownloadGetDownloadSize(void *ref, long long *size) { (void)ref; if (size) *size = 0; return errSecureDownloadInvalidDownload; }
OSStatus SecureDownloadUpdateWithData(void *ref, id data) { (void)ref; (void)data; return errSecureDownloadInvalidDownload; }
OSStatus SecureDownloadFinished(void *ref) { (void)ref; return errSecureDownloadInvalidDownload; }
OSStatus SecureDownloadRelease(void *ref) { return ref ? errSecureDownloadInvalidDownload : errSecParam; }
/* o lugar do tíquete vem do servidor de download da Apple (não há convenção local documentada); o mOS não busca tíquetes */
OSStatus SecureDownloadCopyTicketLocation(id url, id *loc) { if (loc) *loc = 0; return url && loc ? errSecUnimplemented : errSecParam; }

/* ================================================================ credenciais web compartilhadas */
/* "xxx-xxx-xxx-xxx" com letras dos três conjuntos do cabeçalho e ao menos uma de cada */
id SecCreateSharedWebCredentialPassword(void) {
    static const char lo[] = "abcdefghkmnopqrstuvwxy", up[] = "ABCDEFGHJKLMNPQRSTUVWXYZ", dg[] = "3456789";
    const size_t nl = sizeof lo - 1, nu = sizeof up - 1, nd = sizeof dg - 1, tot = nl + nu + nd;
    char out[16];
    for (int tries = 0; tries < 64; tries++) {
        u8 r[12];
        if (SecRandomCopyBytes(0, sizeof r, r)) return 0;
        int has_l = 0, has_u = 0, has_d = 0, o = 0;
        for (int i = 0; i < 12; i++) {
            size_t v = (size_t)r[i] % tot;                                    /* 53 símbolos: o viés de módulo é < 1% */
            char c = v < nl ? lo[v] : v < nl + nu ? up[v - nl] : dg[v - nl - nu];
            has_l |= v < nl; has_u |= v >= nl && v < nl + nu; has_d |= v >= nl + nu;
            if (i && i % 3 == 0) out[o++] = '-';
            out[o++] = c;
        }
        out[o] = 0;
        if (has_l && has_u && has_d) return cx_str(out);
    }
    return 0;
}
/* as credenciais "compartilhadas" do mOS são as senhas de internet do Keychain do usuário para aquele servidor;
 * o bloco recebe (CFArrayRef de {kSecAttrServer, kSecAttrAccount, kSecSharedPassword}, CFErrorRef) */
OSStatus SecItemCopyMatching(id query, id *result);
typedef struct { void *isa; int flags, reserved; void (*invoke)(void *, id, id); } swc_blk_t;
typedef struct { id fqdn, account; void *blk; } swc_job_t;
static void swc_run(void *ctx) {
    swc_job_t *j = ctx;
    id q = CFDictionaryCreateMutable(0, 0, kCFTypeDictionaryKeyCallBacks, kCFTypeDictionaryValueCallBacks);
    id res = 0, out = 0, err = 0;
    OSStatus st = errSecAllocate;
    if (q) {
        CFDictionarySetValue(q, K_(kSecClass), K_(kSecClassInternetPassword));
        if (j->fqdn) CFDictionarySetValue(q, K_(kSecAttrServer), j->fqdn);
        if (j->account) CFDictionarySetValue(q, K_(kSecAttrAccount), j->account);
        CFDictionarySetValue(q, K_(kSecReturnAttributes), (id)kCFBooleanTrue);
        CFDictionarySetValue(q, K_(kSecReturnData), (id)kCFBooleanTrue);
        CFDictionarySetValue(q, K_(kSecMatchLimit), K_(kSecMatchLimitAll));
        st = SecItemCopyMatching(q, &res);
        CFRelease(q);
    }
    if (!st && is_a(res, CFArrayGetTypeID())) {
        out = CFArrayCreateMutable(0, 0, kCFTypeArrayCallBacks);
        long n = CFArrayGetCount(res);
        for (long i = 0; out && i < n; i++) {
            id it = CFArrayGetValueAtIndex(res, i);
            if (!is_a(it, CFDictionaryGetTypeID())) continue;
            id e = CFDictionaryCreateMutable(0, 0, kCFTypeDictionaryKeyCallBacks, kCFTypeDictionaryValueCallBacks);
            if (!e) continue;
            id srv = CFDictionaryGetValue(it, K_(kSecAttrServer)), acc = CFDictionaryGetValue(it, K_(kSecAttrAccount));
            id pw = CFDictionaryGetValue(it, K_(kSecValueData));
            if (srv) CFDictionarySetValue(e, K_(kSecAttrServer), srv);
            if (acc) CFDictionarySetValue(e, K_(kSecAttrAccount), acc);
            if (is_a(pw, CFDataGetTypeID())) {
                id s = CFStringCreateWithBytes(0, CFDataGetBytePtr(pw), CFDataGetLength(pw), 0x08000100u, 0);   /* UTF-8 */
                if (s) { CFDictionarySetValue(e, K_(kSecSharedPassword), s); CFRelease(s); }
            }
            CFArrayAppendValue(out, e);
            CFRelease(e);
        }
    }
    if (res) CFRelease(res);
    if (!out || !CFArrayGetCount(out)) err = oserr(st ? st : errSecItemNotFound);
    ((swc_blk_t *)j->blk)->invoke(j->blk, out, err);
    if (out) CFRelease(out);
    if (err) CFRelease(err);
    if (j->fqdn) CFRelease(j->fqdn);
    if (j->account) CFRelease(j->account);
    _Block_release(j->blk);
    free(j);
}
void SecRequestSharedWebCredential(id fqdn, id account, void *block) {
    if (!block) return;
    swc_job_t *j = malloc(sizeof *j);
    if (!j) return;
    j->fqdn = fqdn ? CFRetain(fqdn) : 0;
    j->account = account ? CFRetain(account) : 0;
    j->blk = _Block_copy(block);
    dispatch_async_f(dispatch_get_global_queue(0, 0), j, swc_run);
}
