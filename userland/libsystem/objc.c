/*
 * mOS libSystem — runtime de Objective-C compatível com o ABI 2 da Apple (x86_64).
 *
 * Lê as seções __objc_* que o loader (kernel/compat/macho.c) passa no bloco de partida:
 * únifica seletores, realiza classes (listas de métodos normais e relativas, ivars não-frágeis),
 * anexa categorias e chama +load. objc_msgSend (objc_msg.S) consulta cx_lookup com cache por
 * classe. Seletores ausentes não derrubam o app: são registrados no log e devolvem nil, o que
 * torna a compatibilidade parcial com AppKit/Foundation muito mais tolerante.
 */
#include "objc.h"
#include "libc.h"
#include "mos_versao_os.h"

/* ================================================================ seletores */
typedef struct selent { const char *name; u32 hash; struct selent *next; } selent_t;
static selent_t *sel_tab[4096];

static u32 strhash(const char *s) { u32 h = 2166136261u; while (*s) { h ^= (u8)*s++; h *= 16777619u; } return h; }

SEL sel_registerName(const char *name) {
    if (!name) return 0;
    u32 h = strhash(name);
    for (selent_t *e = sel_tab[h & 4095]; e; e = e->next)
        if (e->hash == h && !strcmp(e->name, name)) return e->name;
    selent_t *e = malloc(sizeof *e);
    e->name = strdup(name);
    e->hash = h;
    e->next = sel_tab[h & 4095];
    sel_tab[h & 4095] = e;
    return e->name;
}
SEL sel_getUid(const char *name) { return sel_registerName(name); }
/* o seletor sem registrar: NULL se o nome nunca foi registrado */
SEL sel_lookUpByName(const char *name) {
    if (!name) return 0;
    u32 h = strhash(name);
    for (selent_t *e = sel_tab[h & 4095]; e; e = e->next)
        if (e->hash == h && !strcmp(e->name, name)) return e->name;
    return 0;
}
/* é um seletor registrado? (o ponteiro canônico, não só um nome igual) */
BOOL sel_isMapped(SEL s) {
    if (!s) return NO;
    u32 h = strhash(s);
    for (selent_t *e = sel_tab[h & 4095]; e; e = e->next) if (e->name == s) return YES;
    return NO;
}
const char *sel_getName(SEL s) { return s ? s : "<null selector>"; }
BOOL sel_isEqual(SEL a, SEL b) { return a == b; }

/* ================================================================ classes */
static cx_class_t **all_classes;
static u32 nclasses, capclasses;
void *_objc_empty_cache[2];
void *_objc_empty_vtable[2];

static cx_rw_t *rw_of(cx_class_t *c) {
    cx_rw_t *rw = c ? c->vtable : 0;
    return rw && rw->magic == RW_MAGIC ? rw : 0;
}

/* objc_depura.c: gdb_objc_realized_classes e o contador de gerações (fraco: o teste de host liga só objc.c+objcrt.c) */
void cx_objc_depura_classe(cx_class_t *c) __attribute__((weak));
static void register_class(cx_class_t *c) {
    if (nclasses == capclasses) {
        capclasses = capclasses ? capclasses * 2 : 256;
        all_classes = realloc(all_classes, capclasses * sizeof *all_classes);
    }
    all_classes[nclasses++] = c;
    if (cx_objc_depura_classe) cx_objc_depura_classe(c);
}
/* para objc_getClassList/objc_copyClassList (objcrt.c) */
u32 cx_class_list(cx_class_t ***out) { if (out) *out = all_classes; return nclasses; }

static int objc_ready;
void cx_objc_boot(u64 sects, u64 n);
static cx_class_t *lazy_class_named(const char *name);
static int nswift_lazy_any(void);
/* classes de fachada do libSystem para frameworks que o mOS não tinha (vscode_fwclasses.c): quando um framework de
 * verdade com o mesmo nome carrega depois (o WebKit.framework do mOS e o WKWebView), a busca por nome
 * (NSClassFromString, nibs, objc_getClass) fica com a de verdade; a fachada só vale se não houver outra */
#define MAX_STUB_CLASSES 1024     /* vscode_fwclasses.c (~95) + classes_corpus.c (~300) + os outros */
static cx_class_t *stub_classes[MAX_STUB_CLASSES];
static u32 nstub_classes;
void cx_mark_stub_class(cx_class_t *c) { if (c && nstub_classes < MAX_STUB_CLASSES) stub_classes[nstub_classes++] = c; }
static int is_stub_class(cx_class_t *c) {
    for (u32 i = 0; i < nstub_classes; i++) if (stub_classes[i] == c) return 1;
    return 0;
}
cx_class_t *cx_class_named(const char *name) {
    cx_class_t *stub = 0;
    for (u32 i = 0; i < nclasses; i++) {
        cx_rw_t *rw = rw_of(all_classes[i]);
        if (rw && rw->name && name && !strcmp(rw->name, name)) {   /* classe ainda sem nome (Swift genérica em realização) */
            if (nstub_classes && is_stub_class(all_classes[i])) { if (!stub) stub = all_classes[i]; continue; }
            return all_classes[i];
        }
    }
    if (stub) return stub;
    /* programa sem seções ObjC (C/Rust que só usa CoreFoundation/Security, ex.: o Codex CLI): o runtime e as
     * classes do Foundation ainda não subiram — sobe agora, como o swiftbridge.c faz, e procura de novo */
    if (!objc_ready) { cx_objc_boot(0, 0); return cx_class_named(name); }
    if (name && nswift_lazy_any()) return lazy_class_named(name);
    return 0;
}

const char *cx_class_name(cx_class_t *c) { cx_rw_t *rw = rw_of(c); return rw ? rw->name : "?"; }
u32 cx_instance_size(cx_class_t *c) { cx_rw_t *rw = rw_of(c); return rw ? rw->size : 8; }

/* o vetor de métodos cresce sem liberar o anterior: Method (class_copyMethodList, class_getInstanceMethod) é ponteiro
 * para dentro dele, e o app guarda e usa depois (method_setImplementation, method_exchangeImplementations, swizzling).
 * Com realloc, o Method velho apontava para o bloco liberado; a escrita nele caía na alocação de outra classe que
 * recebeu o bloco (o WhatsApp via os 74 métodos do WAPropertiesStore virarem lixo). Como no libobjc, Method fica
 * estável: o vetor velho continua vivo (no máximo dobra a memória das listas). */
void *mmap(void *a, unsigned long n, int prot, int flags, int fd, long off);
static void add_meth(cx_rw_t *rw, SEL sel, IMP imp, const char *types) {
    if (rw->nm == rw->capm) {
        u32 cap = rw->capm ? rw->capm * 2 : 16;
        /* EXPERIMENTO: listas grandes fora do malloc (mmap), para ver se a lista é vítima de bloco do heap dado a dois donos */
        cx_meth_t *n = cap >= 64 ? mmap(0, ((u64)cap * sizeof *n + 4095) & ~4095ULL, 3, 0x1002, -1, 0) : malloc(cap * sizeof *n);
        if (n == (void *)-1) n = malloc(cap * sizeof *n);
        if (rw->nm) memcpy(n, rw->m, rw->nm * sizeof *n);
        __atomic_store_n(&rw->m, n, __ATOMIC_RELEASE);
        rw->capm = cap;
    }
    rw->m[rw->nm].sel = sel;
    rw->m[rw->nm].imp = imp;
    rw->m[rw->nm].types = types;
    rw->nm++;
}

typedef struct { SEL sel; IMP imp; } cache_ent_t;
/* A busca lenta e os escritores do cache usam a mesma trava recursiva.
 * Assim um leitor não republica um IMP antigo após a invalidação, e os
 * concorrentes dormem no futex enquanto outra thread limpa as tabelas. */
static void rtl(void);
static void rtu(void);
static inline u32 cache_mask_of(const cache_ent_t *t) { return (u32)(u64)t[-1].sel; }
static void flush_caches(void) {
    rtl();
    for (u32 i = 0; i < nclasses; i++) {
        cx_class_t *cls[2] = {all_classes[i], all_classes[i]->isa};
        for (int k = 0; k < 2; k++) {
            cx_rw_t *rw = rw_of(cls[k]);
            if (rw && rw->cache) {   /* só os seletores: quem já leu um par segue com um IMP válido */
                cache_ent_t *t = (cache_ent_t *)rw->cache;
                for (u32 j = 0, m = cache_mask_of(t); j <= m; j++) __atomic_store_n(&t[j].sel, (SEL)0, __ATOMIC_RELAXED);
                rw->cache_used = 0;
            }
        }
    }
    rtu();
}

static void load_methods(cx_rw_t *rw, const u8 *ml) {
    if (!ml) return;
    u32 ef = *(const u32 *)ml, cnt = *(const u32 *)(ml + 4);
    int rel = (ef & 0x80000000u) != 0;
    u32 es = ef & 0xFFFC;
    if (!es) es = rel ? 12 : 24;
    for (u32 i = 0; i < cnt; i++) {
        const u8 *e = ml + 8 + (u64)i * es;
        SEL sel;
        const char *types;
        IMP imp;
        if (rel) {
            const char **selref = (const char **)(e + *(const i32 *)e);
            sel = sel_registerName(*selref);
            types = (const char *)(e + 4 + *(const i32 *)(e + 4));
            imp = (IMP)(e + 8 + *(const i32 *)(e + 8));
        } else {
            sel = sel_registerName(*(const char *const *)e);
            types = *(const char *const *)(e + 8);
            imp = *(IMP const *)(e + 16);
        }
        add_meth(rw, sel, imp, types);
    }
}

static void realize(cx_class_t *c);

/* ---- classes com retain/release próprios (RR customizado)
 * Objetos Swift (classe raiz Swift._SwiftObject do runtime Swift com interop ObjC) não passam pelo new_obj:
 * vêm do swift_allocObject, sem o objhdr_t, com a contagem dentro do objeto. Como no runtime da Apple, a
 * libobjc manda -retain/-release/-autorelease a eles. Só entram aqui classes raiz (sem superclasse) com
 * -retain no próprio método e as subclasses delas: o -retain do NSObject chama objc_retain, e encaminhar a
 * ele entraria em laço. O teste é por ponteiro da classe (sem ler a classe), porque objc_retain também
 * recebe objetos Swift sem ObjC do resto do mOS, cujo "isa" é metadata sem o formato de objc_class. */
static cx_class_t **crr_tab;
static u32 crr_mask, crr_n;
static int crr_has(cx_class_t *c) {
    if (!crr_tab || !c) return 0;
    for (u32 i = (u32)((u64)c >> 4) & crr_mask; crr_tab[i]; i = (i + 1) & crr_mask) if (crr_tab[i] == c) return 1;
    return 0;
}
static void crr_add(cx_class_t *c) {
    if (crr_has(c)) return;
    if (!crr_tab || (crr_n + 1) * 2 > crr_mask + 1) {
        cx_class_t **old = crr_tab;
        u32 om = crr_mask;
        crr_mask = old ? om * 2 + 1 : 63;
        crr_tab = calloc(crr_mask + 1, sizeof *crr_tab);
        crr_n = 0;
        if (old) { for (u32 i = 0; i <= om; i++) if (old[i]) crr_add(old[i]); free(old); }
    }
    u32 i = (u32)((u64)c >> 4) & crr_mask;
    while (crr_tab[i]) i = (i + 1) & crr_mask;
    crr_tab[i] = c;
    crr_n++;
}
/* objeto de uma classe com RR customizado (sem objhdr_t) */
static int is_crr(id o) { return o && !((u64)o & 7) && crr_has(o->isa); }
static id crr_send(id o, const char *sel);
static void note_crr(cx_class_t *c, cx_rw_t *rw) {
    if (rw->meta) return;
    if (c->super) { if (crr_has(c->super)) crr_add(c); return; }
    SEL r = sel_registerName("retain");
    for (u32 i = 0; i < rw->nm; i++) if (rw->m[i].sel == r) { crr_add(c); return; }
}

static void realize_ro(cx_class_t *c) {
    const u8 *ro = (const u8 *)(c->data & ~7ULL);
    if (!ro) return;
    u32 flags = *(const u32 *)ro, start = *(const u32 *)(ro + 4), size = *(const u32 *)(ro + 8);
    cx_rw_t *rw = calloc(1, sizeof *rw);
    rw->magic = RW_MAGIC;
    rw->cls = c;
    rw->meta = flags & 1;
    rw->name = *(const char *const *)(ro + 24);
    c->vtable = rw;                     /* antes de realizar a superclasse: evita recursão em ciclos */
    if (c->super) realize(c->super);
    if (c->isa && c->isa != c) realize(c->isa);
    if (!rw->meta) {
        u32 super_size = c->super ? cx_instance_size(c->super) : 0;
        const u8 *iv = *(const u8 *const *)(ro + 48);
        if (super_size > start) {
            u32 delta = (super_size - start + 7) & ~7u;
            if (iv) {
                u32 ies = *(const u32 *)iv & 0xFFFF, icnt = *(const u32 *)(iv + 4);
                for (u32 i = 0; i < icnt; i++) {
                    u32 *off = *(u32 *const *)(iv + 8 + (u64)i * ies);
                    if (off) *off += delta;
                }
            }
            size += delta;
        }
        rw->size = size < 8 ? 8 : size;
        if (iv) {
            u32 ies = *(const u32 *)iv & 0xFFFF, icnt = *(const u32 *)(iv + 4);
            rw->ivars = calloc(icnt ? icnt : 1, sizeof *rw->ivars);
            for (u32 i = 0; i < icnt; i++) {
                const u8 *e = iv + 8 + (u64)i * ies;
                rw->ivars[i].offset = *(u32 *const *)e;
                rw->ivars[i].name = *(const char *const *)(e + 8);
                rw->ivars[i].type = *(const char *const *)(e + 16);
            }
            rw->nivars = icnt;
        }
        const u8 *pl = *(const u8 *const *)(ro + 64);
        if (pl) {
            u32 pes = *(const u32 *)pl, pcnt = *(const u32 *)(pl + 4);
            rw->props = calloc(pcnt ? pcnt : 1, sizeof *rw->props);
            for (u32 i = 0; i < pcnt; i++) {
                rw->props[i].name = *(const char *const *)(pl + 8 + (u64)i * pes);
                rw->props[i].attrs = *(const char *const *)(pl + 16 + (u64)i * pes);
            }
            rw->nprops = pcnt;
        }
        register_class(c);
    }
    load_methods(rw, *(const u8 *const *)(ro + 32));
    note_crr(c, rw);
}

