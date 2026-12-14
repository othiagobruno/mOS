/*
 * mOS libSystem — APR-util: SDBM (apr_sdbm.h) e a camada apr_dbm (apr_dbm.h). O SDBM grava o formato de sempre: o
 * arquivo .pag em páginas de 1024 bytes (contador e deslocamentos em shorts no começo, pares chave/valor do fim para o
 * começo), o .dir como bitmap da árvore de divisões em blocos de 4096 bytes, o hash 65599 sobre bytes com sinal, a
 * divisão de página pelo próximo bit do hash e as travas de arquivo compartilhada/exclusiva. Assim os bancos abrem
 * nos dois sentidos com a libaprutil do macOS. O apr_dbm tem só o driver sdbm ("default" e "sdbm"), como o APR
 * compilado sem db/gdbm/ndbm. Código original do mOS escrito a partir dos headers públicos.
 */
#include "apu_onda13_int.h"

#define SDBM_PAG 1024                  /* tamanho da página de dados */
#define SDBM_DIRBLK 4096               /* tamanho do bloco do diretório */
#define SDBM_PARMAX 1008               /* maior par chave+valor que cabe numa página */
#define SDBM_DIVMAX 10                 /* tentativas de divisão para abrir espaço */
#define SDBM_BITS 8

#define SDBM_SO_LEITURA 0x1
#define SDBM_TRAVA_COMP 0x2
#define SDBM_TRAVA_EXCL 0x4
#define SDBM_COMPARTILHADO 0x8

struct apr_sdbm_t {
    apr_pool_t *pool;
    apr_file_t *dirf, *pagf;
    apr_int32_t flags;
    long maxbno;                       /* bits do diretório em uso */
    long curbit;
    long hmask;
    long blkptr;
    int keyptr;
    long pagbno;                       /* página no buffer (-1: nenhuma) */
    char pagbuf[SDBM_PAG];
    long dirbno;                       /* bloco do diretório no buffer */
    char dirbuf[SDBM_DIRBLK];
    int lckcnt;
};

/* ================================================================ hash */
static long sdbm_hash_bytes(const char *s, int n) {
    unsigned long h = 0;
    /* char com sinal, como no x86 e no ABI arm64 da Apple */
    while (n-- > 0) h = (unsigned long)(long)(signed char)*s++ + 65599UL * h;
    return (long)h;
}

/* ================================================================ página */
static short *ind(char *pag) { return (short *)(void *)pag; }
static int cabe(char *pag, int precisa) {
    short *ino = ind(pag);
    int n = ino[0];
    int off = n > 0 ? ino[n] : SDBM_PAG;
    int livre = off - (n + 1) * (int)sizeof(short);
    precisa += 2 * (int)sizeof(short);
    return precisa <= livre;
}
static void poe_par(char *pag, apr_sdbm_datum_t k, apr_sdbm_datum_t v) {
    short *ino = ind(pag);
    int n = ino[0];
    int off = n > 0 ? ino[n] : SDBM_PAG;
    off -= k.dsize;
    memcpy(pag + off, k.dptr, (size_t)k.dsize);
    ino[n + 1] = (short)off;
    off -= v.dsize;
    memcpy(pag + off, v.dptr, (size_t)v.dsize);
    ino[n + 2] = (short)off;
    ino[0] = (short)(n + 2);
}
/* índice (ímpar) da chave na página, 0 se não está */
static int acha_par(char *pag, const char *k, int tam) {
    short *ino = ind(pag);
    int n = ino[0], off = SDBM_PAG;
    for (int i = 1; i < n; i += 2) {
        if (tam == off - ino[i] && !memcmp(k, pag + ino[i], (size_t)tam)) return i;
        off = ino[i + 1];
    }
    return 0;
}
static apr_sdbm_datum_t pega_par(char *pag, apr_sdbm_datum_t k) {
    apr_sdbm_datum_t v = {NULL, 0};
    short *ino = ind(pag);
    if (ino[0] == 0) return v;
    int i = acha_par(pag, k.dptr, k.dsize);
    if (!i) return v;
    v.dptr = pag + ino[i + 1];
    v.dsize = ino[i] - ino[i + 1];
    return v;
}
static apr_sdbm_datum_t chave_n(char *pag, int num) {
    apr_sdbm_datum_t k = {NULL, 0};
    short *ino = ind(pag);
    num = num * 2 - 1;
    if (ino[0] == 0 || num > ino[0]) return k;
    int off = num > 1 ? ino[num - 1] : SDBM_PAG;
    k.dptr = pag + ino[num];
    k.dsize = off - ino[num];
    return k;
}
/* tira o par e desloca os seguintes para cima; como no sdbm, os índices e bytes que sobram no fim ficam como
 * estavam (o arquivo sai igual ao do macOS byte a byte) */
