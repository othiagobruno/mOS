/*
 * mOS libSystem — APR-util: clientes de memcached (apr_memcache.h, protocolo de texto) e de redis (apr_redis.h,
 * RESP) sobre apr_socket. Os servidores ficam numa tabela com o mesmo laço do APR para achar um vivo pelo hash
 * (crc32), com nova tentativa nos mortos a cada 5 s. Cada servidor guarda um cache próprio de conexões abertas
 * (lista protegida por mutex, com limite de conexões e espera numa variável de condição), no lugar do apr_reslist
 * que o APR usa. Código original do mOS escrito a partir dos headers públicos.
 */
#include "apu_onda13_int.h"

/* ================================================================ crc32 (polinômio 0xEDB88320) */
static apr_uint32_t rede13_crc_tab[256];
static int rede13_crc_pronta;
static void rede13_crc_monta(void) {
    for (apr_uint32_t i = 0; i < 256; i++) {
        apr_uint32_t c = i;
        for (int k = 0; k < 8; k++) c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;
        rede13_crc_tab[i] = c;
    }
    rede13_crc_pronta = 1;
}
static apr_uint32_t rede13_crc32(const char *d, apr_size_t n) {
    if (!rede13_crc_pronta) rede13_crc_monta();
    apr_uint32_t crc = ~0u;
    for (apr_size_t i = 0; i < n; i++) crc = (crc >> 8) ^ rede13_crc_tab[(crc ^ (unsigned char)d[i]) & 0xff];
    return ~crc;
}

/* ================================================================ conexões */
typedef struct rede13_conn {
    apr_pool_t *p;
    apr_socket_t *sock;
    char buf[4096];
    apr_size_t ini, fim;
    char *linha;              /* última linha lida, sem o CRLF */
    apr_size_t clinha;
    struct rede13_conn *prox;
} rede13_conn;
typedef struct {
    apr_thread_mutex_t *trava;
    apr_thread_cond_t *cond;
    rede13_conn *livres;
    apr_pool_t *p;
    const char *host;
    apr_port_t porta;
    apr_interval_time_t to;   /* timeout de leitura e escrita; -1 bloqueia */
    apr_uint32_t max, abertas;
} rede13_cache;

static apr_status_t rede13_cache_limpa(void *d) {
    rede13_cache *c = d;
    for (rede13_conn *k = c->livres; k; k = k->prox) apr_socket_close(k->sock);
    c->livres = NULL;
    return APR_SUCCESS;
}
static apr_status_t rede13_cache_cria(rede13_cache **pc, apr_pool_t *p, const char *host, apr_port_t porta,
                                      apr_uint32_t max, apr_interval_time_t to) {
    rede13_cache *c = apr_pcalloc(p, sizeof *c);
    apr_status_t st = apr_thread_mutex_create(&c->trava, APR_THREAD_MUTEX_DEFAULT, p);
    if (st != APR_SUCCESS) return st;
    st = apr_thread_cond_create(&c->cond, p);
    if (st != APR_SUCCESS) return st;
    c->p = p;
    c->host = host;
    c->porta = porta;
    c->max = max ? max : 1;
    c->to = to;
    apr_pool_cleanup_register(p, c, rede13_cache_limpa, apr_pool_cleanup_null);
    *pc = c;
    return APR_SUCCESS;
}
static apr_status_t rede13_abre(rede13_cache *c, rede13_conn **pk) {
    apr_pool_t *np;
    apr_status_t st = apr_pool_create_ex(&np, c->p, NULL, NULL);
    if (st != APR_SUCCESS) return st;
    rede13_conn *k = apr_pcalloc(np, sizeof *k);
    k->p = np;
    apr_sockaddr_t *sa;
    st = apr_sockaddr_info_get(&sa, c->host, APR_UNSPEC, c->porta, 0, np);
    if (st == APR_SUCCESS) st = apr_socket_create(&k->sock, sa->family, SOCK_STREAM, 0, np);
    if (st == APR_SUCCESS) st = apr_socket_timeout_set(k->sock, 1 * APR_USEC_PER_SEC);
    if (st == APR_SUCCESS) st = apr_socket_connect(k->sock, sa);
    if (st == APR_SUCCESS) st = apr_socket_timeout_set(k->sock, c->to);
    if (st != APR_SUCCESS) {
        if (k->sock) apr_socket_close(k->sock);
        apr_pool_destroy(np);
        return st;
    }
    *pk = k;
    return APR_SUCCESS;
}
static apr_status_t rede13_pega(rede13_cache *c, rede13_conn **pk) {
    apr_thread_mutex_lock(c->trava);
    while (!c->livres && c->abertas >= c->max) apr_thread_cond_wait(c->cond, c->trava);
    if (c->livres) {
        *pk = c->livres;
        c->livres = (*pk)->prox;
        apr_thread_mutex_unlock(c->trava);
        return APR_SUCCESS;
    }
    c->abertas++;
    apr_status_t st = rede13_abre(c, pk);
    if (st != APR_SUCCESS) {
        c->abertas--;
        apr_thread_cond_signal(c->cond);
    }
    apr_thread_mutex_unlock(c->trava);
    return st;
}
static void rede13_devolve(rede13_cache *c, rede13_conn *k) {
    apr_thread_mutex_lock(c->trava);
    k->prox = c->livres;
    c->livres = k;
    apr_thread_cond_signal(c->cond);
    apr_thread_mutex_unlock(c->trava);
}
/* conexão com erro: fecha e some com ela */
static void rede13_descarta(rede13_cache *c, rede13_conn *k) {
    apr_thread_mutex_lock(c->trava);
    apr_socket_close(k->sock);
    free(k->linha);
    apr_pool_destroy(k->p);
    c->abertas--;
    apr_thread_cond_signal(c->cond);
    apr_thread_mutex_unlock(c->trava);
}
static apr_status_t rede13_envia(rede13_conn *k, const char *d, apr_size_t n) {
    while (n) {
        apr_size_t m = n;
        apr_status_t st = apr_socket_send(k->sock, d, &m);
        if (st != APR_SUCCESS) return st;
        d += m;
        n -= m;
    }
    return APR_SUCCESS;
}
static apr_status_t rede13_enche(rede13_conn *k) {
    apr_size_t m = sizeof k->buf;
    apr_status_t st = apr_socket_recv(k->sock, k->buf, &m);
    if (m == 0 && st == APR_SUCCESS) st = APR_EOF;
    if (m == 0) return st;
    k->ini = 0;
    k->fim = m;
    return APR_SUCCESS;
}
/* lê uma linha até o LF; k->linha fica sem o CRLF */
static apr_status_t rede13_linha(rede13_conn *k, apr_size_t *pn) {
    apr_size_t n = 0;
    for (;;) {
        if (k->ini == k->fim) {
            apr_status_t st = rede13_enche(k);
            if (st != APR_SUCCESS) return st;
        }
        char c = k->buf[k->ini++];
        if (n + 2 > k->clinha) {
            k->clinha = k->clinha ? k->clinha * 2 : 256;
            k->linha = realloc(k->linha, k->clinha);
            if (!k->linha) return APR_ENOMEM;
        }
        if (c == '\n') break;
        k->linha[n++] = c;
    }
    if (n && k->linha[n - 1] == '\r') n--;
    k->linha[n] = 0;
    if (pn) *pn = n;
    return APR_SUCCESS;
}
static apr_status_t rede13_bytes(rede13_conn *k, char *dst, apr_size_t n) {
    while (n) {
        if (k->ini == k->fim) {
            apr_status_t st = rede13_enche(k);
            if (st != APR_SUCCESS) return st;
        }
        apr_size_t m = k->fim - k->ini;
        if (m > n) m = n;
        if (dst) {
            memcpy(dst, k->buf + k->ini, m);
            dst += m;
        }
        k->ini += m;
        n -= m;
    }
    return APR_SUCCESS;
}
static int rede13_comeca(const char *s, const char *pref) { return !strncmp(s, pref, strlen(pref)); }

