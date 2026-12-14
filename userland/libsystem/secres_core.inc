/* mOS — recursos selados de um bundle assinado (_CodeSignature/CodeResources), sem dependências além de
 * seccode_core.inc (hashes, leitor do Mach-O). Incluído por security.c (libSystem) e por tools/secrestest.c (teste de
 * host contra o SecStaticCodeCheckValidity do macOS).
 *
 * O CodeResources é um plist XML com:
 *   files2  caminho (relativo à base dos recursos: X.app/Contents, X.framework/Versions/A) -> { hash2 = SHA-256 }
 *           ou { symlink = destino } ou { cdhash, requirement } (código aninhado) ou com optional = true
 *   rules2  expressão regular -> true (peso 1) ou { weight, omit, optional, nested, exclude }
 *   files/rules são o formato antigo (hash SHA-1), usado só quando não há files2.
 * A conferência segue o macOS (medido com o SecStaticCodeCheckValidity do host):
 *   - cada entrada de files2 tem de bater: arquivo ausente (sem optional), hash diferente, link trocado = -67054
 *     (errSecCSBadResource); código aninhado sem assinatura = -67062, com outro cdhash = -67021;
 *   - um arquivo no disco que não está em files2 e cuja regra de maior peso não é omit também é -67054 ("file added");
 *     diretório vazio não conta; diretório de regra nested com extensão (X.framework) é um código, não se desce nele;
 *   - o executável principal, _CodeSignature/, _MASReceipt/ e o CodeResources antigo da raiz ficam fora.
 * Com strict (kSecCSStrictValidate/kSecCSCheckNestedCode), o código aninhado é conferido por inteiro (páginas e
 * recursos dele) e o erro dele sobe como está; dados depois da assinatura dão -67010 e um arquivo na raiz do .app,
 * fora de Contents, dá -67014, como no macOS. Não implementado: as regras com exclude além de pular a subárvore, os nomes com
 * normalização Unicode diferente (o macOS compara em NFD) e o --strict dos links que saem do bundle. */

#define RS_ERR_BAD_RESOURCE (-67054)
#define RS_ERR_RES_INVALID (-67055)
#define RS_ERR_DIR_FAILED (-67023)
#define RS_ERR_BAD_NESTED (-67021)
#define RS_ERR_UNSIGNED (-67062)
#define RS_ERR_STRICT (-67010)

enum { RS_K_NONE = 0, RS_K_FILE = 1, RS_K_DIR = 2, RS_K_LINK = 3 };

typedef struct {
    void *u;
    u8 *(*slurp)(void *u, const char *path, u64 *n);                  /* malloc; 0 = não leu */
    int (*kind)(void *u, const char *path);                            /* RS_K_*, sem seguir o link */
    int (*readlink)(void *u, const char *path, char *buf, u32 cap);    /* tamanho, ou -1 */
    /* nomes da pasta (sem . e ..), separados por \0 num buffer malloc; devolve quantos, -1 = erro */
    int (*list)(void *u, const char *dir, char **names);
    /* o código em path satisfaz o requisito (texto)? 1 sim, 0 não; pode ser 0 (sem avaliador) */
    int (*req_ok)(void *u, const char *exe, const char *req);
    /* conferência completa do código aninhado (páginas, recursos dele); 0 = válido. Só com strict; pode ser 0 */
    int (*deep)(void *u, const char *path);
} rs_io;

/* ================================================================ plist XML mínimo */
enum { RP_DICT = 1, RP_ARRAY, RP_STR, RP_DATA, RP_TRUE, RP_FALSE, RP_NUM };
typedef struct rp_node {
    int t;
    char *key;                  /* nos filhos de um dict */
    char *s;                    /* string */
    u8 *d; u32 dn;              /* data */
    long milli;                 /* integer/real em milésimos */
    struct rp_node *kid, *next;
} rp_node;

static void rp_free(rp_node *n) {
    while (n) {
        rp_node *nx = n->next;
        rp_free(n->kid);
        free(n->key); free(n->s); free(n->d);
        free(n);
        n = nx;
    }
}

typedef struct { const char *p, *e; int depth; } rp_rd;

static int rp_sw(const char *p, const char *e, const char *s) {
    while (*s) { if (p >= e || *p != *s) return 0; p++; s++; }
    return 1;
}
static void rp_ws(rp_rd *r) { while (r->p < r->e && (*r->p == ' ' || *r->p == '\t' || *r->p == '\n' || *r->p == '\r')) r->p++; }
/* pula declarações, comentários e o <plist ...> */
static void rp_skip_misc(rp_rd *r) {
    for (;;) {
        rp_ws(r);
        if (rp_sw(r->p, r->e, "<?")) { while (r->p < r->e && !rp_sw(r->p, r->e, "?>")) r->p++; r->p += 2; continue; }
        if (rp_sw(r->p, r->e, "<!--")) { while (r->p < r->e && !rp_sw(r->p, r->e, "-->")) r->p++; r->p += 3; continue; }
        if (rp_sw(r->p, r->e, "<!")) { while (r->p < r->e && *r->p != '>') r->p++; r->p++; continue; }
        if (rp_sw(r->p, r->e, "<plist")) { while (r->p < r->e && *r->p != '>') r->p++; r->p++; continue; }
        break;
    }
    if (r->p > r->e) r->p = r->e;
}