static int tira_par(char *pag, apr_sdbm_datum_t k) {
    short *ino = ind(pag);
    int n = ino[0];
    if (n == 0) return 0;
    int i = acha_par(pag, k.dptr, k.dsize);
    if (!i) return 0;
    if (i != n - 1) {
        char *dst = i == 1 ? pag + SDBM_PAG : pag + ino[i - 1];
        char *src = pag + ino[i + 1];
        short desl = (short)(dst - src);
        int m = ino[i + 1] - ino[n];
        memmove(dst - m, src - m, (size_t)m);
        for (; i < n - 1; i++) ino[i] = (short)(ino[i + 2] + desl);
    }
    ino[0] = (short)(n - 2);
    return 1;
}
static int pagina_ok(char *pag) {
    short *ino = ind(pag);
    int n = ino[0];
    if (n < 0 || n > (int)(SDBM_PAG / sizeof(short))) return 0;
    if (n > 0) {
        int off = SDBM_PAG;
        for (ino++; n > 0; ino += 2) {
            if (ino[0] > off || ino[1] > off || ino[1] > ino[0]) return 0;
            off = ino[1];
            n -= 2;
        }
    }
    return 1;
}
/* reparte os pares entre pag (bit 0) e nova (bit 1) */
static void divide(char *pag, char *nova, long sbit) {
    char cur[SDBM_PAG];
    memcpy(cur, pag, SDBM_PAG);
    memset(pag, 0, SDBM_PAG);
    memset(nova, 0, SDBM_PAG);
    short *ino = ind(cur);
    int n = ino[0], off = SDBM_PAG;
    for (int j = 1; n > 0; j += 2, n -= 2) {
        apr_sdbm_datum_t k = {cur + ino[j], off - ino[j]}, v = {cur + ino[j + 1], ino[j] - ino[j + 1]};
        poe_par((sdbm_hash_bytes(k.dptr, k.dsize) & sbit) ? nova : pag, k, v);
        off = ino[j + 1];
    }
}

