/*
 * mOS libSystem — Collection Manager do CarbonCore (CoreServices/Collections.h).
 * Coleção = lista ordenada de itens (tag OSType + id SInt32 + atributos + dados). Índices começam em 1, na ordem de
 * inserção. Atributos: bit 31 travado (não muda nem sai), bit 30 persistente (entra no Flatten), 0..15 do usuário.
 * Contagem de donos: NewCollection = 1, CloneCollection/RetainCollection somam, DisposeCollection/ReleaseCollection
 * tiram e o último libera. A rotina de exceção (SetCollectionExceptionProc) recebe cada erro e o que ela devolve
 * vira o resultado, como no Mac.
 * Forma achatada: "mOSC", versão, número de itens e, para cada item persistente, tag, id, atributos, tamanho e
 * dados (tudo big-endian). GetNewCollection lê um recurso 'cltn' nesse formato.
 */
#include "sys.h"
#include "libc.h"

typedef short OSErr;
typedef i32 OSStatus;
typedef u32 CollectionTag;
typedef char **Handle;
typedef u8 Boolean;
typedef unsigned long ItemCount;
Handle NewHandle(long size);
long GetHandleSize(Handle h);
void SetHandleSize(Handle h, long size);
OSErr MemError(void);
Handle GetResource(u32 type, short id);
void ReleaseResource(Handle h);

enum { noErr = 0, paramErr = -50, memFullErr = -108, collectionItemLockedErr = -5750, collectionItemNotFoundErr = -5751,
       collectionIndexRangeErr = -5752, collectionVersionErr = -5753 };
#define LOCK_MASK ((i32)0x80000000)
#define PERSIST_MASK 0x40000000
#define DEFAULT_ATTRS 0x40000000
#define COL_MAGIC 0x436f6c6cu   /* 'Coll' */

typedef struct Collection_ *Collection;
typedef OSErr (*CollectionFlattenProcPtr)(i32 size, void *data, void *refCon);
typedef OSErr (*CollectionExceptionProcPtr)(Collection c, OSErr status);
typedef struct { CollectionTag tag; i32 id, attrs, size; u8 *data; } citem_t;
struct Collection_ { u32 magic; long owners; i32 defattrs; CollectionExceptionProcPtr exc; citem_t *v; i32 n, cap; };

static Collection col_ok(Collection c) { return c && c->magic == COL_MAGIC ? c : 0; }
static OSErr fail(Collection c, OSErr e) { return (e && c && c->exc) ? c->exc(c, e) : e; }
static i32 find(Collection c, CollectionTag tag, i32 id) { for (i32 i = 0; i < c->n; i++) if (c->v[i].tag == tag && c->v[i].id == id) return i; return -1; }
static i32 nth_tagged(Collection c, CollectionTag tag, i32 which) {
    for (i32 i = 0, k = 0; i < c->n; i++) if (c->v[i].tag == tag && ++k == which) return i;
    return -1;
}
static OSErr set_data(citem_t *it, i32 size, const void *data) {
    u8 *p = 0;
    if (size > 0) { p = malloc((size_t)size); if (!p) return memFullErr; if (data) memcpy(p, data, (size_t)size); else memset(p, 0, (size_t)size); }
    free(it->data);
    it->data = p;
    it->size = size > 0 ? size : 0;
    return noErr;
}
static void remove_at(Collection c, i32 i) {
    free(c->v[i].data);
    memmove(c->v + i, c->v + i + 1, (size_t)(c->n - i - 1) * sizeof *c->v);
    c->n--;
}
static OSErr add(Collection c, CollectionTag tag, i32 id, i32 size, const void *data) {
    i32 i = find(c, tag, id);
    if (i >= 0) {
        if (c->v[i].attrs & LOCK_MASK) return collectionItemLockedErr;
        return set_data(&c->v[i], size, data);
    }
    if (c->n == c->cap) {
        i32 nc = c->cap ? c->cap * 2 : 8;
        citem_t *nv = realloc(c->v, (size_t)nc * sizeof *nv);
        if (!nv) return memFullErr;
        c->v = nv; c->cap = nc;
    }
    citem_t *it = &c->v[c->n];
    memset(it, 0, sizeof *it);
    it->tag = tag; it->id = id; it->attrs = c->defattrs;
    OSErr e = set_data(it, size, data);
    if (!e) c->n++;
    return e;
}
static void copy_out(const citem_t *it, i32 *itemSize, void *itemData) {
    if (itemData) {
        i32 n = itemSize ? (*itemSize < it->size ? *itemSize : it->size) : it->size;
        if (n > 0) memcpy(itemData, it->data, (size_t)n);
        if (itemSize) *itemSize = n;
    } else if (itemSize) *itemSize = it->size;
}

