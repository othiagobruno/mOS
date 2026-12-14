/*
 * mOS libSystem — cups_file_t, cups_dir_t e os temporários do libcups (cups/file.h, cups/dir.h, cups/cups.h).
 * cupsFile* é E/S com buffer sobre um descritor: modos "r" (detecta gzip pelo número mágico e descomprime), "w"
 * (com dígito 1–9 grava gzip), "a" e "s" (conexão TCP "host:porta"), mais "mNNN" para as permissões. A compressão
 * usa o zlib que o libSystem já tem (third_party/zlib).
 */
#include "cups_onda13.h"
#define Z_SOLO 1
#include "../third_party/zlib/zlib.h"

#define TAMBUF 4096
struct _cups_file_s {
    int fd;
    char modo;                  /* 'r', 'w' ou 's' (a = w no fim) */
    int comprimido, eof;
    char buf[TAMBUF];
    char *ptr, *fim;            /* leitura: dados pendentes em buf */
    off_t pos, bpos;            /* posição lógica; posição lógica do início de buf (leitura) */
    z_stream z;
    unsigned char *cbuf;        /* entrada (leitura) ou saída (escrita) comprimida */
    uLong crc;
    int zfim;                   /* fim do fluxo gzip na leitura */
    int estatico;               /* Stdin/Stdout/Stderr: não fecha */
};

static void *z_aloca(void *q, unsigned n, unsigned m) { (void)q; return calloc((size_t)n, (size_t)m); }
static void z_libera(void *q, void *p) { (void)q; free(p); }

static ssize_t escreve_tudo(int fd, const char *b, size_t n) {
    size_t k = 0;
    while (k < n) {
        ssize_t w = write(fd, b + k, n - k);
        if (w < 0) { if (errno == EINTR || errno == EAGAIN) continue; return -1; }
        k += (size_t)w;
    }
    return (ssize_t)k;
}

/* ---------------------------------------------------------------- escrita */
static int esvazia_z(cups_file_t *fp, int final) {
    for (;;) {
        fp->z.next_out = fp->cbuf;
        fp->z.avail_out = TAMBUF;
        int r = deflate(&fp->z, final ? Z_FINISH : Z_NO_FLUSH);
        size_t n = TAMBUF - fp->z.avail_out;
        if (n && escreve_tudo(fp->fd, (char *)fp->cbuf, n) < 0) return -1;
        if (final) { if (r == Z_STREAM_END) return 0; if (r != Z_OK && r != Z_BUF_ERROR) return -1; continue; }
        if (!fp->z.avail_in) return 0;
    }
}
static int grava_buf(cups_file_t *fp) {
    size_t n = (size_t)(fp->ptr - fp->buf);
    if (!n) return 0;
    fp->ptr = fp->buf;
    if (fp->comprimido) {
        fp->crc = crc32(fp->crc, (const Bytef *)fp->buf, (uInt)n);
        fp->z.next_in = (Bytef *)fp->buf;
        fp->z.avail_in = (uInt)n;
        return esvazia_z(fp, 0);
    }
    return escreve_tudo(fp->fd, fp->buf, n) < 0 ? -1 : 0;
}

int cupsFileFlush(cups_file_t *fp) {
    if (!fp || fp->modo == 'r') return -1;
    return grava_buf(fp);
}

