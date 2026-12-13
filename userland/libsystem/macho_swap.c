/*
 * mOS libSystem — libmacho (<mach-o/swap.h>, <mach-o/getsect.h>) e os NSVersionOf*Library do <mach-o/dyld.h>.
 *
 * swap_*: trocam a ordem dos bytes de cada campo inteiro da estrutura, no lugar. Como no cctools, a função não
 * olha a ordem alvo para estruturas só de inteiros (trocar é a mesma operação nos dois sentidos); nomes de 16
 * bytes (segname, sectname) e o uuid ficam como estão. swap_mach_header/swap_load_command/swap_segment_command e
 * os do fat ficam em corpus2.c e libc_corpus.c.
 *
 * get_etext/get_edata/get_end: endereços do arquivo (sem o slide), como o libmacho, que lê o cabeçalho do
 * executável principal: fim de __TEXT,__text, fim de __DATA,__data e o maior vmaddr + vmsize dos segmentos.
 *
 * NSVersionOfLinkTimeLibrary/NSVersionOfRunTimeLibrary: a mesma regra de nome do dyld (nome da folha igual, ou
 * "lib<nome>.<algo>.dylib"); devolvem current_version ou -1.
 * Código próprio.
 */
#include "sys.h"

typedef struct { u32 magic, cputype, cpusubtype, filetype, ncmds, sizeofcmds, flags, reserved; } mh64_t;
typedef struct { u32 cmd, cmdsize; } lc_t;
typedef struct {
    u32 cmd, cmdsize; char segname[16]; u64 vmaddr, vmsize, fileoff, filesize; u32 maxprot, initprot, nsects, flags;
} seg64_t;
typedef struct {
    char sectname[16], segname[16]; u32 addr, size, offset, align, reloff, nreloc, flags, reserved1, reserved2;
} sect32_t;
typedef struct {
    char sectname[16], segname[16]; u64 addr, size; u32 offset, align, reloff, nreloc, flags, reserved1, reserved2, reserved3;
} sect64_t;
typedef struct { u32 n_strx; u8 n_type, n_sect; u16 n_desc; u32 n_value; } nlist32_t;
typedef struct { u32 n_strx; u8 n_type, n_sect; u16 n_desc; u64 n_value; } nlist64_t;

static u16 bs16(u16 v) { return __builtin_bswap16(v); }
static u32 bs32(u32 v) { return __builtin_bswap32(v); }
static u64 bs64(u64 v) { return __builtin_bswap64(v); }
static void sw32(void *p, int n) { u32 *q = p; for (int i = 0; i < n; i++) q[i] = bs32(q[i]); }

/* ---------------------------------------------------------------- estruturas só de u32 */
#define SWAP_U32S(nome, n) void nome(void *p, int order) { (void)order; if (p) sw32(p, n); }
SWAP_U32S(swap_symtab_command, 6)            /* cmd cmdsize symoff nsyms stroff strsize */
SWAP_U32S(swap_dysymtab_command, 20)
SWAP_U32S(swap_dylib_command, 6)             /* cmd cmdsize name.offset timestamp current_version compatibility_version */
SWAP_U32S(swap_dylinker_command, 3)
SWAP_U32S(swap_sub_framework_command, 3)
SWAP_U32S(swap_sub_umbrella_command, 3)
SWAP_U32S(swap_sub_library_command, 3)
SWAP_U32S(swap_sub_client_command, 3)
SWAP_U32S(swap_prebound_dylib_command, 5)    /* cmd cmdsize name nmodules linked_modules */
SWAP_U32S(swap_twolevel_hints_command, 4)
SWAP_U32S(swap_prebind_cksum_command, 3)
SWAP_U32S(swap_uuid_command, 2)              /* o uuid é uma sequência de bytes */
SWAP_U32S(swap_linkedit_data_command, 4)     /* cmd cmdsize dataoff datasize */
SWAP_U32S(swap_rpath_command, 3)
SWAP_U32S(swap_encryption_command, 5)
SWAP_U32S(swap_linker_option_command, 3)
SWAP_U32S(swap_dyld_info_command, 12)
/* o libmacho do macOS só troca cmd, cmdsize e version: o sdk (antes "reserved") fica como está */
SWAP_U32S(swap_version_min_command, 3)
SWAP_U32S(swap_build_version_command, 6)     /* cmd cmdsize platform minos sdk ntools */
SWAP_U32S(swap_fvmlib_command, 5)
SWAP_U32S(swap_ident_command, 2)
SWAP_U32S(swap_fvmfile_command, 4)          /* cmd cmdsize name.offset header_addr */
SWAP_U32S(swap_thread_command, 2)
SWAP_U32S(swap_routines_command, 10)
SWAP_U32S(swap_symseg_command, 4)

