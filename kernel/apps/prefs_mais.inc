/* mOS — painéis dos Ajustes do Sistema acrescentados para completar a barra lateral no desenho do macOS:
 * VPN, Foco, Tempo de Uso, Acessibilidade, Central de Controle, Busca, Bateria, Tela Bloqueada, Senha de Início
 * de Sessão, Contas de Internet, Mouse, Trackpad, Impressoras e Scanners e, em Geral, AirDrop e Handoff,
 * Compartilhamento, Time Machine, Gerenciamento de Dispositivos e Transferir ou Redefinir.
 *
 * Regra destes painéis: o controle muda o sistema (o efeito está em include/ajustes.h) ou o painel diz com
 * todas as letras que a função ainda não existe no mOS. Nada de chave que não faz nada sem aviso.
 * Incluído por prefs.c (usa os construtores de formulário de lá). */
#include "ajustes.h"
#include "power.h"
#include "pm.h"

/* ids próprios: UI_ID é __LINE__, e as linhas deste arquivo coincidiriam com as de prefs.c */
#define ID (20000 + __LINE__)

static void aj_mudou(void) { ajustes_save(); wm_damage_all(); }

/* chave numa linha que grava os ajustes ao mudar */
static void aj_switch(int id, rect_t g, int i, const char *label, bool *v) {
    if (row_switch(id, row(g, i, label), v, true)) aj_mudou();
}

/* menu de minutos ("Nunca", 1, 2, 5...) numa linha; devolve o novo valor */
static int aj_minutos(int id, rect_t r, int atual) {
    static const int mins[] = {0, 1, 2, 5, 10, 15, 30, 60};
    static const char *nomes[] = {"Nunca", "Após 1 minuto", "Após 2 minutos", "Após 5 minutos", "Após 10 minutos",
                                  "Após 15 minutos", "Após 30 minutos", "Após 1 hora"};
    int sel = 0;
    for (int i = 0; i < 8; i++) if (mins[i] == atual) sel = i;
    int ns = ui_popup_inline(U, id, r, nomes, 8, sel);
    return ns >= 0 && ns < 8 ? mins[ns] : atual;
}

static void fmt_dur(u32 seg, char *o, usize n) {
    if (seg >= 3600) snprintf(o, n, "%u h %u min", seg / 3600, (seg % 3600) / 60);
    else if (seg >= 60) snprintf(o, n, "%u min", seg / 60);
    else snprintf(o, n, "%u s", seg);
}

/* ================================================================== VPN */
typedef struct { char nome[48], tipo[16], servidor[96], conta[64]; } vpn_t;
#define VPN_MAX 8
#define VPN_FILE "/Sistema/Biblioteca/Preferencias/com.mos.vpn.cfg"
static vpn_t vpns[VPN_MAX];
static int nvpn = -1;

static void vpn_load(void) {
    nvpn = 0;
    vnode_t *v = vfs_lookup(VPN_FILE);
    if (!v || v->dir || !v->data || v->size > 4096) return;
    char t[4100];
    memcpy(t, v->data, v->size);
    t[v->size] = 0;
    for (char *l = t; l && *l && nvpn < VPN_MAX;) {
        char *nl = strchr(l, '\n');
        if (nl) *nl = 0;
        char *f[4] = {l, 0, 0, 0};
        for (int k = 1; k < 4 && f[k - 1]; k++) { char *tab = strchr(f[k - 1], '\t'); if (tab) { *tab = 0; f[k] = tab + 1; } }
        if (f[3]) {
            vpn_t *p = &vpns[nvpn++];
            snprintf(p->nome, sizeof p->nome, "%s", f[0]); snprintf(p->tipo, sizeof p->tipo, "%s", f[1]);
            snprintf(p->servidor, sizeof p->servidor, "%s", f[2]); snprintf(p->conta, sizeof p->conta, "%s", f[3]);
        }
        l = nl ? nl + 1 : NULL;
    }
}
static void vpn_save(void) {
    char b[VPN_MAX * 240];
    int n = 0;
    for (int i = 0; i < nvpn; i++) n += snprintf(b + n, sizeof b - n, "%s\t%s\t%s\t%s\n", vpns[i].nome, vpns[i].tipo, vpns[i].servidor, vpns[i].conta);
    vfs_mkdir("/Sistema/Biblioteca/Preferencias");
    vfs_write_file(VPN_FILE, b, (usize)n);
}

static void vpn_icon_cb(int x, int y, void *ctx) { (void)ctx; pane_icon(U->s, P_VPN, x, y, 26); }

