/*
 * mOS libSystem — APR-util: a camada de banco de dados apr_dbd (apr_dbd.h). Um registro de drivers por nome; um
 * driver que não está registrado é procurado como módulo "apr_dbd_<nome>-1.so" (símbolo "apr_dbd_<nome>_driver")
 * nas pastas de APR_DSOPATH e nas do APR-util, como o APR compilado com módulos. O resto repassa para a tabela de
 * funções do driver, com o layout de driver do APR-util 1.6 (para carregar os módulos de lá). O apr_dbd_prepare
 * traduz os marcadores %s/%d/%pDt... para o formato de parâmetro do driver. Código original do mOS escrito a partir
 * do header público e da documentação.
 */
#include "apu_onda13_int.h"

char *getenv(const char *name);

struct apr_dbd_driver_t {
    const char *name;
    void (*init)(apr_pool_t *pool);
    void *(*native_handle)(apr_dbd_t *handle);
    apr_dbd_t *(*open)(apr_pool_t *pool, const char *params, const char **error);
    apr_status_t (*check_conn)(apr_pool_t *pool, apr_dbd_t *handle);
    apr_status_t (*close)(apr_dbd_t *handle);
    int (*set_dbname)(apr_pool_t *pool, apr_dbd_t *handle, const char *name);
    int (*start_transaction)(apr_pool_t *pool, apr_dbd_t *handle, apr_dbd_transaction_t **trans);
    int (*end_transaction)(apr_dbd_transaction_t *trans);
    int (*query)(apr_dbd_t *handle, int *nrows, const char *statement);
    int (*select)(apr_pool_t *pool, apr_dbd_t *handle, apr_dbd_results_t **res, const char *statement, int random);
    int (*num_cols)(apr_dbd_results_t *res);
    int (*num_tuples)(apr_dbd_results_t *res);
    int (*get_row)(apr_pool_t *pool, apr_dbd_results_t *res, apr_dbd_row_t **row, int rownum);
    const char *(*get_entry)(const apr_dbd_row_t *row, int col);
    const char *(*error)(apr_dbd_t *handle, int errnum);
    const char *(*escape)(apr_pool_t *pool, const char *string, apr_dbd_t *handle);
    int (*prepare)(apr_pool_t *pool, apr_dbd_t *handle, const char *query, const char *label, int nargs, int nvals,
                   apr_dbd_type_e *types, apr_dbd_prepared_t **statement);
    int (*pvquery)(apr_pool_t *pool, apr_dbd_t *handle, int *nrows, apr_dbd_prepared_t *statement, va_list args);
    int (*pvselect)(apr_pool_t *pool, apr_dbd_t *handle, apr_dbd_results_t **res, apr_dbd_prepared_t *statement, int random, va_list args);
    int (*pquery)(apr_pool_t *pool, apr_dbd_t *handle, int *nrows, apr_dbd_prepared_t *statement, const char **args);
    int (*pselect)(apr_pool_t *pool, apr_dbd_t *handle, apr_dbd_results_t **res, apr_dbd_prepared_t *statement, int random, const char **args);
    const char *(*get_name)(const apr_dbd_results_t *res, int col);
    int (*transaction_mode_get)(apr_dbd_transaction_t *trans);
    int (*transaction_mode_set)(apr_dbd_transaction_t *trans, int mode);
    const char *pformat;
    int (*pvbquery)(apr_pool_t *pool, apr_dbd_t *handle, int *nrows, apr_dbd_prepared_t *statement, va_list args);
    int (*pvbselect)(apr_pool_t *pool, apr_dbd_t *handle, apr_dbd_results_t **res, apr_dbd_prepared_t *statement, int random, va_list args);
    int (*pbquery)(apr_pool_t *pool, apr_dbd_t *handle, int *nrows, apr_dbd_prepared_t *statement, const void **args);
    int (*pbselect)(apr_pool_t *pool, apr_dbd_t *handle, apr_dbd_results_t **res, apr_dbd_prepared_t *statement, int random, const void **args);
    apr_status_t (*datum_get)(const apr_dbd_row_t *row, int col, apr_dbd_type_e type, void *data);
};