/* Classe Swift cujo layout só sai em tempo de execução (campo de tipo resiliente, superclasse resiliente):
 * o compilador marca o class_ro_t com RO_HAS_SWIFT_INITIALIZER (bit 6) e põe o inicializador de metadata logo
 * depois do baseProperties (ro + 72). Como no realizeClassMaybeSwift da Apple, quem realiza é o Swift: o
 * inicializador calcula o layout (instanceStart/instanceSize e as variáveis de offset dos ivars) e volta por
 * _objc_realizeClassFromSwift, que realiza com o ro já atualizado. Realizar antes disso (o mOS realiza o
 * __objc_classlist na carga) deixava tamanho e offsets estáticos: objetos curtos e campos lidos no lugar errado. */
static cx_class_t *swift_init_busy[16];
static u32 nswift_init_busy;
/* Como na Apple, essas classes ficam para o primeiro uso (mensagem, objc_getClass, subclasse): inicializá-las na
 * carga puxaria tipos de bibliotecas que o app talvez nem use. As categorias delas esperam a realização. */
static cx_class_t **swift_lazy;
static u32 nswift_lazy, capswift_lazy;
/* trava do runtime (runtimeLock do libobjc), recursiva: realização de classe, anexo de categoria, class_addMethod e a
 * busca lenta de método. Sem ela, duas threads que usavam uma classe Swift pela primeira vez anexavam as categorias
 * ao mesmo tempo (dois realloc do mesmo rw->m: a lista ficava no bloco liberado, seletores lixo) e o leitor via o rw
 * publicado antes dos métodos (realize_ro põe c->vtable antes de carregá-los): "ainda não implementado" falso.
 * Como no libobjc, a chamada ao inicializador Swift sai da trava (ele espera a metadata de outras threads). */
int cx_futex_wait(volatile int *w, int expected, long ms);
int cx_futex_wake(volatile int *w, int n);
void *pthread_self(void);
static volatile int rt_trava;
static void *volatile rt_dono;
static u32 rt_prof;
static void rtl(void) {
    void *eu = pthread_self();
    if (rt_dono == eu) { rt_prof++; return; }
    int c = __sync_val_compare_and_swap(&rt_trava, 0, 1);
    if (c) {
        if (c != 2) c = __sync_lock_test_and_set(&rt_trava, 2);
        while (c) { cx_futex_wait(&rt_trava, 2, -1); c = __sync_lock_test_and_set(&rt_trava, 2); }
    }
    rt_dono = eu; rt_prof = 1;
}
static void rtu(void) {
    if (--rt_prof) return;
    rt_dono = 0;
    if (__sync_fetch_and_sub(&rt_trava, 1) != 1) { rt_trava = 0; cx_futex_wake(&rt_trava, 1); }
}
/* solta a trava inteira (todas as voltas) e devolve a profundidade, para rt_volta */
static u32 rt_solta(void) { u32 d = (rt_dono == pthread_self()) ? rt_prof : 0; if (d) { rt_prof = 1; rtu(); } return d; }
static void rt_volta(u32 d) { if (d) { rtl(); rt_prof = d; } }
static const u8 **lazy_cats;
static u32 nlazy_cats, caplazy_cats;
static void attach_category(const u8 *cat);
static int needs_swift_init(cx_class_t *c) {
    const u8 *ro = c ? (const u8 *)(c->data & ~7ULL) : 0;
    return ro && (*(const u32 *)ro & (1u << 6)) && !(*(const u32 *)ro & 1) && *(void *const *)(ro + 72);
}
static void push_ptr(void ***arr, u32 *n, u32 *cap, void *p) {
    if (*n == *cap) { *cap = *cap ? *cap * 2 : 64; *arr = realloc(*arr, *cap * sizeof **arr); }
    (*arr)[(*n)++] = p;
}
static void attach_category_to(const u8 *cat, cx_class_t *c);
/* categorias à espera da classe `was` (o endereço estático da classe Swift) vão para c: a mesma classe ou a metadata que
 * o runtime Swift recolocou noutro endereço (superclasse resiliente) */
static void attach_lazy_cats_from(cx_class_t *c, cx_class_t *was) {
    for (u32 i = 0; i < nlazy_cats; i++)
        if (lazy_cats[i] && *(cx_class_t *const *)(lazy_cats[i] + 8) == was) { const u8 *cat = lazy_cats[i]; lazy_cats[i] = 0; attach_category_to(cat, c); }
}
static void attach_lazy_cats(cx_class_t *c) { attach_lazy_cats_from(c, c); }
static void realize(cx_class_t *c) {
    if (!c || rw_of(c)) return;
    rtl();
    if (rw_of(c)) { rtu(); return; }                      /* outra thread acabou de realizar */
    if (needs_swift_init(c) && nswift_init_busy < 16) {
        const u8 *ro = (const u8 *)(c->data & ~7ULL);
        int busy = 0;
        for (u32 i = 0; i < nswift_init_busy; i++) if (swift_init_busy[i] == c) busy = 1;
        cx_class_t *(*init)(cx_class_t *, void *) = *(cx_class_t *(*const *)(cx_class_t *, void *))(ro + 72);
        if (!busy) {
            swift_init_busy[nswift_init_busy++] = c;
            u32 d = rt_solta();                           /* o Swift volta por _objc_realizeClassFromSwift */
            init(c, 0);
            rt_volta(d);
            for (u32 i = nswift_init_busy; i-- > 0;) if (swift_init_busy[i] == c) { swift_init_busy[i] = swift_init_busy[--nswift_init_busy]; break; }
            if (rw_of(c)) { attach_lazy_cats(c); rtu(); return; }
        }
    }
    realize_ro(c);
    if (nlazy_cats && rw_of(c)) attach_lazy_cats(c);
    rtu();
}
static int nswift_lazy_any(void) { return nswift_lazy != 0; }
/* classe ainda não realizada por nome (objc_getClass/NSClassFromString de uma classe Swift pendente) */
static cx_class_t *lazy_class_named(const char *name) {
    for (u32 i = 0; i < nswift_lazy; i++) {
        cx_class_t *c = swift_lazy[i];
        if (!c || rw_of(c)) continue;
        const u8 *ro = (const u8 *)(c->data & ~7ULL);
        const char *n = ro ? *(const char *const *)(ro + 24) : 0;
        if (n && !strcmp(n, name)) { realize(c); return rw_of(c) ? c : 0; }
    }
    return 0;
}

cx_class_t *cx_define_class(cx_class_t *cls, cx_class_t *meta, const char *name, cx_class_t *super, u32 extra) {
    cx_rw_t *rw = calloc(1, sizeof *rw), *mrw = calloc(1, sizeof *mrw);
    rw->magic = mrw->magic = RW_MAGIC;
    rw->name = mrw->name = name;
    rw->cls = cls;
    mrw->cls = meta;
    mrw->meta = 1;
    u32 base = super ? cx_instance_size(super) : 8;
    rw->size = (base + extra + 7) & ~7u;
    cls->isa = meta;
    cls->super = super;
    cls->vtable = rw;
    cls->cache = _objc_empty_cache;
    meta->vtable = mrw;
    meta->cache = _objc_empty_cache;
    if (super) {
        cx_class_t *root = super;
        while (root->super) root = root->super;
        meta->isa = root->isa;
        meta->super = super->isa;
    } else {
        meta->isa = meta;
        meta->super = cls;
    }
    register_class(cls);
    return cls;
}

void cx_add_method(cx_class_t *cls, const char *sel, void *imp) {
    if (!rw_of(cls)) { cx_fdprintf(2, "objc: classe não definida ao adicionar -%s\n", sel); return; }
    add_meth(rw_of(cls), sel_registerName(sel), (IMP)imp, "@@:");
}
void cx_add_cmethod(cx_class_t *cls, const char *sel, void *imp) { add_meth(rw_of(cls->isa), sel_registerName(sel), (IMP)imp, "@@:"); }

/* tipos (codificação ObjC) de um método, procurando nas superclasses */
const char *cx_method_types(cx_class_t *c, SEL sel) {
    for (; c; c = c->super) {
        cx_rw_t *rw = rw_of(c);
        if (!rw) continue;
        for (u32 i = rw->nm; i-- > 0;) if (rw->m[i].sel == sel) return rw->m[i].types;
    }
    return 0;
}

/* ================================================================ busca de métodos */
static IMP find_method(cx_class_t *c, SEL sel) {
    for (; c; c = c->super) {
        cx_rw_t *rw = rw_of(c);
        if (!rw) { realize(c); rw = rw_of(c); }
        if (!rw) continue;
        for (u32 i = rw->nm; i-- > 0;) if (rw->m[i].sel == sel) return rw->m[i].imp;
    }
    return 0;
}

/* cache de métodos lido sem trava por todas as threads (objc_msgSend): a tabela é uma alocação só, com a máscara
 * na entrada [-1], e é publicada inteira (store release) — o leitor usa a máscara da tabela que leu, nunca uma
 * tabela já liberada (a velha fica: no máximo dobra a memória do cache) nem um seletor sem o IMP (o IMP é gravado
 * antes). Os escritores usam a trava do runtime. Antes, com o Swift Concurrency e o GCD em
 * várias threads, o leitor via o seletor com IMP 0 ("ainda não implementado" falso) ou caía no vetor liberado. */
static void cache_put(cx_rw_t *rw, SEL sel, IMP imp) {
    cache_ent_t *t = (cache_ent_t *)rw->cache;
    u32 m = t ? cache_mask_of(t) : 0;
    if (t) {                                              /* outra thread já pôs */
        for (u32 i = (u32)((u64)sel >> 3) & m; t[i].sel; i = (i + 1) & m)
            if (t[i].sel == sel) return;
    }
    if (!t || (rw->cache_used + 1) * 4 > (m + 1) * 3) {
        u32 nm = t ? (m + 1) * 2 : 16, used = 0;
        cache_ent_t *n = (cache_ent_t *)calloc(nm + 1, sizeof *n) + 1;
        n[-1].sel = (SEL)(u64)(nm - 1);
        if (t)
            for (u32 k = 0; k <= m; k++) {
                SEL s2 = __atomic_load_n(&t[k].sel, __ATOMIC_ACQUIRE);
                if (!s2) continue;
                u32 i = (u32)((u64)s2 >> 3) & (nm - 1);
                while (n[i].sel) i = (i + 1) & (nm - 1);
                n[i].imp = t[k].imp; n[i].sel = s2; used++;
            }
        rw->cache_used = used;
        rw->cache_mask = nm - 1;
        __atomic_store_n(&rw->cache, (void *)n, __ATOMIC_RELEASE);
        t = n; m = nm - 1;
    }
    u32 i = (u32)((u64)sel >> 3) & m;
    while (t[i].sel) i = (i + 1) & m;
    t[i].imp = imp;
    __atomic_store_n(&t[i].sel, sel, __ATOMIC_RELEASE);
    rw->cache_used++;
}

static id missing_imp(id self, SEL sel);
static void *missing_stret(void *ret, id self, SEL sel);

static void maybe_initialize(cx_class_t *meta);

IMP cx_lookup(cx_class_t *c, SEL sel) {
    cx_rw_t *rw = rw_of(c);
    if (!rw) { realize(c); rw = rw_of(c); if (!rw) return (IMP)missing_imp; }
    if (rw->meta && !(rw->magic & 0)) maybe_initialize(c);
    const cache_ent_t *t = __atomic_load_n((cache_ent_t *const *)&rw->cache, __ATOMIC_ACQUIRE);
    if (t) {
        u32 m = cache_mask_of(t);
        for (u32 i = (u32)((u64)sel >> 3) & m;; i = (i + 1) & m) {
            SEL s2 = __atomic_load_n(&t[i].sel, __ATOMIC_ACQUIRE);
            if (!s2) break;
            if (s2 == sel) { IMP r = t[i].imp; if (r) return r; break; }
        }
    }
    rtl();                                                /* espera realização/anexo em andamento */
    IMP imp = find_method(c, sel);
    if (imp) cache_put(rw, sel, imp);
    rtu();
    return imp;
}

/* +resolveInstanceMethod: / +resolveClassMethod: (resolução dinâmica, como no runtime da Apple): na falta do método,
 * a classe pode acrescentá-lo (class_addMethod) e devolver YES; aí a busca é refeita. Usado por @dynamic
 * (WhatsApp: preferências), Core Data e proxies. Uma resolução por vez por seletor (evita laço). */
static IMP resolve_and_lookup(cx_class_t *c, SEL sel) {
    static SEL busy[8];
    static u32 nbusy;
    if (!c || !sel || nbusy >= 8) return 0;
    for (u32 i = 0; i < nbusy; i++) if (busy[i] == sel) return 0;
    cx_rw_t *rw = rw_of(c);
    if (!rw) return 0;
    int meta = rw->meta & 1;
    id target = (id)c;
    if (meta) {                                           /* a classe cuja metaclasse é c */
        target = 0;
        for (u32 k = 0; k < nclasses; k++) if (all_classes[k]->isa == c) { target = (id)all_classes[k]; break; }
        if (!target) return 0;
    }
    SEL rs = sel_registerName(meta ? "resolveClassMethod:" : "resolveInstanceMethod:");
    IMP r = cx_lookup(target->isa, rs);
    if (!r) return 0;
    busy[nbusy++] = sel;
    BOOL ok = ((BOOL (*)(id, SEL, SEL))r)(target, rs, sel);
    nbusy--;
    return ok ? cx_lookup(c, sel) : 0;
}

