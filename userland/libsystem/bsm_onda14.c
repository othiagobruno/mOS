/*
 * mOS libSystem — libbsm, parte 1: os tokens BSM (au_to_*), a montagem dos registros (au_open, au_write, au_close,
 * au_close_buffer, au_close_token), a leitura de volta (au_fetch_tok, au_read_rec), os mapas entre os números locais
 * do macOS e os do BSM (errno, domínio, tipo de socket, comando do fcntl), au_strerror e os textos de política e de
 * flags de sessão.
 * Os tokens têm o layout de bytes do libbsm do macOS (big-endian, ids AUT_*), conferido byte a byte contra o
 * /usr/lib/libbsm.0.dylib do Mac. O registro vai para o kernel pela syscall audit(); o mOS não tem o subsistema de
 * auditoria e ela falha com ENOSYS, que o au_close devolve como o macOS faz com o erro da syscall.
 * Arquivos de configuração, auditon e sessões: bsm_onda14_cfg.c; impressão: bsm_onda14_print.c.
 */
#include "bsm_onda14.h"

struct bsm_timeval { long tv_sec; int tv_usec; };
int gettimeofday(struct bsm_timeval *tv, void *tz);
unsigned geteuid(void);
unsigned getegid(void);
unsigned getuid(void);
unsigned getgid(void);
int getpid(void);
int audit_get_kaudit(auditinfo_addr_t *aia, bsize sz);

/* ======================================================================== bytes */
bu8 *bsm_put8(bu8 *p, bu8 v) { *p = v; return p + 1; }
bu8 *bsm_put16(bu8 *p, bu16 v) { p[0] = (bu8)(v >> 8); p[1] = (bu8)v; return p + 2; }
bu8 *bsm_put32(bu8 *p, bu32 v) { p[0] = (bu8)(v >> 24); p[1] = (bu8)(v >> 16); p[2] = (bu8)(v >> 8); p[3] = (bu8)v; return p + 4; }
bu8 *bsm_put64(bu8 *p, bu64 v) { p = bsm_put32(p, (bu32)(v >> 32)); return bsm_put32(p, (bu32)v); }
bu8 *bsm_putmem(bu8 *p, const void *s, bsize n) { if (n) memcpy(p, s, n); return p + n; }

/* aloca o token com o id já gravado; *p aponta para o primeiro byte depois do id */
token_t *bsm_tok_new(bu8 id, bsize len, bu8 **p) {
    token_t *t = malloc(sizeof *t);
    if (!t) { BERRNO = B_ENOMEM; return 0; }
    t->t_data = calloc(1, len + 1);
    if (!t->t_data) { free(t); BERRNO = B_ENOMEM; return 0; }
    t->len = len + 1;
    t->next = 0;
    t->t_data[0] = id;
    *p = t->t_data + 1;
    return t;
}
void au_free_token(token_t *tok) {
    if (!tok) return;
    free(tok->t_data);
    free(tok);
}

/* ======================================================================== mapas local <-> BSM */
/* tabelas lidas dos headers do SDK (bsm/audit_errno.h, audit_domain.h, audit_socket_type.h, audit_fcntl.h) contra
 * os valores do macOS (sys/errno.h, sys/socket.h, fcntl.h): {local, bsm} */
static const struct bsm_par bsm_t_errno[] = {
    {0, 0},
    {1, 1}, {2, 2}, {3, 3}, {4, 4}, {5, 5}, {6, 6}, {7, 7}, {8, 8},
    {9, 9}, {10, 10}, {35, 11}, {12, 12}, {13, 13}, {14, 14}, {15, 15}, {16, 16},
    {17, 17}, {18, 18}, {19, 19}, {20, 20}, {21, 21}, {22, 22}, {23, 23}, {24, 24},
    {25, 25}, {26, 26}, {27, 27}, {28, 28}, {29, 29}, {30, 30}, {31, 31}, {32, 32},
    {33, 33}, {34, 34}, {91, 35}, {90, 36}, {11, 45}, {77, 46}, {89, 47}, {45, 48},
    {69, 49}, {105, 58}, {104, 59}, {99, 60}, {96, 61}, {101, 62}, {98, 63}, {71, 66},
    {97, 67}, {100, 71}, {95, 74}, {94, 77}, {63, 78}, {84, 79}, {92, 88}, {78, 89},
    {62, 90}, {66, 93}, {68, 94}, {38, 95}, {39, 96}, {40, 97}, {41, 98}, {42, 99},
    {43, 120}, {44, 121}, {102, 122}, {46, 123}, {47, 124}, {48, 125}, {49, 126}, {50, 127},
    {51, 128}, {52, 129}, {53, 130}, {54, 131}, {55, 132}, {56, 133}, {57, 134}, {58, 143},
    {59, 144}, {60, 145}, {61, 146}, {64, 147}, {65, 148}, {37, 149}, {36, 150}, {70, 151},
    {106, 152}, {67, 190}, {72, 191}, {73, 192}, {74, 193}, {75, 194}, {76, 195}, {79, 196},
    {80, 197}, {81, 198}, {93, 199}, {82, 204}, {83, 205}, {85, 206}, {86, 207}, {87, 208},
    {88, 209},
};
static const struct bsm_par bsm_t_dom[] = {
    {0, 0}, {1, 1}, {2, 2}, {3, 3}, {4, 4}, {5, 5}, {6, 6}, {8, 8},
    {9, 9}, {10, 10}, {11, 11}, {12, 12}, {13, 13}, {14, 14}, {15, 15}, {16, 16},
    {7, 19}, {23, 23}, {17, 24}, {18, 25}, {30, 26}, {29, 27}, {33, 500}, {7, 501},
    {19, 502}, {20, 503}, {21, 504}, {22, 505}, {24, 506}, {25, 507}, {28, 508}, {31, 510},
};
static const struct bsm_par bsm_t_sock[] = {
    {2, 1}, {1, 2}, {3, 4}, {4, 5}, {5, 6},
};
static const struct bsm_par bsm_t_fcntl[] = {
    {0, 0}, {1, 1}, {2, 2}, {3, 3}, {4, 4}, {8, 6}, {9, 7}, {7, 14},
    {5, 23}, {6, 24}, {41, 341}, {42, 342}, {43, 343}, {44, 344}, {45, 345}, {48, 348},
    {49, 349}, {50, 350}, {51, 351}, {52, 352}, {53, 353}, {54, 354}, {55, 355}, {59, 359},
    {85, 361}, {99, 362}, {100, 363}, {101, 364}, {111, 365}, {116, 366},
};
#define NPAR(t) ((int)(sizeof(t) / sizeof((t)[0])))
static int par_to_bsm(const struct bsm_par *t, int n, int local, int unknown) {
    for (int i = 0; i < n; i++) if (t[i].local == local) return t[i].bsm;
    return unknown;
}
static int par_to_local(const struct bsm_par *t, int n, int bsm, int *out) {
    for (int i = 0; i < n; i++) if (t[i].bsm == bsm) { *out = t[i].local; return 0; }
    return -1;
}
bu8 au_errno_to_bsm(int e) { return (bu8)par_to_bsm(bsm_t_errno, NPAR(bsm_t_errno), e, 250 /* BSM_ERRNO_UNKNOWN */); }
int au_bsm_to_errno(bu8 b, int *errorp) { return par_to_local(bsm_t_errno, NPAR(bsm_t_errno), b, errorp); }
bu16 au_domain_to_bsm(int d) { return (bu16)par_to_bsm(bsm_t_dom, NPAR(bsm_t_dom), d, 700 /* BSM_PF_UNKNOWN */); }
int au_bsm_to_domain(bu16 b, int *local) { return par_to_local(bsm_t_dom, NPAR(bsm_t_dom), b, local); }
bu16 au_socket_type_to_bsm(int t) { return (bu16)par_to_bsm(bsm_t_sock, NPAR(bsm_t_sock), t, 500 /* BSM_SOCK_UNKNOWN */); }
int au_bsm_to_socket_type(bu16 b, int *local) { return par_to_local(bsm_t_sock, NPAR(bsm_t_sock), b, local); }
bu16 au_fcntl_cmd_to_bsm(int c) { return (bu16)par_to_bsm(bsm_t_fcntl, NPAR(bsm_t_fcntl), c, 0xffff /* BSM_F_UNKNOWN */); }
int au_bsm_to_fcntl_cmd(bu16 b, int *local) { return par_to_local(bsm_t_fcntl, NPAR(bsm_t_fcntl), b, local); }

