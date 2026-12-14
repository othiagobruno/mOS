/* mOS — estado dos painéis novos dos Ajustes do Sistema: persistência, entrada, inatividade e Tempo de Uso.
 * O contrato de cada campo está em include/ajustes.h. */
#include "ajustes.h"
#include "ui.h"
#include "vfs.h"
#include "power.h"
#include "apps.h"

#define AJ_DIR  "/Sistema/Biblioteca/Preferencias"
#define AJ_FILE AJ_DIR "/com.mos.ajustes.cfg"
#define USO_FILE AJ_DIR "/com.mos.tempodeuso.cfg"

static const ajustes_t aj_padrao = {
    .vel_ponteiro = 5, .vel_rolagem = 3, .rolagem_natural = true,
    .bloquear_min = 0, .repouso_min = 0, .relogio_grande = true,
    .vidro_antes = 50,
    .barra_busca = true, .barra_rede = true, .barra_bt = true, .barra_foco = true, .barra_bateria = true,
    .relogio_data = true, .relogio_24h = true,
    .busca_apps = true, .busca_docs = true, .busca_calc = true,
    .tempo_uso = true,
    .nome_pc = "", .airdrop = 1, .handoff = true,
    .dormir_ini = 23, .dormir_fim = 7,
};
ajustes_t g_aj = aj_padrao;

/* ---------------------------------------------------------- persistência (tabela de campos) */
enum { K_INT, K_BOOL, K_STR };
static const struct { const char *k; int t; usize off, cap; } campos[] = {
#define I(f) {#f, K_INT, __builtin_offsetof(ajustes_t, f), 0}
#define B(f) {#f, K_BOOL, __builtin_offsetof(ajustes_t, f), 0}
#define S(f) {#f, K_STR, __builtin_offsetof(ajustes_t, f), sizeof(((ajustes_t *)0)->f)}
    I(vel_ponteiro), I(vel_rolagem), B(rolagem_natural), B(botao_trocado), B(toque_para_clicar),
    I(bloquear_min), I(repouso_min), B(repouso_so_bateria), B(msg_bloqueio_on), S(msg_bloqueio), B(relogio_grande),
    B(reduzir_movimento), B(reduzir_transparencia), B(aumentar_contraste), I(vidro_antes),
    B(barra_busca), B(barra_rede), B(barra_bt), B(barra_foco), B(barra_bateria), B(bateria_pct),
    B(relogio_data), B(relogio_segundos), B(relogio_24h),
    B(busca_apps), B(busca_docs), B(busca_calc), B(tempo_uso),
    S(nome_pc), I(airdrop), B(handoff), B(dormir_agendado), I(dormir_ini), I(dormir_fim),
#undef I
#undef B
#undef S
};

static bool carregado;

void ajustes_save(void) {
    static char b[2048];
    int n = 0;
    for (u32 i = 0; i < ARRAY_LEN(campos) && n < (int)sizeof b - 160; i++) {
        u8 *p = (u8 *)&g_aj + campos[i].off;
        if (campos[i].t == K_INT) n += snprintf(b + n, sizeof b - n, "%s=%d\n", campos[i].k, *(int *)p);
        else if (campos[i].t == K_BOOL) n += snprintf(b + n, sizeof b - n, "%s=%d\n", campos[i].k, *(bool *)p ? 1 : 0);
        else n += snprintf(b + n, sizeof b - n, "%s=%s\n", campos[i].k, (char *)p);
    }
    vfs_mkdir(AJ_DIR);
    vfs_write_file(AJ_FILE, b, (usize)n);
}

static void ler_linhas(const char *path, void (*fn)(char *k, char *v)) {
    vnode_t *v = vfs_lookup(path);
    if (!v || v->dir || !v->data || !v->size || v->size > 8192) return;
    char *t = kmalloc(v->size + 1);
    if (!t) return;
    memcpy(t, v->data, v->size);
    t[v->size] = 0;
    for (char *l = t; l && *l;) {
        char *nl = strchr(l, '\n');
        if (nl) *nl = 0;
        char *eq = strchr(l, '=');
        if (eq) { *eq = 0; fn(l, eq + 1); }
        l = nl ? nl + 1 : NULL;
    }
    kfree(t);
}

static void campo_lido(char *k, char *val) {
    for (u32 i = 0; i < ARRAY_LEN(campos); i++) {
        if (strcmp(campos[i].k, k)) continue;
        u8 *p = (u8 *)&g_aj + campos[i].off;
        if (campos[i].t == K_INT) *(int *)p = atoi(val);
        else if (campos[i].t == K_BOOL) *(bool *)p = atoi(val) != 0;
        else snprintf((char *)p, campos[i].cap, "%s", val);
        return;
    }
}

