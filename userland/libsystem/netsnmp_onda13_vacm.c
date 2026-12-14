/*
 * mOS libSystem — libnetsnmp.25: VACM (vacm.h, RFC 3415). Tabelas de grupos, acessos e visões, a busca da
 * visão que cobre um OID (com máscara) e a persistência das tabelas (vacmView, vacmGroup, vacmAccess,
 * vacmAuthAccess). Como no Net-SNMP, os nomes que formam índice de tabela ficam com o tamanho no primeiro
 * byte, e a subárvore da visão com o tamanho no primeiro subidentificador. Escrito a partir das assinaturas
 * do SDK.
 */
#include "netsnmp_onda13.h"

static struct vacm_viewEntry *ns_viewList, *ns_viewScan;
static struct vacm_accessEntry *ns_accessList, *ns_accessScan;
static struct vacm_groupEntry *ns_groupList, *ns_groupScan;

static void ns_setlen(char *dst, const char *src)
{
    size_t l = src ? strlen(src) : 0;
    if (l > VACM_MAX_STRING) l = VACM_MAX_STRING;
    dst[0] = (char)l;
    memcpy(dst + 1, src ? src : "", l);
    dst[1 + l] = 0;
}

/* a máscara tem um bit por subidentificador, do mais alto para o mais baixo; o que falta vale 1 */
static int ns_mask_bit(const u_char *mask, size_t masklen, size_t i)
{
    if (i / 8 >= masklen) return 1;
    return (mask[i / 8] >> (7 - (i % 8))) & 1;
}

static int ns_view_covers(const struct vacm_viewEntry *vp, const oid *name, size_t namelen)
{
    size_t sl = vp->viewSubtreeLen - 1, i;
    if (namelen < sl) return 0;
    for (i = 0; i < sl; i++)
        if (ns_mask_bit(vp->viewMask, vp->viewMaskLen, i) && vp->viewSubtree[i + 1] != name[i]) return 0;
    return 1;
}

struct vacm_viewEntry *netsnmp_view_get(struct vacm_viewEntry *head, const char *viewName, oid *viewSubtree, size_t viewSubtreeLen, int mode)
{
    struct vacm_viewEntry *vp, *best = NULL;
    size_t glen;
    if (!viewName || !viewSubtree) return NULL;
    glen = strlen(viewName);
    if (glen > VACM_MAX_STRING) return NULL;
    for (vp = head; vp; vp = vp->next) {
        if ((size_t)(u_char)vp->viewName[0] != glen || strcmp(vp->viewName + 1, viewName)) continue;
        if (mode == VACM_MODE_IGNORE_MASK) {
            if (vp->viewSubtreeLen == viewSubtreeLen + 1 && !snmp_oid_compare(vp->viewSubtree + 1, viewSubtreeLen, viewSubtree, viewSubtreeLen)) return vp;
            continue;
        }
        if (vp->viewStatus != RS_ACTIVE) continue;
        if (!ns_view_covers(vp, viewSubtree, viewSubtreeLen)) continue;
        /* RFC 3415 5: vale a subárvore mais longa; no empate, a maior lexicograficamente */
        if (!best || vp->viewSubtreeLen > best->viewSubtreeLen ||
            (vp->viewSubtreeLen == best->viewSubtreeLen &&
             snmp_oid_compare(vp->viewSubtree + 1, vp->viewSubtreeLen - 1, best->viewSubtree + 1, best->viewSubtreeLen - 1) > 0))
            best = vp;
    }
    return best;
}

struct vacm_viewEntry *vacm_getViewEntry(const char *viewName, oid *viewSubtree, size_t viewSubtreeLen, int mode)
{
    return netsnmp_view_get(ns_viewList, viewName, viewSubtree, viewSubtreeLen, mode);
}

