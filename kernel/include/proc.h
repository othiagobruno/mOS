/* mOS — threads, escalonador e processos de usuário (ring 3, ELF64, syscalls via int 0x80)
 *
 * Modelo de execução:
 *   - Thread 0 é o laço do desktop (cooperativo). Ela só perde o processador quando uma interrupção
 *     a encontra parada num `hlt` (ociosa), então a UI, a rede, o USB e o áudio nunca são
 *     interrompidos no meio de uma operação.
 *   - Threads do kernel e processos de usuário são preemptivos entre si (fatia de SCHED_SLICE_MS)
 *     e devolvem o processador ao desktop ao fim de cada fatia.
 *   - Syscalls executam com interrupções desligadas e o desktop parado, por isso podem usar o
 *     VFS. Elas nunca podem esperar: quem precisa esperar (sleep, wait) bloqueia a thread.
 */
#pragma once

/* Estado de FPU/SSE/AVX de cada quadro de interrupção, logo abaixo dele (arch/x86.S): 1024 bytes alinhados a 64. Com XSAVE
 * (arch/cpu.c, fpu_init: x87 | SSE | AVX, 832 bytes) ou FXSAVE; os 512 primeiros são sempre a imagem FXSAVE (sinais). */
#define FPU_AREA 1024
#define FPU_AREA_OF(frame) ((u8 *)(((u64)(frame) - FPU_AREA) & ~63ULL))
#include "kernel.h"

#define SCHED_SLICE_MS 4
/* região de usuário: PML4[128..135], 4 TiB. O V8 do Electron reserva a gaiola do sandbox (~1,34 TiB) de uma vez;
 * com menos, cai no sandbox parcial e o alocador de ArrayBuffer devolve nulo (BackingStore vazio, aborto) */
#define USER_PML4_SLOTS 8
#define USER_BASE   0x0000400000000000ULL
#define USER_END    (USER_BASE + USER_PML4_SLOTS * 0x8000000000ULL)
#define USER_PML4_FIRST ((int)((USER_BASE >> 39) & 511))
#define USER_STACK_TOP  (USER_BASE + 0x40000000ULL)   /* 1 GiB acima da base */
#define USER_STACK_SIZE (2048u << 10)   /* 2 MiB: argv/env do Electron passam de 1 MiB */
/* descritores por processo (o padrão do macOS é 256). Com 32 (29 livres), o processo principal do VS Code dava EMFILE
 * no state.vscdb, no watcher da pasta User, no /dev/null e no workbench.html, e a janela não carregava.
 * Cada entrada tem ~288 bytes (o caminho vai junto): ~72 KiB por processo. */
#define PROC_MAX_FDS 256

enum { TH_READY, TH_RUNNING, TH_SLEEPING, TH_WAITING, TH_DEAD };

typedef struct process process_t;

/* pipe entre processos (SYS_PIPE): 4 KiB; leitura bloqueia se vazio, escrita se cheio.
 * FD_PTY_M/FD_PTY_S: ponta mestre/escrava de um pseudoterminal (proc/pty.c), com a referência em .pty */
/* FD_PIPE_RW: ponta de um socketpair (SYS_PIPE com b = MOS_PIPE_SOCKPAIR, um valor mágico: o SYS1 dos programas antigos
 * deixa lixo no 2º argumento): lê do .pipe e escreve no .pipe2 (o par tem os dois cruzados) */
enum { FD_FILE, FD_PIPE_R, FD_PIPE_W, FD_PTY_M, FD_PTY_S, FD_PIPE_RW, FD_UNIX };
struct pty;
typedef struct pipe {
    char buf[4096];
    u32 head, tail, count;
    int readers, writers;
    struct thread *rwait, *wwait;   /* threads bloqueadas */
} pipe_t;

