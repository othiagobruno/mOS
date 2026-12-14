/*
 * mOS libSystem — Tcl.framework (Tcl 8.5 do macOS, tcl.h / tclDecls.h), parte 1 (onda 6): a biblioteca de apoio do
 * Tcl, que extensões e programas em C usam sem passar pelo interpretador. Código original do mOS (MIT).
 *   - memória (Tcl_Alloc, ckalloc com arquivo/linha), Tcl_Panic, Tcl_Preserve / Tcl_Release / Tcl_EventuallyFree;
 *   - Tcl_DString; UTF-8 do Tcl (Tcl_UniChar de 16 bits, TCL_UTF_MAX 3, NUL como C0 80), Tcl_UtfBackslash, casamento
 *     glob (Tcl_StringMatch), classes e caixa de caractere;
 *   - listas em texto (Tcl_SplitList, Tcl_Merge, Tcl_ScanElement / Tcl_ConvertElement, Tcl_Concat);
 *   - tabelas hash com o layout de tcl.h (as macros Tcl_FindHashEntry / Tcl_CreateHashEntry chamam findProc e
 *     createProc da própria tabela): chaves string, uma palavra, vetor de inteiros e tipos próprios;
 *   - Tcl_Obj com os tipos "int", "double", "list", "bytearray" e "string" (Unicode), contagem de referências e
 *     TclFreeObj (a macro Tcl_DecrRefCount chama ela), Tcl_RegisterObjType / Tcl_ConvertToType;
 *   - conversões (Tcl_GetInt, Tcl_GetDouble, Tcl_GetBoolean, Tcl_PrintDouble), Tcl_GetIndexFromObj;
 *   - mutex, condição, dados por thread e threads (pthread), tempo, errno / sinais, ambiente, caminhos, saída.
 * O interpretador (Tcl_CreateInterp, Tcl_Eval, variáveis, comandos, canais) está nos arquivos tcl_onda12_*.c. As
 * rotinas daqui que recebem um interp aceitam NULL, como no Tcl; com um interp, deixam nele a mensagem de erro do 8.5.
 */
#include "sys.h"
#include <stdarg.h>

void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void *realloc(void *p, size_t n);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
void *memmove(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);
int memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, size_t n);
int strcasecmp(const char *a, const char *b);
int strncasecmp(const char *a, const char *b, size_t n);
char *strchr(const char *s, int c);
char *strerror(int e);
long strtol(const char *s, char **e, int b);
unsigned long strtoul(const char *s, char **e, int b);
double strtod(const char *s, char **e);
int snprintf(char *b, size_t n, const char *f, ...);
int vsnprintf(char *b, size_t n, const char *f, va_list ap);
long write(int fd, const void *b, unsigned long n);
void abort(void);
void exit(int c);
int *__error(void);
int usleep(unsigned us);
int gettimeofday(void *tv, void *tz);
char *getenv(const char *n);
int setenv(const char *n, const char *v, int o);
int unsetenv(const char *n);
int gethostname(char *b, size_t n);
char *getcwd(char *b, size_t n);
int chdir(const char *p);
int access(const char *p, int m);
int stat(const char *p, void *st);
char *realpath(const char *p, char *r);
int towupper(int c);
int towlower(int c);
int iswalpha(int c);
int iswdigit(int c);
int iswspace(int c);
int iswupper(int c);
int iswlower(int c);
int iswalnum(int c);
int iswpunct(int c);
int iswcntrl(int c);
int iswprint(int c);
int iswgraph(int c);
typedef unsigned long pthread_key_t;
int pthread_mutex_init(void *m, const void *a);
int pthread_mutex_destroy(void *m);
int pthread_mutex_lock(void *m);
int pthread_mutex_unlock(void *m);
int pthread_cond_init(void *c, const void *a);
int pthread_cond_destroy(void *c);
int pthread_cond_broadcast(void *c);
int pthread_cond_wait(void *c, void *m);
int pthread_cond_timedwait_relative_np(void *c, void *m, const void *ts);
int pthread_key_create(pthread_key_t *k, void (*dtor)(void *));
void *pthread_getspecific(pthread_key_t k);
int pthread_setspecific(pthread_key_t k, const void *v);
int pthread_create(unsigned long *t, const void *attr, void *(*fn)(void *), void *arg);
int pthread_join(unsigned long t, void **r);
int pthread_detach(unsigned long t);
void pthread_exit(void *r);
unsigned long pthread_self(void);

#define TCL_OK 0
#define TCL_ERROR 1
#define TCL_UTF_MAX 3
#define TCL_DSTRING_STATIC_SIZE 200
#define TCL_SMALL_HASH_TABLE 4
#define TCL_STRING_KEYS 0
#define TCL_ONE_WORD_KEYS 1
#define TCL_CUSTOM_TYPE_KEYS (-2)
#define TCL_CUSTOM_PTR_KEYS (-1)
#define TCL_HASH_KEY_RANDOMIZE_HASH 0x1
#define TCL_DONT_USE_BRACES 1
#define TCL_DONT_QUOTE_HASH 8
#define USE_BRACES 2
#define BRACES_UNMATCHED 4
#define TCL_EXACT 1
#define TCL_PATH_ABSOLUTE 0
#define TCL_PATH_RELATIVE 1
typedef unsigned short Tcl_UniChar;
typedef long Tcl_WideInt;
typedef void *ClientData;
typedef void Tcl_Interp;
typedef void (Tcl_FreeProc)(char *b);
#define TCL_DYNAMIC ((Tcl_FreeProc *)3)

/* ---------------------------------------------------------------- tipos de tcl.h (mesmo layout) */
typedef struct Tcl_Obj Tcl_Obj;
typedef struct Tcl_ObjType {
    char *name;
    void (*freeIntRepProc)(Tcl_Obj *o);
    void (*dupIntRepProc)(Tcl_Obj *src, Tcl_Obj *dup);
    void (*updateStringProc)(Tcl_Obj *o);
    int (*setFromAnyProc)(Tcl_Interp *interp, Tcl_Obj *o);
} Tcl_ObjType;
struct Tcl_Obj {
    int refCount;
    char *bytes;
    int length;
    Tcl_ObjType *typePtr;
    union {
        long longValue;
        double doubleValue;
        void *otherValuePtr;
        Tcl_WideInt wideValue;
        struct { void *ptr1, *ptr2; } twoPtrValue;
        struct { void *ptr; unsigned long value; } ptrAndLongRep;
    } internalRep;
};
typedef struct Tcl_DString { char *string; int length; int spaceAvl; char staticSpace[TCL_DSTRING_STATIC_SIZE]; } Tcl_DString;
typedef struct Tcl_HashEntry Tcl_HashEntry;
typedef struct Tcl_HashTable Tcl_HashTable;
typedef struct Tcl_HashKeyType {
    int version, flags;
    unsigned int (*hashKeyProc)(Tcl_HashTable *t, void *key);
    int (*compareKeysProc)(void *key, Tcl_HashEntry *h);
    Tcl_HashEntry *(*allocEntryProc)(Tcl_HashTable *t, void *key);
    void (*freeEntryProc)(Tcl_HashEntry *h);
} Tcl_HashKeyType;
struct Tcl_HashEntry {
    Tcl_HashEntry *nextPtr;
    Tcl_HashTable *tablePtr;
    void *hash;                                       /* TCL_HASH_KEY_STORE_HASH = 1 no tcl.h do macOS */
    ClientData clientData;
    union { char *oneWordValue; Tcl_Obj *objPtr; int words[1]; char string[1]; } key;
};
struct Tcl_HashTable {
    Tcl_HashEntry **buckets;
    Tcl_HashEntry *staticBuckets[TCL_SMALL_HASH_TABLE];
    int numBuckets, numEntries, rebuildSize, downShift, mask, keyType;
    Tcl_HashEntry *(*findProc)(Tcl_HashTable *t, const char *key);
    Tcl_HashEntry *(*createProc)(Tcl_HashTable *t, const char *key, int *novo);
    Tcl_HashKeyType *typePtr;
};
typedef struct Tcl_HashSearch { Tcl_HashTable *tablePtr; int nextIndex; Tcl_HashEntry *nextEntryPtr; } Tcl_HashSearch;
typedef struct Tcl_Time { long sec; long usec; } Tcl_Time;
#define KEY_OFF __builtin_offsetof(Tcl_HashEntry, key)

/* ================================================================ pânico e memória */
typedef void (*tcl_panic_proc)(const char *fmt, ...);
static tcl_panic_proc g_panic;
void Tcl_SetPanicProc(tcl_panic_proc p) { g_panic = p; }
void Tcl_PanicVA(const char *fmt, va_list ap) {
    char b[1024];
    va_list c;
    va_copy(c, ap);
    int n = vsnprintf(b, sizeof b - 1, fmt ? fmt : "", c);
    va_end(c);
    if (g_panic) { g_panic("%s", b); abort(); }
    if (n < 0) n = 0;
    if (n > (int)sizeof b - 2) n = (int)sizeof b - 2;
    b[n++] = '\n';
    long k = write(2, b, (unsigned long)n);
    (void)k;
    abort();
}
void Tcl_Panic(const char *fmt, ...) { va_list ap; va_start(ap, fmt); Tcl_PanicVA(fmt, ap); va_end(ap); }
char *Tcl_Alloc(unsigned int n) {
    char *p = malloc(n ? n : 1);
    if (!p) Tcl_Panic("unable to alloc %u bytes", n);
    return p;
}
void Tcl_Free(char *p) { free(p); }
char *Tcl_Realloc(char *p, unsigned int n) {
    char *q = realloc(p, n ? n : 1);
    if (!q) Tcl_Panic("unable to realloc %u bytes", n);
    return q;
}
char *Tcl_AttemptAlloc(unsigned int n) { return malloc(n ? n : 1); }
char *Tcl_AttemptRealloc(char *p, unsigned int n) { return realloc(p, n ? n : 1); }
char *Tcl_DbCkalloc(unsigned int n, const char *arq, int linha) {
    char *p = malloc(n ? n : 1);
    if (!p) Tcl_Panic("unable to alloc %u bytes, %s line %d", n, arq ? arq : "?", linha);
    return p;
}
char *Tcl_AttemptDbCkalloc(unsigned int n, const char *arq, int linha) { (void)arq; (void)linha; return malloc(n ? n : 1); }
int Tcl_DbCkfree(char *p, const char *arq, int linha) { (void)arq; (void)linha; free(p); return 0; }
char *Tcl_DbCkrealloc(char *p, unsigned int n, const char *arq, int linha) {
    char *q = realloc(p, n ? n : 1);
    if (!q) Tcl_Panic("unable to realloc %u bytes, %s line %d", n, arq ? arq : "?", linha);
    return q;
}
char *Tcl_AttemptDbCkrealloc(char *p, unsigned int n, const char *arq, int linha) { (void)arq; (void)linha; return realloc(p, n ? n : 1); }

/* ================================================================ mutex, condição, dados por thread */
static unsigned char g_mestre[64] __attribute__((aligned(16)));                    /* pthread_mutex_t zerado = mutex normal (extra.c) */
static void *tcl_novo_mutex(void) { void *m = calloc(1, 64); if (m) pthread_mutex_init(m, 0); return m; }
void Tcl_MutexLock(void **mp) {
    if (!mp) return;
    if (!*mp) {
        pthread_mutex_lock(g_mestre);
        if (!*mp) *mp = tcl_novo_mutex();
        pthread_mutex_unlock(g_mestre);
    }
    pthread_mutex_lock(*mp);
}
void Tcl_MutexUnlock(void **mp) { if (mp && *mp) pthread_mutex_unlock(*mp); }
void Tcl_MutexFinalize(void **mp) {
    if (!mp || !*mp) return;
    pthread_mutex_destroy(*mp);
    free(*mp);
    *mp = 0;
}
void Tcl_ConditionWait(void **cp, void **mp, const Tcl_Time *t) {
    if (!cp || !mp) return;
    if (!*cp) {
        pthread_mutex_lock(g_mestre);
        if (!*cp) { void *c = calloc(1, 64); if (c) pthread_cond_init(c, 0); *cp = c; }
        pthread_mutex_unlock(g_mestre);
    }
    if (!*mp) Tcl_MutexLock(mp);                      /* o Tcl exige o mutex travado; um mutex novo ainda não estava */
    if (!*cp || !*mp) return;
    if (t) { long ts[2] = {t->sec + t->usec / 1000000, (t->usec % 1000000) * 1000}; pthread_cond_timedwait_relative_np(*cp, *mp, ts); }
    else pthread_cond_wait(*cp, *mp);
}
void Tcl_ConditionNotify(void **cp) { if (cp && *cp) pthread_cond_broadcast(*cp); }
void Tcl_ConditionFinalize(void **cp) {
    if (!cp || !*cp) return;
    pthread_cond_destroy(*cp);
    free(*cp);
    *cp = 0;
}
void *Tcl_GetAllocMutex(void) { return g_mestre; }
/* Tcl_ThreadDataKey guarda a chave pthread + 1 (zero = ainda não criada) */
void *Tcl_GetThreadData(void **chave, int tamanho) {
    if (!chave) return 0;
    if (!*chave) {
        pthread_mutex_lock(g_mestre);
        if (!*chave) { pthread_key_t k; if (pthread_key_create(&k, free) == 0) *chave = (void *)(uintptr_t)(k + 1); }
        pthread_mutex_unlock(g_mestre);
    }
    if (!*chave) return 0;
    pthread_key_t k = (pthread_key_t)(uintptr_t)*chave - 1;
    void *d = pthread_getspecific(k);
    if (!d) { d = calloc(1, tamanho > 0 ? (size_t)tamanho : 1); pthread_setspecific(k, d); }
    return d;
}
void *Tcl_GetCurrentThread(void) { return (void *)pthread_self(); }
typedef struct { void (*proc)(ClientData); ClientData dados; } tcl_partida_t;
static void tcl_roda_saidas_thread(void);
static void *tcl_partida(void *a) {
    tcl_partida_t p = *(tcl_partida_t *)a;
    free(a);
    p.proc(p.dados);
    tcl_roda_saidas_thread();
    return 0;
}
int Tcl_CreateThread(void **id, void (*proc)(ClientData), ClientData dados, int pilha, int flags) {
    (void)pilha;
    if (!proc) return TCL_ERROR;
    tcl_partida_t *p = malloc(sizeof *p);
    if (!p) return TCL_ERROR;
    p->proc = proc; p->dados = dados;
    unsigned long t;
    if (pthread_create(&t, 0, tcl_partida, p) != 0) { free(p); return TCL_ERROR; }
    if (!(flags & 1)) pthread_detach(t);              /* TCL_THREAD_JOINABLE */
    if (id) *id = (void *)t;
    return TCL_OK;
}
int Tcl_JoinThread(void *id, int *res) {
    void *r = 0;
    if (pthread_join((unsigned long)id, &r) != 0) return TCL_ERROR;
    if (res) *res = (int)(intptr_t)r;
    return TCL_OK;
}
void Tcl_ExitThread(int status) { tcl_roda_saidas_thread(); pthread_exit((void *)(intptr_t)status); }

