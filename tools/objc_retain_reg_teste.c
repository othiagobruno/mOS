/* Teste das entradas por registrador do libobjc arm64 (objc_retain_xN/objc_release_xN, userland/libsystem/objc_retain_reg_arm64.S).
 * Compilar: xcrun clang -w -target arm64-apple-macos14 -O1 -framework Foundation -lobjc tools/objc_retain_reg_teste.c -o rr
 * Roda igual no macOS (referência) e no mOS como processo arm64 (num .app, a saída vai para o serial). */
#include <stdio.h>
#include <objc/runtime.h>
#include <objc/message.h>
typedef void *obj_t;
extern long CFGetRetainCount(const void *);
/* põe o objeto no registrador e chama a entrada por registrador do libobjc, como o código da Apple faz; x0 volta com o objeto */
#define CHAMA(nome, reg, ...) static obj_t nome(obj_t o) { obj_t r; __asm__ volatile("mov " reg ", %1\n\tbl _" #nome "\n\tmov %0, x0" \
    : "=r"(r) : "r"(o) : "x0","x1","x2","x3","x4","x5","x6","x7","x8","x9","x10","x11","x12","x13","x14","x15","x16","x17", \
      "x30","memory" __VA_ARGS__); return r; }
CHAMA(objc_retain_x19, "x19", ,"x19") CHAMA(objc_release_x19, "x19", ,"x19")
CHAMA(objc_retain_x8, "x8") CHAMA(objc_release_x8, "x8")
CHAMA(objc_retain_x21, "x21", ,"x21") CHAMA(objc_release_x21, "x21", ,"x21")
CHAMA(objc_retain_x0, "x0") CHAMA(objc_release_x0, "x0")
static int ok = 0, total = 0;
static void conf(int c, const char *m) { total++; if (c) ok++; printf("  %s %s\n", c ? "ok  " : "FALHA", m); }
int main(void) {
    obj_t o = ((obj_t (*)(obj_t, SEL))objc_msgSend)((obj_t)objc_getClass("NSObject"), sel_registerName("new"));
    long c0 = CFGetRetainCount(o);
    conf(objc_retain_x19(o) == o, "objc_retain_x19 devolve o objeto em x0");
    conf(CFGetRetainCount(o) == c0 + 1, "objc_retain_x19 soma 1 na contagem");
    objc_retain_x8(o); objc_retain_x21(o); objc_retain_x0(o);
    conf(CFGetRetainCount(o) == c0 + 4, "objc_retain_x8, _x21 e _x0 somam 3");
    objc_release_x19(o); objc_release_x8(o); objc_release_x21(o); objc_release_x0(o);
    conf(CFGetRetainCount(o) == c0, "objc_release_x19, _x8, _x21 e _x0 tiram 4");
    printf("objc-retain-reg: %d/%d ok\n", ok, total);
    return ok == total ? 0 : 1;
}