ssize_t cupsFileWrite(cups_file_t *fp, const char *b, size_t n) {
    if (!fp || !b || fp->modo == 'r') return -1;
    if (!n) return 0;
    if (fp->modo == 's') {                      /* socket: sem buffer, como o CUPS */
        ssize_t w = escreve_tudo(fp->fd, b, n);
        if (w > 0) fp->pos += w;
        return w;
    }
    size_t k = 0;
    while (k < n) {
        size_t livre = (size_t)(fp->buf + TAMBUF - fp->ptr);
        if (!livre) { if (grava_buf(fp) < 0) return -1; continue; }
        size_t c = n - k < livre ? n - k : livre;
        memcpy(fp->ptr, b + k, c);
        fp->ptr += c; k += c;
    }
    fp->pos += (off_t)n;
    return (ssize_t)n;
}
int cupsFilePutChar(cups_file_t *fp, int c) {
    char ch = (char)c;
    return cupsFileWrite(fp, &ch, 1) == 1 ? 0 : -1;
}
int cupsFilePuts(cups_file_t *fp, const char *s) {
    if (!s) return -1;
    size_t n = strlen(s);
    return cupsFileWrite(fp, s, n) == (ssize_t)n ? (int)n : -1;
}
int cupsFilePrintf(cups_file_t *fp, const char *fmt, ...) {
    if (!fp || !fmt || fp->modo == 'r') return -1;
    char pequeno[1024], *b = pequeno;
    va_list ap; va_start(ap, fmt);
    int n = vsnprintf(pequeno, sizeof pequeno, fmt, ap);
    va_end(ap);
    if (n < 0) return -1;
    if ((size_t)n >= sizeof pequeno) {
        b = malloc((size_t)n + 1);
        if (!b) return -1;
        va_start(ap, fmt); vsnprintf(b, (size_t)n + 1, fmt, ap); va_end(ap);
    }
    ssize_t w = cupsFileWrite(fp, b, (size_t)n);
    if (b != pequeno) free(b);
    return w == n ? n : -1;
}
ssize_t cupsFilePutConf(cups_file_t *fp, const char *dir, const char *valor) {
    if (!fp || !dir || !*dir) return -1;
    ssize_t total = 0, w;
    if ((w = cupsFilePuts(fp, dir)) < 0) return -1;
    total += w;
    if (valor && *valor) {
        if (cupsFilePutChar(fp, ' ') < 0) return -1;
        total++;
        const char *p = valor, *q;
        while ((q = strchr(p, '#'))) {             /* '#' no valor vira "\#": senão seria comentário */
            if (cupsFileWrite(fp, p, (size_t)(q - p)) < 0 || cupsFileWrite(fp, "\\#", 2) < 0) return -1;
            total += (q - p) + 2;
            p = q + 1;
        }
        if ((w = cupsFilePuts(fp, p)) < 0) return -1;
        total += w;
    }
    if (cupsFilePutChar(fp, '\n') < 0) return -1;
    return total + 1;
}

/* ---------------------------------------------------------------- leitura */
static int le_bruto(int fd, void *b, size_t n) {
    for (;;) {
        ssize_t r = read(fd, b, n);
        if (r < 0 && (errno == EINTR || errno == EAGAIN)) continue;
        return (int)r;
    }
}
/* cabeçalho gzip (RFC 1952) já com os 2 bytes mágicos consumidos; devolve 0 se válido */
static int cabecalho_gz(cups_file_t *fp, unsigned char *h, size_t n, size_t *usados) {
    size_t i = 10;
    if (n < 10 || h[0] != 0x1f || h[1] != 0x8b || h[2] != 8) return -1;
    int fl = h[3];
    if (fl & 4) { if (i + 2 > n) return -1; i += 2 + (size_t)(h[i] | (h[i + 1] << 8)); }
    if (fl & 8) { while (i < n && h[i]) i++; i++; }
    if (fl & 16) { while (i < n && h[i]) i++; i++; }
    if (fl & 2) i += 2;
    if (i > n) return -1;
    *usados = i;
    (void)fp;
    return 0;
}
static int enche(cups_file_t *fp) {
    if (fp->eof) return -1;
    fp->bpos = fp->pos;
    if (!fp->comprimido) {
        int r = le_bruto(fp->fd, fp->buf, TAMBUF);
        if (r <= 0) { fp->eof = 1; fp->ptr = fp->fim = fp->buf; return -1; }
        fp->ptr = fp->buf; fp->fim = fp->buf + r;
        return r;
    }
    if (fp->zfim) { fp->eof = 1; return -1; }
    fp->z.next_out = (Bytef *)fp->buf;
    fp->z.avail_out = TAMBUF;
    while (fp->z.avail_out == TAMBUF) {
        if (!fp->z.avail_in) {
            int r = le_bruto(fp->fd, fp->cbuf, TAMBUF);
            if (r <= 0) { fp->eof = 1; return -1; }
            fp->z.next_in = fp->cbuf; fp->z.avail_in = (uInt)r;
        }
        int st = inflate(&fp->z, Z_NO_FLUSH);
        if (st == Z_STREAM_END) { fp->zfim = 1; break; }
        if (st != Z_OK && st != Z_BUF_ERROR) { fp->eof = 1; return -1; }
    }
    size_t n = TAMBUF - fp->z.avail_out;
    if (!n) { fp->eof = 1; return -1; }
    fp->crc = crc32(fp->crc, (const Bytef *)fp->buf, (uInt)n);
    fp->ptr = fp->buf; fp->fim = fp->buf + n;
    return (int)n;
}

