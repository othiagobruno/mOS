/* mOS — motor JavaScript "Brisa": definições internas compartilhadas entre os arquivos js_*.c
 *
 * Valores: NaN-boxing em 64 bits. Doubles normais (NaN canônico 0x7FF8...) e, no espaço de NaN
 * negativo, especiais (undefined/null/booleanos), strings e objetos (ponteiros de 48 bits).
 * Memória: coletor mark & sweep próprio; raízes = reinos vivos + páginas + varredura conservadora
 * da pilha C e dos registradores (o interpretador percorre a árvore sintática recursivamente,
 * então valores temporários vivem na pilha). Ponteiros internos a objetos também contam. */
#pragma once
#include "kernel.h"
#include "web.h"
#include "js.h"

/* ponteiro de pilha atual: o motor também roda arm64 no JavaScriptCore.framework (processo arm64 do tradutor) */
#if defined(__aarch64__)
#define JS_GET_SP(v) __asm__ volatile("mov %0, sp" : "=r"(v))
#else
#define JS_GET_SP(v) __asm__ volatile("movq %%rsp, %0" : "=r"(v))
#endif

typedef u64 jsv;

#define JS_TAG_SPEC  0xFFF9000000000000ull
#define JS_TAG_STR   0xFFFA000000000000ull
#define JS_TAG_OBJ   0xFFFB000000000000ull
#define JS_TAG_BIG   0xFFFC000000000000ull   /* BigInt (jsbig*) */
#define JS_TAG_MASK  0xFFFF000000000000ull
#define JS_PTRMASK   0x0000FFFFFFFFFFFFull
#define JS_UNDEF  (JS_TAG_SPEC | 0)
#define JS_NULL   (JS_TAG_SPEC | 1)
#define JS_FALSE  (JS_TAG_SPEC | 2)
#define JS_TRUE   (JS_TAG_SPEC | 3)
#define JS_HOLE   (JS_TAG_SPEC | 4)   /* buraco em vetor / binding não inicializado (TDZ) */
#define JS_EXC    (JS_TAG_SPEC | 5)   /* "uma exceção foi lançada" (valor em J.exc) */
#define JS_SHORT  (JS_TAG_SPEC | 6)   /* curto-circuito de ?. */
#define JS_NAN_BITS 0x7FF8000000000000ull

/* ============================================================ coletor */
enum { GT_FREE, GT_STR, GT_OBJ, GT_ENV, GT_SCRIPT, GT_BIG };
typedef struct gch { u8 gtype, mark, pad1, pad2; u32 bsize; } gch_t;   /* 8 bytes */

void *gc_alloc(int gtype, usize size);   /* zerado */
void  gc_collect(void);
void  gc_maybe(void);
void  gc_mark_val(jsv v);
void  gc_mark_ptr(void *p);
usize gc_heap_bytes(void);

/* ============================================================ strings */
typedef struct jsstr {
    gch_t h;
    u32 len;          /* bytes UTF-8 (WTF-8: surrogates soltos codificados em 3 bytes) */
    u32 hash;
    u32 ulen;         /* comprimento em unidades UTF-16 */
    u8 ascii, sym, intern, pad;
    char d[];         /* terminada em 0 */
} jsstr;

jsstr *js_strn(const char *s, int len);
jsstr *js_strz(const char *s);
jsstr *js_intern(const char *s, int len);     /* string permanente/compartilhada (nomes) */
jsstr *js_str_cat(jsstr *a, jsstr *b);
u32 js_str_hash_slow(jsstr *s);
/* hash da string, calculado na primeira vez (0 = ainda não calculado; a concatenação não o calcula) */
static inline u32 js_str_hash(jsstr *s) { return s->hash ? s->hash : js_str_hash_slow(s); }
jsstr *js_str_fmt(const char *fmt, ...);
bool   js_str_eq(jsstr *a, jsstr *b);
int    js_str_cmp(jsstr *a, jsstr *b);
u32    js_str_unit(jsstr *s, int i);          /* unidade UTF-16 na posição i */
int    js_str_boff(jsstr *s, int ui);         /* deslocamento em bytes do índice UTF-16 ui */
int    js_str_uidx(jsstr *s, int boff);       /* índice UTF-16 do deslocamento em bytes */
jsstr *js_str_usub(jsstr *s, int ua, int ub); /* substring por índices UTF-16 */
jsstr *js_str_from_units(const u16 *u, int n);
jsstr *js_new_symbol(jsstr *desc);
bool   js_str_isindex(jsstr *s, u32 *idx);
int    js_utf8_put(char *o, u32 cp);          /* codifica (inclui surrogates soltos) */
u32    js_utf8_get(const char *s, int len, int *i); /* decodifica um code point */
bool   js_id_start(u32 cp);      /* ID_Start da UCD, $ e _ (ECMA-262 12.7) */
bool   js_id_continue(u32 cp);   /* ID_Continue da UCD, $, _, ZWNJ e ZWJ */

/* ============================================================ objetos */
enum {
    CL_OBJECT, CL_ARRAY, CL_FUNCTION, CL_NATIVE, CL_BOUND, CL_ERROR, CL_DATE, CL_REGEXP, CL_BOOLEAN, CL_NUMBER,
    CL_STRING, CL_SYMBOL, CL_ARGUMENTS, CL_PROMISE, CL_MAP, CL_SET, CL_ITER, CL_GEN, CL_BIGINT, CL_MODULE,
    CL_ARRAYBUFFER, CL_TYPED, CL_DATAVIEW, CL_NODE, CL_STYLE, CL_CLASSLIST,
    CL_EVENT, CL_STORAGE, CL_LOCATION, CL_DATASET, CL_HOST, CL_INTL, CL_PROXY, CL_COUNT
};
enum { PF_ACCESSOR = 1, PF_NOENUM = 2, PF_RO = 4, PF_NOCONF = 8 };

typedef struct jsprop { jsstr *k; jsv v; jsv set; u32 flags; } jsprop;

struct jsfunc;
struct jsenv;
struct jsscript;
struct jsobj;
struct jsnode;
typedef jsv (*jsnative)(jsv thisv, int argc, jsv *argv, struct jsobj *self, int flags);
enum { NF_NEW = 1 };

typedef struct rxprog rxprog;
struct jscoro;
struct jsmodule;

