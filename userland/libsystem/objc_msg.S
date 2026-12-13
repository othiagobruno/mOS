/*
 * mOS libSystem — despacho de mensagens Objective-C (x86_64, System V).
 * Cada variante salva os registradores de argumento (inteiros, xmm0-7 e al), busca o IMP em C
 * (cx_msg_lookup, com cache por classe) e salta para ele com os argumentos intactos.
 */
    .text

.macro SAVE_ARGS
    push %rbp
    mov %rsp, %rbp
    sub $208, %rsp
    mov %rdi, 0(%rsp)
    mov %rsi, 8(%rsp)
    mov %rdx, 16(%rsp)
    mov %rcx, 24(%rsp)
    mov %r8, 32(%rsp)
    mov %r9, 40(%rsp)
    mov %rax, 48(%rsp)
    movdqu %xmm0, 64(%rsp)
    movdqu %xmm1, 80(%rsp)
    movdqu %xmm2, 96(%rsp)
    movdqu %xmm3, 112(%rsp)
    movdqu %xmm4, 128(%rsp)
    movdqu %xmm5, 144(%rsp)
    movdqu %xmm6, 160(%rsp)
    movdqu %xmm7, 176(%rsp)
.endm

.macro RESTORE_ARGS_AND_JUMP
    mov %rax, %r11
    mov 0(%rsp), %rdi
    mov 8(%rsp), %rsi
    mov 16(%rsp), %rdx
    mov 24(%rsp), %rcx
    mov 32(%rsp), %r8
    mov 40(%rsp), %r9
    mov 48(%rsp), %rax
    movdqu 64(%rsp), %xmm0
    movdqu 80(%rsp), %xmm1
    movdqu 96(%rsp), %xmm2
    movdqu 112(%rsp), %xmm3
    movdqu 128(%rsp), %xmm4
    movdqu 144(%rsp), %xmm5
    movdqu 160(%rsp), %xmm6
    movdqu 176(%rsp), %xmm7
    leave
    jmp *%r11
.endm

/* restaura os argumentos sem saltar (as variantes objc_msgLookup* devolvem o IMP em r11) */
.macro RESTORE_ARGS
    mov 0(%rsp), %rdi
    mov 8(%rsp), %rsi
    mov 16(%rsp), %rdx
    mov 24(%rsp), %rcx
    mov 32(%rsp), %r8
    mov 40(%rsp), %r9
    mov 48(%rsp), %rax
    movdqu 64(%rsp), %xmm0
    movdqu 80(%rsp), %xmm1
    movdqu 96(%rsp), %xmm2
    movdqu 112(%rsp), %xmm3
    movdqu 128(%rsp), %xmm4
    movdqu 144(%rsp), %xmm5
    movdqu 160(%rsp), %xmm6
    movdqu 176(%rsp), %xmm7
    leave
.endm

/* id objc_msgSend(id self, SEL op, ...)
 * _debug: as variantes "com verificações" da Apple; o despacho do mOS já é o lento em C, então são o mesmo código.
 * _noarg: o objc_msgSend para mensagens sem argumentos (o mesmo despacho). */
    .globl objc_msgSend
    .globl objc_msgSend_fpret
    .globl objc_msgSend_fp2ret
    .globl objc_msgSend_debug
    .globl objc_msgSend_fpret_debug
    .globl objc_msgSend_fp2ret_debug
    .globl objc_msgSend_noarg
objc_msgSend:
objc_msgSend_fpret:
objc_msgSend_fp2ret:
objc_msgSend_debug:
objc_msgSend_fpret_debug:
objc_msgSend_fp2ret_debug:
objc_msgSend_noarg:
    test %rdi, %rdi
    je 1f
    SAVE_ARGS
    mov (%rdi), %rdi            /* isa */
    call cx_msg_lookup          /* (cls, sel) */
    RESTORE_ARGS_AND_JUMP
1:  xor %eax, %eax
    xor %edx, %edx
    pxor %xmm0, %xmm0
    pxor %xmm1, %xmm1
    ret

