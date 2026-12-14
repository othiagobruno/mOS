/*
 * mOS libSystem — libnetsnmpagent.25: as tabelas do agente (agent/table*.h do Net-SNMP 5.6 do macOS):
 * o handler de tabela (coluna e índices), tabela esparsa, table_data, table_dataset (com as linhas
 * "table" e "add_row" da configuração), tdata, table_iterator, table_container e table_array.
 * Escrito a partir das assinaturas do SDK.
 *
 * Os handlers que acham a linha (table_data, tdata, iterator, container, array) entregam aos handlers de
 * baixo um GET já apontado para a linha achada, também no GETNEXT. Quem anda de coluna em coluna é o
 * handler de tabela.
 */
#include "netsnmp_onda13.h"

/* ------------------------------------------------------------------ table.h */
void netsnmp_table_helper_add_indexes(netsnmp_table_registration_info *tinfo, ...)
{
    va_list ap;
    int type;
    if (!tinfo) return;
    va_start(ap, tinfo);
    while ((type = va_arg(ap, int)) != 0) {
        snmp_varlist_add_variable(&tinfo->indexes, NULL, 0, (u_char)type, NULL, 0);
        tinfo->number_indexes++;
    }
    va_end(ap);
}

void netsnmp_table_registration_info_free(netsnmp_table_registration_info *tri)
{
    netsnmp_column_info *c, *n;
    if (!tri) return;
    snmp_free_varbind(tri->indexes);
    for (c = tri->valid_columns; c; c = n) {
        n = c->next;
        if (!c->isRange) free(c->details.list);
        free(c);
    }
    free(tri);
}

unsigned int netsnmp_closest_column(unsigned int current, netsnmp_column_info *valid_columns)
{
    unsigned int best = 0;
    int i;
    for (; valid_columns; valid_columns = valid_columns->next) {
        if (valid_columns->isRange) {
            unsigned int lo = valid_columns->details.range[0], hi = valid_columns->details.range[1];
            if (current <= hi) {
                unsigned int c = current < lo ? lo : current;
                if (!best || c < best) best = c;
            }
        } else {
            for (i = 0; i < valid_columns->list_count; i++) {
                unsigned int c = valid_columns->details.list[i];
                if (c >= current && (!best || c < best)) best = c;
            }
        }
    }
    return best;
}

static int ns_col_valid(netsnmp_table_registration_info *t, unsigned int col)
{
    if (col < t->min_column || col > t->max_column) return 0;
    if (!t->valid_columns) return 1;
    return netsnmp_closest_column(col, t->valid_columns) == col;
}

/* a primeira coluna válida a partir de col (0 se não houver) */
static unsigned int ns_col_from(netsnmp_table_registration_info *t, unsigned int col)
{
    if (col < t->min_column) col = t->min_column;
    if (t->valid_columns) col = netsnmp_closest_column(col, t->valid_columns);
    return col && col <= t->max_column ? col : 0;
}

unsigned int netsnmp_table_next_column(netsnmp_table_request_info *table_info)
{
    if (!table_info || !table_info->reg_info) return 0;
    return ns_col_from(table_info->reg_info, table_info->colnum + 1);
}

netsnmp_table_request_info *netsnmp_extract_table_info(netsnmp_request_info *request)
{
    return (netsnmp_table_request_info *)netsnmp_request_get_list_data(request, TABLE_HANDLER_NAME);
}

netsnmp_table_registration_info *netsnmp_find_table_registration_info(netsnmp_handler_registration *reginfo)
{
    return (netsnmp_table_registration_info *)netsnmp_find_handler_data_by_name(reginfo, TABLE_HANDLER_NAME);
}

int netsnmp_update_variable_list_from_index(netsnmp_table_request_info *tri)
{
    if (!tri) return SNMPERR_GENERR;
    return parse_oid_indexes(tri->index_oid, tri->index_oid_len, tri->indexes);
}

int netsnmp_update_indexes_from_variable_list(netsnmp_table_request_info *tri)
{
    if (!tri) return SNMPERR_GENERR;
    return build_oid_noalloc(tri->index_oid, MAX_OID_LEN, &tri->index_oid_len, NULL, 0, tri->indexes);
}

static int ns_entry_prefix(netsnmp_handler_registration *reginfo, unsigned int col, oid *buf, size_t *len)
{
    if (reginfo->rootoid_len + 2 > MAX_OID_LEN) return -1;
    memcpy(buf, reginfo->rootoid, reginfo->rootoid_len * sizeof(oid));
    buf[reginfo->rootoid_len] = 1;
    buf[reginfo->rootoid_len + 1] = col;
    *len = reginfo->rootoid_len + 2;
    return 0;
}

int netsnmp_table_build_oid(netsnmp_handler_registration *reginfo, netsnmp_request_info *reqinfo, netsnmp_table_request_info *table_info)
{
    oid buf[MAX_OID_LEN], name[MAX_OID_LEN];
    size_t pl, nl;
    if (!reginfo || !reqinfo || !table_info || ns_entry_prefix(reginfo, table_info->colnum, buf, &pl)) return SNMPERR_GENERR;
    if (build_oid_noalloc(name, MAX_OID_LEN, &nl, buf, pl, table_info->indexes) != SNMPERR_SUCCESS) return SNMPERR_GENERR;
    snmp_set_var_objid(reqinfo->requestvb, name, nl);
    return SNMPERR_SUCCESS;
}

int netsnmp_table_build_oid_from_index(netsnmp_handler_registration *reginfo, netsnmp_request_info *reqinfo, netsnmp_table_request_info *table_info)
{
    oid name[MAX_OID_LEN];
    size_t pl;
    if (!reginfo || !reqinfo || !table_info || ns_entry_prefix(reginfo, table_info->colnum, name, &pl)) return SNMPERR_GENERR;
    if (pl + table_info->index_oid_len > MAX_OID_LEN) return SNMPERR_GENERR;
    memcpy(name + pl, table_info->index_oid, table_info->index_oid_len * sizeof(oid));
    snmp_set_var_objid(reqinfo->requestvb, name, pl + table_info->index_oid_len);
    return SNMPERR_SUCCESS;
}

int netsnmp_table_build_result(netsnmp_handler_registration *reginfo, netsnmp_request_info *reqinfo, netsnmp_table_request_info *table_info, u_char type,
                               u_char *result, size_t result_len)
{
    if (!reqinfo || !table_info || netsnmp_table_build_oid(reginfo, reqinfo, table_info) != SNMPERR_SUCCESS) return SNMPERR_GENERR;
    snmp_set_var_typed_value(reqinfo->requestvb, type, result, result_len);
    return SNMPERR_SUCCESS;
}

int netsnmp_check_getnext_reply(netsnmp_request_info *request, oid *prefix, size_t prefix_len, netsnmp_variable_list *newvar,
                                netsnmp_variable_list **outvar)
{
    oid name[MAX_OID_LEN];
    size_t nl;
    if (!request || !outvar) return 0;
    if (build_oid_noalloc(name, MAX_OID_LEN, &nl, prefix, prefix_len, newvar) != SNMPERR_SUCCESS) return 0;
    if (snmp_oid_compare(name, nl, request->requestvb->name, request->requestvb->name_length) > 0 &&
        (!*outvar || snmp_oid_compare(name, nl, (*outvar)->name, (*outvar)->name_length) < 0)) {
        if (*outvar) snmp_free_varbind(*outvar);
        *outvar = snmp_clone_varbind(newvar);
        if (*outvar) snmp_set_var_objid(*outvar, name, nl);
        return 1;
    }
    return 0;
}

static void ns_free_tri(void *p)
{
    netsnmp_table_request_info *t = (netsnmp_table_request_info *)p;
    if (!t) return;
    snmp_free_varbind(t->indexes);
    free(t);
}

/* monta o table_request_info de uma requisição já em root.1.col.índice */
static netsnmp_table_request_info *ns_attach_tri(netsnmp_handler_registration *reginfo, netsnmp_table_registration_info *tab,
                                                 netsnmp_request_info *r, unsigned int col, int parse_ok_required)
{
    netsnmp_table_request_info *t;
    netsnmp_variable_list *v = r->requestvb;
    size_t base = reginfo->rootoid_len + 2;
    netsnmp_request_remove_list_data(r, TABLE_HANDLER_NAME);
    t = (netsnmp_table_request_info *)calloc(1, sizeof(*t));
    if (!t) return NULL;
    t->colnum = col;
    t->reg_info = tab;
    t->number_indexes = tab->number_indexes;
    t->indexes = snmp_clone_varbind(tab->indexes);
    if (v->name_length > base) {
        t->index_oid_len = v->name_length - base;
        if (t->index_oid_len > MAX_OID_LEN) t->index_oid_len = MAX_OID_LEN;
        memcpy(t->index_oid, v->name + base, t->index_oid_len * sizeof(oid));
        if (parse_oid_indexes(t->index_oid, t->index_oid_len, t->indexes) != SNMPERR_SUCCESS && parse_ok_required) {
            ns_free_tri(t);
            return NULL;
        }
    } else if (parse_ok_required && tab->number_indexes) {
        ns_free_tri(t);
        return NULL;
    }
    netsnmp_request_add_list_data(r, netsnmp_create_data_list(TABLE_HANDLER_NAME, t, ns_free_tri));
    return t;
}

static int ns_is_empty_answer(netsnmp_variable_list *v)
{
    return v->type == ASN_NULL || v->type == SNMP_NOSUCHOBJECT || v->type == SNMP_NOSUCHINSTANCE || v->type == SNMP_ENDOFMIBVIEW;
}

static int ns_table_getnext_one(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                                netsnmp_request_info *r, netsnmp_table_registration_info *tab)
{
    netsnmp_variable_list *v = r->requestvb;
    size_t rl = reginfo->rootoid_len;
    oid name[MAX_OID_LEN];
    size_t nl;
    unsigned int col;
    int ret = SNMP_ERR_NOERROR, guard;
    int cmp = snmp_oid_compare(v->name, v->name_length, reginfo->rootoid, rl);
    /* acha a coluna e o índice de partida */
    if (cmp < 0 || v->name_length <= rl || snmp_oid_ncompare(v->name, v->name_length, reginfo->rootoid, rl, rl)) {
        col = ns_col_from(tab, tab->min_column);
        nl = 0;
    } else if (v->name[rl] < 1 || v->name_length == rl + 1) {
        col = ns_col_from(tab, tab->min_column);
        nl = 0;
    } else if (v->name[rl] > 1) {
        return SNMP_ERR_NOERROR; /* depois da entrada: nada nesta tabela */
    } else {
        unsigned int want = (unsigned int)v->name[rl + 1];
        col = ns_col_from(tab, want);
        nl = col == want ? v->name_length - rl - 2 : 0;
    }
    if (nl > MAX_OID_LEN - rl - 2) nl = MAX_OID_LEN - rl - 2;
    if (nl) memcpy(name + rl + 2, v->name + rl + 2, nl * sizeof(oid));
    for (guard = 0; col && guard < 100000; guard++) {
        size_t pl;
        netsnmp_table_request_info *t;
        ns_entry_prefix(reginfo, col, name, &pl);
        snmp_set_var_objid(v, name, pl + nl);
        snmp_set_var_typed_value(v, ASN_NULL, NULL, 0);
        t = ns_attach_tri(reginfo, tab, r, col, 0);
        if (!t) return SNMP_ERR_GENERR;
        r->processed = 0;
        ret = netsnmp_call_next_handler_one_request(handler, reginfo, reqinfo, r);
        if (ret != SNMP_ERR_NOERROR || r->status != SNMP_ERR_NOERROR || r->delegated) return ret;
        if (!ns_is_empty_answer(v)) return SNMP_ERR_NOERROR;
        /* sem valor: se o handler avançou de linha, tenta de novo na mesma coluna */
        if (v->name_length > pl && v->name[rl + 1] == col && snmp_oid_compare(v->name + pl, v->name_length - pl, name + pl, nl) > 0) {
            nl = v->name_length - pl;
            if (nl > MAX_OID_LEN - pl) nl = MAX_OID_LEN - pl;
            memcpy(name + pl, v->name + pl, nl * sizeof(oid));
            continue;
        }
        col = ns_col_from(tab, col + 1);
        nl = 0;
    }
    /* acabou a tabela: o agente segue para a próxima subárvore */
    snmp_set_var_typed_value(v, ASN_NULL, NULL, 0);
    return SNMP_ERR_NOERROR;
}

