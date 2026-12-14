/*
 * CMNotificationCenter: o centro de notificações do CoreMedia (o CMGenlockClock.h e o CMSync.h mandam observar
 * por CMNotificationCenterAddListener no centro local padrão). A entrega é síncrona, na thread de quem posta,
 * como no CoreMedia; por isso CMNotificationCenterBarrier não tem o que esperar.
 *
 *   OSStatus CMNotificationCenterCreate(CFAllocatorRef, CMNotificationCenterRef *out)
 *   CMNotificationCenterRef CMNotificationCenterGetDefaultLocalCenter(void)
 *   OSStatus CMNotificationCenterAddListener(center, const void *listener, CMNotificationCallback cb,
 *                                            CFStringRef name, const void *object, UInt32 flags)
 *   OSStatus CMNotificationCenterRemoveListener(center, listener, cb, name, object)
 *   OSStatus CMNotificationCenterPostNotification(center, name, object, CFTypeRef payload)
 *   void cb(CMNotificationCenterRef, const void *listener, CFStringRef name, const void *object, CFTypeRef payload)
 *
 * name ou object NULL no AddListener valem "qualquer um".
 */
#include "foundation.h"

void *calloc(size_t n, size_t s);
void *realloc(void *p, size_t n);
void free(void *p);
const void *CFRetain(const void *o);
void CFRelease(const void *o);
u8 CFEqual(const void *a, const void *b);

typedef void (*cm_note_cb)(void *center, const void *listener, const void *name, const void *object, const void *payload);
typedef struct { const void *listener; cm_note_cb cb; const void *name; const void *object; u32 flags; } cm_lis_t;
typedef struct { u32 magic; volatile int lock; cm_lis_t *l; int n, cap; } cm_nc_t;
#define NC_MAGIC 0x4e434d43u
enum { NC_ERR_PARAM = -12752 /* parâmetro ausente: o mesmo código do CMSync */, NC_ERR_ALLOC = -12754 };

static cm_nc_t *nc(void *p) { cm_nc_t *c = p; return c && !((unsigned long)c & 7) && c->magic == NC_MAGIC ? c : 0; }
static void nc_lock(cm_nc_t *c) { while (__atomic_exchange_n(&c->lock, 1, __ATOMIC_ACQUIRE)) {} }
static void nc_unlock(cm_nc_t *c) { __atomic_store_n(&c->lock, 0, __ATOMIC_RELEASE); }
static int same_name(const void *a, const void *b) { return a == b || (a && b && CFEqual(a, b)); }

unsigned long CMNotificationCenterGetTypeID(void) { return 0x434D410B; }
int CMNotificationCenterCreate(void *alloc, void **out) {
    (void)alloc;
    if (!out) return NC_ERR_PARAM;
    cm_nc_t *c = calloc(1, sizeof *c);
    if (!c) return NC_ERR_ALLOC;
    c->magic = NC_MAGIC;
    *out = c;
    return 0;
}
void *CMNotificationCenterGetDefaultLocalCenter(void) {
    static cm_nc_t def = {NC_MAGIC, 0, 0, 0, 0};
    return &def;
}
int CMNotificationCenterAddListener(void *center, const void *listener, cm_note_cb cb, const void *name, const void *object, u32 flags) {
    cm_nc_t *c = nc(center);
    if (!c || !cb) return NC_ERR_PARAM;
    nc_lock(c);
    if (c->n == c->cap) {
        int n = c->cap ? c->cap * 2 : 8;
        cm_lis_t *p = realloc(c->l, (size_t)n * sizeof *p);
        if (!p) { nc_unlock(c); return NC_ERR_ALLOC; }
        c->l = p; c->cap = n;
    }
    cm_lis_t *e = &c->l[c->n++];
    e->listener = listener; e->cb = cb; e->name = name ? CFRetain(name) : 0; e->object = object; e->flags = flags;
    nc_unlock(c);
    return 0;
}
int CMNotificationCenterRemoveListener(void *center, const void *listener, cm_note_cb cb, const void *name, const void *object) {
    cm_nc_t *c = nc(center);
    if (!c || !cb) return NC_ERR_PARAM;
    nc_lock(c);
    for (int i = 0; i < c->n; i++) {
        cm_lis_t *e = &c->l[i];
        if (e->listener != listener || e->cb != cb || e->object != object || !same_name(e->name, name)) continue;
        const void *nm = e->name;
        c->l[i] = c->l[--c->n];
        nc_unlock(c);
        if (nm) CFRelease(nm);
        return 0;
    }
    nc_unlock(c);
    return 0;
}
/* copia os ouvintes que casam antes de chamar: a callback pode adicionar ou remover ouvintes */
int CMNotificationCenterPostNotification(void *center, const void *name, const void *object, const void *payload) {
    cm_nc_t *c = nc(center);
    if (!c || !name) return NC_ERR_PARAM;
    cm_lis_t local[16], *hit = local;
    int nh = 0;
    nc_lock(c);
    if (c->n > 16 && !(hit = calloc((size_t)c->n, sizeof *hit))) { nc_unlock(c); return NC_ERR_ALLOC; }
    for (int i = 0; i < c->n; i++) {
        cm_lis_t *e = &c->l[i];
        if ((e->name && !same_name(e->name, name)) || (e->object && e->object != object)) continue;
        hit[nh++] = *e;
    }
    nc_unlock(c);
    for (int i = 0; i < nh; i++) hit[i].cb(c, hit[i].listener, name, object, payload);
    if (hit != local) free(hit);
    return 0;
}
int CMNotificationCenterBarrier(void *center) { return nc(center) ? 0 : NC_ERR_PARAM; }