/* texto até '<', com as entidades do XML; malloc */
static char *rp_text(rp_rd *r) {
    const char *s = r->p;
    while (r->p < r->e && *r->p != '<') r->p++;
    u64 n = (u64)(r->p - s);
    char *o = malloc(n + 1);
    if (!o) return 0;
    u64 k = 0;
    for (const char *q = s; q < r->p;) {
        if (*q != '&') { o[k++] = *q++; continue; }
        const char *sc = q;
        while (sc < r->p && *sc != ';') sc++;
        if (sc >= r->p) { o[k++] = *q++; continue; }
        u32 cp = 0;
        int okc = 1;
        if (rp_sw(q, sc, "&lt")) cp = '<';
        else if (rp_sw(q, sc, "&gt")) cp = '>';
        else if (rp_sw(q, sc, "&amp")) cp = '&';
        else if (rp_sw(q, sc, "&quot")) cp = '"';
        else if (rp_sw(q, sc, "&apos")) cp = '\'';
        else if (q + 2 < sc && q[1] == '#') {
            const char *d = q + 2;
            int hex = *d == 'x' || *d == 'X';
            if (hex) d++;
            for (; d < sc; d++) {
                int v = *d >= '0' && *d <= '9' ? *d - '0' : hex && *d >= 'a' && *d <= 'f' ? *d - 'a' + 10
                      : hex && *d >= 'A' && *d <= 'F' ? *d - 'A' + 10 : -1;
                if (v < 0) { okc = 0; break; }
                cp = cp * (hex ? 16 : 10) + (u32)v;
            }
        } else okc = 0;
        if (!okc || cp > 0x10ffff) { o[k++] = *q++; continue; }
        if (cp < 0x80) o[k++] = (char)cp;
        else if (cp < 0x800) { o[k++] = (char)(0xc0 | cp >> 6); o[k++] = (char)(0x80 | (cp & 63)); }
        else if (cp < 0x10000) { o[k++] = (char)(0xe0 | cp >> 12); o[k++] = (char)(0x80 | ((cp >> 6) & 63)); o[k++] = (char)(0x80 | (cp & 63)); }
        else { o[k++] = (char)(0xf0 | cp >> 18); o[k++] = (char)(0x80 | ((cp >> 12) & 63)); o[k++] = (char)(0x80 | ((cp >> 6) & 63)); o[k++] = (char)(0x80 | (cp & 63)); }
        q = sc + 1;
    }
    o[k] = 0;
    return o;
}

static int rp_b64v(char c) {
    return c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52
         : c == '+' ? 62 : c == '/' ? 63 : -1;
}
static u8 *rp_b64(const char *s, u32 *n) {
    u64 l = strlen(s);
    u8 *o = malloc(l * 3 / 4 + 4);
    if (!o) return 0;
    u32 k = 0, acc = 0, bits = 0;
    for (; *s; s++) {
        int v = rp_b64v(*s);
        if (v < 0) continue;            /* espaço, quebra de linha, '=' */
        acc = acc << 6 | (u32)v;
        bits += 6;
        if (bits >= 8) { bits -= 8; o[k++] = (u8)(acc >> bits); }
    }
    *n = k;
    return o;
}

static long rp_milli(const char *s) {
    long v = 0, f = 0, fd = 0, sg = 1;
    while (*s == ' ' || *s == '\n' || *s == '\t') s++;
    if (*s == '-') { sg = -1; s++; } else if (*s == '+') s++;
    for (; *s >= '0' && *s <= '9'; s++) v = v * 10 + (*s - '0');
    if (*s == '.') for (s++; *s >= '0' && *s <= '9'; s++) if (fd < 3) { f = f * 10 + (*s - '0'); fd++; }
    while (fd < 3) { f *= 10; fd++; }
    long r = v * 1000 + f;
    if (*s == 'e' || *s == 'E') {
        s++;
        int es = 1, e = 0;
        if (*s == '-') { es = -1; s++; } else if (*s == '+') s++;
        for (; *s >= '0' && *s <= '9'; s++) e = e * 10 + (*s - '0');
        for (; e > 0 && r < 1000000000000L; e--) r = es > 0 ? r * 10 : r / 10;
    }
    return sg * r;
}

/* lê <nome> ou <nome/>; devolve o tamanho do nome, *vazio = 1 no autofechado */
static int rp_tag(rp_rd *r, char *nm, int cap, int *vazio) {
    rp_skip_misc(r);
    if (r->p >= r->e || *r->p != '<') return 0;
    r->p++;
    int k = 0;
    while (r->p < r->e && *r->p != '>' && *r->p != '/' && *r->p != ' ') { if (k + 1 < cap) nm[k++] = *r->p; r->p++; }
    nm[k] = 0;
    while (r->p < r->e && *r->p != '>' && *r->p != '/') r->p++;
    *vazio = r->p < r->e && *r->p == '/';
    while (r->p < r->e && *r->p != '>') r->p++;
    if (r->p < r->e) r->p++;
    return k;
}
/* espera </nome> */
static int rp_close(rp_rd *r, const char *nm) {
    rp_ws(r);
    if (!rp_sw(r->p, r->e, "</")) return 0;
    r->p += 2;
    if (!rp_sw(r->p, r->e, nm)) return 0;
    r->p += strlen(nm);
    rp_ws(r);
    if (r->p >= r->e || *r->p != '>') return 0;
    r->p++;
    return 1;
}
static int rp_at_close(rp_rd *r) { rp_skip_misc(r); return rp_sw(r->p, r->e, "</"); }

