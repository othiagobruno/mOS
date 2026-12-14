/* mOS — canal de controle do harness de testes (docs/harness-ia.md).
 *
 * Um agente no host (tools/mosctl.py) manda comandos de uma linha pela COM2 e recebe uma linha JSON por comando.
 * Assim ele lê as janelas (id, app, título, quadro, foco) em vez de adivinhar coordenadas numa captura, abre apps por
 * nome e clica em coordenadas relativas ao conteúdo de uma janela.
 *
 * Só liga numa imagem de teste: precisa do arquivo FLAG_PATH, que só o overlay de teste (mkimg --test-overlay) traz e que
 * o mkimg recusa no payload, e de uma COM2 presente. O canal
 * controla a sessão inteira (abre e fecha apps, digita), por isso nunca vai na imagem normal.
 *
 * Roda no laço do desktop (desktop_run), no mesmo fio do window server: não precisa de trava.
 *
 * Protocolo (texto, uma linha por comando, terminada em \n):
 *   [#<n> ]<comando> <argumentos>      → {"ok":true,...} ou {"ok":false,"erro":"..."}; com #<n>, a resposta traz "id":n
 * Linhas espontâneas (eventos) têm "evento": janela-aberta, janela-fechada, foco, titulo.
 * Os comandos estão em cmd_ajuda, no fim. */
#include "kernel.h"
#include "ui.h"
#include "gfx.h"
#include "vfs.h"
#include "launchsvc.h"
#include "storage.h"

#define FLAG_PATH "/Sistema/Biblioteca/Preferencias/com.mos.teste.mosctl"   /* só no overlay de teste do mkimg */

static bool on;
static char line[4096];
static int nline;

/* ------------------------------------------------------------ saída */
static char out[32768];
static int nout;

static void o_raw(const char *s) {
    while (*s && nout < (int)sizeof out - 2) out[nout++] = *s++;
}
static void o_fmt(const char *fmt, ...) {
    va_list ap;
    va_start(ap, fmt);
    int room = (int)sizeof out - 2 - nout;
    if (room > 0) {
        int n = vsnprintf(out + nout, (usize)room, fmt, ap);
        nout += n < room ? n : room - 1;
    }
    va_end(ap);
}
static void o_esc(const char *s) {              /* conteúdo de string JSON, sem as aspas (UTF-8 passa direto) */
    for (; s && *s && nout < (int)sizeof out - 8; s++) {
        u8 c = (u8)*s;
        if (c == '"' || c == '\\') { out[nout++] = '\\'; out[nout++] = (char)c; }
        else if (c == '\n') o_raw("\\n");
        else if (c == '\t') o_raw("\\t");
        else if (c < 0x20) o_fmt("\\u%04x", c);
        else out[nout++] = (char)c;
    }
}
static void o_str(const char *s) { o_raw("\""); o_esc(s); o_raw("\""); }
static void o_rect(const char *k, rect_t r) { o_fmt("\"%s\":{\"x\":%d,\"y\":%d,\"w\":%d,\"h\":%d}", k, r.x, r.y, r.w, r.h); }
static void o_send(void) {
    out[nout++] = '\n';
    for (int i = 0; i < nout; i++) serial2_putc(out[i]);
    nout = 0;
}

static long req_id = -1;
static void o_begin(bool ok) {
    nout = 0;
    o_fmt("{\"ok\":%s", ok ? "true" : "false");
    if (req_id >= 0) o_fmt(",\"id\":%ld", req_id);
}
static void reply_err(const char *msg) { o_begin(false); o_raw(",\"erro\":"); o_str(msg); o_raw("}"); o_send(); }
static void reply_ok(void) { o_begin(true); o_raw("}"); o_send(); }

/* ------------------------------------------------------------ entrada sintética, com tempo */
/* um clique é mover, apertar e soltar em quadros diferentes, como um mouse de verdade; a fila solta cada evento na hora */
typedef struct { input_event_t e; u64 due; } pend_t;
#define NPEND 512
static pend_t pend[NPEND];
static int phead, ptail;
static u64 plast;                               /* hora do último evento enfileirado: os novos vão depois dele */

static void enq(input_event_t *e, int after_ms) {
    u64 now = timer_ticks();
    u64 t = (plast > now ? plast : now) + (u64)after_ms;
    int n = (phead + 1) % NPEND;
    if (n == ptail) return;                     /* cheia: descarta (só acontece com um texto enorme) */
    pend[phead].e = *e;
    pend[phead].due = t;
    phead = n;
    plast = t;
}
static void enq_mouse(int x, int y, int buttons, int dz, int after_ms) {
    input_event_t e = {0};
    e.type = EV_MOUSE_ABS;
    e.buttons = (u8)buttons;
    e.dx = x; e.dy = y; e.dz = dz;
    enq(&e, after_ms);
}
static void enq_key(i32 key, u16 mods, int after_ms) {
    input_event_t e = {0};
    e.type = EV_KEY_DOWN; e.key = key; e.mods = mods;
    enq(&e, after_ms);
    e.type = EV_KEY_UP;
    enq(&e, 15);
}
static u64 last_push;                            /* hora em que o último evento entrou na fila de entrada */
static void pend_flush(void) {
    u64 now = timer_ticks();
    while (ptail != phead && pend[ptail].due <= now) {
        input_push(&pend[ptail].e);
        ptail = (ptail + 1) % NPEND;
        last_push = now;
    }
}
/* toda a entrada entregue e já na tela: a fila vazia e alguns quadros compostos depois do último evento (o app redesenha
 * no evento, mas o compositor só põe na tela no quadro seguinte) */
