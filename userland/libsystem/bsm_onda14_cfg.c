/*
 * mOS libSystem — libbsm, parte 2: os arquivos de configuração de /etc/security (audit_event, audit_class,
 * audit_user, audit_control) lidos com o formato do OpenBSM, as máscaras de classe (getauditflagsbin/char,
 * au_preselect, au_user_mask, getfauditflags), os embrulhos do auditon() (audit_get_X e audit_set_X), o estado da
 * auditoria (au_get_state, au_notify_X, cannot_audit), as gravações prontas (audit_submit, audit_write e variantes), o terminal
 * (audit_set_terminal_id e _ex), audit_token_to_au32 e o dispositivo de sessões (au_sdev_X).
 * O mOS não tem o subsistema de auditoria: auditon() falha com ENOSYS e o erro sobe como no macOS; o estado fica
 * "sem auditoria" (AUC_NOAUDIT) e audit_submit não grava nada, que é o que o OpenBSM faz sem o kernel de auditoria.
 * Sem os arquivos de /etc/security, as consultas devolvem NULL/-2 com o errno do fopen, como no Mac sem o arquivo.
 */
#include "bsm_onda14.h"

unsigned geteuid(void);
unsigned getegid(void);
unsigned getuid(void);
unsigned getgid(void);
int getpid(void);
int fstat(int fd, void *st);
int stat(const char *p, void *st);
int sysctl(int *name, unsigned namelen, void *old, bsize *oldlen, void *nw, bsize newlen);
int open(const char *path, int flags, ...);
int close(int fd);
int fcntl(int fd, int cmd, ...);
BFILE *fdopen(int fd, const char *mode);
token_t *au_to_subject32(au_id_t, bu32, bu32, bu32, bu32, int, au_asid_t, au_tid_t *);
token_t *au_to_subject32_ex(au_id_t, bu32, bu32, bu32, bu32, int, au_asid_t, au_tid_addr_t *);
token_t *au_to_me(void);
token_t *au_to_text(const char *);
token_t *au_to_return32(char status, bu32 ret);
void au_free_token(token_t *);
int au_open(void);
int au_write(int d, token_t *m);
int au_close(int d, int keep, short event);
bu8 au_errno_to_bsm(int e);
int au_read_rec(BFILE *fp, bu8 **buf);
typedef struct { bu32 val[8]; } audit_token_t;
bu32 audit_token_to_auid(audit_token_t t);
bu32 audit_token_to_euid(audit_token_t t);
bu32 audit_token_to_egid(audit_token_t t);
bu32 audit_token_to_ruid(audit_token_t t);
bu32 audit_token_to_rgid(audit_token_t t);
int audit_token_to_pid(audit_token_t t);
int audit_token_to_asid(audit_token_t t);

static int trava_cfg;
static void trava(void) { while (__atomic_exchange_n(&trava_cfg, 1, __ATOMIC_ACQUIRE)) { } }
static void destrava(void) { __atomic_store_n(&trava_cfg, 0, __ATOMIC_RELEASE); }

/* ======================================================================== auditon() */
int audit_get_car(char *path, bsize sz) { return auditon(A_GETCAR, path, (int)sz); }
int audit_get_class(au_evclass_map_t *m, bsize sz) { return auditon(A_GETCLASS, m, (int)sz); }
int audit_set_class(au_evclass_map_t *m, bsize sz) { return auditon(A_SETCLASS, m, (int)sz); }
int audit_get_cond(int *cond) { return auditon(A_GETCOND, cond, (int)sizeof *cond); }
int audit_set_cond(int *cond) { return auditon(A_SETCOND, cond, (int)sizeof *cond); }
int audit_get_cwd(char *path, bsize sz) { return auditon(A_GETCWD, path, (int)sz); }
int audit_get_fsize(au_fstat_t *f, bsize sz) { return auditon(A_GETFSIZE, f, (int)sz); }
int audit_set_fsize(au_fstat_t *f, bsize sz) { return auditon(A_SETFSIZE, f, (int)sz); }
int audit_get_kmask(au_mask_t *m, bsize sz) { return auditon(A_GETKMASK, m, (int)sz); }
int audit_set_kmask(au_mask_t *m, bsize sz) { return auditon(A_SETKMASK, m, (int)sz); }
int audit_get_kaudit(auditinfo_addr_t *a, bsize sz) { return auditon(A_GETKAUDIT, a, (int)sz); }
int audit_set_kaudit(auditinfo_addr_t *a, bsize sz) { return auditon(A_SETKAUDIT, a, (int)sz); }
int audit_set_pmask(auditpinfo_t *a, bsize sz) { return auditon(A_SETPMASK, a, (int)sz); }
int audit_get_pinfo(auditpinfo_t *a, bsize sz) { return auditon(A_GETPINFO, a, (int)sz); }
int audit_get_pinfo_addr(auditpinfo_addr_t *a, bsize sz) { return auditon(A_GETPINFO_ADDR, a, (int)sz); }
int audit_get_policy(int *p) { return auditon(A_GETPOLICY, p, (int)sizeof *p); }
int audit_set_policy(int *p) { return auditon(A_SETPOLICY, p, (int)sizeof *p); }
int audit_get_qctrl(au_qctrl_t *q, bsize sz) { return auditon(A_GETQCTRL, q, (int)sz); }
int audit_set_qctrl(au_qctrl_t *q, bsize sz) { return auditon(A_SETQCTRL, q, (int)sz); }
int audit_get_sflags(bu64 *f) { return auditon(A_GETSFLAGS, f, (int)sizeof *f); }
int audit_set_sflags(bu64 f) { return auditon(A_SETSFLAGS, &f, (int)sizeof f); }
int audit_get_sinfo_addr(auditinfo_addr_t *a, bsize sz) { return auditon(A_GETSINFO_ADDR, a, (int)sz); }
int audit_get_stat(au_stat_t *s, bsize sz) { return auditon(A_GETSTAT, s, (int)sz); }
int audit_set_stat(au_stat_t *s, bsize sz) { return auditon(A_SETSTAT, s, (int)sz); }
int audit_send_trigger(int *trigger) { return auditon(A_SENDTRIGGER, trigger, (int)sizeof *trigger); }
int audit_get_ctlmode(au_ctlmode_t *m, bsize sz) { return auditon(A_GETCTLMODE, m, (int)sz); }
int audit_get_expire_after(au_expire_after_t *e, bsize sz) { return auditon(A_GETEXPAFTER, e, (int)sz); }
/* as máscaras de flags de sessão saíram do macOS ("no longer implemented"): -1 com ENOSYS, medido no Mac */
int audit_get_sflags_mask(const char *which, bu64 *mask) { (void)which; (void)mask; BERRNO = B_ENOSYS; return -1; }
int audit_set_sflags_mask(const char *which, bu64 mask) { (void)which; (void)mask; BERRNO = B_ENOSYS; return -1; }
int getacsflagsmask(const char *which, char *s, bsize len) { (void)which; (void)s; (void)len; BERRNO = B_ENOSYS; return -1; }

