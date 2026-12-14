/*
 * mOS libSystem — libapr-1 (APR 1.x do macOS): pastas (apr_dir_*), operações por nome de arquivo (remover, renomear,
 * copiar, anexar, link, atributos, mtime, permissões), apr_file_mktemp, apr_os_dir_*, apr_mmap_* e apr_shm_*.
 * Código original do mOS escrito a partir de apr_file_io.h, apr_file_info.h, apr_mmap.h e apr_shm.h.
 */
#include "apr_onda12_e.h"

/* ---------------------------------------------------------------- pastas */
static apr_status_t dir_limpa(void *d) {
    apr_dir_t *dir = d;
    if (!dir->dirstruct) return APR_SUCCESS;
    int r = closedir(dir->dirstruct);
    dir->dirstruct = 0;
    return r == 0 ? APR_SUCCESS : mos_apr12e_erro();
}

apr_status_t apr_dir_open(apr_dir_t **new_dir, const char *dirname, apr_pool_t *pool) {
    DIR *d = opendir(dirname);
    if (!d) return mos_apr12e_erro();
    apr_dir_t *dir = apr_pcalloc(pool, sizeof *dir);
    dir->pool = pool;
    dir->dirname = apr_pstrdup(pool, dirname);
    dir->dirstruct = d;
    apr_pool_cleanup_register(pool, dir, dir_limpa, apr_pool_cleanup_null);
    *new_dir = dir;
    return APR_SUCCESS;
}
apr_status_t apr_dir_close(apr_dir_t *thedir) {
    apr_status_t rv = dir_limpa(thedir);
    apr_pool_cleanup_kill(thedir->pool, thedir, dir_limpa);
    return rv;
}

static apr_filetype_e tipo_dirent(unsigned char t) {
    switch (t) {
    case 8: return APR_REG;                               /* DT_REG */
    case 4: return APR_DIR;                               /* DT_DIR */
    case 2: return APR_CHR;
    case 6: return APR_BLK;
    case 1: return APR_PIPE;
    case 10: return APR_LNK;
    case 12: return APR_SOCK;
    default: return APR_UNKFILE;
    }
}

apr_status_t apr_dir_read(apr_finfo_t *finfo, apr_int32_t wanted, apr_dir_t *thedir) {
    if (!thedir->dirstruct) return APR_EBADF;
    *__error() = 0;
    struct dirent *e = readdir(thedir->dirstruct);
    if (!e) {
        int er = *__error();
        return er ? er : APR_ENOENT;                      /* fim da pasta: APR_ENOENT, como o APR no Unix */
    }
    thedir->entry = e;
    memset(finfo, 0, sizeof *finfo);
    finfo->pool = thedir->pool;
    char *nome = apr_pstrdup(thedir->pool, e->d_name);
    apr_status_t rv = APR_SUCCESS;
    /* além do nome, inode e tipo que o readdir dá, o resto exige stat */
    apr_int32_t sem_stat = APR_FINFO_NAME | APR_FINFO_INODE | APR_FINFO_TYPE;
    if (wanted & ~sem_stat) {
        char *cam = apr_pstrcat(thedir->pool, thedir->dirname,
                                thedir->dirname[strlen(thedir->dirname) - 1] == '/' ? "" : "/", nome, (char *)0);
        rv = apr_stat(finfo, cam, wanted | APR_FINFO_LINK, thedir->pool);
        if (rv == APR_INCOMPLETE || rv == APR_SUCCESS) rv = APR_SUCCESS;
        else {
            /* sem stat (entrada sumiu, sem permissão): fica só o que o readdir deu */
            memset(finfo, 0, sizeof *finfo);
            finfo->pool = thedir->pool;
            rv = APR_SUCCESS;
        }
        finfo->fname = 0;
    }
    if (!(finfo->valid & APR_FINFO_INODE)) { finfo->inode = e->d_ino; finfo->valid |= APR_FINFO_INODE; }
    if (!(finfo->valid & APR_FINFO_TYPE) && e->d_type) {
        finfo->filetype = tipo_dirent(e->d_type);
        finfo->valid |= APR_FINFO_TYPE;
    }
    finfo->name = nome;
    finfo->valid |= APR_FINFO_NAME;
    if (wanted & ~finfo->valid) rv = APR_INCOMPLETE;
    return rv;
}
apr_status_t apr_dir_rewind(apr_dir_t *thedir) {
    if (!thedir->dirstruct) return APR_EBADF;
    rewinddir(thedir->dirstruct);
    return APR_SUCCESS;
}

