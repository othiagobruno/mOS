/*
 * mOS libSystem — declarações internas do núcleo do libapr-1 (apr_onda12_n_*.c): pools, cadeias, tabelas, tempo,
 * aleatório e o resto que não é E/S. Código original do mOS escrito a partir das declarações públicas do APR.
 */
#ifndef MOS_APR_ONDA12_N_H
#define MOS_APR_ONDA12_N_H
#include "apr_onda12.h"
#include <ctype.h>

#ifndef errno
#define errno (*__error())
#endif
/* limites que o kshim/stdint.h não define */
#ifndef INT64_MAX
#define INT64_MAX 0x7fffffffffffffffLL
#endif
#ifndef INT64_MIN
#define INT64_MIN (-INT64_MAX - 1)
#endif
#ifndef UINT64_MAX
#define UINT64_MAX 0xffffffffffffffffULL
#endif
#ifndef INT32_MAX
#define INT32_MAX 0x7fffffff
#endif
#ifndef INT32_MIN
#define INT32_MIN (-INT32_MAX - 1)
#endif
#ifndef UINT32_MAX
#define UINT32_MAX 0xffffffffu
#endif
#define M_ISGRAPH(c) ((c) > 0x20 && (c) < 0x7f)
#define M_ISPUNCT(c) (M_ISGRAPH(c) && !isalnum(c))

char *strsignal(int s);
char *nl_langinfo(int item);
int killpg(int pg, int s);
int fprintf(void *f, const char *fmt, ...);
/* o apr_onda12.h tira o macro apr_pcalloc: aqui fica o protótipo da função */
void *apr_pcalloc(apr_pool_t *p, apr_size_t size);

/* apr_onda12_n_fmt.c: número em decimal num buffer (sem pool), usado pelo vformatter e por apr_itoa */
apr_size_t mos_apr12n_strfsize(apr_off_t size, char *buf);
/* apr_onda12_n_pool.c: roda os cleanups de filho de todos os pools (fork/exec) */
void mos_apr12n_cleanup_for_exec(apr_pool_t *p);
/* apr_onda12_n_rand.c: SHA-256 de um bloco (usado pelo UUID e pelo gerador) */
void mos_apr12n_sha256(const void *dados, apr_size_t n, unsigned char saida[32]);
/* apr_onda12_n_misc.c: inicialização do apr_signal_description_get */
#endif