/* os erros BSM que não existem no macOS têm o texto próprio; os outros, o strerror do errno local */
static const struct { bu8 bsm; const char *txt; } bsm_err_txt[] = {
    {37, "Channel number out of range"}, {38, "Level 2 not synchronized"}, {39, "Level 3 halted"},
    {40, "Level 3 reset"}, {41, "Link number out of range"}, {42, "Protocol driver not attached"},
    {43, "No CSI structure available"}, {44, "Level 2 halted"}, {50, "Invalid exchange"},
    {51, "Invalid request descriptor"}, {52, "Exchange full"}, {53, "No anode"}, {54, "Invalid request descriptor"},
    {55, "Invalid slot"}, {56, "File locking deadlock error"}, {57, "Bad font file format"},
    {64, "Machine is not on the network"}, {65, "Package not installed"}, {68, "Advertise error"},
    {69, "Srmount error"}, {70, "Communication error on send"}, {72, "Locked lock was unmapped"},
    {73, "Facility is not active"}, {80, "Given log name not unique"}, {81, "Given f.d. invalid for this operation"},
    {82, "Remote address changed"}, {83, "Can't access a needed shared lib"}, {84, "Accessing a corrupted shared lib"},
    {85, ".lib section in a.out corrupted"}, {86, "Attempting to link in too many libs"},
    {87, "Attempting to exec a shared library"}, {91, "Interrupted system call should be restarted"},
    {92, "Streams pipe error"}, {200, "Programming error"}, {201, "Kernel error: EJUSTRETURN"},
    {202, "Kernel error: ENOIOCTL"}, {203, "Kernel error: EDIRIOCTL"}, {210, "Policy prohibits operation"},
    {211, "RFS specific error"}, {212, "Structure needs cleaning"}, {213, "Not a XENIX named type file"},
    {214, "No XENIX semaphores available"}, {215, "Is a named type file"}, {216, "Remote I/O error"},
    {217, "No medium found"}, {218, "Wrong medium type"}, {219, "Required key not available"},
    {220, "Key has expired"}, {221, "Key has been revoked"}, {222, "Key was rejected by service"},
};
const char *au_strerror(bu8 bsm_error) {
    int local;
    if (au_bsm_to_errno(bsm_error, &local) == 0) return strerror(local);
    for (int i = 0; i < NPAR(bsm_err_txt); i++) if (bsm_err_txt[i].bsm == bsm_error) return bsm_err_txt[i].txt;
    return "Unrecognized BSM error";
}

/* ======================================================================== política e flags de sessão */
static const struct { int bit; const char *nome; } bsm_pol[] = {
    {0x0001, "cnt"}, {0x0002, "ahlt"}, {0x0004, "argv"}, {0x0008, "arge"}, {0x0010, "seq"}, {0x0020, "windata"},
    {0x0040, "user"}, {0x0080, "group"}, {0x0100, "trail"}, {0x0200, "path"}, {0x0400, "scnt"},
    {0x0800, "public"}, {0x1000, "zonename"}, {0x2000, "perzone"},
};
const char *bsm_policy_name(int bit) {
    for (int i = 0; i < NPAR(bsm_pol); i++) if (bsm_pol[i].bit == bit) return bsm_pol[i].nome;
    return 0;
}
/* texto separado por vírgulas; devolve o tamanho escrito, ou -1 (ENOSPC) se não coube */
static bssize lista_para_texto(bu64 v, const void *tab, int n, int stride_par, bsize maxsize, char *buf) {
    (void)stride_par;
    bsize used = 0;
    if (maxsize) buf[0] = 0;
    for (int i = 0; i < n; i++) {
        const struct { bu64 bit; const char *nome; } *e = (const void *)((const char *)tab + (bsize)i * 16);
        if (!(v & e->bit)) continue;
        bsize l = strlen(e->nome) + (used ? 1 : 0);
        if (used + l + 1 > maxsize) return -1;
        if (used) buf[used++] = ',';
        strlcpy(buf + used, e->nome, maxsize - used);
        used += strlen(e->nome);
    }
    return (bssize)used;
}
bssize au_poltostr(int policy, bsize maxsize, char *buf) {
    struct { bu64 bit; const char *nome; } tab[NPAR(bsm_pol)];
    for (int i = 0; i < NPAR(bsm_pol); i++) { tab[i].bit = (bu64)bsm_pol[i].bit; tab[i].nome = bsm_pol[i].nome; }
    if (maxsize < 1) return -1;
    return lista_para_texto((bu64)(bu32)policy, tab, NPAR(bsm_pol), 16, maxsize, buf);
}
int au_strtopol(const char *polstr, int *policy) {
    if (!polstr || !policy) { BERRNO = B_EINVAL; return -1; }
    int pol = 0;
    const char *p = polstr;
    char nome[32];
    while (*p) {
        bsize n = 0;
        while (p[n] && p[n] != ',') n++;
        if (n >= sizeof nome) { BERRNO = B_EINVAL; return -1; }
        memcpy(nome, p, n); nome[n] = 0;
        p += n;
        if (*p == ',') p++;
        if (!n) continue;
        int achou = 0;
        for (int i = 0; i < NPAR(bsm_pol); i++) if (!strcmp(nome, bsm_pol[i].nome)) { pol |= bsm_pol[i].bit; achou = 1; }
        if (!achou) { BERRNO = B_EINVAL; return -1; }
    }
    *policy = pol;
    return 0;
}
static const struct { bu64 bit; const char *nome; } bsm_sflags[] = {
    {0x0001, "is_initial"}, {0x0010, "has_graphic_access"}, {0x0020, "has_tty"}, {0x1000, "is_remote"},
    {0x2000, "has_console_access"}, {0x4000, "has_authenticated"},
};
bssize au_sflagstostr(bu64 flags, bsize maxsize, char *buf) {
    if (maxsize < 1) return -1;
    return lista_para_texto(flags, bsm_sflags, NPAR(bsm_sflags), 16, maxsize, buf);
}
int au_strtosflags(const char *s, bu64 *flags) {
    if (!s || !flags) { BERRNO = B_EINVAL; return -1; }
    bu64 f = 0;
    char nome[40];
    while (*s) {
        bsize n = 0;
        while (s[n] && s[n] != ',') n++;
        if (n >= sizeof nome) { BERRNO = B_EINVAL; return -1; }
        memcpy(nome, s, n); nome[n] = 0;
        s += n;
        if (*s == ',') s++;
        if (!n) continue;
        int achou = 0;
        for (int i = 0; i < NPAR(bsm_sflags); i++) if (!strcmp(nome, bsm_sflags[i].nome)) { f |= bsm_sflags[i].bit; achou = 1; }
        if (!achou) { BERRNO = B_EINVAL; return -1; }
    }
    *flags = f;
    return 0;
}

