/* mOS — Planilha: planilhas com fórmulas, no estilo do Numbers. Cada documento abre numa janela própria.
 *
 * A grade (52 colunas por 500 linhas no começo; cresce ao inserir ou ao chegar ao fim) tem cabeçalhos fixos, rolagem
 * nas duas direções, largura de coluna ajustável no cabeçalho, seleção de intervalo com o mouse ou ⇧ + setas, barra
 * de fórmula com o nome da célula, formatação (número, moeda, porcentagem, data, negrito, alinhamento, cor de fundo),
 * área de transferência em TSV, desfazer, ordenar, inserir/apagar linhas e colunas e preencher para baixo.
 * Abre e grava CSV (";" ou ",") e o formato nativo .planilha (texto UTF-8 com fórmulas, formatos e larguras).
 * O cálculo e os formatos de arquivo ficam em planilha_motor.h, sem dependência de interface. */
#include "kit.h"
#include "planilha_motor.h"

extern app_t app_planilha;
void planilha_open_file(const char *path);

#define HDR_H    22          /* cabeçalho das colunas */
#define HDR_W    46          /* cabeçalho das linhas */
#define ROW_H    22
#define FBAR_H   34          /* barra de fórmula */
#define SBAR_H   26          /* barra inferior (soma, média, contagem) */
#define SCR      11          /* barras de rolagem */
#define CELL_FS  13.0f
#define UNDO_MAX 60
#define UNDO_BYTES (24 << 20)
#define MAXDOCS  24
#define MAXFILES 64

enum { DR_NONE, DR_SEL, DR_COLW, DR_VSCR, DR_HSCR, DR_COLS, DR_ROWS, DR_REF };

typedef struct { char *t; int n, ar, ac; } snap_t;

typedef struct {
    window_t *w;
    pl_sheet_t *sh;
    char path[256];
    char name[96];
    bool dirty;
    int ar, ac;              /* célula ativa */
    int er, ec;              /* outro canto da seleção */
    int sx, sy;              /* rolagem, em pontos */
    bool editing, in_bar, want_visible;
    char eb[2048];           /* texto em edição */
    int elen, ecaret;
    int drag, drag_col, drag_x0, drag_w0, drag_off;
    int ref_pos, ref_len, ref_r, ref_c;   /* referência inserida com o mouse durante a edição de uma fórmula */
    snap_t undo[UNDO_MAX], redo[UNDO_MAX];
    int nundo, nredo;
    int *colx;               /* posição acumulada de cada coluna (nc + 1), refeita a cada quadro */
    int colx_cap;
    /* folha "Abrir" */
    bool opening;
    char open_buf[256];
    char (*files)[256];
    int nfiles, open_scroll;
    u32 well;                /* cor do poço de cor (o popover escreve aqui depois da pintura) */
    int well_r, well_c;
    bool dlg_csv_first;      /* o diálogo de salvar aberto pelo "Exportar como CSV" lista o CSV primeiro */
} pdoc_t;

static pdoc_t *docs[MAXDOCS];
static int untitled_seq;
static pl_clip_t *g_clip;    /* cópia interna (com fórmulas e formatos) */
static char *g_clip_text;    /* o TSV que foi junto para a área de transferência do sistema */

static const char *fmt_names[] = {"Automático", "Número", "Moeda (R$)", "Porcentagem", "Data"};
static const u32 fill_colors[] = {0, RGB(255, 236, 140), RGB(198, 239, 206), RGB(200, 224, 255), RGB(255, 205, 215),
                                  RGB(255, 214, 170), RGB(225, 225, 230)};

static bool doc_alive(pdoc_t *d) { for (int i = 0; i < MAXDOCS; i++) if (docs[i] == d && d) return true; return false; }

static double now_serial(void) {
    datetime_t t;
    rtc_now(&t);
    return pl_serial(t.year, t.month, t.day) + (t.hour * 3600 + t.minute * 60 + t.second) / 86400.0;
}

/* ------------------------------------------------------------ seleção */
static void sel_rect(pdoc_t *d, int *r0, int *c0, int *r1, int *c1) {
    *r0 = MIN(d->ar, d->er); *r1 = MAX(d->ar, d->er);
    *c0 = MIN(d->ac, d->ec); *c1 = MAX(d->ac, d->ec);
}
static void clamp_sel(pdoc_t *d) {
    d->ar = CLAMP(d->ar, 0, d->sh->nr - 1); d->er = CLAMP(d->er, 0, d->sh->nr - 1);
    d->ac = CLAMP(d->ac, 0, d->sh->nc - 1); d->ec = CLAMP(d->ec, 0, d->sh->nc - 1);
}

/* ------------------------------------------------------------ desfazer */
static void snap_drop(snap_t *v, int *n, int i) { kfree(v[i].t); memmove(v + i, v + i + 1, sizeof *v * (*n - i - 1)); (*n)--; }
static void push_snap(snap_t *v, int *n, char *t, int len, int ar, int ac) {
    if (*n == UNDO_MAX) snap_drop(v, n, 0);
    v[*n].t = t; v[*n].n = len; v[*n].ar = ar; v[*n].ac = ac;
    (*n)++;
}
static void push_undo(pdoc_t *d) {
    int n;
    char *t = pl_save_native(d->sh, &n);
    if (!t) return;
    push_snap(d->undo, &d->nundo, t, n, d->ar, d->ac);
    while (d->nredo) snap_drop(d->redo, &d->nredo, d->nredo - 1);
    /* limite de memória: as fotos mais antigas saem primeiro */
    long total = 0;
    for (int i = 0; i < d->nundo; i++) total += d->undo[i].n;
    while (total > UNDO_BYTES && d->nundo > 1) { total -= d->undo[0].n; snap_drop(d->undo, &d->nundo, 0); }
}
static void undo_step(pdoc_t *d, bool undo) {
    snap_t *from = undo ? d->undo : d->redo, *to = undo ? d->redo : d->undo;
    int *nf = undo ? &d->nundo : &d->nredo, *nt = undo ? &d->nredo : &d->nundo;
    if (!*nf) return;
    int n;
    char *cur = pl_save_native(d->sh, &n);
    if (cur) push_snap(to, nt, cur, n, d->ar, d->ac);
    snap_t s = from[*nf - 1];
    (*nf)--;
    pl_load_native(d->sh, s.t, s.n);
    d->ar = d->er = s.ar;
    d->ac = d->ec = s.ac;
    clamp_sel(d);
    kfree(s.t);
    d->dirty = true;
    d->want_visible = true;
}
static void undo_clear(pdoc_t *d) {
    while (d->nundo) snap_drop(d->undo, &d->nundo, d->nundo - 1);
    while (d->nredo) snap_drop(d->redo, &d->nredo, d->nredo - 1);
}
static void changed(pdoc_t *d) {
    pl_recalc(d->sh);
    d->dirty = true;
    if (d->w) wm_invalidate(d->w);
}

/* ------------------------------------------------------------ edição de texto da célula */
static void edit_begin(pdoc_t *d, bool keep, bool bar) {
    pl_cell_t *cl = pl_get(d->sh, d->ar, d->ac);
    d->elen = 0;
    if (keep && cl && cl->src) { snprintf(d->eb, sizeof d->eb, "%s", cl->src); d->elen = (int)strlen(d->eb); }
    d->eb[d->elen] = 0;
    d->ecaret = d->elen;
    d->editing = true;
    d->in_bar = bar;
    d->ref_len = 0;
}
static void edit_insert(pdoc_t *d, const char *t, int n) {
    if (n <= 0 || d->elen + n >= (int)sizeof d->eb - 1) return;
    memmove(d->eb + d->ecaret + n, d->eb + d->ecaret, d->elen - d->ecaret + 1);
    memcpy(d->eb + d->ecaret, t, n);
    d->elen += n;
    d->ecaret += n;
    d->ref_len = 0;
}
static void edit_delete(pdoc_t *d, int a, int b) {
    if (a < 0 || b > d->elen || a >= b) return;
    memmove(d->eb + a, d->eb + b, d->elen - b + 1);
    d->elen -= b - a;
    if (d->ecaret > b) d->ecaret -= b - a;
    else if (d->ecaret > a) d->ecaret = a;
    d->ref_len = 0;
}
static void edit_commit(pdoc_t *d) {
    if (!d->editing) return;
    d->editing = false;
    d->ref_len = 0;
    pl_cell_t *cl = pl_get(d->sh, d->ar, d->ac);
    const char *old = cl && cl->src ? cl->src : "";
    if (!strcmp(old, d->eb)) return;
    push_undo(d);
    pl_set(d->sh, d->ar, d->ac, d->eb);
    changed(d);
}
/* durante a edição de uma fórmula, um clique numa célula insere a referência (depois de operador, "(" ou ";") */
static bool edit_wants_ref(pdoc_t *d) {
    if (!d->editing || d->eb[0] != '=') return false;
    if (d->ref_len && d->ecaret == d->ref_pos + d->ref_len) return true;
    if (d->ecaret == 0) return false;
    char p = d->eb[d->ecaret - 1];
    return strchr("=(;,+-*/^&<>:", p) != NULL;
}
static void edit_set_ref(pdoc_t *d, int r0, int c0, int r1, int c1) {
    if (d->ref_len) {
        memmove(d->eb + d->ref_pos, d->eb + d->ref_pos + d->ref_len, d->elen - d->ref_pos - d->ref_len + 1);
        d->elen -= d->ref_len;
        d->ecaret = d->ref_pos;
    } else d->ref_pos = d->ecaret;
    char t[40], b[16];
    pl_cell_name(MIN(r0, r1), MIN(c0, c1), t, sizeof t);
    if (r0 != r1 || c0 != c1) { pl_cell_name(MAX(r0, r1), MAX(c0, c1), b, sizeof b); strcat(t, ":"); strcat(t, b); }
    edit_insert(d, t, (int)strlen(t));
    d->ref_len = (int)strlen(t);
}

