/*
 * mOS — libSystem: Security.framework (Keychain, assinatura de código, confiança, chaves, SecureTransport).
 *
 * Por quê (medido com tools/machocheck.c nos sete apps-alvo, docs/compat-apps.md): VS Code, Cursor, Claude, Slack e
 * Grok Bot (Electron) guardam a chave de criptografia de cookies/safeStorage no Keychain ("<App> Safe Storage",
 * fuse EnableCookieEncryption ligado no Claude/Slack/Grok); o Codex CLI guarda o login com o crate keyring
 * (SecItem* e SecKeychain*GenericPassword); o rendezvous Mach do Chromium chama SecCodeCopyGuestWithAttributes para
 * validar o par. Ao todo ~120 funções e ~180 constantes kSec* que o mOS não tinha.
 *
 * O que funciona DE VERDADE:
 *  - Keychain de senhas (kSecClassGenericPassword e kSecClassInternetPassword): SecItemAdd/CopyMatching/Update/
 *    Delete (kSecReturnData/Attributes/Ref, kSecMatchLimitOne/All) e a API antiga SecKeychainFindGenericPassword/
 *    AddGenericPassword/Find e AddInternetPassword/ItemCopyContent/ItemModifyAttributesAndData/ItemDelete/
 *    ItemFreeContent/GetPath (o /usr/bin/security de userland/cli-macos/security.c usa essas), CopyAttributesAndData,
 *    ModifyContent e as buscas SecKeychainSearch/SecIdentitySearch. Senha de internet guarda servidor, conta, domínio,
 *    protocolo, tipo de autenticação, porta e caminho (a chave primária do macOS), mais comentário e invisível; teste de
 *    host em tools/keychain-hosttest.sh. Os itens ficam em
 *    $HOME/Library/Keychains/mos-keychain.txt. A versão 2 do arquivo é ciphertext (HMAC em modo
 *    contador + MAC). A chave são 32 bytes de RDSEED/RDRAND (getentropy falha sem essa fonte), em mos-keychain.key (0600, pasta
 *    0700). Um arquivo versão 2 antigo, cifrado com a chave derivada do login, é aberto uma vez
 *    e regravado com a chave nova; se essa regravação falha, o arquivo original fica no lugar.
 *    A versão 1 (texto) ainda é lida e, na gravação seguinte, vira versão 2.
 *  - SecCertificateCreateWithData/CopyData (o certificado é o DER num CFData), SecCopyErrorMessageString.
 * O que responde "indisponível" com o erro que a API documenta (regra de chrome.c: nunca 0/sucesso sem preencher):
 *  - assinatura de código: a assinatura embutida é lida e conferida (seccode_core.inc: páginas, slots, cdhash);
 *    SecCodeCopySigningInformation dá identificador, time, cdhash, flags, certificados do CMS e entitlements. A
 *    cadeia do CMS não é verificada e os requisitos só entendem identifier/cdhash (o resto reprova). O convidado
 *    do rendezvous do Chromium (sem caminho) continua "não assinado"; o rendezvous está em modo "só validar".
 *  - SecTrust: avaliação devolve "não confiável"; o Chromium/Electron usa o próprio verificador (Chrome Root
 *    Store). As confianças do SecureTransport (securetransport.c), já validadas pelo kernel, avaliam como válidas.
 *  - SecIdentityCreateWithCertificate acha um item kSecClassIdentity ("idnt") cujo segredo é o DER do
 *    certificado. SecItemAdd dessa classe grava o DER e, em kSecAttrGeneric, os bytes da chave privada.
 *    SecIdentityCopyPrivateKey devolve esses bytes como SecKey (seckey.c). SecKey é real em seckey.c (RSA e EC).
 *    PKCS12 e transforms de assinatura: fase 2 de docs/servicos-seguranca-plano.md. O SecureTransport é real: securetransport.c.
 *  - Authorization: criar/liberar funciona; pedir direitos = errAuthorizationDenied.
 * Os stubs antigos de chrome.c/mach.c/darwin.c que este arquivo substitui foram tirados de lá.
 */
typedef unsigned char u8;
typedef unsigned int u32;
typedef unsigned long long u64;
typedef unsigned long size_t;
typedef long ssize_t;
typedef void *id_;
typedef int OSStatus;
typedef unsigned char Boolean;

void *malloc(size_t n);
void *realloc(void *p, size_t n);
void *calloc(size_t a, size_t b);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
int memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
char *getenv(const char *name);
int cx_snprintf(char *buf, size_t n, const char *fmt, ...);
int open(const char *path, int flags, ...);
ssize_t read(int fd, void *b, size_t n);
ssize_t write(int fd, const void *b, size_t n);
int close(int fd);
int mkdir(const char *p, unsigned mode);
int rename(const char *a, const char *b);
int unlink(const char *p);
#define MAC_O_RDONLY 0
#define MAC_O_WRONLY 1
#define MAC_O_CREAT 0x200
#define MAC_O_TRUNC 0x400

/* ---- ponte com o Foundation do mOS (CFStringRef = NSString*, CFDictionaryRef = NSDictionary*...) */
typedef struct cx_class cx_class_t;
cx_class_t *cx_class_named(const char *name);
id_ objc_msgSend(id_ self, void *op, ...);
void *sel_registerName(const char *name);
id_ objc_retain(id_ o);
void objc_release(id_ o);
#define MSG0(T, o, s) ((T (*)(id_, void *))objc_msgSend)((id_)(o), sel_registerName(s))
#define MSG1(T, o, s, a) ((T (*)(id_, void *, __typeof__(a)))objc_msgSend)((id_)(o), sel_registerName(s), (a))
#define CLS(n) ((id_)cx_class_named(n))

id_ CFDictionaryGetValue(id_ d, id_ key);
id_ CFDictionaryCreateMutable(void *alloc, long cap, const void *kcb, const void *vcb);
void CFDictionarySetValue(id_ d, id_ key, id_ val);
id_ CFArrayCreateMutable(void *alloc, long cap, const void *cb);
void CFArrayAppendValue(id_ a, id_ v);
long CFArrayGetCount(id_ a);
id_ CFArrayGetValueAtIndex(id_ a, long i);
u8 CFEqual(id_ a, id_ b);
u8 CFBooleanGetValue(id_ b);
id_ CFRetain(id_ o);
void CFRelease(id_ o);
u64 CFGetTypeID(id_ o);
u64 CFStringGetTypeID(void);
u64 CFDataGetTypeID(void);
long CFDataGetLength(id_ d);
id_ CFDataCreateMutable(void *alloc, long cap);
void CFDataAppendBytes(id_ d, const u8 *b, long n);
const u8 *CFDataGetBytePtr(id_ d);
id_ cx_data_new(const void *b, u64 n);          /* cfdata.c: NSData +1 */
id_ CFDateCreate(void *alloc, double at);
double CFAbsoluteTimeGetCurrent(void);
extern void *kCFBooleanTrue;

static const char *utf8(id_ s) { return s ? MSG0(const char *, s, "UTF8String") : 0; }
/* NSString +1 a partir de bytes UTF-8 (não necessariamente terminados em 0) */
static id_ str_n(const char *s, u64 n) {
    char *t = malloc(n + 1);
    if (!t) return 0;
    memcpy(t, s, n);
    t[n] = 0;
    id_ r = MSG1(id_, CLS("NSString"), "stringWithUTF8String:", t);
    free(t);
    return r ? objc_retain(r) : 0;
}

/* ---- constantes CFString no formato de @"..." (o mesmo de darwin.c/chrome.c) */
extern char cx_cfconst_isa[] __asm__("__CFConstantStringClassReference");
typedef struct { void *isa; u64 flags; const char *s; u64 n; } cfconst_t;
#define K(var, text) \
    static cfconst_t var##_cs = {cx_cfconst_isa, 0x7c8, text, sizeof(text) - 1}; \
    const void *var = &var##_cs;
#include "security_consts.inc"
const void *kSecRandomDefault = 0;              /* SecRandomRef: NULL = gerador padrão, como no macOS */

#define K_(v) ((id_)(v))

/* ---- códigos de erro (SecBase.h, CSCommon.h, Authorization.h) */
#define errSecSuccess 0
#define errSecUnimplemented (-4)
#define errSecParam (-50)
#define errSecDecode (-26275)
#define errSecAllocate (-108)
#define errSecNotAvailable (-25291)
#define errSecDuplicateItem (-25299)
#define errSecItemNotFound (-25300)
#define errSecNoTrustSettings (-25263)
#define errSecNoDefaultKeychain (-25307)
#define errSecInteractionNotAllowed (-25308)
#define errSecCSUnsigned (-67062)
#define errSecCSStaticCodeNotFound (-67068)
#define errAuthorizationDenied (-60005)
#define errAuthorizationSuccess 0

/* ================================================================ Keychain de senhas
 * Um item = classe (genp/inet) + atributos de texto + segredo. A identidade do item (para SecItemAdd recusar
 * duplicatas, como o macOS) é classe + serviço/servidor + conta. */
/* os 7 primeiros são os do formato antigo; os seguintes são opcionais no arquivo (uma linha antiga para antes deles) */
/* senha de internet: domínio, protocolo e tipo de autenticação (texto de 4 letras, "htps"), porta (número em decimal),
 * caminho, comentário; invi/nega são booleanos ("1"/"0") */
enum { F_SVCE, F_ACCT, F_LABL, F_DESC, F_GENA, F_SRVR, F_AGRP, F_ATAG, F_KCLS, F_KTYP, F_KLBL, F_SUBJ, F_ISSR, F_SLNR,
       F_SDMN, F_PTCL, F_ATYP, F_PORT, F_PATH, F_ICMT, F_INVI, F_NEGA, NFIELD };
#define NFIELD_V1 7
static int field_binary(int i) { return i == F_GENA || i == F_ATAG || i == F_KLBL || i == F_SUBJ || i == F_ISSR || i == F_SLNR; }
static int field_number(int i) { return i == F_PORT; }
static int field_bool(int i) { return i == F_INVI || i == F_NEGA; }
static const void *const *field_key[NFIELD];
typedef struct {
    int used;
    u32 id;
    char cls[5];
    u8 *f[NFIELD]; u32 fl[NFIELD];   /* bytes e tamanho de cada atributo (NULL = ausente) */
    u8 *data; u32 dlen;
    double cdat, mdat;
} kitem_t;
static kitem_t *items;
static int nitems, capitems;
static u32 next_id = 1;
static int loaded;
static int kc_blocked; /* versão 2 com MAC ruim: não sobrescreve o arquivo */
#include "kcseal.inc"
extern const char kCFTypeArrayCallBacks[];   /* cfcollections.c: callbacks de objeto CF (retain/isEqual:) */
extern const char kCFTypeDictionaryKeyCallBacks[];   /* cfcollections.c: callbacks de objeto CF (retain/isEqual:) */
extern const char kCFTypeDictionaryValueCallBacks[];   /* cfcollections.c: callbacks de objeto CF (retain/isEqual:) */
static volatile int klock;
static void lock(void) { while (__sync_lock_test_and_set(&klock, 1)) ; }
static void unlock(void) { __sync_lock_release(&klock); }

static void init_keys(void) {
    field_key[F_SVCE] = &kSecAttrService; field_key[F_ACCT] = &kSecAttrAccount; field_key[F_LABL] = &kSecAttrLabel;
    field_key[F_DESC] = &kSecAttrDescription; field_key[F_GENA] = &kSecAttrGeneric; field_key[F_SRVR] = &kSecAttrServer;
    field_key[F_AGRP] = &kSecAttrAccessGroup; field_key[F_ATAG] = &kSecAttrApplicationTag; field_key[F_KCLS] = &kSecAttrKeyClass;
    field_key[F_KTYP] = &kSecAttrKeyType; field_key[F_KLBL] = &kSecAttrApplicationLabel; field_key[F_SUBJ] = &kSecAttrSubject;
    field_key[F_ISSR] = &kSecAttrIssuer; field_key[F_SLNR] = &kSecAttrSerialNumber;
    field_key[F_SDMN] = &kSecAttrSecurityDomain; field_key[F_PTCL] = &kSecAttrProtocol; field_key[F_ATYP] = &kSecAttrAuthenticationType;
    field_key[F_PORT] = &kSecAttrPort; field_key[F_PATH] = &kSecAttrPath; field_key[F_ICMT] = &kSecAttrComment;
    field_key[F_INVI] = &kSecAttrIsInvisible; field_key[F_NEGA] = &kSecAttrIsNegative;
}

static int keychain_path(char *buf, size_t n, int mk) {
    const char *home = getenv("HOME");
    if (!home || !*home) home = "/Usuarios/visitante";
    if (mk) {                                   /* como mkdir -p: cria cada nível que faltar */
        cx_snprintf(buf, n, "%s/Library/Keychains/", home);
        for (char *p = buf + 1; *p; p++)
            if (*p == '/') { *p = 0; mkdir(buf, 0700); *p = '/'; }
    }
    cx_snprintf(buf, n, "%s/Library/Keychains/mos-keychain.txt", home);
    return 1;
}

static int keyfile_path(char *buf, size_t n) {
    const char *home = getenv("HOME");
    if (!home || !*home) home = "/Usuarios/visitante";
    cx_snprintf(buf, n, "%s/Library/Keychains/mos-keychain.key", home);
    return 1;
}

/* formato do arquivo: "mOS-keychain 1\n" e uma linha por item:
 *   classe id cdat mdat dados f0 f1 ... f6\n   (campos binários em hex; "-" = ausente) */
static const char HEX[] = "0123456789abcdef";
static void put_hex(char **o, const u8 *b, u32 n, int present) {
    if (!present) { *(*o)++ = '-'; return; }
    if (!n) { *(*o)++ = '='; return; }          /* presente e vazio */
    for (u32 i = 0; i < n; i++) { *(*o)++ = HEX[b[i] >> 4]; *(*o)++ = HEX[b[i] & 15]; }
}
static int hexv(char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : -1; }
static int get_hex(const char **p, const char *e, u8 **out, u32 *n) {
    const char *s = *p;
    while (s < e && *s == ' ') s++;
    const char *t = s;
    while (t < e && *t != ' ' && *t != '\n') t++;
    *p = t;
    if (t == s) return 0;
    if (*s == '-' && t - s == 1) { *out = 0; *n = 0; return 1; }
    if (*s == '=' && t - s == 1) { *out = malloc(1); *n = 0; return *out != 0; }
    u32 len = (u32)((t - s) / 2);
    u8 *b = malloc(len ? len : 1);
    if (!b) return 0;
    for (u32 i = 0; i < len; i++) {
        int h = hexv(s[2 * i]), l = hexv(s[2 * i + 1]);
        if (h < 0 || l < 0) { free(b); return 0; }
        b[i] = (u8)(h << 4 | l);
    }
    *out = b; *n = len;
    return 1;
}
static u64 get_num(const char **p, const char *e) {
    const char *s = *p;
    while (s < e && *s == ' ') s++;
    u64 v = 0;
    while (s < e && *s >= '0' && *s <= '9') v = v * 10 + (u64)(*s++ - '0');
    *p = s;
    return v;
}

static kitem_t *new_item(void) {
    if (nitems == capitems) {
        int nc = capitems ? capitems * 2 : 16;
        kitem_t *ni = realloc(items, (size_t)nc * sizeof *ni);
        if (!ni) return 0;
        items = ni; capitems = nc;
    }
    kitem_t *it = &items[nitems++];
    for (size_t i = 0; i < sizeof *it; i++) ((u8 *)it)[i] = 0;
    it->used = 1;
    return it;
}
static void free_item(kitem_t *it) {
    for (int i = 0; i < NFIELD; i++) free(it->f[i]);
    free(it->data);
    it->used = 0;
}

static void load(void) {
    if (loaded) return;
    loaded = 1;
    init_keys();
    char path[512];
    keychain_path(path, sizeof path, 0);
    int fd = open(path, MAC_O_RDONLY);
    if (fd < 0) return;
    char *buf = 0;
    size_t len = 0, cap = 0;
    for (;;) {
        if (len + 4096 > cap) { cap = (len + 4096) * 2; char *nb = realloc(buf, cap); if (!nb) break; buf = nb; }
        ssize_t k = read(fd, buf + len, cap - len);
        if (k <= 0) break;
        len += (size_t)k;
    }
    close(fd);
    if (!buf) return;
    if (len >= 15 && !memcmp(buf, "mOS-keychain 2\n", 15)) {
        u8 key[32];
        char kpath[512];
        u8 *plain = 0;
        u32 pn = 0;
        keyfile_path(kpath, sizeof kpath);
        int kr = kc_key_read(kpath, key);
        int r = kr == 0 ? kc_open(key, (const u8 *)buf, (u32)len, &plain, &pn) : -1;
        if (r != 0) {
            u8 old[32];
            char login[96];
            kc_login(login, sizeof login);
            kc_key_from(login, old);
            r = kc_open(old, (const u8 *)buf, (u32)len, &plain, &pn);
            memset(old, 0, sizeof old);
            if (r == 0 && plain) {
                if (kr != 0) kr = kc_key_create(kpath, key);
                if (kr == 0) {
                    u8 *sealed = 0;
                    u32 sn = 0;
                    if (kc_seal(key, plain, pn, &sealed, &sn) == 0 && sealed) {
                        if (kc_replace_file(path, sealed, sn) != 0) { /* original conservado */ }
                        memset(sealed, 0, sn);
                        free(sealed);
                    }
                }
            }
        }
        memset(key, 0, sizeof key);
        free(buf);
        if (r != 0 || !plain) { kc_blocked = 1; return; }
        buf = (char *)plain;
        len = pn;
    }
    const char *p = buf, *e = buf + len;
    if (len < 15 || memcmp(p, "mOS-keychain 1\n", 15)) { free(buf); return; }
    p += 15;
    while (p < e) {
        const char *eol = p;
        while (eol < e && *eol != '\n') eol++;
        if (eol - p > 5 && p[4] == ' ') {
            kitem_t *it = new_item();
            if (!it) break;
            memcpy(it->cls, p, 4);
            const char *q = p + 5;
            it->id = (u32)get_num(&q, eol);
            it->cdat = (double)get_num(&q, eol);
            it->mdat = (double)get_num(&q, eol);
            int ok = get_hex(&q, eol, &it->data, &it->dlen);
            for (int i = 0; ok && i < NFIELD; i++) {
                if (i >= NFIELD_V1) {                       /* linha de antes dos campos de chave/certificado */
                    const char *t = q;
                    while (t < eol && *t == ' ') t++;
                    if (t >= eol) break;
                }
                ok = get_hex(&q, eol, &it->f[i], &it->fl[i]);
            }
            if (!ok || !it->id) { free_item(it); nitems--; }
            else if (it->id >= next_id) next_id = it->id + 1;
        }
        p = eol + 1;
    }
    free(buf);
}

/* grava num arquivo temporário e troca por rename (o arquivo nunca fica pela metade) */
static OSStatus save(void) {
    if (kc_blocked) return errSecNotAvailable;
    char path[512], tmp[520];
    keychain_path(path, sizeof path, 1);
    cx_snprintf(tmp, sizeof tmp, "%s.tmp", path);
    size_t need = 16;
    for (int i = 0; i < nitems; i++) {
        if (!items[i].used) continue;
        need += 80 + 2 * (size_t)items[i].dlen;
        for (int j = 0; j < NFIELD; j++) need += 2 + 2 * (size_t)items[i].fl[j];
    }
    char *out = malloc(need), *o = out;
    if (!out) return errSecAllocate;
    memcpy(o, "mOS-keychain 1\n", 15); o += 15;
    for (int i = 0; i < nitems; i++) {
        kitem_t *it = &items[i];
        if (!it->used) continue;
        o += cx_snprintf(o, 80, "%.4s %u %llu %llu ", it->cls, it->id, (u64)it->cdat, (u64)it->mdat);
        put_hex(&o, it->data, it->dlen, it->data != 0);
        for (int j = 0; j < NFIELD; j++) { *o++ = ' '; put_hex(&o, it->f[j], it->fl[j], it->f[j] != 0); }
        *o++ = '\n';
    }
    size_t plain_n = (size_t)(o - out);
    u8 key[32];
    char kpath[512];
    u8 *sealed = 0;
    u32 sn = 0;
    keyfile_path(kpath, sizeof kpath);
    int sealed_ok = kc_key_ensure(kpath, key);
    if (sealed_ok == 0) sealed_ok = kc_seal(key, (const u8 *)out, (u32)plain_n, &sealed, &sn);
    else sealed_ok = -1;
    memset(key, 0, sizeof key);
    memset(out, 0, plain_n);
    free(out);
    if (sealed_ok != 0 || !sealed) return errSecAllocate;
    int fd = open(tmp, MAC_O_WRONLY | MAC_O_CREAT | MAC_O_TRUNC, 0600);
    if (fd < 0) { free(sealed); return errSecNotAvailable; }
    size_t total = sn, done = 0;
    while (done < total) {
        ssize_t k = write(fd, sealed + done, total - done);
        if (k <= 0) break;
        done += (size_t)k;
    }
    close(fd);
    memset(sealed, 0, sn);
    free(sealed);
    if (done != total) { unlink(tmp); return errSecNotAvailable; }
    if (rename(tmp, path) != 0) { unlink(tmp); return errSecNotAvailable; }
    return errSecSuccess;
}

