/*
 * mOS libSystem — o resto da API da libobjc que o objc.c e o objcrt.c não tinham: enumeração filtrada de classes
 * (objc_enumerateClasses e o trio _objc_*ClassEnumeration), imagens com ObjC (objc_copyImageNames/Headers,
 * objc_copyClassesForImage...), _objc_map_images, classes futuras e duplicadas, métodos em lote, cópia de objetos,
 * gerência de memória das ivars (_class_getIvarMemoryManagement e os setters "WithStrongDefault"), o registro de
 * classes de ponteiros marcados e as funções raiz (_objc_rootAlloc...) que não mexem no cabeçalho do objeto.
 *
 * Gerência de memória das ivars: como no runtime da Apple, sai dos layouts do class_ro_t (ivarLayout e
 * weakIvarLayout, ou os de class_setIvarLayout em classes criadas em tempo de execução). Cada byte do layout é
 * (palavras a pular << 4) | (palavras a varrer), contado em palavras a partir do instanceStart da classe. Numa
 * classe ARC (RO_IS_ARC) o que não está nem no forte nem no fraco é __unsafe_unretained; fora do ARC, desconhecido.
 */
#include "objc.h"
#include "libc.h"

/* objc.c / objcrt.c */
id class_createInstance(cx_class_t *c, u64 extra);
void *class_getInstanceVariable(cx_class_t *c, const char *name);
const u8 *class_getIvarLayout(cx_class_t *c);
const u8 *class_getWeakIvarLayout(cx_class_t *c);
IMP class_getMethodImplementation(cx_class_t *c, SEL s);
IMP class_getMethodImplementation_stret(cx_class_t *c, SEL s);
BOOL class_addMethod(cx_class_t *c, SEL s, IMP imp, const char *types);
IMP class_replaceMethod(cx_class_t *c, SEL s, IMP imp, const char *types);
IMP method_setImplementation(cx_meth_t *m, IMP imp);
cx_class_t *objc_allocateClassPair(cx_class_t *super, const char *name, u64 extra);
void objc_registerClassPair(cx_class_t *c);
const char *class_getImageName(cx_class_t *c);
const char *class_getName(cx_class_t *c);
u32 cx_class_list(cx_class_t ***out);
BOOL class_conformsToProtocol(cx_class_t *c, void *p);
BOOL class_addProtocol(cx_class_t *c, void *p);
void **class_copyProtocolList(cx_class_t *c, u32 *count);
IMP cx_msg_lookup(cx_class_t *c, SEL sel);
IMP cx_msg_lookup_stret(cx_class_t *c, SEL sel);
id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
id objc_loadWeak(id *loc);
id objc_initWeak(id *loc, id v);
id objc_storeWeak(id *loc, id v);
void objc_storeStrong(id *loc, id v);
void cx_objc_boot(u64 sects, u64 n);
BOOL sel_isMapped(SEL s);
void *malloc_default_zone(void);
/* dlfcn.c / dyldimg.c */
u32 _dyld_image_count(void);
const void *_dyld_get_image_header(u32 i);
const char *_dyld_get_image_name(u32 i);
const void *_dyld_get_image_header_containing_address(const void *addr);
u8 *getsectiondata(const void *header, const char *seg, const char *sect, u64 *size);
/* objc_nxtab.c / objc_depura.c */
typedef struct NXMapTable NXMapTable;
typedef struct { unsigned (*hash)(NXMapTable *, const void *); int (*isEqual)(NXMapTable *, const void *, const void *);
                 void (*free)(NXMapTable *, void *, void *); int style; } NXMapTablePrototype;
extern const NXMapTablePrototype NXStrValueMapPrototype, NXPtrValueMapPrototype;
NXMapTable *NXCreateMapTable(NXMapTablePrototype prototype, unsigned capacity);
void *NXMapInsert(NXMapTable *t, const void *key, const void *value);
void *NXMapGet(NXMapTable *t, const void *key);
typedef struct { int index; } NXMapState;
NXMapState NXInitMapState(NXMapTable *t);
int NXNextMapState(NXMapTable *t, NXMapState *s, const void **key, const void **value);
extern NXMapTable *objc_debug_future_named_class_map, *objc_debug_original_metaclass_map;
extern cx_class_t *objc_debug_taggedpointer_classes[16], *objc_debug_taggedpointer_ext_classes[256];