/* encryption_info_command_64 { cmd cmdsize cryptoff cryptsize cryptid pad }: o libmacho do macOS grava em cryptid o
 * pad trocado e deixa o pad como estava (conferido no host, tools/macho_swap_hosttest.sh); fica igual. */
void swap_encryption_command_64(void *p, int order) {
    (void)order;
    u32 *q = p;
    if (!q) return;
    sw32(q, 4);
    q[4] = bs32(q[5]);
}
void swap_build_tool_version(void *p, u32 ntools, int order) {
    (void)order;
    if (p) sw32(p, (int)(ntools * 2));       /* { tool, version } */
}
void swap_indirect_symbols(u32 *indirect, u32 n, int order) {
    (void)order;
    for (u32 i = 0; indirect && i < n; i++) indirect[i] = bs32(indirect[i]);
}
void swap_dylib_table_of_contents(void *toc, u32 n, int order) {
    (void)order;
    if (toc) sw32(toc, (int)(n * 2));         /* { symbol_index, module_index } */
}
void swap_ranlib(void *ranlibs, u32 n, int order) {
    (void)order;
    if (ranlibs) sw32(ranlibs, (int)(n * 2)); /* { ran_strx, ran_off } */
}
void swap_ranlib_64(void *ranlibs, u64 n, int order) {
    (void)order;
    u64 *q = ranlibs;
    for (u64 i = 0; q && i < n * 2; i++) q[i] = bs64(q[i]);
}
/* dylib_module (32 bits): 13 campos u32 */
void swap_dylib_module(void *mods, u32 n, int order) {
    (void)order;
    if (mods) sw32(mods, (int)(n * 13));
}
/* dylib_module_64: 12 u32 e o objc_module_info_addr (u64) no fim */
void swap_dylib_module_64(void *mods, u32 n, int order) {
    (void)order;
    u8 *p = mods;
    for (u32 i = 0; p && i < n; i++, p += 56) {
        sw32(p, 12);
        u64 v; __builtin_memcpy(&v, p + 48, 8); v = bs64(v); __builtin_memcpy(p + 48, &v, 8);
    }
}

/* ---------------------------------------------------------------- campos de bits */
/* Os campos de bits mudam de lugar com a ordem dos bytes: como no cctools, se a ordem alvo é a do host os dados
 * vieram na outra (troca e depois remonta os campos); senão os campos do host são remontados no layout de fora e
 * trocados. NXByteOrder: 1 little, 2 big; o host do mOS é little. */
enum { NX_LITTLE = 1 };
static int para_host(int order) { return order == NX_LITTLE; }