/* ================================================================ memcache: servidores */
#define MC_CACHE(ms) ((rede13_cache *)(void *)(ms)->conns)

apr_uint32_t apr_memcache_hash_crc32(void *baton, const char *data, const apr_size_t data_len) {
    (void)baton;
    return rede13_crc32(data, data_len);
}
apr_uint32_t apr_memcache_hash_default(void *baton, const char *data, const apr_size_t data_len) {
    return (apr_memcache_hash_crc32(baton, data, data_len) >> 16) & 0x7fff;
}
apr_uint32_t apr_memcache_hash(apr_memcache_t *mc, const char *data, const apr_size_t data_len) {
    if (mc->hash_func) return mc->hash_func(mc->hash_baton, data, data_len);
    return apr_memcache_hash_default(NULL, data, data_len);
}
apr_status_t apr_memcache_enable_server(apr_memcache_t *mc, apr_memcache_server_t *ms) {
    (void)mc;
    ms->status = APR_MC_SERVER_LIVE;
    return APR_SUCCESS;
}
apr_status_t apr_memcache_disable_server(apr_memcache_t *mc, apr_memcache_server_t *ms) {
    (void)mc;
    ms->btime = apr_time_now();
    ms->status = APR_MC_SERVER_DEAD;
    return APR_SUCCESS;
}
apr_memcache_server_t *apr_memcache_find_server_hash_default(void *baton, apr_memcache_t *mc, const apr_uint32_t hash) {
    (void)baton;
    apr_memcache_server_t *ms = NULL;
    apr_uint32_t h = hash ? hash : 1, i = 0;
    apr_time_t agora = 0;
    if (!mc->ntotal) return NULL;
    do {
        ms = mc->live_servers[h % mc->ntotal];
        if (ms->status == APR_MC_SERVER_LIVE) break;
        if (!agora) agora = apr_time_now();
        apr_thread_mutex_lock(ms->lock);
        /* servidor morto: tenta de novo a cada 5 s, com um "version" */
        if (agora - ms->btime > apr_time_from_sec(5)) {
            char *v;
            ms->btime = agora;
            apr_pool_t *tp;
            if (apr_pool_create_ex(&tp, ms->p, NULL, NULL) == APR_SUCCESS) {
                apr_status_t st = apr_memcache_version(ms, tp, &v);
                apr_pool_destroy(tp);
                if (st == APR_SUCCESS) {
                    ms->status = APR_MC_SERVER_LIVE;
                    apr_thread_mutex_unlock(ms->lock);
                    break;
                }
            }
        }
        apr_thread_mutex_unlock(ms->lock);
        h++;
        i++;
    } while (i < mc->ntotal);
    if (i == mc->ntotal) ms = NULL;
    return ms;
}
apr_memcache_server_t *apr_memcache_find_server_hash(apr_memcache_t *mc, const apr_uint32_t hash) {
    if (mc->server_func) return mc->server_func(mc->server_baton, mc, hash);
    return apr_memcache_find_server_hash_default(NULL, mc, hash);
}
apr_memcache_server_t *apr_memcache_find_server(apr_memcache_t *mc, const char *host, apr_port_t port) {
    for (int i = 0; i < mc->ntotal; i++)
        if (!strcmp(mc->live_servers[i]->host, host) && mc->live_servers[i]->port == port) return mc->live_servers[i];
    return NULL;
}
apr_status_t apr_memcache_add_server(apr_memcache_t *mc, apr_memcache_server_t *ms) {
    /* como o APR, não recusa um servidor repetido */
    if (mc->ntotal >= mc->nalloc) return APR_ENOMEM;
    mc->live_servers[mc->ntotal++] = ms;
    ms->status = APR_MC_SERVER_LIVE;
    return APR_SUCCESS;
}
apr_status_t apr_memcache_server_create(apr_pool_t *p, const char *host, apr_port_t port, apr_uint32_t min, apr_uint32_t smax,
                                        apr_uint32_t max, apr_uint32_t ttl, apr_memcache_server_t **ns) {
    (void)min; (void)smax; (void)ttl;
    apr_pool_t *np;
    apr_status_t st = apr_pool_create_ex(&np, p, NULL, NULL);
    if (st != APR_SUCCESS) return st;
    apr_memcache_server_t *s = apr_pcalloc(np, sizeof *s);
    s->p = np;
    s->host = apr_pstrdup(np, host);
    s->port = port;
    s->status = APR_MC_SERVER_LIVE;
    st = apr_thread_mutex_create(&s->lock, APR_THREAD_MUTEX_DEFAULT, np);
    if (st != APR_SUCCESS) return st;
    rede13_cache *c;
    st = rede13_cache_cria(&c, np, s->host, port, max, -1);
    if (st != APR_SUCCESS) return st;
    /* o campo conns guarda o cache de conexões do mOS, não um apr_reslist */
    s->conns = (apr_reslist_t *)(void *)c;
    *ns = s;
    return APR_SUCCESS;
}
apr_status_t apr_memcache_create(apr_pool_t *p, apr_uint16_t max_servers, apr_uint32_t flags, apr_memcache_t **mc) {
    apr_memcache_t *m = apr_pcalloc(p, sizeof *m);
    m->p = p;
    m->flags = flags;
    m->nalloc = max_servers;
    m->ntotal = 0;
    m->live_servers = apr_pcalloc(p, (apr_size_t)max_servers * sizeof *m->live_servers);
    *mc = m;
    return APR_SUCCESS;
}