/* _objc_msgForward (objc_forward.S) preserva os argumentos. Só entra quando a classe
 * implementa forwardInvocation:, methodSignatureForSelector: ou forwardingTargetForSelector:.
 * NSObject continua no missing_imp. O IMP não vai para o cache: não é um método da classe. */
extern void _objc_msgForward(void);
static int class_forwards(cx_class_t *c) {
    if (!c) return 0;
    static SEL fwd, sig, tgt;
    if (!fwd) {
        fwd = sel_registerName("forwardInvocation:");
        sig = sel_registerName("methodSignatureForSelector:");
        tgt = sel_registerName("forwardingTargetForSelector:");
    }
    IMP a = cx_lookup(c, fwd), b = cx_lookup(c, sig), d = cx_lookup(c, tgt);
    return (a && a != (IMP)missing_imp) || (b && b != (IMP)missing_imp) || (d && d != (IMP)missing_imp);
}

/* objc_setForwardHandler: para onde vai a mensagem que ninguém entende (na Apple, o destino do _objc_msgForward;
 * o CoreFoundation põe o dele). O padrão do mOS é o aviso + nil de sempre (missing_imp/missing_stret). */
void *_objc_forward_handler = (void *)missing_imp;
void *_objc_forward_stret_handler = (void *)missing_stret;
void objc_setForwardHandler(void *fwd, void *fwd_stret) {
    _objc_forward_handler = fwd ? fwd : (void *)missing_imp;
    _objc_forward_stret_handler = fwd_stret ? fwd_stret : (void *)missing_stret;
}

/* instrumentObjcMessageSends(YES): cada envio vai para /tmp/msgSends-<pid> ("+|- Classe Classe-que-implementa
 * seletor"), como na Apple. Liga e desliga em tempo de execução; desligado custa um teste por envio. */
static volatile int msg_log_on;
static int msg_log_fd = -1;
int getpid(void);
void instrumentObjcMessageSends(BOOL flag) {
    if (flag && msg_log_fd < 0) {
        char path[40] = "/tmp/msgSends-", dig[12];
        u32 pid = (u32)getpid(), nd = 0, k = 14;
        do { dig[nd++] = (char)('0' + pid % 10); pid /= 10; } while (pid && nd < 11);
        while (nd) path[k++] = dig[--nd];
        path[k] = 0;
        msg_log_fd = open(path, MAC_O_WRONLY | MAC_O_CREAT | MAC_O_APPEND, 0644);
    }
    msg_log_on = flag && msg_log_fd >= 0;
}
static void msg_log(cx_class_t *c, SEL sel) {
    static volatile int busy;
    if (busy) return;                                    /* o próprio log não manda mensagens, mas evita reentrar */
    busy = 1;
    cx_rw_t *rw = rw_of(c);
    cx_class_t *impl = c;
    for (; impl; impl = impl->super) {
        cx_rw_t *r = rw_of(impl);
        u32 k = 0;
        for (; r && k < r->nm; k++) if (r->m[k].sel == sel) break;
        if (r && k < r->nm) break;
    }
    cx_fdprintf(msg_log_fd, "%c %s %s %s\n", rw && (rw->meta & 1) ? '+' : '-', rw ? rw->name : "?",
                impl ? cx_class_name(impl) : "?", sel ? sel : "?");
    busy = 0;
}

/* chamados por objc_msgSend (objc_msg.S) */
IMP cx_msg_lookup(cx_class_t *c, SEL sel) {
    if (msg_log_on) msg_log(c, sel);
    IMP i = cx_lookup(c, sel);
    if (!i) i = resolve_and_lookup(c, sel);
    if (i) return i;
    if (class_forwards(c)) return (IMP)_objc_msgForward;
    return (IMP)_objc_forward_handler;
}
IMP cx_msg_lookup_stret(cx_class_t *c, SEL sel) {
    if (msg_log_on) msg_log(c, sel);
    IMP i = cx_lookup(c, sel);
    if (!i) i = resolve_and_lookup(c, sel);
    return i ? i : (IMP)_objc_forward_stret_handler;
}

BOOL cx_responds(cx_class_t *c, SEL sel) { return cx_lookup(c, sel) != 0 || resolve_and_lookup(c, sel) != 0; }
BOOL cx_is_subclass(cx_class_t *c, cx_class_t *of) { for (; c; c = c->super) if (c == of) return YES; return NO; }

/* _objc_addWillInitializeClassFunc: avisados antes do +initialize de cada classe (e, no registro, das classes já
 * inicializadas), como na Apple; até 32 funções */
typedef void (*cx_willinit_t)(void *ctx, cx_class_t *cls);
static struct { cx_willinit_t f; void *ctx; } willinit[32];
static u32 nwillinit;
static void will_initialize(cx_class_t *meta) {
    for (u32 k = 0; k < nclasses; k++)
        if (all_classes[k]->isa == meta) { for (u32 i = 0; i < nwillinit; i++) willinit[i].f(willinit[i].ctx, all_classes[k]); return; }
}
void _objc_addWillInitializeClassFunc(cx_willinit_t f, void *ctx) {
    if (!f || nwillinit == 32) return;
    u32 me = nwillinit;
    willinit[me].f = f;
    willinit[me].ctx = ctx;
    nwillinit++;
    for (u32 k = 0; k < nclasses; k++) {
        cx_rw_t *mrw = rw_of(all_classes[k]->isa);
        if (mrw && (mrw->meta & 2)) f(ctx, all_classes[k]);
    }
}

/* +initialize: uma vez por classe, na primeira mensagem a ela, como no libobjc: a superclasse antes, e o método pode
 * ser herdado (a raiz do Kotlin/Native define +initialize e é nele que cada subclasse ganha os métodos dela) */
static void maybe_initialize(cx_class_t *meta) {
    cx_rw_t *mrw = rw_of(meta);
    if (!mrw || mrw->magic != RW_MAGIC || !(mrw->meta & 1) || (mrw->meta & 2)) return;
    mrw->meta |= 2;
    if (meta->super) maybe_initialize(meta->super);      /* metaclasse da superclasse (a da raiz aponta à classe: sai) */
    if (nwillinit) will_initialize(meta);
    SEL s = sel_registerName("initialize");
    IMP imp = 0;
    for (cx_class_t *m = meta; m && !imp; m = m->super) {
        cx_rw_t *r = rw_of(m);
        if (!r || !(r->meta & 1)) break;
        for (u32 i = r->nm; i-- > 0;) if (r->m[i].sel == s) { imp = r->m[i].imp; break; }
    }
    if (!imp) return;
    /* o objeto-classe é a instância cujo isa é esta metaclasse */
    for (u32 k = 0; k < nclasses; k++)
        if (all_classes[k]->isa == meta) { ((void (*)(id, SEL))imp)((id)all_classes[k], s); break; }
}

static const char *warned[256];
static u32 nwarned;
static void warn_missing(id self, SEL sel) {
    for (u32 i = 0; i < nwarned; i++) if (warned[i] == sel) return;
    if (nwarned < 256) warned[nwarned++] = sel;
    cx_class_t *c = self ? self->isa : 0;
    cx_rw_t *rw = rw_of(c);
    cx_fdprintf(2, "objc[mOS]: %c[%s %s] ainda não implementado no mOS (devolvendo nil)\n",
                rw && rw->meta ? '+' : '-', rw ? rw->name : "?", sel ? sel : "?");
    { extern void cx_pilha_stderr(const char *); cx_pilha_stderr("objc[mOS]: faltando"); }
    /* o estado da classe que recebeu a mensagem (class_ro_t, métodos, homônimas, seletor canônico): uma linha por
     * seletor que falta, para separar método que o app não tem de método que a realização perdeu */
    const u8 *ro = c ? (const u8 *)(c->data & ~7ULL) : 0;
    const u8 *ml = ro ? *(const u8 *const *)(ro + 32) : 0;
    if (rw && !rw->meta) {
        int mesmo_nome = -1;   /* método com o mesmo nome guardado sob outro ponteiro de seletor? */
#define DIAG_PTR_OK(p) ((u64)(p) > 0x100000 && (u64)(p) < 0x800000000000ULL)
        for (u32 k = 0; k < rw->nm && sel && DIAG_PTR_OK(rw->m); k++)
            if (DIAG_PTR_OK(rw->m[k].sel) && rw->m[k].sel != sel && !strcmp(rw->m[k].sel, sel)) { mesmo_nome = (int)k; break; }
        cx_fdprintf(2, "objc[mOS]:   seletor %p registrado %d; mesmo nome com outro ponteiro: %d (%p)\n", (void *)sel, sel_isMapped(sel),
                    mesmo_nome, mesmo_nome >= 0 ? (void *)rw->m[mesmo_nome].sel : 0);
        u32 iguais = 0;
        for (u32 k = 0; k < nclasses; k++) {   /* classe ainda não realizada: rw_of devolve o cache cru */
            cx_rw_t *o = rw_of(all_classes[k]);
            if (DIAG_PTR_OK(o) && DIAG_PTR_OK(o->name) && rw->name && !strcmp(o->name, rw->name)) iguais++;
        }
        cx_fdprintf(2, "objc[mOS]:   classe %p data %p ro.flags %x métodos-ro %p (%u) rw.nm %u rw.cls %p super %p swift-init %d com-o-nome %u: %s %s %s\n",
                    (void *)c, (void *)c->data, ro ? *(const u32 *)ro : 0, (void *)ml, ml ? *(const u32 *)(ml + 4) : 0, rw->nm, (void *)rw->cls, (void *)c->super,
                    needs_swift_init(c), iguais, rw->nm > 0 && DIAG_PTR_OK(rw->m[0].sel) ? rw->m[0].sel : "", rw->nm > 1 && DIAG_PTR_OK(rw->m[1].sel) ? rw->m[1].sel : "",
                    rw->nm > 2 && DIAG_PTR_OK(rw->m[2].sel) ? rw->m[2].sel : "");
        if (ro) cx_fdprintf(2, "objc[mOS]:   tamanho: rw %u ro.start %u ro.size %u swift(meta+0x30) %u alinh %u\n", rw->size,
                            *(const u32 *)(ro + 4), *(const u32 *)(ro + 8), (c->data & 3) ? *(const u32 *)((const u8 *)c + 0x30) : 0,
                            (c->data & 3) ? (u32)*(const u16 *)((const u8 *)c + 0x34) : 0);
        if (DIAG_PTR_OK(rw->m))
            cx_fdprintf(2, "objc[mOS]:   rw %p magic %x m %p cap %u: [0] %p %p %p [7] %p %p [24] %p %p\n", (void *)rw, rw->magic, (void *)rw->m, rw->capm,
                        (void *)rw->m[0].sel, (void *)rw->m[0].imp, (void *)rw->m[0].types, rw->nm > 7 ? (void *)rw->m[7].sel : 0, rw->nm > 7 ? (void *)rw->m[7].imp : 0,
                        rw->nm > 24 ? (void *)rw->m[24].sel : 0, rw->nm > 24 ? (void *)rw->m[24].imp : 0);
    }
}
static id missing_imp(id self, SEL sel) { warn_missing(self, sel); return 0; }
static void *missing_stret(void *ret, id self, SEL sel) { warn_missing(self, sel); memset(ret, 0, 32); return ret; }

/* ================================================================ API pública do runtime */
cx_class_t *object_getClass(id o) { return o ? o->isa : 0; }
cx_class_t *object_setClass(id o, cx_class_t *c) { cx_class_t *old = o ? o->isa : 0; if (o) o->isa = c; return old; }
const char *object_getClassName(id o) { return o ? cx_class_name(o->isa) : "nil"; }
const char *class_getName(cx_class_t *c) { return c ? cx_class_name(c) : "nil"; }
cx_class_t *class_getSuperclass(cx_class_t *c) { return c ? c->super : 0; }
u64 class_getInstanceSize(cx_class_t *c) {
    if (!c) return 0;
    /* +alloc pode ter realizado apenas a metaclasse. O layout da instância
     * Swift só está disponível depois de chamar o inicializador da classe. */
    if (!rw_of(c)) realize(c);
    return (cx_instance_size(c) + 7ULL) & ~7ULL;
}
BOOL class_isMetaClass(cx_class_t *c) { cx_rw_t *rw = rw_of(c); return rw && (rw->meta & 1); }
BOOL class_respondsToSelector(cx_class_t *c, SEL s) { return c && cx_lookup(c, s) != 0; }
static cx_class_t *class_by_hook(const char *name);
cx_class_t *objc_getClass(const char *name) { cx_class_t *c = cx_class_named(name); return c ? c : class_by_hook(name); }
cx_class_t *objc_lookUpClass(const char *name) { return objc_getClass(name); }
cx_class_t *objc_getMetaClass(const char *name) { cx_class_t *c = cx_class_named(name); return c ? c->isa : 0; }
cx_class_t *objc_getRequiredClass(const char *name) { return cx_class_named(name); }
IMP class_getMethodImplementation(cx_class_t *c, SEL s) { return cx_msg_lookup(c, s); }
IMP class_getMethodImplementation_stret(cx_class_t *c, SEL s) { return cx_msg_lookup_stret(c, s); }

typedef struct { SEL name; const char *types; IMP imp; } method_t;
static method_t *method_of(cx_class_t *c, SEL s) {
    for (; c; c = c->super) {
        cx_rw_t *rw = rw_of(c);
        if (!rw) continue;
        for (u32 i = rw->nm; i-- > 0;) if (rw->m[i].sel == s) return (method_t *)&rw->m[i];
    }
    return 0;
}
/* cx_meth_t = {sel, imp, types}: method_* traduzem */
void *class_getInstanceMethod(cx_class_t *c, SEL s) { return method_of(c, s); }
void *class_getClassMethod(cx_class_t *c, SEL s) { return c ? method_of(c->isa, s) : 0; }
SEL method_getName(cx_meth_t *m) { return m ? m->sel : 0; }
IMP method_getImplementation(cx_meth_t *m) { return m ? m->imp : 0; }
const char *method_getTypeEncoding(cx_meth_t *m) { return m ? m->types : 0; }
/* objc_method_description é {name, types}; o cx_meth_t tem o IMP no meio. Uma descrição por método, guardada
 * para o ponteiro continuar válido como na Apple (aponta para dentro do método). */