/* ---- vida */
Collection NewCollection(void) {
    Collection c = calloc(1, sizeof *c);
    if (!c) return 0;
    c->magic = COL_MAGIC; c->owners = 1; c->defattrs = DEFAULT_ATTRS;
    return c;
}
static void col_free(Collection c) {
    for (i32 i = 0; i < c->n; i++) free(c->v[i].data);
    free(c->v);
    c->magic = 0;
    free(c);
}
OSStatus RetainCollection(Collection c) { if (!col_ok(c)) return paramErr; c->owners++; return noErr; }
OSStatus ReleaseCollection(Collection c) {
    if (!col_ok(c)) return paramErr;
    if (--c->owners <= 0) col_free(c);
    return noErr;
}
void DisposeCollection(Collection c) { ReleaseCollection(c); }
ItemCount GetCollectionRetainCount(Collection c) { return col_ok(c) ? (ItemCount)c->owners : 0; }
i32 CountCollectionOwners(Collection c) { return col_ok(c) ? (i32)c->owners : 0; }
/* outro dono da mesma coleção */
Collection CloneCollection(Collection c) { if (!col_ok(c)) return 0; c->owners++; return c; }
/* dst fica com uma cópia de todos os itens de src (atributos incluídos) */
Collection CopyCollection(Collection src, Collection dst) {
    if (!col_ok(src) || !col_ok(dst)) return 0;
    if (src == dst) return dst;
    for (i32 i = 0; i < dst->n; i++) free(dst->v[i].data);
    dst->n = 0;
    for (i32 i = 0; i < src->n; i++) {
        if (add(dst, src->v[i].tag, src->v[i].id, src->v[i].size, src->v[i].data)) return 0;
        dst->v[dst->n - 1].attrs = src->v[i].attrs;
    }
    dst->defattrs = src->defattrs;
    dst->exc = src->exc;
    return dst;
}
i32 GetCollectionDefaultAttributes(Collection c) { return col_ok(c) ? c->defattrs : 0; }
void SetCollectionDefaultAttributes(Collection c, i32 whichAttributes, i32 newAttributes) {
    if (col_ok(c)) c->defattrs = (c->defattrs & ~whichAttributes) | (newAttributes & whichAttributes);
}
void SetCollectionExceptionProc(Collection c, CollectionExceptionProcPtr exceptionProc) { if (col_ok(c)) c->exc = exceptionProc; }
CollectionExceptionProcPtr GetCollectionExceptionProc(Collection c) { return col_ok(c) ? c->exc : 0; }
CollectionExceptionProcPtr NewCollectionExceptionUPP(CollectionExceptionProcPtr r) { return r; }
void DisposeCollectionExceptionUPP(CollectionExceptionProcPtr u) { (void)u; }
OSErr InvokeCollectionExceptionUPP(Collection c, OSErr status, CollectionExceptionProcPtr u) { return u ? u(c, status) : status; }
CollectionFlattenProcPtr NewCollectionFlattenUPP(CollectionFlattenProcPtr r) { return r; }
void DisposeCollectionFlattenUPP(CollectionFlattenProcPtr u) { (void)u; }
OSErr InvokeCollectionFlattenUPP(i32 size, void *data, void *refCon, CollectionFlattenProcPtr u) { return u ? u(size, data, refCon) : paramErr; }

