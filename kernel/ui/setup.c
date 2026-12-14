/*
 * mOS — Assistente de Configuração e Instalação (tela cheia, antes do login).
 *
 *   Mídia (live/pendrive):  Boas-vindas ("olá") → Idioma → País ou região (fuso) → Teclado → Modo → { Live | Live com persistência (consentimento) | Instalar } → Usuário → Boas-vindas
 *   Instalar:               Destino → Layout (disco inteiro x particionar / tamanho no espaço livre) → Formatar antes? → Revisão
 *                           → Instalação → Concluída (reinicia sozinha em 15 s)
 *   Primeiro boot instalado: Usuário → Boas-vindas (o idioma/teclado gravados pelo instalador já valem; sem eles, Idioma →
 *                           Teclado antes)      (a conta é criada AQUI, sem o pendrive)
 *   App "Instalar mOS" (já no live): Destino → Layout → Formatar → Revisão → Instalação
 *
 * Regras que esta tela garante: nada é gravado em disco antes da confirmação digitada exata (instalação) ou do
 * consentimento explícito (persistência no pendrive); idioma e teclado valem antes de qualquer senha ser digitada;
 * a senha só é guardada como hash PBKDF2 (lib/account.c) e a tela NÃO promete criptografia nem permissões de arquivo.
 * Tudo funciona só com o teclado (Tab/Shift+Tab, setas, Espaço, Enter, Esc) e também com o mouse.
 */
#include "ui.h"
#include "apps.h"
#include "account.h"
#include "install.h"
#include "origin.h"
#include "sysstate.h"
#include "i18n.h"
#include "crypto.h"
#include "senhas.h"

enum { FL_MEDIUM, FL_FIRSTBOOT, FL_INSTALLER };
enum { SC_LANG, SC_KBD, SC_MODE, SC_PERSIST, SC_USER, SC_WELCOME, SC_TARGET, SC_LAYOUT, SC_FORMAT, SC_REVIEW, SC_RUN, SC_DONE, SC_FAIL,
       SC_HELLO, SC_REGION };
enum { M_LIVE, M_PERSIST, M_INSTALL };
enum { K_BTN, K_ROW, K_FIELD, K_PW, K_CHECK, K_LROW };
enum { ID_BACK = 1, ID_NEXT, ID_EXTRA, ID_CHECK, ID_FNAME, ID_FUSER, ID_FPW1, ID_FPW2, ID_FTYPED, ID_FKBD, ID_MINUS, ID_PLUS, ID_AV = 60, ID_ROW = 100 };
#define DONE_AUTO_MS 15000        /* tela "concluída" da mídia: reinicia sozinha depois disto */

typedef struct { int kind, id; rect_t r; bool en; } ctrl_t;

static bool active;
static int flow, step;
static int sel_lang, sel_kbd, sel_mode;
static char f_name[64], f_user[32], f_pw1[64], f_pw2[64], f_typed[40], f_kbd[64];
static char msg[200];
static bool consent_check, creating, session_ready;
static u64 blink0, last_repaint;
static surface_t *bg;
static ctrl_t ctrls[64];
static int nctrl, focus_id;
static int mx, my;
static int created_mode;          /* modo que levou ao usuário: M_LIVE ou M_PERSIST (para o texto de boas-vindas) */
static int hello_next;            /* tela depois do "olá": Idioma, ou Usuário no 1º boot com o idioma já gravado */
static int sel_av;                /* foto (cor) escolhida para a conta */
static surface_t *bg_sharp;       /* papel de parede nítido do "olá" */
static u64 hello_t0, run_t0;
static int tile_scroll;
static bool user_edited;          /* o nome da conta foi digitado à mão (deixa de seguir o nome completo) */
extern int g_tz_offset_min;

/* fotos da conta: a mesma paleta da tela de início de sessão (ui/login.c), escolhida aqui e gravada com a conta */
static const u32 photo_cols[ACCOUNT_PHOTOS] = {RGB(90, 120, 230), RGB(230, 110, 80), RGB(70, 170, 120), RGB(170, 90, 200), RGB(240, 170, 40), RGB(60, 160, 200)};
static void account_photo_draw(surface_t *s, float cx, float cy, float r, int ci, const char *name) {
    u32 c = photo_cols[(unsigned)ci % ACCOUNT_PHOTOS];
    gfx_circle(s, cx, cy + 2, r, RGBA(0, 0, 0, 50));
    gfx_round_rect_grad(s, cx - r, cy - r, 2 * r, 2 * r, r, color_lighten(c, 40), c);
    char ini[8] = {0};
    int k = 0;
    const char *p = name ? name : "";
    while (*p == ' ') p++;
    if (*p) {
        ini[k++] = (char)toupper((u8)*p);
        for (; *p && k < 2; p++) if (*p == ' ' && p[1] && p[1] != ' ') ini[k++] = (char)toupper((u8)p[1]);
    }
    if (k && (u8)ini[0] < 0x80 && (k < 2 || (u8)ini[1] < 0x80))
        text_draw_center(s, font_get(FONT_SEMIBOLD), r * 0.8f, rect_make((int)(cx - r), (int)(cy - r), (int)(2 * r), (int)(2 * r)), RGB(255, 255, 255), ini);
    else {   /* sem nome (ou inicial acentuada): silhueta */
        gfx_circle(s, cx, cy - r * 0.18f, r * 0.30f, RGBA(255, 255, 255, 230));
        gfx_round_rect(s, cx - r * 0.52f, cy + r * 0.22f, r * 1.04f, r * 0.62f, r * 0.30f, RGBA(255, 255, 255, 230));
    }
}

/* ---- seleção de destino (instalação) */
typedef struct { int disk, part; /* part 0 = disco inteiro, -1 = espaço livre */ bool ok; int ir; gap_t gap; char t[110], s[170]; } trow_t;
static trow_t rows[64];
static int nrows, sel_row = -1, scroll;
static ptable_t *tabs[16];
static u8 sel_snap[32];
static int sel_mode_inst;
/* ---- 1º o DISCO (um item por disco físico), 2º o que fazer nele (opções daquele disco) */
static int drow[16], ndrow, sel_disk = -1; static bool dany[16];           /* índices em rows[] das linhas de disco (part == 0) */
enum { OP_WHOLE, OP_SPLIT, OP_GAP, OP_PART };
typedef struct { int kind, row; bool ok; char t[110], s[170]; } opt_t;
static opt_t opts[8];
static int nopt, sel_opt = -1;
/* ---- layout (disco inteiro x particionar; tamanho) e formatação */
static bool lay_split, zero_sel;
static u64 size_sel, size_min, size_max, size_step;
static u64 done_at;               /* quando a tela "concluída" apareceu (reinício automático) */
static bool done_hold;            /* o usuário pediu para ficar */

bool setup_active(void) { return active; }
bool setup_session_ready(void) { return session_ready; }

static int SW_(void) { return display_rect(0).w; }
static int SH_(void) { return display_rect(0).h; }

/* ------------------------------------------------------------------ utilidades */
static const char *lang_code(void) { return g_lang == LANG_EN ? "en" : "pt"; }
static const char *kbd_code(void) { return g_kbd_layout == 1 ? "us" : "abnt2"; }

static void fmt_size(u64 b, char *o, usize n) {
    if (b >= (1ull << 30)) snprintf(o, n, "%llu,%llu GB", b >> 30, ((b % (1ull << 30)) * 10) >> 30);
    else snprintf(o, n, "%llu MB", b >> 20);
}

static void free_tabs(void) {
    for (int i = 0; i < 16; i++) { kfree(tabs[i]); tabs[i] = NULL; }
}

/* ------------------------------------------------------------------ lista de destinos */
static void target_scan(void) {
    free_tabs();
    nrows = 0; sel_row = -1; scroll = 0;
    for (int d = 0; d < storage_disk_count() && d < 16 && nrows < 60; d++) {
        blkdev_t *bd = storage_disk(d);
        ptable_t *t = kmalloc(sizeof *t);
        bool scanned = t && partscan(bd, t);
        tabs[d] = scanned ? t : (kfree(t), NULL);
        char sz[32], kind[24];
        fmt_size(bd->size, sz, sizeof sz);
        const char *kn = !scanned ? "?" : t->kind == PT_GPT ? "GPT" : t->kind == PT_MBR ? "MBR" : t->kind == PT_BAD ? tr(S_TBL_BAD) : tr(S_TBL_NONE);
        snprintf(kind, sizeof kind, "%s", kn);
        trow_t *r = &rows[nrows++];
        memset(r, 0, sizeof *r);
        r->disk = d; r->part = 0;
        int ir = scanned ? install_check_disk(d, t) : IR_NO_TABLE;
        r->ok = ir == IR_OK; r->ir = ir;
        snprintf(r->t, sizeof r->t, "%s", storage_disk_desc(d));
        snprintf(r->s, sizeof r->s, "%s · %s · %s%s%s", storage_disk_name(d), sz, kind,
                 r->ok ? " · " : " — ", r->ok ? tr(S_ROW_WHOLE) : tr(install_reason_str(ir)));
        if (!scanned) continue;
        for (int i = 0; i < t->n && nrows < 62; i++) {
            const part_t *p = &t->p[i];
            trow_t *q = &rows[nrows++];
            memset(q, 0, sizeof *q);
            q->disk = d; q->part = p->number;
            int pr = install_check_part(d, t, i);
            q->ok = pr == IR_OK; q->ir = pr;
            char ps[32];
            fmt_size((p->last - p->first + 1) * 512, ps, sizeof ps);
            snprintf(q->t, sizeof q->t, "   %s %d — %s", tr(S_PARTITION), p->number, part_type_name(p));
            snprintf(q->s, sizeof q->s, "      %s · %s%s%s", ps, part_fs_name(p->fs),
                     q->ok ? " · " : " — ", q->ok ? tr(S_ROW_PART) : tr(install_reason_str(pr)));
        }
        /* espaços livres (GPT) de 64 MB ou mais: "particionar" sem apagar o que já existe */
        gap_t gs[8];
        int ng = part_free_gaps(t, gs, 8, (64ull << 20) / 512);
        for (int i = 0; i < ng && nrows < 63; i++) {
            trow_t *q = &rows[nrows++];
            memset(q, 0, sizeof *q);
            q->disk = d; q->part = -1; q->gap = gs[i];
            int gr = install_check_gap(d, t, &gs[i]);
            q->ok = gr == IR_OK; q->ir = gr;
            char ps[32];
            fmt_size((gs[i].last - gs[i].first + 1) * 512, ps, sizeof ps);
            snprintf(q->t, sizeof q->t, "   %s — %s", tr(S_ROW_GAP), ps);
            snprintf(q->s, sizeof q->s, "      %s%s", q->ok ? "" : "— ", q->ok ? tr(S_ROW_GAP_OK) : tr(install_reason_str(gr)));
        }
    }
    /* seletor de disco: um item por disco, com um resumo; o disco é elegível se ALGUMA opção nele for */
    ndrow = 0; sel_disk = -1;
    for (int i = 0; i < nrows && ndrow < 16; i++) {
        if (rows[i].part != 0) continue;
        int d = rows[i].disk, nparts = 0, firstbad = rows[i].ok ? -1 : rows[i].ir;
        u64 freeb = 0;
        bool any = rows[i].ok;
        for (int j = i + 1; j < nrows && rows[j].disk == d; j++) {
            if (rows[j].part > 0) nparts++;
            else freeb += (rows[j].gap.last - rows[j].gap.first + 1) * 512;
            if (rows[j].ok) any = true;
        }
        ptable_t *t = tabs[d];
        char sz[32], fr[32];
        fmt_size(storage_disk(d)->size, sz, sizeof sz);
        fmt_size(freeb, fr, sizeof fr);
        const char *kn = !t ? "?" : t->kind == PT_GPT ? "GPT" : t->kind == PT_MBR ? "MBR" : t->kind == PT_BAD ? tr(S_TBL_BAD) : tr(S_TBL_NONE);
        int o = snprintf(rows[i].s, sizeof rows[i].s, "%s · %s · %s", storage_disk_name(d), sz, kn);
        if (nparts) o += snprintf(rows[i].s + o, sizeof rows[i].s - o, " · %d %s", nparts, nparts == 1 ? tr(S_DISK_PART1) : tr(S_DISK_PARTN));
        if (freeb) o += snprintf(rows[i].s + o, sizeof rows[i].s - o, " · %s %s", fr, tr(S_DISK_FREE));
        if (!any) snprintf(rows[i].s + o, sizeof rows[i].s - o, " — %s", tr(install_reason_str(firstbad >= 0 ? firstbad : IR_NOT_DEDICATED)));
        dany[ndrow] = any;
        drow[ndrow++] = i;
        if (any && sel_disk < 0) sel_disk = ndrow - 1;
    }
}

static bool disk_eligible(int k) { return k >= 0 && k < ndrow && dany[k]; }

