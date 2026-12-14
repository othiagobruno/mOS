/* Contacts: grupos (CNGroup, CNMutableGroup e os predicados de CNGroup+Predicates.h), CNContactProperty,
 * CNFetchRequest/CNFetchResult e o histórico de mudanças (CNChangeHistoryFetchRequest e os eventos).
 * Os contatos continuam em cn_store.c; os grupos e os membros ficam ao lado, em groups.moscn (texto, MOSCNG1).
 * A autorização é a da agenda (kTCCServiceAddressBook): sem ela, CNErrorCodeAuthorizationDenied.
 * Histórico: o mOS não guarda o diário de transações. Um token igual ao estado atual não tem eventos; um token
 * diferente, ou nenhum, recebe o que o Contacts manda quando o histórico não cobre o token: um
 * CNChangeHistoryDropEverythingEvent e depois a agenda inteira como inclusões. */
#include "libc.h"
#include "foundation.h"
#include "cn_store.h"

id objc_retain(id o);
void objc_release(id o);
id objc_autorelease(id o);
char *fgets(char *s, int n, void *f);
int rename(const char *a, const char *b);
extern char _NSConcreteGlobalBlock[];

extern cx_class_t CNContactStore_c __asm__("OBJC_CLASS_$_CNContactStore");
extern cx_class_t CNSaveRequest_c __asm__("OBJC_CLASS_$_CNSaveRequest");

#define CNCLS(N) cx_class_t N##_c __asm__("OBJC_CLASS_$_" #N); cx_class_t N##_m __asm__("OBJC_METACLASS_$_" #N)
CNCLS(CNFetchRequest);
CNCLS(CNFetchResult);
CNCLS(CNGroup);
CNCLS(CNMutableGroup);
CNCLS(CNContactProperty);
CNCLS(CNChangeHistoryFetchRequest);
CNCLS(CNChangeHistoryEvent);
CNCLS(CNChangeHistoryDropEverythingEvent);
CNCLS(CNChangeHistoryAddContactEvent);
CNCLS(CNChangeHistoryUpdateContactEvent);
CNCLS(CNChangeHistoryDeleteContactEvent);
CNCLS(CNChangeHistoryAddGroupEvent);
CNCLS(CNChangeHistoryUpdateGroupEvent);
CNCLS(CNChangeHistoryDeleteGroupEvent);
CNCLS(CNChangeHistoryAddMemberToGroupEvent);
CNCLS(CNChangeHistoryRemoveMemberFromGroupEvent);
CNCLS(CNChangeHistoryAddSubgroupToGroupEvent);
CNCLS(CNChangeHistoryRemoveSubgroupFromGroupEvent);
/* predicado de grupo (privado, como os do Contacts da Apple): os de CNGroup+Predicates.h */
static cx_class_t cng_pred_c, cng_pred_m;

enum {
    CNE_AUTH = 100, CNE_NOT_EXIST = 200, CNE_EXISTS = 201, CNE_CYCLE = 202, CNE_PARENT = 204,
    CNE_PREDICATE = 400
};
enum { G_ID = 64, G_NAME = 128, G_MAX = 128, M_MAX = 1024 };

/* ================================================================ armazenamento dos grupos */
typedef struct { char id[G_ID]; char name[G_NAME]; char parent[G_ID]; } cng_rec_t;
typedef struct { char gid[G_ID]; char cid[40]; } cng_mem_t;
static cng_rec_t g_grp[G_MAX];
static int g_ngrp;
static cng_mem_t g_mem[M_MAX];
static int g_nmem;

static void cpy(char *d, int cap, const char *s) {
    int i = 0;
    if (!s) s = "";
    for (; i < cap - 1 && s[i]; i++) d[i] = (s[i] == '\t' || s[i] == '\n' || s[i] == '\r') ? ' ' : s[i];
    d[i] = 0;
}
static int same(const char *a, const char *b) { return strcmp(a ? a : "", b ? b : "") == 0; }

static void grp_dir(char *out, int cap) {
    const char *home = getenv("HOME");
    if (!home || !home[0]) home = "/Users/Visitante";
    snprintf(out, (size_t)cap, "%s/Library/Application Support/com.mos.contacts", home);
}
static void grp_path(char *out, int cap) {
    char d[400];
    grp_dir(d, (int)sizeof d);
    snprintf(out, (size_t)cap, "%s/groups.moscn", d);
}
static void field(char **p, char *out, int cap) {
    char *s = *p;
    int i = 0;
    while (*s && *s != '\t' && *s != '\n' && *s != '\r') { if (i < cap - 1) out[i++] = *s; s++; }
    out[i] = 0;
    if (*s == '\t') s++;
    *p = s;
}
static void grp_load(void) {
    char path[512], line[512];
    void *f;
    g_ngrp = g_nmem = 0;
    grp_path(path, (int)sizeof path);
    f = fopen(path, "r");
    if (!f) return;
    if (!fgets(line, (int)sizeof line, f) || strncmp(line, "MOSCNG1", 7) != 0) { fclose(f); return; }
    while (fgets(line, (int)sizeof line, f)) {
        char *p = line + 2;
        if (line[0] == 'G' && line[1] == '\t' && g_ngrp < G_MAX) {
            cng_rec_t *g = &g_grp[g_ngrp++];
            field(&p, g->id, G_ID); field(&p, g->name, G_NAME); field(&p, g->parent, G_ID);
        } else if (line[0] == 'M' && line[1] == '\t' && g_nmem < M_MAX) {
            cng_mem_t *m = &g_mem[g_nmem++];
            field(&p, m->gid, G_ID); field(&p, m->cid, 40);
        }
    }
    fclose(f);
}
static int grp_save(void) {
    char dir[400], path[512], tmp[520], sub[400];
    void *f;
    int i, ok = 1;
    grp_dir(dir, (int)sizeof dir);
    for (i = 1; dir[i]; i++) {                                   /* cria os diretórios que faltarem */
        if (dir[i] != '/') continue;
        memcpy(sub, dir, (size_t)i); sub[i] = 0;
        mkdir(sub, 0755);
    }
    mkdir(dir, 0755);
    grp_path(path, (int)sizeof path);
    snprintf(tmp, sizeof tmp, "%s.tmp", path);
    f = fopen(tmp, "w");
    if (!f) return 0;
    if (fwrite("MOSCNG1\n", 1, 8, f) != 8) ok = 0;
    for (i = 0; ok && i < g_ngrp; i++) {
        char ln[400];
        int n = snprintf(ln, sizeof ln, "G\t%s\t%s\t%s\n", g_grp[i].id, g_grp[i].name, g_grp[i].parent);
        if (n < 0 || fwrite(ln, 1, (size_t)n, f) != (size_t)n) ok = 0;
    }
    for (i = 0; ok && i < g_nmem; i++) {
        char ln[200];
        int n = snprintf(ln, sizeof ln, "M\t%s\t%s\n", g_mem[i].gid, g_mem[i].cid);
        if (n < 0 || fwrite(ln, 1, (size_t)n, f) != (size_t)n) ok = 0;
    }
    if (fclose(f) != 0) ok = 0;
    if (!ok) { unlink(tmp); return 0; }
    return rename(tmp, path) == 0;
}
static int grp_find(const char *id) {
    int i;
    for (i = 0; i < g_ngrp; i++) if (same(g_grp[i].id, id)) return i;
    return -1;
}
static int mem_find(const char *gid, const char *cid) {
    int i;
    for (i = 0; i < g_nmem; i++) if (same(g_mem[i].gid, gid) && same(g_mem[i].cid, cid)) return i;
    return -1;
}
static int authorized(void) { return cx_cn_auth() == CX_CN_AUTHORIZED; }

