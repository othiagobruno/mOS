/*
 * mOS libSystem — CFBurstTrie: o dicionário de prefixos do CoreFoundation (SPI usada por busca, correção e
 * completar palavras). Chave = bytes UTF-8; valor = um payload de 32 bits (e um peso).
 *
 * A estrutura aqui é um vetor ordenado de chaves com busca binária, não a "burst trie" de nós da Apple: a
 * interface é a mesma (inserir, achar, cursor que avança por bytes, percorrer por prefixo, gravar e abrir).
 * Chave repetida: fica o payload de maior peso (empate = o mais novo), como a inserção com peso do CF.
 *
 * Arquivo gravado por CFBurstTrieSerialize: formato próprio do mOS ("mOSBTRI1" + entradas). Ele abre o que o
 * mOS gravou; um arquivo de trie gerado no macOS (formato binário da Apple) é recusado (CreateFromFile = NULL).
 */
#include "foundation.h"
#include "libc.h"

long CFStringGetBytes(id s, long loc, long len, u32 enc, u8 loss, u8 ext, u8 *buf, long max, long *used);
long CFStringGetLength(id s);
id CFStringCreateWithCString(void *alloc, const char *s, unsigned enc);
int open(const char *p, int flags, ...);
int close(int fd);
ssize_t read(int fd, void *b, size_t n);

typedef struct { long location, length; } cfbt_range_t;
typedef struct { u8 *k; u32 n, payload, weight; } cfbt_ent;
typedef struct { volatile long rc; cfbt_ent *e; long n, cap; } cfbt_t;
typedef struct { cfbt_t *t; u8 *p; long n, cap; } cfbt_cursor_t;
typedef void (*cfbt_walk1_t)(void *ctx, const u8 *key, u32 len, u32 payload);
typedef void (*cfbt_walk2_t)(void *ctx, const u8 *key, u32 len, u32 payload, u8 *stop);

static int cfbt_cmp(const u8 *a, u32 an, const u8 *b, u32 bn) {
    u32 m = an < bn ? an : bn;
    int c = memcmp(a, b, m);
    return c ? c : (an < bn ? -1 : an > bn);
}
/* primeira posição com chave >= (k, n) */
static long cfbt_lower(cfbt_t *t, const u8 *k, u32 n) {
    long lo = 0, hi = t->n;
    while (lo < hi) {
        long mid = (lo + hi) / 2;
        if (cfbt_cmp(t->e[mid].k, t->e[mid].n, k, n) < 0) lo = mid + 1; else hi = mid;
    }
    return lo;
}
static long cfbt_find(cfbt_t *t, const u8 *k, u32 n) {
    long i = cfbt_lower(t, k, n);
    return i < t->n && !cfbt_cmp(t->e[i].k, t->e[i].n, k, n) ? i : -1;
}
static u8 cfbt_put(cfbt_t *t, const u8 *k, long n, u32 weight, u32 payload) {
    if (!t || !k || n <= 0 || n > 0xFFFFFF) return 0;
    long i = cfbt_lower(t, k, (u32)n);
    if (i < t->n && !cfbt_cmp(t->e[i].k, t->e[i].n, k, (u32)n)) {
        if (weight >= t->e[i].weight) { t->e[i].payload = payload; t->e[i].weight = weight; }
        return 1;
    }
    if (t->n == t->cap) {
        long c = t->cap ? t->cap * 2 : 64;
        cfbt_ent *ne = realloc(t->e, (size_t)c * sizeof *ne);
        if (!ne) return 0;
        t->e = ne; t->cap = c;
    }
    u8 *copy = malloc((size_t)n);
    if (!copy) return 0;
    memcpy(copy, k, (size_t)n);
    memmove(&t->e[i + 1], &t->e[i], (size_t)(t->n - i) * sizeof *t->e);
    t->e[i].k = copy; t->e[i].n = (u32)n; t->e[i].payload = payload; t->e[i].weight = weight;
    t->n++;
    return 1;
}

