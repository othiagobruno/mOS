/* mOS — ABI de syscalls dos processos de usuário (compartilhado entre kernel e userland).
 *
 *   int 0x80, número em rax, argumentos em rdi, rsi, rdx, r10, r8; resultado em rax.
 *   Erros: valor negativo = -errno (valores do Linux/BSD abaixo). Registradores preservados,
 *   exceto rax (rcx e r11 também podem mudar, como no `syscall` do Linux).
 */
#pragma once
#include "mos_gpu.h"

enum {
    SYS_EXIT = 0,      /* (code)                                   não volta */
    SYS_WRITE,         /* (fd, buf, len) -> bytes                  fd 1/2 = console; senão arquivo */
    SYS_GETPID,        /* () -> pid */
    SYS_SLEEP,         /* (ms) -> 0 */
    SYS_YIELD,         /* () -> 0 */
    SYS_TIME,          /* () -> ms desde o boot */
    SYS_BRK,           /* (addr) -> novo brk; addr 0 = consulta */
    SYS_READFILE,      /* (path, buf, max) -> bytes                arquivo inteiro de uma vez */
    SYS_WRITEFILE,     /* (path, buf, len) -> 0                    cria ou substitui */
    SYS_SPAWN,         /* (path, arg) -> pid                       nome curto procura em /Sistema/Programas */
    SYS_WAIT,          /* (pid) -> código de saída                 bloqueia até o processo terminar */
    SYS_FILESIZE,      /* (path) -> tamanho */
    SYS_CPUS,          /* () -> núcleos ativos */
    SYS_KILL,          /* (pid) -> 0                               o processo sai com -9 */
    SYS_OPEN,          /* (path, flags, mode) -> fd               mode vale com O_CREAT (0 = 0644) */
    SYS_CLOSE,         /* (fd) -> 0 */
    SYS_READ,          /* (fd, buf, len) -> bytes                  fd 0 = sem entrada (0 = EOF) */
    SYS_LSEEK,         /* (fd, off, whence) -> nova posição        SEEK_SET/CUR/END */
    SYS_FSTAT,         /* (fd, mos_stat_t*) -> 0 */
    SYS_MMAP,          /* (len[, modo, c, r10, r8]) -> endereço ou 0. b=0 anônima RW; b=1 reserva; b=2 preenche;
                        * b=3 sob demanda; b=4 arquivo privado; b=5 MAP_SHARED de arquivo; b=6 MAP_SHARED|MAP_ANON;
                        * b=7 prot (r8: 1 leitura, 2 escrita, 4 execução) em [c, c+len). Sem execução a PTE fica NX.
                        * b=8 MAP_FIXED arquivo privado; b=9 MAP_FIXED arquivo compartilhado: c = endereço,
                        * r10 = deslocamento, r8 = fd | (prot << 32). Substitui [c, c+len) e devolve c. */
    SYS_MUNMAP,        /* (addr, len[, MOS_MUNMAP_KEEP]) -> 0       KEEP: só descarta as páginas, a faixa segue reservada */
    SYS_UNIXTIME,      /* () -> segundos desde 1970 (relógio do sistema) */
    SYS_STAT,          /* (path, mos_stat_t*) -> 0 */
    SYS_READDIR,       /* (path, index, namebuf, cap) -> 1 = nome copiado, 0 = fim */
    SYS_MKDIR,         /* (path) -> 0 */
    SYS_UNLINK,        /* (path) -> 0                              arquivo ou pasta (recursivo) */
    SYS_RENAME,        /* (from, to) -> 0 */
    SYS_WAITANY,       /* (int *status) -> pid de um filho que terminou; bloqueia; -ESRCH se não há filhos */
    SYS_CHDIR,         /* (path) -> 0 */
    SYS_GETCWD,        /* (buf, cap) -> tamanho */
    SYS_PROCLIST,      /* (index, mos_procinfo_t*) -> 1 = preenchido, 0 = fim */
    SYS_PIPE,          /* (int fds[2], modo) -> 0                  fds[0] leitura, fds[1] escrita; modo MOS_PIPE_SOCKPAIR: par bidirecional */
    SYS_SPAWNIO,       /* (path, arg, int io[3]) -> pid            io[i] = fd do pai para o fd i do filho, ou -1 */
    SYS_DUP2,          /* (fd, novo) -> novo */
    SYS_THREAD_CREATE, /* (entry, user_rsp, arg) -> tid             nova thread no mesmo processo (rdi = arg) */
    SYS_THREAD_EXIT,   /* (code)                                    encerra só a thread atual (a principal encerra o processo) */
    SYS_THREAD_JOIN,   /* (tid) -> code                             bloqueia até a thread terminar */
    SYS_GETTID,        /* () -> tid */
    SYS_FORK,          /* () -> pid do filho no pai, 0 no filho     memória copiada sob demanda (COW) */
    SYS_SIGACTION,     /* (sig, handler, restorer) -> handler antigo   0 = padrão, 1 = ignorar */
    SYS_SIGRETURN,     /* ()                                        volta do tratador (chamado pelo restorer) */
    SYS_SIGKILL,       /* (pid, sig) -> 0                           envia um sinal */
    SYS_DYLD,          /* 42: (op, a, b, c) -> ...                  dlopen em tempo de execução (MOS_DYLD_* abaixo) */
    SYS_NET,           /* 43: (op, a, b, c) -> ...                  TCP e DNS para os apps (MOS_NET_* abaixo, kernel/net/usersock.c) */
    SYS_SPAWNVEC,      /* 44: (path, mos_spawn_vec_t*) -> pid       argv e envp completos (posix_spawn do Electron) */
    SYS_EXECVE,        /* 45: (path, mos_spawn_vec_t*) -> só volta com erro   troca a imagem (mesmo pid, fds e sessão) */
    SYS_WAITPID,       /* 46: (pid, int *status, opções) -> pid      status POSIX; pid -1 = qualquer filho; MOS_WNOHANG */
    SYS_FDPATH,        /* 47: (fd, buf, cap) -> tamanho             caminho do arquivo aberto (F_GETPATH, fchdir) */
    /* futex: espera numa palavra de 32 bits do processo (pthread_mutex/cond e semáforos do libSystem) */
    SYS_FUTEX_WAIT,    /* 48: (u32 *end, valor, prazo ms; ~0 = sem) -> 0 acordada, -MOS_EAGAIN valor já mudou, -MOS_ETIMEDOUT */
    SYS_FUTEX_WAKE,    /* 49: (u32 *end, n) -> quantas threads acordou */
    SYS_FDFLAGS,       /* 50: (fd, mudar, valor) -> flags        FD_CLOEXEC por fd: mudar=1 grava valor (0/1); devolve 1 se close-on-exec */
    SYS_PREAD,         /* 51: (fd, buf, n, deslocamento em r10) -> lidos      sem mexer na posição do fd (atômico entre threads) */
    SYS_PWRITE,        /* 52: (fd, buf, n, deslocamento em r10) -> escritos */
    SYS_FTRUNCATE,     /* 53: (fd, tamanho) -> 0                    muda o tamanho de um arquivo aberto (zeros ao crescer) */
    SYS_IMGATTACH,     /* 54: (caminho .dmg, buf, cap | MOS_IMG_RDONLY) -> nº de volumes   monta em /Volumes (UDRW/cru: leitura e escrita); buf recebe os caminhos, um por linha (hdiutil) */
    SYS_IMGDETACH,     /* 55: (ponto de montagem) -> 0              desmonta um volume de /Volumes */
    SYS_TTY,           /* 56: (op, a, b, c) -> ...                  pseudoterminais, sessões e grupos de processos (MOS_TTY_* abaixo, kernel/proc/pty.c) */
    SYS_LS,            /* 57: (op, mos_ls_req_t*) -> resultado      Launch Services: tipos, apps padrão, abrir (MOS_LS_* abaixo, kernel/compat/launchsvc.c) */
    SYS_SIG,           /* 58: (op, a, b, c) -> ...                  sinais POSIX completos: ações, máscaras, sigsuspend, sigaltstack (MOS_SIGOP_* abaixo) */
    SYS_WEB,           /* 59: (op, id, a, b) -> ...                 motor web do sistema para o WKWebView (MOS_WEB_* abaixo, kernel/web/webview.c) */
    SYS_THREADCTL,     /* 60: (op, tid, a) -> ...                   outra thread do processo: suspender, retomar, registradores (MOS_THR_* abaixo) */
    SYS_UNIX,          /* 61: (op, ...) -> ...                      AF_UNIX entre processos (MOS_UNIX_*, kernel/net/unix.c) */
    SYS_GPU = 62,      /* 62: (op, struct*, tamanho) -> 0 | -errno   GPU: kernel/include/mos_gpu.h e docs/gpu-abi.md */
    /* Números novos: o maior hoje é SYS_VMCTL (120). Um número repetido entre duas syscalls tratadas no proc_syscall não
     * compila ("duplicate case value"); confira também os blocos com número explícito (SYS_GUI_FIRST.., SYS_MACH_FIRST..).
     * O antigo SYS_COUNT (aqui, valia 63 = SYS_DESKTOP e não contava nada) saiu. */
    /* 63: banner de notificação do app e selo do Dock (kernel/ui/deskbridge.c).
     * rdi = MOS_DESK_BANNER (título, corpo, token) | MOS_DESK_TAKE (int *token) | MOS_DESK_BADGE (rótulo)
     *     | MOS_DESK_BANNER_EX (mos_desk_banner_t *) | MOS_DESK_TAKE_EX (mos_desk_event_t *) | MOS_DESK_REMOVE (token). */
    SYS_DESKTOP = 63,
    SYS_GUI_FIRST = 64,/* 64..79: interface gráfica dos apps do macOS (kernel/compat/guisys.c) */
    SYS_GUI_LAST = 79,
    /* 80..95: portas Mach entre processos (kernel/proc/machipc.c; libSystem: userland/libsystem/mach.c) */
    SYS_MACH_FIRST = 80,
    SYS_MACH_MSG = 80,      /* (mos_mach_msg_args_t*) -> kern_return_t      mach_msg completo (envio e/ou recepção) */
    SYS_MACH_PORT = 81,     /* (op, u64 args[8]) -> kern_return_t           direitos e atributos (MACH_OP_* abaixo) */
    SYS_MACH_BOOTSTRAP = 82,/* (op, nome, u32 *porta) -> código do bootstrap  registro global de serviços */
    SYS_MACH_VM = 83,       /* (op, u64 args[8]) -> kern_return_t           entradas de memória compartilhada */
    SYS_MACH_LAST = 95,
    /* 96: aio POSIX. op em rdi: 1 leitura, 2 escrita, 3 erro, 4 retorno, 5 fsync,
     * 6 suspende (rsi = aiocb *const[], rdx = nent, r10 = timespec ou 0).
     * Submeter não bloqueia. O suspende espera um da lista, EAGAIN no prazo, EINTR no sinal. */
    SYS_AIO = 96,
    SYS_VFORK = 97,    /* () -> pid no pai, 0 no filho. O pai dorme até exec ou _exit; o pml4 é o mesmo. */
    SYS_CHMOD = 98,    /* (path, mode) -> 0. O stat devolve esse mode. */
    SYS_FCHMOD = 105,  /* (fd, mode) -> 0. Grava o mode do vnode desse fd. */
    SYS_GETUID = 99,   /* () -> uid real */
    SYS_GETEUID = 100, /* () -> uid efetivo */
    SYS_GETGID = 101,  /* () -> gid real */
    SYS_GETEGID = 102, /* () -> gid efetivo */
    SYS_SETEUID = 103, /* (uid) -> 0 | -MOS_EPERM. Só real, efetivo ou saved. */
    SYS_SETEGID = 104, /* (gid) -> 0 | -MOS_EPERM. */
    SYS_FSMETA = 106,  /* (op, mos_fsmeta_t*) -> resultado | -errno   metadados de arquivo (MOS_FSM_*, kernel/lib/vfsmeta.c) */
    SYS_ACCOUNT = 107, /* (op, a, b) -> resultado | -errno   contas do sistema: listar, a da sessão, conferir senha (MOS_ACCT_* no fim) */
    /* 110: interface Darwin do kernel (kernel/proc/darwin.c, docs/darwin-bsd-mach.md). rdi = MOS_DW_* (abaixo). */
    SYS_DARWIN = 110,
    SYS_VMCTL = 120,   /* (op, a, b) -> resultado | -errno   memória virtual: estatísticas, rlimit, limites (MOS_VM_* abaixo) */
};