static rp_node *rp_value(rp_rd *r);
static rp_node *rp_value_tag(rp_rd *r, const char *nm, int vazio) {
    rp_node *n = calloc(1, sizeof *n);
    if (!n) return 0;
    if (!strcmp(nm, "dict") || !strcmp(nm, "array")) {
        int dict = nm[0] == 'd';
        n->t = dict ? RP_DICT : RP_ARRAY;
        if (vazio) return n;
        if (++r->depth > 64) goto ruim;
        rp_node **tail = &n->kid;
        while (!rp_at_close(r)) {
            char *key = 0;
            if (dict) {
                char t[16]; int v;
                if (!rp_tag(r, t, sizeof t, &v) || strcmp(t, "key")) goto ruim;
                key = v ? calloc(1, 1) : rp_text(r);
                if (!key || (!v && !rp_close(r, "key"))) { free(key); goto ruim; }
            }
            rp_node *c = rp_value(r);
            if (!c) { free(key); goto ruim; }
            c->key = key;
            *tail = c;
            tail = &c->next;
        }
        r->depth--;
        if (!rp_close(r, nm)) goto ruim;
        return n;
    }
    if (!strcmp(nm, "true") || !strcmp(nm, "false")) {
        n->t = nm[0] == 't' ? RP_TRUE : RP_FALSE;
        if (!vazio && !rp_close(r, nm)) goto ruim;
        return n;
    }
    if (!strcmp(nm, "string") || !strcmp(nm, "data") || !strcmp(nm, "integer") || !strcmp(nm, "real") ||
        !strcmp(nm, "date")) {
        char *t = vazio ? calloc(1, 1) : rp_text(r);
        if (!t || (!vazio && !rp_close(r, nm))) { free(t); goto ruim; }
        if (nm[0] == 'd' && nm[1] == 'a' && nm[2] == 't' && nm[3] == 'a') {
            n->t = RP_DATA;
            n->d = rp_b64(t, &n->dn);
            free(t);
            if (!n->d) goto ruim;
        } else if (nm[0] == 'i' || nm[0] == 'r') {
            n->t = RP_NUM;
            n->milli = rp_milli(t);
            free(t);
        } else { n->t = RP_STR; n->s = t; }
        return n;
    }
ruim:
    rp_free(n);
    return 0;
}
static rp_node *rp_value(rp_rd *r) {
    char nm[16]; int vazio;
    if (!rp_tag(r, nm, sizeof nm, &vazio)) return 0;
    return rp_value_tag(r, nm, vazio);
}
/* plist binário (bplist00): o Info.plist de muitos bundles vem assim */
typedef struct { const u8 *b; u64 n, offtab, nobj; u32 isz, rsz; } rp_bin;
static u64 rp_be(const u8 *p, u32 k) { u64 v = 0; while (k--) v = v << 8 | *p++; return v; }
static int rp_bin_len(const rp_bin *x, u64 *pos, u32 low, u64 *cnt) {
    if (low != 15) { *cnt = low; return 1; }
    if (*pos >= x->n || (x->b[*pos] >> 4) != 1) return 0;
    u32 k = 1u << (x->b[*pos] & 15);
    if (k > 8 || *pos + 1 + k > x->n) return 0;
    *cnt = rp_be(x->b + *pos + 1, k);
    *pos += 1 + k;
    return 1;
}
static rp_node *rp_bin_obj(const rp_bin *x, u64 idx, int depth) {
    if (idx >= x->nobj || depth > 64) return 0;
    u64 pos = rp_be(x->b + x->offtab + idx * x->isz, x->isz);
    if (pos >= x->n) return 0;
    u8 m = x->b[pos++];
    u32 hi = m >> 4, low = m & 15;
    rp_node *o = calloc(1, sizeof *o);
    if (!o) return 0;
    u64 cnt = 0;
    switch (hi) {
    case 0:
        if (low != 8 && low != 9) goto ruim;
        o->t = low == 9 ? RP_TRUE : RP_FALSE;
        return o;
    case 1: {
        u32 k = 1u << low;
        if (k > 16 || pos + k > x->n) goto ruim;
        o->t = RP_NUM;
        o->milli = (long)rp_be(x->b + pos + (k > 8 ? k - 8 : 0), k > 8 ? 8 : k) * 1000;
        return o;
    }
    case 2: {
        u32 k = 1u << low;
        if ((k != 4 && k != 8) || pos + k > x->n) goto ruim;
        union { u32 i; float f; } f4;
        union { u64 i; double d; } f8;
        double d;
        if (k == 4) { f4.i = (u32)rp_be(x->b + pos, 4); d = f4.f; } else { f8.i = rp_be(x->b + pos, 8); d = f8.d; }
        o->t = RP_NUM;
        o->milli = (long)(d * 1000.0);
        return o;
    }
    case 4: case 5: case 6: {
        if (!rp_bin_len(x, &pos, low, &cnt)) goto ruim;
        u64 bytes = hi == 6 ? cnt * 2 : cnt;
        if (bytes > x->n || pos + bytes > x->n) goto ruim;
        if (hi == 4) {
            o->t = RP_DATA;
            o->d = malloc(bytes ? bytes : 1);
            if (!o->d) goto ruim;
            memcpy(o->d, x->b + pos, bytes);
            o->dn = (u32)bytes;
            return o;
        }
        o->t = RP_STR;
        o->s = malloc(hi == 6 ? cnt * 3 + 1 : cnt + 1);
        if (!o->s) goto ruim;
        if (hi == 5) { memcpy(o->s, x->b + pos, cnt); o->s[cnt] = 0; return o; }
        u64 k = 0;
        for (u64 i = 0; i < cnt; i++) {
            u32 c = (u32)rp_be(x->b + pos + i * 2, 2);
            if (c >= 0xd800 && c < 0xdc00 && i + 1 < cnt) {
                u32 c2 = (u32)rp_be(x->b + pos + i * 2 + 2, 2);
                if (c2 >= 0xdc00 && c2 < 0xe000) { c = 0x10000 + ((c - 0xd800) << 10) + (c2 - 0xdc00); i++; }
            }
            if (c < 0x80) o->s[k++] = (char)c;
            else if (c < 0x800) { o->s[k++] = (char)(0xc0 | c >> 6); o->s[k++] = (char)(0x80 | (c & 63)); }
            else if (c < 0x10000) { o->s[k++] = (char)(0xe0 | c >> 12); o->s[k++] = (char)(0x80 | ((c >> 6) & 63)); o->s[k++] = (char)(0x80 | (c & 63)); }
            else { o->s[k++] = (char)(0xf0 | c >> 18); o->s[k++] = (char)(0x80 | ((c >> 12) & 63)); o->s[k++] = (char)(0x80 | ((c >> 6) & 63)); o->s[k++] = (char)(0x80 | (c & 63)); }
        }
        o->s[k] = 0;
        return o;
    }
    case 0xa: case 0xd: {
        if (!rp_bin_len(x, &pos, low, &cnt)) goto ruim;
        int dict = hi == 0xd;
        u64 refs = dict ? cnt * 2 : cnt;
        if (refs > x->n || pos + refs * x->rsz > x->n) goto ruim;
        o->t = dict ? RP_DICT : RP_ARRAY;
        rp_node **tail = &o->kid;
        for (u64 i = 0; i < cnt; i++) {
            u64 vr = rp_be(x->b + pos + (dict ? cnt + i : i) * x->rsz, x->rsz);
            rp_node *v = rp_bin_obj(x, vr, depth + 1);
            if (!v) goto ruim;
            if (dict) {
                rp_node *k = rp_bin_obj(x, rp_be(x->b + pos + i * x->rsz, x->rsz), depth + 1);
                if (!k || k->t != RP_STR) { rp_free(k); rp_free(v); goto ruim; }
                v->key = k->s;
                k->s = 0;
                rp_free(k);
            }
            *tail = v;
            tail = &v->next;
        }
        return o;
    }
    default:
        break;                         /* datas, UID e conjuntos: o CodeResources e o Info.plist não pedem */
    }
ruim:
    rp_free(o);
    return 0;
}
static rp_node *rp_parse(const u8 *b, u64 n) {
    if (n >= 40 && !memcmp(b, "bplist00", 8)) {
        const u8 *t = b + n - 32;
        rp_bin x = {b, n, rp_be(t + 24, 8), rp_be(t + 8, 8), t[6], t[7]};
        if (!x.isz || x.isz > 8 || !x.rsz || x.rsz > 8 || x.offtab >= n || x.nobj > n ||
            x.offtab + x.nobj * x.isz > n - 32) return 0;
        return rp_bin_obj(&x, rp_be(t + 16, 8), 0);
    }
    rp_rd r = {(const char *)b, (const char *)b + n, 0};
    return rp_value(&r);
}
static rp_node *rp_get(const rp_node *d, const char *key) {
    if (!d || d->t != RP_DICT) return 0;
    for (rp_node *c = d->kid; c; c = c->next) if (c->key && !strcmp(c->key, key)) return c;
    return 0;
}
static int rp_true(const rp_node *d, const char *key) { const rp_node *v = rp_get(d, key); return v && v->t == RP_TRUE; }

