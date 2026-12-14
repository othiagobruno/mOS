/*
 * mOS libSystem — OpenGL por software (onda 6): extensões do glext.h/gl3ext.h que faltavam.
 *   - nomes de extensão que são a função do núcleo: ARB_draw_buffers_blend (glBlend*iARB), ATI_separate_blend
 *     (glBlendEquationSeparateATI), EXT_paletted_texture (glColorTableEXT...: as tabelas de gl_imaging.c),
 *     ARB_multisample/ARB_sample_shading, NV_point_sprite (glPointParameteriNV), EXT_timer_query (64 bits);
 *   - ARB_shading_language_include: árvore de strings com nome (glNamedStringARB...) e glCompileShaderIncludeARB,
 *     que expande os #include "..."/<...> pelos caminhos de busca antes de compilar. O glCompileShader comum não
 *     expande (o fonte vai como está ao compilador de gl_glsl.c);
 *   - NV_register_combiners(2): todo o estado dos combinadores gerais e do final, validado como na especificação e
 *     consultável pelos glGetCombiner*NV. O rasterizador do mOS não usa os combinadores (o fixed function de gl_ffp.c
 *     segue o glTexEnv);
 *   - APPLE_vertex_program_evaluators: mapas de atributo genérico (glMapVertexAttrib*APPLE), ligados e desligados por
 *     atributo; gl_onda6_eval_attribs avalia os ligados num ponto (u, v) e é o gancho para o emit() de gl_eval.c;
 *   - ARB_vertex_blend (pesos e ponteiro de pesos), ATI_pn_triangles, APPLE_point_size (tamanho por vértice),
 *     EXT_depth_bounds_test (limites) e EXT_compiled_vertex_array (trava de arrays): estado validado por contexto. O
 *     rasterizador não aplica a mistura de vértices, a tesselação PN nem o teste de limites de profundidade.
 *   - CGLGetDeviceFromGLRenderer: o mOS não tem dispositivo OpenCL (clGetDeviceIDs não acha plataforma), então
 *     nenhum renderizador tem dispositivo e a resposta é NULL, como no macOS para um renderizador sem dispositivo CL.
 */
#include "gl_int.h"
#include "gl_proto.h"

int snprintf(char *b, size_t n, const char *fmt, ...);
char *strrchr(const char *s, int c);

/* enums das extensões (glext.h / gl3ext.h) */
#define G6_SHADER_INCLUDE_ARB 0x8DAE
#define G6_NAMED_STRING_LENGTH_ARB 0x8DE9
#define G6_NAMED_STRING_TYPE_ARB 0x8DEA
#define G6_VERTEX_ATTRIB_MAP1_APPLE 0x8A00
#define G6_VERTEX_ATTRIB_MAP2_APPLE 0x8A01
#define G6_PN_TRIANGLES_POINT_MODE_ATI 0x6092
#define G6_PN_TRIANGLES_NORMAL_MODE_ATI 0x6093
#define G6_PN_TRIANGLES_TESSELATION_LEVEL_ATI 0x6094
#define G6_PN_TRIANGLES_POINT_MODE_LINEAR_ATI 0x6095
#define G6_PN_TRIANGLES_POINT_MODE_CUBIC_ATI 0x6096
#define G6_PN_TRIANGLES_NORMAL_MODE_LINEAR_ATI 0x6097
#define G6_PN_TRIANGLES_NORMAL_MODE_QUADRATIC_ATI 0x6098
#define G6_MAX_PN_LEVEL 7                 /* GL_MAX_PN_TRIANGLES_TESSELATION_LEVEL_ATI */
#define G6_MAX_VERTEX_UNITS 4             /* GL_MAX_VERTEX_UNITS_ARB */
/* NV_register_combiners */
#define G6_VARIABLE_A_NV 0x8523
#define G6_VARIABLE_G_NV 0x8529
#define G6_CONSTANT_COLOR0_NV 0x852A
#define G6_CONSTANT_COLOR1_NV 0x852B
#define G6_PRIMARY_COLOR_NV 0x852C
#define G6_SECONDARY_COLOR_NV 0x852D
#define G6_SPARE0_NV 0x852E
#define G6_SPARE1_NV 0x852F
#define G6_DISCARD_NV 0x8530
#define G6_E_TIMES_F_NV 0x8531
#define G6_SPARE0_PLUS_SECONDARY_COLOR_NV 0x8532
#define G6_UNSIGNED_IDENTITY_NV 0x8536
#define G6_UNSIGNED_INVERT_NV 0x8537
#define G6_SIGNED_NEGATE_NV 0x853D
#define G6_SCALE_BY_TWO_NV 0x853E
#define G6_SCALE_BY_FOUR_NV 0x853F
#define G6_SCALE_BY_ONE_HALF_NV 0x8540
#define G6_BIAS_BY_NEGATIVE_ONE_HALF_NV 0x8541
#define G6_COMBINER_INPUT_NV 0x8542
#define G6_COMBINER_MAPPING_NV 0x8543
#define G6_COMBINER_COMPONENT_USAGE_NV 0x8544
#define G6_COMBINER_AB_DOT_PRODUCT_NV 0x8545
#define G6_COMBINER_CD_DOT_PRODUCT_NV 0x8546
#define G6_COMBINER_MUX_SUM_NV 0x8547
#define G6_COMBINER_SCALE_NV 0x8548
#define G6_COMBINER_BIAS_NV 0x8549
#define G6_COMBINER_AB_OUTPUT_NV 0x854A
#define G6_COMBINER_CD_OUTPUT_NV 0x854B
#define G6_COMBINER_SUM_OUTPUT_NV 0x854C
#define G6_NUM_GENERAL_COMBINERS_NV 0x854E
#define G6_COLOR_SUM_CLAMP_NV 0x854F
#define G6_COMBINER0_NV 0x8550
#define G6_MAX_GENERAL_COMBINERS 8
#define G6_TEXTURE0 0x84C0