/* ------------------------------------------------------------ operações na seleção */
static void move_to(pdoc_t *d, int r, int c, bool extend) {
    pl_sheet_t *sh = d->sh;
    /* chegando ao fim da grade, ela cresce (como no Numbers) */
    if (r >= sh->nr && sh->nr < PL_MAXR) pl_resize(sh, sh->nr + 100, sh->nc);
    if (c >= sh->nc && sh->nc < PL_MAXC) pl_resize(sh, sh->nr, sh->nc + 10);
    r = CLAMP(r, 0, sh->nr - 1);
    c = CLAMP(c, 0, sh->nc - 1);
    if (extend) { d->er = r; d->ec = c; }
    else { d->ar = d->er = r; d->ac = d->ec = c; }
    d->want_visible = true;
}
static void clear_range(pdoc_t *d, bool formats) {
    int r0, c0, r1, c1;
    sel_rect(d, &r0, &c0, &r1, &c1);
    bool any = false;
    for (int r = r0; r <= r1 && !any; r++)
        for (int c = c0; c <= c1 && !any; c++) { pl_cell_t *cl = pl_get(d->sh, r, c); if (cl && (cl->src || formats)) any = true; }
    if (!any) return;
    push_undo(d);
    for (int r = r0; r <= r1; r++)
        for (int c = c0; c <= c1; c++) {
            pl_cell_t *cl = pl_get(d->sh, r, c);
            if (!cl) continue;
            if (formats) { pl_cell_free(cl); d->sh->c[r * d->sh->nc + c] = NULL; }
            else pl_set(d->sh, r, c, NULL);
        }
    changed(d);
}
enum { AP_FMT, AP_BOLD, AP_ALIGN, AP_FILL };
static void apply(pdoc_t *d, int what, unsigned v) {
    int r0, c0, r1, c1;
    sel_rect(d, &r0, &c0, &r1, &c1);
    push_undo(d);
    for (int r = r0; r <= r1; r++)
        for (int c = c0; c <= c1; c++) {
            pl_cell_t *cl = what == AP_FILL && !v ? pl_get(d->sh, r, c) : pl_at(d->sh, r, c);
            if (!cl) continue;
            if (what == AP_FMT) cl->fmt = (u8)v;
            else if (what == AP_BOLD) cl->bold = (u8)v;
            else if (what == AP_ALIGN) cl->align = (u8)v;
            else cl->fill = v;
            if (!cl->src && !cl->fmt && !cl->align && !cl->bold && !cl->fill) { pl_cell_free(cl); d->sh->c[r * d->sh->nc + c] = NULL; }
        }
    changed(d);
}
static void do_copy(pdoc_t *d, bool cut) {
    int r0, c0, r1, c1;
    sel_rect(d, &r0, &c0, &r1, &c1);
    pl_clip_free(g_clip);
    g_clip = pl_clip_copy(d->sh, r0, c0, r1, c1);
    int n;
    char *t = pl_range_text(d->sh, r0, c0, r1, c1, '\t', "\n", &n);
    if (g_clip_text) kfree(g_clip_text);
    g_clip_text = t;
    if (t) clipboard_set(t, n);
    if (cut) clear_range(d, true);
}
static void do_paste(pdoc_t *d) {
    const char *t = clipboard_get();
    int r0, c0, r1, c1;
    sel_rect(d, &r0, &c0, &r1, &c1);
    bool ours = g_clip && g_clip_text && t && !strcmp(t, g_clip_text);
    if (!ours && (!t || !*t)) return;
    push_undo(d);
    if (ours && g_clip->h == 1 && g_clip->w == 1 && (r1 > r0 || c1 > c0)) {
        /* uma célula colada numa seleção maior preenche a seleção toda */
        for (int r = r0; r <= r1; r++) for (int c = c0; c <= c1; c++) pl_clip_paste(d->sh, g_clip, r, c);
    } else if (ours) {
        pl_clip_paste(d->sh, g_clip, r0, c0);
        d->ar = r0; d->ac = c0;
        d->er = MIN(r0 + g_clip->h - 1, d->sh->nr - 1);
        d->ec = MIN(c0 + g_clip->w - 1, d->sh->nc - 1);
    } else {
        int w = 0, h = pl_read_delim(d->sh, t, (int)strlen(t), '\t', r0, c0, &w);
        d->ar = r0; d->ac = c0;
        d->er = MIN(r0 + MAX(h, 1) - 1, d->sh->nr - 1);
        d->ec = MIN(c0 + MAX(w, 1) - 1, d->sh->nc - 1);
    }
    changed(d);
}
static void do_fill(pdoc_t *d, bool right) {
    int r0, c0, r1, c1;
    sel_rect(d, &r0, &c0, &r1, &c1);
    push_undo(d);
    if (!right) pl_fill_down(d->sh, r0, c0, r1, c1);
    else {
        /* à direita: a primeira coluna da seleção vai para as outras */
        int from = c0, t0 = c0 + 1;
        if (c0 == c1) { if (c0 == 0) return; from = c0 - 1; t0 = c0; }
        for (int r = r0; r <= r1; r++) {
            pl_cell_t *s = pl_get(d->sh, r, from), empty;
            memset(&empty, 0, sizeof empty);
            pl_cell_t cp = s ? *s : empty;
            cp.src = s && s->src ? strdup(s->src) : NULL;
            for (int c = t0; c <= c1; c++) pl_put_cell(d->sh, r, c, &cp, 0, c - from);
            if (cp.src) kfree(cp.src);
        }
    }
    changed(d);
}
static void do_sort(pdoc_t *d, bool desc) {
    int r0, c0, r1, c1;
    sel_rect(d, &r0, &c0, &r1, &c1);
    int key = d->ac;
    if (r0 == r1) {
        /* uma célula só: a tabela inteira (linhas usadas), com cabeçalho de texto na primeira linha se houver */
        int mr, mc;
        pl_extent(d->sh, &mr, &mc);
        if (mr < 1) return;
        r0 = 0; r1 = mr; c0 = 0; c1 = mc;
        pl_cell_t *h = pl_get(d->sh, 0, key), *b = pl_get(d->sh, 1, key);
        if (h && h->src && h->vt == PLV_STR && (!b || b->vt != PLV_STR)) r0 = 1;
    }
    push_undo(d);
    pl_sort(d->sh, r0, c0, r1, c1, key, desc);
    changed(d);
}
static void do_rows(pdoc_t *d, int op) {   /* 0 inserir acima, 1 inserir abaixo, 2 apagar */
    int r0, c0, r1, c1;
    sel_rect(d, &r0, &c0, &r1, &c1);
    push_undo(d);
    int n = r1 - r0 + 1;
    if (op == 2) { pl_delete(d->sh, 0, r0, n); d->er = d->ar = r0; }
    else pl_insert(d->sh, 0, op ? r1 + 1 : r0, n);
    clamp_sel(d);
    changed(d);
}
static void do_cols(pdoc_t *d, int op) {
    int r0, c0, r1, c1;
    sel_rect(d, &r0, &c0, &r1, &c1);
    push_undo(d);
    int n = c1 - c0 + 1;
    if (op == 2) { pl_delete(d->sh, 1, c0, n); d->ec = d->ac = c0; }
    else pl_insert(d->sh, 1, op ? c1 + 1 : c0, n);
    clamp_sel(d);
    changed(d);
}

