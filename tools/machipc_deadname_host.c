/*
 * mOS — teste de host do aviso de nome morto das portas Mach do kernel (kernel/proc/machipc.c), sem subir o kernel.
 * Inclui o machipc.c e troca o heap, o escalonador e a memória de usuário por versões do host (só o que os caminhos
 * daqui usam; o resto fica sem definição e o link deixa passar). Confere o que o XNU faz e o rzv
 * (userland/tests-swiftobjc/rendezvous) mediu no macOS: o aviso MACH_NOTIFY_DEAD_NAME leva uma referência do nome,
 * então o remetente que tinha 1 envio fica com 2 referências de nome morto; o pedido feito sobre um nome já morto
 * avisa na hora e também soma uma. O ChannelMac do Chromium solta a do aviso e o ScopedMachSendRight a outra;
 * com uma só, o segundo mach_port_deallocate dava KERN_INVALID_NAME (15).
 *   macOS: gcc -O1 -w -DMOS_HOST_TEST -I kernel/include tools/machipc_deadname_host.c -Wl,-undefined,dynamic_lookup -o /tmp/mdn && /tmp/mdn
 *   Linux: idem com -Wl,--unresolved-symbols=ignore-all no lugar do -undefined (a linha do tools/build.sh)
 */
/* sem cabeçalhos do host antes: o kernel.h declara snprintf/memcpy à sua maneira */
#include "../kernel/proc/machipc.c"
int printf(const char *, ...);
void *malloc(unsigned long);
void *calloc(unsigned long, unsigned long);
void *realloc(void *, unsigned long);
void free(void *);

void *kmalloc(usize n) { return malloc(n ? n : 1); }
void *kcalloc(usize n, usize sz) { return calloc(n ? n : 1, sz ? sz : 1); }
void *krealloc(void *p, usize n) { return realloc(p, n); }
void kfree(void *p) { free(p); }
void kprintf(const char *fmt, ...) { (void)fmt; }
thread_t *sched_threads(void) { return NULL; }
u64 timer_ticks(void) { return 0; }

static int oks, falhas;
static void ok(int c, const char *o) { if (c) oks++; else { falhas++; printf("FALHA: %s\n", o); } }
static u64 a[8];
static u32 op(mspace_t *sp, u32 o, u64 a0, u64 a1, u64 a2, u64 a3, u64 a4) {
    for (int i = 0; i < 8; i++) a[i] = 0;
    a[0] = a0; a[1] = a1; a[2] = a2; a[3] = a3; a[4] = a4;
    return port_op(sp, o, a);
}
static u32 refs(mspace_t *sp, u32 nome, int right) { op(sp, MACH_OP_GET_REFS, nome, right, 0, 0, 0); return (u32)a[2]; }

int main(void) {
    static process_t pa, pb;
    pa.pid = 3; pb.pid = 7;
    mspace_t *A = sp_new(&pa), *B = sp_new(&pb);
    ok(A && B, "espaços");
    /* B tem a recepção; A ganha um envio (como o MOVE_SEND/RECEIVE do rendezvous deixa) */
    ok(op(B, MACH_OP_ALLOCATE, RIGHT_RECEIVE, 0, 0, 0, 0) == KERN_SUCCESS, "allocate em B");
    u32 rb = (u32)a[2];
    kport_t *p = ent_find(B, rb)->port;
    port_ref(p); p->srights++;
    u32 na = insert_recv_right(A, p, MT_MOVE_SEND);
    ok(na && refs(A, na, RIGHT_SEND) == 1, "A com 1 envio");
    /* A pede o aviso de nome morto numa porta de notificação própria */
    ok(op(A, MACH_OP_ALLOCATE, RIGHT_RECEIVE, 0, 0, 0, 0) == KERN_SUCCESS, "porta de notificação");
    u32 nn = (u32)a[2];
    ok(op(A, MACH_OP_NOTIFY, na, NOTE_DEAD_NAME, 0, nn, MT_MAKE_SEND_ONCE) == KERN_SUCCESS, "pedido de nome morto");
    kport_t *np = ent_find(A, nn)->port;
    ok(np->qn == 0, "sem aviso antes da morte");
    /* B solta a recepção: a porta morre */
    ok(op(B, MACH_OP_MOD_REFS, rb, RIGHT_RECEIVE, (u64)-1, 0, 0) == KERN_SUCCESS, "B solta a recepção");
    ok(np->qn == 1 && np->qh && rd32(np->qh->data, H_ID) == NOTE_DEAD_NAME, "aviso de nome morto na fila");
    ok(np->qh && rd32(np->qh->data, 24 + 8) == na, "not_port do aviso");
    op(A, MACH_OP_TYPE, na, 0, 0, 0, 0);
    ok(a[1] == T_DEAD, "nome vira morto");
    ok(refs(A, na, RIGHT_DEAD_NAME) == 2, "2 referências (envio + aviso)");
    /* pedido sobre o nome já morto: aviso na hora, mais uma referência */
    ok(op(A, MACH_OP_NOTIFY, na, NOTE_DEAD_NAME, 0, nn, MT_MAKE_SEND_ONCE) == KERN_SUCCESS, "pedido sobre nome morto");
    ok(np->qn == 2, "aviso na hora");
    ok(refs(A, na, RIGHT_DEAD_NAME) == 3, "3 referências");
    ok(op(A, MACH_OP_DEALLOCATE, na, 0, 0, 0, 0) == KERN_SUCCESS, "1º deallocate");
    ok(op(A, MACH_OP_DEALLOCATE, na, 0, 0, 0, 0) == KERN_SUCCESS, "2º deallocate");
    ok(op(A, MACH_OP_DEALLOCATE, na, 0, 0, 0, 0) == KERN_SUCCESS, "3º deallocate");
    ok(op(A, MACH_OP_DEALLOCATE, na, 0, 0, 0, 0) == KERN_INVALID_NAME, "4º deallocate: KERN_INVALID_NAME");
    /* sem pedido de aviso, o nome morto fica só com a referência do envio */
    ok(op(B, MACH_OP_ALLOCATE, RIGHT_RECEIVE, 0, 0, 0, 0) == KERN_SUCCESS, "allocate 2 em B");
    rb = (u32)a[2];
    p = ent_find(B, rb)->port;
    port_ref(p); p->srights++;
    na = insert_recv_right(A, p, MT_MOVE_SEND);
    op(B, MACH_OP_MOD_REFS, rb, RIGHT_RECEIVE, (u64)-1, 0, 0);
    ok(refs(A, na, RIGHT_DEAD_NAME) == 1, "sem pedido: 1 referência");
    ok(op(A, MACH_OP_DEALLOCATE, na, 0, 0, 0, 0) == KERN_SUCCESS && op(A, MACH_OP_DEALLOCATE, na, 0, 0, 0, 0) == KERN_INVALID_NAME,
       "sem pedido: um deallocate só");
    printf("machipc_deadname_host: %d verificações ok, %d falha(s)%s\n", oks, falhas, falhas ? " — REPROVADO" : "");
    return falhas != 0;
}
