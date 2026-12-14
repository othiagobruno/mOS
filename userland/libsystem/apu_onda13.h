/*
 * mOS libSystem — declarações públicas do APR-util 1.x do macOS (/usr/include/apr-1 do MacOSX.sdk: apu.h e os
 * headers da libaprutil-1), só tipos, constantes e assinaturas, sem os comentários, para os arquivos apu_onda13_*.c.
 * O APR-util é Apache-2.0; o código do mOS é escrito a partir destas declarações. Os tipos do APR vêm do
 * apr_onda12.h. Sem os __attribute__((nonnull)) do SDK, que deixariam o compilador apagar os testes de NULL.
 */
#ifndef MOS_APU_ONDA13_H
#define MOS_APU_ONDA13_H
#include "apr_onda12.h"
typedef struct ldap LDAP;                      /* ldap.h: o handle opaco do LDAP.framework */
#define APU_H 
#define APU_DECLARE(type) type
#define APU_DECLARE_NONSTD(type) type
#define APU_DECLARE_DATA 
#define APU_MODULE_DECLARE_DATA 
#define APU_HAVE_SDBM 1
#define APU_HAVE_GDBM 0
#define APU_HAVE_NDBM 0
#define APU_HAVE_DB 0
#define APU_HAVE_PGSQL 0
#define APU_HAVE_MYSQL 0
#define APU_HAVE_SQLITE3 1
#define APU_HAVE_SQLITE2 0
#define APU_HAVE_ORACLE 0
#define APU_HAVE_ODBC 0
#define APU_HAVE_CRYPTO 0
#define APU_HAVE_OPENSSL 0
#define APU_HAVE_NSS 0
#define APU_HAVE_COMMONCRYPTO 0
#define APU_HAVE_APR_ICONV 0
#define APU_HAVE_ICONV 1
#define APR_HAS_XLATE (APU_HAVE_APR_ICONV || APU_HAVE_ICONV)
#define APU_ERRNO_H 
#define APR_ENOKEY (APR_UTIL_START_STATUS + 1)
#define APR_ENOIV (APR_UTIL_START_STATUS + 2)
#define APR_EKEYTYPE (APR_UTIL_START_STATUS + 3)
#define APR_ENOSPACE (APR_UTIL_START_STATUS + 4)
#define APR_ECRYPT (APR_UTIL_START_STATUS + 5)
#define APR_EPADDING (APR_UTIL_START_STATUS + 6)
#define APR_EKEYLENGTH (APR_UTIL_START_STATUS + 7)
#define APR_ENOCIPHER (APR_UTIL_START_STATUS + 8)
#define APR_ENODIGEST (APR_UTIL_START_STATUS + 9)
#define APR_ENOENGINE (APR_UTIL_START_STATUS + 10)
#define APR_EINITENGINE (APR_UTIL_START_STATUS + 11)
#define APR_EREINIT (APR_UTIL_START_STATUS + 12)
#define APR_STATUS_IS_ENOKEY(s) ((s) == APR_ENOKEY)
#define APR_STATUS_IS_ENOIV(s) ((s) == APR_ENOIV)
#define APR_STATUS_IS_EKEYTYPE(s) ((s) == APR_EKEYTYPE)
#define APR_STATUS_IS_ENOSPACE(s) ((s) == APR_ENOSPACE)
#define APR_STATUS_IS_ECRYPT(s) ((s) == APR_ECRYPT)
#define APR_STATUS_IS_EPADDING(s) ((s) == APR_EPADDING)
#define APR_STATUS_IS_EKEYLENGTH(s) ((s) == APR_EKEYLENGTH)
#define APR_STATUS_IS_ENOCIPHER(s) ((s) == APR_ENOCIPHER)
#define APR_STATUS_IS_ENODIGEST(s) ((s) == APR_ENODIGEST)
#define APR_STATUS_IS_ENOENGINE(s) ((s) == APR_ENOENGINE)
#define APR_STATUS_IS_EINITENGINE(s) ((s) == APR_EINITENGINE)
#define APR_STATUS_IS_EREINIT(s) ((s) == APR_EREINIT)
typedef struct apu_err_t {
    const char *reason;
    const char *msg;
    int rc;
} apu_err_t;
#define APU_VERSION_H 
#define APU_COPYRIGHT "Copyright (c) 2000-2023 The Apache Software " "Foundation or its licensors, as applicable."
#define APU_MAJOR_VERSION 1
#define APU_MINOR_VERSION 6
#define APU_PATCH_VERSION 3
#define APU_IS_DEV_STRING ""
#define APU_STRINGIFY(n) APU_STRINGIFY_HELPER(n)
#define APU_STRINGIFY_HELPER(n) #n
#define APU_VERSION_STRING APU_STRINGIFY(APU_MAJOR_VERSION) "." APU_STRINGIFY(APU_MINOR_VERSION) "." APU_STRINGIFY(APU_PATCH_VERSION) APU_IS_DEV_STRING
#define APU_VERSION_STRING_CSV APU_MAJOR_VERSION ##, ##APU_MINOR_VERSION ##, ##APU_PATCH_VERSION
void apu_version(apr_version_t *pvsn);
const char * apu_version_string(void);
#define APR_ANYLOCK_H 
typedef struct apr_anylock_t {
    enum tm_lock {
        apr_anylock_none,
        apr_anylock_procmutex,
        apr_anylock_threadmutex,
        apr_anylock_readlock,
        apr_anylock_writelock
    } type;
    union apr_anylock_u_t {
        apr_proc_mutex_t *pm;
        apr_thread_mutex_t *tm;
        apr_thread_rwlock_t *rw;
    } lock;
} apr_anylock_t;
#define APR_ANYLOCK_LOCK(lck) (((lck)->type == apr_anylock_none) ? APR_SUCCESS : (((lck)->type == apr_anylock_threadmutex) ? apr_thread_mutex_lock((lck)->lock.tm) : (((lck)->type == apr_anylock_procmutex) ? apr_proc_mutex_lock((lck)->lock.pm) : (((lck)->type == apr_anylock_readlock) ? apr_thread_rwlock_rdlock((lck)->lock.rw) : (((lck)->type == apr_anylock_writelock) ? apr_thread_rwlock_wrlock((lck)->lock.rw) : APR_EINVAL)))))
#define APR_ANYLOCK_TRYLOCK(lck) (((lck)->type == apr_anylock_none) ? APR_SUCCESS : (((lck)->type == apr_anylock_threadmutex) ? apr_thread_mutex_trylock((lck)->lock.tm) : (((lck)->type == apr_anylock_procmutex) ? apr_proc_mutex_trylock((lck)->lock.pm) : (((lck)->type == apr_anylock_readlock) ? apr_thread_rwlock_tryrdlock((lck)->lock.rw) : (((lck)->type == apr_anylock_writelock) ? apr_thread_rwlock_trywrlock((lck)->lock.rw) : APR_EINVAL)))))
#define APR_ANYLOCK_UNLOCK(lck) (((lck)->type == apr_anylock_none) ? APR_SUCCESS : (((lck)->type == apr_anylock_threadmutex) ? apr_thread_mutex_unlock((lck)->lock.tm) : (((lck)->type == apr_anylock_procmutex) ? apr_proc_mutex_unlock((lck)->lock.pm) : ((((lck)->type == apr_anylock_readlock) || ((lck)->type == apr_anylock_writelock)) ? apr_thread_rwlock_unlock((lck)->lock.rw) : APR_EINVAL))))
#define APR_BASE64_H 
int apr_base64_encode_len(int len);
int apr_base64_encode(char * coded_dst, const char *plain_src,
                                 int len_plain_src);
int apr_base64_encode_binary(char * coded_dst,
                                        const unsigned char *plain_src,
                                        int len_plain_src);
int apr_base64_decode_len(const char * coded_src);
int apr_base64_decode(char * plain_dst, const char *coded_src);
int apr_base64_decode_binary(unsigned char * plain_dst,
                                        const char *coded_src);
