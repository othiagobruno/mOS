/* mOS — janela de início de sessão (login) e encerramento de sessão */
#include "ui.h"
#include "ajustes.h"
#include "apps.h"
#include "account.h"
#include "i18n.h"
#include "sysstate.h"
#include "crypto.h"
#include "power.h"
#include "senhas.h"

static bool active;
static int sel;                 /* conta selecionada */
static char pw[64];
static int caret;
static u64 shake_until, blink0;
static char msg[96];
static bool verifying;
static surface_t *bg;            /* tela desfocada capturada ao abrir o login */

bool login_active(void) { return active; }

static int SW_(void) { return display_rect(0).w; }   /* a tela de login fica no monitor principal */
static int SH_(void) { return display_rect(0).h; }

/* foto: a cor escolhida no Assistente (account_photo), ou uma tirada do nome */
static void avatar(surface_t *s, float cx, float cy, float r, const char *name, bool selected, const char *conta) {
    static const u32 cols[ACCOUNT_PHOTOS] = {RGB(90, 120, 230), RGB(230, 110, 80), RGB(70, 170, 120), RGB(170, 90, 200), RGB(240, 170, 40), RGB(60, 160, 200)};
    u32 h = 0;
    for (const char *p = name; *p; p++) h = h * 31 + (u8)*p;
    int ph = conta ? account_photo(conta) : -1;
    u32 c = cols[ph >= 0 ? ph : (int)(h % ACCOUNT_PHOTOS)];
    gfx_circle(s, cx, cy + 2, r, RGBA(0, 0, 0, 60));
    gfx_round_rect_grad(s, cx - r, cy - r, 2 * r, 2 * r, r, color_lighten(c, 40), c);
    if (selected) gfx_circle_stroke(s, cx, cy, r + 4, 3, RGBA(255, 255, 255, 220));
    char ini[8] = {0};
    int k = 0;
    const char *p = name;
    ini[k++] = (char)toupper((u8)*p);
    for (; *p && k < 2; p++) if (*p == ' ' && p[1]) ini[k++] = (char)toupper((u8)p[1]);
    text_draw_center(s, font_get(FONT_SEMIBOLD), r * 0.8f, rect_make((int)(cx - r), (int)(cy - r), (int)(2 * r), (int)(2 * r)), RGB(255, 255, 255), ini);
}

static void account_at(int i, char *name, usize nc, char *full, usize fc, bool *haspw) {
    bool admin;
    name[0] = full[0] = 0;
    *haspw = false;
    account_get(i, name, nc, full, fc, &admin, haspw);
    if (!full[0]) strncpy(full, name, fc - 1);
}

/* janela = true no boot e ao encerrar a sessão (janela de início de sessão, com Reiniciar/Desligar);
 * false quando só bloqueia a tela (sem botões, como no macOS) */
static bool janela;
/* janela com várias contas: primeiro só as fotos lado a lado; ao escolher uma, fica só ela com a senha */
static bool escolhendo;

static void show(bool jan) {
    active = true;
    janela = jan;
    escolhendo = jan && account_count() > 1;
    if (bg) { surface_free(bg); bg = NULL; }
    pw[0] = 0; caret = 0; msg[0] = 0;
    sel = 0;
    for (int i = 0; i < account_count(); i++) {
        char n[64], f[96];
        bool hp;
        account_at(i, n, sizeof n, f, sizeof f, &hp);
        if (!strcmp(n, account_current())) sel = i;
    }
    blink0 = timer_ticks();
    wm_damage_all();
}

void login_show(void) { show(false); }

/* no boot: pede senha se alguma conta tiver senha; senão entra direto na conta padrão */
void login_boot(void) {
    bool any = false;
    for (int i = 0; i < account_count(); i++) {
        char n[64], f[96];
        bool hp;
        account_at(i, n, sizeof n, f, sizeof f, &hp);
        if (hp) any = true;
    }
    /* sem Visitante (sistema instalado / live persistente) a sessão NUNCA começa sem senha */
    if (any || account_count() > 1 || !sysstate_guest_allowed()) show(true);
}

