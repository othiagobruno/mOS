/*
 * mOS libSystem — libapr-1 (APR 1.x do macOS): apr_file_t com buffer opcional, pipes com tempo limite, stdin/out/err,
 * apr_stat e apr_file_info_get. Código original do mOS escrito a partir de apr_file_io.h / apr_file_info.h.
 * apr_status_t é o errno do Darwin (APR_FROM_OS_ERROR é a identidade no Unix).
 */
#include "apr_onda12_e.h"

/* ---------------------------------------------------------------- utilitários */
apr_status_t mos_apr12e_erro(void) { int e = *__error(); return e ? e : APR_EGENERAL; }

mode_t mos_apr12e_perms2mode(apr_fileperms_t p) {
    mode_t m = 0;
    if (p & APR_FPROT_USETID) m |= 04000;
    if (p & APR_FPROT_GSETID) m |= 02000;
    if (p & APR_FPROT_WSTICKY) m |= 01000;
    if (p & APR_FPROT_UREAD) m |= 0400;
    if (p & APR_FPROT_UWRITE) m |= 0200;
    if (p & APR_FPROT_UEXECUTE) m |= 0100;
    if (p & APR_FPROT_GREAD) m |= 040;
    if (p & APR_FPROT_GWRITE) m |= 020;
    if (p & APR_FPROT_GEXECUTE) m |= 010;
    if (p & APR_FPROT_WREAD) m |= 04;
    if (p & APR_FPROT_WWRITE) m |= 02;
    if (p & APR_FPROT_WEXECUTE) m |= 01;
    return m;
}
apr_fileperms_t mos_apr12e_mode2perms(mode_t m) {
    apr_fileperms_t p = 0;
    if (m & 04000) p |= APR_FPROT_USETID;
    if (m & 02000) p |= APR_FPROT_GSETID;
    if (m & 01000) p |= APR_FPROT_WSTICKY;
    if (m & 0400) p |= APR_FPROT_UREAD;
    if (m & 0200) p |= APR_FPROT_UWRITE;
    if (m & 0100) p |= APR_FPROT_UEXECUTE;
    if (m & 040) p |= APR_FPROT_GREAD;
    if (m & 020) p |= APR_FPROT_GWRITE;
    if (m & 010) p |= APR_FPROT_GEXECUTE;
    if (m & 04) p |= APR_FPROT_WREAD;
    if (m & 02) p |= APR_FPROT_WWRITE;
    if (m & 01) p |= APR_FPROT_WEXECUTE;
    return p;
}
apr_time_t mos_apr12e_ts(long s, long ns) { return (apr_time_t)s * APR_USEC_PER_SEC + ns / 1000; }

static apr_filetype_e tipo_de(mode_t m) {
    switch (m & S_IFMT) {
    case 0100000: return APR_REG;
    case 0040000: return APR_DIR;
    case 0020000: return APR_CHR;
    case 0060000: return APR_BLK;
    case 0010000: return APR_PIPE;
    case 0120000: return APR_LNK;
    case 0140000: return APR_SOCK;
    default: return APR_UNKFILE;
    }
}
void mos_apr12e_finfo(apr_finfo_t *f, const struct stat *st, apr_int32_t wanted, apr_pool_t *p) {
    f->pool = p;
    f->valid = APR_FINFO_MIN | APR_FINFO_IDENT | APR_FINFO_NLINK | APR_FINFO_OWNER | APR_FINFO_PROT | APR_FINFO_CSIZE;
    f->protection = mos_apr12e_mode2perms(st->st_mode);
    f->filetype = tipo_de(st->st_mode);
    f->user = st->st_uid;
    f->group = st->st_gid;
    f->size = st->st_size;
    f->csize = st->st_blocks * 512;
    f->device = st->st_dev;
    f->nlink = st->st_nlink;
    f->inode = st->st_ino;
    f->atime = mos_apr12e_ts(st->st_atimespec.tv_sec, st->st_atimespec.tv_nsec);
    f->mtime = mos_apr12e_ts(st->st_mtimespec.tv_sec, st->st_mtimespec.tv_nsec);
    f->ctime = mos_apr12e_ts(st->st_ctimespec.tv_sec, st->st_ctimespec.tv_nsec);
    if (wanted & APR_FINFO_LINK) f->valid |= APR_FINFO_LINK;
}

apr_status_t mos_apr12e_espera(int fd, int ler, apr_interval_time_t t) {
    struct pollfd pf = {fd, (short)(ler ? POLLIN : POLLOUT), 0};
    int ms = t < 0 ? -1 : (int)((t + 999) / 1000);
    for (;;) {
        int r = poll(&pf, 1, ms);
        if (r < 0 && *__error() == EINTR) continue;
        if (r < 0) return mos_apr12e_erro();
        if (r == 0) return APR_TIMEUP;
        return APR_SUCCESS;
    }
}
apr_status_t mos_apr12e_bloqueio(int fd, int bloqueante) {
    int fl = fcntl(fd, F_GETFL, 0);
    if (fl < 0) return mos_apr12e_erro();
    fl = bloqueante ? (fl & ~O_NONBLOCK) : (fl | O_NONBLOCK);
    if (fcntl(fd, F_SETFL, fl) < 0) return mos_apr12e_erro();
    return APR_SUCCESS;
}

