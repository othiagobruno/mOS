/*
 * mOS libSystem — libnetsnmp.25: PDUs e varbinds (pdu_api.h, varbind_api.h, snmp_client.h, parte de
 * snmp_api.h): criar, copiar e liberar PDUs, colocar valores nas variáveis, snmp_add_var, a codificação BER
 * do PDU (snmp_pdu_build, snmp_pdu_realloc_rbuild, snmp_pdu_parse), as mensagens de erro (output_api.h),
 * contadores de estatística e os identificadores de pedido. Escrito a partir das assinaturas do SDK.
 */
#include "netsnmp_onda13.h"

int snmp_errno = 0;
oid nullOid[] = {0, 0};
int nullOidLen = sizeof(nullOid);
char mos_ns13_detail[SNMP_DETAIL_SIZE];
int mos_ns13_detail_set = 0;

/* ------------------------------------------------------------------ identificadores */
static long ns_reqid, ns_msgid, ns_sessid, ns_transid;

static long ns_next_id(long *v)
{
    if (*v == 0) {
        /* começa num ponto aleatório, como a biblioteca do macOS */
        *v = (long)(arc4random() & 0x7fffffff);
    }
    *v = (*v + 1) & 0x7fffffff;
    if (*v == 0) *v = 1;
    if (netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_16BIT_IDS)) *v &= 0x7fff;
    return *v;
}

long snmp_get_next_reqid(void) { return ns_next_id(&ns_reqid); }
long snmp_get_next_msgid(void) { return ns_next_id(&ns_msgid); }
long snmp_get_next_sessid(void) { return ns_next_id(&ns_sessid); }
long snmp_get_next_transid(void) { return ns_next_id(&ns_transid); }

/* ------------------------------------------------------------------ estatísticas */
static u_int ns_stats[MAX_STATS];

u_int snmp_increment_statistic(int which)
{
    if (which < 0 || which >= MAX_STATS) return 0;
    return ++ns_stats[which];
}

u_int snmp_increment_statistic_by(int which, int count)
{
    if (which < 0 || which >= MAX_STATS) return 0;
    ns_stats[which] += (u_int)count;
    return ns_stats[which];
}

u_int snmp_get_statistic(int which)
{
    if (which < 0 || which >= MAX_STATS) return 0;
    return ns_stats[which];
}

void snmp_init_statistics(void) { memset(ns_stats, 0, sizeof(ns_stats)); }

/* ------------------------------------------------------------------ erros */
void snmp_set_detail(const char *detail_string)
{
    if (detail_string) {
        snprintf(mos_ns13_detail, sizeof(mos_ns13_detail), "%s", detail_string);
        mos_ns13_detail_set = 1;
    } else {
        mos_ns13_detail[0] = 0;
        mos_ns13_detail_set = 0;
    }
}

static const char *ns_api_errors[-SNMPERR_MAX + 1] = {
    "No error",                                                  /* SNMPERR_SUCCESS */
    "Generic error",                                             /* SNMPERR_GENERR */
    "Invalid local port",                                        /* SNMPERR_BAD_LOCPORT */
    "Unknown host",                                              /* SNMPERR_BAD_ADDRESS */
    "Unknown session",                                           /* SNMPERR_BAD_SESSION */
    "Too long",                                                  /* SNMPERR_TOO_LONG */
    "No socket",                                                 /* SNMPERR_NO_SOCKET */
    "Cannot send V2 PDU on V1 session",                          /* SNMPERR_V2_IN_V1 */
    "Cannot send V1 PDU on V2 session",                          /* SNMPERR_V1_IN_V2 */
    "Bad value for non-repeaters",                               /* SNMPERR_BAD_REPEATERS */
    "Bad value for max-repetitions",                             /* SNMPERR_BAD_REPETITIONS */
    "Error building ASN.1 representation",                       /* SNMPERR_BAD_ASN1_BUILD */
    "Failure in sendto",                                         /* SNMPERR_BAD_SENDTO */
    "Bad parse of ASN.1 type",                                   /* SNMPERR_BAD_PARSE */
    "Bad version specified",                                     /* SNMPERR_BAD_VERSION */
    "Bad source party specified",                                /* SNMPERR_BAD_SRC_PARTY */
    "Bad destination party specified",                           /* SNMPERR_BAD_DST_PARTY */
    "Bad context specified",                                     /* SNMPERR_BAD_CONTEXT */
    "Bad community specified",                                   /* SNMPERR_BAD_COMMUNITY */
    "Cannot send noAuth/Priv",                                   /* SNMPERR_NOAUTH_DESPRIV */
    "Bad ACL definition",                                        /* SNMPERR_BAD_ACL */
    "Bad Party definition",                                      /* SNMPERR_BAD_PARTY */
    "Session abort failure",                                     /* SNMPERR_ABORT */
    "Unknown PDU type",                                          /* SNMPERR_UNKNOWN_PDU */
    "Timeout",                                                   /* SNMPERR_TIMEOUT */
    "Failure in recvfrom",                                       /* SNMPERR_BAD_RECVFROM */
    "Unable to determine contextEngineID",                       /* SNMPERR_BAD_ENG_ID */
    "No securityName specified",                                 /* SNMPERR_BAD_SEC_NAME */
    "Unable to determine securityLevel",                         /* SNMPERR_BAD_SEC_LEVEL */
    "ASN.1 parse error in message",                              /* SNMPERR_ASN_PARSE_ERR */
    "Unknown security model in message",                         /* SNMPERR_UNKNOWN_SEC_MODEL */
    "Invalid message (e.g. msgFlags)",                           /* SNMPERR_INVALID_MSG */
    "Unknown engine ID",                                         /* SNMPERR_UNKNOWN_ENG_ID */
    "Unknown user name",                                         /* SNMPERR_UNKNOWN_USER_NAME */
    "Unsupported security level",                                /* SNMPERR_UNSUPPORTED_SEC_LEVEL */
    "Authentication failure (incorrect password, community or key)", /* SNMPERR_AUTHENTICATION_FAILURE */
    "Not in time window",                                        /* SNMPERR_NOT_IN_TIME_WINDOW */
    "Decryption error",                                          /* SNMPERR_DECRYPTION_ERR */
    "SCAPI general failure",                                     /* SNMPERR_SC_GENERAL_FAILURE */
    "SCAPI sub-system not configured",                           /* SNMPERR_SC_NOT_CONFIGURED */
    "Key tools not available",                                   /* SNMPERR_KT_NOT_AVAILABLE */
    "Unknown Report message",                                    /* SNMPERR_UNKNOWN_REPORT */
    "USM generic error",                                         /* SNMPERR_USM_GENERICERROR */
    "USM unknown security name (no such user exists)",           /* SNMPERR_USM_UNKNOWNSECURITYNAME */
    "USM unsupported security level (this user has not been configured for that level of security)", /* SNMPERR_USM_UNSUPPORTEDSECURITYLEVEL */
    "USM encryption error",                                      /* SNMPERR_USM_ENCRYPTIONERROR */
    "USM authentication failure (incorrect password or key)",    /* SNMPERR_USM_AUTHENTICATIONFAILURE */
    "USM parse error",                                           /* SNMPERR_USM_PARSEERROR */
    "USM unknown engineID",                                      /* SNMPERR_USM_UNKNOWNENGINEID */
    "USM not in time window",                                    /* SNMPERR_USM_NOTINTIMEWINDOW */
    "USM decryption error",                                      /* SNMPERR_USM_DECRYPTIONERROR */
    "MIB not initialized",                                       /* SNMPERR_NOMIB */
    "Value out of range",                                        /* SNMPERR_RANGE */
    "Sub-id out of range",                                       /* SNMPERR_MAX_SUBID */
    "Bad sub-id in object identifier",                           /* SNMPERR_BAD_SUBID */
    "Object identifier too long",                                /* SNMPERR_LONG_OID */
    "Bad value name",                                            /* SNMPERR_BAD_NAME */
    "Bad value notation",                                        /* SNMPERR_VALUE */
    "Unknown Object Identifier",                                 /* SNMPERR_UNKNOWN_OBJID */
    "No PDU in snmp_send",                                       /* SNMPERR_NULL_PDU */
    "Missing variables in PDU",                                  /* SNMPERR_NO_VARS */
    "Bad variable type",                                         /* SNMPERR_VAR_TYPE */
    "Out of memory (malloc failure)",                            /* SNMPERR_MALLOC */
    "Kerberos related error",                                    /* SNMPERR_KRB5 */
    "Protocol error",                                            /* SNMPERR_PROTOCOL */
    "OID not increasing",                                        /* SNMPERR_OID_NONINCREASING */
    "Context probe",                                             /* SNMPERR_JUST_A_CONTEXT_PROBE */
    "Configuration data found but the transport can't be configured", /* SNMPERR_TRANSPORT_NO_CONFIG */
    "Transport configuration failed",                            /* SNMPERR_TRANSPORT_CONFIG_ERROR */
};

