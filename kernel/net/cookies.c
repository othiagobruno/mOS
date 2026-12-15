/* mOS — pote de cookies HTTP do sistema (RFC 6265, com as regras do 6265bis que os navegadores seguem hoje).
 *
 * - Set-Cookie: nome=valor e os atributos Expires (algoritmo de data do 5.1.1), Max-Age (vence o Expires), Domain
 *   (sem o ponto inicial; tem de cobrir o host; sufixo público recusado), Path (padrão = pasta do URL), Secure,
 *   HttpOnly e SameSite. Prefixos __Secure- e __Host-. Origem sem TLS não grava Secure nem pisa num Secure existente.
 * - Cookie: os que casam domínio (só o host, se não veio Domain), caminho e esquema, os de caminho mais longo
 *   primeiro e, no empate, os mais antigos.
 * - Limites: 4096 bytes por cookie, 50 por domínio e 3000 no total (sai o de acesso mais antigo).
 * - SameSite é guardado, mas não é aplicado: o cliente HTTP não sabe o site de nível superior do pedido. Também não
 *   há bloqueio de cookies de terceiros. */
#include "kernel.h"
#include "cookies.h"

typedef struct {
    char *name, *value;      /* uma alocação só: name\0value\0 */
    char domain[128];
    char path[256];
    i64 expiry;              /* 0 = cookie de sessão */
    i64 created, access;
    u32 seq;                 /* ordem de criação (desempate no mesmo segundo) */
    bool host_only, secure, http_only;
    u8 samesite;             /* 0 padrão, 1 None, 2 Lax, 3 Strict */
} cookie_t;

static cookie_t *jar;
static int njar, capjar;
static u32 seq_next = 1;
static bool dirty;

static i64 civil_days(int y, int m, int d);

#ifdef MOS_HOST_TEST
static u64 jar_lock(void) { return 0; }
static void jar_unlock(u64 f) { (void)f; }
i64 cookie_test_now = 1765800000;
i64 cookie_now(void) { return cookie_test_now; }
#else
static spinlock_t jar_spin;
static u64 jar_lock(void) { return spin_lock_irqsave(&jar_spin); }
static void jar_unlock(u64 f) { spin_unlock_irqrestore(&jar_spin, f); }
i64 cookie_now(void) {
    datetime_t t;
    rtc_now_utc(&t);
    return civil_days(t.year, t.month, t.day) * 86400 + t.hour * 3600 + t.minute * 60 + t.second;
}
#endif

static i64 civil_days(int y, int m, int d) {
    y -= m <= 2;
    i64 era = (y >= 0 ? y : y - 399) / 400;
    i64 yoe = y - era * 400;
    i64 doy = (153 * (m + (m > 2 ? -3 : 9)) + 2) / 5 + d - 1;
    i64 doe = yoe * 365 + yoe / 4 - yoe / 100 + doy;
    return era * 146097 + doe - 719468;
}

/* ------------------------------------------------------------ URL */
typedef struct {
    char host[128];
    char path[512];
    bool secure, ok, is_ip;
} curl_t;

static bool host_is_ip(const char *h) {
    if (h[0] == '[') return true;
    int dots = 0;
    for (const char *p = h; *p; p++) {
        if (*p == '.') dots++;
        else if (!isdigit((u8)*p)) return false;
    }
    return dots == 3;
}

