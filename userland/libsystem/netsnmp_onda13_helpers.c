/*
 * mOS libSystem — libnetsnmpagent.25: os helpers de handler (agent/helpers do Net-SNMP 5.6 do macOS):
 * instance, watcher, scalar, scalar_group, read_only, bulk_to_next, debug_handler, serialize, stash_cache,
 * stash_to_next, row_merge, mode_end_call, multiplexer, baby_steps e cache_handler. Escrito a partir das
 * assinaturas do SDK (usr/include/net-snmp/agent).
 */
#include "netsnmp_onda13.h"

static void ns_h_set_reqdata(netsnmp_agent_request_info *ri, const char *name, void *data, Netsnmp_Free_List_Data *fr)
{
    netsnmp_agent_remove_list_data(ri, name);
    netsnmp_agent_add_list_data(ri, netsnmp_create_data_list(name, data, fr));
}

static void ns_h_free_var(void *p) { snmp_free_var((netsnmp_variable_list *)p); }

/* ------------------------------------------------------------------ instance.h */
static int ns_instance_helper(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                              netsnmp_request_info *requests)
{
    int ret = SNMP_ERR_NOERROR, r;
    for (; requests; requests = requests->next) {
        netsnmp_variable_list *v = requests->requestvb;
        int cmp = snmp_oid_compare(v->name, v->name_length, reginfo->rootoid, reginfo->rootoid_len);
        switch (reqinfo->mode) {
        case MODE_GET:
            if (cmp) {
                netsnmp_set_request_error(reqinfo, requests, SNMP_NOSUCHINSTANCE);
                continue;
            }
            break;
        case MODE_GETNEXT:
        case MODE_GETBULK:
            if (cmp >= 0) continue; /* depois da instância: nada a responder aqui */
            snmp_set_var_objid(v, reginfo->rootoid, reginfo->rootoid_len);
            reqinfo->mode = MODE_GET;
            r = netsnmp_call_next_handler_one_request(handler, reginfo, reqinfo, requests);
            reqinfo->mode = MODE_GETNEXT;
            if (r != SNMP_ERR_NOERROR) ret = r;
            continue;
        default:
            if (cmp) {
                netsnmp_set_request_error(reqinfo, requests, reqinfo->mode == MODE_SET_RESERVE1 ? SNMP_ERR_NOCREATION : SNMP_ERR_NOTWRITABLE);
                continue;
            }
            break;
        }
        r = netsnmp_call_next_handler_one_request(handler, reginfo, reqinfo, requests);
        if (r != SNMP_ERR_NOERROR) ret = r;
    }
    return ret;
}

netsnmp_mib_handler *netsnmp_get_instance_handler(void)
{
    return netsnmp_create_handler("instance", ns_instance_helper);
}

int netsnmp_register_instance(netsnmp_handler_registration *reginfo)
{
    netsnmp_mib_handler *h = netsnmp_get_instance_handler();
    if (!h || !reginfo) return MIB_REGISTRATION_FAILED;
    h->flags |= MIB_HANDLER_INSTANCE;
    netsnmp_inject_handler(reginfo, h);
    return netsnmp_register_serialize(reginfo);
}

int netsnmp_register_read_only_instance(netsnmp_handler_registration *reginfo)
{
    if (!reginfo) return MIB_REGISTRATION_FAILED;
    netsnmp_inject_handler(reginfo, netsnmp_get_instance_handler());
    netsnmp_inject_handler(reginfo, netsnmp_get_read_only_handler());
    return netsnmp_register_serialize(reginfo);
}

/* registra um valor vigiado como instância (OID completo, já com o .0) */
static int ns_reg_watched(const char *name, const oid *reg_oid, size_t reg_oid_len, void *it, size_t size, u_char type, int modes,
                          Netsnmp_Node_Handler *subhandler, const char *contextName, int scalar)
{
    netsnmp_handler_registration *reg;
    netsnmp_watcher_info *wi;
    netsnmp_mib_handler *wh;
    int rc;
    if (!reg_oid || !it) return MIB_REGISTRATION_FAILED;
    if (subhandler) reg = netsnmp_create_handler_registration(name, subhandler, reg_oid, reg_oid_len, modes);
    else reg = netsnmp_handler_registration_create(name, NULL, reg_oid, reg_oid_len, modes);
    if (!reg) return MIB_REGISTRATION_FAILED;
    if (contextName) reg->contextName = mos_ns13_strdup(contextName);
    wi = netsnmp_create_watcher_info(it, size, type, WATCHER_FIXED_SIZE);
    if (!wi) {
        netsnmp_handler_registration_free(reg);
        return MIB_REGISTRATION_FAILED;
    }
    rc = scalar ? netsnmp_register_watched_scalar(reg, wi) : netsnmp_register_watched_instance(reg, wi);
    wh = netsnmp_find_handler_by_name(reg, "watcher");
    if (wh) wh->data_free = free;
    return rc;
}

int netsnmp_register_ulong_instance(const char *name, const oid *reg_oid, size_t reg_oid_len, u_long *it, Netsnmp_Node_Handler *subhandler)
{
    return ns_reg_watched(name, reg_oid, reg_oid_len, it, sizeof(u_long), ASN_UNSIGNED, HANDLER_CAN_RWRITE, subhandler, NULL, 0);
}

int netsnmp_register_ulong_instance_context(const char *name, const oid *reg_oid, size_t reg_oid_len, u_long *it, Netsnmp_Node_Handler *subhandler,
                                            const char *contextName)
{
    return ns_reg_watched(name, reg_oid, reg_oid_len, it, sizeof(u_long), ASN_UNSIGNED, HANDLER_CAN_RWRITE, subhandler, contextName, 0);
}

int netsnmp_register_read_only_ulong_instance(const char *name, const oid *reg_oid, size_t reg_oid_len, u_long *it, Netsnmp_Node_Handler *subhandler)
{
    return ns_reg_watched(name, reg_oid, reg_oid_len, it, sizeof(u_long), ASN_UNSIGNED, HANDLER_CAN_RONLY, subhandler, NULL, 0);
}

int netsnmp_register_read_only_ulong_instance_context(const char *name, const oid *reg_oid, size_t reg_oid_len, u_long *it,
                                                      Netsnmp_Node_Handler *subhandler, const char *contextName)
{
    return ns_reg_watched(name, reg_oid, reg_oid_len, it, sizeof(u_long), ASN_UNSIGNED, HANDLER_CAN_RONLY, subhandler, contextName, 0);
}

int netsnmp_register_read_only_counter32_instance(const char *name, const oid *reg_oid, size_t reg_oid_len, u_long *it,
                                                  Netsnmp_Node_Handler *subhandler)
{
    return ns_reg_watched(name, reg_oid, reg_oid_len, it, sizeof(u_long), ASN_COUNTER, HANDLER_CAN_RONLY, subhandler, NULL, 0);
}

int netsnmp_register_read_only_counter32_instance_context(const char *name, const oid *reg_oid, size_t reg_oid_len, u_long *it,
                                                          Netsnmp_Node_Handler *subhandler, const char *contextName)
{
    return ns_reg_watched(name, reg_oid, reg_oid_len, it, sizeof(u_long), ASN_COUNTER, HANDLER_CAN_RONLY, subhandler, contextName, 0);
}

int netsnmp_register_long_instance(const char *name, const oid *reg_oid, size_t reg_oid_len, long *it, Netsnmp_Node_Handler *subhandler)
{
    return ns_reg_watched(name, reg_oid, reg_oid_len, it, sizeof(long), ASN_INTEGER, HANDLER_CAN_RWRITE, subhandler, NULL, 0);
}

int netsnmp_register_long_instance_context(const char *name, const oid *reg_oid, size_t reg_oid_len, long *it, Netsnmp_Node_Handler *subhandler,
                                           const char *contextName)
{
    return ns_reg_watched(name, reg_oid, reg_oid_len, it, sizeof(long), ASN_INTEGER, HANDLER_CAN_RWRITE, subhandler, contextName, 0);
}

int netsnmp_register_read_only_long_instance(const char *name, const oid *reg_oid, size_t reg_oid_len, long *it, Netsnmp_Node_Handler *subhandler)
{
    return ns_reg_watched(name, reg_oid, reg_oid_len, it, sizeof(long), ASN_INTEGER, HANDLER_CAN_RONLY, subhandler, NULL, 0);
}

int netsnmp_register_read_only_long_instance_context(const char *name, const oid *reg_oid, size_t reg_oid_len, long *it,
                                                     Netsnmp_Node_Handler *subhandler, const char *contextName)
{
    return ns_reg_watched(name, reg_oid, reg_oid_len, it, sizeof(long), ASN_INTEGER, HANDLER_CAN_RONLY, subhandler, contextName, 0);
}

int netsnmp_register_int_instance(const char *name, const oid *reg_oid, size_t reg_oid_len, int *it, Netsnmp_Node_Handler *subhandler)
{
    return ns_reg_watched(name, reg_oid, reg_oid_len, it, sizeof(int), ASN_INTEGER, HANDLER_CAN_RWRITE, subhandler, NULL, 0);
}

int netsnmp_register_int_instance_context(const char *name, const oid *reg_oid, size_t reg_oid_len, int *it, Netsnmp_Node_Handler *subhandler,
                                          const char *contextName)
{
    return ns_reg_watched(name, reg_oid, reg_oid_len, it, sizeof(int), ASN_INTEGER, HANDLER_CAN_RWRITE, subhandler, contextName, 0);
}