/* BigInt: magnitude em limbs de 32 bits (little-endian, sem zeros à esquerda; zero = n 0) */
typedef struct jsbig { gch_t h; u32 n; u8 neg, pad[3]; u32 d[]; } jsbig;

typedef struct jsobj {
    gch_t h;
    u8 cls, noext, frozen, is_class;
    u8 is_derived, is_arrow, is_method, has_proto_prop;
    struct jsobj *proto;
    jsprop *props;
    u32 nprops, cprops;
    u32 icap;
    u32 *index;               /* tabela hash (índice+1) quando nprops > 8 */
    /* elementos densos (vetores, arguments) */
    jsv *arr;
    u32 alen, acap;
    union {
        struct { struct jsfunc *fi; struct jsenv *env; struct jsscript *script; struct jsobj *home; struct jsnode *cls; struct jsenv *cenv; } f;
        struct { jsnative fn; int magic; jsv data; jsv data2; } nat;
        struct { jsv target, bthis; struct jsobj *args; } bound;
        struct { jsv target, handler; bool call, ctor; } px;   /* Proxy (js_proxy.c); revogado: ambos JS_NULL */
        struct { rxprog *prog; jsstr *src; jsstr *flags; } re;
        struct { int state; jsv value; struct jsobj *reactions; bool handled; } prom;
        struct { struct jsobj *keys, *vals; u32 n, live; u32 *hidx; u32 hcap; u8 weak; } map;   /* Map/Set: vetores paralelos + índice hash (posição+1) */
        struct { jsv target; int kind; u32 pos; } it;
        struct { struct js_page *page; node_t *node; jsv extra; } host;
        struct { struct jscoro *co; } gen;      /* gerador / função async em execução */
        struct jsmodule *mod;                   /* registro de módulo ES */
        /* ArrayBuffer: bytes próprios (kmalloc) ou externos com o desalocador de quem os deu (JSC NoCopy) */
        struct { u8 *data; u32 len; bool detached; void (*dealloc)(void *bytes, void *ctx); void *dctx; } buf;
        /* TypedArray e DataView: janela num ArrayBuffer (len em elementos; no DataView, em bytes) */
        struct { struct jsobj *buffer; u32 off, len; u8 kind; bool tracking; } ta;
        double date;
        jsv prim;
    } u;
} jsobj;

/* ============================================================ ambientes léxicos */
enum { VF_CONST = 1, VF_LEX = 2, VF_REF = 4, VF_FNAME = 8 };   /* VF_REF: importação viva ([namespace, nome]); VF_FNAME: nome de expressão de função */
typedef struct jsenv {
    gch_t h;
    struct jsenv *parent;
    u32 n, cap;
    jsstr **names;
    jsv *vals;
    u8 *vflags;
    jsv thisv;
    u8 has_this, is_func, onstack, pad2;   /* onstack: ambiente de bloco na pilha C (js_interp.c, senv_t) */
    struct jsobj *fnobj;      /* função em execução (para super / home object) */
    jsv newtarget;
} jsenv;

/* ============================================================ árvore sintática */
typedef struct jsnode {
    u8 type, op;
    u16 flags;
    int line;
    struct jsnode *a, *b, *c, *d;
    struct jsnode **list;
    int n;
    jsstr *str;
    double num;
    void *x;                  /* jsfunc*, jsblock*, rxprog*, jsstr* ... */
} jsnode;

typedef struct jsblock {      /* declarações léxicas de um bloco */
    jsstr **names;
    u8 *isconst;
    int n, cap;
    struct jsnode **funcs;
    int nfuncs, cfuncs;
    struct jsblock *parent;   /* só no parser: bloco em volta (erros antecipados de let x var) */
    jsstr **vseen;            /* só no parser: var declaradas dentro deste bloco */
    int nvs, cvs;
    u8 noesc;                 /* nenhuma closure (função, arrow, classe, eval) dentro: o ambiente não escapa e pode
                                 ficar na pilha; o laço não precisa de cópia por iteração */
} jsblock;

typedef struct jsfunc {
    jsstr *name;
    jsnode **params;
    int nparams;
    jsnode *body;             /* N_BLOCK (ou expressão em arrow de expressão) */
    jsstr **vars;             /* var içadas */
    int nvars, cvars;
    jsnode **funcs;           /* declarações de função no topo do corpo */
    int nfuncs, cfuncs;
    u8 is_arrow, expr_body, uses_args, is_method, is_ctor, is_derived, simple_params, is_getter, is_static, uses_this;
    u8 is_gen, is_async;
    u8 is_sblock, is_finit;    /* bloco static { } de classe / inicializador de campo */
    int pos;                  /* byte do fonte onde a função começa (coluna do rastro de pilha em código minificado) */
    int col;                  /* coluna (1 = início da linha) de pos, calculada na primeira pilha; 0 = ainda não */
    int src0, src1;           /* trecho do fonte da função (Function.prototype.toString, sourceText) */
    u8 name_inferred;
    u8 is_strict;             /* código estrito ("use strict", classe, módulo): this undefined não vira o global */         /* nome vindo da atribuição (NamedEvaluation): só a propriedade name, sem binding interno */
    int line;
    int length;               /* nº de parâmetros antes do primeiro com padrão/resto */
} jsfunc;

/* metadados de módulo: imp NULL = namespace (import * as); em exports, local NULL = reexportação */
typedef struct { jsstr *spec, *imp, *local; } jsimport;
typedef struct { jsstr *exp, *local, *spec, *imp; } jsexport;   /* reexport: imp NULL = export *, imp "*" = export * as */

typedef struct jsscript {
    gch_t h;
    bool is_module;
    bool has_tla;         /* módulo com await no nível superior (ES2022) */
    struct jsrealm *realm;    /* reino em que foi compilado: as funções dele rodam nesse reino (globais, this padrão) */
    jsstr **mreq;             /* especificadores pedidos (sem repetição) */
    int nmreq, cmreq;
    jsimport *imports;
    int nimports, cimports;
    jsexport *exports;
    int nexports, cexports;
    jsstr **strs;             /* todas as strings referenciadas pela árvore (mantidas vivas) */
    int nstrs, cstrs;
    arena_t arena;            /* nós da árvore */
    rxprog **rx;
    int nrx, crx;
    jsstr *name;
    jsfunc *top;
    jsnode *body;
    char *src;                /* cópia do fonte: o texto das funções (Function.prototype.toString) */
    int srclen;
} jsscript;

