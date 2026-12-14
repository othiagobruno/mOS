/*
 * CoreMedia: o que faltava das famílias CMBlockBuffer, CMSampleBuffer, CMFormatDescription e CMAttachment
 * (CMBlockBuffer.h, CMSampleBuffer.h, CMFormatDescription.h, CMAttachment.h). Os objetos são os de openbot_cm.c
 * (cm_objs.h). Um CMBlockBuffer do mOS é sempre um bloco contíguo próprio: referenciar outro bloco copia os bytes
 * do trecho no momento da chamada (o CoreMedia compartilharia a memória).
 */
#include "cm_objs.h"

void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void free(void *p);
void *memset(void *d, int c, size_t n);
void *memcpy(void *d, const void *s, size_t n);
int memcmp(const void *a, const void *b, size_t n);
id objc_retain(id o);
void objc_release(id o);
void *_Block_copy(const void *b);
void _Block_release(const void *b);
const void *CFRetain(const void *o);
u8 CFEqual(id a, id b);

enum {
    BB_ERR_STRUCT = -12700, BB_ERR_BLOCK = -12701, BB_ERR_OFFSET = -12703, BB_ERR_LENGTH = -12704,
    BB_ERR_POINTER = -12705, BB_ERR_EMPTY = -12706,
    SB_ERR_ALLOC = -12730, SB_ERR_PARAM = -12731, SB_ERR_HASDATA = -12732, SB_ERR_NOTREADY = -12733,
    SB_ERR_RANGE = -12734, SB_ERR_NOSIZES = -12735, SB_ERR_NOTIMING = -12736, SB_ERR_SMALL = -12737,
    SB_ERR_SUBDIVIDE = -12739, SB_ERR_MEDIATYPE = -12741, SB_ERR_INVALIDATED = -12744,
    FD_ERR_PARAM = -12710, FD_ERR_ALLOC = -12711, FD_ERR_NA = -12718
};
#define BLK_FN(b) (((void **)(b))[2])

int CMSampleBufferCreate(void *a, void *db, u8 ready, void *cb, void *ref, void *fd, long ns, long nt, const void *t, long nsz, const size_t *sz, void **out);
int CMSampleBufferCreateForImageBuffer(void *a, void *img, u8 ready, void *cb, void *ref, void *fd, const void *t, void **out);
int CMAudioSampleBufferCreateWithPacketDescriptions(void *a, void *db, u8 ready, void *cb, void *ref, void *fd, long ns, cm_time_t pts, const void *pkts, void **out);
u8 CMSampleBufferDataIsReady(void *s);
cm_time_t CMTimeAdd(cm_time_t a, cm_time_t b);
cm_time_t CMTimeMultiply(cm_time_t t, i32 m);

/* ---------------------------------------------------------------- CMBlockBuffer */
u64 CMBlockBufferGetTypeID(void) { return 0x434D4101; }
/* trecho [off, off+len) de src; len 0 vale "até o fim" */
static int bb_span(bb_t *src, size_t off, size_t *len) {
    if (off > src->len) return BB_ERR_OFFSET;
    if (!*len) *len = src->len - off;
    if (*len > src->len - off) return BB_ERR_LENGTH;
    return 0;
}
int CMBlockBufferCreateWithBufferReference(void *a, void *ref, size_t off, size_t len, u32 flags, void **out) {
    (void)a; (void)flags;
    bb_t *src = cx_cm_as_bb(ref);
    if (!out) return BB_ERR_POINTER;
    if (!src) return BB_ERR_POINTER;
    int rc = bb_span(src, off, &len);
    if (rc) return rc;
    bb_t *b = cx_cm_bb_new();
    if (!b) return BB_ERR_STRUCT;
    if (len && cx_cm_bb_grow(b, len)) { objc_release((id)b); return BB_ERR_BLOCK; }
    if (len) memcpy(b->data, src->data + off, len);
    b->len = len;
    *out = b;
    return 0;
}
int CMBlockBufferAppendBufferReference(void *dst, void *ref, size_t off, size_t len, u32 flags) {
    (void)flags;
    bb_t *b = cx_cm_as_bb(dst), *src = cx_cm_as_bb(ref);
    if (!b || !src) return BB_ERR_POINTER;
    int rc = bb_span(src, off, &len);
    if (rc) return rc;
    if (!len) return 0;
    if (cx_cm_bb_grow(b, b->len + len)) return BB_ERR_BLOCK;
    memcpy(b->data + b->len, src->data + off, len);   /* src == dst: o grow pode ter movido, por isso relê src->data */
    b->len += len;
    return 0;
}
int CMBlockBufferFillDataBytes(char fill, void *dst, size_t off, size_t len) {
    bb_t *b = cx_cm_as_bb(dst);
    if (!b) return BB_ERR_POINTER;
    if (!b->len) return BB_ERR_EMPTY;
    if (off > b->len) return BB_ERR_OFFSET;
    if (!len || len > b->len - off) return BB_ERR_LENGTH;
    memset(b->data + off, (u8)fill, len);
    return 0;
}

