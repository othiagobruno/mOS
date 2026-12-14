/* mOS — leitura e escrita de Bom ("BOMStore", bom(5)) para o lsbom e o mkbom do mOS (userland/cli-macos/lsbom.c,
 * mkbom.c) e o teste de host (tools/bom_test.sh, com o lsbom/mkbom do macOS como oráculo).
 *
 * Layout (big-endian): cabeçalho de 512 bytes ("BOMStore", versão 1, nº de blocos, índice, variáveis); índice de
 * blocos {endereço, tamanho} com a lista livre; variáveis BomInfo, Paths, HLIndex, VIndex e Size64. "Paths" é uma
 * árvore B ("tree": versão, raiz, blockSize 4096, nº de caminhos): folhas {isLeaf=1, n, próxima, anterior} com pares
 * {bloco do BOMPathInfo1, bloco da chave (u32 pai, nome)}, ordenadas por (pai, nome); nós internos com n chaves e
 * n+1 filhos. BOMPathInfo1 = {id, bloco do BOMPathInfo2}. BOMPathInfo2 = tipo (1 arquivo, 2 pasta, 3 link,
 * 4 dispositivo), 1, arquitetura (u16: nº de fatias << 12 | 0xf), modo, uid, gid, mtime, tamanho, 1, CRC (o do
 * cksum(1)) ou número do dispositivo; depois, num Mach-O, 1 + nº de fatias + {cpu, subtipo, tamanho, CRC} por fatia;
 * então o tamanho do alvo do link e o alvo. Um Bom só de caminhos (mkbom -s) tem o BOMPathInfo2 de 4 bytes.
 * Não escreve: a lista de fatias de Mach-O universal (o lsbom --arch não acha a fatia num Bom do mOS), os
 * links físicos (HLIndex vazio) e tamanhos acima de 4 GiB (Size64 vazio). */
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

typedef struct { uint32_t cpu, sub, size, crc; } bom_arch;
typedef struct {
    char *path;                 /* "." ou "./a/b" */
    int type;                   /* 1 arquivo, 2 pasta, 3 link, 4 dispositivo; 0 = só caminho */
    uint32_t mode, uid, gid, mtime, size, crc;   /* crc = número do dispositivo no tipo 4 */
    char *link;
    int narch;
    bom_arch *arch;
    int simple;                 /* veio de um Bom só de caminhos */
} bom_ent;
typedef struct { bom_ent *e; int n, cap; } bom_list;

static uint32_t bom_rb32(const uint8_t *p) { return (uint32_t)p[0] << 24 | (uint32_t)p[1] << 16 | (uint32_t)p[2] << 8 | p[3]; }
static uint16_t bom_rb16(const uint8_t *p) { return (uint16_t)(p[0] << 8 | p[1]); }
static void bom_wb32(uint8_t *p, uint32_t v) { p[0] = v >> 24; p[1] = v >> 16; p[2] = v >> 8; p[3] = v; }
static void bom_wb16(uint8_t *p, uint16_t v) { p[0] = v >> 8; p[1] = (uint8_t)v; }

/* CRC do cksum(1) do POSIX: polinômio 0x04C11DB7, com o tamanho no fim, complementado */
static uint32_t bom_crc_tab[256];
static void bom_crc_init(void) {
    if (bom_crc_tab[1]) return;
    for (uint32_t i = 0; i < 256; i++) {
        uint32_t c = i << 24;
        for (int k = 0; k < 8; k++) c = c & 0x80000000u ? c << 1 ^ 0x04C11DB7u : c << 1;
        bom_crc_tab[i] = c;
    }
}
typedef struct { uint32_t c; uint64_t n; } bom_crc_t;
static void bom_crc_add(bom_crc_t *s, const uint8_t *d, size_t n) {
    bom_crc_init();
    for (size_t i = 0; i < n; i++) s->c = s->c << 8 ^ bom_crc_tab[(s->c >> 24 ^ d[i]) & 0xff];
    s->n += n;
}
static uint32_t bom_crc_end(bom_crc_t *s) {
    uint64_t l = s->n;
    while (l) { uint8_t b = (uint8_t)l; bom_crc_add(s, &b, 1); s->n--; l >>= 8; }
    return ~s->c;
}
static uint32_t bom_cksum(const uint8_t *d, size_t n) { bom_crc_t s = {0, 0}; bom_crc_add(&s, d, n); return bom_crc_end(&s); }

