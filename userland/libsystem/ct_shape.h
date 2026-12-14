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
/* Shaping de um trecho do CTLine (mesma fonte e mesmo script): GSUB com as features padrão do Core Text para texto
 * horizontal (ccmp, locl, rlig, calt, rclt; liga >= 1 soma liga e clig; liga == 2 soma dlig) e o kerning da fonte em
 * dx (unidades da fonte). kern_off[i] != 0 (kCTKernAttributeName == 0 no caractere) desliga o kerning dos pares de que
 * o glifo i faz parte. kern_off pode ser NULL. Devolve 1 se algum glifo ou avanço mudou. */
int cts_line(const cts_font_t *f, unsigned script, int liga, unsigned short *g, long n, const unsigned char *kern_off, int *dx);
/* ---- shaping completo de um trecho (cts_shape): junção do árabe, substituição múltipla e marcas */
#define CTS_FORM_NONE 0
#define CTS_FORM_ISOL 1
#define CTS_FORM_FINA 2
#define CTS_FORM_MEDI 3
#define CTS_FORM_INIT 4
#define CTS_ALL 0x80u
/* formas posicionais (UAX #9 não; é o "Arabic Joining" do capítulo 9 do Unicode) para os caracteres cp[0..n) na ordem
 * lógica: cada letra que junta recebe isol/fina/medi/init; as que não juntam e as transparentes ficam NONE. */
void cts_join(const unsigned *cp, long n, unsigned char *form);
typedef struct {
    unsigned short *g;      /* entrada: os glifos do cmap, um por caractere; saída: os glifos finais */
    long *cl;               /* entrada: o índice do caractere (0..n); saída: o caractere de origem de cada glifo */
    int *adv, *ox, *oy;     /* saída: avanço e deslocamento de cada glifo (unidades da fonte) */
    long n, cap;            /* n glifos; cap = espaço dos vetores (g, cl, adv, ox, oy e os internos) */
    unsigned short space;   /* glifo do espaço: os invisíveis (ZWJ, ZWNJ, marcas de direção...) viram ele, com avanço
                             * zero, como no CoreText; 0 = mantém o glifo e só zera o avanço */
} cts_buf_t;
/* Shaping de um trecho de mesma fonte e script, como o CTLine do macOS: análise de junção (se join), GSUB padrão
 * (as features do cts_line e as formas posicionais), GPOS kern, mark e mkmk, marcas com avanço zero. rtl = o trecho é
 * da direita para a esquerda (o deslocamento das marcas conta os avanços no outro sentido). cp: os caracteres
 * (n deles, um por glifo da entrada); kern_off por caractere (ou NULL). Os componentes de ligadura saem do vetor.
 * hmtx/nhm: a tabela de avanços. Devolve o número de glifos (ou -1 sem memória). */
long cts_shape(const cts_font_t *f, unsigned script, int liga, int join, int rtl, const unsigned *cp,
               const unsigned char *kern_off, const unsigned char *hmtx, long nhmtx, unsigned nhm, cts_buf_t *b);
#endif