static void paint_vpn(void) {
    if (nvpn < 0) vpn_load();
    hero(P_VPN, "Uma rede privada virtual cria um túnel cifrado até outra rede.", NULL, 0);
    static bool novo;
    static char nome[48], servidor[96], conta[64];
    static int tipo;
    static const char *tipos[] = {"IKEv2", "WireGuard", "L2TP sobre IPSec"};
    if (nvpn) {
        rect_t g = group(nvpn);
        for (int i = 0; i < nvpn; i++) {
            char sub[160];
            snprintf(sub, sizeof sub, "%s · %s · Não Conectado", vpns[i].tipo, vpns[i].servidor);
            icon_row(ID + 3000 * (i + 1), g, i, vpn_icon_cb, NULL, vpns[i].nome, sub, false);
            rect_t r = rect_make(g.x + 4, g.y + 6 + i * RH, g.w - 8, RH);
            if (row_button(ID + 3000 * (i + 1) + 1, r, "Apagar", false)) {
                memmove(&vpns[i], &vpns[i + 1], sizeof(vpn_t) * (nvpn - i - 1));
                nvpn--;
                vpn_save();
                break;
            }
        }
    }
    if (!novo) {
        rect_t g = group(1);
        if (row_button(ID, row(g, 0, nvpn ? "Outra configuração" : "Nenhuma VPN configurada"), "Adicionar Configuração de VPN…", false)) {
            novo = true;
            nome[0] = servidor[0] = conta[0] = 0;
            tipo = 0;
        }
    } else {
        section("Nova configuração de VPN");
        rect_t g = group(4);
        tipo = ui_popup_inline(U, ID, row(g, 0, "Tipo"), tipos, 3, tipo);
        rect_t r = row(g, 1, "Nome");
        ui_textfield(U, ID, rect_make(r.x + r.w - 280, r.y + 7, 280, 26), nome, sizeof nome, "Trabalho");
        r = row(g, 2, "Servidor");
        ui_textfield(U, ID, rect_make(r.x + r.w - 280, r.y + 7, 280, 26), servidor, sizeof servidor, "vpn.exemplo.com");
        r = row(g, 3, "Conta");
        ui_textfield(U, ID, rect_make(r.x + r.w - 280, r.y + 7, 280, 26), conta, sizeof conta, "usuário");
        rect_t ga = group(1);
        rect_t ra = row(ga, 0, NULL);
        if (ui_button(U, ID, rect_make(ra.x + ra.w - 196, ra.y + 7, 90, 26), "Cancelar", false)) novo = false;
        bool ok = nome[0] && servidor[0] && nvpn < VPN_MAX;
        if (ui_button_style(U, ID, rect_make(ra.x + ra.w - 96, ra.y + 7, 96, 26), "Criar", BTN_FILLED, ok, NULL)) {
            vpn_t *p = &vpns[nvpn++];
            snprintf(p->nome, sizeof p->nome, "%s", nome); snprintf(p->tipo, sizeof p->tipo, "%s", tipos[tipo]);
            snprintf(p->servidor, sizeof p->servidor, "%s", servidor); snprintf(p->conta, sizeof p->conta, "%s", conta[0] ? conta : "—");
            vpn_save();
            novo = false;
        }
    }
    footnote("O mOS ainda não tem cliente de VPN: a configuração fica salva, mas o túnel não é aberto.", 0);
}

/* ================================================================== Foco */
static void paint_foco(void) {
    extern int g_focus_mode;
    hero(P_FOCO, "Silencie as notificações quando precisar se concentrar. O Foco escolhido aparece na barra de menus.", NULL, 0);
    static const char *modos[] = {"Não Perturbe", "Pessoal", "Trabalho", "Dormir"};
    static const char *desc[] = {"Silencia todas as notificações", "Para o tempo livre", "Para o expediente", "Para a noite"};
    rect_t g = group(4);
    for (int i = 0; i < 4; i++) {
        int m = i + 1;
        bool on = g_focus_mode == m;
        icon_row(ID + 3000 * (i + 1), g, i, NULL, NULL, modos[i], on ? "Ativado" : desc[i], false);
        rect_t r = rect_make(g.x + 4, g.y + 6 + i * RH, g.w - 8, RH);
        if (row_switch(ID + 3000 * (i + 1) + 1, r, &on, true)) {
            g_focus_mode = on ? m : 0;
            g_notify_dnd = g_focus_mode != 0;
            wm_damage_all();
        }
    }
    section("Agendamento");
    rect_t g2 = group(3);
    aj_switch(ID, g2, 0, "Ativar \"Dormir\" automaticamente", &g_aj.dormir_agendado);
    static const char *horas[24] = {"0:00", "1:00", "2:00", "3:00", "4:00", "5:00", "6:00", "7:00", "8:00", "9:00", "10:00", "11:00",
                                    "12:00", "13:00", "14:00", "15:00", "16:00", "17:00", "18:00", "19:00", "20:00", "21:00", "22:00", "23:00"};
    int a = ui_popup_inline(U, ID, row(g2, 1, "Início"), horas, 24, g_aj.dormir_ini);
    int b = ui_popup_inline(U, ID, row(g2, 2, "Fim"), horas, 24, g_aj.dormir_fim);
    if (a != g_aj.dormir_ini || b != g_aj.dormir_fim) { g_aj.dormir_ini = a; g_aj.dormir_fim = b; aj_mudou(); }
    footnote("Com qualquer Foco ativo, as notificações vão para o Console sem aparecer na tela. O agendamento liga o "
             "\"Dormir\" no início do horário e desliga no fim, se ninguém tiver trocado de Foco no meio.", 0);
}

