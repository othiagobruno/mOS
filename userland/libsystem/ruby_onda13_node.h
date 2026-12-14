/*
 * mOS libSystem — Ruby.framework (onda 13): a árvore sintática que o analisador (ruby_onda13_parse.c) gera e o
 * avaliador (ruby_onda13_eval.c) percorre. Uso interno dos dois arquivos.
 */
#ifndef MOS_RUBY_ONDA13_NODE_H
#define MOS_RUBY_ONDA13_NODE_H
#include "ruby_onda13.h"

enum {
    N_NIL = 1, N_TRUE, N_FALSE, N_SELF, N_LIT, N_STR, N_DSTR, N_XSTR, N_DXSTR, N_DSYM, N_REGEX, N_DREGEX,
    N_ARRAY, N_HASH, N_LVAR, N_LASGN, N_IVAR, N_IASGN, N_GVAR, N_GASGN, N_CVAR, N_CVASGN, N_CONST, N_COLON2,
    N_COLON3, N_CDECL, N_NTH_REF, N_BACK_REF, N_CALL, N_SUPER, N_ZSUPER, N_YIELD, N_AND, N_OR, N_NOT, N_IF,
    N_WHILE, N_FOR, N_CASE, N_WHEN, N_BREAK, N_NEXT, N_REDO, N_RETRY, N_RETURN, N_BEGIN, N_RESBODY, N_DEF,
    N_DEFS, N_CLASS, N_MODULE, N_SCLASS, N_MASGN, N_OPASGN, N_DOT2, N_DOT3, N_DEFINED, N_ALIAS, N_VALIAS,
    N_UNDEF, N_ITER, N_LAMBDA, N_BLOCK_PASS, N_SPLAT, N_DSPLAT, N_MATCH2, N_SEQ, N_SCOPE, N_POSTEXE,
    N_FLIP2, N_FLIP3, N_ATTRASGN, N_ENCODING, N_ERRINFO, N_CASE_IN
};

/* flags de N_CALL (campo n) */
#define CF_FCALL 1      /* sem receptor explícito */
#define CF_VCALL 2      /* identificador solto: variável ou método */
#define CF_SAFE 4       /* &. */
#define CF_SELF 8       /* self.x (privado permitido para escritores) */
#define CF_ATTRSET 16   /* x.y = v / x[i] = v: o valor da expressão é o argumento */

typedef struct rnode {
    unsigned short type;
    int line;
    struct rnode *a, *b, *c, *d;
    struct rnode *next;   /* listas: argumentos, elementos, comandos */
    VALUE v;              /* literal (registrado no GC) */
    ID id;
    long n;               /* inteiro auxiliar (índice de local, flags, profundidade...) */
    long m;
    void *x;              /* N_SCOPE/N_ITER/N_DEF: parâmetros (rargs) */
    const char *file;     /* arquivo de origem (cópia que vive com a árvore) */
} rnode;

/* parâmetros de método ou de bloco */
typedef struct rparam { int idx; rnode *dflt; rnode *masgn; ID name; } rparam;
typedef struct rargs {
    int npre, nopt, npost, nkw;
    rparam *pre, *opt, *post, *kw;   /* kw: dflt NULL = obrigatório */
    int rest;          /* índice; -1 sem */
    int kwrest;        /* índice; -1 sem; -3 **nil */
    int block;         /* índice; -1 sem */
    int excessed_comma;/* |a,| */
    int rest_anon, kwrest_anon; /* * e ** sem nome: guardados numa local oculta (zsuper repassa) */
} rargs;

/* escopo: tabela de locais. N_SCOPE: a = corpo, x = rargs, n = número de locais, v = Array de símbolos. */
#define ITER_FOR 1
#define ITER_LAMBDA 2

struct rnode *rb13_parse_scoped(const char *src, long len, const char *file, int line, VALUE env_names, VALUE *err);
VALUE rb13_env_names_chain(VALUE env);

/* ambiente: IMEMO_ENV a = VALUE*, b = número, c = ambiente de fora, d = nomes (Array de símbolos) */
static inline VALUE *rb13_env_vars(VALUE env) { return (VALUE *)RIMEMO(env)->a; }
static inline VALUE rb13_env_up(VALUE env) { return RIMEMO(env)->c; }
#endif