static void url_split(const char *url, curl_t *u) {
    memset(u, 0, sizeof *u);
    const char *s = strstr(url, "://");
    if (!s) return;
    usize sl = (usize)(s - url);
    if ((sl == 5 && !strncasecmp(url, "https", 5)) || (sl == 3 && !strncasecmp(url, "wss", 3))) u->secure = true;
    else if (!((sl == 4 && !strncasecmp(url, "http", 4)) || (sl == 2 && !strncasecmp(url, "ws", 2)))) return;
    const char *a = s + 3;
    const char *e = a;
    while (*e && *e != '/' && *e != '?' && *e != '#') e++;
    const char *at = NULL;
    for (const char *q = a; q < e; q++) if (*q == '@') at = q;
    if (at) a = at + 1;
    const char *he = e;
    if (*a == '[') {
        const char *rb = a;
        while (rb < e && *rb != ']') rb++;
        he = rb < e ? rb + 1 : e;
    } else {
        for (const char *q = a; q < e; q++) if (*q == ':') { he = q; break; }
    }
    usize hl = (usize)(he - a);
    if (!hl || hl >= sizeof u->host) return;
    for (usize i = 0; i < hl; i++) u->host[i] = (char)tolower((u8)a[i]);
    u->host[hl] = 0;
    if (hl && u->host[hl - 1] == '.') u->host[hl - 1] = 0;   /* "exemplo.com." = "exemplo.com" */
    const char *p = e;
    usize pl = 0;
    if (*p == '/') {
        while (p[pl] && p[pl] != '?' && p[pl] != '#') pl++;
    }
    if (!pl) strcpy(u->path, "/");
    else {
        if (pl >= sizeof u->path) pl = sizeof u->path - 1;
        memcpy(u->path, p, pl);
        u->path[pl] = 0;
    }
    u->is_ip = host_is_ip(u->host);
    u->ok = true;
}

/* caminho padrão (5.1.4): até a última barra, sem ela; "/" se só houver uma */
static void default_path(const char *upath, char *out, usize cap) {
    const char *last = strrchr(upath, '/');
    if (upath[0] != '/' || !last || last == upath) { strcpy(out, "/"); return; }
    usize n = (usize)(last - upath);
    if (n >= cap) n = cap - 1;
    memcpy(out, upath, n);
    out[n] = 0;
}

static bool domain_match(const char *host, const char *dom, bool host_is_ip_addr) {
    if (!strcmp(host, dom)) return true;
    if (host_is_ip_addr) return false;
    usize hl = strlen(host), dl = strlen(dom);
    return hl > dl && host[hl - dl - 1] == '.' && !strcmp(host + hl - dl, dom);
}

static bool path_match(const char *req, const char *ck) {
    usize cl = strlen(ck);
    if (strncmp(req, ck, cl)) return false;
    return ck[cl - 1] == '/' || req[cl] == '/' || req[cl] == 0;
}

/* sufixos públicos: todo TLD (um rótulo) mais os de registro mais comuns. Não é a lista inteira da Mozilla. */
static const char *const psl2[] = {
    "com.br", "net.br", "org.br", "gov.br", "edu.br", "art.br", "blog.br", "app.br", "dev.br", "eco.br", "emp.br", "eng.br",
    "esp.br", "inf.br", "jus.br", "leg.br", "mil.br", "mp.br", "nom.br", "rec.br", "srv.br", "tmp.br", "tur.br", "tv.br",
    "co.uk", "org.uk", "ac.uk", "gov.uk", "ltd.uk", "plc.uk", "me.uk", "net.uk", "nhs.uk", "sch.uk",
    "com.au", "net.au", "org.au", "edu.au", "gov.au", "id.au", "co.nz", "org.nz", "net.nz", "govt.nz", "ac.nz",
    "co.jp", "ne.jp", "or.jp", "ac.jp", "go.jp", "co.kr", "or.kr", "ne.kr", "com.cn", "net.cn", "org.cn", "gov.cn",
    "com.tw", "org.tw", "com.hk", "com.sg", "com.my", "co.in", "net.in", "org.in", "gov.in", "co.id", "or.id", "co.th",
    "com.ar", "com.mx", "com.co", "com.pe", "com.uy", "com.py", "com.bo", "com.ec", "com.ve", "cl", "co.cl",
    "com.pt", "org.pt", "gov.pt", "edu.pt", "com.es", "org.es", "com.tr", "co.za", "org.za", "gov.za", "com.ng", "co.ke",
    "co.il", "org.il", "com.ru", "org.ru", "net.ru", "com.ua", "com.pl", "net.pl", "org.pl", "co.at", "or.at",
    "github.io", "gitlab.io", "herokuapp.com", "vercel.app", "netlify.app", "pages.dev", "workers.dev", "web.app",
    "firebaseapp.com", "appspot.com", "blogspot.com", "cloudfront.net", "azurewebsites.net", "s3.amazonaws.com",
    "glitch.me", "repl.co", "onrender.com", "fly.dev", "ngrok.io", "ngrok-free.app", "trycloudflare.com",
};
static bool public_suffix(const char *d) {
    if (!strchr(d, '.')) return true;
    for (u32 i = 0; i < ARRAY_LEN(psl2); i++) if (!strcmp(d, psl2[i])) return true;
    return false;
}