#define APR_BUCKETS_H 
#define APR_BUCKET_BUFF_SIZE 8000
typedef enum {
    APR_BLOCK_READ,
    APR_NONBLOCK_READ
} apr_read_type_e;
typedef struct apr_bucket_brigade apr_bucket_brigade;
typedef struct apr_bucket apr_bucket;
typedef struct apr_bucket_alloc_t apr_bucket_alloc_t;
typedef struct apr_bucket_type_t apr_bucket_type_t;
struct apr_bucket_type_t {
    const char *name;
    int num_func;
    enum {
        APR_BUCKET_DATA = 0,
        APR_BUCKET_METADATA = 1
    } is_metadata;
    void (*destroy)(void *data);
    apr_status_t (*read)(apr_bucket *b, const char **str, apr_size_t *len,
                         apr_read_type_e block);
    apr_status_t (*setaside)(apr_bucket *e, apr_pool_t *pool);
    apr_status_t (*split)(apr_bucket *e, apr_size_t point);
    apr_status_t (*copy)(apr_bucket *e, apr_bucket **c);
};
struct apr_bucket {
    struct { struct apr_bucket * volatile next; struct apr_bucket * volatile prev; } link;
    const apr_bucket_type_t *type;
    apr_size_t length;
    apr_off_t start;
    void *data;
    void (*free)(void *e);
    apr_bucket_alloc_t *list;
};
struct apr_bucket_brigade {
    apr_pool_t *p;
    struct apr_bucket_list { struct apr_bucket * volatile next; struct apr_bucket * volatile prev; } list;
    apr_bucket_alloc_t *bucket_alloc;
};
typedef apr_status_t (*apr_brigade_flush)(apr_bucket_brigade *bb, void *ctx);
#define APR_BRIGADE_CHECK_CONSISTENCY(b) 
#define APR_BUCKET_CHECK_CONSISTENCY(e) 
#define APR_BRIGADE_SENTINEL(b) APR_RING_SENTINEL(&(b)->list, apr_bucket, link)
#define APR_BRIGADE_EMPTY(b) APR_RING_EMPTY(&(b)->list, apr_bucket, link)
#define APR_BRIGADE_FIRST(b) APR_RING_FIRST(&(b)->list)
#define APR_BRIGADE_LAST(b) APR_RING_LAST(&(b)->list)
#define APR_BRIGADE_INSERT_HEAD(b,e) do { apr_bucket *ap__b = (e); APR_RING_INSERT_HEAD(&(b)->list, ap__b, apr_bucket, link); APR_BRIGADE_CHECK_CONSISTENCY((b)); } while (0)
#define APR_BRIGADE_INSERT_TAIL(b,e) do { apr_bucket *ap__b = (e); APR_RING_INSERT_TAIL(&(b)->list, ap__b, apr_bucket, link); APR_BRIGADE_CHECK_CONSISTENCY((b)); } while (0)
#define APR_BRIGADE_CONCAT(a,b) do { APR_RING_CONCAT(&(a)->list, &(b)->list, apr_bucket, link); APR_BRIGADE_CHECK_CONSISTENCY((a)); } while (0)
#define APR_BRIGADE_PREPEND(a,b) do { APR_RING_PREPEND(&(a)->list, &(b)->list, apr_bucket, link); APR_BRIGADE_CHECK_CONSISTENCY((a)); } while (0)
#define APR_BUCKET_INSERT_BEFORE(a,b) do { apr_bucket *ap__a = (a), *ap__b = (b); APR_RING_INSERT_BEFORE(ap__a, ap__b, link); APR_BUCKET_CHECK_CONSISTENCY(ap__a); } while (0)
#define APR_BUCKET_INSERT_AFTER(a,b) do { apr_bucket *ap__a = (a), *ap__b = (b); APR_RING_INSERT_AFTER(ap__a, ap__b, link); APR_BUCKET_CHECK_CONSISTENCY(ap__a); } while (0)
#define APR_BUCKET_NEXT(e) APR_RING_NEXT((e), link)
#define APR_BUCKET_PREV(e) APR_RING_PREV((e), link)
#define APR_BUCKET_REMOVE(e) APR_RING_REMOVE((e), link)
#define APR_BUCKET_INIT(e) APR_RING_ELEM_INIT((e), link)
#define APR_BUCKET_IS_METADATA(e) ((e)->type->is_metadata)
#define APR_BUCKET_IS_FLUSH(e) ((e)->type == &apr_bucket_type_flush)
#define APR_BUCKET_IS_EOS(e) ((e)->type == &apr_bucket_type_eos)
#define APR_BUCKET_IS_FILE(e) ((e)->type == &apr_bucket_type_file)
#define APR_BUCKET_IS_PIPE(e) ((e)->type == &apr_bucket_type_pipe)
#define APR_BUCKET_IS_SOCKET(e) ((e)->type == &apr_bucket_type_socket)
#define APR_BUCKET_IS_HEAP(e) ((e)->type == &apr_bucket_type_heap)
#define APR_BUCKET_IS_TRANSIENT(e) ((e)->type == &apr_bucket_type_transient)
#define APR_BUCKET_IS_IMMORTAL(e) ((e)->type == &apr_bucket_type_immortal)
#define APR_BUCKET_IS_MMAP(e) ((e)->type == &apr_bucket_type_mmap)
#define APR_BUCKET_IS_POOL(e) ((e)->type == &apr_bucket_type_pool)
typedef struct apr_bucket_refcount apr_bucket_refcount;
struct apr_bucket_refcount {
    int refcount;
};
typedef struct apr_bucket_heap apr_bucket_heap;
struct apr_bucket_heap {
    apr_bucket_refcount refcount;
    char *base;
    apr_size_t alloc_len;
    void (*free_func)(void *data);
};
typedef struct apr_bucket_pool apr_bucket_pool;
struct apr_bucket_pool {
    apr_bucket_heap heap;
    const char *base;
    apr_pool_t *pool;
    apr_bucket_alloc_t *list;
};
typedef struct apr_bucket_mmap apr_bucket_mmap;
struct apr_bucket_mmap {
    apr_bucket_refcount refcount;
    apr_mmap_t *mmap;
};
typedef struct apr_bucket_file apr_bucket_file;
struct apr_bucket_file {
    apr_bucket_refcount refcount;
    apr_file_t *fd;
    apr_pool_t *readpool;
    int can_mmap;
    apr_size_t read_size;
};
typedef union apr_bucket_structs apr_bucket_structs;
union apr_bucket_structs {
    apr_bucket b;
    apr_bucket_heap heap;
    apr_bucket_pool pool;
    apr_bucket_mmap mmap;
    apr_bucket_file file;
};
#define APR_BUCKET_ALLOC_SIZE APR_ALIGN_DEFAULT(2*sizeof(apr_bucket_structs))
apr_bucket_brigade * apr_brigade_create(apr_pool_t *p,
                                                     apr_bucket_alloc_t *list);
apr_status_t apr_brigade_destroy(apr_bucket_brigade *b);
apr_status_t apr_brigade_cleanup(void *data);
apr_bucket_brigade * apr_brigade_split_ex(apr_bucket_brigade *b,
                                                       apr_bucket *e,
                                                       apr_bucket_brigade *a);
apr_bucket_brigade * apr_brigade_split(apr_bucket_brigade *b,
                                                    apr_bucket *e);
apr_status_t apr_brigade_partition(apr_bucket_brigade *b,
                                                apr_off_t point,
                                                apr_bucket **after_point);
apr_status_t apr_brigade_length(apr_bucket_brigade *bb,
                                             int read_all,
                                             apr_off_t *length);
apr_status_t apr_brigade_flatten(apr_bucket_brigade *bb,
                                              char *c,
                                              apr_size_t *len);
apr_status_t apr_brigade_pflatten(apr_bucket_brigade *bb,
                                               char **c,
                                               apr_size_t *len,
                                               apr_pool_t *pool);
apr_status_t apr_brigade_split_line(apr_bucket_brigade *bbOut,
                                                 apr_bucket_brigade *bbIn,
                                                 apr_read_type_e block,
                                                 apr_off_t maxbytes);
apr_status_t apr_brigade_to_iovec(apr_bucket_brigade *b,
                                               struct iovec *vec, int *nvec);
apr_status_t apr_brigade_vputstrs(apr_bucket_brigade *b,
                                               apr_brigade_flush flush,
                                               void *ctx,
                                               va_list va);
apr_status_t apr_brigade_write(apr_bucket_brigade *b,
                                            apr_brigade_flush flush, void *ctx,
                                            const char *str, apr_size_t nbyte);
apr_status_t apr_brigade_writev(apr_bucket_brigade *b,
                                             apr_brigade_flush flush,
                                             void *ctx,
                                             const struct iovec *vec,
                                             apr_size_t nvec);
apr_status_t apr_brigade_puts(apr_bucket_brigade *bb,
                                           apr_brigade_flush flush, void *ctx,
                                           const char *str);
apr_status_t apr_brigade_putc(apr_bucket_brigade *b,
                                           apr_brigade_flush flush, void *ctx,
                                           const char c);
apr_status_t apr_brigade_putstrs(apr_bucket_brigade *b,
                                                     apr_brigade_flush flush,
                                                     void *ctx, ...);
apr_status_t apr_brigade_printf(apr_bucket_brigade *b,
                                                    apr_brigade_flush flush,
                                                    void *ctx,
                                                    const char *fmt, ...)
        __attribute__((format(printf,4,5)));
apr_status_t apr_brigade_vprintf(apr_bucket_brigade *b,
                                              apr_brigade_flush flush,
                                              void *ctx,
                                              const char *fmt, va_list va);
apr_bucket * apr_brigade_insert_file(apr_bucket_brigade *bb,
                                                  apr_file_t *f,
                                                  apr_off_t start,
                                                  apr_off_t len,
                                                  apr_pool_t *p);
apr_bucket_alloc_t * apr_bucket_alloc_create(apr_pool_t *p);
apr_bucket_alloc_t * apr_bucket_alloc_create_ex(apr_allocator_t *allocator);
void apr_bucket_alloc_destroy(apr_bucket_alloc_t *list);
apr_size_t apr_bucket_alloc_aligned_floor(apr_bucket_alloc_t *list,
                                                              apr_size_t size)
                         ;
void * apr_bucket_alloc(apr_size_t size, apr_bucket_alloc_t *list);
void apr_bucket_free(void *block);
#define apr_bucket_destroy(e) do { apr_bucket *apr__d = (e); apr__d->type->destroy(apr__d->data); apr__d->free(apr__d); } while (0)
#define apr_bucket_delete(e) do { apr_bucket *apr__b = (e); APR_BUCKET_REMOVE(apr__b); apr_bucket_destroy(apr__b); } while (0)
#define apr_bucket_read(e,str,len,block) (e)->type->read(e, str, len, block)
#define apr_bucket_setaside(e,p) (e)->type->setaside(e,p)
#define apr_bucket_split(e,point) (e)->type->split(e, point)
#define apr_bucket_copy(e,c) (e)->type->copy(e, c)
apr_status_t apr_bucket_setaside_noop(apr_bucket *data,
                                                          apr_pool_t *pool);
apr_status_t apr_bucket_setaside_notimpl(apr_bucket *data,
                                                             apr_pool_t *pool);
apr_status_t apr_bucket_split_notimpl(apr_bucket *data,
                                                          apr_size_t point);
apr_status_t apr_bucket_copy_notimpl(apr_bucket *e,
                                                         apr_bucket **c);
void apr_bucket_destroy_noop(void *data);
                 extern const apr_bucket_type_t apr_bucket_type_flush;
                 extern const apr_bucket_type_t apr_bucket_type_eos;
                 extern const apr_bucket_type_t apr_bucket_type_file;
                 extern const apr_bucket_type_t apr_bucket_type_heap;
                 extern const apr_bucket_type_t apr_bucket_type_mmap;
                 extern const apr_bucket_type_t apr_bucket_type_pool;
                 extern const apr_bucket_type_t apr_bucket_type_pipe;
                 extern const apr_bucket_type_t apr_bucket_type_immortal;
                 extern const apr_bucket_type_t apr_bucket_type_transient;
                 extern const apr_bucket_type_t apr_bucket_type_socket;
apr_status_t apr_bucket_simple_split(apr_bucket *b,
                                                         apr_size_t point);