/* ------------------------------------------------------------ arquivos */
static const char *base_name(const char *p) { const char *s = strrchr(p, '/'); return s ? s + 1 : p; }
static bool is_csv(const char *p) { const char *e = vfs_ext(base_name(p)); return !strcasecmp(e, "csv") || !strcasecmp(e, "tsv") || !strcasecmp(e, "txt"); }
static void doc_title(pdoc_t *d) {
    if (d->path[0]) snprintf(d->name, sizeof d->name, "%s", base_name(d->path));
    if (d->w && strcmp(d->w->title, d->name)) wm_set_title(d->w, d->name);
}
static bool write_doc(pdoc_t *d) {
    bool csv = is_csv(d->path);
    int n = 0;
    char *t = csv ? pl_save_csv(d->sh, ';', &n) : pl_save_native(d->sh, &n);
    bool ok = t && vfs_write_file(d->path, t, n) != NULL;
    if (t) kfree(t);
    if (!ok) { notify("Não foi possível salvar a planilha", "O local é somente leitura. Salve em Documentos."); return false; }
    d->dirty = false;
    doc_title(d);
    notify(csv ? "Planilha exportada em CSV" : "Planilha salva", csv ? "O CSV guarda só os valores; as fórmulas e os formatos ficam no formato .planilha." : d->path);
    return true;
}
static void pl_save_cb(int button, const char *dir, const char *name, int fmt, void *ctx) {
    pdoc_t *d = ctx;
    if (button != 2 || !name[0] || !doc_alive(d)) return;
    bool csv = d->dlg_csv_first ? fmt == 0 : fmt == 1;
    const char *ext = csv ? ".csv" : ".planilha";
    usize nl = strlen(name), el = strlen(ext);
    bool has = nl > el && !strcasecmp(name + nl - el, ext);
    char old[256];
    snprintf(old, sizeof old, "%s", d->path);
    snprintf(d->path, sizeof d->path, "%s/%s%s", dir, name, has ? "" : ext);
    if (!write_doc(d)) snprintf(d->path, sizeof d->path, "%s", old);
}
static void save_as(pdoc_t *d, bool csv_first) {
    static const char *f_nat[] = {"Planilha (.planilha)", "CSV com ponto e vírgula (.csv)"};
    static const char *f_csv[] = {"CSV com ponto e vírgula (.csv)", "Planilha (.planilha)"};
    char nm[96];
    snprintf(nm, sizeof nm, "%s", d->name);
    char *dot = strrchr(nm, '.');
    if (dot && dot != nm) *dot = 0;
    d->dlg_csv_first = csv_first;
    save_dialog_show(csv_first ? "Exportar como CSV" : "Salvar planilha",
                     "Escolha um nome e um local. O formato .planilha guarda as fórmulas, os formatos e as larguras.",
                     nm, csv_first ? f_csv : f_nat, 2, false, pl_save_cb, d);
}
static void save(pdoc_t *d) { if (d->path[0]) write_doc(d); else save_as(d, false); }

static bool load_into(pdoc_t *d, const char *path) {
    vnode_t *v = vfs_lookup(path);
    if (!v || v->dir) return false;
    if (vfs_paged(v)) vfs_ensure(v);
    if (!v->data && v->size) return false;
    const char *buf = v->data ? (const char *)v->data : "";
    int n = (int)v->size;
    bool ok = pl_is_native(buf, n) ? pl_load_native(d->sh, buf, n) : pl_load_csv(d->sh, buf, n);
    if (!ok) return false;
    snprintf(d->path, sizeof d->path, "%s", path);
    d->dirty = false;
    d->ar = d->ac = d->er = d->ec = 0;
    d->sx = d->sy = 0;
    d->editing = false;
    undo_clear(d);
    doc_title(d);
    return true;
}

/* ------------------------------------------------------------ desenho: símbolos e ícone (arte original) */
static void g_bold(surface_t *s, int x, int y, int sz, u32 c) { text_draw_center(s, font_get(FONT_BOLD), sz * 0.8f, rect_make(x, y, sz, sz), c, "N"); }
static void g_align(surface_t *s, int x, int y, int sz, u32 c, int kind) {
    static const float lens[4] = {1.0f, 0.62f, 0.86f, 0.5f};
    float t = MAX(1.4f, sz / 12.0f);
    for (int i = 0; i < 4; i++) {
        float w = sz * 0.78f * lens[i], x0 = x + sz * 0.11f;
        if (kind == 1) x0 = x + (sz - w) / 2;
        if (kind == 2) x0 = x + sz * 0.89f - w;
        float yy = y + sz * (0.22f + i * 0.19f);
        gfx_line(s, x0, yy, x0 + w, yy, t, c);
    }
}
static void g_al_l(surface_t *s, int x, int y, int sz, u32 c) { g_align(s, x, y, sz, c, 0); }
static void g_al_c(surface_t *s, int x, int y, int sz, u32 c) { g_align(s, x, y, sz, c, 1); }
static void g_al_r(surface_t *s, int x, int y, int sz, u32 c) { g_align(s, x, y, sz, c, 2); }
static void g_sort(surface_t *s, int x, int y, int sz, u32 c, bool desc) {
    float t = MAX(1.4f, sz / 12.0f), ax = x + sz * 0.28f, top = y + sz * 0.16f, bot = y + sz * 0.84f;
    gfx_line(s, ax, top, ax, bot, t, c);
    float hy = desc ? bot : top, d = desc ? -1 : 1;
    gfx_line(s, ax, hy, ax - sz * 0.16f, hy + d * sz * 0.18f, t, c);
    gfx_line(s, ax, hy, ax + sz * 0.16f, hy + d * sz * 0.18f, t, c);
    for (int i = 0; i < 3; i++) {
        float w = sz * (desc ? 0.44f - i * 0.12f : 0.2f + i * 0.12f), yy = y + sz * (0.26f + i * 0.24f);
        gfx_line(s, x + sz * 0.5f, yy, x + sz * 0.5f + w, yy, t, c);
    }
}
static void g_sort_up(surface_t *s, int x, int y, int sz, u32 c) { g_sort(s, x, y, sz, c, false); }
static void g_sort_dn(surface_t *s, int x, int y, int sz, u32 c) { g_sort(s, x, y, sz, c, true); }

static void icon(surface_t *s, int x, int y, int sz) {
    float u = sz / 64.0f;
    kit_tile(s, x, y, sz, RGB(76, 205, 110), RGB(26, 146, 74));
    /* folha com grade */
    float fx = x + 14 * u, fy = y + 15 * u, fw = 36 * u, fh = 34 * u;
    gfx_round_rect(s, fx, fy, fw, fh, 3.5f * u, RGB(255, 255, 255));
    gfx_round_rect_ex(s, fx, fy, fw, 8 * u, 3.5f * u, 3.5f * u, 0, 0, RGB(214, 244, 222), RGB(214, 244, 222));
    u32 line = RGBA(30, 120, 60, 110);
    for (int i = 1; i < 4; i++) gfx_fill(s, (int)(fx + 1 * u), (int)(fy + (8 + i * 6.5f) * u), (int)(fw - 2 * u), MAX(1, (int)(0.9f * u)), line);
    gfx_fill(s, (int)(fx + 1 * u), (int)(fy + 8 * u), (int)(fw - 2 * u), MAX(1, (int)(1.1f * u)), RGBA(30, 120, 60, 150));
    for (int i = 1; i < 3; i++) gfx_fill(s, (int)(fx + i * 12 * u), (int)(fy + 1 * u), MAX(1, (int)(0.9f * u)), (int)(fh - 2 * u), line);
    /* barras de um gráfico pequeno no canto */
    static const float hb[3] = {7, 12, 17};
    for (int i = 0; i < 3; i++) {
        float bx = x + (36 + i * 6) * u, by = y + (47 - hb[i]) * u;
        gfx_round_rect(s, bx, by, 4.5f * u, hb[i] * u, 1.2f * u, i == 2 ? RGB(255, 159, 10) : RGB(52, 170, 220));
    }
}

/* ------------------------------------------------------------ geometria da grade */
static void layout_cols(pdoc_t *d) {
    int nc = d->sh->nc;
    if (d->colx_cap < nc + 1) {
        int *n = krealloc(d->colx, sizeof(int) * (nc + 1));
        if (!n) return;
        d->colx = n;
        d->colx_cap = nc + 1;
    }
    d->colx[0] = 0;
    for (int c = 0; c < nc; c++) d->colx[c + 1] = d->colx[c] + d->sh->colw[c];
}
static int col_at(pdoc_t *d, int x) {   /* x em coordenadas da planilha */
    int lo = 0, hi = d->sh->nc - 1;
    if (x < 0) return 0;
    while (lo < hi) { int m = (lo + hi + 1) / 2; if (d->colx[m] <= x) lo = m; else hi = m - 1; }
    return lo;
}
static void scroll_into_view(pdoc_t *d, rect_t cells, int r, int c) {
    int y = r * ROW_H, x = d->colx[c], w = d->sh->colw[c];
    if (y < d->sy) d->sy = y;
    if (y + ROW_H > d->sy + cells.h) d->sy = y + ROW_H - cells.h;
    if (x < d->sx) d->sx = x;
    if (x + w > d->sx + cells.w) d->sx = MIN(x, x + w - cells.w);
}