static cx_rw_t *rw_of(cx_class_t *c) {
    cx_rw_t *rw = c ? c->vtable : 0;
    return rw && rw->magic == RW_MAGIC ? rw : 0;
}
static const u8 *ro_of(cx_class_t *c) { u64 d = c ? c->data & ~7ULL : 0; return d >= 0x1000 ? (const u8 *)d : 0; }
typedef struct { const char *name; u32 *offset; const char *type; } cx_ivar_t;   /* o elemento de rw->ivars */

/* ================================================================ gerência de memória das ivars */
enum { MM_DESCONHECIDA = 0, MM_FORTE = 1, MM_FRACA = 2, MM_NAO_RETIDA = 3 };
static int layout_varre(const u8 *l, u64 palavra) {
    u64 i = 0;
    for (u8 b; l && (b = *l++) != 0;) {
        i += b >> 4;
        if (palavra < i) return 0;
        i += b & 15;
        if (palavra < i) return 1;
    }
    return 0;
}
/* início das ivars próprias da classe já com o deslize que o realize_ro (objc.c) aplicou */
static u64 inicio_ivars(cx_class_t *c) {
    const u8 *ro = ro_of(c);
    u32 sup = c->super && rw_of(c->super) ? rw_of(c->super)->size : 0;
    if (!ro) return sup;
    u32 start = *(const u32 *)(ro + 4);
    return sup > start ? start + ((sup - start + 7) & ~7u) : start;
}
static cx_class_t *dona_da_ivar(cx_class_t *c, void *iv) {
    for (; c; c = c->super) {
        cx_rw_t *rw = rw_of(c);
        if (rw && rw->nivars && (cx_ivar_t *)iv >= (cx_ivar_t *)rw->ivars && (cx_ivar_t *)iv < (cx_ivar_t *)rw->ivars + rw->nivars) return c;
    }
    return 0;
}
static int ivar_mm(cx_class_t *cls, void *iv) {
    cx_class_t *c = dona_da_ivar(cls, iv);
    cx_ivar_t *v = iv;
    if (!c || !v->offset) return MM_DESCONHECIDA;
    const char *t = v->type;
    if (t && *t != '@') return MM_NAO_RETIDA;              /* só objetos têm retain (blocos são "@?") */
    u64 ini = inicio_ivars(c), off = *v->offset;
    if (off < ini) return MM_DESCONHECIDA;
    u64 palavra = (off - ini) / 8;
    if (layout_varre(class_getWeakIvarLayout(c), palavra)) return MM_FRACA;
    const u8 *ro = ro_of(c);
    int arc = ro && (*(const u32 *)ro & (1u << 7));         /* RO_IS_ARC */
    if (layout_varre(class_getIvarLayout(c), palavra)) return arc ? MM_FORTE : MM_DESCONHECIDA;
    return arc ? MM_NAO_RETIDA : MM_DESCONHECIDA;
}
int _class_getIvarMemoryManagement(cx_class_t *cls, void *ivar) { return cls && ivar ? ivar_mm(cls, ivar) : MM_DESCONHECIDA; }

static void ivar_set(id o, void *iv, id v, int padrao_forte) {
    if (!o || !iv) return;
    id *slot = (id *)((u8 *)o + *((cx_ivar_t *)iv)->offset);
    int mm = ivar_mm(o->isa, iv);
    if (mm == MM_DESCONHECIDA && padrao_forte) mm = MM_FORTE;
    if (mm == MM_FORTE) objc_storeStrong(slot, v);
    else if (mm == MM_FRACA) objc_storeWeak(slot, v);
    else *slot = v;
}
void object_setIvarWithStrongDefault(id o, void *iv, id v) { ivar_set(o, iv, v, 1); }
void *object_setInstanceVariableWithStrongDefault(id o, const char *name, void *value) {
    void *iv = o && name ? class_getInstanceVariable(o->isa, name) : 0;
    if (iv) ivar_set(o, iv, (id)value, 1);
    return iv;
}

/* ================================================================ cópia de objetos */
/* cópia de bits de `size` bytes (o isa incluído); depois, como o fixupCopiedIvars da Apple, as ivars fortes das
 * classes ARC ganham um retain e as fracas viram referências fracas registradas da cópia */
