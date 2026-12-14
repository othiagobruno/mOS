/*
 * mOS — Sparse BLAS do vecLib (Sparse/BLAS.h): matrizes esparsas por ponto e por bloco (fixo ou variável) nos quatro
 * tipos (float, double, float complex, double complex), inserção com fila pendente e sparse_commit, extração de
 * linhas, colunas e blocos, produtos matriz-vetor, matriz-matriz densa e esparsa, soluções triangulares, produto
 * externo, permutações, normas (elemento a elemento e de operador, inclusive a norma 2 pelo maior valor singular),
 * traço por diagonal e os utilitários de vetor (empacotar, desempacotar, contar não nulos, produto interno, axpy).
 *
 * Comportamento medido no Accelerate do macOS (tools de sonda em host) e reproduzido aqui:
 *   - inserir de novo numa posição já confirmada substitui o valor; entre repetidas ainda pendentes fica a primeira;
 *     um zero inserido conta como não nulo;
 *   - as propriedades só podem ser postas antes da primeira inserção (SPARSE_CANNOT_SET_PROPERTY); simétrica e
 *     triangular não espelham nem filtram os valores: os produtos usam o que foi inserido; a solução triangular usa
 *     só o triângulo da propriedade e resolve (alpha T) x = b;
 *   - sparse_get_matrix_property devolve o próprio bit da propriedade, ou 0;
 *   - em matrizes de bloco o número de não nulos conta todos os elementos dos blocos inseridos.
 * Tudo calcula em double (complexo em pares re/im, sem as rotinas __muldc3 da libgcc). Código original do mOS (MIT).
 */
#include <stddef.h>
#include <stdint.h>

void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void *realloc(void *p, size_t n);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);
double sqrt(double), fabs(double), hypot(double, double);

#define SP_OK 0
#define SP_ILEGAL (-1000)
#define SP_PROP (-1001)
#define SP_SISTEMA (-1002)
#define P_UTRI 1
#define P_LTRI 2
#define P_USYM 4
#define P_LSYM 8
#define N_ONE 171
#define N_TWO 173
#define N_INF 175
#define N_R1 179
#define CB_ROW 101
#define CB_COL 102
#define CB_NOT 111
#define CB_T 112
#define CB_CT 113

typedef int64_t sidx;
typedef struct { double r, i; } cv;
enum { T_F, T_D, T_CF, T_CD };
typedef struct { sidx i, j; double r, im; uint64_t ord; } ent;
#define SP_MAGIC 0x53504d31u
typedef struct {
    uint32_t magic;
    int tipo, bloco;            /* bloco: 0 ponto, 1 bloco fixo, 2 bloco variável */
    uint64_t M, N;
    uint64_t Mb, Nb;            /* em blocos */
    uint64_t *ro, *co;          /* deslocamento de cada bloco de linha/coluna (Mb+1 e Nb+1 entradas) */
    long prop;
    ent *e;
    size_t n, cap, ncommit;
    uint64_t seq, marca;        /* marca: ord a partir do qual a entrada ainda está pendente */
    size_t *rp;                 /* início de cada linha nos já confirmados (M+1), depois do commit */
    int inseriu;
} smat;

static smat *sm(void *A) { smat *m = A; return m && m->magic == SP_MAGIC ? m : 0; }
static cv cmk(double r, double i) { cv c = {r, i}; return c; }
static cv cad(cv a, cv b) { return cmk(a.r + b.r, a.i + b.i); }
static cv cml(cv a, cv b) { return cmk(a.r * b.r - a.i * b.i, a.r * b.i + a.i * b.r); }
static cv ccj(cv a) { return cmk(a.r, -a.i); }
static cv cdv(cv a, cv b) {
    if (b.i == 0) return cmk(a.r / b.r, a.i / b.r);
    double d = b.r * b.r + b.i * b.i;
    return cmk((a.r * b.r + a.i * b.i) / d, (a.i * b.r - a.r * b.i) / d);
}
static double cab(cv a) { return a.i == 0 ? fabs(a.r) : hypot(a.r, a.i); }

static cv ld(int t, const void *p, long k) {
    switch (t) {
    case T_F: return cmk(((const float *)p)[k], 0);
    case T_D: return cmk(((const double *)p)[k], 0);
    case T_CF: return cmk(((const float *)p)[2 * k], ((const float *)p)[2 * k + 1]);
    default: return cmk(((const double *)p)[2 * k], ((const double *)p)[2 * k + 1]);
    }
}
static void st(int t, void *p, long k, cv v) {
    switch (t) {
    case T_F: ((float *)p)[k] = (float)v.r; break;
    case T_D: ((double *)p)[k] = v.r; break;
    case T_CF: ((float *)p)[2 * k] = (float)v.r; ((float *)p)[2 * k + 1] = (float)v.i; break;
    default: ((double *)p)[2 * k] = v.r; ((double *)p)[2 * k + 1] = v.i; break;
    }
}

