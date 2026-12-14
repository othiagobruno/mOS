/* mOS — Podcasts: assinaturas por URL de feed RSS ou pela busca pública do iTunes, episódios por programa e "Novos"
 * (os recentes de todas as assinaturas), atualização manual e a cada 4 horas, download do MP3 para
 * ~/Música/Podcasts/<programa>/ com progresso, reprodução com voltar 15 s / avançar 30 s / barra arrastável,
 * posição lembrada por episódio e "ouvido" no fim. Continua tocando com a janela fechada, como a Música.
 *
 * Dados em ~/Biblioteca/Podcasts: assinaturas.tsv, estado.tsv (posição e ouvido de cada episódio),
 * feeds/<id>.xml (cópia do último feed) e capas/<id>.bmp. O parser do RSS e do JSON da busca está em
 * podcasts_rss.h (testado no host por tools/podcasts_host.c).
 *
 * Reprodução: um episódio de 1 h em PCM estéreo de 48 kHz dá ~690 MB, então o MP3 não vira PCM inteiro (o
 * kit_stream do audiostream.c guarda a faixa toda na memória). Aqui o minimp3 (o mesmo do audiostream.c, só as
 * declarações) decodifica alguns décimos de segundo à frente do relógio, lendo o arquivo em janelas de 64 KiB com
 * vfs_read_at (serve também para arquivo grande paginado do disco), com a mesma reamostragem para 48 kHz. */
#include "kit.h"
#include "minimp3_kernel.h"   /* só as declarações: a implementação é a do audiostream.c */
#include "podcasts_rss.h"

extern app_t app_podcasts;
#define MAXS 32
#define NHITS 30
#define REFRESH_SECS (4 * 3600)
#define NEST 8192             /* estados de episódio (tabela de espalhamento) */
#define PLBUF (64 * 1024)
#define DLQ 24

enum { V_NEW, V_DL, V_SEARCH, V_SHOW };

typedef struct {
    char url[POD_URL];
    char id[12];              /* hash da URL em hexa: nome dos arquivos de cache */
    u32 h;
    char title[POD_TITLE], author[120];
    pod_feed_t f;
    surface_t *cover, *thumb; /* 160 e 48 px */
    bool cover_tried;
    char cover_url[POD_URL];
    http_req_t *req;
    i64 fetched;              /* kit_now_secs da última tentativa */
    char err[120];
    bool fresh;               /* acabou de ser assinado: se o primeiro feed falhar, a assinatura sai */
    bool manual;              /* atualização pedida pelo usuário (não avisa de novos) */
    i64 newest;               /* data do episódio mais novo já visto */
} show_t;

typedef struct { u32 sh, gid, pos; u8 played, used; } est_t;   /* pos em segundos */

typedef struct { int sh, idx; } ref_t;

static struct {
    window_t *w;
    bool loaded;
    show_t s[MAXS];
    int ns;
    int view, cur, scroll;
    int sel_sh;
    u32 sel_gid;
    /* busca */
    char q[96], feedurl[POD_URL];
    http_req_t *sreq;
    pod_hit_t hits[NHITS];
    surface_t *hart[NHITS];
    bool hart_tried[NHITS];
    int nhits;
    bool searched;
    char serr[140];
    http_req_t *areq;
    int aidx;
    /* capas */
    http_req_t *creq;
    int cidx;
    /* download */
    http_req_t *dreq;
    int d_sh;
    u32 d_gid;
    bool d_play;
    char d_path[320];
    struct { int sh; u32 gid; bool play; } dq[DLQ];
    int ndq;
    /* listas derivadas */
    ref_t newl[80];
    int nnew;
    ref_t *dll;
    int ndl, cdl;
    bool lists_dirty;
    /* estado dos episódios */
    est_t *es;
    bool es_dirty;
    u64 es_saved;
    i64 tzoff;                /* local - UTC, em segundos */
    u64 last_inv;
    bool dragging;
    u32 drag_frame;
} PC = {.cur = -1, .sel_sh = -1, .d_sh = -1, .cidx = -1, .aidx = -1};

/* ------------------------------------------------------------ caminhos */
static const char *lib_path(const char *file, char *out, int n) { return kit_lib("Podcasts", file, out, n); }
static const char *sub_path(const char *sub, const char *file, char *out, int n) {
    char d[64];
    snprintf(d, sizeof d, "Podcasts/%s", sub);
    return kit_lib(d, file, out, n);
}
static show_t *show_by_hash(u32 h, int *idx) {
    for (int i = 0; i < PC.ns; i++) if (PC.s[i].h == h) { if (idx) *idx = i; return &PC.s[i]; }
    return NULL;
}
static const char *show_name(show_t *s) { return s->f.title[0] ? s->f.title : s->title[0] ? s->title : s->url; }
/* ~/Música/Podcasts/<programa>/<episódio>.mp3 */
static void ep_dir(show_t *s, char *out, int n) {
    char a[96];
    pod_safe_name(show_name(s), a, sizeof a);
    snprintf(out, n, "%s/Música/Podcasts/%s", CUR_HOME, a);
}
static void ep_file(pod_item_t *it, char *out, int n) {
    char b[120];
    pod_safe_name(it->title[0] ? it->title : it->guid, b, sizeof b);
    snprintf(out, n, "%s.mp3", b);
}
static void ep_path(show_t *s, pod_item_t *it, char *out, int n) {
    char d[260], f[128];
    ep_dir(s, d, sizeof d);
    ep_file(it, f, sizeof f);
    snprintf(out, n, "%s/%s", d, f);
}
static bool ep_downloaded(show_t *s, pod_item_t *it) {
    char p[320];
    ep_path(s, it, p, sizeof p);
    vnode_t *v = vfs_lookup_meta(p);
    return v && !v->dir && v->size;
}
static pod_item_t *item_by_gid(show_t *s, u32 gid, int *idx) {
    for (int i = 0; i < s->f.n; i++) if (s->f.items[i].gid == gid) { if (idx) *idx = i; return &s->f.items[i]; }
    return NULL;
}

/* ------------------------------------------------------------ estado dos episódios */
static est_t *est_get(u32 sh, u32 gid, bool create) {
    if (!PC.es) { if (!create) return NULL; PC.es = kcalloc(NEST, sizeof(est_t)); if (!PC.es) return NULL; }
    u32 h = (sh * 2654435761u) ^ gid;
    for (int k = 0; k < NEST; k++) {
        est_t *e = &PC.es[(h + (u32)k) % NEST];
        if (e->used && e->sh == sh && e->gid == gid) return e;
        if (!e->used) {
            if (!create) return NULL;
            e->used = 1; e->sh = sh; e->gid = gid; e->pos = 0; e->played = 0;
            return e;
        }
    }
    return NULL;
}
static void est_save(void) {
    if (!PC.es) return;
    sbuf_t b = {0};
    for (int i = 0; i < NEST; i++) {
        est_t *e = &PC.es[i];
        if (e->used && (e->pos || e->played)) sb_printf(&b, "E\t%08x\t%08x\t%u\t%u\n", e->sh, e->gid, e->pos, e->played);
    }
    char p[200];
    kit_save(lib_path("estado.tsv", p, sizeof p), &b);
    PC.es_dirty = false;
    PC.es_saved = timer_ticks();
}
static void est_load(void) {
    char p[200];
    char *buf = kit_read(lib_path("estado.tsv", p, sizeof p), NULL);
    if (!buf) return;
    char *cur = buf, *ln, *f[6];
    while ((ln = kit_line(&cur))) {
        if (kit_split(ln, f, 6) < 5 || strcmp(f[0], "E")) continue;
        est_t *e = est_get((u32)strtol(f[1], NULL, 16), (u32)strtol(f[2], NULL, 16), true);
        if (e) { e->pos = (u32)atoi(f[3]); e->played = (u8)atoi(f[4]); }
    }
    kfree(buf);
}