/* ================================================================ E/S */
static apr_status_t le_em(apr_file_t *f, void *buf, apr_off_t off, apr_size_t n) {
    apr_status_t st = apr_file_seek(f, APR_SET, &off);
    if (st == APR_SUCCESS) st = apr_file_read_full(f, buf, n, NULL);
    if (st == APR_EOF) {
        /* além do fim: vale como página zerada */
        memset(buf, 0, n);
        st = APR_SUCCESS;
    }
    return st;
}
static apr_status_t grava_em(apr_file_t *f, const void *buf, apr_off_t off, apr_size_t n) {
    apr_status_t st = apr_file_seek(f, APR_SET, &off);
    if (st == APR_SUCCESS) st = apr_file_write_full(f, buf, n, NULL);
    return st;
}
static apr_status_t grava_pagina(apr_sdbm_t *db, const char *pag, long pagno) {
    return grava_em(db->pagf, pag, (apr_off_t)pagno * SDBM_PAG, SDBM_PAG);
}
static apr_status_t bit_dir(apr_sdbm_t *db, long dbit, int *val) {
    long c = dbit / SDBM_BITS, dirb = c / SDBM_DIRBLK;
    if (dirb != db->dirbno) {
        apr_status_t st = le_em(db->dirf, db->dirbuf, (apr_off_t)dirb * SDBM_DIRBLK, SDBM_DIRBLK);
        if (st != APR_SUCCESS) return st;
        db->dirbno = dirb;
    }
    *val = (db->dirbuf[c % SDBM_DIRBLK] & (1 << (dbit % SDBM_BITS))) != 0;
    return APR_SUCCESS;
}
static apr_status_t liga_bit_dir(apr_sdbm_t *db, long dbit) {
    long c = dbit / SDBM_BITS, dirb = c / SDBM_DIRBLK;
    if (dirb != db->dirbno) {
        apr_status_t st = le_em(db->dirf, db->dirbuf, (apr_off_t)dirb * SDBM_DIRBLK, SDBM_DIRBLK);
        if (st != APR_SUCCESS) return st;
        db->dirbno = dirb;
    }
    db->dirbuf[c % SDBM_DIRBLK] |= (char)(1 << (dbit % SDBM_BITS));
    if (dbit >= db->maxbno) db->maxbno += (long)SDBM_DIRBLK * SDBM_BITS;
    return grava_em(db->dirf, db->dirbuf, (apr_off_t)dirb * SDBM_DIRBLK, SDBM_DIRBLK);
}
/* desce a árvore de divisões pelo hash e carrega a página certa */
static apr_status_t pega_pagina(apr_sdbm_t *db, long hash) {
    int hbit = 0, b = 0;
    long dbit = 0;
    apr_status_t st;
    while (dbit < db->maxbno) {
        if ((st = bit_dir(db, dbit, &b)) != APR_SUCCESS) return st;
        if (!b) break;
        dbit = 2 * dbit + ((hash & (1L << hbit++)) ? 2 : 1);
    }
    db->curbit = dbit;
    db->hmask = (1L << hbit) - 1;
    long pagb = hash & db->hmask;
    if (pagb != db->pagbno) {
        if ((st = le_em(db->pagf, db->pagbuf, (apr_off_t)pagb * SDBM_PAG, SDBM_PAG)) != APR_SUCCESS) return st;
        if (!pagina_ok(db->pagbuf)) return APR_ENOSPC;
        db->pagbno = pagb;
    }
    return APR_SUCCESS;
}
static apr_status_t abre_espaco(apr_sdbm_t *db, long hash, int precisa) {
    char gemea[SDBM_PAG];
    char *pag = db->pagbuf;
    apr_status_t st;
    for (int tent = SDBM_DIVMAX; tent; tent--) {
        divide(pag, gemea, db->hmask + 1);
        long novap = (hash & db->hmask) | (db->hmask + 1);
        if (hash & (db->hmask + 1)) {
            if ((st = grava_pagina(db, pag, db->pagbno)) != APR_SUCCESS) return st;
            db->pagbno = novap;
            memcpy(pag, gemea, SDBM_PAG);
        } else if ((st = grava_pagina(db, gemea, novap)) != APR_SUCCESS) {
            return st;
        }
        if ((st = liga_bit_dir(db, db->curbit)) != APR_SUCCESS) return st;
        if (cabe(pag, precisa)) return APR_SUCCESS;
        db->curbit = 2 * db->curbit + ((hash & (db->hmask + 1)) ? 2 : 1);
        db->hmask |= db->hmask + 1;
        if ((st = grava_pagina(db, pag, db->pagbno)) != APR_SUCCESS) return st;
    }
    /* dados demais com o mesmo hash: o sdbm desiste */
    return APR_ENOSPC;
}