/* ======================================================================== estado da auditoria */
#define NOTIFY_STATUS_OK 0
#define NOTIFY_STATUS_FAILED 1000000
#define AU_UNIMPL (NOTIFY_STATUS_FAILED + 1)
static int bsm_cond_ok, bsm_cond = AUC_UNSET;
bu32 au_notify_initialize(void) {
    int c;
    if (auditon(A_GETCOND, &c, (int)sizeof c) != 0) return BERRNO == B_ENOSYS ? AU_UNIMPL : NOTIFY_STATUS_FAILED;
    bsm_cond = c;
    bsm_cond_ok = 1;
    return NOTIFY_STATUS_OK;
}
int au_notify_terminate(void) {
    if (!bsm_cond_ok) return -1;
    bsm_cond_ok = 0;
    return 0;
}
int au_get_state(void) {
    if (!bsm_cond_ok) {
        bu32 s = au_notify_initialize();
        if (s == AU_UNIMPL) return AUC_NOAUDIT;          /* sem o kernel de auditoria */
        if (s != NOTIFY_STATUS_OK) return AUC_AUDITING;  /* sem como saber: o macOS supõe ligada */
    } else {
        int c;
        if (auditon(A_GETCOND, &c, (int)sizeof c) == 0) bsm_cond = c;
    }
    return bsm_cond;
}
int cannot_audit(int val) { (void)val; return au_get_state() == AUC_AUDITING ? 0 : 1; }

/* ======================================================================== arquivos de /etc/security */
static char *corta_nl(char *s) {
    bsize n = strlen(s);
    while (n && (s[n - 1] == '\n' || s[n - 1] == '\r')) s[--n] = 0;
    return s;
}
/* separa a linha em até n campos por ':' juntando os separadores seguidos ("a::b" dá dois campos), como o
 * OpenBSM do macOS lê esses arquivos (medido: "43082:AUE_RTPRIO::rtprio(2):pc" sai com a descrição rtprio(2)) */
static int campos(char *linha, char **c, int n) {
    int k = 0;
    char *p = linha;
    while (k < n) {
        while (*p == ':') p++;
        if (!*p) break;
        c[k++] = p;
        while (*p && *p != ':') p++;
        if (*p) *p++ = 0;
    }
    return k;
}
/* comentário: pula; nos arquivos de eventos, classes e usuários uma linha em branco ou sem os campos encerra a
 * leitura (o macOS para ali: medido com a linha vazia do audit_event, que esconde os eventos depois dela) */
static int linha_util(const char *s) { return s[0] && s[0] != '#'; }
static int comentario(const char *s) { return s[0] == '#'; }

