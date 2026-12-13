/*
 * mOS libSystem — libsystem_c: o que faltava das variantes "x" com filesec_t (<sys/stat.h>, <sys/fcntl.h>), o
 * dirstat_np (<dirstat.h>), o __opendir2 do <dirent.h> antigo e o arc4random_stir.
 *
 *   lstatx_np(path, st, fsec)        lstat + dono/grupo/modo no filesec (statx_np/fstatx_np: corpus2.c)
 *   chmodx_np / fchmodx_np(fsec)     aplica modo e dono/grupo que o filesec tiver; a ACL não é aplicada (o mOS não
 *                                    guarda ACL no disco): se ela for a única coisa no filesec, nada muda e devolve 0
 *   filesec_query_property(f, p, &v) v = 1 se a propriedade está definida
 *   dirstat_np/dirstatat_np          soma o tamanho alocado (st_blocks * 512) e conta os descendentes da pasta
 *   __opendir2(nome, flags)          opendir; os DTF_* (esconder whiteouts, nodup, rewind) não mudam nada aqui
 *   arc4random_stir                  não faz nada desde o macOS 10.12 (o arc4random lê a entropia do kernel)
 * Código próprio. Usa só a API pública do filesec (filesec_get_property/filesec_set_property em corpus2.c).
 */
#include "sys.h"

typedef struct {
    u32 st_dev; u16 st_mode, st_nlink; u64 st_ino; u32 st_uid, st_gid, st_rdev;
    i64 atime, atime_ns, mtime, mtime_ns, ctime, ctime_ns, btime, btime_ns;
    i64 st_size, st_blocks; i32 st_blksize; u32 st_flags, st_gen; i32 lspare; i64 qspare[2];
} mac_stat_t;
typedef struct { u64 d_ino, d_seekoff; u16 d_reclen, d_namlen; u8 d_type; char d_name[1024]; } mac_dirent_t;

int lstat(const char *p, mac_stat_t *st);
int fstatat(int fd, const char *p, mac_stat_t *st, int flag);
int chmod(const char *p, u16 m);
int fchmod(int fd, u16 m);
int chown(const char *p, u32 u, u32 g);
int fchown(int fd, u32 u, u32 g);
void *opendir(const char *p);
mac_dirent_t *readdir(void *d);
int closedir(void *d);
size_t strlen(const char *s);
int filesec_get_property(void *f, int prop, void *out);
int filesec_set_property(void *f, int prop, const void *in);
const char *cx_at_path(int dirfd, const char *p, char *buf, size_t cap);   /* posixmore.c: dirfd -> caminho */

enum { FSP_OWNER = 1, FSP_GROUP = 2, FSP_UUID = 3, FSP_MODE = 4, FSP_ACL = 5, FSP_GRPUUID = 6 };
enum { E_NOENT = 2, E_INVAL = 22, E_NOTDIR = 20, E_NAMETOOLONG = 63 };

/* ---------------------------------------------------------------- filesec */
int filesec_query_property(void *f, int prop, int *valid) {
    if (!f || !valid || prop < FSP_OWNER || prop > FSP_GRPUUID) { cx_errno = E_INVAL; return -1; }
    u8 tmp[32];
    int salvo = cx_errno;
    if (filesec_get_property(f, prop, tmp) == 0) { *valid = 1; return 0; }
    if (cx_errno == E_NOENT) { cx_errno = salvo; *valid = 0; return 0; }
    return -1;
}

int lstatx_np(const char *path, mac_stat_t *st, void *fsec) {
    int r = lstat(path, st);
    if (r || !fsec) return r;
    u16 m = st->st_mode & 07777;
    filesec_set_property(fsec, FSP_OWNER, &st->st_uid);
    filesec_set_property(fsec, FSP_GROUP, &st->st_gid);
    filesec_set_property(fsec, FSP_MODE, &m);
    return 0;
}

