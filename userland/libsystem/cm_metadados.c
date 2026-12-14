/*
 * CoreMedia (CMMetadata.h): identificadores de metadados ("espaço/chave escapada") e o registro de tipos de dados
 * (UTIs com descrição e conformidade). As regras de escape, os erros e as descrições dos tipos base seguem o
 * comportamento medido do CoreMedia do macOS: a chave em texto passa por MacRoman, e os bytes fora de 0x21..0x7E,
 * '/' e '%' viram %XX.
 */
#include "cm_objs.h"

void *malloc(size_t n);
void *realloc(void *p, size_t n);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
int memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
u8 CFEqual(id a, id b);
id CFDataCreate(void *alloc, const u8 *b, long n);
const u8 *CFDataGetBytePtr(id d);
long CFDataGetLength(id d);
u8 CFStringGetCString(id s, char *buf, long size, u32 enc);
id CFStringCreateWithBytes(void *alloc, const u8 *b, long n, u32 enc, u8 ext);
id CFNumberCreate(void *alloc, long type, const void *p);
u8 CFNumberGetValue(id n, long type, void *out);
u64 CFGetTypeID(id o);
u64 CFStringGetTypeID(void);
u64 CFDataGetTypeID(void);
u64 CFNumberGetTypeID(void);

enum {
    MI_ALLOC = -16300, MI_PARAM = -16301, MI_BADKEY = -16302, MI_KEYLEN = -16303, MI_KEYTYPE = -16304,
    MI_NUMKEY = -16305, MI_KEYSPACE = -16306, MI_IDENT = -16307,
    DR_ALLOC = -16310, DR_PARAM = -16311, DR_BADID = -16312, DR_ALREADY = -16313, DR_NOBASE = -16314,
    DR_MULTIBASE = -16315
};
#define ENC_MACROMAN 0u
#define ENC_UTF8 0x08000100u
#define MAXK 1024