/* ---- audit_class: "0x00000001:fr:file read" */
static BFILE *fp_class;
static char cl_nome[AU_CLASS_NAME_MAX], cl_desc[AU_CLASS_DESC_MAX];
static struct au_class_ent cl_ent = {cl_nome, 0, cl_desc};
static struct au_class_ent *class_de_linha(struct au_class_ent *c, char *linha) {
    char *f[3];
    if (campos(linha, f, 3) != 3) return 0;
    c->ac_class = (au_class_t)strtoul(f[0], 0, 0);
    strlcpy(c->ac_name, f[1], AU_CLASS_NAME_MAX);
    strlcpy(c->ac_desc, f[2], AU_CLASS_DESC_MAX);
    return c;
}
static struct au_class_ent *class_prox(struct au_class_ent *c) {
    char linha[AU_LINE_MAX];
    if (!fp_class && !(fp_class = fopen(AUDIT_CLASS_FILE, "r"))) return 0;
    while (fgets(linha, sizeof linha, fp_class)) {
        corta_nl(linha);
        if (comentario(linha)) continue;
        return class_de_linha(c, linha);
    }
    return 0;
}
static void class_volta(void) { if (fp_class) rewind(fp_class); }
void setauclass(void) { trava(); class_volta(); destrava(); }
void endauclass(void) { trava(); if (fp_class) { fclose(fp_class); fp_class = 0; } destrava(); }
struct au_class_ent *getauclassent_r(struct au_class_ent *c) {
    if (!c || !c->ac_name || !c->ac_desc) return 0;
    trava(); struct au_class_ent *r = class_prox(c); destrava();
    return r;
}
struct au_class_ent *getauclassent(void) { return getauclassent_r(&cl_ent); }
struct au_class_ent *getauclassnam_r(struct au_class_ent *c, const char *name) {
    if (!c || !name) return 0;
    trava();
    class_volta();
    struct au_class_ent *r;
    while ((r = class_prox(c)) && strcmp(r->ac_name, name)) { }
    destrava();
    return r;
}
struct au_class_ent *getauclassnam(const char *name) { return getauclassnam_r(&cl_ent, name); }
struct au_class_ent *getauclassnum_r(struct au_class_ent *c, au_class_t n) {
    if (!c) return 0;
    trava();
    class_volta();
    struct au_class_ent *r;
    while ((r = class_prox(c)) && r->ac_class != n) { }
    destrava();
    return r;
}
struct au_class_ent *getauclassnum(au_class_t n) { return getauclassnum_r(&cl_ent, n); }

/* ---- máscaras: "lo,+ad,-fr,^-lo" */
int getauditflagsbin(char *auditstr, au_mask_t *masks) {
    if (!auditstr || !masks) { BERRNO = B_EINVAL; return -1; }
    masks->am_success = masks->am_failure = 0;
    char buf[MAX_AUDITSTRING_LEN * 2];
    strlcpy(buf, auditstr, sizeof buf);               /* o macOS escreve na string; aqui trabalha-se na cópia */
    char nome[AU_CLASS_NAME_MAX], desc[AU_CLASS_DESC_MAX];
    struct au_class_ent c = {nome, 0, desc};
    for (char *p = buf; *p;) {
        char *item = p;
        while (*p && *p != ',') p++;
        if (*p) *p++ = 0;
        if (!*item) continue;
        int tira = 0, sel = AU_PRS_BOTH;
        if (*item == '^') { tira = 1; item++; }
        if (*item == '+') { sel = AU_PRS_SUCCESS; item++; }
        else if (*item == '-') { sel = AU_PRS_FAILURE; item++; }
        if (!getauclassnam_r(&c, item)) return -1;
        if (tira) {
            if (sel & AU_PRS_SUCCESS) masks->am_success &= ~c.ac_class;
            if (sel & AU_PRS_FAILURE) masks->am_failure &= ~c.ac_class;
        } else {
            if (sel & AU_PRS_SUCCESS) masks->am_success |= c.ac_class;
            if (sel & AU_PRS_FAILURE) masks->am_failure |= c.ac_class;
        }
    }
    return 0;
}
/* as classes da máscara (sucesso ou falha) na ordem do audit_class; verbose = a descrição em vez do nome */
int getauditflagschar(char *auditstr, au_mask_t *masks, int verbose) {
    if (!auditstr || !masks) { BERRNO = B_EINVAL; return -1; }
    char nome[AU_CLASS_NAME_MAX], desc[AU_CLASS_DESC_MAX];
    struct au_class_ent c = {nome, 0, desc};
    bsize used = 0;
    trava();
    class_volta();
    if (!fp_class && !(fp_class = fopen(AUDIT_CLASS_FILE, "r"))) { destrava(); return -1; }
    /* sem nenhuma classe na máscara o texto fica como estava, como no macOS (medido) */
    while (class_prox(&c)) {
        if (!c.ac_class) continue;
        if ((masks->am_success & c.ac_class) != c.ac_class && (masks->am_failure & c.ac_class) != c.ac_class) continue;
        const char *t = verbose ? c.ac_desc : c.ac_name;
        if (used) auditstr[used++] = ',';
        bsize l = strlen(t);
        memcpy(auditstr + used, t, l);
        used += l;
        auditstr[used] = 0;
    }
    destrava();
    return 0;
}

