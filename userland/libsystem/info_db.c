/*
 * mOS libSystem — libsystem_info, bases em arquivo e de identidade: fstab (/etc/fstab), rpc (/etc/rpc),
 * netgroup (/etc/netgroup), aliases (/etc/aliases), bootparams (/etc/bootparams), user_from_uid/group_from_gid,
 * getpwuuid/getgruuid (UUIDs do membership, acl.c), getgroupcount/getgrouplist_2, setpassent/setgroupent,
 * mbr_identifier_to_uuid, mbr_sid_to_string/mbr_string_to_sid, mbr_check_service_membership (SACL),
 * bindresvport/rresvport e os auxiliares de DNS __dn_skipname/_getshort/_getlong.
 * Arquivo ausente = base vazia (o set*ent falha, o get*ent devolve NULL), como no libinfo sem o arquivo.
 */
#include "sys.h"

void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void *realloc(void *p, size_t n);
void free(void *p);
void *memcpy(void *d, const void *s, size_t n);
void *memset(void *d, int c, size_t n);
int memcmp(const void *a, const void *b, size_t n);
size_t strlen(const char *s);
char *strdup(const char *s);
int strcmp(const char *a, const char *b);
int strncmp(const char *a, const char *b, size_t n);
char *strchr(const char *s, int c);
size_t strlcpy(char *d, const char *s, size_t n);
size_t strlcat(char *d, const char *s, size_t n);
int snprintf(char *b, size_t n, const char *fmt, ...);
unsigned long strtoul(const char *s, char **e, int b);
long strtol(const char *s, char **e, int b);
void *fopen(const char *p, const char *m);
char *fgets(char *b, int n, void *f);
int fclose(void *f);
int socket(int d, int t, int p);
int bind(int s, const void *a, u32 l);
int close(int fd);

/* separa uma linha em campos (espaço/tab), '#' começa comentário; os campos apontam para dentro de l */
static int campos(char *l, char **v, int max, const char *sep) {
    int n = 0;
    char *p = l;
    while (*p && n < max) {
        while (*p && strchr(sep, *p)) *p++ = 0;
        if (!*p || *p == '#' || *p == '\n') { *p = 0; break; }
        v[n++] = p;
        while (*p && !strchr(sep, *p) && *p != '#' && *p != '\n') p++;
        if (*p == '#' || *p == '\n') { *p = 0; break; }
    }
    return n;
}

/* ================================================================ fstab */
struct fstab { char *fs_spec, *fs_file, *fs_vfstype, *fs_mntops, *fs_type; int fs_passno, fs_freq; };
static void *fs_f;
static struct fstab fs_ent;
static char fs_linha[1024], fs_tipo[4];
int setfsent(void) {
    if (fs_f) fclose(fs_f);
    fs_f = fopen("/etc/fstab", "r");
    return fs_f ? 1 : 0;
}
void endfsent(void) { if (fs_f) fclose(fs_f); fs_f = 0; }
/* fs_type: "rw", "ro", "rq", "sw" ou "xx", tirado de fs_mntops (o primeiro que aparecer) */
static void tipo_de(const char *ops) {
    static const char *const tipos[] = {"rw", "rq", "ro", "sw", "xx"};
    strlcpy(fs_tipo, "rw", sizeof fs_tipo);
    for (const char *p = ops; p && *p;) {
        const char *f = strchr(p, ',');
        size_t n = f ? (size_t)(f - p) : strlen(p);
        for (int i = 0; i < 5; i++) if (n == 2 && !strncmp(p, tipos[i], 2)) { strlcpy(fs_tipo, tipos[i], sizeof fs_tipo); return; }
        p = f ? f + 1 : 0;
    }
}
struct fstab *getfsent(void) {
    if (!fs_f && !setfsent()) return 0;
    while (fgets(fs_linha, sizeof fs_linha, fs_f)) {
        char *v[6];
        int n = campos(fs_linha, v, 6, " \t");
        if (n < 4) continue;
        fs_ent.fs_spec = v[0]; fs_ent.fs_file = v[1]; fs_ent.fs_vfstype = v[2]; fs_ent.fs_mntops = v[3];
        fs_ent.fs_freq = n > 4 ? (int)strtol(v[4], 0, 10) : 0;
        fs_ent.fs_passno = n > 5 ? (int)strtol(v[5], 0, 10) : 0;
        tipo_de(v[3]);
        fs_ent.fs_type = fs_tipo;
        return &fs_ent;
    }
    return 0;
}
static struct fstab *fs_procura(const char *s, int campo) {
    struct fstab *e;
    if (!setfsent()) return 0;
    while ((e = getfsent())) if (!strcmp(campo ? e->fs_file : e->fs_spec, s)) break;
    return e;
}
struct fstab *getfsspec(const char *spec) { return fs_procura(spec, 0); }
struct fstab *getfsfile(const char *file) { return fs_procura(file, 1); }