apr_status_t apr_wait_for_io_or_timeout(apr_file_t *f, apr_socket_t *s, int for_read) {
    if (f) return mos_apr12e_espera(f->filedes, for_read, f->timeout);
    if (s) return mos_apr12e_espera(s->socketdes, for_read, s->timeout);
    return APR_EINVAL;
}

/* ---------------------------------------------------------------- criação e limpeza */
static apr_status_t esvazia(apr_file_t *f);

apr_status_t mos_apr12e_arq_limpa(void *dado) {
    apr_file_t *f = dado;
    apr_status_t rv = APR_SUCCESS;
    if (f->filedes < 0) return APR_SUCCESS;
    if (f->buffered && f->direction == 1) esvazia(f);
    if (close(f->filedes) != 0) rv = mos_apr12e_erro();
    f->filedes = -1;
    if ((f->flags & APR_FOPEN_DELONCLOSE) && f->fname) unlink(f->fname);
    if (f->mutex) apr_thread_mutex_destroy(f->mutex), f->mutex = 0;
    return rv;
}
/* no filho (antes do exec) só fecha o descritor, sem esvaziar o buffer nem apagar o arquivo */
static apr_status_t limpa_filho(void *dado) {
    apr_file_t *f = dado;
    if (f->filedes >= 0 && !(f->flags & 0x40000000)) close(f->filedes);
    return APR_SUCCESS;
}
#define MOS_HERDA 0x40000000                              /* apr_file_inherit_set: o filho herda o descritor */

apr_status_t mos_apr12e_arq_novo(apr_file_t **nf, int fd, const char *nome, apr_int32_t flags, apr_pool_t *p,
                                 int limpeza) {
    apr_file_t *f = apr_pcalloc(p, sizeof *f);
    if (!f) return APR_ENOMEM;
    f->pool = p;
    f->filedes = fd;
    f->fname = nome ? apr_pstrdup(p, nome) : 0;
    f->flags = flags;
    f->timeout = -1;
    f->blocking = 1;
    f->ungetchar = -1;
    if (flags & APR_FOPEN_NONBLOCK) { f->blocking = 0; f->timeout = 0; }
    if (flags & APR_FOPEN_BUFFERED) {
        f->buffered = 1;
        f->bufsize = MOS_APR12E_BUFSIZE;
        f->buffer = apr_palloc(p, f->bufsize);
    }
    if (flags & APR_FOPEN_XTHREAD) {
        apr_status_t rv = apr_thread_mutex_create(&f->mutex, APR_THREAD_MUTEX_DEFAULT, p);
        if (rv != APR_SUCCESS) return rv;
    }
    if (limpeza) {
        apr_pool_cleanup_register(p, f, mos_apr12e_arq_limpa, limpa_filho);
        f->cleanup_on = 1;
    }
    *nf = f;
    return APR_SUCCESS;
}

static void trava(apr_file_t *f) { if (f->mutex) apr_thread_mutex_lock(f->mutex); }
static void destrava(apr_file_t *f) { if (f->mutex) apr_thread_mutex_unlock(f->mutex); }

apr_status_t apr_file_open(apr_file_t **newf, const char *fname, apr_int32_t flag, apr_fileperms_t perm,
                           apr_pool_t *pool) {
    int of;
    if ((flag & APR_FOPEN_READ) && (flag & APR_FOPEN_WRITE)) of = O_RDWR;
    else if (flag & APR_FOPEN_READ) of = O_RDONLY;
    else if (flag & APR_FOPEN_WRITE) of = O_WRONLY;
    else return APR_EACCES;
    if (flag & APR_FOPEN_CREATE) {
        of |= O_CREAT;
        if (flag & APR_FOPEN_EXCL) of |= O_EXCL;
    }
    if ((flag & APR_FOPEN_EXCL) && !(flag & APR_FOPEN_CREATE)) return APR_EACCES;
    if (flag & APR_FOPEN_APPEND) of |= O_APPEND;
    if (flag & APR_FOPEN_TRUNCATE) of |= O_TRUNC;
    if (flag & APR_FOPEN_NONBLOCK) of |= O_NONBLOCK;
    of |= O_CLOEXEC;
    mode_t m = perm == APR_FPROT_OS_DEFAULT ? 0666 : mos_apr12e_perms2mode(perm);
    int fd = open(fname, of, (int)m);
    if (fd < 0) return mos_apr12e_erro();
    apr_status_t rv = mos_apr12e_arq_novo(newf, fd, fname, flag, pool, !(flag & APR_FOPEN_NOCLEANUP));
    if (rv != APR_SUCCESS) { close(fd); return rv; }
    return APR_SUCCESS;
}