/* ================================================================== Tempo de Uso */
static void paint_tempouso(void) {
    if (hero(P_TEMPOUSO, "Veja quanto tempo você passa em cada app hoje.", &g_aj.tempo_uso, ID)) ajustes_save();
    if (!g_aj.tempo_uso) { footnote("Com o Tempo de Uso desligado, nada é contado.", 0); return; }
    char t[48];
    u32 total = ajustes_uso_total();
    fmt_dur(total, t, sizeof t);
    rect_t g = rect_make(X0, Y, W0, 84);
    ui_group_box(U, g);
    text_draw(U->s, F(FONT_REGULAR), 12, g.x + 20, g.y + 26, T.text2, "Hoje");
    text_draw(U->s, F(FONT_BOLD), 26, g.x + 20, g.y + 60, T.text, t);
    Y += g.h + 16;
    int n = ajustes_uso_n();
    if (n) {
        section("Apps mais usados");
        int nm = MIN(n, 10);
        rect_t gl = group(nm);
        const char *nome0;
        u32 max = 1;
        ajustes_uso(0, &nome0, &max);
        for (int i = 0; i < nm; i++) {
            const char *nome;
            u32 seg;
            ajustes_uso(i, &nome, &seg);
            rect_t r = row(gl, i, NULL);
            text_draw_ellipsis(U->s, F(FONT_REGULAR), 13, r.x, r.y + RH / 2 + 5, 170, T.text, nome);
            fmt_dur(seg, t, sizeof t);
            row_value(r, t);
            usage_bar(rect_make(r.x + 180, r.y + RH / 2 - 3, MAX(10, r.w - 290), 6), (float)seg / (float)MAX(max, 1u), T.accent);
        }
    } else footnote("Ainda não há uso registrado hoje.", 0);
    rect_t ga = group(1);
    if (row_button(ID, row(ga, 0, "Dados de hoje"), "Apagar Dados de Uso", false)) ajustes_uso_zerar();
    footnote("Conta o app da janela em foco, segundo a segundo, só enquanto há alguém usando o computador (até 2 minutos "
             "sem tocar no teclado ou no mouse). Os dados ficam neste computador e recomeçam a cada dia.", 0);
}

/* ================================================================== Acessibilidade */
static void paint_acess(void) {
    hero(P_ACESS, "Ajuste a tela e o movimento para facilitar o uso do computador.", NULL, 0);
    section("Visão");
    rect_t g = group(3);
    if (row_switch(ID, row(g, 0, "Aumentar contraste"), &g_aj.aumentar_contraste, true)) { ajustes_aplicar_acess(); redraw_all(); ajustes_save(); }
    if (row_switch(ID, row(g, 1, "Reduzir transparência"), &g_aj.reduzir_transparencia, true)) { ajustes_aplicar_acess(); redraw_all(); ajustes_save(); }
    if (row_switch(ID, row(g, 2, "Reduzir movimento"), &g_aj.reduzir_movimento, true)) aj_mudou();
    footnote("Aumentar contraste reforça textos secundários, separadores e bordas. Reduzir transparência deixa o vidro "
             "(Dock, menus, barra lateral) opaco. Reduzir movimento faz abrir, fechar e minimizar janelas sem animação.", 0);
    section("Motor");
    rect_t g2 = group(2);
    if (row_button(ID, row(g2, 0, "Ponteiro e rolagem"), "Mouse…", false)) go(P_MOUSE, true);
    if (row_button(ID, row(g2, 1, "Layout e atalhos"), "Teclado…", false)) go(P_TECLADO, true);
}

/* ================================================================== Central de Controle */
static void paint_cc(void) {
    hero(P_CC, "Escolha o que aparece na barra de menus. A Central de Controle abre pelo ícone de chaves ou pela tecla F3.", NULL, 0);
    section("Barra de menus");
    rect_t g = group(6);
    aj_switch(ID, g, 0, "Wi-Fi e Rede", &g_aj.barra_rede);
    aj_switch(ID, g, 1, "Bluetooth", &g_aj.barra_bt);
    aj_switch(ID, g, 2, "Foco (quando ativo)", &g_aj.barra_foco);
    aj_switch(ID, g, 3, "Spotlight", &g_aj.barra_busca);
    aj_switch(ID, g, 4, "Bateria", &g_aj.barra_bateria);
    aj_switch(ID, g, 5, "Mostrar porcentagem da bateria", &g_aj.bateria_pct);
    battery_status_t b;
    battery_status(&b);
    if (!b.present) footnote("Este computador não informa bateria: o ícone não aparece de qualquer forma.", 0);
    section("Relógio");
    rect_t g2 = group(3);
    aj_switch(ID, g2, 0, "Mostrar a data", &g_aj.relogio_data);
    aj_switch(ID, g2, 1, "Usar relógio de 24 horas", &g_aj.relogio_24h);
    aj_switch(ID, g2, 2, "Mostrar os segundos", &g_aj.relogio_segundos);
    footnote("Em telas estreitas a barra encurta a data primeiro, como no Mac.", 0);
}

/* ================================================================== Busca */
static void paint_busca(void) {
    hero(P_BUSCA, "O Spotlight (⌘ Espaço) encontra apps, documentos e faz contas. Escolha o que entra nos resultados.", NULL, 0);
    section("Resultados da busca");
    rect_t g = group(3);
    aj_switch(ID, g, 0, "Aplicativos", &g_aj.busca_apps);
    aj_switch(ID, g, 1, "Documentos e pastas", &g_aj.busca_docs);
    aj_switch(ID, g, 2, "Calculadora", &g_aj.busca_calc);
    footnote("Documentos são procurados pelo nome nos volumes montados. A calculadora responde a expressões como 12*(3+4).", 0);
    rect_t ga = group(1);
    if (row_button(ID, row(ga, 0, "Experimentar"), "Abrir o Spotlight", false)) desktop_toggle_spotlight();
}