static u64 disk_usable(int disk);
/* opções do disco escolhido: inteiro, particionar, cada espaço livre, cada partição existente */
static void opts_build(void) {
    nopt = 0; sel_opt = -1;
    if (sel_disk < 0) return;
    int i = drow[sel_disk], d = rows[i].disk;
    u64 need = install_min_bytes();
    char sz[32];
    fmt_size(storage_disk(d)->size, sz, sizeof sz);
    opt_t *o = &opts[nopt++];
    o->kind = OP_WHOLE; o->row = i; o->ok = rows[i].ok;
    snprintf(o->t, sizeof o->t, "%s (%s)", tr(S_LAYOUT_WHOLE), sz);
    snprintf(o->s, sizeof o->s, "%s", o->ok ? tr(S_LAYOUT_WHOLE_SUB) : tr(install_reason_str(rows[i].ir)));
    o = &opts[nopt++];
    o->kind = OP_SPLIT; o->row = i;
    bool fits = disk_usable(d) >= need + INSTALL_DATA_MIN;
    o->ok = rows[i].ok && fits;
    snprintf(o->t, sizeof o->t, "%s", tr(S_LAYOUT_SPLIT));
    snprintf(o->s, sizeof o->s, "%s", o->ok ? tr(S_LAYOUT_SPLIT_SUB) : !rows[i].ok ? opts[0].s : tr(S_IR_TOO_SMALL));
    for (int j = i + 1; j < nrows && rows[j].disk == d && nopt < (int)ARRAY_LEN(opts); j++) {
        o = &opts[nopt++];
        o->kind = rows[j].part < 0 ? OP_GAP : OP_PART; o->row = j; o->ok = rows[j].ok;
        const char *t = rows[j].t, *s = rows[j].s;
        while (*t == ' ') t++;
        while (*s == ' ') s++;
        snprintf(o->t, sizeof o->t, "%s", t);
        snprintf(o->s, sizeof o->s, "%s", s);
    }
}

static void size_setup(const trow_t *r);
static void opt_choose(int k) {
    if (k < 0 || k >= nopt || !opts[k].ok) return;
    bool changed = k != sel_opt;
    sel_opt = k;
    sel_row = opts[k].row;
    int kind = opts[k].kind;
    sel_mode_inst = kind == OP_GAP ? INST_NEWPART : kind == OP_PART ? INST_PART : INST_DISK;
    lay_split = kind == OP_SPLIT;
    if (changed) size_setup(&rows[sel_row]);
}

/* limites do tamanho da partição do mOS para o destino escolhido */
static u64 disk_usable(int disk) { return ((storage_disk(disk)->size / 512 - 34 + 1) / 2048 * 2048 - 2048) * 512; }
static void size_setup(const trow_t *r) {
    size_min = install_min_bytes();
    size_max = r->part < 0 ? (r->gap.last - r->gap.first + 1) * 512 : disk_usable(r->disk) - INSTALL_DATA_MIN;
    if (size_max < size_min) size_max = size_min;
    size_step = size_max >= (8ull << 30) ? (1ull << 30) : (64ull << 20);
    if (r->part < 0) size_sel = size_max;                                   /* espaço livre: por padrão, todo ele */
    else {
        size_sel = MAX(size_min, disk_usable(r->disk) / 2 / size_step * size_step);   /* particionar: metade */
        if (size_sel > size_max) size_sel = size_max;
    }
}
static void size_adjust(int dir) {
    u64 v = size_sel;
    if (dir > 0) v = v / size_step * size_step + size_step;
    else v = v % size_step ? v / size_step * size_step : v - size_step;
    if (dir < 0 && v > size_sel) v = size_min;     /* estouro para baixo */
    size_sel = CLAMP(v, size_min, size_max);
}

static void current_plan(install_plan_t *pl) {
    trow_t *r = &rows[sel_row];
    memset(pl, 0, sizeof *pl);
    pl->mode = sel_mode_inst;
    pl->disk = r->disk;
    pl->part_number = r->part > 0 ? r->part : 0;
    if (sel_mode_inst == INST_DISK && lay_split) pl->mos_bytes = size_sel;
    if (sel_mode_inst == INST_NEWPART) { pl->mos_bytes = size_sel; pl->gap_first = r->gap.first; pl->gap_last = r->gap.last; }
    pl->zero_fill = zero_sel;
}

/* ------------------------------------------------------------------ desenho: controles */
static bool rng_ok(void) { return crypto_rng_hw(); }
static bool user_blocked(void) { return !rng_ok() && (flow == FL_FIRSTBOOT || sysstate() == SYS_LIVE_PERSIST || created_mode == M_PERSIST); }

static bool hover(rect_t r) { return rect_contains(r, mx, my); }

static void add_ctrl(int kind, int id, rect_t r, bool en) {
    if (nctrl < (int)ARRAY_LEN(ctrls)) ctrls[nctrl++] = (ctrl_t){kind, id, r, en};
}

/* duas aparências: o Assistente (painel claro sobre o papel de parede, coluna central, ícone no alto) e o instalador
 * (janela com o emblema do mOS, discos lado a lado, botões em pílula no centro) */
static bool inst_look(void) { return step >= SC_TARGET && step <= SC_FAIL; }

enum { PB_PLAIN, PB_PRIMARY, PB_CARD };
static void draw_pill(surface_t *s, int id, rect_t r, const char *label, int style, bool en) {
    add_ctrl(K_BTN, id, r, en);
    bool f = focus_id == id, h = en && hover(r);
    float rad = r.h / 2.0f;
    u32 txt = en ? T.text : T.text3;
    if (style == PB_PRIMARY && en) {
        gfx_round_rect_grad(s, r.x, r.y, r.w, r.h, rad, color_lighten(T.accent, h ? 40 : 22), h ? color_lighten(T.accent, 12) : T.accent);
        txt = RGB(255, 255, 255);
    } else if (style == PB_CARD) {
        gfx_shadow(s, r.x, r.y, r.w, r.h, rad, 6, 26, 1);
        gfx_round_rect(s, r.x, r.y, r.w, r.h, rad, T.dark ? (h ? RGB(82, 82, 88) : RGB(66, 66, 72)) : (h ? RGB(242, 242, 245) : RGB(255, 255, 255)));
        gfx_round_rect_stroke(s, r.x, r.y, r.w, r.h, rad, 1, T.dark ? RGBA(255, 255, 255, 30) : RGBA(0, 0, 0, 24));
    } else {
        gfx_round_rect(s, r.x, r.y, r.w, r.h, rad, T.dark ? (h ? RGBA(255, 255, 255, 50) : RGBA(255, 255, 255, 30)) : (h ? RGBA(0, 0, 0, 24) : RGBA(0, 0, 0, 13)));
    }
    if (f) gfx_round_rect_stroke(s, r.x - 3, r.y - 3, r.w + 6, r.h + 6, rad + 3, 2.5f, WITH_ALPHA(T.accent, 190));
    text_draw_center(s, font_get(FONT_MEDIUM), 14, r, txt, label);
}

static void draw_button(surface_t *s, int id, rect_t r, const char *label, bool primary, bool en) {
    draw_pill(s, id, r, label, primary ? PB_PRIMARY : PB_PLAIN, en);
}

/* botão redondo de voltar, no canto do painel do Assistente */
static void draw_back_circle(surface_t *s, int x, int y) {
    rect_t r = rect_make(x, y, 36, 36);
    add_ctrl(K_BTN, ID_BACK, r, true);
    bool h = hover(r), f = focus_id == ID_BACK;
    gfx_shadow(s, x, y, 36, 36, 18, 6, 24, 1);
    gfx_circle(s, x + 18, y + 18, 18, T.dark ? (h ? RGB(84, 84, 90) : RGB(66, 66, 72)) : (h ? RGB(240, 240, 243) : RGB(255, 255, 255)));
    gfx_circle_stroke(s, x + 18, y + 18, 18, 1, T.dark ? RGBA(255, 255, 255, 28) : RGBA(0, 0, 0, 22));
    glyph_chevron_left(s, x + 10, y + 10, 16, T.accent);
    if (f) gfx_circle_stroke(s, x + 18, y + 18, 21.5f, 2.5f, WITH_ALPHA(T.accent, 190));
}

static void draw_row(surface_t *s, int id, rect_t r, const char *title, const char *sub, bool selected, bool en) {
    add_ctrl(K_ROW, id, r, en);
    bool f = focus_id == id, h = en && hover(r);
    gfx_round_rect(s, r.x, r.y, r.w, r.h, 10, selected ? WITH_ALPHA(T.accent, T.dark ? 60 : 30) : h ? (T.dark ? RGBA(255, 255, 255, 16) : RGBA(0, 0, 0, 7)) : (T.dark ? RGBA(255, 255, 255, 8) : RGBA(255, 255, 255, 200)));
    gfx_round_rect_stroke(s, r.x, r.y, r.w, r.h, 10, selected ? 2 : 1, selected ? T.accent : T.separator);
    if (f) gfx_round_rect_stroke(s, r.x - 3, r.y - 3, r.w + 6, r.h + 6, 13, 2.5f, WITH_ALPHA(T.accent, 190));
    /* marcador de escolha (círculo) à direita */
    float ccx = r.x + r.w - 22, ccy = r.y + r.h / 2.0f;
    if (selected) { gfx_circle(s, ccx, ccy, 9, T.accent); gfx_circle(s, ccx, ccy, 3.5f, RGB(255, 255, 255)); }
    else gfx_circle_stroke(s, ccx, ccy, 9, 1.2f, en ? T.text3 : T.separator);
    int tw = r.w - 28 - 34;
    if (!sub || !sub[0]) { text_draw_ellipsis(s, font_get(FONT_SEMIBOLD), 14, r.x + 14, r.y + r.h / 2 + 5, tw, en ? T.text : T.text3, title); return; }
    text_draw_ellipsis(s, font_get(FONT_SEMIBOLD), 14, r.x + 14, r.y + 22, tw, en ? T.text : T.text3, title);
    u32 sc = en ? T.text2 : RGB(200, 110, 70);
    if (r.h >= 64) text_wrap(s, font_get(FONT_REGULAR), 12, rect_make(r.x + 14, r.y + 30, tw, r.h - 34), 16, sc, sub, true);
    else text_draw_ellipsis(s, font_get(FONT_REGULAR), 12, r.x + 14, r.y + r.h - 12, tw, sc, sub);
}

static void draw_field(surface_t *s, int id, rect_t r, const char *label, const char *buf, bool secure, const char *ph) {
    add_ctrl(secure ? K_PW : K_FIELD, id, r, true);
    bool f = focus_id == id;
    if (label) text_draw(s, font_get(FONT_MEDIUM), 12, r.x, r.y - 6, T.text2, label);
    gfx_round_rect(s, r.x, r.y, r.w, r.h, 7, T.dark ? RGB(32, 32, 36) : RGB(255, 255, 255));
    gfx_round_rect_stroke(s, r.x, r.y, r.w, r.h, 7, f ? 2.5f : 1, f ? WITH_ALPHA(T.accent, 170) : T.field_border);
    int n = 0;
    for (const char *p = buf; *p; p++) if (((u8)*p & 0xC0) != 0x80) n++;
    if (!n && ph) text_draw_ellipsis(s, font_get(FONT_REGULAR), 13.5f, r.x + 10, r.y + r.h / 2 + 5, r.w - 20, T.text3, ph);
    else if (secure) { for (int i = 0; i < n && i < 28; i++) gfx_circle(s, r.x + 14 + i * 9, r.y + r.h / 2.0f, 3.0f, T.text); }
    else text_draw_ellipsis(s, font_get(FONT_REGULAR), 13.5f, r.x + 10, r.y + r.h / 2 + 5, r.w - 20, T.text, buf);
    if (f && ((timer_ticks() - blink0) / 530) % 2 == 0) {
        int cx = secure ? r.x + 10 + n * 9 : r.x + 10 + text_width(font_get(FONT_REGULAR), 13.5f, buf);
        gfx_fill(s, MIN(cx, r.x + r.w - 6), r.y + 6, 1, r.h - 12, T.text);
    }
}

static void draw_check(surface_t *s, int id, int x, int y, int w, const char *label, bool on) {
    rect_t r = rect_make(x, y, w, 40);
    add_ctrl(K_CHECK, id, r, true);
    bool f = focus_id == id;
    gfx_round_rect(s, x, y + 4, 18, 18, 5, on ? T.accent : (T.dark ? RGBA(255, 255, 255, 30) : RGBA(0, 0, 0, 16)));
    if (!on) gfx_round_rect_stroke(s, x, y + 4, 18, 18, 5, 1, T.field_border);
    if (on) glyph_check(s, x + 2, y + 6, 14, RGB(255, 255, 255));
    if (f) gfx_round_rect_stroke(s, x - 3, y + 1, 24, 24, 7, 2.5f, WITH_ALPHA(T.accent, 190));
    text_wrap(s, font_get(FONT_REGULAR), 13, rect_make(x + 28, y + 3, w - 28, 40), 18, T.text, label, true);
}