static void bom_list_add(bom_list *l, bom_ent e) {
    if (l->n == l->cap) { l->cap = l->cap ? l->cap * 2 : 64; l->e = realloc(l->e, sizeof *l->e * (size_t)l->cap); }
    l->e[l->n++] = e;
}
static void bom_list_free(bom_list *l) {
    for (int i = 0; i < l->n; i++) { free(l->e[i].path); free(l->e[i].link); free(l->e[i].arch); }
    free(l->e);
    memset(l, 0, sizeof *l);
}

/* ======================================================================== leitura */
typedef struct { const uint8_t *d; uint64_t n; uint32_t io, nidx; } bom_store;
static int bom_blk(const bom_store *s, uint32_t i, const uint8_t **p, uint32_t *len) {
    if (i == 0 || i >= s->nidx) return -1;
    uint32_t a = bom_rb32(s->d + s->io + 4 + 8 * i), l = bom_rb32(s->d + s->io + 8 + 8 * i);
    if ((uint64_t)a + l > s->n) return -1;
    *p = s->d + a; *len = l;
    return 0;
}
static uint32_t bom_var(const bom_store *s, const char *name) {
    uint32_t vo = bom_rb32(s->d + 24), vl = bom_rb32(s->d + 28);
    if ((uint64_t)vo + vl > s->n || vl < 4) return 0;
    uint32_t cnt = bom_rb32(s->d + vo);
    const uint8_t *p = s->d + vo + 4, *e = s->d + vo + vl;
    for (uint32_t i = 0; i < cnt && p + 5 <= e; i++) {
        uint32_t idx = bom_rb32(p);
        uint8_t ln = p[4];
        if (p + 5 + ln > e) break;
        if (ln == strlen(name) && !memcmp(p + 5, name, ln)) return idx;
        p += 5 + ln;
    }
    return 0;
}

typedef struct { uint32_t id, parent; char *name; const uint8_t *info; uint32_t infolen; } bom_node;
static int bom_nodecmp(const void *a, const void *b) {
    const bom_node *x = *(const bom_node *const *)a, *y = *(const bom_node *const *)b;
    if (x->parent != y->parent) return x->parent < y->parent ? -1 : 1;
    return strcmp(x->name, y->name);
}

static void bom_info_parse(const uint8_t *p, uint32_t n, bom_ent *e) {
    if (n < 27) { e->type = n ? p[0] : 0; e->simple = 1; return; }   /* Bom só de caminhos: tipo e nada mais */
    e->type = p[0];
    uint16_t arch = bom_rb16(p + 2);
    e->mode = bom_rb16(p + 4); e->uid = bom_rb32(p + 6); e->gid = bom_rb32(p + 10);
    e->mtime = bom_rb32(p + 14); e->size = bom_rb32(p + 18); e->crc = bom_rb32(p + 23);
    uint32_t o = 27;
    int na = arch >> 12;
    if (e->type == 1 && na && o + 5 <= n) {
        uint32_t cnt = bom_rb32(p + o + 1);
        o += 5;
        if (cnt < 64 && o + 16 * cnt <= n) {
            e->arch = calloc(cnt ? cnt : 1, sizeof *e->arch);
            for (uint32_t k = 0; k < cnt; k++, o += 16)
                e->arch[k] = (bom_arch){bom_rb32(p + o), bom_rb32(p + o + 4), bom_rb32(p + o + 8), bom_rb32(p + o + 12)};
            e->narch = (int)cnt;
        }
    }
    if (e->type == 3 && o + 4 <= n) {
        uint32_t ll = bom_rb32(p + o);
        if (ll && o + 4 + ll <= n) e->link = strndup((const char *)p + o + 4, ll);
    }
}

static void bom_dfs(bom_node **v, int nv, uint32_t parent, const char *prefix, bom_list *out, int depth) {
    if (depth > 256) return;
    /* v está em (pai, nome): acha a faixa do pai por busca binária */
    int lo = 0, hi = nv;
    while (lo < hi) { int m = (lo + hi) / 2; if (v[m]->parent < parent) lo = m + 1; else hi = m; }
    /* no topo, o macOS só desce pelo "." quando ele existe (entradas soltas com pai 0 não aparecem) */
    int only_dot = 0;
    if (!parent) for (int i = lo; i < nv && v[i]->parent == 0; i++) if (!strcmp(v[i]->name, ".")) only_dot = 1;
    for (int i = lo; i < nv && v[i]->parent == parent; i++) {
        bom_node *nd = v[i];
        if (only_dot && strcmp(nd->name, ".")) continue;
        size_t pl = strlen(prefix) + strlen(nd->name) + 2;
        char *path = malloc(pl);
        if (prefix[0]) snprintf(path, pl, "%s/%s", prefix, nd->name); else snprintf(path, pl, "%s", nd->name);
        bom_ent e = {0};
        e.path = path;
        bom_info_parse(nd->info, nd->infolen, &e);
        bom_list_add(out, e);
        if (nd->id && nd->id != parent) bom_dfs(v, nv, nd->id, path, out, depth + 1);
    }
}