/* ---------------------------------------------------------------- criação */
static smat *novo(int t, uint64_t M, uint64_t N) {
    smat *m = calloc(1, sizeof *m);
    if (!m) return 0;
    m->magic = SP_MAGIC; m->tipo = t; m->M = M; m->N = N;
    return m;
}
static smat *cria_ponto(int t, uint64_t M, uint64_t N) {
    if (!M || !N) return 0;
    return novo(t, M, N);
}
static smat *cria_bloco(int t, uint64_t Mb, uint64_t Nb, const uint64_t *K, const uint64_t *L, uint64_t k, uint64_t l) {
    if (!Mb || !Nb) return 0;
    if (!K && (!k || !l)) return 0;
    uint64_t *ro = malloc((Mb + 1) * sizeof *ro), *co = malloc((Nb + 1) * sizeof *co);
    if (!ro || !co) { free(ro); free(co); return 0; }
    ro[0] = co[0] = 0;
    for (uint64_t b = 0; b < Mb; b++) {
        uint64_t s = K ? K[b] : k;
        if (!s) { free(ro); free(co); return 0; }
        ro[b + 1] = ro[b] + s;
    }
    for (uint64_t b = 0; b < Nb; b++) {
        uint64_t s = L ? L[b] : l;
        if (!s) { free(ro); free(co); return 0; }
        co[b + 1] = co[b] + s;
    }
    smat *m = novo(t, ro[Mb], co[Nb]);
    if (!m) { free(ro); free(co); return 0; }
    m->bloco = K ? 2 : 1; m->Mb = Mb; m->Nb = Nb; m->ro = ro; m->co = co;
    return m;
}

/* ---------------------------------------------------------------- inserção e commit */
static int poe(smat *m, sidx i, sidx j, cv v) {
    if (i < 0 || j < 0 || (uint64_t)i >= m->M || (uint64_t)j >= m->N) return SP_ILEGAL;
    if (m->n == m->cap) {
        size_t nc = m->cap ? m->cap * 2 : 16;
        ent *ne = realloc(m->e, nc * sizeof *ne);
        if (!ne) return SP_SISTEMA;
        m->e = ne; m->cap = nc;
    }
    ent *e = &m->e[m->n++];
    e->i = i; e->j = j; e->r = v.r; e->im = v.i; e->ord = m->seq++;
    m->inseriu = 1;
    return SP_OK;
}
static int ent_menor(const ent *a, const ent *b) {
    if (a->i != b->i) return a->i < b->i;
    if (a->j != b->j) return a->j < b->j;
    return a->ord < b->ord;
}
/* ordenação por intercalação (estável e sem recursão profunda) */
static int ordena(ent *v, size_t n) {
    if (n < 2) return 0;
    ent *t = malloc(n * sizeof *t);
    if (!t) return -1;
    for (size_t w = 1; w < n; w *= 2) {
        for (size_t lo = 0; lo < n; lo += 2 * w) {
            size_t mid = lo + w < n ? lo + w : n, hi = lo + 2 * w < n ? lo + 2 * w : n, a = lo, b = mid, k = lo;
            while (a < mid && b < hi) t[k++] = ent_menor(&v[b], &v[a]) ? v[b++] : v[a++];
            while (a < mid) t[k++] = v[a++];
            while (b < hi) t[k++] = v[b++];
        }
        memcpy(v, t, n * sizeof *t);
    }
    free(t);
    return 0;
}
static int commit(smat *m) {
    if (m->ncommit == m->n && m->rp) return SP_OK;
    if (ordena(m->e, m->n)) return SP_SISTEMA;
    /* repetidas na mesma posição: a primeira pendente vence e substitui o valor já confirmado (medido no macOS,
       que não documenta o caso) */
    size_t k = 0;
    for (size_t a = 0; a < m->n; a++) {
        if (k && m->e[k - 1].i == m->e[a].i && m->e[k - 1].j == m->e[a].j) {
            if (m->e[k - 1].ord < m->marca && m->e[a].ord >= m->marca) m->e[k - 1] = m->e[a];
        } else m->e[k++] = m->e[a];
    }
    m->n = m->ncommit = k;
    m->marca = m->seq;
    size_t *rp = realloc(m->rp, (m->M + 1) * sizeof *rp);
    if (!rp) return SP_SISTEMA;
    m->rp = rp;
    size_t a = 0;
    for (uint64_t r = 0; r <= m->M; r++) {
        while (a < m->n && (uint64_t)m->e[a].i < r) a++;
        rp[r] = a;
    }
    return SP_OK;
}
static cv ev(const ent *e) { return cmk(e->r, e->im); }

