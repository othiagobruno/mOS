/*
 * mOS — teste de host do SPI/introspecção do dyld do libSystem (userland/libsystem/dyld_spi.c) e das consultas de
 * versão por imagem (dyld_version.c), com duas imagens Mach-O montadas em memória e um universal gravado em arquivo.
 *
 *   gcc -O1 -Wall -DMOS_LIBSYS_SYSCALL -Iuserland/libsystem -c userland/libsystem/dyld_spi.c -o /tmp/dyld_spi_ls.o
 *   gcc -O1 -Wall -DMOS_LIBSYS_SYSCALL -Iuserland/libsystem -c userland/libsystem/dyld_version.c -o /tmp/dyld_version_ls.o
 *   gcc -O1 -Wall -fblocks tools/dyld_spi_host.c /tmp/dyld_spi_ls.o /tmp/dyld_version_ls.o -o /tmp/dyld_spi_host && /tmp/dyld_spi_host
 *
 * No Linux o gcc não tem -fblocks: use clang (-fblocks -lBlocksRuntime) ou rode no macOS.
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include <stdbool.h>
#include <unistd.h>
#include <fcntl.h>

static int ok, bad;
#define CHECK(c, ...) do { if (c) ok++; else { bad++; printf("FALHA %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* ---- imagens falsas */
typedef struct { uint32_t magic, cputype, cpusubtype, filetype, ncmds, sizeofcmds, flags, reserved; } mh_t;
typedef struct { uint32_t cmd, cmdsize; char segname[16]; uint64_t vmaddr, vmsize, fileoff, filesize; uint32_t maxprot, initprot, nsects, flags; } seg_t;
typedef struct { char sectname[16], segname[16]; uint64_t addr, size; uint32_t offset, align, reloff, nreloc, flags, r1, r2, r3; } sect_t;

static _Alignas(4096) uint8_t img_main[0x4000], img_lib[0x4000];
static const uint8_t UUID_MAIN[16] = { 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16 };
static const uint8_t UUID_LIB[16] = { 0xaa, 0xbb, 0xcc, 0xdd, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0x42 };

static uint8_t *put(uint8_t **p, const void *src, size_t n) { uint8_t *r = *p; memcpy(r, src, n); *p += n; return r; }

/* __TEXT (r-x, com __text) em [mh, mh+0x2000), __DATA (rw-) depois; vmaddr preferido 0x100000000 (slide = mh - isso) */
static void build(uint8_t *buf, int dylib, const uint8_t *uuid) {
    memset(buf, 0, 0x4000);
    mh_t *mh = (mh_t *)buf;
    mh->magic = 0xfeedfacf; mh->cputype = 0x01000007; mh->cpusubtype = 3; mh->filetype = dylib ? 6 : 2;
    uint8_t *p = buf + sizeof *mh;
    uint32_t n = 0;
    struct { seg_t s; sect_t t; } text = { { 0x19, sizeof(seg_t) + sizeof(sect_t), "__TEXT", 0x100000000ull, 0x2000, 0, 0x2000, 5, 5, 1, 0 },
                                           { "__text", "__TEXT", 0x100001000ull, 0x100, 0x1000, 4, 0, 0, 0, 0, 0, 0 } };
    put(&p, &text, sizeof text); n++;
    seg_t data = { 0x19, sizeof(seg_t), "__DATA", 0x100002000ull, 0x2000, 0x2000, 0x2000, 3, 3, 0, 0 };
    put(&p, &data, sizeof data); n++;
    uint32_t uc[6] = { 0x1b, 24 };
    memcpy(&uc[2], uuid, 16);
    put(&p, uc, sizeof uc); n++;
    uint32_t bv[6] = { 0x32, 24, 1, 0x000b0000, 0x000e0200, 0 };     /* macOS, minos 11.0, sdk 14.2 */
    put(&p, bv, sizeof bv); n++;
    if (dylib) {
        uint32_t id[6 + 8] = { 0x0d, 56, 24, 2, 0x00050300, 0x00010000 };
        strcpy((char *)&id[6], "/usr/lib/libteste.B.dylib");
        put(&p, id, sizeof id); n++;
    } else {
        uint32_t ld[6 + 8] = { 0x0c, 56, 24, 2, 0x00040100, 0x00010000 };
        strcpy((char *)&ld[6], "/usr/lib/libteste.B.dylib");
        put(&p, ld, sizeof ld); n++;
    }
    mh->ncmds = n;
    mh->sizeofcmds = (uint32_t)(p - buf - sizeof *mh);
}