/* ================================================================ estado por contexto */
typedef struct { GLenum input, mapping, usage; } g6_in_t;
typedef struct {
    g6_in_t in[4];                 /* A..D */
    GLenum ab, cd, sum, scale, bias;
    int abdot, cddot, mux;
} g6_portion_t;
typedef struct { int on, size, order, uorder, vorder; double u1, u2, v1, v2; float *pts; } g6_amap_t;
typedef struct g6_st {
    struct g6_st *next;
    gl_ctx_t *ctx;
    void *share;                   /* o grupo do contexto: outro contexto no mesmo endereço tem outro grupo */
    /* combinadores */
    g6_portion_t gc[G6_MAX_GENERAL_COMBINERS][2];   /* [estágio][0 RGB, 1 ALPHA] */
    float stage_const[G6_MAX_GENERAL_COMBINERS][2][4];
    g6_in_t fc[7];                 /* A..G */
    float cc[2][4];
    int ngc, sum_clamp;
    /* avaliadores de atributo */
    g6_amap_t m1[GLX_ATTR], m2[GLX_ATTR];
    /* pesos */
    float weight[G6_MAX_VERTEX_UNITS];
    int active_units;
    GLint w_size; GLenum w_type; GLsizei w_stride; const void *w_ptr; gl_buf_t *w_buf;
    /* PN triangles */
    GLenum pn_point, pn_normal; int pn_level;
    /* tamanho de ponto por vértice */
    float vpsize;
    GLenum ps_type; GLsizei ps_stride; const void *ps_ptr; gl_buf_t *ps_buf;
    /* limites de profundidade */
    double db_min, db_max;
    /* trava de arrays */
    int locked; GLint lock_first; GLsizei lock_count;
} g6_st;
static g6_st *g_states;

static void g6_free_maps(g6_st *S) {
    for (int i = 0; i < GLX_ATTR; i++) { free(S->m1[i].pts); free(S->m2[i].pts); }
}
static void g6_defaults(g6_st *S) {
    for (int s = 0; s < G6_MAX_GENERAL_COMBINERS; s++)
        for (int p = 0; p < 2; p++) {
            g6_portion_t *P = &S->gc[s][p];
            GLenum use = p ? GL_ALPHA : GL_RGB;
            /* valores iniciais da especificação: A = cor primária, B = 1 (zero invertido), C = D = 0;
             * AB vai para o spare0, CD e soma descartados, sem escala nem viés */
            P->in[0].input = G6_PRIMARY_COLOR_NV; P->in[0].mapping = G6_UNSIGNED_IDENTITY_NV; P->in[0].usage = use;
            P->in[1].input = GL_ZERO; P->in[1].mapping = G6_UNSIGNED_INVERT_NV; P->in[1].usage = use;
            P->in[2].input = GL_ZERO; P->in[2].mapping = G6_UNSIGNED_IDENTITY_NV; P->in[2].usage = use;
            P->in[3].input = GL_ZERO; P->in[3].mapping = G6_UNSIGNED_IDENTITY_NV; P->in[3].usage = use;
            P->ab = G6_SPARE0_NV; P->cd = G6_DISCARD_NV; P->sum = G6_DISCARD_NV;
            P->scale = GL_NONE; P->bias = GL_NONE;
        }
    /* combinador final: A = alfa da névoa, B = spare0 + secundária, C = cor da névoa, D = E = F = 0, G = alfa do spare0 */
    static const GLenum fin[7] = {GL_FOG, G6_SPARE0_PLUS_SECONDARY_COLOR_NV, GL_FOG, GL_ZERO, GL_ZERO, GL_ZERO, G6_SPARE0_NV};
    for (int v = 0; v < 7; v++) {
        S->fc[v].input = fin[v];
        S->fc[v].mapping = G6_UNSIGNED_IDENTITY_NV;
        S->fc[v].usage = (v == 0 || v == 6) ? GL_ALPHA : GL_RGB;
    }
    S->ngc = 1;
    S->sum_clamp = 1;
    S->weight[0] = 1;
    S->active_units = 1;
    S->w_size = G6_MAX_VERTEX_UNITS; S->w_type = GL_FLOAT;
    S->pn_point = G6_PN_TRIANGLES_POINT_MODE_CUBIC_ATI;
    S->pn_normal = G6_PN_TRIANGLES_NORMAL_MODE_QUADRATIC_ATI;
    S->pn_level = 0;
    S->vpsize = 1;
    S->ps_type = GL_FLOAT;
    S->db_min = 0; S->db_max = 1;
}
static g6_st *g6(gl_ctx_t *C) {
    for (g6_st *S = g_states; S; S = S->next)
        if (S->ctx == C) {
            if (S->share != (void *)C->sh) {   /* contexto novo no endereço de um destruído: estado do zero */
                g6_st *keep = S->next;
                g6_free_maps(S);
                memset(S, 0, sizeof *S);
                S->next = keep; S->ctx = C; S->share = C->sh;
                g6_defaults(S);
            }
            return S;
        }
    g6_st *S = calloc(1, sizeof *S);
    if (!S) return 0;
    S->ctx = C; S->share = C->sh;
    g6_defaults(S);
    S->next = g_states; g_states = S;
    return S;
}
#define G6S(ret) GLC(ret); g6_st *S = g6(C); if (!S) GLERR(GL_OUT_OF_MEMORY, ret)

/* ================================================================ nomes de extensão = função do núcleo */
void glBlendEquationSeparateATI(GLenum equationRGB, GLenum equationAlpha) { glBlendEquationSeparate(equationRGB, equationAlpha); }
void glBlendEquationSeparateiARB(GLuint buf, GLenum modeRGB, GLenum modeAlpha) { glBlendEquationSeparatei(buf, modeRGB, modeAlpha); }
void glBlendEquationiARB(GLuint buf, GLenum mode) { glBlendEquationi(buf, mode); }
void glBlendFuncSeparateiARB(GLuint buf, GLenum srcRGB, GLenum dstRGB, GLenum srcAlpha, GLenum dstAlpha) { glBlendFuncSeparatei(buf, srcRGB, dstRGB, srcAlpha, dstAlpha); }
void glBlendFunciARB(GLuint buf, GLenum src, GLenum dst) { glBlendFunci(buf, src, dst); }
void glColorTableEXT(GLenum target, GLenum ifmt, GLsizei w, GLenum f, GLenum ty, const GLvoid *table) { glColorTable(target, ifmt, w, f, ty, table); }
void glColorSubTableEXT(GLenum target, GLsizei start, GLsizei count, GLenum f, GLenum ty, const GLvoid *data) { glColorSubTable(target, start, count, f, ty, data); }
void glGetColorTableEXT(GLenum target, GLenum f, GLenum ty, GLvoid *table) { glGetColorTable(target, f, ty, table); }
void glGetColorTableParameterfvEXT(GLenum target, GLenum p, GLfloat *v) { glGetColorTableParameterfv(target, p, v); }
void glGetColorTableParameterivEXT(GLenum target, GLenum p, GLint *v) { glGetColorTableParameteriv(target, p, v); }
void glSampleCoverageARB(GLclampf value, GLboolean invert) { glSampleCoverage(value, invert); }
void glMinSampleShadingARB(GLclampf value) { glMinSampleShading(value); }
void glPointParameteriNV(GLenum pname, GLint param) { glPointParameteri(pname, param); }
void glPointParameterivNV(GLenum pname, const GLint *params) { glPointParameteriv(pname, params); }
void glGetQueryObjecti64vEXT(GLuint id, GLenum pname, GLint64EXT *params) { glGetQueryObjecti64v(id, pname, (GLint64 *)params); }
void glGetQueryObjectui64vEXT(GLuint id, GLenum pname, GLuint64EXT *params) { glGetQueryObjectui64v(id, pname, (GLuint64 *)params); }

