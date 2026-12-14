/*
 * mOS libSystem — núcleo do NSPredicate/NSExpression e dos operadores de coleção do KVC, sem ObjC
 * (testado no host por tools/fdn_pred_test.c contra a Foundation do macOS, tools/fdn_pred_hosttest.sh).
 *
 * Os valores são opacos (fv_t: um id na libSystem, um objeto falso no teste). Tudo o que depende do objeto
 * (KVC, isEqual:, compare:, dobrar caixa e acentos, regex, NSDecimal) vem da tabela fv_ops. O núcleo cuida da
 * gramática do formato, do texto de predicateFormat/description, da avaliação e da substituição de variáveis,
 * com o comportamento do macOS conferido caso a caso (tools/fdn_pred_casos.txt).
 */
#ifndef FDN_PRED_CORE_H
#define FDN_PRED_CORE_H
#include <stddef.h>
#include "fdn_decimal_core.h"

typedef void *fv_t;

/* tipo de um valor, como o núcleo precisa enxergar */
enum {
    FV_NIL, FV_NULL, FV_NUM, FV_BOOL, FV_STR, FV_ARRAY, FV_SET, FV_OSET, FV_DICT, FV_DATE, FV_OBJ
};
/* número: como o NSNumber guarda (decide o texto e a aritmética inteira × ponto flutuante) */
typedef struct {
    int type;                   /* FN_INT, FN_UINT, FN_DOUBLE, FN_FLOAT, FN_DEC */
    long long i;
    unsigned long long u;
    double d;
    nsdec_t dec;
} fnum_t;
enum { FN_INT, FN_UINT, FN_DOUBLE, FN_FLOAT, FN_DEC };

/* erro de avaliação: o glue levanta a NSException com este nome */
typedef struct {
    int err;                    /* 0 = sem erro */
    const char *name;           /* "NSInvalidArgumentException", "NSRangeException", "NSUnknownKeyException"... */
    char reason[200];
} ferr_t;

typedef struct fv_ops {
    int (*kind)(fv_t v);
    int (*num)(fv_t v, fnum_t *out);                        /* 0 se não for número (bool também conta) */
    int (*num_dec)(fv_t v, nsdec_t *out);                   /* decimalValue (NSNumber, NSString...); 0 = não responde */
    const char *(*utf8)(fv_t v);                            /* texto de uma string */
    double (*date)(fv_t v);                                 /* timeIntervalSinceReferenceDate */
    size_t (*count)(fv_t coll);                             /* array, set, ordered set, dict */
    fv_t (*at)(fv_t coll, size_t i);                        /* array/oset na ordem; set/dict (valores) na enumeração */
    fv_t (*dict_get)(fv_t dict, fv_t key);                  /* objectForKey: */
    fv_t (*key_at)(fv_t dict, size_t i);                    /* a chave do valor at(dict, i) */
    fv_t (*value_for_key)(fv_t obj, const char *key, ferr_t *e);      /* valueForKey: de um objeto que não é coleção */
    fv_t (*value_for_keypath)(fv_t obj, const char *path, ferr_t *e); /* valueForKeyPath: (o do objeto, com os operadores) */
    int (*equal)(fv_t a, fv_t b);                           /* isEqual: */
    int (*compare)(fv_t a, fv_t b, int *res);               /* compare: (-1, 0, 1); 0 = os tipos não se comparam */
    fv_t (*fold)(fv_t s, int opts);                         /* string com [c]/[d] aplicados (lower + sem acento) */
    int (*regex)(fv_t s, fv_t pat, int opts, ferr_t *e);    /* MATCHES: a string inteira casa com o padrão ICU */
    fv_t (*str_case)(fv_t s, int upper);                    /* uppercaseString / lowercaseString */
    fv_t (*mk_str)(const char *s, size_t n);
    fv_t (*mk_num)(const fnum_t *n);
    fv_t (*mk_bool)(int b);
    fv_t (*mk_null)(void);
    fv_t (*mk_date)(double since_ref);
    fv_t (*mk_coll)(int kind, fv_t *items, size_t n);       /* FV_ARRAY, FV_SET, FV_OSET (nil vira NSNull no array) */
    fv_t (*mk_dict)(fv_t *keys, fv_t *vals, size_t n);
    fv_t (*retain)(fv_t v);
    void (*release)(fv_t v);
    /* texto de um objeto qualquer numa constante (description); devolve malloc */
    char *(*describe)(fv_t v);
    /* FUNCTION(alvo, 'seletor', args...) e o seletor próprio do NSComparisonPredicate */
    fv_t (*perform)(fv_t target, const char *sel, fv_t *args, int nargs, ferr_t *e);
    int (*custom)(fv_t l, const char *sel, fv_t r, ferr_t *e);
    /* UTI-CONFORMS-TO / UTI-EQUALS */
    int (*uti)(fv_t l, fv_t r, int conforms);
    double (*now)(void);                                    /* desde a data de referência */
    double (*random)(void);
    /* CAST(x, 'Classe') para tipos que o núcleo não converte sozinho; 0 = não sabe */
    fv_t (*cast)(fv_t v, const char *cls, ferr_t *e);
    /* bloco de +predicateWithBlock: / +expressionForBlock: */
    int (*block_pred)(void *blk, fv_t obj, fv_t vars);
    fv_t (*block_expr)(void *blk, fv_t obj, fv_t *args, int nargs, fv_t ctx);
} fv_ops;