static id cn_err(long code) {
    return MSG(id, (id)cx_class_named("NSError"), "errorWithDomain:code:userInfo:", cx_str("CNErrorDomain"), code, (id)0);
}
static void set_err(id *error, long code) { if (error) *error = cn_err(code); }

/* ================================================================ objetos: dados logo depois do NSObject */
static u32 g_base;                                               /* tamanho de instância do NSObject */
static void *ext(id o) { return (unsigned char *)o + g_base; }

typedef struct { char id[G_ID]; char name[G_NAME]; char parent[G_ID]; } cng_obj_t;
typedef struct { id a, b, c; } cn_ids_t;                         /* eventos, CNFetchResult, CNContactProperty (a..c) */
typedef struct { id a, b, c, d, e; } cn_prop_t;
typedef struct { id token, keys, authors; BOOL unify, mut, groups; } cn_hreq_t;

static id new_uuid_id(char *out, int cap) {
    id u = MSG0(id, MSG0(id, (id)cx_class_named("NSUUID"), "UUID"), "UUIDString");
    snprintf(out, (size_t)cap, "%s:ABGroup", cx_cstr(u));
    return u;
}
static id group_make(cx_class_t *cls, const cng_rec_t *r) {
    id o = cx_alloc_instance(cls);
    cng_obj_t *g = ext(o);
    cpy(g->id, G_ID, r->id); cpy(g->name, G_NAME, r->name); cpy(g->parent, G_ID, r->parent);
    return o;
}

/* ---------------------------------------------------------------- CNGroup / CNMutableGroup */
static id g_init(id self, SEL c) {
    cng_obj_t *g = ext(self);
    (void)c;
    if (!g->id[0]) new_uuid_id(g->id, G_ID);
    return self;
}
static id g_ident(id self, SEL c) { (void)c; return objc_autorelease(cx_str(((cng_obj_t *)ext(self))->id)); }
static id g_name(id self, SEL c) { (void)c; return objc_autorelease(cx_str(((cng_obj_t *)ext(self))->name)); }
static void g_set_name(id self, SEL c, id v) { (void)c; cpy(((cng_obj_t *)ext(self))->name, G_NAME, v ? cx_cstr(v) : ""); }
static id g_copy_as(id self, cx_class_t *cls) {
    cng_obj_t *g = ext(self);
    cng_rec_t r;
    cpy(r.id, G_ID, g->id); cpy(r.name, G_NAME, g->name); cpy(r.parent, G_ID, g->parent);
    return group_make(cls, &r);
}
static id g_copy(id self, SEL c, void *zone) { (void)c; (void)zone; return g_copy_as(self, &CNGroup_c); }
static id g_mcopy(id self, SEL c, void *zone) { (void)c; (void)zone; return g_copy_as(self, &CNMutableGroup_c); }
static BOOL g_equal(id self, SEL c, id o) {
    (void)c;
    if (o == self) return YES;
    if (!o || !cx_is_subclass(object_getClass(o), &CNGroup_c)) return NO;
    return same(((cng_obj_t *)ext(self))->id, ((cng_obj_t *)ext(o))->id)
        && same(((cng_obj_t *)ext(self))->name, ((cng_obj_t *)ext(o))->name);
}
static u64 g_hash(id self, SEL c) {
    const char *s = ((cng_obj_t *)ext(self))->id;
    u64 h = 1469598103934665603ull;
    (void)c;
    for (; *s; s++) { h ^= (unsigned char)*s; h *= 1099511628211ull; }
    return h;
}
static id g_desc(id self, SEL c) {
    char buf[300];
    cng_obj_t *g = ext(self);
    (void)c;
    snprintf(buf, sizeof buf, "<%s: %p: identifier=%s, name=%s>", cx_class_name(object_getClass(self)), (void *)self, g->id, g->name);
    return objc_autorelease(cx_str(buf));
}
static BOOL yes_class(id cls, SEL c) { (void)cls; (void)c; return YES; }
static void g_encode(id self, SEL c, id coder) {
    cng_obj_t *g = ext(self);
    (void)c;
    MSG(void, coder, "encodeObject:forKey:", cx_str(g->id), cx_str("identifier"));
    MSG(void, coder, "encodeObject:forKey:", cx_str(g->name), cx_str("name"));
    MSG(void, coder, "encodeObject:forKey:", cx_str(g->parent), cx_str("parentGroupIdentifier"));
}
static id g_decode(id self, SEL c, id coder) {
    cng_obj_t *g = ext(self);
    id v;
    (void)c;
    v = MSG(id, coder, "decodeObjectForKey:", cx_str("identifier"));
    cpy(g->id, G_ID, v ? cx_cstr(v) : "");
    v = MSG(id, coder, "decodeObjectForKey:", cx_str("name"));
    cpy(g->name, G_NAME, v ? cx_cstr(v) : "");
    v = MSG(id, coder, "decodeObjectForKey:", cx_str("parentGroupIdentifier"));
    cpy(g->parent, G_ID, v ? cx_cstr(v) : "");
    if (!g->id[0]) new_uuid_id(g->id, G_ID);
    return self;
}