/* ------------------------------------------------------------ assinaturas */
static void subs_save(void) {
    sbuf_t b = {0};
    for (int i = 0; i < PC.ns; i++) {
        show_t *s = &PC.s[i];
        if (s->fresh) continue;
        char t[POD_TITLE], a[120];
        kit_field(t, sizeof t, show_name(s));
        kit_field(a, sizeof a, s->f.author[0] ? s->f.author : s->author);
        sb_printf(&b, "S\t%s\t%s\t%s\t%lld\t%lld\n", s->url, t, a, (long long)s->fetched, (long long)s->newest);
    }
    char p[200];
    kit_save(lib_path("assinaturas.tsv", p, sizeof p), &b);
}
static void cover_set(show_t *s, surface_t *img) {
    if (s->cover) surface_free(s->cover);
    if (s->thumb) surface_free(s->thumb);
    s->cover = image_scale(img, 160, 160);
    s->thumb = image_scale(img, 48, 48);
}
static void show_free(show_t *s) {
    if (s->req) http_free(s->req);
    if (s->cover) surface_free(s->cover);
    if (s->thumb) surface_free(s->thumb);
    pod_feed_free(&s->f);
    memset(s, 0, sizeof *s);
}
static show_t *show_add(const char *url) {
    u32 h = pod_hash(url);
    show_t *old = show_by_hash(h, NULL);
    if (old || PC.ns >= MAXS) return old;
    show_t *s = &PC.s[PC.ns++];
    memset(s, 0, sizeof *s);
    snprintf(s->url, sizeof s->url, "%s", url);
    s->h = h;
    snprintf(s->id, sizeof s->id, "%08x", h);
    return s;
}
/* lê o feed guardado (ao abrir) */
static void show_load_cache(show_t *s) {
    char p[220], n[24];
    snprintf(n, sizeof n, "%s.xml", s->id);
    char *x = kit_read(sub_path("feeds", n, p, sizeof p), NULL);
    if (x) {
        static pod_feed_t f;   /* ~3 KiB: fora da pilha */
        if (pod_rss_parse(x, &f)) { pod_feed_free(&s->f); s->f = f; }
        else pod_feed_free(&f);
        kfree(x);
    }
    char c[220];
    snprintf(c, sizeof c, "%s.bmp", s->id);
    surface_t *img = kit_load_image(sub_path("capas", c, c, sizeof c));
    if (img) { cover_set(s, img); surface_free(img); s->cover_tried = true; snprintf(s->cover_url, sizeof s->cover_url, "%s", s->f.image); }
}
static void subs_load(void) {
    char p[200];
    char *buf = kit_read(lib_path("assinaturas.tsv", p, sizeof p), NULL);
    if (!buf) return;
    char *cur = buf, *ln, *f[8];
    while ((ln = kit_line(&cur)) && PC.ns < MAXS) {
        int n = kit_split(ln, f, 8);
        if (n < 2 || strcmp(f[0], "S") || !f[1][0]) continue;
        show_t *s = show_add(f[1]);
        if (!s) continue;
        if (n > 2) snprintf(s->title, sizeof s->title, "%s", f[2]);
        if (n > 3) snprintf(s->author, sizeof s->author, "%s", f[3]);
        if (n > 4) s->fetched = (i64)strtol(f[4], NULL, 10);
        if (n > 5) s->newest = (i64)strtol(f[5], NULL, 10);
        show_load_cache(s);
    }
    kfree(buf);
}
static void show_remove(int i) {
    if (i < 0 || i >= PC.ns) return;
    show_t *s = &PC.s[i];
    char p[220], n[24];
    snprintf(n, sizeof n, "%s.xml", s->id);
    vnode_t *v = vfs_lookup(sub_path("feeds", n, p, sizeof p));
    if (v) vfs_delete(v);
    snprintf(n, sizeof n, "%s.bmp", s->id);
    v = vfs_lookup(sub_path("capas", n, p, sizeof p));
    if (v) vfs_delete(v);
    if (PC.creq && PC.cidx == i) { http_free(PC.creq); PC.creq = NULL; PC.cidx = -1; }
    else if (PC.creq && PC.cidx > i) PC.cidx--;
    show_free(s);
    memmove(&PC.s[i], &PC.s[i + 1], (usize)(PC.ns - i - 1) * sizeof(show_t));
    PC.ns--;
    memset(&PC.s[PC.ns], 0, sizeof(show_t));
    /* referências por índice que mudaram de lugar */
    if (PC.d_sh == i) PC.d_sh = -1; else if (PC.d_sh > i) PC.d_sh--;
    for (int k = 0; k < PC.ndq; k++) if (PC.dq[k].sh > i) PC.dq[k].sh--; else if (PC.dq[k].sh == i) PC.dq[k].sh = -1;
    if (PC.cur == i) { PC.cur = -1; PC.view = V_NEW; } else if (PC.cur > i) PC.cur--;
    if (PC.sel_sh == i) PC.sel_sh = -1; else if (PC.sel_sh > i) PC.sel_sh--;
    PC.lists_dirty = true;
    subs_save();
}

/* ------------------------------------------------------------ rede: feeds */
static void feed_fetch(show_t *s, bool manual) {
    if (s->req) return;
    s->req = http_get(s->url);
    s->fetched = kit_now_secs();
    s->manual = manual;
    if (!s->req) snprintf(s->err, sizeof s->err, "Sem conexão com a internet.");
    else s->req->max_body = 32u << 20;
}
static void feed_done(int i, int st) {
    show_t *s = &PC.s[i];
    http_req_t *r = s->req;
    s->req = NULL;
    bool ok = false;
    if (st > 0 && r->status == 200 && r->body && r->body_len) {
        char *x = kmalloc(r->body_len + 1);
        if (x) {
            memcpy(x, r->body, r->body_len);
            x[r->body_len] = 0;
            static pod_feed_t f;   /* ~3 KiB: fora da pilha */
            if (pod_rss_parse(x, &f)) {
                ok = true;
                /* episódios mais novos que o último visto */
                i64 nw = s->newest;
                int novos = 0;
                for (int k = 0; k < f.n; k++) {
                    if (s->newest && f.items[k].date > s->newest) novos++;
                    if (f.items[k].date > nw) nw = f.items[k].date;
                }
                pod_feed_free(&s->f);
                s->f = f;
                s->newest = nw;
                snprintf(s->title, sizeof s->title, "%s", f.title);
                snprintf(s->author, sizeof s->author, "%s", f.author);
                if (strcmp(s->cover_url, f.image)) s->cover_tried = false;   /* capa nova */
                char p[220], n[24];
                snprintf(n, sizeof n, "%s.xml", s->id);
                vfs_write_file(sub_path("feeds", n, p, sizeof p), x, r->body_len);
                s->err[0] = 0;
                bool was_fresh = s->fresh;
                s->fresh = false;
                subs_save();
                PC.lists_dirty = true;
                if (novos && !s->manual && !was_fresh) {
                    char msg[220];
                    snprintf(msg, sizeof msg, novos == 1 ? "%d episódio novo de %s" : "%d episódios novos de %s", novos, show_name(s));
                    notify("Podcasts", msg);
                }
                if (was_fresh) { PC.view = V_SHOW; PC.cur = i; PC.scroll = 0; }
            } else {
                pod_feed_free(&f);
                snprintf(s->err, sizeof s->err, "O endereço não é um feed RSS de podcast.");
            }
            kfree(x);
        }
    } else if (st < 0) snprintf(s->err, sizeof s->err, "Sem conexão: %s", r->error[0] ? r->error : "erro de rede");
    else snprintf(s->err, sizeof s->err, "O servidor respondeu %d.", r->status);
    http_free(r);
    if (!ok) s->fetched = kit_now_secs() - REFRESH_SECS + 600;   /* sem rede ou feed com erro: tenta de novo em 10 min */
    if (!ok && s->fresh) {
        char msg[200];
        snprintf(msg, sizeof msg, "Não foi possível assinar: %s", s->err);
        notify("Podcasts", msg);
        show_remove(i);
    }
}
static void subscribe(const char *url) {
    char u[POD_URL];
    const char *p = url;
    while (*p == ' ') p++;
    if (!strncasecmp(p, "feed://", 7)) snprintf(u, sizeof u, "https://%s", p + 7);
    else if (!strncasecmp(p, "podcast://", 10)) snprintf(u, sizeof u, "https://%s", p + 10);
    else if (strncasecmp(p, "http://", 7) && strncasecmp(p, "https://", 8)) snprintf(u, sizeof u, "https://%s", p);
    else snprintf(u, sizeof u, "%s", p);
    int k = (int)strlen(u);
    while (k && u[k - 1] == ' ') u[--k] = 0;
    if (!u[8]) return;
    int idx;
    if (show_by_hash(pod_hash(u), &idx)) { PC.view = V_SHOW; PC.cur = idx; PC.scroll = 0; return; }
    if (PC.ns >= MAXS) { notify("Podcasts", "Limite de assinaturas atingido."); return; }
    show_t *s = show_add(u);
    if (!s) return;
    s->fresh = true;
    snprintf(s->title, sizeof s->title, "Carregando…");
    feed_fetch(s, true);
    if (!s->req) { notify("Podcasts", "Sem conexão com a internet."); show_remove(PC.ns - 1); }
}