static void finish_login(const char *name) {
    account_set_current(name);
    active = false;
    pw[0] = 0;
    if (bg) { surface_free(bg); bg = NULL; }
    char m[128];
    snprintf(m, sizeof m, "%s, %s", tr(S_WELCOME_TITLE), account_fullname());
    notify(m, tr(S_LOGIN_WELCOME));
    sound_startup_chime();
    wm_damage_all();
}

static void try_login(void) {
    char n[64], f[96];
    bool hp;
    account_at(sel, n, sizeof n, f, sizeof f, &hp);
    if (account_verify(n, pw)) { senhas_sessao_abrir(n, pw); finish_login(n); return; }   /* cofre do Senhas da sessão */
    shake_until = timer_ticks() + 450;
    snprintf(msg, sizeof msg, "%s", tr(S_LOGIN_BAD));
    pw[0] = 0; caret = 0;
    sound_alert();
    wm_damage_all();
}

/* encerra a sessão: fecha os apps (salvando o que for possível) e volta à janela de login */
void login_logout(void) {
    for (int i = 0; i < apps_count(); i++) {
        app_t *a = apps_get(i);
        if (a->running && strcmp(a->exec, "arquivos")) app_quit(a);
    }
    wm_close_app(apps_find("arquivos"));
    show(true);
}

/* Geometria da tela, em proporções da tela de bloqueio do macOS (medidas numa captura de 1200 x 775):
 * data a 10,7% da altura, hora logo abaixo, foto a 82%, nome a 87% e o campo de senha a 91%.
 * k escala tudo pela largura; na janela de início de sessão o bloco do usuário sobe para dar lugar aos botões. */
typedef struct {
    int W, H;
    float k, cx;
    float date_cy, date_sz, time_cy, time_sz;
    float av_cy, av_r, name_cy, name_sz;
    int fx, fy, fw, fh;
    int py;                      /* centro dos botões Reiniciar/Desligar (só na janela de início de sessão) */
} lay_t;

static lay_t layout(void) {
    lay_t L;
    L.W = SW_(); L.H = SH_();
    L.k = CLAMP(L.W / 1200.0f, 0.85f, 1.45f);
    L.cx = L.W / 2.0f;
    L.date_sz = 19 * L.k;
    L.date_cy = L.H * 0.107f;
    L.time_sz = (g_aj.relogio_grande ? 94 : 58) * L.k;
    L.time_cy = L.date_cy + L.date_sz * 0.55f + L.time_sz * 0.52f;
    float up = janela ? 64 * L.k : 0;
    L.av_cy = L.H * 0.822f - up;
    L.av_r = 19 * L.k;
    L.name_cy = L.H * 0.872f - up;
    L.name_sz = 12.5f * L.k;
    L.fw = (int)(132 * L.k); L.fh = (int)(23 * L.k);
    {   /* a cápsula cresce se o texto de dica não couber (conta sem senha: "Tecle Return para entrar") */
        char n[64], f[96];
        bool hp;
        account_at(sel, n, sizeof n, f, sizeof f, &hp);
        int need = text_width(font_get(FONT_REGULAR), 11.5f * L.k, hp ? tr(S_LOGIN_PW) : tr(S_LOGIN_ENTER)) + (int)(25 * L.k) + L.fh;
        if (need > L.fw) L.fw = need;
    }
    L.fx = (int)(L.cx - L.fw / 2.0f);
    L.fy = (int)(L.H * 0.911f - up - L.fh / 2.0f);
    L.py = (int)(L.H - 52 * L.k);
    return L;
}

/* x da foto da conta i na fileira da janela de início de sessão */
static float user_x(const lay_t *L, int i, int n) { return L->cx + (i - (n - 1) / 2.0f) * 104 * L->k; }

