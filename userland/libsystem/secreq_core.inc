/* mOS — linguagem de requisitos de assinatura de código (Code Signing Requirement Language), sem dependências além
 * do sha1 de kernel/net/crypto.c. Incluído por security.c (libSystem) e por tools/secreqtest.c (teste de host contra o
 * csreq e o codesign do macOS).
 *
 * Três partes, todas com o comportamento medido no csreq/codesign do macOS:
 *   sr_compile    texto -> blob compilado (0xfade0c00, ou o conjunto 0xfade0c01 com "designated => ..."), os mesmos
 *                 bytes que o `csreq -b`;
 *   sr_decompile  blob -> texto, com as aspas, os parênteses e os comentários do `csreq -t`;
 *   sr_eval       blob + contexto (identificador, cdhashes, plataforma, a cadeia já conferida do CMS, Info.plist,
 *                 entitlements) -> satisfeito ou não, como o `codesign -v -R=...`.
 *
 * Formato do blob (big-endian): { magic 0xfade0c00, comprimento, tipo 1 = expressão } e a expressão em prefixo:
 * cada nó é um u32 de opcode seguido dos operandos; um dado é { comprimento, bytes, zeros até alinhar em 4 }.
 * Os certificados são contados a partir da folha (0, 1, 2...) ou da âncora (-1 = raiz, -2...).
 *
 * O que a avaliação não faz: datas (`timestamp.`, `<data>`), `notarized` (não há tíquete), `legacy`, as âncoras e
 * códigos nomeados; esses dão "não satisfeito". */

enum {
    SR_FALSE = 0, SR_TRUE = 1, SR_IDENT = 2, SR_APPLE_ANCHOR = 3, SR_ANCHOR_HASH = 4, SR_INFO_KV = 5, SR_AND = 6,
    SR_OR = 7, SR_CDHASH = 8, SR_NOT = 9, SR_INFO_FIELD = 10, SR_CERT_FIELD = 11, SR_TRUSTED_CERT = 12,
    SR_TRUSTED_CERTS = 13, SR_CERT_GENERIC = 14, SR_APPLE_GENERIC = 15, SR_ENTITLEMENT = 16, SR_CERT_POLICY = 17,
    SR_NAMED_ANCHOR = 18, SR_NAMED_CODE = 19, SR_PLATFORM = 20, SR_NOTARIZED = 21, SR_CERT_DATE = 22, SR_LEGACY = 23,
};
enum {
    SR_M_EXISTS = 0, SR_M_EQUAL, SR_M_CONTAINS, SR_M_BEGINS, SR_M_ENDS, SR_M_LT, SR_M_GT, SR_M_LE, SR_M_GE,
    SR_M_ON, SR_M_BEFORE, SR_M_AFTER, SR_M_ONBEFORE, SR_M_ONAFTER, SR_M_ABSENT,
};
#define SR_MAGIC_REQ 0xfade0c00u
#define SR_MAGIC_SET 0xfade0c01u
#define SR_MAX 4096

static u32 sr_be32(const u8 *p) { return ((u32)p[0] << 24) | ((u32)p[1] << 16) | ((u32)p[2] << 8) | p[3]; }
static void sr_wbe32(u8 *p, u32 v) { p[0] = (u8)(v >> 24); p[1] = (u8)(v >> 16); p[2] = (u8)(v >> 8); p[3] = (u8)v; }
static int sr_isdigit(int c) { return c >= '0' && c <= '9'; }
static int sr_isalpha(int c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }
static int sr_isalnum(int c) { return sr_isdigit(c) || sr_isalpha(c); }
static int sr_hexv(int c) { return sr_isdigit(c) ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }
static u32 sr_strlen(const char *s) { u32 n = 0; while (s[n]) n++; return n; }

/* =================================================================== compilador */
enum { ST_EOF, ST_WORD, ST_STR, ST_HASH, ST_HEX, ST_INT, ST_SYM };
typedef struct {
    const char *s, *end;            /* texto */
    int tk;                         /* token atual */
    const char *tp; u32 tn;         /* texto do token (sem aspas) */
    char sym[3];                    /* símbolo: ( ) [ ] ! = ~ < > <= >= => * - */
    u8 str[1024]; u32 strn;         /* string já sem escapes / bytes do hash ou do 0x */
    u8 *out; u32 n, cap;
    const char *err;
} sr_comp;

static void sr_fail(sr_comp *c, const char *e) { if (!c->err) c->err = e; }

