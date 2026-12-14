/*
 * mOS — leitor ISO 9660 do libarchive (ECMA-119), com Rock Ridge (SUSP/RRIP) e Joliet. Incluído por libarchive_mos.c
 * depois de libarchive_xar.inc (usa la_timegm).
 *
 * Os metadados (descritores de volume, diretórios e áreas de continuação CE) vêm do começo da imagem: os bytes lidos
 * até o fim do último diretório ficam na memória, e o resto da imagem é lido em fluxo. As entradas saem com as pastas
 * primeiro (pais antes dos filhos) e depois os arquivos na ordem do extent na imagem. Arquivos com o mesmo extent
 * viram hard links do primeiro, como no libarchive.
 * Rock Ridge: PX (modo, nlink, dono, inode), PN (dispositivo), SL (link simbólico), NM (nome longo, com
 * continuação), TF (datas curtas e longas), CE (continuação em outro setor), CL/RE (pastas realocadas) e o salto do
 * SP. Joliet (UCS-2 com os escapes %/@, %/C, %/E) quando não há Rock Ridge. Sem nenhum dos dois: nome ISO sem o ";1".
 * Não suportado (erro com mensagem): zisofs (ZF), arquivos em vários extents (flag 0x80) e imagens com setor lógico
 * diferente de 2048.
 */

typedef struct {
    char *path; u32 mode; i64 size; u64 loc;       /* loc: byte da imagem onde começam os dados */
    u32 nlink; i64 uid, gid; u64 ino, rdev;
    i64 t[4]; int tset;                             /* 0 mtime, 1 atime, 2 ctime, 3 birthtime */
    char *link; int px, zf, multi, order;
} is_ent;
typedef struct {
    is_ent *e; int n, cap, it;
    u8 *mem; size_t memn;                           /* a imagem desde o byte 0 até onde os metadados precisaram */
    int rr, skip, joliet, streaming;
    u64 first_loc;                                  /* hard link: primeiro caminho de cada extent */
    char *last_path; u64 last_loc;
} is_st;

