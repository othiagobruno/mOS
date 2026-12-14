/*
 * mOS libSystem — Ruby.framework (onda 13): st_table, a tabela de dispersão do Ruby (st.h). Como no Ruby 2.4+,
 * guarda a ordem de inserção: um vetor de entradas (hash, chave, valor) e, a partir de 8 entradas, um vetor de
 * baldes com sondagem aberta que aponta para o vetor. Remoção marca a entrada (hash == -1) e a reconstrução
 * compacta. Tipos numtable, strtable e strcasetable; foreach/update/keys/values e os hashes st_hash_*.
 */
#include "ruby_onda13.h"

#define ST_DEL ((st_index_t)-1)
#define BIN_EMPTY 0
#define BIN_DELETED 1
#define MIN_POWER 3

static st_index_t st_fixhash(st_index_t h) { return h == ST_DEL ? h - 1 : h; }
static st_index_t do_hash(st_table *t, st_data_t k) { return st_fixhash(t->type->hash(k)); }
static int keq(st_table *t, st_ent *e, st_index_t h, st_data_t k) {
    return e->hash == h && (e->key == k || t->type->compare(k, e->key) == 0);
}

/* ------------------------------------------------------------------ hashes */
st_index_t st_hash_start(st_index_t h) { return h ^ 0x9e3779b97f4a7c15ULL; }
st_index_t st_hash_uint(st_index_t h, st_index_t i) {
    h ^= i + 0x9e3779b97f4a7c15ULL + (h << 6) + (h >> 2);
    h *= 0xff51afd7ed558ccdULL;
    return h ^ (h >> 33);
}
st_index_t st_hash_uint32(st_index_t h, uint32_t i) { return st_hash_uint(h, i); }
st_index_t st_hash_end(st_index_t h) {
    h ^= h >> 33; h *= 0xc4ceb9fe1a85ec53ULL; h ^= h >> 33;
    return h;
}
st_index_t st_hash(const void *ptr, size_t len, st_index_t h) {
    const unsigned char *p = ptr;
    uint64_t x = 0xcbf29ce484222325ULL ^ h;
    for (size_t i = 0; i < len; i++) { x ^= p[i]; x *= 0x100000001b3ULL; }
    return st_hash_end(x ^ len);
}
int st_numcmp(st_data_t a, st_data_t b) { return a != b; }
st_index_t st_numhash(st_data_t n) {
    uint64_t x = (uint64_t)n;
    x ^= x >> 3; x *= 0x9e3779b97f4a7c15ULL;
    return x ^ (x >> 29);
}
static int str_cmp(st_data_t a, st_data_t b) { return strcmp((const char *)a, (const char *)b); }
static st_index_t str_hash(st_data_t a) { return st_hash((const char *)a, strlen((const char *)a), 0); }
static int lc(int c) { return (c >= 'A' && c <= 'Z') ? c + 32 : c; }
int st_locale_insensitive_strcasecmp(const char *a, const char *b) {
    for (;; a++, b++) {
        int x = lc((unsigned char)*a), y = lc((unsigned char)*b);
        if (x != y) return x < y ? -1 : 1;
        if (!x) return 0;
    }
}
int st_locale_insensitive_strncasecmp(const char *a, const char *b, size_t n) {
    for (; n; n--, a++, b++) {
        int x = lc((unsigned char)*a), y = lc((unsigned char)*b);
        if (x != y) return x < y ? -1 : 1;
        if (!x) return 0;
    }
    return 0;
}
static int strc_cmp(st_data_t a, st_data_t b) { return st_locale_insensitive_strcasecmp((const char *)a, (const char *)b); }
static st_index_t strc_hash(st_data_t a) {
    const char *s = (const char *)a;
    uint64_t x = 0xcbf29ce484222325ULL;
    for (; *s; s++) { x ^= (uint64_t)lc((unsigned char)*s); x *= 0x100000001b3ULL; }
    return st_hash_end(x);
}
static const struct st_hash_type type_num = {st_numcmp, st_numhash};
static const struct st_hash_type type_str = {str_cmp, str_hash};
static const struct st_hash_type type_strc = {strc_cmp, strc_hash};

