/*
 * mOS libSystem — declarações públicas do APR 1.x do macOS (/usr/include/apr-1 do MacOSX.sdk: apr.h e os headers
 * da libapr-1), só tipos, constantes e assinaturas, sem os comentários, para os arquivos apr_onda12*.c. O APR é
 * Apache-2.0; o código do mOS é escrito a partir destas declarações. Os tipos do libc do macOS vêm de
 * tclapr_sis_onda12.h. Sem os rótulos asm "$INODE64" do SDK: o libSystem exporta o nome simples e o carregador
 * Mach-O tira o sufixo $INODE64 do import; e sem os __attribute__((nonnull)), que deixariam o compilador apagar os
 * testes de NULL do código.
 */
#ifndef MOS_APR_ONDA12_H
#define MOS_APR_ONDA12_H
#include "tclapr_sis_onda12.h"
typedef struct __NSModule *NSModule;            /* mach-o/dyld.h: o apr_os_dso_handle_t do APR do macOS */
#define APR_H 
#define APR_INLINE __inline__
#define APR_HAS_INLINE 1
#define APR_HAVE_ARPA_INET_H 1
#define APR_HAVE_CONIO_H 0
#define APR_HAVE_CRYPT_H 0
#define APR_HAVE_CTYPE_H 1
#define APR_HAVE_DIRENT_H 1
#define APR_HAVE_ERRNO_H 1
#define APR_HAVE_FCNTL_H 1
#define APR_HAVE_IO_H 0
#define APR_HAVE_LIMITS_H 1
#define APR_HAVE_NETDB_H 1
#define APR_HAVE_NETINET_IN_H 1
#define APR_HAVE_NETINET_SCTP_H 0
#define APR_HAVE_NETINET_SCTP_UIO_H 0
#define APR_HAVE_NETINET_TCP_H 1
#define APR_HAVE_PROCESS_H 0
#define APR_HAVE_PTHREAD_H 1
#define APR_HAVE_SEMAPHORE_H 1
#define APR_HAVE_SIGNAL_H 1
#define APR_HAVE_STDARG_H 1
#define APR_HAVE_STDDEF_H 1
#define APR_HAVE_STDINT_H 1
#define APR_HAVE_STDIO_H 1
#define APR_HAVE_STDLIB_H 1
#define APR_HAVE_STRING_H 1
#define APR_HAVE_STRINGS_H 1
#define APR_HAVE_INTTYPES_H 1
#define APR_HAVE_SYS_IOCTL_H 1
#define APR_HAVE_SYS_SENDFILE_H 0
#define APR_HAVE_SYS_SIGNAL_H 1
#define APR_HAVE_SYS_SOCKET_H 1
#define APR_HAVE_SYS_SOCKIO_H 1
#define APR_HAVE_SYS_SYSLIMITS_H 1
#define APR_HAVE_SYS_TIME_H 1
#define APR_HAVE_SYS_TYPES_H 1
#define APR_HAVE_SYS_UIO_H 1
#define APR_HAVE_SYS_UN_H 1
#define APR_HAVE_SYS_WAIT_H 1
#define APR_HAVE_TIME_H 1
#define APR_HAVE_UNISTD_H 1
#define APR_HAVE_WINDOWS_H 0
#define APR_HAVE_WINSOCK2_H 0
#undef DARWIN
#undef DARWIN_10
#define DARWIN 
#define DARWIN_10 
#define APR_HAVE_SHMEM_MMAP_TMP 1
#define APR_HAVE_SHMEM_MMAP_SHM 1
#define APR_HAVE_SHMEM_MMAP_ZERO 0
#define APR_HAVE_SHMEM_SHMGET_ANON 1
#define APR_HAVE_SHMEM_SHMGET 1
#define APR_HAVE_SHMEM_MMAP_ANON 1
#define APR_HAVE_SHMEM_BEOS 0
#define APR_USE_SHMEM_MMAP_TMP 0
#define APR_USE_SHMEM_MMAP_SHM 1
#define APR_USE_SHMEM_MMAP_ZERO 0
#define APR_USE_SHMEM_SHMGET_ANON 0
#define APR_USE_SHMEM_SHMGET 0
#define APR_USE_SHMEM_MMAP_ANON 1
#define APR_USE_SHMEM_BEOS 0
#define APR_USE_FLOCK_SERIALIZE 1
#define APR_USE_SYSVSEM_SERIALIZE 0
#define APR_USE_POSIXSEM_SERIALIZE 0
#define APR_USE_FCNTL_SERIALIZE 0
#define APR_USE_PROC_PTHREAD_SERIALIZE 0
#define APR_USE_PTHREAD_SERIALIZE 1
#define APR_HAS_FLOCK_SERIALIZE 1
#define APR_HAS_SYSVSEM_SERIALIZE 1
#define APR_HAS_POSIXSEM_SERIALIZE 1
#define APR_HAS_FCNTL_SERIALIZE 1
#define APR_HAS_PROC_PTHREAD_SERIALIZE 0
#define APR_PROCESS_LOCK_IS_GLOBAL 0
#define APR_HAVE_CORKABLE_TCP 1
#define APR_HAVE_GETRLIMIT 1
#define APR_HAVE_IN_ADDR 1
#define APR_HAVE_INET_ADDR 1
#define APR_HAVE_INET_NETWORK 1
#define APR_HAVE_IPV6 1
#define APR_HAVE_SOCKADDR_UN 1
#define APR_HAVE_MEMMOVE 1
#define APR_HAVE_SETRLIMIT 1
#define APR_HAVE_SIGACTION 1
#define APR_HAVE_SIGSUSPEND 1
#define APR_HAVE_SIGWAIT 1
#define APR_HAVE_SA_STORAGE 1
#define APR_HAVE_STRCASECMP 1
#define APR_HAVE_STRDUP 1
#define APR_HAVE_STRICMP 0
#define APR_HAVE_STRNCASECMP 1
#define APR_HAVE_STRNICMP 0
#define APR_HAVE_STRSTR 1
#define APR_HAVE_MEMCHR 1
#define APR_HAVE_STRUCT_RLIMIT 1
#define APR_HAVE_UNION_SEMUN 1
#define APR_HAVE_SCTP 0
#define APR_HAVE_IOVEC 1
#define APR_HAS_SHARED_MEMORY 1
#define APR_HAS_THREADS 1
#define APR_HAS_SENDFILE 1
#define APR_HAS_MMAP 1
#define APR_HAS_FORK 1
#define APR_HAS_RANDOM 1
#define APR_HAS_OTHER_CHILD 1
#define APR_HAS_DSO 1
#define APR_HAS_SO_ACCEPTFILTER 0
#define APR_HAS_UNICODE_FS 0
#define APR_HAS_PROC_INVOKED 0
#define APR_HAS_USER 1
#define APR_HAS_LARGE_FILES 0
#define APR_HAS_XTHREAD_FILES 0
#define APR_HAS_OS_UUID 1
#define APR_HAS_TIMEDLOCKS 1
#define APR_PROCATTR_USER_SET_REQUIRES_PASSWORD 0
#define APR_FILES_AS_SOCKETS 1
#define APR_CHARSET_EBCDIC 0
#define APR_TCP_NOPUSH_FLAG TCP_NOPUSH
#define APR_TCP_NODELAY_INHERITED 0
#define APR_O_NONBLOCK_INHERITED 0
typedef unsigned char apr_byte_t;
typedef short apr_int16_t;
typedef unsigned short apr_uint16_t;
typedef int apr_int32_t;
typedef unsigned int apr_uint32_t;
#define APR_SIZEOF_VOIDP 8
typedef int64_t apr_int64_t;
typedef uint64_t apr_uint64_t;
#define APR_INT64_C(val) INT64_C(val)
#define APR_UINT64_C(val) UINT64_C(val)
typedef size_t apr_size_t;
typedef ssize_t apr_ssize_t;
typedef off_t apr_off_t;
typedef socklen_t apr_socklen_t;
typedef ino_t apr_ino_t;
typedef apr_uint64_t apr_uintptr_t;
#define APR_IS_BIGENDIAN 0
#define APR_INT16_MIN INT16_MIN
#define APR_INT16_MAX INT16_MAX
#define APR_UINT16_MAX UINT16_MAX
#define APR_INT32_MIN INT32_MIN
#define APR_INT32_MAX INT32_MAX
#define APR_UINT32_MAX UINT32_MAX
#define APR_INT64_MIN INT64_MIN
#define APR_INT64_MAX INT64_MAX
#define APR_UINT64_MAX UINT64_MAX
#define APR_SIZE_MAX (~((apr_size_t)0))
#define APR_BEGIN_DECLS 
#define APR_END_DECLS 
#define APR_THREAD_FUNC 
#define APR_DECLARE(type) type
#define APR_DECLARE_NONSTD(type) type
#define APR_DECLARE_DATA 
#define APR_SSIZE_T_FMT "ld"
#define APR_SIZE_T_FMT "lu"
#define APR_OFF_T_FMT APR_INT64_T_FMT
#define APR_PID_T_FMT "d"
#define APR_INT64_T_FMT "lld"
#define APR_UINT64_T_FMT "llu"
#define APR_UINT64_T_HEX_FMT "llx"
#define APR_PROC_MUTEX_IS_GLOBAL 0
#define APR_EOL_STR "\n"
#define apr_wait_t int
#define APR_PATH_MAX PATH_MAX
#define APR_DSOPATH "DYLD_LIBRARY_PATH"
#define APR_ALLOCATOR_H 
#define APR_ERRNO_H 
typedef int apr_status_t;
char * apr_strerror(apr_status_t statcode, char *buf,
                                 apr_size_t bufsize);
