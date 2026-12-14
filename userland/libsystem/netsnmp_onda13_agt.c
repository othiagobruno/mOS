/*
 * mOS libSystem — libnetsnmpagent.25: o núcleo do agente. Handlers (agent_handler.h), registro de
 * subárvores por contexto (agent_registry.h), processamento de GET, GETNEXT, GETBULK e SET em fases
 * (snmp_agent.h), índices (agent_index.h), sysORTable, leitura de configuração, módulos, a API antiga
 * (old_api.h), o handler nulo e as notificações (agent_trap.h). Escrito a partir das assinaturas do SDK.
 *
 * O registro guarda, por contexto, segmentos [início, fim) que não se sobrepõem, cada um com a pilha das
 * registrações que o cobrem (a do topo responde). Um registro novo parte os segmentos que cruza.
 */
#include "netsnmp_onda13.h"

typedef void (*ns_sighandler_t)(int);
ns_sighandler_t signal(int sig, ns_sighandler_t fn);

/* ------------------------------------------------------------------ handlers */
netsnmp_mib_handler *netsnmp_create_handler(const char *name, Netsnmp_Node_Handler *handler_access_method)
{
    netsnmp_mib_handler *h = (netsnmp_mib_handler *)calloc(1, sizeof(*h));
    if (!h) return NULL;
    h->access_method = handler_access_method;
    if (name) {
        h->handler_name = mos_ns13_strdup(name);
        if (!h->handler_name) {
            free(h);
            return NULL;
        }
    }
    return h;
}

netsnmp_handler_registration *netsnmp_handler_registration_create(const char *name, netsnmp_mib_handler *handler, const oid *reg_oid, size_t reg_oid_len,
                                                                  int modes)
{
    netsnmp_handler_registration *r = (netsnmp_handler_registration *)calloc(1, sizeof(*r));
    if (!r) return NULL;
    r->modes = modes ? modes : HANDLER_CAN_DEFAULT;
    r->handler = handler;
    r->priority = DEFAULT_MIB_PRIORITY;
    if (name) r->handlerName = mos_ns13_strdup(name);
    if (reg_oid && reg_oid_len) {
        r->rootoid = (oid *)mos_ns13_memdup(reg_oid, reg_oid_len * sizeof(oid));
        r->rootoid_len = reg_oid_len;
    }
    return r;
}

netsnmp_handler_registration *netsnmp_create_handler_registration(const char *name, Netsnmp_Node_Handler *handler_access_method, const oid *reg_oid,
                                                                  size_t reg_oid_len, int modes)
{
    netsnmp_mib_handler *h = netsnmp_create_handler(name, handler_access_method);
    netsnmp_handler_registration *r;
    if (!h) return NULL;
    r = netsnmp_handler_registration_create(name, h, reg_oid, reg_oid_len, modes);
    if (!r) netsnmp_handler_free(h);
    return r;
}

void netsnmp_handler_free(netsnmp_mib_handler *handler)
{
    while (handler) {
        netsnmp_mib_handler *n = handler->next;
        if (handler->data_free && handler->myvoid) handler->data_free(handler->myvoid);
        free(handler->handler_name);
        free(handler);
        handler = n;
    }
}

netsnmp_mib_handler *netsnmp_handler_dup(netsnmp_mib_handler *handler)
{
    netsnmp_mib_handler *h;
    if (!handler) return NULL;
    h = netsnmp_create_handler(handler->handler_name, handler->access_method);
    if (!h) return NULL;
    /* os dados são do handler original: a cópia aponta para eles sem os liberar */
    h->myvoid = handler->myvoid;
    h->flags = handler->flags;
    if (handler->next) {
        h->next = netsnmp_handler_dup(handler->next);
        if (!h->next) {
            netsnmp_handler_free(h);
            return NULL;
        }
        h->next->prev = h;
    }
    return h;
}

void netsnmp_handler_registration_free(netsnmp_handler_registration *reginfo)
{
    if (!reginfo) return;
    netsnmp_handler_free(reginfo->handler);
    free(reginfo->handlerName);
    free(reginfo->contextName);
    free(reginfo->rootoid);
    free(reginfo);
}

netsnmp_handler_registration *netsnmp_handler_registration_dup(netsnmp_handler_registration *reg)
{
    netsnmp_handler_registration *r;
    if (!reg) return NULL;
    r = (netsnmp_handler_registration *)calloc(1, sizeof(*r));
    if (!r) return NULL;
    *r = *reg;
    r->handlerName = reg->handlerName ? mos_ns13_strdup(reg->handlerName) : NULL;
    r->contextName = reg->contextName ? mos_ns13_strdup(reg->contextName) : NULL;
    r->rootoid = reg->rootoid ? (oid *)mos_ns13_memdup(reg->rootoid, reg->rootoid_len * sizeof(oid)) : NULL;
    r->handler = netsnmp_handler_dup(reg->handler);
    if ((reg->handlerName && !r->handlerName) || (reg->rootoid && !r->rootoid) || (reg->handler && !r->handler)) {
        netsnmp_handler_registration_free(r);
        return NULL;
    }
    return r;
}

int netsnmp_inject_handler_before(netsnmp_handler_registration *reginfo, netsnmp_mib_handler *handler, const char *before_what)
{
    netsnmp_mib_handler *h, *last;
    if (!reginfo || !handler) return SNMP_ERR_GENERR;
    for (last = handler; last->next; last = last->next)
        ;
    if (!reginfo->handler) {
        reginfo->handler = handler;
        return SNMPERR_SUCCESS;
    }
    if (before_what) {
        for (h = reginfo->handler; h; h = h->next)
            if (h->handler_name && !strcmp(h->handler_name, before_what)) break;
        if (!h) {
            snmp_log(LOG_ERR, "injectHandler: handler %s not found in %s\n", before_what, reginfo->handlerName ? reginfo->handlerName : "");
            return SNMP_ERR_GENERR;
        }
        last->next = h;
        handler->prev = h->prev;
        if (h->prev) h->prev->next = handler;
        else reginfo->handler = handler;
        h->prev = last;
        return SNMPERR_SUCCESS;
    }
    last->next = reginfo->handler;
    reginfo->handler->prev = last;
    reginfo->handler = handler;
    return SNMPERR_SUCCESS;
}

int netsnmp_inject_handler(netsnmp_handler_registration *reginfo, netsnmp_mib_handler *handler)
{
    return netsnmp_inject_handler_before(reginfo, handler, NULL);
}

netsnmp_mib_handler *netsnmp_find_handler_by_name(netsnmp_handler_registration *reginfo, const char *name)
{
    netsnmp_mib_handler *h;
    if (!reginfo || !name) return NULL;
    for (h = reginfo->handler; h; h = h->next)
        if (h->handler_name && !strcmp(h->handler_name, name)) return h;
    return NULL;
}

void *netsnmp_find_handler_data_by_name(netsnmp_handler_registration *reginfo, const char *name)
{
    netsnmp_mib_handler *h = netsnmp_find_handler_by_name(reginfo, name);
    return h ? h->myvoid : NULL;
}

int netsnmp_call_handler(netsnmp_mib_handler *next_handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                         netsnmp_request_info *requests)
{
    int ret;
    if (!next_handler || !reginfo || !reqinfo || !requests) {
        snmp_log(LOG_ERR, "netsnmp_call_handler() called illegally\n");
        return SNMP_ERR_GENERR;
    }
    do {
        if (!next_handler->access_method) {
            snmp_log(LOG_ERR, "no access method specified in handler %s.\n", next_handler->handler_name ? next_handler->handler_name : "");
            return SNMP_ERR_GENERR;
        }
        ret = next_handler->access_method(next_handler, reginfo, reqinfo, requests);
        if (!(next_handler->flags & MIB_HANDLER_AUTO_NEXT)) break;
        if (next_handler->flags & MIB_HANDLER_AUTO_NEXT_OVERRIDE_ONCE) {
            next_handler->flags &= ~MIB_HANDLER_AUTO_NEXT_OVERRIDE_ONCE;
            break;
        }
        next_handler = next_handler->next;
    } while (next_handler);
    return ret;
}

int netsnmp_call_handlers(netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo, netsnmp_request_info *requests)
{
    netsnmp_request_info *r;
    int status;
    if (!reginfo || !reqinfo || !requests) return SNMP_ERR_GENERR;
    if (!reginfo->handler) {
        snmp_log(LOG_ERR, "no handler specified.\n");
        return SNMP_ERR_GENERR;
    }
    switch (reqinfo->mode) {
    case MODE_GETBULK:
    case MODE_GET:
    case MODE_GETNEXT:
        if (!(reginfo->modes & HANDLER_CAN_GETANDGETNEXT)) return SNMP_ERR_NOERROR;
        break;
    case MODE_SET_RESERVE1:
    case MODE_SET_RESERVE2:
    case MODE_SET_ACTION:
    case MODE_SET_COMMIT:
    case MODE_SET_FREE:
    case MODE_SET_UNDO:
        if (!(reginfo->modes & HANDLER_CAN_SET)) {
            for (r = requests; r; r = r->next) netsnmp_set_request_error(reqinfo, r, SNMP_ERR_NOTWRITABLE);
            return SNMP_ERR_NOERROR;
        }
        break;
    case MODE_GET_STASH:
        if (!(reginfo->modes & HANDLER_CAN_STASH)) return SNMP_ERR_NOERROR;
        break;
    default:
        snmp_log(LOG_ERR, "unknown mode in netsnmp_call_handlers! bug!\n");
        return SNMP_ERR_GENERR;
    }
    status = netsnmp_call_handler(reginfo->handler, reginfo, reqinfo, requests);
    return status;
}

int netsnmp_call_next_handler(netsnmp_mib_handler *current, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                              netsnmp_request_info *requests)
{
    if (!current || !reginfo || !reqinfo || !requests) {
        snmp_log(LOG_ERR, "netsnmp_call_next_handler() called illegally\n");
        return SNMP_ERR_GENERR;
    }
    return netsnmp_call_handler(current->next, reginfo, reqinfo, requests);
}

int netsnmp_call_next_handler_one_request(netsnmp_mib_handler *current, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                                          netsnmp_request_info *requests)
{
    netsnmp_request_info *save;
    int ret;
    if (!requests) return SNMP_ERR_GENERR;
    save = requests->next;
    requests->next = NULL;
    ret = netsnmp_call_next_handler(current, reginfo, reqinfo, requests);
    requests->next = save;
    return ret;
}

netsnmp_delegated_cache *netsnmp_create_delegated_cache(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo,
                                                        netsnmp_agent_request_info *reqinfo, netsnmp_request_info *requests, void *localinfo)
{
    netsnmp_delegated_cache *d = (netsnmp_delegated_cache *)calloc(1, sizeof(*d));
    if (!d) return NULL;
    d->transaction_id = (reqinfo && reqinfo->asp && reqinfo->asp->pdu) ? (int)reqinfo->asp->pdu->transid : 0;
    d->handler = handler;
    d->reginfo = reginfo;
    d->reqinfo = reqinfo;
    d->requests = requests;
    d->localinfo = localinfo;
    return d;
}

netsnmp_delegated_cache *netsnmp_handler_check_cache(netsnmp_delegated_cache *dcache)
{
    if (!dcache) return NULL;
    return netsnmp_check_transaction_id(dcache->transaction_id) == SNMPERR_SUCCESS ? dcache : NULL;
}

void netsnmp_free_delegated_cache(netsnmp_delegated_cache *dcache) { free(dcache); }

void netsnmp_handler_mark_requests_as_delegated(netsnmp_request_info *requests, int isdelegated)
{
    for (; requests; requests = requests->next) requests->delegated = isdelegated;
}

void netsnmp_request_add_list_data(netsnmp_request_info *request, netsnmp_data_list *node)
{
    if (request) netsnmp_add_list_data(&request->parent_data, node);
}

void *netsnmp_request_get_list_data(netsnmp_request_info *request, const char *name)
{
    return request ? netsnmp_get_list_data(request->parent_data, name) : NULL;
}

int netsnmp_request_remove_list_data(netsnmp_request_info *request, const char *name)
{
    if (!request) return 1;
    return netsnmp_remove_list_node(&request->parent_data, name);
}

void netsnmp_free_request_data_set(netsnmp_request_info *request)
{
    if (request) netsnmp_free_list_data(request->parent_data);
}

void netsnmp_free_request_data_sets(netsnmp_request_info *request)
{
    if (request && request->parent_data) {
        netsnmp_free_all_list_data(request->parent_data);
        request->parent_data = NULL;
    }
}

/* handlers com nome, para o injectHandler da configuração */
static netsnmp_data_list *ns_handler_names;

void netsnmp_register_handler_by_name(const char *name, netsnmp_mib_handler *handler)
{
    netsnmp_add_list_data(&ns_handler_names, netsnmp_create_data_list(name, handler, (Netsnmp_Free_List_Data *)netsnmp_handler_free));
}

void netsnmp_clear_handler_list(void)
{
    netsnmp_free_all_list_data(ns_handler_names);
    ns_handler_names = NULL;
}

static void ns_inject_into(netsnmp_subtree *tp, const char *module, netsnmp_mib_handler *handler, const char *before)
{
    for (; tp; tp = tp->next) {
        netsnmp_subtree *c;
        for (c = tp; c; c = c->children)
            if (c->reginfo && c->reginfo->handlerName && !strcmp(c->reginfo->handlerName, module) && !netsnmp_find_handler_by_name(c->reginfo, handler->handler_name)) {
                netsnmp_mib_handler *d = netsnmp_handler_dup(handler);
                if (d && netsnmp_inject_handler_before(c->reginfo, d, before) != SNMPERR_SUCCESS) netsnmp_handler_free(d);
            }
    }
}

static void ns_parse_injectHandler(const char *token, char *cptr)
{
    char hname[256], module[256], before[256];
    netsnmp_mib_handler *h;
    subtree_context_cache *cc;
    (void)token;
    cptr = copy_nword(cptr, hname, sizeof(hname));
    if (!cptr) {
        config_perror("no module name specified");
        return;
    }
    cptr = copy_nword(cptr, module, sizeof(module));
    before[0] = 0;
    if (cptr) copy_nword(cptr, before, sizeof(before));
    h = (netsnmp_mib_handler *)netsnmp_get_list_data(ns_handler_names, hname);
    if (!h) {
        config_perror("no such \"%s\" handler registered.");
        return;
    }
    for (cc = get_top_context_cache(); cc; cc = cc->next) ns_inject_into(cc->first_subtree, module, h, before[0] ? before : NULL);
}

void netsnmp_init_handler_conf(void)
{
    snmpd_register_config_handler("injectHandler", ns_parse_injectHandler, netsnmp_clear_handler_list, "injectHandler NAME INTONAME [BEFORE_OTHER_NAME]");
}

int netsnmp_register_handler_nocallback(netsnmp_handler_registration *reginfo)
{
    if (!reginfo) return SNMP_ERR_GENERR;
    if (!(reginfo->modes & HANDLER_CAN_GETBULK)) netsnmp_inject_handler(reginfo, netsnmp_get_bulk_to_next_handler());
    return netsnmp_register_mib(reginfo->handler ? reginfo->handler->handler_name : NULL, NULL, 0, 0, reginfo->rootoid, reginfo->rootoid_len,
                                reginfo->priority, reginfo->range_subid, reginfo->range_ubound, NULL, reginfo->contextName, reginfo->timeout, 0, reginfo,
                                0);
}

int netsnmp_register_handler(netsnmp_handler_registration *reginfo)
{
    if (!reginfo) return SNMP_ERR_GENERR;
    if (!reginfo->handler) {
        snmp_log(LOG_ERR, "netsnmp_register_handler() called illegally\n");
        return SNMP_ERR_GENERR;
    }
    if (!(reginfo->modes & HANDLER_CAN_GETBULK)) netsnmp_inject_handler(reginfo, netsnmp_get_bulk_to_next_handler());
    return netsnmp_register_mib(reginfo->handler->handler_name, NULL, 0, 0, reginfo->rootoid, reginfo->rootoid_len, reginfo->priority,
                                reginfo->range_subid, reginfo->range_ubound, NULL, reginfo->contextName, reginfo->timeout, 0, reginfo, 1);
}

int netsnmp_unregister_handler(netsnmp_handler_registration *reginfo)
{
    if (!reginfo) return MIB_NO_SUCH_REGISTRATION;
    return unregister_mib_context(reginfo->rootoid, reginfo->rootoid_len, reginfo->priority, reginfo->range_subid, reginfo->range_ubound,
                                  reginfo->contextName);
}

/* ------------------------------------------------------------------ registro de subárvores */
static subtree_context_cache *ns_contexts;
static int ns_lookup_cache_size = 8;

subtree_context_cache *get_top_context_cache(void) { return ns_contexts; }

static subtree_context_cache *ns_context(const char *name, int create)
{
    subtree_context_cache *c;
    if (!name) name = "";
    for (c = ns_contexts; c; c = c->next)
        if (!strcmp(c->context_name, name)) return c;
    if (!create) return NULL;
    c = (subtree_context_cache *)calloc(1, sizeof(*c));
    if (!c) return NULL;
    c->context_name = mos_ns13_strdup(name);
    if (!c->context_name) {
        free(c);
        return NULL;
    }
    c->next = ns_contexts;
    ns_contexts = c;
    return c;
}

/* cache de buscas: os últimos segmentos achados, por contexto */
#define NS_LOOKUP_MAX 32
static struct {
    subtree_context_cache *ctx;
    netsnmp_subtree *seg;
} ns_lookup[NS_LOOKUP_MAX];
static int ns_lookup_pos;

static void ns_lookup_clear(void) { memset(ns_lookup, 0, sizeof(ns_lookup)); }