/* ------------------------------------------------------------ rede: capas e busca */
static void cover_pump(void) {
    if (PC.creq) {
        int st = http_poll(PC.creq);
        if (!st) return;
        if (PC.cidx >= 0 && PC.cidx < PC.ns && st > 0 && PC.creq->status == 200 && PC.creq->body) {
            surface_t *img = image_decode(PC.creq->body, PC.creq->body_len);
            show_t *s = &PC.s[PC.cidx];
            if (img) {
                cover_set(s, img);
                surface_free(img);
                char p[220], n[24];
                snprintf(n, sizeof n, "%s.bmp", s->id);
                if (s->cover) kit_save_bmp(sub_path("capas", n, p, sizeof p), s->cover);
                snprintf(s->cover_url, sizeof s->cover_url, "%s", s->f.image);
            }
        }
        http_free(PC.creq);
        PC.creq = NULL;
        PC.cidx = -1;
        if (PC.w) wm_invalidate(PC.w);
        return;
    }
    for (int i = 0; i < PC.ns; i++) {
        show_t *s = &PC.s[i];
        if (s->cover_tried || !s->f.image[0]) continue;
        s->cover_tried = true;
        PC.creq = http_get(s->f.image);
        if (PC.creq) { PC.creq->max_body = 8u << 20; PC.cidx = i; }
        return;
    }
}
static void search_start(void) {
    if (!PC.q[0]) return;
    if (PC.sreq) http_free(PC.sreq);
    if (PC.areq) { http_free(PC.areq); PC.areq = NULL; }
    for (int i = 0; i < NHITS; i++) { if (PC.hart[i]) surface_free(PC.hart[i]); PC.hart[i] = NULL; PC.hart_tried[i] = false; }
    PC.nhits = 0;
    PC.serr[0] = 0;
    PC.searched = true;
    char url[600];
    pod_search_url(PC.q, url, sizeof url);
    PC.sreq = http_get(url);
    if (!PC.sreq) snprintf(PC.serr, sizeof PC.serr, "Sem conexão com a internet.");
}
static void search_pump(void) {
    if (PC.sreq) {
        int st = http_poll(PC.sreq);
        if (st) {
            if (st > 0 && PC.sreq->status == 200 && PC.sreq->body) {
                char *j = kmalloc(PC.sreq->body_len + 1);
                if (j) {
                    memcpy(j, PC.sreq->body, PC.sreq->body_len);
                    j[PC.sreq->body_len] = 0;
                    PC.nhits = pod_search_parse(j, PC.hits, NHITS);
                    kfree(j);
                }
            } else if (st < 0) snprintf(PC.serr, sizeof PC.serr, "Sem conexão com a internet (%s).", PC.sreq->error[0] ? PC.sreq->error : "erro de rede");
            else snprintf(PC.serr, sizeof PC.serr, "A busca respondeu %d. Tente de novo mais tarde.", PC.sreq->status);
            http_free(PC.sreq);
            PC.sreq = NULL;
            if (PC.w) wm_invalidate(PC.w);
        }
        return;
    }
    /* miniaturas dos resultados, uma de cada vez */
    if (PC.areq) {
        int st = http_poll(PC.areq);
        if (!st) return;
        if (st > 0 && PC.areq->status == 200 && PC.areq->body && PC.aidx >= 0 && PC.aidx < PC.nhits) {
            surface_t *img = image_decode(PC.areq->body, PC.areq->body_len);
            if (img) { PC.hart[PC.aidx] = image_scale(img, 56, 56); surface_free(img); }
        }
        http_free(PC.areq);
        PC.areq = NULL;
        if (PC.w) wm_invalidate(PC.w);
        return;
    }
    for (int i = 0; i < PC.nhits; i++) {
        if (PC.hart_tried[i] || !PC.hits[i].art[0]) continue;
        PC.hart_tried[i] = true;
        PC.areq = http_get(PC.hits[i].art);
        PC.aidx = i;
        return;
    }
}

/* ------------------------------------------------------------ reprodução (MP3 decodificado à frente do relógio) */
static struct {
    bool on, playing, eof;
    u32 sh, gid;
    char path[320], title[POD_TITLE], show[POD_TITLE];
    mp3dec_t dec;
    u8 *buf;
    u32 blen, boff;
    u64 fpos, fsize, audio0;
    u32 rate;
    u64 src, out;             /* amostras da fonte e quadros de 48 kHz desde o último salto */
    u32 pos0, fed;            /* posição (quadros) no último salto/retomada e quadros entregues desde então */
    u64 t0;
    u32 dur;                  /* duração estimada em quadros de 48 kHz */
    i16 acc[4800 * 2];
    u32 nacc;
    u64 last_note;
} PL;

static u32 pl_pos(void) {
    if (!PL.on) return 0;
    if (!PL.playing) return PL.pos0;
    u64 el = (timer_ticks() - PL.t0) * 48;
    return PL.pos0 + (u32)MIN(el, (u64)PL.fed);
}
static void pl_flush(void) {
    if (!PL.nacc) return;
    audio_play(PL.acc, PL.nacc);
    PL.fed += PL.nacc;
    PL.nacc = 0;
}
/* mantém pelo menos 16 KiB de MP3 na janela; false = nada mais para ler */
static bool pl_fill(void) {
    u32 avail = PL.blen - PL.boff;
    if (avail >= 16384 || PL.fpos >= PL.fsize) return avail > 0;
    memmove(PL.buf, PL.buf + PL.boff, avail);
    PL.blen = avail;
    PL.boff = 0;
    vnode_t *v = vfs_lookup_meta(PL.path);
    if (!v || v->dir) { PL.fpos = PL.fsize; return PL.blen > 0; }
    i64 r = vfs_read_at(v, PL.fpos, PL.buf + PL.blen, PLBUF - PL.blen);
    if (r > 0) { PL.blen += (u32)r; PL.fpos += (u64)r; }
    else PL.fpos = PL.fsize;
    return PL.blen > PL.boff;
}
static bool pl_decode(void) {
    static i16 tmp[MINIMP3_MAX_SAMPLES_PER_FRAME];
    for (int guard = 0; guard < 64; guard++) {
        if (!pl_fill()) return false;
        mp3dec_frame_info_t info;
        int n = mp3dec_decode_frame(&PL.dec, PL.buf + PL.boff, (int)(PL.blen - PL.boff), tmp, &info);
        if (!info.frame_bytes) {
            if (PL.fpos >= PL.fsize) return false;
            PL.boff = PL.blen;   /* nada que pareça MP3 nesta janela: segue para a próxima */
            continue;
        }
        PL.boff += (u32)info.frame_bytes;
        if (n <= 0) continue;
        if (!PL.rate) PL.rate = (u32)info.hz;
        int ch = info.channels;
        u64 rb = PL.src + (u64)n;
        while (PL.out * PL.rate / 48000 < rb) {
            u64 j = PL.out * PL.rate / 48000 - PL.src;
            PL.acc[PL.nacc * 2] = tmp[j * ch];
            PL.acc[PL.nacc * 2 + 1] = tmp[j * ch + (ch == 2 ? 1 : 0)];
            PL.nacc++;
            PL.out++;
            if (PL.nacc == 4800) pl_flush();
        }
        PL.src = rb;
        return true;
    }
    return false;
}
static void pl_note_pos(bool force) {
    if (!PL.on) return;
    est_t *e = est_get(PL.sh, PL.gid, true);
    if (!e) return;
    u32 p = pl_pos() / 48000;
    if (e->pos != p) { e->pos = p; PC.es_dirty = true; }
    if (force && PC.es_dirty) est_save();
}
static void pl_seek(u32 frame) {
    if (!PL.on) return;
    if (PL.dur && frame > PL.dur) frame = PL.dur;
    u64 span = PL.fsize > PL.audio0 ? PL.fsize - PL.audio0 : 0;
    u64 byte = PL.audio0 + (PL.dur ? span * frame / PL.dur : 0);
    mp3dec_init(&PL.dec);
    PL.fpos = byte;
    PL.blen = PL.boff = 0;
    PL.src = PL.out = 0;
    PL.nacc = 0;
    PL.eof = false;
    PL.pos0 = frame;
    PL.fed = 0;
    PL.t0 = timer_ticks();
}
static void pl_pause(void) {
    if (!PL.playing) return;
    PL.pos0 += PL.fed;        /* o que já foi para a placa vai ser ouvido */
    PL.fed = 0;
    PL.playing = false;
    pl_note_pos(true);
}
static void pl_resume(void) {
    if (!PL.on || PL.playing) return;
    if (!audio_available()) { notify("Podcasts", "Não há saída de som."); return; }
    if (PL.eof && !PL.nacc) pl_seek(0);
    PL.playing = true;
    PL.fed = 0;
    PL.t0 = timer_ticks();
}
static void pl_stop(void) {
    if (!PL.on) return;
    pl_pause();
    kfree(PL.buf);
    PL.buf = NULL;
    PL.on = false;
}
/* cabeçalho: ID3v2 pulado, taxa e Xing/Info para a duração */
static void pl_head(vnode_t *v) {
    u8 h[10];
    PL.audio0 = 0;
    if (vfs_read_at(v, 0, h, 10) == 10 && h[0] == 'I' && h[1] == 'D' && h[2] == '3')
        PL.audio0 = 10 + ((u64)(h[6] & 0x7F) << 21 | (u64)(h[7] & 0x7F) << 14 | (u64)(h[8] & 0x7F) << 7 | (h[9] & 0x7F)) + ((h[5] & 0x10) ? 10 : 0);
    if (PL.audio0 >= PL.fsize) PL.audio0 = 0;
    i64 r = vfs_read_at(v, PL.audio0, PL.buf, PLBUF);
    PL.dur = 0;
    if (r <= 0) return;
    static mp3dec_t d;     /* ~6,5 KiB: fora da pilha */
    mp3dec_frame_info_t info;
    mp3dec_init(&d);
    mp3dec_decode_frame(&d, PL.buf, (int)r, NULL, &info);
    if (!info.frame_bytes || !info.hz) return;
    /* começo do primeiro quadro e o cabeçalho Xing/Info logo depois das informações laterais */
    u32 fo = (u32)info.frame_offset;
    bool mpeg1 = info.hz >= 32000;
    u32 spf = mpeg1 ? 1152 : 576;
    u32 side = mpeg1 ? (info.channels == 1 ? 17 : 32) : (info.channels == 1 ? 9 : 17);
    u32 x = fo + 4 + side;
    if (x + 12 <= (u32)r && (!memcmp(PL.buf + x, "Xing", 4) || !memcmp(PL.buf + x, "Info", 4)) && (PL.buf[x + 7] & 1)) {
        u32 frames = (u32)PL.buf[x + 8] << 24 | (u32)PL.buf[x + 9] << 16 | (u32)PL.buf[x + 10] << 8 | PL.buf[x + 11];
        PL.dur = (u32)((u64)frames * spf * 48000 / (u32)info.hz);
    } else if (info.bitrate_kbps)
        PL.dur = (u32)((PL.fsize - PL.audio0) * 8 * 48 / (u64)info.bitrate_kbps);   /* bytes·8 / (kbps·1000) · 48000 */
}
static void pl_play(int si, pod_item_t *it) {
    show_t *s = &PC.s[si];
    char path[320];
    ep_path(s, it, path, sizeof path);
    if (PL.on && PL.sh == s->h && PL.gid == it->gid) { if (PL.playing) pl_pause(); else pl_resume(); return; }
    vnode_t *v = vfs_lookup_meta(path);
    if (!v || v->dir || !v->size) return;
    pl_stop();
    memset(&PL, 0, sizeof PL);
    PL.buf = kmalloc(PLBUF);
    if (!PL.buf) return;
    snprintf(PL.path, sizeof PL.path, "%s", path);
    snprintf(PL.title, sizeof PL.title, "%s", it->title);
    snprintf(PL.show, sizeof PL.show, "%s", show_name(s));
    PL.sh = s->h;
    PL.gid = it->gid;
    PL.fsize = v->size;
    pl_head(v);
    if (!PL.dur) PL.dur = it->dur * 48000;
    PL.on = true;
    est_t *e = est_get(PL.sh, PL.gid, true);
    u32 start = 0;
    if (e && !e->played && e->pos * 48000u + 48000 * 5 < PL.dur) start = e->pos > 3 ? (e->pos - 3) * 48000 : 0;   /* retoma um pouco antes */
    if (e && e->played) { e->played = 0; PC.es_dirty = true; }
    pl_seek(start);
    pl_resume();
}
static void pl_finish(void) {
    est_t *e = est_get(PL.sh, PL.gid, true);
    if (e) { e->played = 1; e->pos = 0; PC.es_dirty = true; }
    PL.playing = false;
    PL.pos0 = PL.dur;
    PL.fed = 0;
    est_save();
    PL.on = false;
    kfree(PL.buf);
    PL.buf = NULL;
    if (PC.w) wm_invalidate(PC.w);
}
static void pl_pump(void) {
    if (!PL.on || !PL.playing) return;
    u64 now = timer_ticks();
    u64 el = (now - PL.t0) * 48;
    if (PL.eof && !PL.nacc && el >= PL.fed) { pl_finish(); return; }
    if (!PL.eof && el > (u64)PL.fed + 48 * 300) {
        /* a decodificação ficou para trás (máquina ocupada): o relógio espera o que já foi entregue */
        PL.pos0 += PL.fed;
        PL.fed = 0;
        PL.t0 = now;
        el = 0;
    }
    while (!PL.eof && (u64)PL.fed + PL.nacc < el + 48 * 500) {
        if (!pl_decode()) { PL.eof = true; pl_flush(); break; }
        if (timer_ticks() - now > 12) break;
    }
    if (PL.eof) pl_flush();
    if (now - PL.last_note > 5000) { PL.last_note = now; pl_note_pos(false); }
}
static void skip_by(int secs) {
    if (!PL.on) return;
    i64 f = (i64)pl_pos() + (i64)secs * 48000;
    if (f < 0) f = 0;
    bool was = PL.playing;
    if (was) PL.playing = false;
    pl_seek((u32)f);
    if (was) { PL.playing = true; PL.t0 = timer_ticks(); }
    pl_note_pos(false);
}