apr_status_t apr_bucket_simple_copy(apr_bucket *a,
                                                        apr_bucket **b);
apr_bucket * apr_bucket_shared_make(apr_bucket *b, void *data,
                     apr_off_t start,
                                                 apr_size_t length);
int apr_bucket_shared_destroy(void *data);
apr_status_t apr_bucket_shared_split(apr_bucket *b,
                                                         apr_size_t point);
apr_status_t apr_bucket_shared_copy(apr_bucket *a,
                                                        apr_bucket **b);
apr_bucket * apr_bucket_eos_create(apr_bucket_alloc_t *list);
apr_bucket * apr_bucket_eos_make(apr_bucket *b);
apr_bucket * apr_bucket_flush_create(apr_bucket_alloc_t *list);
apr_bucket * apr_bucket_flush_make(apr_bucket *b);
apr_bucket * apr_bucket_immortal_create(const char *buf,
                                                     apr_size_t nbyte,
                                                     apr_bucket_alloc_t *list);
apr_bucket * apr_bucket_immortal_make(apr_bucket *b,
                                                   const char *buf,
                                                   apr_size_t nbyte);
apr_bucket * apr_bucket_transient_create(const char *buf,
                                                      apr_size_t nbyte,
                                                      apr_bucket_alloc_t *list);
apr_bucket * apr_bucket_transient_make(apr_bucket *b,
                                                    const char *buf,
                                                    apr_size_t nbyte);
apr_bucket * apr_bucket_heap_create(const char *buf,
                                                 apr_size_t nbyte,
                                                 void (*free_func)(void *data),
                                                 apr_bucket_alloc_t *list);
apr_bucket * apr_bucket_heap_make(apr_bucket *b, const char *buf,
                                               apr_size_t nbyte,
                                               void (*free_func)(void *data));
apr_bucket * apr_bucket_pool_create(const char *buf,
                                                 apr_size_t length,
                                                 apr_pool_t *pool,
                                                 apr_bucket_alloc_t *list);
apr_bucket * apr_bucket_pool_make(apr_bucket *b, const char *buf,
                                               apr_size_t length,
                                               apr_pool_t *pool);
apr_bucket * apr_bucket_mmap_create(apr_mmap_t *mm,
                                                 apr_off_t start,
                                                 apr_size_t length,
                                                 apr_bucket_alloc_t *list);
apr_bucket * apr_bucket_mmap_make(apr_bucket *b, apr_mmap_t *mm,
                                               apr_off_t start,
                                               apr_size_t length);
apr_bucket * apr_bucket_socket_create(apr_socket_t *thissock,
                                                   apr_bucket_alloc_t *list);
apr_bucket * apr_bucket_socket_make(apr_bucket *b,
                                                 apr_socket_t *thissock);
apr_bucket * apr_bucket_pipe_create(apr_file_t *thispipe,
                                                 apr_bucket_alloc_t *list);
apr_bucket * apr_bucket_pipe_make(apr_bucket *b,
                                               apr_file_t *thispipe);
apr_bucket * apr_bucket_file_create(apr_file_t *fd,
                                                 apr_off_t offset,
                                                 apr_size_t len,
                                                 apr_pool_t *p,
                                                 apr_bucket_alloc_t *list);
apr_bucket * apr_bucket_file_make(apr_bucket *b, apr_file_t *fd,
                                               apr_off_t offset,
                                               apr_size_t len, apr_pool_t *p);
apr_status_t apr_bucket_file_enable_mmap(apr_bucket *b,
                                                      int enabled);
apr_status_t apr_bucket_file_set_buf_size(apr_bucket *b,
                                                       apr_size_t size);
#define APR_DATE_H 
#define APR_DATE_BAD ((apr_time_t)0)
int apr_date_checkmask(const char *data, const char *mask);
apr_time_t apr_date_parse_http(const char *date);
apr_time_t apr_date_parse_rfc(const char *date);
#define APR_DBD_H 
typedef enum {
    APR_DBD_TYPE_NONE,
    APR_DBD_TYPE_TINY,
    APR_DBD_TYPE_UTINY,
    APR_DBD_TYPE_SHORT,
    APR_DBD_TYPE_USHORT,
    APR_DBD_TYPE_INT,
    APR_DBD_TYPE_UINT,
    APR_DBD_TYPE_LONG,
    APR_DBD_TYPE_ULONG,
    APR_DBD_TYPE_LONGLONG,
    APR_DBD_TYPE_ULONGLONG,
    APR_DBD_TYPE_FLOAT,
    APR_DBD_TYPE_DOUBLE,
    APR_DBD_TYPE_STRING,
    APR_DBD_TYPE_TEXT,
    APR_DBD_TYPE_TIME,
    APR_DBD_TYPE_DATE,
    APR_DBD_TYPE_DATETIME,
    APR_DBD_TYPE_TIMESTAMP,
    APR_DBD_TYPE_ZTIMESTAMP,
    APR_DBD_TYPE_BLOB,
    APR_DBD_TYPE_CLOB,
    APR_DBD_TYPE_NULL
} apr_dbd_type_e;
typedef struct apr_dbd_driver_t apr_dbd_driver_t;
typedef struct apr_dbd_t apr_dbd_t;
typedef struct apr_dbd_transaction_t apr_dbd_transaction_t;
typedef struct apr_dbd_results_t apr_dbd_results_t;
typedef struct apr_dbd_row_t apr_dbd_row_t;
typedef struct apr_dbd_prepared_t apr_dbd_prepared_t;
apr_status_t apr_dbd_init(apr_pool_t *pool);
apr_status_t apr_dbd_get_driver(apr_pool_t *pool, const char *name,
                                             const apr_dbd_driver_t **driver);
apr_status_t apr_dbd_open_ex(const apr_dbd_driver_t *driver,
                                          apr_pool_t *pool, const char *params,
                                          apr_dbd_t **handle,
                                          const char **error);
apr_status_t apr_dbd_open(const apr_dbd_driver_t *driver,
                                       apr_pool_t *pool, const char *params,
                                       apr_dbd_t **handle);
apr_status_t apr_dbd_close(const apr_dbd_driver_t *driver,
                                        apr_dbd_t *handle);
const char* apr_dbd_name(const apr_dbd_driver_t *driver);
void* apr_dbd_native_handle(const apr_dbd_driver_t *driver,
                                         apr_dbd_t *handle);
int apr_dbd_check_conn(const apr_dbd_driver_t *driver, apr_pool_t *pool,
                                    apr_dbd_t *handle);
int apr_dbd_set_dbname(const apr_dbd_driver_t *driver, apr_pool_t *pool,
                                    apr_dbd_t *handle, const char *name);
int apr_dbd_transaction_start(const apr_dbd_driver_t *driver,
                                           apr_pool_t *pool,
                                           apr_dbd_t *handle,
                                           apr_dbd_transaction_t **trans);
int apr_dbd_transaction_end(const apr_dbd_driver_t *driver,
                                         apr_pool_t *pool,
                                         apr_dbd_transaction_t *trans);
#define APR_DBD_TRANSACTION_COMMIT 0x00
#define APR_DBD_TRANSACTION_ROLLBACK 0x01
#define APR_DBD_TRANSACTION_IGNORE_ERRORS 0x02
int apr_dbd_transaction_mode_get(const apr_dbd_driver_t *driver,
                                              apr_dbd_transaction_t *trans);
int apr_dbd_transaction_mode_set(const apr_dbd_driver_t *driver,
                                              apr_dbd_transaction_t *trans,
                                              int mode);
int apr_dbd_query(const apr_dbd_driver_t *driver, apr_dbd_t *handle,
                               int *nrows, const char *statement);
int apr_dbd_select(const apr_dbd_driver_t *driver, apr_pool_t *pool,
                                apr_dbd_t *handle, apr_dbd_results_t **res,
                                const char *statement, int random);
int apr_dbd_num_cols(const apr_dbd_driver_t *driver,
                                  apr_dbd_results_t *res);
int apr_dbd_num_tuples(const apr_dbd_driver_t *driver,
                                    apr_dbd_results_t *res);
int apr_dbd_get_row(const apr_dbd_driver_t *driver, apr_pool_t *pool,
                                 apr_dbd_results_t *res, apr_dbd_row_t **row,
                                 int rownum);
const char* apr_dbd_get_entry(const apr_dbd_driver_t *driver,
                                           apr_dbd_row_t *row, int col);
const char* apr_dbd_get_name(const apr_dbd_driver_t *driver,
                                          apr_dbd_results_t *res, int col);
const char* apr_dbd_error(const apr_dbd_driver_t *driver,
                                       apr_dbd_t *handle, int errnum);
const char* apr_dbd_escape(const apr_dbd_driver_t *driver,
                                        apr_pool_t *pool, const char *string,
                                        apr_dbd_t *handle);
int apr_dbd_prepare(const apr_dbd_driver_t *driver, apr_pool_t *pool,
                                 apr_dbd_t *handle, const char *query,
                                 const char *label,
                                 apr_dbd_prepared_t **statement);
int apr_dbd_pquery(const apr_dbd_driver_t *driver, apr_pool_t *pool,
                                apr_dbd_t *handle, int *nrows,
                                apr_dbd_prepared_t *statement, int nargs,
                                const char **args);
int apr_dbd_pselect(const apr_dbd_driver_t *driver, apr_pool_t *pool,
                                 apr_dbd_t *handle, apr_dbd_results_t **res,
                                 apr_dbd_prepared_t *statement, int random,
                                 int nargs, const char **args);
int apr_dbd_pvquery(const apr_dbd_driver_t *driver,
                                        apr_pool_t *pool,
                                        apr_dbd_t *handle, int *nrows,
                                        apr_dbd_prepared_t *statement, ...);
int apr_dbd_pvselect(const apr_dbd_driver_t *driver,
                                         apr_pool_t *pool, apr_dbd_t *handle,
                                         apr_dbd_results_t **res,
                                         apr_dbd_prepared_t *statement,
                                         int random, ...);
int apr_dbd_pbquery(const apr_dbd_driver_t *driver,
                                 apr_pool_t *pool, apr_dbd_t *handle,
                                 int *nrows, apr_dbd_prepared_t *statement,
                                 const void **args);