typedef struct { SEL name; const char *types; } cx_mdesc_t;
typedef struct { cx_meth_t *m; cx_mdesc_t d; } cx_mdesc_ent_t;
static cx_mdesc_ent_t *mdesc_tab;
static u32 mdesc_cap, mdesc_n;
cx_mdesc_t *method_getDescription(cx_meth_t *m) {
    if (!m) return 0;
    if (mdesc_n * 2 >= mdesc_cap) {
        u32 ncap = mdesc_cap ? mdesc_cap * 2 : 256;
        cx_mdesc_ent_t *nt = calloc(ncap, sizeof *nt);
        if (!nt) return 0;
        for (u32 i = 0; i < mdesc_cap; i++) {
            if (!mdesc_tab[i].m) continue;
            u32 h = (u32)(((u64)mdesc_tab[i].m >> 3) & (ncap - 1));
            while (nt[h].m) h = (h + 1) & (ncap - 1);
            nt[h] = mdesc_tab[i];
        }
        free(mdesc_tab);
        mdesc_tab = nt;
        mdesc_cap = ncap;
    }
    u32 h = (u32)(((u64)m >> 3) & (mdesc_cap - 1));
    while (mdesc_tab[h].m && mdesc_tab[h].m != m) h = (h + 1) & (mdesc_cap - 1);
    if (!mdesc_tab[h].m) { mdesc_tab[h].m = m; mdesc_n++; }
    mdesc_tab[h].d.name = m->sel;      /* sel e types podem mudar (method_setImplementation não mexe neles) */
    mdesc_tab[h].d.types = m->types;
    return &mdesc_tab[h].d;
}
extern uintptr_t objc_debug_methodSetImplementationCallCount __attribute__((weak));   /* objc_depura.c */
/* Method de um vetor que já cresceu (add_meth guarda o velho): a entrada viva é a da lista atual da classe dona,
 * com o mesmo seletor e o mesmo types. Procura só quando m não está numa lista atual (raro: swizzling cedo). */
static cx_meth_t *meth_live(cx_meth_t *m) {
    if (!m) return 0;
    cx_meth_t *achado = 0;
    rtl();
    for (u32 k = 0; k < nclasses && !achado; k++)
        for (int meta = 0; meta < 2 && !achado; meta++) {
            cx_class_t *c = meta ? all_classes[k]->isa : all_classes[k];
            cx_rw_t *rw = c ? rw_of(c) : 0;
            if (!rw || !rw->m) continue;
            if (m >= rw->m && m < rw->m + rw->nm) { achado = m; break; }
        }
    for (u32 k = 0; k < nclasses && !achado; k++)
        for (int meta = 0; meta < 2 && !achado; meta++) {
            cx_class_t *c = meta ? all_classes[k]->isa : all_classes[k];
            cx_rw_t *rw = c ? rw_of(c) : 0;
            if (!rw || !rw->m || rw->capm <= 16) continue;      /* lista que nunca cresceu não tem cópia velha */
            for (u32 i = 0; i < rw->nm; i++)
                if (rw->m[i].sel == m->sel && rw->m[i].types == m->types && rw->m[i].imp == m->imp) { achado = &rw->m[i]; break; }
        }
    rtu();
    return achado ? achado : m;
}
IMP method_setImplementation(cx_meth_t *m, IMP imp) {
    if (!m) return 0;
    cx_meth_t *v = meth_live(m);
    IMP o = v->imp;
    v->imp = imp;
    m->imp = imp;
    if (&objc_debug_methodSetImplementationCallCount) __sync_fetch_and_add(&objc_debug_methodSetImplementationCallCount, 1);
    flush_caches();
    return o;
}
void method_exchangeImplementations(cx_meth_t *a, cx_meth_t *b) {
    if (!a || !b) return;
    cx_meth_t *va = meth_live(a), *vb = meth_live(b);
    IMP t = va->imp; va->imp = vb->imp; vb->imp = t;
    a->imp = va->imp; b->imp = vb->imp;
    flush_caches();
}
BOOL class_addMethod(cx_class_t *c, SEL s, IMP imp, const char *types) {
    cx_rw_t *rw = rw_of(c);
    if (!rw) return NO;
    rtl();
    for (u32 i = 0; i < rw->nm; i++) if (rw->m[i].sel == s) { rtu(); return NO; }
    /* Ausências não entram no cache. Só uma implementação herdada pode
     * ter sido memorizada para este seletor na classe ou nas subclasses. */
    int herdado = c->super && find_method(c->super, s);
    add_meth(rw, s, imp, types);
    if (herdado) flush_caches();
    rtu();
    return YES;
}
IMP class_replaceMethod(cx_class_t *c, SEL s, IMP imp, const char *types) {
    cx_rw_t *rw = rw_of(c);
    if (!rw) return 0;
    rtl();
    for (u32 i = 0; i < rw->nm; i++) if (rw->m[i].sel == s) { IMP o = rw->m[i].imp; rw->m[i].imp = imp; rtu(); flush_caches(); return o; }
    add_meth(rw, s, imp, types);
    rtu();
    flush_caches();
    return 0;
}

/* classes criadas em tempo de execução */
cx_class_t *objc_allocateClassPair(cx_class_t *super, const char *name, u64 extra) {
    if (cx_class_named(name)) return 0;
    cx_class_t *c = calloc(1, sizeof *c + extra), *m = calloc(1, sizeof *m);
    cx_define_class(c, m, strdup(name), super, 0);
    return c;
}
void objc_registerClassPair(cx_class_t *c) { (void)c; }
/* objc_initializeClassPair: como o allocate, na memória de quem chama (o Swift monta assim classes ObjC próprias) */
cx_class_t *objc_initializeClassPair(cx_class_t *super, const char *name, cx_class_t *c, cx_class_t *m) {
    if (!c || !m || !name || cx_class_named(name)) return 0;
    c->data = 0;                                   /* como o libobjc: o conteúdo anterior da memória não vale */
    m->data = 0;
    cx_define_class(c, m, strdup(name), super, 0);
    return c;
}
/* layout de ivars fortes/fracos (o do class_ro_t compilado, +16 e +56); classe criada em tempo de execução não tem */
static const u8 *class_ro_of(cx_class_t *c) {
    if (!c) return 0;
    u64 d = c->data & ~7ULL;
    return d >= 0x1000 ? (const u8 *)d : 0;
}
/* class_setIvarLayout/class_setWeakIvarLayout: só em classe em construção (sem class_ro_t compilado), como na Apple;
 * o layout fica numa tabela à parte (o rw do mOS não tem os campos) */
static struct { cx_class_t *c; u8 *forte, *fraco; } *layouts;
static u32 nlayouts, caplayouts;
static u8 *layout_dup(const u8 *l) {
    if (!l) return 0;
    size_t n = 0;
    while (l[n]) n++;
    u8 *d = malloc(n + 1);
    if (d) memcpy(d, l, n + 1);
    return d;
}
static void layout_set(cx_class_t *c, const u8 *l, int fraco) {
    if (!c) return;
    if (class_ro_of(c)) { cx_fdprintf(2, "objc[mOS]: class_set%sIvarLayout em %s, que já está compilada: ignorado\n", fraco ? "Weak" : "", cx_class_name(c)); return; }
    u32 i = 0;
    while (i < nlayouts && layouts[i].c != c) i++;
    if (i == nlayouts) {
        if (nlayouts == caplayouts) {
            u32 nc = caplayouts ? caplayouts * 2 : 16;
            void *nl = realloc(layouts, nc * sizeof *layouts);
            if (!nl) return;
            layouts = nl;
            caplayouts = nc;
        }
        layouts[i].c = c;
        layouts[i].forte = layouts[i].fraco = 0;
        nlayouts++;
    }
    u8 **slot = fraco ? &layouts[i].fraco : &layouts[i].forte;
    free(*slot);
    *slot = layout_dup(l);
}
static const u8 *layout_get(cx_class_t *c, int fraco) {
    for (u32 i = 0; i < nlayouts; i++) if (layouts[i].c == c) return fraco ? layouts[i].fraco : layouts[i].forte;
    return 0;
}
void class_setIvarLayout(cx_class_t *c, const u8 *layout) { layout_set(c, layout, 0); }
void class_setWeakIvarLayout(cx_class_t *c, const u8 *layout) { layout_set(c, layout, 1); }
const u8 *class_getIvarLayout(cx_class_t *c) { const u8 *ro = class_ro_of(c); return ro ? *(const u8 *const *)(ro + 16) : layout_get(c, 0); }
const u8 *class_getWeakIvarLayout(cx_class_t *c) { const u8 *ro = class_ro_of(c); return ro ? *(const u8 *const *)(ro + 56) : layout_get(c, 1); }

/* ================================================================ o que o runtime Swift (com interop ObjC) chama
 * Ver docs/swift-objc-runtime.md, fase 1. A metadata de uma classe Swift começa com os mesmos 5 words do
 * objc_class (isa, superclass, cache[2], data com os bits Swift embaixo); o rw do mOS mora no 2º word do cache,
 * que o compilador Swift também emite como _objc_empty_vtable/0, então a realização é a mesma das classes ObjC. */

/* classe Swift (estática ou instanciada pelo runtime, ex. genéricas) que o Swift entrega para realizar;
 * a realização desliza as variáveis de offset dos campos (as mesmas que a lista de ivars aponta) */
cx_class_t *_objc_realizeClassFromSwift(cx_class_t *c, const void *previously) {
    if (!c) return 0;
    rtl();
    /* o Swift já calculou o layout (é ele que chama, de dentro do inicializador): realiza direto; passar por
     * realize() chamaria o inicializador de novo e o Swift esperaria por ele mesmo */
    if (!rw_of(c)) { realize_ro(c); if (nlazy_cats) attach_lazy_cats(c); flush_caches(); }
    /* metadata recolocada (previously = o endereço estático, como no libobjc): as categorias do binário apontam para
     * o endereço antigo e ficavam à espera dele para sempre; os métodos delas sumiam da classe */
    if (previously && previously != (const void *)c && nlazy_cats && rw_of(c)) {
        attach_lazy_cats_from(c, (cx_class_t *)previously);
        flush_caches();
    }
    rtu();
    return c;
}
cx_class_t *objc_readClassPair(cx_class_t *c, const void *image_info) { (void)image_info; return _objc_realizeClassFromSwift(c, 0); }
int _objc_supportsLazyRealization(void) { return 1; }
/* limpa os caches de métodos (o mOS não tem cache por classe separado do global: limpa todos, como cls == Nil) */
void _objc_flush_caches(cx_class_t *cls) { (void)cls; flush_caches(); }
/* inicialização do runtime (na Apple, o libSystem a chama; no mOS, cx_start já liga por cx_objc_boot) */
void _objc_init(void) { if (!objc_ready) cx_objc_boot(0, 0); }
void _objcInit(void) { _objc_init(); }
/* objc_loadClassref: a classe de uma classref, realizada. Classref com o bit 0 ligado aponta para um stub de classe
 * Swift {isa = 1, inicializador}: o inicializador devolve a classe, que fica gravada na classref. */
typedef cx_class_t *(*cx_stub_init_t)(cx_class_t *cls, void *arg);
cx_class_t *objc_loadClassref(cx_class_t **ref) {
    if (!ref) return 0;
    cx_class_t *c = *ref;
    if ((u64)c & 1) {
        const u64 *stub = (const u64 *)((u64)c & ~1ULL);
        cx_stub_init_t init = (cx_stub_init_t)stub[1];
        c = init ? init((cx_class_t *)stub, 0) : 0;
        if (c) *ref = c;
    }
    if (c && !rw_of(c)) realize(c);
    return c;
}
int cx_is_crr(id o) { return is_crr(o); }

/* ganchos: o Swift procura classes pelo nome mangled (objc_getClass("_TtC...")) e dá nome a imagens */
typedef BOOL (*cx_getclass_hook_t)(const char *name, cx_class_t **out);
typedef BOOL (*cx_imagename_hook_t)(cx_class_t *c, const char **out);
typedef const char *(*cx_namer_hook_t)(cx_class_t *c);
static BOOL getclass_default(const char *name, cx_class_t **out) { *out = cx_class_named(name); return *out != 0; }
static cx_getclass_hook_t getclass_hook = getclass_default;
static cx_class_t *class_by_hook(const char *name) {
    cx_class_t *c = 0;
    if (!name || getclass_hook == getclass_default) return 0;
    return getclass_hook(name, &c) ? c : 0;
}
void objc_setHook_getClass(cx_getclass_hook_t h, cx_getclass_hook_t *old) { if (old) *old = getclass_hook; getclass_hook = h; }
static BOOL imagename_default(cx_class_t *c, const char **out) {
    extern int dladdr(const void *addr, void *info);
    struct { const char *fname; void *fbase; const char *sname; void *saddr; } info = {0};
    *out = (c && dladdr(c, &info)) ? info.fname : 0;
    return *out != 0;
}
static cx_imagename_hook_t imagename_hook = imagename_default;
void objc_setHook_getImageName(cx_imagename_hook_t h, cx_imagename_hook_t *old) { if (old) *old = imagename_hook; imagename_hook = h; }
const char *class_getImageName(cx_class_t *c) { const char *n = 0; return imagename_hook(c, &n) ? n : 0; }
static cx_namer_hook_t namer_hook;
void objc_setHook_lazyClassNamer(cx_namer_hook_t h, cx_namer_hook_t *old) { if (old) *old = namer_hook; namer_hook = h; }
static void *copy_fixup;
void _objc_setClassCopyFixupHandler(void *h) { copy_fixup = h; }   /* só KVO copia classes; o mOS não copia */