/* ======================================================================== tokens */
static bsize slen1(const char *s) { return s ? strlen(s) + 1 : 1; }
static bu8 *put_str16(bu8 *p, const char *s) {        /* u16 com o tamanho (com o NUL) e o texto */
    bsize n = slen1(s);
    p = bsm_put16(p, (bu16)n);
    if (s) p = bsm_putmem(p, s, n - 1);
    return p + 1;
}

token_t *au_to_arg32(char n, const char *text, bu32 v) {
    bu8 *p; bsize tl = slen1(text);
    token_t *t = bsm_tok_new(AUT_ARG32, 1 + 4 + 2 + tl, &p);
    if (!t) return 0;
    p = bsm_put8(p, (bu8)n); p = bsm_put32(p, v); put_str16(p, text);
    return t;
}
token_t *au_to_arg64(char n, const char *text, bu64 v) {
    bu8 *p; bsize tl = slen1(text);
    token_t *t = bsm_tok_new(AUT_ARG64, 1 + 8 + 2 + tl, &p);
    if (!t) return 0;
    p = bsm_put8(p, (bu8)n); p = bsm_put64(p, v); put_str16(p, text);
    return t;
}
token_t *au_to_arg(char n, const char *text, bu32 v) { return au_to_arg32(n, text, v); }

static int unidade(int ut) {
    switch (ut) { case AUR_BYTE: return 1; case AUR_SHORT: return 2; case AUR_INT32: return 4; case AUR_INT64: return 8; }
    return 0;
}
token_t *au_to_data(char unit_print, char unit_type, char unit_count, const char *data) {
    int u = unidade((bu8)unit_type);
    if (!u) { BERRNO = B_EINVAL; return 0; }
    bsize n = (bsize)u * (bu8)unit_count;
    bu8 *p;
    token_t *t = bsm_tok_new(AUT_DATA, 3 + n, &p);
    if (!t) return 0;
    p = bsm_put8(p, (bu8)unit_print); p = bsm_put8(p, (bu8)unit_type); p = bsm_put8(p, (bu8)unit_count);
    bsm_putmem(p, data, n);
    return t;
}
token_t *au_to_exit(int retval, int err) {
    bu8 *p;
    token_t *t = bsm_tok_new(AUT_EXIT, 8, &p);
    if (!t) return 0;
    p = bsm_put32(p, (bu32)err); bsm_put32(p, (bu32)retval);
    return t;
}
token_t *au_to_newgroups(bu16 n, bu32 *groups) {
    if (n && !groups) { BERRNO = B_EINVAL; return 0; }
    bu8 *p;
    token_t *t = bsm_tok_new(AUT_NEWGROUPS, 2 + 4u * n, &p);
    if (!t) return 0;
    p = bsm_put16(p, n);
    for (int i = 0; i < n; i++) p = bsm_put32(p, groups[i]);
    return t;
}
token_t *au_to_groups(int *groups) { return au_to_newgroups(AUDIT_MAX_GROUPS, (bu32 *)groups); }
token_t *au_to_in_addr(const void *in) {
    bu8 *p;
    token_t *t = bsm_tok_new(AUT_IN_ADDR, 4, &p);
    if (!t) return 0;
    bsm_putmem(p, in, 4);
    return t;
}
token_t *au_to_in_addr_ex(const void *in6) {
    bu8 *p;
    token_t *t = bsm_tok_new(AUT_IN_ADDR_EX, 4 + 16, &p);
    if (!t) return 0;
    p = bsm_put32(p, AU_IPv6); bsm_putmem(p, in6, 16);
    return t;
}
token_t *au_to_ip(const void *ip) {                     /* struct ip: os 20 bytes como estão (ordem de rede) */
    bu8 *p;
    token_t *t = bsm_tok_new(AUT_IP, 20, &p);
    if (!t) return 0;
    bsm_putmem(p, ip, 20);
    return t;
}
token_t *au_to_ipc(char type, int id) {
    bu8 *p;
    token_t *t = bsm_tok_new(AUT_IPC, 5, &p);
    if (!t) return 0;
    p = bsm_put8(p, (bu8)type); bsm_put32(p, (bu32)id);
    return t;
}
/* struct ipc_perm do macOS: uid, gid, cuid, cgid (u32), mode (u16), _seq (u16), _key (i32) */
struct bsm_ipc_perm { bu32 uid, gid, cuid, cgid; bu16 mode, seq; int key; };
token_t *au_to_ipc_perm(const struct bsm_ipc_perm *pm) {
    bu8 *p;
    token_t *t = bsm_tok_new(AUT_IPC_PERM, 28, &p);
    if (!t) return 0;
    p = bsm_put32(p, pm->uid); p = bsm_put32(p, pm->gid); p = bsm_put32(p, pm->cuid); p = bsm_put32(p, pm->cgid);
    p = bsm_put32(p, pm->mode); p = bsm_put32(p, pm->seq); bsm_put32(p, (bu32)pm->key);
    return t;
}
token_t *au_to_iport(bu16 iport) {                      /* o valor recebido vai em big-endian, como no macOS */
    bu8 *p;
    token_t *t = bsm_tok_new(AUT_IPORT, 2, &p);
    if (!t) return 0;
    bsm_put16(p, iport);
    return t;
}
token_t *au_to_opaque(const char *data, bu16 bytes) {
    bu8 *p;
    token_t *t = bsm_tok_new(AUT_OPAQUE, 2u + bytes, &p);
    if (!t) return 0;
    p = bsm_put16(p, bytes); bsm_putmem(p, data, bytes);
    return t;
}
token_t *au_to_path(const char *path) {
    if (!path) { BERRNO = B_EINVAL; return 0; }
    bu8 *p;
    token_t *t = bsm_tok_new(AUT_PATH, 2 + slen1(path), &p);
    if (!t) return 0;
    put_str16(p, path);
    return t;
}
token_t *au_to_text(const char *text) {
    if (!text) { BERRNO = B_EINVAL; return 0; }
    bu8 *p;
    token_t *t = bsm_tok_new(AUT_TEXT, 2 + slen1(text), &p);
    if (!t) return 0;
    put_str16(p, text);
    return t;
}
token_t *au_to_zonename(const char *z) {
    if (!z) { BERRNO = B_EINVAL; return 0; }
    bu8 *p;
    token_t *t = bsm_tok_new(AUT_ZONENAME, 2 + slen1(z), &p);
    if (!t) return 0;
    put_str16(p, z);
    return t;
}
token_t *au_to_seq(long count) {
    bu8 *p;
    token_t *t = bsm_tok_new(AUT_SEQ, 4, &p);
    if (!t) return 0;
    bsm_put32(p, (bu32)count);
    return t;
}
token_t *au_to_trailer(int rec_size) {
    bu8 *p;
    token_t *t = bsm_tok_new(AUT_TRAILER, 6, &p);
    if (!t) return 0;
    p = bsm_put16(p, AUT_TRAILER_MAGIC); bsm_put32(p, (bu32)rec_size);
    return t;
}
token_t *au_to_return32(char status, bu32 ret) {
    bu8 *p;
    token_t *t = bsm_tok_new(AUT_RETURN32, 5, &p);
    if (!t) return 0;
    p = bsm_put8(p, (bu8)status); bsm_put32(p, ret);          /* o status vai como veio, como no macOS */
    return t;
}
token_t *au_to_return64(char status, bu64 ret) {
    bu8 *p;
    token_t *t = bsm_tok_new(AUT_RETURN64, 9, &p);
    if (!t) return 0;
    p = bsm_put8(p, (bu8)status); bsm_put64(p, ret);
    return t;
}
token_t *au_to_return(char status, bu32 ret) { return au_to_return32(status, ret); }

