/*
 * mOS libSystem — SPI e API de introspecção do dyld que faltavam (mach-o/dyld_priv.h, dyld_introspection.h e
 * mach-o/utils.h do macOS 13+), em cima das imagens que o carregador do mOS mapeou (_dyld_image_count e
 * _dyld_get_image_header/name de dlfcn.c):
 *
 *  - por cabeçalho: _dyld_get_image_uuid (LC_UUID real), _dyld_get_image_slide, _dyld_get_prog_image_header,
 *    _dyld_image_containing_address, _dyld_images_for_addresses, _dyld_is_memory_immutable (segmento sem escrita de
 *    uma imagem: o dlclose do mOS nunca desmapeia, então todas ficam residentes, como as que o dyld não descarrega);
 *  - introspecção (dyld_process_* / dyld_process_snapshot_* / dyld_image_*): só a própria task, como o
 *    _dyld_process_info_create do dyldimg.c. O retrato copia cabeçalho e caminho de cada imagem; segmentos, seções,
 *    UUID e install name se leem do cabeçalho mapeado. Os endereços de segmento e seção são os de execução
 *    (vmaddr + slide). Outra task: NULL e KERN_FAILURE (o mOS não lê a lista de imagens de outro processo);
 *  - shared cache: o mOS não tem. O processo não tem cache (get_shared_cache dá NULL), nenhum cache instalado é
 *    enumerado, dyld_shared_cache_for_file dá false e dyld_shared_cache_iterate_text dá -1, como o dyld sem o
 *    arquivo do cache. As funções que recebem um dyld_shared_cache_t aceitam NULL sem cair;
 *  - avisos de imagem: _dyld_register_for_image_loads e _dyld_register_for_bulk_image_loads (imagens já carregadas
 *    na hora e as do dlopen depois, pelo gancho cx_dyld_spi_added de dyldimg.c);
 *  - antigos: _dyld_present, _dyld_lookup_and_bind(_with_hint/_fully), NSAddLibrary(WithSearching),
 *    NSVersionOfRunTimeLibrary e NSVersionOfLinkTimeLibrary (current_version de LC_ID_DYLIB / LC_LOAD_DYLIB),
 *    dlopen_from/dlopen_audited;
 *  - mach-o/utils.h: macho_cpu_type_for_arch_name, macho_arch_name_for_cpu_type/mach_header, macho_for_each_slice
 *    (_in_fd) e macho_best_slice(_in_fd). A fatia lida fica num buffer da libc durante o bloco.
 *
 * Stubs honestos (respondem como o dyld quando a função não se aplica): dyld_process_register_for_*_notification
 * devolve 0 com KERN_FAILURE; dyld_dynamic_interpose não interpõe nada; _dyld_get_dyld_header dá NULL (não há
 * imagem do dyld no processo).
 *
 * Teste: tools/dyld_spi_host.c (imagens Mach-O montadas em memória e um universal em arquivo).
 */
#include "sys.h"

#define LC_SEGMENT_64 0x19
#define LC_UUID 0x1b
#define LC_ID_DYLIB 0x0d
#define LC_LOAD_DYLIB 0x0c
#define LC_LOAD_WEAK_DYLIB 0x80000018u
#define LC_REEXPORT_DYLIB 0x8000001fu
#define LC_LAZY_LOAD_DYLIB 0x20
#define LC_LOAD_UPWARD_DYLIB 0x80000023u
#define MH_MAGIC_64 0xfeedfacfu
#define MH_MAGIC 0xfeedfaceu
#define FAT_MAGIC 0xcafebabeu
#define FAT_MAGIC_64 0xcafebabfu
#define VM_PROT_WRITE 2
#define KERN_SUCCESS 0
#define KERN_FAILURE 5
#define KERN_RESOURCE_SHORTAGE 6
#define E_NOENT 2
#define E_ACCES 13
#define E_FTYPE 79
#define E_BADARCH 86
#define E_BADMACHO 88