int netsnmp_register_read_only_int_instance(const char *name, const oid *reg_oid, size_t reg_oid_len, int *it, Netsnmp_Node_Handler *subhandler)
{
    return ns_reg_watched(name, reg_oid, reg_oid_len, it, sizeof(int), ASN_INTEGER, HANDLER_CAN_RONLY, subhandler, NULL, 0);
}

int netsnmp_register_read_only_int_instance_context(const char *name, const oid *reg_oid, size_t reg_oid_len, int *it,
                                                    Netsnmp_Node_Handler *subhandler, const char *contextName)
{
    return ns_reg_watched(name, reg_oid, reg_oid_len, it, sizeof(int), ASN_INTEGER, HANDLER_CAN_RONLY, subhandler, contextName, 0);
}

/* número guardado num arquivo de texto (uma linha) */
struct ns_numfile {
    char *file;
    int type;
};

static void ns_numfile_free(void *p)
{
    struct ns_numfile *nf = (struct ns_numfile *)p;
    if (!nf) return;
    free(nf->file);
    free(nf);
}

static int ns_numfile_handler(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                              netsnmp_request_info *requests)
{
    struct ns_numfile *nf = (struct ns_numfile *)handler->myvoid;
    (void)reginfo;
    for (; requests; requests = requests->next) {
        netsnmp_variable_list *v = requests->requestvb;
        FILE *f;
        char line[64];
        switch (reqinfo->mode) {
        case MODE_GET: {
            long n = 0;
            f = fopen(nf->file, "r");
            if (!f || !fgets(line, sizeof(line), f)) {
                if (f) fclose(f);
                netsnmp_set_request_error(reqinfo, requests, SNMP_NOSUCHINSTANCE);
                continue;
            }
            fclose(f);
            n = nf->type == ASN_INTEGER ? strtol(line, NULL, 10) : (long)strtoul(line, NULL, 10);
            snmp_set_var_typed_value(v, (u_char)nf->type, &n, sizeof(n));
            break;
        }
        case MODE_SET_RESERVE1:
            if (v->type != (u_char)nf->type) netsnmp_set_request_error(reqinfo, requests, SNMP_ERR_WRONGTYPE);
            break;
        case MODE_SET_COMMIT:
            f = fopen(nf->file, "w");
            if (!f) {
                netsnmp_set_request_error(reqinfo, requests, SNMP_ERR_COMMITFAILED);
                continue;
            }
            if (nf->type == ASN_INTEGER) fprintf(f, "%ld\n", *v->val.integer);
            else fprintf(f, "%lu\n", (u_long)*v->val.integer);
            fclose(f);
            break;
        }
    }
    if (handler->next && handler->next->access_method) return netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
    return SNMP_ERR_NOERROR;
}

int netsnmp_register_num_file_instance(const char *name, const oid *reg_oid, size_t reg_oid_len, const char *file_name, int asn_type, int mode,
                                       Netsnmp_Node_Handler *subhandler, const char *contextName)
{
    netsnmp_handler_registration *reg;
    netsnmp_mib_handler *h;
    struct ns_numfile *nf;
    if (!file_name || (asn_type != ASN_INTEGER && asn_type != ASN_UNSIGNED && asn_type != ASN_COUNTER && asn_type != ASN_TIMETICKS))
        return MIB_REGISTRATION_FAILED;
    nf = (struct ns_numfile *)calloc(1, sizeof(*nf));
    h = netsnmp_create_handler("file_num_handler", ns_numfile_handler);
    if (!nf || !h) {
        free(nf);
        netsnmp_handler_free(h);
        return MIB_REGISTRATION_FAILED;
    }
    nf->file = mos_ns13_strdup(file_name);
    nf->type = asn_type;
    h->myvoid = nf;
    h->data_free = ns_numfile_free;
    if (subhandler) h->next = netsnmp_create_handler(name, subhandler);
    reg = netsnmp_handler_registration_create(name, h, reg_oid, reg_oid_len, mode);
    if (!reg || !nf->file) {
        if (reg) netsnmp_handler_registration_free(reg);
        else netsnmp_handler_free(h);
        return MIB_REGISTRATION_FAILED;
    }
    if (contextName) reg->contextName = mos_ns13_strdup(contextName);
    return netsnmp_register_instance(reg);
}

/* ------------------------------------------------------------------ watcher.h */
netsnmp_watcher_info *netsnmp_init_watcher_info6(netsnmp_watcher_info *winfo, void *data, size_t size, u_char type, int flags, size_t max_size,
                                                 size_t *size_p)
{
    if (!winfo) return NULL;
    winfo->data = data;
    winfo->data_size = size;
    winfo->max_size = max_size;
    winfo->type = type;
    winfo->flags = flags;
    winfo->data_size_p = size_p;
    return winfo;
}

netsnmp_watcher_info *netsnmp_init_watcher_info(netsnmp_watcher_info *winfo, void *data, size_t size, u_char type, int flags)
{
    return netsnmp_init_watcher_info6(winfo, data, size, type, flags ? flags : WATCHER_FIXED_SIZE, size, NULL);
}

netsnmp_watcher_info *netsnmp_create_watcher_info6(void *data, size_t size, u_char type, int flags, size_t max_size, size_t *size_p)
{
    netsnmp_watcher_info *w = (netsnmp_watcher_info *)calloc(1, sizeof(*w));
    if (!w) return NULL;
    return netsnmp_init_watcher_info6(w, data, size, type, flags, max_size, size_p);
}

netsnmp_watcher_info *netsnmp_create_watcher_info(void *data, size_t size, u_char type, int flags)
{
    netsnmp_watcher_info *w = (netsnmp_watcher_info *)calloc(1, sizeof(*w));
    if (!w) return NULL;
    return netsnmp_init_watcher_info(w, data, size, type, flags);
}

static size_t ns_watch_size(netsnmp_watcher_info *w)
{
    size_t n;
    if (w->flags & WATCHER_SIZE_STRLEN) n = strlen((const char *)w->data);
    else if ((w->flags & WATCHER_SIZE_IS_PTR) && w->data_size_p) n = *w->data_size_p;
    else n = w->data_size;
    if (w->flags & WATCHER_SIZE_UNIT_OIDS) n *= sizeof(oid);
    return n;
}

static int ns_is_int_type(u_char t)
{
    return t == ASN_INTEGER || t == ASN_UNSIGNED || t == ASN_COUNTER || t == ASN_TIMETICKS || t == ASN_UINTEGER;
}

static void ns_store_int(netsnmp_watcher_info *w, long val)
{
    switch (w->data_size) {
    case sizeof(char): *(char *)w->data = (char)val; break;
    case sizeof(short): *(short *)w->data = (short)val; break;
    case sizeof(int): *(int *)w->data = (int)val; break;
    default: *(long *)w->data = val; break;
    }
}

struct ns_watch_undo {
    void *data;
    size_t len;
};

static void ns_watch_undo_free(void *p)
{
    struct ns_watch_undo *u = (struct ns_watch_undo *)p;
    if (!u) return;
    free(u->data);
    free(u);
}

static int ns_watcher_helper(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                             netsnmp_request_info *requests)
{
    netsnmp_watcher_info *w = (netsnmp_watcher_info *)handler->myvoid;
    size_t cur = ns_watch_size(w);
    netsnmp_variable_list *v = requests->requestvb;
    struct ns_watch_undo *u;
    int ret = SNMP_ERR_NOERROR;
    switch (reqinfo->mode) {
    case MODE_GET:
        snmp_set_var_typed_value(v, w->type, w->data, cur);
        return SNMP_ERR_NOERROR;
    case MODE_SET_RESERVE1:
        if (v->type != w->type) {
            netsnmp_set_request_error(reqinfo, requests, SNMP_ERR_WRONGTYPE);
            return SNMP_ERR_NOERROR;
        }
        if (!ns_is_int_type(w->type)) {
            size_t max = (w->flags & WATCHER_MAX_SIZE) ? w->max_size : w->data_size;
            if (w->flags & WATCHER_SIZE_UNIT_OIDS) max *= sizeof(oid);
            if (w->flags & WATCHER_SIZE_STRLEN) max = max ? max - 1 : 0;
            if (((w->flags & WATCHER_FIXED_SIZE) && !(w->flags & (WATCHER_MAX_SIZE | WATCHER_SIZE_STRLEN | WATCHER_SIZE_IS_PTR)) && v->val_len != max) ||
                v->val_len > max) {
                netsnmp_set_request_error(reqinfo, requests, SNMP_ERR_WRONGLENGTH);
                return SNMP_ERR_NOERROR;
            }
        }
        break;
    case MODE_SET_RESERVE2:
        u = (struct ns_watch_undo *)calloc(1, sizeof(*u));
        if (u) {
            u->len = cur + ((w->flags & WATCHER_SIZE_STRLEN) ? 1 : 0);
            u->data = mos_ns13_memdup(w->data, u->len ? u->len : 1);
        }
        if (!u || !u->data) {
            ns_watch_undo_free(u);
            netsnmp_set_request_error(reqinfo, requests, SNMP_ERR_RESOURCEUNAVAILABLE);
            return SNMP_ERR_NOERROR;
        }
        netsnmp_request_add_list_data(requests, netsnmp_create_data_list("watcher", u, ns_watch_undo_free));
        break;
    case MODE_SET_ACTION:
        if (ns_is_int_type(w->type)) {
            ns_store_int(w, *v->val.integer);
        } else {
            size_t n = v->val_len;
            memcpy(w->data, v->val.string, n);
            if (w->flags & WATCHER_SIZE_STRLEN) ((char *)w->data)[n] = 0;
            if (w->flags & WATCHER_SIZE_UNIT_OIDS) n /= sizeof(oid);
            if ((w->flags & WATCHER_SIZE_IS_PTR) && w->data_size_p) *w->data_size_p = n;
            else if (!(w->flags & WATCHER_SIZE_STRLEN)) w->data_size = n;
        }
        break;
    case MODE_SET_UNDO:
        u = (struct ns_watch_undo *)netsnmp_request_get_list_data(requests, "watcher");
        if (u) {
            size_t n = u->len;
            memcpy(w->data, u->data, n);
            if (w->flags & WATCHER_SIZE_STRLEN) n = n ? n - 1 : 0;
            if (w->flags & WATCHER_SIZE_UNIT_OIDS) n /= sizeof(oid);
            if ((w->flags & WATCHER_SIZE_IS_PTR) && w->data_size_p) *w->data_size_p = n;
            else if (!(w->flags & WATCHER_SIZE_STRLEN) && !ns_is_int_type(w->type)) w->data_size = n;
        }
        break;
    case MODE_SET_COMMIT:
    case MODE_SET_FREE:
        break;
    }
    if (handler->next && handler->next->access_method) ret = netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
    return ret;
}