int netsnmp_get_lookup_cache_size(void) { return ns_lookup_cache_size; }

void netsnmp_set_lookup_cache_size(int newsize)
{
    if (newsize < 0) newsize = 0;
    if (newsize > NS_LOOKUP_MAX) newsize = NS_LOOKUP_MAX;
    ns_lookup_cache_size = newsize;
    ns_lookup_clear();
}

static void ns_subtree_free_one(netsnmp_subtree *s)
{
    if (!s) return;
    free(s->name_a);
    free(s->start_a);
    free(s->end_a);
    free(s->label_a);
    free(s->variables);
    free(s);
}

/* cópia de um nó com outro intervalo: as registrações ficam compartilhadas */
static netsnmp_subtree *ns_subtree_copy(const netsnmp_subtree *s, const oid *start, size_t slen, const oid *end, size_t elen)
{
    netsnmp_subtree *n = (netsnmp_subtree *)calloc(1, sizeof(*n));
    if (!n) return NULL;
    *n = *s;
    n->next = n->prev = n->children = NULL;
    n->name_a = (oid *)mos_ns13_memdup(s->name_a, s->namelen * sizeof(oid));
    n->start_a = (oid *)mos_ns13_memdup(start, slen * sizeof(oid));
    n->end_a = (oid *)mos_ns13_memdup(end, elen * sizeof(oid));
    n->start_len = (u_char)slen;
    n->end_len = (u_char)elen;
    n->label_a = s->label_a ? mos_ns13_strdup(s->label_a) : NULL;
    n->variables = s->variables && s->variables_len ? (struct variable *)mos_ns13_memdup(s->variables, (size_t)s->variables_len * (size_t)s->variables_width) : NULL;
    if (!n->name_a || !n->start_a || !n->end_a) {
        ns_subtree_free_one(n);
        return NULL;
    }
    return n;
}

static void ns_stack_free(netsnmp_subtree *s)
{
    while (s) {
        netsnmp_subtree *n = s->children;
        ns_subtree_free_one(s);
        s = n;
    }
}

/* parte o segmento seg no ponto p: seg fica [início, p) e o novo [p, fim) */
static netsnmp_subtree *ns_split(netsnmp_subtree *seg, const oid *p, size_t plen)
{
    netsnmp_subtree *top = NULL, *last = NULL, *c;
    for (c = seg; c; c = c->children) {
        netsnmp_subtree *n = ns_subtree_copy(c, p, plen, seg->end_a, seg->end_len);
        if (!n) {
            ns_stack_free(top);
            return NULL;
        }
        if (last) last->children = n;
        else top = n;
        last = n;
    }
    for (c = seg; c; c = c->children) {
        oid *ne = (oid *)mos_ns13_memdup(p, plen * sizeof(oid));
        if (!ne) {
            ns_stack_free(top);
            return NULL;
        }
        free(c->end_a);
        c->end_a = ne;
        c->end_len = (u_char)plen;
    }
    top->next = seg->next;
    if (seg->next) seg->next->prev = top;
    top->prev = seg;
    seg->next = top;
    return top;
}

static int ns_seg_contains(const netsnmp_subtree *s, const oid *name, size_t len)
{
    return snmp_oid_compare(name, len, s->start_a, s->start_len) >= 0 && snmp_oid_compare(name, len, s->end_a, s->end_len) < 0;
}

/* põe a registração na pilha do segmento: prioridade menor primeiro, depois a mais específica */
static void ns_stack_insert(netsnmp_subtree *seg, netsnmp_subtree *n)
{
    netsnmp_subtree *c, *prev = NULL;
    for (c = seg; c; prev = c, c = c->children)
        if (n->priority < c->priority || (n->priority == c->priority && n->namelen > c->namelen)) break;
    if (!prev) {
        /* o novo vira o topo: troca o conteúdo para manter os ponteiros da lista */
        netsnmp_subtree tmp = *seg;
        oid *s = n->start_a, *e = n->end_a;
        u_char sl = n->start_len, el = n->end_len;
        *seg = *n;
        seg->next = tmp.next;
        seg->prev = tmp.prev;
        *n = tmp;
        n->next = n->prev = NULL;
        /* os intervalos são iguais; os ponteiros trocados continuam válidos */
        (void)s;
        (void)e;
        (void)sl;
        (void)el;
        seg->children = n;
        return;
    }
    n->children = prev->children;
    prev->children = n;
}

static int ns_load(subtree_context_cache *cc, netsnmp_subtree *proto, const oid *s, size_t slen, const oid *e, size_t elen)
{
    netsnmp_subtree *seg, *prev = NULL, *c;
    oid cur[MAX_OID_LEN];
    size_t curlen;
    /* duplicata: mesma OID, prioridade e intervalo */
    for (seg = cc->first_subtree; seg; seg = seg->next)
        if (ns_seg_contains(seg, s, slen))
            for (c = seg; c; c = c->children)
                if (c->priority == proto->priority && !snmp_oid_compare(c->name_a, c->namelen, proto->name_a, proto->namelen) &&
                    c->range_subid == proto->range_subid)
                    return MIB_DUPLICATE_REGISTRATION;
    /* parte os segmentos que cruzam o início e o fim */
    for (seg = cc->first_subtree; seg; seg = seg->next) {
        if (snmp_oid_compare(seg->start_a, seg->start_len, s, slen) < 0 && ns_seg_contains(seg, s, slen))
            if (!ns_split(seg, s, slen)) return MIB_REGISTRATION_FAILED;
    }
    for (seg = cc->first_subtree; seg; seg = seg->next) {
        if (snmp_oid_compare(seg->start_a, seg->start_len, e, elen) < 0 && snmp_oid_compare(seg->end_a, seg->end_len, e, elen) > 0)
            if (!ns_split(seg, e, elen)) return MIB_REGISTRATION_FAILED;
    }
    /* anda de s até e: cobre os segmentos e preenche os buracos */
    memcpy(cur, s, slen * sizeof(oid));
    curlen = slen;
    seg = cc->first_subtree;
    while (seg && snmp_oid_compare(seg->end_a, seg->end_len, cur, curlen) <= 0) {
        prev = seg;
        seg = seg->next;
    }
    while (snmp_oid_compare(cur, curlen, e, elen) < 0) {
        netsnmp_subtree *n;
        if (seg && !snmp_oid_compare(seg->start_a, seg->start_len, cur, curlen)) {
            n = ns_subtree_copy(proto, seg->start_a, seg->start_len, seg->end_a, seg->end_len);
            if (!n) return MIB_REGISTRATION_FAILED;
            ns_stack_insert(seg, n);
            memcpy(cur, seg->end_a, seg->end_len * sizeof(oid));
            curlen = seg->end_len;
            prev = seg;
            seg = seg->next;
            continue;
        }
        /* buraco de cur até o próximo segmento (ou e) */
        {
            const oid *gend = e;
            size_t gelen = elen;
            if (seg && snmp_oid_compare(seg->start_a, seg->start_len, e, elen) < 0) {
                gend = seg->start_a;
                gelen = seg->start_len;
            }
            n = ns_subtree_copy(proto, cur, curlen, gend, gelen);
            if (!n) return MIB_REGISTRATION_FAILED;
            n->prev = prev;
            n->next = seg;
            if (prev) prev->next = n;
            else cc->first_subtree = n;
            if (seg) seg->prev = n;
            prev = n;
            memcpy(cur, gend, gelen * sizeof(oid));
            curlen = gelen;
        }
    }
    return MIB_REGISTERED_OK;
}

int netsnmp_register_mib(const char *moduleName, struct variable *var, size_t varsize, size_t numvars, oid *mibloc, size_t mibloclen, int priority,
                         int range_subid, oid range_ubound, netsnmp_session *ss, const char *context, int timeout, int flags,
                         netsnmp_handler_registration *reginfo, int perform_callback)
{
    subtree_context_cache *cc;
    netsnmp_subtree proto;
    oid start[MAX_OID_LEN], end[MAX_OID_LEN];
    size_t i, lo, hi;
    int res = MIB_REGISTERED_OK;
    if (!mibloc || !mibloclen || mibloclen >= MAX_OID_LEN) return MIB_REGISTRATION_FAILED;
    if (!reginfo) {
        /* sem registração: é a API antiga, um handler por variável */
        if (var && numvars)
            return netsnmp_register_old_api(moduleName, var, varsize, numvars, mibloc, mibloclen, priority, range_subid, range_ubound, ss, context,
                                            timeout, flags);
        return MIB_REGISTRATION_FAILED;
    }
    if (range_subid < 0 || (size_t)range_subid > mibloclen) return MIB_REGISTRATION_FAILED;
    cc = ns_context(context, 1);
    if (!cc) return MIB_REGISTRATION_FAILED;
    memset(&proto, 0, sizeof(proto));
    proto.name_a = (oid *)mos_ns13_memdup(mibloc, mibloclen * sizeof(oid));
    if (!proto.name_a) return MIB_REGISTRATION_FAILED;
    proto.namelen = (u_char)mibloclen;
    proto.label_a = moduleName ? mos_ns13_strdup(moduleName) : NULL;
    proto.session = ss;
    proto.priority = (u_char)priority;
    proto.timeout = timeout;
    proto.flags = (u_char)(flags | SUBTREE_ATTACHED);
    proto.range_subid = range_subid;
    proto.range_ubound = range_ubound;
    proto.reginfo = reginfo;
    if (var && numvars) {
        proto.variables = var;
        proto.variables_len = (int)numvars;
        proto.variables_width = (int)varsize;
    }
    lo = range_subid ? (size_t)mibloc[range_subid - 1] : 0;
    hi = range_subid ? (size_t)range_ubound : 0;
    if (range_subid && hi < lo) hi = lo;
    for (i = lo; i <= hi && res == MIB_REGISTERED_OK; i++) {
        memcpy(start, mibloc, mibloclen * sizeof(oid));
        if (range_subid) start[range_subid - 1] = (oid)i;
        memcpy(end, start, mibloclen * sizeof(oid));
        end[mibloclen - 1]++;
        res = ns_load(cc, &proto, start, mibloclen, end, mibloclen);
    }
    free(proto.name_a);
    free(proto.label_a);
    ns_lookup_clear();
    if (res == MIB_REGISTERED_OK && perform_callback) {
        struct register_parameters rp;
        memset(&rp, 0, sizeof(rp));
        rp.name = mibloc;
        rp.namelen = mibloclen;
        rp.priority = priority;
        rp.range_subid = range_subid;
        rp.range_ubound = range_ubound;
        rp.timeout = timeout;
        rp.flags = (u_char)flags;
        rp.contextName = context;
        rp.session = ss;
        rp.reginfo = reginfo;
        snmp_call_callbacks(SNMP_CALLBACK_APPLICATION, SNMPD_CALLBACK_REGISTER_OID, &rp);
    }
    return res;
}

int register_mib_context(const char *moduleName, struct variable *var, size_t varsize, size_t numvars, oid *mibloc, size_t mibloclen, int priority,
                         int range_subid, oid range_ubound, netsnmp_session *ss, const char *context, int timeout, int flags)
{
    return netsnmp_register_old_api(moduleName, var, varsize, numvars, mibloc, mibloclen, priority, range_subid, range_ubound, ss, context, timeout,
                                    flags);
}

int register_mib_range(const char *moduleName, struct variable *var, size_t varsize, size_t numvars, oid *mibloc, size_t mibloclen, int priority,
                       int range_subid, oid range_ubound, netsnmp_session *ss)
{
    return register_mib_context(moduleName, var, varsize, numvars, mibloc, mibloclen, priority, range_subid, range_ubound, ss, "", -1, 0);
}

int register_mib_priority(const char *moduleName, struct variable *var, size_t varsize, size_t numvars, oid *mibloc, size_t mibloclen, int priority)
{
    return register_mib_range(moduleName, var, varsize, numvars, mibloc, mibloclen, priority, 0, 0, NULL);
}

int register_mib(const char *moduleName, struct variable *var, size_t varsize, size_t numvars, oid *mibloc, size_t mibloclen)
{
    return register_mib_priority(moduleName, var, varsize, numvars, mibloc, mibloclen, DEFAULT_MIB_PRIORITY);
}

int netsnmp_register_mib_table_row(const char *moduleName, struct variable *var, size_t varsize, size_t numvars, oid *mibloc, size_t mibloclen,
                                   int priority, int var_subid, netsnmp_session *ss, const char *context, int timeout, int flags)
{
    size_t i;
    int rc = MIB_REGISTERED_OK;
    oid loc[MAX_OID_LEN];
    if (!var || !mibloc || var_subid <= 0 || (size_t)var_subid > mibloclen || mibloclen >= MAX_OID_LEN) return MIB_REGISTRATION_FAILED;
    for (i = 0; i < numvars && rc == MIB_REGISTERED_OK; i++) {
        struct variable *vr = (struct variable *)((char *)var + i * varsize);
        memcpy(loc, mibloc, mibloclen * sizeof(oid));
        /* a coluna vem da variável; o resto da linha é o índice registrado */
        loc[var_subid - 1] = vr->name[vr->namelen ? vr->namelen - 1 : 0];
        rc = register_mib_context(moduleName, vr, varsize, 1, loc, mibloclen, priority, 0, 0, ss, context, timeout, flags);
    }
    return rc;
}

static int ns_unregister_match(subtree_context_cache *cc, int (*match)(netsnmp_subtree *, void *), void *arg)
{
    netsnmp_subtree *seg, *nseg;
    netsnmp_handler_registration *freed[64];
    int nfreed = 0, found = 0, i;
    for (seg = cc->first_subtree; seg; seg = nseg) {
        netsnmp_subtree *c, *prev = NULL, *nc;
        nseg = seg->next;
        for (c = seg; c; c = nc) {
            nc = c->children;
            if (!match(c, arg)) {
                prev = c;
                continue;
            }
            found = 1;
            if (c->reginfo) {
                for (i = 0; i < nfreed && freed[i] != c->reginfo; i++)
                    ;
                if (i == nfreed && nfreed < 64) freed[nfreed++] = c->reginfo;
            }
            if (prev) {
                prev->children = nc;
                ns_subtree_free_one(c);
            } else if (nc) {
                /* o topo sai: o próximo da pilha assume o lugar dele na lista */
                nc->next = c->next;
                nc->prev = c->prev;
                if (c->prev) c->prev->next = nc;
                else cc->first_subtree = nc;
                if (c->next) c->next->prev = nc;
                if (seg == c) seg = nc;
                ns_subtree_free_one(c);
            } else {
                if (c->prev) c->prev->next = c->next;
                else cc->first_subtree = c->next;
                if (c->next) c->next->prev = c->prev;
                ns_subtree_free_one(c);
                break;
            }
        }
    }
    for (i = 0; i < nfreed; i++) netsnmp_handler_registration_free(freed[i]);
    ns_lookup_clear();
    return found;
}

struct ns_unreg_arg {
    oid *name;
    size_t len;
    int priority, range_subid;
    oid range_ubound;
};

static int ns_match_unreg(netsnmp_subtree *c, void *a)
{
    struct ns_unreg_arg *u = (struct ns_unreg_arg *)a;
    if (c->priority != (u_char)u->priority) return 0;
    if (c->range_subid != u->range_subid) return 0;
    if (u->range_subid) {
        size_t k;
        if (c->namelen != u->len) return 0;
        for (k = 0; k < u->len; k++)
            if ((int)k != u->range_subid - 1 && c->name_a[k] != u->name[k]) return 0;
        return 1;
    }
    return !snmp_oid_compare(c->name_a, c->namelen, u->name, u->len);
}

int unregister_mib_context(oid *name, size_t len, int priority, int range_subid, oid range_ubound, const char *context)
{
    subtree_context_cache *cc = ns_context(context, 0);
    struct ns_unreg_arg u;
    if (!cc || !name) return MIB_NO_SUCH_REGISTRATION;
    u.name = name;
    u.len = len;
    u.priority = priority;
    u.range_subid = range_subid;
    u.range_ubound = range_ubound;
    if (!ns_unregister_match(cc, ns_match_unreg, &u)) return MIB_NO_SUCH_REGISTRATION;
    {
        struct register_parameters rp;
        memset(&rp, 0, sizeof(rp));
        rp.name = name;
        rp.namelen = len;
        rp.priority = priority;
        rp.range_subid = range_subid;
        rp.range_ubound = range_ubound;
        rp.contextName = context;
        snmp_call_callbacks(SNMP_CALLBACK_APPLICATION, SNMPD_CALLBACK_UNREGISTER_OID, &rp);
    }
    return MIB_UNREGISTERED_OK;
}

int unregister_mib_range(oid *name, size_t len, int priority, int range_subid, oid range_ubound)
{
    return unregister_mib_context(name, len, priority, range_subid, range_ubound, "");
}

int unregister_mib_priority(oid *name, size_t len, int priority) { return unregister_mib_range(name, len, priority, 0, 0); }

int unregister_mib(oid *name, size_t len) { return unregister_mib_priority(name, len, DEFAULT_MIB_PRIORITY); }

struct ns_row_arg {
    oid *loc;
    size_t len;
    int priority, var_subid;
};

static int ns_match_row(netsnmp_subtree *c, void *a)
{
    struct ns_row_arg *r = (struct ns_row_arg *)a;
    size_t k;
    if (c->priority != (u_char)r->priority || c->namelen != r->len) return 0;
    for (k = 0; k < r->len; k++)
        if ((int)k != r->var_subid - 1 && c->name_a[k] != r->loc[k]) return 0;
    return 1;
}