/* SYS_VMCTL (proc/process.c, política em vmpolicy.h). pid 0 = o próprio processo. */
enum {
    MOS_VM_STATS = 1,      /* (mos_vmstats_t*) -> 0                       RAM, compressor, pressão (host_statistics64, sysctl) */
    MOS_VM_GETRLIM,        /* (res, mos_rlim_t*) -> 0 | -EINVAL          getrlimit */
    MOS_VM_SETRLIM,        /* (res, const mos_rlim_t*) -> 0 | -EINVAL | -EPERM   setrlimit */
    MOS_VM_SETLIMIT,       /* (pid, MiB) -> 0 | -ESRCH | -EPERM          limite de footprint (memorystatus); 0 = nenhum */
    MOS_VM_SETJPRIO,       /* (pid, 0..210) -> 0 | -ESRCH | -EPERM       prioridade de jetsam (JETSAM_PRIORITY_*) */
    MOS_VM_FOOTPRINT,      /* (pid) -> bytes | -ESRCH                    residente + comprimido (phys_footprint) */
    MOS_VM_CLOCK,          /* (0) -> ns desde o boot (sem a trava grande); (1, mos_clock_t*) -> 0   mach_absolute_time */
};
/* MOS_VM_CLOCK, 1 (kernel/arch/clock.c). source 2 = TSC invariante: ns = base_ns + ((rdtsc - tsc0) * mult) >> 32 (produto
 * de 128 bits), lido no próprio processo sem syscall. source 1 = HPET, 0 = tique de 1 ms: peça (0) a cada leitura. */
typedef struct {
    unsigned int source, pad;
    unsigned long long tsc0, mult, base_ns, now_ns;
} mos_clock_t;
typedef struct { unsigned long long cur, max; } mos_rlim_t;
typedef struct {
    unsigned long long page_size, total_pages, free_pages;
    unsigned long long resident_pages;        /* páginas de usuário de todos os processos */
    unsigned long long compressed_pages;      /* páginas guardadas no compressor (inclui as zero) */
    unsigned long long compressor_pages;      /* páginas físicas que a zona do compressor ocupa */
    unsigned long long pageouts, pageins, rejected;
    unsigned long long jetsam_kills;
    unsigned int pressure_level;              /* 1 normal, 2 aviso, 4 crítico */
    unsigned int memorystatus_level;          /* % disponível */
} mos_vmstats_t;

/* SYS_FSMETA: inode, dono, flags BSD, datas em ns e atributos estendidos de um arquivo ou pasta.
 * O alvo é fd (>= 0) ou path (fd = -1). O kernel nunca segue um link no ÚLTIMO componente: o libSystem resolve
 * antes quando a chamada segue links (stat, getxattr sem XATTR_NOFOLLOW). Erros com os valores do macOS. */
enum {
    MOS_FSM_STATX = 1,     /* buf = mos_statx_t*, size = sizeof -> 0 */
    MOS_FSM_GETXATTR,      /* name, buf (0 = só o tamanho), size, pos -> bytes | -ENOATTR | -ERANGE */
    MOS_FSM_SETXATTR,      /* name, buf, size, pos, opts (XATTR_CREATE 2 / XATTR_REPLACE 4) -> 0 */
    MOS_FSM_LISTXATTR,     /* buf (0 = só o tamanho), size -> bytes ("nome\0nome\0") | -ERANGE */
    MOS_FSM_REMOVEXATTR,   /* name -> 0 | -ENOATTR */
    MOS_FSM_CHFLAGS,       /* a = st_flags novos -> 0 | -EPERM (SF_* sem root, ou alvo imutável de sistema) */
    MOS_FSM_CHOWN,         /* a = uid, b = gid (0xffffffff = não muda) -> 0 | -EPERM */
    MOS_FSM_SETTIMES,      /* t[0..3] = acesso, modificação, mudança, criação (ns); a = máscara VT_* a gravar,
                            * b = máscara das que valem "agora" -> 0 */
    MOS_FSM_READDIR,       /* path = pasta, pos = índice, buf = mos_fsm_dirent_t*, size -> 1 copiado | 0 fim */
    MOS_FSM_ACCESS,        /* a = R 4 | W 2 | X 1 (0 = só existe); opts 1 = ids efetivos (faccessat AT_EACCESS) -> 0 | -EACCES */
    MOS_FSM_GETACL,        /* buf (0 = só o tamanho), size -> bytes da kauth_filesec (big-endian) | -ENOATTR */
    MOS_FSM_SETACL,        /* buf, size (0 = tirar a ACL) -> 0; precisa de WRITE_SECURITY (dono ou ACL) */
    MOS_FSM_EVENTS,        /* sem alvo: pos = desde o id (exclusivo), buf = mos_fsevent_t[], size = bytes -> nº copiado.
                            * Lacuna (id de outro boot ou que saiu do anel): 1º evento KernelDropped|MustScanSubDirs */
    MOS_FSM_EVENTID,       /* sem alvo -> id do último evento do journal (FSEventsGetCurrentEventId) */
    MOS_FSM_STATFS,        /* buf = mos_statfs_t*: o volume onde o alvo está (tipo, ponto de montagem, nome, espaço) */
    MOS_FSM_RENAMEX,       /* path -> name (caminho de destino), a = RENAME_SWAP 2 | RENAME_EXCL 4 -> 0 */
    MOS_FSM_CLONE,         /* path -> name (destino que não pode existir): cópia com dados, xattrs, modo, flags e
                            * datas (clonefile; pasta: recursivo). a = CLONE_NOOWNERCOPY 2 -> 0 */
    MOS_FSM_EXCHANGE,      /* path <-> name: troca o conteúdo dos dois arquivos (exchangedata) -> 0 */
    MOS_FSM_FSGETPATH,     /* sem alvo: a = inode, buf, size -> tamanho do caminho (fsgetpath, /.vol, /.file/id=) */
};
/* flags do journal (= kFSEventStreamEventFlag* da Apple) */
#define FSEV_MUST_SCAN      0x00000001u
#define FSEV_USER_DROPPED   0x00000002u
#define FSEV_KERNEL_DROPPED 0x00000004u
#define FSEV_HISTORY_DONE   0x00000010u
#define FSEV_ROOT_CHANGED   0x00000020u
#define FSEV_MOUNT          0x00000040u
#define FSEV_UNMOUNT        0x00000080u
#define FSEV_CREATED        0x00000100u
#define FSEV_REMOVED        0x00000200u
#define FSEV_INODE_META     0x00000400u
#define FSEV_RENAMED        0x00000800u
#define FSEV_MODIFIED       0x00001000u
#define FSEV_FINDER         0x00002000u
#define FSEV_OWNER          0x00004000u
#define FSEV_XATTR          0x00008000u
#define FSEV_IS_FILE        0x00010000u
#define FSEV_IS_DIR         0x00020000u
#define FSEV_IS_SYMLINK     0x00040000u
#define FSEV_OWN_EVENT      0x00080000u
#define FSEV_TYPE_MASK      (FSEV_IS_FILE | FSEV_IS_DIR | FSEV_IS_SYMLINK)
typedef struct {
    unsigned long long id, ino;
    unsigned flags, pid;    /* pid de quem fez a mudança (0 = o kernel) */
    char path[1024];
} mos_fsevent_t;
#define MOS_FSM_ATIME 1   /* máscaras do MOS_FSM_SETTIMES (= VT_* do vfs.h) */
#define MOS_FSM_MTIME 2
#define MOS_FSM_CTIME 4
#define MOS_FSM_BTIME 8
#define MOS_ENOATTR 93
#define MOS_ERANGE  34
#define MOS_EROFS   30
#define MOS_ENOTSUP 45
typedef struct {
    int fd;                 /* -1 = usar path */
    unsigned opts;
    unsigned long long path, name, buf, size, pos, a, b;
    long long t[4];
} mos_fsmeta_t;
typedef struct {
    unsigned long long ino, dev, size, blocks;
    unsigned kind;          /* como mos_stat_t.is_dir: 0 arquivo, 1 pasta */
    unsigned mode;          /* 12 bits de permissão; 0x10000 = gravado por chmod/creat (senão é o padrão) */
    unsigned uid, gid, flags, nlink, gen, nxattr;
    long long atime_ns, mtime_ns, ctime_ns, btime_ns;
    unsigned link;          /* 1 = link simbólico do mOS ("#mOS-link:") */
    unsigned parent_ino;    /* inode da pasta-mãe (truncado em 32 bits; 2 na raiz) */
    unsigned long long parent;
} mos_statx_t;
typedef struct {
    char fstype[16];        /* "msdos", "hfs", "apfs", "tmpfs"... */
    char mnton[256];        /* ponto de montagem: "/", "/Volumes/X" */
    char mntfrom[128];      /* "/dev/disk0s1", caminho do .dmg */
    char volname[256];
    unsigned long long total, avail;   /* bytes */
    unsigned long long files, ffree;
    unsigned flags;         /* MNT_RDONLY 1 | MNT_LOCAL 0x1000 | MNT_ROOTFS 0x4000 | MNT_DONTBROWSE 0x100000 */
    unsigned fsid;          /* = st_dev */
    unsigned bsize, case_sensitive;
} mos_statfs_t;
typedef struct {
    unsigned long long ino;
    unsigned type;          /* DT_* do BSD: 4 pasta, 8 arquivo, 10 link */
    unsigned namelen;
    char name[256];
} mos_fsm_dirent_t;