/* ================================================================ expressão regular (ERE, o que as regras usam)
 * Literais, \x, ., [..] e [^..] com intervalos, ^, $, grupos ( | ), e os quantificadores * + ?. Busca em qualquer
 * posição, como o regexec. */
enum { RX_CH = 1, RX_ANY, RX_SET, RX_BOL, RX_EOL, RX_GRP };
typedef struct { u8 t, c; short min, max; int a, na; u8 set[32]; } rx_n;
typedef struct { int st, n; } rx_alt;
#define RX_MAXN 128
typedef struct {
    rx_n nd[RX_MAXN]; int nn;
    rx_alt alt[RX_MAXN]; int na;
    int it[RX_MAXN * 2]; int ni;
    int bad;
    const char *s; int sl;          /* durante a busca */
    int steps;
} rx_t;

static int rx_new(rx_t *x) { if (x->nn >= RX_MAXN) { x->bad = 1; return 0; } memset(&x->nd[x->nn], 0, sizeof x->nd[0]); return x->nn++; }
static void rx_setb(u8 *set, int c) { set[(u8)c >> 3] |= (u8)(1 << ((u8)c & 7)); }
static void rx_esc_set(u8 *set, char c) {
    if (c == 'd') { for (int k = '0'; k <= '9'; k++) rx_setb(set, k); }
    else if (c == 'w') { for (int k = 0; k < 256; k++) if ((k >= '0' && k <= '9') || (k >= 'a' && k <= 'z') || (k >= 'A' && k <= 'Z') || k == '_') rx_setb(set, k); }
    else if (c == 's') { rx_setb(set, ' '); rx_setb(set, '\t'); rx_setb(set, '\n'); rx_setb(set, '\r'); rx_setb(set, '\f'); rx_setb(set, '\v'); }
    else rx_setb(set, c);
}