int vacm_checkSubtree(const char *viewName, oid *viewSubtree, size_t viewSubtreeLen)
{
    struct vacm_viewEntry *vp, *cover;
    int base;
    size_t glen;
    if (!viewName) return VACM_NOTINVIEW;
    glen = strlen(viewName);
    cover = netsnmp_view_get(ns_viewList, viewName, viewSubtree, viewSubtreeLen, VACM_MODE_FIND);
    base = cover ? cover->viewType : SNMP_VIEW_EXCLUDED;
    /* uma visão mais funda com outro tipo deixa a subárvore mista */
    for (vp = ns_viewList; vp; vp = vp->next) {
        size_t i, sl;
        int match = 1;
        if (vp->viewStatus != RS_ACTIVE || (size_t)(u_char)vp->viewName[0] != glen || strcmp(vp->viewName + 1, viewName)) continue;
        sl = vp->viewSubtreeLen - 1;
        if (sl <= viewSubtreeLen) continue;
        for (i = 0; i < viewSubtreeLen; i++)
            if (ns_mask_bit(vp->viewMask, vp->viewMaskLen, i) && vp->viewSubtree[i + 1] != viewSubtree[i]) {
                match = 0;
                break;
            }
        if (match && vp->viewType != base) return VACM_SUBTREE_UNKNOWN;
    }
    return base == SNMP_VIEW_INCLUDED ? VACM_SUCCESS : VACM_NOTINVIEW;
}

static int ns_view_cmp(const struct vacm_viewEntry *a, const struct vacm_viewEntry *b)
{
    size_t la = (u_char)a->viewName[0], lb = (u_char)b->viewName[0];
    int c;
    if (la != lb) return la < lb ? -1 : 1;
    c = memcmp(a->viewName + 1, b->viewName + 1, la);
    if (c) return c;
    return snmp_oid_compare(a->viewSubtree, a->viewSubtreeLen, b->viewSubtree, b->viewSubtreeLen);
}

struct vacm_viewEntry *vacm_createViewEntry(const char *viewName, oid *viewSubtree, size_t viewSubtreeLen)
{
    struct vacm_viewEntry *vp, *lp, *op = NULL;
    if (!viewName || strlen(viewName) > VACM_MAX_STRING || viewSubtreeLen + 1 > MAX_OID_LEN) return NULL;
    vp = (struct vacm_viewEntry *)calloc(1, sizeof(*vp));
    if (!vp) return NULL;
    vp->reserved = (struct vacm_viewEntry *)calloc(1, sizeof(*vp));
    if (!vp->reserved) {
        free(vp);
        return NULL;
    }
    ns_setlen(vp->viewName, viewName);
    vp->viewSubtree[0] = viewSubtreeLen;
    if (viewSubtreeLen) memcpy(&vp->viewSubtree[1], viewSubtree, viewSubtreeLen * sizeof(oid));
    vp->viewSubtreeLen = viewSubtreeLen + 1;
    for (lp = ns_viewList; lp && ns_view_cmp(lp, vp) < 0; lp = lp->next) op = lp;
    vp->next = lp;
    if (op) op->next = vp;
    else ns_viewList = vp;
    return vp;
}

void vacm_destroyViewEntry(const char *viewName, oid *viewSubtree, size_t viewSubtreeLen)
{
    struct vacm_viewEntry *vp, *lp = NULL;
    size_t glen = viewName ? strlen(viewName) : 0;
    for (vp = ns_viewList; vp; lp = vp, vp = vp->next)
        if ((size_t)(u_char)vp->viewName[0] == glen && !strcmp(vp->viewName + 1, viewName ? viewName : "") && vp->viewSubtreeLen == viewSubtreeLen + 1 &&
            !snmp_oid_compare(vp->viewSubtree + 1, viewSubtreeLen, viewSubtree, viewSubtreeLen)) {
            if (lp) lp->next = vp->next;
            else ns_viewList = vp->next;
            if (ns_viewScan == vp) ns_viewScan = vp->next;
            free(vp->reserved);
            free(vp);
            return;
        }
}

void vacm_destroyAllViewEntries(void)
{
    while (ns_viewList) {
        struct vacm_viewEntry *n = ns_viewList->next;
        free(ns_viewList->reserved);
        free(ns_viewList);
        ns_viewList = n;
    }
    ns_viewScan = NULL;
}

void vacm_scanViewInit(void) { ns_viewScan = ns_viewList; }

struct vacm_viewEntry *vacm_scanViewNext(void)
{
    struct vacm_viewEntry *r = ns_viewScan;
    if (ns_viewScan) ns_viewScan = ns_viewScan->next;
    return r;
}

/* ------------------------------------------------------------------ grupos */
struct vacm_groupEntry *vacm_getGroupEntry(int securityModel, const char *securityName)
{
    struct vacm_groupEntry *g;
    size_t glen;
    if (!securityName) return NULL;
    glen = strlen(securityName);
    if (glen > VACM_MAX_STRING) return NULL;
    for (g = ns_groupList; g; g = g->next)
        if (g->securityModel == securityModel && (size_t)(u_char)g->securityName[0] == glen && !strcmp(g->securityName + 1, securityName)) return g;
    return NULL;
}