int netsnmp_unregister_mib_table_row(oid *mibloc, size_t mibloclen, int priority, int var_subid, oid range_ubound, const char *context)
{
    subtree_context_cache *cc = ns_context(context, 0);
    struct ns_row_arg r;
    (void)range_ubound;
    if (!cc || !mibloc || var_subid <= 0 || (size_t)var_subid > mibloclen) return MIB_NO_SUCH_REGISTRATION;
    r.loc = mibloc;
    r.len = mibloclen;
    r.priority = priority;
    r.var_subid = var_subid;
    return ns_unregister_match(cc, ns_match_row, &r) ? MIB_UNREGISTERED_OK : MIB_NO_SUCH_REGISTRATION;
}

static int ns_match_session(netsnmp_subtree *c, void *a) { return c->session == (netsnmp_session *)a; }

void unregister_mibs_by_session(netsnmp_session *ss)
{
    subtree_context_cache *cc;
    for (cc = ns_contexts; cc; cc = cc->next) ns_unregister_match(cc, ns_match_session, ss);
}

netsnmp_subtree *netsnmp_subtree_find_first(const char *context_name)
{
    subtree_context_cache *cc = ns_context(context_name, 0);
    return cc ? cc->first_subtree : NULL;
}

netsnmp_subtree *netsnmp_subtree_find_prev(oid *name, size_t len, netsnmp_subtree *subtree, const char *context_name)
{
    netsnmp_subtree *s, *prev = NULL;
    if (!subtree) subtree = netsnmp_subtree_find_first(context_name);
    for (s = subtree; s; s = s->next) {
        if (snmp_oid_compare(name, len, s->start_a, s->start_len) < 0) break;
        prev = s;
    }
    return prev;
}

netsnmp_subtree *netsnmp_subtree_find(oid *name, size_t len, netsnmp_subtree *subtree, const char *context_name)
{
    netsnmp_subtree *s;
    subtree_context_cache *cc = NULL;
    int i;
    if (!subtree) {
        cc = ns_context(context_name, 0);
        if (!cc) return NULL;
        for (i = 0; i < ns_lookup_cache_size; i++)
            if (ns_lookup[i].ctx == cc && ns_lookup[i].seg && ns_seg_contains(ns_lookup[i].seg, name, len)) return ns_lookup[i].seg;
        subtree = cc->first_subtree;
    }
    s = netsnmp_subtree_find_prev(name, len, subtree, context_name);
    if (s && snmp_oid_compare(name, len, s->end_a, s->end_len) < 0) {
        if (cc && ns_lookup_cache_size) {
            ns_lookup[ns_lookup_pos].ctx = cc;
            ns_lookup[ns_lookup_pos].seg = s;
            ns_lookup_pos = (ns_lookup_pos + 1) % ns_lookup_cache_size;
        }
        return s;
    }
    return NULL;
}

netsnmp_subtree *netsnmp_subtree_find_next(oid *name, size_t len, netsnmp_subtree *subtree, const char *context_name)
{
    netsnmp_subtree *s;
    if (!subtree) subtree = netsnmp_subtree_find_first(context_name);
    for (s = subtree; s; s = s->next)
        if (snmp_oid_compare(name, len, s->end_a, s->end_len) < 0) return s;
    return NULL;
}

netsnmp_session *get_session_for_oid(oid *name, size_t len, const char *context_name)
{
    netsnmp_subtree *s = netsnmp_subtree_find_prev(name, len, NULL, context_name);
    for (; s; s = s->children)
        if (s->session) return s->session;
    return NULL;
}

void clear_context(void)
{
    while (ns_contexts) {
        subtree_context_cache *n = ns_contexts->next;
        netsnmp_subtree *s = ns_contexts->first_subtree;
        netsnmp_handler_registration *freed[256];
        int nf = 0, i;
        while (s) {
            netsnmp_subtree *ns = s->next, *c;
            for (c = s; c; c = c->children)
                if (c->reginfo) {
                    for (i = 0; i < nf && freed[i] != c->reginfo; i++)
                        ;
                    if (i == nf && nf < 256) freed[nf++] = c->reginfo;
                }
            ns_stack_free(s);
            s = ns;
        }
        for (i = 0; i < nf; i++) netsnmp_handler_registration_free(freed[i]);
        free((char *)ns_contexts->context_name);
        free(ns_contexts);
        ns_contexts = n;
    }
    ns_lookup_clear();
}

static int ns_detached;

void register_mib_detach(void)
{
    subtree_context_cache *cc;
    netsnmp_subtree *s, *c;
    for (cc = ns_contexts; cc; cc = cc->next)
        for (s = cc->first_subtree; s; s = s->next)
            for (c = s; c; c = c->children) c->flags &= (u_char)~SUBTREE_ATTACHED;
    ns_detached = 1;
}

void register_mib_reattach(void)
{
    subtree_context_cache *cc;
    netsnmp_subtree *s, *c;
    for (cc = ns_contexts; cc; cc = cc->next)
        for (s = cc->first_subtree; s; s = s->next)
            for (c = s; c; c = c->children) {
                struct register_parameters rp;
                c->flags |= SUBTREE_ATTACHED;
                if (c != s) continue;
                memset(&rp, 0, sizeof(rp));
                rp.name = c->name_a;
                rp.namelen = c->namelen;
                rp.priority = c->priority;
                rp.range_subid = c->range_subid;
                rp.range_ubound = c->range_ubound;
                rp.timeout = c->timeout;
                rp.flags = c->flags;
                rp.contextName = cc->context_name;
                rp.session = c->session;
                rp.reginfo = c->reginfo;
                snmp_call_callbacks(SNMP_CALLBACK_APPLICATION, SNMPD_CALLBACK_REGISTER_OID, &rp);
            }
    ns_detached = 0;
}

void setup_tree(void)
{
    /* as três raízes, ccitt(0), iso(1) e joint-iso-ccitt(2), com o handler nulo */
    oid ccitt[1] = {0}, iso[1] = {1}, joint[1] = {2};
    netsnmp_register_null(ccitt, 1);
    netsnmp_register_null(iso, 1);
    netsnmp_register_null(joint, 1);
}

void shutdown_tree(void) { clear_context(); }

/* ------------------------------------------------------------------ acesso (VACM pelas callbacks) */
int in_a_view(oid *name, size_t *namelen, netsnmp_pdu *pdu, int type)
{
    struct view_parameters vp;
    if (pdu->version == SNMP_VERSION_1 && type == ASN_COUNTER64) return VACM_NOTINVIEW;
    vp.pdu = pdu;
    vp.name = name;
    vp.namelen = namelen ? *namelen : 0;
    vp.test = 0;
    vp.errorcode = 0;
    vp.check_subtree = 0;
    switch (pdu->version) {
    case SNMP_VERSION_1:
    case SNMP_VERSION_2c:
    case SNMP_VERSION_3:
        snmp_call_callbacks(SNMP_CALLBACK_APPLICATION, SNMPD_CALLBACK_ACM_CHECK, &vp);
        return vp.errorcode;
    }
    return VACM_NOSECNAME;
}

int check_access(netsnmp_pdu *pdu)
{
    struct view_parameters vp;
    vp.pdu = pdu;
    vp.name = NULL;
    vp.namelen = 0;
    vp.test = 0;
    vp.errorcode = 0;
    vp.check_subtree = 0;
    if (pdu->flags & UCD_MSG_FLAG_ALWAYS_IN_VIEW) return 0;
    switch (pdu->version) {
    case SNMP_VERSION_1:
    case SNMP_VERSION_2c:
    case SNMP_VERSION_3:
        snmp_call_callbacks(SNMP_CALLBACK_APPLICATION, SNMPD_CALLBACK_ACM_CHECK_INITIAL, &vp);
        return vp.errorcode;
    }
    return 1;
}

int netsnmp_acm_check_subtree(netsnmp_pdu *pdu, oid *name, size_t namelen)
{
    struct view_parameters vp;
    vp.pdu = pdu;
    vp.name = name;
    vp.namelen = namelen;
    vp.test = 0;
    vp.errorcode = 0;
    vp.check_subtree = 1;
    if (pdu->flags & UCD_MSG_FLAG_ALWAYS_IN_VIEW) return 0;
    switch (pdu->version) {
    case SNMP_VERSION_1:
    case SNMP_VERSION_2c:
    case SNMP_VERSION_3:
        snmp_call_callbacks(SNMP_CALLBACK_APPLICATION, SNMPD_CALLBACK_ACM_CHECK_SUBTREE, &vp);
        return vp.errorcode;
    }
    return 1;
}

/* ------------------------------------------------------------------ sinais */
static void ns_signal_catch(int sig)
{
    if (sig >= 0 && sig < NUM_EXTERNAL_SIGS) external_signal_scheduled[sig]++;
}

int register_signal(int sig, void (*func)(int))
{
    if (sig < 0 || sig >= NUM_EXTERNAL_SIGS) return SIG_REGISTRATION_FAILED;
    external_signal_handler[sig] = func;
    external_signal_scheduled[sig] = 0;
    signal(sig, ns_signal_catch);
    return SIG_REGISTERED_OK;
}

int unregister_signal(int sig)
{
    if (sig < 0 || sig >= NUM_EXTERNAL_SIGS) return SIG_REGISTRATION_FAILED;
    signal(sig, (ns_sighandler_t)0);
    external_signal_handler[sig] = NULL;
    external_signal_scheduled[sig] = 0;
    return SIG_UNREGISTERED_OK;
}

static void ns_run_signals(void)
{
    int i;
    for (i = 1; i < NUM_EXTERNAL_SIGS; i++)
        while (external_signal_scheduled[i] > 0) {
            external_signal_scheduled[i]--;
            if (external_signal_handler[i]) external_signal_handler[i](i);
        }
}

/* ------------------------------------------------------------------ tempo do agente */
static struct timeval ns_starttime;
static int ns_starttime_set;

static void ns_start_check(void)
{
    if (!ns_starttime_set) {
        gettimeofday(&ns_starttime, NULL);
        ns_starttime_set = 1;
    }
}

void netsnmp_set_agent_starttime(marker_t s)
{
    if (s) ns_starttime = *(struct timeval *)s;
    else gettimeofday(&ns_starttime, NULL);
    ns_starttime_set = 1;
}

const_marker_t netsnmp_get_agent_starttime(void)
{
    ns_start_check();
    return &ns_starttime;
}

static u_long ns_hsec_since(const struct timeval *t)
{
    long long us;
    ns_start_check();
    us = ((long long)t->tv_sec - ns_starttime.tv_sec) * 1000000LL + (t->tv_usec - ns_starttime.tv_usec);
    if (us < 0) return 0;
    return (u_long)(us / 10000);
}

u_long netsnmp_timeval_uptime(struct timeval *tv) { return tv ? ns_hsec_since(tv) : 0; }

u_long netsnmp_marker_uptime(marker_t pm) { return pm ? ns_hsec_since((struct timeval *)pm) : 0; }

u_long netsnmp_get_agent_uptime(void)
{
    struct timeval now;
    gettimeofday(&now, NULL);
    return ns_hsec_since(&now);
}

uint64_t netsnmp_get_agent_runtime(void)
{
    struct timeval now;
    long long us;
    ns_start_check();
    gettimeofday(&now, NULL);
    us = ((long long)now.tv_sec - ns_starttime.tv_sec) * 1000000LL + (now.tv_usec - ns_starttime.tv_usec);
    return us < 0 ? 0 : (uint64_t)us;
}

void netsnmp_set_agent_uptime(u_long hsec)
{
    struct timeval now;
    long long us;
    gettimeofday(&now, NULL);
    us = (long long)now.tv_sec * 1000000LL + now.tv_usec - (long long)hsec * 10000LL;
    ns_starttime.tv_sec = (long)(us / 1000000LL);
    ns_starttime.tv_usec = (int)(us % 1000000LL);
    ns_starttime_set = 1;
}

/* ------------------------------------------------------------------ sessões do agente */
static netsnmp_agent_session *ns_agent_sessions, *ns_delegated, *ns_current_asp;
static int ns_sessid, ns_cacheid;
int netsnmp_processing_set;

int getNextSessID(void) { return ++ns_sessid; }

int netsnmp_allocate_globalcacheid(void) { return ++ns_cacheid; }

void netsnmp_agent_add_list_data(netsnmp_agent_request_info *ari, netsnmp_data_list *node)
{
    if (ari) netsnmp_add_list_data(&ari->agent_data, node);
}

void *netsnmp_agent_get_list_data(netsnmp_agent_request_info *ari, const char *name)
{
    return ari ? netsnmp_get_list_data(ari->agent_data, name) : NULL;
}

int netsnmp_agent_remove_list_data(netsnmp_agent_request_info *ari, const char *name)
{
    if (!ari) return 1;
    return netsnmp_remove_list_node(&ari->agent_data, name);
}

void netsnmp_free_agent_data_set(netsnmp_agent_request_info *ari)
{
    if (ari) netsnmp_free_list_data(ari->agent_data);
}

void netsnmp_free_agent_data_sets(netsnmp_agent_request_info *ari)
{
    if (ari && ari->agent_data) {
        netsnmp_free_all_list_data(ari->agent_data);
        ari->agent_data = NULL;
    }
}

void netsnmp_free_agent_request_info(netsnmp_agent_request_info *ari)
{
    if (!ari) return;
    netsnmp_free_agent_data_sets(ari);
    free(ari);
}

netsnmp_agent_session *init_agent_snmp_session(netsnmp_session *session, netsnmp_pdu *pdu)
{
    netsnmp_agent_session *asp = (netsnmp_agent_session *)calloc(1, sizeof(*asp));
    if (!asp) return NULL;
    asp->session = session;
    asp->pdu = snmp_clone_pdu(pdu);
    asp->orig_pdu = snmp_clone_pdu(pdu);
    asp->rw = READ;
    asp->exact = TRUE;
    asp->mode = RESERVE1;
    asp->status = SNMP_ERR_NOERROR;
    asp->reqinfo = (netsnmp_agent_request_info *)calloc(1, sizeof(netsnmp_agent_request_info));
    if (!asp->pdu || !asp->orig_pdu || !asp->reqinfo) {
        snmp_free_pdu(asp->pdu);
        snmp_free_pdu(asp->orig_pdu);
        free(asp->reqinfo);
        free(asp);
        return NULL;
    }
    asp->reqinfo->asp = asp;
    asp->reqinfo->mode = asp->pdu->command;
    asp->next = ns_agent_sessions;
    ns_agent_sessions = asp;
    return asp;
}

static void ns_unlink_asp(netsnmp_agent_session **head, netsnmp_agent_session *asp)
{
    netsnmp_agent_session **pp;
    for (pp = head; *pp; pp = &(*pp)->next)
        if (*pp == asp) {
            *pp = asp->next;
            asp->next = NULL;
            return;
        }
}

static void ns_free_requests(netsnmp_agent_session *asp)
{
    int i;
    if (!asp->requests) return;
    for (i = 0; i < asp->vbcount; i++) netsnmp_free_request_data_sets(&asp->requests[i]);
    free(asp->requests);
    asp->requests = NULL;
}

void free_agent_snmp_session(netsnmp_agent_session *asp)
{
    if (!asp) return;
    ns_unlink_asp(&ns_agent_sessions, asp);
    ns_unlink_asp(&ns_delegated, asp);
    if (asp->orig_pdu) snmp_free_pdu(asp->orig_pdu);
    if (asp->pdu) snmp_free_pdu(asp->pdu);
    netsnmp_free_agent_request_info(asp->reqinfo);
    ns_free_requests(asp);
    free(asp->treecache);
    free(asp->bulkcache);
    while (asp->cache_store) {
        netsnmp_cachemap *n = asp->cache_store->next;
        free(asp->cache_store);
        asp->cache_store = n;
    }
    if (ns_current_asp == asp) ns_current_asp = NULL;
    free(asp);
}

void netsnmp_remove_and_free_agent_snmp_session(netsnmp_agent_session *asp) { free_agent_snmp_session(asp); }

void netsnmp_free_agent_snmp_session_by_session(netsnmp_session *sess, void (*free_request)(netsnmp_request_list *))
{
    netsnmp_agent_session *a, *n;
    (void)free_request;
    for (a = ns_agent_sessions; a; a = n) {
        n = a->next;
        if (a->session == sess) free_agent_snmp_session(a);
    }
}

void dump_sess_list(void)
{
    netsnmp_agent_session *a;
    snmp_log(LOG_DEBUG, "DUMP agent_sess_list -> \n");
    for (a = ns_agent_sessions; a; a = a->next)
        snmp_log(LOG_DEBUG, "   %p: session %p, subsession %p, mode %d\n", (void *)a, (void *)a->session, (void *)a->session->subsession, a->mode);
    snmp_log(LOG_DEBUG, "END -- \n");
}

int netsnmp_check_transaction_id(int transaction_id)
{
    netsnmp_agent_session *a;
    for (a = ns_delegated; a; a = a->next)
        if (a->pdu && (int)a->pdu->transid == transaction_id) return SNMPERR_SUCCESS;
    for (a = ns_agent_sessions; a; a = a->next)
        if (a->pdu && (int)a->pdu->transid == transaction_id) return SNMPERR_SUCCESS;
    return SNMPERR_GENERR;
}

int netsnmp_remove_delegated_requests_for_session(netsnmp_session *sess)
{
    netsnmp_agent_session *a;
    int count = 0, i;
    for (a = ns_delegated; a; a = a->next)
        if (a->requests)
            for (i = 0; i < a->vbcount; i++)
                if (a->requests[i].delegated && a->session == sess) {
                    a->requests[i].delegated = REQUEST_IS_NOT_DELEGATED;
                    a->requests[i].status = SNMP_ERR_GENERR;
                    count++;
                }
    return count;
}