/* grupo: alternativas até ')' ou o fim; devolve o índice do nó */
static int rx_group(rx_t *x, const char **pp, int top) {
    int g = rx_new(x);
    if (x->bad) return g;
    x->nd[g].t = RX_GRP; x->nd[g].min = x->nd[g].max = 1;
    int tmp_alts[32], ntmp = 0;
    int items[RX_MAXN], nit = 0;
    const char *p = *pp;
    for (;;) {
        char c = *p;
        if (!c || c == '|' || c == ')') {
            if (ntmp >= 32 || x->na >= RX_MAXN || x->ni + nit > RX_MAXN * 2) { x->bad = 1; return g; }
            x->alt[x->na].st = x->ni; x->alt[x->na].n = nit;
            memcpy(&x->it[x->ni], items, (size_t)nit * sizeof(int));
            x->ni += nit;
            tmp_alts[ntmp++] = x->na++;
            nit = 0;
            if (c == '|') { p++; continue; }
            if (c == ')') { if (top) { x->bad = 1; return g; } p++; }
            else if (!top) { x->bad = 1; return g; }
            break;
        }
        int a;
        if (c == '(') { p++; a = rx_group(x, &p, 0); if (x->bad) return g; }
        else {
            a = rx_new(x);
            if (x->bad) return g;
            rx_n *n = &x->nd[a];
            n->min = n->max = 1;
            if (c == '.') { n->t = RX_ANY; p++; }
            else if (c == '^') { n->t = RX_BOL; p++; }
            else if (c == '$') { n->t = RX_EOL; p++; }
            else if (c == '\\') {
                p++;
                if (!*p) { x->bad = 1; return g; }
                if (*p == 'd' || *p == 'w' || *p == 's') { n->t = RX_SET; rx_esc_set(n->set, *p); }
                else { n->t = RX_CH; n->c = (u8)*p; }
                p++;
            } else if (c == '[') {
                n->t = RX_SET;
                p++;
                int neg = *p == '^';
                if (neg) p++;
                int first = 1;
                while (*p && (*p != ']' || first)) {
                    first = 0;
                    u8 lo = (u8)*p;
                    if (*p == '\\' && p[1]) { p++; if (*p == 'd' || *p == 'w' || *p == 's') { rx_esc_set(n->set, *p); p++; continue; } lo = (u8)*p; }
                    p++;
                    if (*p == '-' && p[1] && p[1] != ']') {
                        u8 hi = (u8)p[1];
                        p += 2;
                        for (int k = lo; k <= hi; k++) rx_setb(n->set, k);
                    } else rx_setb(n->set, lo);
                }
                if (*p != ']') { x->bad = 1; return g; }
                p++;
                if (neg) for (int k = 0; k < 32; k++) n->set[k] = (u8)~n->set[k];
            } else if (c == '*' || c == '+' || c == '?') { x->bad = 1; return g; }
            else { n->t = RX_CH; n->c = (u8)c; p++; }
        }
        char q = *p;
        if ((q == '*' || q == '+' || q == '?') && x->nd[a].t != RX_BOL && x->nd[a].t != RX_EOL) {
            x->nd[a].min = q == '+' ? 1 : 0;
            x->nd[a].max = q == '?' ? 1 : -1;
            p++;
            while (*p == '*' || *p == '+' || *p == '?') { if (*p != '?') x->nd[a].max = -1; x->nd[a].min = 0; p++; }
        }
        if (nit >= RX_MAXN) { x->bad = 1; return g; }
        items[nit++] = a;
    }
    /* as alternativas do grupo ficam seguidas em alt[] */
    if (x->na + ntmp > RX_MAXN) { x->bad = 1; return g; }
    x->nd[g].a = x->na;
    x->nd[g].na = ntmp;
    for (int k = 0; k < ntmp; k++) x->alt[x->na + k] = x->alt[tmp_alts[k]];
    x->na += ntmp;
    *pp = p;
    return g;
}
static int rx_comp(rx_t *x, const char *pat) {
    memset(x, 0, sizeof *x);
    const char *p = pat;
    rx_group(x, &p, 1);
    return !x->bad;
}

typedef struct rx_k { int kind, alt, i, node, cnt, st; const struct rx_k *up; } rx_k;
static int rx_rep(rx_t *x, int node, int cnt, int pos, const rx_k *k);
static int rx_cont(rx_t *x, const rx_k *k, int pos);
static int rx_seq(rx_t *x, int alt, int i, int pos, const rx_k *up) {
    if (i >= x->alt[alt].n) return rx_cont(x, up, pos);
    rx_k k = {0, alt, i + 1, 0, 0, 0, up};
    return rx_rep(x, x->it[x->alt[alt].st + i], 0, pos, &k);
}
static int rx_cont(rx_t *x, const rx_k *k, int pos) {
    if (!k) return 1;
    if (k->kind == 0) return rx_seq(x, k->alt, k->i, pos, k->up);
    if (pos == k->st) return k->cnt + 1 >= x->nd[k->node].min ? rx_cont(x, k->up, pos) : 0;   /* iteração vazia */
    return rx_rep(x, k->node, k->cnt + 1, pos, k->up);
}
static int rx_one(const rx_n *n, u8 c) {
    if (n->t == RX_ANY) return 1;
    if (n->t == RX_CH) return n->c == c;
    return (n->set[c >> 3] >> (c & 7)) & 1;
}
static int rx_rep(rx_t *x, int node, int cnt, int pos, const rx_k *k) {
    if (++x->steps > 2000000) return 0;
    const rx_n *n = &x->nd[node];
    if (n->t == RX_BOL) return pos == 0 && rx_cont(x, k, pos);
    if (n->t == RX_EOL) return pos == x->sl && rx_cont(x, k, pos);
    if (n->max < 0 || cnt < n->max) {
        if (n->t == RX_GRP) {
            rx_k kr = {1, 0, 0, node, cnt, pos, k};
            for (int a = 0; a < n->na; a++) if (rx_seq(x, n->a + a, 0, pos, &kr)) return 1;
        } else if (pos < x->sl && rx_one(n, (u8)x->s[pos]) && rx_rep(x, node, cnt + 1, pos + 1, k)) return 1;
    }
    return cnt >= n->min && rx_cont(x, k, pos);
}
static int rx_search(rx_t *x, const char *s) {
    x->s = s;
    x->sl = (int)strlen(s);
    x->steps = 0;
    for (int st = 0; st <= x->sl; st++) if (rx_rep(x, 0, 0, st, 0)) return 1;
    return 0;
}