/* ------------------------------------------------------------ downloads */
static void dl_enqueue(int si, pod_item_t *it, bool play) {
    if (PC.dreq && PC.d_sh == si && PC.d_gid == it->gid) { PC.d_play = PC.d_play || play; return; }
    for (int k = 0; k < PC.ndq; k++) if (PC.dq[k].sh == si && PC.dq[k].gid == it->gid) { PC.dq[k].play |= play; return; }
    if (PC.ndq >= DLQ) { notify("Podcasts", "Fila de downloads cheia."); return; }
    PC.dq[PC.ndq].sh = si;
    PC.dq[PC.ndq].gid = it->gid;
    PC.dq[PC.ndq].play = play;
    PC.ndq++;
}
static int dl_queued(int si, u32 gid) {   /* 2 baixando, 1 na fila, 0 não */
    if (PC.dreq && PC.d_sh == si && PC.d_gid == gid) return 2;
    for (int k = 0; k < PC.ndq; k++) if (PC.dq[k].sh == si && PC.dq[k].gid == gid) return 1;
    return 0;
}
static void dl_cancel(int si, u32 gid) {
    if (PC.dreq && PC.d_sh == si && PC.d_gid == gid) { http_free(PC.dreq); PC.dreq = NULL; PC.d_sh = -1; return; }
    for (int k = 0; k < PC.ndq; k++)
        if (PC.dq[k].sh == si && PC.dq[k].gid == gid) { memmove(&PC.dq[k], &PC.dq[k + 1], (usize)(PC.ndq - k - 1) * sizeof PC.dq[0]); PC.ndq--; return; }
}
static void dl_delete(int si, pod_item_t *it) {
    char p[320];
    ep_path(&PC.s[si], it, p, sizeof p);
    if (PL.on && !strcmp(PL.path, p)) pl_stop();
    vnode_t *v = vfs_lookup(p);
    if (v) vfs_delete(v);
    PC.lists_dirty = true;
}
static void dl_pump(void) {
    if (PC.dreq) {
        int st = http_poll(PC.dreq);
        if (!st) return;
        http_req_t *r = PC.dreq;
        PC.dreq = NULL;
        show_t *s = PC.d_sh >= 0 && PC.d_sh < PC.ns ? &PC.s[PC.d_sh] : NULL;
        pod_item_t *it = s ? item_by_gid(s, PC.d_gid, NULL) : NULL;
        if (st > 0 && r->status == 200 && r->body && r->body_len > 1024 && kit_mp3_probe(r->body, r->body_len) && s && it) {
            char dir[300];
            snprintf(dir, sizeof dir, "%s", PC.d_path);
            char *sl = strrchr(dir, '/');
            if (sl) { *sl = 0; vfs_mkdir(dir); }
            if (vfs_write_file(PC.d_path, r->body, r->body_len)) {
                PC.lists_dirty = true;
                if (PC.d_play) pl_play(PC.d_sh, it);
            } else notify("Podcasts", "Não há espaço para guardar o episódio.");
        } else if (s && it) {
            char msg[260];
            if (st < 0) snprintf(msg, sizeof msg, "Falha ao baixar \"%s\": %s", it->title, r->error[0] ? r->error : "erro de rede");
            else if (r->status != 200) snprintf(msg, sizeof msg, "Falha ao baixar \"%s\": o servidor respondeu %d", it->title, r->status);
            else snprintf(msg, sizeof msg, "\"%s\" não é um MP3 que o mOS toque.", it->title);
            notify("Podcasts", msg);
        }
        http_free(r);
        PC.d_sh = -1;
        if (PC.w) wm_invalidate(PC.w);
    }
    while (!PC.dreq && PC.ndq) {
        int si = PC.dq[0].sh;
        u32 gid = PC.dq[0].gid;
        bool play = PC.dq[0].play;
        memmove(&PC.dq[0], &PC.dq[1], (usize)(PC.ndq - 1) * sizeof PC.dq[0]);
        PC.ndq--;
        if (si < 0 || si >= PC.ns) continue;
        pod_item_t *it = item_by_gid(&PC.s[si], gid, NULL);
        if (!it || !it->url[0]) continue;
        ep_path(&PC.s[si], it, PC.d_path, sizeof PC.d_path);
        PC.dreq = http_get(it->url);
        if (!PC.dreq) { notify("Podcasts", "Sem conexão com a internet."); PC.ndq = 0; break; }
        PC.dreq->max_body = 400ull << 20;
        PC.d_sh = si;
        PC.d_gid = gid;
        PC.d_play = play;
    }
}