struct bsm_timeval_arg { long tv_sec; int tv_usec; };
token_t *au_to_file(const char *file, struct bsm_timeval_arg tm) {
    bu8 *p;
    token_t *t = bsm_tok_new(AUT_OTHER_FILE32, 4 + 4 + 2 + slen1(file), &p);
    if (!t) return 0;
    p = bsm_put32(p, (bu32)tm.tv_sec); p = bsm_put32(p, (bu32)(tm.tv_usec / 1000));
    put_str16(p, file);
    return t;
}

/* ---- sujeito e processo: auid euid egid ruid rgid pid sid e o terminal */
static token_t *proc32(bu8 id, au_id_t auid, bu32 euid, bu32 egid, bu32 ruid, bu32 rgid, int pid, au_asid_t sid, const au_tid_t *tid) {
    bu8 *p;
    token_t *t = bsm_tok_new(id, 9 * 4, &p);
    if (!t) return 0;
    p = bsm_put32(p, auid); p = bsm_put32(p, euid); p = bsm_put32(p, egid); p = bsm_put32(p, ruid);
    p = bsm_put32(p, rgid); p = bsm_put32(p, (bu32)pid); p = bsm_put32(p, (bu32)sid);
    p = bsm_put32(p, tid ? (bu32)tid->port : 0);
    bu32 m = tid ? tid->machine : 0;
    bsm_putmem(p, &m, 4);                              /* o endereço vai como está na memória */
    return t;
}
static token_t *proc64(bu8 id, au_id_t auid, bu32 euid, bu32 egid, bu32 ruid, bu32 rgid, int pid, au_asid_t sid, const au_tid_t *tid) {
    bu8 *p;
    token_t *t = bsm_tok_new(id, 7 * 4 + 8 + 4, &p);
    if (!t) return 0;
    p = bsm_put32(p, auid); p = bsm_put32(p, euid); p = bsm_put32(p, egid); p = bsm_put32(p, ruid);
    p = bsm_put32(p, rgid); p = bsm_put32(p, (bu32)pid); p = bsm_put32(p, (bu32)sid);
    p = bsm_put64(p, tid ? (bu64)(bu32)tid->port : 0);
    bu32 m = tid ? tid->machine : 0;
    bsm_putmem(p, &m, 4);
    return t;
}
static token_t *procex(bu8 id, int b64, au_id_t auid, bu32 euid, bu32 egid, bu32 ruid, bu32 rgid, int pid, au_asid_t sid, const au_tid_addr_t *tid) {
    if (!tid || (tid->at_type != AU_IPv4 && tid->at_type != AU_IPv6)) { BERRNO = B_EINVAL; return 0; }
    bsize al = tid->at_type == AU_IPv6 ? 16 : 4;
    bu8 *p;
    token_t *t = bsm_tok_new(id, 7 * 4 + (b64 ? 8 : 4) + 4 + al, &p);
    if (!t) return 0;
    p = bsm_put32(p, auid); p = bsm_put32(p, euid); p = bsm_put32(p, egid); p = bsm_put32(p, ruid);
    p = bsm_put32(p, rgid); p = bsm_put32(p, (bu32)pid); p = bsm_put32(p, (bu32)sid);
    p = b64 ? bsm_put64(p, (bu64)(bu32)tid->at_port) : bsm_put32(p, (bu32)tid->at_port);
    p = bsm_put32(p, tid->at_type);
    bsm_putmem(p, tid->at_addr, al);
    return t;
}
#define PARAMS au_id_t auid, bu32 euid, bu32 egid, bu32 ruid, bu32 rgid, int pid, au_asid_t sid
#define ARGS auid, euid, egid, ruid, rgid, pid, sid
token_t *au_to_process32(PARAMS, au_tid_t *tid) { return proc32(AUT_PROCESS32, ARGS, tid); }
token_t *au_to_process64(PARAMS, au_tid_t *tid) { return proc64(AUT_PROCESS64, ARGS, tid); }
token_t *au_to_process(PARAMS, au_tid_t *tid) { return proc32(AUT_PROCESS32, ARGS, tid); }
token_t *au_to_process32_ex(PARAMS, au_tid_addr_t *tid) { return procex(AUT_PROCESS32_EX, 0, ARGS, tid); }
token_t *au_to_process64_ex(PARAMS, au_tid_addr_t *tid) { return procex(AUT_PROCESS64_EX, 1, ARGS, tid); }
token_t *au_to_process_ex(PARAMS, au_tid_addr_t *tid) { return procex(AUT_PROCESS32_EX, 0, ARGS, tid); }
token_t *au_to_subject32(PARAMS, au_tid_t *tid) { return proc32(AUT_SUBJECT32, ARGS, tid); }
token_t *au_to_subject64(PARAMS, au_tid_t *tid) { return proc64(AUT_SUBJECT64, ARGS, tid); }
token_t *au_to_subject(PARAMS, au_tid_t *tid) { return proc32(AUT_SUBJECT32, ARGS, tid); }
token_t *au_to_subject32_ex(PARAMS, au_tid_addr_t *tid) { return procex(AUT_SUBJECT32_EX, 0, ARGS, tid); }
token_t *au_to_subject64_ex(PARAMS, au_tid_addr_t *tid) { return procex(AUT_SUBJECT64_EX, 1, ARGS, tid); }
token_t *au_to_subject_ex(PARAMS, au_tid_addr_t *tid) { return procex(AUT_SUBJECT32_EX, 0, ARGS, tid); }

/* o sujeito do próprio processo, com a sessão de getaudit_addr */
token_t *au_to_me(void) {
    auditinfo_addr_t aia;
    if (getaudit_addr(&aia, (int)sizeof aia) != 0) return 0;
    return au_to_subject32_ex(aia.ai_auid, geteuid(), getegid(), getuid(), getgid(), getpid(), aia.ai_asid, &aia.ai_termid);
}

