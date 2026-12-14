/*
 * mOS libSystem — cups_array_t do libcups (cups/array.h): array ordenado (com função de comparação) ou na ordem de
 * inserção, com elemento corrente, pilha de posições salvas (até 32), índice de hash opcional para acelerar a busca
 * e funções de cópia/liberação dos elementos. A semântica do cursor segue a documentação do CUPS: Find/First/Last/
 * Next/Prev/Index movem o corrente; Add/Insert/Remove o ajustam quando os elementos andam.
 */
#include "cups_onda13.h"

#define CUPS13_SALVOS 32

struct _cups_array_s {
    int num, alocados, corrente, insercao, unico, num_salvos;
    int salvos[CUPS13_SALVOS];
    void **elem;
    cups_array_func_t cmp;
    void *dados;
    cups_ahash_func_t hashf;
    int hashtam;
    int *hash;
    cups_acopy_func_t copiaf;
    cups_afree_func_t liberaf;
};

cups_array_t *cupsArrayNew3(cups_array_func_t f, void *d, cups_ahash_func_t h, int hsize, cups_acopy_func_t cf,
                            cups_afree_func_t ff) {
    cups_array_t *a = calloc(1, sizeof *a);
    if (!a) return 0;
    a->cmp = f; a->dados = d;
    a->corrente = -1; a->insercao = -1; a->unico = 1;
    if (hsize > 0 && h) {
        a->hash = malloc((size_t)hsize * sizeof(int));
        if (!a->hash) { free(a); return 0; }
        for (int i = 0; i < hsize; i++) a->hash[i] = -1;
        a->hashf = h; a->hashtam = hsize;
    }
    a->copiaf = cf; a->liberaf = ff;
    return a;
}
cups_array_t *cupsArrayNew2(cups_array_func_t f, void *d, cups_ahash_func_t h, int hsize) {
    return cupsArrayNew3(f, d, h, hsize, 0, 0);
}
cups_array_t *cupsArrayNew(cups_array_func_t f, void *d) { return cupsArrayNew3(f, d, 0, 0, 0, 0); }

void *cupsArrayUserData(cups_array_t *a) { return a ? a->dados : 0; }
int cupsArrayCount(cups_array_t *a) { return a ? a->num : 0; }
int cupsArrayGetIndex(cups_array_t *a) { return a ? a->corrente : -1; }
int cupsArrayGetInsert(cups_array_t *a) { return a ? a->insercao : -1; }

void *cupsArrayCurrent(cups_array_t *a) {
    if (!a || a->corrente < 0 || a->corrente >= a->num) return 0;
    return a->elem[a->corrente];
}
void *cupsArrayFirst(cups_array_t *a) { if (!a) return 0; a->corrente = 0; return cupsArrayCurrent(a); }
void *cupsArrayLast(cups_array_t *a) { if (!a) return 0; a->corrente = a->num - 1; return cupsArrayCurrent(a); }
void *cupsArrayNext(cups_array_t *a) {
    if (!a) return 0;
    if (a->corrente < a->num) a->corrente++;
    return cupsArrayCurrent(a);
}
void *cupsArrayPrev(cups_array_t *a) {
    if (!a) return 0;
    if (a->corrente >= 0) a->corrente--;
    return cupsArrayCurrent(a);
}
void *cupsArrayIndex(cups_array_t *a, int n) {
    if (!a || n < 0 || n >= a->num) return 0;
    a->corrente = n;
    return a->elem[n];
}
int cupsArraySave(cups_array_t *a) {
    if (!a || a->num_salvos >= CUPS13_SALVOS) return 0;
    a->salvos[a->num_salvos++] = a->corrente;
    return 1;
}
void *cupsArrayRestore(cups_array_t *a) {
    if (!a || a->num_salvos <= 0) return 0;
    a->corrente = a->salvos[--a->num_salvos];
    return cupsArrayCurrent(a);
}

/* busca binária a partir de uma dica (o corrente ou o hash); *dif = comparação do elemento com o achado */
static int busca(cups_array_t *a, void *e, int prev, int *dif) {
    if (!a->cmp) {
        for (int i = 0; i < a->num; i++) if (a->elem[i] == e) { *dif = 0; return i; }
        *dif = 1;
        return a->num - 1;
    }
    int esq, dir, atual, d;
    if (prev >= 0 && prev < a->num) {
        d = a->cmp(e, a->elem[prev], a->dados);
        if (!d) { *dif = 0; return prev; }
        if (d < 0) { esq = 0; dir = prev; }
        else { esq = prev; dir = a->num - 1; }
    } else { esq = 0; dir = a->num - 1; }
    atual = esq; d = 1;
    while (dir - esq > 1) {
        atual = (esq + dir) / 2;
        d = a->cmp(e, a->elem[atual], a->dados);
        if (!d) break;
        if (d < 0) dir = atual; else esq = atual;
    }
    if (d) {
        atual = esq;
        d = a->cmp(e, a->elem[esq], a->dados);
        if (d > 0) {
            atual = dir;
            d = a->cmp(e, a->elem[dir], a->dados);
        }
    }
    *dif = d;
    return atual;
}

