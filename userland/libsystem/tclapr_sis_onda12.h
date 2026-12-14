/*
 * mOS libSystem — tipos, constantes e funções do libc do macOS (layout do Darwin x86_64/arm64) para os arquivos
 * tcl_onda12*.c e apr_onda12*.c. O libSystem é freestanding e os headers de kshim/ são mínimos (o errno.h e o
 * signal.h de lá não têm os valores do Darwin): estes arquivos não incluem errno.h, signal.h nem time.h de kshim/.
 * As funções são as do próprio libSystem (libc.c, sockets.c, extra.c...). Valores lidos do SDK do macOS.
 */
#ifndef MOS_TCLAPR_SIS_ONDA12_H
#define MOS_TCLAPR_SIS_ONDA12_H
#include <stddef.h>
#include <stdarg.h>
#include <stdint.h>
#include <limits.h>
/* stdint.h de kshim/ inclui o sys.h: size_t, ssize_t, off_t (long, 64 bits), u8..u64, i8..i64 */

typedef unsigned socklen_t;
typedef unsigned long long ino_t;
typedef int pid_t;
typedef unsigned uid_t, gid_t;
typedef unsigned short mode_t;
typedef int dev_t;
typedef long time_t;
typedef int suseconds_t;
typedef unsigned char sa_family_t;
typedef unsigned short in_port_t;
typedef unsigned in_addr_t;
typedef unsigned nfds_t;
typedef unsigned sigset_t;
typedef unsigned long long rlim_t;
typedef unsigned u_int32_t;

struct timeval { long tv_sec; int tv_usec; };
struct timespec { long tv_sec; long tv_nsec; };
struct timezone { int tz_minuteswest, tz_dsttime; };
struct iovec { void *iov_base; size_t iov_len; };
struct tm {
    int tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst;
    long tm_gmtoff;
    const char *tm_zone;
};
struct stat {
    dev_t st_dev; mode_t st_mode; unsigned short st_nlink; ino_t st_ino; uid_t st_uid; gid_t st_gid; dev_t st_rdev;
    struct timespec st_atimespec, st_mtimespec, st_ctimespec, st_birthtimespec;
    off_t st_size; long long st_blocks; int st_blksize; unsigned st_flags, st_gen; int st_lspare; long long st_qspare[2];
};
struct sockaddr { unsigned char sa_len; sa_family_t sa_family; char sa_data[14]; };
struct in_addr { in_addr_t s_addr; };
struct sockaddr_in { unsigned char sin_len; sa_family_t sin_family; in_port_t sin_port; struct in_addr sin_addr; char sin_zero[8]; };
struct in6_addr { union { unsigned char __u6_addr8[16]; unsigned short __u6_addr16[8]; unsigned __u6_addr32[4]; } __u6_addr; };
#define s6_addr __u6_addr.__u6_addr8
struct sockaddr_in6 {
    unsigned char sin6_len; sa_family_t sin6_family; in_port_t sin6_port; unsigned sin6_flowinfo; struct in6_addr sin6_addr;
    unsigned sin6_scope_id;
};
struct sockaddr_storage { unsigned char ss_len; sa_family_t ss_family; char __ss_pad1[6]; long long __ss_align; char __ss_pad2[112]; };
struct sockaddr_un { unsigned char sun_len; sa_family_t sun_family; char sun_path[104]; };
struct ip_mreq { struct in_addr imr_multiaddr, imr_interface; };
struct ipv6_mreq { struct in6_addr ipv6mr_multiaddr; unsigned ipv6mr_interface; };
struct msghdr { void *msg_name; socklen_t msg_namelen; struct iovec *msg_iov; int msg_iovlen; void *msg_control; socklen_t msg_controllen; int msg_flags; };
struct linger { int l_onoff, l_linger; };
struct addrinfo {
    int ai_flags, ai_family, ai_socktype, ai_protocol; socklen_t ai_addrlen; char *ai_canonname; struct sockaddr *ai_addr;
    struct addrinfo *ai_next;
};
struct hostent { char *h_name; char **h_aliases; int h_addrtype, h_length; char **h_addr_list; };
struct servent { char *s_name; char **s_aliases; int s_port; char *s_proto; };
struct pollfd { int fd; short events, revents; };
struct rlimit { rlim_t rlim_cur, rlim_max; };
struct passwd {
    char *pw_name, *pw_passwd; uid_t pw_uid; gid_t pw_gid; time_t pw_change; char *pw_class, *pw_gecos, *pw_dir, *pw_shell;
    time_t pw_expire;
};
struct group { char *gr_name, *gr_passwd; gid_t gr_gid; char **gr_mem; };
struct sigaction {
    union { void (*__sa_handler)(int); void (*__sa_sigaction)(int, void *, void *); } __sigaction_u;
    sigset_t sa_mask; int sa_flags;
};
#define sa_handler __sigaction_u.__sa_handler
#define sa_sigaction __sigaction_u.__sa_sigaction
struct dirent { ino_t d_ino; unsigned long long d_seekoff; unsigned short d_reclen, d_namlen; unsigned char d_type; char d_name[1024]; };
typedef struct mos_DIR DIR;
struct utimbuf { time_t actime, modtime; };

typedef struct _opaque_pthread_t *pthread_t;
typedef struct { long __sig; char __opaque[56]; } pthread_attr_t;
typedef struct { long __sig; char __opaque[56]; } pthread_mutex_t;
typedef struct { long __sig; char __opaque[8]; } pthread_mutexattr_t;
typedef struct { long __sig; char __opaque[40]; } pthread_cond_t;
typedef struct { long __sig; char __opaque[8]; } pthread_condattr_t;
typedef struct { long __sig; char __opaque[192]; } pthread_rwlock_t;
typedef struct { long __sig; char __opaque[16]; } pthread_rwlockattr_t;
typedef struct { long __sig; char __opaque[8]; } pthread_once_t;
typedef unsigned long pthread_key_t;
#define PTHREAD_MUTEX_INITIALIZER {0x32AAABA7, {0}}
#define PTHREAD_COND_INITIALIZER {0x3CB0B1BB, {0}}
#define PTHREAD_RWLOCK_INITIALIZER {0x2DA8B3B4, {0}}
#define PTHREAD_ONCE_INIT {0x30B1BCBA, {0}}
#define PTHREAD_MUTEX_NORMAL 0
#define PTHREAD_MUTEX_ERRORCHECK 1
#define PTHREAD_MUTEX_RECURSIVE 2
#define PTHREAD_CREATE_JOINABLE 1
#define PTHREAD_CREATE_DETACHED 2
#define PTHREAD_PROCESS_SHARED 1
#define PTHREAD_PROCESS_PRIVATE 2
typedef int sem_t;
typedef void *posix_spawn_file_actions_t;
typedef void *posix_spawnattr_t;

#define WNOHANG 0x00000001
#define WUNTRACED 0x00000002
#define _W_INT(w) (*(int *)&(w))
#define _WSTATUS(x) (_W_INT(x) & 0177)
#define _WSTOPPED 0177
#define WIFEXITED(x) (_WSTATUS(x) == 0)
#define WEXITSTATUS(x) ((_W_INT(x) >> 8) & 0x000000ff)
#define WIFSIGNALED(x) (_WSTATUS(x) != _WSTOPPED && _WSTATUS(x) != 0)
#define WTERMSIG(x) (_WSTATUS(x))
#define WIFSTOPPED(x) (_WSTATUS(x) == _WSTOPPED && WSTOPSIG(x) != 0x13)
#define WSTOPSIG(x) (_W_INT(x) >> 8)
#define WCOREFLAG 0200
#define S_IFMT 0170000
#define S_ISDIR(m) (((m) & S_IFMT) == 0040000)
#define S_ISREG(m) (((m) & S_IFMT) == 0100000)
#define S_ISLNK(m) (((m) & S_IFMT) == 0120000)
#define S_ISFIFO(m) (((m) & S_IFMT) == 0010000)
#define S_ISCHR(m) (((m) & S_IFMT) == 0020000)
#define S_ISBLK(m) (((m) & S_IFMT) == 0060000)
#define S_ISSOCK(m) (((m) & S_IFMT) == 0140000)
#define MAP_FAILED ((void *)-1)
#define SIG_DFL ((void (*)(int))0)
#define SIG_IGN ((void (*)(int))1)
#define SIG_ERR ((void (*)(int))-1)
#define INADDR_ANY ((in_addr_t)0x00000000)
#define INADDR_LOOPBACK ((in_addr_t)0x7f000001)
#define INADDR_NONE 0xffffffff
#define RTLD_DEFAULT ((void *)-2)
#define RTLD_NEXT ((void *)-1)

