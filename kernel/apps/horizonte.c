/* mOS — Horizonte: navegador web (interface estilo Safari/Mojave, abas, histórico, formulários).
 * Com o Chromium instalado como motor (launchsvc.h, HORIZONTE_MOTOR), o Horizonte abre as páginas nele; o motor deste
 * arquivo fica de reserva. docs/navegador-chromium.md */
#include "kit.h"
#include "js.h"
#include "launchsvc.h"
#include "senhas.h"
#include "cookies.h"

#define MAX_TABS 12
#define HIST     48
#define ADDR_ID  9001
#define FIND_ID  9002
#define FINDBAR  30
#define PWBAR    40   /* "Salvar a senha…?" (Senhas) */
#define MAX_HITS 2000
#define TOOLBAR  38
#define TABBAR   26
#define SEARCH_URL "http://lite.duckduckgo.com/lite/?q="

enum { M_NEWWIN = 1, M_NEWTAB, M_OPENLOC, M_CLOSETAB, M_RELOAD, M_ZOOMIN, M_ZOOMOUT, M_ZOOM0, M_BACK, M_FWD, M_HOME, M_HELP,
       M_JS, M_JSCON, M_FIND, M_FINDNEXT, M_FINDPREV, M_SOURCE, M_HISTALL, M_ADDFAV, M_DOWNLOADS,
       M_FAV0 = 50 };

/* URLs da aba: até MOS_URL_MAX (net.h), sem corte. O histórico guarda cópias no heap (48 entradas de 8 KiB por aba
 * seriam 384 KiB). Locais de URL ficam no heap: a pilha do kernel tem 32 KiB. */
#define HZ_URL MOS_URL_MAX
typedef struct { char *url; int scroll; } hent_t;
static void hent_set(hent_t *h, const char *url) {
    char *n = strdup(url ? url : "");
    if (!n) return;                      /* sem memória: a entrada antiga continua */
    kfree(h->url);
    h->url = n;
}

typedef struct tab {
    char url[HZ_URL];
    char title[160];
    doc_t *doc;
    hent_t hist[HIST];
    int nhist, hpos;
    /* carregamento */
    http_req_t *req;
    char req_url[HZ_URL];
    bool req_record;
    int req_scroll;
    u64 load_t0;
    int scroll;
    float zoom;
    char frag[160];
    bool about;
    bool about_dark;
    bool img_dirty;
    u64 img_dirty_t;
    /* folhas de estilo externas (<link rel=stylesheet>) */
    struct { http_req_t *req; node_t *n; } css[8];
    int ncss;
    u64 css_t0;
    js_page_t *js;           /* motor JavaScript da página (NULL se desativado) */
    /* bytes da página como vieram (Mostrar Código-Fonte); NULL se não há */
    u8 *src;
    usize srclen;
    bool req_viewsrc;        /* a carga em andamento é de um view-source: */
    char note[200];          /* aviso passageiro na barra de estado (download concluído...) */
    u64 note_t;
    bool pw_filled;     /* o Senhas já tentou preencher este documento (zera a cada doc novo) */
} tab_t;

static void css_cancel(tab_t *t) {
    for (int i = 0; i < t->ncss; i++) if (t->css[i].req) http_free(t->css[i].req);
    t->ncss = 0;
}

static void css_set_text(doc_t *d, node_t *n, const u8 *data, usize len) {
    usize ul;
    char *u = charset_to_utf8(data, len, NULL, &ul);
    if (!u) return;
    n->text = arena_strndup(&d->arena, u, (int)ul);
    n->len = (int)ul;
    kfree(u);
}

static void css_find(tab_t *t, node_t *r) {
    for (node_t *c = r->first; c && t->ncss < (int)ARRAY_LEN(t->css); c = c->next) {
        if (c->type != N_ELEM) continue;
        if (c->tag == T_LINK) {
            const char *rel = node_attr(c, "rel"), *href = node_attr(c, "href");
            if (!rel || !href || !*href || strstr(rel, "alternate")) continue;
            char low[64];
            int k = 0;
            for (; rel[k] && k < 63; k++) low[k] = (char)tolower(rel[k]);
            low[k] = 0;
            if (!strstr(low, "stylesheet")) continue;
            char url[1024];
            url_resolve(t->doc->base, href, url, sizeof url);
            if (!strncmp(url, "file:", 5)) {
                char path[512];
                url_decode_path(url + 7, path, sizeof path);
                vnode_t *v = vfs_lookup(path);
                if (vfs_paged(v)) vfs_ensure(v);
                if (v && !v->dir && v->data) css_set_text(t->doc, c, v->data, v->size);
            } else if (!strncmp(url, "http", 4)) {
                http_req_t *rq = http_get(url);
                if (rq) { t->css[t->ncss].req = rq; t->css[t->ncss].n = c; t->ncss++; }
            }
        } else if (c->tag != T_SVG && c->tag != T_SCRIPT && c->tag != T_STYLE) css_find(t, c);
    }
}

/* inicia o download das folhas externas do documento recém-carregado */
static void css_start(tab_t *t) {
    css_cancel(t);
    if (!t->doc) return;
    css_find(t, t->doc->root);
    t->css_t0 = timer_ticks();
    /* folhas locais já estão prontas */
    if (t->doc->sheet) { css_free(t->doc->sheet); t->doc->sheet = NULL; }
    t->doc->need_style = true;
}

/* devolve true quando alguma folha terminou e o estilo precisa ser refeito */
static bool css_pump(tab_t *t) {
    if (!t->ncss || !t->doc) return false;
    bool all = true;
    for (int i = 0; i < t->ncss; i++) {
        if (!t->css[i].req) continue;
        int st = http_poll(t->css[i].req);
        if (st == 0) { all = false; continue; }
        http_req_t *r = t->css[i].req;
        if (st > 0 && r->body && r->body_len && r->status < 400) css_set_text(t->doc, t->css[i].n, r->body, r->body_len);
        http_free(r);
        t->css[i].req = NULL;
    }
    if (!all && timer_ticks() - t->css_t0 < 10000) return false;
    css_cancel(t);
    doc_t *d = t->doc;
    if (d->sheet) { css_free(d->sheet); d->sheet = NULL; }
    d->need_style = true;
    return true;
}

typedef struct bwin {
    window_t *w;
    tab_t *tabs[MAX_TABS];
    int ntabs, cur;
    char addr[HZ_URL];
    char status[600];
    node_t *hover_link;
    node_t *press_link;
    /* ações adiadas para depois da pintura */
    char nav_url[HZ_URL];
    int nav_kind;            /* 1 navegar, 2 nova aba */
    node_t *submit_form;
    ctrl_t *submitter;
    int close_tab;
    /* cache da página renderizada (evita redesenhar o documento a cada tecla/movimento) */
    surface_t *cache;
    doc_t *c_doc;
    u64 c_gen;
    int c_scroll;
    node_t *c_hover;
    bool c_dark;
    struct { ctrl_t *c; rect_t r; } rec[128];
    int nrec;
    /* eventos para o JavaScript, despachados depois da pintura dos controles */
    ctrl_t *js_clicked;
    struct { ctrl_t *c; int type; } jsq[16];
    int njsq;
    bool press_in_view;
    /* busca na página (⌘F): barra sob a de ferramentas; as ocorrências são retângulos no documento */
    bool find_on;
    char find_q[128], find_last[128];
    doc_t *find_doc;
    u64 find_gen;
    rect_t *hits;
    int nhits, hit;
    bool find_jump;
    /* Senhas: login enviado que pode ser guardado (barra sob a de ferramentas) e documento já preenchido */
    bool pw_on;
    int pw_kind;             /* SENHAS_NOVO ou SENHAS_MUDOU */
    char pw_host[128], pw_user[96], pw_pass[96];
    struct bwin *next;
} bwin_t;

static bwin_t *bwins;
static rect_t g_view;        /* área da página durante a pintura */
static bwin_t *g_paint_b;

static void tab_navigate(bwin_t *b, tab_t *t, const char *url, bool record);

/* ============================================================ páginas internas */
static void about_colors(const char **bg, const char **fg, const char **sub, const char **card, const char **line) {
    if (T.dark) { *bg = "#1f1f21"; *fg = "#ececec"; *sub = "#9a9aa0"; *card = "#2c2c2e"; *line = "#3a3a3c"; }
    else { *bg = "#f5f5f7"; *fg = "#1d1d1f"; *sub = "#6e6e73"; *card = "#ffffff"; *line = "#e1e1e6"; }
}

typedef struct { const char *name, *url, *letter, *color; } fav_t;
static const fav_t favs[] = {
    {"Wikipédia", "https://pt.m.wikipedia.org/", "W", "#5f6368"},
    {"DuckDuckGo Lite", "http://lite.duckduckgo.com/lite/", "D", "#de5833"},
    {"Hacker News", "https://news.ycombinator.com/", "Y", "#ff6600"},
    {"example.com", "http://example.com/", "E", "#5e5ce6"},
    {"NeverSSL", "http://neverssl.com/", "N", "#30a14e"},
    {"Primeiro site", "http://info.cern.ch/hypertext/WWW/TheProject.html", "C", "#0a84ff"},
    {"NPR Texto", "https://text.npr.org/", "n", "#d62021"},
    {"CNN Lite", "https://lite.cnn.com/", "C", "#b31010"},
    {"68k.news", "http://68k.news/", "6", "#8e44ad"},
    {"FrogFind", "http://frogfind.com/", "F", "#2ba84a"},
    {"Exemplo local", "file:///Users/Visitante/Documentos/Exemplo.html", "\xE2\x97\x86", "#0fa3b1"},
    {"Teste de JavaScript", "file:///Users/Visitante/Documentos/js.html", "JS", "#e0a800"},
    {"Ajuda do mOS", "about:ajuda", "?", "#ff9f0a"},
};

/* ============================================================ histórico global, favoritos do usuário e downloads
 * Gravados em ~/Biblioteca/Horizonte (historico.tsv, favoritos.tsv), uma entrada por linha:
 *   H\t<url>\t<título>\t<aaaa-mm-dd hh:mm:ss>      F\t<url>\t<título> */
#define GH_MAX 400
#define UF_MAX 64
#define DL_MAX 32
typedef struct { char *url; char title[120]; datetime_t when; } ghent_t;
typedef struct { char *url; char title[120]; } ufav_t;
typedef struct { char name[128]; char path[300]; char *url; u32 size; datetime_t when; } dlent_t;
static ghent_t gh[GH_MAX];
static int ngh;
static ufav_t uf[UF_MAX];
static int nuf;
static dlent_t dl[DL_MAX];
static int ndl;
static bool hz_loaded;

static bool hz_hist_skip(const char *url) {
    return !url || !*url || !strncmp(url, "about:", 6) || !strncmp(url, "view-source:", 12) || !strncmp(url, "data:", 5) ||
           strlen(url) > 2048;
}

static void hz_save(void) {
    sbuf_t b = {0};
    sb_puts(&b, "# mOS Horizonte: histórico 1\n");
    for (int i = 0; i < ngh; i++) {
        char tt[120];
        kit_field(tt, sizeof tt, gh[i].title);
        datetime_t *w = &gh[i].when;
        sb_printf(&b, "H\t%s\t%s\t%04d-%02d-%02d %02d:%02d:%02d\n", gh[i].url, tt, w->year, w->month, w->day, w->hour, w->minute, w->second);
    }
    char p[200];
    kit_save(kit_lib("Horizonte", "historico.tsv", p, sizeof p), &b);
    sb_puts(&b, "# mOS Horizonte: favoritos 1\n");
    for (int i = 0; i < nuf; i++) {
        char tt[120];
        kit_field(tt, sizeof tt, uf[i].title);
        sb_printf(&b, "F\t%s\t%s\n", uf[i].url, tt);
    }
    kit_save(kit_lib("Horizonte", "favoritos.tsv", p, sizeof p), &b);
}

static void hz_load_file(const char *file) {
    char p[200];
    char *buf = kit_read(kit_lib("Horizonte", file, p, sizeof p), NULL);
    if (!buf) return;
    char *cur = buf, *ln;
    while ((ln = kit_line(&cur))) {
        char *f[4];
        int n = kit_split(ln, f, 4);
        if (n >= 3 && !strcmp(f[0], "H") && ngh < GH_MAX && !hz_hist_skip(f[1])) {
            ghent_t *e = &gh[ngh];
            e->url = strdup(f[1]);
            if (!e->url) continue;
            strncpy(e->title, f[2], sizeof e->title - 1);
            memset(&e->when, 0, sizeof e->when);
            if (n >= 4) {
                int y = 0, mo = 0, d = 0, h = 0, mi = 0, se = 0;
                const char *q = f[3];
                y = (int)strtol(q, (char **)&q, 10); if (*q == '-') q++;
                mo = (int)strtol(q, (char **)&q, 10); if (*q == '-') q++;
                d = (int)strtol(q, (char **)&q, 10); if (*q == ' ') q++;
                h = (int)strtol(q, (char **)&q, 10); if (*q == ':') q++;
                mi = (int)strtol(q, (char **)&q, 10); if (*q == ':') q++;
                se = (int)strtol(q, (char **)&q, 10);
                e->when.year = y; e->when.month = mo; e->when.day = d; e->when.hour = h; e->when.minute = mi; e->when.second = se;
            }
            ngh++;
        } else if (n >= 2 && !strcmp(f[0], "F") && nuf < UF_MAX && f[1][0]) {
            uf[nuf].url = strdup(f[1]);
            if (!uf[nuf].url) continue;
            strncpy(uf[nuf].title, n >= 3 ? f[2] : f[1], sizeof uf[nuf].title - 1);
            nuf++;
        }
    }
    kfree(buf);
}

static void hz_load(void) {
    if (hz_loaded) return;
    hz_loaded = true;
    hz_load_file("historico.tsv");
    hz_load_file("favoritos.tsv");
}

/* a página foi aberta (navegação nova, não voltar/avançar nem recarregar) */
static void gh_add(const char *url, const char *title) {
    if (hz_hist_skip(url)) return;
    hz_load();
    if (ngh && !strcmp(gh[ngh - 1].url, url)) {
        rtc_now(&gh[ngh - 1].when);
        if (title && *title) strncpy(gh[ngh - 1].title, title, sizeof gh[ngh - 1].title - 1);
        hz_save();
        return;
    }
    char *u = strdup(url);
    if (!u) return;
    if (ngh == GH_MAX) {
        kfree(gh[0].url);
        memmove(gh, gh + 1, sizeof(ghent_t) * (GH_MAX - 1));
        ngh--;
    }
    ghent_t *e = &gh[ngh++];
    memset(e, 0, sizeof *e);
    e->url = u;
    if (title) strncpy(e->title, title, sizeof e->title - 1);
    rtc_now(&e->when);
    hz_save();
}

/* o título chegou depois (scripts, <title> tardio): corrige a entrada mais recente da URL */
static void gh_title(const char *url, const char *title) {
    if (!title || !*title || hz_hist_skip(url)) return;
    for (int i = ngh - 1; i >= 0 && i >= ngh - 16; i--)
        if (!strcmp(gh[i].url, url)) {
            if (strncmp(gh[i].title, title, sizeof gh[i].title - 1)) { strncpy(gh[i].title, title, sizeof gh[i].title - 1); hz_save(); }
            return;
        }
}

static void gh_clear(void) {
    for (int i = 0; i < ngh; i++) kfree(gh[i].url);
    ngh = 0;
    hz_save();
}

static int uf_find(const char *url) {
    hz_load();
    for (int i = 0; i < nuf; i++) if (!strcmp(uf[i].url, url)) return i;
    return -1;
}

static void uf_remove(int i) {
    if (i < 0 || i >= nuf) return;
    kfree(uf[i].url);
    memmove(uf + i, uf + i + 1, sizeof(ufav_t) * (usize)(nuf - i - 1));
    nuf--;
    hz_save();
}

/* ⌘D: põe a página nos favoritos, ou tira se já está; devolve true se ficou */
static bool uf_toggle(const char *url, const char *title) {
    int i = uf_find(url);
    if (i >= 0) { uf_remove(i); return false; }
    if (nuf >= UF_MAX || hz_hist_skip(url)) return false;
    uf[nuf].url = strdup(url);
    if (!uf[nuf].url) return false;
    memset(uf[nuf].title, 0, sizeof uf[nuf].title);
    strncpy(uf[nuf].title, title && *title ? title : url, sizeof uf[nuf].title - 1);
    nuf++;
    hz_save();
    return true;
}

static int hexv(int c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1; }

/* valor de um parâmetro da consulta (?a=b&c=d), decodificado (%XX e +) */
static bool url_param(const char *url, const char *key, char *out, int cap) {
    const char *q = strchr(url, '?');
    if (!q || cap <= 0) return false;
    int kl = (int)strlen(key);
    for (q++; *q;) {
        const char *amp = strchr(q, '&');
        int seg = amp ? (int)(amp - q) : (int)strlen(q);
        if (seg >= kl && !strncmp(q, key, (usize)kl) && (seg == kl || q[kl] == '=')) {
            const char *v = q + kl + (seg > kl ? 1 : 0);
            int n = 0;
            for (const char *e = q + seg; v < e && n < cap - 1; v++) {
                if (*v == '+') out[n++] = ' ';
                else if (*v == '%' && v + 2 < e && hexv(v[1]) >= 0 && hexv(v[2]) >= 0) {
                    out[n++] = (char)(hexv(v[1]) * 16 + hexv(v[2]));
                    v += 2;
                } else out[n++] = *v;
            }
            out[n] = 0;
            return true;
        }
        if (!amp) break;
        q = amp + 1;
    }
    return false;
}