/* ================================================================ rpc (/etc/rpc: nome número apelidos...) */
struct rpcent { char *r_name; char **r_aliases; int r_number; };
static void *rpc_f;
static struct rpcent rpc_ent;
static char rpc_linha[512];
static char *rpc_al[35];
void setrpcent(int stay) { (void)stay; if (rpc_f) fclose(rpc_f); rpc_f = fopen("/etc/rpc", "r"); }
void endrpcent(void) { if (rpc_f) fclose(rpc_f); rpc_f = 0; }
struct rpcent *getrpcent(void) {
    if (!rpc_f && !(rpc_f = fopen("/etc/rpc", "r"))) return 0;
    while (fgets(rpc_linha, sizeof rpc_linha, rpc_f)) {
        char *v[36];
        int n = campos(rpc_linha, v, 36, " \t");
        if (n < 2) continue;
        rpc_ent.r_name = v[0];
        rpc_ent.r_number = (int)strtol(v[1], 0, 10);
        for (int i = 2; i < n; i++) rpc_al[i - 2] = v[i];
        rpc_al[n - 2] = 0;
        rpc_ent.r_aliases = rpc_al;
        return &rpc_ent;
    }
    return 0;
}
struct rpcent *getrpcbyname(const char *name) {
    struct rpcent *r;
    setrpcent(0);
    while ((r = getrpcent())) {
        if (!strcmp(r->r_name, name)) break;
        int ok = 0;
        for (char **a = r->r_aliases; *a && !ok; a++) ok = !strcmp(*a, name);
        if (ok) break;
    }
    endrpcent();
    return r;
}
struct rpcent *getrpcbynumber(int number) {
    struct rpcent *r;
    setrpcent(0);
    while ((r = getrpcent()) && r->r_number != number) {}
    endrpcent();
    return r;
}

/* ================================================================ netgroup (/etc/netgroup)
 * "grupo (host,usuário,domínio) ... outro_grupo": triplas e subgrupos, campo vazio = qualquer valor */