/* valores do SDK do macOS (errno.h, fcntl.h, sys/socket.h, netinet/in.h, signal.h, poll.h, sys/mman.h...) */
#ifndef AF_APPLETALK
#define AF_APPLETALK 16
#endif
#ifndef AF_CCITT
#define AF_CCITT 10
#endif
#ifndef AF_CHAOS
#define AF_CHAOS 5
#endif
#ifndef AF_CNT
#define AF_CNT 21
#endif
#ifndef AF_COIP
#define AF_COIP 20
#endif
#ifndef AF_DATAKIT
#define AF_DATAKIT 9
#endif
#ifndef AF_DLI
#define AF_DLI 13
#endif
#ifndef AF_ECMA
#define AF_ECMA 8
#endif
#ifndef AF_HYLINK
#define AF_HYLINK 15
#endif
#ifndef AF_IEEE80211
#define AF_IEEE80211 37
#endif
#ifndef AF_IMPLINK
#define AF_IMPLINK 3
#endif
#ifndef AF_INET
#define AF_INET 2
#endif
#ifndef AF_INET6
#define AF_INET6 30
#endif
#ifndef AF_IPX
#define AF_IPX 23
#endif
#ifndef AF_ISDN
#define AF_ISDN 28
#endif
#ifndef AF_ISO
#define AF_ISO 7
#endif
#ifndef AF_LAT
#define AF_LAT 14
#endif
#ifndef AF_LINK
#define AF_LINK 18
#endif
#ifndef AF_MAX
#define AF_MAX 41
#endif
#ifndef AF_NATM
#define AF_NATM 31
#endif
#ifndef AF_NDRV
#define AF_NDRV 27
#endif
#ifndef AF_NETBIOS
#define AF_NETBIOS 33
#endif
#ifndef AF_NS
#define AF_NS 6
#endif
#ifndef AF_PPP
#define AF_PPP 34
#endif
#ifndef AF_PUP
#define AF_PUP 4
#endif
#ifndef AF_RESERVED_36
#define AF_RESERVED_36 36
#endif
#ifndef AF_ROUTE
#define AF_ROUTE 17
#endif
#ifndef AF_SIP
#define AF_SIP 24
#endif
#ifndef AF_SNA
#define AF_SNA 11
#endif
#ifndef AF_SYSTEM
#define AF_SYSTEM 32
#endif
#ifndef AF_UNIX
#define AF_UNIX 1
#endif
#ifndef AF_UNSPEC
#define AF_UNSPEC 0
#endif
#ifndef AF_UTUN
#define AF_UTUN 38
#endif
#ifndef AF_VSOCK
#define AF_VSOCK 40
#endif
#ifndef AI_ADDRCONFIG
#define AI_ADDRCONFIG 0x00000400
#endif
#ifndef AI_ALL
#define AI_ALL 0x00000100
#endif
#ifndef AI_CANONNAME
#define AI_CANONNAME 0x00000002
#endif
#ifndef AI_NUMERICHOST
#define AI_NUMERICHOST 0x00000004
#endif
#ifndef AI_NUMERICSERV
#define AI_NUMERICSERV 0x00001000
#endif
#ifndef AI_PASSIVE
#define AI_PASSIVE 0x00000001
#endif
#ifndef AI_UNUSABLE
#define AI_UNUSABLE 0x10000000
#endif
#ifndef AI_V4MAPPED
#define AI_V4MAPPED 0x00000800
#endif
#ifndef AI_V4MAPPED_CFG
#define AI_V4MAPPED_CFG 0x00000200
#endif
#ifndef E2BIG
#define E2BIG 7
#endif
#ifndef EACCES
#define EACCES 13
#endif
#ifndef EADDRINUSE
#define EADDRINUSE 48
#endif
#ifndef EADDRNOTAVAIL
#define EADDRNOTAVAIL 49
#endif
#ifndef EAFNOSUPPORT
#define EAFNOSUPPORT 47
#endif
#ifndef EAGAIN
#define EAGAIN 35
#endif
#ifndef EAI_ADDRFAMILY
#define EAI_ADDRFAMILY 1
#endif
#ifndef EAI_AGAIN
#define EAI_AGAIN 2
#endif
#ifndef EAI_BADFLAGS
#define EAI_BADFLAGS 3
#endif
#ifndef EAI_BADHINTS
#define EAI_BADHINTS 12
#endif
#ifndef EAI_FAIL
#define EAI_FAIL 4
#endif
#ifndef EAI_FAMILY
#define EAI_FAMILY 5
#endif
#ifndef EAI_MAX
#define EAI_MAX 15
#endif
#ifndef EAI_MEMORY
#define EAI_MEMORY 6
#endif
#ifndef EAI_NODATA
#define EAI_NODATA 7
#endif
#ifndef EAI_NONAME
#define EAI_NONAME 8
#endif
#ifndef EAI_OVERFLOW
#define EAI_OVERFLOW 14
#endif
#ifndef EAI_PROTOCOL
#define EAI_PROTOCOL 13
#endif
#ifndef EAI_SERVICE
#define EAI_SERVICE 9
#endif
#ifndef EAI_SOCKTYPE
#define EAI_SOCKTYPE 10
#endif
#ifndef EAI_SYSTEM
#define EAI_SYSTEM 11
#endif
#ifndef EALREADY
#define EALREADY 37
#endif
#ifndef EAUTH
#define EAUTH 80
#endif
#ifndef EBADARCH
#define EBADARCH 86
#endif
#ifndef EBADEXEC
#define EBADEXEC 85
#endif
#ifndef EBADF
#define EBADF 9
#endif
#ifndef EBADMACHO
#define EBADMACHO 88
#endif
#ifndef EBADMSG
#define EBADMSG 94
#endif
#ifndef EBADRPC
#define EBADRPC 72
#endif
#ifndef EBUSY
#define EBUSY 16
#endif
#ifndef ECANCELED
#define ECANCELED 89
#endif
#ifndef ECHILD
#define ECHILD 10
#endif
#ifndef ECHO
#define ECHO 0x00000008
#endif
#ifndef ECHOCTL
#define ECHOCTL 0x00000040
#endif
#ifndef ECHOE
#define ECHOE 0x00000002
#endif
#ifndef ECHOK
#define ECHOK 0x00000004
#endif
#ifndef ECHOKE
#define ECHOKE 0x00000001
#endif
#ifndef ECHONL
#define ECHONL 0x00000010
#endif
#ifndef ECHOPRT
#define ECHOPRT 0x00000020
#endif
#ifndef ECONNABORTED
#define ECONNABORTED 53
#endif
#ifndef ECONNREFUSED
#define ECONNREFUSED 61
#endif
#ifndef ECONNRESET
#define ECONNRESET 54
#endif
#ifndef EDEADLK
#define EDEADLK 11
#endif
#ifndef EDESTADDRREQ
#define EDESTADDRREQ 39
#endif
#ifndef EDEVERR
#define EDEVERR 83
#endif
#ifndef EDOM
#define EDOM 33
#endif
#ifndef EDQUOT
#define EDQUOT 69
#endif
#ifndef EEXIST
#define EEXIST 17
#endif
#ifndef EFAULT
#define EFAULT 14
#endif
#ifndef EFBIG
#define EFBIG 27
#endif
#ifndef EFL_AC
#define EFL_AC 0x00040000
#endif
#ifndef EFL_AF
#define EFL_AF 0x00000010
#endif
#ifndef EFL_CF
#define EFL_CF 0x00000001
#endif
#ifndef EFL_CLR
#define EFL_CLR 0xfff88028
#endif
#ifndef EFL_DF
#define EFL_DF 0x00000400
#endif
#ifndef EFL_ID
#define EFL_ID 0x00200000
#endif
#ifndef EFL_IF
#define EFL_IF 0x00000200
#endif
#ifndef EFL_IOPL
#define EFL_IOPL 0x00003000
#endif
#ifndef EFL_IOPL_KERNEL
#define EFL_IOPL_KERNEL 0x00000000
#endif
#ifndef EFL_IOPL_USER
#define EFL_IOPL_USER 0x00003000
#endif
#ifndef EFL_NT
#define EFL_NT 0x00004000
#endif
#ifndef EFL_OF
#define EFL_OF 0x00000800
#endif
#ifndef EFL_PF
#define EFL_PF 0x00000004
#endif
#ifndef EFL_RF
#define EFL_RF 0x00010000
#endif
#ifndef EFL_SET
#define EFL_SET 0x00000002
#endif
#ifndef EFL_SF
#define EFL_SF 0x00000080
#endif
#ifndef EFL_TF
#define EFL_TF 0x00000100
#endif
#ifndef EFL_VIF
#define EFL_VIF 0x00080000
#endif
#ifndef EFL_VIP
#define EFL_VIP 0x00100000
#endif
#ifndef EFL_VM
#define EFL_VM 0x00020000
#endif
#ifndef EFL_ZF
#define EFL_ZF 0x00000040
#endif
#ifndef EFTYPE
#define EFTYPE 79
#endif
#ifndef EF_IS_PURGEABLE
#define EF_IS_PURGEABLE 0x00000008
#endif
#ifndef EF_IS_SPARSE
#define EF_IS_SPARSE 0x00000010
#endif
#ifndef EF_IS_SYNC_ROOT
#define EF_IS_SYNC_ROOT 0x00000004
#endif
#ifndef EF_IS_SYNTHETIC
#define EF_IS_SYNTHETIC 0x00000020
#endif
#ifndef EF_MAY_SHARE_BLOCKS
#define EF_MAY_SHARE_BLOCKS 0x00000001
#endif
#ifndef EF_NO_XATTRS
#define EF_NO_XATTRS 0x00000002
#endif
#ifndef EF_SHARES_ALL_BLOCKS
#define EF_SHARES_ALL_BLOCKS 0x00000040
#endif
#ifndef EHOSTDOWN
#define EHOSTDOWN 64
#endif
#ifndef EHOSTUNREACH
#define EHOSTUNREACH 65
#endif
#ifndef EIDRM
#define EIDRM 90
#endif
#ifndef EILSEQ
#define EILSEQ 92
#endif
#ifndef EINPROGRESS
#define EINPROGRESS 36
#endif
#ifndef EINTR
#define EINTR 4
#endif
#ifndef EINVAL
#define EINVAL 22
#endif
#ifndef EIO
#define EIO 5
#endif
#ifndef EISCONN
#define EISCONN 56
#endif
#ifndef EISDIR
#define EISDIR 21
#endif
#ifndef ELAST
#define ELAST 107
#endif
#ifndef ELOOP
#define ELOOP 62
#endif
#ifndef EMFILE
#define EMFILE 24
#endif
#ifndef EMLINK
#define EMLINK 31
#endif
#ifndef EMSGSIZE
#define EMSGSIZE 40
#endif
#ifndef EMULTIHOP
#define EMULTIHOP 95
#endif
#ifndef ENAMETOOLONG
#define ENAMETOOLONG 63
#endif
#ifndef ENEEDAUTH
#define ENEEDAUTH 81
#endif
#ifndef ENETDOWN
#define ENETDOWN 50
#endif
#ifndef ENETRESET
#define ENETRESET 52
#endif
#ifndef ENETUNREACH
#define ENETUNREACH 51
#endif
#ifndef ENFILE
#define ENFILE 23
#endif
#ifndef ENOATTR
#define ENOATTR 93
#endif
#ifndef ENOBUFS
#define ENOBUFS 55
#endif
#ifndef ENODATA
#define ENODATA 96
#endif
#ifndef ENODEV
#define ENODEV 19
#endif
#ifndef ENOENT
#define ENOENT 2
#endif
#ifndef ENOEXEC
#define ENOEXEC 8
#endif
#ifndef ENOLCK
#define ENOLCK 77
#endif
#ifndef ENOLINK
#define ENOLINK 97
#endif
#ifndef ENOMEM
#define ENOMEM 12
#endif
#ifndef ENOMSG
#define ENOMSG 91
#endif
#ifndef ENOPOLICY
#define ENOPOLICY 103
#endif
#ifndef ENOPROTOOPT
#define ENOPROTOOPT 42
#endif
#ifndef ENOSPC
#define ENOSPC 28
#endif
#ifndef ENOSR
#define ENOSR 98
#endif
#ifndef ENOSTR
#define ENOSTR 99
#endif
#ifndef ENOSYS
#define ENOSYS 78
#endif
#ifndef ENOTBLK
#define ENOTBLK 15
#endif
#ifndef ENOTCAPABLE
#define ENOTCAPABLE 107
#endif
#ifndef ENOTCONN
#define ENOTCONN 57
#endif
#ifndef ENOTDIR
#define ENOTDIR 20
#endif
#ifndef ENOTEMPTY
#define ENOTEMPTY 66
#endif
#ifndef ENOTRECOVERABLE
#define ENOTRECOVERABLE 104
#endif
#ifndef ENOTSOCK
#define ENOTSOCK 38
#endif
#ifndef ENOTSUP
#define ENOTSUP 45
#endif
#ifndef ENOTTY
#define ENOTTY 25
#endif
#ifndef ENXIO
#define ENXIO 6
#endif
#ifndef EOPNOTSUPP
#define EOPNOTSUPP 102
#endif
#ifndef EOVERFLOW
#define EOVERFLOW 84
#endif
#ifndef EOWNERDEAD
#define EOWNERDEAD 105
#endif
#ifndef EPERM
#define EPERM 1
#endif
#ifndef EPFNOSUPPORT
#define EPFNOSUPPORT 46
#endif
#ifndef EPIPE
#define EPIPE 32
#endif
#ifndef EPROCLIM
#define EPROCLIM 67
#endif
#ifndef EPROCUNAVAIL
#define EPROCUNAVAIL 76
#endif
#ifndef EPROC_CTTY
#define EPROC_CTTY 0x01
#endif
#ifndef EPROC_SLEADER
#define EPROC_SLEADER 0x02
#endif
#ifndef EPROGMISMATCH
#define EPROGMISMATCH 75
#endif
#ifndef EPROGUNAVAIL
#define EPROGUNAVAIL 74
#endif
#ifndef EPROTO
#define EPROTO 100
#endif
#ifndef EPROTONOSUPPORT
#define EPROTONOSUPPORT 43
#endif
#ifndef EPROTOTYPE
#define EPROTOTYPE 41
#endif
#ifndef EPWROFF
#define EPWROFF 82
#endif
#ifndef EQFULL
#define EQFULL 106
#endif
#ifndef EQUIV_CLASS_MAX
#define EQUIV_CLASS_MAX 2
#endif
#ifndef ERANGE
#define ERANGE 34
#endif
#ifndef EREMOTE
#define EREMOTE 71
#endif
#ifndef EROFS
#define EROFS 30
#endif
#ifndef ERPCMISMATCH
#define ERPCMISMATCH 73
#endif
#ifndef ESHLIBVERS
#define ESHLIBVERS 87
#endif
#ifndef ESHUTDOWN
#define ESHUTDOWN 58
#endif
#ifndef ESOCKTNOSUPPORT
#define ESOCKTNOSUPPORT 44
#endif
#ifndef ESPIPE
#define ESPIPE 29
#endif
#ifndef ESRCH
#define ESRCH 3
#endif
#ifndef ESTALE
#define ESTALE 70
#endif
#ifndef ETIME
#define ETIME 101
#endif
#ifndef ETIMEDOUT
#define ETIMEDOUT 60
#endif
#ifndef ETOOMANYREFS
#define ETOOMANYREFS 59
#endif
#ifndef ETXTBSY
#define ETXTBSY 26
#endif
#ifndef EUSERS
#define EUSERS 68
#endif
#ifndef EVFILT_AIO
#define EVFILT_AIO (-3)
#endif
#ifndef EVFILT_EXCEPT
#define EVFILT_EXCEPT (-15)
#endif
#ifndef EVFILT_FS
#define EVFILT_FS (-9)
#endif
#ifndef EVFILT_LIO
#define EVFILT_LIO (-19)
#endif
#ifndef EVFILT_MACHPORT
#define EVFILT_MACHPORT (-8)
#endif
#ifndef EVFILT_PROC
#define EVFILT_PROC (-5)
#endif
#ifndef EVFILT_READ
#define EVFILT_READ (-1)
#endif
#ifndef EVFILT_SIGNAL
#define EVFILT_SIGNAL (-6)
#endif
#ifndef EVFILT_SYSCOUNT
#define EVFILT_SYSCOUNT 19
#endif
#ifndef EVFILT_TIMER
#define EVFILT_TIMER (-7)
#endif
#ifndef EVFILT_USER
#define EVFILT_USER (-10)
#endif
#ifndef EVFILT_VM
#define EVFILT_VM (-12)
#endif
#ifndef EVFILT_VNODE
#define EVFILT_VNODE (-4)
#endif
#ifndef EVFILT_WRITE
#define EVFILT_WRITE (-2)
#endif
#ifndef EV_ADD
#define EV_ADD 0x0001
#endif
#ifndef EV_CLEAR
#define EV_CLEAR 0x0020
#endif
#ifndef EV_DELETE
#define EV_DELETE 0x0002
#endif
#ifndef EV_DISABLE
#define EV_DISABLE 0x0008
#endif
#ifndef EV_DISPATCH
#define EV_DISPATCH 0x0080
#endif
#ifndef EV_ENABLE
#define EV_ENABLE 0x0004
#endif
#ifndef EV_EOF
#define EV_EOF 0x8000
#endif
#ifndef EV_ERROR
#define EV_ERROR 0x4000
#endif
#ifndef EV_FLAG0
#define EV_FLAG0 0x1000
#endif
#ifndef EV_FLAG1
#define EV_FLAG1 0x2000
#endif
#ifndef EV_ONESHOT
#define EV_ONESHOT 0x0010
#endif
#ifndef EV_RECEIPT
#define EV_RECEIPT 0x0040
#endif
#ifndef EV_SYSFLAGS
#define EV_SYSFLAGS 0xF000
#endif
#ifndef EV_UDATA_SPECIFIC
#define EV_UDATA_SPECIFIC 0x0100
#endif
#ifndef EV_VANISHED
#define EV_VANISHED 0x0200
#endif
#ifndef EXCEPTION_CODE_MAX
#define EXCEPTION_CODE_MAX 2
#endif
#ifndef EXCEPTION_DEFAULT
#define EXCEPTION_DEFAULT 1
#endif
#ifndef EXCEPTION_IDENTITY_PROTECTED
#define EXCEPTION_IDENTITY_PROTECTED 4
#endif
#ifndef EXCEPTION_STATE
#define EXCEPTION_STATE 2
#endif
#ifndef EXCEPTION_STATE_IDENTITY
#define EXCEPTION_STATE_IDENTITY 3
#endif
#ifndef EXCEPTION_STATE_IDENTITY_PROTECTED
#define EXCEPTION_STATE_IDENTITY_PROTECTED 5
#endif
#ifndef EXC_ARITHMETIC
#define EXC_ARITHMETIC 3
#endif
#ifndef EXC_BAD_ACCESS
#define EXC_BAD_ACCESS 1
#endif
#ifndef EXC_BAD_INSTRUCTION
#define EXC_BAD_INSTRUCTION 2
#endif
#ifndef EXC_BREAKPOINT
#define EXC_BREAKPOINT 6
#endif
#ifndef EXC_CORPSE_NOTIFY
#define EXC_CORPSE_NOTIFY 13
#endif
#ifndef EXC_CRASH
#define EXC_CRASH 10
#endif
#ifndef EXC_EMULATION
#define EXC_EMULATION 4
#endif
#ifndef EXC_GUARD
#define EXC_GUARD 12
#endif
#ifndef EXC_I386_ALIGNFLT
#define EXC_I386_ALIGNFLT 17
#endif
#ifndef EXC_I386_BOUND
#define EXC_I386_BOUND 7
#endif
#ifndef EXC_I386_BOUNDFLT
#define EXC_I386_BOUNDFLT 5
#endif
#ifndef EXC_I386_BPT
#define EXC_I386_BPT 2
#endif
#ifndef EXC_I386_BPTFLT
#define EXC_I386_BPTFLT 3
#endif
#ifndef EXC_I386_DBLFLT
#define EXC_I386_DBLFLT 8
#endif
#ifndef EXC_I386_DIV
#define EXC_I386_DIV 1
#endif
#ifndef EXC_I386_DIVERR
#define EXC_I386_DIVERR 0
#endif
#ifndef EXC_I386_EMERR
#define EXC_I386_EMERR 6
#endif
#ifndef EXC_I386_ENDPERR
#define EXC_I386_ENDPERR 33
#endif
#ifndef EXC_I386_ENOEXTFLT
#define EXC_I386_ENOEXTFLT 32
#endif
#ifndef EXC_I386_EXTERR
#define EXC_I386_EXTERR 5
#endif
#ifndef EXC_I386_EXTERRFLT
#define EXC_I386_EXTERRFLT 16
#endif
#ifndef EXC_I386_EXTOVR
#define EXC_I386_EXTOVR 4
#endif
#ifndef EXC_I386_EXTOVRFLT
#define EXC_I386_EXTOVRFLT 9
#endif
#ifndef EXC_I386_GPFLT
#define EXC_I386_GPFLT 13
#endif
#ifndef EXC_I386_INTO
#define EXC_I386_INTO 2
#endif
#ifndef EXC_I386_INTOFLT
#define EXC_I386_INTOFLT 4
#endif
#ifndef EXC_I386_INVOP
#define EXC_I386_INVOP 1
#endif
#ifndef EXC_I386_INVOPFLT
#define EXC_I386_INVOPFLT 6
#endif
#ifndef EXC_I386_INVTSSFLT
#define EXC_I386_INVTSSFLT 10
#endif
#ifndef EXC_I386_NMIFLT
#define EXC_I386_NMIFLT 2
#endif
#ifndef EXC_I386_NOEXT
#define EXC_I386_NOEXT 3
#endif
#ifndef EXC_I386_NOEXTFLT
#define EXC_I386_NOEXTFLT 7
#endif
#ifndef EXC_I386_PGFLT
#define EXC_I386_PGFLT 14
#endif
#ifndef EXC_I386_SEGNPFLT
#define EXC_I386_SEGNPFLT 11
#endif
#ifndef EXC_I386_SGL
#define EXC_I386_SGL 1
#endif
#ifndef EXC_I386_SGLSTP
#define EXC_I386_SGLSTP 1
#endif
#ifndef EXC_I386_SSEEXTERR
#define EXC_I386_SSEEXTERR 8
#endif
#ifndef EXC_I386_STKFLT
#define EXC_I386_STKFLT 12
#endif
#ifndef EXC_MACF_MAX
#define EXC_MACF_MAX 0x2FFFF
#endif
#ifndef EXC_MACF_MIN
#define EXC_MACF_MIN 0x20000
#endif
#ifndef EXC_MACH_SYSCALL
#define EXC_MACH_SYSCALL 8
#endif
#ifndef EXC_MASK_MACHINE
#define EXC_MASK_MACHINE 0
#endif
#ifndef EXC_RESOURCE
#define EXC_RESOURCE 11
#endif
#ifndef EXC_RPC_ALERT
#define EXC_RPC_ALERT 9
#endif
#ifndef EXC_SOFTWARE
#define EXC_SOFTWARE 5
#endif
#ifndef EXC_SOFT_SIGNAL
#define EXC_SOFT_SIGNAL 0x10003
#endif
#ifndef EXC_SYSCALL
#define EXC_SYSCALL 7
#endif
#ifndef EXC_TYPES_COUNT
#define EXC_TYPES_COUNT 14
#endif
#ifndef EXDEV
#define EXDEV 18
#endif
#ifndef EXPR_NEST_MAX
#define EXPR_NEST_MAX 32
#endif
#ifndef EXTA
#define EXTA 19200
#endif
#ifndef EXTB
#define EXTB 38400
#endif
#ifndef EXTPROC
#define EXTPROC 0x00000800
#endif
#ifndef F_ADDFILESIGS
#define F_ADDFILESIGS 61
#endif
#ifndef F_ADDFILESIGS_FOR_DYLD_SIM
#define F_ADDFILESIGS_FOR_DYLD_SIM 83
#endif
#ifndef F_ADDFILESIGS_INFO
#define F_ADDFILESIGS_INFO 103
#endif
#ifndef F_ADDFILESIGS_RETURN
#define F_ADDFILESIGS_RETURN 97
#endif
#ifndef F_ADDFILESUPPL
#define F_ADDFILESUPPL 104
#endif
#ifndef F_ADDSIGS
#define F_ADDSIGS 59
#endif
#ifndef F_ADDSIGS_MAIN_BINARY
#define F_ADDSIGS_MAIN_BINARY 113
#endif
#ifndef F_ALLOCATEALL
#define F_ALLOCATEALL 0x00000004
#endif
#ifndef F_ALLOCATECONTIG
#define F_ALLOCATECONTIG 0x00000002
#endif
#ifndef F_ALLOCATEPERSIST
#define F_ALLOCATEPERSIST 0x00000008
#endif
#ifndef F_ATTRIBUTION_TAG
#define F_ATTRIBUTION_TAG 111
#endif
#ifndef F_BARRIERFSYNC
#define F_BARRIERFSYNC 85
#endif
#ifndef F_CHECK_LV
#define F_CHECK_LV 98
#endif
#ifndef F_CHKCLEAN
#define F_CHKCLEAN 41
#endif
#ifndef F_CREATE_TAG
#define F_CREATE_TAG 0x00000001
#endif
#ifndef F_DELETE_TAG
#define F_DELETE_TAG 0x00000002
#endif
#ifndef F_DUPFD
#define F_DUPFD 0
#endif
#ifndef F_DUPFD_CLOEXEC
#define F_DUPFD_CLOEXEC 67
#endif
#ifndef F_DUPFD_CLOFORK
#define F_DUPFD_CLOFORK 115
#endif
#ifndef F_FINDSIGS
#define F_FINDSIGS 78
#endif
#ifndef F_FLUSH_DATA
#define F_FLUSH_DATA 40
#endif
#ifndef F_FREEZE_FS
#define F_FREEZE_FS 53
#endif
#ifndef F_FULLFSYNC
#define F_FULLFSYNC 51
#endif
#ifndef F_GETCODEDIR
#define F_GETCODEDIR 72
#endif
#ifndef F_GETFD
#define F_GETFD 1
#endif
#ifndef F_GETFL
#define F_GETFL 3
#endif
#ifndef F_GETLEASE
#define F_GETLEASE 107
#endif
#ifndef F_GETLK
#define F_GETLK 7
#endif
#ifndef F_GETLKPID
#define F_GETLKPID 66
#endif
#ifndef F_GETNOSIGPIPE
#define F_GETNOSIGPIPE 74
#endif
#ifndef F_GETOWN
#define F_GETOWN 5
#endif
#ifndef F_GETPATH
#define F_GETPATH 50
#endif
#ifndef F_GETPATH_MTMINFO
#define F_GETPATH_MTMINFO 71
#endif
#ifndef F_GETPATH_NOFIRMLINK
#define F_GETPATH_NOFIRMLINK 102
#endif
#ifndef F_GETPROTECTIONCLASS
#define F_GETPROTECTIONCLASS 63
#endif
#ifndef F_GETPROTECTIONLEVEL
#define F_GETPROTECTIONLEVEL 77
#endif
#ifndef F_GETSIGSINFO
#define F_GETSIGSINFO 105
#endif
#ifndef F_GLOBAL_NOCACHE
#define F_GLOBAL_NOCACHE 55
#endif
#ifndef F_LOCK
#define F_LOCK 1
#endif
#ifndef F_LOG2PHYS
#define F_LOG2PHYS 49
#endif
#ifndef F_LOG2PHYS_EXT
#define F_LOG2PHYS_EXT 65
#endif
#ifndef F_NOCACHE
#define F_NOCACHE 48
#endif
#ifndef F_NOCACHE_EXT
#define F_NOCACHE_EXT 112
#endif
#ifndef F_NODIRECT
#define F_NODIRECT 62
#endif
#ifndef F_OFD_GETLK
#define F_OFD_GETLK 92
#endif
#ifndef F_OFD_SETLK
#define F_OFD_SETLK 90
#endif
#ifndef F_OFD_SETLKW
#define F_OFD_SETLKW 91
#endif
#ifndef F_OFD_SETLKWTIMEOUT
#define F_OFD_SETLKWTIMEOUT 93
#endif
#ifndef F_OK
#define F_OK 0
#endif
#ifndef F_PATHPKG_CHECK
#define F_PATHPKG_CHECK 52
#endif
#ifndef F_PEOFPOSMODE
#define F_PEOFPOSMODE 3
#endif
#ifndef F_PREALLOCATE
#define F_PREALLOCATE 42
#endif
#ifndef F_PUNCHHOLE
#define F_PUNCHHOLE 99
#endif
#ifndef F_QUERY_TAG
#define F_QUERY_TAG 0x00000004
#endif
#ifndef F_RDADVISE
#define F_RDADVISE 44
#endif
#ifndef F_RDADVISEV
#define F_RDADVISEV 116
#endif
#ifndef F_RDADVISEV_NOAGE
#define F_RDADVISEV_NOAGE 0x1
#endif
#ifndef F_RDAHEAD
#define F_RDAHEAD 45
#endif
#ifndef F_RDLCK
#define F_RDLCK 1
#endif
#ifndef F_SETBACKINGSTORE
#define F_SETBACKINGSTORE 70
#endif
#ifndef F_SETFD
#define F_SETFD 2
#endif
#ifndef F_SETFL
#define F_SETFL 4
#endif
#ifndef F_SETLEASE
#define F_SETLEASE 106
#endif
#ifndef F_SETLK
#define F_SETLK 8
#endif
#ifndef F_SETLKW
#define F_SETLKW 9
#endif
#ifndef F_SETLKWTIMEOUT
#define F_SETLKWTIMEOUT 10
#endif
#ifndef F_SETNOSIGPIPE
#define F_SETNOSIGPIPE 73
#endif
#ifndef F_SETOWN
#define F_SETOWN 6
#endif
#ifndef F_SETPROTECTIONCLASS
#define F_SETPROTECTIONCLASS 64
#endif
#ifndef F_SETSIZE
#define F_SETSIZE 43
#endif
#ifndef F_SINGLE_WRITER
#define F_SINGLE_WRITER 76
#endif
#ifndef F_SPECULATIVE_READ
#define F_SPECULATIVE_READ 101
#endif
#ifndef F_TEST
#define F_TEST 3
#endif
#ifndef F_THAW_FS
#define F_THAW_FS 54
#endif
#ifndef F_TLOCK
#define F_TLOCK 2
#endif
#ifndef F_TRANSCODEKEY
#define F_TRANSCODEKEY 75
#endif
#ifndef F_TRANSFEREXTENTS
#define F_TRANSFEREXTENTS 110
#endif
#ifndef F_TRIM_ACTIVE_FILE
#define F_TRIM_ACTIVE_FILE 100
#endif
#ifndef F_ULOCK
#define F_ULOCK 0
#endif
#ifndef F_UNLCK
#define F_UNLCK 2
#endif
#ifndef F_VOLPOSMODE
#define F_VOLPOSMODE 4
#endif
#ifndef F_WRLCK
#define F_WRLCK 3
#endif
#ifndef ICANON
#define ICANON 0x00000100
#endif
#ifndef INET6_ADDRSTRLEN
#define INET6_ADDRSTRLEN 46
#endif
#ifndef INET_ADDRSTRLEN
#define INET_ADDRSTRLEN 16
#endif
#ifndef IOV_MAX
#define IOV_MAX 1024
#endif
#ifndef IPPROTO_3PC
#define IPPROTO_3PC 34
#endif
#ifndef IPPROTO_ADFS
#define IPPROTO_ADFS 68
#endif
#ifndef IPPROTO_AH
#define IPPROTO_AH 51
#endif
#ifndef IPPROTO_AHIP
#define IPPROTO_AHIP 61
#endif
#ifndef IPPROTO_APES
#define IPPROTO_APES 99
#endif
#ifndef IPPROTO_ARGUS
#define IPPROTO_ARGUS 13
#endif
#ifndef IPPROTO_AX25
#define IPPROTO_AX25 93
#endif
#ifndef IPPROTO_BHA
#define IPPROTO_BHA 49
#endif
#ifndef IPPROTO_BLT
#define IPPROTO_BLT 30
#endif
#ifndef IPPROTO_BRSATMON
#define IPPROTO_BRSATMON 76
#endif
#ifndef IPPROTO_CFTP
#define IPPROTO_CFTP 62
#endif
#ifndef IPPROTO_CHAOS
#define IPPROTO_CHAOS 16
#endif
#ifndef IPPROTO_CMTP
#define IPPROTO_CMTP 38
#endif
#ifndef IPPROTO_CPHB
#define IPPROTO_CPHB 73
#endif
#ifndef IPPROTO_CPNX
#define IPPROTO_CPNX 72
#endif
#ifndef IPPROTO_DDP
#define IPPROTO_DDP 37
#endif
#ifndef IPPROTO_DGP
#define IPPROTO_DGP 86
#endif
#ifndef IPPROTO_DIVERT
#define IPPROTO_DIVERT 254
#endif
#ifndef IPPROTO_DONE
#define IPPROTO_DONE 257
#endif
#ifndef IPPROTO_DSTOPTS
#define IPPROTO_DSTOPTS 60
#endif
#ifndef IPPROTO_EGP
#define IPPROTO_EGP 8
#endif
#ifndef IPPROTO_EMCON
#define IPPROTO_EMCON 14
#endif
#ifndef IPPROTO_ENCAP
#define IPPROTO_ENCAP 98
#endif
#ifndef IPPROTO_EON
#define IPPROTO_EON 80
#endif
#ifndef IPPROTO_ESP
#define IPPROTO_ESP 50
#endif
#ifndef IPPROTO_ETHERIP
#define IPPROTO_ETHERIP 97
#endif
#ifndef IPPROTO_FRAGMENT
#define IPPROTO_FRAGMENT 44
#endif
#ifndef IPPROTO_GGP
#define IPPROTO_GGP 3
#endif
#ifndef IPPROTO_GMTP
#define IPPROTO_GMTP 100
#endif
#ifndef IPPROTO_GRE
#define IPPROTO_GRE 47
#endif
#ifndef IPPROTO_HELLO
#define IPPROTO_HELLO 63
#endif
#ifndef IPPROTO_HMP
#define IPPROTO_HMP 20
#endif
#ifndef IPPROTO_HOPOPTS
#define IPPROTO_HOPOPTS 0
#endif
#ifndef IPPROTO_ICMP
#define IPPROTO_ICMP 1
#endif
#ifndef IPPROTO_ICMPV6
#define IPPROTO_ICMPV6 58
#endif
#ifndef IPPROTO_IDP
#define IPPROTO_IDP 22
#endif
#ifndef IPPROTO_IDPR
#define IPPROTO_IDPR 35
#endif
#ifndef IPPROTO_IDRP
#define IPPROTO_IDRP 45
#endif
#ifndef IPPROTO_IGMP
#define IPPROTO_IGMP 2
#endif
#ifndef IPPROTO_IGP
#define IPPROTO_IGP 85
#endif
#ifndef IPPROTO_IGRP
#define IPPROTO_IGRP 88
#endif
#ifndef IPPROTO_IL
#define IPPROTO_IL 40
#endif
#ifndef IPPROTO_INLSP
#define IPPROTO_INLSP 52
#endif
#ifndef IPPROTO_INP
#define IPPROTO_INP 32
#endif
#ifndef IPPROTO_IP
#define IPPROTO_IP 0
#endif
#ifndef IPPROTO_IPCOMP
#define IPPROTO_IPCOMP 108
#endif
#ifndef IPPROTO_IPCV
#define IPPROTO_IPCV 71
#endif
#ifndef IPPROTO_IPEIP
#define IPPROTO_IPEIP 94
#endif
#ifndef IPPROTO_IPPC
#define IPPROTO_IPPC 67
#endif
#ifndef IPPROTO_IPV4
#define IPPROTO_IPV4 4
#endif
#ifndef IPPROTO_IPV6
#define IPPROTO_IPV6 41
#endif
#ifndef IPPROTO_IRTP
#define IPPROTO_IRTP 28
#endif
#ifndef IPPROTO_KRYPTOLAN
#define IPPROTO_KRYPTOLAN 65
#endif
#ifndef IPPROTO_LARP
#define IPPROTO_LARP 91
#endif
#ifndef IPPROTO_LEAF1
#define IPPROTO_LEAF1 25
#endif
#ifndef IPPROTO_LEAF2
#define IPPROTO_LEAF2 26
#endif
#ifndef IPPROTO_MAX
#define IPPROTO_MAX 256
#endif
#ifndef IPPROTO_MEAS
#define IPPROTO_MEAS 19
#endif
#ifndef IPPROTO_MHRP
#define IPPROTO_MHRP 48
#endif
#ifndef IPPROTO_MICP
#define IPPROTO_MICP 95
#endif
#ifndef IPPROTO_MTP
#define IPPROTO_MTP 92
#endif
#ifndef IPPROTO_MUX
#define IPPROTO_MUX 18
#endif
#ifndef IPPROTO_ND
#define IPPROTO_ND 77
#endif
#ifndef IPPROTO_NHRP
#define IPPROTO_NHRP 54
#endif
#ifndef IPPROTO_NONE
#define IPPROTO_NONE 59
#endif
#ifndef IPPROTO_NSP
#define IPPROTO_NSP 31
#endif
#ifndef IPPROTO_NVPII
#define IPPROTO_NVPII 11
#endif
#ifndef IPPROTO_OSPFIGP
#define IPPROTO_OSPFIGP 89
#endif
#ifndef IPPROTO_PGM
#define IPPROTO_PGM 113
#endif
#ifndef IPPROTO_PIGP
#define IPPROTO_PIGP 9
#endif
#ifndef IPPROTO_PIM
#define IPPROTO_PIM 103
#endif
#ifndef IPPROTO_PRM
#define IPPROTO_PRM 21
#endif
#ifndef IPPROTO_PUP
#define IPPROTO_PUP 12
#endif
#ifndef IPPROTO_PVP
#define IPPROTO_PVP 75
#endif
#ifndef IPPROTO_RAW
#define IPPROTO_RAW 255
#endif
#ifndef IPPROTO_RCCMON
#define IPPROTO_RCCMON 10
#endif
#ifndef IPPROTO_RDP
#define IPPROTO_RDP 27
#endif
#ifndef IPPROTO_ROUTING
#define IPPROTO_ROUTING 43
#endif
#ifndef IPPROTO_RSVP
#define IPPROTO_RSVP 46
#endif
#ifndef IPPROTO_RVD
#define IPPROTO_RVD 66
#endif
#ifndef IPPROTO_SATEXPAK
#define IPPROTO_SATEXPAK 64
#endif
#ifndef IPPROTO_SATMON
#define IPPROTO_SATMON 69
#endif
#ifndef IPPROTO_SCCSP
#define IPPROTO_SCCSP 96
#endif
#ifndef IPPROTO_SCTP
#define IPPROTO_SCTP 132
#endif
#ifndef IPPROTO_SDRP
#define IPPROTO_SDRP 42
#endif
#ifndef IPPROTO_SEP
#define IPPROTO_SEP 33
#endif
#ifndef IPPROTO_SRPC
#define IPPROTO_SRPC 90
#endif
#ifndef IPPROTO_ST
#define IPPROTO_ST 7
#endif
#ifndef IPPROTO_SVMTP
#define IPPROTO_SVMTP 82
#endif
#ifndef IPPROTO_SWIPE
#define IPPROTO_SWIPE 53
#endif
#ifndef IPPROTO_TCF
#define IPPROTO_TCF 87
#endif
#ifndef IPPROTO_TCP
#define IPPROTO_TCP 6
#endif
#ifndef IPPROTO_TP
#define IPPROTO_TP 29
#endif
#ifndef IPPROTO_TPXX
#define IPPROTO_TPXX 39
#endif
#ifndef IPPROTO_TRUNK1
#define IPPROTO_TRUNK1 23
#endif
#ifndef IPPROTO_TRUNK2
#define IPPROTO_TRUNK2 24
#endif
#ifndef IPPROTO_TTP
#define IPPROTO_TTP 84
#endif
#ifndef IPPROTO_UDP
#define IPPROTO_UDP 17
#endif
#ifndef IPPROTO_VINES
#define IPPROTO_VINES 83
#endif
#ifndef IPPROTO_VISA
#define IPPROTO_VISA 70
#endif
#ifndef IPPROTO_VMTP
#define IPPROTO_VMTP 81
#endif
#ifndef IPPROTO_WBEXPAK
#define IPPROTO_WBEXPAK 79
#endif
#ifndef IPPROTO_WBMON
#define IPPROTO_WBMON 78
#endif
#ifndef IPPROTO_WSN
#define IPPROTO_WSN 74
#endif
#ifndef IPPROTO_XNET
#define IPPROTO_XNET 15
#endif
#ifndef IPPROTO_XTP
#define IPPROTO_XTP 36
#endif
#ifndef IPV6_2292DSTOPTS
#define IPV6_2292DSTOPTS 23
#endif
#ifndef IPV6_2292HOPLIMIT
#define IPV6_2292HOPLIMIT 20
#endif
#ifndef IPV6_2292HOPOPTS
#define IPV6_2292HOPOPTS 22
#endif
#ifndef IPV6_2292NEXTHOP
#define IPV6_2292NEXTHOP 21
#endif
#ifndef IPV6_2292PKTINFO
#define IPV6_2292PKTINFO 19
#endif
#ifndef IPV6_2292PKTOPTIONS
#define IPV6_2292PKTOPTIONS 25
#endif
#ifndef IPV6_2292RTHDR
#define IPV6_2292RTHDR 24
#endif
#ifndef IPV6_ADDR_MC_FLAGS_PREFIX
#define IPV6_ADDR_MC_FLAGS_PREFIX 0x20
#endif
#ifndef IPV6_ADDR_MC_FLAGS_TRANSIENT
#define IPV6_ADDR_MC_FLAGS_TRANSIENT 0x10
#endif
#ifndef IPV6_BOUND_IF
#define IPV6_BOUND_IF 125
#endif
#ifndef IPV6_CHECKSUM
#define IPV6_CHECKSUM 26
#endif
#ifndef IPV6_DEFAULT_MULTICAST_HOPS
#define IPV6_DEFAULT_MULTICAST_HOPS 1
#endif
#ifndef IPV6_DEFAULT_MULTICAST_LOOP
#define IPV6_DEFAULT_MULTICAST_LOOP 1
#endif
#ifndef IPV6_FAITH
#define IPV6_FAITH 29
#endif
#ifndef IPV6_FW_ADD
#define IPV6_FW_ADD 30
#endif
#ifndef IPV6_FW_DEL
#define IPV6_FW_DEL 31
#endif
#ifndef IPV6_FW_FLUSH
#define IPV6_FW_FLUSH 32
#endif
#ifndef IPV6_FW_GET
#define IPV6_FW_GET 34
#endif
#ifndef IPV6_FW_ZERO
#define IPV6_FW_ZERO 33
#endif
#ifndef IPV6_IPSEC_POLICY
#define IPV6_IPSEC_POLICY 28
#endif
#ifndef IPV6_JOIN_GROUP
#define IPV6_JOIN_GROUP 12
#endif
#ifndef IPV6_LEAVE_GROUP
#define IPV6_LEAVE_GROUP 13
#endif
#ifndef IPV6_MAX_GROUP_SRC_FILTER
#define IPV6_MAX_GROUP_SRC_FILTER 512
#endif
#ifndef IPV6_MAX_MEMBERSHIPS
#define IPV6_MAX_MEMBERSHIPS 4095
#endif
#ifndef IPV6_MAX_SOCK_SRC_FILTER
#define IPV6_MAX_SOCK_SRC_FILTER 128
#endif
#ifndef IPV6_MIN_MEMBERSHIPS
#define IPV6_MIN_MEMBERSHIPS 31
#endif
#ifndef IPV6_MULTICAST_HOPS
#define IPV6_MULTICAST_HOPS 10
#endif
#ifndef IPV6_MULTICAST_IF
#define IPV6_MULTICAST_IF 9
#endif
#ifndef IPV6_MULTICAST_LOOP
#define IPV6_MULTICAST_LOOP 11
#endif
#ifndef IPV6_PORTRANGE
#define IPV6_PORTRANGE 14
#endif
#ifndef IPV6_PORTRANGE_DEFAULT
#define IPV6_PORTRANGE_DEFAULT 0
#endif
#ifndef IPV6_PORTRANGE_HIGH
#define IPV6_PORTRANGE_HIGH 1
#endif
#ifndef IPV6_PORTRANGE_LOW
#define IPV6_PORTRANGE_LOW 2
#endif
#ifndef IPV6_RECVTCLASS
#define IPV6_RECVTCLASS 35
#endif
#ifndef IPV6_RTHDR_LOOSE
#define IPV6_RTHDR_LOOSE 0
#endif
#ifndef IPV6_RTHDR_STRICT
#define IPV6_RTHDR_STRICT 1
#endif
#ifndef IPV6_RTHDR_TYPE_0
#define IPV6_RTHDR_TYPE_0 0
#endif
#ifndef IPV6_SOCKOPT_RESERVED1
#define IPV6_SOCKOPT_RESERVED1 3
#endif
#ifndef IPV6_TCLASS
#define IPV6_TCLASS 36
#endif
#ifndef IPV6_UNICAST_HOPS
#define IPV6_UNICAST_HOPS 4
#endif
#ifndef IPV6_V6ONLY
#define IPV6_V6ONLY 27
#endif
#ifndef IP_ADD_MEMBERSHIP
#define IP_ADD_MEMBERSHIP 12
#endif
#ifndef IP_ADD_SOURCE_MEMBERSHIP
#define IP_ADD_SOURCE_MEMBERSHIP 70
#endif
#ifndef IP_BLOCK_SOURCE
#define IP_BLOCK_SOURCE 72
#endif
#ifndef IP_BOUND_IF
#define IP_BOUND_IF 25
#endif
#ifndef IP_DEFAULT_MULTICAST_LOOP
#define IP_DEFAULT_MULTICAST_LOOP 1
#endif
#ifndef IP_DEFAULT_MULTICAST_TTL
#define IP_DEFAULT_MULTICAST_TTL 1
#endif
#ifndef IP_DONTFRAG
#define IP_DONTFRAG 28
#endif
#ifndef IP_DROP_MEMBERSHIP
#define IP_DROP_MEMBERSHIP 13
#endif
#ifndef IP_DROP_SOURCE_MEMBERSHIP
#define IP_DROP_SOURCE_MEMBERSHIP 71
#endif
#ifndef IP_DUMMYNET_CONFIGURE
#define IP_DUMMYNET_CONFIGURE 60
#endif
#ifndef IP_DUMMYNET_DEL
#define IP_DUMMYNET_DEL 61
#endif
#ifndef IP_DUMMYNET_FLUSH
#define IP_DUMMYNET_FLUSH 62
#endif
#ifndef IP_DUMMYNET_GET
#define IP_DUMMYNET_GET 64
#endif
#ifndef IP_FAITH
#define IP_FAITH 22
#endif
#ifndef IP_FW_ADD
#define IP_FW_ADD 40
#endif
#ifndef IP_FW_DEL
#define IP_FW_DEL 41
#endif
#ifndef IP_FW_FLUSH
#define IP_FW_FLUSH 42
#endif
#ifndef IP_FW_GET
#define IP_FW_GET 44
#endif
#ifndef IP_FW_RESETLOG
#define IP_FW_RESETLOG 45
#endif
#ifndef IP_FW_ZERO
#define IP_FW_ZERO 43
#endif
#ifndef IP_HDRINCL
#define IP_HDRINCL 2
#endif
#ifndef IP_IPSEC_POLICY
#define IP_IPSEC_POLICY 21
#endif
#ifndef IP_MAX_GROUP_SRC_FILTER
#define IP_MAX_GROUP_SRC_FILTER 512
#endif
#ifndef IP_MAX_MEMBERSHIPS
#define IP_MAX_MEMBERSHIPS 4095
#endif
#ifndef IP_MAX_SOCK_MUTE_FILTER
#define IP_MAX_SOCK_MUTE_FILTER 128
#endif
#ifndef IP_MAX_SOCK_SRC_FILTER
#define IP_MAX_SOCK_SRC_FILTER 128
#endif
#ifndef IP_MIN_MEMBERSHIPS
#define IP_MIN_MEMBERSHIPS 31
#endif
#ifndef IP_MSFILTER
#define IP_MSFILTER 74
#endif
#ifndef IP_MULTICAST_IF
#define IP_MULTICAST_IF 9
#endif
#ifndef IP_MULTICAST_IFINDEX
#define IP_MULTICAST_IFINDEX 66
#endif
#ifndef IP_MULTICAST_LOOP
#define IP_MULTICAST_LOOP 11
#endif
#ifndef IP_MULTICAST_TTL
#define IP_MULTICAST_TTL 10
#endif
#ifndef IP_MULTICAST_VIF
#define IP_MULTICAST_VIF 14
#endif
#ifndef IP_NAT__XXX
#define IP_NAT__XXX 55
#endif
#ifndef IP_OLD_FW_ADD
#define IP_OLD_FW_ADD 50
#endif
#ifndef IP_OLD_FW_DEL
#define IP_OLD_FW_DEL 51
#endif
#ifndef IP_OLD_FW_FLUSH
#define IP_OLD_FW_FLUSH 52
#endif
#ifndef IP_OLD_FW_GET
#define IP_OLD_FW_GET 54
#endif
#ifndef IP_OLD_FW_RESETLOG
#define IP_OLD_FW_RESETLOG 56
#endif
#ifndef IP_OLD_FW_ZERO
#define IP_OLD_FW_ZERO 53
#endif
#ifndef IP_OPTIONS
#define IP_OPTIONS 1
#endif
#ifndef IP_PKTINFO
#define IP_PKTINFO 26
#endif
#ifndef IP_PORTRANGE
#define IP_PORTRANGE 19
#endif
#ifndef IP_PORTRANGE_DEFAULT
#define IP_PORTRANGE_DEFAULT 0
#endif
#ifndef IP_PORTRANGE_HIGH
#define IP_PORTRANGE_HIGH 1
#endif
#ifndef IP_PORTRANGE_LOW
#define IP_PORTRANGE_LOW 2
#endif
#ifndef IP_RECVDSTADDR
#define IP_RECVDSTADDR 7
#endif
#ifndef IP_RECVIF
#define IP_RECVIF 20
#endif
#ifndef IP_RECVOPTS
#define IP_RECVOPTS 5
#endif
#ifndef IP_RECVRETOPTS
#define IP_RECVRETOPTS 6
#endif
#ifndef IP_RECVTOS
#define IP_RECVTOS 27
#endif
#ifndef IP_RECVTTL
#define IP_RECVTTL 24
#endif
#ifndef IP_RETOPTS
#define IP_RETOPTS 8
#endif
#ifndef IP_RSVP_OFF
#define IP_RSVP_OFF 16
#endif
#ifndef IP_RSVP_ON
#define IP_RSVP_ON 15
#endif
#ifndef IP_RSVP_VIF_OFF
#define IP_RSVP_VIF_OFF 18
#endif
#ifndef IP_RSVP_VIF_ON
#define IP_RSVP_VIF_ON 17
#endif
#ifndef IP_STRIPHDR
#define IP_STRIPHDR 23
#endif
#ifndef IP_TOS
#define IP_TOS 3
#endif
#ifndef IP_TRAFFIC_MGT_BACKGROUND
#define IP_TRAFFIC_MGT_BACKGROUND 65
#endif
#ifndef IP_TTL
#define IP_TTL 4
#endif
#ifndef IP_UNBLOCK_SOURCE
#define IP_UNBLOCK_SOURCE 73
#endif
#ifndef LOCK_EX
#define LOCK_EX 0x02
#endif
#ifndef LOCK_NB
#define LOCK_NB 0x04
#endif
#ifndef LOCK_SH
#define LOCK_SH 0x01
#endif
#ifndef LOCK_UN
#define LOCK_UN 0x08
#endif
#ifndef MAP_32BIT
#define MAP_32BIT 0x8000
#endif
#ifndef MAP_ANON
#define MAP_ANON 0x1000
#endif
#ifndef MAP_FILE
#define MAP_FILE 0x0000
#endif
#ifndef MAP_FIXED
#define MAP_FIXED 0x0010
#endif
#ifndef MAP_HASSEMAPHORE
#define MAP_HASSEMAPHORE 0x0200
#endif
#ifndef MAP_JIT
#define MAP_JIT 0x0800
#endif
#ifndef MAP_NOCACHE
#define MAP_NOCACHE 0x0400
#endif
#ifndef MAP_NOEXTEND
#define MAP_NOEXTEND 0x0100
#endif
#ifndef MAP_NORESERVE
#define MAP_NORESERVE 0x0040
#endif
#ifndef MAP_PRIVATE
#define MAP_PRIVATE 0x0002
#endif
#ifndef MAP_RENAME
#define MAP_RENAME 0x0020
#endif
#ifndef MAP_RESERVED0080
#define MAP_RESERVED0080 0x0080
#endif
#ifndef MAP_RESILIENT_CODESIGN
#define MAP_RESILIENT_CODESIGN 0x2000
#endif
#ifndef MAP_RESILIENT_MEDIA
#define MAP_RESILIENT_MEDIA 0x4000
#endif
#ifndef MAP_SHARED
#define MAP_SHARED 0x0001
#endif
#ifndef MAP_TPRO
#define MAP_TPRO 0x80000
#endif
#ifndef MAP_TRANSLATED_ALLOW_EXECUTE
#define MAP_TRANSLATED_ALLOW_EXECUTE 0x20000
#endif
#ifndef MAP_UNIX03
#define MAP_UNIX03 0x40000
#endif
#ifndef MSG_CTRUNC
#define MSG_CTRUNC 0x20
#endif
#ifndef MSG_DONTROUTE
#define MSG_DONTROUTE 0x4
#endif
#ifndef MSG_DONTWAIT
#define MSG_DONTWAIT 0x80
#endif
#ifndef MSG_EOF
#define MSG_EOF 0x100
#endif
#ifndef MSG_EOR
#define MSG_EOR 0x8
#endif
#ifndef MSG_FLUSH
#define MSG_FLUSH 0x400
#endif
#ifndef MSG_HAVEMORE
#define MSG_HAVEMORE 0x2000
#endif
#ifndef MSG_HOLD
#define MSG_HOLD 0x800
#endif
#ifndef MSG_NEEDSA
#define MSG_NEEDSA 0x10000
#endif
#ifndef MSG_NOSIGNAL
#define MSG_NOSIGNAL 0x80000
#endif
#ifndef MSG_OOB
#define MSG_OOB 0x1
#endif
#ifndef MSG_PEEK
#define MSG_PEEK 0x2
#endif
#ifndef MSG_RCVMORE
#define MSG_RCVMORE 0x4000
#endif
#ifndef MSG_SEND
#define MSG_SEND 0x1000
#endif
#ifndef MSG_TRUNC
#define MSG_TRUNC 0x10
#endif
#ifndef MSG_WAITALL
#define MSG_WAITALL 0x40
#endif
#ifndef MSG_WAITSTREAM
#define MSG_WAITSTREAM 0x200
#endif
#ifndef MS_ASYNC
#define MS_ASYNC 0x0001
#endif
#ifndef MS_DEACTIVATE
#define MS_DEACTIVATE 0x0008
#endif
#ifndef MS_INVALIDATE
#define MS_INVALIDATE 0x0002
#endif
#ifndef MS_KILLPAGES
#define MS_KILLPAGES 0x0004
#endif
#ifndef MS_SYNC
#define MS_SYNC 0x0010
#endif
#ifndef NI_DGRAM
#define NI_DGRAM 0x00000010
#endif
#ifndef NI_MAXHOST
#define NI_MAXHOST 1025
#endif
#ifndef NI_MAXSERV
#define NI_MAXSERV 32
#endif
#ifndef NI_NAMEREQD
#define NI_NAMEREQD 0x00000004
#endif
#ifndef NI_NOFQDN
#define NI_NOFQDN 0x00000001
#endif
#ifndef NI_NUMERICHOST
#define NI_NUMERICHOST 0x00000002
#endif
#ifndef NI_NUMERICSCOPE
#define NI_NUMERICSCOPE 0x00000100
#endif
#ifndef NI_NUMERICSERV
#define NI_NUMERICSERV 0x00000008
#endif
#ifndef NI_WITHSCOPEID
#define NI_WITHSCOPEID 0x00000020
#endif
#ifndef O_ACCMODE
#define O_ACCMODE 0x0003
#endif
#ifndef O_ALERT
#define O_ALERT 0x20000000
#endif
#ifndef O_APPEND
#define O_APPEND 0x00000008
#endif
#ifndef O_ASYNC
#define O_ASYNC 0x00000040
#endif
#ifndef O_CLOEXEC
#define O_CLOEXEC 0x01000000
#endif
#ifndef O_CLOFORK
#define O_CLOFORK 0x08000000
#endif
#ifndef O_CREAT
#define O_CREAT 0x00000200
#endif
#ifndef O_DIRECTORY
#define O_DIRECTORY 0x00100000
#endif
#ifndef O_DP_AUTHENTICATE
#define O_DP_AUTHENTICATE 0x0004
#endif
#ifndef O_DP_GETRAWENCRYPTED
#define O_DP_GETRAWENCRYPTED 0x0001
#endif
#ifndef O_DP_GETRAWUNENCRYPTED
#define O_DP_GETRAWUNENCRYPTED 0x0002
#endif
#ifndef O_DSYNC
#define O_DSYNC 0x400000
#endif
#ifndef O_EVTONLY
#define O_EVTONLY 0x00008000
#endif
#ifndef O_EXCL
#define O_EXCL 0x00000800
#endif
#ifndef O_EXEC
#define O_EXEC 0x40000000
#endif
#ifndef O_EXLOCK
#define O_EXLOCK 0x00000020
#endif
#ifndef O_NOCTTY
#define O_NOCTTY 0x00020000
#endif
#ifndef O_NOFOLLOW
#define O_NOFOLLOW 0x00000100
#endif
#ifndef O_NOFOLLOW_ANY
#define O_NOFOLLOW_ANY 0x20000000
#endif
#ifndef O_NONBLOCK
#define O_NONBLOCK 0x00000004
#endif
#ifndef O_POPUP
#define O_POPUP 0x80000000
#endif
#ifndef O_RDONLY
#define O_RDONLY 0x0000
#endif
#ifndef O_RDWR
#define O_RDWR 0x0002
#endif
#ifndef O_RESOLVE_BENEATH
#define O_RESOLVE_BENEATH 0x00001000
#endif
#ifndef O_SHLOCK
#define O_SHLOCK 0x00000010
#endif
#ifndef O_SYMLINK
#define O_SYMLINK 0x00200000
#endif
#ifndef O_SYNC
#define O_SYNC 0x0080
#endif
#ifndef O_TRUNC
#define O_TRUNC 0x00000400
#endif
#ifndef O_UNIQUE
#define O_UNIQUE 0x00002000
#endif
#ifndef O_WRONLY
#define O_WRONLY 0x0001
#endif
#ifndef PATH_MAX
#define PATH_MAX 1024
#endif
#ifndef POLLATTRIB
#define POLLATTRIB 0x0400
#endif
#ifndef POLLERR
#define POLLERR 0x0008
#endif
#ifndef POLLEXTEND
#define POLLEXTEND 0x0200
#endif
#ifndef POLLHUP
#define POLLHUP 0x0010
#endif
#ifndef POLLIN
#define POLLIN 0x0001
#endif
#ifndef POLLNLINK
#define POLLNLINK 0x0800
#endif
#ifndef POLLNVAL
#define POLLNVAL 0x0020
#endif
#ifndef POLLOUT
#define POLLOUT 0x0004
#endif
#ifndef POLLPRI
#define POLLPRI 0x0002
#endif
#ifndef POLLRDBAND
#define POLLRDBAND 0x0080
#endif
#ifndef POLLRDNORM
#define POLLRDNORM 0x0040
#endif
#ifndef POLLWRBAND
#define POLLWRBAND 0x0100
#endif
#ifndef POLLWRITE
#define POLLWRITE 0x1000
#endif
#ifndef POLL_ERR
#define POLL_ERR 4
#endif
#ifndef POLL_HUP
#define POLL_HUP 6
#endif
#ifndef POLL_IN
#define POLL_IN 1
#endif
#ifndef POLL_MSG
#define POLL_MSG 3
#endif
#ifndef POLL_OUT
#define POLL_OUT 2
#endif
#ifndef POLL_PRI
#define POLL_PRI 5
#endif
#ifndef POSIX_SPAWN_CLOEXEC_DEFAULT
#define POSIX_SPAWN_CLOEXEC_DEFAULT 0x4000
#endif
#ifndef POSIX_SPAWN_NP_CSM_ALL
#define POSIX_SPAWN_NP_CSM_ALL 0x0001
#endif
#ifndef POSIX_SPAWN_NP_CSM_NOSMT
#define POSIX_SPAWN_NP_CSM_NOSMT 0x0002
#endif
#ifndef POSIX_SPAWN_NP_CSM_TECS
#define POSIX_SPAWN_NP_CSM_TECS 0x0004
#endif
#ifndef POSIX_SPAWN_PANIC_ON_CRASH
#define POSIX_SPAWN_PANIC_ON_CRASH 0x1
#endif
#ifndef POSIX_SPAWN_PANIC_ON_EXIT
#define POSIX_SPAWN_PANIC_ON_EXIT 0x4
#endif
#ifndef POSIX_SPAWN_PANIC_ON_NON_ZERO_EXIT
#define POSIX_SPAWN_PANIC_ON_NON_ZERO_EXIT 0x2
#endif
#ifndef POSIX_SPAWN_PANIC_ON_SPAWN_FAIL
#define POSIX_SPAWN_PANIC_ON_SPAWN_FAIL 0x8
#endif
#ifndef POSIX_SPAWN_PCONTROL_KILL
#define POSIX_SPAWN_PCONTROL_KILL 0x0003
#endif
#ifndef POSIX_SPAWN_PCONTROL_NONE
#define POSIX_SPAWN_PCONTROL_NONE 0x0000
#endif
#ifndef POSIX_SPAWN_PCONTROL_SUSPEND
#define POSIX_SPAWN_PCONTROL_SUSPEND 0x0002
#endif
#ifndef POSIX_SPAWN_PCONTROL_THROTTLE
#define POSIX_SPAWN_PCONTROL_THROTTLE 0x0001
#endif
#ifndef POSIX_SPAWN_RESETIDS
#define POSIX_SPAWN_RESETIDS 0x0001
#endif
#ifndef POSIX_SPAWN_SETEXEC
#define POSIX_SPAWN_SETEXEC 0x0040
#endif
#ifndef POSIX_SPAWN_SETPGROUP
#define POSIX_SPAWN_SETPGROUP 0x0002
#endif
#ifndef POSIX_SPAWN_SETSID
#define POSIX_SPAWN_SETSID 0x0400
#endif
#ifndef POSIX_SPAWN_SETSIGDEF
#define POSIX_SPAWN_SETSIGDEF 0x0004
#endif
#ifndef POSIX_SPAWN_SETSIGMASK
#define POSIX_SPAWN_SETSIGMASK 0x0008
#endif
#ifndef POSIX_SPAWN_START_SUSPENDED
#define POSIX_SPAWN_START_SUSPENDED 0x0080
#endif
#ifndef PROT_EXEC
#define PROT_EXEC 0x04
#endif
#ifndef PROT_NONE
#define PROT_NONE 0x00
#endif
#ifndef PROT_READ
#define PROT_READ 0x01
#endif
#ifndef PROT_WRITE
#define PROT_WRITE 0x02
#endif
#ifndef RLIMIT_AS
#define RLIMIT_AS 5
#endif
#ifndef RLIMIT_CORE
#define RLIMIT_CORE 4
#endif
#ifndef RLIMIT_CPU
#define RLIMIT_CPU 0
#endif
#ifndef RLIMIT_CPU_USAGE_MONITOR
#define RLIMIT_CPU_USAGE_MONITOR 0x2
#endif
#ifndef RLIMIT_DATA
#define RLIMIT_DATA 2
#endif
#ifndef RLIMIT_FOOTPRINT_INTERVAL
#define RLIMIT_FOOTPRINT_INTERVAL 0x4
#endif
#ifndef RLIMIT_FSIZE
#define RLIMIT_FSIZE 1
#endif
#ifndef RLIMIT_MEMLOCK
#define RLIMIT_MEMLOCK 6
#endif
#ifndef RLIMIT_NOFILE
#define RLIMIT_NOFILE 8
#endif
#ifndef RLIMIT_NPROC
#define RLIMIT_NPROC 7
#endif
#ifndef RLIMIT_STACK
#define RLIMIT_STACK 3
#endif
#ifndef RLIMIT_THREAD_CPULIMITS
#define RLIMIT_THREAD_CPULIMITS 0x3
#endif
#ifndef RLIMIT_WAKEUPS_MONITOR
#define RLIMIT_WAKEUPS_MONITOR 0x1
#endif
#ifndef RTLD_FIRST
#define RTLD_FIRST 0x100
#endif
#ifndef RTLD_GLOBAL
#define RTLD_GLOBAL 0x8
#endif
#ifndef RTLD_LAZY
#define RTLD_LAZY 0x1
#endif
#ifndef RTLD_LOCAL
#define RTLD_LOCAL 0x4
#endif
#ifndef RTLD_NODELETE
#define RTLD_NODELETE 0x80
#endif
#ifndef RTLD_NOLOAD
#define RTLD_NOLOAD 0x10
#endif
#ifndef RTLD_NOW
#define RTLD_NOW 0x2
#endif
#ifndef SA_64REGSET
#define SA_64REGSET 0x0200
#endif
#ifndef SA_NOCLDSTOP
#define SA_NOCLDSTOP 0x0008
#endif
#ifndef SA_NOCLDWAIT
#define SA_NOCLDWAIT 0x0020
#endif
#ifndef SA_NODEFER
#define SA_NODEFER 0x0010
#endif
#ifndef SA_ONSTACK
#define SA_ONSTACK 0x0001
#endif
#ifndef SA_RESETHAND
#define SA_RESETHAND 0x0004
#endif
#ifndef SA_RESTART
#define SA_RESTART 0x0002
#endif
#ifndef SA_SIGINFO
#define SA_SIGINFO 0x0040
#endif
#ifndef SA_USERTRAMP
#define SA_USERTRAMP 0x0100
#endif
#ifndef SEEK_CUR
#define SEEK_CUR 1
#endif
#ifndef SEEK_DATA
#define SEEK_DATA 4
#endif
#ifndef SEEK_END
#define SEEK_END 2
#endif
#ifndef SEEK_HOLE
#define SEEK_HOLE 3
#endif
#ifndef SEEK_SET
#define SEEK_SET 0
#endif
#ifndef SHUT_RD
#define SHUT_RD 0
#endif
#ifndef SHUT_RDWR
#define SHUT_RDWR 2
#endif
#ifndef SHUT_WR
#define SHUT_WR 1
#endif
#ifndef SIGABRT
#define SIGABRT 6
#endif
#ifndef SIGALRM
#define SIGALRM 14
#endif
#ifndef SIGBUS
#define SIGBUS 10
#endif
#ifndef SIGCHLD
#define SIGCHLD 20
#endif
#ifndef SIGCONT
#define SIGCONT 19
#endif
#ifndef SIGEMT
#define SIGEMT 7
#endif
#ifndef SIGFPE
#define SIGFPE 8
#endif
#ifndef SIGHUP
#define SIGHUP 1
#endif
#ifndef SIGILL
#define SIGILL 4
#endif
#ifndef SIGINFO
#define SIGINFO 29
#endif
#ifndef SIGINT
#define SIGINT 2
#endif
#ifndef SIGIO
#define SIGIO 23
#endif
#ifndef SIGKILL
#define SIGKILL 9
#endif
#ifndef SIGPIPE
#define SIGPIPE 13
#endif
#ifndef SIGPROF
#define SIGPROF 27
#endif
#ifndef SIGQUIT
#define SIGQUIT 3
#endif
#ifndef SIGSEGV
#define SIGSEGV 11
#endif
#ifndef SIGSTKSZ
#define SIGSTKSZ 131072
#endif
#ifndef SIGSTOP
#define SIGSTOP 17
#endif
#ifndef SIGSYS
#define SIGSYS 12
#endif
#ifndef SIGTERM
#define SIGTERM 15
#endif
#ifndef SIGTRAP
#define SIGTRAP 5
#endif
#ifndef SIGTSTP
#define SIGTSTP 18
#endif
#ifndef SIGTTIN
#define SIGTTIN 21
#endif
#ifndef SIGTTOU
#define SIGTTOU 22
#endif
#ifndef SIGURG
#define SIGURG 16
#endif
#ifndef SIGUSR1
#define SIGUSR1 30
#endif
#ifndef SIGUSR2
#define SIGUSR2 31
#endif
#ifndef SIGVTALRM
#define SIGVTALRM 26
#endif
#ifndef SIGWINCH
#define SIGWINCH 28
#endif
#ifndef SIGXCPU
#define SIGXCPU 24
#endif
#ifndef SIGXFSZ
#define SIGXFSZ 25
#endif
#ifndef SIG_BLOCK
#define SIG_BLOCK 1
#endif
#ifndef SIG_SETMASK
#define SIG_SETMASK 3
#endif
#ifndef SIG_UNBLOCK
#define SIG_UNBLOCK 2
#endif
#ifndef SOCK_DGRAM
#define SOCK_DGRAM 2
#endif
#ifndef SOCK_MAXADDRLEN
#define SOCK_MAXADDRLEN 255
#endif
#ifndef SOCK_RAW
#define SOCK_RAW 3
#endif
#ifndef SOCK_RDM
#define SOCK_RDM 4
#endif
#ifndef SOCK_SEQPACKET
#define SOCK_SEQPACKET 5
#endif
#ifndef SOCK_STREAM
#define SOCK_STREAM 1
#endif
#ifndef SOL_SOCKET
#define SOL_SOCKET 0xffff
#endif
#ifndef SO_ACCEPTCONN
#define SO_ACCEPTCONN 0x0002
#endif
#ifndef SO_BINDTODEVICE
#define SO_BINDTODEVICE 0x1134
#endif
#ifndef SO_BROADCAST
#define SO_BROADCAST 0x0020
#endif
#ifndef SO_DEBUG
#define SO_DEBUG 0x0001
#endif
#ifndef SO_DONTROUTE
#define SO_DONTROUTE 0x0010
#endif
#ifndef SO_DONTTRUNC
#define SO_DONTTRUNC 0x2000
#endif
#ifndef SO_ERROR
#define SO_ERROR 0x1007
#endif
#ifndef SO_KEEPALIVE
#define SO_KEEPALIVE 0x0008
#endif
#ifndef SO_LABEL
#define SO_LABEL 0x1010
#endif
#ifndef SO_LINGER
#define SO_LINGER 0x0080
#endif
#ifndef SO_LINGER_SEC
#define SO_LINGER_SEC 0x1080
#endif
#ifndef SO_MAX_PACING_RATE
#define SO_MAX_PACING_RATE 0x1136
#endif
#ifndef SO_NETSVC_MARKING_LEVEL
#define SO_NETSVC_MARKING_LEVEL 0x1119
#endif
#ifndef SO_NET_SERVICE_TYPE
#define SO_NET_SERVICE_TYPE 0x1116
#endif
#ifndef SO_NKE
#define SO_NKE 0x1021
#endif
#ifndef SO_NOADDRERR
#define SO_NOADDRERR 0x1023
#endif
#ifndef SO_NOSIGPIPE
#define SO_NOSIGPIPE 0x1022
#endif
#ifndef SO_NOTIFYCONFLICT
#define SO_NOTIFYCONFLICT 0x1026
#endif
#ifndef SO_NP_EXTENSIONS
#define SO_NP_EXTENSIONS 0x1083
#endif
#ifndef SO_NREAD
#define SO_NREAD 0x1020
#endif
#ifndef SO_NUMRCVPKT
#define SO_NUMRCVPKT 0x1112
#endif
#ifndef SO_NWRITE
#define SO_NWRITE 0x1024
#endif
#ifndef SO_OOBINLINE
#define SO_OOBINLINE 0x0100
#endif
#ifndef SO_PEERLABEL
#define SO_PEERLABEL 0x1011
#endif
#ifndef SO_RANDOMPORT
#define SO_RANDOMPORT 0x1082
#endif
#ifndef SO_RCVBUF
#define SO_RCVBUF 0x1002
#endif
#ifndef SO_RCVLOWAT
#define SO_RCVLOWAT 0x1004
#endif
#ifndef SO_RCVTIMEO
#define SO_RCVTIMEO 0x1006
#endif
#ifndef SO_RESOLVER_SIGNATURE
#define SO_RESOLVER_SIGNATURE 0x1131
#endif
#ifndef SO_REUSEADDR
#define SO_REUSEADDR 0x0004
#endif
#ifndef SO_REUSEPORT
#define SO_REUSEPORT 0x0200
#endif
#ifndef SO_REUSESHAREUID
#define SO_REUSESHAREUID 0x1025
#endif
#ifndef SO_SNDBUF
#define SO_SNDBUF 0x1001
#endif
#ifndef SO_SNDLOWAT
#define SO_SNDLOWAT 0x1003
#endif
#ifndef SO_SNDTIMEO
#define SO_SNDTIMEO 0x1005
#endif
#ifndef SO_TIMESTAMP
#define SO_TIMESTAMP 0x0400
#endif
#ifndef SO_TIMESTAMP_MONOTONIC
#define SO_TIMESTAMP_MONOTONIC 0x0800
#endif
#ifndef SO_TYPE
#define SO_TYPE 0x1008
#endif
#ifndef SO_UPCALLCLOSEWAIT
#define SO_UPCALLCLOSEWAIT 0x1027
#endif
#ifndef SO_USELOOPBACK
#define SO_USELOOPBACK 0x0040
#endif
#ifndef SO_WANTMORE
#define SO_WANTMORE 0x4000
#endif
#ifndef SO_WANTOOBFLAG
#define SO_WANTOOBFLAG 0x8000
#endif
#ifndef STDERR_FILENO
#define STDERR_FILENO 2
#endif
#ifndef STDIN_FILENO
#define STDIN_FILENO 0
#endif
#ifndef STDOUT_FILENO
#define STDOUT_FILENO 1
#endif
#ifndef S_IFBLK
#define S_IFBLK 0060000
#endif
#ifndef S_IFCHR
#define S_IFCHR 0020000
#endif
#ifndef S_IFDIR
#define S_IFDIR 0040000
#endif
#ifndef S_IFIFO
#define S_IFIFO 0010000
#endif
#ifndef S_IFLNK
#define S_IFLNK 0120000
#endif
#ifndef S_IFREG
#define S_IFREG 0100000
#endif
#ifndef S_IFSOCK
#define S_IFSOCK 0140000
#endif
#ifndef S_IFWHT
#define S_IFWHT 0160000
#endif
#ifndef S_IRGRP
#define S_IRGRP 0000040
#endif
#ifndef S_IROTH
#define S_IROTH 0000004
#endif
#ifndef S_IRUSR
#define S_IRUSR 0000400
#endif
#ifndef S_IRWXG
#define S_IRWXG 0000070
#endif
#ifndef S_IRWXO
#define S_IRWXO 0000007
#endif
#ifndef S_IRWXU
#define S_IRWXU 0000700
#endif
#ifndef S_ISGID
#define S_ISGID 0002000
#endif
#ifndef S_ISUID
#define S_ISUID 0004000
#endif
#ifndef S_ISVTX
#define S_ISVTX 0001000
#endif
#ifndef S_IWGRP
#define S_IWGRP 0000020
#endif
#ifndef S_IWOTH
#define S_IWOTH 0000002
#endif
#ifndef S_IWUSR
#define S_IWUSR 0000200
#endif
#ifndef S_IXGRP
#define S_IXGRP 0000010
#endif
#ifndef S_IXOTH
#define S_IXOTH 0000001
#endif
#ifndef S_IXUSR
#define S_IXUSR 0000100
#endif
#ifndef TCP_CONNECTIONTIMEOUT
#define TCP_CONNECTIONTIMEOUT 0x20
#endif
#ifndef TCP_CONNECTION_INFO
#define TCP_CONNECTION_INFO 0x106
#endif
#ifndef TCP_ENABLE_ECN
#define TCP_ENABLE_ECN 0x104
#endif
#ifndef TCP_FASTOPEN
#define TCP_FASTOPEN 0x105
#endif
#ifndef TCP_KEEPALIVE
#define TCP_KEEPALIVE 0x10
#endif
#ifndef TCP_KEEPCNT
#define TCP_KEEPCNT 0x102
#endif
#ifndef TCP_KEEPINTVL
#define TCP_KEEPINTVL 0x101
#endif
#ifndef TCP_MAXSEG
#define TCP_MAXSEG 0x02
#endif
#ifndef TCP_MAXWIN
#define TCP_MAXWIN 65535
#endif
#ifndef TCP_MAX_SACK
#define TCP_MAX_SACK 4
#endif
#ifndef TCP_MAX_WINSHIFT
#define TCP_MAX_WINSHIFT 14
#endif
#ifndef TCP_MINMSS
#define TCP_MINMSS 216
#endif
#ifndef TCP_MSS
#define TCP_MSS 512
#endif
#ifndef TCP_NODELAY
#define TCP_NODELAY 0x01
#endif
#ifndef TCP_NOOPT
#define TCP_NOOPT 0x08
#endif
#ifndef TCP_NOPUSH
#define TCP_NOPUSH 0x04
#endif
#ifndef TCP_NOTSENT_LOWAT
#define TCP_NOTSENT_LOWAT 0x201
#endif
#ifndef TCP_RXT_CONNDROPTIME
#define TCP_RXT_CONNDROPTIME 0x80
#endif
#ifndef TCP_RXT_FINDROP
#define TCP_RXT_FINDROP 0x100
#endif
#ifndef TCP_SENDMOREACKS
#define TCP_SENDMOREACKS 0x103
#endif
#ifndef TCSADRAIN
#define TCSADRAIN 1
#endif
#ifndef TCSAFLUSH
#define TCSAFLUSH 2
#endif
#ifndef TCSANOW
#define TCSANOW 0
#endif
#ifndef TCSASOFT
#define TCSASOFT 0x10
#endif
#ifndef TIOCM_CAR
#define TIOCM_CAR 0100
#endif
#ifndef TIOCM_CTS
#define TIOCM_CTS 0040
#endif
#ifndef TIOCM_DSR
#define TIOCM_DSR 0400
#endif
#ifndef TIOCM_DTR
#define TIOCM_DTR 0002
#endif
#ifndef TIOCM_LE
#define TIOCM_LE 0001
#endif
#ifndef TIOCM_RNG
#define TIOCM_RNG 0200
#endif
#ifndef TIOCM_RTS
#define TIOCM_RTS 0004
#endif
#ifndef TIOCM_SR
#define TIOCM_SR 0020
#endif
#ifndef TIOCM_ST
#define TIOCM_ST 0010
#endif
#ifndef TIOCPKT_DATA
#define TIOCPKT_DATA 0x00
#endif
#ifndef TIOCPKT_DOSTOP
#define TIOCPKT_DOSTOP 0x20
#endif
#ifndef TIOCPKT_FLUSHREAD
#define TIOCPKT_FLUSHREAD 0x01
#endif
#ifndef TIOCPKT_FLUSHWRITE
#define TIOCPKT_FLUSHWRITE 0x02
#endif
#ifndef TIOCPKT_IOCTL
#define TIOCPKT_IOCTL 0x40
#endif
#ifndef TIOCPKT_NOSTOP
#define TIOCPKT_NOSTOP 0x10
#endif
#ifndef TIOCPKT_START
#define TIOCPKT_START 0x08
#endif
#ifndef TIOCPKT_STOP
#define TIOCPKT_STOP 0x04
#endif