/* ---------------------------------------------------------------- CMSampleBuffer */
/* notificações do sample buffer no CMNotificationCenter padrão (o objeto é o próprio buffer) */
void *CMNotificationCenterGetDefaultLocalCenter(void);
int CMNotificationCenterPostNotification(void *center, const void *name, const void *object, const void *payload);
void cx_cm_sb_post(sb_t *s, const void *name, const void *payload) {
    if (s && name) CMNotificationCenterPostNotification(CMNotificationCenterGetDefaultLocalCenter(), name, s, payload);
}
extern const void *kCMSampleBufferNotification_DataFailed;
extern const void *kCMSampleBufferNotificationParameter_OSStatus;

/* as variantes com bloco guardam uma cópia do bloco; CMSampleBufferMakeDataReady o chama */
int CMSampleBufferCreateWithMakeDataReadyHandler(void *a, void *db, u8 ready, void *fd, long ns, long nt, const void *t, long nsz, const size_t *sz, void **out, void *handler) {
    int rc = CMSampleBufferCreate(a, db, ready, 0, 0, fd, ns, nt, t, nsz, sz, out);
    sb_t *s = !rc && out ? cx_cm_as_sb(*out) : 0;
    if (s && handler) s->ready_blk = _Block_copy(handler);
    return rc;
}
int CMSampleBufferCreateForImageBufferWithMakeDataReadyHandler(void *a, void *img, u8 ready, void *fd, const void *t, void **out, void *handler) {
    int rc = CMSampleBufferCreateForImageBuffer(a, img, ready, 0, 0, fd, t, out);
    sb_t *s = !rc && out ? cx_cm_as_sb(*out) : 0;
    if (s && handler) s->ready_blk = _Block_copy(handler);
    return rc;
}
int CMAudioSampleBufferCreateWithPacketDescriptionsAndMakeDataReadyHandler(void *a, void *db, u8 ready, void *fd, long ns, cm_time_t pts, const void *pkts, void **out, void *handler) {
    int rc = CMAudioSampleBufferCreateWithPacketDescriptions(a, db, ready, 0, 0, fd, ns, pts, pkts, out);
    sb_t *s = !rc && out ? cx_cm_as_sb(*out) : 0;
    if (s && handler) s->ready_blk = _Block_copy(handler);
    return rc;
}

/* tempos por amostra: com uma entrada só (todas iguais), a amostra i começa em pts + i * duração */
static int sb_single_timing(sb_t *s) {
    if (!s->times || s->ns < 2) return 0;
    for (long i = 1; i < s->ns; i++) if (memcmp(&s->times[i], &s->times[0], sizeof s->times[0])) return 0;
    return 1;
}
static size_t sb_size_at(sb_t *s, long i) { return s->sizes ? s->sizes[i] : 0; }
typedef struct { i64 mStartOffset; u32 mVariableFramesInPacket; u32 mDataByteSize; } aspd_t;   /* AudioStreamPacketDescription */
typedef struct { long location, length; } cf_range_t;