/* ---- sockets (sockaddr do macOS: sa_len, sa_family) */
struct bsm_sa { bu8 len, family; bu16 port; bu8 resto[24]; };
token_t *au_to_sock_inet32(const void *so) {
    const bu8 *s = so;
    bu8 *p;
    token_t *t = bsm_tok_new(AUT_SOCKINET32, 2 + 2 + 4, &p);
    if (!t) return 0;
    p = bsm_put16(p, au_domain_to_bsm(s[1]));
    p = bsm_putmem(p, s + 2, 2);                       /* sin_port */
    bsm_putmem(p, s + 4, 4);                           /* sin_addr */
    return t;
}
token_t *au_to_sock_inet(const void *so) { return au_to_sock_inet32(so); }
token_t *au_to_sock_inet128(const void *so) {         /* sockaddr_in6: a família vai como está, como no macOS */
    const bu8 *s = so;
    bu8 *p;
    token_t *t = bsm_tok_new(AUT_SOCKINET128, 2 + 2 + 16, &p);
    if (!t) return 0;
    p = bsm_put16(p, s[1]);
    bu16 porta;
    memcpy(&porta, s + 2, 2);
    p = bsm_put16(p, porta);                           /* sin6_port: o valor da memória em big-endian, como no macOS */
    bsm_putmem(p, s + 8, 16);                          /* sin6_addr (depois de sin6_flowinfo) */
    return t;
}
token_t *au_to_sock_unix(const void *so) {
    const bu8 *s = so;
    const char *path = (const char *)s + 2;
    bsize n = 0;
    while (n < 104 && path[n]) n++;
    bu8 *p;
    token_t *t = bsm_tok_new(AUT_SOCKUNIX, 2 + n + 1, &p);
    if (!t) return 0;
    p = bsm_put16(p, au_domain_to_bsm(s[1]));
    bsm_putmem(p, path, n);
    return t;
}
token_t *au_to_socket_ex(bu16 so_domain, bu16 so_type, const void *sa_local, const void *sa_remote) {
    const bu8 *l = sa_local, *r = sa_remote;
    bsize al;
    bu16 at;
    if (so_domain == 2 /* AF_INET */) { al = 4; at = AU_IPv4; }
    else if (so_domain == 30 /* AF_INET6 */) { al = 16; at = AU_IPv6; }
    else { BERRNO = B_EINVAL; return 0; }            /* só AF_INET e AF_INET6, como no macOS */
    if (!l || !r) { BERRNO = B_EINVAL; return 0; }
    bu8 *p;
    token_t *t = bsm_tok_new(AUT_SOCKET_EX, 2 + 2 + 2 + 2 + al + 2 + al, &p);
    if (!t) return 0;
    p = bsm_put16(p, au_domain_to_bsm(so_domain));
    p = bsm_put16(p, au_socket_type_to_bsm(so_type));
    p = bsm_put16(p, at);
    bsize off = al == 4 ? 4 : 8;                       /* sin_addr / sin6_addr */
    p = bsm_putmem(p, l + 2, 2); p = bsm_putmem(p, l + off, al);
    p = bsm_putmem(p, r + 2, 2); bsm_putmem(p, r + off, al);
    return t;
}

/* ---- listas de texto terminadas em NULL: u32 com a quantidade e as strings com o NUL */
static token_t *lista_str(bu8 id, char **v) {
    bu32 n = 0;
    bsize tot = 0;
    if (v) for (; v[n]; n++) tot += strlen(v[n]) + 1;
    bu8 *p;
    token_t *t = bsm_tok_new(id, 4 + tot, &p);
    if (!t) return 0;
    p = bsm_put32(p, n);
    for (bu32 i = 0; i < n; i++) { bsize l = strlen(v[i]) + 1; p = bsm_putmem(p, v[i], l); }
    return t;
}
token_t *au_to_exec_args(char **argv) { return lista_str(AUT_EXEC_ARGS, argv); }
token_t *au_to_exec_env(char **envp) { return lista_str(AUT_EXEC_ENV, envp); }
token_t *au_to_certificate_hash(char **hash) { return lista_str(AUT_CERT_HASH, hash); }
token_t *au_to_krb5_principal(char **principal) { return lista_str(AUT_KRB5_PRINCIPAL, principal); }

token_t *au_to_identity(bu32 signer_type, const char *signing_id, bu8 sid_trunc, const char *team_id, bu8 tid_trunc,
                        bu8 *cdhash, bu16 cdhash_len) {
    bsize sl = slen1(signing_id), tl = slen1(team_id);
    bu8 *p;
    token_t *t = bsm_tok_new(AUT_IDENTITY, 4 + 2 + sl + 1 + 2 + tl + 1 + 2 + cdhash_len, &p);
    if (!t) return 0;
    p = bsm_put32(p, signer_type);
    p = put_str16(p, signing_id); p = bsm_put8(p, sid_trunc);
    p = put_str16(p, team_id); p = bsm_put8(p, tid_trunc);
    p = bsm_put16(p, cdhash_len); bsm_putmem(p, cdhash, cdhash_len);
    return t;
}

/* o libbsm do macOS não monta o token de kevent (devolve NULL sem mexer no errno); o mOS faz o mesmo */
token_t *au_to_kevent(const void *kev) { (void)kev; return 0; }

/* ---- cabeçalhos */
token_t *au_to_header32_tm(int rec_size, au_event_t e_type, au_emod_t e_mod, struct bsm_timeval_arg tm) {
    bu8 *p;
    token_t *t = bsm_tok_new(AUT_HEADER32, 4 + 1 + 2 + 2 + 4 + 4, &p);
    if (!t) return 0;
    p = bsm_put32(p, (bu32)rec_size); p = bsm_put8(p, AUDIT_HEADER_VERSION_OPENBSM);
    p = bsm_put16(p, e_type); p = bsm_put16(p, e_mod);
    p = bsm_put32(p, (bu32)tm.tv_sec); bsm_put32(p, (bu32)(tm.tv_usec / 1000));
    return t;
}
token_t *au_to_header64_tm(int rec_size, au_event_t e_type, au_emod_t e_mod, struct bsm_timeval_arg tm) {
    bu8 *p;
    token_t *t = bsm_tok_new(AUT_HEADER64, 4 + 1 + 2 + 2 + 8 + 8, &p);
    if (!t) return 0;
    p = bsm_put32(p, (bu32)rec_size); p = bsm_put8(p, AUDIT_HEADER_VERSION_OPENBSM);
    p = bsm_put16(p, e_type); p = bsm_put16(p, e_mod);
    p = bsm_put64(p, (bu64)tm.tv_sec); bsm_put64(p, (bu64)(tm.tv_usec / 1000));
    return t;
}
token_t *au_to_header32_ex_tm(int rec_size, au_event_t e_type, au_emod_t e_mod, struct bsm_timeval_arg tm, auditinfo_addr_t *aia) {
    if (!aia || (aia->ai_termid.at_type != AU_IPv4 && aia->ai_termid.at_type != AU_IPv6)) { BERRNO = B_EINVAL; return 0; }
    bsize al = aia->ai_termid.at_type == AU_IPv6 ? 16 : 4;
    bu8 *p;
    token_t *t = bsm_tok_new(AUT_HEADER32_EX, 4 + 1 + 2 + 2 + 4 + al + 4 + 4, &p);
    if (!t) return 0;
    p = bsm_put32(p, (bu32)rec_size); p = bsm_put8(p, AUDIT_HEADER_VERSION_OPENBSM);
    p = bsm_put16(p, e_type); p = bsm_put16(p, e_mod);
    p = bsm_put32(p, aia->ai_termid.at_type); p = bsm_putmem(p, aia->ai_termid.at_addr, al);
    p = bsm_put32(p, (bu32)tm.tv_sec); bsm_put32(p, (bu32)(tm.tv_usec / 1000));
    return t;
}
static struct bsm_timeval_arg agora(void) {
    struct bsm_timeval tv = {0, 0};
    gettimeofday(&tv, 0);
    struct bsm_timeval_arg r = {tv.tv_sec, tv.tv_usec};
    return r;
}
token_t *au_to_header32(int rec_size, au_event_t e_type, au_emod_t e_mod) { return au_to_header32_tm(rec_size, e_type, e_mod, agora()); }
token_t *au_to_header(int rec_size, au_event_t e_type, au_emod_t e_mod) { return au_to_header32(rec_size, e_type, e_mod); }
token_t *au_to_header64(int rec_size, au_event_t e_type, au_emod_t e_mod) { return au_to_header64_tm(rec_size, e_type, e_mod, agora()); }
/* o _ex leva o endereço da máquina que o kernel guarda (A_GETKAUDIT); sem ele, NULL com o erro do auditon */
token_t *au_to_header32_ex(int rec_size, au_event_t e_type, au_emod_t e_mod) {
    auditinfo_addr_t aia;
    if (audit_get_kaudit(&aia, sizeof aia) != 0) return 0;
    return au_to_header32_ex_tm(rec_size, e_type, e_mod, agora(), &aia);
}
token_t *au_to_header_ex(int rec_size, au_event_t e_type, au_emod_t e_mod) { return au_to_header32_ex(rec_size, e_type, e_mod); }