/* lista com moldura (idioma, região, teclado): linhas de 24 px, a escolhida em azul; só a escolhida entra no Tab */
static void draw_listbox(surface_t *s, rect_t r, const char *const *items, int n, int sel, int *top, bool follow) {
    int rh = 24, vis = (r.h - 8) / rh;
    if (follow && sel >= 0) { if (sel < *top) *top = sel; if (sel >= *top + vis) *top = sel - vis + 1; }
    *top = CLAMP(*top, 0, MAX(0, n - vis));
    bool f = focus_id >= ID_ROW;
    gfx_round_rect(s, r.x, r.y, r.w, r.h, 8, T.dark ? RGB(30, 30, 34) : RGB(255, 255, 255));
    gfx_round_rect_stroke(s, r.x, r.y, r.w, r.h, 8, f ? 2.5f : 1, f ? WITH_ALPHA(T.accent, 150) : T.separator);
    for (int i = 0; i < vis && *top + i < n; i++) {
        int k = *top + i;
        rect_t rr = rect_make(r.x + 4, r.y + 4 + i * rh, r.w - 8 - (n > vis ? 8 : 0), rh);
        add_ctrl(K_LROW, ID_ROW + k, rr, true);
        if (k == sel) gfx_round_rect(s, rr.x, rr.y, rr.w, rr.h, 5, T.accent);
        else if (hover(rr)) gfx_round_rect(s, rr.x, rr.y, rr.w, rr.h, 5, T.dark ? RGBA(255, 255, 255, 16) : RGBA(0, 0, 0, 8));
        text_draw_ellipsis(s, font_get(FONT_REGULAR), 13.5f, rr.x + 10, rr.y + 17, rr.w - 20, k == sel ? RGB(255, 255, 255) : T.text, items[k]);
    }
    if (n > vis) {
        int th = MAX(24, (r.h - 10) * vis / n), ty = r.y + 5 + (r.h - 10 - th) * *top / MAX(1, n - vis);
        gfx_round_rect(s, r.x + r.w - 9, ty, 5, th, 2.5f, T.dark ? RGBA(255, 255, 255, 70) : RGBA(0, 0, 0, 55));
    }
}

/* ---- emblema do mOS "Dunas": dunas em camadas dentro de um círculo (arte própria), guardado por tamanho e tema */
static surface_t *emb;
static int emb_r, emb_dark = -1;
static u32 pm_px(u32 c, float a) {
    int ai = (int)(a * 255.0f + 0.5f);
    if (ai <= 0) return 0;
    if (ai > 255) ai = 255;
    u32 r = ((c >> 16) & 255) * ai / 255, g = ((c >> 8) & 255) * ai / 255, b = (c & 255) * ai / 255;
    return ((u32)ai << 24) | (r << 16) | (g << 8) | b;
}
/* cor da cena de dunas no ponto (u, v) (v cresce para baixo; o círculo do emblema é |u|,|v| ≤ 1). A mesma cena serve
 * de emblema e de fundo da tela de instalação, que tem fundo próprio: não mostra o papel de parede nem o desktop. */
static u32 dune_color(float u, float v, bool dark) {
    static const u32 lite[6] = {RGB(250, 238, 214), RGB(226, 190, 138), RGB(196, 146, 96), RGB(150, 104, 74), RGB(104, 82, 92), RGB(168, 150, 178)};
    static const u32 night[6] = {RGB(58, 64, 112), RGB(84, 86, 150), RGB(62, 62, 122), RGB(44, 44, 94), RGB(30, 30, 66), RGB(70, 76, 128)};
    const u32 *pal = dark ? night : lite;
    float b[4] = {
        -0.10f + 0.20f * fsin(2.1f * u + 0.5f) - 0.30f * u,
         0.16f + 0.15f * fsin(2.6f * u + 2.2f) - 0.18f * u,
         0.42f + 0.11f * fsin(3.1f * u + 4.1f) + 0.04f * u,
         0.68f + 0.07f * fsin(3.6f * u + 1.1f) + 0.06f * u,
    };
    int k = 0;
    while (k < 4 && v >= b[k]) k++;
    u32 col;
    if (k == 0) {
        /* céu: degradê e um sol baixo */
        col = color_mix(pal[0], dark ? RGB(22, 24, 52) : RGB(238, 214, 176), (int)CLAMP((v + 1.0f) * 110.0f, 0, 255));
        float sx = u + 0.38f, sy = v + 0.42f, sd = fsqrt(sx * sx + sy * sy);
        if (sd < 0.30f) col = color_mix(col, dark ? RGB(200, 206, 240) : RGB(255, 250, 236), (int)CLAMP((0.30f - sd) * 900.0f, 0, dark ? 150 : 230));
    } else {
        float top = b[k - 1], t = CLAMP((v - top) * 3.2f, 0.0f, 1.0f);
        col = color_mix(color_lighten(pal[k], 46), pal[k], (int)(t * 255));
        if (u > 0) col = color_mix(col, pal[k == 4 ? 5 : k + 1], (int)CLAMP(u * 60.0f, 0, 60));   /* sombra: luz da esquerda */
        float e = v - top;
        if (e < 0.018f) col = color_mix(col, RGB(255, 255, 255), (int)((1.0f - e / 0.018f) * (dark ? 110 : 170)));   /* fio de luz na crista */
    }
    return col;
}
static void emblem_render(int R, bool dark) {
    int W = 2 * R + 2;
    if (emb) surface_free(emb);
    emb = surface_new(W, W);
    emb_r = R; emb_dark = dark;
    float c0 = R + 1.0f;
    for (int y = 0; y < W; y++)
        for (int x = 0; x < W; x++) {
            float dx = x + 0.5f - c0, dy = y + 0.5f - c0, d = fsqrt(dx * dx + dy * dy);
            float cov = CLAMP(R - d + 0.5f, 0.0f, 1.0f);
            if (cov <= 0) { emb->px[y * W + x] = 0; continue; }
            u32 col = dune_color(dx / R, dy / R, dark);
            if (d > R - 2.5f) col = color_mix(col, RGB(255, 255, 255), (int)CLAMP((d - (R - 2.5f)) * 40.0f, 0, 70));   /* aro */
            emb->px[y * W + x] = pm_px(col, cov);
        }
}
/* fundo da tela de instalação em tela cheia: a cena de dunas esticada na largura (desenhada uma vez por tamanho/tema) */
static void scene_fill(surface_t *d, int W, int H, bool dark) {
    float k = 1.0f / (H * 0.5f);
    for (int y = 0; y < H; y++) {
        float v = ((y + 0.5f) - H * 0.52f) * k * 0.95f;
        for (int x = 0; x < W; x++) {
            float u = ((x + 0.5f) - W * 0.5f) * k * 0.62f;
            d->px[y * d->stride + x] = 0xFF000000u | (dune_color(u, v, dark) & 0xFFFFFF);
        }
    }
}
static void emblem(surface_t *s, float cx, float cy, int R) {
    if (!emb || emb_r != R || emb_dark != (int)T.dark) emblem_render(R, T.dark);
    gfx_shadow(s, (int)(cx - R), (int)(cy - R), 2 * R, 2 * R, (float)R, MAX(4, R / 7), 70, MAX(2, R / 18));
    gfx_blend(s, emb, (int)(cx - R - 1), (int)(cy - R - 1), 255);
}

/* disco (ícone do sistema) com o nome e o tamanho embaixo; usado na escolha do destino e no progresso */
static void disk_tile(surface_t *s, rect_t r, int d, const char *line2, u32 c2, bool selected, bool en) {
    char sz[32], t[64];
    if (selected) gfx_round_rect(s, r.x, r.y, r.w, r.h, 14, T.dark ? RGBA(255, 255, 255, 30) : RGBA(0, 0, 0, 18));
    else if (en && hover(r)) gfx_round_rect(s, r.x, r.y, r.w, r.h, 14, T.dark ? RGBA(255, 255, 255, 14) : RGBA(0, 0, 0, 7));
    int isz = MIN(96, r.w - 40);
    icon_disk(s, r.x + (r.w - isz) / 2, r.y + 14, isz);
    int ty = r.y + 14 + isz + 22;
    /* o nome sem o tamanho entre parênteses (o tamanho vem na linha de baixo) */
    char nm[64];
    snprintf(nm, sizeof nm, "%s", storage_disk_desc(d));
    char *pa = strstr(nm, " (");
    if (pa && pa > nm) *pa = 0;
    int nw = text_width(font_get(FONT_MEDIUM), 15, nm);
    if (nw <= r.w - 12) text_draw(s, font_get(FONT_MEDIUM), 15, r.x + (r.w - nw) / 2, ty, en ? T.text : T.text3, nm);
    else text_draw_ellipsis(s, font_get(FONT_MEDIUM), 15, r.x + 6, ty, r.w - 12, en ? T.text : T.text3, nm);
    fmt_size(storage_disk(d)->size, sz, sizeof sz);
    snprintf(t, sizeof t, "%s %s", sz, tr(S_INST_TOTAL));
    text_draw_center(s, font_get(FONT_REGULAR), 12, rect_make(r.x, ty + 6, r.w, 18), T.text2, t);
    if (line2 && line2[0]) text_wrap(s, font_get(FONT_REGULAR), 11.5f, rect_make(r.x + 8, ty + 26, r.w - 16, 34), 15, c2, line2, true);
}

static void para(surface_t *s, rect_t r, const char *t, float size, u32 col) { text_wrap(s, font_get(FONT_REGULAR), size, r, (int)(size * 1.45f), col, t, true); }

/* texto centralizado em várias linhas (quebra com text_wrap numa faixa estreita centrada) */
static void para_center(surface_t *s, rect_t r, const char *t, float size, u32 col) {
    int w = text_width(font_get(FONT_REGULAR), size, t);
    if (w <= r.w) { text_draw(s, font_get(FONT_REGULAR), size, r.x + (r.w - w) / 2, r.y + (int)size, col, t); return; }
    para(s, r, t, size, col);
}

/* ------------------------------------------------------------------ ações */
static void region_sort(void);
static void apply_region(void);
static void to_step(int n) {
    step = n; msg[0] = 0; focus_id = 0; blink0 = timer_ticks();
    if (n == SC_DONE) { done_at = timer_ticks(); done_hold = false; }
    if (n == SC_HELLO) hello_t0 = timer_ticks();
    if (n == SC_REGION) region_sort();
    if (n == SC_TARGET) tile_scroll = 0;
    if (bg && (n == SC_TARGET || n == SC_MODE || n == SC_LANG)) { surface_free(bg); bg = NULL; }   /* o escurecimento do fundo muda entre Assistente e instalador */
    wm_damage_all();
}

static void apply_lang(void) { g_lang = sel_lang; }
static void apply_kbd(void) { g_kbd_layout = sel_kbd; }

static void finish_session(void) {
    session_ready = true;
    active = false;
    free_tabs();
    if (bg) { surface_free(bg); bg = NULL; }
    if (bg_sharp) { surface_free(bg_sharp); bg_sharp = NULL; }
    if (emb) { surface_free(emb); emb = NULL; }
    memset(f_pw1, 0, sizeof f_pw1); memset(f_pw2, 0, sizeof f_pw2);
    char m[128];
    snprintf(m, sizeof m, "%s, %s", tr(S_WELCOME_TITLE), account_fullname());
    notify(m, created_mode == M_PERSIST ? tr(S_NOTE_PERSIST) : sysstate() == SYS_EPHEMERAL ? tr(S_NOTE_EPHEMERAL) : tr(S_NOTE_INSTALLED));
    sound_startup_chime();
    wm_damage_all();
}

static void do_create_user(void) {
    char err[160] = "";
    const char *u = f_user, *full = f_name[0] ? f_name : f_user;
    if (!f_user[0]) { snprintf(msg, sizeof msg, "%s", tr(S_ERR_USER_EMPTY)); creating = false; return; }
    if (user_blocked()) { snprintf(msg, sizeof msg, "%s", tr(S_RNG_BLOCK)); creating = false; return; }
    if (!rng_ok()) { f_pw1[0] = f_pw2[0] = 0; }          /* live efêmero sem gerador de hardware: sessão sem senha, só na RAM */
    else if (strcmp(f_pw1, f_pw2)) { snprintf(msg, sizeof msg, "%s", tr(S_ERR_PW_MISMATCH)); creating = false; return; }
    if (rng_ok() && !account_password_ok(f_pw1, err, sizeof err)) { snprintf(msg, sizeof msg, "%s", tr(S_ERR_PW_POLICY)); creating = false; return; }
    if (!account_create(u, full, f_pw1, true, err, sizeof err)) { snprintf(msg, sizeof msg, "%s", tr(S_ERR_USER_INVALID)); creating = false; return; }
    account_set_photo(u, sel_av);
    account_set_current(u);
    senhas_sessao_abrir(u, f_pw1);   /* cofre do Senhas da sessão */
    sysprefs_save();
    memset(f_pw1, 0, sizeof f_pw1); memset(f_pw2, 0, sizeof f_pw2);
    creating = false;
    if (flow == FL_FIRSTBOOT) persist_set_state(SYS_INSTALLED);
    to_step(SC_WELCOME);
}

static void start_install(void) {
    char phrase[40];
    install_plan_t pl;
    current_plan(&pl);
    install_confirm_phrase(&pl, phrase, sizeof phrase);
    if (strcmp(f_typed, phrase)) { snprintf(msg, sizeof msg, "%s", tr(S_ERR_CONFIRM)); return; }
    if (!install_begin(&pl, sel_snap, f_typed, lang_code(), kbd_code())) {
        snprintf(msg, sizeof msg, "%s", install_status()->error);
        to_step(SC_FAIL);
        return;
    }
    run_t0 = timer_ticks();
    to_step(SC_RUN);
}

