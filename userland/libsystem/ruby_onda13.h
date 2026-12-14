/*
 * mOS libSystem — Ruby.framework (onda 13): cabeçalho interno do runtime Ruby do mOS.
 * Interpretador próprio (árvore sintática + avaliador), com o ABI do Ruby 2.6 que os headers públicos do SDK
 * expõem por macro e por função inline: o VALUE (fixnum, flonum, símbolo estático, Qnil/Qtrue/Qfalse/Qundef),
 * RBasic, RString, RArray, RObject, RData/RTypedData, RFile/rb_io_t, RRegexp, OnigEncodingType, OnigRegion e as
 * flags (tipo em T_MASK, FL_FREEZE, FL_SINGLETON, embutido de string/array, codificação nos bits 22..28).
 * Os outros layouts (classe, hash, bignum, struct, proc) são internos, como no Ruby, e só chegam por função.
 */
#pragma once
#include <stddef.h>
#include <stdint.h>
#include <stdarg.h>
#include <string.h>
#include <stdlib.h>

typedef uintptr_t VALUE;
typedef intptr_t SIGNED_VALUE;
typedef uintptr_t ID;
typedef long ssize_t_rb;

/* ----------------------------------------------------------------- constantes especiais (USE_FLONUM) */
#define Qfalse ((VALUE)0x00)
#define Qtrue ((VALUE)0x14)
#define Qnil ((VALUE)0x08)
#define Qundef ((VALUE)0x34)
#define RTEST(v) ((((VALUE)(v)) & ~Qnil) != 0)
#define NIL_P(v) ((VALUE)(v) == Qnil)
#define FIXNUM_P(v) (((VALUE)(v)) & 1)
#define FLONUM_P(v) ((((VALUE)(v)) & 3) == 2)
#define STATIC_SYM_P(v) ((((VALUE)(v)) & 0xff) == 0x0c)
#define IMMEDIATE_P(v) (((VALUE)(v)) & 7)
#define SPECIAL_CONST_P(v) (IMMEDIATE_P(v) || !RTEST(v))
#define INT2FIX(i) ((VALUE)((((VALUE)(SIGNED_VALUE)(i)) << 1) | 1))
#define FIX2LONG(v) ((long)(((SIGNED_VALUE)(v)) >> 1))
#define FIXNUM_MAX (0x7fffffffffffffffL >> 1)
#define FIXNUM_MIN (-FIXNUM_MAX - 1)
#define FIXABLE(l) ((l) <= FIXNUM_MAX && (l) >= FIXNUM_MIN)
#define LONG2FIX(l) INT2FIX(l)
#define RB_BOOL(c) ((c) ? Qtrue : Qfalse)

/* ----------------------------------------------------------------- tipos e flags */
enum {
    T_NONE = 0, T_OBJECT = 1, T_CLASS = 2, T_MODULE = 3, T_FLOAT = 4, T_STRING = 5, T_REGEXP = 6, T_ARRAY = 7,
    T_HASH = 8, T_STRUCT = 9, T_BIGNUM = 10, T_FILE = 11, T_DATA = 12, T_MATCH = 13, T_COMPLEX = 14,
    T_RATIONAL = 15, T_NIL = 0x11, T_TRUE = 0x12, T_FALSE = 0x13, T_SYMBOL = 0x14, T_FIXNUM = 0x15,
    T_UNDEF = 0x16, T_IMEMO = 0x1a, T_NODE = 0x1b, T_ICLASS = 0x1c, T_ZOMBIE = 0x1d, T_MASK = 0x1f
};
#define FL_WB_PROTECTED ((VALUE)1 << 5)
#define FL_FINALIZE ((VALUE)1 << 7)
#define FL_TAINT ((VALUE)1 << 8)
#define FL_EXIVAR ((VALUE)1 << 10)
#define FL_FREEZE ((VALUE)1 << 11)
#define FL_USHIFT 12
#define FL_USER(n) ((VALUE)1 << (FL_USHIFT + (n)))
#define FL_SINGLETON FL_USER(0)
#define RSTRING_NOEMBED FL_USER(1)
#define RSTRING_EMBED_LEN_SHIFT (FL_USHIFT + 2)
#define RSTRING_EMBED_LEN_MASK (FL_USER(2) | FL_USER(3) | FL_USER(4) | FL_USER(5) | FL_USER(6))
#define RSTRING_EMBED_LEN_MAX 23
#define RARRAY_EMBED_FLAG FL_USER(1)
#define RARRAY_EMBED_LEN_SHIFT (FL_USHIFT + 3)
#define RARRAY_EMBED_LEN_MASK (FL_USER(3) | FL_USER(4))
#define ROBJECT_EMBED FL_USER(1)
#define ENC_SHIFT (FL_USHIFT + 10)
#define ENC_MASK ((VALUE)127 << ENC_SHIFT)
#define CR_7BIT FL_USER(8)
#define CR_VALID FL_USER(9)
#define CR_MASK (CR_7BIT | CR_VALID)
#define FL_MARK FL_USER(19)          /* marca do GC (bit livre no ABI público) */
#define FL_LAMBDA FL_USER(18)
#define RCLASS_ORIGIN_FLAG FL_USER(5) /* classe com origem (prepend) */

struct RBasic { VALUE flags; VALUE klass; };
#define RBASIC(o) ((struct RBasic *)(o))
#define BUILTIN_TYPE(o) ((int)(RBASIC(o)->flags & T_MASK))
#define FL_TEST(o, f) (SPECIAL_CONST_P(o) ? 0 : (RBASIC(o)->flags & (f)))
#define OBJ_FROZEN(o) (SPECIAL_CONST_P(o) || (RBASIC(o)->flags & FL_FREEZE))

struct RString {
    struct RBasic basic;
    union {
        struct { long len; char *ptr; union { long capa; VALUE shared; } aux; } heap;
        char ary[RSTRING_EMBED_LEN_MAX + 1];
    } as;
};
#define RSTRING(o) ((struct RString *)(o))
static inline long RSTRING_LEN(VALUE s) {
    return (RBASIC(s)->flags & RSTRING_NOEMBED) ? RSTRING(s)->as.heap.len
                                                : (long)((RBASIC(s)->flags & RSTRING_EMBED_LEN_MASK) >> RSTRING_EMBED_LEN_SHIFT);
}
static inline char *RSTRING_PTR(VALUE s) {
    return (RBASIC(s)->flags & RSTRING_NOEMBED) ? RSTRING(s)->as.heap.ptr : RSTRING(s)->as.ary;
}
#define RSTRING_END(s) (RSTRING_PTR(s) + RSTRING_LEN(s))

struct RArray {
    struct RBasic basic;
    union {
        struct { long len; union { long capa; VALUE shared; } aux; VALUE *ptr; } heap;
        VALUE ary[3];
    } as;
};
#define RARRAY(o) ((struct RArray *)(o))
static inline long RARRAY_LEN(VALUE a) {
    return (RBASIC(a)->flags & RARRAY_EMBED_FLAG) ? (long)((RBASIC(a)->flags & RARRAY_EMBED_LEN_MASK) >> RARRAY_EMBED_LEN_SHIFT)
                                                  : RARRAY(a)->as.heap.len;
}
static inline VALUE *RARRAY_PTR(VALUE a) {
    return (RBASIC(a)->flags & RARRAY_EMBED_FLAG) ? RARRAY(a)->as.ary : RARRAY(a)->as.heap.ptr;
}
#define RARRAY_AREF(a, i) (RARRAY_PTR(a)[i])

struct RObject {
    struct RBasic basic;
    union { struct { uint32_t numiv; VALUE *ivptr; void *iv_index_tbl; } heap; VALUE ary[3]; } as;
};
#define ROBJECT(o) ((struct RObject *)(o))

struct RFloat { struct RBasic basic; double v; };
struct RData { struct RBasic basic; void (*dmark)(void *); void (*dfree)(void *); void *data; };
typedef struct rb_data_type_struct rb_data_type_t;
struct rb_data_type_struct {
    const char *wrap_struct_name;
    struct { void (*dmark)(void *); void (*dfree)(void *); size_t (*dsize)(const void *); void *reserved[2]; } function;
    const rb_data_type_t *parent;
    void *data;
    VALUE flags;
};
struct RTypedData { struct RBasic basic; const rb_data_type_t *type; VALUE typed_flag; void *data; };
#define RDATA(o) ((struct RData *)(o))
#define RTYPEDDATA(o) ((struct RTypedData *)(o))
#define RTYPEDDATA_P(o) (RTYPEDDATA(o)->typed_flag == 1)
#define DATA_PTR(o) (RDATA(o)->data)
#define RUBY_DEFAULT_FREE ((void (*)(void *))(intptr_t)-1)