/* tipos de nó */
enum {
    N_EMPTY, N_NUM, N_STR, N_TEMPLATE, N_TAGGED, N_REGEX, N_IDENT, N_THIS, N_SUPER, N_ARRAY, N_OBJECT, N_PROP,
    N_FUNC, N_CLASS, N_UNARY, N_UPDATE, N_BINARY, N_LOGICAL, N_ASSIGN, N_COND, N_CALL, N_NEW, N_MEMBER, N_OPTCHAIN,
    N_SEQ, N_SPREAD, N_ELISION, N_NEWTARGET,
    N_VAR, N_DECL, N_FUNCDECL, N_CLASSDECL, N_RETURN, N_IF, N_FOR, N_FORIN, N_FOROF, N_WHILE, N_DOWHILE, N_BREAK,
    N_CONTINUE, N_THROW, N_TRY, N_SWITCH, N_CASE, N_BLOCK, N_EXPR, N_LABELED, N_PROGRAM, N_CLASSMEMBER, N_DEBUGGER,
    N_YIELD, N_AWAIT, N_BIGINT, N_EXPORTDEF, N_IMPORTCALL, N_IMPORTMETA
};
/* operadores */
enum {
    OP_NONE, OP_ADD, OP_SUB, OP_MUL, OP_DIV, OP_MOD, OP_EXP, OP_SHL, OP_SHR, OP_USHR, OP_BAND, OP_BOR, OP_BXOR,
    OP_EQ, OP_NE, OP_SEQ, OP_SNE, OP_LT, OP_GT, OP_LE, OP_GE, OP_INSTANCEOF, OP_IN, OP_AND, OP_OR, OP_NULLISH,
    OP_NEG, OP_PLUS, OP_NOT, OP_BNOT, OP_TYPEOF, OP_VOID, OP_DELETE, OP_INC, OP_DEC, OP_ASSIGN
};
/* flags */
enum {
    NF_COMPUTED = 1, NF_OPTIONAL = 2, NF_PREFIX = 4, NF_HASLEX = 8, NF_PERITER = 16, NF_SHORTHAND = 32,
    NF_GETTER = 64, NF_SETTER = 128, NF_METHOD = 256, NF_STATIC = 512, NF_SPREADPROP = 1024, NF_FIELD = 2048,
    NF_AWAIT = 4096, NF_STATICBLOCK = 8192
};
enum { VK_VAR, VK_LET, VK_CONST };

/* ============================================================ reino (um por página) */
enum { E_ERROR, E_TYPE, E_RANGE, E_SYNTAX, E_REF, E_EVAL, E_URI, E_COUNT };

typedef struct jsrealm {
    jsobj *global;
    jsenv *glex;
    jsobj *p_object, *p_function, *p_array, *p_string, *p_number, *p_boolean, *p_symbol, *p_regexp, *p_date,
          *p_promise, *p_map, *p_set, *p_iter, *p_arguments, *p_error, *p_gen, *p_asyncgen, *p_bigint;
    jsobj *p_iterk[4];                    /* %Array/String/Map/SetIteratorPrototype%, herdam de p_iter (%IteratorPrototype%) */
    jsobj *p_genfn, *p_asyncfn, *p_agenfn;   /* %GeneratorFunction.prototype%, %AsyncFunction.prototype%, %AsyncGeneratorFunction.prototype% */
    jsobj *modules;           /* mapa URL -> registro de módulo (CL_MODULE) */
    jsobj *modjobs;           /* carregamentos de módulo pendentes */
    jsobj *p_err[E_COUNT], *c_err[E_COUNT];
    jsobj *c_object, *c_array, *c_function, *c_promise, *c_regexp, *c_symbol, *c_string, *c_number;
    jsobj *p_node, *p_elem, *p_doc, *p_text, *p_event, *p_style, *p_classlist, *p_storage, *p_location, *p_response, *p_xhr;
    jsobj *jobs;              /* fila de microtarefas: vetor [fn, a0, a1, kind, ...] */
    jsobj *p_abuf, *p_dview, *p_typed, *p_ta[11];   /* ArrayBuffer, DataView, %TypedArray% e um por tipo */
    /* Canvas 2D (canvas_js.c) e DOMException */
    jsobj *p_img;             /* HTMLImageElement.prototype (= Image.prototype) */
    jsobj *p_html, *p_unknown;   /* HTMLElement.prototype, HTMLUnknownElement.prototype */
    const char *tagname[160]; /* elemento HTML -> protótipo da interface (HTML Standard, índice de interfaces) */
    jsobj *tagproto[160];
    int ntag;
    jsobj *p_worker, *p_bchannel, *p_sharedworker;   /* web_worker.c */
    jsobj *p_mutobs, *p_mutrec, *p_resizeobs, *p_interobs, *p_domrect;   /* web_obs.c */
    jsobj *p_nnm;                                                         /* NamedNodeMap (js_dom.c) */
    jsobj *p_evi[29];                     /* Event e as interfaces derivadas (tabela ev_ifaces em js_dom.c) */
    jsobj *p_chardata, *p_comment, *p_pi, *p_doctype, *p_htmldoc, *p_xmldoc, *p_attr, *p_nodelist, *p_hcoll, *p_window, *p_domrectw, *p_dompoint;   /* js_dom.c */
    jsobj *p_frag, *p_shadowroot;                                         /* DocumentFragment e ShadowRoot (js_dom.c) */
    jsobj *p_msgport, *p_msgchannel, *p_msgevent, *p_cryptokey;   /* web_plat.c, web_crypto.c */
    jsobj *p_headers, *p_formdata, *p_request, *p_abortsig, *p_abortctl, *p_xhrup;   /* web_fetch.c */
    jsobj *p_blob, *p_file, *p_freader, *p_progress, *p_url, *p_usp, *p_imgbitmap, *p_offcanvas;   /* web_blob.c, web_url.c */
    jsobj *p_domexc, *p_canvas, *p_ctx2d, *p_cgrad, *p_cpat, *p_path2d, *p_imgdata, *p_tmetrics, *p_dommatrix;
    u32 jobpos;
    struct js_page *page;
    struct jsrealm *next;
    bool dead;
} jsrealm;

/* ============================================================ estado global do interpretador */
enum { CMP_NORMAL, CMP_RETURN, CMP_BREAK, CMP_CONTINUE };
#define JS_MAXROOTS 512

