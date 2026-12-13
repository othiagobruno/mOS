/*
 * MTLBuffer.didModifyRange(_:) do OpenBot.
 * O import é _$sSo9MTLBufferP5MetalE14didModifyRangeyySnySiGF em
 * /usr/lib/swift/libswiftMetal.dylib. O machocheck tira um '_' e procura no
 * ELF do libSystem, então o nome aqui não leva o '_' do Mach-O. O stub dessa
 * dylib não exporta o nome: senão o carregador para no ret e não chega aqui.
 * Range<Int> entra em rdi/rsi; self Swift em r13. Vira -didModifyRange:.
 */
typedef struct { unsigned long location, length; } nsrange_t;
typedef struct objc_object *id;
typedef struct objc_selector *SEL;
extern SEL sel_registerName(const char *name);
extern void objc_msgSend(id self, SEL sel, nsrange_t range);

void mos_mtl_did_modify_sysv(long lower, long upper, id self_) {
    nsrange_t r;
    long len = upper - lower;
    if (!self_) return;
    if (len < 0) len = 0;
    r.location = (unsigned long)lower;
    r.length = (unsigned long)len;
    objc_msgSend(self_, sel_registerName("didModifyRange:"), r);
}

#if defined(__x86_64__)
__asm__(
    ".globl \"$sSo9MTLBufferP5MetalE14didModifyRangeyySnySiGF\"\n"
    "\"$sSo9MTLBufferP5MetalE14didModifyRangeyySnySiGF\":\n"
    "  movq %r13, %rdx\n"
    "  jmp mos_mtl_did_modify_sysv\n"
);
#endif

/*
 * MTLRenderCommandEncoder.setVertexBuffers(_:offsets:range:) do overlay Swift:
 * _$sSo23MTLRenderCommandEncoderP5MetalE16setVertexBuffers_7offsets5rangeySaySo9MTLBuffer_pSgG_SaySiGSnySiGtF.
 * rdi = [MTLBuffer?], rsi = [Int] (objetos Array do Swift: elementos a partir de +32), rdx/rcx = Range<Int>,
 * self em r13. Vira -setVertexBuffers:offsets:withRange:, como a versão do Objective-C.
 */
extern void objc_msgSend_vb(id self, SEL sel, const id *b, const unsigned long *o, nsrange_t r) __asm__("objc_msgSend");
void mos_mtl_set_vbufs_sysv(const char *bufs, const char *offs, long lower, long upper, id self_) {
    nsrange_t r;
    if (!self_ || !bufs || !offs || upper < lower) return;
    r.location = (unsigned long)lower;
    r.length = (unsigned long)(upper - lower);
    objc_msgSend_vb(self_, sel_registerName("setVertexBuffers:offsets:withRange:"), (const id *)(bufs + 32),
                    (const unsigned long *)(offs + 32), r);
}

#if defined(__x86_64__)
__asm__(
    ".globl \"$sSo23MTLRenderCommandEncoderP5MetalE16setVertexBuffers_7offsets5rangeySaySo9MTLBuffer_pSgG_SaySiGSnySiGtF\"\n"
    "\"$sSo23MTLRenderCommandEncoderP5MetalE16setVertexBuffers_7offsets5rangeySaySo9MTLBuffer_pSgG_SaySiGSnySiGtF\":\n"
    "  movq %r13, %r8\n"
    "  jmp mos_mtl_set_vbufs_sysv\n"
);
#endif

/*
 * Os outros métodos de lista + Range do overlay Swift dos encoders (render e compute), com a mesma convenção:
 * [T?] em rdi (elementos a partir de +32), [Int] de offsets em rsi quando há, Range<Int> nos dois registradores
 * seguintes e self em r13 (x0.. e x20 no arm64). Cada símbolo carrega o nome do seletor do Objective-C e pula para
 * uma das duas funções comuns. Só entram os métodos cujo seletor o encoder do mOS implementa (metal.c).
 */