/* ================================================================ preserve / release */
static struct { ClientData d; int refs; int livrar; Tcl_FreeProc *f; } *g_pres;
static int g_npres, g_cpres;
static unsigned char g_mpres[64] __attribute__((aligned(16)));
static void tcl_livra(ClientData d, Tcl_FreeProc *f) {
    if (f == TCL_DYNAMIC) free(d);
    else if (f) f((char *)d);
}
void Tcl_Preserve(ClientData d) {
    pthread_mutex_lock(g_mpres);
    for (int i = 0; i < g_npres; i++) if (g_pres[i].d == d) { g_pres[i].refs++; pthread_mutex_unlock(g_mpres); return; }
    if (g_npres == g_cpres) {
        int nc = g_cpres ? g_cpres * 2 : 16;
        void *n = realloc(g_pres, (size_t)nc * sizeof *g_pres);
        if (!n) { pthread_mutex_unlock(g_mpres); Tcl_Panic("Tcl_Preserve: sem memória"); }
        g_pres = n; g_cpres = nc;
    }
    g_pres[g_npres].d = d; g_pres[g_npres].refs = 1; g_pres[g_npres].livrar = 0; g_pres[g_npres].f = 0;
    g_npres++;
    pthread_mutex_unlock(g_mpres);
}
void Tcl_Release(ClientData d) {
    pthread_mutex_lock(g_mpres);
    for (int i = 0; i < g_npres; i++) {
        if (g_pres[i].d != d) continue;
        if (--g_pres[i].refs > 0) { pthread_mutex_unlock(g_mpres); return; }
        int livrar = g_pres[i].livrar;
        Tcl_FreeProc *f = g_pres[i].f;
        g_pres[i] = g_pres[--g_npres];
        pthread_mutex_unlock(g_mpres);
        if (livrar) tcl_livra(d, f);
        return;
    }
    pthread_mutex_unlock(g_mpres);
    Tcl_Panic("Tcl_Release couldn't find reference for %p", d);
}
void Tcl_EventuallyFree(ClientData d, Tcl_FreeProc *f) {
    pthread_mutex_lock(g_mpres);
    for (int i = 0; i < g_npres; i++)
        if (g_pres[i].d == d) {
            if (g_pres[i].livrar) { pthread_mutex_unlock(g_mpres); Tcl_Panic("Tcl_EventuallyFree called twice for %p", d); }
            g_pres[i].livrar = 1; g_pres[i].f = f;
            pthread_mutex_unlock(g_mpres);
            return;
        }
    pthread_mutex_unlock(g_mpres);
    tcl_livra(d, f);                                  /* ninguém preservou: libera já */
}

/* ================================================================ Tcl_DString */
void Tcl_DStringInit(Tcl_DString *ds) { ds->string = ds->staticSpace; ds->length = 0; ds->spaceAvl = TCL_DSTRING_STATIC_SIZE; ds->staticSpace[0] = 0; }
static void ds_reserva(Tcl_DString *ds, int total) {
    if (total < ds->spaceAvl) return;
    int nc = total * 2;
    if (ds->string == ds->staticSpace) {
        char *n = Tcl_Alloc((unsigned)nc);
        memcpy(n, ds->string, (size_t)ds->length + 1);
        ds->string = n;
    } else ds->string = Tcl_Realloc(ds->string, (unsigned)nc);
    ds->spaceAvl = nc;
}
char *Tcl_DStringAppend(Tcl_DString *ds, const char *b, int n) {
    if (n < 0) n = b ? (int)strlen(b) : 0;
    ds_reserva(ds, ds->length + n);
    if (n) memcpy(ds->string + ds->length, b, (size_t)n);
    ds->length += n;
    ds->string[ds->length] = 0;
    return ds->string;
}
void Tcl_DStringSetLength(Tcl_DString *ds, int n) {
    if (n < 0) n = 0;
    ds_reserva(ds, n);
    ds->length = n;
    ds->string[n] = 0;
}
void Tcl_DStringFree(Tcl_DString *ds) { if (ds->string != ds->staticSpace) Tcl_Free(ds->string); Tcl_DStringInit(ds); }
static int tcl_branco(int c) { return c == ' ' || c == '\t' || c == '\n' || c == '\v' || c == '\f' || c == '\r'; }
void Tcl_DStringStartSublist(Tcl_DString *ds) {
    if (ds->length > 0 && !tcl_branco((unsigned char)ds->string[ds->length - 1]) && ds->string[ds->length - 1] != '{') Tcl_DStringAppend(ds, " {", 2);
    else Tcl_DStringAppend(ds, "{", 1);
}
void Tcl_DStringEndSublist(Tcl_DString *ds) { Tcl_DStringAppend(ds, "}", 1); }