static bool ci_contains(const char *hay, const char *needle) {
    int nl = (int)strlen(needle);
    if (!nl) return true;
    for (; *hay; hay++) if (!strncasecmp(hay, needle, (usize)nl)) return true;
    return false;
}

static const char *const hz_wday[7] = {"domingo", "segunda-feira", "terça-feira", "quarta-feira", "quinta-feira", "sexta-feira", "sábado"};

/* dia da semana pela data (Sakamoto), 0 = domingo */
static int weekday_of(int y, int m, int d) {
    static const int t[] = {0, 3, 2, 5, 0, 3, 5, 1, 4, 6, 2, 4};
    if (m < 1 || m > 12) return 0;
    if (m < 3) y -= 1;
    return (y + y / 4 - y / 100 + y / 400 + t[m - 1] + d) % 7;
}

static void about_page_head(sbuf_t *s, const char *title) {
    const char *bg, *fg, *sub, *card, *line;
    about_colors(&bg, &fg, &sub, &card, &line);
    sb_printf(s, "<!DOCTYPE html><html><head><meta charset=utf-8><title>%s</title><style>"
                 "body{margin:0;background:%s;color:%s;font-family:sans-serif}"
                 ".wrap{max-width:820px;margin:0 auto;padding:36px 30px 50px}"
                 "h1{font-size:24px;font-weight:bold;margin:0 0 18px}"
                 "h2{font-size:14px;font-weight:600;margin:24px 0 8px;color:%s}"
                 ".card{background:%s;border-radius:10px;border:1px solid %s;padding:4px 0}"
                 ".it{padding:7px 16px;font-size:13px;border-bottom:1px solid %s}"
                 ".it a{color:%s;text-decoration:none}"
                 ".hr{color:%s;font-size:12px;display:inline-block;width:52px}"
                 ".host{color:%s;font-size:12px;margin-left:8px}"
                 ".act{font-size:12px;color:#0a84ff;text-decoration:none;margin-left:10px}"
                 ".vazio{color:%s;font-size:14px;padding:30px 0}"
                 "form{margin:0 0 10px}"
                 "</style></head><body><div class=wrap>",
              title, bg, fg, sub, card, line, line, fg, sub, sub, sub);
}

static void gen_historico(sbuf_t *s, const char *url) {
    hz_load();
    char q[128] = "";
    url_param(url, "q", q, sizeof q);
    about_page_head(s, "Histórico");
    sb_puts(s, "<h1>Histórico</h1><form action=\"about:historico\" method=get><input type=search name=q size=40 placeholder=\"Buscar no histórico\" value=\"");
    sb_html(s, q);
    sb_puts(s, "\"> <input type=submit value=\"Buscar\"> <a class=act href=\"about:historico?limpar=1\">Limpar Histórico…</a>"
               " <a class=act href=\"about:dados\">Dados de Sites…</a></form>");
    int shown = 0, ly = -1, lm = -1, ld = -1;
    datetime_t now;
    rtc_now(&now);
    for (int i = ngh - 1; i >= 0; i--) {
        ghent_t *e = &gh[i];
        if (q[0] && !ci_contains(e->url, q) && !ci_contains(e->title, q)) continue;
        if (e->when.year != ly || e->when.month != lm || e->when.day != ld) {
            if (shown) sb_puts(s, "</div>");
            ly = e->when.year; lm = e->when.month; ld = e->when.day;
            if (ly == now.year && lm == now.month && ld == now.day) sb_puts(s, "<h2>Hoje</h2>");
            else if (ly > 0 && lm >= 1 && lm <= 12) sb_printf(s, "<h2>%s, %d de %s de %d</h2>", hz_wday[weekday_of(ly, lm, ld)], ld, kit_month[lm - 1], ly);
            else sb_puts(s, "<h2>Antes</h2>");
            sb_puts(s, "<div class=card>");
        }
        char host[128];
        sb_printf(s, "<div class=it><span class=hr>%02d:%02d</span><a href=\"", e->when.hour, e->when.minute);
        sb_html(s, e->url);
        sb_puts(s, "\">");
        sb_html(s, e->title[0] ? e->title : e->url);
        sb_puts(s, "</a>");
        if (url_host(e->url, host, sizeof host)) { sb_puts(s, "<span class=host>"); sb_html(s, host); sb_puts(s, "</span>"); }
        sb_puts(s, "</div>");
        shown++;
    }
    if (shown) sb_puts(s, "</div>");
    else sb_puts(s, q[0] ? "<p class=vazio>Nenhuma página do histórico corresponde à busca.</p>" : "<p class=vazio>O histórico está vazio.</p>");
    sb_puts(s, "</div></body></html>");
}

static void fmt_size(char *out, int n, u64 b) {
    if (b < 1024) snprintf(out, n, "%u bytes", (u32)b);
    else if (b < 1024 * 1024) snprintf(out, n, "%u KB", (u32)((b + 512) / 1024));
    else snprintf(out, n, "%u,%u MB", (u32)(b / (1024 * 1024)), (u32)(b % (1024 * 1024) * 10 / (1024 * 1024)));
}

/* about:dados — "Gerenciar Dados de Sites" do Safari: os domínios com cookie no pote do sistema; remover um ou todos */
static void gen_dados(sbuf_t *s, const char *url) {
    char arg[128];
    if (url_param(url, "remover", arg, sizeof arg) && arg[0]) cookie_clear_domain(arg);
    if (url_param(url, "todos", arg, sizeof arg)) cookie_clear_all();
    cookies_sync();
    about_page_head(s, "Dados de Sites");
    sb_puts(s, "<h1>Dados de Sites</h1><p>Estes sites guardaram cookies no mOS. Remover os dados de um site encerra as sessões "
               "abertas nele. <a class=act href=\"about:dados?todos=1\">Remover Todos</a></p>");
    static char doms[256][128];
    int n = cookie_domains(doms, 256, cookie_now());
    if (!n) sb_puts(s, "<p class=vazio>Nenhum site guardou dados.</p>");
    else {
        sb_printf(s, "<h2>%d site%s · %d cookie%s</h2><div class=card>", n, n == 1 ? "" : "s", cookie_count(), cookie_count() == 1 ? "" : "s");
        for (int i = 0; i < n; i++) {
            sb_puts(s, "<div class=it><span>");
            sb_html(s, doms[i]);
            sb_puts(s, "</span><a class=rm href=\"about:dados?remover=");
            sb_html(s, doms[i]);
            sb_puts(s, "\">remover</a></div>");
        }
        sb_puts(s, "</div>");
    }
    sb_puts(s, "</div></body></html>");
}

static void gen_downloads(sbuf_t *s) {
    about_page_head(s, "Downloads");
    sb_puts(s, "<h1>Downloads</h1>");
    if (!ndl) sb_puts(s, "<p class=vazio>Nenhum arquivo baixado nesta sessão.</p>");
    else {
        sb_puts(s, "<div class=card>");
        for (int i = ndl - 1; i >= 0; i--) {
            dlent_t *e = &dl[i];
            char sz[32];
            fmt_size(sz, sizeof sz, e->size);
            sb_puts(s, "<div class=it><a href=\"file://");
            sb_html(s, e->path);
            sb_puts(s, "\"><b>");
            sb_html(s, e->name);
            sb_printf(s, "</b></a><span class=host>%s &middot; %02d:%02d</span>", sz, e->when.hour, e->when.minute);
            if (e->url) { sb_puts(s, "<div class=host style=\"margin:2px 0 0 0\">"); sb_html(s, e->url); sb_puts(s, "</div>"); }
            sb_puts(s, "</div>");
        }
        sb_puts(s, "</div>");
    }
    sb_printf(s, "<p style=\"font-size:13px\"><a class=act style=\"margin:0\" href=\"file://%s/\">Abrir a pasta Downloads</a></p></div></body></html>",
              home_sub("/Downloads"));
}

/* resposta que o navegador não exibe: vai para ~/Downloads */
static bool is_download(http_req_t *r, char *fname, int cap) {
    fname[0] = 0;
    const char *h = r->headers;
    bool attach = false;
    for (const char *p = h; p && *p;) {
        const char *e = strstr(p, "\r\n");
        int l = e ? (int)(e - p) : (int)strlen(p);
        if (l > 20 && !strncasecmp(p, "content-disposition:", 20)) {
            char v[300];
            int vl = MIN(l - 20, (int)sizeof v - 1);
            memcpy(v, p + 20, (usize)vl);
            v[vl] = 0;
            if (ci_contains(v, "attachment")) attach = true;
            const char *fn = strstr(v, "filename=");
            if (fn) {
                fn += 9;
                bool qt = *fn == '"';
                if (qt) fn++;
                int k = 0;
                while (*fn && k < cap - 1 && (qt ? *fn != '"' : (*fn != ';' && *fn != ' '))) fname[k++] = *fn++;
                fname[k] = 0;
            }
        }
        if (!e) break;
        p = e + 2;
    }
    if (attach) return true;
    const char *ct = r->content_type;
    if (!ct[0] || !strncasecmp(ct, "text/", 5) || !strncasecmp(ct, "image/", 6)) return false;
    static const char *const show[] = {"application/json", "application/javascript", "application/x-javascript", "application/xml",
                                       "application/xhtml", "application/rss+xml", "application/atom+xml", "application/ld+json",
                                       "application/manifest+json", "application/ecmascript"};
    for (u32 i = 0; i < ARRAY_LEN(show); i++) if (!strncasecmp(ct, show[i], strlen(show[i]))) return false;
    /* tipo errado em página HTML: olha o começo do corpo */
    if (r->body && r->body_len) {
        const u8 *b = r->body;
        u32 n = r->body_len, i = 0;
        if (n >= 3 && b[0] == 0xEF && b[1] == 0xBB && b[2] == 0xBF) i = 3;
        while (i < n && (b[i] == ' ' || b[i] == '\n' || b[i] == '\r' || b[i] == '\t')) i++;
        if (n - i >= 5 && (!strncasecmp((const char *)b + i, "<!doc", 5) || !strncasecmp((const char *)b + i, "<html", 5))) return false;
    }
    return true;
}

/* grava o corpo em ~/Downloads/<nome> sem sobrescrever ("nome 2.ext"); devolve a entrada da lista */
static dlent_t *save_download(const char *url, const u8 *data, u32 len, const char *given) {
    char name[128];
    if (given && *given) { snprintf(name, sizeof name, "%s", given); }
    else {
        char path[300];
        const char *p = strstr(url, "://");
        p = p ? strchr(p + 3, '/') : NULL;
        int k = 0;
        if (p) for (; p[k] && p[k] != '?' && p[k] != '#' && k < (int)sizeof path - 1; k++) path[k] = p[k];
        path[k] = 0;
        char dec[300];
        url_decode_path(path, dec, sizeof dec);
        const char *sl = strrchr(dec, '/');
        snprintf(name, sizeof name, "%s", sl && sl[1] ? sl + 1 : "download");
    }
    for (char *c = name; *c; c++) if (*c == '/' || *c == '\\' || *c == ':' || (u8)*c < 32) *c = '_';
    if (!strcmp(name, ".") || !strcmp(name, "..")) strcpy(name, "download");
    char dir[200];
    snprintf(dir, sizeof dir, "%s", home_sub("/Downloads"));
    vfs_mkdir(dir);
    char full[300];
    snprintf(full, sizeof full, "%s/%s", dir, name);
    for (int n = 2; vfs_lookup(full) && n < 1000; n++) {
        char base[128], ext[32] = "";
        snprintf(base, sizeof base, "%s", name);
        char *dot = strrchr(base, '.');
        if (dot && dot != base) { snprintf(ext, sizeof ext, "%s", dot); *dot = 0; }
        snprintf(full, sizeof full, "%s/%s %d%s", dir, base, n, ext);
    }
    if (!vfs_write_file(full, data, len)) return NULL;
    if (ndl == DL_MAX) { kfree(dl[0].url); memmove(dl, dl + 1, sizeof(dlent_t) * (DL_MAX - 1)); ndl--; }
    dlent_t *e = &dl[ndl++];
    memset(e, 0, sizeof *e);
    const char *sl = strrchr(full, '/');
    snprintf(e->name, sizeof e->name, "%s", sl ? sl + 1 : full);
    snprintf(e->path, sizeof e->path, "%s", full);
    e->url = strdup(url);
    e->size = len;
    rtc_now(&e->when);
    return e;
}

static void gen_inicio(sbuf_t *s) {
    const char *bg, *fg, *sub, *card, *line;
    about_colors(&bg, &fg, &sub, &card, &line);
    sb_printf(s, "<!DOCTYPE html><html><head><meta charset=utf-8><title>Favoritos</title><style>"
                 "body{margin:0;background:%s;color:%s;font-family:sans-serif}"
                 ".wrap{max-width:780px;margin:0 auto;padding:46px 30px 40px}"
                 "h1{font-size:26px;font-weight:bold;margin:0 0 4px}"
                 ".sub{color:%s;font-size:14px;margin:0 0 26px}"
                 ".grid{text-align:left;margin:0 -8px}"
                 "a.t{display:inline-block;width:106px;margin:0 8px 18px;text-align:center;text-decoration:none;color:%s;vertical-align:top}"
                 ".ic{display:block;width:72px;height:72px;margin:0 auto 8px;border-radius:16px;color:#ffffff;font-size:34px;font-weight:bold;line-height:72px;box-shadow:0 2px 6px rgba(0,0,0,.25)}"
                 ".lb{display:block;font-size:12px;line-height:1.3}"
                 "span.t{display:inline-block;width:106px;margin:0 8px 18px;text-align:center;vertical-align:top}"
                 ".rm{display:block;font-size:11px;color:#8e8e93;text-decoration:none;margin-top:2px}"
                 "h2{font-size:15px;font-weight:600;margin:26px 0 10px;color:%s}"
                 ".card{background:%s;border-radius:12px;padding:16px 18px;border:1px solid %s}"
                 ".card p{margin:0 0 8px;font-size:13px;line-height:1.5;color:%s}"
                 ".card a{color:#0a84ff;text-decoration:none}"
                 "form{margin:0 0 30px}"
                 ".foot{margin-top:34px;font-size:12px;color:%s;text-align:center}"
                 "</style></head><body><div class=wrap>",
              bg, fg, sub, fg, fg, card, line, sub, sub);
    sb_printf(s, "<h1>Favoritos</h1><p class=sub>Bem-vindo ao Horizonte, o navegador do mOS.</p>"
                 "<form action=\"" SEARCH_URL "\" method=get><input type=search name=q size=48 placeholder=\"Pesquisar com DuckDuckGo\"> "
                 "<input type=submit value=\"Buscar\"></form><div class=grid>");
    for (u32 i = 0; i < ARRAY_LEN(favs); i++)
        sb_printf(s, "<a class=t href=\"%s\"><span class=ic style=\"background:%s\">%s</span><span class=lb>%s</span></a>",
                  favs[i].url, favs[i].color, favs[i].letter, favs[i].name);
    hz_load();
    if (nuf) {
        static const char *const cores[] = {"#0a84ff", "#30a14e", "#ff9f0a", "#bf5af2", "#ff375f", "#5e5ce6", "#64d2ff", "#ac8e68"};
        sb_puts(s, "</div><h2>Seus favoritos</h2><div class=grid>");
        for (int i = 0; i < nuf; i++) {
            const char *tt = uf[i].title[0] ? uf[i].title : uf[i].url;
            u32 h = 5381;
            for (const char *c = uf[i].url; *c; c++) h = h * 33 + (u8)*c;
            char let[8] = "?";
            if ((u8)tt[0] < 0x80 && tt[0]) { let[0] = (char)toupper(tt[0]); let[1] = 0; }
            else if (tt[0]) { int k = 1; while (k < 4 && ((u8)tt[k] & 0xC0) == 0x80) k++; memcpy(let, tt, (usize)k); let[k] = 0; }
            sb_puts(s, "<span class=t><a class=t style=\"margin:0\" href=\"");
            sb_html(s, uf[i].url);
            sb_printf(s, "\"><span class=ic style=\"background:%s\">", cores[h % ARRAY_LEN(cores)]);
            sb_html(s, let);
            sb_puts(s, "</span><span class=lb>");
            sb_html(s, tt);
            sb_printf(s, "</span></a><a class=rm href=\"about:inicio?remover=%d\">remover</a></span>", i);
        }
    }
    sb_printf(s, "</div><h2>Dicas</h2><div class=card>"
                 "<p>Digite um endereço ou palavras na barra no topo e tecle <b>Return</b>. Palavras soltas viram uma busca no DuckDuckGo.</p>"
                 "<p><b>⌘T</b> abre uma nova aba, <b>⌘L</b> vai para a barra de endereços, <b>⌘[</b> e <b>⌘]</b> voltam e avançam, "
                 "<b>⌘+</b> e <b>⌘−</b> ajustam o zoom. <b>⌘F</b> busca na página, <b>⌘D</b> guarda a página nos favoritos, "
                 "<b>⌘Y</b> mostra o <a href=\"about:historico\">histórico</a> e <b>⌥⌘U</b>, o código-fonte.</p>"
                 "<p>O Horizonte executa JavaScript com o motor Brisa (desative em Visualizar &rsaquo; Ativar JavaScript); sites leves funcionam melhor. "
                 "Arquivos locais abrem com <a href=\"file:///Users/Visitante/\">file:///Users/Visitante/</a>.</p></div>"
                 "<p class=foot>Horizonte 1.0 &middot; motor web do mOS escrito do zero</p></div></body></html>");
}