/* ------------------------------------------------------------------ erros das requisições */
int netsnmp_set_mode_request_error(int mode, netsnmp_request_info *request, int error_value)
{
    if (!request) return SNMPERR_GENERR;
    request->processed = 1;
    request->delegated = REQUEST_IS_NOT_DELEGATED;
    switch (error_value) {
    case SNMP_NOSUCHOBJECT:
    case SNMP_NOSUCHINSTANCE:
    case SNMP_ENDOFMIBVIEW:
        switch (mode) {
        case MODE_GET:
        case MODE_GETNEXT:
        case MODE_GETBULK:
            request->requestvb->type = (u_char)error_value;
            break;
        case MODE_SET_RESERVE1:
            request->status = SNMP_ERR_NOCREATION;
            break;
        default:
            request->status = SNMP_ERR_NOSUCHNAME;
            break;
        }
        break;
    default:
        if (error_value < 0) {
            snmp_log(LOG_ERR, "Illegal error_value %d translated to %d\n", error_value, SNMP_ERR_GENERR);
            request->status = SNMP_ERR_GENERR;
        } else {
            request->status = error_value;
        }
        break;
    }
    return SNMPERR_SUCCESS;
}

int netsnmp_set_request_error(netsnmp_agent_request_info *reqinfo, netsnmp_request_info *request, int error_value)
{
    if (!request || !reqinfo) return SNMPERR_GENERR;
    return netsnmp_set_mode_request_error(reqinfo->mode, request, error_value);
}

int netsnmp_request_set_error(netsnmp_request_info *request, int error_value)
{
    if (!request || !request->agent_req_info) return SNMPERR_GENERR;
    return netsnmp_set_mode_request_error(request->agent_req_info->mode, request, error_value);
}

int netsnmp_request_set_error_idx(netsnmp_request_info *request, int error_value, int idx)
{
    int i;
    netsnmp_request_info *r = request;
    if (!request || !request->agent_req_info) return SNMPERR_GENERR;
    for (i = 2; i <= idx; i++) {
        if (!r->next) return SNMPERR_NO_VARS;
        r = r->next;
    }
    return netsnmp_set_mode_request_error(request->agent_req_info->mode, r, error_value);
}

int netsnmp_request_set_error_all(netsnmp_request_info *requests, int error)
{
    int mode, rc, result = SNMPERR_SUCCESS;
    if (!requests || !requests->agent_req_info) return SNMPERR_GENERR;
    mode = requests->agent_req_info->mode;
    for (; requests; requests = requests->next) {
        rc = netsnmp_set_mode_request_error(mode, requests, error);
        if (result == SNMPERR_SUCCESS) result = rc;
    }
    return result;
}

int netsnmp_set_all_requests_error(netsnmp_agent_request_info *reqinfo, netsnmp_request_info *requests, int error_value)
{
    for (; requests; requests = requests->next) netsnmp_set_request_error(reqinfo, requests, error_value);
    return error_value;
}

int netsnmp_check_requests_error(netsnmp_request_info *requests)
{
    for (; requests; requests = requests->next)
        if (requests->status != SNMP_ERR_NOERROR) return requests->status;
    return SNMP_ERR_NOERROR;
}

int netsnmp_check_all_requests_error(netsnmp_agent_session *asp, int look_for_specific)
{
    int i;
    if (!asp || !asp->requests) return SNMP_ERR_NOERROR;
    for (i = 0; i < asp->vbcount; i++)
        if (asp->requests[i].status != SNMP_ERR_NOERROR && (!look_for_specific || asp->requests[i].status == look_for_specific))
            return asp->requests[i].status;
    return SNMP_ERR_NOERROR;
}

/* ------------------------------------------------------------------ processamento */
#define NS_ST_GETNEXT_CALLED 0x1000
#define NS_ST_DONE 0x2000

static int ns_any_delegated(netsnmp_agent_session *asp)
{
    int i;
    for (i = 0; i < asp->vbcount; i++)
        if (asp->requests[i].delegated) return 1;
    return 0;
}

static int ns_build_requests(netsnmp_agent_session *asp)
{
    netsnmp_variable_list *v;
    int n = 0, i;
    for (v = asp->pdu->variables; v; v = v->next_variable) n++;
    ns_free_requests(asp);
    asp->vbcount = n;
    if (!n) return 0;
    asp->requests = (netsnmp_request_info *)calloc((size_t)n, sizeof(netsnmp_request_info));
    if (!asp->requests) return -1;
    for (i = 0, v = asp->pdu->variables; v; v = v->next_variable, i++) {
        asp->requests[i].requestvb = v;
        asp->requests[i].requestvb_start = v;
        asp->requests[i].agent_req_info = asp->reqinfo;
        asp->requests[i].index = i + 1;
        asp->requests[i].status = SNMP_ERR_NOERROR;
    }
    return 0;
}

static const char *ns_ctx(netsnmp_agent_session *asp) { return asp->pdu->contextName ? asp->pdu->contextName : ""; }

/* chama o handler do topo de um segmento para uma requisição */
static int ns_call_one(netsnmp_agent_session *asp, netsnmp_subtree *seg, netsnmp_request_info *r, int mode)
{
    int ret;
    r->next = r->prev = NULL;
    r->subtree = seg;
    asp->reqinfo->mode = mode;
    if (!seg || !seg->reginfo) return SNMP_ERR_GENERR;
    ns_current_asp = asp;
    ret = netsnmp_call_handlers(seg->reginfo, asp->reqinfo, r);
    ns_current_asp = NULL;
    return ret;
}

static int ns_do_get(netsnmp_agent_session *asp)
{
    int i;
    for (i = 0; i < asp->vbcount; i++) {
        netsnmp_request_info *r = &asp->requests[i];
        netsnmp_variable_list *v = r->requestvb;
        netsnmp_subtree *seg;
        if (r->status & NS_ST_DONE) continue;
        seg = netsnmp_subtree_find(v->name, v->name_length, NULL, ns_ctx(asp));
        if (!seg || in_a_view(v->name, &v->name_length, asp->pdu, v->type) != VACM_SUCCESS) {
            snmp_set_var_typed_value(v, SNMP_NOSUCHOBJECT, NULL, 0);
            r->status |= NS_ST_DONE;
            continue;
        }
        snmp_set_var_typed_value(v, ASN_NULL, NULL, 0);
        ns_call_one(asp, seg, r, MODE_GET);
        r->status |= NS_ST_DONE;
    }
    return 0;
}

static void ns_finish_get(netsnmp_agent_session *asp)
{
    int i;
    for (i = 0; i < asp->vbcount; i++) {
        netsnmp_variable_list *v = asp->requests[i].requestvb;
        asp->requests[i].status &= ~NS_ST_DONE;
        if (v->type == ASN_NULL) snmp_set_var_typed_value(v, SNMP_NOSUCHINSTANCE, NULL, 0);
        else if (v->type != SNMP_NOSUCHOBJECT && v->type != SNMP_NOSUCHINSTANCE && in_a_view(v->name, &v->name_length, asp->pdu, v->type) != VACM_SUCCESS)
            snmp_set_var_typed_value(v, SNMP_NOSUCHOBJECT, NULL, 0);
    }
}

/* uma volta do GETNEXT sobre as requisições de [first, last) */
static int ns_getnext_round(netsnmp_agent_session *asp, int first, int last)
{
    int i, pending = 0, guard;
    for (guard = 0; guard < 4096; guard++) {
        pending = 0;
        for (i = first; i < last; i++) {
            netsnmp_request_info *r = &asp->requests[i];
            netsnmp_variable_list *v = r->requestvb;
            if (r->status & NS_ST_DONE) continue;
            if (r->status & NS_ST_GETNEXT_CALLED) {
                /* confere a resposta do handler */
                netsnmp_subtree *seg = r->subtree;
                r->status &= ~NS_ST_GETNEXT_CALLED;
                if (r->status != SNMP_ERR_NOERROR) {
                    r->status |= NS_ST_DONE;
                    continue;
                }
                if (v->type != ASN_NULL && v->type != SNMP_NOSUCHOBJECT && v->type != SNMP_NOSUCHINSTANCE && v->type != SNMP_ENDOFMIBVIEW &&
                    v->type != ASN_PRIV_RETRY && seg && snmp_oid_compare(v->name, v->name_length, seg->end_a, seg->end_len) < 0 &&
                    snmp_oid_compare(v->name, v->name_length, seg->start_a, seg->start_len) >= 0) {
                    if (in_a_view(v->name, &v->name_length, asp->pdu, v->type) == VACM_SUCCESS) {
                        r->status |= NS_ST_DONE;
                        continue;
                    }
                    /* fora da visão: segue a partir deste nome */
                    r->inclusive = 0;
                } else if (v->type == ASN_PRIV_RETRY) {
                    /* o handler pediu nova volta a partir do nome que deixou na requisição */
                    r->inclusive = 0;
                } else if (seg) {
                    snmp_set_var_objid(v, seg->end_a, seg->end_len);
                    r->inclusive = 1;
                }
                snmp_set_var_typed_value(v, ASN_NULL, NULL, 0);
            }
            {
                netsnmp_subtree *seg = netsnmp_subtree_find_next(v->name, v->name_length, NULL, ns_ctx(asp));
                if (!seg) {
                    snmp_set_var_typed_value(v, SNMP_ENDOFMIBVIEW, NULL, 0);
                    r->status |= NS_ST_DONE;
                    continue;
                }
                if (snmp_oid_compare(v->name, v->name_length, seg->start_a, seg->start_len) < 0) {
                    snmp_set_var_objid(v, seg->start_a, seg->start_len);
                    r->inclusive = 1;
                }
                r->range_end = seg->end_a;
                r->range_end_len = seg->end_len;
                snmp_set_var_typed_value(v, ASN_NULL, NULL, 0);
                r->status |= NS_ST_GETNEXT_CALLED;
                ns_call_one(asp, seg, r, r->inclusive && netsnmp_oid_equals(v->name, v->name_length, seg->start_a, seg->start_len) == 0 &&
                                                  seg->reginfo && seg->reginfo->rootoid_len == v->name_length &&
                                                  !(seg->reginfo->modes & HANDLER_CAN_GETANDGETNEXT)
                                              ? MODE_GET
                                              : MODE_GETNEXT);
                pending++;
                if (r->delegated) return 1;
            }
        }
        if (!pending) return 0;
    }
    return 0;
}

static int ns_bulk_limits(netsnmp_agent_session *asp, int *nonrep, int *maxrep)
{
    int n = (int)asp->pdu->errstat, m = (int)asp->pdu->errindex, lim;
    if (n < 0) n = 0;
    if (n > asp->vbcount) n = asp->vbcount;
    if (m < 0) m = 0;
    lim = netsnmp_ds_get_int(NETSNMP_DS_APPLICATION_ID, NETSNMP_DS_AGENT_MAX_GETBULKREPEATS);
    if (lim > 0 && m > lim) m = lim;
    *nonrep = n;
    *maxrep = m;
    return 0;
}

/* acrescenta a repetição seguinte dos repetidores: vbs novos começam do resultado anterior */
static int ns_bulk_extend(netsnmp_agent_session *asp, int nonrep, int nrep, int *first)
{
    netsnmp_variable_list *last, *v;
    netsnmp_request_info *nr;
    int i, base = asp->vbcount - nrep, allend = 1;
    for (i = base; i < asp->vbcount; i++)
        if (asp->requests[i].requestvb->type != SNMP_ENDOFMIBVIEW) allend = 0;
    if (allend) return 0;
    nr = (netsnmp_request_info *)realloc(asp->requests, (size_t)(asp->vbcount + nrep) * sizeof(netsnmp_request_info));
    if (!nr) return 0;
    asp->requests = nr;
    for (last = asp->pdu->variables; last && last->next_variable; last = last->next_variable)
        ;
    for (i = 0; i < nrep; i++) {
        netsnmp_request_info *src = &asp->requests[base + i], *dst = &asp->requests[asp->vbcount + i];
        v = (netsnmp_variable_list *)calloc(1, sizeof(*v));
        if (!v) return 0;
        snmp_set_var_objid(v, src->requestvb->name, src->requestvb->name_length);
        memset(dst, 0, sizeof(*dst));
        dst->requestvb = v;
        dst->requestvb_start = v;
        dst->agent_req_info = asp->reqinfo;
        dst->index = asp->vbcount + i + 1;
        if (src->requestvb->type == SNMP_ENDOFMIBVIEW) {
            snmp_set_var_typed_value(v, SNMP_ENDOFMIBVIEW, NULL, 0);
            dst->status = NS_ST_DONE;
        } else {
            v->type = ASN_NULL;
        }
        if (last) last->next_variable = v;
        else asp->pdu->variables = v;
        last = v;
    }
    *first = asp->vbcount;
    asp->vbcount += nrep;
    (void)nonrep;
    return 1;
}

static unsigned long ns_pdu_size(netsnmp_pdu *pdu) { return snmp_varbind_len(pdu); }

static int ns_set_phase(netsnmp_agent_session *asp, int mode)
{
    int i, j, any_deleg = 0;
    char *done;
    if (mode == MODE_SET_RESERVE1)
        for (i = 0; i < asp->vbcount; i++) {
            netsnmp_request_info *r = &asp->requests[i];
            netsnmp_variable_list *v = r->requestvb;
            netsnmp_subtree *seg = netsnmp_subtree_find(v->name, v->name_length, NULL, ns_ctx(asp));
            r->subtree = seg;
            if (!seg) {
                r->status = asp->pdu->version == SNMP_VERSION_1 ? SNMP_ERR_NOSUCHNAME : SNMP_ERR_NOTWRITABLE;
                r->subtree = NULL;
                continue;
            }
            if (in_a_view(v->name, &v->name_length, asp->pdu, v->type) != VACM_SUCCESS) {
                r->status = asp->pdu->version == SNMP_VERSION_1 ? SNMP_ERR_NOSUCHNAME : SNMP_ERR_NOACCESS;
                r->subtree = NULL;
            }
        }
    if (!asp->vbcount) return 0;
    done = (char *)calloc((size_t)asp->vbcount, 1);
    if (!done) return 0;
    /* as requisições de uma mesma registração vão juntas, numa lista, como no Net-SNMP */
    for (i = 0; i < asp->vbcount; i++) {
        netsnmp_request_info *head = &asp->requests[i], *tail;
        netsnmp_handler_registration *reg;
        if (done[i] || !head->subtree || !head->subtree->reginfo) continue;
        reg = head->subtree->reginfo;
        done[i] = 1;
        head->prev = NULL;
        tail = head;
        for (j = i + 1; j < asp->vbcount; j++)
            if (!done[j] && asp->requests[j].subtree && asp->requests[j].subtree->reginfo == reg) {
                done[j] = 1;
                tail->next = &asp->requests[j];
                asp->requests[j].prev = tail;
                tail = &asp->requests[j];
            }
        tail->next = NULL;
        asp->reqinfo->mode = mode;
        ns_current_asp = asp;
        netsnmp_call_handlers(reg, asp->reqinfo, head);
        ns_current_asp = NULL;
        for (tail = head; tail; tail = tail->next)
            if (tail->delegated) any_deleg = 1;
    }
    for (i = 0; i < asp->vbcount; i++) asp->requests[i].next = asp->requests[i].prev = NULL;
    free(done);
    return any_deleg;
}

static void ns_wrap_up(netsnmp_agent_session *asp, int status);