/* ------------------------------------------------------------ listas derivadas: Novos e Baixados */
static void lists_build(void) {
    PC.lists_dirty = false;
    /* Novos: os 80 episódios mais recentes de todas as assinaturas */
    PC.nnew = 0;
    for (int si = 0; si < PC.ns; si++)
        for (int k = 0; k < PC.s[si].f.n; k++) {
            i64 d = PC.s[si].f.items[k].date;
            if (PC.nnew == (int)ARRAY_LEN(PC.newl) && d <= PC.s[PC.newl[PC.nnew - 1].sh].f.items[PC.newl[PC.nnew - 1].idx].date) continue;
            int at = PC.nnew < (int)ARRAY_LEN(PC.newl) ? PC.nnew++ : PC.nnew - 1;
            while (at > 0 && PC.s[PC.newl[at - 1].sh].f.items[PC.newl[at - 1].idx].date < d) { PC.newl[at] = PC.newl[at - 1]; at--; }
            PC.newl[at] = (ref_t){si, k};
        }
    /* Baixados: os que têm o arquivo em ~/Música/Podcasts */
    PC.ndl = 0;
    for (int si = 0; si < PC.ns; si++) {
        char d[260];
        ep_dir(&PC.s[si], d, sizeof d);
        vnode_t *dir = vfs_lookup(d);
        if (!dir || !dir->dir) continue;
        for (int k = 0; k < PC.s[si].f.n; k++) {
            char b[128];
            ep_file(&PC.s[si].f.items[k], b, sizeof b);
            if (!vfs_child(dir, b)) continue;
            if (PC.ndl == PC.cdl) {
                int nc = PC.cdl ? PC.cdl * 2 : 32;
                ref_t *nr = krealloc(PC.dll, (usize)nc * sizeof(ref_t));
                if (!nr) break;
                PC.dll = nr;
                PC.cdl = nc;
            }
            PC.dll[PC.ndl++] = (ref_t){si, k};
        }
    }
}

/* ------------------------------------------------------------ desenho */
static void fmt_clock(char *o, int n, u32 secs) {
    if (secs >= 3600) snprintf(o, n, "%u:%02u:%02u", secs / 3600, secs / 60 % 60, secs % 60);
    else snprintf(o, n, "%u:%02u", secs / 60, secs % 60);
}
static void fmt_len(char *o, int n, u32 secs) {
    if (!secs) { o[0] = 0; return; }
    u32 m = (secs + 30) / 60;
    if (m >= 60) snprintf(o, n, m % 60 ? "%u h %u min" : "%u h", m / 60, m % 60);
    else snprintf(o, n, "%u min", m ? m : 1);
}
static void fmt_day(char *o, int n, i64 utc) {
    if (!utc) { o[0] = 0; return; }
    i64 loc = utc + PC.tzoff;
    i64 day = loc >= 0 ? loc / 86400 : (loc - 86399) / 86400;
    i64 today = kit_now_secs() / 86400;
    int y, m, d;
    kit_from_days(day, &y, &m, &d);
    if (day == today) snprintf(o, n, "Hoje");
    else if (day == today - 1) snprintf(o, n, "Ontem");
    else if (today - day < 7 && today >= day) snprintf(o, n, "%s", kit_wday[kit_dow(y, m, d)]);
    else {
        int ty, tm, td;
        kit_from_days(today, &ty, &tm, &td);
        char mon[8];
        snprintf(mon, sizeof mon, "%.3s", kit_month[m - 1]);
        if (y == ty) snprintf(o, n, "%d de %s.", d, mon);
        else snprintf(o, n, "%d de %s. de %d", d, mon, y);
    }
}
/* capa genérica (sem imagem ainda): gradiente pelo nome e o símbolo do app */
static void art_placeholder(surface_t *s, int x, int y, int sz, const char *seed) {
    u32 h = pod_hash(seed);
    u32 c1 = RGB(120 + h % 110, 60 + (h >> 8) % 90, 150 + (h >> 16) % 100), c2 = RGB(60 + (h >> 4) % 80, 30 + (h >> 12) % 60, 110 + (h >> 20) % 100);
    gfx_round_rect_grad(s, x, y, sz, sz, sz * 0.14f, c1, c2);
    float cx = x + sz * 0.5f, cy = y + sz * 0.45f;
    gfx_circle(s, cx, cy, sz * 0.09f, RGBA(255, 255, 255, 220));
    gfx_ring_arc(s, cx, cy, sz * 0.22f, sz * 0.045f, 3.93f, 5.50f, RGBA(255, 255, 255, 200));
    gfx_ring_arc(s, cx, cy, sz * 0.22f, sz * 0.045f, 0.79f, 2.36f, RGBA(255, 255, 255, 200));
    gfx_ring_arc(s, cx, cy, sz * 0.34f, sz * 0.045f, 3.93f, 5.50f, RGBA(255, 255, 255, 140));
    gfx_ring_arc(s, cx, cy, sz * 0.34f, sz * 0.045f, 0.79f, 2.36f, RGBA(255, 255, 255, 140));
}
static void draw_art(surface_t *s, show_t *sh, int x, int y, int sz) {
    surface_t *src = sz <= 56 && sh->thumb ? sh->thumb : sh->cover ? sh->cover : sh->thumb;
    if (!src) { art_placeholder(s, x, y, sz, show_name(sh)); return; }
    if (src->w == sz) gfx_blit(s, src, x, y);
    else gfx_blit_scaled(s, src, x, y, sz, sz, 255);
    gfx_round_rect_stroke(s, x, y, sz, sz, 3, 1, RGBA(0, 0, 0, 30));
}
static int g_sb_show = -1;   /* capa que o ícone da linha da barra lateral desenha */
static void g_sb_cover(surface_t *s, int x, int y, int sz, u32 c) {
    (void)c;
    if (g_sb_show >= 0 && g_sb_show < PC.ns) draw_art(s, &PC.s[g_sb_show], x - 2, y - 2, sz + 4);
}
static void g_new(surface_t *s, int x, int y, int sz, u32 c) {
    gpath_t g;
    gp_begin(&g, s, x, y, sz, c);
    gp_rrect(&g, 1.8f, 1.8f, 12.4f, 12.4f, 3.2f);
    gp_disc(&g, 8.0f, 8.0f, 2.2f);
    gp_end(&g);
}
static void g_back(surface_t *s, int x, int y, int sz, u32 c) {
    /* volta/avanço de 15 s: arco aberto em cima com a ponta de seta e o número dentro */
    gpath_t g;
    gp_begin(&g, s, x, y, sz, c);
    gp_weight(&g, 0.85f);
    gp_arc(&g, 8, 8.4f, 6.4f, -40, 250);
    float h[] = {7.4f, 0.6f, 5.2f, 2.0f, 7.4f, 3.4f};
    gp_path(&g, h, 3, false);
    gp_end(&g);
    text_draw_center(s, font_get(FONT_SEMIBOLD), sz * 0.34f, rect_make(x, y + (int)(sz * 0.05f), sz, sz), c, "15");
}
static void g_fwd(surface_t *s, int x, int y, int sz, u32 c) {
    /* volta/avanço de 30 s: arco aberto em cima com a ponta de seta e o número dentro */
    gpath_t g;
    gp_begin(&g, s, x, y, sz, c);
    gp_weight(&g, 0.85f);
    gp_arc(&g, 8, 8.4f, 6.4f, -70, 220);
    float h[] = {8.6f, 0.6f, 10.8f, 2.0f, 8.6f, 3.4f};
    gp_path(&g, h, 3, false);
    gp_end(&g);
    text_draw_center(s, font_get(FONT_SEMIBOLD), sz * 0.34f, rect_make(x, y + (int)(sz * 0.05f), sz, sz), c, "30");
}
static void g_trash(surface_t *s, int x, int y, int sz, u32 c) { glyph_sb_trash(s, x, y, sz, c); }
static void g_down(surface_t *s, int x, int y, int sz, u32 c) { glyph_sb_download(s, x, y, sz, c); }
static void play_glyph(surface_t *s, float cx, float cy, float r, bool pause, u32 c) {
    if (pause) { gfx_fill(s, (int)(cx - r * 0.55f), (int)(cy - r * 0.6f), (int)(r * 0.38f), (int)(r * 1.2f), c); gfx_fill(s, (int)(cx + r * 0.17f), (int)(cy - r * 0.6f), (int)(r * 0.38f), (int)(r * 1.2f), c); }
    else { float t[] = {cx - r * 0.45f, cy - r * 0.65f, cx + r * 0.7f, cy, cx - r * 0.45f, cy + r * 0.65f}; gfx_polygon(s, t, 3, c); }
}