netsnmp_mib_handler *netsnmp_get_watcher_handler(void)
{
    return netsnmp_create_handler("watcher", ns_watcher_helper);
}

int netsnmp_register_watched_instance(netsnmp_handler_registration *reginfo, netsnmp_watcher_info *winfo)
{
    netsnmp_mib_handler *h = netsnmp_get_watcher_handler();
    if (!h || !reginfo) return MIB_REGISTRATION_FAILED;
    h->myvoid = winfo;
    netsnmp_inject_handler(reginfo, h);
    return netsnmp_register_instance(reginfo);
}

int netsnmp_register_watched_scalar(netsnmp_handler_registration *reginfo, netsnmp_watcher_info *winfo)
{
    netsnmp_mib_handler *h = netsnmp_get_watcher_handler();
    if (!h || !reginfo) return MIB_REGISTRATION_FAILED;
    h->myvoid = winfo;
    netsnmp_inject_handler(reginfo, h);
    return netsnmp_register_scalar(reginfo);
}

static int ns_timestamp_helper(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                               netsnmp_request_info *requests)
{
    marker_t ts = (marker_t)handler->myvoid;
    u_long up;
    if (reqinfo->mode == MODE_GET) {
        up = netsnmp_marker_uptime(ts);
        snmp_set_var_typed_value(requests->requestvb, ASN_TIMETICKS, &up, sizeof(up));
        return SNMP_ERR_NOERROR;
    }
    if (MODE_IS_SET(reqinfo->mode)) {
        netsnmp_set_request_error(reqinfo, requests, SNMP_ERR_NOTWRITABLE);
        return SNMP_ERR_NOERROR;
    }
    if (handler->next && handler->next->access_method) return netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
    return SNMP_ERR_NOERROR;
}

netsnmp_mib_handler *netsnmp_get_watched_timestamp_handler(void)
{
    return netsnmp_create_handler("watcher-timestamp", ns_timestamp_helper);
}

int netsnmp_watched_timestamp_register(netsnmp_mib_handler *whandler, netsnmp_handler_registration *reginfo, marker_t timestamp)
{
    if (!whandler || !reginfo) return MIB_REGISTRATION_FAILED;
    whandler->myvoid = timestamp;
    netsnmp_inject_handler(reginfo, whandler);
    return netsnmp_register_scalar(reginfo);
}

int netsnmp_register_watched_timestamp(netsnmp_handler_registration *reginfo, marker_t timestamp)
{
    return netsnmp_watched_timestamp_register(netsnmp_get_watched_timestamp_handler(), reginfo, timestamp);
}

/* TestAndIncr (RFC 2579): o SET só passa com o valor atual; o COMMIT incrementa */
static int ns_spinlock_helper(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                              netsnmp_request_info *requests)
{
    int *lock = (int *)handler->myvoid;
    long l;
    switch (reqinfo->mode) {
    case MODE_GET:
        l = *lock;
        snmp_set_var_typed_value(requests->requestvb, ASN_INTEGER, &l, sizeof(l));
        return SNMP_ERR_NOERROR;
    case MODE_SET_RESERVE1:
        if (requests->requestvb->type != ASN_INTEGER) {
            netsnmp_set_request_error(reqinfo, requests, SNMP_ERR_WRONGTYPE);
            return SNMP_ERR_NOERROR;
        }
        if (*requests->requestvb->val.integer != *lock) {
            netsnmp_set_request_error(reqinfo, requests, SNMP_ERR_INCONSISTENTVALUE);
            return SNMP_ERR_NOERROR;
        }
        break;
    case MODE_SET_COMMIT:
        if (*lock == 2147483647) *lock = 0;
        else (*lock)++;
        break;
    }
    if (handler->next && handler->next->access_method) return netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
    return SNMP_ERR_NOERROR;
}

netsnmp_mib_handler *netsnmp_get_watched_spinlock_handler(void)
{
    return netsnmp_create_handler("watcher-spinlock", ns_spinlock_helper);
}

int netsnmp_register_watched_spinlock(netsnmp_handler_registration *reginfo, int *spinlock)
{
    netsnmp_mib_handler *h = netsnmp_get_watched_spinlock_handler();
    if (!h || !reginfo || !spinlock) {
        netsnmp_handler_free(h);
        return MIB_REGISTRATION_FAILED;
    }
    h->myvoid = spinlock;
    netsnmp_inject_handler(reginfo, h);
    return netsnmp_register_scalar(reginfo);
}

int netsnmp_register_ulong_scalar(const char *name, const oid *reg_oid, size_t reg_oid_len, u_long *it, Netsnmp_Node_Handler *subhandler)
{
    return ns_reg_watched(name, reg_oid, reg_oid_len, it, sizeof(u_long), ASN_UNSIGNED, HANDLER_CAN_RWRITE, subhandler, NULL, 1);
}

int netsnmp_register_read_only_ulong_scalar(const char *name, const oid *reg_oid, size_t reg_oid_len, u_long *it, Netsnmp_Node_Handler *subhandler)
{
    return ns_reg_watched(name, reg_oid, reg_oid_len, it, sizeof(u_long), ASN_UNSIGNED, HANDLER_CAN_RONLY, subhandler, NULL, 1);
}

int netsnmp_register_read_only_counter32_scalar(const char *name, const oid *reg_oid, size_t reg_oid_len, u_long *it,
                                                Netsnmp_Node_Handler *subhandler)
{
    return ns_reg_watched(name, reg_oid, reg_oid_len, it, sizeof(u_long), ASN_COUNTER, HANDLER_CAN_RONLY, subhandler, NULL, 1);
}

int netsnmp_register_long_scalar(const char *name, const oid *reg_oid, size_t reg_oid_len, long *it, Netsnmp_Node_Handler *subhandler)
{
    return ns_reg_watched(name, reg_oid, reg_oid_len, it, sizeof(long), ASN_INTEGER, HANDLER_CAN_RWRITE, subhandler, NULL, 1);
}

int netsnmp_register_read_only_long_scalar(const char *name, const oid *reg_oid, size_t reg_oid_len, long *it, Netsnmp_Node_Handler *subhandler)
{
    return ns_reg_watched(name, reg_oid, reg_oid_len, it, sizeof(long), ASN_INTEGER, HANDLER_CAN_RONLY, subhandler, NULL, 1);
}

int netsnmp_register_int_scalar(const char *name, const oid *reg_oid, size_t reg_oid_len, int *it, Netsnmp_Node_Handler *subhandler)
{
    return ns_reg_watched(name, reg_oid, reg_oid_len, it, sizeof(int), ASN_INTEGER, HANDLER_CAN_RWRITE, subhandler, NULL, 1);
}

int netsnmp_register_read_only_int_scalar(const char *name, const oid *reg_oid, size_t reg_oid_len, int *it, Netsnmp_Node_Handler *subhandler)
{
    return ns_reg_watched(name, reg_oid, reg_oid_len, it, sizeof(int), ASN_INTEGER, HANDLER_CAN_RONLY, subhandler, NULL, 1);
}