/* ---------------------------------------------------------------- predicados de CNGroup+Predicates.h */
enum { P_IDS = 1, P_SUB = 2, P_CONTAINER = 3 };
typedef struct { int kind; id arg; } cng_pred_t;
static u32 g_pred_base;
static cng_pred_t *pred_of(id o) { return (cng_pred_t *)((unsigned char *)o + g_pred_base); }
static id pred_make(int kind, id arg) {
    id o = cx_alloc_instance(&cng_pred_c);
    cng_pred_t *p = pred_of(o);
    p->kind = kind;
    p->arg = arg ? MSG0(id, arg, "copy") : 0;
    return objc_autorelease(o);
}
static id pred_ids(id cls, SEL c, id ids) { (void)cls; (void)c; return pred_make(P_IDS, ids); }
static id pred_sub(id cls, SEL c, id parent) { (void)cls; (void)c; return pred_make(P_SUB, parent); }
static id pred_cont(id cls, SEL c, id cont) { (void)cls; (void)c; return pred_make(P_CONTAINER, cont); }
static int pred_match_rec(cng_pred_t *p, const cng_rec_t *r) {
    if (p->kind == P_SUB) return p->arg && same(r->parent, cx_cstr(p->arg));
    if (p->kind == P_CONTAINER) return p->arg && same(cx_cn_container_id(), cx_cstr(p->arg));
    if (p->kind == P_IDS && p->arg) {
        u64 i, n = MSG0(u64, p->arg, "count");
        for (i = 0; i < n; i++) {
            id s = MSG(id, p->arg, "objectAtIndex:", i);
            if (s && same(r->id, cx_cstr(s))) return 1;
        }
    }
    return 0;
}
static BOOL pred_eval(id self, SEL c, id obj) {
    cng_rec_t r;
    cng_obj_t *g;
    (void)c;
    if (!obj || !cx_is_subclass(object_getClass(obj), &CNGroup_c)) return NO;
    g = ext(obj);
    cpy(r.id, G_ID, g->id); cpy(r.name, G_NAME, g->name); cpy(r.parent, G_ID, g->parent);
    return pred_match_rec(pred_of(self), &r) ? YES : NO;
}
static id pred_format(id self, SEL c) {
    cng_pred_t *p = pred_of(self);
    char buf[200];
    (void)c;
    if (p->kind == P_IDS) return MSG(id, (id)cx_class_named("NSString"), "stringWithFormat:", cx_str("identifier IN %@"), p->arg);
    snprintf(buf, sizeof buf, p->kind == P_SUB ? "parentGroupIdentifier == \"%s\"" : "containerIdentifier == \"%s\"",
             p->arg ? cx_cstr(p->arg) : "");
    return objc_autorelease(cx_str(buf));
}
static id pred_copy(id self, SEL c, void *zone) { (void)c; (void)zone; return objc_retain(self); }

/* ---------------------------------------------------------------- CNContactProperty */
static id cp_contact(id s, SEL c) { (void)c; return ((cn_prop_t *)ext(s))->a; }
static id cp_key(id s, SEL c) { (void)c; return ((cn_prop_t *)ext(s))->b; }
static id cp_value(id s, SEL c) { (void)c; return ((cn_prop_t *)ext(s))->c; }
static id cp_ident(id s, SEL c) { (void)c; return ((cn_prop_t *)ext(s))->d; }
static id cp_label(id s, SEL c) { (void)c; return ((cn_prop_t *)ext(s))->e; }
static id cp_copy(id s, SEL c, void *zone) { (void)c; (void)zone; return objc_retain(s); }
/* o seletor de propriedade (contacts_ui.c, CNContactPicker) monta a propriedade escolhida: o valor vem do contato pela
 * chave; com identificador, o CNLabeledValue de mesmo identificador dá o valor e o rótulo */
static id cp_make(id cls, SEL c, id contact, id key, id ident) {
    id o = cx_alloc_instance((cx_class_t *)cls);
    cn_prop_t *p = ext(o);
    id v = (contact && key) ? MSG(id, contact, "valueForKey:", key) : 0;
    (void)c;
    p->a = contact ? MSG0(id, contact, "copy") : 0;
    p->b = key ? MSG0(id, key, "copy") : 0;
    p->d = ident ? MSG0(id, ident, "copy") : 0;
    if (v && ident && MSG(BOOL, v, "isKindOfClass:", (id)cx_class_named("NSArray"))) {
        u64 i, n = MSG0(u64, v, "count");
        id hit = 0;
        for (i = 0; i < n; i++) {
            id lv = MSG(id, v, "objectAtIndex:", i);
            if (MSG(BOOL, lv, "respondsToSelector:", sel_registerName("identifier"))
                && MSG(BOOL, MSG0(id, lv, "identifier"), "isEqualToString:", ident)) { hit = lv; break; }
        }
        if (hit) {
            p->c = objc_retain(MSG0(id, hit, "value"));
            p->e = objc_retain(MSG0(id, hit, "label"));
        }
    } else if (v) p->c = objc_retain(v);
    return objc_autorelease(o);
}
static void cp_dealloc(id s, SEL c) {
    cn_prop_t *p = ext(s);
    IMP sup = cx_lookup(cx_class_named("NSObject"), c);
    if (p->a) objc_release(p->a);
    if (p->b) objc_release(p->b);
    if (p->c) objc_release(p->c);
    if (p->d) objc_release(p->d);
    if (p->e) objc_release(p->e);
    if (sup) ((void (*)(id, SEL))sup)(s, c);
}

/* ---------------------------------------------------------------- eventos, CNFetchResult */
static id ev_a(id s, SEL c) { (void)c; return ((cn_ids_t *)ext(s))->a; }
static id ev_b(id s, SEL c) { (void)c; return ((cn_ids_t *)ext(s))->b; }
static id ev_copy(id s, SEL c, void *zone) { (void)c; (void)zone; return objc_retain(s); }
static void ids_dealloc(id s, SEL c) {
    cn_ids_t *p = ext(s);
    IMP sup = cx_lookup(cx_class_named("NSObject"), c);
    if (p->a) objc_release(p->a);
    if (p->b) objc_release(p->b);
    if (p->c) objc_release(p->c);
    if (sup) ((void (*)(id, SEL))sup)(s, c);
}
static id ev_make(cx_class_t *cls, id a, id b) {
    id o = cx_alloc_instance(cls);
    cn_ids_t *p = ext(o);
    p->a = a ? objc_retain(a) : 0;
    p->b = b ? objc_retain(b) : 0;
    return o;
}
static const struct { cx_class_t *cls; const char *sel; int optional; } ev_visit[] = {
    {&CNChangeHistoryDropEverythingEvent_c, "visitDropEverythingEvent:", 0},
    {&CNChangeHistoryAddContactEvent_c, "visitAddContactEvent:", 0},
    {&CNChangeHistoryUpdateContactEvent_c, "visitUpdateContactEvent:", 0},
    {&CNChangeHistoryDeleteContactEvent_c, "visitDeleteContactEvent:", 0},
    {&CNChangeHistoryAddGroupEvent_c, "visitAddGroupEvent:", 1},
    {&CNChangeHistoryUpdateGroupEvent_c, "visitUpdateGroupEvent:", 1},
    {&CNChangeHistoryDeleteGroupEvent_c, "visitDeleteGroupEvent:", 1},
    {&CNChangeHistoryAddMemberToGroupEvent_c, "visitAddMemberToGroupEvent:", 1},
    {&CNChangeHistoryRemoveMemberFromGroupEvent_c, "visitRemoveMemberFromGroupEvent:", 1},
    {&CNChangeHistoryAddSubgroupToGroupEvent_c, "visitAddSubgroupToGroupEvent:", 1},
    {&CNChangeHistoryRemoveSubgroupFromGroupEvent_c, "visitRemoveSubgroupFromGroupEvent:", 1},
};
static void ev_accept(id self, SEL c, id visitor) {
    cx_class_t *k = object_getClass(self);
    unsigned i;
    (void)c;
    if (!visitor) return;
    for (i = 0; i < sizeof ev_visit / sizeof ev_visit[0]; i++) {
        if (!cx_is_subclass(k, ev_visit[i].cls)) continue;
        if (ev_visit[i].optional && !MSG(BOOL, visitor, "respondsToSelector:", sel_registerName(ev_visit[i].sel))) return;
        MSG(void, visitor, ev_visit[i].sel, self);
        return;
    }
}