/* ---- audit_event: "1:AUE_EXIT:exit(2):pc" */
static BFILE *fp_event;
static char ev_nome[AU_EVENT_NAME_MAX], ev_desc[AU_EVENT_DESC_MAX];
static struct au_event_ent ev_ent = {0, ev_nome, ev_desc, 0};
static struct au_event_ent *event_prox(struct au_event_ent *e) {
    char linha[AU_LINE_MAX];
    if (!fp_event && !(fp_event = fopen(AUDIT_EVENT_FILE, "r"))) return 0;
    while (fgets(linha, sizeof linha, fp_event)) {
        corta_nl(linha);
        if (comentario(linha)) continue;
        char *f[4];
        if (campos(linha, f, 4) != 4) return 0;
        e->ae_number = (au_event_t)strtoul(f[0], 0, 10);
        strlcpy(e->ae_name, f[1], AU_EVENT_NAME_MAX);
        strlcpy(e->ae_desc, f[2], AU_EVENT_DESC_MAX);
        /* a classe do evento é a máscara de sucesso das classes listadas; destrava para ler o audit_class */
        au_mask_t m = {0, 0};
        destrava();
        int ok = getauditflagsbin(f[3], &m) == 0;
        trava();
        e->ae_class = ok ? m.am_success : 0;
        return e;
    }
    return 0;
}
static void event_volta(void) { if (fp_event) rewind(fp_event); }
void setauevent(void) { trava(); event_volta(); destrava(); }
void endauevent(void) { trava(); if (fp_event) { fclose(fp_event); fp_event = 0; } destrava(); }
struct au_event_ent *getauevent_r(struct au_event_ent *e) {
    if (!e || !e->ae_name || !e->ae_desc) return 0;
    trava(); struct au_event_ent *r = event_prox(e); destrava();
    return r;
}
struct au_event_ent *getauevent(void) { return getauevent_r(&ev_ent); }
struct au_event_ent *getauevnam_r(struct au_event_ent *e, const char *name) {
    if (!e || !name) return 0;
    trava();
    event_volta();
    struct au_event_ent *r;
    while ((r = event_prox(e)) && strcmp(r->ae_name, name)) { }
    destrava();
    return r;
}
struct au_event_ent *getauevnam(const char *name) { return getauevnam_r(&ev_ent, name); }
struct au_event_ent *getauevnum_r(struct au_event_ent *e, au_event_t n) {
    if (!e) return 0;
    trava();
    event_volta();
    struct au_event_ent *r;
    while ((r = event_prox(e)) && r->ae_number != n) { }
    destrava();
    return r;
}
struct au_event_ent *getauevnum(au_event_t n) { return getauevnum_r(&ev_ent, n); }
au_event_t *getauevnonam_r(au_event_t *ev, const char *name) {
    char nome[AU_EVENT_NAME_MAX], desc[AU_EVENT_DESC_MAX];
    struct au_event_ent e = {0, nome, desc, 0};
    if (!ev || !getauevnam_r(&e, name)) return 0;
    *ev = e.ae_number;
    return ev;
}
au_event_t *getauevnonam(const char *name) {
    static au_event_t ev;
    return getauevnonam_r(&ev, name);
}

/* au_preselect: a classe do evento contra a máscara; o cache guarda a tabela de eventos inteira */
typedef struct { au_event_t n; au_class_t c; } ev_cache_t;
static ev_cache_t *ev_cache;
static int ev_cache_n, ev_cache_ok;
static int cache_carrega(void) {
    char nome[AU_EVENT_NAME_MAX], desc[AU_EVENT_DESC_MAX];
    struct au_event_ent e = {0, nome, desc, 0};
    free(ev_cache); ev_cache = 0; ev_cache_n = 0; ev_cache_ok = 0;
    int cap = 0;
    setauevent();
    while (getauevent_r(&e)) {
        if (ev_cache_n == cap) {
            cap = cap ? cap * 2 : 256;
            ev_cache_t *n = realloc(ev_cache, (bsize)cap * sizeof *n);
            if (!n) { free(ev_cache); ev_cache = 0; ev_cache_n = 0; return -1; }
            ev_cache = n;
        }
        ev_cache[ev_cache_n].n = e.ae_number;
        ev_cache[ev_cache_n].c = e.ae_class;
        ev_cache_n++;
    }
    if (!ev_cache_n) return -1;
    ev_cache_ok = 1;
    return 0;
}
int au_preselect(au_event_t event, au_mask_t *mask_p, int sorf, int flag) {
    if (!mask_p) return -1;
    if (flag == AU_PRS_REREAD || !ev_cache_ok) if (cache_carrega() != 0) return -1;
    au_class_t ef = 0;
    if (sorf & AU_PRS_SUCCESS) ef |= mask_p->am_success;
    if (sorf & AU_PRS_FAILURE) ef |= mask_p->am_failure;
    for (int i = 0; i < ev_cache_n; i++) if (ev_cache[i].n == event) return (ev_cache[i].c & ef) ? 1 : 0;
    return -1;
}

/* ---- audit_user: "root:lo:no" */
static BFILE *fp_user;
static char us_nome[AU_USER_NAME_MAX];
static struct au_user_ent us_ent = {us_nome, {0, 0}, {0, 0}};
static struct au_user_ent *user_prox(struct au_user_ent *u) {
    char linha[AU_LINE_MAX];
    if (!fp_user && !(fp_user = fopen(AUDIT_USER_FILE, "r"))) return 0;
    while (fgets(linha, sizeof linha, fp_user)) {
        corta_nl(linha);
        if (comentario(linha)) continue;
        char *f[3];
        if (campos(linha, f, 3) != 3) return 0;
        strlcpy(u->au_name, f[0], AU_USER_NAME_MAX);
        destrava();
        int ok = getauditflagsbin(f[1], &u->au_always) == 0 && getauditflagsbin(f[2], &u->au_never) == 0;
        trava();
        return ok ? u : 0;
    }
    return 0;
}
static void user_volta(void) { if (fp_user) rewind(fp_user); }
void setauuser(void) { trava(); user_volta(); destrava(); }
void endauuser(void) { trava(); if (fp_user) { fclose(fp_user); fp_user = 0; } destrava(); }
struct au_user_ent *getauuserent_r(struct au_user_ent *u) {
    if (!u || !u->au_name) return 0;
    trava(); struct au_user_ent *r = user_prox(u); destrava();
    return r;
}
struct au_user_ent *getauuserent(void) { return getauuserent_r(&us_ent); }
struct au_user_ent *getauusernam_r(struct au_user_ent *u, const char *name) {
    if (!u || !name) return 0;
    trava();
    user_volta();
    struct au_user_ent *r;
    while ((r = user_prox(u)) && strcmp(r->au_name, name)) { }
    destrava();
    return r;
}
struct au_user_ent *getauusernam(const char *name) { return getauusernam_r(&us_ent, name); }