#define APR_OS_START_ERROR 20000
#define APR_OS_ERRSPACE_SIZE 50000
#define APR_UTIL_ERRSPACE_SIZE 20000
#define APR_OS_START_STATUS (APR_OS_START_ERROR + APR_OS_ERRSPACE_SIZE)
#define APR_UTIL_START_STATUS (APR_OS_START_STATUS + (APR_OS_ERRSPACE_SIZE - APR_UTIL_ERRSPACE_SIZE))
#define APR_OS_START_USERERR (APR_OS_START_STATUS + APR_OS_ERRSPACE_SIZE)
#define APR_OS_START_USEERR APR_OS_START_USERERR
#define APR_OS_START_CANONERR (APR_OS_START_USERERR + (APR_OS_ERRSPACE_SIZE * 10))
#define APR_OS_START_EAIERR (APR_OS_START_CANONERR + APR_OS_ERRSPACE_SIZE)
#define APR_OS_START_SYSERR (APR_OS_START_EAIERR + APR_OS_ERRSPACE_SIZE)
#define APR_SUCCESS 0
#define APR_ENOSTAT (APR_OS_START_ERROR + 1)
#define APR_ENOPOOL (APR_OS_START_ERROR + 2)
#define APR_EBADDATE (APR_OS_START_ERROR + 4)
#define APR_EINVALSOCK (APR_OS_START_ERROR + 5)
#define APR_ENOPROC (APR_OS_START_ERROR + 6)
#define APR_ENOTIME (APR_OS_START_ERROR + 7)
#define APR_ENODIR (APR_OS_START_ERROR + 8)
#define APR_ENOLOCK (APR_OS_START_ERROR + 9)
#define APR_ENOPOLL (APR_OS_START_ERROR + 10)
#define APR_ENOSOCKET (APR_OS_START_ERROR + 11)
#define APR_ENOTHREAD (APR_OS_START_ERROR + 12)
#define APR_ENOTHDKEY (APR_OS_START_ERROR + 13)
#define APR_EGENERAL (APR_OS_START_ERROR + 14)
#define APR_ENOSHMAVAIL (APR_OS_START_ERROR + 15)
#define APR_EBADIP (APR_OS_START_ERROR + 16)
#define APR_EBADMASK (APR_OS_START_ERROR + 17)
#define APR_EDSOOPEN (APR_OS_START_ERROR + 19)
#define APR_EABSOLUTE (APR_OS_START_ERROR + 20)
#define APR_ERELATIVE (APR_OS_START_ERROR + 21)
#define APR_EINCOMPLETE (APR_OS_START_ERROR + 22)
#define APR_EABOVEROOT (APR_OS_START_ERROR + 23)
#define APR_EBADPATH (APR_OS_START_ERROR + 24)
#define APR_EPATHWILD (APR_OS_START_ERROR + 25)
#define APR_ESYMNOTFOUND (APR_OS_START_ERROR + 26)
#define APR_EPROC_UNKNOWN (APR_OS_START_ERROR + 27)
#define APR_ENOTENOUGHENTROPY (APR_OS_START_ERROR + 28)
#define APR_STATUS_IS_ENOSTAT(s) ((s) == APR_ENOSTAT)
#define APR_STATUS_IS_ENOPOOL(s) ((s) == APR_ENOPOOL)
#define APR_STATUS_IS_EBADDATE(s) ((s) == APR_EBADDATE)
#define APR_STATUS_IS_EINVALSOCK(s) ((s) == APR_EINVALSOCK)
#define APR_STATUS_IS_ENOPROC(s) ((s) == APR_ENOPROC)
#define APR_STATUS_IS_ENOTIME(s) ((s) == APR_ENOTIME)
#define APR_STATUS_IS_ENODIR(s) ((s) == APR_ENODIR)
#define APR_STATUS_IS_ENOLOCK(s) ((s) == APR_ENOLOCK)
#define APR_STATUS_IS_ENOPOLL(s) ((s) == APR_ENOPOLL)
#define APR_STATUS_IS_ENOSOCKET(s) ((s) == APR_ENOSOCKET)
#define APR_STATUS_IS_ENOTHREAD(s) ((s) == APR_ENOTHREAD)
#define APR_STATUS_IS_ENOTHDKEY(s) ((s) == APR_ENOTHDKEY)
#define APR_STATUS_IS_EGENERAL(s) ((s) == APR_EGENERAL)
#define APR_STATUS_IS_ENOSHMAVAIL(s) ((s) == APR_ENOSHMAVAIL)
#define APR_STATUS_IS_EBADIP(s) ((s) == APR_EBADIP)
#define APR_STATUS_IS_EBADMASK(s) ((s) == APR_EBADMASK)
#define APR_STATUS_IS_EDSOOPEN(s) ((s) == APR_EDSOOPEN)
#define APR_STATUS_IS_EABSOLUTE(s) ((s) == APR_EABSOLUTE)
#define APR_STATUS_IS_ERELATIVE(s) ((s) == APR_ERELATIVE)
#define APR_STATUS_IS_EINCOMPLETE(s) ((s) == APR_EINCOMPLETE)
#define APR_STATUS_IS_EABOVEROOT(s) ((s) == APR_EABOVEROOT)
#define APR_STATUS_IS_EBADPATH(s) ((s) == APR_EBADPATH)
#define APR_STATUS_IS_EPATHWILD(s) ((s) == APR_EPATHWILD)
#define APR_STATUS_IS_ESYMNOTFOUND(s) ((s) == APR_ESYMNOTFOUND)
#define APR_STATUS_IS_EPROC_UNKNOWN(s) ((s) == APR_EPROC_UNKNOWN)
#define APR_STATUS_IS_ENOTENOUGHENTROPY(s) ((s) == APR_ENOTENOUGHENTROPY)
#define APR_INCHILD (APR_OS_START_STATUS + 1)
#define APR_INPARENT (APR_OS_START_STATUS + 2)
#define APR_DETACH (APR_OS_START_STATUS + 3)
#define APR_NOTDETACH (APR_OS_START_STATUS + 4)
#define APR_CHILD_DONE (APR_OS_START_STATUS + 5)
#define APR_CHILD_NOTDONE (APR_OS_START_STATUS + 6)
#define APR_TIMEUP (APR_OS_START_STATUS + 7)
#define APR_INCOMPLETE (APR_OS_START_STATUS + 8)
#define APR_BADCH (APR_OS_START_STATUS + 12)
#define APR_BADARG (APR_OS_START_STATUS + 13)
#define APR_EOF (APR_OS_START_STATUS + 14)
#define APR_NOTFOUND (APR_OS_START_STATUS + 15)
#define APR_ANONYMOUS (APR_OS_START_STATUS + 19)
#define APR_FILEBASED (APR_OS_START_STATUS + 20)
#define APR_KEYBASED (APR_OS_START_STATUS + 21)
#define APR_EINIT (APR_OS_START_STATUS + 22)
#define APR_ENOTIMPL (APR_OS_START_STATUS + 23)
#define APR_EMISMATCH (APR_OS_START_STATUS + 24)
#define APR_EBUSY (APR_OS_START_STATUS + 25)
#define APR_STATUS_IS_INCHILD(s) ((s) == APR_INCHILD)
#define APR_STATUS_IS_INPARENT(s) ((s) == APR_INPARENT)
#define APR_STATUS_IS_DETACH(s) ((s) == APR_DETACH)
#define APR_STATUS_IS_NOTDETACH(s) ((s) == APR_NOTDETACH)
#define APR_STATUS_IS_CHILD_DONE(s) ((s) == APR_CHILD_DONE)
#define APR_STATUS_IS_CHILD_NOTDONE(s) ((s) == APR_CHILD_NOTDONE)
#define APR_STATUS_IS_TIMEUP(s) ((s) == APR_TIMEUP)
#define APR_STATUS_IS_INCOMPLETE(s) ((s) == APR_INCOMPLETE)
#define APR_STATUS_IS_BADCH(s) ((s) == APR_BADCH)
#define APR_STATUS_IS_BADARG(s) ((s) == APR_BADARG)
#define APR_STATUS_IS_EOF(s) ((s) == APR_EOF)
#define APR_STATUS_IS_NOTFOUND(s) ((s) == APR_NOTFOUND)
#define APR_STATUS_IS_ANONYMOUS(s) ((s) == APR_ANONYMOUS)
#define APR_STATUS_IS_FILEBASED(s) ((s) == APR_FILEBASED)
#define APR_STATUS_IS_KEYBASED(s) ((s) == APR_KEYBASED)
#define APR_STATUS_IS_EINIT(s) ((s) == APR_EINIT)
#define APR_STATUS_IS_ENOTIMPL(s) ((s) == APR_ENOTIMPL)
#define APR_STATUS_IS_EMISMATCH(s) ((s) == APR_EMISMATCH)
#define APR_STATUS_IS_EBUSY(s) ((s) == APR_EBUSY)
#define APR_EACCES EACCES
#define APR_EEXIST EEXIST
#define APR_ENAMETOOLONG ENAMETOOLONG
#define APR_ENOENT ENOENT
#define APR_ENOTDIR ENOTDIR
#define APR_ENOSPC ENOSPC
#define APR_ENOMEM ENOMEM
#define APR_EMFILE EMFILE
#define APR_ENFILE ENFILE
#define APR_EBADF EBADF
#define APR_EINVAL EINVAL
#define APR_ESPIPE ESPIPE
#define APR_EAGAIN EAGAIN
#define APR_EINTR EINTR
#define APR_ENOTSOCK ENOTSOCK
#define APR_ECONNREFUSED ECONNREFUSED
#define APR_EINPROGRESS EINPROGRESS
#define APR_ECONNABORTED ECONNABORTED
#define APR_ECONNRESET ECONNRESET
#define APR_ETIMEDOUT ETIMEDOUT
#define APR_EHOSTUNREACH EHOSTUNREACH
#define APR_ENETUNREACH ENETUNREACH
#define APR_EFTYPE EFTYPE
#define APR_EPIPE EPIPE
#define APR_EXDEV EXDEV
#define APR_ENOTEMPTY ENOTEMPTY
#define APR_EAFNOSUPPORT EAFNOSUPPORT
#define APR_EOPNOTSUPP EOPNOTSUPP
#define APR_ERANGE ERANGE
#define APR_FROM_OS_ERROR(e) (e)
#define APR_TO_OS_ERROR(e) (e)
#define apr_get_os_error() (errno)
#define apr_set_os_error(e) (errno = (e))
#define apr_get_netos_error() (errno)
#define apr_set_netos_error(e) (errno = (e))
#define APR_STATUS_IS_EACCES(s) ((s) == APR_EACCES)
#define APR_STATUS_IS_EEXIST(s) ((s) == APR_EEXIST)
#define APR_STATUS_IS_ENAMETOOLONG(s) ((s) == APR_ENAMETOOLONG)
#define APR_STATUS_IS_ENOENT(s) ((s) == APR_ENOENT)
#define APR_STATUS_IS_ENOTDIR(s) ((s) == APR_ENOTDIR)
#define APR_STATUS_IS_ENOSPC(s) ((s) == APR_ENOSPC || (s) == EDQUOT)
#define APR_STATUS_IS_ENOMEM(s) ((s) == APR_ENOMEM)
#define APR_STATUS_IS_EMFILE(s) ((s) == APR_EMFILE)
#define APR_STATUS_IS_ENFILE(s) ((s) == APR_ENFILE)
#define APR_STATUS_IS_EBADF(s) ((s) == APR_EBADF)
#define APR_STATUS_IS_EINVAL(s) ((s) == APR_EINVAL)
#define APR_STATUS_IS_ESPIPE(s) ((s) == APR_ESPIPE)
#define APR_STATUS_IS_EAGAIN(s) ((s) == APR_EAGAIN)
#define APR_STATUS_IS_EINTR(s) ((s) == APR_EINTR)
#define APR_STATUS_IS_ENOTSOCK(s) ((s) == APR_ENOTSOCK)
#define APR_STATUS_IS_ECONNREFUSED(s) ((s) == APR_ECONNREFUSED)
#define APR_STATUS_IS_EINPROGRESS(s) ((s) == APR_EINPROGRESS)
#define APR_STATUS_IS_ECONNABORTED(s) ((s) == APR_ECONNABORTED || (s) == EPROTO)
#define APR_STATUS_IS_ECONNRESET(s) ((s) == APR_ECONNRESET)
#define APR_STATUS_IS_ETIMEDOUT(s) ((s) == APR_ETIMEDOUT)
#define APR_STATUS_IS_EHOSTUNREACH(s) ((s) == APR_EHOSTUNREACH)
#define APR_STATUS_IS_ENETUNREACH(s) ((s) == APR_ENETUNREACH)
#define APR_STATUS_IS_EFTYPE(s) ((s) == APR_EFTYPE)
#define APR_STATUS_IS_EPIPE(s) ((s) == APR_EPIPE)
#define APR_STATUS_IS_EXDEV(s) ((s) == APR_EXDEV)
#define APR_STATUS_IS_ENOTEMPTY(s) ((s) == APR_ENOTEMPTY || (s) == APR_EEXIST)
#define APR_STATUS_IS_EAFNOSUPPORT(s) ((s) == APR_EAFNOSUPPORT)
#define APR_STATUS_IS_EOPNOTSUPP(s) ((s) == APR_EOPNOTSUPP)
#define APR_STATUS_IS_ERANGE(s) ((s) == APR_ERANGE)
#define APR_WANT_MEMFUNC 
#undef APR_WANT_MEMFUNC
typedef struct apr_allocator_t apr_allocator_t;
typedef struct apr_memnode_t apr_memnode_t;
struct apr_memnode_t {
    apr_memnode_t *next;
    apr_memnode_t **ref;
    apr_uint32_t index;
    apr_uint32_t free_index;
    char *first_avail;
    char *endp;
};
#define APR_MEMNODE_T_SIZE APR_ALIGN_DEFAULT(sizeof(apr_memnode_t))
#define APR_ALLOCATOR_MAX_FREE_UNLIMITED 0
apr_status_t apr_allocator_create(apr_allocator_t **allocator);
void apr_allocator_destroy(apr_allocator_t *allocator);
apr_memnode_t * apr_allocator_alloc(apr_allocator_t *allocator,
                                                 apr_size_t size);
void apr_allocator_free(apr_allocator_t *allocator,
                                     apr_memnode_t *memnode);
apr_size_t apr_allocator_align(apr_allocator_t *allocator,
                                            apr_size_t size);
#define APR_POOLS_H 
#define APR_GENERAL_H 
#define FALSE 0
#define TRUE (!FALSE)
#define APR_ASCII_BLANK '\040'
#define APR_ASCII_CR '\015'
#define APR_ASCII_LF '\012'
#define APR_ASCII_TAB '\011'
typedef int apr_signum_t;
#define APR_OFFSET(p_type,field) ((long) (((char *) (&(((p_type)NULL)->field))) - ((char *) NULL)))
#define APR_OFFSETOF(s_type,field) __builtin_offsetof(s_type,field)
#define APR_ALIGN(size,boundary) (((size) + ((boundary) - 1)) & ~((boundary) - 1))
#define APR_ALIGN_DEFAULT(size) APR_ALIGN(size, 8)
#define APR_STRINGIFY(n) APR_STRINGIFY_HELPER(n)
#define APR_STRINGIFY_HELPER(n) #n
apr_status_t apr_initialize(void);
apr_status_t apr_app_initialize(int *argc,
                                             char const * const * *argv,
                                             char const * const * *env);
void apr_terminate(void);
void apr_terminate2(void);
apr_status_t apr_generate_random_bytes(unsigned char * buf,
                                                    apr_size_t length);
#define APR_WANT_MEMFUNC 
#undef APR_WANT_MEMFUNC
typedef struct apr_pool_t apr_pool_t;
#define APR_POOL_DECLARE_ACCESSOR(type) APR_DECLARE(apr_pool_t *) apr_##type##_pool_get (const apr_##type##_t *the##type)
#define APR_POOL_IMPLEMENT_ACCESSOR(type) APR_DECLARE(apr_pool_t *) apr_##type##_pool_get (const apr_##type##_t *the##type) { return the##type->pool; }
#define APR_POOL_DEBUG 0
#define APR_POOL__FILE_LINE__ __FILE__ ":" APR_STRINGIFY(__LINE__)
typedef int (*apr_abortfunc_t)(int retcode);
apr_status_t apr_pool_initialize(void);
void apr_pool_terminate(void);
apr_status_t apr_pool_create_ex(apr_pool_t **newpool,
                                             apr_pool_t *parent,
                                             apr_abortfunc_t abort_fn,
                                             apr_allocator_t *allocator);
apr_status_t apr_pool_create_core_ex(apr_pool_t **newpool,
                                                  apr_abortfunc_t abort_fn,
                                                  apr_allocator_t *allocator);
apr_status_t apr_pool_create_unmanaged_ex(apr_pool_t **newpool,
                                                   apr_abortfunc_t abort_fn,
                                                   apr_allocator_t *allocator);
apr_status_t apr_pool_create_ex_debug(apr_pool_t **newpool,
                                                   apr_pool_t *parent,
                                                   apr_abortfunc_t abort_fn,
                                                   apr_allocator_t *allocator,
                                                   const char *file_line);
apr_status_t apr_pool_create_core_ex_debug(apr_pool_t **newpool,
                                                   apr_abortfunc_t abort_fn,
                                                   apr_allocator_t *allocator,
                                                   const char *file_line);
apr_status_t apr_pool_create_unmanaged_ex_debug(apr_pool_t **newpool,
                                                   apr_abortfunc_t abort_fn,
                                                   apr_allocator_t *allocator,
                                                   const char *file_line);
#define apr_pool_create(newpool,parent) apr_pool_create_ex(newpool, parent, NULL, NULL)
#define apr_pool_create_core(newpool) apr_pool_create_unmanaged_ex(newpool, NULL, NULL)
#define apr_pool_create_unmanaged(newpool) apr_pool_create_unmanaged_ex(newpool, NULL, NULL)
apr_allocator_t * apr_pool_allocator_get(apr_pool_t *pool);
void apr_pool_clear(apr_pool_t *p);
void apr_pool_clear_debug(apr_pool_t *p,
                                       const char *file_line);
void apr_pool_destroy(apr_pool_t *p);
void apr_pool_destroy_debug(apr_pool_t *p,
                                         const char *file_line);
void * apr_palloc(apr_pool_t *p, apr_size_t size);
void * apr_palloc_debug(apr_pool_t *p, apr_size_t size,
                                     const char *file_line);
#define apr_pcalloc(p,size) memset(apr_palloc(p, size), 0, size)
void * apr_pcalloc_debug(apr_pool_t *p, apr_size_t size,
                                      const char *file_line);
void apr_pool_abort_set(apr_abortfunc_t abortfunc,
                                     apr_pool_t *pool);
apr_abortfunc_t apr_pool_abort_get(apr_pool_t *pool);
apr_pool_t * apr_pool_parent_get(apr_pool_t *pool);
int apr_pool_is_ancestor(apr_pool_t *a, apr_pool_t *b);
void apr_pool_tag(apr_pool_t *pool, const char *tag);
apr_status_t apr_pool_userdata_set(const void *data,
                                                const char *key,
                                                apr_status_t (*cleanup)(void *),
                                                apr_pool_t *pool);
apr_status_t apr_pool_userdata_setn(
                                const void *data, const char *key,
                                apr_status_t (*cleanup)(void *),
                                apr_pool_t *pool);
apr_status_t apr_pool_userdata_get(void **data, const char *key,
                                                apr_pool_t *pool);
void apr_pool_cleanup_register(
                            apr_pool_t *p, const void *data,
                            apr_status_t (*plain_cleanup)(void *),
                            apr_status_t (*child_cleanup)(void *));
void apr_pool_pre_cleanup_register(
                            apr_pool_t *p, const void *data,
                            apr_status_t (*plain_cleanup)(void *));
void apr_pool_cleanup_kill(apr_pool_t *p, const void *data,
                                        apr_status_t (*cleanup)(void *));
void apr_pool_child_cleanup_set(
                        apr_pool_t *p, const void *data,
                        apr_status_t (*plain_cleanup)(void *),
                        apr_status_t (*child_cleanup)(void *));
apr_status_t apr_pool_cleanup_run(apr_pool_t *p, void *data,
                                               apr_status_t (*cleanup)(void *));
apr_status_t apr_pool_cleanup_null(void *data);
void apr_pool_cleanup_for_exec(void);
#define apr_pool_join(a,b) 
#define apr_pool_lock(pool,lock) 
void apr_allocator_owner_set(apr_allocator_t *allocator,
                                          apr_pool_t *pool);
apr_pool_t * apr_allocator_owner_get(apr_allocator_t *allocator);
void apr_allocator_max_free_set(apr_allocator_t *allocator,
                                             apr_size_t size);