static void gen_ajuda(sbuf_t *s) {
    const char *bg, *fg, *sub, *card, *line;
    about_colors(&bg, &fg, &sub, &card, &line);
    sb_printf(s, "<!DOCTYPE html><html><head><meta charset=utf-8><title>Ajuda do mOS</title><style>"
                 "body{margin:0;background:%s;color:%s;font-family:sans-serif;line-height:1.5}"
                 ".wrap{max-width:760px;margin:0 auto;padding:40px 30px 50px}"
                 ".hero{background:linear-gradient(#3d8bfd,#1d5fd0);color:white;border-radius:14px;padding:22px 26px;margin-bottom:26px}"
                 ".hero h1{font-size:28px;margin:0 0 4px;font-weight:bold}.hero p{margin:0;font-size:14px;color:#e8f0ff}"
                 "h2{font-size:18px;font-weight:600;margin:28px 0 10px;padding-bottom:6px;border-bottom:1px solid %s}"
                 "p,li{font-size:14px}ul{padding-left:22px;margin:8px 0}li{margin:0 0 4px}"
                 "table{border-collapse:collapse;width:100%%;font-size:13px;background:%s;border-radius:10px}"
                 "td,th{padding:7px 12px;border-bottom:1px solid %s;text-align:left;vertical-align:top}"
                 "th{color:%s;font-weight:600;font-size:12px}"
                 "kbd{font-family:monospace;background:%s;border:1px solid %s;border-radius:4px;padding:0 5px;font-size:12px}"
                 "a{color:#0a84ff;text-decoration:none}.note{color:%s;font-size:13px}"
                 "</style></head><body><div class=wrap>",
              bg, fg, line, card, line, sub, card, line, sub);
    sb_puts(s, "<div class=hero><h1>Ajuda do mOS</h1><p>Um sistema operacional de brinquedo, feito do zero, com cara de Mojave.</p></div>"
               "<h2>Primeiros passos</h2><ul>"
               "<li>O <b>Dock</b>, embaixo, abre os aplicativos. Um ponto sob o ícone indica que o app está aberto.</li>"
               "<li>A <b>barra de menus</b> mostra os menus do app em primeiro plano. O logotipo <b>m</b> traz Sobre, Preferências, aparência clara/escura, reiniciar e desligar.</li>"
               "<li>Use <kbd>⌘ Espaço</kbd> para a <b>Busca</b>: encontre apps, arquivos e faça contas rápidas.</li>"
               "<li>Arraste janelas pela barra de título; redimensione pelas bordas; os botões coloridos fecham, minimizam e ampliam.</li></ul>"
               "<h2>Aplicativos</h2><table><tr><th>App</th><th>Para que serve</th></tr>"
               "<tr><td><b>Arquivos</b></td><td>Navega pelas pastas (Documentos, Imagens, Downloads...), cria pastas e move itens para a Lixeira.</td></tr>"
               "<tr><td><b>Horizonte</b></td><td>Navegador web com abas, histórico, formulários, imagens PNG/JPEG/GIF e páginas locais.</td></tr>"
               "<tr><td><b>Terminal</b></td><td>Shell com comandos como <kbd>ls</kbd>, <kbd>cd</kbd>, <kbd>cat</kbd>, <kbd>ping</kbd> e <kbd>help</kbd>.</td></tr>"
               "<tr><td><b>Notas</b> e <b>Editor de Texto</b></td><td>Anotações rápidas e edição de arquivos de texto.</td></tr>"
               "<tr><td><b>Calculadora</b> e <b>Calendário</b></td><td>Contas do dia a dia e o mês atual.</td></tr>"
               "<tr><td><b>Música</b></td><td>Sintetizador com piano e melodias clássicas.</td></tr>"
               "<tr><td><b>Campo Minado</b></td><td>O jogo clássico.</td></tr>"
               "<tr><td><b>Visualizador</b></td><td>Abre imagens PNG, JPEG, GIF, BMP e PPM.</td></tr>"
               "<tr><td><b>Monitor de Atividade</b> e <b>Console</b></td><td>Uso de CPU/memória e mensagens do sistema.</td></tr>"
               "<tr><td><b>Preferências do Sistema</b></td><td>Aparência, cor de destaque, Dock, som, rede, data e hora.</td></tr></table>"
               "<h2>Atalhos do sistema</h2><table><tr><th>Teclas</th><th>Ação</th></tr>"
               "<tr><td><kbd>⌘ Espaço</kbd></td><td>Abrir a Busca</td></tr>"
               "<tr><td><kbd>⌘ Q</kbd></td><td>Encerrar o aplicativo</td></tr>"
               "<tr><td><kbd>⌘ W</kbd> / <kbd>⌘ M</kbd> / <kbd>⌘ H</kbd></td><td>Fechar, minimizar ou ocultar janelas</td></tr>"
               "<tr><td><kbd>⌘ Tab</kbd></td><td>Alternar entre aplicativos</td></tr>"
               "<tr><td><kbd>⌘ ,</kbd></td><td>Preferências</td></tr>"
               "<tr><td><kbd>⌥ ⌘ ⎋</kbd></td><td>Forçar encerramento</td></tr></table>"
               "<h2>Atalhos do Horizonte</h2><table><tr><th>Teclas</th><th>Ação</th></tr>"
               "<tr><td><kbd>⌘ T</kbd> / <kbd>⌘ W</kbd></td><td>Nova aba / fechar aba</td></tr>"
               "<tr><td><kbd>⌘ L</kbd></td><td>Ir para a barra de endereços</td></tr>"
               "<tr><td><kbd>⌘ R</kbd></td><td>Recarregar a página</td></tr>"
               "<tr><td><kbd>⌘ [</kbd> / <kbd>⌘ ]</kbd></td><td>Voltar / avançar</td></tr>"
               "<tr><td><kbd>⌘ +</kbd> / <kbd>⌘ −</kbd> / <kbd>⌘ 0</kbd></td><td>Zoom maior, menor e tamanho real</td></tr>"
               "<tr><td><kbd>Espaço</kbd>, <kbd>PgUp</kbd>, <kbd>PgDn</kbd>, setas</td><td>Rolar a página</td></tr></table>"
               "<p class=note>No mOS, a tecla <kbd>⌘</kbd> é a tecla Windows; <kbd>Ctrl</kbd> também funciona no Horizonte.</p>"
               "<h2>Sobre o Horizonte</h2><p>O motor web foi escrito do zero: tokenizador HTML5 tolerante, CSS com cascata e seletores, "
               "layout de blocos, linhas e tabelas, e decodificadores próprios de PNG (com inflate), JPEG e GIF. "
               "O motor JavaScript Brisa (interpretador, coletor de lixo, DOM e eventos) também foi escrito do zero; "
               "quando ele está desativado, o conteúdo de <code>&lt;noscript&gt;</code> é exibido.</p>"
               "<p>Experimente o <a href=\"file:///Users/Visitante/Documentos/Exemplo.html\">documento de exemplo</a> ou volte aos "
               "<a href=\"about:inicio\">Favoritos</a>.</p></div></body></html>");
}

static void gen_error(sbuf_t *s, const char *url, const char *msg, const char *detail) {
    const char *bg, *fg, *sub, *card, *line;
    about_colors(&bg, &fg, &sub, &card, &line);
    sb_printf(s, "<!DOCTYPE html><html><head><meta charset=utf-8><title>Falha ao abrir a página</title><style>"
                 "body{margin:0;background:%s;color:%s;font-family:sans-serif;text-align:center}"
                 ".box{max-width:560px;margin:0 auto;padding:90px 24px 40px}"
                 ".ic{display:block;width:76px;height:76px;margin:0 auto 24px;border-radius:38px;background:#ff9f0a;color:#ffffff;font-size:46px;font-weight:bold;line-height:76px}"
                 "h1{font-size:23px;font-weight:600;margin:0 0 12px}"
                 "p{color:%s;font-size:14px;line-height:1.5;margin:0 0 6px}"
                 ".url{font-size:12px;color:%s;margin-top:10px}"
                 "a.btn{display:inline-block;margin-top:24px;padding:7px 20px;border-radius:7px;background:#0a84ff;color:#ffffff;text-decoration:none;font-size:14px;font-weight:500}"
                 "</style></head><body><div class=box><span class=ic>!</span><h1>O Horizonte não consegue abrir a página</h1><p>",
              bg, fg, sub, sub);
    sb_html(s, msg);
    sb_puts(s, "</p>");
    if (detail && *detail) { sb_puts(s, "<p>Detalhes: "); sb_html(s, detail); sb_puts(s, "</p>"); }
    sb_puts(s, "<p class=url>");
    sb_html(s, url);
    sb_puts(s, "</p><a class=btn href=\"");
    sb_html(s, url);
    sb_puts(s, "\">Tentar Novamente</a></div></body></html>");
}

/* ============================================================ utilidades */
static int b64v(int c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+' || c == '-') return 62;
    if (c == '/' || c == '_') return 63;
    return -1;
}

/* decodifica uma URL data:; devolve bytes (kmalloc) e o tipo MIME */
static u8 *data_url(const char *url, usize *len, char *mime, int mcap) {
    const char *p = url + 5;
    const char *comma = strchr(p, ',');
    if (!comma) return NULL;
    bool b64 = false;
    int k = 0;
    for (const char *q = p; q < comma && k < mcap - 1; q++) {
        if (*q == ';') { if (!strncmp(q, ";base64", 7)) b64 = true; break; }
        mime[k++] = (char)tolower(*q);
    }
    mime[k] = 0;
    if (!k) strcpy(mime, "text/plain");
    const char *s = comma + 1;
    usize n = strlen(s);
    u8 *out = kmalloc(n + 1);
    if (!out) return NULL;
    usize o = 0;
    if (b64) {
        u32 acc = 0;
        int bits = 0;
        for (usize i = 0; i < n; i++) {
            int v = b64v(s[i]);
            if (s[i] == '%' && i + 2 < n) { i += 2; continue; }
            if (v < 0) continue;
            acc = acc << 6 | (u32)v;
            bits += 6;
            if (bits >= 8) { bits -= 8; out[o++] = (u8)(acc >> bits); }
        }
    } else {
        char tmp[2048];
        url_decode_path(s, tmp, sizeof tmp);
        o = strlen(tmp);
        memcpy(out, tmp, o);
    }
    out[o] = 0;
    *len = o;
    return out;
}

static bool is_image_name(const char *n) {
    const char *e = vfs_ext(n);
    return !strcasecmp(e, "png") || !strcasecmp(e, "jpg") || !strcasecmp(e, "jpeg") || !strcasecmp(e, "gif") || !strcasecmp(e, "bmp") || !strcasecmp(e, "ppm") || !strcasecmp(e, "webp");
}

static void tab_set_doc(tab_t *t, doc_t *d) {
    css_cancel(t);
    if (t->js) { js_page_free(t->js); t->js = NULL; }
    if (t->doc) doc_free(t->doc);
    t->doc = d;
    t->pw_filled = false;
    t->img_dirty = false;
    if (d) {
        d->zoom = t->zoom;
        strncpy(t->title, d->title, sizeof t->title - 1);
        t->title[sizeof t->title - 1] = 0;
    }
}

static doc_t *doc_from_html(const u8 *data, usize n, const char *url, const char *ctype) {
    char cs[40] = "";
    if (ctype) {
        const char *c = strstr(ctype, "charset=");
        if (c) { c += 8; int k = 0; while (*c && *c != ';' && *c != ' ' && k < 39) { if (*c != '"') cs[k++] = *c; c++; } cs[k] = 0; }
    }
    if (!cs[0]) html_sniff_charset(data, n, cs, sizeof cs);
    usize ulen;
    char *u = charset_to_utf8(data, n, cs, &ulen);
    if (!u) return NULL;
    doc_t *d = doc_parse_mime(u, ulen, url, ctype);
    kfree(u);
    return d;
}

static doc_t *doc_from_text(const u8 *data, usize n, const char *url, const char *title) {
    sbuf_t s = {0};
    sb_puts(&s, "<html><head><title>");
    sb_html(&s, title);
    sb_puts(&s, "</title></head><body style=\"margin:18px 24px\"><pre style=\"white-space:pre-wrap;font-size:13px;margin:0\">");
    usize ulen;
    char *u = charset_to_utf8(data, n, NULL, &ulen);
    if (u) {
        for (usize i = 0; i < ulen; i++) {
            char c = u[i];
            if (c == '&') sb_puts(&s, "&amp;");
            else if (c == '<') sb_puts(&s, "&lt;");
            else sb_putc(&s, c);
        }
        kfree(u);
    }
    sb_puts(&s, "</pre></body></html>");
    doc_t *d = doc_parse(s.p ? s.p : "", (usize)s.len, url);
    sb_free(&s);
    return d;
}

static doc_t *doc_from_image(const u8 *data, usize n, const char *url, const char *name) {
    surface_t *img = image_decode(data, n);
    sbuf_t s = {0};
    sb_puts(&s, "<html><head><title>");
    sb_html(&s, name);
    if (img) sb_printf(&s, " (%d×%d pixels)", img->w, img->h);
    sb_printf(&s, "</title></head><body style=\"margin:0;background:%s;text-align:center\">", T.dark ? "#1e1e1e" : "#f0f0f0");
    if (img) { sb_puts(&s, "<img style=\"max-width:100%\" src=\""); sb_html(&s, url); sb_puts(&s, "\">"); }
    else sb_puts(&s, "<p style=\"padding:60px;color:#888\">Formato de imagem não suportado.</p>");
    sb_puts(&s, "</body></html>");
    doc_t *d = doc_parse(s.p ? s.p : "", (usize)s.len, url);
    sb_free(&s);
    if (d && img) {
        img_t *im = kcalloc(1, sizeof(img_t));
        if (im) {
            strncpy(im->url, url, sizeof im->url - 1);
            im->state = IMG_OK;
            im->surf = img;
            d->images = im;
            d->nimages = 1;
        } else surface_free(img);
    } else surface_free(img);
    return d;
}

static doc_t *doc_dir_listing(vnode_t *dir, const char *path, const char *url) {
    sbuf_t s = {0};
    const char *bg, *fg, *sub, *card, *line;
    about_colors(&bg, &fg, &sub, &card, &line);
    sb_puts(&s, "<html><head><meta charset=utf-8><title>");
    sb_html(&s, path);
    sb_printf(&s, "</title><style>body{margin:0;background:%s;color:%s;font-family:sans-serif}.w{max-width:760px;margin:0 auto;padding:34px 28px}"
                  "h1{font-size:22px;margin:0 0 16px}table{width:100%%;border-collapse:collapse;background:%s;border-radius:10px;font-size:13px}"
                  "td,th{padding:7px 12px;border-bottom:1px solid %s;text-align:left}th{color:%s;font-size:12px}a{color:#0a84ff;text-decoration:none}"
                  ".k{color:%s}</style></head><body><div class=w><h1>Índice de ",
              bg, fg, card, line, sub, sub);
    sb_html(&s, path);
    sb_puts(&s, "</h1><table><tr><th>Nome</th><th>Tipo</th><th>Tamanho</th></tr>");
    if (strcmp(path, "/")) sb_puts(&s, "<tr><td><a href=\"../\">&larr; Pasta acima</a></td><td></td><td></td></tr>");
    for (vnode_t *c = dir->child; c; c = c->next) {
        if (c->name[0] == '.') continue;
        sb_puts(&s, "<tr><td><a href=\"");
        sbuf_t enc = {0};
        for (const char *p = c->name; *p; p++) {
            if (*p == ' ') sb_puts(&enc, "%20");
            else if (*p == '"') sb_puts(&enc, "%22");
            else if (*p == '#') sb_puts(&enc, "%23");
            else if (*p == '?') sb_puts(&enc, "%3F");
            else sb_putc(&enc, *p);
        }
        sb_puts(&s, enc.p ? enc.p : "");
        sb_free(&enc);
        if (c->dir) sb_putc(&s, '/');
        sb_puts(&s, "\">");
        sb_html(&s, c->name);
        if (c->dir) sb_putc(&s, '/');
        sb_printf(&s, "</a></td><td class=k>%s</td><td class=k>", vfs_kind(c));
        if (!c->dir) {
            if (c->size < 1000) sb_printf(&s, "%llu bytes", (u64)c->size);
            else sb_printf(&s, "%llu KB", (u64)(c->size + 500) / 1000);
        }
        sb_puts(&s, "</td></tr>");
    }
    sb_puts(&s, "</table></div></body></html>");
    (void)url;
    doc_t *d = doc_parse(s.p ? s.p : "", (usize)s.len, url);
    sb_free(&s);
    return d;
}

/* ============================================================ navegação */
static void normalize_into(char *tmp, char *out, int cap);
static void normalize_input(const char *in, char *out, int cap) {
    while (isspace(*in)) in++;
    out[0] = 0;
    if (strlen(in) >= (usize)cap) return;   /* longa demais: nada (nunca uma URL cortada) */
    char *tmp = strdup(in);
    if (!tmp) return;
    normalize_into(tmp, out, cap);
    kfree(tmp);
}
static void normalize_into(char *tmp, char *out, int cap) {
    int l = (int)strlen(tmp);
    while (l && isspace(tmp[l - 1])) tmp[--l] = 0;
    char sch[16];
    if (url_scheme(tmp, sch, sizeof sch) && (!strcmp(sch, "http") || !strcmp(sch, "https") || !strcmp(sch, "file") ||
                                             !strcmp(sch, "about") || !strcmp(sch, "data") ||
                                             !strcmp(sch, "view-source"))) {
        strncpy(out, tmp, cap - 1);
        out[cap - 1] = 0;
        return;
    }
    if (tmp[0] == '/') { snprintf(out, cap, "file://%s", tmp); return; }
    bool space = strchr(tmp, ' ') != NULL;
    const char *slash = strchr(tmp, '/');
    int hostlen = slash ? (int)(slash - tmp) : l;
    bool dot = false;
    for (int i = 0; i < hostlen; i++) if (tmp[i] == '.') dot = true;
    if (!space && (dot || !strncmp(tmp, "localhost", 9)) && hostlen > 0 && tmp[0] != '.' && tmp[hostlen - 1] != '.') {
        snprintf(out, cap, "http://%s", tmp);
        return;
    }
    sbuf_t s = {0};
    sb_puts(&s, SEARCH_URL);
    sb_urlenc(&s, tmp);
    strncpy(out, s.p ? s.p : SEARCH_URL, cap - 1);
    out[cap - 1] = 0;
    sb_free(&s);
}