/* void objc_msgSend_stret(void *ret, id self, SEL op, ...) */
    .globl objc_msgSend_stret
    .globl objc_msgSend_stret_debug
objc_msgSend_stret:
objc_msgSend_stret_debug:
    test %rsi, %rsi
    je 2f
    SAVE_ARGS
    mov (%rsi), %rdi
    mov %rdx, %rsi
    call cx_msg_lookup_stret
    RESTORE_ARGS_AND_JUMP
2:  mov %rdi, %rax
    ret

/* id objc_msgSendSuper2(struct objc_super *sup, SEL op, ...): sup = {receiver, classe atual} */
    .globl objc_msgSendSuper2
    .globl objc_msgSendSuper2_debug
objc_msgSendSuper2:
objc_msgSendSuper2_debug:
    SAVE_ARGS
    mov 8(%rdi), %rdi           /* classe atual */
    mov 8(%rdi), %rdi           /* ... sua superclasse */
    call cx_msg_lookup
    mov 0(%rsp), %r10
    mov (%r10), %r10            /* receiver */
    mov %r10, 0(%rsp)
    RESTORE_ARGS_AND_JUMP

/* id objc_msgSendSuper(struct objc_super *sup, SEL op, ...): sup = {receiver, superclasse} */
    .globl objc_msgSendSuper
objc_msgSendSuper:
    SAVE_ARGS
    mov 8(%rdi), %rdi
    call cx_msg_lookup
    mov 0(%rsp), %r10
    mov (%r10), %r10
    mov %r10, 0(%rsp)
    RESTORE_ARGS_AND_JUMP

/* void objc_msgSendSuper2_stret(void *ret, struct objc_super *sup, SEL op, ...) */
    .globl objc_msgSendSuper2_stret
    .globl objc_msgSendSuper2_stret_debug
objc_msgSendSuper2_stret:
objc_msgSendSuper2_stret_debug:
    SAVE_ARGS
    mov 8(%rsi), %rdi
    mov 8(%rdi), %rdi
    mov %rdx, %rsi
    call cx_msg_lookup_stret
    mov 8(%rsp), %r10
    mov (%r10), %r10
    mov %r10, 8(%rsp)
    RESTORE_ARGS_AND_JUMP

    .globl objc_msgSendSuper_stret
objc_msgSendSuper_stret:
    SAVE_ARGS
    mov 8(%rsi), %rdi
    mov %rdx, %rsi
    call cx_msg_lookup_stret
    mov 8(%rsp), %r10
    mov (%r10), %r10
    mov %r10, 8(%rsp)
    RESTORE_ARGS_AND_JUMP

/* ---------------------------------------------------------------- objc_msgLookup*
 * Como na Apple (x86_64): buscam o IMP sem chamá-lo, devolvem-no em r11 e deixam os argumentos intactos (quem chama
 * faz `call *%r11`). Receptor nil: r11 aponta para um IMP que zera os retornos. */
    .globl objc_msgLookup
    .globl objc_msgLookup_fpret
    .globl objc_msgLookup_fp2ret
objc_msgLookup:
objc_msgLookup_fpret:
objc_msgLookup_fp2ret:
    test %rdi, %rdi
    je 3f
    SAVE_ARGS
    mov (%rdi), %rdi
    call cx_msg_lookup
    mov %rax, %r11
    RESTORE_ARGS
    ret
3:  lea cx_objc_msgnil(%rip), %r11
    ret

/* objc_msgLookup_stret(void *ret, id self, SEL op, ...) */
    .globl objc_msgLookup_stret
objc_msgLookup_stret:
    test %rsi, %rsi
    je 4f
    SAVE_ARGS
    mov (%rsi), %rdi
    mov %rdx, %rsi
    call cx_msg_lookup_stret
    mov %rax, %r11
    RESTORE_ARGS
    ret
4:  lea cx_objc_msgnil_stret(%rip), %r11
    ret

/* objc_msgLookupSuper2(struct objc_super *sup, SEL op, ...): IMP da superclasse da classe atual em r11 e rdi = receptor */
    .globl objc_msgLookupSuper2