static bool mode_enabled(int m, int *why) {
    const origin_t *o = origin_get();
    *why = 0;
    if (m == M_LIVE) return true;
    if (sysstate() != SYS_EPHEMERAL) { *why = S_MODE_WHY_STATE; return false; }
    if (o->status != ORIGIN_TRUSTED) { *why = S_MODE_WHY_ORIGIN; return false; }
    if (m == M_PERSIST) {
        if (o->bus != PHYS_USB) { *why = S_MODE_WHY_NOTUSB; return false; }
        if (!rng_ok()) { *why = S_MODE_WHY_RNG; return false; }
        blkdev_t *d = storage_disk(o->disk);
        if (!d || !blk_hw_writable(d)) { *why = S_IR_RO; return false; }
        return true;
    }
    if (!install_payload()->ok) { *why = S_IR_NO_PAYLOAD; return false; }
    return true;
}

static void go_next(void) {
    int why;
    switch (step) {
    case SC_HELLO: to_step(hello_next); break;
    case SC_LANG: apply_lang(); to_step(SC_REGION); break;
    case SC_REGION: apply_region(); to_step(SC_KBD); break;
    case SC_KBD: apply_kbd(); to_step(flow == FL_FIRSTBOOT ? SC_USER : SC_MODE); break;
    case SC_MODE:
        if (!mode_enabled(sel_mode, &why)) break;
        if (sel_mode == M_LIVE) { created_mode = M_LIVE; to_step(SC_USER); }
        else if (sel_mode == M_PERSIST) { consent_check = false; to_step(SC_PERSIST); }
        else { target_scan(); to_step(SC_TARGET); }
        break;
    case SC_PERSIST:
        if (!consent_check) break;
        if (!persist_consent_live()) { snprintf(msg, sizeof msg, "%s", tr(S_ERR_PERSIST)); break; }
        created_mode = M_PERSIST;
        to_step(SC_USER);
        break;
    case SC_USER:
        if (creating || user_blocked()) break;
        creating = true;                    /* a conta (PBKDF2) é criada no próximo quadro, depois de mostrar "aguarde" */
        msg[0] = 0;
        wm_damage_all();
        break;
    case SC_WELCOME: finish_session(); break;
    case SC_TARGET:
        if (!disk_eligible(sel_disk)) break;
        {
            int d = rows[drow[sel_disk]].disk;
            if (tabs[d]) memcpy(sel_snap, tabs[d]->snap, 32);
            f_typed[0] = 0;
            zero_sel = false;
            opts_build();
            for (int k = 0; k < nopt; k++) if (opts[k].ok) { opt_choose(k); break; }   /* 1ª opção possível já marcada */
            to_step(SC_LAYOUT);
        }
        break;
    case SC_LAYOUT: if (sel_opt >= 0 && opts[sel_opt].ok) to_step(SC_FORMAT); break;
    case SC_FORMAT: f_typed[0] = 0; to_step(SC_REVIEW); break;
    case SC_REVIEW: start_install(); break;
    case SC_DONE: if (flow == FL_INSTALLER) desktop_shutdown_dialog(1); else desktop_request_restart(); break;
    case SC_FAIL: to_step(SC_TARGET); target_scan(); break;
    }
}

static void go_back(void) {
    switch (step) {
    case SC_LANG: to_step(SC_HELLO); break;
    case SC_REGION: to_step(SC_LANG); break;
    case SC_KBD: to_step(SC_REGION); break;
    case SC_MODE: to_step(SC_KBD); break;
    case SC_PERSIST: to_step(SC_MODE); break;
    case SC_USER: if (!creating) to_step(flow == FL_FIRSTBOOT ? (hello_next == SC_USER ? SC_HELLO : SC_KBD) : SC_MODE); break;
    case SC_TARGET:
        if (flow == FL_INSTALLER) { active = false; free_tabs(); if (bg) { surface_free(bg); bg = NULL; } wm_damage_all(); }
        else to_step(SC_MODE);
        break;
    case SC_LAYOUT: to_step(SC_TARGET); break;
    case SC_FORMAT: to_step(SC_LAYOUT); break;
    case SC_REVIEW: to_step(SC_FORMAT); break;
    case SC_DONE: if (flow == FL_INSTALLER) { active = false; free_tabs(); if (bg) { surface_free(bg); bg = NULL; } wm_damage_all(); } else to_step(SC_MODE); break;
    case SC_FAIL: if (flow == FL_INSTALLER) { active = false; free_tabs(); wm_damage_all(); } else to_step(SC_MODE); break;
    default: break;
    }
}

/* ------------------------------------------------------------------ telas */
static rect_t card_r;              /* painel do Assistente */
static int col_x, col_w;           /* coluna central do painel */

/* "mOS 0.1 “Dunas”": a versão com aspas tipográficas */
static const char *prod_title(void) {
    static char t[64];
    int o = snprintf(t, sizeof t, "mOS ");
    bool open = true;
    for (const char *p = MOS_VERSION; *p && o < (int)sizeof t - 4; p++) {
        if (*p == '"') { const char *q = open ? "\xE2\x80\x9C" : "\xE2\x80\x9D"; memcpy(t + o, q, 3); o += 3; open = !open; }
        else t[o++] = *p;
    }
    t[o] = 0;
    return t;
}

/* rodapé: no Assistente, voltar é o botão redondo no canto e Continuar fica embaixo à direita; no instalador, os
 * botões são pílulas centradas */
static void footer(surface_t *s, rect_t p, bool back, const char *next_label, bool next_en, const char *extra) {
    if (inst_look()) {
        int y = p.y + p.h - 62, bw = 150, gap = 12;
        int n = (back ? 1 : 0) + (next_label ? 1 : 0) + (extra ? 1 : 0);
        int x = p.x + (p.w - (n * bw + (n - 1) * gap)) / 2;
        if (extra) { draw_pill(s, ID_EXTRA, rect_make(x, y, bw, 36), extra, PB_PLAIN, true); x += bw + gap; }
        if (back) { draw_pill(s, ID_BACK, rect_make(x, y, bw, 36), flow == FL_INSTALLER && step == SC_TARGET ? tr(S_INST_QUIT) : tr(S_BACK), PB_PLAIN, true); x += bw + gap; }
        if (next_label) draw_pill(s, ID_NEXT, rect_make(x, y, bw, 36), next_label, PB_PRIMARY, next_en);
        return;
    }
    rect_t c = card_r;
    if (back) draw_back_circle(s, c.x + 20, c.y + 20);
    if (extra) {
        int w = text_width(font_get(FONT_MEDIUM), 14, extra) + 44;
        draw_pill(s, ID_EXTRA, rect_make(c.x + 22, c.y + c.h - 22 - 38, w, 38), extra, PB_CARD, true);
    }
    if (next_label) {
        int w = MAX(124, text_width(font_get(FONT_MEDIUM), 14, next_label) + 48);
        draw_pill(s, ID_NEXT, rect_make(c.x + c.w - 22 - w, c.y + c.h - 22 - 38, w, 38), next_label, PB_CARD, next_en);
    }
}

/* títulos das telas do instalador que têm lista (layout, formatação, revisão): emblema pequeno à esquerda */
static void screen_title(surface_t *s, rect_t p, const char *t, const char *sub) {
    emblem(s, p.x + 28 + 26, p.y + 50, 26);
    text_draw_ellipsis(s, font_get(FONT_BOLD), 21, p.x + 94, p.y + 48, p.w - 122, T.text, t);
    if (sub && sub[0]) para(s, rect_make(p.x + 94, p.y + 58, p.w - 122, 44), sub, 12.5f, T.text2);
}

/* ---- ícones do Assistente (desenho próprio, 84 px) */
static void icon_lang(surface_t *s, int x, int y, int sz) {
    float u = sz / 84.0f;
    gfx_round_rect_stroke(s, x + 4 * u, y + 10 * u, 62 * u, 46 * u, 12 * u, 4 * u, T.accent);
    float tri[6] = {x + 18 * u, y + 54 * u, x + 32 * u, y + 54 * u, x + 16 * u, y + 70 * u};
    gfx_polygon(s, tri, 3, T.accent);
    text_draw_center(s, font_get(FONT_BOLD), 26 * u, rect_make(x + (int)(4 * u), y + (int)(10 * u), (int)(62 * u), (int)(46 * u)), T.accent, "Aa");
    gfx_round_rect(s, x + 46 * u, y + 34 * u, 36 * u, 30 * u, 9 * u, T.accent);
    text_draw_center(s, font_get(FONT_BOLD), 17 * u, rect_make(x + (int)(46 * u), y + (int)(34 * u), (int)(36 * u), (int)(30 * u)), RGB(255, 255, 255), "Ç");
}
static void icon_globe(surface_t *s, int x, int y, int sz) {
    float c = sz / 2.0f;
    gfx_circle_stroke(s, x + c, y + c, c - 2, sz / 22.0f, T.accent);
    glyph_globe(s, x + sz / 6, y + sz / 6, sz * 2 / 3, T.accent);
}
static void icon_keyboard(surface_t *s, int x, int y, int sz) {
    float u = sz / 84.0f;
    gfx_round_rect_stroke(s, x + 2 * u, y + 18 * u, 80 * u, 50 * u, 9 * u, 4 * u, T.accent);
    for (int r = 0; r < 3; r++)
        for (int k = 0; k < (r == 2 ? 1 : 7); k++) {
            float kx = r == 2 ? x + 22 * u : x + (11 + k * 9.4f) * u, ky = y + (28 + r * 12) * u, kw = r == 2 ? 40 * u : 6 * u;
            gfx_round_rect(s, kx, ky, kw, 6 * u, 2 * u, T.accent);
        }
}
static void icon_usb(surface_t *s, int x, int y, int sz) {
    float u = sz / 84.0f;
    gfx_round_rect_stroke(s, x + 30 * u, y + 4 * u, 24 * u, 20 * u, 3 * u, 4 * u, T.accent);
    gfx_round_rect(s, x + 22 * u, y + 24 * u, 40 * u, 56 * u, 9 * u, T.accent);
    gfx_round_rect(s, x + 35 * u, y + 10 * u, 5 * u, 6 * u, 1, T.accent);
    gfx_round_rect(s, x + 44 * u, y + 10 * u, 5 * u, 6 * u, 1, T.accent);
    gfx_circle(s, x + 42 * u, y + 58 * u, 7 * u, RGB(255, 255, 255));
}

/* cabeçalho do Assistente: ícone, título em negrito e subtítulo; devolve o y logo abaixo do texto */
static int a_head(surface_t *s, int icon, const char *title, const char *sub) {
    int y = card_r.y + 56;
    switch (icon) {
    case 0: icon_lang(s, col_x, y, 84); break;
    case 1: icon_globe(s, col_x, y, 84); break;
    case 2: icon_keyboard(s, col_x, y, 84); break;
    case 3: emblem(s, col_x + 42, y + 42, 42); break;
    case 4: icon_usb(s, col_x, y, 84); break;
    default: break;
    }
    if (icon >= 0) y += 84 + 36;
    text_draw(s, font_get(FONT_BOLD), 18, col_x, y, T.text, title);
    y += 8;
    if (sub && sub[0]) {
        int h = text_wrap(s, font_get(FONT_REGULAR), 15, rect_make(col_x, y, col_w, 120), 21, T.text2, sub, false);
        text_wrap(s, font_get(FONT_REGULAR), 15, rect_make(col_x, y, col_w, 120), 21, T.text2, sub, true);
        y += MAX(h, 21);
    }
    return y + 14;
}

/* ---- boas-vindas: papel de parede nítido, saudação grande em vários idiomas e o botão Começar */
#define HELLO_PERIOD 3200
#define HELLO_FADE   700
static const char *const hello_words[] = {"olá", "hello", "hola", "bonjour", "ciao", "hallo", "hej", "salut"};
static void hello_word(surface_t *s, int W, int y, const char *w, int a) {
    if (a <= 0) return;
    font_t *f = font_get(FONT_SEMIBOLD);
    float sz = MIN(150.0f, W / 7.0f);
    int tw = text_width(f, sz, w), x = (W - tw) / 2;
    text_draw(s, f, sz, x, y + 5, RGBA(0, 0, 0, a * 60 / 255), w);
    text_draw(s, f, sz, x - 1, y - 1, RGBA(255, 255, 255, a * 90 / 255), w);
    text_draw(s, f, sz, x, y, RGBA(255, 252, 246, a), w);
}
static void draw_hello(surface_t *s) {
    int W = SW_(), H = SH_();
    if (!bg_sharp) {
        bg_sharp = surface_new(W, H);
        scene_fill(bg_sharp, W, H, T.dark);
        gfx_grad_v(bg_sharp, 0, H / 2, W, H - H / 2, RGBA(0, 0, 0, 0), RGBA(0, 0, 0, 70));
    }
    gfx_blit_rect(s, bg_sharp, s->clip, s->clip.x, s->clip.y);
    int n = (int)ARRAY_LEN(hello_words), first = g_lang == LANG_EN ? 1 : 0;
    u64 el = timer_ticks() - hello_t0;
    int k = (int)(el / HELLO_PERIOD), ph = (int)(el % HELLO_PERIOD);
    const char *cur = hello_words[(first + k) % n], *nxt = hello_words[(first + k + 1) % n];
    int y = H / 2 + (int)(MIN(150.0f, W / 7.0f) * 0.32f);
    if (ph < HELLO_PERIOD - HELLO_FADE) hello_word(s, W, y, cur, 255);
    else {
        int t = (ph - (HELLO_PERIOD - HELLO_FADE)) * 255 / HELLO_FADE;
        hello_word(s, W, y, cur, 255 - t);
        hello_word(s, W, y, nxt, t);
    }
    rect_t b = rect_make(W / 2 - 74, H - H / 9 - 18, 148, 40);
    nctrl = 0;
    add_ctrl(K_BTN, ID_NEXT, b, true);
    if (focus_id == 0) focus_id = ID_NEXT;
    bool h = hover(b);
    gfx_shadow(s, b.x, b.y, b.w, b.h, 20, 10, 40, 3);
    gfx_round_rect(s, b.x, b.y, b.w, b.h, 20, h ? RGBA(255, 255, 255, 215) : RGBA(236, 234, 246, 190));
    gfx_round_rect_stroke(s, b.x, b.y, b.w, b.h, 20, 1, RGBA(255, 255, 255, 200));
    gfx_round_rect_stroke(s, b.x - 3, b.y - 3, b.w + 6, b.h + 6, 23, 2, RGBA(255, 255, 255, 120));
    text_draw_center(s, font_get(FONT_SEMIBOLD), 14.5f, b, RGB(28, 28, 34), tr(S_START));
}