/* ------------------------------------------------------------ data (5.1.1) */
static bool is_delim(u8 c) {
    return c == 0x09 || (c >= 0x20 && c <= 0x2F) || (c >= 0x3B && c <= 0x40) || (c >= 0x5B && c <= 0x60) || (c >= 0x7B && c <= 0x7E);
}
i64 cookie_parse_date(const char *s, int n) {
    static const char *mon[] = { "jan", "feb", "mar", "apr", "may", "jun", "jul", "aug", "sep", "oct", "nov", "dec" };
    bool f_time = false, f_dom = false, f_mon = false, f_year = false;
    int hh = 0, mi = 0, ss = 0, dom = 0, mo = 0, yr = 0;
    int i = 0;
    while (i < n) {
        while (i < n && is_delim((u8)s[i])) i++;
        int b = i;
        while (i < n && !is_delim((u8)s[i])) i++;
        int tl = i - b;
        if (!tl) continue;
        const char *t = s + b;
        /* hh:mm:ss (1-2 dígitos cada, pode seguir lixo depois) */
        if (!f_time) {
            int v[3] = {0}, k = 0, j = 0;
            bool ok = true;
            for (k = 0; k < 3 && ok; k++) {
                int dg = 0;
                while (j < tl && isdigit((u8)t[j]) && dg < 2) { v[k] = v[k] * 10 + (t[j] - '0'); j++; dg++; }
                if (!dg) ok = false;
                else if (k < 2) { if (j < tl && t[j] == ':') j++; else ok = false; }
            }
            if (ok && (j == tl || !isdigit((u8)t[j]))) { f_time = true; hh = v[0]; mi = v[1]; ss = v[2]; continue; }
        }
        if (!f_dom && isdigit((u8)t[0])) {
            int j = 0, v = 0;
            while (j < tl && j < 2 && isdigit((u8)t[j])) v = v * 10 + (t[j++] - '0');
            if (j >= 1 && (j == tl || !isdigit((u8)t[j]))) { f_dom = true; dom = v; continue; }
        }
        if (!f_mon && tl >= 3) {
            int k;
            for (k = 0; k < 12; k++) if (!strncasecmp(t, mon[k], 3)) break;
            if (k < 12) { f_mon = true; mo = k + 1; continue; }
        }
        if (!f_year && isdigit((u8)t[0])) {
            int j = 0, v = 0;
            while (j < tl && j < 4 && isdigit((u8)t[j])) v = v * 10 + (t[j++] - '0');
            if (j >= 2 && (j == tl || !isdigit((u8)t[j]))) { f_year = true; yr = v; continue; }
        }
    }
    if (!f_time || !f_dom || !f_mon || !f_year) return -1;
    if (yr >= 70 && yr <= 99) yr += 1900;
    else if (yr >= 0 && yr <= 69) yr += 2000;
    if (dom < 1 || dom > 31 || yr < 1601 || hh > 23 || mi > 59 || ss > 59) return -1;
    static const u8 mdays[] = { 31, 29, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31 };
    if (dom > mdays[mo - 1]) return -1;
    if (mo == 2 && dom == 29 && !((yr % 4 == 0 && yr % 100) || yr % 400 == 0)) return -1;
    return civil_days(yr, mo, dom) * 86400 + hh * 3600 + mi * 60 + ss;
}