int apr_dbd_pbselect(const apr_dbd_driver_t *driver,
                                  apr_pool_t *pool,
                                  apr_dbd_t *handle, apr_dbd_results_t **res,
                                  apr_dbd_prepared_t *statement, int random,
                                  const void **args);
int apr_dbd_pvbquery(const apr_dbd_driver_t *driver,
                                         apr_pool_t *pool,
                                         apr_dbd_t *handle, int *nrows,
                                         apr_dbd_prepared_t *statement, ...);
int apr_dbd_pvbselect(const apr_dbd_driver_t *driver,
                                          apr_pool_t *pool, apr_dbd_t *handle,
                                          apr_dbd_results_t **res,
                                          apr_dbd_prepared_t *statement,
                                          int random, ...);
apr_status_t apr_dbd_datum_get(const apr_dbd_driver_t *driver,
                                            apr_dbd_row_t *row, int col,
                                            apr_dbd_type_e type, void *data);
#define APR_DBM_H 
typedef struct apr_dbm_t apr_dbm_t;
typedef struct
{
    char *dptr;
    apr_size_t dsize;
} apr_datum_t;
#define APR_DBM_READONLY 1
#define APR_DBM_READWRITE 2
#define APR_DBM_RWCREATE 3
#define APR_DBM_RWTRUNC 4
apr_status_t apr_dbm_open_ex(apr_dbm_t **dbm, const char* type,
                                       const char *name,
                                       apr_int32_t mode, apr_fileperms_t perm,
                                       apr_pool_t *cntxt);
apr_status_t apr_dbm_open(apr_dbm_t **dbm, const char *name,
                                       apr_int32_t mode, apr_fileperms_t perm,
                                       apr_pool_t *cntxt);
void apr_dbm_close(apr_dbm_t *dbm);
apr_status_t apr_dbm_fetch(apr_dbm_t *dbm, apr_datum_t key,
                                        apr_datum_t *pvalue);
apr_status_t apr_dbm_store(apr_dbm_t *dbm, apr_datum_t key,
                                        apr_datum_t value);
apr_status_t apr_dbm_delete(apr_dbm_t *dbm, apr_datum_t key);
int apr_dbm_exists(apr_dbm_t *dbm, apr_datum_t key);
apr_status_t apr_dbm_firstkey(apr_dbm_t *dbm, apr_datum_t *pkey);
apr_status_t apr_dbm_nextkey(apr_dbm_t *dbm, apr_datum_t *pkey);
void apr_dbm_freedatum(apr_dbm_t *dbm, apr_datum_t data);
char * apr_dbm_geterror(apr_dbm_t *dbm, int *errcode,
                                     char *errbuf, apr_size_t errbufsize);
apr_status_t apr_dbm_get_usednames_ex(apr_pool_t *pool,
                                                   const char *type,
                                                   const char *pathname,
                                                   const char **used1,
                                                   const char **used2);
void apr_dbm_get_usednames(apr_pool_t *pool,
                                        const char *pathname,
                                        const char **used1,
                                        const char **used2);
#define APR_HOOKS_H 
#define APR_HOOK_INT_DCL_UD 
#define APR_HOOK_PROBE_ENTRY(ud,ns,name,args) 
#define APR_HOOK_PROBE_RETURN(ud,ns,name,rv,args) 
#define APR_HOOK_PROBE_INVOKE(ud,ns,name,src,args) 
#define APR_HOOK_PROBE_COMPLETE(ud,ns,name,src,rv,args) 
#define APR_IMPLEMENT_HOOK_GET_PROTO(ns,link,name) link##_DECLARE(apr_array_header_t *) ns##_hook_get_##name(void)
#define APR_DECLARE_EXTERNAL_HOOK(ns,link,ret,name,args) typedef ret ns##_HOOK_##name##_t args; link##_DECLARE(void) ns##_hook_##name(ns##_HOOK_##name##_t *pf, const char * const *aszPre, const char * const *aszSucc, int nOrder); link##_DECLARE(ret) ns##_run_##name args; APR_IMPLEMENT_HOOK_GET_PROTO(ns,link,name); typedef struct ns##_LINK_##name##_t { ns##_HOOK_##name##_t *pFunc; const char *szName; const char * const *aszPredecessors; const char * const *aszSuccessors; int nOrder; } ns##_LINK_##name##_t;
#define APR_HOOK_STRUCT(members) static struct { members } _hooks;
#define APR_HOOK_LINK(name) apr_array_header_t *link_##name;
#define APR_IMPLEMENT_EXTERNAL_HOOK_BASE(ns,link,name) link##_DECLARE(void) ns##_hook_##name(ns##_HOOK_##name##_t *pf,const char * const *aszPre, const char * const *aszSucc,int nOrder) { ns##_LINK_##name##_t *pHook; if(!_hooks.link_##name) { _hooks.link_##name=apr_array_make(apr_hook_global_pool,1,sizeof(ns##_LINK_##name##_t)); apr_hook_sort_register(#name,&_hooks.link_##name); } pHook=apr_array_push(_hooks.link_##name); pHook->pFunc=pf; pHook->aszPredecessors=aszPre; pHook->aszSuccessors=aszSucc; pHook->nOrder=nOrder; pHook->szName=apr_hook_debug_current; if(apr_hook_debug_enabled) apr_hook_debug_show(#name,aszPre,aszSucc); } APR_IMPLEMENT_HOOK_GET_PROTO(ns,link,name) { return _hooks.link_##name; }
#define APR_IMPLEMENT_EXTERNAL_HOOK_VOID(ns,link,name,args_decl,args_use) APR_IMPLEMENT_EXTERNAL_HOOK_BASE(ns,link,name) link##_DECLARE(void) ns##_run_##name args_decl { ns##_LINK_##name##_t *pHook; int n; APR_HOOK_INT_DCL_UD; APR_HOOK_PROBE_ENTRY(ud, ns, name, args_use); if(_hooks.link_##name) { pHook=(ns##_LINK_##name##_t *)_hooks.link_##name->elts; for(n=0 ; n < _hooks.link_##name->nelts ; ++n) { APR_HOOK_PROBE_INVOKE(ud, ns, name, (char *)pHook[n].szName, args_use); pHook[n].pFunc args_use; APR_HOOK_PROBE_COMPLETE(ud, ns, name, (char *)pHook[n].szName, 0, args_use); } } APR_HOOK_PROBE_RETURN(ud, ns, name, 0, args_use); }
#define APR_IMPLEMENT_EXTERNAL_HOOK_RUN_ALL(ns,link,ret,name,args_decl,args_use,ok,decline) APR_IMPLEMENT_EXTERNAL_HOOK_BASE(ns,link,name) link##_DECLARE(ret) ns##_run_##name args_decl { ns##_LINK_##name##_t *pHook; int n; ret rv = ok; APR_HOOK_INT_DCL_UD; APR_HOOK_PROBE_ENTRY(ud, ns, name, args_use); if(_hooks.link_##name) { pHook=(ns##_LINK_##name##_t *)_hooks.link_##name->elts; for(n=0 ; n < _hooks.link_##name->nelts ; ++n) { APR_HOOK_PROBE_INVOKE(ud, ns, name, (char *)pHook[n].szName, args_use); rv=pHook[n].pFunc args_use; APR_HOOK_PROBE_COMPLETE(ud, ns, name, (char *)pHook[n].szName, rv, args_use); if(rv != ok && rv != decline) break; rv = ok; } } APR_HOOK_PROBE_RETURN(ud, ns, name, rv, args_use); return rv; }
#define APR_IMPLEMENT_EXTERNAL_HOOK_RUN_FIRST(ns,link,ret,name,args_decl,args_use,decline) APR_IMPLEMENT_EXTERNAL_HOOK_BASE(ns,link,name) link##_DECLARE(ret) ns##_run_##name args_decl { ns##_LINK_##name##_t *pHook; int n; ret rv = decline; APR_HOOK_INT_DCL_UD; APR_HOOK_PROBE_ENTRY(ud, ns, name, args_use); if(_hooks.link_##name) { pHook=(ns##_LINK_##name##_t *)_hooks.link_##name->elts; for(n=0 ; n < _hooks.link_##name->nelts ; ++n) { APR_HOOK_PROBE_INVOKE(ud, ns, name, (char *)pHook[n].szName, args_use); rv=pHook[n].pFunc args_use; APR_HOOK_PROBE_COMPLETE(ud, ns, name, (char *)pHook[n].szName, rv, args_use); if(rv != decline) break; } } APR_HOOK_PROBE_RETURN(ud, ns, name, rv, args_use); return rv; }
#define APR_HOOK_REALLY_FIRST (-10)
#define APR_HOOK_FIRST 0
#define APR_HOOK_MIDDLE 10
#define APR_HOOK_LAST 20
#define APR_HOOK_REALLY_LAST 30
                 extern apr_pool_t *apr_hook_global_pool;
                 extern int apr_hook_debug_enabled;
                 extern const char *apr_hook_debug_current;
void apr_hook_sort_register(const char *szHookName,
                                        apr_array_header_t **aHooks);
void apr_hook_sort_all(void);
void apr_hook_debug_show(const char *szName,
                                      const char * const *aszPre,
                                      const char * const *aszSucc);