/* ---------------------------------------------------------------- árvore */
/* NSExpressionType */
enum {
    FX_CONST = 0, FX_SELF = 1, FX_VAR = 2, FX_KEYPATH = 3, FX_FUNC = 4, FX_UNION = 5, FX_INTERSECT = 6,
    FX_MINUS = 7, FX_SYMBOLIC = 11, FX_SUBQUERY = 13, FX_AGG = 14, FX_ANYKEY = 15, FX_BLOCK = 19, FX_COND = 20
};
/* predicados (o "cls" do nó diz se é predicado ou expressão) */
enum { FP_TRUE = 100, FP_FALSE, FP_CMP, FP_AND, FP_OR, FP_NOT, FP_BLOCK };
/* NSPredicateOperatorType, NSComparisonPredicateModifier, NSComparisonPredicateOptions */
enum {
    FO_LT = 0, FO_LE = 1, FO_GT = 2, FO_GE = 3, FO_EQ = 4, FO_NE = 5, FO_MATCHES = 6, FO_LIKE = 7, FO_BEGINS = 8,
    FO_ENDS = 9, FO_IN = 10, FO_CUSTOM = 11, FO_CONTAINS = 99, FO_BETWEEN = 100, FO_UTI_EQ = 1100, FO_UTI_CONF = 1101
};
enum { FM_DIRECT = 0, FM_ALL = 1, FM_ANY = 2 };
#define FPO_C 1
#define FPO_D 2
#define FPO_N 4
#define FPO_L 8

typedef struct fp_node fp_node;
struct fp_node {
    int refs;
    int kind;                   /* FX_* ou FP_* */
    fv_t value;                 /* FX_CONST (retido) */
    char *str;                  /* keypath, variável, nome da função, FIRST/LAST/SIZE, variável do SUBQUERY, seletor */
    fp_node *operand;           /* FX_FUNC: alvo (0 = as funções do _NSPredicateUtilities) */
    fp_node **args;             /* argumentos, elementos do agregado, subpredicados */
    int nargs;
    fp_node *a, *b, *c;         /* comparação: esq/dir; SUBQUERY: coleção/predicado; TERNARY: pred/sim/não; conjuntos */
    int op, mod, opts;
    void *blk;                  /* FP_BLOCK / FX_BLOCK */
    int parens;                 /* interno: veio entre parênteses no formato */
};

fp_node *fp_new(int kind);
fp_node *fp_retain(fp_node *n);
void fp_release(const fv_ops *o, fp_node *n);
fp_node *fp_const(const fv_ops *o, fv_t v);         /* retém v */
fp_node *fp_keypath(const char *kp);
fp_node *fp_var(const char *name);
fp_node *fp_func(const char *name, fp_node *operand, fp_node **args, int nargs);  /* fica com as referências */
fp_node *fp_cmp(fp_node *l, fp_node *r, int mod, int op, int opts);
fp_node *fp_compound(int kind, fp_node **subs, int n);

/* argumentos do formato, já na ordem (o glue lê o va_list ou o argumentArray antes) */
typedef struct {
    char conv;                  /* '@', 'K', 'd' (inteiros), 'u', 'f' (ponto flutuante), 's', 'c' */
    fv_t v;                     /* '@' e 'K' (string) */
    long long i;
    unsigned long long u;
    double d;
    const char *s;
} farg_t;
/* acha os especificadores fora das aspas, na ordem: conv[i] e o modificador de tamanho (número de 'l'/'q') */
int fp_scan_args(const char *fmt, char *conv, int *lmod, int max);

/* análise: 0 = erro de sintaxe (o glue levanta NSInvalidArgumentException "Unable to parse the format string") */
fp_node *fp_parse_predicate(const fv_ops *o, const char *fmt, const farg_t *args, int nargs, ferr_t *e);
fp_node *fp_parse_expression(const fv_ops *o, const char *fmt, const farg_t *args, int nargs, ferr_t *e);

/* o nome é de uma função do _NSPredicateUtilities ("sum:", "add:to:", "now"...) */
int fp_known_function(const char *name);
/* texto (predicateFormat / description); devolve malloc */
char *fp_format(const fv_ops *o, const fp_node *n);

/* avaliação: vars é um dicionário (pode ser nil) */
int fp_eval_pred(const fv_ops *o, const fp_node *p, fv_t obj, fv_t vars, ferr_t *e);
fv_t fp_eval_expr(const fv_ops *o, const fp_node *x, fv_t obj, fv_t vars, ferr_t *e);
/* predicateWithSubstitutionVariables: (cópia; a variável que falta fica, e só dá erro ao avaliar) */
fp_node *fp_substitute(const fv_ops *o, const fp_node *n, fv_t vars, ferr_t *e);
/* igualdade estrutural (isEqual: de NSPredicate/NSExpression) e hash */
int fp_equal(const fv_ops *o, const fp_node *a, const fp_node *b);
unsigned long fp_hash(const fp_node *n);

/* ---------------------------------------------------------------- KVC de coleção (fdn_kvc_core.c) */
/* -[NSArray/NSSet/NSOrderedSet valueForKey:] ("@chave" vai ao NSObject sem o '@': o glue passa obj_key) */
fv_t fkvc_coll_key(const fv_ops *o, fv_t coll, const char *key, ferr_t *e);
/* -[NSArray/NSSet/NSOrderedSet valueForKeyPath:], com os operadores @count, @sum, @avg, @min, @max,
 * @unionOfObjects, @distinctUnionOfObjects, @unionOfArrays, @distinctUnionOfArrays, @distinctUnionOfSets */
fv_t fkvc_coll_path(const fv_ops *o, fv_t coll, const char *path, ferr_t *e);
/* -[NSObject valueForKeyPath:]: primeiro componente por valueForKey:, o resto no resultado */
fv_t fkvc_obj_path(const fv_ops *o, fv_t obj, const char *path, ferr_t *e);
void fv_raise(ferr_t *e, const char *name, const char *fmt, ...);

#endif