/* internos */
typedef struct st_table st_table;
typedef struct rb_me rb_me_t;
typedef struct rclass_ext {
    st_table *m_tbl, *const_tbl, *iv_tbl, *iv_index_tbl;
    VALUE attached;       /* singleton: o objeto; iclass: o módulo */
    VALUE origin;         /* prepend: a iclass com os métodos originais */
    VALUE path;           /* nome completo (String) ou Qnil */
    VALUE (*allocator)(VALUE);
    VALUE subclasses;     /* Array (fraco) dos descendentes diretos, para Class#subclasses e o inherited */
    st_table *const_priv; /* constantes privadas */
} rclass_ext;
struct RClass { struct RBasic basic; VALUE super; rclass_ext *ext; };
#define RCLASS(o) ((struct RClass *)(o))
#define RCLASS_EXT(o) (RCLASS(o)->ext)
#define RCLASS_SUPER_RAW(o) (RCLASS(o)->super)
struct RHash { struct RBasic basic; st_table *tbl; int iter_lev; VALUE ifnone; };
#define RHASH(o) ((struct RHash *)(o))
#define FL_HASH_PROC_DEFAULT FL_USER(2)
#define FL_HASH_COMPARE_BY_ID FL_USER(3)
struct RBignum { struct RBasic basic; long len; uint32_t *d; int sign; };   /* sign: 1 positivo, 0 negativo */
#define RBIGNUM(o) ((struct RBignum *)(o))
struct RRational { struct RBasic basic; VALUE num, den; };
struct RComplex { struct RBasic basic; VALUE real, imag; };
struct RStruct { struct RBasic basic; long len; VALUE *ptr; };
#define RSTRUCT(o) ((struct RStruct *)(o))
struct re_pattern_buffer;
struct RRegexp { struct RBasic basic; struct re_pattern_buffer *ptr; VALUE src; unsigned long usecnt; };
#define RREGEXP(o) ((struct RRegexp *)(o))
struct re_registers;
struct RMatch { struct RBasic basic; VALUE str; struct re_registers *regs; VALUE regexp; };
#define RMATCH(o) ((struct RMatch *)(o))
struct RImemo { struct RBasic basic; VALUE a, b, c, d; };
#define RIMEMO(o) ((struct RImemo *)(o))
enum { IMEMO_ENV = 1, IMEMO_CREF = 2, IMEMO_TMPBUF = 3, IMEMO_IFUNC = 4 };
#define IMEMO_TYPE(o) ((int)((RBASIC(o)->flags >> FL_USHIFT) & 7))

/* ----------------------------------------------------------------- st */
typedef uintptr_t st_data_t;
typedef st_data_t st_index_t;
struct st_hash_type { int (*compare)(st_data_t, st_data_t); st_index_t (*hash)(st_data_t); };
typedef struct st_ent { st_index_t hash; st_data_t key, rec; } st_ent;
struct st_table {
    unsigned char entry_power, bin_power, size_ind;
    unsigned int rebuilds_num;
    const struct st_hash_type *type;
    st_index_t num_entries;
    st_index_t *bins;
    st_index_t entries_start, entries_bound;
    st_ent *entries;
};
enum st_retval { ST_CONTINUE, ST_STOP, ST_DELETE, ST_CHECK };
typedef int st_foreach_callback_func(st_data_t, st_data_t, st_data_t);
typedef int st_update_callback_func(st_data_t *key, st_data_t *value, st_data_t arg, int existing);
st_table *st_init_table(const struct st_hash_type *);
st_table *st_init_table_with_size(const struct st_hash_type *, st_index_t);
st_table *st_init_numtable(void);
st_table *st_init_numtable_with_size(st_index_t);
st_table *st_init_strtable(void);
st_table *st_init_strcasetable(void);
int st_lookup(st_table *, st_data_t, st_data_t *);
int st_insert(st_table *, st_data_t, st_data_t);
int st_delete(st_table *, st_data_t *, st_data_t *);
int st_foreach(st_table *, st_foreach_callback_func *, st_data_t);
int st_foreach_check(st_table *, st_foreach_callback_func *, st_data_t, st_data_t);
int st_update(st_table *, st_data_t, st_update_callback_func *, st_data_t);
void st_free_table(st_table *);
void st_clear(st_table *);
st_table *st_copy(st_table *);
int st_shift(st_table *, st_data_t *, st_data_t *);
st_index_t st_keys(st_table *, st_data_t *, st_index_t);
st_index_t st_hash(const void *, size_t, st_index_t);
st_index_t st_hash_start(st_index_t);
st_index_t st_hash_end(st_index_t);
st_index_t st_hash_uint(st_index_t, st_index_t);
void st_add_direct(st_table *, st_data_t, st_data_t);
#define ST_ENT_DELETED(e) ((e)->hash == (st_index_t)-1)
/* percurso ordenado e seguro contra inserção: devolve 0 quando acabou */
int rb13_st_next(st_table *t, st_index_t *i, st_data_t *k, st_data_t *v);

/* ----------------------------------------------------------------- codificação (OnigEncodingType) */
typedef unsigned char OnigUChar;
typedef unsigned int OnigCodePoint;
typedef unsigned int OnigCaseFoldType;
typedef unsigned int OnigCtype;
typedef struct { int byte_len, code_len; OnigCodePoint code[3]; } OnigCaseFoldCodeItem;
typedef int (*OnigApplyAllCaseFoldFunc)(OnigCodePoint from, OnigCodePoint *to, int to_len, void *arg);
typedef struct OnigEncodingTypeST {
    int (*precise_mbc_enc_len)(const OnigUChar *p, const OnigUChar *e, const struct OnigEncodingTypeST *enc);
    const char *name;
    int max_enc_len, min_enc_len;
    int (*is_mbc_newline)(const OnigUChar *p, const OnigUChar *end, const struct OnigEncodingTypeST *enc);
    OnigCodePoint (*mbc_to_code)(const OnigUChar *p, const OnigUChar *end, const struct OnigEncodingTypeST *enc);
    int (*code_to_mbclen)(OnigCodePoint code, const struct OnigEncodingTypeST *enc);
    int (*code_to_mbc)(OnigCodePoint code, OnigUChar *buf, const struct OnigEncodingTypeST *enc);
    int (*mbc_case_fold)(OnigCaseFoldType flag, const OnigUChar **pp, const OnigUChar *end, OnigUChar *to, const struct OnigEncodingTypeST *enc);
    int (*apply_all_case_fold)(OnigCaseFoldType flag, OnigApplyAllCaseFoldFunc f, void *arg, const struct OnigEncodingTypeST *enc);
    int (*get_case_fold_codes_by_str)(OnigCaseFoldType flag, const OnigUChar *p, const OnigUChar *end, OnigCaseFoldCodeItem acs[], const struct OnigEncodingTypeST *enc);
    int (*property_name_to_ctype)(const struct OnigEncodingTypeST *enc, const OnigUChar *p, const OnigUChar *end);
    int (*is_code_ctype)(OnigCodePoint code, OnigCtype ctype, const struct OnigEncodingTypeST *enc);
    int (*get_ctype_code_range)(OnigCtype ctype, OnigCodePoint *sb_out, const OnigCodePoint *ranges[], const struct OnigEncodingTypeST *enc);
    OnigUChar *(*left_adjust_char_head)(const OnigUChar *start, const OnigUChar *p, const OnigUChar *end, const struct OnigEncodingTypeST *enc);
    int (*is_allowed_reverse_match)(const OnigUChar *p, const OnigUChar *end, const struct OnigEncodingTypeST *enc);
    int (*case_map)(OnigCaseFoldType *flagP, const OnigUChar **pp, const OnigUChar *end, OnigUChar *to, OnigUChar *to_end, const struct OnigEncodingTypeST *enc);
    int ruby_encoding_index;
    unsigned int flags;
} OnigEncodingType;
typedef const OnigEncodingType *OnigEncoding;
typedef OnigEncodingType rb_encoding;
#define ONIGENC_FLAG_UNICODE 1U
#define ONIGENC_CTYPE_NEWLINE 0
#define ONIGENC_CTYPE_ALPHA 1
#define ONIGENC_CTYPE_BLANK 2
#define ONIGENC_CTYPE_CNTRL 3
#define ONIGENC_CTYPE_DIGIT 4
#define ONIGENC_CTYPE_GRAPH 5
#define ONIGENC_CTYPE_LOWER 6
#define ONIGENC_CTYPE_PRINT 7
#define ONIGENC_CTYPE_PUNCT 8
#define ONIGENC_CTYPE_SPACE 9
#define ONIGENC_CTYPE_UPPER 10
#define ONIGENC_CTYPE_XDIGIT 11
#define ONIGENC_CTYPE_WORD 12
#define ONIGENC_CTYPE_ALNUM 13
#define ONIGENC_CTYPE_ASCII 14
/* índices fixos do Ruby 2.6 */
enum { ENCI_ASCII8BIT = 0, ENCI_UTF8 = 1, ENCI_USASCII = 2, ENCI_UTF16BE = 3, ENCI_UTF16LE = 4, ENCI_UTF32BE = 5,
       ENCI_UTF32LE = 6, ENCI_UTF16 = 7, ENCI_UTF32 = 8, ENCI_UTF8MAC = 9, ENCI_EUCJP = 10, ENCI_WIN31J = 11,
       ENCI_ISO8859_1 = 12, ENCI_WIN1252 = 13, ENCI_NFIXO = 14 };
#define RB13_MAX_ENC 64
extern rb_encoding *rb13_encs[RB13_MAX_ENC];
extern int rb13_nencs;
int rb13_enc_idx_of(VALUE obj);           /* índice da codificação do objeto (string, símbolo, regexp) */
void rb13_enc_set_idx(VALUE obj, int idx);
int rb13_mbclen(const char *p, const char *e, rb_encoding *enc);   /* >= 1, sempre */
long rb13_strlen_chars(const char *p, const char *e, rb_encoding *enc);
int rb13_utf8_encode(unsigned c, char *buf);
unsigned rb13_utf8_decode(const unsigned char *p, const unsigned char *e, int *len);   /* len <= 0: inválido */

/* ----------------------------------------------------------------- io (layout de rb_io_t do 2.6) */
typedef struct rb_io_buffer_t { char *ptr; int off, len, capa; } __attribute__((packed)) rb_io_buffer_t;
typedef struct rb_econv_t rb_econv_t;
typedef struct rb_io_t {
    void *stdio_file;
    int fd, mode, pid, lineno;
    VALUE pathv;
    void (*finalize)(struct rb_io_t *, int);
    rb_io_buffer_t wbuf, rbuf;
    VALUE tied_io_for_writing;
    struct rb_io_enc_t { rb_encoding *enc, *enc2; int ecflags; VALUE ecopts; } encs;
    rb_econv_t *readconv;
    rb_io_buffer_t cbuf;
    rb_econv_t *writeconv;
    VALUE writeconv_asciicompat;
    int writeconv_initialized, writeconv_pre_ecflags;
    VALUE writeconv_pre_ecopts;
    VALUE write_lock;
} rb_io_t;
struct RFile { struct RBasic basic; rb_io_t *fptr; };
#define RFILE(o) ((struct RFile *)(o))
#define FMODE_READABLE 0x1
#define FMODE_WRITABLE 0x2
#define FMODE_READWRITE 0x3
#define FMODE_BINMODE 0x4
#define FMODE_SYNC 0x8
#define FMODE_TTY 0x10
#define FMODE_DUPLEX 0x20
#define FMODE_APPEND 0x40
#define FMODE_CREATE 0x80
#define FMODE_EXCL 0x400
#define FMODE_TRUNC 0x800
#define FMODE_TEXTMODE 0x1000