int sparse_commit(void *A) {
    smat *m = sm(A);
    if (!m) return SP_ILEGAL;
    return commit(m);
}
int sparse_matrix_destroy(void *A) {
    smat *m = sm(A);
    if (!m) return SP_ILEGAL;
    m->magic = 0;
    free(m->e); free(m->rp); free(m->ro); free(m->co); free(m);
    return SP_OK;
}
long sparse_get_matrix_property(void *A, int p) {
    smat *m = sm(A);
    return m ? (m->prop & p) : 0;
}
int sparse_set_matrix_property(void *A, int p) {
    smat *m = sm(A);
    if (!m) return SP_ILEGAL;
    if (p != P_UTRI && p != P_LTRI && p != P_USYM && p != P_LSYM) return SP_ILEGAL;
    if (m->inseriu) return SP_PROP;
    m->prop |= p;
    return SP_OK;
}
uint64_t sparse_get_matrix_number_of_rows(void *A) { smat *m = sm(A); return m ? m->M : 0; }
uint64_t sparse_get_matrix_number_of_columns(void *A) { smat *m = sm(A); return m ? m->N : 0; }
long sparse_get_matrix_nonzero_count(void *A) {
    smat *m = sm(A);
    if (!m) return SP_ILEGAL;
    if (commit(m)) return SP_SISTEMA;
    return (long)m->n;
}
long sparse_get_matrix_nonzero_count_for_row(void *A, sidx i) {
    smat *m = sm(A);
    if (!m) return SP_ILEGAL;
    if (i < 0 || (uint64_t)i >= m->M) return SP_ILEGAL;
    if (commit(m)) return SP_SISTEMA;
    return (long)(m->rp[i + 1] - m->rp[i]);
}
long sparse_get_matrix_nonzero_count_for_column(void *A, sidx j) {
    smat *m = sm(A);
    if (!m) return SP_ILEGAL;
    if (j < 0 || (uint64_t)j >= m->N) return SP_ILEGAL;
    if (commit(m)) return SP_SISTEMA;
    long c = 0;
    for (size_t a = 0; a < m->n; a++) c += m->e[a].j == j;
    return c;
}
long sparse_get_block_dimension_for_row(void *A, sidx i) {
    smat *m = sm(A);
    if (!m || !m->bloco) return 0;
    if (i < 0 || (uint64_t)i >= m->Mb) return SP_ILEGAL;
    return (long)(m->ro[i + 1] - m->ro[i]);
}
long sparse_get_block_dimension_for_col(void *A, sidx j) {
    smat *m = sm(A);
    if (!m || !m->bloco) return 0;
    if (j < 0 || (uint64_t)j >= m->Nb) return SP_ILEGAL;
    return (long)(m->co[j + 1] - m->co[j]);
}

/* ---------------------------------------------------------------- inserções tipadas (núcleo) */
static int g_ins_entry(void *A, int t, cv v, sidx i, sidx j) {
    smat *m = sm(A);
    if (!m || m->tipo != t || m->bloco) return SP_ILEGAL;
    return poe(m, i, j, v);
}
static int g_ins_entries(void *A, int t, uint64_t n, const void *val, const sidx *ix, const sidx *jx) {
    smat *m = sm(A);
    if (!m || m->tipo != t || m->bloco || (n && (!val || !ix || !jx))) return SP_ILEGAL;
    for (uint64_t k = 0; k < n; k++)
        if (ix[k] < 0 || jx[k] < 0 || (uint64_t)ix[k] >= m->M || (uint64_t)jx[k] >= m->N) return SP_ILEGAL;
    for (uint64_t k = 0; k < n; k++) { int e = poe(m, ix[k], jx[k], ld(t, val, (long)k)); if (e) return e; }
    return SP_OK;
}
static int g_ins_col(void *A, int t, sidx j, uint64_t nz, const void *val, const sidx *ix) {
    smat *m = sm(A);
    if (!m || m->tipo != t || m->bloco || j < 0 || (uint64_t)j >= m->N) return SP_ILEGAL;
    for (uint64_t k = 0; k < nz; k++) if (ix[k] < 0 || (uint64_t)ix[k] >= m->M) return SP_ILEGAL;
    for (uint64_t k = 0; k < nz; k++) { int e = poe(m, ix[k], j, ld(t, val, (long)k)); if (e) return e; }
    return SP_OK;
}
static int g_ins_row(void *A, int t, sidx i, uint64_t nz, const void *val, const sidx *jx) {
    smat *m = sm(A);
    if (!m || m->tipo != t || m->bloco || i < 0 || (uint64_t)i >= m->M) return SP_ILEGAL;
    for (uint64_t k = 0; k < nz; k++) if (jx[k] < 0 || (uint64_t)jx[k] >= m->N) return SP_ILEGAL;
    for (uint64_t k = 0; k < nz; k++) { int e = poe(m, i, jx[k], ld(t, val, (long)k)); if (e) return e; }
    return SP_OK;
}
static int g_ins_block(void *A, int t, const void *val, uint64_t rs, uint64_t cs, sidx bi, sidx bj) {
    smat *m = sm(A);
    if (!m || m->tipo != t || !m->bloco || !val) return SP_ILEGAL;
    if (bi < 0 || bj < 0 || (uint64_t)bi >= m->Mb || (uint64_t)bj >= m->Nb) return SP_ILEGAL;
    uint64_t r0 = m->ro[bi], r1 = m->ro[bi + 1], c0 = m->co[bj], c1 = m->co[bj + 1];
    for (uint64_t r = r0; r < r1; r++)
        for (uint64_t c = c0; c < c1; c++) {
            int e = poe(m, (sidx)r, (sidx)c, ld(t, val, (long)((r - r0) * rs + (c - c0) * cs)));
            if (e) return e;
        }
    return SP_OK;
}
static int g_ext_block(void *A, int t, sidx bi, sidx bj, uint64_t rs, uint64_t cs, void *val) {
    smat *m = sm(A);
    if (!m || m->tipo != t || !m->bloco || !val) return SP_ILEGAL;
    if (bi < 0 || bj < 0 || (uint64_t)bi >= m->Mb || (uint64_t)bj >= m->Nb) return SP_ILEGAL;
    if (commit(m)) return SP_SISTEMA;
    uint64_t r0 = m->ro[bi], r1 = m->ro[bi + 1], c0 = m->co[bj], c1 = m->co[bj + 1];
    for (uint64_t r = r0; r < r1; r++) {
        for (uint64_t c = c0; c < c1; c++) st(t, val, (long)((r - r0) * rs + (c - c0) * cs), cmk(0, 0));
        for (size_t a = m->rp[r]; a < m->rp[r + 1]; a++)
            if ((uint64_t)m->e[a].j >= c0 && (uint64_t)m->e[a].j < c1)
                st(t, val, (long)((r - r0) * rs + ((uint64_t)m->e[a].j - c0) * cs), ev(&m->e[a]));
    }
    return SP_OK;
}
static int g_ext_row(void *A, int t, sidx row, sidx c0, sidx *cend, uint64_t nz, void *val, sidx *jx) {
    smat *m = sm(A);
    if (!m || m->tipo != t || m->bloco || row < 0 || (uint64_t)row >= m->M) return SP_ILEGAL;
    if (commit(m)) return SP_SISTEMA;
    size_t a = m->rp[row], b = m->rp[row + 1];
    while (a < b && m->e[a].j < c0) a++;
    uint64_t k = 0;
    for (; a < b && k < nz; a++, k++) { st(t, val, (long)k, ev(&m->e[a])); jx[k] = m->e[a].j; }
    if (cend) *cend = a < b ? m->e[a].j : (sidx)m->N;
    return (int)k;
}
static int g_ext_col(void *A, int t, sidx col, sidx r0, sidx *rend, uint64_t nz, void *val, sidx *ix) {
    smat *m = sm(A);
    if (!m || m->tipo != t || m->bloco || col < 0 || (uint64_t)col >= m->N) return SP_ILEGAL;
    if (commit(m)) return SP_SISTEMA;
    uint64_t k = 0;
    sidx prox = (sidx)m->M;
    for (uint64_t r = (uint64_t)(r0 < 0 ? 0 : r0); r < m->M; r++)
        for (size_t a = m->rp[r]; a < m->rp[r + 1]; a++)
            if (m->e[a].j == col) {
                if (k < nz) { st(t, val, (long)k, ev(&m->e[a])); ix[k] = m->e[a].i; k++; }
                else { prox = m->e[a].i; goto fim; }
            }
fim:
    if (rend) *rend = prox;
    return (int)k;
}