typedef struct { char *h, *u, *d; } tripla_t;
static tripla_t *ng_t;
static int ng_n, ng_cap, ng_i;
static int ng_poe(const char *h, const char *u, const char *d) {
    if (ng_n == ng_cap) {
        int nc = ng_cap ? ng_cap * 2 : 16;
        tripla_t *nt = realloc(ng_t, (size_t)nc * sizeof *nt);
        if (!nt) return 0;
        ng_t = nt; ng_cap = nc;
    }
    ng_t[ng_n].h = *h ? strdup(h) : 0;
    ng_t[ng_n].u = *u ? strdup(u) : 0;
    ng_t[ng_n].d = *d ? strdup(d) : 0;
    ng_n++;
    return 1;
}
static void ng_carrega(const char *grupo, int prof) {
    if (prof > 8) return;   /* ciclos entre grupos */
    void *f = fopen("/etc/netgroup", "r");
    if (!f) return;
    char l[1024];
    while (fgets(l, sizeof l, f)) {
        char *v[64];
        int n = campos(l, v, 64, " \t");
        if (n < 1 || strcmp(v[0], grupo)) continue;
        for (int i = 1; i < n; i++) {
            if (v[i][0] != '(') { ng_carrega(v[i], prof + 1); continue; }
            char *p = v[i] + 1, *c1 = strchr(p, ','), *c2 = c1 ? strchr(c1 + 1, ',') : 0, *fim = c2 ? strchr(c2 + 1, ')') : 0;
            if (!fim) continue;
            *c1 = 0; *c2 = 0; *fim = 0;
            ng_poe(p, c1 + 1, c2 + 1);
        }
    }
    fclose(f);
}
void endnetgrent(void) {
    for (int i = 0; i < ng_n; i++) { free(ng_t[i].h); free(ng_t[i].u); free(ng_t[i].d); }
    free(ng_t);
    ng_t = 0; ng_n = ng_cap = ng_i = 0;
}
void setnetgrent(const char *grupo) { endnetgrent(); if (grupo) ng_carrega(grupo, 0); }
int getnetgrent(char **h, char **u, char **d) {
    if (ng_i >= ng_n) return 0;
    *h = ng_t[ng_i].h; *u = ng_t[ng_i].u; *d = ng_t[ng_i].d;
    ng_i++;
    return 1;
}
static int casa_campo(const char *v, const char *q) { return !q || !v || !strcmp(v, q); }
int innetgr(const char *grupo, const char *host, const char *user, const char *dom) {
    setnetgrent(grupo);
    int r = 0;
    for (int i = 0; i < ng_n && !r; i++) r = casa_campo(ng_t[i].h, host) && casa_campo(ng_t[i].u, user) && casa_campo(ng_t[i].d, dom);
    endnetgrent();
    return r;
}

/* ================================================================ aliases (/etc/aliases: "nome: a, b, c") */
struct aliasent { char *alias_name; size_t alias_members_len; char **alias_members; int alias_local; };
static void *al_f;
static struct aliasent al_ent;
static char al_linha[1024];
static char *al_m[64];
void alias_setent(void) { if (al_f) fclose(al_f); al_f = fopen("/etc/aliases", "r"); }
void alias_endent(void) { if (al_f) fclose(al_f); al_f = 0; }
struct aliasent *alias_getent(void) {
    if (!al_f && !(al_f = fopen("/etc/aliases", "r"))) return 0;
    while (fgets(al_linha, sizeof al_linha, al_f)) {
        if (al_linha[0] == '#' || al_linha[0] == ' ' || al_linha[0] == '\t') continue;
        char *dp = strchr(al_linha, ':');
        if (!dp) continue;
        *dp = 0;
        char *v[64];
        int n = campos(dp + 1, v, 64, " \t,");
        al_ent.alias_name = al_linha;
        for (int i = 0; i < n; i++) al_m[i] = v[i];
        al_m[n] = 0;
        al_ent.alias_members = al_m;
        al_ent.alias_members_len = (size_t)n;
        al_ent.alias_local = 1;
        return &al_ent;
    }
    return 0;
}
struct aliasent *alias_getbyname(const char *name) {
    struct aliasent *a;
    alias_setent();
    while ((a = alias_getent()) && strcmp(a->alias_name, name)) {}
    alias_endent();
    return a;
}