typedef struct {
    jsrealm *realm, *realms;
    bool interrupted;
    jsv exc;
    u64 deadline;
    u32 steps;
    uptr stack_base;
    u32 stack_limit;          /* bytes de pilha permitidos a partir de stack_base */
    struct jscoro *cur_coro;  /* corrotina (gerador/async) em execução, ou NULL */
    int entry;
    int calldepth;
    jsv roots[JS_MAXROOTS];
    int nroots;
    int line;
    jsstr *srcname;
    jsv retval;
    jsstr *label;             /* rótulo de break/continue */
    jsv completion;
    bool gc_running;
    u32 gc_count;
    jsv newtarget;            /* new.target para construtores nativos */
} jsstate;
extern jsstate J;
/* Custom Elements: reações na fila, executadas ao fim da chamada nativa que as criou ([CEReactions]) */
extern int js_ce_pending;
extern void (*js_ce_flush)(void);
extern bool (*js_unhandled_hook)(jsobj *promise, jsv reason);   /* js_dom.c: true se o evento foi cancelado */   /* posto pelo DOM (js_dom.c); NULL sem DOM */

static inline void js_push_root(jsv v) { if (J.nroots < JS_MAXROOTS) J.roots[J.nroots++] = v; }
static inline void js_pop_roots(int n) { J.nroots -= n; if (J.nroots < 0) J.nroots = 0; }

/* ============================================================ átomos (strings permanentes) */
#define JS_ATOMS(X) X(length) X(prototype) X(constructor) X(name) X(message) X(toString) X(valueOf) X(callee) \
    X(lastIndex) X(index) X(input) X(get) X(set) X(value) X(writable) X(enumerable) X(configurable) X(next) \
    X(done) X(then) X(join) X(stack) X(undefined) X(handleEvent) X(toJSON) X(groups) X(arguments) X(caller) \
    X(cause) X(errors) X(status) X(reason) X(add) X(size) X(default) X(source) X(flags) X(global) X(key) \
    X(target) X(type) X(detail) X(once) X(capture) X(passive) X(object) X(function) X(string) X(number) \
    X(boolean) X(symbol) X(bigint) X(null) X(true) X(false) X(empty) X(NaN) X(Infinity) X(anonymous) X(raw) \
    X(description) X(data) X(this) X(super) X(window) X(document) X(event) X(concat) X(call) X(apply) X(of) \
    X(let) X(static) X(async) X(await) X(yield) X(lineNumber) X(fulfilled) X(rejected)
#define JS_ATOM_ENUM(n) A_##n,
enum { JS_ATOMS(JS_ATOM_ENUM) A_neg_infinity, A_sym_iterator, A_sym_hasInstance, A_sym_toPrimitive,
       A_sym_toStringTag, A_sym_asyncIterator, A_sym_species, A_sym_match, A_sym_matchAll, A_sym_replace, A_sym_search,
       A_sym_split, A_sym_unscopables, A_sym_isConcatSpreadable, A_COUNT };
extern jsstr *A[A_COUNT];

/* ============================================================ valores */
static inline bool jv_isnum(jsv v) { return v < JS_TAG_SPEC; }
static inline bool jv_isstr(jsv v) { return (v & JS_TAG_MASK) == JS_TAG_STR; }
static inline bool jv_isobj(jsv v) { return (v & JS_TAG_MASK) == JS_TAG_OBJ; }
static inline bool jv_isbig(jsv v) { return (v & JS_TAG_MASK) == JS_TAG_BIG; }
static inline jsbig *jv_b(jsv v) { return (jsbig *)(uptr)(v & JS_PTRMASK); }
static inline jsv jv_big(jsbig *b) { return b ? (JS_TAG_BIG | (u64)(uptr)b) : JS_EXC; }
static inline bool jv_isnullish(jsv v) { return v == JS_UNDEF || v == JS_NULL; }
static inline bool jv_isbool(jsv v) { return v == JS_TRUE || v == JS_FALSE; }
static inline double jv_n(jsv v) { union { u64 u; double d; } x; x.u = v; return x.d; }
static inline jsv jv_num(double d) { union { u64 u; double d; } x; x.d = d; if (d != d) return JS_NAN_BITS; return x.u; }
static inline jsstr *jv_s(jsv v) { return (jsstr *)(uptr)(v & JS_PTRMASK); }
static inline jsobj *jv_o(jsv v) { return (jsobj *)(uptr)(v & JS_PTRMASK); }
static inline jsv jv_str(jsstr *s) { return s ? (JS_TAG_STR | (u64)(uptr)s) : JS_EXC; }
static inline jsv jv_obj(jsobj *o) { return o ? (JS_TAG_OBJ | (u64)(uptr)o) : JS_NULL; }
static inline jsv jv_bool(bool b) { return b ? JS_TRUE : JS_FALSE; }
static inline jsv jv_int(int i) { return jv_num((double)i); }
static inline bool jv_iscls(jsv v, int cls) { return jv_isobj(v) && jv_o(v)->cls == cls; }
static inline bool jv_issym(jsv v) { return jv_isstr(v) && jv_s(v)->sym; }
#define ARG(i) ((i) < argc ? argv[i] : JS_UNDEF)

/* ============================================================ núcleo (js_core.c) */
void   js_core_init(void);
jsobj *js_newobj(jsobj *proto);
jsobj *js_newobj_cls(int cls, jsobj *proto);
jsobj *js_newarr(u32 n);
jsobj *js_arr_from(jsv *v, int n);
void   js_arr_push(jsobj *a, jsv v);
jsv    js_arr_get(jsobj *a, u32 i);
void   js_arr_set(jsobj *a, u32 i, jsv v);
void   js_arr_setlen(jsobj *a, u32 n);
void   js_arr_reserve(jsobj *a, u32 n);
bool   js_isarray(jsv v);

jsprop *js_ownprop(jsobj *o, jsstr *k);
jsprop *js_findprop(jsobj *o, jsstr *k, jsobj **owner);
jsprop *js_addprop(jsobj *o, jsstr *k);
void   js_defprop(jsobj *o, jsstr *k, jsv v, u32 flags);
void   js_defn(jsobj *o, const char *name, jsv v, u32 flags);
void   js_defaccessor(jsobj *o, jsstr *k, jsv getter, jsv setter, u32 flags);
bool   js_delprop(jsobj *o, jsstr *k);
jsobj *js_defnative(jsobj *o, const char *name, jsnative fn, int nargs, int magic);
jsobj *js_defgetter(jsobj *o, const char *name, jsnative fn, int magic);
jsobj *js_newnative(jsnative fn, const char *name, int nargs, int magic);
jsobj *js_newctor(jsnative fn, const char *name, int nargs, jsobj *proto);