/* SYS_DARWIN: dados do sistema e dos processos para sysctl, proc_info, host_info e task_info do libSystem. */
enum {
    MOS_DW_SYSINFO = 1,  /* (mos_dw_sysinfo_t *) -> 0 */
    MOS_DW_HOSTNAME,     /* (buf, cap) -> tamanho sem o 0 final (o 0 é gravado se couber) */
    MOS_DW_SETHOSTNAME,  /* (nome, len) -> 0 | -MOS_EPERM (só euid 0) | -MOS_EINVAL (len > 255) */
    MOS_DW_PIDS,         /* (int *buf, cap em ints) -> quantidade de processos vivos (copia até cap, em ordem de pid) */
    MOS_DW_PROC,         /* (pid, mos_dw_proc_t *) -> 0 | -MOS_ESRCH */
    MOS_DW_ARGS,         /* (pid, buf, cap) -> bytes. Formato do KERN_PROCARGS2: int argc, caminho do executável,
                          * zeros até 8 bytes, argv, envp (cada string com o 0). buf 0 = só o tamanho. */
    MOS_DW_THREADS,      /* (pid, mos_dw_thread_t *buf, cap) -> quantidade de threads vivas (copia até cap) */
    MOS_DW_FDS,          /* (pid, mos_dw_fd_t *buf, cap) -> quantidade de fds abertos (copia até cap, em ordem de fd) */
    MOS_DW_CWD,          /* (pid, buf, cap) -> tamanho do caminho da pasta atual (0 final gravado se couber) */
    MOS_DW_EXITSTATUS,   /* (pid) -> status do wait(2) de um filho já encerrado, sem colher | -MOS_ESRCH (vivo ou não é filho) */
};
#define MOS_DW_FD_FILE 1   /* mos_dw_fd_t.kind */
#define MOS_DW_FD_PIPE 2
#define MOS_DW_FD_PTY  3
#define MOS_DW_FD_SOCK 4   /* socketpair e AF_UNIX */
typedef struct {
    int fd, kind;
    unsigned flags;                            /* flags O_* do open (os do kernel) */
    unsigned cloexec;
    unsigned long long off;
    char path[256];
} mos_dw_fd_t;
typedef struct {
    unsigned long long mem_total, mem_free;    /* bytes de RAM */
    unsigned long long boot_unix_us;           /* hora do boot (µs desde 1970, relógio do sistema) */
    unsigned long long uptime_ms;
    unsigned long long swap_total, swap_used;  /* bytes */
    unsigned long long pageins, pageouts;      /* páginas trazidas/levadas da troca desde o boot */
    unsigned int ncpu, nprocs, nthreads, nrunnable;
    unsigned int cpu_ms_busy_lo, cpu_ms_busy_hi; /* reservado (0) */
} mos_dw_sysinfo_t;
#define MOS_DW_ST_RUN    1
#define MOS_DW_ST_SLEEP  2
#define MOS_DW_ST_STOP   3
#define MOS_DW_ST_ZOMBIE 4
typedef struct {
    int pid, ppid, pgid, sid;
    int uid, euid, suid, gid, egid, sgid;
    int state, stopped, nthreads, flags;       /* MOS_DW_ST_*; flags: 1 vfork, 2 tem terminal de controle */
    unsigned long long start_unix_us;          /* início do processo */
    unsigned long long cpu_ms;                 /* soma das threads (vivas e já encerradas não entram) */
    unsigned long long mem_bytes;              /* páginas residentes do processo */
    unsigned long long vsize;                  /* faixa de endereços em uso (heap + mmap) */
    char name[32];
    char path[384];
} mos_dw_proc_t;
typedef struct {
    unsigned long long tid, cpu_ms;
    int state, suspend, qos, pad;              /* state: MOS_DW_ST_RUN/SLEEP; suspend: contagem do thread_suspend */
    char name[32];
} mos_dw_thread_t;

#define MOS_DESK_BANNER    1
#define MOS_DESK_TAKE      2
#define MOS_DESK_BADGE     3
#define MOS_DESK_BANNER_EX 4   /* b = mos_desk_banner_t *: 0 ou -errno */
#define MOS_DESK_TAKE_EX   5   /* b = mos_desk_event_t *: 1 = evento, 0 = nenhum */
#define MOS_DESK_SEARCH    7   /* b = texto: abre a busca do sistema com ele */
#define MOS_DESK_REMOVE    6   /* b = token (0 = todas do processo): quantas saíram do banner e da Central */
#define MOS_DESK_LOCK      8   /* bloqueia a tela agora (a de login, sem fechar os apps): 0 */

/* MOS_DESK_BANNER_EX. Strings UTF-8 no espaço do app; 0 = vazio. `actions`: até 4 linhas "título\topções", opções em
 * decimal: bit0 destrutiva (vermelha), bit1 pede texto (campo + enviar), bit2 abre o app. */
#define MOS_DESK_ACT_DESTRUCTIVE 1u
#define MOS_DESK_ACT_TEXT        2u
#define MOS_DESK_ACT_FOREGROUND  4u
#define MOS_DESK_FLAG_DISMISS    1u    /* avisar quando o usuário fechar (evento action = -2) */
#define MOS_DESK_FLAG_SILENT     2u    /* sem som */
typedef struct { unsigned long long title, subtitle, body, actions; int token; unsigned flags; } mos_desk_banner_t;   /* tipos do C: há quem inclua sem mos.h */

/* MOS_DESK_TAKE_EX. action: -1 clique no corpo, -2 fechado pelo usuário (com MOS_DESK_FLAG_DISMISS), 0..3 botão;
 * text: o que foi digitado (ação com MOS_DESK_ACT_TEXT). */
#define MOS_DESK_EV_CLICK   (-1)
#define MOS_DESK_EV_DISMISS (-2)
typedef struct { int token; int action; char text[256]; } mos_desk_event_t;

/* SYS_SPAWNVEC: vetores no espaço do pai. argv e envp são char *const * terminados em NULL.
 * envp 0 = o ambiente curto padrão (HOME, PATH, …). O Electron passa os dois completos:
 * a linha de comando leva a chave do rendezvous Mach e o ambiente leva a política de validação.
 * acts são as posix_spawn_file_actions (dup2/close/open/chdir), na ordem. */
/* SYS_MUNMAP com c = MOS_MUNMAP_KEEP: o mmap(MAP_FIXED|MAP_ANON) do libSystem troca um trecho que ainda é do chamador
 * por páginas zeradas. As páginas saem, mas a faixa não volta ao alocador de endereços (mmap_next): sem isto, um trecho
 * no topo virava espaço livre, o próximo mmap de outro componente caía nele, e o dono, ao ligar o trecho de novo
 * (mprotect), herdava as páginas do outro (o Claude Code faz MAP_FIXED no topo logo na partida).
 * c = MOS_MUNMAP_DISCARD: o madvise(MADV_DONTNEED/FREE/FREE_REUSABLE) do libSystem. Só saem as páginas privadas de
 * faixas anônimas sob demanda, que voltam zeradas no próximo toque; nada é desmapeado de fato (proc/process.c) */
/* SYS_THREADCTL: thread_suspend/thread_resume/thread_get_state do Mach (libSystem, vscode_libc.c). O coletor do
 * JavaScriptCore suspende cada thread que entrou na VM e varre a pilha e os registradores dela; sem isso ele pulava a
 * thread ("invalid thread"), liberava objetos ainda em uso e o mimalloc do Bun acabava com listas livres corrompidas.
 * O contador é o do Mach: cada SUSPEND pede um RESUME. GETSTATE só vale com a thread suspensa e fora da CPU (STOPPED). */
enum {
    MOS_THR_SUSPEND = 1,   /* (tid) -> 0 | -MOS_ESRCH       conta mais uma suspensão; tira a thread da CPU (IPI) */
    MOS_THR_RESUME,        /* (tid) -> 0 | -MOS_EINVAL      tira uma; com 0 ela volta a ser escalonada */
    MOS_THR_STOPPED,       /* (tid) -> 1 parada fora da CPU, 0 ainda rodando */
    MOS_THR_GETSTATE,      /* (tid, u64 regs[21]) -> 0 | -MOS_EBUSY   x86_thread_state64_t: rax rbx rcx rdx rdi rsi rbp
                            * rsp r8..r15 rip rflags cs fs gs, do frame salvo da thread */
    MOS_THR_SETQOS,        /* (tid, classe Darwin) -> 0 | -ESRCH     QOS_CLASS_* (0x21..0x09); fila e fatia */
    MOS_THR_AFFINITY,      /* (tid, máscara de CPUs) -> 0            bit i = núcleo i; 0 = qualquer um */
    MOS_THR_ROFILE,        /* (va, u64 id_off[2]) -> 1 se a página é código de arquivo sem escrita */
    MOS_THR_SETPRIO,       /* (tid, pri | 0x100 fixa) -> 0 | -EINVAL | -EPERM   prioridade Mach 0..127; > 63 só root */
    MOS_THR_SETSTATE,      /* (tid, u64 regs[21]) -> 0 | -MOS_EBUSY   o mesmo layout do GETSTATE, thread parada */
    MOS_THR_TERMINATE,     /* (tid) -> 0                     outra thread do processo sai (thread_terminate) */
    MOS_THR_ABORT,         /* (tid) -> 0                     syscall bloqueante da thread volta com EINTR */
};
#define MOS_MUNMAP_KEEP    0x4B454550u   /* 'KEEP' */
#define MOS_MUNMAP_DISCARD 0x44495343u   /* 'DISC' */
#define MOS_MUNMAP_SYNC    0x53594E43u   /* 'SYNC': msync do MAP_SHARED de arquivo; não desmapeia */
#define MOS_SPAWN_FA_MAX 48
#define MOS_SPAWN_FA_DUP2  1
#define MOS_SPAWN_FA_CLOSE 2
#define MOS_SPAWN_FA_OPEN  3
#define MOS_SPAWN_FA_CHDIR 4
#define MOS_SPAWN_FA_FILEPORT 5             /* a = fd destino, b = nome da porta Mach no pai */
#define MOS_SPAWN_CLOEXEC_DEFAULT 0x4000u   /* o filho começa sem os fds do pai; só as ações abrem */
#define MOS_SPAWN_SETPGROUP 0x0002u          /* (valores do macOS) o filho vira líder de um grupo de processos novo */
#define MOS_SPAWN_SETSID    0x0400u          /* o filho começa uma sessão nova, sem terminal de controle (node-pty) */
#define MOS_SPAWN_START_SUSPENDED 0x0080u    /* POSIX_SPAWN_START_SUSPENDED: nasce parado (proc_hold); SIGCONT retoma */
typedef struct {
    int kind, a, b, flags;
    unsigned mode;
    char path[256];
} mos_spawn_fa_t;
typedef struct {
    unsigned long long argv;
    unsigned long long envp;
    unsigned long long acts;     /* mos_spawn_fa_t[nacts] no pai */
    unsigned int nacts;
    unsigned int flags;
    unsigned int sigdef;    /* bits no número do mOS; extra & 1 = POSIX_SPAWN_SETSIGDEF */
    unsigned int sigmask;   /* extra & 2 = POSIX_SPAWN_SETSIGMASK */
    unsigned int extra;     /* 1 sigdef, 2 sigmask, 4 RESETIDS */
} mos_spawn_vec_t;

