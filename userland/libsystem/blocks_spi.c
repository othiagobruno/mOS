/*
 * mOS libSystem — libsystem_blocks: o resto da API pública e da SPI do runtime de blocos (<Block.h>,
 * <Block_private.h>) que fica fora do objc.c (lá moram _Block_copy/_Block_release/_Block_object_*):
 *
 *   _Block_signature, _Block_has_signature, _Block_layout, _Block_extended_layout, Block_size, _Block_use_stret,
 *   _Block_isDeallocating, _Block_tryRetain, _Block_use_RR2, e as classes que o runtime ainda exporta por compatibilidade
 *   (_NSConcreteAutoBlock, _NSConcreteFinalizingBlock, _NSConcreteWeakBlockVariable, da época do GC).
 *
 * Layout do descritor (ABI do clang, igual ao libclosure):
 *   { reserved, size }                               sempre
 *   { copy, dispose }                                se flags & BLOCK_HAS_COPY_DISPOSE (1 << 25)
 *   { signature, layout }                            se flags & BLOCK_HAS_SIGNATURE (1 << 30)
 * Com BLOCK_SMALL_DESCRIPTOR (1 << 22, arm64e) o descritor é { u32 size; i32 signature, layout, copy, dispose }
 * com deslocamentos relativos ao próprio campo; o clang só gera isso no arm64e, mas o caminho fica pronto.
 * Código próprio.
 */
#include "sys.h"

enum {
    BLOCK_DEALLOCATING = 0x0001,
    BLOCK_REFCOUNT_MASK = 0xfffe,
    BLOCK_SMALL_DESCRIPTOR = 1 << 22,
    BLOCK_NEEDS_FREE = 1 << 24,
    BLOCK_HAS_COPY_DISPOSE = 1 << 25,
    BLOCK_IS_GLOBAL = 1 << 28,
    BLOCK_USE_STRET = 1 << 29,
    BLOCK_HAS_SIGNATURE = 1 << 30,
    BLOCK_HAS_EXTENDED_LAYOUT = (int)(1u << 31),
};

typedef struct {
    void *isa;
    volatile int flags;
    int reserved;
    void *invoke;
    void *desc;
} blk_t;

typedef struct { u32 size; i32 signature, layout, copy, dispose; } blk_small_desc_t;

/* As três classes antigas: no libclosure são void *[32] exportados; só o endereço importa (ninguém cria blocos
 * com elas desde o fim do GC, mas binários antigos ainda as importam para comparar o isa). */
void *_NSConcreteAutoBlock[32];
void *_NSConcreteFinalizingBlock[32];
void *_NSConcreteWeakBlockVariable[32];

static const void *rel_ptr(const i32 *field) {
    return *field ? (const void *)((const u8 *)field + *field) : 0;
}

/* endereço do par { signature, layout } no descritor clássico, ou 0 sem BLOCK_HAS_SIGNATURE */
static const void *const *sig_pair(const blk_t *b) {
    if (!b || !b->desc || !(b->flags & BLOCK_HAS_SIGNATURE)) return 0;
    const u8 *d = (const u8 *)b->desc + 2 * sizeof(u64);
    if (b->flags & BLOCK_HAS_COPY_DISPOSE) d += 2 * sizeof(void *);
    return (const void *const *)d;
}

int _Block_has_signature(void *aBlock) {
    const blk_t *b = aBlock;
    return b && (b->flags & BLOCK_HAS_SIGNATURE) ? 1 : 0;
}

const char *_Block_signature(void *aBlock) {
    const blk_t *b = aBlock;
    if (!b || !(b->flags & BLOCK_HAS_SIGNATURE) || !b->desc) return 0;
    if (b->flags & BLOCK_SMALL_DESCRIPTOR) return rel_ptr(&((const blk_small_desc_t *)b->desc)->signature);
    return (const char *)sig_pair(b)[0];
}

