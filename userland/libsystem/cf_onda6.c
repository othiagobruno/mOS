/* CoreFoundation, onda 6: o que faltava com header público fora do CFXML (que está em cf_onda6_xml.c).
 * Bidi do CFAttributedString (UAX #9 pelo ctl_bidi_levels de ct_layout.c, com os embutimentos do atributo
 * NSWritingDirection), CFBundle (strings por lista de idiomas, arquiteturas carregáveis, arquivos .rsrc pelo
 * resmgr.c), UUID de grupo e ACL do CFFileSecurity, CFPlugInInstance, CFPropertyListWriteToStream, os
 * GetTypeID que faltavam (fonte e observador do run loop, tokenizador) e CFURL (especificador de recurso, URL
 * base, apagar o recurso, propriedades temporárias). */
#include "foundation.h"
#include "libc.h"

id objc_retain(id o);
void objc_release(id o);
id object_dispose(id o);
void objc_setAssociatedObject(id obj, const void *key, id value, u64 policy);
id objc_getAssociatedObject(id obj, const void *key);

#define UTF8 0x08000100u
#define ASSOC_RETAIN 1   /* OBJC_ASSOCIATION_RETAIN_NONATOMIC */
typedef struct { long location, length; } cf6_range_t;
typedef struct { u64 location, length; } cf6_nsrange_t;

id CFStringCreateWithCString(void *alloc, const char *s, unsigned enc);
long CFStringGetLength(id s);
void CFStringGetCharacters(id s, cf6_range_t r, unsigned short *o);
id CFAttributedStringGetString(id a);
const unsigned char *CFDataGetBytePtr(id d);
long CFDataGetLength(id d);
id CFURLGetString(id url);
int ctl_bidi_levels(const u16 *s, long n, int para, u8 *levels);
int unlink(const char *path);
int rmdir(const char *path);

static cx_class_t *k_named(const char *n) { return cx_class_named(n); }
static BOOL resp(id o, const char *sel) { return o && cx_responds(object_getClass(o), sel_registerName(sel)); }

/* ======================================================================== identificadores de tipo
 * Os objetos de cfrunloop.c (__NSCFType) e o tokenizador de cf_rest.c (__mOSCFTokenizer) não respondiam a
 * -_cfTypeID, então o CFGetTypeID deles dava 1. Aqui eles ganham o método, para CFGetTypeID(x) bater com o
 * GetTypeID do tipo. As classes nascem no primeiro objeto, por isso a tentativa se repete em cada GetTypeID e
 * no gancho de init. */
#define CF6_TID_RL_SOURCE   0x43460001
#define CF6_TID_RL_OBSERVER 0x43460002
#define CF6_TID_TOKENIZER   0x43460003
#define CF6_TID_PLUGIN_INST 0x43460004

/* cabeça do cf_obj_t de cfrunloop.c: isa, type, valid (T_LOOP 1, T_SOURCE 2, T_TIMER 3, T_OBSERVER 4) */
typedef struct { cx_class_t *isa; int type, valid; } cf6_rl_head_t;
static u64 rl_tid(id self, SEL s) {
    (void)s;
    switch (((cf6_rl_head_t *)self)->type) {
    case 1: return 40;                    /* CFRunLoopGetTypeID */
    case 2: return CF6_TID_RL_SOURCE;
    case 3: return 41;                    /* CFRunLoopTimerGetTypeID */
    case 4: return CF6_TID_RL_OBSERVER;
    }
    return 1;
}
static u64 tok_tid(id self, SEL s) { (void)self; (void)s; return CF6_TID_TOKENIZER; }
static int rl_tid_ok, tok_tid_ok;
static void cf6_tid_hooks(void) {
    if (!rl_tid_ok) { cx_class_t *k = k_named("__NSCFType"); if (k) { cx_add_method(k, "_cfTypeID", (void *)rl_tid); rl_tid_ok = 1; } }
    if (!tok_tid_ok) { cx_class_t *k = k_named("__mOSCFTokenizer"); if (k) { cx_add_method(k, "_cfTypeID", (void *)tok_tid); tok_tid_ok = 1; } }
}
u64 CFRunLoopSourceGetTypeID(void) { cf6_tid_hooks(); return CF6_TID_RL_SOURCE; }
u64 CFRunLoopObserverGetTypeID(void) { cf6_tid_hooks(); return CF6_TID_RL_OBSERVER; }
u64 CFStringTokenizerGetTypeID(void) { cf6_tid_hooks(); return CF6_TID_TOKENIZER; }