/* ------------------------------------------------------------------ scalar.h */
static int ns_scalar_helper(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                            netsnmp_request_info *requests)
{
    netsnmp_variable_list *v = requests->requestvb;
    int cmp = snmp_oid_compare(v->name, v->name_length, reginfo->rootoid, reginfo->rootoid_len), ret;
    switch (reqinfo->mode) {
    case MODE_GET:
        if (cmp) {
            /* o objeto existe (é o pai da instância .0), a instância pedida não */
            if (v->name_length > reginfo->rootoid_len - 1 && !snmp_oid_ncompare(v->name, v->name_length, reginfo->rootoid, reginfo->rootoid_len - 1,
                                                                                 reginfo->rootoid_len - 1))
                netsnmp_set_request_error(reqinfo, requests, SNMP_NOSUCHINSTANCE);
            else netsnmp_set_request_error(reqinfo, requests, SNMP_NOSUCHOBJECT);
            return SNMP_ERR_NOERROR;
        }
        return netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
    case MODE_GETNEXT:
    case MODE_GETBULK:
        if (cmp >= 0) return SNMP_ERR_NOERROR;
        snmp_set_var_objid(v, reginfo->rootoid, reginfo->rootoid_len);
        reqinfo->mode = MODE_GET;
        ret = netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
        reqinfo->mode = MODE_GETNEXT;
        return ret;
    default:
        if (cmp) {
            netsnmp_set_request_error(reqinfo, requests, reqinfo->mode == MODE_SET_RESERVE1 ? SNMP_ERR_NOCREATION : SNMP_ERR_NOTWRITABLE);
            return SNMP_ERR_NOERROR;
        }
        return netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
    }
}

netsnmp_mib_handler *netsnmp_get_scalar_handler(void)
{
    return netsnmp_create_handler("scalar", ns_scalar_helper);
}

/* o OID registrado é o do objeto; a instância .0 entra aqui */
static int ns_add_dot_zero(netsnmp_handler_registration *reginfo)
{
    oid *n = (oid *)realloc(reginfo->rootoid, (reginfo->rootoid_len + 1) * sizeof(oid));
    if (!n) return -1;
    n[reginfo->rootoid_len] = 0;
    reginfo->rootoid = n;
    reginfo->rootoid_len++;
    return 0;
}

int netsnmp_register_scalar(netsnmp_handler_registration *reginfo)
{
    netsnmp_mib_handler *h;
    if (!reginfo || ns_add_dot_zero(reginfo)) return MIB_REGISTRATION_FAILED;
    h = netsnmp_get_scalar_handler();
    if (!h) return MIB_REGISTRATION_FAILED;
    netsnmp_inject_handler(reginfo, h);
    return netsnmp_register_serialize(reginfo);
}

int netsnmp_register_read_only_scalar(netsnmp_handler_registration *reginfo)
{
    if (!reginfo || ns_add_dot_zero(reginfo)) return MIB_REGISTRATION_FAILED;
    netsnmp_inject_handler(reginfo, netsnmp_get_scalar_handler());
    netsnmp_inject_handler(reginfo, netsnmp_get_read_only_handler());
    return netsnmp_register_serialize(reginfo);
}

/* ------------------------------------------------------------------ scalar_group.h */
static int ns_scalar_group_helper(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                                  netsnmp_request_info *requests)
{
    netsnmp_scalar_group *sg = (netsnmp_scalar_group *)handler->myvoid;
    netsnmp_variable_list *v = requests->requestvb;
    size_t rl = reginfo->rootoid_len;
    oid name[MAX_OID_LEN];
    oid sub;
    int ret;
    if (rl + 2 > MAX_OID_LEN) return SNMP_ERR_GENERR;
    switch (reqinfo->mode) {
    case MODE_GET:
        if (v->name_length != rl + 2 || snmp_oid_ncompare(v->name, v->name_length, reginfo->rootoid, rl, rl) || v->name[rl] < sg->lbound ||
            v->name[rl] > sg->ubound) {
            netsnmp_set_request_error(reqinfo, requests, SNMP_NOSUCHOBJECT);
            return SNMP_ERR_NOERROR;
        }
        if (v->name[rl + 1] != 0) {
            netsnmp_set_request_error(reqinfo, requests, SNMP_NOSUCHINSTANCE);
            return SNMP_ERR_NOERROR;
        }
        return netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
    case MODE_GETNEXT:
    case MODE_GETBULK:
        memcpy(name, reginfo->rootoid, rl * sizeof(oid));
        if (snmp_oid_compare(v->name, v->name_length, reginfo->rootoid, rl) < 0 || v->name_length <= rl) sub = sg->lbound;
        else if (v->name[rl] < sg->lbound) sub = sg->lbound;
        else if (v->name_length > rl + 1) sub = v->name[rl] + 1; /* já passou do .0 deste objeto */
        else sub = v->name[rl];
        for (; sub <= sg->ubound; sub++) {
            name[rl] = sub;
            name[rl + 1] = 0;
            snmp_set_var_objid(v, name, rl + 2);
            snmp_set_var_typed_value(v, ASN_NULL, NULL, 0);
            reqinfo->mode = MODE_GET;
            ret = netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
            reqinfo->mode = MODE_GETNEXT;
            if (ret != SNMP_ERR_NOERROR) return ret;
            if (requests->status != SNMP_ERR_NOERROR) return SNMP_ERR_NOERROR;
            if (v->type != ASN_NULL && v->type != SNMP_NOSUCHOBJECT && v->type != SNMP_NOSUCHINSTANCE) return SNMP_ERR_NOERROR;
        }
        /* passou do grupo: o agente continua na subárvore seguinte */
        snmp_set_var_typed_value(v, ASN_NULL, NULL, 0);
        return SNMP_ERR_NOERROR;
    default:
        if (v->name_length != rl + 2 || snmp_oid_ncompare(v->name, v->name_length, reginfo->rootoid, rl, rl) || v->name[rl] < sg->lbound ||
            v->name[rl] > sg->ubound || v->name[rl + 1] != 0) {
            netsnmp_set_request_error(reqinfo, requests, SNMP_ERR_NOCREATION);
            return SNMP_ERR_NOERROR;
        }
        return netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
    }
}

netsnmp_mib_handler *netsnmp_get_scalar_group_handler(oid first, oid last)
{
    netsnmp_mib_handler *h = netsnmp_create_handler("scalar_group", ns_scalar_group_helper);
    netsnmp_scalar_group *sg;
    if (!h) return NULL;
    sg = (netsnmp_scalar_group *)calloc(1, sizeof(*sg));
    if (!sg) {
        netsnmp_handler_free(h);
        return NULL;
    }
    sg->lbound = first;
    sg->ubound = last;
    h->myvoid = sg;
    h->data_free = free;
    return h;
}

int netsnmp_register_scalar_group(netsnmp_handler_registration *reginfo, oid first, oid last)
{
    netsnmp_mib_handler *h = netsnmp_get_scalar_group_handler(first, last);
    if (!h || !reginfo) return MIB_REGISTRATION_FAILED;
    netsnmp_inject_handler(reginfo, h);
    return netsnmp_register_serialize(reginfo);
}

/* ------------------------------------------------------------------ read_only.h */
static int ns_read_only_helper(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                               netsnmp_request_info *requests)
{
    if (MODE_IS_SET(reqinfo->mode)) {
        netsnmp_set_all_requests_error(reqinfo, requests, SNMP_ERR_NOTWRITABLE);
        return SNMP_ERR_NOTWRITABLE;
    }
    return netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
}

netsnmp_mib_handler *netsnmp_get_read_only_handler(void)
{
    return netsnmp_create_handler("read_only", ns_read_only_helper);
}

void netsnmp_init_read_only_helper(void) { netsnmp_register_handler_by_name("read_only", netsnmp_get_read_only_handler()); }

/* ------------------------------------------------------------------ bulk_to_next.h */
void netsnmp_bulk_to_next_fix_requests(netsnmp_request_info *requests)
{
    for (; requests; requests = requests->next) {
        netsnmp_variable_list *v = requests->requestvb;
        if (requests->repeat > 0 && v->type != ASN_NULL && v->type != ASN_PRIV_RETRY && v->next_variable) {
            requests->repeat--;
            snmp_set_var_objid(v->next_variable, v->name, v->name_length);
            requests->requestvb = v->next_variable;
            requests->requestvb->type = ASN_NULL;
            requests->inclusive = 0;
        }
    }
}

static int ns_bulk_to_next_helper(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                                  netsnmp_request_info *requests)
{
    int ret;
    if (reqinfo->mode != MODE_GETBULK) return netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
    reqinfo->mode = MODE_GETNEXT;
    ret = netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
    reqinfo->mode = MODE_GETBULK;
    netsnmp_bulk_to_next_fix_requests(requests);
    return ret;
}

netsnmp_mib_handler *netsnmp_get_bulk_to_next_handler(void)
{
    netsnmp_mib_handler *h = netsnmp_create_handler("bulk_to_next", ns_bulk_to_next_helper);
    return h;
}

void netsnmp_init_bulk_to_next_helper(void) { netsnmp_register_handler_by_name("bulk_to_next", netsnmp_get_bulk_to_next_handler()); }

/* ------------------------------------------------------------------ debug_handler.h */
static const char *ns_mode_name(int mode)
{
    switch (mode) {
    case MODE_GET: return "GET";
    case MODE_GETNEXT: return "GETNEXT";
    case MODE_GETBULK: return "GETBULK";
    case MODE_GET_STASH: return "GET_STASH";
    case MODE_SET_BEGIN: return "SET_BEGIN";
    case MODE_SET_RESERVE1: return "SET_RESERVE1";
    case MODE_SET_RESERVE2: return "SET_RESERVE2";
    case MODE_SET_ACTION: return "SET_ACTION";
    case MODE_SET_COMMIT: return "SET_COMMIT";
    case MODE_SET_FREE: return "SET_FREE";
    case MODE_SET_UNDO: return "SET_UNDO";
    }
    return "UNKNOWN";
}