#define APR_THREAD_MUTEX_H 
typedef struct apr_thread_mutex_t apr_thread_mutex_t;
#define APR_THREAD_MUTEX_DEFAULT 0x0
#define APR_THREAD_MUTEX_NESTED 0x1
#define APR_THREAD_MUTEX_UNNESTED 0x2
#define APR_THREAD_MUTEX_TIMED 0x4
#define APR_TIME_H 
                 extern const char apr_month_snames[12][4];
                 extern const char apr_day_snames[7][4];
typedef apr_int64_t apr_time_t;
#define APR_TIME_C(val) APR_INT64_C(val)
#define APR_TIME_T_FMT APR_INT64_T_FMT
typedef apr_int64_t apr_interval_time_t;
typedef apr_int32_t apr_short_interval_time_t;
#define APR_USEC_PER_SEC APR_TIME_C(1000000)
#define apr_time_sec(time) ((time) / APR_USEC_PER_SEC)
#define apr_time_usec(time) ((time) % APR_USEC_PER_SEC)
#define apr_time_msec(time) (((time) / 1000) % 1000)
#define apr_time_as_msec(time) ((time) / 1000)
#define apr_time_from_msec(msec) ((apr_time_t)(msec) * 1000)
#define apr_time_from_sec(sec) ((apr_time_t)(sec) * APR_USEC_PER_SEC)
#define apr_time_make(sec,usec) ((apr_time_t)(sec) * APR_USEC_PER_SEC + (apr_time_t)(usec))
apr_time_t apr_time_now(void);
typedef struct apr_time_exp_t apr_time_exp_t;
struct apr_time_exp_t {
    apr_int32_t tm_usec;
    apr_int32_t tm_sec;
    apr_int32_t tm_min;
    apr_int32_t tm_hour;
    apr_int32_t tm_mday;
    apr_int32_t tm_mon;
    apr_int32_t tm_year;
    apr_int32_t tm_wday;
    apr_int32_t tm_yday;
    apr_int32_t tm_isdst;
    apr_int32_t tm_gmtoff;
};
apr_status_t apr_time_ansi_put(apr_time_t *result,
                                                    time_t input);
apr_status_t apr_time_exp_tz(apr_time_exp_t *result,
                                          apr_time_t input,
                                          apr_int32_t offs);
apr_status_t apr_time_exp_gmt(apr_time_exp_t *result,
                                           apr_time_t input);
apr_status_t apr_time_exp_lt(apr_time_exp_t *result,
                                          apr_time_t input);
apr_status_t apr_time_exp_get(apr_time_t *result,
                                           apr_time_exp_t *input);
apr_status_t apr_time_exp_gmt_get(apr_time_t *result,
                                               apr_time_exp_t *input);
void apr_sleep(apr_interval_time_t t);
#define APR_RFC822_DATE_LEN (30)
apr_status_t apr_rfc822_date(char *date_str, apr_time_t t);
#define APR_CTIME_LEN (25)
apr_status_t apr_ctime(char *date_str, apr_time_t t);
apr_status_t apr_strftime(char *s, apr_size_t *retsize,
                                       apr_size_t max, const char *format,
                                       apr_time_exp_t *tm);
void apr_time_clock_hires(apr_pool_t *p);
apr_status_t apr_thread_mutex_create(apr_thread_mutex_t **mutex,
                                                  unsigned int flags,
                                                  apr_pool_t *pool);
apr_status_t apr_thread_mutex_lock(apr_thread_mutex_t *mutex);
apr_status_t apr_thread_mutex_trylock(apr_thread_mutex_t *mutex);
apr_status_t apr_thread_mutex_timedlock(apr_thread_mutex_t *mutex,
                                                 apr_interval_time_t timeout);
apr_status_t apr_thread_mutex_unlock(apr_thread_mutex_t *mutex);
apr_status_t apr_thread_mutex_destroy(apr_thread_mutex_t *mutex);
apr_pool_t * apr_thread_mutex_pool_get (const apr_thread_mutex_t *thethread_mutex);
void apr_allocator_mutex_set(apr_allocator_t *allocator,
                                          apr_thread_mutex_t *mutex);
apr_thread_mutex_t * apr_allocator_mutex_get(
                                          apr_allocator_t *allocator);
#define APR_ATOMIC_H 
apr_status_t apr_atomic_init(apr_pool_t *p);
apr_uint32_t apr_atomic_read32(volatile apr_uint32_t *mem);
void apr_atomic_set32(volatile apr_uint32_t *mem, apr_uint32_t val);
apr_uint32_t apr_atomic_add32(volatile apr_uint32_t *mem, apr_uint32_t val);
void apr_atomic_sub32(volatile apr_uint32_t *mem, apr_uint32_t val);
apr_uint32_t apr_atomic_inc32(volatile apr_uint32_t *mem);
int apr_atomic_dec32(volatile apr_uint32_t *mem);
apr_uint32_t apr_atomic_cas32(volatile apr_uint32_t *mem, apr_uint32_t with,
                              apr_uint32_t cmp);
apr_uint32_t apr_atomic_xchg32(volatile apr_uint32_t *mem, apr_uint32_t val);
apr_uint64_t apr_atomic_read64(volatile apr_uint64_t *mem);
void apr_atomic_set64(volatile apr_uint64_t *mem, apr_uint64_t val);
apr_uint64_t apr_atomic_add64(volatile apr_uint64_t *mem, apr_uint64_t val);
void apr_atomic_sub64(volatile apr_uint64_t *mem, apr_uint64_t val);
apr_uint64_t apr_atomic_inc64(volatile apr_uint64_t *mem);
int apr_atomic_dec64(volatile apr_uint64_t *mem);
apr_uint64_t apr_atomic_cas64(volatile apr_uint64_t *mem, apr_uint64_t with,
                              apr_uint64_t cmp);
apr_uint64_t apr_atomic_xchg64(volatile apr_uint64_t *mem, apr_uint64_t val);
void* apr_atomic_casptr(volatile void **mem, void *with, const void *cmp);
void* apr_atomic_xchgptr(volatile void **mem, void *with);
#define APR_CSTR_H 
#define APR_TABLES_H 
typedef struct apr_table_t apr_table_t;
typedef struct apr_array_header_t apr_array_header_t;
struct apr_array_header_t {
    apr_pool_t *pool;
    int elt_size;
    int nelts;
    int nalloc;
    char *elts;
};
typedef struct apr_table_entry_t apr_table_entry_t;
struct apr_table_entry_t {
    char *key;
    char *val;
    apr_uint32_t key_checksum;
};
const apr_array_header_t * apr_table_elts(const apr_table_t *t);
int apr_is_empty_table(const apr_table_t *t);
int apr_is_empty_array(const apr_array_header_t *a);
apr_array_header_t * apr_array_make(apr_pool_t *p,
                                                 int nelts, int elt_size);
void * apr_array_push(apr_array_header_t *arr);
#define APR_ARRAY_IDX(ary,i,type) (((type *)(ary)->elts)[i])
#define APR_ARRAY_PUSH(ary,type) (*((type *)apr_array_push(ary)))
void * apr_array_pop(apr_array_header_t *arr);
void apr_array_clear(apr_array_header_t *arr);
void apr_array_cat(apr_array_header_t *dst,
           const apr_array_header_t *src);
apr_array_header_t * apr_array_copy(apr_pool_t *p,
                                      const apr_array_header_t *arr);
apr_array_header_t * apr_array_copy_hdr(apr_pool_t *p,
                                      const apr_array_header_t *arr);
apr_array_header_t * apr_array_append(apr_pool_t *p,
                                      const apr_array_header_t *first,
                                      const apr_array_header_t *second);
char * apr_array_pstrcat(apr_pool_t *p,
          const apr_array_header_t *arr,
          const char sep);
apr_table_t * apr_table_make(apr_pool_t *p, int nelts);
apr_table_t * apr_table_copy(apr_pool_t *p,
                                          const apr_table_t *t);
apr_table_t * apr_table_clone(apr_pool_t *p,
                                           const apr_table_t *t);
void apr_table_clear(apr_table_t *t);
const char * apr_table_get(const apr_table_t *t, const char *key);
const char * apr_table_getm(apr_pool_t *p, const apr_table_t *t,
                                         const char *key);
void apr_table_set(apr_table_t *t, const char *key,
                                const char *val);
void apr_table_setn(apr_table_t *t, const char *key,
                                 const char *val);
void apr_table_unset(apr_table_t *t, const char *key);
void apr_table_merge(apr_table_t *t, const char *key,
                                  const char *val);
void apr_table_mergen(apr_table_t *t, const char *key,
                                   const char *val);
void apr_table_add(apr_table_t *t, const char *key,
                                const char *val);
void apr_table_addn(apr_table_t *t, const char *key,
                                 const char *val);
apr_table_t * apr_table_overlay(apr_pool_t *p,
                                             const apr_table_t *overlay,
                                             const apr_table_t *base);
typedef int (apr_table_do_callback_fn_t)(void *rec, const char *key,
                                                    const char *value);
int apr_table_do(apr_table_do_callback_fn_t *comp,
                                     void *rec, const apr_table_t *t, ...)
    __attribute__((sentinel))
    ;
int apr_table_vdo(apr_table_do_callback_fn_t *comp,
                               void *rec, const apr_table_t *t, va_list vp);
#define APR_OVERLAP_TABLES_SET (0)
#define APR_OVERLAP_TABLES_MERGE (1)
#define APR_OVERLAP_TABLES_ADD (2)
void apr_table_overlap(apr_table_t *a, const apr_table_t *b,
                                     unsigned flags);
void apr_table_compress(apr_table_t *t, unsigned flags);
apr_array_header_t * apr_cstr_split(const char *input,
                                                 const char *sep_chars,
                                                 int chop_whitespace,
                                                 apr_pool_t *pool);
void apr_cstr_split_append(apr_array_header_t *array,
                                        const char *input,
                                        const char *sep_chars,
                                        int chop_whitespace,
                                        apr_pool_t *pool);
int apr_cstr_match_glob_list(const char *str,
                                          const apr_array_header_t *list);
int apr_cstr_match_list(const char *str,
                                     const apr_array_header_t *list);
char * apr_cstr_tokenize(const char *sep, char **str);
int apr_cstr_count_newlines(const char *msg);
int apr_cstr_casecmp(const char *str1, const char *str2);
int apr_cstr_casecmpn(const char *str1,
                                   const char *str2,
                                   apr_size_t n);
apr_status_t apr_cstr_strtoi64(apr_int64_t *n, const char *str,
                                            apr_int64_t minval,
                                            apr_int64_t maxval,
                                            int base);
apr_status_t apr_cstr_atoi64(apr_int64_t *n, const char *str);
apr_status_t apr_cstr_atoi(int *n, const char *str);
apr_status_t apr_cstr_strtoui64(apr_uint64_t *n, const char *str,
                                             apr_uint64_t minval,
                                             apr_uint64_t maxval,
                                             int base);
apr_status_t apr_cstr_atoui64(apr_uint64_t *n, const char *str);
apr_status_t apr_cstr_atoui(unsigned int *n, const char *str);
const char * apr_cstr_skip_prefix(const char *str,
                                               const char *prefix);
#define APR_DSO_DOT_H 
typedef struct apr_dso_handle_t apr_dso_handle_t;
typedef void * apr_dso_handle_sym_t;
apr_status_t apr_dso_load(apr_dso_handle_t **res_handle,
                                       const char *path, apr_pool_t *ctx);
apr_status_t apr_dso_unload(apr_dso_handle_t *handle);
apr_status_t apr_dso_sym(apr_dso_handle_sym_t *ressym,
                                      apr_dso_handle_t *handle,
                                      const char *symname);
const char * apr_dso_error(apr_dso_handle_t *dso, char *buf, apr_size_t bufsize);
#define APR_ENCODE_H 
#define APR_ENCODE_STRING (-1)
#define APR_ENCODE_NONE 0
#define APR_ENCODE_RELAXED 1
#define APR_ENCODE_NOPADDING 2
#define APR_ENCODE_URL 4
#define APR_ENCODE_BASE64URL (APR_ENCODE_NOPADDING | APR_ENCODE_URL)
#define APR_ENCODE_BASE32HEX 8
#define APR_ENCODE_COLON 16
#define APR_ENCODE_LOWER 32
apr_status_t apr_encode_base64(char *dest, const char *src,
        apr_ssize_t slen, int flags, apr_size_t * len);
apr_status_t apr_encode_base64_binary(char *dest, const unsigned char *src,
        apr_ssize_t slen, int flags, apr_size_t * len);
const char *apr_pencode_base64(apr_pool_t * p, const char *src,
        apr_ssize_t slen, int flags, apr_size_t * len);
const char *apr_pencode_base64_binary(apr_pool_t * p, const unsigned char *src,
        apr_ssize_t slen, int flags, apr_size_t * len);
apr_status_t apr_decode_base64(char *dest, const char *src,
        apr_ssize_t slen, int flags, apr_size_t * len);
apr_status_t apr_decode_base64_binary(unsigned char *dest,
        const char *src, apr_ssize_t slen, int flags, apr_size_t * len);
const char *apr_pdecode_base64(apr_pool_t * p, const char *src,
        apr_ssize_t slen, int flags, apr_size_t * len);
const unsigned char *apr_pdecode_base64_binary(apr_pool_t * p,
        const char *src, apr_ssize_t slen, int flags, apr_size_t * len);
apr_status_t apr_encode_base32(char *dest, const char *src,
        apr_ssize_t slen, int flags, apr_size_t * len);
apr_status_t apr_encode_base32_binary(char *dest, const unsigned char *src,
        apr_ssize_t slen, int flags, apr_size_t * len);
const char *apr_pencode_base32(apr_pool_t * p, const char *src,
        apr_ssize_t slen, int flags, apr_size_t * len);
const char *apr_pencode_base32_binary(apr_pool_t * p, const unsigned char *src,
        apr_ssize_t slen, int flags, apr_size_t * len);
apr_status_t apr_decode_base32(char *dest, const char *src,
        apr_ssize_t slen, int flags, apr_size_t * len);
apr_status_t apr_decode_base32_binary(unsigned char *dest,
        const char *src, apr_ssize_t slen, int flags, apr_size_t * len);
const char *apr_pdecode_base32(apr_pool_t * p, const char *src,
        apr_ssize_t slen, int flags, apr_size_t * len);
const unsigned char *apr_pdecode_base32_binary(apr_pool_t * p,
        const char *src, apr_ssize_t slen, int flags, apr_size_t * len);
apr_status_t apr_encode_base16(char *dest, const char *src,
        apr_ssize_t slen, int flags, apr_size_t * len);
apr_status_t apr_encode_base16_binary(char *dest,
        const unsigned char *src, apr_ssize_t slen, int flags,
        apr_size_t * len);
const char *apr_pencode_base16(apr_pool_t * p, const char *src,
        apr_ssize_t slen, int flags, apr_size_t * len);
const char *apr_pencode_base16_binary(apr_pool_t * p,
        const unsigned char *src, apr_ssize_t slen,
        int flags, apr_size_t * len);
apr_status_t apr_decode_base16(char *dest, const char *src,
        apr_ssize_t slen, int flags, apr_size_t * len);
apr_status_t apr_decode_base16_binary(unsigned char *dest,
        const char *src, apr_ssize_t slen, int flags, apr_size_t * len);
const char *apr_pdecode_base16(apr_pool_t * p, const char *src,
        apr_ssize_t slen, int flags, apr_size_t * len);