/* ---------------------------------------------------------------- nível 2 e 3 */
static int op_ok(int t, int tr) { (void)t; return tr == CB_NOT || tr == CB_T || tr == CB_CT; }
static cv opv(const ent *e, int tr) { cv v = ev(e); return tr == CB_CT ? ccj(v) : v; }
/* y = alpha op(A) x + y */
static int g_mv(int t, int tr, cv alpha, void *A, const void *x, sidx incx, void *y, sidx incy) {
    smat *m = sm(A);
    if (!m || m->tipo != t || !op_ok(t, tr) || !x || !y) return SP_ILEGAL;
    if (commit(m)) return SP_SISTEMA;
    uint64_t ny = tr == CB_NOT ? m->M : m->N;
    cv *acc = calloc(ny ? ny : 1, sizeof *acc);
    if (!acc) return SP_SISTEMA;
    for (size_t a = 0; a < m->n; a++) {
        const ent *e = &m->e[a];
        sidx ri = tr == CB_NOT ? e->i : e->j, ci = tr == CB_NOT ? e->j : e->i;
        acc[ri] = cad(acc[ri], cml(opv(e, tr), ld(t, x, (long)(ci * incx))));
    }
    for (uint64_t r = 0; r < ny; r++) st(t, y, (long)((sidx)r * incy), cad(ld(t, y, (long)((sidx)r * incy)), cml(alpha, acc[r])));
    free(acc);
    return SP_OK;
}
/* C = alpha op(A) B + C, B com n colunas */
static int g_mm(int t, int ord, int tr, uint64_t n, cv alpha, void *A, const void *B, uint64_t ldb, void *C, uint64_t ldc) {
    smat *m = sm(A);
    if (!m || m->tipo != t || !op_ok(t, tr) || (ord != CB_ROW && ord != CB_COL) || !B || !C) return SP_ILEGAL;
    uint64_t rows = tr == CB_NOT ? m->M : m->N, inner = tr == CB_NOT ? m->N : m->M;
    if (ord == CB_ROW ? (ldb < n || ldc < n) : (ldb < inner || ldc < rows)) return SP_ILEGAL;
    if (commit(m)) return SP_SISTEMA;
    cv *acc = calloc(rows * n ? rows * n : 1, sizeof *acc);
    if (!acc) return SP_SISTEMA;
#define IX(M_, r, c, ld_) (ord == CB_ROW ? (long)((r) * (ld_) + (c)) : (long)((c) * (ld_) + (r)))
    for (size_t a = 0; a < m->n; a++) {
        const ent *e = &m->e[a];
        sidx ri = tr == CB_NOT ? e->i : e->j, ci = tr == CB_NOT ? e->j : e->i;
        cv v = opv(e, tr);
        for (uint64_t c = 0; c < n; c++) acc[ri * n + c] = cad(acc[ri * n + c], cml(v, ld(t, B, IX(B, (uint64_t)ci, c, ldb))));
    }
    for (uint64_t r = 0; r < rows; r++)
        for (uint64_t c = 0; c < n; c++) {
            long k = IX(C, r, c, ldc);
            st(t, C, k, cad(ld(t, C, k), cml(alpha, acc[r * n + c])));
        }
#undef IX
    free(acc);
    return SP_OK;
}
/* C (denso M x N_B) = alpha op(A) B + C, B esparsa */
static int g_mmsp(int t, int ord, int tr, cv alpha, void *A, void *Bm, void *C, uint64_t ldc) {
    smat *m = sm(A), *b = sm(Bm);
    if (!m || !b || m->tipo != t || b->tipo != t || !op_ok(t, tr) || (ord != CB_ROW && ord != CB_COL) || !C) return SP_ILEGAL;
    uint64_t rows = tr == CB_NOT ? m->M : m->N, inner = tr == CB_NOT ? m->N : m->M, n = b->N;
    if (inner != b->M) return SP_ILEGAL;
    if (ord == CB_ROW ? ldc < n : ldc < rows) return SP_ILEGAL;
    if (commit(m) || commit(b)) return SP_SISTEMA;
    cv *acc = calloc(rows * n ? rows * n : 1, sizeof *acc);
    if (!acc) return SP_SISTEMA;
    for (size_t a = 0; a < m->n; a++) {
        const ent *e = &m->e[a];
        sidx ri = tr == CB_NOT ? e->i : e->j, ci = tr == CB_NOT ? e->j : e->i;
        cv v = opv(e, tr);
        for (size_t q = b->rp[ci]; q < b->rp[ci + 1]; q++)
            acc[ri * n + b->e[q].j] = cad(acc[ri * n + b->e[q].j], cml(v, ev(&b->e[q])));
    }
    for (uint64_t r = 0; r < rows; r++)
        for (uint64_t c = 0; c < n; c++) {
            long k = ord == CB_ROW ? (long)(r * ldc + c) : (long)(c * ldc + r);
            st(t, C, k, cad(ld(t, C, k), cml(alpha, acc[r * n + c])));
        }
    free(acc);
    return SP_OK;
}
/* resolve (alpha op(T)) X = B no lugar; X tem nrhs colunas, elemento (r, c) em get/put */
static int g_trsolve(int t, int tr, uint64_t nrhs, cv alpha, void *T, void *B, int ord, uint64_t ldb, sidx inc) {
    smat *m = sm(T);
    if (!m || m->tipo != t || !op_ok(t, tr) || !B) return SP_ILEGAL;
    int up = (m->prop & P_UTRI) != 0, lo = (m->prop & P_LTRI) != 0;
    if (!up && !lo) return SP_ILEGAL;
    if (m->M != m->N) return SP_ILEGAL;
    if (ord && ord != CB_ROW && ord != CB_COL) return SP_ILEGAL;
    if (ord && (ord == CB_ROW ? ldb < nrhs : ldb < m->M)) return SP_ILEGAL;
    if (commit(m)) return SP_SISTEMA;
    uint64_t n = m->M;
    /* triângulo efetivo do sistema: op(T) de uma superior é inferior quando transposta */
    int sup = tr == CB_NOT ? up : !up;
    cv *diag = calloc(n, sizeof *diag);
    cv *x = malloc(n * sizeof *x);
    if (!diag || !x) { free(diag); free(x); return SP_SISTEMA; }
    for (size_t a = 0; a < m->n; a++) if (m->e[a].i == m->e[a].j) diag[m->e[a].i] = ev(&m->e[a]);
    for (uint64_t c = 0; c < nrhs; c++) {
#define PB(r) (ord ? (ord == CB_ROW ? (long)((r) * ldb + c) : (long)(c * ldb + (r))) : (long)((sidx)(r) * inc))
        for (uint64_t r = 0; r < n; r++) x[r] = ld(t, B, PB(r));
        if (tr == CB_NOT) {
            /* por linhas: x_r = (b_r - alpha sum_{k no triângulo, k != r} T_rk x_k) / (alpha T_rr) */
            for (uint64_t q = 0; q < n; q++) {
                uint64_t r = sup ? n - 1 - q : q;
                cv s = x[r];
                for (size_t a = m->rp[r]; a < m->rp[r + 1]; a++) {
                    sidx k = m->e[a].j;
                    if ((uint64_t)k == r) continue;
                    if (up ? (uint64_t)k > r : (uint64_t)k < r) { cv p = cml(cml(alpha, ev(&m->e[a])), x[k]); s = cmk(s.r - p.r, s.i - p.i); }
                }
                x[r] = cdv(s, cml(alpha, diag[r]));
            }
        } else {
            /* transposta: varre as linhas de T na ordem da solução e espalha a contribuição */
            for (uint64_t q = 0; q < n; q++) {
                uint64_t r = sup ? n - 1 - q : q;
                cv d = diag[r];
                if (tr == CB_CT) d = ccj(d);
                x[r] = cdv(x[r], cml(alpha, d));
                for (size_t a = m->rp[r]; a < m->rp[r + 1]; a++) {
                    sidx k = m->e[a].j;
                    if ((uint64_t)k == r) continue;
                    if (up ? (uint64_t)k > r : (uint64_t)k < r) {
                        cv v = opv(&m->e[a], tr);
                        cv p = cml(cml(alpha, v), x[r]);
                        x[k] = cmk(x[k].r - p.r, x[k].i - p.i);
                    }
                }
            }
        }
        for (uint64_t r = 0; r < n; r++) st(t, B, PB(r), x[r]);
#undef PB
    }
    free(diag); free(x);
    return SP_OK;
}
static int g_outer(int t, uint64_t M, uint64_t N, uint64_t nz, cv alpha, const void *x, sidx incx, const void *y,
                   const sidx *iy, void **C) {
    if (!C) return SP_ILEGAL;
    if (nz > N) return SP_ILEGAL;
    smat *m = cria_ponto(t, M, N);
    if (!m) { *C = 0; return SP_SISTEMA; }
    for (uint64_t r = 0; r < M; r++) {
        cv xr = cml(alpha, ld(t, x, (long)((sidx)r * incx)));
        for (uint64_t k = 0; k < nz; k++) {
            int e = poe(m, (sidx)r, iy[k], cml(xr, ld(t, y, (long)k)));
            if (e) { sparse_matrix_destroy(m); *C = 0; return e; }
        }
    }
    *C = m;
    return SP_OK;
}
/* troca sequencial como na documentação: para cada i, troca A[i,:] com A[perm[i],:] */
static int g_perm(void *A, int t, const sidx *perm, int linhas) {
    smat *m = sm(A);
    if (!m || m->tipo != t || !perm) return SP_ILEGAL;
    if (commit(m)) return SP_SISTEMA;
    uint64_t n = linhas ? m->M : m->N;
    sidx *conteudo = malloc(n * sizeof *conteudo), *destino = malloc(n * sizeof *destino);
    if (!conteudo || !destino) { free(conteudo); free(destino); return SP_SISTEMA; }
    for (uint64_t i = 0; i < n; i++) conteudo[i] = (sidx)i;
    for (uint64_t i = 0; i < n; i++) {
        sidx p = perm[i];
        if (p < 0 || (uint64_t)p >= n) continue;
        sidx tmp = conteudo[i]; conteudo[i] = conteudo[p]; conteudo[p] = tmp;
    }
    for (uint64_t i = 0; i < n; i++) destino[conteudo[i]] = (sidx)i;
    for (size_t a = 0; a < m->n; a++) {
        if (linhas) m->e[a].i = destino[m->e[a].i]; else m->e[a].j = destino[m->e[a].j];
        m->e[a].ord = a;
    }
    free(conteudo); free(destino);
    m->ncommit = (size_t)-1;   /* força reordenar */
    return commit(m);
}
static double g_enorm(void *A, int t, int nrm) {
    smat *m = sm(A);
    if (!m || m->tipo != t || commit(m)) return 0;
    double s = 0;
    if (nrm == N_ONE) { for (size_t a = 0; a < m->n; a++) s += cab(ev(&m->e[a])); return s; }
    if (nrm == N_TWO) { for (size_t a = 0; a < m->n; a++) { double v = cab(ev(&m->e[a])); s += v * v; } return sqrt(s); }
    if (nrm == N_INF) { for (size_t a = 0; a < m->n; a++) { double v = cab(ev(&m->e[a])); if (v > s) s = v; } return s; }
    if (nrm == N_R1) {
        double *col = calloc(m->N, sizeof *col);
        if (!col) return 0;
        for (size_t a = 0; a < m->n; a++) { double v = cab(ev(&m->e[a])); col[m->e[a].j] += v * v; }
        for (uint64_t j = 0; j < m->N; j++) s += sqrt(col[j]);
        free(col);
        return s;
    }
    return 0;
}
/* maior valor singular: iteração de potência em A^H A, até estabilizar */
static double sigma_max(smat *m) {
    uint64_t n = m->N;
    cv *v = malloc(n * sizeof *v), *w = malloc(m->M * sizeof *w), *u = malloc(n * sizeof *u);
    double lam = 0;
    if (!v || !w || !u) goto fim;
    for (uint64_t j = 0; j < n; j++) v[j] = cmk(1.0 + (double)(j % 7) * 0.1, 0);
    for (int it = 0; it < 2000; it++) {
        double nv = 0;
        for (uint64_t j = 0; j < n; j++) nv += v[j].r * v[j].r + v[j].i * v[j].i;
        nv = sqrt(nv);
        if (nv == 0) break;
        for (uint64_t j = 0; j < n; j++) v[j] = cmk(v[j].r / nv, v[j].i / nv);
        for (uint64_t i = 0; i < m->M; i++) w[i] = cmk(0, 0);
        for (size_t a = 0; a < m->n; a++) w[m->e[a].i] = cad(w[m->e[a].i], cml(ev(&m->e[a]), v[m->e[a].j]));
        for (uint64_t j = 0; j < n; j++) u[j] = cmk(0, 0);
        for (size_t a = 0; a < m->n; a++) u[m->e[a].j] = cad(u[m->e[a].j], cml(ccj(ev(&m->e[a])), w[m->e[a].i]));
        double nu = 0;
        for (uint64_t j = 0; j < n; j++) nu += u[j].r * u[j].r + u[j].i * u[j].i;
        nu = sqrt(nu);
        double ant = lam;
        lam = nu;
        cv *t = v; v = u; u = t;
        if (it > 5 && fabs(lam - ant) <= 1e-15 * lam) break;
    }
fim:
    free(v); free(w); free(u);
    return sqrt(lam);
}
static double g_onorm(void *A, int t, int nrm) {
    smat *m = sm(A);
    if (!m || m->tipo != t || commit(m)) return 0;
    double s = 0;
    if (nrm == N_ONE || nrm == N_INF) {
        uint64_t n = nrm == N_ONE ? m->N : m->M;
        double *acc = calloc(n ? n : 1, sizeof *acc);
        if (!acc) return 0;
        for (size_t a = 0; a < m->n; a++) acc[nrm == N_ONE ? m->e[a].j : m->e[a].i] += cab(ev(&m->e[a]));
        for (uint64_t k = 0; k < n; k++) if (acc[k] > s) s = acc[k];
        free(acc);
        return s;
    }
    if (nrm == N_TWO) return sigma_max(m);
    return 0;
}
static cv g_trace(void *A, int t, sidx off) {
    smat *m = sm(A);
    cv s = cmk(0, 0);
    if (!m || m->tipo != t || commit(m)) return s;
    for (size_t a = 0; a < m->n; a++) if (m->e[a].j - m->e[a].i == off) s = cad(s, ev(&m->e[a]));
    return s;
}