int CMSampleBufferCopySampleBufferForRange(void *a, void *src, cf_range_t r, void **out) {
    (void)a;
    sb_t *s = cx_cm_as_sb(src);
    if (!s || !out) return SB_ERR_PARAM;
    if (r.location < 0 || r.length <= 0 || r.location > s->ns || r.length > s->ns - r.location) return SB_ERR_RANGE;
    if (s->image || s->tbg) {
        if (r.location != 0 || r.length != 1) return SB_ERR_SUBDIVIDE;
        return CMSampleBufferCreateForImageBuffer(0, s->image, (u8)s->ready, 0, 0, s->fmt, s->times, out);
    }
    /* deslocamento e tamanho em bytes: pelas descrições de pacote, senão pelos tamanhos das amostras */
    size_t off = 0, len = 0;
    aspd_t *pk = s->pkts && s->npkts == s->ns ? (aspd_t *)s->pkts : 0;
    if (pk) {
        off = (size_t)pk[r.location].mStartOffset;
        const aspd_t *last = &pk[r.location + r.length - 1];
        len = (size_t)last->mStartOffset + last->mDataByteSize - off;
    } else if (s->ns == r.length) {
        len = s->data ? s->data->len : 0;
    } else {
        for (long i = 0; i < r.location; i++) off += sb_size_at(s, i);
        for (long i = 0; i < r.length; i++) len += sb_size_at(s, r.location + i);
        if (!len) return SB_ERR_NOSIZES;
    }
    void *bb = 0;
    if (s->data && (off || len)) {
        if (off > s->data->len || len > s->data->len - off) return SB_ERR_SUBDIVIDE;
        bb_t *b = cx_cm_bb_new();
        if (!b || (len && cx_cm_bb_grow(b, len))) { if (b) objc_release((id)b); return SB_ERR_ALLOC; }
        if (len) memcpy(b->data, s->data->data + off, len);
        b->len = len;
        bb = b;
    }
    cm_timing_t *tm = calloc((size_t)r.length, sizeof *tm);
    size_t *sz = calloc((size_t)r.length, sizeof *sz);
    if (!tm || !sz) { free(tm); free(sz); if (bb) objc_release((id)bb); return SB_ERR_ALLOC; }
    int single = sb_single_timing(s);
    for (long i = 0; i < r.length; i++) {
        long k = r.location + i;
        if (s->times) {
            tm[i] = s->times[k];
            if (single && (tm[i].duration.flags & 1)) {
                cm_time_t step = CMTimeMultiply(tm[i].duration, (i32)k);
                if (tm[i].presentationTimeStamp.flags & 1) tm[i].presentationTimeStamp = CMTimeAdd(tm[i].presentationTimeStamp, step);
                if (tm[i].decodeTimeStamp.flags & 1) tm[i].decodeTimeStamp = CMTimeAdd(tm[i].decodeTimeStamp, step);
            }
        }
        sz[i] = sb_size_at(s, k);
    }
    int rc = CMSampleBufferCreate(0, bb, (u8)s->ready, 0, 0, s->fmt, r.length, s->times ? r.length : 0, tm, s->sizes ? r.length : 0, sz, out);
    free(tm);
    free(sz);
    if (bb) objc_release((id)bb);
    if (rc) return rc;
    sb_t *d = cx_cm_as_sb(*out);
    if (d && pk) {
        aspd_t *np = malloc((size_t)r.length * sizeof *np);
        if (np) {
            for (long i = 0; i < r.length; i++) { np[i] = pk[r.location + i]; np[i].mStartOffset -= (i64)off; }
            d->pkts = np;
            d->npkts = r.length;
        }
    }
    if (d && s->attach) {
        id first = MSG0(id, s->attach, "firstObject");
        id copy = first ? MSG0(id, first, "mutableCopy") : 0;
        if (copy && d->attach) { MSG(void, d->attach, "replaceObjectAtIndex:withObject:", (u64)0, copy); objc_release(copy); }
    }
    return 0;
}
/* um sample buffer temporário por amostra; para no primeiro retorno diferente de zero */
int CMSampleBufferCallForEachSample(void *sbuf, int (*cb)(void *sb, long index, void *refcon), void *refcon) {
    sb_t *s = cx_cm_as_sb(sbuf);
    if (!s || !cb) return SB_ERR_PARAM;
    for (long i = 0; i < s->ns; i++) {
        void *one = 0;
        int rc = s->ns == 1 ? 0 : CMSampleBufferCopySampleBufferForRange(0, sbuf, (cf_range_t){i, 1}, &one);
        if (rc) return rc;
        rc = cb(one ? one : sbuf, i, refcon);
        if (one) objc_release((id)one);
        if (rc) return rc;
    }
    return 0;
}
int CMSampleBufferCallBlockForEachSample(void *sbuf, void *handler) {
    sb_t *s = cx_cm_as_sb(sbuf);
    if (!s || !handler) return SB_ERR_PARAM;
    for (long i = 0; i < s->ns; i++) {
        void *one = 0;
        int rc = s->ns == 1 ? 0 : CMSampleBufferCopySampleBufferForRange(0, sbuf, (cf_range_t){i, 1}, &one);
        if (rc) return rc;
        rc = ((int (*)(void *, void *, long))BLK_FN(handler))(handler, one ? one : sbuf, i);
        if (one) objc_release((id)one);
        if (rc) return rc;
    }
    return 0;
}
int CMSampleBufferGetAudioStreamPacketDescriptions(void *sbuf, size_t size, void *out, size_t *need) {
    sb_t *s = cx_cm_as_sb(sbuf);
    if (!s) return SB_ERR_PARAM;
    size_t n = s->pkts ? (size_t)s->npkts * sizeof(aspd_t) : 0;
    if (need) *need = n;
    if (!out) return 0;
    if (size < n) return SB_ERR_SMALL;
    if (n) memcpy(out, s->pkts, n);
    return 0;
}
/* todas do mesmo tamanho: uma entrada só, como no CoreMedia */
int CMSampleBufferGetSampleSizeArray(void *sbuf, long entries, size_t *out, long *need) {
    sb_t *s = cx_cm_as_sb(sbuf);
    if (!s) return SB_ERR_PARAM;
    long n = 0;
    int any = 0, same = 1;
    for (long i = 0; i < s->ns; i++) {
        size_t z = sb_size_at(s, i);
        if (z) any = 1;
        if (z != sb_size_at(s, 0)) same = 0;
    }
    if (!any) { if (need) *need = 0; return SB_ERR_NOSIZES; }
    n = same ? 1 : s->ns;
    if (need) *need = n;
    if (!out) return 0;
    if (entries < n) return SB_ERR_SMALL;
    for (long i = 0; i < n; i++) out[i] = sb_size_at(s, i);
    return 0;
}
u8 CMSampleBufferHasDataFailed(void *sbuf, i32 *status) {
    sb_t *s = cx_cm_as_sb(sbuf);
    if (status) *status = s && s->failed ? s->fail_status : 0;
    return s && s->failed;
}
int CMSampleBufferSetDataFailed(void *sbuf, i32 status) {
    sb_t *s = cx_cm_as_sb(sbuf);
    if (!s) return SB_ERR_PARAM;
    if (s->failed) return 0;
    s->failed = 1;
    s->fail_status = status;
    id payload = MSG0(id, (id)cx_class_named("NSMutableDictionary"), "dictionary");
    if (payload) MSG(void, payload, "setObject:forKey:", cx_num_i(status), (id)kCMSampleBufferNotificationParameter_OSStatus);
    cx_cm_sb_post(s, kCMSampleBufferNotification_DataFailed, payload);
    return 0;
}
int CMSampleBufferSetDataBuffer(void *sbuf, void *db) {
    sb_t *s = cx_cm_as_sb(sbuf);
    bb_t *b = cx_cm_as_bb(db);
    if (!s || !b) return SB_ERR_PARAM;
    if (s->data) return SB_ERR_HASDATA;
    s->data = (bb_t *)objc_retain((id)b);
    return 0;
}
int CMSampleBufferSetInvalidateCallback(void *sbuf, void (*cb)(void *sb, u64 refcon), u64 refcon) {
    sb_t *s = cx_cm_as_sb(sbuf);
    if (!s || !cb) return SB_ERR_PARAM;
    if (!s->valid) return SB_ERR_INVALIDATED;
    if (s->inval_cb || s->inval_blk) return -12738;     /* kCMSampleBufferError_InvalidEntryCount: já há uma */
    s->inval_cb = (void *)cb;
    s->inval_ref = refcon;
    return 0;
}
int CMSampleBufferSetInvalidateHandler(void *sbuf, void *handler) {
    sb_t *s = cx_cm_as_sb(sbuf);
    if (!s || !handler) return SB_ERR_PARAM;
    if (!s->valid) return SB_ERR_INVALIDATED;
    if (s->inval_cb || s->inval_blk) return -12738;
    s->inval_blk = _Block_copy(handler);
    return 0;
}
/* a prontidão passa a ser a de outro buffer (o que vai receber os dados) */
int CMSampleBufferTrackDataReadiness(void *sbuf, void *other) {
    sb_t *s = cx_cm_as_sb(sbuf), *t = cx_cm_as_sb(other);
    if (!s || !t || s == t) return SB_ERR_PARAM;
    if (s->track) objc_release((id)s->track);
    s->track = objc_retain((id)t);
    return 0;
}