/* ================================================================ regras e conferência */
enum { RS_F_OMIT = 1, RS_F_OPTIONAL = 2, RS_F_NESTED = 4, RS_F_EXCLUDE = 8 };
typedef struct { rx_t rx; long weight; int flags; } rs_rule;

typedef struct {
    const rs_io *io;
    const char *base, *mainrel;
    int strict;
    rs_rule *rules; int nrules;
    const char **sealed; int nsealed;           /* chaves de files2, em ordem */
    int err;
} rs_ctx;

static const rs_rule *rs_find(const rs_ctx *c, const char *rel) {
    const rs_rule *best = 0;
    for (int i = 0; i < c->nrules; i++) {
        rs_rule *r = &c->rules[i];
        if (!rx_search(&r->rx, rel)) continue;
        if (r->flags & RS_F_EXCLUDE) return r;
        if (!best || r->weight > best->weight) best = r;
    }
    return best;
}

static int rs_cmp(const char *a, const char *b) { return strcmp(a, b); }
static void rs_sort(const char **v, int n) {
    for (int gap = n / 2; gap > 0; gap /= 2)
        for (int i = gap; i < n; i++) {
            const char *t = v[i];
            int j = i;
            for (; j >= gap && rs_cmp(v[j - gap], t) > 0; j -= gap) v[j] = v[j - gap];
            v[j] = t;
        }
}
static int rs_is_sealed(const rs_ctx *c, const char *rel) {
    int lo = 0, hi = c->nsealed - 1;
    while (lo <= hi) {
        int m = (lo + hi) / 2, d = rs_cmp(c->sealed[m], rel);
        if (!d) return 1;
        if (d < 0) lo = m + 1; else hi = m - 1;
    }
    return 0;
}

/* ---- código aninhado: o executável do bundle (Info.plist CFBundleExecutable) ou o próprio arquivo */
static int rs_join(char *o, u32 cap, const char *a, const char *b) {
    u64 la = strlen(a), lb = strlen(b);
    if (la + 1 + lb + 1 > cap) return 0;
    memcpy(o, a, la);
    o[la] = '/';
    memcpy(o + la + 1, b, lb + 1);
    return 1;
}
static int rs_nested_exe(const rs_ctx *c, const char *path, char *exe, u32 cap) {
    int k = c->io->kind(c->io->u, path);
    if (k == RS_K_FILE) { u64 l = strlen(path); if (l + 1 > cap) return 0; memcpy(exe, path, l + 1); return 1; }
    if (k != RS_K_DIR) return 0;
    static const char *const infos[] = {"Contents/Info.plist", "Versions/Current/Resources/Info.plist", "Info.plist"};
    static const char *const dirs[] = {"Contents/MacOS", "Versions/Current", ""};
    for (int i = 0; i < 3; i++) {
        char p[1200];
        if (!rs_join(p, sizeof p, path, infos[i])) continue;
        u64 n = 0;
        u8 *b = c->io->slurp(c->io->u, p, &n);
        if (!b) continue;
        rp_node *pl = rp_parse(b, n);
        free(b);
        const rp_node *e = rp_get(pl, "CFBundleExecutable");
        int ok = 0;
        if (e && e->t == RP_STR && e->s[0]) {
            char d[1200];
            if (dirs[i][0] ? rs_join(d, sizeof d, path, dirs[i]) : (strlen(path) < sizeof d && (memcpy(d, path, strlen(path) + 1), 1)))
                ok = rs_join(exe, cap, d, e->s);
        }
        rp_free(pl);
        if (ok) return 1;
    }
    return 0;
}

/* confere uma entrada { cdhash, requirement } */
static int rs_nested(const rs_ctx *c, const char *path, const rp_node *ent) {
    const rp_node *ch = rp_get(ent, "cdhash"), *rq = rp_get(ent, "requirement");
    char exe[1200];
    int k = c->io->kind(c->io->u, path);
    if (k == RS_K_NONE) return RS_ERR_BAD_RESOURCE;
    if (!rs_nested_exe(c, path, exe, sizeof exe)) return RS_ERR_BAD_NESTED;
    u64 n = 0;
    u8 *b = c->io->slurp(c->io->u, exe, &n);
    if (!b) return RS_ERR_BAD_RESOURCE;
    u32 ns = sc_fat_count(b, n);
    int assinado = 0, bate = 0;
    for (u32 i = 0; i < ns && !bate; i++) {
        u64 sl;
        const u8 *m = sc_fat_slice_at(b, n, i, &sl);
        sc_info o;
        if (!m || sc_parse(m, sl, &o) != SC_OK) continue;
        assinado = 1;
        /* o codesign grava o cdhash da fatia da máquina que assinou: qualquer fatia vale */
        if (ch && ch->t == RP_DATA)
            for (u32 j = 0; j < o.ncdhash && !bate; j++)
                if (ch->dn == 20 && !memcmp(o.cdhashes[j], ch->d, 20)) bate = 1;
    }
    free(b);
    if (!ns) return RS_ERR_BAD_NESTED;
    if (!assinado) return RS_ERR_UNSIGNED;
    if (!bate && rq && rq->t == RP_STR && c->io->req_ok && c->io->req_ok(c->io->u, exe, rq->s)) bate = 1;
    if (!bate) return RS_ERR_BAD_NESTED;
    /* strict: o erro do próprio código aninhado sobe como está (página = -67061, recurso = -67054, dados depois da
     * assinatura = -67010) */
    return c->strict && c->io->deep ? c->io->deep(c->io->u, path) : 0;
}

