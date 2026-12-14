/*
 * Teste de host do AVAudioChannelLayout (userland/libsystem/avaudio_layout.c) com um runtime mínimo: as classes
 * guardam os IMPs, e o teste chama cada um direto. Os valores esperados foram medidos no AVFAudio de um
 * macOS 27.2 (13 dez. 2026), com o mesmo roteiro.
 *   K="-Iuserland/libsystem/kshim -Iuserland/libsystem -Ikernel/include"
 *   cc -std=gnu11 -O1 -w -fno-builtin $K -c userland/libsystem/avaudio_layout.c -o al.o
 *   cc -O1 -w -DMOS_HOST_TEST tools/avaudio_layout_test.c al.o userland/libsystem/audio_layout.c -o t && ./t
 * Saída: "avaudio_layout: N/N ok"
 */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>

typedef struct cls { struct cls *isa, *super; void *cache, *vtable; } cls_t;   /* o começo do cx_class_t */
typedef struct { cls_t *isa; } *id;
typedef id (*fn_id)(id, const char *, ...);

/* ---- runtime mínimo */
static cls_t ns_object;
static struct { cls_t *c; unsigned extra; const char *sel[32]; void *imp[32]; int n; } K[4];
static int nk;
static int find_k(cls_t *c) { for (int i = 0; i < nk; i++) if (K[i].c == c) return i; return -1; }
cls_t *cx_class_named(const char *n) {
    if (!strcmp(n, "NSObject")) return &ns_object;
    return nk && !strcmp(n, "AVAudioChannelLayout") ? K[0].c : 0;
}
cls_t *cx_define_class(cls_t *c, cls_t *m, const char *name, cls_t *super, unsigned extra) {
    (void)m; (void)name;
    c->super = super;
    K[nk].c = c; K[nk++].extra = extra;
    return c;
}
static void add(cls_t *c, const char *s, void *f) { int i = find_k(c); K[i].sel[K[i].n] = s; K[i].imp[K[i].n++] = f; }
void cx_add_method(cls_t *c, const char *s, void *f) { add(c, s, f); }
void cx_add_cmethod(cls_t *c, const char *s, void *f) { add(c, s, f); }
id cx_alloc_instance(cls_t *c) { id o = calloc(1, 16 + K[find_k(c)].extra); o->isa = c; return o; }
cls_t *object_getClass(id o) { return o ? o->isa : 0; }
const char *sel_registerName(const char *s) { return s; }
static int vivos;
id objc_retain(id o) { return o; }
id objc_autorelease(id o) { return o; }
static void *imp(const char *s) { for (int i = 0; i < K[0].n; i++) if (!strcmp(K[0].sel[i], s)) return K[0].imp[i]; return 0; }
void objc_release(id o) { if (o) { ((void (*)(id, const char *))imp("dealloc"))(o, "dealloc"); } }
void objc_msgSendSuper(void *sup, const char *s) { free(*(void **)sup); vivos--; (void)s; }
void cx_avaudio_layout_init(void);

static int ok, n;
static void chk(const char *what, int cond) { n++; if (cond) ok++; else printf("FALHA: %s\n", what); }

static id lay_tag(uint32_t tag) { vivos++; return ((id (*)(id, const char *, uint32_t))imp("initWithLayoutTag:"))(cx_alloc_instance(K[0].c), "", tag); }
static id lay_acl(const void *l) { vivos++; return ((id (*)(id, const char *, const void *))imp("initWithLayout:"))(cx_alloc_instance(K[0].c), "", l); }
static uint32_t tag_of(id l) { return ((uint32_t (*)(id, const char *))imp("layoutTag"))(l, ""); }
static uint32_t count_of(id l) { return ((uint32_t (*)(id, const char *))imp("channelCount"))(l, ""); }
static const uint32_t *acl_of(id l) { return ((const uint32_t *(*)(id, const char *))imp("layout"))(l, ""); }
static int eq(id a, id b) { return ((signed char (*)(id, const char *, id))imp("isEqual:"))(a, "", b); }
static unsigned long hash_of(id l) { return ((unsigned long (*)(id, const char *))imp("hash"))(l, ""); }
/* confere tag, canais e o AudioChannelLayout guardado (cabeçalho e rótulos) */
static void expect(const char *what, id l, uint32_t tag, uint32_t cc, uint32_t t0, uint32_t bm, uint32_t nd, const uint32_t *labels) {
    char b[160];
    snprintf(b, sizeof b, "%s: objeto", what); chk(b, l != 0);
    if (!l) return;
    const uint32_t *a = acl_of(l);
    snprintf(b, sizeof b, "%s: layoutTag %u (veio %u)", what, tag, tag_of(l)); chk(b, tag_of(l) == tag);
    snprintf(b, sizeof b, "%s: channelCount %u (veio %u)", what, cc, count_of(l)); chk(b, count_of(l) == cc);
    snprintf(b, sizeof b, "%s: layout {%u,%u,%u}", what, t0, bm, nd); chk(b, a && a[0] == t0 && a[1] == bm && a[2] == nd);
    for (uint32_t i = 0; a && i < nd; i++) { snprintf(b, sizeof b, "%s: rótulo %u", what, i); chk(b, a[3 + 5 * i] == labels[i]); }
}

