/* mOS — o pote de cookies (cookies.c) no disco: ~/Biblioteca/Cookies/cookies.tsv da conta da sessão.
 * cookies_sync() é barato e é chamado por quem usa a web (o Horizonte no tick e ao abrir, o SYS_WEB das WKWebView):
 * na primeira vez, e quando a conta da sessão muda, esvazia o pote e carrega o arquivo da conta; depois disso, grava
 * quando um cookie persistente mudou, no máximo a cada 2 s. Os cookies de sessão não vão para o disco. */
#include "kernel.h"
#include "vfs.h"
#include "cookies.h"

#define SAVE_GAP_MS 2000

static char loaded_home[160];
static u64 last_save;
static bool pending;

static const char *path_of(char *out, usize n) {
    char d[200];
    snprintf(d, sizeof d, "%s/Biblioteca/Cookies", CUR_HOME);
    vfs_mkdir(d);
    snprintf(out, n, "%s/cookies.tsv", d);
    return out;
}

void cookies_save_now(void) {
    if (!loaded_home[0]) return;
    int len = 0;
    char *t = cookie_serialize(&len, cookie_now());
    if (!t) return;
    char p[240];
    vfs_write_file(path_of(p, sizeof p), t, (usize)len);
    kfree(t);
    pending = false;
    last_save = timer_ticks();
}

void cookies_sync(void) {
    const char *home = CUR_HOME;
    if (strcmp(home, loaded_home)) {
        if (loaded_home[0] && (pending || cookie_take_dirty())) cookies_save_now();   /* a conta que sai grava antes */
        cookie_clear_all();
        snprintf(loaded_home, sizeof loaded_home, "%s", home);
        char p[240];
        vnode_t *v = vfs_lookup(path_of(p, sizeof p));
        if (v && !v->dir && v->data && v->size) {
            int n = cookie_load((const char *)v->data, (int)v->size, cookie_now());
            kprintf("cookies: %d carregados de %s\n", n, p);
        }
        cookie_take_dirty();
        pending = false;
        return;
    }
    if (cookie_take_dirty()) pending = true;
    if (pending && timer_ticks() - last_save >= SAVE_GAP_MS) cookies_save_now();
}