/* ================================================================ CGL */
void *CGLGetDeviceFromGLRenderer(GLint rendererID) { (void)rendererID; return 0; }   /* sem dispositivo OpenCL */

/* ================================================================ ARB_shading_language_include */
typedef struct g6_ns { struct g6_ns *next; char *name; char *str; GLint len; GLenum type; } g6_ns_t;
static g6_ns_t *g_named;   /* as strings com nome são do servidor GL (valem para todos os contextos) */
static char *g6_dupn(const GLchar *s, GLint n) {
    if (!s) return 0;
    size_t len = n < 0 ? strlen(s) : (size_t)n;
    char *d = malloc(len + 1);
    if (!d) return 0;
    memcpy(d, s, len);
    d[len] = 0;
    return d;
}
/* nome válido: começa com '/', sem "//", sem terminar em '/', só caracteres de caminho do GLSL */
static int g6_name_ok(const char *n) {
    if (!n || n[0] != '/' || !n[1]) return 0;
    for (const char *p = n; *p; p++) {
        char c = *p;
        int ok = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9') || c == '/' || c == '_' ||
                 c == '.' || c == '-' || c == '+';
        if (!ok) return 0;
        if (c == '/' && p[1] == '/') return 0;
    }
    return n[strlen(n) - 1] != '/';
}
static g6_ns_t **g6_ns_find(const char *n) {
    for (g6_ns_t **pp = &g_named; *pp; pp = &(*pp)->next) if (!strcmp((*pp)->name, n)) return pp;
    return 0;
}
void glNamedStringARB(GLenum type, GLint namelen, const GLchar *name, GLint stringlen, const GLchar *string) {
    GLC();
    if (type != G6_SHADER_INCLUDE_ARB) GLERR(GL_INVALID_ENUM, );
    char *n = g6_dupn(name, namelen);
    if (!n) GLERR(GL_OUT_OF_MEMORY, );
    if (!g6_name_ok(n)) { free(n); GLERR(GL_INVALID_VALUE, ); }
    char *s = g6_dupn(string ? string : "", string ? stringlen : 0);
    if (!s) { free(n); GLERR(GL_OUT_OF_MEMORY, ); }
    g6_ns_t **pp = g6_ns_find(n);
    if (pp) { free((*pp)->str); (*pp)->str = s; (*pp)->len = (GLint)strlen(s); (*pp)->type = type; free(n); return; }
    g6_ns_t *e = calloc(1, sizeof *e);
    if (!e) { free(n); free(s); GLERR(GL_OUT_OF_MEMORY, ); }
    e->name = n; e->str = s; e->len = (GLint)strlen(s); e->type = type;
    e->next = g_named; g_named = e;
}
void glDeleteNamedStringARB(GLint namelen, const GLchar *name) {
    GLC();
    char *n = g6_dupn(name, namelen);
    if (!n) GLERR(GL_OUT_OF_MEMORY, );
    if (!g6_name_ok(n)) { free(n); GLERR(GL_INVALID_VALUE, ); }
    g6_ns_t **pp = g6_ns_find(n);
    free(n);
    if (!pp) GLERR(GL_INVALID_OPERATION, );
    g6_ns_t *e = *pp;
    *pp = e->next;
    free(e->name); free(e->str); free(e);
}
GLboolean glIsNamedStringARB(GLint namelen, const GLchar *name) {
    char *n = g6_dupn(name, namelen);
    if (!n) return 0;
    GLboolean r = g6_name_ok(n) && g6_ns_find(n) ? 1 : 0;
    free(n);
    return r;
}
void glGetNamedStringARB(GLint namelen, const GLchar *name, GLsizei bufSize, GLint *stringlen, GLchar *string) {
    GLC();
    if (bufSize < 0) GLERR(GL_INVALID_VALUE, );
    char *n = g6_dupn(name, namelen);
    if (!n) GLERR(GL_OUT_OF_MEMORY, );
    if (!g6_name_ok(n)) { free(n); GLERR(GL_INVALID_VALUE, ); }
    g6_ns_t **pp = g6_ns_find(n);
    free(n);
    if (!pp) GLERR(GL_INVALID_OPERATION, );
    GLint k = 0;
    if (string && bufSize > 0) {
        k = (*pp)->len < bufSize - 1 ? (*pp)->len : bufSize - 1;
        memcpy(string, (*pp)->str, (size_t)k);
        string[k] = 0;
    }
    if (stringlen) *stringlen = k;
}
void glGetNamedStringivARB(GLint namelen, const GLchar *name, GLenum pname, GLint *params) {
    GLC();
    char *n = g6_dupn(name, namelen);
    if (!n) GLERR(GL_OUT_OF_MEMORY, );
    if (!g6_name_ok(n)) { free(n); GLERR(GL_INVALID_VALUE, ); }
    g6_ns_t **pp = g6_ns_find(n);
    free(n);
    if (!pp) GLERR(GL_INVALID_OPERATION, );
    if (pname == G6_NAMED_STRING_LENGTH_ARB) { if (params) *params = (*pp)->len + 1; }   /* com o terminador */
    else if (pname == G6_NAMED_STRING_TYPE_ARB) { if (params) *params = (GLint)(*pp)->type; }
    else GLERR(GL_INVALID_ENUM, );
}