int main(void) {
    cx_avaudio_layout_init();
    cx_avaudio_layout_init();   /* idempotente */
    chk("uma classe só", nk == 1);
    chk("superclasse NSObject", K[0].c->super == &ns_object);
    const uint32_t ST = 101u << 16 | 2, M51 = 121u << 16 | 6, BOGUS = 300u << 16 | 2, UNK4 = 0xFFFF0000u | 4, DISC3 = 147u << 16 | 3;
    expect("Stereo", lay_tag(ST), ST, 2, ST, 0, 0, 0);
    expect("MPEG_5_1_A", lay_tag(M51), M51, 6, M51, 0, 0, 0);
    expect("tag desconhecida 300|2", lay_tag(BOGUS), BOGUS, 2, BOGUS, 0, 0, 0);
    expect("Unknown|4", lay_tag(UNK4), UNK4, 4, UNK4, 0, 0, 0);
    expect("DiscreteInOrder|3", lay_tag(DISC3), DISC3, 3, DISC3, 0, 0, 0);
    chk("tag 0 (UseChannelDescriptions) -> nil", lay_tag(0) == 0);
    chk("UseChannelBitmap -> nil", lay_tag(1u << 16) == 0);
    struct { uint32_t t, b, n; struct { uint32_t label, flags; float c[3]; } d[2]; } D = {0, 0, 2, {{1, 0, {0}}, {2, 0, {0}}}};
    const uint32_t LR[] = {1, 2}, RL[] = {2, 1};
    id dlr = lay_acl(&D);
    expect("descrições L R", dlr, 0, 2, 0, 0, 2, LR);
    D.d[0].label = 2; D.d[1].label = 1;
    id drl = lay_acl(&D);
    expect("descrições R L", drl, 0, 2, 0, 0, 2, RL);
    uint32_t B3[3] = {1u << 16, 3, 0}, B33[3] = {1u << 16, 0x33, 0}, BHI[3] = {1u << 16, 0x80000003u, 0}, BDUP[3] = {1u << 16, 1u << 12 | 1u << 18, 0};
    id b3 = lay_acl(B3);
    expect("bitmap 3", b3, 1u << 16, 2, 1u << 16, 3, 0, 0);
    expect("bitmap 0x33", lay_acl(B33), 1u << 16, 4, 1u << 16, 0x33, 0, 0);
    chk("bitmap com o bit 31: 3 canais", count_of(lay_acl(BHI)) == 3);
    chk("bitmap com bits repetidos (12 e 18): 2 canais", count_of(lay_acl(BDUP)) == 2);
    uint32_t TST[3] = {ST, 0, 0}, TBG[3] = {BOGUS, 0, 0};
    id lt = lay_acl(TST);
    expect("initWithLayout: {Stereo}", lt, ST, 2, ST, 0, 0, 0);
    expect("initWithLayout: {300|2}", lay_acl(TBG), BOGUS, 2, BOGUS, 0, 0, 0);
    chk("initWithLayout: NULL -> nil", lay_acl(0) == 0);
    id st = lay_tag(ST), st2 = lay_tag(ST);
    chk("Stereo == Stereo", eq(st, st2));
    chk("Stereo == [L, R]", eq(st, dlr));
    chk("Stereo == bitmap 3", eq(st, b3));
    chk("Stereo != [R, L]", !eq(st, drl));
    chk("Stereo != nil", !eq(st, 0));
    chk("Stereo != MPEG_5_1_A", !eq(st, lay_tag(M51)));
    chk("300|2 != 300|2 (tag que o AudioToolbox não expande)", !eq(lay_tag(BOGUS), lay_tag(BOGUS)));
    chk("hash igual para layouts iguais", hash_of(st) == hash_of(dlr) && hash_of(st) == hash_of(b3));
    chk("supportsSecureCoding", ((signed char (*)(id, const char *))imp("supportsSecureCoding"))(0, ""));
    chk("sem copyWithZone: (o macOS lança exceção)", imp("copyWithZone:") == 0);
    int antes = vivos;
    objc_release(lt); objc_release(st2);
    chk("dealloc libera", vivos == antes - 2);
    printf("avaudio_layout: %d/%d ok\n", ok, n);
    return ok == n ? 0 : 1;
}