/* ================================================================ memcache: comandos */
/* acha o servidor da chave e pega uma conexão */
static apr_status_t mc_conexao(apr_memcache_t *mc, const char *key, apr_memcache_server_t **pms, rede13_conn **pk) {
    apr_uint32_t h = apr_memcache_hash(mc, key, strlen(key));
    apr_memcache_server_t *ms = apr_memcache_find_server_hash(mc, h);
    if (!ms) return APR_NOTFOUND;
    apr_status_t st = rede13_pega(MC_CACHE(ms), pk);
    if (st != APR_SUCCESS) {
        apr_memcache_disable_server(mc, ms);
        return st;
    }
    *pms = ms;
    return APR_SUCCESS;
}
static apr_status_t mc_falhou(apr_memcache_t *mc, apr_memcache_server_t *ms, rede13_conn *k, apr_status_t st) {
    rede13_descarta(MC_CACHE(ms), k);
    if (mc) apr_memcache_disable_server(mc, ms);
    return st;
}
static apr_status_t mc_guarda(apr_memcache_t *mc, const char *cmd, const char *key, const char *d, apr_size_t n,
                              apr_uint32_t timeout, apr_uint16_t flags) {
    apr_memcache_server_t *ms;
    rede13_conn *k;
    apr_status_t st = mc_conexao(mc, key, &ms, &k);
    if (st != APR_SUCCESS) return st;
    char *cab = apr_psprintf(k->p, "%s %s %u %u %" APR_SIZE_T_FMT "\r\n", cmd, key, (unsigned)flags, (unsigned)timeout, n);
    st = rede13_envia(k, cab, strlen(cab));
    if (st == APR_SUCCESS) st = rede13_envia(k, d, n);
    if (st == APR_SUCCESS) st = rede13_envia(k, "\r\n", 2);
    if (st == APR_SUCCESS) st = rede13_linha(k, NULL);
    if (st != APR_SUCCESS) return mc_falhou(mc, ms, k, st);
    if (!strcmp(k->linha, "STORED")) st = APR_SUCCESS;
    else if (!strcmp(k->linha, "NOT_STORED")) st = APR_EEXIST;
    else st = APR_EGENERAL;
    rede13_devolve(MC_CACHE(ms), k);
    return st;
}
apr_status_t apr_memcache_set(apr_memcache_t *mc, const char *key, char *baton, const apr_size_t data_size, apr_uint32_t timeout, apr_uint16_t flags) {
    return mc_guarda(mc, "set", key, baton, data_size, timeout, flags);
}
apr_status_t apr_memcache_add(apr_memcache_t *mc, const char *key, char *baton, const apr_size_t data_size, apr_uint32_t timeout, apr_uint16_t flags) {
    return mc_guarda(mc, "add", key, baton, data_size, timeout, flags);
}
apr_status_t apr_memcache_replace(apr_memcache_t *mc, const char *key, char *baton, const apr_size_t data_size, apr_uint32_t timeout, apr_uint16_t flags) {
    return mc_guarda(mc, "replace", key, baton, data_size, timeout, flags);
}
/* "VALUE chave flags tamanho": devolve 0 e preenche, ou -1 se a linha não é desse formato */
static int mc_valor(const char *l, char *chave, apr_size_t cchave, unsigned long *flags, apr_size_t *n) {
    if (!rede13_comeca(l, "VALUE ")) return -1;
    const char *s = l + 6, *e = strchr(s, ' ');
    if (!e || (apr_size_t)(e - s) >= cchave) return -1;
    memcpy(chave, s, (apr_size_t)(e - s));
    chave[e - s] = 0;
    char *f;
    *flags = strtoul(e + 1, &f, 10);
    if (*f != ' ') return -1;
    *n = (apr_size_t)strtoul(f + 1, &f, 10);
    return 0;
}
apr_status_t apr_memcache_getp(apr_memcache_t *mc, apr_pool_t *p, const char *key, char **baton, apr_size_t *len, apr_uint16_t *flags) {
    apr_memcache_server_t *ms;
    rede13_conn *k;
    apr_status_t st = mc_conexao(mc, key, &ms, &k);
    if (st != APR_SUCCESS) return st;
    char *cmd = apr_pstrcat(k->p, "get ", key, "\r\n", NULL);
    st = rede13_envia(k, cmd, strlen(cmd));
    if (st == APR_SUCCESS) st = rede13_linha(k, NULL);
    if (st != APR_SUCCESS) return mc_falhou(mc, ms, k, st);
    char chave[256];
    unsigned long fl;
    apr_size_t n;
    if (mc_valor(k->linha, chave, sizeof chave, &fl, &n) == 0) {
        char *d = apr_palloc(p, n + 1);
        st = rede13_bytes(k, d, n);
        if (st == APR_SUCCESS) st = rede13_linha(k, NULL);       /* o CRLF depois dos dados */
        if (st == APR_SUCCESS) st = rede13_linha(k, NULL);       /* END */
        if (st != APR_SUCCESS) return mc_falhou(mc, ms, k, st);
        d[n] = 0;
        *baton = d;
        if (len) *len = n;
        if (flags) *flags = (apr_uint16_t)fl;
        st = strcmp(k->linha, "END") ? APR_EGENERAL : APR_SUCCESS;
    } else if (!strcmp(k->linha, "END")) {
        st = APR_NOTFOUND;
    } else {
        st = APR_EGENERAL;
    }
    rede13_devolve(MC_CACHE(ms), k);
    return st;
}
apr_status_t apr_memcache_delete(apr_memcache_t *mc, const char *key, apr_uint32_t timeout) {
    apr_memcache_server_t *ms;
    rede13_conn *k;
    apr_status_t st = mc_conexao(mc, key, &ms, &k);
    if (st != APR_SUCCESS) return st;
    char *cmd = apr_psprintf(k->p, "delete %s %u\r\n", key, (unsigned)timeout);
    st = rede13_envia(k, cmd, strlen(cmd));
    if (st == APR_SUCCESS) st = rede13_linha(k, NULL);
    if (st != APR_SUCCESS) return mc_falhou(mc, ms, k, st);
    if (!strcmp(k->linha, "DELETED")) st = APR_SUCCESS;
    else if (!strcmp(k->linha, "NOT_FOUND")) st = APR_NOTFOUND;
    else st = APR_EGENERAL;
    rede13_devolve(MC_CACHE(ms), k);
    return st;
}
static apr_status_t mc_conta(apr_memcache_t *mc, const char *cmd, const char *key, apr_int32_t n, apr_uint32_t *nv) {
    apr_memcache_server_t *ms;
    rede13_conn *k;
    apr_status_t st = mc_conexao(mc, key, &ms, &k);
    if (st != APR_SUCCESS) return st;
    char *c = apr_psprintf(k->p, "%s %s %d\r\n", cmd, key, (int)n);
    st = rede13_envia(k, c, strlen(c));
    if (st == APR_SUCCESS) st = rede13_linha(k, NULL);
    if (st != APR_SUCCESS) return mc_falhou(mc, ms, k, st);
    if (rede13_comeca(k->linha, "ERROR")) st = APR_EGENERAL;
    else if (rede13_comeca(k->linha, "NOT_FOUND")) st = APR_NOTFOUND;
    else {
        if (nv) *nv = (apr_uint32_t)atoi(k->linha);
        st = APR_SUCCESS;
    }
    rede13_devolve(MC_CACHE(ms), k);
    return st;
}
apr_status_t apr_memcache_incr(apr_memcache_t *mc, const char *key, apr_int32_t n, apr_uint32_t *nv) { return mc_conta(mc, "incr", key, n, nv); }
apr_status_t apr_memcache_decr(apr_memcache_t *mc, const char *key, apr_int32_t n, apr_uint32_t *new_value) { return mc_conta(mc, "decr", key, n, new_value); }
apr_status_t apr_memcache_version(apr_memcache_server_t *ms, apr_pool_t *p, char **baton) {
    rede13_conn *k;
    apr_status_t st = rede13_pega(MC_CACHE(ms), &k);
    if (st != APR_SUCCESS) return st;
    st = rede13_envia(k, "version\r\n", 9);
    if (st == APR_SUCCESS) st = rede13_linha(k, NULL);
    if (st != APR_SUCCESS) return mc_falhou(NULL, ms, k, st);
    if (rede13_comeca(k->linha, "VERSION ")) {
        /* o apr_memcache tira só o LF: a versão volta com o CR do fim */
        *baton = apr_pstrcat(p, k->linha + 8, "\r", NULL);
        st = APR_SUCCESS;
    } else {
        st = APR_EGENERAL;
    }
    rede13_devolve(MC_CACHE(ms), k);
    return st;
}
/* "seg.useg" ou "seg:useg" do rusage */
static apr_time_t mc_tempo(const char *v) {
    char *f;
    long s = strtol(v, &f, 10);
    long us = (*f == '.' || *f == ':') ? strtol(f + 1, NULL, 10) : 0;
    if (*f != '.' && *f != ':') return 0;
    return apr_time_make(s, us);
}
apr_status_t apr_memcache_stats(apr_memcache_server_t *ms, apr_pool_t *p, apr_memcache_stats_t **stats) {
    rede13_conn *k;
    apr_status_t st = rede13_pega(MC_CACHE(ms), &k);
    if (st != APR_SUCCESS) return st;
    st = rede13_envia(k, "stats\r\n", 7);
    if (st != APR_SUCCESS) return mc_falhou(NULL, ms, k, st);
    apr_memcache_stats_t *e = apr_pcalloc(p, sizeof *e);
    for (;;) {
        st = rede13_linha(k, NULL);
        if (st != APR_SUCCESS) return mc_falhou(NULL, ms, k, st);
        const char *l = k->linha;
        if (!strcmp(l, "END")) break;
        if (!rede13_comeca(l, "STAT ")) {
            rede13_devolve(MC_CACHE(ms), k);
            return APR_EGENERAL;
        }
        const char *nm = l + 5, *v = strchr(nm, ' ');
        if (!v) continue;
        apr_size_t ln = (apr_size_t)(v - nm);
        v++;
#define MC_E(nome) (ln == sizeof(nome) - 1 && !memcmp(nm, nome, ln))
        apr_uint32_t u32 = (apr_uint32_t)strtoul(v, NULL, 10);
        apr_uint64_t u64 = (apr_uint64_t)strtoull(v, NULL, 10);
        if (MC_E("version")) e->version = apr_pstrdup(p, v);
        else if (MC_E("pid")) e->pid = u32;
        else if (MC_E("uptime")) e->uptime = u32;
        else if (MC_E("time")) e->time = apr_time_from_sec(u32);
        else if (MC_E("pointer_size")) e->pointer_size = u32;
        else if (MC_E("rusage_user")) e->rusage_user = mc_tempo(v);
        else if (MC_E("rusage_system")) e->rusage_system = mc_tempo(v);
        else if (MC_E("curr_items")) e->curr_items = u32;
        else if (MC_E("total_items")) e->total_items = u32;
        else if (MC_E("bytes")) e->bytes = u64;
        else if (MC_E("curr_connections")) e->curr_connections = u32;
        else if (MC_E("total_connections")) e->total_connections = u32;
        else if (MC_E("connection_structures")) e->connection_structures = u32;
        else if (MC_E("cmd_get")) e->cmd_get = u32;
        else if (MC_E("cmd_set")) e->cmd_set = u32;
        else if (MC_E("get_hits")) e->get_hits = u32;
        else if (MC_E("get_misses")) e->get_misses = u32;
        else if (MC_E("evictions")) e->evictions = u64;
        else if (MC_E("bytes_read")) e->bytes_read = u64;
        else if (MC_E("bytes_written")) e->bytes_written = u64;
        else if (MC_E("limit_maxbytes")) e->limit_maxbytes = u32;
        else if (MC_E("threads")) e->threads = u32;
#undef MC_E
    }
    rede13_devolve(MC_CACHE(ms), k);
    *stats = e;
    return APR_SUCCESS;
}
void apr_memcache_add_multget_key(apr_pool_t *data_pool, const char *key, apr_hash_t **values) {
    if (!*values) *values = apr_hash_make(data_pool);
    apr_memcache_value_t *v = apr_pcalloc(data_pool, sizeof *v);
    v->status = APR_NOTFOUND;
    v->key = apr_pstrdup(data_pool, key);
    apr_hash_set(*values, v->key, strlen(v->key), v);
}
/* um "get k1 k2 ..." por servidor; as chaves que não voltam ficam com APR_NOTFOUND */
apr_status_t apr_memcache_multgetp(apr_memcache_t *mc, apr_pool_t *temp_pool, apr_pool_t *data_pool, apr_hash_t *values) {
    int ns = mc->ntotal;
    if (!ns || !values) return APR_SUCCESS;
    char **cmds = apr_pcalloc(temp_pool, (apr_size_t)ns * sizeof *cmds);
    for (apr_hash_index_t *hi = apr_hash_first(temp_pool, values); hi; hi = apr_hash_next(hi)) {
        void *val;
        apr_hash_this(hi, NULL, NULL, &val);
        apr_memcache_value_t *v = val;
        apr_memcache_server_t *ms = apr_memcache_find_server_hash(mc, apr_memcache_hash(mc, v->key, strlen(v->key)));
        if (!ms) {
            v->status = APR_NOTFOUND;
            continue;
        }
        int i = 0;
        while (i < ns && mc->live_servers[i] != ms) i++;
        if (i == ns) continue;
        cmds[i] = apr_pstrcat(temp_pool, cmds[i] ? cmds[i] : "get", " ", v->key, NULL);
    }
    for (int i = 0; i < ns; i++) {
        if (!cmds[i]) continue;
        apr_memcache_server_t *ms = mc->live_servers[i];
        rede13_conn *k;
        apr_status_t st = rede13_pega(MC_CACHE(ms), &k);
        if (st == APR_SUCCESS) {
            char *c = apr_pstrcat(temp_pool, cmds[i], "\r\n", NULL);
            st = rede13_envia(k, c, strlen(c));
            while (st == APR_SUCCESS) {
                st = rede13_linha(k, NULL);
                if (st != APR_SUCCESS || !strcmp(k->linha, "END")) break;
                char chave[256];
                unsigned long fl;
                apr_size_t n;
                if (mc_valor(k->linha, chave, sizeof chave, &fl, &n) < 0) { st = APR_EGENERAL; break; }
                apr_memcache_value_t *v = apr_hash_get(values, chave, strlen(chave));
                char *d = apr_palloc(data_pool, n + 1);
                st = rede13_bytes(k, d, n);
                if (st == APR_SUCCESS) st = rede13_linha(k, NULL);
                if (st != APR_SUCCESS) break;
                d[n] = 0;
                if (v) {
                    v->status = APR_SUCCESS;
                    v->data = d;
                    v->len = n;
                    v->flags = (apr_uint16_t)fl;
                }
            }
            if (st == APR_SUCCESS) rede13_devolve(MC_CACHE(ms), k);
            else rede13_descarta(MC_CACHE(ms), k);
        }
        if (st != APR_SUCCESS) {
            apr_memcache_disable_server(mc, ms);
            /* as chaves desse servidor ficam com o erro da conexão */
            for (apr_hash_index_t *hi = apr_hash_first(temp_pool, values); hi; hi = apr_hash_next(hi)) {
                void *val;
                apr_hash_this(hi, NULL, NULL, &val);
                apr_memcache_value_t *v = val;
                if (v->status == APR_NOTFOUND && apr_memcache_find_server_hash_default(NULL, mc, apr_memcache_hash(mc, v->key, strlen(v->key))) != ms)
                    continue;
                if (v->status == APR_NOTFOUND) v->status = st;
            }
        }
    }
    return APR_SUCCESS;
}

