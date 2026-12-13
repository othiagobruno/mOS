/* mOS libSystem — objetos do asl(3), compartilhados por oslog.c (mensagens, cliente, busca) e asl_obj.c (listas,
 * retain/release, iteração, formatação, saídas por descritor). O primeiro campo é a marca do tipo. */
#ifndef MOS_ASL_TIPOS_H
#define MOS_ASL_TIPOS_H
/* rc = referências a mais (asl_retain); tipo = ASL_TYPE_MSG (0) ou ASL_TYPE_QUERY (1) */
typedef struct { char magic[4]; int n; char *k[32], *v[32]; unsigned op[32]; unsigned tipo; int rc; } aslmsg_t;
/* saída de asl_add_output_file: descritor, filtro de níveis e formato (asl_format) */
typedef struct { int fd, filtro; char *fmt_msg, *fmt_tempo; unsigned cod; } asl_saida_t;
typedef struct { char magic[4]; char ident[64]; int opts, filter; int rc; int nsaidas; asl_saida_t saidas[8]; char facility[64]; } aslclient_t;
/* resposta de asl_search e lista (ASL_TYPE_LIST, marca "aslr"): i = posição de iteração, cap = espaço em m */
typedef struct { char magic[4]; int n, i; aslmsg_t **m; int rc, cap; } aslresp_t;
#endif
