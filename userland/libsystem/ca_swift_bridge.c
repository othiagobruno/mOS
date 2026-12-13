/*
 * mOS libSystem — a ponte CATransform3D <-> NSValue do overlay Swift do QuartzCore (libswiftQuartzCore). É o que o
 * compilador chama em `t as NSValue`, `v as? CATransform3D` e `v as! CATransform3D`. O NSValue é o do
 * coreanimation.c (+valueWithCATransform3D:, -CATransform3DValue, -objCType).
 *
 * Convenção do Swift: no _bridgeToObjectiveC o self (128 bytes, por endereço) vem no registrador de self (r13 no
 * x86_64, x20 no arm64) e o NSValue volta com +1. Nos dois _...BridgeFromObjectiveC_ o NSValue vem no primeiro
 * argumento e o `inout CATransform3D?` no segundo: 128 bytes de payload e um byte de tag em +128 (0 = .some,
 * 1 = .none, porque o struct de doubles não tem bits vagos). O metatipo de struct é fino e não ocupa registrador.
 */
typedef struct objc_object *id;
typedef struct objc_selector *SEL;
typedef struct { double m[16]; } t3_t;
extern SEL sel_registerName(const char *name);
extern id objc_getClass(const char *name);
extern id objc_retain(id o);
extern id objc_msgSend_t3(id cls, SEL sel, t3_t t) __asm__("objc_msgSend");
extern const char *objc_msgSend_type(id v, SEL sel) __asm__("objc_msgSend");
extern void objc_msgSend_stret_t3(t3_t *out, id v, SEL sel) __asm__("objc_msgSend_stret");
extern t3_t objc_msgSend_get_t3(id v, SEL sel) __asm__("objc_msgSend");

static const char T3_ENC[] = "{CATransform3D=dddddddddddddddd}";

id mos_ca_t3_to_nsvalue(const t3_t *t) {
    id cls = objc_getClass("NSValue");
    if (!t || !cls) return 0;
    return objc_retain(objc_msgSend_t3(cls, sel_registerName("valueWithCATransform3D:"), *t));
}

static int t3_from_value(id v, unsigned char *opt) {
    const char *ty = v ? objc_msgSend_type(v, sel_registerName("objCType")) : 0;
    int ok = ty != 0;
    for (unsigned i = 0; ok && i < sizeof T3_ENC; i++) if (ty[i] != T3_ENC[i]) ok = 0;
    if (ok) {
        t3_t t;
#if defined(__x86_64__)
        objc_msgSend_stret_t3(&t, v, sel_registerName("CATransform3DValue"));
#else
        t = objc_msgSend_get_t3(v, sel_registerName("CATransform3DValue"));
#endif
        __builtin_memcpy(opt, &t, sizeof t);
        opt[sizeof t] = 0;
    } else {
        __builtin_memset(opt, 0, sizeof(t3_t));
        opt[sizeof(t3_t)] = 1;
    }
    return ok;
}

_Bool mos_ca_t3_cond_bridge(id v, unsigned char *opt)
    __asm__("$sSo13CATransform3DV10QuartzCoreE34_conditionallyBridgeFromObjectiveC_6resultSbSo7NSValueC_ABSgztFZ");
_Bool mos_ca_t3_cond_bridge(id v, unsigned char *opt) { return opt ? (_Bool)t3_from_value(v, opt) : 0; }

void mos_ca_t3_force_bridge(id v, unsigned char *opt)
    __asm__("$sSo13CATransform3DV10QuartzCoreE26_forceBridgeFromObjectiveC_6resultySo7NSValueC_ABSgztFZ");
void mos_ca_t3_force_bridge(id v, unsigned char *opt) { if (opt) t3_from_value(v, opt); }

#define T3_STR2(x) #x
#define T3_STR(x) T3_STR2(x)
#define T3_PFX T3_STR(__USER_LABEL_PREFIX__) /* vazio no ELF do libSystem; "_" no teste de host do macOS */
#if defined(__x86_64__)
__asm__(".globl \"$sSo13CATransform3DV10QuartzCoreE19_bridgeToObjectiveCSo7NSValueCyF\"\n"
        "\"$sSo13CATransform3DV10QuartzCoreE19_bridgeToObjectiveCSo7NSValueCyF\":\n"
        "  movq %r13, %rdi\n  jmp " T3_PFX "mos_ca_t3_to_nsvalue\n");
#elif defined(__aarch64__)
__asm__(".globl \"$sSo13CATransform3DV10QuartzCoreE19_bridgeToObjectiveCSo7NSValueCyF\"\n"
        "\"$sSo13CATransform3DV10QuartzCoreE19_bridgeToObjectiveCSo7NSValueCyF\":\n"
        "  mov x0, x20\n  b " T3_PFX "mos_ca_t3_to_nsvalue\n");
#endif