apr_status_t apr_file_close(apr_file_t *file) {
    if (!file) return APR_EBADF;
    apr_status_t rv = mos_apr12e_arq_limpa(file);
    if (file->cleanup_on) { apr_pool_cleanup_kill(file->pool, file, mos_apr12e_arq_limpa); file->cleanup_on = 0; }
    return rv;
}

apr_pool_t *apr_file_pool_get(const apr_file_t *f) { return f ? f->pool : 0; }
apr_status_t apr_file_inherit_set(apr_file_t *f) {
    if (f->flags & APR_FOPEN_NOCLEANUP) return APR_EINVAL;
    int fl = fcntl(f->filedes, F_GETFD, 0);
    if (fl < 0 || fcntl(f->filedes, F_SETFD, fl & ~FD_CLOEXEC) < 0) return mos_apr12e_erro();
    f->flags |= MOS_HERDA;
    return APR_SUCCESS;
}
apr_status_t apr_file_inherit_unset(apr_file_t *f) {
    if (f->flags & APR_FOPEN_NOCLEANUP) return APR_EINVAL;
    int fl = fcntl(f->filedes, F_GETFD, 0);
    if (fl < 0 || fcntl(f->filedes, F_SETFD, fl | FD_CLOEXEC) < 0) return mos_apr12e_erro();
    f->flags &= ~MOS_HERDA;
    return APR_SUCCESS;
}

/* ---------------------------------------------------------------- leitura e escrita crua */
static apr_status_t le_cru(apr_file_t *f, void *b, apr_size_t n, apr_size_t *lidos) {
    for (;;) {
        ssize_t r = read(f->filedes, b, n);
        if (r < 0 && *__error() == EINTR) continue;
        if (r < 0 && (*__error() == EAGAIN) && f->timeout != 0) {
            apr_status_t rv = mos_apr12e_espera(f->filedes, 1, f->timeout);
            if (rv != APR_SUCCESS) { *lidos = 0; return rv; }
            continue;
        }
        if (r < 0) { *lidos = 0; return mos_apr12e_erro(); }
        *lidos = (apr_size_t)r;
        if (r == 0) { f->eof_hit = 1; return APR_EOF; }
        return APR_SUCCESS;
    }
}
static apr_status_t escreve_cru(apr_file_t *f, const void *b, apr_size_t n, apr_size_t *escritos) {
    for (;;) {
        ssize_t r = write(f->filedes, b, n);
        if (r < 0 && *__error() == EINTR) continue;
        if (r < 0 && (*__error() == EAGAIN) && f->timeout != 0) {
            apr_status_t rv = mos_apr12e_espera(f->filedes, 0, f->timeout);
            if (rv != APR_SUCCESS) { *escritos = 0; return rv; }
            continue;
        }
        if (r < 0) { *escritos = 0; return mos_apr12e_erro(); }
        *escritos = (apr_size_t)r;
        return APR_SUCCESS;
    }
}

/* esvazia o buffer de escrita; com o de leitura, volta o kernel para a posição lógica */
static apr_status_t esvazia(apr_file_t *f) {
    if (f->direction == 1) {
        apr_size_t feito = 0;
        while (feito < f->bufpos) {
            apr_size_t w;
            apr_status_t rv = escreve_cru(f, f->buffer + feito, f->bufpos - feito, &w);
            if (rv != APR_SUCCESS) {
                memmove(f->buffer, f->buffer + feito, f->bufpos - feito);
                f->bufpos -= feito;
                return rv;
            }
            feito += w;
            f->filePtr += (apr_off_t)w;
        }
        f->bufpos = 0;
    } else if (f->dataRead) {
        apr_off_t pos = f->filePtr - (apr_off_t)f->dataRead + (apr_off_t)f->bufpos;
        if (!f->is_pipe && lseek(f->filedes, pos, SEEK_SET) >= 0) f->filePtr = pos;
        f->bufpos = f->dataRead = 0;
    }
    return APR_SUCCESS;
}

apr_status_t apr_file_read(apr_file_t *f, void *buf, apr_size_t *nbytes) {
    apr_size_t quer = *nbytes, tem = 0;
    char *b = buf;
    apr_status_t rv = APR_SUCCESS;
    if (!quer) return APR_SUCCESS;
    trava(f);
    if (f->buffered) {
        if (f->direction == 1) {
            rv = esvazia(f);
            if (rv != APR_SUCCESS) { destrava(f); *nbytes = 0; return rv; }
            f->direction = 0;
            f->bufpos = f->dataRead = 0;
        }
        while (tem < quer) {
            if (f->bufpos >= f->dataRead) {
                apr_size_t lidos;
                f->bufpos = f->dataRead = 0;
                rv = le_cru(f, f->buffer, f->bufsize, &lidos);
                if (rv != APR_SUCCESS) break;
                f->dataRead = lidos;
                f->filePtr += (apr_off_t)lidos;
            }
            apr_size_t n = f->dataRead - f->bufpos;
            if (n > quer - tem) n = quer - tem;
            memcpy(b + tem, f->buffer + f->bufpos, n);
            f->bufpos += n;
            tem += n;
        }
    } else {
        if (f->ungetchar >= 0) { b[tem++] = (char)f->ungetchar; f->ungetchar = -1; }
        if (tem < quer) {
            apr_size_t lidos;
            rv = le_cru(f, b + tem, quer - tem, &lidos);
            tem += lidos;
        }
    }
    destrava(f);
    *nbytes = tem;
    if (tem > 0) return APR_SUCCESS;
    return rv;
}