/* ================================================================ bootparams (/etc/bootparams: "cliente chave=valor ...") */
struct bootparamsent { char *bp_name; char **bp_bootparams; };
static void *bp_f;
static struct bootparamsent bp_ent;
static char bp_linha[1024];
static char *bp_v[64];
void bootparams_setent(void) { if (bp_f) fclose(bp_f); bp_f = fopen("/etc/bootparams", "r"); }
void bootparams_endent(void) { if (bp_f) fclose(bp_f); bp_f = 0; }
struct bootparamsent *bootparams_getent(void) {
    if (!bp_f && !(bp_f = fopen("/etc/bootparams", "r"))) return 0;
    while (fgets(bp_linha, sizeof bp_linha, bp_f)) {
        char *v[65];
        int n = campos(bp_linha, v, 65, " \t");
        if (n < 1) continue;
        bp_ent.bp_name = v[0];
        for (int i = 1; i < n; i++) bp_v[i - 1] = v[i];
        bp_v[n - 1] = 0;
        bp_ent.bp_bootparams = bp_v;
        return &bp_ent;
    }
    return 0;
}
struct bootparamsent *bootparams_getbyname(const char *name) {
    struct bootparamsent *b;
    bootparams_setent();
    while ((b = bootparams_getent()) && strcmp(b->bp_name, name)) {}
    bootparams_endent();
    return b;
}

/* ================================================================ usuários e grupos */
/* struct passwd do macOS: pw_name, pw_passwd, pw_uid, pw_gid, ... ; struct group: gr_name, gr_passwd, gr_gid, gr_mem */
struct passwd_ { char *pw_name, *pw_passwd; u32 pw_uid, pw_gid; long pw_change; char *pw_class, *pw_gecos, *pw_dir, *pw_shell; long pw_expire; };
struct group_ { char *gr_name, *gr_passwd; u32 gr_gid; char **gr_mem; };
struct passwd_ *getpwuid(u32 uid);
struct group_ *getgrgid(u32 gid);
struct group_ *getgrnam(const char *n);
int getpwuid_r(u32 uid, struct passwd_ *p, char *b, size_t n, struct passwd_ **r);
int getgrgid_r(u32 gid, struct group_ *g, char *b, size_t n, struct group_ **r);
void setpwent(void);
void setgrent(void);
int getgrouplist(const char *name, int base, int *groups, int *ngroups);
int mbr_uuid_to_id(const u8 *uu, unsigned *id, int *type);
int mbr_uid_to_uuid(unsigned uid, u8 *uu);
int mbr_gid_to_uuid(unsigned gid, u8 *uu);
int mbr_check_membership(const u8 *user, const u8 *group, int *ismember);
int mbr_user_name_to_uuid(const char *name, u8 *uu);
int mbr_group_name_to_uuid(const char *name, u8 *uu);

/* nome do usuário/grupo, ou o número em texto (nouser != 0 com id desconhecido: NULL) */
const char *user_from_uid(u32 uid, int nouser) {
    static char b[16];
    struct passwd_ *p = getpwuid(uid);
    if (p && p->pw_name) return p->pw_name;
    if (nouser) return 0;
    snprintf(b, sizeof b, "%u", uid);
    return b;
}
const char *group_from_gid(u32 gid, int nogroup) {
    static char b[16];
    struct group_ *g = getgrgid(gid);
    if (g && g->gr_name) return g->gr_name;
    if (nogroup) return 0;
    snprintf(b, sizeof b, "%u", gid);
    return b;
}
struct passwd_ *getpwuuid(const u8 *uu) {
    unsigned id; int t;
    if (mbr_uuid_to_id(uu, &id, &t) || t != 0) return 0;
    return getpwuid(id);
}
struct group_ *getgruuid(const u8 *uu) {
    unsigned id; int t;
    if (mbr_uuid_to_id(uu, &id, &t) || t != 1) return 0;
    return getgrgid(id);
}
int getpwuuid_r(const u8 *uu, struct passwd_ *p, char *b, size_t n, struct passwd_ **r) {
    unsigned id; int t;
    *r = 0;
    if (mbr_uuid_to_id(uu, &id, &t) || t != 0) return 0;   /* não achou: 0 e *result NULL */
    return getpwuid_r(id, p, b, n, r);
}
int getgruuid_r(const u8 *uu, struct group_ *g, char *b, size_t n, struct group_ **r) {
    unsigned id; int t;
    *r = 0;
    if (mbr_uuid_to_id(uu, &id, &t) || t != 1) return 0;
    return getgrgid_r(id, g, b, n, r);
}
/* stayopen não muda nada: a base de usuários do mOS é lida inteira; 1 = sucesso */
int setpassent(int stayopen) { (void)stayopen; setpwent(); return 1; }
int setgroupent(int stayopen) { (void)stayopen; setgrent(); return 1; }
int getgrouplist_2(const char *name, u32 basegid, u32 **out);
int getgroupcount(const char *name, u32 basegid) {
    u32 *g = 0;
    int n = getgrouplist_2(name, basegid, &g);
    free(g);
    return n < 0 ? 0 : n;
}
/* lista alocada (o chamador libera); devolve o número de grupos ou -1 */
int getgrouplist_2(const char *name, u32 basegid, u32 **out) {
    int n = 16;
    int *g = malloc((size_t)n * sizeof *g);
    if (!g) return -1;
    while (getgrouplist(name, (int)basegid, g, &n) < 0) {
        int *ng = realloc(g, (size_t)n * 2 * sizeof *g);
        if (!ng) { free(g); return -1; }
        g = ng; n *= 2;
    }
    *out = (u32 *)g;
    return n;
}