/* ================================================================ registro de drivers */
static apr_pool_t *dbd13_pool;
static apr_hash_t *dbd13_drivers;
static apr_thread_mutex_t *dbd13_trava;
static int dbd13_iniciado;

static apr_status_t dbd13_limpa(void *d) {
    (void)d;
    dbd13_drivers = NULL;
    dbd13_trava = NULL;
    dbd13_pool = NULL;
    dbd13_iniciado = 0;
    return APR_SUCCESS;
}
apr_status_t apr_dbd_init(apr_pool_t *pool) {
    if (dbd13_iniciado++) return APR_SUCCESS;
    /* o registro vive num pool raiz, limpo junto com o pool de quem iniciou primeiro */
    apr_pool_t *pai = pool;
    while (apr_pool_parent_get(pai)) pai = apr_pool_parent_get(pai);
    apr_status_t st = apr_pool_create_ex(&dbd13_pool, pai, NULL, NULL);
    if (st != APR_SUCCESS) {
        dbd13_iniciado = 0;
        return st;
    }
    dbd13_drivers = apr_hash_make(dbd13_pool);
    apr_thread_mutex_create(&dbd13_trava, APR_THREAD_MUTEX_DEFAULT, dbd13_pool);
    apr_pool_cleanup_register(dbd13_pool, NULL, dbd13_limpa, apr_pool_cleanup_null);
    return APR_SUCCESS;
}
/* procura o módulo nas pastas de APR_DSOPATH e nas pastas padrão do APR-util */
static apr_status_t dbd13_carrega(apr_pool_t *pool, const char *modulo, const char *simbolo, void **sym) {
    const char *env = getenv("APR_DSOPATH");
    const char *caminhos = apr_pstrcat(pool, env ? env : "", env ? ":" : "", "/usr/lib/apr-util-1:/usr/local/lib/apr-util-1", NULL);
    char *lista = apr_pstrdup(pool, caminhos), *ult;
    apr_status_t st = APR_ENOTIMPL;
    for (char *dir = apr_strtok(lista, ":", &ult); dir; dir = apr_strtok(NULL, ":", &ult)) {
        apr_dso_handle_t *h;
        const char *cam = apr_pstrcat(pool, dir, "/", modulo, NULL);
        st = apr_dso_load(&h, cam, dbd13_pool);
        if (st != APR_SUCCESS) continue;
        apr_dso_handle_sym_t s;
        st = apr_dso_sym(&s, h, simbolo);
        if (st != APR_SUCCESS) {
            apr_dso_unload(h);
            continue;
        }
        *sym = (void *)s;
        return APR_SUCCESS;
    }
    /* sem módulo: a mesma resposta do APR-util do macOS, que não traz drivers */
    (void)st;
    return APR_ENOTIMPL;
}
apr_status_t apr_dbd_get_driver(apr_pool_t *pool, const char *name, const apr_dbd_driver_t **driver) {
    if (!dbd13_iniciado) {
        apr_status_t st = apr_dbd_init(pool);
        if (st != APR_SUCCESS) return st;
    }
    if (dbd13_trava) apr_thread_mutex_lock(dbd13_trava);
    *driver = apr_hash_get(dbd13_drivers, name, APR_HASH_KEY_STRING);
    apr_status_t st = APR_SUCCESS;
    if (!*driver) {
        const char *modulo = apr_psprintf(pool, "apr_dbd_%s-1.so", name);
        const char *simbolo = apr_psprintf(pool, "apr_dbd_%s_driver", name);
        void *sym = NULL;
        st = dbd13_carrega(pool, modulo, simbolo, &sym);
        if (st == APR_SUCCESS) {
            *driver = sym;
            apr_hash_set(dbd13_drivers, apr_pstrdup(dbd13_pool, name), APR_HASH_KEY_STRING, *driver);
            if ((*driver)->init) (*driver)->init(pool);
        }
    }
    if (dbd13_trava) apr_thread_mutex_unlock(dbd13_trava);
    return st;
}

