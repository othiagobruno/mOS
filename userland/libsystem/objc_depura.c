/*
 * mOS libSystem — os dados e as funções que a libobjc exporta para depuradores e ferramentas (lldb, heap/leaks, o
 * MetadataReader do Swift): objc_debug_*, gdb_*, objc_cache_* e as tabelas de ponteiros marcados.
 *
 * Os valores descrevem o runtime do mOS, não o da Apple:
 *  - isa é ponteiro cru (sem isa empacotado nem indexado): as máscaras "magic"/"indexed" são 0 e a máscara de classe
 *    é a de ponteiros de usuário x86_64 (a mesma do objc_debug_isa_class_mask de objc.c);
 *  - não há ponteiros marcados (objc_debug_taggedpointer_mask = 0, em objc.c): deslocamentos e máscaras ficam 0 e as
 *    tabelas só guardam o que _objc_registerTaggedPointerClass registrar (objc_spi.c);
 *  - o 5º word da classe ("bits") guarda o class_ro_t compilado com os bits do Swift embaixo; o rw do mOS mora no 2º
 *    word do cache (objc.h). objc_debug_class_rw_data_mask mascara esse word;
 *  - o autorelease pool é uma pilha por thread (objc.c), não páginas AutoreleasePoolPage: os deslocamentos de página
 *    ficam 0 e quem os lê não encontra páginas;
 *  - gdb_objc_realized_classes é um NXMapTable nome → classe de verdade, preenchido a cada classe registrada
 *    (cx_objc_depura_classe, chamado por objc.c), e objc_debug_realized_class_generation_count conta essas entradas.
 */
#include "objc.h"
#include "libc.h"

typedef struct NXMapTable NXMapTable;
typedef struct { unsigned (*hash)(NXMapTable *, const void *); int (*isEqual)(NXMapTable *, const void *, const void *);
                 void (*free)(NXMapTable *, void *, void *); int style; } NXMapTablePrototype;
extern const NXMapTablePrototype NXStrValueMapPrototype;
NXMapTable *NXCreateMapTable(NXMapTablePrototype prototype, unsigned capacity);
void *NXMapInsert(NXMapTable *t, const void *key, const void *value);

/* ---------------------------------------------------------------- isa */
const uintptr_t objc_debug_isa_magic_mask = 0;
const uintptr_t objc_debug_isa_magic_value = 0;
const uintptr_t objc_debug_indexed_isa_magic_mask = 0;
const uintptr_t objc_debug_indexed_isa_magic_value = 0;
const uintptr_t objc_debug_indexed_isa_index_mask = 0;
const uintptr_t objc_debug_indexed_isa_index_shift = 0;
/* sem isa indexado: a tabela de classes indexadas fica vazia */
cx_class_t *objc_indexed_classes[1];
uintptr_t objc_indexed_classes_count = 0;
const uintptr_t objc_debug_class_rw_data_mask = 0x00007ffffffffff8ULL;
/* FAST_IS_SWIFT_STABLE: o compilador Swift liga o bit 1 do word "bits" das classes Swift (ABI estável) */
const uintptr_t objc_debug_swift_stable_abi_bit = 1UL << 1;

/* ---------------------------------------------------------------- ponteiros marcados (desligados no mOS) */
uintptr_t objc_debug_taggedpointer_obfuscator = 0;
const unsigned objc_debug_taggedpointer_slot_shift = 0;
const uintptr_t objc_debug_taggedpointer_slot_mask = 0;
const unsigned objc_debug_taggedpointer_payload_lshift = 0;
const unsigned objc_debug_taggedpointer_payload_rshift = 0;
cx_class_t *objc_debug_taggedpointer_classes[16];
const uintptr_t objc_debug_taggedpointer_ext_mask = 0;
const unsigned objc_debug_taggedpointer_ext_slot_shift = 0;
const uintptr_t objc_debug_taggedpointer_ext_slot_mask = 0;
const unsigned objc_debug_taggedpointer_ext_payload_lshift = 0;
const unsigned objc_debug_taggedpointer_ext_payload_rshift = 0;
cx_class_t *objc_debug_taggedpointer_ext_classes[256];
/* bits de marca das CFString constantes: as do mOS são objetos comuns (__cfstring corrigido em objc.c) */
const uintptr_t objc_debug_constant_cfstring_tag_bits = 0;