/* ---- audit_control: "chave:valor" */
static BFILE *fp_ctl;
static int ctl_dir_pos;                                 /* quantas entradas "dir" o getacdir já devolveu */
static int ctl_abre(void) {
    if (fp_ctl) { rewind(fp_ctl); return 0; }
    fp_ctl = fopen(AUDIT_CONTROL_FILE, "r");
    return fp_ctl ? 0 : -1;
}
/* procura a n-ésima entrada da chave; -1 = sem arquivo, 0 = achou (em out), 1 = não tem */
static int ctl_busca(const char *chave, int n, char *out, bsize cap) {
    char linha[AU_LINE_MAX];
    if (ctl_abre() != 0) return -1;
    while (fgets(linha, sizeof linha, fp_ctl)) {
        corta_nl(linha);
        if (!linha_util(linha)) continue;
        char *v = strchr(linha, ':');
        if (!v) continue;
        *v++ = 0;
        if (strcmp(linha, chave)) continue;
        if (n-- > 0) continue;
        strlcpy(out, v, cap);
        return 0;
    }
    return 1;
}
void setac(void) { trava(); ctl_dir_pos = 0; if (fp_ctl) rewind(fp_ctl); destrava(); }
void endac(void) { trava(); ctl_dir_pos = 0; if (fp_ctl) { fclose(fp_ctl); fp_ctl = 0; } destrava(); }
/* 0 = ok, -1 = não tem (fim), -2 = erro no arquivo, -3 = não coube */
static int ctl_texto(const char *chave, char *s, bsize len) {
    char v[AU_LINE_MAX];
    trava();
    int r = ctl_busca(chave, 0, v, sizeof v);
    destrava();
    if (r < 0) return -2;
    if (r > 0) return -1;
    if (strlen(v) >= len) return -3;
    strlcpy(s, v, len);
    return 0;
}
int getacdir(char *name, int len) {
    char v[AU_LINE_MAX];
    trava();
    int r = ctl_busca("dir", ctl_dir_pos, v, sizeof v);
    if (r == 0) ctl_dir_pos++;
    destrava();
    if (r < 0) return -2;
    if (r > 0) return -1;
    if ((int)strlen(v) >= len) return -3;
    strlcpy(name, v, (bsize)len);
    return 0;
}
int getacflg(char *s, int len) { return ctl_texto("flags", s, (bsize)len); }
int getacna(char *s, int len) { return ctl_texto("naflags", s, (bsize)len); }
int getacpol(char *s, bsize len) { return ctl_texto("policy", s, len); }
int getachost(char *s, bsize len) { return ctl_texto("host", s, len); }
int getacmin(int *min_val) {
    char v[64];
    int r = ctl_texto("minfree", v, sizeof v);
    if (r == -3) return -2;
    if (r) return r;
    *min_val = (int)strtol(v, 0, 10);
    return 0;
}
/* "10M", "2G": tamanho com sufixo B/K/M/G/T */
static int tam_de(const char *s, bu64 *out) {
    char *e;
    bu64 v = strtoul(s, &e, 10);
    if (e == s) return -1;
    switch (*e) {
    case 0: case 'B': case 'b': break;
    case 'K': case 'k': v <<= 10; break;
    case 'M': case 'm': v <<= 20; break;
    case 'G': case 'g': v <<= 30; break;
    case 'T': case 't': v <<= 40; break;
    default: return -1;
    }
    *out = v;
    return 0;
}
int getacfilesz(bsize *size_val) {
    char v[64];
    int r = ctl_texto("filesz", v, sizeof v);
    if (r == -3) return -2;
    if (r) return r;
    bu64 t;
    if (tam_de(v, &t) != 0) { BERRNO = B_EINVAL; return -1; }
    if (t && t < 512 * 1024) { BERRNO = B_EINVAL; return -1; }   /* MIN_AUDIT_FILE_SIZE */
    *size_val = (bsize)t;
    return 0;
}
/* "expire-after:10M AND 1d": tamanho (B/K/M/G) e idade (s/h/d/y), com AND ou OR */
int getacexpire(int *andflg, long *age, bsize *size) {
    char v[AU_LINE_MAX];
    int r = ctl_texto("expire-after", v, sizeof v);
    if (r == -3 || r == -2) return -2;
    if (r == -1) { if (age) *age = 0; if (size) *size = 0; if (andflg) *andflg = 0; return 1; }
    long a = 0; bu64 s = 0; int e = 0;
    for (char *p = v; *p;) {
        while (*p == ' ' || *p == '\t') p++;
        if (!*p) break;
        char *w = p;
        while (*p && *p != ' ' && *p != '\t') p++;
        if (*p) *p++ = 0;
        if (!strcasecmp(w, "and")) { e = 1; continue; }
        if (!strcasecmp(w, "or")) { e = 0; continue; }
        char *fim;
        unsigned long n = strtoul(w, &fim, 10);
        if (fim == w) { BERRNO = B_EINVAL; return -1; }
        switch (*fim) {
        case 's': case 'S': a = (long)n; break;
        case 'h': case 'H': a = (long)n * 3600; break;
        case 'd': case 'D': a = (long)n * 86400; break;
        case 'y': case 'Y': a = (long)n * 31536000; break;
        default: if (tam_de(w, &s) != 0) { BERRNO = B_EINVAL; return -1; }
        }
    }
    if (andflg) *andflg = e;
    if (age) *age = a;
    if (size) *size = (bsize)s;
    return 0;
}