/* ================================================================== Bateria */
static void paint_bateria(void) {
    hero(P_BATERIA, "Nível de carga, fonte de energia e repouso automático.", NULL, 0);
    battery_status_t b;
    battery_status(&b);
    if (b.present) {
        rect_t g = rect_make(X0, Y, W0, 96);
        ui_group_box(U, g);
        char t[64];
        snprintf(t, sizeof t, "%d%%", CLAMP(b.percent, 0, 100));
        text_draw(U->s, F(FONT_BOLD), 28, g.x + 20, g.y + 44, T.text, t);
        u32 col = b.charging ? RGB(52, 199, 89) : b.percent < 20 ? RGB(255, 59, 48) : T.accent;
        usage_bar(rect_make(g.x + 20, g.y + 60, g.w - 40, 10), b.percent / 100.0f, col);
        const char *estado = b.charging ? "Carregando" : b.on_ac ? "Ligado na tomada" : "Usando a bateria";
        text_draw(U->s, F(FONT_REGULAR), 12, g.x + 110, g.y + 40, T.text2, estado);
        Y += g.h + 16;
        rect_t gi = group(3);
        row_value(row(gi, 0, "Fonte de energia"), b.source ? b.source : (b.on_ac ? "Adaptador de Energia" : "Bateria"));
        if (b.minutes_left >= 0) snprintf(t, sizeof t, "%d h %02d min", b.minutes_left / 60, b.minutes_left % 60);
        else snprintf(t, sizeof t, "Calculando…");
        row_value(row(gi, 1, b.charging ? "Tempo até carregar" : "Tempo restante"), t);
        row_value(row(gi, 2, "Leitura"), b.driver ? b.driver : "—");
    } else {
        rect_t g = group(1);
        row_value(row(g, 0, "Fonte de energia"), "Tomada (sem bateria)");
    }
    section("Energia");
    rect_t g2 = group(3);
    int nm = aj_minutos(ID, row(g2, 0, "Repousar quando inativo"), g_aj.repouso_min);
    if (nm != g_aj.repouso_min) { g_aj.repouso_min = nm; aj_mudou(); }
    aj_switch(ID, g2, 1, "Repousar sozinho só usando a bateria", &g_aj.repouso_so_bateria);
    if (row_button(ID, row(g2, 2, "Repouso"), "Repousar Agora", false)) desktop_request_sleep();
    const char *bl = pm_s3_blocker();
    char nota[200];
    snprintf(nota, sizeof nota, "Modo de repouso deste computador: %s. %s", bl ? "s2idle (a tela apaga e a CPU espera)" : "S3 (suspender para a RAM)",
             bl ? bl : "");
    footnote(nota, 0);
}

/* ================================================================== Tela Bloqueada */
static void paint_bloq(void) {
    hero(P_BLOQ, "O que acontece quando você se afasta do computador, e o que a tela de bloqueio mostra.", NULL, 0);
    rect_t g = group(2);
    int nm = aj_minutos(ID, row(g, 0, "Bloquear a tela quando inativo"), g_aj.bloquear_min);
    if (nm != g_aj.bloquear_min) { g_aj.bloquear_min = nm; aj_mudou(); }
    if (row_button(ID, row(g, 1, "Bloquear"), "Bloquear Tela Agora", false)) { extern void login_show(void); login_show(); }
    footnote("A tela de bloqueio é a de início de sessão: para voltar é preciso a senha da conta (contas sem senha entram com Enter).", 0);
    section("Tela de bloqueio");
    rect_t g2 = group(3);
    aj_switch(ID, g2, 0, "Relógio grande", &g_aj.relogio_grande);
    aj_switch(ID, g2, 1, "Mostrar mensagem", &g_aj.msg_bloqueio_on);
    rect_t r = row(g2, 2, "Mensagem");
    char antes[96];
    snprintf(antes, sizeof antes, "%s", g_aj.msg_bloqueio);
    ui_textfield(U, ID, rect_make(r.x + r.w - 300, r.y + 7, 300, 26), g_aj.msg_bloqueio, sizeof g_aj.msg_bloqueio, "Se encontrar, ligue para…");
    if (strcmp(antes, g_aj.msg_bloqueio)) ajustes_save();
    rect_t g3 = group(1);
    if (row_button(ID, row(g3, 0, "Senha da conta"), "Alterar Senha…", false)) go(P_SENHA, true);
}