/* máquina de estados: volta aqui depois de cada requisição delegada */
static void ns_process(netsnmp_agent_session *asp)
{
    int status = SNMP_ERR_NOERROR, i;
    switch (asp->pdu->command) {
    case SNMP_MSG_GET:
        if (asp->oldmode == 0) {
            asp->oldmode = 1;
            ns_do_get(asp);
        }
        if (ns_any_delegated(asp)) return;
        ns_finish_get(asp);
        break;
    case SNMP_MSG_GETNEXT:
        if (ns_getnext_round(asp, 0, asp->vbcount)) return;
        break;
    case SNMP_MSG_GETBULK: {
        int nonrep, maxrep, nrep, first;
        unsigned long limit = asp->session && asp->session->sndMsgMaxSize ? (unsigned long)asp->session->sndMsgMaxSize : SNMP_MAX_MSG_SIZE;
        int maxresp = netsnmp_ds_get_int(NETSNMP_DS_APPLICATION_ID, NETSNMP_DS_AGENT_MAX_GETBULKRESPONSES);
        ns_bulk_limits(asp, &nonrep, &maxrep);
        nrep = asp->treecache_len ? asp->treecache_len : asp->vbcount - nonrep;
        asp->treecache_len = nrep;
        if (asp->index == 0) {
            /* os vbs além dos repetidores com maxrep 0 não voltam */
            if (maxrep == 0 && nrep > 0) {
                netsnmp_variable_list *v = asp->pdu->variables, *prev = NULL;
                for (i = 0; i < nonrep && v; i++) prev = v, v = v->next_variable;
                if (prev) {
                    snmp_free_varbind(prev->next_variable);
                    prev->next_variable = NULL;
                } else {
                    snmp_free_varbind(asp->pdu->variables);
                    asp->pdu->variables = NULL;
                }
                asp->vbcount = nonrep;
                nrep = 0;
                asp->treecache_len = 0;
            }
            asp->index = 1;
        }
        if (asp->index == 1) {
            if (ns_getnext_round(asp, 0, asp->vbcount)) return;
            asp->index = 2;
            asp->treecache_num = asp->vbcount;
        }
        while (nrep > 0 && asp->index <= maxrep) {
            first = asp->treecache_num;
            if (first == asp->vbcount) {
                if (ns_pdu_size(asp->pdu) + 100 > limit) break;
                if (maxresp > 0 && asp->vbcount + nrep > maxresp) break;
                if (!ns_bulk_extend(asp, nonrep, nrep, &first)) break;
                asp->treecache_num = first;
            }
            if (ns_getnext_round(asp, first, asp->vbcount)) return;
            asp->treecache_num = asp->vbcount;
            asp->index++;
        }
        /* tira a última repetição se ela passou do tamanho */
        while (nrep > 0 && asp->vbcount - nrep >= nonrep + nrep && ns_pdu_size(asp->pdu) + 100 > limit) {
            netsnmp_variable_list *v = asp->pdu->variables;
            int keep = asp->vbcount - nrep, k;
            for (k = 1; k < keep && v; k++) v = v->next_variable;
            if (!v) break;
            snmp_free_varbind(v->next_variable);
            v->next_variable = NULL;
            asp->vbcount = keep;
        }
        break;
    }
    case SNMP_MSG_SET: {
        static const int phases[] = {MODE_SET_RESERVE1, MODE_SET_RESERVE2, MODE_SET_ACTION, MODE_SET_COMMIT};
        for (;;) {
            int ph = asp->mode, err;
            if (ph < 0 || ph > 3) break;
            if (!asp->oldmode) {
                asp->oldmode = 1;
                netsnmp_processing_set = 1;
                if (ns_set_phase(asp, phases[ph])) return;
            }
            if (ns_any_delegated(asp)) return;
            asp->oldmode = 0;
            err = netsnmp_check_all_requests_error(asp, 0);
            if (err != SNMP_ERR_NOERROR) {
                asp->status = err;
                for (i = 0; i < asp->vbcount; i++)
                    if (asp->requests[i].status == err) {
                        asp->index = i + 1;
                        break;
                    }
                if (ph <= 1) {
                    for (i = 0; i < asp->vbcount; i++) asp->requests[i].status = SNMP_ERR_NOERROR;
                    ns_set_phase(asp, MODE_SET_FREE);
                } else if (ph == 2) {
                    for (i = 0; i < asp->vbcount; i++) asp->requests[i].status = SNMP_ERR_NOERROR;
                    ns_set_phase(asp, MODE_SET_UNDO);
                    if (netsnmp_check_all_requests_error(asp, 0) != SNMP_ERR_NOERROR) asp->status = SNMP_ERR_UNDOFAILED;
                } else {
                    asp->status = SNMP_ERR_COMMITFAILED;
                }
                netsnmp_processing_set = 0;
                status = asp->status;
                break;
            }
            asp->mode++;
            if (asp->mode > 3) {
                netsnmp_processing_set = 0;
                break;
            }
        }
        if (asp->status != SNMP_ERR_NOERROR) status = asp->status;
        else {
            /* depois do COMMIT, a fase FREE libera o que os handlers guardaram */
            ns_set_phase(asp, MODE_SET_FREE);
        }
        break;
    }
    default:
        status = SNMP_ERR_GENERR;
        break;
    }
    for (i = 0; i < asp->vbcount && status == SNMP_ERR_NOERROR; i++) {
        int st = asp->requests[i].status & ~(NS_ST_DONE | NS_ST_GETNEXT_CALLED);
        if (st != SNMP_ERR_NOERROR) {
            status = st;
            asp->index = i + 1;
        }
    }
    ns_wrap_up(asp, status);
}

static int ns_v2_to_v1_error(int e)
{
    switch (e) {
    case SNMP_ERR_NOTWRITABLE:
    case SNMP_ERR_NOACCESS:
    case SNMP_ERR_NOCREATION:
    case SNMP_ERR_INCONSISTENTNAME:
    case SNMP_ERR_AUTHORIZATIONERROR:
        return SNMP_ERR_NOSUCHNAME;
    case SNMP_ERR_WRONGTYPE:
    case SNMP_ERR_WRONGLENGTH:
    case SNMP_ERR_WRONGENCODING:
    case SNMP_ERR_WRONGVALUE:
    case SNMP_ERR_INCONSISTENTVALUE:
        return SNMP_ERR_BADVALUE;
    case SNMP_ERR_RESOURCEUNAVAILABLE:
    case SNMP_ERR_COMMITFAILED:
    case SNMP_ERR_UNDOFAILED:
        return SNMP_ERR_GENERR;
    default:
        return e;
    }
}

static void ns_wrap_up(netsnmp_agent_session *asp, int status)
{
    netsnmp_pdu *pdu = asp->pdu;
    netsnmp_variable_list *v;
    int i;
    if (pdu->version == SNMP_VERSION_1 && status == SNMP_ERR_NOERROR) {
        /* v1 não tem exceções nem Counter64: viram noSuchName */
        for (i = 1, v = pdu->variables; v; v = v->next_variable, i++)
            if (v->type == SNMP_NOSUCHOBJECT || v->type == SNMP_NOSUCHINSTANCE || v->type == SNMP_ENDOFMIBVIEW || v->type == ASN_COUNTER64) {
                status = SNMP_ERR_NOSUCHNAME;
                asp->index = i;
                break;
            }
    }
    if (pdu->version == SNMP_VERSION_1) status = ns_v2_to_v1_error(status);
    if (status != SNMP_ERR_NOERROR) {
        /* com erro, os varbinds voltam como vieram */
        snmp_free_varbind(pdu->variables);
        pdu->variables = snmp_clone_varbind(asp->orig_pdu->variables);
        pdu->errstat = status;
        pdu->errindex = asp->index;
        switch (status) {
        case SNMP_ERR_TOOBIG: snmp_increment_statistic(STAT_SNMPOUTTOOBIGS); break;
        case SNMP_ERR_NOSUCHNAME: snmp_increment_statistic(STAT_SNMPOUTNOSUCHNAMES); break;
        case SNMP_ERR_BADVALUE: snmp_increment_statistic(STAT_SNMPOUTBADVALUES); break;
        case SNMP_ERR_GENERR: snmp_increment_statistic(STAT_SNMPOUTGENERRS); break;
        }
    } else {
        pdu->errstat = 0;
        pdu->errindex = 0;
    }
    pdu->command = SNMP_MSG_RESPONSE;
    snmp_increment_statistic(STAT_SNMPOUTGETRESPONSES);
    snmp_increment_statistic(STAT_SNMPOUTPKTS);
    /* os requests apontam para os varbinds que agora vão no pdu */
    ns_free_requests(asp);
    asp->vbcount = 0;
    if (asp->session) {
        if (!snmp_send(asp->session, pdu)) {
            snmp_free_pdu(pdu);
            snmp_increment_statistic(STAT_SNMPOUTPKTS);
        }
        asp->pdu = NULL;
    }
    free_agent_snmp_session(asp);
}

static void ns_start(netsnmp_agent_session *asp)
{
    netsnmp_variable_list *v;
    if (ns_build_requests(asp) < 0) {
        ns_wrap_up(asp, SNMP_ERR_GENERR);
        return;
    }
    switch (asp->pdu->command) {
    case SNMP_MSG_GET: snmp_increment_statistic(STAT_SNMPINGETREQUESTS); break;
    case SNMP_MSG_GETNEXT: snmp_increment_statistic(STAT_SNMPINGETNEXTS); break;
    case SNMP_MSG_SET: snmp_increment_statistic(STAT_SNMPINSETREQUESTS); break;
    }
    for (v = asp->pdu->variables; v; v = v->next_variable)
        snmp_increment_statistic(asp->pdu->command == SNMP_MSG_SET ? STAT_SNMPINTOTALSETVARS : STAT_SNMPINTOTALREQVARS);
    if (asp->pdu->command == SNMP_MSG_GETBULK && asp->pdu->version == SNMP_VERSION_1) {
        ns_wrap_up(asp, SNMP_ERR_GENERR);
        return;
    }
    asp->mode = 0;
    asp->oldmode = 0;
    asp->index = 0;
    ns_process(asp);
    if (asp == NULL) return;
}

void netsnmp_check_outstanding_agent_requests(void)
{
    netsnmp_agent_session *a, *n;
    for (a = ns_delegated; a; a = n) {
        n = a->next;
        if (!ns_any_delegated(a)) {
            ns_unlink_asp(&ns_delegated, a);
            a->next = ns_agent_sessions;
            ns_agent_sessions = a;
            ns_process(a);
        }
    }
}

static int ns_is_parked(netsnmp_agent_session *asp)
{
    netsnmp_agent_session *a;
    for (a = ns_agent_sessions; a; a = a->next)
        if (a == asp) return a->requests && ns_any_delegated(a);
    return 0;
}

int handle_snmp_packet(int op, netsnmp_session *session, int reqid, netsnmp_pdu *pdu, void *magic)
{
    netsnmp_agent_session *asp;
    int access_ret;
    (void)reqid;
    if (op != NETSNMP_CALLBACK_OP_RECEIVED_MESSAGE) return 1;
    switch (pdu->command) {
    case SNMP_MSG_GET:
    case SNMP_MSG_GETNEXT:
    case SNMP_MSG_GETBULK:
    case SNMP_MSG_SET:
        break;
    case SNMP_MSG_TRAP:
    case SNMP_MSG_TRAP2:
    case SNMP_MSG_INFORM:
    case SNMP_MSG_RESPONSE:
    case SNMP_MSG_REPORT:
    default:
        /* o agente mestre só atende pedidos */
        return 0;
    }
    asp = magic ? (netsnmp_agent_session *)magic : init_agent_snmp_session(session, pdu);
    if (!asp) return 1;
    access_ret = check_access(asp->pdu);
    if (access_ret != 0) {
        if (access_ret == VACM_NOSUCHCONTEXT) {
            snmp_increment_statistic(STAT_SNMPUNKNOWNCONTEXTS);
            if (asp->pdu->version == SNMP_VERSION_3) {
                snmpv3_make_report(asp->pdu, SNMPERR_BAD_CONTEXT);
                if (!snmp_send(asp->session, asp->pdu)) snmp_free_pdu(asp->pdu);
                asp->pdu = NULL;
            }
        } else if (asp->pdu->version != SNMP_VERSION_1 && asp->pdu->version != SNMP_VERSION_2c) {
            asp->pdu->errstat = SNMP_ERR_AUTHORIZATIONERROR;
            asp->pdu->command = SNMP_MSG_RESPONSE;
            snmp_increment_statistic(STAT_SNMPOUTPKTS);
            if (!snmp_send(asp->session, asp->pdu)) snmp_free_pdu(asp->pdu);
            asp->pdu = NULL;
        } else {
            /* comunidade errada em v1/v2c: descarta e avisa com o trap de autenticação */
            snmp_increment_statistic(STAT_SNMPINBADCOMMUNITYNAMES);
            send_easy_trap(SNMP_TRAP_AUTHFAIL, 0);
        }
        free_agent_snmp_session(asp);
        return 1;
    }
    ns_start(asp);
    /* se alguma requisição ficou delegada, a sessão espera na lista */
    if (ns_is_parked(asp)) {
        ns_unlink_asp(&ns_agent_sessions, asp);
        asp->next = ns_delegated;
        ns_delegated = asp;
    }
    return 1;
}

/* ------------------------------------------------------------------ cache de endereços (log de conexões) */
#define NS_ADDRCACHE 10
static struct {
    char *addr;
    struct timeval last;
} ns_addrcache[NS_ADDRCACHE];

void netsnmp_addrcache_initialise(void)
{
    int i;
    for (i = 0; i < NS_ADDRCACHE; i++) {
        free(ns_addrcache[i].addr);
        ns_addrcache[i].addr = NULL;
    }
}

void netsnmp_addrcache_destroy(void) { netsnmp_addrcache_initialise(); }

void netsnmp_addrcache_age(void)
{
    struct timeval now;
    int i;
    gettimeofday(&now, NULL);
    for (i = 0; i < NS_ADDRCACHE; i++)
        if (ns_addrcache[i].addr && now.tv_sec - ns_addrcache[i].last.tv_sec > 600) {
            free(ns_addrcache[i].addr);
            ns_addrcache[i].addr = NULL;
        }
}

static void ns_addrcache_log(const char *addr)
{
    int i, free_slot = -1, oldest = 0;
    struct timeval now;
    gettimeofday(&now, NULL);
    for (i = 0; i < NS_ADDRCACHE; i++) {
        if (ns_addrcache[i].addr && !strcmp(ns_addrcache[i].addr, addr)) {
            ns_addrcache[i].last = now;
            return;
        }
        if (!ns_addrcache[i].addr && free_slot < 0) free_slot = i;
        if (ns_addrcache[i].addr && ns_addrcache[i].last.tv_sec < ns_addrcache[oldest].last.tv_sec) oldest = i;
    }
    if (free_slot < 0) {
        free_slot = oldest;
        free(ns_addrcache[free_slot].addr);
    }
    ns_addrcache[free_slot].addr = mos_ns13_strdup(addr);
    ns_addrcache[free_slot].last = now;
    snmp_log(LOG_INFO, "Received SNMP packet(s) from %s\n", addr);
}

int netsnmp_agent_check_packet(netsnmp_session *session, struct netsnmp_transport_s *transport, void *transport_data, int transport_data_length)
{
    (void)session;
    if (transport && transport->f_fmtaddr && netsnmp_ds_get_boolean(NETSNMP_DS_APPLICATION_ID, NETSNMP_DS_AGENT_VERBOSE)) {
        char *a = transport->f_fmtaddr(transport, transport_data, transport_data_length);
        if (a) {
            ns_addrcache_log(a);
            free(a);
        }
    }
    snmp_increment_statistic(STAT_SNMPINPKTS);
    return 1;
}

int netsnmp_agent_check_parse(netsnmp_session *session, netsnmp_pdu *pdu, int result)
{
    (void)session;
    if (result != 0) return 0;
    switch (pdu->command) {
    case SNMP_MSG_GET:
    case SNMP_MSG_GETNEXT:
    case SNMP_MSG_GETBULK:
    case SNMP_MSG_SET:
    case SNMP_MSG_RESPONSE:
    case SNMP_MSG_TRAP:
    case SNMP_MSG_TRAP2:
    case SNMP_MSG_INFORM:
    case SNMP_MSG_REPORT:
        return 1;
    }
    snmp_increment_statistic(STAT_SNMPINASNPARSEERRS);
    return 0;
}

/* ------------------------------------------------------------------ transportes do agente mestre */
struct ns_nsap {
    int handle;
    netsnmp_transport *t;
    netsnmp_session *s;
    struct ns_nsap *next;
};
static struct ns_nsap *ns_nsaps;

int netsnmp_register_agent_nsap(struct netsnmp_transport_s *t)
{
    netsnmp_session s, *sp;
    struct ns_nsap *n;
    static int handle;
    if (!t) return -1;
    snmp_sess_init(&s);
    s.version = SNMP_DEFAULT_VERSION;
    s.callback = handle_snmp_packet;
    s.authenticator = NULL;
    s.flags = netsnmp_ds_get_int(NETSNMP_DS_APPLICATION_ID, NETSNMP_DS_AGENT_FLAGS);
    s.isAuthoritative = SNMP_SESS_AUTHORITATIVE;
    sp = snmp_add(&s, t, netsnmp_agent_check_packet, netsnmp_agent_check_parse);
    if (!sp) return -1;
    n = (struct ns_nsap *)calloc(1, sizeof(*n));
    if (!n) {
        snmp_close(sp);
        return -1;
    }
    n->handle = ++handle;
    n->t = t;
    n->s = sp;
    n->next = ns_nsaps;
    ns_nsaps = n;
    return n->handle;
}

void netsnmp_deregister_agent_nsap(int handle)
{
    struct ns_nsap **pp, *n;
    for (pp = &ns_nsaps; (n = *pp) != NULL; pp = &n->next)
        if (n->handle == handle) {
            *pp = n->next;
            snmp_close(n->s);
            free(n);
            return;
        }
}

int init_master_agent(void)
{
    char buf[1024], *tok, *st = NULL;
    const char *ports;
    if (netsnmp_ds_get_boolean(NETSNMP_DS_APPLICATION_ID, NETSNMP_DS_AGENT_ROLE) != MASTER_AGENT) return 0;
    ports = netsnmp_ds_get_string(NETSNMP_DS_APPLICATION_ID, NETSNMP_DS_AGENT_PORTS);
    snprintf(buf, sizeof(buf), "%s", ports && *ports ? ports : "udp:161");
    for (tok = strtok_r(buf, ",", &st); tok; tok = strtok_r(NULL, ",", &st)) {
        netsnmp_transport *t = netsnmp_transport_open_server("snmp", tok);
        if (!t) {
            snmp_log(LOG_ERR, "Error opening specified endpoint \"%s\"\n", tok);
            return 1;
        }
        if (netsnmp_register_agent_nsap(t) == 0) {
            snmp_log(LOG_ERR, "Error registering specified transport \"%s\" as an agent NSAP\n", tok);
            return 1;
        }
    }
    return 0;
}

void shutdown_master_agent(void)
{
    while (ns_nsaps) netsnmp_deregister_agent_nsap(ns_nsaps->handle);
}

int agent_check_and_process(int block)
{
    int numfds = 0, fakeblock = 0, count;
    fd_set fdset;
    struct timeval timeout = {LONG_MAX, 0}, *tvp = &timeout;
    memset(&fdset, 0, sizeof(fdset));
    snmp_select_info(&numfds, &fdset, tvp, &fakeblock);
    if (block != 0 && fakeblock != 0) tvp = NULL;
    else if (block != 0 && fakeblock == 0) {
        /* espera até o próximo alarme */
    } else if (block == 0) {
        timeout.tv_sec = 0;
        timeout.tv_usec = 0;
    }
    count = select(numfds, &fdset, NULL, NULL, tvp);
    if (count > 0) {
        snmp_read(&fdset);
    } else if (count == 0) {
        snmp_timeout();
    } else if (errno != EINTR) {
        snmp_log_perror("select");
        return -1;
    }
    run_alarms();
    ns_run_signals();
    netsnmp_check_outstanding_agent_requests();
    return count;
}