const unsigned char *apr_pdecode_base16_binary(apr_pool_t * p,
        const char *src, apr_ssize_t slen, int flags, apr_size_t * len);
#define APR_ENV_H 
apr_status_t apr_env_get(char **value, const char *envvar,
                                      apr_pool_t *pool);
apr_status_t apr_env_set(const char *envvar, const char *value,
                                      apr_pool_t *pool);
apr_status_t apr_env_delete(const char *envvar, apr_pool_t *pool);
#define APR_ESCAPE_H 
#define APR_ESCAPE_STRING (-1)
#define APR_ESCAPE_LDAP_DN (0x01)
#define APR_ESCAPE_LDAP_FILTER (0x02)
#define APR_ESCAPE_LDAP_ALL (0x03)
apr_status_t apr_escape_shell(char *escaped, const char *str,
        apr_ssize_t slen, apr_size_t *len);
const char * apr_pescape_shell(apr_pool_t *p, const char *str);
apr_status_t apr_unescape_url(char *escaped, const char *url,
        apr_ssize_t slen, const char *forbid, const char *reserved, int plus,
        apr_size_t *len);
const char * apr_punescape_url(apr_pool_t *p, const char *url,
        const char *forbid, const char *reserved, int plus);
apr_status_t apr_escape_path_segment(char *escaped,
        const char *str, apr_ssize_t slen, apr_size_t *len);
const char * apr_pescape_path_segment(apr_pool_t *p,
        const char *str);
apr_status_t apr_escape_path(char *escaped, const char *path,
        apr_ssize_t slen, int partial, apr_size_t *len);
const char * apr_pescape_path(apr_pool_t *p, const char *str,
        int partial);
apr_status_t apr_escape_urlencoded(char *escaped, const char *str,
        apr_ssize_t slen, apr_size_t *len);
const char * apr_pescape_urlencoded(apr_pool_t *p,
        const char *str);
apr_status_t apr_escape_entity(char *escaped, const char *str,
        apr_ssize_t slen, int toasc, apr_size_t *len);
const char * apr_pescape_entity(apr_pool_t *p, const char *str,
        int toasc);
apr_status_t apr_unescape_entity(char *unescaped, const char *str,
        apr_ssize_t slen, apr_size_t *len);
const char * apr_punescape_entity(apr_pool_t *p, const char *str);
apr_status_t apr_escape_echo(char *escaped, const char *str,
        apr_ssize_t slen, int quote, apr_size_t *len);
const char * apr_pescape_echo(apr_pool_t *p, const char *str,
        int quote);
apr_status_t apr_escape_hex(char *dest, const void *src,
        apr_size_t srclen, int colon, apr_size_t *len);
const char * apr_pescape_hex(apr_pool_t *p, const void *src,
        apr_size_t slen, int colon);
apr_status_t apr_unescape_hex(void *dest, const char *str,
        apr_ssize_t slen, int colon, apr_size_t *len);
const void * apr_punescape_hex(apr_pool_t *p, const char *str,
        int colon, apr_size_t *len);
apr_status_t apr_escape_ldap(char *dest, const void *src,
        apr_ssize_t srclen, int flags, apr_size_t *len);
const char * apr_pescape_ldap(apr_pool_t *p, const void *src,
        apr_ssize_t slen, int flags);
#define APR_FILE_INFO_H 
#define APR_USER_H 
typedef uid_t apr_uid_t;
typedef gid_t apr_gid_t;
apr_status_t apr_uid_current(apr_uid_t *userid,
                                          apr_gid_t *groupid,
                                          apr_pool_t *p);
apr_status_t apr_uid_name_get(char **username, apr_uid_t userid,
                                           apr_pool_t *p);
apr_status_t apr_uid_get(apr_uid_t *userid, apr_gid_t *groupid,
                                      const char *username, apr_pool_t *p);
apr_status_t apr_uid_homepath_get(char **dirname,
                                               const char *username,
                                               apr_pool_t *p);
#define apr_uid_compare(left,right) (((left) == (right)) ? APR_SUCCESS : APR_EMISMATCH)
apr_status_t apr_gid_name_get(char **groupname,
                                             apr_gid_t groupid, apr_pool_t *p);
apr_status_t apr_gid_get(apr_gid_t *groupid,
                                      const char *groupname, apr_pool_t *p);
#define apr_gid_compare(left,right) (((left) == (right)) ? APR_SUCCESS : APR_EMISMATCH)
typedef enum {
    APR_NOFILE = 0,
    APR_REG,
    APR_DIR,
    APR_CHR,
    APR_BLK,
    APR_PIPE,
    APR_LNK,
    APR_SOCK,
    APR_UNKFILE = 127
} apr_filetype_e;
#define APR_FPROT_USETID 0x8000
#define APR_FPROT_UREAD 0x0400
#define APR_FPROT_UWRITE 0x0200
#define APR_FPROT_UEXECUTE 0x0100
#define APR_FPROT_GSETID 0x4000
#define APR_FPROT_GREAD 0x0040
#define APR_FPROT_GWRITE 0x0020
#define APR_FPROT_GEXECUTE 0x0010
#define APR_FPROT_WSTICKY 0x2000
#define APR_FPROT_WREAD 0x0004
#define APR_FPROT_WWRITE 0x0002
#define APR_FPROT_WEXECUTE 0x0001
#define APR_FPROT_OS_DEFAULT 0x0FFF
#define APR_FPROT_FILE_SOURCE_PERMS 0x1000
#define APR_USETID APR_FPROT_USETID
#define APR_UREAD APR_FPROT_UREAD
#define APR_UWRITE APR_FPROT_UWRITE
#define APR_UEXECUTE APR_FPROT_UEXECUTE
#define APR_GSETID APR_FPROT_GSETID
#define APR_GREAD APR_FPROT_GREAD
#define APR_GWRITE APR_FPROT_GWRITE
#define APR_GEXECUTE APR_FPROT_GEXECUTE
#define APR_WSTICKY APR_FPROT_WSTICKY
#define APR_WREAD APR_FPROT_WREAD
#define APR_WWRITE APR_FPROT_WWRITE
#define APR_WEXECUTE APR_FPROT_WEXECUTE
#define APR_OS_DEFAULT APR_FPROT_OS_DEFAULT
#define APR_FILE_SOURCE_PERMS APR_FPROT_FILE_SOURCE_PERMS
typedef struct apr_dir_t apr_dir_t;
typedef apr_int32_t apr_fileperms_t;
typedef dev_t apr_dev_t;
typedef struct apr_finfo_t apr_finfo_t;
#define APR_FINFO_LINK 0x00000001
#define APR_FINFO_MTIME 0x00000010
#define APR_FINFO_CTIME 0x00000020
#define APR_FINFO_ATIME 0x00000040
#define APR_FINFO_SIZE 0x00000100
#define APR_FINFO_CSIZE 0x00000200
#define APR_FINFO_DEV 0x00001000
#define APR_FINFO_INODE 0x00002000
#define APR_FINFO_NLINK 0x00004000
#define APR_FINFO_TYPE 0x00008000
#define APR_FINFO_USER 0x00010000
#define APR_FINFO_GROUP 0x00020000
#define APR_FINFO_UPROT 0x00100000
#define APR_FINFO_GPROT 0x00200000
#define APR_FINFO_WPROT 0x00400000
#define APR_FINFO_ICASE 0x01000000
#define APR_FINFO_NAME 0x02000000
#define APR_FINFO_MIN 0x00008170
#define APR_FINFO_IDENT 0x00003000
#define APR_FINFO_OWNER 0x00030000
#define APR_FINFO_PROT 0x00700000
#define APR_FINFO_NORM 0x0073b170
#define APR_FINFO_DIRENT 0x02000000
struct apr_finfo_t {
    apr_pool_t *pool;
    apr_int32_t valid;
    apr_fileperms_t protection;
    apr_filetype_e filetype;
    apr_uid_t user;
    apr_gid_t group;
    apr_ino_t inode;
    apr_dev_t device;
    apr_int32_t nlink;
    apr_off_t size;
    apr_off_t csize;
    apr_time_t atime;
    apr_time_t mtime;
    apr_time_t ctime;
    const char *fname;
    const char *name;
    struct apr_file_t *filehand;
};
apr_status_t apr_stat(apr_finfo_t *finfo, const char *fname,
                                   apr_int32_t wanted, apr_pool_t *pool);
apr_status_t apr_dir_open(apr_dir_t **new_dir,
                                       const char *dirname,
                                       apr_pool_t *pool);
apr_status_t apr_dir_close(apr_dir_t *thedir);
apr_status_t apr_dir_read(apr_finfo_t *finfo, apr_int32_t wanted,
                                       apr_dir_t *thedir);
apr_status_t apr_dir_rewind(apr_dir_t *thedir);
#define APR_FILEPATH_NOTABOVEROOT 0x01
#define APR_FILEPATH_SECUREROOTTEST 0x02
#define APR_FILEPATH_SECUREROOT 0x03
#define APR_FILEPATH_NOTRELATIVE 0x04
#define APR_FILEPATH_NOTABSOLUTE 0x08
#define APR_FILEPATH_NATIVE 0x10
#define APR_FILEPATH_TRUENAME 0x20
apr_status_t apr_filepath_root(const char **rootpath,
                                            const char **filepath,
                                            apr_int32_t flags,
                                            apr_pool_t *p);
apr_status_t apr_filepath_merge(char **newpath,
                                             const char *rootpath,
                                             const char *addpath,
                                             apr_int32_t flags,
                                             apr_pool_t *p);
apr_status_t apr_filepath_list_split(apr_array_header_t **pathelts,
                                                  const char *liststr,
                                                  apr_pool_t *p);
apr_status_t apr_filepath_list_merge(char **liststr,
                                                  apr_array_header_t *pathelts,
                                                  apr_pool_t *p);
apr_status_t apr_filepath_get(char **path, apr_int32_t flags,
                                           apr_pool_t *p);
apr_status_t apr_filepath_set(const char *path, apr_pool_t *p);
#define APR_FILEPATH_ENCODING_UNKNOWN 0
#define APR_FILEPATH_ENCODING_LOCALE 1
#define APR_FILEPATH_ENCODING_UTF8 2
apr_status_t apr_filepath_encoding(int *style, apr_pool_t *p);
#define APR_FILE_IO_H 
#define APR_INHERIT_H 
#define APR_DECLARE_INHERIT_SET(type) APR_DECLARE(apr_status_t) apr_##type##_inherit_set( apr_##type##_t *the##type)
#define APR_DECLARE_INHERIT_UNSET(type) APR_DECLARE(apr_status_t) apr_##type##_inherit_unset( apr_##type##_t *the##type)
#define APR_WANT_STDIO 
#define APR_WANT_IOVEC 
#undef APR_WANT_STDIO
#undef APR_WANT_IOVEC
#define APR_FOPEN_READ 0x00001
#define APR_FOPEN_WRITE 0x00002
#define APR_FOPEN_CREATE 0x00004
#define APR_FOPEN_APPEND 0x00008
#define APR_FOPEN_TRUNCATE 0x00010
#define APR_FOPEN_BINARY 0x00020
#define APR_FOPEN_EXCL 0x00040
#define APR_FOPEN_BUFFERED 0x00080
#define APR_FOPEN_DELONCLOSE 0x00100
#define APR_FOPEN_XTHREAD 0x00200
#define APR_FOPEN_SHARELOCK 0x00400
#define APR_FOPEN_NOCLEANUP 0x00800
#define APR_FOPEN_SENDFILE_ENABLED 0x01000
#define APR_FOPEN_LARGEFILE 0x04000
#define APR_FOPEN_SPARSE 0x08000
#define APR_FOPEN_NONBLOCK 0x40000
#define APR_READ APR_FOPEN_READ
#define APR_WRITE APR_FOPEN_WRITE
#define APR_CREATE APR_FOPEN_CREATE
#define APR_APPEND APR_FOPEN_APPEND
#define APR_TRUNCATE APR_FOPEN_TRUNCATE
#define APR_BINARY APR_FOPEN_BINARY
#define APR_EXCL APR_FOPEN_EXCL
#define APR_BUFFERED APR_FOPEN_BUFFERED
#define APR_DELONCLOSE APR_FOPEN_DELONCLOSE
#define APR_XTHREAD APR_FOPEN_XTHREAD
#define APR_SHARELOCK APR_FOPEN_SHARELOCK
#define APR_FILE_NOCLEANUP APR_FOPEN_NOCLEANUP
#define APR_SENDFILE_ENABLED APR_FOPEN_SENDFILE_ENABLED
#define APR_LARGEFILE APR_FOPEN_LARGEFILE
#define APR_SET SEEK_SET
#define APR_CUR SEEK_CUR
#define APR_END SEEK_END
#define APR_FILE_ATTR_READONLY 0x01
#define APR_FILE_ATTR_EXECUTABLE 0x02
#define APR_FILE_ATTR_HIDDEN 0x04
#define APR_MAX_IOVEC_SIZE IOV_MAX
typedef apr_uint32_t apr_fileattrs_t;
typedef int apr_seek_where_t;
typedef struct apr_file_t apr_file_t;
#define APR_FLOCK_SHARED 1
#define APR_FLOCK_EXCLUSIVE 2
#define APR_FLOCK_TYPEMASK 0x000F
#define APR_FLOCK_NONBLOCK 0x0010
apr_status_t apr_file_open(apr_file_t **newf, const char *fname,
                                        apr_int32_t flag, apr_fileperms_t perm,
                                        apr_pool_t *pool);
apr_status_t apr_file_close(apr_file_t *file);
apr_status_t apr_file_remove(const char *path, apr_pool_t *pool);
apr_status_t apr_file_rename(const char *from_path,
                                          const char *to_path,
                                          apr_pool_t *pool);
apr_status_t apr_file_link(const char *from_path,
                                          const char *to_path);
apr_status_t apr_file_copy(const char *from_path,
                                        const char *to_path,
                                        apr_fileperms_t perms,
                                        apr_pool_t *pool);
apr_status_t apr_file_append(const char *from_path,
                                          const char *to_path,
                                          apr_fileperms_t perms,
                                          apr_pool_t *pool);
apr_status_t apr_file_eof(apr_file_t *fptr);
apr_status_t apr_file_open_stderr(apr_file_t **thefile,
                                               apr_pool_t *pool);
apr_status_t apr_file_open_stdout(apr_file_t **thefile,
                                               apr_pool_t *pool);
apr_status_t apr_file_open_stdin(apr_file_t **thefile,
                                              apr_pool_t *pool);
apr_status_t apr_file_open_flags_stderr(apr_file_t **thefile,
                                                     apr_int32_t flags,
                                                     apr_pool_t *pool);
apr_status_t apr_file_open_flags_stdout(apr_file_t **thefile,
                                                     apr_int32_t flags,
                                                     apr_pool_t *pool);
apr_status_t apr_file_open_flags_stdin(apr_file_t **thefile,
                                                     apr_int32_t flags,
                                                     apr_pool_t *pool);
apr_status_t apr_file_read(apr_file_t *thefile, void *buf,
                                        apr_size_t *nbytes);
apr_status_t apr_file_write(apr_file_t *thefile, const void *buf,
                                         apr_size_t *nbytes);
apr_status_t apr_file_writev(apr_file_t *thefile,
                                          const struct iovec *vec,
                                          apr_size_t nvec, apr_size_t *nbytes);