#define OCIOSO_MS 80
static bool idle(void) { return phead == ptail && timer_ticks() - last_push >= OCIOSO_MS; }

/* ------------------------------------------------------------ janelas */
static window_t *win_by_id(int id) {
    for (int i = 0; i < wm_window_count(); i++) {
        window_t *w = wm_window_at(i);
        if (w && w->id == id) return w;
    }
    return NULL;
}

static void o_window(window_t *w, window_t *foc) {
    o_fmt("{\"id\":%d,\"app\":", w->id);
    o_str(w->app && w->app->name ? w->app->name : "");
    o_raw(",\"exec\":");
    o_str(w->app && w->app->exec ? w->app->exec : "");
    o_raw(",\"titulo\":");
    o_str(w->title);
    o_raw(",");
    o_rect("quadro", rect_make(w->x, w->y, w->w, w->h));
    o_raw(",");
    o_rect("conteudo", wm_content_rect(w));
    o_fmt(",\"foco\":%s,\"visivel\":%s,\"minimizada\":%s,\"tela_cheia\":%s,\"nivel\":%d,\"aba_oculta\":%s,"
          "\"fechando\":%s}", w == foc ? "true" : "false", w->visible ? "true" : "false", w->minimized ? "true" : "false",
          w->fullscreen ? "true" : "false", w->level, w->tab_hidden ? "true" : "false", w->closing ? "true" : "false");
}

/* (x, y) do comando → tela: id 0 = coordenadas de tela; senão, relativas ao conteúdo da janela */
static bool to_screen(int id, int x, int y, int *sx, int *sy) {
    if (id == 0) { *sx = x; *sy = y; return true; }
    window_t *w = win_by_id(id);
    if (!w) return false;
    rect_t c = wm_content_rect(w);
    *sx = c.x + x; *sy = c.y + y;
    return true;
}

/* ------------------------------------------------------------ eventos espontâneos */
/* o laço compara a lista de janelas com a do último giro e avisa o que mudou */
#define NSEEN 256
static struct { int id; char title[96]; } seen[NSEEN];
static int nseen, seen_focus = -1;

static void watch_windows(void) {
    long keep = req_id;
    req_id = -1;
    int cur[NSEEN], ncur = 0;
    for (int i = 0; i < wm_window_count() && ncur < NSEEN; i++) {
        window_t *w = wm_window_at(i);
        if (!w || w->closing) continue;
        cur[ncur++] = w->id;
        int k = -1;
        for (int j = 0; j < nseen; j++) if (seen[j].id == w->id) { k = j; break; }
        if (k < 0) {
            nout = 0;
            o_raw("{\"evento\":\"janela-aberta\",\"janela\":");
            o_window(w, wm_focused());
            o_raw("}");
            o_send();
            if (nseen < NSEEN) { seen[nseen].id = w->id; strncpy(seen[nseen].title, w->title, 95); seen[nseen].title[95] = 0; nseen++; }
        } else if (strcmp(seen[k].title, w->title)) {
            strncpy(seen[k].title, w->title, 95); seen[k].title[95] = 0;
            nout = 0;
            o_fmt("{\"evento\":\"titulo\",\"janela\":%d,\"titulo\":", w->id);
            o_str(w->title);
            o_raw("}");
            o_send();
        }
    }
    for (int j = 0; j < nseen; ) {
        bool alive = false;
        for (int i = 0; i < ncur; i++) if (cur[i] == seen[j].id) { alive = true; break; }
        if (alive) { j++; continue; }
        nout = 0;
        o_fmt("{\"evento\":\"janela-fechada\",\"janela\":%d}", seen[j].id);
        o_send();
        seen[j] = seen[--nseen];
    }
    window_t *f = wm_focused();
    int fid = f ? f->id : 0;
    if (fid != seen_focus) {
        seen_focus = fid;
        nout = 0;
        o_fmt("{\"evento\":\"foco\",\"janela\":%d}", fid);
        o_send();
    }
    req_id = keep;
}