/* ------------------------------------------------------------ teclado */
static void keys(pdoc_t *d, ui_t *u, rect_t cells) {
    if (!u->key || u->key_used) return;
    int k = u->key;
    bool sh = u->mods & MOD_SHIFT, cmd = u->mods & MOD_CMD;
    if (u->mods & MOD_CTRL) return;
    int page = MAX(1, cells.h / ROW_H - 1);
    if (d->editing) {
        if (cmd) return;
        u->key_used = true;
        u->caret_blink = u->now;
        switch (k) {
        case KEY_ENTER: edit_commit(d); move_to(d, d->ar + (sh ? -1 : 1), d->ac, false); return;
        case KEY_TAB: edit_commit(d); move_to(d, d->ar, d->ac + (sh ? -1 : 1), false); return;
        case KEY_ESC: d->editing = false; d->ref_len = 0; return;
        case KEY_UP: case KEY_DOWN: case KEY_PGUP: case KEY_PGDN:
            edit_commit(d);
            move_to(d, d->ar + (k == KEY_UP ? -1 : k == KEY_DOWN ? 1 : k == KEY_PGUP ? -page : page), d->ac, false);
            return;
        case KEY_LEFT: d->ecaret = utf8_prev(d->eb, d->ecaret); d->ref_len = 0; return;
        case KEY_RIGHT: if (d->ecaret < d->elen) d->ecaret = utf8_next(d->eb, d->ecaret); d->ref_len = 0; return;
        case KEY_HOME: d->ecaret = 0; return;
        case KEY_END: d->ecaret = d->elen; return;
        case KEY_BACKSPACE: if (d->ecaret > 0) edit_delete(d, utf8_prev(d->eb, d->ecaret), d->ecaret); return;
        case KEY_DELETE: if (d->ecaret < d->elen) edit_delete(d, d->ecaret, utf8_next(d->eb, d->ecaret)); return;
        }
        if (u->text[0]) edit_insert(d, u->text, (int)strlen(u->text));
        return;
    }
    int r = sh ? d->er : d->ar, c = sh ? d->ec : d->ac;
    if (cmd) {
        int mr, mc;
        pl_extent(d->sh, &mr, &mc);
        if (k == KEY_UP) move_to(d, 0, c, sh);
        else if (k == KEY_DOWN) move_to(d, MAX(mr, 0), c, sh);
        else if (k == KEY_LEFT) move_to(d, r, 0, sh);
        else if (k == KEY_RIGHT) move_to(d, r, MAX(mc, 0), sh);
        else return;
        u->key_used = true;
        return;
    }
    u->key_used = true;
    switch (k) {
    case KEY_UP: move_to(d, r - 1, c, sh); return;
    case KEY_DOWN: move_to(d, r + 1, c, sh); return;
    case KEY_LEFT: move_to(d, r, c - 1, sh); return;
    case KEY_RIGHT: move_to(d, r, c + 1, sh); return;
    case KEY_PGUP: move_to(d, r - page, c, sh); return;
    case KEY_PGDN: move_to(d, r + page, c, sh); return;
    case KEY_HOME: move_to(d, r, 0, sh); return;
    case KEY_END: { int mr, mc; pl_extent(d->sh, &mr, &mc); move_to(d, r, MAX(mc, 0), sh); return; }
    case KEY_ENTER: move_to(d, d->ar + (sh ? -1 : 1), d->ac, false); return;
    case KEY_TAB: move_to(d, d->ar, d->ac + (sh ? -1 : 1), false); return;
    case KEY_BACKSPACE: case KEY_DELETE: clear_range(d, false); return;
    case KEY_F2: edit_begin(d, true, false); return;
    case KEY_ESC: d->er = d->ar; d->ec = d->ac; return;
    }
    if (u->text[0]) { edit_begin(d, false, false); edit_insert(d, u->text, (int)strlen(u->text)); u->caret_blink = u->now; return; }
    u->key_used = false;
}

/* ------------------------------------------------------------ barra de ferramentas */
static void toolbar(pdoc_t *d, ui_t *u) {
    surface_t *s = u->s;
    pl_cell_t *cl = pl_get(d->sh, d->ar, d->ac);
    int x = u->cw - 12;
    /* cor de preenchimento */
    if (d->well_r != d->ar || d->well_c != d->ac || !d->well) {
        d->well = cl && cl->fill ? cl->fill : RGB(255, 255, 255);
        d->well_r = d->ar; d->well_c = d->ac;
    }
    rect_t wr = rect_make(x - 28, TOOLBAR_Y(24), 28, 24);
    if (ui_color_well(u, UI_ID, wr, &d->well)) {
        edit_commit(d);
        u32 c = d->well | 0xFF000000u;
        apply(d, AP_FILL, c == RGB(255, 255, 255) ? 0 : c);   /* branco = sem preenchimento */
    }
    ui_tooltip(u, UI_ID, wr, "Cor de preenchimento");
    x = wr.x - 12;
    /* negrito e alinhamento */
    static glyph_fn tg[4] = {g_bold, g_al_l, g_al_c, g_al_r};
    static const char *tn[4] = {"Negrito", "Alinhar à esquerda", "Centralizar", "Alinhar à direita"};
    int tx = x - 4 * 32 - 4;
    ui_tool_group(u, rect_make(tx - 4, TOOLBAR_Y(32), 4 * 32 + 8, 32));
    for (int i = 0; i < 4; i++) {
        rect_t r = rect_make(tx + i * 32, TOOLBAR_Y(28), 32, 28);
        bool on = i == 0 ? cl && cl->bold : cl && cl->align == i;
        if (on) gfx_round_rect(s, r.x + 1, r.y, r.w - 2, r.h, 8, T.dark ? RGBA(255, 255, 255, 40) : RGBA(0, 0, 0, 22));
        else if (ui_hit(u, r)) gfx_round_rect(s, r.x + 1, r.y, r.w - 2, r.h, 8, T.dark ? RGBA(255, 255, 255, 18) : RGBA(0, 0, 0, 10));
        tg[i](s, r.x + 6, r.y + 4, 20, on ? T.accent : T.text);
        ui_tooltip(u, 4100 + i, r, tn[i]);
        if (ui_clicked(u, 4200 + i, r)) {
            edit_commit(d);
            if (i == 0) apply(d, AP_BOLD, !(cl && cl->bold));
            else apply(d, AP_ALIGN, on ? PLA_AUTO : (unsigned)i);
        }
    }
    x = tx - 4 - 12;
    /* formato numérico */
    int cur = cl ? cl->fmt : PLF_AUTO;
    if (cur == PLF_DATAHORA) cur = PLF_DATA;
    rect_t pr = rect_make(x - 128, TOOLBAR_Y(28), 128, 28);
    int nf = ui_popup(u, UI_ID, pr, fmt_names, 5, cur);
    if (nf != cur) { edit_commit(d); apply(d, AP_FMT, (unsigned)nf); }
    x = pr.x - 12;
    /* ordenar */
    static glyph_fn sg[2] = {g_sort_up, g_sort_dn};
    static const char *sn[2] = {"Ordenar em ordem crescente", "Ordenar em ordem decrescente"};
    int sx0 = x - 2 * 32 - 4;
    ui_tool_group(u, rect_make(sx0 - 4, TOOLBAR_Y(32), 2 * 32 + 8, 32));
    for (int i = 0; i < 2; i++) {
        rect_t r = rect_make(sx0 + i * 32, TOOLBAR_Y(28), 32, 28);
        if (ui_hit(u, r)) gfx_round_rect(s, r.x + 1, r.y, r.w - 2, r.h, 8, T.dark ? RGBA(255, 255, 255, 18) : RGBA(0, 0, 0, 10));
        sg[i](s, r.x + 6, r.y + 4, 20, T.text);
        ui_tooltip(u, 4300 + i, r, sn[i]);
        if (ui_clicked(u, 4400 + i, r)) { edit_commit(d); do_sort(d, i == 1); }
    }
    /* título (à esquerda, depois dos semáforos) */
    int tw = sx0 - 16 - 96;
    if (tw > 60) ui_title(u, 96, 0, 36, tw, d->name, d->dirty ? "Editado" : NULL);
}