/* ID_TYPE_*: UID 0, GID 1, SID 3, USERNAME 4, GROUPNAME 5, UUID 6, GROUP_NFS 7, USER_NFS 8, GSS_EXPORT_NAME 10,
 * X509_DN 11, KERBEROS 12 (membership.h). Só os que o mOS tem: id numérico, nome e o próprio UUID. */
int mbr_identifier_to_uuid(int type, const void *id, size_t size, u8 *uu) {
    if (!id || !uu) return 22;
    char nome[256];
    switch (type) {
    case 0: case 1:
        if (size < 4) return 22;
        return type == 0 ? mbr_uid_to_uuid(*(const u32 *)id, uu) : mbr_gid_to_uuid(*(const u32 *)id, uu);
    case 4: case 5: {
        /* size 0 ou -1: string terminada em NUL */
        size_t l = size && size != (size_t)-1 ? size : strlen(id);
        if (l >= sizeof nome) return 22;
        memcpy(nome, id, l); nome[l] = 0;
        return type == 4 ? mbr_user_name_to_uuid(nome, uu) : mbr_group_name_to_uuid(nome, uu);
    }
    case 6:
        if (size < 16) return 22;
        memcpy(uu, id, 16);
        return 0;
    default:
        return 45;   /* ENOTSUP: SID, Kerberos, X.509 e NFS não têm diretório no mOS */
    }
}
/* nt_sid_t: sid_kind (revisão), sid_authcount, sid_authority[6] (big-endian), sid_authorities[16] */
typedef struct { u8 sid_kind, sid_authcount, sid_authority[6]; u32 sid_authorities[16]; } nt_sid_t;
int mbr_sid_to_string(const nt_sid_t *sid, char *s) {
    if (!sid || !s || sid->sid_authcount > 16) return 22;
    u64 a = 0;
    for (int i = 0; i < 6; i++) a = (a << 8) | sid->sid_authority[i];
    int n = snprintf(s, 256, "S-%u-%llu", sid->sid_kind, (unsigned long long)a);
    for (int i = 0; i < sid->sid_authcount && n < 240; i++) n += snprintf(s + n, (size_t)(256 - n), "-%u", sid->sid_authorities[i]);
    return 0;
}
int mbr_string_to_sid(const char *s, nt_sid_t *sid) {
    if (!s || !sid || s[0] != 'S' || s[1] != '-') return 22;
    memset(sid, 0, sizeof *sid);
    char *e;
    unsigned long rev = strtoul(s + 2, &e, 10);
    if (e == s + 2 || *e != '-' || rev > 255) return 22;
    sid->sid_kind = (u8)rev;
    unsigned long long a = 0;
    const char *p = e + 1;
    while (*p >= '0' && *p <= '9') a = a * 10 + (unsigned)(*p++ - '0');
    if (a >> 48) return 22;
    for (int i = 5; i >= 0; i--) { sid->sid_authority[i] = (u8)a; a >>= 8; }
    while (*p == '-') {
        if (sid->sid_authcount == 16) return 22;
        unsigned long v = strtoul(p + 1, &e, 10);
        if (e == p + 1) return 22;
        sid->sid_authorities[sid->sid_authcount++] = (u32)v;
        p = e;
    }
    return *p ? 22 : 0;
}
/* SACL do serviço: grupo com.apple.access_<serviço>. Sem o grupo, ENOENT (o chamador trata como "sem restrição") */
int mbr_check_service_membership(const u8 *user, const char *svc, int *ismember) {
    char nome[256];
    u8 g[16];
    if (!user || !svc || !ismember) return 22;
    snprintf(nome, sizeof nome, "com.apple.access_%s", svc);
    if (!getgrnam(nome)) {
        if (!getgrnam("com.apple.access_all_services")) return 2;
        strlcpy(nome, "com.apple.access_all_services", sizeof nome);
    }
    if (mbr_group_name_to_uuid(nome, g) != 0) return 2;
    return mbr_check_membership(user, g, ismember);
}