/* ---------------------------------------------------------------- nível 1 e utilitários */
static cv g_dot_dense(int t, uint64_t nz, const void *x, const sidx *ix, const void *y, sidx incy) {
    cv s = cmk(0, 0);
    for (uint64_t k = 0; k < nz; k++) s = cad(s, cml(ld(t, x, (long)k), ld(t, y, (long)(ix[k] * incy))));
    return s;
}
static cv g_dot_sparse(int t, uint64_t nx, uint64_t ny, const void *x, const sidx *ix, const void *y, const sidx *iy) {
    cv s = cmk(0, 0);
    uint64_t a = 0, b = 0;
    while (a < nx && b < ny) {
        if (ix[a] == iy[b]) { s = cad(s, cml(ld(t, x, (long)a), ld(t, y, (long)b))); a++; b++; }
        else if (ix[a] < iy[b]) a++;
        else b++;
    }
    return s;
}
static void g_axpy(int t, uint64_t nz, cv alpha, const void *x, const sidx *ix, void *y, sidx incy) {
    for (uint64_t k = 0; k < nz; k++) {
        long p = (long)(ix[k] * incy);
        st(t, y, p, cad(ld(t, y, p), cml(alpha, ld(t, x, (long)k))));
    }
}
static double g_vnorm(int t, uint64_t nz, const void *x, int nrm) {
    double s = 0;
    for (uint64_t k = 0; k < nz; k++) {
        double v = cab(ld(t, x, (long)k));
        if (nrm == N_ONE) s += v;
        else if (nrm == N_INF) { if (v > s) s = v; }
        else s += v * v;
    }
    return nrm == N_ONE || nrm == N_INF ? s : sqrt(s);   /* R1 em vetor cai na norma 2, como no macOS */
}
static long g_nzcount(int t, uint64_t n, const void *x, sidx inc) {
    long c = 0;
    for (uint64_t k = 0; k < n; k++) { cv v = ld(t, x, (long)((sidx)k * inc)); c += v.r != 0 || v.i != 0; }
    return c;
}
static long g_pack(int t, uint64_t n, uint64_t nz, const void *x, sidx inc, void *y, sidx *iy) {
    uint64_t c = 0;
    for (uint64_t k = 0; k < n && c < nz; k++) {
        cv v = ld(t, x, (long)((sidx)k * inc));
        if (v.r != 0 || v.i != 0) { st(t, y, (long)c, v); iy[c] = (sidx)k; c++; }
    }
    return (long)c;
}
static void g_unpack(int t, uint64_t n, uint64_t nz, int zero, const void *x, const sidx *ix, void *y, sidx inc) {
    if (zero) for (uint64_t k = 0; k < n; k++) st(t, y, (long)((sidx)k * inc), cmk(0, 0));
    for (uint64_t k = 0; k < nz; k++) st(t, y, (long)(ix[k] * inc), ld(t, x, (long)k));
}