/* ---------------------------------------------------------------- identificadores */
static int ks_is_ostype(const char *ks) {
    return !memcmp(ks, "udta", 5) || !memcmp(ks, "uiso", 5) || !memcmp(ks, "itsk", 5);
}
static int ks_is_text(const char *ks) {
    return !memcmp(ks, "mdta", 5) || !memcmp(ks, "icy", 4) || !memcmp(ks, "id3", 4) || !memcmp(ks, "lsdr", 5);
}
/* texto em MacRoman (o que o CoreMedia usa nas chaves); se não couber, UTF-8 */
static long str_bytes(id s, char *buf, long cap) {
    if (CFStringGetCString(s, buf, cap, ENC_MACROMAN) || CFStringGetCString(s, buf, cap, ENC_UTF8)) return (long)strlen(buf);
    return -1;
}
static int hexv(char c) {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}
int CMMetadataCreateIdentifierForKeyAndKeySpace(void *a, id key, id keyspace, id *out) {
    (void)a;
    if (!key || !keyspace || !out) return MI_PARAM;
    *out = 0;
    char ks[16];
    if (!cx_is_str(keyspace) || !CFStringGetCString(keyspace, ks, sizeof ks, ENC_UTF8)) return MI_KEYSPACE;
    if (!memcmp(ks, "org.id3", 8)) memcpy(ks, "id3", 4);
    size_t ksl = strlen(ks);
    if (ksl < 1 || ksl > 4) return MI_KEYSPACE;
    u8 kb[MAXK];
    long kl;
    u64 t = CFGetTypeID(key);
    if (t == CFStringGetTypeID()) {
        kl = str_bytes(key, (char *)kb, sizeof kb);
        if (kl < 0) return MI_BADKEY;
    } else if (t == CFDataGetTypeID()) {
        kl = CFDataGetLength(key);
        if (kl > (long)sizeof kb) return MI_KEYLEN;
        memcpy(kb, CFDataGetBytePtr(key), (size_t)kl);
    } else if (t == CFNumberGetTypeID()) {
        /* chave numérica: só nos espaços de OSType (e no ID3, que também usa quatro letras) */
        if (!ks_is_ostype(ks) && memcmp(ks, "id3", 4)) return MI_KEYTYPE;
        i32 v;
        if (!CFNumberGetValue(key, 3, &v)) return MI_NUMKEY;
        kb[0] = (u8)(v >> 24); kb[1] = (u8)(v >> 16); kb[2] = (u8)(v >> 8); kb[3] = (u8)v;
        kl = 4;
    } else return MI_KEYTYPE;
    if (kl == 0 || (ks_is_ostype(ks) && kl != 4)) return MI_KEYLEN;
    char buf[8 + 3 * MAXK];
    size_t n = 0;
    memcpy(buf, ks, ksl);
    n = ksl;
    buf[n++] = '/';
    static const char hx[] = "0123456789ABCDEF";
    for (long i = 0; i < kl; i++) {
        u8 c = kb[i];
        if (c <= 0x20 || c >= 0x7F || c == '/' || c == '%') { buf[n++] = '%'; buf[n++] = hx[c >> 4]; buf[n++] = hx[c & 15]; }
        else buf[n++] = (char)c;
    }
    buf[n] = 0;
    *out = objc_retain(cx_str(buf));
    return *out ? 0 : MI_ALLOC;
}
/* "espaço/chave": devolve o espaço (até 15 caracteres) e, se pedido, os bytes da chave já sem escape */
static int parse_ident(id ident, char *ks, size_t kscap, u8 *key, long *kl) {
    char buf[8 + 3 * MAXK];
    if (!ident || !cx_is_str(ident) || !CFStringGetCString(ident, buf, sizeof buf, ENC_UTF8)) return MI_IDENT;
    char *sl = 0;
    for (char *p = buf; *p; p++) if (*p == '/') { sl = p; break; }
    if (!sl || sl == buf || !sl[1]) return MI_IDENT;
    size_t ksl = (size_t)(sl - buf);
    if (ksl >= kscap) ksl = kscap - 1;
    memcpy(ks, buf, ksl);
    ks[ksl] = 0;
    if (!key) return 0;
    long n = 0;
    for (char *p = sl + 1; *p; p++) {
        if (*p == '%') {
            int h = hexv(p[1]), l = h < 0 ? -1 : hexv(p[2]);
            if (h < 0 || l < 0) return MI_BADKEY;
            key[n++] = (u8)(h * 16 + l);
            p += 2;
        } else key[n++] = (u8)*p;
        if (n >= MAXK) return MI_KEYLEN;
    }
    *kl = n;
    return 0;
}
int CMMetadataCreateKeySpaceFromIdentifier(void *a, id ident, id *out) {
    (void)a;
    if (!ident || !out) return MI_PARAM;
    *out = 0;
    char ks[16];
    int rc = parse_ident(ident, ks, sizeof ks, 0, 0);
    if (rc) return rc;
    if (strlen(ks) > 4) return MI_IDENT;
    *out = objc_retain(cx_str(!memcmp(ks, "id3", 4) ? "org.id3" : ks));
    return 0;
}
int CMMetadataCreateKeyFromIdentifierAsCFData(void *a, id ident, id *out) {
    (void)a;
    if (!ident || !out) return MI_PARAM;
    *out = 0;
    char ks[16];
    u8 key[MAXK];
    long kl = 0;
    int rc = parse_ident(ident, ks, sizeof ks, key, &kl);
    if (rc) return rc;
    if (ks_is_ostype(ks) && kl != 4) return MI_KEYLEN;
    *out = CFDataCreate(0, key, kl);
    return *out ? 0 : MI_ALLOC;
}
/* OSType (udta, uiso, itsk) vira CFNumber; mdta, icy, id3 e lsdr, CFString; o resto fica em CFData */
int CMMetadataCreateKeyFromIdentifier(void *a, id ident, id *out) {
    (void)a;
    if (!ident || !out) return MI_PARAM;
    *out = 0;
    char ks[16];
    u8 key[MAXK];
    long kl = 0;
    int rc = parse_ident(ident, ks, sizeof ks, key, &kl);
    if (rc) return rc;
    if (ks_is_ostype(ks)) {
        if (kl != 4) return MI_KEYLEN;
        i32 v = (i32)(((u32)key[0] << 24) | ((u32)key[1] << 16) | ((u32)key[2] << 8) | key[3]);
        *out = CFNumberCreate(0, 3, &v);
    } else if (ks_is_text(ks)) {
        *out = CFStringCreateWithBytes(0, key, kl, ENC_MACROMAN, 0);
    } else *out = CFDataCreate(0, key, kl);
    return *out ? 0 : MI_ALLOC;
}