/* imagens carregadas: o Swift descobre metadata/conformidades das imagens por aqui (ImageInspectionMachO) */
typedef void (*cx_loadimage_t)(const void *mh);
static cx_loadimage_t loadimage_fns[16];
static int nloadimage;
static void loadimage_bridge(const void *mh, i64 slide) { (void)slide; for (int i = 0; i < nloadimage; i++) loadimage_fns[i](mh); }
void objc_addLoadImageFunc(cx_loadimage_t f) {
    extern void _dyld_register_func_for_add_image(void (*)(const void *, i64));
    if (!f || nloadimage == 16) return;
    loadimage_fns[nloadimage++] = f;
    if (nloadimage == 1) _dyld_register_func_for_add_image(loadimage_bridge);
    else { extern u32 _dyld_image_count(void); extern const void *_dyld_get_image_header(u32);
           for (u32 i = 0, n = _dyld_image_count(); i < n; i++) f(_dyld_get_image_header(i)); }
}

BOOL object_isClass(id o) { cx_rw_t *rw = o ? rw_of(o->isa) : 0; return rw && (rw->meta & 1); }
cx_class_t *class_setSuperclass(cx_class_t *c, cx_class_t *s) {
    if (!c) return 0;
    cx_class_t *old = c->super;
    c->super = s;
    if (c->isa && s) c->isa->super = s->isa;
    flush_caches();
    return old;
}
id objc_autorelease(id o);
id _objc_rootAutorelease(id o) { return objc_autorelease(o); }
/* dyld: "este endereço é uma constante ObjC da imagem (ex.: __NSCFConstantString)?". O mOS reescreve as
 * CFString constantes no carregamento (fix_cfstrings), então o Swift não deve tratá-las como as da Apple. */
BOOL _dyld_is_objc_constant(int kind, const void *addr) { (void)kind; (void)addr; return NO; }
/* versão do sistema para #available no runtime Swift (Availability.mm): a mesma do kern.osproductversion */
int os_system_version_get_current_version(u32 v[3]) {
    if (!v) return -1;
    v[0] = MOS_OS_MAIOR; v[1] = MOS_OS_MENOR; v[2] = MOS_OS_CORRECAO;
    return 0;
}
/* compiler-rt (os_version_check): o que `if #available`/@available chamam (a stdlib Swift com SWIFT_RUNTIME_OS_VERSIONING
 * e código C/ObjC). Plataforma 1 = macOS; as outras (iOS do Catalyst etc.) não existem no mOS. */
static int cx_os_at_least(u32 maj, u32 min, u32 sub) { return mos_os_pelo_menos(maj, min, sub); }
int __isPlatformVersionAtLeast(u32 platform, u32 maj, u32 min, u32 sub) { return platform == 1 ? cx_os_at_least(maj, min, sub) : 0; }
int __isPlatformOrVariantPlatformVersionAtLeast(u32 p, u32 maj, u32 min, u32 sub, u32 vp, u32 vmaj, u32 vmin, u32 vsub) {
    return __isPlatformVersionAtLeast(p, maj, min, sub) || __isPlatformVersionAtLeast(vp, vmaj, vmin, vsub);
}
int __isOSVersionAtLeast(int maj, int min, int sub) { return cx_os_at_least((u32)maj, (u32)min, (u32)sub); }
/* o que o compiler-rt dos binários chama no libSystem do macOS 11+: {plataforma, versão 0xMMMMmmpp}; vale se alguma bater */
BOOL _availability_version_check(u32 count, const struct { u32 platform, version; } *v) {
    for (u32 i = 0; i < count; i++)
        if (v[i].platform == 1 && cx_os_at_least(v[i].version >> 16, (v[i].version >> 8) & 0xFF, v[i].version & 0xFF)) return YES;
    return NO;
}

/* isa do mOS é ponteiro puro e não há tagged pointers: a máscara do x86_64 da Apple preserva o ponteiro */
const u64 objc_debug_isa_class_mask = 0x00007ffffffffff8ULL;
const u64 objc_debug_taggedpointer_mask = 0;
void *class_getInstanceVariable(cx_class_t *c, const char *name);
/* entre objc_allocateClassPair e objc_registerClassPair; a ivar entra na lista do rw (class_getInstanceVariable,
 * class_copyIvarList, object_getIvar) com uma variável de offset própria, como as compiladas */
BOOL class_addIvar(cx_class_t *c, const char *name, u64 size, u8 align, const char *types) {
    cx_rw_t *rw = rw_of(c);
    if (!rw || rw->meta || !name || class_getInstanceVariable(c, name)) return NO;
    u32 *off = malloc(sizeof *off);
    void *l = off ? realloc(rw->ivars, (rw->nivars + 1) * sizeof *rw->ivars) : 0;
    if (!l) { free(off); return NO; }
    rw->ivars = l;
    u32 a = 1u << align;
    rw->size = (rw->size + a - 1) & ~(a - 1);
    *off = rw->size;
    rw->size += (u32)size;
    rw->ivars[rw->nivars].name = strdup(name);
    rw->ivars[rw->nivars].offset = off;
    rw->ivars[rw->nivars].type = strdup(types ? types : "");
    rw->nivars++;
    return YES;
}

/* variáveis de instância por nome (KVC simples, object_getIvar) */
void *class_getInstanceVariable(cx_class_t *c, const char *name) {
    for (; c; c = c->super) {
        cx_rw_t *rw = rw_of(c);
        if (!rw) continue;
        for (u32 i = 0; i < rw->nivars; i++) if (!strcmp(rw->ivars[i].name, name)) return &rw->ivars[i];
    }
    return 0;
}
i64 ivar_getOffset(void *iv) { return iv ? *((u32 **)iv)[1] : 0; }   /* {name, offset, type} */
const char *ivar_getName(void *iv) { return iv ? *(const char **)iv : 0; }
id object_getIvar(id o, void *iv) { return iv && o ? *(id *)((u8 *)o + **(u32 **)((u8 *)iv + 8)) : 0; }
void object_setIvar(id o, void *iv, id v) { if (iv && o) *(id *)((u8 *)o + **(u32 **)((u8 *)iv + 8)) = v; }
/* por nome: o valor de ponteiro na posição da ivar (sem retain, como na Apple) */
void *object_getInstanceVariable(id o, const char *name, void **out) {
    void *iv = o && name ? class_getInstanceVariable(o->isa, name) : 0;
    if (out) *out = iv ? (void *)object_getIvar(o, iv) : 0;
    return iv;
}
void *object_setInstanceVariable(id o, const char *name, void *value) {
    void *iv = o && name ? class_getInstanceVariable(o->isa, name) : 0;
    if (iv) object_setIvar(o, iv, (id)value);
    return iv;
}
/* coleta de lixo do ObjC: saiu do macOS 10.12; o runtime da Apple responde NO e não registra nada */
BOOL objc_collectingEnabled(void) { return NO; }
void objc_registerThreadWithCollector(void) {}

/* ================================================================ objetos e memória
 * Cada objeto criado aqui tem um cabeçalho de 16 bytes antes do isa: {magic, contagem}. Objetos
 * sem cabeçalho (strings constantes, classes, blocks, estáticos) ignoram retain/release. Ao chegar
 * a zero, -dealloc roda (o do app primeiro, o do NSObject por último libera a memória). */
#define OBJ_MAGIC 0x4F424A43u
typedef struct { u32 magic; i32 rc; u64 pad; } objhdr_t;
static objhdr_t *hdr(id o) {
    if (!o || ((u64)o & 7)) return 0;
    objhdr_t *h = (objhdr_t *)((u8 *)o - 16);
    return h->magic == OBJ_MAGIC ? h : 0;
}
/* .cxx_construct: o clang gera para as classes ObjC++ com ivars C++ de construtor não trivial (std::set,
 * std::map...). O runtime da Apple o chama em toda instância nova, da raiz para a subclasse
 * (object_cxxConstructFromClass); sem isso esses ivars ficavam zerados, e um std::set zerado cai na primeira
 * inserção (o _keyDownCodes do RenderWidgetHostViewCocoa derrubava o VS Code na primeira tecla). O resultado
 * "a cadeia não tem nenhum" fica guardado na classe para não varrer as listas de métodos a cada alloc. */
static IMP own_method(cx_class_t *c, SEL s) {
    cx_rw_t *rw = rw_of(c);
    for (u32 i = 0; rw && i < rw->nm; i++) if (rw->m[i].sel == s) return rw->m[i].imp;
    return 0;
}
id cx_cxx_construct(id o) {
    static SEL ctor;
    if (!o) return o;
    cx_rw_t *lrw = rw_of(o->isa);
    if (lrw && lrw->cxx_ctor == 1) return o;
    if (!ctor) ctor = sel_registerName(".cxx_construct");
    cx_class_t *chain[64];
    int n = 0;
    for (cx_class_t *c = o->isa; c && n < 64; c = c->super) chain[n++] = c;
    int any = 0;
    for (int i = n; i-- > 0;) {
        IMP f = own_method(chain[i], ctor);
        if (f) { any = 1; ((id (*)(id, SEL))f)(o, ctor); }
    }
    if (lrw) lrw->cxx_ctor = any ? 2 : 1;
    return o;
}
/* _objc_setBadAllocHandler: chamado quando a alocação de uma instância falha (o padrão é devolver nil) */
typedef id (*cx_badalloc_t)(cx_class_t *cls);
static cx_badalloc_t badalloc;
void _objc_setBadAllocHandler(cx_badalloc_t h) { badalloc = h; }
static id new_obj(cx_class_t *cls, u64 size) {
    u8 *b = calloc(1, 16 + size);
    if (!b) return badalloc ? badalloc(cls) : 0;
    objhdr_t *h = (objhdr_t *)b;
    h->magic = OBJ_MAGIC;
    h->rc = 1;
    id o = (id)(b + 16);
    o->isa = cls;
    return cx_cxx_construct(o);
}
id cx_alloc_instance(cx_class_t *cls) { return class_createInstance(cls, 0); }
id class_createInstance(cx_class_t *c, u64 extra) {
    u64 base = class_getInstanceSize(c);
    /* A instância e o cabeçalho devem caber numa diferença de ponteiros. */
    if (!c || extra > __PTRDIFF_MAX__ - base - sizeof(objhdr_t)) return 0;
    u64 size = base + extra;
    return new_obj(c, size < 16 ? 16 : size);
}

/* referências weak que zeram no dealloc. Duas tabelas de hash sobre um vetor de entradas: por endereço da referência
 * (storeWeak troca o alvo de uma referência) e por objeto (o dealloc zera as do objeto). Antes era um vetor varrido
 * inteiro sob a trava: cada dealloc de qualquer objeto e cada storeWeak percorria todas as referências fracas do
 * processo (milhares com SwiftUI/Combine/Observation), e as outras threads giravam na trava. */
typedef struct { id *loc; id obj; u32 nloc, nobj; } weakref_t;   /* nloc/nobj: próximo na cadeia (índice + 1) */
static weakref_t *weaks;
static u32 nweaks, capweaks, wfree;            /* wfree: lista livre de entradas (índice + 1, encadeada por nloc) */
static u32 *wb_loc, *wb_obj, wbits;            /* baldes (índice + 1), 2^wbits de cada */
static volatile int weak_lock;
/* a trava no protocolo do heap (libc.c) e do pthread_mutex: 0 livre, 1 travada, 2 travada com alguém no futex.
 * Girar com SYS_YIELD fazia comboio: todo dealloc passa por aqui (weak_clear) e, com o dono preemptado segurando a
 * trava, as outras threads (Swift concurrency, dispatch) gastavam a fatia inteira girando; com 1 núcleo a interface
 * de um app SwiftUI ficava minutos sem responder. */