/* texto com uma sombra bem leve, como o branco sobre a foto no macOS */
static void text_sombra(surface_t *s, font_t *f, float sz, rect_t r, u32 c, const char *t) {
    text_draw_center(s, f, sz, rect_make(r.x, r.y + 1, r.w, r.h), RGBA(0, 0, 0, 45), t);
    text_draw_center(s, f, sz, r, c, t);
}

/* teclado pequeno: contorno arredondado com duas fileiras de teclas e a barra de espaço */
static void glyph_teclado(surface_t *s, float x, float y, float w, float h, u32 c) {
    gfx_round_rect_stroke(s, x + 0.5f, y + 0.5f, w - 1, h - 1, 2, 1, c);
    float kx = x + 2.5f, kw = (w - 5) / 6.0f;
    for (int r = 0; r < 2; r++)
        for (int i = 0; i < 6; i++) gfx_fill(s, (int)(kx + i * kw + kw * 0.25f), (int)(y + 2.5f + r * 2.5f), 1, 1, c);
    gfx_fill(s, (int)(x + w * 0.3f), (int)(y + h - 3.5f), (int)(w * 0.4f), 1, c);
}

/* bateria do canto: contorno, carga proporcional e o polo à direita */
static void glyph_bateria(surface_t *s, float x, float y, const battery_status_t *b, u32 c) {
    float w = 22, h = 11;
    gfx_round_rect_stroke(s, x + 0.5f, y + 0.5f, w - 1, h - 1, 3, 1, WITH_ALPHA(c, 150));
    gfx_round_rect(s, x + w + 0.5f, y + 3.5f, 1.5f, 4, 0.75f, WITH_ALPHA(c, 150));
    float fw = (w - 4) * CLAMP(b->percent, 0, 100) / 100.0f;
    u32 fill = b->percent < 20 && !b->charging ? RGB(255, 59, 48) : c;
    if (fw > 0.5f) gfx_round_rect(s, x + 2, y + 2, MAX(2.0f, fw), h - 4, 1.5f, fill);
}

/* canto superior direito, da direita para a esquerda: Wi-Fi, bateria (se houver) e a fonte de entrada */
static void status_canto(surface_t *s, const lay_t *L) {
    u32 c = RGBA(255, 255, 255, 235);
    font_t *fm = font_get(FONT_MEDIUM);
    int cy = 13, x = L->W - 18;
    x -= 16;
    if (net_link_up()) glyph_wifi(s, x, cy - 9, 16, c, 3);
    else glyph_wifi(s, x, cy - 9, 16, WITH_ALPHA(c, 110), 0);
    battery_status_t b;
    battery_status(&b);
    if (b.present) {
        x -= 36;
        glyph_bateria(s, x, cy - 5.5f, &b, c);
    }
    x -= 26;
    glyph_teclado(s, x, cy - 5, 17, 11, c);
    const char *kb = g_kbd_layout == 1 ? (g_lang == LANG_EN ? "U.S." : "EUA") : (g_lang == LANG_EN ? "Brazilian" : "Brasileiro");
    int tw = text_width(fm, 12, kb);
    x -= tw + 5;
    text_draw(s, fm, 12, x, cy + 4, c, kb);
}