extern void objc_msgSend_objs(id self, SEL sel, const id *o, nsrange_t r) __asm__("objc_msgSend");
void mos_mtl_set_objs_sysv(const char *objs, long lower, long upper, id self_, const char *sel) {
    nsrange_t r;
    if (!self_ || !objs || upper < lower) return;
    r.location = (unsigned long)lower;
    r.length = (unsigned long)(upper - lower);
    objc_msgSend_objs(self_, sel_registerName(sel), (const id *)(objs + 32), r);
}
void mos_mtl_set_bufs_sysv(const char *bufs, const char *offs, long lower, long upper, id self_, const char *sel) {
    nsrange_t r;
    if (!self_ || !bufs || !offs || upper < lower) return;
    r.location = (unsigned long)lower;
    r.length = (unsigned long)(upper - lower);
    objc_msgSend_vb(self_, sel_registerName(sel), (const id *)(bufs + 32), (const unsigned long *)(offs + 32), r);
}

#define MTL_STR2(x) #x
#define MTL_STR(x) MTL_STR2(x)
#define MTL_PFX MTL_STR(__USER_LABEL_PREFIX__) /* vazio no ELF do libSystem; "_" no teste de host do macOS */
#if defined(__x86_64__)
#define MTL_OBJS(sym, sel)                                                                              \
    __asm__(".globl \"" sym "\"\n\"" sym "\":\n  movq %r13, %rcx\n  leaq 1f(%rip), %r8\n"               \
            "  jmp " MTL_PFX "mos_mtl_set_objs_sysv\n  .pushsection .rodata\n1: .asciz \"" sel "\"\n  .popsection\n");
#define MTL_BUFS(sym, sel)                                                                              \
    __asm__(".globl \"" sym "\"\n\"" sym "\":\n  movq %r13, %r8\n  leaq 1f(%rip), %r9\n"                \
            "  jmp " MTL_PFX "mos_mtl_set_bufs_sysv\n  .pushsection .rodata\n1: .asciz \"" sel "\"\n  .popsection\n");
#elif defined(__aarch64__)
#define MTL_OBJS(sym, sel)                                                                              \
    __asm__(".globl \"" sym "\"\n\"" sym "\":\n  mov x3, x20\n  adr x4, 1f\n"                           \
            "  b " MTL_PFX "mos_mtl_set_objs_sysv\n1: .asciz \"" sel "\"\n  .p2align 2\n");
#define MTL_BUFS(sym, sel)                                                                              \
    __asm__(".globl \"" sym "\"\n\"" sym "\":\n  mov x4, x20\n  adr x5, 1f\n"                           \
            "  b " MTL_PFX "mos_mtl_set_bufs_sysv\n1: .asciz \"" sel "\"\n  .p2align 2\n");
#endif

#ifdef MTL_OBJS
MTL_OBJS("$sSo23MTLRenderCommandEncoderP5MetalE19setFragmentTextures_5rangeySaySo10MTLTexture_pSgG_SnySiGtF",
         "setFragmentTextures:withRange:")
MTL_OBJS("$sSo23MTLRenderCommandEncoderP5MetalE17setVertexTextures_5rangeySaySo10MTLTexture_pSgG_SnySiGtF",
         "setVertexTextures:withRange:")
MTL_OBJS("$sSo23MTLRenderCommandEncoderP5MetalE24setFragmentSamplerStates_5rangeySaySo15MTLSamplerState_pSgG_SnySiGtF",
         "setFragmentSamplerStates:withRange:")
MTL_OBJS("$sSo23MTLRenderCommandEncoderP5MetalE22setVertexSamplerStates_5rangeySaySo15MTLSamplerState_pSgG_SnySiGtF",
         "setVertexSamplerStates:withRange:")
MTL_OBJS("$sSo24MTLComputeCommandEncoderP5MetalE11setTextures_5rangeySaySo10MTLTexture_pSgG_SnySiGtF",
         "setTextures:withRange:")
MTL_OBJS("$sSo24MTLComputeCommandEncoderP5MetalE16setSamplerStates_5rangeySaySo15MTLSamplerState_pSgG_SnySiGtF",
         "setSamplerStates:withRange:")
MTL_BUFS("$sSo23MTLRenderCommandEncoderP5MetalE18setFragmentBuffers_7offsets5rangeySaySo9MTLBuffer_pSgG_SaySiGSnySiGtF",
         "setFragmentBuffers:offsets:withRange:")
MTL_BUFS("$sSo24MTLComputeCommandEncoderP5MetalE10setBuffers_7offsets5rangeySaySo9MTLBuffer_pSgG_SaySiGSnySiGtF",
         "setBuffers:offsets:withRange:")
#endif