/* ------------------------------------------------------------ pote */
static void ck_free(cookie_t *c) { kfree(c->name); }
static void jar_remove(int i) {
    if (jar[i].expiry) dirty = true;
    ck_free(&jar[i]);
    memmove(jar + i, jar + i + 1, sizeof(cookie_t) * (usize)(njar - i - 1));
    njar--;
}
static void purge_expired(i64 now) {
    for (int i = njar - 1; i >= 0; i--) if (jar[i].expiry && jar[i].expiry <= now) jar_remove(i);
}
static int oldest_access(const char *domain) {
    int best = -1;
    for (int i = 0; i < njar; i++) {
        if (domain && strcmp(jar[i].domain, domain)) continue;
        if (best < 0 || jar[i].access < jar[best].access || (jar[i].access == jar[best].access && jar[i].seq < jar[best].seq)) best = i;
    }
    return best;
}

static void trim_ws(const char **a, const char **b) {
    while (*a < *b && (**a == ' ' || **a == '\t')) (*a)++;
    while (*b > *a && ((*b)[-1] == ' ' || (*b)[-1] == '\t')) (*b)--;
}

static bool add_cookie(cookie_t *c, const curl_t *u, bool from_http, i64 now) {
    /* "deixe os Secure em paz" (6265bis 5.7, passo 17): origem insegura não pisa num Secure do mesmo nome cujo domínio
     * casa e cujo caminho cobre o novo */
    if (!c->secure && !u->secure) {
        for (int i = 0; i < njar; i++) {
            cookie_t *o = &jar[i];
            if (!o->secure || strcmp(o->name, c->name)) continue;
            if ((domain_match(c->domain, o->domain, false) || domain_match(o->domain, c->domain, false)) && path_match(c->path, o->path)) return false;
        }
    }
    for (int i = 0; i < njar; i++) {
        cookie_t *o = &jar[i];
        if (strcmp(o->name, c->name) || strcmp(o->domain, c->domain) || o->host_only != c->host_only || strcmp(o->path, c->path)) continue;
        if (o->http_only && !from_http) return false;
        c->created = o->created;
        c->seq = o->seq;
        jar_remove(i);
        break;
    }
    if (c->expiry && c->expiry <= now) return true;   /* venceu: só apaga o que havia */
    int same = 0;
    for (int i = 0; i < njar; i++) if (!strcmp(jar[i].domain, c->domain)) same++;
    while (same >= COOKIE_MAX_DOMAIN) { int k = oldest_access(c->domain); if (k < 0) break; jar_remove(k); same--; }
    while (njar >= COOKIE_MAX_TOTAL) { int k = oldest_access(NULL); if (k < 0) break; jar_remove(k); }
    if (njar == capjar) {
        int nc = capjar ? capjar * 2 : 64;
        cookie_t *nj = krealloc(jar, sizeof(cookie_t) * (usize)nc);
        if (!nj) return false;
        jar = nj;
        capjar = nc;
    }
    char *nv = kmalloc(strlen(c->name) + strlen(c->value) + 2);
    if (!nv) return false;
    usize nl = strlen(c->name);
    memcpy(nv, c->name, nl + 1);
    strcpy(nv + nl + 1, c->value);
    c->name = nv;
    c->value = nv + nl + 1;
    if (!c->seq) c->seq = seq_next++;
    jar[njar++] = *c;
    if (c->expiry) dirty = true;
    return true;
}