const char *snmp_api_errstring(int snmp_errnumber)
{
    static char msg_buf[SNMP_DETAIL_SIZE + 128];
    const char *msg;
    if (snmp_errnumber >= SNMPERR_MAX && snmp_errnumber <= SNMPERR_GENERR) msg = ns_api_errors[-snmp_errnumber];
    else if (snmp_errnumber == SNMPERR_SUCCESS) msg = ns_api_errors[0];
    else msg = NULL;
    if (!msg) {
        snprintf(msg_buf, sizeof(msg_buf), "Unknown error: %d", snmp_errnumber);
    } else if (mos_ns13_detail_set) {
        snprintf(msg_buf, sizeof(msg_buf), "%s (%s)", msg, mos_ns13_detail);
        mos_ns13_detail_set = 0;
    } else {
        snprintf(msg_buf, sizeof(msg_buf), "%s", msg);
    }
    return msg_buf;
}

static const char *ns_pdu_errors[] = {
    "(noError) No Error",
    "(tooBig) Response message would have been too large.",
    "(noSuchName) There is no such variable name in this MIB.",
    "(badValue) The value given has the wrong type or length.",
    "(readOnly) The two parties used do not have access to use the specified SNMP PDU.",
    "(genError) A general failure occured",
    "noAccess",
    "wrongType (The set datatype does not match the data type the agent expects)",
    "wrongLength (The set value has an illegal length from what the agent expects)",
    "wrongEncoding",
    "wrongValue (The set value is illegal or unsupported in some way)",
    "noCreation (That table does not support row creation or that object can not ever be created)",
    "inconsistentValue (The set value is illegal or unsupported in some way)",
    "resourceUnavailable (This is likely a out-of-memory failure within the agent)",
    "commitFailed",
    "undoFailed",
    "authorizationError (access denied to that object)",
    "notWritable (That object does not support modification)",
    "inconsistentName (That object can not currently be created)",
};

const char *snmp_errstring(int errstat)
{
    if (errstat >= SNMP_ERR_NOERROR && errstat <= SNMP_ERR_INCONSISTENTNAME) return ns_pdu_errors[errstat];
    return "Unknown Error";
}

void snmp_error(netsnmp_session *psess, int *p_errno, int *p_snmp_errno, char **p_str)
{
    char buf[SPRINT_MAX_LEN];
    int snmp_errnumber;
    if (p_errno) *p_errno = psess ? psess->s_errno : 0;
    if (p_snmp_errno) *p_snmp_errno = psess ? psess->s_snmp_errno : 0;
    if (!p_str) return;
    snmp_errnumber = psess ? psess->s_snmp_errno : snmp_errno;
    snprintf(buf, sizeof(buf), "%s", snmp_api_errstring(snmp_errnumber));
    if (psess && psess->s_errno) {
        size_t n = strlen(buf);
        snprintf(buf + n, sizeof(buf) - n, " (%s)", strerror(psess->s_errno));
    }
    *p_str = mos_ns13_strdup(buf);
}

void snmp_perror(const char *prog_string)
{
    const char *str = snmp_api_errstring(snmp_errno);
    snmp_log(LOG_ERR, "%s: %s\n", prog_string ? prog_string : "", str);
}

void snmp_sess_perror(const char *prog_string, netsnmp_session *ss)
{
    char *err = NULL;
    snmp_error(ss, NULL, NULL, &err);
    snmp_log(LOG_ERR, "%s: %s\n", prog_string ? prog_string : "", err ? err : "");
    free(err);
}

void netsnmp_sess_log_error(int priority, const char *prog_string, netsnmp_session *ss)
{
    char *err = NULL;
    snmp_error(ss, NULL, NULL, &err);
    snmp_log(priority, "%s: %s\n", prog_string ? prog_string : "", err ? err : "");
    free(err);
}

const char *snmp_pdu_type(int type)
{
    static char unknown[20];
    switch (type) {
    case SNMP_MSG_GET: return "GET";
    case SNMP_MSG_GETNEXT: return "GETNEXT";
    case SNMP_MSG_GETBULK: return "GETBULK";
    case SNMP_MSG_SET: return "SET";
    case SNMP_MSG_RESPONSE: return "RESPONSE";
    case SNMP_MSG_TRAP: return "TRAP";
    case SNMP_MSG_INFORM: return "INFORM";
    case SNMP_MSG_TRAP2: return "TRAP2";
    case SNMP_MSG_REPORT: return "REPORT";
    default:
        snprintf(unknown, sizeof(unknown), "?0x%2X?", type);
        return unknown;
    }
}

/* ------------------------------------------------------------------ varbinds */
static void ns_free_val(netsnmp_variable_list *var)
{
    if (var->val.string && var->val.string != var->buf && var->val.string != (u_char *)&var->val) free(var->val.string);
    var->val.string = NULL;
    var->val_len = 0;
}

