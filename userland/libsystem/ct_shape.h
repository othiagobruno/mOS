/* mOS Core Text — substituição (GSUB) e kerning (GPOS 'kern' e tabela 'kern' antiga) sobre um vetor de glifos, em C
 * puro (ct_shape.c). Só tipos básicos do C: o cabeçalho entra no libSystem e no teste de host (tools/ct_shape_host.c). */
#ifndef MOS_CT_SHAPE_H
#define MOS_CT_SHAPE_H
typedef struct {
    const unsigned char *gsub, *gpos, *gdef, *kern;
    long ngsub, ngpos, ngdef, nkern;
} cts_font_t;
#define CTS_DELETED 0xFFFFu   /* componente absorvido por uma ligadura (o macOS põe 0xFFFF com avanço zero) */
#define CTS_TAG(a, b, c, d) ((unsigned)(a) << 24 | (unsigned)(b) << 16 | (unsigned)(c) << 8 | (unsigned)(d))
/* Aplica as features dadas (tags) do GSUB a g[0..n). A contagem não muda: o glifo de uma ligadura fica na posição do
 * primeiro componente e os outros viram CTS_DELETED (que as lookups seguintes pulam). Devolve quantas posições
 * mudaram. script: tag preferida (0 = 'latn', depois 'DFLT', depois o primeiro script do GSUB). */
long cts_substitute(const cts_font_t *f, unsigned script, const unsigned *feats, int nfeats, unsigned short *g, long n);
/* Kerning: dx[i] (unidades da fonte) recebe o ajuste de avanço do glifo i. GPOS 'kern' (pares, formatos 1 e 2, e
 * extensão); sem GPOS com 'kern', a tabela 'kern' antiga (formato 0, horizontal). Pula CTS_DELETED. Devolve 1 se
 * algum par foi aplicado. */
int cts_kern(const cts_font_t *f, unsigned script, const unsigned short *g, long n, int *dx);
#endif