/* ------------------------------------------------------------------ índices */
struct ns_index_val {
    netsnmp_variable_list *vb;
    netsnmp_session *sess;
    int allocated;
    struct ns_index_val *next;
};
struct ns_index {
    oid name[MAX_OID_LEN];
    size_t namelen;
    u_char type;
    struct ns_index_val *vals;
    struct ns_index *next;
};
static struct ns_index *ns_indexes;

static int ns_vb_cmp(const netsnmp_variable_list *a, const netsnmp_variable_list *b)
{
    switch (a->type) {
    case ASN_INTEGER:
        return *a->val.integer < *b->val.integer ? -1 : *a->val.integer > *b->val.integer ? 1 : 0;
    case ASN_OCTET_STR:
        return netsnmp_compare_mem((const char *)a->val.string, a->val_len, (const char *)b->val.string, b->val_len);
    case ASN_OBJECT_ID:
        return snmp_oid_compare(a->val.objid, a->val_len / sizeof(oid), b->val.objid, b->val_len / sizeof(oid));
    }
    return a->val_len == b->val_len ? memcmp(a->val.string, b->val.string, a->val_len) : (a->val_len < b->val_len ? -1 : 1);
}

static struct ns_index *ns_index_find(oid *name, size_t len, int create, u_char type)
{
    struct ns_index *ix;
    for (ix = ns_indexes; ix; ix = ix->next)
        if (!snmp_oid_compare(ix->name, ix->namelen, name, len)) return ix;
    if (!create || len > MAX_OID_LEN) return NULL;
    ix = (struct ns_index *)calloc(1, sizeof(*ix));
    if (!ix) return NULL;
    memcpy(ix->name, name, len * sizeof(oid));
    ix->namelen = len;
    ix->type = type;
    ix->next = ns_indexes;
    ns_indexes = ix;
    return ix;
}

/* gera um valor novo, depois do maior em uso */
static netsnmp_variable_list *ns_index_new_value(struct ns_index *ix, netsnmp_variable_list *tmpl)
{
    netsnmp_variable_list *nv = snmp_clone_varbind(tmpl), *max = NULL;
    struct ns_index_val *v;
    if (!nv) return NULL;
    snmp_free_varbind(nv->next_variable);
    nv->next_variable = NULL;
    for (v = ix->vals; v; v = v->next)
        if (!max || ns_vb_cmp(v->vb, max) > 0) max = v->vb;
    switch (tmpl->type) {
    case ASN_INTEGER: {
        long n = max ? *max->val.integer + 1 : 1;
        snmp_set_var_value(nv, &n, sizeof(n));
        break;
    }
    case ASN_OCTET_STR: {
        u_char buf[256];
        size_t l = max ? max->val_len : 0;
        if (l >= sizeof(buf)) l = sizeof(buf) - 1;
        if (max) memcpy(buf, max->val.string, l);
        if (l == 0 || buf[l - 1] == 0xff) buf[l++] = 'a';
        else buf[l - 1]++;
        snmp_set_var_value(nv, buf, l);
        break;
    }
    case ASN_OBJECT_ID: {
        oid o[MAX_OID_LEN];
        size_t l = max ? max->val_len / sizeof(oid) : 0;
        if (l > MAX_OID_LEN) l = MAX_OID_LEN;
        if (max) memcpy(o, max->val.objid, l * sizeof(oid));
        if (!l) o[l++] = 1;
        else o[l - 1]++;
        snmp_set_var_value(nv, o, l * sizeof(oid));
        break;
    }
    default:
        snmp_free_varbind(nv);
        return NULL;
    }
    return nv;
}

netsnmp_variable_list *register_index(netsnmp_variable_list *varbind, int flags, netsnmp_session *ss)
{
    struct ns_index *ix;
    struct ns_index_val *v, **pp, *nv;
    netsnmp_variable_list *val = NULL;
    if (!varbind) return NULL;
    ix = ns_index_find(varbind->name, varbind->name_length, 1, varbind->type);
    if (!ix) return NULL;
    if (ix->type != varbind->type) return NULL;
    if (flags & ALLOCATE_ANY_INDEX) {
        if ((flags & ALLOCATE_NEW_INDEX) != ALLOCATE_NEW_INDEX)
            for (v = ix->vals; v; v = v->next)
                if (!v->allocated) {
                    /* reaproveita um valor liberado */
                    v->allocated = 1;
                    v->sess = ss;
                    return snmp_clone_varbind(v->vb);
                }
        val = ns_index_new_value(ix, varbind);
        if (!val) return NULL;
    } else {
        for (v = ix->vals; v; v = v->next)
            if (!ns_vb_cmp(v->vb, varbind)) {
                if (v->allocated) return NULL;
                v->allocated = 1;
                v->sess = ss;
                return snmp_clone_varbind(v->vb);
            }
        val = snmp_clone_varbind(varbind);
        if (!val) return NULL;
        snmp_free_varbind(val->next_variable);
        val->next_variable = NULL;
    }
    nv = (struct ns_index_val *)calloc(1, sizeof(*nv));
    if (!nv) {
        snmp_free_varbind(val);
        return NULL;
    }
    nv->vb = val;
    nv->sess = ss;
    nv->allocated = 1;
    for (pp = &ix->vals; *pp && ns_vb_cmp((*pp)->vb, val) < 0; pp = &(*pp)->next)
        ;
    nv->next = *pp;
    *pp = nv;
    return snmp_clone_varbind(val);
}

int unregister_index(netsnmp_variable_list *varbind, int remember, netsnmp_session *ss)
{
    struct ns_index *ix;
    struct ns_index_val *v, **pp;
    if (!varbind) return INDEX_ERR_GENERR;
    ix = ns_index_find(varbind->name, varbind->name_length, 0, 0);
    if (!ix) return INDEX_ERR_NOT_ALLOCATED;
    if (ix->type != varbind->type) return INDEX_ERR_WRONG_TYPE;
    for (pp = &ix->vals; (v = *pp) != NULL; pp = &v->next)
        if (!ns_vb_cmp(v->vb, varbind)) {
            if (!v->allocated) return INDEX_ERR_NOT_ALLOCATED;
            if (ss && v->sess && v->sess != ss) return INDEX_ERR_WRONG_SESSION;
            if (remember) {
                v->allocated = 0;
                v->sess = ss;
            } else {
                *pp = v->next;
                snmp_free_varbind(v->vb);
                free(v);
            }
            return SNMP_ERR_NOERROR;
        }
    return INDEX_ERR_NOT_ALLOCATED;
}

int release_index(netsnmp_variable_list *varbind) { return unregister_index(varbind, TRUE, NULL); }

int remove_index(netsnmp_variable_list *varbind, netsnmp_session *ss) { return unregister_index(varbind, FALSE, ss); }

void unregister_index_by_session(netsnmp_session *ss)
{
    struct ns_index *ix;
    struct ns_index_val *v;
    for (ix = ns_indexes; ix; ix = ix->next)
        for (v = ix->vals; v; v = v->next)
            if (v->sess == ss) {
                v->allocated = 0;
                v->sess = NULL;
            }
}

unsigned long count_indexes(oid *name, size_t namelen, int include_unallocated)
{
    struct ns_index *ix = ns_index_find(name, namelen, 0, 0);
    struct ns_index_val *v;
    unsigned long n = 0;
    if (!ix) return 0;
    for (v = ix->vals; v; v = v->next)
        if (include_unallocated || v->allocated) n++;
    return n;
}

static void ns_index_vb(netsnmp_variable_list *vb, oid *name, size_t len, u_char type)
{
    memset(vb, 0, sizeof(*vb));
    snmp_set_var_objid(vb, name, len);
    vb->type = type;
}

int register_int_index(oid *name, size_t name_len, int val)
{
    netsnmp_variable_list vb, *res;
    long l = val;
    int r;
    ns_index_vb(&vb, name, name_len, ASN_INTEGER);
    snmp_set_var_value(&vb, &l, sizeof(l));
    res = register_index(&vb, val == -1 ? ALLOCATE_ANY_INDEX : ALLOCATE_THIS_INDEX, NULL);
    snmp_free_var_internals(&vb);
    if (!res) return -1;
    r = (int)*res->val.integer;
    snmp_free_varbind(res);
    return r;
}

char *register_string_index(oid *name, size_t name_len, char *cp)
{
    netsnmp_variable_list vb, *res;
    char *rv;
    ns_index_vb(&vb, name, name_len, ASN_OCTET_STR);
    if (cp) snmp_set_var_value(&vb, cp, strlen(cp));
    res = register_index(&vb, cp ? ALLOCATE_THIS_INDEX : ALLOCATE_ANY_INDEX, NULL);
    snmp_free_var_internals(&vb);
    if (!res) return NULL;
    rv = (char *)malloc(res->val_len + 1);
    if (rv) {
        memcpy(rv, res->val.string, res->val_len);
        rv[res->val_len] = 0;
    }
    snmp_free_varbind(res);
    return rv;
}

netsnmp_variable_list *register_oid_index(oid *name, size_t name_len, oid *value, size_t value_len)
{
    netsnmp_variable_list vb, *res;
    ns_index_vb(&vb, name, name_len, ASN_OBJECT_ID);
    if (value) snmp_set_var_value(&vb, value, value_len * sizeof(oid));
    res = register_index(&vb, value ? ALLOCATE_THIS_INDEX : ALLOCATE_ANY_INDEX, NULL);
    snmp_free_var_internals(&vb);
    return res;
}

int unregister_int_index(oid *name, size_t name_len, int val)
{
    netsnmp_variable_list vb;
    long l = val;
    int r;
    ns_index_vb(&vb, name, name_len, ASN_INTEGER);
    snmp_set_var_value(&vb, &l, sizeof(l));
    r = unregister_index(&vb, FALSE, NULL);
    snmp_free_var_internals(&vb);
    return r;
}

int unregister_string_index(oid *name, size_t name_len, char *cp)
{
    netsnmp_variable_list vb;
    int r;
    if (!cp) return INDEX_ERR_GENERR;
    ns_index_vb(&vb, name, name_len, ASN_OCTET_STR);
    snmp_set_var_value(&vb, cp, strlen(cp));
    r = unregister_index(&vb, FALSE, NULL);
    snmp_free_var_internals(&vb);
    return r;
}

int unregister_oid_index(oid *name, size_t name_len, oid *value, size_t value_len)
{
    netsnmp_variable_list vb;
    int r;
    if (!value) return INDEX_ERR_GENERR;
    ns_index_vb(&vb, name, name_len, ASN_OBJECT_ID);
    snmp_set_var_value(&vb, value, value_len * sizeof(oid));
    r = unregister_index(&vb, FALSE, NULL);
    snmp_free_var_internals(&vb);
    return r;
}

/* ------------------------------------------------------------------ sysORTable */
struct ns_sysor {
    struct sysORTable e;
    struct ns_sysor *next;
};
static struct ns_sysor *ns_sysor_list;

int register_sysORTable_sess(oid *oidin, size_t oidlen, const char *descr, netsnmp_session *ss)
{
    struct ns_sysor *n, **pp;
    if (!oidin || !oidlen) return SYS_ORTABLE_REGISTRATION_FAILED;
    n = (struct ns_sysor *)calloc(1, sizeof(*n));
    if (!n) return SYS_ORTABLE_REGISTRATION_FAILED;
    n->e.OR_descr = mos_ns13_strdup(descr ? descr : "");
    n->e.OR_oid = (oid *)mos_ns13_memdup(oidin, oidlen * sizeof(oid));
    if (!n->e.OR_descr || !n->e.OR_oid) {
        free(n->e.OR_descr);
        free(n->e.OR_oid);
        free(n);
        return SYS_ORTABLE_REGISTRATION_FAILED;
    }
    n->e.OR_oidlen = oidlen;
    n->e.OR_sess = ss;
    n->e.OR_uptime = netsnmp_get_agent_uptime();
    for (pp = &ns_sysor_list; *pp; pp = &(*pp)->next)
        ;
    *pp = n;
    snmp_call_callbacks(SNMP_CALLBACK_APPLICATION, SNMPD_CALLBACK_REG_SYSOR, &n->e);
    return SYS_ORTABLE_REGISTERED_OK;
}

int register_sysORTable(oid *oidin, size_t oidlen, const char *descr) { return register_sysORTable_sess(oidin, oidlen, descr, NULL); }

static void ns_sysor_free(struct ns_sysor *n)
{
    snmp_call_callbacks(SNMP_CALLBACK_APPLICATION, SNMPD_CALLBACK_UNREG_SYSOR, &n->e);
    free(n->e.OR_descr);
    free(n->e.OR_oid);
    free(n);
}

int unregister_sysORTable_sess(oid *oidin, size_t oidlen, netsnmp_session *ss)
{
    struct ns_sysor **pp, *n;
    for (pp = &ns_sysor_list; (n = *pp) != NULL; pp = &n->next)
        if (n->e.OR_sess == ss && !snmp_oid_compare(oidin, oidlen, n->e.OR_oid, n->e.OR_oidlen)) {
            *pp = n->next;
            ns_sysor_free(n);
            return SYS_ORTABLE_UNREGISTERED_OK;
        }
    return SYS_ORTABLE_NO_SUCH_REGISTRATION;
}

int unregister_sysORTable(oid *oidin, size_t oidlen) { return unregister_sysORTable_sess(oidin, oidlen, NULL); }

void unregister_sysORTable_by_session(netsnmp_session *ss)
{
    struct ns_sysor **pp = &ns_sysor_list, *n;
    while ((n = *pp) != NULL) {
        if (n->e.OR_sess == ss) {
            *pp = n->next;
            ns_sysor_free(n);
        } else {
            pp = &n->next;
        }
    }
}

void netsnmp_sysORTable_foreach(void (*f)(const struct sysORTable *, void *), void *c)
{
    struct ns_sysor *n, *nx;
    for (n = ns_sysor_list; n; n = nx) {
        nx = n->next;
        f(&n->e, c);
    }
}

void shutdown_agent_sysORTable(void)
{
    while (ns_sysor_list) {
        struct ns_sysor *n = ns_sysor_list->next;
        ns_sysor_free(ns_sysor_list);
        ns_sysor_list = n;
    }
}

void init_agent_sysORTable(void)
{
    /* uma inicialização nova começa com a tabela vazia */
    shutdown_agent_sysORTable();
    ns_start_check();
}

/* ------------------------------------------------------------------ configuração do agente */
void snmpd_register_config_handler(const char *token, void (*parser)(const char *, char *), void (*releaser)(void), const char *help)
{
    register_app_config_handler(token, parser, releaser, help);
}

void snmpd_register_const_config_handler(const char *token, void (*parser)(const char *, const char *), void (*releaser)(void), const char *help)
{
    const char *app = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_APPTYPE);
    register_const_config_handler(app ? app : "snmpd", token, parser, releaser, help);
}

void snmpd_unregister_config_handler(const char *token) { unregister_app_config_handler(token); }

void snmpd_store_config(const char *line)
{
    const char *app = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_APPTYPE);
    read_config_store(app ? app : "snmpd", line);
}

void update_config(void)
{
    snmp_call_callbacks(SNMP_CALLBACK_APPLICATION, SNMPD_CALLBACK_PRE_UPDATE_CONFIG, NULL);
    free_config();
    read_configs();
}

static void ns_parse_agentaddress(const char *token, char *cptr)
{
    char buf[1024];
    const char *cur = netsnmp_ds_get_string(NETSNMP_DS_APPLICATION_ID, NETSNMP_DS_AGENT_PORTS);
    (void)token;
    if (cur && *cur) snprintf(buf, sizeof(buf), "%s,%s", cur, cptr);
    else snprintf(buf, sizeof(buf), "%s", cptr);
    netsnmp_ds_set_string(NETSNMP_DS_APPLICATION_ID, NETSNMP_DS_AGENT_PORTS, buf);
}

static void ns_parse_agentuser(const char *token, char *cptr)
{
    (void)token;
    if (cptr[0] == '#') netsnmp_ds_set_int(NETSNMP_DS_APPLICATION_ID, NETSNMP_DS_AGENT_USERID, atoi(cptr + 1));
    else if (cptr[0] >= '0' && cptr[0] <= '9') netsnmp_ds_set_int(NETSNMP_DS_APPLICATION_ID, NETSNMP_DS_AGENT_USERID, atoi(cptr));
    else config_perror("User not found in passwd database");
}

static void ns_parse_agentgroup(const char *token, char *cptr)
{
    (void)token;
    if (cptr[0] == '#') netsnmp_ds_set_int(NETSNMP_DS_APPLICATION_ID, NETSNMP_DS_AGENT_GROUPID, atoi(cptr + 1));
    else if (cptr[0] >= '0' && cptr[0] <= '9') netsnmp_ds_set_int(NETSNMP_DS_APPLICATION_ID, NETSNMP_DS_AGENT_GROUPID, atoi(cptr));
    else config_perror("Group not found in group database");
}

