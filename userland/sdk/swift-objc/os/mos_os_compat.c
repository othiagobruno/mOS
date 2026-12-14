// mOS — a parte em C do libswiftos: o que o .tbd do SDK lista e o Swift do overlay não gera.
//
// 1) _swift_os_log, _swift_os_log_return_address, _swift_os_signpost e _swift_os_signpost_with_format: o caminho do
//    os_log(_:dso:log:type:_:) e do os_signpost(...) com StaticString e CVarArg (a API do macOS 10.14), que o código
//    inline de binários antigos chama com um va_list. Aqui o formato é expandido (sem os {public}/{private} do os_log,
//    que o vsnprintf não conhece) e vai ao log unificado como uma string pública, pelo _os_log_impl e pelo
//    _os_signpost_emit_with_name_impl do libSystem (userland/libsystem/oslog.c).
// 2) A entrada "inicializadora" (fc) dos inits de conveniência OSLog.init(subsystem:category:), WorkGroup.init?(port:name:)
//    e WorkGroupParallel.init?(name:): o swiftc 6 só emite a
//    alocadora (fC); a fc solta o objeto recebido em r13 (x20 no arm64) e segue para a fC (mesmo esquema do
//    Dispatch/mos_dispatch_compat.c).
//
// Ligado no libswiftos por tools/build-libswift-real.sh. x86_64 e arm64.

#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

int vsnprintf(char *b, size_t n, const char *fmt, va_list ap);
int os_log_type_enabled(void *log, uint8_t type);
_Bool os_signpost_enabled(void *log);
void _os_log_impl(void *dso, void *log, uint8_t type, const char *format, uint8_t *buf, uint32_t size);
void _os_signpost_emit_with_name_impl(void *dso, void *log, uint8_t type, uint64_t spid, const char *name,
                                      const char *format, uint8_t *buf, uint32_t size);

#define FMT_MAX 1024

/* tira os decoradores do os_log ("%{public}s" -> "%s", "%{private,mask.hash}@" -> "%@") e troca o %@ (objeto, que o
 * vsnprintf daqui não conhece) por %p */
static void strip_decorators(const char *in, char *out, size_t cap) {
    size_t o = 0;
    for (size_t i = 0; in[i] && o + 2 < cap; i++) {
        out[o++] = in[i];
        if (in[i] != '%') continue;
        if (in[i + 1] == '%') { out[o++] = '%'; i++; continue; }
        if (in[i + 1] == '{') {
            size_t j = i + 2;
            while (in[j] && in[j] != '}') j++;
            if (in[j] == '}') i = j;
        }
        /* copia flags, largura, precisão e tamanho até o especificador de conversão */
        while (in[i + 1] && o + 2 < cap) {
            char c = in[i + 1];
            if (c == '@') { out[o++] = 'p'; i++; break; }
            out[o++] = c;
            i++;
            if ((c >= 'a' && c <= 'z' && c != 'h' && c != 'l' && c != 'j' && c != 'z' && c != 't' && c != 'q') ||
                (c >= 'A' && c <= 'Z' && c != 'L'))
                break;
        }
    }
    out[o] = 0;
}

/* o buffer de um argumento: preâmbulo 2 (tem argumento não escalar), 1 argumento, descritor 0x22 (string pública),
 * 8 bytes de ponteiro */
static void one_string_buffer(uint8_t buf[12], const char *text) {
    buf[0] = 2; buf[1] = 1; buf[2] = 0x22; buf[3] = 8;
    uintptr_t p = (uintptr_t)text;
    for (int i = 0; i < 8; i++) buf[4 + i] = (uint8_t)(p >> (8 * i));
}

__attribute__((visibility("default"), noinline))
void *_swift_os_log_return_address(void) { return __builtin_return_address(1); }

__attribute__((visibility("default")))
void _swift_os_log(const void *dso, const void *ra, void *h, uint8_t type, const char *fmt, va_list args) {
    (void)ra;
    if (!h || !fmt || !os_log_type_enabled(h, type)) return;
    char f[FMT_MAX], text[FMT_MAX];
    strip_decorators(fmt, f, sizeof f);
    va_list ap;
    va_copy(ap, args);
    vsnprintf(text, sizeof text, f, ap);
    va_end(ap);
    uint8_t buf[12];
    one_string_buffer(buf, text);
    _os_log_impl((void *)dso, h, type, "%{public}s", buf, sizeof buf);
}

__attribute__((visibility("default")))
void _swift_os_signpost_with_format(const void *dso, const void *ra, void *h, uint8_t spty, const char *spnm,
                                    uint64_t spid, const char *fmt, va_list args) {
    (void)ra;
    if (!h || !spnm || !os_signpost_enabled(h)) return;
    char text[FMT_MAX];
    text[0] = 0;
    if (fmt) {
        char f[FMT_MAX];
        strip_decorators(fmt, f, sizeof f);
        va_list ap;
        va_copy(ap, args);
        vsnprintf(text, sizeof text, f, ap);
        va_end(ap);
    }
    uint8_t buf[12];
    one_string_buffer(buf, text);
    _os_signpost_emit_with_name_impl((void *)dso, h, spty, spid, spnm, "%{public}s", buf, sizeof buf);
}

__attribute__((visibility("default")))
void _swift_os_signpost(const void *dso, const void *ra, void *h, uint8_t spty, const char *spnm, uint64_t spid) {
    (void)ra;
    if (!h || !spnm || !os_signpost_enabled(h)) return;
    uint8_t buf[12];
    one_string_buffer(buf, "");
    _os_signpost_emit_with_name_impl((void *)dso, h, spty, spid, spnm, "%{public}s", buf, sizeof buf);
}

/* ---- entradas fc dos inits de conveniência (OSLog, WorkGroup, WorkGroupParallel) */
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
#error "arquitetura sem os thunks fc do os"
#endif

FC("$sSo9OS_os_logC0B0E9subsystem8categoryABSS_SStcf")
FC("$sSo9OS_os_logC0B0E9subsystem8categoryABSS_AbCE8CategoryVtcf")
FC("$sSo15OS_os_workgroupC0B0E4port4nameABSgs6UInt32V_SSSgtcf")
FC("$sSo24OS_os_workgroup_parallelC0B0E4nameABSgSSSg_tcf")