/* ======================================================================== registros */
typedef struct { int usado; bsize len; token_t *prim, *ult; } bsm_rec_t;
static bsm_rec_t bsm_recs[MAX_AUDIT_RECORDS];
static int bsm_trava;
static void trava(void) { while (__atomic_exchange_n(&bsm_trava, 1, __ATOMIC_ACQUIRE)) { } }
static void destrava(void) { __atomic_store_n(&bsm_trava, 0, __ATOMIC_RELEASE); }

int au_open(void) {
    trava();
    for (int i = 0; i < MAX_AUDIT_RECORDS; i++)
        if (!bsm_recs[i].usado) {
            bsm_recs[i].usado = 1; bsm_recs[i].len = 0; bsm_recs[i].prim = bsm_recs[i].ult = 0;
            destrava();
            return i;
        }
    destrava();
    BERRNO = B_ENOMEM;
    return -1;
}
static bsm_rec_t *rec_de(int d) { return d >= 0 && d < MAX_AUDIT_RECORDS && bsm_recs[d].usado ? &bsm_recs[d] : 0; }
int au_write(int d, token_t *m) {
    if (!m) { BERRNO = B_EINVAL; return -1; }
    trava();
    bsm_rec_t *r = rec_de(d);
    if (!r) { destrava(); BERRNO = B_EINVAL; return -1; }
    if (r->len + m->len > MAXAUDITDATA) { destrava(); BERRNO = B_ENOMEM; return -1; }
    m->next = 0;
    if (r->ult) r->ult->next = m; else r->prim = m;
    r->ult = m;
    r->len += m->len;
    destrava();
    return 0;
}
static void rec_libera(bsm_rec_t *r) {
    for (token_t *t = r->prim, *n; t; t = n) { n = t->next; au_free_token(t); }
    r->prim = r->ult = 0; r->len = 0; r->usado = 0;
}
/* cabeçalho + tokens + trailer; o cabeçalho _ex só quando o kernel tem o endereço da máquina */
static bsize rec_monta(bsm_rec_t *r, short event, bu8 *out, bsize cap, int *erro) {
    auditinfo_addr_t aia;
    int ex = audit_get_kaudit(&aia, sizeof aia) == 0 &&
             (aia.ai_termid.at_type == AU_IPv6 || (aia.ai_termid.at_type == AU_IPv4 && aia.ai_termid.at_addr[0] != 0));
    bsize hl = ex ? (aia.ai_termid.at_type == AU_IPv6 ? 38 : 26) : 18;
    bsize tot = hl + r->len + 7;
    *erro = 0;
    if (!out) return tot;
    if (tot > cap) { *erro = B_ENOMEM; return tot; }
    token_t *h = ex ? au_to_header32_ex_tm((int)tot, (au_event_t)event, 0, agora(), &aia)
                    : au_to_header32_tm((int)tot, (au_event_t)event, 0, agora());
    token_t *tr = au_to_trailer((int)tot);
    if (!h || !tr) { au_free_token(h); au_free_token(tr); *erro = B_ENOMEM; return tot; }
    bu8 *p = bsm_putmem(out, h->t_data, h->len);
    for (token_t *t = r->prim; t; t = t->next) p = bsm_putmem(p, t->t_data, t->len);
    bsm_putmem(p, tr->t_data, tr->len);
    au_free_token(h); au_free_token(tr);
    return tot;
}
int au_close(int d, int keep, short event) {
    trava();
    bsm_rec_t *r = rec_de(d);
    if (!r) { destrava(); BERRNO = B_EINVAL; return -1; }
    int ret = 0, erro = 0;
    if (keep != AU_TO_NO_WRITE) {
        bsize tot = rec_monta(r, event, 0, 0, &erro);
        if (tot > MAXAUDITDATA) { erro = 7 /* E2BIG */; }
        else {
            bu8 *buf = malloc(tot);
            if (!buf) erro = B_ENOMEM;
            else {
                rec_monta(r, event, buf, tot, &erro);
                if (!erro && audit(buf, (int)tot) != 0) erro = BERRNO;
                free(buf);
            }
        }
        if (erro) ret = -1;
    }
    rec_libera(r);
    destrava();
    if (erro) BERRNO = erro;
    return ret;
}
int au_close_buffer(int d, short event, bu8 *buffer, bsize *buflen) {
    trava();
    bsm_rec_t *r = rec_de(d);
    if (!r || !buflen) { destrava(); BERRNO = B_EINVAL; return -1; }
    int erro = 0;
    bsize tot = rec_monta(r, event, buffer, *buflen, &erro);
    if (!buffer && !erro) erro = B_EINVAL;
    if (!erro) *buflen = tot;
    rec_libera(r);
    destrava();
    if (erro) { BERRNO = erro; return -1; }
    return 0;
}
int au_close_token(token_t *tok, bu8 *buffer, bsize *buflen) {
    if (!tok || !buflen) { BERRNO = B_EINVAL; return -1; }
    int ret = 0;
    if (tok->len > *buflen) { BERRNO = B_ENOMEM; ret = -1; }
    else { memcpy(buffer, tok->t_data, tok->len); *buflen = tok->len; }
    au_free_token(tok);
    return ret;
}

/* ======================================================================== leitura de tokens */
typedef struct { const bu8 *b; int len, pos, ruim; } leitor;
static bu8 r8(leitor *l) { if (l->pos + 1 > l->len) { l->ruim = 1; return 0; } return l->b[l->pos++]; }
static bu16 r16(leitor *l) { if (l->pos + 2 > l->len) { l->ruim = 1; return 0; } bu16 v = (bu16)(l->b[l->pos] << 8 | l->b[l->pos + 1]); l->pos += 2; return v; }
static bu32 r32(leitor *l) {
    if (l->pos + 4 > l->len) { l->ruim = 1; return 0; }
    const bu8 *p = l->b + l->pos; l->pos += 4;
    return (bu32)p[0] << 24 | (bu32)p[1] << 16 | (bu32)p[2] << 8 | p[3];
}
static bu64 r64(leitor *l) { bu64 h = r32(l); return h << 32 | r32(l); }
static void rmem(leitor *l, void *d, int n) {         /* bytes como estão (endereços, portas) */
    if (n < 0 || l->pos + n > l->len) { l->ruim = 1; return; }
    memcpy(d, l->b + l->pos, (bsize)n); l->pos += n;
}
static char *rptr(leitor *l, int n) {                 /* ponteiro para dentro do buffer */
    if (n < 0 || l->pos + n > l->len) { l->ruim = 1; return 0; }
    char *p = (char *)l->b + l->pos; l->pos += n; return p;
}
static bu32 rstrs(leitor *l, char **dest, bu32 max) { /* u32 n e n strings terminadas em NUL */
    bu32 n = r32(l), i;
    for (i = 0; i < n && !l->ruim; i++) {
        int k = l->pos;
        while (k < l->len && l->b[k]) k++;
        if (k >= l->len) { l->ruim = 1; break; }
        if (i < max) dest[i] = (char *)l->b + l->pos;
        l->pos = k + 1;
    }
    return n < max ? n : max;
}
/* tipo de endereço desconhecido: o macOS não lê bytes de endereço e segue */
static void ender(leitor *l, bu32 tipo, bu32 *dest) {
    if (tipo == AU_IPv4) rmem(l, dest, 4);
    else if (tipo == AU_IPv6) rmem(l, dest, 16);
}