/* ---------------------------------------------------------------- registro de tipos */
typedef struct { id uti, desc, conf; int base; } dtype_t;
static const struct { const char *uti, *desc; } k_base[] = {
    {"com.apple.metadata.datatype.raw-data", "Raw data"},
    {"com.apple.metadata.datatype.UTF-8", "UTF-8 string"},
    {"com.apple.metadata.datatype.UTF-16", "UTF-16 string"},
    {"com.apple.metadata.datatype.GIF", "GIF image"},
    {"com.apple.metadata.datatype.JPEG", "JPEG image"},
    {"com.apple.metadata.datatype.PNG", "PNG image"},
    {"com.apple.metadata.datatype.BMP", "BMP image"},
    {"com.apple.metadata.datatype.float32", "32-bit big endian float"},
    {"com.apple.metadata.datatype.float64", "64-bit big endian float"},
    {"com.apple.metadata.datatype.int8", "8 bit integer"},
    {"com.apple.metadata.datatype.int16", "16-bit big endian integer"},
    {"com.apple.metadata.datatype.int32", "32-bit big endian integer"},
    {"com.apple.metadata.datatype.int64", "64-bit big endian integer"},
    {"com.apple.metadata.datatype.uint8", "Unsigned 8 bit integer"},
    {"com.apple.metadata.datatype.uint16", "Unsigned 16-bit big endian integer"},
    {"com.apple.metadata.datatype.uint32", "Unsigned 32-bit big endian integer"},
    {"com.apple.metadata.datatype.uint64", "Unsigned 64-bit big endian integer"},
    {"com.apple.metadata.datatype.point-float32", "X-Y point using 32-bit big endian floats"},
    {"com.apple.metadata.datatype.dimensions-float32", "Width-Height using 32-bit big endian floats"},
    {"com.apple.metadata.datatype.rectangle-float32", "Rectangle using 32-bit big endian floats"},
    {"com.apple.metadata.datatype.polygon-float32", "Polygon using 32-bit big endian floats"},
    {"com.apple.metadata.datatype.polyline-float32", "Polyline using 32-bit big endian floats"},
    {"com.apple.metadata.affine-transform-float64", "3x3 affine transform using 64-bit big endian floats"},
    {"com.apple.metadata.perspective-transform-float64", "3x3 perspective transform using 64-bit big endian floats"},
    {"com.apple.metadata.datatype.raster-rectangle-value", "Array of 6 unsigned 16-bit big endian integers"},
    {"com.apple.metadata.datatype.extended-raster-rectangle-value",
     "Array of 6 unsigned 16-bit big endian integers, followed by the numbers of left and right edge points, followed by the inset edge points"},
    {"com.apple.metadata.datatype.JSON", "UTF-8 encoded JSON data"},
    {"com.apple.metadata.datatype.ISO-8859-1", "ISO-8859-1 string"},
    {"com.apple.metadata.datatype.MacRoman", "MacRoman string"},
    {"com.apple.metadata.datatype.video-atlas-layout-value",
     "Three unsigned 16-bit big endian integers, followed by array of 5 unsigned 32/16-bit big endian integers"}};
static const struct { const char *uti, *desc, *conf; } k_conf[] = {
    {"com.apple.quicktime.direction", "direction", "com.apple.metadata.datatype.UTF-8"},
    {"com.apple.quicktime.location.ISO6709", "location in ISO 6709 format", "com.apple.metadata.datatype.UTF-8"},
    {"com.apple.quicktime.milli-lux", "1/1000th of a Lux", "com.apple.metadata.datatype.uint32"},
    {"com.apple.quicktime.smpte2094-50", "SMPTE 2094-50 HDR metadata", "com.apple.metadata.datatype.raw-data"},
    {"com.apple.quicktime.uuid", "UUID", "com.apple.metadata.datatype.UTF-8"}};