/* a máscara do usuário: a do sistema (flags do audit_control) mais o "always" menos o "never" do audit_user */
int au_user_mask(char *username, au_mask_t *mask_p) {
    char s[MAX_AUDITSTRING_LEN];
    if (!username || !mask_p) return -1;
    if (getacflg(s, sizeof s) != 0) { if (!BERRNO) BERRNO = B_ENOENT; return -1; }
    if (getauditflagsbin(s, mask_p) != 0) return -1;
    char nome[AU_USER_NAME_MAX];
    struct au_user_ent u = {nome, {0, 0}, {0, 0}};
    if (getauusernam_r(&u, username)) {
        mask_p->am_success |= u.au_always.am_success; mask_p->am_failure |= u.au_always.am_failure;
        mask_p->am_success &= ~u.au_never.am_success; mask_p->am_failure &= ~u.au_never.am_failure;
    }
    return 0;
}
int getfauditflags(au_mask_t *usremask, au_mask_t *usrdmask, au_mask_t *lastmask) {
    char s[MAX_AUDITSTRING_LEN];
    if (!usremask || !usrdmask || !lastmask) return -1;
    lastmask->am_success = lastmask->am_failure = 0;
    au_mask_t m;
    if (getacflg(s, sizeof s) == 0 && getauditflagsbin(s, &m) == 0) *lastmask = m;
    lastmask->am_success |= usremask->am_success; lastmask->am_failure |= usremask->am_failure;
    lastmask->am_success &= ~usrdmask->am_success; lastmask->am_failure &= ~usrdmask->am_failure;
    return 0;
}

/* ======================================================================== terminal e token */
/* a porta é o st_rdev da entrada padrão (ou do /dev/console sem ela); a máquina é o kern.hostid */
static int term_porta(bdev_t *p) {
    bu8 st[144];
    if (!p) return kAUBadParamErr;
    if (fstat(0, st) != 0) {
        if (BERRNO != B_EBADF) return kAUStatErr;
        if (stat("/dev/console", st) != 0) return kAUStatErr;
    }
    memcpy(p, st + 24, 4);                              /* st_rdev da struct stat do macOS */
    return kAUNoErr;
}
static int term_host(bu32 *m) {
    int nome[2] = {1 /* CTL_KERN */, 11 /* KERN_HOSTID */};
    bsize l = sizeof *m;
    if (!m) return kAUBadParamErr;
    *m = 0;
    if (sysctl(nome, 2, m, &l, 0, 0) != 0) return kAUSysctlErr;
    return kAUNoErr;
}
int audit_set_terminal_id(au_tid_t *tid) {
    if (!tid) return kAUBadParamErr;
    int r = term_porta(&tid->port);
    return r != kAUNoErr ? r : term_host(&tid->machine);
}
int audit_set_terminal_id_ex(au_tid_addr_t *tid) {
    if (!tid) return kAUBadParamErr;
    int r = term_porta(&tid->at_port);
    return r != kAUNoErr ? r : term_host(&tid->at_addr[0]);
}
/* a porta do terminal vem do val[7] do token, como no macOS (medido); a máquina fica 0 */
void audit_token_to_au32(audit_token_t t, bu32 *auidp, bu32 *euidp, bu32 *egidp, bu32 *ruidp, bu32 *rgidp,
                         int *pidp, au_asid_t *asidp, au_tid_t *tidp) {
    if (auidp) *auidp = audit_token_to_auid(t);
    if (euidp) *euidp = audit_token_to_euid(t);
    if (egidp) *egidp = audit_token_to_egid(t);
    if (ruidp) *ruidp = audit_token_to_ruid(t);
    if (rgidp) *rgidp = audit_token_to_rgid(t);
    if (pidp) *pidp = audit_token_to_pid(t);
    if (asidp) *asidp = audit_token_to_asid(t);
    if (tidp) { tidp->port = (bdev_t)t.val[7]; tidp->machine = 0; }
}