int au_fetch_tok(tokenstr_t *tok, bu8 *buf, int len) {
    if (!tok || !buf || len < 1) { BERRNO = B_EINVAL; return -1; }
    leitor L = {buf, len, 1, 0}, *l = &L;
    memset(&tok->tt, 0, sizeof tok->tt);
    tok->id = buf[0];
    tok->data = buf;
    switch (tok->id) {
    case AUT_HEADER32:
        tok->tt.hdr32.size = r32(l); tok->tt.hdr32.version = r8(l); tok->tt.hdr32.e_type = r16(l);
        tok->tt.hdr32.e_mod = r16(l); tok->tt.hdr32.s = r32(l); tok->tt.hdr32.ms = r32(l);
        break;
    case AUT_HEADER32_EX:
        tok->tt.hdr32_ex.size = r32(l); tok->tt.hdr32_ex.version = r8(l); tok->tt.hdr32_ex.e_type = r16(l);
        tok->tt.hdr32_ex.e_mod = r16(l); tok->tt.hdr32_ex.ad_type = r32(l);
        ender(l, tok->tt.hdr32_ex.ad_type, tok->tt.hdr32_ex.addr);
        tok->tt.hdr32_ex.s = r32(l); tok->tt.hdr32_ex.ms = r32(l);
        break;
    case AUT_HEADER64:
        tok->tt.hdr64.size = r32(l); tok->tt.hdr64.version = r8(l); tok->tt.hdr64.e_type = r16(l);
        tok->tt.hdr64.e_mod = r16(l); tok->tt.hdr64.s = r64(l); tok->tt.hdr64.ms = r64(l);
        break;
    case AUT_HEADER64_EX:
        tok->tt.hdr64_ex.size = r32(l); tok->tt.hdr64_ex.version = r8(l); tok->tt.hdr64_ex.e_type = r16(l);
        tok->tt.hdr64_ex.e_mod = r16(l); tok->tt.hdr64_ex.ad_type = r32(l);
        ender(l, tok->tt.hdr64_ex.ad_type, tok->tt.hdr64_ex.addr);
        tok->tt.hdr64_ex.s = r64(l); tok->tt.hdr64_ex.ms = r64(l);
        break;
    case AUT_TRAILER:
        tok->tt.trail.magic = r16(l); tok->tt.trail.count = r32(l);
        break;
    case AUT_ARG32:
        tok->tt.arg32.no = r8(l); tok->tt.arg32.val = r32(l); tok->tt.arg32.len = r16(l);
        tok->tt.arg32.text = rptr(l, tok->tt.arg32.len);
        break;
    case AUT_ARG64:
        tok->tt.arg64.no = r8(l); tok->tt.arg64.val = r64(l); tok->tt.arg64.len = r16(l);
        tok->tt.arg64.text = rptr(l, tok->tt.arg64.len);
        break;
    case AUT_DATA: {
        tok->tt.arb.howtopr = r8(l); tok->tt.arb.bu = r8(l); tok->tt.arb.uc = r8(l);
        int u = unidade(tok->tt.arb.bu);
        if (!u) { l->ruim = 1; break; }
        tok->tt.arb.data = (bu8 *)rptr(l, u * tok->tt.arb.uc);
        break;
    }
    case AUT_ATTR: case AUT_ATTR32:
        tok->tt.attr32.mode = r32(l); tok->tt.attr32.uid = r32(l); tok->tt.attr32.gid = r32(l);
        tok->tt.attr32.fsid = r32(l); tok->tt.attr32.nid = r64(l); tok->tt.attr32.dev = r32(l);
        break;
    case AUT_ATTR64:
        tok->tt.attr64.mode = r32(l); tok->tt.attr64.uid = r32(l); tok->tt.attr64.gid = r32(l);
        tok->tt.attr64.fsid = r32(l); tok->tt.attr64.nid = r64(l); tok->tt.attr64.dev = r64(l);
        break;
    case AUT_EXIT:
        tok->tt.exit.status = r32(l); tok->tt.exit.ret = r32(l);
        break;
    case AUT_EXEC_ARGS: tok->tt.execarg.count = rstrs(l, tok->tt.execarg.text, AUDIT_MAX_ARGS); break;
    case AUT_EXEC_ENV: tok->tt.execenv.count = rstrs(l, tok->tt.execenv.text, AUDIT_MAX_ENV); break;
    case AUT_CERT_HASH: tok->tt.cert_hash.count = rstrs(l, tok->tt.cert_hash.text, AUDIT_MAX_CERT_HASH); break;
    case AUT_KRB5_PRINCIPAL: tok->tt.krb5_principal.count = rstrs(l, tok->tt.krb5_principal.text, AUDIT_MAX_KRB5_PRINCIPAL); break;
    case AUT_OTHER_FILE32:
        tok->tt.file.s = r32(l); tok->tt.file.ms = r32(l); tok->tt.file.len = r16(l);
        tok->tt.file.name = rptr(l, tok->tt.file.len);
        break;
    case AUT_NEWGROUPS:
        tok->tt.grps.no = r16(l);
        if (tok->tt.grps.no > AUDIT_MAX_GROUPS) { l->ruim = 1; break; }
        for (int i = 0; i < tok->tt.grps.no; i++) tok->tt.grps.list[i] = r32(l);
        break;
    case AUT_IN_ADDR: rmem(l, &tok->tt.inaddr.addr, 4); break;
    case AUT_IN_ADDR_EX:
        tok->tt.inaddr_ex.type = r32(l); ender(l, tok->tt.inaddr_ex.type, tok->tt.inaddr_ex.addr);
        break;
    case AUT_IP:
        tok->tt.ip.version = r8(l); tok->tt.ip.tos = r8(l); tok->tt.ip.len = r16(l); tok->tt.ip.id = r16(l);
        tok->tt.ip.offset = r16(l); tok->tt.ip.ttl = r8(l); tok->tt.ip.prot = r8(l); tok->tt.ip.chksm = r16(l);
        rmem(l, &tok->tt.ip.src, 4); rmem(l, &tok->tt.ip.dest, 4);
        break;
    case AUT_IPC: tok->tt.ipc.type = r8(l); tok->tt.ipc.id = r32(l); break;
    case AUT_IPC_PERM:
        tok->tt.ipcperm.uid = r32(l); tok->tt.ipcperm.gid = r32(l); tok->tt.ipcperm.puid = r32(l);
        tok->tt.ipcperm.pgid = r32(l); tok->tt.ipcperm.mode = r32(l); tok->tt.ipcperm.seq = r32(l);
        tok->tt.ipcperm.key = r32(l);
        break;
    case AUT_IPORT: tok->tt.iport.port = r16(l); break;
    case AUT_OPAQUE: tok->tt.opaque.size = r16(l); tok->tt.opaque.data = rptr(l, tok->tt.opaque.size); break;
    case AUT_PATH: tok->tt.path.len = r16(l); tok->tt.path.path = rptr(l, tok->tt.path.len); break;
    case AUT_TEXT: tok->tt.text.len = r16(l); tok->tt.text.text = rptr(l, tok->tt.text.len); break;
    case AUT_ZONENAME: tok->tt.zonename.len = r16(l); tok->tt.zonename.zonename = rptr(l, tok->tt.zonename.len); break;
    case AUT_PROCESS32: case AUT_SUBJECT32: {
        au_proc32_t *p = &tok->tt.proc32;
        p->auid = r32(l); p->euid = r32(l); p->egid = r32(l); p->ruid = r32(l); p->rgid = r32(l);
        p->pid = r32(l); p->sid = r32(l); p->tid.port = r32(l); rmem(l, &p->tid.addr, 4);
        break;
    }
    case AUT_PROCESS64: case AUT_SUBJECT64: {
        au_proc64_t *p = &tok->tt.proc64;
        p->auid = r32(l); p->euid = r32(l); p->egid = r32(l); p->ruid = r32(l); p->rgid = r32(l);
        p->pid = r32(l); p->sid = r32(l); p->tid.port = r64(l); rmem(l, &p->tid.addr, 4);
        break;
    }
    case AUT_PROCESS32_EX: case AUT_SUBJECT32_EX: {
        au_proc32ex_t *p = &tok->tt.proc32_ex;
        p->auid = r32(l); p->euid = r32(l); p->egid = r32(l); p->ruid = r32(l); p->rgid = r32(l);
        p->pid = r32(l); p->sid = r32(l); p->tid.port = r32(l); p->tid.type = r32(l);
        ender(l, p->tid.type, p->tid.addr);
        break;
    }
    case AUT_PROCESS64_EX: case AUT_SUBJECT64_EX: {
        au_proc64ex_t *p = &tok->tt.proc64_ex;
        p->auid = r32(l); p->euid = r32(l); p->egid = r32(l); p->ruid = r32(l); p->rgid = r32(l);
        p->pid = r32(l); p->sid = r32(l); p->tid.port = r64(l); p->tid.type = r32(l);
        ender(l, p->tid.type, p->tid.addr);
        break;
    }
    case AUT_RETURN32: tok->tt.ret32.status = r8(l); tok->tt.ret32.ret = r32(l); break;
    case AUT_RETURN64: tok->tt.ret64.err = r8(l); tok->tt.ret64.val = r64(l); break;
    case AUT_SEQ: tok->tt.seq.seqno = r32(l); break;
    case AUT_SOCKET:
        tok->tt.socket.type = r16(l); rmem(l, &tok->tt.socket.l_port, 2); rmem(l, &tok->tt.socket.l_addr, 4);
        /* o libbsm do macOS grava o endereço remoto por cima do local e não preenche o remoto (medido): igual aqui */
        rmem(l, &tok->tt.socket.r_port, 2); rmem(l, &tok->tt.socket.l_addr, 4); tok->tt.socket.r_addr = 0;
        break;
    case AUT_SOCKET_EX: {
        au_socket_ex32_t *s = &tok->tt.socket_ex32;
        s->domain = r16(l); s->type = r16(l); s->atype = r16(l);
        rmem(l, &s->l_port, 2); ender(l, s->atype, s->l_addr);
        rmem(l, &s->r_port, 2); ender(l, s->atype, s->r_addr);
        break;
    }
    case AUT_SOCKINET32:
        tok->tt.sockinet_ex32.family = r16(l); rmem(l, &tok->tt.sockinet_ex32.port, 2);
        rmem(l, &tok->tt.sockinet_ex32.addr[0], 4);
        break;
    case AUT_SOCKINET128:
        tok->tt.sockinet_ex32.family = r16(l); tok->tt.sockinet_ex32.port = r16(l);
        rmem(l, tok->tt.sockinet_ex32.addr, 16);
        break;
    case AUT_SOCKUNIX: {
        tok->tt.sockunix.family = r16(l);
        int k = l->pos;
        while (k < len && buf[k] && k - l->pos < 103) k++;
        if (k >= len) { l->ruim = 1; break; }
        memcpy(tok->tt.sockunix.path, buf + l->pos, (bsize)(k - l->pos));
        tok->tt.sockunix.path[k - l->pos] = 0;
        l->pos = k + 1;
        break;
    }
    case AUT_IDENTITY: {
        au_identity_t *d = &tok->tt.identity;
        d->signer_type = r32(l);
        d->signing_id_len = r16(l); d->signing_id = rptr(l, d->signing_id_len); d->signing_id_truncated = r8(l);
        d->team_id_len = r16(l); d->team_id = rptr(l, d->team_id_len); d->team_id_truncated = r8(l);
        d->cdhash_len = r16(l); d->cdhash = (bu8 *)rptr(l, d->cdhash_len);
        break;
    }
    default:                                          /* id desconhecido: o macOS recusa o token */
        tok->tt.invalid.length = 0;
        tok->tt.invalid.data = (char *)buf + 1;
        tok->len = 1;
        return -1;
    }
    if (l->ruim) return -1;                           /* truncado: -1 sem mexer no errno, como no macOS */
    tok->len = (bsize)l->pos;
    return 0;
}