typedef struct thread {
    int id;
    char name[32];
    int state;
    u64 frame;              /* int_frame_t* salvo (rsp na troca de contexto) */
    u8 *kstack;             /* pilha do kernel (NULL para a thread 0) */
    u64 kstack_top;
    u64 wake_at;            /* TH_SLEEPING */
    int wait_pid;           /* TH_WAITING */
    process_t *proc;        /* NULL = thread do kernel */
    u64 cpu_ms;             /* tempo de CPU */
    struct thread *next;
    u64 wait_status;        /* SYS_WAITANY: onde gravar o código de saída (endereço de usuário) */
    u64 read_buf, read_len; /* leitura de stdin bloqueada */
    int exit_code;          /* SYS_THREAD_EXIT */
    int join_tid;           /* TH_WAITING em SYS_THREAD_JOIN */
    u64 gs_base;            /* base do GS em ring 3 (TLS das threads do macOS: gs:[chave*8]) */
    bool wait_posix;        /* SYS_WAITPID: rax = pid e status POSIX gravado em wait_status */
    int wait_opt;           /* opções desse waitpid (MOS_WUNTRACED / MOS_WCONTINUED) */
    /* espera numa porta Mach (kernel/proc/machipc.c), com wait_pid = -7 e TH_WAITING */
    void *mach_wait;        /* porta ou conjunto esperado */
    u64 mach_deadline;      /* 0 = sem prazo; o escalonador acorda no prazo (rax já tem o erro de tempo) */
    u64 mach_buf;           /* buffer de recepção (endereço de usuário) */
    u32 mach_rsize, mach_opt;
    bool mach_peek;         /* MACH_OP_WAIT: só espera haver mensagem */
    u64 futex_va;           /* TH_WAITING com wait_pid = -8: palavra do SYS_FUTEX_WAIT (prazo em wake_at; 0 = sem) */
    u64 futex_phys;         /* idem, endereço físico quando a página é compartilhada entre processos (0 = privada) */
    /* exceções Mach (machipc_raise): a falta foi oferecida à porta e o tratador não resolveu (próxima vez vai direto
     * ao sinal); o rip avançou 1 para o tratador ver o int3 como no XNU; código de saída do EXC_CRASH pendente */
    u8 exc_skip, exc_rewind;
    int exc_crash_code;
    /* leitura/escrita esperando num pseudoterminal (proc/pty.c): wait_pid = -9, TH_WAITING (ou TH_SLEEPING com
     * prazo, VTIME), buffer em read_buf/read_len. Zerado na entrada de toda syscall: a espera nunca sobrevive a ela. */
    struct pty *pty_wait;
    u8 pty_mode;            /* PTY_RD_MASTER.. (pty.c) */
    /* sinais (process.c, bloco "sinais"): conjuntos com o bit (1 << sinal) na numeração do kernel */
    u32 sig_mask;           /* bloqueados nesta thread (herdada pela thread nova e pelo fork) */
    u32 sig_pending;        /* só desta thread: faltas e pthread_kill */
    u32 sig_saved_mask;     /* sigsuspend: máscara a restaurar depois do tratador */
    bool sig_suspended;     /* sig_saved_mask vale */
    bool sig_intr;          /* acordada de uma espera por um sinal: rax = -EINTR, a syscall pode ser refeita */
    u64 sig_intr_rip;       /* rip logo depois do int 0x80 dessa espera: só ali a syscall pode ser refeita */
    u64 sig_intr_nr;        /* número da syscall interrompida, guardado na interrupção (o sys_nr pode mudar até o refazer) */
    u32 sig_wait_set;       /* MOS_SIGOP_WAIT (wait_pid = -11): conjunto esperado; saída em wait_status */
    u64 sys_nr;             /* número da última syscall (para refazê-la com SA_RESTART) */
    u64 ss_sp, ss_size;     /* sigaltstack (ss_size 0 = desligada) */
    struct { int code, pid, status; u64 addr; } sig_info[32];   /* siginfo dos pendentes desta thread */
    u16 sig_trapno; u32 sig_err;                                 /* __es da última falta entregue */
    /* thread_suspend do Mach (SYS_THREADCTL): > 0 = suspensa. O escalonador não a escolhe e tira da CPU a que estiver
     * rodando; o coletor do JavaScriptCore suspende as outras threads para ler pilha e registradores */
    u16 suspend;
    /* filas por núcleo (proc/sched.c): qos 0..4 = classes Darwin; affinity 0 = qualquer CPU */
    u8 qos;
    u8 on_rq;
    u8 rq_cpu;
    u64 affinity;
    struct thread *rq_next;
    /* prioridade Mach 0..127 (sched.c): base_pri vem da QoS ou de MOS_THR_SETPRIO; pri_fixed tira o decaimento.
     * usage: ms de CPU recentes, metade a cada 100 ms (usage_at); a prioridade efetiva cai com ele. rq_q = balde (eff/4). */
    u8 base_pri, pri_fixed, rq_q;
    u32 usage;
    u64 usage_at;
    /* filas de futex (proc/futexq.c): lista 0 por (processo, va), lista 1 pela chave física */
    struct thread *fq_next[2], *fq_prev[2];
    u16 fq_b[2];
    u8 fq_on;
} thread_t;