jsv    js_get(jsv o, jsv key);
jsv    js_getk(jsv o, jsstr *k);
jsv    js_getn(jsv o, const char *name);
jsv    js_getidx(jsv o, u32 i);
jsv    js_get_with_this(jsv o, jsstr *k, jsv thisv);
int    js_set(jsv o, jsv key, jsv v);       /* 0 ok, -1 exceção */
int    js_setk(jsv o, jsstr *k, jsv v);
int    js_setn(jsv o, const char *name, jsv v);
int    js_setidx(jsv o, u32 i, jsv v);
int    js_has(jsv o, jsv key);              /* 1/0, -1 exceção */
int    js_delete(jsv o, jsv key);
jsstr *js_tokey(jsv key);                   /* NULL = exceção */
jsobj *js_keylist(jsobj *o, bool only_enum, bool include_proto); /* vetor de strings */
jsobj *js_getproto(jsv v);
u32    js_lengthof(jsv o);                  /* ToLength(o.length) (0 em exceção, J.exc definido) */

/* conversões (JS_EXC / NULL em erro) */
jsv    js_toprim(jsv v, int hint);           /* 0 padrão, 1 número, 2 string */
jsv    js_ordinary_toprim(jsv v, int hint);  /* sem o Symbol.toPrimitive */
double js_tonum(jsv v);                      /* NaN + exceção pendente: verifique js_pending() */
jsv    js_tonumv(jsv v);
jsstr *js_tostr(jsv v);
jsv    js_tostrv(jsv v);
bool   js_truthy(jsv v);
jsv    js_toobj(jsv v);
double js_tointeger(jsv v);
i32    js_toint32(jsv v);
u32    js_touint32(jsv v);
jsstr *js_typeof(jsv v);
bool   js_strict_eq(jsv a, jsv b);
int    js_loose_eq(jsv a, jsv b);           /* 1/0, -1 exceção */
bool   js_samevalue(jsv a, jsv b, bool zero);
const char *js_cstr(jsv v, char *buf, int cap); /* para mensagens; nunca lança */
jsstr *js_num_tostr(double d);
extern bool js_exc_pending;                  /* definido por js_throw; limpo por quem captura */
static inline bool js_pending(void) { return js_exc_pending; }

/* exceções */
jsv    js_throw(jsv v);
jsv    js_throw_err(int type, const char *fmt, ...);
jsobj *js_make_err(int type, jsstr *msg);
#define JS_NFRAMES 64
extern struct jsobj *js_frames[JS_NFRAMES];
jsstr *js_stack_string(const char *type, jsstr *msg);   /* função em cada profundidade de chamada (rastro de pilha) */
jsstr *js_exc_string(jsv e);                 /* "TypeError: ..." */
jsv    js_catch(void);                       /* pega a exceção pendente e limpa */

/* chamadas */
bool   js_iscallable(jsv v);
bool   js_isctor(jsv v);
jsv    js_call(jsv f, jsv thisv, int argc, jsv *argv);
jsv    js_async_native(jsobj *fn);   /* roda uma nativa numa corrotina async; devolve a promessa */
jsv    js_construct(jsv f, int argc, jsv *argv, jsv newtarget);
jsv    js_invoke(jsv obj, jsstr *name, int argc, jsv *argv);
int    js_instanceof(jsv v, jsv ctor);      /* 1/0, -1 exceção */
int    js_ordinary_hasinstance(jsv v, jsv ctor);   /* sem o Symbol.hasInstance */
bool   js_is_default_hasinstance(jsv f);    /* é o Function.prototype[Symbol.hasInstance]? */

/* entrada/saída do motor (pilha, orçamento) */
/* execuções suspensas por diálogo bloqueante (js_core.c) */
typedef struct jsexec jsexec_t;
jsexec_t *js_exec_suspend(void);
void   js_exec_resume(jsexec_t *e);
void   js_exec_mark(void (*scan)(uptr lo, uptr hi));
void   js_coro_scan_chain_from(struct jscoro *co, void (*scan)(uptr lo, uptr hi));
uptr   js_coro_stack_top(struct jscoro *co);   /* topo da pilha da corrotina (gerador/async) */
void   js_enter(void *frame);
extern u32 js_dom_gen;   /* sobe a cada mutação do DOM e a cada entrada no JS: invalida as coleções vivas */
void   js_leave(void);
bool   js_check_stack(void);                /* false = estourou (exceção lançada) */
void   js_set_budget(u32 ms);
extern void (*js_alive_hook)(void);
extern void (*js_mem_hook)(u32 *heap_mib, u32 *free_mib);   /* memória do kernel no log da coleta; NULL fora dele */
extern struct jsrealm *js_nat_realm;   /* js_core.c: reino da nativa em execução, se difere de J.realm */
#ifndef JS_TASK_MS   /* o host de testes (web_host) pode compilar com um prazo maior para as baterias do WPT */
#define JS_TASK_MS 20000  /* prazo de uma tarefa de página; enquanto o JS anda o vigia do appguard é renovado
                             (js_alive_hook), então só um laço sem fim chega aqui */
#endif
#define JS_TICK_MS 400    /* um tique não começa tarefas novas depois disto */
bool   js_tick_budget(void);                /* false = tempo esgotado (exceção ininterrompível lançada) */
extern bool (*js_deadline_hook)(void);      /* prazo vencido: true = seguir (o gancho rearma J.deadline) */

/* reinos */
jsrealm *js_realm_new(void);
void     js_realm_free(jsrealm *r);
void     js_mark_realm(jsrealm *r);