/* ================================================================ conexão */
apr_status_t apr_dbd_open_ex(const apr_dbd_driver_t *driver, apr_pool_t *pool, const char *params, apr_dbd_t **handle, const char **error) {
    *handle = driver->open(pool, params, error);
    if (!*handle) return APR_EGENERAL;
    apr_status_t st = apr_dbd_check_conn(driver, pool, *handle);
    if (st != APR_SUCCESS && st != APR_ENOTIMPL) {
        apr_dbd_close(driver, *handle);
        return APR_EGENERAL;
    }
    return APR_SUCCESS;
}
apr_status_t apr_dbd_open(const apr_dbd_driver_t *driver, apr_pool_t *pool, const char *params, apr_dbd_t **handle) {
    return apr_dbd_open_ex(driver, pool, params, handle, NULL);
}
apr_status_t apr_dbd_close(const apr_dbd_driver_t *driver, apr_dbd_t *handle) { return driver->close(handle); }
const char *apr_dbd_name(const apr_dbd_driver_t *driver) { return driver->name; }
void *apr_dbd_native_handle(const apr_dbd_driver_t *driver, apr_dbd_t *handle) { return driver->native_handle(handle); }
int apr_dbd_check_conn(const apr_dbd_driver_t *driver, apr_pool_t *pool, apr_dbd_t *handle) { return driver->check_conn(pool, handle); }
int apr_dbd_set_dbname(const apr_dbd_driver_t *driver, apr_pool_t *pool, apr_dbd_t *handle, const char *name) {
    return driver->set_dbname(pool, handle, name);
}

/* ================================================================ transações e consultas */
int apr_dbd_transaction_start(const apr_dbd_driver_t *driver, apr_pool_t *pool, apr_dbd_t *handle, apr_dbd_transaction_t **trans) {
    return driver->start_transaction(pool, handle, trans);
}
int apr_dbd_transaction_end(const apr_dbd_driver_t *driver, apr_pool_t *pool, apr_dbd_transaction_t *trans) {
    (void)pool;
    return driver->end_transaction(trans);
}
int apr_dbd_transaction_mode_get(const apr_dbd_driver_t *driver, apr_dbd_transaction_t *trans) {
    return driver->transaction_mode_get(trans);
}
int apr_dbd_transaction_mode_set(const apr_dbd_driver_t *driver, apr_dbd_transaction_t *trans, int mode) {
    return driver->transaction_mode_set(trans, mode);
}
int apr_dbd_query(const apr_dbd_driver_t *driver, apr_dbd_t *handle, int *nrows, const char *statement) {
    return driver->query(handle, nrows, statement);
}
int apr_dbd_select(const apr_dbd_driver_t *driver, apr_pool_t *pool, apr_dbd_t *handle, apr_dbd_results_t **res, const char *statement, int random) {
    return driver->select(pool, handle, res, statement, random);
}
int apr_dbd_num_cols(const apr_dbd_driver_t *driver, apr_dbd_results_t *res) { return driver->num_cols(res); }
int apr_dbd_num_tuples(const apr_dbd_driver_t *driver, apr_dbd_results_t *res) { return driver->num_tuples(res); }
int apr_dbd_get_row(const apr_dbd_driver_t *driver, apr_pool_t *pool, apr_dbd_results_t *res, apr_dbd_row_t **row, int rownum) {
    return driver->get_row(pool, res, row, rownum);
}
const char *apr_dbd_get_entry(const apr_dbd_driver_t *driver, apr_dbd_row_t *row, int col) { return driver->get_entry(row, col); }
const char *apr_dbd_get_name(const apr_dbd_driver_t *driver, apr_dbd_results_t *res, int col) { return driver->get_name(res, col); }
const char *apr_dbd_error(const apr_dbd_driver_t *driver, apr_dbd_t *handle, int errnum) { return driver->error(handle, errnum); }
const char *apr_dbd_escape(const apr_dbd_driver_t *driver, apr_pool_t *pool, const char *string, apr_dbd_t *handle) {
    return driver->escape(pool, string, handle);
}
apr_status_t apr_dbd_datum_get(const apr_dbd_driver_t *driver, apr_dbd_row_t *row, int col, apr_dbd_type_e type, void *data) {
    return driver->datum_get(row, col, type, data);
}