int cx_futex_wait(volatile int *w, int expected, long ms);
int cx_futex_wake(volatile int *w, int n);
static void wl(void) {
    int c = __sync_val_compare_and_swap(&weak_lock, 0, 1);
    if (!c) return;
    if (c != 2) c = __sync_lock_test_and_set(&weak_lock, 2);
    while (c) { cx_futex_wait(&weak_lock, 2, -1); c = __sync_lock_test_and_set(&weak_lock, 2); }
}
static void wu(void) { if (__sync_fetch_and_sub(&weak_lock, 1) != 1) { weak_lock = 0; cx_futex_wake(&weak_lock, 1); } }
static u32 wh(const void *p) { u64 x = (u64)p >> 3; x *= 0x9E3779B97F4A7C15ull; return (u32)(x >> (64 - wbits)); }
static void weak_rehash(u32 bits) {
    u32 n = 1u << bits;
    u32 *bl = calloc(n, sizeof *bl), *bo = calloc(n, sizeof *bo);
    if (!bl || !bo) { free(bl); free(bo); return; }
    free(wb_loc); free(wb_obj);
    wb_loc = bl; wb_obj = bo; wbits = bits;
    for (u32 i = 0; i < nweaks; i++) {
        weakref_t *e = &weaks[i];
        if (!e->loc) continue;
        u32 hl = wh(e->loc), ho = wh(e->obj);
        e->nloc = wb_loc[hl]; wb_loc[hl] = i + 1;
        e->nobj = wb_obj[ho]; wb_obj[ho] = i + 1;
    }
}
/* tira a entrada i da cadeia por objeto */
static void weak_unlink_obj(u32 i) {
    for (u32 *pp = &wb_obj[wh(weaks[i].obj)]; *pp; pp = &weaks[*pp - 1].nobj)
        if (*pp == i + 1) { *pp = weaks[i].nobj; return; }
}
static void weak_free_entry(u32 i) { weaks[i].loc = 0; weaks[i].obj = 0; weaks[i].nloc = wfree; wfree = i + 1; }
static void weak_unregister(id *loc) {
    if (!wbits) return;
    for (u32 *pp = &wb_loc[wh(loc)]; *pp; pp = &weaks[*pp - 1].nloc) {
        u32 i = *pp - 1;
        if (weaks[i].loc == loc) { *pp = weaks[i].nloc; weak_unlink_obj(i); weak_free_entry(i); return; }
    }
}
static void weak_register(id *loc, id v) {
    u32 i;
    if (wfree) { i = wfree - 1; wfree = weaks[i].nloc; }
    else {
        if (nweaks == capweaks) {
            u32 nc = capweaks ? capweaks * 2 : 64;
            weakref_t *nw = realloc(weaks, nc * sizeof *nw);
            if (!nw) return;
            weaks = nw; capweaks = nc;
        }
        i = nweaks++;
    }
    weaks[i].loc = 0;                          /* o rehash pula a entrada ainda vazia */
    if (!wbits || nweaks > (1u << wbits)) weak_rehash(wbits ? wbits + 1 : 8);
    if (!wbits) return;
    weaks[i].loc = loc; weaks[i].obj = v;
    u32 hl = wh(loc), ho = wh(v);
    weaks[i].nloc = wb_loc[hl]; wb_loc[hl] = i + 1;
    weaks[i].nobj = wb_obj[ho]; wb_obj[ho] = i + 1;
}
id objc_storeWeak(id *loc, id v) {
    wl();
    weak_unregister(loc);
    int crr = v && !hdr(v) && is_crr(v);
    if (crr) {
        /* objeto Swift: pergunta se aceita referência fraca e avisa que tem uma (assim o
         * swift_deallocClassInstance chama objc_destructInstance, que zera a referência) */
        wu();
        int ok = (int)(u64)crr_send(v, "allowsWeakReference") & 0xFF;
        if (ok) crr_send(v, "_setWeaklyReferenced");
        wl();
        if (!ok) { *loc = 0; wu(); return 0; }
    }
    if (v && (hdr(v) || crr)) weak_register(loc, v);
    *loc = v;
    wu();
    return v;
}
id objc_initWeak(id *loc, id v) { *loc = 0; return objc_storeWeak(loc, v); }
id objc_initWeakOrNil(id *loc, id v) { return objc_initWeak(loc, v); }
id objc_storeWeakOrNil(id *loc, id v) { return objc_storeWeak(loc, v); }
id objc_retain(id o);
id objc_loadWeakRetained(id *loc) { return objc_retain(*loc); }
id objc_loadWeak(id *loc) { return *loc; }
void objc_destroyWeak(id *loc) { objc_storeWeak(loc, 0); }
void objc_copyWeak(id *dst, id *src) { objc_initWeak(dst, *src); }
void objc_moveWeak(id *dst, id *src) { objc_initWeak(dst, *src); objc_storeWeak(src, 0); }
static void weak_clear(id o) {
    if (!wbits) return;
    wl();
    for (u32 *pp = &wb_obj[wh(o)]; *pp;) {
        u32 i = *pp - 1;
        if (weaks[i].obj != o) { pp = &weaks[i].nobj; continue; }
        *pp = weaks[i].nobj;
        /* tira da cadeia por endereço */
        for (u32 *ql = &wb_loc[wh(weaks[i].loc)]; *ql; ql = &weaks[*ql - 1].nloc)
            if (*ql == i + 1) { *ql = weaks[i].nloc; break; }
        *weaks[i].loc = 0;
        weak_free_entry(i);
    }
    wu();
}

static id crr_send(id o, const char *sel) {
    static SEL cache[8]; static const char *names[8]; static int n;
    SEL s = 0;
    for (int i = 0; i < n; i++) if (names[i] == sel) { s = cache[i]; break; }
    if (!s) { s = sel_registerName(sel); if (n < 8) { names[n] = sel; cache[n++] = s; } }
    return ((id (*)(id, SEL))objc_msgSend)(o, s);
}
/* objetos do libdispatch (dispatch.c, extra.c): o isa é uma classe OS_dispatch_* (swiftobjc.c), mas eles não têm o
 * cabeçalho objhdr_t. Retain/release ObjC (ARC do Chromium com OS_OBJECT_USE_OBJC, o Swift) usam a contagem do
 * dispatch.c, como o libdispatch da Apple; nunca o hdr()/dealloc/cx_object_free genérico. Dos dados, só o
 * dispatch_data_empty (estático, isa OS_dispatch_data) entra: os outros são CFData de verdade (dispatch_data.c). */
#define DQ(N) extern cx_class_t N##_dqc __asm__("OBJC_CLASS_$_" #N);
DQ(OS_dispatch_queue) DQ(OS_dispatch_queue_serial) DQ(OS_dispatch_queue_concurrent) DQ(OS_dispatch_queue_main)
DQ(OS_dispatch_queue_global) DQ(OS_dispatch_queue_attr) DQ(OS_dispatch_group) DQ(OS_dispatch_semaphore)
DQ(OS_dispatch_source) DQ(OS_dispatch_io) DQ(OS_dispatch_workloop) DQ(OS_dispatch_object) DQ(OS_dispatch_data)
DQ(OS_os_workgroup) DQ(OS_os_workgroup_interval) DQ(OS_os_workgroup_parallel) DQ(OS_os_eventlink)   /* dispatch_workgroup.c */
#undef DQ
void cx_dispatch_retain(void *o);
void cx_dispatch_release(void *o);
long cx_dispatch_retain_count(void *o);
int cx_is_dispatch_object(id o) {
    if (!o || ((u64)o & 7)) return 0;
    cx_class_t *c = o->isa;
    return c == &OS_dispatch_queue_serial_dqc || c == &OS_dispatch_queue_concurrent_dqc || c == &OS_dispatch_queue_main_dqc ||
           c == &OS_dispatch_queue_global_dqc || c == &OS_dispatch_group_dqc || c == &OS_dispatch_semaphore_dqc ||
           c == &OS_dispatch_source_dqc || c == &OS_dispatch_queue_dqc || c == &OS_dispatch_queue_attr_dqc ||
           c == &OS_dispatch_io_dqc || c == &OS_dispatch_workloop_dqc || c == &OS_dispatch_object_dqc || c == &OS_dispatch_data_dqc ||
           c == &OS_os_workgroup_dqc || c == &OS_os_workgroup_interval_dqc || c == &OS_os_workgroup_parallel_dqc ||
           c == &OS_os_eventlink_dqc;
}
/* blocos no heap não têm objhdr_t: a contagem é a do próprio bloco (flags), a mesma do _Block_copy/_Block_release.
 * Como no runtime da Apple, objc_retain/objc_release de um bloco passam por ela; senão o par do ARC
 * objc_retain + Block_release (o Chromium faz isso) soltava o bloco ainda em uso. */
extern cx_class_t _NSConcreteMallocBlock_c __asm__("_NSConcreteMallocBlock");
void *_Block_copy(const void *arg);
void _Block_release(const void *arg);
#define IS_HEAP_BLOCK(o) ((o) && !((u64)(o) & 7) && (o)->isa == &_NSConcreteMallocBlock_c)
id objc_retain(id o) {
    if (IS_HEAP_BLOCK(o)) return (id)_Block_copy(o);
    if (cx_is_dispatch_object(o)) { cx_dispatch_retain(o); return o; }
    objhdr_t *h = hdr(o);
    if (h) __sync_fetch_and_add(&h->rc, 1);
    else if (is_crr(o)) crr_send(o, "retain");
    return o;
}
/* _class_setCustomDeallocInitiation: a classe (e as subclasses) recebe -_objc_initiateDealloc em vez de -dealloc
 * quando a contagem chega a zero, e decide quando desalocar (ex.: na thread certa) */
static cx_class_t *cdi_tab[64];
static u32 ncdi;
void _class_setCustomDeallocInitiation(cx_class_t *c) {
    if (!c || ncdi == 64) return;
    for (u32 i = 0; i < ncdi; i++) if (cdi_tab[i] == c) return;
    cdi_tab[ncdi++] = c;
}
static int has_cdi(cx_class_t *c) {
    for (; c; c = c->super) for (u32 i = 0; i < ncdi; i++) if (cdi_tab[i] == c) return 1;
    return 0;
}
#define DEALLOCATING 0x3FFFFFFF                    /* rc durante o dealloc: evita re-entrada */
static void send_dealloc(id o) {
    const char *s = ncdi && has_cdi(o->isa) ? "_objc_initiateDealloc" : "dealloc";
    ((void (*)(id, SEL))objc_msgSend)(o, sel_registerName(s));
}
void objc_release(id o) {
    if (IS_HEAP_BLOCK(o)) { _Block_release(o); return; }
    if (cx_is_dispatch_object(o)) { cx_dispatch_release(o); return; }
    objhdr_t *h = hdr(o);
    if (!h) { if (is_crr(o)) crr_send(o, "release"); return; }
    if (__sync_sub_and_fetch(&h->rc, 1) == 0) {
        h->rc = DEALLOCATING;
        send_dealloc(o);
    }
}
/* ---- as versões raiz (o -retain/-release do NSObject sem RR próprio): só o cabeçalho do objeto; objetos sem
 * cabeçalho (constantes, classes) são imortais */
id _objc_rootRetain(id o) { objhdr_t *h = hdr(o); if (h) __sync_fetch_and_add(&h->rc, 1); return o; }
/* YES = chegou a zero e o objeto passou a "desalocando": quem chama faz o dealloc */
BOOL _objc_rootReleaseWasZero(id o) {
    objhdr_t *h = hdr(o);
    if (!h || __sync_sub_and_fetch(&h->rc, 1) != 0) return NO;
    h->rc = DEALLOCATING;
    return YES;
}
void _objc_rootRelease(id o) { if (_objc_rootReleaseWasZero(o)) send_dealloc(o); }
u64 _objc_rootRetainCount(id o) { objhdr_t *h = hdr(o); return h ? (u64)h->rc : 1; }
BOOL _objc_rootIsDeallocating(id o) { objhdr_t *h = hdr(o); return h && h->rc >= 0x20000000 ? YES : NO; }
BOOL _objc_rootTryRetain(id o) {
    objhdr_t *h = hdr(o);
    if (!h) return YES;
    for (;;) {
        i32 rc = h->rc;
        if (rc <= 0 || rc >= 0x20000000) return NO;      /* já desalocando */
        if (__sync_bool_compare_and_swap(&h->rc, rc, rc + 1)) return YES;
    }
}
void cx_object_free(id o);
void _objc_rootDealloc(id o) { cx_object_free(o); }
i32 cx_retain_count(id o) {
    if (cx_is_dispatch_object(o)) { long n = cx_dispatch_retain_count(o); return n > 0x7FFFFFFF ? 0x7FFFFFFF : (i32)n; }
    objhdr_t *h = hdr(o);
    if (h) return h->rc;
    if (is_crr(o)) { u64 n = (u64)crr_send(o, "retainCount"); return n > 0x7FFFFFFF ? 0x7FFFFFFF : (i32)n; }
    return 1;
}
/* sem cabeçalho, sem contagem própria (CFSTR, classes, blocos globais, estáticos): imortal, como no macOS,
 * onde -retainCount desses objetos devolve NSUIntegerMax */
int cx_is_immortal(id o) {
    if (!o || ((u64)o & 7) || IS_HEAP_BLOCK(o) || cx_is_dispatch_object(o)) return 0;
    return !hdr(o) && !is_crr(o);
}
/* objc_isUniquelyReferenced: o isUniquelyReferenced_nonNull do Swift para objetos ObjC */
BOOL objc_isUniquelyReferenced(id o) { return !cx_is_immortal(o) && cx_retain_count(o) == 1; }
/* chamado pelo -[NSObject dealloc]: zera weaks e devolve a memória */
/* objc_destructInstance: o clang gera -.cxx_destruct para soltar as ivars __strong (ARC) de cada classe */
void cx_destruct_instance(id o) {
    static SEL cxx;
    if (!cxx) cxx = sel_registerName(".cxx_destruct");
    for (cx_class_t *c = o->isa; c; c = c->super) {
        cx_rw_t *rw = rw_of(c);
        if (!rw) continue;
        for (u32 i = rw->nm; i-- > 0;) if (rw->m[i].sel == cxx) { ((void (*)(id, SEL))rw->m[i].imp)(o, cxx); break; }
    }
}
/* também chamado pelo swift_deallocClassInstance (runtime Swift com interop) para objetos Swift */
void *objc_destructInstance(id o) {
    if (o) {
        cx_destruct_instance(o);
        weak_clear(o);
        { extern void cx_assoc_remove_all(id o); cx_assoc_remove_all(o); }
    }
    return o;
}
void cx_object_free(id o) {
    if (cx_is_dispatch_object(o)) return;           /* sem objhdr_t: a memória é do dispatch.c */
    objhdr_t *h = hdr(o);
    if (!h) return;
    weak_clear(o);
    cx_destruct_instance(o);
    { extern void cx_assoc_remove_all(id o); cx_assoc_remove_all(o); }   /* objetos associados (objcrt.c) */
    h->magic = 0xDEADBEEF;
    free(h);
}
id object_dispose(id o) { cx_object_free(o); return 0; }
/* objc_clear_deallocating: o objeto vai ser desalocado por fora do -dealloc do NSObject; zera as referências fracas
 * a ele e solta os objetos associados (as "side tables" do mOS) */
void objc_clear_deallocating(id o) {
    if (!o) return;
    weak_clear(o);
    { extern void cx_assoc_remove_all(id o); cx_assoc_remove_all(o); }
}

/* autorelease pools: uma pilha de objetos POR THREAD (slot TSD_POOL da TSD, como no runtime da Apple); o marcador é
 * a altura da pilha. Com uma pilha global, o pop de uma thread soltava os objetos que outra acabara de pôr no pool e
 * ainda usava: o renderer do VS Code caía no CoreText de uma thread de rasterização com um dicionário já liberado.
 * Sem FSGSBASE, cx_tsd devolve a tabela global e o pool volta a ser um só, como antes. */