static int ns_debug_helper(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                           netsnmp_request_info *requests)
{
    netsnmp_request_info *r;
    int ret;
    char buf[512];
    if (!snmp_get_do_debugging()) return netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
    debugmsgtoken("helper:debug", "Entering Debugging Helper:\n");
    debugmsg("helper:debug", "  Handler Registration Info:\n");
    debugmsg("helper:debug", "    Name:        %s\n", reginfo->handlerName ? reginfo->handlerName : "");
    debugmsg("helper:debug", "    Context:     %s\n", reginfo->contextName ? reginfo->contextName : "");
    snprint_objid(buf, sizeof(buf), reginfo->rootoid, reginfo->rootoid_len);
    debugmsg("helper:debug", "    Base OID:    %s\n", buf);
    debugmsg("helper:debug", "    Modes:       0x%x\n", reginfo->modes);
    debugmsg("helper:debug", "    Priority:    %d\n", reginfo->priority);
    debugmsg("helper:debug", "  Handler Calling Chain:\n   ");
    {
        netsnmp_mib_handler *h;
        for (h = handler; h; h = h->next) debugmsg("helper:debug", " -> %s", h->handler_name ? h->handler_name : "");
    }
    debugmsg("helper:debug", "\n  Request mode: %s (%d)\n", ns_mode_name(reqinfo->mode), reqinfo->mode);
    for (r = requests; r; r = r->next) {
        snprint_objid(buf, sizeof(buf), r->requestvb->name, r->requestvb->name_length);
        debugmsg("helper:debug", "    #%2d: oid = %s\n", r->index, buf);
    }
    ret = netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
    debugmsg("helper:debug", "  Results:\n    Returned code: %d\n", ret);
    for (r = requests; r; r = r->next) {
        snprint_variable(buf, sizeof(buf), r->requestvb->name, r->requestvb->name_length, r->requestvb);
        debugmsg("helper:debug", "    #%2d: %s\n", r->index, buf);
        if (r->status) debugmsg("helper:debug", "      ** status = %d\n", r->status);
    }
    return ret;
}

netsnmp_mib_handler *netsnmp_get_debug_handler(void) { return netsnmp_create_handler("debug", ns_debug_helper); }

void netsnmp_init_debug_helper(void) { netsnmp_register_handler_by_name("debug", netsnmp_get_debug_handler()); }

/* ------------------------------------------------------------------ serialize.h */
static int ns_serialize_helper(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                               netsnmp_request_info *requests)
{
    int ret = SNMP_ERR_NOERROR, r;
    for (; requests; requests = requests->next) {
        r = netsnmp_call_next_handler_one_request(handler, reginfo, reqinfo, requests);
        if (r != SNMP_ERR_NOERROR) ret = r;
    }
    return ret;
}

netsnmp_mib_handler *netsnmp_get_serialize_handler(void) { return netsnmp_create_handler("serialize", ns_serialize_helper); }

int netsnmp_register_serialize(netsnmp_handler_registration *reginfo)
{
    if (!reginfo) return MIB_REGISTRATION_FAILED;
    netsnmp_inject_handler(reginfo, netsnmp_get_serialize_handler());
    return netsnmp_register_handler(reginfo);
}

void netsnmp_init_serialize(void) { netsnmp_register_handler_by_name("serialize", netsnmp_get_serialize_handler()); }

/* ------------------------------------------------------------------ stash_cache.h e stash_to_next.h */
static void ns_stash_free_tree(netsnmp_oid_stash_node **root) { netsnmp_oid_stash_free(root, ns_h_free_var); }

static void ns_stash_info_free(void *p)
{
    netsnmp_stash_cache_info *ci = (netsnmp_stash_cache_info *)p;
    if (!ci) return;
    ns_stash_free_tree(&ci->cache);
    free(ci->cache_time);
    free(ci);
}

netsnmp_oid_stash_node **netsnmp_extract_stash_cache(netsnmp_agent_request_info *reqinfo)
{
    netsnmp_stash_cache_info *ci = (netsnmp_stash_cache_info *)netsnmp_agent_get_list_data(reqinfo, STASH_CACHE_NAME);
    return ci ? &ci->cache : NULL;
}

/* responde GET/GETNEXT a partir da árvore guardada (sufixos depois do rootoid) */
static void ns_answer_from_stash(netsnmp_oid_stash_node *root, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                                 netsnmp_request_info *requests)
{
    size_t rl = reginfo->rootoid_len;
    for (; requests; requests = requests->next) {
        netsnmp_variable_list *v = requests->requestvb, *sv = NULL;
        if (requests->processed) continue;
        if (reqinfo->mode == MODE_GET) {
            if (v->name_length > rl && !snmp_oid_ncompare(v->name, v->name_length, reginfo->rootoid, rl, rl))
                sv = (netsnmp_variable_list *)netsnmp_oid_stash_get_data(root, v->name + rl, v->name_length - rl);
            if (sv) snmp_set_var_typed_value(v, sv->type, sv->val.string, sv->val_len);
            else netsnmp_set_request_error(reqinfo, requests, SNMP_NOSUCHINSTANCE);
        } else {
            netsnmp_oid_stash_node *n;
            oid suffix[MAX_OID_LEN];
            size_t sl = 0;
            if (snmp_oid_compare(v->name, v->name_length, reginfo->rootoid, rl) > 0 && v->name_length > rl &&
                !snmp_oid_ncompare(v->name, v->name_length, reginfo->rootoid, rl, rl)) {
                sl = v->name_length - rl;
                if (sl > MAX_OID_LEN) sl = MAX_OID_LEN;
                memcpy(suffix, v->name + rl, sl * sizeof(oid));
            }
            n = netsnmp_oid_stash_getnext_node(root, suffix, sl);
            if (n && n->thedata) {
                sv = (netsnmp_variable_list *)n->thedata;
                snmp_set_var_objid(v, sv->name, sv->name_length);
                snmp_set_var_typed_value(v, sv->type, sv->val.string, sv->val_len);
            }
        }
    }
}

static int ns_stash_cache_helper(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                                 netsnmp_request_info *requests)
{
    netsnmp_stash_cache_info *ci = (netsnmp_stash_cache_info *)handler->myvoid;
    int ret;
    switch (reqinfo->mode) {
    case MODE_GET:
    case MODE_GETNEXT:
        if (!ci->cache_valid || !ci->cache_time || atime_ready(ci->cache_time, ci->cache_length * 1000)) {
            int save = reqinfo->mode;
            ns_stash_free_tree(&ci->cache);
            ns_h_set_reqdata(reqinfo, STASH_CACHE_NAME, ci, NULL);
            reqinfo->mode = MODE_GET_STASH;
            ret = netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
            reqinfo->mode = save;
            netsnmp_agent_remove_list_data(reqinfo, STASH_CACHE_NAME);
            if (ret != SNMP_ERR_NOERROR) return ret;
            if (!ci->cache_time) ci->cache_time = atime_newMarker();
            else atime_setMarker(ci->cache_time);
            ci->cache_valid = 1;
        }
        ns_answer_from_stash(ci->cache, reginfo, reqinfo, requests);
        return SNMP_ERR_NOERROR;
    default:
        /* um SET invalida o que estava guardado */
        if (reqinfo->mode == MODE_SET_COMMIT || reqinfo->mode == MODE_SET_UNDO) ci->cache_valid = 0;
        return netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
    }
}

netsnmp_mib_handler *netsnmp_get_bare_stash_cache_handler(void)
{
    netsnmp_mib_handler *h = netsnmp_create_handler("stash_cache", ns_stash_cache_helper);
    netsnmp_stash_cache_info *ci;
    if (!h) return NULL;
    ci = (netsnmp_stash_cache_info *)calloc(1, sizeof(*ci));
    if (!ci) {
        netsnmp_handler_free(h);
        return NULL;
    }
    ci->cache_length = 30;
    h->myvoid = ci;
    h->data_free = ns_stash_info_free;
    return h;
}

netsnmp_mib_handler *netsnmp_get_stash_cache_handler(void)
{
    netsnmp_mib_handler *h = netsnmp_get_bare_stash_cache_handler();
    if (h && netsnmp_ds_get_int(NETSNMP_DS_APPLICATION_ID, NETSNMP_DS_AGENT_CACHE_TIMEOUT) > 0)
        ((netsnmp_stash_cache_info *)h->myvoid)->cache_length = netsnmp_ds_get_int(NETSNMP_DS_APPLICATION_ID, NETSNMP_DS_AGENT_CACHE_TIMEOUT);
    return h;
}

netsnmp_mib_handler *netsnmp_get_timed_bare_stash_cache_handler(int timeout, oid *rootoid, size_t rootoid_len)
{
    netsnmp_mib_handler *h = netsnmp_get_bare_stash_cache_handler();
    (void)rootoid;
    (void)rootoid_len;
    if (h) ((netsnmp_stash_cache_info *)h->myvoid)->cache_length = timeout;
    return h;
}

netsnmp_mib_handler *netsnmp_get_timed_stash_cache_handler(int timeout, oid *rootoid, size_t rootoid_len)
{
    return netsnmp_get_timed_bare_stash_cache_handler(timeout, rootoid, rootoid_len);
}

void netsnmp_init_stash_cache_helper(void)
{
    netsnmp_register_handler_by_name("stash_cache", netsnmp_get_stash_cache_handler());
}