void swap_dylib_reference(u32 *refs, u32 n, int order) {     /* { isym:24, flags:8 } */
    for (u32 i = 0; refs && i < n; i++) {
        u32 w = refs[i];
        if (para_host(order)) { w = bs32(w); refs[i] = (w >> 8) | ((w & 0xff) << 24); }
        else refs[i] = bs32(((w & 0xffffff) << 8) | (w >> 24));
    }
}
void swap_twolevel_hint(u32 *hints, u32 n, int order) {      /* { isub_image:8, itoc:24 } */
    for (u32 i = 0; hints && i < n; i++) {
        u32 w = hints[i];
        if (para_host(order)) { w = bs32(w); hints[i] = (w >> 24) | ((w & 0xffffff) << 8); }
        else hints[i] = bs32(((w & 0xff) << 24) | (w >> 8));
    }
}
/* relocation_info { i32 r_address; u32 r_symbolnum:24, r_pcrel:1, r_length:2, r_extern:1, r_type:4 } e a
 * scattered_relocation_info { u32 r_address:24, r_type:4, r_length:2, r_pcrel:1, r_scattered:1; i32 r_value },
 * reconhecida pelo bit r_scattered (o bit mais alto da primeira palavra nas duas ordens) */
void swap_relocation_info(u32 *r, u32 n, int order) {
    for (u32 i = 0; r && i < n; i++, r += 2) {
        u32 w0 = r[0], w1 = r[1];
        if (para_host(order)) {
            w0 = bs32(w0); w1 = bs32(w1);
            if (w0 & 0x80000000u) {
                u32 pcrel = (w0 >> 30) & 1, len = (w0 >> 28) & 3, type = (w0 >> 24) & 15, addr = w0 & 0xffffff;
                r[0] = addr | type << 24 | len << 28 | pcrel << 30 | 1u << 31;
                r[1] = w1;
            } else {
                u32 sym = w1 >> 8, pcrel = (w1 >> 7) & 1, len = (w1 >> 5) & 3, ext = (w1 >> 4) & 1, type = w1 & 15;
                r[0] = w0;
                r[1] = sym | pcrel << 24 | len << 25 | ext << 27 | type << 28;
            }
        } else {
            if (w0 & 0x80000000u) {
                u32 addr = w0 & 0xffffff, type = (w0 >> 24) & 15, len = (w0 >> 28) & 3, pcrel = (w0 >> 30) & 1;
                r[0] = bs32(1u << 31 | pcrel << 30 | len << 28 | type << 24 | addr);
                r[1] = bs32(w1);
            } else {
                u32 sym = w1 & 0xffffff, pcrel = (w1 >> 24) & 1, len = (w1 >> 25) & 3, ext = (w1 >> 27) & 1, type = w1 >> 28;
                r[0] = bs32(w0);
                r[1] = bs32(sym << 8 | pcrel << 7 | len << 5 | ext << 4 | type);
            }
        }
    }
}

/* fat_arch_64 { i32 cputype, cpusubtype; u64 offset, size; u32 align, reserved } */
typedef struct { u32 cputype, cpusubtype; u64 offset, size; u32 align, reserved; } fat_arch64_t;
void swap_fat_arch_64(fat_arch64_t *fa, u32 n, int order) {
    (void)order;
    for (u32 i = 0; fa && i < n; i++) {
        fa[i].cputype = bs32(fa[i].cputype); fa[i].cpusubtype = bs32(fa[i].cpusubtype);
        fa[i].offset = bs64(fa[i].offset); fa[i].size = bs64(fa[i].size);
        fa[i].align = bs32(fa[i].align); fa[i].reserved = bs32(fa[i].reserved);
    }
}