/* uma linha de episódio; with_show = mostra a capa e o nome do programa (Novos, Baixados) */
static void ep_row(ui_t *u, int id, rect_t r, int si, int idx, bool with_show, int n) {
    surface_t *s = u->s;
    show_t *sh = &PC.s[si];
    pod_item_t *it = &sh->f.items[idx];
    bool sel = PC.sel_sh == si && PC.sel_gid == it->gid;
    ui_list_row(u, id, r, sel, n % 2);
    u32 tc = sel ? RGB(255, 255, 255) : T.text, t2 = sel ? RGBA(255, 255, 255, 210) : T.text2;
    est_t *e = est_get(sh->h, it->gid, false);
    bool played = e && e->played;
    u32 total = it->dur ? it->dur : 0;
    bool cur = PL.on && PL.sh == sh->h && PL.gid == it->gid;
    if (cur && PL.dur) total = PL.dur / 48000;
    u32 at = cur ? pl_pos() / 48000 : e ? e->pos : 0;
    int x = r.x + 30;
    /* estado: bolinha azul = não ouvido; clique alterna "ouvido" */
    rect_t dot = rect_make(r.x + 8, r.y + 8, 18, 18);
    if (!played && !at) gfx_circle(s, dot.x + 9, dot.y + 9, 4.5f, sel ? RGB(255, 255, 255) : T.accent);
    else if (played) glyph_check(s, dot.x + 2, dot.y + 2, 14, t2);
    if (ui_clicked(u, id + 1, dot)) {
        est_t *w = est_get(sh->h, it->gid, true);
        if (w) { w->played = !w->played; if (w->played) w->pos = 0; PC.es_dirty = true; }
    }
    if (with_show) { draw_art(s, sh, x, r.y + 9, 46); x += 58; }
    int right = r.x + r.w - 150;
    text_draw_ellipsis(s, font_get(FONT_SEMIBOLD), 13.5f, x, r.y + 22, right - x - 10, played && !sel ? T.text2 : tc, it->title);
    char line[220], day[48], len[32];
    fmt_day(day, sizeof day, it->date);
    if (at && total > at) { u32 left = total - at; fmt_len(len, sizeof len, left); snprintf(line, sizeof line, "%s%s%s restantes", with_show ? show_name(sh) : day, " · ", len); }
    else { fmt_len(len, sizeof len, total); snprintf(line, sizeof line, "%s%s%s%s", with_show ? show_name(sh) : day, len[0] ? " · " : "", len, played ? " · Ouvido" : ""); }
    if (with_show && day[0]) { int k = (int)strlen(line); snprintf(line + k, sizeof line - k, " · %s", day); }
    text_draw_ellipsis(s, font_get(FONT_REGULAR), 12, x, r.y + 39, right - x - 10, t2, line);
    if (at && total) {
        rect_t pb = rect_make(x, r.y + 46, MIN(160, right - x - 10), 4);
        gfx_round_rect(s, pb.x, pb.y, pb.w, pb.h, 2, sel ? RGBA(255, 255, 255, 70) : T.dark ? RGBA(255, 255, 255, 40) : RGBA(0, 0, 0, 25));
        gfx_round_rect(s, pb.x, pb.y, MAX(3, (int)((u64)pb.w * MIN(at, total) / total)), pb.h, 2, sel ? RGB(255, 255, 255) : T.accent);
    } else if (it->desc[0]) text_draw_ellipsis(s, font_get(FONT_REGULAR), 12, x, r.y + 55, right - x - 10, sel ? t2 : T.text3, it->desc);
    /* ações à direita */
    int q = dl_queued(si, it->gid);
    bool have = !q && ep_downloaded(sh, it);
    int bx = r.x + r.w - 44, by = r.y + r.h / 2;
    if (q == 2) {
        float pr = http_progress(PC.dreq);
        ui_progress_ring(u, bx, by, 26, pr > 0 ? pr : -1, true);
        if (ui_clicked(u, id + 2, rect_make(bx - 14, by - 14, 28, 28))) dl_cancel(si, it->gid);
        ui_tooltip(u, id + 2, rect_make(bx - 14, by - 14, 28, 28), "Cancelar download");
    } else if (q == 1) {
        ui_label(u, bx - 60, by - 8, "Na fila", FONT_REGULAR, 12, t2);
        if (ui_clicked(u, id + 2, rect_make(bx - 64, by - 12, 80, 24))) dl_cancel(si, it->gid);
    } else if (have) {
        bool pause = cur && PL.playing;
        gfx_circle(s, bx, by, 14, sel ? RGB(255, 255, 255) : T.accent);
        play_glyph(s, bx + (pause ? 0 : 1), by, 9, pause, sel ? T.accent : RGB(255, 255, 255));
        if (ui_clicked(u, id + 3, rect_make(bx - 15, by - 15, 30, 30))) pl_play(si, it);
        if (ui_button_style(u, id + 4, rect_make(bx - 54, by - 13, 28, 26), "", BTN_PLAIN_GRAY, true, g_trash)) dl_delete(si, it);
        ui_tooltip(u, id + 4, rect_make(bx - 54, by - 13, 28, 26), "Apagar download");
    } else if (it->url[0]) {
        if (ui_button_style(u, id + 5, rect_make(bx - 15, by - 13, 30, 26), "", BTN_PLAIN_GRAY, true, g_down)) dl_enqueue(si, it, false);
        ui_tooltip(u, id + 5, rect_make(bx - 15, by - 13, 30, 26), it->length ? "Baixar episódio" : "Baixar");
        if (it->length) {
            char mb[24];
            snprintf(mb, sizeof mb, "%u MB", (u32)((it->length + 524288) >> 20));
            ui_label(u, bx - 80, by - 8, mb, FONT_REGULAR, 11.5f, t2);
        }
    }
    if (ui_clicked(u, id, r)) {
        PC.sel_sh = si;
        PC.sel_gid = it->gid;
        if (u->dblclick) { if (have) pl_play(si, it); else if (!q) dl_enqueue(si, it, true); }
    }
}

static void list_rows(ui_t *u, rect_t view, ref_t *refs, int n, bool with_show, int base_id, const char *empty) {
    surface_t *s = u->s;
    rect_t pc = surface_push_clip(s, view);
    int rh = 64;
    for (int i = 0; i < n; i++) {
        rect_t r = rect_make(view.x, view.y + i * rh - PC.scroll, view.w, rh);
        if (r.y + rh < view.y || r.y > view.y + view.h) continue;
        ep_row(u, base_id + i * 8, r, refs[i].sh, refs[i].idx, with_show, i);
    }
    if (!n) ui_label_center(u, rect_make(view.x, view.y + 50, view.w, 20), empty, FONT_SEMIBOLD, 14, T.text3);
    surface_pop_clip(s, pc);
    ui_scroll(u, UI_ID, view, n * rh + 20, &PC.scroll);
}

static void paint_player(ui_t *u, window_t *w) {
    surface_t *s = u->s;
    int sb = w->sidebar_w;
    int px = sb + 14;
    bool on = PL.on;
    rect_t bb = rect_make(px, TOOLBAR_Y(30), 32, 30), bp = rect_make(px + 36, TOOLBAR_Y(30), 34, 30), bf = rect_make(px + 74, TOOLBAR_Y(30), 32, 30);
    u32 cc = on ? T.text : T.text3;
    g_back(s, bb.x + 4, bb.y + 3, 24, cc);
    play_glyph(s, bp.x + 17, bp.y + 15, 12, on && PL.playing, cc);
    g_fwd(s, bf.x + 4, bf.y + 3, 24, cc);
    if (ui_clicked(u, UI_ID, bb)) skip_by(-15);
    if (ui_clicked(u, UI_ID, bp)) {
        if (PL.playing) pl_pause();
        else if (PL.on) pl_resume();
        else if (PC.sel_sh >= 0 && PC.sel_sh < PC.ns) {   /* nada carregado: o episódio selecionado, se já baixado */
            pod_item_t *it = item_by_gid(&PC.s[PC.sel_sh], PC.sel_gid, NULL);
            if (it && ep_downloaded(&PC.s[PC.sel_sh], it)) pl_play(PC.sel_sh, it);
        }
    }
    if (ui_clicked(u, UI_ID, bf)) skip_by(30);
    ui_tooltip(u, 151001, bb, "Voltar 15 segundos");
    ui_tooltip(u, 151002, bf, "Avançar 30 segundos");
    /* cápsula com o episódio, a barra de posição (arrastável) e os tempos */
    int cw = MIN(460, u->cw - sb - 280);
    if (cw < 160) return;
    rect_t cap = rect_make(sb + 120 + (u->cw - sb - 120 - 130 - cw) / 2, TOOLBAR_Y(36), cw, 36);
    gfx_round_rect(s, cap.x, cap.y, cap.w, cap.h, 8, T.dark ? RGBA(255, 255, 255, 18) : RGBA(0, 0, 0, 8));
    if (!on) { ui_label_center(u, cap, "Nenhum episódio tocando", FONT_REGULAR, 12, T.text3); return; }
    int si = -1;
    show_t *sh = show_by_hash(PL.sh, &si);
    if (sh) draw_art(s, sh, cap.x + 3, cap.y + 3, 30);
    else art_placeholder(s, cap.x + 3, cap.y + 3, 30, PL.show);
    char t[POD_TITLE + 8];
    snprintf(t, sizeof t, "%s", PL.title);
    text_draw_ellipsis(s, font_get(FONT_SEMIBOLD), 11.5f, cap.x + 40, cap.y + 14, cap.w - 50, T.text, t);
    rect_t pb = rect_make(cap.x + 82, cap.y + 24, cap.w - 164, 4);
    u32 pos = PC.dragging ? PC.drag_frame : pl_pos();
    rect_t hit = rect_make(pb.x - 4, pb.y - 7, pb.w + 8, 18);
    if (u->pressed && ui_hit(u, hit) && PL.dur) PC.dragging = true;
    if (PC.dragging) {
        PC.drag_frame = (u32)((u64)PL.dur * (u32)CLAMP(u->mx - pb.x, 0, pb.w) / (u32)MAX(1, pb.w));
        pos = PC.drag_frame;
        if (!u->down) { PC.dragging = false; bool was = PL.playing; PL.playing = false; pl_seek(PC.drag_frame); if (was) { PL.playing = true; PL.t0 = timer_ticks(); } pl_note_pos(false); }
        u->repaint = true;
    }
    gfx_round_rect(s, pb.x, pb.y, pb.w, pb.h, 2, T.dark ? RGBA(255, 255, 255, 40) : RGBA(0, 0, 0, 25));
    if (PL.dur) {
        int fw = (int)((u64)pb.w * MIN(pos, PL.dur) / PL.dur);
        gfx_round_rect(s, pb.x, pb.y, fw, pb.h, 2, T.text2);
        if (PC.dragging || ui_hit(u, hit)) gfx_circle(s, pb.x + fw, pb.y + 2, 5, T.text);
    }
    char a[24], b[24];
    fmt_clock(a, sizeof a, pos / 48000);
    b[0] = '-';
    fmt_clock(b + 1, sizeof b - 1, PL.dur > pos ? (PL.dur - pos) / 48000 : 0);
    text_draw(s, font_get(FONT_REGULAR), 10.5f, cap.x + 40, cap.y + 31, T.text2, a);
    text_draw(s, font_get(FONT_REGULAR), 10.5f, pb.x + pb.w + 8, cap.y + 31, T.text2, b);
}