ssize_t cupsFileRead(cups_file_t *fp, char *b, size_t n) {
    if (!fp || !b || (fp->modo != 'r' && fp->modo != 's')) return -1;
    if (!n) return 0;
    size_t k = 0;
    while (k < n) {
        if (fp->ptr >= fp->fim && enche(fp) <= 0) break;
        size_t c = (size_t)(fp->fim - fp->ptr);
        if (c > n - k) c = n - k;
        memcpy(b + k, fp->ptr, c);
        fp->ptr += c; k += c; fp->pos += (off_t)c;
        if (fp->modo == 's') break;              /* socket: devolve o que chegou */
    }
    return k ? (ssize_t)k : -1;
}
int cupsFileGetChar(cups_file_t *fp) {
    if (!fp || (fp->modo != 'r' && fp->modo != 's')) return -1;
    if (fp->ptr >= fp->fim && enche(fp) <= 0) return -1;
    fp->pos++;
    return (unsigned char)*fp->ptr++;
}
int cupsFilePeekChar(cups_file_t *fp) {
    if (!fp || (fp->modo != 'r' && fp->modo != 's')) return -1;
    if (fp->ptr >= fp->fim && enche(fp) <= 0) return -1;
    return (unsigned char)*fp->ptr;
}
int cupsFileEOF(cups_file_t *fp) { return fp ? fp->eof : 1; }

/* linha terminada por CR, LF ou CR LF; sem o fim de linha */
char *cupsFileGets(cups_file_t *fp, char *b, size_t n) {
    if (!fp || !b || n < 2 || (fp->modo != 'r' && fp->modo != 's')) return 0;
    size_t k = 0;
    int c;
    while (k + 1 < n) {
        if ((c = cupsFileGetChar(fp)) < 0) { if (!k) return 0; break; }
        if (c == '\r') { if (cupsFilePeekChar(fp) == '\n') cupsFileGetChar(fp); break; }
        if (c == '\n') break;
        b[k++] = (char)c;
    }
    b[k] = 0;
    return b;
}
/* linha com o fim de linha; devolve o tamanho (0 no fim do arquivo) */
size_t cupsFileGetLine(cups_file_t *fp, char *b, size_t n) {
    if (!fp || !b || n < 3 || (fp->modo != 'r' && fp->modo != 's')) return 0;
    size_t k = 0;
    int c;
    while (k + 2 < n) {
        if ((c = cupsFileGetChar(fp)) < 0) break;
        b[k++] = (char)c;
        if (c == '\r') { if (cupsFilePeekChar(fp) == '\n') b[k++] = (char)cupsFileGetChar(fp); break; }
        if (c == '\n') break;
    }
    b[k] = 0;
    return k;
}
/* linha de configuração "Diretiva valor": tira comentários (#, \# escapa), espaços e linhas vazias; em
 * "<Seção valor>" o '>' final sai do valor */