void apr_hook_deregister_all(void);
#define APU_LDAP_H 
#define APR_HAS_LDAP 1
#define APR_HAS_NETSCAPE_LDAPSDK 0
#define APR_HAS_SOLARIS_LDAPSDK 0
#define APR_HAS_NOVELL_LDAPSDK 0
#define APR_HAS_MOZILLA_LDAPSDK 0
#define APR_HAS_OPENLDAP_LDAPSDK 1
#define APR_HAS_MICROSOFT_LDAPSDK 0
#define APR_HAS_TIVOLI_LDAPSDK 0
#define APR_HAS_ZOS_LDAPSDK 0
#define APR_HAS_OTHER_LDAPSDK 0
#define APR_HAS_LDAP_SSL 1
#define APR_HAS_LDAP_URL_PARSE 0
#define LDAP_DEPRECATED 1
#define APR_HAS_LDAPSSL_CLIENT_INIT 0
#define APR_HAS_LDAPSSL_CLIENT_DEINIT 0
#define APR_HAS_LDAPSSL_ADD_TRUSTED_CERT 0
#define APR_HAS_LDAP_START_TLS_S 1
#define APR_HAS_LDAP_SSLINIT 0
#define APR_HAS_LDAPSSL_INIT 0
#define APR_HAS_LDAPSSL_INSTALL_ROUTINES 0
#define APR_LDAP_SIZELIMIT LDAP_NO_LIMIT
typedef struct apr_ldap_err_t {
    const char *reason;
    const char *msg;
    int rc;
} apr_ldap_err_t;
#define APR_LDAP_IS_SERVER_DOWN(s) ((s) == LDAP_SERVER_DOWN)
#define APU_DECLARE_LDAP(type) APU_DECLARE(type)
#define APR_LDAP_URL_H 
typedef struct apr_ldap_url_desc_t {
    struct apr_ldap_url_desc_t *lud_next;
    char *lud_scheme;
    char *lud_host;
    int lud_port;
    char *lud_dn;
    char **lud_attrs;
    int lud_scope;
    char *lud_filter;
    char **lud_exts;
    int lud_crit_exts;
} apr_ldap_url_desc_t;
#define APR_LDAP_URL_SUCCESS 0x00
#define APR_LDAP_URL_ERR_MEM 0x01
#define APR_LDAP_URL_ERR_PARAM 0x02
#define APR_LDAP_URL_ERR_BADSCHEME 0x03
#define APR_LDAP_URL_ERR_BADENCLOSURE 0x04
#define APR_LDAP_URL_ERR_BADURL 0x05
#define APR_LDAP_URL_ERR_BADHOST 0x06
#define APR_LDAP_URL_ERR_BADATTRS 0x07
#define APR_LDAP_URL_ERR_BADSCOPE 0x08
#define APR_LDAP_URL_ERR_BADFILTER 0x09
#define APR_LDAP_URL_ERR_BADEXTS 0x0a
int apr_ldap_is_ldap_url(const char *url);
int apr_ldap_is_ldaps_url(const char *url);
int apr_ldap_is_ldapi_url(const char *url);
int apr_ldap_url_parse_ext(apr_pool_t *pool,
                                        const char *url_in,
                                        apr_ldap_url_desc_t **ludpp,
                                        apr_ldap_err_t **result_err);
int apr_ldap_url_parse(apr_pool_t *pool,
                                    const char *url_in,
                                    apr_ldap_url_desc_t **ludpp,
                                    apr_ldap_err_t **result_err);
#define APR_LDAP_INIT_H 
#define APU_LDAP_INSUFFICIENT_ACCESS LDAP_INSUFFICIENT_ACCESS
#define APU_LDAP_SECURITY_ERROR LDAP_SECURITY_ERROR
int apr_ldap_ssl_init(apr_pool_t *pool,
                                        const char *cert_auth_file,
                                        int cert_file_type,
                                        apr_ldap_err_t **result_err);
int apr_ldap_ssl_deinit(void);
int apr_ldap_init(apr_pool_t *pool,
                                    LDAP **ldap,
                                    const char *hostname,
                                    int portno,
                                    int secure,
                                    apr_ldap_err_t **result_err);
int apr_ldap_info(apr_pool_t *pool,
                                    apr_ldap_err_t **result_err);
#define APR_LDAP_OPTION_H 
#define APR_LDAP_OPT_TLS 0x6fff
#define APR_LDAP_OPT_TLS_CERT 0x6ffe
#define APR_LDAP_OPT_VERIFY_CERT 0x6ffd
#define APR_LDAP_OPT_REFERRALS 0x6ffc
#define APR_LDAP_OPT_REFHOPLIMIT 0x6ffb
#define APR_LDAP_CA_TYPE_UNKNOWN 0
#define APR_LDAP_CA_TYPE_DER 1
#define APR_LDAP_CA_TYPE_BASE64 2
#define APR_LDAP_CA_TYPE_CERT7_DB 3
#define APR_LDAP_CA_TYPE_SECMOD 4
#define APR_LDAP_CERT_TYPE_UNKNOWN 5
#define APR_LDAP_CERT_TYPE_DER 6
#define APR_LDAP_CERT_TYPE_BASE64 7
#define APR_LDAP_CERT_TYPE_KEY3_DB 8
#define APR_LDAP_CERT_TYPE_NICKNAME 9
#define APR_LDAP_KEY_TYPE_UNKNOWN 10
#define APR_LDAP_KEY_TYPE_DER 11
#define APR_LDAP_KEY_TYPE_BASE64 12
#define APR_LDAP_CERT_TYPE_PFX 13
#define APR_LDAP_KEY_TYPE_PFX 14
#define APR_LDAP_CA_TYPE_CACERTDIR_BASE64 15
typedef struct apr_ldap_opt_tls_cert_t apr_ldap_opt_tls_cert_t;
struct apr_ldap_opt_tls_cert_t {
    int type;
    const char *path;
    const char *password;
};
#define APR_LDAP_NONE 0
#define APR_LDAP_SSL 1
#define APR_LDAP_STARTTLS 2
#define APR_LDAP_STOPTLS 3
int apr_ldap_get_option(apr_pool_t *pool,
                                          LDAP *ldap,
                                          int option,
                                          void *outvalue,
                                          apr_ldap_err_t **result_err);
int apr_ldap_set_option(apr_pool_t *pool,
                                          LDAP *ldap,
                                          int option,
                                          const void *invalue,
                                          apr_ldap_err_t **result_err);
#define APU_LDAP_REBIND_H 
apr_status_t apr_ldap_rebind_init(apr_pool_t *pool);
apr_status_t apr_ldap_rebind_add(apr_pool_t *pool,
                                                   LDAP *ld,
                                                   const char *bindDN,
                                                   const char *bindPW);
apr_status_t apr_ldap_rebind_remove(LDAP *ld);
#define APR_MD4_H 
#define APR_XLATE_H 
typedef struct apr_xlate_t apr_xlate_t;
apr_status_t apr_xlate_open(apr_xlate_t **convset,
                                         const char *topage,
                                         const char *frompage,
                                         apr_pool_t *pool);
#define APR_DEFAULT_CHARSET (const char *)0
#define APR_LOCALE_CHARSET (const char *)1
apr_status_t apr_xlate_sb_get(apr_xlate_t *convset, int *onoff);
apr_status_t apr_xlate_conv_buffer(apr_xlate_t *convset,
                                                const char *inbuf,
                                                apr_size_t *inbytes_left,
                                                char *outbuf,
                                                apr_size_t *outbytes_left);
apr_int32_t apr_xlate_conv_byte(apr_xlate_t *convset,
                                             unsigned char inchar);
apr_status_t apr_xlate_close(apr_xlate_t *convset);
#define APR_MD4_DIGESTSIZE 16
typedef struct apr_md4_ctx_t apr_md4_ctx_t;
struct apr_md4_ctx_t {
    apr_uint32_t state[4];
    apr_uint32_t count[2];
    unsigned char buffer[64];
    apr_xlate_t *xlate;
};
apr_status_t apr_md4_init(apr_md4_ctx_t *context);
apr_status_t apr_md4_set_xlate(apr_md4_ctx_t *context,
                                            apr_xlate_t *xlate);
apr_status_t apr_md4_update(apr_md4_ctx_t *context,
                                         const unsigned char *input,
                                         apr_size_t inputLen);
apr_status_t apr_md4_final(
                                    unsigned char digest[16],
                                    apr_md4_ctx_t *context);
apr_status_t apr_md4(unsigned char digest[16],
                                  const unsigned char *input,
                                  apr_size_t inputLen);
#define APR_MD5_H 
#define APR_MD5_DIGESTSIZE 16
typedef struct apr_md5_ctx_t apr_md5_ctx_t;
struct apr_md5_ctx_t {
    apr_uint32_t state[4];
    apr_uint32_t count[2];
    unsigned char buffer[64];
    apr_xlate_t *xlate;
};
apr_status_t apr_md5_init(apr_md5_ctx_t *context);
apr_status_t apr_md5_set_xlate(apr_md5_ctx_t *context,
                                            apr_xlate_t *xlate);
apr_status_t apr_md5_update(apr_md5_ctx_t *context,
                                         const void *input,
                                         apr_size_t inputLen);
apr_status_t apr_md5_final(unsigned char digest[16],
                                        apr_md5_ctx_t *context);
apr_status_t apr_md5(unsigned char digest[16],
                                  const void *input,
                                  apr_size_t inputLen);
apr_status_t apr_md5_encode(const char *password, const char *salt,
                                         char *result, apr_size_t nbytes);
apr_status_t apr_bcrypt_encode(const char *pw,
                                            unsigned int count,
                                            const unsigned char *salt,
                                            apr_size_t salt_len,
                                            char *out, apr_size_t out_len);
apr_status_t apr_password_validate(const char *passwd,
                                                const char *hash);
#define APR_MEMCACHE_H 
#define APR_RESLIST_H 
typedef struct apr_reslist_t apr_reslist_t;
typedef apr_status_t (*apr_reslist_constructor)(void **resource, void *params,
                                                apr_pool_t *pool);
typedef apr_status_t (*apr_reslist_destructor)(void *resource, void *params,
                                               apr_pool_t *pool);
#define APR_RESLIST_CLEANUP_DEFAULT 0
#define APR_RESLIST_CLEANUP_FIRST 1
apr_status_t apr_reslist_create(apr_reslist_t **reslist,
                                             int min, int smax, int hmax,
                                             apr_interval_time_t ttl,
                                             apr_reslist_constructor con,
                                             apr_reslist_destructor de,
                                             void *params,
                                             apr_pool_t *pool);
apr_status_t apr_reslist_destroy(apr_reslist_t *reslist);
apr_status_t apr_reslist_acquire(apr_reslist_t *reslist,
                                              void **resource);
apr_status_t apr_reslist_release(apr_reslist_t *reslist,
                                              void *resource);
void apr_reslist_timeout_set(apr_reslist_t *reslist,
                                          apr_interval_time_t timeout);