static void push_history(tab_t *t, const char *url) {
    if (t->nhist && t->hpos >= 0 && t->hist[t->hpos].url && !strcmp(t->hist[t->hpos].url, url)) return;
    if (t->hpos < t->nhist - 1) {
        for (int i = t->hpos + 1; i < t->nhist; i++) { kfree(t->hist[i].url); t->hist[i].url = NULL; }
        t->nhist = t->hpos + 1;
    }
    if (t->nhist == HIST) {
        kfree(t->hist[0].url);
        memmove(t->hist, t->hist + 1, sizeof(hent_t) * (HIST - 1));
        t->hist[HIST - 1].url = NULL;
        t->nhist--;
    }
    hent_set(&t->hist[t->nhist], url);
    if (!t->hist[t->nhist].url) return;
    t->hist[t->nhist].scroll = 0;
    t->hpos = t->nhist++;
}

static void commit(tab_t *t, doc_t *d, const char *url, bool record, int scroll) {
    tab_set_doc(t, d);
    kfree(t->src);
    t->src = NULL;
    t->srclen = 0;
    css_start(t);
    strncpy(t->url, url, sizeof t->url - 1);
    t->url[sizeof t->url - 1] = 0;
    t->about = !strncmp(url, "about:", 6);
    t->about_dark = T.dark;
    t->scroll = scroll;
    const char *fr = url_fragment(url);
    if (fr && *fr) { strncpy(t->frag, fr, sizeof t->frag - 1); t->frag[sizeof t->frag - 1] = 0; }
    else t->frag[0] = 0;
    if (record) { push_history(t, url); gh_add(url, d ? d->title : NULL); }
    else if (t->nhist && t->hpos >= 0) hent_set(&t->hist[t->hpos], url);
    /* JavaScript: executa os scripts da página (os externos continuam no tick) */
    if (d && !t->about && js_enabled) t->js = js_page_new(d, url, 0, 0);
    if (d) frames_set_owner_js(d, t->js);
    if (!t->title[0]) {
        char host[128];
        if (url_host(url, host, sizeof host)) strncpy(t->title, host, sizeof t->title - 1);
        else { const char *sl = strrchr(url, '/'); strncpy(t->title, sl && sl[1] ? sl + 1 : url, sizeof t->title - 1); }
    }
}

/* guarda uma cópia dos bytes da página (Mostrar Código-Fonte); até 8 MiB */
static void tab_keep_src(tab_t *t, const void *data, usize len) {
    kfree(t->src);
    t->src = NULL;
    t->srclen = 0;
    if (!data || !len || len > 8u * 1024 * 1024) return;
    t->src = kmalloc(len);
    if (!t->src) return;
    memcpy(t->src, data, len);
    t->srclen = len;
}

static void show_error(tab_t *t, const char *url, const char *msg, const char *detail, bool record) {
    sbuf_t s = {0};
    gen_error(&s, url, msg, detail);
    doc_t *d = doc_parse(s.p ? s.p : "", (usize)s.len, url);
    sb_free(&s);
    commit(t, d, url, record, 0);
    t->about = false;
}

static void cancel_load(tab_t *t) {
    if (t->req) { http_free(t->req); t->req = NULL; }
}

static bool load_local(tab_t *t, const char *url, bool record, int scroll) {
    if (!strncmp(url, "about:", 6)) {
        sbuf_t s = {0};
        const char *name = url + 6;
        char arg[16];
        if (!strncmp(name, "inicio", 6) || !strncmp(name, "home", 4) || !strncmp(name, "favoritos", 9) || !*name) {
            if (url_param(url, "remover", arg, sizeof arg)) uf_remove((int)strtol(arg, NULL, 10));
            gen_inicio(&s);
        }
        else if (!strncmp(name, "historico", 9) || !strncmp(name, "history", 7)) {
            if (url_param(url, "limpar", arg, sizeof arg)) { gh_clear(); cookie_clear_all(); }   /* como no Safari: cookies também */
            gen_historico(&s, url);
        }
        else if (!strncmp(name, "downloads", 9)) gen_downloads(&s);
        else if (!strncmp(name, "dados", 5)) gen_dados(&s, url);
        else if (!strncmp(name, "ajuda", 5) || !strncmp(name, "help", 4)) gen_ajuda(&s);
        else if (!strncmp(name, "blank", 5)) sb_puts(&s, "<html><body></body></html>");
        else { show_error(t, url, "Esta página interna não existe.", NULL, record); return true; }
        doc_t *d = doc_parse(s.p ? s.p : "", (usize)s.len, url);
        commit(t, d, url, record, scroll);
        tab_keep_src(t, s.p, (usize)s.len);
        sb_free(&s);
        return true;
    }
    if (!strncmp(url, "file:", 5)) {
        const char *p = url + 5;
        if (!strncmp(p, "//", 2)) { p += 2; if (strncmp(p, "/", 1)) { const char *sl = strchr(p, '/'); p = sl ? sl : "/"; } }
        char path[512];
        url_decode_path(p, path, sizeof path);
        int pl = (int)strlen(path);
        if (pl > 1 && path[pl - 1] == '/') path[pl - 1] = 0;
        vnode_t *n = vfs_lookup(path[0] ? path : "/");
        if (!n) { show_error(t, url, "O arquivo não foi encontrado no disco.", path, record); return true; }
        doc_t *d;
        if (n->dir) {
            char u2[1024];
            snprintf(u2, sizeof u2, "file://%s%s", path, strcmp(path, "/") && url[strlen(url) - 1] != '/' ? "/" : "");
            if (!strcmp(path, "/")) strcpy(u2, "file:///");
            d = doc_dir_listing(n, path[0] ? path : "/", u2);
            commit(t, d, u2, record, scroll);
            return true;
        }
        if (vfs_paged(n)) vfs_ensure(n);                   /* grande, ainda no disco (VFS sob demanda) */
        if (!n->data && n->size) { show_error(t, url, "O arquivo é grande demais para abrir.", path, record); return true; }
        const char *e = vfs_ext(n->name);
        if (!strcasecmp(e, "html") || !strcasecmp(e, "htm")) d = doc_from_html(n->data, n->size, url, NULL);
        else if (mime_is_xhtml(NULL, e)) d = doc_from_html(n->data, n->size, url, "application/xhtml+xml");
        else if (is_image_name(n->name)) d = doc_from_image(n->data, n->size, url, n->name);
        else d = doc_from_text(n->data, n->size, url, n->name);
        commit(t, d, url, record, scroll);
        if (!is_image_name(n->name)) tab_keep_src(t, n->data, n->size);
        return true;
    }
    if (!strncmp(url, "data:", 5)) {
        char mime[64];
        usize len;
        u8 *data = data_url(url, &len, mime, sizeof mime);
        if (!data) { show_error(t, "data:", "URL de dados inválida.", NULL, record); return true; }
        doc_t *d;
        if (!strncmp(mime, "image/", 6)) d = doc_from_image(data, len, url, "imagem");
        else if (strstr(mime, "html")) d = doc_from_html(data, len, url, mime);
        else d = doc_from_text(data, len, url, "texto");
        kfree(data);
        commit(t, d, url, record, scroll);
        return true;
    }
    return false;
}

static void start_request(tab_t *t, const char *url, bool record, int scroll, const char *post, int post_len) {
    cancel_load(t);
    t->req = post ? http_post(url, "application/x-www-form-urlencoded", post, (u32)post_len) : http_get(url);
    strncpy(t->req_url, url, sizeof t->req_url - 1);
    t->req_url[sizeof t->req_url - 1] = 0;
    t->req_record = record;
    t->req_scroll = scroll;
    t->req_viewsrc = false;
    t->load_t0 = timer_ticks();
    if (!t->req) show_error(t, url, "Não foi possível iniciar a conexão.", NULL, record);
}

static void tab_navigate_url(bwin_t *b, tab_t *t, const char *url, bool record);
static void tab_navigate(bwin_t *b, tab_t *t, const char *input, bool record) {
    char *url = kmalloc(HZ_URL);
    if (!url) return;
    normalize_input(input, url, HZ_URL);
    if (url[0]) tab_navigate_url(b, t, url, record);
    else if (input && strlen(input) >= HZ_URL) show_error(t, "about:blank", "O endereço é longo demais.", NULL, record);
    kfree(url);
}
static void view_source(bwin_t *b, tab_t *t, const char *inner, bool record);
static void tab_navigate_url(bwin_t *b, tab_t *t, const char *url, bool record) {
    if (!strncasecmp(url, "view-source:", 12)) { view_source(b, t, url + 12, record); return; }
    /* mesma página, só muda o fragmento */
    if (t->doc && url_same_doc(url, t->url) && url_fragment(url) && !t->req) {
        const char *fr = url_fragment(url);
        int y = doc_anchor_y(t->doc, fr);
        if (record) { if (t->nhist) t->hist[t->hpos].scroll = t->scroll; push_history(t, url); }
        strncpy(t->url, url, sizeof t->url - 1);
        t->scroll = y >= 0 ? y : 0;
        return;
    }
    if (t->doc && !strcmp(url, t->url)) record = false; /* recarregar */
    if (record && t->nhist) t->hist[t->hpos].scroll = t->scroll;
    cancel_load(t);
    if (b) b->w->ui.focus = 0;
    if (load_local(t, url, record, 0)) return;
    start_request(t, url, record, 0, NULL, 0);
    if (!t->doc) strncpy(t->title, "Carregando…", sizeof t->title - 1);
}

/* view-source:<url>: o código da página aberta sai da cópia guardada; senão busca de novo e mostra como texto */
static void view_source(bwin_t *b, tab_t *t, const char *inner, bool record) {
    char *in = kmalloc(HZ_URL), *vs = kmalloc(HZ_URL);
    if (!in || !vs) { kfree(in); kfree(vs); return; }
    normalize_input(inner, in, HZ_URL);
    snprintf(vs, HZ_URL, "view-source:%s", in);
    char title[200];
    snprintf(title, sizeof title, "Código-fonte de %s", in);
    if (b) b->w->ui.focus = 0;
    cancel_load(t);
    if (record && t->nhist) t->hist[t->hpos].scroll = t->scroll;
    if (!in[0]) { show_error(t, vs, "Endereço inválido.", NULL, record); goto out; }
    const u8 *data = NULL;
    usize len = 0;
    u8 *copy = NULL;
    if (t->src && !strcmp(in, t->url)) {
        copy = kmalloc(t->srclen ? t->srclen : 1);
        if (copy) { memcpy(copy, t->src, t->srclen); data = copy; len = t->srclen; }
    } else if (!strncmp(in, "file:", 5)) {
        const char *p = in + 5;
        if (!strncmp(p, "//", 2)) { p += 2; if (*p != '/') { const char *sl = strchr(p, '/'); p = sl ? sl : "/"; } }
        char path[512];
        url_decode_path(p, path, sizeof path);
        vnode_t *n = vfs_lookup(path);
        if (!n || n->dir) { show_error(t, vs, "O arquivo não foi encontrado no disco.", path, record); goto out; }
        if (vfs_paged(n)) vfs_ensure(n);
        data = n->data; len = n->size;
    } else if (!strncmp(in, "http:", 5) || !strncmp(in, "https:", 6)) {
        start_request(t, in, record, 0, NULL, 0);
        if (t->req) t->req_viewsrc = true;
        if (!t->doc) strncpy(t->title, "Carregando…", sizeof t->title - 1);
        goto out;
    } else { show_error(t, vs, "Não há código-fonte para mostrar deste endereço.", NULL, record); goto out; }
    doc_t *d = doc_from_text(data ? data : (const u8 *)"", len, vs, title);
    kfree(copy);
    if (d) { commit(t, d, vs, record, 0); strncpy(t->title, title, sizeof t->title - 1); }
out:
    kfree(in);
    kfree(vs);
}

static void tab_go_history(bwin_t *b, tab_t *t, int delta) {
    int np = t->hpos + delta;
    if (np < 0 || np >= t->nhist) return;
    t->hist[t->hpos].scroll = t->scroll;
    t->hpos = np;
    hent_t *h = &t->hist[np];
    cancel_load(t);
    if (b) b->w->ui.focus = 0;
    if (!h->url) return;
    if (t->doc && url_same_doc(h->url, t->url)) {
        strncpy(t->url, h->url, sizeof t->url - 1);
        t->scroll = h->scroll;
        return;
    }
    if (load_local(t, h->url, false, h->scroll)) return;
    start_request(t, h->url, false, h->scroll, NULL, 0);
}

static void tab_reload(bwin_t *b, tab_t *t) {
    if (t->req) { cancel_load(t); return; }
    int sc = t->scroll;
    if (load_local(t, t->url, false, sc)) return;
    start_request(t, t->url, false, sc, NULL, 0);
}

/* conclusão de uma requisição principal */
static void finish_request_at(tab_t *t, http_req_t *r, int st, char *url);
static void finish_request(tab_t *t) {
    http_req_t *r = t->req;
    int st = http_poll(r);
    if (st == 0) return;
    char *url = kmalloc(HZ_URL);
    if (!url) { http_free(r); t->req = NULL; return; }
    finish_request_at(t, r, st, url);
    kfree(url);
}
static void finish_request_at(tab_t *t, http_req_t *r, int st, char *url) {
    snprintf(url, HZ_URL, "%s", r->location[0] ? r->location : t->req_url);
    /* preserva o fragmento pedido */
    const char *fr = url_fragment(t->req_url);
    if (fr && !strchr(url, '#') && strlen(url) + strlen(fr) + 2 < HZ_URL) { strcat(url, "#"); strcat(url, fr); }
    bool record = t->req_record;
    int scroll = t->req_scroll;
    t->req = NULL;
    if (st < 0) {
        const char *e = r->error[0] ? r->error : "erro desconhecido";
        char msg[200];
        char el[128];
        int k = 0;
        for (; e[k] && k < 127; k++) el[k] = (char)tolower(e[k]);
        el[k] = 0;
        if (!net_configured() || strstr(el, "indispon") || strstr(el, "sem rede"))
            snprintf(msg, sizeof msg, "O seu computador não parece estar conectado à Internet.");
        else if (strstr(el, "dns") || strstr(el, "resol") || strstr(el, "host"))
            snprintf(msg, sizeof msg, "Não foi possível encontrar o servidor.");
        else if (strstr(el, "tls") || strstr(el, "certific") || strstr(el, "segur"))
            snprintf(msg, sizeof msg, "Não foi possível estabelecer uma conexão segura com o servidor.");
        else if (strstr(el, "tempo") || strstr(el, "timeout"))
            snprintf(msg, sizeof msg, "O servidor demorou demais para responder.");
        else snprintf(msg, sizeof msg, "A conexão com o servidor falhou.");
        show_error(t, url, msg, e, record);
        http_free(r);
        return;
    }
    const char *ct = r->content_type;
    doc_t *d = NULL;
    /* view-source: o corpo como texto, seja qual for o tipo */
    if (t->req_viewsrc) {
        t->req_viewsrc = false;
        char *vs = kmalloc(HZ_URL);
        if (!vs) { http_free(r); return; }
        snprintf(vs, HZ_URL, "view-source:%s", url);
        char title[200];
        snprintf(title, sizeof title, "Código-fonte de %s", url);
        d = doc_from_text(r->body ? r->body : (const u8 *)"", r->body ? r->body_len : 0, vs, title);
        if (d) { commit(t, d, vs, record, scroll); strncpy(t->title, title, sizeof t->title - 1); }
        kfree(vs);
        http_free(r);
        return;
    }
    /* o que o navegador não exibe vai para ~/Downloads, e a aba fica na página em que estava */
    char fname[128];
    if (r->body && r->body_len && r->status < 400 && is_download(r, fname, sizeof fname)) {
        dlent_t *e = save_download(url, r->body, r->body_len, fname);
        http_free(r);
        if (!e) { show_error(t, url, "Não foi possível gravar o arquivo baixado em Downloads.", NULL, record); return; }
        char sz[32];
        fmt_size(sz, sizeof sz, e->size);
        snprintf(t->note, sizeof t->note, "Baixado: %s (%s) em Downloads", e->name, sz);
        t->note_t = timer_ticks();
        if (!t->doc) load_local(t, "about:downloads", record, 0);
        return;
    }
    if (!r->body || !r->body_len) {
        if (r->status >= 400) {
            char msg[96];
            snprintf(msg, sizeof msg, "O servidor respondeu com o erro HTTP %d.", r->status);
            show_error(t, url, msg, NULL, record);
            http_free(r);
            return;
        }
        d = doc_parse("", 0, url);
    } else if (!strncasecmp(ct, "image/", 6)) {
        const char *sl = strrchr(url, '/');
        d = doc_from_image(r->body, r->body_len, url, sl && sl[1] ? sl + 1 : "imagem");
    } else if (!strncasecmp(ct, "text/plain", 10) || !strncasecmp(ct, "application/json", 16) || !strncasecmp(ct, "text/css", 8) ||
               !strncasecmp(ct, "application/javascript", 22) || !strncasecmp(ct, "text/javascript", 15)) {
        const char *sl = strrchr(url, '/');
        d = doc_from_text(r->body, r->body_len, url, sl && sl[1] ? sl + 1 : url);
    } else {
        /* sem tipo: tenta adivinhar imagem pela assinatura */
        surface_t *probe = NULL;
        if (!ct[0] && r->body_len > 4 && (r->body[0] == 0x89 || r->body[0] == 0xFF || r->body[0] == 'G')) probe = image_decode(r->body, r->body_len);
        if (probe) { surface_free(probe); d = doc_from_image(r->body, r->body_len, url, "imagem"); }
        else d = doc_from_html(r->body, r->body_len, url, ct);
    }
    if (!d) { show_error(t, url, "Memória insuficiente para exibir a página.", NULL, record); http_free(r); return; }
    commit(t, d, url, record, scroll);
    if (r->body && strncasecmp(ct, "image/", 6)) tab_keep_src(t, r->body, r->body_len);
    http_free(r);
}