bool cookie_store(const char *url, const char *sc, bool from_http, i64 now) {
    if (!url || !sc) return false;
    curl_t u;
    url_split(url, &u);
    if (!u.ok) return false;
    usize total = strlen(sc);
    const char *end = sc + total;
    const char *semi = sc;
    while (semi < end && *semi != ';') semi++;
    for (const char *q = sc; q < semi; q++) if ((u8)*q < 0x20 && *q != '\t') return false;   /* controle: recusa */
    const char *eq = sc;
    while (eq < semi && *eq != '=') eq++;
    const char *na, *nb, *va, *vb;
    if (eq == semi) { na = nb = sc; va = sc; vb = semi; }   /* sem '=': nome vazio (6265bis) */
    else { na = sc; nb = eq; va = eq + 1; vb = semi; }
    trim_ws(&na, &nb);
    trim_ws(&va, &vb);
    if (na == nb && va == vb) return false;
    if ((usize)(nb - na) + (usize)(vb - va) > COOKIE_MAX_BYTES) return false;
    char *name = kmalloc((usize)(nb - na) + (usize)(vb - va) + 2), *value;
    if (!name) return false;
    memcpy(name, na, (usize)(nb - na)); name[nb - na] = 0;
    value = name + (nb - na) + 1;
    memcpy(value, va, (usize)(vb - va)); value[vb - va] = 0;
    bool r = false;

    cookie_t c;
    memset(&c, 0, sizeof c);
    c.name = name;
    c.value = value;
    i64 max_age = 0; bool has_max_age = false;
    i64 expires = 0; bool has_expires = false;
    char dom_attr[128] = ""; bool has_domain = false;
    char path_attr[256] = ""; bool has_path = false;
    const char *a = semi;
    while (a < end) {
        a++;   /* ';' */
        const char *ae = a;
        while (ae < end && *ae != ';') ae++;
        const char *ke = a;
        while (ke < ae && *ke != '=') ke++;
        const char *ka = a, *kb = ke, *xa = ke < ae ? ke + 1 : ae, *xb = ae;
        trim_ws(&ka, &kb);
        trim_ws(&xa, &xb);
        usize kl = (usize)(kb - ka), xl = (usize)(xb - xa);
        if (xl > 1024) xl = 1024;   /* atributo longo demais é ignorado pelos navegadores */
        if (kl == 7 && !strncasecmp(ka, "expires", 7)) {
            i64 t = cookie_parse_date(xa, (int)xl);
            if (t != -1) { expires = t; has_expires = true; }
        } else if (kl == 7 && !strncasecmp(ka, "max-age", 7)) {
            const char *p = xa;
            bool neg = false;
            if (p < xb && *p == '-') { neg = true; p++; }
            if (p < xb && isdigit((u8)*p)) {
                i64 v = 0;
                bool okd = true;
                for (; p < xb; p++) { if (!isdigit((u8)*p)) { okd = false; break; } if (v < 400LL * 86400 * 1000) v = v * 10 + (*p - '0'); }
                if (okd) { max_age = neg ? -v : v; has_max_age = true; }
            }
        } else if (kl == 6 && !strncasecmp(ka, "domain", 6)) {
            const char *p = xa;
            if (p < xb && *p == '.') p++;
            usize dl = (usize)(xb - p);
            if (dl < sizeof dom_attr) {
                for (usize i = 0; i < dl; i++) dom_attr[i] = (char)tolower((u8)p[i]);
                dom_attr[dl] = 0;
                has_domain = dl > 0;
            }
        } else if (kl == 4 && !strncasecmp(ka, "path", 4)) {
            if (xl && *xa == '/' && xl < sizeof path_attr) { memcpy(path_attr, xa, xl); path_attr[xl] = 0; has_path = true; }
            else has_path = false;
        } else if (kl == 6 && !strncasecmp(ka, "secure", 6)) c.secure = true;
        else if (kl == 8 && !strncasecmp(ka, "httponly", 8)) c.http_only = true;
        else if (kl == 8 && !strncasecmp(ka, "samesite", 8)) {
            if (xl == 4 && !strncasecmp(xa, "none", 4)) c.samesite = 1;
            else if (xl == 3 && !strncasecmp(xa, "lax", 3)) c.samesite = 2;
            else if (xl == 6 && !strncasecmp(xa, "strict", 6)) c.samesite = 3;
        }
        a = ae;
    }
    if (has_max_age) c.expiry = max_age <= 0 ? 1 : now + max_age;   /* 1 = já venceu */
    else if (has_expires) c.expiry = expires <= 0 ? 1 : expires;
    if (has_domain) {
        if (public_suffix(dom_attr)) {
            if (strcmp(dom_attr, u.host)) goto out;
            has_domain = false;   /* o próprio host é um sufixo público: vira host-only */
        }
    }
    if (has_domain) {
        if (!domain_match(u.host, dom_attr, u.is_ip)) goto out;
        c.host_only = false;
        strcpy(c.domain, dom_attr);
    } else {
        c.host_only = true;
        if (strlen(u.host) >= sizeof c.domain) goto out;
        strcpy(c.domain, u.host);
    }
    if (has_path) strcpy(c.path, path_attr);
    else default_path(u.path, c.path, sizeof c.path);
    if (c.secure && !u.secure) goto out;
    if (c.http_only && !from_http) goto out;
    if (c.samesite == 1 && !c.secure) goto out;   /* SameSite=None exige Secure (6265bis 5.7, passo 15) */
    if (!strncmp(name, "__Secure-", 9) && !c.secure) goto out;
    if (!strncmp(name, "__Host-", 7) && (!c.secure || has_domain || strcmp(c.path, "/"))) goto out;
    c.created = c.access = now;
    u64 f = jar_lock();
    purge_expired(now);
    r = add_cookie(&c, &u, from_http, now);
    jar_unlock(f);
out:
    kfree(name);
    return r;
}