apr_status_t apr_file_read_full(apr_file_t *thefile, void *buf,
                                             apr_size_t nbytes,
                                             apr_size_t *bytes_read);
apr_status_t apr_file_write_full(apr_file_t *thefile,
                                              const void *buf,
                                              apr_size_t nbytes,
                                              apr_size_t *bytes_written);
apr_status_t apr_file_writev_full(apr_file_t *thefile,
                                               const struct iovec *vec,
                                               apr_size_t nvec,
                                               apr_size_t *nbytes);
apr_status_t apr_file_putc(char ch, apr_file_t *thefile);
apr_status_t apr_file_getc(char *ch, apr_file_t *thefile);
apr_status_t apr_file_ungetc(char ch, apr_file_t *thefile);
apr_status_t apr_file_gets(char *str, int len,
                                        apr_file_t *thefile);
apr_status_t apr_file_puts(const char *str, apr_file_t *thefile);
apr_status_t apr_file_flush(apr_file_t *thefile);
apr_status_t apr_file_sync(apr_file_t *thefile);
apr_status_t apr_file_datasync(apr_file_t *thefile);
apr_status_t apr_file_dup(apr_file_t **new_file,
                                       apr_file_t *old_file,
                                       apr_pool_t *p);
apr_status_t apr_file_dup2(apr_file_t *new_file,
                                        apr_file_t *old_file,
                                        apr_pool_t *p);
apr_status_t apr_file_setaside(apr_file_t **new_file,
                                            apr_file_t *old_file,
                                            apr_pool_t *p);
apr_status_t apr_file_buffer_set(apr_file_t *thefile,
                                              char * buffer,
                                              apr_size_t bufsize);
apr_size_t apr_file_buffer_size_get(apr_file_t *thefile);
apr_status_t apr_file_seek(apr_file_t *thefile,
                                   apr_seek_where_t where,
                                   apr_off_t *offset);
apr_status_t apr_file_pipe_create(apr_file_t **in,
                                               apr_file_t **out,
                                               apr_pool_t *pool);
apr_status_t apr_file_pipe_create_ex(apr_file_t **in,
                                                  apr_file_t **out,
                                                  apr_int32_t blocking,
                                                  apr_pool_t *pool);
apr_status_t apr_file_pipe_create_pools(apr_file_t **in,
                                                     apr_file_t **out,
                                                     apr_int32_t blocking,
                                                     apr_pool_t *pool_in,
                                                     apr_pool_t *pool_out);
apr_status_t apr_file_namedpipe_create(const char *filename,
                                                    apr_fileperms_t perm,
                                                    apr_pool_t *pool);
apr_status_t apr_file_pipe_timeout_get(apr_file_t *thepipe,
                                               apr_interval_time_t *timeout);
apr_status_t apr_file_pipe_timeout_set(apr_file_t *thepipe,
                                                  apr_interval_time_t timeout);
apr_status_t apr_file_lock(apr_file_t *thefile, int type);
apr_status_t apr_file_unlock(apr_file_t *thefile);
apr_status_t apr_file_name_get(const char **new_path,
                                            apr_file_t *thefile);
apr_status_t apr_file_data_get(void **data, const char *key,
                                            apr_file_t *file);
apr_status_t apr_file_data_set(apr_file_t *file, void *data,
                                            const char *key,
                                            apr_status_t (*cleanup)(void *));
int apr_file_printf(apr_file_t *fptr,
                                        const char *format, ...)
        __attribute__((format(printf,2,3)));
apr_status_t apr_file_perms_set(const char *fname,
                                             apr_fileperms_t perms);
apr_status_t apr_file_attrs_set(const char *fname,
                                             apr_fileattrs_t attributes,
                                             apr_fileattrs_t attr_mask,
                                             apr_pool_t *pool);
apr_status_t apr_file_mtime_set(const char *fname,
                                             apr_time_t mtime,
                                             apr_pool_t *pool);
apr_status_t apr_dir_make(const char *path, apr_fileperms_t perm,
                                       apr_pool_t *pool);
apr_status_t apr_dir_make_recursive(const char *path,
                                                 apr_fileperms_t perm,
                                                 apr_pool_t *pool);
apr_status_t apr_dir_remove(const char *path, apr_pool_t *pool);
apr_status_t apr_file_info_get(apr_finfo_t *finfo,
                                            apr_int32_t wanted,
                                            apr_file_t *thefile);
apr_status_t apr_file_trunc(apr_file_t *fp, apr_off_t offset);
apr_int32_t apr_file_flags_get(apr_file_t *f);
apr_pool_t * apr_file_pool_get (const apr_file_t *thefile);
apr_status_t apr_file_inherit_set( apr_file_t *thefile);
apr_status_t apr_file_inherit_unset( apr_file_t *thefile);
apr_status_t apr_file_mktemp(apr_file_t **fp, char *templ,
                                          apr_int32_t flags, apr_pool_t *p);
apr_status_t apr_temp_dir_get(const char **temp_dir,
                                           apr_pool_t *p);
#define _APR_FNMATCH_H_ 
#define APR_FNM_NOMATCH 1
#define APR_FNM_NOESCAPE 0x01
#define APR_FNM_PATHNAME 0x02
#define APR_FNM_PERIOD 0x04
#define APR_FNM_CASE_BLIND 0x08
apr_status_t apr_fnmatch(const char *pattern,
                                      const char *strings, int flags);
int apr_fnmatch_test(const char *pattern);
apr_status_t apr_match_glob(const char *dir_pattern,
                                         apr_array_header_t **result,
                                         apr_pool_t *p);
#define APR_GETOPT_H 
typedef void (apr_getopt_err_fn_t)(void *arg, const char *err, ...);
typedef struct apr_getopt_t apr_getopt_t;
struct apr_getopt_t {
    apr_pool_t *cont;
    apr_getopt_err_fn_t *errfn;
    void *errarg;
    int ind;
    int opt;
    int reset;
    int argc;
    const char **argv;
    char const* place;
    int interleave;
    int skip_start;
    int skip_end;
};
typedef struct apr_getopt_option_t apr_getopt_option_t;
struct apr_getopt_option_t {
    const char *name;
    int optch;
    int has_arg;
    const char *description;
};
apr_status_t apr_getopt_init(apr_getopt_t **os, apr_pool_t *cont,
                                      int argc, const char * const *argv);
apr_status_t apr_getopt(apr_getopt_t *os, const char *opts,
                                     char *option_ch, const char **option_arg);
apr_status_t apr_getopt_long(apr_getopt_t *os,
       const apr_getopt_option_t *opts,
       int *option_ch,
                                          const char **option_arg);
#define APR_GLOBAL_MUTEX_H 
#define APR_PROC_MUTEX_H 
#define APR_PERMS_SET_H 
typedef apr_status_t (apr_perms_setfn_t)(void *object, apr_fileperms_t perms,
                                         apr_uid_t uid, apr_gid_t gid);
#define APR_PERMS_SET_IMPLEMENT(type) APR_DECLARE(apr_status_t) apr_##type##_perms_set (void *the##type, apr_fileperms_t perms, apr_uid_t uid, apr_gid_t gid)
#define APR_PERMS_SET_ENOTIMPL(type) APR_DECLARE(apr_status_t) apr_##type##_perms_set (void *the##type, apr_fileperms_t perms, apr_uid_t uid, apr_gid_t gid) { return APR_ENOTIMPL ; }
#define APR_PERMS_SET_FN(type) apr_##type##_perms_set
typedef enum {
    APR_LOCK_FCNTL,
    APR_LOCK_FLOCK,
    APR_LOCK_SYSVSEM,
    APR_LOCK_PROC_PTHREAD,
    APR_LOCK_POSIXSEM,
    APR_LOCK_DEFAULT,
    APR_LOCK_DEFAULT_TIMED
} apr_lockmech_e;
typedef struct apr_proc_mutex_t apr_proc_mutex_t;
apr_status_t apr_proc_mutex_create(apr_proc_mutex_t **mutex,
                                                const char *fname,
                                                apr_lockmech_e mech,
                                                apr_pool_t *pool);
apr_status_t apr_proc_mutex_child_init(apr_proc_mutex_t **mutex,
                                                    const char *fname,
                                                    apr_pool_t *pool);
apr_status_t apr_proc_mutex_lock(apr_proc_mutex_t *mutex);
apr_status_t apr_proc_mutex_trylock(apr_proc_mutex_t *mutex);
apr_status_t apr_proc_mutex_timedlock(apr_proc_mutex_t *mutex,
                                               apr_interval_time_t timeout);
apr_status_t apr_proc_mutex_unlock(apr_proc_mutex_t *mutex);
apr_status_t apr_proc_mutex_destroy(apr_proc_mutex_t *mutex);
apr_status_t apr_proc_mutex_cleanup(void *mutex);
const char * apr_proc_mutex_lockfile(apr_proc_mutex_t *mutex);
apr_lockmech_e apr_proc_mutex_mech(apr_proc_mutex_t *mutex);
const char * apr_proc_mutex_name(apr_proc_mutex_t *mutex);
const char * apr_proc_mutex_defname(void);
apr_status_t apr_proc_mutex_perms_set (void *theproc_mutex, apr_fileperms_t perms, apr_uid_t uid, apr_gid_t gid);
apr_pool_t * apr_proc_mutex_pool_get (const apr_proc_mutex_t *theproc_mutex);
typedef struct apr_global_mutex_t apr_global_mutex_t;
apr_status_t apr_global_mutex_create(apr_global_mutex_t **mutex,
                                                  const char *fname,
                                                  apr_lockmech_e mech,
                                                  apr_pool_t *pool);
apr_status_t apr_global_mutex_child_init(
                              apr_global_mutex_t **mutex,
                              const char *fname,
                              apr_pool_t *pool);
apr_status_t apr_global_mutex_lock(apr_global_mutex_t *mutex);
apr_status_t apr_global_mutex_trylock(apr_global_mutex_t *mutex);
apr_status_t apr_global_mutex_timedlock(apr_global_mutex_t *mutex,
                                                 apr_interval_time_t timeout);
apr_status_t apr_global_mutex_unlock(apr_global_mutex_t *mutex);
apr_status_t apr_global_mutex_destroy(apr_global_mutex_t *mutex);
const char * apr_global_mutex_lockfile(apr_global_mutex_t *mutex);
apr_lockmech_e apr_global_mutex_mech(apr_global_mutex_t *mutex);
const char * apr_global_mutex_name(apr_global_mutex_t *mutex);
apr_status_t apr_global_mutex_perms_set (void *theglobal_mutex, apr_fileperms_t perms, apr_uid_t uid, apr_gid_t gid);
apr_pool_t * apr_global_mutex_pool_get (const apr_global_mutex_t *theglobal_mutex);
#define APR_HASH_H 
#define APR_HASH_KEY_STRING (-1)
typedef struct apr_hash_t apr_hash_t;
typedef struct apr_hash_index_t apr_hash_index_t;
typedef unsigned int (*apr_hashfunc_t)(const char *key, apr_ssize_t *klen);
unsigned int apr_hashfunc_default(const char *key,
                                                      apr_ssize_t *klen);
apr_hash_t * apr_hash_make(apr_pool_t *pool);
apr_hash_t * apr_hash_make_custom(apr_pool_t *pool,
                                               apr_hashfunc_t hash_func);
apr_hash_t * apr_hash_copy(apr_pool_t *pool,
                                        const apr_hash_t *h);
void apr_hash_set(apr_hash_t *ht, const void *key,
                               apr_ssize_t klen, const void *val);
void * apr_hash_get(apr_hash_t *ht, const void *key,
                                 apr_ssize_t klen);
apr_hash_index_t * apr_hash_first(apr_pool_t *p, apr_hash_t *ht);
apr_hash_index_t * apr_hash_next(apr_hash_index_t *hi);
void apr_hash_this(apr_hash_index_t *hi, const void **key,
                                apr_ssize_t *klen, void **val);
const void* apr_hash_this_key(apr_hash_index_t *hi);
apr_ssize_t apr_hash_this_key_len(apr_hash_index_t *hi);
void* apr_hash_this_val(apr_hash_index_t *hi);
unsigned int apr_hash_count(apr_hash_t *ht);
void apr_hash_clear(apr_hash_t *ht);
apr_hash_t * apr_hash_overlay(apr_pool_t *p,
                                           const apr_hash_t *overlay,
                                           const apr_hash_t *base);
apr_hash_t * apr_hash_merge(apr_pool_t *p,
                                         const apr_hash_t *h1,
                                         const apr_hash_t *h2,
                                         void * (*merger)(apr_pool_t *p,
                                                     const void *key,
                                                     apr_ssize_t klen,
                                                     const void *h1_val,
                                                     const void *h2_val,
                                                     const void *data),
                                         const void *data);
typedef int (apr_hash_do_callback_fn_t)(void *rec, const void *key,
                                                   apr_ssize_t klen,
                                                   const void *value);
int apr_hash_do(apr_hash_do_callback_fn_t *comp,
                             void *rec, const apr_hash_t *ht);
apr_pool_t * apr_hash_pool_get (const apr_hash_t *thehash);
#define APR_LIB_H 
#define HUGE_STRING_LEN 8192
typedef struct apr_vformatter_buff_t apr_vformatter_buff_t;
struct apr_vformatter_buff_t {
    char *curpos;
    char *endpos;
};
const char * apr_filepath_name_get(const char *pathname);
#define apr_killpg(x,y) (killpg ((x), (y)))
int apr_vformatter(int (*flush_func)(apr_vformatter_buff_t *b),
           apr_vformatter_buff_t *c, const char *fmt,
           va_list ap);
apr_status_t apr_password_get(const char *prompt, char *pwbuf,
                                           apr_size_t *bufsize);
