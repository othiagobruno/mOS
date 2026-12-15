/*
 * mOS — teste de host do notify(3) do libSystem (userland/libsystem/svcclient.c) contra um notifyd falso dentro do
 * mach_msg: register_plain, peek, simple_post, set_options, get_event, dump_status e monitor_file.
 *
 *   gcc -O1 -w -DMOS_LIBSYS_SYSCALL -Iuserland/libsystem -c userland/libsystem/svcclient.c -o /tmp/svc_ls.o
 *   gcc -O1 -Wall -pthread tools/notify_host.c /tmp/svc_ls.o -o /tmp/notify_host && /tmp/notify_host
 */
#include <stdio.h>
#include <string.h>
#include <stdlib.h>
#include <stdint.h>
#include <unistd.h>
#include <fcntl.h>
#include <sys/stat.h>
#include <pthread.h>
#ifndef __APPLE__
/* runtime de blocos: no macOS vem da libSystem do host; no Linux o teste não registra bloco, então basta o par mínimo */
void *_Block_copy(const void *b) { return (void *)b; }
void _Block_release(const void *b) { (void)b; }
#endif
#define MOS_SSIZE_T_DEFINED
#define MOS_OFF_T_DEFINED
#include "../kernel/include/syscall.h"
#include "../userland/svcproto.h"

static int ok, bad;
#define CHECK(c, ...) do { if (c) ok++; else { bad++; printf("FALHA %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)

/* ---- notifyd falso: geração por nome */
static struct { char name[64]; unsigned gen; } names[16];
static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
static unsigned *gen_of(const char *n) {
    for (int i = 0; i < 16; i++) if (names[i].name[0] && !strcmp(names[i].name, n)) return &names[i].gen;
    for (int i = 0; i < 16; i++) if (!names[i].name[0]) { snprintf(names[i].name, sizeof names[i].name, "%s", n); return &names[i].gen; }
    return 0;
}

typedef struct { unsigned bits, size, remote, local, voucher, id; } mhdr_t;
unsigned bootstrap_port = 1;
int bootstrap_look_up(unsigned bp, const char *name, unsigned *port) { (void)bp; *port = strcmp(name, NOTIFYD_SERVICE) ? 0 : 7; return *port ? 0 : 1; }
int mach_port_allocate(unsigned t, int r, unsigned *n) { (void)t; (void)r; static unsigned next = 100; *n = next++; return 0; }
int mach_port_mod_refs(unsigned t, unsigned n, int r, int d) { (void)t; (void)n; (void)r; (void)d; return 0; }
int mach_port_deallocate(unsigned t, unsigned n) { (void)t; (void)n; return 0; }
int mach_msg(void *msg, int opt, unsigned ssz, unsigned rsz, unsigned rn, unsigned to, unsigned nt) {
    (void)ssz; (void)rsz; (void)rn; (void)to; (void)nt;
    mhdr_t *h = msg;
    if (!(opt & 1)) { usleep(1000); return 0x10004003; }     /* só recepção (thread de avisos): nada chega */
    if (h->remote != 7) return 0x10000003;
    unsigned hdr = sizeof(mhdr_t) + ((h->bits & 0x80000000u) ? 16 : 0);
    svc_body_t *b = (svc_body_t *)((char *)msg + hdr);
    const char *name = (const char *)(b + 1);
    unsigned a = 0;
    pthread_mutex_lock(&mu);
    unsigned *g = b->n1 ? gen_of(name) : 0;
    if (b->op == NT_POST && g) (*g)++;
    if (b->op == NT_GENERATION && g) a = *g;
    pthread_mutex_unlock(&mu);
    h->size = sizeof(mhdr_t) + sizeof(svc_body_t);
    svc_body_t *r = (svc_body_t *)((char *)msg + sizeof(mhdr_t));
    memset(r, 0, sizeof *r);
    r->op = 0;
    r->a = a;
    return 0;
}
void dispatch_async_f(void *q, void *c, void (*fn)(void *)) { (void)q; fn(c); }
void *dispatch_get_global_queue(long p, unsigned long f) { (void)p; (void)f; return 0; }
const char *cx_path(const char *in, char *out, size_t cap) { snprintf(out, cap, "%s", in); return out; }
long cx_syscall(long n, long a, long b, long c, long d, long e) {
    (void)c; (void)d; (void)e;
    if (n != SYS_STAT) return -38;
    struct stat st;
    if (stat((const char *)a, &st) != 0) return -2;
    mos_stat_t *m = (mos_stat_t *)b;
    memset(m, 0, sizeof *m);
    m->size = (unsigned long long)st.st_size;
    m->mtime = st.st_mtime;
    m->mode = st.st_mode & 07777;
    return 0;
}

