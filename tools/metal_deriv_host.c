/*
 * Teste de host das derivadas no Metal por software (userland/libsystem/metalexec.c): dfdx, dfdy e fwidth de entradas
 * interpoladas e de [[position]], e a lod implícita de um sample com mipmap, pela reexecução do fragmento nos
 * vizinhos x+1 e y+1. Monta pipeline e passada direto, sem o runtime ObjC do metal.c (como o metal_msaa_host.c).
 *
 *   L=userland/libsystem   # no macOS, acrescente -Dexp10=__exp10 -Dexp10f=__exp10f (como o gl_host no build.sh)
 *   gcc -std=gnu11 -O1 -w -fno-builtin -I tools/hostinc -I $L -o $T/metal_deriv tools/metal_deriv_host.c \
 *       $L/metalexec.c $L/mtltex.c $L/mtlshader.c $L/mtlexec.c $L/mslspirv.c -lm -lpthread && $T/metal_deriv
 */
#include "metalint.h"
#include "mtltex.h"

int printf(const char *, ...);
void *calloc(unsigned long, unsigned long);
double fabs(double);
void mx_exec_cmd(cmd_t *c);
static int fails, checks;
#define CHECK(c, ...) do { checks++; if (!(c)) { fails++; printf("FALHA %s:%d: ", __FILE__, __LINE__); printf(__VA_ARGS__); printf("\n"); } } while (0)
static int near(double a, double b, double e) { return fabs(a - b) <= e; }

void mx_signal_event(id ev, u64 v) { (void)ev; (void)v; }
int *__error(void) { static int e; return &e; }
int cx_fdprintf(int fd, const char *fmt, ...) { (void)fd; (void)fmt; return 0; }

enum { RGBA32F = 125 };
static mtex_t *mk_tex(int fmt, int w, int h, int levels) {
    mtex_t *t = calloc(1, sizeof *t);
    t->fmt = fmt; t->type = MSL_TEX_2D; t->w = w; t->h = h; t->d = 1; t->levels = levels; t->arrlen = 1; t->samples = 1;
    mx_tex_layout(t, 0);
    t->alloc = calloc(1, mx_tex_bytes(t));
    t->t.data = t->alloc;
    return t;
}
static msl_lib_t *g_lib;
static const char *SRC =
    "#include <metal_stdlib>\nusing namespace metal;\n"
    "struct VO { float4 pos [[position]]; float u; float v; };\n"
    "vertex VO vs(uint vid [[vertex_id]], constant float4 *p [[buffer(0)]]) {\n"
    "  VO o; o.pos = float4(p[vid].xy, 0.5, 1.0); o.u = p[vid].z; o.v = p[vid].w; return o; }\n"
    "fragment float4 fs_d(VO in [[stage_in]]) { return float4(dfdx(in.u), dfdy(in.v), fwidth(in.u + in.v), dfdx(in.v)); }\n"
    "float helper(float x) { return dfdy(x); }\n"
    "fragment float4 fs_pos(VO in [[stage_in]]) { return float4(dfdx(in.pos.x), dfdy(in.pos.y), helper(in.u * in.v * 8.0), 0.0); }\n"
    "fragment float4 fs_tex(VO in [[stage_in]], texture2d<float> t [[texture(0)]]) {\n"
    "  constexpr sampler s(filter::nearest, mip_filter::nearest);\n"
    "  return t.sample(s, float2(in.u, in.v) * 2.0); }\n"
    "fragment float4 fs_lvl(VO in [[stage_in]], texture2d<float> t [[texture(0)]]) {\n"
    "  constexpr sampler s(filter::nearest, mip_filter::nearest);\n"
    "  return t.sample(s, float2(in.u, in.v) * 2.0, level(0.0)); }\n"
    "";
/* sem auxiliar com derivada (uma auxiliar com dfdx marca todos os fragmentos da biblioteca) */
static const char *SRC2 =
    "#include <metal_stdlib>\nusing namespace metal;\n"
    "struct VO { float4 pos [[position]]; float u; float v; };\n"
    "vertex VO vs(uint vid [[vertex_id]], constant float4 *p [[buffer(0)]]) {\n"
    "  VO o; o.pos = float4(p[vid].xy, 0.5, 1.0); o.u = p[vid].z; o.v = p[vid].w; return o; }\n"
    "fragment float4 fs_dx(VO in [[stage_in]]) { return float4(dfdx(in.u), 0.0, 0.0, 1.0); }\n"
    "fragment float4 fs_plain(VO in [[stage_in]]) { return float4(in.u, in.v, 0.0, 1.0); }\n";