#define CPU_ARCH_ABI64 0x01000000
#define CPU_TYPE_X86 7
#define CPU_TYPE_X86_64 (CPU_TYPE_X86 | CPU_ARCH_ABI64)
#define CPU_TYPE_ARM 12
#define CPU_TYPE_ARM64 (CPU_TYPE_ARM | CPU_ARCH_ABI64)
#define CPU_TYPE_ARM64_32 (CPU_TYPE_ARM | 0x02000000)
#define CPU_TYPE_POWERPC 18
#define CPU_TYPE_POWERPC64 (CPU_TYPE_POWERPC | CPU_ARCH_ABI64)

typedef struct { u32 magic, cputype, cpusubtype, filetype, ncmds, sizeofcmds, flags, reserved; } mh64_t;
typedef struct { u32 cmd, cmdsize; char segname[16]; u64 vmaddr, vmsize, fileoff, filesize; u32 maxprot, initprot, nsects, flags; } seg64_t;
typedef struct { char sectname[16], segname[16]; u64 addr, size; u32 offset, align, reloff, nreloc, flags, r1, r2, r3; } sect64_t;
typedef struct { u32 cmd, cmdsize, name, timestamp, current_version, compat_version; } dylib_cmd_t;

/* ABI de blocos: o invoke recebe o próprio bloco e depois os argumentos. O ponteiro é convertido para o protótipo
 * exato de cada bloco: no libSystem arm64 (PCS do Darwin) um argumento variádico iria para a pilha. */
typedef struct { void *isa; int flags, reserved; void *invoke; } blk_t;
#define BLK(b, T) ((T)((blk_t *)(b))->invoke)
typedef void (*img_blk)(void *, void *);
typedef void (*seginfo_blk)(void *, const char *, u64, u64, int);
typedef void (*sectinfo_blk)(void *, const char *, const char *, u64, u64);
typedef void (*content_blk)(void *, const void *, u64, u64);
typedef void (*slice_blk)(void *, const void *, u64, size_t, _Bool *);
typedef void (*best_blk)(void *, const void *, u64, size_t);

extern u32 _dyld_image_count(void);
extern const void *_dyld_get_image_header(u32 i);
extern const char *_dyld_get_image_name(u32 i);
extern const void *_dyld_get_image_header_containing_address(const void *addr);
extern u32 mach_task_self_;
void *dlopen(const char *path, int mode);
void *dlsym(void *h, const char *name);
void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void free(void *p);
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, size_t n);
char *strdup(const char *s);
char *strrchr(const char *s, int c);
void *memcpy(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);
int open(const char *path, int flags, ...);
int close(int fd);
long pread(int fd, void *b, size_t n, off_t off);
off_t lseek(int fd, off_t off, int wh);
int *__error(void);

/* ------------------------------------------------------------------ leitura do cabeçalho */
static int segeq(const char *a, const char *b) { return strncmp(a, b, 16) == 0; }

static const mh64_t *as_mh(const void *h) {
    const mh64_t *mh = h;
    return mh && mh->magic == MH_MAGIC_64 ? mh : 0;
}

/* próximo comando de carga ou NULL; *i conta os comandos */
static const u8 *lc_next(const mh64_t *mh, const u8 *p, u32 *i) {
    const u8 *base = (const u8 *)(mh + 1);
    if (!p) { *i = 0; return mh->ncmds ? base : 0; }
    u32 sz = *(const u32 *)(p + 4);
    if (sz < 8) return 0;
    p += sz;
    if (++*i >= mh->ncmds || p >= base + mh->sizeofcmds) return 0;
    return p;
}
#define FOR_LC(mh, p, i) for (const u8 *p = lc_next(mh, 0, &i); p; p = lc_next(mh, p, &i))

static i64 slide_of(const mh64_t *mh) {
    u32 i;
    if (!mh) return 0;
    FOR_LC(mh, p, i) {
        const seg64_t *s = (const seg64_t *)p;
        if (s->cmd == LC_SEGMENT_64 && segeq(s->segname, "__TEXT")) return (i64)((u64)mh - s->vmaddr);
    }
    return 0;
}

static int uuid_of(const mh64_t *mh, u8 out[16]) {
    u32 i;
    if (out) memset(out, 0, 16);
    if (!mh) return 0;
    FOR_LC(mh, p, i) if (*(const u32 *)p == LC_UUID) { if (out) memcpy(out, p + 8, 16); return 1; }
    return 0;
}