int snmp_set_var_value(netsnmp_variable_list *var, const void *value, size_t len)
{
    int largeval = 1;
    if (!var) return 1;
    ns_free_val(var);
    if (len <= sizeof(var->buf)) {
        var->val.string = var->buf;
        largeval = 0;
    }
    if (!value || !len) {
        var->val_len = 0;
        if (largeval) var->val.string = var->buf;
        return 0;
    }
    if (largeval) {
        var->val.string = (u_char *)malloc(len);
        if (!var->val.string) return 1;
    }
    switch (var->type) {
    case ASN_INTEGER: case ASN_UNSIGNED: case ASN_TIMETICKS: case ASN_COUNTER: case ASN_UINTEGER:
        if (len == sizeof(int)) {
            if (var->type == ASN_INTEGER) *var->val.integer = (long)*(const int *)value;
            else *(u_long *)var->val.integer = (u_long)*(const u_int *)value;
        } else if (len == sizeof(long)) {
            *var->val.integer = *(const long *)value;
            if (var->type != ASN_INTEGER) *var->val.integer &= 0xffffffffL;
        } else if (len == sizeof(short)) {
            if (var->type == ASN_INTEGER) *var->val.integer = (long)*(const short *)value;
            else *(u_long *)var->val.integer = (u_long)*(const u_short *)value;
        } else if (len == sizeof(char)) {
            if (var->type == ASN_INTEGER) *var->val.integer = (long)*(const signed char *)value;
            else *(u_long *)var->val.integer = (u_long)*(const u_char *)value;
        } else {
            return 1;
        }
        var->val_len = sizeof(long);
        return 0;
    case ASN_COUNTER64: case ASN_OPAQUE_COUNTER64: case ASN_OPAQUE_U64: case ASN_OPAQUE_I64:
        if (len < sizeof(struct counter64)) return 1;
        memcpy(var->val.counter64, value, sizeof(struct counter64));
        var->val_len = sizeof(struct counter64);
        return 0;
    case ASN_OPAQUE_FLOAT:
        if (len < sizeof(float)) return 1;
        memcpy(var->val.floatVal, value, sizeof(float));
        var->val_len = sizeof(float);
        return 0;
    case ASN_OPAQUE_DOUBLE:
        if (len < sizeof(double)) return 1;
        memcpy(var->val.doubleVal, value, sizeof(double));
        var->val_len = sizeof(double);
        return 0;
    default:
        memmove(var->val.string, value, len);
        var->val_len = len;
        /* as cadeias pequenas ficam terminadas em NUL, como na biblioteca do macOS */
        if (!largeval && len < sizeof(var->buf)) var->buf[len] = 0;
        return 0;
    }
}

int snmp_set_var_typed_value(netsnmp_variable_list *newvar, u_char type, const void *val_str, size_t val_len)
{
    if (!newvar) return 1;
    newvar->type = type;
    return snmp_set_var_value(newvar, val_str, val_len);
}

int snmp_set_var_typed_integer(netsnmp_variable_list *newvar, u_char type, long val)
{
    if (!newvar) return 1;
    newvar->type = type;
    switch (type) {
    case ASN_INTEGER: case ASN_UNSIGNED: case ASN_TIMETICKS: case ASN_COUNTER: case ASN_UINTEGER:
        return snmp_set_var_value(newvar, &val, sizeof(long));
    default:
        snmp_log(LOG_ERR, "snmp_set_var_typed_integer() called with non-integer type (%d)\n", type);
        return 1;
    }
}

int snmp_set_var_objid(netsnmp_variable_list *vp, const oid *objid, size_t name_length)
{
    size_t len = sizeof(oid) * name_length;
    if (!vp) return 1;
    if (vp->name != vp->name_loc && vp->name) free(vp->name);
    vp->name = vp->name_loc;
    vp->name_length = 0;
    if (name_length > MAX_OID_LEN) {
        vp->name = (oid *)malloc(len);
        if (!vp->name) {
            vp->name = vp->name_loc;
            return 1;
        }
    }
    if (objid && len) memmove(vp->name, objid, len);
    vp->name_length = name_length;
    return 0;
}

netsnmp_variable_list *snmp_varlist_add_variable(netsnmp_variable_list **varlist, const oid *name, size_t name_length, u_char type,
                                                 const void *value, size_t len)
{
    netsnmp_variable_list *vars, *vtmp;
    if (!varlist) return NULL;
    vars = (netsnmp_variable_list *)calloc(1, sizeof(*vars));
    if (!vars) return NULL;
    vars->type = type;
    vars->name = vars->name_loc;
    vars->val.string = vars->buf;
    if (snmp_set_var_value(vars, value, len) || (name && snmp_set_var_objid(vars, name, name_length))) {
        snmp_free_var(vars);
        return NULL;
    }
    if (!*varlist) {
        *varlist = vars;
    } else {
        for (vtmp = *varlist; vtmp->next_variable; vtmp = vtmp->next_variable)
            ;
        vtmp->next_variable = vars;
    }
    return vars;
}

netsnmp_variable_list *snmp_pdu_add_variable(netsnmp_pdu *pdu, const oid *name, size_t name_length, u_char type, const void *value, size_t len)
{
    if (!pdu) return NULL;
    return snmp_varlist_add_variable(&pdu->variables, name, name_length, type, value, len);
}

netsnmp_variable_list *snmp_add_null_var(netsnmp_pdu *pdu, const oid *name, size_t name_length)
{
    return snmp_pdu_add_variable(pdu, name, name_length, ASN_NULL, NULL, 0);
}

void snmp_free_var_internals(netsnmp_variable_list *var)
{
    if (!var) return;
    if (var->name != var->name_loc && var->name) free(var->name);
    var->name = var->name_loc;
    ns_free_val(var);
    if (var->data) {
        if (var->dataFreeHook) var->dataFreeHook(var->data);
        else free(var->data);
        var->data = NULL;
    }
}

void snmp_free_var(netsnmp_variable_list *var)
{
    if (!var) return;
    snmp_free_var_internals(var);
    free(var);
}

void snmp_free_varbind(netsnmp_variable_list *var)
{
    while (var) {
        netsnmp_variable_list *n = var->next_variable;
        snmp_free_var(var);
        var = n;
    }
}

int snmp_clone_mem(void **dstPtr, const void *srcPtr, unsigned len)
{
    if (!dstPtr) return 1;
    *dstPtr = NULL;
    if (srcPtr) {
        *dstPtr = malloc(len + 1);
        if (!*dstPtr) return 1;
        memmove(*dstPtr, srcPtr, len);
        ((char *)*dstPtr)[len] = 0;
    }
    return 0;
}