/* ======================================================================== gravações prontas */
int audit_write(short event_code, token_t *subject, token_t *misctok, char retval, int errcode) {
    int d = au_open();
    if (d < 0) { au_free_token(subject); au_free_token(misctok); return kAUOpenErr; }
    if (subject && au_write(d, subject) != 0) {
        au_free_token(subject); au_free_token(misctok); au_close(d, AU_TO_NO_WRITE, event_code);
        return kAUWriteSubjectTokErr;
    }
    if (misctok && au_write(d, misctok) != 0) {
        au_free_token(misctok); au_close(d, AU_TO_NO_WRITE, event_code);
        return kAUWriteCallerTokErr;
    }
    token_t *rt = au_to_return32(retval, (bu32)errcode);
    if (!rt) { au_close(d, AU_TO_NO_WRITE, event_code); return kAUMakeReturnTokErr; }
    if (au_write(d, rt) != 0) { au_free_token(rt); au_close(d, AU_TO_NO_WRITE, event_code); return kAUWriteReturnTokErr; }
    if (au_close(d, AU_TO_WRITE, event_code) < 0) return kAUCloseErr;
    return kAUNoErr;
}
int audit_write_success(short ev, token_t *tok, au_id_t auid, bu32 euid, bu32 egid, bu32 ruid, bu32 rgid, int pid,
                        au_asid_t sid, au_tid_t *tid) {
    token_t *s = au_to_subject32(auid, euid, egid, ruid, rgid, pid, sid, tid);
    if (!s) { au_free_token(tok); return kAUMakeSubjectTokErr; }
    return audit_write(ev, s, tok, 0, 0);
}
int audit_write_success_ex(short ev, token_t *tok, au_id_t auid, bu32 euid, bu32 egid, bu32 ruid, bu32 rgid, int pid,
                           au_asid_t sid, au_tid_addr_t *tid) {
    token_t *s = au_to_subject32_ex(auid, euid, egid, ruid, rgid, pid, sid, tid);
    if (!s) { au_free_token(tok); return kAUMakeSubjectTokErr; }
    return audit_write(ev, s, tok, 0, 0);
}
int audit_write_success_self(short ev, token_t *tok) {
    token_t *s = au_to_me();
    if (!s) { au_free_token(tok); return kAUMakeSubjectTokErr; }
    return audit_write(ev, s, tok, 0, 0);
}
static int falha_com(short ev, token_t *s, char *errmsg, int errret) {
    if (!s) return kAUMakeSubjectTokErr;
    token_t *t = au_to_text(errmsg ? errmsg : "");
    if (!t) { au_free_token(s); return kAUMakeTextTokErr; }
    return audit_write(ev, s, t, -1, errret);
}
int audit_write_failure(short ev, char *errmsg, int errret, au_id_t auid, bu32 euid, bu32 egid, bu32 ruid, bu32 rgid,
                        int pid, au_asid_t sid, au_tid_t *tid) {
    return falha_com(ev, au_to_subject32(auid, euid, egid, ruid, rgid, pid, sid, tid), errmsg, errret);
}
int audit_write_failure_ex(short ev, char *errmsg, int errret, au_id_t auid, bu32 euid, bu32 egid, bu32 ruid,
                           bu32 rgid, int pid, au_asid_t sid, au_tid_addr_t *tid) {
    return falha_com(ev, au_to_subject32_ex(auid, euid, egid, ruid, rgid, pid, sid, tid), errmsg, errret);
}
int audit_write_failure_self(short ev, char *errmsg, int errret) { return falha_com(ev, au_to_me(), errmsg, errret); }
/* não atribuível: auid, ruid, rgid e sessão ficam -1 */
int audit_write_failure_na(short ev, char *errmsg, int errret, bu32 euid, bu32 egid, int pid, au_tid_t *tid) {
    return audit_write_failure(ev, errmsg, errret, (au_id_t)-1, euid, egid, (bu32)-1, (bu32)-1, pid, -1, tid);
}
int audit_write_failure_na_ex(short ev, char *errmsg, int errret, bu32 euid, bu32 egid, int pid, au_tid_addr_t *tid) {
    return audit_write_failure_ex(ev, errmsg, errret, (au_id_t)-1, euid, egid, (bu32)-1, (bu32)-1, pid, -1, tid);
}

/* audit_submit: sujeito do processo, o texto formatado e o retorno; sem o kernel de auditoria (ENOSYS) ou com a
 * auditoria desligada, não grava e devolve 0, como o OpenBSM */
int audit_submit(short au_event, au_id_t auid, char status, int reterr, const char *fmt, ...) {
    int cond;
    if (auditon(A_GETCOND, &cond, (int)sizeof cond) != 0) {
        if (BERRNO == B_ENOSYS) return 0;
        return -1;
    }
    if (cond == AUC_NOAUDIT) return 0;
    auditinfo_addr_t aia;
    if (getaudit_addr(&aia, (int)sizeof aia) != 0) return -1;
    int d = au_open();
    if (d < 0) return -1;
    token_t *t = au_to_subject32_ex(auid, geteuid(), getegid(), getuid(), getgid(), getpid(), aia.ai_asid, &aia.ai_termid);
    if (!t || au_write(d, t) != 0) { int e = BERRNO; au_free_token(t); au_close(d, AU_TO_NO_WRITE, au_event); BERRNO = e; return -1; }
    if (fmt) {
        char texto[MAX_AUDITSTRING_LEN];
        va_list ap;
        va_start(ap, fmt);
        vsnprintf(texto, sizeof texto, fmt, ap);
        va_end(ap);
        t = au_to_text(texto);
        if (!t || au_write(d, t) != 0) { int e = BERRNO; au_free_token(t); au_close(d, AU_TO_NO_WRITE, au_event); BERRNO = e; return -1; }
    }
    t = au_to_return32((char)au_errno_to_bsm(status), (bu32)reterr);
    if (!t || au_write(d, t) != 0) { int e = BERRNO; au_free_token(t); au_close(d, AU_TO_NO_WRITE, au_event); BERRNO = e; return -1; }
    if (au_close(d, AU_TO_WRITE, au_event) == -1) return -1;
    return 0;
}