/* modo, dono e grupo do filesec (só os definidos); -1 em uid/gid deixa o campo como está, como no chown */
static void fsec_attrs(void *fsec, int *has_mode, u16 *mode, u32 *uid, u32 *gid) {
    u32 v;
    *has_mode = filesec_get_property(fsec, FSP_MODE, mode) == 0;
    *uid = filesec_get_property(fsec, FSP_OWNER, &v) == 0 ? v : (u32)-1;
    *gid = filesec_get_property(fsec, FSP_GROUP, &v) == 0 ? v : (u32)-1;
}

int chmodx_np(const char *path, void *fsec) {
    if (!path || !fsec) { cx_errno = E_INVAL; return -1; }
    int salvo = cx_errno, hm; u16 m; u32 u, g;
    fsec_attrs(fsec, &hm, &m, &u, &g);
    cx_errno = salvo;
    if ((u != (u32)-1 || g != (u32)-1) && chown(path, u, g) < 0) return -1;
    if (hm && chmod(path, m & 07777) < 0) return -1;
    return 0;
}

int fchmodx_np(int fd, void *fsec) {
    if (!fsec) { cx_errno = E_INVAL; return -1; }
    int salvo = cx_errno, hm; u16 m; u32 u, g;
    fsec_attrs(fsec, &hm, &m, &u, &g);
    cx_errno = salvo;
    if ((u != (u32)-1 || g != (u32)-1) && fchown(fd, u, g) < 0) return -1;
    if (hm && fchmod(fd, m & 07777) < 0) return -1;
    return 0;
}

/* ---------------------------------------------------------------- dirstat_np */
/* struct dirstat { off_t total_size; uint64_t descendants; } (o tamanho que o chamador passa pode ser menor:
 * só os campos que cabem são escritos). DIRSTAT_FAST_ONLY (1) pede para não andar a árvore quando o sistema de
 * arquivos não tem o total pronto; o mOS nunca tem, então devolve ENOTSUP como o macOS fora do APFS. */
typedef struct { i64 total_size; u64 descendants; } dirstat_t;

static int ds_walk(const char *path, dirstat_t *acc, int depth) {
    if (depth > 256) return 0;
    void *d = opendir(path);
    if (!d) return -1;
    mac_dirent_t *e;
    char filho[1024];
    size_t lp = strlen(path);
    while ((e = readdir(d))) {
        const char *n = e->d_name;
        if (n[0] == '.' && (!n[1] || (n[1] == '.' && !n[2]))) continue;
        size_t ln = strlen(n);
        if (lp + ln + 2 > sizeof filho) continue;
        __builtin_memcpy(filho, path, lp);
        size_t k = lp;
        if (k && filho[k - 1] != '/') filho[k++] = '/';
        __builtin_memcpy(filho + k, n, ln + 1);
        mac_stat_t st;
        if (lstat(filho, &st) != 0) continue;
        acc->descendants++;
        acc->total_size += st.st_blocks * 512;
        if ((st.st_mode & 0170000) == 0040000) ds_walk(filho, acc, depth + 1);
    }
    closedir(d);
    return 0;
}

int dirstat_np(const char *path, int flags, void *ds, size_t size) {
    if (!path || !ds) { cx_errno = E_INVAL; return -1; }
    if (flags & 1) { cx_errno = 45; return -1; }               /* ENOTSUP */
    mac_stat_t st;
    if (lstat(path, &st) != 0) return -1;
    if ((st.st_mode & 0170000) != 0040000) { cx_errno = E_NOTDIR; return -1; }
    dirstat_t acc = {0, 0};
    if (ds_walk(path, &acc, 0) < 0) return -1;
    if (size > sizeof acc) size = sizeof acc;
    __builtin_memcpy(ds, &acc, size);
    return 0;
}

int dirstatat_np(int dfd, const char *path, int flags, void *ds, size_t size) {
    char buf[1024];
    const char *p = cx_at_path(dfd, path, buf, sizeof buf);
    if (!p) return -1;
    return dirstat_np(p, flags, ds, size);
}

/* ---------------------------------------------------------------- dirent antigo e arc4random */
void *__opendir2(const char *name, int flags) {
    (void)flags;
    return opendir(name);
}

void arc4random_stir(void) {}