id object_copy(id o, size_t size) {
    if (!o) return 0;
    cx_class_t *cls = o->isa;
    cx_rw_t *rw = rw_of(cls);
    u64 isz = rw ? rw->size : 8;
    id n = class_createInstance(cls, size > isz ? size - isz : 0);
    if (!n) return 0;
    if (size > 8) memcpy((u8 *)n + 8, (u8 *)o + 8, size - 8);
    for (cx_class_t *c = cls; c; c = c->super) {
        cx_rw_t *r = rw_of(c);
        for (u32 i = 0; r && i < r->nivars; i++) {
            cx_ivar_t *v = (cx_ivar_t *)&r->ivars[i];
            if (!v->offset || *v->offset + 8 > size) continue;
            int mm = ivar_mm(cls, v);
            id *src = (id *)((u8 *)o + *v->offset), *dst = (id *)((u8 *)n + *v->offset);
            if (mm == MM_FORTE) objc_retain(*dst);
            else if (mm == MM_FRACA) { *dst = 0; objc_initWeak(dst, objc_loadWeak(src)); }
        }
    }
    return n;
}
id object_copyFromZone(id o, size_t size, void *zone) { (void)zone; return object_copy(o, size); }
IMP object_getMethodImplementation(id o, SEL s) { return o ? class_getMethodImplementation(o->isa, s) : 0; }
IMP object_getMethodImplementation_stret(id o, SEL s) { return o ? class_getMethodImplementation_stret(o->isa, s) : 0; }

/* ================================================================ classes */
BOOL _class_isSwift(cx_class_t *c) { return c && (c->data & 3) ? YES : NO; }   /* FAST_IS_SWIFT_LEGACY | _STABLE */
void *class_getClassVariable(cx_class_t *c, const char *name) { return c && name ? class_getInstanceVariable(c->isa, name) : 0; }

unsigned class_createInstances(cx_class_t *c, size_t extra, id *results, unsigned n) {
    unsigned k = 0;
    if (!c || !results) return 0;
    for (; k < n; k++) if (!(results[k] = class_createInstance(c, extra))) break;
    return k;
}

typedef struct { SEL sel; IMP imp; } cx_imp_cache_entry_t;
cx_imp_cache_entry_t *class_copyImpCache(cx_class_t *c, int *count) {
    if (count) *count = 0;
    cx_rw_t *rw = rw_of(c);
    if (!rw || !rw->cache || !rw->cache_used) return 0;
    cx_imp_cache_entry_t *out = calloc(rw->cache_used + 1, sizeof *out);
    int k = 0;
    for (u32 i = 0; out && i <= rw->cache_mask && (u32)k < rw->cache_used; i++)
        if (rw->cache[i].sel) { out[k].sel = rw->cache[i].sel; out[k].imp = rw->cache[i].imp; k++; }
    if (count) *count = k;
    return out;
}

void class_addMethodsBulk(cx_class_t *c, const SEL *names, const IMP *imps, const char **types, uint32_t n,
                          SEL *failed, uint32_t *nfailed) {
    uint32_t f = 0;
    for (uint32_t i = 0; i < n; i++)
        if (!class_addMethod(c, names[i], imps[i], types ? types[i] : 0)) { if (failed) failed[f] = names[i]; f++; }
    if (nfailed) *nfailed = f;
}
void class_replaceMethodsBulk(cx_class_t *c, const SEL *names, const IMP *imps, const char **types, uint32_t n) {
    for (uint32_t i = 0; i < n; i++) class_replaceMethod(c, names[i], imps[i], types ? types[i] : 0);
}

/* os métodos da classe de remendo passam por cima dos da raiz (e os de classe, da metaclasse) */
void _objc_patch_root_of_class(cx_class_t *orig, cx_class_t *patch) {
    if (!orig || !patch) return;
    for (int meta = 0; meta < 2; meta++) {
        cx_rw_t *p = rw_of(meta ? patch->isa : patch);
        cx_class_t *dst = meta ? orig->isa : orig;
        for (u32 i = 0; p && i < p->nm; i++) class_replaceMethod(dst, p->m[i].sel, p->m[i].imp, p->m[i].types);
    }
}