static int ns_table_helper(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                           netsnmp_request_info *requests)
{
    netsnmp_table_registration_info *tab = (netsnmp_table_registration_info *)handler->myvoid;
    netsnmp_request_info *r;
    size_t rl = reginfo->rootoid_len;
    int ret = SNMP_ERR_NOERROR, rr, any = 0;
    if (!tab) return SNMP_ERR_GENERR;
    if (reqinfo->mode == MODE_GET_STASH) return netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
    if (reqinfo->mode == MODE_GETNEXT || reqinfo->mode == MODE_GETBULK) {
        int save = reqinfo->mode;
        reqinfo->mode = MODE_GETNEXT;
        for (r = requests; r; r = r->next) {
            if (r->processed) continue;
            rr = ns_table_getnext_one(handler, reginfo, reqinfo, r, tab);
            if (rr != SNMP_ERR_NOERROR) ret = rr;
        }
        reqinfo->mode = save;
        return ret;
    }
    for (r = requests; r; r = r->next) {
        netsnmp_variable_list *v = r->requestvb;
        unsigned int col;
        if (r->processed) continue;
        if (v->name_length < rl + 3 || snmp_oid_ncompare(v->name, v->name_length, reginfo->rootoid, rl, rl) || v->name[rl] != 1 ||
            !ns_col_valid(tab, (unsigned int)v->name[rl + 1])) {
            if (reqinfo->mode == MODE_GET) netsnmp_set_request_error(reqinfo, r, SNMP_NOSUCHOBJECT);
            else if (MODE_IS_SET(reqinfo->mode) && reqinfo->mode == MODE_SET_RESERVE1) netsnmp_set_request_error(reqinfo, r, SNMP_ERR_NOCREATION);
            continue;
        }
        col = (unsigned int)v->name[rl + 1];
        if (!ns_attach_tri(reginfo, tab, r, col, 1)) {
            if (reqinfo->mode == MODE_GET) netsnmp_set_request_error(reqinfo, r, SNMP_NOSUCHINSTANCE);
            else if (reqinfo->mode == MODE_SET_RESERVE1) netsnmp_set_request_error(reqinfo, r, SNMP_ERR_NOCREATION);
            continue;
        }
        any = 1;
    }
    if (!any && !MODE_IS_SET(reqinfo->mode)) return SNMP_ERR_NOERROR;
    return netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
}

netsnmp_mib_handler *netsnmp_get_table_handler(netsnmp_table_registration_info *tabreq)
{
    netsnmp_mib_handler *h;
    if (!tabreq) {
        snmp_log(LOG_INFO, "netsnmp_get_table_handler(NULL) called\n");
        return NULL;
    }
    h = netsnmp_create_handler(TABLE_HANDLER_NAME, ns_table_helper);
    if (h) h->myvoid = tabreq;
    return h;
}

int netsnmp_register_table(netsnmp_handler_registration *reginfo, netsnmp_table_registration_info *tabreq)
{
    netsnmp_mib_handler *h = netsnmp_get_table_handler(tabreq);
    if (!h || !reginfo) return MIB_REGISTRATION_FAILED;
    netsnmp_inject_handler(reginfo, h);
    return netsnmp_register_handler(reginfo);
}

int netsnmp_unregister_table(netsnmp_handler_registration *reginfo)
{
    netsnmp_table_registration_info *t = netsnmp_find_table_registration_info(reginfo);
    if (t) {
        netsnmp_mib_handler *h = netsnmp_find_handler_by_name(reginfo, TABLE_HANDLER_NAME);
        if (h) h->myvoid = NULL;
        netsnmp_table_registration_info_free(t);
    }
    return netsnmp_unregister_handler(reginfo);
}

/* tabela esparsa: coluna sem valor numa linha vira nova volta a partir do fim da coluna */
static int ns_sparse_helper(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                            netsnmp_request_info *requests)
{
    int ret = netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
    netsnmp_request_info *r;
    if (reqinfo->mode != MODE_GETNEXT) return ret;
    for (r = requests; r; r = r->next) {
        netsnmp_variable_list *v = r->requestvb;
        if (v->type == SNMP_NOSUCHINSTANCE || v->type == SNMP_NOSUCHOBJECT) {
            netsnmp_table_request_info *t = netsnmp_extract_table_info(r);
            oid name[MAX_OID_LEN];
            size_t pl;
            if (t && !ns_entry_prefix(reginfo, t->colnum + 1, name, &pl)) {
                snmp_set_var_objid(v, name, pl);
                snmp_set_var_typed_value(v, ASN_PRIV_RETRY, NULL, 0);
            } else {
                snmp_set_var_typed_value(v, ASN_NULL, NULL, 0);
            }
        }
    }
    return ret;
}

netsnmp_mib_handler *netsnmp_sparse_table_handler_get(void) { return netsnmp_create_handler("sparse_table", ns_sparse_helper); }

int netsnmp_sparse_table_register(netsnmp_handler_registration *reginfo, netsnmp_table_registration_info *tabreq)
{
    if (!reginfo) return MIB_REGISTRATION_FAILED;
    netsnmp_inject_handler(reginfo, netsnmp_sparse_table_handler_get());
    return netsnmp_register_table(reginfo, tabreq);
}

static void ns_free_stash_holder(void *p)
{
    netsnmp_oid_stash_node **h = (netsnmp_oid_stash_node **)p;
    if (!h) return;
    netsnmp_oid_stash_free(h, NULL);
    free(h);
}

netsnmp_oid_stash_node **netsnmp_table_get_or_create_row_stash(netsnmp_agent_request_info *reqinfo, const u_char *storage_name)
{
    netsnmp_oid_stash_node **h;
    if (!reqinfo || !storage_name) return NULL;
    h = (netsnmp_oid_stash_node **)netsnmp_agent_get_list_data(reqinfo, (const char *)storage_name);
    if (h) return h;
    h = (netsnmp_oid_stash_node **)calloc(1, sizeof(*h));
    if (!h) return NULL;
    netsnmp_agent_add_list_data(reqinfo, netsnmp_create_data_list((const char *)storage_name, h, ns_free_stash_holder));
    return h;
}

netsnmp_index *netsnmp_table_index_find_next_row(netsnmp_container *c, netsnmp_table_request_info *tblreq)
{
    netsnmp_index idx;
    if (!c || !c->find_next) return NULL;
    if (!tblreq || !tblreq->index_oid_len) return (netsnmp_index *)c->find_next(c, NULL);
    idx.oids = tblreq->index_oid;
    idx.len = tblreq->index_oid_len;
    return (netsnmp_index *)c->find_next(c, &idx);
}

/* GETNEXT achou a linha idx: a requisição passa a apontar para ela */
static void ns_point_to_row(netsnmp_handler_registration *reginfo, netsnmp_request_info *r, netsnmp_table_request_info *t, const oid *idx,
                            size_t len)
{
    oid name[MAX_OID_LEN];
    size_t pl;
    if (ns_entry_prefix(reginfo, t->colnum, name, &pl)) return;
    if (len > MAX_OID_LEN - pl) len = MAX_OID_LEN - pl;
    memcpy(name + pl, idx, len * sizeof(oid));
    snmp_set_var_objid(r->requestvb, name, pl + len);
    memcpy(t->index_oid, idx, len * sizeof(oid));
    t->index_oid_len = len;
    netsnmp_update_variable_list_from_index(t);
}

/* MODE_GET_STASH: pede cada coluna da linha aos handlers de baixo e guarda o resultado */
static void ns_stash_row(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                         netsnmp_table_registration_info *tab, const oid *idx, size_t idxlen, const char *n1, void *d1, const char *n2, void *d2)
{
    netsnmp_oid_stash_node **root = netsnmp_extract_stash_cache(reqinfo);
    unsigned int col;
    int save = reqinfo->mode;
    if (!root || !tab) return;
    for (col = ns_col_from(tab, tab->min_column); col; col = ns_col_from(tab, col + 1)) {
        netsnmp_request_info fr;
        netsnmp_variable_list vb;
        netsnmp_table_request_info *t;
        oid name[MAX_OID_LEN];
        size_t pl;
        if (ns_entry_prefix(reginfo, col, name, &pl) || pl + idxlen > MAX_OID_LEN) return;
        memcpy(name + pl, idx, idxlen * sizeof(oid));
        memset(&fr, 0, sizeof(fr));
        memset(&vb, 0, sizeof(vb));
        snmp_set_var_objid(&vb, name, pl + idxlen);
        vb.type = ASN_NULL;
        fr.requestvb = &vb;
        fr.agent_req_info = reqinfo;
        t = ns_attach_tri(reginfo, tab, &fr, col, 0);
        if (n1) netsnmp_request_add_list_data(&fr, netsnmp_create_data_list(n1, d1, NULL));
        if (n2) netsnmp_request_add_list_data(&fr, netsnmp_create_data_list(n2, d2, NULL));
        reqinfo->mode = MODE_GET;
        if (t) netsnmp_call_next_handler(handler, reginfo, reqinfo, &fr);
        reqinfo->mode = save;
        if (!fr.status && !ns_is_empty_answer(&vb)) {
            netsnmp_variable_list *c = snmp_clone_varbind(&vb);
            if (c && netsnmp_oid_stash_add_data(root, name + reginfo->rootoid_len, pl + idxlen - reginfo->rootoid_len, c) != SNMPERR_SUCCESS)
                snmp_free_var(c);
        }
        netsnmp_free_request_data_sets(&fr);
        snmp_free_var_internals(&vb);
    }
}

/* ------------------------------------------------------------------ table_data.h */
netsnmp_table_data *netsnmp_create_table_data(const char *name)
{
    netsnmp_table_data *t = (netsnmp_table_data *)calloc(1, sizeof(*t));
    if (!t) return NULL;
    if (name) t->name = mos_ns13_strdup(name);
    return t;
}

netsnmp_table_row *netsnmp_create_table_data_row(void) { return (netsnmp_table_row *)calloc(1, sizeof(netsnmp_table_row)); }

netsnmp_table_row *netsnmp_table_data_clone_row(netsnmp_table_row *row)
{
    netsnmp_table_row *n;
    if (!row) return NULL;
    n = (netsnmp_table_row *)calloc(1, sizeof(*n));
    if (!n) return NULL;
    n->data = row->data;
    if (row->indexes) n->indexes = snmp_clone_varbind(row->indexes);
    if (row->index_oid) {
        n->index_oid = (oid *)mos_ns13_memdup(row->index_oid, row->index_oid_len * sizeof(oid));
        n->index_oid_len = n->index_oid ? row->index_oid_len : 0;
    }
    return n;
}

void *netsnmp_table_data_delete_row(netsnmp_table_row *row)
{
    void *d;
    if (!row) return NULL;
    d = row->data;
    snmp_free_varbind(row->indexes);
    free(row->index_oid);
    free(row);
    return d;
}

void netsnmp_table_data_generate_index_oid(netsnmp_table_row *row)
{
    if (!row) return;
    free(row->index_oid);
    row->index_oid = NULL;
    row->index_oid_len = 0;
    build_oid(&row->index_oid, &row->index_oid_len, NULL, 0, row->indexes);
}

int netsnmp_table_data_add_row(netsnmp_table_data *table, netsnmp_table_row *row)
{
    netsnmp_table_row *r;
    int c = 1;
    if (!table || !row) return SNMPERR_GENERR;
    if (!row->index_oid) netsnmp_table_data_generate_index_oid(row);
    if (!row->index_oid && row->indexes) return SNMPERR_GENERR;
    for (r = table->first_row; r; r = r->next) {
        c = snmp_oid_compare(r->index_oid, r->index_oid_len, row->index_oid, row->index_oid_len);
        if (c >= 0) break;
    }
    if (r && c == 0) {
        snmp_log(LOG_WARNING, "duplicate table data attempted to be entered. row exists\n");
        return SNMPERR_GENERR;
    }
    row->next = r;
    row->prev = r ? r->prev : table->last_row;
    if (row->prev) row->prev->next = row;
    else table->first_row = row;
    if (r) r->prev = row;
    else table->last_row = row;
    if (!table->store_indexes) {
        /* sem guardar os índices: o OID basta */
    }
    return SNMPERR_SUCCESS;
}

void netsnmp_table_data_replace_row(netsnmp_table_data *table, netsnmp_table_row *origrow, netsnmp_table_row *newrow)
{
    if (!table || !origrow || !newrow) return;
    newrow->prev = origrow->prev;
    newrow->next = origrow->next;
    if (origrow->prev) origrow->prev->next = newrow;
    else table->first_row = newrow;
    if (origrow->next) origrow->next->prev = newrow;
    else table->last_row = newrow;
    origrow->next = origrow->prev = NULL;
}

netsnmp_table_row *netsnmp_table_data_remove_row(netsnmp_table_data *table, netsnmp_table_row *row)
{
    if (!table || !row) return NULL;
    if (row->prev) row->prev->next = row->next;
    else table->first_row = row->next;
    if (row->next) row->next->prev = row->prev;
    else table->last_row = row->prev;
    row->next = row->prev = NULL;
    return row;
}

void *netsnmp_table_data_remove_and_delete_row(netsnmp_table_data *table, netsnmp_table_row *row)
{
    if (!table || !row) return NULL;
    netsnmp_table_data_remove_row(table, row);
    return netsnmp_table_data_delete_row(row);
}

void netsnmp_table_data_delete_table(netsnmp_table_data *table)
{
    netsnmp_table_row *r, *n;
    if (!table) return;
    snmp_free_varbind(table->indexes_template);
    for (r = table->first_row; r; r = n) {
        n = r->next;
        netsnmp_table_data_delete_row(r);
    }
    free(table->name);
    free(table);
}

netsnmp_table_row *netsnmp_table_data_get_from_oid(netsnmp_table_data *table, oid *searchfor, size_t searchfor_len)
{
    netsnmp_table_row *r;
    if (!table) return NULL;
    for (r = table->first_row; r; r = r->next)
        if (!snmp_oid_compare(r->index_oid, r->index_oid_len, searchfor, searchfor_len)) return r;
    return NULL;
}