/* ---- chaves em UTF-8 */
static u8 *cfbt_utf8_of_string(id s, cfbt_range_t r, long *outn) {
    *outn = 0;
    if (!s) return 0;
    long len = CFStringGetLength(s);
    if (r.location < 0 || r.length <= 0 || r.location + r.length > len) return 0;
    long need = 0;
    CFStringGetBytes(s, r.location, r.length, 0x08000100u, 0, 0, 0, 0, &need);
    if (need <= 0) return 0;
    u8 *b = malloc((size_t)need);
    if (!b) return 0;
    CFStringGetBytes(s, r.location, r.length, 0x08000100u, 0, 0, b, need, outn);
    return b;
}
static u8 *cfbt_utf8_of_unichars(const u16 *c, long n, long *outn) {
    *outn = 0;
    if (!c || n <= 0) return 0;
    u8 *b = malloc((size_t)n * 3 + 1), *o = b;
    if (!b) return 0;
    for (long i = 0; i < n; i++) {
        u32 cp = c[i];
        if (cp >= 0xD800 && cp < 0xDC00 && i + 1 < n && c[i + 1] >= 0xDC00 && c[i + 1] < 0xE000) {
            cp = 0x10000 + ((cp - 0xD800) << 10) + (c[i + 1] - 0xDC00);
            i++;
        }
        if (cp < 0x80) *o++ = (u8)cp;
        else if (cp < 0x800) { *o++ = (u8)(0xC0 | cp >> 6); *o++ = (u8)(0x80 | (cp & 0x3F)); }
        else if (cp < 0x10000) { *o++ = (u8)(0xE0 | cp >> 12); *o++ = (u8)(0x80 | ((cp >> 6) & 0x3F)); *o++ = (u8)(0x80 | (cp & 0x3F)); }
        else { *o++ = (u8)(0xF0 | cp >> 18); *o++ = (u8)(0x80 | ((cp >> 12) & 0x3F)); *o++ = (u8)(0x80 | ((cp >> 6) & 0x3F)); *o++ = (u8)(0x80 | (cp & 0x3F)); }
    }
    *outn = o - b;
    return b;
}

/* ---- criação e ciclo de vida (não é objeto CF: CFBurstTrieRetain/Release) */
cfbt_t *CFBurstTrieCreate(void) { cfbt_t *t = calloc(1, sizeof *t); if (t) t->rc = 1; return t; }
/* as opções (compressão de prefixo/bitmap) mudam só o formato interno da Apple */
cfbt_t *CFBurstTrieCreateWithOptions(id opts) { (void)opts; return CFBurstTrieCreate(); }
cfbt_t *CFBurstTrieRetain(cfbt_t *t) { if (t) __sync_fetch_and_add(&t->rc, 1); return t; }
void CFBurstTrieRelease(cfbt_t *t) {
    if (!t || __sync_sub_and_fetch(&t->rc, 1) > 0) return;
    for (long i = 0; i < t->n; i++) free(t->e[i].k);
    free(t->e);
    free(t);
}
long CFBurstTrieGetCount(cfbt_t *t) { return t ? t->n : 0; }