/* expansão dos #include: texto crescente */
typedef struct { char *b; size_t n, cap; int fail; char miss[256]; } g6_sb_t;
static void sb_put(g6_sb_t *s, const char *p, size_t n) {
    if (s->fail) return;
    if (s->n + n + 1 > s->cap) {
        size_t c = s->cap ? s->cap * 2 : 1024;
        while (c < s->n + n + 1) c *= 2;
        char *x = realloc(s->b, c);
        if (!x) { s->fail = 1; return; }
        s->b = x; s->cap = c;
    }
    memcpy(s->b + s->n, p, n);
    s->n += n;
    s->b[s->n] = 0;
}
/* junta caminho de busca + caminho relativo, resolvendo "." e ".." */
static void g6_join(const char *dir, const char *rel, char *out, size_t cap) {
    char tmp[1024];
    snprintf(tmp, sizeof tmp, "%s/%s", dir ? dir : "", rel);
    const char *seg[128];
    int ns = 0;
    char *p = tmp;
    while (*p) {
        while (*p == '/') *p++ = 0;
        if (!*p) break;
        char *st = p;
        while (*p && *p != '/') p++;
        if (*p) *p++ = 0;
        if (!strcmp(st, ".")) continue;
        if (!strcmp(st, "..")) { if (ns) ns--; continue; }
        if (ns < 128) seg[ns++] = st;
    }
    size_t k = 0;
    out[0] = 0;
    for (int i = 0; i < ns && k + 2 < cap; i++) {
        size_t l = strlen(seg[i]);
        if (k + l + 2 >= cap) break;
        out[k++] = '/';
        memcpy(out + k, seg[i], l);
        k += l;
        out[k] = 0;
    }
}
static g6_ns_t *g6_lookup(const char *path, const char *const *dirs, int ndirs, const char *cur_dir) {
    char full[1024];
    if (path[0] == '/') { g6_join("", path, full, sizeof full); g6_ns_t **pp = g6_ns_find(full); return pp ? *pp : 0; }
    /* relativo: primeiro a pasta do arquivo que inclui, depois os caminhos de busca na ordem dada */
    if (cur_dir) { g6_join(cur_dir, path, full, sizeof full); g6_ns_t **pp = g6_ns_find(full); if (pp) return *pp; }
    for (int i = 0; i < ndirs; i++) {
        g6_join(dirs[i], path, full, sizeof full);
        g6_ns_t **pp = g6_ns_find(full);
        if (pp) return *pp;
    }
    return 0;
}
static void g6_expand(g6_sb_t *out, const char *src, const char *const *dirs, int ndirs, const char *cur_dir, int depth) {
    if (depth > 32) { out->fail = 2; snprintf(out->miss, sizeof out->miss, "#include aninhado demais"); return; }
    const char *p = src;
    while (*p && !out->fail) {
        const char *eol = p;
        while (*eol && *eol != '\n') eol++;
        const char *q = p;
        while (q < eol && (*q == ' ' || *q == '\t')) q++;
        int handled = 0;
        if (q < eol && *q == '#') {
            q++;
            while (q < eol && (*q == ' ' || *q == '\t')) q++;
            if (eol - q >= 7 && !strncmp(q, "include", 7)) {
                q += 7;
                while (q < eol && (*q == ' ' || *q == '\t')) q++;
                char close = q < eol && *q == '"' ? '"' : q < eol && *q == '<' ? '>' : 0;
                if (close) {
                    const char *a = ++q;
                    while (q < eol && *q != close) q++;
                    char path[512];
                    size_t l = (size_t)(q - a) < sizeof path - 1 ? (size_t)(q - a) : sizeof path - 1;
                    memcpy(path, a, l);
                    path[l] = 0;
                    g6_ns_t *e = l ? g6_lookup(path, dirs, ndirs, cur_dir) : 0;
                    if (!e) { out->fail = 2; snprintf(out->miss, sizeof out->miss, "#include \"%s\" não encontrado", path); return; }
                    /* pasta do incluído, para os relativos de dentro dele */
                    char dir[512];
                    snprintf(dir, sizeof dir, "%s", e->name);
                    char *sl = strrchr(dir, '/');
                    if (sl) *sl = 0;
                    g6_expand(out, e->str, dirs, ndirs, dir[0] ? dir : "/", depth + 1);
                    sb_put(out, "\n", 1);
                    handled = 1;
                }
            }
        }
        if (!handled) { sb_put(out, p, (size_t)(eol - p)); if (*eol) sb_put(out, "\n", 1); }
        p = *eol ? eol + 1 : eol;
    }
}
void glCompileShaderIncludeARB(GLuint shader, GLsizei count, const GLchar *const *path, const GLint *length) {
    GLC();
    if (count < 0) GLERR(GL_INVALID_VALUE, );
    int *k = gl_names_get(&C->sh->progs, shader);
    if (!k) GLERR(GL_INVALID_VALUE, );
    if (*k != 1) GLERR(GL_INVALID_OPERATION, );
    gl_shader_t *s = (gl_shader_t *)k;
    char **dirs = count ? calloc((size_t)count, sizeof(char *)) : 0;
    if (count && !dirs) GLERR(GL_OUT_OF_MEMORY, );
    for (int i = 0; i < count; i++) {
        dirs[i] = g6_dupn(path ? path[i] : 0, length ? length[i] : -1);
        if (!dirs[i] || dirs[i][0] != '/') {   /* caminho de busca precisa ser absoluto */
            for (int j = 0; j <= i; j++) free(dirs[j]);
            free(dirs);
            GLERR(GL_INVALID_VALUE, );
        }
    }
    g6_sb_t out = {0, 0, 0, 0, {0}};
    g6_expand(&out, s->src ? s->src : "", (const char *const *)dirs, count, 0, 0);
    for (int i = 0; i < count; i++) free(dirs[i]);
    free(dirs);
    if (out.fail == 1) { free(out.b); GLERR(GL_OUT_OF_MEMORY, ); }
    if (out.fail == 2) {   /* include que não existe: a compilação falha com o motivo no log */
        free(out.b);
        s->compiled = 0;
        free(s->log);
        char msg[300];
        snprintf(msg, sizeof msg, "ERROR: 0:0: %s\n", out.miss);
        s->log = strdup(msg);
        return;
    }
    char *orig = s->src;
    s->src = out.b ? out.b : strdup("");
    glCompileShader(shader);
    free(s->src);
    s->src = orig;   /* glGetShaderSource continua devolvendo o fonte que o app passou */
}