/* ------------------------------------------------------------ teclas por nome */
static const struct { const char *n; i32 k; } keynames[] = {
    {"ret", KEY_ENTER}, {"enter", KEY_ENTER}, {"esc", KEY_ESC}, {"tab", KEY_TAB}, {"bs", KEY_BACKSPACE},
    {"backspace", KEY_BACKSPACE}, {"del", KEY_DELETE}, {"delete", KEY_DELETE}, {"espaco", ' '}, {"space", ' '},
    {"up", KEY_UP}, {"down", KEY_DOWN}, {"left", KEY_LEFT}, {"right", KEY_RIGHT},
    {"cima", KEY_UP}, {"baixo", KEY_DOWN}, {"esquerda", KEY_LEFT}, {"direita", KEY_RIGHT},
    {"home", KEY_HOME}, {"end", KEY_END}, {"pgup", KEY_PGUP}, {"pgdn", KEY_PGDN},
    {"f1", KEY_F1}, {"f2", KEY_F2}, {"f3", KEY_F3}, {"f4", KEY_F4}, {"f5", KEY_F5}, {"f6", KEY_F6},
    {"f7", KEY_F7}, {"f8", KEY_F8}, {"f9", KEY_F9}, {"f10", KEY_F10}, {"f11", KEY_F11}, {"f12", KEY_F12},
};

static int mc_utf8_next(const char **ps) {        /* código do próximo caractere UTF-8; 0 no fim */
    const u8 *s = (const u8 *)*ps;
    int c = s[0], n = 0;
    if (!c) return 0;
    if (c < 0x80) n = 0;
    else if ((c & 0xE0) == 0xC0) { c &= 0x1F; n = 1; }
    else if ((c & 0xF0) == 0xE0) { c &= 0x0F; n = 2; }
    else { c &= 0x07; n = 3; }
    s++;
    for (int i = 0; i < n && (*s & 0xC0) == 0x80; i++) c = (c << 6) | (*s++ & 0x3F);
    *ps = (const char *)s;
    return c;
}

/* "cmd+shift+q", "ret", "a", "ctrl+cima" → tecla e modificadores */
static bool parse_combo(const char *s, i32 *key, u16 *mods) {
    *key = 0; *mods = 0;
    char tok[32];
    while (*s) {
        int n = 0;
        while (*s && *s != '+' && n < 31) tok[n++] = *s++;
        tok[n] = 0;
        if (*s == '+') s++;
        if (!n) { if (!*s) { *key = '+'; } continue; }   /* "cmd++" */
        if (!strcasecmp(tok, "cmd") || !strcasecmp(tok, "meta")) *mods |= MOD_CMD;
        else if (!strcasecmp(tok, "shift")) *mods |= MOD_SHIFT;
        else if (!strcasecmp(tok, "ctrl")) *mods |= MOD_CTRL;
        else if (!strcasecmp(tok, "alt") || !strcasecmp(tok, "opt")) *mods |= MOD_ALT;
        else {
            bool found = false;
            for (usize i = 0; i < sizeof keynames / sizeof keynames[0]; i++)
                if (!strcasecmp(tok, keynames[i].n)) { *key = keynames[i].k; found = true; break; }
            if (!found) {
                const char *p = tok;
                int c = mc_utf8_next(&p);
                if (!c || *p) return false;   /* um caractere só */
                *key = c;
            }
        }
    }
    return *key != 0;
}

/* ------------------------------------------------------------ comandos */
static char *next_tok(char **p) {
    while (**p == ' ') (*p)++;
    if (!**p) return NULL;
    char *t = *p;
    while (**p && **p != ' ') (*p)++;
    if (**p) *(*p)++ = 0;
    return t;
}
static bool tok_int(char **p, int *v) {
    char *t = next_tok(p);
    if (!t) return false;
    char *e;
    long x = strtol(t, &e, 10);
    if (*e) return false;
    *v = (int)x;
    return true;
}
static char *rest(char *p) { while (*p == ' ') p++; return p; }

static app_t *find_app(const char *q) {
    app_t *a = apps_find(q);
    if (a) return a;
    for (int i = 0; i < apps_count(); i++) {
        app_t *b = apps_get(i);
        if (b && b->name && !strcasecmp(b->name, q)) return b;
    }
    return NULL;
}

static void cmd_janelas(void) {
    window_t *foc = wm_focused();
    o_begin(true);
    o_raw(",\"janelas\":[");
    bool first = true;
    for (int i = wm_window_count() - 1; i >= 0; i--) {        /* do topo para o fundo */
        window_t *w = wm_window_at(i);
        if (!w || w->closing) continue;
        if (!first) o_raw(",");
        first = false;
        o_window(w, foc);
    }
    o_raw("]}");
    o_send();
}

static void cmd_apps(void) {
    o_begin(true);
    o_raw(",\"apps\":[");
    for (int i = 0; i < apps_count(); i++) {
        app_t *a = apps_get(i);
        if (!a) continue;
        if (i) o_raw(",");
        o_raw("{\"exec\":");
        o_str(a->exec ? a->exec : "");
        o_raw(",\"nome\":");
        o_str(a->name ? a->name : "");
        o_fmt(",\"rodando\":%s,\"janelas\":%d}", a->running ? "true" : "false", wm_count_for(a));
    }
    o_raw("]}");
    o_send();
}