/* ---- itens por tag e id */
OSErr AddCollectionItem(Collection c, CollectionTag tag, i32 id, i32 itemSize, const void *itemData) {
    if (!col_ok(c) || itemSize < 0) return paramErr;
    return fail(c, add(c, tag, id, itemSize, itemData));
}
OSErr AddCollectionItemHdl(Collection c, CollectionTag tag, i32 id, Handle itemData) {
    if (!col_ok(c) || !itemData) return paramErr;
    return fail(c, add(c, tag, id, (i32)GetHandleSize(itemData), *itemData));
}
OSErr GetCollectionItem(Collection c, CollectionTag tag, i32 id, i32 *itemSize, void *itemData) {
    if (!col_ok(c)) return paramErr;
    i32 i = find(c, tag, id);
    if (i < 0) return fail(c, collectionItemNotFoundErr);
    copy_out(&c->v[i], itemSize, itemData);
    return noErr;
}
static OSErr to_handle(const citem_t *it, Handle h) {
    SetHandleSize(h, it->size);
    OSErr e = MemError();
    if (e) return e;
    if (it->size) memcpy(*h, it->data, (size_t)it->size);
    return noErr;
}
OSErr GetCollectionItemHdl(Collection c, CollectionTag tag, i32 id, Handle itemData) {
    if (!col_ok(c) || !itemData) return paramErr;
    i32 i = find(c, tag, id);
    if (i < 0) return fail(c, collectionItemNotFoundErr);
    return fail(c, to_handle(&c->v[i], itemData));
}
OSErr GetCollectionItemInfo(Collection c, CollectionTag tag, i32 id, i32 *itemIndex, i32 *itemSize, i32 *attributes) {
    if (!col_ok(c)) return paramErr;
    i32 i = find(c, tag, id);
    if (i < 0) return fail(c, collectionItemNotFoundErr);
    if (itemIndex) *itemIndex = i + 1;
    if (itemSize) *itemSize = c->v[i].size;
    if (attributes) *attributes = c->v[i].attrs;
    return noErr;
}
OSErr SetCollectionItemInfo(Collection c, CollectionTag tag, i32 id, i32 whichAttributes, i32 newAttributes) {
    if (!col_ok(c)) return paramErr;
    i32 i = find(c, tag, id);
    if (i < 0) return fail(c, collectionItemNotFoundErr);
    c->v[i].attrs = (c->v[i].attrs & ~whichAttributes) | (newAttributes & whichAttributes);
    return noErr;
}
OSErr RemoveCollectionItem(Collection c, CollectionTag tag, i32 id) {
    if (!col_ok(c)) return paramErr;
    i32 i = find(c, tag, id);
    if (i < 0) return fail(c, collectionItemNotFoundErr);
    if (c->v[i].attrs & LOCK_MASK) return fail(c, collectionItemLockedErr);
    remove_at(c, i);
    return noErr;
}

/* ---- por índice */
static i32 idx_ok(Collection c, i32 itemIndex) { return itemIndex >= 1 && itemIndex <= c->n ? itemIndex - 1 : -1; }
i32 CountCollectionItems(Collection c) { return col_ok(c) ? c->n : 0; }
OSErr GetIndexedCollectionItem(Collection c, i32 itemIndex, i32 *itemSize, void *itemData) {
    if (!col_ok(c)) return paramErr;
    i32 i = idx_ok(c, itemIndex);
    if (i < 0) return fail(c, collectionIndexRangeErr);
    copy_out(&c->v[i], itemSize, itemData);
    return noErr;
}
OSErr GetIndexedCollectionItemHdl(Collection c, i32 itemIndex, Handle itemData) {
    if (!col_ok(c) || !itemData) return paramErr;
    i32 i = idx_ok(c, itemIndex);
    if (i < 0) return fail(c, collectionIndexRangeErr);
    return fail(c, to_handle(&c->v[i], itemData));
}
OSErr GetIndexedCollectionItemInfo(Collection c, i32 itemIndex, CollectionTag *tag, i32 *id, i32 *itemSize, i32 *attributes) {
    if (!col_ok(c)) return paramErr;
    i32 i = idx_ok(c, itemIndex);
    if (i < 0) return fail(c, collectionIndexRangeErr);
    if (tag) *tag = c->v[i].tag;
    if (id) *id = c->v[i].id;
    if (itemSize) *itemSize = c->v[i].size;
    if (attributes) *attributes = c->v[i].attrs;
    return noErr;
}
OSErr SetIndexedCollectionItemInfo(Collection c, i32 itemIndex, i32 whichAttributes, i32 newAttributes) {
    if (!col_ok(c)) return paramErr;
    i32 i = idx_ok(c, itemIndex);
    if (i < 0) return fail(c, collectionIndexRangeErr);
    c->v[i].attrs = (c->v[i].attrs & ~whichAttributes) | (newAttributes & whichAttributes);
    return noErr;
}
OSErr ReplaceIndexedCollectionItem(Collection c, i32 itemIndex, i32 itemSize, const void *itemData) {
    if (!col_ok(c) || itemSize < 0) return paramErr;
    i32 i = idx_ok(c, itemIndex);
    if (i < 0) return fail(c, collectionIndexRangeErr);
    if (c->v[i].attrs & LOCK_MASK) return fail(c, collectionItemLockedErr);
    return fail(c, set_data(&c->v[i], itemSize, itemData));
}
OSErr ReplaceIndexedCollectionItemHdl(Collection c, i32 itemIndex, Handle itemData) {
    if (!itemData) return paramErr;
    return ReplaceIndexedCollectionItem(c, itemIndex, (i32)GetHandleSize(itemData), *itemData);
}
OSErr RemoveIndexedCollectionItem(Collection c, i32 itemIndex) {
    if (!col_ok(c)) return paramErr;
    i32 i = idx_ok(c, itemIndex);
    if (i < 0) return fail(c, collectionIndexRangeErr);
    if (c->v[i].attrs & LOCK_MASK) return fail(c, collectionItemLockedErr);
    remove_at(c, i);
    return noErr;
}