static void paint_search(ui_t *u, rect_t a) {
    surface_t *s = u->s;
    int x = a.x + 28, y = a.y + 16;
    ui_label(u, x, y, "Buscar", FONT_BOLD, 24, T.text);
    y += 44;
    int fw = MIN(520, a.w - 56 - 110);
    bool go = ui_searchfield(u, 152001, rect_make(x, y, fw, 28), PC.q, sizeof PC.q);
    if (ui_button_style(u, UI_ID, rect_make(x + fw + 10, y, 96, 28), "Buscar", BTN_FILLED, PC.q[0] && !PC.sreq, NULL)) go = true;
    if (go && PC.q[0]) { search_start(); PC.scroll = 0; }
    y += 38;
    ui_label(u, x, y, "Ou assine pelo endereço do feed RSS:", FONT_REGULAR, 12, T.text2);
    y += 20;
    bool sub = ui_textfield(u, 152002, rect_make(x, y, fw, 26), PC.feedurl, sizeof PC.feedurl, "https://exemplo.com/feed.xml");
    if (ui_button_style(u, UI_ID, rect_make(x + fw + 10, y, 96, 26), "Assinar", BTN_GRAY, PC.feedurl[0] != 0, glyph_plus)) sub = true;
    if (sub && PC.feedurl[0]) { subscribe(PC.feedurl); PC.feedurl[0] = 0; u->focus = 0; }
    y += 40;
    gfx_fill(s, a.x + 16, y, a.w - 32, 1, T.separator);
    y += 6;
    rect_t view = rect_make(a.x, y, a.w, a.y + a.h - y - 26);
    ui_label_center(u, rect_make(a.x, a.y + a.h - 22, a.w, 16), "Busca pela API pública do iTunes Search (Apple), sem conta. Os episódios vêm direto do feed de cada produtor.", FONT_REGULAR, 10.5f, T.text3);
    if (PC.sreq) { ui_spinner(u, view.x + view.w / 2, view.y + 50, 10); u->repaint = true; return; }
    if (PC.serr[0]) { ui_label_center(u, rect_make(view.x, view.y + 40, view.w, 20), PC.serr, FONT_SEMIBOLD, 13, T.text2); return; }
    if (!PC.nhits) {
        ui_label_center(u, rect_make(view.x, view.y + 40, view.w, 20), PC.searched ? "Nenhum podcast encontrado" : "Digite o nome de um programa ou de um assunto", FONT_SEMIBOLD, 14, T.text3);
        return;
    }
    rect_t pc = surface_push_clip(s, view);
    int rh = 72;
    for (int i = 0; i < PC.nhits; i++) {
        pod_hit_t *h = &PC.hits[i];
        rect_t r = rect_make(view.x, view.y + i * rh - PC.scroll, view.w, rh);
        if (r.y + rh < view.y || r.y > view.y + view.h) continue;
        ui_list_row(u, 152100 + i * 4, r, false, i % 2);
        if (PC.hart[i]) gfx_blit(s, PC.hart[i], r.x + 24, r.y + 8);
        else art_placeholder(s, r.x + 24, r.y + 8, 56, h->name);
        int tx = r.x + 94, tw = r.w - 94 - 150;
        text_draw_ellipsis(s, font_get(FONT_SEMIBOLD), 14, tx, r.y + 26, tw, T.text, h->name);
        text_draw_ellipsis(s, font_get(FONT_REGULAR), 12.5f, tx, r.y + 44, tw, T.text2, h->artist);
        char info[120];
        if (h->count) snprintf(info, sizeof info, "%s%s%d episódio%s", h->genre, h->genre[0] ? " · " : "", h->count, h->count == 1 ? "" : "s");
        else snprintf(info, sizeof info, "%s", h->genre);
        text_draw_ellipsis(s, font_get(FONT_REGULAR), 12, tx, r.y + 61, tw, T.text3, info);
        int idx;
        bool have = show_by_hash(pod_hash(h->feed), &idx) != NULL;
        rect_t br = rect_make(r.x + r.w - 130, r.y + 22, 106, 28);
        if (have) { if (ui_button_style(u, 152101 + i * 4, br, "Assinado", BTN_GRAY, true, glyph_check)) { PC.view = V_SHOW; PC.cur = idx; PC.scroll = 0; } }
        else if (ui_button_style(u, 152102 + i * 4, br, "Assinar", BTN_TINTED, PC.ns < MAXS, glyph_plus)) subscribe(h->feed);
    }
    surface_pop_clip(s, pc);
    ui_scroll(u, UI_ID, view, PC.nhits * rh + 20, &PC.scroll);
}

static void unsub_cb(int button, void *ctx) {
    int i = (int)(usize)ctx;
    if (button == 0 && i >= 0 && i < PC.ns) show_remove(i);
    if (PC.w) wm_invalidate(PC.w);
}

static void paint_show(ui_t *u, rect_t a) {
    surface_t *s = u->s;
    show_t *sh = &PC.s[PC.cur];
    int x = a.x + 28, y = a.y + 18;
    draw_art(s, sh, x, y, 132);
    int tx = x + 150, tw = a.w - (tx - a.x) - 28;
    text_draw_ellipsis(s, font_get(FONT_BOLD), 22, tx, y + 22, tw, T.text, show_name(sh));
    text_draw_ellipsis(s, font_get(FONT_REGULAR), 13.5f, tx, y + 44, tw, T.text2, sh->f.author[0] ? sh->f.author : sh->author);
    if (sh->f.desc[0]) {
        rect_t dr = rect_make(tx, y + 56, tw, 50);
        rect_t pc = surface_push_clip(s, dr);
        text_wrap(s, font_get(FONT_REGULAR), 12, dr, 16, T.text2, sh->f.desc, true);
        surface_pop_clip(s, pc);
    }
    int by = y + 108;
    if (ui_button_style(u, UI_ID, rect_make(tx, by, 110, 26), sh->req ? "Atualizando…" : "Atualizar", BTN_GRAY, !sh->req, glyph_reload)) feed_fetch(sh, true);
    if (ui_button_style(u, UI_ID, rect_make(tx + 118, by, 170, 26), "Cancelar Assinatura", BTN_TINTED_RED, true, NULL)) {
        static const char *bt[2] = {"Cancelar Assinatura", "Manter"};
        char msg[260];
        snprintf(msg, sizeof msg, "Os episódios baixados de \"%s\" continuam em Música/Podcasts.", show_name(sh));
        alert_show("Cancelar a assinatura?", msg, bt, 2, unsub_cb, (void *)(usize)PC.cur);
    }
    char info[120];
    snprintf(info, sizeof info, "%d episódio%s%s", sh->f.n, sh->f.n == 1 ? "" : "s", sh->f.truncated ? " (os mais antigos ficaram de fora)" : "");
    ui_label(u, tx + 300, by + 5, info, FONT_REGULAR, 12, T.text3);
    y += 150;
    if (sh->err[0]) { ui_label(u, x, y, sh->err, FONT_REGULAR, 12, RGB(220, 70, 60)); y += 18; }
    gfx_fill(s, a.x + 16, y, a.w - 32, 1, T.separator);
    rect_t view = rect_make(a.x, y + 1, a.w, a.y + a.h - y - 1);
    static ref_t *refs;
    static int cap;
    if (cap < sh->f.n) { ref_t *nr = krealloc(refs, (usize)sh->f.n * sizeof(ref_t)); if (!nr) return; refs = nr; cap = sh->f.n; }
    for (int i = 0; i < sh->f.n; i++) refs[i] = (ref_t){PC.cur, i};
    list_rows(u, view, refs, sh->f.n, false, 160000, sh->req ? "Carregando os episódios…" : "Nenhum episódio com áudio neste feed");
}