/* ------------------------------------------------------------ folha "Abrir" */
static void scan_files(pdoc_t *d) {
    static const char *dirs[] = {"/Documentos", "/Mesa", "/Downloads"};
    if (!d->files) d->files = kcalloc(MAXFILES, 256);
    d->nfiles = 0;
    if (!d->files) return;
    for (int i = 0; i < 3; i++) {
        char dp[200];
        snprintf(dp, sizeof dp, "%s", home_sub(dirs[i]));
        vnode_t *dv = vfs_lookup(dp);
        if (!dv || !dv->dir) continue;
        for (vnode_t *c = dv->child; c && d->nfiles < MAXFILES; c = c->next) {
            if (c->dir || c->name[0] == '.') continue;
            const char *e = vfs_ext(c->name);
            if (strcasecmp(e, "planilha") && strcasecmp(e, "csv") && strcasecmp(e, "tsv")) continue;
            snprintf(d->files[d->nfiles++], 256, "%s/%s", dp, c->name);
        }
    }
}
static pdoc_t *doc_new(const char *path);
static void open_path_from(pdoc_t *d, const char *path) {
    for (int i = 0; i < MAXDOCS; i++)
        if (docs[i] && docs[i]->path[0] && !strcmp(docs[i]->path, path)) { wm_focus(docs[i]->w); return; }
    int mr, mc;
    pl_extent(d->sh, &mr, &mc);
    if (!d->path[0] && !d->dirty && mr < 0) {
        if (!load_into(d, path)) notify("Não foi possível abrir", path);
        return;
    }
    doc_new(path);
}
static void open_sheet(pdoc_t *d, ui_t *u) {
    rect_t p = ui_sheet(u, 520, 400, d->w->toolbar_h + 4);
    surface_t *s = u->s;
    ui_label(u, p.x + 20, p.y + 16, "Abrir planilha", FONT_SEMIBOLD, 15, T.text);
    ui_label(u, p.x + 20, p.y + 40, "Documentos, Mesa e Downloads (.planilha, .csv, .tsv). Ou digite o caminho.", FONT_REGULAR, 11, T.text2);
    rect_t lr = rect_make(p.x + 12, p.y + 62, p.w - 24, p.h - 62 - 92);
    gfx_round_rect(s, lr.x, lr.y, lr.w, lr.h, 8, T.dark ? RGB(32, 32, 36) : RGB(246, 246, 248));
    rect_t pc = surface_push_clip(s, lr);
    int y = lr.y + 4 - d->open_scroll;
    for (int i = 0; i < d->nfiles; i++, y += 26) {
        rect_t r = rect_make(lr.x, y, lr.w, 26);
        if (y + 26 < lr.y || y > lr.y + lr.h) continue;
        bool sel = !strcmp(d->open_buf, d->files[i]);
        if (ui_list_row(u, 5000 + i, r, sel, false)) {
            if (sel || u->dblclick) { d->opening = false; ui_sheet_end(u); surface_pop_clip(s, pc); open_path_from(d, d->files[i]); return; }
            snprintf(d->open_buf, sizeof d->open_buf, "%s", d->files[i]);
        }
        icon_document(s, r.x + 14, r.y + 3, 20, vfs_ext(d->files[i]));
        text_draw_ellipsis(s, font_get(FONT_REGULAR), 13, r.x + 40, r.y + 17, r.w - 52, sel ? RGB(255, 255, 255) : T.text, base_name(d->files[i]));
    }
    if (!d->nfiles) ui_label_center(u, lr, "Nenhuma planilha encontrada", FONT_REGULAR, 13, T.text3);
    surface_pop_clip(s, pc);
    ui_scroll(u, UI_ID, lr, d->nfiles * 26 + 8, &d->open_scroll);
    bool go = ui_textfield(u, 5900, rect_make(p.x + 20, p.y + p.h - 82, p.w - 40, 28), d->open_buf, sizeof d->open_buf, "/Usuários/.../Documentos/tabela.csv");
    if (ui_button_style(u, UI_ID, rect_make(p.x + p.w - 20 - 100, p.y + p.h - 42, 100, 28), "Abrir", BTN_FILLED, d->open_buf[0] != 0, NULL)) go = true;
    bool cancel = ui_button_style(u, UI_ID, rect_make(p.x + p.w - 20 - 100 - 10 - 100, p.y + p.h - 42, 100, 28), "Cancelar", BTN_GRAY, true, NULL);
    if (u->key == KEY_ESC) { cancel = true; u->key_used = true; }
    ui_sheet_end(u);
    if (cancel) { d->opening = false; u->focus = 0; return; }
    if (go && d->open_buf[0]) {
        vnode_t *v = vfs_lookup(d->open_buf);
        if (!v || v->dir) { notify("Arquivo não encontrado", d->open_buf); return; }
        d->opening = false;
        u->focus = 0;
        char p2[256];
        snprintf(p2, sizeof p2, "%s", d->open_buf);
        open_path_from(d, p2);
    }
}

/* ------------------------------------------------------------ pintura */
static void draw_text_cell(surface_t *s, font_t *f, rect_t r, int align, u32 color, const char *t, int clip_w) {
    int tw = text_width(f, CELL_FS, t);
    int x = align == PLA_DIR ? r.x + r.w - 5 - tw : align == PLA_CENTRO ? r.x + (r.w - tw) / 2 : r.x + 5;
    rect_t pc = surface_push_clip(s, rect_make(r.x + 1, r.y, MAX(clip_w, r.w) - 2, r.h));
    text_draw(s, f, CELL_FS, x, r.y + 15, color, t);
    surface_pop_clip(s, pc);
}