/* sessão de terminal: entrada (stdin) e saída (stdout/stderr) de um grupo de processos */
typedef struct tty {
    char in[2048];  u32 ih, it;  bool eof;
    char out[16384]; u32 oh, ot;
    thread_t *reader;       /* thread bloqueada em read(0) */
    int refs;
    bool closed;            /* o dono (ex.: o Terminal) não vai mais ler */
} tty_t;

struct process {
    int pid, ppid;
    char name[32];
    char path[384];         /* caminhos de helpers dentro de bundles passam de 128 (Chrome: ~200 caracteres) */
    u64 *pml4;             /* espaço de endereçamento (físico = virtual no kernel) */
    u64 brk, brk_start;     /* heap */
    int exit_code;
    bool exited;
    bool crash_sent;        /* EXC_CRASH já foi oferecido (morre na resposta, sem oferecer de novo) */
    u64 mem_pages;
    u64 swap_pages;              /* páginas deste processo no swap comprimido (mm/swap.c) */
    /* limites (SYS_VMCTL, vmpolicy.h): rlim_set = já tem valores próprios (senão vale o padrão). mem_limit em páginas,
     * 0 = sem limite; jprio = prioridade de jetsam (0 no kcalloc = padrão 10). Herdados no fork e no spawn. */
    u64 rlim_cur[9], rlim_max[9];
    u8 rlim_set, jprio_set;
    u8 jprio;
    u64 mem_limit;
    u64 start_ms;
    thread_t *main;
    struct process *next;
    /* vn: o arquivo aberto (FD_FILE), com uma referência (vfs_ref): read/write/fstat vão nele, também depois de rename ou
     * unlink; path fica para F_GETPATH, mmap (lazy.c) e diagnóstico */
    struct fdent { bool used; int flags; u64 off; char path[256]; u8 kind; struct pipe *pipe, *pipe2; struct pty *pty; unsigned mode; struct vnode *vn; } fds_own[PROC_MAX_FDS];
    struct fdent *fds; /* vfork: aponta para a tabela do pai até exec ou _exit */
    u64 mmap_next;          /* próxima região anônima (SYS_MMAP) */
    int nthreads;           /* threads vivas ou ainda não recolhidas (a memória sai com a última) */
    u64 sig_handler[32];    /* 0 = padrão, 1 = ignorar, senão endereço do tratador */
    u64 sig_restorer;       /* rotina de usuário que chama SYS_SIGRETURN */
    u32 sig_pending;        /* de kill(): vão para a primeira thread que não os bloqueie */
    u32 sig_amask[32];      /* sa_mask de cada ação (bloqueados enquanto o tratador roda) */
    u32 sig_flags[32];      /* sa_flags (MOS_SA_*) */
    u64 sig_tramp[32];      /* trampolim do libSystem (0 = chamada direta com sig_restorer) */
    struct { int code, pid, status; u64 addr; } sig_info[32];   /* siginfo dos pendentes do processo */
    /* parada do processo inteiro (SIGSTOP/TSTP/TTIN/TTOU). stopped = 0 rodando, senão o sinal do kernel
     * que parou. Não é o thread_suspend do Mach (thread.suspend): o escalonador pula todas as threads. */
    int uid, euid, suid;   /* nascem 501. getuid/geteuid leem. RESETIDS faz euid = suid = uid. */
    int gid, egid, sgid;   /* nascem 20. RESETIDS faz egid = sgid = gid. */
    int vfork_of;          /* pid do pai suspenso, se este processo pegou o pml4 emprestado */
    int pml4_borrowed;     /* 1 = não liberar o pml4: é o do pai */
    unsigned spawn_sigdef, spawn_sigmask, spawn_extra;
    int stopped;
    int stop_unreported;    /* 1 até um waitpid com WUNTRACED consumir */
    int cont_unreported;    /* 1 até um waitpid com WCONTINUED consumir */
    struct { int tid, code; } texit[16];   /* códigos de threads já encerradas (para join) */
    tty_t *tty;             /* NULL = console global do sistema */
    char cwd[128];          /* pasta atual (caminhos relativos nas syscalls) */
    void *dyld;             /* Mach-O: grafo de imagens do carregador, para o dlopen (kernel/compat/macho.c) */
    void *mach;             /* espaço de nomes de portas Mach (kernel/proc/machipc.c); NULL até o primeiro uso */
    char **spawn_argv;      /* só durante macho_load: argv já copiado para o kernel (posix_spawn) */
    int spawn_argc;
    char **spawn_env;
    int spawn_envc;
    /* sessão e grupo de processos (POSIX; proc/pty.c): herdados no fork/spawn; filhos do kernel e do init começam
     * a própria sessão. ctty = terminal de controle da sessão (NULL = nenhum) */
    int pgid, sid;
    struct pty *ctty;
    /* travas da tabela de páginas, 16 faixas de 2 MiB (VA>>21). depth 0 = livre. */
    struct { volatile u32 lk; int owner; int depth; u64 fl; } vmreg[16];
    u16 pcid;               /* 1..4095 com PCID; 0 = ainda sem (o escalonador atribui) */
    /* bloco de strings argv+envp na pilha do processo (Mach-O; macho.c): KERN_PROCARGS2 e proc_pidinfo leem daqui
     * (proc/darwin.c). args_va 0 = não registrado (ELF ou falha no carregamento). */
    u64 args_va, args_len;
    int args_argc, args_envc;
};