/* ----------------------------------------------------------------- libc do libSystem (sem headers do host) */
#ifdef MOS_HOST_TEST
#include <stdio.h>
#endif
int vsnprintf(char *b, size_t n, const char *fmt, va_list ap);
int snprintf(char *b, size_t n, const char *fmt, ...);
double strtod(const char *s, char **end);
long strtol(const char *s, char **e, int b);
char *strcat(char *d, const char *s);
long write(int fd, const void *b, size_t n);
long read(int fd, void *b, size_t n);
int open(const char *p, int fl, ...);
int close(int fd);
long lseek(int fd, long off, int wh);
int getpid(void);
char *getenv(const char *n);
int setenv(const char *n, const char *v, int o);
int unsetenv(const char *n);
char *getcwd(char *b, size_t n);
int *__error(void);
#define rb13_errno (*__error())
char *strerror(int e);
int access(const char *p, int m);
int isatty(int fd);
int fcntl(int fd, int cmd, ...);
int pipe(int fds[2]);
int dup(int fd);
int dup2(int a, int b);
int unlink(const char *p);
int rename(const char *a, const char *b);
int mkdir(const char *p, unsigned short m);
int rmdir(const char *p);
int chdir(const char *p);
char *realpath(const char *p, char *r);
int kill(int pid, int sig);
int waitpid(int pid, int *st, int opt);
void exit(int c);
void abort(void);
unsigned int sleep(unsigned int s);
int usleep(unsigned int us);
void qsort(void *b, size_t n, size_t sz, int (*cmp)(const void *, const void *));
void arc4random_buf(void *b, size_t n);
struct rb13_timespec { long tv_sec; long tv_nsec; };
struct rb13_timeval { long tv_sec; int tv_usec; };
int gettimeofday(struct rb13_timeval *tv, void *tz);
int nanosleep(const struct rb13_timespec *a, struct rb13_timespec *b);
int clock_gettime(int clk, struct rb13_timespec *ts);
typedef struct {
    int32_t st_dev; uint16_t st_mode, st_nlink; uint64_t st_ino; uint32_t st_uid, st_gid; int32_t st_rdev;
    struct rb13_timespec st_atimespec, st_mtimespec, st_ctimespec, st_birthtimespec;
    int64_t st_size, st_blocks; int32_t st_blksize; uint32_t st_flags, st_gen; int32_t lspare; int64_t qspare[2];
} rb13_stat_t;
int stat(const char *p, rb13_stat_t *st);
int lstat(const char *p, rb13_stat_t *st);
int fstat(int fd, rb13_stat_t *st);
typedef struct { uint64_t d_ino, d_seekoff; uint16_t d_reclen, d_namlen; uint8_t d_type; char d_name[1024]; } rb13_dirent_t;
void *opendir(const char *p);
rb13_dirent_t *readdir(void *d);
int closedir(void *d);
typedef struct { int32_t tm_sec, tm_min, tm_hour, tm_mday, tm_mon, tm_year, tm_wday, tm_yday, tm_isdst; long tm_gmtoff; char *tm_zone; } rb13_tm_t;
void *localtime_r(const long *t, rb13_tm_t *tm);
void *gmtime_r(const long *t, rb13_tm_t *tm);
long mktime(rb13_tm_t *tm);
long timegm(rb13_tm_t *tm);
int select(int n, void *r, void *w, void *e, struct rb13_timeval *tv);
int posix_spawnp(int *pid, const char *f, const void *fa, const void *at, char *const argv[], char *const envp[]);
extern char **environ;
/* pthread (tamanhos do Darwin) */
typedef void *rb13_pthread_t;
typedef struct { long sig; char opaque[56]; } rb13_mutex_t;
typedef struct { long sig; char opaque[40]; } rb13_cond_t;
int pthread_create(rb13_pthread_t *t, const void *attr, void *(*f)(void *), void *arg);
int pthread_join(rb13_pthread_t t, void **r);
int pthread_detach(rb13_pthread_t t);
rb13_pthread_t pthread_self(void);
int pthread_equal(rb13_pthread_t a, rb13_pthread_t b);
int pthread_mutex_init(rb13_mutex_t *m, const void *a);
int pthread_mutex_destroy(rb13_mutex_t *m);
int pthread_mutex_lock(rb13_mutex_t *m);
int pthread_mutex_trylock(rb13_mutex_t *m);
int pthread_mutex_unlock(rb13_mutex_t *m);
int pthread_cond_init(rb13_cond_t *c, const void *a);
int pthread_cond_destroy(rb13_cond_t *c);
int pthread_cond_wait(rb13_cond_t *c, rb13_mutex_t *m);
int pthread_cond_timedwait(rb13_cond_t *c, rb13_mutex_t *m, const struct rb13_timespec *ts);
int pthread_cond_signal(rb13_cond_t *c);
int pthread_cond_broadcast(rb13_cond_t *c);
/* saltos: o _setjmp/_longjmp do libSystem (sem máscara de sinais); 256 bytes cobrem x86_64 e arm64 */
typedef long rb13_jmpbuf[32] __attribute__((aligned(16)));
int _setjmp(void *b) __attribute__((returns_twice));
void _longjmp(void *b, int v) __attribute__((noreturn));
/* math */
double floor(double), ceil(double), fmod(double, double), pow(double, double), sqrt(double), log(double), log10(double),
    log2(double), exp(double), sin(double), cos(double), tan(double), atan(double), atan2(double, double), asin(double),
    acos(double), sinh(double), cosh(double), tanh(double), hypot(double, double), cbrt(double), frexp(double, int *),
    ldexp(double, int), modf(double, double *), round(double), trunc(double), fabs(double), erf(double), erfc(double),
    tgamma(double), lgamma(double), asinh(double), acosh(double), atanh(double), exp2(double), expm1(double), log1p(double);

/* ----------------------------------------------------------------- objetos e classes */
extern VALUE rb_cBasicObject, rb_cObject, rb_cModule, rb_cClass, rb_mKernel, rb_cNilClass, rb_cTrueClass, rb_cFalseClass,
    rb_cString, rb_cSymbol, rb_cArray, rb_cHash, rb_cInteger, rb_cFloat, rb_cNumeric, rb_cRational, rb_cComplex,
    rb_cRange, rb_cProc, rb_cMethod, rb_cUnboundMethod, rb_cRegexp, rb_cMatch, rb_cStruct, rb_cTime, rb_cIO, rb_cFile,
    rb_cDir, rb_cStat, rb_cThread, rb_cEncoding, rb_cEnumerator, rb_cRandom, rb_cBinding, rb_cData, rb_cNameErrorMesg,
    rb_mComparable, rb_mEnumerable, rb_mErrno, rb_mFileTest, rb_mGC, rb_mMath, rb_mProcess, rb_mWaitReadable,
    rb_mWaitWritable;
extern VALUE rb_eException, rb_eStandardError, rb_eSystemExit, rb_eInterrupt, rb_eSignal, rb_eFatal, rb_eArgError,
    rb_eEOFError, rb_eIndexError, rb_eStopIteration, rb_eKeyError, rb_eRangeError, rb_eIOError, rb_eRuntimeError,
    rb_eFrozenError, rb_eSecurityError, rb_eSystemCallError, rb_eThreadError, rb_eTypeError, rb_eZeroDivError,
    rb_eNotImpError, rb_eNoMemError, rb_eNoMethodError, rb_eFloatDomainError, rb_eLocalJumpError, rb_eSysStackError,
    rb_eRegexpError, rb_eEncodingError, rb_eEncCompatError, rb_eScriptError, rb_eNameError, rb_eSyntaxError,
    rb_eLoadError, rb_eMathDomainError;
extern VALUE rb_stdin, rb_stdout, rb_stderr, rb_fs, rb_output_fs, rb_rs, rb_default_rs, rb_output_rs, rb_argv0;
extern VALUE rb13_eFiberError, rb13_eClosedQueueError, rb13_cFiber, rb13_cMutex, rb13_cSet, rb13_eUncaughtThrow,
    rb13_cArithSeq, rb13_cYielder, rb13_cQueue, rb13_cCondVar, rb13_cLazy;
extern VALUE rb13_top_self;

static inline VALUE rb13_class_of(VALUE v) {
    if (!SPECIAL_CONST_P(v)) return RBASIC(v)->klass;
    if (FIXNUM_P(v)) return rb_cInteger;
    if (FLONUM_P(v)) return rb_cFloat;
    if (v == Qtrue) return rb_cTrueClass;
    if (v == Qnil) return rb_cNilClass;
    if (v == Qfalse) return rb_cFalseClass;
    if (STATIC_SYM_P(v)) return rb_cSymbol;
    return rb_cObject;
}
static inline int rb13_type(VALUE v) {
    if (FIXNUM_P(v)) return T_FIXNUM;
    if (FLONUM_P(v)) return T_FLOAT;
    if (v == Qtrue) return T_TRUE;
    if (v == Qnil) return T_NIL;
    if (v == Qfalse) return T_FALSE;
    if (v == Qundef) return T_UNDEF;
    if (STATIC_SYM_P(v)) return T_SYMBOL;
    return BUILTIN_TYPE(v);
}
#define TYPE_P(v, t) (rb13_type(v) == (t))
#define SYMBOL_P(v) (STATIC_SYM_P(v) || (!SPECIAL_CONST_P(v) && BUILTIN_TYPE(v) == T_SYMBOL))
#define STRING_P(v) (!SPECIAL_CONST_P(v) && BUILTIN_TYPE(v) == T_STRING)
#define ARRAY_P(v) (!SPECIAL_CONST_P(v) && BUILTIN_TYPE(v) == T_ARRAY)
#define HASH_P(v) (!SPECIAL_CONST_P(v) && BUILTIN_TYPE(v) == T_HASH)
#define FLOAT_P(v) (FLONUM_P(v) || (!SPECIAL_CONST_P(v) && BUILTIN_TYPE(v) == T_FLOAT))
#define BIGNUM_P(v) (!SPECIAL_CONST_P(v) && BUILTIN_TYPE(v) == T_BIGNUM)
#define INTEGER_P(v) (FIXNUM_P(v) || BIGNUM_P(v))