static const char *install_name_of(const mh64_t *mh) {
    u32 i;
    if (!mh) return 0;
    FOR_LC(mh, p, i) {
        const dylib_cmd_t *d = (const dylib_cmd_t *)p;
        if (d->cmd == LC_ID_DYLIB && d->name < d->cmdsize) return (const char *)p + d->name;
    }
    return 0;
}

static int is_dylib_load(u32 cmd) {
    return cmd == LC_LOAD_DYLIB || cmd == LC_LOAD_WEAK_DYLIB || cmd == LC_REEXPORT_DYLIB || cmd == LC_LAZY_LOAD_DYLIB ||
           cmd == LC_LOAD_UPWARD_DYLIB;
}

/* ------------------------------------------------------------------ consultas por cabeçalho */
_Bool _dyld_get_image_uuid(const void *mh, u8 *uuid) { return uuid_of(as_mh(mh), uuid); }

i64 _dyld_get_image_slide(const void *mh) { return slide_of(as_mh(mh)); }

const void *_dyld_get_prog_image_header(void) { return _dyld_get_image_header(0); }

const void *_dyld_get_dyld_header(void) { return 0; }       /* não há imagem do dyld no processo */

_Bool _dyld_image_containing_address(const void *addr) { return _dyld_get_image_header_containing_address(addr) != 0; }

_Bool _dyld_present(void) { return 1; }

struct dyld_image_uuid_offset { u8 uuid[16]; u64 offsetInImage; const void *image; };
void _dyld_images_for_addresses(unsigned count, const void *addresses[], struct dyld_image_uuid_offset infos[]) {
    if (!addresses || !infos) return;
    for (unsigned k = 0; k < count; k++) {
        const void *h = _dyld_get_image_header_containing_address(addresses[k]);
        memset(&infos[k], 0, sizeof infos[k]);
        if (!h) continue;
        infos[k].image = h;
        infos[k].offsetInImage = (u64)addresses[k] - (u64)h;
        uuid_of(as_mh(h), infos[k].uuid);
    }
}

/* memória que não muda nem some: dentro de um segmento sem escrita (initprot) de uma imagem carregada */
_Bool _dyld_is_memory_immutable(const void *addr, size_t length) {
    const mh64_t *mh = as_mh(_dyld_get_image_header_containing_address(addr));
    if (!mh) return 0;
    i64 sl = slide_of(mh);
    u64 a = (u64)addr, e = a + length;
    u32 i;
    FOR_LC(mh, p, i) {
        const seg64_t *s = (const seg64_t *)p;
        if (s->cmd != LC_SEGMENT_64) continue;
        u64 lo = s->vmaddr + (u64)sl, hi = lo + s->vmsize;
        if (a >= lo && e <= hi) return !(s->initprot & VM_PROT_WRITE) && !segeq(s->segname, "__PAGEZERO");
    }
    return 0;
}

/* shared cache: o mOS não tem */
const void *_dyld_get_shared_cache_range(size_t *length) { if (length) *length = 0; return 0; }
_Bool _dyld_shared_cache_optimized(void) { return 0; }
_Bool _dyld_shared_cache_is_locally_built(void) { return 0; }
const char *_dyld_shared_cache_real_path(const char *path) { (void)path; return 0; }
const char *_dyld_shared_cache_file_path_containing_address(const void *addr) { (void)addr; return 0; }
_Bool _dyld_shared_cache_will_check_for_image_overrides(void) { return 0; }
_Bool _dyld_has_fix_for_radar(const char *radar) { (void)radar; return 0; }
u32 _dyld_launch_mode(void) { return 0; }
_Bool dyld_has_inserted_or_interposing_libraries(void) { return 0; }
_Bool dyld_process_is_restricted(void) { return 0; }
_Bool dyld_need_closure(const char *exec, const char *data) { (void)exec; (void)data; return 0; }
_Bool dyld_shared_cache_some_image_overridden(void) { return 0; }

/* interposição em tempo de execução: o carregador do mOS já aplicou os binds; nada é trocado */
void dyld_dynamic_interpose(const void *mh, const void *array, size_t count) { (void)mh; (void)array; (void)count; }