/* ============================================================ números (js_num.c) */
void   js_numfmt(double d, char *out, int cap);              /* Number::toString */
int    js_num_fixed(double d, int frac, char *out, int cap); /* toFixed */
int    js_num_prec(double d, int prec, char *out, int cap);  /* toPrecision */
int    js_num_expo(double d, int frac, char *out, int cap);  /* toExponential (frac<0 = mínimo) */
void   js_num_radix(double d, int radix, char *out, int cap);
double js_strtod(const char *s, int len, int *used);   /* literal decimal; used = bytes consumidos */
double js_str_to_number(jsstr *s);                    /* ToNumber(string) */
double m_sqrt(double x);
double m_floor(double x);
double m_ceil(double x);
double m_trunc(double x);
double m_round(double x);
double m_fmod(double a, double b);
double m_exp(double x);
double m_log(double x);
double m_pow(double b, double e);
double m_sin(double x);
double m_cos(double x);
double m_tan(double x);
double m_atan2(double y, double x);
double m_atan(double x);
double m_asin(double x);
double m_acos(double x);
double m_log2(double x);
double m_log10(double x);
double m_abs(double x);
bool   m_isfinite(double x);
bool   m_isnan(double x);
#define JS_INF (__builtin_inf())

/* ============================================================ ArrayBuffer, typed arrays, DataView (js_typed.c) */
enum { TA_INT8, TA_UINT8, TA_UINT8C, TA_INT16, TA_UINT16, TA_INT32, TA_UINT32, TA_FLOAT32, TA_FLOAT64,
       TA_BIGINT64, TA_BIGUINT64, TA_COUNT };
void   js_typed_init(jsrealm *r);
jsv    js_typed_get(jsobj *ta, u32 i);              /* JS_UNDEF fora do intervalo */
int    js_typed_set(jsobj *ta, u32 i, jsv v);       /* 0 ok, -1 exceção; fora do intervalo é ignorado */
u32    js_typed_length(jsobj *ta);                  /* 0 se o buffer foi destacado */
jsstr *js_utf8_decode(const u8 *p, u32 n, bool fatal, bool *any_bad);   /* UTF-8 do WHATWG (U+FFFD) */
jsobj *js_abuf_new(u32 len);                        /* bytes zerados */
jsobj *js_abuf_external(void *bytes, u32 len, void (*dealloc)(void *, void *), void *ctx);
jsobj *js_typed_new(int kind, jsobj *buffer, u32 off, u32 len);
int    js_typed_elsize(int kind);
jsobj *js_new_arr_iter(jsv target, int kind);       /* iterador de vetor (0 valores, 1 chaves, 2 pares) */

/* ============================================================ BigInt (js_bigint.c) */
jsbig *js_big_from_double(double d);              /* d inteiro */
jsbig *js_big_parse(const char *s, int len, int radix, bool *ok);   /* radix 0 = aceita prefixos 0x/0o/0b */
double js_big_to_double(jsbig *b);
jsstr *js_big_tostr(jsbig *b, int radix);
int    js_big_cmp(jsbig *a, jsbig *b);
int    js_big_cmp_num(jsbig *a, double d);         /* -1/0/1, 2 = NaN */
jsv    js_big_binop(int op, jsbig *a, jsbig *b);   /* JS_EXC em erro */
jsv    js_big_neg(jsbig *a);
jsv    js_big_add_small(jsbig *a, int k);
jsv    js_big_from_str_value(jsstr *s);            /* StringToBigInt; JS_UNDEF se inválida */
jsv    js_big_from_u64(u64 m, bool neg);           /* magnitude m com sinal */
u64    js_big_to_u64(jsbig *b);                    /* módulo 2^64, complemento de dois */
void   js_bigint_init(jsrealm *r);
void   js_intl_init(jsrealm *r, jsobj *g);         /* Intl e os toLocale*String (js_intl.c) */
/* Proxy (js_proxy.c): os métodos internos do objeto exótico; -1 = exceção, 0 = false, 1 = true */
void   js_proxy_init(jsrealm *r, jsobj *g);
jsv    js_proxy_get(jsobj *p, jsstr *k, jsv recv);
int    js_proxy_set(jsobj *p, jsstr *k, jsv v, jsv recv);
int    js_proxy_has(jsobj *p, jsstr *k);
int    js_proxy_delete(jsobj *p, jsstr *k);
jsobj *js_proxy_ownkeys(jsobj *p);                  /* NULL em exceção */
jsv    js_proxy_getdesc(jsobj *p, jsstr *k);        /* descritor, undefined ou JS_EXC */
int    js_proxy_defprop(jsobj *p, jsstr *k, jsv desc);
jsv    js_proxy_getproto(jsobj *p);                 /* objeto, JS_NULL ou JS_EXC */
int    js_proxy_setproto(jsobj *p, jsv proto);
int    js_proxy_isext(jsobj *p);
int    js_proxy_prevext(jsobj *p);
jsv    js_proxy_call(jsobj *p, jsv thisv, int argc, jsv *argv);
jsv    js_proxy_construct(jsobj *p, int argc, jsv *argv, jsv newtarget);
/* operações genéricas que respeitam proxies (js_core.c e js_lib.c) */
int    js_set_recv(jsv o, jsstr *k, jsv v, jsv recv);   /* [[Set]] com receptor: -1, 0 false, 1 true */
jsobj *js_ownkeys_all(jsv o);                        /* [[OwnPropertyKeys]]: strings e depois símbolos; NULL em exceção */
jsv    js_getowndesc(jsv o, jsstr *k);               /* [[GetOwnProperty]] como descritor JS */
int    js_defown(jsv o, jsstr *k, jsv desc);         /* [[DefineOwnProperty]] a partir de um descritor JS */
jsv    js_getproto_full(jsv o);                      /* [[GetPrototypeOf]] */
int    js_setproto_full(jsv o, jsv proto);           /* [[SetPrototypeOf]] */
int    js_prevext_full(jsv o);                       /* [[PreventExtensions]] */

/* ============================================================ módulos ES (js_module.c) */
jsv    js_dynamic_import(jsv spec);                 /* import(): Promise do namespace */
jsv    js_module_start_script(struct js_page *p, const char *url, const char *inline_src, int len);  /* devolve job */
void   js_module_add_importmap(const char *text, int len, const char *base);   /* <script type="importmap"> */
int    js_module_job_state(jsv job);                /* 0 pendente, 1 ok, -1 erro */
void   js_module_fetched(jsobj *mod, const char *data, int len, int status, const char *err);
void   js_module_mark(jsobj *o);
void   js_module_free(jsobj *o);
jsv    js_import_meta(void);
void   js_net_fetch_module(struct js_page *p, const char *url, jsobj *mod);   /* em js_dom.c */
const char *js_page_base(struct js_page *p);

/* ============================================================ parser (js_parse.c) */
jsscript *js_parse(const char *src, int len, const char *name, int line0, jsstr **err);
jsscript *js_parse_ex(const char *src, int len, const char *name, int line0, bool module, jsstr **err);