static void cmd_estado(void) {
    window_t *f = wm_focused();
    app_t *a = wm_active_app();
    o_begin(true);
    o_fmt(",\"ms\":%llu,\"tela\":{\"w\":%d,\"h\":%d},\"mouse\":{\"x\":%d,\"y\":%d},\"foco\":%d,\"janelas\":%d,"
          "\"entrada_pendente\":%d,\"app_ativo\":",
          timer_ticks(), g_screen ? g_screen->w : 0, g_screen ? g_screen->h : 0, wm_mouse_x(), wm_mouse_y(),
          f ? f->id : 0, wm_window_count(), (phead - ptail + NPEND) % NPEND);
    o_str(a && a->name ? a->name : "");
    o_raw("}");
    o_send();
}

static void cmd_ajuda(void) {
    o_begin(true);
    o_raw(",\"comandos\":[\"ping\",\"estado\",\"janelas\",\"apps\",\"abrir <exec|nome|caminho|url>\",\"sair <exec|nome|id da janela>\","
          "\"forcar-sair <exec|nome|id da janela>\",\"fechar <id>\",\"focar <id>\",\"mover <id> <x> <y>\","
          "\"clicar <id> <x> <y> [direito|duplo]\",\"arrastar <id> <x1> <y1> <x2> <y2>\",\"rolar <id> <x> <y> <n>\","
          "\"tecla <combo>\",\"texto <utf-8>\",\"ocioso\",\"ax <id>\",\"listar <pasta>\",\"env <bytes> <caminho>\",\"env-fim\",\"env-disco <seq> <caminho>\"],"
          "\"nota\":\"id 0 = coordenadas de tela; senao, relativas ao conteudo da janela\"}");
    o_send();
}

static void cmd_ax(int id);
static void ax_poll(void);

/* abrir --env: variáveis para o próximo processo lançado de dentro do caminho pedido (bundle ou executável), somadas
 * ao ambiente padrão pelo macho.c. Valem uma vez e por 60 s; os helpers herdam pelo ambiente do pai */
#define ENVX_MAX 16
static char envx_buf[2048], envx_path[384];
static const char *envx_v[ENVX_MAX];
static int envx_n;
static u64 envx_t;
static bool envx_casa(const char *path) {
    if (!envx_n || !path) return false;
    if (timer_ticks() - envx_t > 60000) { envx_n = 0; return false; }
    usize L = strlen(envx_path);
    return !strncmp(path, envx_path, L) && (!path[L] || path[L] == '/');
}
/* o pedido pendente para este caminho tem K=V? (não consome: o carregador pergunta antes de escolher a fatia) */
bool mosctl_env_tem(const char *path, const char *kv) {
    if (!envx_casa(path)) return false;
    for (int i = 0; i < envx_n; i++) if (!strcmp(envx_v[i], kv)) return true;
    return false;
}
int mosctl_env_extra(const char *path, const char **out, int max) {
    if (!envx_casa(path)) return 0;
    int n = envx_n < max ? envx_n : max;
    for (int i = 0; i < n; i++) out[i] = envx_v[i];
    envx_n = 0;
    return n;
}

/* envio de arquivo do host sem reboot (hot reload): "env <bytes> <caminho>", depois linhas "=<base64>" sem resposta,
   e "env-fim" grava de uma vez (cria as pastas) e responde com o tamanho e a soma FNV-1a. O app que usa o arquivo é
   fechado e aberto de novo pelo host. */
static struct { u8 *buf; usize cap, n; char path[512]; } env;
static int b64v(char c) {
    return c >= 'A' && c <= 'Z' ? c - 'A' : c >= 'a' && c <= 'z' ? c - 'a' + 26 : c >= '0' && c <= '9' ? c - '0' + 52 :
           c == '+' ? 62 : c == '/' ? 63 : -1;
}
static void env_dados(const char *s) {
    if (!env.buf) return;
    u32 acc = 0;
    int bits = 0;
    for (; *s; s++) {
        int v = b64v(*s);
        if (v < 0) continue;
        acc = acc << 6 | (u32)v;
        bits += 6;
        if (bits >= 8) { bits -= 8; if (env.n < env.cap) env.buf[env.n++] = (u8)(acc >> bits); }
    }
}
static void env_ini(char *q) {
    char *e;
    long n = strtol(q, &e, 10);
    while (*e == ' ') e++;
    if (n < 0 || *e != '/') { reply_err("env: use env <bytes> </caminho>"); return; }
    if (env.buf) kfree(env.buf);
    env.buf = kmalloc((usize)n + 1);
    if (!env.buf) { reply_err("env: sem memória"); return; }
    env.cap = (usize)n; env.n = 0;
    snprintf(env.path, sizeof env.path, "%s", e);
    reply_ok();
}
static void env_fim(void) {
    if (!env.buf) { reply_err("env-fim sem env"); return; }
    if (env.n != env.cap) { reply_err("env-fim: chegou menos que o anunciado"); kfree(env.buf); env.buf = NULL; return; }
    char dir[512];
    snprintf(dir, sizeof dir, "%s", env.path);
    char *barra = strrchr(dir, '/');
    if (barra && barra != dir) { *barra = 0; vfs_mkdir(dir); }
    u32 h = 2166136261u;
    for (usize i = 0; i < env.n; i++) h = (h ^ env.buf[i]) * 16777619u;
    vnode_t *f = vfs_write_file(env.path, env.buf, env.n);
    kfree(env.buf); env.buf = NULL;
    if (!f) { reply_err("env-fim: não gravou"); return; }
    o_begin(true); o_fmt(",\"bytes\":%llu,\"fnv\":\"%08x\"}", (unsigned long long)env.n, h); o_send();
}