static int adiciona(cups_array_t *a, void *e, int inserir) {
    if (!a || !e) return 0;
    if (a->num >= a->alocados) {
        int n = a->alocados < 16 ? 16 : a->alocados < 1024 ? a->alocados * 2 : a->alocados + 1024;
        void **ne = realloc(a->elem, (size_t)n * sizeof(void *));
        if (!ne) return 0;
        a->elem = ne; a->alocados = n;
    }
    int pos, dif;
    if (!a->num || !a->cmp) pos = inserir ? 0 : a->num;
    else {
        pos = busca(a, e, a->insercao, &dif);
        if (dif > 0) pos++;
        else if (!dif) {
            a->unico = 0;
            if (inserir) { while (pos > 0 && !a->cmp(e, a->elem[pos - 1], a->dados)) pos--; }
            else { do pos++; while (pos < a->num && !a->cmp(e, a->elem[pos], a->dados)); }
        }
    }
    if (pos < a->num) {
        memmove(a->elem + pos + 1, a->elem + pos, (size_t)(a->num - pos) * sizeof(void *));
        if (a->corrente >= pos) a->corrente++;
        for (int i = 0; i < a->num_salvos; i++) if (a->salvos[i] >= pos) a->salvos[i]++;
    }
    if (a->copiaf) {
        void *c = a->copiaf(e, a->dados);
        if (!c) {
            if (pos < a->num) memmove(a->elem + pos, a->elem + pos + 1, (size_t)(a->num - pos) * sizeof(void *));
            return 0;
        }
        a->elem[pos] = c;
    } else a->elem[pos] = e;
    a->num++;
    a->insercao = pos;
    return 1;
}
int cupsArrayAdd(cups_array_t *a, void *e) { return adiciona(a, e, 0); }
int cupsArrayInsert(cups_array_t *a, void *e) { return adiciona(a, e, 1); }

void *cupsArrayFind(cups_array_t *a, void *e) {
    if (!a || !e || !a->num) return 0;
    int dica, h = -1, dif;
    if (a->hash) {
        h = a->hashf(e, a->dados);
        if (h < 0 || h >= a->hashtam) { a->corrente = -1; return 0; }
        dica = a->hash[h];
        if (dica < 0 || dica >= a->num) dica = a->corrente;
    } else dica = a->corrente;
    int pos = busca(a, e, dica, &dif);
    if (dif) { a->corrente = -1; return 0; }
    if (!a->unico && a->cmp) while (pos > 0 && !a->cmp(e, a->elem[pos - 1], a->dados)) pos--;
    a->corrente = pos;
    if (a->hash) a->hash[h] = pos;
    return a->elem[pos];
}

int cupsArrayRemove(cups_array_t *a, void *e) {
    if (!a || !e || !a->num) return 0;
    int dif, pos = busca(a, e, a->corrente, &dif);
    if (dif) return 0;
    a->num--;
    if (a->liberaf) a->liberaf(a->elem[pos], a->dados);
    if (pos < a->num) memmove(a->elem + pos, a->elem + pos + 1, (size_t)(a->num - pos) * sizeof(void *));
    if (pos <= a->corrente) a->corrente--;
    if (pos < a->insercao) a->insercao--; else if (pos == a->insercao) a->insercao = -1;
    for (int i = 0; i < a->num_salvos; i++) if (pos <= a->salvos[i]) a->salvos[i]--;
    if (a->num <= 1) a->unico = 1;
    if (a->hash) for (int i = 0; i < a->hashtam; i++) a->hash[i] = -1;   /* os índices andaram */
    return 1;
}

void cupsArrayClear(cups_array_t *a) {
    if (!a) return;
    if (a->liberaf) for (int i = 0; i < a->num; i++) a->liberaf(a->elem[i], a->dados);
    a->num = 0; a->corrente = -1; a->insercao = -1; a->unico = 1; a->num_salvos = 0;
    if (a->hash) for (int i = 0; i < a->hashtam; i++) a->hash[i] = -1;
}

void cupsArrayDelete(cups_array_t *a) {
    if (!a) return;
    if (a->liberaf) for (int i = 0; i < a->num; i++) a->liberaf(a->elem[i], a->dados);
    free(a->elem);
    free(a->hash);
    free(a);
}

cups_array_t *cupsArrayDup(cups_array_t *a) {
    if (!a) return 0;
    cups_array_t *d = cupsArrayNew3(a->cmp, a->dados, a->hashf, a->hashtam, a->copiaf, a->liberaf);
    if (!d) return 0;
    if (a->num) {
        d->elem = malloc((size_t)a->num * sizeof(void *));
        if (!d->elem) { cupsArrayDelete(d); return 0; }
        d->alocados = a->num;
        for (int i = 0; i < a->num; i++) {
            d->elem[i] = a->copiaf ? a->copiaf(a->elem[i], a->dados) : a->elem[i];
            d->num = i + 1;
        }
    }
    d->corrente = a->corrente; d->insercao = a->insercao; d->unico = a->unico; d->num_salvos = a->num_salvos;
    memcpy(d->salvos, a->salvos, sizeof d->salvos);
    return d;
}

/* usado pelos outros arquivos: array de strings (strcmp, cópia com strdup) */
static int cmp_str(void *x, void *y, void *d) { (void)d; return strcmp((const char *)x, (const char *)y); }
static void *copia_str(void *e, void *d) { (void)d; return strdup((const char *)e); }
static void libera_str(void *e, void *d) { (void)d; free(e); }
cups_array_t *cups13_array_strings(void) { return cupsArrayNew3(cmp_str, 0, 0, 0, copia_str, libera_str); }