struct vacm_groupEntry *vacm_createGroupEntry(int securityModel, const char *securityName)
{
    struct vacm_groupEntry *g, *lp, *op = NULL;
    if (!securityName || strlen(securityName) > VACM_MAX_STRING) return NULL;
    g = (struct vacm_groupEntry *)calloc(1, sizeof(*g));
    if (!g) return NULL;
    g->reserved = (struct vacm_groupEntry *)calloc(1, sizeof(*g));
    if (!g->reserved) {
        free(g);
        return NULL;
    }
    g->securityModel = securityModel;
    ns_setlen(g->securityName, securityName);
    for (lp = ns_groupList; lp; op = lp, lp = lp->next) {
        if (lp->securityModel > securityModel) break;
        if (lp->securityModel == securityModel && memcmp(lp->securityName, g->securityName, (size_t)(u_char)g->securityName[0] + 1) > 0) break;
    }
    g->next = lp;
    if (op) op->next = g;
    else ns_groupList = g;
    return g;
}

void vacm_destroyGroupEntry(int securityModel, const char *securityName)
{
    struct vacm_groupEntry *g, *lp = NULL;
    size_t glen = securityName ? strlen(securityName) : 0;
    for (g = ns_groupList; g; lp = g, g = g->next)
        if (g->securityModel == securityModel && (size_t)(u_char)g->securityName[0] == glen && !strcmp(g->securityName + 1, securityName ? securityName : "")) {
            if (lp) lp->next = g->next;
            else ns_groupList = g->next;
            if (ns_groupScan == g) ns_groupScan = g->next;
            free(g->reserved);
            free(g);
            return;
        }
}

void vacm_destroyAllGroupEntries(void)
{
    while (ns_groupList) {
        struct vacm_groupEntry *n = ns_groupList->next;
        free(ns_groupList->reserved);
        free(ns_groupList);
        ns_groupList = n;
    }
    ns_groupScan = NULL;
}

void vacm_scanGroupInit(void) { ns_groupScan = ns_groupList; }

struct vacm_groupEntry *vacm_scanGroupNext(void)
{
    struct vacm_groupEntry *r = ns_groupScan;
    if (ns_groupScan) ns_groupScan = ns_groupScan->next;
    return r;
}

/* ------------------------------------------------------------------ acessos */
struct vacm_accessEntry *vacm_getAccessEntry(const char *groupName, const char *contextPrefix, int securityModel, int securityLevel)
{
    struct vacm_accessEntry *a, *best = NULL;
    size_t glen, clen;
    if (!groupName || !contextPrefix) return NULL;
    glen = strlen(groupName);
    clen = strlen(contextPrefix);
    if (glen > VACM_MAX_STRING || clen > VACM_MAX_STRING) return NULL;
    for (a = ns_accessList; a; a = a->next) {
        size_t plen = (u_char)a->contextPrefix[0];
        if ((size_t)(u_char)a->groupName[0] != glen || strcmp(a->groupName + 1, groupName)) continue;
        if (a->securityModel != securityModel && a->securityModel != SNMP_SEC_MODEL_ANY) continue;
        if (a->securityLevel > securityLevel) continue;
        if (a->contextMatch == CONTEXT_MATCH_EXACT) {
            if (plen != clen || strcmp(a->contextPrefix + 1, contextPrefix)) continue;
        } else if (plen > clen || strncmp(a->contextPrefix + 1, contextPrefix, plen)) {
            continue;
        }
        /* RFC 3415 4: prefere modelo exato, contexto exato, prefixo mais longo, nível mais alto */
        if (!best) {
            best = a;
            continue;
        }
        if ((a->securityModel == securityModel) != (best->securityModel == securityModel)) {
            if (a->securityModel == securityModel) best = a;
            continue;
        }
        if ((a->contextMatch == CONTEXT_MATCH_EXACT) != (best->contextMatch == CONTEXT_MATCH_EXACT)) {
            if (a->contextMatch == CONTEXT_MATCH_EXACT) best = a;
            continue;
        }
        if (plen != (size_t)(u_char)best->contextPrefix[0]) {
            if (plen > (size_t)(u_char)best->contextPrefix[0]) best = a;
            continue;
        }
        if (a->securityLevel > best->securityLevel) best = a;
    }
    return best;
}