/* SYS_MACH_MSG: os argumentos do mach_msg não cabem nos 5 registradores */
typedef struct {
    unsigned long long msg;
    unsigned int option, send_size, rcv_size, rcv_name, timeout, notify;
} mos_mach_msg_args_t;

/* SYS_MACH_PORT: operação em rdi, vetor u64 a[8] (entrada e saída) em rsi */
enum {
    MACH_OP_ALLOCATE = 1,   /* a0 = right, a1 = nome desejado (0 = qualquer) -> a2 = nome */
    MACH_OP_DEALLOCATE,     /* a0 = nome */
    MACH_OP_MOD_REFS,       /* a0 = nome, a1 = right, a2 = delta */
    MACH_OP_INSERT_RIGHT,   /* a0 = nome, a1 = poly, a2 = disposição */
    MACH_OP_TYPE,           /* a0 = nome -> a1 = MACH_PORT_TYPE_* */
    MACH_OP_DESTROY,        /* a0 = nome */
    MACH_OP_GET_REFS,       /* a0 = nome, a1 = right -> a2 = urefs */
    MACH_OP_INSERT_MEMBER,  /* a0 = porta, a1 = conjunto */
    MACH_OP_EXTRACT_MEMBER, /* a0 = porta, a1 = conjunto */
    MACH_OP_MOVE_MEMBER,    /* a0 = porta, a1 = conjunto (0 = sai do conjunto atual) */
    MACH_OP_NOTIFY,         /* a0 = nome, a1 = variante, a2 = sync, a3 = notify, a4 = disposição -> a5 = anterior */
    MACH_OP_SET_ATTR,       /* a0 = nome, a1 = flavor, a2 = valor (qlimit) */
    MACH_OP_STATUS,         /* a0 = nome -> a1 = msgcount, a2 = seqno, a3 = qlimit, a4 = srights, a5 = sorights, a6 = mscount, a7 = conjunto */
    MACH_OP_SET_CONTEXT,    /* a0 = nome, a1 = contexto */
    MACH_OP_GET_CONTEXT,    /* a0 = nome -> a1 = contexto */
    MACH_OP_PENDING,        /* a0 = nome -> a1 = mensagens na fila, a2 = nome do membro com mensagem (conjuntos) */
    MACH_OP_WAIT,           /* a0 = nome, a1 = prazo em ms (~0 = sem prazo): bloqueia até haver mensagem, sem receber */
    MACH_OP_PEEK,           /* a0 = nome -> a1 = tamanho, a2 = seqno, a3 = id */
    MACH_OP_DESTRUCT,       /* a0 = nome, a1 = delta de envio (<= 0) */
    MACH_OP_EXTRACT_RIGHT,  /* a0 = nome, a1 = disposição -> a2 = nome novo, a3 = tipo */
    MACH_OP_GET_SPECIAL,    /* a0 = qual (TASK_*_PORT) -> a1 = nome */
    MACH_OP_SET_SPECIAL,    /* a0 = qual, a1 = nome */
    MACH_OP_SPAWN_SPECIAL,  /* a0 = qual (4 = bootstrap), a1 = nome: porta especial do PRÓXIMO filho (posix_spawnattr_setspecialport_np) */
    MACH_OP_CONSTRUCT,      /* a0 = flags MPO_*, a1 = qlimit, a2 = contexto -> a3 = nome */
    /* fileports: um descritor que viaja como direito de envio (o Mojo do Chromium passa arquivos assim) */
    MACH_OP_FILEPORT_MAKE,  /* a0 = fd -> a1 = nome (envio de uma porta que guarda uma cópia do descritor) */
    MACH_OP_FILEPORT_FD,    /* a0 = nome -> a1 = fd novo neste processo (mesmo arquivo/pipe, mesmo modo) */
    /* mach_port_names / mach_port_space_info (docs/darwin-bsd-mach.md, F3) */
    MACH_OP_NAMES,          /* a0 = mos_mach_name_t *buf (0 = só contar), a1 = cap -> a2 = quantidade de nomes no espaço */
};
typedef struct { unsigned int name, type, srefs, drefs; } mos_mach_name_t;   /* type = MACH_PORT_TYPE_* do XNU */

/* SYS_MACH_BOOTSTRAP */
enum { MACH_BS_CHECK_IN = 1, MACH_BS_LOOK_UP, MACH_BS_REGISTER,
       MACH_BS_RESERVE };   /* launchd: guarda o direito de receber até o check_in do daemon; volta a ele quando o daemon morre */

/* SYS_MACH_VM */
enum {
    MACH_VM_MAKE_ENTRY = 1, /* a0 = tamanho, a1 = deslocamento/endereço, a2 = perm, a3 = pai -> a4 = nome, a5 = tamanho */
    MACH_VM_MAP,            /* a0 = endereço (entrada se fixo), a1 = tamanho, a2 = flags, a3 = objeto, a4 = deslocamento, a5 = prot -> a0 */
    MACH_VM_ENTRY_INFO,     /* a0 = objeto -> a1 = tamanho */
    MACH_VM_PROTECT = 16,   /* (16+: longe das MACH_VM_CA_* da sessão CoreAnimation, 4..) */
                            /* a0 = endereço, a1 = tamanho, a2 = prot (VM_PROT_*): registra a proteção (mprotect) */
    MACH_VM_REGION = 17,    /* a0 = endereço -> a1 = início, a2 = tamanho, a3 = prot, a4 = prot máxima */
    MACH_VM_JIT_WPROTECT = 18, /* a0 = página, a1 = 1 tira a escrita / 0 devolve / 2 consulta -> a2 = resultado
                            * (rede de SMC do JIT do tradutor arm64, userland/a64rt: proteção de verdade na PTE; páginas
                            * COW não entram; a escrita do programa vira SIGBUS para o runtime) */
    MACH_VM_REMAP = 19,     /* a0 = dst (0 = o kernel escolhe), a1 = tamanho, a2 = src. Mesmas páginas físicas,
                            * as duas graváveis. -> a0 = dst. O a64rt registra o par (A64RT_SYS_JIT_ALIAS). */
    MACH_VM_CA_ALLOC = 4,   /* () -> a0 = id de CAContext, único no sistema */
    MACH_VM_CA_PUBLISH,     /* a0 = id, a1 = nome da entrada de memória -> a2 = geração */
    MACH_VM_CA_GEN,         /* a0 = id -> a1 = geração (0 = ninguém publicou) */
    MACH_VM_CA_LOOKUP,      /* a0 = id -> a1 = nome (envio), a2 = tamanho, a3 = geração */
    MACH_VM_CA_DROP,        /* a0 = id: o dono tira o contexto do registro */
    /* ---- outras tasks e threads (crashpad, profiler, hang watcher). Quem tem a porta da task pode tudo nela, como
     * no XNU. "task" é 0x103 (a própria), ou um nome recebido numa mensagem (a 0x103 de outro processo vira porta de
     * task com o pid dele). "thread" é 0x1000 + tid da própria, ou um nome de porta de thread recebido/listado. */
    MACH_VM_TASK_RW = 32,   /* a0 = task, a1 = endereço nela, a2 = buffer local, a3 = tamanho, a4 = 0 lê / 1 escreve */
    MACH_VM_TASK_REGION,    /* a0 = task, a1 = endereço -> a1 = início, a2 = tamanho, a3 = prot, a4 = prot máxima */
    MACH_VM_TASK_PID,       /* a0 = task -> a1 = pid */
    MACH_VM_TASK_THREADS,   /* a0 = task, a1 = buffer de u32, a2 = capacidade -> a3 = threads (nomes de porta) */
    MACH_VM_TASK_SUSPEND,   /* a0 = task, a1 = 1 suspende / 0 retoma (todas as threads, contador do Mach) */
    MACH_VM_THREAD_CTL,     /* a0 = thread, a1 = MOS_THR_*, a2 = argumento (buffer de regs) -> a3 = resultado */
    MACH_VM_EXC_SET,        /* a0 = task ou thread, a1 = máscara (1 << EXC_*), a2 = porta (0 = tira), a3 = behavior,
                             * a4 = flavor, a5 = 1 se a0 é thread */
    MACH_VM_EXC_GET,        /* a0 = task ou thread, a1 = máscara, a2 = buffer de mos_exc_port_t, a3 = capacidade,
                             * a5 = 1 se thread -> a4 = entradas (uma por porta distinta, com a máscara somada) */
};
typedef struct { unsigned mask, port, behavior, flavor; } mos_exc_port_t;

#define MOS_O_RDONLY 0x0000
#define MOS_O_WRONLY 0x0001
#define MOS_O_RDWR   0x0002
#define MOS_O_CREAT  0x0040
#define MOS_O_TRUNC  0x0200
#define MOS_O_APPEND 0x0400
#define MOS_O_NOCTTY 0x0100      /* abrir um terminal não o torna o terminal de controle */
#define MOS_O_NONBLOCK 0x0800    /* leitura/escrita que esperaria devolve -EAGAIN (o kernel só consulta em terminais;
                                    nos pipes o libSystem decide pelo SYS_FSTAT) */
#define MOS_O_CLOEXEC 0x1000000  /* valor do macOS: o fd fecha no execve */
#define MOS_IMG_RDONLY (1ull << 62)  /* SYS_IMGATTACH, no cap: hdiutil attach -readonly */
#define MOS_WNOHANG    1         /* SYS_WAITPID: não bloqueia (devolve 0) */
#define MOS_WUNTRACED  2         /* também informa filho parado (status (sinal << 8) | 0x7f) */
#define MOS_WCONTINUED 0x10      /* também informa filho que voltou a rodar (WIFCONTINUED: sinal 19) */