netsnmp_table_row *netsnmp_table_data_get(netsnmp_table_data *table, netsnmp_variable_list *indexes)
{
    oid buf[MAX_OID_LEN];
    size_t len;
    if (build_oid_noalloc(buf, MAX_OID_LEN, &len, NULL, 0, indexes) != SNMPERR_SUCCESS) return NULL;
    return netsnmp_table_data_get_from_oid(table, buf, len);
}

netsnmp_table_row *netsnmp_table_data_get_first_row(netsnmp_table_data *table) { return table ? table->first_row : NULL; }

netsnmp_table_row *netsnmp_table_data_get_next_row(netsnmp_table_data *table, netsnmp_table_row *row)
{
    (void)table;
    return row ? row->next : NULL;
}

int netsnmp_table_data_num_rows(netsnmp_table_data *table)
{
    netsnmp_table_row *r;
    int n = 0;
    if (!table) return 0;
    for (r = table->first_row; r; r = r->next) n++;
    return n;
}

netsnmp_table_data *netsnmp_extract_table(netsnmp_request_info *request)
{
    return (netsnmp_table_data *)netsnmp_request_get_list_data(request, TABLE_DATA_TABLE);
}

netsnmp_table_row *netsnmp_extract_table_row(netsnmp_request_info *request)
{
    return (netsnmp_table_row *)netsnmp_request_get_list_data(request, TABLE_DATA_ROW);
}

void *netsnmp_extract_table_row_data(netsnmp_request_info *request)
{
    netsnmp_table_row *r = netsnmp_extract_table_row(request);
    return r ? r->data : NULL;
}

void netsnmp_insert_table_row(netsnmp_request_info *request, netsnmp_table_row *row)
{
    netsnmp_request_info *r;
    netsnmp_table_request_info *t0 = netsnmp_extract_table_info(request);
    if (!request) return;
    /* todas as requisições da mesma linha passam a enxergá-la */
    for (r = request; r; r = r->next) {
        netsnmp_table_request_info *t = netsnmp_extract_table_info(r);
        if (r != request && (!t || !t0 || snmp_oid_compare(t->index_oid, t->index_oid_len, t0->index_oid, t0->index_oid_len))) continue;
        netsnmp_request_remove_list_data(r, TABLE_DATA_ROW);
        netsnmp_request_add_list_data(r, netsnmp_create_data_list(TABLE_DATA_ROW, row, NULL));
    }
}

int netsnmp_table_data_build_result(netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo, netsnmp_request_info *request,
                                    netsnmp_table_row *row, int column, u_char type, u_char *result_data, size_t result_data_len)
{
    oid name[MAX_OID_LEN];
    size_t pl;
    if (!request || !row || !reginfo) return SNMPERR_GENERR;
    if (reqinfo && (reqinfo->mode == MODE_GETNEXT || reqinfo->mode == MODE_GETBULK)) {
        if (ns_entry_prefix(reginfo, (unsigned int)column, name, &pl) || pl + row->index_oid_len > MAX_OID_LEN) return SNMPERR_GENERR;
        memcpy(name + pl, row->index_oid, row->index_oid_len * sizeof(oid));
        snmp_set_var_objid(request->requestvb, name, pl + row->index_oid_len);
    }
    snmp_set_var_typed_value(request->requestvb, type, result_data, result_data_len);
    return SNMPERR_SUCCESS;
}

static int ns_table_data_helper(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                                netsnmp_request_info *requests)
{
    netsnmp_table_data *table = (netsnmp_table_data *)handler->myvoid;
    netsnmp_request_info *r;
    int ret = SNMP_ERR_NOERROR, rr, save = reqinfo->mode;
    if (reqinfo->mode == MODE_GET_STASH) {
        netsnmp_table_registration_info *tab = netsnmp_find_table_registration_info(reginfo);
        netsnmp_table_row *row;
        for (row = table->first_row; row; row = row->next)
            ns_stash_row(handler, reginfo, reqinfo, tab, row->index_oid, row->index_oid_len, TABLE_DATA_ROW, row, TABLE_DATA_TABLE, table);
        return SNMP_ERR_NOERROR;
    }
    for (r = requests; r; r = r->next) {
        netsnmp_table_request_info *t = netsnmp_extract_table_info(r);
        netsnmp_table_row *row = NULL;
        if (r->processed || !t) continue;
        switch (reqinfo->mode) {
        case MODE_GETNEXT:
        case MODE_GETBULK:
            for (row = table->first_row; row; row = row->next)
                if (!t->index_oid_len || snmp_oid_compare(row->index_oid, row->index_oid_len, t->index_oid, t->index_oid_len) > 0) break;
            if (!row) continue; /* sem linha depois desta: o handler de tabela vai para a próxima coluna */
            ns_point_to_row(reginfo, r, t, row->index_oid, row->index_oid_len);
            break;
        case MODE_GET:
            row = netsnmp_table_data_get_from_oid(table, t->index_oid, t->index_oid_len);
            if (!row) {
                netsnmp_set_request_error(reqinfo, r, SNMP_NOSUCHINSTANCE);
                continue;
            }
            break;
        default:
            row = netsnmp_table_data_get_from_oid(table, t->index_oid, t->index_oid_len);
            break;
        }
        netsnmp_request_remove_list_data(r, TABLE_DATA_TABLE);
        netsnmp_request_add_list_data(r, netsnmp_create_data_list(TABLE_DATA_TABLE, table, NULL));
        netsnmp_request_remove_list_data(r, TABLE_DATA_ROW);
        if (row) netsnmp_request_add_list_data(r, netsnmp_create_data_list(TABLE_DATA_ROW, row, NULL));
        if (MODE_IS_GET(reqinfo->mode)) {
            reqinfo->mode = MODE_GET;
            rr = netsnmp_call_next_handler_one_request(handler, reginfo, reqinfo, r);
            reqinfo->mode = save;
            if (rr != SNMP_ERR_NOERROR) ret = rr;
        }
    }
    if (MODE_IS_SET(reqinfo->mode)) return netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
    return ret;
}

netsnmp_mib_handler *netsnmp_get_table_data_handler(netsnmp_table_data *table)
{
    netsnmp_mib_handler *h;
    if (!table) {
        snmp_log(LOG_INFO, "netsnmp_get_table_data_handler(NULL) called\n");
        return NULL;
    }
    h = netsnmp_create_handler(TABLE_DATA_NAME, ns_table_data_helper);
    if (h) {
        h->myvoid = table;
        h->flags |= 0;
    }
    return h;
}

int netsnmp_register_table_data(netsnmp_handler_registration *reginfo, netsnmp_table_data *table, netsnmp_table_registration_info *table_info)
{
    netsnmp_mib_handler *h = netsnmp_get_table_data_handler(table);
    if (!h || !reginfo) return MIB_REGISTRATION_FAILED;
    netsnmp_inject_handler(reginfo, h);
    return netsnmp_register_table(reginfo, table_info);
}

int netsnmp_register_read_only_table_data(netsnmp_handler_registration *reginfo, netsnmp_table_data *table, netsnmp_table_registration_info *table_info)
{
    if (!reginfo) return MIB_REGISTRATION_FAILED;
    netsnmp_inject_handler(reginfo, netsnmp_get_read_only_handler());
    return netsnmp_register_table_data(reginfo, table, table_info);
}

/* ------------------------------------------------------------------ table_dataset.h */
netsnmp_table_data_set *netsnmp_create_table_data_set(const char *table_name)
{
    netsnmp_table_data_set *s = (netsnmp_table_data_set *)calloc(1, sizeof(*s));
    if (!s) return NULL;
    s->table = netsnmp_create_table_data(table_name);
    if (!s->table) {
        free(s);
        return NULL;
    }
    return s;
}

void netsnmp_table_dataset_delete_all_data(netsnmp_table_data_set_storage *data)
{
    while (data) {
        netsnmp_table_data_set_storage *n = data->next;
        free(data->data.voidp);
        free(data);
        data = n;
    }
}

void netsnmp_table_dataset_delete_row(netsnmp_table_row *row)
{
    if (!row) return;
    netsnmp_table_dataset_delete_all_data((netsnmp_table_data_set_storage *)netsnmp_table_data_delete_row(row));
}

void netsnmp_delete_table_data_set(netsnmp_table_data_set *table_set)
{
    netsnmp_table_row *r, *n;
    if (!table_set) return;
    if (table_set->table) {
        for (r = table_set->table->first_row; r; r = n) {
            n = r->next;
            netsnmp_table_dataset_delete_all_data((netsnmp_table_data_set_storage *)r->data);
            r->data = NULL;
        }
        netsnmp_table_data_delete_table(table_set->table);
    }
    netsnmp_table_dataset_delete_all_data(table_set->default_row);
    free(table_set);
}

void netsnmp_table_dataset_add_index(netsnmp_table_data_set *table, u_char type)
{
    if (!table || !table->table) return;
    snmp_varlist_add_variable(&table->table->indexes_template, NULL, 0, type, NULL, 0);
}

void netsnmp_table_set_add_indexes(netsnmp_table_data_set *tset, ...)
{
    va_list ap;
    int type;
    if (!tset) return;
    va_start(ap, tset);
    while ((type = va_arg(ap, int)) != 0) netsnmp_table_dataset_add_index(tset, (u_char)type);
    va_end(ap);
}

netsnmp_table_data_set_storage *netsnmp_table_data_set_find_column(netsnmp_table_data_set_storage *start, unsigned int column)
{
    for (; start; start = start->next)
        if (start->column == column) return start;
    return NULL;
}

/* acha a coluna na lista ordenada; cria se não existir */
static netsnmp_table_data_set_storage *ns_ds_column(netsnmp_table_data_set_storage **list, unsigned int column, int create)
{
    netsnmp_table_data_set_storage **pp, *n;
    for (pp = list; *pp && (*pp)->column < column; pp = &(*pp)->next)
        ;
    if (*pp && (*pp)->column == column) return *pp;
    if (!create) return NULL;
    n = (netsnmp_table_data_set_storage *)calloc(1, sizeof(*n));
    if (!n) return NULL;
    n->column = column;
    n->next = *pp;
    *pp = n;
    return n;
}

static int ns_ds_set_value(netsnmp_table_data_set_storage *s, int type, const void *value, size_t len)
{
    void *d = NULL;
    if (value) {
        /* texto ganha um NUL no fim, como na biblioteca */
        d = malloc(len + 1);
        if (!d) return SNMPERR_GENERR;
        memcpy(d, value, len);
        ((char *)d)[len] = 0;
    }
    free(s->data.voidp);
    s->data.voidp = d;
    s->data_len = value ? len : 0;
    s->type = (u_char)type;
    return SNMPERR_SUCCESS;
}

int netsnmp_set_row_column(netsnmp_table_row *row, unsigned int column, int type, const void *value, size_t value_len)
{
    netsnmp_table_data_set_storage *s;
    if (!row) return SNMPERR_GENERR;
    s = ns_ds_column((netsnmp_table_data_set_storage **)&row->data, column, 1);
    if (!s) return SNMPERR_GENERR;
    if (s->type && s->type != (u_char)type && s->data.voidp) {
        snmp_log(LOG_ERR, "table column %d data type mismatch\n", column);
        return SNMPERR_GENERR;
    }
    return ns_ds_set_value(s, type, value, value_len);
}

int netsnmp_mark_row_column_writable(netsnmp_table_row *row, int column, int writable)
{
    netsnmp_table_data_set_storage *s;
    if (!row) return SNMPERR_GENERR;
    s = ns_ds_column((netsnmp_table_data_set_storage **)&row->data, (unsigned int)column, 1);
    if (!s) return SNMPERR_GENERR;
    s->writable = (char)writable;
    return SNMPERR_SUCCESS;
}

int netsnmp_table_set_add_default_row(netsnmp_table_data_set *table_set, unsigned int column, int type, int writable, void *default_value,
                                      size_t default_value_len)
{
    netsnmp_table_data_set_storage *s;
    if (!table_set) return SNMPERR_GENERR;
    if (netsnmp_table_data_set_find_column(table_set->default_row, column)) {
        snmp_log(LOG_ERR, "a default value for column %d already exists\n", column);
        return SNMPERR_GENERR;
    }
    s = ns_ds_column(&table_set->default_row, column, 1);
    if (!s) return SNMPERR_GENERR;
    s->writable = (char)writable;
    if (ns_ds_set_value(s, type, default_value, default_value_len) != SNMPERR_SUCCESS) return SNMPERR_GENERR;
    return SNMPERR_SUCCESS;
}

void netsnmp_table_set_multi_add_default_row(netsnmp_table_data_set *tset, ...)
{
    va_list ap;
    unsigned int column;
    va_start(ap, tset);
    while ((column = va_arg(ap, unsigned int)) != 0) {
        int type = va_arg(ap, int);
        int writable = va_arg(ap, int);
        void *def = va_arg(ap, void *);
        size_t len = va_arg(ap, size_t);
        netsnmp_table_set_add_default_row(tset, column, type, writable, def, len);
    }
    va_end(ap);
}

