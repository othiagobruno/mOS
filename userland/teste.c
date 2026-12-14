/* mOS — teste do modo usuário: syscalls, memória, arquivos, processos filhos, isolamento de falhas
 * e preempção. Rodado no boot quando a imagem é gerada com build.ps1 -Tests (marcador .autoteste). */
#include "mos.h"

static int fails;
#define CHECK(c, ...) do { if (c) print("  ok  " __VA_ARGS__); else { fails++; print("  FALHOU  " __VA_ARGS__); } print("\n"); } while (0)

static u64 fib(u64 n) { return n < 2 ? n : fib(n - 1) + fib(n - 2); }

static volatile int got_sig, got_segv;
static volatile u64 counters[2];
static void on_usr1(int sig) { got_sig = sig; }
static void on_segv(int sig) { got_segv = sig; exit(77); }        /* tratador que encerra com código próprio */
static int worker(void *arg) {
    int k = (int)(u64)arg;
    for (int i = 0; i < 200000; i++) counters[k]++;
    sleep_ms(20);
    return 100 + k;
}

void _start(const char *arg) {
    print("teste: pid %d, argumento \"%s\", %d núcleo(s)\n", (i64)getpid(), arg ? arg : "(nenhum)", (i64)cpus());

    /* memória: heap via brk, pilha funda (recursão) */
    u64 base = brk(0);
    CHECK(brk(base + (1 << 20)) == base + (1 << 20), "brk: +1 MiB");
    unsigned char *heap = (unsigned char *)base;
    for (int i = 0; i < (1 << 20); i++) heap[i] = (unsigned char)(i * 7);
    int good = 1;
    for (int i = 0; i < (1 << 20); i += 4093) if (heap[i] != (unsigned char)(i * 7)) good = 0;
    CHECK(good, "heap escrita e relida");
    CHECK(fib(24) == 46368, "recursão (fib 24 = %u)", fib(24));

    /* tempo e sono: o processo dorme sem ocupar a CPU */
    u64 t0 = time_ms();
    sleep_ms(100);
    u64 dt = time_ms() - t0;
    CHECK(dt >= 100 && dt < 400, "sleep 100 ms (dormiu %u ms)", dt);

    /* arquivos pelo VFS (e pela persistência) */
    static const char msg[] = "escrito por um processo em ring 3\n";
    CHECK(write_file("/tmp/proc-teste.txt", msg, sizeof msg - 1) == 0, "write_file /tmp/proc-teste.txt");
    char buf[128];
    i64 n = read_file("/tmp/proc-teste.txt", buf, sizeof buf);
    CHECK(n == (i64)sizeof msg - 1 && !memcmp(buf, msg, n), "read_file devolve o mesmo conteúdo (%d bytes)", n);
    CHECK(file_size("/nao/existe") == -MOS_ENOENT, "arquivo inexistente devolve -ENOENT");
    CHECK(read_file((const char *)0x1000, buf, 10) == -MOS_EFAULT, "ponteiro do kernel é recusado (-EFAULT)");

    /* descritores: open/write/lseek/read/fstat, append, pastas, readdir, rename, unlink */
    CHECK(mkdir("/tmp/dir-teste") == 0, "mkdir /tmp/dir-teste");
    int fd = open("/tmp/dir-teste/a.txt", MOS_O_RDWR | MOS_O_CREAT | MOS_O_TRUNC);
    CHECK(fd >= 3, "open O_CREAT (fd %d)", (i64)fd);
    CHECK(write(fd, "0123456789", 10) == 10, "write 10 bytes no arquivo");
    CHECK(lseek(fd, 3, MOS_SEEK_SET) == 3 && write(fd, "abc", 3) == 3, "lseek + sobrescrever no meio");
    CHECK(lseek(fd, 0, MOS_SEEK_SET) == 0 && read(fd, buf, sizeof buf) == 10 && !memcmp(buf, "012abc6789", 10), "reler: 012abc6789");
    mos_stat_t st;
    CHECK(fstat(fd, &st) == 0 && st.size == 10 && !st.is_dir, "fstat: 10 bytes");
    CHECK(close(fd) == 0 && close(fd) == -MOS_EBADF, "close (e fechar de novo dá -EBADF)");
    fd = open("/tmp/dir-teste/a.txt", MOS_O_WRONLY | MOS_O_APPEND);
    CHECK(fd >= 3 && write(fd, "XY", 2) == 2 && close(fd) == 0, "O_APPEND");
    CHECK(file_size("/tmp/dir-teste/a.txt") == 12, "tamanho após append = 12");
    CHECK(open("/tmp/nao-existe.txt", MOS_O_RDONLY) == -MOS_ENOENT, "open sem O_CREAT em arquivo inexistente");
    CHECK(rename("/tmp/dir-teste/a.txt", "/tmp/dir-teste/b.txt") == 0 && stat("/tmp/dir-teste/b.txt", &st) == 0, "rename");
    char name[64];
    CHECK(readdir("/tmp/dir-teste", 0, name, sizeof name) == 1 && !memcmp(name, "b.txt", 6) &&
          readdir("/tmp/dir-teste", 1, name, sizeof name) == 0, "readdir lista b.txt");
    CHECK(unlink("/tmp/dir-teste") == 0 && stat("/tmp/dir-teste", &st) == -MOS_ENOENT, "unlink da pasta (recursivo)");

    /* memória anônima */
    unsigned char *m = mmap(3 << 20);
    int mok = m != 0;
    for (int i = 0; mok && i < (3 << 20); i += 4096) { if (m[i]) mok = 0; m[i] = (unsigned char)i; }
    CHECK(mok && m[4096 * 7] == (unsigned char)(4096 * 7), "mmap 3 MiB zerada e gravável");
    CHECK(munmap(m, 3 << 20) == 0, "munmap");
    i64 now = unixtime();
    CHECK(now > 1700000000 && now < 4102444800, "unixtime plausível (%d)", now);

    /* threads no mesmo processo (memória compartilhada) */
    int t1 = thread_create(worker, (void *)0), t2 = thread_create(worker, (void *)1);
    int j1 = thread_join(t1), j2 = thread_join(t2);
    CHECK(t1 > 0 && t2 > 0 && j1 == 100 && j2 == 101 && counters[0] == 200000 && counters[1] == 200000,
          "2 threads no mesmo processo (join %d/%d, contadores %u/%u)", (i64)j1, (i64)j2, counters[0], counters[1]);
    CHECK(gettid() > 0 && thread_join(gettid()) < 0, "gettid e join de si mesmo recusado");

    /* fork com cópia na escrita: pai e filho escrevem na mesma variável sem se ver */
    static volatile u64 shared = 1234;
    heap[0] = 11;
    int fk = fork();
    if (fk == 0) {                                                  /* filho */
        int okc = shared == 1234 && heap[0] == 11;
        shared = 5555;
        heap[0] = 22;
        exit(okc && shared == 5555 && heap[0] == 22 ? 33 : 1);
    }
    int fc = wait(fk);
    CHECK(fk > 0 && fc == 33 && shared == 1234 && heap[0] == 11, "fork + COW (filho %d, pai manteve %u/%u)", (i64)fc, shared, (u64)heap[0]);

    /* memória sob demanda (b = 3) + fork: página tocada antes do fork é COW, a não tocada continua sob demanda nos dois */
    {
        volatile u64 *lz = (volatile u64 *)sys3(SYS_MMAP, 1 << 20, 3, 0);
        int lok = (i64)lz > 0;
        if (lok) lz[0] = 7;                                         /* página 0 tocada; a 128 (512 KiB) não */
        int lf = lok ? fork() : -1;
        if (lf == 0) {
            int okc = lz[0] == 7 && lz[65536] == 0;
            lz[0] = 8; lz[65536] = 9;
            exit(okc && lz[0] == 8 && lz[65536] == 9 ? 44 : 1);
        }
        int lc = lf > 0 ? wait(lf) : -1;
        CHECK(lok && lc == 44 && lz[0] == 7 && lz[65536] == 0, "mmap sob demanda + fork (filho %d, pai %u/%u)",
              (i64)lc, lok ? lz[0] : 0, lok ? lz[65536] : 0);
        if (lok) munmap((void *)lz, 1 << 20);
    }

    /* mmap de arquivo sob demanda (b = 4): páginas lidas do arquivo na falta, privadas (MAP_PRIVATE) e COW no fork */
    {
        static char fbuf[3 * 4096 + 100];
        for (usize i = 0; i < sizeof fbuf; i++) fbuf[i] = (char)('a' + i % 23);
        write_file("/tmp-mmap.bin", fbuf, sizeof fbuf);
        int fd = open("/tmp-mmap.bin", MOS_O_RDONLY);
        volatile char *fm = (volatile char *)sys4(SYS_MMAP, 5 * 4096, 4, (u64)fd, 4096);   /* a partir da página 1 */
        int fok = fd >= 0 && (i64)fm > 0;
        for (usize i = 0; fok && i < 2 * 4096 + 100; i++) if (fm[i] != fbuf[4096 + i]) fok = 0;
        if (fok && (fm[2 * 4096 + 100] || fm[4 * 4096])) fok = 0;   /* depois do fim do arquivo: zeros */
        if (fd >= 0) close(fd);                                     /* o mapeamento sobrevive ao close */
        int pend = fok && fm[3 * 4096] == 0;                       /* página ainda não tocada: resolvida depois do close */
        if (fok) fm[0] = '#';                                       /* privada: o arquivo não muda */
        int ff = fok ? fork() : -1;
        if (ff == 0) { int okc = fm[0] == '#'; fm[0] = '!'; exit(okc && fm[0] == '!' ? 55 : 1); }
        int fc2 = ff > 0 ? wait(ff) : -1;
        i64 rn = sys3(SYS_READFILE, (u64)"/tmp-mmap.bin", (u64)fbuf, sizeof fbuf);
        CHECK(fok && pend && fc2 == 55 && fm[0] == '#' && rn == (i64)sizeof fbuf && fbuf[4096] == (char)('a' + 4096 % 23),
              "mmap de arquivo sob demanda (privado, fork %d)", (i64)fc2);
        if (fok) munmap((void *)fm, 5 * 4096);
        unlink("/tmp-mmap.bin");
    }

    /* sinais: tratador no próprio processo, SIGTERM padrão e SIGSEGV com tratador */
    signal(MOS_SIGUSR1, on_usr1);
    sigkill(getpid(), MOS_SIGUSR1);
    CHECK(got_sig == MOS_SIGUSR1, "tratador de SIGUSR1 rodou e voltou");
    int sp = spawn("spin", "0");
    sleep_ms(30);
    CHECK(sigkill(sp, MOS_SIGTERM) == 0 && wait(sp) == -MOS_SIGTERM, "SIGTERM (ação padrão) encerra um processo em laço");
    int sf = fork();
    if (sf == 0) { signal(MOS_SIGSEGV, on_segv); *(volatile int *)0x100000 = 1; exit(5); }
    CHECK(wait(sf) == 77, "SIGSEGV entregue ao tratador do programa");

    /* execve + waitpid POSIX (base do bash e do Homebrew) */
    {
        int st = -1;
        int ex = fork();
        if (ex == 0) {
            char *av[] = {"filho", "via execve", 0};
            mos_spawn_vec_t v = {(u64)av, 0, 0, 0, 0};
            sys3(SYS_EXECVE, (u64)"/Sistema/Programas/filho", (u64)&v, 0);
            exit(99);                                               /* só chega aqui se o execve falhar */
        }
        int wp = (int)sys3(SYS_WAITPID, (u64)ex, (u64)&st, 0);
        CHECK(ex > 0 && wp == ex && st == (42 << 8), "fork + execve + waitpid (status 0x%x)", (i64)st);
        int sl = fork();
        if (sl == 0) { sleep_ms(50); exit(3); }
        int nh = (int)sys3(SYS_WAITPID, (u64)sl, (u64)&st, MOS_WNOHANG);
        int w2 = (int)sys3(SYS_WAITPID, (u64)-1, (u64)&st, 0);
        CHECK(nh == 0 && w2 == sl && st == (3 << 8), "waitpid WNOHANG e pid -1 (status 0x%x)", (i64)st);
        CHECK(sys3(SYS_WAITPID, (u64)-1, (u64)&st, MOS_WNOHANG) == -MOS_ECHILD, "waitpid sem filhos: ECHILD");
        static const char sh[] = "#!/Sistema/Programas/filho -x\n";
        write_file("/tmp-exec.sh", sh, sizeof sh - 1);
        static const char ln[] = "#mOS-link:tmp-exec.sh";
        write_file("/tmp-exec-link", ln, sizeof ln - 1);
        int sb = fork();
        if (sb == 0) {
            char *av[] = {"tmp-exec-link", "a1", 0};
            mos_spawn_vec_t v = {(u64)av, 0, 0, 0, 0};
            sys3(SYS_EXECVE, (u64)"/tmp-exec-link", (u64)&v, 0);
            exit(99);
        }
        int w3 = (int)sys3(SYS_WAITPID, (u64)sb, (u64)&st, 0);
        CHECK(w3 == sb && st == (42 << 8), "execve segue link e #! (status 0x%x)", (i64)st);
        char *bad[] = {"x", 0};
        mos_spawn_vec_t bv = {(u64)bad, 0, 0, 0, 0};
        CHECK(sys3(SYS_EXECVE, (u64)"/nao/existe", (u64)&bv, 0) == -MOS_ENOENT, "execve de arquivo ausente volta ENOENT");
    }

    /* processos filhos: código de saída, falha isolada, preempção */
    int c = spawn("filho", "olá do pai");
    CHECK(c > 0 && wait(c) == 42, "filho termina com código 42");
    int k = spawn("crash", 0);
    CHECK(k > 0 && wait(k) == -11, "filho que acessa memória do kernel é encerrado (sem derrubar o sistema)");
    int s1 = spawn("spin", "300"), s2 = spawn("spin", "300");
    t0 = time_ms();
    int r1 = wait(s1), r2 = wait(s2);
    dt = time_ms() - t0;
    CHECK(r1 == 0 && r2 == 0, "dois processos em laço infinito de CPU dividem o processador (%u ms)", dt);
    int inf = spawn("spin", "0");                      /* nunca termina sozinho */
    sleep_ms(50);
    CHECK(kill(inf) == 0 && wait(inf) == -9, "kill encerra um processo em laço");

    if (file_size("/Sistema/Programas/posixteste") > 0) {   /* Mach-O pelo libSystem (userland/tests-posix) */
        int pt = spawn("posixteste", 0);
        CHECK(pt > 0 && wait(pt) == 0, "posixteste (Mach-O): fork/exec/wait, dup2, links e #!");
    }
    if (file_size("/Sistema/Programas/dispatchteste") > 0) {   /* Mach-O: libdispatch em C (userland/tests-dispatch) */
        int dt2 = spawn("dispatchteste", 0);
        CHECK(dt2 > 0 && wait(dt2) == 0, "dispatchteste (Mach-O): filas, grupos, fontes, semáforos e isa OS_dispatch_*");
    }
    if (file_size("/Sistema/Programas/sinaisteste") > 0) {   /* Mach-O: sinais POSIX (userland/tests-signals) */
        int st3 = spawn("sinaisteste", 0);
        CHECK(st3 > 0 && wait(st3) == 0, "sinaisteste (Mach-O): tratadores, máscaras, sigsuspend, sigaltstack, EINTR/SA_RESTART");
    }
    if (file_size("/Sistema/Programas/machsemteste") > 0) {   /* Mach-O: semáforos Mach (userland/tests-machsem) */
        int ms = spawn("machsemteste", 0);
        CHECK(ms > 0 && wait(ms) == 0, "machsemteste (Mach-O): semáforos Mach com o contrato do XNU");
    }
    if (file_size("/Sistema/Programas/excportsteste") > 0) {   /* Mach-O: portas de exceção e EXC_CRASH (userland/tests-excports) */
        int ex = spawn("excportsteste", 0);
        CHECK(ex > 0 && wait(ex) == 0, "excportsteste (Mach-O): exceção Mach antes do sinal e EXC_CRASH com a memória do filho");
    }
    if (file_size("/Sistema/Programas/machtrapsteste") > 0) {   /* Mach-O: mk_timer, clock_sleep, atributos (userland/tests-machtraps) */
        int mt = spawn("machtrapsteste", 0);
        CHECK(mt > 0 && wait(mt) == 0, "machtrapsteste (Mach-O): mk_timer, mach_wait_until, clock_sleep e mach_port_get_attributes");
    }
    if (file_size("/Sistema/Programas/posixipcteste") > 0) {   /* Mach-O: shm_open, sem_open, getattrlist (userland/tests-posixipc) */
        int pi = spawn("posixipcteste", 0);
        CHECK(pi > 0 && wait(pi) == 0, "posixipcteste (Mach-O): shm_open, sem_open entre processos, getattrlist/setattrlist e abort_with_reason");
    }
    if (file_size("/Sistema/Programas/darwinmiscteste") > 0) {   /* Mach-O: casos dos testes do Darling (userland/tests-darwinmisc) */
        int dm = spawn("darwinmiscteste", 0);
        CHECK(dm > 0 && wait(dm) == 0, "darwinmiscteste (Mach-O): F_GETPATH, sinais, libproc, __thread e execl");
    }
    if (file_size("/Sistema/Programas/darwincxxteste") > 0) {   /* Mach-O: casos C++ do Darling (userland/tests-darwincxx) */
        int dc = spawn("darwincxxteste", 0);
        CHECK(dc > 0 && wait(dc) == 0, "darwincxxteste (Mach-O): exceções C++, thread_local e fstream");
    }
    if (file_size("/Sistema/Programas/darwinobjcteste") > 0) {   /* Mach-O: casos ObjC/CF do Darling (userland/tests-darwinobjc) */
        int dob = spawn("darwinobjcteste", 0);
        CHECK(dob > 0 && wait(dob) == 0, "darwinobjcteste (Mach-O): categoria, @try, super, stret/fpret, +load e a ponte CF");
    }
    if (file_size("/Sistema/Programas/corpusteste") > 0) {   /* Mach-O: lacunas do corpus (userland/tests-corpus) */
        int ct = spawn("corpusteste", 0);
        CHECK(ct > 0 && wait(ct) == 0, "corpusteste (Mach-O): swprintf, libffi x86_64, ndbm, CGDisplayMode, NSArchiver e fachadas");
    }
    if (file_size("/Sistema/Programas/swiftrtteste") > 0) {   /* Mach-O do swiftc: runtime Swift real (userland/tests-swiftrt) */
        int sr = spawn("swiftrtteste", 0);
        CHECK(sr > 0 && wait(sr) == 0, "swiftrtteste (Mach-O Swift): Core, Darwin, Dispatch, Concurrency, simd, Runtime e os");
    }
    if (file_size("/Sistema/Programas/swiftuiteste") > 0) {   /* Mach-O SwiftUI do swiftc (userland/tests-swiftrt/swiftui) */
        int su = spawn("swiftuiteste", 0);
        CHECK(su > 0 && wait(su) == 0, "swiftuiteste (Mach-O SwiftUI): App, WindowGroup, estado e onAppear");
    }
    if (file_size("/Sistema/Programas/unixipc") > 0) {   /* ELF: AF_UNIX entre processos (userland/unixipc.c) */
        int ux = spawn("unixipc", 0);
        CHECK(ux > 0 && wait(ux) == 0, "unixipc: bind/listen/accept, send/recv e SCM_RIGHTS");
    }
    if (file_size("/Sistema/Programas/swapteste") > 0) {   /* ELF: pressão de memória sobre o compressor (userland/swapteste.c) */
        int sw = spawn("swapteste", 0);
        CHECK(sw > 0 && wait(sw) == 0, "swapteste: compressor sob pressão, volta igual e fork com páginas trocadas");
    }
    if (file_size("/Sistema/Programas/mmshared") > 0) {   /* ELF: MAP_SHARED, msync e página NX (userland/mmshared.c) */
        int ms = spawn("mmshared", 0);
        CHECK(ms > 0 && wait(ms) == 0, "mmshared: MAP_SHARED, msync, munmap parcial e NX");
    }
    if (file_size("/Sistema/Programas/orfaoteste") > 0) {   /* ELF: unlink/rename de arquivo aberto ou mapeado (userland/orfaoteste.c) */
        int ot = spawn("orfaoteste", 0);
        CHECK(ot > 0 && wait(ot) == 0, "orfaoteste: arquivo apagado com fd aberto ou mapeado");
    }
    if (file_size("/Sistema/Programas/parateste") > 0) {   /* ELF: SIGSTOP/SIGCONT e spawn suspenso (userland/parateste.c) */
        int ps = spawn("parateste", 0);
        CHECK(ps > 0 && wait(ps) == 0, "parateste: SIGSTOP, SIGCONT e POSIX_SPAWN_START_SUSPENDED");
    }
    /* por último: o jetsam leva a RAM ao nível crítico por alguns segundos */
    if (file_size("/Sistema/Programas/limiteteste") > 0) {   /* ELF: rlimit, limite de footprint e jetsam (userland/limiteteste.c) */
        int lt = spawn("limiteteste", 0);
        CHECK(lt > 0 && wait(lt) == 0, "limiteteste: rlimit, limite de footprint e jetsam");
    }

    print(fails ? "teste: %d FALHA(S)\n" : "teste: TODOS OS TESTES OK\n", (i64)fails);
    exit(fails);
}