/* ================================================================== Senha de Início de Sessão */
static void paint_senha(void) {
    hero(P_SENHA, "A senha da sua conta protege a sessão, a tela bloqueada e as mudanças de administrador.", NULL, 0);
    static char atual[64], nova[64], conf[64], msg[128];
    static bool ok;
    rect_t g = group(3);
    rect_t r = row(g, 0, "Senha atual");
    secure_field(U, ID, rect_make(r.x + r.w - 260, r.y + 7, 260, 26), atual, sizeof atual, "obrigatória se houver");
    r = row(g, 1, "Nova senha");
    secure_field(U, ID, rect_make(r.x + r.w - 260, r.y + 7, 260, 26), nova, sizeof nova, "vazia remove a senha");
    r = row(g, 2, "Confirmar");
    secure_field(U, ID, rect_make(r.x + r.w - 260, r.y + 7, 260, 26), conf, sizeof conf, "repita a nova senha");
    rect_t ga = group(1);
    rect_t ra = row(ga, 0, account_fullname());
    if (row_button(ID, ra, "Alterar Senha", true)) {
        if (strcmp(nova, conf)) { snprintf(msg, sizeof msg, "A confirmação não é igual à nova senha."); ok = false; }
        else {
            char err[96] = {0};
            ok = account_set_password(account_current(), atual, nova, err, sizeof err);
            if (ok) senhas_trocar_senha(atual, nova);   /* cofre do Senhas com a chave nova */
            snprintf(msg, sizeof msg, "%s", ok ? (nova[0] ? "Senha alterada." : "Senha removida: a conta entra sem senha.") : (err[0] ? err : "Não foi possível alterar a senha."));
        }
        memset(atual, 0, sizeof atual); memset(nova, 0, sizeof nova); memset(conf, 0, sizeof conf);
    }
    if (msg[0]) footnote(msg, ok ? RGB(52, 160, 89) : RGB(255, 59, 48));
    footnote("Este computador não tem leitor de digital: o início de sessão é sempre por senha.", 0);
}

/* ================================================================== Contas de Internet */
static void contas_icon_cb(int x, int y, void *ctx) { (void)ctx; pane_icon(U->s, P_CONTAS, x, y, 26); }

static void paint_contas(void) {
    hero(P_CONTAS, "Contas de e-mail usadas pelos apps do sistema.", NULL, 0);
    char path[200], nome[64] = "", email[96] = "", imap[96] = "";
    snprintf(path, sizeof path, "%s/Biblioteca/Mail/conta.tsv", CUR_HOME);
    vnode_t *v = vfs_lookup(path);
    if (v && !v->dir && v->data && v->size < 2048) {
        char t[2050];
        memcpy(t, v->data, v->size);
        t[v->size] = 0;
        /* A<TAB>nome<TAB>email<TAB>usuário<TAB>senha<TAB>imap... (formato do Mail; a senha não é lida aqui) */
        char *f[7] = {0};
        int k = 0;
        for (char *p = t; p && k < 7; k++) { f[k] = p; p = strchr(p, '\t'); if (p) *p++ = 0; }
        if (f[0] && !strcmp(f[0], "A") && f[2]) {
            snprintf(nome, sizeof nome, "%s", f[1] ? f[1] : "");
            snprintf(email, sizeof email, "%s", f[2]);
            if (f[5]) snprintf(imap, sizeof imap, "%s", f[5]);
        }
    }
    if (email[0]) {
        rect_t g = group(1);
        char sub[200];
        snprintf(sub, sizeof sub, "Mail · %s", imap[0] ? imap : "IMAP");
        if (icon_row(ID, g, 0, contas_icon_cb, NULL, email, sub, true)) app_launch(apps_find("mail"));
    } else {
        rect_t g = group(1);
        row_value(row(g, 0, "Nenhuma conta"), "");
    }
    rect_t ga = group(1);
    if (row_button(ID, row(ga, 0, email[0] ? "Outra conta" : "Adicionar uma conta de e-mail"), "Adicionar Conta…", false)) app_launch(apps_find("mail"));
    footnote("Funciona com qualquer provedor IMAP/SMTP com TLS. As contas são configuradas no Mail.", 0);
    (void)nome;
}

/* ================================================================== Mouse e Trackpad */
static void ponteiro_controles(bool mostrar_botao) {
    rect_t g = group(mostrar_botao ? 4 : 3);
    rect_t r = row(g, 0, "Velocidade do ponteiro");
    float v = (float)g_aj.vel_ponteiro;
    text_draw(U->s, F(FONT_REGULAR), 11, r.x + r.w - 300, r.y + RH / 2 + 4, T.text2, "Lenta");
    if (ui_slider(U, ID, rect_make(r.x + r.w - 260, r.y + RH / 2 - 10, 210, 20), &v, 1, 10)) {
        int nv = (int)(v + 0.5f);
        if (nv != g_aj.vel_ponteiro) { g_aj.vel_ponteiro = nv; ajustes_save(); }
    }
    text_draw(U->s, F(FONT_REGULAR), 11, r.x + r.w - 40, r.y + RH / 2 + 4, T.text2, "Rápida");
    r = row(g, 1, "Velocidade da rolagem");
    float sv = (float)g_aj.vel_rolagem;
    text_draw(U->s, F(FONT_REGULAR), 11, r.x + r.w - 300, r.y + RH / 2 + 4, T.text2, "Lenta");
    if (ui_slider(U, ID, rect_make(r.x + r.w - 260, r.y + RH / 2 - 10, 210, 20), &sv, 1, 5)) {
        int nv = (int)(sv + 0.5f);
        if (nv != g_aj.vel_rolagem) { g_aj.vel_rolagem = nv; ajustes_save(); }
    }
    text_draw(U->s, F(FONT_REGULAR), 11, r.x + r.w - 40, r.y + RH / 2 + 4, T.text2, "Rápida");
    aj_switch(ID, g, 2, "Rolagem natural", &g_aj.rolagem_natural);
    if (mostrar_botao) aj_switch(ID, g, 3, "Trocar botão principal e secundário", &g_aj.botao_trocado);
}