/* nova classe com a mesma superclasse, os mesmos métodos, ivars, propriedades e protocolos (o KVO faz assim) */
cx_class_t *objc_duplicateClass(cx_class_t *orig, const char *name, size_t extra) {
    cx_rw_t *orw = rw_of(orig), *omrw = orig ? rw_of(orig->isa) : 0;
    if (!orw || !name) return 0;
    cx_class_t *c = objc_allocateClassPair(orig->super, name, extra);
    if (!c) return 0;
    cx_rw_t *rw = rw_of(c);
    for (u32 i = 0; i < orw->nm; i++) class_addMethod(c, orw->m[i].sel, orw->m[i].imp, orw->m[i].types);
    for (u32 i = 0; omrw && i < omrw->nm; i++) class_addMethod(c->isa, omrw->m[i].sel, omrw->m[i].imp, omrw->m[i].types);
    rw->size = orw->size;
    if (orw->nivars && (rw->ivars = malloc(orw->nivars * sizeof *rw->ivars))) {
        memcpy(rw->ivars, orw->ivars, orw->nivars * sizeof *rw->ivars);     /* as variáveis de offset são as mesmas */
        rw->nivars = orw->nivars;
    }
    if (orw->nprops && (rw->props = malloc(orw->nprops * sizeof *rw->props))) {
        memcpy(rw->props, orw->props, orw->nprops * sizeof *rw->props);
        rw->nprops = orw->nprops;
    }
    u32 np = 0;
    void **pl = class_copyProtocolList(orig, &np);
    for (u32 i = 0; i < np; i++) class_addProtocol(c, pl[i]);
    free(pl);
    if (!objc_debug_original_metaclass_map) objc_debug_original_metaclass_map = NXCreateMapTable(NXPtrValueMapPrototype, 16);
    if (objc_debug_original_metaclass_map) NXMapInsert(objc_debug_original_metaclass_map, c->isa, orig->isa);
    objc_registerClassPair(c);
    return c;
}

/* ---- classes futuras: o nome é reservado antes de a classe existir (pontes CF↔NS faziam assim). O carregador do mOS
 * não reescreve a memória reservada com a classe compilada; quando a de verdade aparece, objc_getClass devolve ela e
 * a reserva deixa de ser futura. */
cx_class_t *cx_class_named(const char *name);
cx_class_t *objc_getFutureClass(const char *name) {
    if (!name) return 0;
    cx_class_t *c = cx_class_named(name);
    if (c) return c;
    if (!objc_debug_future_named_class_map) objc_debug_future_named_class_map = NXCreateMapTable(NXStrValueMapPrototype, 16);
    if (!objc_debug_future_named_class_map) return 0;
    c = NXMapGet(objc_debug_future_named_class_map, name);
    if (c) return c;
    c = calloc(1, sizeof *c + 64);                          /* espaço de objc_class, zerado, como o da Apple */
    if (c) NXMapInsert(objc_debug_future_named_class_map, strdup(name), c);
    return c;
}
BOOL _class_isFutureClass(cx_class_t *c) {
    if (!c || rw_of(c) || !objc_debug_future_named_class_map) return NO;
    NXMapState s = NXInitMapState(objc_debug_future_named_class_map);
    const void *k, *v;
    while (NXNextMapState(objc_debug_future_named_class_map, &s, &k, &v))
        if (v == c) return cx_class_named(k) ? NO : YES;
    return NO;
}

/* ================================================================ ponteiros marcados
 * O mOS não cria ponteiros marcados (objc_debug_taggedpointer_mask = 0), então nenhum objeto chega a usar estas
 * classes; o registro fica guardado nas tabelas de depuração para _objc_getClassForTag responder com coerência.
 * Índices do objc_tag_index_t: 0..6 básicos, 7 = estendido (reservado), 8..263 estendidos. */
cx_class_t *_objc_getClassForTag(int tag) {
    if (tag >= 0 && tag < 7) return objc_debug_taggedpointer_classes[tag];
    if (tag >= 8 && tag < 264) return objc_debug_taggedpointer_ext_classes[tag - 8];
    return 0;
}
void _objc_registerTaggedPointerClass(int tag, cx_class_t *c) {
    if (tag >= 0 && tag < 7) objc_debug_taggedpointer_classes[tag] = c;
    else if (tag >= 8 && tag < 264) objc_debug_taggedpointer_ext_classes[tag - 8] = c;
    else cx_fdprintf(2, "objc[mOS]: marca de ponteiro inválida (%d) em _objc_registerTaggedPointerClass\n", tag);
}