#define apr_isalnum(c) (isalnum(((unsigned char)(c))))
#define apr_isalpha(c) (isalpha(((unsigned char)(c))))
#define apr_iscntrl(c) (iscntrl(((unsigned char)(c))))
#define apr_isdigit(c) (isdigit(((unsigned char)(c))))
#define apr_isgraph(c) (isgraph(((unsigned char)(c))))
#define apr_islower(c) (islower(((unsigned char)(c))))
#define apr_isascii(c) (((c) & ~0x7f)==0)
#define apr_isprint(c) (isprint(((unsigned char)(c))))
#define apr_ispunct(c) (ispunct(((unsigned char)(c))))
#define apr_isspace(c) (isspace(((unsigned char)(c))))
#define apr_isupper(c) (isupper(((unsigned char)(c))))
#define apr_isxdigit(c) (isxdigit(((unsigned char)(c))))
#define apr_tolower(c) (tolower(((unsigned char)(c))))
#define apr_toupper(c) (toupper(((unsigned char)(c))))
#define APR_MMAP_H 
#define APR_RING_H 
#define APR_RING_ENTRY(elem) struct { struct elem * volatile next; struct elem * volatile prev; }
#define APR_RING_HEAD(head,elem) struct head { struct elem * volatile next; struct elem * volatile prev; }
#define APR_RING_SENTINEL(hp,elem,link) (struct elem *)((char *)(&(hp)->next) - APR_OFFSETOF(struct elem, link))
#define APR_RING_FIRST(hp) (hp)->next
#define APR_RING_LAST(hp) (hp)->prev
#define APR_RING_NEXT(ep,link) (ep)->link.next
#define APR_RING_PREV(ep,link) (ep)->link.prev
#define APR_RING_INIT(hp,elem,link) do { APR_RING_FIRST((hp)) = APR_RING_SENTINEL((hp), elem, link); APR_RING_LAST((hp)) = APR_RING_SENTINEL((hp), elem, link); } while (0)
#define APR_RING_EMPTY(hp,elem,link) (APR_RING_FIRST((hp)) == APR_RING_SENTINEL((hp), elem, link))
#define APR_RING_ELEM_INIT(ep,link) do { APR_RING_NEXT((ep), link) = (ep); APR_RING_PREV((ep), link) = (ep); } while (0)
#define APR_RING_SPLICE_BEFORE(lep,ep1,epN,link) do { APR_RING_NEXT((epN), link) = (lep); APR_RING_PREV((ep1), link) = APR_RING_PREV((lep), link); APR_RING_NEXT(APR_RING_PREV((lep), link), link) = (ep1); APR_RING_PREV((lep), link) = (epN); } while (0)
#define APR_RING_SPLICE_AFTER(lep,ep1,epN,link) do { APR_RING_PREV((ep1), link) = (lep); APR_RING_NEXT((epN), link) = APR_RING_NEXT((lep), link); APR_RING_PREV(APR_RING_NEXT((lep), link), link) = (epN); APR_RING_NEXT((lep), link) = (ep1); } while (0)
#define APR_RING_INSERT_BEFORE(lep,nep,link) APR_RING_SPLICE_BEFORE((lep), (nep), (nep), link)
#define APR_RING_INSERT_AFTER(lep,nep,link) APR_RING_SPLICE_AFTER((lep), (nep), (nep), link)
#define APR_RING_SPLICE_HEAD(hp,ep1,epN,elem,link) do { APR_RING_PREV((ep1), link) = APR_RING_SENTINEL((hp), elem, link); APR_RING_NEXT((epN), link) = APR_RING_FIRST((hp)); APR_RING_PREV(APR_RING_FIRST((hp)), link) = (epN); APR_RING_FIRST((hp)) = (ep1); } while (0)
#define APR_RING_SPLICE_TAIL(hp,ep1,epN,elem,link) do { APR_RING_NEXT((epN), link) = APR_RING_SENTINEL((hp), elem, link); APR_RING_PREV((ep1), link) = APR_RING_LAST((hp)); APR_RING_NEXT(APR_RING_LAST((hp)), link) = (ep1); APR_RING_LAST((hp)) = (epN); } while (0)
#define APR_RING_INSERT_HEAD(hp,nep,elem,link) APR_RING_SPLICE_HEAD((hp), (nep), (nep), elem, link)
#define APR_RING_INSERT_TAIL(hp,nep,elem,link) APR_RING_SPLICE_TAIL((hp), (nep), (nep), elem, link)
#define APR_RING_CONCAT(h1,h2,elem,link) do { if (!APR_RING_EMPTY((h2), elem, link)) { APR_RING_SPLICE_TAIL((h1), APR_RING_FIRST((h2)), APR_RING_LAST((h2)), elem, link); APR_RING_INIT((h2), elem, link); } } while (0)
#define APR_RING_PREPEND(h1,h2,elem,link) do { if (!APR_RING_EMPTY((h2), elem, link)) { APR_RING_SPLICE_HEAD((h1), APR_RING_FIRST((h2)), APR_RING_LAST((h2)), elem, link); APR_RING_INIT((h2), elem, link); } } while (0)
#define APR_RING_UNSPLICE(ep1,epN,link) do { APR_RING_NEXT(APR_RING_PREV((ep1), link), link) = APR_RING_NEXT((epN), link); APR_RING_PREV(APR_RING_NEXT((epN), link), link) = APR_RING_PREV((ep1), link); } while (0)
#define APR_RING_REMOVE(ep,link) APR_RING_UNSPLICE((ep), (ep), link)
#define APR_RING_FOREACH(ep,head,elem,link) for (ep = APR_RING_FIRST(head); ep != APR_RING_SENTINEL(head, elem, link); ep = APR_RING_NEXT(ep, link))
#define APR_RING_FOREACH_SAFE(ep1,ep2,head,elem,link) for (ep1 = APR_RING_FIRST(head), ep2 = APR_RING_NEXT(ep1, link); ep1 != APR_RING_SENTINEL(head, elem, link); ep1 = ep2, ep2 = APR_RING_NEXT(ep1, link))
#define APR_RING_CHECK_ONE(msg,ptr) 
#define APR_RING_CHECK(hp,elem,link,msg) 
#define APR_RING_CHECK_CONSISTENCY(hp,elem,link) 
#define APR_RING_CHECK_ELEM(ep,elem,link,msg) 
#define APR_RING_CHECK_ELEM_CONSISTENCY(ep,elem,link) 
#define APR_MMAP_READ 1
#define APR_MMAP_WRITE 2
typedef struct apr_mmap_t apr_mmap_t;
struct apr_mmap_t {
    apr_pool_t *cntxt;
    void *mm;
    apr_size_t size;
    struct { struct apr_mmap_t * volatile next; struct apr_mmap_t * volatile prev; } link;
};
#define APR_MMAP_THRESHOLD 1
#define APR_MMAP_LIMIT (4*1024*1024)
#define APR_MMAP_CANDIDATE(filelength) ((filelength >= APR_MMAP_THRESHOLD) && (filelength < APR_MMAP_LIMIT))
apr_status_t apr_mmap_create(apr_mmap_t **newmmap,
                                          apr_file_t *file, apr_off_t offset,
                                          apr_size_t size, apr_int32_t flag,
                                          apr_pool_t *cntxt);
apr_status_t apr_mmap_dup(apr_mmap_t **new_mmap,
                                       apr_mmap_t *old_mmap,
                                       apr_pool_t *p);
apr_status_t apr_mmap_delete(apr_mmap_t *mm);
apr_status_t apr_mmap_offset(void **addr, apr_mmap_t *mm,
                                          apr_off_t offset);
#define APR_NETWORK_IO_H 
#define APR_MAX_SECS_TO_LINGER 30
#define APRMAXHOSTLEN 256
#define APR_ANYADDR "0.0.0.0"
#define APR_SO_LINGER 1
#define APR_SO_KEEPALIVE 2
#define APR_SO_DEBUG 4
#define APR_SO_NONBLOCK 8
#define APR_SO_REUSEADDR 16
#define APR_SO_SNDBUF 64
#define APR_SO_RCVBUF 128
#define APR_SO_DISCONNECTED 256
#define APR_TCP_NODELAY 512
#define APR_TCP_NOPUSH 1024
#define APR_RESET_NODELAY 2048
#define APR_INCOMPLETE_READ 4096
#define APR_INCOMPLETE_WRITE 8192
#define APR_IPV6_V6ONLY 16384
#define APR_TCP_DEFER_ACCEPT 32768
#define APR_SO_BROADCAST 65536
#define APR_SO_FREEBIND 131072
typedef enum {
    APR_SHUTDOWN_READ,
    APR_SHUTDOWN_WRITE,
    APR_SHUTDOWN_READWRITE
} apr_shutdown_how_e;
#define APR_IPV4_ADDR_OK 0x01
#define APR_IPV6_ADDR_OK 0x02
#define APR_INADDR_NONE INADDR_NONE
#define APR_INET AF_INET
#define APR_UNSPEC AF_UNSPEC
#define APR_INET6 AF_INET6
#define APR_UNIX AF_UNIX
#define APR_PROTO_TCP 6
#define APR_PROTO_UDP 17
#define APR_PROTO_SCTP 132
typedef enum {
    APR_LOCAL,
    APR_REMOTE
} apr_interface_e;
#define apr_inet_addr inet_addr
typedef struct apr_socket_t apr_socket_t;
typedef struct apr_hdtr_t apr_hdtr_t;
typedef struct in_addr apr_in_addr_t;
typedef struct apr_ipsubnet_t apr_ipsubnet_t;
typedef apr_uint16_t apr_port_t;
typedef struct apr_sockaddr_t apr_sockaddr_t;
struct apr_sockaddr_t {
    apr_pool_t *pool;
    char *hostname;
    char *servname;
    apr_port_t port;
    apr_int32_t family;
    apr_socklen_t salen;
    int ipaddr_len;
    int addr_str_len;
    void *ipaddr_ptr;
    apr_sockaddr_t *next;
    union {
        struct sockaddr_in sin;
        struct sockaddr_in6 sin6;
        struct sockaddr_storage sas;
        struct sockaddr_un unx;
    } sa;
};
#define APR_SENDFILE_DISCONNECT_SOCKET 1
struct apr_hdtr_t {
    struct iovec* headers;
    int numheaders;
    struct iovec* trailers;
    int numtrailers;
};
apr_status_t apr_socket_create(apr_socket_t **new_sock,
                                            int family, int type,
                                            int protocol,
                                            apr_pool_t *cont);
apr_status_t apr_socket_shutdown(apr_socket_t *thesocket,
                                              apr_shutdown_how_e how);
apr_status_t apr_socket_close(apr_socket_t *thesocket);
apr_status_t apr_socket_bind(apr_socket_t *sock,
                                          apr_sockaddr_t *sa);
apr_status_t apr_socket_listen(apr_socket_t *sock,
                                            apr_int32_t backlog);
apr_status_t apr_socket_accept(apr_socket_t **new_sock,
                                            apr_socket_t *sock,
                                            apr_pool_t *connection_pool);
apr_status_t apr_socket_connect(apr_socket_t *sock,
                                             apr_sockaddr_t *sa);
apr_status_t apr_socket_atreadeof(apr_socket_t *sock,
                                               int *atreadeof);
apr_status_t apr_sockaddr_info_get(apr_sockaddr_t **sa,
                                          const char *hostname,
                                          apr_int32_t family,
                                          apr_port_t port,
                                          apr_int32_t flags,
                                          apr_pool_t *p);
apr_status_t apr_sockaddr_info_copy(apr_sockaddr_t **dst,
                                                 const apr_sockaddr_t *src,
                                                 apr_pool_t *p);
apr_status_t apr_sockaddr_zone_set(apr_sockaddr_t *sa,
                                                const char *zone_id);
apr_status_t apr_sockaddr_zone_get(const apr_sockaddr_t *sa,
                                                const char **name,
                                                apr_uint32_t *id,
                                                apr_pool_t *p);
apr_status_t apr_getnameinfo(char **hostname,
                                          apr_sockaddr_t *sa,
                                          apr_int32_t flags);
apr_status_t apr_parse_addr_port(char **addr,
                                              char **scope_id,
                                              apr_port_t *port,
                                              const char *str,
                                              apr_pool_t *p);
apr_status_t apr_gethostname(char *buf, int len, apr_pool_t *cont);
apr_status_t apr_socket_data_get(void **data, const char *key,
                                              apr_socket_t *sock);
apr_status_t apr_socket_data_set(apr_socket_t *sock, void *data,
                                              const char *key,
                                              apr_status_t (*cleanup)(void*));
apr_status_t apr_socket_send(apr_socket_t *sock, const char *buf,
                                          apr_size_t *len);
apr_status_t apr_socket_sendv(apr_socket_t *sock,
                                           const struct iovec *vec,
                                           apr_int32_t nvec, apr_size_t *len);
apr_status_t apr_socket_sendto(apr_socket_t *sock,
                                            apr_sockaddr_t *where,
                                            apr_int32_t flags, const char *buf,
                                            apr_size_t *len);
apr_status_t apr_socket_recvfrom(apr_sockaddr_t *from,
                                              apr_socket_t *sock,
                                              apr_int32_t flags, char *buf,
                                              apr_size_t *len);
apr_status_t apr_socket_sendfile(apr_socket_t *sock,
                                              apr_file_t *file,
                                              apr_hdtr_t *hdtr,
                                              apr_off_t *offset,
                                              apr_size_t *len,
                                              apr_int32_t flags);
apr_status_t apr_socket_recv(apr_socket_t *sock,
                                   char *buf, apr_size_t *len);
apr_status_t apr_socket_opt_set(apr_socket_t *sock,
                                             apr_int32_t opt, apr_int32_t on);
apr_status_t apr_socket_timeout_set(apr_socket_t *sock,
                                                 apr_interval_time_t t);
apr_status_t apr_socket_opt_get(apr_socket_t *sock,
                                             apr_int32_t opt, apr_int32_t *on);
apr_status_t apr_socket_timeout_get(apr_socket_t *sock,
                                                 apr_interval_time_t *t);
apr_status_t apr_socket_atmark(apr_socket_t *sock,
                                            int *atmark);
apr_status_t apr_socket_addr_get(apr_sockaddr_t **sa,
                                              apr_interface_e which,
                                              apr_socket_t *sock);
apr_status_t apr_sockaddr_ip_get(char **addr,
                                              apr_sockaddr_t *sockaddr);
apr_status_t apr_sockaddr_ip_getbuf(char *buf, apr_size_t buflen,
                                                 apr_sockaddr_t *sockaddr);
int apr_sockaddr_equal(const apr_sockaddr_t *addr1,
                                    const apr_sockaddr_t *addr2);
int apr_sockaddr_is_wildcard(const apr_sockaddr_t *addr);
apr_status_t apr_socket_type_get(apr_socket_t *sock,
                                              int *type);
apr_status_t apr_getservbyname(apr_sockaddr_t *sockaddr,
                                            const char *servname);
apr_status_t apr_ipsubnet_create(apr_ipsubnet_t **ipsub,
                                              const char *ipstr,
                                              const char *mask_or_numbits,
                                              apr_pool_t *p);
int apr_ipsubnet_test(apr_ipsubnet_t *ipsub, apr_sockaddr_t *sa);
apr_status_t apr_socket_protocol_get(apr_socket_t *sock,
                                                  int *protocol);
apr_pool_t * apr_socket_pool_get (const apr_socket_t *thesocket);
apr_status_t apr_socket_inherit_set( apr_socket_t *thesocket);
apr_status_t apr_socket_inherit_unset( apr_socket_t *thesocket);
apr_status_t apr_socket_perms_set (void *thesocket, apr_fileperms_t perms, apr_uid_t uid, apr_gid_t gid);
apr_status_t apr_mcast_join(apr_socket_t *sock,
                                         apr_sockaddr_t *join,
                                         apr_sockaddr_t *iface,
                                         apr_sockaddr_t *source);
apr_status_t apr_mcast_leave(apr_socket_t *sock,
                                          apr_sockaddr_t *addr,
                                          apr_sockaddr_t *iface,
                                          apr_sockaddr_t *source);
apr_status_t apr_mcast_hops(apr_socket_t *sock,
                                         apr_byte_t ttl);
apr_status_t apr_mcast_loopback(apr_socket_t *sock,
                                             apr_byte_t opt);
apr_status_t apr_mcast_interface(apr_socket_t *sock,
                                              apr_sockaddr_t *iface);