/* ---- idioma, região, teclado */
static const char *const lang_names[] = {"Português (Brasil)", "English"};
static int list_top;
static bool lb_follow = true;

static void draw_lang(surface_t *s) {
    int y = a_head(s, 0, "Idioma · Language", tr(S_LANG_SUB));
    if (focus_id == 0) focus_id = ID_ROW + sel_lang;
    int t0 = 0;
    draw_listbox(s, rect_make(col_x, y, col_w, 2 * 24 + 8), lang_names, 2, sel_lang, &t0, true);
    para(s, rect_make(col_x, y + 72, col_w, 60), tr(S_LANG_NOTE), 12.5f, T.text3);
    footer(s, card_r, true, tr(S_CONTINUE), true, NULL);
}

/* países e regiões: fuso padrão (minutos a leste de UTC, sem horário de verão) */
typedef struct { const char *code, *pt, *en; int tz; } region_t;
static const region_t regions[] = {
    {"ZA", "África do Sul", "South Africa", 120}, {"DE", "Alemanha", "Germany", 60}, {"AO", "Angola", "Angola", 60},
    {"AR", "Argentina", "Argentina", -180}, {"AU", "Austrália (Sydney)", "Australia (Sydney)", 600}, {"BO", "Bolívia", "Bolivia", -240},
    {"BR", "Brasil", "Brazil", -180}, {"CV", "Cabo Verde", "Cape Verde", -60}, {"CA", "Canadá (Toronto)", "Canada (Toronto)", -300},
    {"CL", "Chile", "Chile", -240}, {"CN", "China", "China", 480}, {"CO", "Colômbia", "Colombia", -300},
    {"KR", "Coreia do Sul", "South Korea", 540}, {"AE", "Emirados Árabes Unidos", "United Arab Emirates", 240}, {"ES", "Espanha", "Spain", 60},
    {"US", "Estados Unidos (Nova York)", "United States (New York)", -300}, {"FR", "França", "France", 60}, {"GW", "Guiné-Bissau", "Guinea-Bissau", 0},
    {"IN", "Índia", "India", 330}, {"IE", "Irlanda", "Ireland", 0}, {"IT", "Itália", "Italy", 60},
    {"JP", "Japão", "Japan", 540}, {"MX", "México", "Mexico", -360}, {"MZ", "Moçambique", "Mozambique", 120},
    {"NL", "Países Baixos", "Netherlands", 60}, {"PY", "Paraguai", "Paraguay", -180}, {"PE", "Peru", "Peru", -300},
    {"PT", "Portugal", "Portugal", 0}, {"GB", "Reino Unido", "United Kingdom", 0}, {"ST", "São Tomé e Príncipe", "São Tomé and Príncipe", 0},
    {"CH", "Suíça", "Switzerland", 60}, {"TL", "Timor-Leste", "Timor-Leste", 540}, {"UY", "Uruguai", "Uruguay", -180},
    {"VE", "Venezuela", "Venezuela", -240},
};
#define NREG ((int)ARRAY_LEN(regions))
static int reg_ord[NREG], sel_region;
static const char *reg_names[NREG];

/* compara sem acento (Latin-1 em UTF-8) e sem caixa, para ordenar pelo nome no idioma atual */
static u32 fold_next(const char **pp) {
    const u8 *p = (const u8 *)*pp;
    u32 c = *p;
    if (!c) return 0;
    if (c == 0xC3 && p[1]) {
        static const char map[] = "aaaaaaaceeeeiiiidnooooo*ouuuuyts" "aaaaaaaceeeeiiiidnooooo/ouuuuyty";
        u8 d = p[1];
        *pp += 2;
        return d >= 0x80 && d <= 0xBF ? (u8)map[d - 0x80] : '?';
    }
    *pp += c >= 0xC0 ? (c >= 0xE0 ? (c >= 0xF0 ? 4 : 3) : 2) : 1;
    return c < 0x80 ? (u32)tolower((int)c) : c;
}
static int fold_cmp(const char *a, const char *b) {
    for (;;) {
        u32 x = fold_next(&a), y = fold_next(&b);
        if (x != y || !x) return (int)x - (int)y;
    }
}
static void region_sort(void) {
    for (int i = 0; i < NREG; i++) reg_ord[i] = i;
    for (int i = 1; i < NREG; i++)
        for (int j = i; j > 0; j--) {
            const region_t *a = &regions[reg_ord[j - 1]], *b = &regions[reg_ord[j]];
            if (fold_cmp(g_lang == LANG_EN ? a->en : a->pt, g_lang == LANG_EN ? b->en : b->pt) <= 0) break;
            int t = reg_ord[j]; reg_ord[j] = reg_ord[j - 1]; reg_ord[j - 1] = t;
        }
    sel_region = 0;
    for (int i = 0; i < NREG; i++) {
        reg_names[i] = g_lang == LANG_EN ? regions[reg_ord[i]].en : regions[reg_ord[i]].pt;
        if (!strcmp(regions[reg_ord[i]].code, g_region)) sel_region = i;
    }
    lb_follow = true;
}
static void apply_region(void) {
    const region_t *r = &regions[reg_ord[CLAMP(sel_region, 0, NREG - 1)]];
    snprintf(g_region, sizeof g_region, "%s", r->code);
    g_tz_offset_min = r->tz;
}

static void draw_region(surface_t *s) {
    int y = a_head(s, 1, tr(S_REGION_TITLE), tr(S_REGION_SUB));
    if (focus_id == 0) focus_id = ID_ROW + sel_region;
    int h = card_r.y + card_r.h - 84 - y;
    h = CLAMP(h, 3 * 24 + 8, 12 * 24 + 8);
    h = (h - 8) / 24 * 24 + 8;
    draw_listbox(s, rect_make(col_x, y, col_w, h), reg_names, NREG, sel_region, &list_top, lb_follow);   /* a roda do mouse rola sem puxar de volta para a escolhida */
    lb_follow = false;
    footer(s, card_r, true, tr(S_CONTINUE), true, NULL);
}

static void draw_kbd(surface_t *s) {
    int y = a_head(s, 2, tr(S_KBD_TITLE), tr(S_KBD_SUB));
    static const char *const names[] = {"Português (ABNT2)", "English (US)"};
    if (focus_id == 0) focus_id = ID_ROW + sel_kbd;
    int t0 = 0;
    draw_listbox(s, rect_make(col_x, y, col_w, 2 * 24 + 8), names, 2, sel_kbd, &t0, true);
    draw_field(s, ID_FKBD, rect_make(col_x, y + 92, col_w, 32), tr(S_KBD_TEST), f_kbd, false, tr(S_KBD_TEST_PH));
    footer(s, card_r, true, tr(S_CONTINUE), true, NULL);
}

static void draw_mode(surface_t *s) {
    int y = a_head(s, 3, tr(S_MODE_TITLE), tr(S_MODE_SUB));
    static const int tt[] = {S_MODE_LIVE, S_MODE_PERSIST, S_MODE_INSTALL}, ss[] = {S_MODE_LIVE_SUB, S_MODE_PERSIST_SUB, S_MODE_INSTALL_SUB};
    int x = card_r.x + 70, w = card_r.w - 140;
    int rh = MIN(74, (card_r.y + card_r.h - 84 - y) / 3 - 8);
    for (int i = 0; i < 3; i++) {
        int why;
        bool en = mode_enabled(i, &why);
        if (focus_id == 0 && i == sel_mode) focus_id = ID_ROW + i;
        draw_row(s, ID_ROW + i, rect_make(x, y + i * (rh + 8), w, rh), tr(tt[i]), en ? tr(ss[i]) : tr(why), sel_mode == i, en);
    }
    int why;
    footer(s, card_r, true, tr(S_CONTINUE), mode_enabled(sel_mode, &why), NULL);
}

static void draw_persist(surface_t *s) {
    int y = a_head(s, 4, tr(S_PERSIST_TITLE), NULL);
    const origin_t *o = origin_get();
    char t[400];
    snprintf(t, sizeof t, "%s %s (%s %d).", tr(S_PERSIST_WHERE), storage_disk_desc(o->disk), tr(S_PARTITION), o->part_number);
    int x = card_r.x + 70, w = card_r.w - 140;
    para(s, rect_make(x, y, w, 44), t, 13.5f, T.text);
    para(s, rect_make(x, y + 44, w, 150), tr(S_PERSIST_BODY), 13, T.text2);
    draw_check(s, ID_CHECK, x, y + 196, w, tr(S_PERSIST_CHECK), consent_check);
    if (msg[0]) para(s, rect_make(x, y + 240, w, 40), msg, 13, RGB(220, 70, 60));
    if (focus_id == 0) focus_id = ID_CHECK;
    footer(s, card_r, true, tr(S_PERSIST_BTN), consent_check, NULL);
}

/* ---- conta: fotos (cores) no alto; nome completo preenche o nome da conta até ele ser editado à mão */
static void draw_user(surface_t *s) {
    const char *ini_src = f_name[0] ? f_name : f_user;
    int n = ACCOUNT_PHOTOS, d = 58, gap = 18, tot = n * d + (n - 1) * gap;
    int ax = col_x + (col_w - tot) / 2, ay = card_r.y + 52;
    for (int i = 0; i < n; i++) {
        rect_t r = rect_make(ax + i * (d + gap), ay, d, d);
        add_ctrl(K_BTN, ID_AV + i, r, true);
        account_photo_draw(s, r.x + d / 2.0f, r.y + d / 2.0f, d / 2.0f, i, ini_src);
        if (i == sel_av) gfx_circle_stroke(s, r.x + d / 2.0f, r.y + d / 2.0f, d / 2.0f + 4, 3, T.accent);
        else if (hover(r)) gfx_circle_stroke(s, r.x + d / 2.0f, r.y + d / 2.0f, d / 2.0f + 4, 2, WITH_ALPHA(T.accent, 90));
        if (focus_id == ID_AV + i) gfx_circle_stroke(s, r.x + d / 2.0f, r.y + d / 2.0f, d / 2.0f + 8, 2, WITH_ALPHA(T.accent, 170));
    }
    int y = ay + d + 34;
    text_draw(s, font_get(FONT_BOLD), 18, col_x, y, T.text, tr(S_USER_TITLE));
    y += 8;
    const char *sub = flow == FL_FIRSTBOOT ? tr(S_USER_SUB_INSTALLED) : created_mode == M_PERSIST ? tr(S_USER_SUB_PERSIST) : tr(S_USER_SUB_LIVE);
    int sh = text_wrap(s, font_get(FONT_REGULAR), 14, rect_make(col_x, y, col_w, 80), 20, T.text2, sub, true);
    y += MAX(sh, 20) + 16;
    int x = col_x, w = col_w;
    bool nopw = !rng_ok(), blocked = user_blocked();
    if (focus_id == 0) focus_id = ID_FNAME;
    if (!blocked) {
        draw_field(s, ID_FNAME, rect_make(x, y, w, 30), NULL, f_name, false, tr(S_USER_FULL));
        draw_field(s, ID_FUSER, rect_make(x, y + 38, w, 30), NULL, f_user, false, tr(S_USER_ACCOUNT));
        text_draw(s, font_get(FONT_REGULAR), 11.5f, x + 2, y + 84, T.text3, tr(S_USER_HOME_NOTE));
    }
    y += 98;
    if (!nopw) {
        draw_field(s, ID_FPW1, rect_make(x, y, w / 2 - 5, 30), NULL, f_pw1, true, tr(S_USER_PW));
        draw_field(s, ID_FPW2, rect_make(x + w / 2 + 5, y, w / 2 - 5, 30), NULL, f_pw2, true, tr(S_USER_PW2));
        para(s, rect_make(x, y + 38, w, 40), tr(S_USER_PWNOTE), 11.5f, T.text3);
        y += 82;
    } else {
        /* sem gerador de hardware: aviso explícito; nunca pede parâmetros criptográficos nem cria senha com jitter/relógios */
        para(s, rect_make(x, blocked ? y - 98 : y, w, 56), tr(S_RNG_WARN), 12.5f, RGB(220, 70, 60));
        para(s, rect_make(x, blocked ? y - 40 : y + 58, w, 40), blocked ? tr(S_RNG_BLOCK) : tr(S_RNG_LIVE_NOPW), 13, T.text);
        y += 100;
    }
    if (creating) para(s, rect_make(x, y, w, 24), tr(S_CREATING), 13, T.text);
    else if (msg[0]) para(s, rect_make(x, y, w, 40), msg, 13, RGB(220, 70, 60));
    footer(s, card_r, !creating && sysstate() != SYS_LIVE_PERSIST, tr(S_USER_BTN), !creating && !blocked, NULL);   /* depois do consentimento não se volta atrás */
}