/* ================================================================ imagens */
static int tem_objc(const void *mh) {
    static const char *segs[] = {"__DATA", "__DATA_CONST", "__DATA_DIRTY"};
    u64 sz = 0;
    for (u32 i = 0; i < 3; i++) if (getsectiondata(mh, segs[i], "__objc_imageinfo", &sz)) return 1;
    return getsectiondata(mh, "__OBJC", "__image_info", &sz) != 0;   /* ABI 1 (32 bits), por completude */
}
const char **objc_copyImageNames(u32 *count) {
    u32 n = _dyld_image_count(), k = 0;
    const char **out = calloc(n + 1, sizeof *out);
    for (u32 i = 0; out && i < n; i++) {
        const void *h = _dyld_get_image_header(i);
        const char *nm = _dyld_get_image_name(i);
        if (h && nm && tem_objc(h)) out[k++] = nm;
    }
    if (count) *count = k;
    return out;
}
const void **objc_copyImageHeaders(u32 *count) {
    u32 n = _dyld_image_count(), k = 0;
    const void **out = calloc(n + 1, sizeof *out);
    for (u32 i = 0; out && i < n; i++) {
        const void *h = _dyld_get_image_header(i);
        if (h && tem_objc(h)) out[k++] = h;
    }
    if (count) *count = k;
    return out;
}
/* classes cuja memória está na imagem de cabeçalho mh */
const char **objc_copyClassNamesForImageHeader(const void *mh, u32 *count) {
    cx_class_t **all;
    u32 n = mh ? cx_class_list(&all) : 0, k = 0;
    const char **out = n ? calloc(n + 1, sizeof *out) : 0;
    for (u32 i = 0; out && i < n; i++) if (_dyld_get_image_header_containing_address(all[i]) == mh) out[k++] = class_getName(all[i]);
    if (out && !k) { free(out); out = 0; }
    if (count) *count = k;
    return out;
}
cx_class_t **objc_copyClassesForImage(const char *image, u32 *count) {
    cx_class_t **all;
    u32 n = image ? cx_class_list(&all) : 0, k = 0;
    cx_class_t **out = n ? calloc(n + 1, sizeof *out) : 0;
    for (u32 i = 0; out && i < n; i++) {
        const char *img = class_getImageName(all[i]);
        if (img && !strcmp(img, image)) out[k++] = all[i];
    }
    if (out && !k) { free(out); out = 0; }
    if (count) *count = k;
    return out;
}

/* _objc_map_images: o callback de mapeamento do dyld. No mOS o carregador já entrega as seções __objc_* de cada
 * imagem a cx_objc_init_image; esta entrada faz o mesmo a partir dos mach_headers (getsectiondata) para quem a
 * chamar com imagens que o carregador não registrou. Imagem já registrada (classe já realizada ou seletores já
 * únicos) é pulada, para categorias e +load não rodarem duas vezes. Os kinds são os de kernel/compat/macho.c. */
static const char *const kind_secoes[] = {"", "__objc_classlist", "__objc_catlist", "__objc_selrefs", "__objc_classrefs",
                                          "__objc_superrefs", "__objc_protolist", "__cfstring", "__objc_nlclslist",
                                          "__objc_nlcatlist", "__objc_protorefs", "__objc_catlist2", "__objc_dictobj",
                                          "__objc_arrayobj", "__objc_intobj", "__objc_doubleobj", "__objc_floatobj"};
