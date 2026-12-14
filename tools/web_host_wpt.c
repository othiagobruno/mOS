/* mOS — placar de conformidade: reftests do web-platform-tests (WPT) no motor web, no host.
 * WPT_ROOT=<checkout do wpt> WPT_LIST=<lista> tools/web_host.sh   (sem WPT_LIST o caso não faz nada)
 * Cada linha da lista: "<teste> <referência> <==|!=>", caminhos relativos ao WPT_ROOT (tools/wpt-placar.py gera).
 * Teste e referência são desenhados em 800×600 pelo próprio motor; passa se os quadros forem iguais (==) ou
 * diferentes (!=). WPT_OUT=<arquivo> grava "PASSA|FALHA <teste>" por linha. */
#include "kernel.h"
#include "gfx.h"
#include "web.h"
#include "js.h"
#include "tools/web_host.h"

int host_write_ppm(const char *path, const u32 *px, int w, int h, int stride);
int host_append_file(const char *path, const char *s);

static surface_t *wpt_render(const char *rel, int w, int h) {
    char url[600];
    snprintf(url, sizeof url, "http://teste/%s", rel);
    const char *root = getenv("WPT_ROOT");
    char path[800];
    snprintf(path, sizeof path, "%s/%s", root, rel);
    usize n = 0;
    char *src = (char *)host_read_file(path, &n);
    if (!src) return NULL;
    const char *dot = strrchr(rel, '.');
    doc_t *d = doc_parse_mime(src, n, url, mime_is_xhtml(NULL, dot ? dot + 1 : "") ? "application/xhtml+xml" : NULL);
    kfree(src);
    js_page_t *js = js_page_new2(d, url, w, h, NULL, NULL);
    for (int i = 0; i < 300 && js_page_busy(js); i++) { doc_pump_images(d); js_page_tick(js); }
    /* imagens (o servidor do host responde na hora, então poucas voltas bastam) */
    for (int i = 0; i < 20; i++) { doc_pump_images(d); js_page_tick(js); }
    doc_layout(d, w, h, 1.0f);
    surface_t *s = surface_new(w, h);
    ui_t u;
    memset(&u, 0, sizeof u);
    u.s = s;
    u.cw = w; u.ch = h;
    gfx_fill(s, 0, 0, w, h, RGB(255, 255, 255));
    doc_paint(d, &u, rect_make(0, 0, w, h), 0, NULL);
    js_page_free(js);
    doc_free(d);
    return s;
}

static int iabs(int v) { return v < 0 ? -v : v; }

/* pixels diferentes, com tolerância pequena de cor (anti-serrilhado do texto) */
static int ndiff(surface_t *a, surface_t *b) {
    int diff = 0;
    for (int y = 0; y < a->h; y++)
        for (int x = 0; x < a->w; x++) {
            u32 p = a->px[y * a->stride + x], q = b->px[y * b->stride + x];
            int d0 = iabs((int)(p & 255) - (int)(q & 255)), d1 = iabs((int)((p >> 8) & 255) - (int)((q >> 8) & 255)),
                d2 = iabs((int)((p >> 16) & 255) - (int)((q >> 16) & 255));
            if (d0 > 8 || d1 > 8 || d2 > 8) diff++;
        }
    return diff;
}

WEB_HOST_CASE(wpt_reftests) {
    const char *lst = getenv("WPT_LIST");
    if (!lst || !getenv("WPT_ROOT")) return;
    usize n = 0;
    char *buf = (char *)host_read_file(lst, &n);
    if (!buf) { CHECK(0, "lista %s", lst); return; }
    const char *out = getenv("WPT_OUT");
    int ok = 0, tot = 0;
    for (char *line = buf; line && *line;) {
        char *nl = strchr(line, '\n');
        if (nl) *nl = 0;
        char t[400], r[400], op[4];
        int nf = 0;
        {
            /* três campos separados por espaço */
            char *fl[3] = { t, r, op };
            int cap[3] = { 400, 400, 4 };
            const char *q = line;
            for (; nf < 3; nf++) {
                while (*q == ' ') q++;
                if (!*q) break;
                int k = 0;
                while (*q && *q != ' ' && k < cap[nf] - 1) fl[nf][k++] = *q++;
                fl[nf][k] = 0;
                while (*q && *q != ' ') q++;
            }
        }
        if (nf == 3) {
            surface_t *a = wpt_render(t, 800, 600), *b = wpt_render(r, 800, 600);
            int nd = a && b ? ndiff(a, b) : -1;
            bool pass = a && b && ((nd == 0) == !strcmp(op, "=="));
            if (getenv("WPT_PPM") && a && b && !pass) {
                char pth[600];
                snprintf(pth, sizeof pth, "%s/%d-t.ppm", getenv("WPT_PPM"), tot);
                host_write_ppm(pth, a->px, a->w, a->h, a->stride);
                snprintf(pth, sizeof pth, "%s/%d-r.ppm", getenv("WPT_PPM"), tot);
                host_write_ppm(pth, b->px, b->w, b->h, b->stride);
            }
            if (a) surface_free(a);
            if (b) surface_free(b);
            tot++;
            ok += pass;
            if (out) { char l[900]; snprintf(l, sizeof l, "%s %d %s %d\n", pass ? "PASSA" : "FALHA", tot - 1, t, nd); host_append_file(out, l); }
        }
        line = nl ? nl + 1 : NULL;
    }
    kfree(buf);
    host_printf("  wpt: %d/%d reftests passam\n", ok, tot);
}