/* alocação e GC */
VALUE rb13_newobj(VALUE klass, VALUE flags);
void rb13_gc_mark(VALUE v);
void rb13_mark_ptr(VALUE *p, long n);
void rb13_gc_set_stack_base(void *base);
VALUE rb13_imemo_new(int type, VALUE a, VALUE b, VALUE c, VALUE d);
void *rb13_xmalloc(size_t n);
void *rb13_xcalloc(size_t n, size_t m);
void *rb13_xrealloc(void *p, size_t n);
void rb13_register_root(VALUE *p);
int rb13_is_object(VALUE v);    /* ponteiro para um slot vivo do heap */

/* símbolos e IDs */
ID rb_intern(const char *s);
ID rb_intern2(const char *s, long n);
ID rb_intern3(const char *s, long n, rb_encoding *enc);
const char *rb_id2name(ID id);
VALUE rb_id2str(ID id);
VALUE rb_id2sym(ID id);
ID rb_sym2id(VALUE sym);
ID rb_to_id(VALUE v);
VALUE rb_sym2str(VALUE sym);
long rb13_id_len(ID id);
#define ID2SYM(id) rb_id2sym(id)
#define SYM2ID(s) rb_sym2id(s)
enum { IDS_LOCAL = 0, IDS_INSTANCE = 1, IDS_GLOBAL = 3, IDS_ATTRSET = 4, IDS_CONST = 5, IDS_CLASS = 6, IDS_JUNK = 7 };
int rb13_id_scope(ID id);
ID rb_id_attrset(ID id);
extern ID rb13_id_initialize, rb13_id_to_s, rb13_id_inspect, rb13_id_call, rb13_id_each, rb13_id_eq, rb13_id_eqq,
    rb13_id_eql, rb13_id_hash, rb13_id_cmp, rb13_id_to_str, rb13_id_to_ary, rb13_id_to_a, rb13_id_to_i, rb13_id_to_int,
    rb13_id_to_f, rb13_id_to_hash, rb13_id_to_proc, rb13_id_to_sym, rb13_id_method_missing, rb13_id_respond_to,
    rb13_id_respond_to_missing, rb13_id_coerce, rb13_id_mesg, rb13_id_bt, rb13_id_cause, rb13_id_new, rb13_id_lt,
    rb13_id_gt, rb13_id_le, rb13_id_ge, rb13_id_plus, rb13_id_minus, rb13_id_mul, rb13_id_div, rb13_id_mod, rb13_id_aref,
    rb13_id_aset, rb13_id_succ, rb13_id_inherited, rb13_id_included, rb13_id_extended, rb13_id_method_added,
    rb13_id_const_missing, rb13_id_name, rb13_id_message, rb13_id_exception, rb13_id_backtrace, rb13_id_to_r,
    rb13_id_lshift, rb13_id_initialize_copy, rb13_id_status, rb13_id_errno, rb13_id_key, rb13_id_receiver,
    rb13_id_args, rb13_id_result, rb13_id_divmod, rb13_id_pow, rb13_id_uminus, rb13_id_not, rb13_id_neq, rb13_id_match,
    rb13_id_prepended, rb13_id_singleton_method_added, rb13_id_path, rb13_id_size, rb13_id_keys, rb13_id_fdiv,
    rb13_id_quo, rb13_id_and, rb13_id_or, rb13_id_xor, rb13_id_rshift, rb13_id_abs, rb13_id_zero_p, rb13_id_negative_p,
    rb13_id_floor, rb13_id_ceil, rb13_id_round, rb13_id_truncate, rb13_id_numerator, rb13_id_denominator, rb13_id_real,
    rb13_id_imag, rb13_id_freeze, rb13_id_dup, rb13_id_clone, rb13_id_write, rb13_id_puts, rb13_id_print, rb13_id_read,
    rb13_id_gets, rb13_id_flush, rb13_id_close, rb13_id_next, rb13_id_yield, rb13_id_tilde, rb13_id_lambda;

/* classes e métodos */
VALUE rb_define_class(const char *name, VALUE super);
VALUE rb_define_class_under(VALUE outer, const char *name, VALUE super);
VALUE rb_define_module(const char *name);
VALUE rb_define_module_under(VALUE outer, const char *name);
void rb_define_method(VALUE klass, const char *name, VALUE (*func)(), int argc);
void rb_define_private_method(VALUE klass, const char *name, VALUE (*func)(), int argc);
void rb_define_singleton_method(VALUE obj, const char *name, VALUE (*func)(), int argc);
void rb_define_module_function(VALUE mod, const char *name, VALUE (*func)(), int argc);
void rb_define_global_function(const char *name, VALUE (*func)(), int argc);
void rb_define_alias(VALUE klass, const char *a, const char *b);
void rb_define_const(VALUE mod, const char *name, VALUE val);
void rb_define_alloc_func(VALUE klass, VALUE (*func)(VALUE));
void rb_undef_alloc_func(VALUE klass);
void rb_undef_method(VALUE klass, const char *name);
VALUE rb_singleton_class(VALUE obj);
VALUE rb_class_real(VALUE klass);
VALUE rb_obj_class(VALUE obj);
VALUE rb_class_new(VALUE super);
VALUE rb_module_new(void);
VALUE rb_class_new_instance(int argc, const VALUE *argv, VALUE klass);
VALUE rb_obj_alloc(VALUE klass);
void rb_include_module(VALUE klass, VALUE mod);
void rb_extend_object(VALUE obj, VALUE mod);
void rb_prepend_module(VALUE klass, VALUE mod);
VALUE rb_class_name(VALUE klass);
VALUE rb_class_path(VALUE klass);
const char *rb_class2name(VALUE klass);
const char *rb_obj_classname(VALUE obj);
VALUE rb_mod_name(VALUE mod);
VALUE rb_obj_is_kind_of(VALUE obj, VALUE c);
VALUE rb_obj_is_instance_of(VALUE obj, VALUE c);
VALUE rb_class_inherited_p(VALUE a, VALUE b);
VALUE rb_class_get_superclass(VALUE klass);
VALUE rb_class_superclass(VALUE klass);
VALUE rb_mod_ancestors(VALUE mod);
VALUE rb_mod_include_p(VALUE mod, VALUE mod2);
VALUE rb13_class_boot(VALUE super, int type);
VALUE rb13_method_target(VALUE klass);   /* onde o def grava (origem, com prepend) */

enum { ME_CFUNC = 1, ME_ISEQ, ME_ATTRR, ME_ATTRW, ME_BMETHOD, ME_UNDEF, ME_NOTIMPL, ME_ZSUPER, ME_MISSING };
enum { VIS_PUBLIC = 0, VIS_PRIVATE = 1, VIS_PROTECTED = 2, VIS_MODFUNC = 3 };
struct rnode;
struct rb_me {
    int type, vis;
    ID name, orig_name;
    VALUE owner;          /* módulo ou classe que define (para super e Method#owner) */
    VALUE (*func)();
    int argc;
    struct rnode *def;    /* ISEQ: o nó do def */
    ID attr;
    VALUE proc;           /* BMETHOD */
    int basic;            /* definido na carga do runtime (rb_method_basic_definition_p) */
};
rb_me_t *rb13_method_entry(VALUE klass, ID mid, VALUE *defined_class);  /* busca na cadeia; NULL se ausente/undef */
rb_me_t *rb13_add_method(VALUE klass, ID mid, int type, int vis);
void rb13_add_cfunc(VALUE klass, ID mid, VALUE (*func)(), int argc, int vis);
VALUE rb13_iclass_module(VALUE ic);

/* chamadas */
VALUE rb_funcall(VALUE recv, ID mid, int n, ...);
VALUE rb_funcallv(VALUE recv, ID mid, int argc, const VALUE *argv);
VALUE rb_funcallv_public(VALUE recv, ID mid, int argc, const VALUE *argv);
VALUE rb_funcall_with_block(VALUE recv, ID mid, int argc, const VALUE *argv, VALUE proc);
VALUE rb_check_funcall(VALUE recv, ID mid, int argc, const VALUE *argv);
int rb_respond_to(VALUE obj, ID mid);
VALUE rb_obj_respond_to(VALUE obj, ID mid, int priv);
struct rb13_block;
VALUE rb13_call(VALUE recv, ID mid, int argc, const VALUE *argv, struct rb13_block *blk, int scope);
VALUE rb13_call_me(VALUE recv, ID mid, rb_me_t *me, VALUE defined_class, int argc, const VALUE *argv, struct rb13_block *blk);
enum { CALL_FCALL = 0, CALL_PUBLIC = 1, CALL_VCALL = 2, CALL_SUPER_SELF = 3 };

