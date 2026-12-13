/*
 * mOS — teste de host de userland/libsystem/macho_swap.c contra o libmacho do macOS (as swap_* do <mach-o/swap.h>,
 * get_etext/get_edata/get_end e NSVersionOf*Library). Só no macOS: as de referência são as do sistema. O fonte
 * entra com os nomes trocados para mos_* (tools/macho_swap_hosttest.sh).
 */
#pragma clang diagnostic ignored "-Wdeprecated-declarations"
#include <stdio.h>
#include <stdint.h>
#include <string.h>
#include <mach-o/swap.h>
#include <mach-o/getsect.h>
#include <mach-o/dyld.h>

static uint64_t st = 0x243F6A8885A308D3ull;
static uint64_t rnd(void) { st ^= st << 13; st ^= st >> 7; st ^= st << 17; return st; }
static void fill(void *p, size_t n) { uint8_t *b = p; for (size_t i = 0; i < n; i++) b[i] = (uint8_t)rnd(); }
static int falhas, total;
#define CHECK(c, ...) do { total++; if (!(c)) { if (falhas++ < 100000) { printf("FALHA: "); printf(__VA_ARGS__); printf("\n"); } } } while (0)

/* uma estrutura só: f(p, ordem) */
#define UM(nome, tipo) do { \
    void mos_##nome(tipo *, enum NXByteOrder); \
    for (int k = 0; k < 200; k++) for (int o = 1; o <= 2; o++) { \
        tipo a, b; fill(&a, sizeof a); memcpy(&b, &a, sizeof a); \
        nome(&a, (enum NXByteOrder)o); mos_##nome(&b, (enum NXByteOrder)o); \
        CHECK(!memcmp(&a, &b, sizeof a), #nome " ordem %d", o); } } while (0)
/* vetor: f(p, n, ordem) */
#define VET(nome, tipo, ntipo) do { \
    void mos_##nome(tipo *, ntipo, enum NXByteOrder); \
    for (int k = 0; k < 200; k++) for (int o = 1; o <= 2; o++) { \
        tipo a[7], b[7]; fill(a, sizeof a); memcpy(b, a, sizeof a); \
        nome(a, 7, (enum NXByteOrder)o); mos_##nome(b, 7, (enum NXByteOrder)o); \
        CHECK(!memcmp(a, b, sizeof a), #nome " ordem %d", o); } } while (0)

unsigned long mos_get_etext(void), mos_get_edata(void), mos_get_end(void);
int32_t mos_NSVersionOfLinkTimeLibrary(const char *), mos_NSVersionOfRunTimeLibrary(const char *);
int dado_inicial = 7;   /* garante um __DATA,__data */

int main(void) {
    UM(swap_mach_header_64, struct mach_header_64);
    UM(swap_segment_command_64, struct segment_command_64);
    UM(swap_symtab_command, struct symtab_command);
    UM(swap_dysymtab_command, struct dysymtab_command);
    UM(swap_dylib_command, struct dylib_command);
    UM(swap_dylinker_command, struct dylinker_command);
    UM(swap_sub_framework_command, struct sub_framework_command);
    UM(swap_sub_umbrella_command, struct sub_umbrella_command);
    UM(swap_sub_library_command, struct sub_library_command);
    UM(swap_sub_client_command, struct sub_client_command);
    UM(swap_prebound_dylib_command, struct prebound_dylib_command);
    UM(swap_twolevel_hints_command, struct twolevel_hints_command);
    UM(swap_prebind_cksum_command, struct prebind_cksum_command);
    UM(swap_uuid_command, struct uuid_command);
    UM(swap_linkedit_data_command, struct linkedit_data_command);
    UM(swap_rpath_command, struct rpath_command);
    UM(swap_encryption_command, struct encryption_info_command);
    UM(swap_encryption_command_64, struct encryption_info_command_64);
    UM(swap_linker_option_command, struct linker_option_command);
    UM(swap_dyld_info_command, struct dyld_info_command);
    UM(swap_version_min_command, struct version_min_command);
    UM(swap_build_version_command, struct build_version_command);
    UM(swap_fvmlib_command, struct fvmlib_command);
    UM(swap_ident_command, struct ident_command);
    UM(swap_fvmfile_command, struct fvmfile_command);
    UM(swap_thread_command, struct thread_command);
    UM(swap_routines_command, struct routines_command);
    UM(swap_routines_command_64, struct routines_command_64);
    UM(swap_entry_point_command, struct entry_point_command);
    UM(swap_source_version_command, struct source_version_command);
    UM(swap_note_command, struct note_command);
    UM(swap_fileset_entry_command, struct fileset_entry_command);
    UM(swap_symseg_command, struct symseg_command);
    VET(swap_section, struct section, uint32_t);
    VET(swap_section_64, struct section_64, uint32_t);
    VET(swap_nlist, struct nlist, uint32_t);
    VET(swap_nlist_64, struct nlist_64, uint32_t);
    VET(swap_ranlib, struct ranlib, uint32_t);
    VET(swap_ranlib_64, struct ranlib_64, uint64_t);
    VET(swap_dylib_module, struct dylib_module, uint32_t);
    VET(swap_dylib_module_64, struct dylib_module_64, uint32_t);
    VET(swap_dylib_table_of_contents, struct dylib_table_of_contents, uint32_t);
    VET(swap_dylib_reference, struct dylib_reference, uint32_t);
    VET(swap_twolevel_hint, struct twolevel_hint, uint32_t);
    VET(swap_relocation_info, struct relocation_info, uint32_t);
    VET(swap_fat_arch_64, struct fat_arch_64, uint32_t);
    VET(swap_build_tool_version, struct build_tool_version, uint32_t);
    VET(swap_indirect_symbols, uint32_t, uint32_t);

    CHECK(mos_get_etext() == get_etext(), "get_etext %lx %lx", mos_get_etext(), get_etext());
    CHECK(mos_get_edata() == get_edata(), "get_edata %lx %lx", mos_get_edata(), get_edata());
    CHECK(mos_get_end() == get_end(), "get_end %lx %lx", mos_get_end(), get_end());
    const char *libs[] = {"System", "libSystem", "c", "Foundation", "nao_existe", "System.B"};
    for (unsigned i = 0; i < sizeof libs / sizeof *libs; i++) {
        CHECK(mos_NSVersionOfLinkTimeLibrary(libs[i]) == NSVersionOfLinkTimeLibrary(libs[i]),
              "LinkTime(%s) %x %x", libs[i], mos_NSVersionOfLinkTimeLibrary(libs[i]), NSVersionOfLinkTimeLibrary(libs[i]));
    }
    printf("macho_swap_hosttest: %d/%d ok (dado %d)\n", total - falhas, total, dado_inicial);
    return falhas != 0;
}