/* ---- o que o dyld_spi.c importa */
unsigned mach_task_self_ = 0x103;
uint32_t _dyld_image_count(void) { return 2; }
const void *_dyld_get_image_header(uint32_t i) { return i == 0 ? img_main : i == 1 ? img_lib : 0; }
const char *_dyld_get_image_name(uint32_t i) { return i == 0 ? "/Aplicativos/T.app/Contents/MacOS/T" : i == 1 ? "/usr/lib/libteste.B.dylib" : 0; }
const void *_dyld_get_image_header_containing_address(const void *a) {
    const uint8_t *x = a;
    if (x >= img_main && x < img_main + sizeof img_main) return img_main;
    if (x >= img_lib && x < img_lib + sizeof img_lib) return img_lib;
    return 0;
}
static int nopen;
void *dlopen(const char *path, int mode) { (void)mode; nopen++; return path && !strcmp(path, "/x.dylib") ? (void *)0x20 : 0; }
void *dlsym(void *h, const char *name) { (void)h; return name && !strcmp(name, "abc") ? (void *)0x1234 : 0; }

/* ---- o que o dyld_spi.c exporta (protótipos do macOS) */
typedef void *dyld_process_t, *dyld_process_snapshot_t, *dyld_image_t, *dyld_shared_cache_t;
bool _dyld_get_image_uuid(const void *mh, uint8_t *uuid);
long _dyld_get_image_slide(const void *mh);
const void *_dyld_get_prog_image_header(void);
bool _dyld_image_containing_address(const void *addr);
bool _dyld_is_memory_immutable(const void *addr, size_t len);
struct dyld_image_uuid_offset { uint8_t uuid[16]; uint64_t offsetInImage; const void *image; };
void _dyld_images_for_addresses(unsigned count, const void *addresses[], struct dyld_image_uuid_offset infos[]);
const void *_dyld_get_shared_cache_range(size_t *len);
void _dyld_lookup_and_bind(const char *sym, void **addr, void **module);
bool NSAddLibrary(const char *path);
int32_t NSVersionOfRunTimeLibrary(const char *name);
int32_t NSVersionOfLinkTimeLibrary(const char *name);
void _dyld_register_for_image_loads(void (*f)(const void *, const char *, bool));
void _dyld_register_for_bulk_image_loads(void (*f)(unsigned, const void **, const char **));
void cx_dyld_spi_added(uint32_t first, uint32_t n);
dyld_process_t dyld_process_create_for_task(unsigned task, int *kr);
dyld_process_t dyld_process_create_for_current_task(void);
void dyld_process_dispose(dyld_process_t p);
dyld_process_snapshot_t dyld_process_snapshot_create_for_process(dyld_process_t p, int *kr);
void dyld_process_snapshot_dispose(dyld_process_snapshot_t s);
void dyld_process_snapshot_for_each_image(dyld_process_snapshot_t s, void (^b)(dyld_image_t));
dyld_shared_cache_t dyld_process_snapshot_get_shared_cache(dyld_process_snapshot_t s);
bool dyld_image_copy_uuid(dyld_image_t i, uint8_t (*uuid)[16]);
const char *dyld_image_get_installname(dyld_image_t i);
const char *dyld_image_get_file_path(dyld_image_t i);
bool dyld_image_for_each_segment_info(dyld_image_t i, void (^b)(const char *, uint64_t, uint64_t, int));
bool dyld_image_for_each_section_info(dyld_image_t i, void (^b)(const char *, const char *, uint64_t, uint64_t));
bool dyld_image_content_for_segment(dyld_image_t i, const char *seg, void (^b)(const void *, uint64_t, uint64_t));
bool dyld_image_content_for_section(dyld_image_t i, const char *seg, const char *sect, void (^b)(const void *, uint64_t, uint64_t));
void dyld_for_each_installed_shared_cache(void (^b)(dyld_shared_cache_t));
bool dyld_shared_cache_for_file(const char *path, void (^b)(dyld_shared_cache_t));
int dyld_shared_cache_iterate_text(const uint8_t *uuid, void (^b)(const void *));
bool macho_cpu_type_for_arch_name(const char *name, int *type, int *subtype);
const char *macho_arch_name_for_cpu_type(int type, int subtype);
const char *macho_arch_name_for_mach_header(const void *mh);
int macho_for_each_slice(const char *path, void (^b)(const void *, uint64_t, size_t, bool *));
int macho_best_slice(const char *path, void (^b)(const void *, uint64_t, size_t));
uint32_t dyld_get_sdk_version(const void *mh);
uint32_t dyld_get_min_os_version(const void *mh);
void dyld_get_image_versions(const void *mh, void (^b)(uint32_t platform, uint32_t sdk, uint32_t minos));