/* libc do libSystem */
void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void *realloc(void *p, size_t n);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
void *memmove(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);
int memcmp(const void *a, const void *b, size_t n);
void *memchr(const void *s, int c, size_t n);
size_t strlen(const char *s);
size_t strnlen(const char *s, size_t n);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, size_t n);
int strcasecmp(const char *a, const char *b);
int strncasecmp(const char *a, const char *b, size_t n);
char *strchr(const char *s, int c);
char *strrchr(const char *s, int c);
char *strstr(const char *a, const char *b);
char *strdup(const char *s);
char *strndup(const char *s, size_t n);
char *strerror(int e);
int strerror_r(int e, char *b, size_t n);
char *strsignal(int s);
size_t strspn(const char *s, const char *a);
size_t strcspn(const char *s, const char *a);
char *strpbrk(const char *s, const char *a);
size_t strlcpy(char *d, const char *s, size_t n);
size_t strlcat(char *d, const char *s, size_t n);
long strtol(const char *s, char **e, int b);
unsigned long strtoul(const char *s, char **e, int b);
long long strtoll(const char *s, char **e, int b);
unsigned long long strtoull(const char *s, char **e, int b);
double strtod(const char *s, char **e);
int atoi(const char *s);
int snprintf(char *b, size_t n, const char *f, ...);
int vsnprintf(char *b, size_t n, const char *f, va_list ap);
int sscanf(const char *s, const char *f, ...);
void qsort(void *b, size_t n, size_t s, int (*cmp)(const void *, const void *));
void abort(void);
void exit(int c);
void _exit(int c);
int atexit(void (*f)(void));
int *__error(void);
char *getenv(const char *n);
int setenv(const char *n, const char *v, int o);
int unsetenv(const char *n);
char *getcwd(char *b, size_t n);
int chdir(const char *p);
int access(const char *p, int m);
int stat(const char *p, struct stat *st);
int lstat(const char *p, struct stat *st);
int fstat(int fd, struct stat *st);
int chmod(const char *p, mode_t m);
int fchmod(int fd, mode_t m);
int chown(const char *p, uid_t u, gid_t g);
int mkdir(const char *p, mode_t m);
int rmdir(const char *p);
int unlink(const char *p);
int rename(const char *a, const char *b);
int link(const char *a, const char *b);
int symlink(const char *a, const char *b);
ssize_t readlink(const char *p, char *b, size_t n);
char *realpath(const char *p, char *r);
int mkfifo(const char *p, mode_t m);
int mkstemp(char *t);
int utimes(const char *p, const struct timeval *t);
int futimes(int fd, const struct timeval *t);
int truncate(const char *p, off_t n);
int ftruncate(int fd, off_t n);
int open(const char *p, int fl, ...);
int close(int fd);
ssize_t read(int fd, void *b, size_t n);
ssize_t write(int fd, const void *b, size_t n);
ssize_t pread(int fd, void *b, size_t n, off_t o);
ssize_t pwrite(int fd, const void *b, size_t n, off_t o);
ssize_t readv(int fd, const struct iovec *v, int n);
ssize_t writev(int fd, const struct iovec *v, int n);
off_t lseek(int fd, off_t o, int w);
int dup(int fd);
int dup2(int a, int b);
int pipe(int fds[2]);
int fcntl(int fd, int cmd, ...);
int ioctl(int fd, unsigned long r, ...);
int flock(int fd, int op);
int fsync(int fd);
int fdatasync(int fd);
int isatty(int fd);
int poll(struct pollfd *f, nfds_t n, int ms);
DIR *opendir(const char *p);
struct dirent *readdir(DIR *d);
void rewinddir(DIR *d);
int closedir(DIR *d);
void *mmap(void *a, size_t n, int prot, int fl, int fd, off_t o);
int munmap(void *a, size_t n);
int shm_open(const char *n, int fl, ...);
int shm_unlink(const char *n);
void *dlopen(const char *p, int m);
void *dlsym(void *h, const char *s);
int dlclose(void *h);
char *dlerror(void);
pid_t getpid(void);
pid_t getppid(void);
pid_t fork(void);
pid_t setsid(void);
int execve(const char *p, char *const a[], char *const e[]);
int execv(const char *p, char *const a[]);
int execvp(const char *p, char *const a[]);
pid_t waitpid(pid_t p, int *st, int o);
int kill(pid_t p, int s);
int posix_spawn(pid_t *pid, const char *p, const posix_spawn_file_actions_t *fa, const posix_spawnattr_t *at,
                char *const a[], char *const e[]);