struct vacm_accessEntry *vacm_createAccessEntry(const char *groupName, const char *contextPrefix, int securityModel, int securityLevel)
{
    struct vacm_accessEntry *a, *lp, *op = NULL;
    if (!groupName || !contextPrefix || strlen(groupName) > VACM_MAX_STRING || strlen(contextPrefix) > VACM_MAX_STRING) return NULL;
    a = (struct vacm_accessEntry *)calloc(1, sizeof(*a));
    if (!a) return NULL;
    a->reserved = (struct vacm_accessEntry *)calloc(1, sizeof(*a));
    if (!a->reserved) {
        free(a);
        return NULL;
    }
    a->securityModel = securityModel;
    a->securityLevel = securityLevel;
    ns_setlen(a->groupName, groupName);
    ns_setlen(a->contextPrefix, contextPrefix);
    for (lp = ns_accessList; lp; op = lp, lp = lp->next) {
        int c = memcmp(lp->groupName, a->groupName, (size_t)(u_char)a->groupName[0] + 1);
        if (c > 0) break;
        if (c == 0) {
            c = memcmp(lp->contextPrefix, a->contextPrefix, (size_t)(u_char)a->contextPrefix[0] + 1);
            if (c > 0) break;
            if (c == 0 && (lp->securityModel > securityModel || (lp->securityModel == securityModel && lp->securityLevel > securityLevel))) break;
        }
    }
    a->next = lp;
    if (op) op->next = a;
    else ns_accessList = a;
    return a;
}

void vacm_destroyAccessEntry(const char *groupName, const char *contextPrefix, int securityModel, int securityLevel)
{
    struct vacm_accessEntry *a, *lp = NULL;
    for (a = ns_accessList; a; lp = a, a = a->next)
        if (a->securityModel == securityModel && a->securityLevel == securityLevel && !strcmp(a->groupName + 1, groupName ? groupName : "") &&
            !strcmp(a->contextPrefix + 1, contextPrefix ? contextPrefix : "")) {
            if (lp) lp->next = a->next;
            else ns_accessList = a->next;
            if (ns_accessScan == a) ns_accessScan = a->next;
            free(a->reserved);
            free(a);
            return;
        }
}

void vacm_destroyAllAccessEntries(void)
{
    while (ns_accessList) {
        struct vacm_accessEntry *n = ns_accessList->next;
        free(ns_accessList->reserved);
        free(ns_accessList);
        ns_accessList = n;
    }
    ns_accessScan = NULL;
}

void vacm_scanAccessInit(void) { ns_accessScan = ns_accessList; }

struct vacm_accessEntry *vacm_scanAccessNext(void)
{
    struct vacm_accessEntry *r = ns_accessScan;
    if (ns_accessScan) ns_accessScan = ns_accessScan->next;
    return r;
}

int vacm_is_configured(void) { return ns_viewList || ns_groupList || ns_accessList ? 1 : 0; }

/* ------------------------------------------------------------------ persistência */
static char *ns_save_name(char *cp, const char *lenprefixed)
{
    return read_config_save_octet_string(cp, (u_char *)lenprefixed + 1, (size_t)(u_char)lenprefixed[0]);
}

void vacm_save_view(struct vacm_viewEntry *view, const char *token, const char *type)
{
    char line[4096], *cp;
    if (!view) return;
    snprintf(line, sizeof(line), "%s%s %d %d %d ", token, "View", view->viewStatus, view->viewStorageType, view->viewType);
    cp = line + strlen(line);
    cp = ns_save_name(cp, view->viewName);
    *cp++ = ' ';
    cp = read_config_save_objid(cp, view->viewSubtree + 1, view->viewSubtreeLen - 1);
    *cp++ = ' ';
    cp = read_config_save_octet_string(cp, view->viewMask, view->viewMaskLen);
    *cp = 0;
    read_config_store(type, line);
}

void vacm_save_group(struct vacm_groupEntry *group_entry, const char *token, const char *type)
{
    char line[4096], *cp;
    if (!group_entry) return;
    snprintf(line, sizeof(line), "%s%s %d %d %d ", token, "Group", group_entry->status, group_entry->storageType, group_entry->securityModel);
    cp = line + strlen(line);
    cp = ns_save_name(cp, group_entry->securityName);
    *cp++ = ' ';
    cp = read_config_save_octet_string(cp, (u_char *)group_entry->groupName, strlen(group_entry->groupName));
    *cp = 0;
    read_config_store(type, line);
}