int snmp_clone_var(netsnmp_variable_list *var, netsnmp_variable_list *newvar)
{
    if (!newvar || !var) return 1;
    memmove(newvar, var, sizeof(netsnmp_variable_list));
    newvar->next_variable = NULL;
    newvar->name = NULL;
    newvar->val.string = NULL;
    newvar->data = NULL;
    newvar->dataFreeHook = NULL;
    newvar->index = 0;
    if (snmp_set_var_objid(newvar, var->name, var->name_length)) return 1;
    if (var->val.string) {
        if (var->val.string != var->buf) {
            if (var->val_len <= sizeof(var->buf)) {
                newvar->val.string = newvar->buf;
            } else {
                newvar->val.string = (u_char *)malloc(var->val_len);
                if (!newvar->val.string) return 1;
            }
            memmove(newvar->val.string, var->val.string, var->val_len);
        } else {
            newvar->val.string = newvar->buf;
        }
    } else {
        newvar->val.string = NULL;
        newvar->val_len = 0;
    }
    return 0;
}

netsnmp_variable_list *snmp_clone_varbind(netsnmp_variable_list *varlist)
{
    netsnmp_variable_list *ptr, *newvar = NULL, *tail = NULL;
    for (ptr = varlist; ptr; ptr = ptr->next_variable) {
        netsnmp_variable_list *t = (netsnmp_variable_list *)malloc(sizeof(*t));
        if (!t) {
            snmp_free_varbind(newvar);
            return NULL;
        }
        if (snmp_clone_var(ptr, t)) {
            if (t->name && t->name != t->name_loc) free(t->name);
            free(t);
            snmp_free_varbind(newvar);
            return NULL;
        }
        if (tail) tail->next_variable = t;
        else newvar = t;
        tail = t;
    }
    return newvar;
}

void snmp_reset_var_buffers(netsnmp_variable_list *var)
{
    for (; var; var = var->next_variable) {
        if (var->name != var->name_loc) {
            if (var->name) free(var->name);
            var->name = var->name_loc;
            var->name_length = 0;
        }
        if (var->val.string != var->buf) {
            if (var->val.string) free(var->val.string);
            var->val.string = var->buf;
            var->val_len = 0;
        }
    }
}

void snmp_reset_var_types(netsnmp_variable_list *vbl, u_char new_type)
{
    for (; vbl; vbl = vbl->next_variable) vbl->type = new_type;
}

void snmp_replace_var_types(netsnmp_variable_list *vbl, u_char old_type, u_char new_type)
{
    for (; vbl; vbl = vbl->next_variable)
        if (vbl->type == old_type) vbl->type = new_type;
}

int count_varbinds(netsnmp_variable_list *var_ptr)
{
    int count = 0;
    for (; var_ptr; var_ptr = var_ptr->next_variable) count++;
    return count;
}

int count_varbinds_of_type(netsnmp_variable_list *var_ptr, u_char type)
{
    int count = 0;
    for (; var_ptr; var_ptr = var_ptr->next_variable)
        if (var_ptr->type == type) count++;
    return count;
}

netsnmp_variable_list *find_varbind_of_type(netsnmp_variable_list *var_ptr, u_char type)
{
    for (; var_ptr && var_ptr->type != type; var_ptr = var_ptr->next_variable)
        ;
    return var_ptr;
}

netsnmp_variable_list *find_varbind_in_list(netsnmp_variable_list *vblist, const oid *name, size_t len)
{
    for (; vblist; vblist = vblist->next_variable)
        if (!snmp_oid_compare(vblist->name, vblist->name_length, name, len)) return vblist;
    return NULL;
}

unsigned long snmp_varbind_len(netsnmp_pdu *pdu)
{
    unsigned long n = 0;
    netsnmp_variable_list *v;
    if (!pdu) return 0;
    for (v = pdu->variables; v; v = v->next_variable) n++;
    return n;
}

/* ------------------------------------------------------------------ PDUs */
netsnmp_pdu *snmp_pdu_create(int command)
{
    netsnmp_pdu *pdu = (netsnmp_pdu *)calloc(1, sizeof(netsnmp_pdu));
    if (!pdu) return NULL;
    pdu->version = SNMP_DEFAULT_VERSION;
    pdu->command = command;
    pdu->errstat = SNMP_DEFAULT_ERRSTAT;
    pdu->errindex = SNMP_DEFAULT_ERRINDEX;
    pdu->securityNameLen = 0;
    pdu->contextNameLen = 0;
    pdu->time = 0;
    pdu->reqid = snmp_get_next_reqid();
    pdu->msgid = snmp_get_next_msgid();
    return pdu;
}

void mos_ns13_free_state_ref(netsnmp_pdu *pdu);

void snmp_free_pdu(netsnmp_pdu *pdu)
{
    if (!pdu) return;
    mos_ns13_free_state_ref(pdu);
    snmp_free_varbind(pdu->variables);
    free(pdu->enterprise);
    free(pdu->community);
    free(pdu->contextEngineID);
    free(pdu->securityEngineID);
    free(pdu->contextName);
    free(pdu->securityName);
    free(pdu->transport_data);
    memset(pdu, 0, sizeof(*pdu));
    free(pdu);
}

/* copia o PDU; skip/copy escolhem as variáveis; drop_idx (1..n) tira uma delas */
static netsnmp_pdu *ns_clone_pdu(netsnmp_pdu *pdu, int skip, int copy_count, int drop_idx)
{
    netsnmp_pdu *n;
    netsnmp_variable_list *v, *tail = NULL;
    int i = 0, copied = 0;
    if (!pdu) return NULL;
    n = (netsnmp_pdu *)malloc(sizeof(*n));
    if (!n) return NULL;
    memmove(n, pdu, sizeof(*n));
    n->variables = NULL;
    n->enterprise = NULL;
    n->community = NULL;
    n->securityEngineID = NULL;
    n->securityName = NULL;
    n->contextEngineID = NULL;
    n->contextName = NULL;
    n->transport_data = NULL;
    n->securityStateRef = NULL;
    if (snmp_clone_mem((void **)&n->enterprise, pdu->enterprise, (unsigned)(pdu->enterprise_length * sizeof(oid))) ||
        snmp_clone_mem((void **)&n->community, pdu->community, (unsigned)pdu->community_len) ||
        snmp_clone_mem((void **)&n->contextEngineID, pdu->contextEngineID, (unsigned)pdu->contextEngineIDLen) ||
        snmp_clone_mem((void **)&n->securityEngineID, pdu->securityEngineID, (unsigned)pdu->securityEngineIDLen) ||
        snmp_clone_mem((void **)&n->contextName, pdu->contextName, (unsigned)pdu->contextNameLen) ||
        snmp_clone_mem((void **)&n->securityName, pdu->securityName, (unsigned)pdu->securityNameLen) ||
        snmp_clone_mem((void **)&n->transport_data, pdu->transport_data, (unsigned)pdu->transport_data_length)) {
        snmp_free_pdu(n);
        return NULL;
    }
    /* o estado de segurança é do modelo que o criou: ele faz a cópia */
    if (pdu->securityStateRef) {
        struct snmp_secmod_def *sptr = find_sec_mod(pdu->securityModel);
        if (sptr && sptr->pdu_clone) sptr->pdu_clone(pdu, n);
    }
    for (v = pdu->variables; v; v = v->next_variable) {
        netsnmp_variable_list *c;
        i++;
        if (i <= skip) continue;
        if (copy_count >= 0 && copied >= copy_count) break;
        if (i == drop_idx) continue;
        c = (netsnmp_variable_list *)malloc(sizeof(*c));
        if (!c || snmp_clone_var(v, c)) {
            free(c);
            snmp_free_pdu(n);
            return NULL;
        }
        if (tail) tail->next_variable = c;
        else n->variables = c;
        tail = c;
        copied++;
    }
    return n;
}