/* ================================================================ redis: servidores */
#define RC_CACHE(rs) ((rede13_cache *)(void *)(rs)->conns)

apr_uint32_t apr_redis_hash_crc32(void *baton, const char *data, const apr_size_t data_len) {
    (void)baton;
    return rede13_crc32(data, data_len);
}
apr_uint32_t apr_redis_hash_default(void *baton, const char *data, const apr_size_t data_len) {
    return (apr_redis_hash_crc32(baton, data, data_len) >> 16) & 0x7fff;
}
apr_uint32_t apr_redis_hash(apr_redis_t *rc, const char *data, const apr_size_t data_len) {
    if (rc->hash_func) return rc->hash_func(rc->hash_baton, data, data_len);
    return apr_redis_hash_default(NULL, data, data_len);
}
apr_status_t apr_redis_enable_server(apr_redis_t *rc, apr_redis_server_t *rs) {
    (void)rc;
    rs->status = APR_RC_SERVER_LIVE;
    return APR_SUCCESS;
}
apr_status_t apr_redis_disable_server(apr_redis_t *rc, apr_redis_server_t *rs) {
    (void)rc;
    rs->btime = apr_time_now();
    rs->status = APR_RC_SERVER_DEAD;
    return APR_SUCCESS;
}
apr_redis_server_t *apr_redis_find_server_hash_default(void *baton, apr_redis_t *rc, const apr_uint32_t hash) {
    (void)baton;
    apr_redis_server_t *rs = NULL;
    apr_uint32_t h = hash ? hash : 1, i = 0;
    apr_time_t agora = 0;
    if (!rc->ntotal) return NULL;
    do {
        rs = rc->live_servers[h % rc->ntotal];
        if (rs->status == APR_RC_SERVER_LIVE) break;
        if (!agora) agora = apr_time_now();
        apr_thread_mutex_lock(rs->lock);
        if (agora - rs->btime > apr_time_from_sec(5)) {
            rs->btime = agora;
            if (apr_redis_ping(rs) == APR_SUCCESS) {
                rs->status = APR_RC_SERVER_LIVE;
                apr_thread_mutex_unlock(rs->lock);
                break;
            }
        }
        apr_thread_mutex_unlock(rs->lock);
        h++;
        i++;
    } while (i < rc->ntotal);
    if (i == rc->ntotal) rs = NULL;
    return rs;
}
apr_redis_server_t *apr_redis_find_server_hash(apr_redis_t *rc, const apr_uint32_t hash) {
    if (rc->server_func) return rc->server_func(rc->server_baton, rc, hash);
    return apr_redis_find_server_hash_default(NULL, rc, hash);
}
apr_redis_server_t *apr_redis_find_server(apr_redis_t *rc, const char *host, apr_port_t port) {
    for (int i = 0; i < rc->ntotal; i++)
        if (!strcmp(rc->live_servers[i]->host, host) && rc->live_servers[i]->port == port) return rc->live_servers[i];
    return NULL;
}
apr_status_t apr_redis_add_server(apr_redis_t *rc, apr_redis_server_t *rs) {
    if (rc->ntotal >= rc->nalloc) return APR_ENOMEM;
    rc->live_servers[rc->ntotal++] = rs;
    rs->status = APR_RC_SERVER_LIVE;
    return APR_SUCCESS;
}
apr_status_t apr_redis_server_create(apr_pool_t *p, const char *host, apr_port_t port, apr_uint32_t min, apr_uint32_t smax,
                                     apr_uint32_t max, apr_uint32_t ttl, apr_uint32_t rwto, apr_redis_server_t **ns) {
    (void)min; (void)smax; (void)ttl;
    apr_pool_t *np;
    apr_status_t st = apr_pool_create_ex(&np, p, NULL, NULL);
    if (st != APR_SUCCESS) return st;
    apr_redis_server_t *s = apr_pcalloc(np, sizeof *s);
    s->p = np;
    s->host = apr_pstrdup(np, host);
    s->port = port;
    s->status = APR_RC_SERVER_LIVE;
    s->rwto = rwto;
    st = apr_thread_mutex_create(&s->lock, APR_THREAD_MUTEX_DEFAULT, np);
    if (st != APR_SUCCESS) return st;
    rede13_cache *c;
    st = rede13_cache_cria(&c, np, s->host, port, max, (apr_interval_time_t)rwto * APR_USEC_PER_SEC);
    if (st != APR_SUCCESS) return st;
    s->conns = (apr_reslist_t *)(void *)c;
    *ns = s;
    return APR_SUCCESS;
}
apr_status_t apr_redis_create(apr_pool_t *p, apr_uint16_t max_servers, apr_uint32_t flags, apr_redis_t **rc) {
    apr_redis_t *r = apr_pcalloc(p, sizeof *r);
    r->p = p;
    r->flags = flags;
    r->nalloc = max_servers;
    r->live_servers = apr_pcalloc(p, (apr_size_t)max_servers * sizeof *r->live_servers);
    *rc = r;
    return APR_SUCCESS;
}