static int cmp_order(const cookie_t *a, const cookie_t *b) {
    usize la = strlen(a->path), lb = strlen(b->path);
    if (la != lb) return la > lb ? -1 : 1;
    if (a->created != b->created) return a->created < b->created ? -1 : 1;
    return a->seq < b->seq ? -1 : a->seq > b->seq;
}

int cookie_header(const char *url, bool for_http, i64 now, char *out, int cap) {
    if (cap > 0) out[0] = 0;
    curl_t u;
    url_split(url, &u);
    if (!u.ok || cap <= 1) return 0;
    u64 f = jar_lock();
    purge_expired(now);
    int idx[256], n = 0;
    for (int i = 0; i < njar && n < (int)ARRAY_LEN(idx); i++) {
        cookie_t *c = &jar[i];
        if (c->host_only ? strcmp(u.host, c->domain) : !domain_match(u.host, c->domain, u.is_ip)) continue;
        if (!path_match(u.path, c->path)) continue;
        if (c->secure && !u.secure) continue;
        if (c->http_only && !for_http) continue;
        idx[n++] = i;
    }
    for (int i = 1; i < n; i++)
        for (int j = i; j > 0 && cmp_order(&jar[idx[j]], &jar[idx[j - 1]]) < 0; j--) { int t = idx[j]; idx[j] = idx[j - 1]; idx[j - 1] = t; }
    int len = 0;
    for (int i = 0; i < n; i++) {
        cookie_t *c = &jar[idx[i]];
        usize nl = strlen(c->name), vl = strlen(c->value);
        usize need = (len ? 2 : 0) + nl + (nl ? 1 : 0) + vl;
        if ((usize)len + need + 1 > (usize)cap) break;
        if (len) { out[len++] = ';'; out[len++] = ' '; }
        if (nl) { memcpy(out + len, c->name, nl); len += (int)nl; out[len++] = '='; }
        memcpy(out + len, c->value, vl);
        len += (int)vl;
        c->access = now;
    }
    out[len] = 0;
    jar_unlock(f);
    return len;
}

int cookie_count(void) { return njar; }

void cookie_clear_all(void) {
    u64 f = jar_lock();
    while (njar) jar_remove(njar - 1);
    dirty = true;
    jar_unlock(f);
}

int cookie_clear_domain(const char *host) {
    char h[128];
    usize hl = strlen(host);
    if (hl >= sizeof h) return 0;
    for (usize i = 0; i <= hl; i++) h[i] = (char)tolower((u8)host[i]);
    int k = 0;
    u64 f = jar_lock();
    for (int i = njar - 1; i >= 0; i--) if (domain_match(jar[i].domain, h, false)) { jar_remove(i); k++; }
    jar_unlock(f);
    return k;
}