netsnmp_table_row *netsnmp_table_data_set_clone_row(netsnmp_table_row *row)
{
    netsnmp_table_row *n = netsnmp_table_data_clone_row(row);
    netsnmp_table_data_set_storage *s, **tail;
    if (!n) return NULL;
    n->data = NULL;
    tail = (netsnmp_table_data_set_storage **)&n->data;
    for (s = (netsnmp_table_data_set_storage *)row->data; s; s = s->next) {
        netsnmp_table_data_set_storage *c = (netsnmp_table_data_set_storage *)calloc(1, sizeof(*c));
        if (!c) {
            netsnmp_table_dataset_delete_row(n);
            return NULL;
        }
        *c = *s;
        c->next = NULL;
        c->data.voidp = NULL;
        if (s->data.voidp) {
            c->data.voidp = malloc(s->data_len + 1);
            if (!c->data.voidp) {
                free(c);
                netsnmp_table_dataset_delete_row(n);
                return NULL;
            }
            memcpy(c->data.voidp, s->data.voidp, s->data_len);
            ((char *)c->data.voidp)[s->data_len] = 0;
        }
        *tail = c;
        tail = &c->next;
    }
    return n;
}

void netsnmp_table_dataset_add_row(netsnmp_table_data_set *table, netsnmp_table_row *row)
{
    if (table) netsnmp_table_data_add_row(table->table, row);
}

void netsnmp_table_dataset_replace_row(netsnmp_table_data_set *table, netsnmp_table_row *origrow, netsnmp_table_row *newrow)
{
    if (table) netsnmp_table_data_replace_row(table->table, origrow, newrow);
}

void netsnmp_table_dataset_remove_row(netsnmp_table_data_set *table, netsnmp_table_row *row)
{
    if (table) netsnmp_table_data_remove_row(table->table, row);
}

void netsnmp_table_dataset_remove_and_delete_row(netsnmp_table_data_set *table, netsnmp_table_row *row)
{
    if (!table || !row) return;
    netsnmp_table_dataset_delete_all_data((netsnmp_table_data_set_storage *)netsnmp_table_data_remove_and_delete_row(table->table, row));
}

netsnmp_table_row *netsnmp_table_data_set_get_first_row(netsnmp_table_data_set *table)
{
    return table ? netsnmp_table_data_get_first_row(table->table) : NULL;
}

netsnmp_table_row *netsnmp_table_data_set_get_next_row(netsnmp_table_data_set *table, netsnmp_table_row *row)
{
    return table ? netsnmp_table_data_get_next_row(table->table, row) : NULL;
}

int netsnmp_table_set_num_rows(netsnmp_table_data_set *table) { return table ? netsnmp_table_data_num_rows(table->table) : 0; }

netsnmp_table_data_set *netsnmp_extract_table_data_set(netsnmp_request_info *request)
{
    return (netsnmp_table_data_set *)netsnmp_request_get_list_data(request, TABLE_DATA_SET_NAME);
}

netsnmp_table_data_set_storage *netsnmp_extract_table_data_set_column(netsnmp_request_info *request, unsigned int column)
{
    return netsnmp_table_data_set_find_column((netsnmp_table_data_set_storage *)netsnmp_extract_table_row_data(request), column);
}

netsnmp_table_row *netsnmp_table_dataset_get_newrow(netsnmp_request_info *request, netsnmp_agent_request_info *reqinfo, int rootoid_len,
                                                    netsnmp_table_data_set *datatable, netsnmp_table_request_info *table_info)
{
    netsnmp_table_row *row;
    netsnmp_table_data_set_storage *d;
    (void)request;
    (void)reqinfo;
    (void)rootoid_len;
    if (!datatable || !table_info) return NULL;
    row = netsnmp_create_table_data_row();
    if (!row) return NULL;
    row->indexes = snmp_clone_varbind(table_info->indexes);
    row->index_oid = (oid *)mos_ns13_memdup(table_info->index_oid, table_info->index_oid_len * sizeof(oid));
    row->index_oid_len = row->index_oid ? table_info->index_oid_len : 0;
    /* a linha nova começa com os valores padrão */
    for (d = datatable->default_row; d; d = d->next) {
        netsnmp_set_row_column(row, d->column, d->type, d->data.voidp, d->data_len);
        netsnmp_mark_row_column_writable(row, (int)d->column, d->writable);
    }
    return row;
}

netsnmp_oid_stash_node **netsnmp_table_dataset_get_or_create_stash(netsnmp_agent_request_info *ari, netsnmp_table_data_set *tds,
                                                                   netsnmp_table_request_info *tri)
{
    char name[256];
    (void)tri;
    snprintf(name, sizeof(name), "dataset_row_stash:%s:%p", tds && tds->table && tds->table->name ? tds->table->name : "", (void *)tds);
    return netsnmp_table_get_or_create_row_stash(ari, (const u_char *)name);
}

#define NS_DS_DESTROY ((void *)1)

struct ns_ds_work {
    netsnmp_table_row *newrow;
    netsnmp_table_row *oldrow;
    int destroy;
    int done;
};

static int ns_dataset_helper(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                             netsnmp_request_info *requests)
{
    netsnmp_table_data_set *tds = (netsnmp_table_data_set *)handler->myvoid;
    netsnmp_request_info *r;
    if (reqinfo->mode == MODE_GET_STASH) return netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
    for (r = requests; r; r = r->next) {
        netsnmp_table_request_info *t = netsnmp_extract_table_info(r);
        netsnmp_table_row *row = netsnmp_extract_table_row(r);
        netsnmp_table_data_set_storage *d, *def;
        netsnmp_oid_stash_node **stash;
        struct ns_ds_work *w;
        netsnmp_variable_list *v = r->requestvb;
        if (r->processed || !t) continue;
        netsnmp_request_remove_list_data(r, TABLE_DATA_SET_NAME);
        netsnmp_request_add_list_data(r, netsnmp_create_data_list(TABLE_DATA_SET_NAME, tds, NULL));
        d = row ? netsnmp_table_data_set_find_column((netsnmp_table_data_set_storage *)row->data, t->colnum) : NULL;
        switch (reqinfo->mode) {
        case MODE_GET:
        case MODE_GETNEXT:
        case MODE_GETBULK:
            if (!d || !d->data.voidp) {
                netsnmp_set_request_error(reqinfo, r, SNMP_NOSUCHINSTANCE);
                r->processed = 0;
                r->status = SNMP_ERR_NOERROR;
                continue;
            }
            snmp_set_var_typed_value(v, d->type, d->data.voidp, d->data_len);
            break;
        case MODE_SET_RESERVE1:
            def = netsnmp_table_data_set_find_column(tds->default_row, t->colnum);
            if (!row && !tds->allow_creation) {
                netsnmp_set_request_error(reqinfo, r, SNMP_ERR_NOCREATION);
                continue;
            }
            if (!d) d = def;
            if (!d) {
                netsnmp_set_request_error(reqinfo, r, row ? SNMP_ERR_NOTWRITABLE : SNMP_ERR_NOCREATION);
                continue;
            }
            if (!d->writable) {
                netsnmp_set_request_error(reqinfo, r, SNMP_ERR_NOTWRITABLE);
                continue;
            }
            if (d->type && v->type != d->type) {
                netsnmp_set_request_error(reqinfo, r, SNMP_ERR_WRONGTYPE);
                continue;
            }
            if (tds->rowstatus_column && t->colnum == tds->rowstatus_column) {
                long rs = *v->val.integer;
                if (rs < RS_ACTIVE || rs > RS_DESTROY || rs == RS_NOTREADY || (!row && rs != RS_CREATEANDGO && rs != RS_CREATEANDWAIT) ||
                    (row && (rs == RS_CREATEANDGO || rs == RS_CREATEANDWAIT))) {
                    netsnmp_set_request_error(reqinfo, r, SNMP_ERR_INCONSISTENTVALUE);
                    continue;
                }
            }
            if (d->change_ok_fn && !d->change_ok_fn((char *)d->data.voidp, d->data_len, (char *)v->val.string, v->val_len, d->my_change_data)) {
                netsnmp_set_request_error(reqinfo, r, SNMP_ERR_INCONSISTENTVALUE);
                continue;
            }
            break;
        case MODE_SET_RESERVE2:
            stash = netsnmp_table_dataset_get_or_create_stash(reqinfo, tds, t);
            if (!stash) {
                netsnmp_set_request_error(reqinfo, r, SNMP_ERR_RESOURCEUNAVAILABLE);
                continue;
            }
            w = (struct ns_ds_work *)netsnmp_oid_stash_get_data(*stash, t->index_oid, t->index_oid_len);
            if (!w) {
                w = (struct ns_ds_work *)calloc(1, sizeof(*w));
                if (w) {
                    w->oldrow = row;
                    w->newrow = row ? netsnmp_table_data_set_clone_row(row) : netsnmp_table_dataset_get_newrow(r, reqinfo, (int)reginfo->rootoid_len, tds, t);
                }
                if (!w || !w->newrow || netsnmp_oid_stash_add_data(stash, t->index_oid, t->index_oid_len, w) != SNMPERR_SUCCESS) {
                    if (w) netsnmp_table_dataset_delete_row(w->newrow);
                    free(w);
                    netsnmp_set_request_error(reqinfo, r, SNMP_ERR_RESOURCEUNAVAILABLE);
                    continue;
                }
            }
            break;
        case MODE_SET_ACTION:
            stash = netsnmp_table_dataset_get_or_create_stash(reqinfo, tds, t);
            w = stash ? (struct ns_ds_work *)netsnmp_oid_stash_get_data(*stash, t->index_oid, t->index_oid_len) : NULL;
            if (!w) {
                netsnmp_set_request_error(reqinfo, r, SNMP_ERR_GENERR);
                continue;
            }
            if (tds->rowstatus_column && t->colnum == tds->rowstatus_column) {
                long rs = *v->val.integer;
                if (rs == RS_DESTROY) w->destroy = 1;
                else {
                    if (rs == RS_CREATEANDGO) rs = RS_ACTIVE;
                    else if (rs == RS_CREATEANDWAIT) rs = RS_NOTINSERVICE;
                    netsnmp_set_row_column(w->newrow, t->colnum, v->type, &rs, sizeof(rs));
                }
            } else if (netsnmp_set_row_column(w->newrow, t->colnum, v->type, v->val.string, v->val_len) != SNMPERR_SUCCESS) {
                netsnmp_set_request_error(reqinfo, r, SNMP_ERR_GENERR);
                continue;
            }
            break;
        case MODE_SET_COMMIT:
            stash = netsnmp_table_dataset_get_or_create_stash(reqinfo, tds, t);
            w = stash ? (struct ns_ds_work *)netsnmp_oid_stash_get_data(*stash, t->index_oid, t->index_oid_len) : NULL;
            if (!w || w->done) break;
            w->done = 1;
            if (w->destroy) {
                if (w->oldrow) netsnmp_table_dataset_remove_and_delete_row(tds, w->oldrow);
                netsnmp_table_dataset_delete_row(w->newrow);
            } else if (w->oldrow) {
                netsnmp_table_dataset_replace_row(tds, w->oldrow, w->newrow);
                netsnmp_table_dataset_delete_row(w->oldrow);
            } else {
                netsnmp_table_dataset_add_row(tds, w->newrow);
            }
            w->newrow = NULL;
            break;
        case MODE_SET_FREE:
        case MODE_SET_UNDO:
            stash = netsnmp_table_dataset_get_or_create_stash(reqinfo, tds, t);
            w = stash ? (struct ns_ds_work *)netsnmp_oid_stash_get_data(*stash, t->index_oid, t->index_oid_len) : NULL;
            if (!w) break;
            if (w->newrow) netsnmp_table_dataset_delete_row(w->newrow);
            w->newrow = NULL;
            break;
        }
    }
    if (handler->next && handler->next->access_method) return netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
    return SNMP_ERR_NOERROR;
}

/* os registros de trabalho do SET ficam na árvore do pedido; a árvore some com o pedido */
static void ns_ds_work_free_tree(netsnmp_oid_stash_node *n)
{
    size_t i;
    if (!n) return;
    if (n->thedata) {
        struct ns_ds_work *w = (struct ns_ds_work *)n->thedata;
        if (w->newrow) netsnmp_table_dataset_delete_row(w->newrow);
        free(w);
        n->thedata = NULL;
    }
    for (i = 0; i < n->children_size; i++) {
        netsnmp_oid_stash_node *c;
        for (c = n->children ? n->children[i] : NULL; c; c = c->next_sibling) ns_ds_work_free_tree(c);
    }
}

static int ns_dataset_end(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                          netsnmp_request_info *requests)
{
    netsnmp_table_data_set *tds = (netsnmp_table_data_set *)handler->myvoid;
    netsnmp_oid_stash_node **stash;
    (void)reginfo;
    (void)requests;
    if (reqinfo->mode != MODE_SET_FREE && reqinfo->mode != MODE_SET_UNDO) return SNMP_ERR_NOERROR;
    stash = netsnmp_table_dataset_get_or_create_stash(reqinfo, tds, NULL);
    if (stash && *stash) ns_ds_work_free_tree(*stash);
    return SNMP_ERR_NOERROR;
}