static void mk_pipe(mrpipe_t *p, const char *fname) {
    memset(p, 0, sizeof *p);
    p->vfn = msl_find(g_lib, "vs");
    p->ffn = msl_find(g_lib, fname);
    p->raster = 1;
    p->ca[0].fmt = RGBA32F; p->ca[0].wmask = 0xF; p->ca[0].srgb = 1; p->ca[0].sa = 1;
    p->nvout = msl_fn_out(p->vfn, &p->vout, &p->vout_size);
    p->nvin = msl_fn_stagein(p->vfn, &p->vin, &p->vin_size);
    p->pos_field = p->psize_field = -1;
    for (int i = 0; i < p->nvout; i++) if (p->vout[i].attr == A_POSITION) p->pos_field = i;
    for (int i = 0; i < 8; i++) p->fcolor[i] = -1;
    p->fdepth = p->fmask = -1;
    p->nfin = msl_fn_stagein(p->ffn, &p->fin, &p->fin_size);
    p->nfout = msl_fn_out(p->ffn, &p->fout, &p->fout_size);
    for (int i = 0; i < p->nfin; i++) {
        const msl_field_t *fi = &p->fin[i];
        p->fmap[i] = -1;
        p->finterp[i] = fi->interp & 0xF;
        if (fi->attr == A_POSITION) { p->fmap[i] = -2; continue; }
        for (int j = 0; j < p->nvout; j++) if (!strcmp(fi->name, p->vout[j].name)) { p->fmap[i] = j; break; }
    }
    for (int i = 0; i < p->nfout; i++)
        if (p->fout[i].attr == A_COLOR && p->fout[i].idx >= 0 && p->fout[i].idx < 8) p->fcolor[p->fout[i].idx] = i;
    p->discards = msl_fn_discards(p->ffn);
}
/* tela cheia 8×8: u = x/8 (0 à esquerda, 1 à direita), v = y/8 (0 em cima, 1 embaixo) */
static float g_v[6][4] = {{-1, 1, 0, 0}, {1, 1, 1, 0}, {1, -1, 1, 1}, {-1, 1, 0, 0}, {1, -1, 1, 1}, {-1, -1, 0, 1}};
static void pass(rpass_t *rp, rstate_t *st) {
    cmd_t c;
    memset(&c, 0, sizeof c);
    c.k = C_RBEGIN; c.rp = rp; mx_exec_cmd(&c);
    memset(&c, 0, sizeof c);
    c.k = C_DRAW; c.d.st = st; c.d.prim = 3; c.d.vcount = 6; c.d.icount = 1;
    mx_exec_cmd(&c);
    memset(&c, 0, sizeof c);
    c.k = C_REND; mx_exec_cmd(&c);
}
static double px(mtex_t *t, int x, int y, int k) { double v[4]; msl_tex_load(&t->t, x, y, 0, 0, 0, v); return v[k]; }