/* GETNEXT vira um GET_STASH abaixo; a resposta sai da árvore montada */
static int ns_stash_to_next_helper(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                                   netsnmp_request_info *requests)
{
    netsnmp_stash_cache_info ci;
    int ret;
    if (reqinfo->mode != MODE_GETNEXT) return netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
    memset(&ci, 0, sizeof(ci));
    ns_h_set_reqdata(reqinfo, STASH_CACHE_NAME, &ci, NULL);
    reqinfo->mode = MODE_GET_STASH;
    ret = netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
    reqinfo->mode = MODE_GETNEXT;
    netsnmp_agent_remove_list_data(reqinfo, STASH_CACHE_NAME);
    if (ret == SNMP_ERR_NOERROR) ns_answer_from_stash(ci.cache, reginfo, reqinfo, requests);
    ns_stash_free_tree(&ci.cache);
    return ret;
}

netsnmp_mib_handler *netsnmp_get_stash_to_next_handler(void)
{
    return netsnmp_create_handler("stash_to_next", ns_stash_to_next_helper);
}

/* ------------------------------------------------------------------ row_merge.h */
static netsnmp_row_merge_status *ns_rm_status(netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo, int create)
{
    char key[300];
    netsnmp_row_merge_status *rs;
    snprintf(key, sizeof(key), "row_merge:%p", (void *)reginfo);
    rs = (netsnmp_row_merge_status *)netsnmp_agent_get_list_data(reqinfo, key);
    if (rs || !create) return rs;
    rs = (netsnmp_row_merge_status *)calloc(1, sizeof(*rs));
    if (rs) netsnmp_agent_add_list_data(reqinfo, netsnmp_create_data_list(key, rs, free));
    return rs;
}

int netsnmp_row_merge_status_first(netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo)
{
    netsnmp_row_merge_status *rs = ns_rm_status(reginfo, reqinfo, 0);
    return rs ? rs->current == 1 : 0;
}

int netsnmp_row_merge_status_last(netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo)
{
    netsnmp_row_merge_status *rs = ns_rm_status(reginfo, reqinfo, 0);
    return rs ? rs->current == rs->rows : 0;
}

/* mesma linha: igual até o prefixo e depois da coluna (posição prefix_len) */
static int ns_same_row(const netsnmp_variable_list *a, const netsnmp_variable_list *b, size_t pl)
{
    if (a->name_length != b->name_length || a->name_length <= pl) return 0;
    if (memcmp(a->name, b->name, pl * sizeof(oid))) return 0;
    return !memcmp(a->name + pl + 1, b->name + pl + 1, (a->name_length - pl - 1) * sizeof(oid));
}

static int ns_row_merge_helper(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                               netsnmp_request_info *requests)
{
    size_t pl = (size_t)*(int *)handler->myvoid;
    netsnmp_request_info *r, **all, *head;
    netsnmp_row_merge_status *rs;
    int n = 0, i, j, ret = SNMP_ERR_NOERROR, rows = 0;
    char *done;
    if (reqinfo->mode == MODE_GETNEXT || reqinfo->mode == MODE_GETBULK) return netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
    for (r = requests; r; r = r->next) n++;
    if (n <= 1) return netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
    all = (netsnmp_request_info **)calloc((size_t)n, sizeof(*all));
    done = (char *)calloc((size_t)n, 1);
    rs = ns_rm_status(reginfo, reqinfo, 1);
    if (!all || !done || !rs) {
        free(all);
        free(done);
        return SNMP_ERR_GENERR;
    }
    for (i = 0, r = requests; r; r = r->next) all[i++] = r;
    for (i = 0; i < n; i++)
        if (!done[i]) {
            rows++;
            for (j = i + 1; j < n; j++)
                if (!done[j] && ns_same_row(all[i]->requestvb, all[j]->requestvb, pl)) done[j] = 2;
        }
    memset(done, 0, (size_t)n);
    rs->rows = (char)(rows > 127 ? 127 : rows);
    rs->current = 0;
    for (i = 0; i < n; i++) {
        netsnmp_request_info *tail;
        if (done[i]) continue;
        /* monta a lista da linha e chama o próximo handler uma vez por linha */
        head = tail = all[i];
        done[i] = 1;
        head->prev = NULL;
        for (j = i + 1; j < n; j++)
            if (!done[j] && ns_same_row(all[i]->requestvb, all[j]->requestvb, pl)) {
                done[j] = 1;
                tail->next = all[j];
                all[j]->prev = tail;
                tail = all[j];
            }
        tail->next = NULL;
        rs->current++;
        j = netsnmp_call_next_handler(handler, reginfo, reqinfo, head);
        if (j != SNMP_ERR_NOERROR) ret = j;
    }
    /* devolve a ordem original da lista */
    for (i = 0; i < n; i++) {
        all[i]->prev = i ? all[i - 1] : NULL;
        all[i]->next = i + 1 < n ? all[i + 1] : NULL;
    }
    free(all);
    free(done);
    return ret;
}

netsnmp_mib_handler *netsnmp_get_row_merge_handler(int prefix_len)
{
    netsnmp_mib_handler *h = netsnmp_create_handler("row_merge", ns_row_merge_helper);
    int *p;
    if (!h) return NULL;
    p = (int *)malloc(sizeof(int));
    if (!p) {
        netsnmp_handler_free(h);
        return NULL;
    }
    *p = prefix_len;
    h->myvoid = p;
    h->data_free = free;
    return h;
}

int netsnmp_register_row_merge(netsnmp_handler_registration *reginfo)
{
    if (!reginfo) return MIB_REGISTRATION_FAILED;
    netsnmp_inject_handler(reginfo, netsnmp_get_row_merge_handler((int)reginfo->rootoid_len + 1));
    return netsnmp_register_handler(reginfo);
}

void netsnmp_init_row_merge(void) { netsnmp_register_handler_by_name("row_merge", netsnmp_get_row_merge_handler(-1)); }

/* ------------------------------------------------------------------ mode_end_call.h */
static void ns_endlist_free(void *p)
{
    netsnmp_mode_handler_list *l = (netsnmp_mode_handler_list *)p;
    while (l) {
        netsnmp_mode_handler_list *n = l->next;
        free(l);
        l = n;
    }
}

static int ns_mode_end_call_helper(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                                   netsnmp_request_info *requests)
{
    netsnmp_mode_handler_list *l;
    int ret = netsnmp_call_next_handler(handler, reginfo, reqinfo, requests), r;
    if (ret != SNMP_ERR_NOERROR) return ret;
    for (l = (netsnmp_mode_handler_list *)handler->myvoid; l; l = l->next)
        if (l->mode == NETSNMP_MODE_END_ALL_MODES || l->mode == reqinfo->mode) {
            r = netsnmp_call_handler(l->callback_handler, reginfo, reqinfo, requests);
            if (r != SNMP_ERR_NOERROR) ret = r;
        }
    return ret;
}

netsnmp_mib_handler *netsnmp_get_mode_end_call_handler(netsnmp_mode_handler_list *endlist)
{
    netsnmp_mib_handler *h = netsnmp_create_handler("mode_end_call", ns_mode_end_call_helper);
    if (!h) return NULL;
    h->myvoid = endlist;
    h->data_free = ns_endlist_free;
    return h;
}

netsnmp_mode_handler_list *netsnmp_mode_end_call_add_mode_callback(netsnmp_mode_handler_list *endlist, int mode, netsnmp_mib_handler *callbackh)
{
    netsnmp_mode_handler_list *n = (netsnmp_mode_handler_list *)calloc(1, sizeof(*n)), *l;
    if (!n) return endlist;
    n->mode = mode;
    n->callback_handler = callbackh;
    if (!endlist) return n;
    for (l = endlist; l->next; l = l->next)
        ;
    l->next = n;
    return endlist;
}

/* ------------------------------------------------------------------ multiplexer.h */
static int ns_multiplexer_helper(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                                 netsnmp_request_info *requests)
{
    netsnmp_mib_handler_methods *m = (netsnmp_mib_handler_methods *)handler->myvoid;
    netsnmp_mib_handler *h = NULL;
    switch (reqinfo->mode) {
    case MODE_GETBULK:
        h = m->getbulk_handler;
        if (h) break;
        /* fallthrough */
    case MODE_GETNEXT:
        h = m->getnext_handler;
        if (h) break;
        /* fallthrough */
    case MODE_GET:
        h = m->get_handler;
        if (!h) netsnmp_set_all_requests_error(reqinfo, requests, SNMP_NOSUCHOBJECT);
        break;
    default:
        h = m->set_handler;
        if (!h) {
            netsnmp_set_all_requests_error(reqinfo, requests, SNMP_ERR_NOTWRITABLE);
            return SNMP_ERR_NOERROR;
        }
        break;
    }
    if (!h) return SNMP_ERR_NOERROR;
    return netsnmp_call_handler(h, reginfo, reqinfo, requests);
}

netsnmp_mib_handler *netsnmp_get_multiplexer_handler(netsnmp_mib_handler_methods *req)
{
    netsnmp_mib_handler *h;
    if (!req) return NULL;
    h = netsnmp_create_handler("multiplexer", ns_multiplexer_helper);
    if (h) h->myvoid = req;
    return h;
}