/* sinais (números do Linux/BSD para os comuns) */
#define MOS_SIGHUP   1
#define MOS_SIGINT   2
#define MOS_SIGQUIT  3
#define MOS_SIGILL   4
#define MOS_SIGFPE   8
#define MOS_SIGKILL  9
#define MOS_SIGUSR1 10
#define MOS_SIGSEGV 11
#define MOS_SIGUSR2 12
#define MOS_SIGPIPE 13
#define MOS_SIGALRM 14
#define MOS_SIGTERM 15
#define MOS_SIGURG  16
#define MOS_SIGCHLD 17
#define MOS_SIGTSTP 18           /* os de terminal têm os números do macOS (o libSystem só troca USR1/USR2/CHLD/STOP/BUS/SYS) */
#define MOS_SIGCONT 19
#define MOS_SIGSTOP 20
#define MOS_SIGTTIN 21
#define MOS_SIGTTOU 22
#define MOS_SIGIO   23
#define MOS_SIGWINCH 28
#define MOS_SIGINFO 29
#define MOS_NSIG    32
#define MOS_SIG_DFL 0
#define MOS_SIG_IGN 1
#define MOS_SIGTRAP  5           /* int3 / passo a passo */
#define MOS_SIGABRT  6
#define MOS_SIGBUS  30           /* números do kernel: o libSystem troca BUS 10 <-> 30 e SYS 12 <-> 31 (bijeção em libc.c) */
#define MOS_SIGSYS  31

/* SYS_SIG: sinais POSIX (kernel/proc/process.c, bloco "sinais"; libSystem: libc.c). Conjuntos são u32 com o bit
 * (1 << sinal) na numeração do kernel. Cada thread tem máscara e pendentes próprios; o processo tem as ações e
 * os pendentes de kill() (vão para qualquer thread que não os bloqueie). A entrega acontece na volta ao ring 3:
 * o kernel monta na pilha (ou na sigaltstack, com SA_ONSTACK) um quadro com siginfo, ucontext e mcontext no
 * layout do Darwin x86-64 (mos_ucontext_t abaixo) e:
 *   - com trampolim (ação instalada por MOS_SIGOP_ACTION com tramp != 0, o caso do libSystem): desvia para
 *     tramp(handler, estilo, sinal, siginfo*, ucontext*) como o _sigtramp do macOS; estilo 1 = UC_TRAD, 30 =
 *     UC_FLAVOR (SA_SIGINFO). O trampolim chama o tratador e volta por MOS_SIGOP_RETURN(ucontext*).
 *   - sem trampolim (SYS_SIGACTION antigo, userland/mos.h): chama handler(sinal, siginfo*, ucontext*) com o
 *     restorer como endereço de retorno; o restorer chama SYS_SIGRETURN.
 * A volta restaura registradores, FPU/SSE (o __fs é a imagem FXSAVE) e a máscara de uc_sigmask; quem mexer no
 * mcontext (ex.: __ss.__rip) retoma noutro ponto. Uma syscall bloqueante interrompida devolve -MOS_EINTR, ou é
 * refeita do zero se a ação tem SA_RESTART (read/write de pipe e terminal, wait/waitpid, futex). Faltas (#PF,
 * #GP, #DE, #UD...) viram SIGSEGV/SIGBUS/SIGFPE/SIGILL/SIGTRAP com si_addr; bloqueadas ou sem tratador, matam. */
enum {
    MOS_SIGOP_ACTION = 1,  /* (sinal, const mos_sigaction_t *nova, mos_sigaction_t *antiga) -> 0 */
    MOS_SIGOP_MASK,        /* (como, const u32 *conjunto, u32 *antigo) -> 0       máscara da thread (MOS_SIG_BLOCK...) */
    MOS_SIGOP_PENDING,     /* (u32 *saída) -> 0                                  pendentes da thread e do processo */
    MOS_SIGOP_SUSPEND,     /* (máscara) -> -MOS_EINTR                            troca a máscara e espera um tratador rodar */
    MOS_SIGOP_ALTSTACK,    /* (const mos_sigstack_t *nova, mos_sigstack_t *antiga) -> 0 */
    MOS_SIGOP_RETURN,      /* (mos_ucontext_t *) -> não volta                    fim do tratador (trampolim) */
    MOS_SIGOP_TKILL,       /* (tid, sinal) -> 0                                  pthread_kill: uma thread do mesmo processo */
    MOS_SIGOP_WAIT,        /* (conjunto, mos_siginfo_t *saída, prazo ms; ~0 = sem) -> sinal | -MOS_EAGAIN (prazo) | -MOS_EINTR */
};
#define MOS_SIG_BLOCK   1        /* valores do macOS */
#define MOS_SIG_UNBLOCK 2
#define MOS_SIG_SETMASK 3
/* SYS_PIPE: 2º argumento que pede um par bidirecional (socketpair) em vez de um pipe; mágico porque o SYS1 dos programas
 * que chamam SYS_PIPE com um argumento só deixa lixo no rsi */
#define MOS_PIPE_SOCKPAIR 0x534F434B50414952ULL   /* "SOCKPAIR" */
/* SYS_DUP2(fd, MOS_DUP_ANY, mínimo): dup()/F_DUPFD. O kernel escolhe o menor fd livre >= mínimo (>= 3) e copia na mesma
 * syscall; escolher no libSystem e chamar dup2 depois deixava outra thread abrir aquele número no meio, e o dup2 o
 * substituía em silêncio */
#define MOS_DUP_ANY 0x7FFFFFFF
#define MOS_SA_ONSTACK   0x0001  /* flags de sa_flags: valores do macOS */
#define MOS_SA_RESTART   0x0002
#define MOS_SA_RESETHAND 0x0004
#define MOS_SA_NOCLDSTOP 0x0008
#define MOS_SA_NODEFER   0x0010
#define MOS_SA_NOCLDWAIT 0x0020
#define MOS_SA_SIGINFO   0x0040
#define MOS_SS_ONSTACK   1
#define MOS_SS_DISABLE   4
typedef struct { unsigned long long handler, tramp; unsigned int mask, flags; } mos_sigaction_t;
typedef struct { unsigned long long sp, size; int flags, pad; } mos_sigstack_t;   /* stack_t do Darwin (ss_sp, ss_size, ss_flags) */
/* layout do Darwin x86-64: __siginfo (104), __darwin_ucontext (56), __darwin_mcontext64 (712) */
typedef struct {
    int si_signo, si_errno, si_code, si_pid;
    unsigned int si_uid; int si_status;
    unsigned long long si_addr, si_value;
    long long si_band; unsigned long long pad[7];
} mos_siginfo_t;
typedef struct {
    unsigned long long rax, rbx, rcx, rdx, rdi, rsi, rbp, rsp, r8, r9, r10, r11, r12, r13, r14, r15, rip, rflags, cs, fs, gs;
} mos_thread_state_t;            /* x86_thread_state64_t */
typedef struct {
    unsigned short trapno, cpu; unsigned int err; unsigned long long faultvaddr;   /* __es: x86_exception_state64_t */
    mos_thread_state_t ss;
    int fpu_reserved[2]; unsigned char fx[512]; int fpu_reserved1;   /* __fs: x86_float_state64_t (a imagem FXSAVE) */
    int pad;
} mos_mcontext_t;
typedef struct {
    int uc_onstack; unsigned int uc_sigmask;
    mos_sigstack_t uc_stack;
    unsigned long long uc_link, uc_mcsize, uc_mcontext;   /* uc_mcontext aponta para o mos_mcontext_t */
} mos_ucontext_t;
#define MOS_SI_USER     0x10001  /* si_code (valores do macOS) */
#define MOS_SI_QUEUE    0x10002
#define MOS_SI_TIMER    0x10003
#define MOS_SI_KERNEL   0x80     /* gerado pelo kernel (job control do terminal) */
#define MOS_SEGV_MAPERR 1
#define MOS_SEGV_ACCERR 2
#define MOS_BUS_ADRALN  1
#define MOS_BUS_ADRERR  2
#define MOS_FPE_INTDIV  7
#define MOS_FPE_FLTINV  5
#define MOS_ILL_ILLOPC  1
#define MOS_TRAP_BRKPT  1
#define MOS_CLD_EXITED    1
#define MOS_CLD_KILLED    2
#define MOS_CLD_STOPPED   5      /* SIGCHLD: filho parou (si_status = sinal, número do kernel) */
#define MOS_CLD_CONTINUED 6      /* SIGCHLD: filho voltou (si_status = SIGCONT) */

/* SYS_DYLD: carregador Mach-O em tempo de execução (kernel/compat/macho.c, userland/libsystem/dlfcn.c).
 * Imagens são índices (0 = executável, na ordem de carga). Só processos Mach-O; senão -EINVAL. */
enum {
    MOS_DYLD_OPEN = 1, /* (path, mos_dyld_open_t*, endereço de quem chamou) -> índice | 0x10000 (libSystem) | -errno
                          carrega MH_DYLIB/MH_BUNDLE e dependências; @rpath/@loader_path relativos a quem chamou */
    MOS_DYLD_SYM,      /* (handle, nome C sem "_", endereço de quem chamou) -> endereço ou 0 */
    MOS_DYLD_CLOSE,    /* (índice) -> 1 se caiu a última referência (a imagem continua mapeada); 0 caso contrário */
    MOS_DYLD_COUNT,    /* () -> número de imagens */
    MOS_DYLD_IMAGE,    /* (índice, buf, cap) -> endereço do cabeçalho Mach-O (0 = não existe); buf recebe o caminho */
    MOS_DYLD_FIND,     /* (endereço) -> índice da imagem que o contém ou -ESRCH */
    MOS_DYLD_ERROR,    /* (buf, cap) -> tamanho da mensagem do último erro */
};
#define MOS_RTLD_NOLOAD    0x10      /* flags de mos_dyld_open_t (valores do macOS) */
#define MOS_RTLD_NEXT      (-1)      /* handles especiais do dlsym */
#define MOS_RTLD_DEFAULT   (-2)
#define MOS_RTLD_SELF      (-3)
#define MOS_RTLD_MAIN_ONLY (-5)
typedef struct {
    unsigned long long flags;            /* entrada: RTLD_* */
    unsigned long long inits, ninits;    /* saída: inicializadores das imagens novas (ponteiros absolutos, em ordem) */
    unsigned long long objc, nobjc;      /* saída: seções ObjC {addr, size, kind}[nobjc] para cx_objc_init_image */
    unsigned long long first, nnew;      /* saída: índices das imagens novas: [first, first + nnew) */
} mos_dyld_open_t;

/* SYS_NET: a pilha TCP/DNS do kernel (kernel/net) para os sockets AF_INET do libSystem (userland/libsystem/sockets.c).
 * Tudo é não-bloqueante: quem chama espera (SYS_SLEEP) e pergunta de novo. Conexões são do processo que as abriu
 * e fecham quando ele sai. IPs em ordem de host (10.0.2.15 = 0x0A00020F). */