/* ================================================================ NV_register_combiners */
static int g6_reg_input(GLenum r) {
    return r == GL_ZERO || r == G6_CONSTANT_COLOR0_NV || r == G6_CONSTANT_COLOR1_NV || r == GL_FOG || r == G6_PRIMARY_COLOR_NV ||
           r == G6_SECONDARY_COLOR_NV || r == G6_SPARE0_NV || r == G6_SPARE1_NV || (r >= G6_TEXTURE0 && r < G6_TEXTURE0 + 8);
}
static int g6_reg_output(GLenum r) {
    return r == G6_DISCARD_NV || r == G6_PRIMARY_COLOR_NV || r == G6_SECONDARY_COLOR_NV || r == G6_SPARE0_NV || r == G6_SPARE1_NV ||
           (r >= G6_TEXTURE0 && r < G6_TEXTURE0 + 8);
}
static int g6_mapping_ok(GLenum m) { return m >= G6_UNSIGNED_IDENTITY_NV && m <= G6_SIGNED_NEGATE_NV; }
static int g6_stage(GLenum stage) { return stage >= G6_COMBINER0_NV && stage < G6_COMBINER0_NV + G6_MAX_GENERAL_COMBINERS ? (int)(stage - G6_COMBINER0_NV) : -1; }
static int g6_portion(GLenum p) { return p == GL_RGB ? 0 : p == GL_ALPHA ? 1 : -1; }