/* o mesmo envio, rápido: o host grava o arquivo num disco NVMe só de leitura que o harness liga em toda VM
   (cabeçalho "MOSDROP1", seq, bytes, fnv; dados a partir de 4096) e manda "env-disco <seq> <caminho>". A leitura vai
   direto ao driver, sem o page cache: o disco muda por fora a cada envio. */
static void env_disco(char *q) {
    char *e;
    u64 seq = (u64)strtol(q, &e, 10);
    while (*e == ' ') e++;
    if (*e != '/') { reply_err("env-disco: use env-disco <seq> </caminho>"); return; }
    static u8 cab[512] __attribute__((aligned(16)));
    blkdev_t *d = NULL;
    for (int i = 0; i < storage_disk_count() && !d; i++) {
        blkdev_t *x = storage_disk(i);
        if (x && x->read && x->size > 8192 && x->read(x, 0, cab, 512) && !memcmp(cab, "MOSDROP1", 8)) d = x;
    }
    if (!d) { reply_err("env-disco: sem disco de troca (VM sem --drop?)"); return; }
    u64 s2, n; u32 h0;
    memcpy(&s2, cab + 8, 8); memcpy(&n, cab + 16, 8); memcpy(&h0, cab + 24, 4);
    if (s2 != seq) {
        char m[160];
        snprintf(m, sizeof m, "env-disco: o disco tem outro envio (seq %llu, pedido %llu)", (unsigned long long)s2,
                 (unsigned long long)seq);
        reply_err(m);
        return;
    }
    if (4096 + n > d->size) { reply_err("env-disco: tamanho maior que o disco"); return; }
    u64 nb = (n + 4095) & ~4095ull;
    u8 *buf = kmalloc(nb ? nb : 4096);
    if (!buf) { reply_err("env-disco: sem memória"); return; }
    if (nb && !d->read(d, 4096, buf, nb)) { kfree(buf); reply_err("env-disco: leitura falhou"); return; }
    u32 h = 2166136261u;
    for (u64 i = 0; i < n; i++) h = (h ^ buf[i]) * 16777619u;
    if (h != h0) { kfree(buf); reply_err("env-disco: soma diferente"); return; }
    char dir[512];
    snprintf(dir, sizeof dir, "%s", e);
    char *barra = strrchr(dir, '/');
    if (barra && barra != dir) { *barra = 0; vfs_mkdir(dir); }
    vnode_t *f = vfs_write_file(e, buf, n);
    kfree(buf);
    if (!f) { reply_err("env-disco: não gravou"); return; }
    o_begin(true); o_fmt(",\"bytes\":%llu,\"fnv\":\"%08x\"}", (unsigned long long)n, h); o_send();
}