/* ================================================================ UTF-8 do Tcl */
int Tcl_UtfToUniChar(const char *src, Tcl_UniChar *ch) {
    const unsigned char *s = (const unsigned char *)src;
    unsigned b = s[0];
    if (b < 0xC0) { *ch = (Tcl_UniChar)b; return 1; }
    if (b < 0xE0) {
        if ((s[1] & 0xC0) == 0x80) { *ch = (Tcl_UniChar)(((b & 0x1F) << 6) | (s[1] & 0x3F)); return 2; }
        *ch = (Tcl_UniChar)b; return 1;
    }
    if (b < 0xF0) {
        if ((s[1] & 0xC0) == 0x80 && (s[2] & 0xC0) == 0x80) { *ch = (Tcl_UniChar)(((b & 0x0F) << 12) | ((s[1] & 0x3F) << 6) | (s[2] & 0x3F)); return 3; }
        *ch = (Tcl_UniChar)b; return 1;
    }
    *ch = (Tcl_UniChar)b;                             /* com TCL_UTF_MAX 3 os bytes de 4 viram caracteres soltos */
    return 1;
}
int Tcl_UniCharToUtf(int ch, char *buf) {
    unsigned char *b = (unsigned char *)buf;
    if (ch > 0 && ch < 0x80) { b[0] = (unsigned char)ch; return 1; }
    if (ch >= 0 && ch < 0x800) { b[0] = (unsigned char)(0xC0 | (ch >> 6)); b[1] = (unsigned char)(0x80 | (ch & 0x3F)); return 2; }
    if (ch < 0 || ch > 0xFFFF) ch = 0xFFFD;
    b[0] = (unsigned char)(0xE0 | (ch >> 12)); b[1] = (unsigned char)(0x80 | ((ch >> 6) & 0x3F)); b[2] = (unsigned char)(0x80 | (ch & 0x3F));
    return 3;
}
static int utf_total(unsigned b) { return b < 0xC0 ? 1 : b < 0xE0 ? 2 : b < 0xF0 ? 3 : 1; }
int Tcl_UtfCharComplete(const char *src, int n) { return n >= utf_total((unsigned char)src[0]); }
int Tcl_NumUtfChars(const char *src, int n) {
    Tcl_UniChar c;
    int k = 0;
    if (!src) return 0;
    if (n < 0) { while (*src) { src += Tcl_UtfToUniChar(src, &c); k++; } return k; }
    const char *end = src + n;
    while (src < end) {
        if (Tcl_UtfCharComplete(src, (int)(end - src))) src += Tcl_UtfToUniChar(src, &c);
        else src++;
        k++;
    }
    return k;
}
const char *Tcl_UtfFindFirst(const char *s, int ch) {
    Tcl_UniChar c;
    for (;;) {
        int n = Tcl_UtfToUniChar(s, &c);
        if (c == (Tcl_UniChar)ch) return s;
        if (!*s) return 0;
        s += n;
    }
}
const char *Tcl_UtfFindLast(const char *s, int ch) {
    Tcl_UniChar c;
    const char *ult = 0;
    for (;;) {
        int n = Tcl_UtfToUniChar(s, &c);
        if (c == (Tcl_UniChar)ch) ult = s;
        if (!*s) return ult;
        s += n;
    }
}
const char *Tcl_UtfNext(const char *s) { Tcl_UniChar c; return s + Tcl_UtfToUniChar(s, &c); }
const char *Tcl_UtfPrev(const char *s, const char *inicio) {
    const char *olha = s - 1;
    for (int i = 0; i < TCL_UTF_MAX; i++) {
        if (olha < inicio) break;
        unsigned b = (unsigned char)*olha;
        if (b < 0x80) break;
        if (b >= 0xC0) return olha;
        olha--;
    }
    return s - 1 < inicio ? inicio : s - 1;
}
Tcl_UniChar Tcl_UniCharAtIndex(const char *s, int i) {
    Tcl_UniChar c = 0;
    while (i-- >= 0) s += Tcl_UtfToUniChar(s, &c);
    return c;
}
const char *Tcl_UtfAtIndex(const char *s, int i) {
    Tcl_UniChar c;
    while (i-- > 0) s += Tcl_UtfToUniChar(s, &c);
    return s;
}
static int hexval(int c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
int Tcl_UtfBackslash(const char *src, int *lidos, char *dst) {
    char tmp[TCL_UTF_MAX];
    if (!dst) dst = tmp;
    const char *p = src + 1;
    int cont = 2;
    unsigned r;
    switch (*p) {
    case 'a': r = 7; break;
    case 'b': r = 8; break;
    case 'f': r = 12; break;
    case 'n': r = 10; break;
    case 'r': r = 13; break;
    case 't': r = 9; break;
    case 'v': r = 11; break;
    case 'x':                                         /* qualquer número de dígitos; valem os dois últimos */
        if (hexval((unsigned char)p[1]) < 0) { r = 'x'; break; }
        r = 0;
        for (const char *q = p + 1; hexval((unsigned char)*q) >= 0; q++, cont++) r = ((r << 4) | (unsigned)hexval((unsigned char)*q)) & 0xFF;
        break;
    case 'u':
        if (hexval((unsigned char)p[1]) < 0) { r = 'u'; break; }
        r = 0;
        for (int i = 1; i <= 4 && hexval((unsigned char)p[i]) >= 0; i++, cont++) r = (r << 4) | (unsigned)hexval((unsigned char)p[i]);
        break;
    case '\n':
        cont--;
        do { p++; cont++; } while (*p == ' ' || *p == '\t');
        r = ' ';
        break;
    case 0:
        r = '\\'; cont = 1;
        break;
    default:
        if (*p >= '0' && *p <= '7') {
            r = (unsigned)(*p - '0');
            for (int i = 1; i < 3 && p[i] >= '0' && p[i] <= '7'; i++, cont++) r = (r << 3) | (unsigned)(p[i] - '0');
            r &= 0xFF;
            break;
        }
        {
            Tcl_UniChar c;
            int n = Tcl_UtfToUniChar(p, &c);
            r = c;
            cont = 1 + n;
        }
        break;
    }
    if (lidos) *lidos = cont;
    return Tcl_UniCharToUtf((int)r, dst);
}
char Tcl_Backslash(const char *src, int *lidos) {
    char b[TCL_UTF_MAX];
    Tcl_UniChar c;
    Tcl_UtfBackslash(src, lidos, b);
    Tcl_UtfToUniChar(b, &c);
    return (char)c;
}
Tcl_UniChar Tcl_UniCharToUpper(int ch) { return (Tcl_UniChar)towupper(ch & 0xFFFF); }
Tcl_UniChar Tcl_UniCharToLower(int ch) { return (Tcl_UniChar)towlower(ch & 0xFFFF); }
Tcl_UniChar Tcl_UniCharToTitle(int ch) {
    ch &= 0xFFFF;
    switch (ch) {                                     /* os dígrafos com forma de título própria */
    case 0x01C4: case 0x01C5: case 0x01C6: return 0x01C5;
    case 0x01C7: case 0x01C8: case 0x01C9: return 0x01C8;
    case 0x01CA: case 0x01CB: case 0x01CC: return 0x01CB;
    case 0x01F1: case 0x01F2: case 0x01F3: return 0x01F2;
    }
    return (Tcl_UniChar)towupper(ch);
}
int Tcl_UniCharIsAlnum(int c) { return iswalnum(c & 0xFFFF) != 0; }
int Tcl_UniCharIsAlpha(int c) { return iswalpha(c & 0xFFFF) != 0; }
int Tcl_UniCharIsControl(int c) { return iswcntrl(c & 0xFFFF) != 0; }
int Tcl_UniCharIsDigit(int c) { return iswdigit(c & 0xFFFF) != 0; }
int Tcl_UniCharIsGraph(int c) { return iswgraph(c & 0xFFFF) != 0; }
int Tcl_UniCharIsLower(int c) { return iswlower(c & 0xFFFF) != 0; }
int Tcl_UniCharIsPrint(int c) { return iswprint(c & 0xFFFF) != 0; }
int Tcl_UniCharIsPunct(int c) { return iswpunct(c & 0xFFFF) != 0; }
int Tcl_UniCharIsSpace(int c) { c &= 0xFFFF; return c < 0x80 ? tcl_branco(c) : iswspace(c) != 0; }
int Tcl_UniCharIsUpper(int c) { return iswupper(c & 0xFFFF) != 0; }
int Tcl_UniCharIsWordChar(int c) { c &= 0xFFFF; return c == '_' || iswalnum(c) != 0; }
int Tcl_UniCharLen(const Tcl_UniChar *s) { int n = 0; while (s[n]) n++; return n; }
int Tcl_UniCharNcmp(const Tcl_UniChar *a, const Tcl_UniChar *b, unsigned long n) {
    for (unsigned long i = 0; i < n; i++) if (a[i] != b[i]) return (int)a[i] - (int)b[i];
    return 0;
}
int Tcl_UniCharNcasecmp(const Tcl_UniChar *a, const Tcl_UniChar *b, unsigned long n) {
    for (unsigned long i = 0; i < n; i++) {
        if (a[i] == b[i]) continue;
        Tcl_UniChar x = Tcl_UniCharToLower(a[i]), y = Tcl_UniCharToLower(b[i]);
        if (x != y) return (int)x - (int)y;
    }
    return 0;
}
int Tcl_UtfNcmp(const char *a, const char *b, unsigned long n) {
    Tcl_UniChar x, y;
    while (n-- > 0) {
        a += Tcl_UtfToUniChar(a, &x);
        b += Tcl_UtfToUniChar(b, &y);
        if (x != y) return (int)x - (int)y;
    }
    return 0;
}
int Tcl_UtfNcasecmp(const char *a, const char *b, unsigned long n) {
    Tcl_UniChar x, y;
    while (n-- > 0) {
        a += Tcl_UtfToUniChar(a, &x);
        b += Tcl_UtfToUniChar(b, &y);
        if (x != y) { x = Tcl_UniCharToLower(x); y = Tcl_UniCharToLower(y); if (x != y) return (int)x - (int)y; }
    }
    return 0;
}
/* troca a caixa no lugar; um caractere cuja forma nova ocupa mais bytes fica como estava */
static int utf_caixa(char *str, int modo) {
    if (!str) return 0;
    char *src = str, *dst = str;
    int primeiro = 1;
    while (*src) {
        Tcl_UniChar c, n;
        int k = Tcl_UtfToUniChar(src, &c);
        if (modo == 0) n = Tcl_UniCharToUpper(c);
        else if (modo == 1) n = Tcl_UniCharToLower(c);
        else n = primeiro ? Tcl_UniCharToTitle(c) : Tcl_UniCharToLower(c);
        primeiro = 0;
        char b[TCL_UTF_MAX];
        int m = Tcl_UniCharToUtf(n, b);
        if (m <= k) { memcpy(dst, b, (size_t)m); dst += m; }
        else { memmove(dst, src, (size_t)k); dst += k; }
        src += k;
    }
    *dst = 0;
    return (int)(dst - str);
}
int Tcl_UtfToUpper(char *s) { return utf_caixa(s, 0); }
int Tcl_UtfToLower(char *s) { return utf_caixa(s, 1); }
int Tcl_UtfToTitle(char *s) { return utf_caixa(s, 2); }
Tcl_UniChar *Tcl_UtfToUniCharDString(const char *src, int n, Tcl_DString *ds) {
    if (n < 0) n = (int)strlen(src);
    Tcl_DStringInit(ds);
    Tcl_DStringSetLength(ds, (int)((size_t)(n + 1) * sizeof(Tcl_UniChar)));
    Tcl_UniChar *w = (Tcl_UniChar *)ds->string;
    const char *end = src + n;
    int k = 0;
    while (src < end) {
        if (Tcl_UtfCharComplete(src, (int)(end - src))) src += Tcl_UtfToUniChar(src, &w[k]);
        else w[k] = (unsigned char)*src++;
        k++;
    }
    w[k] = 0;
    Tcl_DStringSetLength(ds, (int)((size_t)k * sizeof(Tcl_UniChar)));
    ((Tcl_UniChar *)ds->string)[k] = 0;
    return (Tcl_UniChar *)ds->string;
}
char *Tcl_UniCharToUtfDString(const Tcl_UniChar *u, int n, Tcl_DString *ds) {
    Tcl_DStringInit(ds);
    if (n < 0) n = Tcl_UniCharLen(u);
    Tcl_DStringSetLength(ds, n * TCL_UTF_MAX);
    char *p = ds->string;
    for (int i = 0; i < n; i++) p += Tcl_UniCharToUtf(u[i], p);
    Tcl_DStringSetLength(ds, (int)(p - ds->string));
    return ds->string;
}

/* ================================================================ casamento glob */
static int casa_utf(const char *s, const char *p, int nocase) {
    for (;;) {
        if (!*p) return !*s;
        if (*p == '*') {
            while (*++p == '*') {}
            if (!*p) return 1;
            for (;;) {
                if (casa_utf(s, p, nocase)) return 1;
                if (!*s) return 0;
                s = Tcl_UtfNext(s);
            }
        }
        if (!*s) return 0;
        Tcl_UniChar cs, cp;
        if (*p == '?') { s = Tcl_UtfNext(s); p++; continue; }
        if (*p == '[') {
            int ok = 0;
            s += Tcl_UtfToUniChar(s, &cs);
            if (nocase) cs = Tcl_UniCharToLower(cs);
            p++;
            for (;;) {
                if (!*p || *p == ']') break;
                Tcl_UniChar a, b;
                p += Tcl_UtfToUniChar(p, &a);
                if (nocase) a = Tcl_UniCharToLower(a);
                if (*p == '-' && p[1] && p[1] != ']') {
                    p++;
                    p += Tcl_UtfToUniChar(p, &b);
                    if (nocase) b = Tcl_UniCharToLower(b);
                    if ((a <= cs && cs <= b) || (b <= cs && cs <= a)) ok = 1;
                } else if (a == cs) ok = 1;
            }
            if (!ok) return 0;
            if (*p == ']') p++;
            continue;
        }
        if (*p == '\\') { p++; if (!*p) return 0; }
        s += Tcl_UtfToUniChar(s, &cs);
        p += Tcl_UtfToUniChar(p, &cp);
        if (cs != cp && !(nocase && Tcl_UniCharToLower(cs) == Tcl_UniCharToLower(cp))) return 0;
    }
}
int Tcl_StringCaseMatch(const char *s, const char *p, int nocase) { return s && p && casa_utf(s, p, nocase); }
int Tcl_StringMatch(const char *s, const char *p) { return Tcl_StringCaseMatch(s, p, 0); }
static int casa_uni(const Tcl_UniChar *s, const Tcl_UniChar *p, int nocase) {
    for (;;) {
        if (!*p) return !*s;
        if (*p == '*') {
            while (*++p == '*') {}
            if (!*p) return 1;
            for (;;) { if (casa_uni(s, p, nocase)) return 1; if (!*s) return 0; s++; }
        }
        if (!*s) return 0;
        if (*p == '?') { s++; p++; continue; }
        if (*p == '[') {
            Tcl_UniChar cs = nocase ? Tcl_UniCharToLower(*s) : *s;
            int ok = 0;
            s++; p++;
            while (*p && *p != ']') {
                Tcl_UniChar a = nocase ? Tcl_UniCharToLower(*p) : *p;
                p++;
                if (*p == '-' && p[1] && p[1] != ']') {
                    Tcl_UniChar b = nocase ? Tcl_UniCharToLower(p[1]) : p[1];
                    p += 2;
                    if ((a <= cs && cs <= b) || (b <= cs && cs <= a)) ok = 1;
                } else if (a == cs) ok = 1;
            }
            if (!ok) return 0;
            if (*p == ']') p++;
            continue;
        }
        if (*p == '\\') { p++; if (!*p) return 0; }
        if (*s != *p && !(nocase && Tcl_UniCharToLower(*s) == Tcl_UniCharToLower(*p))) return 0;
        s++; p++;
    }
}
int Tcl_UniCharCaseMatch(const Tcl_UniChar *s, const Tcl_UniChar *p, int nocase) { return s && p && casa_uni(s, p, nocase); }

/* ---------------------------------------------------------------- mensagens de erro no interp (tcl_onda12_interp.c) */
void Tcl_SetObjResult(Tcl_Interp *interp, Tcl_Obj *o);
Tcl_Obj *Tcl_ObjPrintf(const char *fmt, ...);
static void erro_msg(Tcl_Interp *interp, const char *fmt, const char *arg) {
    if (interp) Tcl_SetObjResult(interp, Tcl_ObjPrintf(fmt, arg ? arg : ""));
}
/* inteiro bem formado (sinal, 0x/0o/0b, dígitos) que só não coube: "integer value too large to represent" */
static int parece_inteiro(const char *s) {
    while (tcl_branco((unsigned char)*s)) s++;
    if (*s == '-' || *s == '+') s++;
    int base = 10;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { base = 16; s += 2; }
    else if (s[0] == '0' && (s[1] == 'o' || s[1] == 'O')) { base = 8; s += 2; }
    else if (s[0] == '0' && (s[1] == 'b' || s[1] == 'B')) { base = 2; s += 2; }
    int n = 0;
    for (; *s; s++, n++) {
        int c = (unsigned char)*s, d = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : 99;
        if (d >= base) break;
    }
    while (tcl_branco((unsigned char)*s)) s++;
    return n > 0 && !*s;
}
static void erro_inteiro(Tcl_Interp *interp, const char *s) {
    if (s && parece_inteiro(s)) erro_msg(interp, "integer value too large to represent", 0);
    else erro_msg(interp, "expected integer but got \"%s\"", s);
}

/* ================================================================ listas em texto */
/* acha o próximo elemento: devolve TCL_OK com o início, o tamanho e se veio entre chaves (cópia literal); no erro,
 * devolve um LST_E* (diferente de TCL_OK) e deixa em g_lst_onde o ponto do texto para a mensagem */
enum { LST_E_CHAVE_SEGUIDA = 2, LST_E_ASPAS_SEGUIDA, LST_E_CHAVE_ABERTA, LST_E_ASPAS_ABERTA };
static void erro_lista(Tcl_Interp *interp, int cod, const char *onde, const char *lim) {
    if (!interp) return;
    if (cod == LST_E_CHAVE_ABERTA) { erro_msg(interp, "unmatched open brace in list", 0); return; }
    if (cod == LST_E_ASPAS_ABERTA) { erro_msg(interp, "unmatched open quote in list", 0); return; }
    const char *f = onde;                             /* até 20 bytes do que veio colado no elemento */
    while (f < lim && f < onde + 20 && !tcl_branco((unsigned char)*f)) f++;
    Tcl_SetObjResult(interp, Tcl_ObjPrintf("list element in %s followed by \"%.*s\" instead of space",
                                           cod == LST_E_CHAVE_SEGUIDA ? "braces" : "quotes", (int)(f - onde), onde));
}
static int acha_elem(const char *lista, const char *lim, const char **elem, const char **prox, int *tam, int *chaves,
                     const char **onde) {
    const char *p = lista;
    int abre = 0, aspas = 0;
    while (p < lim && tcl_branco((unsigned char)*p)) p++;
    if (p == lim) { *elem = lim; *prox = lim; *tam = 0; if (chaves) *chaves = 0; return TCL_OK; }
    if (*p == '{') { abre = 1; p++; }
    else if (*p == '"') { aspas = 1; p++; }
    const char *ini = p;
    int fechou = 0;
    if (chaves) *chaves = abre;
    for (; p < lim; p++) {
        if (*p == '{') { if (abre) abre++; }
        else if (*p == '}') {
            if (abre > 1) abre--;
            else if (abre == 1) {
                *tam = (int)(p - ini);
                p++;
                if (p < lim && !tcl_branco((unsigned char)*p)) { *onde = p; return LST_E_CHAVE_SEGUIDA; }
                fechou = 1;
                break;
            }
        } else if (*p == '\\') {
            int n;
            Tcl_UtfBackslash(p, &n, 0);
            p += n - 1;
        } else if (tcl_branco((unsigned char)*p)) {
            if (!abre && !aspas) { *tam = (int)(p - ini); fechou = 1; break; }
        } else if (*p == '"') {
            if (aspas) {
                *tam = (int)(p - ini);
                p++;
                if (p < lim && !tcl_branco((unsigned char)*p)) { *onde = p; return LST_E_ASPAS_SEGUIDA; }
                fechou = 1;
                break;
            }
        }
    }
    if (!fechou) {
        if (abre || aspas) { *onde = p; return abre ? LST_E_CHAVE_ABERTA : LST_E_ASPAS_ABERTA; }
        *tam = (int)(p - ini);
    }
    while (p < lim && tcl_branco((unsigned char)*p)) p++;
    *elem = ini;
    *prox = p;
    return TCL_OK;
}
/* copia o elemento resolvendo as barras (os que não vieram entre chaves) */
static int copia_elem(const char *s, int n, char *dst, int literal) {
    if (literal) { memcpy(dst, s, (size_t)n); dst[n] = 0; return n; }
    int k = 0;
    for (int i = 0; i < n;) {
        if (s[i] == '\\') { int lidos; k += Tcl_UtfBackslash(s + i, &lidos, dst + k); i += lidos; }
        else dst[k++] = s[i++];
    }
    dst[k] = 0;
    return k;
}
int Tcl_SplitList(Tcl_Interp *interp, const char *lista, int *argc, const char ***argv) {
    if (!lista) lista = "";
    size_t L = strlen(lista);
    const char *lim = lista + L;
    int n = 1;
    for (const char *p = lista; *p; p++) if (tcl_branco((unsigned char)*p)) n++;
    n++;
    size_t tam = (size_t)n * sizeof(char *) + L + 1;
    char **v = (char **)Tcl_Alloc((unsigned)tam);
    char *dados = (char *)(v + n);
    int k = 0;
    const char *p = lista;
    while (p < lim) {
        const char *e, *prox;
        int t, ch;
        const char *onde;
        int r = acha_elem(p, lim, &e, &prox, &t, &ch, &onde);
        if (r != TCL_OK) { erro_lista(interp, r, onde, lim); Tcl_Free((char *)v); return TCL_ERROR; }
        if (e == lim && t == 0 && prox == lim && (p == lim || tcl_branco((unsigned char)*(lim - 1)) || e == prox)) {
            /* só espaço até o fim */
            const char *q = p;
            while (q < lim && tcl_branco((unsigned char)*q)) q++;
            if (q == lim) break;
        }
        if (k >= n - 1) { Tcl_Free((char *)v); return TCL_ERROR; }
        v[k++] = dados;
        dados += copia_elem(e, t, dados, ch) + 1;
        p = prox;
    }
    v[k] = 0;
    *argc = k;
    *argv = (const char **)v;
    return TCL_OK;
}
int Tcl_ScanCountedElement(const char *s, int n, int *flags) {
    int f = 0, nivel = 0;
    if (!s) s = "";
    if (n < 0) n = (int)strlen(s);
    const char *p = s, *lim = s + n;
    if (n == 0) { if (flags) *flags = USE_BRACES; return 2; }
    if (*p == '{' || *p == '"') f |= USE_BRACES;
    if (*p == '#') f |= USE_BRACES;
    for (; p < lim; p++) {
        switch (*p) {
        case '{': nivel++; break;
        case '}': nivel--; if (nivel < 0) f |= TCL_DONT_USE_BRACES | BRACES_UNMATCHED; break;
        case '[': case '$': case ';': case ' ': case '\f': case '\n': case '\r': case '\t': case '\v': case '"': case ']':
            f |= USE_BRACES; break;
        case '\\':
            if (p + 1 == lim || p[1] == '\n') f = TCL_DONT_USE_BRACES | BRACES_UNMATCHED | (f & USE_BRACES);
            else { int lidos; Tcl_UtfBackslash(p, &lidos, 0); p += lidos - 1; f |= USE_BRACES; }
            break;
        }
    }
    if (nivel != 0) f = TCL_DONT_USE_BRACES | BRACES_UNMATCHED | (f & USE_BRACES);
    if (flags) *flags = f;
    return 2 * n + 2;
}
int Tcl_ScanElement(const char *s, int *flags) { return Tcl_ScanCountedElement(s, -1, flags); }
int Tcl_ConvertCountedElement(const char *s, int n, char *dst, int flags) {
    char *p = dst;
    if (!s) s = "";
    if (n < 0) n = (int)strlen(s);
    if (n == 0) { p[0] = '{'; p[1] = '}'; p[2] = 0; return 2; }
    if ((flags & USE_BRACES) && !(flags & TCL_DONT_USE_BRACES)) {
        *p++ = '{';
        memcpy(p, s, (size_t)n);
        p += n;
        *p++ = '}';
        *p = 0;
        return (int)(p - dst);
    }
    for (int i = 0; i < n; i++) {
        char c = s[i];
        switch (c) {
        case ']': case '[': case '$': case ';': case ' ': case '\\': case '"': case '{': case '}':
            *p++ = '\\'; *p++ = c; break;
        case '#':
            if (i == 0 && !(flags & TCL_DONT_QUOTE_HASH)) *p++ = '\\';
            *p++ = c; break;
        case '\f': *p++ = '\\'; *p++ = 'f'; break;
        case '\n': *p++ = '\\'; *p++ = 'n'; break;
        case '\r': *p++ = '\\'; *p++ = 'r'; break;
        case '\t': *p++ = '\\'; *p++ = 't'; break;
        case '\v': *p++ = '\\'; *p++ = 'v'; break;
        default: *p++ = c; break;
        }
    }
    *p = 0;
    return (int)(p - dst);
}
int Tcl_ConvertElement(const char *s, char *dst, int flags) { return Tcl_ConvertCountedElement(s, -1, dst, flags); }
char *Tcl_Merge(int argc, const char *const *argv) {
    int total = 1;
    int *fl = argc > 0 ? (int *)Tcl_Alloc((unsigned)((size_t)argc * sizeof(int))) : 0;
    for (int i = 0; i < argc; i++) total += Tcl_ScanElement(argv[i], &fl[i]) + 1;
    char *r = Tcl_Alloc((unsigned)total), *p = r;
    for (int i = 0; i < argc; i++) {
        if (i) *p++ = ' ';
        p += Tcl_ConvertElement(argv[i], p, fl[i]);
    }
    *p = 0;
    if (fl) Tcl_Free((char *)fl);
    return r;
}
char *Tcl_Concat(int argc, const char *const *argv) {
    size_t total = 1;
    for (int i = 0; i < argc; i++) total += strlen(argv[i]) + 1;
    char *r = Tcl_Alloc((unsigned)total), *p = r;
    for (int i = 0; i < argc; i++) {
        const char *s = argv[i], *e = s + strlen(s);
        while (s < e && tcl_branco((unsigned char)*s)) s++;
        while (e > s && tcl_branco((unsigned char)e[-1]) && !(e - 1 > s && e[-2] == '\\')) e--;
        if (s == e) continue;
        if (p != r) *p++ = ' ';
        memcpy(p, s, (size_t)(e - s));
        p += e - s;
    }
    *p = 0;
    return r;
}

/* ================================================================ tabelas hash */
#define REBUILD_MULT 3
#define IDX_ALEATORIO(t, i) ((int)((((long)(i)) * 1103515245L) >> (t)->downShift) & (t)->mask)
static unsigned hash_str(const char *s) { unsigned r = 0; for (; *s; s++) r += (r << 3) + (unsigned char)*s; return r; }
static int indice(Tcl_HashTable *t, unsigned h) {
    if (t->keyType == TCL_ONE_WORD_KEYS || t->keyType == TCL_CUSTOM_PTR_KEYS || (t->typePtr && (t->typePtr->flags & TCL_HASH_KEY_RANDOMIZE_HASH)))
        return IDX_ALEATORIO(t, h);
    return (int)(h & (unsigned)t->mask);
}
static unsigned chave_hash(Tcl_HashTable *t, const char *k) {
    if (t->typePtr && t->typePtr->hashKeyProc) return t->typePtr->hashKeyProc(t, (void *)k);
    if (t->keyType == TCL_STRING_KEYS) return hash_str(k);
    if (t->keyType == TCL_ONE_WORD_KEYS) return (unsigned)(uintptr_t)k;
    unsigned h = 0;
    const int *w = (const int *)k;
    for (int i = 0; i < t->keyType; i++) h += (unsigned)w[i];
    return h;
}
static int chave_igual(Tcl_HashTable *t, const char *k, Tcl_HashEntry *e) {
    if (t->typePtr && t->typePtr->compareKeysProc) return t->typePtr->compareKeysProc((void *)k, e);
    if (t->keyType == TCL_STRING_KEYS) return !strcmp(k, e->key.string);
    if (t->keyType == TCL_ONE_WORD_KEYS || t->keyType == TCL_CUSTOM_PTR_KEYS) return k == e->key.oneWordValue;
    return !memcmp(k, e->key.words, (size_t)t->keyType * sizeof(int));
}
static Tcl_HashEntry *aloca_entrada(Tcl_HashTable *t, const char *k) {
    if (t->typePtr && t->typePtr->allocEntryProc) return t->typePtr->allocEntryProc(t, (void *)k);
    Tcl_HashEntry *e;
    if (t->keyType == TCL_STRING_KEYS) {
        size_t n = strlen(k) + 1;
        size_t tam = KEY_OFF + n;
        if (tam < sizeof(Tcl_HashEntry)) tam = sizeof(Tcl_HashEntry);
        e = (Tcl_HashEntry *)Tcl_Alloc((unsigned)tam);
        memcpy(e->key.string, k, n);
    } else if (t->keyType == TCL_ONE_WORD_KEYS || t->keyType == TCL_CUSTOM_PTR_KEYS) {
        e = (Tcl_HashEntry *)Tcl_Alloc(sizeof(Tcl_HashEntry));
        e->key.oneWordValue = (char *)k;
    } else {
        size_t tam = KEY_OFF + (size_t)t->keyType * sizeof(int);
        if (tam < sizeof(Tcl_HashEntry)) tam = sizeof(Tcl_HashEntry);
        e = (Tcl_HashEntry *)Tcl_Alloc((unsigned)tam);
        memcpy(e->key.words, k, (size_t)t->keyType * sizeof(int));
    }
    return e;
}
static void livra_entrada(Tcl_HashTable *t, Tcl_HashEntry *e) {
    if (t->typePtr && t->typePtr->freeEntryProc) t->typePtr->freeEntryProc(e);
    else Tcl_Free((char *)e);
}
static void reconstroi(Tcl_HashTable *t) {
    int velho_n = t->numBuckets;
    Tcl_HashEntry **velho = t->buckets;
    t->numBuckets *= 4;
    t->buckets = (Tcl_HashEntry **)Tcl_Alloc((unsigned)((size_t)t->numBuckets * sizeof(Tcl_HashEntry *)));
    memset(t->buckets, 0, (size_t)t->numBuckets * sizeof(Tcl_HashEntry *));
    t->rebuildSize *= 4;
    t->downShift -= 2;
    t->mask = (t->mask << 2) + 3;
    for (int i = 0; i < velho_n; i++)
        for (Tcl_HashEntry *e = velho[i], *n; e; e = n) {
            n = e->nextPtr;
            int j = indice(t, (unsigned)(uintptr_t)e->hash);
            e->nextPtr = t->buckets[j];
            t->buckets[j] = e;
        }
    if (velho != t->staticBuckets) Tcl_Free((char *)velho);
}
static Tcl_HashEntry *hash_acha(Tcl_HashTable *t, const char *k) {
    unsigned h = chave_hash(t, k);
    for (Tcl_HashEntry *e = t->buckets[indice(t, h)]; e; e = e->nextPtr)
        if ((unsigned)(uintptr_t)e->hash == h && chave_igual(t, k, e)) return e;
    return 0;
}
static Tcl_HashEntry *hash_cria(Tcl_HashTable *t, const char *k, int *novo) {
    unsigned h = chave_hash(t, k);
    int i = indice(t, h);
    for (Tcl_HashEntry *e = t->buckets[i]; e; e = e->nextPtr)
        if ((unsigned)(uintptr_t)e->hash == h && chave_igual(t, k, e)) { if (novo) *novo = 0; return e; }
    Tcl_HashEntry *e = aloca_entrada(t, k);
    e->tablePtr = t;
    e->hash = (void *)(uintptr_t)h;
    e->clientData = 0;
    e->nextPtr = t->buckets[i];
    t->buckets[i] = e;
    t->numEntries++;
    if (novo) *novo = 1;
    if (t->numEntries >= t->rebuildSize) reconstroi(t);
    return e;
}
static Tcl_HashEntry *hash_morta(Tcl_HashTable *t, const char *k) { (void)t; (void)k; Tcl_Panic("called Tcl_FindHashEntry on deleted table"); return 0; }
static Tcl_HashEntry *hash_morta_cria(Tcl_HashTable *t, const char *k, int *n) { (void)t; (void)k; (void)n; Tcl_Panic("called Tcl_CreateHashEntry on deleted table"); return 0; }
void Tcl_InitCustomHashTable(Tcl_HashTable *t, int tipo, Tcl_HashKeyType *kt) {
    t->buckets = t->staticBuckets;
    for (int i = 0; i < TCL_SMALL_HASH_TABLE; i++) t->staticBuckets[i] = 0;
    t->numBuckets = TCL_SMALL_HASH_TABLE;
    t->numEntries = 0;
    t->rebuildSize = TCL_SMALL_HASH_TABLE * REBUILD_MULT;
    t->downShift = 28;
    t->mask = 3;
    t->keyType = tipo;
    t->findProc = hash_acha;
    t->createProc = hash_cria;
    t->typePtr = (tipo == TCL_CUSTOM_TYPE_KEYS || tipo == TCL_CUSTOM_PTR_KEYS) ? kt : 0;
}
void Tcl_InitHashTable(Tcl_HashTable *t, int tipo) { Tcl_InitCustomHashTable(t, tipo, 0); }
Tcl_HashEntry *Tcl_FindHashEntry(Tcl_HashTable *t, const char *k) { return t->findProc(t, k); }
Tcl_HashEntry *Tcl_CreateHashEntry(Tcl_HashTable *t, const char *k, int *novo) { return t->createProc(t, k, novo); }
void Tcl_DeleteHashEntry(Tcl_HashEntry *e) {
    Tcl_HashTable *t = e->tablePtr;
    Tcl_HashEntry **b = &t->buckets[indice(t, (unsigned)(uintptr_t)e->hash)];
    for (; *b; b = &(*b)->nextPtr)
        if (*b == e) { *b = e->nextPtr; break; }
    t->numEntries--;
    livra_entrada(t, e);
}
void Tcl_DeleteHashTable(Tcl_HashTable *t) {
    for (int i = 0; i < t->numBuckets; i++)
        for (Tcl_HashEntry *e = t->buckets[i], *n; e; e = n) { n = e->nextPtr; livra_entrada(t, e); }
    if (t->buckets != t->staticBuckets) Tcl_Free((char *)t->buckets);
    t->buckets = t->staticBuckets;
    for (int i = 0; i < TCL_SMALL_HASH_TABLE; i++) t->staticBuckets[i] = 0;
    t->numEntries = 0;
    t->findProc = hash_morta;
    t->createProc = hash_morta_cria;
}
Tcl_HashEntry *Tcl_NextHashEntry(Tcl_HashSearch *s) {
    while (!s->nextEntryPtr) {
        if (s->nextIndex >= s->tablePtr->numBuckets) return 0;
        s->nextEntryPtr = s->tablePtr->buckets[s->nextIndex++];
    }
    Tcl_HashEntry *e = s->nextEntryPtr;
    s->nextEntryPtr = e->nextPtr;
    return e;
}
Tcl_HashEntry *Tcl_FirstHashEntry(Tcl_HashTable *t, Tcl_HashSearch *s) {
    s->tablePtr = t; s->nextIndex = 0; s->nextEntryPtr = 0;
    return Tcl_NextHashEntry(s);
}
/* o texto do Tcl: quantas filas têm 0..9 e 10+ entradas e a média de buscas */
char *Tcl_HashStats(Tcl_HashTable *t) {
    int conta[11] = {0}, maior = 0;
    double media = 0;
    for (int i = 0; i < t->numBuckets; i++) {
        int n = 0;
        for (Tcl_HashEntry *e = t->buckets[i]; e; e = e->nextPtr) n++;
        if (n > maior) maior = n;
        conta[n < 10 ? n : 10]++;
        if (t->numEntries) media += (n + 1.0) * ((double)n / t->numEntries) / 2.0;
    }
    char *r = Tcl_Alloc(1024);
    int o = snprintf(r, 1024, "%d entries in table, %d buckets\n", t->numEntries, t->numBuckets);
    for (int i = 0; i < 10; i++) o += snprintf(r + o, (size_t)(1024 - o), "number of buckets with %d entries: %d\n", i, conta[i]);
    o += snprintf(r + o, (size_t)(1024 - o), "number of buckets with 10 or more entries: %d\n", conta[10]);
    snprintf(r + o, (size_t)(1024 - o), "average search distance for entry: %.1f", media);
    (void)maior;
    return r;
}

/* ================================================================ Tcl_Obj */
static char g_vazio[1];
static void livra_rep(Tcl_Obj *o) {
    if (o->typePtr && o->typePtr->freeIntRepProc) o->typePtr->freeIntRepProc(o);
    o->typePtr = 0;
}
static void livra_bytes(Tcl_Obj *o) { if (o->bytes && o->bytes != g_vazio) Tcl_Free(o->bytes); o->bytes = 0; o->length = 0; }
static void poe_bytes(Tcl_Obj *o, const char *b, int n) {
    if (n <= 0) { o->bytes = g_vazio; o->length = 0; return; }
    o->bytes = Tcl_Alloc((unsigned)n + 1);
    memcpy(o->bytes, b, (size_t)n);
    o->bytes[n] = 0;
    o->length = n;
}
void TclFreeObj(Tcl_Obj *o) {
    if (!o) return;
    livra_rep(o);
    livra_bytes(o);
    free(o);
}
Tcl_Obj *Tcl_NewObj(void) {
    Tcl_Obj *o = calloc(1, sizeof *o);
    if (!o) Tcl_Panic("unable to alloc Tcl_Obj");
    o->bytes = g_vazio;
    return o;
}
Tcl_Obj *Tcl_DbNewObj(const char *a, int l) { (void)a; (void)l; return Tcl_NewObj(); }
void Tcl_DbIncrRefCount(Tcl_Obj *o, const char *a, int l) { (void)a; (void)l; o->refCount++; }
void Tcl_DbDecrRefCount(Tcl_Obj *o, const char *a, int l) { (void)a; (void)l; if (--o->refCount <= 0) TclFreeObj(o); }
int Tcl_DbIsShared(Tcl_Obj *o, const char *a, int l) { (void)a; (void)l; return o->refCount > 1; }
char *Tcl_GetStringFromObj(Tcl_Obj *o, int *n) {
    if (!o->bytes) {
        if (o->typePtr && o->typePtr->updateStringProc) o->typePtr->updateStringProc(o);
        if (!o->bytes) o->bytes = g_vazio, o->length = 0;
    }
    if (n) *n = o->length;
    return o->bytes;
}
char *Tcl_GetString(Tcl_Obj *o) { return Tcl_GetStringFromObj(o, 0); }
void Tcl_InvalidateStringRep(Tcl_Obj *o) { livra_bytes(o); }
Tcl_Obj *Tcl_DuplicateObj(Tcl_Obj *o) {
    Tcl_Obj *d = Tcl_NewObj();
    d->bytes = 0;
    if (!o->bytes) d->bytes = 0;
    else poe_bytes(d, o->bytes, o->length);
    if (o->typePtr) {
        if (o->typePtr->dupIntRepProc) o->typePtr->dupIntRepProc(o, d);
        else { d->internalRep = o->internalRep; d->typePtr = o->typePtr; }
    }
    if (!d->bytes && !d->typePtr) d->bytes = g_vazio;
    return d;
}
static void exige_nao_compartilhado(Tcl_Obj *o, const char *f) { if (o->refCount > 1) Tcl_Panic("%s called with shared object", f); }
Tcl_Obj *Tcl_NewStringObj(const char *b, int n) {
    Tcl_Obj *o = Tcl_NewObj();
    if (b) { if (n < 0) n = (int)strlen(b); poe_bytes(o, b, n); }
    return o;
}
Tcl_Obj *Tcl_DbNewStringObj(const char *b, int n, const char *a, int l) { (void)a; (void)l; return Tcl_NewStringObj(b, n); }
void Tcl_SetStringObj(Tcl_Obj *o, const char *b, int n) {
    exige_nao_compartilhado(o, "Tcl_SetStringObj");
    livra_rep(o);
    livra_bytes(o);
    if (b && n < 0) n = (int)strlen(b);
    poe_bytes(o, b, b ? n : 0);
}
int Tcl_AttemptSetObjLength(Tcl_Obj *o, int n) {
    if (n < 0) return 0;
    exige_nao_compartilhado(o, "Tcl_SetObjLength");
    Tcl_GetString(o);
    livra_rep(o);
    if (o->bytes == g_vazio) {
        char *b = malloc((size_t)n + 1);
        if (!b) return 0;
        memset(b, 0, (size_t)n + 1);
        o->bytes = b;
    } else {
        char *b = realloc(o->bytes, (size_t)n + 1);
        if (!b) return 0;
        if (n > o->length) memset(b + o->length, 0, (size_t)(n - o->length));
        o->bytes = b;
    }
    o->bytes[n] = 0;
    o->length = n;
    return 1;
}
void Tcl_SetObjLength(Tcl_Obj *o, int n) { if (!Tcl_AttemptSetObjLength(o, n)) Tcl_Panic("Tcl_SetObjLength: unable to set length %d", n); }
void Tcl_AppendToObj(Tcl_Obj *o, const char *b, int n) {
    exige_nao_compartilhado(o, "Tcl_AppendToObj");
    if (!b) return;
    if (n < 0) n = (int)strlen(b);
    int velho;
    Tcl_GetStringFromObj(o, &velho);
    livra_rep(o);
    if (!n) return;
    char *nb = o->bytes == g_vazio ? malloc((size_t)velho + (size_t)n + 1) : realloc(o->bytes, (size_t)velho + (size_t)n + 1);
    if (!nb) Tcl_Panic("Tcl_AppendToObj: out of memory");
    memcpy(nb + velho, b, (size_t)n);
    nb[velho + n] = 0;
    o->bytes = nb;
    o->length = velho + n;
}
void Tcl_AppendObjToObj(Tcl_Obj *o, Tcl_Obj *a) {
    int n;
    const char *s = Tcl_GetStringFromObj(a, &n);
    if (o == a) { char *c = Tcl_Alloc((unsigned)n + 1); memcpy(c, s, (size_t)n + 1); Tcl_AppendToObj(o, c, n); Tcl_Free(c); }
    else Tcl_AppendToObj(o, s, n);
}
void Tcl_AppendStringsToObjVA(Tcl_Obj *o, va_list ap) {
    for (;;) { const char *s = va_arg(ap, const char *); if (!s) break; Tcl_AppendToObj(o, s, -1); }
}
void Tcl_AppendStringsToObj(Tcl_Obj *o, ...) { va_list ap; va_start(ap, o); Tcl_AppendStringsToObjVA(o, ap); va_end(ap); }
void Tcl_AppendLimitedToObj(Tcl_Obj *o, const char *b, int n, int limite, const char *reticencias) {
    if (!b) return;
    if (n < 0) n = (int)strlen(b);
    if (!reticencias) reticencias = "...";
    if (n <= limite) { Tcl_AppendToObj(o, b, n); return; }
    int r = (int)strlen(reticencias), k = limite - r;
    if (k < 0) k = 0;
    while (k > 0 && ((unsigned char)b[k] & 0xC0) == 0x80) k--;      /* não corta um caractere no meio */
    Tcl_AppendToObj(o, b, k);
    Tcl_AppendToObj(o, reticencias, r);
}
void Tcl_AppendUnicodeToObj(Tcl_Obj *o, const Tcl_UniChar *u, int n) {
    Tcl_DString ds;
    char *s = Tcl_UniCharToUtfDString(u, n, &ds);
    Tcl_AppendToObj(o, s, ds.length);
    Tcl_DStringFree(&ds);
}
static Tcl_Obj *obj_printf(Tcl_Obj *o, const char *fmt, va_list ap) {
    char pilha[512];
    va_list c;
    va_copy(c, ap);
    int n = vsnprintf(pilha, sizeof pilha, fmt, c);
    va_end(c);
    if (n < 0) return o;
    if ((size_t)n < sizeof pilha) { Tcl_AppendToObj(o, pilha, n); return o; }
    char *b = Tcl_Alloc((unsigned)n + 1);
    vsnprintf(b, (size_t)n + 1, fmt, ap);
    Tcl_AppendToObj(o, b, n);
    Tcl_Free(b);
    return o;
}
Tcl_Obj *Tcl_ObjPrintf(const char *fmt, ...) { va_list ap; va_start(ap, fmt); Tcl_Obj *o = obj_printf(Tcl_NewObj(), fmt, ap); va_end(ap); return o; }
void Tcl_AppendPrintfToObj(Tcl_Obj *o, const char *fmt, ...) { va_list ap; va_start(ap, fmt); obj_printf(o, fmt, ap); va_end(ap); }

/* ---------------------------------------------------------------- registro de tipos */
static Tcl_ObjType *g_tipos[64];
static int g_ntipos;
static unsigned char g_mtipos[64] __attribute__((aligned(16)));
void Tcl_RegisterObjType(Tcl_ObjType *t) {
    if (!t || !t->name) return;
    pthread_mutex_lock(g_mtipos);
    int i = 0;
    for (; i < g_ntipos; i++) if (!strcmp(g_tipos[i]->name, t->name)) break;
    if (i < g_ntipos) g_tipos[i] = t;
    else if (g_ntipos < 64) g_tipos[g_ntipos++] = t;
    pthread_mutex_unlock(g_mtipos);
}
static void tipos_base(void);
Tcl_ObjType *Tcl_GetObjType(const char *nome) {
    tipos_base();
    Tcl_ObjType *r = 0;
    pthread_mutex_lock(g_mtipos);
    for (int i = 0; nome && i < g_ntipos; i++) if (!strcmp(g_tipos[i]->name, nome)) { r = g_tipos[i]; break; }
    pthread_mutex_unlock(g_mtipos);
    return r;
}
int Tcl_ConvertToType(Tcl_Interp *interp, Tcl_Obj *o, Tcl_ObjType *t) {
    if (!o || !t) return TCL_ERROR;
    if (o->typePtr == t) return TCL_OK;
    if (!t->setFromAnyProc) return TCL_ERROR;          /* "can't convert value to type ..." */
    return t->setFromAnyProc(interp, o);
}

/* ---------------------------------------------------------------- números a partir de texto */
static int le_long(const char *s, long *v) {
    char *e;
    while (tcl_branco((unsigned char)*s)) s++;
    if (!*s) return TCL_ERROR;
    const char *ini = s;
    int neg = 0;
    if (*s == '-' || *s == '+') { neg = *s == '-'; s++; }
    unsigned long u;
    int base = 10;
    if (s[0] == '0' && (s[1] == 'x' || s[1] == 'X')) { base = 16; s += 2; }
    else if (s[0] == '0' && (s[1] == 'o' || s[1] == 'O')) { base = 8; s += 2; }
    else if (s[0] == '0' && (s[1] == 'b' || s[1] == 'B')) { base = 2; s += 2; }
    else if (s[0] == '0' && s[1] >= '0' && s[1] <= '7') base = 8;          /* o Tcl 8.5 lê o zero à esquerda como octal */
    if (!*s || hexval((unsigned char)*s) < 0 || hexval((unsigned char)*s) >= base) return TCL_ERROR;
    *__error() = 0;
    u = strtoul(s, &e, base);
    if (*__error()) return TCL_ERROR;
    while (tcl_branco((unsigned char)*e)) e++;
    if (*e || e == ini) return TCL_ERROR;
    *v = neg ? -(long)u : (long)u;
    return TCL_OK;
}
static int le_double(const char *s, double *v) {
    char *e;
    while (tcl_branco((unsigned char)*s)) s++;
    if (!*s) return TCL_ERROR;
    long l;
    if (le_long(s, &l) == TCL_OK) { *v = (double)l; return TCL_OK; }
    double d = strtod(s, &e);
    if (e == s) return TCL_ERROR;
    while (tcl_branco((unsigned char)*e)) e++;
    if (*e) return TCL_ERROR;
    if (d != d) return TCL_ERROR;                     /* "floating point value is Not a Number" */
    *v = d;
    return TCL_OK;
}
static int le_bool(const char *s, int *v) {
    double d;
    if (le_double(s, &d) == TCL_OK) { *v = d != 0; return TCL_OK; }
    char b[8];
    size_t n = strlen(s);
    if (n == 0 || n >= sizeof b) return TCL_ERROR;
    for (size_t i = 0; i <= n; i++) b[i] = (char)(s[i] >= 'A' && s[i] <= 'Z' ? s[i] + 32 : s[i]);
    /* abreviações únicas de true/yes/on e false/no/off; "o" sozinho é ambíguo */
    if (!strncmp(b, "true", n) || !strncmp(b, "yes", n) || (n > 1 && !strncmp(b, "on", n))) { *v = 1; return TCL_OK; }
    if (!strncmp(b, "false", n) || !strncmp(b, "no", n) || (n > 1 && !strncmp(b, "off", n))) { *v = 0; return TCL_OK; }
    return TCL_ERROR;
}
int Tcl_GetInt(Tcl_Interp *interp, const char *s, int *v) {
    long l;
    if (!s || le_long(s, &l) != TCL_OK) { erro_inteiro(interp, s); return TCL_ERROR; }
    if (l < -(long)0x80000000L || l > (long)0xFFFFFFFFL) { erro_msg(interp, "integer value too large to represent", 0); return TCL_ERROR; }
    *v = (int)l;
    return TCL_OK;
}
int Tcl_GetDouble(Tcl_Interp *interp, const char *s, double *v) {
    if (s && le_double(s, v) == TCL_OK) return TCL_OK;
    erro_msg(interp, "expected floating-point number but got \"%s\"", s);
    return TCL_ERROR;
}
int Tcl_GetBoolean(Tcl_Interp *interp, const char *s, int *v) {
    if (s && le_bool(s, v) == TCL_OK) return TCL_OK;
    erro_msg(interp, "expected boolean value but got \"%s\"", s);
    return TCL_ERROR;
}
/* a menor forma que volta ao mesmo double (tcl_precision 0), como o 8.5 escreve: notação fixa para expoentes de -5 a
 * 16 (1000.0, 0.0001, 10000000000000000.0) e científica fora disso, com o expoente sem zeros à esquerda (1e-5, 1e+17) */
void Tcl_PrintDouble(Tcl_Interp *interp, double v, char *dst) {
    (void)interp;
    if (v != v) { memcpy(dst, "NaN", 4); return; }
    if (v > 1.7976931348623157e308) { memcpy(dst, "Inf", 4); return; }
    if (v < -1.7976931348623157e308) { memcpy(dst, "-Inf", 5); return; }
    char b[40];
    int p;
    for (p = 1; p <= 17; p++) {
        snprintf(b, sizeof b, "%.*e", p - 1, v);
        if (strtod(b, 0) == v) break;
    }
    if (p > 17) p = 17;
    /* b = [-]d[.ddd]e±XX: separa os algarismos e o expoente */
    char dig[24];
    int nd = 0, neg = 0;
    const char *c = b;
    if (*c == '-') { neg = 1; c++; }
    for (; *c && *c != 'e'; c++) if (*c >= '0' && *c <= '9' && nd < 20) dig[nd++] = *c;
    int ex = *c == 'e' ? (int)strtol(c + 1, 0, 10) : 0;
    while (nd > 1 && dig[nd - 1] == '0') nd--;
    char *o = dst;
    if (neg) *o++ = '-';
    if (ex < -5 + 1 || ex > 16) {                     /* científica */
        *o++ = dig[0];
        if (nd > 1) { *o++ = '.'; for (int i = 1; i < nd; i++) *o++ = dig[i]; }
        o += snprintf(o, 8, "e%c%d", ex < 0 ? '-' : '+', ex < 0 ? -ex : ex);
    } else if (ex >= 0) {                             /* fixa: parte inteira com zeros, depois os decimais ou .0 */
        for (int i = 0; i <= ex; i++) *o++ = i < nd ? dig[i] : '0';
        *o++ = '.';
        if (nd > ex + 1) for (int i = ex + 1; i < nd; i++) *o++ = dig[i];
        else *o++ = '0';
        *o = 0;
    } else {                                          /* 0.000ddd */
        *o++ = '0'; *o++ = '.';
        for (int i = 0; i < -ex - 1; i++) *o++ = '0';
        for (int i = 0; i < nd; i++) *o++ = dig[i];
        *o = 0;
    }
}

/* ---------------------------------------------------------------- tipo "int" (long; no LP64 o wide é o mesmo) */
static void int_str(Tcl_Obj *o) { char b[32]; int n = snprintf(b, sizeof b, "%ld", o->internalRep.longValue); poe_bytes(o, b, n); }
static int int_de(Tcl_Interp *interp, Tcl_Obj *o);
static Tcl_ObjType g_tipo_int = {"int", 0, 0, int_str, int_de};
static int int_de(Tcl_Interp *interp, Tcl_Obj *o) {
    long v;
    if (o->typePtr == &g_tipo_int) return TCL_OK;
    if (le_long(Tcl_GetString(o), &v) != TCL_OK) { erro_inteiro(interp, Tcl_GetString(o)); return TCL_ERROR; }
    livra_rep(o);
    o->internalRep.longValue = v;
    o->typePtr = &g_tipo_int;
    return TCL_OK;
}
static void poe_long(Tcl_Obj *o, long v) { livra_rep(o); livra_bytes(o); o->internalRep.longValue = v; o->typePtr = &g_tipo_int; }
Tcl_Obj *Tcl_NewLongObj(long v) { Tcl_Obj *o = Tcl_NewObj(); poe_long(o, v); return o; }
Tcl_Obj *Tcl_NewIntObj(int v) { return Tcl_NewLongObj(v); }
Tcl_Obj *Tcl_NewWideIntObj(Tcl_WideInt v) { return Tcl_NewLongObj((long)v); }
Tcl_Obj *Tcl_NewBooleanObj(int v) { return Tcl_NewLongObj(v != 0); }
Tcl_Obj *Tcl_DbNewLongObj(long v, const char *a, int l) { (void)a; (void)l; return Tcl_NewLongObj(v); }
Tcl_Obj *Tcl_DbNewWideIntObj(Tcl_WideInt v, const char *a, int l) { (void)a; (void)l; return Tcl_NewLongObj((long)v); }
Tcl_Obj *Tcl_DbNewBooleanObj(int v, const char *a, int l) { (void)a; (void)l; return Tcl_NewLongObj(v != 0); }
void Tcl_SetLongObj(Tcl_Obj *o, long v) { exige_nao_compartilhado(o, "Tcl_SetLongObj"); poe_long(o, v); }
void Tcl_SetIntObj(Tcl_Obj *o, int v) { exige_nao_compartilhado(o, "Tcl_SetIntObj"); poe_long(o, v); }
void Tcl_SetWideIntObj(Tcl_Obj *o, Tcl_WideInt v) { exige_nao_compartilhado(o, "Tcl_SetWideIntObj"); poe_long(o, (long)v); }
void Tcl_SetBooleanObj(Tcl_Obj *o, int v) { exige_nao_compartilhado(o, "Tcl_SetBooleanObj"); poe_long(o, v != 0); }
int Tcl_GetLongFromObj(Tcl_Interp *interp, Tcl_Obj *o, long *v) {
    if (int_de(interp, o) != TCL_OK) return TCL_ERROR;        /* "expected integer but got ..." */
    *v = o->internalRep.longValue;
    return TCL_OK;
}
int Tcl_GetWideIntFromObj(Tcl_Interp *interp, Tcl_Obj *o, Tcl_WideInt *v) { long l; int r = Tcl_GetLongFromObj(interp, o, &l); if (r == TCL_OK) *v = l; return r; }
int Tcl_GetIntFromObj(Tcl_Interp *interp, Tcl_Obj *o, int *v) {
    long l;
    if (Tcl_GetLongFromObj(interp, o, &l) != TCL_OK) return TCL_ERROR;
    if (l < -(long)0x80000000L || l > (long)0xFFFFFFFFL) { erro_msg(interp, "integer value too large to represent", 0); return TCL_ERROR; }
    *v = (int)l;
    return TCL_OK;
}

/* ---------------------------------------------------------------- tipo "double" */
static void dbl_str(Tcl_Obj *o) { char b[40]; Tcl_PrintDouble(0, o->internalRep.doubleValue, b); poe_bytes(o, b, (int)strlen(b)); }
static int dbl_de(Tcl_Interp *interp, Tcl_Obj *o);
static Tcl_ObjType g_tipo_dbl = {"double", 0, 0, dbl_str, dbl_de};
static int dbl_de(Tcl_Interp *interp, Tcl_Obj *o) {
    double d;
    if (o->typePtr == &g_tipo_dbl) return TCL_OK;
    if (o->typePtr == &g_tipo_int) d = (double)o->internalRep.longValue;
    else if (le_double(Tcl_GetString(o), &d) != TCL_OK) {
        erro_msg(interp, "expected floating-point number but got \"%s\"", Tcl_GetString(o));
        return TCL_ERROR;
    }
    Tcl_GetString(o);
    livra_rep(o);
    o->internalRep.doubleValue = d;
    o->typePtr = &g_tipo_dbl;
    return TCL_OK;
}
Tcl_Obj *Tcl_NewDoubleObj(double v) { Tcl_Obj *o = Tcl_NewObj(); livra_bytes(o); o->internalRep.doubleValue = v; o->typePtr = &g_tipo_dbl; return o; }
Tcl_Obj *Tcl_DbNewDoubleObj(double v, const char *a, int l) { (void)a; (void)l; return Tcl_NewDoubleObj(v); }
void Tcl_SetDoubleObj(Tcl_Obj *o, double v) {
    exige_nao_compartilhado(o, "Tcl_SetDoubleObj");
    livra_rep(o); livra_bytes(o);
    o->internalRep.doubleValue = v; o->typePtr = &g_tipo_dbl;
}
int Tcl_GetDoubleFromObj(Tcl_Interp *interp, Tcl_Obj *o, double *v) {
    if (o->typePtr == &g_tipo_int) { *v = (double)o->internalRep.longValue; return TCL_OK; }
    if (dbl_de(interp, o) != TCL_OK) return TCL_ERROR;        /* "expected floating-point number but got ..." */
    *v = o->internalRep.doubleValue;
    return TCL_OK;
}
int Tcl_GetBooleanFromObj(Tcl_Interp *interp, Tcl_Obj *o, int *v) {
    if (o->typePtr == &g_tipo_int) { *v = o->internalRep.longValue != 0; return TCL_OK; }
    if (o->typePtr == &g_tipo_dbl) { *v = o->internalRep.doubleValue != 0; return TCL_OK; }
    if (le_bool(Tcl_GetString(o), v) == TCL_OK) return TCL_OK;
    erro_msg(interp, "expected boolean value but got \"%s\"", Tcl_GetString(o));
    return TCL_ERROR;
}

/* ---------------------------------------------------------------- tipo "list" */
typedef struct { int n, cap; Tcl_Obj **v; } lista_t;
static lista_t *LST(Tcl_Obj *o) { return (lista_t *)o->internalRep.twoPtrValue.ptr1; }
static void lst_livra(Tcl_Obj *o) {
    lista_t *l = LST(o);
    if (!l) return;
    for (int i = 0; i < l->n; i++) { Tcl_Obj *e = l->v[i]; if (--e->refCount <= 0) TclFreeObj(e); }
    free(l->v);
    free(l);
    o->internalRep.twoPtrValue.ptr1 = 0;
}
static lista_t *lst_nova(int cap) {
    lista_t *l = calloc(1, sizeof *l);
    if (!l) Tcl_Panic("list: out of memory");
    l->cap = cap > 4 ? cap : 4;
    l->v = calloc((size_t)l->cap, sizeof(Tcl_Obj *));
    if (!l->v) Tcl_Panic("list: out of memory");
    return l;
}
static void lst_dup(Tcl_Obj *src, Tcl_Obj *d);
static void lst_str(Tcl_Obj *o);
static int lst_de(Tcl_Interp *interp, Tcl_Obj *o);
static Tcl_ObjType g_tipo_lista = {"list", lst_livra, lst_dup, lst_str, lst_de};
static void lst_dup(Tcl_Obj *src, Tcl_Obj *d) {
    lista_t *a = LST(src), *b = lst_nova(a->n);
    for (int i = 0; i < a->n; i++) { b->v[i] = a->v[i]; b->v[i]->refCount++; }
    b->n = a->n;
    d->internalRep.twoPtrValue.ptr1 = b;
    d->internalRep.twoPtrValue.ptr2 = 0;
    d->typePtr = &g_tipo_lista;
}
static void lst_str(Tcl_Obj *o) {
    lista_t *l = LST(o);
    if (!l->n) { o->bytes = g_vazio; o->length = 0; return; }
    int *fl = (int *)Tcl_Alloc((unsigned)((size_t)l->n * sizeof(int)));
    int total = 1;
    for (int i = 0; i < l->n; i++) {
        int n;
        const char *s = Tcl_GetStringFromObj(l->v[i], &n);
        total += Tcl_ScanCountedElement(s, n, &fl[i]) + 1;
    }
    char *b = Tcl_Alloc((unsigned)total), *p = b;
    for (int i = 0; i < l->n; i++) {
        int n;
        const char *s = Tcl_GetStringFromObj(l->v[i], &n);
        if (i) *p++ = ' ';
        p += Tcl_ConvertCountedElement(s, n, p, fl[i] | (i ? TCL_DONT_QUOTE_HASH : 0));
    }
    *p = 0;
    Tcl_Free((char *)fl);
    o->bytes = b;
    o->length = (int)(p - b);
}
static int lst_de(Tcl_Interp *interp, Tcl_Obj *o) {
    if (o->typePtr == &g_tipo_lista) return TCL_OK;
    int n;
    const char *s = Tcl_GetStringFromObj(o, &n), *lim = s + n;
    lista_t *l = lst_nova(8);
    while (s < lim) {
        const char *e, *prox;
        int t, ch;
        const char *onde;
        int r = acha_elem(s, lim, &e, &prox, &t, &ch, &onde);
        if (r != TCL_OK) {
            erro_lista(interp, r, onde, lim);
            for (int i = 0; i < l->n; i++) if (--l->v[i]->refCount <= 0) TclFreeObj(l->v[i]);
            free(l->v); free(l);
            return TCL_ERROR;
        }
        if (e == lim && prox == lim) { const char *q = s; while (q < lim && tcl_branco((unsigned char)*q)) q++; if (q == lim) break; }
        char *buf = Tcl_Alloc((unsigned)t + 1);
        int k = copia_elem(e, t, buf, ch);
        Tcl_Obj *el = Tcl_NewStringObj(buf, k);
        Tcl_Free(buf);
        if (l->n == l->cap) { l->cap *= 2; l->v = realloc(l->v, (size_t)l->cap * sizeof(Tcl_Obj *)); if (!l->v) Tcl_Panic("list: out of memory"); }
        el->refCount++;
        l->v[l->n++] = el;
        s = prox;
    }
    Tcl_GetString(o);
    livra_rep(o);
    o->internalRep.twoPtrValue.ptr1 = l;
    o->internalRep.twoPtrValue.ptr2 = 0;
    o->typePtr = &g_tipo_lista;
    return TCL_OK;
}
static void lst_poe(Tcl_Obj *o, int objc, Tcl_Obj *const objv[]) {
    livra_rep(o);
    livra_bytes(o);
    lista_t *l = lst_nova(objc);
    for (int i = 0; i < objc; i++) { l->v[i] = objv[i]; objv[i]->refCount++; }
    l->n = objc > 0 ? objc : 0;
    o->internalRep.twoPtrValue.ptr1 = l;
    o->internalRep.twoPtrValue.ptr2 = 0;
    o->typePtr = &g_tipo_lista;
    if (!l->n) o->bytes = g_vazio;
}
Tcl_Obj *Tcl_NewListObj(int objc, Tcl_Obj *const objv[]) { Tcl_Obj *o = Tcl_NewObj(); lst_poe(o, objc, objv); return o; }
Tcl_Obj *Tcl_DbNewListObj(int objc, Tcl_Obj *const objv[], const char *a, int l) { (void)a; (void)l; return Tcl_NewListObj(objc, objv); }
void Tcl_SetListObj(Tcl_Obj *o, int objc, Tcl_Obj *const objv[]) { exige_nao_compartilhado(o, "Tcl_SetListObj"); lst_poe(o, objc, objv); }
int Tcl_ListObjGetElements(Tcl_Interp *interp, Tcl_Obj *o, int *objc, Tcl_Obj ***objv) {
    if (lst_de(interp, o) != TCL_OK) return TCL_ERROR;
    *objc = LST(o)->n;
    *objv = LST(o)->v;
    return TCL_OK;
}
int Tcl_ListObjLength(Tcl_Interp *interp, Tcl_Obj *o, int *n) {
    if (lst_de(interp, o) != TCL_OK) return TCL_ERROR;
    *n = LST(o)->n;
    return TCL_OK;
}
int Tcl_ListObjIndex(Tcl_Interp *interp, Tcl_Obj *o, int i, Tcl_Obj **r) {
    if (lst_de(interp, o) != TCL_OK) return TCL_ERROR;
    *r = i >= 0 && i < LST(o)->n ? LST(o)->v[i] : 0;
    return TCL_OK;
}
int Tcl_ListObjReplace(Tcl_Interp *interp, Tcl_Obj *o, int primeiro, int conta, int objc, Tcl_Obj *const objv[]) {
    exige_nao_compartilhado(o, "Tcl_ListObjReplace");
    if (lst_de(interp, o) != TCL_OK) return TCL_ERROR;
    lista_t *l = LST(o);
    if (primeiro < 0) primeiro = 0;
    if (primeiro > l->n) primeiro = l->n;
    if (conta < 0) conta = 0;
    if (primeiro + conta > l->n) conta = l->n - primeiro;
    if (objc < 0) objc = 0;
    for (int i = 0; i < objc; i++) objv[i]->refCount++;          /* antes de soltar: objv pode conter os mesmos */
    for (int i = primeiro; i < primeiro + conta; i++) if (--l->v[i]->refCount <= 0) TclFreeObj(l->v[i]);
    int novo_n = l->n - conta + objc;
    if (novo_n > l->cap) {
        int nc = novo_n * 2;
        Tcl_Obj **v = realloc(l->v, (size_t)nc * sizeof(Tcl_Obj *));
        if (!v) Tcl_Panic("list: out of memory");
        l->v = v; l->cap = nc;
    }
    memmove(l->v + primeiro + objc, l->v + primeiro + conta, (size_t)(l->n - primeiro - conta) * sizeof(Tcl_Obj *));
    for (int i = 0; i < objc; i++) l->v[primeiro + i] = objv[i];
    l->n = novo_n;
    livra_bytes(o);
    return TCL_OK;
}
int Tcl_ListObjAppendElement(Tcl_Interp *interp, Tcl_Obj *o, Tcl_Obj *e) {
    exige_nao_compartilhado(o, "Tcl_ListObjAppendElement");
    if (lst_de(interp, o) != TCL_OK) return TCL_ERROR;
    Tcl_Obj *v[1] = {e};
    return Tcl_ListObjReplace(interp, o, LST(o)->n, 0, 1, v);
}
int Tcl_ListObjAppendList(Tcl_Interp *interp, Tcl_Obj *o, Tcl_Obj *outra) {
    exige_nao_compartilhado(o, "Tcl_ListObjAppendList");
    int n;
    Tcl_Obj **v;
    if (lst_de(interp, o) != TCL_OK || Tcl_ListObjGetElements(interp, outra, &n, &v) != TCL_OK) return TCL_ERROR;
    return Tcl_ListObjReplace(interp, o, LST(o)->n, 0, n, v);
}
Tcl_Obj *Tcl_ConcatObj(int objc, Tcl_Obj *const objv[]) {
    const char **s = objc > 0 ? (const char **)Tcl_Alloc((unsigned)((size_t)objc * sizeof(char *))) : 0;
    for (int i = 0; i < objc; i++) s[i] = Tcl_GetString(objv[i]);
    char *r = Tcl_Concat(objc, s);
    Tcl_Obj *o = Tcl_NewStringObj(r, -1);
    Tcl_Free(r);
    if (s) Tcl_Free((char *)s);
    return o;
}
int Tcl_AppendAllObjTypes(Tcl_Interp *interp, Tcl_Obj *o) {
    tipos_base();
    pthread_mutex_lock(g_mtipos);
    int n = g_ntipos;
    Tcl_ObjType *t[64];
    memcpy(t, g_tipos, (size_t)n * sizeof t[0]);
    pthread_mutex_unlock(g_mtipos);
    for (int i = 0; i < n; i++) if (Tcl_ListObjAppendElement(interp, o, Tcl_NewStringObj(t[i]->name, -1)) != TCL_OK) return TCL_ERROR;
    return TCL_OK;
}

/* ---------------------------------------------------------------- tipo "bytearray" */
typedef struct { int n, cap; unsigned char b[1]; } bytes_t;
static bytes_t *BYT(Tcl_Obj *o) { return (bytes_t *)o->internalRep.otherValuePtr; }
static void byt_livra(Tcl_Obj *o) { free(BYT(o)); o->internalRep.otherValuePtr = 0; }
static bytes_t *byt_novo(int n) { bytes_t *b = malloc(sizeof(bytes_t) + (size_t)(n > 0 ? n : 1)); if (!b) Tcl_Panic("bytearray: out of memory"); b->n = n; b->cap = n; return b; }
static void byt_dup(Tcl_Obj *s, Tcl_Obj *d);
static void byt_str(Tcl_Obj *o);
static int byt_de(Tcl_Interp *interp, Tcl_Obj *o);
static Tcl_ObjType g_tipo_bytes = {"bytearray", byt_livra, byt_dup, byt_str, byt_de};
static void byt_dup(Tcl_Obj *s, Tcl_Obj *d) {
    bytes_t *a = BYT(s), *b = byt_novo(a->n);
    memcpy(b->b, a->b, (size_t)a->n);
    d->internalRep.otherValuePtr = b;
    d->typePtr = &g_tipo_bytes;
}
static void byt_str(Tcl_Obj *o) {
    bytes_t *a = BYT(o);
    char *s = Tcl_Alloc((unsigned)(a->n * 2 + 1)), *p = s;
    for (int i = 0; i < a->n; i++) p += Tcl_UniCharToUtf(a->b[i], p);
    *p = 0;
    o->bytes = s;
    o->length = (int)(p - s);
}
static int byt_de(Tcl_Interp *interp, Tcl_Obj *o) {
    (void)interp;
    if (o->typePtr == &g_tipo_bytes) return TCL_OK;
    int n;
    const char *s = Tcl_GetStringFromObj(o, &n), *lim = s + n;
    bytes_t *b = byt_novo(n);
    int k = 0;
    while (s < lim) { Tcl_UniChar c; s += Tcl_UtfToUniChar(s, &c); b->b[k++] = (unsigned char)c; }
    b->n = k;
    livra_rep(o);
    o->internalRep.otherValuePtr = b;
    o->typePtr = &g_tipo_bytes;
    return TCL_OK;
}
static void byt_poe(Tcl_Obj *o, const unsigned char *b, int n) {
    livra_rep(o); livra_bytes(o);
    if (n < 0) n = 0;
    bytes_t *a = byt_novo(n);
    if (b && n) memcpy(a->b, b, (size_t)n);
    else memset(a->b, 0, (size_t)n);
    o->internalRep.otherValuePtr = a;
    o->typePtr = &g_tipo_bytes;
}
Tcl_Obj *Tcl_NewByteArrayObj(const unsigned char *b, int n) { Tcl_Obj *o = Tcl_NewObj(); byt_poe(o, b, n); return o; }
Tcl_Obj *Tcl_DbNewByteArrayObj(const unsigned char *b, int n, const char *a, int l) { (void)a; (void)l; return Tcl_NewByteArrayObj(b, n); }
void Tcl_SetByteArrayObj(Tcl_Obj *o, const unsigned char *b, int n) { exige_nao_compartilhado(o, "Tcl_SetByteArrayObj"); byt_poe(o, b, n); }
unsigned char *Tcl_GetByteArrayFromObj(Tcl_Obj *o, int *n) {
    byt_de(0, o);
    if (n) *n = BYT(o)->n;
    return BYT(o)->b;
}
unsigned char *Tcl_SetByteArrayLength(Tcl_Obj *o, int n) {
    exige_nao_compartilhado(o, "Tcl_SetByteArrayLength");
    byt_de(0, o);
    if (n < 0) n = 0;
    bytes_t *a = BYT(o);
    if (n > a->cap) {
        bytes_t *b = realloc(a, sizeof(bytes_t) + (size_t)n);
        if (!b) Tcl_Panic("bytearray: out of memory");
        memset(b->b + b->n, 0, (size_t)(n - b->n));
        b->cap = n;
        a = b;
        o->internalRep.otherValuePtr = a;
    }
    a->n = n;
    livra_bytes(o);
    return a->b;
}

/* ---------------------------------------------------------------- tipo "string" (Unicode) */
typedef struct { int n; Tcl_UniChar u[1]; } uni_t;
static uni_t *UNI(Tcl_Obj *o) { return (uni_t *)o->internalRep.twoPtrValue.ptr1; }
static void uni_livra(Tcl_Obj *o) { free(UNI(o)); o->internalRep.twoPtrValue.ptr1 = 0; }
static void uni_dup(Tcl_Obj *s, Tcl_Obj *d);
static void uni_str(Tcl_Obj *o);
static int uni_de(Tcl_Interp *interp, Tcl_Obj *o);
static Tcl_ObjType g_tipo_uni = {"string", uni_livra, uni_dup, uni_str, uni_de};
static uni_t *uni_novo(int n) { uni_t *u = malloc(sizeof(uni_t) + (size_t)n * sizeof(Tcl_UniChar)); if (!u) Tcl_Panic("string: out of memory"); u->n = n; u->u[n] = 0; return u; }
static void uni_dup(Tcl_Obj *s, Tcl_Obj *d) {
    uni_t *a = UNI(s), *b = uni_novo(a->n);
    memcpy(b->u, a->u, (size_t)a->n * sizeof(Tcl_UniChar));
    d->internalRep.twoPtrValue.ptr1 = b;
    d->typePtr = &g_tipo_uni;
}
static void uni_str(Tcl_Obj *o) {
    uni_t *a = UNI(o);
    char *s = Tcl_Alloc((unsigned)(a->n * TCL_UTF_MAX + 1)), *p = s;
    for (int i = 0; i < a->n; i++) p += Tcl_UniCharToUtf(a->u[i], p);
    *p = 0;
    o->bytes = s;
    o->length = (int)(p - s);
}
static int uni_de(Tcl_Interp *interp, Tcl_Obj *o) {
    (void)interp;
    if (o->typePtr == &g_tipo_uni) return TCL_OK;
    int n;
    const char *s = Tcl_GetStringFromObj(o, &n), *lim = s + n;
    uni_t *u = uni_novo(Tcl_NumUtfChars(s, n));
    int k = 0;
    while (s < lim) {
        if (Tcl_UtfCharComplete(s, (int)(lim - s))) s += Tcl_UtfToUniChar(s, &u->u[k]);
        else u->u[k] = (unsigned char)*s++;
        k++;
    }
    u->n = k;
    u->u[k] = 0;
    livra_rep(o);
    o->internalRep.twoPtrValue.ptr1 = u;
    o->typePtr = &g_tipo_uni;
    return TCL_OK;
}
static void uni_poe(Tcl_Obj *o, const Tcl_UniChar *u, int n) {
    livra_rep(o); livra_bytes(o);
    if (n < 0) n = u ? Tcl_UniCharLen(u) : 0;
    uni_t *a = uni_novo(n);
    if (n) memcpy(a->u, u, (size_t)n * sizeof(Tcl_UniChar));
    o->internalRep.twoPtrValue.ptr1 = a;
    o->typePtr = &g_tipo_uni;
}
Tcl_Obj *Tcl_NewUnicodeObj(const Tcl_UniChar *u, int n) { Tcl_Obj *o = Tcl_NewObj(); uni_poe(o, u, n); return o; }
void Tcl_SetUnicodeObj(Tcl_Obj *o, const Tcl_UniChar *u, int n) { exige_nao_compartilhado(o, "Tcl_SetUnicodeObj"); uni_poe(o, u, n); }
Tcl_UniChar *Tcl_GetUnicodeFromObj(Tcl_Obj *o, int *n) {
    uni_de(0, o);
    if (n) *n = UNI(o)->n;
    return UNI(o)->u;
}
Tcl_UniChar *Tcl_GetUnicode(Tcl_Obj *o) { return Tcl_GetUnicodeFromObj(o, 0); }
int Tcl_GetCharLength(Tcl_Obj *o) {
    if (o->typePtr == &g_tipo_uni) return UNI(o)->n;
    if (o->typePtr == &g_tipo_bytes && !o->bytes) return BYT(o)->n;
    int n;
    const char *s = Tcl_GetStringFromObj(o, &n);
    return Tcl_NumUtfChars(s, n);
}
Tcl_UniChar Tcl_GetUniChar(Tcl_Obj *o, int i) {
    if (o->typePtr == &g_tipo_bytes && !o->bytes) return i >= 0 && i < BYT(o)->n ? BYT(o)->b[i] : 0;
    uni_de(0, o);
    return i >= 0 && i < UNI(o)->n ? UNI(o)->u[i] : 0;
}
Tcl_Obj *Tcl_GetRange(Tcl_Obj *o, int primeiro, int ultimo) {
    uni_de(0, o);
    uni_t *u = UNI(o);
    if (primeiro < 0) primeiro = 0;
    if (ultimo >= u->n) ultimo = u->n - 1;
    if (ultimo < primeiro) return Tcl_NewObj();
    return Tcl_NewUnicodeObj(u->u + primeiro, ultimo - primeiro + 1);
}
static int g_tipos_ok;
static void tipos_base(void) {
    if (g_tipos_ok) return;
    g_tipos_ok = 1;
    Tcl_RegisterObjType(&g_tipo_int);
    Tcl_RegisterObjType(&g_tipo_dbl);
    Tcl_RegisterObjType(&g_tipo_lista);
    Tcl_RegisterObjType(&g_tipo_bytes);
    Tcl_RegisterObjType(&g_tipo_uni);
}

/* ---------------------------------------------------------------- tabela de hash com chaves Tcl_Obj */
static unsigned objh_hash(Tcl_HashTable *t, void *k) { (void)t; return hash_str(Tcl_GetString((Tcl_Obj *)k)); }
static int objh_igual(void *k, Tcl_HashEntry *e) {
    Tcl_Obj *a = k, *b = e->key.objPtr;
    if (a == b) return 1;
    int na, nb;
    const char *sa = Tcl_GetStringFromObj(a, &na), *sb = Tcl_GetStringFromObj(b, &nb);
    return na == nb && !memcmp(sa, sb, (size_t)na);
}
static Tcl_HashEntry *objh_aloca(Tcl_HashTable *t, void *k) {
    (void)t;
    Tcl_HashEntry *e = (Tcl_HashEntry *)Tcl_Alloc(sizeof(Tcl_HashEntry));
    e->key.objPtr = k;
    ((Tcl_Obj *)k)->refCount++;
    return e;
}
static void objh_livra(Tcl_HashEntry *e) { Tcl_Obj *o = e->key.objPtr; if (--o->refCount <= 0) TclFreeObj(o); Tcl_Free((char *)e); }
static Tcl_HashKeyType g_chave_obj = {1, 0, objh_hash, objh_igual, objh_aloca, objh_livra};
void Tcl_InitObjHashTable(Tcl_HashTable *t) { Tcl_InitCustomHashTable(t, TCL_CUSTOM_PTR_KEYS, &g_chave_obj); }

/* ---------------------------------------------------------------- Tcl_GetIndexFromObj */
int Tcl_GetIndexFromObjStruct(Tcl_Interp *interp, Tcl_Obj *o, const void *tabela, int passo, const char *msg, int flags, int *idx) {
    if (!o || !tabela || passo <= 0) return TCL_ERROR;
    const char *chave = Tcl_GetString(o);
    int achou = -1, n = (int)strlen(chave);
    const char *const *e = tabela;
    for (int i = 0; *e; i++, e = (const char *const *)((const char *)e + passo)) {
        if (!strcmp(*e, chave)) { *idx = i; return TCL_OK; }
        if (!(flags & TCL_EXACT) && n && !strncmp(*e, chave, (size_t)n)) {
            if (achou >= 0) achou = -2;                /* abreviação ambígua */
            else if (achou == -1) achou = i;
        }
    }
    if (achou >= 0) { *idx = achou; return TCL_OK; }
    if (interp) {                                     /* bad|ambiguous option "x": must be a, b, or c */
        Tcl_Obj *m = Tcl_ObjPrintf("%s %s \"%s\": must be ", achou == -2 ? "ambiguous" : "bad", msg ? msg : "option", chave);
        int total = 0;
        for (e = tabela; *e; e = (const char *const *)((const char *)e + passo)) total++;
        int i = 0;
        for (e = tabela; *e; e = (const char *const *)((const char *)e + passo), i++) {
            if (i > 0) Tcl_AppendToObj(m, i == total - 1 ? (total > 2 ? ", or " : " or ") : ", ", -1);
            Tcl_AppendToObj(m, *e, -1);
        }
        Tcl_SetObjResult(interp, m);
    }
    return TCL_ERROR;
}
int Tcl_GetIndexFromObj(Tcl_Interp *interp, Tcl_Obj *o, const char *const *tabela, const char *msg, int flags, int *idx) {
    return Tcl_GetIndexFromObjStruct(interp, o, tabela, (int)sizeof(char *), msg, flags, idx);
}

/* ================================================================ tempo, versão, errno, sinais */
void Tcl_GetTime(Tcl_Time *t) {
    struct { long sec; int usec; } tv = {0, 0};
    gettimeofday(&tv, 0);
    t->sec = tv.sec;
    t->usec = tv.usec;
}
void Tcl_Sleep(int ms) { if (ms > 0) usleep((unsigned)ms * 1000u); }
void Tcl_GetVersion(int *maj, int *min, int *patch, int *tipo) {
    if (maj) *maj = 8;
    if (min) *min = 5;
    if (patch) *patch = 9;
    if (tipo) *tipo = 2;                              /* TCL_FINAL_RELEASE */
}
int Tcl_GetErrno(void) { return *__error(); }
void Tcl_SetErrno(int e) { *__error() = e; }
/* números de errno do macOS */
static const struct { int n; const char *nome; } g_errnos[] = {
    {1, "EPERM"}, {2, "ENOENT"}, {3, "ESRCH"}, {4, "EINTR"}, {5, "EIO"}, {6, "ENXIO"}, {7, "E2BIG"}, {8, "ENOEXEC"},
    {9, "EBADF"}, {10, "ECHILD"}, {11, "EDEADLK"}, {12, "ENOMEM"}, {13, "EACCES"}, {14, "EFAULT"}, {15, "ENOTBLK"},
    {16, "EBUSY"}, {17, "EEXIST"}, {18, "EXDEV"}, {19, "ENODEV"}, {20, "ENOTDIR"}, {21, "EISDIR"}, {22, "EINVAL"},
    {23, "ENFILE"}, {24, "EMFILE"}, {25, "ENOTTY"}, {26, "ETXTBSY"}, {27, "EFBIG"}, {28, "ENOSPC"}, {29, "ESPIPE"},
    {30, "EROFS"}, {31, "EMLINK"}, {32, "EPIPE"}, {33, "EDOM"}, {34, "ERANGE"}, {35, "EAGAIN"}, {36, "EINPROGRESS"},
    {37, "EALREADY"}, {38, "ENOTSOCK"}, {39, "EDESTADDRREQ"}, {40, "EMSGSIZE"}, {41, "EPROTOTYPE"}, {42, "ENOPROTOOPT"},
    {43, "EPROTONOSUPPORT"}, {44, "ESOCKTNOSUPPORT"}, {45, "ENOTSUP"}, {46, "EPFNOSUPPORT"}, {47, "EAFNOSUPPORT"},
    {48, "EADDRINUSE"}, {49, "EADDRNOTAVAIL"}, {50, "ENETDOWN"}, {51, "ENETUNREACH"}, {52, "ENETRESET"},
    {53, "ECONNABORTED"}, {54, "ECONNRESET"}, {55, "ENOBUFS"}, {56, "EISCONN"}, {57, "ENOTCONN"}, {58, "ESHUTDOWN"},
    {59, "ETOOMANYREFS"}, {60, "ETIMEDOUT"}, {61, "ECONNREFUSED"}, {62, "ELOOP"}, {63, "ENAMETOOLONG"},
    {64, "EHOSTDOWN"}, {65, "EHOSTUNREACH"}, {66, "ENOTEMPTY"}, {67, "EPROCLIM"}, {68, "EUSERS"}, {69, "EDQUOT"},
    {70, "ESTALE"}, {71, "EREMOTE"}, {77, "ENOLCK"}, {78, "ENOSYS"}, {79, "EFTYPE"}, {80, "EAUTH"}, {81, "ENEEDAUTH"},
    {84, "EOVERFLOW"}, {89, "ECANCELED"}, {90, "EIDRM"}, {91, "ENOMSG"}, {92, "EILSEQ"}, {93, "ENOATTR"},
    {94, "EBADMSG"}, {95, "EMULTIHOP"}, {96, "ENODATA"}, {97, "ENOLINK"}, {98, "ENOSR"}, {99, "ENOSTR"},
    {100, "EPROTO"}, {101, "ETIME"}, {102, "EOPNOTSUPP"}, {0, 0}};
const char *Tcl_ErrnoId(void) {
    int e = *__error();
    for (int i = 0; g_errnos[i].nome; i++) if (g_errnos[i].n == e) return g_errnos[i].nome;
    return "unknown error";
}
const char *Tcl_ErrnoMsg(int e) {
    const char *m = strerror(e);
    return m ? m : "unknown error";
}
const char *Tcl_PosixError(Tcl_Interp *interp) { (void)interp; return Tcl_ErrnoMsg(*__error()); }
static const char *const g_sinais[][2] = {
    {"", ""}, {"SIGHUP", "hangup"}, {"SIGINT", "interrupt"}, {"SIGQUIT", "quit signal"}, {"SIGILL", "illegal instruction"},
    {"SIGTRAP", "trace trap"}, {"SIGABRT", "SIGABRT"}, {"SIGEMT", "EMT trap"}, {"SIGFPE", "floating-point exception"},
    {"SIGKILL", "kill signal"}, {"SIGBUS", "bus error"}, {"SIGSEGV", "segmentation violation"},
    {"SIGSYS", "bad argument to system call"}, {"SIGPIPE", "write on pipe with no readers"}, {"SIGALRM", "alarm clock"},
    {"SIGTERM", "software termination signal"}, {"SIGURG", "urgent I/O condition"}, {"SIGSTOP", "stop"},
    {"SIGTSTP", "stop signal from tty"}, {"SIGCONT", "continue after stop"}, {"SIGCHLD", "child status changed"},
    {"SIGTTIN", "background tty read"}, {"SIGTTOU", "background tty write"}, {"SIGIO", "input/output possible on file"},
    {"SIGXCPU", "exceeded CPU time limit"}, {"SIGXFSZ", "exceeded file size limit"}, {"SIGVTALRM", "virtual time alarm"},
    {"SIGPROF", "profiling timer expired"}, {"SIGWINCH", "window changed"}, {"SIGINFO", "information request"},
    {"SIGUSR1", "user-defined signal 1"}, {"SIGUSR2", "user-defined signal 2"}};
const char *Tcl_SignalId(int s) { return s > 0 && s < 32 ? g_sinais[s][0] : "unknown signal"; }
const char *Tcl_SignalMsg(int s) { return s > 0 && s < 32 ? g_sinais[s][1] : "unknown signal"; }

/* ================================================================ ambiente, executável, caminhos */
int Tcl_PutEnv(const char *atrib) {
    if (!atrib) return 0;
    const char *ig = strchr(atrib, '=');
    if (!ig || ig == atrib) return 0;
    char nome[256];
    size_t n = (size_t)(ig - atrib);
    if (n >= sizeof nome) return 0;
    memcpy(nome, atrib, n);
    nome[n] = 0;
    if (!ig[1]) unsetenv(nome);
    else setenv(nome, ig + 1, 1);
    return 0;
}
const char *Tcl_GetHostName(void) {
    static char nome[256];
    if (!nome[0] && gethostname(nome, sizeof nome - 1) != 0) memcpy(nome, "localhost", 10);
    return nome;
}
static char *g_exe;
static char *strdup_(const char *t) { size_t n = strlen(t) + 1; char *r = malloc(n); if (r) memcpy(r, t, n); return r; }
void Tcl_FindExecutable(const char *argv0) {
    char r[1024];
    if (!argv0 || !*argv0) return;
    if (strchr(argv0, '/')) { if (realpath(argv0, r)) { free(g_exe); g_exe = strdup_(r); } return; }
    const char *path = getenv("PATH");
    if (!path) path = "/usr/bin:/bin";
    while (*path) {
        const char *fim = strchr(path, ':');
        size_t n = fim ? (size_t)(fim - path) : strlen(path);
        char cand[1024];
        if (n + strlen(argv0) + 2 < sizeof cand) {
            if (n) { memcpy(cand, path, n); cand[n] = '/'; memcpy(cand + n + 1, argv0, strlen(argv0) + 1); }
            else memcpy(cand, argv0, strlen(argv0) + 1);
            if (access(cand, 1) == 0 && realpath(cand, r)) { free(g_exe); g_exe = strdup_(r); return; }   /* X_OK */
        }
        if (!fim) break;
        path = fim + 1;
    }
}
const char *Tcl_GetNameOfExecutable(void) { return g_exe; }
char *Tcl_GetCwd(Tcl_Interp *interp, Tcl_DString *ds) {
    (void)interp;
    char b[1024];
    if (!getcwd(b, sizeof b)) return 0;               /* "error getting working directory name: ..." */
    Tcl_DStringInit(ds);
    Tcl_DStringAppend(ds, b, -1);
    return ds->string;
}
int Tcl_Chdir(const char *d) { return chdir(d); }
int Tcl_Access(const char *p, int modo) { return access(p, modo); }
int Tcl_Stat(const char *p, void *st) { return stat(p, st); }
int Tcl_GetPathType(const char *p) { return p && (p[0] == '/' || p[0] == '~') ? TCL_PATH_ABSOLUTE : TCL_PATH_RELATIVE; }
char *Tcl_JoinPath(int argc, const char *const *argv, Tcl_DString *ds) {
    int ini = ds->length;
    for (int i = 0; i < argc; i++) {
        const char *c = argv[i];
        if (!c || !*c) continue;
        if (c[0] == '/' || c[0] == '~') Tcl_DStringSetLength(ds, ini);         /* componente absoluto recomeça */
        else if (ds->length > ini && ds->string[ds->length - 1] != '/') Tcl_DStringAppend(ds, "/", 1);
        const char *p = c;
        while (*p) {                                  /* junta barras repetidas e tira a do fim */
            if (*p == '/') {
                while (p[1] == '/') p++;
                if (!p[1] && ds->length > ini) break;
                if (ds->length == ini || ds->string[ds->length - 1] != '/') Tcl_DStringAppend(ds, "/", 1);
                p++;
                continue;
            }
            Tcl_DStringAppend(ds, p, 1);
            p++;
        }
    }
    return ds->string;
}
void Tcl_SplitPath(const char *path, int *argc, const char ***argv) {
    if (!path) path = "";
    size_t L = strlen(path);
    int n = path[0] == '/' ? 1 : 0;
    for (const char *p = path; *p;) {
        while (*p == '/') p++;
        if (!*p) break;
        n++;
        while (*p && *p != '/') p++;
    }
    char **v = (char **)Tcl_Alloc((unsigned)((size_t)(n + 1) * sizeof(char *) + L + 2 * (size_t)n + 2));
    char *d = (char *)(v + n + 1);
    int k = 0;
    if (path[0] == '/') { v[k++] = d; *d++ = '/'; *d++ = 0; }
    for (const char *p = path; *p;) {
        while (*p == '/') p++;
        if (!*p) break;
        const char *ini = p;
        while (*p && *p != '/') p++;
        v[k++] = d;
        if (k > 1 && ini[0] == '~') *d++ = '.', *d++ = '/';    /* um ~ no meio não é o diretório de casa */
        memcpy(d, ini, (size_t)(p - ini));
        d += p - ini;
        *d++ = 0;
    }
    v[k] = 0;
    *argc = k;
    *argv = (const char **)v;
}
char *Tcl_TranslateFileName(Tcl_Interp *interp, const char *nome, Tcl_DString *ds) {
    (void)interp;
    Tcl_DStringInit(ds);
    if (!nome) return 0;
    if (nome[0] == '~' && (nome[1] == '/' || !nome[1])) {
        const char *casa = getenv("HOME");
        if (!casa) return 0;                          /* "couldn't find HOME environment variable to expand path" */
        Tcl_DStringAppend(ds, casa, -1);
        Tcl_DStringAppend(ds, nome + 1, -1);
        return ds->string;
    }
    if (nome[0] == '~') return 0;                     /* ~usuario: sem base de usuários no mOS ("user ... doesn't exist") */
    Tcl_DStringAppend(ds, nome, -1);
    return ds->string;
}

/* ================================================================ saída */
typedef void (*tcl_saida_fn)(ClientData);
typedef struct saida_s { tcl_saida_fn f; ClientData d; struct saida_s *prox; } saida_t;
static saida_t *g_saidas;
static unsigned char g_msaida[64] __attribute__((aligned(16)));
static void (*g_proc_saida)(ClientData);
static void *g_chave_saidas_thread;
void Tcl_CreateExitHandler(tcl_saida_fn f, ClientData d) {
    saida_t *s = malloc(sizeof *s);
    if (!s) return;
    s->f = f; s->d = d;
    pthread_mutex_lock(g_msaida);
    s->prox = g_saidas; g_saidas = s;
    pthread_mutex_unlock(g_msaida);
}
void Tcl_DeleteExitHandler(tcl_saida_fn f, ClientData d) {
    pthread_mutex_lock(g_msaida);
    for (saida_t **p = &g_saidas; *p; p = &(*p)->prox)
        if ((*p)->f == f && (*p)->d == d) { saida_t *s = *p; *p = s->prox; free(s); break; }
    pthread_mutex_unlock(g_msaida);
}
typedef struct { saida_t *lista; } saidas_thread_t;
void Tcl_CreateThreadExitHandler(tcl_saida_fn f, ClientData d) {
    saidas_thread_t *t = Tcl_GetThreadData(&g_chave_saidas_thread, sizeof *t);
    saida_t *s = malloc(sizeof *s);
    if (!t || !s) { free(s); return; }
    s->f = f; s->d = d; s->prox = t->lista; t->lista = s;
}
void Tcl_DeleteThreadExitHandler(tcl_saida_fn f, ClientData d) {
    saidas_thread_t *t = Tcl_GetThreadData(&g_chave_saidas_thread, sizeof *t);
    for (saida_t **p = t ? &t->lista : 0; p && *p; p = &(*p)->prox)
        if ((*p)->f == f && (*p)->d == d) { saida_t *s = *p; *p = s->prox; free(s); break; }
}
static void tcl_roda_saidas_thread(void) {
    saidas_thread_t *t = g_chave_saidas_thread ? Tcl_GetThreadData(&g_chave_saidas_thread, sizeof *t) : 0;
    while (t && t->lista) { saida_t *s = t->lista; t->lista = s->prox; s->f(s->d); free(s); }
}
void Tcl_FinalizeThread(void) { tcl_roda_saidas_thread(); }
void Tcl_Finalize(void) {
    tcl_roda_saidas_thread();
    for (;;) {
        pthread_mutex_lock(g_msaida);
        saida_t *s = g_saidas;
        if (s) g_saidas = s->prox;
        pthread_mutex_unlock(g_msaida);
        if (!s) break;
        s->f(s->d);
        free(s);
    }
}
void (*Tcl_SetExitProc(void (*p)(ClientData)))(ClientData) { void (*o)(ClientData) = g_proc_saida; g_proc_saida = p; return o; }
void Tcl_Exit(int status) {
    if (g_proc_saida) { g_proc_saida((ClientData)(intptr_t)status); Tcl_Panic("exitProc returned!"); }
    Tcl_Finalize();
    exit(status);
}