/* ---- inserção (Insert* usam CFIndex; Add* usam uint32_t) */
u8 CFBurstTrieAddUTF8StringWithWeight(cfbt_t *t, const u8 *k, long n, u32 w, u32 p) { return cfbt_put(t, k, n, w, p); }
u8 CFBurstTrieAddUTF8String(cfbt_t *t, const u8 *k, long n, u32 p) { return cfbt_put(t, k, n, 1, p); }
u8 CFBurstTrieInsertUTF8StringWithWeight(cfbt_t *t, const u8 *k, long n, long w, long p) { return cfbt_put(t, k, n, (u32)w, (u32)p); }
u8 CFBurstTrieInsertUTF8String(cfbt_t *t, const u8 *k, long n, long p) { return cfbt_put(t, k, n, 1, (u32)p); }
static u8 cfbt_put_chars(cfbt_t *t, const u16 *c, long n, u32 w, u32 p) {
    long kn; u8 *k = cfbt_utf8_of_unichars(c, n, &kn);
    u8 ok = cfbt_put(t, k, kn, w, p);
    free(k);
    return ok;
}
u8 CFBurstTrieAddCharactersWithWeight(cfbt_t *t, const u16 *c, long n, u32 w, u32 p) { return cfbt_put_chars(t, c, n, w, p); }
u8 CFBurstTrieAddCharacters(cfbt_t *t, const u16 *c, long n, u32 p) { return cfbt_put_chars(t, c, n, 1, p); }
u8 CFBurstTrieInsertCharactersWithWeight(cfbt_t *t, const u16 *c, long n, long w, long p) { return cfbt_put_chars(t, c, n, (u32)w, (u32)p); }
u8 CFBurstTrieInsertCharacters(cfbt_t *t, const u16 *c, long n, long p) { return cfbt_put_chars(t, c, n, 1, (u32)p); }
static u8 cfbt_put_string(cfbt_t *t, id s, cfbt_range_t r, u32 w, u32 p) {
    long kn; u8 *k = cfbt_utf8_of_string(s, r, &kn);
    u8 ok = cfbt_put(t, k, kn, w, p);
    free(k);
    return ok;
}
u8 CFBurstTrieAddWithWeight(cfbt_t *t, id s, cfbt_range_t r, u32 w, u32 p) { return cfbt_put_string(t, s, r, w, p); }
u8 CFBurstTrieAdd(cfbt_t *t, id s, cfbt_range_t r, u32 p) { return cfbt_put_string(t, s, r, 1, p); }
u8 CFBurstTrieInsertWithWeight(cfbt_t *t, id s, cfbt_range_t r, long w, long p) { return cfbt_put_string(t, s, r, (u32)w, (u32)p); }
u8 CFBurstTrieInsert(cfbt_t *t, id s, cfbt_range_t r, long p) { return cfbt_put_string(t, s, r, 1, (u32)p); }

/* ---- busca */
static u8 cfbt_get(cfbt_t *t, const u8 *k, long n, u32 *p) {
    if (!t || !k || n <= 0) return 0;
    long i = cfbt_find(t, k, (u32)n);
    if (i < 0) return 0;
    if (p) *p = t->e[i].payload;
    return 1;
}
u8 CFBurstTrieContainsUTF8String(cfbt_t *t, const u8 *k, long n, u32 *p) { return cfbt_get(t, k, n, p); }
u8 CFBurstTrieFindUTF8String(cfbt_t *t, const u8 *k, long n, long *p) {
    u32 v; if (!cfbt_get(t, k, n, &v)) return 0; if (p) *p = v; return 1;
}
u8 CFBurstTrieContainsCharacters(cfbt_t *t, const u16 *c, long n, u32 *p) {
    long kn; u8 *k = cfbt_utf8_of_unichars(c, n, &kn);
    u8 ok = cfbt_get(t, k, kn, p);
    free(k);
    return ok;
}
u8 CFBurstTrieFindCharacters(cfbt_t *t, const u16 *c, long n, long *p) {
    u32 v; if (!CFBurstTrieContainsCharacters(t, c, n, &v)) return 0; if (p) *p = v; return 1;
}
u8 CFBurstTrieContains(cfbt_t *t, id s, cfbt_range_t r, u32 *p) {
    long kn; u8 *k = cfbt_utf8_of_string(s, r, &kn);
    u8 ok = cfbt_get(t, k, kn, p);
    free(k);
    return ok;
}
u8 CFBurstTrieFind(cfbt_t *t, id s, cfbt_range_t r, long *p) {
    u32 v; if (!CFBurstTrieContains(t, s, r, &v)) return 0; if (p) *p = v; return 1;
}