void glCombinerInputNV(GLenum stage, GLenum portion, GLenum variable, GLenum input, GLenum mapping, GLenum componentUsage) {
    G6S();
    int s = g6_stage(stage), p = g6_portion(portion), v = (int)variable - G6_VARIABLE_A_NV;
    if (s < 0 || p < 0 || v < 0 || v > 3 || !g6_reg_input(input) || !g6_mapping_ok(mapping)) GLERR(GL_INVALID_ENUM, );
    if (componentUsage != GL_RGB && componentUsage != GL_ALPHA && componentUsage != GL_BLUE) GLERR(GL_INVALID_ENUM, );
    /* no alfa só ALPHA/BLUE; no RGB só RGB/ALPHA; a névoa não tem alfa nos combinadores gerais */
    if (p == 1 && componentUsage == GL_RGB) GLERR(GL_INVALID_OPERATION, );
    if (p == 0 && componentUsage == GL_BLUE) GLERR(GL_INVALID_OPERATION, );
    if (input == GL_FOG && componentUsage == GL_ALPHA) GLERR(GL_INVALID_OPERATION, );
    g6_in_t *I = &S->gc[s][p].in[v];
    I->input = input; I->mapping = mapping; I->usage = componentUsage;
}
void glCombinerOutputNV(GLenum stage, GLenum portion, GLenum abOutput, GLenum cdOutput, GLenum sumOutput, GLenum scale, GLenum bias,
                        GLboolean abDotProduct, GLboolean cdDotProduct, GLboolean muxSum) {
    G6S();
    int s = g6_stage(stage), p = g6_portion(portion);
    if (s < 0 || p < 0 || !g6_reg_output(abOutput) || !g6_reg_output(cdOutput) || !g6_reg_output(sumOutput)) GLERR(GL_INVALID_ENUM, );
    if (scale != GL_NONE && scale != G6_SCALE_BY_TWO_NV && scale != G6_SCALE_BY_FOUR_NV && scale != G6_SCALE_BY_ONE_HALF_NV) GLERR(GL_INVALID_ENUM, );
    if (bias != GL_NONE && bias != G6_BIAS_BY_NEGATIVE_ONE_HALF_NV) GLERR(GL_INVALID_ENUM, );
    if (bias == G6_BIAS_BY_NEGATIVE_ONE_HALF_NV && (scale == G6_SCALE_BY_ONE_HALF_NV || scale == G6_SCALE_BY_FOUR_NV)) GLERR(GL_INVALID_OPERATION, );
    if (p == 1 && (abDotProduct || cdDotProduct)) GLERR(GL_INVALID_VALUE, );
    /* duas saídas no mesmo registrador (fora DISCARD) não valem */
    if ((abOutput != G6_DISCARD_NV && (abOutput == cdOutput || abOutput == sumOutput)) ||
        (cdOutput != G6_DISCARD_NV && cdOutput == sumOutput)) GLERR(GL_INVALID_OPERATION, );
    if ((abDotProduct || cdDotProduct) && sumOutput != G6_DISCARD_NV) GLERR(GL_INVALID_OPERATION, );
    g6_portion_t *P = &S->gc[s][p];
    P->ab = abOutput; P->cd = cdOutput; P->sum = sumOutput; P->scale = scale; P->bias = bias;
    P->abdot = abDotProduct != 0; P->cddot = cdDotProduct != 0; P->mux = muxSum != 0;
}
void glFinalCombinerInputNV(GLenum variable, GLenum input, GLenum mapping, GLenum componentUsage) {
    G6S();
    int v = (int)variable - G6_VARIABLE_A_NV;
    if (v < 0 || v > (int)(G6_VARIABLE_G_NV - G6_VARIABLE_A_NV)) GLERR(GL_INVALID_ENUM, );
    int extra = input == G6_E_TIMES_F_NV || input == G6_SPARE0_PLUS_SECONDARY_COLOR_NV;
    if (!g6_reg_input(input) && !extra) GLERR(GL_INVALID_ENUM, );
    if (mapping != G6_UNSIGNED_IDENTITY_NV && mapping != G6_UNSIGNED_INVERT_NV) GLERR(GL_INVALID_ENUM, );
    if (componentUsage != GL_RGB && componentUsage != GL_ALPHA && componentUsage != GL_BLUE) GLERR(GL_INVALID_ENUM, );
    if (componentUsage == GL_BLUE) GLERR(GL_INVALID_OPERATION, );
    if (v == 6 && componentUsage != GL_ALPHA) GLERR(GL_INVALID_OPERATION, );                 /* G é só alfa */
    if (extra && (v >= 4 || componentUsage == GL_ALPHA)) GLERR(GL_INVALID_OPERATION, );     /* E×F e spare0+sec só em A..D, RGB */
    S->fc[v].input = input; S->fc[v].mapping = mapping; S->fc[v].usage = componentUsage;
}
static void g6_comb_param(GLenum pname, const GLfloat *f, const GLint *iv, int vec) {
    G6S();
    if (pname == G6_CONSTANT_COLOR0_NV || pname == G6_CONSTANT_COLOR1_NV) {
        if (!vec) GLERR(GL_INVALID_ENUM, );
        float *d = S->cc[pname - G6_CONSTANT_COLOR0_NV];
        for (int c = 0; c < 4; c++) {
            float x = f ? f[c] : (float)iv[c];
            d[c] = x < 0 ? 0 : x > 1 ? 1 : x;
        }
        return;
    }
    GLint v = f ? (GLint)f[0] : iv[0];
    if (pname == G6_NUM_GENERAL_COMBINERS_NV) {
        if (v < 1 || v > G6_MAX_GENERAL_COMBINERS) GLERR(GL_INVALID_VALUE, );
        S->ngc = v;
        return;
    }
    if (pname == G6_COLOR_SUM_CLAMP_NV) { S->sum_clamp = (f ? f[0] != 0 : iv[0] != 0); return; }
    GLERR(GL_INVALID_ENUM, );
}
void glCombinerParameterfNV(GLenum pname, GLfloat param) { g6_comb_param(pname, &param, 0, 0); }
void glCombinerParameterfvNV(GLenum pname, const GLfloat *params) { g6_comb_param(pname, params, 0, 1); }
void glCombinerParameteriNV(GLenum pname, GLint param) { g6_comb_param(pname, 0, &param, 0); }
void glCombinerParameterivNV(GLenum pname, const GLint *params) { g6_comb_param(pname, 0, params, 1); }
void glCombinerStageParameterfvNV(GLenum stage, GLenum pname, const GLfloat *params) {
    G6S();
    int s = g6_stage(stage);
    if (s < 0 || (pname != G6_CONSTANT_COLOR0_NV && pname != G6_CONSTANT_COLOR1_NV)) GLERR(GL_INVALID_ENUM, );
    float *d = S->stage_const[s][pname - G6_CONSTANT_COLOR0_NV];
    for (int c = 0; c < 4; c++) d[c] = params[c] < 0 ? 0 : params[c] > 1 ? 1 : params[c];
}
void glGetCombinerStageParameterfvNV(GLenum stage, GLenum pname, GLfloat *params) {
    G6S();
    int s = g6_stage(stage);
    if (s < 0 || (pname != G6_CONSTANT_COLOR0_NV && pname != G6_CONSTANT_COLOR1_NV)) GLERR(GL_INVALID_ENUM, );
    memcpy(params, S->stage_const[s][pname - G6_CONSTANT_COLOR0_NV], 16);
}
static int g6_get_in(const g6_in_t *I, GLenum pname, GLint *out) {
    if (pname == G6_COMBINER_INPUT_NV) *out = (GLint)I->input;
    else if (pname == G6_COMBINER_MAPPING_NV) *out = (GLint)I->mapping;
    else if (pname == G6_COMBINER_COMPONENT_USAGE_NV) *out = (GLint)I->usage;
    else return 0;
    return 1;
}
/* consultas: a versão inteira e a float leem pelo mesmo caminho; 0 = erro já registrado */
static int g6_cin(GLenum stage, GLenum portion, GLenum variable, GLenum pname, GLint *out) {
    G6S(0);
    int s = g6_stage(stage), p = g6_portion(portion), v = (int)variable - G6_VARIABLE_A_NV;
    if (s < 0 || p < 0 || v < 0 || v > 3) GLERR(GL_INVALID_ENUM, 0);
    if (!g6_get_in(&S->gc[s][p].in[v], pname, out)) GLERR(GL_INVALID_ENUM, 0);
    return 1;
}
void glGetCombinerInputParameterivNV(GLenum stage, GLenum portion, GLenum variable, GLenum pname, GLint *params) {
    GLint i;
    if (g6_cin(stage, portion, variable, pname, &i)) *params = i;
}
void glGetCombinerInputParameterfvNV(GLenum stage, GLenum portion, GLenum variable, GLenum pname, GLfloat *params) {
    GLint i;
    if (g6_cin(stage, portion, variable, pname, &i)) *params = (GLfloat)i;
}
static int g6_cout(GLenum stage, GLenum portion, GLenum pname, GLint *out) {
    G6S(0);
    int s = g6_stage(stage), p = g6_portion(portion);
    if (s < 0 || p < 0) GLERR(GL_INVALID_ENUM, 0);
    g6_portion_t *P = &S->gc[s][p];
    switch (pname) {
    case G6_COMBINER_AB_OUTPUT_NV: *out = (GLint)P->ab; break;
    case G6_COMBINER_CD_OUTPUT_NV: *out = (GLint)P->cd; break;
    case G6_COMBINER_SUM_OUTPUT_NV: *out = (GLint)P->sum; break;
    case G6_COMBINER_SCALE_NV: *out = (GLint)P->scale; break;
    case G6_COMBINER_BIAS_NV: *out = (GLint)P->bias; break;
    case G6_COMBINER_AB_DOT_PRODUCT_NV: *out = P->abdot; break;
    case G6_COMBINER_CD_DOT_PRODUCT_NV: *out = P->cddot; break;
    case G6_COMBINER_MUX_SUM_NV: *out = P->mux; break;
    default: GLERR(GL_INVALID_ENUM, 0);
    }
    return 1;
}
void glGetCombinerOutputParameterivNV(GLenum stage, GLenum portion, GLenum pname, GLint *params) {
    GLint i;
    if (g6_cout(stage, portion, pname, &i)) *params = i;
}
void glGetCombinerOutputParameterfvNV(GLenum stage, GLenum portion, GLenum pname, GLfloat *params) {
    GLint i;
    if (g6_cout(stage, portion, pname, &i)) *params = (GLfloat)i;
}
static int g6_fin(GLenum variable, GLenum pname, GLint *out) {
    G6S(0);
    int v = (int)variable - G6_VARIABLE_A_NV;
    if (v < 0 || v > 6) GLERR(GL_INVALID_ENUM, 0);
    if (!g6_get_in(&S->fc[v], pname, out)) GLERR(GL_INVALID_ENUM, 0);
    return 1;
}
void glGetFinalCombinerInputParameterivNV(GLenum variable, GLenum pname, GLint *params) {
    GLint i;
    if (g6_fin(variable, pname, &i)) *params = i;
}
void glGetFinalCombinerInputParameterfvNV(GLenum variable, GLenum pname, GLfloat *params) {
    GLint i;
    if (g6_fin(variable, pname, &i)) *params = (GLfloat)i;
}