apr_status_t apr_dir_make(const char *path, apr_fileperms_t perm, apr_pool_t *pool) {
    (void)pool;
    mode_t m = perm == APR_FPROT_OS_DEFAULT ? 0777 : mos_apr12e_perms2mode(perm);
    return mkdir(path, m) == 0 ? APR_SUCCESS : mos_apr12e_erro();
}
apr_status_t apr_dir_make_recursive(const char *path, apr_fileperms_t perm, apr_pool_t *pool) {
    apr_status_t rv = apr_dir_make(path, perm, pool);
    if (rv == APR_SUCCESS || rv == APR_EEXIST) return rv == APR_EEXIST ? APR_SUCCESS : rv;
    if (rv != APR_ENOENT) return rv;
    /* cria o pai e tenta de novo */
    char *pai = apr_pstrdup(pool, path);
    size_t n = strlen(pai);
    while (n > 1 && pai[n - 1] == '/') pai[--n] = 0;
    char *b = strrchr(pai, '/');
    if (!b || b == pai) return rv;
    *b = 0;
    rv = apr_dir_make_recursive(pai, perm, pool);
    if (rv != APR_SUCCESS) return rv;
    rv = apr_dir_make(path, perm, pool);
    return rv == APR_EEXIST ? APR_SUCCESS : rv;
}
apr_status_t apr_dir_remove(const char *path, apr_pool_t *pool) {
    (void)pool;
    return rmdir(path) == 0 ? APR_SUCCESS : mos_apr12e_erro();
}

apr_status_t apr_os_dir_get(apr_os_dir_t **thedir, apr_dir_t *dir) {
    if (!dir) return APR_ENODIR;
    *thedir = dir->dirstruct;
    return APR_SUCCESS;
}
apr_status_t apr_os_dir_put(apr_dir_t **dir, apr_os_dir_t *thedir, apr_pool_t *cont) {
    if (!*dir) {
        *dir = apr_pcalloc(cont, sizeof **dir);
        (*dir)->pool = cont;
        (*dir)->dirname = apr_pstrdup(cont, ".");
    }
    (*dir)->dirstruct = thedir;
    return APR_SUCCESS;
}

/* ---------------------------------------------------------------- por nome */
apr_status_t apr_file_remove(const char *path, apr_pool_t *pool) {
    (void)pool;
    return unlink(path) == 0 ? APR_SUCCESS : mos_apr12e_erro();
}
apr_status_t apr_file_rename(const char *from_path, const char *to_path, apr_pool_t *pool) {
    (void)pool;
    return rename(from_path, to_path) == 0 ? APR_SUCCESS : mos_apr12e_erro();
}
apr_status_t apr_file_link(const char *from_path, const char *to_path) {
    return link(from_path, to_path) == 0 ? APR_SUCCESS : mos_apr12e_erro();
}
apr_status_t apr_file_perms_set(const char *fname, apr_fileperms_t perms) {
    return chmod(fname, mos_apr12e_perms2mode(perms)) == 0 ? APR_SUCCESS : mos_apr12e_erro();
}

apr_status_t apr_file_attrs_set(const char *fname, apr_fileattrs_t attributes, apr_fileattrs_t attr_mask,
                                apr_pool_t *pool) {
    (void)pool;
    struct stat st;
    /* HIDDEN não tem efeito no Unix: o APR ignora; sem READONLY/EXECUTABLE na máscara não há o que fazer */
    if (!(attr_mask & (APR_FILE_ATTR_READONLY | APR_FILE_ATTR_EXECUTABLE))) return APR_SUCCESS;
    if (stat(fname, &st) != 0) return mos_apr12e_erro();
    mode_t m = st.st_mode & 07777;
    if (attr_mask & APR_FILE_ATTR_READONLY) {
        if (attributes & APR_FILE_ATTR_READONLY) m &= ~0222;
        else m |= 0200;
    }
    if (attr_mask & APR_FILE_ATTR_EXECUTABLE) {
        if (attributes & APR_FILE_ATTR_EXECUTABLE) m |= 0111;
        else m &= ~0111;
    }
    return chmod(fname, m) == 0 ? APR_SUCCESS : mos_apr12e_erro();
}