/* ---- percurso por prefixo */
static int cfbt_has_prefix(const cfbt_ent *e, const u8 *p, long n) { return (long)e->n >= n && !memcmp(e->k, p, (size_t)n); }
static void cfbt_walk(cfbt_t *t, const u8 *pre, long pn, void *ctx, cfbt_walk2_t cb) {
    if (!t || !cb) return;
    u8 stop = 0;
    for (long i = pn > 0 ? cfbt_lower(t, pre, (u32)pn) : 0; i < t->n && !stop; i++) {
        if (pn > 0 && !cfbt_has_prefix(&t->e[i], pre, pn)) break;
        cb(ctx, t->e[i].k, t->e[i].n, t->e[i].payload, &stop);
    }
}
void CFBurstTrieTraverse(cfbt_t *t, void *ctx, cfbt_walk1_t cb) {
    if (!t || !cb) return;
    for (long i = 0; i < t->n; i++) cb(ctx, t->e[i].k, t->e[i].n, t->e[i].payload);
}
void CFBurstTriePrint(cfbt_t *t) {
    if (!t) return;
    for (long i = 0; i < t->n; i++) {
        char b[48];
        write(1, t->e[i].k, t->e[i].n);
        snprintf(b, sizeof b, "\t%u\t(peso %u)\n", t->e[i].payload, t->e[i].weight);
        write(1, b, strlen(b));
    }
}

/* ---- cursor: o prefixo já percorrido */
static int cfbt_prefix_exists(cfbt_t *t, const u8 *p, long n) {
    if (n <= 0) return t->n > 0;
    long i = cfbt_lower(t, p, (u32)n);
    return i < t->n && cfbt_has_prefix(&t->e[i], p, n);
}
static int cfbt_cursor_set(cfbt_cursor_t *c, const u8 *b, long n) {
    if (n > c->cap) {
        u8 *np = realloc(c->p, (size_t)n);
        if (!np) return 0;
        c->p = np; c->cap = n;
    }
    if (n > 0) memcpy(c->p, b, (size_t)n);
    c->n = n;
    return 1;
}
cfbt_cursor_t *CFBurstTrieCreateCursorForBytes(cfbt_t *t, const u8 *b, long n) {
    if (!t || n < 0 || (n && !b) || !cfbt_prefix_exists(t, b, n)) return 0;
    cfbt_cursor_t *c = calloc(1, sizeof *c);
    if (!c) return 0;
    c->t = CFBurstTrieRetain(t);
    if (!cfbt_cursor_set(c, b, n)) { CFBurstTrieRelease(t); free(c); return 0; }
    return c;
}
cfbt_cursor_t *CFBurstTrieCursorCreateByCopy(cfbt_cursor_t *src) { return src ? CFBurstTrieCreateCursorForBytes(src->t, src->p, src->n) : 0; }
u8 CFBurstTrieSetCursorForBytes(cfbt_t *t, cfbt_cursor_t *c, const u8 *b, long n) {
    if (!t || !c || n < 0 || !cfbt_prefix_exists(t, b, n)) return 0;
    if (c->t != t) { CFBurstTrieRetain(t); CFBurstTrieRelease(c->t); c->t = t; }
    return (u8)cfbt_cursor_set(c, b, n);
}
u8 CFBurstTrieCursorIsEqual(cfbt_cursor_t *a, cfbt_cursor_t *b) {
    if (a == b) return 1;
    return a && b && a->t == b->t && a->n == b->n && (!a->n || !memcmp(a->p, b->p, (size_t)a->n));
}
/* avança: só muda o cursor se existir alguma chave com o prefixo novo */
u8 CFBurstTrieCursorAdvanceForBytes(cfbt_cursor_t *c, const u8 *b, long n) {
    if (!c || n < 0 || (n && !b)) return 0;
    u8 *np = malloc((size_t)(c->n + n) + 1);
    if (!np) return 0;
    if (c->n) memcpy(np, c->p, (size_t)c->n);
    if (n) memcpy(np + c->n, b, (size_t)n);
    u8 ok = 0;
    if (cfbt_prefix_exists(c->t, np, c->n + n)) ok = (u8)cfbt_cursor_set(c, np, c->n + n);
    free(np);
    return ok;
}
u8 CFBurstTrieCursorGetPayload(cfbt_cursor_t *c, u32 *p) { return c ? cfbt_get(c->t, c->p, c->n, p) : 0; }
void CFBurstTrieTraverseFromCursor(cfbt_cursor_t *c, void *ctx, cfbt_walk2_t cb) { if (c) cfbt_walk(c->t, c->p, c->n, ctx, cb); }
void CFBurstTrieCursorRelease(cfbt_cursor_t *c) {
    if (!c) return;
    CFBurstTrieRelease(c->t);
    free(c->p);
    free(c);
}
/* percorre as chaves com o prefixo dado; *cursor (opcional) recebe um cursor novo nesse prefixo */
void CFBurstTrieTraverseWithCursor(cfbt_t *t, const u8 *pre, long pn, void **cursor, void *ctx, cfbt_walk2_t cb) {
    if (cursor) *cursor = CFBurstTrieCreateCursorForBytes(t, pre, pn);
    cfbt_walk(t, pre, pn, ctx, cb);
}