char *cupsFileGetConf(cups_file_t *fp, char *b, size_t n, char **valor, int *linha) {
    if (valor) *valor = 0;
    if (!fp || !b || n < 2 || !valor || !linha) return 0;
    while (cupsFileGets(fp, b, n)) {
        (*linha)++;
        char *p;
        for (p = b; (p = strchr(p, '#'));) {
            if (p > b && p[-1] == '\\') { memmove(p - 1, p, strlen(p) + 1); continue; }
            *p = 0;
            break;
        }
        for (p = b; *p == ' ' || *p == '\t'; p++);
        if (p > b) memmove(b, p, strlen(p) + 1);
        size_t L = strlen(b);
        while (L && (b[L - 1] == ' ' || b[L - 1] == '\t' || b[L - 1] == '\n' || b[L - 1] == '\r')) b[--L] = 0;
        if (!*b) continue;
        for (p = b; *p && *p != ' ' && *p != '\t'; p++);
        if (*p) {
            *p++ = 0;
            while (*p == ' ' || *p == '\t') p++;
            if (*p) {
                *valor = p;
                L = strlen(p);
                if (b[0] == '<' && p[L - 1] == '>') {
                    p[--L] = 0;
                    while (L && (p[L - 1] == ' ' || p[L - 1] == '\t')) p[--L] = 0;
                    if (!L) *valor = 0;
                }
            }
        }
        return b;
    }
    return 0;
}

/* ---------------------------------------------------------------- abrir/fechar */
static cups_file_t *novo(int fd, char modo) {
    cups_file_t *fp = calloc(1, sizeof *fp);
    if (!fp) return 0;
    fp->fd = fd; fp->modo = modo;
    fp->ptr = fp->fim = fp->buf;
    return fp;
}
static int inicia_gz_escrita(cups_file_t *fp, int nivel) {
    fp->cbuf = malloc(TAMBUF);
    if (!fp->cbuf) return -1;
    fp->z.zalloc = z_aloca; fp->z.zfree = z_libera;
    if (deflateInit2_(&fp->z, nivel, Z_DEFLATED, -15, 8, Z_DEFAULT_STRATEGY, ZLIB_VERSION, (int)sizeof(z_stream)) != Z_OK)
        return -1;
    static const unsigned char cab[10] = {0x1f, 0x8b, 8, 0, 0, 0, 0, 0, 0, 3};   /* SO = 3 (Unix) */
    if (escreve_tudo(fp->fd, (const char *)cab, 10) < 0) return -1;
    fp->crc = crc32(0, 0, 0);
    fp->comprimido = 1;
    return 0;
}
/* leitura: olha o começo; se for gzip, liga o inflate com o que sobrou do primeiro bloco */
static void detecta_gz(cups_file_t *fp) {
    int r = le_bruto(fp->fd, fp->buf, TAMBUF);
    if (r <= 0) { fp->eof = 1; return; }
    size_t usados;
    if (r >= 10 && !cabecalho_gz(fp, (unsigned char *)fp->buf, (size_t)r, &usados) && (fp->cbuf = malloc(TAMBUF))) {
        fp->z.zalloc = z_aloca; fp->z.zfree = z_libera;
        if (inflateInit2_(&fp->z, -15, ZLIB_VERSION, (int)sizeof(z_stream)) == Z_OK) {
            memcpy(fp->cbuf, fp->buf + usados, (size_t)r - usados);
            fp->z.next_in = fp->cbuf; fp->z.avail_in = (uInt)((size_t)r - usados);
            fp->crc = crc32(0, 0, 0);
            fp->comprimido = 1;
            return;
        }
        free(fp->cbuf); fp->cbuf = 0;
    }
    fp->ptr = fp->buf; fp->fim = fp->buf + r;
}