/* devolve 0 e a lista na ordem do lsbom (em profundidade, filhos por nome); -1 se não é Bom */
static int bom_read(const uint8_t *d, uint64_t n, bom_list *out) {
    memset(out, 0, sizeof *out);
    if (n < 32 || memcmp(d, "BOMStore", 8)) return -1;
    bom_store s = {d, n, bom_rb32(d + 16), 0};
    if ((uint64_t)s.io + 4 > n) return -1;
    s.nidx = bom_rb32(d + s.io);
    if ((uint64_t)s.io + 4 + 8ull * s.nidx > n) return -1;
    uint32_t tv = bom_var(&s, "Paths");
    const uint8_t *t, *pg; uint32_t tl, pl;
    if (!tv || bom_blk(&s, tv, &t, &tl) || tl < 21 || memcmp(t, "tree", 4)) return -1;
    uint32_t child = bom_rb32(t + 8);
    int guard = 0;
    while (!bom_blk(&s, child, &pg, &pl) && pl >= 12 && !bom_rb16(pg) && guard++ < 64) child = pl >= 16 ? bom_rb32(pg + 12) : 0;
    bom_node *nodes = NULL; int nn = 0, cap = 0;
    guard = 0;
    while (child && !bom_blk(&s, child, &pg, &pl) && pl >= 12 && guard++ < 1000000) {
        uint16_t cnt = bom_rb16(pg + 2);
        for (uint32_t i = 0; i < cnt && 12 + 8 * i + 8 <= pl; i++) {
            uint32_t vi = bom_rb32(pg + 12 + 8 * i), ki = bom_rb32(pg + 16 + 8 * i);
            const uint8_t *vp, *kp, *ip; uint32_t vl, kl, il;
            if (bom_blk(&s, vi, &vp, &vl) || bom_blk(&s, ki, &kp, &kl) || vl < 8 || kl < 5) continue;
            if (bom_blk(&s, bom_rb32(vp + 4), &ip, &il)) { ip = NULL; il = 0; }
            if (nn == cap) { cap = cap ? cap * 2 : 256; nodes = realloc(nodes, sizeof *nodes * (size_t)cap); }
            nodes[nn++] = (bom_node){bom_rb32(vp), bom_rb32(kp), strndup((const char *)kp + 4, kl - 4), ip, il};
        }
        child = bom_rb32(pg + 4);
    }
    bom_node **v = malloc(sizeof *v * (size_t)(nn ? nn : 1));
    for (int i = 0; i < nn; i++) v[i] = &nodes[i];
    qsort(v, (size_t)nn, sizeof *v, bom_nodecmp);
    bom_dfs(v, nn, 0, "", out, 0);
    for (int i = 0; i < nn; i++) free(nodes[i].name);
    free(nodes); free(v);
    return 0;
}

/* ======================================================================== escrita */
typedef struct { uint8_t *p; uint32_t n; } bom_bk;
typedef struct { bom_bk *b; uint32_t n, cap; } bom_blocks;
static uint32_t bom_new(bom_blocks *bs, const void *d, uint32_t n) {
    if (bs->n == bs->cap) { bs->cap = bs->cap ? bs->cap * 2 : 256; bs->b = realloc(bs->b, sizeof *bs->b * bs->cap); }
    if (!bs->n) { bs->b[0] = (bom_bk){NULL, 0}; bs->n = 1; return bom_new(bs, d, n); }
    uint8_t *c = calloc(1, n ? n : 1);
    if (d) memcpy(c, d, n);
    bs->b[bs->n] = (bom_bk){c, n};
    return bs->n++;
}
static uint32_t bom_tree(bom_blocks *bs, uint32_t root, uint32_t bsize, uint32_t count) {
    uint8_t t[21] = {'t', 'r', 'e', 'e'};
    bom_wb32(t + 4, 1); bom_wb32(t + 8, root); bom_wb32(t + 12, bsize); bom_wb32(t + 16, count);
    return bom_new(bs, t, 21);
}

typedef struct { uint32_t parent; const char *name; uint32_t v, k; } bom_key;
static int bom_keycmp(const void *a, const void *b) {
    const bom_key *x = a, *y = b;
    if (x->parent != y->parent) return x->parent < y->parent ? -1 : 1;
    return strcmp(x->name, y->name);
}
#define BOM_LEAF_MAX 400   /* o macOS enche folhas de 4 KiB até ~460 pares; 400 cabe com folga */