static void draw_welcome(surface_t *s) {
    int cx = card_r.x + card_r.w / 2;
    account_photo_draw(s, cx, card_r.y + 140, 56, sel_av, account_fullname());
    char t[160];
    snprintf(t, sizeof t, "%s, %s", tr(S_WELCOME_TITLE), account_fullname());
    text_draw_center(s, font_get(FONT_BOLD), 26, rect_make(card_r.x, card_r.y + 222, card_r.w, 40), T.text, t);
    const char *b = created_mode == M_PERSIST ? tr(S_NOTE_PERSIST) : sysstate() == SYS_EPHEMERAL ? tr(S_NOTE_EPHEMERAL) : tr(S_NOTE_INSTALLED);
    para(s, rect_make(col_x, card_r.y + 284, col_w, 140), b, 14, T.text2);
    if (focus_id == 0) focus_id = ID_NEXT;
    footer(s, card_r, false, tr(S_START), true, NULL);
}

/* ---- instalador: escolha do disco (discos lado a lado sob o emblema) */
static void draw_target(surface_t *s, rect_t p) {
    int cx = p.x + p.w / 2;
    emblem(s, cx, p.y + 92, 80);
    text_draw_center(s, font_get(FONT_BOLD), 30, rect_make(p.x, p.y + 184, p.w, 40), T.text, prod_title());
    char t[200];
    if (!ndrow) snprintf(t, sizeof t, "%s", tr(S_TARGET_NONE));
    else if (disk_eligible(sel_disk)) snprintf(t, sizeof t, "%s \xE2\x80\x9C%s\xE2\x80\x9D.", tr(S_INST_WILL), storage_disk_desc(rows[drow[sel_disk]].disk));
    else snprintf(t, sizeof t, "%s", tr(S_INST_PICK));
    para_center(s, rect_make(p.x + 40, p.y + 232, p.w - 80, 40), t, 14.5f, T.text);
    if (focus_id == 0) for (int k = 0; k < ndrow; k++) if (disk_eligible(k)) { focus_id = ID_ROW + k; break; }
    int tw = 176, th = 196, gap = 14, vis = MAX(1, (p.w - 60 + gap) / (tw + gap));
    int fr = focus_id >= ID_ROW ? focus_id - ID_ROW : sel_disk;
    if (fr >= 0) { if (fr < tile_scroll) tile_scroll = fr; if (fr >= tile_scroll + vis) tile_scroll = fr - vis + 1; }
    tile_scroll = CLAMP(tile_scroll, 0, MAX(0, ndrow - vis));
    int shown = MIN(vis, ndrow - tile_scroll), x0 = cx - (shown * tw + (shown - 1) * gap) / 2, y0 = p.y + 270;
    for (int i = 0; i < shown; i++) {
        int k = tile_scroll + i;
        trow_t *r = &rows[drow[k]];
        rect_t rr = rect_make(x0 + i * (tw + gap), y0, tw, th);
        bool en = disk_eligible(k);
        add_ctrl(K_ROW, ID_ROW + k, rr, en);
        char l2[120];
        if (en) l2[0] = 0;
        else snprintf(l2, sizeof l2, "%s", tr(install_reason_str(r->ok ? IR_NOT_DEDICATED : r->ir)));
        disk_tile(s, rr, r->disk, l2, en ? T.text3 : RGB(206, 110, 60), sel_disk == k, en);
        if (focus_id == ID_ROW + k) gfx_round_rect_stroke(s, rr.x - 2, rr.y - 2, rr.w + 4, rr.h + 4, 16, 2.5f, WITH_ALPHA(T.accent, 190));
    }
    if (tile_scroll > 0) glyph_chevron_left(s, p.x + 18, y0 + th / 2 - 8, 16, T.text3);
    if (tile_scroll + shown < ndrow) glyph_chevron_right(s, p.x + p.w - 34, y0 + th / 2 - 8, 16, T.text3);
    if (sel_disk >= 0) {
        const char *sm = rows[drow[sel_disk]].s;
        text_draw_center(s, font_get(FONT_REGULAR), 12, rect_make(p.x + 30, y0 + th + 6, p.w - 60, 18), T.text2, sm);
    }
    footer(s, p, true, tr(S_CONTINUE), disk_eligible(sel_disk), NULL);
}

/* − valor + (tamanho da partição do mOS) */
static void draw_size(surface_t *s, rect_t p, int y, const char *label) {
    int x = p.x + 28, w = p.w - 56;
    char v[40], a[32], b[32], line[200];
    text_draw(s, font_get(FONT_MEDIUM), 12.5f, x, y, T.text2, label);
    draw_button(s, ID_MINUS, rect_make(x, y + 12, 44, 34), "−", false, size_sel > size_min);
    fmt_size(size_sel, v, sizeof v);
    text_draw_center(s, font_get(FONT_BOLD), 18, rect_make(x + 52, y + 12, 160, 34), T.text, v);
    draw_button(s, ID_PLUS, rect_make(x + 220, y + 12, 44, 34), "+", false, size_sel < size_max);
    trow_t *r = &rows[sel_row];
    u64 rest = r->part < 0 ? size_max - size_sel : disk_usable(r->disk) - size_sel;
    fmt_size(rest, a, sizeof a);
    fmt_size(size_min, b, sizeof b);
    snprintf(line, sizeof line, "%s %s   ·   %s %s", r->part < 0 ? tr(S_LAYOUT_LEFT) : tr(S_LAYOUT_DATA), rest ? a : "—", tr(S_LAYOUT_RANGE), b);
    text_draw_ellipsis(s, font_get(FONT_REGULAR), 12.5f, x + 284, y + 34, w - 284, T.text2, line);
    para(s, rect_make(x, y + 56, w, 20), tr(S_LAYOUT_KEYS), 11.5f, T.text3);
}

static void draw_layout(surface_t *s, rect_t p) {
    int d = rows[drow[sel_disk]].disk;
    char t[200];
    snprintf(t, sizeof t, "%s (%s) — %s", storage_disk_desc(d), storage_disk_name(d), tr(S_LAYOUT_SUB));
    screen_title(s, p, tr(S_LAYOUT_TITLE), t);
    int y0 = p.y + 112, rh = 54, shown = MIN(nopt, 5);
    if (focus_id == 0) focus_id = ID_ROW + MAX(sel_opt, 0);
    for (int k = 0; k < shown; k++)
        draw_row(s, ID_ROW + k, rect_make(p.x + 28, y0 + k * (rh + 6), p.w - 56, rh), opts[k].t, opts[k].s, sel_opt == k, opts[k].ok);
    if (sel_opt >= 0 && (opts[sel_opt].kind == OP_SPLIT || opts[sel_opt].kind == OP_GAP))
        draw_size(s, p, y0 + shown * (rh + 6) + 14, tr(S_LAYOUT_SIZE));
    footer(s, p, true, tr(S_CONTINUE), sel_opt >= 0 && opts[sel_opt].ok, NULL);
}

static void draw_format(surface_t *s, rect_t p) {
    screen_title(s, p, tr(S_FMT_TITLE), tr(S_FMT_SUB));
    if (focus_id == 0) focus_id = ID_ROW + (zero_sel ? 1 : 0);
    draw_row(s, ID_ROW + 0, rect_make(p.x + 28, p.y + 118, p.w - 56, 64), tr(S_FMT_QUICK), tr(S_FMT_QUICK_SUB), !zero_sel, true);
    draw_row(s, ID_ROW + 1, rect_make(p.x + 28, p.y + 190, p.w - 56, 64), tr(S_FMT_FULL), tr(S_FMT_FULL_SUB), zero_sel, true);
    if (zero_sel) {
        char t[200], sz[32];
        install_plan_t pl;
        current_plan(&pl);
        u64 n = pl.mode == INST_DISK ? storage_disk(pl.disk)->size : pl.mode == INST_NEWPART ? size_sel : 0;
        if (pl.mode == INST_PART && tabs[pl.disk])
            for (int i = 0; i < tabs[pl.disk]->n; i++) if (tabs[pl.disk]->p[i].number == pl.part_number) n = (tabs[pl.disk]->p[i].last - tabs[pl.disk]->p[i].first + 1) * 512;
        fmt_size(n, sz, sizeof sz);
        snprintf(t, sizeof t, "%s (%s).", pl.mode == INST_DISK ? tr(S_FMT_WHOLE) : tr(S_FMT_PART), sz);
        para(s, rect_make(p.x + 28, p.y + 268, p.w - 56, 40), t, 13, RGB(220, 120, 0));
    }
    footer(s, p, true, tr(S_CONTINUE), true, NULL);
}

static void draw_review(surface_t *s, rect_t p) {
    trow_t *r = &rows[sel_row];
    blkdev_t *bd = storage_disk(r->disk);
    char sz[32], t[1400];
    fmt_size(bd->size, sz, sizeof sz);
    screen_title(s, p, sel_mode_inst == INST_DISK ? tr(S_REV_TITLE_DISK) : sel_mode_inst == INST_NEWPART ? tr(S_REV_TITLE_NEW) : tr(S_REV_TITLE_PART), NULL);
    gfx_round_rect(s, p.x + 28, p.y + 92, p.w - 56, 200, 12, T.dark ? RGBA(255, 80, 60, 30) : RGBA(255, 80, 60, 20));
    gfx_round_rect_stroke(s, p.x + 28, p.y + 92, p.w - 56, 200, 12, 1, RGBA(230, 80, 60, 70));
    ptable_t *tb = tabs[r->disk];
    int o = 0;
    if (sel_mode_inst == INST_DISK) {
        o += snprintf(t + o, sizeof t - o, "%s \"%s\" (%s, %s).\n%s\n", tr(S_REV_ERASE_DISK), storage_disk_desc(r->disk), storage_disk_name(r->disk), sz, tr(S_REV_ERASE_LIST));
        for (int i = 0; tb && i < tb->n && i < 3; i++)
            o += snprintf(t + o, sizeof t - o, " • %s %d: %s, %s\n", tr(S_PARTITION), tb->p[i].number, part_type_name(&tb->p[i]), part_fs_name(tb->p[i].fs));
        if (tb && tb->n > 3) o += snprintf(t + o, sizeof t - o, " • … +%d\n", tb->n - 3);
        if (!tb || !tb->n) o += snprintf(t + o, sizeof t - o, " • %s\n", tr(S_REV_NOPARTS));
        if (lay_split) {
            char a[32], b[32];
            fmt_size(size_sel, a, sizeof a);
            fmt_size(disk_usable(r->disk) - size_sel, b, sizeof b);
            o += snprintf(t + o, sizeof t - o, "%s %s %s %s.\n", tr(S_REV_LAYOUT_SPLIT), a, tr(S_REV_LAYOUT_DATA), b);
        }
        o += snprintf(t + o, sizeof t - o, "%s", lay_split ? tr(S_REV_META_SPLIT) : tr(S_REV_META_DISK));
    } else if (sel_mode_inst == INST_NEWPART) {
        char a[32];
        fmt_size(size_sel, a, sizeof a);
        o += snprintf(t + o, sizeof t - o, "%s %s %s \"%s\" (%s).\n", tr(S_REV_NEW1), a, tr(S_REV_NEW2), storage_disk_desc(r->disk), storage_disk_name(r->disk));
        o += snprintf(t + o, sizeof t - o, "%s %d %s\n", tr(S_REV_KEEP1), tb ? tb->n : 0, tr(S_REV_KEEP2));
        o += snprintf(t + o, sizeof t - o, "%s", tr(S_REV_META_NEW));
    } else {
        const part_t *pp = NULL;
        for (int i = 0; tb && i < tb->n; i++) if (tb->p[i].number == r->part) pp = &tb->p[i];
        char ps[32];
        fmt_size(pp ? (pp->last - pp->first + 1) * 512 : 0, ps, sizeof ps);
        o += snprintf(t + o, sizeof t - o, "%s %d (%s, %s) %s \"%s\".\n", tr(S_REV_ERASE_PART), r->part, ps, pp ? part_fs_name(pp->fs) : "?", tr(S_REV_ON), storage_disk_name(r->disk));
        o += snprintf(t + o, sizeof t - o, "%s %d %s\n", tr(S_REV_KEEP1), tb ? tb->n - 1 : 0, tr(S_REV_KEEP2));
        o += snprintf(t + o, sizeof t - o, "%s", tr(S_REV_META_PART));
    }
    o += snprintf(t + o, sizeof t - o, "\n%s", zero_sel ? tr(S_REV_FMT_FULL) : tr(S_REV_FMT_QUICK));
    if (!rng_ok()) o += snprintf(t + o, sizeof t - o, "\n%s", tr(S_RNG_REVIEW));
    para(s, rect_make(p.x + 44, p.y + 102, p.w - 88, 186), t, 12.5f, T.text);
    char phrase[40];
    install_plan_t pl;
    current_plan(&pl);
    install_confirm_phrase(&pl, phrase, sizeof phrase);
    char lab[160];
    snprintf(lab, sizeof lab, "%s \"%s\"", tr(S_REV_TYPE), phrase);
    if (focus_id == 0) focus_id = ID_FTYPED;
    draw_field(s, ID_FTYPED, rect_make(p.x + 28, p.y + 322, p.w - 56, 34), lab, f_typed, false, phrase);
    if (msg[0]) para(s, rect_make(p.x + 28, p.y + 364, p.w - 56, 30), msg, 13, RGB(220, 70, 60));
    footer(s, p, true, tr(S_REV_BTN), !strcmp(f_typed, phrase), NULL);
}