apr_uint32_t apr_reslist_acquired_count(apr_reslist_t *reslist);
apr_status_t apr_reslist_invalidate(apr_reslist_t *reslist,
                                                 void *resource);
apr_status_t apr_reslist_maintain(apr_reslist_t *reslist);
void apr_reslist_cleanup_order_set(apr_reslist_t *reslist,
                                                apr_uint32_t mode);
typedef enum
{
    APR_MC_SERVER_LIVE,
    APR_MC_SERVER_DEAD
} apr_memcache_server_status_t;
typedef struct apr_memcache_conn_t apr_memcache_conn_t;
typedef struct apr_memcache_server_t apr_memcache_server_t;
struct apr_memcache_server_t
{
    const char *host;
    apr_port_t port;
    apr_memcache_server_status_t status;
    apr_reslist_t *conns;
    apr_pool_t *p;
    apr_thread_mutex_t *lock;
    apr_time_t btime;
};
typedef apr_uint32_t (*apr_memcache_hash_func)(void *baton,
                                               const char *data,
                                               const apr_size_t data_len);
typedef struct apr_memcache_t apr_memcache_t;
typedef apr_memcache_server_t* (*apr_memcache_server_func)(void *baton,
                                                 apr_memcache_t *mc,
                                                 const apr_uint32_t hash);
struct apr_memcache_t
{
    apr_uint32_t flags;
    apr_uint16_t nalloc;
    apr_uint16_t ntotal;
    apr_memcache_server_t **live_servers;
    apr_pool_t *p;
    void *hash_baton;
    apr_memcache_hash_func hash_func;
    void *server_baton;
    apr_memcache_server_func server_func;
};
typedef struct
{
    apr_status_t status;
    const char* key;
    apr_size_t len;
    char *data;
    apr_uint16_t flags;
} apr_memcache_value_t;
apr_uint32_t apr_memcache_hash(apr_memcache_t *mc,
                                            const char *data,
                                            const apr_size_t data_len);
apr_uint32_t apr_memcache_hash_crc32(void *baton,
                                                  const char *data,
                                                  const apr_size_t data_len);
apr_uint32_t apr_memcache_hash_default(void *baton,
                                                    const char *data,
                                                    const apr_size_t data_len);
apr_memcache_server_t * apr_memcache_find_server_hash(apr_memcache_t *mc,
                                                                   const apr_uint32_t hash);
apr_memcache_server_t * apr_memcache_find_server_hash_default(void *baton,
                                                                           apr_memcache_t *mc,
                                                                           const apr_uint32_t hash);
apr_status_t apr_memcache_add_server(apr_memcache_t *mc,
                                                  apr_memcache_server_t *server);
apr_memcache_server_t * apr_memcache_find_server(apr_memcache_t *mc,
                                                              const char *host,
                                                              apr_port_t port);
apr_status_t apr_memcache_enable_server(apr_memcache_t *mc,
                                                     apr_memcache_server_t *ms);
apr_status_t apr_memcache_disable_server(apr_memcache_t *mc,
                                                      apr_memcache_server_t *ms);
apr_status_t apr_memcache_server_create(apr_pool_t *p,
                                                     const char *host,
                                                     apr_port_t port,
                                                     apr_uint32_t min,
                                                     apr_uint32_t smax,
                                                     apr_uint32_t max,
                                                     apr_uint32_t ttl,
                                                     apr_memcache_server_t **ns);
apr_status_t apr_memcache_create(apr_pool_t *p,
                                              apr_uint16_t max_servers,
                                              apr_uint32_t flags,
                                              apr_memcache_t **mc);
apr_status_t apr_memcache_getp(apr_memcache_t *mc,
                                            apr_pool_t *p,
                                            const char* key,
                                            char **baton,
                                            apr_size_t *len,
                                            apr_uint16_t *flags);
void apr_memcache_add_multget_key(apr_pool_t *data_pool,
                                               const char* key,
                                               apr_hash_t **values);
apr_status_t apr_memcache_multgetp(apr_memcache_t *mc,
                                                apr_pool_t *temp_pool,
                                                apr_pool_t *data_pool,
                                                apr_hash_t *values);
apr_status_t apr_memcache_set(apr_memcache_t *mc,
                                           const char *key,
                                           char *baton,
                                           const apr_size_t data_size,
                                           apr_uint32_t timeout,
                                           apr_uint16_t flags);
apr_status_t apr_memcache_add(apr_memcache_t *mc,
                                           const char *key,
                                           char *baton,
                                           const apr_size_t data_size,
                                           apr_uint32_t timeout,
                                           apr_uint16_t flags);
apr_status_t apr_memcache_replace(apr_memcache_t *mc,
                                               const char *key,
                                               char *baton,
                                               const apr_size_t data_size,
                                               apr_uint32_t timeout,
                                               apr_uint16_t flags);
apr_status_t apr_memcache_delete(apr_memcache_t *mc,
                                              const char *key,
                                              apr_uint32_t timeout);
apr_status_t apr_memcache_incr(apr_memcache_t *mc,
                                            const char *key,
                                            apr_int32_t n,
                                            apr_uint32_t *nv);
apr_status_t apr_memcache_decr(apr_memcache_t *mc,
                                            const char *key,
                                            apr_int32_t n,
                                            apr_uint32_t *new_value);
apr_status_t apr_memcache_version(apr_memcache_server_t *ms,
                                               apr_pool_t *p,
                                               char **baton);
typedef struct
{
    const char *version;
    apr_uint32_t pid;
    apr_uint32_t uptime;
    apr_time_t time;
    apr_uint32_t pointer_size;
    apr_time_t rusage_user;
    apr_time_t rusage_system;
    apr_uint32_t curr_items;
    apr_uint32_t total_items;
    apr_uint64_t bytes;
    apr_uint32_t curr_connections;
    apr_uint32_t total_connections;
    apr_uint32_t connection_structures;
    apr_uint32_t cmd_get;
    apr_uint32_t cmd_set;
    apr_uint32_t get_hits;
    apr_uint32_t get_misses;
    apr_uint64_t evictions;
    apr_uint64_t bytes_read;
    apr_uint64_t bytes_written;
    apr_uint32_t limit_maxbytes;
    apr_uint32_t threads;
} apr_memcache_stats_t;
apr_status_t apr_memcache_stats(apr_memcache_server_t *ms,
                                             apr_pool_t *p,
                                             apr_memcache_stats_t **stats);
#define APR_OPTIONAL_H 
#define APR_OPTIONAL_FN_TYPE(name) apr_OFN_##name##_t
#define APR_DECLARE_OPTIONAL_FN(ret,name,args) typedef ret (APR_OPTIONAL_FN_TYPE(name)) args
typedef void (apr_opt_fn_t)(void);
void apr_dynamic_fn_register(const char *szName,
                                                  apr_opt_fn_t *pfn);
#define APR_REGISTER_OPTIONAL_FN(name) do { APR_OPTIONAL_FN_TYPE(name) *apu__opt = name; apr_dynamic_fn_register(#name,(apr_opt_fn_t *)apu__opt); } while (0)
apr_opt_fn_t * apr_dynamic_fn_retrieve(const char *szName);
#define APR_RETRIEVE_OPTIONAL_FN(name) (APR_OPTIONAL_FN_TYPE(name) *)apr_dynamic_fn_retrieve(#name)
#define APR_OPTIONAL_HOOK_H 
void apr_optional_hook_add(const char *szName,void (*pfn)(void),
     const char * const *aszPre,
     const char * const *aszSucc,
     int nOrder);
#define APR_OPTIONAL_HOOK(ns,name,pfn,aszPre,aszSucc,nOrder) do { ns##_HOOK_##name##_t *apu__hook = pfn; apr_optional_hook_add(#name,(void (*)(void))apu__hook,aszPre, aszSucc, nOrder); } while (0)
apr_array_header_t * apr_optional_hook_get(const char *szName);
#define APR_IMPLEMENT_OPTIONAL_HOOK_RUN_ALL(ns,link,ret,name,args_decl,args_use,ok,decline) link##_DECLARE(ret) ns##_run_##name args_decl { ns##_LINK_##name##_t *pHook; int n; ret rv; apr_array_header_t *pHookArray=apr_optional_hook_get(#name); if(!pHookArray) return ok; pHook=(ns##_LINK_##name##_t *)pHookArray->elts; for(n=0 ; n < pHookArray->nelts ; ++n) { rv=(pHook[n].pFunc)args_use; if(rv != ok && rv != decline) return rv; } return ok; }
#define APR_QUEUE_H 
typedef struct apr_queue_t apr_queue_t;
apr_status_t apr_queue_create(apr_queue_t **queue,
                                           unsigned int queue_capacity,
                                           apr_pool_t *a);
apr_status_t apr_queue_push(apr_queue_t *queue, void *data);
apr_status_t apr_queue_pop(apr_queue_t *queue, void **data);
apr_status_t apr_queue_trypush(apr_queue_t *queue, void *data);
apr_status_t apr_queue_trypop(apr_queue_t *queue, void **data);
unsigned int apr_queue_size(apr_queue_t *queue);
apr_status_t apr_queue_interrupt_all(apr_queue_t *queue);
apr_status_t apr_queue_term(apr_queue_t *queue);
#define APR_REDIS_H 
#define RC_DEFAULT_SERVER_PORT 6379
#define RC_DEFAULT_SERVER_MIN 0
#define RC_DEFAULT_SERVER_SMAX 1
#define RC_DEFAULT_SERVER_TTL 600
typedef enum
{
    APR_RC_SERVER_LIVE,
    APR_RC_SERVER_DEAD
} apr_redis_server_status_t;
typedef struct apr_redis_conn_t apr_redis_conn_t;
typedef struct apr_redis_server_t apr_redis_server_t;
struct apr_redis_server_t
{
    const char *host;
    apr_port_t port;
    apr_redis_server_status_t status;
    apr_reslist_t *conns;
    apr_pool_t *p;
    apr_thread_mutex_t *lock;
    apr_time_t btime;
    apr_uint32_t rwto;
    struct
    {
        int major;
        int minor;
        int patch;
        char *number;
    } version;
};
typedef struct apr_redis_t apr_redis_t;
typedef apr_uint32_t (*apr_redis_hash_func)(void *baton,
                                            const char *data,
                                            const apr_size_t data_len);
