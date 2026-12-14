/*
 * mOS libSystem arm64 — objc_retain_xN e objc_release_xN (libobjc.tbd do MacOSX.sdk, desde o 26): as entradas por
 * registrador que o compilador arm64 emite no lugar de "mov x0, xN; bl _objc_retain". Cada uma copia xN para x0 e
 * segue para o objc_retain/objc_release de C (objc.c), que devolve o objeto em x0. Os registradores preservados
 * (x19..x28) saem intactos pela convenção de chamada; os temporários (x0..x15) seguem a convenção comum.
 * Para x16..x18 e x29/x30 não há entrada no SDK. Só arm64: no x86_64 o arquivo sai vazio.
 */
#if defined(__aarch64__)
    .text
.macro RR reg
    .globl objc_retain_x\reg
    .type objc_retain_x\reg, %function
    .p2align 2
objc_retain_x\reg:
    mov x0, x\reg
    b objc_retain
    .size objc_retain_x\reg, . - objc_retain_x\reg
    .globl objc_release_x\reg
    .type objc_release_x\reg, %function
    .p2align 2
objc_release_x\reg:
    mov x0, x\reg
    b objc_release
    .size objc_release_x\reg, . - objc_release_x\reg
.endm
    RR 0
    RR 1
    RR 2
    RR 3
    RR 4
    RR 5
    RR 6
    RR 7
    RR 8
    RR 9
    RR 10
    RR 11
    RR 12
    RR 13
    RR 14
    RR 15
    RR 19
    RR 20
    RR 21
    RR 22
    RR 23
    RR 24
    RR 25
    RR 26
    RR 27
    RR 28
#endif