netsnmp_pdu *snmp_clone_pdu(netsnmp_pdu *pdu) { return ns_clone_pdu(pdu, 0, -1, 0); }

netsnmp_pdu *snmp_split_pdu(netsnmp_pdu *pdu, int skip_count, int copy_count)
{
    return ns_clone_pdu(pdu, skip_count, copy_count, 0);
}

netsnmp_pdu *snmp_fix_pdu(netsnmp_pdu *pdu, int command)
{
    netsnmp_pdu *n;
    if (!pdu || pdu->command != SNMP_MSG_RESPONSE || pdu->errstat == SNMP_ERR_NOERROR || !pdu->variables ||
        pdu->errindex > (long)snmp_varbind_len(pdu) || pdu->errindex <= 0)
        return NULL;
    n = ns_clone_pdu(pdu, 0, -1, (int)pdu->errindex);
    if (!n) return NULL;
    if (!n->variables) {
        snmp_free_pdu(n);
        return NULL;
    }
    n->command = command;
    n->reqid = snmp_get_next_reqid();
    n->msgid = snmp_get_next_msgid();
    n->errstat = SNMP_DEFAULT_ERRSTAT;
    n->errindex = SNMP_DEFAULT_ERRINDEX;
    return n;
}

/* ------------------------------------------------------------------ snmp_add_var */
static int ns_hexval_str(const char *s, u_char *out, size_t *len)
{
    size_t n = 0;
    while (*s) {
        if (ns_isspace((unsigned char)*s)) { s++; continue; }
        if (!ns_isxdigit((unsigned char)s[0]) || !ns_isxdigit((unsigned char)s[1])) return 0;
        if (n >= *len) return 0;
        out[n++] = (u_char)((ns_hexval(s[0]) << 4) | ns_hexval(s[1]));
        s += 2;
    }
    *len = n;
    return 1;
}

static int ns_type_ok(struct tree *tp, char type)
{
    if (!tp || netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DONT_CHECK_RANGE)) return 1;
    switch (type) {
    case 'i': return tp->type == TYPE_INTEGER || tp->type == TYPE_INTEGER32 || tp->type == TYPE_OTHER;
    case 'u': return tp->type == TYPE_GAUGE || tp->type == TYPE_UNSIGNED32 || tp->type == TYPE_OTHER;
    case '3': return tp->type == TYPE_UINTEGER || tp->type == TYPE_OTHER;
    case 'c': return tp->type == TYPE_COUNTER || tp->type == TYPE_OTHER;
    case 'C': return tp->type == TYPE_COUNTER64 || tp->type == TYPE_OTHER;
    case 't': return tp->type == TYPE_TIMETICKS || tp->type == TYPE_OTHER;
    case 'a': return tp->type == TYPE_IPADDR || tp->type == TYPE_NETADDR || tp->type == TYPE_OTHER;
    case 'o': return tp->type == TYPE_OBJID || tp->type == TYPE_OTHER;
    case 's': case 'x': case 'd': return tp->type == TYPE_OCTETSTR || tp->type == TYPE_BITSTRING || tp->type == TYPE_OPAQUE || tp->type == TYPE_OTHER;
    case 'b': return tp->type == TYPE_BITSTRING || tp->type == TYPE_OCTETSTR || tp->type == TYPE_OTHER;
    default: return 1;
    }
}

static int ns_range_ok(struct tree *tp, long v)
{
    struct range_list *r;
    if (!tp || !tp->ranges || netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DONT_CHECK_RANGE)) return 1;
    for (r = tp->ranges; r; r = r->next)
        if (v >= r->low && v <= r->high) return 1;
    return 0;
}

