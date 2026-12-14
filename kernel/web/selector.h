/* mOS — seletores CSS (Selectors Level 4) para o DOM (kernel/web/selector.c) */
#pragma once
#include "web.h"

typedef struct sel_list sel_list;
typedef struct {
    node_t *scope;    /* :scope (o elemento do querySelector/matches; NULL ou o documento = :root) */
    bool quirks;      /* documento em quirks: #id e .classe sem caixa */
    node_t *target;   /* :target (o elemento do fragmento do URL) */
} sel_ctx;

sel_list *sel_parse(const char *src, int len);   /* NULL: seletor inválido (SyntaxError) ou sem memória */
void      sel_free(sel_list *l);
/* para a cascata: especificidade, id e classe do composto mais à direita (chave de índice) e se há pseudo-elemento */
void      sel_info(const sel_list *l, int *spec, const char **id, const char **cls, bool *pelem);
bool      sel_match(const sel_list *l, node_t *n, const sel_ctx *c);
bool      sel_quirks(doc_t *d);