/* ================================================================ abrir, travar, fechar */
static apr_status_t sdbm_limpa(void *d) {
    apr_sdbm_t *db = d;
    if (db->dirf) apr_file_close(db->dirf);
    if (db->pagf) apr_file_close(db->pagf);
    db->dirf = db->pagf = NULL;
    return APR_SUCCESS;
}
static void sdbm_invalida(apr_sdbm_t *db, apr_off_t tam_dir) {
    db->dirbno = tam_dir ? -1 : 0;
    db->pagbno = -1;
    db->maxbno = (long)(tam_dir * SDBM_BITS);
}
apr_status_t apr_sdbm_open(apr_sdbm_t **pdb, const char *name, apr_int32_t mode, apr_fileperms_t perms, apr_pool_t *p) {
    apr_sdbm_t *db = apr_pcalloc(p, sizeof *db);
    apr_status_t st;
    *pdb = NULL;
    db->pool = p;
    if (mode & APR_FOPEN_SHARELOCK) {
        db->flags |= SDBM_COMPARTILHADO;
        mode &= ~APR_FOPEN_SHARELOCK;
    }
    mode |= APR_FOPEN_BINARY | APR_FOPEN_READ;
    if (!(mode & APR_FOPEN_WRITE)) db->flags |= SDBM_SO_LEITURA;
    mode &= ~APR_FOPEN_APPEND;
    const char *dn = apr_pstrcat(p, name, APR_SDBM_DIRFEXT, NULL), *pn = apr_pstrcat(p, name, APR_SDBM_PAGFEXT, NULL);
    if ((st = apr_file_open(&db->dirf, dn, mode, perms, p)) != APR_SUCCESS) goto erro;
    if ((st = apr_file_open(&db->pagf, pn, mode, perms, p)) != APR_SUCCESS) goto erro;
    if (db->flags & SDBM_COMPARTILHADO) {
        /* travado a cada operação; aqui só lê o tamanho */
        apr_finfo_t fi;
        if ((st = apr_file_info_get(&fi, APR_FINFO_SIZE, db->dirf)) != APR_SUCCESS) goto erro;
        sdbm_invalida(db, fi.size);
    } else {
        /* sem SHARELOCK, o banco fica travado enquanto aberto */
        if ((st = apr_sdbm_lock(db, (db->flags & SDBM_SO_LEITURA) ? APR_FLOCK_SHARED : APR_FLOCK_EXCLUSIVE)) != APR_SUCCESS) goto erro;
    }
    apr_pool_cleanup_register(p, db, sdbm_limpa, apr_pool_cleanup_null);
    *pdb = db;
    return APR_SUCCESS;
erro:
    sdbm_limpa(db);
    return st;
}
apr_status_t apr_sdbm_close(apr_sdbm_t *db) {
    return apr_pool_cleanup_run(db->pool, db, sdbm_limpa);
}
apr_status_t apr_sdbm_lock(apr_sdbm_t *db, int type) {
    if (type != APR_FLOCK_SHARED && type != APR_FLOCK_EXCLUSIVE) return APR_EINVAL;
    if (db->flags & SDBM_TRAVA_EXCL) {
        db->lckcnt++;
        return APR_SUCCESS;
    }
    if (db->flags & SDBM_TRAVA_COMP) {
        /* não dá para promover uma trava compartilhada de forma portátil */
        if (type == APR_FLOCK_EXCLUSIVE) return APR_EINVAL;
        db->lckcnt++;
        return APR_SUCCESS;
    }
    apr_status_t st = apr_file_lock(db->dirf, type);
    if (st != APR_SUCCESS) return st;
    apr_finfo_t fi;
    if ((st = apr_file_info_get(&fi, APR_FINFO_SIZE, db->dirf)) != APR_SUCCESS) {
        apr_file_unlock(db->dirf);
        return st;
    }
    /* outro processo pode ter mudado o banco: esquece o que está em cache */
    sdbm_invalida(db, fi.size);
    db->lckcnt++;
    db->flags |= type == APR_FLOCK_SHARED ? SDBM_TRAVA_COMP : SDBM_TRAVA_EXCL;
    return APR_SUCCESS;
}
apr_status_t apr_sdbm_unlock(apr_sdbm_t *db) {
    if (!(db->flags & (SDBM_TRAVA_COMP | SDBM_TRAVA_EXCL))) return APR_EINVAL;
    if (--db->lckcnt > 0) return APR_SUCCESS;
    db->flags &= ~(SDBM_TRAVA_COMP | SDBM_TRAVA_EXCL);
    return apr_file_unlock(db->dirf);
}
int apr_sdbm_rdonly(apr_sdbm_t *db) {
    return (db->flags & SDBM_SO_LEITURA) != 0;
}