apr_status_t apr_file_write(apr_file_t *f, const void *buf, apr_size_t *nbytes) {
    apr_size_t quer = *nbytes, feito = 0;
    const char *b = buf;
    apr_status_t rv = APR_SUCCESS;
    trava(f);
    if (f->buffered) {
        if (f->direction == 0) {
            if (f->dataRead) esvazia(f);
            f->bufpos = f->dataRead = 0;
            f->direction = 1;
        }
        while (feito < quer) {
            if (f->bufpos == f->bufsize) {
                rv = esvazia(f);
                if (rv != APR_SUCCESS) break;
            }
            apr_size_t n = f->bufsize - f->bufpos;
            if (n > quer - feito) n = quer - feito;
            memcpy(f->buffer + f->bufpos, b + feito, n);
            f->bufpos += n;
            feito += n;
        }
    } else {
        rv = escreve_cru(f, b, quer, &feito);
    }
    destrava(f);
    *nbytes = feito;
    return rv;
}

apr_status_t apr_file_writev(apr_file_t *f, const struct iovec *vec, apr_size_t nvec, apr_size_t *nbytes) {
    *nbytes = 0;
    if (f->buffered) {
        for (apr_size_t i = 0; i < nvec; i++) {
            apr_size_t n = vec[i].iov_len;
            apr_status_t rv = apr_file_write(f, vec[i].iov_base, &n);
            *nbytes += n;
            if (rv != APR_SUCCESS) return rv;
        }
        return APR_SUCCESS;
    }
    if (nvec > IOV_MAX) nvec = IOV_MAX;
    for (;;) {
        ssize_t r = writev(f->filedes, vec, (int)nvec);
        if (r < 0 && *__error() == EINTR) continue;
        if (r < 0 && *__error() == EAGAIN && f->timeout != 0) {
            apr_status_t rv = mos_apr12e_espera(f->filedes, 0, f->timeout);
            if (rv != APR_SUCCESS) return rv;
            continue;
        }
        if (r < 0) return mos_apr12e_erro();
        *nbytes = (apr_size_t)r;
        return APR_SUCCESS;
    }
}

apr_status_t apr_file_read_full(apr_file_t *f, void *buf, apr_size_t nbytes, apr_size_t *bytes_read) {
    apr_size_t tot = 0;
    apr_status_t rv = APR_SUCCESS;
    while (tot < nbytes) {
        apr_size_t n = nbytes - tot;
        rv = apr_file_read(f, (char *)buf + tot, &n);
        tot += n;
        if (rv != APR_SUCCESS) break;
    }
    if (bytes_read) *bytes_read = tot;
    return rv;
}
apr_status_t apr_file_write_full(apr_file_t *f, const void *buf, apr_size_t nbytes, apr_size_t *bytes_written) {
    apr_size_t tot = 0;
    apr_status_t rv = APR_SUCCESS;
    while (tot < nbytes) {
        apr_size_t n = nbytes - tot;
        rv = apr_file_write(f, (const char *)buf + tot, &n);
        tot += n;
        if (rv != APR_SUCCESS) break;
    }
    if (bytes_written) *bytes_written = tot;
    return rv;
}
apr_status_t apr_file_writev_full(apr_file_t *f, const struct iovec *vec, apr_size_t nvec, apr_size_t *nbytes) {
    apr_size_t total = 0, feito = 0;
    for (apr_size_t i = 0; i < nvec; i++) total += vec[i].iov_len;
    apr_status_t rv = APR_SUCCESS;
    apr_size_t i = 0, desl = 0;                           /* vetor atual e quanto dele já foi */
    while (feito < total && rv == APR_SUCCESS) {
        while (i < nvec && desl >= vec[i].iov_len) { i++; desl = 0; }
        if (i >= nvec) break;
        if (desl == 0) {
            apr_size_t n;
            rv = apr_file_writev(f, vec + i, nvec - i, &n);
            feito += n;
            while (n > 0 && i < nvec) {
                if (n >= vec[i].iov_len) { n -= vec[i].iov_len; i++; }
                else { desl = n; n = 0; }
            }
        } else {
            apr_size_t n = vec[i].iov_len - desl;
            rv = apr_file_write(f, (char *)vec[i].iov_base + desl, &n);
            feito += n;
            desl += n;
        }
    }
    if (nbytes) *nbytes = feito;
    return rv;
}