netsnmp_mib_handler *netsnmp_get_table_data_set_handler(netsnmp_table_data_set *data_set)
{
    netsnmp_mib_handler *h;
    if (!data_set) {
        snmp_log(LOG_INFO, "netsnmp_get_table_data_set_handler(NULL) called\n");
        return NULL;
    }
    h = netsnmp_create_handler(TABLE_DATA_SET_NAME, ns_dataset_helper);
    if (h) h->myvoid = data_set;
    return h;
}

int netsnmp_register_table_data_set(netsnmp_handler_registration *reginfo, netsnmp_table_data_set *data_set, netsnmp_table_registration_info *table_info)
{
    netsnmp_mib_handler *h, *endh;
    netsnmp_mode_handler_list *ml = NULL;
    if (!reginfo || !data_set) return MIB_REGISTRATION_FAILED;
    if (!table_info) {
        netsnmp_table_data_set_storage *s;
        netsnmp_variable_list *v;
        table_info = (netsnmp_table_registration_info *)calloc(1, sizeof(*table_info));
        if (!table_info) return MIB_REGISTRATION_FAILED;
        for (v = data_set->table->indexes_template; v; v = v->next_variable) netsnmp_table_helper_add_indexes(table_info, (int)v->type, 0);
        table_info->min_column = data_set->default_row ? data_set->default_row->column : 1;
        for (s = data_set->default_row; s; s = s->next) table_info->max_column = s->column;
        if (!table_info->max_column) table_info->max_column = table_info->min_column;
    }
    h = netsnmp_get_table_data_set_handler(data_set);
    endh = netsnmp_create_handler("dataset_end", ns_dataset_end);
    if (!h || !endh) {
        netsnmp_handler_free(h);
        netsnmp_handler_free(endh);
        return MIB_REGISTRATION_FAILED;
    }
    endh->myvoid = data_set;
    /* no fim do FREE/UNDO, o que sobrou do SET é liberado */
    ml = netsnmp_mode_end_call_add_mode_callback(ml, MODE_SET_FREE, endh);
    ml = netsnmp_mode_end_call_add_mode_callback(ml, MODE_SET_UNDO, endh);
    netsnmp_inject_handler(reginfo, h);
    netsnmp_inject_handler(reginfo, netsnmp_get_mode_end_call_handler(ml));
    return netsnmp_register_table_data(reginfo, data_set->table, table_info);
}

/* tabelas criadas pela configuração ("table" e "add_row") */
struct ns_auto_table {
    char *name;
    netsnmp_table_data_set *tds;
    netsnmp_table_registration_info *tinfo;
    netsnmp_handler_registration *reg;
    struct ns_auto_table *next;
};
static struct ns_auto_table *ns_auto_tables;

void netsnmp_register_auto_data_table(netsnmp_table_data_set *table_set, char *registration_name)
{
    struct ns_auto_table *a;
    if (!table_set) return;
    if (!registration_name) registration_name = table_set->table->name;
    if (!registration_name) return;
    a = (struct ns_auto_table *)calloc(1, sizeof(*a));
    if (!a) return;
    a->name = mos_ns13_strdup(registration_name);
    a->tds = table_set;
    a->next = ns_auto_tables;
    ns_auto_tables = a;
}

static u_char ns_mib_asn(int t)
{
    u_char a = mib_to_asn_type(t);
    return a == (u_char)-1 ? ASN_INTEGER : a;
}

void netsnmp_config_parse_table_set(const char *token, char *line)
{
    oid name[MAX_OID_LEN];
    size_t nl = MAX_OID_LEN;
    struct tree *tp, *entry, *col;
    struct index_list *il;
    netsnmp_table_data_set *tds;
    netsnmp_table_registration_info *ti;
    netsnmp_handler_registration *reg;
    char tname[256];
    (void)token;
    copy_nword(line, tname, sizeof(tname));
    if (!read_objid(tname, name, &nl)) {
        config_perror("can't parse table name");
        return;
    }
    tp = get_tree(name, nl, get_tree_head());
    if (!tp || !tp->child_list || !tp->child_list->indexes) {
        config_perror("can't find table (or its indexes) in the MIB");
        return;
    }
    entry = tp->child_list;
    tds = netsnmp_create_table_data_set(tname);
    ti = (netsnmp_table_registration_info *)calloc(1, sizeof(*ti));
    if (!tds || !ti) {
        netsnmp_delete_table_data_set(tds);
        free(ti);
        return;
    }
    for (il = entry->indexes; il; il = il->next) {
        struct tree *it = find_tree_node(il->ilabel, -1);
        u_char t = it ? ns_mib_asn(it->type) : ASN_INTEGER;
        if (il->isimplied) t |= ASN_PRIVATE;
        netsnmp_table_dataset_add_index(tds, t);
        netsnmp_table_helper_add_indexes(ti, (int)t, 0);
    }
    ti->min_column = 0;
    for (col = entry->child_list; col; col = col->next_peer) {
        int writable = col->access == MIB_ACCESS_READWRITE || col->access == MIB_ACCESS_CREATE;
        if (col->access == MIB_ACCESS_NOACCESS) continue;
        netsnmp_table_set_add_default_row(tds, (unsigned int)col->subid, ns_mib_asn(col->type), writable, NULL, 0);
        if (!ti->min_column || col->subid < ti->min_column) ti->min_column = (unsigned int)col->subid;
        if (col->subid > ti->max_column) ti->max_column = (unsigned int)col->subid;
        if (col->access == MIB_ACCESS_CREATE) tds->allow_creation = 1;
    }
    if (!ti->min_column) ti->min_column = 1;
    reg = netsnmp_create_handler_registration(tname, NULL, name, nl, HANDLER_CAN_RWRITE);
    if (!reg) return;
    netsnmp_register_table_data_set(reg, tds, ti);
    netsnmp_register_auto_data_table(tds, tname);
}

/* lê um valor de texto conforme o tipo ASN.1 */
static int ns_parse_typed(char **cpp, u_char type, u_char *buf, size_t *len)
{
    char word[1024];
    if (!*cpp) return -1;
    *cpp = copy_nword(*cpp, word, sizeof(word));
    switch (type & ~ASN_PRIVATE) {
    case ASN_INTEGER: {
        long l = strtol(word, NULL, 0);
        memcpy(buf, &l, sizeof(l));
        *len = sizeof(l);
        return 0;
    }
    case ASN_UNSIGNED:
    case ASN_COUNTER:
    case ASN_TIMETICKS: {
        u_long l = strtoul(word, NULL, 0);
        memcpy(buf, &l, sizeof(l));
        *len = sizeof(l);
        return 0;
    }
    case ASN_OBJECT_ID: {
        size_t n = 128;
        if (!read_objid(word, (oid *)buf, &n)) return -1;
        *len = n * sizeof(oid);
        return 0;
    }
    case ASN_IPADDRESS: {
        unsigned a, b, c, d;
        char *p = word;
        a = (unsigned)strtoul(p, &p, 10);
        b = *p == '.' ? (unsigned)strtoul(p + 1, &p, 10) : 0;
        c = *p == '.' ? (unsigned)strtoul(p + 1, &p, 10) : 0;
        d = *p == '.' ? (unsigned)strtoul(p + 1, &p, 10) : 0;
        buf[0] = (u_char)a;
        buf[1] = (u_char)b;
        buf[2] = (u_char)c;
        buf[3] = (u_char)d;
        *len = 4;
        return 0;
    }
    default:
        *len = strlen(word);
        memcpy(buf, word, *len);
        return 0;
    }
}

void netsnmp_config_parse_add_row(const char *token, char *line)
{
    char tname[256];
    struct ns_auto_table *a;
    netsnmp_table_row *row;
    netsnmp_variable_list *v;
    netsnmp_table_data_set_storage *d;
    u_char buf[1024];
    size_t len;
    (void)token;
    line = copy_nword(line, tname, sizeof(tname));
    for (a = ns_auto_tables; a; a = a->next)
        if (!strcmp(a->name, tname)) break;
    if (!a) {
        config_perror("Unknown table name");
        return;
    }
    row = netsnmp_create_table_data_row();
    if (!row) return;
    row->indexes = snmp_clone_varbind(a->tds->table->indexes_template);
    for (v = row->indexes; v; v = v->next_variable) {
        if (ns_parse_typed(&line, v->type, buf, &len)) {
            config_perror("missing an index value");
            netsnmp_table_dataset_delete_row(row);
            return;
        }
        snmp_set_var_value(v, buf, len);
    }
    for (d = a->tds->default_row; d; d = d->next) {
        if (!line) break;
        if (ns_parse_typed(&line, d->type, buf, &len)) break;
        netsnmp_set_row_column(row, d->column, d->type, buf, len);
        netsnmp_mark_row_column_writable(row, (int)d->column, d->writable);
    }
    netsnmp_table_data_generate_index_oid(row);
    if (netsnmp_table_data_add_row(a->tds->table, row) != SNMPERR_SUCCESS) netsnmp_table_dataset_delete_row(row);
}

void netsnmp_init_table_dataset(void)
{
    register_app_config_handler("table", netsnmp_config_parse_table_set, NULL, "tableoid");
    register_app_config_handler("add_row", netsnmp_config_parse_add_row, NULL, "table_name indexes... values...");
}

/* ------------------------------------------------------------------ table_tdata.h */
netsnmp_tdata *netsnmp_tdata_create_table(const char *name, long flags)
{
    netsnmp_tdata *t = (netsnmp_tdata *)calloc(1, sizeof(*t));
    if (!t) return NULL;
    t->flags = (int)flags;
    if (name) t->name = mos_ns13_strdup(name);
    if (!(flags & TDATA_FLAG_NO_CONTAINER)) {
        t->container = netsnmp_container_find(name ? name : "table_container");
        if (!t->container) t->container = netsnmp_container_find("table_container");
        if (t->container) {
            if (!t->container->compare) t->container->compare = netsnmp_compare_netsnmp_index;
            if (!t->container->container_name && name) t->container->container_name = mos_ns13_strdup(name);
        }
    }
    return t;
}

void netsnmp_tdata_delete_table(netsnmp_tdata *table)
{
    if (!table) return;
    snmp_free_varbind(table->indexes_template);
    if (table->container) mos_ns13_container_free(table->container);
    free(table->name);
    free(table);
}

netsnmp_tdata_row *netsnmp_tdata_create_row(void) { return (netsnmp_tdata_row *)calloc(1, sizeof(netsnmp_tdata_row)); }

netsnmp_tdata_row *netsnmp_tdata_clone_row(netsnmp_tdata_row *row)
{
    netsnmp_tdata_row *n;
    if (!row) return NULL;
    n = (netsnmp_tdata_row *)calloc(1, sizeof(*n));
    if (!n) return NULL;
    if (netsnmp_tdata_copy_row(n, row)) {
        free(n);
        return NULL;
    }
    return n;
}

int netsnmp_tdata_copy_row(netsnmp_tdata_row *dst_row, netsnmp_tdata_row *src_row)
{
    netsnmp_variable_list *ix = NULL;
    oid *o = NULL;
    if (!dst_row || !src_row) return -1;
    if (src_row->indexes && !(ix = snmp_clone_varbind(src_row->indexes))) return -1;
    if (src_row->oid_index.oids && !(o = (oid *)mos_ns13_memdup(src_row->oid_index.oids, src_row->oid_index.len * sizeof(oid)))) {
        snmp_free_varbind(ix);
        return -1;
    }
    if (dst_row != src_row) {
        snmp_free_varbind(dst_row->indexes);
        free(dst_row->oid_index.oids);
    }
    dst_row->indexes = ix;
    dst_row->oid_index.oids = o;
    dst_row->oid_index.len = o ? src_row->oid_index.len : 0;
    dst_row->data = src_row->data;
    return 0;
}

void *netsnmp_tdata_delete_row(netsnmp_tdata_row *row)
{
    void *d;
    if (!row) return NULL;
    d = row->data;
    snmp_free_varbind(row->indexes);
    free(row->oid_index.oids);
    free(row);
    return d;
}

int netsnmp_tdata_add_row(netsnmp_tdata *table, netsnmp_tdata_row *row)
{
    if (!table || !row || !table->container) return SNMPERR_GENERR;
    if (!row->oid_index.oids || !row->oid_index.len) {
        oid *o = NULL;
        size_t l = 0;
        if (!row->indexes || build_oid(&o, &l, NULL, 0, row->indexes) != SNMPERR_SUCCESS) return SNMPERR_GENERR;
        row->oid_index.oids = o;
        row->oid_index.len = l;
    }
    if (table->container->find && table->container->find(table->container, &row->oid_index)) {
        snmp_log(LOG_WARNING, "duplicate table data attempted to be entered. row exists\n");
        return SNMPERR_GENERR;
    }
    if ((table->flags & TDATA_FLAG_NO_STORE_INDEXES) && row->indexes) {
        snmp_free_varbind(row->indexes);
        row->indexes = NULL;
    }
    if (mos_ns13_container_insert(table->container, row)) return SNMPERR_GENERR;
    return SNMPERR_SUCCESS;
}