#define TSD_POOL 104
typedef struct { id *v; u64 n, cap; } arpool_t;
void **cx_tsd(void);
static arpool_t *my_pool(void) {
    void **t = cx_tsd();
    arpool_t *p = t[TSD_POOL];
    if (!p) { p = calloc(1, sizeof *p); t[TSD_POOL] = p; }
    return p;
}
id objc_autorelease(id o) {
    if (!hdr(o) && !is_crr(o) && !cx_is_dispatch_object(o)) return o;
    arpool_t *p = my_pool();
    if (!p) return o;
    if (p->n == p->cap) {
        u64 nc = p->cap ? p->cap * 2 : 256;
        id *nv = realloc(p->v, nc * sizeof(id));
        if (!nv) return o;                               /* sem memória: o objeto fica sem dono (vaza), não cai */
        p->v = nv; p->cap = nc;
    }
    p->v[p->n++] = o;
    return o;
}
void *objc_autoreleasePoolPush(void) { arpool_t *p = my_pool(); return (void *)((p ? p->n : 0) + 1); }
void objc_autoreleasePoolPop(void *m) {
    arpool_t *p = my_pool();
    if (!p) return;
    u64 mk = (u64)m - 1;
    while (p->n > mk) {                                  /* um dealloc pode pôr mais objetos no pool: p->v relido a cada volta */
        id o = p->v[--p->n];
        objc_release(o);
    }
}
void *_objc_autoreleasePoolPush(void) { return objc_autoreleasePoolPush(); }
void _objc_autoreleasePoolPop(void *p) { objc_autoreleasePoolPop(p); }
/* o conteúdo do pool desta thread, no stderr (o OBJC_PRINT_POOL_HIGHWATER/`_objc_autoreleasePoolPrint` da Apple) */
void _objc_autoreleasePoolPrint(void) {
    arpool_t *p = my_pool();
    cx_fdprintf(2, "objc[mOS]: ##############\nobjc[mOS]: AUTORELEASE POOLS desta thread\nobjc[mOS]: %llu objetos no pool\n",
                (unsigned long long)(p ? p->n : 0));
    for (u64 i = 0; p && i < p->n; i++)
        cx_fdprintf(2, "objc[mOS]: [%llu] %p %s\n", (unsigned long long)i, (void *)p->v[i], object_getClassName(p->v[i]));
    cx_fdprintf(2, "objc[mOS]: ##############\n");
}
id objc_retainAutorelease(id o) { return objc_autorelease(objc_retain(o)); }
id objc_retainAutoreleasedReturnValue(id o) { return objc_retain(o); }
id objc_claimAutoreleasedReturnValue(id o) { return objc_retain(o); }
id objc_unsafeClaimAutoreleasedReturnValue(id o) { return o; }
id objc_autoreleaseReturnValue(id o) { return objc_autorelease(o); }
id objc_retainAutoreleaseReturnValue(id o) { return objc_autorelease(objc_retain(o)); }
void objc_storeStrong(id *loc, id v) { objc_retain(v); id old = *loc; *loc = v; objc_release(old); }
/* @synchronized: trava recursiva POR OBJETO, como no libobjc da Apple. Antes era um no-op: código que protegia
 * um NSMutableDictionary ou um estado compartilhado com @synchronized corria em paralelo e corrompia as chaves
 * (o WhatsApp caiu em d_set com uma chave liberada/reusada). O dono é pthread_self() e a espera usa futex; a
 * tabela é um hash de listas encadeadas, com a entrada solta quando ninguém a espera nem a segura. */
typedef struct sync_ent {
    id obj;
    void *owner;
    u32 count, waiters;
    volatile int seq;
    struct sync_ent *next;
} sync_ent_t;
#define SYNC_NBUCKETS 256
static sync_ent_t *sync_tab[SYNC_NBUCKETS];
static volatile int sync_tab_lock;
static void syl(void) {
    int c = __sync_val_compare_and_swap(&sync_tab_lock, 0, 1);
    if (!c) return;
    if (c != 2) c = __sync_lock_test_and_set(&sync_tab_lock, 2);
    while (c) { cx_futex_wait(&sync_tab_lock, 2, -1); c = __sync_lock_test_and_set(&sync_tab_lock, 2); }
}
static void syu(void) { if (__sync_fetch_and_sub(&sync_tab_lock, 1) != 1) { sync_tab_lock = 0; cx_futex_wake(&sync_tab_lock, 1); } }
static u32 syh(id o) { u64 x = (u64)o >> 4; x *= 0x9E3779B97F4A7C15ull; return (u32)(x >> (64 - 8)); }
static sync_ent_t *sy_find(id o, int criar) {
    u32 h = syh(o);
    for (sync_ent_t *e = sync_tab[h]; e; e = e->next) if (e->obj == o) return e;
    if (!criar) return 0;
    sync_ent_t *e = calloc(1, sizeof *e);
    if (!e) return 0;
    e->obj = o;
    e->next = sync_tab[h];
    sync_tab[h] = e;
    return e;
}
int objc_sync_enter(id o) {
    if (!o) return 0;
    void *me = pthread_self();
    syl();
    sync_ent_t *e = sy_find(o, 1);
    if (!e) { syu(); return 0; }
    for (;;) {
        if (e->count == 0) { e->owner = me; e->count = 1; break; }
        if (e->owner == me) { e->count++; break; }
        int s = e->seq;
        e->waiters++;
        syu();
        cx_futex_wait(&e->seq, s, -1);
        syl();
        e->waiters--;
    }
    syu();
    return 0;
}
int objc_sync_exit(id o) {
    if (!o) return 0;
    void *me = pthread_self();
    int acordar = 0, soltar = 0;
    syl();
    sync_ent_t *e = sy_find(o, 0);
    if (e && e->owner == me && e->count > 0 && --e->count == 0) {
        e->owner = 0;
        __sync_fetch_and_add(&e->seq, 1);
        if (e->waiters) acordar = 1;
        else {
            u32 h = syh(o);
            for (sync_ent_t **pp = &sync_tab[h]; *pp; pp = &(*pp)->next)
                if (*pp == e) { *pp = e->next; break; }
            free(e);
            soltar = 1;
        }
    }
    syu();
    if (soltar) { /* e já foi liberado */ }
    else if (acordar) cx_futex_wake(&e->seq, 1);
    return 0;
}
/* tenta sem esperar: 0 = pegou (inclusive recursivo), 1 = outra thread é dona, como OBJC_SYNC_NOT_OWNING_THREAD_ERROR */
int objc_sync_try_enter(id o) {
    if (!o) return 0;
    void *me = pthread_self();
    syl();
    sync_ent_t *e = sy_find(o, 1);
    int r = 1;
    if (e) {
        if (e->count == 0) { e->owner = me; e->count = 1; r = 0; }
        else if (e->owner == me) { e->count++; r = 0; }
    } else r = 0;
    syu();
    return r;
}
static void (*mutation_handler)(id);
void objc_setEnumerationMutationHandler(void (*h)(id)) { mutation_handler = h; }
void objc_enumerationMutation(id o) {
    if (mutation_handler) { mutation_handler(o); return; }
    cx_fdprintf(2, "coleção alterada durante a enumeração (%s)\n", object_getClassName(o));
    abort();
}
/* objc_exception_throw/rethrow, objc_begin/end_catch, objc_terminate e __objc_personality_v0: objc_exc.c */

/* atalhos que o clang moderno emite no lugar de mensagens */
id objc_alloc(cx_class_t *c) { return c ? MSG0(id, c, "alloc") : 0; }
/* +alloc pode delegar a +allocWithZone:nil pelo próprio atalho do clang. */
id objc_allocWithZone(cx_class_t *c) { return c ? MSG(id, c, "allocWithZone:", (void *)0) : 0; }
id objc_alloc_init(cx_class_t *c) { return c ? MSG0(id, MSG0(id, c, "alloc"), "init") : 0; }
id objc_opt_new(cx_class_t *c) { return c ? MSG0(id, c, "new") : 0; }
id objc_opt_self(id o) { return o; }
cx_class_t *objc_opt_class(id o) { return o ? MSG0(cx_class_t *, o, "class") : 0; }
BOOL objc_opt_isKindOfClass(id o, cx_class_t *c) { return o ? MSG(BOOL, o, "isKindOfClass:", c) : NO; }
BOOL objc_opt_respondsToSelector(id o, SEL s) { return o ? MSG(BOOL, o, "respondsToSelector:", s) : NO; }

/* propriedades sintetizadas */
id objc_getProperty(id self, SEL cmd, i64 off, BOOL atomic) { (void)cmd; (void)atomic; return *(id *)((u8 *)self + off); }
static void set_slot(id self, i64 off, id nv) { id *slot = (id *)((u8 *)self + off); id old = *slot; *slot = nv; objc_release(old); }
void objc_setProperty(id self, SEL cmd, i64 off, id v, BOOL atomic, signed char copy) {
    (void)cmd; (void)atomic;
    set_slot(self, off, (copy && v) ? MSG0(id, v, copy == 2 ? "mutableCopy" : "copy") : objc_retain(v));
}
void objc_setProperty_nonatomic(id s, SEL c, id v, i64 off) { (void)c; set_slot(s, off, objc_retain(v)); }
void objc_setProperty_atomic(id s, SEL c, id v, i64 off) { (void)c; set_slot(s, off, objc_retain(v)); }
void objc_setProperty_nonatomic_copy(id s, SEL c, id v, i64 off) { (void)c; set_slot(s, off, v ? MSG0(id, v, "copy") : 0); }
void objc_setProperty_atomic_copy(id s, SEL c, id v, i64 off) { (void)c; set_slot(s, off, v ? MSG0(id, v, "copy") : 0); }
id objc_getProperty_r(id self, SEL cmd, i64 off, BOOL atomic) { (void)cmd; (void)atomic; return objc_autorelease(objc_retain(*(id *)((u8 *)self + off))); }
void objc_copyStruct(void *d, const void *s, i64 sz, BOOL atomic, BOOL strong) { (void)atomic; (void)strong; memcpy(d, s, (size_t)sz); }
void objc_copyCppObjectAtomic(void *d, const void *s, void (*cp)(void *, const void *)) { cp(d, s); }

/* ================================================================ blocks */
typedef struct { u64 reserved, size; void (*copy)(void *, const void *); void (*dispose)(const void *); } block_desc_t;
typedef struct { void *isa; int flags, reserved; void *invoke; block_desc_t *desc; } block_t;
typedef struct byref { void *isa; struct byref *forwarding; int flags, size; void (*keep)(void *, void *); void (*destroy)(void *); } byref_t;

cx_class_t _NSConcreteStackBlock_c __asm__("_NSConcreteStackBlock");
cx_class_t _NSConcreteGlobalBlock_c __asm__("_NSConcreteGlobalBlock");
cx_class_t _NSConcreteMallocBlock_c __asm__("_NSConcreteMallocBlock");
static cx_class_t block_meta[3];

/* contagem de referências dos blocos no heap como na ABI da Apple: bits 1..15 de flags (de 2 em 2), BLOCK_NEEDS_FREE
 * (1 << 24). O _Block_release libera na última referência e chama o dispose (que solta as capturas): o Swift confere,
 * depois de passar um closure noescape ao ObjC (dispatch_sync...), que o bloco copiado foi solto. */
void *_Block_copy(const void *arg) {
    block_t *b = (block_t *)arg;
    if (!b) return 0;
    if (b->flags & (1 << 28)) return b;            /* global */
    if (b->flags & (1 << 24)) {                    /* já no heap: mais uma referência (satura em 0xfffe) */
        int f;
        do { f = b->flags; if ((f & 0xfffe) == 0xfffe) return b; } while (!__sync_bool_compare_and_swap(&b->flags, f, f + 2));
        return b;
    }
    block_t *n = malloc(b->desc->size);
    memcpy(n, b, b->desc->size);
    n->isa = &_NSConcreteMallocBlock_c;
    n->flags = (n->flags & ~0xffff) | (1 << 24) | 2;
    if (b->flags & (1 << 25)) b->desc->copy(n, b);
    return n;
}
void _Block_release(const void *arg) {
    block_t *b = (block_t *)arg;
    if (!b || (b->flags & (1 << 28)) || !(b->flags & (1 << 24))) return;   /* global ou na pilha */
    int f;
    do {
        f = b->flags;
        if ((f & 0xfffe) == 0xfffe || (f & 0xfffe) == 0) return;            /* saturado (imortal) ou já solto */
    } while (!__sync_bool_compare_and_swap(&b->flags, f, f - 2));
    if (((f - 2) & 0xfffe) == 0) {
        if (b->flags & (1 << 25)) b->desc->dispose(b);
        free(b);
    }
}
id objc_retainBlock(id b) { return _Block_copy(b); }
/* variável __block no heap: contagem nos bits 1..15 de flags, como nos blocos */
static void byref_retain(byref_t *b) {
    int f;
    do { f = b->flags; if ((f & 0xfffe) == 0xfffe) return; } while (!__sync_bool_compare_and_swap(&b->flags, f, f + 2));
}
static void byref_release(byref_t *b) {
    b = b->forwarding;
    if (!(b->flags & (1 << 24))) return;                  /* ainda na pilha */
    int f;
    do {
        f = b->flags;
        if ((f & 0xfffe) == 0xfffe || (f & 0xfffe) == 0) return;
    } while (!__sync_bool_compare_and_swap(&b->flags, f, f - 2));
    if (((f - 2) & 0xfffe) == 0) {
        if (b->flags & (1 << 25)) b->destroy(b);
        free(b);
    }
}
/* flags: 3 objeto, 7 block, 8 __block (byref), +16 __weak, +128 chamado de um helper de byref */
void _Block_object_assign(void *dst, const void *obj, int flags) {
    if (flags & 0x80) {                                   /* campo dentro de uma variável __block */
        *(const void **)dst = ((flags & 0x1F) == 3) ? objc_retain((id)obj) : obj;
        return;
    }
    switch (flags & 0x1F) {
    case 8: {                                             /* __block: move para o heap uma vez */
        /* Como o libclosure: a variável já no heap (BLOCK_BYREF_NEEDS_FREE, 1 << 24) só ganha uma referência.
         * Antes, um bloco copiado de dentro de outro bloco (dispatch_async aninhado) copiava de novo a variável que já
         * estava no heap: quem já tinha o endereço antigo passava a ler um valor velho. */
        byref_t *src = ((byref_t *)obj)->forwarding;
        if (src->flags & (1 << 24)) { byref_retain(src); *(void **)dst = src; return; }
        byref_t *cp = malloc((size_t)src->size);
        memcpy(cp, src, (size_t)src->size);
        cp->flags = (src->flags & ~0xfffe) | (1 << 24) | 4;   /* duas referências: quem copiou e a pilha */
        cp->forwarding = cp;
        if (!__sync_bool_compare_and_swap(&src->forwarding, src, cp)) {   /* outra thread moveu antes */
            free(cp);
            byref_retain(src->forwarding);
            *(void **)dst = src->forwarding;
            return;
        }
        if (src->flags & (1 << 25)) src->keep(cp, src);
        *(void **)dst = cp;
        return;
    }
    case 7: *(void **)dst = _Block_copy(obj); return;
    case 3: *(const void **)dst = objc_retain((id)obj); return;
    default: *(const void **)dst = obj; return;           /* __weak e afins */
    }
}
void _Block_object_dispose(const void *obj, int flags) {
    if (flags & 0x80) return;
    if ((flags & 0x1F) == 3) objc_release((id)obj);
    else if ((flags & 0x1F) == 7) _Block_release(obj);   /* o assign fez _Block_copy */
    else if ((flags & 0x1F) == 8) byref_release((byref_t *)obj);   /* solta a variável __block */
}
static id block_copy_m(id self, SEL s) { (void)s; return _Block_copy(self); }
static id block_self_m(id self, SEL s) { (void)s; return self; }
static id block_retain_m(id self, SEL s) { (void)s; return IS_HEAP_BLOCK(self) ? (id)_Block_copy(self) : self; }   /* heap: +1 */
static void block_release_m(id self, SEL s) { (void)s; _Block_release(self); }   /* pilha/global: nada */