static void paint(window_t *w, ui_t *u) {
    pdoc_t *d = w->data;
    if (!d) return;
    surface_t *s = u->s;
    pl_sheet_t *sh = d->sh;
    font_t *fr = font_get(FONT_REGULAR), *fb = font_get(FONT_BOLD), *fm = font_get(FONT_MEDIUM);
    bool focused = wm_focused() == w;
    doc_title(d);
    int gy = w->toolbar_h + FBAR_H;
    rect_t grid = rect_make(0, gy, u->cw, u->ch - gy - SBAR_H);
    rect_t cells = rect_make(HDR_W, gy + HDR_H, u->cw - HDR_W - SCR, grid.h - HDR_H - SCR);
    if (!d->opening && focused) keys(d, u, cells);   /* antes da geometria: pode crescer a grade */
    clamp_sel(d);
    layout_cols(d);
    if (!d->colx || d->colx_cap < sh->nc + 1) return;
    int total_w = d->colx[sh->nc], total_h = sh->nr * ROW_H;

    /* ---------------- mouse na grade */
    int mx = u->mx, my = u->my;
    bool in_grid = !d->opening && ui_hit(u, grid);
    int border = -1;
    if (in_grid && my >= gy && my < gy + HDR_H && mx >= HDR_W && d->drag == DR_NONE)
        for (int c = col_at(d, d->sx); c < sh->nc; c++) {
            int xr = HDR_W + d->colx[c + 1] - d->sx;
            if (xr > u->cw) break;
            if (mx >= xr - 4 && mx <= xr + 3) { border = c; break; }
        }
    if (border >= 0 || d->drag == DR_COLW) u->cursor = CURSOR_RESIZE_COL;
    rect_t vtrack = rect_make(u->cw - SCR, cells.y, SCR, cells.h), htrack = rect_make(HDR_W, cells.y + cells.h, cells.w, SCR);
    int vth = total_h > cells.h ? MAX(24, cells.h * cells.h / total_h) : cells.h;
    int hth = total_w > cells.w ? MAX(24, cells.w * cells.w / total_w) : cells.w;
    int maxsy = MAX(0, total_h - cells.h), maxsx = MAX(0, total_w - cells.w);
    int vty = vtrack.y + (maxsy ? (int)((long)(vtrack.h - vth) * d->sy / maxsy) : 0);
    int htx = htrack.x + (maxsx ? (int)((long)(htrack.w - hth) * d->sx / maxsx) : 0);
    int cr = CLAMP((my - cells.y + d->sy) / ROW_H, 0, sh->nr - 1);
    int cc = col_at(d, mx - HDR_W + d->sx);
    if (my < cells.y && d->sy == 0 && d->drag == DR_SEL) cr = 0;
    if (u->pressed && in_grid) {
        bool shift = input_mods() & MOD_SHIFT;
        if (border >= 0) {
            edit_commit(d);
            push_undo(d);
            d->drag = DR_COLW; d->drag_col = border; d->drag_x0 = mx; d->drag_w0 = sh->colw[border];
        } else if (rect_contains(vtrack, mx, my)) {
            d->drag = DR_VSCR; d->drag_off = (my >= vty && my < vty + vth) ? my - vty : vth / 2;
        } else if (rect_contains(htrack, mx, my)) {
            d->drag = DR_HSCR; d->drag_off = (mx >= htx && mx < htx + hth) ? mx - htx : hth / 2;
        } else if (my >= gy && my < gy + HDR_H) {
            edit_commit(d);
            if (mx < HDR_W) { d->ar = d->ac = 0; d->er = sh->nr - 1; d->ec = sh->nc - 1; }   /* canto: tudo */
            else {
                if (!shift) d->ac = cc;
                d->ar = 0; d->er = sh->nr - 1; d->ec = cc;
                d->drag = DR_COLS;
            }
        } else if (mx < HDR_W && my >= cells.y) {
            edit_commit(d);
            if (!shift) d->ar = cr;
            d->ac = 0; d->ec = sh->nc - 1; d->er = cr;
            d->drag = DR_ROWS;
        } else if (rect_contains(cells, mx, my)) {
            if (edit_wants_ref(d) && !(d->ar == cr && d->ac == cc && !d->ref_len)) {
                d->ref_r = cr; d->ref_c = cc;
                edit_set_ref(d, cr, cc, cr, cc);
                d->drag = DR_REF;
            } else {
                bool was_here = d->editing && d->ar == cr && d->ac == cc;
                if (!was_here) edit_commit(d);
                if (shift && !d->editing) { d->er = cr; d->ec = cc; }
                else if (!was_here) { d->ar = d->er = cr; d->ac = d->ec = cc; }
                d->drag = d->editing ? DR_NONE : DR_SEL;
                if (u->dblclick && !d->editing) { edit_begin(d, true, false); d->drag = DR_NONE; }
            }
        }
    }
    if (d->drag && u->down) {
        switch (d->drag) {
        case DR_COLW: sh->colw[d->drag_col] = CLAMP(d->drag_w0 + mx - d->drag_x0, 18, 1200); d->dirty = true; layout_cols(d); break;
        case DR_VSCR: if (maxsy) d->sy = CLAMP((int)((long)(my - d->drag_off - vtrack.y) * maxsy / MAX(1, vtrack.h - vth)), 0, maxsy); break;
        case DR_HSCR: if (maxsx) d->sx = CLAMP((int)((long)(mx - d->drag_off - htrack.x) * maxsx / MAX(1, htrack.w - hth)), 0, maxsx); break;
        case DR_SEL: case DR_REF: case DR_COLS: case DR_ROWS:
            /* passando da borda, a grade rola sozinha */
            if (my > cells.y + cells.h) d->sy += ROW_H;
            else if (my < cells.y && d->drag != DR_COLS) d->sy -= ROW_H;
            if (mx > cells.x + cells.w) d->sx += 30;
            else if (mx < cells.x && d->drag != DR_ROWS) d->sx -= 30;
            if (d->drag == DR_SEL) { d->er = cr; d->ec = cc; }
            else if (d->drag == DR_COLS) d->ec = cc;
            else if (d->drag == DR_ROWS) d->er = cr;
            else edit_set_ref(d, d->ref_r, d->ref_c, cr, cc);
            u->repaint = true;
            break;
        }
    }
    if (u->released || !u->down) {
        if (d->drag == DR_COLW && sh->colw[d->drag_col] == d->drag_w0 && d->nundo) snap_drop(d->undo, &d->nundo, d->nundo - 1);
        d->drag = DR_NONE;
    }
    /* roda do mouse */
    if (in_grid && (u->wheel || u->wheel_x)) {
        if (input_mods() & MOD_SHIFT) d->sx += u->wheel * 40;
        else d->sy += u->wheel * ROW_H * 2;
        d->sx += u->wheel_x * 30;
        u->wheel = u->wheel_x = 0;
    }
    if (d->want_visible) { scroll_into_view(d, cells, d->er, d->ec); d->want_visible = false; }
    total_w = d->colx[sh->nc]; total_h = sh->nr * ROW_H;
    maxsy = MAX(0, total_h - cells.h); maxsx = MAX(0, total_w - cells.w);
    d->sy = CLAMP(d->sy, 0, maxsy);
    d->sx = CLAMP(d->sx, 0, maxsx);

    /* ---------------- grade */
    u32 bg = T.content_bg;
    u32 gridc = T.dark ? RGB(56, 56, 60) : RGB(226, 226, 230);
    u32 hdrbg = T.dark ? RGB(42, 42, 46) : RGB(245, 245, 247);
    u32 hdrsel = WITH_ALPHA(T.accent, T.dark ? 70 : 46);
    int r0, c0, r1, c1;
    sel_rect(d, &r0, &c0, &r1, &c1);
    int fr0 = d->sy / ROW_H, fr1 = MIN(sh->nr - 1, (d->sy + cells.h) / ROW_H);
    int fc0 = col_at(d, d->sx), fc1 = col_at(d, d->sx + cells.w);
    gfx_fill(s, 0, gy, u->cw, grid.h, bg);
    rect_t pc = surface_push_clip(s, cells);
    /* passe 1: fundos e linhas */
    for (int r = fr0; r <= fr1; r++) {
        int y = cells.y + r * ROW_H - d->sy;
        for (int c = fc0; c <= fc1; c++) {
            int x = cells.x + d->colx[c] - d->sx, cw = sh->colw[c];
            pl_cell_t *cl = pl_get(sh, r, c);
            if (cl && cl->fill) gfx_fill(s, x, y, cw, ROW_H, cl->fill);
            gfx_vline(s, x + cw - 1, y, ROW_H, gridc);
        }
        gfx_hline(s, cells.x, y + ROW_H - 1, cells.w, gridc);
    }
    /* seleção (fundo) */
    {
        int sx0 = cells.x + d->colx[c0] - d->sx, sy0 = cells.y + r0 * ROW_H - d->sy;
        int sw = d->colx[c1 + 1] - d->colx[c0], shh = (r1 - r0 + 1) * ROW_H;
        if (r1 > r0 || c1 > c0) gfx_fill(s, sx0, sy0, sw, shh, WITH_ALPHA(T.accent, T.dark ? 60 : 34));
    }
    /* passe 2: textos */
    char t[512];
    for (int r = fr0; r <= fr1; r++) {
        int y = cells.y + r * ROW_H - d->sy;
        for (int c = fc0; c <= fc1; c++) {
            pl_cell_t *cl = pl_get(sh, r, c);
            if (!cl || !cl->src) continue;
            int nat = pl_display(sh, r, c, t, sizeof t);
            if (!t[0]) continue;
            for (char *q = t; *q; q++) if (*q == '\n' || *q == '\t') *q = ' ';
            int x = cells.x + d->colx[c] - d->sx, cw = sh->colw[c];
            int al = cl->align ? cl->align : nat;
            font_t *f = cl->bold ? fb : fr;
            u32 tc = cl->fill ? RGB(28, 28, 30) : T.text;
            if (cl->vt == PLV_ERR) tc = cl->fill ? RGB(170, 30, 30) : (T.dark ? RGB(255, 110, 100) : RGB(200, 40, 30));
            int clip_w = cw;
            int tw = text_width(f, CELL_FS, t);
            if (cl->vt == PLV_NUM && tw > cw - 8) { snprintf(t, sizeof t, "###"); al = PLA_CENTRO; }
            else if (al == PLA_ESQ && cl->vt == PLV_STR) {
                /* texto longo invade as vizinhas vazias à direita */
                for (int k = c + 1; tw > clip_w - 8 && k < sh->nc && x + clip_w < cells.x + cells.w; k++) {
                    pl_cell_t *nb = pl_get(sh, r, k);
                    if (nb && nb->src) break;
                    clip_w += sh->colw[k];
                }
            }
            draw_text_cell(s, f, rect_make(x, y, cw, ROW_H), al, tc, t, clip_w);
        }
    }
    /* contorno da seleção e da célula ativa */
    {
        int sx0 = cells.x + d->colx[c0] - d->sx, sy0 = cells.y + r0 * ROW_H - d->sy;
        int sw = d->colx[c1 + 1] - d->colx[c0], shh = (r1 - r0 + 1) * ROW_H;
        u32 ac = focused ? T.accent : RGB(150, 150, 155);
        gfx_round_rect_stroke(s, sx0 - 1.5f, sy0 - 1.5f, sw + 2, shh + 2, 1.5f, 2, ac);
        int ax = cells.x + d->colx[d->ac] - d->sx, ay = cells.y + d->ar * ROW_H - d->sy;
        if (r1 > r0 || c1 > c0) gfx_rect(s, ax, ay, sh->colw[d->ac] - 1, ROW_H - 1, ac);
        /* alça de preencher no canto */
        gfx_fill(s, sx0 + sw - 4, sy0 + shh - 4, 6, 6, bg);
        gfx_fill(s, sx0 + sw - 3, sy0 + shh - 3, 4, 4, ac);
    }
    /* referência que está sendo inserida numa fórmula */
    if (d->editing && d->ref_len && d->drag == DR_REF) {
        int a0 = MIN(d->ref_r, cr), a1 = MAX(d->ref_r, cr), b0 = MIN(d->ref_c, cc), b1 = MAX(d->ref_c, cc);
        int x0 = cells.x + d->colx[b0] - d->sx, y0 = cells.y + a0 * ROW_H - d->sy;
        gfx_rect(s, x0, y0, d->colx[b1 + 1] - d->colx[b0], (a1 - a0 + 1) * ROW_H, RGB(255, 149, 0));
    }
    /* caixa de edição sobre a célula */
    if (d->editing && !d->in_bar) {
        int ax = cells.x + d->colx[d->ac] - d->sx, ay = cells.y + d->ar * ROW_H - d->sy;
        pl_cell_t *cl = pl_get(sh, d->ar, d->ac);
        font_t *f = cl && cl->bold ? fb : fr;
        int tw = text_width(f, CELL_FS, d->eb);
        int bw = MAX(sh->colw[d->ac], MIN(tw + 14, cells.x + cells.w - ax));
        gfx_fill(s, ax, ay, bw, ROW_H, T.dark ? RGB(30, 30, 33) : RGB(255, 255, 255));
        gfx_round_rect_stroke(s, ax - 1.5f, ay - 1.5f, bw + 2, ROW_H + 2, 1.5f, 2, T.accent);
        int cx = text_width_n(f, CELL_FS, d->eb, d->ecaret);
        int off = MAX(0, cx - (bw - 10));
        rect_t ec = surface_push_clip(s, rect_make(ax + 1, ay, bw - 2, ROW_H));
        text_draw(s, f, CELL_FS, ax + 5 - off, ay + 15, T.text, d->eb);
        if (focused && ((u->now - u->caret_blink) / 530) % 2 == 0) gfx_fill(s, ax + 5 + cx - off, ay + 3, 1, ROW_H - 6, T.text);
        surface_pop_clip(s, ec);
    }
    surface_pop_clip(s, pc);

    /* cabeçalhos */
    gfx_fill(s, 0, gy, u->cw, HDR_H, hdrbg);
    gfx_fill(s, 0, cells.y, HDR_W, cells.h + SCR, hdrbg);
    rect_t hc = surface_push_clip(s, rect_make(HDR_W, gy, cells.w, HDR_H));
    for (int c = fc0; c <= fc1; c++) {
        int x = cells.x + d->colx[c] - d->sx, cw = sh->colw[c];
        if (c >= c0 && c <= c1) gfx_fill(s, x, gy, cw, HDR_H, hdrsel);
        char nm[8];
        pl_col_name(c, nm);
        text_draw_center(s, c >= c0 && c <= c1 ? fm : fr, 11.5f, rect_make(x, gy, cw, HDR_H), c >= c0 && c <= c1 ? T.text : T.text2, nm);
        gfx_vline(s, x + cw - 1, gy + 4, HDR_H - 8, gridc);
    }
    surface_pop_clip(s, hc);
    hc = surface_push_clip(s, rect_make(0, cells.y, HDR_W, cells.h));
    for (int r = fr0; r <= fr1; r++) {
        int y = cells.y + r * ROW_H - d->sy;
        bool sl = r >= r0 && r <= r1;
        if (sl) gfx_fill(s, 0, y, HDR_W, ROW_H, hdrsel);
        char nm[12];
        snprintf(nm, sizeof nm, "%d", r + 1);
        text_draw_center(s, sl ? fm : fr, 11.5f, rect_make(0, y, HDR_W - 2, ROW_H), sl ? T.text : T.text2, nm);
        gfx_hline(s, 4, y + ROW_H - 1, HDR_W - 8, gridc);
    }
    surface_pop_clip(s, hc);
    gfx_hline(s, 0, gy + HDR_H - 1, u->cw, T.separator);
    gfx_vline(s, HDR_W - 1, gy, grid.h - SCR, T.separator);
    gfx_fill(s, 0, gy, HDR_W - 1, HDR_H - 1, hdrbg);
    gfx_polygon(s, (float[]){HDR_W - 6.0f, gy + 6.0f, HDR_W - 6.0f, gy + HDR_H - 6.0f, HDR_W - 16.0f, gy + HDR_H - 6.0f}, 3, T.text3);

    /* barras de rolagem */
    gfx_fill(s, vtrack.x, vtrack.y, vtrack.w, vtrack.h + SCR, hdrbg);
    gfx_fill(s, htrack.x, htrack.y, htrack.w, htrack.h, hdrbg);
    vty = vtrack.y + (maxsy ? (int)((long)(vtrack.h - vth) * d->sy / maxsy) : 0);
    htx = htrack.x + (maxsx ? (int)((long)(htrack.w - hth) * d->sx / maxsx) : 0);
    if (maxsy) gfx_round_rect(s, vtrack.x + 2, vty + 1, SCR - 4, vth - 2, (SCR - 4) / 2.0f, T.scroll_thumb);
    if (maxsx) gfx_round_rect(s, htx + 1, htrack.y + 2, hth - 2, SCR - 4, (SCR - 4) / 2.0f, T.scroll_thumb);

    /* ---------------- barra de fórmula */
    rect_t fb_r = rect_make(0, w->toolbar_h, u->cw, FBAR_H);
    gfx_fill(s, fb_r.x, fb_r.y, fb_r.w, fb_r.h, T.window_bg);
    gfx_hline(s, 0, fb_r.y + fb_r.h - 1, u->cw, T.separator);
    {
        char nm[48], b[16];
        pl_cell_name(r0, c0, nm, sizeof nm);
        if (r1 > r0 || c1 > c0) { pl_cell_name(r1, c1, b, sizeof b); strcat(nm, ":"); strcat(nm, b); }
        rect_t nb = rect_make(10, fb_r.y + 5, 92, FBAR_H - 10);
        gfx_round_rect(s, nb.x, nb.y, nb.w, nb.h, 6, T.field_bg);
        gfx_round_rect_stroke(s, nb.x, nb.y, nb.w, nb.h, 6, 1, T.field_border);
        text_draw_center(s, fm, 12, nb, T.text, nm);
        text_draw(s, fm, 13, nb.x + nb.w + 12, fb_r.y + 22, T.text3, "fx");
        rect_t tf = rect_make(nb.x + nb.w + 34, fb_r.y + 5, u->cw - (nb.x + nb.w + 34) - 10, FBAR_H - 10);
        bool bar_edit = d->editing && d->in_bar;
        gfx_round_rect(s, tf.x, tf.y, tf.w, tf.h, 6, T.field_bg);
        gfx_round_rect_stroke(s, tf.x, tf.y, tf.w, tf.h, 6, bar_edit ? 2 : 1, bar_edit ? T.accent : T.field_border);
        pl_cell_t *cl = pl_get(sh, d->ar, d->ac);
        const char *txt = d->editing ? d->eb : cl && cl->src ? cl->src : "";
        char one[2048];
        snprintf(one, sizeof one, "%s", txt);
        for (char *q = one; *q; q++) if (*q == '\n' || *q == '\t') *q = ' ';
        int cx = text_width_n(fr, 13, one, d->editing ? d->ecaret : 0);
        int off = bar_edit ? MAX(0, cx - (tf.w - 20)) : 0;
        rect_t tc = surface_push_clip(s, rect_inset(tf, 2));
        text_draw(s, fr, 13, tf.x + 8 - off, tf.y + 17, T.text, one);
        if (bar_edit && focused && ((u->now - u->caret_blink) / 530) % 2 == 0) gfx_fill(s, tf.x + 8 + cx - off, tf.y + 5, 1, tf.h - 10, T.text);
        surface_pop_clip(s, tc);
        if (ui_hit(u, tf) && !d->opening) {
            u->cursor = CURSOR_IBEAM;
            if (u->pressed) {
                if (!d->editing) edit_begin(d, true, true);
                d->in_bar = true;
                d->ecaret = text_index_at(fr, 13, d->eb, u->mx - tf.x - 8 + off);
                d->ref_len = 0;
                u->caret_blink = u->now;
            }
        }
    }

    /* ---------------- barra inferior: soma, média e contagem da seleção */
    {
        rect_t sb = rect_make(0, u->ch - SBAR_H, u->cw, SBAR_H);
        gfx_fill(s, sb.x, sb.y, sb.w, sb.h, T.window_bg);
        gfx_hline(s, 0, sb.y, u->cw, T.separator);
        double sum = 0, mn = 0, mxv = 0;
        int nn = 0, na = 0;
        for (int r = r0; r <= r1; r++)
            for (int c = c0; c <= c1; c++) {
                pl_cell_t *cl = pl_get(sh, r, c);
                if (!cl || !cl->src) continue;
                na++;
                if (cl->vt != PLV_NUM) continue;
                if (!nn || cl->num < mn) mn = cl->num;
                if (!nn || cl->num > mxv) mxv = cl->num;
                sum += cl->num;
                nn++;
            }
        char line[256], a[48], b[48], c3[48], d4[48];
        pl_cell_t *cl = pl_get(sh, d->ar, d->ac);
        int fmt = cl && cl->vt == PLV_NUM && cl->fmt != PLF_DATA && cl->fmt != PLF_DATAHORA ? cl->fmt : PLF_AUTO;
        if (nn) {
            pl_fmt_value(sum, fmt, a, sizeof a);
            pl_fmt_value(sum / nn, fmt, b, sizeof b);
            pl_fmt_value(mn, fmt, c3, sizeof c3);
            pl_fmt_value(mxv, fmt, d4, sizeof d4);
            snprintf(line, sizeof line, "Soma: %s     Média: %s     Mín.: %s     Máx.: %s     Contagem: %d", a, b, c3, d4, na);
        } else if (na) snprintf(line, sizeof line, "Contagem: %d", na);
        else line[0] = 0;
        if (line[0]) text_draw(s, fr, 12, 12, sb.y + 17, T.text2, line);
        char dim[48];
        snprintf(dim, sizeof dim, "%d × %d", sh->nr, sh->nc);
        text_draw(s, fr, 11, u->cw - 12 - text_width(fr, 11, dim), sb.y + 17, T.text3, dim);
    }

    /* ---------------- barra de ferramentas (depois da grade: os popovers ficam por cima) */
    if (!d->opening) toolbar(d, u);
    else {
        int tw = u->cw - 200;
        ui_title(u, 96, 0, 36, tw, d->name, d->dirty ? "Editado" : NULL);
    }
    if (d->opening) open_sheet(d, u);
    if (d->editing || d->drag) u->repaint = true;
}