objc_msgLookupSuper2:
    SAVE_ARGS
    mov 8(%rdi), %rdi
    mov 8(%rdi), %rdi
    call cx_msg_lookup
    mov %rax, %r11
    mov 0(%rsp), %r10
    mov (%r10), %r10
    mov %r10, 0(%rsp)
    RESTORE_ARGS
    ret

/* objc_msgLookupSuper2_stret(void *ret, struct objc_super *sup, SEL op, ...): rsi = receptor */
    .globl objc_msgLookupSuper2_stret
objc_msgLookupSuper2_stret:
    SAVE_ARGS
    mov 8(%rsi), %rdi
    mov 8(%rdi), %rdi
    mov %rdx, %rsi
    call cx_msg_lookup_stret
    mov %rax, %r11
    mov 8(%rsp), %r10
    mov (%r10), %r10
    mov %r10, 8(%rsp)
    RESTORE_ARGS
    ret

/* IMPs do receptor nil das buscas acima */
cx_objc_msgnil:
    xor %eax, %eax
    xor %edx, %edx
    pxor %xmm0, %xmm0
    pxor %xmm1, %xmm1
    ret
cx_objc_msgnil_stret:
    mov %rdi, %rax
    ret

/* ---------------------------------------------------------------- *_fixup (mensagens por message_ref_t)
 * O código antigo chama `call *(ref)` com ref = {IMP, SEL-nome} no lugar do SEL. A correção (objc_spi.c) torna o
 * seletor único, grava no ref o objc_msgSend* certo (as próximas chamadas vão direto) e devolve o SEL, que entra no
 * lugar do ref antes de seguir para o envio normal. */
.macro FIXUP slot, kind, alvo
    SAVE_ARGS
    mov \slot(%rsp), %rdi
    mov $\kind, %esi
    call cx_objc_fixup_msgref
    mov %rax, \slot(%rsp)
    lea \alvo(%rip), %rax
    RESTORE_ARGS_AND_JUMP
.endm
    .globl objc_msgSend_fixup
objc_msgSend_fixup:
    FIXUP 8, 0, objc_msgSend
    .globl objc_msgSend_fpret_fixup
objc_msgSend_fpret_fixup:
    FIXUP 8, 1, objc_msgSend_fpret
    .globl objc_msgSend_fp2ret_fixup
objc_msgSend_fp2ret_fixup:
    FIXUP 8, 2, objc_msgSend_fp2ret
    .globl objc_msgSend_stret_fixup
objc_msgSend_stret_fixup:
    FIXUP 16, 3, objc_msgSend_stret
    .globl objc_msgSendSuper2_fixup
objc_msgSendSuper2_fixup:
    FIXUP 8, 4, objc_msgSendSuper2
    .globl objc_msgSendSuper2_stret_fixup
objc_msgSendSuper2_stret_fixup:
    FIXUP 16, 5, objc_msgSendSuper2_stret

/* ---------------------------------------------------------------- method_invoke
 * id method_invoke(id receiver, Method m, ...): troca o Method pelo seletor dele e salta para o IMP
 * (cx_meth_t = {sel, imp, types}). A versão _stret tem o ponteiro de retorno antes. */
    .globl method_invoke
method_invoke:
    mov 8(%rsi), %r11
    mov 0(%rsi), %rsi
    jmp *%r11
    .globl method_invoke_stret
method_invoke_stret:
    mov 8(%rdx), %r11
    mov 0(%rdx), %rdx
    jmp *%r11

/* objc_absolute_packed_isa_class_mask: símbolo absoluto cujo ENDEREÇO é a máscara do isa (o runtime Swift lê
 * &objc_absolute_packed_isa_class_mask). O isa do mOS é ponteiro cru: a máscara é a de ponteiros de usuário,
 * a mesma de objc_debug_isa_class_mask (objc.c) e a SWIFT_ISA_MASK do x86_64. */
    .globl objc_absolute_packed_isa_class_mask
    .set objc_absolute_packed_isa_class_mask, 0x00007ffffffffff8
