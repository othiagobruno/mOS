/* Convenção Swift dos métodos de lista + Range dos encoders (userland/libsystem/mtl_didmodify.c) e da ponte
 * CATransform3D <-> NSValue (userland/libsystem/ca_swift_bridge.c). Chama os símbolos com swiftcall, como o código
 * gerado pelo swiftc, e confere o que chega ao objc_msgSend. Roda em x86_64 e arm64:
 * (no arm64 Linux, troque o @PAGE/@PAGEOFF do stub por :lo12: — medido só no macOS arm64)
 *   cc -O1 -w -o /tmp/mso tools/mtl_swift_overlay_test.c userland/libsystem/mtl_didmodify.c \
 *      userland/libsystem/ca_swift_bridge.c && /tmp/mso */
#include <stdio.h>
#include <string.h>
typedef struct { unsigned long location, length; } nsrange_t;
typedef struct objc_object *id;
typedef struct objc_selector *SEL;
typedef struct { double m[16]; } t3_t;
static id gs; static const id *gb; static const unsigned long *go; static nsrange_t gr; static const char *gsel;
static t3_t gval; static const char *gtype = "{CATransform3D=dddddddddddddddd}";
static int fails, total;
#define MSO_STR2(x) #x
#define MSO_STR(x) MSO_STR2(x)
#define MSO_PFX MSO_STR(__USER_LABEL_PREFIX__)
static void expect(const char *w, int ok) { total++; if (!ok) { fails++; printf("FALHA: %s\n", w); } }
SEL sel_registerName(const char *n) { return (SEL)n; }
id objc_getClass(const char *n) { return (id)n; }
id objc_retain(id o) { return o; }
/* um objc_msgSend por forma de chamada: o teste olha o seletor para saber qual é */
t3_t *g_x8; /* no arm64 o struct grande volta pelo endereço em x8: a entrada em asm guarda x8 antes do C */
#if defined(__aarch64__)
void *objc_msgSend_impl(id s, SEL sel, const id *b, const unsigned long *o, nsrange_t r) __asm__("msg_impl");
__asm__(".globl objc_msgSend\nobjc_msgSend:\n  adrp x9, " MSO_PFX "g_x8@PAGE\n  str x8, [x9, " MSO_PFX "g_x8@PAGEOFF]\n  b msg_impl\n");
#else
void *objc_msgSend_impl(id s, SEL sel, const id *b, const unsigned long *o, nsrange_t r) __asm__("objc_msgSend");
#endif
void *objc_msgSend_impl(id s, SEL sel, const id *b, const unsigned long *o, nsrange_t r) {
    const char *n = (const char *)sel;
    gs = s; gsel = n;
    if (!strcmp(n, "CATransform3DValue")) { if (g_x8) *g_x8 = gval; return 0; }
    if (!strcmp(n, "objCType")) return (void *)gtype;
    if (!strcmp(n, "valueWithCATransform3D:")) return (void *)0x77;
    gb = b;
    if (strstr(n, "offsets:")) { go = o; gr = r; }
    else { gr.location = (unsigned long)o; gr.length = (unsigned long)r.location; }
    return 0;
}
#if defined(__APPLE__) && defined(__aarch64__) /* o mtl_didmodify.c também chama o objc_msgSend pelo nome C */
__asm__(".globl _objc_msgSend\n_objc_msgSend: b objc_msgSend\n");
#elif defined(__APPLE__)
__asm__(".globl _objc_msgSend\n_objc_msgSend: jmp objc_msgSend\n");
#endif
void objc_msgSend_stret_c(t3_t *out, id v, SEL sel) __asm__("objc_msgSend_stret");
void objc_msgSend_stret_c(t3_t *out, id v, SEL sel) { (void)v; (void)sel; *out = gval; }
#define SW __attribute__((swiftcall))
#define CTX __attribute__((swift_context))
SW void ft(const char *, long, long, id CTX)
    __asm__("$sSo23MTLRenderCommandEncoderP5MetalE19setFragmentTextures_5rangeySaySo10MTLTexture_pSgG_SnySiGtF");
SW void cb(const char *, const char *, long, long, id CTX)
    __asm__("$sSo24MTLComputeCommandEncoderP5MetalE10setBuffers_7offsets5rangeySaySo9MTLBuffer_pSgG_SaySiGSnySiGtF");
SW _Bool cond(id, unsigned char *)
    __asm__("$sSo13CATransform3DV10QuartzCoreE34_conditionallyBridgeFromObjectiveC_6resultSbSo7NSValueC_ABSgztFZ");
SW id tov(const t3_t * CTX)
    __asm__("$sSo13CATransform3DV10QuartzCoreE19_bridgeToObjectiveCSo7NSValueCyF");
int main(void) {
    static unsigned long tex[4 + 3] = {0, 0, 3, 6, 0xa1, 0, 0xa3}, bufs[4 + 2] = {0, 0, 2, 4, 0xb1, 0xb2},
                         offs[4 + 2] = {0, 0, 2, 4, 8, 64};
    ft((const char *)tex, 2, 5, (id)0x42);
    expect("setFragmentTextures", gs == (id)0x42 && !strcmp(gsel, "setFragmentTextures:withRange:") &&
                                      gb[0] == (id)0xa1 && gb[2] == (id)0xa3 && gr.location == 2 && gr.length == 3);
    cb((const char *)bufs, (const char *)offs, 1, 3, (id)0x43);
    expect("compute setBuffers", gs == (id)0x43 && !strcmp(gsel, "setBuffers:offsets:withRange:") && gb[1] == (id)0xb2 &&
                                     go[1] == 64 && gr.location == 1 && gr.length == 2);
    unsigned char opt[129];
    for (int i = 0; i < 16; i++) gval.m[i] = i * 0.5;
    memset(opt, 0xee, sizeof opt);
    _Bool ok = cond((id)0x99, opt);
    expect("as? CATransform3D", ok && opt[128] == 0 && ((t3_t *)opt)->m[3] == 1.5 && ((t3_t *)opt)->m[15] == 7.5);
    gtype = "{CGRect={CGPoint=dd}{CGSize=dd}}";
    ok = cond((id)0x99, opt);
    expect("as? com outro tipo", !ok && opt[128] == 1);
    t3_t t = gval;
    expect("as NSValue", tov(&t) == (id)0x77 && !strcmp(gsel, "valueWithCATransform3D:"));
    printf("mtl_swift_overlay: %d/%d ok\n", total - fails, total);
    return fails != 0;
}