static int rs_hash_file(const rs_ctx *c, const char *path, int t, const rp_node *h) {
    if (!h || h->t != RP_DATA || h->dn != sc_hash_len(t)) return RS_ERR_RES_INVALID;
    u64 n = 0;
    u8 *b = c->io->slurp(c->io->u, path, &n);
    if (!b) return RS_ERR_BAD_RESOURCE;
    u8 d[64];
    int ok = sc_hash(t, b, n, d) && !memcmp(d, h->d, h->dn);
    free(b);
    return ok ? 0 : RS_ERR_BAD_RESOURCE;
}

/* uma entrada selada; v2 = files2 */
static int rs_check_entry(const rs_ctx *c, const rp_node *e, int v2) {
    char p[1200];
    if (!e->key || !rs_join(p, sizeof p, c->base, e->key)) return RS_ERR_RES_INVALID;
    int k = c->io->kind(c->io->u, p);
    if (e->t == RP_DATA) {                                      /* formato antigo: o SHA-1 direto */
        if (k == RS_K_NONE) return RS_ERR_BAD_RESOURCE;
        if (k != RS_K_FILE) return RS_ERR_BAD_RESOURCE;
        return rs_hash_file(c, p, SC_HASH_SHA1, e);
    }
    if (e->t != RP_DICT) return RS_ERR_RES_INVALID;
    if (k == RS_K_NONE) return rp_true(e, "optional") ? 0 : RS_ERR_BAD_RESOURCE;
    const rp_node *ln = rp_get(e, "symlink");
    if (ln) {
        char t[1200];
        int l = k == RS_K_LINK ? c->io->readlink(c->io->u, p, t, sizeof t - 1) : -1;
        if (l < 0 || ln->t != RP_STR) return RS_ERR_BAD_RESOURCE;
        t[l] = 0;
        return strcmp(t, ln->s) ? RS_ERR_BAD_RESOURCE : 0;
    }
    if (rp_get(e, "cdhash")) return rs_nested(c, p, e);
    if (k != RS_K_FILE) return RS_ERR_BAD_RESOURCE;
    const rp_node *h2 = rp_get(e, "hash2");
    if (v2 && h2) return rs_hash_file(c, p, SC_HASH_SHA256, h2);
    return rs_hash_file(c, p, SC_HASH_SHA1, rp_get(e, "hash"));
}

/* varre a pasta (rel relativo à base) atrás de arquivos que não estão selados */
static void rs_scan(rs_ctx *c, const char *rel, int depth) {
    if (c->err || depth > 64) return;
    char dir[1200];
    if (rel[0] ? !rs_join(dir, sizeof dir, c->base, rel) : strlen(c->base) + 1 > sizeof dir) return;
    if (!rel[0]) memcpy(dir, c->base, strlen(c->base) + 1);
    char *names = 0;
    int nn = c->io->list(c->io->u, dir, &names);
    const char *nm = names;
    for (int i = 0; i < nn && !c->err; i++, nm += strlen(nm) + 1) {
        char r2[1200], full[1200];
        if (rel[0] ? !rs_join(r2, sizeof r2, rel, nm) : (strlen(nm) + 1 > sizeof r2)) continue;
        if (!rel[0]) memcpy(r2, nm, strlen(nm) + 1);
        if (!rel[0] && (!strcmp(nm, "_CodeSignature") || !strcmp(nm, "CodeResources") || !strcmp(nm, "_MASReceipt"))) continue;
        if (c->mainrel && !strcmp(r2, c->mainrel)) continue;
        if (!rs_join(full, sizeof full, c->base, r2)) continue;
        int k = c->io->kind(c->io->u, full);
        const rs_rule *ru = rs_find(c, r2);
        if (k == RS_K_DIR) {
            if (ru && (ru->flags & RS_F_EXCLUDE)) continue;
            if (ru && (ru->flags & RS_F_NESTED) && strchr(nm, '.')) {          /* um bundle aninhado */
                if (!(ru->flags & RS_F_OMIT) && !rs_is_sealed(c, r2)) c->err = RS_ERR_BAD_RESOURCE;
#ifdef RS_TRACE
                if (c->err) printf("rs: bundle acrescentado %s\n", r2);
#endif
                continue;
            }
            rs_scan(c, r2, depth + 1);
            continue;
        }
        if (k == RS_K_NONE) continue;
        if (!ru || (ru->flags & (RS_F_OMIT | RS_F_EXCLUDE))) continue;
        if (!rs_is_sealed(c, r2)) c->err = RS_ERR_BAD_RESOURCE;                 /* arquivo acrescentado */
#ifdef RS_TRACE
        if (c->err) printf("rs: acrescentado %s\n", r2);
#endif
    }
    free(names);
}

/* confere os recursos; base = pasta dos recursos (X.app/Contents), mainrel = executável principal relativo a ela.
 * 0 = íntegro, ou o OSStatus do macOS. */