double dyldVersionNumber = 1241.0;
const unsigned char dyldVersionString[] = "@(#)PROGRAM:dyld  PROJECT:dyld-1241\n";

/* ------------------------------------------------------------------ APIs antigas */
void *dlopen_from(const char *path, int mode, void *caller) { (void)caller; return dlopen(path, mode); }
void *dlopen_audited(const char *path, int mode) { return dlopen(path, mode); }

static void *lookup(const char *sym) { return sym ? dlsym((void *)(long)-2, sym[0] == '_' ? sym + 1 : sym) : 0; }
void _dyld_lookup_and_bind(const char *sym, void **addr, void **module) {
    void *a = lookup(sym);
    if (addr) *addr = a;
    if (module) *module = 0;
}
void _dyld_lookup_and_bind_with_hint(const char *sym, const char *hint, void **addr, void **module) {
    (void)hint;
    _dyld_lookup_and_bind(sym, addr, module);
}
void _dyld_lookup_and_bind_fully(const char *sym, void **addr, void **module) { _dyld_lookup_and_bind(sym, addr, module); }

_Bool NSAddLibrary(const char *path) { return path && dlopen(path, 1) != 0; }
_Bool NSAddLibraryWithSearching(const char *path) { return NSAddLibrary(path); }

/* o nome casa com o caminho inteiro ou com o "nome curto" (libfoo de .../libfoo.B.dylib ou Foo de Foo.framework/Foo) */
static int libname_matches(const char *install, const char *want) {
    if (!install || !want) return 0;
    if (!strcmp(install, want)) return 1;
    const char *leaf = strrchr(install, '/');
    leaf = leaf ? leaf + 1 : install;
    size_t n = strlen(want);
    return !strncmp(leaf, want, n) && (leaf[n] == 0 || leaf[n] == '.');
}

i32 NSVersionOfRunTimeLibrary(const char *name) {
    u32 n = _dyld_image_count();
    for (u32 k = 0; k < n; k++) {
        const mh64_t *mh = as_mh(_dyld_get_image_header(k));
        u32 i;
        if (!mh) continue;
        FOR_LC(mh, p, i) {
            const dylib_cmd_t *d = (const dylib_cmd_t *)p;
            if (d->cmd == LC_ID_DYLIB && d->name < d->cmdsize && libname_matches((const char *)p + d->name, name))
                return (i32)d->current_version;
        }
    }
    return -1;
}

i32 NSVersionOfLinkTimeLibrary(const char *name) {
    const mh64_t *mh = as_mh(_dyld_get_image_header(0));
    u32 i;
    if (!mh) return -1;
    FOR_LC(mh, p, i) {
        const dylib_cmd_t *d = (const dylib_cmd_t *)p;
        if (is_dylib_load(d->cmd) && d->name < d->cmdsize && libname_matches((const char *)p + d->name, name))
            return (i32)d->current_version;
    }
    return -1;
}

/* ------------------------------------------------------------------ avisos de imagem (SPI do macOS 10.15+) */
typedef void (*loads_fn)(const void *mh, const char *path, _Bool unloadable);
typedef void (*bulk_fn)(unsigned count, const void *mhs[], const char *paths[]);
#define MAX_CB 16
static loads_fn cb_loads[MAX_CB];
static bulk_fn cb_bulk[MAX_CB];
static volatile int cb_lk;
static void cblock(void) { while (__sync_lock_test_and_set(&cb_lk, 1)) { } }
static void cbunlock(void) { __sync_lock_release(&cb_lk); }

static void deliver(loads_fn f1, bulk_fn f2, u32 first, u32 n) {
    if (!n) return;
    const void **mhs = calloc(n, sizeof *mhs);
    const char **paths = calloc(n, sizeof *paths);
    if (!mhs || !paths) { free(mhs); free(paths); return; }
    u32 m = 0;
    for (u32 i = 0; i < n; i++) {
        const void *h = _dyld_get_image_header(first + i);
        if (!h) continue;
        mhs[m] = h;
        paths[m] = _dyld_get_image_name(first + i);
        m++;
    }
    /* o dlclose do mOS nunca desmapeia: nenhuma imagem é "unloadable" de fato */
    if (f1) for (u32 i = 0; i < m; i++) f1(mhs[i], paths[i], 0);
    if (f2 && m) f2(m, mhs, paths);
    free(mhs);
    free(paths);
}