/* ------------------------------------------------------------------ criação */
static unsigned char power_for(st_index_t n) {
    unsigned char p = MIN_POWER;
    while (((st_index_t)1 << p) < n) p++;
    return p;
}
st_table *st_init_table_with_size(const struct st_hash_type *type, st_index_t size) {
    st_table *t = calloc(1, sizeof *t);
    t->type = type;
    t->entry_power = power_for(size);
    t->entries = calloc((size_t)1 << t->entry_power, sizeof(st_ent));
    return t;
}
st_table *st_init_table(const struct st_hash_type *type) { return st_init_table_with_size(type, 0); }
st_table *st_init_numtable(void) { return st_init_table(&type_num); }
st_table *st_init_numtable_with_size(st_index_t n) { return st_init_table_with_size(&type_num, n); }
st_table *st_init_strtable(void) { return st_init_table(&type_str); }
st_table *st_init_strtable_with_size(st_index_t n) { return st_init_table_with_size(&type_str, n); }
st_table *st_init_strcasetable(void) { return st_init_table(&type_strc); }
st_table *st_init_strcasetable_with_size(st_index_t n) { return st_init_table_with_size(&type_strc, n); }

void st_free_table(st_table *t) {
    if (!t) return;
    free(t->bins);
    free(t->entries);
    free(t);
}
void st_clear(st_table *t) {
    t->num_entries = 0;
    t->entries_start = t->entries_bound = 0;
    if (t->bins) memset(t->bins, 0, sizeof(st_index_t) << t->bin_power);
    t->rebuilds_num++;
}
size_t st_memsize(const st_table *t) {
    return sizeof *t + (sizeof(st_ent) << t->entry_power) + (t->bins ? sizeof(st_index_t) << t->bin_power : 0);
}
st_table *st_copy(st_table *o) {
    st_table *t = malloc(sizeof *t);
    *t = *o;
    t->entries = malloc(sizeof(st_ent) << o->entry_power);
    memcpy(t->entries, o->entries, sizeof(st_ent) << o->entry_power);
    if (o->bins) {
        t->bins = malloc(sizeof(st_index_t) << o->bin_power);
        memcpy(t->bins, o->bins, sizeof(st_index_t) << o->bin_power);
    }
    return t;
}

/* ------------------------------------------------------------------ baldes */
static void bins_build(st_table *t) {
    free(t->bins);
    t->bins = NULL;
    if (((st_index_t)1 << t->entry_power) <= 8) return;
    t->bin_power = t->entry_power + 1;
    st_index_t mask = ((st_index_t)1 << t->bin_power) - 1;
    t->bins = calloc(mask + 1, sizeof(st_index_t));
    for (st_index_t i = t->entries_start; i < t->entries_bound; i++) {
        st_ent *e = &t->entries[i];
        if (e->hash == ST_DEL) continue;
        st_index_t ind = e->hash & mask, perturb = e->hash;
        while (t->bins[ind] != BIN_EMPTY) { perturb >>= 5; ind = (ind * 5 + perturb + 1) & mask; }
        t->bins[ind] = i + 2;
    }
}
static void rebuild(st_table *t) {
    st_index_t n = t->num_entries;
    unsigned char p = power_for(n * 2 + 1);
    if (p < t->entry_power && n * 4 > ((st_index_t)1 << t->entry_power)) p = t->entry_power;
    st_ent *ne = calloc((size_t)1 << p, sizeof(st_ent));
    st_index_t j = 0;
    for (st_index_t i = t->entries_start; i < t->entries_bound; i++)
        if (t->entries[i].hash != ST_DEL) ne[j++] = t->entries[i];
    free(t->entries);
    t->entries = ne;
    t->entry_power = p;
    t->entries_start = 0;
    t->entries_bound = j;
    t->rebuilds_num++;
    bins_build(t);
}
/* índice da entrada da chave, ou -1; *binp recebe o balde (ou -1 sem baldes) */
static long find_entry(st_table *t, st_data_t key, st_index_t h, long *binp) {
    if (binp) *binp = -1;
    if (!t->bins) {
        for (st_index_t i = t->entries_start; i < t->entries_bound; i++)
            if (keq(t, &t->entries[i], h, key)) return (long)i;
        return -1;
    }
    st_index_t mask = ((st_index_t)1 << t->bin_power) - 1, ind = h & mask, perturb = h;
    for (;;) {
        st_index_t b = t->bins[ind];
        if (b == BIN_EMPTY) return -1;
        if (b != BIN_DELETED && keq(t, &t->entries[b - 2], h, key)) {
            if (binp) *binp = (long)ind;
            return (long)(b - 2);
        }
        perturb >>= 5;
        ind = (ind * 5 + perturb + 1) & mask;
    }
}
static void add_new(st_table *t, st_data_t key, st_data_t val, st_index_t h) {
    if (t->entries_bound >= ((st_index_t)1 << t->entry_power)) rebuild(t);
    st_index_t i = t->entries_bound++;
    t->entries[i].hash = h;
    t->entries[i].key = key;
    t->entries[i].rec = val;
    t->num_entries++;
    if (!t->bins) {
        if (((st_index_t)1 << t->entry_power) > 8) bins_build(t);
        return;
    }
    st_index_t mask = ((st_index_t)1 << t->bin_power) - 1, ind = h & mask, perturb = h;
    while (t->bins[ind] != BIN_EMPTY && t->bins[ind] != BIN_DELETED) { perturb >>= 5; ind = (ind * 5 + perturb + 1) & mask; }
    t->bins[ind] = i + 2;
}