typedef apr_redis_server_t* (*apr_redis_server_func)(void *baton,
                                                 apr_redis_t *rc,
                                                 const apr_uint32_t hash);
struct apr_redis_t
{
    apr_uint32_t flags;
    apr_uint16_t nalloc;
    apr_uint16_t ntotal;
    apr_redis_server_t **live_servers;
    apr_pool_t *p;
    void *hash_baton;
    apr_redis_hash_func hash_func;
    void *server_baton;
    apr_redis_server_func server_func;
};
apr_uint32_t apr_redis_hash(apr_redis_t *rc,
                                         const char *data,
                                         const apr_size_t data_len);
apr_uint32_t apr_redis_hash_crc32(void *baton,
                                               const char *data,
                                               const apr_size_t data_len);
apr_uint32_t apr_redis_hash_default(void *baton,
                                                 const char *data,
                                                 const apr_size_t data_len);
apr_redis_server_t * apr_redis_find_server_hash(apr_redis_t *rc,
                                                             const apr_uint32_t hash);
apr_redis_server_t * apr_redis_find_server_hash_default(void *baton,
                                                                      apr_redis_t *rc,
                                                                      const apr_uint32_t hash);
apr_status_t apr_redis_add_server(apr_redis_t *rc,
                                               apr_redis_server_t *server);
apr_redis_server_t * apr_redis_find_server(apr_redis_t *rc,
                                                        const char *host,
                                                        apr_port_t port);
apr_status_t apr_redis_enable_server(apr_redis_t *rc,
                                                  apr_redis_server_t *rs);
apr_status_t apr_redis_disable_server(apr_redis_t *rc,
                                                   apr_redis_server_t *rs);
apr_status_t apr_redis_server_create(apr_pool_t *p,
                                                  const char *host,
                                                  apr_port_t port,
                                                  apr_uint32_t min,
                                                  apr_uint32_t smax,
                                                  apr_uint32_t max,
                                                  apr_uint32_t ttl,
                                                  apr_uint32_t rwto,
                                                  apr_redis_server_t **ns);
apr_status_t apr_redis_create(apr_pool_t *p,
                                           apr_uint16_t max_servers,
                                           apr_uint32_t flags,
                                           apr_redis_t **rc);
apr_status_t apr_redis_getp(apr_redis_t *rc,
                                         apr_pool_t *p,
                                         const char* key,
                                         char **baton,
                                         apr_size_t *len,
                                         apr_uint16_t *flags);
apr_status_t apr_redis_set(apr_redis_t *rc,
                                        const char *key,
                                        char *baton,
                                        const apr_size_t data_size,
                                        apr_uint16_t flags);
apr_status_t apr_redis_setex(apr_redis_t *rc,
                                          const char *key,
                                          char *baton,
                                          const apr_size_t data_size,
                                          apr_uint32_t timeout,
                                          apr_uint16_t flags);
apr_status_t apr_redis_delete(apr_redis_t *rc,
                                           const char *key,
                                           apr_uint32_t timeout);
apr_status_t apr_redis_version(apr_redis_server_t *rs,
                                            apr_pool_t *p,
                                            char **baton);
apr_status_t apr_redis_info(apr_redis_server_t *rs,
                                         apr_pool_t *p,
                                         char **baton);
apr_status_t apr_redis_incr(apr_redis_t *rc,
                                         const char *key,
                                         apr_int32_t inc,
                                         apr_uint32_t *new_value);
apr_status_t apr_redis_decr(apr_redis_t *rc,
                                         const char *key,
                                         apr_int32_t inc,
                                         apr_uint32_t *new_value);
apr_status_t apr_redis_ping(apr_redis_server_t *rs);
apr_status_t apr_redis_multgetp(apr_redis_t *rc,
                                             apr_pool_t *temp_pool,
                                             apr_pool_t *data_pool,
                                             apr_hash_t *values);
typedef enum
{
    APR_RS_SERVER_MASTER,
    APR_RS_SERVER_SLAVE,
    APR_RS_SERVER_UNKNOWN
} apr_redis_server_role_t;
typedef struct
{
    apr_uint32_t major;
    apr_uint32_t minor;
    apr_uint32_t patch;
    apr_uint32_t process_id;
    apr_uint32_t uptime_in_seconds;
    apr_uint32_t arch_bits;
    apr_uint32_t connected_clients;
    apr_uint32_t blocked_clients;
    apr_uint64_t maxmemory;
    apr_uint64_t used_memory;
    apr_uint64_t total_system_memory;
    apr_uint64_t total_connections_received;
    apr_uint64_t total_commands_processed;
    apr_uint64_t rejected_connections;
    apr_uint64_t total_net_input_bytes;
    apr_uint64_t total_net_output_bytes;
    apr_uint64_t keyspace_hits;
    apr_uint64_t keyspace_misses;
    apr_redis_server_role_t role;
    apr_uint32_t connected_slaves;
    apr_uint32_t used_cpu_sys;
    apr_uint32_t used_cpu_user;
    apr_uint32_t cluster_enabled;
} apr_redis_stats_t;
apr_status_t apr_redis_stats(apr_redis_server_t *rs,
                                          apr_pool_t *p,
                                          apr_redis_stats_t **stats);
#define APR_RMM_H 
typedef struct apr_rmm_t apr_rmm_t;
typedef apr_size_t apr_rmm_off_t;
apr_status_t apr_rmm_init(apr_rmm_t **rmm, apr_anylock_t *lock,
                                       void *membuf, apr_size_t memsize,
                                       apr_pool_t *cont);
apr_status_t apr_rmm_destroy(apr_rmm_t *rmm);
apr_status_t apr_rmm_attach(apr_rmm_t **rmm, apr_anylock_t *lock,
                                         void *membuf, apr_pool_t *cont);
apr_status_t apr_rmm_detach(apr_rmm_t *rmm);
apr_rmm_off_t apr_rmm_malloc(apr_rmm_t *rmm, apr_size_t reqsize);
apr_rmm_off_t apr_rmm_realloc(apr_rmm_t *rmm, void *entity, apr_size_t reqsize);
apr_rmm_off_t apr_rmm_calloc(apr_rmm_t *rmm, apr_size_t reqsize);
apr_status_t apr_rmm_free(apr_rmm_t *rmm, apr_rmm_off_t entity);
void * apr_rmm_addr_get(apr_rmm_t *rmm, apr_rmm_off_t entity);
apr_rmm_off_t apr_rmm_offset_get(apr_rmm_t *rmm, void *entity);
apr_size_t apr_rmm_overhead_get(int n);
#define APR_SDBM_H 
typedef struct apr_sdbm_t apr_sdbm_t;
typedef struct {
    char *dptr;
    int dsize;
} apr_sdbm_datum_t;
#define APR_SDBM_DIRFEXT ".dir"
#define APR_SDBM_PAGFEXT ".pag"
#define APR_SDBM_INSERT 0
#define APR_SDBM_REPLACE 1
#define APR_SDBM_INSERTDUP 2
apr_status_t apr_sdbm_open(apr_sdbm_t **db, const char *name,
                                        apr_int32_t mode,
                                        apr_fileperms_t perms, apr_pool_t *p);
apr_status_t apr_sdbm_close(apr_sdbm_t *db);
apr_status_t apr_sdbm_lock(apr_sdbm_t *db, int type);
apr_status_t apr_sdbm_unlock(apr_sdbm_t *db);
apr_status_t apr_sdbm_fetch(apr_sdbm_t *db,
                                         apr_sdbm_datum_t *value,
                                         apr_sdbm_datum_t key);
apr_status_t apr_sdbm_store(apr_sdbm_t *db, apr_sdbm_datum_t key,
                                         apr_sdbm_datum_t value, int opt);
apr_status_t apr_sdbm_delete(apr_sdbm_t *db,
                                          const apr_sdbm_datum_t key);
apr_status_t apr_sdbm_firstkey(apr_sdbm_t *db, apr_sdbm_datum_t *key);
apr_status_t apr_sdbm_nextkey(apr_sdbm_t *db, apr_sdbm_datum_t *key);
int apr_sdbm_rdonly(apr_sdbm_t *db);
#define APR_SHA1_H 
#define APR_SHA1_DIGESTSIZE 20
#define APR_SHA1PW_ID "{SHA}"
#define APR_SHA1PW_IDLEN 5
typedef struct apr_sha1_ctx_t apr_sha1_ctx_t;
struct apr_sha1_ctx_t {
    apr_uint32_t digest[5];
    apr_uint32_t count_lo, count_hi;
    apr_uint32_t data[16];
    int local;
};
void apr_sha1_base64(const char *clear, int len, char *out);
void apr_sha1_init(apr_sha1_ctx_t *context);
void apr_sha1_update(apr_sha1_ctx_t *context, const char *input,
                                unsigned int inputLen);
void apr_sha1_update_binary(apr_sha1_ctx_t *context,
                                       const unsigned char *input,
                                       unsigned int inputLen);
void apr_sha1_final(unsigned char digest[20],
                               apr_sha1_ctx_t *context);
#define APR_SIPHASH_H 
#define APR_SIPHASH_DSIZE 8
#define APR_SIPHASH_KSIZE 16
apr_uint64_t apr_siphash(const void *src, apr_size_t len,
                              const unsigned char key[16],
                                      unsigned int c, unsigned int d);
void apr_siphash_auth(unsigned char out[8],
                                   const void *src, apr_size_t len,
                             const unsigned char key[16],
                                   unsigned int c, unsigned int d);
apr_uint64_t apr_siphash24(const void *src, apr_size_t len,
                               const unsigned char key[16]);
void apr_siphash24_auth(unsigned char out[8],
                                     const void *src, apr_size_t len,
                               const unsigned char key[16]);
apr_uint64_t apr_siphash48(const void *src, apr_size_t len,
                               const unsigned char key[16]);
void apr_siphash48_auth(unsigned char out[8],
                                     const void *src, apr_size_t len,
                               const unsigned char key[16]);