/* ============================================================ interpretador (js_interp.c) */
jsv    js_run_script(jsscript *s);                /* executa no reino atual; devolve completion ou JS_EXC */
jsv    js_call_function(jsobj *f, jsv thisv, int argc, jsv *argv, jsv newtarget);
jsobj *js_make_closure(jsfunc *fi, jsenv *env, jsscript *sc);
jsenv *js_newenv(jsenv *parent, int cap);
void   js_env_decl(jsenv *e, jsstr *name, jsv v, u8 flags);
jsv    js_eval_string(jsstr *code, const char *name); /* eval indireto (escopo global) */
jsv    js_new_function(int argc, jsv *argv);      /* new Function(...) */
jsv    js_rxp_symbol(jsv thisv, int argc, jsv *argv, struct jsobj *self, int flags);   /* RegExp.prototype[@@match ...] */
jsv    js_new_function_kind(int argc, jsv *argv, int kind);   /* 0 function, 1 function*, 2 async function, 3 async function* */
jsv    js_run_module(jsscript *s, jsenv *menv);   /* corpo de um módulo já ligado */
jsv    js_env_get(jsenv *e, jsstr *name);         /* binding de um ambiente (TDZ lança) */
jsscript *js_cur_script(void);

/* contexto do interpretador salvo ao trocar de corrotina */
typedef struct { struct jsscript *script; jsstr *plabel, *label, *srcname; int calldepth, line; struct jsrealm *realm; } jsictx;
bool js_realm_alive(struct jsrealm *r);
void   js_ictx_save(jsictx *c);
void   js_ictx_restore(jsictx *c);
jsv    js_call_body(jsobj *f, jsv thisv, int argc, jsv *argv, jsv newtarget);

/* ============================================================ geradores e async (js_gen.c) */
void   js_gen_init(jsrealm *r);
jsv    js_gen_create(jsobj *f, jsv thisv, int argc, jsv *argv);
jsv    js_async_call(jsobj *f, jsv thisv, int argc, jsv *argv);
jsv    js_asyncgen_create(jsobj *f, jsv thisv, int argc, jsv *argv);
jsv    js_yield(jsv v);
jsv    js_yield_star(jsv iterable);
jsv    js_await(jsv v);
int    js_gen_step(jsobj *g, jsv *out);          /* 1 valor, 0 fim, -1 exceção */
bool   js_is_genreturn(jsv e);                   /* exceção interna de gen.return() */
void   js_coro_free(struct jscoro *co);
void   js_coro_mark_owner(jsobj *o);
bool   js_coro_scan(void (*scan)(uptr lo, uptr hi));   /* varre pilhas suspensas alcançáveis */
void   js_coro_scan_chain(void (*scan)(uptr lo, uptr hi));
void   js_coro_gc_begin(void);
jsobj *js_promise_from(jsv v);
jsobj *js_promise_then(jsobj *p, jsv onf, jsv onr);

/* ============================================================ biblioteca (js_lib.c) */
void   js_lib_init(jsrealm *r);
jsv    js_iter_open(jsv v);                       /* objeto iterador (JS_EXC em erro) */
int    js_iter_step(jsv it, jsv *out);            /* 1 valor, 0 fim, -1 exceção */
jsobj *js_promise_new(void);
void   js_promise_resolve(jsobj *p, jsv v);
void   js_promise_reject(jsobj *p, jsv v);
enum { JOB_CALL, JOB_REACTION, JOB_THENABLE };   /* tipos de microtarefa */
void   js_enqueue_job(jsv fn, jsv arg0, jsv arg1, int kind);
bool   js_run_jobs(void);                         /* microtarefas; true se executou alguma */
jsv    js_json_stringify(jsv v, jsv replacer, jsv space);
jsv    js_json_parse(jsstr *s, jsv reviver);
jsv    js_regexp_new(jsstr *src, jsstr *flags);
double js_date_now(void);
jsstr *js_array_join(jsobj *a, jsstr *sep);
jsv    js_regexp_from_prog(rxprog *p, jsstr *src, jsstr *flags);
jsv    js_regexp_split(jsobj *re, jsstr *s, u32 limit);
jsv    js_regexp_replace(jsobj *re, jsstr *s, jsv rep);
jsv    js_regexp_match(jsobj *re, jsstr *s);
jsv    js_regexp_matchall(jsobj *re, jsstr *s);
jsv    js_regexp_search(jsobj *re, jsstr *s);
jsstr *js_expand_replacement(jsstr *rep, jsstr *s, int mstart, int mend, int *caps, int ncaps, jsobj *groups);
void   js_inspect(jsv v, sbuf_t *sb, int depth, bool top);
bool   js_array_iter_pristine(jsv v);
void   js_report_unhandled(void);

/* ============================================================ expressões regulares (js_regex.c) */
enum { RXF_G = 1, RXF_I = 2, RXF_M = 4, RXF_S = 8, RXF_Y = 16, RXF_U = 32, RXF_V = 64, RXF_D = 128 };
rxprog *rx_compile(const char *src, int len, int flags, char *err, int errcap);
void    rx_ref(rxprog *p);
void    rx_unref(rxprog *p);
int     rx_ngroups(rxprog *p);                /* inclui o grupo 0 */
const char *rx_group_name(rxprog *p, int i);  /* NULL se sem nome */
int     rx_flags(rxprog *p);
/* procura a partir do byte start; caps[2*i], caps[2*i+1] = offsets em bytes (-1 = não casou).
 * 1 casou, 0 não, -1 limite de passos */
int     rx_exec(rxprog *p, const char *s, int len, int start, int *caps, bool sticky);