static void paint_mouse(void) {
    hero(P_MOUSE, "Velocidade do ponteiro, rolagem e botões. Vale para mouse PS/2, USB e Bluetooth.", NULL, 0);
    ponteiro_controles(true);
    footnote("Rolagem natural desligada inverte o sentido da roda. A velocidade não muda o ponteiro de tablets e "
             "máquinas virtuais que enviam posição absoluta (como o tablet USB do QEMU): esses seguem a mão 1:1.", 0);
    section("Teste");
    rect_t g = rect_make(X0, Y, W0, 90);
    ui_group_box(U, g);
    bool dentro = rect_contains(g, U->mx, U->my);
    text_draw_center(U->s, F(FONT_REGULAR), 13, rect_make(g.x, g.y + 26, g.w, 20), T.text2,
                     dentro ? (U->down ? "Clique detectado" : "Clique ou role aqui") : "Passe o ponteiro aqui");
    static int roda;
    if (dentro && U->wheel) roda += U->wheel;
    char t[48];
    snprintf(t, sizeof t, "Rolagem acumulada: %d", roda);
    text_draw_center(U->s, F(FONT_REGULAR), 12, rect_make(g.x, g.y + 52, g.w, 20), T.text3, t);
    Y += g.h + 16;
}

static void paint_trackpad(void) {
    hero(P_TRACKPAD, "Ponteiro, rolagem e clique do trackpad.", NULL, 0);
    ponteiro_controles(false);
    rect_t g = group(1);
    aj_switch(ID, g, 0, "Tocar para clicar", &g_aj.toque_para_clicar);
    footnote("Trackpads aparecem para o mOS como mouse (PS/2 ou USB HID): velocidade e rolagem valem para eles. "
             "Ainda não há driver multitoque, então gestos e o toque para clicar só ficam salvos.", 0);
}

/* ================================================================== Impressoras e Scanners */
static void paint_impressoras(void) {
    hero(P_IMPRESSORAS, "Impressoras e scanners deste computador e da rede.", NULL, 0);
    rect_t g = group(1);
    row_value(row(g, 0, "Impressoras"), "Nenhuma");
    rect_t g2 = group(1);
    ui_button_style(U, ID, rect_make(g2.x + g2.w - 190, g2.y + 13, 176, 26), "Adicionar Impressora…", BTN_GRAY, false, NULL);
    text_draw(U->s, F(FONT_REGULAR), 14, g2.x + 20, g2.y + 31, T.text3, "Adicionar");
    footnote("O mOS ainda não tem sistema de impressão (IPP/AirPrint) nem drivers de scanner. Os apps mostram \"Imprimir\", "
             "mas não há para onde enviar.", 0);
}

/* ================================================================== Geral > AirDrop e Handoff */
static void paint_airdrop(void) {
    section("AirDrop");
    rect_t g = group(1);
    static const char *op[] = {"Ninguém", "Somente Contatos", "Todos por 10 minutos"};
    int n = ui_popup_inline(U, ID, row(g, 0, "Permitir que me encontrem"), op, 3, CLAMP(g_aj.airdrop, 0, 2));
    if (n != g_aj.airdrop) { g_aj.airdrop = n; aj_mudou(); }
    section("Handoff");
    rect_t g2 = group(1);
    aj_switch(ID, g2, 0, "Permitir Handoff entre este computador e seus dispositivos", &g_aj.handoff);
    footnote("Escolha guardada para quando houver transporte: o mOS ainda não fala os protocolos do AirDrop nem do Handoff.", 0);
}