apr_status_t apr_file_putc(char ch, apr_file_t *f) { apr_size_t n = 1; return apr_file_write(f, &ch, &n); }
apr_status_t apr_file_getc(char *ch, apr_file_t *f) { apr_size_t n = 1; return apr_file_read(f, ch, &n); }
apr_status_t apr_file_ungetc(char ch, apr_file_t *f) {
    trava(f);
    if (f->buffered && f->direction == 0 && f->bufpos > 0) {
        f->bufpos--;
        f->buffer[f->bufpos] = ch;
    } else if (!f->buffered) {
        f->ungetchar = (unsigned char)ch;
    } else {
        destrava(f);
        return APR_EINVAL;
    }
    f->eof_hit = 0;
    destrava(f);
    return APR_SUCCESS;
}
apr_status_t apr_file_gets(char *str, int len, apr_file_t *f) {
    if (len <= 1) return APR_SUCCESS;                     /* sem lugar para ler: o APR não lê nada */
    int i = 0;
    apr_status_t rv = APR_SUCCESS;
    while (i < len - 1) {
        char c;
        apr_size_t n = 1;
        rv = apr_file_read(f, &c, &n);
        if (rv != APR_SUCCESS) break;
        str[i++] = c;
        if (c == '\n') break;
    }
    str[i] = 0;
    if (i > 0 && rv == APR_EOF) rv = APR_SUCCESS;
    return rv;
}
apr_status_t apr_file_puts(const char *str, apr_file_t *f) { return apr_file_write_full(f, str, strlen(str), 0); }

struct saida_fmt { apr_vformatter_buff_t vb; apr_file_t *f; char buf[HUGE_STRING_LEN]; int erro; };
static int fmt_esvazia(apr_vformatter_buff_t *vb) {
    struct saida_fmt *s = (struct saida_fmt *)vb;
    apr_size_t n = (apr_size_t)(vb->curpos - s->buf);
    if (n && apr_file_write_full(s->f, s->buf, n, 0) != APR_SUCCESS) { s->erro = 1; return -1; }
    vb->curpos = s->buf;
    return 0;
}
int apr_file_printf(apr_file_t *fptr, const char *format, ...) {
    struct saida_fmt *s = malloc(sizeof *s);
    if (!s) return -1;
    s->f = fptr;
    s->erro = 0;
    s->vb.curpos = s->buf;
    s->vb.endpos = s->buf + sizeof s->buf;
    va_list ap;
    va_start(ap, format);
    int n = apr_vformatter(fmt_esvazia, &s->vb, format, ap);
    va_end(ap);
    if (n >= 0 && fmt_esvazia(&s->vb) != 0) n = -1;
    if (s->erro) n = -1;
    free(s);
    return n;
}

apr_status_t apr_file_flush(apr_file_t *f) {
    if (!f->buffered) return APR_SUCCESS;
    trava(f);
    apr_status_t rv = f->direction == 1 ? esvazia(f) : APR_SUCCESS;
    destrava(f);
    return rv;
}
apr_status_t apr_file_sync(apr_file_t *f) {
    apr_status_t rv = apr_file_flush(f);
    if (rv != APR_SUCCESS) return rv;
    return fsync(f->filedes) == 0 ? APR_SUCCESS : mos_apr12e_erro();
}
apr_status_t apr_file_datasync(apr_file_t *f) {
    apr_status_t rv = apr_file_flush(f);
    if (rv != APR_SUCCESS) return rv;
    return fdatasync(f->filedes) == 0 ? APR_SUCCESS : mos_apr12e_erro();
}

apr_status_t apr_file_seek(apr_file_t *f, apr_seek_where_t where, apr_off_t *offset) {
    f->eof_hit = 0;
    if (f->buffered) {
        trava(f);
        apr_off_t alvo;
        if (f->direction == 1) {
            apr_status_t rv = esvazia(f);
            if (rv != APR_SUCCESS) { destrava(f); return rv; }
        }
        apr_off_t logica = f->direction == 0 ? f->filePtr - (apr_off_t)f->dataRead + (apr_off_t)f->bufpos : f->filePtr;
        if (where == APR_SET) alvo = *offset;
        else if (where == APR_CUR) alvo = logica + *offset;
        else {
            struct stat st;
            if (fstat(f->filedes, &st) != 0) { destrava(f); return mos_apr12e_erro(); }
            alvo = st.st_size + *offset;
        }
        if (alvo < 0) { destrava(f); return APR_EINVAL; }
        if (f->direction == 0 && f->dataRead && alvo >= f->filePtr - (apr_off_t)f->dataRead && alvo <= f->filePtr) {
            f->bufpos = (apr_size_t)(alvo - (f->filePtr - (apr_off_t)f->dataRead));
        } else {
            off_t r = lseek(f->filedes, alvo, SEEK_SET);
            if (r < 0) { destrava(f); return mos_apr12e_erro(); }
            f->filePtr = r;
            f->bufpos = f->dataRead = 0;
        }
        *offset = alvo;
        destrava(f);
        return APR_SUCCESS;
    }
    off_t r = lseek(f->filedes, *offset, where);
    if (r < 0) return mos_apr12e_erro();
    f->ungetchar = -1;
    *offset = r;
    return APR_SUCCESS;
}