/* um registro inteiro do arquivo de trilha: cabeçalho (com o tamanho total) ou o token de arquivo */
int au_read_rec(BFILE *fp, bu8 **buf) {
    bu8 t;
    if (!fp || !buf) { BERRNO = B_EINVAL; return -1; }
    if (fread(&t, 1, 1, fp) != 1) return -1;
    if (t == AUT_HEADER32 || t == AUT_HEADER32_EX || t == AUT_HEADER64 || t == AUT_HEADER64_EX) {
        bu8 s[4];
        if (fread(s, 1, 4, fp) != 4) return -1;
        bu32 tam = (bu32)s[0] << 24 | (bu32)s[1] << 16 | (bu32)s[2] << 8 | s[3];
        if (tam < 5 || tam > 0x7fffffff) { BERRNO = B_EINVAL; return -1; }
        bu8 *b = malloc(tam);
        if (!b) { BERRNO = B_ENOMEM; return -1; }
        b[0] = t; memcpy(b + 1, s, 4);
        if (fread(b + 5, 1, tam - 5, fp) != tam - 5) { free(b); return -1; }
        *buf = b;
        return (int)tam;
    }
    if (t == AUT_OTHER_FILE32) {
        bu8 c[10];
        if (fread(c, 1, 10, fp) != 10) return -1;
        bu32 nl = (bu32)(c[8] << 8 | c[9]);
        bu32 tam = 1 + 10 + nl;
        bu8 *b = malloc(tam);
        if (!b) { BERRNO = B_ENOMEM; return -1; }
        b[0] = t; memcpy(b + 1, c, 10);
        if (nl && fread(b + 11, 1, nl, fp) != nl) { free(b); return -1; }
        *buf = b;
        return (int)tam;
    }
    BERRNO = B_EINVAL;
    return -1;
}