/* ================================================================== Geral > Compartilhamento */
static void paint_compart(void) {
    rect_t g = group(2);
    rect_t r = row(g, 0, "Nome do computador");
    char antes[64];
    snprintf(antes, sizeof antes, "%s", g_aj.nome_pc);
    char ph[96];
    snprintf(ph, sizeof ph, "Computador de %s", account_fullname());
    ui_textfield(U, ID, rect_make(r.x + r.w - 280, r.y + 7, 280, 26), g_aj.nome_pc, sizeof g_aj.nome_pc, ph);
    if (strcmp(antes, g_aj.nome_pc)) ajustes_save();
    /* nome local: minúsculas, espaços viram hífen */
    char local[80];
    int k = 0;
    const char *src = g_aj.nome_pc[0] ? g_aj.nome_pc : "mOS";
    for (const char *p = src; *p && k < 70; p++) {
        char c = *p;
        if (c >= 'A' && c <= 'Z') c += 32;
        if (c == ' ') c = '-';
        if ((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '-') local[k++] = c;
    }
    local[k] = 0;
    strcat(local, ".local");
    row_value(row(g, 1, "Nome na rede local"), local);
    section("Serviços");
    rect_t g2 = group(4);
    static const char *srv[] = {"Compartilhamento de Tela", "Compartilhamento de Arquivos", "Início de Sessão Remoto", "Compartilhamento de Internet"};
    for (int i = 0; i < 4; i++) {
        bool off = false;
        row_switch(ID + 3000 * (i + 1), row(g2, i, srv[i]), &off, false);
    }
    footnote("O nome aparece em Geral > Sobre. Nenhum destes serviços existe ainda no mOS (não há servidor de tela, "
             "SMB/AFP, SSH nem NAT), por isso as chaves ficam desligadas.", 0);
}

/* ================================================================== Geral > Time Machine
 * Backup de verdade, sem o formato da Apple: copia a pasta pessoal para Backups.mOS/<data> num volume gravável
 * montado em /Volumes (FAT/HFS+ em disco). O "último backup" é lido do próprio disco (Backups.mOS/ultimo.txt). */
#define TM_MAX 8
static char tm_vol[TM_MAX][64];
static int tm_nvol, tm_sel;
static char tm_msg[96];

static void tm_listar(void) {
    tm_nvol = 0;
    vnode_t *d = vfs_lookup_dir("/Volumes");
    for (vnode_t *c = d ? d->child : NULL; c && tm_nvol < TM_MAX; c = c->next)
        if (c->name[0] != '.' && vfs_ext_writable(c)) snprintf(tm_vol[tm_nvol++], 64, "%s", c->name);
    if (tm_sel >= tm_nvol) tm_sel = 0;
}

static void tm_ultimo(char *out, int n) {
    char p[128];
    snprintf(p, sizeof p, "/Volumes/%s/Backups.mOS/ultimo.txt", tm_vol[tm_sel]);
    vnode_t *v = vfs_lookup_meta(p);
    i64 k = v ? vfs_read_at(v, 0, out, (u64)n - 1) : -1;
    if (k <= 0) { snprintf(out, n, "Nunca"); return; }
    out[k] = 0;
    for (char *q = out; *q; q++) if (*q == '\n') { *q = 0; break; }
}

static void tm_fazer(void) {
    datetime_t dt;
    rtc_now(&dt);
    char quando[32], dst[160], marca[64], txt[48];
    snprintf(quando, sizeof quando, "%04d-%02d-%02d-%02d%02d%02d", dt.year, dt.month, dt.day, dt.hour, dt.minute, dt.second);
    snprintf(dst, sizeof dst, "/Volumes/%s/Backups.mOS/%s", tm_vol[tm_sel], quando);
    vfs_mkdir(dst);
    bool ok = vfs_copy_tree(account_home(), dst);
    if (ok) {
        snprintf(txt, sizeof txt, "%02d/%02d/%04d %02d:%02d\n", dt.day, dt.month, dt.year, dt.hour, dt.minute);
        snprintf(marca, sizeof marca, "/Volumes/%s/Backups.mOS/ultimo.txt", tm_vol[tm_sel]);
        vfs_write_file(marca, txt, strlen(txt));
        snprintf(tm_msg, sizeof tm_msg, "Backup salvo em Backups.mOS/%s.", quando);
        notify("Time Machine", "Backup concluído.");
    } else snprintf(tm_msg, sizeof tm_msg, "Não foi possível copiar para %s.", tm_vol[tm_sel]);
}

static void paint_timemachine(void) {
    tm_listar();
    rect_t g = group(2);
    if (tm_nvol) {
        const char *it[TM_MAX];
        for (int i = 0; i < tm_nvol; i++) it[i] = tm_vol[i];
        tm_sel = ui_popup_inline(U, ID, row(g, 0, "Disco de backup"), it, tm_nvol, tm_sel);
        char ult[48];
        tm_ultimo(ult, sizeof ult);
        row_value(row(g, 1, "Último backup"), ult);
    } else {
        row_value(row(g, 0, "Disco de backup"), "Nenhum disco gravável");
        row_value(row(g, 1, "Último backup"), "Nunca");
    }
    rect_t g2 = group(1);
    rect_t r = row(g2, 0, "Copiar a pasta pessoal para o disco");
    if (ui_button_style(U, ID, rect_make(r.x + r.w - 170, r.y + 7, 170, 26), "Fazer Backup Agora", BTN_GRAY, tm_nvol > 0, NULL))
        tm_fazer();
    if (tm_msg[0]) footnote(tm_msg, 0);
    footnote("O backup é uma cópia da pasta pessoal em Backups.mOS/<data> no disco escolhido (FAT ou HFS+ gravável, "
             "montado em /Volumes). Ainda não há backups automáticos por hora nem o formato do Time Machine da Apple.", 0);
}

/* ================================================================== Geral > Gerenciamento de Dispositivos */
static void paint_gerenc(void) {
    rect_t g = group(1);
    row_value(row(g, 0, "Perfis de configuração"), "Nenhum");
    footnote("Este computador não é gerenciado por uma organização. O mOS ainda não instala perfis (.mobileconfig).", 0);
}

/* ================================================================== Geral > Transferir ou Redefinir */
static void paint_redefinir(void) {
    static bool pedir;
    rect_t g = group(2);
    if (row_button(ID, row(g, 0, "Ajustes de ponteiro, barra de menus, bloqueio, Busca e acessibilidade"), "Redefinir…", false)) pedir = true;
    if (row_button(ID, row(g, 1, "Dados do Tempo de Uso de hoje"), "Apagar", false)) ajustes_uso_zerar();
    if (pedir) {
        rect_t gc = group(1);
        rect_t r = row(gc, 0, "Voltar estes ajustes ao padrão?");
        if (ui_button(U, ID, rect_make(r.x + r.w - 200, r.y + 7, 90, 26), "Cancelar", false)) pedir = false;
        if (ui_button_style(U, ID, rect_make(r.x + r.w - 100, r.y + 7, 100, 26), "Redefinir", BTN_FILLED_RED, true, NULL)) {
            ajustes_redefinir();
            redraw_all();
            pedir = false;
            notify("Ajustes do Sistema", "Os ajustes voltaram ao padrão.");
        }
    }
    footnote("Redefinir não apaga arquivos, contas, redes Wi-Fi nem apps. Apagar todo o conteúdo do disco é feito pelo instalador.", 0);
    rect_t g2 = group(1);
    if (row_button(ID, row(g2, 0, "Reinstalar ou instalar em outro disco"), "Abrir Instalador…", false)) app_launch(apps_find("instalador"));
}

/* ================================================================== Geral > Preenchimento Automático e Senhas */
static void paint_preench(void) {
    section("Onde suas senhas ficam");
    rect_t g = group(2);
    if (icon_row(ID, g, 0, pane_icon_cb, (void *)(uptr)P_SENHA, "Senha da conta", account_fullname(), true)) go(P_SENHA, true);
    if (icon_row(ID, g, 1, pane_icon_cb, (void *)(uptr)P_CONTAS, "Contas de e-mail", "Guardadas pelo Mail", true)) go(P_CONTAS, true);
    section("Preenchimento automático");
    rect_t g2 = group(2);
    bool off = false;
    row_switch(ID, row(g2, 0, "Preencher senhas e chaves de acesso"), &off, false);
    row_switch(ID, row(g2, 1, "Preencher cartões e endereços"), &off, false);
    footnote("O mOS ainda não tem um cofre de senhas nem preenchimento automático nos apps e no navegador, por isso "
             "estas opções ficam desligadas. A senha da conta é guardada como hash (PBKDF2).", 0);
}


/* ================================================================== serviços da Apple que o mOS não tem.
 * Os painéis existem para a barra lateral ficar na ordem do macOS, e dizem com clareza o que falta: o mOS não
 * entra em conta Apple nenhuma nem fala com os servidores da Apple. */
static void indisponivel(const char *rotulo) {
    rect_t g = group(1);
    rect_t r = row(g, 0, rotulo);
    static bool off = false;
    row_switch(ID, r, &off, false);
}

static void paint_siri(void) {
    hero(P_SIRI, "Fale com um assistente para fazer tarefas, abrir apps e encontrar informações.", NULL, 0);
    indisponivel("Siri");
    rect_t g = group(2);
    row_value(row(g, 0, "Idioma"), "Português (Brasil)");
    row_value(row(g, 1, "Voz"), "Nenhuma");
    footnote("O mOS não tem assistente de voz nem reconhecimento de fala. Para encontrar apps, arquivos e fazer contas, "
             "use o Spotlight (Comando-Espaço).", 0);
}

static void paint_carteira(void) {
    hero(P_CARTEIRA, "Guarde cartões e pague com segurança em apps e na web.", NULL, 0);
    rect_t g = group(1);
    rect_t r = row(g, 0, "Cartões");
    ui_button_style(U, ID, rect_make(r.x + r.w - 150, r.y + 7, 150, 26), "Adicionar Cartão…", BTN_GRAY, false, NULL);
    footnote("O mOS não guarda cartões nem processa pagamentos: não há elemento seguro nem serviço de pagamento por trás. "
             "Nenhum dado de cartão é pedido aqui.", 0);
}

static void paint_gamecenter(void) {
    hero(P_GAMECENTER, "Jogue com amigos, acompanhe conquistas e placares.", NULL, 0);
    indisponivel("Game Center");
    footnote("O mOS não se conecta ao Game Center: não há placares, conquistas nem partidas online por aqui.", 0);
}

static void paint_icloud(void) {
    hero(P_ICLOUD, "Mantenha fotos, arquivos e senhas em dia entre seus dispositivos.", NULL, 0);
    rect_t g = group(1);
    rect_t r = row(g, 0, "Conta");
    ui_button_style(U, ID, rect_make(r.x + r.w - 130, r.y + 7, 130, 26), "Iniciar Sessão…", BTN_GRAY, false, NULL);
    rect_t g2 = group(3);
    row_value(row(g2, 0, "Fotos"), "Desativado");
    row_value(row(g2, 1, "Drive"), "Desativado");
    row_value(row(g2, 2, "Senhas e Chaves"), "Desativado");
    footnote("O mOS não entra em conta Apple nem sincroniza com o iCloud. Seus arquivos ficam neste computador; "
             "para levá-los a outro lugar, use um disco externo ou a rede.", 0);
}

/* ================================================================== Geral > AppleCare e Garantia */
static void paint_applecare(void) {
    rect_t g = group(2);
    row_value(row(g, 0, "Este computador"), g_aj.nome_pc[0] ? g_aj.nome_pc : "mOS");
    row_value(row(g, 1, "Cobertura"), "Nenhuma registrada");
    footnote("O mOS roda em hardware de outros fabricantes. A garantia e o suporte do equipamento são do fabricante dele; "
             "o mOS não consulta cobertura em servidor nenhum.", 0);
}
#undef ID