void _dyld_register_for_image_loads(loads_fn f) {
    if (!f) return;
    cblock();
    for (int i = 0; i < MAX_CB; i++) if (!cb_loads[i]) { cb_loads[i] = f; break; }
    cbunlock();
    deliver(f, 0, 0, _dyld_image_count());
}

void _dyld_register_for_bulk_image_loads(bulk_fn f) {
    if (!f) return;
    cblock();
    for (int i = 0; i < MAX_CB; i++) if (!cb_bulk[i]) { cb_bulk[i] = f; break; }
    cbunlock();
    deliver(0, f, 0, _dyld_image_count());
}

/* dyldimg.c (cx_dyld_notify_add) chama depois de cada dlopen com imagens novas */
void cx_dyld_spi_added(u32 first, u32 n) {
    loads_fn l[MAX_CB];
    bulk_fn b[MAX_CB];
    cblock();
    memcpy(l, cb_loads, sizeof l);
    memcpy(b, cb_bulk, sizeof b);
    cbunlock();
    for (int i = 0; i < MAX_CB; i++) {
        if (l[i]) deliver(l[i], 0, first, n);
        if (b[i]) deliver(0, b[i], first, n);
    }
}

/* ------------------------------------------------------------------ dyld_introspection.h */
typedef struct { const mh64_t *mh; char *path; } dimg_t;
typedef struct { u32 magic; } dproc_t;
typedef struct { u32 n; dimg_t img[]; } dsnap_t;
#define DPROC_MAGIC 0x64707263u

static int is_self(u32 task) { return task == 0 || task == mach_task_self_; }

void *dyld_process_create_for_task(u32 task, int *kr) {
    if (!is_self(task)) { if (kr) *kr = KERN_FAILURE; return 0; }
    dproc_t *p = malloc(sizeof *p);
    if (!p) { if (kr) *kr = KERN_RESOURCE_SHORTAGE; return 0; }
    p->magic = DPROC_MAGIC;
    if (kr) *kr = KERN_SUCCESS;
    return p;
}
void *dyld_process_create_for_current_task(void) { return dyld_process_create_for_task(mach_task_self_, 0); }
void dyld_process_dispose(void *process) { free(process); }

void *dyld_process_snapshot_create_for_process(void *process, int *kr) {
    dproc_t *pr = process;
    if (!pr || pr->magic != DPROC_MAGIC) { if (kr) *kr = KERN_FAILURE; return 0; }
    u32 n = _dyld_image_count();
    dsnap_t *s = malloc(sizeof *s + (size_t)n * sizeof(dimg_t));
    if (!s) { if (kr) *kr = KERN_RESOURCE_SHORTAGE; return 0; }
    s->n = 0;
    for (u32 i = 0; i < n; i++) {
        const mh64_t *mh = as_mh(_dyld_get_image_header(i));
        if (!mh) continue;
        const char *nm = _dyld_get_image_name(i);
        s->img[s->n].mh = mh;
        s->img[s->n].path = nm ? strdup(nm) : 0;
        s->n++;
    }
    if (kr) *kr = KERN_SUCCESS;
    return s;
}

/* retrato serializado de outro processo: o mOS não produz esse formato */
void *dyld_process_snapshot_create_from_data(void *buf, size_t size, void *r1, size_t r2) {
    (void)buf; (void)size; (void)r1; (void)r2;
    return 0;
}

void dyld_process_snapshot_dispose(void *snap) {
    dsnap_t *s = snap;
    if (!s) return;
    for (u32 i = 0; i < s->n; i++) free(s->img[i].path);
    free(s);
}

void dyld_process_snapshot_for_each_image(void *snap, void *block) {
    dsnap_t *s = snap;
    if (!s || !block) return;
    for (u32 i = 0; i < s->n; i++) BLK(block, img_blk)(block, &s->img[i]);
}

void *dyld_process_snapshot_get_shared_cache(void *snap) { (void)snap; return 0; }

