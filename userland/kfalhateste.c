/* mOS — falha do kernel dentro de uma syscall: só o processo que chamou morre (arch/cpu.c, sysguard).
 *
 * O filho pede ao kernel de teste (MOS_UNIT_TESTS ou MOS_TESTE_FALHA_KERNEL) que falhe no meio da syscall: um #GP
 * (endereço não canônico) e um #UD (ud2), em CPL 0. Antes isso era tela de pânico. Agora o filho é encerrado com
 * SIGKILL (código -9) e o pai segue: cria outro filho normal, que sai com 7.
 * Num kernel sem o gancho de teste a syscall não existe (-ENOSYS): o filho sai com 3 e o teste fica "pulado". */
#include "mos.h"

#define SYS_TESTE_FALHA 0x6B66616CULL

static void put_int(i64 v) {
    char b[24];
    int i = 23;
    int neg = v < 0;
    u64 u = neg ? (u64)-v : (u64)v;
    b[i] = 0;
    do { b[--i] = (char)('0' + u % 10); u /= 10; } while (u);
    if (neg) b[--i] = '-';
    puts(b + i);
}

static int falhas, pulados;

static void caso(const char *nome, const char *arg, int esperado) {
    int pid = spawn("kfalhateste", arg);
    if (pid <= 0) { puts("kfalhateste: FALHA spawn "); puts(nome); puts("\n"); falhas++; return; }
    int code = wait(pid);
    puts("kfalhateste: "); puts(nome); puts(" -> código "); put_int(code);
    if (code == 3 && esperado != 7) { puts(" (pulado: kernel sem o gancho de teste)\n"); pulados++; return; }
    if (code == esperado) { puts(" ok\n"); return; }
    puts(" FALHA (esperado "); put_int(esperado); puts(")\n");
    falhas++;
}

void _start(const char *arg) {
    if (arg && !strcmp(arg, "gp")) { sys3(SYS_TESTE_FALHA, 0, 0, 0); exit(3); }
    if (arg && !strcmp(arg, "ud")) { sys3(SYS_TESTE_FALHA + 1, 0, 0, 0); exit(3); }
    if (arg && !strcmp(arg, "ok")) exit(7);
    caso("#GP no kernel", "gp", -9);
    caso("#UD no kernel", "ud", -9);
    caso("#GP de novo", "gp", -9);
    caso("filho normal depois", "ok", 7);
    if (falhas) { puts("kfalhateste: "); put_int(falhas); puts(" FALHA(S)\n"); exit(1); }
    puts(pulados ? "kfalhateste: pulado (kernel sem MOS_TESTE_FALHA_KERNEL)\n" : "kfalhateste: TODOS OK\n");
    exit(0);
}