/* ------------------------------------------------------------------ operações */
int st_lookup(st_table *t, st_data_t key, st_data_t *val) {
    long i = find_entry(t, key, do_hash(t, key), NULL);
    if (i < 0) return 0;
    if (val) *val = t->entries[i].rec;
    return 1;
}
int st_get_key(st_table *t, st_data_t key, st_data_t *res) {
    long i = find_entry(t, key, do_hash(t, key), NULL);
    if (i < 0) return 0;
    if (res) *res = t->entries[i].key;
    return 1;
}
int st_insert(st_table *t, st_data_t key, st_data_t val) {
    st_index_t h = do_hash(t, key);
    long i = find_entry(t, key, h, NULL);
    if (i >= 0) { t->entries[i].rec = val; return 1; }
    add_new(t, key, val, h);
    return 0;
}
int st_insert2(st_table *t, st_data_t key, st_data_t val, st_data_t (*func)(st_data_t)) {
    st_index_t h = do_hash(t, key);
    long i = find_entry(t, key, h, NULL);
    if (i >= 0) { t->entries[i].rec = val; return 1; }
    add_new(t, func(key), val, h);
    return 0;
}
void st_add_direct(st_table *t, st_data_t key, st_data_t val) { add_new(t, key, val, do_hash(t, key)); }
static void del_at(st_table *t, long i, long bin) {
    t->entries[i].hash = ST_DEL;
    t->num_entries--;
    if (t->bins) {
        if (bin < 0) {
            st_index_t mask = ((st_index_t)1 << t->bin_power) - 1;
            for (st_index_t b = 0; b <= mask; b++) if (t->bins[b] == (st_index_t)i + 2) { bin = (long)b; break; }
        }
        if (bin >= 0) t->bins[bin] = BIN_DELETED;
    }
    while (t->entries_start < t->entries_bound && t->entries[t->entries_start].hash == ST_DEL) t->entries_start++;
    if (t->num_entries == 0) { t->entries_start = t->entries_bound = 0; if (t->bins) memset(t->bins, 0, sizeof(st_index_t) << t->bin_power); }
}
int st_delete(st_table *t, st_data_t *key, st_data_t *val) {
    long bin;
    long i = find_entry(t, *key, do_hash(t, *key), &bin);
    if (i < 0) { if (val) *val = 0; return 0; }
    *key = t->entries[i].key;
    if (val) *val = t->entries[i].rec;
    del_at(t, i, bin);
    return 1;
}
int st_delete_safe(st_table *t, st_data_t *key, st_data_t *val, st_data_t never) {
    (void)never;
    return st_delete(t, key, val);
}
void st_cleanup_safe(st_table *t, st_data_t never) {
    (void)never;
    if (t->num_entries < t->entries_bound - t->entries_start) rebuild(t);
}
int st_shift(st_table *t, st_data_t *key, st_data_t *val) {
    for (st_index_t i = t->entries_start; i < t->entries_bound; i++) {
        if (t->entries[i].hash == ST_DEL) continue;
        if (key) *key = t->entries[i].key;
        if (val) *val = t->entries[i].rec;
        del_at(t, (long)i, -1);
        return 1;
    }
    if (val) *val = 0;
    return 0;
}
int st_update(st_table *t, st_data_t key, st_update_callback_func *func, st_data_t arg) {
    st_index_t h = do_hash(t, key);
    long i = find_entry(t, key, h, NULL);
    st_data_t k = key, v = 0;
    int existing = i >= 0;
    if (existing) { k = t->entries[i].key; v = t->entries[i].rec; }
    unsigned rb = t->rebuilds_num;
    int r = func(&k, &v, arg, existing);
    if (rb != t->rebuilds_num) i = find_entry(t, key, h, NULL), existing = i >= 0;
    switch (r) {
    case ST_CONTINUE:
        if (!existing) add_new(t, k, v, h);
        else { t->entries[i].key = k; t->entries[i].rec = v; }
        break;
    case ST_DELETE:
        if (existing) del_at(t, i, -1);
        break;
    }
    return existing;
}
int rb13_st_next(st_table *t, st_index_t *ip, st_data_t *k, st_data_t *v) {
    st_index_t i = *ip;
    if (i < t->entries_start) i = t->entries_start;
    for (; i < t->entries_bound; i++) {
        if (t->entries[i].hash == ST_DEL) continue;
        if (k) *k = t->entries[i].key;
        if (v) *v = t->entries[i].rec;
        *ip = i + 1;
        return 1;
    }
    *ip = i;
    return 0;
}
static int foreach_impl(st_table *t, int (*func)(), st_data_t arg, int check) {
    for (st_index_t i = t->entries_start; i < t->entries_bound; i++) {
        st_ent *e = &t->entries[i];
        if (e->hash == ST_DEL) continue;
        st_data_t key = e->key;
        st_index_t h = e->hash;
        unsigned rb = t->rebuilds_num;
        int r = ((int (*)(st_data_t, st_data_t, st_data_t, int))func)(key, e->rec, arg, 0);
        if (rb != t->rebuilds_num) {
            /* a tabela foi reconstruída na chamada: reencontra a posição pela chave */
            long j = find_entry(t, key, h, NULL);
            if (j < 0) { if (check) return 1; continue; }
            i = (st_index_t)j;
        }
        switch (r) {
        case ST_STOP: return 0;
        case ST_DELETE:
            if (t->entries[i].hash != ST_DEL) del_at(t, (long)i, -1);
            break;
        case ST_CHECK:
            if (check && t->entries[i].hash == ST_DEL) return 1;
            break;
        default: break;
        }
    }
    return 0;
}
int st_foreach(st_table *t, int (*func)(), st_data_t arg) { return foreach_impl(t, func, arg, 0); }
int st_foreach_check(st_table *t, int (*func)(), st_data_t arg, st_data_t never) {
    (void)never;
    return foreach_impl(t, func, arg, 1);
}
void st_foreach_safe(st_table *t, int (*func)(), st_data_t arg) {
    if (foreach_impl(t, func, arg, 1)) rb_raise(rb_eRuntimeError, "hash modified during iteration");
}
st_index_t st_keys(st_table *t, st_data_t *keys, st_index_t size) {
    st_index_t n = 0;
    for (st_index_t i = t->entries_start; i < t->entries_bound && n < size; i++)
        if (t->entries[i].hash != ST_DEL) keys[n++] = t->entries[i].key;
    return n;
}
st_index_t st_keys_check(st_table *t, st_data_t *keys, st_index_t size, st_data_t never) {
    st_index_t n = 0;
    for (st_index_t i = t->entries_start; i < t->entries_bound && n < size; i++)
        if (t->entries[i].hash != ST_DEL && t->entries[i].key != never) keys[n++] = t->entries[i].key;
    return n;
}
st_index_t st_values(st_table *t, st_data_t *vals, st_index_t size) {
    st_index_t n = 0;
    for (st_index_t i = t->entries_start; i < t->entries_bound && n < size; i++)
        if (t->entries[i].hash != ST_DEL) vals[n++] = t->entries[i].rec;
    return n;
}
st_index_t st_values_check(st_table *t, st_data_t *vals, st_index_t size, st_data_t never) {
    st_index_t n = 0;
    for (st_index_t i = t->entries_start; i < t->entries_bound && n < size; i++)
        if (t->entries[i].hash != ST_DEL && t->entries[i].rec != never) vals[n++] = t->entries[i].rec;
    return n;
}