/* ---------------------------------------------------------------- CNChangeHistoryFetchRequest */
static cn_hreq_t *hreq(id s) { return ext(s); }
static void obj_set(id *slot, id v) {
    id n = v ? MSG0(id, v, "copy") : 0;
    if (*slot) objc_release(*slot);
    *slot = n;
}
static id hr_token(id s, SEL c) { (void)c; return hreq(s)->token; }
static void hr_set_token(id s, SEL c, id v) { (void)c; obj_set(&hreq(s)->token, v); }
static id hr_keys(id s, SEL c) { (void)c; return hreq(s)->keys; }
static void hr_set_keys(id s, SEL c, id v) { (void)c; obj_set(&hreq(s)->keys, v); }
static id hr_authors(id s, SEL c) { (void)c; return hreq(s)->authors; }
static void hr_set_authors(id s, SEL c, id v) { (void)c; obj_set(&hreq(s)->authors, v); }
static BOOL hr_unify(id s, SEL c) { (void)c; return hreq(s)->unify; }
static void hr_set_unify(id s, SEL c, BOOL v) { (void)c; hreq(s)->unify = v; }
static BOOL hr_mut(id s, SEL c) { (void)c; return hreq(s)->mut; }
static void hr_set_mut(id s, SEL c, BOOL v) { (void)c; hreq(s)->mut = v; }
static BOOL hr_groups(id s, SEL c) { (void)c; return hreq(s)->groups; }
static void hr_set_groups(id s, SEL c, BOOL v) { (void)c; hreq(s)->groups = v; }
static id hr_init(id s, SEL c) { (void)c; hreq(s)->unify = YES; return s; }
static void hr_dealloc(id s, SEL c) {
    cn_hreq_t *r = hreq(s);
    IMP sup = cx_lookup(cx_class_named("NSObject"), c);
    if (r->token) objc_release(r->token);
    if (r->keys) objc_release(r->keys);
    if (r->authors) objc_release(r->authors);
    if (sup) ((void (*)(id, SEL))sup)(s, c);
}
static void hr_encode(id s, SEL c, id coder) {
    cn_hreq_t *r = hreq(s);
    (void)c;
    MSG(void, coder, "encodeObject:forKey:", r->token, cx_str("startingToken"));
    MSG(void, coder, "encodeObject:forKey:", r->keys, cx_str("additionalContactKeyDescriptors"));
    MSG(void, coder, "encodeObject:forKey:", r->authors, cx_str("excludedTransactionAuthors"));
    MSG(void, coder, "encodeBool:forKey:", r->unify, cx_str("shouldUnifyResults"));
    MSG(void, coder, "encodeBool:forKey:", r->mut, cx_str("mutableObjects"));
    MSG(void, coder, "encodeBool:forKey:", r->groups, cx_str("includeGroupChanges"));
}
static id hr_decode(id s, SEL c, id coder) {
    cn_hreq_t *r = hreq(s);
    (void)c;
    obj_set(&r->token, MSG(id, coder, "decodeObjectForKey:", cx_str("startingToken")));
    obj_set(&r->keys, MSG(id, coder, "decodeObjectForKey:", cx_str("additionalContactKeyDescriptors")));
    obj_set(&r->authors, MSG(id, coder, "decodeObjectForKey:", cx_str("excludedTransactionAuthors")));
    r->unify = MSG(BOOL, coder, "decodeBoolForKey:", cx_str("shouldUnifyResults"));
    r->mut = MSG(BOOL, coder, "decodeBoolForKey:", cx_str("mutableObjects"));
    r->groups = MSG(BOOL, coder, "decodeBoolForKey:", cx_str("includeGroupChanges"));
    return s;
}

/* ================================================================ CNContactStore */
typedef struct cn_blk {
    void *isa;
    int flags, reserved;
    void (*invoke)(struct cn_blk *, id, BOOL *);
    const void *desc;
    id out;
} cn_blk_t;
static const struct { unsigned long reserved, size; } cn_blk_desc = {0, sizeof(cn_blk_t)};
static void collect_inv(cn_blk_t *b, id contact, BOOL *stop) { (void)stop; if (contact) MSG(void, b->out, "addObject:", contact); }

/* os contatos da agenda pelo próprio enumerateContactsWithFetchRequest:error:usingBlock: (contacts_fw.c) */
static id all_contacts(id store, id request, id *error) {
    cn_blk_t b;
    id e = 0;
    b.isa = _NSConcreteGlobalBlock;
    b.flags = 1 << 28;
    b.reserved = 0;
    b.invoke = collect_inv;
    b.desc = &cn_blk_desc;
    b.out = MSG0(id, (id)cx_class_named("NSMutableArray"), "array");
    if (!authorized()) { set_err(error, CNE_AUTH); return 0; }
    MSG(id, store, "enumerateContactsWithFetchRequest:error:usingBlock:", request, &e, (void *)&b);
    if (e) { if (error) *error = e; return 0; }
    return b.out;
}