static void run_line(char *s) {
    if (*s == '=') { env_dados(s + 1); return; }     /* dados do env: sem resposta, para não esperar ida e volta */
    req_id = -1;
    while (*s == ' ') s++;
    if (*s == '#') {
        char *e;
        req_id = strtol(s + 1, &e, 10);
        s = e;
    }
    char *p = s;
    char *cmd = next_tok(&p);
    if (!cmd) return;
    int id, x, y, x2, y2;

    if (!strcmp(cmd, "ping")) { o_begin(true); o_fmt(",\"ms\":%llu}", timer_ticks()); o_send(); }
    else if (!strcmp(cmd, "ajuda")) cmd_ajuda();
    else if (!strcmp(cmd, "estado")) cmd_estado();
    else if (!strcmp(cmd, "janelas")) cmd_janelas();
    else if (!strcmp(cmd, "apps")) cmd_apps();
    else if (!strcmp(cmd, "ocioso")) {                 /* a entrada enfileirada já foi toda entregue? */
        o_begin(true); o_fmt(",\"ocioso\":%s}", idle() ? "true" : "false"); o_send();
    }
    else if (!strcmp(cmd, "abrir")) {
        char *q = rest(p);
        int nenv = 0;
        usize used = 0;
        while (!strncmp(q, "--env ", 6)) {         /* abrir --env K=V [--env K=V ...] /caminho: variáveis do processo */
            q += 6;
            while (*q == ' ') q++;
            char *e = q;
            while (*e && *e != ' ') e++;
            usize n = (usize)(e - q);
            char *eq = q; while (eq < e && *eq != '=') eq++;
            if (!n || eq == q || eq == e || nenv >= ENVX_MAX || used + n + 1 > sizeof envx_buf) {
                reply_err("abrir: --env K=V inválido (sem espaços; até 16 e 2 KiB)"); return;
            }
            memcpy(envx_buf + used, q, n);
            envx_buf[used + n] = 0;
            envx_v[nenv++] = envx_buf + used;
            used += n + 1;
            q = e;
            while (*q == ' ') q++;
        }
        envx_n = 0;                                /* um pedido antigo não consumido não vale para este */
        if (!*q) { reply_err("abrir: falta o app"); return; }
        app_t *a = find_app(q);
        if (a && nenv) { reply_err("abrir: --env só vale para um .app ou executável (os apps do sistema rodam no kernel)"); return; }
        if (a) { app_launch(a); reply_ok(); return; }
        if (nenv && q[0] == '/') {
            usize L = strlen(q);
            while (L > 1 && q[L - 1] == '/') L--;
            if (L >= sizeof envx_path) { reply_err("abrir: caminho longo demais para --env"); return; }
            memcpy(envx_path, q, L);
            envx_path[L] = 0;
            envx_t = timer_ticks();
            envx_n = nenv;
        }
        if (q[0] == '/' || strstr(q, "://")) {
            /* o Launch Services e o Gatekeeper explicam uma recusa (ou pedem confirmação) num alerta na tela: ele vai
               junto na resposta, ok ou não */
            extern unsigned g_alert_seq;
            extern void alert_ultimo(const char **title, const char **msg);
            unsigned seq = g_alert_seq;
            bool ok = ls_open(q, NULL);
            o_begin(ok);
            if (!ok) o_raw(",\"erro\":\"abrir: ninguém abre isso\"");
            if (g_alert_seq != seq) {
                const char *t, *m;
                alert_ultimo(&t, &m);
                o_raw(",\"alerta\":{\"titulo\":"); o_str(t); o_raw(",\"texto\":"); o_str(m); o_raw("}");
            }
            o_raw("}");
            o_send();
            return;
        }
        reply_err("abrir: app desconhecido");
    }
    else if (!strcmp(cmd, "sair") || !strcmp(cmd, "forcar-sair")) {
        char *q = rest(p), *e;
        long wid = strtol(q, &e, 10);
        app_t *a = NULL;
        if (*q && !*e) {                               /* um número: a janela; o app dela (inclusive um app do macOS) */
            window_t *w = win_by_id((int)wid);
            if (!w) { reply_err("janela não existe"); return; }
            a = w->app;
        } else a = find_app(q);
        if (!a) { reply_err("app desconhecido"); return; }
        if (cmd[0] == 'f') app_force_quit(a); else app_quit(a);
        reply_ok();
    }
    else if (!strcmp(cmd, "fechar") || !strcmp(cmd, "focar")) {
        if (!tok_int(&p, &id)) { reply_err("falta o id da janela"); return; }
        window_t *w = win_by_id(id);
        if (!w) { reply_err("janela não existe"); return; }
        if (cmd[1] == 'e') wm_close(w); else { if (w->app) wm_bring_app(w->app); wm_focus(w); }
        reply_ok();
    }
    else if (!strcmp(cmd, "mover") || !strcmp(cmd, "clicar") || !strcmp(cmd, "rolar")) {
        if (!tok_int(&p, &id) || !tok_int(&p, &x) || !tok_int(&p, &y)) { reply_err("uso: <id> <x> <y>"); return; }
        int sx, sy;
        if (!to_screen(id, x, y, &sx, &sy)) { reply_err("janela não existe"); return; }
        if (cmd[0] == 'm') enq_mouse(sx, sy, 0, 0, 0);
        else if (cmd[0] == 'r') {
            int n;
            if (!tok_int(&p, &n)) { reply_err("rolar: falta o n"); return; }
            enq_mouse(sx, sy, 0, 0, 0);
            enq_mouse(sx, sy, 0, n, 20);
        } else {
            char *mode = next_tok(&p);
            int b = mode && !strcmp(mode, "direito") ? 2 : 1;
            int times = mode && !strcmp(mode, "duplo") ? 2 : 1;
            enq_mouse(sx, sy, 0, 0, 0);
            for (int k = 0; k < times; k++) {
                enq_mouse(sx, sy, b, 0, k ? 40 : 30);
                enq_mouse(sx, sy, 0, 0, 40);
            }
        }
        o_begin(true); o_fmt(",\"tela\":{\"x\":%d,\"y\":%d}}", sx, sy); o_send();
    }
    else if (!strcmp(cmd, "arrastar")) {
        if (!tok_int(&p, &id) || !tok_int(&p, &x) || !tok_int(&p, &y) || !tok_int(&p, &x2) || !tok_int(&p, &y2)) {
            reply_err("uso: arrastar <id> <x1> <y1> <x2> <y2>");
            return;
        }
        int ax, ay, bx, by;
        if (!to_screen(id, x, y, &ax, &ay) || !to_screen(id, x2, y2, &bx, &by)) { reply_err("janela não existe"); return; }
        enq_mouse(ax, ay, 0, 0, 0);
        enq_mouse(ax, ay, 1, 0, 30);
        for (int k = 1; k <= 10; k++) enq_mouse(ax + (bx - ax) * k / 10, ay + (by - ay) * k / 10, 1, 0, 20);
        enq_mouse(bx, by, 0, 0, 40);
        reply_ok();
    }
    else if (!strcmp(cmd, "tecla")) {
        char *c = next_tok(&p);
        i32 key; u16 mods;
        if (!c || !parse_combo(c, &key, &mods)) { reply_err("tecla: combinação inválida"); return; }
        enq_key(key, mods, 0);
        reply_ok();
    }
    else if (!strcmp(cmd, "texto")) {
        const char *t = rest(p);
        int c, n = 0;
        /* o primeiro espera 40 ms: um clique logo antes dá o foco ao campo no quadro dele */
        while ((c = mc_utf8_next(&t))) { enq_key(c == '\n' ? KEY_ENTER : c, 0, n ? 10 : 40); n++; }
        o_begin(true); o_fmt(",\"caracteres\":%d}", n); o_send();
    }
    else if (!strcmp(cmd, "env")) env_ini(rest(p));
    else if (!strcmp(cmd, "env-fim")) env_fim();
    else if (!strcmp(cmd, "env-disco")) env_disco(rest(p));
    else if (!strcmp(cmd, "listar")) {               /* entradas de uma pasta (os volumes de /Volumes são lidos sob demanda) */
        const char *q = rest(p);
        vnode_t *d = *q ? vfs_lookup(q) : NULL;
        if (!d || !d->dir) { reply_err("listar: pasta não existe"); return; }
        vfs_ensure(d);
        o_begin(true);
        o_raw(",\"entradas\":[");
        int n = 0;
        for (vnode_t *c = d->child; c; c = c->next) {
            o_raw(n++ ? ",{\"nome\":" : "{\"nome\":");
            o_str(c->name);
            o_fmt(",\"pasta\":%s}", c->dir ? "true" : "false");
        }
        o_raw("]}");
        o_send();
    }
    else if (!strcmp(cmd, "ax")) {
        if (!tok_int(&p, &id)) { reply_err("ax: falta o id da janela"); return; }
        cmd_ax(id);
    }
    else reply_err("comando desconhecido (ajuda lista os comandos)");
}