/* ======================================================================== /dev/auditsessions */
#define AUDIT_SDEV_PATH "/dev/auditsessions"
#define AU_SDEVF_NONBLOCK 0x00000001
#define AU_SDEVF_ALLSESSIONS 0x00010000
au_sdev_handle_t *au_sdev_open(int flags) {
    int fd = open(AUDIT_SDEV_PATH, 0 /* O_RDONLY */);
    if (fd < 0) return 0;                               /* sem o dispositivo: NULL com o errno do open */
    if (flags & AU_SDEVF_NONBLOCK) {
        int fl = fcntl(fd, 3 /* F_GETFL */);
        if (fl < 0 || fcntl(fd, 4 /* F_SETFL */, fl | 0x4 /* O_NONBLOCK */) < 0) { int e = BERRNO; close(fd); BERRNO = e; return 0; }
    }
    au_sdev_handle_t *h = calloc(1, sizeof *h);
    if (!h) { close(fd); BERRNO = B_ENOMEM; return 0; }
    h->ash_fp = fdopen(fd, "r");
    if (!h->ash_fp) { int e = BERRNO; close(fd); free(h); BERRNO = e; return 0; }
    return h;
}
int au_sdev_close(au_sdev_handle_t *h) {
    if (!h) { BERRNO = B_EINVAL; return -1; }
    int r = fclose(h->ash_fp);
    free(h->ash_buf);
    free(h);
    return r;
}
int au_sdev_fd(au_sdev_handle_t *h) {
    if (!h || !h->ash_fp) { BERRNO = B_EINVAL; return -1; }
    return fileno(h->ash_fp);
}
/* um registro de sessão: o evento vem do cabeçalho; auid, sessão e terminal do sujeito; as máscaras e as flags
 * dos tokens de argumento "am_success", "am_failure" e "sflags" */
int au_sdev_read_aia(au_sdev_handle_t *h, int *event, auditinfo_addr_t *aia) {
    if (!h || !event || !aia) { BERRNO = B_EINVAL; return -1; }
    bu8 *buf = 0;
    int n = au_read_rec(h->ash_fp, &buf);
    if (n <= 0) return -1;
    free(h->ash_buf);
    h->ash_buf = buf; h->ash_reclen = n; h->ash_bytesread = 0;
    memset(aia, 0, sizeof *aia);
    *event = 0;
    int achou = 0;
    while (h->ash_bytesread < h->ash_reclen) {
        tokenstr_t t;
        if (au_fetch_tok(&t, buf + h->ash_bytesread, h->ash_reclen - h->ash_bytesread) != 0) break;
        h->ash_bytesread += (int)t.len;
        switch (t.id) {
        case AUT_HEADER32: *event = t.tt.hdr32.e_type; break;
        case AUT_HEADER32_EX: *event = t.tt.hdr32_ex.e_type; break;
        case AUT_HEADER64: *event = t.tt.hdr64.e_type; break;
        case AUT_HEADER64_EX: *event = t.tt.hdr64_ex.e_type; break;
        case AUT_SUBJECT32_EX: case AUT_PROCESS32_EX:
            aia->ai_auid = t.tt.subj32_ex.auid; aia->ai_asid = (au_asid_t)t.tt.subj32_ex.sid;
            aia->ai_termid.at_port = (bdev_t)t.tt.subj32_ex.tid.port; aia->ai_termid.at_type = t.tt.subj32_ex.tid.type;
            memcpy(aia->ai_termid.at_addr, t.tt.subj32_ex.tid.addr, sizeof aia->ai_termid.at_addr);
            achou = 1;
            break;
        case AUT_SUBJECT64_EX: case AUT_PROCESS64_EX:
            aia->ai_auid = t.tt.subj64_ex.auid; aia->ai_asid = (au_asid_t)t.tt.subj64_ex.sid;
            aia->ai_termid.at_port = (bdev_t)t.tt.subj64_ex.tid.port; aia->ai_termid.at_type = t.tt.subj64_ex.tid.type;
            memcpy(aia->ai_termid.at_addr, t.tt.subj64_ex.tid.addr, sizeof aia->ai_termid.at_addr);
            achou = 1;
            break;
        case AUT_ARG32:
            if (t.tt.arg32.text && !strcmp(t.tt.arg32.text, "am_success")) aia->ai_mask.am_success = t.tt.arg32.val;
            else if (t.tt.arg32.text && !strcmp(t.tt.arg32.text, "am_failure")) aia->ai_mask.am_failure = t.tt.arg32.val;
            break;
        case AUT_ARG64:
            if (t.tt.arg64.text && !strcmp(t.tt.arg64.text, "sflags")) aia->ai_flags = t.tt.arg64.val;
            break;
        }
    }
    if (!achou) { BERRNO = B_EINVAL; return -1; }
    return 0;
}