/* blocos */
typedef VALUE rb_block_call_func(VALUE yielded_arg, VALUE callback_arg, int argc, const VALUE *argv, VALUE blockarg);
enum { BLK_NODE = 1, BLK_IFUNC, BLK_PROC, BLK_SYM };
struct rb13_frame;
typedef struct rb13_block {
    int kind;
    struct rnode *node;      /* BLK_NODE: nó do bloco (parâmetros + corpo) */
    VALUE self, env, cref;   /* contexto capturado */
    struct rb13_frame *home; /* frame do método que contém o bloco (break/return); NULL se órfão */
    VALUE home_tag;          /* marca única do frame de origem, para saber se ainda está ativo */
    rb_block_call_func *func;/* BLK_IFUNC */
    VALUE data;
    VALUE proc;              /* BLK_PROC */
    ID sym;                  /* BLK_SYM */
    VALUE klass;             /* classe do método onde o bloco nasceu (super dentro do bloco) */
    ID mid;
    struct rb13_block *outer_blk;  /* yield dentro de bloco vai ao bloco do método */
    int lambda;
    VALUE break_tag;         /* alvo do break: a chamada que recebeu o bloco */
} rb13_block_t;
VALUE rb13_yield_blk(rb13_block_t *b, int argc, const VALUE *argv, VALUE blockarg, VALUE self_override, int use_self);
VALUE rb13_proc_new_from_block(rb13_block_t *b, int lambda);
rb13_block_t *rb13_proc_block(VALUE proc);
VALUE rb_block_proc(void);
VALUE rb_block_lambda(void);
int rb_block_given_p(void);
VALUE rb_yield(VALUE v);
VALUE rb_yield_values2(int argc, const VALUE *argv);
VALUE rb_block_call(VALUE obj, ID mid, int argc, const VALUE *argv, rb_block_call_func *func, VALUE data2);
VALUE rb_proc_new(rb_block_call_func *func, VALUE val);
VALUE rb_proc_call(VALUE proc, VALUE args);
VALUE rb_proc_call_with_block(VALUE proc, int argc, const VALUE *argv, VALUE passed);
VALUE rb_obj_is_proc(VALUE v);
rb13_block_t *rb13_cur_block(void);
VALUE rb13_call_with_ifunc(VALUE obj, ID mid, int argc, const VALUE *argv, rb_block_call_func *func, VALUE data);

/* frames, tags e exceções */
enum { TAG_NONE = 0, TAG_RETURN = 1, TAG_BREAK = 2, TAG_NEXT = 3, TAG_RETRY = 4, TAG_REDO = 5, TAG_RAISE = 6,
       TAG_THROW = 7, TAG_FATAL = 8 };
typedef struct rb13_tag {
    rb13_jmpbuf buf;
    struct rb13_tag *prev;
    int state;
    VALUE val;               /* valor do break/next/return/throw */
    VALUE target;            /* destino: marca do frame ou da tag do catch */
    struct rb13_frame *frame;
} rb13_tag_t;
typedef struct rb13_frame {
    struct rb13_frame *prev;
    VALUE self;
    ID mid;
    rb_me_t *me;
    VALUE klass;             /* classe onde o método foi achado (super) */
    rb13_block_t *blk;       /* bloco passado */
    VALUE env;               /* IMEMO_ENV das variáveis locais */
    VALUE cref;              /* escopo léxico (IMEMO_CREF) */
    int argc;
    const VALUE *argv;
    const char *file;
    int line;
    int flags;
    int visi;                /* visibilidade padrão do próximo def */
    VALUE tag;               /* marca única (Fixnum crescente) */
    VALUE lastline, backref; /* $_ e $~ do frame */
    rb13_block_t *cur_blk;   /* quando o frame executa um bloco: o bloco */
} rb13_frame_t;
enum { FR_CFUNC = 1, FR_METHOD = 2, FR_BLOCK = 4, FR_LAMBDA = 8, FR_TOP = 16, FR_CLASS = 32, FR_EVAL = 64 };

typedef struct rb13_thread {
    rb13_frame_t *cfp;
    rb13_tag_t *tag;
    VALUE errinfo;
    VALUE self;
    void *stack_base, *stack_saved;
    rb13_jmpbuf regs;        /* registradores salvos ao soltar o GVL (o GC varre) */
    rb13_pthread_t pth;
    int status;              /* 0 rodando, 1 dormindo, 2 terminado, 3 abortado */
    VALUE value, exc;
    st_table *locals;        /* Thread#[] */
    VALUE proc, args;
    int interrupt;           /* Thread#kill / raise pendente */
    VALUE pending_exc;
    rb13_cond_t cond;
    int wakeup;
    struct rb13_thread *next;
    int safe_level;
    int abort_on_exc, report_on_exc;
    VALUE name;
    void *fiber;             /* fibra atual */
    VALUE group;
    long recursion_depth;
    st_table *recursive;     /* rb_exec_recursive */
    rb13_block_t *passed_blk;/* rb_iterate: bloco para a próxima chamada */
    int pend_state;          /* rb_protect guardou um salto que não é exceção */
    VALUE pend_val, pend_target;
    struct rb13_thread *parent; /* fibra: a thread dona */
    long ints_tick;
    size_t stack_size;       /* tamanho da pilha nativa (0 = 8 MiB, a da thread principal) */
    int trace_running;       /* dentro de um gancho de evento: não dispara outro */
} rb13_thread_t;
extern rb13_thread_t *rb13_th;     /* thread que tem o GVL */
extern rb13_thread_t *rb13_main_th;
extern rb13_thread_t *rb13_threads;
#define CFP (rb13_th->cfp)
void rb13_push_frame(rb13_frame_t *f, VALUE self, ID mid, int flags);
void rb13_pop_frame(rb13_frame_t *f);
VALUE rb13_new_tag_id(void);

#define RB13_PUSH_TAG(t) do { (t).prev = rb13_th->tag; (t).state = 0; (t).val = Qnil; (t).target = Qnil; \
                              (t).frame = rb13_th->cfp; rb13_th->tag = &(t); } while (0)
#define RB13_EXEC_TAG(t) (_setjmp((t).buf))
#define RB13_POP_TAG(t) (rb13_th->tag = (t).prev, rb13_th->cfp = (t).frame)
void rb13_jump(int state, VALUE val, VALUE target) __attribute__((noreturn));
void rb_exc_raise(VALUE exc) __attribute__((noreturn));
void rb_raise(VALUE klass, const char *fmt, ...) __attribute__((noreturn));
void rb_jump_tag(int state) __attribute__((noreturn));
VALUE rb_protect(VALUE (*func)(VALUE), VALUE arg, int *state);
VALUE rb_ensure(VALUE (*b)(VALUE), VALUE d1, VALUE (*e)(VALUE), VALUE d2);
VALUE rb_rescue2(VALUE (*b)(VALUE), VALUE d1, VALUE (*r)(VALUE, VALUE), VALUE d2, ...);
VALUE rb_exc_new_str(VALUE klass, VALUE str);
VALUE rb_exc_new_cstr(VALUE klass, const char *s);
VALUE rb_errinfo(void);
void rb_set_errinfo(VALUE e);
VALUE rb13_make_exception(int argc, const VALUE *argv);
void rb_sys_fail(const char *msg) __attribute__((noreturn));
void rb_syserr_fail(int e, const char *msg) __attribute__((noreturn));
VALUE rb_syserr_new(int e, const char *msg);
void rb_bug(const char *fmt, ...) __attribute__((noreturn));
void rb_warn(const char *fmt, ...);
void rb_warning(const char *fmt, ...);
void rb_error_frozen_object(VALUE obj) __attribute__((noreturn));
void rb_check_frozen(VALUE obj);
#define rb13_check_frozen(o) do { if (OBJ_FROZEN(o)) rb_error_frozen_object(o); } while (0)
void rb_error_arity(int argc, int min, int max) __attribute__((noreturn));
#define rb13_check_arity(argc, mn, mx) do { if ((argc) < (mn) || ((mx) >= 0 && (argc) > (mx))) rb_error_arity(argc, mn, mx); } while (0)
VALUE rb13_backtrace_ary(int skip);
void rb_name_error(ID id, const char *fmt, ...) __attribute__((noreturn));
VALUE rb13_nomethod_error(VALUE recv, ID mid, int argc, const VALUE *argv, int priv);
void rb_iter_break(void) __attribute__((noreturn));
void rb_iter_break_value(VALUE v) __attribute__((noreturn));
VALUE rb_catch_obj(VALUE tag, rb_block_call_func *func, VALUE data);
void rb_throw_obj(VALUE tag, VALUE val) __attribute__((noreturn));
VALUE rb13_cur_self(void);

/* variáveis */
VALUE rb_ivar_get(VALUE obj, ID id);
VALUE rb_ivar_set(VALUE obj, ID id, VALUE v);
VALUE rb_ivar_defined(VALUE obj, ID id);
VALUE rb_attr_get(VALUE obj, ID id);
VALUE rb13_ivar_lookup(VALUE obj, ID id, VALUE undef);
VALUE rb_const_get(VALUE mod, ID id);
VALUE rb_const_get_at(VALUE mod, ID id);
VALUE rb_const_get_from(VALUE mod, ID id);
void rb_const_set(VALUE mod, ID id, VALUE v);
int rb_const_defined(VALUE mod, ID id);
int rb_const_defined_at(VALUE mod, ID id);
VALUE rb13_const_lookup(VALUE mod, ID id, int recurse, int exclude_object, int *found);
VALUE rb13_const_lex(VALUE cref, ID id);
VALUE rb_cvar_get(VALUE klass, ID id);
void rb_cvar_set(VALUE klass, ID id, VALUE v);
VALUE rb_cvar_defined(VALUE klass, ID id);
VALUE rb_gv_get(const char *name);
VALUE rb_gv_set(const char *name, VALUE v);
VALUE rb13_gvar_get(ID id);
VALUE rb13_gvar_set(ID id, VALUE v);
int rb13_gvar_defined(ID id);
VALUE rb_path2class(const char *path);