u32 dyld_process_register_for_image_notifications(void *process, int *kr, void *queue, void *block) {
    (void)process; (void)queue; (void)block;
    if (kr) *kr = KERN_FAILURE;
    return 0;
}
u32 dyld_process_register_for_event_notification(void *process, int *kr, u32 event, void *queue, void *block) {
    (void)process; (void)event; (void)queue; (void)block;
    if (kr) *kr = KERN_FAILURE;
    return 0;
}
void dyld_process_unregister_for_notification(void *process, u32 handle) { (void)process; (void)handle; }

_Bool dyld_image_copy_uuid(void *image, u8 (*uuid)[16]) {
    dimg_t *im = image;
    return im && uuid_of(im->mh, uuid ? *uuid : 0);
}

const char *dyld_image_get_installname(void *image) {
    dimg_t *im = image;
    return im ? install_name_of(im->mh) : 0;
}

const char *dyld_image_get_file_path(void *image) {
    dimg_t *im = image;
    return im ? im->path : 0;
}

_Bool dyld_image_for_each_segment_info(void *image, void *block) {
    dimg_t *im = image;
    if (!im || !im->mh || !block) return 0;
    i64 sl = slide_of(im->mh);
    u32 i;
    FOR_LC(im->mh, p, i) {
        const seg64_t *s = (const seg64_t *)p;
        if (s->cmd != LC_SEGMENT_64) continue;
        char nm[17];
        memcpy(nm, s->segname, 16);
        nm[16] = 0;
        BLK(block, seginfo_blk)(block, nm, s->vmaddr + (u64)sl, s->vmsize, (int)s->initprot);
    }
    return 1;
}

_Bool dyld_image_for_each_section_info(void *image, void *block) {
    dimg_t *im = image;
    if (!im || !im->mh || !block) return 0;
    i64 sl = slide_of(im->mh);
    u32 i;
    FOR_LC(im->mh, p, i) {
        const seg64_t *s = (const seg64_t *)p;
        if (s->cmd != LC_SEGMENT_64) continue;
        const sect64_t *sc = (const sect64_t *)(s + 1);
        for (u32 k = 0; k < s->nsects; k++) {
            char seg[17], sect[17];
            memcpy(seg, sc[k].segname, 16);
            memcpy(sect, sc[k].sectname, 16);
            seg[16] = sect[16] = 0;
            BLK(block, sectinfo_blk)(block, seg, sect, sc[k].addr + (u64)sl, sc[k].size);
        }
    }
    return 1;
}

_Bool dyld_image_content_for_segment(void *image, const char *segname, void *block) {
    dimg_t *im = image;
    if (!im || !im->mh || !segname || !block) return 0;
    i64 sl = slide_of(im->mh);
    u32 i;
    FOR_LC(im->mh, p, i) {
        const seg64_t *s = (const seg64_t *)p;
        if (s->cmd != LC_SEGMENT_64 || !segeq(s->segname, segname)) continue;
        u64 a = s->vmaddr + (u64)sl;
        BLK(block, content_blk)(block, (const void *)a, a, s->vmsize);
        return 1;
    }
    return 0;
}

_Bool dyld_image_content_for_section(void *image, const char *segname, const char *sectname, void *block) {
    dimg_t *im = image;
    if (!im || !im->mh || !segname || !sectname || !block) return 0;
    i64 sl = slide_of(im->mh);
    u32 i;
    FOR_LC(im->mh, p, i) {
        const seg64_t *s = (const seg64_t *)p;
        if (s->cmd != LC_SEGMENT_64 || !segeq(s->segname, segname)) continue;
        const sect64_t *sc = (const sect64_t *)(s + 1);
        for (u32 k = 0; k < s->nsects; k++) {
            if (!segeq(sc[k].sectname, sectname)) continue;
            u64 a = sc[k].addr + (u64)sl;
            BLK(block, content_blk)(block, (const void *)a, a, sc[k].size);
            return 1;
        }
    }
    return 0;
}