/* ------------------------------------------------------------ janelas */
static void on_close(window_t *w) {
    pdoc_t *d = w->data;
    if (!d) return;
    edit_commit(d);
    int mr, mc;
    pl_extent(d->sh, &mr, &mc);
    if (d->dirty && (mr >= 0 || d->path[0])) {
        if (!d->path[0]) {
            /* sem nome: guarda em Documentos para não perder (como o Editor de Texto) */
            snprintf(d->path, sizeof d->path, "%s/Sem título.planilha", home_sub("/Documentos"));
            for (int k = 2; vfs_lookup(d->path) && k < 1000; k++)
                snprintf(d->path, sizeof d->path, "%s/Sem título %d.planilha", home_sub("/Documentos"), k);
        }
        write_doc(d);
    }
    for (int i = 0; i < MAXDOCS; i++) if (docs[i] == d) docs[i] = NULL;
    undo_clear(d);
    pl_free(d->sh);
    if (d->colx) kfree(d->colx);
    if (d->files) kfree(d->files);
    kfree(d);
    w->data = NULL;
}

static pdoc_t *doc_new(const char *path) {
    int slot = -1;
    for (int i = 0; i < MAXDOCS; i++) if (!docs[i]) { slot = i; break; }
    if (slot < 0) { notify("Planilha", "Há janelas demais abertas."); return NULL; }
    pdoc_t *d = kcalloc(1, sizeof(pdoc_t));
    if (!d) return NULL;
    d->sh = pl_new(PL_ROWS, PL_COLS);
    if (!d->sh) { kfree(d); return NULL; }
    d->sh->now = now_serial;
    if (path && !load_into(d, path)) {
        notify("Não foi possível abrir a planilha", path);
        pl_free(d->sh);
        kfree(d);
        return NULL;
    }
    if (!path) {
        untitled_seq++;
        if (untitled_seq == 1) snprintf(d->name, sizeof d->name, "Sem título");
        else snprintf(d->name, sizeof d->name, "Sem título %d", untitled_seq);
    }
    int off = (slot % 6) * 26;
    window_t *w = wm_create(&app_planilha, d->name, 120 + off, 80 + off, 980, 640, WIN_RESIZABLE);
    if (!w) { pl_free(d->sh); kfree(d); return NULL; }
    d->w = w;
    w->data = d;
    w->paint = paint;
    w->on_close = on_close;
    w->toolbar_h = TOOLBAR_H;
    w->title_x = -1;
    w->min_w = 760;
    w->min_h = 360;
    w->bg = T.content_bg;
    docs[slot] = d;
    doc_title(d);
    return d;
}