static void sr_lex(sr_comp *c) {
    const char *p = c->s;
    for (;;) {
        while (p < c->end && (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r')) p++;
        if (p + 1 < c->end && p[0] == '/' && p[1] == '*') {
            p += 2;
            while (p + 1 < c->end && !(p[0] == '*' && p[1] == '/')) p++;
            p = p + 1 < c->end ? p + 2 : c->end;
            continue;
        }
        if ((p + 1 < c->end && p[0] == '/' && p[1] == '/') || (p < c->end && *p == '#')) {
            while (p < c->end && *p != '\n') p++;
            continue;
        }
        break;
    }
    c->tp = p;
    c->tn = 0;
    if (p >= c->end) { c->tk = ST_EOF; c->s = p; return; }
    char ch = *p;
    if (ch == 'H' && p + 1 < c->end && p[1] == '"') {             /* H"hex" */
        p += 2;
        c->strn = 0;
        while (p < c->end && *p != '"') {
            int a = sr_hexv(*p), b = p + 1 < c->end ? sr_hexv(p[1]) : -1;
            if (a < 0 || b < 0 || c->strn >= sizeof c->str) { sr_fail(c, "hash inválido"); c->tk = ST_EOF; return; }
            c->str[c->strn++] = (u8)(a * 16 + b);
            p += 2;
        }
        if (p >= c->end) { sr_fail(c, "hash sem fim"); c->tk = ST_EOF; return; }
        c->tk = ST_HASH;
        c->s = p + 1;
        return;
    }
    if (ch == '0' && p + 1 < c->end && (p[1] == 'x' || p[1] == 'X')) {   /* 0xhex: dado binário */
        p += 2;
        c->strn = 0;
        while (p + 1 < c->end && sr_hexv(p[0]) >= 0 && sr_hexv(p[1]) >= 0 && c->strn < sizeof c->str) {
            c->str[c->strn++] = (u8)(sr_hexv(p[0]) * 16 + sr_hexv(p[1]));
            p += 2;
        }
        c->tk = ST_HEX;
        c->s = p;
        return;
    }
    if (sr_isalpha(ch)) {
        while (p < c->end && (sr_isalnum(*p) || *p == '.')) p++;
        c->tk = ST_WORD;
        c->tn = (u32)(p - c->tp);
        c->s = p;
        if (p < c->end && (*p == '_' || *p == '-' || *p == '@' || (unsigned char)*p >= 0x80)) sr_fail(c, "caractere inesperado");
        return;
    }
    if (sr_isdigit(ch)) {
        while (p < c->end && sr_isdigit(*p)) p++;
        c->tk = ST_INT;
        c->tn = (u32)(p - c->tp);
        c->s = p;
        if (p < c->end && (sr_isalpha(*p) || *p == '.')) sr_fail(c, "número inválido");
        return;
    }
    if (ch == '"') {
        p++;
        c->strn = 0;
        while (p < c->end && *p != '"') {
            if (*p == '\\') {
                if (p + 1 >= c->end || (p[1] != '"' && p[1] != '\\')) { sr_fail(c, "escape inválido"); c->tk = ST_EOF; return; }
                p++;
            }
            if (c->strn >= sizeof c->str) { sr_fail(c, "string longa demais"); c->tk = ST_EOF; return; }
            c->str[c->strn++] = (u8)*p++;
        }
        if (p >= c->end) { sr_fail(c, "string sem fim"); c->tk = ST_EOF; return; }
        c->tk = ST_STR;
        c->s = p + 1;
        return;
    }
    c->tk = ST_SYM;
    c->sym[0] = ch; c->sym[1] = 0; c->sym[2] = 0;
    c->s = p + 1;
    if ((ch == '<' || ch == '>') && p + 1 < c->end && p[1] == '=') { c->sym[1] = '='; c->s = p + 2; }
    else if (ch == '=' && p + 1 < c->end && p[1] == '>') { c->sym[1] = '>'; c->s = p + 2; }
    else if (!(ch == '(' || ch == ')' || ch == '[' || ch == ']' || ch == '!' || ch == '=' || ch == '~' || ch == '<' ||
               ch == '>' || ch == '*' || ch == '-')) sr_fail(c, "caractere inesperado");
}

static int sr_is(const sr_comp *c, const char *w) {
    u32 n = sr_strlen(w);
    return c->tk == ST_WORD && c->tn == n && !memcmp(c->tp, w, n);
}
static int sr_sym(const sr_comp *c, const char *s) {
    return c->tk == ST_SYM && c->sym[0] == s[0] && c->sym[1] == s[1];
}
static void sr_put(sr_comp *c, u32 v) {
    if (c->n + 4 > c->cap) { sr_fail(c, "requisito longo demais"); return; }
    sr_wbe32(c->out + c->n, v);
    c->n += 4;
}
static void sr_putdata(sr_comp *c, const u8 *p, u32 n) {
    u32 pad = (4 - (n & 3)) & 3;
    if (c->n + 4 + n + pad > c->cap) { sr_fail(c, "requisito longo demais"); return; }
    sr_wbe32(c->out + c->n, n);
    memcpy(c->out + c->n + 4, p, n);
    memset(c->out + c->n + 4 + n, 0, pad);
    c->n += 4 + n + pad;
}
/* insere um opcode em `at` (os operandos já escritos ficam depois dele) */
static void sr_insert(sr_comp *c, u32 at, u32 op) {
    if (c->n + 4 > c->cap) { sr_fail(c, "requisito longo demais"); return; }
    memmove(c->out + at + 4, c->out + at, c->n - at);
    sr_wbe32(c->out + at, op);
    c->n += 4;
}

static const char *const sr_keywords[] = {
    "guest", "host", "designated", "library", "plugin", "or", "and", "always", "true", "never", "false",
    "identifier", "cdhash", "platform", "notarized", "legacy", "anchor", "apple", "generic", "certificate", "cert",
    "trusted", "info", "entitlement", "exists", "absent", "leaf", "root", "timestamp", 0,
};
static int sr_is_keyword(const u8 *p, u32 n) {
    for (int i = 0; sr_keywords[i]; i++)
        if (sr_strlen(sr_keywords[i]) == n && !memcmp(sr_keywords[i], p, n)) return 1;
    return 0;
}

/* valor: "string", palavra (que não é palavra reservada) ou 0xhex */
static int sr_value(sr_comp *c, const u8 **p, u32 *n) {
    if (c->tk == ST_STR || c->tk == ST_HEX) { *p = c->str; *n = c->strn; return 1; }
    if (c->tk == ST_WORD && !sr_is_keyword((const u8 *)c->tp, c->tn)) { *p = (const u8 *)c->tp; *n = c->tn; return 1; }
    sr_fail(c, "valor esperado");
    return 0;
}

static void sr_c_match(sr_comp *c) {
    const u8 *v; u32 n;
    if (sr_is(c, "exists")) { sr_lex(c); sr_put(c, SR_M_EXISTS); return; }
    if (sr_is(c, "absent")) { sr_lex(c); sr_put(c, SR_M_ABSENT); return; }
    u32 op;
    if (sr_sym(c, "=")) {
        sr_lex(c);
        int lead = 0, trail = 0;
        if (sr_sym(c, "*")) { lead = 1; sr_lex(c); }
        if (!sr_value(c, &v, &n)) return;
        u8 tmp[1024];
        memcpy(tmp, v, n);
        sr_lex(c);
        if (sr_sym(c, "*")) { trail = 1; sr_lex(c); }
        op = lead && trail ? SR_M_CONTAINS : lead ? SR_M_ENDS : trail ? SR_M_BEGINS : SR_M_EQUAL;
        sr_put(c, op);
        sr_putdata(c, tmp, n);
        return;
    }
    if (sr_sym(c, "~")) op = SR_M_CONTAINS;
    else if (sr_sym(c, "<")) op = SR_M_LT;
    else if (sr_sym(c, ">")) op = SR_M_GT;
    else if (sr_sym(c, "<=")) op = SR_M_LE;
    else if (sr_sym(c, ">=")) op = SR_M_GE;
    else { sr_put(c, SR_M_EXISTS); return; }      /* sem operador = exists */
    sr_lex(c);
    if (!sr_value(c, &v, &n)) return;
    sr_put(c, op);
    sr_putdata(c, v, n);
    sr_lex(c);
}

/* [chave] de info/entitlement: palavra ou string */
static int sr_c_key(sr_comp *c, u8 *key, u32 *kn) {
    if (!sr_sym(c, "[")) { sr_fail(c, "'[' esperado"); return 0; }
    sr_lex(c);
    if (c->tk == ST_STR) { memcpy(key, c->str, c->strn); *kn = c->strn; }
    else if (c->tk == ST_WORD) { memcpy(key, c->tp, c->tn); *kn = c->tn; }
    else { sr_fail(c, "chave esperada"); return 0; }
    sr_lex(c);
    if (!sr_sym(c, "]")) { sr_fail(c, "']' esperado"); return 0; }
    sr_lex(c);
    return 1;
}

/* OID em texto ("1.2.840...") -> DER (sem tag nem comprimento) */
static u32 sr_oid_der(const u8 *p, u32 n, u8 *out, u32 cap) {
    u64 arcs[64];
    u32 na = 0, i = 0;
    while (i < n) {
        if (!sr_isdigit(p[i]) || na >= 64) return 0;
        u64 v = 0;
        while (i < n && sr_isdigit(p[i])) v = v * 10 + (u64)(p[i++] - '0');
        arcs[na++] = v;
        if (i < n) { if (p[i] != '.') return 0; i++; if (i == n) return 0; }
    }
    if (na < 2 || arcs[0] > 2) return 0;
    u32 k = 0;
    for (u32 a = 1; a < na; a++) {
        u64 v = a == 1 ? arcs[0] * 40 + arcs[1] : arcs[a];
        u8 tmp[10];
        int t = 0;
        do { tmp[t++] = (u8)(v & 0x7f); v >>= 7; } while (v);
        if (k + (u32)t > cap) return 0;
        while (t--) out[k++] = (u8)(tmp[t] | (t ? 0x80 : 0));   /* a == 1: os dois primeiros arcos juntos */
    }
    return k;
}

/* certificate <slot> trusted | [=] H"..." | [campo] match */
static void sr_c_cert(sr_comp *c, int slot) {
    if (sr_is(c, "trusted")) { sr_lex(c); sr_put(c, SR_TRUSTED_CERT); sr_put(c, (u32)slot); return; }
    if (sr_sym(c, "=")) sr_lex(c);
    if (c->tk == ST_HASH) {
        if (c->strn != 20) { sr_fail(c, "invalid hash length"); return; }
        sr_put(c, SR_ANCHOR_HASH); sr_put(c, (u32)slot); sr_putdata(c, c->str, 20);
        sr_lex(c);
        return;
    }
    if (!sr_sym(c, "[")) { sr_fail(c, "certificado: 'trusted', hash ou '[' esperado"); return; }
    sr_lex(c);
    u8 key[1024]; u32 kn;
    if (c->tk == ST_STR) { memcpy(key, c->str, c->strn); kn = c->strn; }
    else if (c->tk == ST_WORD) { memcpy(key, c->tp, c->tn); kn = c->tn; }
    else { sr_fail(c, "campo do certificado esperado"); return; }
    sr_lex(c);
    if (!sr_sym(c, "]")) { sr_fail(c, "']' esperado"); return; }
    sr_lex(c);
    u8 oid[256]; u32 on;
    if (kn > 8 && !memcmp(key, "subject.", 8)) {
        sr_put(c, SR_CERT_FIELD); sr_put(c, (u32)slot); sr_putdata(c, key, kn);
    } else if (kn > 6 && !memcmp(key, "field.", 6) && (on = sr_oid_der(key + 6, kn - 6, oid, sizeof oid))) {
        sr_put(c, SR_CERT_GENERIC); sr_put(c, (u32)slot); sr_putdata(c, oid, on);
    } else if (kn > 7 && !memcmp(key, "policy.", 7) && (on = sr_oid_der(key + 7, kn - 7, oid, sizeof oid))) {
        sr_put(c, SR_CERT_POLICY); sr_put(c, (u32)slot); sr_putdata(c, oid, on);
    } else if (kn > 10 && !memcmp(key, "timestamp.", 10) && (on = sr_oid_der(key + 10, kn - 10, oid, sizeof oid))) {
        sr_put(c, SR_CERT_DATE); sr_put(c, (u32)slot); sr_putdata(c, oid, on);
    } else { sr_fail(c, "unrecognized certificate field"); return; }
    sr_c_match(c);
}

static void sr_c_expr(sr_comp *c);

static void sr_c_prim(sr_comp *c) {
    if (c->err) return;
    if (sr_sym(c, "!")) { sr_lex(c); sr_put(c, SR_NOT); sr_c_prim(c); return; }
    if (sr_sym(c, "(")) {
        sr_lex(c);
        sr_c_expr(c);
        if (!sr_sym(c, ")")) { sr_fail(c, "')' esperado"); return; }
        sr_lex(c);
        return;
    }
    if (sr_is(c, "always") || sr_is(c, "true")) { sr_lex(c); sr_put(c, SR_TRUE); return; }
    if (sr_is(c, "never") || sr_is(c, "false")) { sr_lex(c); sr_put(c, SR_FALSE); return; }
    if (sr_is(c, "notarized")) { sr_lex(c); sr_put(c, SR_NOTARIZED); return; }
    if (sr_is(c, "legacy")) { sr_lex(c); sr_put(c, SR_LEGACY); return; }
    if (sr_is(c, "identifier")) {
        sr_lex(c);
        if (sr_sym(c, "=")) sr_lex(c);
        const u8 *v; u32 n;
        if (!sr_value(c, &v, &n)) return;
        sr_put(c, SR_IDENT); sr_putdata(c, v, n);
        sr_lex(c);
        return;
    }
    if (sr_is(c, "cdhash")) {
        sr_lex(c);
        if (sr_sym(c, "=")) sr_lex(c);
        if (c->tk != ST_HASH) { sr_fail(c, "hash esperado"); return; }
        if (c->strn != 20) { sr_fail(c, "invalid hash length"); return; }
        sr_put(c, SR_CDHASH); sr_putdata(c, c->str, 20);
        sr_lex(c);
        return;
    }
    if (sr_is(c, "platform")) {
        sr_lex(c);
        if (sr_sym(c, "=")) sr_lex(c);
        if (c->tk != ST_INT) { sr_fail(c, "expecting INTEGER"); return; }
        u32 v = 0;
        for (u32 i = 0; i < c->tn; i++) v = v * 10 + (u32)(c->tp[i] - '0');
        sr_put(c, SR_PLATFORM); sr_put(c, v);
        sr_lex(c);
        return;
    }
    if (sr_is(c, "info") || sr_is(c, "entitlement")) {
        u32 op = sr_is(c, "info") ? SR_INFO_FIELD : SR_ENTITLEMENT;
        sr_lex(c);
        u8 key[1024]; u32 kn;
        if (!sr_c_key(c, key, &kn)) return;
        sr_put(c, op); sr_putdata(c, key, kn);
        sr_c_match(c);
        return;
    }
    if (sr_is(c, "anchor")) {
        sr_lex(c);
        if (sr_is(c, "apple")) {
            sr_lex(c);
            if (sr_is(c, "generic")) { sr_lex(c); sr_put(c, SR_APPLE_GENERIC); }
            else sr_put(c, SR_APPLE_ANCHOR);
            return;
        }
        if (sr_is(c, "trusted")) { sr_lex(c); sr_put(c, SR_TRUSTED_CERTS); return; }
        sr_c_cert(c, -1);
        return;
    }
    if (sr_is(c, "certificate") || sr_is(c, "cert")) {
        sr_lex(c);
        int slot;
        if (sr_is(c, "leaf")) slot = 0;
        else if (sr_is(c, "root")) slot = -1;
        else {
            int neg = 0;
            if (sr_sym(c, "-")) { neg = 1; sr_lex(c); }
            if (c->tk != ST_INT) { sr_fail(c, "certificado: posição esperada"); return; }
            u32 v = 0;
            for (u32 i = 0; i < c->tn; i++) v = v * 10 + (u32)(c->tp[i] - '0');
            slot = neg ? -(int)v : (int)v;
        }
        sr_lex(c);
        sr_c_cert(c, slot);
        return;
    }
    sr_fail(c, c->tk == ST_EOF ? "unexpected end of file" : "unexpected token");
}

static void sr_c_and(sr_comp *c) {
    u32 at = c->n;
    sr_c_prim(c);
    while (!c->err && sr_is(c, "and")) { sr_lex(c); sr_insert(c, at, SR_AND); sr_c_prim(c); }
}
static void sr_c_expr(sr_comp *c) {
    u32 at = c->n;
    sr_c_and(c);
    while (!c->err && sr_is(c, "or")) { sr_lex(c); sr_insert(c, at, SR_OR); sr_c_and(c); }
}

static int sr_type_of(const sr_comp *c) {
    static const char *const t[] = {"host", "guest", "designated", "library", "plugin"};
    for (int i = 0; i < 5; i++) if (sr_is(c, t[i])) return i + 1;
    return 0;
}

/* um requisito (sem o "tipo =>") em out: { magic, comprimento, 1, expressão } */
static void sr_c_req(sr_comp *c) {
    u32 at = c->n;
    sr_put(c, SR_MAGIC_REQ); sr_put(c, 0); sr_put(c, 1);
    sr_c_expr(c);
    if (!c->err && c->n >= at + 8) sr_wbe32(c->out + at + 4, c->n - at);
}

/* texto -> blob. Devolve o comprimento (0 = erro; *err recebe a mensagem). Um texto que começa por "tipo =>" vira
 * o conjunto 0xfade0c01, com as entradas em ordem de tipo, como o csreq. */
static u32 sr_compile(const char *text, u32 len, u8 *out, u32 cap, const char **err) {
    sr_comp c;
    memset(&c, 0, sizeof c);
    c.s = text; c.end = text + len; c.out = out; c.cap = cap;
    sr_lex(&c);
    const char *save_s = c.s;
    int t = sr_type_of(&c);
    int is_set = 0;
    if (t) {                                            /* olha adiante: "tipo =>"? */
        sr_comp k = c;
        sr_lex(&k);
        is_set = sr_sym(&k, "=>");
    }
    (void)save_s;
    if (!is_set) {
        sr_c_req(&c);
        if (!c.err && c.tk != ST_EOF) sr_fail(&c, "expecting EOF");
    } else {
        /* cada requisito vai para um rascunho; depois o conjunto é montado em ordem de tipo */
        u8 tmp[SR_MAX];
        u32 offs[6] = {0}, lens[6] = {0};
        int have[6] = {0}, cnt = 0;
        sr_comp k = c;
        k.out = tmp; k.cap = sizeof tmp; k.n = 0;
        while (!k.err && k.tk != ST_EOF) {
            int ty = sr_type_of(&k);
            if (!ty) { sr_fail(&k, "tipo de requisito esperado"); break; }
            sr_lex(&k);
            if (!sr_sym(&k, "=>")) { sr_fail(&k, "'=>' esperado"); break; }
            sr_lex(&k);
            if (have[ty]) { sr_fail(&k, "tipo de requisito repetido"); break; }
            u32 at = k.n;
            sr_c_req(&k);
            have[ty] = 1; offs[ty] = at; lens[ty] = k.n - at; cnt++;
        }
        c.err = k.err;
        if (!c.err) {
            u32 hdr = 12 + 8 * (u32)cnt, total = hdr;
            for (int i = 1; i <= 5; i++) total += lens[i];
            if (total > cap) sr_fail(&c, "requisito longo demais");
            else {
                sr_wbe32(out, SR_MAGIC_SET); sr_wbe32(out + 4, total); sr_wbe32(out + 8, (u32)cnt);
                u32 pos = hdr, e = 0;
                for (int i = 1; i <= 5; i++) {
                    if (!have[i]) continue;
                    sr_wbe32(out + 12 + e * 8, (u32)i); sr_wbe32(out + 16 + e * 8, pos);
                    memcpy(out + pos, tmp + offs[i], lens[i]);
                    pos += lens[i]; e++;
                }
                c.n = total;
            }
        }
    }
    if (err) *err = c.err;
    return c.err ? 0 : c.n;
}

/* =================================================================== leitor do blob */
typedef struct { const u8 *p, *end; int bad; } sr_rd;
static u32 sr_get(sr_rd *r) {
    if (r->bad || r->end - r->p < 4) { r->bad = 1; return 0; }
    u32 v = sr_be32(r->p);
    r->p += 4;
    return v;
}
static const u8 *sr_getdata(sr_rd *r, u32 *n) {
    u32 l = sr_get(r);
    u32 pad = (4 - (l & 3)) & 3;
    if (r->bad || (u64)(r->end - r->p) < (u64)l) { r->bad = 1; *n = 0; return 0; }
    const u8 *d = r->p;
    r->p += l;
    r->p = (u64)(r->end - r->p) >= pad ? r->p + pad : r->end;
    *n = l;
    return d;
}

/* =================================================================== descompilador */
typedef struct { char *o; u32 n, cap; int bad; } sr_out;
static void sr_s(sr_out *w, const char *s) {
    for (; *s; s++) { if (w->n + 1 < w->cap) w->o[w->n++] = *s; else w->bad = 1; }
    if (w->cap) w->o[w->n < w->cap ? w->n : w->cap - 1] = 0;
}
static void sr_ch(sr_out *w, char c) { char b[2] = {c, 0}; sr_s(w, b); }
static void sr_int(sr_out *w, int v) {
    char b[16]; int k = 0;
    u32 u = v < 0 ? (u32)(-(long long)v) : (u32)v;
    do { b[k++] = (char)('0' + u % 10); u /= 10; } while (u);
    if (v < 0) sr_ch(w, '-');
    while (k--) sr_ch(w, b[k]);
}
static void sr_hex(sr_out *w, const u8 *p, u32 n) {
    static const char h[] = "0123456789abcdef";
    for (u32 i = 0; i < n; i++) { sr_ch(w, h[p[i] >> 4]); sr_ch(w, h[p[i] & 15]); }
}
static int sr_isgraph(u8 c) { return c > 0x20 && c < 0x7f; }
static int sr_isspace(u8 c) { return c == ' ' || (c >= 9 && c <= 13); }
/* dado como o csreq mostra: palavra simples (alfanumérica, com '.' se dot, sem começar por dígito, sem ser palavra
 * reservada), "string" com escapes, ou 0xhex */
static void sr_data(sr_out *w, const u8 *p, u32 n, int dot) {
    int mode = 0;                                     /* 0 simples, 1 imprimível, 2 binário */
    for (u32 i = 0; i < n; i++) {
        if (sr_isalnum(p[i]) || (p[i] == '.' && dot)) { if (i == 0 && sr_isdigit(p[i])) mode = mode < 1 ? 1 : mode; }
        else if (sr_isgraph(p[i]) || sr_isspace(p[i])) { if (mode == 0) mode = 1; }
        else { mode = 2; break; }
    }
    if (n == 0) mode = 1;
    if (mode == 0 && sr_is_keyword(p, n)) mode = 1;
    if (mode == 0) { for (u32 i = 0; i < n; i++) sr_ch(w, (char)p[i]); return; }
    if (mode == 1) {
        sr_ch(w, '"');
        for (u32 i = 0; i < n; i++) { if (p[i] == '"' || p[i] == '\\') sr_ch(w, '\\'); sr_ch(w, (char)p[i]); }
        sr_ch(w, '"');
        return;
    }
    sr_s(w, "0x");
    sr_hex(w, p, n);
}
static void sr_oid_text(sr_out *w, const u8 *p, u32 n) {
    u64 v = 0;
    int first = 1;
    for (u32 i = 0; i < n; i++) {
        v = (v << 7) | (p[i] & 0x7f);
        if (p[i] & 0x80) continue;
        if (first) {
            u32 a = v < 40 ? 0 : v < 80 ? 1 : 2;
            sr_int(w, (int)a); sr_ch(w, '.');
            v -= (u64)a * 40;
            first = 0;
        } else sr_ch(w, '.');
        char b[24]; int k = 0;
        do { b[k++] = (char)('0' + v % 10); v /= 10; } while (v);
        while (k--) sr_ch(w, b[k]);
        v = 0;
    }
}
static void sr_slot(sr_out *w, int s) {
    if (s == 0) sr_s(w, "leaf");
    else if (s == -1) sr_s(w, "root");
    else sr_int(w, s);
}
static void sr_d_match(sr_out *w, sr_rd *r) {
    u32 op = sr_get(r), n;
    const u8 *v;
    switch (op) {
    case SR_M_EXISTS: sr_s(w, " /* exists */"); return;
    case SR_M_ABSENT: sr_s(w, " absent "); return;
    case SR_M_EQUAL: sr_s(w, " = "); break;
    case SR_M_CONTAINS: sr_s(w, " ~ "); break;
    case SR_M_BEGINS: sr_s(w, " = "); break;
    case SR_M_ENDS: sr_s(w, " = *"); break;
    case SR_M_LT: sr_s(w, " < "); break;
    case SR_M_GT: sr_s(w, " > "); break;
    case SR_M_LE: sr_s(w, " <= "); break;
    case SR_M_GE: sr_s(w, " >= "); break;
    default: r->bad = 1; return;                     /* datas: não suportadas */
    }
    v = sr_getdata(r, &n);
    if (r->bad) return;
    sr_data(w, v, n, 0);
    if (op == SR_M_BEGINS) sr_ch(w, '*');
}

/* nível: 0 primário (debaixo de "!"), 1 "and", 2 "or", 3 topo */
static void sr_d_expr(sr_out *w, sr_rd *r, int lvl, int depth) {
    if (depth > 64) { r->bad = 1; return; }
    u32 op = sr_get(r) & 0x00ffffffu, n;
    const u8 *d;
    if (r->bad) return;
    switch (op) {
    case SR_FALSE: sr_s(w, "never"); return;
    case SR_TRUE: sr_s(w, "always"); return;
    case SR_IDENT: d = sr_getdata(r, &n); sr_s(w, "identifier "); sr_data(w, d, n, 0); return;
    case SR_APPLE_ANCHOR: sr_s(w, "anchor apple"); return;
    case SR_APPLE_GENERIC: sr_s(w, "anchor apple generic"); return;
    case SR_TRUSTED_CERTS: sr_s(w, "anchor trusted"); return;
    case SR_NOTARIZED: sr_s(w, "notarized"); return;
    case SR_LEGACY: sr_s(w, "legacy"); return;
    case SR_ANCHOR_HASH: {
        int s = (int)sr_get(r);
        d = sr_getdata(r, &n);
        sr_s(w, "certificate "); sr_slot(w, s); sr_s(w, " = H\""); if (d) sr_hex(w, d, n); sr_ch(w, '"');
        return;
    }
    case SR_TRUSTED_CERT: { int s = (int)sr_get(r); sr_s(w, "certificate "); sr_slot(w, s); sr_s(w, "trusted"); return; }
    case SR_CDHASH: d = sr_getdata(r, &n); sr_s(w, "cdhash H\""); if (d) sr_hex(w, d, n); sr_ch(w, '"'); return;
    case SR_PLATFORM: sr_s(w, "platform = "); sr_int(w, (int)sr_get(r)); return;
    case SR_INFO_KV:
        d = sr_getdata(r, &n); sr_s(w, "info["); sr_data(w, d, n, 1); sr_s(w, "] = ");
        d = sr_getdata(r, &n); sr_data(w, d, n, 0);
        return;
    case SR_INFO_FIELD: case SR_ENTITLEMENT:
        d = sr_getdata(r, &n);
        sr_s(w, op == SR_INFO_FIELD ? "info[" : "entitlement[");
        sr_data(w, d, n, 1);
        sr_ch(w, ']');
        sr_d_match(w, r);
        return;
    case SR_CERT_FIELD: case SR_CERT_GENERIC: case SR_CERT_POLICY: case SR_CERT_DATE: {
        int s = (int)sr_get(r);
        d = sr_getdata(r, &n);
        sr_s(w, "certificate "); sr_slot(w, s); sr_ch(w, '[');
        if (op == SR_CERT_FIELD) sr_data(w, d, n, 1);
        else {
            sr_s(w, op == SR_CERT_GENERIC ? "field." : op == SR_CERT_POLICY ? "policy." : "timestamp.");
            if (d) sr_oid_text(w, d, n);
        }
        sr_ch(w, ']');
        sr_d_match(w, r);
        return;
    }
    case SR_NAMED_ANCHOR: d = sr_getdata(r, &n); sr_s(w, "anchor apple "); sr_data(w, d, n, 0); return;
    case SR_NAMED_CODE: d = sr_getdata(r, &n); sr_ch(w, '('); sr_data(w, d, n, 0); sr_ch(w, ')'); return;
    case SR_NOT:
        sr_s(w, "! ");
        sr_d_expr(w, r, 0, depth + 1);
        return;
    case SR_AND: case SR_OR: {
        int me = op == SR_AND ? 1 : 2;
        if (me > lvl) sr_ch(w, '(');
        sr_d_expr(w, r, me, depth + 1);
        sr_s(w, op == SR_AND ? " and " : " or ");
        sr_d_expr(w, r, me, depth + 1);
        if (me > lvl) sr_ch(w, ')');
        return;
    }
    }
    r->bad = 1;
}

/* um requisito 0xfade0c00 -> texto; 0 = blob ruim */
static int sr_decompile_req(const u8 *b, u32 n, sr_out *w) {
    if (n < 12 || sr_be32(b) != SR_MAGIC_REQ || sr_be32(b + 4) > n || sr_be32(b + 4) < 12 || sr_be32(b + 8) != 1) return 0;
    sr_rd r = {b + 12, b + sr_be32(b + 4), 0};
    sr_d_expr(w, &r, 3, 0);
    return !r.bad && !w->bad;
}

/* blob (requisito ou conjunto) -> texto em out; devolve o comprimento (0 = blob ruim). O conjunto sai uma linha por
 * tipo, "tipo => requisito", na ordem do blob. */
static u32 sr_decompile(const u8 *b, u32 n, char *out, u32 cap) {
    sr_out w = {out, 0, cap, 0};
    if (cap) out[0] = 0;
    if (n >= 12 && sr_be32(b) == SR_MAGIC_SET) {
        u32 len = sr_be32(b + 4), cnt = sr_be32(b + 8);
        if (len > n || 12 + (u64)cnt * 8 > len) return 0;
        static const char *const tn[] = {0, "host", "guest", "designated", "library", "plugin"};
        for (u32 i = 0; i < cnt; i++) {
            u32 ty = sr_be32(b + 12 + i * 8), off = sr_be32(b + 16 + i * 8);
            if (off + 8 > len) return 0;
            if (ty >= 1 && ty <= 5) sr_s(&w, tn[ty]);
            else { sr_s(&w, "/*"); sr_int(&w, (int)ty); sr_s(&w, "*/"); }
            sr_s(&w, " => ");
            if (!sr_decompile_req(b + off, len - off, &w)) return 0;
            sr_ch(&w, '\n');
        }
        return w.bad ? 0 : w.n;
    }
    if (!sr_decompile_req(b, n, &w)) return 0;
    return w.n;
}

/* o requisito de tipo `type` (3 = designated) dentro de um conjunto; 0 se não há */
static const u8 *sr_set_find(const u8 *b, u32 n, u32 type, u32 *rn) {
    if (n < 12 || sr_be32(b) != SR_MAGIC_SET) return 0;
    u32 len = sr_be32(b + 4), cnt = sr_be32(b + 8);
    if (len > n || 12 + (u64)cnt * 8 > len) return 0;
    for (u32 i = 0; i < cnt; i++) {
        u32 off = sr_be32(b + 16 + i * 8);
        if (sr_be32(b + 12 + i * 8) != type || off + 12 > len) continue;
        u32 l = sr_be32(b + off + 4);
        if (sr_be32(b + off) != SR_MAGIC_REQ || l > len - off) return 0;
        *rn = l;
        return b + off;
    }
    return 0;
}

/* =================================================================== avaliação */
typedef struct { u32 op; const u8 *v; u32 vn; } sr_match;

typedef struct {
    const char *ident;
    const u8 *cdhashes; u32 ncdhash;           /* 20 bytes cada; o primeiro é o do CodeDirectory mais forte */
    u32 platform;                              /* campo platform do CodeDirectory */
    const u8 *const *certs; const u32 *certlens; u32 ncerts;   /* folha .. âncora, cadeia JÁ conferida; 0 = sem */
    /* Info.plist (which 0) e entitlements (which 1): -1 = a chave não existe; senão 1 se algum valor satisfaz
     * sr_match_str(m, ...) (nas listas, qualquer elemento), 0 se nenhum; o chamador trata exists sozinho (= 1) */
    int (*lookup)(void *u, int which, const char *key, const sr_match *m);
    int (*trusted)(void *u, const u8 *der, u32 n);   /* certificado de confiança do sistema (âncora) */
    void *u;
} sr_ctx;

/* comparação como CFStringCompare com kCFCompareNumerically: trechos de dígitos valem como números */
static int sr_cmp_num(const u8 *a, u32 an, const u8 *b, u32 bn) {
    u32 i = 0, j = 0;
    while (i < an && j < bn) {
        if (sr_isdigit(a[i]) && sr_isdigit(b[j])) {
            while (i < an && a[i] == '0') i++;
            while (j < bn && b[j] == '0') j++;
            u32 si = i, sj = j;
            while (i < an && sr_isdigit(a[i])) i++;
            while (j < bn && sr_isdigit(b[j])) j++;
            u32 li = i - si, lj = j - sj;
            if (li != lj) return li < lj ? -1 : 1;
            int c = memcmp(a + si, b + sj, li);
            if (c) return c < 0 ? -1 : 1;
            continue;
        }
        if (a[i] != b[j]) return a[i] < b[j] ? -1 : 1;
        i++; j++;
    }
    return i < an ? 1 : j < bn ? -1 : 0;
}

static int sr_find(const u8 *h, u32 hn, const u8 *nd, u32 nn) {
    if (nn == 0) return 1;
    for (u32 i = 0; i + nn <= hn; i++) if (!memcmp(h + i, nd, nn)) return 1;
    return 0;
}

/* o valor s satisfaz o operador (exists/absent já tratados por quem chama) */
static int sr_match_str(const sr_match *m, const u8 *s, u32 n) {
    switch (m->op) {
    case SR_M_EXISTS: return 1;
    case SR_M_ABSENT: return 0;
    case SR_M_EQUAL: return n == m->vn && !memcmp(s, m->v, n);
    case SR_M_CONTAINS: return sr_find(s, n, m->v, m->vn);
    case SR_M_BEGINS: return n >= m->vn && !memcmp(s, m->v, m->vn);
    case SR_M_ENDS: return n >= m->vn && !memcmp(s + n - m->vn, m->v, m->vn);
    case SR_M_LT: return sr_cmp_num(s, n, m->v, m->vn) < 0;
    case SR_M_GT: return sr_cmp_num(s, n, m->v, m->vn) > 0;
    case SR_M_LE: return sr_cmp_num(s, n, m->v, m->vn) <= 0;
    case SR_M_GE: return sr_cmp_num(s, n, m->v, m->vn) >= 0;
    }
    return 0;                                           /* datas */
}

static int sr_read_match(sr_rd *r, sr_match *m) {
    m->op = sr_get(r);
    m->v = 0; m->vn = 0;
    if (m->op != SR_M_EXISTS && m->op != SR_M_ABSENT) {
        if (m->op >= SR_M_ON && m->op <= SR_M_ONAFTER) { sr_get(r); sr_get(r); return !r->bad; }   /* data: 8 bytes */
        m->v = sr_getdata(r, &m->vn);
    }
    return !r->bad;
}

/* ---- DER mínimo para os campos do certificado */
static const u8 *sr_tlv(const u8 *p, const u8 *end, u8 *tag, u32 *n, const u8 **next) {
    if (end - p < 2) return 0;
    *tag = p[0];
    u32 l = p[1];
    p += 2;
    if (l & 0x80) {
        u32 k = l & 0x7f;
        if (k == 0 || k > 4 || (u32)(end - p) < k) return 0;
        l = 0;
        while (k--) l = (l << 8) | *p++;
    }
    if (l > (u32)(end - p)) return 0;
    *n = l;
    if (next) *next = p + l;
    return p;
}
/* tbsCertificate: devolve o sujeito (conteúdo do Name) e as extensões (conteúdo do SEQUENCE dentro do [3]) */
static int sr_cert_parts(const u8 *der, u32 len, const u8 **subj, u32 *sn, const u8 **ext, u32 *en) {
    u8 t; u32 n;
    const u8 *nx, *end = der + len;
    const u8 *c = sr_tlv(der, end, &t, &n, 0);
    if (!c || t != 0x30) return 0;
    const u8 *tbs = sr_tlv(c, c + n, &t, &n, 0);
    if (!tbs || t != 0x30) return 0;
    const u8 *q = tbs, *tend = tbs + n;
    int idx = 0;
    *subj = 0; *ext = 0; *sn = *en = 0;
    while (q < tend) {
        const u8 *v = sr_tlv(q, tend, &t, &n, &nx);
        if (!v) return 0;
        if (idx == 0 && t == 0xa0) { q = nx; continue; }           /* versão */
        if (idx == 4 && t == 0x30) { *subj = v; *sn = n; }        /* serial, alg, emissor, validade, sujeito */
        if (t == 0xa3) {
            u8 t2; u32 n2;
            const u8 *s = sr_tlv(v, v + n, &t2, &n2, 0);
            if (s && t2 == 0x30) { *ext = s; *en = n2; }
        }
        idx++;
        q = nx;
    }
    return *subj != 0;
}
/* extensão de OID dado: 1 e o valor (conteúdo do OCTET STRING) se existe */
static int sr_cert_ext(const u8 *der, u32 len, const u8 *oid, u32 on, const u8 **val, u32 *vn) {
    const u8 *s, *e; u32 sn, en;
    if (!sr_cert_parts(der, len, &s, &sn, &e, &en) || !e) return 0;
    const u8 *q = e, *end = e + en, *nx;
    u8 t; u32 n;
    while (q < end) {
        const u8 *x = sr_tlv(q, end, &t, &n, &nx);
        if (!x || t != 0x30) return 0;
        const u8 *xe = x + n, *nx2;
        const u8 *o = sr_tlv(x, xe, &t, &n, &nx2);
        if (o && t == 0x06 && n == on && !memcmp(o, oid, on)) {
            const u8 *v = nx2;
            const u8 *w = sr_tlv(v, xe, &t, &n, &nx2);
            if (w && t == 0x01) w = sr_tlv(nx2, xe, &t, &n, &nx2);    /* critical */
            if (w && t == 0x04) { *val = w; *vn = n; return 1; }
            *val = 0; *vn = 0;
            return 1;
        }
        q = nx;
    }
    return 0;
}
static const u8 SR_OID_POLICIES[] = {0x55, 0x1d, 0x20};
static int sr_cert_policy(const u8 *der, u32 len, const u8 *oid, u32 on) {
    const u8 *v; u32 vn;
    if (!sr_cert_ext(der, len, SR_OID_POLICIES, sizeof SR_OID_POLICIES, &v, &vn) || !v) return 0;
    u8 t; u32 n;
    const u8 *seq = sr_tlv(v, v + vn, &t, &n, 0), *nx;
    if (!seq || t != 0x30) return 0;
    const u8 *q = seq, *end = seq + n;
    while (q < end) {
        const u8 *pi = sr_tlv(q, end, &t, &n, &nx);
        if (!pi || t != 0x30) return 0;
        const u8 *o = sr_tlv(pi, pi + n, &t, &n, 0);
        if (o && t == 0x06 && n == on && !memcmp(o, oid, on)) return 1;
        q = nx;
    }
    return 0;
}

/* os atributos do sujeito: nome curto -> OID */
static int sr_subject_oid(const u8 *k, u32 kn, const u8 **oid, u32 *on) {
    static const u8 CN[] = {0x55, 4, 3}, C[] = {0x55, 4, 6}, L[] = {0x55, 4, 7}, ST[] = {0x55, 4, 8},
        STREET[] = {0x55, 4, 9}, O[] = {0x55, 4, 10}, OU[] = {0x55, 4, 11}, D[] = {0x55, 4, 13},
        UID[] = {0x09, 0x92, 0x26, 0x89, 0x93, 0xf2, 0x2c, 0x64, 0x01, 0x01},
        EMAIL[] = {0x2a, 0x86, 0x48, 0x86, 0xf7, 0x0d, 0x01, 0x09, 0x01};
    static const struct { const char *n; const u8 *o; u32 l; } t[] = {
        {"CN", CN, 3}, {"C", C, 3}, {"L", L, 3}, {"ST", ST, 3}, {"STREET", STREET, 3}, {"O", O, 3}, {"OU", OU, 3},
        {"D", D, 3}, {"UID", UID, sizeof UID}, {"email", EMAIL, sizeof EMAIL},
    };
    for (u32 i = 0; i < sizeof t / sizeof t[0]; i++)
        if (sr_strlen(t[i].n) == kn && !memcmp(t[i].n, k, kn)) { *oid = t[i].o; *on = t[i].l; return 1; }
    return 0;
}
/* chama o operador sobre cada valor do atributo; -1 = o atributo não existe */
static int sr_subject_match(const u8 *der, u32 len, const u8 *field, u32 fn, const sr_match *m) {
    const u8 *s, *e, *oid; u32 sn, en, on;
    if (!sr_subject_oid(field, fn, &oid, &on)) return -1;
    if (!sr_cert_parts(der, len, &s, &sn, &e, &en)) return -1;
    const u8 *q = s, *end = s + sn, *nx;
    u8 t; u32 n;
    int found = 0;
    while (q < end) {
        const u8 *set = sr_tlv(q, end, &t, &n, &nx);
        if (!set || t != 0x31) break;
        const u8 *a = set, *aend = set + n, *anx;
        while (a < aend) {
            const u8 *atv = sr_tlv(a, aend, &t, &n, &anx);
            if (!atv || t != 0x30) break;
            const u8 *vn2;
            const u8 *o = sr_tlv(atv, atv + n, &t, &n, &vn2);
            if (o && t == 0x06 && n == on && !memcmp(o, oid, on)) {
                const u8 *v = sr_tlv(vn2, atv + (anx - atv), &t, &n, 0);
                if (v) { found = 1; if (sr_match_str(m, v, n)) return 1; }
            }
            a = anx;
        }
        q = nx;
    }
    return found ? 0 : -1;
}

/* SHA-1 das raízes da Apple (Apple Root CA, G2, G3): o hash do certificado público, não o certificado */
static const u8 SR_APPLE_ROOTS[3][20] = {
    {0x61, 0x1e, 0x5b, 0x66, 0x2c, 0x59, 0x3a, 0x08, 0xff, 0x58, 0xd1, 0x4a, 0xe2, 0x24, 0x52, 0xd1, 0x98, 0xdf, 0x6c, 0x60},
    {0x14, 0x69, 0x89, 0x89, 0xbf, 0xb2, 0x95, 0x09, 0x21, 0xa4, 0x24, 0x52, 0x64, 0x6d, 0x37, 0xb5, 0x0a, 0xf0, 0x17, 0xe2},
    {0xb5, 0x2c, 0xb0, 0x2f, 0xd5, 0x67, 0xe0, 0x35, 0x9f, 0xe8, 0xfa, 0x4d, 0x4c, 0x41, 0x03, 0x79, 0x70, 0xfe, 0x01, 0xb0},
};
static int sr_is_apple_root(const u8 *der, u32 n) {
    u8 h[20];
    sha1(der, n, h);
    for (int i = 0; i < 3; i++) if (!memcmp(h, SR_APPLE_ROOTS[i], 20)) return 1;
    return 0;
}

static int sr_cert_at(const sr_ctx *c, int slot, const u8 **der, u32 *n) {
    if (!c->certs || !c->ncerts) return 0;
    long long i = slot >= 0 ? slot : (long long)c->ncerts + slot;
    if (i < 0 || i >= (long long)c->ncerts) return 0;
    *der = c->certs[i];
    *n = c->certlens[i];
    return 1;
}

static int sr_apple_generic(const sr_ctx *c) {
    const u8 *d; u32 n;
    return sr_cert_at(c, -1, &d, &n) && sr_is_apple_root(d, n);
}
/* "anchor apple": raiz da Apple e o primeiro intermediário é a CA de assinatura de código da própria Apple */
static int sr_apple_signed(const sr_ctx *c) {
    const u8 *d; u32 n;
    if (!sr_apple_generic(c) || !sr_cert_at(c, -2, &d, &n)) return 0;
    static const char cn[] = "Apple Code Signing Certification Authority", o[] = "Apple Inc.";
    sr_match m1 = {SR_M_EQUAL, (const u8 *)cn, sizeof cn - 1}, m2 = {SR_M_EQUAL, (const u8 *)o, sizeof o - 1};
    return sr_subject_match(d, n, (const u8 *)"CN", 2, &m1) == 1 && sr_subject_match(d, n, (const u8 *)"O", 1, &m2) == 1;
}

/* 1 satisfeito, 0 não; r->bad = blob ruim ou operador desconhecido */
static int sr_e(const sr_ctx *c, sr_rd *r, int depth) {
    if (depth > 64) { r->bad = 1; return 0; }
    u32 op = sr_get(r) & 0x00ffffffu, n;
    const u8 *d, *cd; u32 cn;
    sr_match m;
    if (r->bad) return 0;
    switch (op) {
    case SR_FALSE: return 0;
    case SR_TRUE: return 1;
    case SR_IDENT:
        d = sr_getdata(r, &n);
        return !r->bad && c->ident && sr_strlen(c->ident) == n && !memcmp(c->ident, d, n);
    case SR_APPLE_ANCHOR: return sr_apple_signed(c);
    case SR_APPLE_GENERIC: return sr_apple_generic(c);
    case SR_ANCHOR_HASH: {
        int s = (int)sr_get(r);
        d = sr_getdata(r, &n);
        if (r->bad || !sr_cert_at(c, s, &cd, &cn) || n != 20) return 0;
        u8 h[20];
        sha1(cd, cn, h);
        return !memcmp(h, d, 20);
    }
    case SR_INFO_KV: {
        char key[512];
        d = sr_getdata(r, &n);
        if (r->bad || n >= sizeof key) return 0;
        memcpy(key, d, n); key[n] = 0;
        m.op = SR_M_EQUAL;
        m.v = sr_getdata(r, &m.vn);
        if (r->bad || !c->lookup) return 0;
        return c->lookup(c->u, 0, key, &m) == 1;
    }
    case SR_AND: { int a = sr_e(c, r, depth + 1); int b = sr_e(c, r, depth + 1); return a && b; }
    case SR_OR: { int a = sr_e(c, r, depth + 1); int b = sr_e(c, r, depth + 1); return a || b; }
    case SR_NOT: return !sr_e(c, r, depth + 1);
    case SR_CDHASH:
        d = sr_getdata(r, &n);
        if (r->bad || n != 20) return 0;
        for (u32 i = 0; i < c->ncdhash; i++) if (!memcmp(c->cdhashes + i * 20, d, 20)) return 1;
        return 0;
    case SR_INFO_FIELD: case SR_ENTITLEMENT: {
        char key[512];
        d = sr_getdata(r, &n);
        if (r->bad || !sr_read_match(r, &m) || n >= sizeof key) return 0;
        memcpy(key, d, n); key[n] = 0;
        int v = c->lookup ? c->lookup(c->u, op == SR_ENTITLEMENT, key, &m) : -1;
        if (v < 0) return m.op == SR_M_ABSENT;
        if (m.op == SR_M_EXISTS) return 1;
        if (m.op == SR_M_ABSENT) return 0;
        return v == 1;
    }
    case SR_CERT_FIELD: {
        int s = (int)sr_get(r);
        d = sr_getdata(r, &n);
        if (r->bad || !sr_read_match(r, &m)) return 0;
        if (!sr_cert_at(c, s, &cd, &cn)) return 0;
        if (n <= 8 || memcmp(d, "subject.", 8)) return 0;
        /* atributo que não existe: falso mesmo com "absent", como no macOS */
        return sr_subject_match(cd, cn, d + 8, n - 8, &m) == 1;
    }
    case SR_CERT_GENERIC: case SR_CERT_POLICY: {
        int s = (int)sr_get(r);
        d = sr_getdata(r, &n);
        if (r->bad || !sr_read_match(r, &m)) return 0;
        if (!sr_cert_at(c, s, &cd, &cn)) return 0;
        const u8 *v; u32 vn;
        int has = op == SR_CERT_GENERIC ? sr_cert_ext(cd, cn, d, n, &v, &vn) : sr_cert_policy(cd, cn, d, n);
        if (m.op == SR_M_EXISTS) return has;
        if (m.op == SR_M_ABSENT) return !has;
        return 0;                                       /* o valor da extensão não é comparado */
    }
    case SR_TRUSTED_CERT: {
        int s = (int)sr_get(r);
        return !r->bad && sr_cert_at(c, s, &cd, &cn) && c->trusted && c->trusted(c->u, cd, cn);
    }
    case SR_TRUSTED_CERTS:
        for (u32 i = 0; c->trusted && i < c->ncerts; i++) if (c->trusted(c->u, c->certs[i], c->certlens[i])) return 1;
        return 0;
    case SR_PLATFORM: return sr_get(r) == c->platform && !r->bad;
    case SR_NOTARIZED: case SR_LEGACY: return 0;
    case SR_NAMED_ANCHOR: case SR_NAMED_CODE: sr_getdata(r, &n); return 0;
    case SR_CERT_DATE: { sr_get(r); sr_getdata(r, &n); sr_read_match(r, &m); return 0; }
    }
    r->bad = 1;
    return 0;
}

/* blob de um requisito: 1 satisfeito, 0 não satisfeito, -1 blob inválido ou operador desconhecido */
static int sr_eval(const u8 *b, u32 n, const sr_ctx *c) {
    if (n < 12 || sr_be32(b) != SR_MAGIC_REQ || sr_be32(b + 4) > n || sr_be32(b + 4) < 12 || sr_be32(b + 8) != 1) return -1;
    sr_rd r = {b + 12, b + sr_be32(b + 4), 0};
    int v = sr_e(c, &r, 0);
    return r.bad ? -1 : v;
}

/* requisito designado implícito, quando a assinatura não traz o explícito: ad hoc = o cdhash; Apple = identificador
 * e "anchor apple"; Developer ID = identificador, "anchor apple generic", os OIDs da Developer ID e o time; outra
 * cadeia = identificador e o hash da raiz. Texto em out (0 = sem espaço). */
static u32 sr_implicit_dr(const sr_ctx *c, const char *team, char *out, u32 cap) {
    sr_out w = {out, 0, cap, 0};
    if (cap) out[0] = 0;
    if (!c->ncerts) {
        sr_s(&w, "cdhash H\"");
        if (c->ncdhash) sr_hex(&w, c->cdhashes, 20);
        sr_ch(&w, '"');
        return w.bad ? 0 : w.n;
    }
    sr_s(&w, "identifier ");
    sr_data(&w, (const u8 *)(c->ident ? c->ident : ""), c->ident ? sr_strlen(c->ident) : 0, 0);
    static const u8 DEVID_CA[] = {0x2a, 0x86, 0x48, 0x86, 0xf7, 0x63, 0x64, 0x06, 0x02, 0x06};
    static const u8 DEVID_LEAF[] = {0x2a, 0x86, 0x48, 0x86, 0xf7, 0x63, 0x64, 0x06, 0x01, 0x0d};
    const u8 *d, *v; u32 n, vn;
    if (sr_apple_signed(c)) sr_s(&w, " and anchor apple");
    else if (sr_apple_generic(c) && team && sr_cert_at(c, 1, &d, &n) && sr_cert_ext(d, n, DEVID_CA, sizeof DEVID_CA, &v, &vn) &&
             sr_cert_at(c, 0, &d, &n) && sr_cert_ext(d, n, DEVID_LEAF, sizeof DEVID_LEAF, &v, &vn)) {
        sr_s(&w, " and anchor apple generic and certificate 1[field.1.2.840.113635.100.6.2.6] /* exists */ and "
                 "certificate leaf[field.1.2.840.113635.100.6.1.13] /* exists */ and certificate leaf[subject.OU] = ");
        sr_data(&w, (const u8 *)team, sr_strlen(team), 0);
    } else if (sr_cert_at(c, -1, &d, &n)) {
        u8 h[20];
        sha1(d, n, h);
        sr_s(&w, " and certificate root = H\"");
        sr_hex(&w, h, 20);
        sr_ch(&w, '"');
    }
    return w.bad ? 0 : w.n;
}