static const void *mapeadas[64];
static u32 nmapeadas;
static int ja_registrada(const void *mh) {
    for (u32 i = 0; i < nmapeadas; i++) if (mapeadas[i] == mh) return 1;
    static const char *segs[] = {"__DATA", "__DATA_CONST", "__DATA_DIRTY"};
    for (u32 s = 0; s < 3; s++) {
        u64 sz = 0;
        cx_class_t **cl = (cx_class_t **)getsectiondata(mh, segs[s], "__objc_classlist", &sz);
        if (cl && sz >= 8 && rw_of(cl[0])) return 1;
        SEL *sr = (SEL *)getsectiondata(mh, segs[s], "__objc_selrefs", &sz);
        if (sr && sz >= 8 && sel_isMapped(sr[0])) return 1;   /* sel_registerName copia o nome: ponteiro único = já corrigido */
    }
    return 0;
}
void _objc_map_images(unsigned count, const char *const paths[], const void *const mhdrs[]) {
    (void)paths;
    static const char *segs[] = {"__DATA", "__DATA_CONST", "__DATA_DIRTY"};
    for (unsigned i = 0; mhdrs && i < count; i++) {
        const void *mh = mhdrs[i];
        if (!mh || *(const u32 *)mh != 0xFEEDFACFu || ja_registrada(mh)) continue;
        u64 tri[3 * 48];
        u64 n = 0;
        for (u32 s = 0; s < 3; s++)
            for (u64 k = 1; k < sizeof kind_secoes / sizeof *kind_secoes && n < 48; k++) {
                u64 sz = 0;
                u8 *a = getsectiondata(mh, segs[s], kind_secoes[k], &sz);
                if (a && sz) { tri[n * 3] = (u64)a; tri[n * 3 + 1] = sz; tri[n * 3 + 2] = k; n++; }
            }
        if (nmapeadas < 64) mapeadas[nmapeadas++] = mh;
        if (n) cx_objc_boot((u64)tri, n);
    }
}

/* ================================================================ enumeração filtrada de classes
 * image: NULL = a imagem de quem chama, OBJC_DYNAMIC_CLASSES ((void *)-1) = classes registradas em tempo de execução
 * (sem class_ro_t compilado), senão o mach_header de uma imagem carregada. O enumerador é do chamador (na pilha); o
 * mOS usa só os 5 primeiros words dele. */
typedef struct { u64 pos; const void *image; const char *prefix; void *proto; cx_class_t *sub; } cx_enum_t;
static int casa(cx_enum_t *e, cx_class_t *c) {
    cx_rw_t *rw = rw_of(c);
    if (!rw || (rw->meta & 1)) return 0;
    if (e->image == (const void *)-1) { if (ro_of(c)) return 0; }
    else if (e->image && _dyld_get_image_header_containing_address(c) != e->image) return 0;
    if (e->prefix && (!rw->name || strncmp(rw->name, e->prefix, strlen(e->prefix)))) return 0;
    if (e->sub) {
        cx_class_t *s = c->super;
        while (s && s != e->sub) s = s->super;
        if (!s) return 0;
    }
    if (e->proto && !class_conformsToProtocol(c, e->proto)) return 0;
    return 1;
}
static void enum_inicia(const void *image, const char *prefix, void *proto, cx_class_t *sub, cx_enum_t *e, const void *ret) {
    e->pos = 0;
    e->image = image ? image : _dyld_get_image_header_containing_address(ret);
    if (!image && !e->image) e->image = (const void *)-1;   /* chamador fora de uma imagem Mach-O: só as dinâmicas */
    e->prefix = prefix;
    e->proto = proto;
    e->sub = sub;
}
void _objc_beginClassEnumeration(const void *image, const char *prefix, void *proto, cx_class_t *sub, void *en) {
    if (en) enum_inicia(image, prefix, proto, sub, en, __builtin_return_address(0));
}
cx_class_t *_objc_enumerateNextClass(void *en) {
    cx_enum_t *e = en;
    if (!e) return 0;
    cx_class_t **all;
    u32 n = cx_class_list(&all);
    while (e->pos < n) { cx_class_t *c = all[e->pos++]; if (casa(e, c)) return c; }
    return 0;
}
void _objc_endClassEnumeration(void *en) { if (en) ((cx_enum_t *)en)->pos = ~0ULL; }
typedef struct { void *isa; int flags, reserved; void (*invoke)(void *, cx_class_t *, BOOL *); } cx_bloco_t;
void objc_enumerateClasses(const void *image, const char *prefix, void *proto, cx_class_t *sub, void *block) {
    cx_enum_t e;
    cx_bloco_t *b = block;
    if (!b) return;
    enum_inicia(image, prefix, proto, sub, &e, __builtin_return_address(0));
    BOOL stop = NO;
    for (cx_class_t *c; !stop && (c = _objc_enumerateNextClass(&e)) != 0;) b->invoke(b, c, &stop);
}