/* ============================================================ imagens */
static bool pump_images(tab_t *t) {
    doc_t *d = t->doc;
    if (!d) return false;
    bool changed = false;
    int active = 0;
    for (img_t *im = d->images; im; im = im->next) {
        if (im->state != IMG_LOADING || !im->req) continue;
        int st = http_poll(im->req);
        if (st == 0) { active++; continue; }
        if (st > 0 && im->req->body && im->req->body_len && im->req->status < 400) img_set_data(im, im->req->body, im->req->body_len);
        im->state = im->surf ? IMG_OK : IMG_ERROR;
        http_free(im->req);
        im->req = NULL;
        changed = true;
    }
    for (img_t *im = d->images; im && active < 4; im = im->next) {
        if (im->state != IMG_PENDING) continue;
        if (!strncmp(im->url, "file:", 5)) {
            const char *p = im->url + 5;
            if (!strncmp(p, "//", 2)) p += 2;
            char path[512];
            url_decode_path(p, path, sizeof path);
            vnode_t *n = vfs_lookup(path);
            if (n && !n->dir) img_set_data(im, n->data, n->size); else im->surf = NULL;
            im->state = im->surf ? IMG_OK : IMG_ERROR;
            changed = true;
        } else if (!strncmp(im->url, "data:", 5)) {
            char mime[64];
            usize len;
            u8 *data = data_url(im->url, &len, mime, sizeof mime);
            if (data) img_set_data(im, data, len); else im->surf = NULL;
            kfree(data);
            im->state = im->surf ? IMG_OK : IMG_ERROR;
            changed = true;
        } else if (!strncmp(im->url, "http", 4)) {
            const char *e = vfs_ext(im->url);
            if (!strncasecmp(e, "avif", 4)) { im->state = IMG_ERROR; changed = true; continue; }
            im->req = http_get(im->url);
            if (im->req) { im->state = IMG_LOADING; active++; }
            else { im->state = IMG_ERROR; changed = true; }
        } else { im->state = IMG_ERROR; changed = true; }
    }
    if (changed) { t->img_dirty = true; t->img_dirty_t = timer_ticks(); }
    return changed;
}

static bool images_loading(tab_t *t) {
    if (!t->doc) return false;
    for (img_t *im = t->doc->images; im; im = im->next) if (im->state == IMG_LOADING || im->state == IMG_PENDING) return true;
    return false;
}

/* ============================================================ formulários */
static void submit_form(bwin_t *b, tab_t *t, node_t *form, ctrl_t *submitter) {
    doc_t *d = t->doc;
    if (!d || !form) return;
    const char *action = node_attr(form, "action");
    const char *method = node_attr(form, "method");
    bool post = method && !strcasecmp(method, "post");
    char url[1024];
    url_resolve(d->base, action && *action ? action : d->url, url, sizeof url);
    sbuf_t q = {0};
    for (int i = 0; i < d->nctrls; i++) {
        ctrl_t *c = d->ctrls[i];
        if (c->form != form) continue;
        const char *name = node_attr(c->node, "name");
        if (!name || !*name) continue;
        const char *val = NULL;
        switch (c->kind) {
        case C_TEXT: case C_PASSWORD: case C_HIDDEN: case C_TEXTAREA: val = c->buf; break;
        case C_CHECK: case C_RADIO: if (c->checked) val = c->buf[0] ? c->buf : "on"; break;
        case C_SELECT: if (c->nopts) val = c->vals[CLAMP(c->sel, 0, c->nopts - 1)]; break;
        case C_SUBMIT: if (c == submitter) { const char *v = node_attr(c->node, "value"); val = v ? v : c->label; } break;
        case C_IMAGE:
            if (c == submitter) {
                if (q.len) sb_putc(&q, '&');
                sb_urlenc(&q, name); sb_puts(&q, ".x=1&"); sb_urlenc(&q, name); sb_puts(&q, ".y=1");
            }
            break;
        default: break;
        }
        if (!val) continue;
        if (q.len) sb_putc(&q, '&');
        sb_urlenc(&q, name);
        sb_putc(&q, '=');
        sb_urlenc(&q, val);
    }
    if (post && !strncmp(url, "http", 4)) {
        if (t->nhist) t->hist[t->hpos].scroll = t->scroll;
        start_request(t, url, true, 0, q.p ? q.p : "", q.len);
    } else {
        char *qm = strchr(url, '?');
        if (qm) *qm = 0;
        char *hm = strchr(url, '#');
        if (hm) *hm = 0;
        char full[1024];
        snprintf(full, sizeof full, "%s?%s", url, q.p ? q.p : "");
        tab_navigate(b, t, full, true);
    }
    sb_free(&q);
}

/* ============================================================ controles da página */
static bool mouse_in_view(ui_t *u) { return rect_contains(g_view, u->mx, u->my); }

static void paint_textarea(ui_t *u, ctrl_t *c, rect_t r) {
    bool hover = u->inside && rect_contains(r, u->mx, u->my);
    if (hover) u->cursor = CURSOR_IBEAM;
    if (u->pressed) {
        if (hover) u->focus = (u32)c->id;
        else if (u->focus == (u32)c->id) u->focus = 0;
    }
    bool f = u->focus == (u32)c->id;
    if (f && u->key) {
        int len = (int)strlen(c->buf);
        bool cmd = u->mods & (MOD_CMD | MOD_CTRL);
        if (u->key == KEY_BACKSPACE) { if (len) c->buf[utf8_prev(c->buf, len)] = 0; u->key_used = true; }
        else if (u->key == KEY_ENTER) { if (len + 1 < c->cap) { c->buf[len] = '\n'; c->buf[len + 1] = 0; } u->key_used = true; }
        else if (u->text[0] && !cmd) {
            int tl = (int)strlen(u->text);
            if (len + tl < c->cap) memcpy(c->buf + len, u->text, (usize)tl + 1);
            u->key_used = true;
        }
        u->caret_blink = u->now;
    }
    if (f) ui_focus_ring(u, r, 3);
    gfx_round_rect(u->s, r.x, r.y, r.w, r.h, 3, T.field_border);
    gfx_round_rect(u->s, r.x + 1, r.y + 1, r.w - 2, r.h - 2, 2, T.field_bg);
    rect_t pc = surface_push_clip(u->s, rect_make(r.x + 3, r.y + 2, r.w - 6, r.h - 4));
    font_t *fn = font_get(FONT_REGULAR);
    int h = text_wrap(u->s, fn, 13, rect_make(r.x + 6, r.y + 4, r.w - 12, 100000), 17, T.text, c->buf, false);
    int off = h > r.h - 8 ? h - (r.h - 8) : 0;
    text_wrap(u->s, fn, 13, rect_make(r.x + 6, r.y + 4 - off, r.w - 12, 100000), 17, T.text, c->buf, true);
    if (f && ((u->now - u->caret_blink) / 530) % 2 == 0) {
        /* cursor ao fim do texto */
        const char *last = strrchr(c->buf, '\n');
        const char *ls = last ? last + 1 : c->buf;
        int lw = text_width(fn, 13, ls);
        int cy = r.y + 4 - off + MAX(0, h - 17);
        if (c->buf[0] && c->buf[strlen(c->buf) - 1] == '\n') { lw = 0; cy += 17; }
        if (lw > r.w - 14) lw = r.w - 14;
        gfx_fill(u->s, r.x + 6 + lw, cy + 1, 1, 15, T.dark ? RGB(230, 230, 230) : RGB(20, 20, 20));
    }
    surface_pop_clip(u->s, pc);
    if (f) u->repaint = true;
}

static bool g_record;

static void paint_control_real(ui_t *u, doc_t *d, ctrl_t *c, rect_t r);
static tab_t *cur_tab(bwin_t *b);
static void pw_autofill(bwin_t *b, tab_t *t, ctrl_t *c);

void web_paint_control(ui_t *u, doc_t *d, ctrl_t *c, rect_t r) {
    bwin_t *b = g_paint_b;
    if (!b) { if (web_paint_control_hook) web_paint_control_hook(u, d, c, r); return; }   /* WKWebView (webview.c) */
    if (g_record) {
        /* durante a renderização do cache só registramos o controle; ele é desenhado por cima a cada quadro */
        if (b->nrec < (int)ARRAY_LEN(b->rec)) { b->rec[b->nrec].c = c; b->rec[b->nrec].r = r; b->nrec++; }
        return;
    }
    paint_control_real(u, d, c, r);
}

static void js_queue(bwin_t *b, ctrl_t *c, int type) {
    if (b->njsq < (int)ARRAY_LEN(b->jsq)) { b->jsq[b->njsq].c = c; b->jsq[b->njsq].type = type; b->njsq++; }
}

static u32 buf_sum(const char *s) { u32 h = 5381; for (; *s; s++) h = h * 33 + (u8)*s; return h; }

static void paint_control_real(ui_t *u, doc_t *d, ctrl_t *c, rect_t r) {
    bwin_t *b = g_paint_b;
    u32 sum0 = c->buf ? buf_sum(c->buf) : 0;
    bool chk0 = c->checked;
    int sel0 = c->sel;
    /* controles fora da área visível não recebem cliques */
    bool saved_inside = u->inside;
    if (!mouse_in_view(u)) u->inside = false;
    switch (c->kind) {
    case C_TEXT: case C_PASSWORD: {
        const char *ph = node_attr(c->node, "placeholder");
        char masked[512];
        if (u->focus == (u32)c->id && b) {
            tab_t *ft = cur_tab(b);
            if (ft && ft->doc == d && !ft->pw_filled) pw_autofill(b, ft, c);
        }
        if (c->kind == C_PASSWORD && u->focus != (u32)c->id) {
            int n = 0;
            for (const char *p = c->buf; *p && n < 500; p++) if (((u8)*p & 0xC0) != 0x80) { masked[n++] = '*'; }
            masked[n] = 0;
            char save[512];
            strncpy(save, c->buf, sizeof save - 1);
            save[sizeof save - 1] = 0;
            if (ui_textfield(u, c->id, r, masked, sizeof masked, ph)) {}
            if (u->focus == (u32)c->id) { strncpy(c->buf, save, (usize)c->cap - 1); u->caret = (int)strlen(c->buf); u->sel_anchor = -1; }
            break;
        }
        if (ui_textfield(u, c->id, r, c->buf, c->cap, ph ? ph : "")) {
            if (c->form) { b->submit_form = c->form; b->submitter = NULL; }
        }
        break;
    }
    case C_SUBMIT: case C_IMAGE:
        if (ui_button(u, c->id, r, c->label, false)) {
            b->js_clicked = c;
            if (c->form) { b->submit_form = c->form; b->submitter = c; }
        }
        break;
    case C_RESET: case C_BUTTON:
        if (ui_button(u, c->id, r, c->label[0] ? c->label : " ", false)) b->js_clicked = c;
        break;
    case C_CHECK: ui_checkbox(u, c->id, r.x, r.y, NULL, &c->checked); break;
    case C_RADIO:
        if (ui_radio(u, c->id, r.x, r.y, NULL, c->checked)) {
            const char *nm = node_attr(c->node, "name");
            for (int i = 0; i < d->nctrls; i++) {
                ctrl_t *o = d->ctrls[i];
                if (o->kind == C_RADIO && o->form == c->form && nm && node_attr(o->node, "name") && !strcmp(node_attr(o->node, "name"), nm)) o->checked = false;
            }
            c->checked = true;
        }
        break;
    case C_SELECT:
        if (c->nopts) c->sel = ui_popup(u, c->id, r, c->opts, c->nopts, CLAMP(c->sel, 0, c->nopts - 1));
        break;
    case C_TEXTAREA: paint_textarea(u, c, r); break;
    default: break;
    }
    u->inside = saved_inside;
    if (c->buf && buf_sum(c->buf) != sum0 && (c->kind == C_TEXT || c->kind == C_PASSWORD || c->kind == C_TEXTAREA)) js_queue(b, c, JSE_INPUT);
    if (c->checked != chk0 || c->sel != sel0) { js_queue(b, c, JSE_INPUT); js_queue(b, c, JSE_CHANGE); }
}

/* ============================================================ janelas e abas */
static tab_t *tab_new(void) {
    tab_t *t = kcalloc(1, sizeof(tab_t));
    if (!t) return NULL;
    t->zoom = 1;
    t->hpos = -1;
    return t;
}

static void tab_free(tab_t *t) {
    cancel_load(t);
    css_cancel(t);
    if (t->js) { js_page_free(t->js); t->js = NULL; }
    if (t->doc) doc_free(t->doc);
    for (int i = 0; i < HIST; i++) kfree(t->hist[i].url);
    kfree(t->src);
    kfree(t);
}

static tab_t *cur_tab(bwin_t *b) { return b->ntabs ? b->tabs[b->cur] : NULL; }

static void add_tab(bwin_t *b, const char *url, bool focus_addr) {
    if (b->ntabs >= MAX_TABS) return;
    tab_t *t = tab_new();
    if (!t) return;
    b->tabs[b->ntabs] = t;
    b->cur = b->ntabs++;
    tab_navigate(b, t, url, true);
    b->addr[0] = 0;
    if (focus_addr) { b->w->ui.focus = ADDR_ID; b->w->ui.caret = 0; b->w->ui.sel_anchor = -1; }
    else b->w->ui.focus = 0;
    wm_invalidate(b->w);
}

static void close_tab(bwin_t *b, int i) {
    if (i < 0 || i >= b->ntabs) return;
    if (b->ntabs == 1) { wm_close(b->w); return; }
    tab_free(b->tabs[i]);
    for (int k = i; k < b->ntabs - 1; k++) b->tabs[k] = b->tabs[k + 1];
    b->ntabs--;
    if (b->cur >= b->ntabs) b->cur = b->ntabs - 1;
    else if (b->cur > i) b->cur--;
    b->w->ui.focus = 0;
    b->hover_link = b->press_link = NULL;
}

static void win_close(window_t *w) {
    bwin_t *b = w->data;
    if (!b) return;
    for (int i = 0; i < b->ntabs; i++) tab_free(b->tabs[i]);
    surface_free(b->cache);
    kfree(b->hits);
    for (bwin_t **pp = &bwins; *pp; pp = &(*pp)->next) if (*pp == b) { *pp = b->next; break; }
    kfree(b);
    w->data = NULL;
}

static void paint(window_t *w, ui_t *u);

static bwin_t *new_window(const char *url) {
    window_t *w = wm_create(&app_horizonte, "Horizonte", -1, -1, 1080, 700, WIN_RESIZABLE);
    if (!w) return NULL;
    bwin_t *b = kcalloc(1, sizeof(bwin_t));
    if (!b) { wm_close(w); return NULL; }
    b->w = w;
    b->close_tab = -1;
    w->data = b;
    w->paint = paint;
    w->on_close = win_close;
    w->toolbar_h = TOOLBAR;
    w->title_x = -1;
    w->min_w = 520;
    w->min_h = 320;
    b->next = bwins;
    bwins = b;
    add_tab(b, url, !strncmp(url, "about:inicio", 12));
    return b;
}

static bwin_t *front_bwin(void) {
    window_t *f = wm_focused();
    for (bwin_t *b = bwins; b; b = b->next) if (b->w == f && !b->w->closing) return b;
    for (bwin_t *b = bwins; b; b = b->next) if (!b->w->closing) return b;
    return NULL;
}

/* ============================================================ desenho da interface */
/* glifos da barra: os do sistema (kernel/ui/glifos.c), na grade de 16 */
static void glyph_xmark(surface_t *s, int x, int y, int sz, u32 c) { glyph_cross(s, x, y, sz, c); }
static void glyph_lock(surface_t *s, int x, int y, u32 c) { glyph_padlock(s, x, y - 1, 13, c); }

static void draw_seg_button(surface_t *s, rect_t r, float rl, float rr, bool held) {
    u32 top = T.control_top, bot = T.control_bot;
    if (held) { top = color_lighten(top, T.dark ? 18 : -20); bot = color_lighten(bot, T.dark ? 18 : -20); }
    gfx_round_rect_ex(s, r.x, r.y, r.w, r.h, rl, rr, rr, rl, top, bot);
}

static bool tool_button(ui_t *u, int id, rect_t r, void (*g)(surface_t *, int, int, int, u32), int gsz, bool enabled) {
    bool hover = ui_hit(u, r);
    bool c = enabled && ui_clicked(u, id, r);
    bool held = enabled && u->active == (u32)id && hover && u->down;
    gfx_round_rect(u->s, r.x, r.y + 0.5f, r.w, r.h, 5, T.dark ? RGBA(0, 0, 0, 60) : RGBA(0, 0, 0, 34));
    draw_seg_button(u->s, r, 5, 5, held);
    gfx_round_rect_stroke(u->s, r.x, r.y, r.w, r.h, 5, 1, T.dark ? RGBA(255, 255, 255, 26) : RGBA(0, 0, 0, 40));
    g(u->s, r.x + (r.w - gsz) / 2, r.y + (r.h - gsz) / 2, gsz, enabled ? T.control_text : T.text3);
    return c;
}