/* token = FNV-1a de 64 bits da agenda, dos grupos e dos membros */
static void fnv(u64 *h, const void *p, u64 n) {
    const unsigned char *s = p;
    u64 i;
    for (i = 0; i < n; i++) { *h ^= s[i]; *h *= 1099511628211ull; }
}
static id history_token(void) {
    u64 h = 1469598103934665603ull;
    int i, n = cx_cn_count();
    unsigned char out[12] = {'M', 'O', 'S', '1'};
    if (n < 0) return 0;
    for (i = 0; i < n; i++) {
        cx_cn_contact rec;
        if (cx_cn_get(i, &rec) == CX_CN_OK) fnv(&h, &rec, sizeof rec);
    }
    grp_load();
    for (i = 0; i < g_ngrp; i++) fnv(&h, &g_grp[i], sizeof g_grp[i]);
    for (i = 0; i < g_nmem; i++) fnv(&h, &g_mem[i], sizeof g_mem[i]);
    for (i = 0; i < 8; i++) out[4 + i] = (unsigned char)(h >> (8 * i));
    return MSG(id, (id)cx_class_named("NSData"), "dataWithBytes:length:", out, (u64)sizeof out);
}
static id st_token(id self, SEL c) { (void)self; (void)c; return history_token(); }

static id fetch_result(id value, id token) {
    id o = cx_alloc_instance(&CNFetchResult_c);
    cn_ids_t *p = ext(o);
    p->a = value ? objc_retain(value) : 0;
    p->b = token ? MSG0(id, token, "copy") : 0;
    return objc_autorelease(o);
}

static id st_enum_contacts(id self, SEL c, id request, id *error) {
    id arr = all_contacts(self, request, error), tok;
    (void)c;
    if (!arr) return 0;
    tok = history_token();
    if (error) *error = 0;
    return fetch_result(MSG0(id, arr, "objectEnumerator"), tok);
}

static id find_contact(id arr, const char *cid) {
    u64 i, n = MSG0(u64, arr, "count");
    for (i = 0; i < n; i++) {
        id ct = MSG(id, arr, "objectAtIndex:", i);
        id ident = MSG0(id, ct, "identifier");
        if (ident && same(cx_cstr(ident), cid)) return ct;
    }
    return 0;
}
static id st_enum_history(id self, SEL c, id request, id *error) {
    id arr, tok, events, cont, groups;
    cn_hreq_t *r = request ? hreq(request) : 0;
    u64 i, n;
    int k;
    (void)c;
    if (!request || !cx_is_subclass(object_getClass(request), &CNChangeHistoryFetchRequest_c)) {
        set_err(error, 605);                                     /* CNErrorCodeChangeHistoryInvalidFetchRequest */
        return 0;
    }
    arr = all_contacts(self, 0, error);
    if (!arr) return 0;
    tok = history_token();
    events = MSG0(id, (id)cx_class_named("NSMutableArray"), "array");
    if (r->token && tok && MSG(BOOL, r->token, "isEqualToData:", tok)) {
        if (error) *error = 0;
        return fetch_result(MSG0(id, events, "objectEnumerator"), tok);
    }
    cont = cx_str(cx_cn_container_id());
    {
        id e = ev_make(&CNChangeHistoryDropEverythingEvent_c, 0, 0);
        MSG(void, events, "addObject:", e); objc_release(e);
    }
    n = MSG0(u64, arr, "count");
    for (i = 0; i < n; i++) {
        id e = ev_make(&CNChangeHistoryAddContactEvent_c, MSG(id, arr, "objectAtIndex:", i), cont);
        MSG(void, events, "addObject:", e); objc_release(e);
    }
    if (r->groups) {
        grp_load();
        groups = MSG0(id, (id)cx_class_named("NSMutableArray"), "array");
        for (k = 0; k < g_ngrp; k++) {
            id g = group_make(&CNGroup_c, &g_grp[k]), e;
            MSG(void, groups, "addObject:", g); objc_release(g);
            e = ev_make(&CNChangeHistoryAddGroupEvent_c, g, cont);
            MSG(void, events, "addObject:", e); objc_release(e);
        }
        for (k = 0; k < g_ngrp; k++) {
            int p = g_grp[k].parent[0] ? grp_find(g_grp[k].parent) : -1;
            id e;
            if (p < 0) continue;
            e = ev_make(&CNChangeHistoryAddSubgroupToGroupEvent_c, MSG(id, groups, "objectAtIndex:", (u64)k),
                        MSG(id, groups, "objectAtIndex:", (u64)p));
            MSG(void, events, "addObject:", e); objc_release(e);
        }
        for (k = 0; k < g_nmem; k++) {
            int gi = grp_find(g_mem[k].gid);
            id who = find_contact(arr, g_mem[k].cid), e;
            if (gi < 0 || !who) continue;
            e = ev_make(&CNChangeHistoryAddMemberToGroupEvent_c, who, MSG(id, groups, "objectAtIndex:", (u64)gi));
            MSG(void, events, "addObject:", e); objc_release(e);
        }
    }
    if (error) *error = 0;
    return fetch_result(MSG0(id, events, "objectEnumerator"), tok);
}

static id st_groups(id self, SEL c, id predicate, id *error) {
    id out;
    int i;
    (void)self; (void)c;
    if (!authorized()) { set_err(error, CNE_AUTH); return 0; }
    if (predicate && !cx_is_subclass(object_getClass(predicate), &cng_pred_c)
        && !MSG(BOOL, predicate, "respondsToSelector:", sel_registerName("evaluateWithObject:"))) {
        set_err(error, CNE_PREDICATE);
        return 0;
    }
    grp_load();
    out = MSG0(id, (id)cx_class_named("NSMutableArray"), "array");
    for (i = 0; i < g_ngrp; i++) {
        id g;
        if (predicate && cx_is_subclass(object_getClass(predicate), &cng_pred_c) && !pred_match_rec(pred_of(predicate), &g_grp[i]))
            continue;
        g = group_make(&CNGroup_c, &g_grp[i]);
        if (predicate && !cx_is_subclass(object_getClass(predicate), &cng_pred_c)
            && !MSG(BOOL, predicate, "evaluateWithObject:", g)) { objc_release(g); continue; }
        MSG(void, out, "addObject:", g);
        objc_release(g);
    }
    if (error) *error = 0;
    return out;
}

/* ================================================================ CNSaveRequest: as operações de grupo */
enum { OP_ADD = 1, OP_UPDATE, OP_DELETE, OP_MEMBER_ADD, OP_MEMBER_DEL, OP_SUB_ADD, OP_SUB_DEL };
enum { SR_MAX = 16, SR_OPS = 64 };
typedef struct { int kind; char a[G_ID]; char b[G_NAME]; } sr_op_t;
typedef struct { id req; int used, contacts, n; sr_op_t op[SR_OPS]; } sr_t;
static sr_t g_sr[SR_MAX];
static IMP g_orig_add, g_orig_update, g_orig_delete, g_orig_exec;