/* strings */
VALUE rb_str_new(const char *p, long n);
VALUE rb_str_new_cstr(const char *p);
VALUE rb_usascii_str_new(const char *p, long n);
VALUE rb_usascii_str_new_cstr(const char *p);
VALUE rb_utf8_str_new(const char *p, long n);
VALUE rb_utf8_str_new_cstr(const char *p);
VALUE rb_enc_str_new(const char *p, long n, rb_encoding *enc);
VALUE rb_str_buf_new(long capa);
VALUE rb_str_cat(VALUE s, const char *p, long n);
VALUE rb_str_cat_cstr(VALUE s, const char *p);
VALUE rb_str_append(VALUE s, VALUE t);
VALUE rb_str_buf_append(VALUE s, VALUE t);
VALUE rb_str_dup(VALUE s);
VALUE rb_str_resize(VALUE s, long n);
void rb_str_set_len(VALUE s, long n);
void rb_str_modify(VALUE s);
void rb_str_modify_expand(VALUE s, long n);
VALUE rb_str_freeze(VALUE s);
VALUE rb_str_plus(VALUE a, VALUE b);
VALUE rb_str_times(VALUE s, VALUE n);
VALUE rb_str_equal(VALUE a, VALUE b);
int rb_str_cmp(VALUE a, VALUE b);
st_index_t rb_str_hash(VALUE s);
VALUE rb_str_inspect(VALUE s);
VALUE rb_str_dump(VALUE s);
VALUE rb_str_intern(VALUE s);
VALUE rb_str_substr(VALUE s, long beg, long len);
VALUE rb_str_subseq(VALUE s, long beg, long len);
VALUE rb_str_length(VALUE s);
long rb_str_strlen(VALUE s);
VALUE rb_str_to_str(VALUE v);
VALUE rb_string_value(volatile VALUE *p);
char *rb_string_value_ptr(volatile VALUE *p);
char *rb_string_value_cstr(volatile VALUE *p);
VALUE rb_check_string_type(VALUE v);
VALUE rb_obj_as_string(VALUE v);
VALUE rb_inspect(VALUE v);
VALUE rb_sprintf(const char *fmt, ...);
VALUE rb_vsprintf(const char *fmt, va_list ap);
VALUE rb_str_catf(VALUE s, const char *fmt, ...);
VALUE rb_str_vcatf(VALUE s, const char *fmt, va_list ap);
VALUE rb_str_format(int argc, const VALUE *argv, VALUE fmt);
VALUE rb_str_split(VALUE s, const char *sep);
VALUE rb_str_concat(VALUE a, VALUE b);
VALUE rb_str_succ(VALUE s);
double rb_str_to_dbl(VALUE s, int badcheck);
double rb_cstr_to_dbl(const char *p, int badcheck);
VALUE rb_str_to_inum(VALUE s, int base, int badcheck);
VALUE rb_cstr_to_inum(const char *s, int base, int badcheck);
VALUE rb13_str_new_enc_idx(const char *p, long n, int idx);
VALUE rb13_str_new_lit(const char *p);   /* US-ASCII/UTF-8 conforme o conteúdo */
int rb13_str_asciionly(VALUE s);
rb_encoding *rb_enc_get(VALUE obj);
rb_encoding *rb_enc_from_index(int idx);
int rb_enc_to_index(rb_encoding *enc);
int rb_enc_find_index(const char *name);
rb_encoding *rb_utf8_encoding(void);
rb_encoding *rb_usascii_encoding(void);
rb_encoding *rb_ascii8bit_encoding(void);
VALUE rb_enc_from_encoding(rb_encoding *enc);
rb_encoding *rb_to_encoding(VALUE v);
VALUE rb13_str_conv(VALUE str, int from, int to, int flags, VALUE repl, int *err);  /* transcodificação */
void rb13_str_append_cp(VALUE s, unsigned cp);
VALUE rb13_sym_inspect(VALUE sym);

/* números */
VALUE rb_float_new(double d);
double rb_float_value(VALUE v);
double rb_num2dbl(VALUE v);
long rb_num2long(VALUE v);
unsigned long rb_num2ulong(VALUE v);
long long rb_num2ll(VALUE v);
long rb_num2int(VALUE v);
VALUE rb_int2inum(intptr_t n);
VALUE rb_uint2inum(uintptr_t n);
VALUE rb_ll2inum(long long n);
VALUE rb_ull2inum(unsigned long long n);
VALUE rb_int2big(intptr_t n);
VALUE rb_uint2big(uintptr_t n);
VALUE rb_dbl2big(double d);
double rb_big2dbl(VALUE b);
VALUE rb_big2str(VALUE b, int base);
VALUE rb_big_norm(VALUE b);
VALUE rb_big_plus(VALUE a, VALUE b);
VALUE rb_big_minus(VALUE a, VALUE b);
VALUE rb_big_mul(VALUE a, VALUE b);
VALUE rb_big_div(VALUE a, VALUE b);
VALUE rb_big_modulo(VALUE a, VALUE b);
VALUE rb_big_divmod(VALUE a, VALUE b);
VALUE rb_big_pow(VALUE a, VALUE b);
VALUE rb_big_cmp(VALUE a, VALUE b);
VALUE rb_big_eq(VALUE a, VALUE b);
VALUE rb13_int_plus(VALUE a, VALUE b);
VALUE rb13_int_minus(VALUE a, VALUE b);
VALUE rb13_int_mul(VALUE a, VALUE b);
VALUE rb13_int_cmp(VALUE a, VALUE b);   /* INT2FIX(-1/0/1) */
VALUE rb13_int_to_s(VALUE v, int base);
VALUE rb_Integer(VALUE v);
VALUE rb_Float(VALUE v);
VALUE rb_to_int(VALUE v);
VALUE rb_to_float(VALUE v);
VALUE rb_check_to_integer(VALUE v, const char *m);
VALUE rb_rational_new(VALUE n, VALUE d);
VALUE rb_complex_new(VALUE r, VALUE i);
VALUE rb_rational_raw(VALUE n, VALUE d);
VALUE rb_complex_raw(VALUE r, VALUE i);
void rb_num_zerodiv(void) __attribute__((noreturn));
VALUE rb13_flo_to_s(double d);
/* função, não macro: o argumento tem efeito colateral em muitos chamadores (r_long, write, rand) */
static inline VALUE rb13_long2num(long l) { return FIXABLE(l) ? LONG2FIX(l) : rb_int2big(l); }
#define LONG2NUM(l) rb13_long2num((long)(l))
#define DBL2NUM(d) rb_float_new(d)
static inline long NUM2LONG(VALUE v) { return FIXNUM_P(v) ? FIX2LONG(v) : rb_num2long(v); }
#define NUM2INT(v) ((int)rb_num2int(v))
#define NUM2DBL(v) rb_num2dbl(v)
#define INT2NUM(i) LONG2NUM((long)(i))
#define UINT2NUM(u) rb_uint2inum(u)
VALUE rb_equal(VALUE a, VALUE b);
int rb_eql(VALUE a, VALUE b);
VALUE rb_hash(VALUE obj);
int rb_cmpint(VALUE val, VALUE a, VALUE b);
void rb_cmperr(VALUE a, VALUE b) __attribute__((noreturn));
VALUE rb_num_coerce_bin(VALUE x, VALUE y, ID func);
VALUE rb_num_coerce_cmp(VALUE x, VALUE y, ID func);
VALUE rb_num_coerce_relop(VALUE x, VALUE y, ID func);
st_index_t rb13_obj_hash_val(VALUE v);
int rb13_eql_cmp(st_data_t a, st_data_t b);
extern const struct st_hash_type rb13_objhash;
extern const struct st_hash_type rb13_identhash;

/* arrays, hashes, ranges, structs */
VALUE rb_ary_new(void);
VALUE rb_ary_new_capa(long n);
VALUE rb_ary_new_from_values(long n, const VALUE *v);
VALUE rb_ary_new_from_args(long n, ...);
VALUE rb_ary_push(VALUE a, VALUE v);
VALUE rb_ary_pop(VALUE a);
VALUE rb_ary_shift(VALUE a);
VALUE rb_ary_unshift(VALUE a, VALUE v);
VALUE rb_ary_entry(VALUE a, long i);
void rb_ary_store(VALUE a, long i, VALUE v);
VALUE rb_ary_dup(VALUE a);
VALUE rb_ary_concat(VALUE a, VALUE b);
VALUE rb_ary_plus(VALUE a, VALUE b);
VALUE rb_ary_join(VALUE a, VALUE sep);
VALUE rb_ary_subseq(VALUE a, long beg, long len);
VALUE rb_ary_to_ary(VALUE v);
VALUE rb_check_array_type(VALUE v);
VALUE rb_ary_clear(VALUE a);
VALUE rb_ary_reverse(VALUE a);
VALUE rb_ary_includes(VALUE a, VALUE v);
VALUE rb_ary_delete(VALUE a, VALUE v);
VALUE rb_ary_sort_bang(VALUE a);
VALUE rb_ary_resize(VALUE a, long n);
VALUE rb_assoc_new(VALUE a, VALUE b);
VALUE rb_Array(VALUE v);
void rb13_ary_reserve(VALUE a, long n);
VALUE rb13_ary_tmp(long n, const VALUE *v);
VALUE rb_hash_new(void);
VALUE rb_hash_aref(VALUE h, VALUE k);
VALUE rb_hash_aset(VALUE h, VALUE k, VALUE v);
VALUE rb_hash_lookup(VALUE h, VALUE k);
VALUE rb_hash_lookup2(VALUE h, VALUE k, VALUE def);
VALUE rb_hash_delete(VALUE h, VALUE k);
VALUE rb_hash_dup(VALUE h);
VALUE rb_hash_clear(VALUE h);
VALUE rb_hash_size(VALUE h);
size_t rb_hash_size_num(VALUE h);
void rb_hash_foreach(VALUE h, int (*func)(VALUE, VALUE, VALUE), VALUE arg);
VALUE rb_check_hash_type(VALUE v);
VALUE rb13_hash_keys(VALUE h);
VALUE rb_range_new(VALUE b, VALUE e, int excl);
int rb_range_values(VALUE r, VALUE *b, VALUE *e, int *excl);
VALUE rb_range_beg_len(VALUE r, long *begp, long *lenp, long len, int err);
VALUE rb_struct_aref(VALUE s, VALUE i);
VALUE rb_struct_aset(VALUE s, VALUE i, VALUE v);
VALUE rb13_struct_alloc_len(VALUE klass, long n);
VALUE rb_obj_freeze(VALUE o);
VALUE rb_obj_dup(VALUE o);
VALUE rb_obj_clone(VALUE o);
VALUE rb_any_to_s(VALUE o);
VALUE rb_obj_id(VALUE o);
VALUE rb_obj_instance_variables(VALUE o);
void rb_obj_call_init(VALUE obj, int argc, const VALUE *argv);
VALUE rb_convert_type(VALUE v, int t, const char *tname, const char *method);
VALUE rb_check_convert_type(VALUE v, int t, const char *tname, const char *method);
void rb_check_type(VALUE v, int t);
VALUE rb_String(VALUE v);
VALUE rb13_cmp(VALUE a, VALUE b);     /* <=> genérico com erro */
VALUE rb13_enumeratorize(VALUE obj, ID meth, int argc, const VALUE *argv);
#define RETURN_ENUMERATOR(obj, argc, argv) do { if (!rb_block_given_p()) \
        return rb13_enumeratorize((obj), rb13_th->cfp->mid, (argc), (argv)); } while (0)