static dtype_t *g_types;
static size_t g_ntypes, g_cap;
static id g_bases;
static volatile int g_lock;
static void lk(void) { while (__atomic_exchange_n(&g_lock, 1, __ATOMIC_ACQUIRE)) {} }
static void ulk(void) { __atomic_store_n(&g_lock, 0, __ATOMIC_RELEASE); }
static dtype_t *find(id uti) {
    for (size_t i = 0; uti && i < g_ntypes; i++) if (CFEqual(g_types[i].uti, uti)) return &g_types[i];
    return 0;
}
static int add(id uti, id desc, id conf, int base) {
    if (g_ntypes == g_cap) {
        size_t c = g_cap ? g_cap * 2 : 64;
        dtype_t *n = realloc(g_types, c * sizeof *n);
        if (!n) return DR_ALLOC;
        g_types = n;
        g_cap = c;
    }
    dtype_t *t = &g_types[g_ntypes++];
    t->uti = objc_retain(uti);
    t->desc = desc ? objc_retain(desc) : 0;
    t->conf = conf ? objc_retain(conf) : 0;
    t->base = base;
    return 0;
}
static void reg_init(void) {
    if (g_bases) return;
    id bases = MSG0(id, (id)cx_class_named("NSMutableArray"), "new");
    for (size_t i = 0; i < sizeof k_base / sizeof k_base[0]; i++) {
        id u = cx_str(k_base[i].uti);
        add(u, cx_str(k_base[i].desc), 0, 1);
        if (bases) MSG(void, bases, "addObject:", u);
    }
    for (size_t i = 0; i < sizeof k_conf / sizeof k_conf[0]; i++) {
        id arr = MSG0(id, (id)cx_class_named("NSMutableArray"), "new");
        if (arr) MSG(void, arr, "addObject:", cx_str(k_conf[i].conf));
        add(cx_str(k_conf[i].uti), cx_str(k_conf[i].desc), arr, 0);
    }
    g_bases = bases;
}
static int conforms(dtype_t *t, id to, int depth) {
    if (!t || depth > 32) return 0;
    if (CFEqual(t->uti, to)) return 1;
    u64 n = t->conf ? MSG0(u64, t->conf, "count") : 0;
    for (u64 i = 0; i < n; i++) if (conforms(find(MSG(id, t->conf, "objectAtIndex:", i)), to, depth + 1)) return 1;
    return 0;
}
/* o tipo base de que t descende; 0 se nenhum; *multi = 1 se mais de um */
static dtype_t *base_of(dtype_t *t, int depth, int *multi) {
    if (!t || depth > 32) return 0;
    if (t->base) return t;
    dtype_t *b = 0;
    u64 n = t->conf ? MSG0(u64, t->conf, "count") : 0;
    for (u64 i = 0; i < n; i++) {
        dtype_t *x = base_of(find(MSG(id, t->conf, "objectAtIndex:", i)), depth + 1, multi);
        if (x && b && x != b && multi) *multi = 1;
        if (x && !b) b = x;
    }
    return b;
}
int CMMetadataDataTypeRegistryRegisterDataType(id uti, id desc, id conf) {
    if (!uti) return DR_PARAM;
    if (!cx_is_str(uti) || !MSG0(u64, uti, "length")) return DR_BADID;
    lk();
    reg_init();
    u64 n = conf ? MSG0(u64, conf, "count") : 0;
    int rc = 0;
    dtype_t *old = find(uti);
    if (old) {
        /* o mesmo registro de novo é aceito; outro conteúdo para o mesmo UTI não */
        int same = old->conf && conf && MSG(BOOL, old->conf, "isEqualToArray:", conf) &&
                   ((!old->desc && !desc) || (old->desc && desc && CFEqual(old->desc, desc)));
        ulk();
        return same ? 0 : DR_ALREADY;
    }
    if (!n) { ulk(); return DR_NOBASE; }
    dtype_t *b = 0;
    int multi = 0;
    for (u64 i = 0; i < n; i++) {
        dtype_t *c = find(MSG(id, conf, "objectAtIndex:", i));
        if (!c) { ulk(); return DR_NOBASE; }
        dtype_t *x = base_of(c, 0, &multi);
        if (x && b && x != b) multi = 1;
        if (x && !b) b = x;
    }
    if (!b) rc = DR_NOBASE;
    else if (multi) rc = DR_MULTIBASE;
    else rc = add(uti, desc, MSG0(id, conf, "copy"), 0);
    ulk();
    return rc;
}
id CMMetadataDataTypeRegistryGetDataTypeDescription(id uti) {
    lk();
    reg_init();
    dtype_t *t = find(uti);
    id d = t ? t->desc : 0;
    ulk();
    return d;
}
id CMMetadataDataTypeRegistryGetConformingDataTypes(id uti) {
    lk();
    reg_init();
    dtype_t *t = find(uti);
    id c = t && !t->base ? t->conf : 0;
    ulk();
    return c;
}
u8 CMMetadataDataTypeRegistryDataTypeConformsToDataType(id uti, id to) {
    if (!uti || !to) return 0;
    lk();
    reg_init();
    int r = conforms(find(uti), to, 0);
    ulk();
    return (u8)r;
}
id CMMetadataDataTypeRegistryGetBaseDataTypes(void) {
    lk();
    reg_init();
    id b = g_bases;
    ulk();
    return b;
}
u8 CMMetadataDataTypeRegistryDataTypeIsBaseDataType(id uti) {
    lk();
    reg_init();
    dtype_t *t = find(uti);
    int r = t && t->base;
    ulk();
    return (u8)r;
}
u8 CMMetadataDataTypeRegistryDataTypeIsRegistered(id uti) {
    lk();
    reg_init();
    int r = find(uti) != 0;
    ulk();
    return (u8)r;
}
id CMMetadataDataTypeRegistryGetBaseDataTypeForConformingDataType(id uti) {
    lk();
    reg_init();
    dtype_t *b = base_of(find(uti), 0, 0);
    id r = b ? b->uti : 0;
    ulk();
    return r;
}