int cookie_domains(char (*out)[128], int max, i64 now) {
    int n = 0;
    u64 f = jar_lock();
    purge_expired(now);
    for (int i = 0; i < njar && n < max; i++) {
        bool seen = false;
        for (int j = 0; j < n; j++) if (!strcmp(out[j], jar[i].domain)) { seen = true; break; }
        if (!seen) { strcpy(out[n], jar[i].domain); n++; }
    }
    jar_unlock(f);
    return n;
}

bool cookie_take_dirty(void) { bool d = dirty; dirty = false; return d; }

/* ------------------------------------------------------------ persistência
 * "# mOS cookies 1" e uma linha por cookie: domínio, host-only, caminho, secure, httponly, samesite, validade,
 * criação, nome, valor (separados por tab; o valor não tem tab nem quebra, porque o Set-Cookie não deixa) */
char *cookie_serialize(int *len, i64 now) {
    u64 f = jar_lock();
    purge_expired(now);
    usize cap = 32;
    for (int i = 0; i < njar; i++) if (jar[i].expiry) cap += strlen(jar[i].domain) + strlen(jar[i].path) + strlen(jar[i].name) + strlen(jar[i].value) + 80;
    char *b = kmalloc(cap);
    if (!b) { jar_unlock(f); return NULL; }
    usize k = (usize)snprintf(b, cap, "# mOS cookies 1\n");
    for (int i = 0; i < njar; i++) {
        cookie_t *c = &jar[i];
        if (!c->expiry) continue;
        int w = snprintf(b + k, cap - k, "%s\t%d\t%s\t%d\t%d\t%d\t%lld\t%lld\t%s\t%s\n", c->domain, c->host_only, c->path, c->secure,
                         c->http_only, c->samesite, (long long)c->expiry, (long long)c->created, c->name, c->value);
        if (w < 0 || (usize)w >= cap - k) break;
        k += (usize)w;
    }
    jar_unlock(f);
    if (len) *len = (int)k;
    return b;
}

static i64 parse_i64(const char *s) {
    i64 v = 0;
    bool neg = *s == '-';
    if (neg) s++;
    while (isdigit((u8)*s)) v = v * 10 + (*s++ - '0');
    return neg ? -v : v;
}

int cookie_load(const char *text, int len, i64 now) {
    if (!text || len <= 0) return 0;
    int got = 0;
    const char *p = text, *end = text + len;
    while (p < end) {
        const char *nl = p;
        while (nl < end && *nl != '\n') nl++;
        usize ll = (usize)(nl - p);
        if (ll && *p != '#' && ll < COOKIE_MAX_BYTES + 600) {
            char *line = kmalloc(ll + 1);
            if (!line) break;
            memcpy(line, p, ll);
            line[ll] = 0;
            if (line[ll - 1] == '\r') line[ll - 1] = 0;
            char *fld[10];
            int nf = 0;
            fld[nf++] = line;
            for (char *q = line; *q && nf < 10; q++) if (*q == '\t') { *q = 0; fld[nf++] = q + 1; }
            if (nf == 10 && strlen(fld[0]) < 128 && strlen(fld[2]) < 256 && fld[2][0] == '/') {
                cookie_t c;
                memset(&c, 0, sizeof c);
                strcpy(c.domain, fld[0]);
                c.host_only = fld[1][0] == '1';
                strcpy(c.path, fld[2]);
                c.secure = fld[3][0] == '1';
                c.http_only = fld[4][0] == '1';
                c.samesite = (u8)(fld[5][0] - '0') & 3;
                c.expiry = parse_i64(fld[6]);
                c.created = c.access = parse_i64(fld[7]);
                c.name = fld[8];
                c.value = fld[9];
                if (c.expiry > now && strlen(c.name) + strlen(c.value) <= COOKIE_MAX_BYTES) {
                    curl_t u;
                    memset(&u, 0, sizeof u);
                    u.secure = true;   /* já passou pelas regras quando foi gravado */
                    u64 f = jar_lock();
                    if (add_cookie(&c, &u, true, now)) got++;
                    jar_unlock(f);
                }
            }
            kfree(line);
        }
        p = nl + 1;
    }
    dirty = false;
    return got;
}