int snmp_add_var(netsnmp_pdu *pdu, const oid *name, size_t name_length, char type, const char *value)
{
    struct tree *tp;
    long ltmp;
    char *ecp;
    int result = SNMPERR_SUCCESS;
    if (!pdu || !value) return SNMPERR_GENERR;
    if (!mos_ns13_tree_head()) netsnmp_init_mib_internals();
    tp = get_tree(name, name_length, mos_ns13_tree_head());
    if (tp && (tp->child_list || !tp->type)) tp = NULL;
    if (tp && type == '=') {
        switch (tp->type) {
        case TYPE_INTEGER: case TYPE_INTEGER32: type = 'i'; break;
        case TYPE_GAUGE: case TYPE_UNSIGNED32: type = 'u'; break;
        case TYPE_UINTEGER: type = '3'; break;
        case TYPE_COUNTER: type = 'c'; break;
        case TYPE_COUNTER64: type = 'C'; break;
        case TYPE_TIMETICKS: type = 't'; break;
        case TYPE_OCTETSTR: type = 's'; break;
        case TYPE_BITSTRING: type = 'b'; break;
        case TYPE_IPADDR: type = 'a'; break;
        case TYPE_OBJID: type = 'o'; break;
        default: break;
        }
    }
    if (!ns_type_ok(tp, type)) {
        snmp_set_detail("Type of attribute does not match the MIB");
        return SNMPERR_VAR_TYPE;
    }
    switch (type) {
    case 'i':
        ltmp = strtol(value, &ecp, 10);
        if (*value == 0 || *ecp) {
            /* rótulo de enumeração: "up" ou "up(1)" */
            struct enum_list *e;
            char lab[MAXLABEL];
            const char *p = strchr(value, '(');
            size_t n = p ? (size_t)(p - value) : strlen(value);
            if (n >= sizeof(lab)) n = sizeof(lab) - 1;
            memcpy(lab, value, n);
            lab[n] = 0;
            for (e = tp ? tp->enums : NULL; e; e = e->next)
                if (!strcmp(e->label, lab)) break;
            if (!e) {
                snmp_set_detail(value);
                return SNMPERR_BAD_NAME;
            }
            ltmp = e->value;
        }
        if (!ns_range_ok(tp, ltmp)) {
            snmp_set_detail(value);
            return SNMPERR_RANGE;
        }
        snmp_pdu_add_variable(pdu, name, name_length, ASN_INTEGER, &ltmp, sizeof(ltmp));
        break;
    case 'u': case '3': case 'c': case 't': {
        u_long u;
        u_char t = type == 'u' ? ASN_GAUGE : type == '3' ? ASN_UINTEGER : type == 'c' ? ASN_COUNTER : ASN_TIMETICKS;
        u = strtoul(value, &ecp, 10);
        if (*value == 0 || *ecp || *value == '-') {
            snmp_set_detail(value);
            return SNMPERR_VALUE;
        }
        snmp_pdu_add_variable(pdu, name, name_length, t, &u, sizeof(u));
        break;
    }
    case 'C': case 'U': case 'I': {
        struct counter64 c64;
        u_char t = type == 'C' ? ASN_COUNTER64 : type == 'U' ? ASN_OPAQUE_U64 : ASN_OPAQUE_I64;
        if (type == 'I') {
            long long v = strtoll(value, &ecp, 10);
            c64.high = (u_long)((unsigned long long)v >> 32) & 0xffffffffUL;
            c64.low = (u_long)v & 0xffffffffUL;
        } else {
            if (!read64(&c64, value)) {
                snmp_set_detail(value);
                return SNMPERR_VALUE;
            }
        }
        snmp_pdu_add_variable(pdu, name, name_length, t, &c64, sizeof(c64));
        break;
    }
    case 'F': {
        float f = (float)strtod(value, &ecp);
        if (*ecp) {
            snmp_set_detail(value);
            return SNMPERR_VALUE;
        }
        snmp_pdu_add_variable(pdu, name, name_length, ASN_OPAQUE_FLOAT, &f, sizeof(f));
        break;
    }
    case 'D': {
        double d = strtod(value, &ecp);
        if (*ecp) {
            snmp_set_detail(value);
            return SNMPERR_VALUE;
        }
        snmp_pdu_add_variable(pdu, name, name_length, ASN_OPAQUE_DOUBLE, &d, sizeof(d));
        break;
    }
    case 'a': {
        in_addr_t a;
        struct in_addr ia;
        if (inet_pton(AF_INET, value, &ia) == 1) a = ia.s_addr;
        else if (netsnmp_gethostbyname_v4(value, &a) != 0) {
            snmp_set_detail(value);
            return SNMPERR_VALUE;
        }
        snmp_pdu_add_variable(pdu, name, name_length, ASN_IPADDRESS, &a, 4);
        break;
    }
    case 'o': {
        oid buf[MAX_OID_LEN];
        size_t len = MAX_OID_LEN;
        if (!snmp_parse_oid(value, buf, &len)) {
            snmp_set_detail(value);
            return SNMPERR_VALUE;
        }
        snmp_pdu_add_variable(pdu, name, name_length, ASN_OBJECT_ID, buf, len * sizeof(oid));
        break;
    }
    case 's': case 'x': case 'd': {
        size_t len = strlen(value) + 1, cap = len;
        u_char *buf = (u_char *)malloc(cap);
        if (!buf) return SNMPERR_MALLOC;
        if (type == 's') {
            if (tp && tp->hint && !netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_NO_DISPLAY_HINT) && strcmp(tp->hint, "255a") &&
                strcmp(tp->hint, "255t")) {
                u_char *hv = NULL;
                int hl = 0;
                if (parse_octet_hint(tp->hint, value, &hv, &hl) == NULL) {
                    free(buf);
                    buf = hv;
                    len = (size_t)hl;
                } else {
                    len = strlen(value);
                    memcpy(buf, value, len);
                }
            } else {
                len = strlen(value);
                memcpy(buf, value, len);
            }
        } else if (type == 'x') {
            len = cap;
            if (!ns_hexval_str(value, buf, &len)) {
                free(buf);
                snmp_set_detail(value);
                return SNMPERR_VALUE;
            }
        } else {
            size_t o = 0;
            u_char *b = buf;
            size_t blen = cap;
            if (!snmp_decimal_to_binary(&b, &blen, &o, 0, value)) {
                free(buf);
                snmp_set_detail(value);
                return SNMPERR_VALUE;
            }
            len = o;
        }
        if (tp && tp->ranges && !netsnmp_ds_get_boolean(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_DONT_CHECK_RANGE) && !ns_range_ok(tp, (long)len)) {
            free(buf);
            snmp_set_detail(value);
            return SNMPERR_RANGE;
        }
        snmp_pdu_add_variable(pdu, name, name_length, ASN_OCTET_STR, buf, len);
        free(buf);
        break;
    }
    case 'b': {
        /* lista de bits: números ou rótulos da enumeração, separados por espaço, vírgula ou tab */
        u_char bits[128];
        size_t maxbit = 0;
        char *dup = mos_ns13_strdup(value), *t, *st;
        memset(bits, 0, sizeof(bits));
        if (!dup) return SNMPERR_MALLOC;
        for (t = strtok_r(dup, " ,\t", &st); t; t = strtok_r(NULL, " ,\t", &st)) {
            long bit = strtol(t, &ecp, 0);
            if (*ecp) {
                struct enum_list *e;
                for (e = tp ? tp->enums : NULL; e; e = e->next)
                    if (!strcmp(e->label, t)) break;
                if (!e) {
                    free(dup);
                    snmp_set_detail(t);
                    return SNMPERR_BAD_NAME;
                }
                bit = e->value;
            }
            if (bit < 0 || bit >= (long)sizeof(bits) * 8) {
                free(dup);
                snmp_set_detail(t);
                return SNMPERR_RANGE;
            }
            bits[bit / 8] |= (u_char)(0x80 >> (bit % 8));
            if ((size_t)bit / 8 + 1 > maxbit) maxbit = (size_t)bit / 8 + 1;
        }
        free(dup);
        snmp_pdu_add_variable(pdu, name, name_length, ASN_OCTET_STR, bits, maxbit);
        break;
    }
    case 'n':
        snmp_pdu_add_variable(pdu, name, name_length, ASN_NULL, NULL, 0);
        break;
    default:
        result = SNMPERR_VAR_TYPE;
        {
            char d[2] = {type, 0};
            snmp_set_detail(d);
        }
        break;
    }
    return result;
}