static int rs_verify(const u8 *plist, u64 n, const char *base, const char *mainrel, int strict, const rs_io *io) {
    rp_node *pl = rp_parse(plist, n);
    if (!pl || pl->t != RP_DICT) { rp_free(pl); return RS_ERR_RES_INVALID; }
    rs_ctx c;
    memset(&c, 0, sizeof c);
    c.io = io; c.base = base; c.mainrel = mainrel; c.strict = strict;
    const rp_node *files = rp_get(pl, "files2"), *rules = rp_get(pl, "rules2");
    int v2 = files != 0;
    if (!files) { files = rp_get(pl, "files"); rules = rp_get(pl, "rules"); }
    int r = 0;
    if (!files || files->t != RP_DICT) { r = RS_ERR_RES_INVALID; goto fim; }
    int nr = 0, nf = 0;
    if (rules && rules->t == RP_DICT) for (const rp_node *q = rules->kid; q; q = q->next) nr++;
    for (const rp_node *q = files->kid; q; q = q->next) nf++;
    c.rules = calloc((size_t)(nr ? nr : 1), sizeof *c.rules);
    c.sealed = calloc((size_t)(nf ? nf : 1), sizeof *c.sealed);
    if (!c.rules || !c.sealed) { r = RS_ERR_RES_INVALID; goto fim; }
    if (rules && rules->t == RP_DICT)
        for (const rp_node *q = rules->kid; q; q = q->next) {
            rs_rule *ru = &c.rules[c.nrules];
            if (!q->key || !rx_comp(&ru->rx, q->key)) { r = -67053; goto fim; }   /* errSecCSResourceRulesInvalid */
            ru->weight = 1000;
            if (q->t == RP_DICT) {
                const rp_node *w = rp_get(q, "weight");
                if (w && w->t == RP_NUM) ru->weight = w->milli;
                if (rp_true(q, "omit")) ru->flags |= RS_F_OMIT;
                if (rp_true(q, "optional")) ru->flags |= RS_F_OPTIONAL;
                if (rp_true(q, "nested")) ru->flags |= RS_F_NESTED;
                if (rp_true(q, "exclude")) ru->flags |= RS_F_EXCLUDE;
            } else if (q->t != RP_TRUE) continue;
            c.nrules++;
        }
    for (const rp_node *q = files->kid; q && !r; q = q->next) {
        if (q->key) c.sealed[c.nsealed++] = q->key;
        r = rs_check_entry(&c, q, v2);
#ifdef RS_TRACE
        if (r) printf("rs: entrada %s = %d\n", q->key ? q->key : "?", r);
#endif
    }
    if (r) goto fim;
    rs_sort(c.sealed, c.nsealed);
    rs_scan(&c, "", 0);
    r = c.err;
fim:
    free(c.rules);
    free((void *)c.sealed);
    rp_free(pl);
    return r;
}

/* kSecCSStrictValidate: na raiz de um .app só pode haver Contents (senão errSecCSUnsealedAppRoot, -67014) */
static int rs_strict_root(const char *base, const rs_io *io) {
    u64 l = strlen(base);
    if (l < 9 || strcmp(base + l - 9, "/Contents")) return 0;
    char raiz[1200];
    if (l - 9 + 1 > sizeof raiz) return 0;
    memcpy(raiz, base, l - 9);
    raiz[l - 9] = 0;
    char *names = 0;
    int nn = io->list(io->u, raiz, &names), r = 0;
    const char *nm = names;
    for (int i = 0; i < nn; i++, nm += strlen(nm) + 1) if (strcmp(nm, "Contents")) r = -67014;
    free(names);
    return r;
}

/* ================================================================ SecTaskGetCodeSignStatus
 * O status que o kernel do macOS dá ao processo (csops CS_OPS_STATUS), montado a partir da assinatura do executável:
 * CS_SIGNED, CS_VALID (as páginas e os slots batem), os flags do CodeDirectory que o kernel repassa (hard, kill,
 * restrict, library-validation, runtime, linker-signed), CS_GET_TASK_ALLOW pelo entitlement e, com o runtime
 * endurecido, hard + kill + enforcement + forced-lv, como medido no macOS 26. Não entram os bits que dependem da
 * política do kernel (CS_DYLD_PLATFORM, o CS_KILL que o arm64 põe em todo processo, CS_DEBUGGED, CS_PLATFORM_*). */
#define RS_CS_VALID 0x1u
#define RS_CS_GET_TASK_ALLOW 0x4u
#define RS_CS_FORCED_LV 0x10u
#define RS_CS_HARD 0x100u
#define RS_CS_KILL 0x200u
#define RS_CS_RESTRICT 0x800u
#define RS_CS_ENFORCEMENT 0x1000u
#define RS_CS_REQUIRE_LV 0x2000u
#define RS_CS_RUNTIME 0x10000u
#define RS_CS_LINKER_SIGNED 0x20000u
#define RS_CS_SIGNED 0x20000000u
/* os bits que rs_task_status decide (para comparar com o macOS) */
#define RS_CS_MASK (RS_CS_VALID | RS_CS_GET_TASK_ALLOW | RS_CS_FORCED_LV | RS_CS_HARD | RS_CS_RESTRICT | RS_CS_ENFORCEMENT | \
                    RS_CS_REQUIRE_LV | RS_CS_RUNTIME | RS_CS_LINKER_SIGNED | RS_CS_SIGNED)
static u32 rs_task_status(const sc_info *o, int valid) {
    u32 f = o->flags & (RS_CS_HARD | RS_CS_KILL | RS_CS_RESTRICT | RS_CS_REQUIRE_LV | RS_CS_RUNTIME | RS_CS_LINKER_SIGNED);
    f |= RS_CS_SIGNED;
    if (valid) f |= RS_CS_VALID;
    if (f & RS_CS_RUNTIME) f |= RS_CS_HARD | RS_CS_KILL | RS_CS_ENFORCEMENT | RS_CS_FORCED_LV;
    if (o->ents && o->entslen > 8) {
        rp_node *e = rp_parse(o->ents + 8, o->entslen - 8);
        if (rp_true(e, "com.apple.security.get-task-allow")) f |= RS_CS_GET_TASK_ALLOW;
        rp_free(e);
    }
    return f;
}