/* ================================================================ portas reservadas */
/* sockaddr do macOS: sa_len, sa_family, ... (sin_port em +2, sin6_port em +2) */
static int prende_reservada(int sd, u8 *sa, u32 len, int *porta_ini) {
    int p = porta_ini && *porta_ini >= 512 && *porta_ini <= 1023 ? *porta_ini : 1023;
    for (int i = 0; i < 512; i++, p = p <= 512 ? 1023 : p - 1) {
        sa[2] = (u8)(p >> 8); sa[3] = (u8)p;
        if (bind(sd, sa, len) == 0) { if (porta_ini) *porta_ini = p; return 0; }
        if (cx_errno != 48 /* EADDRINUSE */) return -1;
    }
    cx_errno = 35;   /* EAGAIN: nenhuma porta livre */
    return -1;
}
int bindresvport_sa(int sd, void *sa) {
    u8 tmp[28];
    u8 *s = sa;
    if (!s) { memset(tmp, 0, sizeof tmp); tmp[0] = 16; tmp[1] = 2; s = tmp; }
    u32 len = s[1] == 30 ? 28 : 16;
    if (s[1] != 2 && s[1] != 30) { cx_errno = 47; return -1; }   /* EAFNOSUPPORT */
    s[0] = (u8)len;
    return prende_reservada(sd, s, len, 0);
}
int bindresvport(int sd, void *sin) { return bindresvport_sa(sd, sin); }
int rresvport_af(int *porta, int af) {
    if (af != 2 && af != 30) { cx_errno = 47; return -1; }
    int s = socket(af, 1 /* SOCK_STREAM */, 0);
    if (s < 0) return -1;
    u8 sa[28];
    memset(sa, 0, sizeof sa);
    sa[0] = af == 2 ? 16 : 28; sa[1] = (u8)af;
    if (prende_reservada(s, sa, sa[0], porta) != 0) { int e = cx_errno; close(s); cx_errno = e; return -1; }
    return s;
}
int rresvport(int *porta) { return rresvport_af(porta, 2); }

/* ================================================================ DNS: auxiliares de <arpa/nameser_compat.h> */
/* pula um nome comprimido (RFC 1035 4.1.4); devolve quantos bytes ele ocupa ou -1 */
int __dn_skipname(const u8 *p, const u8 *fim) {
    const u8 *ini = p;
    while (p < fim) {
        u8 n = *p++;
        if (n == 0) return (int)(p - ini);
        if ((n & 0xc0) == 0xc0) { if (p >= fim) return -1; return (int)(p + 1 - ini); }
        if (n & 0xc0) return -1;   /* rótulos estendidos não */
        p += n;
    }
    return -1;
}
u16 _getshort(const u8 *p) { return (u16)((p[0] << 8) | p[1]); }
u32 _getlong(const u8 *p) { return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | p[3]; }