/* entradas com caminhos "." e "./a/b" (pais antes dos filhos); simple = Bom só de caminhos (mkbom -s) */
static int bom_write(const bom_list *l, int simple, uint8_t **outp, uint64_t *outn) {
    bom_blocks bs = {0};
    uint8_t info[28] = {0};
    uint32_t b_info = bom_new(&bs, info, 28);
    uint32_t b_paths = bom_tree(&bs, 0, 4096, (uint32_t)l->n);
    /* ids: na ordem da lista; o pai é achado pelo caminho */
    bom_key *keys = calloc((size_t)(l->n ? l->n : 1), sizeof *keys);
    uint32_t *ids = calloc((size_t)(l->n ? l->n : 1), sizeof *ids);
    uint64_t total = 0;
    for (int i = 0; i < l->n; i++) {
        const bom_ent *e = &l->e[i];
        ids[i] = (uint32_t)i + 1;
        const char *slash = strrchr(e->path, '/');
        uint32_t parent = 0;
        const char *name = e->path;
        if (slash) {
            name = slash + 1;
            size_t pl = (size_t)(slash - e->path);
            for (int k = i - 1; k >= 0; k--)
                if (strlen(l->e[k].path) == pl && !memcmp(l->e[k].path, e->path, pl)) { parent = ids[k]; break; }
            if (!parent) { free(keys); free(ids); return -1; }   /* pai ausente da lista */
        }
        /* BOMPathInfo2 */
        uint8_t buf[64 + 4096];
        uint32_t bn;
        int t = e->type ? e->type : 1;
        buf[0] = (uint8_t)t; buf[1] = 1;
        if (simple) { bom_wb16(buf + 2, 0); bn = 4; }
        else {
            bom_wb16(buf + 2, 0x000f); bom_wb16(buf + 4, (uint16_t)e->mode);
            bom_wb32(buf + 6, e->uid); bom_wb32(buf + 10, e->gid); bom_wb32(buf + 14, e->mtime);
            bom_wb32(buf + 18, e->size); buf[22] = 1; bom_wb32(buf + 23, e->crc);
            bn = 27;
            if (t == 3) {
                uint32_t ll = e->link ? (uint32_t)strlen(e->link) + 1 : 0;
                if (ll > 4000) ll = 4000;
                bom_wb32(buf + bn, ll); bn += 4;
                if (ll) { memcpy(buf + bn, e->link, ll - 1); buf[bn + ll - 1] = 0; bn += ll; }
                memset(buf + bn, 0, 8); bn += 8;
            } else if (t == 2) { memset(buf + bn, 0, 4); bn += 4; }
            else { memset(buf + bn, 0, 8); bn += 8; }
            if (t == 1) total += e->size;
        }
        uint32_t b2 = bom_new(&bs, buf, bn);
        size_t nl = strlen(name);
        uint8_t *kb = malloc(nl + 5);
        bom_wb32(kb, parent); memcpy(kb + 4, name, nl + 1);
        uint32_t bk = bom_new(&bs, kb, (uint32_t)nl + 5);
        free(kb);
        uint8_t p1[8];
        bom_wb32(p1, ids[i]); bom_wb32(p1 + 4, b2);
        uint32_t b1 = bom_new(&bs, p1, 8);
        keys[i] = (bom_key){parent, name, b1, bk};
    }
    qsort(keys, (size_t)l->n, sizeof *keys, bom_keycmp);
    /* folhas */
    int nleaf = l->n ? (l->n + BOM_LEAF_MAX - 1) / BOM_LEAF_MAX : 1;
    uint32_t *lv = calloc((size_t)nleaf, sizeof *lv), *lk = calloc((size_t)nleaf, sizeof *lk);
    for (int i = 0; i < nleaf; i++) lv[i] = bom_new(&bs, NULL, 4096);
    for (int i = 0; i < nleaf; i++) {
        uint8_t *p = bs.b[lv[i]].p;
        int a = i * BOM_LEAF_MAX, z = a + BOM_LEAF_MAX < l->n ? a + BOM_LEAF_MAX : l->n;
        bom_wb16(p, 1); bom_wb16(p + 2, (uint16_t)(z - a));
        bom_wb32(p + 4, i + 1 < nleaf ? lv[i + 1] : 0); bom_wb32(p + 8, i ? lv[i - 1] : 0);
        for (int k = a; k < z; k++) { bom_wb32(p + 12 + 8 * (k - a), keys[k].v); bom_wb32(p + 16 + 8 * (k - a), keys[k].k); }
        lk[i] = z > a ? keys[z - 1].k : 0;
    }
    /* nós internos até sobrar um */
    uint32_t *cv = lv, *ck = lk;
    int nc = nleaf;
    while (nc > 1) {
        int per = BOM_LEAF_MAX;
        int nn = (nc + per - 1) / per;
        uint32_t *nv = calloc((size_t)nn, sizeof *nv), *nk = calloc((size_t)nn, sizeof *nk);
        for (int i = 0; i < nn; i++) {
            nv[i] = bom_new(&bs, NULL, 4096);
            uint8_t *p = bs.b[nv[i]].p;
            int a = i * per, z = a + per < nc ? a + per : nc;
            bom_wb16(p, 0); bom_wb16(p + 2, (uint16_t)(z - a - 1));
            for (int k = a; k < z; k++) { bom_wb32(p + 12 + 8 * (k - a), cv[k]); bom_wb32(p + 16 + 8 * (k - a), k + 1 < z ? ck[k] : 0); }
            nk[i] = ck[z - 1];
        }
        free(cv); free(ck);
        cv = nv; ck = nk; nc = nn;
    }
    bom_wb32(bs.b[b_paths].p + 8, cv[0]);
    free(cv); free(ck); free(keys); free(ids);
    /* BomInfo */
    uint8_t *bi = bs.b[b_info].p;
    bom_wb32(bi, 1); bom_wb32(bi + 4, (uint32_t)l->n + 1); bom_wb32(bi + 8, 1); bom_wb32(bi + 20, (uint32_t)total);
    /* árvores vazias: HLIndex, VIndex (blockSize 128), Size64 */
    uint32_t hl_leaf = bom_new(&bs, NULL, 4096);
    bom_wb16(bs.b[hl_leaf].p, 1);
    uint32_t b_hl = bom_tree(&bs, hl_leaf, 4096, 0);
    uint32_t v_leaf = bom_new(&bs, NULL, 128);
    bom_wb16(bs.b[v_leaf].p, 1);
    uint32_t v_tree = bom_tree(&bs, v_leaf, 128, 0);
    uint8_t vi[13] = {0};
    bom_wb32(vi, 1); bom_wb32(vi + 4, v_tree);
    uint32_t b_vi = bom_new(&bs, vi, 13);
    uint32_t s_leaf = bom_new(&bs, NULL, 4096);
    bom_wb16(bs.b[s_leaf].p, 1);
    uint32_t b_s64 = bom_tree(&bs, s_leaf, 4096, 0);
    /* arquivo: cabeçalho, blocos, variáveis, índice */
    static const char *vn[5] = {"BomInfo", "Paths", "HLIndex", "VIndex", "Size64"};
    uint32_t vb[5] = {b_info, b_paths, b_hl, b_vi, b_s64};
    uint64_t sz = 512;
    for (uint32_t i = 1; i < bs.n; i++) sz += bs.b[i].n;
    uint32_t vo = (uint32_t)sz, vl = 4;
    for (int i = 0; i < 5; i++) vl += 5 + (uint32_t)strlen(vn[i]);
    uint32_t io = vo + vl, il = 4 + 8 * bs.n + 4 + 8 * 2;
    sz = (uint64_t)io + il;
    uint8_t *w = calloc(1, sz);
    memcpy(w, "BOMStore", 8);
    bom_wb32(w + 8, 1); bom_wb32(w + 12, bs.n - 1); bom_wb32(w + 16, io); bom_wb32(w + 20, il);
    bom_wb32(w + 24, vo); bom_wb32(w + 28, vl);
    uint32_t at = 512;
    bom_wb32(w + io, bs.n);
    for (uint32_t i = 1; i < bs.n; i++) {
        memcpy(w + at, bs.b[i].p, bs.b[i].n);
        bom_wb32(w + io + 4 + 8 * i, at); bom_wb32(w + io + 8 + 8 * i, bs.b[i].n);
        at += bs.b[i].n;
        free(bs.b[i].p);
    }
    bom_wb32(w + io + 4 + 8 * bs.n, 0);   /* lista livre vazia (com espaço para duas, como o macOS reserva) */
    uint8_t *v = w + vo;
    bom_wb32(v, 5); v += 4;
    for (int i = 0; i < 5; i++) {
        bom_wb32(v, vb[i]); v[4] = (uint8_t)strlen(vn[i]); memcpy(v + 5, vn[i], strlen(vn[i])); v += 5 + strlen(vn[i]);
    }
    free(bs.b);
    *outp = w; *outn = sz;
    return 0;
}