/* ---- portas Mach entre processos (proc/machipc.c) */
void      machipc_spawn(process_t *parent, process_t *child);   /* filho novo: porta de bootstrap herdada */
void      machipc_exit(process_t *p);                           /* destrói os direitos do processo */
u64       machipc_syscall(int_frame_t *f);                      /* SYS_MACH_FIRST..SYS_MACH_LAST */
void      machipc_set_prot(process_t *p, u64 lo, u64 hi, u32 prot);   /* proteção registrada de [lo, hi) (mach_vm_region) */

/* ---- pseudoterminais, sessões e grupos (proc/pty.c) */
int       pty_open_path(process_t *p, int fd, const char *path, int flags);   /* /dev/ptmx, /dev/ttysNNN, /dev/tty: 0, -errno,
                                                                               1 = não é caminho de terminal */
bool      pty_stat_path(const char *path);                                 /* o caminho é de um terminal (SYS_STAT) */
void      pty_fd_ref(struct pty *t, bool master, int delta);               /* +1 ao copiar um fd, -1 ao fechar */
u64       pty_rw(int_frame_t *f, thread_t *th, process_t *p, int fd, bool rd, u64 buf, u64 len);   /* pode bloquear */
i64       pty_fstat(process_t *p, int fd, u64 st_va);                       /* mos_stat_t de um fd de terminal */
i64       pty_syscall(process_t *p, u64 op, u64 a, u64 b, u64 c);         /* SYS_TTY */
void      pty_proc_init(process_t *child, process_t *parent, unsigned spawn_flags);   /* sessão e grupo de um processo novo */
void      pty_proc_exit(process_t *p);                                      /* líder de sessão saindo: SIGHUP e desliga o terminal */
process_t *proc_list(void);                                                 /* lista de processos (proc/process.c) */
process_t *proc_find(int pid);
/* job control (pty.c): 0 = ignorado ou bloqueado (o chamador devolve EIO na leitura e segue na escrita);
 * 1 = o processo parou (refazer a syscall quando continuar); 2 = há tratador (EINTR, SA_RESTART na volta) */