void init_agent_read_config(const char *app)
{
    if (app) netsnmp_ds_set_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_APPTYPE, app);
    else app = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_APPTYPE);
    register_app_config_handler("authtrapenable", snmpd_parse_config_authtrap, NULL, "1 | 2\t\t(1 = enable, 2 = disable)");
    register_app_config_handler("pauthtrapenable", snmpd_parse_config_authtrap, NULL, NULL);
    if (netsnmp_ds_get_boolean(NETSNMP_DS_APPLICATION_ID, NETSNMP_DS_AGENT_ROLE) == MASTER_AGENT) {
        register_app_config_handler("trapsink", snmpd_parse_config_trapsink, snmpd_free_trapsinks, "host [community] [port]");
        register_app_config_handler("trap2sink", snmpd_parse_config_trap2sink, NULL, "host [community] [port]");
        register_app_config_handler("informsink", snmpd_parse_config_informsink, NULL, "host [community] [port]");
        register_app_config_handler("trapsess", snmpd_parse_config_trapsess, NULL, "[snmpcmdargs] host");
    }
    register_app_config_handler("trapcommunity", snmpd_parse_config_trapcommunity, snmpd_free_trapcommunity, "community-string");
    register_app_config_handler("agentuser", ns_parse_agentuser, NULL, "userid");
    register_app_config_handler("agentgroup", ns_parse_agentgroup, NULL, "groupid");
    register_app_config_handler("agentaddress", ns_parse_agentaddress, NULL, "SNMP bind address");
    netsnmp_ds_register_config(ASN_BOOLEAN, app ? app : "snmpd", "quit", NETSNMP_DS_APPLICATION_ID, NETSNMP_DS_AGENT_QUIT_IMMEDIATELY);
    netsnmp_ds_register_config(ASN_BOOLEAN, app ? app : "snmpd", "leave_pidfile", NETSNMP_DS_APPLICATION_ID, NETSNMP_DS_AGENT_LEAVE_PIDFILE);
    netsnmp_ds_register_config(ASN_INTEGER, app ? app : "snmpd", "maxGetbulkRepeats", NETSNMP_DS_APPLICATION_ID, NETSNMP_DS_AGENT_MAX_GETBULKREPEATS);
    netsnmp_ds_register_config(ASN_INTEGER, app ? app : "snmpd", "maxGetbulkResponses", NETSNMP_DS_APPLICATION_ID,
                               NETSNMP_DS_AGENT_MAX_GETBULKRESPONSES);
    netsnmp_init_handler_conf();
}

/* ------------------------------------------------------------------ módulos */
struct ns_module_list {
    char *name;
    struct ns_module_list *next;
};
static struct ns_module_list *ns_init_list, *ns_noinit_list;

void add_to_init_list(char *module_list)
{
    char buf[1024], *tok, *st = NULL;
    struct ns_module_list **list;
    const char *cp = module_list;
    if (!cp) return;
    if (*cp == '-' || *cp == '!') {
        list = &ns_noinit_list;
        cp++;
    } else {
        list = &ns_init_list;
    }
    snprintf(buf, sizeof(buf), "%s", cp);
    for (tok = strtok_r(buf, ", :", &st); tok; tok = strtok_r(NULL, ", :", &st)) {
        struct ns_module_list *n = (struct ns_module_list *)calloc(1, sizeof(*n));
        if (!n) return;
        n->name = mos_ns13_strdup(tok);
        if (!n->name) {
            free(n);
            return;
        }
        n->next = *list;
        *list = n;
    }
}

int should_init(const char *module_name)
{
    struct ns_module_list *l;
    if (ns_init_list) {
        for (l = ns_init_list; l; l = l->next)
            if (!strcmp(l->name, module_name)) return 1;
        return 0;
    }
    for (l = ns_noinit_list; l; l = l->next)
        if (!strcmp(l->name, module_name)) return 0;
    return 1;
}

/* ------------------------------------------------------------------ snmp_vars.h */
static netsnmp_session *ns_callback_master;
static int ns_agent_inited;

int init_agent(const char *app)
{
    int r = 0;
    if (ns_agent_inited++) return 0;
    ns_start_check();
    netsnmp_container_init_list();
    init_agent_read_config(app);
    init_traps();
    init_agent_sysORTable();
    netsnmp_init_helpers();
    setup_tree();
    /* a sessão de callback deixa os subagentes no mesmo processo falarem com o mestre */
    ns_callback_master = netsnmp_callback_open(0, handle_snmp_packet, netsnmp_agent_check_packet, netsnmp_agent_check_parse);
    if (!ns_callback_master) r = 1;
    return r;
}

void shutdown_agent(void)
{
    shutdown_tree();
    shutdown_agent_sysORTable();
    netsnmp_clear_handler_list();
    snmpd_free_trapsinks();
    snmpd_free_trapcommunity();
    netsnmp_addrcache_destroy();
    if (ns_callback_master) {
        snmp_close(ns_callback_master);
        ns_callback_master = NULL;
    }
    netsnmp_clear_callback_list();
    ns_agent_inited = 0;
}

void netsnmp_enable_subagent(void) { netsnmp_ds_set_boolean(NETSNMP_DS_APPLICATION_ID, NETSNMP_DS_AGENT_ROLE, SUB_AGENT); }

/* ------------------------------------------------------------------ old_api.h */
static int ns_old_api_helper(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                             netsnmp_request_info *requests)
{
    netsnmp_old_api_info *oi = (netsnmp_old_api_info *)handler->myvoid;
    struct variable compat;
    oid save[MAX_OID_LEN];
    size_t savelen;
    int exact = 1, status;
    (void)reginfo;
    memcpy(&compat, oi->var, sizeof(compat));
    switch (reqinfo->mode) {
    case MODE_GETNEXT:
    case MODE_GETBULK:
        exact = 0;
        /* fallthrough */
    case MODE_GET:
        for (; requests; requests = requests->next) {
            netsnmp_variable_list *v = requests->requestvb;
            WriteMethod *wm = NULL;
            size_t var_len = 0, len;
            u_char *access;
            if (v->name_length > MAX_OID_LEN) continue;
            memcpy(save, v->name, v->name_length * sizeof(oid));
            savelen = len = v->name_length;
            ns_current_asp = reqinfo->asp;
            access = (*oi->var->findVar)(&compat, save, &len, exact, &var_len, &wm);
            ns_current_asp = NULL;
            if (access && (exact || snmp_oid_compare(save, len, v->name, v->name_length) > 0)) {
                if (!exact) snmp_set_var_objid(v, save, len);
                if ((u_char)compat.type == ASN_PRIV_RETRY) continue;
                snmp_set_var_typed_value(v, (u_char)compat.type, access, var_len);
                if ((u_char)compat.type == ASN_OBJECT_ID && var_len % sizeof(oid)) snmp_set_var_typed_value(v, SNMP_NOSUCHINSTANCE, NULL, 0);
            } else if (exact) {
                netsnmp_set_request_error(reqinfo, requests, SNMP_NOSUCHINSTANCE);
            }
            (void)savelen;
        }
        break;
    case MODE_SET_RESERVE1:
    case MODE_SET_RESERVE2:
    case MODE_SET_ACTION:
    case MODE_SET_COMMIT:
    case MODE_SET_FREE:
    case MODE_SET_UNDO:
        for (; requests; requests = requests->next) {
            netsnmp_variable_list *v = requests->requestvb;
            netsnmp_old_api_cache *c = (netsnmp_old_api_cache *)netsnmp_request_get_list_data(requests, "old_api");
            if (!c) {
                WriteMethod *wm = NULL;
                size_t var_len = 0, len = v->name_length;
                if (len > MAX_OID_LEN) continue;
                memcpy(save, v->name, len * sizeof(oid));
                c = (netsnmp_old_api_cache *)calloc(1, sizeof(*c));
                if (!c) {
                    netsnmp_set_request_error(reqinfo, requests, SNMP_ERR_RESOURCEUNAVAILABLE);
                    continue;
                }
                ns_current_asp = reqinfo->asp;
                c->data = (*oi->var->findVar)(&compat, save, &len, 1, &var_len, &wm);
                ns_current_asp = NULL;
                c->write_method = wm;
                netsnmp_request_add_list_data(requests, netsnmp_create_data_list("old_api", c, free));
            }
            if (!c->write_method) {
                netsnmp_set_request_error(reqinfo, requests, SNMP_ERR_NOTWRITABLE);
                continue;
            }
            ns_current_asp = reqinfo->asp;
            status = (*c->write_method)(reqinfo->mode, v->val.string, v->type, v->val_len, c->data, v->name, v->name_length);
            ns_current_asp = NULL;
            if (status) netsnmp_set_request_error(reqinfo, requests, status);
        }
        break;
    }
    return SNMP_ERR_NOERROR;
}

static void ns_old_api_free(void *p)
{
    netsnmp_old_api_info *oi = (netsnmp_old_api_info *)p;
    if (!oi) return;
    free(oi->var);
    free(oi);
}

int netsnmp_register_old_api(const char *moduleName, struct variable *var, size_t varsize, size_t numvars, oid *mibloc, size_t mibloclen,
                             int priority, int range_subid, oid range_ubound, netsnmp_session *ss, const char *context, int timeout, int flags)
{
    size_t i;
    int rc = MIB_REGISTERED_OK;
    if (!var || !mibloc) return MIB_REGISTRATION_FAILED;
    for (i = 0; i < numvars; i++) {
        struct variable *vp = (struct variable *)((char *)var + i * varsize);
        netsnmp_old_api_info *oi;
        netsnmp_handler_registration *reg;
        struct variable *copy;
        oid name[MAX_OID_LEN];
        size_t nlen = mibloclen + vp->namelen;
        if (nlen > MAX_OID_LEN) return MIB_REGISTRATION_FAILED;
        memcpy(name, mibloc, mibloclen * sizeof(oid));
        memcpy(name + mibloclen, vp->name, vp->namelen * sizeof(oid));
        copy = (struct variable *)calloc(1, varsize > sizeof(struct variable) ? varsize : sizeof(struct variable));
        oi = (netsnmp_old_api_info *)calloc(1, sizeof(*oi));
        if (!copy || !oi) {
            free(copy);
            free(oi);
            return MIB_REGISTRATION_FAILED;
        }
        memcpy(copy, vp, varsize);
        memcpy(copy->name, name, nlen * sizeof(oid));
        copy->namelen = (u_char)nlen;
        oi->var = copy;
        oi->varsize = varsize;
        oi->numvars = 1;
        oi->ss = ss;
        oi->flags = flags;
        reg = netsnmp_create_handler_registration(moduleName, ns_old_api_helper, name, nlen, HANDLER_CAN_RWRITE);
        if (!reg) {
            ns_old_api_free(oi);
            return MIB_REGISTRATION_FAILED;
        }
        reg->handler->myvoid = oi;
        reg->handler->data_free = ns_old_api_free;
        reg->priority = priority;
        reg->range_subid = range_subid;
        reg->range_ubound = range_ubound;
        reg->timeout = timeout;
        reg->contextName = context ? mos_ns13_strdup(context) : NULL;
        rc = netsnmp_register_mib(moduleName, NULL, 0, 0, reg->rootoid, reg->rootoid_len, priority, range_subid, range_ubound, ss, context, timeout,
                                  flags, reg, 1);
        if (rc == MIB_REGISTERED_OK && !(reg->modes & HANDLER_CAN_GETBULK)) {
            /* o bulk_to_next entra depois do registro, como no netsnmp_register_handler */
            netsnmp_inject_handler(reg, netsnmp_get_bulk_to_next_handler());
        }
        if (rc == MIB_DUPLICATE_REGISTRATION) {
            netsnmp_handler_registration_free(reg);
            rc = MIB_REGISTERED_OK;
        } else if (rc != MIB_REGISTERED_OK) {
            netsnmp_handler_registration_free(reg);
            return rc;
        }
    }
    return rc;
}

netsnmp_agent_session *netsnmp_get_current_agent_session(void) { return ns_current_asp; }

/* ------------------------------------------------------------------ null.h */
static int ns_null_handler(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                           netsnmp_request_info *requests)
{
    (void)handler;
    (void)reginfo;
    switch (reqinfo->mode) {
    case MODE_GETNEXT:
    case MODE_GETBULK:
        /* nada aqui: o agente segue para a próxima subárvore */
        return SNMP_ERR_NOERROR;
    case MODE_GET:
        netsnmp_set_all_requests_error(reqinfo, requests, SNMP_NOSUCHOBJECT);
        return SNMP_ERR_NOERROR;
    default:
        netsnmp_set_all_requests_error(reqinfo, requests, SNMP_ERR_NOSUCHNAME);
        return SNMP_ERR_NOERROR;
    }
}

int netsnmp_register_null_context(oid *loc, size_t loc_len, const char *contextName)
{
    netsnmp_handler_registration *reg;
    int rc;
    reg = netsnmp_create_handler_registration("null", ns_null_handler, loc, loc_len, HANDLER_CAN_DEFAULT | HANDLER_CAN_GETBULK);
    if (!reg) return MIB_REGISTRATION_FAILED;
    if (contextName) reg->contextName = mos_ns13_strdup(contextName);
    reg->priority = 255;
    rc = netsnmp_register_handler(reg);
    if (rc != MIB_REGISTERED_OK) netsnmp_handler_registration_free(reg);
    return rc;
}

int netsnmp_register_null(oid *loc, size_t loc_len) { return netsnmp_register_null_context(loc, loc_len, ""); }

/* ------------------------------------------------------------------ statistic */
static int ns_stat_handler(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                           netsnmp_request_info *requests)
{
    long *p = (long *)handler->myvoid;
    (void)reginfo;
    if (reqinfo->mode != MODE_GET) return SNMP_ERR_NOERROR;
    for (; requests; requests = requests->next) {
        netsnmp_variable_list *v = requests->requestvb;
        size_t rl = reginfo->rootoid_len;
        if (v->name_length != rl + 2) continue;
        snmp_set_var_typed_integer(v, ASN_COUNTER, (long)snmp_get_statistic((int)(p[1] + (long)v->name[rl] - p[0])));
    }
    return SNMP_ERR_NOERROR;
}

int netsnmp_register_statistic_handler(netsnmp_handler_registration *reginfo, oid start, int begin, int end)
{
    netsnmp_mib_handler *h;
    long *p;
    if (!reginfo) return MIB_REGISTRATION_FAILED;
    p = (long *)calloc(2, sizeof(long));
    h = netsnmp_create_handler("statistic", ns_stat_handler);
    if (!p || !h) {
        free(p);
        netsnmp_handler_free(h);
        return MIB_REGISTRATION_FAILED;
    }
    p[0] = (long)start;
    p[1] = begin;
    h->myvoid = p;
    h->data_free = free;
    netsnmp_inject_handler(reginfo, h);
    return netsnmp_register_scalar_group(reginfo, start, start + (oid)(end - begin));
}

/* ------------------------------------------------------------------ agent_trap.h */
struct ns_sink {
    netsnmp_session *sesp;
    int pdutype;
    int version;
    struct ns_sink *next;
};
static struct ns_sink *ns_sinks;
static char *ns_trapcommunity;
int snmp_enableauthentraps = SNMP_AUTHENTICATED_TRAPS_DISABLED;
int snmp_enableauthentrapsset = 0;
static const oid ns_sysuptime_oid[] = {1, 3, 6, 1, 2, 1, 1, 3, 0};
static const oid ns_snmptrap_oid[] = {1, 3, 6, 1, 6, 3, 1, 1, 4, 1, 0};
static const oid ns_snmptrapenterprise_oid[] = {1, 3, 6, 1, 6, 3, 1, 1, 4, 3, 0};
static const oid ns_snmptraps_oid[] = {1, 3, 6, 1, 6, 3, 1, 1, 5};
/* sysObjectID do Net-SNMP no macOS (netSnmpAgentOIDs.macosx) e o ramo das notificações */
static const oid ns_sysoid[] = {1, 3, 6, 1, 4, 1, 8072, 3, 2, 16};
static const oid ns_enterprisetrap[] = {1, 3, 6, 1, 4, 1, 8072, 4};

int add_trap_session(netsnmp_session *ss, int pdutype, int confirm, int version)
{
    struct ns_sink *n;
    if (!ss) return 0;
    n = (struct ns_sink *)calloc(1, sizeof(*n));
    if (!n) return 0;
    n->sesp = ss;
    n->pdutype = confirm ? SNMP_MSG_INFORM : pdutype;
    n->version = version;
    n->next = ns_sinks;
    ns_sinks = n;
    return 1;
}

int remove_trap_session(netsnmp_session *ss)
{
    struct ns_sink **pp, *n;
    for (pp = &ns_sinks; (n = *pp) != NULL; pp = &n->next)
        if (n->sesp == ss) {
            *pp = n->next;
            free(n);
            return 1;
        }
    return 0;
}

int create_trap_session(char *sink, u_short sinkport, char *com, int version, int pdutype)
{
    netsnmp_session session, *sesp;
    char host[512];
    snmp_sess_init(&session);
    session.version = version;
    if (sinkport) {
        snprintf(host, sizeof(host), "%s:%u", sink, (unsigned)sinkport);
        session.peername = host;
    } else {
        session.peername = sink;
    }
    session.remote_port = sinkport;
    if (com) {
        session.community = (u_char *)com;
        session.community_len = strlen(com);
    }
    if (version == SNMP_VERSION_3 && pdutype != SNMP_MSG_INFORM) session.flags |= SNMP_FLAGS_DONT_PROBE;
    sesp = snmp_open(&session);
    if (!sesp) {
        snmp_sess_perror("snmpd: create_trap_session", &session);
        return 0;
    }
    return add_trap_session(sesp, pdutype, pdutype == SNMP_MSG_INFORM, version);
}

void snmpd_free_trapsinks(void)
{
    while (ns_sinks) {
        struct ns_sink *n = ns_sinks->next;
        snmp_close(ns_sinks->sesp);
        free(ns_sinks);
        ns_sinks = n;
    }
}

void snmpd_free_trapcommunity(void)
{
    free(ns_trapcommunity);
    ns_trapcommunity = NULL;
}

void snmpd_parse_config_trapcommunity(const char *word, char *cptr)
{
    (void)word;
    free(ns_trapcommunity);
    ns_trapcommunity = (char *)malloc(strlen(cptr) + 1);
    if (ns_trapcommunity) copy_nword(cptr, ns_trapcommunity, (int)strlen(cptr) + 1);
}