/* ---- consulta: classe + atributos de um dicionário CF */
typedef struct {
    char cls[5];
    id_ f[NFIELD];          /* valores pedidos (NSString ou NSData), NULL = não filtra */
    u8 *ref; u32 refn;      /* kSecValueRef de chave/certificado: o item tem de ter estes bytes */
    int has_ref;
} query_t;
static int ref_bytes(id_ ref, u8 **out, u32 *n);
static int is_blob_class(const char *c);
u64 CFArrayGetTypeID(void);
/* bytes de um valor de atributo: CFString (UTF-8) ou CFData */
u64 CFNumberGetTypeID(void);
u64 CFBooleanGetTypeID(void);
extern void *kCFBooleanFalse;
static const u8 *val_bytes(id_ v, u32 *n) {
    if (!v) { *n = 0; return 0; }
    if (CFGetTypeID(v) == CFBooleanGetTypeID()) { *n = 1; return (const u8 *)(CFBooleanGetValue(v) ? "1" : "0"); }
    if (CFGetTypeID(v) == CFNumberGetTypeID()) v = MSG0(id_, v, "stringValue");   /* "42", "73", "1"... */
    if (CFGetTypeID(v) == CFDataGetTypeID()) { *n = (u32)CFDataGetLength(v); return CFDataGetBytePtr(v); }
    const char *s = utf8(v);
    *n = s ? (u32)strlen(s) : 0;
    return (const u8 *)s;
}
static int cls_of(id_ c, char out[5]) {
    const char *s = c ? utf8(c) : 0;
    if (!s || strlen(s) != 4) return 0;
    memcpy(out, s, 5);
    return 1;
}
static void parse_query(id_ q, query_t *x) {
    for (size_t i = 0; i < sizeof *x; i++) ((u8 *)x)[i] = 0;
    if (!q) return;
    cls_of(CFDictionaryGetValue(q, K_(kSecClass)), x->cls);
    for (int i = 0; i < NFIELD; i++) x->f[i] = CFDictionaryGetValue(q, (id_)*field_key[i]);
    id_ r = CFDictionaryGetValue(q, K_(kSecValueRef));
    /* os bytes ficam num buffer só, válido enquanto o lock do Keychain estiver com quem consultou */
    static u8 *qref;
    if (r && is_blob_class(x->cls)) {
        u8 *b = 0;
        u32 n = 0;
        if (ref_bytes(r, &b, &n) == 0) {
            if (qref) free(qref);
            qref = b;
            x->ref = b; x->refn = n; x->has_ref = 1;
        } else x->has_ref = -1;
    }
}
/* bytes guardados de uma referência: certificado = DER; chave = formato externo (PKCS#1 / X9.63) */
u64 SecKeyGetTypeID(void);
id_ SecKeyCopyExternalRepresentation(id_ key, id_ *err);
static int ref_bytes(id_ ref, u8 **out, u32 *n) {
    id_ d = 0;
    if (CFGetTypeID(ref) == CFDataGetTypeID()) d = CFRetain(ref);
    else if (CFGetTypeID(ref) == SecKeyGetTypeID()) d = SecKeyCopyExternalRepresentation(ref, 0);
    if (!d) return -1;
    *n = (u32)CFDataGetLength(d);
    *out = malloc(*n ? *n : 1);
    if (*out) memcpy(*out, CFDataGetBytePtr(d), *n);
    CFRelease(d);
    return *out ? 0 : -1;
}
static int is_password_class(const char *c) { return !strcmp(c, "genp") || !strcmp(c, "inet"); }
static int is_identity_class(const char *c) { return !strcmp(c, "idnt"); }
static int is_blob_class(const char *c) { return !strcmp(c, "keys") || !strcmp(c, "cert"); }
static int is_stored_class(const char *c) { return is_password_class(c) || is_identity_class(c) || is_blob_class(c); }
static int matches(kitem_t *it, query_t *x) {
    if (!it->used || strcmp(it->cls, x->cls)) return 0;
    if (x->has_ref < 0) return 0;
    if (x->has_ref && (it->dlen != x->refn || memcmp(it->data, x->ref, x->refn))) return 0;
    for (int i = 0; i < NFIELD; i++) {
        if (!x->f[i]) continue;
        u32 n;
        const u8 *b = val_bytes(x->f[i], &n);
        if (!it->f[i] || it->fl[i] != n || (n && memcmp(it->f[i], b, n))) return 0;
    }
    return 1;
}
static int same_identity(kitem_t *it, const char *cls, query_t *x) {
    if (!it->used || strcmp(it->cls, cls)) return 0;
    /* chave primária do macOS: genp = serviço + conta; inet = servidor + conta + domínio + protocolo + autenticação +
     * porta + caminho */
    static const int idf[] = {F_SVCE, F_SRVR, F_ACCT, F_SDMN, F_PTCL, F_ATYP, F_PORT, F_PATH};
    for (int k = 0; k < 8; k++) {
        int i = idf[k];
        u32 n;
        const u8 *b = val_bytes(x->f[i], &n);
        int have = x->f[i] != 0;
        if (have != (it->f[i] != 0)) return 0;
        if (have && (it->fl[i] != n || (n && memcmp(it->f[i], b, n)))) return 0;
    }
    return 1;
}
static void set_field(kitem_t *it, int i, const u8 *b, u32 n) {
    free(it->f[i]);
    it->f[i] = malloc(n ? n : 1);
    if (it->f[i] && n) memcpy(it->f[i], b, n);
    it->fl[i] = it->f[i] ? n : 0;
}
static void set_data(kitem_t *it, const u8 *b, u32 n) {
    free(it->data);
    it->data = malloc(n ? n : 1);
    if (it->data && n) memcpy(it->data, b, n);
    it->dlen = it->data ? n : 0;
}

/* referência a um item (SecKeychainItemRef): um NSString "mOS-keychain-item:<id>" — é um objeto CF de verdade
 * (CFRetain/CFRelease funcionam) e sobrevive a o item ser regravado. */
static id_ item_ref(kitem_t *it) {
    char b[48];
    int n = cx_snprintf(b, sizeof b, "mOS-keychain-item:%u", it->id);
    return str_n(b, (u64)n);
}
static kitem_t *item_from_ref(id_ ref) {
    const char *s = ref ? utf8(ref) : 0;
    if (!s || strlen(s) < 18 || memcmp(s, "mOS-keychain-item:", 18)) return 0;
    u32 id = 0;
    for (s += 18; *s >= '0' && *s <= '9'; s++) id = id * 10 + (u32)(*s - '0');
    for (int i = 0; i < nitems; i++) if (items[i].used && items[i].id == id) return &items[i];
    return 0;
}

/* kSecReturnRef de chaves e certificados: o SecKeyRef / SecCertificateRef de verdade */
id_ cx_seckey_import(const u8 *der, u32 n, int priv);
static int is_blob_class(const char *c);
int cx_cert_fields(const u8 *der, u32 n, const u8 **subj, u32 *sl, const u8 **issr, u32 *il, const u8 **ser, u32 *snl,
                   char *label, u32 lcap);