/* ------------------------------------------------------------ árvore de controles (ax <id>)
 * Os widgets são de modo imediato: não há árvore guardada. O ax arma g_ax_surf com a superfície da janela, pede uma
 * pintura e, durante ela, text_draw_n (gfx/font.c) e behave (ui/widgets.c) anotam cada texto e cada controle clicável.
 * A resposta sai no mosctl_poll seguinte à pintura. Desarmado, o custo nos dois ganchos é uma comparação. */
#define AX_NT 384
#define AX_NC 256
extern void *g_ax_surf;
extern void (*g_ax_text)(int x, int y, int w, int h, const char *t, int bytes);
extern void (*g_ax_ctl)(int id, int x, int y, int w, int h);
static struct { short x, y, w, h; char t[80]; } ax_t[AX_NT];
static struct { int id; short x, y, w, h; } ax_c[AX_NC];
static int ax_nt, ax_nc, ax_win;
static long ax_req = -1;
static u64 ax_t0;

static void ax_on_text(int x, int y, int w, int h, const char *t, int bytes) {
    if (ax_nt >= AX_NT || !t || !*t) return;
    int n = bytes < 0 ? (int)strlen(t) : bytes;
    while (n && t[0] == ' ') t++, n--;
    if (!n) return;
    if (n > (int)sizeof ax_t[0].t - 1) n = sizeof ax_t[0].t - 1;
    while (n && (t[n] & 0xC0) == 0x80) n--;            /* não corta um caractere UTF-8 no meio */
    ax_t[ax_nt].x = x; ax_t[ax_nt].y = y; ax_t[ax_nt].w = w; ax_t[ax_nt].h = h;
    memcpy(ax_t[ax_nt].t, t, n);
    ax_t[ax_nt].t[n] = 0;
    ax_nt++;
}
static void ax_on_ctl(int id, int x, int y, int w, int h) {
    for (int i = 0; i < ax_nc; i++) if (ax_c[i].id == id && ax_c[i].x == x && ax_c[i].y == y) return;  /* 2ª pintura */
    if (ax_nc < AX_NC) { ax_c[ax_nc].id = id; ax_c[ax_nc].x = x; ax_c[ax_nc].y = y; ax_c[ax_nc].w = w; ax_c[ax_nc].h = h; ax_nc++; }
}
static void ax_disarm(void) { g_ax_surf = NULL; g_ax_text = NULL; g_ax_ctl = NULL; ax_win = 0; }

static void cmd_ax(int id) {
    if (ax_win) { reply_err("ax: outro ax em andamento"); return; }
    window_t *w = win_by_id(id);
    if (!w) { reply_err("janela não existe"); return; }
    if (w->minimized || !w->surf) { reply_err("ax: janela minimizada"); return; }
    ax_nt = ax_nc = 0;
    ax_win = id;
    ax_req = req_id;
    ax_t0 = timer_ticks();
    g_ax_text = ax_on_text;
    g_ax_ctl = ax_on_ctl;
    g_ax_surf = w->surf;
    wm_invalidate(w);
}