/* ---------------------------------------------------------------- CMAttachment */
void CMSetAttachment(void *target, id key, id value, u32 mode);
id CMCopyDictionaryOfAttachments(void *a, void *target, u32 mode);
void CVBufferRemoveAttachment(void *buf, id key);
void CVBufferRemoveAllAttachments(void *buf);
void CVBufferSetAttachments(void *buf, id dict, u32 mode);
void CVBufferPropagateAttachments(void *a, void *b);
void CMSetAttachments(void *target, id dict, u32 mode) {
    if (!target || !dict) return;
    if (!cx_cm_as_sb(target) && !cx_cm_as_fd(target)) { CVBufferSetAttachments(target, dict, mode); return; }
    id keys = MSG0(id, dict, "allKeys");
    u64 n = keys ? MSG0(u64, keys, "count") : 0;
    for (u64 i = 0; i < n; i++) {
        id k = MSG(id, keys, "objectAtIndex:", i);
        CMSetAttachment(target, k, MSG(id, dict, "objectForKey:", k), mode);
    }
}
void CMRemoveAttachment(void *target, id key) {
    if (!target || !key) return;
    if (!cx_cm_as_sb(target) && !cx_cm_as_fd(target)) { CVBufferRemoveAttachment(target, key); return; }
    CMSetAttachment(target, key, 0, 1);
}
void CMRemoveAllAttachments(void *target) {
    sb_t *s = cx_cm_as_sb(target);
    fd_t *f = cx_cm_as_fd(target);
    if (s) {
        id d = s->attach ? MSG0(id, s->attach, "firstObject") : 0;
        if (d) MSG0(void, d, "removeAllObjects");
        if (s->noprop) MSG0(void, s->noprop, "removeAllObjects");
    } else if (f) {
        if (f->ext) MSG0(void, f->ext, "removeAllObjects");
    } else if (target) CVBufferRemoveAllAttachments(target);
}
/* copia para o destino os anexos de kCMAttachmentMode_ShouldPropagate da origem */
void CMPropagateAttachments(void *src, void *dst) {
    if (!src || !dst) return;
    if (!cx_cm_as_sb(src) && !cx_cm_as_fd(src) && !cx_cm_as_sb(dst) && !cx_cm_as_fd(dst)) { CVBufferPropagateAttachments(src, dst); return; }
    id d = CMCopyDictionaryOfAttachments(0, src, 1);
    if (d) { CMSetAttachments(dst, d, 1); objc_release(d); }
}