void snmpd_parse_config_authtrap(const char *token, char *cptr)
{
    int i = atoi(cptr);
    if (i == 0) {
        if (!strcmp(cptr, "enable")) i = SNMP_AUTHENTICATED_TRAPS_ENABLED;
        else if (!strcmp(cptr, "disable")) i = SNMP_AUTHENTICATED_TRAPS_DISABLED;
    }
    if (i < 1 || i > 2) {
        config_perror("authtrapenable must be 1 or 2");
        return;
    }
    if (!strcmp(token, "pauthtrapenable")) {
        if (snmp_enableauthentrapsset < 0) return;
        snmp_enableauthentrapsset = 0;
    } else {
        snmp_enableauthentrapsset = 1;
    }
    snmp_enableauthentraps = i;
}

static void ns_parse_sink(char *cptr, int version, int pdutype)
{
    char *sp, *cp, *pp = NULL, *st = NULL;
    u_short port = 0;
    sp = strtok_r(cptr, " \t\n", &st);
    if (!sp) {
        config_perror("missing trap destination");
        return;
    }
    cp = strtok_r(NULL, " \t\n", &st);
    if (cp) pp = strtok_r(NULL, " \t\n", &st);
    if (pp) port = (u_short)atoi(pp);
    if (!cp) cp = ns_trapcommunity;
    if (!create_trap_session(sp, port, cp, version, pdutype)) {
        char buf[600];
        snprintf(buf, sizeof(buf), "cannot create trap destination: %s", sp);
        config_perror(buf);
    }
}

void snmpd_parse_config_trapsink(const char *token, char *cptr)
{
    (void)token;
    ns_parse_sink(cptr, SNMP_VERSION_1, SNMP_MSG_TRAP);
}

void snmpd_parse_config_trap2sink(const char *word, char *cptr)
{
    (void)word;
    ns_parse_sink(cptr, SNMP_VERSION_2c, SNMP_MSG_TRAP2);
}

void snmpd_parse_config_informsink(const char *word, char *cptr)
{
    (void)word;
    ns_parse_sink(cptr, SNMP_VERSION_2c, SNMP_MSG_INFORM);
}

static int ns_trapsess_inform;

static void ns_trapsess_opt(int argc, char *const *argv, int opt)
{
    (void)argc;
    (void)argv;
    if (opt == 'C' && optarg) {
        const char *c;
        for (c = optarg; *c; c++)
            if (*c == 'i') ns_trapsess_inform = 1;
    }
}

void snmpd_parse_config_trapsess(const char *word, char *cptr)
{
    char *argv[64], buf[2048], *st = NULL, *tok;
    int argc = 0, rc;
    netsnmp_session session, *ss;
    netsnmp_transport *t;
    (void)word;
    snprintf(buf, sizeof(buf), "%s", cptr);
    argv[argc++] = (char *)"snmpd-trapsess";
    for (tok = strtok_r(buf, " \t\n", &st); tok && argc < 63; tok = strtok_r(NULL, " \t\n", &st)) argv[argc++] = tok;
    argv[argc] = NULL;
    ns_trapsess_inform = 0;
    rc = netsnmp_parse_args(argc, argv, &session, "C:", ns_trapsess_opt, NETSNMP_PARSE_ARGS_NOLOGGING | NETSNMP_PARSE_ARGS_NOZERO);
    if (rc < 0) {
        config_perror("snmpd: failed to parse this line.");
        return;
    }
    t = netsnmp_transport_open_client("snmptrap", session.peername);
    if (!t) {
        config_perror("snmpd: failed to parse this line.");
        return;
    }
    if (session.version == SNMP_VERSION_3 && !ns_trapsess_inform) {
        /* trap v3 sem confirmação: o agente é a fonte autoritativa */
        u_char eng[SNMP_MAXBUF_SMALL];
        size_t el = snmpv3_get_engineID(eng, sizeof(eng));
        session.securityEngineID = (u_char *)mos_ns13_memdup(eng, el);
        session.securityEngineIDLen = session.securityEngineID ? el : 0;
        session.flags |= SNMP_FLAGS_DONT_PROBE;
    }
    ss = snmp_add(&session, t, NULL, NULL);
    if (!ss) {
        config_perror("snmpd: failed to parse this line or the remote trap receiver is down.  Possible cause:");
        snmp_sess_perror("snmpd: snmpd_parse_config_trapsess()", &session);
        return;
    }
    add_trap_session(ss, ns_trapsess_inform ? SNMP_MSG_INFORM : (session.version == SNMP_VERSION_1 ? SNMP_MSG_TRAP : SNMP_MSG_TRAP2),
                     ns_trapsess_inform, session.version);
}

static void ns_traps_shutdown_free(void) { snmpd_free_trapsinks(); }

static int ns_traps_shutdown(int majorID, int minorID, void *serverarg, void *clientarg)
{
    (void)majorID;
    (void)minorID;
    (void)serverarg;
    (void)clientarg;
    ns_traps_shutdown_free();
    return SNMPERR_SUCCESS;
}

void init_traps(void)
{
    snmp_register_callback(SNMP_CALLBACK_LIBRARY, SNMP_CALLBACK_SHUTDOWN, ns_traps_shutdown, NULL);
}

netsnmp_pdu *convert_v2pdu_to_v1(netsnmp_pdu *template_v2pdu)
{
    netsnmp_pdu *p;
    netsnmp_variable_list *v, *prev, *trapoid;
    size_t len;
    if (!template_v2pdu) return NULL;
    p = snmp_clone_pdu(template_v2pdu);
    if (!p) return NULL;
    p->command = SNMP_MSG_TRAP;
    p->version = SNMP_VERSION_1;
    v = p->variables;
    if (!v || snmp_oid_compare(v->name, v->name_length, ns_sysuptime_oid, 9)) {
        snmp_free_pdu(p);
        return NULL;
    }
    p->time = v->val.integer ? (u_long)*v->val.integer : 0;
    trapoid = v->next_variable;
    if (!trapoid || snmp_oid_compare(trapoid->name, trapoid->name_length, ns_snmptrap_oid, 11) || trapoid->type != ASN_OBJECT_ID) {
        snmp_free_pdu(p);
        return NULL;
    }
    len = trapoid->val_len / sizeof(oid);
    if (len == 10 && !snmp_oid_ncompare(trapoid->val.objid, len, ns_snmptraps_oid, 9, 9)) {
        /* notificação padrão: trap genérico */
        p->trap_type = (long)trapoid->val.objid[9] - 1;
        p->specific_type = 0;
        free(p->enterprise);
        p->enterprise = NULL;
        for (v = trapoid->next_variable; v; v = v->next_variable)
            if (!snmp_oid_compare(v->name, v->name_length, ns_snmptrapenterprise_oid, 11) && v->type == ASN_OBJECT_ID) {
                p->enterprise = (oid *)mos_ns13_memdup(v->val.objid, v->val_len);
                p->enterprise_length = v->val_len / sizeof(oid);
            }
        if (!p->enterprise) {
            p->enterprise = (oid *)mos_ns13_memdup(ns_sysoid, sizeof(ns_sysoid));
            p->enterprise_length = sizeof(ns_sysoid) / sizeof(oid);
        }
    } else {
        p->trap_type = SNMP_TRAP_ENTERPRISESPECIFIC;
        p->specific_type = (long)trapoid->val.objid[len - 1];
        len--;
        if (len > 0 && trapoid->val.objid[len - 1] == 0) len--;
        free(p->enterprise);
        p->enterprise = (oid *)mos_ns13_memdup(trapoid->val.objid, len * sizeof(oid));
        p->enterprise_length = len;
    }
    /* tira sysUpTime, snmpTrapOID e snmpTrapEnterprise; Counter64 não existe em v1 */
    prev = NULL;
    v = p->variables;
    while (v) {
        netsnmp_variable_list *n = v->next_variable;
        int drop = !snmp_oid_compare(v->name, v->name_length, ns_sysuptime_oid, 9) || !snmp_oid_compare(v->name, v->name_length, ns_snmptrap_oid, 11) ||
                   !snmp_oid_compare(v->name, v->name_length, ns_snmptrapenterprise_oid, 11);
        if (v->type == ASN_COUNTER64) {
            snmp_free_pdu(p);
            return NULL;
        }
        if (drop) {
            if (prev) prev->next_variable = n;
            else p->variables = n;
            v->next_variable = NULL;
            snmp_free_varbind(v);
        } else {
            prev = v;
        }
        v = n;
    }
    return p;
}

netsnmp_pdu *convert_v1pdu_to_v2(netsnmp_pdu *template_v1pdu)
{
    netsnmp_pdu *p;
    netsnmp_variable_list *first = NULL, *v;
    oid trapoid[MAX_OID_LEN + 2];
    size_t tl;
    long t;
    if (!template_v1pdu) return NULL;
    p = snmp_clone_pdu(template_v1pdu);
    if (!p) return NULL;
    p->command = SNMP_MSG_TRAP2;
    p->version = SNMP_VERSION_2c;
    if (template_v1pdu->trap_type != SNMP_TRAP_ENTERPRISESPECIFIC) {
        memcpy(trapoid, ns_snmptraps_oid, sizeof(ns_snmptraps_oid));
        trapoid[9] = (oid)template_v1pdu->trap_type + 1;
        tl = 10;
    } else {
        tl = template_v1pdu->enterprise_length;
        if (tl > MAX_OID_LEN) tl = MAX_OID_LEN;
        memcpy(trapoid, template_v1pdu->enterprise, tl * sizeof(oid));
        trapoid[tl++] = 0;
        trapoid[tl++] = (oid)template_v1pdu->specific_type;
    }
    t = (long)template_v1pdu->time;
    snmp_varlist_add_variable(&first, ns_sysuptime_oid, 9, ASN_TIMETICKS, &t, sizeof(t));
    snmp_varlist_add_variable(&first, ns_snmptrap_oid, 11, ASN_OBJECT_ID, trapoid, tl * sizeof(oid));
    if (!first || !first->next_variable) {
        snmp_free_varbind(first);
        snmp_free_pdu(p);
        return NULL;
    }
    first->next_variable->next_variable = p->variables;
    p->variables = first;
    for (v = p->variables; v; v = v->next_variable)
        if (!snmp_oid_compare(v->name, v->name_length, ns_snmptrapenterprise_oid, 11)) break;
    if (!v && template_v1pdu->enterprise)
        snmp_varlist_add_variable(&p->variables, ns_snmptrapenterprise_oid, 11, ASN_OBJECT_ID, template_v1pdu->enterprise,
                                  template_v1pdu->enterprise_length * sizeof(oid));
    return p;
}

static struct ns_sink *ns_sink_of(netsnmp_session *s)
{
    struct ns_sink *k;
    for (k = ns_sinks; k; k = k->next)
        if (k->sesp == s) return k;
    return NULL;
}

void send_trap_to_sess(netsnmp_session *sess, netsnmp_pdu *template_pdu)
{
    netsnmp_pdu *pdu;
    struct ns_sink *k;
    if (!sess || !template_pdu) return;
    if (sess->version == SNMP_VERSION_1 && template_pdu->command != SNMP_MSG_TRAP) return;
    if (sess->version != SNMP_VERSION_1 && template_pdu->command == SNMP_MSG_TRAP) return;
    pdu = snmp_clone_pdu(template_pdu);
    if (!pdu) return;
    pdu->sessid = sess->sessid;
    k = ns_sink_of(sess);
    if (k && k->pdutype == SNMP_MSG_INFORM && pdu->command == SNMP_MSG_TRAP2) pdu->command = SNMP_MSG_INFORM;
    if (pdu->command == SNMP_MSG_INFORM) pdu->flags |= UCD_MSG_FLAG_EXPECT_RESPONSE;
    else pdu->flags &= ~UCD_MSG_FLAG_EXPECT_RESPONSE;
    if (sess->version == SNMP_VERSION_3 && pdu->command != SNMP_MSG_INFORM && !pdu->securityEngineIDLen) {
        u_char eng[SNMP_MAXBUF_SMALL];
        size_t el = snmpv3_get_engineID(eng, sizeof(eng));
        pdu->securityEngineID = (u_char *)mos_ns13_memdup(eng, el);
        pdu->securityEngineIDLen = pdu->securityEngineID ? el : 0;
        if (!pdu->contextEngineIDLen) {
            pdu->contextEngineID = (u_char *)mos_ns13_memdup(eng, el);
            pdu->contextEngineIDLen = pdu->contextEngineID ? el : 0;
        }
    }
    if (snmp_send(sess, pdu) == 0) {
        snmp_sess_perror("snmpd: send_trap", sess);
        snmp_free_pdu(pdu);
    } else {
        snmp_increment_statistic(STAT_SNMPOUTTRAPS);
        snmp_increment_statistic(STAT_SNMPOUTPKTS);
    }
}

int netsnmp_send_traps(int trap, int specific, const oid *enterprise, int enterprise_length, netsnmp_variable_list *vars, const char *context,
                       int flags)
{
    netsnmp_pdu *v2, *v1 = NULL;
    netsnmp_variable_list *first = NULL, *v;
    struct ns_sink *k;
    long uptime = (long)netsnmp_get_agent_uptime();
    oid trapoid[MAX_OID_LEN + 2];
    size_t tl;
    (void)flags;
    v2 = snmp_pdu_create(SNMP_MSG_TRAP2);
    if (!v2) return -1;
    v2->version = SNMP_VERSION_2c;
    if (context) {
        v2->contextName = mos_ns13_strdup(context);
        v2->contextNameLen = strlen(context);
    }
    if (trap == -1) {
        /* as variáveis já trazem snmpTrapOID; falta só o sysUpTime se não vier */
        if (!vars || snmp_oid_compare(vars->name, vars->name_length, ns_sysuptime_oid, 9))
            snmp_varlist_add_variable(&first, ns_sysuptime_oid, 9, ASN_TIMETICKS, &uptime, sizeof(uptime));
    } else {
        snmp_varlist_add_variable(&first, ns_sysuptime_oid, 9, ASN_TIMETICKS, &uptime, sizeof(uptime));
        if (trap != SNMP_TRAP_ENTERPRISESPECIFIC) {
            memcpy(trapoid, ns_snmptraps_oid, sizeof(ns_snmptraps_oid));
            trapoid[9] = (oid)trap + 1;
            tl = 10;
        } else {
            tl = enterprise_length > MAX_OID_LEN ? MAX_OID_LEN : (size_t)enterprise_length;
            memcpy(trapoid, enterprise, tl * sizeof(oid));
            trapoid[tl++] = 0;
            trapoid[tl++] = (oid)specific;
        }
        snmp_varlist_add_variable(&first, ns_snmptrap_oid, 11, ASN_OBJECT_ID, trapoid, tl * sizeof(oid));
    }
    v2->variables = first;
    for (v = first; v && v->next_variable; v = v->next_variable)
        ;
    if (vars) {
        netsnmp_variable_list *c = snmp_clone_varbind(vars);
        if (v) v->next_variable = c;
        else v2->variables = c;
    }
    if (trap != -1 && trap != SNMP_TRAP_ENTERPRISESPECIFIC && enterprise)
        snmp_varlist_add_variable(&v2->variables, ns_snmptrapenterprise_oid, 11, ASN_OBJECT_ID, enterprise,
                                  (size_t)enterprise_length * sizeof(oid));
    /* subagentes no mesmo processo recebem pela callback */
    snmp_call_callbacks(SNMP_CALLBACK_APPLICATION, SNMPD_CALLBACK_SEND_TRAP2, v2);
    for (k = ns_sinks; k; k = k->next) {
        if (k->version == SNMP_VERSION_1) {
            if (!v1) v1 = convert_v2pdu_to_v1(v2);
            if (v1) send_trap_to_sess(k->sesp, v1);
        } else {
            send_trap_to_sess(k->sesp, v2);
        }
    }
    if (v1) {
        snmp_call_callbacks(SNMP_CALLBACK_APPLICATION, SNMPD_CALLBACK_SEND_TRAP1, v1);
        snmp_free_pdu(v1);
    }
    snmp_free_pdu(v2);
    return 0;
}

void send_enterprise_trap_vars(int trap, int specific, const oid *enterprise, int enterprise_length, netsnmp_variable_list *vars)
{
    netsnmp_send_traps(trap, specific, enterprise, enterprise_length, vars, NULL, 0);
}

void send_trap_vars_with_context(int trap, int specific, netsnmp_variable_list *vars, const char *context)
{
    if (trap == SNMP_TRAP_ENTERPRISESPECIFIC)
        netsnmp_send_traps(trap, specific, ns_enterprisetrap, (int)(sizeof(ns_enterprisetrap) / sizeof(oid)), vars, context, 0);
    else netsnmp_send_traps(trap, specific, ns_sysoid, (int)(sizeof(ns_sysoid) / sizeof(oid)), vars, context, 0);
}

void send_trap_vars(int trap, int specific, netsnmp_variable_list *vars) { send_trap_vars_with_context(trap, specific, vars, NULL); }

void send_easy_trap(int trap, int specific)
{
    if (trap == SNMP_TRAP_AUTHFAIL && snmp_enableauthentraps != SNMP_AUTHENTICATED_TRAPS_ENABLED) return;
    send_trap_vars(trap, specific, NULL);
}

void send_v2trap(netsnmp_variable_list *vars) { send_trap_vars(-1, -1, vars); }

void send_v3trap(netsnmp_variable_list *vars, const char *context) { send_trap_vars_with_context(-1, -1, vars, context); }

void send_trap_pdu(netsnmp_pdu *pdu)
{
    if (!pdu) return;
    if (pdu->command == SNMP_MSG_TRAP) {
        netsnmp_pdu *v2 = convert_v1pdu_to_v2(pdu);
        if (v2) {
            send_trap_vars(-1, -1, v2->variables);
            snmp_free_pdu(v2);
        }
        return;
    }
    send_trap_vars(-1, -1, pdu->variables);
}