static void glyph_plus2(surface_t *s, int x, int y, int sz, u32 c) { glyph_plus(s, x, y, sz, c); }
static void glyph_home2(surface_t *s, int x, int y, int sz, u32 c) { glyph_sb_home(s, x, y, sz, c); }

static const char *display_host(tab_t *t, char *buf, int cap, bool *secure) {
    if (t->req) {
        *secure = !strncmp(t->req_url, "https:", 6);
        if (url_host(t->req_url, buf, cap)) return buf;
    }
    *secure = !strncmp(t->url, "https:", 6);
    if (!strncmp(t->url, "about:inicio", 12)) return "";
    if (!strncmp(t->url, "about:ajuda", 11)) return "Ajuda do mOS";
    if (!strncmp(t->url, "file:", 5)) {
        char path[512];
        url_decode_path(t->url + 7, path, sizeof path);
        int l = (int)strlen(path);
        if (l > 1 && path[l - 1] == '/') path[--l] = 0;
        const char *sl = strrchr(path, '/');
        strncpy(buf, sl && sl[1] ? sl + 1 : path, cap - 1);
        buf[cap - 1] = 0;
        return buf;
    }
    if (url_host(t->url, buf, cap)) {
        if (!strncmp(buf, "www.", 4)) memmove(buf, buf + 4, strlen(buf) - 3);
        return buf;
    }
    strncpy(buf, t->url, cap - 1);
    buf[cap - 1] = 0;
    return buf;
}

static void draw_toolbar(bwin_t *b, tab_t *t, ui_t *u) {
    surface_t *s = u->s;
    int cw = u->cw;
    int by = (TOOLBAR - 24) / 2;
    /* voltar / avançar */
    bool can_back = t && t->hpos > 0, can_fwd = t && t->hpos < t->nhist - 1;
    rect_t rb = rect_make(84, by, 30, 24), rf = rect_make(114, by, 30, 24);
    bool hb = can_back && u->active == 7001 && ui_hit(u, rb) && u->down, hf = can_fwd && u->active == 7002 && ui_hit(u, rf) && u->down;
    gfx_round_rect(s, rb.x, rb.y + 0.5f, 60, 24, 5, T.dark ? RGBA(0, 0, 0, 60) : RGBA(0, 0, 0, 34));
    draw_seg_button(s, rb, 5, 0, hb);
    draw_seg_button(s, rf, 0, 5, hf);
    gfx_round_rect_stroke(s, rb.x, rb.y, 60, 24, 5, 1, T.dark ? RGBA(255, 255, 255, 26) : RGBA(0, 0, 0, 40));
    gfx_fill(s, rf.x, rf.y + 4, 1, 16, T.dark ? RGBA(255, 255, 255, 30) : RGBA(0, 0, 0, 40));
    glyph_chevron(s, rb.x + 7, rb.y + 4, 16, can_back ? T.control_text : T.text3, 1);
    glyph_chevron(s, rf.x + 7, rf.y + 4, 16, can_fwd ? T.control_text : T.text3, 0);
    if (can_back && ui_clicked(u, 7001, rb)) tab_go_history(b, t, -1);
    if (can_fwd && ui_clicked(u, 7002, rf)) tab_go_history(b, t, +1);
    /* página inicial */
    if (tool_button(u, 7003, rect_make(154, by, 32, 24), glyph_home2, 14, true)) { b->nav_kind = 1; strcpy(b->nav_url, "about:inicio"); }
    /* nova aba */
    if (tool_button(u, 7004, rect_make(cw - 44, by, 32, 24), glyph_plus2, 12, true)) b->nav_kind = 2, strcpy(b->nav_url, "about:inicio");
    /* zoom */
    if (t && (t->zoom < 0.99f || t->zoom > 1.01f)) {
        char z[16];
        snprintf(z, sizeof z, "%d%%", (int)(t->zoom * 100 + 0.5f));
        if (ui_toolbar_button(u, 7005, rect_make(cw - 104, by, 52, 24), z, true)) { t->zoom = 1; if (t->doc) t->doc->need_layout = true; }
    }
    /* campo de endereço */
    int fw = MIN(cw - 2 * 140, 720);
    if (fw < 180) fw = MAX(120, cw - 200);
    int fx = (cw - fw) / 2;
    if (fx < 200) fx = 200;
    if (fx + fw > cw - 60) fw = cw - 60 - fx;
    rect_t fr = rect_make(fx, by, fw, 24);
    rect_t reload = rect_make(fr.x + fr.w - 24, fr.y + 2, 20, 20);
    bool focused = u->focus == ADDR_ID;
    bool just = false;
    if (!focused && u->pressed && ui_hit(u, fr) && !ui_hit(u, reload)) {
        u->focus = ADDR_ID;
        strncpy(b->addr, t && strncmp(t->url, "about:inicio", 12) ? t->url : "", sizeof b->addr - 1);
        b->addr[sizeof b->addr - 1] = 0;
        u->sel_anchor = 0;
        u->caret = (int)strlen(b->addr);
        u->caret_blink = u->now;
        u->active = ADDR_ID;
        focused = just = true;
    }
    if (focused && !just) {
        if (u->key == KEY_ESC) {
            u->focus = 0;
            u->key_used = true;
            focused = false;
        } else if (ui_textfield(u, ADDR_ID, fr, b->addr, sizeof b->addr, "Pesquise ou digite um endereço")) {
            b->nav_kind = 1;
            strncpy(b->nav_url, b->addr, sizeof b->nav_url - 1);
            u->focus = 0;
        }
        focused = u->focus == ADDR_ID;
    }
    if (just) {
        ui_focus_ring(u, fr, 3);
        gfx_round_rect(s, fr.x, fr.y, fr.w, fr.h, 3, T.field_border);
        gfx_round_rect(s, fr.x + 1, fr.y + 1, fr.w - 2, fr.h - 2, 2, T.field_bg);
        font_t *f = font_get(FONT_REGULAR);
        int tw = text_width(f, FONT_UI, b->addr);
        gfx_fill(s, fr.x + 6, fr.y + 4, MIN(tw, fr.w - 12), 16, T.selection);
        rect_t pc = surface_push_clip(s, rect_make(fr.x + 2, fr.y, fr.w - 4, fr.h));
        text_draw(s, f, FONT_UI, fr.x + 6, fr.y + 17, T.text, b->addr);
        surface_pop_clip(s, pc);
    } else if (!focused) {
        gfx_round_rect(s, fr.x, fr.y + 0.5f, fr.w, fr.h, 6, T.dark ? RGBA(0, 0, 0, 50) : RGBA(0, 0, 0, 22));
        gfx_round_rect(s, fr.x, fr.y, fr.w, fr.h, 6, T.dark ? RGB(80, 80, 82) : RGB(255, 255, 255));
        gfx_round_rect_stroke(s, fr.x, fr.y, fr.w, fr.h, 6, 1, T.dark ? RGBA(255, 255, 255, 20) : RGBA(0, 0, 0, 36));
        /* progresso dentro do campo, como no Safari */
        if (t && t->req) {
            float p = http_progress(t->req);
            float tp = 1.0f - fexp(-(float)(timer_ticks() - t->load_t0) / 1800.0f);
            if (p < tp * 0.85f) p = tp * 0.85f;
            int pw = (int)((fr.w - 4) * CLAMP(p, 0.04f, 1.0f));
            gfx_round_rect(s, fr.x + 2, fr.y + fr.h - 4, pw, 2.5f, 1.2f, T.accent);
        }
        char host[200];
        bool secure;
        const char *h = t ? display_host(t, host, sizeof host, &secure) : "";
        font_t *f = font_get(FONT_REGULAR);
        rect_t pc = surface_push_clip(s, rect_make(fr.x + 4, fr.y, fr.w - 30, fr.h));
        if (h[0]) {
            int tw = text_width(f, FONT_UI, h) + (secure ? 16 : 0);
            int tx = fr.x + (fr.w - tw) / 2;
            if (tx < fr.x + 8) tx = fr.x + 8;
            if (secure) { glyph_lock(s, tx, fr.y + 6, T.text2); tx += 16; }
            text_draw(s, f, FONT_UI, tx, fr.y + 17, T.text, h);
        } else {
            const char *ph = "Pesquise ou digite um endereço";
            int tw = text_width(f, FONT_UI, ph);
            glyph_search(s, fr.x + (fr.w - tw) / 2 - 18, fr.y + 6, 12, T.text2);
            text_draw(s, f, FONT_UI, fr.x + (fr.w - tw) / 2, fr.y + 17, T.text3, ph);
        }
        surface_pop_clip(s, pc);
        /* recarregar / parar */
        bool hov = ui_hit(u, reload);
        if (hov) gfx_round_rect(s, reload.x, reload.y, reload.w, reload.h, 4, T.dark ? RGBA(255, 255, 255, 24) : RGBA(0, 0, 0, 16));
        if (t && t->req) glyph_xmark(s, reload.x + 4, reload.y + 4, 12, T.text2);
        else glyph_reload(s, reload.x + 3, reload.y + 3, 14, T.text2);
        if (ui_clicked(u, 7006, reload) && t) tab_reload(b, t);
    }
}

static void draw_tabs(bwin_t *b, ui_t *u, int y) {
    surface_t *s = u->s;
    int cw = u->cw;
    gfx_fill(s, 0, y, cw, TABBAR, T.dark ? RGB(28, 28, 29) : RGB(204, 204, 206));
    gfx_fill(s, 0, y + TABBAR - 1, cw, 1, T.dark ? RGB(16, 16, 16) : RGB(178, 178, 180));
    int plus_w = 28;
    int tw = (cw - plus_w) / b->ntabs;
    font_t *f = font_get(FONT_REGULAR);
    for (int i = 0; i < b->ntabs; i++) {
        tab_t *t = b->tabs[i];
        rect_t r = rect_make(i * tw, y, tw, TABBAR - 1);
        bool act = i == b->cur;
        bool hov = ui_hit(u, r);
        if (act) gfx_fill(s, r.x, r.y, r.w, r.h + 1, T.dark ? RGB(52, 52, 54) : RGB(232, 232, 234));
        else if (hov) gfx_fill(s, r.x, r.y, r.w, r.h, T.dark ? RGB(36, 36, 38) : RGB(196, 196, 198));
        if (i > 0) gfx_fill(s, r.x, r.y + 4, 1, r.h - 8, T.dark ? RGB(56, 56, 58) : RGB(176, 176, 178));
        const char *title = t->title[0] ? t->title : "Sem título";
        if (!strncmp(t->url, "about:inicio", 12)) title = "Favoritos";
        int maxw = r.w - 40;
        int w2 = MIN(text_width(f, 12, title), maxw);
        text_draw_ellipsis(s, f, 12, r.x + (r.w - w2) / 2, r.y + 17, maxw, act ? T.text : T.text2, title);
        if (t->req) ui_spinner(u, r.x + r.w - 14, r.y + r.h / 2, 6);
        rect_t xr = rect_make(r.x + 6, r.y + 5, 15, 15);
        if (hov) {
            bool xh = ui_hit(u, xr);
            if (xh) gfx_round_rect(s, xr.x, xr.y, xr.w, xr.h, 3, T.dark ? RGBA(255, 255, 255, 30) : RGBA(0, 0, 0, 24));
            glyph_xmark(s, xr.x + 2, xr.y + 2, 11, T.text2);
        }
        if (ui_clicked(u, 7100 + i * 2, xr)) b->close_tab = i;
        else if (ui_clicked(u, 7101 + i * 2, r)) { if (b->cur != i) { b->cur = i; u->focus = 0; b->hover_link = b->press_link = NULL; } }
    }
    rect_t pr = rect_make(cw - plus_w, y, plus_w, TABBAR - 1);
    if (ui_hit(u, pr)) gfx_fill(s, pr.x, pr.y, pr.w, pr.h, T.dark ? RGB(36, 36, 38) : RGB(196, 196, 198));
    gfx_fill(s, pr.x, pr.y + 4, 1, pr.h - 8, T.dark ? RGB(56, 56, 58) : RGB(176, 176, 178));
    glyph_plus2(s, pr.x + 8, pr.y + 6, 13, T.text2);
    if (ui_clicked(u, 7099, pr)) { b->nav_kind = 2; strcpy(b->nav_url, "about:inicio"); }
}

/* ============================================================ busca na página (⌘F)
 * Percorre os fragmentos diagramados (como o findString: do WebKit em kernel/web/webview.c) e guarda um retângulo por
 * ocorrência, sem diferenciar maiúsculas em ASCII. Uma frase que atravessa fragmentos é achada pelo texto juntado
 * (com o espaço entre palavras); o retângulo cobre o trecho de cada fragmento da mesma linha. A largura dentro do
 * fragmento é proporcional ao número de bytes. */
static void find_add(bwin_t *b, int x, int y, int w, int h) {
    if (b->nhits >= MAX_HITS || w <= 0 || h <= 0) return;
    b->hits[b->nhits++] = rect_make(x, y, w, h);
}

static void find_in_lines(bwin_t *b, box_t *bx, const char *q, int ql) {
    static char buf[1024];
    static int fstart[256];
    for (int i = 0; i < bx->nfrags && b->nhits < MAX_HITS; i++) {
        frag_t *f = &bx->frags[i];
        if (!f->t || f->len <= 0) continue;
        /* o fragmento e os seguintes, até cobrir uma frase do tamanho da busca */
        int bl = 0, nf = 0;
        for (int j = i; j < bx->nfrags && nf < (int)ARRAY_LEN(fstart) && bl < (int)sizeof buf - 2; j++) {
            frag_t *g = &bx->frags[j];
            fstart[nf++] = bl;
            if (!g->t) continue;
            int n = MIN(g->len, (int)sizeof buf - 2 - bl);
            memcpy(buf + bl, g->t, (usize)n);
            bl += n;
            if (g->sp && bl < (int)sizeof buf - 2) buf[bl++] = ' ';
            if (bl >= f->len + ql + 1) break;
        }
        buf[bl] = 0;
        /* só as ocorrências que começam neste fragmento; as outras são achadas no fragmento delas */
        for (int k = 0; k < f->len && k + ql <= bl; k++) {
            if (strncasecmp(buf + k, q, (usize)ql)) continue;
            int end = k + ql;   /* fim no texto juntado */
            for (int m = 0; m < nf; m++) {
                frag_t *g = &bx->frags[i + m];
                if (!g->t || g->len <= 0) continue;
                int a = fstart[m], z = fstart[m] + g->len;
                if (end <= a) break;
                int s0 = MAX(k, a) - a, s1 = MIN(end, z) - a;
                if (s1 <= s0) continue;
                if (g->y != f->y && m) break;   /* quebrou de linha: o resto fica sem destaque */
                int x0 = g->x + g->w * s0 / g->len, x1 = g->x + g->w * s1 / g->len;
                if (s1 == g->len && end > z && g->sp) x1 += g->sp;
                find_add(b, x0, g->y, MAX(2, x1 - x0), g->h);
            }
            k = end - 1;
        }
    }
}

static void find_collect(bwin_t *b, doc_t *d) {
    b->nhits = 0;
    if (!d || !d->rootbox || !b->find_q[0]) return;
    if (!b->hits) b->hits = kmalloc(sizeof(rect_t) * MAX_HITS);
    if (!b->hits) return;
    int ql = (int)strlen(b->find_q);
    /* percurso sem recursão (a pilha do kernel é curta e as árvores podem ser fundas) */
    box_t *root = d->rootbox, *x = root;
    while (x) {
        if (x->kind == B_LINES && x->nfrags) find_in_lines(b, x, b->find_q, ql);
        if (x->first) { x = x->first; continue; }
        while (x && x != root && !x->next) x = x->parent;
        if (!x || x == root) break;
        x = x->next;
    }
    /* em ordem de leitura: de cima para baixo, da esquerda para a direita */
    for (int i = 1; i < b->nhits; i++) {
        rect_t r = b->hits[i];
        int j = i - 1;
        while (j >= 0 && (b->hits[j].y > r.y || (b->hits[j].y == r.y && b->hits[j].x > r.x))) { b->hits[j + 1] = b->hits[j]; j--; }
        b->hits[j + 1] = r;
    }
}

/* refaz as ocorrências se a busca, o documento ou o layout mudaram; muda a atual para a primeira visível */
static void find_update(bwin_t *b, tab_t *t, int view_h) {
    doc_t *d = t->doc;
    bool qchg = strcmp(b->find_q, b->find_last) != 0;
    if (!qchg && d == b->find_doc && d && d->last_layout == b->find_gen) return;
    find_collect(b, d);
    b->find_doc = d;
    b->find_gen = d ? d->last_layout : 0;
    if (qchg) {
        strcpy(b->find_last, b->find_q);
        b->hit = 0;
        for (int i = 0; i < b->nhits; i++) if (b->hits[i].y >= t->scroll) { b->hit = i; break; }
        b->find_jump = b->nhits > 0;
    }
    if (b->hit >= b->nhits) b->hit = b->nhits ? b->nhits - 1 : 0;
    (void)view_h;
}

static void find_step(bwin_t *b, int dir) {
    if (!b->nhits) return;
    b->hit = (b->hit + dir + b->nhits) % b->nhits;
    b->find_jump = true;
}