/* ------------------------------------------------------------------ baby_steps.h */
int netsnmp_baby_step_mode2flag(u_int mode)
{
    switch ((int)mode) {
    case MODE_BSTEP_OBJECT_LOOKUP: return BABY_STEP_OBJECT_LOOKUP;
    case MODE_BSTEP_SET_VALUE: return BABY_STEP_SET_VALUE;
    case MODE_BSTEP_IRREVERSIBLE_COMMIT: return BABY_STEP_IRREVERSIBLE_COMMIT;
    case MODE_BSTEP_CHECK_VALUE: return BABY_STEP_CHECK_VALUE;
    case MODE_BSTEP_PRE_REQUEST: return BABY_STEP_PRE_REQUEST;
    case MODE_BSTEP_POST_REQUEST: return BABY_STEP_POST_REQUEST;
    case MODE_BSTEP_UNDO_SETUP: return BABY_STEP_UNDO_SETUP;
    case MODE_BSTEP_UNDO_CLEANUP: return BABY_STEP_UNDO_CLEANUP;
    case MODE_BSTEP_UNDO_SET: return BABY_STEP_UNDO_SET;
    case MODE_BSTEP_ROW_CREATE: return BABY_STEP_ROW_CREATE;
    case MODE_BSTEP_CHECK_CONSISTENCY: return BABY_STEP_CHECK_CONSISTENCY;
    case MODE_BSTEP_COMMIT: return BABY_STEP_COMMIT;
    case MODE_BSTEP_UNDO_COMMIT: return BABY_STEP_UNDO_COMMIT;
    }
    return BABY_STEP_NONE;
}

/* roda uma sequência de passos; para no primeiro erro */
static int ns_bstep_run(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                        netsnmp_request_info *requests, const int *steps, int n, int stop_on_error)
{
    netsnmp_baby_steps_modes *bm = (netsnmp_baby_steps_modes *)handler->myvoid;
    int save = reqinfo->mode, i, ret = SNMP_ERR_NOERROR, r;
    for (i = 0; i < n; i++) {
        u_int flag = (u_int)netsnmp_baby_step_mode2flag((u_int)steps[i]);
        if (steps[i] != MODE_GET && !(bm->registered & flag)) continue;
        reqinfo->mode = steps[i];
        r = netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
        bm->completed |= flag;
        if (r != SNMP_ERR_NOERROR) ret = r;
        if (stop_on_error && (ret != SNMP_ERR_NOERROR || netsnmp_check_requests_error(requests) != SNMP_ERR_NOERROR)) break;
    }
    reqinfo->mode = save;
    return ret;
}

static int ns_baby_steps_helper(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                                netsnmp_request_info *requests)
{
    netsnmp_baby_steps_modes *bm = (netsnmp_baby_steps_modes *)handler->myvoid;
    static const int get_steps[] = {MODE_BSTEP_PRE_REQUEST, MODE_BSTEP_OBJECT_LOOKUP, MODE_GET, MODE_BSTEP_POST_REQUEST};
    static const int r1_steps[] = {MODE_BSTEP_PRE_REQUEST, MODE_BSTEP_OBJECT_LOOKUP, MODE_BSTEP_CHECK_VALUE, MODE_BSTEP_ROW_CREATE};
    static const int r2_steps[] = {MODE_BSTEP_UNDO_SETUP};
    static const int act_steps[] = {MODE_BSTEP_SET_VALUE, MODE_BSTEP_CHECK_CONSISTENCY};
    static const int commit_steps[] = {MODE_BSTEP_COMMIT, MODE_BSTEP_IRREVERSIBLE_COMMIT, MODE_BSTEP_UNDO_CLEANUP, MODE_BSTEP_POST_REQUEST};
    static const int free_steps[] = {MODE_BSTEP_UNDO_CLEANUP, MODE_BSTEP_POST_REQUEST};
    static const int undo_steps[] = {MODE_BSTEP_UNDO_COMMIT, MODE_BSTEP_UNDO_SET, MODE_BSTEP_UNDO_CLEANUP, MODE_BSTEP_POST_REQUEST};
    switch (reqinfo->mode) {
    case MODE_GET:
    case MODE_GETNEXT:
    case MODE_GETBULK: {
        int steps[4];
        memcpy(steps, get_steps, sizeof(steps));
        steps[2] = reqinfo->mode;
        bm->completed = 0;
        return ns_bstep_run(handler, reginfo, reqinfo, requests, steps, 4, 1);
    }
    case MODE_SET_RESERVE1:
        bm->completed = 0;
        return ns_bstep_run(handler, reginfo, reqinfo, requests, r1_steps, 4, 1);
    case MODE_SET_RESERVE2:
        return ns_bstep_run(handler, reginfo, reqinfo, requests, r2_steps, 1, 1);
    case MODE_SET_ACTION:
        return ns_bstep_run(handler, reginfo, reqinfo, requests, act_steps, 2, 1);
    case MODE_SET_COMMIT:
        return ns_bstep_run(handler, reginfo, reqinfo, requests, commit_steps, 4, 0);
    case MODE_SET_FREE:
        /* só o que já passou pela preparação precisa de limpeza */
        if (!(bm->completed & BABY_STEP_PRE_REQUEST) && (bm->registered & BABY_STEP_PRE_REQUEST)) return SNMP_ERR_NOERROR;
        return ns_bstep_run(handler, reginfo, reqinfo, requests, free_steps, 2, 0);
    case MODE_SET_UNDO: {
        int steps[4], n = 0, i;
        for (i = 0; i < 4; i++) {
            /* desfaz só os passos que chegaram a rodar */
            if (undo_steps[i] == MODE_BSTEP_UNDO_COMMIT && !(bm->completed & BABY_STEP_COMMIT)) continue;
            if (undo_steps[i] == MODE_BSTEP_UNDO_SET && !(bm->completed & BABY_STEP_SET_VALUE)) continue;
            steps[n++] = undo_steps[i];
        }
        return ns_bstep_run(handler, reginfo, reqinfo, requests, steps, n, 0);
    }
    }
    return netsnmp_call_next_handler(handler, reginfo, reqinfo, requests);
}

netsnmp_mib_handler *netsnmp_baby_steps_handler_get(u_long modes)
{
    netsnmp_mib_handler *h = netsnmp_create_handler("baby_steps", ns_baby_steps_helper);
    netsnmp_baby_steps_modes *bm;
    if (!h) return NULL;
    bm = (netsnmp_baby_steps_modes *)calloc(1, sizeof(*bm));
    if (!bm) {
        netsnmp_handler_free(h);
        return NULL;
    }
    bm->registered = (u_int)modes;
    h->myvoid = bm;
    h->data_free = free;
    return h;
}

static int ns_bstep_access_helper(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                                  netsnmp_request_info *requests)
{
    netsnmp_baby_steps_access_methods *am = (netsnmp_baby_steps_access_methods *)handler->myvoid;
    Netsnmp_Node_Handler *fn = NULL;
    switch (reqinfo->mode) {
    case MODE_BSTEP_PRE_REQUEST: fn = am->pre_request; break;
    case MODE_BSTEP_POST_REQUEST: fn = am->post_request; break;
    case MODE_BSTEP_OBJECT_LOOKUP: fn = am->object_lookup; break;
    case MODE_GET:
    case MODE_GETNEXT:
    case MODE_GETBULK: fn = am->get_values; break;
    case MODE_BSTEP_CHECK_VALUE: fn = am->object_syntax_checks; break;
    case MODE_BSTEP_ROW_CREATE: fn = am->row_creation; break;
    case MODE_BSTEP_UNDO_SETUP: fn = am->undo_setup; break;
    case MODE_BSTEP_SET_VALUE: fn = am->set_values; break;
    case MODE_BSTEP_CHECK_CONSISTENCY: fn = am->consistency_checks; break;
    case MODE_BSTEP_UNDO_SET: fn = am->undo_sets; break;
    case MODE_BSTEP_COMMIT: fn = am->commit; break;
    case MODE_BSTEP_UNDO_COMMIT: fn = am->undo_commit; break;
    case MODE_BSTEP_IRREVERSIBLE_COMMIT: fn = am->irreversible_commit; break;
    case MODE_BSTEP_UNDO_CLEANUP: fn = am->undo_cleanup; break;
    default:
        snmp_log(LOG_ERR, "unknown mode %d\n", reqinfo->mode);
        return SNMP_ERR_GENERR;
    }
    /* um passo sem método não tem o que fazer */
    if (!fn) return SNMP_ERR_NOERROR;
    return fn(handler, reginfo, reqinfo, requests);
}

netsnmp_mib_handler *netsnmp_baby_steps_access_multiplexer_get(netsnmp_baby_steps_access_methods *am)
{
    netsnmp_mib_handler *h;
    if (!am) return NULL;
    h = netsnmp_create_handler("baby_steps_mux", ns_bstep_access_helper);
    if (h) h->myvoid = am;
    return h;
}

/* ------------------------------------------------------------------ cache_handler.h */
static netsnmp_cache *ns_caches;

