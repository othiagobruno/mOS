/*
 * mOS — a64rt: memória do runtime separada da do guest na arena de mmap. Ver rtmem.h.
 */
#include "rtmem.h"
#include "../a64/a64.h"
#include "../../kernel/include/syscall.h"

typedef a64rt_u64 u64_t;

static u64_t up(u64_t v, u64_t al) { return (v + al - 1) & ~(al - 1); }

void a64rt_mem_lock(a64rt_mem *m) {
    a64_u32 n = 0;
    while (__atomic_exchange_n(&m->lock, 1, __ATOMIC_ACQUIRE)) a64_host_spin(n++);
}
void a64rt_mem_unlock(a64rt_mem *m) { __atomic_store_n(&m->lock, 0, __ATOMIC_RELEASE); }
void a64rt_mem_fork_child(a64rt_mem *m) { m->lock = 0; }

static void reg_add(a64rt_mem *m, u64_t raw, u64_t rawlen, u64_t use, u64_t uselen, int pool) {
    int i;
    for (i = 0; i < m->n; i++) if (!m->r[i].rawlen) break;
    if (i == m->n) {
        if (m->n == A64RT_MEM_MAX) { m->overflow++; return; }
        m->n++;
    }
    m->r[i].raw = raw;
    m->r[i].use = use;
    m->r[i].uselen = uselen;
    m->r[i].pool = (u64_t)pool;
    __atomic_store_n(&m->r[i].rawlen, rawlen, __ATOMIC_RELEASE);
}

/* Faixa direta: pelo menos 2 MiB + 12 KiB, para o kernel alinhar o início a 2 MiB (ou mais) e o cursor ficar
 * múltiplo de 16 KiB depois da guarda de 4 KiB (rawlen + 4 KiB = uselen + 16 KiB). Os 12 KiB a mais deixam um
 * início múltiplo de 16 KiB caber mesmo sem esse alinhamento (o mmap comum, b = 0). Trava tomada. */
static u64_t map_direct(a64rt_mem *m, u64_t len, int pool, a64rt_mem_sys sys, void *ctx) {
    u64_t uselen = up(len ? len : 1, A64RT_MEM_GPAGE);
    if (uselen < A64RT_MEM_CHUNK) uselen = A64RT_MEM_CHUNK;
    if (uselen < len) return 0;                                    /* estouro */
    u64_t rawlen = uselen + A64RT_MEM_GPAGE - 0x1000;
    long r = sys(SYS_MMAP, (long)rawlen, 3, 0, ctx);
    if (r < 0 && r > -4096) r = sys(SYS_MMAP, (long)rawlen, 0, 0, ctx);
    if (r < 0 && r > -4096) return 0;
    u64_t raw = (u64_t)r, use = up(raw, A64RT_MEM_GPAGE);
    reg_add(m, raw, rawlen, use, uselen, pool);
    return use;
}

void *a64rt_mem_alloc(a64rt_mem *m, a64rt_u64 len, a64rt_mem_sys sys, void *ctx) {
    u64_t p = 0;
    a64rt_mem_lock(m);
    if (len && len <= A64RT_MEM_SMALL) {
        u64_t n = up(len, 0x1000);
        if (m->pool + n > m->pool_end || !m->pool) {
            u64_t b = map_direct(m, A64RT_MEM_CHUNK, 1, sys, ctx);
            if (b) { m->pool = b; m->pool_end = b + A64RT_MEM_CHUNK; }
        }
        if (m->pool && m->pool + n <= m->pool_end) { p = m->pool; m->pool += n; }
    } else if (len) {
        p = map_direct(m, len, 0, sys, ctx);
    }
    a64rt_mem_unlock(m);
    return (void *)p;
}

void a64rt_mem_free(a64rt_mem *m, void *p, a64rt_u64 len, a64rt_mem_sys sys, void *ctx) {
    (void)len;
    if (!p) return;
    a64rt_mem_lock(m);
    for (int i = 0; i < m->n; i++) {
        a64rt_mreg *e = &m->r[i];
        if (e->rawlen && !e->pool && e->use == (u64_t)p) {
            sys(SYS_MUNMAP, (long)e->raw, (long)e->rawlen, 0, ctx);
            e->rawlen = 0;
            while (m->n && !m->r[m->n - 1].rawlen) m->n--;
            break;
        }
    }
    a64rt_mem_unlock(m);
}

int a64rt_mem_hits_locked(const a64rt_mem *m, a64rt_u64 a, a64rt_u64 len) {
    u64_t e = a + len;
    if (e < a) e = ~0ull;
    for (int i = 0; i < m->n; i++) {
        const a64rt_mreg *r = &m->r[i];
        if (r->rawlen && a < r->raw + r->rawlen && e > r->raw) return 1;
    }
    return 0;
}

long a64rt_mem_guest_munmap(a64rt_mem *m, a64rt_u64 a, a64rt_u64 len, long how, a64rt_mem_sys sys, void *ctx,
                            a64rt_u64 *kept) {
    if (kept) *kept = 0;
    if (!len || (a & 0xFFF) || a + len < a) return sys(SYS_MUNMAP, (long)a, (long)len, how, ctx);
    u64_t end = up(a + len, 0x1000);
    if (end < a) return sys(SYS_MUNMAP, (long)a, (long)len, how, ctx);
    long first = 0;
    a64rt_mem_lock(m);
    if (!a64rt_mem_hits_locked(m, a, end - a)) {
        first = sys(SYS_MUNMAP, (long)a, (long)len, how, ctx);
        a64rt_mem_unlock(m);
        return first;
    }
    /* em ordem crescente: o pedaço logo abaixo de uma faixa do runtime não recua o cursor do kernel (a faixa e a
     * guarda dela ficam entre o fim do pedaço e o cursor); só o último pode recuar, até o fim da faixa */
    u64_t cur = a;
    while (cur < end) {
        u64_t lo = ~0ull, hi = 0;
        for (int i = 0; i < m->n; i++) {
            const a64rt_mreg *r = &m->r[i];
            u64_t rl = r->raw, rh = r->raw + r->rawlen;
            if (!r->rawlen || rh <= cur || rl >= end) continue;
            if (rl < lo) { lo = rl; hi = rh; }
        }
        if (lo == ~0ull) lo = hi = end;
        if (lo > cur) {
            long r = sys(SYS_MUNMAP, (long)cur, (long)(lo - cur), how, ctx);
            if (r < 0 && !first) first = r;
        }
        if (hi > end) hi = end;
        if (hi > lo && kept) *kept += hi - (lo > cur ? lo : cur);
        cur = hi > cur ? hi : end;
    }
    a64rt_mem_unlock(m);
    return first;
}

int a64rt_mem_fixed_span(long b, a64rt_u64 a, a64rt_u64 c, a64rt_u64 *lo, a64rt_u64 *hi) {
    u64_t l, h;
    if (b == 2 || b == 7 || (b == 3 && c)) {
        l = c & ~0xFFFull;
        h = up(c + a, 0x1000);
    } else if (b == 8 || b == 9) {
        l = c;
        h = c + up(a, 0x1000);
    } else return 0;
    if (h < l) h = ~0ull;
    *lo = l;
    *hi = h;
    return 1;
}