enum {
    MOS_NET_RESOLVE = 1, /* (nome, u32 *ip) -> 1 pronto, 0 pendente, -1 falha     registros A, com cache */
    MOS_NET_CONNECT,     /* (ip, porta) -> conexão | -errno                     inicia o SYN */
    MOS_NET_STATE,       /* (conexão) -> MOS_NET_ST_*                            */
    MOS_NET_SEND,        /* (conexão, buf, n) -> bytes aceitos (0 = buffer cheio) | -errno */
    MOS_NET_RECV,        /* (conexão, buf, max) -> bytes; 0 = nada ainda; -1 = fim (fechada e vazia) */
    MOS_NET_CLOSE,       /* (conexão) -> 0 */
    MOS_NET_INFO,        /* (u32 out[4]) -> 1 se a rede está configurada: ip, máscara, gateway, dns */
    MOS_NET_AVAIL,       /* (conexão) -> bytes recebidos esperando leitura (>= 0) | -errno */
    /* TLS do kernel (net/tls.c) sobre um canal de memória, para o SecureTransport do libSystem (security.c): o app
     * move os bytes cifrados pelas próprias callbacks; o kernel faz o handshake, valida a cadeia e cifra. */
    MOS_NET_TLS_NEW,       /* (sni) -> sessão | -errno */
    MOS_NET_TLS_FEED,      /* (sessão, buf, n) -> bytes aceitos; n = 0 marca o fim do fluxo de entrada */
    MOS_NET_TLS_DRAIN,     /* (sessão, buf, max) -> bytes cifrados a enviar */
    MOS_NET_TLS_HANDSHAKE, /* (sessão) -> 1 pronto, 0 precisa de mais entrada, -1 erro */
    MOS_NET_TLS_SEND,      /* (sessão, buf, n) -> bytes aceitos | -1 */
    MOS_NET_TLS_RECV,      /* (sessão, buf, max) -> bytes; 0 = precisa de mais entrada; -1 = fim ou erro */
    MOS_NET_TLS_ERROR,     /* (sessão, buf, max) -> tamanho da mensagem de erro */
    MOS_NET_TLS_FREE,      /* (sessão, buf, max) -> bytes finais (close_notify) copiados para buf */
    MOS_NET_TLS_ROOTS,     /* (buf, max) -> tamanho do PEM das raízes da Mozilla (buf = 0: só o tamanho) */
    /* IPv6, servidor TCP e laço local (kernel/net/ipv6.c, tcp.c). Endereços: 16 bytes em ordem de rede; IPv4 vai
     * mapeado (::ffff:a.b.c.d). */
    MOS_NET_RESOLVE6,      /* (nome, u8 out[16]) -> 1 pronto, 0 pendente, -1 falha     registros AAAA */
    MOS_NET_CONNECT6,      /* (u8 *end16, porta) -> conexão | -errno (-MOS_ECONNREFUSED: local sem escuta) */
    MOS_NET_LISTEN,        /* (u8 *end16 ou 0, porta (0 = efêmera), backlog | famílias MOS_NET_L_* << 16) -> ouvinte | -errno */
    MOS_NET_ACCEPT,        /* (ouvinte) -> conexão | -MOS_EAGAIN (nenhuma pronta); MOS_NET_AVAIL no ouvinte = prontas */
    MOS_NET_ADDRS,         /* (conexão ou ouvinte, mos_net_addrs_t *) -> 0 */
    MOS_NET_INFO6,         /* (mos_net6_info_t *) -> 1 se há IPv6 global com roteador padrão */
    MOS_NET_ICMP_SEND,     /* (u8 *end16, msg, n) -> n | -errno   eco (tipo 8/128) montado pelo app; o kernel soma */
    MOS_NET_ICMP_RECV,     /* (id, buf, max) -> bytes: 16 de origem + a resposta de eco; 0 = nada */
    /* UDP para os apps (kernel/net/userudp.c): sockets SOCK_DGRAM do libSystem (sockets_udp.inc). IPv4 e IPv6,
     * unicast, broadcast, multicast de saída e laço local. Datagramas de até 1472 bytes (IPv4) / 1452 (IPv6), sem
     * fragmentação; maiores dão -MOS_EMSGSIZE. */
    MOS_NET_UDP_OPEN,      /* (famílias MOS_NET_L_*) -> socket | -errno */
    MOS_NET_UDP_BIND,      /* (socket, u8 *end16 ou 0, porta (0 = efêmera)) -> porta local | -MOS_EADDRINUSE */
    MOS_NET_UDP_SENDTO,    /* (socket, mos_net_dgram_t *) -> bytes | -errno           sem bind: porta efêmera */
    MOS_NET_UDP_RECVFROM,  /* (socket, mos_net_dgram_t *) -> bytes copiados (len = tamanho real) | -MOS_EAGAIN fila vazia */
    MOS_NET_UDP_AVAIL,     /* (socket) -> tamanho do próximo datagrama | -1 fila vazia */
    MOS_NET_UDP_CLOSE,     /* (socket) -> 0 */
    MOS_NET_UDP_ADDRS,     /* (socket, mos_net_addrs_t *) -> 0          endereço e porta locais */
    MOS_NET_TLS_CERTS,     /* (sessão, buf, max) -> tamanho da cadeia. buf 0: só o tamanho.
                            * u32 quantidade, depois u32 tamanho + DER de cada certificado. */
    MOS_NET_TLS_ALPN,      /* (sessão, lista, n) -> 0 | -errno   lista ALPN no formato do fio, antes do 1º HANDSHAKE */
    MOS_NET_TLS_INFO,      /* (sessão, mos_net_tls_info_t *) -> 0 | -errno   versão, cifra e ALPN escolhidos */
    MOS_NET_IFLIST,        /* (mos_net_if_t *buf, max) -> quantidade de placas (buf 0: só conta). Ordem de registro. */
    MOS_NET_TLS_IDENTITY,  /* (sessão, buf, n) -> 0 | -errno   certificado de cliente, antes do 1º HANDSHAKE.
                            * buf = u32 tamanho da cadeia (BE) + cadeia (formato de MOS_NET_TLS_CERTS) + chave privada
                            * (DER PKCS#1/SEC1/PKCS#8 ou X9.63 04||X||Y||K) */
    MOS_NET_TLS_NOVERIFY,  /* (sessão, 1/0) -> 0 | -errno   antes do 1º HANDSHAKE: o kernel não valida a cadeia; o
                            * SecureTransport valida com a de MOS_NET_TLS_CERTS (SSLSetEnableCertVerify, AllowsAnyRoot...) */
};
#define MOS_NET_IF_LINK   1  /* mos_net_if_t.flags: cabo/associação de pé */
#define MOS_NET_IF_ACTIVE 2  /* é a interface por onde a pilha fala (ip/máscara/gateway/dns valem) */
#define MOS_NET_IF_WIFI   4  /* 802.11 */
#define MOS_NET_IF_CONF   8  /* configurada por DHCP */
#define MOS_NET_IF_V6     16 /* ll6 válido; global6 vale com MOS_NET_IF_V6G */
#define MOS_NET_IF_V6G    32
typedef struct {
    char name[48];               /* nome do driver ("Wi-Fi (wlan0)", "Realtek RTL8168"...) */
    unsigned char mac[6], pad[2];
    unsigned int flags;
    unsigned int ip, mask, gw, dns;            /* ordem de host; só na ativa */
    unsigned char ll6[16], global6[16];        /* só na ativa */
    unsigned int prefix6, pad2;
    unsigned long long rx_bytes, tx_bytes, rx_packets, tx_packets;   /* só na ativa */
} mos_net_if_t;
typedef struct {
    unsigned int version;        /* 0x0304 (1.3), 0x0303 (1.2), 0 = handshake não terminou */
    unsigned int suite;          /* código IANA da cifra */
    char alpn[33];               /* protocolo ALPN escolhido, "" = nenhum */
    char pad[7];
} mos_net_tls_info_t;
#define MOS_EMSGSIZE 40
#define MOS_NET_DG_PEEK  1     /* mos_net_dgram_t.flags na entrada: não tira da fila */
#define MOS_NET_DG_TRUNC 2     /* na saída: o datagrama era maior que cap (o resto foi descartado, como no BSD) */
typedef struct {
    unsigned char addr[16];      /* destino (SENDTO) ou origem (RECVFROM); IPv4 mapeado */
    unsigned short port, pad;
    unsigned int len, cap;       /* SENDTO: len = bytes; RECVFROM: cap = espaço, len = tamanho real */
    unsigned long long buf;
    int flags, pad2;
} mos_net_dgram_t;
enum { MOS_NET_ST_CLOSED, MOS_NET_ST_CONNECTING, MOS_NET_ST_OPEN, MOS_NET_ST_PEER_CLOSED, MOS_NET_ST_ERROR };
#define MOS_NET_L_V4 1     /* MOS_NET_LISTEN: aceita IPv4 */
#define MOS_NET_L_V6 2     /* aceita IPv6 */
typedef struct { unsigned char lip[16], rip[16]; unsigned short lport, rport; } mos_net_addrs_t;
#define MOS_NET6_LL     1  /* mos_net6_info_t.flags */
#define MOS_NET6_GLOBAL 2
#define MOS_NET6_ROUTER 4
#define MOS_NET6_DNS    8
typedef struct { unsigned char ll[16], global[16], router[16], dns[16]; unsigned flags, prefix_len; } mos_net6_info_t;
#define MOS_ENETUNREACH 51
#define MOS_ECONNREFUSED 61
#define MOS_EADDRINUSE 48
#define MOS_EADDRNOTAVAIL 49

/* SYS_TTY: pseudoterminais (kernel/proc/pty.c; libSystem: userland/libsystem/pty.c).
 * SYS_OPEN de "/dev/ptmx" cria um par e devolve o mestre; "/dev/ttysNNN" abre o escravo (depois do unlockpt);
 * "/dev/tty" abre o terminal de controle. Um líder de sessão sem terminal que abre um escravo sem
 * MOS_O_NOCTTY o adota (como no macOS: é o que o spawn-helper do node-pty faz). Escrever no mestre é digitar
 * (disciplina de linha: ICANON, ECHO, ISIG, ICRNL...); o que o escravo escreve sai lido no mestre (OPOST/ONLCR).
 * SYS_FSTAT num terminal: is_dir = 5, size = bytes que um read devolve agora, mtime = 1 se o read devolveria
 * fim de arquivo (a outra ponta fechou, ou ^D numa linha vazia). Sessões e grupos seguem o POSIX; filhos do
 * kernel e do init começam uma sessão própria (como os jobs do launchd). */