/* ---------------------------------------------------------------- com campos de 64 bits */
void swap_mach_header_64(mh64_t *mh, int order) {
    (void)order;
    if (mh) sw32(mh, 8);
}
void swap_segment_command_64(seg64_t *sg, int order) {
    (void)order;
    if (!sg) return;
    sg->cmd = bs32(sg->cmd); sg->cmdsize = bs32(sg->cmdsize);
    sg->vmaddr = bs64(sg->vmaddr); sg->vmsize = bs64(sg->vmsize);
    sg->fileoff = bs64(sg->fileoff); sg->filesize = bs64(sg->filesize);
    sg->maxprot = bs32(sg->maxprot); sg->initprot = bs32(sg->initprot);
    sg->nsects = bs32(sg->nsects); sg->flags = bs32(sg->flags);
}
void swap_section(sect32_t *s, u32 nsects, int order) {
    (void)order;
    for (u32 i = 0; s && i < nsects; i++) sw32(&s[i].addr, 9);
}
void swap_section_64(sect64_t *s, u32 nsects, int order) {
    (void)order;
    for (u32 i = 0; s && i < nsects; i++) {
        s[i].addr = bs64(s[i].addr); s[i].size = bs64(s[i].size);
        sw32(&s[i].offset, 8);
    }
}
void swap_nlist(nlist32_t *sy, u32 n, int order) {
    (void)order;
    for (u32 i = 0; sy && i < n; i++) {
        sy[i].n_strx = bs32(sy[i].n_strx); sy[i].n_desc = bs16(sy[i].n_desc); sy[i].n_value = bs32(sy[i].n_value);
    }
}
void swap_nlist_64(nlist64_t *sy, u32 n, int order) {
    (void)order;
    for (u32 i = 0; sy && i < n; i++) {
        sy[i].n_strx = bs32(sy[i].n_strx); sy[i].n_desc = bs16(sy[i].n_desc); sy[i].n_value = bs64(sy[i].n_value);
    }
}
typedef struct { u32 cmd, cmdsize; u64 entryoff, stacksize; } entry_point_t;
void swap_entry_point_command(entry_point_t *ep, int order) {
    (void)order;
    if (!ep) return;
    ep->cmd = bs32(ep->cmd); ep->cmdsize = bs32(ep->cmdsize);
    ep->entryoff = bs64(ep->entryoff); ep->stacksize = bs64(ep->stacksize);
}
typedef struct { u32 cmd, cmdsize; u64 version; } source_version_t;
void swap_source_version_command(source_version_t *sv, int order) {
    (void)order;
    if (!sv) return;
    sv->cmd = bs32(sv->cmd); sv->cmdsize = bs32(sv->cmdsize); sv->version = bs64(sv->version);
}
typedef struct { u32 cmd, cmdsize; u64 init_address, init_module, r1, r2, r3, r4, r5, r6; } routines64_t;
void swap_routines_command_64(routines64_t *r, int order) {
    (void)order;
    if (!r) return;
    r->cmd = bs32(r->cmd); r->cmdsize = bs32(r->cmdsize);
    u64 *q = &r->init_address;
    for (int i = 0; i < 8; i++) q[i] = bs64(q[i]);
}
typedef struct { u32 cmd, cmdsize; char data_owner[16]; u64 offset, size; } note_t;
void swap_note_command(note_t *nc, int order) {
    (void)order;
    if (!nc) return;
    nc->cmd = bs32(nc->cmd); nc->cmdsize = bs32(nc->cmdsize);
    nc->offset = bs64(nc->offset); nc->size = bs64(nc->size);
}
typedef struct { u32 cmd, cmdsize; u64 vmaddr, fileoff; u32 entry_id, reserved; } fileset_t;
void swap_fileset_entry_command(fileset_t *fe, int order) {
    (void)order;
    if (!fe) return;
    fe->cmd = bs32(fe->cmd); fe->cmdsize = bs32(fe->cmdsize);
    fe->vmaddr = bs64(fe->vmaddr); fe->fileoff = bs64(fe->fileoff);
    fe->entry_id = bs32(fe->entry_id); fe->reserved = bs32(fe->reserved);
}

/* ---------------------------------------------------------------- getsect.h: fim de texto, dados e imagem */
const void *_dyld_get_image_header(u32 i);
u32 _dyld_image_count(void);
const sect64_t *getsectbyname(const char *seg, const char *sect);