/* ---------------------------------------------------------------- entradas públicas, um bloco por tipo */
#define FAMILIA(SUF, ET, TT, TOCV, FROMCV, NT)                                                                                   \
    void *sparse_matrix_create_##SUF(uint64_t M, uint64_t N) { return cria_ponto(TT, M, N); }                                \
    void *sparse_matrix_block_create_##SUF(uint64_t Mb, uint64_t Nb, uint64_t k, uint64_t l) { return cria_bloco(TT, Mb, Nb, 0, 0, k, l); } \
    void *sparse_matrix_variable_block_create_##SUF(uint64_t Mb, uint64_t Nb, const uint64_t *K, const uint64_t *L) {        \
        if (!K || !L) return 0;                                                                                              \
        return cria_bloco(TT, Mb, Nb, K, L, 0, 0);                                                                           \
    }                                                                                                                        \
    int sparse_insert_entry_##SUF(void *A, ET v, sidx i, sidx j) { return g_ins_entry(A, TT, TOCV(v), i, j); }               \
    int sparse_insert_entries_##SUF(void *A, uint64_t n, const ET *v, const sidx *ix, const sidx *jx) { return g_ins_entries(A, TT, n, v, ix, jx); } \
    int sparse_insert_col_##SUF(void *A, sidx j, uint64_t nz, const ET *v, const sidx *ix) { return g_ins_col(A, TT, j, nz, v, ix); } \
    int sparse_insert_row_##SUF(void *A, sidx i, uint64_t nz, const ET *v, const sidx *jx) { return g_ins_row(A, TT, i, nz, v, jx); } \
    int sparse_insert_block_##SUF(void *A, const ET *v, uint64_t rs, uint64_t cs, sidx bi, sidx bj) { return g_ins_block(A, TT, v, rs, cs, bi, bj); } \
    int sparse_extract_block_##SUF(void *A, sidx bi, sidx bj, uint64_t rs, uint64_t cs, ET *v) { return g_ext_block(A, TT, bi, bj, rs, cs, v); } \
    int sparse_extract_sparse_row_##SUF(void *A, sidx r, sidx c0, sidx *ce, uint64_t nz, ET *v, sidx *jx) { return g_ext_row(A, TT, r, c0, ce, nz, v, jx); } \
    int sparse_extract_sparse_column_##SUF(void *A, sidx c, sidx r0, sidx *re, uint64_t nz, ET *v, sidx *ix) { return g_ext_col(A, TT, c, r0, re, nz, v, ix); } \
    int sparse_matrix_vector_product_dense_##SUF(int tr, ET alpha, void *A, const ET *x, sidx incx, ET *y, sidx incy) {      \
        return g_mv(TT, tr, TOCV(alpha), A, x, incx, y, incy);                                                                \
    }                                                                                                                        \
    int sparse_vector_triangular_solve_dense_##SUF(int tr, ET alpha, void *T, ET *x, sidx incx) {                           \
        return g_trsolve(TT, tr, 1, TOCV(alpha), T, x, 0, 0, incx);                                                          \
    }                                                                                                                        \
    int sparse_matrix_triangular_solve_dense_##SUF(int ord, int tr, uint64_t nrhs, ET alpha, void *T, ET *B, uint64_t ldb) { \
        if (ord != CB_ROW && ord != CB_COL) return SP_ILEGAL;                                                                \
        return g_trsolve(TT, tr, nrhs, TOCV(alpha), T, B, ord, ldb, 0);                                                      \
    }                                                                                                                        \
    int sparse_matrix_product_dense_##SUF(int ord, int tr, uint64_t n, ET alpha, void *A, const ET *B, uint64_t ldb, ET *C, uint64_t ldc) { \
        return g_mm(TT, ord, tr, n, TOCV(alpha), A, B, ldb, C, ldc);                                                         \
    }                                                                                                                        \
    int sparse_matrix_product_sparse_##SUF(int ord, int tr, ET alpha, void *A, void *B, ET *C, uint64_t ldc) {              \
        return g_mmsp(TT, ord, tr, TOCV(alpha), A, B, C, ldc);                                                               \
    }                                                                                                                        \
    int sparse_outer_product_dense_##SUF(uint64_t M, uint64_t N, uint64_t nz, ET alpha, const ET *x, sidx incx, const ET *y, const sidx *iy, void **C) { \
        return g_outer(TT, M, N, nz, TOCV(alpha), x, incx, y, iy, C);                                                        \
    }                                                                                                                        \
    int sparse_permute_rows_##SUF(void *A, const sidx *p) { return g_perm(A, TT, p, 1); }                                    \
    int sparse_permute_cols_##SUF(void *A, const sidx *p) { return g_perm(A, TT, p, 0); }                                    \
    NT sparse_elementwise_norm_##SUF(void *A, int n) { return (NT)g_enorm(A, TT, n); }                                       \
    NT sparse_operator_norm_##SUF(void *A, int n) { return (NT)g_onorm(A, TT, n); }                                          \
    ET sparse_matrix_trace_##SUF(void *A, sidx off) { cv r = g_trace(A, TT, off); return FROMCV(r); }                        \
    ET sparse_inner_product_dense_##SUF(uint64_t nz, const ET *x, const sidx *ix, const ET *y, sidx incy) {                  \
        cv r = g_dot_dense(TT, nz, x, ix, y, incy); return FROMCV(r);                                                        \
    }                                                                                                                        \
    ET sparse_inner_product_sparse_##SUF(uint64_t nx, uint64_t ny, const ET *x, const sidx *ix, const ET *y, const sidx *iy) { \
        cv r = g_dot_sparse(TT, nx, ny, x, ix, y, iy); return FROMCV(r);                                                     \
    }                                                                                                                        \
    void sparse_vector_add_with_scale_dense_##SUF(uint64_t nz, ET alpha, const ET *x, const sidx *ix, ET *y, sidx incy) {   \
        g_axpy(TT, nz, TOCV(alpha), x, ix, y, incy);                                                                         \
    }                                                                                                                        \
    NT sparse_vector_norm_##SUF(uint64_t nz, const ET *x, const sidx *ix, int n) { (void)ix; return (NT)g_vnorm(TT, nz, x, n); } \
    long sparse_get_vector_nonzero_count_##SUF(uint64_t n, const ET *x, sidx inc) { return g_nzcount(TT, n, x, inc); }     \
    long sparse_pack_vector_##SUF(uint64_t n, uint64_t nz, const ET *x, sidx inc, ET *y, sidx *iy) { return g_pack(TT, n, nz, x, inc, y, iy); } \
    void sparse_unpack_vector_##SUF(uint64_t n, uint64_t nz, _Bool zero, const ET *x, const sidx *ix, ET *y, sidx inc) {    \
        g_unpack(TT, n, nz, zero, x, ix, y, inc);                                                                            \
    }

#define TOR(v) cmk((double)(v), 0)
#define FRF(c) ((float)(c).r)
#define FRD(c) ((c).r)
#define TOC(v) cmk((double)__real__(v), (double)__imag__(v))
#define FRCF(c) __builtin_complex((float)(c).r, (float)(c).i)
#define FRCD(c) __builtin_complex((c).r, (c).i)
FAMILIA(float, float, T_F, TOR, FRF, float)
FAMILIA(double, double, T_D, TOR, FRD, double)
FAMILIA(float_complex, float _Complex, T_CF, TOC, FRCF, float)
FAMILIA(double_complex, double _Complex, T_CD, TOC, FRCD, double)