#define APR_POLL_H 
#define APR_POLLIN 0x001
#define APR_POLLPRI 0x002
#define APR_POLLOUT 0x004
#define APR_POLLERR 0x010
#define APR_POLLHUP 0x020
#define APR_POLLNVAL 0x040
#define APR_POLLSET_THREADSAFE 0x001
#define APR_POLLSET_NOCOPY 0x002
#define APR_POLLSET_WAKEABLE 0x004
#define APR_POLLSET_NODEFAULT 0x010
typedef enum {
    APR_POLLSET_DEFAULT,
    APR_POLLSET_SELECT,
    APR_POLLSET_KQUEUE,
    APR_POLLSET_PORT,
    APR_POLLSET_EPOLL,
    APR_POLLSET_POLL,
    APR_POLLSET_AIO_MSGQ
} apr_pollset_method_e;
typedef enum {
    APR_NO_DESC,
    APR_POLL_SOCKET,
    APR_POLL_FILE,
    APR_POLL_LASTDESC
} apr_datatype_e ;
typedef union {
    apr_file_t *f;
    apr_socket_t *s;
} apr_descriptor;
typedef struct apr_pollfd_t apr_pollfd_t;
struct apr_pollfd_t {
    apr_pool_t *p;
    apr_datatype_e desc_type;
    apr_int16_t reqevents;
    apr_int16_t rtnevents;
    apr_descriptor desc;
    void *client_data;
};
typedef struct apr_pollset_t apr_pollset_t;
apr_status_t apr_pollset_create(apr_pollset_t **pollset,
                                             apr_uint32_t size,
                                             apr_pool_t *p,
                                             apr_uint32_t flags);
apr_status_t apr_pollset_create_ex(apr_pollset_t **pollset,
                                                apr_uint32_t size,
                                                apr_pool_t *p,
                                                apr_uint32_t flags,
                                                apr_pollset_method_e method);
apr_status_t apr_pollset_destroy(apr_pollset_t *pollset);
apr_status_t apr_pollset_add(apr_pollset_t *pollset,
                                          const apr_pollfd_t *descriptor);
apr_status_t apr_pollset_remove(apr_pollset_t *pollset,
                                             const apr_pollfd_t *descriptor);
apr_status_t apr_pollset_poll(apr_pollset_t *pollset,
                                           apr_interval_time_t timeout,
                                           apr_int32_t *num,
                                           const apr_pollfd_t **descriptors);
apr_status_t apr_pollset_wakeup(apr_pollset_t *pollset);
apr_status_t apr_poll(apr_pollfd_t *aprset, apr_int32_t numsock,
                                   apr_int32_t *nsds,
                                   apr_interval_time_t timeout);
const char * apr_pollset_method_name(apr_pollset_t *pollset);
const char * apr_poll_method_defname(void);
typedef struct apr_pollcb_t apr_pollcb_t;
apr_status_t apr_pollcb_create(apr_pollcb_t **pollcb,
                                            apr_uint32_t size,
                                            apr_pool_t *p,
                                            apr_uint32_t flags);
apr_status_t apr_pollcb_create_ex(apr_pollcb_t **pollcb,
                                               apr_uint32_t size,
                                               apr_pool_t *p,
                                               apr_uint32_t flags,
                                               apr_pollset_method_e method);
apr_status_t apr_pollcb_add(apr_pollcb_t *pollcb,
                                         apr_pollfd_t *descriptor);
apr_status_t apr_pollcb_remove(apr_pollcb_t *pollcb,
                                            apr_pollfd_t *descriptor);
typedef apr_status_t (*apr_pollcb_cb_t)(void *baton, apr_pollfd_t *descriptor);
apr_status_t apr_pollcb_poll(apr_pollcb_t *pollcb,
                                          apr_interval_time_t timeout,
                                          apr_pollcb_cb_t func,
                                          void *baton);
apr_status_t apr_pollcb_wakeup(apr_pollcb_t *pollcb);
const char * apr_pollcb_method_name(apr_pollcb_t *pollcb);
#define APR_PORTABLE_H 
#define APR_THREAD_PROC_H 
typedef enum {
    APR_SHELLCMD,
    APR_PROGRAM,
    APR_PROGRAM_ENV,
    APR_PROGRAM_PATH,
    APR_SHELLCMD_ENV
} apr_cmdtype_e;
typedef enum {
    APR_WAIT,
    APR_NOWAIT
} apr_wait_how_e;
typedef enum {
    APR_PROC_EXIT = 1,
    APR_PROC_SIGNAL = 2,
    APR_PROC_SIGNAL_CORE = 4
} apr_exit_why_e;
#define APR_PROC_CHECK_EXIT(x) (x & APR_PROC_EXIT)
#define APR_PROC_CHECK_SIGNALED(x) (x & APR_PROC_SIGNAL)
#define APR_PROC_CHECK_CORE_DUMP(x) (x & APR_PROC_SIGNAL_CORE)
#define APR_NO_PIPE 0
#define APR_FULL_BLOCK 1
#define APR_FULL_NONBLOCK 2
#define APR_PARENT_BLOCK 3
#define APR_CHILD_BLOCK 4
#define APR_NO_FILE 8
#define APR_READ_BLOCK 3
#define APR_WRITE_BLOCK 4
#define APR_NO_FILE 8
#define APR_LIMIT_CPU 0
#define APR_LIMIT_MEM 1
#define APR_LIMIT_NPROC 2
#define APR_LIMIT_NOFILE 3
#define APR_OC_REASON_DEATH 0
#define APR_OC_REASON_UNWRITABLE 1
#define APR_OC_REASON_RESTART 2
#define APR_OC_REASON_UNREGISTER 3
#define APR_OC_REASON_LOST 4
#define APR_OC_REASON_RUNNING 5
typedef struct apr_proc_t {
    pid_t pid;
    apr_file_t *in;
    apr_file_t *out;
    apr_file_t *err;
} apr_proc_t;
typedef void (apr_child_errfn_t)(apr_pool_t *proc, apr_status_t err,
                                 const char *description);
typedef struct apr_thread_t apr_thread_t;
typedef struct apr_threadattr_t apr_threadattr_t;
typedef struct apr_procattr_t apr_procattr_t;
typedef struct apr_thread_once_t apr_thread_once_t;
typedef struct apr_threadkey_t apr_threadkey_t;
typedef struct apr_other_child_rec_t apr_other_child_rec_t;
typedef void *( *apr_thread_start_t)(apr_thread_t*, void*);
typedef enum {
    APR_KILL_NEVER,
    APR_KILL_ALWAYS,
    APR_KILL_AFTER_TIMEOUT,
    APR_JUST_WAIT,
    APR_KILL_ONLY_ONCE
} apr_kill_conditions_e;
apr_status_t apr_threadattr_create(apr_threadattr_t **new_attr,
                                                apr_pool_t *cont);
apr_status_t apr_threadattr_detach_set(apr_threadattr_t *attr,
                                                    apr_int32_t on);
apr_status_t apr_threadattr_detach_get(apr_threadattr_t *attr);
apr_status_t apr_threadattr_stacksize_set(apr_threadattr_t *attr,
                                                       apr_size_t stacksize);
apr_status_t apr_threadattr_guardsize_set(apr_threadattr_t *attr,
                                                       apr_size_t guardsize);
apr_status_t apr_thread_create(apr_thread_t **new_thread,
                                            apr_threadattr_t *attr,
                                            apr_thread_start_t func,
                                            void *data, apr_pool_t *cont);
apr_status_t apr_thread_exit(apr_thread_t *thd,
                                          apr_status_t retval);
apr_status_t apr_thread_join(apr_status_t *retval,
                                          apr_thread_t *thd);
void apr_thread_yield(void);
apr_status_t apr_thread_once_init(apr_thread_once_t **control,
                                               apr_pool_t *p);
apr_status_t apr_thread_once(apr_thread_once_t *control,
                                          void (*func)(void));
apr_status_t apr_thread_detach(apr_thread_t *thd);
apr_status_t apr_thread_data_get(void **data, const char *key,
                                             apr_thread_t *thread);
apr_status_t apr_thread_data_set(void *data, const char *key,
                                             apr_status_t (*cleanup) (void *),
                                             apr_thread_t *thread);
apr_status_t apr_threadkey_private_create(apr_threadkey_t **key,
                                                    void (*dest)(void *),
                                                    apr_pool_t *cont);
apr_status_t apr_threadkey_private_get(void **new_mem,
                                                 apr_threadkey_t *key);
apr_status_t apr_threadkey_private_set(void *priv,
                                                 apr_threadkey_t *key);
apr_status_t apr_threadkey_private_delete(apr_threadkey_t *key);
apr_status_t apr_threadkey_data_get(void **data, const char *key,
                                                apr_threadkey_t *threadkey);
apr_status_t apr_threadkey_data_set(void *data, const char *key,
                                                apr_status_t (*cleanup) (void *),
                                                apr_threadkey_t *threadkey);
apr_status_t apr_procattr_create(apr_procattr_t **new_attr,
                                                  apr_pool_t *cont);
apr_status_t apr_procattr_io_set(apr_procattr_t *attr,
                                             apr_int32_t in, apr_int32_t out,
                                             apr_int32_t err);
apr_status_t apr_procattr_child_in_set(struct apr_procattr_t *attr,
                                                  apr_file_t *child_in,
                                                  apr_file_t *parent_in);
apr_status_t apr_procattr_child_out_set(struct apr_procattr_t *attr,
                                                   apr_file_t *child_out,
                                                   apr_file_t *parent_out);
apr_status_t apr_procattr_child_err_set(struct apr_procattr_t *attr,
                                                   apr_file_t *child_err,
                                                   apr_file_t *parent_err);
apr_status_t apr_procattr_dir_set(apr_procattr_t *attr,
                                              const char *dir);
apr_status_t apr_procattr_cmdtype_set(apr_procattr_t *attr,
                                                  apr_cmdtype_e cmd);
apr_status_t apr_procattr_detach_set(apr_procattr_t *attr,
                                                 apr_int32_t detach);
apr_status_t apr_procattr_limit_set(apr_procattr_t *attr,
                                                apr_int32_t what,
                                                struct rlimit *limit);
apr_status_t apr_procattr_child_errfn_set(apr_procattr_t *attr,
                                                       apr_child_errfn_t *errfn);
apr_status_t apr_procattr_error_check_set(apr_procattr_t *attr,
                                                       apr_int32_t chk);
apr_status_t apr_procattr_addrspace_set(apr_procattr_t *attr,
                                                       apr_int32_t addrspace);
apr_status_t apr_procattr_user_set(apr_procattr_t *attr,
                                                const char *username,
                                                const char *password);
apr_status_t apr_procattr_group_set(apr_procattr_t *attr,
                                                 const char *groupname);
apr_status_t apr_procattr_perms_set_register(apr_procattr_t *attr,
                                                 apr_perms_setfn_t *perms_set_fn,
                                                 void *data,
                                                 apr_fileperms_t perms);
apr_status_t apr_proc_fork(apr_proc_t *proc, apr_pool_t *cont);
apr_status_t apr_proc_create(apr_proc_t *new_proc,
                                          const char *progname,
                                          const char * const *args,
                                          const char * const *env,
                                          apr_procattr_t *attr,
                                          apr_pool_t *pool);
apr_status_t apr_proc_wait(apr_proc_t *proc,
                                        int *exitcode, apr_exit_why_e *exitwhy,
                                        apr_wait_how_e waithow);
apr_status_t apr_proc_wait_all_procs(apr_proc_t *proc,
                                                  int *exitcode,
                                                  apr_exit_why_e *exitwhy,
                                                  apr_wait_how_e waithow,
                                                  apr_pool_t *p);
#define APR_PROC_DETACH_FOREGROUND 0
#define APR_PROC_DETACH_DAEMONIZE 1
apr_status_t apr_proc_detach(int daemonize);
void apr_proc_other_child_register(apr_proc_t *proc,
                                           void (*maintenance) (int reason,
                                                                void *,
                                                                int status),
                                           void *data, apr_file_t *write_fd,
                                           apr_pool_t *p);
void apr_proc_other_child_unregister(void *data);
apr_status_t apr_proc_other_child_alert(apr_proc_t *proc,
                                                     int reason,
                                                     int status);
void apr_proc_other_child_refresh(apr_other_child_rec_t *ocr,
                                               int reason);
void apr_proc_other_child_refresh_all(int reason);
apr_status_t apr_proc_kill(apr_proc_t *proc, int sig);
void apr_pool_note_subprocess(apr_pool_t *a, apr_proc_t *proc,
                                           apr_kill_conditions_e how);
apr_status_t apr_setup_signal_thread(void);
apr_status_t apr_signal_thread(int(*signal_handler)(int signum));
apr_pool_t * apr_thread_pool_get (const apr_thread_t *thethread);
#define APR_SHM_H 
typedef struct apr_shm_t apr_shm_t;
apr_status_t apr_shm_create(apr_shm_t **m,
                                         apr_size_t reqsize,
                                         const char *filename,
                                         apr_pool_t *pool);
#define APR_SHM_NS_LOCAL 1
#define APR_SHM_NS_GLOBAL 2
apr_status_t apr_shm_create_ex(apr_shm_t **m,
                                            apr_size_t reqsize,
                                            const char *filename,
                                            apr_pool_t *pool,
                                            apr_int32_t flags);
apr_status_t apr_shm_remove(const char *filename,
                                         apr_pool_t *pool);
apr_status_t apr_shm_delete(apr_shm_t *m);
apr_status_t apr_shm_destroy(apr_shm_t *m);
apr_status_t apr_shm_attach(apr_shm_t **m,
                                         const char *filename,
                                         apr_pool_t *pool);
apr_status_t apr_shm_attach_ex(apr_shm_t **m,
                                            const char *filename,
                                            apr_pool_t *pool,
                                            apr_int32_t flags);
apr_status_t apr_shm_detach(apr_shm_t *m);
void * apr_shm_baseaddr_get(const apr_shm_t *m);
apr_size_t apr_shm_size_get(const apr_shm_t *m);
apr_status_t apr_shm_perms_set (void *theshm, apr_fileperms_t perms, apr_uid_t uid, apr_gid_t gid);
apr_pool_t * apr_shm_pool_get (const apr_shm_t *theshm);
struct apr_os_proc_mutex_t {
    int crossproc;
    pthread_mutex_t *intraproc;
    sem_t *psem_interproc;
};
typedef int apr_os_file_t;
typedef DIR apr_os_dir_t;
typedef int apr_os_sock_t;
typedef struct apr_os_proc_mutex_t apr_os_proc_mutex_t;
typedef pthread_t apr_os_thread_t;
typedef pthread_key_t apr_os_threadkey_t;
typedef pid_t apr_os_proc_t;
typedef struct timeval apr_os_imp_time_t;
typedef struct tm apr_os_exp_time_t;
typedef NSModule apr_os_dso_handle_t;
typedef void* apr_os_shm_t;
struct apr_os_sock_info_t {
    apr_os_sock_t *os_sock;
    struct sockaddr *local;
    struct sockaddr *remote;
    int family;
    int type;
    int protocol;
};
typedef struct apr_os_sock_info_t apr_os_sock_info_t;
    struct apr_os_global_mutex_t {
        apr_pool_t *pool;
        apr_proc_mutex_t *proc_mutex;
        apr_thread_mutex_t *thread_mutex;
    };
    typedef struct apr_os_global_mutex_t apr_os_global_mutex_t;
apr_status_t apr_os_global_mutex_get(apr_os_global_mutex_t *ospmutex,
                                                apr_global_mutex_t *pmutex);
apr_status_t apr_os_file_get(apr_os_file_t *thefile,
                                          apr_file_t *file);
apr_status_t apr_os_dir_get(apr_os_dir_t **thedir,
                                         apr_dir_t *dir);
apr_status_t apr_os_sock_get(apr_os_sock_t *thesock,
                                          apr_socket_t *sock);