apr_status_t apr_file_mtime_set(const char *fname, apr_time_t mtime, apr_pool_t *pool) {
    (void)pool;
    struct stat st;
    if (stat(fname, &st) != 0) return mos_apr12e_erro();
    struct timeval tv[2];
    tv[0].tv_sec = st.st_atimespec.tv_sec;
    tv[0].tv_usec = (int)(st.st_atimespec.tv_nsec / 1000);
    tv[1].tv_sec = (long)(mtime / APR_USEC_PER_SEC);
    tv[1].tv_usec = (int)(mtime % APR_USEC_PER_SEC);
    if (tv[1].tv_usec < 0) { tv[1].tv_usec += 1000000; tv[1].tv_sec--; }
    return utimes(fname, tv) == 0 ? APR_SUCCESS : mos_apr12e_erro();
}

static apr_status_t transfere(const char *de, const char *para, apr_fileperms_t perms, int anexa, apr_pool_t *pool) {
    apr_file_t *fe, *fs;
    apr_status_t rv = apr_file_open(&fe, de, APR_FOPEN_READ, APR_FPROT_OS_DEFAULT, pool);
    if (rv != APR_SUCCESS) return rv;
    if (perms == APR_FPROT_FILE_SOURCE_PERMS) {
        apr_finfo_t fi;
        rv = apr_file_info_get(&fi, APR_FINFO_PROT, fe);
        if (rv != APR_SUCCESS && rv != APR_INCOMPLETE) { apr_file_close(fe); return rv; }
        perms = fi.protection;
    }
    apr_int32_t fl = APR_FOPEN_WRITE | APR_FOPEN_CREATE | (anexa ? APR_FOPEN_APPEND : APR_FOPEN_TRUNCATE);
    rv = apr_file_open(&fs, para, fl, perms, pool);
    if (rv != APR_SUCCESS) { apr_file_close(fe); return rv; }
    char *buf = malloc(65536);
    if (!buf) { apr_file_close(fe); apr_file_close(fs); return APR_ENOMEM; }
    for (;;) {
        apr_size_t n = 65536;
        rv = apr_file_read(fe, buf, &n);
        if (rv == APR_EOF) { rv = APR_SUCCESS; break; }
        if (rv != APR_SUCCESS) break;
        rv = apr_file_write_full(fs, buf, n, 0);
        if (rv != APR_SUCCESS) break;
    }
    free(buf);
    apr_status_t r1 = apr_file_close(fe), r2 = apr_file_close(fs);
    if (rv == APR_SUCCESS) rv = r1 != APR_SUCCESS ? r1 : r2;
    return rv;
}
apr_status_t apr_file_copy(const char *from_path, const char *to_path, apr_fileperms_t perms, apr_pool_t *pool) {
    return transfere(from_path, to_path, perms, 0, pool);
}
apr_status_t apr_file_append(const char *from_path, const char *to_path, apr_fileperms_t perms, apr_pool_t *pool) {
    return transfere(from_path, to_path, perms, 1, pool);
}

apr_status_t apr_file_mktemp(apr_file_t **fp, char *templ, apr_int32_t flags, apr_pool_t *p) {
    if (!flags)
        flags = APR_FOPEN_CREATE | APR_FOPEN_READ | APR_FOPEN_WRITE | APR_FOPEN_EXCL | APR_FOPEN_DELONCLOSE;
    int fd = mkstemp(templ);                              /* 0600, como o APR */
    if (fd < 0) return mos_apr12e_erro();
    int fl = fcntl(fd, F_GETFD, 0);
    if (fl >= 0) fcntl(fd, F_SETFD, fl | FD_CLOEXEC);
    apr_status_t rv = mos_apr12e_arq_novo(fp, fd, templ, flags, p, !(flags & APR_FOPEN_NOCLEANUP));
    if (rv != APR_SUCCESS) { close(fd); unlink(templ); }
    return rv;
}