/* shared cache: nenhum instalado, nenhum mapeado */
void dyld_for_each_installed_shared_cache(void *block) { (void)block; }
void dyld_for_each_installed_shared_cache_with_system_path(const char *root, void *block) { (void)root; (void)block; }
_Bool dyld_shared_cache_for_file(const char *path, void *block) { (void)path; (void)block; return 0; }
_Bool dyld_shared_cache_pin_mapping(void *cache) { (void)cache; return 0; }
void dyld_shared_cache_unpin_mapping(void *cache) { (void)cache; }
u64 dyld_shared_cache_get_base_address(void *cache) { (void)cache; return 0; }
u64 dyld_shared_cache_get_mapped_size(void *cache) { (void)cache; return 0; }
_Bool dyld_shared_cache_is_mapped_private(void *cache) { (void)cache; return 0; }
_Bool dyld_shared_cache_copy_uuid(void *cache, u8 (*uuid)[16]) { (void)cache; if (uuid) memset(*uuid, 0, 16); return 0; }
void dyld_shared_cache_for_each_file(void *cache, void *block) { (void)cache; (void)block; }
void dyld_shared_cache_for_each_image(void *cache, void *block) { (void)cache; (void)block; }
int dyld_shared_cache_iterate_text(const u8 *uuid, void *block) { (void)uuid; (void)block; return -1; }
int dyld_shared_cache_find_iterate_text(const u8 *uuid, const char *dirs[], void *block) {
    (void)uuid; (void)dirs; (void)block;
    return -1;
}

/* ------------------------------------------------------------------ mach-o/utils.h */
static const struct { const char *name; i32 type, subtype; } archs[] = {
    { "x86_64", CPU_TYPE_X86_64, 3 },
    { "x86_64h", CPU_TYPE_X86_64, 8 },
    { "i386", CPU_TYPE_X86, 3 },
    { "arm64", CPU_TYPE_ARM64, 0 },
    { "arm64e", CPU_TYPE_ARM64, 2 },
    { "arm64_32", CPU_TYPE_ARM64_32, 1 },
    { "armv7", CPU_TYPE_ARM, 9 },
    { "armv7s", CPU_TYPE_ARM, 11 },
    { "armv7k", CPU_TYPE_ARM, 12 },
    { "armv6", CPU_TYPE_ARM, 6 },
    { "armv6m", CPU_TYPE_ARM, 14 },
    { "armv7m", CPU_TYPE_ARM, 15 },
    { "armv7em", CPU_TYPE_ARM, 16 },
    { "ppc", CPU_TYPE_POWERPC, 0 },
    { "ppc64", CPU_TYPE_POWERPC64, 0 },
};
#define NARCH ((int)(sizeof archs / sizeof archs[0]))

_Bool macho_cpu_type_for_arch_name(const char *name, i32 *type, i32 *subtype) {
    if (!name) return 0;
    for (int i = 0; i < NARCH; i++)
        if (!strcmp(name, archs[i].name)) {
            if (type) *type = archs[i].type;
            if (subtype) *subtype = archs[i].subtype;
            return 1;
        }
    return 0;
}

const char *macho_arch_name_for_cpu_type(i32 type, i32 subtype) {
    i32 st = subtype & 0x00ffffff;                       /* sem CPU_SUBTYPE_MASK (LIB64, PTRAUTH_ABI) */
    if (type == CPU_TYPE_X86 && st == 4) st = 3;          /* CPU_SUBTYPE_486 e afins: i386 */
    if (type == CPU_TYPE_ARM64 && st == 1) st = 0;        /* arm64 v8 */
    for (int i = 0; i < NARCH; i++) if (archs[i].type == type && archs[i].subtype == st) return archs[i].name;
    return 0;
}

const char *macho_arch_name_for_mach_header(const void *mh) {
    const u32 *h = mh ? mh : _dyld_get_image_header(0);
    if (!h || (h[0] != MH_MAGIC_64 && h[0] != MH_MAGIC)) return 0;
    return macho_arch_name_for_cpu_type((i32)h[1], (i32)h[2]);
}

static u32 be32(const u8 *p) { return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3]; }
static u64 be64(const u8 *p) { return (u64)be32(p) << 32 | be32(p + 4); }

#if defined(__aarch64__)
#define HOST_CPU CPU_TYPE_ARM64
#else
#define HOST_CPU CPU_TYPE_X86_64
#endif