static void find_open(bwin_t *b) {
    b->find_on = true;
    b->w->ui.focus = FIND_ID;
    b->w->ui.sel_anchor = 0;
    b->w->ui.caret = (int)strlen(b->find_q);
    b->find_last[0] = 0;   /* força a recontagem */
}

static void find_close(bwin_t *b) {
    b->find_on = false;
    b->nhits = 0;
    if (b->w->ui.focus == FIND_ID) b->w->ui.focus = 0;
}

/* ---------------- Senhas (kernel/include/senhas.h): guardar o login enviado e preencher o salvo */
/* campos de login de um formulário: o texto antes da primeira senha é o usuário; a senha é a última preenchida
 * (num formulário de troca de senha, a nova) */
static void pw_fields(doc_t *d, node_t *form, ctrl_t **user, ctrl_t **pass, bool filled) {
    *user = *pass = NULL;
    ctrl_t *last_text = NULL;
    bool seen_pw = false;
    for (int i = 0; i < d->nctrls; i++) {
        ctrl_t *c = d->ctrls[i];
        if (c->form != form || !c->buf) continue;
        if (c->kind == C_TEXT && !seen_pw) {
            const char *ty = node_attr(c->node, "type");
            if (ty && (!strcasecmp(ty, "search") || !strcasecmp(ty, "number") || !strcasecmp(ty, "date") || !strcasecmp(ty, "url"))) continue;
            if (!filled || c->buf[0]) last_text = c;
        } else if (c->kind == C_PASSWORD) {
            if (!seen_pw) *user = last_text;
            seen_pw = true;
            if (!filled || c->buf[0]) { *pass = c; if (!filled) break; }
        }
    }
}
static void pw_clear(bwin_t *b) { memset(b->pw_pass, 0, sizeof b->pw_pass); memset(b->pw_user, 0, sizeof b->pw_user); b->pw_on = false; }
static void pw_capture(bwin_t *b, tab_t *t, node_t *form) {
    doc_t *d = t->doc;
    char host[128];
    if (!d || !form || strncasecmp(t->url, "http", 4) || !url_host(t->url, host, sizeof host)) return;
    ctrl_t *uc, *pc;
    pw_fields(d, form, &uc, &pc, true);
    if (!pc || !pc->buf[0] || strlen(pc->buf) >= sizeof b->pw_pass) return;
    const char *user = uc ? uc->buf : "";
    if (strlen(user) >= sizeof b->pw_user) return;
    int st = senhas_status(host, user, pc->buf);
    if (st != SENHAS_NOVO && st != SENHAS_MUDOU) return;   /* já guardada, ou cofre fechado */
    pw_clear(b);
    snprintf(b->pw_host, sizeof b->pw_host, "%s", host);
    snprintf(b->pw_user, sizeof b->pw_user, "%s", user);
    snprintf(b->pw_pass, sizeof b->pw_pass, "%s", pc->buf);
    b->pw_kind = st;
    b->pw_on = true;
}
/* o campo de login ganhou o foco: preenche usuário e senha guardados para o site (uma vez por documento) */
static void pw_autofill(bwin_t *b, tab_t *t, ctrl_t *c) {
    doc_t *d = t ? t->doc : NULL;
    char host[128], user[96], pass[96];
    if (!d || !c->form || t->pw_filled || strncasecmp(t->url, "http", 4) || !url_host(t->url, host, sizeof host)) return;
    ctrl_t *uc, *pc;
    pw_fields(d, c->form, &uc, &pc, false);
    if (!pc || (c != pc && c != uc)) return;
    t->pw_filled = true;
    if (pc->buf[0]) return;
    int n = senhas_buscar(host, 0, user, sizeof user, pass, sizeof pass);
    if (n <= 0) return;
    /* com o usuário já digitado, usa o login dele */
    if (uc && uc->buf[0] && strcmp(uc->buf, user)) {
        bool found = false;
        for (int i = 1; i < n && !found; i++) if (senhas_buscar(host, i, user, sizeof user, pass, sizeof pass) && !strcmp(uc->buf, user)) found = true;
        if (!found) { memset(pass, 0, sizeof pass); return; }
    }
    if (uc && !uc->buf[0]) { strncpy(uc->buf, user, (usize)uc->cap - 1); uc->buf[uc->cap - 1] = 0; js_queue(b, uc, JSE_INPUT); }
    strncpy(pc->buf, pass, (usize)pc->cap - 1);
    pc->buf[pc->cap - 1] = 0;
    js_queue(b, pc, JSE_INPUT);
    memset(pass, 0, sizeof pass);
    snprintf(t->note, sizeof t->note, "Login de %s preenchido pelo Senhas%s", host, n > 1 ? " (há outros logins para este site no app Senhas)" : "");
    t->note_t = timer_ticks();
}
static void draw_pwbar(bwin_t *b, ui_t *u, int y) {
    surface_t *s = u->s;
    int cw = u->cw;
    gfx_fill(s, 0, y, cw, PWBAR, T.dark ? RGB(44, 44, 46) : RGB(236, 236, 236));
    gfx_fill(s, 0, y + PWBAR - 1, cw, 1, T.dark ? RGBA(255, 255, 255, 24) : RGBA(0, 0, 0, 40));
    /* chave do ícone do Senhas */
    int kx = 14, ky = y + 9;
    gfx_round_rect_grad(s, kx, ky, 22, 22, 6, RGB(110, 220, 140), RGB(40, 160, 90));
    gfx_circle_stroke(s, kx + 8, ky + 9, 3.5f, 1.8f, RGB(255, 255, 255));
    gfx_line(s, kx + 10.5f, ky + 11.5f, kx + 16, ky + 17, 1.8f, RGB(255, 255, 255));
    char msg[300];
    if (b->pw_kind == SENHAS_MUDOU) snprintf(msg, sizeof msg, "Atualizar a senha guardada de “%s” em %s?", b->pw_user, b->pw_host);
    else if (b->pw_user[0]) snprintf(msg, sizeof msg, "Salvar a senha de “%s” em %s no Senhas?", b->pw_user, b->pw_host);
    else snprintf(msg, sizeof msg, "Salvar a senha de %s no Senhas?", b->pw_host);
    int bw1 = 118, bw2 = 96, by = y + (PWBAR - 24) / 2;
    rect_t save = rect_make(cw - bw1 - 12, by, bw1, 24), later = rect_make(save.x - bw2 - 8, by, bw2, 24);
    text_draw_ellipsis(s, font_get(FONT_MEDIUM), 13, kx + 32, y + 25, later.x - kx - 44, T.text, msg);
    if (ui_button_style(u, 7320, later, "Agora Não", BTN_GRAY, true, NULL)) pw_clear(b);
    else if (ui_button_style(u, 7321, save, b->pw_kind == SENHAS_MUDOU ? "Atualizar" : "Salvar Senha", BTN_FILLED, true, NULL)) {
        if (senhas_guardar(b->pw_host, b->pw_user, b->pw_pass)) notify("Senhas", b->pw_kind == SENHAS_MUDOU ? "Senha atualizada." : "Senha salva.");
        else notify("Senhas", "Não foi possível guardar a senha (cofre fechado ou cheio).");
        pw_clear(b);
    }
}

static void draw_findbar(bwin_t *b, ui_t *u, int y) {
    surface_t *s = u->s;
    int cw = u->cw;
    gfx_fill(s, 0, y, cw, FINDBAR, T.dark ? RGB(44, 44, 46) : RGB(236, 236, 236));
    gfx_fill(s, 0, y + FINDBAR - 1, cw, 1, T.dark ? RGBA(255, 255, 255, 24) : RGBA(0, 0, 0, 40));
    int fy = y + (FINDBAR - 22) / 2;
    int done_w = 84, nav_w = 52, fw = MIN(280, cw - done_w - nav_w - 220);
    if (fw < 120) fw = 120;
    rect_t done = rect_make(cw - done_w - 10, fy, done_w, 22);
    rect_t nav = rect_make(done.x - nav_w - 10, fy, nav_w, 22);
    rect_t fr = rect_make(nav.x - fw - 8, fy, fw, 22);
    /* contagem à esquerda do campo */
    char cnt[64] = "";
    if (b->find_q[0]) {
        if (!b->nhits) snprintf(cnt, sizeof cnt, "Não encontrado");
        else if (b->nhits >= MAX_HITS) snprintf(cnt, sizeof cnt, "%d de mais de %d", b->hit + 1, MAX_HITS);
        else snprintf(cnt, sizeof cnt, "%d de %d correspondência%s", b->hit + 1, b->nhits, b->nhits == 1 ? "" : "s");
    }
    if (cnt[0]) {
        font_t *f = font_get(FONT_REGULAR);
        int tw = text_width(f, 12, cnt);
        text_draw(s, f, 12, fr.x - tw - 10, fy + 15, b->find_q[0] && !b->nhits ? RGB(215, 60, 50) : T.text2, cnt);
    }
    if (ui_searchfield(u, FIND_ID, fr, b->find_q, sizeof b->find_q)) find_step(b, (u->mods & MOD_SHIFT) ? -1 : 1);
    if (u->focus == FIND_ID && u->key == KEY_ESC) { find_close(b); u->key_used = true; u->key = 0; return; }
    bool enabled = b->nhits > 0;
    rect_t rp = rect_make(nav.x, nav.y, nav.w / 2, nav.h), rn = rect_make(nav.x + nav.w / 2, nav.y, nav.w / 2, nav.h);
    gfx_round_rect(s, nav.x, nav.y, nav.w, nav.h, 5, T.dark ? RGB(88, 88, 90) : RGB(255, 255, 255));
    gfx_round_rect_stroke(s, nav.x, nav.y, nav.w, nav.h, 5, 1, T.dark ? RGBA(255, 255, 255, 26) : RGBA(0, 0, 0, 40));
    gfx_fill(s, rn.x, rn.y + 4, 1, rn.h - 8, T.dark ? RGBA(255, 255, 255, 30) : RGBA(0, 0, 0, 40));
    glyph_chevron(s, rp.x + 5, rp.y + 3, 16, enabled ? T.control_text : T.text3, 1);
    glyph_chevron(s, rn.x + 5, rn.y + 3, 16, enabled ? T.control_text : T.text3, 0);
    if (enabled && ui_clicked(u, 7301, rp)) find_step(b, -1);
    if (enabled && ui_clicked(u, 7302, rn)) find_step(b, 1);
    if (ui_toolbar_button(u, 7303, done, "Concluído", true)) find_close(b);
}

static void draw_status(ui_t *u, rect_t view, const char *text) {
    if (!text[0]) return;
    font_t *f = font_get(FONT_REGULAR);
    int tw = MIN(text_width(f, 12, text), view.w / 2 + 120);
    int w = tw + 16, h = 21;
    int x = view.x - 1, y = view.y + view.h - h + 1;
    gfx_round_rect_ex(u->s, x, y, w, h, 0, 5, 0, 0, T.dark ? RGBA(46, 46, 48, 245) : RGBA(246, 246, 246, 245), T.dark ? RGBA(46, 46, 48, 245) : RGBA(246, 246, 246, 245));
    gfx_round_rect_stroke(u->s, x, y, w + 1, h + 6, 5, 1, T.dark ? RGBA(255, 255, 255, 30) : RGBA(0, 0, 0, 40));
    text_draw_ellipsis(u->s, f, 12, x + 8, y + 15, tw, T.text2, text);
}

/* ⌘D */
static void hz_toggle_fav(tab_t *t) {
    if (!t->doc || hz_hist_skip(t->url)) {
        snprintf(t->note, sizeof t->note, "Esta página não pode ir para os favoritos.");
    } else {
        bool on = uf_toggle(t->url, t->title);
        if (on) snprintf(t->note, sizeof t->note, "Adicionada aos favoritos: %s", t->title[0] ? t->title : t->url);
        else if (nuf >= UF_MAX && uf_find(t->url) < 0) snprintf(t->note, sizeof t->note, "Os favoritos estão cheios (%d páginas).", UF_MAX);
        else snprintf(t->note, sizeof t->note, "Removida dos favoritos: %s", t->title[0] ? t->title : t->url);
    }
    t->note_t = timer_ticks();
}

/* ⌥⌘U: o código-fonte numa aba nova, da cópia guardada (sem buscar de novo) */
static void hz_show_source(bwin_t *b, tab_t *t) {
    if (!strncmp(t->url, "view-source:", 12)) return;
    char *vs = kmalloc(HZ_URL);
    if (!vs) return;
    snprintf(vs, HZ_URL, "view-source:%s", t->url);
    if (!t->src) { add_tab(b, vs, false); kfree(vs); return; }
    u8 *copy = kmalloc(t->srclen);
    if (!copy) { kfree(vs); return; }
    memcpy(copy, t->src, t->srclen);
    usize len = t->srclen;
    char title[200];
    snprintf(title, sizeof title, "Código-fonte de %s", t->url);
    add_tab(b, "about:blank", false);
    tab_t *nt = cur_tab(b);
    if (nt && nt != t) {
        doc_t *d = doc_from_text(copy, len, vs, title);
        if (d) { commit(nt, d, vs, false, 0); strncpy(nt->title, title, sizeof nt->title - 1); if (nt->nhist) hent_set(&nt->hist[nt->hpos], vs); }
    }
    kfree(copy);
    kfree(vs);
}