int cx_seckey_describe(const u8 *ext, u32 n, int *priv, int *type, u8 klbl[20]);
static id_ item_object(kitem_t *it) {
    if (!strcmp(it->cls, "cert")) return cx_data_new(it->data, it->dlen);
    if (!strcmp(it->cls, "keys")) {
        int priv = it->f[F_KCLS] && it->fl[F_KCLS] == 1 && it->f[F_KCLS][0] == '1';
        return cx_seckey_import(it->data, it->dlen, priv);
    }
    return item_ref(it);
}
id_ CFNumberCreate(void *alloc, long type, const void *p);
static u64 num_of(const u8 *b, u32 n) { u64 v = 0; for (u32 i = 0; i < n && b[i] >= '0' && b[i] <= '9'; i++) v = v * 10 + (u64)(b[i] - '0'); return v; }
static id_ item_attrs(kitem_t *it, int with_data, int with_ref) {
    id_ d = CFDictionaryCreateMutable(0, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    id_ c = str_n(it->cls, 4);
    CFDictionarySetValue(d, K_(kSecClass), c);
    CFRelease(c);
    for (int i = 0; i < NFIELD; i++) {
        if (!it->f[i]) continue;
        /* gena (genérico) é binário; porta é CFNumber; invi/nega são CFBoolean; os demais são texto */
        id_ v;
        if (field_binary(i)) v = cx_data_new(it->f[i], it->fl[i]);
        else if (field_number(i)) { int k = (int)num_of(it->f[i], it->fl[i]); v = CFNumberCreate(0, 9 /* kCFNumberIntType */, &k); }
        else if (field_bool(i)) v = CFRetain(it->fl[i] == 1 && it->f[i][0] == '1' ? kCFBooleanTrue : kCFBooleanFalse);
        else v = str_n((const char *)it->f[i], it->fl[i]);
        if (v) { CFDictionarySetValue(d, (id_)*field_key[i], v); CFRelease(v); }
    }
    id_ cd = CFDateCreate(0, it->cdat), md = CFDateCreate(0, it->mdat);
    if (cd) { CFDictionarySetValue(d, K_(kSecAttrCreationDate), cd); CFRelease(cd); }
    if (md) { CFDictionarySetValue(d, K_(kSecAttrModificationDate), md); CFRelease(md); }
    if (with_data) { id_ v = cx_data_new(it->data, it->dlen); CFDictionarySetValue(d, K_(kSecValueData), v); CFRelease(v); }
    if (with_ref) { id_ r = item_object(it); if (r) { CFDictionarySetValue(d, K_(kSecValueRef), r); CFRelease(r); } }
    return d;
}
static int flag(id_ q, const void *key) { id_ v = CFDictionaryGetValue(q, K_(key)); return v && CFBooleanGetValue(v); }

OSStatus SecItemCopyMatching(id_ query, id_ *result) {
    if (result) *result = 0;
    query_t x;
    lock(); load();
    parse_query(query, &x);
    if (!x.cls[0]) { unlock(); return errSecParam; }
    if (!is_stored_class(x.cls)) { unlock(); return errSecItemNotFound; }
    int rd = flag(query, kSecReturnData), ra = flag(query, kSecReturnAttributes), rr = flag(query, kSecReturnRef);
    int rp = flag(query, kSecReturnPersistentRef);
    id_ lim = CFDictionaryGetValue(query, K_(kSecMatchLimit));
    int all = lim && CFEqual(lim, K_(kSecMatchLimitAll));
    id_ arr = all ? CFArrayCreateMutable(0, 0, &kCFTypeArrayCallBacks) : 0, one = 0;
    int found = 0;
    for (int i = 0; i < nitems; i++) {
        kitem_t *it = &items[i];
        if (!matches(it, &x)) continue;
        found++;
        id_ r = 0;
        if (ra || (rd + rr + rp) > 1) r = item_attrs(it, rd, rr || rp);
        else if (rd) r = cx_data_new(it->data, it->dlen);
        else if (rr) r = item_object(it);
        else if (rp) r = item_ref(it);
        if (all) { if (r) { CFArrayAppendValue(arr, r); CFRelease(r); } }
        else { one = r; break; }
    }
    unlock();
    if (!found) { if (arr) CFRelease(arr); return errSecItemNotFound; }
    if (result) *result = all ? arr : one;
    else { if (arr) CFRelease(arr); if (one) CFRelease(one); }
    return errSecSuccess;
}

OSStatus SecItemAdd(id_ attrs, id_ *result) {
    if (result) *result = 0;
    query_t x;
    lock(); load();
    parse_query(attrs, &x);
    if (!x.cls[0]) { unlock(); return errSecParam; }
    if (!is_stored_class(x.cls)) { unlock(); return errSecUnimplemented; }
    u32 idn = 0;
    const u8 *idb = val_bytes(CFDictionaryGetValue(attrs, K_(kSecValueData)), &idn);
    /* chave ou certificado: os bytes vêm do kSecValueRef (ou de kSecValueData) e os atributos de busca
     * (classe/tipo/rótulo da chave; emissor/assunto/série do certificado) são preenchidos aqui, como o macOS faz */
    const u8 *auto_b[NFIELD] = {0};
    u32 auto_n[NFIELD] = {0};
    u8 kcls_s[2], ktyp_s[3], klbl[20];
    char clabel[128];
    if (is_blob_class(x.cls)) {
        if (x.has_ref == -1) { unlock(); return errSecParam; }
        if (x.has_ref) { idb = x.ref; idn = x.refn; }
        if (!idb || idn < 2) { unlock(); return errSecParam; }
        if (!strcmp(x.cls, "cert")) {
            if (cx_cert_fields(idb, idn, &auto_b[F_SUBJ], &auto_n[F_SUBJ], &auto_b[F_ISSR], &auto_n[F_ISSR],
                               &auto_b[F_SLNR], &auto_n[F_SLNR], clabel, sizeof clabel)) { unlock(); return errSecParam; }
            if (clabel[0]) { auto_b[F_LABL] = (const u8 *)clabel; auto_n[F_LABL] = (u32)strlen(clabel); }
        } else {
            int priv, type;
            if (cx_seckey_describe(idb, idn, &priv, &type, klbl)) { unlock(); return errSecParam; }
            kcls_s[0] = priv ? '1' : '0';
            auto_b[F_KCLS] = kcls_s; auto_n[F_KCLS] = 1;
            ktyp_s[0] = type == 1 ? '4' : '7'; ktyp_s[1] = type == 1 ? '2' : '3';
            auto_b[F_KTYP] = ktyp_s; auto_n[F_KTYP] = 2;
            auto_b[F_KLBL] = klbl; auto_n[F_KLBL] = 20;
        }
        for (int i = 0; i < nitems; i++) {
            kitem_t *it = &items[i];
            if (it->used && !strcmp(it->cls, x.cls) && it->dlen == idn && !memcmp(it->data, idb, idn)) { unlock(); return errSecDuplicateItem; }
        }
    } else if (is_identity_class(x.cls)) {
        if (!idb || idn < 2 || idb[0] != 0x30) { unlock(); return errSecParam; }
        for (int i = 0; i < nitems; i++) {
            kitem_t *it = &items[i];
            if (it->used && is_identity_class(it->cls) && it->dlen == idn && it->data && !memcmp(it->data, idb, idn)) {
                unlock();
                return errSecDuplicateItem;
            }
        }
    } else {
        for (int i = 0; i < nitems; i++) if (same_identity(&items[i], x.cls, &x)) { unlock(); return errSecDuplicateItem; }
    }
    kitem_t *it = new_item();
    if (!it) { unlock(); return errSecAllocate; }
    memcpy(it->cls, x.cls, 5);
    it->id = next_id++;
    it->cdat = it->mdat = CFAbsoluteTimeGetCurrent();
    for (int i = 0; i < NFIELD; i++) {
        if (x.f[i]) { u32 n; const u8 *b = val_bytes(x.f[i], &n); set_field(it, i, b, n); }
        else if (auto_b[i]) set_field(it, i, auto_b[i], auto_n[i]);
    }
    if (is_blob_class(x.cls)) set_data(it, idb, idn);
    else {
        u32 n = 0;
        const u8 *b = val_bytes(CFDictionaryGetValue(attrs, K_(kSecValueData)), &n);
        set_data(it, b, n);
    }
    OSStatus st = save();
    if (st == errSecSuccess && result) {
        int rd = flag(attrs, kSecReturnData), ra = flag(attrs, kSecReturnAttributes), rr = flag(attrs, kSecReturnRef);
        if (ra) *result = item_attrs(it, rd, rr);
        else if (rd) *result = cx_data_new(it->data, it->dlen);
        else if (rr) *result = item_object(it);
    }
    if (st != errSecSuccess) { free_item(it); nitems--; }
    unlock();
    return st;
}

OSStatus SecItemUpdate(id_ query, id_ changes) {
    query_t x, c;
    lock(); load();
    parse_query(query, &x);
    if (!x.cls[0]) { unlock(); return errSecParam; }
    if (!is_stored_class(x.cls)) { unlock(); return errSecItemNotFound; }
    parse_query(changes, &c);
    id_ nd = CFDictionaryGetValue(changes, K_(kSecValueData));
    int n = 0;
    for (int i = 0; i < nitems; i++) {
        kitem_t *it = &items[i];
        if (!matches(it, &x)) continue;
        for (int j = 0; j < NFIELD; j++) if (c.f[j]) { u32 l; const u8 *b = val_bytes(c.f[j], &l); set_field(it, j, b, l); }
        if (nd) { u32 l; const u8 *b = val_bytes(nd, &l); set_data(it, b, l); }
        it->mdat = CFAbsoluteTimeGetCurrent();
        n++;
    }
    OSStatus st = n ? save() : errSecItemNotFound;
    unlock();
    return st;
}

OSStatus SecItemDelete(id_ query) {
    query_t x;
    lock(); load();
    parse_query(query, &x);
    if (!x.cls[0]) { unlock(); return errSecParam; }
    if (!is_stored_class(x.cls)) { unlock(); return errSecItemNotFound; }
    int n = 0;
    for (int i = 0; i < nitems; i++) if (matches(&items[i], &x)) { free_item(&items[i]); n++; }
    OSStatus st = n ? save() : errSecItemNotFound;
    unlock();
    return st;
}

/* ---- API antiga (SecKeychain*): o Chromium (KeychainPassword / OSCrypt) e o crate keyring ainda usam */
static void q_from_c(query_t *x, const char *cls, const char *svc, u32 sl, const char *acc, u32 al, int svcfield) {
    for (size_t i = 0; i < sizeof *x; i++) ((u8 *)x)[i] = 0;
    memcpy(x->cls, cls, 5);
    if (svc) x->f[svcfield] = str_n(svc, sl);
    if (acc) x->f[F_ACCT] = str_n(acc, al);
}
static void q_free(query_t *x) { for (int i = 0; i < NFIELD; i++) if (x->f[i]) CFRelease(x->f[i]); }

/* a busca e a gravação da API antiga, para as duas classes de senha: genp (serviço) e inet (servidor) */
static OSStatus find_password(const char *cls, int keyf, const char *svc, u32 sl, const char *acc, u32 al,
                              u32 *pl, void **pw, id_ *item) {
    if (pl) *pl = 0;
    if (pw) *pw = 0;
    if (item) *item = 0;
    query_t x;
    q_from_c(&x, cls, svc, sl, acc, al, keyf);
    lock(); load();
    OSStatus st = errSecItemNotFound;
    for (int i = 0; i < nitems; i++) {
        kitem_t *it = &items[i];
        if (!matches(it, &x)) continue;
        if (pw) {
            *pw = malloc(it->dlen ? it->dlen : 1);           /* liberado por SecKeychainItemFreeContent */
            if (!*pw) { st = errSecAllocate; break; }
            memcpy(*pw, it->data, it->dlen);
        }
        if (pl) *pl = it->dlen;
        if (item) *item = item_ref(it);
        st = errSecSuccess;
        break;
    }
    unlock();
    q_free(&x);
    return st;
}
static OSStatus add_password(const char *cls, int keyf, const char *svc, u32 sl, const char *acc, u32 al,
                             u32 pl, const void *pw, id_ *item) {
    if (item) *item = 0;
    query_t x;
    q_from_c(&x, cls, svc, sl, acc, al, keyf);
    lock(); load();
    OSStatus st = errSecSuccess;
    for (int i = 0; i < nitems; i++) if (same_identity(&items[i], cls, &x)) { st = errSecDuplicateItem; break; }
    kitem_t *it = 0;
    if (st == errSecSuccess && !(it = new_item())) st = errSecAllocate;
    if (st == errSecSuccess) {
        memcpy(it->cls, cls, 5);
        it->id = next_id++;
        it->cdat = it->mdat = CFAbsoluteTimeGetCurrent();
        if (svc) { set_field(it, keyf, (const u8 *)svc, sl); set_field(it, F_LABL, (const u8 *)svc, sl); }
        if (acc) set_field(it, F_ACCT, (const u8 *)acc, al);
        set_data(it, pw, pw ? pl : 0);
        st = save();
        if (st == errSecSuccess) { if (item) *item = item_ref(it); }
        else { free_item(it); nitems--; }
    }
    unlock();
    q_free(&x);
    return st;
}

OSStatus SecKeychainFindGenericPassword(void *kc, u32 sl, const char *svc, u32 al, const char *acc, u32 *pl, void **pw, id_ *item) {
    (void)kc;
    return find_password("genp", F_SVCE, svc, sl, acc, al, pl, pw, item);
}

OSStatus SecKeychainAddGenericPassword(void *kc, u32 sl, const char *svc, u32 al, const char *acc, u32 pl, const void *pw, id_ *item) {
    (void)kc;
    return add_password("genp", F_SVCE, svc, sl, acc, al, pl, pw, item);
}

/* senha de internet: servidor + conta + domínio, caminho, porta, protocolo e tipo de autenticação. Na busca, o que vem
 * vazio (NULL/0) não filtra, como no macOS; na gravação, vira atributo do item (o /usr/bin/security os mostra). */
#define FOURCC(a, b, c, d) (((u32)(a) << 24) | ((u32)(b) << 16) | ((u32)(c) << 8) | (u32)(d))
static void fourcc_str(u32 v, char out[5]) { out[0] = (char)(v >> 24); out[1] = (char)(v >> 16); out[2] = (char)(v >> 8); out[3] = (char)v; out[4] = 0; }
static void inet_extra(query_t *x, u32 dl, const char *dom, u32 pathl, const char *path, unsigned short port, u32 proto, u32 auth) {
    char b[8];
    if (dom && dl) x->f[F_SDMN] = str_n(dom, dl);
    if (path && pathl) x->f[F_PATH] = str_n(path, pathl);
    if (port) { int n = cx_snprintf(b, sizeof b, "%u", (unsigned)port); x->f[F_PORT] = str_n(b, (u64)n); }
    if (proto) { fourcc_str(proto, b); x->f[F_PTCL] = str_n(b, 4); }
    if (auth) { fourcc_str(auth, b); x->f[F_ATYP] = str_n(b, 4); }
}
static OSStatus find_q(query_t *x, u32 *pl, void **pw, id_ *item) {
    if (pl) *pl = 0;
    if (pw) *pw = 0;
    if (item) *item = 0;
    lock(); load();
    OSStatus st = errSecItemNotFound;
    for (int i = 0; i < nitems; i++) {
        kitem_t *it = &items[i];
        if (!matches(it, x)) continue;
        if (pw) {
            *pw = malloc(it->dlen ? it->dlen : 1);
            if (!*pw) { st = errSecAllocate; break; }
            memcpy(*pw, it->data, it->dlen);
        }
        if (pl) *pl = it->dlen;
        if (item) *item = item_ref(it);
        st = errSecSuccess;
        break;
    }
    unlock();
    return st;
}
OSStatus SecKeychainFindInternetPassword(void *kc, u32 srvl, const char *srv, u32 dl, const char *dom, u32 al, const char *acc,
                                         u32 pathl, const char *path, unsigned short port, u32 proto, u32 auth,
                                         u32 *pl, void **pw, id_ *item) {
    (void)kc;
    query_t x;
    q_from_c(&x, "inet", srv, srvl, acc, al, F_SRVR);
    inet_extra(&x, dl, dom, pathl, path, port, proto, auth);
    OSStatus st = find_q(&x, pl, pw, item);
    q_free(&x);
    return st;
}
OSStatus SecKeychainAddInternetPassword(void *kc, u32 srvl, const char *srv, u32 dl, const char *dom, u32 al, const char *acc,
                                        u32 pathl, const char *path, unsigned short port, u32 proto, u32 auth,
                                        u32 pl, const void *pw, id_ *item) {
    (void)kc;
    if (item) *item = 0;
    query_t x;
    q_from_c(&x, "inet", srv, srvl, acc, al, F_SRVR);
    inet_extra(&x, dl, dom, pathl, path, port, proto, auth);
    lock(); load();
    OSStatus st = errSecSuccess;
    for (int i = 0; i < nitems; i++) if (same_identity(&items[i], "inet", &x)) { st = errSecDuplicateItem; break; }
    kitem_t *it = 0;
    if (st == errSecSuccess && !(it = new_item())) st = errSecAllocate;
    if (st == errSecSuccess) {
        memcpy(it->cls, "inet", 5);
        it->id = next_id++;
        it->cdat = it->mdat = CFAbsoluteTimeGetCurrent();
        for (int i = 0; i < NFIELD; i++) if (x.f[i]) { u32 n; const u8 *b = val_bytes(x.f[i], &n); set_field(it, i, b, n); }
        if (srv) set_field(it, F_LABL, (const u8 *)srv, srvl);
        set_data(it, pw, pw ? pl : 0);
        st = save();
        if (st == errSecSuccess) { if (item) *item = item_ref(it); }
        else { free_item(it); nitems--; }
    }
    unlock();
    q_free(&x);
    return st;
}

/* SecKeychainItemCopyContent: classe, atributos pedidos (tags de SecKeychainAttributeList) e o segredo.
 * Atributo que o item não tem volta com length 0 e data NULL. Datas no formato do macOS: "AAAAMMDDhhmmssZ\0". */
typedef struct { u32 tag; u32 length; void *data; } kcattr_t;
typedef struct { u32 count; kcattr_t *attr; } kcattrlist_t;
static int tag_field(u32 tag) {
    switch (tag) {
    case FOURCC('s', 'v', 'c', 'e'): return F_SVCE;
    case FOURCC('a', 'c', 'c', 't'): return F_ACCT;
    case FOURCC('l', 'a', 'b', 'l'): case 7: return F_LABL;
    case FOURCC('d', 'e', 's', 'c'): return F_DESC;
    case FOURCC('g', 'e', 'n', 'a'): return F_GENA;
    case FOURCC('s', 'r', 'v', 'r'): return F_SRVR;
    case FOURCC('s', 'd', 'm', 'n'): return F_SDMN;
    case FOURCC('p', 't', 'c', 'l'): return F_PTCL;
    case FOURCC('a', 't', 'y', 'p'): return F_ATYP;
    case FOURCC('p', 'o', 'r', 't'): return F_PORT;
    case FOURCC('p', 'a', 't', 'h'): return F_PATH;
    case FOURCC('i', 'c', 'm', 't'): return F_ICMT;
    case FOURCC('i', 'n', 'v', 'i'): return F_INVI;
    case FOURCC('n', 'e', 'g', 'a'): return F_NEGA;
    }
    return -1;
}
/* atributos que a API antiga (SecKeychainAttribute) passa como UInt32: porta (número), protocolo e tipo de autenticação
 * (FourCharCode), invi/nega (0/1). No item eles são texto ("443", "htps", "1"). */
static int legacy_u32(int f, const u8 *b, u32 n, u32 *out) {
    if (f == F_PORT) { *out = (u32)num_of(b, n); return 1; }
    if (f == F_INVI || f == F_NEGA) { *out = n == 1 && b[0] == '1'; return 1; }
    if ((f == F_PTCL || f == F_ATYP) && n == 4) { *out = FOURCC(b[0], b[1], b[2], b[3]); return 1; }
    return 0;
}
/* o contrário, para gravar um SecKeychainAttribute no item: devolve o tamanho do texto em buf */
static u32 legacy_text(int f, const void *data, u32 len, char buf[16]) {
    if (f != F_PORT && f != F_INVI && f != F_NEGA && f != F_PTCL && f != F_ATYP) return 0xffffffffu;
    u32 v = 0;
    if (len == 4) memcpy(&v, data, 4);
    else if (len == 2) { unsigned short s; memcpy(&s, data, 2); v = s; }
    else if (len == 1) v = *(const u8 *)data;
    else return 0xffffffffu;
    if (f == F_PORT) return (u32)cx_snprintf(buf, 16, "%u", v);
    if (f == F_INVI || f == F_NEGA) { buf[0] = v ? '1' : '0'; return 1; }
    fourcc_str(v, buf);
    return 4;
}
static void timedate(double at, char out[16]) {
    long long s = (long long)at + 978307200LL;              /* 2001-01-01 -> 1970-01-01 */
    long long d = s / 86400, r = s % 86400;
    if (r < 0) { r += 86400; d--; }
    /* dias -> data civil (algoritmo de Howard Hinnant) */
    d += 719468;
    long long era = (d >= 0 ? d : d - 146096) / 146097;
    long long doe = d - era * 146097;
    long long yoe = (doe - doe / 1460 + doe / 36524 - doe / 146096) / 365;
    long long y = yoe + era * 400, doy = doe - (365 * yoe + yoe / 4 - yoe / 100), mp = (5 * doy + 2) / 153;
    long long dd = doy - (153 * mp + 2) / 5 + 1, mm = mp < 10 ? mp + 3 : mp - 9;
    if (mm <= 2) y++;
    cx_snprintf(out, 16, "%04d%02d%02d%02d%02d%02dZ", (int)y, (int)mm, (int)dd, (int)(r / 3600), (int)(r / 60 % 60), (int)(r % 60));
}
/* classe do item no formato SecItemClass da API antiga */
#define kSecCertificateItemClass 0x80001000u
#define kSecPublicKeyItemClass 0x0000000Fu
#define kSecPrivateKeyItemClass 0x00000010u
#define kSecSymmetricKeyItemClass 0x00000011u
static u32 item_class(kitem_t *it) {
    if (!strcmp(it->cls, "cert")) return kSecCertificateItemClass;
    if (!strcmp(it->cls, "keys")) return it->f[F_KCLS] && it->fl[F_KCLS] == 1 && it->f[F_KCLS][0] == '1' ? kSecPrivateKeyItemClass : kSecPublicKeyItemClass;
    return FOURCC(it->cls[0], it->cls[1], it->cls[2], it->cls[3]);
}
/* um SecKeychainAttribute do item (memória nova em a->data; atributo ausente = length 0, data NULL) */
static OSStatus fill_attr(kitem_t *it, kcattr_t *a) {
    a->length = 0; a->data = 0;
    const u8 *b = 0;
    u32 n = 0, w;
    char td[16];
    int f = tag_field(a->tag);
    if (f >= 0 && it->f[f] && legacy_u32(f, it->f[f], it->fl[f], &w)) { b = (const u8 *)&w; n = 4; }
    else if (f >= 0 && it->f[f]) { b = it->f[f]; n = it->fl[f]; }
    else if (a->tag == FOURCC('c', 'd', 'a', 't') || a->tag == FOURCC('m', 'd', 'a', 't')) {
        timedate(a->tag == FOURCC('c', 'd', 'a', 't') ? it->cdat : it->mdat, td);
        b = (const u8 *)td;
        n = 16;                                         /* o \0 faz parte do valor, como no macOS */
    }
    if (!b) return errSecSuccess;
    a->data = malloc(n ? n : 1);
    if (!a->data) return errSecAllocate;
    memcpy(a->data, b, n);
    a->length = n;
    return errSecSuccess;
}
static OSStatus copy_secret(kitem_t *it, u32 *len, void **data) {
    if (!data) return errSecSuccess;
    *data = malloc(it->dlen ? it->dlen : 1);
    if (!*data) return errSecAllocate;
    memcpy(*data, it->data, it->dlen);
    if (len) *len = it->dlen;
    return errSecSuccess;
}
OSStatus SecKeychainItemCopyContent(id_ item, u32 *cls, void *attrs, u32 *len, void **data) {
    kcattrlist_t *al = attrs;
    if (len) *len = 0;
    if (data) *data = 0;
    if (al) for (u32 i = 0; i < al->count; i++) { al->attr[i].length = 0; al->attr[i].data = 0; }
    lock(); load();
    kitem_t *it = item_from_ref(item);
    OSStatus st = it ? errSecSuccess : errSecItemNotFound;
    if (it && cls) *cls = item_class(it);
    for (u32 i = 0; it && al && i < al->count && st == errSecSuccess; i++) st = fill_attr(it, &al->attr[i]);
    if (it && st == errSecSuccess) st = copy_secret(it, len, data);
    unlock();
    return st;
}

/* SecKeychainItemCopyAttributesAndData: como CopyContent, mas a lista é alocada aqui a partir de uma
 * SecKeychainAttributeInfo (tags pedidas) e liberada por SecKeychainItemFreeAttributesAndData */
typedef struct { u32 count; u32 *tag; u32 *format; } kcattrinfo_t;
OSStatus SecKeychainItemCopyAttributesAndData(id_ item, const void *info, u32 *cls, void **attrs, u32 *len, void **data) {
    const kcattrinfo_t *in = info;
    if (attrs) *attrs = 0;
    if (len) *len = 0;
    if (data) *data = 0;
    if (!item || (attrs && !in)) return errSecParam;
    lock(); load();
    kitem_t *it = item_from_ref(item);
    OSStatus st = it ? errSecSuccess : errSecItemNotFound;
    kcattrlist_t *al = 0;
    if (it && cls) *cls = item_class(it);
    if (it && attrs) {
        u32 n = in->count;
        al = malloc(sizeof *al + (size_t)n * sizeof(kcattr_t));
        if (!al) st = errSecAllocate;
        else {
            al->count = n;
            al->attr = (kcattr_t *)(al + 1);
            for (u32 i = 0; i < n; i++) { al->attr[i].tag = in->tag[i]; al->attr[i].length = 0; al->attr[i].data = 0; }
            for (u32 i = 0; i < n && st == errSecSuccess; i++) st = fill_attr(it, &al->attr[i]);
        }
    }
    if (it && st == errSecSuccess) st = copy_secret(it, len, data);
    unlock();
    if (st != errSecSuccess) {
        if (al) { for (u32 i = 0; i < al->count; i++) free(al->attr[i].data); free(al); }
        if (data && *data) { free(*data); *data = 0; }
        return st;
    }
    if (attrs) *attrs = al;
    return errSecSuccess;
}
OSStatus SecKeychainItemFreeAttributesAndData(void *attrs, void *data) {
    kcattrlist_t *al = attrs;
    if (al) { for (u32 i = 0; i < al->count; i++) free(al->attr[i].data); free(al); }
    free(data);
    return errSecSuccess;
}

/* caminho do arquivo do Keychain (há um só; kc é ignorado) */
OSStatus SecKeychainGetPath(void *kc, u32 *io_len, char *path) {
    (void)kc;
    if (!io_len || !path) return errSecParam;
    char b[512];
    keychain_path(b, sizeof b, 0);
    u32 n = (u32)strlen(b);
    if (n + 1 > *io_len) { *io_len = n + 1; return errSecParam; }
    memcpy(path, b, n + 1);
    *io_len = n;
    return errSecSuccess;
}

/* aplica uma SecKeychainAttributeList ao item; tag desconhecida = errSecNoSuchAttr, como no macOS */
#define errSecNoSuchAttr (-25303)
static OSStatus apply_attrs(kitem_t *it, const kcattrlist_t *al) {
    for (u32 i = 0; al && i < al->count; i++) if (tag_field(al->attr[i].tag) < 0) return errSecNoSuchAttr;   /* nada muda */
    for (u32 i = 0; al && i < al->count; i++) {
        const kcattr_t *a = &al->attr[i];
        int f = tag_field(a->tag);
        if (f < 0) return errSecNoSuchAttr;
        if (!a->data) { free(it->f[f]); it->f[f] = 0; it->fl[f] = 0; continue; }
        char buf[16];
        u32 n = legacy_text(f, a->data, a->length, buf);
        if (n != 0xffffffffu) set_field(it, f, (const u8 *)buf, n);
        else set_field(it, f, a->data, a->length);
    }
    return errSecSuccess;
}
OSStatus SecKeychainItemModifyAttributesAndData(id_ item, const void *attrs, u32 len, const void *data) {
    lock(); load();
    kitem_t *it = item_from_ref(item);
    OSStatus st = errSecItemNotFound;
    if (it && (st = apply_attrs(it, attrs)) == errSecSuccess) {
        if (data) set_data(it, data, len);
        it->mdat = CFAbsoluteTimeGetCurrent();
        st = save();
    }
    unlock();
    return st;
}

OSStatus SecKeychainItemModifyContent(id_ item, const void *attrs, u32 len, const void *data) {
    return SecKeychainItemModifyAttributesAndData(item, attrs, len, data);
}
OSStatus SecKeychainItemDelete(id_ item) {
    lock(); load();
    kitem_t *it = item_from_ref(item);
    OSStatus st = errSecItemNotFound;
    if (it) { free_item(it); st = save(); }
    unlock();
    return st;
}

/* attrs: a lista que SecKeychainItemCopyContent preencheu (cada data é liberado) */
OSStatus SecKeychainItemFreeContent(void *attrs, void *data) {
    kcattrlist_t *al = attrs;
    if (al) for (u32 i = 0; i < al->count; i++) { free(al->attr[i].data); al->attr[i].data = 0; al->attr[i].length = 0; }
    free(data);
    return errSecSuccess;
}
u64 SecKeychainItemGetTypeID(void) { return CFStringGetTypeID(); }   /* a referência é um CFString (item_ref) */
/* domínio padrão: há um Keychain só, e as funções acima aceitam kc = NULL; o objeto é só um marcador */
OSStatus SecKeychainCopyDomainDefault(int domain, id_ *kc) {
    (void)domain;
    if (kc) *kc = str_n("mOS-keychain", 12);
    return errSecSuccess;
}
/* lista de busca: o mOS tem um Keychain por usuário, então a lista (de qualquer domínio) é ele só */
id_ CFArrayCreate(void *alloc, const id_ *vals, long n, const void *cb);
OSStatus SecKeychainCopySearchList(id_ *list) {
    if (!list) return errSecParam;
    id_ kc = str_n("mOS-keychain", 12);
    *list = CFArrayCreate(0, &kc, 1, &kCFTypeArrayCallBacks);
    CFRelease(kc);
    return *list ? errSecSuccess : errSecAllocate;
}
OSStatus SecKeychainCopyDomainSearchList(int domain, id_ *list) { (void)domain; return SecKeychainCopySearchList(list); }
/* o Keychain do mOS é cifrado com a chave do arquivo mos-keychain.key (não com a senha de login), então não há estado
 * "trancado": SecKeychainLock dá certo e as leituras seguintes continuam sem pedir senha */
OSStatus SecKeychainLock(void *kc) { (void)kc; return errSecSuccess; }

/* ---- SecKeychainSearch e SecIdentitySearch (API antiga, deprecada no 10.7 e ainda usada).
 * O objeto de busca é um CFMutableData: cabeçalho ks_t e depois os atributos pedidos já no formato do item
 * (u32 campo, u32 tamanho, bytes). CopyNext devolve o próximo item com id maior que o último devolvido (os ids
 * crescem na ordem do arquivo), então a busca continua certa se itens forem apagados no meio. */
typedef struct { char magic[8]; char cls[5]; char kcls; u8 ident; u8 pad; u32 last; u32 nattr; } ks_t;
static const char KS_MAGIC[8] = "mOSkcsr";
u8 *CFDataGetMutableBytePtr(id_ d);
static ks_t *ks_of(id_ s) {
    if (!s || CFGetTypeID(s) != CFDataGetTypeID() || CFDataGetLength(s) < (long)sizeof(ks_t)) return 0;
    ks_t *k = (ks_t *)CFDataGetMutableBytePtr(s);
    return memcmp(k->magic, KS_MAGIC, 8) ? 0 : k;
}
static int ks_class(u32 c, char cls[5], char *kcls) {
    *kcls = 0;
    switch (c) {
    case 0: cls[0] = 0; return 1;                                        /* qualquer classe de senha */
    case kSecCertificateItemClass: memcpy(cls, "cert", 5); return 1;
    case kSecPublicKeyItemClass: memcpy(cls, "keys", 5); *kcls = '0'; return 1;
    case kSecPrivateKeyItemClass: memcpy(cls, "keys", 5); *kcls = '1'; return 1;
    case kSecSymmetricKeyItemClass: memcpy(cls, "keys", 5); *kcls = 's'; return 1;   /* o mOS não guarda chaves simétricas */
    }
    fourcc_str(c, cls);
    return is_password_class(cls) || is_identity_class(cls);
}
static int ks_match(kitem_t *it, ks_t *k) {
    if (!it->used || it->id <= k->last) return 0;
    if (k->ident) { if (!is_identity_class(it->cls)) return 0; }
    else if (k->cls[0]) { if (strcmp(it->cls, k->cls)) return 0; }
    else if (!is_password_class(it->cls)) return 0;
    if (k->kcls && !(it->f[F_KCLS] && it->fl[F_KCLS] == 1 && it->f[F_KCLS][0] == k->kcls)) return 0;
    const u8 *p = (const u8 *)(k + 1);
    for (u32 i = 0; i < k->nattr; i++) {
        u32 f, n;
        memcpy(&f, p, 4); memcpy(&n, p + 4, 4);
        p += 8;
        if (!it->f[f] || it->fl[f] != n || (n && memcmp(it->f[f], p, n))) return 0;
        p += n;
    }
    return 1;
}
static id_ ks_new(void) {
    id_ s = CFDataCreateMutable(0, 0);
    if (!s) return 0;
    ks_t k;
    memset(&k, 0, sizeof k);
    memcpy(k.magic, KS_MAGIC, 8);
    CFDataAppendBytes(s, (const u8 *)&k, sizeof k);
    return s;
}
OSStatus SecKeychainSearchCreateFromAttributes(id_ kcs, u32 itemClass, const void *attrs, id_ *search) {
    (void)kcs;
    const kcattrlist_t *al = attrs;
    if (!search) return errSecParam;
    *search = 0;
    char cls[5], kcls;
    if (!ks_class(itemClass, cls, &kcls)) return errSecParam;
    for (u32 i = 0; al && i < al->count; i++) if (tag_field(al->attr[i].tag) < 0) return errSecNoSuchAttr;
    id_ s = ks_new();
    if (!s) return errSecAllocate;
    u32 n = 0;
    for (u32 i = 0; al && i < al->count; i++) {
        const kcattr_t *a = &al->attr[i];
        if (!a->data) continue;
        u32 f = (u32)tag_field(a->tag), len;
        char buf[16];
        const u8 *b = (const u8 *)a->data;
        len = legacy_text((int)f, a->data, a->length, buf);
        if (len != 0xffffffffu) b = (const u8 *)buf;
        else len = a->length;
        CFDataAppendBytes(s, (const u8 *)&f, 4);
        CFDataAppendBytes(s, (const u8 *)&len, 4);
        if (len) CFDataAppendBytes(s, b, len);
        n++;
    }
    ks_t *k = ks_of(s);
    memcpy(k->cls, cls, 5);
    k->kcls = kcls;
    k->nattr = n;
    *search = s;
    return errSecSuccess;
}
static OSStatus ks_next(id_ search, int ident, id_ *out) {
    if (!out) return errSecParam;
    *out = 0;
    ks_t *k = ks_of(search);
    if (!k || k->ident != ident) return errSecParam;
    lock(); load();
    kitem_t *found = 0;
    for (int i = 0; i < nitems && !found; i++) if (ks_match(&items[i], k)) found = &items[i];
    id_ r = 0;
    if (found) { k->last = found->id; r = ident ? item_ref(found) : item_object(found); }
    unlock();
    if (!found) return errSecItemNotFound;
    if (!r) return errSecAllocate;
    *out = r;
    return errSecSuccess;
}
OSStatus SecKeychainSearchCopyNext(id_ search, id_ *item) { return ks_next(search, 0, item); }
u64 SecKeychainSearchGetTypeID(void) { return CFDataGetTypeID(); }
/* identidades: itens kSecClassIdentity (certificado + chave privada). keyUsage não filtra: a chave de uma identidade do
 * mOS serve para todos os usos (assinar, decifrar, derivar), como uma importada de PKCS#12 sem restrição. */
OSStatus SecIdentitySearchCreate(id_ kcs, u32 keyUsage, id_ *search) {
    (void)kcs; (void)keyUsage;
    if (!search) return errSecParam;
    *search = ks_new();
    if (!*search) return errSecAllocate;
    ks_of(*search)->ident = 1;
    return errSecSuccess;
}
OSStatus SecIdentitySearchCopyNext(id_ search, id_ *ident) { return ks_next(search, 1, ident); }
u64 SecIdentitySearchGetTypeID(void) { return CFDataGetTypeID(); }
/* a ACL do item: o mOS não tem ACL por aplicativo (todo app do usuário lê o Keychain dele); o SecAccess devolvido é
 * um objeto CF que as outras funções de SecAccess aceitam */
OSStatus SecKeychainItemCopyAccess(id_ item, id_ *access) {
    if (!access) return errSecParam;
    *access = 0;
    lock(); load();
    kitem_t *it = item_from_ref(item);
    unlock();
    if (!it) return errSecItemNotFound;
    *access = str_n("mOS-access", 10);
    return errSecSuccess;
}
/* trocar a ACL: aceita se o item existe; como não há ACL por aplicativo, o acesso de todos os apps do usuário continua */
OSStatus SecKeychainItemSetAccess(id_ item, id_ access) {
    if (!access) return errSecParam;
    lock(); load();
    kitem_t *it = item_from_ref(item);
    unlock();
    return it ? errSecSuccess : errSecItemNotFound;
}
/* referência persistente: o CFData com os bytes da referência do item ("mOS-keychain-item:<id>"), a mesma que
 * SecItemCopyMatching devolve com kSecReturnPersistentRef; o id do item não muda quando ele é regravado */
OSStatus SecKeychainItemCreatePersistentReference(id_ item, id_ *pref) {
    if (!pref) return errSecParam;
    *pref = 0;
    lock(); load();
    kitem_t *it = item_from_ref(item);
    id_ r = it ? item_ref(it) : 0;
    unlock();
    if (!r) return errSecItemNotFound;
    const char *s = utf8(r);
    *pref = s ? cx_data_new((const u8 *)s, strlen(s)) : 0;
    CFRelease(r);
    return *pref ? errSecSuccess : errSecAllocate;
}
OSStatus SecKeychainItemCopyFromPersistentReference(id_ pref, id_ *item) {
    if (!pref || !item) return errSecParam;
    *item = 0;
    u32 n = 0;
    const u8 *b = val_bytes(pref, &n);                      /* CFData (ou o CFString de kSecReturnPersistentRef) */
    if (!b || !n || n > 64) return errSecParam;
    id_ ref = str_n((const char *)b, n);
    lock(); load();
    kitem_t *it = item_from_ref(ref);
    unlock();
    if (!it) { CFRelease(ref); return errSecItemNotFound; }
    *item = ref;
    return errSecSuccess;
}
/* o Keychain do mOS não é um banco CSSM_DL: não há CSSM_DL_DB_HANDLE nem CSSM_DB_UNIQUE_RECORD para entregar */
typedef struct { long DLHandle, DBHandle; } dldb_handle_t;    /* CSSM_DL_DB_HANDLE */
OSStatus SecKeychainGetDLDBHandle(void *kc, dldb_handle_t *h) { (void)kc; if (!h) return errSecParam; h->DLHandle = h->DBHandle = 0; return errSecUnimplemented; }
OSStatus SecKeychainItemGetDLDBHandle(id_ item, dldb_handle_t *h) { (void)item; if (!h) return errSecParam; h->DLHandle = h->DBHandle = 0; return errSecUnimplemented; }
OSStatus SecKeychainItemGetUniqueRecordID(id_ item, const void **rec) {
    if (!rec) return errSecParam;
    *rec = 0;
    lock(); load();
    kitem_t *it = item_from_ref(item);
    unlock();
    return it ? errSecUnimplemented : errSecItemNotFound;
}
u64 SecACLGetTypeID(void) { return 0x5EC0B; }
u64 SecTrustedApplicationGetTypeID(void) { return 0x5EC0C; }

/* ================================================================ assinatura de código
 * Os objetos SecCode/SecStaticCode são NSString (caminho, ou "mOS-code:self"/"mOS-code:guest") ou o CFURL que o app
 * passou; SecRequirement é o texto do requisito. A assinatura embutida (LC_CODE_SIGNATURE) é lida de verdade por
 * seccode_core.inc: o CodeDirectory mais forte dá o identificador, o time, as flags e o cdhash; as páginas do código e
 * os slots dos requisitos, entitlements, Info.plist e CodeResources são conferidos contra os hashes. O CMS é conferido
 * (sectrust.c/sectrust_cms.inc: messageDigest = hash do CodeDirectory, assinatura do SignerInfo, cada certificado
 * assinado pelo seguinte) e a cadeia que vem nele é a usada pelos requisitos. Requisitos: a linguagem inteira, compilada
 * e avaliada por secreq_core.inc (anchor apple [generic], anchor trusted, certificate N[...], info[...],
 * entitlement[...], identifier, cdhash, platform); as datas, "notarized" e "legacy" dão não satisfeito. Os recursos
 * selados (cada arquivo de files2 no CodeResources, os acrescentados, os links e o código aninhado) são conferidos
 * por secres_core.inc, com os flags kSecCSDoNotValidateExecutable/Resources e kSecCSStrictValidate/CheckNestedCode.
 * O que não é conferido: as datas da cadeia. */
#include "kshim/crypto.h"
void *memset(void *d, int c, size_t n);
void *memchr(const void *s, int c, size_t n);
#include "seccode_core.inc"
void *calloc(size_t n, size_t s);
char *strchr(const char *s, int c);
char *strrchr(const char *s, int c);
int stat(const char *p, void *st);
int lstat(const char *p, void *st);
long readlink(const char *p, char *b, size_t n);
void *opendir(const char *);
void *readdir(void *);
int closedir(void *);
#include "secres_core.inc"
void *memmove(void *d, const void *s, size_t n);
#include "secreq_core.inc"
int cx_seccms_verify(const u8 *cms, unsigned len, const u8 *content, unsigned clen, const u8 **chain, unsigned *lens,
                     unsigned max, unsigned *n);
int cx_sectrust_is_root(const u8 *der, unsigned n);
#define errSecCSReqInvalid (-67052)
#define SC_CMS_UNSUPPORTED 6   /* CMS_E_UNSUPPORTED de sectrust_cms.inc: digest SHA-1, sid por SKI */
extern const void *kSecCodeInfoDesignatedRequirement, *kSecCodeInfoImplicitDesignatedRequirement,
    *kSecCodeInfoRequirementData, *kSecCodeInfoRequirements, *kSecCodeInfoTrust;
OSStatus SecTrustCreateWithCertificates(id_ certs, id_ policies, id_ *trust);
id_ SecPolicyCreateBasicX509(void);
u64 CFDictionaryGetTypeID(void);
u64 CFArrayGetTypeID(void);
id_ CFErrorCreate(void *alloc, id_ domain, long code, id_ info);
extern const void *kCFErrorDomainOSStatus;
#define errSecCSSignatureFailed (-67061)
#define errSecCSSignatureInvalid (-67045)
#define errSecCSBadObjectFormat (-67049)
#define errSecCSReqFailed (-67050)
#define errSecCSInfoPlistFailed (-67030)
#define errSecCSBadResource (-67054)
#define kSecCSDoNotValidateExecutable (1u << 1)
#define kSecCSDoNotValidateResources (1u << 2)
#define kSecCSCheckNestedCode (1u << 3)
#define kSecCSStrictValidate (1u << 4)
#define kSecCSSigningInformation 2u
#define kSecCSRequirementInformation 4u
extern const void *kSecCodeInfoUnique, *kSecCodeInfoMainExecutable, *kSecCodeInfoCertificates;
int _NSGetExecutablePath(char *buf, u32 *size);
u8 CFURLGetFileSystemRepresentation(id_ url, u8 resolve, u8 *buf, long max);
id_ CFURLCreateFromFileSystemRepresentation(void *alloc, const u8 *buf, long len, Boolean isDir);
id_ SecCertificateCreateWithData(void *alloc, id_ der);
id_ CFNumberCreate(void *alloc, long type, const void *p);
id_ CFPropertyListCreateWithData(void *alloc, id_ data, unsigned long opt, long *fmt, id_ *err);
#if defined(__aarch64__)
#define SC_CPU_PROPRIA 0x0100000cu
#else
#define SC_CPU_PROPRIA 0x01000007u
#endif

/* o caminho do código no disco; 0 se não há (o convidado de SecCodeCopyGuestWithAttributes) */
static int sc_code_path(id_ code, char *out, size_t n) {
    if (!code) return 0;
    if (CFGetTypeID(code) == CFStringGetTypeID()) {
        const char *t = utf8(code);
        if (!t) return 0;
        if (!strcmp(t, "mOS-code:self")) { u32 k = (u32)n; return _NSGetExecutablePath(out, &k) == 0; }
        if (!memcmp(t, "mOS-code:", 9)) return 0;
        size_t l = strlen(t);
        if (l + 1 > n) return 0;
        memcpy(out, t, l + 1);
        return 1;
    }
    return CFURLGetFileSystemRepresentation(code, 1, (u8 *)out, (long)n) != 0;
}

static u8 *sc_slurp(const char *path, u64 *len) {
    int fd = open(path, MAC_O_RDONLY);
    if (fd < 0) return 0;
    u8 *buf = 0;
    size_t l = 0, cap = 0;
    for (;;) {
        if (l + 65536 > cap) { cap = (l + 65536) * 2; u8 *nb = realloc(buf, cap); if (!nb) { free(buf); close(fd); return 0; } buf = nb; }
        ssize_t k = read(fd, buf + l, cap - l);
        if (k <= 0) break;
        l += (size_t)k;
    }
    close(fd);
    if (!buf) buf = malloc(1);
    *len = l;
    return buf;
}

/* um .app (ou outro bundle): o executável principal; bundle = a raiz (vazio se o caminho já é o executável) */
static void sc_resolve(char *path, size_t n, char *bundle, size_t bn) {
    bundle[0] = 0;
    id_ ps = str_n(path, strlen(path));
    id_ b = ps ? MSG1(id_, CLS("NSBundle"), "bundleWithPath:", ps) : 0;
    id_ ex = b ? MSG0(id_, b, "executablePath") : 0;
    const char *e = ex ? utf8(ex) : 0;
    if (e && *e && strcmp(e, path)) {
        size_t l = strlen(path);
        if (l + 1 <= bn) memcpy(bundle, path, l + 1);
        l = strlen(e);
        if (l + 1 <= n) memcpy(path, e, l + 1);
    }
    if (ps) objc_release(ps);
}

typedef struct {
    char path[1024], bundle[1024];
    char base[1024];                /* pasta dos recursos (X.app/Contents, X.framework/Versions/A); vazia sem bundle */
    u8 *file;
    u64 flen;
    const u8 *m;
    u64 mlen;
    u32 nslices;
    sc_info o;
    int cms;                        /* -1 = ainda não conferido; senão o CMS_E_* (0 = ok) */
    const u8 *chain[16];            /* a cadeia do CMS, folha primeiro */
    unsigned clens[16], nchain;
    id_ info, ents;                 /* Info.plist do bundle e entitlements, lidos sob demanda */
} sc_obj;

static void sc_close(sc_obj *c) {
    free(c->file);
    c->file = 0;
    if (c->info) CFRelease(c->info);
    if (c->ents) CFRelease(c->ents);
    c->info = c->ents = 0;
}

/* confere o CMS uma vez e guarda a cadeia */
static int sc_chain(sc_obj *c) {
    if (c->cms >= 0) return c->cms;
    c->nchain = 0;
    c->cms = c->o.cms && c->o.cmslen
        ? cx_seccms_verify(c->o.cms, c->o.cmslen, c->o.cd0, c->o.cd0len, c->chain, c->clens, 16, &c->nchain) : 0;
    if (c->cms) c->nchain = 0;
    return c->cms;
}

/* abre e lê a assinatura da fatia desta arquitetura (ou da única) */
static OSStatus sc_open(id_ code, sc_obj *c) {
    memset(c, 0, sizeof *c);
    c->cms = -1;
    if (!sc_code_path(code, c->path, sizeof c->path)) return errSecCSStaticCodeNotFound;
    sc_resolve(c->path, sizeof c->path, c->bundle, sizeof c->bundle);
    if (c->bundle[0]) {                       /* a pasta do executável; a de cima se ela é MacOS */
        size_t l = strlen(c->path);
        memcpy(c->base, c->path, l + 1);
        char *s = strrchr(c->base, '/');
        if (s) *s = 0;
        s = strrchr(c->base, '/');
        if (s && !strcmp(s + 1, "MacOS")) *s = 0;
    }
    c->file = sc_slurp(c->path, &c->flen);
    if (!c->file) return errSecCSStaticCodeNotFound;
    c->nslices = sc_fat_count(c->file, c->flen);
    if (!c->nslices) return errSecCSBadObjectFormat;
    c->m = sc_fat_slice(c->file, c->flen, c->nslices > 1 ? SC_CPU_PROPRIA : 0, &c->mlen);
    if (!c->m) return errSecCSBadObjectFormat;
    int r = sc_parse(c->m, c->mlen, &c->o);
    return r == SC_OK ? errSecSuccess : r == SC_UNSIGNED ? errSecCSUnsigned : errSecCSSignatureInvalid;
}

/* o Info.plist do bundle: base/Info.plist (app) ou base/Resources/Info.plist (framework) */
static void sc_info_path(const sc_obj *c, char *p, size_t n) {
    cx_snprintf(p, n, "%s/Info.plist", c->base);
    u8 st[256];
    if (lstat(p, st)) cx_snprintf(p, n, "%s/Resources/Info.plist", c->base);
}
/* confere um arquivo do bundle (relativo à base, ou o Info.plist com rel = 0) contra o slot especial k; o arquivo
 * ausente com slot preenchido também reprova */
static int sc_bundle_slot(const sc_obj *c, u32 k, const char *rel) {
    if (!c->bundle[0]) return 1;
    char p[1200];
    if (rel) cx_snprintf(p, sizeof p, "%s/%s", c->base, rel);
    else sc_info_path(c, p, sizeof p);
    u64 n = 0;
    u8 *b = sc_slurp(p, &n);
    int r = sc_check_slot(&c->o, k, b, n);
    free(b);
    return r != 0;
}

/* ---- contexto da avaliação de requisitos: Info.plist do bundle, entitlements, cadeia conferida */
static id_ sc_plist(const u8 *b, u64 n) {
    id_ x = cx_data_new(b, n);
    long f = 0;
    id_ pl = x ? CFPropertyListCreateWithData(0, x, 0, &f, 0) : 0;
    if (x) CFRelease(x);
    if (pl && CFGetTypeID(pl) != CFDictionaryGetTypeID()) { CFRelease(pl); pl = 0; }
    return pl;
}
static int sc_match_cf(id_ v, const sr_match *m) {
    if (!v) return 0;
    if (CFGetTypeID(v) == CFStringGetTypeID()) {
        const char *t = utf8(v);
        return t && sr_match_str(m, (const u8 *)t, (u32)strlen(t));
    }
    if (CFGetTypeID(v) == CFArrayGetTypeID())
        for (long i = 0; i < CFArrayGetCount(v); i++) if (sc_match_cf((id_)CFArrayGetValueAtIndex(v, i), m)) return 1;
    return 0;                         /* booleanos e números: só exists/absent, como no macOS */
}
static int sc_lookup(void *u, int which, const char *key, const sr_match *m) {
    sc_obj *c = u;
    if (!which && !c->info && c->bundle[0]) {
        char p[1200];
        sc_info_path(c, p, sizeof p);
        u64 n = 0;
        u8 *b = sc_slurp(p, &n);
        if (b) { c->info = sc_plist(b, n); free(b); }
    }
    if (which && !c->ents && c->o.ents && c->o.entslen > 8) c->ents = sc_plist(c->o.ents + 8, c->o.entslen - 8);
    id_ d = which ? c->ents : c->info;
    if (!d) return -1;
    id_ k = str_n(key, strlen(key));
    id_ v = k ? (id_)CFDictionaryGetValue(d, k) : 0;
    if (k) CFRelease(k);
    return v ? sc_match_cf(v, m) : -1;
}
static int sc_trusted(void *u, const u8 *der, u32 n) { (void)u; return cx_sectrust_is_root(der, n); }
static void sc_ctx(sc_obj *c, sr_ctx *x) {
    memset(x, 0, sizeof *x);
    x->ident = c->o.ident;
    x->cdhashes = c->o.cdhashes[0];
    x->ncdhash = c->o.ncdhash;
    x->platform = c->o.platform;
    if (sc_chain(c) == 0 && c->nchain) { x->certs = c->chain; x->certlens = c->clens; x->ncerts = c->nchain; }
    x->lookup = sc_lookup;
    x->trusted = sc_trusted;
    x->u = c;
}

/* SecRequirement -> blob: o texto (CFString) é compilado; um CFData com o blob vale como está. 0 = inválido */
static u32 sc_req_blob(id_ req, u8 *out, u32 cap) {
    if (!req) return 0;
    if (CFGetTypeID(req) == CFDataGetTypeID()) {
        u32 n = (u32)CFDataGetLength(req);
        const u8 *b = CFDataGetBytePtr(req);
        if (n < 12 || n > cap || sr_be32(b) != SR_MAGIC_REQ) return 0;
        memcpy(out, b, n);
        return n;
    }
    if (CFGetTypeID(req) != CFStringGetTypeID()) return 0;
    const char *t = utf8(req);
    const char *e = 0;
    u32 n = t ? sr_compile(t, (u32)strlen(t), out, cap, &e) : 0;
    return n && sr_be32(out) == SR_MAGIC_REQ ? n : 0;
}

/* ---- recursos selados: o rs_io de secres_core.inc sobre o sistema de arquivos do mOS */
typedef struct { u32 flags; int depth; } sc_res_u;
static OSStatus sc_validate(id_ code, id_ req, u32 flags, int depth);
static OSStatus sc_check_resources(sc_obj *c, u32 flags, int depth);
static u8 *sc_io_slurp(void *u, const char *p, u64 *n) {
    (void)u;
    u8 st[256];
    if (lstat(p, st)) return 0;
    u16 mode;
    memcpy(&mode, st + 4, 2);                                  /* st_mode do struct stat do macOS */
    if ((mode & 0170000) == 0120000) {                         /* link: segue (o macOS lê o alvo) */
        if (stat(p, st)) return 0;
        memcpy(&mode, st + 4, 2);
    }
    if ((mode & 0170000) != 0100000) return 0;
    return sc_slurp(p, n);
}
static int sc_io_kind(void *u, const char *p) {
    (void)u;
    u8 st[256];
    if (lstat(p, st)) return RS_K_NONE;
    u16 mode;
    memcpy(&mode, st + 4, 2);
    return (mode & 0170000) == 0120000 ? RS_K_LINK : (mode & 0170000) == 0040000 ? RS_K_DIR : RS_K_FILE;
}
static int sc_io_readlink(void *u, const char *p, char *b, u32 cap) { (void)u; return (int)readlink(p, b, cap); }
static int sc_io_list(void *u, const char *dir, char **names) {
    (void)u;
    *names = 0;
    void *d = opendir(dir);
    if (!d) return -1;
    size_t cap = 4096, l = 0;
    char *o = malloc(cap);
    int n = 0;
    void *e;
    while (o && (e = readdir(d))) {
        const char *nm = (const char *)e + 21;                 /* d_name do struct dirent do macOS */
        if (!strcmp(nm, ".") || !strcmp(nm, "..")) continue;
        size_t k = strlen(nm) + 1;
        if (l + k > cap) { cap = (l + k) * 2; char *no = realloc(o, cap); if (!no) { free(o); o = 0; break; } o = no; }
        memcpy(o + l, nm, k);
        l += k;
        n++;
    }
    closedir(d);
    *names = o;
    return o ? n : -1;
}
/* o requisito do CodeResources contra o código aninhado (quando o cdhash gravado é de outra fatia) */
static int sc_io_req_ok(void *u, const char *exe, const char *req) {
    (void)u;
    id_ p = str_n(exe, strlen(exe)), r = str_n(req, strlen(req));
    int ok = p && r && sc_validate(p, r, kSecCSDoNotValidateExecutable | kSecCSDoNotValidateResources, 0) == errSecSuccess;
    if (p) CFRelease(p);
    if (r) CFRelease(r);
    return ok;
}
static int sc_io_deep(void *u, const char *path) {
    sc_res_u *x = u;
    if (x->depth >= 8) return 0;
    id_ p = str_n(path, strlen(path));
    int r = p ? sc_validate(p, 0, x->flags, x->depth + 1) : 0;
    if (p) CFRelease(p);
    return r;
}

/* o hash do CodeResources (slot -3; ausente ou mexido = -67023) e depois cada recurso */
static OSStatus sc_check_resources(sc_obj *c, u32 flags, int depth) {
    char p[1200];
    cx_snprintf(p, sizeof p, "%s/_CodeSignature/CodeResources", c->base);
    u64 n = 0;
    u8 *b = sc_slurp(p, &n);
    OSStatus r = 0;
    if (!sc_check_slot(&c->o, SC_SLOT_RES, b, n)) r = RS_ERR_DIR_FAILED;
    else if (b) {
        sc_res_u u = {flags, depth};
        rs_io io = {&u, sc_io_slurp, sc_io_kind, sc_io_readlink, sc_io_list, sc_io_req_ok, sc_io_deep};
        int strict = (flags & (kSecCSStrictValidate | kSecCSCheckNestedCode)) != 0;
        r = rs_verify(b, n, c->base, c->path + strlen(c->base) + 1, strict, &io);
        if (!r && strict) r = rs_strict_root(c->base, &io);
    }
    free(b);
    return r;
}

static OSStatus sc_validate(id_ code, id_ req, u32 flags, int depth) {
    sc_obj c;
    OSStatus r = sc_open(code, &c);
    int strict = (flags & (kSecCSStrictValidate | kSecCSCheckNestedCode)) != 0;
    if (r == errSecSuccess) {
        int e;
        if (!(flags & kSecCSDoNotValidateExecutable) &&
            (sc_check_pages(c.m, c.mlen, &c.o) != -1 || !sc_check_internal(&c.o))) r = errSecCSSignatureFailed;
        else if (flags & kSecCSDoNotValidateExecutable && !sc_check_internal(&c.o)) r = errSecCSSignatureFailed;
        else if (strict && !sc_strict_layout(c.file, c.flen)) r = RS_ERR_STRICT;
        else if (!sc_bundle_slot(&c, SC_SLOT_INFO, 0)) r = errSecCSInfoPlistFailed;
        else if (!(flags & kSecCSDoNotValidateResources) && c.bundle[0] && (r = sc_check_resources(&c, flags, depth)) != 0) {}
        /* CMS adulterado ou cadeia quebrada reprova; formato que o leitor não entende (SHA-1) só deixa a cadeia
         * de fora (os requisitos de certificado não são satisfeitos) */
        else if ((e = sc_chain(&c)) != 0 && e != SC_CMS_UNSUPPORTED) r = errSecCSSignatureFailed;
        else if (req) {
            u8 *b = malloc(SR_MAX);
            u32 n = b ? sc_req_blob(req, b, SR_MAX) : 0;
            if (!n) r = errSecCSReqInvalid;
            else {
                sr_ctx x;
                sc_ctx(&c, &x);
                if (sr_eval(b, n, &x) != 1) r = errSecCSReqFailed;
            }
            free(b);
        }
    }
    sc_close(&c);
    return r;
}

OSStatus SecCodeCopySelf(u32 flags, id_ *code) { (void)flags; if (!code) return errSecParam; *code = str_n("mOS-code:self", 13); return errSecSuccess; }
OSStatus SecCodeCopyGuestWithAttributes(id_ host, id_ attrs, u32 flags, id_ *guest) {
    (void)host; (void)attrs; (void)flags;
    if (!guest) return errSecParam;
    *guest = str_n("mOS-code:guest", 14);
    return errSecSuccess;
}
OSStatus SecCodeCopyStaticCode(id_ code, u32 flags, id_ *st) { (void)flags; if (!st) return errSecParam; *st = code ? CFRetain(code) : 0; return code ? errSecSuccess : errSecParam; }
OSStatus SecStaticCodeCreateWithPath(id_ url, u32 flags, id_ *st) {
    (void)flags;
    if (!st) return errSecParam;
    *st = 0;
    if (!url) return errSecParam;
    *st = CFRetain(url);
    return errSecSuccess;
}
/* o convidado (processo filho, sem caminho conhecido) continua "não assinado", como antes */
OSStatus SecCodeCheckValidity(id_ code, u32 flags, id_ req) {
    if (code && CFGetTypeID(code) == CFStringGetTypeID() && utf8(code) && !strcmp(utf8(code), "mOS-code:guest")) return errSecCSUnsigned;
    return sc_validate(code, req, flags, 0);
}
/* *err: o CFError do domínio OSStatus com o código, como o macOS (que também põe a URL e o detalhe no userInfo) */
static OSStatus sc_err(OSStatus r, id_ *err) {
    if (err) *err = r ? CFErrorCreate(0, K_(kCFErrorDomainOSStatus), r, 0) : 0;
    return r;
}
OSStatus SecCodeCheckValidityWithErrors(id_ code, u32 flags, id_ req, id_ *err) { return sc_err(SecCodeCheckValidity(code, flags, req), err); }
OSStatus SecStaticCodeCheckValidity(id_ code, u32 flags, id_ req) { return sc_validate(code, req, flags, 0); }
OSStatus SecStaticCodeCheckValidityWithErrors(id_ code, u32 flags, id_ req, id_ *err) { return sc_err(sc_validate(code, req, flags, 0), err); }
/* requisito designado (texto, em c->o já aberto): o explícito da assinatura, descompilado; sem ele, o implícito do
 * macOS (ad hoc = o cdhash; Apple = identificador e "anchor apple"; Developer ID = identificador, os OIDs e o time) */
static id_ sc_dr_text(sc_obj *c, int implicit_only) {
    char *t = malloc(SR_MAX);
    if (!t) return 0;
    u32 n = 0, rn = 0;
    const u8 *dr = !implicit_only && c->o.reqs ? sr_set_find(c->o.reqs, c->o.reqslen, 3, &rn) : 0;
    if (dr) n = sr_decompile(dr, rn, t, SR_MAX);
    if (!n) {
        sr_ctx x;
        sc_ctx(c, &x);
        n = sr_implicit_dr(&x, c->o.team, t, SR_MAX);
    }
    id_ r = n ? str_n(t, n) : 0;
    free(t);
    return r;
}
/* Sem assinatura, o texto antigo: devolver "não assinado" aqui fazia o Squirrel (autoUpdater do Electron) lançar
 * NSException ao criar o SQRLUpdater (SQRLCodeSignature), e o mOS ainda não desenrola exceções. */
OSStatus SecCodeCopyDesignatedRequirement(id_ code, u32 flags, id_ *req) {
    (void)flags;
    if (!req) return errSecParam;
    sc_obj c;
    *req = 0;
    if (sc_open(code, &c) == errSecSuccess) *req = sc_dr_text(&c, 0);
    if (!*req) *req = str_n("identifier \"mOS.unsigned\"", 26);
    sc_close(&c);
    return errSecSuccess;
}
OSStatus SecCodeCopyPath(id_ code, u32 flags, id_ *path) {
    (void)flags;
    if (!path) return errSecParam;
    *path = 0;
    char p[1024];
    if (!sc_code_path(code, p, sizeof p)) return errSecCSStaticCodeNotFound;
    *path = CFURLCreateFromFileSystemRepresentation(0, (const u8 *)p, (long)strlen(p), 0);
    return *path ? errSecSuccess : errSecCSStaticCodeNotFound;
}

static void sc_put_cert(void *ctx, const u8 *der, u32 n) {
    id_ d = cx_data_new(der, n);
    id_ c = d ? SecCertificateCreateWithData(0, d) : 0;
    if (c) { CFArrayAppendValue((id_)ctx, c); CFRelease(c); }
    if (d) CFRelease(d);
}

static void sc_set_num(id_ d, const void *key, int v) {
    id_ n = CFNumberCreate(0, 9 /* kCFNumberIntType */, &v);
    if (n) { CFDictionarySetValue(d, K_(key), n); CFRelease(n); }
}
static void sc_set(id_ d, const void *key, id_ v) { if (v) { CFDictionarySetValue(d, K_(key), v); CFRelease(v); } }

/* código não assinado: sucesso, com um dicionário sem identidade (só o executável); assinado: o que a assinatura diz */
OSStatus SecCodeCopySigningInformation(id_ code, u32 flags, id_ *info) {
    if (!info) return errSecParam;
    id_ d = CFDictionaryCreateMutable(0, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    *info = d;
    sc_obj c;
    OSStatus r = sc_open(code, &c);
    if (c.path[0]) sc_set(d, kSecCodeInfoMainExecutable, CFURLCreateFromFileSystemRepresentation(0, (const u8 *)c.path, (long)strlen(c.path), 0));
    if (r == errSecSuccess) {
        const sc_info *o = &c.o;
        sc_set(d, kSecCodeInfoIdentifier, str_n(o->ident, strlen(o->ident)));
        if (o->team) sc_set(d, kSecCodeInfoTeamIdentifier, str_n(o->team, strlen(o->team)));
        sc_set(d, kSecCodeInfoUnique, cx_data_new(o->cdhash, 20));
        id_ hs = CFArrayCreateMutable(0, 0, &kCFTypeArrayCallBacks);
        id_ h = cx_data_new(o->cdhash, 20);
        if (hs && h) CFArrayAppendValue(hs, h);
        if (h) CFRelease(h);
        sc_set(d, kSecCodeInfoCdHashes, hs);
        sc_set_num(d, kSecCodeInfoFlags, (int)o->flags);
        sc_set_num(d, kSecCodeInfoDigestAlgorithm, o->hash_type);
        sc_set(d, kSecCodeInfoSource, str_n("embedded", 8));
        const char *fmt = c.nslices > 1 ? "Mach-O universal" : "Mach-O thin";
        sc_set(d, kSecCodeInfoFormat, str_n(fmt, strlen(fmt)));
        if (flags & kSecCSSigningInformation) {
            /* a cadeia conferida, folha primeiro (como o macOS); se o CMS não foi entendido, na ordem do CMS */
            id_ certs = CFArrayCreateMutable(0, 0, &kCFTypeArrayCallBacks);
            if (certs && sc_chain(&c) == 0 && c.nchain)
                for (unsigned i = 0; i < c.nchain; i++) sc_put_cert(certs, c.chain[i], c.clens[i]);
            else if (o->cms && certs) sc_cms_certs(o->cms, o->cmslen, sc_put_cert, certs);
            if (certs && CFArrayGetCount(certs)) {
                id_ pol = SecPolicyCreateBasicX509(), tr = 0;
                if (pol && SecTrustCreateWithCertificates(certs, pol, &tr) == errSecSuccess && tr) sc_set(d, kSecCodeInfoTrust, tr);
                if (pol) CFRelease(pol);
                sc_set(d, kSecCodeInfoCertificates, certs);
            } else if (certs) CFRelease(certs);
            if (o->cms) sc_set(d, kSecCodeInfoCMS, cx_data_new(o->cms, o->cmslen));
        }
        if (flags & kSecCSRequirementInformation) {
            if (o->reqs) {
                sc_set(d, kSecCodeInfoRequirementData, cx_data_new(o->reqs, o->reqslen));
                char *t = malloc(SR_MAX);
                u32 n = t ? sr_decompile(o->reqs, o->reqslen, t, SR_MAX) : 0;
                if (n) sc_set(d, kSecCodeInfoRequirements, str_n(t, n));
                free(t);
            }
            sc_set(d, kSecCodeInfoDesignatedRequirement, sc_dr_text(&c, 0));
            sc_set(d, kSecCodeInfoImplicitDesignatedRequirement, sc_dr_text(&c, 1));
        }
        if ((flags & kSecCSRequirementInformation) && o->ents && o->entslen > 8) {
            sc_set(d, kSecCodeInfoEntitlements, cx_data_new(o->ents, o->entslen));
            id_ x = cx_data_new(o->ents + 8, o->entslen - 8);
            long f = 0;
            id_ pl = x ? CFPropertyListCreateWithData(0, x, 0, &f, 0) : 0;
            if (x) CFRelease(x);
            sc_set(d, kSecCodeInfoEntitlementsDict, pl);
        }
    }
    sc_close(&c);
    return errSecSuccess;
}
/* SecRequirement é o texto canônico (o mesmo do `csreq -t`) num CFString; o blob compilado sai de
 * SecRequirementCopyData com os mesmos bytes do `csreq -b`. Texto com erro de sintaxe ou conjunto
 * ("designated => ...") = errSecCSReqInvalid. */
static OSStatus sc_req_from_blob(const u8 *b, u32 n, id_ *req) {
    char *t = malloc(SR_MAX);
    u32 dl = t && n >= 12 && sr_be32(b) == SR_MAGIC_REQ ? sr_decompile(b, n, t, SR_MAX) : 0;
    *req = dl ? str_n(t, dl) : 0;
    free(t);
    return *req ? errSecSuccess : errSecCSReqInvalid;
}
OSStatus SecRequirementCreateWithStringAndErrors(id_ text, u32 flags, id_ *errors, id_ *req) {
    (void)flags;
    if (errors) *errors = 0;
    if (!req) return errSecParam;
    *req = 0;
    if (!text || CFGetTypeID(text) != CFStringGetTypeID()) return errSecParam;
    u8 *b = malloc(SR_MAX);
    const char *t = utf8(text), *e = 0;
    u32 n = b && t ? sr_compile(t, (u32)strlen(t), b, SR_MAX, &e) : 0;
    OSStatus r = n ? sc_req_from_blob(b, n, req) : errSecCSReqInvalid;
    free(b);
    if (r && errors) *errors = CFErrorCreate(0, K_(kCFErrorDomainOSStatus), r, 0);
    return r;
}
OSStatus SecRequirementCreateWithString(id_ text, u32 flags, id_ *req) { return SecRequirementCreateWithStringAndErrors(text, flags, 0, req); }
OSStatus SecRequirementCreateWithData(id_ data, u32 flags, id_ *req) {
    (void)flags;
    if (!req) return errSecParam;
    *req = 0;
    if (!data || CFGetTypeID(data) != CFDataGetTypeID()) return errSecParam;
    u32 n = (u32)CFDataGetLength(data);
    const u8 *b = CFDataGetBytePtr(data);
    if (n < 12 || sr_be32(b + 4) != n) return errSecCSReqInvalid;
    return sc_req_from_blob(b, n, req);
}
OSStatus SecRequirementCopyData(id_ req, u32 flags, id_ *data) {
    (void)flags;
    if (!data) return errSecParam;
    *data = 0;
    u8 *b = malloc(SR_MAX);
    u32 n = b ? sc_req_blob(req, b, SR_MAX) : 0;
    if (n) *data = cx_data_new(b, n);
    free(b);
    return n ? errSecSuccess : errSecCSReqInvalid;
}
/* ---- SecTask: o SecTask do mOS é o CFString "mOS-sectask" (o próprio processo, mach.c) ou "mOS-sectask:<pid>"
 * (security_onda5.c). A assinatura é a do executável no disco (o próprio, ou o de proc_pidpath), lida como em
 * SecStaticCode; o kernel do mOS não impõe nada, então CS_VALID quer dizer "as páginas no disco batem". */
int proc_pidpath(int pid, void *buf, u32 size);
int atoi(const char *s);
int getpid(void);
static id_ sc_task_code(id_ task) {
    const char *t = task && CFGetTypeID(task) == CFStringGetTypeID() ? utf8(task) : 0;
    if (!t || memcmp(t, "mOS-sectask", 11)) return 0;
    int pid = t[11] == ':' ? atoi(t + 12) : getpid();
    if (pid == getpid()) return str_n("mOS-code:self", 13);
    char p[1024];
    if (pid <= 0 || proc_pidpath(pid, p, sizeof p) <= 0) return 0;
    return str_n(p, strlen(p));
}
id_ SecTaskCopySigningIdentifier(id_ task, id_ *err) {
    if (err) *err = 0;
    id_ code = sc_task_code(task), r = 0;
    sc_obj c;
    if (code && sc_open(code, &c) == errSecSuccess && c.o.ident) r = str_n(c.o.ident, strlen(c.o.ident));
    if (code) { sc_close(&c); CFRelease(code); }
    return r;                                      /* sem assinatura: NULL sem erro, como no macOS */
}
u32 SecTaskGetCodeSignStatus(id_ task) {
    id_ code = sc_task_code(task);
    if (!code) return 0;
    sc_obj c;
    u32 f = 0;
    if (sc_open(code, &c) == errSecSuccess)
        f = rs_task_status(&c.o, sc_check_pages(c.m, c.mlen, &c.o) == -1 && sc_check_internal(&c.o));
    sc_close(&c);
    CFRelease(code);
    return f;
}
OSStatus SecTrustedApplicationCreateFromPath(const char *path, id_ *app) {
    if (!app) return errSecParam;
    *app = str_n(path ? path : "", path ? strlen(path) : 0);
    return errSecSuccess;
}
OSStatus SecAccessCopyMatchingACLList(id_ acc, id_ tag, id_ *list) { (void)acc; (void)tag; if (list) *list = 0; return errSecUnimplemented; }
OSStatus SecAddSharedWebCredential(id_ fqdn, id_ acc, id_ pw, void *block) { (void)fqdn; (void)acc; (void)pw; (void)block; return errSecUnimplemented; }

/* SecAccessControl: o mOS não tem biometria nem Secure Enclave, então as restrições não são aplicadas; o objeto é um
 * CFString "mOS-access-control:<proteção>:<flags>" que guarda o que o app pediu, para SecAccessControlCopyData e
 * SecAccessControlCreateFromData darem a volta (o macOS serializa em DER; aqui o dado é esse texto). */
id_ SecAccessControlCreateWithFlags(void *alloc, id_ prot, u64 flags, id_ *err) {
    char b[200];
    const char *p = prot ? utf8(prot) : 0;
    (void)alloc;
    if (err) *err = 0;
    int n = cx_snprintf(b, sizeof b, "mOS-access-control:%s:%llu", p ? p : "", (unsigned long long)flags);
    return str_n(b, (u64)n);
}
u64 SecAccessControlGetTypeID(void) { return 0x5EC0A; }
id_ CFErrorCreate(void *alloc, id_ domain, long code, id_ info);
extern const void *kCFErrorDomainOSStatus;
static int is_access_control(id_ ac, const char **text) {
    const char *t = ac && CFGetTypeID(ac) == CFStringGetTypeID() ? utf8(ac) : 0;
    if (!t || memcmp(t, "mOS-access-control", 18) || (t[18] && t[18] != ':')) return 0;
    if (text) *text = t;
    return 1;
}
id_ SecAccessControlCopyData(id_ ac) {
    const char *t;
    return is_access_control(ac, &t) ? cx_data_new((const u8 *)t, strlen(t)) : 0;
}
id_ SecAccessControlCreateFromData(void *alloc, id_ data, id_ *err) {
    (void)alloc;
    if (err) *err = 0;
    long n = data && CFGetTypeID(data) == CFDataGetTypeID() ? CFDataGetLength(data) : -1;
    const u8 *b = n > 0 ? CFDataGetBytePtr(data) : 0;
    if (b && n >= 18 && n < 200 && !memcmp(b, "mOS-access-control", 18) && (n == 18 || b[18] == ':'))
        return str_n((const char *)b, (u64)n);
    if (err) *err = CFErrorCreate(0, K_(kCFErrorDomainOSStatus), errSecParam, 0);
    return 0;
}

/* ================================================================ certificados e confiança */
#define TID_SEC_CERT 0x5EC01
#define TID_SEC_POLICY 0x5EC02
#define TID_SEC_KEY 0x5EC03
#define TID_SEC_IDENTITY 0x5EC04
u64 SecCertificateGetTypeID(void) { return TID_SEC_CERT; }
u64 SecPolicyGetTypeID(void) { return TID_SEC_POLICY; }
u64 SecKeyGetTypeID(void) { return TID_SEC_KEY; }   /* objetos em seckey.c */
u64 SecIdentityGetTypeID(void) { return TID_SEC_IDENTITY; }

/* o certificado é o próprio DER (CFData) */
id_ SecCertificateCreateWithData(void *alloc, id_ der) {
    (void)alloc;
    if (!der || CFGetTypeID(der) != CFDataGetTypeID() || CFDataGetLength(der) < 4) return 0;
    const u8 *b = CFDataGetBytePtr(der);
    if (b[0] != 0x30) return 0;                       /* DER de um X.509 começa com SEQUENCE */
    return cx_data_new(b, (u64)CFDataGetLength(der));
}
id_ SecCertificateCopyData(id_ cert) { return cert ? cx_data_new(CFDataGetBytePtr(cert), (u64)CFDataGetLength(cert)) : 0; }

/* SecPolicy: um CFString "mOS-policy:<tipo>:<host>" (CFGetTypeID dele é o de CFString; SecPolicyGetTypeID
 * continua distinto, como os apps só comparam com o resultado de SecPolicyCreate*). tipo: ssl, sslc (cliente),
 * x509, rev. */
static id_ policy_new(const char *kind, id_ host) {
    char b[300];
    const char *h = host ? utf8(host) : 0;
    int n = cx_snprintf(b, sizeof b, "mOS-policy:%s:%s", kind, h ? h : "");
    return str_n(b, (u64)n);
}
id_ SecPolicyCreateSSL(Boolean server, id_ host) { return policy_new(server ? "ssl" : "sslc", host); }
id_ SecPolicyCreateBasicX509(void) { return policy_new("x509", 0); }
id_ SecPolicyCreateRevocation(u64 flags) { (void)flags; return policy_new("rev", 0); }
extern const void *kSecPolicyAppleSSL, *kSecPolicyAppleX509Basic, *kSecPolicyAppleRevocation, *kSecPolicyName,
    *kSecPolicyClient, *kSecPolicyOid;
id_ SecPolicyCreateWithProperties(id_ type, id_ props) {
    id_ name = props ? CFDictionaryGetValue(props, K_(kSecPolicyName)) : 0;
    id_ cl = props ? CFDictionaryGetValue(props, K_(kSecPolicyClient)) : 0;
    if (type && CFEqual(type, K_(kSecPolicyAppleSSL))) return policy_new(cl && CFBooleanGetValue(cl) ? "sslc" : "ssl", name);
    if (type && CFEqual(type, K_(kSecPolicyAppleRevocation))) return policy_new("rev", 0);
    return policy_new("x509", 0);
}
static struct { id_ p; char host[256]; } g_pol_host[32];   /* SecPolicySetValue: nome do servidor trocado */
static int policy_kind(id_ p, char *host, size_t hn) {   /* -1 = não é política; 0 x509, 1 ssl, 2 sslc, 3 rev, 4 oid Apple */
    int k0 = -1;
    for (int i = 0; p && i < 32; i++) if (g_pol_host[i].p == p) { k0 = i; break; }
    if (k0 >= 0 && host && hn) {
        const char *s = utf8(p);
        int k = s && !memcmp(s, "mOS-policy:sslc:", 16) ? 2 : 1;
        size_t i = 0;
        for (; i + 1 < hn && g_pol_host[k0].host[i]; i++) host[i] = g_pol_host[k0].host[i];
        host[i] = 0;
        return k;
    }
    const char *s = p ? utf8(p) : 0;
    if (host && hn) host[0] = 0;
    if (!s || memcmp(s, "mOS-policy:", 11)) return -1;
    s += 11;
    /* "oid:<OID>:<nome>": política de um OID kSecPolicyApple* que exige as raízes da Apple (secpolicy_spi.c) */
    if (!memcmp(s, "oid:", 4)) {
        const char *c = s + 4;
        while (*c && *c != ':') c++;
        if (*c == ':' && host && hn) { size_t i = 0; for (c++; *c && i + 1 < hn; c++) host[i++] = *c; host[i] = 0; }
        return 4;
    }
    int k = !memcmp(s, "sslc:", 5) ? 2 : !memcmp(s, "ssl:", 4) ? 1 : !memcmp(s, "rev:", 4) ? 3 : 0;
    const char *c = s;
    while (*c && *c != ':') c++;
    if (*c == ':' && host) { size_t i = 0; for (c++; *c && i + 1 < hn; c++) host[i++] = *c; host[i] = 0; }
    return k;
}
/* ---- para secpolicy_spi.c: política de um OID (CFString) com o nome do servidor/serviço opcional */
id_ cx_secpolicy_new_oid(id_ oid, id_ name) {
    char b[400];
    const char *o = oid ? utf8(oid) : 0, *h = name ? utf8(name) : 0;
    if (!o || !*o) return 0;
    int n = cx_snprintf(b, sizeof b, "mOS-policy:oid:%s:%s", o, h ? h : "");
    return str_n(b, (u64)n);
}
int cx_secpolicy_kind(id_ p, char *host, size_t hn) { return policy_kind(p, host, hn); }
/* o OID da política (+1): o da string para o tipo 4, a constante kSecPolicyApple* para os outros */
id_ cx_secpolicy_copy_oid(id_ p) {
    int k = policy_kind(p, 0, 0);
    if (k < 0) return 0;
    if (k != 4) return CFRetain(K_(k == 1 || k == 2 ? kSecPolicyAppleSSL : k == 3 ? kSecPolicyAppleRevocation : kSecPolicyAppleX509Basic));
    const char *s = utf8(p) + 15, *e = s;                     /* depois de "mOS-policy:oid:" */
    while (*e && *e != ':') e++;
    return str_n(s, (u64)(e - s));
}
id_ SecPolicyCopyProperties(id_ policy) {
    id_ d = CFDictionaryCreateMutable(0, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    char host[256];
    int k = policy_kind(policy, host, sizeof host);
    if (k == 4) {
        id_ o = cx_secpolicy_copy_oid(policy);
        if (o) { CFDictionarySetValue(d, K_(kSecPolicyOid), o); CFRelease(o); }
    } else
        CFDictionarySetValue(d, K_(kSecPolicyOid), k == 1 || k == 2 ? K_(kSecPolicyAppleSSL) : k == 3 ? K_(kSecPolicyAppleRevocation)
                                                                                                 : K_(kSecPolicyAppleX509Basic));
    if (host[0]) { id_ h = str_n(host, strlen(host)); CFDictionarySetValue(d, K_(kSecPolicyName), h); CFRelease(h); }
    if (k == 2) CFDictionarySetValue(d, K_(kSecPolicyClient), (id_)kCFBooleanTrue);
    return d;
}

/* SecTrust: o objeto é o CFArray dos certificados; o estado de cada um fica numa tabela ao lado */
typedef struct {
    id_ t;
    int policy;                 /* 0 x509, 1 ssl, 2 sslc */
    char host[256];
    id_ anchors;                /* CFArray retido ou NULL */
    int anchors_only;           /* SecTrustSetAnchorCertificates liga; SetAnchorCertificatesOnly(false) desliga */
    int has_date; double date;  /* CFAbsoluteTime */
    int evaluated; u32 result; int xerr; char msg[160];
    id_ policies;
    u32 options;                /* SecTrustSetOptions / SecTrustSetParameters: 1 = vencido ok, 8 = raiz vencida ok */
    id_ keychains;              /* SecTrustSetKeychains (guardado; os intermediários vêm da cadeia) */
    void *evidence;             /* SecTrustGetResult: CSSM_TP_APPLE_EVIDENCE_INFO[], dono = a confiança */
} tstate_t;
static tstate_t g_ts[128];
static volatile int g_tslock;
static void ts_lock(void) { while (__sync_lock_test_and_set(&g_tslock, 1)) ; }
static void ts_unlock(void) { __sync_lock_release(&g_tslock); }
static tstate_t *ts_get(id_ t, int create) {
    tstate_t *free_ = 0;
    for (int i = 0; i < 128; i++) {
        if (g_ts[i].t == t) return &g_ts[i];
        if (!g_ts[i].t && !free_) free_ = &g_ts[i];
    }
    if (!create) return 0;
    if (!free_) {                                  /* tabela cheia: recicla a entrada mais antiga */
        static int rr;
        free_ = &g_ts[rr++ % 128];
        if (free_->anchors) CFRelease(free_->anchors);
        if (free_->policies) CFRelease(free_->policies);
        if (free_->keychains) CFRelease(free_->keychains);
        free(free_->evidence);
    }
    for (size_t i = 0; i < sizeof *free_; i++) ((u8 *)free_)[i] = 0;
    free_->t = t;
    return free_;
}
static void ts_apply_policies(tstate_t *st, id_ policies) {
    st->policy = 0;
    st->host[0] = 0;
    if (!policies) return;
    long n = CFGetTypeID(policies) == CFArrayGetTypeID() ? CFArrayGetCount(policies) : -1;
    for (long i = n < 0 ? -1 : 0; i < (n < 0 ? 0 : n); i++) {
        id_ p = n < 0 ? policies : CFArrayGetValueAtIndex(policies, i);
        char h[256];
        int k = policy_kind(p, h, sizeof h);
        if (st->policy == 4) continue;                       /* uma política presa às raízes da Apple decide */
        if (k == 1 || k == 2 || k == 4) {
            st->policy = k;
            memcpy(st->host, h, sizeof h);
        }
    }
    if (st->policies) CFRelease(st->policies);
    st->policies = CFRetain(policies);
}
static void trust_unmark(id_ t);
OSStatus SecTrustCreateWithCertificates(id_ certs, id_ policies, id_ *trust) {
    if (!trust) return errSecParam;
    *trust = 0;
    if (!certs) return errSecParam;
    id_ arr = CFArrayCreateMutable(0, 0, &kCFTypeArrayCallBacks);
    if (CFGetTypeID(certs) == CFDataGetTypeID()) CFArrayAppendValue(arr, certs);   /* um certificado só */
    else for (long i = 0; i < CFArrayGetCount(certs); i++) CFArrayAppendValue(arr, CFArrayGetValueAtIndex(certs, i));
    trust_unmark(arr);                                /* endereço reaproveitado de uma confiança antiga */
    ts_lock();
    tstate_t *st = ts_get(arr, 1);
    ts_apply_policies(st, policies);
    ts_unlock();
    *trust = arr;
    return errSecSuccess;
}
OSStatus SecTrustCreateWithCertificatesAndPolicies(id_ certs, id_ policies, id_ *trust) { return SecTrustCreateWithCertificates(certs, policies, trust); }
u64 CFArrayGetTypeID(void);
/* o SecTrust do mOS é o CFArray dos certificados (acima): CFGetTypeID(trust) == SecTrustGetTypeID() */
u64 SecTrustGetTypeID(void) { return CFArrayGetTypeID(); }
long SecTrustGetCertificateCount(id_ trust) { return trust ? CFArrayGetCount(trust) : 0; }
id_ SecTrustGetCertificateAtIndex(id_ trust, long i) { return trust && i >= 0 && i < CFArrayGetCount(trust) ? CFArrayGetValueAtIndex(trust, i) : 0; }
id_ SecTrustCopyCertificateChain(id_ trust) {
    if (!trust) return 0;
    id_ arr = CFArrayCreateMutable(0, 0, &kCFTypeArrayCallBacks);
    for (long i = 0; i < CFArrayGetCount(trust); i++) CFArrayAppendValue(arr, CFArrayGetValueAtIndex(trust, i));
    return arr;
}
static void ts_dirty(tstate_t *st) { if (st) st->evaluated = 0; }
OSStatus SecTrustSetPolicies(id_ trust, id_ p) {
    if (!trust) return errSecParam;
    ts_lock(); tstate_t *st = ts_get(trust, 1); ts_apply_policies(st, p); ts_dirty(st); ts_unlock();
    return errSecSuccess;
}
OSStatus SecTrustCopyPolicies(id_ trust, id_ *out) {
    if (!trust || !out) return errSecParam;
    ts_lock();
    tstate_t *st = ts_get(trust, 0);
    id_ p = st && st->policies ? st->policies : 0;
    if (p) CFRetain(p);
    ts_unlock();
    if (!p) { id_ a = CFArrayCreateMutable(0, 0, &kCFTypeArrayCallBacks); id_ b = SecPolicyCreateBasicX509(); CFArrayAppendValue(a, b); CFRelease(b); p = a; }
    else if (CFGetTypeID(p) != CFArrayGetTypeID()) { id_ a = CFArrayCreateMutable(0, 0, &kCFTypeArrayCallBacks); CFArrayAppendValue(a, p); CFRelease(p); p = a; }
    *out = p;
    return errSecSuccess;
}
OSStatus SecTrustSetAnchorCertificates(id_ trust, id_ a) {
    if (!trust) return errSecParam;
    ts_lock();
    tstate_t *st = ts_get(trust, 1);
    if (st->anchors) CFRelease(st->anchors);
    st->anchors = a ? CFRetain(a) : 0;
    st->anchors_only = a != 0;                         /* como o macOS: âncoras próprias desligam as do sistema */
    ts_dirty(st);
    ts_unlock();
    return errSecSuccess;
}
OSStatus SecTrustCopyCustomAnchorCertificates(id_ trust, id_ *out) {
    if (!trust || !out) return errSecParam;
    ts_lock();
    tstate_t *st = ts_get(trust, 0);
    *out = st && st->anchors ? CFRetain(st->anchors) : 0;
    ts_unlock();
    return errSecSuccess;
}
OSStatus SecTrustSetAnchorCertificatesOnly(id_ trust, Boolean only) {
    if (!trust) return errSecParam;
    ts_lock(); tstate_t *st = ts_get(trust, 1); st->anchors_only = only != 0; ts_dirty(st); ts_unlock();
    return errSecSuccess;
}
double CFDateGetAbsoluteTime(id_ d);
OSStatus SecTrustSetVerifyDate(id_ trust, id_ d) {
    if (!trust || !d) return errSecParam;
    ts_lock(); tstate_t *st = ts_get(trust, 1); st->has_date = 1; st->date = CFDateGetAbsoluteTime(d); ts_dirty(st); ts_unlock();
    return errSecSuccess;
}
double SecTrustGetVerifyTime(id_ trust) {
    ts_lock();
    tstate_t *st = ts_get(trust, 0);
    double v = st && st->has_date ? st->date : CFAbsoluteTimeGetCurrent();
    ts_unlock();
    return v;
}
/* rede: o mOS não busca intermediários nem OCSP/CRL pela rede (AIA); o valor só é guardado */
static Boolean g_netfetch = 1;
OSStatus SecTrustSetNetworkFetchAllowed(id_ trust, Boolean on) { if (!trust) return errSecParam; g_netfetch = on; return errSecSuccess; }
OSStatus SecTrustGetNetworkFetchAllowed(id_ trust, Boolean *on) { if (!trust || !on) return errSecParam; *on = g_netfetch; return errSecSuccess; }
OSStatus SecTrustSetOCSPResponse(id_ trust, id_ r) { (void)r; return trust ? errSecSuccess : errSecParam; }
OSStatus SecTrustSetSignedCertificateTimestamps(id_ trust, id_ s) { (void)s; return trust ? errSecSuccess : errSecParam; }
#define kSecTrustResultInvalid 0
#define kSecTrustResultProceed 1
#define kSecTrustResultDeny 3
#define kSecTrustResultUnspecified 4
#define kSecTrustResultRecoverableTrustFailure 5
#define kSecTrustResultFatalTrustFailure 6
/* confianças que o SecureTransport devolveu (SSLCopyPeerTrust) depois de o kernel validar a cadeia, as datas e o
 * nome: essas avaliam como válidas sem refazer a conta (a cadeia que o kernel viu pode ter vindo incompleta) */
static id_ g_verified[64];
static unsigned g_nverified;
void cx_trust_mark_verified(id_ t) { g_verified[g_nverified++ % 64] = t; }
void cx_trust_set_host(id_ t, const char *host) {
    if (!t) return;
    ts_lock();
    tstate_t *st = ts_get(t, 1);
    st->policy = 1;
    unsigned n = 0;
    while (host && host[n] && n + 1 < sizeof st->host) { st->host[n] = host[n]; n++; }
    st->host[n] = 0;
    ts_dirty(st);
    ts_unlock();
}
/* Exceções (SecTrustCopyExceptions/SetExceptions): o app guarda o "confiar neste certificado" do usuário.
 * O dado é "mOS-exc" seguido do DER do certificado folha; vale só para a confiança cuja folha é esse DER. */
static id_ g_excepted[64];
static unsigned g_nexcepted;
static const char trust_exc_tag[8] = "mOS-exc";
static id_ trust_leaf(id_ trust) {
    id_ c = trust && CFArrayGetCount(trust) > 0 ? CFArrayGetValueAtIndex(trust, 0) : 0;
    return c && CFGetTypeID(c) == CFDataGetTypeID() ? c : 0;
}
static void trust_exc_clear(id_ t) { for (int i = 0; t && i < 64; i++) if (g_excepted[i] == t) g_excepted[i] = 0; }
static int trust_excepted(id_ t) { for (int i = 0; t && i < 64; i++) if (g_excepted[i] == t) return 1; return 0; }
id_ SecTrustCopyExceptions(id_ trust) {
    id_ leaf = trust_leaf(trust);
    if (!leaf) return 0;
    long n = CFDataGetLength(leaf);
    id_ d = CFDataCreateMutable(0, 0);
    CFDataAppendBytes(d, (const u8 *)trust_exc_tag, (long)sizeof trust_exc_tag);
    CFDataAppendBytes(d, CFDataGetBytePtr(leaf), n);
    return d;
}
Boolean SecTrustSetExceptions(id_ trust, id_ exceptions) {
    if (!trust) return 0;
    trust_exc_clear(trust);
    ts_lock(); ts_dirty(ts_get(trust, 0)); ts_unlock();
    if (!exceptions) return 0;
    id_ leaf = trust_leaf(trust);
    if (!leaf || CFGetTypeID(exceptions) != CFDataGetTypeID()) return 0;
    long n = CFDataGetLength(leaf), m = CFDataGetLength(exceptions);
    const u8 *e = CFDataGetBytePtr(exceptions);
    if (m != n + (long)sizeof trust_exc_tag || memcmp(e, trust_exc_tag, sizeof trust_exc_tag) ||
        memcmp(e + sizeof trust_exc_tag, CFDataGetBytePtr(leaf), (size_t)n))
        return 0;
    g_excepted[g_nexcepted++ % 64] = trust;
    return 1;
}
static void trust_unmark(id_ t) {
    trust_exc_clear(t);
    for (int i = 0; i < 64; i++) if (g_verified[i] == t) g_verified[i] = 0;
    ts_lock();
    tstate_t *st = ts_get(t, 0);
    if (st) {
        if (st->anchors) CFRelease(st->anchors);
        if (st->policies) CFRelease(st->policies);
        for (size_t i = 0; i < sizeof *st; i++) ((u8 *)st)[i] = 0;
    }
    ts_unlock();
}
/* SecTrustSerialize/SecTrustDeserialize (SPI dos navegadores para levar a confiança entre processos): um plist
 * binário com a cadeia (DER), as políticas, as âncoras do app, "só âncoras" e a data de verificação. O resultado da
 * avaliação não vai junto: o destino avalia de novo, como o trustd faz com uma confiança desserializada. */
id_ CFPropertyListCreateData(void *alloc, id_ plist, long format, unsigned long opt, id_ *err);
id_ CFPropertyListCreateWithData(void *alloc, id_ data, unsigned long opt, long *fmt, id_ *err);
u64 CFDictionaryGetTypeID(void);
u8 CFNumberGetValue(id_ n, long type, void *out);
id_ SecTrustSerialize(id_ trust, id_ *err) {
    if (err) *err = 0;
    if (!trust || CFGetTypeID(trust) != CFArrayGetTypeID()) return 0;
    id_ d = CFDictionaryCreateMutable(0, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    id_ certs = CFArrayCreateMutable(0, 0, &kCFTypeArrayCallBacks);
    for (long i = 0; i < CFArrayGetCount(trust); i++) CFArrayAppendValue(certs, CFArrayGetValueAtIndex(trust, i));
    CFDictionarySetValue(d, str_n("certificates", 12), certs);
    CFRelease(certs);
    ts_lock();
    tstate_t *st = ts_get(trust, 0);
    id_ pol = 0, anc = 0;
    int only = 0, has_date = 0;
    double date = 0;
    if (st) {
        char b[300];
        int n = cx_snprintf(b, sizeof b, "mOS-policy:%s:%s", st->policy == 1 ? "ssl" : st->policy == 2 ? "sslc" : "x509", st->host);
        pol = str_n(b, (u64)n);
        anc = st->anchors ? CFRetain(st->anchors) : 0;
        only = st->anchors_only;
        has_date = st->has_date;
        date = st->date;
    }
    ts_unlock();
    if (pol) { CFDictionarySetValue(d, str_n("policy", 6), pol); CFRelease(pol); }
    if (anc) { CFDictionarySetValue(d, str_n("anchors", 7), anc); CFRelease(anc); }
    int o = only;
    id_ on = CFNumberCreate(0, 3, &o);                     /* kCFNumberSInt32Type */
    CFDictionarySetValue(d, str_n("anchorsOnly", 11), on);
    CFRelease(on);
    if (has_date) { id_ dt = CFDateCreate(0, date); CFDictionarySetValue(d, str_n("verifyDate", 10), dt); CFRelease(dt); }
    id_ out = CFPropertyListCreateData(0, d, 200, 0, err);   /* kCFPropertyListBinaryFormat_v1_0 */
    CFRelease(d);
    return out;
}
id_ SecTrustDeserialize(id_ data, id_ *err) {
    long fmt = 0;
    if (err) *err = 0;
    id_ d = data ? CFPropertyListCreateWithData(0, data, 0, &fmt, 0) : 0;
    id_ certs = d && CFGetTypeID(d) == CFDictionaryGetTypeID() ? CFDictionaryGetValue(d, str_n("certificates", 12)) : 0;
    id_ t = 0;
    if (!certs || CFGetTypeID(certs) != CFArrayGetTypeID() || !CFArrayGetCount(certs) ||
        SecTrustCreateWithCertificates(certs, CFDictionaryGetValue(d, str_n("policy", 6)), &t) != errSecSuccess) {
        if (d) CFRelease(d);
        if (err) *err = CFErrorCreate(0, K_(kCFErrorDomainOSStatus), errSecDecode, 0);
        return 0;
    }
    id_ anc = CFDictionaryGetValue(d, str_n("anchors", 7)), on = CFDictionaryGetValue(d, str_n("anchorsOnly", 11));
    id_ dt = CFDictionaryGetValue(d, str_n("verifyDate", 10));
    if (anc && CFGetTypeID(anc) == CFArrayGetTypeID()) SecTrustSetAnchorCertificates(t, anc);
    int only = 0;
    if (on && CFNumberGetValue(on, 3, &only)) SecTrustSetAnchorCertificatesOnly(t, only != 0);
    if (dt) SecTrustSetVerifyDate(t, dt);
    CFRelease(d);
    return t;
}
/* o token de auditoria do cliente serve ao trustd para os ajustes de confiança por app; o mOS não tem ajustes por app,
 * então ele é aceito e não muda a avaliação */
OSStatus SecTrustSetClientAuditToken(id_ trust, id_ token) {
    (void)token;
    return trust ? errSecSuccess : errSecParam;
}
static int trust_verified(id_ t) { for (int i = 0; t && i < 64; i++) if (g_verified[i] == t) return 1; return 0; }
extern int cx_sectrust_eval(const u8 *const *ders, const u32 *lens, unsigned n, const u8 *const *anc, const u32 *alens,
                            unsigned na, int use_system, int policy, const char *host, long long at_unix, char *err,
                            unsigned errlen);
enum { X_OK = 0, X_PARSE, X_UNKNOWN_ISSUER, X_SELF_SIGNED, X_UNTRUSTED_ROOT, X_EXPIRED, X_NOT_YET_VALID, X_BAD_SIG,
       X_UNSUPPORTED, X_NOT_CA, X_PATHLEN, X_NAME, X_KEY_USAGE, X_WEAK_KEY, X_CRITICAL_EXT, X_TOO_LONG, X_NO_MEM };
#define errSecNotTrusted (-67843)
#define errSecCertificateExpired (-67818)
#define errSecCertificateNotValidYet (-67819)
#define errSecHostNameMismatch (-67602)
#define errSecInvalidSignature (-67688)
#define errSecInvalidExtendedKeyUsage (-67609)
#define errSecUnknownCriticalExtensionFlag (-67603)
static OSStatus xerr_status(int e) {
    switch (e) {
    case X_EXPIRED: return errSecCertificateExpired;
    case X_NOT_YET_VALID: return errSecCertificateNotValidYet;
    case X_NAME: return errSecHostNameMismatch;
    case X_BAD_SIG: return errSecInvalidSignature;
    case X_KEY_USAGE: return errSecInvalidExtendedKeyUsage;
    case X_CRITICAL_EXT: return errSecUnknownCriticalExtensionFlag;
    default: return errSecNotTrusted;
    }
}
int cx_ts_anchors(const u8 **ders, u32 *lens, int max, u8 ***own);
int cx_ts_denied(const u8 *der, u32 n);
/* avalia e guarda o resultado (kSecTrustResult*) no estado */
double SecCertificateNotValidBefore(id_ cert);
double SecCertificateNotValidAfter(id_ cert);
static void trust_run(id_ trust, tstate_t *snap) {
    long n = trust ? CFArrayGetCount(trust) : 0;
    snap->result = kSecTrustResultRecoverableTrustFailure;
    snap->xerr = X_UNKNOWN_ISSUER;
    snap->msg[0] = 0;
    if (trust_verified(trust)) { snap->result = kSecTrustResultUnspecified; snap->xerr = 0; return; }
    if (n <= 0 || n > 10) { snap->result = kSecTrustResultInvalid; snap->xerr = X_PARSE; return; }
    /* políticas kSecPolicyApple* (SecPolicyCreateApple*, secpolicy_spi.c) exigem uma cadeia até as raízes da Apple e
     * marcadores de folha dela. O mOS não embute essas raízes (só as da Mozilla): nenhuma cadeia passa. */
    if (snap->policy == 4) {
        snap->xerr = X_UNTRUSTED_ROOT;
        cx_snprintf(snap->msg, sizeof snap->msg, "a política exige as raízes da Apple, que o mOS não tem");
        return;
    }
    const u8 *ders[10]; u32 lens[10];
    for (long i = 0; i < n; i++) {
        id_ c = CFArrayGetValueAtIndex(trust, i);
        if (!c || CFGetTypeID(c) != CFDataGetTypeID() || CFDataGetLength(c) < 4) { snap->result = kSecTrustResultInvalid; snap->xerr = X_PARSE; return; }
        ders[i] = CFDataGetBytePtr(c);
        lens[i] = (u32)CFDataGetLength(c);
    }
    const u8 *anc[64]; u32 alens[64];
    unsigned na = 0;
    if (snap->anchors) {
        long m = CFGetTypeID(snap->anchors) == CFArrayGetTypeID() ? CFArrayGetCount(snap->anchors) : 0;
        for (long i = 0; i < m && na < 64; i++) {
            id_ c = CFArrayGetValueAtIndex(snap->anchors, i);
            if (c && CFGetTypeID(c) == CFDataGetTypeID()) { anc[na] = CFDataGetBytePtr(c); alens[na] = (u32)CFDataGetLength(c); na++; }
        }
    }
    /* âncoras e negações do usuário/admin (SecTrustSettings), exceto com "só minhas âncoras" */
    u8 **own = 0;
    int nown = 0;
    if (!snap->anchors_only) {
        nown = cx_ts_anchors(anc + na, alens + na, (int)(64 - na), &own);
        na += (unsigned)nown;
    }
    for (long i = 0; i < n; i++)
        if (cx_ts_denied(ders[i], lens[i])) {
            for (int j = 0; j < nown; j++) free(own[j]);
            free(own);
            snap->result = kSecTrustResultDeny;
            snap->xerr = X_UNTRUSTED_ROOT;
            cx_snprintf(snap->msg, sizeof snap->msg, "certificado marcado como \"Nunca confiar\" nos ajustes de confiança");
            return;
        }
    long long at = snap->has_date ? (long long)(snap->date + 978307200.0) : -1;
    int e = cx_sectrust_eval(ders, lens, (unsigned)n, anc, alens, na, !snap->anchors_only, snap->policy,
                             snap->host[0] ? snap->host : 0, at, snap->msg, sizeof snap->msg);
    /* kSecTrustOptionAllowExpired / AllowExpiredRoot: confere de novo no maior notBefore da cadeia (o resto vale) */
    if ((e == X_EXPIRED || e == X_NOT_YET_VALID) && (snap->options & 9)) {
        double from = -1e300, to = 1e300;
        for (long i = 0; i < n; i++) {
            id_ c = CFArrayGetValueAtIndex(trust, i);
            double a = SecCertificateNotValidBefore(c), b = SecCertificateNotValidAfter(c);
            if (a > from) from = a;
            if (b < to) to = b;
        }
        if (from <= to)
            e = cx_sectrust_eval(ders, lens, (unsigned)n, anc, alens, na, !snap->anchors_only, snap->policy,
                                 snap->host[0] ? snap->host : 0, (long long)(from + 978307200.0) + 1, snap->msg, sizeof snap->msg);
    }
    for (int j = 0; j < nown; j++) free(own[j]);
    free(own);
    snap->xerr = e;
    snap->result = e == X_OK ? kSecTrustResultUnspecified
                 : e == X_PARSE || e == X_NO_MEM ? kSecTrustResultFatalTrustFailure : kSecTrustResultRecoverableTrustFailure;
}
static void trust_eval_cached(id_ trust, u32 *result, int *xerr, char *msg, size_t mn) {
    tstate_t snap;
    ts_lock();
    tstate_t *st = ts_get(trust, 1);
    snap = *st;
    if (snap.anchors) CFRetain(snap.anchors);
    ts_unlock();
    if (!snap.evaluated) trust_run(trust, &snap);
    if (snap.result != kSecTrustResultUnspecified && trust_excepted(trust)) { snap.result = kSecTrustResultProceed; snap.xerr = 0; }
    ts_lock();
    st = ts_get(trust, 1);
    st->evaluated = 1; st->result = snap.result; st->xerr = snap.xerr;
    memcpy(st->msg, snap.msg, sizeof st->msg);
    ts_unlock();
    if (snap.anchors) CFRelease(snap.anchors);
    if (result) *result = snap.result;
    if (xerr) *xerr = snap.xerr;
    if (msg && mn) { size_t i = 0; for (; i + 1 < mn && snap.msg[i]; i++) msg[i] = snap.msg[i]; msg[i] = 0; }
}
OSStatus SecTrustEvaluate(id_ trust, u32 *result) {
    if (!trust) return errSecParam;
    ts_lock(); ts_dirty(ts_get(trust, 1)); ts_unlock();
    trust_eval_cached(trust, result, 0, 0, 0);
    return errSecSuccess;
}
OSStatus SecTrustGetTrustResult(id_ trust, u32 *result) {
    if (!trust || !result) return errSecParam;
    ts_lock(); tstate_t *st = ts_get(trust, 0); int ev = st && st->evaluated; u32 r = ev ? st->result : 0; ts_unlock();
    *result = ev ? r : kSecTrustResultInvalid;
    return errSecSuccess;
}
extern const void *kCFErrorLocalizedDescriptionKey;
static id_ trust_error(int xerr, const char *msg) {
    id_ info = CFDictionaryCreateMutable(0, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    id_ m = str_n(msg && msg[0] ? msg : "certificado não confiável", strlen(msg && msg[0] ? msg : "certificado não confiável"));
    CFDictionarySetValue(info, K_(kCFErrorLocalizedDescriptionKey), m);
    CFRelease(m);
    id_ e = CFErrorCreate(0, K_(kCFErrorDomainOSStatus), xerr_status(xerr), info);
    CFRelease(info);
    return e;
}
Boolean SecTrustEvaluateWithError(id_ trust, id_ *err) {
    if (err) *err = 0;
    if (!trust) return 0;
    u32 result = 0;
    int xerr = 0;
    char msg[160];
    ts_lock(); ts_dirty(ts_get(trust, 1)); ts_unlock();
    trust_eval_cached(trust, &result, &xerr, msg, sizeof msg);
    int ok = result == kSecTrustResultUnspecified || result == kSecTrustResultProceed;
    if (!ok && err) *err = trust_error(xerr, msg);
    return (Boolean)ok;
}
extern const void *kSecTrustResultValue, *kSecTrustEvaluationDate, *kSecPropertyKeyType, *kSecPropertyKeyValue,
    *kSecPropertyTypeError;
id_ cx_num_i(long long v);
id_ SecTrustCopyResult(id_ trust) {
    if (!trust) return 0;
    u32 r = 0;
    SecTrustGetTrustResult(trust, &r);
    if (r == kSecTrustResultInvalid) trust_eval_cached(trust, &r, 0, 0, 0);
    id_ d = CFDictionaryCreateMutable(0, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
    id_ n = cx_num_i(r);
    CFDictionarySetValue(d, K_(kSecTrustResultValue), n);
    objc_release(n);
    id_ dt = CFDateCreate(0, CFAbsoluteTimeGetCurrent());
    CFDictionarySetValue(d, K_(kSecTrustEvaluationDate), dt);
    CFRelease(dt);
    return d;
}
id_ SecTrustCopyProperties(id_ trust) {
    if (!trust) return 0;
    u32 r = 0;
    char msg[160];
    trust_eval_cached(trust, &r, 0, msg, sizeof msg);
    id_ a = CFArrayCreateMutable(0, 0, &kCFTypeArrayCallBacks);
    if (r != kSecTrustResultUnspecified && r != kSecTrustResultProceed) {
        id_ d = CFDictionaryCreateMutable(0, 0, &kCFTypeDictionaryKeyCallBacks, &kCFTypeDictionaryValueCallBacks);
        id_ m = str_n(msg, strlen(msg));
        CFDictionarySetValue(d, K_(kSecPropertyKeyType), K_(kSecPropertyTypeError));
        CFDictionarySetValue(d, K_(kSecPropertyKeyValue), m);
        CFRelease(m);
        CFArrayAppendValue(a, d);
        CFRelease(d);
    }
    return a;
}
/* assíncrono: avalia na fila pedida e chama o bloco lá (como o trustd, mas sem processo à parte) */
void *_Block_copy(const void *b);
void _Block_release(const void *b);
void dispatch_async_f(void *queue, void *ctx, void (*fn)(void *));
typedef struct { void *isa; int flags, reserved; void *invoke; } blk_t;
typedef struct { id_ trust; void *block; int with_error; } async_t;
static void trust_async_run(void *p) {
    async_t *a = p;
    blk_t *b = a->block;
    if (a->with_error) {
        id_ err = 0;
        Boolean ok = SecTrustEvaluateWithError(a->trust, &err);
        ((void (*)(void *, id_, Boolean, id_))b->invoke)(b, a->trust, ok, err);
        if (err) CFRelease(err);
    } else {
        u32 r = 0;
        SecTrustEvaluate(a->trust, &r);
        ((void (*)(void *, id_, u32))b->invoke)(b, a->trust, r);
    }
    _Block_release(a->block);
    CFRelease(a->trust);
    free(a);
}
static OSStatus trust_async(id_ trust, void *queue, void *block, int with_error) {
    if (!trust || !queue || !block) return errSecParam;
    async_t *a = malloc(sizeof *a);
    if (!a) return errSecAllocate;
    a->trust = CFRetain(trust);
    a->block = _Block_copy(block);
    a->with_error = with_error;
    dispatch_async_f(queue, a, trust_async_run);
    return errSecSuccess;
}
OSStatus SecTrustEvaluateAsync(id_ trust, void *queue, void *block) { return trust_async(trust, queue, block, 0); }
OSStatus SecTrustEvaluateAsyncWithError(id_ trust, void *queue, void *block) { return trust_async(trust, queue, block, 1); }
id_ SecTrustCopyKey(id_ trust);
id_ SecTrustCopyPublicKey(id_ trust);

/* ================================================================ chaves, identidades, PKCS#12, transforms */
/* SecKey*: seckey.c (núcleo em seckey_core.inc) */
/* SecIdentityCreate: identidades só em memória (não vão para o arquivo), referência "mOS-identity:<n>" */
static kitem_t mem_ids[32];
static int nmem_ids;
static kitem_t *identity_from_ref(id_ ref) {
    const char *s = ref && CFGetTypeID(ref) == CFStringGetTypeID() ? utf8(ref) : 0;
    if (s && !memcmp(s, "mOS-identity:", 13)) {
        u32 k = 0;
        for (s += 13; *s >= '0' && *s <= '9'; s++) k = k * 10 + (u32)(*s - '0');
        return k < 32 && mem_ids[k].used ? &mem_ids[k] : 0;
    }
    kitem_t *it = item_from_ref(ref);
    return it && is_identity_class(it->cls) ? it : 0;
}
OSStatus SecIdentityCreateWithCertificate(void *kc, id_ cert, id_ *ident) {
    (void)kc;
    if (ident) *ident = 0;
    if (!cert || CFGetTypeID(cert) != CFDataGetTypeID()) return errSecParam;
    const u8 *b = CFDataGetBytePtr(cert);
    long n = CFDataGetLength(cert);
    if (!b || n < 2 || b[0] != 0x30) return errSecParam;
    lock(); load();
    kitem_t *found = 0;
    for (int i = 0; i < nitems; i++) {
        kitem_t *it = &items[i];
        if (!it->used || !is_identity_class(it->cls)) continue;
        if (it->dlen == (u32)n && it->data && !memcmp(it->data, b, (size_t)n)) { found = it; break; }
    }
    id_ ref = found ? item_ref(found) : 0;
    unlock();
    if (!found) return errSecItemNotFound;
    if (ident) *ident = ref;
    else if (ref) CFRelease(ref);
    return errSecSuccess;
}
OSStatus SecIdentityCopyCertificate(id_ ident, id_ *cert) {
    if (cert) *cert = 0;
    lock(); load();
    kitem_t *it = identity_from_ref(ident);
    id_ c = it && it->data && it->dlen ? cx_data_new(it->data, it->dlen) : 0;
    unlock();
    if (!it) return errSecParam;
    if (!c) return errSecItemNotFound;
    if (cert) *cert = c;
    else CFRelease(c);
    return errSecSuccess;
}
/* A chave privada são os bytes de kSecAttrGeneric (PKCS#1, PKCS#8, SEC1 ou X9.63); vira um SecKey de seckey.c. */
id_ cx_seckey_import(const u8 *der, u32 n, int priv);
#define errSecInvalidKeyRef (-67712)
OSStatus SecIdentityCopyPrivateKey(id_ ident, id_ *key) {
    if (key) *key = 0;
    lock(); load();
    kitem_t *it = identity_from_ref(ident);
    int has = it && it->f[F_GENA] && it->fl[F_GENA];
    u32 n = has ? it->fl[F_GENA] : 0;
    u8 *copy = has ? malloc(n) : 0;
    if (copy) memcpy(copy, it->f[F_GENA], n);
    unlock();
    if (!it) return errSecParam;
    if (!copy) return errSecItemNotFound;
    id_ k = cx_seckey_import(copy, n, 1);
    for (u32 i = 0; i < n; i++) copy[i] = 0;
    free(copy);
    if (!k) return errSecInvalidKeyRef;
    if (key) *key = k;
    else objc_release(k);
    return errSecSuccess;
}
OSStatus SecIdentityCopyPreference(id_ name, u32 usage, id_ issuers, id_ *ident);
id_ SecIdentityCopyPreferred(id_ name, id_ usage, id_ names) {
    (void)usage;
    id_ r = 0;
    return SecIdentityCopyPreference(name, 0, names, &r) == errSecSuccess ? r : 0;
}
/* SecPKCS12Import, SecItemImport e SecItemExport: seccert.c */
/* SecTransform (Encode/Decode, Digest, Sign/Verify, Encrypt/Decrypt, grupos) e chaves simétricas: sectransform.c */

/* ================================================================ sec_protocol (Network.framework)
 * O SecureTransport (SSL*) e as raízes do sistema (SecTrustSettingsCopy*) estão em securetransport.c. */
/* sec_trust_copy_ref, sec_protocol_options_* e sec_protocol_metadata_*: nwnet.c, com o Network.framework (Patricia) */

/* ================================================================ Authorization (sem elevação de privilégio) */
OSStatus AuthorizationCreate(const void *rights, const void *env, u32 flags, void **auth) {
    (void)env; (void)flags;
    if (auth) *auth = calloc(1, 16);                  /* referência opaca */
    /* pedir direitos já na criação (kAuthorizationFlagExtendRights com itens) é negado */
    if (rights && *(const u32 *)rights && (flags & 2)) return errAuthorizationDenied;
    return errAuthorizationSuccess;
}
OSStatus AuthorizationFree(void *auth, u32 flags) { (void)flags; free(auth); return errAuthorizationSuccess; }
OSStatus AuthorizationCopyRights(void *auth, const void *rights, const void *env, u32 flags, void **out) {
    (void)auth; (void)rights; (void)env; (void)flags;
    if (out) *out = 0;
    return errAuthorizationDenied;
}

/* ================================================================ mensagens de erro */
id_ SecCopyErrorMessageString(OSStatus st, void *reserved) {
    (void)reserved;
    const char *m;
    switch (st) {
    case errSecSuccess: m = "No error."; break;
    case errSecUnimplemented: m = "Function or operation not implemented."; break;
    case errSecParam: m = "One or more parameters passed to a function were not valid."; break;
    case errSecAllocate: m = "Failed to allocate memory."; break;
    case errSecNotAvailable: m = "No keychain is available."; break;
    case errSecDuplicateItem: m = "The specified item already exists in the keychain."; break;
    case errSecItemNotFound: m = "The specified item could not be found in the keychain."; break;
    case errSecNoTrustSettings: m = "No Trust Settings were found."; break;
    case errSecInteractionNotAllowed: m = "User interaction is not allowed."; break;
    case errSecCSUnsigned: m = "code object is not signed at all"; break;
    case errAuthorizationDenied: m = "The authorization was denied."; break;
    default: {
        char b[48];
        int n = cx_snprintf(b, sizeof b, "OSStatus %d", st);
        return str_n(b, (u64)n);
    }
    }
    return str_n(m, strlen(m));
}

/* ================================================================ API antiga (CDSA) de confiança, certificado,
 * política e identidade. Os tipos CSSM_* seguem os cabeçalhos públicos do macOS (cssmtype.h, cssmapple.h). */
typedef struct { size_t Length; u8 *Data; } cssm_data_t;
#define errSecPolicyNotFound (-25241)
#define CSSMERR_TP_NOT_TRUSTED (-2147409622)
#define CSSMERR_TP_CERT_EXPIRED (-2147409654)
#define CSSMERR_TP_CERT_NOT_VALID_YET (-2147409653)
#define CSSMERR_TP_INVALID_ANCHOR_CERT (-2147409646)
#define CSSMERR_TP_INVALID_CERTIFICATE (-2147409643)
#define CSSMERR_TP_VERIFICATION_FAILURE (-2147409847)
#define CSSMERR_APPLETP_HOSTNAME_MISMATCH (-2147408896)
#define CSSMERR_APPLETP_INVALID_EXTENDED_KEY_USAGE (-2147408889)

/* SecTrustGetResult: resultado, cadeia e um CSSM_TP_APPLE_EVIDENCE_INFO por certificado (vale até a confiança
 * ser liberada ou avaliada de novo) */
typedef struct { u32 StatusBits, NumStatusCodes; int *StatusCodes; u32 Index; long DlDb[2]; void *UniqueRecord; } evidence_t;
OSStatus SecTrustGetResult(id_ trust, u32 *result, id_ *chain, void **status) {
    if (!trust) return errSecParam;
    if (chain) *chain = 0;
    if (status) *status = 0;
    u32 r = 0;
    int xerr = 0;
    char msg[160];
    trust_eval_cached(trust, &r, &xerr, msg, sizeof msg);
    if (result) *result = r;
    long n = CFArrayGetCount(trust);
    if (chain) *chain = SecTrustCopyCertificateChain(trust);
    if (status) {
        evidence_t *ev = calloc((size_t)(n ? n : 1), sizeof *ev);
        if (!ev) return errSecAllocate;
        for (long i = 0; i < n; i++) {
            ev[i].StatusBits = 0x4;                                  /* CSSM_CERT_STATUS_IS_IN_INPUT_CERTS */
            ev[i].Index = (u32)i;
            if (i == n - 1 && (r == kSecTrustResultUnspecified || r == kSecTrustResultProceed)) ev[i].StatusBits |= 0x8 | 0x10;
            if (xerr == X_EXPIRED) ev[i].StatusBits |= 0x1;
            if (xerr == X_NOT_YET_VALID) ev[i].StatusBits |= 0x2;
        }
        ts_lock();
        tstate_t *st = ts_get(trust, 1);
        free(st->evidence);
        st->evidence = ev;
        ts_unlock();
        *status = ev;
    }
    return errSecSuccess;
}
OSStatus SecTrustGetCssmResultCode(id_ trust, int *code) {
    if (!trust || !code) return errSecParam;
    u32 r = 0;
    int xerr = 0;
    trust_eval_cached(trust, &r, &xerr, 0, 0);
    *code = r == kSecTrustResultUnspecified || r == kSecTrustResultProceed ? 0
          : xerr == X_EXPIRED ? CSSMERR_TP_CERT_EXPIRED : xerr == X_NOT_YET_VALID ? CSSMERR_TP_CERT_NOT_VALID_YET
          : xerr == X_NAME ? CSSMERR_APPLETP_HOSTNAME_MISMATCH : xerr == X_KEY_USAGE ? CSSMERR_APPLETP_INVALID_EXTENDED_KEY_USAGE
          : xerr == X_UNTRUSTED_ROOT || xerr == X_SELF_SIGNED ? CSSMERR_TP_INVALID_ANCHOR_CERT
          : xerr == X_PARSE ? CSSMERR_TP_INVALID_CERTIFICATE : xerr == X_BAD_SIG ? CSSMERR_TP_VERIFICATION_FAILURE
          : CSSMERR_TP_NOT_TRUSTED;
    return errSecSuccess;
}
/* kSecTrustOption*: AllowExpired (1) e AllowExpiredRoot (8) mudam a avaliação; os outros são aceitos */
OSStatus SecTrustSetOptions(id_ trust, u32 options) {
    if (!trust) return errSecParam;
    ts_lock(); tstate_t *st = ts_get(trust, 1); st->options = options; ts_dirty(st); ts_unlock();
    return errSecSuccess;
}
/* CSSM_TP_ACTION_DEFAULT com CSSM_APPLE_TP_ACTION_DATA {Version, ActionFlags}: ALLOW_EXPIRED 1, ALLOW_EXPIRED_ROOT 8 */
OSStatus SecTrustSetParameters(id_ trust, u32 action, id_ data) {
    if (!trust) return errSecParam;
    u32 flags = 0;
    if (action == 0 && data && CFGetTypeID(data) == CFDataGetTypeID() && CFDataGetLength(data) >= 8) memcpy(&flags, CFDataGetBytePtr(data) + 4, 4);
    return SecTrustSetOptions(trust, flags & 9);
}
OSStatus SecTrustSetKeychains(id_ trust, id_ kcs) {
    if (!trust) return errSecParam;
    ts_lock(); tstate_t *st = ts_get(trust, 1);
    if (st->keychains) CFRelease(st->keychains);
    st->keychains = kcs ? CFRetain(kcs) : 0;
    ts_unlock();
    return errSecSuccess;
}

/* ---- certificado: o SecCertificateRef é o CFData do DER, então CSSM_DATA aponta para os bytes dele */
OSStatus SecCertificateGetData(id_ cert, cssm_data_t *data) {
    if (!cert || !data || CFGetTypeID(cert) != CFDataGetTypeID()) return errSecParam;
    data->Length = (size_t)CFDataGetLength(cert);
    data->Data = (u8 *)CFDataGetBytePtr(cert);
    return errSecSuccess;
}
/* type = CSSM_CERT_X_509v1..v3 (1..3), encoding = CSSM_CERT_ENCODING_BER/DER (1/3) */
OSStatus SecCertificateCreateFromData(const cssm_data_t *data, u32 type, u32 encoding, id_ *cert) {
    if (!data || !cert || !data->Data) return errSecParam;
    *cert = 0;
    if (type > 3 || (encoding != 1 && encoding != 3 && encoding != 0)) return errSecUnimplemented;
    id_ d = cx_data_new(data->Data, data->Length);
    *cert = SecCertificateCreateWithData(0, d);
    CFRelease(d);
    return *cert ? errSecSuccess : errSecParam;
}
/* conteúdo do nome sem o SEQUENCE de fora (o "normalized content" da API) */
id_ SecCertificateCopyNormalizedIssuerSequence(id_ cert);
id_ SecCertificateCopyNormalizedSubjectSequence(id_ cert);
static id_ der_inner(id_ seq) {
    if (!seq) return 0;
    const u8 *b = CFDataGetBytePtr(seq);
    long n = CFDataGetLength(seq), h = 2;
    if (n < 2 || b[0] != 0x30) { CFRelease(seq); return 0; }
    if (b[1] & 0x80) h = 2 + (b[1] & 0x7f);
    id_ r = h <= n ? cx_data_new(b + h, (u64)(n - h)) : 0;
    CFRelease(seq);
    return r;
}
id_ SecCertificateCopyNormalizedIssuerContent(id_ cert, id_ *err) { if (err) *err = 0; return der_inner(SecCertificateCopyNormalizedIssuerSequence(cert)); }
id_ SecCertificateCopyNormalizedSubjectContent(id_ cert, id_ *err) { if (err) *err = 0; return der_inner(SecCertificateCopyNormalizedSubjectSequence(cert)); }

/* SecCertificateGetSubject: CSSM_X509_NAME { RDNs { pares { CSSM_OID tipo, u8 valueType (tag ASN.1), CSSM_DATA } } }.
 * A estrutura aponta para dentro de uma cópia do DER e vale enquanto o certificado viver (até 32 nomes em uso). */
typedef struct { cssm_data_t type; u8 valueType; cssm_data_t value; } x509_pair_t;
typedef struct { u32 n; x509_pair_t *pairs; } x509_rdn_t;
typedef struct { u32 n; x509_rdn_t *rdns; } x509_name_t;
static struct { id_ cert; x509_name_t *name; } g_names[32];
static int der_hdr(const u8 *b, long n, long *hl, long *len) {
    if (n < 2) return -1;
    long l = b[1], h = 2;
    if (l & 0x80) {
        int k = (int)(l & 0x7f);
        if (k < 1 || k > 3 || n < 2 + k) return -1;
        l = 0;
        for (int i = 0; i < k; i++) l = l << 8 | b[2 + i];
        h = 2 + k;
    }
    if (h + l > n) return -1;
    *hl = h; *len = l;
    return 0;
}
static x509_name_t *parse_name(const u8 *b, long n) {
    long hl, len;
    if (der_hdr(b, n, &hl, &len) || b[0] != 0x30) return 0;
    const u8 *p = b + hl, *e = p + len;
    u32 nr = 0, np = 0;
    for (const u8 *q = p; q < e;) {                         /* conta RDNs (SET) e pares (SEQUENCE) */
        long h2, l2;
        if (der_hdr(q, e - q, &h2, &l2) || q[0] != 0x31) return 0;
        nr++;
        for (const u8 *r = q + h2; r < q + h2 + l2;) { long h3, l3; if (der_hdr(r, q + h2 + l2 - r, &h3, &l3)) return 0; np++; r += h3 + l3; }
        q += h2 + l2;
    }
    size_t sz = sizeof(x509_name_t) + nr * sizeof(x509_rdn_t) + np * sizeof(x509_pair_t) + (size_t)n;
    u8 *m = calloc(1, sz);
    if (!m) return 0;
    x509_name_t *nm = (x509_name_t *)m;
    nm->rdns = (x509_rdn_t *)(nm + 1);
    x509_pair_t *pr = (x509_pair_t *)(nm->rdns + nr);
    u8 *copy = (u8 *)(pr + np);
    memcpy(copy, b, (size_t)n);
    p = copy + hl; e = p + len;
    for (const u8 *q = p; q < e;) {
        long h2, l2;
        der_hdr(q, e - q, &h2, &l2);
        x509_rdn_t *rd = &nm->rdns[nm->n++];
        rd->pairs = pr;
        for (const u8 *r = q + h2; r < q + h2 + l2;) {
            long h3, l3, h4, l4, h5, l5;
            der_hdr(r, q + h2 + l2 - r, &h3, &l3);
            const u8 *x = r + h3;                           /* SEQUENCE { OID, valor } */
            if (!der_hdr(x, l3, &h4, &l4) && x[0] == 0x06 && !der_hdr(x + h4 + l4, l3 - h4 - l4, &h5, &l5)) {
                pr->type.Data = (u8 *)x + h4; pr->type.Length = (size_t)l4;
                pr->valueType = x[h4 + l4];
                pr->value.Data = (u8 *)x + h4 + l4 + h5; pr->value.Length = (size_t)l5;
                pr++; rd->n++;
            }
            r += h3 + l3;
        }
        q += h2 + l2;
    }
    return nm;
}
OSStatus SecCertificateGetSubject(id_ cert, const void **name) {
    if (!cert || !name) return errSecParam;
    *name = 0;
    for (int i = 0; i < 32; i++) if (g_names[i].cert == cert && g_names[i].name) { *name = g_names[i].name; return errSecSuccess; }
    id_ seq = SecCertificateCopyNormalizedSubjectSequence(cert);
    if (!seq) return errSecParam;
    x509_name_t *nm = parse_name(CFDataGetBytePtr(seq), CFDataGetLength(seq));
    CFRelease(seq);
    if (!nm) return errSecDecode;
    static int rr;
    int k = rr++ % 32;
    free(g_names[k].name);
    g_names[k].cert = cert; g_names[k].name = nm;
    *name = nm;
    return errSecSuccess;
}
/* o mesmo CSSM_X509_NAME para o emissor (cache próprio: o do sujeito é indexado só pelo certificado) */
static struct { id_ cert; x509_name_t *name; } g_issuers[32];
OSStatus SecCertificateGetIssuer(id_ cert, const void **issuer) {
    if (!cert || !issuer) return errSecParam;
    *issuer = 0;
    for (int i = 0; i < 32; i++) if (g_issuers[i].cert == cert && g_issuers[i].name) { *issuer = g_issuers[i].name; return errSecSuccess; }
    id_ seq = SecCertificateCopyNormalizedIssuerSequence(cert);
    if (!seq) return errSecParam;
    x509_name_t *nm = parse_name(CFDataGetBytePtr(seq), CFDataGetLength(seq));
    CFRelease(seq);
    if (!nm) return errSecDecode;
    static int rr;
    int k = rr++ % 32;
    free(g_issuers[k].name);
    g_issuers[k].cert = cert; g_issuers[k].name = nm;
    *issuer = nm;
    return errSecSuccess;
}
/* CSSM_X509_ALGORITHM_IDENTIFIER { CSSM_OID algorithm; CSSM_DATA parameters } do signatureAlgorithm do certificado,
 * apontando para uma cópia dos bytes que vive enquanto o certificado viver (até 32 em uso) */
typedef struct { cssm_data_t algorithm, parameters; } x509_algid_t;
static struct { id_ cert; x509_algid_t *a; } g_algids[32];
OSStatus SecCertificateGetAlgorithmID(id_ cert, const void **algid) {
    if (!cert || !algid || CFGetTypeID(cert) != CFDataGetTypeID()) return errSecParam;
    *algid = 0;
    for (int i = 0; i < 32; i++) if (g_algids[i].cert == cert && g_algids[i].a) { *algid = g_algids[i].a; return errSecSuccess; }
    const u8 *b = CFDataGetBytePtr(cert);
    long n = CFDataGetLength(cert), hl, len, h2, l2, h3, l3, h4, l4;
    if (der_hdr(b, n, &hl, &len) || b[0] != 0x30) return errSecDecode;
    const u8 *p = b + hl, *e = p + len;
    if (der_hdr(p, e - p, &h2, &l2)) return errSecDecode;            /* tbsCertificate */
    p += h2 + l2;
    if (p >= e || der_hdr(p, e - p, &h3, &l3) || p[0] != 0x30) return errSecDecode;   /* signatureAlgorithm */
    const u8 *q = p + h3, *qe = q + l3;
    if (der_hdr(q, qe - q, &h4, &l4) || q[0] != 0x06) return errSecDecode;
    u8 *m = calloc(1, sizeof(x509_algid_t) + (size_t)l3);
    if (!m) return errSecAllocate;
    x509_algid_t *a = (x509_algid_t *)m;
    u8 *copy = m + sizeof *a;
    memcpy(copy, q, (size_t)l3);
    a->algorithm.Data = copy + h4; a->algorithm.Length = (size_t)l4;
    if (h4 + l4 < l3) { a->parameters.Data = copy + h4 + l4; a->parameters.Length = (size_t)(l3 - h4 - l4); }
    static int rr;
    int k = rr++ % 32;
    free(g_algids[k].a);
    g_algids[k].cert = cert; g_algids[k].a = a;
    *algid = a;
    return errSecSuccess;
}
/* CSSM_CERT_X_509v1..v3 = 1..3, pelo campo version do TBS (ausente = v1) */
OSStatus SecCertificateGetType(id_ cert, u32 *type) {
    if (!cert || !type || CFGetTypeID(cert) != CFDataGetTypeID()) return errSecParam;
    const u8 *b = CFDataGetBytePtr(cert);
    long n = CFDataGetLength(cert), hl, len, h2, l2, h3, l3, h4, l4;
    if (der_hdr(b, n, &hl, &len) || b[0] != 0x30) return errSecDecode;
    const u8 *p = b + hl;
    if (der_hdr(p, len, &h2, &l2) || p[0] != 0x30) return errSecDecode;
    const u8 *t = p + h2;
    *type = 1;
    if (l2 > 0 && t[0] == 0xa0 && !der_hdr(t, l2, &h3, &l3) && !der_hdr(t + h3, l3, &h4, &l4) && t[h3] == 0x02 && l4 == 1)
        *type = (u32)t[h3 + h4] + 1;
    return *type >= 1 && *type <= 3 ? errSecSuccess : errSecDecode;
}

/* ---- identidades: em memória (SecIdentityCreate) e preferidas por nome (itens genp "mOS-pref:<nome>") */
id_ SecIdentityCreate(void *alloc, id_ cert, id_ key) {
    (void)alloc;
    if (!cert || !key || CFGetTypeID(cert) != CFDataGetTypeID()) return 0;
    id_ kd = SecKeyCopyExternalRepresentation(key, 0);
    if (!kd) return 0;
    lock();
    int k = nmem_ids < 32 ? nmem_ids++ : -1;
    for (int i = 0; k < 0 && i < 32; i++) if (!mem_ids[i].used) k = i;
    if (k < 0) { unlock(); CFRelease(kd); return 0; }
    kitem_t *it = &mem_ids[k];
    free_item(it);
    memset(it, 0, sizeof *it);
    it->used = 1;
    memcpy(it->cls, "idnt", 5);
    set_data(it, CFDataGetBytePtr(cert), (u32)CFDataGetLength(cert));
    set_field(it, F_GENA, CFDataGetBytePtr(kd), (u32)CFDataGetLength(kd));
    unlock();
    CFRelease(kd);
    char b[32];
    int n = cx_snprintf(b, sizeof b, "mOS-identity:%d", k);
    return str_n(b, (u64)n);
}
static OSStatus pref_set(id_ cert, id_ name) {
    if (!cert || !name) return errSecParam;
    const char *nm = utf8(name);
    char svc[300];
    int sl = cx_snprintf(svc, sizeof svc, "mOS-pref:%s", nm ? nm : "");
    query_t x;
    q_from_c(&x, "genp", svc, (u32)sl, "cert", 4, F_SVCE);
    lock(); load();
    for (int i = 0; i < nitems; i++) if (matches(&items[i], &x)) free_item(&items[i]);
    kitem_t *it = new_item();
    OSStatus st = errSecAllocate;
    if (it) {
        memcpy(it->cls, "genp", 5);
        it->id = next_id++;
        it->cdat = it->mdat = CFAbsoluteTimeGetCurrent();
        set_field(it, F_SVCE, (const u8 *)svc, (u32)sl);
        set_field(it, F_ACCT, (const u8 *)"cert", 4);
        set_field(it, F_INVI, (const u8 *)"1", 1);
        set_data(it, CFDataGetBytePtr(cert), (u32)CFDataGetLength(cert));
        st = save();
        if (st != errSecSuccess) { free_item(it); nitems--; }
    }
    unlock();
    q_free(&x);
    return st;
}
OSStatus SecCertificateSetPreferred(id_ cert, id_ name, id_ usage) { (void)usage; return pref_set(cert, name); }
OSStatus SecIdentitySetPreferred(id_ ident, id_ name, id_ usage) {
    (void)usage;
    id_ cert = 0;
    OSStatus st = SecIdentityCopyCertificate(ident, &cert);
    if (st) return st;
    st = pref_set(cert, name);
    CFRelease(cert);
    return st;
}
OSStatus SecIdentityCopyPreference(id_ name, u32 usage, id_ issuers, id_ *ident) {
    (void)usage; (void)issuers;
    if (!name || !ident) return errSecParam;
    *ident = 0;
    const char *nm = utf8(name);
    char svc[300];
    int sl = cx_snprintf(svc, sizeof svc, "mOS-pref:%s", nm ? nm : "");
    u32 dl = 0;
    void *der = 0;
    OSStatus st = find_password("genp", F_SVCE, svc, (u32)sl, "cert", 4, &dl, &der, 0);
    if (st) return st;
    id_ c = cx_data_new(der, dl);
    free(der);
    st = SecIdentityCreateWithCertificate(0, c, ident);
    CFRelease(c);
    return st;
}

/* ---- SecPolicySearch: acha a política pelo OID CDSA (X.509 básica, SSL, revogação CRL/OCSP) */
typedef struct { size_t Length; const u8 *Data; } cssm_oid_c;
extern const cssm_oid_t CSSMOID_APPLE_X509_BASIC, CSSMOID_APPLE_TP_SSL, CSSMOID_APPLE_TP_REVOCATION_CRL,
    CSSMOID_APPLE_TP_REVOCATION_OCSP;
static int oid_is(const cssm_oid_c *o, const cssm_oid_t *ref) { return o && o->Length == ref->Length && !memcmp(o->Data, ref->Data, o->Length); }
OSStatus SecPolicySearchCreate(u32 certType, const void *oid, const void *value, id_ *search) {
    (void)certType; (void)value;
    if (!search || !oid) return errSecParam;
    *search = 0;
    const cssm_oid_c *o = oid;
    const char *kind = oid_is(o, &CSSMOID_APPLE_X509_BASIC) ? "x509" : oid_is(o, &CSSMOID_APPLE_TP_SSL) ? "ssl"
                     : oid_is(o, &CSSMOID_APPLE_TP_REVOCATION_CRL) || oid_is(o, &CSSMOID_APPLE_TP_REVOCATION_OCSP) ? "rev" : 0;
    if (!kind) return errSecPolicyNotFound;
    id_ s = CFArrayCreateMutable(0, 0, &kCFTypeArrayCallBacks);
    id_ p = policy_new(kind, 0);
    CFArrayAppendValue(s, p);
    CFRelease(p);
    *search = s;
    return errSecSuccess;
}
/* a busca é um CFMutableArray: cada CopyNext tira a próxima política */
void CFArrayRemoveValueAtIndex(id_ a, long i);
OSStatus SecPolicySearchCopyNext(id_ search, id_ *policy) {
    if (!search || !policy) return errSecParam;
    *policy = 0;
    if (CFGetTypeID(search) != CFArrayGetTypeID() || !CFArrayGetCount(search)) return errSecPolicyNotFound;
    *policy = CFRetain(CFArrayGetValueAtIndex(search, 0));
    CFArrayRemoveValueAtIndex(search, 0);
    return errSecSuccess;
}
/* SSL: CSSM_APPLE_TP_SSL_OPTIONS {u32 Version, ServerNameLen; const char *ServerName; u32 Flags} troca o servidor */
OSStatus SecPolicySetValue(id_ policy, const cssm_data_t *value) {
    char host[256];
    int k = policy_kind(policy, host, sizeof host);
    if (k < 0 || !value) return errSecParam;
    if (k != 1 && k != 2) return errSecSuccess;              /* X.509 básica e revogação não têm valor */
    if (value->Length < 16 || !value->Data) return errSecParam;
    u32 ver, nl;
    const char *nm;
    memcpy(&ver, value->Data, 4); memcpy(&nl, value->Data + 4, 4); memcpy(&nm, value->Data + 8, sizeof nm);
    int slot = -1;
    for (int i = 0; i < 32 && slot < 0; i++) if (g_pol_host[i].p == policy) slot = i;
    for (int i = 0; i < 32 && slot < 0; i++) if (!g_pol_host[i].p) slot = i;
    if (slot < 0) return errSecAllocate;
    if (nl && nm[nl - 1] == 0) nl--;
    if (nl >= sizeof g_pol_host[0].host) return errSecParam;
    memcpy(g_pol_host[slot].host, nm ? nm : "", nl);
    g_pol_host[slot].host[nl] = 0;
    g_pol_host[slot].p = policy;
    return errSecSuccess;
}
/* troca o nome do servidor de uma política SSL pelo dicionário (kSecPolicyName); os outros tipos não têm propriedades
 * que mudem */
OSStatus SecPolicySetProperties(id_ policy, id_ props) {
    char host[256];
    int k = policy_kind(policy, host, sizeof host);
    if (k < 0 || !props) return errSecParam;
    id_ name = CFDictionaryGetValue(props, K_(kSecPolicyName));
    if (!name || (k != 1 && k != 2)) return errSecSuccess;
    const char *nm = utf8(name);
    size_t nl = nm ? strlen(nm) : 0;
    if (nl >= sizeof g_pol_host[0].host) return errSecParam;
    int slot = -1;
    for (int i = 0; i < 32 && slot < 0; i++) if (g_pol_host[i].p == policy) slot = i;
    for (int i = 0; i < 32 && slot < 0; i++) if (!g_pol_host[i].p) slot = i;
    if (slot < 0) return errSecAllocate;
    if (nl) memcpy(g_pol_host[slot].host, nm, nl);
    g_pol_host[slot].host[nl] = 0;
    g_pol_host[slot].p = policy;
    return errSecSuccess;
}
/* pelo identificador kSecPolicyApple*; os tipos que o mOS não avalia (S/MIME, code signing...) dão NULL, como um OID
 * desconhecido no macOS */
id_ SecPolicyCreateWithOID(id_ oid) {
    if (!oid || CFGetTypeID(oid) != CFStringGetTypeID()) return 0;
    if (CFEqual(oid, K_(kSecPolicyAppleSSL)) || CFEqual(oid, K_(kSecPolicyAppleRevocation)) || CFEqual(oid, K_(kSecPolicyAppleX509Basic)))
        return SecPolicyCreateWithProperties(oid, 0);
    return 0;
}
/* o OID CDSA da política (aponta para as constantes CSSMOID_*, que vivem o programa todo) */
OSStatus SecPolicyGetOID(id_ policy, cssm_data_t *oid) {
    int k = policy_kind(policy, 0, 0);
    if (k < 0 || !oid) return errSecParam;
    if (k == 4) { oid->Length = 0; oid->Data = 0; return errSecUnimplemented; }   /* OIDs Apple novos: sem OID CDSA */
    const cssm_oid_t *o = k == 1 || k == 2 ? &CSSMOID_APPLE_TP_SSL : k == 3 ? &CSSMOID_APPLE_TP_REVOCATION_CRL : &CSSMOID_APPLE_X509_BASIC;
    oid->Length = o->Length;
    oid->Data = (u8 *)o->Data;
    return errSecSuccess;
}
/* o valor CDSA: CSSM_APPLE_TP_SSL_OPTIONS {Version, ServerNameLen, ServerName, Flags} para SSL; vazio para as outras.
 * A estrutura fica numa tabela (até 32 políticas) e vale até a próxima consulta da mesma política. */
typedef struct { u32 Version, ServerNameLen; const char *ServerName; u32 Flags; } tp_ssl_opts_t;
static struct { id_ p; tp_ssl_opts_t o; char host[256]; } g_pol_val[32];
OSStatus SecPolicyGetValue(id_ policy, cssm_data_t *value) {
    char host[256];
    int k = policy_kind(policy, host, sizeof host);
    if (k < 0 || !value) return errSecParam;
    value->Length = 0; value->Data = 0;
    if (k != 1 && k != 2) return errSecSuccess;
    int slot = -1;
    for (int i = 0; i < 32 && slot < 0; i++) if (g_pol_val[i].p == policy) slot = i;
    static int rr;
    if (slot < 0) slot = rr++ % 32;
    size_t nl = strlen(host);
    memcpy(g_pol_val[slot].host, host, nl + 1);
    g_pol_val[slot].p = policy;
    g_pol_val[slot].o.Version = 0;                                       /* CSSM_APPLE_TP_SSL_OPTS_VERSION */
    g_pol_val[slot].o.ServerNameLen = nl ? (u32)nl + 1 : 0;
    g_pol_val[slot].o.ServerName = nl ? g_pol_val[slot].host : 0;
    g_pol_val[slot].o.Flags = k == 2 ? 1 : 0;                           /* CSSM_APPLE_TP_SSL_CLIENT */
    value->Data = (u8 *)&g_pol_val[slot].o;
    value->Length = sizeof g_pol_val[slot].o;
    return errSecSuccess;
}
/* a busca de políticas é um CFMutableArray (SecPolicySearchCreate) */
u64 SecPolicySearchGetTypeID(void) { return CFArrayGetTypeID(); }
/* não há módulo TP do CDSA no mOS (a avaliação é a de SecTrustEvaluateWithError): sem handle a entregar */
OSStatus SecPolicyGetTPHandle(id_ policy, long *tp) {
    if (tp) *tp = 0;
    return policy_kind(policy, 0, 0) < 0 || !tp ? errSecParam : errSecUnimplemented;
}
OSStatus SecTrustGetTPHandle(id_ trust, long *tp) {
    if (tp) *tp = 0;
    return !trust || !tp ? errSecParam : errSecUnimplemented;
}
/* CSSM_TP_VERIFY_CONTEXT_RESULT só existe com o TP do CDSA; o resultado está em SecTrustGetTrustResult/CopyResult */
OSStatus SecTrustGetCssmResult(id_ trust, void **result) {
    if (result) *result = 0;
    return !trust || !result ? errSecParam : errSecUnimplemented;
}

/* ---- assinatura de código: os objetos SecCode/SecStaticCode são CFString (ver acima) */
u64 SecCodeGetTypeID(void) { return CFStringGetTypeID(); }
u64 SecStaticCodeGetTypeID(void) { return CFStringGetTypeID(); }
OSStatus SecStaticCodeCreateWithPathAndAttributes(id_ url, u32 flags, id_ attrs, id_ *st) { (void)attrs; return SecStaticCodeCreateWithPath(url, flags, st); }
OSStatus SecCodeCreateWithXPCMessage(id_ msg, u32 flags, id_ *code) {
    (void)flags;
    if (!msg || !code) return errSecParam;
    *code = str_n("mOS-code:guest", 14);
    return errSecSuccess;
}
/* o requisito contra a assinatura do processo (sem os recursos, como a validação dinâmica do macOS): satisfeito = 0,
 * não satisfeito = errSecCSReqFailed, texto ruim = errSecCSReqInvalid, sem assinatura = errSecCSUnsigned */
OSStatus SecTaskValidateForRequirement(id_ task, id_ req) {
    id_ code = sc_task_code(task);
    if (!code) return errSecCSUnsigned;
    OSStatus r = sc_validate(code, req, kSecCSDoNotValidateResources, 0);
    CFRelease(code);
    return r;
}

/* ---- objetos sec_* do Network.framework: são os próprios SecIdentity/SecCertificate retidos */
void *sec_identity_create(id_ ident) { return ident ? (void *)CFRetain(ident) : 0; }
void *sec_identity_copy_ref(void *si) { return si ? (void *)CFRetain(si) : 0; }
void *sec_certificate_create(id_ cert) { return cert ? (void *)CFRetain(cert) : 0; }
void *sec_certificate_copy_ref(void *sc) { return sc ? (void *)CFRetain(sc) : 0; }
void *sec_retain(void *o) { return o ? (void *)CFRetain(o) : 0; }
void sec_release(void *o) { if (o) CFRelease(o); }

/* ================================================================ Authorization: forma externa, informações */
/* AuthorizationExternalForm = 32 bytes. O mOS não concede direitos (pedir = errAuthorizationDenied), então a referência
 * reconstruída em outro processo é equivalente à original: uma autorização vazia. */
#define errAuthorizationInvalidRef (-60002)
#define errAuthorizationInvalidPointer (-60004)
#define errAuthorizationExternalizeNotAllowed (-60009)
#define errAuthorizationInternalizeNotAllowed (-60010)
static const u8 AUTH_MAGIC[8] = {'m', 'O', 'S', 'a', 'u', 't', 'h', 1};
OSStatus AuthorizationMakeExternalForm(void *auth, void *ext) {
    if (!auth) return errAuthorizationInvalidRef;
    if (!ext) return errAuthorizationInvalidPointer;
    u8 *e = ext;
    memcpy(e, AUTH_MAGIC, 8);
    memcpy(e + 8, auth, 16);                                  /* o conteúdo opaco da referência */
    for (int i = 24; i < 32; i++) e[i] = 0;
    return errAuthorizationSuccess;
}
OSStatus AuthorizationCreateFromExternalForm(const void *ext, void **auth) {
    if (!ext || !auth) return errAuthorizationInvalidPointer;
    *auth = 0;
    if (memcmp(ext, AUTH_MAGIC, 8)) return errAuthorizationInvalidRef;
    void *a = calloc(1, 16);
    if (!a) return errSecAllocate;
    memcpy(a, (const u8 *)ext + 8, 16);
    *auth = a;
    return errAuthorizationSuccess;
}
/* AuthorizationItemSet {u32 count; AuthorizationItem *items}: sem direitos concedidos, o conjunto vem vazio */
typedef struct { const char *name; size_t valueLength; void *value; u32 flags; } auth_item_t;
typedef struct { u32 count; auth_item_t *items; } auth_set_t;
OSStatus AuthorizationCopyInfo(void *auth, const char *tag, auth_set_t **info) {
    (void)tag;
    if (!auth) return errAuthorizationInvalidRef;
    if (!info) return errAuthorizationInvalidPointer;
    *info = calloc(1, sizeof **info);
    return *info ? errAuthorizationSuccess : errSecAllocate;
}
OSStatus AuthorizationFreeItemSet(auth_set_t *set) {
    if (!set) return errAuthorizationInvalidPointer;
    for (u32 i = 0; i < set->count; i++) free(set->items[i].value);
    free(set->items);
    free(set);
    return errAuthorizationSuccess;
}
/* mudar o banco de direitos exige administrador, que o mOS não concede a apps */
OSStatus AuthorizationRightRemove(void *auth, const char *right) {
    if (!auth) return errAuthorizationInvalidRef;
    if (!right) return errAuthorizationInvalidPointer;
    return errAuthorizationDenied;
}
/* o bloco recebe (OSStatus, AuthorizationRights *) na fila global, como no macOS */
typedef struct { void *isa; int flags, reserved; void (*invoke)(void *, OSStatus, void *); } auth_blk_t;
void *_Block_copy(const void *b);
void _Block_release(const void *b);
void dispatch_async_f(void *q, void *ctx, void (*fn)(void *));
void *dispatch_get_global_queue(long prio, unsigned long flags);
static void auth_async(void *b) { auth_blk_t *k = b; k->invoke(k, errAuthorizationDenied, 0); _Block_release(b); }
void AuthorizationCopyRightsAsync(void *auth, const void *rights, const void *env, u32 flags, void *block) {
    (void)rights; (void)env; (void)flags;
    if (!block) return;
    void *b = _Block_copy(block);
    if (!auth) { ((auth_blk_t *)b)->invoke(b, errAuthorizationInvalidRef, 0); _Block_release(b); return; }
    dispatch_async_f(dispatch_get_global_queue(0, 0), b, auth_async);
}

/* ================================================================ cssmPerror: "<como>: <mensagem>" no stderr */
void cssmPerror(const char *how, int err) {
    id_ s = SecCopyErrorMessageString(err, 0);
    const char *m = s ? utf8(s) : "erro";
    char b[400];
    int n = cx_snprintf(b, sizeof b, "%s%s%s (%d)\n", how ? how : "", how ? ": " : "", m, err);
    if (n > 0) write(2, b, (size_t)(n < (int)sizeof b ? n : (int)sizeof b - 1));
    if (s) CFRelease(s);
}