int       proc_job_signal(process_t *p, thread_t *th, int sig);
/* Coloca um processo já criado no mesmo estado de um SIGSTOP: o escalonador não escolhe as threads
 * dele até um SIGCONT (proc_continue). waitpid(WUNTRACED) informa a parada e o pai recebe SIGCHLD
 * CLD_STOPPED, salvo SA_NOCLDSTOP. Não usa thread.suspend (suspensão Mach: o SIGCONT não a desfaz).
 * proc_spawn_in chama isto quando mos_spawn_vec_t.flags traz MOS_SPAWN_START_SUSPENDED (0x80). */
void      proc_hold(process_t *p);

/* páginas físicas compartilhadas entre espaços (memória Mach, proc/process.c) */
#define UVM_PHYS_W    1   /* uvm_map_phys: grava agora */
#define UVM_PHYS_MAYW 2   /* uvm_map_phys: o mprotect pode ligar a escrita; sem W nem MAYW a página fica só-leitura de vez */
bool      uvm_map_phys(process_t *p, u64 va, u64 phys, int rw);  /* mais uma referência à página */
void      uvm_page_get(u64 phys);
void      uvm_page_put(u64 phys);

#define USER_MMAP_BASE (USER_BASE + 0x100000000ULL)   /* 4 GiB acima da base, depois da pilha */

/* ---- escalonador (proc/sched.c) */
void      sched_init(void);
thread_t *thread_current(void);
thread_t *kthread_create(const char *name, void (*fn)(void *), void *arg);
void kthread_sleep(u64 ms);   /* thread do kernel fora da CPU por ms (sched.c) */
void      thread_exit(void) NORETURN;           /* threads do kernel */
u64       sched_irq_exit(int_frame_t *f, bool timer);   /* devolve o frame a restaurar */
u64       sched_irq_exit_nobkl(int_frame_t *f);         /* tique de AP sem a trava grande (sem reap nem sinais) */
void      sched_mark_dead(thread_t *t);                 /* TH_DEAD sob a trava do escalonador */
void      sched_lock_public(void);                      /* trava do escalonador (ordem: a grande antes) */
void      sched_unlock_public(void);
u64       sched_switch_locked(int_frame_t *f);          /* troca com a trava do escalonador já pega; consome o nível */
void      sched_nobkl_enter(void);                      /* syscall sem a trava grande: kick/shootdown esperam */
void      sched_nobkl_leave(void);
u64       sched_switch(int_frame_t *f);         /* a thread atual bloqueou/saiu: escolhe outra */
void      sched_make_ready(thread_t *t);
void      sched_set_qos(thread_t *t, unsigned darwin_qos);
void      sched_set_priority(thread_t *t, unsigned pri, bool fixed);   /* Mach 0..127 */
void      sched_wake(thread_t *t);           /* pronta e na fila de um núcleo (acorda o núcleo ocioso) */
void      sched_deadline_dirty(void);        /* um prazo (wake_at, mach_deadline) mudou fora de uma troca */
void      futexq_add(thread_t *t);
void      futexq_remove(thread_t *t);
int       futexq_wake(process_t *p, u64 va, u64 key, int n, void (*wake)(thread_t *));
u32       futexq_count(void);
void      sched_set_affinity(thread_t *t, u64 cpu_mask);
u16       sched_alloc_pcid(void);
thread_t *sched_threads(void);

/* ---- processos (proc/process.c) */
void      proc_init(void);                      /* cria a infra e roda o autoteste, se houver */
int       proc_spawn(const char *path, const char *arg);   /* pid ou -1 */
bool      proc_kill(int pid);
int       proc_count(void);
bool      proc_info(int i, int *pid, char *name, usize ncap, int *state, u64 *mem_kb, u64 *cpu_ms);
usize     proc_console_read(char *buf, usize max);         /* saída (stdout/stderr) dos programas */

/* sessões de terminal (para o app Terminal hospedar programas interativos, ex.: "sh").
 * Filhos herdam a sessão; read(0) bloqueia até haver entrada; chame do laço do desktop. */