unsigned long get_etext(void) {
    const sect64_t *s = getsectbyname("__TEXT", "__text");
    return s ? (unsigned long)(s->addr + s->size) : 0;
}
unsigned long get_edata(void) {
    const sect64_t *s = getsectbyname("__DATA", "__data");
    return s ? (unsigned long)(s->addr + s->size) : 0;
}
unsigned long get_end(void) {
    const mh64_t *mh = _dyld_get_image_header(0);
    if (!mh || mh->magic != 0xFEEDFACFu) return 0;
    const u8 *p = (const u8 *)(mh + 1);
    u64 end = 0;
    for (u32 i = 0; i < mh->ncmds; i++) {
        const seg64_t *s = (const seg64_t *)p;
        if (s->cmd == 0x19 && s->vmaddr + s->vmsize > end) end = s->vmaddr + s->vmsize;   /* LC_SEGMENT_64 */
        if (!s->cmdsize) break;
        p += s->cmdsize;
    }
    return (unsigned long)end;
}

/* ---------------------------------------------------------------- NSVersionOf*Library */
static size_t slen(const char *s) { size_t n = 0; while (s[n]) n++; return n; }
static int seq(const char *a, const char *b) { while (*a && *a == *b) { a++; b++; } return *a == *b; }
static int sneq(const char *a, const char *b, size_t n) { for (size_t i = 0; i < n; i++) if (a[i] != b[i]) return 0; return 1; }

/* regra do dyld: "Foundation" casa com .../Foundation (framework) e "z" com .../libz.1.dylib (-lz) */
static int nomes_casam(const char *install, const char *lib) {
    const char *leaf = install;
    for (const char *p = install; *p; p++) if (*p == '/') leaf = p + 1;
    if (seq(leaf, lib)) return 1;
    size_t ll = slen(leaf), nl = slen(lib);
    if (ll < nl + 9) return 0;
    if (!sneq(leaf, "lib", 3) || !seq(leaf + ll - 6, ".dylib") || !sneq(leaf + 3, lib, nl)) return 0;
    return leaf[nl + 3] == '.';
}

/* LC_LOAD_DYLIB, LC_LOAD_WEAK_DYLIB, LC_REEXPORT_DYLIB, LC_LAZY_LOAD_DYLIB, LC_LOAD_UPWARD_DYLIB */
static int eh_dep(u32 cmd) {
    return cmd == 0xc || cmd == 0x80000018u || cmd == 0x8000001fu || cmd == 0x20 || cmd == 0x80000023u;
}

/* current_version do primeiro comando de dylib (dep = dependências, senão LC_ID_DYLIB) que casa com o nome */
static i32 versao_em(const mh64_t *mh, const char *lib, int dep) {
    if (!mh || mh->magic != 0xFEEDFACFu) return -1;
    const u8 *p = (const u8 *)(mh + 1), *fim = p + mh->sizeofcmds;
    for (u32 i = 0; i < mh->ncmds && p + 8 <= fim; i++) {
        const u32 *c = (const u32 *)p;
        if (c[1] < 8 || p + c[1] > fim) break;
        if ((dep ? eh_dep(c[0]) : c[0] == 0xd) && c[1] >= 24 && c[2] < c[1]) {
            const char *nome = (const char *)p + c[2];
            int term = 0;
            for (u32 k = c[2]; k < c[1]; k++) if (!p[k]) { term = 1; break; }
            if (term && nomes_casam(nome, lib)) return (i32)c[4];
        }
        p += c[1];
    }
    return -1;
}

i32 NSVersionOfLinkTimeLibrary(const char *libraryName) {
    if (!libraryName) return -1;
    return versao_em(_dyld_get_image_header(0), libraryName, 1);
}

/* Procura a imagem carregada cujo LC_ID_DYLIB casa. As bibliotecas que o libSystem do mOS atende (libSystem,
 * libobjc, Foundation em C...) não são Mach-O no processo: para elas vale a versão com que o executável foi
 * ligado, que é a que o mOS cumpre. */
i32 NSVersionOfRunTimeLibrary(const char *libraryName) {
    if (!libraryName) return -1;
    u32 n = _dyld_image_count();
    for (u32 i = 0; i < n; i++) {
        i32 v = versao_em(_dyld_get_image_header(i), libraryName, 0);
        if (v != -1) return v;
    }
    return NSVersionOfLinkTimeLibrary(libraryName);
}