/* regexp (ruby_onda13_re.c) */
VALUE rb_reg_new_str(VALUE s, int opts);
VALUE rb_reg_new(const char *s, long n, int opts);
long rb_reg_search(VALUE re, VALUE str, long pos, int reverse);
VALUE rb_reg_nth_match(int n, VALUE match);
VALUE rb_reg_last_match(VALUE match);
VALUE rb_backref_get(void);
void rb_backref_set(VALUE v);
VALUE rb_lastline_get(void);
void rb_lastline_set(VALUE v);
VALUE rb_reg_quote(VALUE s);
VALUE rb13_reg_match_at(VALUE re, VALUE str, long pos, int set_backref);   /* MatchData ou Qnil */
long rb13_match_beg(VALUE m, int n);
long rb13_match_end(VALUE m, int n);
VALUE rb13_reg_regsub(VALUE repl, VALUE src, VALUE match);
void rb13_init_regexp(void);

/* eval (ruby_onda13_eval.c / parse.c) */
struct rnode *rb13_parse(const char *src, long len, const char *file, int line, VALUE *err);
VALUE rb13_eval_node(struct rnode *n, VALUE self, VALUE cref, VALUE env);
VALUE rb_eval_string(const char *s);
VALUE rb13_eval_str_in(VALUE src, VALUE self, VALUE cref_klass, const char *file, int line, VALUE binding_env, int under);
VALUE rb13_call_iseq(VALUE self, rb_me_t *me, VALUE defined_class, int argc, const VALUE *argv, rb13_block_t *blk);
VALUE rb13_cref_new(VALUE klass, VALUE next);
VALUE rb13_cref_klass(VALUE cref);
VALUE rb13_env_new(int n, VALUE up);
long rb13_node_arity(struct rnode *params, int *req, int *opt, int *rest, int *post, int *kw);
void rb13_init_eval(void);
VALUE rb13_binding_new(void);
const char *rb13_cur_file(void);
int rb13_cur_line(void);
extern const char *rb13_script_name;
VALUE rb13_load_file(const char *path, int wrap);
extern VALUE rb13_loaded_features, rb13_load_path;

/* inicialização das partes */
void rb13_init_core(void);
void rb13_init_numeric(void);
void rb13_init_string(void);
void rb13_init_array(void);
void rb13_init_hash(void);
void rb13_init_range_struct(void);
void rb13_init_io(void);
void rb13_init_time_proc(void);
void rb13_init_thread(void);
void rb13_init_enum(void);
void rb13_init_misc(void);
int rb13_ready(void);
void rb13_ensure_init(void);

/* utilidades */
char *rb13_strdup(const char *s);
VALUE rb13_ary_of(int n, ...);
void rb13_io_write_fd(int fd, const char *p, long n);
VALUE rb13_io_write(VALUE io, VALUE str);
VALUE rb13_obj_to_s_call(VALUE v);
#define RB13_STR(lit) rb_usascii_str_new(lit, (long)sizeof(lit) - 1)
#define CSTR(v) RSTRING_PTR(v)
VALUE rb13_str_cstr(VALUE s);   /* garante o NUL no fim, devolve s */
VALUE rb13_typeerr(VALUE v, const char *want) __attribute__((noreturn));
int rb13_obj_equal(VALUE a, VALUE b);
void rb13_gvl_release(void);
void rb13_gvl_acquire(void);
VALUE rb13_proc_call_args(VALUE proc, int argc, const VALUE *argv, rb13_block_t *blk);
VALUE rb13_sym_to_proc(ID mid);
VALUE rb13_method_new(VALUE recv, ID mid, int unbound);
VALUE rb_obj_method(VALUE obj, VALUE name);
long rb13_hash_iter_begin(VALUE h);
void rb13_hash_iter_end(VALUE h);
VALUE rb13_str_from_fmt(const char *fmt, ...);
VALUE rb13_exc_new_fmt(VALUE klass, const char *fmt, ...);
VALUE rb13_ary_sort(VALUE a, rb13_block_t *blk);
VALUE rb13_flo_from_str_check(VALUE s);