/* ================================================================ prepare: %s %d %u %f %hhd %hd %ld %lld %lf %pDt... */
static apr_dbd_type_e dbd13_tipo(const char **pq) {
    const char *q = *pq;              /* q[0] == '%', q[1] é letra */
    apr_dbd_type_e t = APR_DBD_TYPE_NONE;
    switch (q[1]) {
    case 'd': t = APR_DBD_TYPE_INT; break;
    case 'u': t = APR_DBD_TYPE_UINT; break;
    case 'f': t = APR_DBD_TYPE_FLOAT; break;
    case 'h':
        if (q[2] == 'h') {
            if (q[3] == 'd') { t = APR_DBD_TYPE_TINY; q += 2; }
            else if (q[3] == 'u') { t = APR_DBD_TYPE_UTINY; q += 2; }
        } else if (q[2] == 'd') { t = APR_DBD_TYPE_SHORT; q++; }
        else if (q[2] == 'u') { t = APR_DBD_TYPE_USHORT; q++; }
        break;
    case 'l':
        if (q[2] == 'l') {
            if (q[3] == 'd') { t = APR_DBD_TYPE_LONGLONG; q += 2; }
            else if (q[3] == 'u') { t = APR_DBD_TYPE_ULONGLONG; q += 2; }
        } else if (q[2] == 'd') { t = APR_DBD_TYPE_LONG; q++; }
        else if (q[2] == 'u') { t = APR_DBD_TYPE_ULONG; q++; }
        else if (q[2] == 'f') { t = APR_DBD_TYPE_DOUBLE; q++; }
        break;
    case 'p':
        if (q[2] == 'D') {
            static const struct { char c; apr_dbd_type_e t; } dbd13_pd[] = {
                {'t', APR_DBD_TYPE_TEXT}, {'i', APR_DBD_TYPE_TIME}, {'d', APR_DBD_TYPE_DATE}, {'a', APR_DBD_TYPE_DATETIME},
                {'s', APR_DBD_TYPE_TIMESTAMP}, {'z', APR_DBD_TYPE_ZTIMESTAMP}, {'b', APR_DBD_TYPE_BLOB},
                {'c', APR_DBD_TYPE_CLOB}, {'n', APR_DBD_TYPE_NULL},
            };
            for (unsigned i = 0; i < sizeof dbd13_pd / sizeof *dbd13_pd; i++)
                if (q[3] == dbd13_pd[i].c) { t = dbd13_pd[i].t; q += 2; break; }
        }
        break;
    }
    *pq = q + 1;                       /* fica no último caractere do marcador */
    return t == APR_DBD_TYPE_NONE ? APR_DBD_TYPE_STRING : t;
}
int apr_dbd_prepare(const apr_dbd_driver_t *driver, apr_pool_t *pool, apr_dbd_t *handle, const char *query, const char *label,
                    apr_dbd_prepared_t **statement) {
    if (!driver->pformat) return APR_ENOTIMPL;
    int nargs = 0;
    for (const char *q = query; *q; q++) {
        if (q[0] == '%') {
            if (apr_isalpha(q[1])) nargs++;
            else if (q[1] == '%') q++;
        }
    }
    int nvals = nargs;
    apr_size_t tam = strlen(query) + (apr_size_t)nargs * (strlen(driver->pformat) + sizeof(nargs) * 3 + 2) + 1;
    char *pq = apr_palloc(pool, tam), *p = pq;
    apr_dbd_type_e *t = apr_pcalloc(pool, sizeof *t * (apr_size_t)(nargs ? nargs : 1));
    int i = 0;
    for (const char *q = query; *q; q++) {
        if (q[0] == '%' && apr_isalpha(q[1])) {
            t[i] = dbd13_tipo(&q);
            if (t[i] == APR_DBD_TYPE_BLOB || t[i] == APR_DBD_TYPE_CLOB) nvals += 3;   /* tamanho, tabela, coluna */
            p += apr_snprintf(p, tam - (apr_size_t)(p - pq), driver->pformat, ++i);
        } else if (q[0] == '%' && q[1] == '%') {
            *p++ = *q++;
        } else {
            *p++ = *q;
        }
    }
    *p = 0;
    return driver->prepare(pool, handle, pq, label, nargs, nvals, t, statement);
}
int apr_dbd_pquery(const apr_dbd_driver_t *driver, apr_pool_t *pool, apr_dbd_t *handle, int *nrows, apr_dbd_prepared_t *statement,
                   int nargs, const char **args) {
    (void)nargs;
    return driver->pquery(pool, handle, nrows, statement, args);
}
int apr_dbd_pselect(const apr_dbd_driver_t *driver, apr_pool_t *pool, apr_dbd_t *handle, apr_dbd_results_t **res,
                    apr_dbd_prepared_t *statement, int random, int nargs, const char **args) {
    (void)nargs;
    return driver->pselect(pool, handle, res, statement, random, args);
}
int apr_dbd_pvquery(const apr_dbd_driver_t *driver, apr_pool_t *pool, apr_dbd_t *handle, int *nrows, apr_dbd_prepared_t *statement, ...) {
    va_list ap;
    va_start(ap, statement);
    int r = driver->pvquery(pool, handle, nrows, statement, ap);
    va_end(ap);
    return r;
}
int apr_dbd_pvselect(const apr_dbd_driver_t *driver, apr_pool_t *pool, apr_dbd_t *handle, apr_dbd_results_t **res,
                     apr_dbd_prepared_t *statement, int random, ...) {
    va_list ap;
    va_start(ap, random);
    int r = driver->pvselect(pool, handle, res, statement, random, ap);
    va_end(ap);
    return r;
}
int apr_dbd_pbquery(const apr_dbd_driver_t *driver, apr_pool_t *pool, apr_dbd_t *handle, int *nrows, apr_dbd_prepared_t *statement,
                    const void **args) {
    return driver->pbquery(pool, handle, nrows, statement, args);
}
int apr_dbd_pbselect(const apr_dbd_driver_t *driver, apr_pool_t *pool, apr_dbd_t *handle, apr_dbd_results_t **res,
                     apr_dbd_prepared_t *statement, int random, const void **args) {
    return driver->pbselect(pool, handle, res, statement, random, args);
}
int apr_dbd_pvbquery(const apr_dbd_driver_t *driver, apr_pool_t *pool, apr_dbd_t *handle, int *nrows, apr_dbd_prepared_t *statement, ...) {
    va_list ap;
    va_start(ap, statement);
    int r = driver->pvbquery(pool, handle, nrows, statement, ap);
    va_end(ap);
    return r;
}
int apr_dbd_pvbselect(const apr_dbd_driver_t *driver, apr_pool_t *pool, apr_dbd_t *handle, apr_dbd_results_t **res,
                      apr_dbd_prepared_t *statement, int random, ...) {
    va_list ap;
    va_start(ap, random);
    int r = driver->pvbselect(pool, handle, res, statement, random, ap);
    va_end(ap);
    return r;
}