/* ---------------------------------------------------------------- mmap */
static apr_status_t mmap_limpa(void *d) {
    apr_mmap_t *m = d;
    if (!m->mm) return APR_EBUSY;                         /* já apagado */
    if (m->link.next == m) {                              /* último que usa o mapeamento */
        if (munmap(m->mm, m->size) != 0) return mos_apr12e_erro();
    } else {
        m->link.prev->link.next = m->link.next;
        m->link.next->link.prev = m->link.prev;
    }
    m->mm = 0;
    m->link.next = m->link.prev = m;
    return APR_SUCCESS;
}
apr_status_t apr_mmap_create(apr_mmap_t **newmmap, apr_file_t *file, apr_off_t offset, apr_size_t size, apr_int32_t flag,
                             apr_pool_t *cntxt) {
    if (size == 0) return APR_EINVAL;
    if (file->buffered) apr_file_flush(file);
    int prot = 0;
    if (flag & APR_MMAP_READ) prot |= PROT_READ;
    if (flag & APR_MMAP_WRITE) prot |= PROT_WRITE;
    void *a = mmap(0, size, prot, MAP_SHARED, file->filedes, offset);
    if (a == MAP_FAILED) { *newmmap = 0; return mos_apr12e_erro(); }
    apr_mmap_t *m = apr_pcalloc(cntxt, sizeof *m);
    m->cntxt = cntxt;
    m->mm = a;
    m->size = size;
    m->link.next = m->link.prev = m;
    apr_pool_cleanup_register(cntxt, m, mmap_limpa, apr_pool_cleanup_null);
    *newmmap = m;
    return APR_SUCCESS;
}
apr_status_t apr_mmap_dup(apr_mmap_t **new_mmap, apr_mmap_t *old_mmap, apr_pool_t *p) {
    apr_mmap_t *m = apr_pmemdup(p, old_mmap, sizeof *m);
    m->cntxt = p;
    /* entra no anel dos que dividem o mapeamento; o munmap fica para o último */
    m->link.next = old_mmap->link.next;
    m->link.prev = old_mmap;
    old_mmap->link.next->link.prev = m;
    old_mmap->link.next = m;
    apr_pool_cleanup_register(p, m, mmap_limpa, apr_pool_cleanup_null);
    *new_mmap = m;
    return APR_SUCCESS;
}
apr_status_t apr_mmap_delete(apr_mmap_t *mm) {
    apr_status_t rv = mmap_limpa(mm);
    if (rv == APR_SUCCESS) apr_pool_cleanup_kill(mm->cntxt, mm, mmap_limpa);
    return rv;
}
apr_status_t apr_mmap_offset(void **addr, apr_mmap_t *mm, apr_off_t offset) {
    if (offset < 0 || (apr_size_t)offset > mm->size) return APR_EINVAL;
    *addr = (char *)mm->mm + offset;
    return APR_SUCCESS;
}

/* ---------------------------------------------------------------- shm */
struct apr_shm_t {
    apr_pool_t *pool;
    void *base;
    apr_size_t realsize, reqsize;
    char *filename;                                       /* 0: anônimo */
    int dono;                                             /* criou (destroy) ou só anexou (detach) */
};

static apr_status_t shm_desmapeia(apr_shm_t *m) {
    if (!m->base) return APR_SUCCESS;
    int r = munmap(m->base, m->realsize);
    m->base = 0;
    return r == 0 ? APR_SUCCESS : mos_apr12e_erro();
}
static apr_status_t shm_limpa_dono(void *d) {
    apr_shm_t *m = d;
    apr_status_t rv = shm_desmapeia(m);
    if (m->filename && unlink(m->filename) != 0 && rv == APR_SUCCESS && *__error() != ENOENT) rv = mos_apr12e_erro();
    return rv;
}
static apr_status_t shm_limpa_anexo(void *d) { return shm_desmapeia(d); }

