// mOS — nomes do libswiftDispatch do SDK que o compilador Swift de hoje não gera a partir do overlay
// (userland/sdk/swift-objc/Dispatch) e que binários feitos com compiladores antigos ainda importam.
//
// 1) A entrada "inicializadora" (fc) dos init de conveniência do overlay em classes ObjC (DispatchQueue,
//    DispatchIO...). O swiftc 6 só emite a alocadora (fC) e um cliente novo só chama a fC; um cliente antigo, ao
//    delegar self.init(...) numa extensão dele, chamava a fc com o objeto já alocado em r13 (swiftself). Init de
//    conveniência de classe ObjC pode trocar self: a fc solta o objeto recebido (+1) e segue para a fC com os
//    mesmos argumentos (rdi..r9 e a pilha intactos; nenhum destes init leva ponto flutuante), que cria o objeto
//    novo e o devolve em rax. A fC destes init não usa o r13 (o metatipo): cria pelo dispatch_*_create.
// 2) DispatchSource.makeExclavesNotificationSource: o mOS não tem exclaves (o tipo de source deles é vazio no
//    dispatch_source.c). O retorno não é opcional, então em vez de nulo vem um source DATA_OR que nunca dispara:
//    nenhuma notificação de exclave chega, que é o que acontece numa máquina sem exclaves.
//
// Ligado no libswiftDispatch por tools/build-libswift-real.sh. x86_64 e arm64.

#include <stdint.h>

#if defined(__x86_64__)
#define FC(nome) \
    __asm__(".text\n.globl \"_" nome "c\"\n.p2align 4\n\"_" nome "c\":\n" \
            "pushq %rdi\npushq %rsi\npushq %rdx\npushq %rcx\npushq %r8\npushq %r9\nsubq $8, %rsp\n" \
            "movq %r13, %rdi\ncallq _objc_release\n" \
            "addq $8, %rsp\npopq %r9\npopq %r8\npopq %rcx\npopq %rdx\npopq %rsi\npopq %rdi\n" \
            "jmp \"_" nome "C\"\n");
#elif defined(__aarch64__)
#define FC(nome) \
    __asm__(".text\n.globl \"_" nome "c\"\n.p2align 2\n\"_" nome "c\":\n" \
            "stp x29, x30, [sp, #-96]!\nmov x29, sp\nstp x0, x1, [sp, #16]\nstp x2, x3, [sp, #32]\n" \
            "stp x4, x5, [sp, #48]\nstp x6, x7, [sp, #64]\nstr x8, [sp, #80]\n" \
            "mov x0, x20\nbl _objc_release\n" \
            "ldp x0, x1, [sp, #16]\nldp x2, x3, [sp, #32]\nldp x4, x5, [sp, #48]\nldp x6, x7, [sp, #64]\n" \
            "ldr x8, [sp, #80]\nldp x29, x30, [sp], #96\n" \
            "b \"_" nome "C\"\n");
#else
#error "arquitetura sem os thunks fc do Dispatch"
#endif

FC("$sSo14OS_dispatch_ioC8DispatchE4type0C05queue14cleanupHandlerA2bCE10StreamTypeO_ABSo0a1_b1_F0Cys5Int32Vctcf")
FC("$sSo14OS_dispatch_ioC8DispatchE4type14fileDescriptor5queue14cleanupHandlerA2bCE10StreamTypeO_s5Int32VSo0a1_b1_H0CyAKctcf")
FC("$sSo14OS_dispatch_ioC8DispatchE4type4path5oflag4mode5queue14cleanupHandlerA2bCE10StreamTypeO_SPys4Int8VGs5Int32Vs6UInt16VSo0a1_b1_I0CyAPctcf")
FC("$sSo14OS_dispatch_ioC8DispatchE4type4path5oflag4mode5queue14cleanupHandlerABSgAbCE10StreamTypeO_SPys4Int8VGs5Int32Vs6UInt16VSo0a1_b1_I0CyAQctcf")
FC("$sSo17OS_dispatch_queueC8DispatchE5label3qos10attributes20autoreleaseFrequency6targetABSS_AC0D3QoSVAbCE10AttributesVAbCE011AutoreleaseI0OABSgtcf")
FC("$sSo20OS_dispatch_workloopC8DispatchE5label10attributes20autoreleaseFrequency11osWorkgroupABSS_AbCE10AttributesVSo0a1_B6_queueCACE011AutoreleaseH0OSo0a1_I10_workgroupCSgtcf")
FC("$sSo24OS_dispatch_queue_serialC8DispatchE5label3qos10attributes20autoreleaseFrequency6targetABSS_AC0E3QoSVAbCE10AttributesVSo0a1_b1_C0CACE011AutoreleaseJ0OANSgtcf")
FC("$sSo28OS_dispatch_queue_concurrentC8DispatchE5label3qos10attributes20autoreleaseFrequency6targetABSS_AC0E3QoSVAbCE10AttributesVSo0a1_b1_C0CACE011AutoreleaseJ0OANSgtcf")

extern const void _dispatch_source_type_data_or;
void *dispatch_source_create(const void *type, uintptr_t handle, uintptr_t mask, void *queue);

/* static func: o metatipo vem no registrador de self e não é usado; identifier, eventMask e queue nos de C */
void *mos_exclaves_notification_source(uintptr_t identifier, uint32_t event_mask, void *queue)
    __asm__("_$sSo18OS_dispatch_sourceC8DispatchE30makeExclavesNotificationSource10identifier9eventMask5queueSo0a1_b1_C22_exclaves_notification_pSu_s6UInt32VSo0a1_b1_L0CSgtFZ");
void *mos_exclaves_notification_source(uintptr_t identifier, uint32_t event_mask, void *queue) {
    (void)identifier; (void)event_mask;
    return dispatch_source_create(&_dispatch_source_type_data_or, 0, 0, queue);
}