/* lê [off, off+n) do arquivo num buffer novo */
static u8 *read_at(int fd, u64 off, u64 n) {
    if (n == 0 || n > ((u64)1 << 34)) return 0;
    u8 *b = malloc((size_t)n);
    if (!b) return 0;
    u64 got = 0;
    while (got < n) {
        long r = pread(fd, b + got, (size_t)(n - got), (off_t)(off + got));
        if (r <= 0) { free(b); return 0; }
        got += (u64)r;
    }
    return b;
}

typedef struct { u32 type, subtype; u64 off, size; } slice_t;
#define MAX_SLICES 32

/* fatias do arquivo: 1 para Mach-O fino, n para universal; -errno */
static int slices_of(int fd, slice_t *sl, int *n) {
    u8 h[8 + 32 * MAX_SLICES];
    off_t end = lseek(fd, 0, 2);
    if (end < 0) return -E_FTYPE;
    long r = pread(fd, h, sizeof h, 0);
    if (r < 28) return -E_FTYPE;
    u32 m = *(const u32 *)h;
    if (m == MH_MAGIC_64 || m == MH_MAGIC) {
        sl[0].type = *(const u32 *)(h + 4);
        sl[0].subtype = *(const u32 *)(h + 8);
        sl[0].off = 0;
        sl[0].size = (u64)end;
        *n = 1;
        return 0;
    }
    u32 bm = be32(h);
    if (bm != FAT_MAGIC && bm != FAT_MAGIC_64) return -E_FTYPE;
    u32 cnt = be32(h + 4);
    int is64 = bm == FAT_MAGIC_64;
    u32 esz = is64 ? 32 : 20;
    if (cnt == 0 || cnt > MAX_SLICES || 8 + (long)cnt * esz > r) return -E_BADMACHO;
    for (u32 i = 0; i < cnt; i++) {
        const u8 *e = h + 8 + i * esz;
        sl[i].type = be32(e);
        sl[i].subtype = be32(e + 4);
        sl[i].off = is64 ? be64(e + 8) : be32(e + 8);
        sl[i].size = is64 ? be64(e + 16) : be32(e + 12);
        if (sl[i].off + sl[i].size > (u64)end) return -E_BADMACHO;
    }
    *n = (int)cnt;
    return 0;
}

int macho_for_each_slice_in_fd(int fd, void *block) {
    slice_t sl[MAX_SLICES];
    int n = 0, e = slices_of(fd, sl, &n);
    if (e) return -e;
    if (!block) return 0;
    for (int i = 0; i < n; i++) {
        u8 *b = read_at(fd, sl[i].off, sl[i].size);
        if (!b) return E_BADMACHO;
        _Bool stop = 0;
        BLK(block, slice_blk)(block, b, sl[i].off, (size_t)sl[i].size, &stop);
        free(b);
        if (stop) break;
    }
    return 0;
}

static int open_ro(const char *path) {
    if (!path) return -E_NOENT;
    int fd = open(path, 0);
    if (fd < 0) { int e = *__error(); return -(e ? e : E_NOENT); }
    return fd;
}

int macho_for_each_slice(const char *path, void *block) {
    int fd = open_ro(path);
    if (fd < 0) return -fd;
    int r = macho_for_each_slice_in_fd(fd, block);
    close(fd);
    return r;
}

/* a fatia que o mOS carregaria: a regra do carregador (pick_slice em kernel/compat/macho.c) é a última fatia com
 * o cputype do processo (x86_64, ou arm64 no tradutor), seja qual for o subtipo */
int macho_best_slice_in_fd(int fd, void *block) {
    slice_t sl[MAX_SLICES];
    int n = 0, e = slices_of(fd, sl, &n);
    if (e) return -e;
    int best = -1;
    for (int i = 0; i < n; i++) if ((i32)sl[i].type == HOST_CPU) best = i;
    if (best < 0) return E_BADARCH;
    if (!block) return 0;
    u8 *b = read_at(fd, sl[best].off, sl[best].size);
    if (!b) return E_BADMACHO;
    BLK(block, best_blk)(block, b, sl[best].off, (size_t)sl[best].size);
    free(b);
    return 0;
}

int macho_best_slice(const char *path, void *block) {
    int fd = open_ro(path);
    if (fd < 0) return -fd;
    int r = macho_best_slice_in_fd(fd, block);
    close(fd);
    return r;
}
