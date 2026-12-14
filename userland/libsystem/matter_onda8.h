/* mOS libSystem — Matter (onda 8): o que matter_onda8.c (tabelas, propriedades, clusters) e matter_onda8_classes.c (as
 * classes com comportamento próprio) compartilham. Código original do mOS (MIT). */
#pragma once
#include "foundation.h"
#include "libc.h"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
const char *sel_getName(SEL s);
void *_Block_copy(const void *b);
void _Block_release(const void *b);
void *dispatch_get_global_queue(long prio, unsigned long flags);
void dispatch_async_f(void *q, void *ctx, void (*fn)(void *));
void *calloc(size_t n, size_t m);
void free(void *p);
void objc_msgSendSuper(void);
#define MT_BLK_FN(b) (((void **)(b))[2])

/* propriedade de uma classe do header: kind 'o' objeto, 'c' objeto copiado, 'w' objeto fraco, 'b' bloco; escalares
 * 'B' BOOL, 'q'/'i'/'s'/'h' com sinal (64/32/16/8), 'Q'/'I'/'S'/'C' sem sinal, 'd' double, 'f' float.
 * fl: 1 readonly, 2 não nula, 8 apelido (deprecated) ou de categoria — fica fora dos padrões e da descrição. */
typedef struct { const char *nome, *getter, *tipo, *alias; char kind; unsigned char fl; } mt_prop_t;
typedef struct { const char *sel; const char *k[10]; unsigned char n; } mt_init_t;
/* fam: 0 classe com código próprio, 1 dados (structs, eventos, parâmetros de comando), 2 resposta de comando,
 * 3 MTRBaseCluster*, 4 MTRCluster*. fl: 1 NSSecureCoding, 2 NSCopying. */
typedef struct {
    cx_class_t *c, *m;
    const char *nome, *sup;
    const mt_prop_t *p;
    unsigned short np;
    unsigned char fam, fl;
    u32 cid;
    const char *const *resp;
    const mt_init_t *ini;
} mt_cls_t;
typedef struct { u32 cid, id; const char *nome, *real; unsigned char fl; } mt_id_t;
typedef struct { u32 cid, id; const char *nome; unsigned char req, resp; } mt_cmd_t;
typedef struct { u32 id; unsigned char util; const char *nome; } mt_dt_t;

/* MTRErrorCode */
enum { MT_E_GERAL = 1, MT_E_TEXTO = 2, MT_E_INTEIRO = 3, MT_E_ARG = 4, MT_E_TAMANHO = 5, MT_E_ESTADO = 6, MT_E_TEMPO = 9, MT_E_BUFFER = 10,
       MT_E_ESQUEMA_DESC = 12, MT_E_ESQUEMA = 13, MT_E_TLV = 14, MT_E_CANCELADO = 16, MT_E_NAO_ACHOU = 19 };

id mt8_cls(const char *n);
id mt8_bag(id o);
id mt8_get(id o, const char *k);
void mt8_put(id o, const char *k, id v);
void mt8_put_copy(id o, const char *k, id v);
id mt8_num_u(u64 v);
id mt8_num_i(i64 v);
id mt8_num_b(BOOL v);
u64 mt8_u(id n);
i64 mt8_i(id n);
double mt8_d(id n);
BOOL mt8_b(id n);
id mt8_new(const char *cls);
id mt8_str(const char *s);
id mt8_data(const void *p, u64 n);
id mt8_erro(long codigo, const char *texto);
id mt8_erro_ie(long codigo);
void mt8_set_err(id *out, id e);
/* chama o bloco na fila (nil = fila global) com 0, 1 ou 2 argumentos objeto */
void mt8_async(id fila, void *blk, int n, id a, id b);
void mt8_async_0(id fila, void *blk);
id mt8_super_init(id s);
void mt8_super_dealloc(id s);
const mt_cls_t *mt8_ent(cx_class_t *k);
const mt_cls_t *mt8_ent_nome(const char *n);
/* nomes das constantes e ids */
const char *mt8_cluster_nome(u32 cid);
int mt8_attr_id(u32 cid, const char *nome, u64 n, u32 *out);
int mt8_cmd_id(u32 cid, const char *nome, u64 n, u32 *out);
void mt8_log(long tipo, const char *texto);
/* dicionário de valor de dados (MTRTypeKey/MTRValueKey) */
id mt8_dv(const char *tipo, id valor);
id mt8_dv_para_objc(id dv, const char *tipo_prop);
extern const mt_dt_t *mt8_devtypes;
extern u64 mt8_ndevtypes;
extern const void *MTRErrorDomain, *MTRInteractionErrorDomain, *MTRAttributePathKey, *MTREventPathKey, *MTRCommandPathKey,
    *MTRDataKey, *MTRErrorKey, *MTRTypeKey, *MTRValueKey, *MTREventNumberKey, *MTREventPriorityKey, *MTREventTimeTypeKey,
    *MTREventSystemUpTimeKey, *MTREventTimestampDateKey;
id MTRClusterNameForID(u32 cid);
id MTRAttributeNameForID(u32 cid, u32 aid);
id MTREventNameForID(u32 cid, u32 eid);