apr_status_t apr_os_proc_mutex_get(apr_os_proc_mutex_t *ospmutex,
                                                apr_proc_mutex_t *pmutex);
apr_status_t apr_os_proc_mutex_get_ex(apr_os_proc_mutex_t *ospmutex,
                                                   apr_proc_mutex_t *pmutex,
                                                   apr_lockmech_e *mech);
apr_status_t apr_os_exp_time_get(apr_os_exp_time_t **ostime,
                                 apr_time_exp_t *aprtime);
apr_status_t apr_os_imp_time_get(apr_os_imp_time_t **ostime,
                                              apr_time_t *aprtime);
apr_status_t apr_os_shm_get(apr_os_shm_t *osshm,
                                         apr_shm_t *shm);
apr_status_t apr_os_thread_get(apr_os_thread_t **thethd,
                                            apr_thread_t *thd);
apr_status_t apr_os_threadkey_get(apr_os_threadkey_t *thekey,
                                               apr_threadkey_t *key);
apr_status_t apr_os_thread_put(apr_thread_t **thd,
                                            apr_os_thread_t *thethd,
                                            apr_pool_t *cont);
apr_status_t apr_os_threadkey_put(apr_threadkey_t **key,
                                               apr_os_threadkey_t *thekey,
                                               apr_pool_t *cont);
apr_os_thread_t apr_os_thread_current(void);
int apr_os_thread_equal(apr_os_thread_t tid1,
                                     apr_os_thread_t tid2);
apr_status_t apr_os_file_put(apr_file_t **file,
                                          apr_os_file_t *thefile,
                                          apr_int32_t flags, apr_pool_t *cont);
apr_status_t apr_os_pipe_put(apr_file_t **file,
                                          apr_os_file_t *thefile,
                                          apr_pool_t *cont);
apr_status_t apr_os_pipe_put_ex(apr_file_t **file,
                                             apr_os_file_t *thefile,
                                             int register_cleanup,
                                             apr_pool_t *cont);
apr_status_t apr_os_dir_put(apr_dir_t **dir,
                                         apr_os_dir_t *thedir,
                                         apr_pool_t *cont);
apr_status_t apr_os_sock_put(apr_socket_t **sock,
                                          apr_os_sock_t *thesock,
                                          apr_pool_t *cont);
apr_status_t apr_os_sock_make(apr_socket_t **apr_sock,
                                           apr_os_sock_info_t *os_sock_info,
                                           apr_pool_t *cont);
apr_status_t apr_os_proc_mutex_put(apr_proc_mutex_t **pmutex,
                                                apr_os_proc_mutex_t *ospmutex,
                                                apr_pool_t *cont);
apr_status_t apr_os_proc_mutex_put_ex(apr_proc_mutex_t **pmutex,
                                                apr_os_proc_mutex_t *ospmutex,
                                                apr_lockmech_e mech,
                                                int register_cleanup,
                                                apr_pool_t *cont);
apr_status_t apr_os_imp_time_put(apr_time_t *aprtime,
                                              apr_os_imp_time_t **ostime,
                                              apr_pool_t *cont);
apr_status_t apr_os_exp_time_put(apr_time_exp_t *aprtime,
                                              apr_os_exp_time_t **ostime,
                                              apr_pool_t *cont);
apr_status_t apr_os_shm_put(apr_shm_t **shm,
                                         apr_os_shm_t *osshm,
                                         apr_pool_t *cont);
apr_status_t apr_os_dso_handle_put(apr_dso_handle_t **dso,
                                                apr_os_dso_handle_t thedso,
                                                apr_pool_t *pool);
apr_status_t apr_os_dso_handle_get(apr_os_dso_handle_t *dso,
                                                apr_dso_handle_t *aprdso);
apr_status_t apr_os_uuid_get(unsigned char *uuid_data);
const char* apr_os_default_encoding(apr_pool_t *pool);
const char* apr_os_locale_encoding(apr_pool_t *pool);
#define APR_RANDOM_H 
typedef struct apr_crypto_hash_t apr_crypto_hash_t;
typedef void apr_crypto_hash_init_t(apr_crypto_hash_t *hash);
typedef void apr_crypto_hash_add_t(apr_crypto_hash_t *hash, const void *data,
                                   apr_size_t bytes);
typedef void apr_crypto_hash_finish_t(apr_crypto_hash_t *hash,
                                      unsigned char *result);
struct apr_crypto_hash_t {
    apr_crypto_hash_init_t *init;
    apr_crypto_hash_add_t *add;
    apr_crypto_hash_finish_t *finish;
    apr_size_t size;
    void *data;
};
apr_crypto_hash_t * apr_crypto_sha256_new(apr_pool_t *p);
typedef struct apr_random_t apr_random_t;
void apr_random_init(apr_random_t *g, apr_pool_t *p,
                                  apr_crypto_hash_t *pool_hash,
                                  apr_crypto_hash_t *key_hash,
                                  apr_crypto_hash_t *prng_hash);
apr_random_t * apr_random_standard_new(apr_pool_t *p);
void apr_random_add_entropy(apr_random_t *g,
                                         const void *entropy_,
                                         apr_size_t bytes);
apr_status_t apr_random_insecure_bytes(apr_random_t *g,
                                                    void *random,
                                                    apr_size_t bytes);
apr_status_t apr_random_secure_bytes(apr_random_t *g,
                                                  void *random,
                                                  apr_size_t bytes);
void apr_random_barrier(apr_random_t *g);
apr_status_t apr_random_secure_ready(apr_random_t *r);
apr_status_t apr_random_insecure_ready(apr_random_t *r);
void apr_random_after_fork(apr_proc_t *proc);
#define APR_SIGNAL_H 
#undef SIG_DFL
#undef SIG_IGN
#undef SIG_ERR
#define SIG_DFL (void (*)(int))0
#define SIG_IGN (void (*)(int))1
#define SIG_ERR (void (*)(int))-1
typedef void apr_sigfunc_t(int);
apr_sigfunc_t * apr_signal(int signo, apr_sigfunc_t * func);
const char * apr_signal_description_get(int signum);
void apr_signal_init(apr_pool_t *pglobal);
apr_status_t apr_signal_block(int signum);
apr_status_t apr_signal_unblock(int signum);
#define APR_SKIPLIST_H 
typedef int (*apr_skiplist_compare) (void *, void *);
typedef void (*apr_skiplist_freefunc) (void *);
struct apr_skiplist;
typedef struct apr_skiplist apr_skiplist;
struct apr_skiplistnode;
typedef struct apr_skiplistnode apr_skiplistnode;
void * apr_skiplist_alloc(apr_skiplist *sl, size_t size);
void apr_skiplist_free(apr_skiplist *sl, void *mem);
apr_status_t apr_skiplist_init(apr_skiplist **sl, apr_pool_t *p);
void apr_skiplist_set_compare(apr_skiplist *sl, apr_skiplist_compare XXX1,
                             apr_skiplist_compare XXX2);
void apr_skiplist_add_index(apr_skiplist *sl, apr_skiplist_compare XXX1,
                        apr_skiplist_compare XXX2);
apr_skiplistnode * apr_skiplist_getlist(apr_skiplist *sl);
void * apr_skiplist_find_compare(apr_skiplist *sl,
                               void *data,
                               apr_skiplistnode **iter,
                               apr_skiplist_compare func);
void * apr_skiplist_find(apr_skiplist *sl, void *data, apr_skiplistnode **iter);
void * apr_skiplist_last_compare(apr_skiplist *sl, void *data,
                                              apr_skiplistnode **iter,
                                              apr_skiplist_compare comp);
void * apr_skiplist_last(apr_skiplist *sl, void *data,
                                      apr_skiplistnode **iter);
void * apr_skiplist_next(apr_skiplist *sl, apr_skiplistnode **iter);
void * apr_skiplist_previous(apr_skiplist *sl, apr_skiplistnode **iter);
void * apr_skiplist_element(apr_skiplistnode *iter);
apr_skiplistnode * apr_skiplist_insert_compare(apr_skiplist *sl,
                                          void *data, apr_skiplist_compare comp);
apr_skiplistnode * apr_skiplist_insert(apr_skiplist* sl, void *data);
apr_skiplistnode * apr_skiplist_add_compare(apr_skiplist *sl,
                                          void *data, apr_skiplist_compare comp);
apr_skiplistnode * apr_skiplist_add(apr_skiplist* sl, void *data);
apr_skiplistnode * apr_skiplist_replace_compare(apr_skiplist *sl,
                                    void *data, apr_skiplist_freefunc myfree,
                                    apr_skiplist_compare comp);
apr_skiplistnode * apr_skiplist_replace(apr_skiplist *sl,
                                    void *data, apr_skiplist_freefunc myfree);
int apr_skiplist_remove_node(apr_skiplist *sl,
                                          apr_skiplistnode *iter,
                                          apr_skiplist_freefunc myfree);
int apr_skiplist_remove_compare(apr_skiplist *sl, void *data,
                               apr_skiplist_freefunc myfree, apr_skiplist_compare comp);
int apr_skiplist_remove(apr_skiplist *sl, void *data, apr_skiplist_freefunc myfree);
void apr_skiplist_remove_all(apr_skiplist *sl, apr_skiplist_freefunc myfree);
void apr_skiplist_destroy(apr_skiplist *sl, apr_skiplist_freefunc myfree);
void * apr_skiplist_pop(apr_skiplist *sl, apr_skiplist_freefunc myfree);
void * apr_skiplist_peek(apr_skiplist *sl);
size_t apr_skiplist_size(const apr_skiplist *sl);
int apr_skiplist_height(const apr_skiplist *sl);
int apr_skiplist_preheight(const apr_skiplist *sl);
void apr_skiplist_set_preheight(apr_skiplist *sl, int to);
apr_skiplist * apr_skiplist_merge(apr_skiplist *sl1, apr_skiplist *sl2);
#define APR_STRINGS_H 
#define APR_WANT_IOVEC 
#undef APR_WANT_IOVEC
int apr_strnatcmp(char const *a, char const *b);
int apr_strnatcasecmp(char const *a, char const *b);
char * apr_pstrdup(apr_pool_t *p, const char *s);
char * apr_pstrmemdup(apr_pool_t *p, const char *s, apr_size_t n)
    ;
char * apr_pstrndup(apr_pool_t *p, const char *s, apr_size_t n);
void * apr_pmemdup(apr_pool_t *p, const void *m, apr_size_t n)
    ;
char * apr_pstrcat(apr_pool_t *p, ...)
    __attribute__((sentinel))
    ;
char * apr_pstrcatv(apr_pool_t *p, const struct iovec *vec,
                                 apr_size_t nvec, apr_size_t *nbytes);
char * apr_pvsprintf(apr_pool_t *p, const char *fmt, va_list ap);
char * apr_psprintf(apr_pool_t *p, const char *fmt, ...)
        __attribute__((format(printf,2,3)));
char * apr_cpystrn(char *dst, const char *src,
                                apr_size_t dst_size);
char * apr_collapse_spaces(char *dest, const char *src);
apr_status_t apr_tokenize_to_argv(const char *arg_str,
                                               char ***argv_out,
                                               apr_pool_t *token_context);
char * apr_strtok(char *str, const char *sep, char **last);
int apr_snprintf(char *buf, apr_size_t len,
                                     const char *format, ...)
        __attribute__((format(printf,3,4)));
int apr_vsnprintf(char *buf, apr_size_t len, const char *format,
                               va_list ap);
char * apr_itoa(apr_pool_t *p, int n);
char * apr_ltoa(apr_pool_t *p, long n);
char * apr_off_t_toa(apr_pool_t *p, apr_off_t n);
apr_status_t apr_strtoff(apr_off_t *offset, const char *buf,
                                      char **end, int base);
apr_int64_t apr_strtoi64(const char *buf, char **end, int base);
apr_int64_t apr_atoi64(const char *buf);
char * apr_strfsize(apr_off_t size, char *buf);
#define APR_SUPPORT_H 
apr_status_t apr_wait_for_io_or_timeout(apr_file_t *f, apr_socket_t *s,
                                        int for_read);
#define APR_THREAD_COND_H 
typedef struct apr_thread_cond_t apr_thread_cond_t;
apr_status_t apr_thread_cond_create(apr_thread_cond_t **cond,
                                                 apr_pool_t *pool);
apr_status_t apr_thread_cond_wait(apr_thread_cond_t *cond,
                                               apr_thread_mutex_t *mutex);
apr_status_t apr_thread_cond_timedwait(apr_thread_cond_t *cond,
                                                    apr_thread_mutex_t *mutex,
                                                    apr_interval_time_t timeout);
apr_status_t apr_thread_cond_signal(apr_thread_cond_t *cond);
apr_status_t apr_thread_cond_broadcast(apr_thread_cond_t *cond);
apr_status_t apr_thread_cond_destroy(apr_thread_cond_t *cond);
apr_pool_t * apr_thread_cond_pool_get (const apr_thread_cond_t *thethread_cond);
#define APR_THREAD_RWLOCK_H 
typedef struct apr_thread_rwlock_t apr_thread_rwlock_t;
apr_status_t apr_thread_rwlock_create(apr_thread_rwlock_t **rwlock,
                                                   apr_pool_t *pool);
apr_status_t apr_thread_rwlock_rdlock(apr_thread_rwlock_t *rwlock);
apr_status_t apr_thread_rwlock_tryrdlock(apr_thread_rwlock_t *rwlock);
apr_status_t apr_thread_rwlock_wrlock(apr_thread_rwlock_t *rwlock);
apr_status_t apr_thread_rwlock_trywrlock(apr_thread_rwlock_t *rwlock);
apr_status_t apr_thread_rwlock_unlock(apr_thread_rwlock_t *rwlock);
apr_status_t apr_thread_rwlock_destroy(apr_thread_rwlock_t *rwlock);
apr_pool_t * apr_thread_rwlock_pool_get (const apr_thread_rwlock_t *thethread_rwlock);
#define APR_VERSION_H 
#define APR_COPYRIGHT "Copyright 2025 The Apache Software Foundation."
#define APR_MAJOR_VERSION 1
#define APR_MINOR_VERSION 7
#define APR_PATCH_VERSION 6
#define APR_VERSION_AT_LEAST(major,minor,patch) (((major) < APR_MAJOR_VERSION) || ((major) == APR_MAJOR_VERSION && (minor) < APR_MINOR_VERSION) || ((major) == APR_MAJOR_VERSION && (minor) == APR_MINOR_VERSION && (patch) <= APR_PATCH_VERSION))
#define APR_IS_DEV_STRING ""
#define APR_VERSION_STRING APR_STRINGIFY(APR_MAJOR_VERSION) "." APR_STRINGIFY(APR_MINOR_VERSION) "." APR_STRINGIFY(APR_PATCH_VERSION) APR_IS_DEV_STRING
#define APR_VERSION_STRING_CSV APR_MAJOR_VERSION ##, ##APR_MINOR_VERSION ##, ##APR_PATCH_VERSION
typedef struct {
    int major;
    int minor;
    int patch;
    int is_dev;
} apr_version_t;
void apr_version(apr_version_t *pvsn);
const char * apr_version_string(void);
/* apr_pcalloc também é função exportada (o macro do apr_pools.h fica para quem chama) */
#undef apr_pcalloc
void *apr_pcalloc(apr_pool_t *p, apr_size_t size);
#endif