/* ------------------------------------------------------------------ codificação do PDU */
u_char *snmp_pdu_build(netsnmp_pdu *pdu, u_char *cp, size_t *out_length)
{
    u_char *h0, *h0e = NULL, *h1, *h1e;
    size_t length;
    netsnmp_variable_list *vp;
    if (!pdu || !cp || !out_length) return NULL;
    length = *out_length;
    h0 = cp;
    cp = asn_build_sequence(cp, out_length, (u_char)pdu->command, 0);
    if (!cp) return NULL;
    h0e = cp;
    if (pdu->command == SNMP_MSG_TRAP) {
        long t;
        cp = asn_build_objid(cp, out_length, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_OBJECT_ID), pdu->enterprise, pdu->enterprise_length);
        if (!cp) return NULL;
        cp = asn_build_string(cp, out_length, (u_char)(ASN_IPADDRESS | ASN_PRIMITIVE), pdu->agent_addr, 4);
        if (!cp) return NULL;
        t = pdu->trap_type;
        cp = asn_build_int(cp, out_length, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_INTEGER), &t, sizeof(t));
        if (!cp) return NULL;
        t = pdu->specific_type;
        cp = asn_build_int(cp, out_length, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_INTEGER), &t, sizeof(t));
        if (!cp) return NULL;
        cp = asn_build_unsigned_int(cp, out_length, (u_char)(ASN_TIMETICKS | ASN_PRIMITIVE), &pdu->time, sizeof(pdu->time));
        if (!cp) return NULL;
    } else {
        cp = asn_build_int(cp, out_length, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_INTEGER), &pdu->reqid, sizeof(pdu->reqid));
        if (!cp) return NULL;
        cp = asn_build_int(cp, out_length, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_INTEGER), &pdu->errstat, sizeof(pdu->errstat));
        if (!cp) return NULL;
        cp = asn_build_int(cp, out_length, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_INTEGER), &pdu->errindex, sizeof(pdu->errindex));
        if (!cp) return NULL;
    }
    h1 = cp;
    cp = asn_build_sequence(cp, out_length, (u_char)(ASN_SEQUENCE | ASN_CONSTRUCTOR), 0);
    if (!cp) return NULL;
    h1e = cp;
    for (vp = pdu->variables; vp; vp = vp->next_variable) {
        cp = snmp_build_var_op(cp, vp->name, &vp->name_length, vp->type, vp->val_len, (u_char *)vp->val.string, out_length);
        if (!cp) return NULL;
    }
    {
        size_t l = (size_t)(cp - h1e) + 4;
        asn_build_sequence(h1, &l, (u_char)(ASN_SEQUENCE | ASN_CONSTRUCTOR), (size_t)(cp - h1e));
        l = (size_t)(cp - h0e) + 4;
        asn_build_sequence(h0, &l, (u_char)pdu->command, (size_t)(cp - h0e));
    }
    (void)length;
    return cp;
}

int snmp_pdu_realloc_rbuild(u_char **pkt, size_t *pkt_len, size_t *offset, netsnmp_pdu *pdu)
{
    netsnmp_variable_list *vp;
    size_t start_offset = *offset;
    int rc = 0;
    if (!pdu || !pkt || !pkt_len || !offset) return 0;
    {
        /* as variáveis vão de trás para a frente: monta um vetor com todas */
        int n = count_varbinds(pdu->variables), k = 0;
        netsnmp_variable_list **all = (netsnmp_variable_list **)malloc(sizeof(*all) * (size_t)(n ? n : 1));
        if (!all) return 0;
        for (vp = pdu->variables; vp; vp = vp->next_variable) all[k++] = vp;
        for (k = n - 1; k >= 0; k--) {
            vp = all[k];
            rc = snmp_realloc_rbuild_var_op(pkt, pkt_len, offset, 1, vp->name, &vp->name_length, vp->type, (u_char *)vp->val.string, vp->val_len);
            if (!rc) {
                free(all);
                return 0;
            }
        }
        free(all);
    }
    rc = asn_realloc_rbuild_sequence(pkt, pkt_len, offset, 1, (u_char)(ASN_SEQUENCE | ASN_CONSTRUCTOR), *offset - start_offset);
    if (!rc) return 0;
    if (pdu->command == SNMP_MSG_TRAP) {
        long t;
        rc = asn_realloc_rbuild_unsigned_int(pkt, pkt_len, offset, 1, (u_char)(ASN_TIMETICKS | ASN_PRIMITIVE), &pdu->time, sizeof(pdu->time));
        if (!rc) return 0;
        t = pdu->specific_type;
        rc = asn_realloc_rbuild_int(pkt, pkt_len, offset, 1, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_INTEGER), &t, sizeof(t));
        if (!rc) return 0;
        t = pdu->trap_type;
        rc = asn_realloc_rbuild_int(pkt, pkt_len, offset, 1, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_INTEGER), &t, sizeof(t));
        if (!rc) return 0;
        rc = asn_realloc_rbuild_string(pkt, pkt_len, offset, 1, (u_char)(ASN_IPADDRESS | ASN_PRIMITIVE), pdu->agent_addr, 4);
        if (!rc) return 0;
        rc = asn_realloc_rbuild_objid(pkt, pkt_len, offset, 1, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_OBJECT_ID), pdu->enterprise,
                                      pdu->enterprise_length);
        if (!rc) return 0;
    } else {
        rc = asn_realloc_rbuild_int(pkt, pkt_len, offset, 1, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_INTEGER), &pdu->errindex, sizeof(pdu->errindex));
        if (!rc) return 0;
        rc = asn_realloc_rbuild_int(pkt, pkt_len, offset, 1, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_INTEGER), &pdu->errstat, sizeof(pdu->errstat));
        if (!rc) return 0;
        rc = asn_realloc_rbuild_int(pkt, pkt_len, offset, 1, (u_char)(ASN_UNIVERSAL | ASN_PRIMITIVE | ASN_INTEGER), &pdu->reqid, sizeof(pdu->reqid));
        if (!rc) return 0;
    }
    return asn_realloc_rbuild_sequence(pkt, pkt_len, offset, 1, (u_char)pdu->command, *offset - start_offset);
}