int       proc_spawn_tty(const char *path, const char *arg);     /* pid do líder ou -1 */
usize     proc_tty_read(int pid, char *buf, usize max);          /* saída da sessão (consome) */
bool      proc_tty_write(int pid, const char *data, usize len);  /* entrada (stdin) */
void      proc_tty_eof(int pid);                                 /* fim da entrada (Ctrl+D) */
int       proc_tty_interrupt(int pid);                           /* Ctrl+C: encerra os processos da sessão
                                                                    exceto o líder; devolve quantos */
int       proc_tty_interrupt_fg(int pid);                        /* idem, só se houver processo em primeiro plano */
bool      proc_alive(int pid);
int       proc_exit_code(int pid);                               /* -1000 se ainda roda ou não existe */
u64       proc_syscall(int_frame_t *f);         /* int 0x80 */
u64       proc_syscall_fast(int_frame_t *f);    /* int 0x80 só de leitura, sem a trava grande; 0 = não é */
u64       proc_fault(int_frame_t *f, u64 cr2);  /* exceção em ring 3: COW, sinal ou encerra o processo */
u64       proc_signal_check(int_frame_t *f);    /* antes de voltar ao ring 3: entrega sinais pendentes */
bool      proc_signal(int pid, int sig);        /* envia um sinal (SIGKILL encerra na hora); siginfo SI_USER */
bool      proc_signal_info(int pid, int sig, int code, int spid, int status);   /* idem, com si_code/si_pid/si_status */
thread_t *uthread_clone(process_t *p, const int_frame_t *src);   /* fork: mesma posição de retorno */
void      proc_reap(process_t *p);
void      proc_thread_exited(thread_t *t);

/* ---- Mach-O (kernel/compat/, opcional): monta segmentos, pilha e argumentos; devolve rip/rsp/rdi */
bool      macho_load(process_t *p, const u8 *img, usize len, const char *arg, u64 *entry,
                     u64 *user_rsp, u64 *rdi, char *err, usize errlen);
/* página da memória do processo nas APIs Mach: 16384 no arm64 traduzido, 4096 no resto (docs/pagesize-arm64.md) */
u64       macho_page_size(process_t *p);

/* ---- ELF (proc/elf.c) */
bool      elf_load(process_t *p, const u8 *img, usize len, u64 *entry, char *err, usize errlen);

/* ---- memória de usuário (proc/process.c) */
bool      uvm_map(process_t *p, u64 va, u64 len);       /* páginas de 4 KiB, zeradas, U|RW */
u64      *uvm_pte(process_t *p, u64 va);               /* NULL se não mapeado */
bool      gpu_user_map(process_t *p, u64 va, u64 phys, u64 len, int rw);
bool      gpu_user_unmap(process_t *p, u64 va, u64 len);
bool      gpu_user_map_io(process_t *p, u64 va, u64 phys, u64 len, int rw);   /* VRAM: WC, sem refcount (process.c) */
bool      gpu_user_unmap_io(process_t *p, u64 va, u64 len);
bool      uvm_copy_out(process_t *p, u64 va, const void *src, usize len);
bool      uvm_copy_in(process_t *p, void *dst, u64 va, usize len);

/* AF_UNIX (kernel/net/unix.c). O número do socket fica em fds[].off quando kind == FD_UNIX. */
void      unix_hold(int slot);
void      unix_put(int slot);
void      unix_clear_waiter(thread_t *t);
int       unix_path_is_sock(const char *path);          /* 1 se o caminho é (ou foi) um socket nomeado */
void      unix_unbind(const char *path);
void      unix_rename(const char *from, const char *to);
u64       unix_syscall(int_frame_t *f, thread_t *t, process_t *p);
u64       unix_rw(int_frame_t *f, thread_t *t, process_t *p, int fd, int rd, u64 buf, u64 len);
int       unix_fstat(process_t *p, int fd, void *st);   /* preenche mos_stat_t; 0 ou -errno */
int       unix_fd_path(process_t *p, int fd, char *out, int cap);

/* ---- arquitetura (arch/cpu.c, arch/smp.c) */
void      tss_set_rsp0(u64 rsp0);
void      smp_init(void);
int       smp_cpu_count(void);                  /* núcleos ativos (BSP + APs) */