enum {
    MOS_TTY_IOCTL = 1,   /* (fd, pedido, arg) -> 0 | -errno     pedidos ioctl do macOS (TIOCGETA, TIOCSWINSZ, TIOCSCTTY,
                            TIOCPTYGNAME, FIONREAD...); -MOS_ENOTTY se o fd não é terminal, -MOS_EBADF se não é do kernel */
    MOS_TTY_NAME,        /* (fd, buf, cap) -> tamanho            "/dev/ttysNNN" (escravo ou mestre de um par) */
    MOS_TTY_SETFL,       /* (fd, nonblock) -> 0                  liga/desliga MOS_O_NONBLOCK num fd do kernel (fcntl F_SETFL) */
    MOS_TTY_SETSID,      /* () -> sid                            -MOS_EPERM se já é líder de grupo */
    MOS_TTY_SETPGID,     /* (pid, pgid) -> 0                     0 = o próprio / o pid */
    MOS_TTY_GETPGID,     /* (pid) -> pgid                        pid 0 = o próprio */
    MOS_TTY_GETSID,      /* (pid) -> sid */
    MOS_TTY_KILLPG,      /* (pgrp, sinal) -> 0 | -MOS_ESRCH      pgrp 0 = o grupo de quem chama; sinal 0 só pergunta */
    MOS_TTY_PROCINFO,    /* (pid, i32 out[4]) -> 0               pgid, sid, terminal de controle (índice ou -1), grupo
                            em primeiro plano dele (ou -1): o sysctl KERN_PROC (e_pgid, e_tdev, e_tpgid) */
};
#define MOS_PTY_MAX 64           /* pares simultâneos: /dev/ttys000..063 */
#define MOS_EPERM   1
#define MOS_EINTR   4
#define MOS_EIO     5
#define MOS_ENXIO   6
#define MOS_EACCES 13
#define MOS_ENOTTY 25

#define MOS_SEEK_SET 0
#define MOS_SEEK_CUR 1
#define MOS_SEEK_END 2

#define MOS_ENOENT  2
#define MOS_EBADF   9
#define MOS_ENOMEM 12
#define MOS_EFAULT 14
#define MOS_EEXIST 17
#define MOS_EISDIR 21
#define MOS_EINVAL 22
#define MOS_EMFILE 24
#define MOS_ENOSPC 28
#define MOS_ESRCH   3
#define MOS_ECHILD 10
#define MOS_ENOTDIR 20
#define MOS_ENOTEMPTY 66   /* valores do macOS */
#define MOS_EPIPE  32
#define MOS_ESPIPE 29            /* pread/pwrite num pipe */
#define MOS_EAGAIN 35            /* valores do macOS */
#define MOS_ETIMEDOUT 60
#ifndef MOS_EINPROGRESS
#define MOS_EINPROGRESS 36       /* MOS_WEB_EVAL: o script parou num diálogo; o resultado chega com MOS_WEB_EV_EVALDONE */
#endif
#define MOS_EBUSY  16            /* SYS_THREADCTL GETSTATE: a thread ainda não parou */
#define MOS_ENXIO  6             /* open() de um caminho que é socket AF_UNIX */
#define MOS_ENOTSOCK 38
#define MOS_EMSGSIZE 40
#define MOS_EPROTOTYPE 41
#define MOS_ENOPROTOOPT 42
#define MOS_EPROTONOSUPPORT 43
#define MOS_EOPNOTSUPP 45
#define MOS_EAFNOSUPPORT 47
#define MOS_EADDRINUSE 48
#define MOS_EISCONN 56
#define MOS_ENOTCONN 57
#define MOS_ECONNREFUSED 61
#define MOS_ECONNRESET 54
#define MOS_ENAMETOOLONG 63

/* SYS_UNIX (61). rdi = operação, os demais registros são os argumentos (rsi, rdx, r10, r8).
 * O descritor devolvido é um fd do processo (0..PROC_MAX_FDS-1), kind FD_UNIX. read/write/poll
 * passam por SYS_READ, SYS_WRITE e SYS_FSTAT (is_dir 6). O layout de msghdr e cmsghdr é o do
 * Darwin LP64. Contrato para quem consome (XPC, AX): docs/af-unix.md. */
enum {
    MOS_UNIX_SOCKET = 1,    /* (domínio, tipo, protocolo) -> fd. domínio 1. tipo: bit baixo = 1 stream ou 2 dgram;
                             * bits 0x800, 0x10000000 e 0x40000000 = não-bloqueante; 0x80000, 0x20000000 e 0x80000000 = CLOEXEC */
    MOS_UNIX_BIND,          /* (fd, sockaddr_un *, len) -> 0 */
    MOS_UNIX_LISTEN,        /* (fd, backlog) -> 0. backlog limitado a 32 */
    MOS_UNIX_ACCEPT,        /* (fd, sockaddr_un *, len *) -> fd */
    MOS_UNIX_CONNECT,       /* (fd, sockaddr_un *, len) -> 0. fila cheia e não-bloqueante: -EAGAIN (não há EINPROGRESS) */
    MOS_UNIX_SHUTDOWN,      /* (fd, how) -> 0. how 0 = leitura, 1 = escrita, 2 = as duas */
    MOS_UNIX_SOCKNAME,      /* (fd, sockaddr_un *, len *) -> 0 */
    MOS_UNIX_PEERNAME,      /* (fd, sockaddr_un *, len *) -> 0 */
    MOS_UNIX_PAIR,          /* (tipo, protocolo, int out[2]) -> 0. as duas pontas nascem conectadas */
    MOS_UNIX_SENDMSG,       /* (fd, msghdr *, flags) -> bytes. flags: PEEK não se aplica; DONTWAIT 0x80, NOSIGNAL 0x80000 */
    MOS_UNIX_RECVMSG,       /* (fd, msghdr *, flags) -> bytes. PEEK 0x2 não consome nem entrega SCM_RIGHTS */
    MOS_UNIX_GETSOCKOPT,    /* (fd, mos_unix_sockopt_t *) -> 0. SOL_SOCKET e SOL_LOCAL */
};

/* getsockopt: o bloco vai e volta. len é a capacidade na entrada e o tamanho gravado na saída. */
typedef struct {
    int level, name;
    unsigned len;
    void *val;
} mos_unix_sockopt_t;

typedef struct {
    int pid, ppid, state;     /* state: 0 pronto, 1 rodando, 2 dormindo, 3 esperando */
    int pad;
    unsigned long long mem_kb, cpu_ms;
    char name[32];
} mos_procinfo_t;

typedef struct {
    unsigned long long size;
    unsigned long long is_dir; /* 0 arquivo, 1 pasta, 2/3 pipe (leitura/escrita), 4 /dev/null, 5 terminal (SYS_TTY),
                                * 6 socket AF_UNIX (só no fstat do descritor; o stat do caminho continua 0) */
    long long mtime;          /* segundos desde 1970 (0 = desconhecido) */
    unsigned mode;            /* permissão (12 bits). 0 no struct zerado de pipe não entra no st_mode. */
} mos_stat_t;

/* SYS_LS: o banco do Launch Services fica no kernel (kernel/compat/launchsvc.c); o libSystem (openurl.c) faz as
 * APIs LS*, UTType e NSWorkspace sobre ele. Pedido e resposta no mesmo bloco. Listas em out: uma linha por app,
 * "identificador\tcaminho do .app (vazio = app do sistema)\tnome". Resultado < 0 = não achou / erro. */
enum {
    MOS_LS_DEFAULT_SCHEME = 1, /* key = esquema -> out = uma linha */
    MOS_LS_ALL_SCHEME,         /* key = esquema -> out = linhas, o padrão primeiro */
    MOS_LS_DEFAULT_TYPE,       /* key = UTI, roles -> out = uma linha */
    MOS_LS_ALL_TYPE,           /* key = UTI, roles */
    MOS_LS_DEFAULT_FILE,       /* key = caminho, roles */
    MOS_LS_ALL_FILE,           /* key = caminho, roles */
    MOS_LS_SET_SCHEME,         /* key = esquema, key2 = identificador; http/https: o sistema pergunta ao usuário */
    MOS_LS_SET_TYPE,           /* key = UTI, key2 = identificador, roles */
    MOS_LS_TYPE_FOR_TAG,       /* key = etiqueta, key2 = classe ("public.filename-extension"...), key3 = conformidade -> out = UTI */
    MOS_LS_TAG_FOR_TYPE,       /* key = UTI, key2 = classe -> out = etiquetas, uma por linha (a preferida primeiro) */
    MOS_LS_CONFORMS,           /* key = UTI, key2 = UTI -> 1/0 */
    MOS_LS_TYPE_INFO,          /* key = UTI -> out = "descrição\npais separados por espaço"; < 0 se o tipo não existe */
    MOS_LS_TYPE_OF_FILE,       /* key = caminho -> out = UTI */
    MOS_LS_APP_BY_ID,          /* key = identificador -> out = uma linha */
    MOS_LS_APP_BY_NAME,        /* key = nome -> out = uma linha */
    MOS_LS_APP_BY_PATH,        /* key = caminho do .app (registra se preciso) -> out = uma linha */
    MOS_LS_OPEN,               /* key = caminho ou URL, key2 = app (identificador, ou caminho se flags & 1) ou vazio -> 0 */
    MOS_LS_KIND_OF_FILE,       /* key = caminho -> out = "Imagem PNG" */
    MOS_LS_DUMP,               /* roles = índice do app (0..) -> out = ficha do app (lsregister -dump); resultado = total de apps */
    MOS_LS_UNREGISTER,         /* key = caminho do .app -> 0 (lsregister -u); volta no próximo rescan se ainda estiver numa pasta vigiada */
    MOS_LS_RESCAN,             /* -> número de apps (lsregister -r / -kill: relê as pastas de apps) */
};
#ifndef MOS_URL_MAX
#define MOS_URL_MAX 8192   /* a mesma de net.h: URL inteira (OAuth do Google passa de 1 KiB depois do 302) */
#endif
typedef struct {
    unsigned int roles, flags;
    char key[MOS_URL_MAX], key2[512], key3[256];   /* key: caminho ou URL inteira; acima do limite o pedido falha */
    char out[8192];
} mos_ls_req_t;

/* SYS_WEB: o motor web do sistema (o do Horizonte: kernel/web, HTML/CSS/JavaScript "Brisa") para o WebKit.framework
 * do mOS (userland/frameworks/WebKit). Cada vista pertence ao processo que a criou e some quando ele sai. O kernel
 * carrega, diagrama, roda o JavaScript e pinta num buffer BGRA (0xAARRGGBB por pixel) que o WKWebView desenha; os
 * eventos de mouse e teclado entram por MOS_WEB_INPUT. Tudo é não-bloqueante: o framework chama MOS_WEB_PUMP num
 * temporizador do run loop, e o resultado diz o que mudou (MOS_WEB_EV_*), para os delegates e o KVO. */