/* gancho de init (chamar uma vez depois do runtime ObjC de pé): liga o -_cfTypeID das classes que já existem */
void cx_cf_onda6_init(void) { cf6_tid_hooks(); }

/* ======================================================================== CFAttributedString: bidi */
static int cf6_is_para_sep(u16 c) { return c == 0x0A || c == 0x0D || c == 0x1C || c == 0x1D || c == 0x1E || c == 0x85 || c == 0x2029; }
static int cf6_is_space(u16 c) { return c == ' ' || c == '\t' || c == 0xA0 || c == 0x3000 || (c >= 0x2000 && c <= 0x200A) || c == 0x205F || cf6_is_para_sep(c); }
/* classe forte simplificada para a estatística: 1 = RTL, 0 = LTR, -1 = nem uma nem outra */
static int cf6_strong(u16 c) {
    if ((c >= 0x0590 && c <= 0x08FF) || (c >= 0xFB1D && c <= 0xFDFF) || (c >= 0xFE70 && c <= 0xFEFF)) return 1;
    if ((c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z')) return 0;
    if (c >= 0xC0 && c < 0x0590 && c != 0xD7 && c != 0xF7) return 0;
    if (c >= 0x0900 && !(c >= 0x2000 && c <= 0x2BFF) && !(c >= 0x3000 && c <= 0x303F) && !(c >= 0xD800 && c <= 0xDFFF) &&
        !(c >= 0xFE00 && c <= 0xFE6F) && !(c >= 0xFF00 && c <= 0xFF20))
        return 0;
    return -1;
}
/* direção estatística de um parágrafo: RTL se 40% ou mais das palavras com letra forte começam em RTL */
static int cf6_stat_dir(const u16 *s, long n) {
    long words = 0, rtl = 0;
    for (long i = 0; i < n;) {
        while (i < n && cf6_is_space(s[i])) i++;
        if (i >= n) break;
        int first = -1;
        while (i < n && !cf6_is_space(s[i])) { if (first < 0) first = cf6_strong(s[i]); i++; }
        if (first >= 0) { words++; if (first == 1) rtl++; }
    }
    return words && rtl * 10 >= words * 4 ? 1 : 0;
}
typedef struct { u16 *c; long *map; long n, cap; } cf6_ex_t;
static int cf6_ex_put(cf6_ex_t *e, u16 c, long orig) {
    if (e->n == e->cap) {
        long nc = e->cap ? e->cap * 2 : 64;
        u16 *a = realloc(e->c, (size_t)nc * sizeof *a);
        if (!a) return 0;
        e->c = a;
        long *m = realloc(e->map, (size_t)nc * sizeof *m);
        if (!m) return 0;
        e->map = m;
        e->cap = nc;
    }
    e->c[e->n] = c; e->map[e->n] = orig; e->n++;
    return 1;
}
/* NSWritingDirection: NSArray de NSNumber, cada um direção | formato (0 LRE, 1 RLE, 2 LRO, 3 RLO) */
static long cf6_wd_codes(id v, u16 *out, long max) {
    long k = 0;
    if (!v || !resp(v, "objectAtIndex:")) return 0;
    u64 n = MSG0(u64, v, "count");
    for (u64 i = 0; i < n && k < max; i++) {
        id num = MSG(id, v, "objectAtIndex:", i);
        long code = num && resp(num, "longLongValue") ? (long)MSG0(i64, num, "longLongValue") : -1;
        static const u16 ctl[4] = {0x202A, 0x202B, 0x202D, 0x202E};
        if (code >= 0 && code <= 3) out[k++] = ctl[code];
    }
    return k;
}
static u8 cf6_bidi(id as, cf6_range_t range, i8 base, int statistical, u8 *levels, u8 *dirs) {
    id str = as ? CFAttributedStringGetString(as) : 0;
    long len = str ? CFStringGetLength(str) : 0;
    if (!str || range.location < 0 || range.length <= 0 || range.location + range.length > len) return 0;
    long n = range.length;
    u16 *s = malloc((size_t)n * sizeof *s);
    u8 *lv = levels ? levels : malloc((size_t)n);
    if (!s || !lv) { free(s); if (lv != levels) free(lv); return 0; }
    CFStringGetCharacters(str, range, s);
    id wkey = cx_str("NSWritingDirection");
    BOOL has_attr = resp(as, "attribute:atIndex:effectiveRange:");
    u8 any = 0;
    for (long a = 0; a < n;) {
        long b = a;
        while (b < n && !cf6_is_para_sep(s[b])) b++;
        if (b < n) { if (s[b] == 0x0D && b + 1 < n && s[b + 1] == 0x0A) b++; b++; }   /* o separador fica no parágrafo */
        int para = base == 0 ? 0 : base == 1 ? 1 : -1;
        if (para < 0 && statistical) para = cf6_stat_dir(s + a, b - a);
        cf6_ex_t e = {0, 0, 0, 0};
        int ok = 1;
        for (long i = a; i < b && ok;) {
            long end = b;
            u16 codes[16];
            long k = 0;
            if (has_attr) {
                cf6_nsrange_t eff = {0, 0};
                id v = MSG(id, as, "attribute:atIndex:effectiveRange:", wkey, (u64)(range.location + i), &eff);
                long ee = (long)(eff.location + eff.length) - range.location;
                if (eff.length && ee > i && ee < end) end = ee;
                k = cf6_wd_codes(v, codes, 16);
            }
            for (long j = 0; j < k && ok; j++) ok = cf6_ex_put(&e, codes[j], -1);
            for (long j = i; j < end && ok; j++) ok = cf6_ex_put(&e, s[j], j);
            for (long j = 0; j < k && ok; j++) ok = cf6_ex_put(&e, 0x202C, -1);   /* PDF */
            i = end;
        }
        u8 *el = ok ? malloc((size_t)e.n) : 0;
        if (!el) { free(e.c); free(e.map); free(s); if (lv != levels) free(lv); objc_release(wkey); return 0; }
        int pl = ctl_bidi_levels(e.c, e.n, para, el);
        for (long j = 0; j < e.n; j++) {
            long o = e.map[j];
            if (o < 0) continue;
            lv[o] = el[j];
            if (dirs) dirs[o] = (u8)(pl & 1);
            if (el[j]) any = 1;
        }
        free(el); free(e.c); free(e.map);
        a = b;
    }
    free(s);
    if (lv != levels) free(lv);
    objc_release(wkey);
    return any;
}
u8 CFAttributedStringGetBidiLevelsAndResolvedDirections(id as, cf6_range_t range, i8 baseDirection, u8 *bidiLevels, u8 *baseDirections) {
    return cf6_bidi(as, range, baseDirection, 0, bidiLevels, baseDirections);
}
u8 CFAttributedStringGetStatisticalWritingDirections(id as, cf6_range_t range, i8 baseDirection, u8 *bidiLevels, u8 *baseDirections) {
    return cf6_bidi(as, range, baseDirection, baseDirection < 0, bidiLevels, baseDirections);
}

/* ======================================================================== CFBundle */
id CFBundleCopyLocalizedString(id b, id key, id value, id table);
id CFBundleCopyBundleLocalizations(id b);
id CFBundleCopyLocalizationsForPreferences(id locs, id prefs);
id CFBundleGetDevelopmentRegion(id b);
id CFBundleCopyExecutableArchitectures(id b);
id CFBundleCopyExecutableArchitecturesForURL(id url);
id fdn_parse_strings(const u8 *b, u64 n);

/* <Resources>/<loc>.lproj/<tabela>.strings (loc 0 = fora de lproj), lido e interpretado como o fdn_bundle.c faz */
static id cf6_strings(id bundle, const char *table, const char *loc) {
    id rp = MSG0(id, bundle, "resourcePath");
    if (!rp) return 0;
    char path[1500];
    cx_snprintf(path, sizeof path, "%s/%s%s%s.strings", cx_cstr(rp), loc ? loc : "", loc ? ".lproj/" : "", table);
    int fd = open(path, 0);
    if (fd < 0) return 0;
    u64 cap = 1 << 16, n = 0;
    u8 *buf = malloc(cap);
    for (long r; buf && (r = (long)read(fd, buf + n, cap - n)) > 0;) {
        n += (u64)r;
        if (n == cap) { u8 *nb = realloc(buf, cap * 2); if (!nb) break; buf = nb; cap *= 2; }
    }
    close(fd);
    id d = buf ? fdn_parse_strings(buf, n) : 0;
    free(buf);
    return d;
}
static id cf6_lookup(id bundle, const char *table, const char *loc, id key) {
    id t = cf6_strings(bundle, table, loc);
    id v = t && resp(t, "objectForKey:") ? MSG(id, t, "objectForKey:", key) : 0;
    return v && cx_is_str(v) ? v : 0;
}
/* como CFBundleCopyLocalizedString, com a lista de idiomas dada no lugar das preferências do usuário */
id CFBundleCopyLocalizedStringForLocalizations(id bundle, id key, id value, id table, id localizations) {
    if (!bundle || !localizations) return CFBundleCopyLocalizedString(bundle, key, value, table);
    if (!key) return value ? objc_retain(value) : cx_str("");
    const char *tb = table && MSG0(u64, table, "length") ? cx_cstr(table) : "Localizable";
    id have = CFBundleCopyBundleLocalizations(bundle);
    id pick = have ? CFBundleCopyLocalizationsForPreferences(have, localizations) : 0;
    id found = 0;
    for (u64 i = 0, n = pick ? MSG0(u64, pick, "count") : 0; i < n && !found; i++)
        found = cf6_lookup(bundle, tb, cx_cstr(MSG(id, pick, "objectAtIndex:", i)), key);
    for (u64 i = 0, n = MSG0(u64, localizations, "count"); i < n && !found; i++)
        found = cf6_lookup(bundle, tb, cx_cstr(MSG(id, localizations, "objectAtIndex:", i)), key);
    if (!found) found = cf6_lookup(bundle, tb, "Base", key);
    if (!found) { id dev = CFBundleGetDevelopmentRegion(bundle); if (dev) found = cf6_lookup(bundle, tb, cx_cstr(dev), key); }
    if (!found) found = cf6_lookup(bundle, tb, 0, key);
    if (have) objc_release(have);
    if (pick) objc_release(pick);
    if (found) return objc_retain(found);
    return objc_retain(value && MSG0(u64, value, "length") ? value : key);
}
/* o mOS executa x86_64 nativo e arm64 pelo tradutor a64rt; i386 e ppc não */
#define CF6_CPU_X86_64 0x01000007
#define CF6_CPU_ARM64  0x0100000C
u8 CFBundleIsArchitectureLoadable(i32 arch) { return arch == CF6_CPU_X86_64 || arch == CF6_CPU_ARM64; }
static u8 cf6_any_loadable(id archs) {
    u8 ok = 0;
    for (u64 i = 0, n = archs ? MSG0(u64, archs, "count") : 0; i < n && !ok; i++) {
        id a = MSG(id, archs, "objectAtIndex:", i);
        if (a && CFBundleIsArchitectureLoadable((i32)MSG0(i64, a, "longLongValue"))) ok = 1;
    }
    if (archs) objc_release(archs);
    return ok;
}
u8 CFBundleIsExecutableLoadable(id bundle) { return bundle ? cf6_any_loadable(CFBundleCopyExecutableArchitectures(bundle)) : 0; }
u8 CFBundleIsExecutableLoadableForURL(id url) { return url ? cf6_any_loadable(CFBundleCopyExecutableArchitecturesForURL(url)) : 0; }

/* arquivos de recurso do bundle (mapa no data fork, como o Carbon de 64 bits): <Resources>/<executável>.rsrc e o
 * Localized.rsrc do .lproj escolhido. Abre só leitura pelo Resource Manager de resmgr.c. */
typedef struct { u8 b[80]; } cf6_fsref_t;
i32 FSPathMakeRef(const u8 *path, cf6_fsref_t *ref, u8 *isDir);
short FSOpenResourceFile(const cf6_fsref_t *ref, unsigned long nlen, const u16 *name, i8 perm, int *out);
static int cf6_open_rsrc(const char *path, int *out) {
    cf6_fsref_t ref;
    *out = -1;
    if (!path || !path[0] || FSPathMakeRef((const u8 *)path, &ref, 0)) return -43;   /* fnfErr */
    return FSOpenResourceFile(&ref, 0, 0, 1 /* fsRdPerm */, out);
}
i32 CFBundleOpenBundleResourceFiles(id bundle, int *refNum, int *localizedRefNum) {
    int r1 = -1, r2 = -1, e1 = -43, e2 = -43;
    if (!bundle) return -50;   /* paramErr */
    id rp = MSG0(id, bundle, "resourcePath");
    id info = MSG0(id, bundle, "infoDictionary");
    id kexe = cx_str("CFBundleExecutable");
    id exe = info ? MSG(id, info, "objectForKey:", kexe) : 0;
    objc_release(kexe);
    if (rp && exe) {
        char path[1500];
        cx_snprintf(path, sizeof path, "%s/%s.rsrc", cx_cstr(rp), cx_cstr(exe));
        e1 = cf6_open_rsrc(path, &r1);
    }
    id nm = cx_str("Localized"), ty = cx_str("rsrc");
    id lp = MSG(id, bundle, "pathForResource:ofType:", nm, ty);
    if (lp) e2 = cf6_open_rsrc(cx_cstr(lp), &r2);
    objc_release(nm); objc_release(ty);
    if (refNum) *refNum = e1 ? -1 : r1;
    if (localizedRefNum) *localizedRefNum = e2 ? -1 : r2;
    return !e1 || !e2 ? 0 : e1;
}

/* ======================================================================== CFFileSecurity
 * O objeto de slack_frameworks.c guarda dono, grupo, modo e o UUID do dono; o UUID do grupo e a ACL vão como
 * objetos associados. CFFileSecurityCopyAccessControlList (cf_rest.c) deve ler a ACL por cx_cffsec_copy_acl. */
typedef struct { u8 b[16]; } cf6_uuid_bytes;
id CFUUIDCreateFromUUIDBytes(void *alloc, cf6_uuid_bytes b);
cf6_uuid_bytes CFUUIDGetUUIDBytes(id u);
void *acl_dup(void *p);
int acl_free(void *p);
static char cf6_k_guuid, cf6_k_acl;          /* só o endereço conta */
#define CF6_ACL_REMOVE ((void *)1)   /* kCFFileSecurityRemoveACL = (acl_t)_FILESEC_REMOVE_ACL */

u8 CFFileSecurityCopyGroupUUID(void *fsec, id *uuid) {
    id u = fsec ? objc_getAssociatedObject((id)fsec, &cf6_k_guuid) : 0;
    if (!u) return 0;
    if (uuid) *uuid = CFUUIDCreateFromUUIDBytes(0, CFUUIDGetUUIDBytes(u));
    return 1;
}
u8 CFFileSecuritySetGroupUUID(void *fsec, id uuid) {
    if (!fsec) return 0;
    id copy = uuid ? CFUUIDCreateFromUUIDBytes(0, CFUUIDGetUUIDBytes(uuid)) : 0;
    objc_setAssociatedObject((id)fsec, &cf6_k_guuid, copy, ASSOC_RETAIN);   /* NULL apaga a propriedade */
    if (copy) objc_release(copy);
    return 1;
}
typedef struct { cx_class_t *isa; void *acl; } cf6_aclbox_t;
static cx_class_t cf6_aclbox_c, cf6_aclbox_m;
static int cf6_aclbox_ready;
static void aclbox_dealloc(id self, SEL s) {
    (void)s;
    cf6_aclbox_t *b = (cf6_aclbox_t *)self;
    if (b->acl && b->acl != CF6_ACL_REMOVE) acl_free(b->acl);
    object_dispose(self);
}
u8 CFFileSecuritySetAccessControlList(void *fsec, void *acl) {
    if (!fsec) return 0;
    if (!acl) { objc_setAssociatedObject((id)fsec, &cf6_k_acl, 0, ASSOC_RETAIN); return 1; }
    void *copy = acl == CF6_ACL_REMOVE ? CF6_ACL_REMOVE : acl_dup(acl);
    if (!copy) return 0;
    if (!cf6_aclbox_ready) {
        cx_define_class(&cf6_aclbox_c, &cf6_aclbox_m, "__mOSCFFileSecurityACL", k_named("NSObject"), (u32)(sizeof(cf6_aclbox_t) - 8));
        cx_add_method(&cf6_aclbox_c, "dealloc", (void *)aclbox_dealloc);
        cf6_aclbox_ready = 1;
    }
    cf6_aclbox_t *b = (cf6_aclbox_t *)cx_alloc_instance(&cf6_aclbox_c);
    if (!b) { if (copy != CF6_ACL_REMOVE) acl_free(copy); return 0; }
    b->acl = copy;
    objc_setAssociatedObject((id)fsec, &cf6_k_acl, (id)b, ASSOC_RETAIN);
    objc_release((id)b);
    return 1;
}
/* para o CFFileSecurityCopyAccessControlList(fsec, acl_t *): cópia que o chamador solta com acl_free */
u8 cx_cffsec_copy_acl(void *fsec, void **out) {
    cf6_aclbox_t *b = fsec ? (cf6_aclbox_t *)objc_getAssociatedObject((id)fsec, &cf6_k_acl) : 0;
    if (out) *out = 0;
    if (!b || !b->acl) return 0;
    if (out) *out = b->acl == CF6_ACL_REMOVE ? CF6_ACL_REMOVE : acl_dup(b->acl);
    return 1;
}

/* ======================================================================== CFMessagePort
 * A porta é a caixa __mOSCFBox de cf_public.c com o mp_o dentro; o layout abaixo tem que seguir o de lá. */
typedef void (*cf6_mp_inv_f)(void *port, void *info);
typedef struct { void *isa; void *p; } cf6_box_t;
typedef struct { int k; char name[128]; int valid, remote; void *cb; void *info; void *queue; cf6_mp_inv_f inv; } cf6_mp_t;
#define CF6_K_MP 6
cf6_mp_inv_f CFMessagePortGetInvalidationCallBack(id port) {
    cx_class_t *box = k_named("__mOSCFBox");
    if (!port || !box || object_getClass(port) != box) return 0;
    cf6_mp_t *m = (cf6_mp_t *)((cf6_box_t *)port)->p;
    return m && m->k == CF6_K_MP ? m->inv : 0;
}

/* ======================================================================== CFPlugInInstance */
typedef u8 (*cf6_getif_f)(id instance, id interfaceName, void **ftbl);
typedef void (*cf6_dealloc_f)(void *instanceData);
typedef struct { cx_class_t *isa; id factory; cf6_getif_f getif; cf6_dealloc_f dealloc; void *data; } cf6_plinst_t;
static cx_class_t cf6_plinst_c, cf6_plinst_m;
static int cf6_plinst_ready;
static u64 plinst_tid(id self, SEL s) { (void)self; (void)s; return CF6_TID_PLUGIN_INST; }
static void plinst_dealloc(id self, SEL s) {
    (void)s;
    cf6_plinst_t *p = (cf6_plinst_t *)self;
    if (p->dealloc && p->data) p->dealloc(p->data);
    free(p->data);
    if (p->factory) objc_release(p->factory);
    object_dispose(self);
}
static cf6_plinst_t *plinst_of(id o) { return o && cf6_plinst_ready && object_getClass(o) == &cf6_plinst_c ? (cf6_plinst_t *)o : 0; }
u64 CFPlugInInstanceGetTypeID(void) { return CF6_TID_PLUGIN_INST; }
/* os dados da instância nascem zerados, como os de _CFRuntimeCreateInstance */
id CFPlugInInstanceCreateWithInstanceDataSize(void *alloc, long size, cf6_dealloc_f deallocFn, id factoryName, cf6_getif_f getInterfaceFn) {
    (void)alloc;
    if (size < 0) return 0;
    if (!cf6_plinst_ready) {
        cx_class_t *ns = k_named("NSObject");
        if (!ns) return 0;
        cx_define_class(&cf6_plinst_c, &cf6_plinst_m, "__mOSCFPlugInInstance", ns, (u32)(sizeof(cf6_plinst_t) - 8));
        cx_add_method(&cf6_plinst_c, "_cfTypeID", (void *)plinst_tid);
        cx_add_method(&cf6_plinst_c, "dealloc", (void *)plinst_dealloc);
        cf6_plinst_ready = 1;
    }
    void *data = calloc(1, size ? (size_t)size : 1);
    if (!data) return 0;
    cf6_plinst_t *p = (cf6_plinst_t *)cx_alloc_instance(&cf6_plinst_c);
    if (!p) { free(data); return 0; }
    p->data = data;
    p->dealloc = deallocFn;
    p->getif = getInterfaceFn;
    p->factory = factoryName ? objc_retain(factoryName) : 0;
    return (id)p;
}
id CFPlugInInstanceGetFactoryName(id instance) { cf6_plinst_t *p = plinst_of(instance); return p ? p->factory : 0; }
void *CFPlugInInstanceGetInstanceData(id instance) { cf6_plinst_t *p = plinst_of(instance); return p ? p->data : 0; }
u8 CFPlugInInstanceGetInterfaceFunctionTable(id instance, id interfaceName, void **ftbl) {
    cf6_plinst_t *p = plinst_of(instance);
    if (ftbl) *ftbl = 0;
    return p && p->getif ? p->getif(instance, interfaceName, ftbl) : 0;
}

/* ======================================================================== CFPropertyListWriteToStream */
long CFPropertyListWrite(id plist, id stream, long format, unsigned long opt, id *err);
u8 CFPropertyListIsValid(id plist, long format);
/* kCFPropertyListOpenStepFormat 1, XML 100, binário 200. O OpenStep não é gravável, como no macOS. */
long CFPropertyListWriteToStream(id plist, id stream, long format, id *errorString) {
    if (errorString) *errorString = 0;
    if (format == 1) {
        if (errorString) *errorString = CFStringCreateWithCString(0, "Property list format kCFPropertyListOpenStepFormat not supported for writing", UTF8);
        return 0;
    }
    if (format != 100 && format != 200) {
        if (errorString) *errorString = CFStringCreateWithCString(0, "Unknown format option", UTF8);
        return 0;
    }
    if (!plist || !CFPropertyListIsValid(plist, format)) {
        if (errorString) *errorString = CFStringCreateWithCString(0, "Property list invalid for format", UTF8);
        return 0;
    }
    if (!stream) return 0;
    long w = CFPropertyListWrite(plist, stream, format, 0, 0);
    if (w <= 0 && errorString) *errorString = CFStringCreateWithCString(0, "Could not write the property list to the stream", UTF8);
    return w > 0 ? w : 0;
}

/* ======================================================================== CFURL */
/* RFC 1808: com URL decomponível (o que vem depois de "esquema:" começa por '/'), é o que sobra depois do caminho
 * (;parâmetros?consulta#fragmento); sem decompor, tudo depois de "esquema:". Sem tirar os escapes. */
id CFURLCopyResourceSpecifier(id url) {
    id s = url ? CFURLGetString(url) : 0;
    const char *t = s ? cx_cstr(s) : 0;
    if (!t) return 0;
    const char *p = t, *rest = t;
    if ((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z')) {
        while ((*p >= 'A' && *p <= 'Z') || (*p >= 'a' && *p <= 'z') || (*p >= '0' && *p <= '9') || *p == '+' || *p == '-' || *p == '.') p++;
        if (*p == ':') rest = p + 1;
    }
    if (rest != t && *rest != '/') return *rest ? CFStringCreateWithCString(0, rest, UTF8) : 0;
    p = rest;
    if (p[0] == '/' && p[1] == '/') { p += 2; while (*p && *p != '/' && *p != '?' && *p != '#') p++; }
    while (*p && *p != ';' && *p != '?' && *p != '#') p++;
    return *p ? CFStringCreateWithCString(0, p, UTF8) : 0;
}
/* o NSURL do mOS resolve a URL relativa na criação; a base só existe se a classe a guarda */
id CFURLGetBaseURL(id url) { return resp(url, "baseURL") ? MSG0(id, url, "baseURL") : 0; }

/* kCFURLUnknownError -10, UnknownSchemeError -11, ResourceNotFoundError -12, ResourceAccessViolationError -13,
 * ImproperArgumentsError -15. Só file://; pasta só vazia (rmdir), como o CFURLAccess do macOS. */
u8 CFURLDestroyResource(id url, i32 *errorCode) {
    if (errorCode) *errorCode = 0;
    if (!url) { if (errorCode) *errorCode = -15; return 0; }
    if (!resp(url, "isFileURL") || !MSG0(BOOL, url, "isFileURL")) { if (errorCode) *errorCode = -11; return 0; }
    id p = MSG0(id, url, "path");
    const char *path = p ? cx_cstr(p) : 0;
    if (!path || !path[0]) { if (errorCode) *errorCode = -15; return 0; }
    int r = unlink(path);
    if (r < 0 && cx_errno == 1 /* EPERM: é pasta */) r = rmdir(path);
    if (r == 0) return 1;
    int e = cx_errno;
    if (errorCode) *errorCode = e == 2 ? -12 : (e == 1 || e == 13 || e == 66 || e == 30) ? -13 : -10;
    return 0;
}

/* propriedades temporárias: dicionário associado à URL. O -getResourceValue:forKey:error: do NSURL passa a
 * olhar nele primeiro (o CFURLCopyResourcePropertyForKey de vscode_cf.c pergunta por esse método), e o
 * -removeAllCachedResourceValues / -removeCachedResourceValueForKey: o limpam, como no macOS. */
static char cf6_k_tmp;
typedef BOOL (*cf6_grv_f)(id self, SEL c, id *value, id key, id *err);
static cf6_grv_f cf6_grv_orig;
static int cf6_url_hooked;
static BOOL cf6_url_grv(id self, SEL c, id *value, id key, id *err) {
    id d = objc_getAssociatedObject(self, &cf6_k_tmp);
    id v = d && key ? MSG(id, d, "objectForKey:", key) : 0;
    if (v) { if (value) *value = v; if (err) *err = 0; return YES; }
    if (cf6_grv_orig) return cf6_grv_orig(self, c, value, key, err);
    if (value) *value = 0;
    if (err) *err = 0;
    return 0;
}
static void cf6_url_rm_all(id self, SEL c) { (void)c; objc_setAssociatedObject(self, &cf6_k_tmp, 0, ASSOC_RETAIN); }
static void cf6_url_rm_key(id self, SEL c, id key) {
    (void)c;
    id d = objc_getAssociatedObject(self, &cf6_k_tmp);
    if (d && key) MSG(void, d, "removeObjectForKey:", key);
}
static void cf6_url_set_tmp(id self, SEL c, id value, id key);
static void cf6_url_hook(void) {
    if (cf6_url_hooked) return;
    cx_class_t *k = k_named("NSURL");
    if (!k) return;
    SEL g = sel_registerName("getResourceValue:forKey:error:");
    cf6_grv_orig = cx_responds(k, g) ? (cf6_grv_f)cx_lookup(k, g) : 0;
    cx_add_method(k, "getResourceValue:forKey:error:", (void *)cf6_url_grv);
    if (!cx_responds(k, sel_registerName("removeAllCachedResourceValues"))) cx_add_method(k, "removeAllCachedResourceValues", (void *)cf6_url_rm_all);
    if (!cx_responds(k, sel_registerName("removeCachedResourceValueForKey:"))) cx_add_method(k, "removeCachedResourceValueForKey:", (void *)cf6_url_rm_key);
    if (!cx_responds(k, sel_registerName("setTemporaryResourceValue:forKey:"))) cx_add_method(k, "setTemporaryResourceValue:forKey:", (void *)cf6_url_set_tmp);
    cf6_url_hooked = 1;
}
static void cf6_url_set_tmp(id self, SEL c, id value, id key) {
    (void)c;
    if (!self || !key) return;
    cf6_url_hook();
    id d = objc_getAssociatedObject(self, &cf6_k_tmp);
    if (!d) {
        if (!value) return;
        d = MSG0(id, (id)k_named("NSMutableDictionary"), "new");
        if (!d) return;
        objc_setAssociatedObject(self, &cf6_k_tmp, d, ASSOC_RETAIN);
        objc_release(d);
    }
    if (value) MSG(void, d, "setObject:forKey:", value, key);
    else MSG(void, d, "removeObjectForKey:", key);
}
void CFURLSetTemporaryResourcePropertyForKey(id url, id key, id propertyValue) { cf6_url_set_tmp(url, 0, propertyValue, key); }