/* ---- tags */
Boolean CollectionTagExists(Collection c, CollectionTag tag) {
    if (!col_ok(c)) return 0;
    for (i32 i = 0; i < c->n; i++) if (c->v[i].tag == tag) return 1;
    return 0;
}
/* tags distintas, na ordem em que aparecem pela primeira vez */
static int tag_first(Collection c, i32 i) { for (i32 j = 0; j < i; j++) if (c->v[j].tag == c->v[i].tag) return 0; return 1; }
i32 CountCollectionTags(Collection c) {
    if (!col_ok(c)) return 0;
    i32 k = 0;
    for (i32 i = 0; i < c->n; i++) k += tag_first(c, i);
    return k;
}
OSErr GetIndexedCollectionTag(Collection c, i32 tagIndex, CollectionTag *tag) {
    if (!col_ok(c)) return paramErr;
    for (i32 i = 0, k = 0; i < c->n; i++)
        if (tag_first(c, i) && ++k == tagIndex) { if (tag) *tag = c->v[i].tag; return noErr; }
    return fail(c, collectionIndexRangeErr);
}
i32 CountTaggedCollectionItems(Collection c, CollectionTag tag) {
    if (!col_ok(c)) return 0;
    i32 k = 0;
    for (i32 i = 0; i < c->n; i++) k += c->v[i].tag == tag;
    return k;
}
OSErr GetTaggedCollectionItem(Collection c, CollectionTag tag, i32 whichItem, i32 *itemSize, void *itemData) {
    if (!col_ok(c)) return paramErr;
    i32 i = nth_tagged(c, tag, whichItem);
    if (i < 0) return fail(c, collectionIndexRangeErr);
    copy_out(&c->v[i], itemSize, itemData);
    return noErr;
}
OSErr GetTaggedCollectionItemInfo(Collection c, CollectionTag tag, i32 whichItem, i32 *id, i32 *itemIndex, i32 *itemSize, i32 *attributes) {
    if (!col_ok(c)) return paramErr;
    i32 i = nth_tagged(c, tag, whichItem);
    if (i < 0) return fail(c, collectionIndexRangeErr);
    if (id) *id = c->v[i].id;
    if (itemIndex) *itemIndex = i + 1;
    if (itemSize) *itemSize = c->v[i].size;
    if (attributes) *attributes = c->v[i].attrs;
    return noErr;
}

/* ---- limpeza (itens travados ficam) */
void PurgeCollection(Collection c, i32 whichAttributes, i32 matchingAttributes) {
    if (!col_ok(c)) return;
    for (i32 i = c->n - 1; i >= 0; i--)
        if ((c->v[i].attrs & whichAttributes) == (matchingAttributes & whichAttributes) && !(c->v[i].attrs & LOCK_MASK)) remove_at(c, i);
}
void PurgeCollectionTag(Collection c, CollectionTag tag) {
    if (!col_ok(c)) return;
    for (i32 i = c->n - 1; i >= 0; i--) if (c->v[i].tag == tag && !(c->v[i].attrs & LOCK_MASK)) remove_at(c, i);
}
void EmptyCollection(Collection c) {
    if (!col_ok(c)) return;
    for (i32 i = c->n - 1; i >= 0; i--) if (!(c->v[i].attrs & LOCK_MASK)) remove_at(c, i);
}

