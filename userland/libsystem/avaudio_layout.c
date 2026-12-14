/*
 * mOS libSystem — AVAudioChannelLayout (AVFAudio): o AudioChannelLayout num objeto.
 *
 * Comportamento medido num macOS 27.2 (13 dez. 2026):
 *  - initWithLayoutTag: guarda {tag, 0, 0} sem expandir; channelCount = tag & 0xFFFF (até para tag que o
 *    AudioToolbox não conhece); tag 0 (UseChannelDescriptions) e UseChannelBitmap devolvem nil.
 *  - initWithLayout: copia o layout (cabeçalho e, com descrições, cada uma); layoutTag é o do layout copiado
 *    (0 para descrições, UseChannelBitmap para bitmap); channelCount conta as descrições ou os bits do bitmap.
 *  - isEqual: é o kAudioFormatProperty_AreChannelLayoutsEquivalent: Stereo == [L, R] == bitmap 3; duas cópias de
 *    uma tag que o AudioToolbox não expande não são iguais. A classe não tem copyWithZone: (o macOS lança exceção).
 * As propriedades de layout ficam no audio_layout.c; o AVAudioFormat (avfaudio.c) usa os cx_avlayout_* daqui.
 */
#include "foundation.h"

void *malloc(size_t n);
void *calloc(size_t n, size_t m);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
void objc_msgSendSuper(void);
id objc_retain(id o);
id objc_autorelease(id o);
void objc_release(id o);
int cx_acl_format_property(u32 id, u32 ssz, const void *spec, u32 *osz, void *out, int info, int *rc);

#define TAG_DESCRIPTIONS 0u
#define TAG_BITMAP (1u << 16)

typedef struct { cx_class_t *isa; u32 *acl; u32 size, count; } avlay_t;
cx_class_t AVAudioChannelLayout_c __asm__("OBJC_CLASS_$_AVAudioChannelLayout"),
    AVAudioChannelLayout_m __asm__("OBJC_METACLASS_$_AVAudioChannelLayout");
#define LAY(o) ((avlay_t *)(o))

static int is_layout(id o) {
    for (cx_class_t *c = o ? object_getClass(o) : 0; c; c = c->super) if (c == &AVAudioChannelLayout_c) return 1;
    return 0;
}

/* tamanho de um AudioChannelLayout: as descrições só contam com a tag UseChannelDescriptions */
static u32 acl_size(const u32 *l) { return l[0] == TAG_DESCRIPTIONS ? 12 + 20 * l[2] : 12; }

static id lay_fill(id s, const u32 *l) {
    u32 sz = acl_size(l);
    u32 *c = malloc(sz);
    if (!c) { objc_release(s); return 0; }
    memcpy(c, l, sz);
    if (c[0] != TAG_DESCRIPTIONS) c[2] = 0;
    free(LAY(s)->acl);
    LAY(s)->acl = c;
    LAY(s)->size = sz;
    u32 n = c[0] & 0xFFFF;
    if (c[0] == TAG_DESCRIPTIONS) n = c[2];
    else if (c[0] == TAG_BITMAP) for (u32 b = c[1], k = n = 0; k < 32; k++) n += b >> k & 1;   /* medido: bits repetidos contam */
    LAY(s)->count = n;
    return s;
}
static id lay_init_tag(id s, SEL c, u32 tag) {
    (void)c;
    if (tag == TAG_DESCRIPTIONS || tag == TAG_BITMAP) { objc_release(s); return 0; }
    u32 l[3] = {tag, 0, 0};
    return lay_fill(s, l);
}
static id lay_init_layout(id s, SEL c, const u32 *l) {
    (void)c;
    if (!l) { objc_release(s); return 0; }
    return lay_fill(s, l);
}
static id lay_with_tag(id k, SEL c, u32 tag) { (void)k; return objc_autorelease(lay_init_tag(cx_alloc_instance(&AVAudioChannelLayout_c), c, tag)); }
static id lay_with_layout(id k, SEL c, const u32 *l) { (void)k; return objc_autorelease(lay_init_layout(cx_alloc_instance(&AVAudioChannelLayout_c), c, l)); }
static u32 lay_tag(id s, SEL c) { (void)c; return LAY(s)->acl ? LAY(s)->acl[0] : 0; }
static const void *lay_layout(id s, SEL c) { (void)c; return LAY(s)->acl; }
static u32 lay_count(id s, SEL c) { (void)c; return LAY(s)->count; }