static void uso_load(void);

void ajustes_load(void) {
    carregado = true;
    ler_linhas(AJ_FILE, campo_lido);
    g_aj.vel_ponteiro = CLAMP(g_aj.vel_ponteiro, 1, 10);
    g_aj.vel_rolagem = CLAMP(g_aj.vel_rolagem, 1, 5);
    g_aj.dormir_ini = CLAMP(g_aj.dormir_ini, 0, 23);
    g_aj.dormir_fim = CLAMP(g_aj.dormir_fim, 0, 23);
    ajustes_aplicar_acess();
    uso_load();
}

static bool rt_aplicado;   /* "reduzir transparência" já trocou o nível do vidro */

void ajustes_redefinir(void) {
    extern int g_glass_level;
    if (rt_aplicado) { g_glass_level = g_aj.vidro_antes; rt_aplicado = false; }
    g_aj = aj_padrao;
    g_aj.vidro_antes = g_glass_level;
    ajustes_aplicar_acess();
    ajustes_save();
}

/* ---------------------------------------------------------- acessibilidade */
void ajustes_aplicar_acess(void) {
    extern int g_glass_level;
    if (g_aj.reduzir_transparencia && !rt_aplicado) { g_aj.vidro_antes = g_glass_level; rt_aplicado = true; }
    else if (!g_aj.reduzir_transparencia && rt_aplicado) { g_glass_level = g_aj.vidro_antes; rt_aplicado = false; }
    if (g_aj.reduzir_transparencia) g_glass_level = 100;
    theme_set(T.dark, g_accent_index);   /* recalcula o vidro e o contraste */
    wm_damage_all();
}

/* ---------------------------------------------------------- entrada */
static volatile u64 ultima_entrada;
static int resto_x, resto_y, resto_z;   /* frações em 1/16 de pixel */

/* multiplicador do ponteiro em dezesseis avos: 1 → 0,25×, 5 → 1×, 10 → 3× */
static const int fator_ponteiro[11] = {16, 4, 7, 10, 13, 16, 20, 25, 32, 40, 48};
static const int fator_rolagem[6] = {16, 6, 10, 16, 24, 36};

static int escala(int d, int f, int *resto) {
    int v = d * f + *resto;
    int q = v / 16;
    *resto = v - q * 16;
    return q;
}

void ajustes_input(input_event_t *e) {
    ultima_entrada = timer_ticks();
    if (e->type != EV_MOUSE && e->type != EV_MOUSE_ABS) return;
    if (g_aj.botao_trocado) {
        u8 b = e->buttons;
        e->buttons = (u8)((b & ~3u) | ((b & 1) << 1) | ((b >> 1) & 1));
    }
    if (e->type == EV_MOUSE && g_aj.vel_ponteiro != 5) {
        int f = fator_ponteiro[CLAMP(g_aj.vel_ponteiro, 1, 10)];
        e->dx = escala(e->dx, f, &resto_x);
        e->dy = escala(e->dy, f, &resto_y);
    }
    if (e->dz && g_aj.vel_rolagem != 3) {
        int z = escala(e->dz, fator_rolagem[CLAMP(g_aj.vel_rolagem, 1, 5)], &resto_z);
        e->dz = z ? z : (e->dz > 0 ? 1 : -1);   /* um passo da roda nunca some */
    }
    if (!g_aj.rolagem_natural) { e->dz = -e->dz; e->dw = -e->dw; }
}

u32 ajustes_idle_s(void) {
    u64 t = timer_ticks();
    return ultima_entrada && t > ultima_entrada ? (u32)((t - ultima_entrada) / 1000) : (u32)(t / 1000);
}

/* ---------------------------------------------------------- Tempo de Uso */
#define USO_MAX 48
static struct { char nome[48]; u32 seg; } uso[USO_MAX];
static int nuso, uso_dia;      /* dia = aaaammdd */
static bool uso_sujo;

static int hoje(void) {
    datetime_t dt;
    rtc_now(&dt);
    return dt.year * 10000 + dt.month * 100 + dt.day;
}

static void uso_add(const char *nome, u32 s) {
    for (int i = 0; i < nuso; i++)
        if (!strcmp(uso[i].nome, nome)) { uso[i].seg += s; return; }
    if (nuso >= USO_MAX) return;
    snprintf(uso[nuso].nome, sizeof uso[nuso].nome, "%s", nome);
    uso[nuso++].seg = s;
}