void vacm_save_access(struct vacm_accessEntry *access_entry, const char *token, const char *type)
{
    char line[4096], *cp;
    int i;
    if (!access_entry) return;
    snprintf(line, sizeof(line), "%s%s %d %d %d %d %d ", token, "Access", access_entry->status, access_entry->storageType, access_entry->securityModel,
             access_entry->securityLevel, access_entry->contextMatch);
    cp = line + strlen(line);
    cp = ns_save_name(cp, access_entry->groupName);
    *cp++ = ' ';
    cp = ns_save_name(cp, access_entry->contextPrefix);
    for (i = VACM_VIEW_READ; i <= VACM_VIEW_NOTIFY; i++) {
        *cp++ = ' ';
        cp = read_config_save_octet_string(cp, (u_char *)access_entry->views[i], strlen(access_entry->views[i]));
    }
    *cp = 0;
    read_config_store(type, line);
}

void vacm_save_auth_access(struct vacm_accessEntry *access_entry, const char *token, const char *type, int authtype)
{
    char line[4096], *cp;
    if (!access_entry || authtype < 0 || authtype >= VACM_MAX_VIEWS) return;
    snprintf(line, sizeof(line), "%s%s %d %d %d %d %d ", token, "AuthAccess", access_entry->status, access_entry->storageType, access_entry->securityModel,
             access_entry->securityLevel, access_entry->contextMatch);
    cp = line + strlen(line);
    cp = ns_save_name(cp, access_entry->groupName);
    *cp++ = ' ';
    cp = ns_save_name(cp, access_entry->contextPrefix);
    snprintf(cp, sizeof(line) - (size_t)(cp - line), " %d ", authtype);
    cp += strlen(cp);
    cp = read_config_save_octet_string(cp, (u_char *)access_entry->views[authtype], strlen(access_entry->views[authtype]));
    *cp = 0;
    read_config_store(type, line);
}

void vacm_save(const char *token, const char *type)
{
    struct vacm_viewEntry *v;
    struct vacm_accessEntry *a;
    struct vacm_groupEntry *g;
    int i;
    for (v = ns_viewList; v; v = v->next)
        if (v->viewStorageType == ST_NONVOLATILE) vacm_save_view(v, token, type);
    read_config_store(type, "\n");
    for (a = ns_accessList; a; a = a->next)
        if (a->storageType == ST_NONVOLATILE) {
            vacm_save_access(a, token, type);
            for (i = VACM_VIEW_NOTIFY + 1; i < VACM_MAX_VIEWS; i++)
                if (a->views[i][0]) vacm_save_auth_access(a, token, type, i);
        }
    read_config_store(type, "\n");
    for (g = ns_groupList; g; g = g->next)
        if (g->storageType == ST_NONVOLATILE) vacm_save_group(g, token, type);
}

int store_vacm(int majorID, int minorID, void *serverarg, void *clientarg)
{
    const char *appname = (const char *)clientarg;
    (void)majorID;
    (void)minorID;
    (void)serverarg;
    if (!appname) appname = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_APPTYPE);
    vacm_save("vacm", appname);
    return SNMPERR_SUCCESS;
}

static char *ns_read_int(char *cp, int *v)
{
    if (!cp) return NULL;
    *v = atoi(cp);
    return skip_token(cp);
}

static char *ns_read_str(char *cp, char *dst, size_t cap)
{
    u_char *b = NULL;
    size_t l = 0;
    if (!cp) return NULL;
    cp = read_config_read_octet_string(cp, &b, &l);
    if (l >= cap) l = cap - 1;
    if (b) memcpy(dst, b, l);
    dst[l] = 0;
    free(b);
    return cp;
}