void planilha_open_file(const char *path) {
    app_planilha.running = true;
    if (!path || !path[0]) { doc_new(NULL); return; }
    for (int i = 0; i < MAXDOCS; i++)
        if (docs[i] && !strcmp(docs[i]->path, path)) { wm_focus(docs[i]->w); return; }
    /* a janela vazia que abriu sozinha com o app recebe o arquivo */
    for (int i = 0; i < MAXDOCS; i++) {
        pdoc_t *d = docs[i];
        if (!d || d->path[0] || d->dirty) continue;
        int mr, mc;
        pl_extent(d->sh, &mr, &mc);
        if (mr < 0) { if (load_into(d, path)) wm_focus(d->w); else notify("Não foi possível abrir a planilha", path); return; }
    }
    doc_new(path);
}

static void launch(app_t *a) { doc_new(NULL); }

/* ------------------------------------------------------------ menus */
enum {
    M_NEW = 1, M_OPEN, M_SAVE, M_SAVEAS, M_CSV, M_CLOSE,
    M_UNDO = 10, M_REDO, M_CUT, M_COPY, M_PASTE, M_CLEAR, M_ALL, M_FILLD, M_FILLR,
    M_FMT0 = 30, /* + PLF_* */
    M_BOLD = 40, M_AL0 = 41, /* + PLA_* */
    M_FILL0 = 50, /* + índice em fill_colors */
    M_ROW_UP = 60, M_ROW_DN, M_ROW_DEL, M_COL_L, M_COL_R, M_COL_DEL, M_SORT_A, M_SORT_D,
};
static menu_item_t m_file[] = {
    {"Nova Planilha", "⌘N", M_NEW}, {"Abrir…", "⌘O", M_OPEN}, {NULL},
    {"Salvar", "⌘S", M_SAVE}, {"Salvar Como…", "⇧⌘S", M_SAVEAS}, {"Exportar como CSV…", NULL, M_CSV}, {NULL},
    {"Fechar", "⌘W", M_CLOSE},
};
static menu_item_t m_edit[] = {
    {"Desfazer", "⌘Z", M_UNDO}, {"Refazer", "⇧⌘Z", M_REDO}, {NULL},
    {"Recortar", "⌘X", M_CUT}, {"Copiar", "⌘C", M_COPY}, {"Colar", "⌘V", M_PASTE}, {"Apagar", NULL, M_CLEAR},
    {"Selecionar Tudo", "⌘A", M_ALL}, {NULL},
    {"Preencher para Baixo", "⌘D", M_FILLD}, {"Preencher à Direita", "⌘R", M_FILLR},
};
static menu_item_t m_fmt[] = {
    {"Automático", NULL, M_FMT0 + PLF_AUTO}, {"Número (2 casas)", NULL, M_FMT0 + PLF_NUM}, {"Moeda (R$)", NULL, M_FMT0 + PLF_MOEDA},
    {"Porcentagem", NULL, M_FMT0 + PLF_PCT}, {"Data (dd/mm/aaaa)", NULL, M_FMT0 + PLF_DATA}, {NULL},
    {"Negrito", "⌘B", M_BOLD}, {NULL},
    {"Alinhar à Esquerda", NULL, M_AL0 + PLA_ESQ}, {"Centralizar", NULL, M_AL0 + PLA_CENTRO}, {"Alinhar à Direita", NULL, M_AL0 + PLA_DIR},
    {"Alinhamento Automático", NULL, M_AL0 + PLA_AUTO}, {NULL},
    {"Sem Preenchimento", NULL, M_FILL0}, {"Preenchimento Amarelo", NULL, M_FILL0 + 1}, {"Preenchimento Verde", NULL, M_FILL0 + 2},
    {"Preenchimento Azul", NULL, M_FILL0 + 3}, {"Preenchimento Rosa", NULL, M_FILL0 + 4}, {"Preenchimento Laranja", NULL, M_FILL0 + 5},
    {"Preenchimento Cinza", NULL, M_FILL0 + 6},
};
static menu_item_t m_table[] = {
    {"Inserir Linha Acima", NULL, M_ROW_UP}, {"Inserir Linha Abaixo", NULL, M_ROW_DN}, {"Apagar Linhas", NULL, M_ROW_DEL}, {NULL},
    {"Inserir Coluna à Esquerda", NULL, M_COL_L}, {"Inserir Coluna à Direita", NULL, M_COL_R}, {"Apagar Colunas", NULL, M_COL_DEL}, {NULL},
    {"Ordenar em Ordem Crescente", NULL, M_SORT_A}, {"Ordenar em Ordem Decrescente", NULL, M_SORT_D},
};
static menu_t menus[] = {
    {"Arquivo", m_file, ARRAY_LEN(m_file)}, {"Editar", m_edit, ARRAY_LEN(m_edit)},
    {"Formatar", m_fmt, ARRAY_LEN(m_fmt)}, {"Tabela", m_table, ARRAY_LEN(m_table)},
};

static void on_menu(app_t *a, int act) {
    window_t *w = wm_focused();
    pdoc_t *d = w && w->app == &app_planilha ? w->data : NULL;
    if (act == M_NEW) { doc_new(NULL); return; }
    if (!d) { if (act == M_OPEN) { d = doc_new(NULL); if (!d) return; } else return; }
    if (d->opening && act != M_OPEN) return;
    /* com a célula em edição, copiar/colar/desfazer agem no texto */
    if (d->editing) {
        if (act == M_PASTE) {
            const char *t = clipboard_get();
            char one[512];
            int k = 0;
            for (; t && *t && k < (int)sizeof one - 1; t++) one[k++] = (*t == '\n' || *t == '\r' || *t == '\t') ? ' ' : *t;
            while (k && one[k - 1] == ' ') k--;
            edit_insert(d, one, k);
            wm_invalidate(w);
            return;
        }
        if (act == M_COPY || act == M_CUT) { clipboard_set(d->eb, d->elen); if (act == M_CUT) { d->elen = d->ecaret = 0; d->eb[0] = 0; } wm_invalidate(w); return; }
        if (act == M_UNDO) { d->editing = false; wm_invalidate(w); return; }
        if (act == M_ALL) { d->ecaret = d->elen; return; }
        edit_commit(d);
    }
    switch (act) {
    case M_OPEN: d->opening = true; d->open_buf[0] = 0; d->open_scroll = 0; scan_files(d); w->ui.focus = 5900; break;
    case M_SAVE: save(d); break;
    case M_SAVEAS: save_as(d, false); break;
    case M_CSV: save_as(d, true); break;
    case M_CLOSE: wm_close(w); return;
    case M_UNDO: undo_step(d, true); break;
    case M_REDO: undo_step(d, false); break;
    case M_CUT: do_copy(d, true); break;
    case M_COPY: do_copy(d, false); break;
    case M_PASTE: do_paste(d); break;
    case M_CLEAR: clear_range(d, false); break;
    case M_ALL: d->ar = d->ac = 0; d->er = d->sh->nr - 1; d->ec = d->sh->nc - 1; break;
    case M_FILLD: do_fill(d, false); break;
    case M_FILLR: do_fill(d, true); break;
    case M_BOLD: { pl_cell_t *cl = pl_get(d->sh, d->ar, d->ac); apply(d, AP_BOLD, !(cl && cl->bold)); break; }
    case M_ROW_UP: do_rows(d, 0); break;
    case M_ROW_DN: do_rows(d, 1); break;
    case M_ROW_DEL: do_rows(d, 2); break;
    case M_COL_L: do_cols(d, 0); break;
    case M_COL_R: do_cols(d, 1); break;
    case M_COL_DEL: do_cols(d, 2); break;
    case M_SORT_A: do_sort(d, false); break;
    case M_SORT_D: do_sort(d, true); break;
    default:
        if (act >= M_FMT0 && act <= M_FMT0 + PLF_DATA) apply(d, AP_FMT, (unsigned)(act - M_FMT0));
        else if (act >= M_AL0 && act <= M_AL0 + PLA_DIR) apply(d, AP_ALIGN, (unsigned)(act - M_AL0));
        else if (act >= M_FILL0 && act < M_FILL0 + (int)ARRAY_LEN(fill_colors)) apply(d, AP_FILL, fill_colors[act - M_FILL0]);
        break;
    }
    if (d->w) wm_invalidate(d->w);
}

app_t app_planilha = {.name = "Planilha", .exec = "planilha", .draw_icon = icon, .launch = launch, .on_menu = on_menu,
                      .menus = menus, .nmenus = ARRAY_LEN(menus)};