netsnmp_tdata_row *netsnmp_tdata_remove_row(netsnmp_tdata *table, netsnmp_tdata_row *row)
{
    if (!table || !row || !table->container) return NULL;
    mos_ns13_container_remove(table->container, row);
    return row;
}

void netsnmp_tdata_replace_row(netsnmp_tdata *table, netsnmp_tdata_row *origrow, netsnmp_tdata_row *newrow)
{
    if (!table || !origrow || !newrow) return;
    netsnmp_tdata_remove_row(table, origrow);
    netsnmp_tdata_add_row(table, newrow);
}

void *netsnmp_tdata_remove_and_delete_row(netsnmp_tdata *table, netsnmp_tdata_row *row)
{
    if (!row) return NULL;
    if (table) netsnmp_tdata_remove_row(table, row);
    return netsnmp_tdata_delete_row(row);
}

void *netsnmp_tdata_row_entry(netsnmp_tdata_row *row) { return row ? row->data : NULL; }

netsnmp_tdata_row *netsnmp_tdata_row_first(netsnmp_tdata *table)
{
    if (!table || !table->container || !table->container->find_next) return NULL;
    return (netsnmp_tdata_row *)table->container->find_next(table->container, NULL);
}

netsnmp_tdata_row *netsnmp_tdata_row_get(netsnmp_tdata *table, netsnmp_tdata_row *row)
{
    if (!table || !table->container || !row) return NULL;
    return (netsnmp_tdata_row *)table->container->find(table->container, row);
}

netsnmp_tdata_row *netsnmp_tdata_row_next(netsnmp_tdata *table, netsnmp_tdata_row *row)
{
    if (!table || !table->container || !row) return NULL;
    return (netsnmp_tdata_row *)table->container->find_next(table->container, row);
}

netsnmp_tdata_row *netsnmp_tdata_row_get_byoid(netsnmp_tdata *table, oid *searchfor, size_t searchfor_len)
{
    netsnmp_index idx;
    if (!table || !table->container) return NULL;
    idx.oids = searchfor;
    idx.len = searchfor_len;
    return (netsnmp_tdata_row *)table->container->find(table->container, &idx);
}

netsnmp_tdata_row *netsnmp_tdata_row_next_byoid(netsnmp_tdata *table, oid *searchfor, size_t searchfor_len)
{
    netsnmp_index idx;
    if (!table || !table->container) return NULL;
    idx.oids = searchfor;
    idx.len = searchfor_len;
    return (netsnmp_tdata_row *)table->container->find_next(table->container, &idx);
}

netsnmp_tdata_row *netsnmp_tdata_row_get_byidx(netsnmp_tdata *table, netsnmp_variable_list *indexes)
{
    oid buf[MAX_OID_LEN];
    size_t len;
    if (build_oid_noalloc(buf, MAX_OID_LEN, &len, NULL, 0, indexes) != SNMPERR_SUCCESS) return NULL;
    return netsnmp_tdata_row_get_byoid(table, buf, len);
}

netsnmp_tdata_row *netsnmp_tdata_row_next_byidx(netsnmp_tdata *table, netsnmp_variable_list *indexes)
{
    oid buf[MAX_OID_LEN];
    size_t len;
    if (build_oid_noalloc(buf, MAX_OID_LEN, &len, NULL, 0, indexes) != SNMPERR_SUCCESS) return NULL;
    return netsnmp_tdata_row_next_byoid(table, buf, len);
}

int netsnmp_tdata_row_count(netsnmp_tdata *table)
{
    if (!table || !table->container || !table->container->get_size) return 0;
    return (int)table->container->get_size(table->container);
}

int netsnmp_tdata_compare_oid(netsnmp_tdata_row *row, oid *compareto, size_t compareto_len)
{
    if (!row) return -1;
    return snmp_oid_compare(row->oid_index.oids, row->oid_index.len, compareto, compareto_len);
}

int netsnmp_tdata_compare_idx(netsnmp_tdata_row *row, netsnmp_variable_list *indexes)
{
    oid buf[MAX_OID_LEN];
    size_t len;
    if (build_oid_noalloc(buf, MAX_OID_LEN, &len, NULL, 0, indexes) != SNMPERR_SUCCESS) return -1;
    return netsnmp_tdata_compare_oid(row, buf, len);
}

int netsnmp_tdata_compare_subtree_oid(netsnmp_tdata_row *row, oid *compareto, size_t compareto_len)
{
    if (!row) return -1;
    return snmp_oidsubtree_compare(row->oid_index.oids, row->oid_index.len, compareto, compareto_len);
}

int netsnmp_tdata_compare_subtree_idx(netsnmp_tdata_row *row, netsnmp_variable_list *indexes)
{
    oid buf[MAX_OID_LEN];
    size_t len;
    if (build_oid_noalloc(buf, MAX_OID_LEN, &len, NULL, 0, indexes) != SNMPERR_SUCCESS) return -1;
    return netsnmp_tdata_compare_subtree_oid(row, buf, len);
}

netsnmp_tdata *netsnmp_tdata_extract_table(netsnmp_request_info *request)
{
    return (netsnmp_tdata *)netsnmp_request_get_list_data(request, TABLE_TDATA_TABLE);
}

netsnmp_container *netsnmp_tdata_extract_container(netsnmp_request_info *request)
{
    netsnmp_tdata *t = netsnmp_tdata_extract_table(request);
    return t ? t->container : NULL;
}

netsnmp_tdata_row *netsnmp_tdata_extract_row(netsnmp_request_info *request)
{
    return (netsnmp_tdata_row *)netsnmp_request_get_list_data(request, TABLE_TDATA_ROW);
}

void *netsnmp_tdata_extract_entry(netsnmp_request_info *request)
{
    netsnmp_tdata_row *r = netsnmp_tdata_extract_row(request);
    return r ? r->data : NULL;
}

void netsnmp_insert_tdata_row(netsnmp_request_info *request, netsnmp_tdata_row *row)
{
    if (!request) return;
    netsnmp_request_remove_list_data(request, TABLE_TDATA_ROW);
    netsnmp_request_add_list_data(request, netsnmp_create_data_list(TABLE_TDATA_ROW, row, NULL));
}

void netsnmp_remove_tdata_row(netsnmp_request_info *request, netsnmp_tdata_row *row)
{
    netsnmp_tdata *t;
    if (!request) return;
    t = netsnmp_tdata_extract_table(request);
    if (t && row) netsnmp_tdata_remove_row(t, row);
    netsnmp_request_remove_list_data(request, TABLE_TDATA_ROW);
}

static int ns_tdata_helper(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                           netsnmp_request_info *requests)
{
    netsnmp_tdata *table = (netsnmp_tdata *)handler->myvoid;
    netsnmp_request_info *r;
    int ret = SNMP_ERR_NOERROR, rr, save = reqinfo->mode;
    if (reqinfo->mode == MODE_GET_STASH) {
        netsnmp_table_registration_info *tab = netsnmp_find_table_registration_info(reginfo);
        netsnmp_tdata_row *row;
        for (row = netsnmp_tdata_row_first(table); row; row = netsnmp_tdata_row_next(table, row))
            ns_stash_row(handler, reginfo, reqinfo, tab, row->oid_index.oids, row->oid_index.len, TABLE_TDATA_ROW, row, TABLE_TDATA_TABLE, table);
        return SNMP_ERR_NOERROR;
    }
    for (r = requests; r; r = r->next) {
        netsnmp_table_request_info *t = netsnmp_extract_table_info(r);
        netsnmp_tdata_row *row = NULL;
        if (r->processed || !t) continue;
        switch (reqinfo->mode) {
        case MODE_GETNEXT:
        case MODE_GETBULK:
            row = t->index_oid_len ? netsnmp_tdata_row_next_byoid(table, t->index_oid, t->index_oid_len) : netsnmp_tdata_row_first(table);
            if (!row) continue;
            ns_point_to_row(reginfo, r, t, row->oid_index.oids, row->oid_index.len);
            break;
        case MODE_GET:
            row = netsnmp_tdata_row_get_byoid(table, t->index_oid, t->index_oid_len);
            if (!row) {
                netsnmp_set_request_error(reqinfo, r, SNMP_NOSUCHINSTANCE);
                continue;
            }
            break;
        default:
            row = netsnmp_tdata_row_get_byoid(table, t->index_oid, t->index_oid_len);
            break;
        }
        netsnmp_request_remove_list_data(r, TABLE_TDATA_TABLE);
        netsnmp_request_add_list_data(r, netsnmp_create_data_list(TABLE_TDATA_TABLE, table, NULL));
        netsnmp_request_remove_list_data(r, TABLE_TDATA_ROW);
        if (row) netsnmp_request_add_list_data(r, netsnmp_create_data_list(TABLE_TDATA_ROW, row, NULL));
        if (MODE_IS_GET(reqinfo->mode)) {
            reqinfo->mode = MODE_GET;
            rr = netsnmp_call_next_handler_one_request(handler, reginfo, reqinfo, r);
            reqinfo->mode = save;
            if (rr != SNMP_ERR_NOERROR) ret = rr;
        }
    }
    if (MODE_IS_SET(reqinfo->mode)) return netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
    return ret;
}

netsnmp_mib_handler *netsnmp_get_tdata_handler(netsnmp_tdata *table)
{
    netsnmp_mib_handler *h;
    if (!table) {
        snmp_log(LOG_INFO, "netsnmp_get_tdata_handler(NULL) called\n");
        return NULL;
    }
    h = netsnmp_create_handler(TABLE_TDATA_NAME, ns_tdata_helper);
    if (h) h->myvoid = table;
    return h;
}

int netsnmp_tdata_register(netsnmp_handler_registration *reginfo, netsnmp_tdata *table, netsnmp_table_registration_info *table_info)
{
    netsnmp_mib_handler *h = netsnmp_get_tdata_handler(table);
    if (!h || !reginfo) return MIB_REGISTRATION_FAILED;
    netsnmp_inject_handler(reginfo, h);
    return netsnmp_register_table(reginfo, table_info);
}

int netsnmp_tdata_unregister(netsnmp_handler_registration *reginfo) { return netsnmp_unregister_table(reginfo); }

/* ------------------------------------------------------------------ table_iterator.h */
struct ns_it_ctx {
    void *ctx;
    netsnmp_iterator_info *ii;
};

static void ns_it_ctx_free(void *p)
{
    struct ns_it_ctx *c = (struct ns_it_ctx *)p;
    if (!c) return;
    if (c->ctx && c->ii && c->ii->free_data_context) c->ii->free_data_context(c->ctx, c->ii);
    free(c);
}

void *netsnmp_extract_iterator_context(netsnmp_request_info *request)
{
    struct ns_it_ctx *c = (struct ns_it_ctx *)netsnmp_request_get_list_data(request, TABLE_ITERATOR_NAME);
    return c ? c->ctx : NULL;
}

void netsnmp_insert_iterator_context(netsnmp_request_info *request, void *data)
{
    struct ns_it_ctx *c;
    if (!request) return;
    c = (struct ns_it_ctx *)calloc(1, sizeof(*c));
    if (!c) return;
    c->ctx = data;
    netsnmp_request_remove_list_data(request, TABLE_ITERATOR_NAME);
    netsnmp_request_add_list_data(request, netsnmp_create_data_list(TABLE_ITERATOR_NAME, c, ns_it_ctx_free));
}

/* percorre as linhas do iterador; fn decide se para (retorna 1) */
typedef int (*ns_it_visit)(void *arg, const oid *idx, size_t len, void *loopctx, void *datactx, netsnmp_iterator_info *ii);

static void ns_it_walk(netsnmp_iterator_info *ii, ns_it_visit fn, void *arg)
{
    void *loop = NULL, *data = NULL;
    netsnmp_variable_list *tmpl, *idx;
    oid buf[MAX_OID_LEN];
    size_t len;
    int guard = 0;
    if (!ii || !ii->get_first_data_point || !ii->get_next_data_point) return;
    tmpl = snmp_clone_varbind(ii->indexes ? ii->indexes : (ii->table_reginfo ? ii->table_reginfo->indexes : NULL));
    idx = ii->get_first_data_point(&loop, &data, tmpl, ii);
    while (idx && guard++ < 10000000) {
        if (build_oid_noalloc(buf, MAX_OID_LEN, &len, NULL, 0, idx) == SNMPERR_SUCCESS && fn(arg, buf, len, loop, data, ii)) break;
        idx = ii->get_next_data_point(&loop, &data, idx, ii);
    }
    if (ii->free_loop_context_at_end && loop) ii->free_loop_context_at_end(loop, ii);
    else if (ii->free_loop_context && loop) ii->free_loop_context(loop, ii);
    snmp_free_varbind(tmpl);
}

struct ns_it_find {
    const oid *key;
    size_t keylen;
    int mode; /* 0 igual, 1 o menor maior que a chave, 2 primeira, 3 depois do contexto, 4 contexto igual, 5 contar */
    void *want;
    int seen;
    oid best[MAX_OID_LEN];
    size_t bestlen;
    void *ctx;
    int found;
    int count;
};