void vacm_parse_config_view(const char *token, const char *line)
{
    char *cp = (char *)line, name[VACMSTRINGLEN];
    int status, storage, vtype;
    oid *sub = NULL;
    size_t sublen = 0;
    u_char *mask = NULL;
    size_t masklen = 0;
    struct vacm_viewEntry *vp;
    (void)token;
    cp = ns_read_int(cp, &status);
    cp = ns_read_int(cp, &storage);
    cp = ns_read_int(cp, &vtype);
    cp = ns_read_str(cp, name, sizeof(name));
    if (!cp) return;
    cp = read_config_read_objid(cp, &sub, &sublen);
    if (cp) read_config_read_octet_string(cp, &mask, &masklen);
    vp = vacm_createViewEntry(name, sub, sublen);
    free(sub);
    if (!vp) {
        free(mask);
        return;
    }
    vp->viewStatus = status;
    vp->viewStorageType = storage;
    vp->viewType = vtype;
    if (masklen > sizeof(vp->viewMask)) masklen = sizeof(vp->viewMask);
    if (mask) memcpy(vp->viewMask, mask, masklen);
    vp->viewMaskLen = masklen;
    free(mask);
}

void vacm_parse_config_group(const char *token, const char *line)
{
    char *cp = (char *)line, sec[VACMSTRINGLEN], grp[VACMSTRINGLEN];
    int status, storage, model;
    struct vacm_groupEntry *g;
    (void)token;
    cp = ns_read_int(cp, &status);
    cp = ns_read_int(cp, &storage);
    cp = ns_read_int(cp, &model);
    cp = ns_read_str(cp, sec, sizeof(sec));
    if (!cp) return;
    ns_read_str(cp, grp, sizeof(grp));
    g = vacm_createGroupEntry(model, sec);
    if (!g) return;
    snprintf(g->groupName, sizeof(g->groupName), "%s", grp);
    g->status = status;
    g->storageType = storage;
}

static struct vacm_accessEntry *ns_parse_access_head(char **cpp)
{
    char *cp = *cpp, grp[VACMSTRINGLEN], ctx[VACMSTRINGLEN];
    int status, storage, model, level, match;
    struct vacm_accessEntry *a;
    cp = ns_read_int(cp, &status);
    cp = ns_read_int(cp, &storage);
    cp = ns_read_int(cp, &model);
    cp = ns_read_int(cp, &level);
    cp = ns_read_int(cp, &match);
    cp = ns_read_str(cp, grp, sizeof(grp));
    cp = ns_read_str(cp, ctx, sizeof(ctx));
    if (!cp && !grp[0]) return NULL;
    a = vacm_getAccessEntry(grp, ctx, model, level);
    if (!a || a->securityModel != model || a->securityLevel != level || strcmp(a->contextPrefix + 1, ctx) || strcmp(a->groupName + 1, grp))
        a = vacm_createAccessEntry(grp, ctx, model, level);
    if (!a) return NULL;
    a->status = status;
    a->storageType = storage;
    a->contextMatch = match;
    *cpp = cp;
    return a;
}

void vacm_parse_config_access(const char *token, const char *line)
{
    char *cp = (char *)line;
    int i;
    struct vacm_accessEntry *a;
    (void)token;
    a = ns_parse_access_head(&cp);
    if (!a) return;
    for (i = VACM_VIEW_READ; i <= VACM_VIEW_NOTIFY && cp; i++) cp = ns_read_str(cp, a->views[i], sizeof(a->views[i]));
}

void vacm_parse_config_auth_access(const char *token, const char *line)
{
    char *cp = (char *)line;
    int authtype = -1;
    struct vacm_accessEntry *a;
    (void)token;
    a = ns_parse_access_head(&cp);
    if (!a || !cp) return;
    cp = ns_read_int(cp, &authtype);
    if (authtype < 0 || authtype >= VACM_MAX_VIEWS || !cp) return;
    ns_read_str(cp, a->views[authtype], sizeof(a->views[authtype]));
}

void init_vacm(void)
{
    const char *app = netsnmp_ds_get_string(NETSNMP_DS_LIBRARY_ID, NETSNMP_DS_LIB_APPTYPE);
    snmp_register_callback(SNMP_CALLBACK_LIBRARY, SNMP_CALLBACK_STORE_DATA, store_vacm, (void *)app);
    register_app_config_handler("vacmView", (void (*)(const char *, char *))vacm_parse_config_view, NULL, NULL);
    register_app_config_handler("vacmGroup", (void (*)(const char *, char *))vacm_parse_config_group, NULL, NULL);
    register_app_config_handler("vacmAccess", (void (*)(const char *, char *))vacm_parse_config_access, NULL, NULL);
    register_app_config_handler("vacmAuthAccess", (void (*)(const char *, char *))vacm_parse_config_auth_access, NULL, NULL);
}