apr_status_t apr_file_trunc(apr_file_t *f, apr_off_t offset) {
    if (f->buffered) {
        apr_status_t rv = apr_file_flush(f);
        if (rv != APR_SUCCESS) return rv;
        if (f->direction == 0) esvazia(f);
    }
    if (ftruncate(f->filedes, offset) != 0) return mos_apr12e_erro();
    return apr_file_seek(f, APR_SET, &offset);
}

apr_status_t apr_file_eof(apr_file_t *f) { return f->eof_hit ? APR_EOF : APR_SUCCESS; }

apr_status_t apr_file_buffer_set(apr_file_t *f, char *buffer, apr_size_t bufsize) {
    trava(f);
    if (f->buffered) esvazia(f);
    f->bufpos = f->dataRead = 0;
    f->direction = 0;
    if (buffer && bufsize) { f->buffer = buffer; f->bufsize = bufsize; f->buffered = 1; f->flags |= APR_FOPEN_BUFFERED; }
    else { f->buffer = 0; f->bufsize = 0; f->buffered = 0; f->flags &= ~APR_FOPEN_BUFFERED; }
    destrava(f);
    return APR_SUCCESS;
}
apr_size_t apr_file_buffer_size_get(apr_file_t *f) { return f->bufsize; }

/* ---------------------------------------------------------------- dup, setaside */
static apr_file_t *copia_estado(apr_file_t *velho, int fd, apr_pool_t *p) {
    apr_file_t *f = apr_pcalloc(p, sizeof *f);
    f->pool = p;
    f->filedes = fd;
    f->fname = velho->fname ? apr_pstrdup(p, velho->fname) : 0;
    f->flags = velho->flags & ~(APR_FOPEN_DELONCLOSE | MOS_HERDA);
    f->is_pipe = velho->is_pipe;
    f->timeout = velho->timeout;
    f->blocking = velho->blocking;
    f->ungetchar = -1;
    if (velho->buffered) {
        f->buffered = 1;
        f->bufsize = velho->bufsize;
        f->buffer = apr_palloc(p, f->bufsize);
    }
    f->filePtr = velho->filePtr;
    if (velho->mutex) apr_thread_mutex_create(&f->mutex, APR_THREAD_MUTEX_DEFAULT, p);
    return f;
}
apr_status_t apr_file_dup(apr_file_t **new_file, apr_file_t *old_file, apr_pool_t *p) {
    if (old_file->buffered) apr_file_flush(old_file);
    int fd = dup(old_file->filedes);
    if (fd < 0) return mos_apr12e_erro();
    int fl = fcntl(fd, F_GETFD, 0);
    if (fl >= 0) fcntl(fd, F_SETFD, fl | FD_CLOEXEC);
    apr_file_t *f = copia_estado(old_file, fd, p);
    if (!(f->flags & APR_FOPEN_NOCLEANUP)) {
        apr_pool_cleanup_register(p, f, mos_apr12e_arq_limpa, limpa_filho);
        f->cleanup_on = 1;
    }
    *new_file = f;
    return APR_SUCCESS;
}
apr_status_t apr_file_dup2(apr_file_t *new_file, apr_file_t *old_file, apr_pool_t *p) {
    (void)p;
    if (old_file->buffered) apr_file_flush(old_file);
    if (new_file->buffered) apr_file_flush(new_file);
    int std = new_file->filedes >= 0 && new_file->filedes <= 2;
    if (dup2(old_file->filedes, new_file->filedes) < 0) return mos_apr12e_erro();
    if (!std) {
        int fl = fcntl(new_file->filedes, F_GETFD, 0);
        if (fl >= 0) fcntl(new_file->filedes, F_SETFD, fl | FD_CLOEXEC);
    }
    new_file->flags = (new_file->flags & (APR_FOPEN_NOCLEANUP | MOS_HERDA)) |
                      (old_file->flags & ~(APR_FOPEN_NOCLEANUP | MOS_HERDA | APR_FOPEN_DELONCLOSE));
    new_file->is_pipe = old_file->is_pipe;
    new_file->timeout = old_file->timeout;
    new_file->blocking = old_file->blocking;
    new_file->eof_hit = 0;
    new_file->bufpos = new_file->dataRead = 0;
    return APR_SUCCESS;
}
apr_status_t apr_file_setaside(apr_file_t **new_file, apr_file_t *old_file, apr_pool_t *p) {
    if (old_file->buffered) apr_file_flush(old_file);
    apr_file_t *f = apr_pmemdup(p, old_file, sizeof *f);
    f->pool = p;
    if (old_file->fname) f->fname = apr_pstrdup(p, old_file->fname);
    if (old_file->buffered) {
        f->buffer = apr_palloc(p, old_file->bufsize);
        if (old_file->direction == 0 && old_file->dataRead)
            memcpy(f->buffer, old_file->buffer, old_file->dataRead);
    }
    if (old_file->cleanup_on) {
        apr_pool_cleanup_kill(old_file->pool, old_file, mos_apr12e_arq_limpa);
        apr_pool_cleanup_register(p, f, mos_apr12e_arq_limpa, limpa_filho);
    }
    old_file->cleanup_on = 0;
    old_file->filedes = -1;
    *new_file = f;
    return APR_SUCCESS;
}