/* ================================================================ redis: RESP */
/* manda um comando como array de bulk strings */
static apr_status_t rc_comando(rede13_conn *k, int n, const char *const *arg, const apr_size_t *tam) {
    char *c = apr_psprintf(k->p, "*%d\r\n", n);
    apr_status_t st = rede13_envia(k, c, strlen(c));
    for (int i = 0; i < n && st == APR_SUCCESS; i++) {
        apr_size_t t = tam ? tam[i] : strlen(arg[i]);
        c = apr_psprintf(k->p, "$%" APR_SIZE_T_FMT "\r\n", t);
        st = rede13_envia(k, c, strlen(c));
        if (st == APR_SUCCESS) st = rede13_envia(k, arg[i], t);
        if (st == APR_SUCCESS) st = rede13_envia(k, "\r\n", 2);
    }
    return st;
}
/* lê uma resposta: tipo em *tipo ('+', '-', ':', '$'); para '$' os dados vão para *dados no pool p (NULL se $-1) */
static apr_status_t rc_resposta(rede13_conn *k, apr_pool_t *p, char *tipo, char **dados, apr_size_t *n) {
    apr_status_t st = rede13_linha(k, NULL);
    if (st != APR_SUCCESS) return st;
    *tipo = k->linha[0];
    if (*tipo == '$') {
        long t = strtol(k->linha + 1, NULL, 10);
        if (t < 0) {
            *dados = NULL;
            if (n) *n = 0;
            return APR_SUCCESS;
        }
        char *d = apr_palloc(p, (apr_size_t)t + 1);
        st = rede13_bytes(k, d, (apr_size_t)t);
        if (st == APR_SUCCESS) st = rede13_bytes(k, NULL, 2);
        if (st != APR_SUCCESS) return st;
        d[t] = 0;
        *dados = d;
        if (n) *n = (apr_size_t)t;
    } else if (*tipo != '+' && *tipo != '-' && *tipo != ':') {
        return APR_EGENERAL;
    }
    return APR_SUCCESS;
}
static apr_status_t rc_conexao(apr_redis_t *rc, const char *key, apr_redis_server_t **prs, rede13_conn **pk) {
    apr_redis_server_t *rs = apr_redis_find_server_hash(rc, apr_redis_hash(rc, key, strlen(key)));
    if (!rs) return APR_NOTFOUND;
    apr_status_t st = rede13_pega(RC_CACHE(rs), pk);
    if (st != APR_SUCCESS) {
        apr_redis_disable_server(rc, rs);
        return st;
    }
    *prs = rs;
    return APR_SUCCESS;
}
static apr_status_t rc_falhou(apr_redis_t *rc, apr_redis_server_t *rs, rede13_conn *k, apr_status_t st) {
    rede13_descarta(RC_CACHE(rs), k);
    if (rc) apr_redis_disable_server(rc, rs);
    return st;
}
static apr_status_t rc_guarda(apr_redis_t *rc, int n, const char *const *arg, const apr_size_t *tam) {
    apr_redis_server_t *rs;
    rede13_conn *k;
    apr_status_t st = rc_conexao(rc, arg[1], &rs, &k);
    if (st != APR_SUCCESS) return st;
    char t, *d;
    st = rc_comando(k, n, arg, tam);
    if (st == APR_SUCCESS) st = rc_resposta(k, k->p, &t, &d, NULL);
    if (st != APR_SUCCESS) return rc_falhou(rc, rs, k, st);
    if (t == '+' && !strcmp(k->linha, "+OK")) st = APR_SUCCESS;
    else if (t == '$' && !d) st = APR_EEXIST;
    else st = APR_EGENERAL;
    rede13_devolve(RC_CACHE(rs), k);
    return st;
}
apr_status_t apr_redis_set(apr_redis_t *rc, const char *key, char *baton, const apr_size_t data_size, apr_uint16_t flags) {
    (void)flags;           /* o redis não guarda flags */
    const char *arg[3] = {"SET", key, baton};
    apr_size_t tam[3] = {3, strlen(key), data_size};
    return rc_guarda(rc, 3, arg, tam);
}
apr_status_t apr_redis_setex(apr_redis_t *rc, const char *key, char *baton, const apr_size_t data_size, apr_uint32_t timeout, apr_uint16_t flags) {
    (void)flags;
    char seg[16];
    apr_snprintf(seg, sizeof seg, "%u", (unsigned)timeout);
    const char *arg[4] = {"SETEX", key, seg, baton};
    apr_size_t tam[4] = {5, strlen(key), strlen(seg), data_size};
    return rc_guarda(rc, 4, arg, tam);
}
apr_status_t apr_redis_getp(apr_redis_t *rc, apr_pool_t *p, const char *key, char **baton, apr_size_t *len, apr_uint16_t *flags) {
    apr_redis_server_t *rs;
    rede13_conn *k;
    apr_status_t st = rc_conexao(rc, key, &rs, &k);
    if (st != APR_SUCCESS) return st;
    const char *arg[2] = {"GET", key};
    char t, *d = NULL;
    apr_size_t n = 0;
    st = rc_comando(k, 2, arg, NULL);
    if (st == APR_SUCCESS) st = rc_resposta(k, p, &t, &d, &n);
    if (st != APR_SUCCESS) return rc_falhou(rc, rs, k, st);
    if (t == '$' && d) {
        *baton = d;
        if (len) *len = n;
        if (flags) *flags = 0;
        st = APR_SUCCESS;
    } else if (t == '$') {
        st = APR_NOTFOUND;
    } else {
        st = APR_EGENERAL;
    }
    rede13_devolve(RC_CACHE(rs), k);
    return st;
}
apr_status_t apr_redis_delete(apr_redis_t *rc, const char *key, apr_uint32_t timeout) {
    (void)timeout;         /* o DEL do redis não tem prazo */
    apr_redis_server_t *rs;
    rede13_conn *k;
    apr_status_t st = rc_conexao(rc, key, &rs, &k);
    if (st != APR_SUCCESS) return st;
    const char *arg[2] = {"DEL", key};
    char t, *d;
    st = rc_comando(k, 2, arg, NULL);
    if (st == APR_SUCCESS) st = rc_resposta(k, k->p, &t, &d, NULL);
    if (st != APR_SUCCESS) return rc_falhou(rc, rs, k, st);
    if (t == ':' && !strcmp(k->linha, ":1")) st = APR_SUCCESS;
    else if (t == ':' && !strcmp(k->linha, ":0")) st = APR_NOTFOUND;
    else st = APR_EGENERAL;
    rede13_devolve(RC_CACHE(rs), k);
    return st;
}
static apr_status_t rc_conta(apr_redis_t *rc, const char *cmd, const char *key, apr_int32_t inc, apr_uint32_t *nv) {
    apr_redis_server_t *rs;
    rede13_conn *k;
    apr_status_t st = rc_conexao(rc, key, &rs, &k);
    if (st != APR_SUCCESS) return st;
    char num[16];
    apr_snprintf(num, sizeof num, "%d", (int)inc);
    const char *arg[3] = {cmd, key, num};
    char t, *d;
    st = rc_comando(k, cmd[4] == 'B' ? 3 : 2, arg, NULL);
    if (st == APR_SUCCESS) st = rc_resposta(k, k->p, &t, &d, NULL);
    if (st != APR_SUCCESS) return rc_falhou(rc, rs, k, st);
    if (t == ':') {
        if (nv) *nv = (apr_uint32_t)strtol(k->linha + 1, NULL, 10);
        st = APR_SUCCESS;
    } else {
        st = APR_EGENERAL;
    }
    rede13_devolve(RC_CACHE(rs), k);
    return st;
}
/* com passo 1 vai INCR/DECR, senão INCRBY/DECRBY, como o apr_redis */
apr_status_t apr_redis_incr(apr_redis_t *rc, const char *key, apr_int32_t inc, apr_uint32_t *new_value) {
    return rc_conta(rc, inc == 1 ? "INCR" : "INCRBY", key, inc, new_value);
}
apr_status_t apr_redis_decr(apr_redis_t *rc, const char *key, apr_int32_t inc, apr_uint32_t *new_value) {
    return rc_conta(rc, inc == 1 ? "DECR" : "DECRBY", key, inc, new_value);
}
apr_status_t apr_redis_ping(apr_redis_server_t *rs) {
    rede13_conn *k;
    apr_status_t st = rede13_pega(RC_CACHE(rs), &k);
    if (st != APR_SUCCESS) return st;
    const char *arg[1] = {"PING"};
    char t, *d;
    st = rc_comando(k, 1, arg, NULL);
    if (st == APR_SUCCESS) st = rc_resposta(k, k->p, &t, &d, NULL);
    if (st != APR_SUCCESS) return rc_falhou(NULL, rs, k, st);
    st = (t == '+' && !strcmp(k->linha, "+PONG")) ? APR_SUCCESS : APR_EGENERAL;
    rede13_devolve(RC_CACHE(rs), k);
    return st;
}
apr_status_t apr_redis_info(apr_redis_server_t *rs, apr_pool_t *p, char **baton) {
    rede13_conn *k;
    apr_status_t st = rede13_pega(RC_CACHE(rs), &k);
    if (st != APR_SUCCESS) return st;
    const char *arg[1] = {"INFO"};
    char t, *d = NULL;
    st = rc_comando(k, 1, arg, NULL);
    if (st == APR_SUCCESS) st = rc_resposta(k, p, &t, &d, NULL);
    if (st != APR_SUCCESS) return rc_falhou(NULL, rs, k, st);
    if (t == '$' && d) {
        *baton = d;
        st = APR_SUCCESS;
    } else {
        st = APR_EGENERAL;
    }
    rede13_devolve(RC_CACHE(rs), k);
    return st;
}
/* valor de "campo:valor" no texto do INFO, ou NULL */
static const char *rc_campo(const char *info, const char *campo, apr_size_t *n) {
    apr_size_t lc = strlen(campo);
    for (const char *l = info; l && *l;) {
        if (!strncmp(l, campo, lc) && l[lc] == ':') {
            const char *v = l + lc + 1, *f = v;
            while (*f && *f != '\r' && *f != '\n') f++;
            *n = (apr_size_t)(f - v);
            return v;
        }
        l = strchr(l, '\n');
        if (l) l++;
    }
    return NULL;
}
static void rc_guarda_versao(apr_redis_server_t *rs, const char *info) {
    apr_size_t n;
    const char *v = rc_campo(info, "redis_version", &n);
    if (!v) return;
    apr_thread_mutex_lock(rs->lock);
    if (!rs->version.number) {
        rs->version.number = apr_pstrmemdup(rs->p, v, n);
        char *f;
        rs->version.major = (int)strtol(rs->version.number, &f, 10);
        rs->version.minor = *f == '.' ? (int)strtol(f + 1, &f, 10) : 0;
        rs->version.patch = *f == '.' ? (int)strtol(f + 1, &f, 10) : 0;
    }
    apr_thread_mutex_unlock(rs->lock);
}
apr_status_t apr_redis_version(apr_redis_server_t *rs, apr_pool_t *p, char **baton) {
    if (!rs->version.number) {
        char *info;
        apr_status_t st = apr_redis_info(rs, p, &info);
        if (st != APR_SUCCESS) return st;
        rc_guarda_versao(rs, info);
        if (!rs->version.number) return APR_EGENERAL;
    }
    *baton = apr_pstrdup(p, rs->version.number);
    return APR_SUCCESS;
}
apr_status_t apr_redis_stats(apr_redis_server_t *rs, apr_pool_t *p, apr_redis_stats_t **stats) {
    char *info;
    apr_status_t st = apr_redis_info(rs, p, &info);
    if (st != APR_SUCCESS) return st;
    rc_guarda_versao(rs, info);
    apr_redis_stats_t *e = apr_pcalloc(p, sizeof *e);
    apr_size_t n;
    const char *v;
#define RC_U32(campo) if ((v = rc_campo(info, #campo, &n))) e->campo = (apr_uint32_t)strtoul(v, NULL, 10)
#define RC_U64(campo) if ((v = rc_campo(info, #campo, &n))) e->campo = (apr_uint64_t)strtoull(v, NULL, 10)
    RC_U32(process_id);
    RC_U32(uptime_in_seconds);
    RC_U32(arch_bits);
    RC_U32(connected_clients);
    RC_U32(blocked_clients);
    RC_U64(maxmemory);
    RC_U64(used_memory);
    RC_U64(total_system_memory);
    RC_U64(total_connections_received);
    RC_U64(total_commands_processed);
    RC_U64(rejected_connections);
    RC_U64(total_net_input_bytes);
    RC_U64(total_net_output_bytes);
    RC_U64(keyspace_hits);
    RC_U64(keyspace_misses);
    RC_U32(connected_slaves);
    RC_U32(used_cpu_sys);
    RC_U32(used_cpu_user);
    RC_U32(cluster_enabled);
#undef RC_U32
#undef RC_U64
    e->role = APR_RS_SERVER_UNKNOWN;
    if ((v = rc_campo(info, "role", &n))) {
        if (n == 6 && !memcmp(v, "master", 6)) e->role = APR_RS_SERVER_MASTER;
        else if (n == 5 && !memcmp(v, "slave", 5)) e->role = APR_RS_SERVER_SLAVE;
    }
    e->major = (apr_uint32_t)rs->version.major;
    e->minor = (apr_uint32_t)rs->version.minor;
    e->patch = (apr_uint32_t)rs->version.patch;
    *stats = e;
    return APR_SUCCESS;
}
/* sem pipeline: um GET por chave, como o apr_redis */
apr_status_t apr_redis_multgetp(apr_redis_t *rc, apr_pool_t *temp_pool, apr_pool_t *data_pool, apr_hash_t *values) {
    if (!values) return APR_SUCCESS;
    for (apr_hash_index_t *hi = apr_hash_first(temp_pool, values); hi; hi = apr_hash_next(hi)) {
        void *val;
        apr_hash_this(hi, NULL, NULL, &val);
        apr_memcache_value_t *v = val;   /* o apr_redis usa a mesma estrutura de valor do memcache */
        v->status = apr_redis_getp(rc, data_pool, v->key, &v->data, &v->len, &v->flags);
    }
    return APR_SUCCESS;
}