/* "rwas" + dígito de compressão + "mNNN" (octal) */
static int le_modo(const char *m, char *tipo, int *nivel, int *perm) {
    if (!m || (*m != 'r' && *m != 'w' && *m != 'a' && *m != 's')) return -1;
    *tipo = *m++; *nivel = 0; *perm = 0666;
    if (*m >= '1' && *m <= '9') { if (*tipo != 'w') return -1; *nivel = *m++ - '0'; }
    if (*m == 'm') { int p = 0; m++; while (*m >= '0' && *m <= '7') p = p * 8 + (*m++ - '0'); *perm = p; }
    return 0;
}

cups_file_t *cupsFileOpenFd(int fd, const char *mode) {
    char t; int nivel, perm;
    if (fd < 0 || le_modo(mode, &t, &nivel, &perm)) return 0;
    cups_file_t *fp = novo(fd, t == 'a' ? 'w' : t);
    if (!fp) return 0;
    if (t == 'a') fp->pos = lseek(fd, 0, SEEK_END);
    if (t == 'w' && nivel && inicia_gz_escrita(fp, nivel)) { free(fp->cbuf); free(fp); return 0; }
    if (t == 'r') detecta_gz(fp);
    return fp;
}

static int conecta(const char *alvo) {
    char host[256];
    const char *dp = strrchr(alvo, ':');
    if (!dp || (size_t)(dp - alvo) >= sizeof host) { errno = EINVAL; return -1; }
    memcpy(host, alvo, (size_t)(dp - alvo)); host[dp - alvo] = 0;
    struct addrinfo dica, *lista = 0, *a;
    memset(&dica, 0, sizeof dica);
    dica.ai_socktype = SOCK_STREAM;
    if (getaddrinfo(host, dp + 1, &dica, &lista)) { errno = EHOSTUNREACH; return -1; }
    int fd = -1;
    for (a = lista; a; a = a->ai_next) {
        fd = socket(a->ai_family, a->ai_socktype, a->ai_protocol);
        if (fd < 0) continue;
        if (!connect(fd, a->ai_addr, a->ai_addrlen)) break;
        close(fd); fd = -1;
    }
    freeaddrinfo(lista);
    return fd;
}

cups_file_t *cupsFileOpen(const char *nome, const char *mode) {
    char t; int nivel, perm;
    if (!nome || le_modo(mode, &t, &nivel, &perm)) return 0;
    int fd;
    switch (t) {
    case 'r': fd = open(nome, O_RDONLY); break;
    case 'w': unlink(nome); fd = open(nome, O_WRONLY | O_CREAT | O_TRUNC, perm); break;   /* como o CUPS: arquivo novo */
    case 'a': fd = open(nome, O_WRONLY | O_CREAT | O_APPEND, perm); break;
    default: fd = conecta(nome); break;
    }
    if (fd < 0) return 0;
    cups_file_t *fp = cupsFileOpenFd(fd, mode);
    if (!fp) close(fd);
    return fp;
}

int cupsFileClose(cups_file_t *fp) {
    if (!fp) return -1;
    int r = 0;
    if (fp->modo == 'w') {
        if (grava_buf(fp) < 0) r = -1;
        if (fp->comprimido) {
            fp->z.next_in = 0; fp->z.avail_in = 0;
            if (esvazia_z(fp, 1) < 0) r = -1;
            unsigned char tr[8];
            uLong c = fp->crc, tam = (uLong)fp->pos;
            for (int i = 0; i < 4; i++) { tr[i] = (unsigned char)(c >> (8 * i)); tr[4 + i] = (unsigned char)(tam >> (8 * i)); }
            if (escreve_tudo(fp->fd, (char *)tr, 8) < 0) r = -1;
            deflateEnd(&fp->z);
        }
    } else if (fp->comprimido) inflateEnd(&fp->z);
    if (fp->estatico) return r;
    if (close(fp->fd) < 0) r = -1;
    free(fp->cbuf);
    free(fp);
    return r;
}