/* ---------------------------------------------------------------- CMFormatDescription */
int CMFormatDescriptionEqual(void *a, void *b);
static int obj_eq(id a, id b) { return a == b || (a && b && CFEqual(a, b)); }
/* chave a ignorar: CFString única ou CFArray de CFString */
static int ignored(id keys, id k) {
    if (!keys) return 0;
    if (cx_is_str(keys)) return CFEqual(keys, k);
    return MSG(BOOL, keys, "containsObject:", k) != 0;
}
static id ext_get(id d, id k) { return d ? MSG(id, d, "objectForKey:", k) : 0; }
static int dict_eq_ignoring(id a, id b, id ign, id atom_ign) {
    id sda = cx_str("SampleDescriptionExtensionAtoms");
    for (int pass = 0; pass < 2; pass++) {
        id x = pass ? b : a, y = pass ? a : b;
        id keys = x ? MSG0(id, x, "allKeys") : 0;
        u64 n = keys ? MSG0(u64, keys, "count") : 0;
        for (u64 i = 0; i < n; i++) {
            id k = MSG(id, keys, "objectAtIndex:", i);
            if (ignored(ign, k)) continue;
            id vx = ext_get(x, k), vy = ext_get(y, k);
            if (atom_ign && CFEqual(k, sda) && vx && vy) { if (!dict_eq_ignoring(vx, vy, atom_ign, 0)) return 0; continue; }
            if (!obj_eq(vx, vy)) return 0;
        }
    }
    return 1;
}
u8 CMFormatDescriptionEqualIgnoringExtensionKeys(void *a, void *b, id ext_ignore, id atom_ignore) {
    fd_t *x = cx_cm_as_fd(a), *y = cx_cm_as_fd(b);
    if (!x || !y) return x == y;
    if (!CMFormatDescriptionEqual(a, b)) return 0;
    if (x->has_asbd != y->has_asbd || (x->has_asbd && memcmp(x->asbd, y->asbd, 40))) return 0;
    if (x->cookie_n != y->cookie_n || (x->cookie_n && memcmp(x->cookie, y->cookie, x->cookie_n))) return 0;
    return (u8)dict_eq_ignoring(x->ext, y->ext, ext_ignore, atom_ignore);
}
enum { AFD_ASBD = 1, AFD_COOKIE = 2, AFD_LAYOUT = 4, AFD_EXT = 8 };
u8 CMAudioFormatDescriptionEqual(void *a, void *b, u32 mask, u32 *mask_out) {
    fd_t *x = cx_cm_as_fd(a), *y = cx_cm_as_fd(b);
    u32 eq = 0;
    if (x && y && x->media == 0x736F756E && y->media == 0x736F756E) {
        if (x->has_asbd == y->has_asbd && (!x->has_asbd || !memcmp(x->asbd, y->asbd, 40))) eq |= AFD_ASBD;
        if (x->cookie_n == y->cookie_n && (!x->cookie_n || !memcmp(x->cookie, y->cookie, x->cookie_n))) eq |= AFD_COOKIE;
        if (x->layout_n == y->layout_n && (!x->layout_n || !memcmp(x->layout, y->layout, x->layout_n))) eq |= AFD_LAYOUT;
        if (dict_eq_ignoring(x->ext, y->ext, 0, 0)) eq |= AFD_EXT;
    }
    eq &= mask;
    if (mask_out) *mask_out = eq;
    return eq == mask;
}
/* AudioFormatListItem = { AudioStreamBasicDescription (40), AudioChannelLayoutTag } = 48 bytes */
typedef struct { u8 asbd[40]; u32 tag; u32 pad; } afli_t;
static u32 asbd_u32(const u8 *asbd, int off) { u32 v; memcpy(&v, asbd + off, 4); return v; }
static u32 layout_tag(fd_t *f) {
    if (f->layout && f->layout_n >= 4) { u32 t; memcpy(&t, f->layout, 4); if (t) return t; }
    u32 ch = f->has_asbd ? asbd_u32(f->asbd, 28) : 0;
    if (ch == 1) return (100u << 16) | 1;          /* kAudioChannelLayoutTag_Mono */
    if (ch == 2) return (101u << 16) | 2;          /* kAudioChannelLayoutTag_Stereo */
    return 0xFFFF0000u | ch;                       /* kAudioChannelLayoutTag_Unknown | canais */
}
const void *CMAudioFormatDescriptionGetFormatList(void *d, size_t *size) {
    fd_t *f = cx_cm_as_fd(d);
    if (size) *size = 0;
    if (!f || !f->has_asbd) return 0;
    if (!f->fmtlist) {
        afli_t *it = calloc(1, sizeof *it);
        if (!it) return 0;
        memcpy(it->asbd, f->asbd, 40);
        it->tag = layout_tag(f);
        f->fmtlist = it;
        f->fmtlist_n = 1;
    }
    if (size) *size = f->fmtlist_n * sizeof(afli_t);
    return f->fmtlist;
}
/* o mais compatível é o último da lista (o mOS guarda um item: o próprio ASBD) */
const void *CMAudioFormatDescriptionGetMostCompatibleFormat(void *d) {
    size_t n = 0;
    const afli_t *l = CMAudioFormatDescriptionGetFormatList(d, &n);
    return l && n ? &l[n / sizeof(afli_t) - 1] : 0;
}
/* não definido no SDK como público, mas é a contagem do ASBD */
u32 CMAudioFormatDescriptionGetChannelCount(void *d) {
    fd_t *f = cx_cm_as_fd(d);
    return f && f->has_asbd ? asbd_u32(f->asbd, 28) : 0;
}
int CMAudioFormatDescriptionCreate(void *a, const void *asbd, size_t ls, const void *l, size_t cs, const void *c, id ext, void **out);
/* resumo de várias descrições LPCM: a maior taxa e o maior número de canais, Float32 intercalado */
int CMAudioFormatDescriptionCreateSummary(void *a, id arr, u32 flags, void **out) {
    (void)flags;
    if (!arr || !out) return FD_ERR_PARAM;
    u64 n = MSG0(u64, arr, "count");
    if (!n) return FD_ERR_PARAM;
    double rate = 0;
    u32 ch = 0;
    fd_t *widest = 0;
    for (u64 i = 0; i < n; i++) {
        fd_t *f = cx_cm_as_fd(MSG(id, arr, "objectAtIndex:", i));
        if (!f || !f->has_asbd || asbd_u32(f->asbd, 8) != 0x6C70636D /* lpcm */) return FD_ERR_PARAM;
        double r; memcpy(&r, f->asbd, 8);
        if (r > rate) rate = r;
        u32 c = asbd_u32(f->asbd, 28);
        if (c > ch) { ch = c; widest = f; }
    }
    u8 s[40];
    memset(s, 0, sizeof s);
    u32 fid = 0x6C70636D, fl = 0x1 | 0x8 /* float, packed */, bpf = 4 * ch, fpp = 1, bits = 32;
    memcpy(s, &rate, 8); memcpy(s + 8, &fid, 4); memcpy(s + 12, &fl, 4); memcpy(s + 16, &bpf, 4);
    memcpy(s + 20, &fpp, 4); memcpy(s + 24, &bpf, 4); memcpy(s + 28, &ch, 4); memcpy(s + 32, &bits, 4);
    return CMAudioFormatDescriptionCreate(a, s, widest ? widest->layout_n : 0, widest ? widest->layout : 0, 0, 0, 0, out);
}
int CMMuxedFormatDescriptionCreate(void *a, u32 mux, id ext, void **out) {
    (void)a;
    if (!out) return FD_ERR_PARAM;
    fd_t *f = cx_cm_fd_new(0x6D757878 /* muxx */, mux);
    if (!f) return FD_ERR_ALLOC;
    if (ext && f->ext) MSG(void, f->ext, "addEntriesFromDictionary:", ext);
    *out = f;
    return 0;
}
int CMTimeCodeFormatDescriptionCreate(void *a, u32 type, cm_time_t dur, u32 quanta, u32 flags, id ext, void **out) {
    (void)a;
    if (!out || !(dur.flags & 1)) return FD_ERR_PARAM;
    fd_t *f = cx_cm_fd_new(0x746D6364 /* tmcd */, type);
    if (!f) return FD_ERR_ALLOC;
    f->tc_dur = dur;
    f->tc_quanta = quanta;
    f->tc_flags = flags;
    if (ext && f->ext) MSG(void, f->ext, "addEntriesFromDictionary:", ext);
    *out = f;
    return 0;
}
cm_time_t CMTimeCodeFormatDescriptionGetFrameDuration(void *d) {
    fd_t *f = cx_cm_as_fd(d);
    cm_time_t bad = {0, 0, 0, 0};
    return f && f->media == 0x746D6364 ? f->tc_dur : bad;
}
u32 CMTimeCodeFormatDescriptionGetFrameQuanta(void *d) { fd_t *f = cx_cm_as_fd(d); return f && f->media == 0x746D6364 ? f->tc_quanta : 0; }
u32 CMTimeCodeFormatDescriptionGetTimeCodeFlags(void *d) { fd_t *f = cx_cm_as_fd(d); return f && f->media == 0x746D6364 ? f->tc_flags : 0; }