/* ================================================================ imagem compilada */
static void fix_cfstrings(u8 *a, u64 size) {
    /* {isa, flags, ptr, len}: constantes UTF-16 (flag 0x10) viram UTF-8 */
    for (u64 o = 0; o + 32 <= size; o += 32) {
        u64 *e = (u64 *)(a + o);
        u32 flags = (u32)e[1];
        if (!(flags & 0x10)) continue;
        const u16 *w = (const u16 *)e[2];
        u64 n = e[3];
        char *s = malloc(n * 3 + 1);
        u64 k = 0;
        for (u64 i = 0; i < n; i++) {
            u32 c = w[i];
            if (c >= 0xD800 && c < 0xDC00 && i + 1 < n) { c = 0x10000 + ((c - 0xD800) << 10) + (w[i + 1] - 0xDC00); i++; }
            if (c < 0x80) s[k++] = (char)c;
            else if (c < 0x800) { s[k++] = (char)(0xC0 | c >> 6); s[k++] = (char)(0x80 | (c & 0x3F)); }
            else if (c < 0x10000) { s[k++] = (char)(0xE0 | c >> 12); s[k++] = (char)(0x80 | ((c >> 6) & 0x3F)); s[k++] = (char)(0x80 | (c & 0x3F)); }
            else { s[k++] = (char)(0xF0 | c >> 18); s[k++] = (char)(0x80 | ((c >> 12) & 0x3F)); s[k++] = (char)(0x80 | ((c >> 6) & 0x3F)); s[k++] = (char)(0x80 | (c & 0x3F)); }
        }
        s[k] = 0;
        e[1] = (flags & ~0x10u) | 0x08;
        e[2] = (u64)s;
        e[3] = k;
    }
}

static void attach_category_to(const u8 *cat, cx_class_t *c);
static void attach_category(const u8 *cat) { attach_category_to(cat, *(cx_class_t *const *)(cat + 8)); }
/* c: a classe da categoria, ou a metadata nova quando o runtime Swift recolocou a classe (_objc_realizeClassFromSwift) */
static void attach_category_to_nl(const u8 *cat, cx_class_t *c);
static void attach_category_to(const u8 *cat, cx_class_t *c) { if (!c) return; rtl(); attach_category_to_nl(cat, c); rtu(); }
static void attach_category_to_nl(const u8 *cat, cx_class_t *c) {
    if (!rw_of(c) && needs_swift_init(c)) { push_ptr((void ***)&lazy_cats, &nlazy_cats, &caplazy_cats, (void *)cat); return; }   /* espera a classe */
    realize(c);
    cx_rw_t *rw = rw_of(c), *mrw = rw_of(c->isa);
    if (rw) load_methods(rw, *(const u8 *const *)(cat + 16));
    if (mrw) load_methods(mrw, *(const u8 *const *)(cat + 24));
    /* propriedades da categoria (category_t.instanceProperties): class_copyPropertyList/class_getProperty as veem,
     * como no runtime da Apple (o WhatsApp gera os acessores das @dynamic a partir delas) */
    const u8 *pl = *(const u8 *const *)(cat + 40);
    if (rw && pl) {
        u32 pes = *(const u32 *)pl, pcnt = *(const u32 *)(pl + 4);
        if (pcnt && pcnt < 4096) {
            rw->props = realloc(rw->props, (rw->nprops + pcnt) * sizeof *rw->props);
            for (u32 i = 0; i < pcnt; i++) {
                rw->props[rw->nprops + i].name = *(const char *const *)(pl + 8 + (u64)i * pes);
                rw->props[rw->nprops + i].attrs = *(const char *const *)(pl + 16 + (u64)i * pes);
            }
            rw->nprops += pcnt;
        }
    }
}

void cx_objc_init_image(u64 sects, u64 n) {
    const u64 *s = (const u64 *)sects;
    /* literais constantes do Xcode 15+ (__objc_dictobj/arrayobj/intobj/doubleobj/floatobj = kinds 12..16): literals.c */
    { extern void cx_darwin_literals(u8 *a, u64 size, u64 kind) __attribute__((weak));
      if (cx_darwin_literals) for (u64 i = 0; i < n; i++) if (s[i * 3 + 2] >= 12) cx_darwin_literals((u8 *)s[i * 3], s[i * 3 + 1], s[i * 3 + 2]); }
    /* ordem: strings, seletores, classes, categorias, +load */
    for (int pass = 0; pass < 5; pass++)
        for (u64 i = 0; i < n; i++) {
            u8 *a = (u8 *)s[i * 3];
            u64 size = s[i * 3 + 1], kind = s[i * 3 + 2];
            if (pass == 0 && kind == 7) fix_cfstrings(a, size);
            if (pass == 0 && (kind == 6 || kind == 10)) { extern void cx_objc_protocols(u8 *a, u64 size, u64 kind); cx_objc_protocols(a, size, kind); }
            if (pass == 3 && (kind == 2 || kind == 11)) {
                extern void cx_objc_category_protocols(const u8 *cat);
                for (u64 o = 0; o + 8 <= size; o += 8) cx_objc_category_protocols(*(const u8 **)(a + o));
            }
            if (pass == 1 && kind == 3)
                for (u64 o = 0; o + 8 <= size; o += 8) *(SEL *)(a + o) = sel_registerName(*(const char **)(a + o));
            if (pass == 2 && kind == 1)
                for (u64 o = 0; o + 8 <= size; o += 8) {
                    cx_class_t *k = *(cx_class_t **)(a + o);
                    if (needs_swift_init(k) && !rw_of(k)) push_ptr((void ***)&swift_lazy, &nswift_lazy, &capswift_lazy, k);   /* no primeiro uso */
                    else realize(k);
                }
            if (pass == 3 && (kind == 2 || kind == 11))
                for (u64 o = 0; o + 8 <= size; o += 8) attach_category(*(const u8 **)(a + o));
            if (pass == 4 && kind == 8)
                for (u64 o = 0; o + 8 <= size; o += 8) {
                    cx_class_t *c = *(cx_class_t **)(a + o);
                    cx_rw_t *mrw = rw_of(c->isa);
                    SEL ld = sel_registerName("load");
                    for (u32 k = 0; mrw && k < mrw->nm; k++)
                        if (mrw->m[k].sel == ld) { ((void (*)(id, SEL))mrw->m[k].imp)((id)c, ld); break; }
                }
        }
    flush_caches();
}

/* chamado por cx_start antes dos inicializadores */
static int objc_ready;
void cx_objc_boot(u64 sects, u64 n) {
    if (!objc_ready) {
        objc_ready = 1;
        cx_foundation_init();
        { extern void cx_fdn_astr_init(void); cx_fdn_astr_init(); }   /* fdn_astr.c: NSAttributedString/NSMutableAttributedString (antes do AppKit, que põe o desenho) */
        { extern void cx_fdn_i18n_init(void); cx_fdn_i18n_init(); }   /* fdn_i18n.c: NSLocale, NSTimeZone, NSCalendar, NSDateComponents (ICU) */
        { extern void cx_fdn_formatters_init(void); cx_fdn_formatters_init(); }   /* fdn_formatters.c: NSDateFormatter, NSNumberFormatter e os outros (ICU) */
        { extern void cx_fdn_operation_init(void); cx_fdn_operation_init(); }   /* fdn_operation.c: NSOperation e NSOperationQueue (libdispatch) */
        { extern void cx_fdn_undo_init(void); cx_fdn_undo_init(); }   /* fdn_undo.c: NSUndoManager */
        { extern void cx_fdn_scanner_init(void); cx_fdn_scanner_init(); }   /* fdn_scanner.c: NSScanner */
        { extern void cx_fdn_units_init(void); cx_fdn_units_init(); }   /* fdn_units.c: NSUnit, NSDimension, NSMeasurement e o formatter */
        { extern void cx_fdn_cfsocket_init(void); cx_fdn_cfsocket_init(); }   /* fdn_cfsocket.c: CFSocket e CFFileDescriptor */
        { extern void cx_fdn_misc_init(void); cx_fdn_misc_init(); }   /* fdn_misc.c: CFURLEnumerator */
        { extern void cx_fdn_decimal_init(void); cx_fdn_decimal_init(); }   /* fdn_decimal.c: NSDecimalNumber */
        { extern void cx_fdn_indexset_init(void); cx_fdn_indexset_init(); } /* fdn_indexset.c: NSIndexSet */
        { extern void cx_fdn_orderedset_init(void); cx_fdn_orderedset_init(); } /* fdn_orderedset.c */
        /* blocks são objetos: [block copy] etc. */
        cx_class_t *nsobj = cx_class_named("NSObject");
        cx_class_t *bl[3] = {&_NSConcreteStackBlock_c, &_NSConcreteGlobalBlock_c, &_NSConcreteMallocBlock_c};
        static const char *names[3] = {"__NSStackBlock__", "__NSGlobalBlock__", "__NSMallocBlock__"};
        for (int i = 0; i < 3; i++) {
            cx_define_class(bl[i], &block_meta[i], names[i], nsobj, 0);
            cx_add_method(bl[i], "copy", block_copy_m);
            cx_add_method(bl[i], "retain", block_retain_m);
            cx_add_method(bl[i], "release", block_release_m);
            cx_add_method(bl[i], "autorelease", block_self_m);
        }
        cx_appkit_init();
    { extern void cx_darwin_init(void) __attribute__((weak)); if (cx_darwin_init) cx_darwin_init(); }   /* gancho: NSURL/CF da sessão do VS Code */
    { extern void cx_swiftobjc_init(void); cx_swiftobjc_init(); }   /* classes OS_* para o Swift com interop (swiftobjc.c) */
    { extern void cx_chrome_init(void) __attribute__((weak)); if (cx_chrome_init) cx_chrome_init(); }   /* classes privadas que o Chrome pede (chrome.c) */
    { extern void cx_compat_objc_extra_init(void); cx_compat_objc_extra_init(); }   /* compat_objc_extra.c: depois de todas as classes (o NSURL vem do cx_darwin_init) */
    { extern void cx_fdn_filemanager_init(void); cx_fdn_filemanager_init(); }   /* fdn_filemanager.c: NSFileManager completo, por último */
    { extern void cx_fdn_bundle_init(void); cx_fdn_bundle_init(); }   /* fdn_bundle.c: NSBundle/CFBundle completos, por cima do básico */
    { extern void cx_fdn_coll_init(void); cx_fdn_coll_init(); }
    { extern void cx_cfcoll_init(void); cx_cfcoll_init(); }   /* cfcollections.c: CFArray/CFDictionary com callbacks (NULL = ponteiros crus) */
    { extern void cx_fdn_cfextra_init(void); cx_fdn_cfextra_init(); }   /* fdn_cfextra.c: CFMachPort, NSMapTable em C, kCFNumberNaN… */
    { extern void cx_fdn_classes2_init(void); cx_fdn_classes2_init(); }   /* fdn_classes2.c: NSFileWrapper, NSFileSecurity, NSBackgroundActivityScheduler… */
    { extern void cx_fdn_charset_init(void); cx_fdn_charset_init(); } /* fdn_charset.c: NSCharacterSet/CFCharacterSet sobre a ICU */       /* fdn_coll.c: NSArray/NSDictionary completos, por cima do básico */
    { extern void cx_fdn_string_init(void); cx_fdn_string_init(); }   /* fdn_string.c: NSString/NSMutableString em UTF-16 sobre a ICU, por cima do básico */
    { extern void cx_fdn_string_enc_init(void); cx_fdn_string_enc_init(); }   /* fdn_string_enc.c: codificações do NSString/CFString (ICU) */
    { extern void cx_corpus_classes_init(void); cx_corpus_classes_init(); }   /* classes_corpus.c: fachadas do corpus, por último (a superclasse é procurada pelo nome) */
    { extern void cx_corpus2_init(void); cx_corpus2_init(); }   /* corpus2.c: a classe Protocol */
    }
    if (n) cx_objc_init_image(sects, n);
}

/* _objc_atfork_*: o libSystem os chama em volta do fork (pthread_atfork), para o filho não herdar uma trava do
 * runtime presa por outra thread: a das referências fracas (aqui) e a do objcrt.c (protocolos, associados) */
void cx_objcrt_lock(void);
void cx_objcrt_unlock(void);
void _objc_atfork_prepare(void) { wl(); cx_objcrt_lock(); }
void _objc_atfork_parent(void) { cx_objcrt_unlock(); wu(); }
void _objc_atfork_child(void) { cx_objcrt_unlock(); wu(); }