int cx_avlayout_equal(id a, id b) {
    if (a == b) return 1;
    if (!is_layout(a) || !is_layout(b) || !LAY(a)->acl || !LAY(b)->acl) return 0;
    const void *pp[2] = {LAY(a)->acl, LAY(b)->acl};
    u32 eq = 0, osz = 4;
    int rc = 0;
    /* medido: duas cópias da mesma tag que o AudioToolbox não expande não são iguais */
    return cx_acl_format_property(0x63686571u /* 'cheq' */, sizeof pp, pp, &osz, &eq, 0, &rc) && !rc && eq;
}
static BOOL lay_equal(id s, SEL c, id o) { (void)c; return cx_avlayout_equal(s, o) ? YES : NO; }
static u64 lay_hash(id s, SEL c) { (void)c; return LAY(s)->count; }   /* layouts equivalentes têm o mesmo número de canais */
static BOOL lay_secure(id k, SEL c) { (void)k; (void)c; return YES; }
static void lay_dealloc(id s, SEL c) {
    (void)c;
    free(LAY(s)->acl);
    LAY(s)->acl = 0;
    struct { id r; cx_class_t *s; } sup = {s, cx_class_named("NSObject")};
    ((void (*)(void *, SEL))objc_msgSendSuper)(&sup, sel_registerName("dealloc"));
}

/* ---- para o AVAudioFormat (avfaudio.c) */
id cx_avlayout_new(const void *acl) {   /* +1; nil se o layout for inválido */
    return acl ? lay_init_layout(cx_alloc_instance(&AVAudioChannelLayout_c), 0, acl) : 0;
}
id cx_avlayout_new_tag(u32 tag) { return lay_init_tag(cx_alloc_instance(&AVAudioChannelLayout_c), 0, tag); }
int cx_avlayout_is(id o) { return is_layout(o); }
u32 cx_avlayout_count(id l) { return is_layout(l) ? LAY(l)->count : 0; }
const void *cx_avlayout_acl(id l, u32 *size) {
    if (!is_layout(l)) return 0;
    if (size) *size = LAY(l)->size;
    return LAY(l)->acl;
}

void cx_avaudio_layout_init(void) {
    if (cx_class_named("AVAudioChannelLayout")) return;
    cx_define_class(&AVAudioChannelLayout_c, &AVAudioChannelLayout_m, "AVAudioChannelLayout", cx_class_named("NSObject"),
                    sizeof(avlay_t) - 8);
    cx_class_t *k = &AVAudioChannelLayout_c;
    cx_add_method(k, "initWithLayoutTag:", (void *)lay_init_tag);
    cx_add_method(k, "initWithLayout:", (void *)lay_init_layout);
    cx_add_cmethod(k, "layoutWithLayoutTag:", (void *)lay_with_tag);
    cx_add_cmethod(k, "layoutWithLayout:", (void *)lay_with_layout);
    cx_add_cmethod(k, "supportsSecureCoding", (void *)lay_secure);
    cx_add_method(k, "layoutTag", (void *)lay_tag);
    cx_add_method(k, "layout", (void *)lay_layout);
    cx_add_method(k, "channelCount", (void *)lay_count);
    cx_add_method(k, "isEqual:", (void *)lay_equal);
    cx_add_method(k, "hash", (void *)lay_hash);
    cx_add_method(k, "dealloc", (void *)lay_dealloc);
}