/* chaves de extensão que a descrição de vídeo e o CVImageBuffer têm em comum (os valores do CoreVideo) */
id CMVideoFormatDescriptionGetExtensionKeysCommonWithImageBuffers(void) {
    static id keys;
    if (keys) return keys;
    static const char *const names[] = {
        "CVCleanAperture", "CVFieldCount", "CVFieldDetail", "CVPixelAspectRatio", "CVImageBufferColorPrimaries",
        "CVImageBufferTransferFunction", "CVImageBufferGammaLevel", "CVImageBufferYCbCrMatrix", "CVImageBufferICCProfile",
        "CVImageBufferChromaLocationTopField", "CVImageBufferChromaLocationBottomField", "MasteringDisplayColorVolume",
        "ContentLightLevelInfo", "ContentColorVolume", "AmbientViewingEnvironment", "LogTransferFunction"};
    id a = MSG0(id, (id)cx_class_named("NSMutableArray"), "array");
    for (unsigned i = 0; a && i < sizeof names / sizeof names[0]; i++) MSG(void, a, "addObject:", cx_str(names[i]));
    keys = a ? objc_retain(a) : 0;
    return keys;
}
u64 CVPixelBufferGetWidth(void *p);
u64 CVPixelBufferGetHeight(void *p);
u32 CVPixelBufferGetPixelFormatType(void *p);
id CVBufferGetAttachment(void *buf, id key, u32 *mode);
/* mesmas dimensões, mesmo formato de pixel (descrição sem compressão) e as chaves comuns iguais */
u8 CMVideoFormatDescriptionMatchesImageBuffer(void *d, void *img) {
    fd_t *f = cx_cm_as_fd(d);
    if (!f || !img || f->media != 0x76696465 /* vide */) return 0;
    if ((u64)f->w != CVPixelBufferGetWidth(img) || (u64)f->h != CVPixelBufferGetHeight(img)) return 0;
    if (f->subtype != CVPixelBufferGetPixelFormatType(img)) return 0;
    id keys = CMVideoFormatDescriptionGetExtensionKeysCommonWithImageBuffers();
    u64 n = keys ? MSG0(u64, keys, "count") : 0;
    for (u64 i = 0; i < n; i++) {
        id k = MSG(id, keys, "objectAtIndex:", i);
        if (!obj_eq(ext_get(f->ext, k), CVBufferGetAttachment(img, k, 0))) return 0;
    }
    return 1;
}