/* ================================================================ APPLE_vertex_program_evaluators */
static void g6_amap(GLuint index, GLuint size, double u1, double u2, GLint ustride, GLint uorder, double v1, double v2,
                    GLint vstride, GLint vorder, const float *pf, const double *pd, int two) {
    G6S();
    if (C->in_begin) GLERR(GL_INVALID_OPERATION, );
    if (index >= GLX_ATTR || size < 1 || size > 4) GLERR(GL_INVALID_VALUE, );
    if (u1 == u2 || ustride < (GLint)size || uorder < 1 || uorder > 8) GLERR(GL_INVALID_VALUE, );
    if (two && (v1 == v2 || vstride < (GLint)size || vorder < 1 || vorder > 8)) GLERR(GL_INVALID_VALUE, );
    if (!pf && !pd) GLERR(GL_INVALID_VALUE, );
    int nv = two ? vorder : 1;
    float *p = malloc(sizeof(float) * (size_t)(uorder * nv * (int)size));
    if (!p) GLERR(GL_OUT_OF_MEMORY, );
    /* pontos guardados [u][v][componente], como glMap2 (stride de u e de v em elementos) */
    for (int a = 0; a < uorder; a++)
        for (int b = 0; b < nv; b++)
            for (int c = 0; c < (int)size; c++) {
                long off = (long)a * ustride + (long)b * (two ? vstride : 0) + c;
                p[(a * nv + b) * (int)size + c] = pf ? pf[off] : (float)pd[off];
            }
    g6_amap_t *m = two ? &S->m2[index] : &S->m1[index];
    free(m->pts);
    m->pts = p; m->size = (int)size;
    m->order = uorder; m->uorder = uorder; m->vorder = nv;
    m->u1 = u1; m->u2 = u2; m->v1 = v1; m->v2 = v2;
}
void glMapVertexAttrib1dAPPLE(GLuint index, GLuint size, GLdouble u1, GLdouble u2, GLint stride, GLint order, const GLdouble *points) {
    g6_amap(index, size, u1, u2, stride, order, 0, 1, 0, 1, 0, points, 0);
}
void glMapVertexAttrib1fAPPLE(GLuint index, GLuint size, GLfloat u1, GLfloat u2, GLint stride, GLint order, const GLfloat *points) {
    g6_amap(index, size, u1, u2, stride, order, 0, 1, 0, 1, points, 0, 0);
}
void glMapVertexAttrib2dAPPLE(GLuint index, GLuint size, GLdouble u1, GLdouble u2, GLint ustride, GLint uorder, GLdouble v1, GLdouble v2,
                              GLint vstride, GLint vorder, const GLdouble *points) {
    g6_amap(index, size, u1, u2, ustride, uorder, v1, v2, vstride, vorder, 0, points, 1);
}
void glMapVertexAttrib2fAPPLE(GLuint index, GLuint size, GLfloat u1, GLfloat u2, GLint ustride, GLint uorder, GLfloat v1, GLfloat v2,
                              GLint vstride, GLint vorder, const GLfloat *points) {
    g6_amap(index, size, u1, u2, ustride, uorder, v1, v2, vstride, vorder, points, 0, 1);
}
static void g6_attr_enable(GLuint index, GLenum pname, int on) {
    G6S();
    if (index >= GLX_ATTR) GLERR(GL_INVALID_VALUE, );
    if (pname == G6_VERTEX_ATTRIB_MAP1_APPLE) S->m1[index].on = on;
    else if (pname == G6_VERTEX_ATTRIB_MAP2_APPLE) S->m2[index].on = on;
    else GLERR(GL_INVALID_ENUM, );
}
void glEnableVertexAttribAPPLE(GLuint index, GLenum pname) { g6_attr_enable(index, pname, 1); }
void glDisableVertexAttribAPPLE(GLuint index, GLenum pname) { g6_attr_enable(index, pname, 0); }
GLboolean glIsVertexAttribEnabledAPPLE(GLuint index, GLenum pname) {
    G6S(0);
    if (index >= GLX_ATTR) GLERR(GL_INVALID_VALUE, 0);
    if (pname == G6_VERTEX_ATTRIB_MAP1_APPLE) return S->m1[index].on ? 1 : 0;
    if (pname == G6_VERTEX_ATTRIB_MAP2_APPLE) return S->m2[index].on ? 1 : 0;
    GLERR(GL_INVALID_ENUM, 0);
}
/* de Casteljau sobre n pontos de k componentes (passo step entre pontos), t em [0, 1] */
static void g6_casteljau(const float *pts, int n, int k, int step, double t, double *out) {
    double tmp[8][4];
    for (int i = 0; i < n; i++) for (int c = 0; c < k; c++) tmp[i][c] = pts[i * step + c];
    for (int r = 1; r < n; r++)
        for (int i = 0; i < n - r; i++)
            for (int c = 0; c < k; c++) tmp[i][c] = (1 - t) * tmp[i][c] + t * tmp[i + 1][c];
    for (int c = 0; c < k; c++) out[c] = tmp[0][c];
}
static void g6_eval(const g6_amap_t *m, int two, double u, double v, double *out) {
    double tu = (u - m->u1) / (m->u2 - m->u1);
    if (!two) { g6_casteljau(m->pts, m->uorder, m->size, m->size, tu, out); return; }
    double tv = (v - m->v1) / (m->v2 - m->v1);
    float col[8 * 4];
    double o[4];
    /* para cada u fixo, avalia em v; depois avalia as curvas resultantes em u */
    for (int a = 0; a < m->uorder; a++) {
        g6_casteljau(m->pts + a * m->vorder * m->size, m->vorder, m->size, m->size, tv, o);
        for (int c = 0; c < m->size; c++) col[a * m->size + c] = (float)o[c];
    }
    g6_casteljau(col, m->uorder, m->size, m->size, tu, out);
}
/* chamado pelo emit() de gl_eval.c em cada glEvalCoord/EvalPoint/EvalMesh; devolve 1 se o mapa do atributo 0
 * gerou o vértice (o vértice dos mapas de GL_MAP*_VERTEX não sai então) */
int gl_onda6_eval_attribs(gl_ctx_t *C, int two, double u, double v) {
    g6_st *S = 0;
    for (g6_st *s = g_states; s; s = s->next) if (s->ctx == C && s->share == (void *)C->sh) { S = s; break; }
    if (!S) return 0;
    int vertex = 0;
    for (int i = GLX_ATTR - 1; i >= 0; i--) {   /* o atributo 0 por último: ele provoca o vértice */
        const g6_amap_t *m = two ? &S->m2[i] : &S->m1[i];
        if (!m->on || !m->pts) continue;
        double o[4] = {0, 0, 0, 1};
        g6_eval(m, two, u, v, o);
        glVertexAttrib4f((GLuint)i, (float)o[0], (float)o[1], (float)o[2], (float)o[3]);
        if (i == 0) vertex = 1;
    }
    return vertex;
}

