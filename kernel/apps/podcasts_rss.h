/* mOS — Podcasts: parser de RSS 2.0 (com as extensões itunes:) e da resposta JSON da busca do iTunes, sem UI.
 *
 * Usado por kernel/apps/podcasts.c e testado no host por tools/podcasts_host.c. O arquivo não inclui nada: quem
 * inclui fornece antes os tipos (u8, u32, u64, i64, bool), memcpy/memset/strlen/strncmp/strncasecmp/strstr/snprintf e
 * kmalloc/krealloc/kfree. O texto de entrada precisa terminar em 0.
 *
 * O que o parser lê do canal: title, itunes:author (ou managingEditor), description/itunes:summary (sem as tags HTML,
 * com as entidades decodificadas), a capa (itunes:image href, ou image/url) e link. De cada item: title, guid,
 * pubDate (RFC 822, e ISO 8601 de quebra), enclosure url/length/type, itunes:duration (HH:MM:SS, MM:SS ou segundos),
 * description/itunes:summary/content:encoded. CDATA é copiado cru; o resto passa pelas entidades (&amp; &#39; &#x...;
 * e as nomeadas mais comuns). Itens sem enclosure ficam de fora (não há o que ouvir). */
#pragma once

#define POD_TITLE 160
#define POD_URL 512
#define POD_GUID 200
#define POD_IDESC 400
#define POD_CDESC 1600
#define POD_MAX_ITEMS 1500

typedef struct {
    char title[POD_TITLE];
    char guid[POD_GUID];
    char url[POD_URL];        /* enclosure url */
    char type[40];            /* enclosure type */
    char desc[POD_IDESC];     /* resumo numa linha só */
    u64 length;               /* enclosure length (bytes; 0 = não informado) */
    i64 date;                 /* pubDate em segundos desde 1/1/1970 UTC (0 = sem data) */
    u32 dur;                  /* itunes:duration em segundos (0 = desconhecida) */
    u32 gid;                  /* hash do guid (ou da url do enclosure, se não houver guid) */
} pod_item_t;

typedef struct {
    char title[POD_TITLE], author[120], image[POD_URL], link[POD_URL];
    char desc[POD_CDESC];
    pod_item_t *items;
    int n, cap;
    bool truncated;           /* passou de POD_MAX_ITEMS: o resto foi descartado */
} pod_feed_t;

/* resultado da busca do iTunes */
typedef struct {
    char name[POD_TITLE], artist[120], feed[POD_URL], art[POD_URL], genre[48];
    int count;                /* trackCount */
} pod_hit_t;