apr_status_t apr_shm_create_ex(apr_shm_t **m, apr_size_t reqsize, const char *filename, apr_pool_t *pool,
                               apr_int32_t flags) {
    (void)flags;                                          /* APR_SHM_NS_*: só valem no Windows */
    if (reqsize == 0) return APR_EINVAL;
    apr_shm_t *s = apr_pcalloc(pool, sizeof *s);
    s->pool = pool;
    s->reqsize = reqsize;
    s->realsize = reqsize;
    s->dono = 1;
    if (!filename) {
        void *a = mmap(0, reqsize, PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANON, -1, 0);
        if (a == MAP_FAILED) return mos_apr12e_erro();
        s->base = a;
    } else {
        /* segmento nomeado: um arquivo do tamanho pedido, mapeado em MAP_SHARED */
        int fd = open(filename, O_RDWR | O_CREAT | O_EXCL | O_CLOEXEC, 0600);
        if (fd < 0) return mos_apr12e_erro();
        if (ftruncate(fd, (off_t)reqsize) != 0) {
            apr_status_t rv = mos_apr12e_erro();
            close(fd);
            unlink(filename);
            return rv;
        }
        void *a = mmap(0, reqsize, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
        apr_status_t rv = a == MAP_FAILED ? mos_apr12e_erro() : APR_SUCCESS;
        close(fd);
        if (rv != APR_SUCCESS) { unlink(filename); return rv; }
        s->base = a;
        s->filename = apr_pstrdup(pool, filename);
    }
    apr_pool_cleanup_register(pool, s, shm_limpa_dono, apr_pool_cleanup_null);
    *m = s;
    return APR_SUCCESS;
}
apr_status_t apr_shm_create(apr_shm_t **m, apr_size_t reqsize, const char *filename, apr_pool_t *pool) {
    return apr_shm_create_ex(m, reqsize, filename, pool, 0);
}
apr_status_t apr_shm_attach_ex(apr_shm_t **m, const char *filename, apr_pool_t *pool, apr_int32_t flags) {
    (void)flags;
    if (!filename) return APR_EINVAL;                     /* anônimo não se anexa: o filho herda */
    int fd = open(filename, O_RDWR | O_CLOEXEC, 0);
    if (fd < 0) return mos_apr12e_erro();
    struct stat st;
    if (fstat(fd, &st) != 0) { apr_status_t rv = mos_apr12e_erro(); close(fd); return rv; }
    if (st.st_size <= 0) { close(fd); return APR_EINVAL; }
    void *a = mmap(0, (size_t)st.st_size, PROT_READ | PROT_WRITE, MAP_SHARED, fd, 0);
    apr_status_t rv = a == MAP_FAILED ? mos_apr12e_erro() : APR_SUCCESS;
    close(fd);
    if (rv != APR_SUCCESS) return rv;
    apr_shm_t *s = apr_pcalloc(pool, sizeof *s);
    s->pool = pool;
    s->base = a;
    s->realsize = s->reqsize = (apr_size_t)st.st_size;
    s->filename = apr_pstrdup(pool, filename);
    apr_pool_cleanup_register(pool, s, shm_limpa_anexo, apr_pool_cleanup_null);
    *m = s;
    return APR_SUCCESS;
}
apr_status_t apr_shm_attach(apr_shm_t **m, const char *filename, apr_pool_t *pool) {
    return apr_shm_attach_ex(m, filename, pool, 0);
}
apr_status_t apr_shm_destroy(apr_shm_t *m) {
    if (!m->dono) return APR_EINVAL;
    apr_pool_cleanup_kill(m->pool, m, shm_limpa_dono);
    return shm_limpa_dono(m);
}
apr_status_t apr_shm_detach(apr_shm_t *m) {
    if (m->dono) return APR_EINVAL;                       /* quem criou usa apr_shm_destroy */
    apr_pool_cleanup_kill(m->pool, m, shm_limpa_anexo);
    return shm_limpa_anexo(m);
}
apr_status_t apr_shm_remove(const char *filename, apr_pool_t *pool) {
    (void)pool;
    return unlink(filename) == 0 ? APR_SUCCESS : mos_apr12e_erro();
}
apr_status_t apr_shm_delete(apr_shm_t *m) {
    if (!m->filename) return APR_ENOTIMPL;                /* anônimo não tem nome para remover */
    return apr_shm_remove(m->filename, m->pool);
}
void *apr_shm_baseaddr_get(const apr_shm_t *m) { return m->base; }
apr_size_t apr_shm_size_get(const apr_shm_t *m) { return m->reqsize; }
apr_pool_t *apr_shm_pool_get(const apr_shm_t *m) { return m->pool; }
apr_status_t apr_shm_perms_set(void *d, apr_fileperms_t perms, apr_uid_t uid, apr_gid_t gid) {
    apr_shm_t *m = d;
    if (!m->filename) return APR_ENOTIMPL;                /* anônimo: sem dono no sistema de arquivos */
    if (chmod(m->filename, mos_apr12e_perms2mode(perms)) != 0) return mos_apr12e_erro();
    if (chown(m->filename, uid, gid) != 0 && *__error() != EPERM) return mos_apr12e_erro();
    return APR_SUCCESS;
}
apr_status_t apr_os_shm_get(apr_os_shm_t *osshm, apr_shm_t *shm) { *osshm = shm->base; return APR_SUCCESS; }
apr_status_t apr_os_shm_put(apr_shm_t **shm, apr_os_shm_t *osshm, apr_pool_t *cont) {
    /* só o endereço: o tamanho não vem junto (o APR no Unix também devolve o segmento sem tamanho) */
    apr_shm_t *s = apr_pcalloc(cont, sizeof *s);
    s->pool = cont;
    s->base = *osshm;
    *shm = s;
    return APR_SUCCESS;
}