static sr_t *sr_of(id req, int make) {
    sr_t *free_s = 0;
    int i;
    for (i = 0; i < SR_MAX; i++) {
        if (g_sr[i].used && g_sr[i].req == req) return &g_sr[i];
        if (!g_sr[i].used && !free_s) free_s = &g_sr[i];
    }
    if (!make || !free_s) return 0;
    memset(free_s, 0, sizeof *free_s);
    free_s->used = 1;
    free_s->req = req;
    return free_s;
}
static void sr_push(id req, int kind, const char *a, const char *b) {
    sr_t *s = sr_of(req, 1);
    sr_op_t *o;
    if (!s || s->n >= SR_OPS) return;
    o = &s->op[s->n++];
    o->kind = kind;
    cpy(o->a, G_ID, a);
    cpy(o->b, G_NAME, b);
}
static const char *gid_of(id g) { return g && cx_is_subclass(object_getClass(g), &CNGroup_c) ? ((cng_obj_t *)ext(g))->id : ""; }
static const char *cid_of(id ct) { id s = ct ? MSG0(id, ct, "identifier") : 0; return s ? cx_cstr(s) : ""; }

static void sr_add_group(id self, SEL c, id g, id container) {
    (void)c; (void)container;
    if (g) sr_push(self, OP_ADD, gid_of(g), ((cng_obj_t *)ext(g))->name);
}
static void sr_update_group(id self, SEL c, id g) { (void)c; if (g) sr_push(self, OP_UPDATE, gid_of(g), ((cng_obj_t *)ext(g))->name); }
static void sr_delete_group(id self, SEL c, id g) { (void)c; if (g) sr_push(self, OP_DELETE, gid_of(g), ""); }
static void sr_add_member(id self, SEL c, id ct, id g) { (void)c; sr_push(self, OP_MEMBER_ADD, gid_of(g), cid_of(ct)); }
static void sr_del_member(id self, SEL c, id ct, id g) { (void)c; sr_push(self, OP_MEMBER_DEL, gid_of(g), cid_of(ct)); }
static void sr_add_sub(id self, SEL c, id sub, id g) { (void)c; sr_push(self, OP_SUB_ADD, gid_of(g), gid_of(sub)); }
static void sr_del_sub(id self, SEL c, id sub, id g) { (void)c; sr_push(self, OP_SUB_DEL, gid_of(g), gid_of(sub)); }

/* as operações de contato seguem para o CNSaveRequest de contacts_fw.c; aqui só se marca que existem */
static void sr_mark(id self) { sr_t *s = sr_of(self, 1); if (s) s->contacts = 1; }
static void sr_add_contact(id self, SEL c, id ct, id cont) { sr_mark(self); if (g_orig_add) ((void (*)(id, SEL, id, id))g_orig_add)(self, c, ct, cont); }
static void sr_update_contact(id self, SEL c, id ct) { sr_mark(self); if (g_orig_update) ((void (*)(id, SEL, id))g_orig_update)(self, c, ct); }
static void sr_delete_contact(id self, SEL c, id ct) { sr_mark(self); if (g_orig_delete) ((void (*)(id, SEL, id))g_orig_delete)(self, c, ct); }

static int is_ancestor(const char *anc, const char *gid) {                  /* anc é gid ou um dos pais dele */
    int guard = 0;
    while (gid && gid[0] && guard++ <= G_MAX) {
        int i;
        if (same(anc, gid)) return 1;
        i = grp_find(gid);
        if (i < 0) return 0;
        gid = g_grp[i].parent;
    }
    return 0;
}
/* aplica no armazenamento em memória; 0 ou o código do CNError */
static long apply_ops(sr_t *s) {
    int i, k;
    for (i = 0; i < s->n; i++) {
        sr_op_t *o = &s->op[i];
        int at = grp_find(o->a);
        switch (o->kind) {
        case OP_ADD:
            if (at >= 0) return CNE_EXISTS;
            if (g_ngrp >= G_MAX) return 2;                       /* CNErrorCodeDataAccessError */
            cpy(g_grp[g_ngrp].id, G_ID, o->a); cpy(g_grp[g_ngrp].name, G_NAME, o->b); g_grp[g_ngrp].parent[0] = 0;
            g_ngrp++;
            break;
        case OP_UPDATE:
            if (at < 0) return CNE_NOT_EXIST;
            cpy(g_grp[at].name, G_NAME, o->b);
            break;
        case OP_DELETE:
            if (at < 0) return CNE_NOT_EXIST;
            for (k = 0; k < g_ngrp; k++) if (same(g_grp[k].parent, o->a)) g_grp[k].parent[0] = 0;
            for (k = 0; k < g_nmem;) { if (same(g_mem[k].gid, o->a)) g_mem[k] = g_mem[--g_nmem]; else k++; }
            g_grp[at] = g_grp[--g_ngrp];
            break;
        case OP_MEMBER_ADD:
            if (at < 0) return CNE_PARENT;
            if (!o->b[0]) return CNE_NOT_EXIST;
            if (mem_find(o->a, o->b) >= 0) break;
            if (g_nmem >= M_MAX) return 2;
            cpy(g_mem[g_nmem].gid, G_ID, o->a); cpy(g_mem[g_nmem].cid, 40, o->b);
            g_nmem++;
            break;
        case OP_MEMBER_DEL:
            if (at < 0) return CNE_PARENT;
            k = mem_find(o->a, o->b);
            if (k < 0) return CNE_NOT_EXIST;
            g_mem[k] = g_mem[--g_nmem];
            break;
        case OP_SUB_ADD: {
            int sub = grp_find(o->b);
            if (at < 0) return CNE_PARENT;
            if (sub < 0) return CNE_NOT_EXIST;
            if (is_ancestor(o->b, o->a)) return CNE_CYCLE;
            cpy(g_grp[sub].parent, G_ID, o->a);
            break;
        }
        case OP_SUB_DEL: {
            int sub = grp_find(o->b);
            if (at < 0) return CNE_PARENT;
            if (sub < 0 || !same(g_grp[sub].parent, o->a)) return CNE_NOT_EXIST;
            g_grp[sub].parent[0] = 0;
            break;
        }
        }
    }
    return 0;
}

static BOOL st_execute(id self, SEL c, id request, id *error) {
    sr_t *s = sr_of(request, 0);
    long rc;
    BOOL ok = YES;
    if (!s || !s->n) {
        int contacts = s ? s->contacts : 1;
        if (s) memset(s, 0, sizeof *s);
        if (contacts && g_orig_exec) return ((BOOL (*)(id, SEL, id, id *))g_orig_exec)(self, c, request, error);
        if (error) *error = 0;
        return YES;                                              /* pedido vazio */
    }
    if (!authorized()) { memset(s, 0, sizeof *s); set_err(error, CNE_AUTH); return NO; }
    grp_load();
    rc = apply_ops(s);                                           /* valida antes de mexer na agenda */
    if (rc) { memset(s, 0, sizeof *s); grp_load(); set_err(error, rc); return NO; }
    if (s->contacts && g_orig_exec) ok = ((BOOL (*)(id, SEL, id, id *))g_orig_exec)(self, c, request, error);
    memset(s, 0, sizeof *s);
    if (!ok) { grp_load(); return NO; }
    if (!grp_save()) { grp_load(); set_err(error, 2); return NO; }
    if (error) *error = 0;
    return YES;
}