int posix_spawnp(pid_t *pid, const char *p, const posix_spawn_file_actions_t *fa, const posix_spawnattr_t *at,
                 char *const a[], char *const e[]);
int posix_spawn_file_actions_init(posix_spawn_file_actions_t *fa);
int posix_spawn_file_actions_destroy(posix_spawn_file_actions_t *fa);
int posix_spawn_file_actions_adddup2(posix_spawn_file_actions_t *fa, int a, int b);
int posix_spawn_file_actions_addclose(posix_spawn_file_actions_t *fa, int a);
uid_t getuid(void);
uid_t geteuid(void);
gid_t getgid(void);
gid_t getegid(void);
struct passwd *getpwnam(const char *n);
struct passwd *getpwuid(uid_t u);
struct group *getgrnam(const char *n);
struct group *getgrgid(gid_t g);
int gethostname(char *b, size_t n);
int getrlimit(int r, struct rlimit *l);
int setrlimit(int r, const struct rlimit *l);
long sysconf(int n);
int usleep(unsigned us);
int nanosleep(const struct timespec *a, struct timespec *b);
int gettimeofday(struct timeval *tv, void *tz);
time_t time(time_t *t);
struct tm *localtime_r(const time_t *t, struct tm *r);
struct tm *gmtime_r(const time_t *t, struct tm *r);
time_t mktime(struct tm *t);
time_t timegm(struct tm *t);
size_t strftime(char *s, size_t n, const char *f, const struct tm *t);
void tzset(void);
int sigaction(int s, const struct sigaction *a, struct sigaction *o);
int sigprocmask(int how, const sigset_t *s, sigset_t *o);
int pthread_sigmask(int how, const sigset_t *s, sigset_t *o);
int sigemptyset(sigset_t *s);
int sigfillset(sigset_t *s);
int sigaddset(sigset_t *s, int n);
int sigdelset(sigset_t *s, int n);
int sigwait(const sigset_t *s, int *n);
void (*signal(int s, void (*h)(int)))(int);
int raise(int s);
char *getpass(const char *p);
char *readpassphrase(const char *p, char *b, size_t n, int fl);
void arc4random_buf(void *b, size_t n);
unsigned arc4random(void);
int socket(int d, int t, int p);
int socketpair(int d, int t, int p, int sv[2]);
int bind(int s, const struct sockaddr *a, socklen_t n);
int listen(int s, int n);
int accept(int s, struct sockaddr *a, socklen_t *n);
int connect(int s, const struct sockaddr *a, socklen_t n);
ssize_t send(int s, const void *b, size_t n, int f);
ssize_t recv(int s, void *b, size_t n, int f);
ssize_t sendto(int s, const void *b, size_t n, int f, const struct sockaddr *a, socklen_t l);
ssize_t recvfrom(int s, void *b, size_t n, int f, struct sockaddr *a, socklen_t *l);
ssize_t sendmsg(int s, const struct msghdr *m, int f);
int shutdown(int s, int h);
int setsockopt(int s, int lv, int o, const void *v, socklen_t n);
int getsockopt(int s, int lv, int o, void *v, socklen_t *n);
int getsockname(int s, struct sockaddr *a, socklen_t *n);
int getpeername(int s, struct sockaddr *a, socklen_t *n);
int getaddrinfo(const char *h, const char *s, const struct addrinfo *hi, struct addrinfo **r);
void freeaddrinfo(struct addrinfo *a);
const char *gai_strerror(int e);
int getnameinfo(const struct sockaddr *a, socklen_t n, char *h, socklen_t hn, char *s, socklen_t sn, int fl);
struct servent *getservbyname(const char *n, const char *p);
const char *inet_ntop(int af, const void *s, char *d, socklen_t n);
int inet_pton(int af, const char *s, void *d);
in_addr_t inet_addr(const char *s);
char *inet_ntoa(struct in_addr a);
unsigned if_nametoindex(const char *n);
char *if_indextoname(unsigned i, char *n);
int sched_yield(void);
int pthread_create(pthread_t *t, const pthread_attr_t *a, void *(*f)(void *), void *arg);
int pthread_join(pthread_t t, void **r);
int pthread_detach(pthread_t t);
void pthread_exit(void *r);
pthread_t pthread_self(void);
int pthread_equal(pthread_t a, pthread_t b);
int pthread_once(pthread_once_t *o, void (*f)(void));
int pthread_attr_init(pthread_attr_t *a);
int pthread_attr_destroy(pthread_attr_t *a);
int pthread_attr_setdetachstate(pthread_attr_t *a, int d);
int pthread_attr_getdetachstate(const pthread_attr_t *a, int *d);
int pthread_attr_setstacksize(pthread_attr_t *a, size_t n);
int pthread_attr_setguardsize(pthread_attr_t *a, size_t n);
int pthread_mutex_init(pthread_mutex_t *m, const pthread_mutexattr_t *a);
int pthread_mutex_destroy(pthread_mutex_t *m);
int pthread_mutex_lock(pthread_mutex_t *m);
int pthread_mutex_trylock(pthread_mutex_t *m);
int pthread_mutex_unlock(pthread_mutex_t *m);
int pthread_mutexattr_init(pthread_mutexattr_t *a);
int pthread_mutexattr_destroy(pthread_mutexattr_t *a);
int pthread_mutexattr_settype(pthread_mutexattr_t *a, int t);
int pthread_mutexattr_setpshared(pthread_mutexattr_t *a, int s);
int pthread_cond_init(pthread_cond_t *c, const pthread_condattr_t *a);
int pthread_cond_destroy(pthread_cond_t *c);
int pthread_cond_wait(pthread_cond_t *c, pthread_mutex_t *m);
int pthread_cond_timedwait(pthread_cond_t *c, pthread_mutex_t *m, const struct timespec *t);
int pthread_cond_timedwait_relative_np(pthread_cond_t *c, pthread_mutex_t *m, const struct timespec *t);
int pthread_cond_signal(pthread_cond_t *c);
int pthread_cond_broadcast(pthread_cond_t *c);
int pthread_rwlock_init(pthread_rwlock_t *l, const pthread_rwlockattr_t *a);
int pthread_rwlock_destroy(pthread_rwlock_t *l);
int pthread_rwlock_rdlock(pthread_rwlock_t *l);
int pthread_rwlock_wrlock(pthread_rwlock_t *l);
int pthread_rwlock_tryrdlock(pthread_rwlock_t *l);
int pthread_rwlock_trywrlock(pthread_rwlock_t *l);
int pthread_rwlock_unlock(pthread_rwlock_t *l);
int pthread_key_create(pthread_key_t *k, void (*dtor)(void *));
int pthread_key_delete(pthread_key_t k);
void *pthread_getspecific(pthread_key_t k);
int pthread_setspecific(pthread_key_t k, const void *v);
int pthread_kill(pthread_t t, int s);
#endif