/* declarações cruzadas entre as partes */
#define alloca(n) __builtin_alloca(n)
#ifndef PRIdPTR
#define PRIdPTR "ld"
#endif
void rb_gc_register_mark_object(VALUE obj);
void rb_gc_register_address(VALUE *addr);
void rb_gc_mark(VALUE v);
void rb_gc_mark_maybe(VALUE v);
void rb_mark_tbl(st_table *t);
void rb_mark_hash(st_table *t);
int ruby_stack_check(void);
void *ruby_xmalloc(size_t n);
void *ruby_xmalloc2(size_t n, size_t m);
void *ruby_xcalloc(size_t n, size_t m);
void *ruby_xrealloc(void *p, size_t n);
void *ruby_xrealloc2(void *p, size_t n, size_t m);
void ruby_xfree(void *p);
VALUE rb_data_object_wrap(VALUE klass, void *ptr, void (*mark)(void *), void (*free)(void *));
VALUE rb_data_typed_object_wrap(VALUE klass, void *ptr, const rb_data_type_t *type);
int rb_typeddata_is_kind_of(VALUE obj, const rb_data_type_t *type);
void *rb_check_typeddata(VALUE obj, const rb_data_type_t *type);
VALUE rb_obj_hide(VALUE obj);
VALUE rb_obj_reveal(VALUE obj, VALUE klass);
void rb13_mark_vm_roots(void);
void rb13_vm_boot(void *stack_base);
void rb13_vm_set_ready(int r);
void rb13_error_print(VALUE exc);
VALUE rb13_exc_full_message(VALUE exc);
VALUE rb_exc_new(VALUE klass, const char *p, long n);
VALUE rb_class_path_cached(VALUE klass);
void rb_set_class_path_string(VALUE klass, VALUE under, VALUE name);
void rb_name_error_str(VALUE str, const char *fmt, ...) __attribute__((noreturn));
void rb_error_frozen(const char *what) __attribute__((noreturn));
VALUE rb_eval_string_protect(const char *s, int *state);
VALUE rb_ary_delete_at(VALUE a, long pos);
VALUE rb_ary_cat(VALUE a, const VALUE *p, long n);
VALUE rb_hash_new_with_size(long n);
VALUE *rb_ruby_verbose_ptr(void);
VALUE *rb_ruby_debug_ptr(void);
ID rb_check_id(volatile VALUE *namep);
VALUE rb_f_require(VALUE self, VALUE fname);
int rb_obj_respond_to_p(VALUE obj, ID id, int priv);
VALUE rb_exc_new_cstr(VALUE klass, const char *s);
void rb13_proc_set_method(VALUE proc, VALUE m);
VALUE rb13_proc_method(VALUE proc);
int rb13_proc_lambda(VALUE proc);
extern const rb_data_type_t rb13_proc_type;
rb_me_t *rb13_super_entry(VALUE klass, VALUE defc, ID mid, VALUE *out_defc);
VALUE rb13_eval_yield(rb13_block_t *b, int argc, const VALUE *argv, VALUE blockarg, VALUE self, int use_self, int lambda);
VALUE rb13_eval_bmethod(VALUE self, rb_me_t *me, ID mid, VALUE defc, int argc, const VALUE *argv, rb13_block_t *blk);
void rb13_exec_event_hooks(uint32_t ev, VALUE self, ID mid, VALUE klass, VALUE data);
extern uint32_t rb13_event_mask;
long rb13_match_nregs(VALUE m);
VALUE rb13_singleton_attached(VALUE klass);
void rb13_private_constant(VALUE mod, ID id);
int rb13_catch_active(VALUE t);
void rb13_copy_ivars(VALUE dst, VALUE src);
void rb13_thread_register(rb13_thread_t *t);
void rb13_thread_unregister(rb13_thread_t *t);
void rb13_gvl_acquire_as(rb13_thread_t *me);
void rb13_gvl_handoff(rb13_thread_t *to);
int rb13_gvl_waiters(void);
void rb13_gvl_yield(void);
void rb13_vm_atfork(void);
void rb13_check_ints(void);
void rb13_gc_mark_thread(rb13_thread_t *t);
VALUE rb13_binding_for_frame(rb13_frame_t *f);
void *rb_thread_call_without_gvl(void *(*func)(void *), void *data1, void (*ubf)(void *), void *data2);
VALUE rb_ary_tmp_new(long n);
VALUE rb_str_buf_cat(VALUE s, const char *p, long n);
VALUE rb_obj_init_copy(VALUE a, VALUE b);
VALUE rb_mod_module_eval(int argc, const VALUE *argv, VALUE mod);
VALUE rb_obj_instance_eval(int argc, const VALUE *argv, VALUE self);
VALUE rb_f_sprintf(int argc, const VALUE *argv);
VALUE rb_io_puts(int argc, const VALUE *argv, VALUE out);
VALUE rb_io_print(int argc, const VALUE *argv, VALUE out);
VALUE rb_io_write(VALUE io, VALUE str);
int rb13_enc_ascii_compat(int idx);
void rb_define_global_const(const char *name, VALUE val);
void rb_attr(VALUE klass, ID id, int read, int write, int ex);
VALUE rb_const_remove(VALUE mod, ID id);
VALUE (*rb_get_alloc_func(VALUE klass))(VALUE);
void rb_ivar_foreach(VALUE obj, int (*func)(), st_data_t arg);
size_t rb_ivar_count(VALUE obj);
int rb_is_const_id(ID id);
int rb_is_instance_id(ID id);
int rb_is_class_id(ID id);
int rb_is_local_id(ID id);
VALUE rb_to_symbol(VALUE v);
void rb13_proc_set_lambda(VALUE proc, int l);
VALUE rb_mod_module_exec(int argc, const VALUE *argv, VALUE mod);
VALUE rb13_node_location(struct rnode *n);
VALUE rb13_node_parameters(struct rnode *n, int lambda);
VALUE rb_exec_recursive(VALUE (*func)(VALUE, VALUE, int), VALUE obj, VALUE arg);
VALUE rb_exec_recursive_paired(VALUE (*func)(VALUE, VALUE, int), VALUE obj, VALUE paired, VALUE arg);
ID rb_frame_this_func(void);
void rb_freeze_singleton_class(VALUE x);
VALUE rb_mod_included_modules(VALUE mod);
void rb_copy_generic_ivar(VALUE clone, VALUE obj);
void rb_clear_method_cache_by_class(VALUE klass);
VALUE rb_obj_is_method(VALUE v);
VALUE rb_method_call_with_block(int argc, const VALUE *argv, VALUE method, VALUE passed);
VALUE rb_class_inherited(VALUE super, VALUE klass);
void rb_check_inheritable(VALUE super);
VALUE rb_cstr2inum(const char *s, int base);
int rb_safe_level(void);
VALUE rb_obj_tainted(VALUE o);
VALUE rb_obj_taint(VALUE o);
void rb_compile_warn(const char *file, int line, const char *fmt, ...);
void rb_alias(VALUE klass, ID alias, ID orig);
void rb_remove_method_id(VALUE klass, ID mid);
void rb_undef(VALUE klass, ID mid);
VALUE rb_mod_constants(int argc, const VALUE *argv, VALUE mod);
VALUE rb_mod_remove_const(VALUE mod, VALUE name);
VALUE rb_mod_const_missing(VALUE mod, VALUE name);
VALUE rb_mod_class_variables(int argc, const VALUE *argv, VALUE mod);
VALUE rb_mod_remove_cvar(VALUE mod, VALUE name);
VALUE rb_obj_remove_instance_variable(VALUE obj, VALUE name);
void rb13_init_encoding(void);
VALUE rb_str_replace(VALUE s, VALUE t);
VALUE rb_enc_str_new_cstr(const char *p, rb_encoding *enc);
int rb_enc_str_coderange(VALUE s);
rb_encoding *rb_enc_check(VALUE a, VALUE b);
rb_encoding *rb_enc_compatible(VALUE a, VALUE b);
VALUE rb_enc_associate_index(VALUE o, int idx);
VALUE rb_enc_associate(VALUE o, rb_encoding *enc);
int rb_enc_get_index(VALUE o);
rb_encoding *rb_default_external_encoding(void);
rb_encoding *rb_default_internal_encoding(void);
rb_encoding *rb_locale_encoding(void);
rb_encoding *rb_filesystem_encoding(void);
rb_encoding *rb_enc_find(const char *name);
int rb_enc_codelen(int c, rb_encoding *enc);
unsigned int rb_enc_codepoint_len(const char *p, const char *e, int *len_p, rb_encoding *enc);
int rb_enc_precise_mbclen(const char *p, const char *e, rb_encoding *enc);
int rb_enc_ascget(const char *p, const char *e, int *len, rb_encoding *enc);
char *rb_enc_nth(const char *p, const char *e, long nth, rb_encoding *enc);
VALUE rb_enc_uint_chr(unsigned int code, rb_encoding *enc);
int rb_to_encoding_index(VALUE v);
VALUE rb_str_encode(VALUE str, VALUE to, int ecflags, VALUE ecopts);
VALUE rb_str_conv_enc(VALUE str, rb_encoding *from, rb_encoding *to);
int rb_econv_prepare_opts(VALUE opthash, VALUE *ecopts);
int rb_econv_prepare_options(VALUE opthash, VALUE *ecopts, int ecflags);
void rb_must_asciicompat(VALUE s);
int rb_enc_dummy_p(rb_encoding *enc);
int rb_enc_unicode_p(rb_encoding *enc);
int onigenc_ascii_only_case_map(OnigCaseFoldType *flagP, const OnigUChar **pp, const OnigUChar *end, OnigUChar *to, OnigUChar *to_end, const OnigEncodingType *enc);
extern OnigEncodingType OnigEncodingASCII, OnigEncodingUTF_8;
#define ENC_CODERANGE_7BIT ((int)CR_7BIT)
#define ENC_CODERANGE_VALID ((int)CR_VALID)
#define ENC_CODERANGE_BROKEN ((int)(CR_7BIT | CR_VALID))
int rb_enc_symname2_p(const char *p, long n, rb_encoding *enc);
VALUE rb_obj_encoding(VALUE o);
VALUE rb_sym_to_s(VALUE sym);
VALUE rb_sym_all_symbols(void);
void rb_define_hooked_variable(const char *name, VALUE *var, VALUE (*getter)(), void (*setter)());
typedef struct { VALUE begin, end, step; int exclude_end; } rb_arithmetic_sequence_components_t;
int rb_arithmetic_sequence_extract(VALUE obj, rb_arithmetic_sequence_components_t *c);
int rb_uv_to_utf8(char buf[6], unsigned long uv);
unsigned long ruby_scan_hex(const char *s, size_t len, size_t *retlen);
unsigned long ruby_scan_oct(const char *s, size_t len, size_t *retlen);
VALUE rb_funcall_passing_block(VALUE recv, ID mid, int argc, const VALUE *argv);
unsigned long rb_random_ulong_limited(VALUE obj, unsigned long limit);
VALUE rb_exec_recursive(VALUE (*func)(VALUE, VALUE, int), VALUE obj, VALUE arg);
VALUE rb_exec_recursive_paired(VALUE (*func)(VALUE, VALUE, int), VALUE obj, VALUE paired, VALUE arg);
int rb_method_basic_definition_p(VALUE klass, ID id);
VALUE rb_dbl_cmp(double a, double b);
VALUE rb13_str_unpack(VALUE s, VALUE fmt, int single);
VALUE rb_fiber_new(rb_block_call_func *func, VALUE obj);
VALUE rb_fiber_resume(VALUE fib, int argc, const VALUE *argv);
VALUE rb_fiber_yield(int argc, const VALUE *argv);
VALUE rb_fiber_alive_p(VALUE fib);
VALUE rb_fiber_current(void);
VALUE rb_ary_cat(VALUE a, const VALUE *v, long k);
VALUE rb_ary_tmp_new(long n);
VALUE rb_ary_delete_at(VALUE a, long pos);
VALUE rb_ary_each(VALUE a);
VALUE rb_ary_cmp(VALUE a, VALUE b);
VALUE rb_ary_sort(VALUE a);
VALUE rb_ary_to_s(VALUE a);
VALUE rb_ary_replace(VALUE a, VALUE b);
VALUE rb_ary_aref(int argc, const VALUE *argv, VALUE a);
VALUE rb_get_values_at(VALUE obj, long olen, int argc, const VALUE *argv, VALUE (*func)(VALUE, long));
VALUE rb_yield_values(int n, ...);
VALUE rb_obj_freeze(VALUE o);
#ifndef PRIsVALUE
#define PRIsVALUE "li\v"
#endif
typedef VALUE (*rb_alloc_func_t)(VALUE);
VALUE rb_str_new_frozen(VALUE s);
VALUE rb_obj_frozen_p(VALUE o);
VALUE rb_proc_lambda_p(VALUE proc);
int rb_proc_arity(VALUE proc);
VALUE rb_call_super(int argc, const VALUE *argv);
void rb_define_method_id(VALUE klass, ID mid, VALUE (*func)(), int argc);
VALUE rb_define_class_id_under(VALUE outer, ID id, VALUE super);
VALUE rb_mod_module_exec(int argc, const VALUE *argv, VALUE mod);
VALUE rb_hash_fetch(VALUE h, VALUE k);
VALUE rb_struct_members(VALUE s);
VALUE rb_struct_s_members(VALUE klass);
VALUE rb_struct_getmember(VALUE s, ID id);
VALUE rb_struct_define(const char *name, ...);
VALUE rb_struct_new(VALUE klass, ...);
VALUE rb_struct_alloc(VALUE klass, VALUE values);
VALUE rb_struct_size(VALUE s);
VALUE rb_hash_update_by(VALUE h1, VALUE h2, VALUE (*func)(VALUE, VALUE, VALUE));
VALUE rb_hash_delete_if(VALUE h);
VALUE rb_hash_freeze(VALUE h);
VALUE rb13_enumerable_module(void);
VALUE rb_enum_values_pack(int argc, const VALUE *argv);
VALUE rb_enumeratorize(VALUE obj, VALUE meth, int argc, const VALUE *argv);
VALUE rb_to_symbol(VALUE v);
VALUE rb_class_path(VALUE klass);
VALUE rb_dbl2big(double d);