int cupsFileCompression(cups_file_t *fp) { return fp ? fp->comprimido : 0; }   /* CUPS_FILE_NONE/CUPS_FILE_GZIP */
int cupsFileNumber(cups_file_t *fp) { return fp ? fp->fd : -1; }
off_t cupsFileTell(cups_file_t *fp) { return fp ? fp->pos : 0; }

/* só leitura; no gzip o fluxo recomeça e descomprime até a posição */
off_t cupsFileSeek(cups_file_t *fp, off_t pos) {
    if (!fp || pos < 0 || fp->modo != 'r') return -1;
    if (pos == fp->pos) return pos;
    if (!fp->comprimido) {
        if (pos >= fp->bpos && pos < fp->bpos + (fp->fim - fp->buf)) {
            fp->ptr = fp->buf + (pos - fp->bpos);
            fp->pos = pos; fp->eof = 0;
            return pos;
        }
        off_t r = lseek(fp->fd, pos, SEEK_SET);
        if (r < 0) return -1;
        fp->pos = fp->bpos = r; fp->ptr = fp->fim = fp->buf; fp->eof = 0;
        return r;
    }
    if (pos < fp->pos) {
        inflateEnd(&fp->z);
        free(fp->cbuf); fp->cbuf = 0;
        memset(&fp->z, 0, sizeof fp->z);
        if (lseek(fp->fd, 0, SEEK_SET) < 0) return -1;
        fp->comprimido = 0; fp->zfim = 0; fp->eof = 0; fp->pos = fp->bpos = 0;
        fp->ptr = fp->fim = fp->buf;
        detecta_gz(fp);
    }
    while (fp->pos < pos) {
        if (fp->ptr >= fp->fim && enche(fp) <= 0) return -1;
        off_t c = fp->fim - fp->ptr;
        if (c > pos - fp->pos) c = pos - fp->pos;
        fp->ptr += c; fp->pos += c;
    }
    return fp->pos;
}
off_t cupsFileRewind(cups_file_t *fp) {
    if (!fp || fp->modo != 'r') return -1;
    if (fp->pos == 0 && !fp->comprimido && fp->bpos == 0) { fp->ptr = fp->buf; fp->eof = 0; return 0; }
    if (fp->comprimido) return cupsFileSeek(fp, 0);
    if (lseek(fp->fd, 0, SEEK_SET) < 0) return -1;
    fp->pos = fp->bpos = 0; fp->ptr = fp->fim = fp->buf; fp->eof = 0;
    return 0;
}

/* trava POSIX (fcntl) do arquivo inteiro, como o lockf do CUPS */
struct cups13_flock { off_t l_start, l_len; pid_t l_pid; short l_type, l_whence; };
int cupsFileLock(cups_file_t *fp, int bloqueia) {
    if (!fp || fp->modo == 's') return -1;
    struct cups13_flock fl = {0, 0, 0, fp->modo == 'r' ? 1 : 3, SEEK_SET};    /* F_RDLCK / F_WRLCK */
    return fcntl(fp->fd, bloqueia ? F_SETLKW : F_SETLK, &fl);
}
int cupsFileUnlock(cups_file_t *fp) {
    if (!fp || fp->modo == 's') return -1;
    struct cups13_flock fl = {0, 0, 0, 2, SEEK_SET};                          /* F_UNLCK */
    return fcntl(fp->fd, F_SETLK, &fl);
}

static cups_file_t *padrao(int fd, char modo, cups_file_t **slot) {
    if (!*slot) { cups_file_t *fp = novo(fd, modo); if (fp) { fp->estatico = 1; *slot = fp; } }
    return *slot;
}
static cups_file_t *cups13_stdin, *cups13_stdout, *cups13_stderr;
cups_file_t *cupsFileStdin(void) { return padrao(0, 'r', &cups13_stdin); }
cups_file_t *cupsFileStdout(void) { return padrao(1, 'w', &cups13_stdout); }
cups_file_t *cupsFileStderr(void) { return padrao(2, 'w', &cups13_stderr); }