/* tempo restante estimado pela fração já feita (fases de cópia e verificação têm pesos diferentes: é uma estimativa) */
static void remaining_text(char *o, usize n, int pct) {
    u64 el = timer_ticks() - run_t0;
    if (pct < 3 || el < 4000) { snprintf(o, n, "%s", tr(S_INST_CALC)); return; }
    if (pct >= 100) { o[0] = 0; return; }
    u64 rem = el * (u64)(100 - pct) / (u64)pct, min = (rem + 30000) / 60000;
    if (rem < 60000) snprintf(o, n, "%s", tr(S_INST_LESS_MIN));
    else if (min <= 1) snprintf(o, n, "%s", tr(S_INST_ONE_MIN));
    else snprintf(o, n, "%s %llu %s", tr(S_INST_ABOUT), min, tr(S_INST_MINS));
}

/* disco do destino: ícone e nome, centrado (progresso e conclusão) */
static void target_disk(surface_t *s, rect_t p, int y, int d) {
    int cx = p.x + p.w / 2;
    icon_disk(s, cx - 38, y, 76);
    text_draw_center(s, font_get(FONT_REGULAR), 15, rect_make(p.x, y + 82, p.w, 22), T.text, storage_disk_desc(d));
}

static void draw_run(surface_t *s, rect_t p) {
    const install_status_t *st = install_status();
    int cx = p.x + p.w / 2;
    emblem(s, cx, p.y + 92, 80);
    text_draw_center(s, font_get(FONT_BOLD), 30, rect_make(p.x, p.y + 184, p.w, 40), T.text, prod_title());
    char t[200];
    snprintf(t, sizeof t, "%s \xE2\x80\x9C%s\xE2\x80\x9D.", tr(S_INST_RUNNING), storage_disk_desc(st->disk));
    para_center(s, rect_make(p.x + 40, p.y + 232, p.w - 80, 40), t, 14.5f, T.text);
    target_disk(s, p, p.y + 270, st->disk);
    int bw = MIN(420, p.w - 120), bx = cx - bw / 2, by = p.y + 400;
    gfx_round_rect(s, bx, by, bw, 8, 4, T.dark ? RGB(64, 64, 70) : RGB(226, 226, 230));
    int fw = (int)(bw * (st->percent / 100.0f));
    if (fw > 8) gfx_round_rect_grad(s, bx, by, fw, 8, 4, color_lighten(T.accent, 30), T.accent);
    remaining_text(t, sizeof t, st->percent);
    text_draw_center(s, font_get(FONT_REGULAR), 14, rect_make(p.x, by + 18, p.w, 22), T.text, t);
    char l[200], a[32], b[32];
    fmt_size(st->bytes_done, a, sizeof a);
    fmt_size(st->bytes_total, b, sizeof b);
    snprintf(l, sizeof l, "%s — %d%% · %d/%d · %s / %s", st->step, st->percent, st->files_done, st->files_total, a, b);
    text_draw_center(s, font_get(FONT_REGULAR), 11.5f, rect_make(p.x + 30, by + 44, p.w - 60, 18), T.text3, l);
    para_center(s, rect_make(p.x + 60, p.y + p.h - 62, p.w - 120, 40), tr(S_RUN_WARN), 12, T.text2);
}

/* seta circular de reiniciar (desenho próprio) */
static void restart_badge(surface_t *s, float cx, float cy, float R, u32 bg_c) {
    gfx_shadow(s, (int)(cx - R), (int)(cy - R), (int)(2 * R), (int)(2 * R), R, 10, 40, 4);
    gfx_circle(s, cx, cy, R, bg_c);
    float r = R * 0.44f, t = R * 0.09f;
    gfx_ring_arc(s, cx, cy, r, t, 0.75f, 2 * PI_F - 0.05f, RGB(255, 255, 255));
    float ay = cy - r + t / 2;
    float tri[6] = {cx + t * 2.3f, ay, cx - t * 0.4f, ay - t * 1.9f, cx - t * 0.4f, ay + t * 1.9f};
    gfx_polygon(s, tri, 3, RGB(255, 255, 255));
}

static void draw_done(surface_t *s, rect_t p) {
    int cx = p.x + p.w / 2;
    restart_badge(s, cx, p.y + 92, 80, T.dark ? RGB(96, 96, 104) : RGB(190, 190, 196));
    text_draw_center(s, font_get(FONT_BOLD), 30, rect_make(p.x, p.y + 184, p.w, 40), T.text, tr(S_INST_RESTART_TITLE));
    text_draw_center(s, font_get(FONT_REGULAR), 15, rect_make(p.x, p.y + 230, p.w, 22), T.text, tr(S_DONE_TITLE));
    const install_status_t *st = install_status();
    target_disk(s, p, p.y + 262, st->disk);
    para(s, rect_make(p.x + 90, p.y + 378, p.w - 180, 100), tr(S_DONE_BODY), 12.5f, T.text2);
    bool autor = flow != FL_INSTALLER && !done_hold;   /* da mídia: reinicia sozinho para o primeiro boot do sistema instalado */
    if (autor) {
        u64 el = timer_ticks() - done_at;
        int left = el >= DONE_AUTO_MS ? 0 : (int)((DONE_AUTO_MS - el + 999) / 1000);
        char t[120];
        snprintf(t, sizeof t, "%s %d s…", tr(S_DONE_AUTO), left);
        text_draw_center(s, font_get(FONT_SEMIBOLD), 13.5f, rect_make(p.x, p.y + p.h - 96, p.w, 20), T.text, t);
    }
    if (focus_id == 0) focus_id = ID_NEXT;
    footer(s, p, flow == FL_INSTALLER, tr(S_RESTART), true, autor ? tr(S_DONE_STAY) : NULL);
}

static void draw_fail(surface_t *s, rect_t p) {
    const install_status_t *st = install_status();
    int cx = p.x + p.w / 2;
    gfx_shadow(s, cx - 80, p.y + 12, 160, 160, 80, 10, 40, 4);
    gfx_circle(s, cx, p.y + 92, 80, RGB(228, 74, 62));
    text_draw_center(s, font_get(FONT_BOLD), 84, rect_make(cx - 80, p.y + 12, 160, 160), RGB(255, 255, 255), "!");
    text_draw_center(s, font_get(FONT_BOLD), 26, rect_make(p.x, p.y + 186, p.w, 36), T.text, tr(S_FAIL_TITLE));
    para(s, rect_make(p.x + 70, p.y + 240, p.w - 140, 60), msg[0] ? msg : st->error, 13.5f, T.text);
    para(s, rect_make(p.x + 70, p.y + 306, p.w - 140, 120), st->wrote ? tr(S_FAIL_WROTE) : tr(S_FAIL_CLEAN), 13.5f, st->wrote ? RGB(220, 120, 0) : T.text2);
    if (focus_id == 0) focus_id = ID_NEXT;
    footer(s, p, true, tr(S_TRY_AGAIN), true, NULL);
}

/* janela do instalador: fundo claro (ou escuro) e os três botões de janela, só o de minimizar aceso, como no instalador
 * do macOS (fechar e ampliar ficam apagados: a instalação não se fecha no meio) */
static rect_t draw_inst_window(surface_t *s, int W, int H) {
    int ww = MIN(820, W - 40), wh = MIN(650, H - 40);
    rect_t w = rect_make((W - ww) / 2, (H - wh) / 2, ww, wh);
    gfx_shadow(s, w.x, w.y, w.w, w.h, 14, 34, 110, 14);
    gfx_round_rect_grad(s, w.x, w.y, w.w, w.h, 14, T.dark ? RGB(42, 42, 46) : RGB(253, 253, 253), T.dark ? RGB(30, 30, 33) : RGB(238, 238, 240));
    gfx_round_rect_stroke(s, w.x, w.y, w.w, w.h, 14, 1, T.dark ? RGBA(255, 255, 255, 40) : RGBA(0, 0, 0, 40));
    u32 off = T.dark ? RGB(84, 84, 90) : RGB(214, 214, 218);
    gfx_circle(s, w.x + 20, w.y + 18, 6.5f, off);
    gfx_circle(s, w.x + 40, w.y + 18, 6.5f, RGB(254, 188, 46));
    gfx_circle(s, w.x + 60, w.y + 18, 6.5f, off);
    return rect_make(w.x, w.y + 26, w.w, w.h - 26);
}

void setup_draw(surface_t *s) {
    if (!active) return;
    int W = SW_(), H = SH_();
    nctrl = 0;
    if (step == SC_HELLO) { draw_hello(s); return; }
    if (!bg) {
        bg = surface_new(W, H);
        scene_fill(bg, W, H, T.dark);
        gfx_blur(bg, rect_make(0, 0, W, H), 18);
        gfx_fill(bg, 0, 0, W, H, RGBA(0, 0, 0, inst_look() ? 90 : 40));
    }
    gfx_blit_rect(s, bg, s->clip, s->clip.x, s->clip.y);
    if (inst_look()) {
        rect_t p = draw_inst_window(s, W, H);
        switch (step) {
        case SC_TARGET: draw_target(s, p); break;
        case SC_LAYOUT: draw_layout(s, p); break;
        case SC_FORMAT: draw_format(s, p); break;
        case SC_REVIEW: draw_review(s, p); break;
        case SC_RUN: draw_run(s, p); break;
        case SC_DONE: draw_done(s, p); break;
        case SC_FAIL: draw_fail(s, p); break;
        }
    } else {
        int cw = MIN(840, W - 40), ch = MIN(640, H - 100);
        card_r = rect_make((W - cw) / 2, (H - ch) / 2 - 18, cw, ch);
        col_w = MIN(480, cw - 100);
        col_x = card_r.x + (cw - col_w) / 2;
        gfx_shadow(s, card_r.x, card_r.y, card_r.w, card_r.h, 26, 40, 90, 16);
        gfx_round_rect(s, card_r.x, card_r.y, card_r.w, card_r.h, 26, T.dark ? RGB(38, 38, 42) : RGB(255, 255, 255));
        gfx_round_rect_stroke(s, card_r.x, card_r.y, card_r.w, card_r.h, 26, 1, T.dark ? RGBA(255, 255, 255, 36) : RGBA(255, 255, 255, 160));
        switch (step) {
        case SC_LANG: draw_lang(s); break;
        case SC_REGION: draw_region(s); break;
        case SC_KBD: draw_kbd(s); break;
        case SC_MODE: draw_mode(s); break;
        case SC_PERSIST: draw_persist(s); break;
        case SC_USER: draw_user(s); break;
        case SC_WELCOME: draw_welcome(s); break;
        }
        text_draw_center(s, font_get(FONT_SEMIBOLD), 12.5f, rect_make(0, card_r.y + card_r.h + 22, W, 18), RGBA(255, 255, 255, 230), tr(S_HINT_KEYS));
    }
    /* origem do sistema (transparência sobre o que o assistente sabe), discreta no pé da tela */
    const origin_t *o = origin_get();
    char st[200];
    snprintf(st, sizeof st, "mOS %s · %s · %s", MOS_VERSION, o->status == ORIGIN_TRUSTED ? o->why : tr(S_ORIGIN_AMBIGUOUS), sysstate_name());
    text_draw_center(s, font_get(FONT_REGULAR), 11, rect_make(0, H - 26, W, 16), RGBA(255, 255, 255, 150), st);
}

/* nome da conta derivado do nome completo (como no macOS): minúsculas, sem acento nem espaço, só [a-z0-9] */
static void user_from_name(void) {
    if (user_edited) return;
    int o = 0;
    for (const char *p = f_name; *p && o < 20;) {
        u32 c = fold_next(&p);
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9')) f_user[o++] = (char)c;
    }
    f_user[o] = 0;
}

/* ------------------------------------------------------------------ eventos */
static void activate(int id) {
    if (id == ID_BACK) { go_back(); return; }
    if (id == ID_NEXT) { go_next(); return; }
    if (id == ID_CHECK) { consent_check = !consent_check; return; }
    if (id == ID_MINUS) { size_adjust(-1); return; }
    if (id == ID_PLUS) { size_adjust(1); return; }
    if (id == ID_EXTRA && step == SC_DONE) { done_hold = true; to_step(SC_MODE); return; }
    if (id >= ID_AV && id < ID_AV + ACCOUNT_PHOTOS) { sel_av = id - ID_AV; return; }
    if (id >= ID_ROW) {
        int i = id - ID_ROW;
        switch (step) {
        case SC_LANG: sel_lang = i; apply_lang(); break;
        case SC_REGION: if (i < NREG) sel_region = i; break;
        case SC_KBD: sel_kbd = i; apply_kbd(); break;
        case SC_MODE: { int why; if (mode_enabled(i, &why)) sel_mode = i; break; }
        case SC_TARGET: if (disk_eligible(i)) sel_disk = i; break;
        case SC_LAYOUT: opt_choose(i); break;
        case SC_FORMAT: zero_sel = i == 1; break;
        }
    }
}