static void paint(window_t *w, ui_t *u) {
    surface_t *s = u->s;
    pl_pump();
    if (PC.lists_dirty) lists_build();
    int sb = w->sidebar_w;
    int y = w->toolbar_h + 6;
    static const char *top[3] = {"Novos", "Baixados", "Buscar"};
    static const glyph_fn gi[3] = {g_new, g_down, glyph_search};
    static const int tv[3] = {V_NEW, V_DL, V_SEARCH};
    for (int i = 0; i < 3; i++) {
        if (ui_sidebar_item(u, 150000 + i, rect_make(10, y, sb - 20, 30), top[i], PC.view == tv[i], gi[i])) { PC.view = tv[i]; PC.scroll = 0; if (tv[i] != V_SEARCH) u->focus = 0; }
        y += 32;
    }
    y += 6;
    ui_sidebar_header(u, rect_make(10, y, sb - 20, 22), "Assinaturas");
    y += 26;
    rect_t lv = rect_make(0, y, sb, u->ch - y - 8);
    static int sscroll;
    rect_t pc = surface_push_clip(s, lv);
    for (int i = 0; i < PC.ns; i++) {
        rect_t r = rect_make(10, y + i * 34 - sscroll, sb - 20, 32);
        if (r.y + 32 < lv.y || r.y > lv.y + lv.h) continue;
        g_sb_show = i;
        if (ui_sidebar_item(u, 150100 + i, r, show_name(&PC.s[i]), PC.view == V_SHOW && PC.cur == i, g_sb_cover)) { PC.view = V_SHOW; PC.cur = i; PC.scroll = 0; }
        g_sb_show = -1;
        if (PC.s[i].req) ui_spinner(u, r.x + r.w - 12, r.y + 16, 5);
    }
    if (!PC.ns) ui_label(u, 22, y + 4, "Nenhuma assinatura", FONT_REGULAR, 12.5f, T.text3);
    surface_pop_clip(s, pc);
    ui_scroll(u, UI_ID, lv, PC.ns * 34 + 10, &sscroll);
    /* barra de ferramentas */
    paint_player(u, w);
    bool busy = false;
    for (int i = 0; i < PC.ns; i++) busy |= PC.s[i].req != NULL;
    if (ui_button_style(u, UI_ID, rect_make(u->cw - 12 - 116, TOOLBAR_Y(28), 116, 28), busy ? "Atualizando…" : "Atualizar", BTN_GRAY, !busy && PC.ns, glyph_reload))
        for (int i = 0; i < PC.ns; i++) feed_fetch(&PC.s[i], true);
    /* conteúdo */
    rect_t a = rect_make(sb, w->toolbar_h, u->cw - sb, u->ch - w->toolbar_h);
    gfx_fill(s, a.x, a.y, a.w, a.h, T.content_bg);
    if (PC.view == V_SHOW && (PC.cur < 0 || PC.cur >= PC.ns)) PC.view = V_NEW;
    if (PC.view == V_SEARCH) paint_search(u, a);
    else if (PC.view == V_SHOW) paint_show(u, a);
    else {
        bool nw = PC.view == V_NEW;
        ui_label(u, a.x + 28, a.y + 16, nw ? "Novos" : "Baixados", FONT_BOLD, 24, T.text);
        if (nw && PC.dreq) {
            char d[80];
            snprintf(d, sizeof d, "Baixando: %d%%%s", (int)(http_progress(PC.dreq) * 100), PC.ndq ? " (e mais na fila)" : "");
            ui_label(u, a.x + 160, a.y + 25, d, FONT_REGULAR, 12, T.text2);
        }
        rect_t view = rect_make(a.x, a.y + 56, a.w, a.h - 56);
        gfx_fill(s, a.x + 16, view.y - 1, a.w - 32, 1, T.separator);
        if (nw) list_rows(u, view, PC.newl, PC.nnew, true, 170000, PC.ns ? "Nenhum episódio nas assinaturas" : "Assine um podcast em Buscar");
        else list_rows(u, view, PC.dll, PC.ndl, true, 180000, "Nenhum episódio baixado");
    }
    if (!u->focus && !u->key_used) {
        if (u->key == ' ') { if (PL.playing) pl_pause(); else pl_resume(); u->key_used = true; }
        else if ((u->mods & MOD_CMD) && u->key == KEY_LEFT) { skip_by(-15); u->key_used = true; }
        else if ((u->mods & MOD_CMD) && u->key == KEY_RIGHT) { skip_by(30); u->key_used = true; }
    }
    if (PL.playing || PC.dreq || PC.sreq || busy) u->repaint = true;
}

/* ------------------------------------------------------------ ciclo de vida */
static void load_all(void) {
    if (PC.loaded) return;
    PC.loaded = true;
    datetime_t lt, ut;
    rtc_now(&lt);
    rtc_now_utc(&ut);
    PC.tzoff = (kit_days(lt.year, lt.month, lt.day) - kit_days(ut.year, ut.month, ut.day)) * 86400 +
               (lt.hour - ut.hour) * 3600 + (lt.minute - ut.minute) * 60;
    PC.tzoff = (PC.tzoff + 450) / 900 * 900;   /* fusos em múltiplos de 15 min */
    est_load();
    subs_load();
    PC.lists_dirty = true;
}
static void tick(app_t *a) {
    pl_pump();
    if (!PC.loaded) return;
    bool changed = false;
    i64 now = kit_now_secs();
    int active = 0;
    for (int i = 0; i < PC.ns; i++) if (PC.s[i].req) active++;
    for (int i = 0; i < PC.ns; i++) {
        show_t *s = &PC.s[i];
        if (s->req) {
            int st = http_poll(s->req);
            if (st) { feed_done(i, st); changed = true; i--; }   /* feed_done pode remover a assinatura i */
            continue;
        }
        if (active < 2 && (!s->fetched || now - s->fetched > REFRESH_SECS || now < s->fetched)) { feed_fetch(s, false); active++; }
    }
    cover_pump();
    search_pump();
    dl_pump();
    if (PC.es_dirty && timer_ticks() - PC.es_saved > 15000) est_save();
    u64 t = timer_ticks();
    if (PC.w && (changed || ((PL.playing || PC.dreq) && t - PC.last_inv > 250))) { PC.last_inv = t; wm_invalidate(PC.w); }
}
static void on_close(window_t *w) { PC.w = NULL; }   /* continua tocando (e baixando) com a janela fechada */
static void on_menu(app_t *a, int act);
static void launch(app_t *a) {
    if (PC.w) { wm_focus(PC.w); return; }
    load_all();
    PC.w = wm_create(&app_podcasts, "Podcasts", -1, -1, 1060, 680, WIN_RESIZABLE);
    if (!PC.w) return;
    PC.w->paint = paint;
    PC.w->on_close = on_close;
    PC.w->toolbar_h = TOOLBAR_H;
    PC.w->sidebar_w = 250;
    PC.w->min_w = 860;
    PC.w->min_h = 480;
    PC.w->title_x = -1;
    if (!PC.ns) PC.view = V_SEARCH;
}
static void on_quit(app_t *a) {
    pl_stop();
    if (PC.es_dirty) est_save();
}

enum { M_PLAY = 1, M_BACK, M_FWD, M_REFRESH, M_DONE };
static menu_item_t m_ctl[] = {{"Reproduzir/Pausar", "Espaço", M_PLAY}, {"Voltar 15 Segundos", "⌘←", M_BACK}, {"Avançar 30 Segundos", "⌘→", M_FWD},
                              {NULL}, {"Marcar como Ouvido", NULL, M_DONE}, {"Atualizar Todos", NULL, M_REFRESH}};
static menu_t menus[] = {{"Controles", m_ctl, 6}};
static void on_menu(app_t *a, int act) {
    if (act == M_PLAY) { if (PL.playing) pl_pause(); else pl_resume(); }
    else if (act == M_BACK) skip_by(-15);
    else if (act == M_FWD) skip_by(30);
    else if (act == M_REFRESH) for (int i = 0; i < PC.ns; i++) feed_fetch(&PC.s[i], true);
    else if (act == M_DONE && PC.sel_sh >= 0 && PC.sel_sh < PC.ns) {
        est_t *e = est_get(PC.s[PC.sel_sh].h, PC.sel_gid, true);
        if (e) { e->played = 1; e->pos = 0; PC.es_dirty = true; }
    }
    if (PC.w) wm_invalidate(PC.w);
}

/* ícone original: quadrado roxo com um microfone e ondas de transmissão */
static void icon(surface_t *s, int x, int y, int sz) {
    float u = sz / 64.0f;
    kit_tile(s, x, y, sz, RGB(196, 98, 246), RGB(118, 38, 196));
    float cx = x + 32 * u, cy = y + 28 * u;
    u32 w = RGB(255, 255, 255);
    gfx_ring_arc(s, cx, cy, 19 * u, 3.2f * u, 3.80f, 5.60f, RGBA(255, 255, 255, 170));
    gfx_ring_arc(s, cx, cy, 19 * u, 3.2f * u, 0.68f, 2.48f, RGBA(255, 255, 255, 170));
    gfx_ring_arc(s, cx, cy, 12.5f * u, 3.0f * u, 3.95f, 5.45f, RGBA(255, 255, 255, 230));
    gfx_ring_arc(s, cx, cy, 12.5f * u, 3.0f * u, 0.83f, 2.33f, RGBA(255, 255, 255, 230));
    gfx_circle(s, cx, cy, 6 * u, w);
    gfx_round_rect(s, cx - 3 * u, cy + 4 * u, 6 * u, 20 * u, 3 * u, w);
}
app_t app_podcasts = {.name = "Podcasts", .exec = "podcasts", .draw_icon = icon, .launch = launch, .tick = tick, .on_quit = on_quit,
                      .on_menu = on_menu, .menus = menus, .nmenus = 1, .always_tick = true};