static void paint(window_t *w, ui_t *u) {
    bwin_t *b = w->data;
    if (!b) return;
    tab_t *t = cur_tab(b);
    if (!t) return;
    g_paint_b = b;
    surface_t *s = u->s;
    /* tema mudou: regenera páginas internas */
    for (int i = 0; i < b->ntabs; i++) {
        tab_t *x = b->tabs[i];
        if (x->about && x->about_dark != T.dark && !x->req) {
            int sc = x->scroll;
            char *url = strdup(x->url);
            if (url) { load_local(x, url, false, sc); kfree(url); }
        }
    }
    /* atalhos de teclado */
    if (u->key && (u->mods & (MOD_CMD | MOD_CTRL))) {
        int k = tolower(u->key);
        bool used = true;
        if (k == 't') { b->nav_kind = 2; strcpy(b->nav_url, "about:inicio"); }
        else if (k == 'n') { new_window("about:inicio"); }
        else if (k == 'w') b->close_tab = b->cur;
        else if (k == 'l' && !(u->mods & MOD_ALT)) {
            u->focus = ADDR_ID;
            strncpy(b->addr, strncmp(t->url, "about:inicio", 12) ? t->url : "", sizeof b->addr - 1);
            u->sel_anchor = 0;
            u->caret = (int)strlen(b->addr);
            u->caret_blink = u->now;
        }
        else if (k == 'r') tab_reload(b, t);
        else if (k == '[' || u->key == KEY_LEFT) tab_go_history(b, t, -1);
        else if (k == ']' || u->key == KEY_RIGHT) tab_go_history(b, t, +1);
        else if (k == '=' || k == '+') { t->zoom = MIN(3.0f, t->zoom * 1.1f); }
        else if (k == '-') { t->zoom = MAX(0.5f, t->zoom / 1.1f); }
        else if (k == '0') { t->zoom = 1; }
        else if (k == 'f') find_open(b);
        else if (k == 'g') { if (!b->find_on) find_open(b); else find_step(b, (u->mods & MOD_SHIFT) ? -1 : 1); }
        else if (k == 'd') hz_toggle_fav(t);
        else if (k == 'y') { b->nav_kind = 2; strcpy(b->nav_url, "about:historico"); }
        else if (k == 'u' && (u->mods & MOD_ALT)) hz_show_source(b, t);
        else if (k == 'l' && (u->mods & MOD_ALT)) { b->nav_kind = 2; strcpy(b->nav_url, "about:downloads"); }
        else if (u->key == KEY_TAB) { b->cur = (b->cur + 1) % b->ntabs; u->focus = 0; }
        else used = false;
        if (used) { u->key = 0; u->key_used = true; u->text[0] = 0; }
        t = cur_tab(b);
    }
    int tabs_h = b->ntabs > 1 ? TABBAR : 0;
    int find_h = (b->find_on ? FINDBAR : 0) + (b->pw_on ? PWBAR : 0);
    rect_t view = rect_make(0, TOOLBAR + tabs_h + find_h, u->cw, u->ch - TOOLBAR - tabs_h - find_h);
    g_view = view;
    doc_t *d = t->doc;
    if (t->js) js_page_viewport(t->js, view.w, view.h, t->scroll);
    /* keydown para o JavaScript (campo em foco ou corpo da página) */
    if (t->js && d && u->key && !u->key_used && u->focus != ADDR_ID && u->focus != FIND_ID) {
        node_t *tg = d->body;
        for (int i = 0; i < d->nctrls; i++) if ((u32)d->ctrls[i]->id == u->focus) { tg = d->ctrls[i]->node; break; }
        if (js_page_event(t->js, tg, JSE_KEYDOWN, u->key, u->mods)) { u->key = 0; u->text[0] = 0; u->key_used = true; }
        d = t->doc;
    }
    /* layout em cache: só refaz quando largura/zoom/conteúdo mudam */
    if (d) {
        u64 gap = MAX(400, (u64)d->layout_ms * 4);
        bool img_ready = t->img_dirty && timer_ticks() - d->last_layout > gap && (timer_ticks() - t->img_dirty_t > 120 || !images_loading(t));
        if (img_ready) { t->img_dirty = false; d->need_layout = true; }
        if (d->need_layout || d->layout_w != view.w || d->zoom != t->zoom || d->need_style) {
            d->zoom = t->zoom;
            doc_layout(d, view.w, view.h, t->zoom);
            if (t->frag[0]) {
                int y = doc_anchor_y(d, t->frag);
                if (y >= 0) t->scroll = y;
                t->frag[0] = 0;
            }
        }
        if (strcmp(t->title, d->title) && d->title[0]) { strncpy(t->title, d->title, sizeof t->title - 1); gh_title(t->url, d->title); }
    }
    /* busca na página: recontagem e rolagem até a ocorrência atual */
    if (b->find_on) {
        find_update(b, t, view.h);
        if (b->find_jump && b->nhits) {
            rect_t h = b->hits[b->hit];
            if (h.y < t->scroll + 20 || h.y + h.h > t->scroll + view.h - 30) t->scroll = h.y - view.h / 3;
        }
        b->find_jump = false;
    }
    int content_h = d ? d->height : 0;
    int maxs = MAX(0, content_h - view.h);
    /* teclado de rolagem (só sem campo em foco) */
    if (u->key && !u->key_used && !u->focus && d) {
        int k = u->key;
        bool used = true;
        if (k == ' ' && !(u->mods & MOD_SHIFT)) t->scroll += view.h - 40;
        else if (k == ' ' || k == KEY_PGUP) t->scroll -= view.h - 40;
        else if (k == KEY_PGDN) t->scroll += view.h - 40;
        else if (k == KEY_DOWN) t->scroll += 40;
        else if (k == KEY_UP) t->scroll -= 40;
        else if (k == KEY_HOME) t->scroll = 0;
        else if (k == KEY_END) t->scroll = maxs;
        else if (k == KEY_BACKSPACE) tab_go_history(b, t, (u->mods & MOD_SHIFT) ? 1 : -1);
        else used = false;
        if (used) { u->key_used = true; u->key = 0; }
    }
    t->scroll = CLAMP(t->scroll, 0, maxs);
    /* página */
    node_t *hover = NULL;
    b->status[0] = 0;
    if (d && u->inside && rect_contains(view, u->mx, u->my)) {
        frag_t *f = doc_hit(d, u->mx - view.x, u->my - view.y + t->scroll, NULL);
        if (f && f->node && f->node->link) {
            hover = f->node->link;
            const char *href = node_attr(hover, "href");
            if (href) {
                char abs[600];
                url_resolve(d->base, href, abs, sizeof abs);
                strncpy(b->status, abs, sizeof b->status - 1);
            }
        }
    }
    b->hover_link = hover;
    if (d) {
        bool need = !b->cache || b->cache->w != view.w || b->cache->h != view.h || b->c_doc != d || b->c_gen != d->last_layout ||
                    b->c_scroll != t->scroll || b->c_hover != hover || b->c_dark != T.dark;
        if (need && view.w > 0 && view.h > 0) {
            if (!b->cache) b->cache = surface_new(view.w, view.h);
            else surface_resize(b->cache, view.w, view.h);
            ui_t tmp = *u;
            tmp.s = b->cache;
            surface_reset_clip(b->cache);
            b->nrec = 0;
            g_record = true;
            doc_paint(d, &tmp, rect_make(0, 0, view.w, view.h), t->scroll, hover);
            g_record = false;
            b->c_doc = d; b->c_gen = d->last_layout; b->c_scroll = t->scroll; b->c_hover = hover; b->c_dark = T.dark;
        }
        if (b->cache) {
            gfx_blit(s, b->cache, view.x, view.y);
            rect_t pc = surface_push_clip(s, view);
            for (int i = 0; i < b->nrec; i++) {
                rect_t r = b->rec[i].r;
                r.x += view.x; r.y += view.y;
                paint_control_real(u, d, b->rec[i].c, r);
            }
            /* ocorrências da busca: amarelo claro, a atual mais forte */
            if (b->find_on && b->find_doc == d)
                for (int i = 0; i < b->nhits; i++) {
                    rect_t h = b->hits[i];
                    int y = h.y - t->scroll + view.y;
                    if (y + h.h < view.y || y > view.y + view.h) continue;
                    if (i == b->hit) {
                        gfx_round_rect(s, h.x + view.x - 2, y - 1, h.w + 4, h.h + 2, 3, RGBA(255, 214, 10, 170));
                        gfx_round_rect_stroke(s, h.x + view.x - 2, y - 1, h.w + 4, h.h + 2, 3, 1, RGBA(200, 140, 0, 220));
                    } else gfx_fill(s, h.x + view.x, y, h.w, h.h, RGBA(255, 235, 59, 90));
                }
            surface_pop_clip(s, pc);
        }
    }
    else gfx_fill(s, view.x, view.y, view.w, view.h, T.dark ? RGB(30, 30, 30) : RGB(255, 255, 255));
    if (hover && rect_contains(view, u->mx, u->my) && u->cursor == CURSOR_ARROW) u->cursor = CURSOR_HAND;
    if (u->pressed && rect_contains(view, u->mx, u->my)) { b->press_link = hover; b->press_in_view = true; }
    /* eventos de controles e cliques para o JavaScript */
    bool js_prevented = false;
    if (t->js && d) {
        for (int i = 0; i < b->njsq; i++) js_page_event(t->js, b->jsq[i].c->node, b->jsq[i].type, 0, u->mods);
        if (u->released && b->press_in_view && rect_contains(view, u->mx, u->my)) {
            node_t *tg = b->js_clicked ? b->js_clicked->node : js_hit_node(d, u->mx - view.x, u->my - view.y + t->scroll);
            if (js_page_event(t->js, tg, JSE_CLICK, 0, u->mods)) {
                js_prevented = true;
                if (b->js_clicked && b->submitter == b->js_clicked) { b->submit_form = NULL; b->submitter = NULL; }
            }
            u->repaint = true;
        }
    }
    b->njsq = 0;
    b->js_clicked = NULL;
    if (u->released) b->press_in_view = false;
    if (js_prevented) b->press_link = NULL;
    if (u->released && b->press_link && b->press_link == hover && d) {
        const char *href = node_attr(hover, "href");
        if (href && *href) {
            char abs[1024];
            url_resolve(d->base, href, abs, sizeof abs);
            while (*href == ' ') href++;
            if (!strncasecmp(href, "javascript:", 11)) { if (t->js) js_page_eval_url(t->js, href + 11); }
            else if (!strncasecmp(abs, "javascript:", 11)) {}
            else {
                b->nav_kind = (u->mods & (MOD_CMD | MOD_CTRL)) ? 2 : 1;
                strncpy(b->nav_url, abs, sizeof b->nav_url - 1);
                b->nav_url[sizeof b->nav_url - 1] = 0;
            }
        }
        b->press_link = NULL;
    }
    if (u->released) b->press_link = NULL;
    ui_scroll(u, 7200, view, MAX(content_h, view.h), &t->scroll);
    /* barra de abas e de ferramentas */
    if (tabs_h) draw_tabs(b, u, TOOLBAR);
    draw_toolbar(b, t, u);
    if (b->find_on) draw_findbar(b, u, TOOLBAR + tabs_h);
    if (b->pw_on) draw_pwbar(b, u, TOOLBAR + tabs_h + (b->find_on ? FINDBAR : 0));
    if (t->req && !b->status[0]) {
        char host[128];
        snprintf(b->status, sizeof b->status, "Carregando %s…", url_host(t->req_url, host, sizeof host) ? host : t->req_url);
    }
    if (!b->status[0] && t->note[0]) {
        if (timer_ticks() - t->note_t < 6000) { strncpy(b->status, t->note, sizeof b->status - 1); u->repaint = true; }
        else t->note[0] = 0;
    }
    if (!b->status[0] && t->js && js_page_errors(t->js))
        snprintf(b->status, sizeof b->status, "JavaScript: %d erro(s) nesta página (Visualizar > Console JavaScript)", js_page_errors(t->js));
    draw_status(u, view, b->status);
    /* título da janela */
    char wt[96];
    const char *title = t->title[0] ? t->title : "Horizonte";
    if (!strncmp(t->url, "about:inicio", 12)) title = "Favoritos";
    snprintf(wt, sizeof wt, "%s", title);
    wm_set_title(w, wt);
    if (t->req || images_loading(t)) u->repaint = true;
    /* ações adiadas */
    if (b->submit_form) {
        node_t *f = b->submit_form;
        ctrl_t *sb = b->submitter;
        b->submit_form = NULL;
        b->submitter = NULL;
        pw_capture(b, t, f);   /* também quando o script cancela o envio e faz o login por fetch */
        /* o evento submit pode ser cancelado pelo script (validação de formulário) */
        if (!(t->js && js_page_event(t->js, f, JSE_SUBMIT, 0, 0))) submit_form(b, t, f, sb);
        u->clicked_any = true;
    }
    if (b->nav_kind) {
        int k = b->nav_kind;
        b->nav_kind = 0;
        if (k == 2) add_tab(b, b->nav_url, !strcmp(b->nav_url, "about:inicio"));
        else tab_navigate(b, t, b->nav_url, true);
        b->hover_link = b->press_link = NULL;
        u->clicked_any = true;
    }
    if (b->close_tab >= 0) {
        int i = b->close_tab;
        b->close_tab = -1;
        close_tab(b, i);
        u->clicked_any = true;
    }
    g_paint_b = NULL;
}

/* ============================================================ app */
static void tick(app_t *a) {
    static u64 last;
    u64 now = timer_ticks();
    if (now - last < 10) return;
    last = now;
    cookies_sync();   /* pote de cookies em ~/Biblioteca/Cookies (carrega na troca de conta, grava o que mudou) */
    for (bwin_t *b = bwins; b; b = b->next) {
        if (b->w->closing) continue;
        bool changed = false;
        for (int i = 0; i < b->ntabs; i++) {
            tab_t *t = b->tabs[i];
            if (t->req) {
                finish_request(t);
                if (!t->req) changed = true;
            }
            if (i == b->cur && pump_images(t)) changed = true;
            if (i == b->cur && t->doc && frames_pump(t->doc)) changed = true;
            if (css_pump(t)) changed = true;
            if (t->js) {
                if (js_page_tick(t->js)) changed = true;
                int sc = js_page_take_scroll(t->js);
                if (sc >= 0) { t->scroll = sc; changed = true; }
                node_t *f = js_page_take_submit(t->js);
                if (f) { submit_form(b, t, f, NULL); changed = true; }
            }
            if (t->js) {
                bool rl = false;
                const char *nu = js_page_take_nav(t->js, &rl);
                if (nu) {
                    char *url = strdup(nu);
                    if (rl) tab_reload(b, t); else if (url) tab_navigate(b, t, url, true);
                    kfree(url);
                    changed = true;
                }
            }
        }
        tab_t *t = cur_tab(b);
        if (t && t->img_dirty && now - t->img_dirty_t > 150) changed = true;
        if (changed) wm_invalidate(b->w);
    }
}

void browser_open_url(const char *url) {
    bwin_t *b = front_bwin();
    if (!b) { new_window(url); return; }
    tab_t *t = cur_tab(b);
    if (t) tab_navigate(b, t, url, true);
    wm_focus(b->w);
    wm_invalidate(b->w);
}

/* O motor próprio do Horizonte, de reserva: o principal é o Chromium (launchsvc.c, horizonte_motor_abrir), que abre as
 * janelas dele; este vale quando o Chromium não está instalado, não inicia ou cai ao abrir, e para as páginas about:. */
void horizonte_legado_abrir(const char *url) {
    app_horizonte.running = true;
    browser_open_url(url);
}

static void launch(app_t *a) {
    cookies_sync();
    if (horizonte_motor_abrir(NULL)) return;   /* o motor Chromium: abre ou traz as janelas dele */
    bwin_t *b = front_bwin();
    if (b) {
        /* já aberto: nova aba na janela da frente */
        add_tab(b, "about:inicio", true);
        wm_focus(b->w);
        return;
    }
    new_window("about:inicio");
}

static menu_item_t m_file[] = {
    {"Nova Janela", "⌘N", M_NEWWIN}, {"Nova Aba", "⌘T", M_NEWTAB}, {"Abrir Local…", "⌘L", M_OPENLOC}, {NULL},
    {"Fechar Aba", "⌘W", M_CLOSETAB},
};
static menu_item_t m_edit[] = {
    {"Buscar…", "⌘F", M_FIND}, {"Buscar Seguinte", "⌘G", M_FINDNEXT}, {"Buscar Anterior", "⇧⌘G", M_FINDPREV},
};
static menu_item_t m_view[] = {
    {"Recarregar Página", "⌘R", M_RELOAD}, {NULL}, {"Aumentar Zoom", "⌘+", M_ZOOMIN}, {"Reduzir Zoom", "⌘−", M_ZOOMOUT},
    {"Tamanho Real", "⌘0", M_ZOOM0}, {NULL}, {"Mostrar Código-Fonte", "⌥⌘U", M_SOURCE}, {NULL},
    {"Ativar JavaScript", NULL, M_JS, false, true}, {"Console JavaScript", NULL, M_JSCON},
};
static menu_item_t m_hist[] = {
    {"Voltar", "⌘[", M_BACK}, {"Avançar", "⌘]", M_FWD}, {NULL}, {"Mostrar Todo o Histórico", "⌘Y", M_HISTALL},
    {"Downloads", "⌥⌘L", M_DOWNLOADS}, {NULL}, {"Favoritos", "⇧⌘H", M_HOME}, {"Ajuda do mOS", NULL, M_HELP},
};
static menu_item_t m_favs[] = {
    {"Adicionar aos Favoritos", "⌘D", M_ADDFAV}, {"Mostrar Favoritos", NULL, M_HOME}, {NULL},
    {"Wikipédia", NULL, M_FAV0 + 0}, {"DuckDuckGo Lite", NULL, M_FAV0 + 1}, {"Hacker News", NULL, M_FAV0 + 2},
    {"example.com", NULL, M_FAV0 + 3}, {"NeverSSL", NULL, M_FAV0 + 4}, {"Exemplo local", NULL, M_FAV0 + 10},
};
static menu_t menus[] = {
    {"Arquivo", m_file, ARRAY_LEN(m_file)}, {"Editar", m_edit, ARRAY_LEN(m_edit)}, {"Visualizar", m_view, ARRAY_LEN(m_view)},
    {"Histórico", m_hist, ARRAY_LEN(m_hist)}, {"Favoritos", m_favs, ARRAY_LEN(m_favs)},
};

static void on_menu(app_t *a, int act) {
    if (act == 2001) { about_open(); return; }
    if (act == M_NEWWIN) { new_window("about:inicio"); return; }
    bwin_t *b = front_bwin();
    if (!b) { new_window("about:inicio"); b = front_bwin(); if (!b) return; }
    tab_t *t = cur_tab(b);
    if (!t) return;
    switch (act) {
    case M_NEWTAB: add_tab(b, "about:inicio", true); break;
    case M_OPENLOC:
        b->w->ui.focus = ADDR_ID;
        strncpy(b->addr, strncmp(t->url, "about:inicio", 12) ? t->url : "", sizeof b->addr - 1);
        b->w->ui.sel_anchor = 0;
        b->w->ui.caret = (int)strlen(b->addr);
        break;
    case M_CLOSETAB: close_tab(b, b->cur); break;
    case M_RELOAD: tab_reload(b, t); break;
    case M_ZOOMIN: t->zoom = MIN(3.0f, t->zoom * 1.1f); break;
    case M_ZOOMOUT: t->zoom = MAX(0.5f, t->zoom / 1.1f); break;
    case M_ZOOM0: t->zoom = 1; break;
    case M_JS:
        js_enabled = !js_enabled;
        for (u32 i = 0; i < ARRAY_LEN(m_view); i++) if (m_view[i].action == M_JS) m_view[i].checked = js_enabled;
        tab_reload(b, t);
        break;
    case M_JSCON: {
        sbuf_t s = {0};
        sb_puts(&s, t->js ? js_page_console(t->js) : "(o JavaScript não está ativo nesta página)\n");
        if (t->js) sb_printf(&s, "\n-- %d erro(s); heap do motor: %u KiB\n", js_page_errors(t->js), (u32)(js_heap_bytes() / 1024));
        add_tab(b, "about:blank", false);
        tab_t *nt = cur_tab(b);
        doc_t *dd = doc_from_text((const u8 *)(s.p ? s.p : ""), (usize)s.len, "about:console", "Console JavaScript");
        sb_free(&s);
        if (nt && dd) { commit(nt, dd, "about:console", false, 0); strcpy(nt->title, "Console JavaScript"); }
        break;
    }
    case M_BACK: tab_go_history(b, t, -1); break;
    case M_FWD: tab_go_history(b, t, 1); break;
    case M_HOME: tab_navigate(b, t, "about:inicio", true); break;
    case M_HELP: tab_navigate(b, t, "about:ajuda", true); break;
    case M_FIND: find_open(b); break;
    case M_FINDNEXT: if (!b->find_on) find_open(b); else find_step(b, 1); break;
    case M_FINDPREV: if (!b->find_on) find_open(b); else find_step(b, -1); break;
    case M_SOURCE: hz_show_source(b, t); break;
    case M_HISTALL: add_tab(b, "about:historico", false); break;
    case M_DOWNLOADS: add_tab(b, "about:downloads", false); break;
    case M_ADDFAV: hz_toggle_fav(t); break;
    default:
        if (act >= M_FAV0 && act < M_FAV0 + (int)ARRAY_LEN(favs)) tab_navigate(b, t, favs[act - M_FAV0].url, true);
    }
    if (b->w) wm_invalidate(b->w);
}

static void on_quit(app_t *a) { (void)a; cookies_sync(); cookies_save_now(); horizonte_motor_encerrar(); }   /* o motor Chromium encerra junto */

app_t app_horizonte = {
    .name = "Horizonte", .exec = "horizonte", .draw_icon = icon_horizonte, .launch = launch, .tick = tick, .on_menu = on_menu,
    .on_quit = on_quit, .menus = menus, .nmenus = ARRAY_LEN(menus), .pinned = true,
};