static void uso_lido(char *k, char *v) {
    if (!strcmp(k, "dia")) { uso_dia = atoi(v); return; }
    if (uso_dia == hoje()) uso_add(k, (u32)atoi(v));
}
static void uso_load(void) {
    nuso = 0;
    uso_dia = 0;
    ler_linhas(USO_FILE, uso_lido);
    if (uso_dia != hoje()) { nuso = 0; uso_dia = hoje(); }
}
static void uso_save(void) {
    static char b[USO_MAX * 64 + 32];
    int n = snprintf(b, sizeof b, "dia=%d\n", uso_dia);
    for (int i = 0; i < nuso && n < (int)sizeof b - 64; i++) n += snprintf(b + n, sizeof b - n, "%s=%u\n", uso[i].nome, uso[i].seg);
    vfs_mkdir(AJ_DIR);
    vfs_write_file(USO_FILE, b, (usize)n);
    uso_sujo = false;
}

int ajustes_uso_n(void) { return nuso; }
bool ajustes_uso(int i, const char **nome, u32 *seg) {
    if (i < 0 || i >= nuso) return false;
    /* ordem decrescente (seleção simples: a lista é pequena) */
    static int ord[USO_MAX];
    for (int k = 0; k < nuso; k++) ord[k] = k;
    for (int a = 0; a < nuso; a++)
        for (int b = a + 1; b < nuso; b++)
            if (uso[ord[b]].seg > uso[ord[a]].seg) { int t = ord[a]; ord[a] = ord[b]; ord[b] = t; }
    *nome = uso[ord[i]].nome;
    *seg = uso[ord[i]].seg;
    return true;
}
u32 ajustes_uso_total(void) {
    u32 t = 0;
    for (int i = 0; i < nuso; i++) t += uso[i].seg;
    return t;
}
void ajustes_uso_zerar(void) { nuso = 0; uso_save(); }

/* ---------------------------------------------------------- laço */
extern bool login_active(void);
extern void login_show(void);
extern void desktop_request_sleep(void);
extern int g_focus_mode;
extern bool g_notify_dnd;

void ajustes_tick(void) {
    if (!carregado) ajustes_load();
    static u64 ultimo;
    u64 agora = timer_ticks();
    if (agora - ultimo < 1000) return;
    u32 dt = ultimo ? (u32)((agora - ultimo) / 1000) : 0;
    ultimo = agora;
    u32 idle = ajustes_idle_s();

    /* inatividade: bloquear e repousar (uma vez por período ocioso) */
    static bool bloqueou, repousou;
    if (idle < 2) { bloqueou = repousou = false; }
    if (g_aj.bloquear_min > 0 && !bloqueou && !login_active() && idle >= (u32)g_aj.bloquear_min * 60) {
        bloqueou = true;
        login_show();
    }
    if (g_aj.repouso_min > 0 && !repousou && idle >= (u32)g_aj.repouso_min * 60) {
        battery_status_t b;
        battery_status(&b);
        if (!g_aj.repouso_so_bateria || (b.present && !b.on_ac)) { repousou = true; desktop_request_sleep(); }
    }

    /* Foco "Dormir" agendado: liga dentro do horário, desliga ao sair dele (só se foi o agendamento que ligou) */
    static bool dormir_auto;
    if (g_aj.dormir_agendado) {
        datetime_t d;
        rtc_now(&d);
        int a = g_aj.dormir_ini, b = g_aj.dormir_fim;
        bool dentro = a == b ? false : a < b ? (d.hour >= a && d.hour < b) : (d.hour >= a || d.hour < b);
        if (dentro && g_focus_mode == 0) { g_focus_mode = 4; g_notify_dnd = true; dormir_auto = true; wm_damage_all(); }
        else if (!dentro && dormir_auto && g_focus_mode == 4) { g_focus_mode = 0; g_notify_dnd = false; dormir_auto = false; wm_damage_all(); }
    }

    /* Tempo de Uso: o app da janela em foco, só com alguém usando (menos de 2 min sem entrada) */
    if (g_aj.tempo_uso && dt && !login_active()) {
        if (uso_dia != hoje()) { nuso = 0; uso_dia = hoje(); uso_sujo = true; }
        window_t *w = wm_focused();
        if (w && w->app && w->app->name && idle < 120) { uso_add(w->app->name, dt); uso_sujo = true; }
        static u32 desde_gravar;
        desde_gravar += dt;
        if (uso_sujo && desde_gravar >= 60) { desde_gravar = 0; uso_save(); }
    }
}