/* ---- achatar e desachatar */
static void be32(u8 *p, u32 v) { p[0] = (u8)(v >> 24); p[1] = (u8)(v >> 16); p[2] = (u8)(v >> 8); p[3] = (u8)v; }
static u32 rd32(const u8 *p) { return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3]; }
#define FLAT_MAGIC 0x6d4f5343u   /* "mOSC" */
static int flat_take(const citem_t *it, i32 which, i32 match) {
    if (!(it->attrs & PERSIST_MASK)) return 0;
    return (it->attrs & which) == (match & which);
}
static OSErr flatten(Collection c, CollectionFlattenProcPtr proc, void *refCon, i32 which, i32 match) {
    if (!col_ok(c) || !proc) return paramErr;
    u32 n = 0;
    for (i32 i = 0; i < c->n; i++) n += (u32)flat_take(&c->v[i], which, match);
    u8 h[12];
    be32(h, FLAT_MAGIC); be32(h + 4, 1); be32(h + 8, n);
    OSErr e = proc(12, h, refCon);
    for (i32 i = 0; !e && i < c->n; i++) {
        const citem_t *it = &c->v[i];
        if (!flat_take(it, which, match)) continue;
        u8 r[16];
        be32(r, it->tag); be32(r + 4, (u32)it->id); be32(r + 8, (u32)it->attrs); be32(r + 12, (u32)it->size);
        e = proc(16, r, refCon);
        if (!e && it->size) e = proc(it->size, it->data, refCon);
    }
    return fail(c, e);
}
OSErr FlattenCollection(Collection c, CollectionFlattenProcPtr flattenProc, void *refCon) { return flatten(c, flattenProc, refCon, 0, 0); }
OSErr FlattenPartialCollection(Collection c, CollectionFlattenProcPtr flattenProc, void *refCon, i32 whichAttributes, i32 matchingAttributes) {
    return flatten(c, flattenProc, refCon, whichAttributes, matchingAttributes);
}
typedef struct { Handle h; long at; } hsink_t;
static OSErr to_hdl(i32 size, void *data, void *refCon) {
    hsink_t *s = refCon;
    SetHandleSize(s->h, s->at + size);
    OSErr e = MemError();
    if (e) return e;
    memcpy(*s->h + s->at, data, (size_t)size);
    s->at += size;
    return noErr;
}
OSErr FlattenCollectionToHdl(Collection c, Handle flattened) {
    if (!flattened) return paramErr;
    SetHandleSize(flattened, 0);
    hsink_t s = {flattened, 0};
    return flatten(c, to_hdl, &s, 0, 0);
}
/* o desachatar lê pela mesma rotina: ela devolve size bytes em data a cada chamada */
static OSErr unflatten(Collection c, OSErr (*get)(i32 size, void *data, void *refCon), void *refCon) {
    if (!col_ok(c) || !get) return paramErr;
    u8 h[12];
    OSErr e = get(12, h, refCon);
    if (e) return fail(c, e);
    if (rd32(h) != FLAT_MAGIC || rd32(h + 4) != 1) return fail(c, collectionVersionErr);
    u32 n = rd32(h + 8);
    for (u32 k = 0; k < n; k++) {
        u8 r[16];
        if ((e = get(16, r, refCon))) return fail(c, e);
        i32 size = (i32)rd32(r + 12);
        if (size < 0 || size > 0x10000000) return fail(c, collectionVersionErr);
        u8 *d = size ? malloc((size_t)size) : 0;
        if (size && !d) return fail(c, memFullErr);
        if (size && (e = get(size, d, refCon))) { free(d); return fail(c, e); }
        e = add(c, rd32(r), (i32)rd32(r + 4), size, d);
        free(d);
        if (e) return fail(c, e);
        i32 ix = find(c, rd32(r), (i32)rd32(r + 4));
        if (ix >= 0) c->v[ix].attrs = (i32)rd32(r + 8);
    }
    return noErr;
}
OSErr UnflattenCollection(Collection c, CollectionFlattenProcPtr flattenProc, void *refCon) { return unflatten(c, flattenProc, refCon); }
typedef struct { const u8 *p; long n, at; } hsrc_t;
static OSErr from_hdl(i32 size, void *data, void *refCon) {
    hsrc_t *s = refCon;
    if (size < 0 || s->at + size > s->n) return collectionVersionErr;
    memcpy(data, s->p + s->at, (size_t)size);
    s->at += size;
    return noErr;
}
OSErr UnflattenCollectionFromHdl(Collection c, Handle flattened) {
    if (!flattened) return paramErr;
    hsrc_t s = {(const u8 *)*flattened, GetHandleSize(flattened), 0};
    return unflatten(c, from_hdl, &s);
}
/* coleção de um recurso 'cltn' */
Collection GetNewCollection(i16 collectionID) {
    Handle h = GetResource(0x636c746eu, collectionID);
    if (!h) return 0;
    Collection c = NewCollection();
    if (c && UnflattenCollectionFromHdl(c, h)) { DisposeCollection(c); c = 0; }
    ReleaseResource(h);
    return c;
}