/* procura num caminho separado por ':' (ou ';'); executável: X_OK e não diretório */
const char *cupsFileFind(const char *nome, const char *caminho, int exec, char *b, int bsize) {
    if (!nome || !b || bsize < 2) return 0;
    struct stat st;
    if (!caminho || !*caminho || strchr(nome, '/')) {
        if (!access(nome, exec ? X_OK : 0) && (!exec || (!stat(nome, &st) && !S_ISDIR(st.st_mode)))) {
            snprintf(b, (size_t)bsize, "%s", nome);
            return b;
        }
        if (!caminho || !*caminho) return 0;
    }
    const char *p = caminho;
    while (*p) {
        const char *q = p;
        while (*q && *q != ':' && *q != ';') q++;
        int n = snprintf(b, (size_t)bsize, "%.*s/%s", (int)(q - p), p, nome);
        if (q == p) snprintf(b, (size_t)bsize, "%s", nome);
        if (n < bsize && !access(b, exec ? X_OK : 0) && (!exec || (!stat(b, &st) && !S_ISDIR(st.st_mode)))) return b;
        p = *q ? q + 1 : q;
    }
    return 0;
}

/* ---------------------------------------------------------------- diretórios */
struct _cups_dir_s { DIR *d; char caminho[1024]; cups_dentry_t ent; };
cups_dir_t *cupsDirOpen(const char *dir) {
    if (!dir) return 0;
    DIR *d = opendir(dir);
    if (!d) return 0;
    cups_dir_t *dp = calloc(1, sizeof *dp);
    if (!dp) { closedir(d); return 0; }
    dp->d = d;
    snprintf(dp->caminho, sizeof dp->caminho, "%s", dir);
    return dp;
}
cups_dentry_t *cupsDirRead(cups_dir_t *dp) {
    if (!dp) return 0;
    struct dirent *e;
    while ((e = readdir(dp->d))) {
        if (!strcmp(e->d_name, ".") || !strcmp(e->d_name, "..")) continue;
        snprintf(dp->ent.filename, sizeof dp->ent.filename, "%s", e->d_name);
        char cheio[2048];
        snprintf(cheio, sizeof cheio, "%s/%s", dp->caminho, e->d_name);
        if (stat(cheio, &dp->ent.fileinfo)) continue;       /* link quebrado: o CUPS também pula */
        return &dp->ent;
    }
    return 0;
}
void cupsDirRewind(cups_dir_t *dp) { if (dp) rewinddir(dp->d); }
void cupsDirClose(cups_dir_t *dp) { if (dp) { closedir(dp->d); free(dp); } }

/* ---------------------------------------------------------------- temporários */
static const char *dir_temp(void) {
    const char *t = getenv("TMPDIR");
    return t && *t && !access(t, W_OK) ? t : "/private/tmp";
}
int cupsTempFd(char *nome, int len) {
    if (!nome || len < 16) { errno = EINVAL; return -1; }
    const char *t = dir_temp();
    size_t L = strlen(t);
    while (L > 1 && t[L - 1] == '/') L--;
    if (snprintf(nome, (size_t)len, "%.*s/%05xXXXXXX", (int)L, t, (unsigned)getpid() & 0xfffff) >= len) { errno = ENAMETOOLONG; return -1; }
    return mkstemp(nome);
}
char *cupsTempFile(char *nome, int len) {
    static char estatico[1024];
    if (!nome) { nome = estatico; len = sizeof estatico; }
    int fd = cupsTempFd(nome, len);
    if (fd < 0) return 0;
    close(fd);
    return nome;
}
cups_file_t *cupsTempFile2(char *nome, int len) {
    int fd = cupsTempFd(nome, len);
    if (fd < 0) return 0;
    cups_file_t *fp = cupsFileOpenFd(fd, "w");
    if (!fp) { close(fd); unlink(nome); }
    return fp;
}