/* ---------------------------------------------------------------- metadados do apr_file_t */
apr_status_t apr_file_name_get(const char **new_path, apr_file_t *f) {
    *new_path = f->fname;
    return f->fname ? APR_SUCCESS : APR_EINVAL;
}
apr_int32_t apr_file_flags_get(apr_file_t *f) { return f->flags & ~MOS_HERDA; }
apr_status_t apr_file_data_get(void **data, const char *key, apr_file_t *f) {
    return apr_pool_userdata_get(data, key, f->pool);
}
apr_status_t apr_file_data_set(apr_file_t *f, void *data, const char *key, apr_status_t (*cleanup)(void *)) {
    return apr_pool_userdata_set(data, key, cleanup, f->pool);
}
apr_status_t apr_file_lock(apr_file_t *f, int type) {
    int op = (type & APR_FLOCK_TYPEMASK) == APR_FLOCK_SHARED ? LOCK_SH : LOCK_EX;
    if (type & APR_FLOCK_NONBLOCK) op |= LOCK_NB;
    for (;;) {
        if (flock(f->filedes, op) == 0) return APR_SUCCESS;
        if (*__error() != EINTR) return mos_apr12e_erro();
    }
}
apr_status_t apr_file_unlock(apr_file_t *f) {
    for (;;) {
        if (flock(f->filedes, LOCK_UN) == 0) return APR_SUCCESS;
        if (*__error() != EINTR) return mos_apr12e_erro();
    }
}

/* ---------------------------------------------------------------- std, os_file */
apr_status_t apr_os_file_get(apr_os_file_t *thefile, apr_file_t *file) { *thefile = file->filedes; return APR_SUCCESS; }
apr_status_t apr_os_file_put(apr_file_t **file, apr_os_file_t *thefile, apr_int32_t flags, apr_pool_t *cont) {
    /* sem limpeza no pool: o descritor continua de quem o deu */
    return mos_apr12e_arq_novo(file, *thefile, 0, flags | APR_FOPEN_NOCLEANUP, cont, 0);
}
apr_status_t apr_os_pipe_put_ex(apr_file_t **file, apr_os_file_t *thefile, int register_cleanup, apr_pool_t *cont) {
    apr_status_t rv = mos_apr12e_arq_novo(file, *thefile, 0, register_cleanup ? 0 : APR_FOPEN_NOCLEANUP, cont,
                                          register_cleanup);
    if (rv != APR_SUCCESS) return rv;
    (*file)->is_pipe = 1;
    int fl = fcntl(*thefile, F_GETFL, 0);
    if (fl >= 0 && (fl & O_NONBLOCK)) { (*file)->blocking = 0; (*file)->timeout = 0; }
    return APR_SUCCESS;
}
apr_status_t apr_os_pipe_put(apr_file_t **file, apr_os_file_t *thefile, apr_pool_t *cont) {
    return apr_os_pipe_put_ex(file, thefile, 0, cont);
}
static apr_status_t abre_std(apr_file_t **f, int fd, apr_int32_t flags, apr_pool_t *p) {
    apr_os_file_t d = fd;
    return apr_os_file_put(f, &d, flags, p);
}
apr_status_t apr_file_open_flags_stderr(apr_file_t **f, apr_int32_t flags, apr_pool_t *p) {
    return abre_std(f, 2, flags | APR_FOPEN_WRITE, p);
}
apr_status_t apr_file_open_flags_stdout(apr_file_t **f, apr_int32_t flags, apr_pool_t *p) {
    return abre_std(f, 1, flags | APR_FOPEN_WRITE, p);
}
apr_status_t apr_file_open_flags_stdin(apr_file_t **f, apr_int32_t flags, apr_pool_t *p) {
    return abre_std(f, 0, flags | APR_FOPEN_READ, p);
}
apr_status_t apr_file_open_stderr(apr_file_t **f, apr_pool_t *p) { return apr_file_open_flags_stderr(f, 0, p); }
apr_status_t apr_file_open_stdout(apr_file_t **f, apr_pool_t *p) { return apr_file_open_flags_stdout(f, 0, p); }
apr_status_t apr_file_open_stdin(apr_file_t **f, apr_pool_t *p) { return apr_file_open_flags_stdin(f, 0, p); }