/* lê o valor de uma varbind já separada por snmp_parse_var_op */
static int ns_parse_value(netsnmp_variable_list *vp, u_char *var_val, size_t len)
{
    size_t vlen = len;
    u_char t = vp->type;
    if (t == ASN_OPAQUE && len >= 3 && var_val[0] == ASN_OPAQUE && var_val[1] < 0x80 && var_val[2] == ASN_OPAQUE_TAG1) {
        /* tipos especiais dentro de Opaque */
        u_char inner = var_val[3];
        switch (inner) {
        case ASN_OPAQUE_FLOAT: t = ASN_OPAQUE_FLOAT; break;
        case ASN_OPAQUE_DOUBLE: t = ASN_OPAQUE_DOUBLE; break;
        case ASN_OPAQUE_I64: t = ASN_OPAQUE_I64; break;
        case ASN_OPAQUE_U64: t = ASN_OPAQUE_U64; break;
        case ASN_OPAQUE_COUNTER64: t = ASN_OPAQUE_COUNTER64; break;
        default: break;
        }
    }
    vp->val.string = vp->buf;
    switch (t) {
    case ASN_INTEGER:
        vp->val_len = sizeof(long);
        return asn_parse_int(var_val, &vlen, &vp->type, vp->val.integer, sizeof(long)) ? 0 : -1;
    case ASN_COUNTER: case ASN_GAUGE: case ASN_TIMETICKS: case ASN_UINTEGER:
        vp->val_len = sizeof(u_long);
        return asn_parse_unsigned_int(var_val, &vlen, &vp->type, (u_long *)vp->val.integer, sizeof(u_long)) ? 0 : -1;
    case ASN_COUNTER64: case ASN_OPAQUE_COUNTER64: case ASN_OPAQUE_U64:
        vp->val_len = sizeof(struct counter64);
        return asn_parse_unsigned_int64(var_val, &vlen, &vp->type, vp->val.counter64, sizeof(struct counter64)) ? 0 : -1;
    case ASN_OPAQUE_I64:
        vp->val_len = sizeof(struct counter64);
        return asn_parse_signed_int64(var_val, &vlen, &vp->type, vp->val.counter64, sizeof(struct counter64)) ? 0 : -1;
    case ASN_OPAQUE_FLOAT:
        vp->val_len = sizeof(float);
        return asn_parse_float(var_val, &vlen, &vp->type, vp->val.floatVal, sizeof(float)) ? 0 : -1;
    case ASN_OPAQUE_DOUBLE:
        vp->val_len = sizeof(double);
        return asn_parse_double(var_val, &vlen, &vp->type, vp->val.doubleVal, sizeof(double)) ? 0 : -1;
    case ASN_OCTET_STR: case ASN_IPADDRESS: case ASN_OPAQUE: case ASN_NSAP: {
        u_char *p = var_val;
        size_t hlen = len;
        u_char tt;
        p = asn_parse_header(p, &hlen, &tt);
        if (!p) return -1;
        vp->val_len = hlen;
        if (vp->val_len >= sizeof(vp->buf)) {
            vp->val.string = (u_char *)malloc(vp->val_len + 1);
            if (!vp->val.string) {
                vp->val.string = vp->buf;
                return -1;
            }
        }
        vlen = len;
        if (!asn_parse_string(var_val, &vlen, &vp->type, vp->val.string, &vp->val_len)) return -1;
        if (vp->val_len < sizeof(vp->buf) || vp->val.string != vp->buf) vp->val.string[vp->val_len] = 0;
        return 0;
    }
    case ASN_OBJECT_ID: {
        oid objid[MAX_OID_LEN];
        size_t olen = MAX_OID_LEN;
        if (!asn_parse_objid(var_val, &vlen, &vp->type, objid, &olen)) return -1;
        vp->val_len = olen * sizeof(oid);
        if (vp->val_len > sizeof(vp->buf)) {
            vp->val.objid = (oid *)malloc(vp->val_len);
            if (!vp->val.objid) {
                vp->val.string = vp->buf;
                return -1;
            }
        }
        memmove(vp->val.objid, objid, vp->val_len);
        return 0;
    }
    case SNMP_NOSUCHOBJECT: case SNMP_NOSUCHINSTANCE: case SNMP_ENDOFMIBVIEW: case ASN_NULL:
        vp->val_len = 0;
        vp->val.string = NULL;
        return 0;
    case ASN_BIT_STR:
        vp->val_len = sizeof(vp->buf);
        if (len > sizeof(vp->buf)) {
            vp->val.bitstring = (u_char *)malloc(len);
            if (!vp->val.bitstring) {
                vp->val.string = vp->buf;
                return -1;
            }
            vp->val_len = len;
        }
        return asn_parse_bitstring(var_val, &vlen, &vp->type, vp->val.bitstring, &vp->val_len) ? 0 : -1;
    default:
        snmp_log(LOG_ERR, "bad type returned (%x)\n", vp->type);
        return -1;
    }
}

int snmp_pdu_parse(netsnmp_pdu *pdu, u_char *data, size_t *length)
{
    u_char type, msg_type;
    u_char *var_val;
    size_t len, four;
    netsnmp_variable_list *vp = NULL, *tail = NULL;
    oid objid[MAX_OID_LEN];
    if (!pdu || !data || !length) return -1;
    data = asn_parse_header(data, length, &msg_type);
    if (!data) return -1;
    pdu->command = msg_type;
    pdu->flags &= ~UCD_MSG_FLAG_RESPONSE_PDU;
    switch (pdu->command) {
    case SNMP_MSG_TRAP:
        pdu->enterprise_length = MAX_OID_LEN;
        data = asn_parse_objid(data, length, &type, objid, &pdu->enterprise_length);
        if (!data) return -1;
        pdu->enterprise = (oid *)malloc(pdu->enterprise_length * sizeof(oid));
        if (!pdu->enterprise) return -1;
        memmove(pdu->enterprise, objid, pdu->enterprise_length * sizeof(oid));
        four = 4;
        data = asn_parse_string(data, length, &type, (u_char *)pdu->agent_addr, &four);
        if (!data) return -1;
        data = asn_parse_int(data, length, &type, &pdu->trap_type, sizeof(pdu->trap_type));
        if (!data) return -1;
        data = asn_parse_int(data, length, &type, &pdu->specific_type, sizeof(pdu->specific_type));
        if (!data) return -1;
        data = asn_parse_unsigned_int(data, length, &type, &pdu->time, sizeof(pdu->time));
        if (!data) return -1;
        break;
    case SNMP_MSG_RESPONSE: case SNMP_MSG_REPORT:
        pdu->flags |= UCD_MSG_FLAG_RESPONSE_PDU;
        /* passa para os campos comuns */
    case SNMP_MSG_GET: case SNMP_MSG_GETNEXT: case SNMP_MSG_GETBULK: case SNMP_MSG_TRAP2: case SNMP_MSG_INFORM: case SNMP_MSG_SET:
        data = asn_parse_int(data, length, &type, &pdu->reqid, sizeof(pdu->reqid));
        if (!data) return -1;
        data = asn_parse_int(data, length, &type, &pdu->errstat, sizeof(pdu->errstat));
        if (!data) return -1;
        data = asn_parse_int(data, length, &type, &pdu->errindex, sizeof(pdu->errindex));
        if (!data) return -1;
        break;
    default:
        snmp_log(LOG_ERR, "Bad PDU type received: 0x%.2x\n", pdu->command);
        snmp_increment_statistic(STAT_SNMPINASNPARSEERRS);
        return -1;
    }
    data = asn_parse_sequence(data, length, &type, (u_char)(ASN_SEQUENCE | ASN_CONSTRUCTOR), "varbinds");
    if (!data) return -1;
    while ((int)*length > 0) {
        netsnmp_variable_list *n = (netsnmp_variable_list *)calloc(1, sizeof(*n));
        if (!n) return -1;
        if (tail) tail->next_variable = n;
        else pdu->variables = n;
        tail = vp = n;
        vp->name_length = MAX_OID_LEN;
        data = snmp_parse_var_op(data, objid, &vp->name_length, &vp->type, &len, &var_val, length);
        if (!data) return -1;
        if (snmp_set_var_objid(vp, objid, vp->name_length)) return -1;
        if (ns_parse_value(vp, var_val, len) != 0) return -1;
    }
    return 0;
}