enum {
    MOS_WEB_NEW = 1,       /* () -> id */
    MOS_WEB_FREE,          /* (id) -> 0 */
    MOS_WEB_LOAD,          /* (id, mos_web_load_t*) -> 0                       URL, ou HTML com URL base */
    MOS_WEB_SIZE,          /* (id, largura, altura) -> 0                         área visível em pontos */
    MOS_WEB_PUMP,          /* (id) -> MOS_WEB_EV_* acumulados desde o último PUMP   rede, scripts, temporizadores */
    MOS_WEB_PAINT,         /* (id, buf, cap) -> bytes                           largura*altura*4, de cima para baixo */
    MOS_WEB_INFO,          /* (id, mos_web_info_t*) -> 0 */
    MOS_WEB_INPUT,         /* (id, mos_web_input_t*) -> cursor (MOS_WEB_CURSOR_*) */
    MOS_WEB_EVAL,          /* (id, mos_web_eval_t*) -> tamanho do resultado; tipo em ->type */
    MOS_WEB_GO,            /* (id, MOS_WEB_GO_*) -> 0 */
    MOS_WEB_HANDLER,       /* (id, nome, 1 = acrescenta / 0 = tira) -> 0          window.webkit.messageHandlers.<nome> */
    MOS_WEB_TAKEMSG,       /* (id, mos_web_msg_t*) -> 1 mensagem copiada, 0 fila vazia, -MOS_EINVAL cabe não (len diz quanto) */
    MOS_WEB_SCRIPT,        /* (id, mos_web_script_t*) -> 0                     WKUserScript (src 0: tira todos) */
    MOS_WEB_POLICY,        /* (id, 1 = o app decide as navegações / 0 = todas permitidas) -> 0 */
    MOS_WEB_DECIDE,        /* (id, 1 = permite / 0 = cancela) -> 0              responde à navegação pendente */
    MOS_WEB_SCROLL,        /* (id, y) -> 0                                     rolagem vertical em pontos */
    MOS_WEB_OPTS,          /* (id, MOS_WEB_OPT_*) -> 0 */
    MOS_WEB_ZOOM,          /* (id, zoom * 1000) -> 0                           pageZoom / magnification */
    MOS_WEB_HISTORY,       /* (id, índice relativo, mos_web_hist_t*) -> 1 existe, 0 não  (0 = atual, -1 = anterior) */
    MOS_WEB_FIND,          /* (id, texto) -> 1 achou (rola até ele), 0 não */
    MOS_WEB_TEXT,          /* (id, buf, cap) -> tamanho                         texto da página */
    MOS_WEB_RESULT,        /* (id, buf, cap) -> tamanho                         resultado do último EVAL que não coube */
    MOS_WEB_DIALOG,        /* (id, mos_web_dialog_t*) -> 0                     lê (GET) ou responde (REPLY) o alert/confirm/prompt aberto */
    MOS_WEB_EVALDONE,      /* (id, mos_web_eval_t*) -> tamanho; tipo em ->type  resultado do EVAL que esperou um diálogo */
};
enum {   /* bits devolvidos por MOS_WEB_PUMP */
    MOS_WEB_EV_DIRTY    = 1,      /* a imagem mudou: pinte de novo */
    MOS_WEB_EV_START    = 2,      /* navegação começou (didStartProvisionalNavigation) */
    MOS_WEB_EV_COMMIT   = 4,      /* primeiro conteúdo chegou (didCommitNavigation) */
    MOS_WEB_EV_FINISH   = 8,      /* documento, folhas, scripts e imagens prontos (didFinishNavigation) */
    MOS_WEB_EV_FAIL     = 16,     /* falhou; mensagem em info.error, código NSURLError em info.error_code */
    MOS_WEB_EV_TITLE    = 32,
    MOS_WEB_EV_URL      = 64,
    MOS_WEB_EV_MSG      = 128,    /* mensagens de script na fila (MOS_WEB_TAKEMSG) */
    MOS_WEB_EV_NAVREQ   = 256,    /* navegação esperando decisão (info.req_url; MOS_WEB_DECIDE) */
    MOS_WEB_EV_PROGRESS = 512,
    MOS_WEB_EV_REDIRECT = 1024,   /* didReceiveServerRedirectForProvisionalNavigation */
    MOS_WEB_EV_NEWWIN   = 2048,   /* link com target=_blank: info.req_url (createWebViewWithConfiguration…) */
    MOS_WEB_EV_DIALOG   = 4096,   /* o script parou num alert/confirm/prompt: MOS_WEB_DIALOG GET, depois REPLY */
    MOS_WEB_EV_EVALDONE = 8192,   /* o EVAL que devolveu -MOS_EINPROGRESS terminou: MOS_WEB_EVALDONE */
};
enum { MOS_WEB_GO_BACK = 1, MOS_WEB_GO_FORWARD, MOS_WEB_GO_RELOAD, MOS_WEB_GO_STOP };
enum { MOS_WEB_OPT_NOJS = 1, MOS_WEB_OPT_TRANSPARENT = 2 };
enum { MOS_WEB_CURSOR_ARROW = 0, MOS_WEB_CURSOR_IBEAM, MOS_WEB_CURSOR_HAND };
/* tipos de valor (MOS_WEB_EVAL e mensagens): texto cru para string e número, JSON para objeto e array */
enum { MOS_WEB_T_UNDEFINED = 0, MOS_WEB_T_NULL, MOS_WEB_T_BOOL, MOS_WEB_T_NUMBER, MOS_WEB_T_STRING, MOS_WEB_T_JSON,
       MOS_WEB_T_DATE,              /* ms desde 1970, como número */
       MOS_WEB_T_EXCEPTION = -1, MOS_WEB_T_UNSUPPORTED = -2 };
enum { MOS_WEB_IN_DOWN = 1, MOS_WEB_IN_UP, MOS_WEB_IN_MOVE, MOS_WEB_IN_WHEEL, MOS_WEB_IN_KEY, MOS_WEB_IN_BLUR, MOS_WEB_IN_EXIT };
/* teclas especiais em key (o resto chega como caractere em text[]) e modificadores */
enum { MOS_WEB_K_ESC = 0x1b, MOS_WEB_K_BACKSPACE = 8, MOS_WEB_K_TAB = 9, MOS_WEB_K_ENTER = 10,
       MOS_WEB_K_UP = 0x100, MOS_WEB_K_DOWN, MOS_WEB_K_LEFT, MOS_WEB_K_RIGHT, MOS_WEB_K_HOME, MOS_WEB_K_END,
       MOS_WEB_K_PGUP, MOS_WEB_K_PGDN, MOS_WEB_K_DELETE };
enum { MOS_WEB_M_SHIFT = 1, MOS_WEB_M_CTRL = 2, MOS_WEB_M_ALT = 4, MOS_WEB_M_CMD = 8 };
typedef struct {
    int kind, x, y;              /* pontos da vista, origem em cima à esquerda */
    int key, mods, clicks;       /* clicks: 2 = duplo */
    int wheel;                   /* pontos; positivo = rola para baixo */
    char text[16];               /* UTF-8 */
} mos_web_input_t;
typedef struct {
    unsigned long long url;      /* const char* (0 com html) */
    unsigned long long html;     /* const char* (0 = carregar url) */
    unsigned long long html_len;
    unsigned long long base;     /* URL base do HTML (0 = about:blank) */
    unsigned long long post;     /* corpo de POST (0 = GET) */
    unsigned long long post_len;
    char content_type[64];       /* do POST */
    char mime[64];               /* loadData:MIMEType: (vazio = text/html) */
} mos_web_load_t;
typedef struct {
    char url[1024];
    char title[256];
    char req_url[1024];          /* navegação pendente (MOS_WEB_EV_NAVREQ) */
    int req_kind;                /* WKNavigationType: 0 link, 1 formulário, 2 voltar/avançar, 3 recarregar, -1 outro */
    int nav_seq;                 /* sobe a cada navegação começada (identifica o WKNavigation) */
    char error[256];
    int error_code;              /* NSURLError: -1003 servidor, -1009 sem rede, -1202 TLS, -1001 prazo, -1100 arquivo */
    int loading, progress;       /* progress: 0..1000 */
    int can_back, can_forward;
    int content_h, scroll, vw, vh;
    int http_status;
    int js_errors;
    int secure;                  /* https (hasOnlySecureContent) */
    unsigned int bg;             /* cor de fundo da página (0xAARRGGBB) */
    char mime[64];
    char newwin[1024];           /* MOS_WEB_EV_NEWWIN: o link target=_blank (entregue uma vez, depois some) */
    int req_subframe;            /* MOS_WEB_EV_NAVREQ: a navegação é de um iframe (targetFrame.isMainFrame = NO) */
    int pad2;
    char req_frame[1024];        /* URL atual do iframe que vai navegar */
} mos_web_info_t;
typedef struct {
    unsigned long long src;      /* const char* */
    unsigned long long out;      /* char* do resultado (UTF-8, sem 0 final) */
    unsigned int len, cap;
    int type;                    /* MOS_WEB_T_* */
    int pad;
} mos_web_eval_t;
typedef struct {
    char name[64];
    unsigned long long body;     /* char* */
    unsigned int cap, len;       /* len = tamanho real; maior que cap: nada copiado, a mensagem fica na fila */
    int type;                    /* MOS_WEB_T_* */
    int subframe;                /* 0 = quadro principal; 1 = iframe (WKFrameInfo.isMainFrame) */
    char url[1024];              /* página que mandou (WKFrameInfo.request) */
} mos_web_msg_t;
typedef struct {
    unsigned long long src;      /* const char* (0 = tira todos os scripts) */
    unsigned int len;
    int at_end;                  /* 0 = AtDocumentStart, 1 = AtDocumentEnd */
    int all_frames;              /* 1 = também nos iframes (forMainFrameOnly:NO) */
    int pad;
} mos_web_script_t;
typedef struct { char url[1024]; char title[256]; } mos_web_hist_t;
/* alert/confirm/prompt que bloqueia: enquanto está aberto, LOAD/GO/EVAL/DECIDE/INPUT da vista devolvem -MOS_EBUSY,
 * PUMP não avança e PAINT mostra o último quadro; as outras vistas seguem normais */
enum { MOS_WEB_DLG_GET = 1, MOS_WEB_DLG_REPLY = 2 };
enum { MOS_WEB_DLG_ALERT = 0, MOS_WEB_DLG_CONFIRM, MOS_WEB_DLG_PROMPT };
typedef struct {
    int op;                          /* MOS_WEB_DLG_* */
    int kind;                        /* GET: MOS_WEB_DLG_ALERT/CONFIRM/PROMPT */
    int ok;                          /* REPLY: 1 = OK, 0 = cancelar */
    int has_default;                 /* GET: o prompt tem texto padrão */
    unsigned long long msg, def, frame_url, text;   /* buffers do app (text: resposta do prompt) */
    unsigned msg_cap, def_cap, frame_cap, text_len;
    unsigned msg_len, def_len, frame_len, subframe; /* GET: tamanhos reais (o texto é cortado em cap); subframe: veio de iframe */
} mos_web_dialog_t;

/* SYS_ACCOUNT (kernel/lib/account.c): CSIdentity e Authorization do libSystem. VERIFY confere a senha (PBKDF2, tempo
 * constante); 5 erros seguidos travam a conferência por 30 s (-MOS_EAGAIN). */
enum { MOS_ACCT_COUNT, MOS_ACCT_GET, MOS_ACCT_CURRENT, MOS_ACCT_VERIFY };
typedef struct { char name[32]; char full[64]; unsigned admin, has_password; } mos_account_t;