/* ============================================================ DOM (js_dom.c) */
void   js_dom_init(jsrealm *r);
/* ponte DOM ↔ Canvas 2D (js_dom.c / canvas_js.c) */
void   js_canvas_init(jsrealm *r);
void   js_canvas_attr_changed(struct js_page *p, node_t *n);
jsv    js_dom_wrapv(struct js_page *p, node_t *n);
doc_t *js_page_doc(struct js_page *p);
void   js_page_repaint(struct js_page *p);
struct js_page *js_cur_page(void);
node_t *js_page_focus(struct js_page *p);
jsv    js_throw_dom(const char *name, const char *msg);   /* lança um DOMException */
int    js_page_add_timer(struct js_page *p, jsv fn, double ms);   /* setTimeout interno */
const char *js_page_origin(struct js_page *p);
/* Blob, File, FileReader e blob: (web_blob.c); URL e URLSearchParams (web_url.c) */
void   js_blob_init(jsrealm *r);
void   js_url_init(jsrealm *r);
void   js_blob_url_statics(jsobj *url_ctor);
bool   js_blob_bytes(jsv v, const u8 **d, u32 *n, const char **type);
jsv    js_zlib_natives(void);
bool   js_mime_is_xml(const char *m);   /* text/xml, application/xml, *+xml */   /* web_zlib.c: {init, push, end} para CompressionStream/DecompressionStream */
jsobj *js_blob_new(const u8 *d, u32 n, const char *type);
jsv    js_blob_from_url(const char *url);
bool   web_url_parse(const char *in, const char *base, char *out, int cap);
jsstr *js_usp_string(jsv v);                       /* URLSearchParams serializado, NULL se não for um */
/* fetch, XMLHttpRequest e companhia (web_fetch.c) */
void   js_fetch_init(jsrealm *r);
void   web_fetch_pump(struct js_page *p);
bool   web_fetch_pending(struct js_page *p);
void   web_fetch_drop(struct js_page *p);
jsobj *js_abort_signal_new(void);
void   js_abort_signal(jsobj *sig, jsv reason);
void   js_abort_follow(jsobj *own, jsv parent);
bool   js_form_entries(jsv form, jsv submitter, jsobj *list);
jsv    js_dom_parse_document(const char *url, jsstr *src, const char *mime);
/* structuredClone, MessageChannel, crypto (web_plat.c, web_crypto.c) */
void   js_plat_init(jsrealm *r);
jsobj *js_subtle_init(jsrealm *r);
jsv    js_structured_clone(jsv v);
/* observadores (web_obs.c) e geometria para eles (js_dom.c) */
void   js_obs_init(jsrealm *r);
/* Web Workers e BroadcastChannel (web_worker.c) */
void   js_worker_init(jsrealm *r);
/* WebSocket (web_net.c + web_net.js) */
void   js_net_init(jsrealm *r);
void   web_net_pump(struct js_page *p);
bool   web_net_pending(struct js_page *p);
void   web_net_drop(struct js_page *p);
/* Streams (web_stream.c + web_stream.js) */
void   js_stream_init(jsrealm *r);
void   js_dom2_after_dispatch(jsv target, struct node *n, jsstr *type, jsobj *ev);   /* web_dom2.c: ativação de popovertarget */
node_t *js_dom_node(jsv v);          /* js_dom.c: o nó por trás de um embrulho (NULL se não for nó) */
void   js_dom_dirty(node_t *n);      /* js_dom.c: marca o nó para novo estilo e layout */
void   js_dom2_removed(node_t *n);   /* web_dom2.c: antes de tirar n do pai: popovers, Range vivos e NodeIterator */
void   js_dom2_data(node_t *n, jsstr *nv);   /* web_dom2.c: o texto de n vai virar nv (antes da troca) */
void   js_dom2_inserted(node_t *n);  /* web_dom2.c: n acabou de entrar no pai: os Range vivos (DOM 4.2.3, "insert") */
jsv    js_dom_wrap(node_t *n);       /* js_dom.c: o embrulho JS do nó, na página atual */
jsv    js_dom2_call(const char *key, jsv thisv, int argc, jsv *argv);   /* web_dom2.c: M[key] do pacote */
void   js_dom2_init(jsrealm *r);      /* web_dom2.c: Range, Selection, TreeWalker e o resto do DOM escrito em JS */
void   js_cssom_init(jsrealm *r);     /* web_cssom.c: document.styleSheets, elemento.sheet, CSSStyleSheet... */
void   js_dom_restyle(struct js_page *p);   /* a folha do documento mudou: refaz a cascata e redesenha */
jsv    js_stream_from_bytes(jsv abuf, jsv on_read);
jsv    js_stream_collect(jsv stream);              /* promessa de ArrayBuffer */
bool   js_is_readable_stream(jsv v);
void   web_worker_pump(struct js_page *owner);
bool   web_worker_busy(struct js_page *owner);
void   web_worker_drop(struct js_page *owner);
void   web_bc_realm_gone(jsrealm *r);
jsrealm *js_page_realm(struct js_page *p);
void   js_page_set_origin(struct js_page *p, const char *origin);
void   js_page_post_message(struct js_page *dst, jsv val, const char *origin);
jsobj *js_port_pair(jsrealm *other, jsobj **other_port);   /* web_plat.c: MessagePort ligada a outro reino */
void   js_page_add_module_source(struct js_page *p, const char *src, int len);
void   web_obs_tick(struct js_page *p);
void   js_mo_batch(int delta);
void   js_mo_child(node_t *par, node_t *added, node_t *removed, node_t *prev, node_t *next);
void   js_mo_attr(node_t *n, const char *name, const char *old);
void   js_mo_data(node_t *n, const char *old);
bool   js_node_geom(struct js_page *p, node_t *n, float g[10]);  /* borda x,y,w,h, conteúdo x,y,w,h (documento), padding esq./cima */
void   js_page_viewport_rect(struct js_page *p, int *x, int *y, int *w, int *h);
void   js_mark_page(struct js_page *p);
extern void (*js_host_finalize_hook)(jsobj *o);
extern int  (*js_host_delete_hook)(jsobj *o, jsstr *k);
extern void (*js_host_keys_hook)(jsobj *o, jsobj *out, bool only_enum);
extern jsv (*js_host_desc_hook)(jsobj *o, jsstr *k);   /* descritor de uma propriedade virtual de host; JS_UNDEF = nenhuma */
/* objetos de classe do JavaScriptCore: convertToType (ToPrimitive) e hasInstance (instanceof). *handled = false
 * deixa o motor seguir o caminho normal */
extern jsv (*js_host_toprim_hook)(jsobj *o, int hint, bool *handled);
extern int (*js_host_hasinstance_hook)(jsobj *ctor, jsv v, bool *handled);
extern u64 js_ref_xor;
jsv    js_dom_get(jsobj *o, jsstr *k, bool *found);
int    js_dom_set(jsobj *o, jsstr *k, jsv v);      /* 1 tratado, 0 não, -1 exceção */
void   js_console_log(int level, const char *msg);
void   js_report_exception(void);                 /* imprime e limpa a exceção pendente */
void   js_mark_pages(void);