/* ---- gravação e leitura (formato do mOS) */
static const char cfbt_magic[8] = { 'm', 'O', 'S', 'B', 'T', 'R', 'I', '1' };
static int cfbt_write_all(int fd, const void *b, size_t n) {
    const u8 *p = b;
    while (n) { ssize_t w = write(fd, p, n); if (w <= 0) return 0; p += w; n -= (size_t)w; }
    return 1;
}
u8 CFBurstTrieSerializeWithFileDescriptor(cfbt_t *t, int fd, unsigned long opts) {
    (void)opts;
    if (!t || fd < 0) return 0;
    u32 n = (u32)t->n;
    if (!cfbt_write_all(fd, cfbt_magic, 8) || !cfbt_write_all(fd, &n, 4)) return 0;
    for (long i = 0; i < t->n; i++) {
        u32 h[3] = { t->e[i].n, t->e[i].payload, t->e[i].weight };
        if (!cfbt_write_all(fd, h, sizeof h) || !cfbt_write_all(fd, t->e[i].k, t->e[i].n)) return 0;
    }
    return 1;
}
u8 CFBurstTrieSerialize(cfbt_t *t, id path, unsigned long opts) {
    if (!t || !path) return 0;
    int fd = open(cx_cstr(path), 0x0001 | 0x0200 | 0x0400, 0644);   /* O_WRONLY | O_CREAT | O_TRUNC */
    if (fd < 0) return 0;
    u8 ok = CFBurstTrieSerializeWithFileDescriptor(t, fd, opts);
    close(fd);
    return ok;
}
static cfbt_t *cfbt_parse(const u8 *b, size_t len) {
    if (!b || len < 12 || memcmp(b, cfbt_magic, 8)) return 0;
    u32 n;
    memcpy(&n, b + 8, 4);
    size_t off = 12;
    cfbt_t *t = CFBurstTrieCreate();
    if (!t) return 0;
    for (u32 i = 0; i < n; i++) {
        u32 h[3];
        if (len != (size_t)-1 && off + sizeof h > len) break;
        memcpy(h, b + off, sizeof h);
        off += sizeof h;
        if (len != (size_t)-1 && off + h[0] > len) break;
        cfbt_put(t, b + off, h[0], h[2], h[1]);
        off += h[0];
    }
    return t;
}
/* a memória mapeada não traz o tamanho: confia no cabeçalho, como o CF */
cfbt_t *CFBurstTrieCreateFromMapBytes(char *base) { return cfbt_parse((const u8 *)base, (size_t)-1); }
cfbt_t *CFBurstTrieCreateFromFile(id path) {
    if (!path) return 0;
    int fd = open(cx_cstr(path), 0);
    if (fd < 0) return 0;
    size_t cap = 4096, n = 0;
    u8 *b = malloc(cap);
    for (;;) {
        if (!b) { close(fd); return 0; }
        if (n == cap) { u8 *nb = realloc(b, cap * 2); if (!nb) { free(b); close(fd); return 0; } b = nb; cap *= 2; }
        ssize_t r = read(fd, b + n, cap - n);
        if (r <= 0) break;
        n += (size_t)r;
    }
    close(fd);
    cfbt_t *t = cfbt_parse(b, n);
    free(b);
    return t;
}