static void *ns_it_make(void *loop, void *data, netsnmp_iterator_info *ii)
{
    if (ii->make_data_context) return ii->make_data_context(loop, ii);
    return data;
}

static int ns_it_visit_find(void *arg, const oid *idx, size_t len, void *loop, void *data, netsnmp_iterator_info *ii)
{
    struct ns_it_find *f = (struct ns_it_find *)arg;
    switch (f->mode) {
    case 0:
        if (!snmp_oid_compare(idx, len, f->key, f->keylen)) {
            f->ctx = ns_it_make(loop, data, ii);
            f->found = 1;
            memcpy(f->best, idx, len * sizeof(oid));
            f->bestlen = len;
            return 1;
        }
        return 0;
    case 1:
        if ((!f->keylen || snmp_oid_compare(idx, len, f->key, f->keylen) > 0) &&
            (!f->found || snmp_oid_compare(idx, len, f->best, f->bestlen) < 0)) {
            if (f->found && ii->make_data_context && ii->free_data_context && f->ctx) ii->free_data_context(f->ctx, ii);
            f->ctx = ns_it_make(loop, data, ii);
            f->found = 1;
            memcpy(f->best, idx, len * sizeof(oid));
            f->bestlen = len;
            if (ii->flags & NETSNMP_ITERATOR_FLAG_SORTED) return 1;
        }
        return 0;
    case 2:
        f->ctx = ns_it_make(loop, data, ii);
        f->found = 1;
        return 1;
    case 3:
        if (f->seen) {
            f->ctx = ns_it_make(loop, data, ii);
            f->found = 1;
            return 1;
        }
        if (data == f->want) f->seen = 1;
        return 0;
    case 4:
        if (data == f->want) {
            f->ctx = data;
            f->found = 1;
            return 1;
        }
        return 0;
    default:
        f->count++;
        return 0;
    }
}

static void *ns_it_find_run(netsnmp_iterator_info *ii, int mode, const oid *key, size_t keylen, void *want)
{
    struct ns_it_find f;
    memset(&f, 0, sizeof(f));
    f.mode = mode;
    f.key = key;
    f.keylen = keylen;
    f.want = want;
    ns_it_walk(ii, ns_it_visit_find, &f);
    return f.found ? f.ctx : NULL;
}

void *netsnmp_iterator_row_first(netsnmp_iterator_info *ii) { return ns_it_find_run(ii, 2, NULL, 0, NULL); }

void *netsnmp_iterator_row_get(netsnmp_iterator_info *ii, void *row) { return ns_it_find_run(ii, 4, NULL, 0, row); }

void *netsnmp_iterator_row_next(netsnmp_iterator_info *ii, void *row) { return ns_it_find_run(ii, 3, NULL, 0, row); }

void *netsnmp_iterator_row_get_byoid(netsnmp_iterator_info *ii, oid *instance, size_t len)
{
    return ns_it_find_run(ii, 0, instance, len, NULL);
}

void *netsnmp_iterator_row_next_byoid(netsnmp_iterator_info *ii, oid *instance, size_t len)
{
    return ns_it_find_run(ii, 1, instance, len, NULL);
}

void *netsnmp_iterator_row_get_byidx(netsnmp_iterator_info *ii, netsnmp_variable_list *indexes)
{
    oid buf[MAX_OID_LEN];
    size_t len;
    if (build_oid_noalloc(buf, MAX_OID_LEN, &len, NULL, 0, indexes) != SNMPERR_SUCCESS) return NULL;
    return netsnmp_iterator_row_get_byoid(ii, buf, len);
}

void *netsnmp_iterator_row_next_byidx(netsnmp_iterator_info *ii, netsnmp_variable_list *indexes)
{
    oid buf[MAX_OID_LEN];
    size_t len;
    if (build_oid_noalloc(buf, MAX_OID_LEN, &len, NULL, 0, indexes) != SNMPERR_SUCCESS) return NULL;
    return netsnmp_iterator_row_next_byoid(ii, buf, len);
}

int netsnmp_iterator_row_count(netsnmp_iterator_info *ii)
{
    struct ns_it_find f;
    memset(&f, 0, sizeof(f));
    f.mode = 5;
    ns_it_walk(ii, ns_it_visit_find, &f);
    return f.count;
}

void netsnmp_iterator_delete_table(netsnmp_iterator_info *iinfo)
{
    if (!iinfo) return;
    if (iinfo->indexes) snmp_free_varbind(iinfo->indexes);
    netsnmp_table_registration_info_free(iinfo->table_reginfo);
    free(iinfo);
}

struct ns_it_stash {
    netsnmp_mib_handler *handler;
    netsnmp_handler_registration *reginfo;
    netsnmp_agent_request_info *reqinfo;
    netsnmp_table_registration_info *tab;
};

static int ns_it_visit_stash(void *arg, const oid *idx, size_t len, void *loop, void *data, netsnmp_iterator_info *ii)
{
    struct ns_it_stash *s = (struct ns_it_stash *)arg;
    struct ns_it_ctx c;
    c.ctx = ns_it_make(loop, data, ii);
    c.ii = ii;
    ns_stash_row(s->handler, s->reginfo, s->reqinfo, s->tab, idx, len, TABLE_ITERATOR_NAME, &c, NULL, NULL);
    if (ii->make_data_context && ii->free_data_context && c.ctx) ii->free_data_context(c.ctx, ii);
    return 0;
}

static int ns_iterator_helper(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                              netsnmp_request_info *requests)
{
    netsnmp_iterator_info *ii = (netsnmp_iterator_info *)handler->myvoid;
    netsnmp_request_info *r;
    int ret = SNMP_ERR_NOERROR, rr, save = reqinfo->mode;
    if (!ii) return SNMP_ERR_GENERR;
    if (reqinfo->mode == MODE_GET_STASH) {
        struct ns_it_stash s;
        s.handler = handler;
        s.reginfo = reginfo;
        s.reqinfo = reqinfo;
        s.tab = ii->table_reginfo;
        ns_it_walk(ii, ns_it_visit_stash, &s);
        return SNMP_ERR_NOERROR;
    }
    for (r = requests; r; r = r->next) {
        netsnmp_table_request_info *t = netsnmp_extract_table_info(r);
        struct ns_it_find f;
        struct ns_it_ctx *c;
        if (r->processed || !t) continue;
        memset(&f, 0, sizeof(f));
        f.key = t->index_oid;
        f.keylen = t->index_oid_len;
        f.mode = (reqinfo->mode == MODE_GETNEXT || reqinfo->mode == MODE_GETBULK) ? 1 : 0;
        ns_it_walk(ii, ns_it_visit_find, &f);
        if (!f.found) {
            if (reqinfo->mode == MODE_GET) netsnmp_set_request_error(reqinfo, r, SNMP_NOSUCHINSTANCE);
            if (!MODE_IS_SET(reqinfo->mode)) continue;
        } else if (f.mode == 1) {
            ns_point_to_row(reginfo, r, t, f.best, f.bestlen);
        }
        c = (struct ns_it_ctx *)calloc(1, sizeof(*c));
        if (c) {
            c->ctx = f.found ? f.ctx : NULL;
            /* só o contexto criado por make_data_context é nosso para liberar */
            c->ii = ii->make_data_context ? ii : NULL;
            netsnmp_request_remove_list_data(r, TABLE_ITERATOR_NAME);
            netsnmp_request_add_list_data(r, netsnmp_create_data_list(TABLE_ITERATOR_NAME, c, ns_it_ctx_free));
        }
        if (MODE_IS_GET(reqinfo->mode)) {
            reqinfo->mode = MODE_GET;
            rr = netsnmp_call_next_handler_one_request(handler, reginfo, reqinfo, r);
            reqinfo->mode = save;
            if (rr != SNMP_ERR_NOERROR) ret = rr;
        }
    }
    if (MODE_IS_SET(reqinfo->mode)) return netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
    return ret;
}

netsnmp_mib_handler *netsnmp_get_table_iterator_handler(netsnmp_iterator_info *iinfo)
{
    netsnmp_mib_handler *h;
    if (!iinfo) return NULL;
    h = netsnmp_create_handler(TABLE_ITERATOR_NAME, ns_iterator_helper);
    if (h) h->myvoid = iinfo;
    return h;
}

int netsnmp_register_table_iterator(netsnmp_handler_registration *reginfo, netsnmp_iterator_info *iinfo)
{
    netsnmp_mib_handler *h = netsnmp_get_table_iterator_handler(iinfo);
    if (!h || !reginfo) return MIB_REGISTRATION_FAILED;
    reginfo->modes |= HANDLER_CAN_STASH;
    netsnmp_inject_handler(reginfo, h);
    return netsnmp_register_table(reginfo, iinfo->table_reginfo);
}

/* ------------------------------------------------------------------ table_container.h */
struct ns_ct_info {
    netsnmp_container *container;
    char key_type;
    netsnmp_table_registration_info *tabreq;
};

netsnmp_container *netsnmp_container_table_container_extract(netsnmp_request_info *request)
{
    return (netsnmp_container *)netsnmp_request_get_list_data(request, TABLE_CONTAINER_CONTAINER);
}

void netsnmp_container_table_row_insert(netsnmp_request_info *request, netsnmp_index *row)
{
    if (!request) return;
    netsnmp_request_remove_list_data(request, TABLE_CONTAINER_ROW);
    netsnmp_request_add_list_data(request, netsnmp_create_data_list(TABLE_CONTAINER_ROW, row, NULL));
}

void netsnmp_container_table_row_remove(netsnmp_request_info *request, netsnmp_index *row)
{
    (void)row;
    if (request) netsnmp_request_remove_list_data(request, TABLE_CONTAINER_ROW);
}

static void *ns_ct_key(struct ns_ct_info *ci, netsnmp_table_request_info *t, netsnmp_index *idx)
{
    if (ci->key_type == TABLE_CONTAINER_KEY_NETSNMP_INDEX) {
        idx->oids = t->index_oid;
        idx->len = t->index_oid_len;
        return idx;
    }
    return t->indexes;
}

static int ns_container_table_helper(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                                     netsnmp_request_info *requests)
{
    struct ns_ct_info *ci = (struct ns_ct_info *)handler->myvoid;
    netsnmp_container *c = ci->container;
    netsnmp_request_info *r;
    int ret = SNMP_ERR_NOERROR, rr, save = reqinfo->mode;
    for (r = requests; r; r = r->next) {
        netsnmp_table_request_info *t = netsnmp_extract_table_info(r);
        netsnmp_index idx, *row = NULL;
        if (r->processed || !t) continue;
        switch (reqinfo->mode) {
        case MODE_GETNEXT:
        case MODE_GETBULK:
            row = (netsnmp_index *)c->find_next(c, t->index_oid_len ? ns_ct_key(ci, t, &idx) : NULL);
            if (!row) continue;
            /* as linhas começam por um netsnmp_index com o OID do índice */
            ns_point_to_row(reginfo, r, t, row->oids, row->len);
            break;
        case MODE_GET:
            row = (netsnmp_index *)c->find(c, ns_ct_key(ci, t, &idx));
            if (!row) {
                netsnmp_set_request_error(reqinfo, r, SNMP_NOSUCHINSTANCE);
                continue;
            }
            break;
        default:
            row = (netsnmp_index *)c->find(c, ns_ct_key(ci, t, &idx));
            break;
        }
        netsnmp_request_remove_list_data(r, TABLE_CONTAINER_CONTAINER);
        netsnmp_request_add_list_data(r, netsnmp_create_data_list(TABLE_CONTAINER_CONTAINER, c, NULL));
        if (row) netsnmp_container_table_row_insert(r, row);
        else netsnmp_container_table_row_remove(r, NULL);
        if (MODE_IS_GET(reqinfo->mode)) {
            reqinfo->mode = MODE_GET;
            rr = netsnmp_call_next_handler_one_request(handler, reginfo, reqinfo, r);
            reqinfo->mode = save;
            if (rr != SNMP_ERR_NOERROR) ret = rr;
        }
    }
    if (MODE_IS_SET(reqinfo->mode)) return netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
    return ret;
}

netsnmp_mib_handler *netsnmp_container_table_handler_get(netsnmp_table_registration_info *tabreq, netsnmp_container *container, char key_type)
{
    netsnmp_mib_handler *h;
    struct ns_ct_info *ci;
    if (!tabreq || tabreq->number_indexes > 255) return NULL;
    ci = (struct ns_ct_info *)calloc(1, sizeof(*ci));
    if (!ci) return NULL;
    if (!container) container = netsnmp_container_find("table_container");
    if (!container) {
        free(ci);
        return NULL;
    }
    if (!container->compare) container->compare = netsnmp_compare_netsnmp_index;
    ci->container = container;
    ci->key_type = key_type ? key_type : TABLE_CONTAINER_KEY_NETSNMP_INDEX;
    ci->tabreq = tabreq;
    h = netsnmp_create_handler("table_container", ns_container_table_helper);
    if (!h) {
        free(ci);
        return NULL;
    }
    h->myvoid = ci;
    h->data_free = free;
    return h;
}