/* ================================================================ operações */
#define DATUM_RUIM(d) ((d).dptr == NULL || (d).dsize < 0)
apr_status_t apr_sdbm_fetch(apr_sdbm_t *db, apr_sdbm_datum_t *val, apr_sdbm_datum_t key) {
    if (!db || DATUM_RUIM(key)) return APR_EINVAL;
    apr_status_t st = apr_sdbm_lock(db, APR_FLOCK_SHARED);
    if (st != APR_SUCCESS) return st;
    if ((st = pega_pagina(db, sdbm_hash_bytes(key.dptr, key.dsize))) == APR_SUCCESS) *val = pega_par(db->pagbuf, key);
    apr_sdbm_unlock(db);
    return st;
}
apr_status_t apr_sdbm_delete(apr_sdbm_t *db, const apr_sdbm_datum_t key) {
    if (!db || DATUM_RUIM(key)) return APR_EINVAL;
    if (apr_sdbm_rdonly(db)) return APR_EINVAL;
    apr_status_t st = apr_sdbm_lock(db, APR_FLOCK_EXCLUSIVE);
    if (st != APR_SUCCESS) return st;
    if ((st = pega_pagina(db, sdbm_hash_bytes(key.dptr, key.dsize))) == APR_SUCCESS) {
        if (!tira_par(db->pagbuf, key)) st = APR_EGENERAL;     /* chave ausente: o sdbm responde erro */
        else st = grava_pagina(db, db->pagbuf, db->pagbno);
    }
    apr_sdbm_unlock(db);
    return st;
}
apr_status_t apr_sdbm_store(apr_sdbm_t *db, apr_sdbm_datum_t key, apr_sdbm_datum_t val, int opt) {
    if (!db || DATUM_RUIM(key)) return APR_EINVAL;
    if (apr_sdbm_rdonly(db)) return APR_EINVAL;
    int precisa = key.dsize + val.dsize;
    if (precisa < 0 || precisa > SDBM_PARMAX) return APR_EINVAL;
    apr_status_t st = apr_sdbm_lock(db, APR_FLOCK_EXCLUSIVE);
    if (st != APR_SUCCESS) return st;
    long hash = sdbm_hash_bytes(key.dptr, key.dsize);
    if ((st = pega_pagina(db, hash)) != APR_SUCCESS) goto fim;
    if (opt == APR_SDBM_REPLACE) tira_par(db->pagbuf, key);
    else if (!(opt & APR_SDBM_INSERTDUP) && acha_par(db->pagbuf, key.dptr, key.dsize)) {
        st = APR_EEXIST;
        goto fim;
    }
    if (!cabe(db->pagbuf, precisa) && (st = abre_espaco(db, hash, precisa)) != APR_SUCCESS) goto fim;
    poe_par(db->pagbuf, key, val);
    st = grava_pagina(db, db->pagbuf, db->pagbno);
fim:
    apr_sdbm_unlock(db);
    return st;
}
static apr_status_t proxima(apr_sdbm_datum_t *key, apr_sdbm_t *db) {
    apr_status_t st;
    for (;;) {
        db->keyptr++;
        *key = chave_n(db->pagbuf, db->keyptr);
        if (key->dptr) return APR_SUCCESS;
        /* acabou a página: segue para a próxima do arquivo */
        db->keyptr = 0;
        db->blkptr++;
        db->pagbno = db->blkptr;
        apr_off_t off = (apr_off_t)db->blkptr * SDBM_PAG;
        if ((st = apr_file_seek(db->pagf, APR_SET, &off)) != APR_SUCCESS) return st;
        if ((st = apr_file_read_full(db->pagf, db->pagbuf, SDBM_PAG, NULL)) != APR_SUCCESS) {
            db->pagbno = -1;
            return st;
        }
        if (!pagina_ok(db->pagbuf)) return APR_EGENERAL;
    }
}
apr_status_t apr_sdbm_firstkey(apr_sdbm_t *db, apr_sdbm_datum_t *key) {
    apr_status_t st = apr_sdbm_lock(db, APR_FLOCK_SHARED);
    if (st != APR_SUCCESS) return st;
    if ((st = le_em(db->pagf, db->pagbuf, 0, SDBM_PAG)) == APR_SUCCESS) {
        db->pagbno = 0;
        db->blkptr = 0;
        db->keyptr = 0;
        st = proxima(key, db);
    }
    apr_sdbm_unlock(db);
    return st;
}
apr_status_t apr_sdbm_nextkey(apr_sdbm_t *db, apr_sdbm_datum_t *key) {
    apr_status_t st = apr_sdbm_lock(db, APR_FLOCK_SHARED);
    if (st != APR_SUCCESS) return st;
    /* a trava pode ter esvaziado o cache: recarrega a página da varredura */
    if (db->pagbno != db->blkptr) {
        if ((st = le_em(db->pagf, db->pagbuf, (apr_off_t)db->blkptr * SDBM_PAG, SDBM_PAG)) != APR_SUCCESS) goto fim;
        db->pagbno = db->blkptr;
    }
    st = proxima(key, db);
fim:
    apr_sdbm_unlock(db);
    return st;
}