/* ================================================================ métodos */
IMP _method_getImplementationAndName(cx_meth_t *m, SEL *name) {
    if (name) *name = m ? m->sel : 0;
    return m ? m->imp : 0;
}
/* sem ptrauth no mOS, a versão "crua" é a comum (que também limpa os caches) */
IMP _method_setImplementationRawUnsafe(cx_meth_t *m, IMP imp) { return m ? method_setImplementation(m, imp) : 0; }

/* LOOKUP_NIL (4): sem método, nil em vez do encaminhamento */
IMP objc_lookUpImpOrForward(id obj, SEL sel, cx_class_t *cls, int behavior) {
    (void)obj;
    if (!cls || !sel) return 0;
    if ((behavior & 4) && !cx_responds(cls, sel)) return 0;
    return cx_msg_lookup(cls, sel);
}

/* ================================================================ objetos raiz (NSObject sem RR próprio) */
id _objc_rootAlloc(cx_class_t *c) { return c ? class_createInstance(c, 0) : 0; }
id _objc_rootAllocWithZone(cx_class_t *c, void *zone) { (void)zone; return _objc_rootAlloc(c); }
id _objc_rootInit(id o) { return o; }
uintptr_t _objc_rootHash(id o) { return (uintptr_t)o; }
void *_objc_rootZone(id o) { (void)o; return malloc_default_zone(); }
/* -finalize só existia com GC: chamado sem GC é erro fatal, como na Apple */
void _objc_rootFinalize(id o) {
    cx_fdprintf(2, "objc[mOS]: _objc_rootFinalize chamado com a coleta de lixo desligada (%p)\n", (void *)o);
    abort();
}
id objc_retain_autorelease(id o) { return objc_autorelease(objc_retain(o)); }
/* dispatch_*_f(main, obj, _objc_deallocOnMainThreadHelper): o -dealloc de verdade, já na thread principal */
void _objc_deallocOnMainThreadHelper(void *ctx) { if (ctx) ((void (*)(id, SEL))objc_msgSend)((id)ctx, sel_registerName("dealloc")); }
/* o runtime moderno não troca o isa de objetos liberados por uma classe "freed" */
cx_class_t *_objc_getFreedObjectClass(void) { return 0; }
/* alguma classe tem o callout -_setWeaklyReferenced (o objc_storeWeak do objc.c o chama nos objetos Swift)? */
BOOL _objc_has_weak_formation_callout(void) {
    SEL s = sel_registerName("_setWeaklyReferenced");
    cx_class_t **all;
    u32 n = cx_class_list(&all);
    for (u32 i = 0; i < n; i++) {
        cx_rw_t *rw = rw_of(all[i]);
        for (u32 k = 0; rw && k < rw->nm; k++) if (rw->m[k].sel == s) return YES;
    }
    return NO;
}
/* hash estável do seletor (o do nome: o mesmo seletor dá o mesmo valor em toda execução) */
uintptr_t sel_hash(SEL s) {
    uintptr_t h = 2166136261u;
    for (const u8 *p = (const u8 *)s; p && *p; p++) { h ^= *p; h *= 16777619u; }
    return h;
}

/* ================================================================ message_ref_t (objc_msg.S: objc_msgSend*_fixup)
 * ref = {IMP, SEL}: o SEL vem como o nome do seletor; kind = 0 msgSend, 1 _fpret, 2 _fp2ret, 3 _stret, 4 Super2,
 * 5 Super2_stret. Só existe no x86_64 (o arm64 da Apple não tem as variantes _fixup). */
#if defined(__x86_64__)
extern void objc_msgSend_fpret(void), objc_msgSend_fp2ret(void), objc_msgSend_stret(void);
extern void objc_msgSendSuper2(void), objc_msgSendSuper2_stret(void);
SEL cx_objc_fixup_msgref(void **ref, int kind) {
    if (!ref) return 0;
    SEL s = sel_registerName((const char *)ref[1]);
    void *alvo = kind == 1 ? (void *)objc_msgSend_fpret : kind == 2 ? (void *)objc_msgSend_fp2ret :
                 kind == 3 ? (void *)objc_msgSend_stret : kind == 4 ? (void *)objc_msgSendSuper2 :
                 kind == 5 ? (void *)objc_msgSendSuper2_stret : (void *)objc_msgSend;
    ref[1] = (void *)s;
    ref[0] = alvo;
    return s;
}
#endif