int main(void) {
    char err[512] = {0};
    g_lib = msl_compile(SRC, strlen(SRC), 0, err, sizeof err);
    CHECK(g_lib != 0, "MSL compila: %s", err);
    if (!g_lib) return 1;
    mtex_t *rt = mk_tex(RGBA32F, 8, 8, 1);
    mrpipe_t pp;
    rstate_t st;
    rpass_t rp;
    memset(&st, 0, sizeof st);
    st.pipe = &pp;
    st.vb[0].bytes = g_v;
    memset(&rp, 0, sizeof rp);
    rp.c[0].tex = rt; rp.c[0].load = 2; rp.c[0].store = 1;

    CHECK(msl_fn_deriv(msl_find(g_lib, "fs_d")) & 1, "fs_d marcado com derivada");
    CHECK(msl_fn_deriv(msl_find(g_lib, "fs_pos")) & 1, "derivada numa auxiliar conta para o fragmento");
    CHECK(msl_fn_deriv(msl_find(g_lib, "fs_tex")) & 2, "sample sem level() marca lod implícita");
    mk_pipe(&pp, "fs_d");
    pass(&rp, &st);
    int ok = 1;
    for (int y = 0; y < 8; y++)
        for (int x = 0; x < 8; x++)
            if (!near(px(rt, x, y, 0), 0.125, 1e-4) || !near(px(rt, x, y, 1), 0.125, 1e-4) || !near(px(rt, x, y, 2), 0.25, 1e-4) ||
                !near(px(rt, x, y, 3), 0, 1e-4)) ok = 0;
    CHECK(ok, "dfdx(u) = dfdy(v) = 1/8, fwidth(u+v) = 1/4, dfdx(v) = 0 em todos os pixels (4,4: %f %f %f %f)",
          px(rt, 4, 4, 0), px(rt, 4, 4, 1), px(rt, 4, 4, 2), px(rt, 4, 4, 3));
    CHECK(near(px(rt, 7, 7, 0), 0.125, 1e-4), "derivada no último pixel (vizinho fora do triângulo) = %f", px(rt, 7, 7, 0));

    /* [[position]]: dfdx(x) = 1, dfdy(y) = 1; dfdy de u·v·8 = u (produto: a derivada varia por pixel) */
    mk_pipe(&pp, "fs_pos");
    pass(&rp, &st);
    CHECK(near(px(rt, 3, 5, 0), 1, 1e-4) && near(px(rt, 3, 5, 1), 1, 1e-4), "derivadas de [[position]]: %f %f", px(rt, 3, 5, 0), px(rt, 3, 5, 1));
    CHECK(near(px(rt, 3, 5, 2), 3.5 / 8, 1e-4), "dfdy(u v 8) no pixel (3,5) = %f (esperado u = 0.4375)", px(rt, 3, 5, 2));

    /* lod implícita: coordenada × 2 numa textura 8×8 anda 2 texels por pixel → nível 1 */
    mtex_t *tx = mk_tex(RGBA32F, 8, 8, 2);
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) { double c[4] = {0.25, 0, 0, 1}; msl_tex_store(&tx->t, x, y, 0, 0, 0, c); }
    for (int y = 0; y < 4; y++) for (int x = 0; x < 4; x++) { double c[4] = {0.75, 0, 0, 1}; msl_tex_store(&tx->t, x, y, 0, 0, 1, c); }
    st.ft[0] = tx;
    mk_pipe(&pp, "fs_tex");
    pass(&rp, &st);
    CHECK(near(px(rt, 2, 2, 0), 0.75, 1e-4), "sample com lod implícita lê o nível 1: %f", px(rt, 2, 2, 0));
    mk_pipe(&pp, "fs_lvl");
    pass(&rp, &st);
    CHECK(near(px(rt, 2, 2, 0), 0.25, 1e-4), "level(0) continua no nível 0: %f", px(rt, 2, 2, 0));
    /* sem mipmap a lod não muda nada: o fragmento não precisa rodar nos vizinhos */
    mtex_t *t1 = mk_tex(RGBA32F, 8, 8, 1);
    for (int y = 0; y < 8; y++) for (int x = 0; x < 8; x++) { double c[4] = {0.5, 0, 0, 1}; msl_tex_store(&t1->t, x, y, 0, 0, 0, c); }
    st.ft[0] = t1;
    mk_pipe(&pp, "fs_tex");
    pass(&rp, &st);
    CHECK(near(px(rt, 2, 2, 0), 0.5, 1e-4), "textura sem mipmap: %f", px(rt, 2, 2, 0));

    /* sem derivada: interpolação normal */
    st.ft[0] = 0;
    g_lib = msl_compile(SRC2, strlen(SRC2), 0, err, sizeof err);
    CHECK(g_lib != 0, "MSL 2 compila: %s", err);
    if (!g_lib) return 1;
    CHECK(msl_fn_deriv(msl_find(g_lib, "fs_dx")) == 1, "fs_dx marcado");
    mk_pipe(&pp, "fs_plain");
    CHECK(msl_fn_deriv(pp.ffn) == 0, "fs_plain sem derivada");
    pass(&rp, &st);
    CHECK(near(px(rt, 3, 5, 0), 3.5 / 8, 1e-4) && near(px(rt, 3, 5, 1), 5.5 / 8, 1e-4), "interpolação: %f %f", px(rt, 3, 5, 0), px(rt, 3, 5, 1));

    printf("metal_deriv: %d verificações, %d falha(s)\n", checks, fails);
    return fails != 0;
}