static void botoes(surface_t *s, const lay_t *Lp) {
    lay_t L = *Lp;
    int W = L.W;
    font_t *fr = font_get(FONT_REGULAR);
    /* janela de início de sessão: Reiniciar e Desligar no rodapé; a tela bloqueada não mostra botões */
    if (janela) {
        int py = L.py, d = (int)(64 * L.k);
        float br = 15 * L.k;
        gfx_circle(s, W / 2 - d, py, br, RGBA(255, 255, 255, 46));
        int gs = (int)(20 * L.k);
        glyph_reload(s, W / 2 - d - gs / 2, py - gs / 2, gs, RGB(255, 255, 255));
        gfx_circle(s, W / 2 + d, py, br, RGBA(255, 255, 255, 46));
        gfx_ring_arc(s, W / 2 + d, py + 1, 7 * L.k, 1.8f, 0.6f, 2 * PI_F - 0.6f, RGB(255, 255, 255));
        gfx_line(s, W / 2 + d, py - 9 * L.k, W / 2 + d, py + 1, 1.8f, RGB(255, 255, 255));
        int lw = (int)(100 * L.k), lh = (int)(16 * L.k), ly = py + (int)(br + 5 * L.k);
        text_sombra(s, fr, 11 * L.k, rect_make(W / 2 - d - lw / 2, ly, lw, lh), RGBA(255, 255, 255, 210), tr(S_LOGIN_RESTART));
        text_sombra(s, fr, 11 * L.k, rect_make(W / 2 + d - lw / 2, ly, lw, lh), RGBA(255, 255, 255, 210), tr(S_LOGIN_SHUTDOWN));
    }
}

