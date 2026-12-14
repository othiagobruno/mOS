/* mOS — o leitor de PDF do libSystem (userland/libsystem/pdf_core.c: xref clássica e em stream, reparo, object
 * streams, filtros, criptografia R2..R6) compilado dentro do kernel, para a Pré-Visualização (pdfview.c).
 * O mesmo arquivo serve aos dois lados: aqui ele entra com PDF_KERNEL, a alocação vai para o heap do kernel e o
 * FlateDecode usa o inflate do kernel (kernel/fs/inflate.c) no lugar do zlib. */
#include "kernel.h"
#include "fs.h"

#define PDF_KERNEL 1
static void *pk_malloc(usize n) { return kmalloc(n); }
static void *pk_calloc(usize n, usize sz) { return kcalloc(n, sz); }
static void *pk_realloc(void *p, usize n) { return krealloc(p, n); }
static void pk_free(void *p) { kfree(p); }
#define malloc pk_malloc
#define calloc pk_calloc
#define realloc pk_realloc
#define free pk_free

/* zlib ou deflate cru de tamanho desconhecido: o inflate do kernel recusa quando falta espaço, então o buffer
 * cresce até caber (até 256 MiB). Dados corrompidos dão stream vazio, sem derrubar a página. */
static int pdf_kernel_inflate(const u8 *in, usize n, u8 **out, usize *on) {
    usize cap = n * 4 + 1024, lim = (usize)256 << 20;
    for (;;) {
        u8 *b = kmalloc(cap);
        if (!b) return -1;
        i64 r = zlib_decompress(in, n, b, cap);
        if (r >= 0) { *out = b; *on = (usize)r; return 0; }
        kfree(b);
        if (cap >= lim) break;
        cap = cap * 4 > lim ? lim : cap * 4;
    }
    *out = kmalloc(1);
    *on = 0;
    return *out ? 0 : -1;
}

#include "userland/libsystem/pdf_core.c"

/* ---------------------------------------------------------------- arena temporária do conteúdo de página
 * Os operandos que o léxico cria (números, nomes, strings dos operadores) iriam para a arena do documento e se
 * acumulariam a cada vez que a página fosse desenhada de novo. Durante cada chamada ao léxico a arena do documento
 * é trocada por uma temporária, que o renderizador solta no fim da página. Os objetos indiretos (recursos, fontes,
 * imagens) continuam sendo carregados fora dessas chamadas, na arena do documento. */
pdf_obj *pdfk_lex_next(pdf_lexer *L, void **tmp) {
    pdf_doc *d = L->doc;
    pdf_chunk *keep = d->arena;
    d->arena = *tmp;
    pdf_obj *o = pdf_lex_next(L);
    *tmp = d->arena;
    d->arena = keep;
    return o;
}
pdf_obj *pdfk_lex_inline_image(pdf_lexer *L, void **tmp) {
    pdf_doc *d = L->doc;
    pdf_chunk *keep = d->arena;
    d->arena = *tmp;
    pdf_obj *o = pdf_lex_inline_image(L);
    *tmp = d->arena;
    d->arena = keep;
    return o;
}
void pdfk_tmp_free(void *tmp) {
    pdf_chunk *c = tmp;
    while (c) { pdf_chunk *n = c->next; kfree(c); c = n; }
}