/* layout das capturas: com BLOCK_HAS_EXTENDED_LAYOUT é o "extended layout" (string ou valor imediato < 0x1000);
 * sem ele é o layout do GC antigo. Cada função devolve só o seu tipo, como no libclosure. */
static const u8 *layout_raw(const blk_t *b) {
    if (!b || !(b->flags & BLOCK_HAS_SIGNATURE) || !b->desc) return 0;
    if (b->flags & BLOCK_SMALL_DESCRIPTOR) {
        const i32 *f = &((const blk_small_desc_t *)b->desc)->layout;
        /* valor imediato (< 0x1000) não é deslocamento */
        if ((u32)*f < 0x1000) return (const u8 *)(uintptr_t)(u32)*f;
        return rel_ptr(f);
    }
    return (const u8 *)sig_pair(b)[1];
}

const u8 *_Block_layout(void *aBlock) {
    const blk_t *b = aBlock;
    if (!b || (b->flags & BLOCK_HAS_EXTENDED_LAYOUT)) return 0;
    return layout_raw(b);
}

const u8 *_Block_extended_layout(void *aBlock) {
    const blk_t *b = aBlock;
    if (!b || !(b->flags & BLOCK_HAS_EXTENDED_LAYOUT)) return 0;
    const u8 *l = layout_raw(b);
    /* o libclosure devolve "" para o layout vazio (ponteiro nulo com a flag ligada) */
    return l ? l : (const u8 *)"";
}

/* sem o "_" na frente: é assim que o libsystem_blocks exporta */
size_t Block_size(void *aBlock) {
    const blk_t *b = aBlock;
    if (!b || !b->desc) return 0;
    if (b->flags & BLOCK_SMALL_DESCRIPTOR) return ((const blk_small_desc_t *)b->desc)->size;
    return (size_t)((const u64 *)b->desc)[1];
}

/* BLOCK_USE_STRET só vale junto de BLOCK_HAS_SIGNATURE (a flag antiga sem assinatura é ignorada) */
int _Block_use_stret(void *aBlock) {
    const blk_t *b = aBlock;
    if (!b) return 0;
    int want = BLOCK_HAS_SIGNATURE | BLOCK_USE_STRET;
    return (b->flags & want) == want;
}

int _Block_isDeallocating(const void *aBlock) {
    const blk_t *b = aBlock;
    return b && (b->flags & BLOCK_DEALLOCATING) ? 1 : 0;
}

/* +1 se o bloco não está sendo desalocado (o objc_storeWeak/ARC usa isto para blocos no heap) */
int _Block_tryRetain(const void *aBlock) {
    blk_t *b = (blk_t *)aBlock;
    if (!b) return 0;
    if (b->flags & BLOCK_IS_GLOBAL) return 1;
    if (!(b->flags & BLOCK_NEEDS_FREE)) return 1;          /* na pilha: vale enquanto o frame vive */
    for (;;) {
        int f = b->flags;
        if (f & BLOCK_DEALLOCATING) return 0;
        if ((f & BLOCK_REFCOUNT_MASK) == BLOCK_REFCOUNT_MASK) return 1;   /* saturado: imortal */
        if (__sync_bool_compare_and_swap(&b->flags, f, f + 2)) return 1;
    }
}

/* _Block_use_RR2: o libobjc da Apple registra aqui os seus retain/release/destructInstance para o runtime de blocos.
 * O objc.c do mOS já trata blocos direto (objc_retain/objc_release de bloco passam por _Block_copy/_Block_release),
 * então os callbacks só ficam guardados. */
typedef struct { size_t size; void (*retain)(const void *); void (*release)(const void *); void (*destructInstance)(const void *); } blk_rr_t;
static blk_rr_t g_rr;
void _Block_use_RR2(const blk_rr_t *cb) {
    if (!cb) return;
    size_t n = cb->size < sizeof g_rr ? cb->size : sizeof g_rr;
    __builtin_memcpy(&g_rr, cb, n);
}