/* garante os bytes [off, off + n) na memória (lendo o fluxo para a frente); 0 se a imagem acabou antes */
static const u8 *is_at(archive *a, is_st *s, u64 off, size_t n) {
    if (s->streaming) return 0;
    while ((u64)s->memn < off + n) {
        const u8 *p;
        size_t k = rpeek(a, 65536, &p);
        if (k == (size_t)-1 || !k) return 0;
        u8 *g = realloc(s->mem, s->memn + k);
        if (!g) return 0;
        s->mem = g;
        memcpy(s->mem + s->memn, p, k);
        s->memn += k;
        rconsume(a, k);
    }
    return s->mem + off;
}
static u32 is_le32(const u8 *p) { return (u32)p[0] | (u32)p[1] << 8 | (u32)p[2] << 16 | (u32)p[3] << 24; }
/* data curta de 7 bytes: anos desde 1900, mês, dia, hora, minuto, segundo, fuso em 15 min */
static i64 is_t7(const u8 *b) {
    if (!b[1] || !b[2]) return 0;
    return la_timegm(1900 + b[0], b[1], b[2], b[3], b[4], b[5]) - (i64)(signed char)b[6] * 900;
}
/* data longa de 17 bytes: "AAAAMMDDHHMMSScc" + fuso */
static i64 is_t17(const u8 *b) {
    int v[6], w[6] = {4, 2, 2, 2, 2, 2}, o = 0;
    for (int i = 0; i < 6; i++) { v[i] = 0; for (int k = 0; k < w[i]; k++, o++) v[i] = v[i] * 10 + (b[o] >= '0' && b[o] <= '9' ? b[o] - '0' : 0); }
    if (!v[1] || !v[2]) return 0;
    return la_timegm(v[0], v[1], v[2], v[3], v[4], v[5]) - (i64)(signed char)b[16] * 900;
}
static void is_add(sbuf *b, const u8 *p, size_t n) { sb_add(b, p, n); }
/* entradas SUSP de um registro (e das áreas CE, até 16 níveis) */
static void is_susp(archive *a, is_st *s, const u8 *p, const u8 *end, is_ent *E, sbuf *nm, int *nm_done, sbuf *sl, int *sl_more, int depth, int *re) {
    while (p + 4 <= end) {
        u32 len = p[2];
        if (len < 4 || p + len > end) break;
        if (p[0] == 'S' && p[1] == 'T') break;
        if (p[0] == 'C' && p[1] == 'E' && len >= 28 && depth < 16) {
            u64 off = (u64)is_le32(p + 4) * 2048 + is_le32(p + 12);
            u32 l = is_le32(p + 20);
            const u8 *q = l < 65536 ? is_at(a, s, off, l) : 0;
            if (q) {                                /* a memória pode ter mudado de lugar: copia antes de seguir */
                u8 *c = malloc(l);
                if (c) { memcpy(c, q, l); is_susp(a, s, c, c + l, E, nm, nm_done, sl, sl_more, depth + 1, re); free(c); }
            }
        } else if (p[0] == 'P' && p[1] == 'X' && len >= 36) {
            E->mode = is_le32(p + 4); E->nlink = is_le32(p + 12); E->uid = is_le32(p + 20); E->gid = is_le32(p + 28);
            if (len >= 44) E->ino = is_le32(p + 36);
            E->px = 1;
        } else if (p[0] == 'P' && p[1] == 'N' && len >= 20) {
            E->rdev = mkdev(is_le32(p + 4), is_le32(p + 12));
        } else if (p[0] == 'N' && p[1] == 'M' && len >= 5 && !*nm_done) {
            u8 f = p[4];
            if (f & 2) { sb_str(nm, "."); *nm_done = 1; }
            else if (f & 4) { sb_str(nm, ".."); *nm_done = 1; }
            else { is_add(nm, p + 5, len - 5); if (!(f & 1)) *nm_done = 1; }
            if (!nm->s) sb_add(nm, "", 0);
        } else if (p[0] == 'S' && p[1] == 'L' && len >= 5) {
            const u8 *c = p + 5, *ce = p + len;
            while (c + 2 <= ce && c + 2 + c[1] <= ce) {
                u8 cf = c[0];
                if (!*sl_more && sl->n && !(sl->n == 1 && sl->s[0] == '/')) sb_str(sl, "/");
                if (cf & 2) sb_str(sl, ".");
                else if (cf & 4) sb_str(sl, "..");
                else if (cf & 8) sb_str(sl, "/");
                else is_add(sl, c + 2, c[1]);
                *sl_more = cf & 1;
                c += 2 + c[1];
            }
            if (!sl->s) sb_add(sl, "", 0);
        } else if (p[0] == 'T' && p[1] == 'F' && len >= 5) {
            u8 f = p[4];
            int lf = f & 0x80, w = lf ? 17 : 7;
            const u8 *t = p + 5;
            /* ordem: criação, modificação, acesso, atributos; depois backup, expiração, efetiva (ignorados) */
            static const int slot[4] = {3, 0, 1, 2};
            for (int i = 0; i < 7; i++) {
                if (!(f & (1 << i))) continue;
                if (t + w > p + len) break;
                if (i < 4) { E->t[slot[i]] = lf ? is_t17(t) : is_t7(t); E->tset |= 1 << slot[i]; }
                t += w;
            }
        } else if (p[0] == 'C' && p[1] == 'L' && len >= 12) {
            E->loc = (u64)is_le32(p + 4) * 2048; E->mode = (E->mode & 07777) | AE_IFDIR; E->size = -1;   /* tamanho lido no "." dela */
        } else if (p[0] == 'R' && p[1] == 'E') *re = 1;
        else if (p[0] == 'Z' && p[1] == 'F') E->zf = 1;
        else if (p[0] == 'S' && p[1] == 'P' && len >= 7 && depth == 0) s->skip = p[6];
        p += len;
    }
}
static int is_push(is_st *s, is_ent *E) {
    if (s->n == s->cap) {
        int nc = s->cap ? s->cap * 2 : 128;
        is_ent *g = realloc(s->e, sizeof *g * (size_t)nc);
        if (!g) return -1;
        s->e = g; s->cap = nc;
    }
    E->order = s->n;
    s->e[s->n++] = *E;
    return 0;
}
static char *is_name(is_st *s, const u8 *n, u32 nl, int dir) {
    char *o;
    if (s->joliet) {                                /* UCS-2 BE (pares substitutos viram UTF-8 de 4 bytes) */
        o = malloc((size_t)nl * 2 + 1);
        if (!o) return 0;
        char *d = o;
        for (u32 i = 0; i + 1 < nl; i += 2) {
            u32 c = (u32)n[i] << 8 | n[i + 1];
            if (c >= 0xd800 && c < 0xdc00 && i + 3 < nl) { u32 c2 = (u32)n[i + 2] << 8 | n[i + 3]; if (c2 >= 0xdc00 && c2 < 0xe000) { c = 0x10000 + ((c - 0xd800) << 10) + (c2 - 0xdc00); i += 2; } }
            if (c < 0x80) *d++ = (char)c;
            else if (c < 0x800) { *d++ = (char)(0xc0 | c >> 6); *d++ = (char)(0x80 | (c & 63)); }
            else if (c < 0x10000) { *d++ = (char)(0xe0 | c >> 12); *d++ = (char)(0x80 | (c >> 6 & 63)); *d++ = (char)(0x80 | (c & 63)); }
            else { *d++ = (char)(0xf0 | c >> 18); *d++ = (char)(0x80 | (c >> 12 & 63)); *d++ = (char)(0x80 | (c >> 6 & 63)); *d++ = (char)(0x80 | (c & 63)); }
        }
        *d = 0;
    } else o = xstrndup((const char *)n, nl);
    if (!o) return 0;
    if (!dir) {                                     /* "NOME.EXT;1" -> "NOME.EXT"; "NOME." -> "NOME" */
        char *v = strrchr(o, ';');
        if (v) *v = 0;
        size_t l = strlen(o);
        if (l > 1 && o[l - 1] == '.') o[l - 1] = 0;
    }
    return o;
}
/* lê um diretório (extent em loc, size bytes) e empilha os filhos; as pastas entram na fila de diretórios */
typedef struct { char *path; u64 loc; i64 size; } is_dq;
static int is_dir(archive *a, is_st *s, const char *prefix, u64 loc, i64 size, is_dq **q, int *qn, int *qcap, int root) {
    if (size <= 0 || size > (256 << 20)) return 0;
    if (!is_at(a, s, loc, (size_t)size)) { a_err(a, E_FTYPE, "ISO 9660: diretório fora da imagem"); return -1; }
    for (i64 off = 0; off < size;) {
        const u8 *r = s->mem + loc + off;
        u32 len = r[0];
        if (!len) { off = (off / 2048 + 1) * 2048; continue; }
        if (len < 34 || off + len > size) break;
        u8 fl = r[25];
        u32 nl = r[32];
        u8 rec[256];
        memcpy(rec, r, len);                        /* is_susp pode mexer em s->mem (CE) */
        const u8 *nmp = rec + 33;
        off += len;
        int dot = nl == 1 && (nmp[0] == 0 || nmp[0] == 1);
        u32 su0 = 33 + nl + !(nl & 1) + (u32)s->skip;
        (void)root;
        if (dot) continue;
        is_ent E;
        memset(&E, 0, sizeof E);
        E.loc = (u64)is_le32(rec + 2) * 2048 + (u64)rec[1] * 2048;
        E.size = (i64)is_le32(rec + 10);
        E.multi = (fl & 0x80) != 0;
        int dir = (fl & 2) != 0;
        E.mode = dir ? (AE_IFDIR | 0555) : (AE_IFREG | 0444);
        E.t[0] = is_t7(rec + 18); E.tset = 1;
        E.nlink = 1;
        sbuf nm = {0}, sl = {0};
        int nm_done = 0, sl_more = 0, re = 0;
        if (s->rr && su0 < len) is_susp(a, s, rec + su0, rec + len, &E, &nm, &nm_done, &sl, &sl_more, 0, &re);
        if (re) { free(nm.s); free(sl.s); continue; }   /* pasta realocada: aparece pelo CL do pai verdadeiro */
        char *name = nm.s ? xstrndup(nm.s, nm.n) : is_name(s, nmp, nl, dir);
        free(nm.s);
        if (!name) { free(sl.s); return -1; }
        if (E.px) { if (!(E.mode & AE_IFMT)) E.mode |= dir ? AE_IFDIR : AE_IFREG; }
        if ((E.mode & AE_IFMT) == AE_IFDIR) dir = 1;
        if (sl.s) { E.link = xstrndup(sl.s, sl.n); free(sl.s); if ((E.mode & AE_IFMT) != AE_IFLNK && !E.px) E.mode = AE_IFLNK | 0777; }
        size_t pl = strlen(prefix), ln = strlen(name);
        E.path = malloc(pl + ln + 2);
        if (!E.path) { free(name); free(E.link); return -1; }
        if (pl) { memcpy(E.path, prefix, pl); E.path[pl] = '/'; memcpy(E.path + pl + 1, name, ln + 1); } else memcpy(E.path, name, ln + 1);
        free(name);
        if (dir) {
            if (E.size < 0) {                       /* CL: o tamanho vem do "." da pasta realocada */
                const u8 *d = is_at(a, s, E.loc, 34);
                E.size = d ? (i64)is_le32(d + 10) : 0;
            }
            if (*qn == *qcap) { int nc = *qcap ? *qcap * 2 : 64; is_dq *g = realloc(*q, sizeof *g * (size_t)nc); if (!g) return -1; *q = g; *qcap = nc; }
            (*q)[*qn].path = strdup(E.path); (*q)[*qn].loc = E.loc; (*q)[*qn].size = E.size; (*qn)++;
            E.size = 0;
        }
        if ((E.mode & AE_IFMT) != AE_IFREG) E.size = 0;
        if (is_push(s, &E)) return -1;
    }
    return 0;
}
static void is_free(archive *a) {
    is_st *s = a->fx;
    if (!s) return;
    for (int i = 0; i < s->n; i++) { free(s->e[i].path); free(s->e[i].link); }
    free(s->e); free(s->mem); free(s->last_path); free(s);
    a->fx = 0;
}
static int is_cmp(const is_ent *x, const is_ent *y) {
    int dx = (x->mode & AE_IFMT) == AE_IFDIR, dy = (y->mode & AE_IFMT) == AE_IFDIR;
    if (dx != dy) return dx ? -1 : 1;              /* pastas primeiro, na ordem em que foram achadas */
    if (dx) return x->order - y->order;
    u64 kx = x->size ? x->loc : 0, ky = y->size ? y->loc : 0;
    if (kx != ky) return kx < ky ? -1 : 1;
    return x->order - y->order;
}
static void is_sort(is_ent *v, int n) {             /* mergesort estável */
    if (n < 2) return;
    is_ent *t = malloc(sizeof *t * (size_t)n);
    if (!t) return;
    for (int w = 1; w < n; w *= 2)
        for (int i = 0; i < n; i += 2 * w) {
            int m = i + w < n ? i + w : n, e = i + 2 * w < n ? i + 2 * w : n, a = i, b = m, k = i;
            while (a < m && b < e) t[k++] = is_cmp(&v[a], &v[b]) <= 0 ? v[a++] : v[b++];
            while (a < m) t[k++] = v[a++];
            while (b < e) t[k++] = v[b++];
            for (k = i; k < e; k++) v[k] = t[k];
        }
    free(t);
}
static int is_open(archive *a) {
    is_st *s = calloc(1, sizeof *s);
    if (!s) return -1;
    a->fx = s;
    /* descritores de volume a partir do setor 16 */
    const u8 *pvd = 0, *svd = 0;
    u64 pvd_off = 0, svd_off = 0;
    for (u64 sec = 16; sec < 16 + 64; sec++) {
        const u8 *d = is_at(a, s, sec * 2048, 2048);
        if (!d || memcmp(d + 1, "CD001", 5)) { a_err(a, E_FTYPE, "ISO 9660: descritores de volume inválidos"); return -1; }
        if (d[0] == 255) break;
        if (d[0] == 1 && !pvd_off) pvd_off = sec * 2048 + 1;
        if (d[0] == 2 && !svd_off && d[88] == '%' && d[89] == '/' && (d[90] == '@' || d[90] == 'C' || d[90] == 'E')) svd_off = sec * 2048 + 1;
    }
    if (!pvd_off) { a_err(a, E_FTYPE, "ISO 9660: sem descritor primário"); return -1; }
    pvd = s->mem + pvd_off - 1;
    if ((pvd[128] | pvd[129] << 8) != 2048) { a_err(a, E_FTYPE, "ISO 9660: setor lógico de %u bytes não suportado", (unsigned)(pvd[128] | pvd[129] << 8)); return -1; }
    u64 rloc = (u64)is_le32(pvd + 156 + 2) * 2048;
    i64 rsize = (i64)is_le32(pvd + 156 + 10);
    /* Rock Ridge: SP no "." da raiz. Joliet com Rock Ridge (o hdiutil grava os dois) ganha: nomes Unicode e os
       atributos do RR; senão o primário com RR; senão o Joliet puro; senão o primário com os nomes ISO */
    int prr = 0, pskip = 0, jrr = 0, jskip = 0;
    const u8 *r0 = is_at(a, s, rloc, 2048);
    if (r0 && r0[0] >= 34 + 7 && r0[32] == 1 && r0[34] == 'S' && r0[35] == 'P' && r0[38] == 0xbe && r0[39] == 0xef) { prr = 1; pskip = r0[40]; }
    u64 jloc = 0; i64 jsize = 0;
    if (svd_off) {
        svd = s->mem + svd_off - 1;
        jloc = (u64)is_le32(svd + 156 + 2) * 2048;
        jsize = (i64)is_le32(svd + 156 + 10);
        const u8 *j0 = is_at(a, s, jloc, 2048);
        if (j0 && j0[0] >= 34 + 7 && j0[32] == 1 && j0[34] == 'S' && j0[35] == 'P' && j0[38] == 0xbe && j0[39] == 0xef) { jrr = 1; jskip = j0[40]; }
    }
    if (svd_off && (jrr || !prr)) { s->joliet = 1; s->rr = jrr; s->skip = jskip; rloc = jloc; rsize = jsize; }
    else { s->rr = prr; s->skip = pskip; }
    is_dq *q = 0;
    int qn = 0, qcap = 0, qi = 0, err = 0;
    if (is_dir(a, s, "", rloc, rsize, &q, &qn, &qcap, 1)) err = 1;
    for (; !err && qi < qn; qi++) {
        if (qi > 100000) { a_err(a, E_FTYPE, "ISO 9660: diretórios demais (laço?)"); err = 1; break; }
        if (is_dir(a, s, q[qi].path, q[qi].loc, q[qi].size, &q, &qn, &qcap, 0)) err = 1;
    }
    for (int i = 0; i < qn; i++) free(q[i].path);
    free(q);
    if (err) return -1;
    is_sort(s->e, s->n);
    return 0;
}
static int read_iso(archive *a, archive_entry *e) {
    if (!a->fx) { if (is_open(a)) return ARCHIVE_FATAL; if (((is_st *)a->fx)->rr) a->fmt = FMT_ISO + 1; }
    is_st *s = a->fx;
    if (s->it >= s->n) return ARCHIVE_EOF;
    is_ent *E = &s->e[s->it++];
    archive_entry_clear(e);
    archive_entry_set_pathname(e, E->path);
    archive_entry_set_mode(e, E->mode);
    if (E->px) { archive_entry_set_uid(e, E->uid); archive_entry_set_gid(e, E->gid); archive_entry_set_nlink(e, E->nlink); if (E->ino) archive_entry_set_ino(e, (i64)E->ino); }
    if (E->tset & 1) archive_entry_set_mtime(e, E->t[0], 0);
    if (E->tset & 2) archive_entry_set_atime(e, E->t[1], 0);
    if (E->tset & 4) archive_entry_set_ctime(e, E->t[2], 0);
    if (E->tset & 8) archive_entry_set_birthtime(e, E->t[3], 0);
    if (E->link) archive_entry_set_symlink(e, E->link);
    if ((E->mode & AE_IFMT) == AE_IFCHR || (E->mode & AE_IFMT) == AE_IFBLK) archive_entry_set_rdev(e, E->rdev);
    a->doff = 0; a->pad = 0; a->dcrc_check = 0; a->left = 0; a->dmode = 0;
    if ((E->mode & AE_IFMT) != AE_IFREG || !E->size) { archive_entry_set_size(e, (E->mode & AE_IFMT) == AE_IFREG ? E->size : 0); return ARCHIVE_OK; }
    if (s->last_path && s->last_loc == E->loc) {     /* mesmo extent do anterior: hard link */
        archive_entry_set_hardlink(e, s->last_path);
        archive_entry_set_size(e, 0);
        return ARCHIVE_OK;
    }
    free(s->last_path);
    s->last_path = strdup(E->path); s->last_loc = E->loc;
    archive_entry_set_size(e, E->size);
    if (E->zf) { a_err(a, E_NOTSUP, "ISO 9660: %s em zisofs não suportado no mOS", E->path); return ARCHIVE_WARN; }
    if (E->multi) { a_err(a, E_NOTSUP, "ISO 9660: %s em vários extents não suportado no mOS", E->path); return ARCHIVE_WARN; }
    u64 end = E->loc + (u64)E->size;
    if (!s->streaming && end <= s->memn) {          /* dentro da parte já lida: copia da memória */
        a->dbuf = malloc((size_t)E->size);
        if (!a->dbuf) return ARCHIVE_FATAL;
        memcpy(a->dbuf, s->mem + E->loc, (size_t)E->size);
        a->dbufn = (size_t)E->size; a->dbufpos = 0; a->dmode = 5;
        return ARCHIVE_OK;
    }
    if (!s->streaming && E->loc < s->memn) {        /* começa na memória e passa do fim dela: lê o resto também */
        if (!is_at(a, s, E->loc, (size_t)E->size)) { a_err(a, E_FTYPE, "ISO 9660: %s truncado", E->path); return ARCHIVE_FATAL; }
        a->dbuf = malloc((size_t)E->size);
        if (!a->dbuf) return ARCHIVE_FATAL;
        memcpy(a->dbuf, s->mem + E->loc, (size_t)E->size);
        a->dbufn = (size_t)E->size; a->dbufpos = 0; a->dmode = 5;
        return ARCHIVE_OK;
    }
    if (!s->streaming) { s->streaming = 1; free(s->mem); s->mem = 0; }   /* daqui em diante, só fluxo */
    u64 cur = top_total(a);
    if (E->loc < cur) { a_err(a, E_FTYPE, "ISO 9660: %s fora de ordem na imagem", E->path); return ARCHIVE_WARN; }
    if (E->loc > cur && rskip(a, (i64)(E->loc - cur))) return ARCHIVE_FATAL;
    a->dmode = 1; a->left = E->size;
    return ARCHIVE_OK;
}