int netsnmp_container_table_register(netsnmp_handler_registration *reginfo, netsnmp_table_registration_info *tabreq, netsnmp_container *container,
                                     char key_type)
{
    netsnmp_mib_handler *h;
    if (!reginfo || !tabreq) return MIB_REGISTRATION_FAILED;
    h = netsnmp_container_table_handler_get(tabreq, container, key_type);
    if (!h) return MIB_REGISTRATION_FAILED;
    netsnmp_inject_handler(reginfo, h);
    return netsnmp_register_table(reginfo, tabreq);
}

int netsnmp_container_table_unregister(netsnmp_handler_registration *reginfo) { return netsnmp_unregister_table(reginfo); }

/* ------------------------------------------------------------------ table_array.h */
struct ns_ta_info {
    netsnmp_table_registration_info *tabreq;
    netsnmp_table_array_callbacks *cb;
    netsnmp_container *table;
    int group_rows;
};

struct ns_ta_groups {
    int n;
    netsnmp_request_group **g;
};

static void ns_ta_groups_free(void *p)
{
    struct ns_ta_groups *gs = (struct ns_ta_groups *)p;
    int i;
    if (!gs) return;
    for (i = 0; i < gs->n; i++) {
        netsnmp_request_group_item *it = gs->g[i]->list, *n;
        for (; it; it = n) {
            n = it->next;
            free(it);
        }
        free(gs->g[i]->index.oids);
        free(gs->g[i]);
    }
    free(gs->g);
    free(gs);
}

netsnmp_container *netsnmp_extract_array_context(netsnmp_request_info *request)
{
    return (netsnmp_container *)netsnmp_request_get_list_data(request, TABLE_ARRAY_NAME);
}

int netsnmp_table_array_check_row_status(netsnmp_table_array_callbacks *cb, netsnmp_request_group *ag, long *rs_new, long *rs_old)
{
    netsnmp_index *row, *undo;
    if (!cb || !ag || !rs_new) return SNMP_ERR_GENERR;
    row = ag->existing_row;
    undo = ag->undo_info;
    if (ag->row_created) {
        /* linha nova: só createAndGo ou createAndWait */
        if (*rs_new == RS_CREATEANDGO) {
            if (cb->can_activate && !cb->can_activate(undo, row, ag)) return SNMP_ERR_INCONSISTENTVALUE;
            *rs_new = RS_ACTIVE;
        } else if (*rs_new == RS_CREATEANDWAIT) {
            *rs_new = (cb->can_activate && !cb->can_activate(undo, row, ag)) ? RS_NOTREADY : RS_NOTINSERVICE;
        } else {
            return SNMP_ERR_INCONSISTENTVALUE;
        }
        return SNMP_ERR_NOERROR;
    }
    if (!rs_old) return SNMP_ERR_GENERR;
    switch (*rs_new) {
    case RS_ACTIVE:
        if (*rs_old != RS_ACTIVE && cb->can_activate && !cb->can_activate(undo, row, ag)) return SNMP_ERR_INCONSISTENTVALUE;
        break;
    case RS_NOTINSERVICE:
        if (*rs_old == RS_ACTIVE && cb->can_deactivate && !cb->can_deactivate(undo, row, ag)) return SNMP_ERR_INCONSISTENTVALUE;
        break;
    case RS_DESTROY:
        if (*rs_old == RS_ACTIVE && cb->can_deactivate && !cb->can_deactivate(undo, row, ag)) return SNMP_ERR_INCONSISTENTVALUE;
        if (cb->can_delete && !cb->can_delete(undo, row, ag)) return SNMP_ERR_INCONSISTENTVALUE;
        ag->row_deleted = 1;
        break;
    case RS_CREATEANDGO:
    case RS_CREATEANDWAIT:
    case RS_NOTREADY:
    default:
        return SNMP_ERR_INCONSISTENTVALUE;
    }
    return SNMP_ERR_NOERROR;
}

static struct ns_ta_groups *ns_ta_groups_get(netsnmp_agent_request_info *reqinfo, netsnmp_handler_registration *reginfo, int create)
{
    char key[64];
    struct ns_ta_groups *gs;
    snprintf(key, sizeof(key), "table_array_groups:%p", (void *)reginfo);
    gs = (struct ns_ta_groups *)netsnmp_agent_get_list_data(reqinfo, key);
    if (gs || !create) return gs;
    gs = (struct ns_ta_groups *)calloc(1, sizeof(*gs));
    if (gs) netsnmp_agent_add_list_data(reqinfo, netsnmp_create_data_list(key, gs, ns_ta_groups_free));
    return gs;
}

static void ns_ta_groups_drop(netsnmp_agent_request_info *reqinfo, netsnmp_handler_registration *reginfo)
{
    char key[64];
    snprintf(key, sizeof(key), "table_array_groups:%p", (void *)reginfo);
    netsnmp_agent_remove_list_data(reqinfo, key);
}

static int ns_ta_build_groups(struct ns_ta_info *ti, netsnmp_agent_request_info *reqinfo, netsnmp_handler_registration *reginfo,
                              netsnmp_request_info *requests, struct ns_ta_groups *gs)
{
    netsnmp_request_info *r;
    int i;
    for (r = requests; r; r = r->next) {
        netsnmp_table_request_info *t = netsnmp_extract_table_info(r);
        netsnmp_request_group *g = NULL;
        netsnmp_request_group_item *it;
        if (r->processed || !t) continue;
        for (i = 0; i < gs->n; i++)
            if (!snmp_oid_compare(gs->g[i]->index.oids, gs->g[i]->index.len, t->index_oid, t->index_oid_len)) g = gs->g[i];
        if (!g) {
            netsnmp_request_group **ng = (netsnmp_request_group **)realloc(gs->g, (size_t)(gs->n + 1) * sizeof(*ng));
            if (!ng) return SNMP_ERR_RESOURCEUNAVAILABLE;
            gs->g = ng;
            g = (netsnmp_request_group *)calloc(1, sizeof(*g));
            if (!g) return SNMP_ERR_RESOURCEUNAVAILABLE;
            g->index.oids = (oid *)mos_ns13_memdup(t->index_oid, (t->index_oid_len ? t->index_oid_len : 1) * sizeof(oid));
            g->index.len = t->index_oid_len;
            g->table = ti->table;
            g->existing_row = (netsnmp_index *)ti->table->find(ti->table, &g->index);
            if (!g->existing_row) {
                if (!ti->cb->create_row) {
                    free(g->index.oids);
                    free(g);
                    netsnmp_set_request_error(reqinfo, r, SNMP_ERR_NOCREATION);
                    continue;
                }
                g->undo_info = ti->cb->create_row(&g->index);
                if (!g->undo_info) {
                    free(g->index.oids);
                    free(g);
                    netsnmp_set_request_error(reqinfo, r, SNMP_ERR_NOCREATION);
                    continue;
                }
                g->row_created = 1;
            } else if (ti->cb->duplicate_row) {
                g->undo_info = ti->cb->duplicate_row(g->existing_row);
            }
            gs->g[gs->n++] = g;
        }
        it = (netsnmp_request_group_item *)calloc(1, sizeof(*it));
        if (!it) return SNMP_ERR_RESOURCEUNAVAILABLE;
        it->ri = r;
        it->tri = t;
        it->next = g->list;
        g->list = it;
        netsnmp_request_remove_list_data(r, TABLE_ARRAY_NAME);
        netsnmp_request_add_list_data(r, netsnmp_create_data_list(TABLE_ARRAY_NAME, ti->table, NULL));
    }
    (void)reginfo;
    return SNMP_ERR_NOERROR;
}

static int ns_table_array_helper(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                                 netsnmp_request_info *requests)
{
    struct ns_ta_info *ti = (struct ns_ta_info *)handler->myvoid;
    netsnmp_table_array_callbacks *cb = ti->cb;
    netsnmp_request_info *r;
    struct ns_ta_groups *gs;
    int i, rc;
    if (MODE_IS_GET(reqinfo->mode)) {
        for (r = requests; r; r = r->next) {
            netsnmp_table_request_info *t = netsnmp_extract_table_info(r);
            netsnmp_index idx, *row;
            if (r->processed || !t) continue;
            idx.oids = t->index_oid;
            idx.len = t->index_oid_len;
            if (reqinfo->mode == MODE_GET) {
                row = (netsnmp_index *)ti->table->find(ti->table, &idx);
                if (!row) {
                    netsnmp_set_request_error(reqinfo, r, SNMP_NOSUCHINSTANCE);
                    continue;
                }
            } else {
                row = (netsnmp_index *)ti->table->find_next(ti->table, t->index_oid_len ? &idx : NULL);
                if (!row) continue;
                ns_point_to_row(reginfo, r, t, row->oids, row->len);
            }
            netsnmp_request_remove_list_data(r, TABLE_ARRAY_NAME);
            netsnmp_request_add_list_data(r, netsnmp_create_data_list(TABLE_ARRAY_NAME, ti->table, NULL));
            if (cb->get_value) {
                rc = cb->get_value(r, row, t);
                if (rc != SNMP_ERR_NOERROR) netsnmp_set_request_error(reqinfo, r, rc);
            }
        }
        return SNMP_ERR_NOERROR;
    }
    if (reqinfo->mode == MODE_SET_RESERVE1) {
        ns_ta_groups_drop(reqinfo, reginfo);
        gs = ns_ta_groups_get(reqinfo, reginfo, 1);
        if (!gs) return SNMP_ERR_RESOURCEUNAVAILABLE;
        rc = ns_ta_build_groups(ti, reqinfo, reginfo, requests, gs);
        if (rc != SNMP_ERR_NOERROR) {
            netsnmp_set_all_requests_error(reqinfo, requests, rc);
            return SNMP_ERR_NOERROR;
        }
    }
    gs = ns_ta_groups_get(reqinfo, reginfo, 0);
    if (!gs) return SNMP_ERR_NOERROR;
    for (i = 0; i < gs->n; i++) {
        netsnmp_request_group *g = gs->g[i];
        switch (reqinfo->mode) {
        case MODE_SET_RESERVE1:
            if (cb->set_reserve1) cb->set_reserve1(g);
            break;
        case MODE_SET_RESERVE2:
            if (cb->set_reserve2) cb->set_reserve2(g);
            break;
        case MODE_SET_ACTION:
            if (cb->set_action) cb->set_action(g);
            break;
        case MODE_SET_COMMIT:
            if (cb->set_commit) cb->set_commit(g);
            if (g->row_deleted && g->existing_row) {
                mos_ns13_container_remove(ti->table, g->existing_row);
                if (cb->delete_row) cb->delete_row(g->existing_row);
                g->existing_row = NULL;
            } else if (g->row_created && g->undo_info) {
                /* a linha criada entra na tabela */
                mos_ns13_container_insert(ti->table, g->undo_info);
                g->existing_row = g->undo_info;
                g->undo_info = NULL;
                g->row_created = 0;
            }
            break;
        case MODE_SET_FREE:
            if (cb->set_free) cb->set_free(g);
            if (g->undo_info && cb->delete_row) cb->delete_row(g->undo_info);
            g->undo_info = NULL;
            break;
        case MODE_SET_UNDO:
            if (cb->set_undo) cb->set_undo(g);
            if (g->undo_info) {
                if (!g->row_created && g->existing_row && cb->row_copy) cb->row_copy(g->existing_row, g->undo_info);
                if (cb->delete_row) cb->delete_row(g->undo_info);
            }
            g->undo_info = NULL;
            break;
        }
    }
    if (reqinfo->mode == MODE_SET_FREE || reqinfo->mode == MODE_SET_UNDO) ns_ta_groups_drop(reqinfo, reginfo);
    return SNMP_ERR_NOERROR;
}

int netsnmp_table_array_register(netsnmp_handler_registration *reginfo, netsnmp_table_registration_info *tabreq, netsnmp_table_array_callbacks *cb,
                                 netsnmp_container *container, int group_rows)
{
    struct ns_ta_info *ti;
    netsnmp_mib_handler *h;
    if (!reginfo || !tabreq || !cb) return MIB_REGISTRATION_FAILED;
    ti = (struct ns_ta_info *)calloc(1, sizeof(*ti));
    if (!ti) return MIB_REGISTRATION_FAILED;
    if (!container) container = cb->container;
    if (!container) container = netsnmp_container_find("table_array");
    if (!container) {
        free(ti);
        return MIB_REGISTRATION_FAILED;
    }
    if (!container->compare) container->compare = netsnmp_compare_netsnmp_index;
    cb->container = container;
    ti->tabreq = tabreq;
    ti->cb = cb;
    ti->table = container;
    ti->group_rows = group_rows;
    h = netsnmp_create_handler(TABLE_ARRAY_NAME, ns_table_array_helper);
    if (!h) {
        free(ti);
        return MIB_REGISTRATION_FAILED;
    }
    h->myvoid = ti;
    h->data_free = free;
    netsnmp_inject_handler(reginfo, h);
    return netsnmp_register_table(reginfo, tabreq);
}

int netsnmp_table_container_register(netsnmp_handler_registration *reginfo, netsnmp_table_registration_info *tabreq, netsnmp_table_array_callbacks *cb,
                                     netsnmp_container *container, int group_rows)
{
    return netsnmp_table_array_register(reginfo, tabreq, cb, container, group_rows);
}