void login_draw(surface_t *s) {
    if (!active) return;
    lay_t L = layout();
    int W = L.W, H = L.H;
    if (!bg) {
        /* o papel de parede nítido, como no macOS: só um degradê discreto no alto e embaixo para o texto */
        bg = surface_new(W, H);
        desktop_draw_wallpaper(bg, rect_make(0, 0, W, H));
        gfx_grad_v(bg, 0, 0, W, (int)(H * 0.34f), RGBA(0, 0, 0, 38), RGBA(0, 0, 0, 0));
        gfx_grad_v(bg, 0, (int)(H * 0.70f), W, H - (int)(H * 0.70f), RGBA(0, 0, 0, 0), RGBA(0, 0, 0, 34));
    }
    gfx_blit_rect(s, bg, s->clip, s->clip.x, s->clip.y);
    status_canto(s, &L);

    datetime_t dt;
    rtc_now(&dt);
    char t[64];
    /* "Terça-feira, 13 de fevereiro" em cima; a hora grande logo abaixo ("09:41"; em inglês, "9:41") */
    if (g_lang == LANG_EN) snprintf(t, sizeof t, "%s, %s %d", i18n_weekday(dt.weekday), i18n_month(dt.month), dt.day);
    else snprintf(t, sizeof t, "%s, %d de %s", i18n_weekday(dt.weekday), dt.day, i18n_month(dt.month));
    t[0] = (char)toupper((u8)t[0]);
    int dh = (int)(L.date_sz * 1.6f);
    text_sombra(s, font_get(FONT_SEMIBOLD), L.date_sz, rect_make(0, (int)(L.date_cy - dh / 2), W, dh), RGBA(255, 255, 255, 225), t);
    if (g_lang == LANG_EN) snprintf(t, sizeof t, "%d:%02d", dt.hour % 12 ? dt.hour % 12 : 12, dt.minute);
    else snprintf(t, sizeof t, "%02d:%02d", dt.hour, dt.minute);
    int th = (int)(L.time_sz * 1.3f);
    rect_t tr_ = rect_make(0, (int)(L.time_cy - th / 2 + L.time_sz * 0.08f), W, th);
    text_draw_center(s, font_get(FONT_BOLD), L.time_sz, rect_make(0, tr_.y + 2, W, th), RGBA(0, 0, 0, 30), t);
    text_draw_center(s, font_get(FONT_BOLD), L.time_sz, tr_, RGBA(255, 255, 255, 222), t);
    /* Ajustes > Tela Bloqueada: mensagem opcional, logo acima do usuário */
    if (g_aj.msg_bloqueio_on && g_aj.msg_bloqueio[0])
        text_sombra(s, font_get(FONT_MEDIUM), 13 * L.k, rect_make(0, (int)(L.av_cy - L.av_r - 44 * L.k), W, (int)(20 * L.k)), RGBA(255, 255, 255, 220), g_aj.msg_bloqueio);

    int n = account_count();
    char name[64], full[96];
    bool haspw;
    account_at(sel, name, sizeof name, full, sizeof full, &haspw);
    int shake = 0;
    if (timer_ticks() < shake_until) shake = (int)(fsin((shake_until - timer_ticks()) / 25.0f) * 10);

    /* usuário embaixo: foto pequena, nome e a cápsula da senha. Na janela de início de sessão com várias
     * contas, primeiro só as fotos lado a lado (sem campo); escolhida uma, ela fica sozinha no centro com a senha.
     * A tela bloqueada mostra só a dona da sessão. */
    font_t *fr = font_get(FONT_REGULAR);
    int nw = (int)(110 * L.k);
    if (escolhendo) {
        for (int i = 0; i < n; i++) {
            char nn[64], ff[96];
            bool hp;
            account_at(i, nn, sizeof nn, ff, sizeof ff, &hp);
            int ax = (int)user_x(&L, i, n);
            avatar(s, ax, L.av_cy, L.av_r, ff, false, nn);
            gfx_circle_stroke(s, ax, L.av_cy, L.av_r + 0.5f, 1, RGBA(255, 255, 255, 110));
            if (i == sel) gfx_circle_stroke(s, ax, L.av_cy, L.av_r + 4 * L.k, 2, RGBA(255, 255, 255, 200));   /* foco do teclado */
            text_sombra(s, font_get(FONT_SEMIBOLD), L.name_sz, rect_make(ax - nw / 2, (int)(L.name_cy - 10 * L.k), nw, (int)(20 * L.k)), RGB(255, 255, 255), ff);
        }
        if (janela) botoes(s, &L);
        return;
    }
    int ux = (int)L.cx;
    avatar(s, ux, L.av_cy, L.av_r, full, false, name);
    gfx_circle_stroke(s, ux, L.av_cy, L.av_r + 0.5f, 1, RGBA(255, 255, 255, 110));
    text_sombra(s, font_get(FONT_SEMIBOLD), L.name_sz, rect_make(0, (int)(L.name_cy - 10 * L.k), W, (int)(20 * L.k)), RGB(255, 255, 255), full);

    int fx = L.fx + shake, fy = L.fy, fw = L.fw, fh = L.fh;
    float rr = fh / 2.0f;
    gfx_glass(s, fx, fy, fw, fh, rr, &G[GLASS_CLEAR]);
    gfx_round_rect(s, fx, fy, fw, fh, rr, RGBA(255, 255, 255, 70));
    gfx_round_rect_stroke(s, fx + 0.5f, fy + 0.5f, fw - 1, fh - 1, rr - 0.5f, 1, RGBA(255, 255, 255, 60));
    float ts = 11.5f * L.k;
    int pad = (int)(11 * L.k);
    int asc = text_ascent(fr, ts), desc = text_descent(fr, ts);
    int base = fy + (fh - (asc + desc)) / 2 + asc;
    bool pisca = ((timer_ticks() - blink0) / 530) % 2 == 0;
    int dots = (int)strlen(pw);
    float dr = 2.6f * L.k, dsp = 8.5f * L.k;
    int maxd = (int)((fw - 2 * pad - fh) / dsp);
    int nd = MIN(dots, maxd);
    for (int i = 0; i < nd; i++) gfx_circle(s, fx + pad + dr + i * dsp, fy + fh / 2.0f, dr, RGB(255, 255, 255));
    int carx = dots ? (int)(fx + pad + nd * dsp + 1) : fx + pad;
    if (pisca) gfx_fill(s, carx, fy + (int)(5 * L.k), 1, fh - (int)(10 * L.k), RGBA(255, 255, 255, 235));
    if (!dots) text_draw(s, fr, ts, fx + pad + 3, base, RGBA(255, 255, 255, 175), haspw ? tr(S_LOGIN_PW) : tr(S_LOGIN_ENTER));
    /* seta para entrar, dentro da cápsula, só com algo digitado (ou conta sem senha) */
    if (pw[0] || !haspw) {
        float ar = rr - 3, ax = fx + fw - rr, ay = fy + rr;
        gfx_circle(s, ax, ay, ar, RGBA(255, 255, 255, 85));
        int gs = (int)(ar * 1.3f);
        glyph_chevron(s, (int)(ax - gs / 2.0f + 1), (int)(ay - gs / 2.0f), gs, RGB(255, 255, 255), 0);
    }
    int my = fy + fh + (int)(8 * L.k);
    if (msg[0]) text_sombra(s, fr, 12 * L.k, rect_make(fx - 60, my, fw + 120, (int)(18 * L.k)), RGBA(255, 255, 255, 235), msg);
    else if (verifying) text_sombra(s, fr, 12 * L.k, rect_make(fx - 60, my, fw + 120, (int)(18 * L.k)), RGBA(255, 255, 255, 200), tr(S_LOGIN_VERIFY));

    if (janela) botoes(s, &L);
}