/* ================================================================ registro */
static void M(cx_class_t *k, const char *sel, void *imp) { cx_add_method(k, sel, imp); }
static void C(cx_class_t *k, const char *sel, void *imp) { cx_add_cmethod(k, sel, imp); }

/* depois de cx_contacts_init (contacts_fw.c): os métodos de contato do CNSaveRequest e o executeSaveRequest:error:
 * de lá são encadeados aqui */
void cx_contacts_onda7_init(void) {
    cx_class_t *obj = cx_class_named("NSObject"), *pred = cx_class_named("NSPredicate");
    cx_class_t *ev = &CNChangeHistoryEvent_c;
    if (!obj || cx_class_named("CNGroup")) return;
    g_base = cx_instance_size(obj);

    cx_define_class(&CNFetchRequest_c, &CNFetchRequest_m, "CNFetchRequest", obj, 0);
    cx_define_class(&CNChangeHistoryFetchRequest_c, &CNChangeHistoryFetchRequest_m, "CNChangeHistoryFetchRequest",
                    &CNFetchRequest_c, (u32)sizeof(cn_hreq_t));
    cx_define_class(&CNFetchResult_c, &CNFetchResult_m, "CNFetchResult", obj, (u32)sizeof(cn_ids_t));
    cx_define_class(&CNGroup_c, &CNGroup_m, "CNGroup", obj, (u32)sizeof(cng_obj_t));
    cx_define_class(&CNMutableGroup_c, &CNMutableGroup_m, "CNMutableGroup", &CNGroup_c, 0);
    cx_define_class(&CNContactProperty_c, &CNContactProperty_m, "CNContactProperty", obj, (u32)sizeof(cn_prop_t));
    cx_define_class(ev, &CNChangeHistoryEvent_m, "CNChangeHistoryEvent", obj, (u32)sizeof(cn_ids_t));
    cx_define_class(&CNChangeHistoryDropEverythingEvent_c, &CNChangeHistoryDropEverythingEvent_m, "CNChangeHistoryDropEverythingEvent", ev, 0);
    cx_define_class(&CNChangeHistoryAddContactEvent_c, &CNChangeHistoryAddContactEvent_m, "CNChangeHistoryAddContactEvent", ev, 0);
    cx_define_class(&CNChangeHistoryUpdateContactEvent_c, &CNChangeHistoryUpdateContactEvent_m, "CNChangeHistoryUpdateContactEvent", ev, 0);
    cx_define_class(&CNChangeHistoryDeleteContactEvent_c, &CNChangeHistoryDeleteContactEvent_m, "CNChangeHistoryDeleteContactEvent", ev, 0);
    cx_define_class(&CNChangeHistoryAddGroupEvent_c, &CNChangeHistoryAddGroupEvent_m, "CNChangeHistoryAddGroupEvent", ev, 0);
    cx_define_class(&CNChangeHistoryUpdateGroupEvent_c, &CNChangeHistoryUpdateGroupEvent_m, "CNChangeHistoryUpdateGroupEvent", ev, 0);
    cx_define_class(&CNChangeHistoryDeleteGroupEvent_c, &CNChangeHistoryDeleteGroupEvent_m, "CNChangeHistoryDeleteGroupEvent", ev, 0);
    cx_define_class(&CNChangeHistoryAddMemberToGroupEvent_c, &CNChangeHistoryAddMemberToGroupEvent_m, "CNChangeHistoryAddMemberToGroupEvent", ev, 0);
    cx_define_class(&CNChangeHistoryRemoveMemberFromGroupEvent_c, &CNChangeHistoryRemoveMemberFromGroupEvent_m, "CNChangeHistoryRemoveMemberFromGroupEvent", ev, 0);
    cx_define_class(&CNChangeHistoryAddSubgroupToGroupEvent_c, &CNChangeHistoryAddSubgroupToGroupEvent_m, "CNChangeHistoryAddSubgroupToGroupEvent", ev, 0);
    cx_define_class(&CNChangeHistoryRemoveSubgroupFromGroupEvent_c, &CNChangeHistoryRemoveSubgroupFromGroupEvent_m, "CNChangeHistoryRemoveSubgroupFromGroupEvent", ev, 0);
    if (pred) {
        g_pred_base = cx_instance_size(pred);
        cx_define_class(&cng_pred_c, &cng_pred_m, "CNGroupPredicate", pred, (u32)sizeof(cng_pred_t));
        M(&cng_pred_c, "evaluateWithObject:", (void *)pred_eval);
        M(&cng_pred_c, "predicateFormat", (void *)pred_format);
        M(&cng_pred_c, "description", (void *)pred_format);
        M(&cng_pred_c, "copyWithZone:", (void *)pred_copy);
        C(&CNGroup_c, "predicateForGroupsWithIdentifiers:", (void *)pred_ids);
        C(&CNGroup_c, "predicateForSubgroupsInGroupWithIdentifier:", (void *)pred_sub);
        C(&CNGroup_c, "predicateForGroupsInContainerWithIdentifier:", (void *)pred_cont);
    }

    M(&CNGroup_c, "init", (void *)g_init);
    M(&CNGroup_c, "identifier", (void *)g_ident);
    M(&CNGroup_c, "name", (void *)g_name);
    M(&CNMutableGroup_c, "setName:", (void *)g_set_name);
    M(&CNGroup_c, "copyWithZone:", (void *)g_copy);
    M(&CNGroup_c, "mutableCopyWithZone:", (void *)g_mcopy);
    M(&CNGroup_c, "isEqual:", (void *)g_equal);
    M(&CNGroup_c, "hash", (void *)g_hash);
    M(&CNGroup_c, "description", (void *)g_desc);
    M(&CNGroup_c, "encodeWithCoder:", (void *)g_encode);
    M(&CNGroup_c, "initWithCoder:", (void *)g_decode);
    C(&CNGroup_c, "supportsSecureCoding", (void *)yes_class);

    M(&CNContactProperty_c, "contact", (void *)cp_contact);
    M(&CNContactProperty_c, "key", (void *)cp_key);
    M(&CNContactProperty_c, "value", (void *)cp_value);
    M(&CNContactProperty_c, "identifier", (void *)cp_ident);
    M(&CNContactProperty_c, "label", (void *)cp_label);
    M(&CNContactProperty_c, "copyWithZone:", (void *)cp_copy);
    M(&CNContactProperty_c, "dealloc", (void *)cp_dealloc);
    C(&CNContactProperty_c, "contactPropertyWithContact:propertyKey:identifier:", (void *)cp_make);
    C(&CNContactProperty_c, "supportsSecureCoding", (void *)yes_class);

    M(&CNFetchResult_c, "value", (void *)ev_a);
    M(&CNFetchResult_c, "currentHistoryToken", (void *)ev_b);
    M(&CNFetchResult_c, "dealloc", (void *)ids_dealloc);

    M(ev, "acceptEventVisitor:", (void *)ev_accept);
    M(ev, "copyWithZone:", (void *)ev_copy);
    M(ev, "dealloc", (void *)ids_dealloc);
    C(ev, "supportsSecureCoding", (void *)yes_class);
    M(&CNChangeHistoryAddContactEvent_c, "contact", (void *)ev_a);
    M(&CNChangeHistoryAddContactEvent_c, "containerIdentifier", (void *)ev_b);
    M(&CNChangeHistoryUpdateContactEvent_c, "contact", (void *)ev_a);
    M(&CNChangeHistoryDeleteContactEvent_c, "contactIdentifier", (void *)ev_a);
    M(&CNChangeHistoryAddGroupEvent_c, "group", (void *)ev_a);
    M(&CNChangeHistoryAddGroupEvent_c, "containerIdentifier", (void *)ev_b);
    M(&CNChangeHistoryUpdateGroupEvent_c, "group", (void *)ev_a);
    M(&CNChangeHistoryDeleteGroupEvent_c, "groupIdentifier", (void *)ev_a);
    M(&CNChangeHistoryAddMemberToGroupEvent_c, "member", (void *)ev_a);
    M(&CNChangeHistoryAddMemberToGroupEvent_c, "group", (void *)ev_b);
    M(&CNChangeHistoryRemoveMemberFromGroupEvent_c, "member", (void *)ev_a);
    M(&CNChangeHistoryRemoveMemberFromGroupEvent_c, "group", (void *)ev_b);
    M(&CNChangeHistoryAddSubgroupToGroupEvent_c, "subgroup", (void *)ev_a);
    M(&CNChangeHistoryAddSubgroupToGroupEvent_c, "group", (void *)ev_b);
    M(&CNChangeHistoryRemoveSubgroupFromGroupEvent_c, "subgroup", (void *)ev_a);
    M(&CNChangeHistoryRemoveSubgroupFromGroupEvent_c, "group", (void *)ev_b);

    M(&CNChangeHistoryFetchRequest_c, "init", (void *)hr_init);
    M(&CNChangeHistoryFetchRequest_c, "startingToken", (void *)hr_token);
    M(&CNChangeHistoryFetchRequest_c, "setStartingToken:", (void *)hr_set_token);
    M(&CNChangeHistoryFetchRequest_c, "additionalContactKeyDescriptors", (void *)hr_keys);
    M(&CNChangeHistoryFetchRequest_c, "setAdditionalContactKeyDescriptors:", (void *)hr_set_keys);
    M(&CNChangeHistoryFetchRequest_c, "excludedTransactionAuthors", (void *)hr_authors);
    M(&CNChangeHistoryFetchRequest_c, "setExcludedTransactionAuthors:", (void *)hr_set_authors);
    M(&CNChangeHistoryFetchRequest_c, "shouldUnifyResults", (void *)hr_unify);
    M(&CNChangeHistoryFetchRequest_c, "setShouldUnifyResults:", (void *)hr_set_unify);
    M(&CNChangeHistoryFetchRequest_c, "mutableObjects", (void *)hr_mut);
    M(&CNChangeHistoryFetchRequest_c, "setMutableObjects:", (void *)hr_set_mut);
    M(&CNChangeHistoryFetchRequest_c, "includeGroupChanges", (void *)hr_groups);
    M(&CNChangeHistoryFetchRequest_c, "setIncludeGroupChanges:", (void *)hr_set_groups);
    M(&CNChangeHistoryFetchRequest_c, "dealloc", (void *)hr_dealloc);
    M(&CNChangeHistoryFetchRequest_c, "encodeWithCoder:", (void *)hr_encode);
    M(&CNChangeHistoryFetchRequest_c, "initWithCoder:", (void *)hr_decode);
    C(&CNChangeHistoryFetchRequest_c, "supportsSecureCoding", (void *)yes_class);

    if (cx_class_named("CNContactStore")) {
        g_orig_exec = cx_lookup(&CNContactStore_c, sel_registerName("executeSaveRequest:error:"));
        M(&CNContactStore_c, "executeSaveRequest:error:", (void *)st_execute);
        M(&CNContactStore_c, "groupsMatchingPredicate:error:", (void *)st_groups);
        M(&CNContactStore_c, "currentHistoryToken", (void *)st_token);
        M(&CNContactStore_c, "enumeratorForContactFetchRequest:error:", (void *)st_enum_contacts);
        M(&CNContactStore_c, "enumeratorForChangeHistoryFetchRequest:error:", (void *)st_enum_history);
    }
    if (cx_class_named("CNSaveRequest")) {
        g_orig_add = cx_lookup(&CNSaveRequest_c, sel_registerName("addContact:toContainerWithIdentifier:"));
        g_orig_update = cx_lookup(&CNSaveRequest_c, sel_registerName("updateContact:"));
        g_orig_delete = cx_lookup(&CNSaveRequest_c, sel_registerName("deleteContact:"));
        M(&CNSaveRequest_c, "addContact:toContainerWithIdentifier:", (void *)sr_add_contact);
        M(&CNSaveRequest_c, "updateContact:", (void *)sr_update_contact);
        M(&CNSaveRequest_c, "deleteContact:", (void *)sr_delete_contact);
        M(&CNSaveRequest_c, "addGroup:toContainerWithIdentifier:", (void *)sr_add_group);
        M(&CNSaveRequest_c, "updateGroup:", (void *)sr_update_group);
        M(&CNSaveRequest_c, "deleteGroup:", (void *)sr_delete_group);
        M(&CNSaveRequest_c, "addMember:toGroup:", (void *)sr_add_member);
        M(&CNSaveRequest_c, "removeMember:fromGroup:", (void *)sr_del_member);
        M(&CNSaveRequest_c, "addSubgroup:toGroup:", (void *)sr_add_sub);
        M(&CNSaveRequest_c, "removeSubgroup:fromGroup:", (void *)sr_del_sub);
    }
}