/* ---------------------------------------------------------------- pipes */
static apr_status_t pipe_em(apr_file_t **in, apr_file_t **out, apr_int32_t blocking, apr_pool_t *pin, apr_pool_t *pout) {
    int fds[2];
    if (pipe(fds) != 0) return mos_apr12e_erro();
    for (int i = 0; i < 2; i++) { int fl = fcntl(fds[i], F_GETFD, 0); if (fl >= 0) fcntl(fds[i], F_SETFD, fl | FD_CLOEXEC); }
    apr_status_t rv = mos_apr12e_arq_novo(in, fds[0], 0, APR_FOPEN_READ, pin, 1);
    if (rv != APR_SUCCESS) { close(fds[0]); close(fds[1]); return rv; }
    rv = mos_apr12e_arq_novo(out, fds[1], 0, APR_FOPEN_WRITE, pout, 1);
    if (rv != APR_SUCCESS) { apr_file_close(*in); close(fds[1]); return rv; }
    (*in)->is_pipe = (*out)->is_pipe = 1;
    /* APR_FULL_BLOCK: as duas pontas bloqueiam; APR_READ_BLOCK: só a de leitura; APR_WRITE_BLOCK: só a de escrita */
    int le_bloq = blocking == APR_FULL_BLOCK || blocking == APR_READ_BLOCK;
    int es_bloq = blocking == APR_FULL_BLOCK || blocking == APR_WRITE_BLOCK;
    if (blocking == APR_FULL_NONBLOCK) le_bloq = es_bloq = 0;
    if (!le_bloq) { apr_file_pipe_timeout_set(*in, 0); }
    if (!es_bloq) { apr_file_pipe_timeout_set(*out, 0); }
    return APR_SUCCESS;
}
apr_status_t apr_file_pipe_create(apr_file_t **in, apr_file_t **out, apr_pool_t *pool) {
    return pipe_em(in, out, APR_FULL_BLOCK, pool, pool);
}
apr_status_t apr_file_pipe_create_ex(apr_file_t **in, apr_file_t **out, apr_int32_t blocking, apr_pool_t *pool) {
    return pipe_em(in, out, blocking, pool, pool);
}
apr_status_t apr_file_pipe_create_pools(apr_file_t **in, apr_file_t **out, apr_int32_t blocking, apr_pool_t *pool_in,
                                        apr_pool_t *pool_out) {
    return pipe_em(in, out, blocking, pool_in, pool_out);
}
apr_status_t apr_file_pipe_timeout_set(apr_file_t *p, apr_interval_time_t timeout) {
    if (!p->is_pipe) return APR_EINVAL;
    if (timeout >= 0 && p->blocking) {
        apr_status_t rv = mos_apr12e_bloqueio(p->filedes, 0);
        if (rv != APR_SUCCESS) return rv;
        p->blocking = 0;
    } else if (timeout < 0 && !p->blocking) {
        apr_status_t rv = mos_apr12e_bloqueio(p->filedes, 1);
        if (rv != APR_SUCCESS) return rv;
        p->blocking = 1;
    }
    p->timeout = timeout;
    return APR_SUCCESS;
}
apr_status_t apr_file_pipe_timeout_get(apr_file_t *p, apr_interval_time_t *timeout) {
    if (!p->is_pipe) return APR_EINVAL;
    *timeout = p->timeout;
    return APR_SUCCESS;
}
apr_status_t apr_file_namedpipe_create(const char *filename, apr_fileperms_t perm, apr_pool_t *pool) {
    (void)pool;
    mode_t m = perm == APR_FPROT_OS_DEFAULT ? 0666 : mos_apr12e_perms2mode(perm);
    return mkfifo(filename, m) == 0 ? APR_SUCCESS : mos_apr12e_erro();
}

/* ---------------------------------------------------------------- stat */
apr_status_t apr_stat(apr_finfo_t *finfo, const char *fname, apr_int32_t wanted, apr_pool_t *pool) {
    struct stat st;
    int r = (wanted & APR_FINFO_LINK) ? lstat(fname, &st) : stat(fname, &st);
    if (r != 0) return mos_apr12e_erro();
    mos_apr12e_finfo(finfo, &st, wanted, pool);
    finfo->fname = fname;
    finfo->name = 0;
    finfo->filehand = 0;
    if (wanted & ~finfo->valid) return APR_INCOMPLETE;     /* APR_FINFO_NAME e ICASE não vêm do stat */
    return APR_SUCCESS;
}
apr_status_t apr_file_info_get(apr_finfo_t *finfo, apr_int32_t wanted, apr_file_t *f) {
    struct stat st;
    if (f->buffered) apr_file_flush(f);
    if (fstat(f->filedes, &st) != 0) return mos_apr12e_erro();
    mos_apr12e_finfo(finfo, &st, wanted & ~APR_FINFO_LINK, f->pool);
    finfo->fname = f->fname;
    finfo->name = 0;
    finfo->filehand = f;
    if (wanted & ~finfo->valid) return APR_INCOMPLETE;
    return APR_SUCCESS;
}