static char *field_buf(int id, int *cap) {
    switch (id) {
    case ID_FNAME: *cap = sizeof f_name; return f_name;
    case ID_FUSER: *cap = sizeof f_user; return f_user;
    case ID_FPW1: *cap = sizeof f_pw1; return f_pw1;
    case ID_FPW2: *cap = sizeof f_pw2; return f_pw2;
    case ID_FTYPED: *cap = sizeof f_typed; return f_typed;
    case ID_FKBD: *cap = sizeof f_kbd; return f_kbd;
    }
    return NULL;
}

static int list_sel_id(void) { return step == SC_LANG ? ID_ROW + sel_lang : step == SC_KBD ? ID_ROW + sel_kbd : step == SC_REGION ? ID_ROW + sel_region : -1; }
static void move_focus(int dir) {
    if (!nctrl) return;
    int cur = -1, lsel = list_sel_id();
    bool sel_shown = false;
    for (int i = 0; i < nctrl; i++) { if (ctrls[i].id == focus_id) cur = i; if (ctrls[i].id == lsel) sel_shown = true; }
    bool in_list = cur >= 0 && ctrls[cur].kind == K_LROW;
    for (int k = 1; k <= nctrl; k++) {
        int i = ((cur < 0 ? (dir > 0 ? -1 : 0) : cur) + dir * k + nctrl * 2) % nctrl;
        if (!ctrls[i].en) continue;
        if (ctrls[i].kind == K_LROW && (in_list || (sel_shown && ctrls[i].id != lsel))) continue;   /* a lista é uma parada só no Tab */
        focus_id = ctrls[i].kind == K_LROW && sel_shown ? lsel : ctrls[i].id;
        if (ctrls[i].kind == K_LROW) lb_follow = true;
        return;
    }
}

static void move_selection(int dir) {
    if (step == SC_LANG) { sel_lang = CLAMP(sel_lang + dir, 0, 1); apply_lang(); focus_id = ID_ROW + sel_lang; }
    else if (step == SC_REGION) { sel_region = CLAMP(sel_region + dir, 0, NREG - 1); focus_id = ID_ROW + sel_region; lb_follow = true; }
    else if (step == SC_KBD && focus_id >= ID_ROW) { sel_kbd = CLAMP(sel_kbd + dir, 0, 1); apply_kbd(); focus_id = ID_ROW + sel_kbd; }
    else if (step == SC_MODE) {
        int why, n = sel_mode;
        for (int k = 0; k < 3; k++) { n = CLAMP(n + dir, 0, 2); if (mode_enabled(n, &why)) { sel_mode = n; break; } }
        focus_id = ID_ROW + sel_mode;
    } else if (step == SC_LAYOUT) {
        int n = focus_id >= ID_ROW ? focus_id - ID_ROW : sel_opt;
        for (int k = 0; k < nopt; k++) { n += dir; if (n < 0 || n >= MIN(nopt, 5)) break; if (opts[n].ok) { opt_choose(n); focus_id = ID_ROW + n; break; } }
    } else if (step == SC_FORMAT) { zero_sel = dir > 0; focus_id = ID_ROW + (zero_sel ? 1 : 0);
    } else if (step == SC_TARGET) {
        int n = focus_id >= ID_ROW ? focus_id - ID_ROW : sel_disk >= 0 ? sel_disk : (dir > 0 ? -1 : ndrow);
        for (int k = 0; k < ndrow; k++) { n += dir; if (n < 0 || n >= ndrow) break; if (disk_eligible(n)) { sel_disk = n; focus_id = ID_ROW + n; break; } }
    }
}

bool setup_handle_event(input_event_t *e) {
    if (!active) return false;
    if (e->type == EV_KEY_DOWN) {
        crypto_rng_add_entropy(&e->key, sizeof e->key);          /* temporização das teclas alimenta o RNG (a senha é digitada aqui) */
        int cap = 0;
        char *fb = field_buf(focus_id, &cap);
        blink0 = timer_ticks();
        if (step == SC_RUN) return true;
        if (step == SC_HELLO) { if (e->key == KEY_ENTER || e->key == ' ') go_next(); wm_damage_all(); return true; }
        if (step == SC_REGION && focus_id >= ID_ROW && e->key < 0x80 && isalpha((int)e->key) && !(e->mods & (MOD_CMD | MOD_CTRL))) {
            int c = tolower((int)e->key);
            for (int k = 1; k <= NREG; k++) {
                int i = (sel_region + k) % NREG;
                const char *nm = reg_names[i];
                if ((int)fold_next(&nm) == c) { sel_region = i; focus_id = ID_ROW + i; lb_follow = true; break; }
            }
            wm_damage_all();
            return true;
        }
        if (step == SC_REGION && focus_id >= ID_ROW && (e->key == KEY_PGUP || e->key == KEY_PGDN)) {
            sel_region = CLAMP(sel_region + (e->key == KEY_PGDN ? 10 : -10), 0, NREG - 1);
            focus_id = ID_ROW + sel_region; lb_follow = true;
            wm_damage_all();
            return true;
        }
        if (focus_id >= ID_AV && focus_id < ID_AV + ACCOUNT_PHOTOS && (e->key == KEY_LEFT || e->key == KEY_RIGHT)) {
            sel_av = CLAMP(sel_av + (e->key == KEY_RIGHT ? 1 : -1), 0, ACCOUNT_PHOTOS - 1);
            focus_id = ID_AV + sel_av;
            wm_damage_all();
            return true;
        }
        if (e->key == KEY_TAB) { move_focus((e->mods & MOD_SHIFT) ? -1 : 1); }
        else if (e->key == KEY_ESC) { if (!creating && step != SC_WELCOME) go_back(); }
        else if (fb && e->key == KEY_BACKSPACE) { int l = (int)strlen(fb); if (l) fb[utf8_prev(fb, l)] = 0; msg[0] = 0; if (focus_id == ID_FUSER) user_edited = f_user[0] != 0; else if (focus_id == ID_FNAME) user_from_name(); }
        else if (fb && e->key == KEY_ENTER) {
            /* Enter num campo: vai ao próximo campo; no último, avança a tela */
            int cur = focus_id;
            if (cur == ID_FNAME) focus_id = ID_FUSER;
            else if (cur == ID_FUSER) { if (rng_ok()) focus_id = ID_FPW1; else go_next(); }   /* sem gerador de hardware não há campos de senha */
            else if (cur == ID_FPW1) focus_id = ID_FPW2;
            else if (cur != ID_FKBD) go_next();
        }
        else if (fb && e->key >= 32 && e->key < 0x100 && !(e->mods & (MOD_CMD | MOD_CTRL))) {
            int l = (int)strlen(fb);
            if (l + 4 < cap) { l += utf8_encode((u32)e->key, fb + l); fb[l] = 0; msg[0] = 0; }
            if (focus_id == ID_FUSER) user_edited = true;
            else if (focus_id == ID_FNAME) user_from_name();
        }
        else if ((e->key == KEY_LEFT || e->key == KEY_RIGHT) && (focus_id == ID_MINUS || focus_id == ID_PLUS)) size_adjust(e->key == KEY_RIGHT ? 1 : -1);
        else if (e->key == KEY_UP || e->key == KEY_LEFT) { if (focus_id >= ID_ROW) move_selection(-1); else move_focus(-1); }
        else if (e->key == KEY_DOWN || e->key == KEY_RIGHT) { if (focus_id >= ID_ROW) move_selection(1); else move_focus(1); }
        else if (e->key == KEY_ENTER || e->key == ' ') {
            if (focus_id >= ID_ROW || focus_id == ID_CHECK) { activate(focus_id); if (e->key == KEY_ENTER && focus_id >= ID_ROW) go_next(); }
            else if (focus_id == ID_BACK || focus_id == ID_NEXT || focus_id == ID_EXTRA || focus_id == ID_MINUS || focus_id == ID_PLUS || (focus_id >= ID_AV && focus_id < ID_AV + ACCOUNT_PHOTOS)) activate(focus_id);
            else go_next();
        }
        wm_damage_all();
        return true;
    }
    if (e->type == EV_MOUSE) {
        static int lastb;
        mx = e->dx; my = e->dy;
        if (e->dz && step == SC_REGION) { list_top = MAX(0, list_top + (e->dz > 0 ? 2 : -2)); lb_follow = false; }
        bool lp = (e->buttons & 1) && !(lastb & 1);
        lastb = e->buttons;
        if (lp && step != SC_RUN) {
            for (int i = nctrl - 1; i >= 0; i--) {
                if (!ctrls[i].en || !rect_contains(ctrls[i].r, mx, my)) continue;
                focus_id = ctrls[i].id;
                blink0 = timer_ticks();
                if (ctrls[i].kind != K_FIELD && ctrls[i].kind != K_PW) activate(ctrls[i].id);
                if (ctrls[i].kind == K_LROW) lb_follow = false;   /* clicar numa linha não rola a lista */
                break;
            }
        }
        wm_damage_all();
        return true;
    }
    return true;
}

void setup_tick(void) {
    if (!active) return;
    if (step == SC_RUN) {
        install_poll();
        const install_status_t *st = install_status();
        if (st->state == INSTALL_DONE) to_step(SC_DONE);
        else if (st->state == INSTALL_ERROR) to_step(SC_FAIL);
        wm_damage_all();
        return;
    }
    if (step == SC_DONE && flow != FL_INSTALLER && !done_hold && timer_ticks() - done_at >= DONE_AUTO_MS) { done_hold = true; desktop_request_restart(); }
    if (step == SC_USER && creating) { do_create_user(); wm_damage_all(); return; }
    u64 now = timer_ticks();
    int every = 250;
    if (step == SC_HELLO) { int ph = (int)((now - hello_t0) % HELLO_PERIOD); if (ph >= HELLO_PERIOD - HELLO_FADE - 60) every = 40; }   /* troca da saudação: quadros curtos só durante o esmaecimento */
    if (now - last_repaint > (u64)every) { last_repaint = now; wm_damage_all(); }
}

/* ------------------------------------------------------------------ entrada */
static void reset_fields(void) {
    f_name[0] = f_user[0] = f_pw1[0] = f_pw2[0] = f_typed[0] = f_kbd[0] = msg[0] = 0;
    consent_check = creating = user_edited = false;
    sel_av = 0;
    sel_mode = M_LIVE;
    sel_lang = g_lang;
    sel_kbd = g_kbd_layout;
}

static void open_common(int fl, int first) {
    reset_fields();
    flow = fl;
    active = true;
    session_ready = false;
    if (bg) { surface_free(bg); bg = NULL; }
    if (bg_sharp) { surface_free(bg_sharp); bg_sharp = NULL; }
    hello_next = first;
    to_step(fl == FL_INSTALLER ? first : SC_HELLO);   /* da mídia e no 1º boot, começa pelo "olá" */
}

/* decide, no boot, se o assistente roda. true = ele abriu (o login normal só vem depois, e só se o assistente não
 * criar a sessão). */
bool setup_boot(void) {
    sysprefs_load();
    int st = sysstate();
    kprintf("setup: estado %s, %d conta(s)\n", sysstate_name(), account_count());
    if (st == SYS_FIRSTBOOT) { open_common(FL_FIRSTBOOT, sysprefs_present() ? SC_USER : SC_LANG); return true; }
    if (st == SYS_INSTALLED || st == SYS_LIVE_PERSIST) {
        if (account_count() == 0) { open_common(FL_FIRSTBOOT, sysprefs_present() ? SC_USER : SC_LANG); return true; }   /* nunca entra sem conta */
        return false;
    }
    /* Imagem de TESTE (tools/overlay-teste.ps1, nos stage-*.ps1): o marcador vem do overlay de teste do mkimg (--test-overlay). A
     * imagem de release não pode tê-lo (o mkimg recusa Preferencias no staging e no overlay Live) e o instalador não o copia
     * (fora do manifesto). Só no live efêmero: a sessão é a do Visitante, sem senha, como antes do assistente; os testes
     * clicam nos apps, e as preferências de teste (navegador padrão) estão no home dele. */
    if (st == SYS_EPHEMERAL && sysstate_guest_allowed() && vfs_lookup("/Sistema/Biblioteca/Preferencias/com.mos.teste.sem-assistente")) {
        kprintf("setup: imagem de teste: assistente pulado, sessão do Visitante\n");
        return false;
    }
    open_common(FL_MEDIUM, SC_LANG);
    return true;
}

/* app "Instalar mOS": só no live com origem confiável */
void setup_open_installer(void) {
    if (active) return;
    if (sysstate() != SYS_EPHEMERAL && sysstate() != SYS_LIVE_PERSIST) { notify(tr(S_APP_INSTALL), tr(S_APP_INSTALL_ONLY_LIVE)); return; }   /* da mídia Live (também a persistente) */
    if (origin_get()->status != ORIGIN_TRUSTED) { notify(tr(S_APP_INSTALL), tr(S_MODE_WHY_ORIGIN)); return; }
    open_common(FL_INSTALLER, SC_TARGET);
    target_scan();
}
