/*
 * mOS libSystem — declarações internas do APR-util (apu_onda13_*.c): o que os arquivos dividem entre si e os
 * protótipos do libc que o kshim não traz. Código original do mOS escrito a partir das declarações públicas.
 */
#ifndef MOS_APU_ONDA13_INT_H
#define MOS_APU_ONDA13_INT_H
#include "apu_onda13.h"
#include <ctype.h>

#ifndef errno
#define errno (*__error())
#endif
#undef apr_pcalloc
void *apr_pcalloc(apr_pool_t *p, apr_size_t size);
char *crypt(const char *key, const char *salt);
int vsnprintf(char *b, size_t n, const char *fmt, va_list ap);
int snprintf(char *b, size_t n, const char *fmt, ...);
int fprintf(void *f, const char *fmt, ...);
extern void *__stderrp;

/* apu_onda13_cod.c: base64 sem pool, usado pelo SHA1 de senha e pelo bcrypt */
int mos_apu13_b64(char *dst, const unsigned char *src, int n);
/* apu_onda13_xml.c: texto num buffer do pool que cresce (apr_xml_to_text e o parser) */
#endif