netsnmp_cache *netsnmp_cache_create(int timeout, NetsnmpCacheLoad *load_hook, NetsnmpCacheFree *free_hook, const oid *rootoid, int rootoid_len)
{
    netsnmp_cache *c;
    if (!load_hook) return NULL;
    c = (netsnmp_cache *)calloc(1, sizeof(*c));
    if (!c) return NULL;
    c->timeout = timeout;
    c->load_cache = load_hook;
    c->free_cache = free_hook;
    c->enabled = 1;
    if (c->timeout == -1) c->timeout = netsnmp_ds_get_int(NETSNMP_DS_APPLICATION_ID, NETSNMP_DS_AGENT_CACHE_TIMEOUT);
    if (rootoid && rootoid_len > 0) {
        c->rootoid = (oid *)mos_ns13_memdup(rootoid, (size_t)rootoid_len * sizeof(oid));
        c->rootoid_len = c->rootoid ? rootoid_len : 0;
    }
    c->next = ns_caches;
    if (ns_caches) ns_caches->prev = c;
    ns_caches = c;
    return c;
}

int netsnmp_cache_remove(netsnmp_cache *cache)
{
    netsnmp_cache *c;
    if (!cache) return -1;
    for (c = ns_caches; c && c != cache; c = c->next)
        ;
    if (!c) return -1;
    if (c->prev) c->prev->next = c->next;
    else ns_caches = c->next;
    if (c->next) c->next->prev = c->prev;
    c->next = c->prev = NULL;
    return 0;
}

void netsnmp_cache_timer_stop(netsnmp_cache *cache)
{
    if (!cache || !cache->timer_id) return;
    snmp_alarm_unregister((unsigned int)cache->timer_id);
    cache->timer_id = 0;
}

int netsnmp_cache_free(netsnmp_cache *cache)
{
    if (!cache) return SNMPERR_SUCCESS;
    netsnmp_cache_timer_stop(cache);
    netsnmp_cache_remove(cache);
    if (cache->valid && cache->free_cache) cache->free_cache(cache, cache->magic);
    free(cache->timestamp);
    free(cache->rootoid);
    free(cache);
    return SNMPERR_SUCCESS;
}

netsnmp_cache *netsnmp_cache_find_by_oid(const oid *rootoid, int rootoid_len)
{
    netsnmp_cache *c;
    for (c = ns_caches; c; c = c->next)
        if (!snmp_oid_compare(c->rootoid, (size_t)c->rootoid_len, rootoid, (size_t)rootoid_len)) return c;
    return NULL;
}

int netsnmp_cache_check_expired(netsnmp_cache *cache)
{
    if (!cache) return 0;
    if (!cache->valid || !cache->timestamp || cache->timeout <= 0) cache->expired = 1;
    else cache->expired = (char)atime_ready(cache->timestamp, 1000 * cache->timeout);
    return cache->expired;
}

static int ns_cache_load(netsnmp_cache *cache)
{
    int ret;
    if (cache->valid && !(cache->flags & NETSNMP_CACHE_DONT_FREE_BEFORE_LOAD) && cache->free_cache) cache->free_cache(cache, cache->magic);
    cache->valid = 0;
    ret = cache->load_cache(cache, cache->magic);
    if (ret < 0) {
        cache->valid = 0;
        return ret;
    }
    cache->valid = 1;
    cache->expired = 0;
    if (!cache->timestamp) cache->timestamp = atime_newMarker();
    else atime_setMarker(cache->timestamp);
    return ret;
}

int netsnmp_cache_check_and_reload(netsnmp_cache *cache)
{
    if (!cache) return 0;
    if (cache->valid && !netsnmp_cache_check_expired(cache)) return 0;
    return ns_cache_load(cache);
}

static void ns_cache_timer(unsigned int reg, void *arg)
{
    netsnmp_cache *cache = (netsnmp_cache *)arg;
    (void)reg;
    if (!cache || !netsnmp_cache_check_expired(cache)) return;
    if (cache->flags & NETSNMP_CACHE_AUTO_RELOAD) {
        ns_cache_load(cache);
        return;
    }
    if (!(cache->flags & NETSNMP_CACHE_DONT_FREE_EXPIRED) && cache->valid) {
        if (cache->free_cache) cache->free_cache(cache, cache->magic);
        cache->valid = 0;
    }
}

unsigned int netsnmp_cache_timer_start(netsnmp_cache *cache)
{
    if (!cache) return 0;
    if (cache->timer_id) return (unsigned int)cache->timer_id;
    if (cache->timeout <= 0) return 0;
    cache->timer_id = snmp_alarm_register((unsigned int)cache->timeout, SA_REPEAT, ns_cache_timer, cache);
    return (unsigned int)cache->timer_id;
}

void netsnmp_cache_reqinfo_insert(netsnmp_cache *cache, netsnmp_agent_request_info *reqinfo, const char *name)
{
    char key[256];
    snprintf(key, sizeof(key), "%s:%s", CACHE_NAME, name ? name : "");
    if (netsnmp_agent_get_list_data(reqinfo, key)) return;
    netsnmp_agent_add_list_data(reqinfo, netsnmp_create_data_list(key, cache, NULL));
}

netsnmp_cache *netsnmp_cache_reqinfo_extract(netsnmp_agent_request_info *reqinfo, const char *name)
{
    char key[256];
    snprintf(key, sizeof(key), "%s:%s", CACHE_NAME, name ? name : "");
    return (netsnmp_cache *)netsnmp_agent_get_list_data(reqinfo, key);
}

netsnmp_cache *netsnmp_extract_cache_info(netsnmp_agent_request_info *reqinfo) { return netsnmp_cache_reqinfo_extract(reqinfo, CACHE_NAME); }

int netsnmp_cache_is_valid(netsnmp_agent_request_info *reqinfo, const char *name)
{
    netsnmp_cache *c = netsnmp_cache_reqinfo_extract(reqinfo, name);
    return c && c->valid;
}

int netsnmp_is_cache_valid(netsnmp_agent_request_info *reqinfo) { return netsnmp_cache_is_valid(reqinfo, CACHE_NAME); }

static int ns_cache_helper(netsnmp_mib_handler *handler, netsnmp_handler_registration *reginfo, netsnmp_agent_request_info *reqinfo,
                           netsnmp_request_info *requests)
{
    netsnmp_cache *cache = (netsnmp_cache *)handler->myvoid;
    netsnmp_handler_args args;
    if (!cache) return SNMP_ERR_GENERR;
    switch (reqinfo->mode) {
    case MODE_GET:
    case MODE_GETNEXT:
    case MODE_GETBULK:
    case MODE_GET_STASH:
    case MODE_SET_RESERVE1:
        if (!cache->enabled) break;
        if (netsnmp_cache_is_valid(reqinfo, handler->handler_name)) break;
        if (cache->flags & NETSNMP_CACHE_HINT_HANDLER_ARGS) {
            args.handler = handler;
            args.reginfo = reginfo;
            args.reqinfo = reqinfo;
            args.requests = requests;
            cache->cache_hint = &args;
        }
        netsnmp_cache_check_and_reload(cache);
        cache->cache_hint = NULL;
        netsnmp_cache_reqinfo_insert(cache, reqinfo, handler->handler_name);
        break;
    case MODE_SET_COMMIT:
    case MODE_SET_UNDO:
        /* o SET mudou os dados: a próxima leitura recarrega */
        if (cache->valid && !(cache->flags & NETSNMP_CACHE_DONT_INVALIDATE_ON_SET)) {
            if (cache->free_cache) cache->free_cache(cache, cache->magic);
            cache->valid = 0;
        }
        break;
    }
    return SNMP_ERR_NOERROR;
}

netsnmp_mib_handler *netsnmp_cache_handler_get(netsnmp_cache *cache)
{
    netsnmp_mib_handler *h = netsnmp_create_handler(CACHE_NAME, ns_cache_helper);
    if (!h) return NULL;
    h->myvoid = cache;
    /* o handler só prepara o cache; o próximo da cadeia responde */
    h->flags |= MIB_HANDLER_AUTO_NEXT;
    if (cache) {
        if (cache->flags & NETSNMP_CACHE_PRELOAD) ns_cache_load(cache);
        if (cache->flags & NETSNMP_CACHE_AUTO_RELOAD) netsnmp_cache_timer_start(cache);
    }
    return h;
}

netsnmp_mib_handler *netsnmp_get_cache_handler(int timeout, NetsnmpCacheLoad *load_hook, NetsnmpCacheFree *free_hook, const oid *rootoid,
                                               int rootoid_len)
{
    netsnmp_cache *c = netsnmp_cache_create(timeout, load_hook, free_hook, rootoid, rootoid_len);
    netsnmp_mib_handler *h;
    if (!c) return NULL;
    h = netsnmp_cache_handler_get(c);
    if (!h) netsnmp_cache_free(c);
    return h;
}

int netsnmp_register_cache_handler(netsnmp_handler_registration *reginfo, int timeout, NetsnmpCacheLoad *load_hook, NetsnmpCacheFree *free_hook)
{
    netsnmp_mib_handler *h;
    if (!reginfo) return MIB_REGISTRATION_FAILED;
    h = netsnmp_get_cache_handler(timeout, load_hook, free_hook, reginfo->rootoid, (int)reginfo->rootoid_len);
    if (!h) return MIB_REGISTRATION_FAILED;
    netsnmp_inject_handler(reginfo, h);
    return netsnmp_register_handler(reginfo);
}

/* ------------------------------------------------------------------ all_helpers.h */
void netsnmp_init_helpers(void)
{
    netsnmp_init_debug_helper();
    netsnmp_init_serialize();
    netsnmp_init_read_only_helper();
    netsnmp_init_bulk_to_next_helper();
    netsnmp_init_table_dataset();
    netsnmp_init_row_merge();
    netsnmp_init_stash_cache_helper();
}