static int nloads, nbulk;
static void on_load(const void *mh, const char *path, bool unl) { (void)unl; if (mh && path) nloads++; }
static void on_bulk(unsigned n, const void **mhs, const char **paths) { if (mhs && paths) nbulk += (int)n; }

static void write_be32(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }

int main(void) {
    build(img_main, 0, UUID_MAIN);
    build(img_lib, 1, UUID_LIB);
    long slide = (long)((uint64_t)img_lib - 0x100000000ull);

    /* por cabeçalho */
    uint8_t u[16];
    CHECK(_dyld_get_image_uuid(img_lib, u) && !memcmp(u, UUID_LIB, 16), "uuid da lib");
    CHECK(!_dyld_get_image_uuid((const void *)u, u), "uuid de algo que não é Mach-O");
    CHECK(_dyld_get_image_slide(img_lib) == slide, "slide");
    CHECK(_dyld_get_prog_image_header() == img_main, "prog header");
    CHECK(_dyld_image_containing_address(img_lib + 100) && !_dyld_image_containing_address(&ok), "containing");
    CHECK(_dyld_is_memory_immutable(img_lib + 0x1000, 16), "__TEXT é imutável");
    CHECK(!_dyld_is_memory_immutable(img_lib + 0x2100, 16), "__DATA não é imutável");
    CHECK(!_dyld_is_memory_immutable(img_lib + 0x1ff8, 16), "faixa que atravessa segmentos");
    const void *addrs[2] = { img_lib + 0x1234, &ok };
    struct dyld_image_uuid_offset inf[2];
    _dyld_images_for_addresses(2, addrs, inf);
    CHECK(inf[0].image == img_lib && inf[0].offsetInImage == 0x1234 && !memcmp(inf[0].uuid, UUID_LIB, 16), "images_for_addresses");
    CHECK(inf[1].image == 0, "endereço fora de imagem");
    size_t len = 99;
    CHECK(_dyld_get_shared_cache_range(&len) == 0 && len == 0, "sem shared cache");
    void *a = 0;
    _dyld_lookup_and_bind("_abc", &a, 0);
    CHECK(a == (void *)0x1234, "lookup_and_bind tira o _");
    CHECK(NSAddLibrary("/x.dylib") && !NSAddLibrary("/nao"), "NSAddLibrary");
    CHECK(NSVersionOfRunTimeLibrary("teste") == 0x00050300, "runtime version pelo nome curto (regra -lteste)");
    CHECK(NSVersionOfRunTimeLibrary("libteste.B.dylib") == 0x00050300, "runtime version pela folha inteira");
    CHECK(NSVersionOfLinkTimeLibrary("teste") == 0x00040100, "link-time version");
    CHECK(NSVersionOfRunTimeLibrary("libnada") == -1, "lib ausente");

    /* avisos */
    _dyld_register_for_image_loads(on_load);
    _dyld_register_for_bulk_image_loads(on_bulk);
    CHECK(nloads == 2 && nbulk == 2, "imagens já carregadas: %d %d", nloads, nbulk);
    cx_dyld_spi_added(1, 1);
    CHECK(nloads == 3 && nbulk == 3, "imagem nova do dlopen: %d %d", nloads, nbulk);

    /* introspecção */
    int kr = -1;
    CHECK(dyld_process_create_for_task(0x999, &kr) == 0 && kr == 5, "outra task: KERN_FAILURE");
    dyld_process_t pr = dyld_process_create_for_current_task();
    dyld_process_snapshot_t sn = dyld_process_snapshot_create_for_process(pr, &kr);
    CHECK(sn && kr == 0, "retrato");
    CHECK(dyld_process_snapshot_get_shared_cache(sn) == 0, "retrato sem cache");
    __block int nimg = 0, nseg = 0, nsect = 0, gotuuid = 0, gotname = 0, textprot = 0;
    __block uint64_t textaddr = 0, sectaddr = 0;
    __block const void *content = 0;
    dyld_process_snapshot_for_each_image(sn, ^(dyld_image_t im) {
        nimg++;
        uint8_t uu[16];
        const char *in = dyld_image_get_installname(im);
        const char *fp = dyld_image_get_file_path(im);
        if (dyld_image_copy_uuid(im, &uu) && fp && !strcmp(fp, "/usr/lib/libteste.B.dylib")) {
            gotuuid = !memcmp(uu, UUID_LIB, 16);
            gotname = in && !strcmp(in, "/usr/lib/libteste.B.dylib");
            dyld_image_for_each_segment_info(im, ^(const char *sg, uint64_t va, uint64_t vs, int perm) {
                nseg++;
                if (!strcmp(sg, "__TEXT")) { textaddr = va; textprot = perm; (void)vs; }
            });
            dyld_image_for_each_section_info(im, ^(const char *sg, const char *sc, uint64_t va, uint64_t vs) {
                nsect++;
                if (!strcmp(sc, "__text")) sectaddr = va;
                (void)sg; (void)vs;
            });
            dyld_image_content_for_section(im, "__TEXT", "__text", ^(const void *c, uint64_t va, uint64_t vs) { content = c; (void)va; (void)vs; });
        } else if (fp && !strcmp(fp, "/Aplicativos/T.app/Contents/MacOS/T")) {
            if (in) gotname = -1;                     /* executável não tem install name */
        }
    });
    CHECK(nimg == 2, "duas imagens no retrato");
    CHECK(gotuuid == 1 && gotname == 1, "uuid e install name pelo dyld_image_t (%d %d)", gotuuid, gotname);
    CHECK(nseg == 2 && textaddr == (uint64_t)img_lib && textprot == 5, "segmentos com endereço de execução");
    CHECK(nsect == 1 && sectaddr == (uint64_t)img_lib + 0x1000, "seções");
    CHECK(content == img_lib + 0x1000, "conteúdo da seção");
    dyld_process_snapshot_dispose(sn);
    dyld_process_dispose(pr);
    __block int ncache = 0;
    dyld_for_each_installed_shared_cache(^(dyld_shared_cache_t c) { (void)c; ncache++; });
    CHECK(ncache == 0 && !dyld_shared_cache_for_file("/x", ^(dyld_shared_cache_t c) { (void)c; ncache++; }), "nenhum cache");
    CHECK(dyld_shared_cache_iterate_text(UUID_MAIN, ^(const void *i) { (void)i; }) == -1, "iterate_text sem cache");

    /* versões por imagem */
    CHECK(dyld_get_sdk_version(img_lib) == 0x000e0200 && dyld_get_min_os_version(img_lib) == 0x000b0000, "versões");
    __block uint32_t vp = 0, vs = 0, vm = 0;
    dyld_get_image_versions(img_lib, ^(uint32_t p, uint32_t s, uint32_t m) { vp = p; vs = s; vm = m; });
    CHECK(vp == 1 && vs == 0x000e0200 && vm == 0x000b0000, "dyld_get_image_versions");

    /* mach-o/utils.h */
    int t = 0, st = 0;
    CHECK(macho_cpu_type_for_arch_name("x86_64h", &t, &st) && t == 0x01000007 && st == 8, "x86_64h");
    CHECK(!macho_cpu_type_for_arch_name("vax", &t, &st), "arquitetura desconhecida");
    CHECK(!strcmp(macho_arch_name_for_cpu_type(0x0100000c, 0x80000002), "arm64e"), "arm64e com bits de ABI");
    CHECK(macho_arch_name_for_cpu_type(99, 0) == 0, "cpu desconhecida");
    CHECK(!strcmp(macho_arch_name_for_mach_header(0), "x86_64"), "arquitetura do executável");

    /* universal com x86_64 e arm64, cada fatia com 0x1000 bytes */
    char path[] = "/tmp/dyld_spi_fatXXXXXX";
    int fd = mkstemp(path);
    uint8_t fat[0x3000];
    memset(fat, 0, sizeof fat);
    write_be32(fat, 0xcafebabe); write_be32(fat + 4, 2);
    write_be32(fat + 8, 0x01000007); write_be32(fat + 12, 3); write_be32(fat + 16, 0x1000); write_be32(fat + 20, 0x1000); write_be32(fat + 24, 12);
    write_be32(fat + 28, 0x0100000c); write_be32(fat + 32, 0); write_be32(fat + 36, 0x2000); write_be32(fat + 40, 0x1000); write_be32(fat + 44, 14);
    memcpy(fat + 0x1000, img_main, 0x1000);
    memcpy(fat + 0x2000, img_main, 0x1000);
    ((mh_t *)(fat + 0x2000))->cputype = 0x0100000c;
    ((mh_t *)(fat + 0x2000))->cpusubtype = 0;
    CHECK(write(fd, fat, sizeof fat) == (long)sizeof fat, "grava universal");
    close(fd);
    __block int nsl = 0;
    static uint64_t offs[2];
    static const char *names[2];
    CHECK(macho_for_each_slice(path, ^(const void *s, uint64_t off, size_t sz, bool *stop) {
              if (nsl < 2) { offs[nsl] = off; names[nsl] = macho_arch_name_for_mach_header(s); }
              nsl++; (void)sz; (void)stop;
          }) == 0, "for_each_slice");
    CHECK(nsl == 2 && offs[0] == 0x1000 && offs[1] == 0x2000 && names[0] && !strcmp(names[0], "x86_64") && names[1] && !strcmp(names[1], "arm64"),
          "fatias e arquiteturas");
    __block uint64_t boff = 0;
    CHECK(macho_best_slice(path, ^(const void *s, uint64_t off, size_t sz) { boff = off; (void)s; (void)sz; }) == 0, "best_slice");
#if defined(__aarch64__)
    CHECK(boff == 0x2000, "best_slice do processo arm64");
#else
    CHECK(boff == 0x1000, "best_slice do processo x86_64");
#endif
    CHECK(macho_for_each_slice("/nao/existe", 0) == 2, "ENOENT");
    fd = open(path, O_WRONLY | O_TRUNC);
    CHECK(write(fd, "texto qualquer, nao e mach-o", 28) == 28, "grava texto");
    close(fd);
    CHECK(macho_for_each_slice(path, 0) == 79, "EFTYPE");
    unlink(path);

    printf("dyld_spi_host: %d ok, %d falha(s)\n", ok, bad);
    return bad != 0;
}