/* ================================================================ ARB_vertex_blend */
static void g6_weights(GLint size, const void *w, GLenum type) {
    G6S();
    if (size < 1 || size > G6_MAX_VERTEX_UNITS || !w) GLERR(GL_INVALID_VALUE, );
    for (int i = 0; i < size; i++) {
        float x;
        /* inteiros entram normalizados, como as cores */
        switch (type) {
        case GL_BYTE: x = (float)((const GLbyte *)w)[i] / 127.0f; break;
        case GL_UNSIGNED_BYTE: x = (float)((const GLubyte *)w)[i] / 255.0f; break;
        case GL_SHORT: x = (float)((const GLshort *)w)[i] / 32767.0f; break;
        case GL_UNSIGNED_SHORT: x = (float)((const GLushort *)w)[i] / 65535.0f; break;
        case GL_INT: x = (float)((double)((const GLint *)w)[i] / 2147483647.0); break;
        case GL_UNSIGNED_INT: x = (float)((double)((const GLuint *)w)[i] / 4294967295.0); break;
        case GL_DOUBLE: x = (float)((const GLdouble *)w)[i]; break;
        default: x = ((const GLfloat *)w)[i]; break;
        }
        S->weight[i] = x;
    }
}
void glWeightbvARB(GLint size, const GLbyte *weights) { g6_weights(size, weights, GL_BYTE); }
void glWeightsvARB(GLint size, const GLshort *weights) { g6_weights(size, weights, GL_SHORT); }
void glWeightivARB(GLint size, const GLint *weights) { g6_weights(size, weights, GL_INT); }
void glWeightfvARB(GLint size, const GLfloat *weights) { g6_weights(size, weights, GL_FLOAT); }
void glWeightdvARB(GLint size, const GLdouble *weights) { g6_weights(size, weights, GL_DOUBLE); }
void glWeightubvARB(GLint size, const GLubyte *weights) { g6_weights(size, weights, GL_UNSIGNED_BYTE); }
void glWeightusvARB(GLint size, const GLushort *weights) { g6_weights(size, weights, GL_UNSIGNED_SHORT); }
void glWeightuivARB(GLint size, const GLuint *weights) { g6_weights(size, weights, GL_UNSIGNED_INT); }
void glWeightPointerARB(GLint size, GLenum type, GLsizei stride, const GLvoid *pointer) {
    G6S();
    if (size < 1 || size > G6_MAX_VERTEX_UNITS || stride < 0) GLERR(GL_INVALID_VALUE, );
    if (type != GL_BYTE && type != GL_UNSIGNED_BYTE && type != GL_SHORT && type != GL_UNSIGNED_SHORT && type != GL_INT &&
        type != GL_UNSIGNED_INT && type != GL_FLOAT && type != GL_DOUBLE) GLERR(GL_INVALID_ENUM, );
    S->w_size = size; S->w_type = type; S->w_stride = stride; S->w_ptr = pointer;
    S->w_buf = C->b_array;   /* como os outros arrays: o buffer ligado agora vale para o ponteiro */
}
void glVertexBlendARB(GLint count) {
    G6S();
    if (count < 1 || count > G6_MAX_VERTEX_UNITS) GLERR(GL_INVALID_VALUE, );
    S->active_units = count;
}

/* ================================================================ ATI_pn_triangles */
static void g6_pn(GLenum pname, GLint iv, float fv) {
    G6S();
    switch (pname) {
    case G6_PN_TRIANGLES_POINT_MODE_ATI:
        if ((GLenum)iv != G6_PN_TRIANGLES_POINT_MODE_LINEAR_ATI && (GLenum)iv != G6_PN_TRIANGLES_POINT_MODE_CUBIC_ATI) GLERR(GL_INVALID_ENUM, );
        S->pn_point = (GLenum)iv; break;
    case G6_PN_TRIANGLES_NORMAL_MODE_ATI:
        if ((GLenum)iv != G6_PN_TRIANGLES_NORMAL_MODE_LINEAR_ATI && (GLenum)iv != G6_PN_TRIANGLES_NORMAL_MODE_QUADRATIC_ATI) GLERR(GL_INVALID_ENUM, );
        S->pn_normal = (GLenum)iv; break;
    case G6_PN_TRIANGLES_TESSELATION_LEVEL_ATI: {
        int lv = (int)fv;
        if (lv < 0 || lv > G6_MAX_PN_LEVEL) GLERR(GL_INVALID_VALUE, );
        S->pn_level = lv; break;
    }
    default: GLERR(GL_INVALID_ENUM, );
    }
}
void glPNTrianglesiATI(GLenum pname, GLint param) { g6_pn(pname, param, (float)param); }
void glPNTrianglesfATI(GLenum pname, GLfloat param) { g6_pn(pname, (GLint)param, param); }
void glPNTrianglesiATIX(GLenum pname, GLint param) { glPNTrianglesiATI(pname, param); }
void glPNTrianglesfATIX(GLenum pname, GLfloat param) { glPNTrianglesfATI(pname, param); }

/* ================================================================ tamanho de ponto por vértice (APPLE) */
void glVertexPointSizefAPPLE(GLfloat size) {
    G6S();
    if (size <= 0) GLERR(GL_INVALID_VALUE, );
    S->vpsize = size;
}
void glPointSizePointerAPPLE(GLenum type, GLsizei stride, const GLvoid *pointer) {
    G6S();
    if (stride < 0) GLERR(GL_INVALID_VALUE, );
    if (type != GL_FLOAT && type != GL_FIXED) GLERR(GL_INVALID_ENUM, );
    S->ps_type = type; S->ps_stride = stride; S->ps_ptr = pointer; S->ps_buf = C->b_array;
}

/* ================================================================ EXT_depth_bounds_test */
void glDepthBoundsEXT(GLclampd zmin, GLclampd zmax) {
    G6S();
    if (zmin > zmax) GLERR(GL_INVALID_VALUE, );
    S->db_min = zmin < 0 ? 0 : zmin > 1 ? 1 : zmin;
    S->db_max = zmax < 0 ? 0 : zmax > 1 ? 1 : zmax;
}

/* ================================================================ EXT_compiled_vertex_array */
/* a trava só promete que os arrays não mudam no intervalo; o desenho do mOS já lê os arrays na hora, então além do
 * estado e dos erros da especificação não há o que guardar */
void glLockArraysEXT(GLint first, GLsizei count) {
    G6S();
    if (first < 0 || count <= 0) GLERR(GL_INVALID_VALUE, );
    if (S->locked || C->in_begin) GLERR(GL_INVALID_OPERATION, );
    S->locked = 1; S->lock_first = first; S->lock_count = count;
}
void glUnlockArraysEXT(void) {
    G6S();
    if (!S->locked || C->in_begin) GLERR(GL_INVALID_OPERATION, );
    S->locked = 0; S->lock_first = 0; S->lock_count = 0;
}