/* ================================================================ apr_dbm: só o driver sdbm */
struct apr_dbm_t {
    apr_pool_t *pool;
    apr_sdbm_t *arq;
    int errcode;
};
static int dbm_tipo_sdbm(const char *tipo) {
    if (!strcasecmp(tipo, "default")) return 1;
    return *tipo && !strcasecmp(tipo + 1, "dbm") && (*tipo == 's' || *tipo == 'S');
}
static apr_status_t dbm_erro(apr_dbm_t *d, apr_status_t dito) {
    /* o código do sdbm passa direto; a mensagem sai do apr_strerror no geterror */
    d->errcode = dito;
    return dito;
}
apr_status_t apr_dbm_open_ex(apr_dbm_t **dbm, const char *type, const char *name, apr_int32_t mode, apr_fileperms_t perm, apr_pool_t *cntxt) {
    /* db, gdbm e ndbm não vêm compilados, como no APR do macOS */
    if (!dbm_tipo_sdbm(type)) return APR_ENOTIMPL;
    apr_int32_t m;
    switch (mode) {
    case APR_DBM_READONLY: m = APR_FOPEN_READ; break;
    case APR_DBM_READWRITE: m = APR_FOPEN_READ | APR_FOPEN_WRITE; break;
    case APR_DBM_RWCREATE: m = APR_FOPEN_READ | APR_FOPEN_WRITE | APR_FOPEN_CREATE; break;
    case APR_DBM_RWTRUNC: m = APR_FOPEN_READ | APR_FOPEN_WRITE | APR_FOPEN_CREATE | APR_FOPEN_TRUNCATE; break;
    default: return APR_EINVAL;
    }
    apr_sdbm_t *f;
    apr_status_t st = apr_sdbm_open(&f, name, m, perm, cntxt);
    if (st != APR_SUCCESS) return st;
    *dbm = apr_pcalloc(cntxt, sizeof **dbm);
    (*dbm)->pool = cntxt;
    (*dbm)->arq = f;
    return APR_SUCCESS;
}
apr_status_t apr_dbm_open(apr_dbm_t **dbm, const char *name, apr_int32_t mode, apr_fileperms_t perm, apr_pool_t *cntxt) {
    return apr_dbm_open_ex(dbm, "default", name, mode, perm, cntxt);
}
void apr_dbm_close(apr_dbm_t *dbm) {
    apr_sdbm_close(dbm->arq);
}
apr_status_t apr_dbm_fetch(apr_dbm_t *dbm, apr_datum_t key, apr_datum_t *pvalue) {
    apr_sdbm_datum_t k = {key.dptr, (int)key.dsize}, v = {NULL, 0};
    apr_status_t st = apr_sdbm_fetch(dbm->arq, &v, k);
    pvalue->dptr = v.dptr;
    pvalue->dsize = (apr_size_t)v.dsize;
    return dbm_erro(dbm, st);
}
apr_status_t apr_dbm_store(apr_dbm_t *dbm, apr_datum_t key, apr_datum_t value) {
    apr_sdbm_datum_t k = {key.dptr, (int)key.dsize}, v = {value.dptr, (int)value.dsize};
    return dbm_erro(dbm, apr_sdbm_store(dbm->arq, k, v, APR_SDBM_REPLACE));
}
apr_status_t apr_dbm_delete(apr_dbm_t *dbm, apr_datum_t key) {
    apr_sdbm_datum_t k = {key.dptr, (int)key.dsize};
    return dbm_erro(dbm, apr_sdbm_delete(dbm->arq, k));
}
int apr_dbm_exists(apr_dbm_t *dbm, apr_datum_t key) {
    apr_sdbm_datum_t k = {key.dptr, (int)key.dsize}, v = {NULL, 0};
    if (apr_sdbm_fetch(dbm->arq, &v, k) != APR_SUCCESS) return 0;
    return v.dptr != NULL;
}
apr_status_t apr_dbm_firstkey(apr_dbm_t *dbm, apr_datum_t *pkey) {
    apr_sdbm_datum_t k = {NULL, 0};
    apr_status_t st = apr_sdbm_firstkey(dbm->arq, &k);
    pkey->dptr = k.dptr;
    pkey->dsize = (apr_size_t)k.dsize;
    return dbm_erro(dbm, st);
}
apr_status_t apr_dbm_nextkey(apr_dbm_t *dbm, apr_datum_t *pkey) {
    apr_sdbm_datum_t k = {pkey->dptr, (int)pkey->dsize};
    apr_status_t st = apr_sdbm_nextkey(dbm->arq, &k);
    pkey->dptr = k.dptr;
    pkey->dsize = (apr_size_t)k.dsize;
    /* no fim da varredura o APR do macOS devolve a chave nula com sucesso (o firstkey de banco vazio devolve APR_EOF) */
    if (st == APR_EOF) st = APR_SUCCESS;
    return dbm_erro(dbm, st);
}
void apr_dbm_freedatum(apr_dbm_t *dbm, apr_datum_t data) {
    /* o sdbm devolve ponteiros para o buffer da página: não há o que liberar */
    (void)dbm;
    (void)data;
}
char *apr_dbm_geterror(apr_dbm_t *dbm, int *errcode, char *errbuf, apr_size_t errbufsize) {
    *errcode = dbm->errcode;
    if (!dbm->errcode) {
        if (errbufsize) *errbuf = 0;
        return errbuf;
    }
    return apr_strerror(dbm->errcode, errbuf, errbufsize);
}
apr_status_t apr_dbm_get_usednames_ex(apr_pool_t *pool, const char *type, const char *pathname, const char **used1, const char **used2) {
    if (!dbm_tipo_sdbm(type)) return APR_ENOTIMPL;
    *used1 = apr_pstrcat(pool, pathname, APR_SDBM_DIRFEXT, NULL);
    *used2 = apr_pstrcat(pool, pathname, APR_SDBM_PAGFEXT, NULL);
    return APR_SUCCESS;
}
void apr_dbm_get_usednames(apr_pool_t *pool, const char *pathname, const char **used1, const char **used2) {
    apr_dbm_get_usednames_ex(pool, "default", pathname, used1, used2);
}