bool login_handle_event(input_event_t *e) {
    if (!active) return false;
    static int lastb;
    if (e->type == EV_KEY_DOWN) {
        int len = (int)strlen(pw);
        if (escolhendo) {                 /* lista de contas: setas escolhem, Return abre a senha */
            if (e->key == KEY_LEFT && sel > 0) sel--;
            else if (e->key == KEY_RIGHT && sel < account_count() - 1) sel++;
            else if (e->key == KEY_ENTER || e->key == ' ') { escolhendo = false; pw[0] = 0; msg[0] = 0; }
        }
        else if (e->key == KEY_ENTER) try_login();
        else if (e->key == KEY_BACKSPACE) { if (len) pw[utf8_prev(pw, len)] = 0; msg[0] = 0; }
        else if (e->key == KEY_ESC) {     /* Esc com a senha vazia volta à lista de contas */
            if (!pw[0] && janela && account_count() > 1) escolhendo = true;
            pw[0] = 0; msg[0] = 0;
        }
        else if (e->key >= 32 && e->key < 0x100 && len < 60) {
            crypto_rng_add_entropy(&e->key, sizeof e->key); len += utf8_encode((u32)e->key, pw + len); pw[len] = 0; msg[0] = 0; }
        blink0 = timer_ticks();
        wm_damage_all();
        return true;
    }
    if (e->type == EV_MOUSE) {
        int x = e->dx, y = e->dy;
        bool lp = (e->buttons & 1) && !(lastb & 1);
        lastb = e->buttons;
        if (lp) {
            lay_t L = layout();
            int W = L.W;
            int n = account_count();
            if (escolhendo) {
                int bw = (int)(96 * L.k), top = (int)(L.av_cy - L.av_r - 4), bh = (int)(L.name_cy + 12 * L.k) - top;
                for (int i = 0; i < n; i++)
                    if (rect_contains(rect_make((int)user_x(&L, i, n) - bw / 2, top, bw, bh), x, y)) { sel = i; escolhendo = false; pw[0] = 0; msg[0] = 0; }
            } else {
                if (rect_contains(rect_make(L.fx + L.fw - L.fh, L.fy, L.fh, L.fh), x, y)) try_login();
            }
            if (janela) {
                int d = (int)(64 * L.k), hw = (int)(40 * L.k), hh = (int)(56 * L.k), py = L.py - (int)(20 * L.k);
                if (rect_contains(rect_make(W / 2 - d - hw / 2, py, hw, hh), x, y)) acpi_reboot();
                if (rect_contains(rect_make(W / 2 + d - hw / 2, py, hw, hh), x, y)) acpi_poweroff();
            }
            wm_damage_all();
        }
        return true;
    }
    return true;
}

void login_tick(void) {
    if (!active) return;
    static u64 last;
    u64 now = timer_ticks();
    if (now - last > 250 || now < shake_until) { last = now; wm_damage_all(); }
}