/* ------------------------------------------------------------ utilidades */
static inline u32 pod_hash(const char *s) {   /* FNV-1a */
    u32 h = 2166136261u;
    for (; s && *s; s++) { h ^= (u8)*s; h *= 16777619u; }
    return h ? h : 1;
}
static inline int pod_utf8_put(u32 cp, char *o) {
    if (cp < 0x80) { o[0] = (char)cp; return 1; }
    if (cp < 0x800) { o[0] = (char)(0xC0 | cp >> 6); o[1] = (char)(0x80 | (cp & 63)); return 2; }
    if (cp < 0x10000) { o[0] = (char)(0xE0 | cp >> 12); o[1] = (char)(0x80 | (cp >> 6 & 63)); o[2] = (char)(0x80 | (cp & 63)); return 3; }
    if (cp < 0x110000) { o[0] = (char)(0xF0 | cp >> 18); o[1] = (char)(0x80 | (cp >> 12 & 63)); o[2] = (char)(0x80 | (cp >> 6 & 63)); o[3] = (char)(0x80 | (cp & 63)); return 4; }
    o[0] = '?';
    return 1;
}
/* copia até cap-1 bytes sem cortar um caractere UTF-8 no meio */
static inline void pod_copy(char *dst, int cap, const char *src, int n) {
    if (cap <= 0) return;
    if (n > cap - 1) {
        n = cap - 1;
        while (n > 0 && ((u8)src[n] & 0xC0) == 0x80) n--;
    }
    memcpy(dst, src, (usize)n);
    dst[n] = 0;
}
static inline bool pod_isspace(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
static inline bool pod_isdigit(char c) { return c >= '0' && c <= '9'; }
static inline bool pod_isalpha(char c) { return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z'); }

/* entidade em p (que aponta para '&'): escreve o UTF-8 em out (até 4 bytes) e devolve quantos bytes de p consumiu
 * (0 = não é entidade conhecida; o '&' fica como está) */
static inline int pod_entity(const char *p, char *out, int *olen) {
    static const struct { const char *n; u32 cp; } named[] = {
        {"amp", '&'}, {"lt", '<'}, {"gt", '>'}, {"quot", '"'}, {"apos", '\''}, {"nbsp", ' '},
        {"hellip", 0x2026}, {"mdash", 0x2014}, {"ndash", 0x2013}, {"rsquo", 0x2019}, {"lsquo", 0x2018},
        {"ldquo", 0x201C}, {"rdquo", 0x201D}, {"laquo", 0xAB}, {"raquo", 0xBB}, {"copy", 0xA9}, {"reg", 0xAE},
        {"trade", 0x2122}, {"bull", 0x2022}, {"middot", 0xB7}, {"deg", 0xB0}, {"euro", 0x20AC},
        {"aacute", 0xE1}, {"eacute", 0xE9}, {"iacute", 0xED}, {"oacute", 0xF3}, {"uacute", 0xFA},
        {"Aacute", 0xC1}, {"Eacute", 0xC9}, {"Iacute", 0xCD}, {"Oacute", 0xD3}, {"Uacute", 0xDA},
        {"agrave", 0xE0}, {"Agrave", 0xC0}, {"acirc", 0xE2}, {"ecirc", 0xEA}, {"ocirc", 0xF4},
        {"Acirc", 0xC2}, {"Ecirc", 0xCA}, {"Ocirc", 0xD4}, {"atilde", 0xE3}, {"otilde", 0xF5},
        {"Atilde", 0xC3}, {"Otilde", 0xD5}, {"ccedil", 0xE7}, {"Ccedil", 0xC7}, {"uuml", 0xFC}, {"ntilde", 0xF1},
    };
    if (p[0] != '&') return 0;
    u32 cp = 0;
    int k = 1;
    if (p[1] == '#') {
        k = 2;
        bool hex = p[2] == 'x' || p[2] == 'X';
        if (hex) k++;
        int start = k;
        for (;; k++) {
            char c = p[k];
            int v = pod_isdigit(c) ? c - '0' : hex && c >= 'a' && c <= 'f' ? c - 'a' + 10 : hex && c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
            if (v < 0 || k - start > 8) break;
            cp = cp * (hex ? 16 : 10) + (u32)v;
        }
        if (k == start || p[k] != ';') return 0;
        k++;
        if (!cp || cp > 0x10FFFF || (cp >= 0xD800 && cp < 0xE000)) cp = 0xFFFD;
    } else {
        int e = 1;
        while (e < 12 && pod_isalpha(p[e])) e++;
        if (p[e] != ';') return 0;
        bool found = false;
        for (usize i = 0; i < sizeof named / sizeof named[0]; i++) {
            int l = (int)strlen(named[i].n);
            if (l == e - 1 && !strncmp(p + 1, named[i].n, (usize)l)) { cp = named[i].cp; found = true; break; }
        }
        if (!found) return 0;
        k = e + 1;
    }
    *olen = pod_utf8_put(cp, out);
    return k;
}
/* decodifica as entidades de [s, s+n) em out (cap bytes); devolve o tamanho escrito */
static inline int pod_decode(const char *s, int n, char *out, int cap) {
    int o = 0;
    for (int i = 0; i < n && o < cap - 4;) {
        if (s[i] == '&') {
            char u[4];
            int ul = 0, k = pod_entity(s + i, u, &ul);
            if (k && i + k <= n) { memcpy(out + o, u, (usize)ul); o += ul; i += k; continue; }
        }
        out[o++] = s[i++];
    }
    out[o] = 0;
    return o;
}
/* tira as tags HTML (no lugar); <br>, </p>, </div>, <li> e </h*> viram quebra de linha */
static inline int pod_strip_tags(char *s, int n) {
    int o = 0;
    for (int i = 0; i < n;) {
        if (s[i] == '<' && (pod_isalpha(s[i + 1]) || s[i + 1] == '/' || s[i + 1] == '!')) {
            int j = i + 1;
            while (j < n && s[j] != '>') j++;
            const char *t = s + i + 1;
            bool brk = !strncasecmp(t, "br", 2) || !strncasecmp(t, "/p", 2) || !strncasecmp(t, "/div", 4) ||
                       !strncasecmp(t, "li", 2) || (t[0] == '/' && (t[1] == 'h' || t[1] == 'H') && pod_isdigit(t[2]));
            /* tags de texto corrido (a, b, i, em, strong, span...) somem sem espaço: "pro<b>gra</b>ma" */
            const char *nm = t[0] == '/' ? t + 1 : t;
            int nl = 0;
            while (pod_isalpha(nm[nl])) nl++;
            static const char *const inl[] = {"a", "b", "i", "u", "s", "em", "strong", "span", "font", "small", "sup", "sub", "code", "mark", "abbr"};
            bool inline_tag = false;
            for (usize k = 0; k < sizeof inl / sizeof inl[0]; k++)
                if ((int)strlen(inl[k]) == nl && !strncasecmp(nm, inl[k], (usize)nl)) inline_tag = true;
            if (brk) s[o++] = '\n';
            else if (!inline_tag) s[o++] = ' ';
            i = j < n ? j + 1 : n;
            continue;
        }
        s[o++] = s[i++];
    }
    s[o] = 0;
    return o;
}
/* espaços repetidos viram um só; multiline mantém até uma linha em branco entre parágrafos */
static inline int pod_collapse(char *s, int n, bool multiline) {
    int o = 0, nl = 0;
    bool sp = false;
    for (int i = 0; i < n; i++) {
        char c = s[i];
        if (c == '\r') continue;
        if (c == '\n' && multiline) { nl++; sp = false; continue; }
        if (pod_isspace(c) || c == '\n') { sp = true; continue; }
        if (o) {
            if (nl) { int k = nl > 1 ? 2 : 1; while (k--) s[o++] = '\n'; }
            else if (sp) s[o++] = ' ';
        }
        nl = 0;
        sp = false;
        s[o++] = c;
    }
    s[o] = 0;
    return o;
}

/* ------------------------------------------------------------ XML */
/* fim do conteúdo de um elemento: a partir de p (depois do '>' de abertura), o "</nome" correspondente, pulando
 * CDATA e comentários. Devolve o ponteiro para o '<' do fechamento (ou o fim do texto). */
static inline const char *pod_xml_close(const char *p, const char *name, int nlen) {
    for (const char *q = p; *q; q++) {
        if (*q != '<') continue;
        if (!strncmp(q, "<![CDATA[", 9)) { const char *e = strstr(q + 9, "]]>"); if (!e) return q + strlen(q); q = e + 2; continue; }
        if (!strncmp(q, "<!--", 4)) { const char *e = strstr(q + 4, "-->"); if (!e) return q + strlen(q); q = e + 2; continue; }
        if (q[1] == '/' && !strncmp(q + 2, name, (usize)nlen) && (q[2 + nlen] == '>' || pod_isspace(q[2 + nlen]))) return q;
    }
    return p + strlen(p);
}
/* texto de [p, e): CDATA cru, o resto com as entidades; mode 0 = texto simples, 1 = HTML em parágrafos,
 * 2 = HTML numa linha só. Grava em out (cap) e devolve o tamanho. */
static inline int pod_xml_text(const char *p, const char *e, char *out, int cap, int mode) {
    int n = (int)(e - p);
    if (n <= 0) { out[0] = 0; return 0; }
    char *tmp = kmalloc((usize)n * 2 + 8);   /* entidades nunca crescem mais que 2x (&#1;: 4 bytes por 4) */
    if (!tmp) { out[0] = 0; return 0; }
    int o = 0;
    for (const char *q = p; q < e;) {
        if (!strncmp(q, "<![CDATA[", 9)) {
            const char *c = strstr(q + 9, "]]>");
            if (!c || c > e) c = e;
            memcpy(tmp + o, q + 9, (usize)(c - q - 9));
            o += (int)(c - q - 9);
            q = c + 3;
            continue;
        }
        if (!strncmp(q, "<!--", 4)) { const char *c = strstr(q + 4, "-->"); q = c && c < e ? c + 3 : e; continue; }
        const char *nx = q;
        while (nx < e && strncmp(nx, "<![CDATA[", 9) && strncmp(nx, "<!--", 4)) nx++;
        o += pod_decode(q, (int)(nx - q), tmp + o, (int)(nx - q) * 2 + 8);
        q = nx;
    }
    tmp[o] = 0;
    if (mode) {
        /* o HTML do resumo: tira as tags e decodifica as entidades do próprio HTML */
        o = pod_strip_tags(tmp, o);
        char *t2 = kmalloc((usize)o * 2 + 8);
        if (t2) { o = pod_decode(tmp, o, t2, o * 2 + 8); memcpy(tmp, t2, (usize)o + 1); kfree(t2); }
    }
    o = pod_collapse(tmp, o, mode == 1);
    pod_copy(out, cap, tmp, o);
    kfree(tmp);
    return (int)strlen(out);
}
/* atributo name="..." de uma tag [t, te) com as entidades decodificadas; false se não existe */
static inline bool pod_xml_attr(const char *t, const char *te, const char *name, char *out, int cap) {
    int nl = (int)strlen(name);
    out[0] = 0;
    for (const char *q = t; q + nl < te; q++) {
        if (!pod_isspace(q[0]) || strncmp(q + 1, name, (usize)nl)) continue;
        const char *v = q + 1 + nl;
        while (v < te && pod_isspace(*v)) v++;
        if (v >= te || *v != '=') continue;
        v++;
        while (v < te && pod_isspace(*v)) v++;
        char quo = *v;
        if (quo != '"' && quo != '\'') continue;
        const char *ve = v + 1;
        while (ve < te && *ve != quo) ve++;
        int n = (int)(ve - v - 1);
        char *tmp = kmalloc((usize)n * 2 + 8);
        if (!tmp) return false;
        int o = pod_decode(v + 1, n, tmp, n * 2 + 8);
        int a = 0;
        while (a < o && pod_isspace(tmp[a])) a++;
        while (o > a && pod_isspace(tmp[o - 1])) o--;
        pod_copy(out, cap, tmp + a, o - a);
        kfree(tmp);
        return true;
    }
    return false;
}

/* ------------------------------------------------------------ datas e durações */
static inline i64 pod_days(int y, int m, int d) {   /* dias desde 1/1/1970 (calendário gregoriano) */
    y -= m <= 2;
    i64 era = (y >= 0 ? y : y - 399) / 400;
    i64 yoe = y - era * 400;
    i64 doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    i64 doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}
static inline int pod_num(const char **pp) {
    const char *p = *pp;
    int v = 0, k = 0;
    while (pod_isdigit(*p) && k < 9) { v = v * 10 + (*p++ - '0'); k++; }
    *pp = p;
    return k ? v : -1;
}
/* RFC 822 / 2822 ("Wed, 02 Oct 2002 13:00:00 GMT", "+0300", "EST"...), e ISO 8601 ("2024-05-01T10:00:00Z") de
 * quebra. Segundos UTC desde 1970; 0 se não entendeu. Nomes de mês em inglês e em português. */
static inline i64 pod_parse_date(const char *s) {
    static const char *const en[12] = {"jan", "feb", "mar", "apr", "may", "jun", "jul", "aug", "sep", "oct", "nov", "dec"};
    static const char *const pt[12] = {"jan", "fev", "mar", "abr", "mai", "jun", "jul", "ago", "set", "out", "nov", "dez"};
    if (!s) return 0;
    while (pod_isspace(*s)) s++;
    int y, mo = 0, d, hh = 0, mi = 0, ss = 0;
    i64 off = 0;
    const char *p = s;
    if (pod_isdigit(p[0]) && pod_isdigit(p[1]) && pod_isdigit(p[2]) && pod_isdigit(p[3]) && p[4] == '-') {
        y = pod_num(&p); p++;
        mo = pod_num(&p); if (*p == '-') p++;
        d = pod_num(&p);
        if (*p == 'T' || *p == ' ') {
            p++;
            hh = pod_num(&p); if (*p == ':') p++;
            mi = pod_num(&p); if (*p == ':') { p++; ss = pod_num(&p); }
            if (*p == '.') { p++; while (pod_isdigit(*p)) p++; }
        }
    } else {
        if (pod_isalpha(*p)) { while (pod_isalpha(*p) || ((u8)*p & 0x80)) p++; while (*p == ',' || pod_isspace(*p)) p++; }
        d = pod_num(&p);
        while (pod_isspace(*p) || *p == '-') p++;
        for (int i = 0; i < 12 && !mo; i++)
            if (!strncasecmp(p, en[i], 3) || !strncasecmp(p, pt[i], 3)) mo = i + 1;
        while (pod_isalpha(*p) || *p == '.') p++;
        while (pod_isspace(*p) || *p == '-') p++;
        y = pod_num(&p);
        if (y >= 0 && y < 100) y += y < 50 ? 2000 : 1900;
        while (pod_isspace(*p)) p++;
        if (pod_isdigit(*p)) {
            hh = pod_num(&p); if (*p == ':') p++;
            mi = pod_num(&p); if (*p == ':') { p++; ss = pod_num(&p); }
        }
    }
    while (pod_isspace(*p)) p++;
    if (*p == '+' || *p == '-') {
        int sg = *p == '-' ? -1 : 1;
        p++;
        const char *q = p;
        int v = pod_num(&q), h, m;
        if (q - p <= 2) { h = v; m = 0; if (*q == ':') { q++; m = pod_num(&q); } }
        else { h = v / 100; m = v % 100; }
        if (h >= 0 && m >= 0) off = sg * (h * 3600 + m * 60);
    } else if (pod_isalpha(*p)) {
        static const struct { const char *z; int h; } zones[] = {
            {"EST", -5}, {"EDT", -4}, {"CST", -6}, {"CDT", -5}, {"MST", -7}, {"MDT", -6}, {"PST", -8}, {"PDT", -7},
            {"BRT", -3}, {"BST", 1}, {"CET", 1}, {"CEST", 2},
        };
        for (usize i = 0; i < sizeof zones / sizeof zones[0]; i++) {
            int l = (int)strlen(zones[i].z);
            if (!strncasecmp(p, zones[i].z, (usize)l) && !pod_isalpha(p[l])) { off = zones[i].h * 3600; break; }
        }
    }
    if (y < 1970 || mo < 1 || mo > 12 || d < 1 || d > 31) return 0;
    if (hh < 0) hh = 0;
    if (mi < 0) mi = 0;
    if (ss < 0) ss = 0;
    return pod_days(y, mo, d) * 86400 + hh * 3600 + mi * 60 + ss - off;
}
/* itunes:duration: "HH:MM:SS", "MM:SS" ou segundos ("3600", "3600.5") */
static inline u32 pod_parse_dur(const char *s) {
    if (!s) return 0;
    while (pod_isspace(*s)) s++;
    u32 part[3] = {0, 0, 0};
    int n = 0;
    const char *p = s;
    while (n < 3) {
        if (!pod_isdigit(*p)) break;
        u32 v = 0;
        while (pod_isdigit(*p)) v = v * 10 + (u32)(*p++ - '0');
        part[n++] = v;
        if (*p == ':') { p++; continue; }
        break;
    }
    if (n == 1) return part[0];
    if (n == 2) return part[0] * 60 + part[1];
    if (n == 3) return part[0] * 3600 + part[1] * 60 + part[2];
    return 0;
}

/* ------------------------------------------------------------ RSS */
static inline void pod_feed_free(pod_feed_t *f) {
    kfree(f->items);
    memset(f, 0, sizeof *f);
}
static inline pod_item_t *pod_item_new(pod_feed_t *f) {
    if (f->n >= POD_MAX_ITEMS) { f->truncated = true; return NULL; }
    if (f->n == f->cap) {
        int nc = f->cap ? f->cap * 2 : 32;
        pod_item_t *ni = krealloc(f->items, (usize)nc * sizeof *ni);
        if (!ni) return NULL;
        f->items = ni;
        f->cap = nc;
    }
    pod_item_t *it = &f->items[f->n];
    memset(it, 0, sizeof *it);
    return it;
}
/* nome da tag em t (depois do '<'), em nm; devolve o tamanho */
static inline int pod_tag_name(const char *t, char *nm, int cap) {
    int k = 0;
    while (t[k] && !pod_isspace(t[k]) && t[k] != '>' && t[k] != '/' && k < cap - 1) { nm[k] = t[k]; k++; }
    nm[k] = 0;
    return k;
}
/* fim da tag (o '>'), respeitando aspas */
static inline const char *pod_tag_end(const char *t) {
    char q = 0;
    for (; *t; t++) {
        if (q) { if (*t == q) q = 0; continue; }
        if (*t == '"' || *t == '\'') q = *t;
        else if (*t == '>') return t;
    }
    return t;
}
/* lê o feed; true se achou um canal RSS (com título ou episódios). Os itens ficam em f->items (pod_feed_free). */
static inline bool pod_rss_parse(const char *xml, pod_feed_t *f) {
    memset(f, 0, sizeof *f);
    if (!xml) return false;
    const char *p = xml;
    if ((u8)p[0] == 0xEF && (u8)p[1] == 0xBB && (u8)p[2] == 0xBF) p += 3;
    bool rss = false, in_item = false, in_image = false, have_summary = false, img_itunes = false;
    int depth_skip = 0;           /* dentro de itunes:owner/itunes:category etc.: ignora */
    pod_item_t *it = NULL;
    bool it_desc_from_desc = false;
    char nm[48];
    while ((p = strchr(p, '<'))) {
        if (!strncmp(p, "<!--", 4)) { const char *e = strstr(p + 4, "-->"); if (!e) break; p = e + 3; continue; }
        if (!strncmp(p, "<![CDATA[", 9)) { const char *e = strstr(p + 9, "]]>"); if (!e) break; p = e + 3; continue; }
        if (p[1] == '?' || p[1] == '!') { const char *e = strchr(p, '>'); if (!e) break; p = e + 1; continue; }
        bool closing = p[1] == '/';
        const char *t = p + 1 + closing;
        int nl = pod_tag_name(t, nm, sizeof nm);
        const char *te = pod_tag_end(t);
        if (!*te) break;
        bool selfclose = te > t && te[-1] == '/';
        const char *after = te + 1;
        if (closing) {
            if (!strcmp(nm, "item") && in_item) {
                in_item = false;
                if (it && it->url[0]) {
                    it->gid = pod_hash(it->guid[0] ? it->guid : it->url);
                    f->n++;
                }
                it = NULL;
            } else if (!strcmp(nm, "image")) in_image = false;
            else if (!strcmp(nm, "itunes:owner")) depth_skip = 0;
            p = after;
            continue;
        }
        if (!strcmp(nm, "rss") || !strcmp(nm, "channel")) rss = true;
        if (!strcmp(nm, "itunes:owner") && !selfclose) { depth_skip = 1; p = after; continue; }
        if (depth_skip) { p = after; continue; }
        if (!strcmp(nm, "item") && !selfclose) {
            in_item = true;
            it = pod_item_new(f);
            it_desc_from_desc = false;
            p = after;
            continue;
        }
        if (in_item && !it) { p = after; continue; }   /* item além do limite: só passa por ele */
        if (!strcmp(nm, "image") && !in_item && !selfclose) { in_image = true; p = after; continue; }
        /* elementos vazios com atributos */
        if (!strcmp(nm, "enclosure") && in_item) {
            char tmp[32];
            pod_xml_attr(t, te, "url", it->url, sizeof it->url);
            pod_xml_attr(t, te, "type", it->type, sizeof it->type);
            if (pod_xml_attr(t, te, "length", tmp, sizeof tmp)) {
                u64 v = 0;
                for (const char *q = tmp; pod_isdigit(*q); q++) v = v * 10 + (u64)(*q - '0');
                it->length = v;
            }
            p = after;
            continue;
        }
        if (!strcmp(nm, "itunes:image")) {
            if (!in_item && !img_itunes) img_itunes = pod_xml_attr(t, te, "href", f->image, sizeof f->image) && f->image[0];
            p = after;
            continue;
        }
        if (selfclose) { p = after; continue; }
        /* elementos de texto */
        char *dst = NULL;
        int cap = 0, mode = 0;
        bool desc_kind = false;
        if (in_item) {
            if (!strcmp(nm, "title") && !it->title[0]) { dst = it->title; cap = sizeof it->title; }
            else if (!strcmp(nm, "guid")) { dst = it->guid; cap = sizeof it->guid; }
            else if (!strcmp(nm, "pubDate") || !strcmp(nm, "dc:date")) {
                char tmp[80];
                const char *e = pod_xml_close(after, nm, nl);
                pod_xml_text(after, e, tmp, sizeof tmp, 0);
                if (!it->date) it->date = pod_parse_date(tmp);
                p = *e ? pod_tag_end(e) + 1 : e;
                continue;
            } else if (!strcmp(nm, "itunes:duration")) {
                char tmp[40];
                const char *e = pod_xml_close(after, nm, nl);
                pod_xml_text(after, e, tmp, sizeof tmp, 0);
                it->dur = pod_parse_dur(tmp);
                p = *e ? pod_tag_end(e) + 1 : e;
                continue;
            } else if (!strcmp(nm, "description") || !strcmp(nm, "itunes:summary") || !strcmp(nm, "content:encoded")) {
                /* description manda; os outros só se ela não veio */
                bool is_desc = !strcmp(nm, "description");
                if (!it->desc[0] || (is_desc && !it_desc_from_desc)) { dst = it->desc; cap = sizeof it->desc; mode = 2; desc_kind = true; if (is_desc) it_desc_from_desc = true; }
            }
        } else if (!in_image) {
            if (!strcmp(nm, "title") && !f->title[0]) { dst = f->title; cap = sizeof f->title; }
            else if (!strcmp(nm, "itunes:author") || (!strcmp(nm, "managingEditor") && !f->author[0])) { dst = f->author; cap = sizeof f->author; }
            else if (!strcmp(nm, "link") && !f->link[0]) { dst = f->link; cap = sizeof f->link; }
            else if (!strcmp(nm, "description") || !strcmp(nm, "itunes:summary")) {
                bool is_summary = !strcmp(nm, "itunes:summary");
                if (!f->desc[0] || (is_summary && !have_summary)) { dst = f->desc; cap = sizeof f->desc; mode = 1; desc_kind = true; if (is_summary) have_summary = true; }
            }
        } else if (!strcmp(nm, "url") && !img_itunes) { dst = f->image; cap = sizeof f->image; }
        (void)desc_kind;
        if (!dst) { p = after; continue; }
        const char *e = pod_xml_close(after, nm, nl);
        pod_xml_text(after, e, dst, cap, mode);
        p = *e ? pod_tag_end(e) + 1 : e;
    }
    /* item aberto no fim de um feed cortado: fica de fora */
    return rss && (f->title[0] || f->n);
}

/* ------------------------------------------------------------ JSON da busca do iTunes */
static inline const char *pod_json_ws(const char *p) { while (pod_isspace(*p)) p++; return p; }
/* lê uma string JSON (p no '"') para out; devolve o ponteiro depois das aspas de fechamento */
static inline const char *pod_json_str(const char *p, char *out, int cap) {
    int k = 0;
    if (cap > 0) out[0] = 0;
    if (*p != '"') return p;
    p++;
    while (*p && *p != '"') {
        char u[4];
        int ul = 1;
        if (*p == '\\' && p[1]) {
            p++;
            if (*p == 'u') {
                u32 cp = 0;
                int i;
                for (i = 1; i <= 4; i++) {
                    char c = p[i];
                    int v = pod_isdigit(c) ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
                    if (v < 0) break;
                    cp = cp * 16 + (u32)v;
                }
                p += i;
                if (cp >= 0xD800 && cp < 0xDC00 && p[0] == '\\' && p[1] == 'u') {
                    u32 lo = 0;
                    int j;
                    for (j = 2; j <= 5; j++) {
                        char c = p[j];
                        int v = pod_isdigit(c) ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
                        if (v < 0) break;
                        lo = lo * 16 + (u32)v;
                    }
                    if (j == 6 && lo >= 0xDC00 && lo < 0xE000) { cp = 0x10000 + ((cp - 0xD800) << 10) + (lo - 0xDC00); p += 6; }
                }
                ul = pod_utf8_put(cp, u);
            } else {
                char c = *p++;
                u[0] = c == 'n' ? '\n' : c == 't' ? '\t' : c == 'r' ? '\r' : c == 'b' ? '\b' : c == 'f' ? '\f' : c;
            }
        } else u[0] = *p++;
        if (k + ul < cap) { memcpy(out + k, u, (usize)ul); k += ul; }
    }
    if (cap > 0) out[k < cap ? k : cap - 1] = 0;
    return *p == '"' ? p + 1 : p;
}
static inline const char *pod_json_skip(const char *p) {
    p = pod_json_ws(p);
    if (*p == '"') { char tmp[1]; return pod_json_str(p, tmp, 0); }
    if (*p == '{' || *p == '[') {
        int depth = 0;
        for (; *p; p++) {
            if (*p == '"') { char tmp[1]; p = pod_json_str(p, tmp, 0) - 1; continue; }
            if (*p == '{' || *p == '[') depth++;
            else if ((*p == '}' || *p == ']') && --depth == 0) return p + 1;
        }
        return p;
    }
    while (*p && *p != ',' && *p != '}' && *p != ']') p++;
    return p;
}
/* resultados de https://itunes.apple.com/search?media=podcast...: devolve quantos (só os que têm feedUrl) */
static inline int pod_search_parse(const char *json, pod_hit_t *out, int max) {
    if (!json) return 0;
    const char *p = strstr(json, "\"results\"");
    if (!p) return 0;
    p = pod_json_ws(p + 9);
    if (*p != ':') return 0;
    p = pod_json_ws(p + 1);
    if (*p != '[') return 0;
    p = pod_json_ws(p + 1);
    int n = 0;
    char *val = kmalloc(POD_URL * 2);
    if (!val) return 0;
    while (*p == '{' && n < max) {
        pod_hit_t *h = &out[n];
        memset(h, 0, sizeof *h);
        p = pod_json_ws(p + 1);
        while (*p == '"') {
            char key[40];
            p = pod_json_ws(pod_json_str(p, key, sizeof key));
            if (*p != ':') break;
            p = pod_json_ws(p + 1);
            if (*p == '"') {
                p = pod_json_str(p, val, POD_URL * 2);
                if (!strcmp(key, "collectionName")) pod_copy(h->name, sizeof h->name, val, (int)strlen(val));
                else if (!strcmp(key, "artistName")) pod_copy(h->artist, sizeof h->artist, val, (int)strlen(val));
                else if (!strcmp(key, "feedUrl")) pod_copy(h->feed, sizeof h->feed, val, (int)strlen(val));
                else if (!strcmp(key, "artworkUrl100") || (!strcmp(key, "artworkUrl60") && !h->art[0])) pod_copy(h->art, sizeof h->art, val, (int)strlen(val));
                else if (!strcmp(key, "primaryGenreName")) pod_copy(h->genre, sizeof h->genre, val, (int)strlen(val));
            } else if (pod_isdigit(*p) && !strcmp(key, "trackCount")) {
                int v = 0;
                while (pod_isdigit(*p)) v = v * 10 + (*p++ - '0');
                h->count = v;
            } else p = pod_json_skip(p);
            p = pod_json_ws(p);
            if (*p == ',') p = pod_json_ws(p + 1);
        }
        while (*p && *p != '}') { const char *q = pod_json_skip(p); p = q > p ? q : p + 1; }   /* resto inesperado */
        if (*p == '}') p++;
        if (h->feed[0]) n++;
        p = pod_json_ws(p);
        if (*p == ',') p = pod_json_ws(p + 1);
    }
    kfree(val);
    return n;
}
/* URL da busca: termo em percent-encoding (UTF-8), país BR, só podcasts */
static inline void pod_search_url(const char *term, char *out, int cap) {
    static const char *hex = "0123456789ABCDEF";
    int k = snprintf(out, (usize)cap, "https://itunes.apple.com/search?media=podcast&entity=podcast&country=BR&limit=30&term=");
    for (const u8 *s = (const u8 *)term; *s && k < cap - 4; s++) {
        if (pod_isalpha((char)*s) || pod_isdigit((char)*s) || *s == '-' || *s == '_' || *s == '.' || *s == '~') out[k++] = (char)*s;
        else if (*s == ' ') out[k++] = '+';
        else { out[k++] = '%'; out[k++] = hex[*s >> 4]; out[k++] = hex[*s & 15]; }
    }
    out[k] = 0;
}
/* nome de arquivo/pasta a partir de um título: sem / \ : * ? " < > | nem controles, sem pontos e espaços nas pontas */
static inline void pod_safe_name(const char *in, char *out, int cap) {
    int k = 0;
    const char *s = in;
    for (; s && *s && k < cap - 1; s++) {
        u8 c = (u8)*s;
        if (c < 32 || c == '/' || c == '\\' || c == ':' || c == '*' || c == '?' || c == '"' || c == '<' || c == '>' || c == '|') c = ' ';
        if (c == ' ' && (k == 0 || out[k - 1] == ' ')) continue;
        out[k++] = (char)c;
    }
    if (s && ((u8)*s & 0xC0) == 0x80) {                 /* cortou no meio de um caractere: tira o pedaço */
        while (k > 0 && ((u8)out[k - 1] & 0xC0) == 0x80) k--;
        if (k > 0 && (u8)out[k - 1] >= 0xC0) k--;
    }
    while (k > 0 && (out[k - 1] == ' ' || out[k - 1] == '.')) k--;
    out[k] = 0;
    if (out[0] == '.') out[0] = '_';
    if (!k) snprintf(out, (usize)cap, "Sem título");
}