/* ---------------------------------------------------------------- CMTextFormatDescription: as extensões
 * que o CMTextFormatDescriptionCreateFromBigEndian... preenche (cm_descricoes.c) */
static fd_t *text_fd(void *d) {
    fd_t *f = cx_cm_as_fd(d);
    return f && (f->media == 0x74657874 /* text */ || f->media == 0x7362746C /* sbtl */) ? f : 0;
}
static int num_of(id d, const char *k, double *v) {
    id n = d ? MSG(id, d, "objectForKey:", cx_str(k)) : 0;
    if (!n) return 0;
    *v = MSG0(double, n, "doubleValue");
    return 1;
}
int CMTextFormatDescriptionGetDisplayFlags(void *d, u32 *out) {
    fd_t *f = text_fd(d);
    double v;
    if (!f || !out) return FD_ERR_PARAM;
    if (!num_of(f->ext, "DisplayFlags", &v)) return FD_ERR_NA;
    *out = (u32)(i64)v;
    return 0;
}
int CMTextFormatDescriptionGetJustification(void *d, i8 *h, i8 *v) {
    fd_t *f = text_fd(d);
    double x, y;
    if (!f) return FD_ERR_PARAM;
    if (!num_of(f->ext, "HorizontalJustification", &x) || !num_of(f->ext, "VerticalJustification", &y)) return FD_ERR_NA;
    if (h) *h = (i8)(i64)x;
    if (v) *v = (i8)(i64)y;
    return 0;
}
typedef struct { double x, y, w, h; } cm_rect_t;
/* origem no canto superior esquerdo: {left, top, right-left, bottom-top}; senão y = altura da faixa - top */
int CMTextFormatDescriptionGetDefaultTextBox(void *d, u8 top_left, double track_h, cm_rect_t *out) {
    fd_t *f = text_fd(d);
    if (!f || !out) return FD_ERR_PARAM;
    id box = ext_get(f->ext, cx_str("DefaultTextBox"));
    double t, l, b, r;
    if (!num_of(box, "Top", &t) || !num_of(box, "Left", &l) || !num_of(box, "Bottom", &b) || !num_of(box, "Right", &r)) return FD_ERR_NA;
    out->x = l;
    out->w = r - l;
    out->h = b - t;
    out->y = top_left ? t : track_h - t;
    return 0;
}
/* cores guardadas como SInt8 (0..255 como byte): saem de 0 a 1 */
static double color_unit(double v) { return (double)(u8)(i64)v / 255.0; }
int CMTextFormatDescriptionGetDefaultStyle(void *d, u16 *font_id, u8 *bold, u8 *italic, u8 *underline, double *size, double color[4]) {
    fd_t *f = text_fd(d);
    if (!f) return FD_ERR_PARAM;
    id st = ext_get(f->ext, cx_str("DefaultStyle"));
    if (!st) return FD_ERR_NA;
    double v = 0, face = 0;
    if (font_id) *font_id = num_of(st, "Font", &v) ? (u16)(i64)v : 0;
    num_of(st, "FontFace", &face);
    u32 fc = (u32)(i64)face;
    if (bold) *bold = (fc & 1) != 0;
    if (italic) *italic = (fc & 2) != 0;
    if (underline) *underline = (fc & 4) != 0;
    if (size) *size = num_of(st, "FontSize", &v) ? v : 0;
    if (color) {
        id c = ext_get(st, cx_str("ForegroundColor"));
        double r = 0, g = 0, b = 0, a = 255;
        num_of(c, "Red", &r); num_of(c, "Green", &g); num_of(c, "Blue", &b); num_of(c, "Alpha", &a);
        color[0] = color_unit(r); color[1] = color_unit(g); color[2] = color_unit(b); color[3] = color_unit(a);
    }
    return 0;
}
/* FontTable: { id da fonte em decimal (CFString, como no CoreMedia) : nome } */
int CMTextFormatDescriptionGetFontName(void *d, u16 font_id, id *name) {
    fd_t *f = text_fd(d);
    if (!f || !name) return FD_ERR_PARAM;
    id tab = ext_get(f->ext, cx_str("FontTable"));
    char k[8];
    int i = 7;
    k[i] = 0;
    unsigned v = font_id;
    do { k[--i] = (char)('0' + v % 10); v /= 10; } while (v);
    id n = tab ? MSG(id, tab, "objectForKey:", cx_str(k + i)) : 0;
    *name = n;
    return n ? 0 : FD_ERR_NA;
}