uint32_t notify_post(const char *name);
uint32_t notify_register_plain(const char *name, int *token);
uint32_t notify_register_check(const char *name, int *token);
uint32_t notify_check(int token, int *changed);
uint32_t notify_peek(int token, uint32_t *val);
uint32_t notify_simple_post(const char *name);
void notify_set_options(uint32_t opts);
uint32_t notify_get_event(int token, int *ev, char *buf, int *len);
uint32_t notify_dump_status(const char *path);
uint32_t notify_monitor_file(int token, const char *path, int flags);
uint32_t notify_cancel(int token);
uint32_t notify_suspend_pid(int pid);

static unsigned gen_now(const char *n) { pthread_mutex_lock(&mu); unsigned v = *gen_of(n); pthread_mutex_unlock(&mu); return v; }

int main(void) {
    int t = 0, ch = -1;
    uint32_t v = 99;
    CHECK(notify_register_plain("com.teste.plain", &t) == 0 && t > 0, "register_plain");
    CHECK(notify_peek(t, &v) == 0 && v == 0, "peek sem post: %u", v);
    CHECK(notify_post("com.teste.plain") == 0 && notify_simple_post("com.teste.plain") == 0, "post e simple_post");
    CHECK(notify_peek(t, &v) == 0 && v == 2, "peek vê duas gerações: %u", v);
    CHECK(notify_check(t, &ch) == 0 && ch == 1, "check no plain");
    CHECK(notify_check(t, &ch) == 0 && ch == 0, "check sem novidade");
    CHECK(notify_peek(t, &v) == 0 && v == 2, "peek não mexe no visto");
    CHECK(notify_peek(9999, &v) == 2, "token inválido");
    notify_set_options(0x1);
    int ev = 5, len = 5;
    CHECK(notify_get_event(t, &ev, 0, &len) == 0 && ev == 0 && len == 0, "get_event");
    CHECK(notify_suspend_pid(42) == 0, "suspend_pid");

    char dir[] = "/tmp/notify_hostXXXXXX";
    CHECK(mkdtemp(dir) != 0, "mkdtemp");
    char f[256], dump[256];
    snprintf(f, sizeof f, "%s/vigiado", dir);
    snprintf(dump, sizeof dump, "%s/dump", dir);

    int m = 0;
    CHECK(notify_register_check("com.teste.arquivo", &m) == 0, "register_check");
    CHECK(notify_monitor_file(m, f, 0) == 0, "monitor_file");
    CHECK(notify_monitor_file(9999, f, 0) == 2, "monitor em token inválido");
    usleep(600000);
    CHECK(gen_now("com.teste.arquivo") == 0, "sem mudança, sem post");
    int fd = open(f, O_WRONLY | O_CREAT | O_TRUNC, 0644);
    CHECK(fd >= 0 && write(fd, "abc", 3) == 3, "cria o arquivo");
    close(fd);
    usleep(700000);
    CHECK(gen_now("com.teste.arquivo") == 1, "criação vira post: %u", gen_now("com.teste.arquivo"));
    fd = open(f, O_WRONLY | O_APPEND);
    CHECK(fd >= 0 && write(fd, "defg", 4) == 4, "acrescenta");
    close(fd);
    usleep(700000);
    CHECK(gen_now("com.teste.arquivo") == 2, "tamanho novo vira post: %u", gen_now("com.teste.arquivo"));
    CHECK(notify_check(m, &ch) == 0 && ch == 1, "o check do token vê a mudança");
    unlink(f);
    usleep(700000);
    CHECK(gen_now("com.teste.arquivo") == 3, "remoção vira post: %u", gen_now("com.teste.arquivo"));

#ifndef __APPLE__
    /* o svcclient.c abre com as flags do macOS (0x601 = O_WRONLY|O_CREAT|O_TRUNC lá); na glibc 0x601 não tem O_CREAT */
    close(open(dump, O_WRONLY | O_CREAT | O_TRUNC, 0644));
#endif
    CHECK(notify_dump_status(dump) == 0, "dump_status");
    char buf[1024] = { 0 };
    fd = open(dump, O_RDONLY);
    long n = fd >= 0 ? read(fd, buf, sizeof buf - 1) : -1;
    close(fd);
    CHECK(n > 0 && strstr(buf, "plain\tcom.teste.plain") && strstr(buf, "check\tcom.teste.arquivo\t"), "conteúdo do dump: %s", buf);
    CHECK(notify_cancel(m) == 0, "cancel");
    fd = open(f, O_WRONLY | O_CREAT, 0644);
    close(fd);
    usleep(700000);
    CHECK(gen_now("com.teste.arquivo") == 3, "cancelado: o monitor para");
    unlink(f);
    unlink(dump);
    rmdir(dir);

    printf("notify_host: %d ok, %d falha(s)\n", ok, bad);
    return bad != 0;
}