#define APR_STRMATCH_H 
typedef struct apr_strmatch_pattern apr_strmatch_pattern;
struct apr_strmatch_pattern {
    const char *(*compare)(const apr_strmatch_pattern *this_pattern,
                           const char *s, apr_size_t slen);
    const char *pattern;
    apr_size_t length;
    void *context;
};
#define apr_strmatch(pattern,s,slen) (*((pattern)->compare))((pattern), (s), (slen))
const apr_strmatch_pattern * apr_strmatch_precompile(apr_pool_t *p, const char *s, int case_sensitive);
#define APU_THREAD_POOL_H 
typedef struct apr_thread_pool apr_thread_pool_t;
#define APR_THREAD_TASK_PRIORITY_LOWEST 0
#define APR_THREAD_TASK_PRIORITY_LOW 63
#define APR_THREAD_TASK_PRIORITY_NORMAL 127
#define APR_THREAD_TASK_PRIORITY_HIGH 191
#define APR_THREAD_TASK_PRIORITY_HIGHEST 255
apr_status_t apr_thread_pool_create(apr_thread_pool_t **me,
                                                 apr_size_t init_threads,
                                                 apr_size_t max_threads,
                                                 apr_pool_t *pool);
apr_status_t apr_thread_pool_destroy(apr_thread_pool_t *me);
apr_status_t apr_thread_pool_push(apr_thread_pool_t *me,
                                               apr_thread_start_t func,
                                               void *param,
                                               apr_byte_t priority,
                                               void *owner);
apr_status_t apr_thread_pool_schedule(apr_thread_pool_t *me,
                                                   apr_thread_start_t func,
                                                   void *param,
                                                   apr_interval_time_t time,
                                                   void *owner);
apr_status_t apr_thread_pool_top(apr_thread_pool_t *me,
                                              apr_thread_start_t func,
                                              void *param,
                                              apr_byte_t priority,
                                              void *owner);
apr_status_t apr_thread_pool_tasks_cancel(apr_thread_pool_t *me,
                                                       void *owner);
apr_size_t apr_thread_pool_tasks_count(apr_thread_pool_t *me);
apr_size_t apr_thread_pool_scheduled_tasks_count(apr_thread_pool_t *me);
apr_size_t apr_thread_pool_threads_count(apr_thread_pool_t *me);
apr_size_t apr_thread_pool_busy_count(apr_thread_pool_t *me);
apr_size_t apr_thread_pool_idle_count(apr_thread_pool_t *me);
apr_size_t apr_thread_pool_idle_max_set(apr_thread_pool_t *me,
                                                     apr_size_t cnt);
apr_size_t
    apr_thread_pool_tasks_run_count(apr_thread_pool_t * me);
apr_size_t
    apr_thread_pool_tasks_high_count(apr_thread_pool_t * me);
apr_size_t
    apr_thread_pool_threads_high_count(apr_thread_pool_t * me);
apr_size_t
    apr_thread_pool_threads_idle_timeout_count(apr_thread_pool_t * me);
apr_size_t apr_thread_pool_idle_max_get(apr_thread_pool_t *me);
apr_size_t apr_thread_pool_thread_max_set(apr_thread_pool_t *me,
                                                       apr_size_t cnt);
apr_interval_time_t
    apr_thread_pool_idle_wait_set(apr_thread_pool_t * me,
                                  apr_interval_time_t timeout);
apr_interval_time_t
    apr_thread_pool_idle_wait_get(apr_thread_pool_t * me);
apr_size_t apr_thread_pool_thread_max_get(apr_thread_pool_t *me);
apr_size_t apr_thread_pool_threshold_set(apr_thread_pool_t *me,
                                                      apr_size_t val);
apr_size_t apr_thread_pool_threshold_get(apr_thread_pool_t * me);
apr_status_t apr_thread_pool_task_owner_get(apr_thread_t *thd,
                                                         void **owner);
#define APR_URI_H 
#define APR_URI_FTP_DEFAULT_PORT 21
#define APR_URI_SSH_DEFAULT_PORT 22
#define APR_URI_TELNET_DEFAULT_PORT 23
#define APR_URI_GOPHER_DEFAULT_PORT 70
#define APR_URI_HTTP_DEFAULT_PORT 80
#define APR_URI_POP_DEFAULT_PORT 110
#define APR_URI_NNTP_DEFAULT_PORT 119
#define APR_URI_IMAP_DEFAULT_PORT 143
#define APR_URI_PROSPERO_DEFAULT_PORT 191
#define APR_URI_WAIS_DEFAULT_PORT 210
#define APR_URI_LDAP_DEFAULT_PORT 389
#define APR_URI_HTTPS_DEFAULT_PORT 443
#define APR_URI_RTSP_DEFAULT_PORT 554
#define APR_URI_SNEWS_DEFAULT_PORT 563
#define APR_URI_ACAP_DEFAULT_PORT 674
#define APR_URI_NFS_DEFAULT_PORT 2049
#define APR_URI_TIP_DEFAULT_PORT 3372
#define APR_URI_SIP_DEFAULT_PORT 5060
#define APR_URI_UNP_OMITSITEPART (1U<<0)
#define APR_URI_UNP_OMITUSER (1U<<1)
#define APR_URI_UNP_OMITPASSWORD (1U<<2)
#define APR_URI_UNP_OMITUSERINFO (APR_URI_UNP_OMITUSER | APR_URI_UNP_OMITPASSWORD)
#define APR_URI_UNP_REVEALPASSWORD (1U<<3)
#define APR_URI_UNP_OMITPATHINFO (1U<<4)
#define APR_URI_UNP_OMITQUERY (1U<<5)
typedef struct apr_uri_t apr_uri_t;
struct apr_uri_t {
    char *scheme;
    char *hostinfo;
    char *user;
    char *password;
    char *hostname;
    char *port_str;
    char *path;
    char *query;
    char *fragment;
    struct hostent *hostent;
    apr_port_t port;
    unsigned is_initialized:1;
    unsigned dns_looked_up:1;
    unsigned dns_resolved:1;
};
apr_port_t apr_uri_port_of_scheme(const char *scheme_str);
char * apr_uri_unparse(apr_pool_t *p,
                                    const apr_uri_t *uptr,
                                    unsigned flags);
apr_status_t apr_uri_parse(apr_pool_t *p, const char *uri,
                                        apr_uri_t *uptr);
apr_status_t apr_uri_parse_hostinfo(apr_pool_t *p,
                                                 const char *hostinfo,
                                                 apr_uri_t *uptr);
#define APR_UUID_H 
typedef struct {
    unsigned char data[16];
} apr_uuid_t;
#define APR_UUID_FORMATTED_LENGTH 36
void apr_uuid_get(apr_uuid_t *uuid);
void apr_uuid_format(char *buffer, const apr_uuid_t *uuid);
apr_status_t apr_uuid_parse(apr_uuid_t *uuid, const char *uuid_str);
#define APR_XML_H 
typedef struct apr_text apr_text;
struct apr_text {
    const char *text;
    struct apr_text *next;
};
typedef struct apr_text_header apr_text_header;
struct apr_text_header {
    apr_text *first;
    apr_text *last;
};
void apr_text_append(apr_pool_t *p, apr_text_header *hdr,
                                  const char *text);
#define APR_XML_NS_DAV_ID 0
#define APR_XML_NS_NONE -10
#define APR_XML_NS_ERROR_BASE -100
#define APR_XML_NS_IS_ERROR(e) ((e) <= APR_XML_NS_ERROR_BASE)
typedef struct apr_xml_attr apr_xml_attr;
typedef struct apr_xml_elem apr_xml_elem;
typedef struct apr_xml_doc apr_xml_doc;
struct apr_xml_attr {
    const char *name;
    int ns;
    const char *value;
    struct apr_xml_attr *next;
};
struct apr_xml_elem {
    const char *name;
    int ns;
    const char *lang;
    apr_text_header first_cdata;
    apr_text_header following_cdata;
    struct apr_xml_elem *parent;
    struct apr_xml_elem *next;
    struct apr_xml_elem *first_child;
    struct apr_xml_attr *attr;
    struct apr_xml_elem *last_child;
    struct apr_xml_ns_scope *ns_scope;
    void *priv;
};
#define APR_XML_ELEM_IS_EMPTY(e) ((e)->first_child == NULL && (e)->first_cdata.first == NULL)
struct apr_xml_doc {
    apr_xml_elem *root;
    apr_array_header_t *namespaces;
};
typedef struct apr_xml_parser apr_xml_parser;
apr_xml_parser * apr_xml_parser_create(apr_pool_t *pool);
apr_status_t apr_xml_parse_file(apr_pool_t *p,
                                             apr_xml_parser **parser,
                                             apr_xml_doc **ppdoc,
                                             apr_file_t *xmlfd,
                                             apr_size_t buffer_length);
apr_status_t apr_xml_parser_feed(apr_xml_parser *parser,
                                              const char *data,
                                              apr_size_t len);
apr_status_t apr_xml_parser_done(apr_xml_parser *parser,
                                              apr_xml_doc **pdoc);
char * apr_xml_parser_geterror(apr_xml_parser *parser,
                                            char *errbuf,
                                            apr_size_t errbufsize);
void apr_xml_to_text(apr_pool_t *p, const apr_xml_elem *elem,
                                  int style, apr_array_header_t *namespaces,
                                  int *ns_map, const char **pbuf,
                                  apr_size_t *psize);
#define APR_XML_X2T_FULL 0
#define APR_XML_X2T_INNER 1
#define APR_XML_X2T_LANG_INNER 2
#define APR_XML_X2T_FULL_NS_LANG 3
#define APR_XML_X2T_PARSED 4
const char * apr_xml_empty_elem(apr_pool_t *p,
                                             const apr_xml_elem *elem);
const char * apr_xml_quote_string(apr_pool_t *p, const char *s,
                                               int quotes);
void apr_xml_quote_elem(apr_pool_t *p, apr_xml_elem *elem);
int apr_xml_insert_uri(apr_array_header_t *uri_array,
                                    const char *uri);
#define APR_XML_GET_URI_ITEM(ary,i) (((const char * const *)(ary)->elts)[i])

#endif
