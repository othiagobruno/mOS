/* Escolhas puras de tamanho e endereço da memória Mach (proc/machipc.c): mach_make_memory_entry, mach_vm_map e a
 * memória OOL de uma mensagem. g é a página do processo: 4096 no x86_64, 16384 no arm64 traduzido
 * (macho_page_size, docs/pagesize-arm64.md). O kernel continua mapeando páginas de 4 KiB; com g = 4096 as contas
 * são as mesmas de antes. Sem estado: tools/machpage_host.c testa no host. */
#pragma once

static inline unsigned long long mp_down(unsigned long long v, unsigned long long g) { return v & ~(g - 1); }
static inline unsigned long long mp_up(unsigned long long v, unsigned long long g) { return (v + g - 1) & ~(g - 1); }

/* mach_make_memory_entry: size e offset pedidos -> o objeto. create (MAP_MEM_NAMED_CREATE) = objeto novo do
 * tamanho; senão as páginas já mapeadas em [offset, offset + size) do chamador, a partir da página guest de offset.
 * Tamanho 0 vale uma página. */
typedef struct {
    unsigned long long size;     /* tamanho arredondado à página do processo (0 se pediram 0) */
    unsigned long long first;    /* primeiro byte de usuário compartilhado (não create) */
    unsigned long long npages;   /* páginas de 4 KiB do objeto */
    unsigned long long moff;     /* deslocamento do byte pedido dentro da primeira página guest */
    unsigned long long msize;    /* tamanho da entrada */
} mp_entry_t;
static inline mp_entry_t mp_entry(unsigned long long size, unsigned long long offset, int create, unsigned long long g) {
    mp_entry_t r;
    r.size = mp_up(size, g);
    unsigned long long s = r.size ? r.size : g;
    r.first = create ? 0 : mp_down(offset, g);
    r.moff = create ? 0 : (offset & (g - 1));
    r.msize = s;
    if (create) { r.npages = s / 4096; return r; }
    if (g == 4096) {
        /* x86_64: como sempre foi (o fim conta o tamanho já arredondado a partir de offset) */
        r.npages = (mp_up(offset + s, g) - r.first) / 4096;
        return r;
    }
    /* página guest: as páginas guest de [offset, offset + size), como o Mach. A entrada vai de moff até o fim
     * delas, então um vm_map de tamanho 0 (a entrada toda) não sai do objeto. */
    r.npages = (mp_up(offset + (size ? size : 1), g) - r.first) / 4096;
    r.msize = r.npages * 4096 - r.moff;
    return r;
}

/* mach_vm_map: byte start dentro do objeto e comprimento len -> páginas do objeto a mapear. O mapeamento começa na
 * página guest de start e cobre páginas guest inteiras; delta é o que se soma ao endereço base para chegar em start.
 * shared é quantas dessas páginas o objeto tem (as que faltam até fechar a página guest saem zeradas, privadas).
 * shared == 0: o pedido sai do objeto (KERN_INVALID_ARGUMENT). */
typedef struct {
    unsigned long long pfirst, npages, shared, delta;
} mp_map_t;
static inline mp_map_t mp_map(unsigned long long start, unsigned long long len, unsigned long long obj_pages,
                              unsigned long long g) {
    mp_map_t r;
    unsigned long long lo = mp_down(start, g);
    r.pfirst = lo / 4096;
    r.npages = (mp_up(start + len, g) - lo) / 4096;
    r.delta = start - lo;
    r.shared = 0;
    /* os bytes pedidos têm de estar no objeto; o fim da página guest depois deles, não */
    unsigned long long need = (mp_up(start + len, 4096) - lo) / 4096;
    if (!len || r.pfirst + need > obj_pages || r.pfirst > obj_pages) return r;
    r.shared = obj_pages - r.pfirst < r.npages ? obj_pages - r.pfirst : r.npages;
    return r;
}

/* VM_FLAGS_ANYWHERE: o cursor de mmap anda em 4 KiB; o mapeamento começa na página guest seguinte */
static inline unsigned long long mp_place(unsigned long long cursor, unsigned long long g) { return mp_up(cursor, g); }