/* coordenadas de superfície → de conteúdo (as do clicar); o texto dentro de um controle vira o rótulo dele */
static void ax_poll(void) {
    if (!ax_win) return;
    window_t *w = win_by_id(ax_win);
    /* o ax_poll roda no mesmo laço do desktop que pinta: se já há texto ou controle capturado, uma pintura
     * inteira terminou. Uma janela que repinta o tempo todo (vídeo, câmera ao vivo, animação) quase sempre tem
     * needs_paint ligado no instante do poll: depois de 150 ms com captura, ela também conta como pronta */
    bool capturou = ax_nt || ax_nc;
    bool pronto = w && ((!w->needs_paint && (capturou || timer_ticks() - ax_t0 > 100))
                        || (capturou && timer_ticks() - ax_t0 > 150));
    if (w && !pronto && timer_ticks() - ax_t0 < 1000) return;
    long keep = req_id;
    req_id = ax_req;
    if (!w || !pronto) { ax_disarm(); reply_err(w ? "ax: a janela não pintou em 1 s" : "janela não existe"); req_id = keep; return; }
    ax_disarm();
    rect_t c = wm_content_rect(w);
    int dx = w->x - c.x, dy = w->y - c.y;              /* superfície começa no quadro; o clicar usa o conteúdo */
    static bool usado[AX_NT], dup[AX_NT];
    memset(usado, 0, sizeof usado);
    memset(dup, 0, sizeof dup);
    for (int k = 1; k < ax_nt; k++)                   /* o 2º passe da pintura (depois de um clique) repete os textos */
        for (int j = 0; j < k && !dup[k]; j++)
            dup[k] = ax_t[j].x == ax_t[k].x && ax_t[j].y == ax_t[k].y && !strcmp(ax_t[j].t, ax_t[k].t);
    o_begin(true);
    o_fmt(",\"janela\":%d,\"controles\":[", w->id);
    for (int i = 0; i < ax_nc; i++) {
        o_fmt("%s{\"id\":%d,\"x\":%d,\"y\":%d,\"w\":%d,\"h\":%d,\"texto\":\"", i ? "," : "", ax_c[i].id,
              ax_c[i].x + dx, ax_c[i].y + dy, ax_c[i].w, ax_c[i].h);
        int n = 0;
        for (int k = 0; k < ax_nt; k++) {
            if (dup[k]) continue;
            int cx = ax_t[k].x + ax_t[k].w / 2, cy = ax_t[k].y + ax_t[k].h / 2;
            if (cx < ax_c[i].x || cx >= ax_c[i].x + ax_c[i].w || cy < ax_c[i].y || cy >= ax_c[i].y + ax_c[i].h) continue;
            usado[k] = true;
            if (n++) o_raw(" ");
            o_esc(ax_t[k].t);
        }
        o_raw("\"}");
    }
    o_raw("],\"textos\":[");
    for (int k = 0, n = 0; k < ax_nt; k++) {
        if (usado[k] || dup[k]) continue;
        o_fmt("%s{\"x\":%d,\"y\":%d,\"w\":%d,\"h\":%d,\"texto\":", n++ ? "," : "", ax_t[k].x + dx, ax_t[k].y + dy, ax_t[k].w, ax_t[k].h);
        o_str(ax_t[k].t);
        o_raw("}");
    }
    o_raw("]}");
    o_send();
    req_id = keep;
}

/* ------------------------------------------------------------ ligação com o desktop */
void mosctl_init(void) {
    if (!vfs_lookup(FLAG_PATH)) return;
    if (!serial2_init()) { kprintf("mosctl: %s existe, mas não há COM2\n", FLAG_PATH); return; }
    on = true;
    kprintf("mosctl: canal de controle na COM2\n");
    nout = 0;
    o_fmt("{\"evento\":\"pronto\",\"ms\":%llu,\"tela\":{\"w\":%d,\"h\":%d}}", timer_ticks(),
          g_screen ? g_screen->w : 0, g_screen ? g_screen->h : 0);
    o_send();
}

void mosctl_poll(void) {
    if (!on) return;
    pend_flush();
    /* num envio, a FIFO da COM2 (16 bytes) esvazia mais rápido do que o QEMU enche: espera até 3 ms por mais bytes em
       vez de sair no primeiro vazio, senão o envio anda a 16 bytes por volta do laço do desktop */
    u64 prazo = env.buf ? timer_ticks() + 3 : 0;
    for (int i = 0, c; i < (env.buf ? 1 << 20 : 512); i++) {
        if ((c = serial2_getc()) < 0) {
            if (env.buf && timer_ticks() < prazo) { i--; continue; }
            break;
        }
        if (env.buf) prazo = timer_ticks() + 3;
        if (c == '\r') continue;
        if (c == '\n') {
            line[nline] = 0;
            if (nline) run_line(line);
            nline = 0;
        } else if (nline < (int)sizeof line - 1) line[nline++] = (char)c;
    }
    ax_poll();
    watch_windows();
}