/* ---------------------------------------------------------------- autorelease pool (sem páginas) */
const uint32_t objc_debug_autoreleasepoolpage_magic_offset = 0;
const uint32_t objc_debug_autoreleasepoolpage_next_offset = 0;
const uint32_t objc_debug_autoreleasepoolpage_thread_offset = 0;
const uint32_t objc_debug_autoreleasepoolpage_parent_offset = 0;
const uint32_t objc_debug_autoreleasepoolpage_child_offset = 0;
const uint32_t objc_debug_autoreleasepoolpage_depth_offset = 0;
const uint32_t objc_debug_autoreleasepoolpage_hiwat_offset = 0;
const uint32_t objc_debug_autoreleasepoolpage_begin_offset = 0;
const uintptr_t objc_debug_autoreleasepoolpage_ptr_mask = 0;

/* ---------------------------------------------------------------- tabelas do runtime */
NXMapTable *gdb_objc_realized_classes;                 /* nome → classe */
NXMapTable *objc_debug_future_named_class_map;         /* nome → classe futura (objc_getFutureClass, objc_spi.c) */
NXMapTable *objc_debug_original_metaclass_map;         /* metaclasse duplicada → original (objc_duplicateClass) */
void *objc_debug_headerInfoRWs;                        /* o mOS não guarda header_info: as imagens são do carregador */
void *objc_debug_side_tables_map;                      /* sem side tables: a contagem fica no cabeçalho do objeto */
uintptr_t objc_debug_realized_class_generation_count;
uintptr_t objc_debug_methodSetImplementationCallCount;

/* objc.c: toda classe registrada (compilada, criada em tempo de execução ou fachada do libSystem) */
void cx_objc_depura_classe(cx_class_t *c) {
    cx_rw_t *rw = c ? c->vtable : 0;
    if (!rw || rw->magic != RW_MAGIC || !rw->name) return;
    if (!gdb_objc_realized_classes) gdb_objc_realized_classes = NXCreateMapTable(NXStrValueMapPrototype, 1024);
    if (gdb_objc_realized_classes) NXMapInsert(gdb_objc_realized_classes, rw->name, c);
    __sync_fetch_and_add(&objc_debug_realized_class_generation_count, 1);
}

/* nome sem demangling (o do class_ro_t para classe ainda não realizada) */
const char *objc_debug_class_getNameRaw(cx_class_t *c) {
    if (!c) return 0;
    cx_rw_t *rw = c->vtable;
    if (rw && rw->magic == RW_MAGIC) return rw->name;
    u64 ro = c->data & ~7ULL;
    return ro >= 0x1000 ? *(const char *const *)(ro + 24) : 0;
}
/* a classe "de verdade" de um ponteiro de classe / objeto, sem mandar mensagem (sem isa empacotado nem marcados) */
cx_class_t *gdb_class_getClass(cx_class_t *c) { return c; }
cx_class_t *gdb_object_getClass(id o) { return o ? o->isa : 0; }

/* ---------------------------------------------------------------- cache de métodos (Instruments, lldb)
 * `cache` aponta para o cache_t da classe (classe + 16); o rw do mOS está no 2º word dele, e a tabela de lá tem
 * baldes {SEL, IMP} de 16 bytes, a ordem do bucket_t x86_64 da Apple. */
typedef struct { SEL sel; IMP imp; } cx_balde_t;
static cx_rw_t *rw_do_cache(const void *cache) {
    cx_rw_t *rw = cache ? *(cx_rw_t *const *)((const u8 *)cache + 8) : 0;
    return rw && rw->magic == RW_MAGIC ? rw : 0;
}
cx_balde_t *objc_cache_buckets(const void *cache) { cx_rw_t *rw = rw_do_cache(cache); return rw ? (cx_balde_t *)rw->cache : 0; }
unsigned objc_cache_capacity(const void *cache) { cx_rw_t *rw = rw_do_cache(cache); return rw && rw->cache ? rw->cache_mask + 1 : 0; }
uint32_t objc_cache_occupied(const void *cache) { cx_rw_t *rw = rw_do_cache(cache); return rw && rw->cache ? rw->cache_used : 0; }
size_t objc_cache_bytesForCapacity(uint32_t cap) { return (size_t)cap * sizeof(cx_balde_t); }
