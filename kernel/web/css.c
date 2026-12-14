/* mOS — Horizonte: CSS (parser, seletores, cascata, estilo computado) */
#include "web.h"
#include "selector.h"

/* ============================================================ propriedades */
enum {
    P_NONE, P_DISPLAY, P_COLOR, P_BACKGROUND, P_BACKGROUND_COLOR, P_BACKGROUND_IMAGE, P_FONT, P_FONT_SIZE, P_FONT_WEIGHT,
    P_FONT_STYLE, P_FONT_FAMILY, P_TEXT_ALIGN, P_TEXT_DECORATION, P_TEXT_TRANSFORM, P_TEXT_INDENT, P_WHITE_SPACE,
    P_LINE_HEIGHT, P_LIST_STYLE, P_LIST_STYLE_TYPE, P_MARGIN, P_MARGIN_TOP, P_MARGIN_RIGHT, P_MARGIN_BOTTOM, P_MARGIN_LEFT,
    P_PADDING, P_PADDING_TOP, P_PADDING_RIGHT, P_PADDING_BOTTOM, P_PADDING_LEFT, P_BORDER, P_BORDER_TOP, P_BORDER_RIGHT,
    P_BORDER_BOTTOM, P_BORDER_LEFT, P_BORDER_WIDTH, P_BORDER_COLOR, P_BORDER_STYLE, P_BORDER_TOP_WIDTH, P_BORDER_RIGHT_WIDTH,
    P_BORDER_BOTTOM_WIDTH, P_BORDER_LEFT_WIDTH, P_BORDER_TOP_COLOR, P_BORDER_RIGHT_COLOR, P_BORDER_BOTTOM_COLOR,
    P_BORDER_LEFT_COLOR, P_BORDER_TOP_STYLE, P_BORDER_RIGHT_STYLE, P_BORDER_BOTTOM_STYLE, P_BORDER_LEFT_STYLE,
    P_WIDTH, P_HEIGHT, P_MIN_WIDTH, P_MAX_WIDTH, P_MIN_HEIGHT, P_MAX_HEIGHT, P_VISIBILITY, P_VERTICAL_ALIGN,
    P_BORDER_RADIUS, P_BOX_SHADOW, P_BORDER_SPACING, P_BORDER_COLLAPSE, P_POSITION, P_LEFT, P_TOP, P_OVERFLOW, P_OPACITY,
    P_FLOAT, P_FLEX_DIRECTION, P_CLIP, P_TEXT_DECORATION_LINE, P_BOX_SIZING, P_CONTENT_VIS,
    P_FLEX, P_FLEX_GROW, P_FLEX_SHRINK, P_FLEX_BASIS, P_FLEX_WRAP, P_FLEX_FLOW, P_JUSTIFY_CONTENT, P_ALIGN_ITEMS,
    P_ALIGN_SELF, P_ALIGN_CONTENT, P_GAP, P_ROW_GAP, P_COLUMN_GAP, P_ORDER,
    P_RIGHT, P_BOTTOM, P_INSET, P_CLEAR,
    P_BG_REPEAT, P_BG_POSITION, P_BG_SIZE, P_MASK, P_MASK_IMAGE, P_MASK_REPEAT, P_MASK_POSITION, P_MASK_SIZE,
    P_WK_MASK, P_WK_MASK_IMAGE, P_WK_MASK_REPEAT, P_WK_MASK_POSITION, P_WK_MASK_SIZE,
    P_GRID, P_GRID_TEMPLATE, P_GRID_TCOLS, P_GRID_TROWS, P_GRID_TAREAS, P_GRID_AUTO_ROWS, P_GRID_AUTO_COLS, P_GRID_AUTO_FLOW,
    P_GRID_AREA, P_GRID_COLUMN, P_GRID_ROW, P_GRID_CS, P_GRID_CE, P_GRID_RS, P_GRID_RE,
    P_JUSTIFY_ITEMS, P_JUSTIFY_SELF, P_PLACE_ITEMS, P_PLACE_SELF, P_PLACE_CONTENT, P_CONTENT,
    P_COUNTER_RESET, P_COUNTER_INCREMENT, P_COUNTER_SET, P_DIRECTION, P_TRANSFORM, P_TRANSLATE,
    P_OVERFLOW_X, P_OVERFLOW_Y, P_BACKDROP_FILTER,
    P_COUNT
};
static const char *prop_names[P_COUNT] = {
    "", "display", "color", "background", "background-color", "background-image", "font", "font-size", "font-weight",
    "font-style", "font-family", "text-align", "text-decoration", "text-transform", "text-indent", "white-space",
    "line-height", "list-style", "list-style-type", "margin", "margin-top", "margin-right", "margin-bottom", "margin-left",
    "padding", "padding-top", "padding-right", "padding-bottom", "padding-left", "border", "border-top", "border-right",
    "border-bottom", "border-left", "border-width", "border-color", "border-style", "border-top-width", "border-right-width",
    "border-bottom-width", "border-left-width", "border-top-color", "border-right-color", "border-bottom-color",
    "border-left-color", "border-top-style", "border-right-style", "border-bottom-style", "border-left-style",
    "width", "height", "min-width", "max-width", "min-height", "max-height", "visibility", "vertical-align",
    "border-radius", "box-shadow", "border-spacing", "border-collapse", "position", "left", "top", "overflow", "opacity",
    "float", "flex-direction", "clip", "text-decoration-line", "box-sizing", "content-visibility",
    "flex", "flex-grow", "flex-shrink", "flex-basis", "flex-wrap", "flex-flow", "justify-content", "align-items",
    "align-self", "align-content", "gap", "row-gap", "column-gap", "order",
    "right", "bottom", "inset", "clear",
    "background-repeat", "background-position", "background-size", "mask", "mask-image", "mask-repeat", "mask-position", "mask-size",
    "-webkit-mask", "-webkit-mask-image", "-webkit-mask-repeat", "-webkit-mask-position", "-webkit-mask-size",
    "grid", "grid-template", "grid-template-columns", "grid-template-rows", "grid-template-areas", "grid-auto-rows", "grid-auto-columns",
    "grid-auto-flow", "grid-area", "grid-column", "grid-row", "grid-column-start", "grid-column-end", "grid-row-start", "grid-row-end",
    "justify-items", "justify-self", "place-items", "place-self", "place-content", "content",
    "counter-reset", "counter-increment", "counter-set", "direction", "transform", "translate",
    "overflow-x", "overflow-y", "backdrop-filter",
};

static int prop_lookup(const char *n) {
    for (int i = 1; i < P_COUNT; i++) if (prop_names[i][0] == n[0] && !strcmp(prop_names[i], n)) return i;
    return 0;
}

/* ============================================================ estruturas */
enum { PS_LINK = 1, PS_FIRST = 2, PS_LAST = 4, PS_ROOT = 8, PS_NEVER = 16, PS_EMPTY = 32, PS_NTH = 64, PS_ONLY = 128,
       PS_CHECKED = 256, PS_ENABLED = 512, PS_DISABLED = 1024, PS_NTH_LAST = 2048, PS_OF_TYPE = 4096, PS_REQUIRED = 8192,
       PS_OPTIONAL = 16384, PS_FOCUS = 32768, PS_FOCUS_WITHIN = 65536, PS_DIR_LTR = 131072, PS_DIR_RTL = 262144,
       PS_HOST = 524288, PS_DEFINED = 1048576, PS_POPOPEN = 2097152 };

/* Shadow DOM (CSS Scoping 1): o hospedeiro da sombra cuja folha está sendo casada agora (NULL: a folha do documento).
   Visto de dentro, o hospedeiro só casa :host, e os ancestrais de um nó da sombra sobem da raiz para ele. */
static node_t *g_host;
static node_t *sel_parent(node_t *n) {
    node_t *p = n->parent;
    if (p && p->shadow_mode) return g_host && p->shadow == g_host ? g_host : NULL;
    return p;
}
enum { AOP_EXISTS, AOP_EQ, AOP_WORD, AOP_PREFIX, AOP_SUFFIX, AOP_SUBSTR, AOP_DASH };

typedef struct { const char *name, *val; u8 op; } aselt_t;
typedef struct spart {
    int tag;               /* 0 = qualquer; -1 = nome desconhecido em tagname */
    const char *tagname;
    const char *id;
    const char **cls;
    int ncls;
    aselt_t *attrs;
    int nattrs;
    u32 pseudo;
    short nth_a, nth_b;
    char comb;             /* combinador com a parte anterior */
    struct spart *neg;     /* :not(...) de um seletor só (o caso comum) */
    struct sgroup *grp;    /* :is()/:where()/:not() com lista: cada grupo é um "algum destes" (neg = nenhum) */
    const char *lang;      /* :lang(x) */
    u8 pel;                /* pseudo-elemento: 1 ::before, 2 ::after (só na última parte) */
    struct spart *hostsel; /* :host(seletor) */
    struct spart *slotted; /* ::slotted(seletor): casa o nó atribuído; o resto da parte casa o <slot> */
} spart_t;
typedef struct sgroup { spart_t *v; int n; bool neg; struct sgroup *next; } sgroup_t;

/* P_CUSTOM: propriedade personalizada (--nome); cname guarda o nome com a caixa original */
#define P_CUSTOM P_COUNT
/* P_OTHER: propriedade que o layout não usa (z-index, cursor, transition...): guardada para o CSSOM
   (getComputedStyle, cssText); cname guarda o nome em minúsculas */
#define P_OTHER (P_COUNT + 1)
typedef struct { u16 prop; u8 important; const char *val; const char *cname; } decl_t;
typedef struct {
    spart_t *parts;
    int nparts, spec, order;
    decl_t *decls;
    int ndecls;
    /* chaves (tag, id, classe) que algum ancestral tem de ter: filtro de Bloom do caminho até a raiz */
    u16 anc[6];
    u8 nanc;
    /* seletor que o casador desta folha não representa bem: casado pelo kernel/web/selector.c (Selectors 4).
       parts tem então um composto só, com a chave de índice (id ou classe mais à direita) */
    sel_list *xs;
} rule_t;

typedef struct { u8 type; int tag; const char *name; int rule; int next; } ientry_t;
#define IBUCKETS 1024

struct sheet {
    arena_t a;
    rule_t *rules;
    int n, cap;
    int vw;
    ientry_t *ix;
    int nix, cix;
    int buckets[IBUCKETS];
    bool indexed;
    bool has_pel;          /* alguma regra de ::before/::after */
    /* @property (CSS Properties and Values API 1, 3): nome, valor inicial, herda */
    struct preg { const char *name, *init, *syntax; bool inherits; } *preg;
    int npreg, cpreg;
};

/* ============================================================ utilidades de texto */
static const char *skip_ws(const char *p, const char *e) { while (p < e && isspace(*p)) p++; return p; }
static bool is_ident(char c) { return isalnum(c) || c == '-' || c == '_' || (u8)c >= 0x80 || c == '\\'; }

static u32 hash_str(u8 type, const char *s) {
    u32 h = 2166136261u ^ type;
    while (*s) { h ^= (u8)*s++; h *= 16777619u; }
    return h;
}

/* ============================================================ cores */
typedef struct { const char *n; u32 c; } ncolor_t;
static const ncolor_t named_colors[] = {
    {"black", 0x000000}, {"white", 0xFFFFFF}, {"red", 0xFF0000}, {"green", 0x008000}, {"blue", 0x0000FF},
    {"yellow", 0xFFFF00}, {"gray", 0x808080}, {"grey", 0x808080}, {"silver", 0xC0C0C0}, {"maroon", 0x800000},
    {"purple", 0x800080}, {"fuchsia", 0xFF00FF}, {"magenta", 0xFF00FF}, {"lime", 0x00FF00}, {"olive", 0x808000},
    {"navy", 0x000080}, {"teal", 0x008080}, {"aqua", 0x00FFFF}, {"cyan", 0x00FFFF}, {"orange", 0xFFA500},
    {"pink", 0xFFC0CB}, {"brown", 0xA52A2A}, {"gold", 0xFFD700}, {"beige", 0xF5F5DC}, {"ivory", 0xFFFFF0},
    {"khaki", 0xF0E68C}, {"lavender", 0xE6E6FA}, {"lightgray", 0xD3D3D3}, {"lightgrey", 0xD3D3D3},
    {"darkgray", 0xA9A9A9}, {"darkgrey", 0xA9A9A9}, {"dimgray", 0x696969}, {"dimgrey", 0x696969},
    {"gainsboro", 0xDCDCDC}, {"whitesmoke", 0xF5F5F5}, {"lightblue", 0xADD8E6}, {"skyblue", 0x87CEEB},
    {"steelblue", 0x4682B4}, {"royalblue", 0x4169E1}, {"darkblue", 0x00008B}, {"midnightblue", 0x191970},
    {"cornflowerblue", 0x6495ED}, {"dodgerblue", 0x1E90FF}, {"deepskyblue", 0x00BFFF}, {"lightgreen", 0x90EE90},
    {"darkgreen", 0x006400}, {"forestgreen", 0x228B22}, {"seagreen", 0x2E8B57}, {"limegreen", 0x32CD32},
    {"darkred", 0x8B0000}, {"crimson", 0xDC143C}, {"firebrick", 0xB22222}, {"tomato", 0xFF6347}, {"coral", 0xFF7F50},
    {"salmon", 0xFA8072}, {"orangered", 0xFF4500}, {"darkorange", 0xFF8C00}, {"chocolate", 0xD2691E},
    {"tan", 0xD2B48C}, {"wheat", 0xF5DEB3}, {"linen", 0xFAF0E6}, {"snow", 0xFFFAFA}, {"honeydew", 0xF0FFF0},
    {"mintcream", 0xF5FFFA}, {"azure", 0xF0FFFF}, {"aliceblue", 0xF0F8FF}, {"ghostwhite", 0xF8F8FF},
    {"seashell", 0xFFF5EE}, {"oldlace", 0xFDF5E6}, {"floralwhite", 0xFFFAF0}, {"lightyellow", 0xFFFFE0},
    {"lemonchiffon", 0xFFFACD}, {"cornsilk", 0xFFF8DC}, {"violet", 0xEE82EE}, {"indigo", 0x4B0082},
    {"orchid", 0xDA70D6}, {"plum", 0xDDA0DD}, {"slategray", 0x708090}, {"slategrey", 0x708090},
    {"lightslategray", 0x778899}, {"darkslategray", 0x2F4F4F}, {"turquoise", 0x40E0D0}, {"darkcyan", 0x008B8B},
    {"cadetblue", 0x5F9EA0}, {"rebeccapurple", 0x663399}, {"hotpink", 0xFF69B4}, {"deeppink", 0xFF1493},
    {"goldenrod", 0xDAA520}, {"darkgoldenrod", 0xB8860B}, {"sienna", 0xA0522D}, {"peru", 0xCD853F},
    {"mediumblue", 0x0000CD}, {"darkviolet", 0x9400D3}, {"darkmagenta", 0x8B008B}, {"lightpink", 0xFFB6C1},
    {"lightcyan", 0xE0FFFF}, {"palegreen", 0x98FB98}, {"yellowgreen", 0x9ACD32}, {"olivedrab", 0x6B8E23},
    {"darkolivegreen", 0x556B2F}, {"mediumseagreen", 0x3CB371}, {"springgreen", 0x00FF7F}, {"teal", 0x008080},
    {"lightsteelblue", 0xB0C4DE}, {"powderblue", 0xB0E0E6}, {"mistyrose", 0xFFE4E1}, {"antiquewhite", 0xFAEBD7},
    {"papayawhip", 0xFFEFD5}, {"blanchedalmond", 0xFFEBCD}, {"bisque", 0xFFE4C4}, {"moccasin", 0xFFE4B5},
    {"navajowhite", 0xFFDEAD}, {"peachpuff", 0xFFDAB9}, {"burlywood", 0xDEB887}, {"rosybrown", 0xBC8F8F},
    {"indianred", 0xCD5C5C}, {"lightcoral", 0xF08080}, {"darksalmon", 0xE9967A}, {"lightsalmon", 0xFFA07A},
};

static int hexd(int c) {
    c = tolower(c);
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    return -1;
}

static float parse_num(const char **pp, bool *ok) {
    const char *p = *pp;
    bool neg = false;
    if (*p == '-') { neg = true; p++; } else if (*p == '+') p++;
    float v = 0;
    bool any = false;
    while (isdigit(*p)) { v = v * 10 + (*p - '0'); p++; any = true; }
    if (*p == '.') {
        p++;
        float f = 0.1f;
        while (isdigit(*p)) { v += (*p - '0') * f; f *= 0.1f; p++; any = true; }
    }
    if ((*p == 'e' || *p == 'E') && (isdigit(p[1]) || ((p[1] == '-' || p[1] == '+') && isdigit(p[2])))) {
        p++;
        int es = 1, ev = 0;
        if (*p == '-') { es = -1; p++; } else if (*p == '+') p++;
        while (isdigit(*p)) { ev = ev * 10 + (*p - '0'); p++; }
        for (int i = 0; i < ev; i++) v = es > 0 ? v * 10 : v / 10;
    }
    *ok = any;
    *pp = p;
    return neg ? -v : v;
}

static float hue2rgb(float p, float q, float t) {
    if (t < 0) t += 1;
    if (t > 1) t -= 1;
    if (t < 1.0f / 6) return p + (q - p) * 6 * t;
    if (t < 0.5f) return q;
    if (t < 2.0f / 3) return p + (q - p) * (2.0f / 3 - t) * 6;
    return p;
}

/* ------------------------------------------------ espaços de cor do CSS Color 4/5 (fórmulas e matrizes da especificação) */
static float srgb_lin(float c) { float a = c < 0 ? -c : c; float r = a <= 0.04045f ? a / 12.92f : fpow((a + 0.055f) / 1.055f, 2.4f); return c < 0 ? -r : r; }
static float srgb_gam(float c) { float a = c < 0 ? -c : c; float r = a <= 0.0031308f ? 12.92f * a : 1.055f * fpow(a, 1.0f / 2.4f) - 0.055f; return c < 0 ? -r : r; }
static float cbrt_f(float x) { return x < 0 ? -fpow(-x, 1.0f / 3) : x == 0 ? 0 : fpow(x, 1.0f / 3); }

static void oklab_to_srgb(float L, float a, float b, float *rgb) {
    float l = L + 0.3963377774f * a + 0.2158037573f * b, m = L - 0.1055613458f * a - 0.0638541728f * b,
          s = L - 0.0894841775f * a - 1.2914855480f * b;
    l = l * l * l; m = m * m * m; s = s * s * s;
    rgb[0] = srgb_gam(4.0767416621f * l - 3.3077115913f * m + 0.2309699292f * s);
    rgb[1] = srgb_gam(-1.2684380046f * l + 2.6097574011f * m - 0.3413193965f * s);
    rgb[2] = srgb_gam(-0.0041960863f * l - 0.7034186147f * m + 1.7076147010f * s);
}

static void srgb_to_oklab(const float *rgb, float *lab) {
    float r = srgb_lin(rgb[0]), g = srgb_lin(rgb[1]), b = srgb_lin(rgb[2]);
    float l = cbrt_f(0.4122214708f * r + 0.5363325363f * g + 0.0514459929f * b);
    float m = cbrt_f(0.2119034982f * r + 0.6806995451f * g + 0.1073969566f * b);
    float s = cbrt_f(0.0883024619f * r + 0.2817188376f * g + 0.6299787005f * b);
    lab[0] = 0.2104542553f * l + 0.7936177850f * m - 0.0040720468f * s;
    lab[1] = 1.9779984951f * l - 2.4285922050f * m + 0.4505937099f * s;
    lab[2] = 0.0259040371f * l + 0.7827717662f * m - 0.8086757660f * s;
}

static void cielab_to_srgb(float L, float a, float b, float *rgb) {   /* Lab (D50) -> XYZ -> sRGB (Bradford para D65) */
    const float k = 24389.0f / 27, e = 216.0f / 24389;
    float fy = (L + 16) / 116, fx = a / 500 + fy, fz = fy - b / 200;
    float x = fx * fx * fx > e ? fx * fx * fx : (116 * fx - 16) / k;
    float y = L > k * e ? fy * fy * fy : L / k;
    float z = fz * fz * fz > e ? fz * fz * fz : (116 * fz - 16) / k;
    x *= 0.96422f; z *= 0.82521f;
    rgb[0] = srgb_gam(3.1341358529f * x - 1.6173859980f * y - 0.4906622179f * z);
    rgb[1] = srgb_gam(-0.9787954766f * x + 1.9162543774f * y + 0.0334428734f * z);
    rgb[2] = srgb_gam(0.0719553926f * x - 0.2289767598f * y + 1.4053860351f * z);
}

/* lê até 4 componentes de uma função de cor: número, porcentagem (pct[i]), ângulo (deg/rad/grad/turn) ou none */
static int color_args(const char *p, float *v, bool *pct) {
    int k = 0;
    v[3] = 1; pct[3] = false;
    while (*p && k < 4) {
        while (*p == ' ' || *p == ',') p++;
        if (*p == '/') { p++; while (*p == ' ') p++; k = 3; }
        if (*p == ')' || !*p) break;
        if (!strncmp(p, "none", 4)) { v[k] = 0; pct[k] = false; p += 4; k++; continue; }
        bool ok;
        float x = parse_num(&p, &ok);
        if (!ok) return -1;
        pct[k] = false;
        if (*p == '%') { p++; pct[k] = true; }
        else if (!strncmp(p, "deg", 3)) p += 3;
        else if (!strncmp(p, "grad", 4)) { p += 4; x *= 0.9f; }
        else if (!strncmp(p, "rad", 3)) { p += 3; x *= 180.0f / PI_F; }
        else if (!strncmp(p, "turn", 4)) { p += 4; x *= 360.0f; }
        v[k++] = x;
        if (k == 3 && *p != '/' && !(p[0] == ' ' && p[1] == '/')) { while (*p == ' ') p++; if (*p != '/') break; }
    }
    if (pct[3]) v[3] /= 100.0f;
    return k;
}

static u32 rgbf_pack(const float *c, float alpha) {
    int r = (int)(CLAMP(c[0], 0.0f, 1.0f) * 255 + 0.5f), g = (int)(CLAMP(c[1], 0.0f, 1.0f) * 255 + 0.5f);
    int b = (int)(CLAMP(c[2], 0.0f, 1.0f) * 255 + 0.5f), a = (int)(CLAMP(alpha, 0.0f, 1.0f) * 255 + 0.5f);
    return RGBA(r, g, b, a);
}

/* oklab(), oklch(), lab(), lch(), hwb() e color(); buf em minúsculas, terminado em 0 */
static bool css_color_fn4(const char *buf, u32 *out) {
    const char *par = strchr(buf, '(');
    if (!par) return false;
    int fl = (int)(par - buf);
    float v[4] = {0, 0, 0, 1}, rgb[3];
    bool pct[4] = {0};
    if (fl == 5 && !strncmp(buf, "color", 5)) {
        const char *p = par + 1;
        while (*p == ' ') p++;
        bool lin = !strncmp(p, "srgb-linear", 11);
        if (strncmp(p, "srgb", 4) && strncmp(p, "display-p3", 10) && strncmp(p, "rec2020", 7) && strncmp(p, "a98-rgb", 7) &&
            strncmp(p, "prophoto-rgb", 12)) return false;   /* os espaços largos ficam como sRGB (aproximação) */
        while (*p && *p != ' ') p++;
        if (color_args(p, v, pct) < 3) return false;
        for (int i = 0; i < 3; i++) { rgb[i] = pct[i] ? v[i] / 100 : v[i]; if (lin) rgb[i] = srgb_gam(rgb[i]); }
        *out = rgbf_pack(rgb, v[3]);
        return true;
    }
    if (color_args(par + 1, v, pct) < 3) return false;
    if (fl == 5 && !strncmp(buf, "oklab", 5)) {
        oklab_to_srgb(pct[0] ? v[0] / 100 : v[0], pct[1] ? v[1] * 0.004f : v[1], pct[2] ? v[2] * 0.004f : v[2], rgb);
    } else if (fl == 5 && !strncmp(buf, "oklch", 5)) {
        float L = pct[0] ? v[0] / 100 : v[0], C = pct[1] ? v[1] * 0.004f : v[1], h = v[2] * PI_F / 180;
        oklab_to_srgb(L, C * fcos(h), C * fsin(h), rgb);
    } else if (fl == 3 && !strncmp(buf, "lab", 3)) {
        cielab_to_srgb(v[0], pct[1] ? v[1] * 1.25f : v[1], pct[2] ? v[2] * 1.25f : v[2], rgb);
    } else if (fl == 3 && !strncmp(buf, "lch", 3)) {
        float C = pct[1] ? v[1] * 1.5f : v[1], h = v[2] * PI_F / 180;
        cielab_to_srgb(v[0], C * fcos(h), C * fsin(h), rgb);
    } else if (fl == 3 && !strncmp(buf, "hwb", 3)) {
        float w = v[1] / 100, bk = v[2] / 100, hh = v[0] / 360;
        hh -= ffloor(hh);
        if (w + bk >= 1) { float g = w / (w + bk); rgb[0] = rgb[1] = rgb[2] = g; }
        else for (int i = 0; i < 3; i++) rgb[i] = hue2rgb(0, 1, hh + (1 - i) / 3.0f) * (1 - w - bk) + w;
    } else return false;
    *out = rgbf_pack(rgb, v[3]);
    return true;
}

bool css_color(const char *s, u32 *out);

/* color-mix(in <espaço>, c1 [p1], c2 [p2]) (CSS Color 5, 3.1): mistura pré-multiplicada pelo alfa; sRGB e
 * srgb-linear no próprio espaço, o resto (oklab, oklch, lab, lch, hsl...) em Oklab */
static bool css_color_mix(const char *buf, u32 *out) {
    const char *p = buf + 10;
    while (*p == ' ') p++;
    if (strncmp(p, "in ", 3)) return false;
    p += 3;
    while (*p == ' ') p++;
    int space = !strncmp(p, "srgb-linear", 11) ? 1 : !strncmp(p, "srgb", 4) ? 0 : 2;
    /* separa os três itens de primeiro nível */
    const char *it[3];
    int il[3], ni = 0, depth = 0;
    const char *st = p;
    for (const char *q = p;; q++) {
        if (*q == '(') depth++;
        else if (*q == ')') { if (!depth) { if (ni < 3) { it[ni] = st; il[ni++] = (int)(q - st); } break; } depth--; }
        else if (!*q) return false;
        else if (*q == ',' && !depth) { if (ni < 3) { it[ni] = st; il[ni++] = (int)(q - st); } st = q + 1; }
    }
    if (ni != 3) return false;
    float pc[2] = {-1, -1}, c[2][4];
    for (int i = 0; i < 2; i++) {
        char tmp[200];
        int n = il[i + 1] < 199 ? il[i + 1] : 199;
        memcpy(tmp, it[i + 1], (usize)n);
        tmp[n] = 0;
        while (n && tmp[n - 1] == ' ') tmp[--n] = 0;
        /* porcentagem no fim ou no começo do item */
        char *sp = strrchr(tmp, ' ');
        if (n && tmp[n - 1] == '%' && sp) { pc[i] = (float)atoi(sp + 1); const char *q = sp + 1; bool ok; pc[i] = parse_num(&q, &ok); *sp = 0; }
        else {
            char *a = tmp;
            while (*a == ' ') a++;
            if (isdigit((u8)*a) || *a == '.') {
                const char *q = a; bool ok;
                float x = parse_num(&q, &ok);
                if (ok && *q == '%') { pc[i] = x; memmove(tmp, q + 1, strlen(q + 1) + 1); }
            }
        }
        u32 col;
        if (!css_color(tmp, &col)) return false;
        c[i][0] = ((col >> 16) & 255) / 255.0f; c[i][1] = ((col >> 8) & 255) / 255.0f; c[i][2] = (col & 255) / 255.0f;
        c[i][3] = (col >> 24) / 255.0f;
    }
    if (pc[0] < 0 && pc[1] < 0) pc[0] = pc[1] = 50;
    else if (pc[0] < 0) pc[0] = 100 - pc[1];
    else if (pc[1] < 0) pc[1] = 100 - pc[0];
    float sum = pc[0] + pc[1];
    if (sum <= 0) return false;
    float amul = sum < 100 ? sum / 100 : 1;
    float w0 = pc[0] / sum, w1 = pc[1] / sum;
    float v[2][3];
    for (int i = 0; i < 2; i++) {
        if (space == 0) for (int k = 0; k < 3; k++) v[i][k] = c[i][k];
        else if (space == 1) for (int k = 0; k < 3; k++) v[i][k] = srgb_lin(c[i][k]);
        else srgb_to_oklab(c[i], v[i]);
    }
    float A = c[0][3] * w0 + c[1][3] * w1, m[3], rgb[3];
    for (int k = 0; k < 3; k++) m[k] = A > 0 ? (v[0][k] * c[0][3] * w0 + v[1][k] * c[1][3] * w1) / A : 0;
    if (space == 0) for (int k = 0; k < 3; k++) rgb[k] = m[k];
    else if (space == 1) for (int k = 0; k < 3; k++) rgb[k] = srgb_gam(m[k]);
    else oklab_to_srgb(m[0], m[1], m[2], rgb);
    *out = rgbf_pack(rgb, A * amul);
    return true;
}

/* interpreta uma cor CSS (s pode conter espaços nas pontas) */
bool css_color(const char *s, u32 *out) {
    while (isspace(*s)) s++;
    char buf[256];
    int n = 0;
    while (s[n] && n < 255) { buf[n] = (char)tolower(s[n]); n++; }
    while (n && isspace(buf[n - 1])) n--;
    buf[n] = 0;
    if (!n) return false;
    if (!strncmp(buf, "light-dark(", 11)) {
        /* páginas são exibidas em aparência clara: usa o primeiro valor */
        char inner[256];
        int k = 0, depth = 0;
        for (const char *p = buf + 11; *p && k < 255; p++) {
            if (*p == '(') depth++;
            if (*p == ')') { if (!depth) break; depth--; }
            if (*p == ',' && !depth) break;
            inner[k++] = *p;
        }
        inner[k] = 0;
        return css_color(inner, out);
    }
    if (buf[0] == '#') {
        int h[8], k = 0;
        for (int i = 1; buf[i] && k < 8; i++) { int v = hexd(buf[i]); if (v < 0) return false; h[k++] = v; }
        if (k == 3) { *out = RGB(h[0] * 17, h[1] * 17, h[2] * 17); return true; }
        if (k == 4) { *out = RGBA(h[0] * 17, h[1] * 17, h[2] * 17, h[3] * 17); return true; }
        if (k == 6) { *out = RGB(h[0] * 16 + h[1], h[2] * 16 + h[3], h[4] * 16 + h[5]); return true; }
        if (k == 8) { *out = RGBA(h[0] * 16 + h[1], h[2] * 16 + h[3], h[4] * 16 + h[5], h[6] * 16 + h[7]); return true; }
        return false;
    }
    if (!strncmp(buf, "rgb", 3) || !strncmp(buf, "hsl", 3)) {
        bool hsl = buf[0] == 'h';
        const char *p = strchr(buf, '(');
        if (!p) return false;
        p++;
        float v[4] = {0, 0, 0, 1};
        int k = 0;
        while (*p && k < 4) {
            while (*p == ' ' || *p == ',' || *p == '/') p++;
            if (*p == ')' || !*p) break;
            bool ok;
            float x = parse_num(&p, &ok);
            if (!ok) return false;
            if (*p == '%') { p++; x = (hsl && k > 0 && k < 3) ? x / 100.0f : (k == 3 ? x / 100.0f : x * 2.55f); }
            else if (hsl && k == 0) { while (isalpha(*p)) p++; }
            v[k++] = x;
        }
        if (k < 3) return false;
        int r, g, b;
        if (hsl) {
            float hh = v[0] / 360.0f, ss = v[1], ll = v[2];
            hh -= ffloor(hh);
            float q = ll < 0.5f ? ll * (1 + ss) : ll + ss - ll * ss, pp2 = 2 * ll - q;
            r = (int)(hue2rgb(pp2, q, hh + 1.0f / 3) * 255 + 0.5f);
            g = (int)(hue2rgb(pp2, q, hh) * 255 + 0.5f);
            b = (int)(hue2rgb(pp2, q, hh - 1.0f / 3) * 255 + 0.5f);
        } else { r = (int)(v[0] + 0.5f); g = (int)(v[1] + 0.5f); b = (int)(v[2] + 0.5f); }
        int a = (int)(v[3] * 255 + 0.5f);
        *out = RGBA(CLAMP(r, 0, 255), CLAMP(g, 0, 255), CLAMP(b, 0, 255), CLAMP(a, 0, 255));
        return true;
    }
    if (!strncmp(buf, "color-mix(", 10)) return css_color_mix(buf, out);
    if (!strncmp(buf, "oklab(", 6) || !strncmp(buf, "oklch(", 6) || !strncmp(buf, "lab(", 4) || !strncmp(buf, "lch(", 4) ||
        !strncmp(buf, "hwb(", 4) || !strncmp(buf, "color(", 6)) return css_color_fn4(buf, out);
    if (!strcmp(buf, "transparent")) { *out = 0; return true; }
    for (u32 i = 0; i < ARRAY_LEN(named_colors); i++)
        if (!strcmp(named_colors[i].n, buf)) { *out = 0xFF000000u | named_colors[i].c; return true; }
    /* cores de sistema comuns */
    if (!strcmp(buf, "canvas") || !strcmp(buf, "window")) { *out = RGB(255, 255, 255); return true; }
    if (!strcmp(buf, "canvastext") || !strcmp(buf, "windowtext")) { *out = RGB(0, 0, 0); return true; }
    return false;
}

/* ============================================================ parser de folhas */
static void sheet_add(sheet_t *s, rule_t *r) {
    if (s->n == s->cap) {
        int nc = s->cap ? s->cap * 2 : 64;
        rule_t *nr = kmalloc(sizeof(rule_t) * (usize)nc);
        if (!nr) return;
        if (s->rules) { memcpy(nr, s->rules, sizeof(rule_t) * (usize)s->n); kfree(s->rules); }
        s->rules = nr;
        s->cap = nc;
    }
    if (s->n == s->cap) { sel_free(r->xs); return; }
    r->order = s->n;
    s->rules[s->n++] = *r;
    s->indexed = false;
}

static char *dupn(sheet_t *s, const char *p, int n) { return arena_strndup(&s->a, p, n); }

/* lê um identificador (com escapes simples) */
static const char *read_ident(const char *p, const char *e, char *out, int cap) {
    int n = 0;
    while (p < e && is_ident(*p)) {
        char c = *p++;
        if (c == '\\' && p < e) c = *p++;
        if (n < cap - 1) out[n++] = c;
    }
    out[n] = 0;
    return p;
}

/* o seletor usou algo que este casador aproxima (pseudo-classe desconhecida ou tratada como nunca/sempre, item de
   :is/:not descartado, flag de atributo, "of S"): a regra passa ao selector.c */
static bool g_lossy;

static bool parse_compound(sheet_t *s, const char **pp, const char *e, spart_t *sp, int *spec) {
    const char *p = *pp;
    bool any = false;
    char id[128];
    const char *cls[16];
    int ncls = 0;
    aselt_t at[8];
    int nat = 0;
    if (p < e && *p == '*') { p++; any = true; }
    else if (p < e && is_ident(*p) && *p != '-') {
        p = read_ident(p, e, id, sizeof id);
        for (char *q = id; *q; q++) *q = (char)tolower(*q);
        sp->tag = tag_lookup(id);
        if (!sp->tag) { sp->tag = -1; sp->tagname = dupn(s, id, (int)strlen(id)); }
        *spec += 1;
        any = true;
    }
    while (p < e) {
        if (*p == '#') {
            p = read_ident(p + 1, e, id, sizeof id);
            sp->id = dupn(s, id, (int)strlen(id));
            *spec += 10000;
        } else if (*p == '.') {
            p = read_ident(p + 1, e, id, sizeof id);
            if (ncls < 16) cls[ncls++] = dupn(s, id, (int)strlen(id));
            *spec += 100;
        } else if (*p == '[') {
            p++;
            p = skip_ws(p, e);
            p = read_ident(p, e, id, sizeof id);
            for (char *q = id; *q; q++) *q = (char)tolower(*q);
            aselt_t a = {dupn(s, id, (int)strlen(id)), NULL, AOP_EXISTS};
            p = skip_ws(p, e);
            if (p < e && *p != ']') {
                char op = *p;
                if (op == '=') { a.op = AOP_EQ; p++; }
                else if (p + 1 < e && p[1] == '=') {
                    a.op = op == '~' ? AOP_WORD : op == '^' ? AOP_PREFIX : op == '$' ? AOP_SUFFIX : op == '*' ? AOP_SUBSTR : AOP_DASH;
                    p += 2;
                } else return false;
                p = skip_ws(p, e);
                const char *vs = p, *ve;
                if (p < e && (*p == '"' || *p == '\'')) { char q = *p++; vs = p; while (p < e && *p != q) p++; ve = p; if (p < e) p++; }
                else { while (p < e && *p != ']' && !isspace(*p)) p++; ve = p; }
                a.val = dupn(s, vs, (int)(ve - vs));
                p = skip_ws(p, e);
                while (p < e && *p != ']') { if (!isspace(*p)) g_lossy = true; p++; } /* flags " i"/" s" */
            }
            if (p < e && *p == ']') p++;
            if (nat < 8) at[nat++] = a;
            *spec += 100;
        } else if (*p == ':') {
            p++;
            bool elem = false;
            if (p < e && *p == ':') { p++; elem = true; }
            p = read_ident(p, e, id, sizeof id);
            for (char *q = id; *q; q++) *q = (char)tolower(*q);
            const char *args = NULL, *args_e = NULL;
            if (p < e && *p == '(') {
                int depth = 1;
                args = ++p;
                while (p < e && depth) { if (*p == '(') depth++; else if (*p == ')') depth--; if (depth) p++; }
                args_e = p;
                if (p < e) p++;
            }
            *spec += elem || !strcmp(id, "before") || !strcmp(id, "after") ? 1 : 100;
            if (!strcmp(id, "before")) sp->pel = 1;
            else if (!strcmp(id, "after")) sp->pel = 2;
            else if ((!strcmp(id, "host") || !strcmp(id, "slotted")) && (!elem || args)) {
                bool slt = id[0] == 's';
                if (slt != elem) sp->pseudo |= PS_NEVER;
                else if (!slt) sp->pseudo |= PS_HOST;
                if (args) {
                    const char *r = skip_ws(args, args_e);
                    spart_t *in = arena_alloc(&s->a, sizeof(spart_t));
                    int dummy = 0;
                    if (!in) sp->pseudo |= PS_NEVER;
                    else {
                        memset(in, 0, sizeof *in);
                        if (!parse_compound(s, &r, args_e, in, &dummy) || skip_ws(r, args_e) != args_e) sp->pseudo |= PS_NEVER;
                        else if (slt) sp->slotted = in;
                        else sp->hostsel = in;
                        *spec += dummy;
                    }
                } else if (slt) sp->pseudo |= PS_NEVER;
            }
            else if (elem) sp->pseudo |= PS_NEVER;
            else if (!strcmp(id, "link") || !strcmp(id, "any-link")) sp->pseudo |= PS_LINK;
            /* sem histórico, todo link é não visitado: :visited nunca casa (Selectors 4, 9.2, e a regra de
               privacidade que os navegadores seguem para o querySelector) */
            else if (!strcmp(id, "visited")) sp->pseudo |= PS_NEVER;
            else if (!strcmp(id, "first-child")) sp->pseudo |= PS_FIRST;
            else if (!strcmp(id, "last-child")) sp->pseudo |= PS_LAST;
            else if (!strcmp(id, "only-child")) sp->pseudo |= PS_ONLY;
            else if (!strcmp(id, "root")) sp->pseudo |= PS_ROOT;
            else if (!strcmp(id, "empty")) sp->pseudo |= PS_EMPTY;
            else if (!strcmp(id, "checked")) sp->pseudo |= PS_CHECKED;
            else if (!strcmp(id, "first-of-type")) sp->pseudo |= PS_FIRST | PS_OF_TYPE;
            else if (!strcmp(id, "last-of-type")) sp->pseudo |= PS_LAST | PS_OF_TYPE;
            else if (!strcmp(id, "only-of-type")) sp->pseudo |= PS_ONLY | PS_OF_TYPE;
            else if (!strcmp(id, "enabled")) sp->pseudo |= PS_ENABLED;
            /* foco do documento (focus() do JS ou controle clicado); sem ponteiro, :focus-visible segue :focus */
            else if (!strcmp(id, "focus") || !strcmp(id, "focus-visible")) sp->pseudo |= PS_FOCUS;
            else if (!strcmp(id, "focus-within")) sp->pseudo |= PS_FOCUS_WITHIN;
            else if (!strcmp(id, "disabled")) sp->pseudo |= PS_DISABLED;
            else if (!strcmp(id, "required")) sp->pseudo |= PS_REQUIRED;
            else if (!strcmp(id, "optional")) sp->pseudo |= PS_OPTIONAL;
            else if (!strcmp(id, "hover") || !strcmp(id, "active") || !strcmp(id, "-moz-focusring") || !strcmp(id, "fullscreen"))
                sp->pseudo |= PS_NEVER;   /* estados de interação: o layout estático não os tem */
            else if (!strcmp(id, "read-write") || !strcmp(id, "read-only") || !strcmp(id, "placeholder-shown") ||
                     !strcmp(id, "target") || !strcmp(id, "indeterminate") || !strcmp(id, "invalid") || !strcmp(id, "modal")) {
                sp->pseudo |= PS_NEVER;   /* estado de formulário/documento: o selector.c sabe */
                g_lossy = true;
            }
            else if (!strcmp(id, "defined")) sp->pseudo |= PS_DEFINED;
            else if (!strcmp(id, "popover-open")) sp->pseudo |= PS_POPOPEN;
            else if (!strcmp(id, "valid") || !strcmp(id, "scope")) g_lossy = true;
            else if ((!strcmp(id, "nth-child") || !strcmp(id, "nth-last-child") || !strcmp(id, "nth-of-type") ||
                      !strcmp(id, "nth-last-of-type")) && args) {
                for (const char *q = args; q + 1 < args_e; q++) if ((q[0] == 'o' || q[0] == 'O') && (q[1] == 'f' || q[1] == 'F')) g_lossy = true;
                if (strstr(id, "last")) sp->pseudo |= PS_NTH_LAST;
                if (strstr(id, "type")) sp->pseudo |= PS_OF_TYPE;
                char a[24];
                int k = 0;
                for (const char *q = args; q < args_e && k < 23; q++) if (!isspace(*q)) a[k++] = (char)tolower(*q);
                a[k] = 0;
                sp->pseudo |= PS_NTH;
                if (!strcmp(a, "odd")) { sp->nth_a = 2; sp->nth_b = 1; }
                else if (!strcmp(a, "even")) { sp->nth_a = 2; sp->nth_b = 0; }
                else {
                    char *nn = strchr(a, 'n');
                    if (nn) {
                        *nn = 0;
                        sp->nth_a = (short)(a[0] == 0 || !strcmp(a, "+") ? 1 : !strcmp(a, "-") ? -1 : atoi(a));
                        sp->nth_b = (short)atoi(nn + 1);
                    } else { sp->nth_a = 0; sp->nth_b = (short)atoi(a); }
                }
            } else if ((!strcmp(id, "not") || !strcmp(id, "is") || !strcmp(id, "where") || !strcmp(id, "matches") ||
                        !strcmp(id, "-webkit-any") || !strcmp(id, "-moz-any")) && args) {
                /* lista de seletores compostos separados por vírgula */
                bool neg = !strcmp(id, "not");
                spart_t tmp[16];
                int n = 0;
                bool ok = true;
                for (const char *q = args; q < args_e && ok;) {
                    const char *ie = q;
                    int dp = 0;
                    while (ie < args_e && (dp || *ie != ',')) { if (*ie == '(') dp++; else if (*ie == ')') dp--; ie++; }
                    const char *r = skip_ws(q, ie);
                    int dummy = 0;
                    if (n >= 16) ok = false;
                    else {
                        memset(&tmp[n], 0, sizeof tmp[n]);
                        /* um item que não se entende (combinador, pseudo-elemento) nunca casa: some da lista */
                        if (parse_compound(s, &r, ie, &tmp[n], &dummy) && skip_ws(r, ie) == ie) n++;
                        else { g_lossy = true; if (neg) ok = false; }
                    }
                    q = ie < args_e ? ie + 1 : ie;
                }
                if (!strcmp(id, "where")) *spec -= 100;
                if (!ok) sp->pseudo |= PS_NEVER;
                else if (neg && n == 1 && !sp->neg) { sp->neg = arena_alloc(&s->a, sizeof(spart_t)); *sp->neg = tmp[0]; }
                else if (!n) { if (!neg) sp->pseudo |= PS_NEVER; }
                else {
                    sgroup_t *g = arena_alloc(&s->a, sizeof(sgroup_t));
                    g->v = arena_alloc(&s->a, sizeof(spart_t) * (usize)n);
                    memcpy(g->v, tmp, sizeof(spart_t) * (usize)n);
                    g->n = n;
                    g->neg = neg;
                    g->next = sp->grp;
                    sp->grp = g;
                }
            } else if (!strcmp(id, "dir") && args) {
                const char *q = skip_ws(args, args_e);
                if (!strncasecmp(q, "ltr", 3)) sp->pseudo |= PS_DIR_LTR;
                else if (!strncasecmp(q, "rtl", 3)) sp->pseudo |= PS_DIR_RTL;
                else sp->pseudo |= PS_NEVER;
            } else if (!strcmp(id, "lang") && args) {
                const char *q = skip_ws(args, args_e), *qe = args_e;
                while (qe > q && (isspace(qe[-1]) || qe[-1] == '"' || qe[-1] == '\'')) qe--;
                while (q < qe && (*q == '"' || *q == '\'')) q++;
                sp->lang = arena_strndup(&s->a, q, (int)(qe - q));
            } else { sp->pseudo |= PS_NEVER; g_lossy = true; } /* o que não se conhece */
        } else break;
        any = true;
    }
    if (ncls) {
        sp->cls = arena_alloc(&s->a, sizeof(char *) * (usize)ncls);
        memcpy(sp->cls, cls, sizeof(char *) * (usize)ncls);
        sp->ncls = ncls;
    }
    if (nat) {
        sp->attrs = arena_alloc(&s->a, sizeof(aselt_t) * (usize)nat);
        memcpy(sp->attrs, at, sizeof(aselt_t) * (usize)nat);
        sp->nattrs = nat;
    }
    *pp = p;
    return any;
}

static bool parse_selector(sheet_t *s, const char *p, const char *e, rule_t *r) {
    spart_t parts[24];
    int n = 0, spec = 0;
    char comb = 0;
    p = skip_ws(p, e);
    while (p < e) {
        if (n == 24) return false;
        memset(&parts[n], 0, sizeof(spart_t));
        if (!parse_compound(s, &p, e, &parts[n], &spec)) return false;
        parts[n].comb = comb;
        n++;
        const char *q = skip_ws(p, e);
        if (q >= e) break;
        if (*q == '>' || *q == '+' || *q == '~') { comb = *q; p = skip_ws(q + 1, e); }
        else if (q > p) { comb = ' '; p = q; }
        else return false;
    }
    if (!n) return false;
    r->parts = arena_alloc(&s->a, sizeof(spart_t) * (usize)n);
    memcpy(r->parts, parts, sizeof(spart_t) * (usize)n);
    r->nparts = n;
    r->spec = spec;
    return true;
}

/* propriedades lógicas (CSS Logical Properties 1) no modo de escrita horizontal-tb, ltr: viram as físicas. split: o valor
 * tem até dois componentes (início e fim); sem split, o valor inteiro vai para as duas. */
static const struct { const char *n, *a, *b; bool split; } logical_props[] = {
    {"margin-inline", "margin-left", "margin-right", true}, {"margin-block", "margin-top", "margin-bottom", true},
    {"margin-inline-start", "margin-left", NULL, false}, {"margin-inline-end", "margin-right", NULL, false},
    {"margin-block-start", "margin-top", NULL, false}, {"margin-block-end", "margin-bottom", NULL, false},
    {"padding-inline", "padding-left", "padding-right", true}, {"padding-block", "padding-top", "padding-bottom", true},
    {"padding-inline-start", "padding-left", NULL, false}, {"padding-inline-end", "padding-right", NULL, false},
    {"padding-block-start", "padding-top", NULL, false}, {"padding-block-end", "padding-bottom", NULL, false},
    {"inset-inline", "left", "right", true}, {"inset-block", "top", "bottom", true},
    {"inset-inline-start", "left", NULL, false}, {"inset-inline-end", "right", NULL, false},
    {"inset-block-start", "top", NULL, false}, {"inset-block-end", "bottom", NULL, false},
    {"inline-size", "width", NULL, false}, {"block-size", "height", NULL, false},
    {"min-inline-size", "min-width", NULL, false}, {"max-inline-size", "max-width", NULL, false},
    {"min-block-size", "min-height", NULL, false}, {"max-block-size", "max-height", NULL, false},
    {"border-inline", "border-left", "border-right", false}, {"border-block", "border-top", "border-bottom", false},
    {"border-inline-start", "border-left", NULL, false}, {"border-inline-end", "border-right", NULL, false},
    {"border-block-start", "border-top", NULL, false}, {"border-block-end", "border-bottom", NULL, false},
    {"border-inline-width", "border-left-width", "border-right-width", true},
    {"border-block-width", "border-top-width", "border-bottom-width", true},
    {"border-inline-color", "border-left-color", "border-right-color", true},
    {"border-block-color", "border-top-color", "border-bottom-color", true},
    {"border-inline-style", "border-left-style", "border-right-style", true},
    {"border-block-style", "border-top-style", "border-bottom-style", true},
    {"border-inline-start-width", "border-left-width", NULL, false}, {"border-inline-end-width", "border-right-width", NULL, false},
    {"border-block-start-width", "border-top-width", NULL, false}, {"border-block-end-width", "border-bottom-width", NULL, false},
    {"border-inline-start-color", "border-left-color", NULL, false}, {"border-inline-end-color", "border-right-color", NULL, false},
    {"border-block-start-color", "border-top-color", NULL, false}, {"border-block-end-color", "border-bottom-color", NULL, false},
    {"border-inline-start-style", "border-left-style", NULL, false}, {"border-inline-end-style", "border-right-style", NULL, false},
    {"border-block-start-style", "border-top-style", NULL, false}, {"border-block-end-style", "border-bottom-style", NULL, false},
    {"border-start-start-radius", "border-top-left-radius", NULL, false}, {"border-start-end-radius", "border-top-right-radius", NULL, false},
    {"border-end-start-radius", "border-bottom-left-radius", NULL, false}, {"border-end-end-radius", "border-bottom-right-radius", NULL, false},
};

/* divide um valor em até dois componentes de primeiro nível (fora de parênteses); devolve quantos achou */
static int split2(const char *vs, const char *ve, const char **s0, const char **e0, const char **s1, const char **e1) {
    int n = 0, depth = 0;
    const char *p = vs;
    while (p < ve) {
        while (p < ve && isspace(*p)) p++;
        if (p >= ve) break;
        const char *st = p;
        while (p < ve && (depth > 0 || !isspace(*p))) { if (*p == '(') depth++; else if (*p == ')') depth--; p++; }
        if (n == 0) { *s0 = st; *e0 = p; }
        else if (n == 1) { *s1 = st; *e1 = p; }
        n++;
    }
    return n;
}

/* lê declarações "a: b; c: d" para um vetor no arena */
static int parse_decls(arena_t *a, const char *p, const char *e, decl_t **out) {
    decl_t stk[64], *tmp = stk;
    int n = 0, cap = 64;
    while (p < e) {
        p = skip_ws(p, e);
        const char *ns = p;
        while (p < e && *p != ':' && *p != ';') p++;
        if (p >= e || *p == ';') { p++; continue; }
        const char *ne = p;
        while (ne > ns && isspace(ne[-1])) ne--;
        p++;
        const char *vs = skip_ws(p, e);
        int depth = 0;
        char quote = 0;
        while (p < e) {
            if (quote) { if (*p == quote) quote = 0; }
            else if (*p == '"' || *p == '\'') quote = *p;
            else if (*p == '(') depth++;
            else if (*p == ')') depth--;
            else if (*p == ';' && depth <= 0) break;
            p++;
        }
        const char *ve = p;
        if (p < e) p++;
        while (ve > vs && isspace(ve[-1])) ve--;
        char name[40];
        int nl = 0;
        for (const char *q = ns; q < ne && nl < 39; q++) name[nl++] = (char)tolower(*q);
        name[nl] = 0;
        bool custom = ne - ns > 2 && ns[0] == '-' && ns[1] == '-';
        int prop = custom ? P_CUSTOM : prop_lookup(name);
        int lg = -1;
        if (!prop && !custom)
            for (u32 i = 0; i < ARRAY_LEN(logical_props); i++) if (!strcmp(logical_props[i].n, name)) { lg = (int)i; break; }
        if (lg >= 0) {
            bool limp = false;
            const char *lve = ve, *lb = NULL;
            for (const char *q = vs; q < lve; q++) if (*q == '!') lb = q;
            if (lb) {
                const char *q = skip_ws(lb + 1, lve);
                if (lve - q >= 9 && !strncasecmp(q, "important", 9)) { limp = true; lve = lb; while (lve > vs && isspace(lve[-1])) lve--; }
            }
            const char *s0 = vs, *e0 = lve, *s1 = vs, *e1 = lve;
            if (logical_props[lg].split) {
                int k = split2(vs, lve, &s0, &e0, &s1, &e1);
                if (k == 1) { s1 = s0; e1 = e0; }
                else if (k != 2) { s0 = s1 = vs; e0 = e1 = lve; }   /* 0 ou 3+ componentes: o valor inteiro (inválido de todo jeito) */
            }
            for (int w = 0; w < 2; w++) {
                const char *pn = w ? logical_props[lg].b : logical_props[lg].a;
                int pp = pn ? prop_lookup(pn) : 0;
                if (!pp) continue;
                if (n == cap) {
                    decl_t *g = kmalloc(sizeof(decl_t) * (usize)cap * 2);
                    if (!g) break;
                    memcpy(g, tmp, sizeof(decl_t) * (usize)n);
                    if (tmp != stk) kfree(tmp);
                    tmp = g;
                    cap *= 2;
                }
                tmp[n].prop = (u16)pp;
                tmp[n].important = limp;
                tmp[n].val = w ? arena_strndup(a, s1, (int)(e1 - s1)) : arena_strndup(a, s0, (int)(e0 - s0));
                tmp[n].cname = NULL;
                n++;
            }
            continue;
        }
        if (!prop) {
            if (!strcmp(name, "-webkit-box-shadow")) prop = P_BOX_SHADOW;
            else if (!strcmp(name, "-webkit-transform")) prop = P_TRANSFORM;
            else if (!strcmp(name, "-webkit-backdrop-filter")) prop = P_BACKDROP_FILTER;
            else if (!strcmp(name, "overflow-x")) prop = P_OVERFLOW_X;
            else if (!strcmp(name, "overflow-y")) prop = P_OVERFLOW_Y;
            else if (!strcmp(name, "grid-gap")) prop = P_GAP;
            else if (!strcmp(name, "grid-row-gap")) prop = P_ROW_GAP;
            else if (!strcmp(name, "grid-column-gap")) prop = P_COLUMN_GAP;
            else if (nl > 0 && nl < 39) prop = P_OTHER;
            else continue;
        }
        bool imp = false;
        const char *bang = NULL;
        for (const char *q = vs; q < ve; q++) if (*q == '!') bang = q;
        if (bang) {
            const char *q = skip_ws(bang + 1, ve);
            if (ve - q >= 9 && !strncasecmp(q, "important", 9)) { imp = true; ve = bang; while (ve > vs && isspace(ve[-1])) ve--; }
        }
        if (n == cap) {
            /* o :root de muitos sites declara centenas de variáveis */
            decl_t *g = kmalloc(sizeof(decl_t) * (usize)cap * 2);
            if (!g) break;
            memcpy(g, tmp, sizeof(decl_t) * (usize)n);
            if (tmp != stk) kfree(tmp);
            tmp = g;
            cap *= 2;
        }
        tmp[n].prop = (u16)prop;
        tmp[n].important = imp;
        tmp[n].val = arena_strndup(a, vs, (int)(ve - vs));
        tmp[n].cname = custom ? arena_strndup(a, ns, (int)(ne - ns)) : prop == P_OTHER ? arena_strndup(a, name, nl) : NULL;
        n++;
    }
    if (!n) { *out = NULL; if (tmp != stk) kfree(tmp); return 0; }
    *out = arena_alloc(a, sizeof(decl_t) * (usize)n);
    memcpy(*out, tmp, sizeof(decl_t) * (usize)n);
    if (tmp != stk) kfree(tmp);
    return n;
}

static float mq_term(const char **pp) {
    const char *p = *pp;
    while (isspace(*p)) p++;
    float v;
    if (!strncmp(p, "calc(", 5) || *p == '(') {
        p += *p == '(' ? 1 : 5;
        /* calc() de media query: soma e subtração de comprimentos, produto e divisão por números */
        v = mq_term(&p);
        for (;;) {
            while (isspace(*p)) p++;
            char op = *p;
            if (op != '+' && op != '-' && op != '*' && op != '/') break;
            p++;
            float w = mq_term(&p);
            v = op == '+' ? v + w : op == '-' ? v - w : op == '*' ? v * w : w ? v / w : v;
        }
        if (*p == ')') p++;
    } else {
        bool ok;
        v = parse_num(&p, &ok);
        if (!ok) v = 0;
        if (!strncmp(p, "rem", 3)) { v *= 16; p += 3; }
        else if (!strncmp(p, "em", 2)) { v *= 16; p += 2; }
        else if (!strncmp(p, "px", 2)) p += 2;
    }
    *pp = p;
    return v;
}
static float mq_len(const char *p) { return mq_term(&p); }

/* primeiro de < ou > em p (o kernel não tem strpbrk) */
static char *mq_cmp(char *p) {
    for (; *p; p++) if (*p == '<' || *p == '>') return p;
    return NULL;
}

/* fecha o parêntese que abre em p[-1], respeitando os aninhados (calc) */
static char *mq_close(char *p) {
    int d = 1;
    for (; *p; p++) {
        if (*p == '(') d++;
        else if (*p == ')' && --d == 0) return p;
    }
    return NULL;
}

/* avalia uma media query simples */
static bool media_ok(const char *p, const char *e, int vw) {
    char q[256];
    int n = 0;
    for (; p < e && n < 255; p++) q[n++] = (char)tolower(*p);
    q[n] = 0;
    char *save = q;
    bool any_true = false;
    while (save && *save) {
        char *comma = strchr(save, ',');
        if (comma) *comma = 0;
        char *part = save;
        save = comma ? comma + 1 : NULL;
        bool neg = false, res = true;
        while (isspace(*part)) part++;
        if (!strncmp(part, "not ", 4)) { neg = true; part += 4; }
        if (strstr(part, "print") || strstr(part, "speech") || strstr(part, "tv")) res = false;
        char *f = part;
        while ((f = strchr(f, '(')) != NULL) {
            f++;
            char *cl = mq_close(f);
            if (cl) *cl = 0;
            /* sintaxe de intervalo: (width >= 1120px), (width < 40em), (400px <= width <= 700px) */
            if (mq_cmp(f) && strstr(f, "width") && !strchr(f, ':')) {
                char *w = strstr(f, "width");
                for (char *x = f; x && *x; ) {
                    char *o = mq_cmp(x);
                    if (!o) break;
                    bool lt = *o == '<', eq = o[1] == '=';
                    char *after = o + 1 + eq;
                    /* o lado com número é o outro operando de width */
                    float v;
                    bool width_left = o > w;
                    if (width_left) v = mq_len(after);
                    else { char *b = x; while (isspace(*b)) b++; v = mq_len(b); }
                    float a = width_left ? (float)vw : v, b2 = width_left ? v : (float)vw;
                    bool ok = lt ? (eq ? a <= b2 : a < b2) : (eq ? a >= b2 : a > b2);
                    if (!ok) res = false;
                    x = after;
                    if (!width_left) x = w + 5;
                }
                if (!cl) break;
                f = cl + 1;
                continue;
            }
            char *colon = strchr(f, ':');
            char feat[48] = {0};
            int k = 0;
            for (char *x = f; *x && x != colon && k < 47; x++) if (!isspace(*x)) feat[k++] = *x;
            const char *val = colon ? colon + 1 : "";
            while (isspace(*val)) val++;
            if (!strcmp(feat, "min-width")) { if (vw < mq_len(val)) res = false; }
            else if (!strcmp(feat, "max-width")) { if (vw > mq_len(val)) res = false; }
            else if (!strcmp(feat, "prefers-color-scheme")) { if (strncmp(val, "light", 5)) res = false; }
            else if (strstr(feat, "resolution") || strstr(feat, "pixel-ratio") || strstr(feat, "reduced-motion") ||
                     strstr(feat, "max-height") || strstr(feat, "forced-colors") || strstr(feat, "contrast")) res = false;
            if (!cl) break;
            f = cl + 1;
        }
        if (neg) res = !res;
        if (res) any_true = true;
    }
    return any_true;
}

/* media query de <source media> e de folhas <link media> (mesma avaliação do @media) */
bool css_media_ok(const char *q, int vw) { return !q || !*q || media_ok(q, q + strlen(q), vw); }

static const char *match_brace(const char *p, const char *e) {
    int depth = 0;
    char quote = 0;
    for (; p < e; p++) {
        if (quote) { if (*p == quote) quote = 0; continue; }
        if (*p == '"' || *p == '\'') quote = *p;
        else if (*p == '{') depth++;
        else if (*p == '}') { depth--; if (depth == 0) return p; }
    }
    return e;
}

static bool supports_cond(const char *p, const char *e);
static void property_rule(sheet_t *s, const char *name_s, const char *name_e, const char *b, const char *e);

/* :host e ::slotted casam através da fronteira da sombra: ficam com este casador */
static bool shadow_sel(const char *p, const char *e) {
    for (; p + 4 <= e; p++) if (!strncasecmp(p, "host", 4) || (p + 7 <= e && !strncasecmp(p, "slotted", 7))) return true;
    return false;
}

/* troca a regra pela forma casada pelo selector.c; false: o seletor é inválido também lá (a regra cai) */
static bool add_xsel(sheet_t *s, rule_t *r, const char *p, const char *e) {
    sel_list *xl = sel_parse(p, (int)(e - p));
    if (!xl) return false;
    int spec;
    const char *id, *cls;
    bool pelem;
    sel_info(xl, &spec, &id, &cls, &pelem);
    spart_t *sp = arena_alloc(&s->a, sizeof(spart_t));
    if (pelem || !sp) { sel_free(xl); return false; }   /* pseudo-elemento: o selector.c nunca casa */
    memset(sp, 0, sizeof *sp);
    if (id) sp->id = dupn(s, id, (int)strlen(id));
    else if (cls) {
        sp->cls = arena_alloc(&s->a, sizeof(char *));
        if (sp->cls) { sp->cls[0] = dupn(s, cls, (int)strlen(cls)); sp->ncls = 1; }
    }
    r->parts = sp;
    r->nparts = 1;
    r->spec = spec;
    r->xs = xl;
    return true;
}

static void parse_rules(sheet_t *s, const char *p, const char *e) {
    while (p < e) {
        p = skip_ws(p, e);
        if (p >= e) break;
        if (*p == '}' || *p == ';') { p++; continue; }
        /* <!-- e --> (CDO/CDC) e os marcadores de CDATA do XHTML (<style><![CDATA[ ... ]]></style>) */
        if (e - p >= 9 && !strncmp(p, "<![CDATA[", 9)) { p += 9; continue; }
        if (e - p >= 3 && !strncmp(p, "]]>", 3)) { p += 3; continue; }
        if (e - p >= 4 && !strncmp(p, "<!--", 4)) { p += 4; continue; }
        if (e - p >= 3 && !strncmp(p, "-->", 3)) { p += 3; continue; }
        if (*p == '<') { p++; continue; }
        if (*p == '@') {
            char name[32];
            const char *q = read_ident(p + 1, e, name, sizeof name);
            const char *semi = q, *brace = q;
            while (semi < e && *semi != ';' && *semi != '{') semi++;
            brace = semi;
            if (brace < e && *brace == '{') {
                const char *close = match_brace(brace, e);
                if (!strcasecmp(name, "media") && media_ok(q, brace, s->vw)) parse_rules(s, brace + 1, close);
                else if (!strcasecmp(name, "supports")) { if (supports_cond(q, brace)) parse_rules(s, brace + 1, close); }
                else if (!strcasecmp(name, "property")) property_rule(s, q, brace, brace + 1, close);
                else if (!strcasecmp(name, "layer") || !strcasecmp(name, "document") || !strcasecmp(name, "container") ||
                         !strcasecmp(name, "scope") || !strcasecmp(name, "starting-style")) parse_rules(s, brace + 1, close);
                p = close < e ? close + 1 : e;
            } else p = semi < e ? semi + 1 : e;
            continue;
        }
        const char *brace = p;
        while (brace < e && *brace != '{') brace++;
        if (brace >= e) break;
        const char *close = match_brace(brace, e);
        rule_t base = {0};
        base.ndecls = parse_decls(&s->a, brace + 1, close, &base.decls);
        if (base.ndecls) {
            /* separa a lista de seletores por vírgulas */
            const char *ss = p;
            int depth = 0;
            for (const char *q = p; q <= brace; q++) {
                if (q < brace && (*q == '(' || *q == '[')) depth++;
                else if (q < brace && (*q == ')' || *q == ']')) depth--;
                if (q == brace || (*q == ',' && depth == 0)) {
                    rule_t r = base;
                    g_lossy = false;
                    bool ok = parse_selector(s, ss, q, &r);
                    if ((!ok || g_lossy) && !(ok && r.parts[r.nparts - 1].pel) && !shadow_sel(ss, q)) ok = add_xsel(s, &r, ss, q) || ok;
                    if (ok) sheet_add(s, &r);
                    ss = q + 1;
                }
            }
        }
        p = close < e ? close + 1 : e;
    }
}

sheet_t *css_parse(const char *src, int len, int vw, sheet_t *s) {
    if (!s) { s = kcalloc(1, sizeof(sheet_t)); if (!s) return NULL; }
    s->vw = vw;
    /* remove comentários */
    char *buf = kmalloc((usize)len + 1);
    if (!buf) return s;
    int n = 0;
    for (int i = 0; i < len; i++) {
        if (src[i] == '/' && i + 1 < len && src[i + 1] == '*') {
            i += 2;
            while (i + 1 < len && !(src[i] == '*' && src[i + 1] == '/')) i++;
            i++;
            buf[n++] = ' ';
            continue;
        }
        buf[n++] = src[i];
    }
    buf[n] = 0;
    parse_rules(s, buf, buf + n);
    kfree(buf);
    return s;
}

static bool match_from(rule_t *r, int i, node_t *n);

/* seletor avulso para o DOM (querySelector, matches, closest): a lista inteira tem de ser válida e sem pseudo-elemento */
sheet_t *css_sel_compile(const char *sel, int len) {
    sheet_t *s = kcalloc(1, sizeof(sheet_t));
    if (!s) return NULL;
    const char *e = sel + len, *ss = sel;
    int depth = 0;
    char quote = 0;
    for (const char *q = sel; q <= e; q++) {
        if (q < e && quote) { if (*q == '\\' && q + 1 < e) q++; else if (*q == quote) quote = 0; continue; }
        if (q < e && (*q == '"' || *q == '\'')) { quote = *q; continue; }
        if (q < e && (*q == '(' || *q == '[')) depth++;
        else if (q < e && (*q == ')' || *q == ']')) depth--;
        if (q == e || (*q == ',' && depth == 0)) {
            rule_t r = {0};
            if (!parse_selector(s, ss, q, &r) || !r.nparts || r.parts[r.nparts - 1].pel) { css_free(s); return NULL; }
            sheet_add(s, &r);
            ss = q + 1;
        }
    }
    if (!s->n || depth || quote) { css_free(s); return NULL; }
    return s;
}

bool css_sel_match(sheet_t *s, node_t *n) {
    if (!s || !n || n->type != N_ELEM) return false;
    for (int i = 0; i < s->n; i++) if (match_from(&s->rules[i], s->rules[i].nparts - 1, n)) return true;
    return false;
}

void css_free(sheet_t *s) {
    if (!s) return;
    kfree(s->preg);
    for (int i = 0; i < s->n; i++) sel_free(s->rules[i].xs);
    kfree(s->rules);
    kfree(s->ix);
    arena_free(&s->a);
    kfree(s);
}

/* ============================================================ índice de regras */
static u32 bucket_of(u8 type, const char *name, int tag) {
    return ((type & 3) == 2 ? (u32)tag * 2654435761u + type : hash_str(type, name)) % IBUCKETS;
}

static void index_add(sheet_t *s, u8 type, const char *name, int rule, int tag) {
    if (s->nix == s->cix) {
        int nc = s->cix ? s->cix * 2 : 256;
        ientry_t *ni = kmalloc(sizeof(ientry_t) * (usize)nc);
        if (!ni) return;
        if (s->ix) { memcpy(ni, s->ix, sizeof(ientry_t) * (usize)s->nix); kfree(s->ix); }
        s->ix = ni;
        s->cix = nc;
    }
    u32 b = bucket_of(type, name, tag);
    ientry_t *en = &s->ix[s->nix];
    en->type = type; en->name = name; en->rule = rule; en->next = -1; en->tag = tag;
    /* mantém a ordem das regras: insere no fim da cadeia */
    if (s->buckets[b] < 0) s->buckets[b] = s->nix;
    else {
        int k = s->buckets[b];
        while (s->ix[k].next >= 0) k = s->ix[k].next;
        s->ix[k].next = s->nix;
    }
    s->nix++;
}

/* ------------------------------------------------------------ filtro de Bloom dos ancestrais
 * Contador por posição: cada elemento soma as chaves dele ao descer e tira ao voltar. Uma regra cujo seletor exige
 * um ancestral com tal classe/id/tag é descartada sem subir a árvore quando a chave não está no filtro. */
#define BLOOM_N 8192
static u16 bloom_key(u8 type, const char *s, int len, int tag) {
    u32 h = 2166136261u ^ type;
    if (type == 2) h = (h ^ (u32)tag) * 16777619u;
    else for (int i = 0; i < len; i++) h = (h ^ (u8)s[i]) * 16777619u;
    return (u16)((h ^ (h >> 13)) % BLOOM_N);
}

static void rule_anc(rule_t *r) {
    r->nanc = 0;
    for (int i = 0; i + 1 < r->nparts; i++) {
        char c = r->parts[i + 1].comb;
        if (c != ' ' && c != '>') continue;
        spart_t *p = &r->parts[i];
        if (p->id && r->nanc < 6) r->anc[r->nanc++] = bloom_key(0, p->id, (int)strlen(p->id), 0);
        for (int k = 0; k < p->ncls && r->nanc < 6; k++) r->anc[r->nanc++] = bloom_key(1, p->cls[k], (int)strlen(p->cls[k]), 0);
        if (p->tag > 0 && r->nanc < 6) r->anc[r->nanc++] = bloom_key(2, NULL, 0, p->tag);
    }
}

/* soma (d = 1) ou tira (d = -1) as chaves de um elemento */
static void bloom_node(u16 *bf, node_t *n, int d) {
    if (!bf || n->type != N_ELEM) return;
    if (n->tag > 0) bf[bloom_key(2, NULL, 0, n->tag)] += (u16)d;
    const char *id = node_attr(n, "id");
    if (id && *id) bf[bloom_key(0, id, (int)strlen(id), 0)] += (u16)d;
    const char *cls = node_attr(n, "class");
    for (const char *p = cls; p && *p;) {
        while (*p && isspace(*p)) p++;
        const char *st = p;
        while (*p && !isspace(*p)) p++;
        if (p > st) bf[bloom_key(1, st, (int)(p - st), 0)] += (u16)d;
    }
}

static bool bloom_pass(const u16 *bf, const rule_t *r) {
    if (!bf) return true;
    for (int i = 0; i < r->nanc; i++) if (!bf[r->anc[i]]) return false;
    return true;
}

static void build_index(sheet_t *s) {
    s->nix = 0;
    for (int i = 0; i < IBUCKETS; i++) s->buckets[i] = -1;
    for (int i = 0; i < s->n; i++) rule_anc(&s->rules[i]);
    for (int i = 0; i < s->n; i++) {
        spart_t *r = &s->rules[i].parts[s->rules[i].nparts - 1];
        /* regras de pseudo-elemento ficam num índice à parte (tipos 4..7) */
        u8 b = r->pel ? 4 : 0;
        if (r->pel) s->has_pel = true;
        if (r->slotted || (r->pseudo & PS_HOST)) index_add(s, b + 3, "*", i, 0);   /* casam outro nó: sem chave */
        else if (r->id) index_add(s, b, r->id, i, 0);
        else if (r->ncls) index_add(s, b + 1, r->cls[0], i, 0);
        else if (r->tag > 0) index_add(s, b + 2, "", i, r->tag);
        else index_add(s, b + 3, "*", i, 0);
    }
    s->indexed = true;
}

/* ============================================================ casamento */
static bool has_class(node_t *n, const char *c) {
    const char *v = node_attr(n, "class");
    if (!v) return false;
    int cl = (int)strlen(c);
    const char *p = v;
    while (*p) {
        while (*p && isspace(*p)) p++;
        const char *s = p;
        while (*p && !isspace(*p)) p++;
        if (p - s == cl && !strncmp(s, c, (usize)cl)) return true;
    }
    return false;
}

static node_t *prev_elem(node_t *n) { for (n = n->prev; n; n = n->prev) if (n->type == N_ELEM) return n; return NULL; }
static node_t *next_elem(node_t *n) { for (n = n->next; n; n = n->next) if (n->type == N_ELEM) return n; return NULL; }

static bool same_type(node_t *a, node_t *b) {
    return a->tag == b->tag && (a->tag != T_UNKNOWN || !strcasecmp(a->name, b->name));
}

/* há irmão elemento antes (after = false) ou depois, do mesmo tipo se of_type */
static bool sib_elem(node_t *n, bool after, bool of_type) {
    for (node_t *q = after ? next_elem(n) : prev_elem(n); q; q = after ? next_elem(q) : prev_elem(q))
        if (!of_type || same_type(q, n)) return true;
    return false;
}

static bool attr_match(node_t *n, aselt_t *a) {
    const char *v = node_attr(n, a->name);
    if (!v) return false;
    if (a->op == AOP_EXISTS) return true;
    int vl = (int)strlen(a->val), l = (int)strlen(v);
    switch (a->op) {
    case AOP_EQ: return !strcasecmp(v, a->val) && (!strcmp(a->name, "type") || !strcmp(v, a->val));
    case AOP_PREFIX: return vl && l >= vl && !strncmp(v, a->val, (usize)vl);
    case AOP_SUFFIX: return vl && l >= vl && !strcmp(v + l - vl, a->val);
    case AOP_SUBSTR: return vl && strstr(v, a->val);
    case AOP_DASH: return !strcmp(v, a->val) || (l > vl && !strncmp(v, a->val, (usize)vl) && v[vl] == '-');
    case AOP_WORD: {
        const char *p = v;
        while (*p) {
            while (*p && isspace(*p)) p++;
            const char *s = p;
            while (*p && !isspace(*p)) p++;
            if (p - s == vl && !strncmp(s, a->val, (usize)vl)) return true;
        }
        return false;
    }
    }
    return false;
}

/* direcionalidade do elemento (HTML, "the directionality"): o dir mais próximo; dir=auto pelo primeiro caractere forte */
static int text_dir(node_t *n) {
    for (node_t *c = n->first; c; c = c->next) {
        if (c->type == N_TEXT && c->text) {
            const u8 *t = (const u8 *)c->text;
            for (int i = 0; i < c->len; i++) {
                u8 b = t[i];
                if ((b >= 'A' && b <= 'Z') || (b >= 'a' && b <= 'z')) return 0;
                if (b == 0xD6 || b == 0xD7 || (b >= 0xD8 && b <= 0xDB) || b == 0xDC || b == 0xDD) return 1;   /* hebraico e árabe */
            }
        } else if (c->type == N_ELEM && !node_attr(c, "dir") && c->tag != T_SCRIPT && c->tag != T_STYLE) {
            int r = text_dir(c);
            if (r >= 0) return r;
        }
    }
    return -1;
}

static bool node_rtl(node_t *n) {
    for (node_t *a = n; a; a = a->parent) {
        if (a->type != N_ELEM) continue;
        const char *d = node_attr(a, "dir");
        if (!d) continue;
        if (!strcasecmp(d, "rtl")) return true;
        if (!strcasecmp(d, "ltr")) return false;
        if (!strcasecmp(d, "auto")) return text_dir(a) == 1;
    }
    return false;
}

static bool match_part(spart_t *p, node_t *n) {
    if (n->type != N_ELEM) return false;
    if (p->pseudo & PS_NEVER) return false;
    if (p->slotted) {   /* ::slotted(x): o nó atribuído casa x; as outras condições da parte valem para o <slot> */
        if (!n->aslot || !g_host || !match_part(p->slotted, n)) return false;
        n = n->aslot;
    }
    if (g_host && n == g_host) {   /* o hospedeiro visto de dentro da sombra não tem nome nem classes: só :host */
        if (!(p->pseudo & PS_HOST)) return false;
        if (p->hostsel) { node_t *h = g_host; g_host = NULL; bool ok = match_part(p->hostsel, n); g_host = h; if (!ok) return false; }
        return true;
    }
    if (p->pseudo & PS_HOST) return false;
    if ((p->pseudo & PS_FOCUS) && n->focus != 1) return false;
    if ((p->pseudo & PS_FOCUS_WITHIN) && !n->focus) return false;
    if ((p->pseudo & (PS_DIR_LTR | PS_DIR_RTL)) && node_rtl(n) != !!(p->pseudo & PS_DIR_RTL)) return false;
    if (p->tag > 0 && n->tag != p->tag) return false;
    if (p->tag < 0 && (n->tag != T_UNKNOWN || strcmp(n->name, p->tagname))) return false;
    if (p->id) { const char *v = node_attr(n, "id"); if (!v || strcmp(v, p->id)) return false; }
    for (int i = 0; i < p->ncls; i++) if (!has_class(n, p->cls[i])) return false;
    for (int i = 0; i < p->nattrs; i++) if (!attr_match(n, &p->attrs[i])) return false;
    if (p->pseudo) {
        if ((p->pseudo & PS_LINK) && !((n->tag == T_A || n->tag == T_AREA) && node_attr(n, "href"))) return false;
        bool ot = p->pseudo & PS_OF_TYPE;
        if ((p->pseudo & (PS_FIRST | PS_ONLY)) && sib_elem(n, false, ot)) return false;
        if ((p->pseudo & (PS_LAST | PS_ONLY)) && sib_elem(n, true, ot)) return false;
        if (p->pseudo & (PS_ENABLED | PS_DISABLED | PS_REQUIRED | PS_OPTIONAL)) {
            bool form = n->tag == T_INPUT || n->tag == T_BUTTON || n->tag == T_SELECT || n->tag == T_TEXTAREA ||
                        n->tag == T_OPTION || n->tag == T_OPTGROUP || n->tag == T_FIELDSET;
            bool dis = form && node_attr(n, "disabled");
            if ((p->pseudo & PS_ENABLED) && (!form || dis)) return false;
            if ((p->pseudo & PS_DISABLED) && !dis) return false;
            bool fld = n->tag == T_INPUT || n->tag == T_SELECT || n->tag == T_TEXTAREA;
            if ((p->pseudo & PS_REQUIRED) && !(fld && node_attr(n, "required"))) return false;
            if ((p->pseudo & PS_OPTIONAL) && !(fld && !node_attr(n, "required"))) return false;
        }
        if ((p->pseudo & PS_ROOT) && n->tag != T_HTML) return false;
        if ((p->pseudo & PS_EMPTY) && n->first) return false;
        if ((p->pseudo & PS_CHECKED) && !node_attr(n, "checked") && !node_attr(n, "selected")) return false;
        if ((p->pseudo & PS_DEFINED) && !web_node_defined(n)) return false;
        if ((p->pseudo & PS_POPOPEN) && !n->popopen) return false;
        if (p->pseudo & PS_NTH) {
            int idx = 1;
            bool last = p->pseudo & PS_NTH_LAST;
            for (node_t *q = last ? next_elem(n) : prev_elem(n); q; q = last ? next_elem(q) : prev_elem(q))
                if (!(p->pseudo & PS_OF_TYPE) || same_type(q, n)) idx++;
            int k = idx - p->nth_b;
            if (p->nth_a == 0) { if (k) return false; }
            else if (k % p->nth_a || k / p->nth_a < 0) return false;
        }
    }
    if (p->neg && match_part(p->neg, n)) return false;
    for (sgroup_t *g = p->grp; g; g = g->next) {
        bool any = false;
        for (int i = 0; i < g->n && !any; i++) any = match_part(&g->v[i], n);
        if (any == g->neg) return false;
    }
    if (p->lang) {
        const char *l = NULL;
        for (node_t *q = n; q && !l; q = q->parent) if (q->type == N_ELEM) l = node_attr(q, "lang");
        int ll = (int)strlen(p->lang);
        if (!l || strncasecmp(l, p->lang, (usize)ll) || (l[ll] && l[ll] != '-')) return false;
    }
    return true;
}

static bool match_from(rule_t *r, int i, node_t *n) {
    if (r->xs) return sel_match(r->xs, n, NULL);
    if (!match_part(&r->parts[i], n)) return false;
    if (i == 0) return true;
    if (r->parts[i].slotted) n = n->aslot;   /* os combinadores antes de ::slotted partem do <slot> */
    char c = r->parts[i].comb;
    if (c == '>') { node_t *p = sel_parent(n); return p && p->type == N_ELEM && match_from(r, i - 1, p); }
    if (c == ' ') {
        for (node_t *p = sel_parent(n); p && p->type == N_ELEM; p = sel_parent(p)) if (match_from(r, i - 1, p)) return true;
        return false;
    }
    if (c == '+') { node_t *p = prev_elem(n); return p && match_from(r, i - 1, p); }
    if (c == '~') { for (node_t *p = prev_elem(n); p; p = prev_elem(p)) if (match_from(r, i - 1, p)) return true; return false; }
    return false;
}

/* coleta regras candidatas e testa */
static int collect(sheet_t *s, node_t *n, rule_t **out, int max, const u16 *bf, int pel) {
    if (!s || !s->n) return 0;
    if (!s->indexed) build_index(s);
    if (pel && !s->has_pel) return 0;
    u8 tb = pel ? 4 : 0;
    int k = 0;
    const char *id = node_attr(n, "id");
    const char *cls = node_attr(n, "class");
    /* percorre cadeias relevantes */
    for (int pass = 0; pass < 4; pass++) {
        if (pass == 0 && !id) continue;
        if (pass == 1 && !cls) continue;
        if (pass == 1) {
            const char *p = cls;
            while (*p) {
                while (*p && isspace(*p)) p++;
                const char *st = p;
                while (*p && !isspace(*p)) p++;
                int l = (int)(p - st);
                if (!l || l > 120) continue;
                char c[128];
                memcpy(c, st, (usize)l);
                c[l] = 0;
                u32 b = bucket_of(tb + 1, c, 0);
                for (int e = s->buckets[b]; e >= 0; e = s->ix[e].next) {
                    ientry_t *en = &s->ix[e];
                    if (en->type != tb + 1 || strcmp(en->name, c)) continue;
                    rule_t *r = &s->rules[en->rule];
                    if (r->parts[r->nparts - 1].pel != pel) continue;
                    /* evita duplicar se a classe aparece duas vezes */
                    bool dup = false;
                    for (int q = 0; q < k; q++) if (out[q] == r) { dup = true; break; }
                    if (!dup && k < max && bloom_pass(bf, r) && match_from(r, r->nparts - 1, n)) out[k++] = r;
                }
            }
            continue;
        }
        if (pass == 2) {
            if (!n->tag) continue;
            u32 b = bucket_of(tb + 2, "", n->tag);
            for (int e = s->buckets[b]; e >= 0; e = s->ix[e].next) {
                ientry_t *en = &s->ix[e];
                if (en->type != tb + 2 || en->tag != n->tag) continue;
                rule_t *r = &s->rules[en->rule];
                if (r->parts[r->nparts - 1].pel != pel) continue;
                if (k < max && bloom_pass(bf, r) && match_from(r, r->nparts - 1, n)) out[k++] = r;
            }
            continue;
        }
        const char *key = pass == 0 ? id : "*";
        u8 type = (u8)(tb + (pass == 0 ? 0 : 3));
        u32 b = bucket_of(type, key, 0);
        for (int e = s->buckets[b]; e >= 0; e = s->ix[e].next) {
            ientry_t *en = &s->ix[e];
            if (en->type != type || strcmp(en->name, key)) continue;
            rule_t *r = &s->rules[en->rule];
            if (r->parts[r->nparts - 1].pel != pel) continue;
            if (k < max && bloom_pass(bf, r) && match_from(r, r->nparts - 1, n)) out[k++] = r;
        }
    }
    /* ordena por especificidade e ordem (inserção; listas curtas) */
    for (int i = 1; i < k; i++) {
        rule_t *r = out[i];
        int j = i - 1;
        while (j >= 0 && (out[j]->spec > r->spec || (out[j]->spec == r->spec && out[j]->order > r->order))) { out[j + 1] = out[j]; j--; }
        out[j + 1] = r;
    }
    return k;
}

/* ============================================================ valores */
typedef struct {
    float fs, rootfs, zoom;
    int vw, vh;
    arena_t *a;
    float basis;     /* base das % quando conhecida (has_basis) */
    bool has_basis;
    bool defer;      /* saída: min/max/clamp com % que só o layout resolve */
} lctx_t;

#define BC_CURRENT 0x00000001u

/* converte número + unidade; u vazio = número puro (fica em px, como antes) */
static bool unit_len(float v, const char *u, lctx_t *c, len_t *out) {
    out->px = 0;
    if (!*u) { out->u = U_PX; out->v = v * c->zoom; return true; }
    if (!strcmp(u, "px")) { out->u = U_PX; out->v = v * c->zoom; }
    else if (!strcmp(u, "%")) { out->u = U_PCT; out->v = v; }
    else if (!strcmp(u, "em")) { out->u = U_PX; out->v = v * c->fs; }
    else if (!strcmp(u, "rem")) { out->u = U_PX; out->v = v * c->rootfs; }
    else if (!strcmp(u, "ex") || !strcmp(u, "ch")) { out->u = U_PX; out->v = v * c->fs * 0.5f; }
    else if (!strcmp(u, "pt")) { out->u = U_PX; out->v = v * 4.0f / 3.0f * c->zoom; }
    else if (!strcmp(u, "pc")) { out->u = U_PX; out->v = v * 16 * c->zoom; }
    else if (!strcmp(u, "in")) { out->u = U_PX; out->v = v * 96 * c->zoom; }
    else if (!strcmp(u, "cm")) { out->u = U_PX; out->v = v * 96 / 2.54f * c->zoom; }
    else if (!strcmp(u, "mm")) { out->u = U_PX; out->v = v * 9.6f / 2.54f * c->zoom; }
    else if (!strcmp(u, "vw")) { out->u = U_PX; out->v = v * c->vw / 100.0f; }
    else if (!strcmp(u, "vh")) { out->u = U_PX; out->v = v * c->vh / 100.0f; }
    else if (!strcmp(u, "vmin")) { out->u = U_PX; out->v = v * MIN(c->vw, c->vh) / 100.0f; }
    else if (!strcmp(u, "vmax")) { out->u = U_PX; out->v = v * MAX(c->vw, c->vh) / 100.0f; }
    else if (!strcmp(u, "q")) { out->u = U_PX; out->v = v * 2.4f / 2.54f * c->zoom; }
    else if (!strcmp(u, "lh")) { out->u = U_PX; out->v = v * c->fs * 1.2f; }
    else if (!strcmp(u, "svw") || !strcmp(u, "lvw") || !strcmp(u, "dvw")) { out->u = U_PX; out->v = v * c->vw / 100.0f; }
    else if (!strcmp(u, "svh") || !strcmp(u, "lvh") || !strcmp(u, "dvh")) { out->u = U_PX; out->v = v * c->vh / 100.0f; }
    else return false;
    return true;
}

/* ------------------------------------------------------------ calc(), min(), max(), clamp() (CSS Values 4)
 * Um valor é pct% + px + num, com flags de qual parte existe. */
typedef struct { float pct, px, num; bool has_pct, has_len, has_num; } cval_t;

static bool cv_expr(const char **pp, lctx_t *c, cval_t *o, int depth);

static void cv_skip(const char **pp) { while (isspace(**pp)) (*pp)++; }

static bool cv_func(const char **pp, lctx_t *c, cval_t *o, int depth, int kind) {
    const char *fstart = *pp;
    (void)fstart;
    /* kind 0 min, 1 max, 2 clamp; os argumentos têm que ser do mesmo tipo de resultado */
    cval_t a[8];
    int n = 0;
    for (;;) {
        if (n >= 8 || !cv_expr(pp, c, &a[n], depth + 1)) return false;
        n++;
        cv_skip(pp);
        if (**pp == ',') { (*pp)++; continue; }
        if (**pp == ')') { (*pp)++; break; }
        return false;
    }
    if (kind == 2 && n != 3) return false;
    bool mixed = false;
    for (int i = 0; i < n; i++) if (a[i].has_pct) mixed = true;
    if (mixed) {
        /* com %, só dá para comparar com a base: o layout avalia a expressão guardada (cx); aqui fica a de referência */
        *o = a[kind == 2 ? 1 : 0];
        c->defer = true;
        return true;
    }
    float r = a[kind == 2 ? 1 : 0].px + a[kind == 2 ? 1 : 0].num;
    if (kind == 0) for (int i = 1; i < n; i++) r = MIN(r, a[i].px + a[i].num);
    else if (kind == 1) for (int i = 1; i < n; i++) r = MAX(r, a[i].px + a[i].num);
    else { float lo = a[0].px + a[0].num, hi = a[2].px + a[2].num; r = MAX(lo, MIN(r, hi)); }
    *o = (cval_t){0};
    bool len = false;
    for (int i = 0; i < n; i++) len |= a[i].has_len;
    if (len) { o->px = r; o->has_len = true; } else { o->num = r; o->has_num = true; }
    return true;
}

static bool cv_factor(const char **pp, lctx_t *c, cval_t *o, int depth) {
    if (depth > 32) return false;
    cv_skip(pp);
    const char *p = *pp;
    *o = (cval_t){0};
    if (*p == '(' || !strncasecmp(p, "calc(", 5)) {
        p += *p == '(' ? 1 : 5;
        *pp = p;
        if (!cv_expr(pp, c, o, depth + 1)) return false;
        cv_skip(pp);
        if (**pp != ')') return false;
        (*pp)++;
        return true;
    }
    int fk = !strncasecmp(p, "min(", 4) ? 0 : !strncasecmp(p, "max(", 4) ? 1 : !strncasecmp(p, "clamp(", 6) ? 2 : -1;
    if (fk >= 0) { *pp = p + (fk == 2 ? 6 : 4); return cv_func(pp, c, o, depth, fk); }
    bool ok;
    float v = parse_num(&p, &ok);
    if (!ok) return false;
    char u[8];
    int n = 0;
    while ((isalpha(*p) || *p == '%') && n < 7) u[n++] = (char)tolower(*p++);
    if (isalpha(*p)) return false;
    u[n] = 0;
    *pp = p;
    if (!n) { o->num = v; o->has_num = true; return true; }
    if (!strcmp(u, "%")) {
        if (c->has_basis) { o->px = v * c->basis / 100.0f; o->has_len = true; return true; }
        o->pct = v; o->has_pct = true; return true;
    }
    len_t l;
    if (!unit_len(v, u, c, &l)) return false;
    o->px = l.v;
    o->has_len = true;
    return true;
}

static bool cv_term(const char **pp, lctx_t *c, cval_t *o, int depth) {
    if (!cv_factor(pp, c, o, depth)) return false;
    for (;;) {
        cv_skip(pp);
        char op = **pp;
        if (op != '*' && op != '/') return true;
        (*pp)++;
        cval_t r;
        if (!cv_factor(pp, c, &r, depth)) return false;
        bool rnum = !r.has_pct && !r.has_len, onum = !o->has_pct && !o->has_len;
        if (op == '/') {
            if (!rnum || r.num == 0) return false;
            o->pct /= r.num; o->px /= r.num; o->num /= r.num;
        } else if (rnum) {
            o->pct *= r.num; o->px *= r.num; o->num *= r.num;
        } else if (onum) {
            float k = o->num;
            *o = r;
            o->pct *= k; o->px *= k; o->num *= k;
        } else return false;
    }
}

static bool cv_expr(const char **pp, lctx_t *c, cval_t *o, int depth) {
    if (!cv_term(pp, c, o, depth)) return false;
    for (;;) {
        cv_skip(pp);
        char op = **pp;
        if (op != '+' && op != '-') return true;
        (*pp)++;
        cval_t r;
        if (!cv_term(pp, c, &r, depth)) return false;
        float s = op == '-' ? -1.0f : 1.0f;
        o->pct += s * r.pct; o->px += s * r.px; o->num += s * r.num;
        o->has_pct |= r.has_pct; o->has_len |= r.has_len; o->has_num |= r.has_num;
    }
}

/* calc()/min()/max()/clamp() em s; false se não for uma dessas funções ou não fizer sentido */
/* expressões adiadas: o texto com os comprimentos já em px (só ficam %, números e px), internado */
static char **g_cx;
static int g_ncx, g_ccx;
static u16 cx_intern(const char *s, lctx_t *c) {
    sbuf_t b = {0};
    for (const char *p = s; *p;) {
        bool start = (isdigit(*p) || (*p == '.' && isdigit(p[1])) || ((*p == '-' || *p == '+') && (isdigit(p[1]) || p[1] == '.'))) &&
                     (p == s || !(isalnum(p[-1]) || p[-1] == '-' || p[-1] == '_'));
        if (!start) { sb_putn(&b, p, 1); p++; continue; }
        const char *q = p;
        bool ok;
        float v = parse_num(&q, &ok);
        char u[8];
        int n = 0;
        const char *ue = q;
        while ((isalpha(*ue) || *ue == '%') && n < 7) u[n++] = (char)tolower(*ue++);
        u[n] = 0;
        len_t L;
        if (ok && n && strcmp(u, "%") && unit_len(v, u, c, &L) && L.u == U_PX) {
            char nb[40];
            snprintf(nb, sizeof nb, "%.4fpx", (double)L.v);
            sb_puts(&b, nb);
            p = ue;
        } else { sb_putn(&b, p, (int)(ue - p)); p = ue; }
    }
    const char *t = b.p ? b.p : "";
    for (int i = 0; i < g_ncx; i++) if (!strcmp(g_cx[i], t)) { sb_free(&b); return (u16)(i + 1); }
    if (g_ncx >= 60000) { sb_free(&b); return 0; }
    if (g_ncx == g_ccx) {
        int nc = g_ccx ? g_ccx * 2 : 64;
        char **nn = kmalloc(sizeof(char *) * (usize)nc);
        if (!nn) { sb_free(&b); return 0; }
        if (g_cx) { memcpy(nn, g_cx, sizeof(char *) * (usize)g_ncx); kfree(g_cx); }
        g_cx = nn; g_ccx = nc;
    }
    usize l = strlen(t);
    char *cp = kmalloc(l + 1);
    if (!cp) { sb_free(&b); return 0; }
    memcpy(cp, t, l + 1);
    sb_free(&b);
    g_cx[g_ncx++] = cp;
    return (u16)g_ncx;
}

/* avalia a expressão adiada cx com a base das % (px já com o zoom aplicado) */
float css_calc_resolve(u16 cx, float basis) {
    if (!cx || cx > g_ncx) return 0;
    lctx_t c = {0};
    c.fs = 16; c.rootfs = 16; c.zoom = 1; c.basis = basis; c.has_basis = true;
    const char *p = g_cx[cx - 1];
    cval_t v;
    if (!cv_factor(&p, &c, &v, 0)) return 0;
    return v.px + v.pct * basis / 100.0f + (v.has_len ? 0 : v.num);
}

static bool parse_calc(const char *s, lctx_t *c, len_t *out, bool allow_neg) {
    const char *p = s;
    cval_t v;
    out->cx = 0;
    bool sdef = c->defer;
    c->defer = false;
    if (!cv_factor(&p, c, &v, 0)) { c->defer = sdef; return false; }
    bool dfr = c->defer;
    c->defer = sdef;
    if (dfr && !c->has_basis) {
        u16 id = cx_intern(s, c);
        if (id) { out->u = U_PCT; out->v = v.has_pct ? v.pct : 0; out->px = v.has_pct ? v.px : v.px; out->cx = id; return true; }
    }
    if (v.has_num && (v.has_len || v.has_pct) && v.num != 0) return false;   /* 10px + 2: tipos misturados */
    if (v.has_pct && (v.pct != 0 || !v.has_len)) { out->u = U_PCT; out->v = v.pct; out->px = v.px; return true; }
    out->u = U_PX;
    out->v = v.has_len ? v.px : v.num * c->zoom;
    out->px = 0;
    if (!allow_neg && out->v < 0) out->v = 0;   /* calc() fora da faixa é ajustado, não descartado */
    return true;
}

static bool parse_len(const char *s, lctx_t *c, len_t *out, bool allow_neg) {
    while (isspace(*s)) s++;
    out->px = 0;
    out->cx = 0;
    if (!strncasecmp(s, "auto", 4)) { out->u = U_AUTO; out->v = 0; return true; }
    if (!strncasecmp(s, "none", 4)) { out->u = U_NONE; out->v = 0; return true; }
    if (!strncasecmp(s, "calc(", 5) || !strncasecmp(s, "min(", 4) || !strncasecmp(s, "max(", 4) || !strncasecmp(s, "clamp(", 6))
        return parse_calc(s, c, out, allow_neg);
    const char *p = s;
    bool ok;
    float v = parse_num(&p, &ok);
    if (!ok) return false;
    char u[8];
    int n = 0;
    while ((isalpha(*p) || *p == '%') && n < 7) u[n++] = (char)tolower(*p++);
    u[n] = 0;
    if (!allow_neg && v < 0) return false;
    if (!strcmp(u, "%")) { out->u = U_PCT; out->v = v; return true; }
    return unit_len(v, u, c, out);
}

/* divide um valor em até n tokens separados por espaço (respeitando parênteses) */
static int split_tokens(const char *s, char tok[][64], int max) {
    int n = 0;
    while (*s && n < max) {
        while (isspace(*s) || *s == ',') s++;
        if (!*s) break;
        int k = 0, depth = 0;
        while (*s && (depth || (!isspace(*s) && *s != ',')) && k < 63) {
            if (*s == '(') depth++;
            else if (*s == ')') depth--;
            tok[n][k++] = *s++;
        }
        while (*s && (depth || !isspace(*s))) { if (*s == '(') depth++; else if (*s == ')') depth--; s++; }
        tok[n][k] = 0;
        n++;
    }
    return n;
}

static int weight_of(const char *v, int cur) {
    if (!strcasecmp(v, "bold") || !strcasecmp(v, "bolder")) return FONT_BOLD;
    if (!strcasecmp(v, "normal") || !strcasecmp(v, "lighter")) return FONT_REGULAR;
    if (isdigit(v[0])) {
        int w = atoi(v);
        return w >= 700 ? FONT_BOLD : w >= 600 ? FONT_SEMIBOLD : w >= 500 ? FONT_MEDIUM : FONT_REGULAR;
    }
    return cur;
}

static bool family_mono(const char *v) {
    char b[160];
    int n = 0;
    for (; v[n] && n < 159; n++) b[n] = (char)tolower(v[n]);
    b[n] = 0;
    /* primeira família decide */
    char *comma = strchr(b, ',');
    if (comma) *comma = 0;
    return strstr(b, "mono") || strstr(b, "courier") || strstr(b, "consol") || strstr(b, "menlo") || strstr(b, "monaco") ||
           strstr(b, "code") || strstr(b, "fixed");
}

/* Ahem é a fonte de referência dos testes de CSS (web-platform-tests): o motor a desenha sozinho */
static bool family_ahem(const char *v) {
    while (isspace(*v) || *v == '"' || *v == '\'') v++;
    return !strncasecmp(v, "ahem", 4) && (!v[4] || v[4] == ',' || v[4] == '"' || v[4] == '\'' || isspace(v[4]));
}

static bool set_font_size(style_t *st, const char *v, lctx_t *c, float parent_fs) {
    static const struct { const char *k; float px; } kw[] = {
        {"xx-small", 9}, {"x-small", 10}, {"small", 13}, {"medium", 16}, {"large", 18}, {"x-large", 24}, {"xx-large", 32}, {"xxx-large", 48}};
    for (u32 i = 0; i < ARRAY_LEN(kw); i++) if (!strcasecmp(v, kw[i].k)) { st->size = kw[i].px * c->zoom; return true; }
    if (!strcasecmp(v, "smaller")) { st->size = parent_fs / 1.2f; return true; }
    if (!strcasecmp(v, "larger")) { st->size = parent_fs * 1.2f; return true; }
    lctx_t pc = *c;
    pc.fs = parent_fs;
    len_t l;
    if (!parse_len(v, &pc, &l, false)) return false;
    if (l.u == U_PCT) st->size = parent_fs * l.v / 100.0f;
    else if (l.u == U_PX) st->size = l.v;
    else return false;
    if (st->size < 1) st->size = 1;
    if (st->size > 400) st->size = 400;
    return true;
}

static bool calc_num_of(const char *v, lctx_t *c, float *num, bool *is_num);
static void set_lh(style_t *st, const char *v, lctx_t *c) {
    if (!strcasecmp(v, "normal")) { st->lh_mode = 0; return; }
    { float r; bool isn; if (calc_num_of(v, c, &r, &isn)) { if (r < 0) return; if (isn) { st->lh_mode = 1; st->lh = r; } else { st->lh_mode = 2; st->lh = r; } return; } }
    const char *p = v;
    bool ok;
    float x = parse_num(&p, &ok);
    if (!ok) return;
    while (isspace(*p)) p++;
    if (!*p) { st->lh_mode = 1; st->lh = x; return; }
    if (*p == '%') { st->lh_mode = 1; st->lh = x / 100.0f; return; }
    len_t l;
    if (parse_len(v, c, &l, false) && l.u == U_PX) { st->lh_mode = 2; st->lh = l.v; }
}

static int display_of(const char *v) {
    static const struct { const char *k; int d; } t[] = {
        {"inline", D_INLINE}, {"block", D_BLOCK}, {"inline-block", D_INLINE_BLOCK}, {"list-item", D_LIST_ITEM},
        {"none", D_NONE}, {"table", D_TABLE}, {"inline-table", D_INLINE_TABLE}, {"table-row-group", D_ROW_GROUP},
        {"table-header-group", D_ROW_GROUP}, {"table-footer-group", D_ROW_GROUP}, {"table-row", D_ROW},
        {"table-cell", D_CELL}, {"table-caption", D_CAPTION}, {"table-column", D_COLUMN}, {"table-column-group", D_COLUMN},
        {"flex", D_BLOCK}, {"grid", D_BLOCK}, {"inline-flex", D_INLINE_BLOCK}, {"inline-grid", D_INLINE_BLOCK},
        {"flow-root", D_BLOCK}, {"contents", D_INLINE}, {"run-in", D_BLOCK},
    };
    for (u32 i = 0; i < ARRAY_LEN(t); i++) if (!strcasecmp(v, t[i].k)) return t[i].d;
    return -1;
}

static int list_of(const char *v) {
    static const struct { const char *k; int d; } t[] = {
        {"disc", LS_DISC}, {"circle", LS_CIRCLE}, {"square", LS_SQUARE}, {"decimal", LS_DECIMAL},
        {"decimal-leading-zero", LS_DECIMAL}, {"lower-alpha", LS_LALPHA}, {"lower-latin", LS_LALPHA},
        {"upper-alpha", LS_UALPHA}, {"upper-latin", LS_UALPHA}, {"lower-roman", LS_LROMAN}, {"upper-roman", LS_UROMAN},
        {"none", LS_NONE},
    };
    for (u32 i = 0; i < ARRAY_LEN(t); i++) if (!strcasecmp(v, t[i].k)) return t[i].d;
    return -1;
}

static bool border_style_none(const char *v) { return !strcasecmp(v, "none") || !strcasecmp(v, "hidden"); }
static bool is_border_style(const char *v) {
    static const char *k[] = {"none", "hidden", "solid", "dotted", "dashed", "double", "groove", "ridge", "inset", "outset"};
    for (u32 i = 0; i < ARRAY_LEN(k); i++) if (!strcasecmp(v, k[i])) return true;
    return false;
}

static float border_width_of(const char *v, lctx_t *c, bool *ok) {
    *ok = true;
    if (!strcasecmp(v, "thin")) return 1 * c->zoom;
    if (!strcasecmp(v, "medium")) return 3 * c->zoom;
    if (!strcasecmp(v, "thick")) return 5 * c->zoom;
    len_t l;
    if (parse_len(v, c, &l, false) && l.u == U_PX) return l.v < 0.5f && l.v > 0 ? 1 : l.v;
    *ok = false;
    return 0;
}

/* aplica "border" ou "border-<lado>" a lados [a..b] */
static void apply_border(style_t *st, const char *v, lctx_t *c, int s0, int s1) {
    char tok[6][64];
    int n = split_tokens(v, tok, 6);
    float w = 3 * c->zoom;
    u32 col = BC_CURRENT;
    bool none = n == 0;
    for (int i = 0; i < n; i++) {
        bool ok;
        float bw = border_width_of(tok[i], c, &ok);
        if (ok) { w = bw; continue; }
        if (is_border_style(tok[i])) { if (border_style_none(tok[i])) none = true; continue; }
        u32 cc;
        if (css_color(tok[i], &cc)) col = cc;
    }
    if (!strcmp(v, "0")) none = true;
    bool has_style = false;
    for (int i = 0; i < n; i++) if (is_border_style(tok[i])) has_style = true;
    if (!has_style) none = true;
    for (int i = s0; i <= s1; i++) { st->bw[i] = none ? 0 : w; st->bc[i] = col; }
}

/* atalho de 1 a 4 valores → 4 lados */
static void four(const char *v, lctx_t *c, len_t out[4], bool allow_neg) {
    char tok[4][64];
    int n = split_tokens(v, tok, 4);
    len_t l[4];
    int k = 0;
    for (int i = 0; i < n; i++) if (parse_len(tok[i], c, &l[k], allow_neg)) k++;
    if (!k) return;
    if (k == 1) { out[0] = out[1] = out[2] = out[3] = l[0]; }
    else if (k == 2) { out[0] = out[2] = l[0]; out[1] = out[3] = l[1]; }
    else if (k == 3) { out[0] = l[0]; out[1] = out[3] = l[1]; out[2] = l[2]; }
    else { out[0] = l[0]; out[1] = l[1]; out[2] = l[2]; out[3] = l[3]; }
}

typedef struct {
    int position;   /* 0 static, 1 relative, 2 absolute, 3 fixed */
    float left, top;
    bool has_left, has_top, overflow_hidden, overflow_any, opacity0, column, flex, grid, sticky;
    u8 ov[2];              /* overflow por eixo (x, y): 0 visible, 1 hidden/clip, 2 auto/scroll */
    u8 flt;
    bool set_align, set_color;
    const char *content;    /* valor de content (só usado nos pseudo-elementos) */
    const char *cnt[3];     /* counter-reset, counter-increment, counter-set */
} extra_t;

/* ------------------------------------------------------------ CSS Grid: valores */
/* tamanho de trilha: comprimento, %, Nfr, auto, min-content, max-content */
static len_t grid_size(const char *s, lctx_t *c) {
    while (isspace(*s)) s++;
    if (!strncasecmp(s, "auto", 4)) return (len_t){0, U_AUTO};
    if (!strncasecmp(s, "min-content", 11)) return (len_t){0, U_MINC};
    if (!strncasecmp(s, "max-content", 11)) return (len_t){0, U_MAXC};
    usize n = strlen(s);
    while (n && isspace(s[n - 1])) n--;
    if (n > 2 && !strncasecmp(s + n - 2, "fr", 2) && (isdigit((u8)s[0]) || s[0] == '.')) {
        const char *p = s;
        bool ok;
        float v = parse_num(&p, &ok);
        return (len_t){ok ? v : 1, U_FR};
    }
    len_t l;
    char buf[96];
    if (n >= sizeof buf) n = sizeof buf - 1;
    memcpy(buf, s, n);
    buf[n] = 0;
    if (parse_len(buf, c, &l, false)) return l;
    return (len_t){0, U_AUTO};
}

/* conteúdo entre parênteses de "nome(...)": copia para out e devolve o fim */
static const char *paren_body(const char *p, char *out, int cap) {
    int d = 1, k = 0;
    for (; *p && d; p++) {
        if (*p == '(') d++;
        else if (*p == ')' && --d == 0) { p++; break; }
        if (k < cap - 1) out[k++] = *p;
    }
    out[k] = 0;
    return p;
}

static gtrack_t grid_track(const char *s, lctx_t *c) {
    while (isspace(*s)) s++;
    char in[128];
    if (!strncasecmp(s, "minmax(", 7)) {
        paren_body(s + 7, in, sizeof in);
        char *comma = strchr(in, ',');
        if (comma) {
            *comma = 0;
            gtrack_t t = {grid_size(in, c), grid_size(comma + 1, c)};
            if (t.mn.u == U_FR) t.mn = (len_t){0, U_AUTO};
            return t;
        }
    }
    if (!strncasecmp(s, "fit-content(", 12)) {
        paren_body(s + 12, in, sizeof in);
        return (gtrack_t){{0, U_AUTO}, grid_size(in, c)};
    }
    len_t l = grid_size(s, c);
    if (l.u == U_FR) return (gtrack_t){{0, U_AUTO}, l};
    return (gtrack_t){l, l};
}

/* lista de trilhas: [nomes] ignorados, repeat(n | auto-fill | auto-fit, ...) */
static void grid_tracks_into(const char *v, lctx_t *c, gtrack_t *t, int *n, int cap, gtmpl_t *g, int depth) {
    const char *p = v;
    while (*p && *n < cap) {
        while (isspace(*p)) p++;
        if (!*p) break;
        if (*p == '[') { while (*p && *p != ']') p++; if (*p) p++; continue; }
        if (!strncasecmp(p, "repeat(", 7) && depth == 0) {
            char in[512];
            p = paren_body(p + 7, in, sizeof in);
            char *comma = strchr(in, ',');
            if (!comma) continue;
            *comma = 0;
            const char *cnt = in;
            while (isspace(*cnt)) cnt++;
            int first = *n;
            grid_tracks_into(comma + 1, c, t, n, cap, g, depth + 1);
            int per = *n - first;
            if (!strncasecmp(cnt, "auto-fill", 9) || !strncasecmp(cnt, "auto-fit", 8)) {
                if (g && per > 0 && !g->rep_mode) { g->rep_mode = !strncasecmp(cnt, "auto-fill", 9) ? 1 : 2; g->rep_at = (short)first; g->rep_n = (short)per; }
            } else {
                int k = atoi(cnt);
                for (int r = 1; r < k && *n + per <= cap; r++) for (int i = 0; i < per; i++) t[(*n)++] = t[first + i];
            }
            continue;
        }
        /* um token, com parênteses balanceados */
        const char *s = p;
        int d = 0;
        while (*p && (d || !isspace(*p))) { if (*p == '(') d++; else if (*p == ')') d--; p++; }
        char tok[160];
        int len = (int)(p - s);
        if (len >= (int)sizeof tok) len = sizeof tok - 1;
        memcpy(tok, s, (usize)len);
        tok[len] = 0;
        if (!strcasecmp(tok, "none") || !strcasecmp(tok, "subgrid") || !strcasecmp(tok, "masonry")) continue;
        t[(*n)++] = grid_track(tok, c);
    }
}

static void grid_tracks(const char *v, lctx_t *c, gtmpl_t *g) {
    gtrack_t tmp[128];
    int n = 0;
    *g = (gtmpl_t){0};
    grid_tracks_into(v, c, tmp, &n, 128, g, 0);
    if (!n || !c->a) return;
    g->t = arena_alloc(c->a, sizeof(gtrack_t) * (usize)n);
    if (!g->t) { g->n = 0; return; }
    memcpy(g->t, tmp, sizeof(gtrack_t) * (usize)n);
    g->n = (short)n;
}

/* grid-template-areas: "a a b" "c c b" */
static void grid_areas(style_t *st, const char *v, lctx_t *c) {
    st->gareas = NULL;
    st->gar_r = st->gar_c = 0;
    const char *rows[64];
    int rl_[64], nr = 0;
    for (const char *p = v; *p && nr < 64; p++) {
        if (*p != '"' && *p != '\'') continue;
        char q = *p++;
        rows[nr] = p;
        while (*p && *p != q) p++;
        rl_[nr] = (int)(p - rows[nr]);
        nr++;
        if (!*p) break;
    }
    if (!nr || !c->a) return;
    int nc = 0;
    const char *cells[64 * 32];
    for (int r = 0; r < nr; r++) {
        int k = 0;
        const char *p = rows[r], *e = rows[r] + rl_[r];
        while (p < e) {
            while (p < e && isspace(*p)) p++;
            if (p >= e) break;
            const char *s = p;
            while (p < e && !isspace(*p)) p++;
            if (k < 32) {
                bool dot = true;
                for (const char *x = s; x < p; x++) if (*x != '.') dot = false;
                cells[r * 32 + k] = dot ? NULL : arena_strndup(c->a, s, (int)(p - s));
            }
            k++;
        }
        if (r == 0) nc = MIN(k, 32);
        for (; k < nc; k++) cells[r * 32 + k] = NULL;
    }
    if (!nc) return;
    const char **g = arena_alloc(c->a, sizeof(char *) * (usize)(nr * nc));
    if (!g) return;
    for (int r = 0; r < nr; r++) for (int k = 0; k < nc; k++) g[r * nc + k] = cells[r * 32 + k];
    st->gareas = g;
    st->gar_r = (short)nr;
    st->gar_c = (short)nc;
}

/* parte "a / b / c" em até max pedaços (fora de parênteses) */
static int grid_split_slash(const char *v, char out[][96], int max) {
    int n = 0, k = 0, d = 0;
    for (const char *p = v;; p++) {
        if (!*p || (*p == '/' && !d)) {
            if (n < max) { out[n][k] = 0; n++; }
            k = 0;
            if (!*p) break;
            continue;
        }
        if (*p == '(') d++;
        else if (*p == ')') d--;
        if (n < max && k < 95) out[n][k++] = *p;
    }
    return n;
}

/* linha de posicionamento: auto | N | -N | span N | nome */
static void grid_line(const char *s, lctx_t *c, gline_t *l) {
    *l = (gline_t){0};
    char t[3][64];
    int n = split_tokens(s, t, 3);
    for (int i = 0; i < n; i++) {
        if (!strcasecmp(t[i], "auto")) continue;
        if (!strcasecmp(t[i], "span")) { l->span = 1; continue; }
        if (isdigit((u8)t[i][0]) || t[i][0] == '-' || t[i][0] == '+') {
            int v = atoi(t[i]);
            if (l->span) l->span = (short)MAX(1, v);
            else l->s = (short)v;
            continue;
        }
        if (c->a) l->name = arena_strndup(c->a, t[i], (int)strlen(t[i]));
    }
}

/* grid-template / grid: none | linhas / colunas | áreas com tamanhos de linha / colunas */
static void grid_template(style_t *st, const char *v, lctx_t *c, bool is_grid) {
    if (!strcasecmp(v, "none")) { st->gcols = st->grows = (gtmpl_t){0}; st->gareas = NULL; st->gar_r = st->gar_c = 0; return; }
    if (is_grid && strstr(v, "auto-flow")) {
        /* grid: auto-flow ... / colunas, ou linhas / auto-flow ... */
        char part[2][96];
        int n = grid_split_slash(v, part, 2);
        if (n == 2) {
            if (strstr(part[0], "auto-flow")) { st->gflow_col = 0; grid_tracks(part[1], c, &st->gcols); }
            else { st->gflow_col = 1; grid_tracks(part[0], c, &st->grows); }
        }
        return;
    }
    const char *slash = NULL;
    int d = 0;
    char q = 0;
    for (const char *p = v; *p; p++) {
        if (q) { if (*p == q) q = 0; continue; }
        if (*p == '"' || *p == '\'') q = *p;
        else if (*p == '(') d++;
        else if (*p == ')') d--;
        else if (*p == '/' && !d) { slash = p; break; }
    }
    char rows[512];
    int rn = slash ? (int)(slash - v) : (int)strlen(v);
    if (rn >= (int)sizeof rows) rn = sizeof rows - 1;
    memcpy(rows, v, (usize)rn);
    rows[rn] = 0;
    if (strchr(rows, '"') || strchr(rows, '\'')) {
        grid_areas(st, rows, c);
        /* os tamanhos de linha vêm depois de cada string */
        char sizes[512] = {0};
        int k = 0;
        q = 0;
        bool pending = false;    /* string sem tamanho depois dela (ainda) */
        for (const char *p = rows; *p; p++) {
            if (q) { if (*p == q) { q = 0; pending = true; } continue; }
            if (*p == '"' || *p == '\'') {
                if (pending && k < 500) { memcpy(sizes + k, " auto", 5); k += 5; }
                q = *p;
                pending = false;
                continue;
            }
            if (pending && !isspace(*p)) {
                while (*p && *p != '"' && *p != '\'' && k < 500) sizes[k++] = *p++;
                sizes[k++] = ' ';
                pending = false;
                p--;
            }
        }
        if (pending && k < 500) { memcpy(sizes + k, " auto", 5); k += 5; }
        sizes[k] = 0;
        grid_tracks(sizes, c, &st->grows);
    } else {
        grid_tracks(rows, c, &st->grows);
        if (!slash) return;
    }
    if (slash) grid_tracks(slash + 1, c, &st->gcols);
}

/* ------------------------------------------------------------ camadas de imagem (background-image, mask-image) */
static bool is_hex(char c) { return (c >= '0' && c <= '9') || (c >= 'a' && c <= 'f') || (c >= 'A' && c <= 'F'); }
/* acrescenta s e um espaço em dst (cap bytes), se couber */
static void cat_tok(char *dst, usize cap, const char *s) {
    usize a = strlen(dst), b = strlen(s);
    if (a + b + 2 > cap) return;
    memcpy(dst + a, s, b);
    dst[a + b] = ' ';
    dst[a + b + 1] = 0;
}
/* url(...) da primeira camada: tira aspas e escapes de CSS; devolve NULL se não houver */
static const char *css_url(const char *v, lctx_t *c) {
    const char *u = v;
    int depth = 0;
    char q = 0;
    /* só a primeira camada (até a vírgula de fora dos parênteses) */
    for (; *u; u++) {
        if (q) { if (*u == '\\' && u[1]) u++; else if (*u == q) q = 0; continue; }
        if (*u == '"' || *u == '\'') q = *u;
        else if (*u == '(') depth++;
        else if (*u == ')') depth--;
        else if (*u == ',' && !depth) break;
        if (depth == 1 && u[1] && (u - v) >= 3 && !strncasecmp(u - 3, "url(", 4)) break;
    }
    if (!*u || *u != '(') return NULL;
    const char *p = u + 1;
    while (isspace(*p)) p++;
    char quote = *p == '"' || *p == '\'' ? *p++ : 0;
    sbuf_t o = {0};
    for (; *p; p++) {
        if (quote ? *p == quote : (*p == ')' || isspace(*p))) break;
        if (*p == '\\' && p[1]) {
            p++;
            if (is_hex(*p)) {
                /* escape hexadecimal: até 6 dígitos e um espaço opcional */
                u32 cp = 0;
                int k = 0;
                while (k < 6 && is_hex(*p)) { cp = cp * 16 + (u32)(isdigit((u8)*p) ? *p - '0' : (tolower(*p) - 'a' + 10)); p++; k++; }
                if (*p != ' ') p--;
                char e[4];
                int n = utf8_encode(cp, e);
                sb_putn(&o, e, n);
                continue;
            }
            if (*p == '\n') continue;
        }
        sb_putn(&o, p, 1);
    }
    if (!o.len) { sb_free(&o); return NULL; }
    const char *r = c->a ? arena_strndup(c->a, o.p, o.len) : NULL;
    sb_free(&o);
    return r;
}

static void layer_reset(struct bglayer *L) {
    L->url = NULL;
    L->rep = 0;
    L->sz = 0;
    L->pos[0] = L->pos[1] = (len_t){0, U_PCT};
    L->szv[0] = L->szv[1] = (len_t){0, U_AUTO};
}

static void layer_repeat(struct bglayer *L, const char *v) {
    char t[2][64];
    int n = split_tokens(v, t, 2);
    if (n < 1) return;
    if (!strcasecmp(t[0], "no-repeat") && (n == 1 || !strcasecmp(t[1], "no-repeat"))) L->rep = 1;
    else if (!strcasecmp(t[0], "repeat-x") || (n == 2 && !strcasecmp(t[0], "repeat") && !strcasecmp(t[1], "no-repeat"))) L->rep = 2;
    else if (!strcasecmp(t[0], "repeat-y") || (n == 2 && !strcasecmp(t[0], "no-repeat") && !strcasecmp(t[1], "repeat"))) L->rep = 3;
    else if (!strcasecmp(t[0], "repeat") || !strcasecmp(t[0], "round") || !strcasecmp(t[0], "space")) L->rep = 0;
}

static bool pos_kw(const char *t, len_t *out, int *axis) {
    if (!strcasecmp(t, "left")) { *out = (len_t){0, U_PCT}; *axis = 0; return true; }
    if (!strcasecmp(t, "right")) { *out = (len_t){100, U_PCT}; *axis = 0; return true; }
    if (!strcasecmp(t, "top")) { *out = (len_t){0, U_PCT}; *axis = 1; return true; }
    if (!strcasecmp(t, "bottom")) { *out = (len_t){100, U_PCT}; *axis = 1; return true; }
    if (!strcasecmp(t, "center")) { *out = (len_t){50, U_PCT}; *axis = -1; return true; }
    return false;
}

static void layer_pos(struct bglayer *L, const char *v, lctx_t *c) {
    char t[4][64];
    int n = split_tokens(v, t, 4);
    len_t p[2] = {{50, U_PCT}, {50, U_PCT}};
    int next = 0;
    for (int i = 0; i < n && i < 4; i++) {
        len_t l;
        int ax;
        if (pos_kw(t[i], &l, &ax)) {
            if (ax < 0) ax = next;
            p[ax] = l;
            next = ax == 0 ? 1 : 0;
        } else if (parse_len(t[i], c, &l, true)) {
            p[next] = l;
            next = next == 0 ? 1 : 0;
        }
    }
    if (n == 1) { len_t l; int ax; if (!pos_kw(t[0], &l, &ax) || ax == 0) p[1] = (len_t){50, U_PCT}; }
    L->pos[0] = p[0];
    L->pos[1] = p[1];
}

static void layer_size(struct bglayer *L, const char *v, lctx_t *c) {
    char t[2][64];
    int n = split_tokens(v, t, 2);
    if (n < 1) return;
    if (!strcasecmp(t[0], "cover")) { L->sz = 1; return; }
    if (!strcasecmp(t[0], "contain")) { L->sz = 2; return; }
    len_t a = {0, U_AUTO}, b = {0, U_AUTO};
    if (strcasecmp(t[0], "auto")) parse_len(t[0], c, &a, true);
    if (n > 1 && strcasecmp(t[1], "auto")) parse_len(t[1], c, &b, true);
    L->sz = a.u == U_AUTO && b.u == U_AUTO ? 0 : 3;
    L->szv[0] = a;
    L->szv[1] = b;
}

/* atalho background/mask: url, repeat, posição e "/ tamanho" */
static void layer_short(struct bglayer *L, const char *v, lctx_t *c) {
    layer_reset(L);
    L->url = css_url(v, c);
    char t[12][64];
    int n = split_tokens(v, t, 12);
    char pos[160] = {0}, size[96] = {0};
    bool in_size = false;
    for (int i = 0; i < n; i++) {
        char *s = t[i];
        if (!strncasecmp(s, "url(", 4) || strchr(s, '(')) continue;
        if (!strcasecmp(s, "repeat") || !strcasecmp(s, "no-repeat") || !strcasecmp(s, "repeat-x") || !strcasecmp(s, "repeat-y") ||
            !strcasecmp(s, "round") || !strcasecmp(s, "space")) { layer_repeat(L, s); continue; }
        char *slash = strchr(s, '/');
        if (slash) {
            *slash = 0;
            if (*s) cat_tok(pos, sizeof pos, s);
            in_size = true;
            if (slash[1]) cat_tok(size, sizeof size, slash + 1);
            continue;
        }
        len_t l;
        int ax;
        if (pos_kw(s, &l, &ax) || parse_len(s, c, &l, true) || !strcasecmp(s, "cover") || !strcasecmp(s, "contain") || !strcasecmp(s, "auto")) {
            if (in_size) cat_tok(size, sizeof size, s);
            else cat_tok(pos, sizeof pos, s);
        }
    }
    if (pos[0]) layer_pos(L, pos, c);
    if (size[0]) layer_size(L, size, c);
}

static void bg_value(style_t *st, const char *v) {
    char tok[8][64];
    int n = split_tokens(v, tok, 8);
    for (int i = 0; i < n; i++) {
        if (!strncasecmp(tok[i], "linear-gradient", 15)) {
            /* usa a primeira e a última cor */
            const char *p = strchr(tok[i], '(');
            u32 first = 0, last = 0;
            int found = 0;
            if (p) {
                char inner[64];
                int depth = 0, k = 0;
                for (p++; *p; p++) {
                    if (*p == '(') depth++;
                    if (*p == ')') { if (!depth) break; depth--; }
                    if (*p == ',' && !depth) {
                        inner[k] = 0;
                        char t2[2][64];
                        if (split_tokens(inner, t2, 2) >= 1) { u32 cc; if (css_color(t2[0], &cc)) { if (!found) first = cc; last = cc; found++; } }
                        k = 0;
                        continue;
                    }
                    if (k < 63) inner[k++] = *p;
                }
                inner[k] = 0;
                char t2[2][64];
                if (split_tokens(inner, t2, 2) >= 1) { u32 cc; if (css_color(t2[0], &cc)) { if (!found) first = cc; last = cc; found++; } }
            }
            if (found >= 2) { st->grad_top = first; st->grad_bot = last; st->bg = first; }
            else if (found == 1) st->bg = first;
            continue;
        }
        if (!strcasecmp(tok[i], "none")) continue;
        u32 c;
        if (css_color(tok[i], &c)) st->bg = c;
    }
    if (!strcasecmp(v, "none") || !strcasecmp(v, "transparent")) { st->bg = 0; st->grad_bot = 0; }
}

/* ------------------------------------------------------------ flexbox */
static bool flex_dir(style_t *st, const char *v) {
    if (!strcasecmp(v, "row")) { st->flex_col = 0; st->flex_rev = 0; }
    else if (!strcasecmp(v, "row-reverse")) { st->flex_col = 0; st->flex_rev = 1; }
    else if (!strcasecmp(v, "column")) { st->flex_col = 1; st->flex_rev = 0; }
    else if (!strcasecmp(v, "column-reverse")) { st->flex_col = 1; st->flex_rev = 1; }
    else return false;
    return true;
}
static void flex_wrap(style_t *st, const char *v) {
    st->flex_wrap = !strcasecmp(v, "wrap") ? 1 : !strcasecmp(v, "wrap-reverse") ? 2 : 0;
}
static u8 justify_of(const char *v) {
    while (!strncasecmp(v, "safe ", 5) || !strncasecmp(v, "unsafe ", 7)) v = strchr(v, ' ') + 1;
    if (!strcasecmp(v, "flex-end") || !strcasecmp(v, "end") || !strcasecmp(v, "right")) return FJ_END;
    if (!strcasecmp(v, "center")) return FJ_CENTER;
    if (!strcasecmp(v, "space-between")) return FJ_BETWEEN;
    if (!strcasecmp(v, "space-around")) return FJ_AROUND;
    if (!strcasecmp(v, "space-evenly")) return FJ_EVENLY;
    return FJ_START;
}
/* -1 = valor desconhecido; FA_AUTO só para align-self */
static int align_of(const char *v) {
    while (!strncasecmp(v, "safe ", 5) || !strncasecmp(v, "unsafe ", 7)) v = strchr(v, ' ') + 1;
    if (!strcasecmp(v, "auto")) return FA_AUTO;
    if (!strcasecmp(v, "stretch") || !strcasecmp(v, "normal")) return FA_STRETCH;
    if (!strcasecmp(v, "flex-start") || !strcasecmp(v, "start") || !strcasecmp(v, "self-start")) return FA_START;
    if (!strcasecmp(v, "flex-end") || !strcasecmp(v, "end") || !strcasecmp(v, "self-end")) return FA_END;
    if (!strcasecmp(v, "center")) return FA_CENTER;
    if (strstr(v, "baseline")) return FA_BASELINE;
    return -1;
}
static bool is_number(const char *s) {
    const char *p = s;
    bool ok;
    parse_num(&p, &ok);
    return ok && !*p;
}
/* flex: none | auto | initial | <grow> [<shrink>] [<basis>] */
static void flex_short(style_t *st, const char *v, lctx_t *c) {
    if (!strcasecmp(v, "none")) { st->grow = 0; st->shrink = 0; st->basis = (len_t){0, U_AUTO}; return; }
    if (!strcasecmp(v, "auto")) { st->grow = 1; st->shrink = 1; st->basis = (len_t){0, U_AUTO}; return; }
    if (!strcasecmp(v, "initial")) { st->grow = 0; st->shrink = 1; st->basis = (len_t){0, U_AUTO}; return; }
    char tok[3][64];
    int n = split_tokens(v, tok, 3);
    float g = 1, s = 1;
    len_t b = {0, U_PX};
    int nums = 0;
    for (int i = 0; i < n; i++) {
        if (is_number(tok[i]) && nums < 2) {
            const char *p = tok[i];
            bool ok;
            float x = parse_num(&p, &ok);
            if (nums++ == 0) g = x; else s = x;
        } else if (!strcasecmp(tok[i], "auto") || !strcasecmp(tok[i], "content")) b = (len_t){0, U_AUTO};
        else { len_t l; if (parse_len(tok[i], c, &l, false)) b = l; }
    }
    st->grow = g < 0 ? 0 : g;
    st->shrink = s < 0 ? 0 : s;
    st->basis = b;
}

/* ============================================================ transform e translate (CSS Transforms 1 e 2)
 * Só a translação entra na pintura e no clique: translate(), translateX/Y/3d(), matrix() e matrix3d() somam o
 * deslocamento; rotate, scale e skew não mudam a geometria aqui. % é da caixa de borda do próprio elemento. */
static void len_add(len_t *a, len_t b) {
    if (b.u == U_PCT) {
        float apx = a->u == U_PCT ? a->px : a->v;
        float apc = a->u == U_PCT ? a->v : 0;
        a->u = U_PCT; a->v = apc + b.v; a->px = apx + b.px;
    } else if (a->u == U_PCT) a->px += b.v;
    else { a->u = U_PX; a->v += b.v; }
}
static bool tr_len(const char *s, const char *e, lctx_t *c, len_t *out) {
    char t[96];
    while (s < e && isspace((u8)*s)) s++;
    while (e > s && isspace((u8)e[-1])) e--;
    int n = (int)(e - s);
    if (n <= 0 || n >= (int)sizeof t) return false;
    memcpy(t, s, (usize)n);
    t[n] = 0;
    if (!strcmp(t, "0")) { out->u = U_PX; out->v = 0; out->px = 0; return true; }
    return parse_len(t, c, out, true) && (out->u == U_PX || out->u == U_PCT);
}
/* próximo argumento até a vírgula (ou espaço, sem vírgulas) fora de parênteses */
static const char *tr_arg(const char *p, const char *e, bool spaces) {
    int lvl = 0;
    for (; p < e; p++) {
        if (*p == '(') lvl++;
        else if (*p == ')') lvl--;
        else if (!lvl && (*p == ',' || (spaces && isspace((u8)*p)))) break;
    }
    return p;
}
/* <filter-value-list> (Filter Effects 1, 13.1): até 6 funções; um valor inválido anula a declaração inteira */
static void filter_decl(style_t *st, const char *v, lctx_t *c) {
    static const struct { const char *n; u8 op; float def; } F[] = {
        {"blur", WFX_BLUR, 0}, {"brightness", WFX_BRIGHTNESS, 1}, {"contrast", WFX_CONTRAST, 1}, {"grayscale", WFX_GRAYSCALE, 1},
        {"invert", WFX_INVERT, 1}, {"opacity", WFX_OPACITY, 1}, {"saturate", WFX_SATURATE, 1}, {"sepia", WFX_SEPIA, 1},
        {"hue-rotate", WFX_HUE, 0},
    };
    u8 op[6];
    float val[6];
    int n = 0;
    const char *p = v, *e = v + strlen(v);
    while (p < e && isspace((u8)*p)) p++;
    if (p >= e || !strncasecmp(p, "none", 4)) { st->bdf_n = 0; return; }
    while (p < e) {
        while (p < e && isspace((u8)*p)) p++;
        if (p >= e) break;
        const char *ns = p;
        while (p < e && *p != '(' && !isspace((u8)*p)) p++;
        if (p >= e || *p != '(') return;   /* url(#id) e outros: não suportados, a declaração não vale */
        char fn[16];
        int fl = (int)(p - ns);
        if (fl <= 0 || fl >= (int)sizeof fn) return;
        for (int i = 0; i < fl; i++) fn[i] = (char)tolower((u8)ns[i]);
        fn[fl] = 0;
        const char *as = ++p;
        int lvl = 1;
        while (p < e && lvl) { if (*p == '(') lvl++; else if (*p == ')') lvl--; if (lvl) p++; }
        const char *ae = p;
        if (p < e) p++;
        int k = -1;
        for (int i = 0; i < (int)(sizeof F / sizeof F[0]); i++) if (!strcmp(fn, F[i].n)) k = i;
        if (k < 0 || n >= 6) return;
        while (as < ae && isspace((u8)*as)) as++;
        while (ae > as && isspace((u8)ae[-1])) ae--;
        float x = F[k].def;
        if (ae > as) {
            char t[64];
            int tl = (int)(ae - as);
            if (tl >= (int)sizeof t) return;
            memcpy(t, as, (usize)tl);
            t[tl] = 0;
            if (F[k].op == WFX_BLUR) {
                len_t L;
                if (!strcmp(t, "0")) x = 0;
                else if (parse_len(t, c, &L, false) && L.u == U_PX) x = L.v;
                else return;
            } else if (F[k].op == WFX_HUE) {
                const char *end = t;
                bool ok;
                double d = parse_num(&end, &ok);
                if (!ok) return;
                if (!strcasecmp(end, "rad")) d = d * 180.0 / 3.14159265358979;
                else if (!strcasecmp(end, "turn")) d *= 360.0;
                else if (!strcasecmp(end, "grad")) d *= 0.9;
                else if (*end && strcasecmp(end, "deg")) return;
                x = (float)d;
            } else {
                const char *end = t;
                bool ok;
                double d = parse_num(&end, &ok);
                if (!ok || d < 0) return;
                if (*end == '%') d /= 100.0;
                else if (*end) return;
                x = (float)d;
                /* grayscale, invert, opacity e sepia saturam em 100% */
                if ((F[k].op == WFX_GRAYSCALE || F[k].op == WFX_INVERT || F[k].op == WFX_OPACITY || F[k].op == WFX_SEPIA) && x > 1) x = 1;
            }
        }
        if (x < 0 && F[k].op == WFX_BLUR) return;
        op[n] = F[k].op;
        val[n] = x;
        n++;
    }
    st->bdf_n = (u8)n;
    for (int i = 0; i < n; i++) { st->bdf_op[i] = op[i]; st->bdf_v[i] = val[i]; }
}

static void transform_decl(style_t *st, const char *v, lctx_t *c, int which) {
    len_t x = {0, U_PX, 0}, y = {0, U_PX, 0};
    bool any = false;
    st->tr_x[which] = x; st->tr_y[which] = y;
    st->has_tr &= (u8)~(1u << which);
    const char *p = v, *e = v + strlen(v);
    while (p < e && isspace((u8)*p)) p++;
    if (!strncasecmp(p, "none", 4)) return;
    if (which) {   /* translate: x [y [z]] */
        const char *q = tr_arg(p, e, true);
        if (!tr_len(p, q, c, &x)) return;
        while (q < e && isspace((u8)*q)) q++;
        if (q < e) { const char *r = tr_arg(q, e, true); if (!tr_len(q, r, c, &y)) return; }
        any = true;
    } else {
        while (p < e) {
            while (p < e && (isspace((u8)*p) || *p == ',')) p++;
            const char *ns = p;
            while (p < e && *p != '(' && !isspace((u8)*p)) p++;
            if (p >= e || *p != '(') break;
            char fn[20];
            int fl = (int)(p - ns);
            if (fl <= 0 || fl >= (int)sizeof fn) return;
            for (int i = 0; i < fl; i++) fn[i] = (char)tolower((u8)ns[i]);
            fn[fl] = 0;
            const char *as = ++p;
            int lvl = 1;
            while (p < e && lvl) { if (*p == '(') lvl++; else if (*p == ')') lvl--; if (lvl) p++; }
            const char *ae = p;
            if (p < e) p++;
            const char *args[16];
            const char *arge[16];
            int na = 0;
            bool commas = false;
            for (const char *q = as; q < ae && !commas; q++) commas = *q == ',';
            for (const char *q = as; q < ae && na < 16;) {
                while (q < ae && isspace((u8)*q)) q++;
                if (q >= ae) break;
                const char *r = tr_arg(q, ae, !commas);
                args[na] = q; arge[na] = r; na++;
                q = r < ae ? r + 1 : r;
            }
            len_t a, b;
            if (!strcmp(fn, "translate") || !strcmp(fn, "translate3d")) {
                if (na >= 1 && tr_len(args[0], arge[0], c, &a)) { len_add(&x, a); any = true; }
                if (na >= 2 && tr_len(args[1], arge[1], c, &b)) { len_add(&y, b); any = true; }
            } else if (!strcmp(fn, "translatex")) {
                if (na >= 1 && tr_len(args[0], arge[0], c, &a)) { len_add(&x, a); any = true; }
            } else if (!strcmp(fn, "translatey")) {
                if (na >= 1 && tr_len(args[0], arge[0], c, &a)) { len_add(&y, a); any = true; }
            } else if (!strcmp(fn, "matrix") || !strcmp(fn, "matrix3d")) {
                int ix = fn[6] ? 12 : 4;
                if (na > ix + 1) {
                    const char *q = args[ix]; bool ok1, ok2;
                    float ex = parse_num(&q, &ok1);
                    q = args[ix + 1];
                    float ey = parse_num(&q, &ok2);
                    if (ok1 && ok2) { x.v += ex; y.v += ey; if (x.u == U_PCT) x.px += ex, x.v -= ex; if (y.u == U_PCT) y.px += ey, y.v -= ey; any = true; }
                }
            }
        }
    }
    if (!any || (x.v == 0 && y.v == 0 && x.px == 0 && y.px == 0)) return;
    st->tr_x[which] = x; st->tr_y[which] = y;
    st->has_tr |= (u8)(1u << which);
}

/* ============================================================ box-shadow
 * Guarda a primeira sombra externa da lista: <dx> <dy> [blur] [spread] e a cor (currentcolor sem cor). */
static void box_shadow(style_t *st, const char *v, lctx_t *c) {
    st->shadow = 0;
    if (!v || !strcasecmp(v, "none")) return;
    const char *p = v;
    while (*p) {
        /* uma sombra vai até a próxima vírgula fora de parênteses */
        const char *s = p;
        int lvl = 0;
        while (*p && (lvl || *p != ',')) { if (*p == '(') lvl++; else if (*p == ')' && lvl) lvl--; p++; }
        const char *e = p;
        if (*p == ',') p++;
        float num[4];
        int nn = 0;
        u32 col = 0;
        bool has_col = false, inset = false;
        for (const char *q = s; q < e;) {
            while (q < e && isspace(*q)) q++;
            if (q >= e) break;
            const char *ts = q;
            int l2 = 0;
            while (q < e && (l2 || !isspace(*q))) { if (*q == '(') l2++; else if (*q == ')' && l2) l2--; q++; }
            char tok[160];
            int tl = (int)(q - ts);
            if (tl <= 0 || tl >= (int)sizeof tok) continue;
            memcpy(tok, ts, (usize)tl);
            tok[tl] = 0;
            len_t ln;
            if (!strcasecmp(tok, "inset")) inset = true;
            else if (nn < 4 && (isdigit(tok[0]) || tok[0] == '-' || tok[0] == '.' || tok[0] == '+' || !strncasecmp(tok, "calc(", 5)) &&
                     parse_len(tok, c, &ln, true) && (ln.u == U_PX || (ln.u == U_NONE && ln.v == 0))) num[nn++] = ln.v;
            else if (css_color(tok, &col)) has_col = true;
        }
        if (inset || nn < 2) continue;
        st->shadow = 1;
        st->sh_dx = (short)num[0];
        st->sh_dy = (short)num[1];
        st->sh_blur = nn > 2 ? (short)MAX(0, num[2]) : 0;
        st->sh_spread = nn > 3 ? (short)num[3] : 0;
        st->sh_color = has_col ? col : st->color;
        return;
    }
}

static void apply_decl(style_t *st, const style_t *ps, int prop, const char *v, lctx_t *c, extra_t *x) {
    bool inherit = !strcasecmp(v, "inherit");
    bool initial = !strcasecmp(v, "initial") || !strcasecmp(v, "unset") || !strcasecmp(v, "revert");
    len_t l;
    u32 col;
    switch (prop) {
    case P_DISPLAY: {
        int d = display_of(v);
        if (d >= 0) { st->display = (u8)d; st->bfc = !strcasecmp(v, "flow-root"); st->contents = !strcasecmp(v, "contents"); }
        x->flex = !strcasecmp(v, "flex") || !strcasecmp(v, "inline-flex");
        x->grid = !strcasecmp(v, "grid") || !strcasecmp(v, "inline-grid");
        break;
    }
    case P_COLOR:
        if (inherit) st->color = ps->color;
        else if (!strcasecmp(v, "currentcolor")) {}
        else if (css_color(v, &col)) { st->color = col; x->set_color = true; }
        break;
    case P_BACKGROUND:
        if (initial) { st->bg = 0; st->grad_bot = 0; layer_reset(&st->bgi); }
        else { bg_value(st, v); layer_short(&st->bgi, v, c); }
        break;
    case P_BACKGROUND_IMAGE:
        if (initial) { st->bg = 0; st->grad_bot = 0; st->bgi.url = NULL; }
        else { bg_value(st, v); st->bgi.url = css_url(v, c); }
        break;
    case P_BG_REPEAT: layer_repeat(&st->bgi, v); break;
    case P_BG_POSITION: layer_pos(&st->bgi, v, c); break;
    case P_BG_SIZE: layer_size(&st->bgi, v, c); break;
    case P_MASK: case P_WK_MASK:
        if (initial || !strcasecmp(v, "none")) layer_reset(&st->mask);
        else layer_short(&st->mask, v, c);
        break;
    case P_MASK_IMAGE: case P_WK_MASK_IMAGE: st->mask.url = initial ? NULL : css_url(v, c); break;
    case P_MASK_REPEAT: case P_WK_MASK_REPEAT: layer_repeat(&st->mask, v); break;
    case P_MASK_POSITION: case P_WK_MASK_POSITION: layer_pos(&st->mask, v, c); break;
    case P_MASK_SIZE: case P_WK_MASK_SIZE: layer_size(&st->mask, v, c); break;
    case P_BACKGROUND_COLOR:
        if (css_color(v, &col)) { st->bg = col; st->grad_bot = 0; }
        else if (initial) st->bg = 0;
        break;
    case P_FONT_WEIGHT: st->weight = (u8)(inherit ? ps->weight : weight_of(v, st->weight)); break;
    case P_FONT_STYLE: st->italic = !strcasecmp(v, "italic") || !strcasecmp(v, "oblique"); break;
    case P_FONT_FAMILY: st->mono = family_mono(v); st->ahem = family_ahem(v); break;
    case P_TEXT_ALIGN:
        x->set_align = true;
        if (!strcasecmp(v, "center") || !strcasecmp(v, "-webkit-center") || !strcasecmp(v, "-moz-center")) st->align = TA_CENTER;
        else if (!strcasecmp(v, "right") || !strcasecmp(v, "-webkit-right")) st->align = TA_RIGHT;
        else if (!strcasecmp(v, "left") || !strcasecmp(v, "-webkit-left")) st->align = TA_LEFT;
        else if (!strcasecmp(v, "end")) st->align = TA_END;
        else if (!strcasecmp(v, "justify")) st->align = TA_JUSTIFY;
        else if (inherit) st->align = ps->align;
        else st->align = TA_START;
        st->center_block = !strcasecmp(v, "-webkit-center") || !strcasecmp(v, "-moz-center");
        break;
    case P_TEXT_DECORATION: case P_TEXT_DECORATION_LINE:
        if (inherit) { st->underline = ps->underline; st->strike = ps->strike; break; }   /* o preflight do Tailwind: a{text-decoration:inherit} */
        if (strstr(v, "none") || initial) { st->underline = 0; st->strike = 0; }
        if (strstr(v, "underline")) st->underline = 1;
        if (strstr(v, "line-through")) st->strike = 1;
        break;
    case P_TEXT_TRANSFORM:
        st->transform = !strcasecmp(v, "uppercase") ? TT_UPPER : !strcasecmp(v, "lowercase") ? TT_LOWER :
                        !strcasecmp(v, "capitalize") ? TT_CAPITALIZE : TT_NONE;
        break;
    case P_TEXT_INDENT: if (parse_len(v, c, &l, true)) st->indent = l; break;
    case P_WHITE_SPACE:
        if (!strcasecmp(v, "pre")) st->ws = WS_PRE;
        else if (!strcasecmp(v, "nowrap")) st->ws = WS_NOWRAP;
        else if (!strcasecmp(v, "pre-wrap") || !strcasecmp(v, "break-spaces")) st->ws = WS_PRE_WRAP;
        else if (!strcasecmp(v, "pre-line")) st->ws = WS_PRE_LINE;
        else if (inherit) st->ws = ps->ws;
        else st->ws = WS_NORMAL;
        break;
    case P_LINE_HEIGHT: if (inherit) { st->lh = ps->lh; st->lh_mode = ps->lh_mode; } else set_lh(st, v, c); break;
    case P_LIST_STYLE: case P_LIST_STYLE_TYPE: {
        char tok[4][64];
        int n = split_tokens(v, tok, 4);
        for (int i = 0; i < n; i++) { int ls = list_of(tok[i]); if (ls >= 0) st->list = (u8)ls; }
        break;
    }
    case P_MARGIN:
        if (inherit) { for (int i = 0; i < 4; i++) st->margin[i] = ps->margin[i]; }
        else if (initial) { for (int i = 0; i < 4; i++) st->margin[i] = (len_t){0, U_PX}; } else four(v, c, st->margin, true);
        break;
    case P_MARGIN_TOP: case P_MARGIN_RIGHT: case P_MARGIN_BOTTOM: case P_MARGIN_LEFT:
        if (inherit) st->margin[prop - P_MARGIN_TOP] = ps->margin[prop - P_MARGIN_TOP];
        else if (initial) st->margin[prop - P_MARGIN_TOP] = (len_t){0, U_PX};
        else if (parse_len(v, c, &l, true)) st->margin[prop - P_MARGIN_TOP] = l;
        break;
    case P_PADDING:
        if (inherit) { for (int i = 0; i < 4; i++) st->pad[i] = ps->pad[i]; }
        else if (initial) { for (int i = 0; i < 4; i++) st->pad[i] = (len_t){0, U_PX}; } else four(v, c, st->pad, false);
        break;
    case P_PADDING_TOP: case P_PADDING_RIGHT: case P_PADDING_BOTTOM: case P_PADDING_LEFT:
        if (inherit) st->pad[prop - P_PADDING_TOP] = ps->pad[prop - P_PADDING_TOP];
        else if (initial) st->pad[prop - P_PADDING_TOP] = (len_t){0, U_PX};
        else if (parse_len(v, c, &l, false)) st->pad[prop - P_PADDING_TOP] = l;
        break;
    case P_BORDER: apply_border(st, v, c, 0, 3); break;
    case P_BORDER_TOP: case P_BORDER_RIGHT: case P_BORDER_BOTTOM: case P_BORDER_LEFT:
        apply_border(st, v, c, prop - P_BORDER_TOP, prop - P_BORDER_TOP);
        break;
    case P_BORDER_WIDTH: {
        char tok[4][64];
        int n = split_tokens(v, tok, 4);
        float w[4];
        int k = 0;
        for (int i = 0; i < n; i++) { bool ok; float bw = border_width_of(tok[i], c, &ok); if (ok) w[k++] = bw; }
        if (k == 1) for (int i = 0; i < 4; i++) st->bw[i] = w[0];
        else if (k == 2) { st->bw[0] = st->bw[2] = w[0]; st->bw[1] = st->bw[3] = w[1]; }
        else if (k == 3) { st->bw[0] = w[0]; st->bw[1] = st->bw[3] = w[1]; st->bw[2] = w[2]; }
        else if (k == 4) for (int i = 0; i < 4; i++) st->bw[i] = w[i];
        break;
    }
    case P_BORDER_COLOR: {
        char tok[4][64];
        int n = split_tokens(v, tok, 4);
        u32 cc[4];
        int k = 0;
        for (int i = 0; i < n; i++) if (css_color(tok[i], &cc[k])) k++;
        if (k == 1) for (int i = 0; i < 4; i++) st->bc[i] = cc[0];
        else if (k == 2) { st->bc[0] = st->bc[2] = cc[0]; st->bc[1] = st->bc[3] = cc[1]; }
        else if (k == 3) { st->bc[0] = cc[0]; st->bc[1] = st->bc[3] = cc[1]; st->bc[2] = cc[2]; }
        else if (k == 4) for (int i = 0; i < 4; i++) st->bc[i] = cc[i];
        break;
    }
    case P_BORDER_STYLE: {
        char tok[4][64];
        int n = split_tokens(v, tok, 4);
        if (n == 1 && border_style_none(tok[0])) for (int i = 0; i < 4; i++) st->bw[i] = 0;
        else if (n == 1) for (int i = 0; i < 4; i++) { if (st->bw[i] == 0) st->bw[i] = 3 * c->zoom; }
        break;
    }
    case P_BORDER_TOP_WIDTH: case P_BORDER_RIGHT_WIDTH: case P_BORDER_BOTTOM_WIDTH: case P_BORDER_LEFT_WIDTH: {
        bool ok;
        float bw = border_width_of(v, c, &ok);
        if (ok) st->bw[prop - P_BORDER_TOP_WIDTH] = bw;
        break;
    }
    case P_BORDER_TOP_COLOR: case P_BORDER_RIGHT_COLOR: case P_BORDER_BOTTOM_COLOR: case P_BORDER_LEFT_COLOR:
        if (css_color(v, &col)) st->bc[prop - P_BORDER_TOP_COLOR] = col;
        break;
    case P_BORDER_TOP_STYLE: case P_BORDER_RIGHT_STYLE: case P_BORDER_BOTTOM_STYLE: case P_BORDER_LEFT_STYLE:
        if (border_style_none(v)) st->bw[prop - P_BORDER_TOP_STYLE] = 0;
        else if (st->bw[prop - P_BORDER_TOP_STYLE] == 0) st->bw[prop - P_BORDER_TOP_STYLE] = 3 * c->zoom;
        break;
    case P_WIDTH: if (parse_len(v, c, &l, false)) st->width = l; break;
    case P_HEIGHT: if (parse_len(v, c, &l, false)) st->height = l; break;
    case P_MIN_WIDTH: if (parse_len(v, c, &l, false)) st->min_w = l; break;
    case P_MAX_WIDTH: if (parse_len(v, c, &l, false)) st->max_w = l; break;
    case P_MIN_HEIGHT: if (parse_len(v, c, &l, false)) st->min_h = l; break;
    case P_MAX_HEIGHT:
        if (inherit) st->max_h = ps->max_h;
        else if (!strcasecmp(v, "none")) st->max_h = (len_t){0, U_AUTO};
        else if (parse_len(v, c, &l, false)) st->max_h = l;
        break;
    case P_VISIBILITY: st->hidden = !strcasecmp(v, "hidden") || !strcasecmp(v, "collapse"); break;
    case P_VERTICAL_ALIGN:
        st->valign = !strcasecmp(v, "middle") ? VA_MIDDLE : !strcasecmp(v, "top") ? VA_TOP : !strcasecmp(v, "bottom") ? VA_BOTTOM :
                     !strcasecmp(v, "sub") ? VA_SUB : !strcasecmp(v, "super") ? VA_SUPER : !strcasecmp(v, "text-top") ? VA_TEXT_TOP :
                     !strcasecmp(v, "text-bottom") ? VA_TEXT_BOTTOM : VA_BASELINE;
        break;
    case P_BORDER_RADIUS: {
        char tok[4][64];
        if (split_tokens(v, tok, 4) >= 1 && parse_len(tok[0], c, &l, false)) st->radius = l.u == U_PCT ? (l.v >= 50 ? 9999 : l.v * 0.4f) : l.v;
        break;
    }
    case P_BOX_SHADOW: box_shadow(st, v, c); break;
    case P_CONTENT: x->content = v; break;
    case P_COUNTER_RESET: case P_COUNTER_INCREMENT: case P_COUNTER_SET: x->cnt[prop - P_COUNTER_RESET] = v; break;
    case P_DIRECTION:
        if (!strcasecmp(v, "rtl")) st->rtl = 1;
        else if (!strcasecmp(v, "ltr") || initial) st->rtl = 0;
        else if (inherit) st->rtl = ps->rtl;
        break;
    case P_BORDER_SPACING: {
        /* um valor: os dois eixos; dois: horizontal e vertical */
        char a[64];
        const char *q = v;
        int k = 0;
        while (*q && !isspace(*q) && k < 63) a[k++] = *q++;
        a[k] = 0;
        len_t l2;
        if (parse_len(a, c, &l, false) && l.u == U_PX) {
            st->spacing = st->spacing_v = l.v;
            while (isspace(*q)) q++;
            if (*q && parse_len(q, c, &l2, false) && l2.u == U_PX) st->spacing_v = l2.v;
        }
        break;
    }
    case P_BORDER_COLLAPSE: st->collapse = !strcasecmp(v, "collapse"); break;
    case P_POSITION:
        x->position = !strcasecmp(v, "relative") ? 1 : !strcasecmp(v, "absolute") ? 2 : !strcasecmp(v, "fixed") ? 3 : 0;
        x->sticky = !strcasecmp(v, "sticky") || !strcasecmp(v, "-webkit-sticky");
        break;
    case P_LEFT:
        if (parse_len(v, c, &l, true)) { st->inset[3] = l; if (l.u == U_PX) { x->left = l.v / c->zoom; x->has_left = true; } }
        else st->inset[3] = (len_t){0, U_AUTO};
        break;
    case P_TOP:
        if (parse_len(v, c, &l, true)) { st->inset[0] = l; if (l.u == U_PX) { x->top = l.v / c->zoom; x->has_top = true; } }
        else st->inset[0] = (len_t){0, U_AUTO};
        break;
    case P_RIGHT: st->inset[1] = parse_len(v, c, &l, true) ? l : (len_t){0, U_AUTO}; break;
    case P_BOTTOM: st->inset[2] = parse_len(v, c, &l, true) ? l : (len_t){0, U_AUTO}; break;
    case P_INSET: {
        len_t o[4];
        for (int i = 0; i < 4; i++) o[i] = (len_t){0, U_AUTO};
        four(v, c, o, true);
        for (int i = 0; i < 4; i++) st->inset[i] = o[i];
        break;
    }
    case P_OVERFLOW: case P_OVERFLOW_X: case P_OVERFLOW_Y: {
        /* overflow (um ou dois valores: x y), overflow-x e overflow-y; qualquer eixo que não seja visible recorta */
        char w0[16] = {0}, w1[16] = {0};
        const char *q = v;
        for (int k = 0; k < 2; k++) {
            while (*q && isspace((u8)*q)) q++;
            int n = 0;
            char *w = k ? w1 : w0;
            while (*q && !isspace((u8)*q) && n < 15) w[n++] = (char)tolower((u8)*q++);
            w[n] = 0;
        }
        if (!w1[0]) memcpy(w1, w0, sizeof w1);
        u8 a0 = !strcmp(w0, "hidden") || !strcmp(w0, "clip") ? 1 : !strcmp(w0, "auto") || !strcmp(w0, "scroll") || !strcmp(w0, "overlay") ? 2 : 0;
        u8 a1 = !strcmp(w1, "hidden") || !strcmp(w1, "clip") ? 1 : !strcmp(w1, "auto") || !strcmp(w1, "scroll") || !strcmp(w1, "overlay") ? 2 : 0;
        if (prop != P_OVERFLOW_Y) x->ov[0] = a0;
        if (prop != P_OVERFLOW_X) x->ov[1] = prop == P_OVERFLOW ? a1 : a0;
        x->overflow_hidden = x->ov[0] == 1 && x->ov[1] == 1;
        x->overflow_any = x->ov[0] || x->ov[1];
        break;
    }
    case P_TRANSFORM: case P_TRANSLATE: transform_decl(st, v, c, prop == P_TRANSLATE); break;
    case P_BACKDROP_FILTER: filter_decl(st, v, c); break;
    case P_OPACITY: { const char *p = v; bool ok, isn; float o = parse_num(&p, &ok); if (!ok && calc_num_of(v, c, &o, &isn)) ok = isn; x->opacity0 = ok && o < 0.05f; break; }
    case P_FLOAT:
        x->flt = !strcasecmp(v, "left") || !strcasecmp(v, "inline-start") ? 1 : !strcasecmp(v, "right") || !strcasecmp(v, "inline-end") ? 2 : 0;
        break;
    case P_CLEAR:
        st->clear = !strcasecmp(v, "left") || !strcasecmp(v, "inline-start") ? 1 : !strcasecmp(v, "right") || !strcasecmp(v, "inline-end") ? 2 :
                    !strcasecmp(v, "both") ? 3 : 0;
        break;
    case P_FLEX_DIRECTION: flex_dir(st, v); break;
    case P_FLEX_WRAP: flex_wrap(st, v); break;
    case P_FLEX_FLOW: {
        char tok[2][64];
        int n = split_tokens(v, tok, 2);
        for (int i = 0; i < n; i++) { if (!flex_dir(st, tok[i])) flex_wrap(st, tok[i]); }
        break;
    }
    case P_FLEX: flex_short(st, v, c); break;
    case P_FLEX_GROW: { const char *p = v; bool ok; float g = parse_num(&p, &ok); if (ok && g >= 0) st->grow = g; break; }
    case P_FLEX_SHRINK: { const char *p = v; bool ok; float g = parse_num(&p, &ok); if (ok && g >= 0) st->shrink = g; break; }
    case P_FLEX_BASIS:
        if (!strcasecmp(v, "auto") || !strcasecmp(v, "content")) st->basis = (len_t){0, U_AUTO};
        else if (parse_len(v, c, &l, false)) st->basis = l;
        break;
    case P_JUSTIFY_CONTENT: st->justify = justify_of(v); break;
    case P_ALIGN_ITEMS: { int a = align_of(v); if (a > 0) st->align_items = (u8)a; break; }
    case P_ALIGN_SELF: { int a = align_of(v); if (a >= 0) st->align_self = (u8)a; break; }
    case P_ALIGN_CONTENT: { int a = align_of(v); st->align_content = (u8)(a > 0 ? a : FA_STRETCH);
        if (!strcasecmp(v, "space-between") || !strcasecmp(v, "space-around") || !strcasecmp(v, "space-evenly")) st->align_content = FA_START;
        break; }
    case P_GAP: {
        char tok[2][64];
        int n = split_tokens(v, tok, 2);
        if (n >= 1 && parse_len(tok[0], c, &l, false) && l.u == U_PX) st->gap_row = st->gap_col = l.v;
        if (n >= 2 && parse_len(tok[1], c, &l, false) && l.u == U_PX) st->gap_col = l.v;
        if (!strcasecmp(v, "normal")) st->gap_row = st->gap_col = 0;
        break;
    }
    case P_ROW_GAP: if (parse_len(v, c, &l, false) && l.u == U_PX) st->gap_row = l.v; else if (!strcasecmp(v, "normal")) st->gap_row = 0; break;
    case P_COLUMN_GAP: if (parse_len(v, c, &l, false) && l.u == U_PX) st->gap_col = l.v; else if (!strcasecmp(v, "normal")) st->gap_col = 0; break;
    case P_ORDER: st->order = atoi(v); break;
    case P_GRID_TCOLS: grid_tracks(v, c, &st->gcols); break;
    case P_GRID_TROWS: grid_tracks(v, c, &st->grows); break;
    case P_GRID_TAREAS: grid_areas(st, v, c); break;
    case P_GRID_TEMPLATE: case P_GRID: grid_template(st, v, c, prop == P_GRID); break;
    case P_GRID_AUTO_ROWS: { gtmpl_t t = {0}; grid_tracks(v, c, &t); st->gauto_row = t.n ? t.t[0] : (gtrack_t){{0, U_AUTO}, {0, U_AUTO}}; break; }
    case P_GRID_AUTO_COLS: { gtmpl_t t = {0}; grid_tracks(v, c, &t); st->gauto_col = t.n ? t.t[0] : (gtrack_t){{0, U_AUTO}, {0, U_AUTO}}; break; }
    case P_GRID_AUTO_FLOW: st->gflow_col = strstr(v, "column") != NULL; break;
    case P_GRID_AREA: {
        /* nome, ou row-start / column-start / row-end / column-end */
        char part[4][96];
        int n = grid_split_slash(v, part, 4);
        gline_t l[4] = {0};
        for (int i = 0; i < n; i++) grid_line(part[i], c, &l[i]);
        if (n == 1 && l[0].name) { st->grw = st->gcol = (gline_t){0, 0, 0, l[0].name}; break; }
        st->grw = (gline_t){l[0].s, n > 2 ? l[2].s : 0, n > 2 && l[2].span ? l[2].span : l[0].span, l[0].name};
        st->gcol = (gline_t){n > 1 ? l[1].s : 0, n > 3 ? l[3].s : 0, n > 3 && l[3].span ? l[3].span : n > 1 ? l[1].span : 0, n > 1 ? l[1].name : NULL};
        break;
    }
    case P_GRID_COLUMN: case P_GRID_ROW: {
        char part[2][96];
        int n = grid_split_slash(v, part, 2);
        gline_t a = {0}, b = {0};
        if (n >= 1) grid_line(part[0], c, &a);
        if (n >= 2) grid_line(part[1], c, &b);
        gline_t r = {a.s, b.s, b.span ? b.span : a.span, a.name};
        if (n == 1 && a.name) r.name = a.name;
        if (prop == P_GRID_COLUMN) st->gcol = r; else st->grw = r;
        break;
    }
    case P_GRID_CS: case P_GRID_RS: case P_GRID_CE: case P_GRID_RE: {
        gline_t a = {0};
        grid_line(v, c, &a);
        gline_t *g = prop == P_GRID_CS || prop == P_GRID_CE ? &st->gcol : &st->grw;
        if (prop == P_GRID_CS || prop == P_GRID_RS) { g->s = a.s; if (a.span) g->span = a.span; if (a.name) g->name = a.name; }
        else { g->e = a.s; if (a.span) g->span = a.span; }
        break;
    }
    case P_JUSTIFY_ITEMS: { int a = align_of(v); if (a >= 0) st->justify_items = (u8)a; break; }
    case P_JUSTIFY_SELF: { int a = align_of(v); if (a >= 0) st->justify_self = (u8)a; break; }
    case P_PLACE_ITEMS: case P_PLACE_SELF: {
        char t[2][64];
        int n = split_tokens(v, t, 2);
        int a = n >= 1 ? align_of(t[0]) : -1, b = n >= 2 ? align_of(t[1]) : a;
        if (prop == P_PLACE_ITEMS) { if (a > 0) st->align_items = (u8)a; if (b >= 0) st->justify_items = (u8)b; }
        else { if (a >= 0) st->align_self = (u8)a; if (b >= 0) st->justify_self = (u8)b; }
        break;
    }
    case P_PLACE_CONTENT: {
        char t[2][64];
        int n = split_tokens(v, t, 2);
        if (n >= 1) { int a = align_of(t[0]); st->align_content = (u8)(a > 0 ? a : FA_STRETCH); st->justify = justify_of(n >= 2 ? t[1] : t[0]); }
        break;
    }
    case P_CLIP: break;
    case P_BOX_SIZING: st->border_box = !strcasecmp(v, "border-box"); break;
    case P_CONTENT_VIS: break;
    }
}

static void apply_font(style_t *st, const style_t *ps, int prop, const char *v, lctx_t *c) {
    if (prop == P_FONT_SIZE) {
        if (!strcasecmp(v, "inherit")) st->size = ps->size;
        else set_font_size(st, v, c, ps->size);
        return;
    }
    /* font: [style] [variant] [weight] size[/lh] family */
    char tok[12][64];
    int n = split_tokens(v, tok, 12);
    if (n == 1 && (!strcasecmp(tok[0], "inherit") || !strcasecmp(tok[0], "caption") || !strcasecmp(tok[0], "menu"))) return;
    st->weight = FONT_REGULAR;
    st->italic = 0;
    for (int i = 0; i < n; i++) {
        char *t = tok[i];
        if (!strcasecmp(t, "italic") || !strcasecmp(t, "oblique")) { st->italic = 1; continue; }
        if (!strcasecmp(t, "bold") || !strcasecmp(t, "bolder") || (isdigit(t[0]) && strlen(t) == 3 && t[1] == '0' && t[2] == '0')) {
            st->weight = (u8)weight_of(t, st->weight);
            continue;
        }
        if (!strcasecmp(t, "normal") || !strcasecmp(t, "small-caps")) continue;
        char *slash = strchr(t, '/');
        if (slash) *slash = 0;
        if (set_font_size(st, t, c, ps->size)) {
            lctx_t c2 = *c;
            c2.fs = st->size;
            if (slash) set_lh(st, slash + 1, &c2);
            else if (i + 1 < n && tok[i + 1][0] == '/') set_lh(st, tok[i + 1] + 1, &c2), i++;
            /* o resto é a família */
            sbuf_t fam = {0};
            for (int k = i + 1; k < n; k++) { sb_puts(&fam, tok[k]); sb_putc(&fam, ','); }
            st->mono = fam.p ? family_mono(fam.p) : false;
            st->ahem = fam.p ? family_ahem(fam.p) : false;
            sb_free(&fam);
            break;
        }
    }
}

/* ============================================================ folha do agente de usuário */
static const char ua_css[] =
    "html,address,blockquote,body,dd,div,dl,dt,fieldset,form,frame,frameset,h1,h2,h3,h4,h5,h6,noframes,ol,p,ul,center,"
    "dir,hr,menu,pre,article,aside,footer,header,main,nav,section,figure,figcaption,details,summary,hgroup,legend,"
    "listing,xmp,plaintext,dialog,search,optgroup{display:block}"
    "li{display:list-item}"
    
    "iframe{border:2px inset #767676}"
    "head,script,style,title,meta,link,base,template,noembed,noframes,math,object,embed,video,audio,"
    "param,source,track,datalist,area,map,frameset,frame,option,col,colgroup,[hidden],input[type=hidden]{display:none}"
    "table{display:table;border-spacing:2px;border-collapse:separate;text-align:start}"
    "tr{display:table-row;vertical-align:inherit}thead,tbody,tfoot{display:table-row-group;vertical-align:middle}"
    "td,th{display:table-cell;padding:1px;vertical-align:inherit}th{font-weight:bold;text-align:center}"
    "caption{display:table-caption;text-align:center}"
    "body{margin:8px;line-height:normal}"
    "h1{font-size:2em;margin:.67em 0;font-weight:bold}h2{font-size:1.5em;margin:.83em 0;font-weight:bold}"
    "h3{font-size:1.17em;margin:1em 0;font-weight:bold}h4{margin:1.33em 0;font-weight:bold}"
    "h5{font-size:.83em;margin:1.67em 0;font-weight:bold}h6{font-size:.67em;margin:2.33em 0;font-weight:bold}"
    "p,dl,ul,ol,menu,dir{margin:1em 0}blockquote,figure{margin:1em 40px}"
    "ul,ol,menu,dir{padding-left:40px}ul,menu,dir{list-style-type:disc}ol{list-style-type:decimal}"
    "ul ul,ol ul,menu ul{list-style-type:circle}ul ul ul,ol ul ul,ol ol ul,ul ol ul{list-style-type:square}"
    "ul ul,ul ol,ol ul,ol ol,ul menu,ol menu{margin-top:0;margin-bottom:0}"
    "dd{margin-left:40px}"
    "b,strong{font-weight:bold}i,em,cite,var,dfn,address{font-style:italic}"
    "pre,code,kbd,samp,tt,xmp,listing,plaintext{font-family:monospace}pre,xmp,listing,plaintext{white-space:pre;margin:1em 0}"
    "code,kbd,samp,tt{font-size:.9em}pre{font-size:.9em}"
    "big{font-size:larger}small,sub,sup{font-size:smaller}sub{vertical-align:sub}sup{vertical-align:super}"
    "u,ins{text-decoration:underline}s,strike,del{text-decoration:line-through}"
    "a:link{color:#0a64d6;text-decoration:underline}"
    "center{text-align:-webkit-center}"
    "hr{border:1px solid #cfcfcf;margin:.5em auto;height:0}"
    "mark{background:#ffef7a;color:black}"
    "button,input,select,textarea{display:inline-block}"
    "nobr{white-space:nowrap}"
    "fieldset{margin:0 2px;padding:.35em .75em .625em;border:2px groove #c0c0c0}legend{padding:0 2px}"
    "summary{display:block;font-weight:bold}"
    "slot{display:contents}"
    "abbr[title]{text-decoration:none}"
    "img{vertical-align:baseline}"
    /* HTML 15.3.13: popovers ficam na camada de cima, centrados, e somem enquanto fechados */
    "[popover]{position:fixed;inset:0;width:fit-content;height:fit-content;margin:auto;border:solid;padding:.25em;"
    "overflow:auto;color:black;background-color:white;z-index:2147483647}"
    "[popover]:not(:popover-open):not(dialog[open]){display:none}"
    /* HTML 15.3.1: o anel de foco dos elementos focados pelo teclado ou por focus() */
    ":focus-visible{outline:auto 1px}";

static sheet_t *ua_sheet;
sheet_t *css_ua_sheet(void) {
    if (!ua_sheet) ua_sheet = css_parse(ua_css, (int)sizeof ua_css - 1, 1000, NULL);
    return ua_sheet;
}

/* ============================================================ cálculo do estilo */
static const float font_sizes[8] = {0, 10, 13, 16, 18, 24, 32, 48};

typedef struct {
    sheet_t *ua, *author;
    arena_t *a;
    lctx_t c;
    rule_t **match;
    int maxmatch;
    u32 link_color;
    bool has_link_color;
    arena_t scratch;       /* declarações de style="" e variáveis (descartadas ao fim) */
    struct cvar *vars;     /* variáveis CSS do nó que está sendo estilizado */
    u16 *bloom;            /* filtro de Bloom dos ancestrais (BLOOM_N contadores) */
    /* contadores CSS: pilha de instâncias; cada uma vale até o fim do elemento dono (o pai de quem a criou) */
    struct { const char *name; int val; node_t *owner; } cnt[256];
    int ncnt;
    const char *cnt_pending[3];   /* counter-reset/increment/set do último style_node */
    /* Shadow DOM: host é o hospedeiro da árvore sendo estilizada (NULL no documento); outer/outer_host, a folha e o
       hospedeiro de fora (para os nós atribuídos aos <slot>); pre, a folha da sombra para :host ou ::slotted no
       próximo style_node (pre_mode 1 ou 2), com pre_host como hospedeiro */
    node_t *host, *outer_host, *pre_host;
    sheet_t *outer, *pre;
    u8 pre_mode;
} sctx_t;

/* ------------------------------------------------------------ propriedades personalizadas (var())
 * Cada nó vê a lista do pai mais as que ele declara, na ordem da cascata (a mais recente esconde as outras).
 * O valor de uma variável é resolvido no nó que a declara, como manda a especificação. */
typedef struct cvar { const char *name, *val, *raw; struct cvar *next; node_t *own; } cvar_t;

/* propriedade registrada com @property (NULL se não é); procura em todas as folhas do documento, a última vence */
static sheet_t *g_preg_sheet;
static const struct preg *preg_find(const char *name, int nl) {
    sheet_t *sh = g_preg_sheet;
    if (!sh) return NULL;
    for (int i = sh->npreg - 1; i >= 0; i--)
        if (!strncmp(sh->preg[i].name, name, (usize)nl) && !sh->preg[i].name[nl]) return &sh->preg[i];
    return NULL;
}
static node_t *g_cvar_node;   /* nó cujas variáveis estão sendo lidas (para as registradas que não herdam) */
static const char *reg_value(const struct preg *pr, const char *v, lctx_t *c, arena_t *a);

static const char *cvar_get(cvar_t *v, const char *name, int nl) {
    const struct preg *pr = g_preg_sheet && g_preg_sheet->npreg ? preg_find(name, nl) : NULL;
    for (; v; v = v->next)
        if (v->name[2] == name[2] && !strncmp(v->name, name, (usize)nl) && !v->name[nl]) {
            /* registrada sem herança: o valor de um ancestral não chega aqui (vale o inicial) */
            if (pr && !pr->inherits && g_cvar_node && v->own != g_cvar_node) break;
            /* registrada inválida no cálculo: herda (se herda) ou vale o inicial */
            if (pr && pr->syntax && !v->val) { if (pr->inherits) continue; break; }
            return v->val;
        }
    return pr ? pr->init : NULL;
}

/* tipa as registradas declaradas neste nó (entre vl e pv) pela sintaxe, com o font-size fs para em */
static void reg_type_list(sctx_t *S, cvar_t *vl, cvar_t *pv, float fs, bool only_rel) {
    if (!g_preg_sheet || !g_preg_sheet->npreg) return;
    float sfs = S->c.fs;
    S->c.fs = fs;
    for (cvar_t *c = vl; c && c != pv; c = c->next) {
        const struct preg *pr = preg_find(c->name, (int)strlen(c->name));
        if (!pr || !pr->syntax) continue;
        if (!c->raw) { if (only_rel) continue; c->raw = c->val ? c->val : ""; }
        if (only_rel && !strstr(c->raw, "em") && !strstr(c->raw, "ex") && !strstr(c->raw, "ch")) continue;
        c->val = *c->raw ? reg_value(pr, c->raw, &S->c, &S->scratch) : NULL;
    }
    S->c.fs = sfs;
}

/* troca var(--x[, reserva]) pelo valor; NULL = inválido no momento do cálculo (variável ausente sem reserva, ciclo) */
static const char *var_subst(sctx_t *S, cvar_t *vars, const char *v, int depth) {
    if (!v || !strstr(v, "var(")) return v;
    if (depth > 12) return NULL;
    sbuf_t b = {0};
    const char *p = v;
    while (*p) {
        const char *q = strstr(p, "var(");
        if (!q) { sb_puts(&b, p); break; }
        sb_putn(&b, p, (int)(q - p));
        const char *a = q + 4;
        while (isspace(*a)) a++;
        const char *ne = a;
        while (*ne && *ne != ',' && *ne != ')' && !isspace(*ne)) ne++;
        int lvl = 1;
        const char *c = a, *comma = NULL;
        for (; *c; c++) {
            if (*c == '(') lvl++;
            else if (*c == ')' && --lvl == 0) break;
            else if (*c == ',' && lvl == 1 && !comma) comma = c;
        }
        const char *r = NULL;
        if (ne - a > 2 && a[0] == '-' && a[1] == '-') {
            const char *found = cvar_get(vars, a, (int)(ne - a));
            if (found) r = var_subst(S, vars, found, depth + 1);
        }
        if (!r && comma) {
            const char *fs = comma + 1;
            while (isspace(*fs)) fs++;
            const char *fe = c;
            while (fe > fs && isspace(fe[-1])) fe--;
            r = var_subst(S, vars, arena_strndup(&S->scratch, fs, (int)(fe - fs)), depth + 1);
        }
        if (!r) { sb_free(&b); return NULL; }
        sb_puts(&b, r);
        p = *c ? c + 1 : c;
    }
    char *out = arena_strndup(&S->scratch, b.p ? b.p : "", b.len);
    sb_free(&b);
    return out;
}

/* valor de "unset": herdadas recebem "inherit"; as outras, o valor inicial (na sintaxe que apply_decl já entende) */
static const char *unset_value(int prop) {
    switch (prop) {
    case P_COLOR: case P_FONT: case P_FONT_SIZE: case P_FONT_WEIGHT: case P_FONT_STYLE: case P_FONT_FAMILY:
    case P_TEXT_ALIGN: case P_TEXT_TRANSFORM: case P_TEXT_INDENT: case P_WHITE_SPACE: case P_LINE_HEIGHT: case P_DIRECTION:
    case P_LIST_STYLE: case P_LIST_STYLE_TYPE: case P_VISIBILITY: case P_BORDER_SPACING: case P_BORDER_COLLAPSE:
        return "inherit";
    case P_DISPLAY: return "inline";
    case P_BACKGROUND: case P_BACKGROUND_COLOR: return "transparent";
    case P_BACKGROUND_IMAGE: case P_BOX_SHADOW: case P_FLOAT: case P_TEXT_DECORATION: case P_TEXT_DECORATION_LINE: return "none";
    case P_BORDER: case P_BORDER_TOP: case P_BORDER_RIGHT: case P_BORDER_BOTTOM: case P_BORDER_LEFT:
    case P_BORDER_STYLE: case P_BORDER_TOP_STYLE: case P_BORDER_RIGHT_STYLE: case P_BORDER_BOTTOM_STYLE: case P_BORDER_LEFT_STYLE:
        return "none";
    case P_BORDER_COLOR: case P_BORDER_TOP_COLOR: case P_BORDER_RIGHT_COLOR: case P_BORDER_BOTTOM_COLOR: case P_BORDER_LEFT_COLOR:
        return "currentcolor";
    case P_BORDER_WIDTH: case P_BORDER_TOP_WIDTH: case P_BORDER_RIGHT_WIDTH: case P_BORDER_BOTTOM_WIDTH: case P_BORDER_LEFT_WIDTH:
        return "medium";
    case P_WIDTH: case P_HEIGHT: case P_LEFT: case P_TOP: return "auto";
    case P_MAX_WIDTH: case P_MAX_HEIGHT: return "none";
    case P_VERTICAL_ALIGN: return "baseline";
    case P_POSITION: return "static";
    case P_OVERFLOW: case P_OVERFLOW_X: case P_OVERFLOW_Y: return "visible";
    case P_TRANSFORM: case P_TRANSLATE: case P_BACKDROP_FILTER: return "none";
    case P_OPACITY: return "1";
    case P_FLEX_DIRECTION: return "row";
    case P_BOX_SIZING: return "content-box";
    case P_CLIP: case P_CONTENT_VIS: return "auto";
    default: return "0";   /* margens, paddings, min-*, raio, espaçamentos */
    }
}

/* valor a aplicar: var() resolvido; inválido no cálculo vira unset (não volta para a declaração anterior) */
static const char *decl_value(sctx_t *S, int prop, const char *v) {
    const char *r = var_subst(S, S->vars, v, 0);
    if (!r) return unset_value(prop);
    if (!strcasecmp(r, "unset") || !strcasecmp(r, "revert") || !strcasecmp(r, "revert-layer")) return unset_value(prop);
    if (!strcasecmp(r, "initial")) { const char *u = unset_value(prop); return strcmp(u, "inherit") ? u : r; }
    return r;
}

static cvar_t *cvar_push(sctx_t *S, cvar_t *list, decl_t *d, int nd, bool important) {
    for (int k = 0; k < nd; k++) {
        if (d[k].prop != P_CUSTOM || d[k].important != important) continue;
        cvar_t *c = arena_alloc(&S->scratch, sizeof(cvar_t));
        if (!c) break;
        c->name = d[k].cname;
        c->val = d[k].val;
        c->raw = NULL;
        c->own = g_cvar_node;
        c->next = list;
        list = c;
    }
    return list;
}

static bool attr_len(const char *v, len_t *out, float zoom) {
    if (!v || !*v) return false;
    const char *p = v;
    bool ok;
    float x = parse_num(&p, &ok);
    if (!ok || x < 0) return false;
    if (*p == '%') { out->u = U_PCT; out->v = x; }
    else { out->u = U_PX; out->v = x * zoom; }
    return true;
}

static void set_align_attr(style_t *st, const char *v, extra_t *x) {
    if (!v) return;
    if (!strcasecmp(v, "center") || !strcasecmp(v, "middle")) { st->align = TA_CENTER; st->center_block = 1; }
    else if (!strcasecmp(v, "right")) st->align = TA_RIGHT;
    else if (!strcasecmp(v, "left")) st->align = TA_LEFT;
    else if (!strcasecmp(v, "justify")) st->align = TA_JUSTIFY;
    (void)x;
}

static node_t *ancestor_table(node_t *n) {
    for (node_t *p = n->parent; p && p->type == N_ELEM; p = p->parent) if (p->tag == T_TABLE) return p;
    return NULL;
}

/* atributos de apresentação (abaixo das regras do autor) */
static void presentational(sctx_t *S, node_t *n, style_t *st, const style_t *ps, bool font_pass, extra_t *x) {
    float z = S->c.zoom;
    const char *v;
    u32 col;
    if (font_pass) {
        if (n->tag == T_FONT && (v = node_attr(n, "size"))) {
            int k = atoi(v);
            if (v[0] == '+' || v[0] == '-') k = 3 + k;
            k = CLAMP(k, 1, 7);
            st->size = font_sizes[k] * z;
        }
        return;
    }
    if (node_attr(n, "dir")) st->rtl = node_rtl(n);   /* atributo dir (auto pelo texto); o css do autor vence */
    switch (n->tag) {
    case T_BODY:
        if ((v = node_attr(n, "bgcolor")) && css_color(v, &col)) st->bg = col;
        if ((v = node_attr(n, "text")) && css_color(v, &col)) st->color = col;
        if ((v = node_attr(n, "link")) && css_color(v, &col)) { S->link_color = col; S->has_link_color = true; }
        if ((v = node_attr(n, "marginwidth")) || (v = node_attr(n, "leftmargin"))) { len_t l; if (attr_len(v, &l, z)) st->margin[1] = st->margin[3] = l; }
        if ((v = node_attr(n, "marginheight")) || (v = node_attr(n, "topmargin"))) { len_t l; if (attr_len(v, &l, z)) st->margin[0] = st->margin[2] = l; }
        break;
    case T_A:
        if (S->has_link_color && node_attr(n, "href")) st->color = S->link_color;
        break;
    case T_FONT:
        if ((v = node_attr(n, "color")) && css_color(v, &col)) st->color = col;
        if ((v = node_attr(n, "face"))) st->mono = family_mono(v);
        break;
    case T_TABLE: {
        if ((v = node_attr(n, "bgcolor")) && css_color(v, &col)) st->bg = col;
        len_t l;
        if (attr_len(node_attr(n, "width"), &l, z)) st->width = l;
        if (attr_len(node_attr(n, "height"), &l, z)) st->height = l;
        st->cellpad = -1;
        st->border_attr = 0;
        if ((v = node_attr(n, "cellspacing"))) st->spacing = st->spacing_v = (float)atoi(v) * z;
        if ((v = node_attr(n, "cellpadding"))) st->cellpad = (float)atoi(v) * z;
        if ((v = node_attr(n, "border"))) {
            int b = *v ? atoi(v) : 1;
            if (b > 0) {
                for (int i = 0; i < 4; i++) { st->bw[i] = (float)b * z; st->bc[i] = RGB(128, 128, 128); }
                st->border_attr = 1;
            }
        }
        if ((v = node_attr(n, "align")) && !strcasecmp(v, "center")) { st->margin[1].u = st->margin[3].u = U_AUTO; }
        else if (v && !strcasecmp(v, "left")) x->flt = 1;
        else if (v && !strcasecmp(v, "right")) x->flt = 2;
        break;
    }
    case T_TR: case T_TBODY: case T_THEAD: case T_TFOOT:
        if ((v = node_attr(n, "bgcolor")) && css_color(v, &col)) st->bg = col;
        set_align_attr(st, node_attr(n, "align"), x);
        if ((v = node_attr(n, "valign"))) st->valign = !strcasecmp(v, "top") ? VA_TOP : !strcasecmp(v, "bottom") ? VA_BOTTOM : VA_MIDDLE;
        break;
    case T_TD: case T_TH: {
        if ((v = node_attr(n, "bgcolor")) && css_color(v, &col)) st->bg = col;
        len_t l;
        if (attr_len(node_attr(n, "width"), &l, z)) st->width = l;
        if (attr_len(node_attr(n, "height"), &l, z)) st->height = l;
        set_align_attr(st, node_attr(n, "align"), x);
        if ((v = node_attr(n, "valign"))) st->valign = !strcasecmp(v, "top") ? VA_TOP : !strcasecmp(v, "bottom") ? VA_BOTTOM : VA_MIDDLE;
        if (node_attr(n, "nowrap")) st->ws = WS_NOWRAP;
        node_t *t = ancestor_table(n);
        if (t && t->st) {
            if (t->st->cellpad >= 0) for (int i = 0; i < 4; i++) st->pad[i] = (len_t){t->st->cellpad, U_PX};
            if (t->st->border_attr) for (int i = 0; i < 4; i++) { st->bw[i] = 1 * z; st->bc[i] = RGB(160, 160, 160); }
        }
        break;
    }
    case T_IMG: case T_INPUT: case T_IFRAME: case T_CANVAS: case T_EMBED: case T_OBJECT: case T_VIDEO: {
        len_t l;
        if (attr_len(node_attr(n, "width"), &l, z)) st->width = l;
        if (attr_len(node_attr(n, "height"), &l, z)) st->height = l;
        if (n->tag == T_IMG) {
            if ((v = node_attr(n, "border"))) { float b = (float)atoi(v) * z; for (int i = 0; i < 4; i++) { st->bw[i] = b; st->bc[i] = BC_CURRENT; } }
            if ((v = node_attr(n, "hspace"))) { float h = (float)atoi(v) * z; st->margin[1] = st->margin[3] = (len_t){h, U_PX}; }
            if ((v = node_attr(n, "vspace"))) { float h = (float)atoi(v) * z; st->margin[0] = st->margin[2] = (len_t){h, U_PX}; }
            if ((v = node_attr(n, "align"))) {
                if (!strcasecmp(v, "left")) x->flt = 1;
                else if (!strcasecmp(v, "right")) x->flt = 2;
                else if (!strcasecmp(v, "middle") || !strcasecmp(v, "absmiddle") || !strcasecmp(v, "center")) st->valign = VA_MIDDLE;
                else if (!strcasecmp(v, "top") || !strcasecmp(v, "texttop")) st->valign = VA_TOP;
            }
        }
        break;
    }
    case T_HR: {
        len_t l;
        if (attr_len(node_attr(n, "width"), &l, z)) st->width = l;
        if ((v = node_attr(n, "size"))) { float h = (float)atoi(v) * z; st->height = (len_t){MAX(0, h - 2), U_PX}; }
        if ((v = node_attr(n, "color")) && css_color(v, &col)) { for (int i = 0; i < 4; i++) st->bc[i] = col; st->bg = col; }
        if ((v = node_attr(n, "align"))) {
            if (!strcasecmp(v, "left")) st->margin[3] = (len_t){0, U_PX};
            else if (!strcasecmp(v, "right")) st->margin[1] = (len_t){0, U_PX};
        }
        break;
    }
    case T_P: case T_DIV: case T_H1: case T_H2: case T_H3: case T_H4: case T_H5: case T_H6: case T_CAPTION: case T_LEGEND:
        set_align_attr(st, node_attr(n, "align"), x);
        break;
    case T_UL: case T_OL: case T_LI:
        if ((v = node_attr(n, "type"))) {
            int ls = -1;
            if (!strcmp(v, "1")) ls = LS_DECIMAL;
            else if (!strcmp(v, "a")) ls = LS_LALPHA;
            else if (!strcmp(v, "A")) ls = LS_UALPHA;
            else if (!strcmp(v, "i")) ls = LS_LROMAN;
            else if (!strcmp(v, "I")) ls = LS_UROMAN;
            else ls = list_of(v);
            if (ls >= 0) st->list = (u8)ls;
        }
        break;
    case T_PRE: case T_LISTING: case T_XMP:
        break;
    case T_SELECT: case T_TEXTAREA: case T_BUTTON:
        break;
    }
}

static void reset_noninherited(style_t *st) {
    st->display = D_INLINE;
    st->has_tr = 0;
    st->bdf_n = 0;
    st->contents = 0;
    st->bg = 0;
    st->grad_top = st->grad_bot = 0;
    for (int i = 0; i < 4; i++) {
        st->margin[i] = (len_t){0, U_PX};
        st->pad[i] = (len_t){0, U_PX};
        st->bw[i] = 0;
        st->bc[i] = BC_CURRENT;
    }
    st->width = st->height = (len_t){0, U_AUTO};
    st->min_w = st->min_h = (len_t){0, U_PX};
    st->max_h = (len_t){0, U_AUTO};
    st->max_w = (len_t){0, U_NONE};
    st->radius = 0;
    st->shadow = 0;
    st->valign = VA_BASELINE;
    st->indent = (len_t){0, U_PX};
    st->flexrow = 0;
    st->border_box = 0;
    st->flex = st->flex_col = st->flex_rev = st->flex_wrap = 0;
    st->justify = FJ_START;
    st->align_items = FA_STRETCH;
    st->align_self = FA_AUTO;
    st->align_content = FA_STRETCH;
    st->grow = 0;
    st->shrink = 1;
    st->basis = (len_t){0, U_AUTO};
    st->gap_row = st->gap_col = 0;
    st->order = 0;
    st->position = 0;
    for (int i = 0; i < 4; i++) st->inset[i] = (len_t){0, U_AUTO};
    st->flt = st->clear = st->bfc = 0;
    layer_reset(&st->bgi);
    layer_reset(&st->mask);
    st->grid = st->gflow_col = st->justify_items = st->justify_self = 0;
    st->gcols = st->grows = (gtmpl_t){0};
    st->gauto_row = st->gauto_col = (gtrack_t){{0, U_AUTO}, {0, U_AUTO}};
    st->gareas = NULL;
    st->gar_r = st->gar_c = 0;
    st->gcol = st->grw = (gline_t){0};
}

static void apply_phase(sctx_t *S, node_t *n, style_t *st, const style_t *ps, rule_t **m, int nm, bool important, bool font_pass, extra_t *x) {
    for (int i = 0; i < nm; i++) {
        rule_t *r = m[i];
        for (int k = 0; k < r->ndecls; k++) {
            decl_t *d = &r->decls[k];
            if (d->important != important || d->prop >= P_CUSTOM) continue;
            bool is_font = d->prop == P_FONT || d->prop == P_FONT_SIZE;
            if (is_font != font_pass) continue;
            const char *v = decl_value(S, d->prop, d->val);
            if (font_pass) apply_font(st, ps, d->prop, v, &S->c);
            else apply_decl(st, ps, d->prop, v, &S->c, x);
        }
    }
}

static void apply_inline(sctx_t *S, decl_t *d, int nd, style_t *st, const style_t *ps, bool important, bool font_pass, extra_t *x) {
    for (int k = 0; k < nd; k++) {
        if (d[k].important != important || d[k].prop >= P_CUSTOM) continue;
        bool is_font = d[k].prop == P_FONT || d[k].prop == P_FONT_SIZE;
        if (is_font != font_pass) continue;
        const char *v = decl_value(S, d[k].prop, d[k].val);
        if (font_pass) apply_font(st, ps, d[k].prop, v, &S->c);
        else apply_decl(st, ps, d[k].prop, v, &S->c, x);
    }
}

static bool is_blockish(int d) { return d != D_INLINE && d != D_INLINE_BLOCK && d != D_INLINE_TABLE && d != D_NONE; }

static cvar_t *cvar_rules(sctx_t *S, cvar_t *list, rule_t **m, int nm, bool important) {
    for (int i = 0; i < nm; i++) list = cvar_push(S, list, m[i]->decls, m[i]->ndecls, important);
    return list;
}

static void style_node(sctx_t *S, node_t *n, const style_t *ps, cvar_t *pv) {
    /* reaproveita o estilo já alocado (reestilizações frequentes vindas do JavaScript) */
    style_t *st = n->st ? n->st : arena_alloc(S->a, sizeof(style_t));
    *st = *ps;
    reset_noninherited(st);
    st->cellpad = ps->cellpad;
    st->border_attr = ps->border_attr;
    n->st = st;
    extra_t x = {0};
    /* regras */
    rule_t **mu = S->match;
    g_host = NULL;
    int nu = collect(S->ua, n, mu, S->maxmatch / 4, S->bloom, 0);
    /* folha da sombra para o hospedeiro (:host) ou o nó atribuído (::slotted): vem antes da folha de fora (CSS
       Scoping 1, 3.2: nas declarações normais o contexto de fora vence; nas !important, o de dentro) */
    rule_t **mp = S->match + nu;
    int np = 0;
    if (S->pre) {
        g_host = S->pre_host;
        int k = collect(S->pre, n, mp, S->maxmatch / 4, S->bloom, 0);
        for (int i = 0; i < k; i++) {
            spart_t *lp = &mp[i]->parts[mp[i]->nparts - 1];
            if (S->pre_mode == 1 ? (lp->pseudo & PS_HOST) != 0 : lp->slotted != NULL) mp[np++] = mp[i];
        }
    }
    rule_t **ma = mp + np;
    g_host = S->host;
    int na = collect(S->author, n, ma, S->maxmatch - nu - np, S->bloom, 0);
    g_host = NULL;
    decl_t *sd = NULL;
    int nsd = 0;
    const char *sattr = node_attr(n, "style");
    if (sattr && *sattr) nsd = parse_decls(&S->scratch, sattr, sattr + strlen(sattr), &sd);
    /* variáveis deste nó, na ordem da cascata; depois cada uma é resolvida aqui */
    g_cvar_node = n;
    cvar_t *vl = pv;
    vl = cvar_rules(S, vl, mu, nu, false);
    vl = cvar_rules(S, vl, mp, np, false);
    vl = cvar_rules(S, vl, ma, na, false);
    vl = cvar_push(S, vl, sd, nsd, false);
    vl = cvar_rules(S, vl, ma, na, true);
    vl = cvar_rules(S, vl, mp, np, true);
    vl = cvar_push(S, vl, sd, nsd, true);
    for (cvar_t *c = vl; c != pv; c = c->next)
        if (c->val && strstr(c->val, "var(")) c->val = var_subst(S, vl, c->val, 1);
    reg_type_list(S, vl, pv, ps->size, false);
    S->vars = vl;
    for (int pass = 1; pass >= 0; pass--) {
        if (pass == 0 && st->size != ps->size) reg_type_list(S, vl, pv, st->size, true);
        bool fp = pass == 1;
        S->c.fs = fp ? ps->size : st->size;
        apply_phase(S, n, st, ps, mu, nu, false, fp, &x);
        presentational(S, n, st, ps, fp, &x);
        apply_phase(S, n, st, ps, mp, np, false, fp, &x);
        apply_phase(S, n, st, ps, ma, na, false, fp, &x);
        apply_inline(S, sd, nsd, st, ps, false, fp, &x);
        apply_phase(S, n, st, ps, ma, na, true, fp, &x);
        apply_phase(S, n, st, ps, mp, np, true, fp, &x);
        apply_inline(S, sd, nsd, st, ps, true, fp, &x);
        if (fp && n->tag == T_HTML) S->c.rootfs = st->size;
    }
    for (int i = 0; i < 3; i++) S->cnt_pending[i] = x.cnt[i];
    /* pós-processamento */
    for (int i = 0; i < 4; i++) if (st->bc[i] == BC_CURRENT) st->bc[i] = st->color;
    if (n->tag == T_HTML) st->display = D_BLOCK;
    if ((x.position >= 2 && ((x.has_left && x.left < -400) || (x.has_top && x.top < -400))) || x.opacity0) st->display = D_NONE;
    st->clip_overflow = x.overflow_any;
    if (x.overflow_hidden && st->width.u == U_PX && st->height.u == U_PX && st->width.v <= 2 && st->height.v <= 2) st->display = D_NONE;
    if (x.position == 3 && st->display != D_NONE) {
        /* barras fixas (cookies, avisos) ficam no fluxo normal */
    }
    /* float: sai do fluxo como bloco (CSS 2.1, 9.7); não vale em absolute/fixed nem em item de flex */
    if (x.flt && st->display != D_NONE && !(x.position >= 2 && x.position <= 3) && !ps->flex && !ps->grid) {
        st->flt = x.flt;
        if (st->display == D_INLINE || st->display == D_INLINE_BLOCK) st->display = D_BLOCK;
        else if (st->display == D_INLINE_TABLE) st->display = D_TABLE;
    }
    /* absolute e fixed saem do fluxo como blocos (o float deixa de valer) */
    st->position = st->display == D_NONE ? 0 : (u8)(x.position == 0 && x.sticky ? 4 : x.position);
    if (st->position >= 2 && st->position <= 3) {
        if (st->display == D_INLINE || st->display == D_INLINE_BLOCK || st->display == D_LIST_ITEM) st->display = D_BLOCK;
        else if (st->display == D_INLINE_TABLE) st->display = D_TABLE;
    }
    /* itens de um container flex são sempre de bloco (blockification); float não vale dentro dele */
    if ((ps->flex || ps->grid) && st->display != D_NONE) {
        if (st->display == D_INLINE || st->display == D_INLINE_BLOCK) st->display = D_BLOCK;
        else if (st->display == D_INLINE_TABLE) st->display = D_TABLE;
    }
    st->flex = x.flex && st->display != D_NONE && st->display != D_TABLE && st->display != D_INLINE_TABLE;
    st->grid = x.grid && st->display != D_NONE && st->display != D_TABLE && st->display != D_INLINE_TABLE;
    /* display: contents não gera caixa: os filhos são itens do container do pai (blockificação incluída) */
    if (st->contents && st->display != D_NONE) { st->flex = ps->flex; st->grid = ps->grid; }
    if (n->tag == T_TD || n->tag == T_TH) st->collapse = ps->collapse;
}

/* ------------------------------------------------------------ contadores (CSS 2.1, 12.4) */
static int cnt_find(sctx_t *S, const char *name, int nl) {
    for (int i = S->ncnt - 1; i >= 0; i--) if ((int)strlen(S->cnt[i].name) == nl && !strncmp(S->cnt[i].name, name, (usize)nl)) return i;
    return -1;
}

static int cnt_new(sctx_t *S, const char *name, int nl, int val, node_t *owner) {
    if (S->ncnt >= 256) return -1;
    S->cnt[S->ncnt].name = arena_strndup(S->a, name, nl);
    S->cnt[S->ncnt].val = val;
    S->cnt[S->ncnt].owner = owner;
    return S->ncnt++;
}

/* "nome [n] nome [n]..." de counter-reset (op 0), counter-increment (1) ou counter-set (2);
 * owner é o elemento cujo fim encerra uma instância nova (o pai de quem a cria) */
static void cnt_apply(sctx_t *S, node_t *owner, const char *v, int op) {
    if (!v) return;
    while (isspace(*v)) v++;
    if (!*v || !strcasecmp(v, "none")) return;
    const char *p = v;
    while (*p) {
        while (isspace(*p)) p++;
        if (!*p) break;
        const char *ns = p;
        while (*p && !isspace(*p)) p++;
        int nl = (int)(p - ns);
        while (isspace(*p)) p++;
        int val = op == 1 ? 1 : 0;
        if (*p == '-' || *p == '+' || isdigit(*p)) { val = atoi(*p == '+' ? p + 1 : p); while (*p && !isspace(*p)) p++; }
        if (op == 0) { cnt_new(S, ns, nl, val, owner); continue; }
        int i = cnt_find(S, ns, nl);
        if (i < 0) i = cnt_new(S, ns, nl, 0, owner);
        if (i < 0) continue;
        if (op == 1) S->cnt[i].val += val; else S->cnt[i].val = val;
    }
}

/* fim de um elemento: somem as instâncias que ele limitava */
static void cnt_leave(sctx_t *S, node_t *n) {
    while (S->ncnt > 0 && S->cnt[S->ncnt - 1].owner == n) S->ncnt--;
}

static void cnt_alpha(sbuf_t *b, int v, char base) {
    char t[16];
    int k = 0;
    while (v > 0 && k < 15) { v--; t[k++] = (char)(base + v % 26); v /= 26; }
    while (k) sb_putn(b, &t[--k], 1);
}

static void cnt_format(sbuf_t *b, int v, const char *st, int sl) {
    char buf[48];
#define CIS(lit) (sl == (int)sizeof(lit) - 1 && !strncasecmp(st, lit, sizeof(lit) - 1))
    if ((CIS("lower-alpha") || CIS("lower-latin")) && v > 0) { cnt_alpha(b, v, 'a'); return; }
    if ((CIS("upper-alpha") || CIS("upper-latin")) && v > 0) { cnt_alpha(b, v, 'A'); return; }
    if ((CIS("lower-roman") || CIS("upper-roman")) && v > 0 && v < 4000) {
        static const int vals[] = {1000, 900, 500, 400, 100, 90, 50, 40, 10, 9, 5, 4, 1};
        static const char *syms[] = {"m", "cm", "d", "cd", "c", "xc", "l", "xl", "x", "ix", "v", "iv", "i"};
        bool up = tolower(st[0]) == 'u';
        for (int i = 0; i < 13; i++)
            while (v >= vals[i]) {
                for (const char *q = syms[i]; *q; q++) { char c = up ? (char)toupper(*q) : *q; sb_putn(b, &c, 1); }
                v -= vals[i];
            }
        return;
    }
    if (CIS("none")) return;
    if (CIS("disc")) { sb_puts(b, "\xe2\x80\xa2"); return; }
    if (CIS("circle")) { sb_puts(b, "\xe2\x97\xa6"); return; }
    if (CIS("square")) { sb_puts(b, "\xe2\x96\xaa"); return; }
    if (CIS("decimal-leading-zero") && v >= 0 && v < 10) { snprintf(buf, sizeof buf, "0%d", v); sb_puts(b, buf); return; }
#undef CIS
    snprintf(buf, sizeof buf, "%d", v);
    sb_puts(b, buf);
}

/* counter(nome[, estilo]) e counters(nome, "sep"[, estilo]); a = texto entre os parênteses */
static void cnt_text(sctx_t *S, sbuf_t *b, const char *a, int al, bool multi, node_t *owner) {
    const char *p = a, *e = a + al;
    while (p < e && isspace(*p)) p++;
    const char *ns = p;
    while (p < e && *p != ',' && !isspace(*p)) p++;
    int nl = (int)(p - ns);
    const char *sep = "", *st = "decimal";
    int sepl = 0, sl = 7;
    while (p < e && (isspace(*p) || *p == ',')) p++;
    if (multi && p < e && (*p == '"' || *p == '\'')) {
        char q = *p++;
        sep = p;
        while (p < e && *p != q) p++;
        sepl = (int)(p - sep);
        if (p < e) p++;
        while (p < e && (isspace(*p) || *p == ',')) p++;
    }
    if (p < e) { st = p; while (p < e && !isspace(*p) && *p != ',') p++; sl = (int)(p - st); }
    int i = cnt_find(S, ns, nl);
    if (i < 0) i = cnt_new(S, ns, nl, 0, owner);   /* sem instância: uma nova, com 0 */
    if (i < 0) return;
    if (!multi) { cnt_format(b, S->cnt[i].val, st, sl); return; }
    bool first = true;
    for (int k = 0; k <= i; k++) {
        if ((int)strlen(S->cnt[k].name) != nl || strncmp(S->cnt[k].name, ns, (usize)nl)) continue;
        if (!first) sb_putn(b, sep, sepl);
        first = false;
        cnt_format(b, S->cnt[k].val, st, sl);
    }
}

/* ------------------------------------------------------------ ::before e ::after */
/* texto de content: strings (com escapes \XXXX), attr(), aspas; contadores e imagens ficam vazios. NULL = none/normal */
static const char *content_text(sctx_t *S, node_t *n, const char *v) {
    if (!v) return NULL;
    while (isspace(*v)) v++;
    if (!*v || !strcasecmp(v, "none") || !strcasecmp(v, "normal")) return NULL;
    sbuf_t b = {0};
    const char *p = v;
    while (*p) {
        while (isspace(*p)) p++;
        if (!*p) break;
        if (*p == '"' || *p == '\'') {
            char q = *p++;
            while (*p && *p != q) {
                if (*p == '\\' && p[1]) {
                    p++;
                    if (is_hex(*p)) {
                        u32 cp = 0;
                        int k = 0;
                        while (k < 6 && is_hex(*p)) { cp = cp * 16 + (u32)(isdigit(*p) ? *p - '0' : (tolower(*p) - 'a' + 10)); p++; k++; }
                        if (*p == ' ') p++;
                        char u[8];
                        int ul = utf8_encode(cp ? cp : 0xFFFD, u);
                        sb_putn(&b, u, ul);
                    } else if (*p == '\n') p++;
                    else sb_putn(&b, p++, 1);
                } else sb_putn(&b, p++, 1);
            }
            if (*p) p++;
            continue;
        }
        const char *ts = p;
        int lvl = 0;
        while (*p && (lvl || !isspace(*p))) { if (*p == '(') lvl++; else if (*p == ')' && lvl) lvl--; p++; }
        int tl = (int)(p - ts);
        if (tl > 5 && !strncasecmp(ts, "attr(", 5)) {
            char an[64];
            int k = 0;
            for (const char *q = ts + 5; q < p && *q != ')' && k < 63; q++) if (!isspace(*q)) an[k++] = (char)tolower(*q);
            an[k] = 0;
            const char *av = node_attr(n, an);
            if (av) sb_puts(&b, av);
        } else if (tl > 8 && !strncasecmp(ts, "counter(", 8)) cnt_text(S, &b, ts + 8, tl - 9, false, n);
        else if (tl > 9 && !strncasecmp(ts, "counters(", 9)) cnt_text(S, &b, ts + 9, tl - 10, true, n);
        else if (tl == 10 && !strncasecmp(ts, "open-quote", 10)) sb_puts(&b, "\xe2\x80\x9c");
        else if (tl == 11 && !strncasecmp(ts, "close-quote", 11)) sb_puts(&b, "\xe2\x80\x9d");
        /* url(), no-open-quote...: sem texto */
    }
    char *out = arena_strndup(S->a, b.p ? b.p : "", b.len);
    sb_free(&b);
    return out;
}

/* estilo e nó sintético de um pseudo-elemento (pel 1 = before, 2 = after) de n, já estilizado */
static node_t *style_pseudo(sctx_t *S, node_t *n, int pel, node_t *old) {
    rule_t **mu = S->match;
    int nu = collect(S->ua, n, mu, S->maxmatch / 2, S->bloom, pel);
    rule_t **ma = S->match + nu;
    int na = collect(S->author, n, ma, S->maxmatch - nu, S->bloom, pel);
    if (!nu && !na) return NULL;
    /* content: o último na cascata (normais, depois !important) */
    const char *cv = NULL;
    for (int imp = 0; imp < 2; imp++)
        for (int part = 0; part < 2; part++) {
            rule_t **m = part ? ma : mu;
            int nm = part ? na : nu;
            for (int i = 0; i < nm; i++)
                for (int k = 0; k < m[i]->ndecls; k++)
                    if (m[i]->decls[k].prop == P_CONTENT && m[i]->decls[k].important == imp) cv = m[i]->decls[k].val;
        }
    if (cv && strstr(cv, "var(")) cv = var_subst(S, S->vars, cv, 1);
    if (cv) {
        const char *cp[3] = {0};
        for (int imp = 0; imp < 2; imp++)
            for (int part = 0; part < 2; part++) {
                rule_t **m = part ? ma : mu;
                int nm = part ? na : nu;
                for (int i = 0; i < nm; i++)
                    for (int k = 0; k < m[i]->ndecls; k++) {
                        int pr = m[i]->decls[k].prop;
                        if (pr >= P_COUNTER_RESET && pr <= P_COUNTER_SET && m[i]->decls[k].important == imp) cp[pr - P_COUNTER_RESET] = m[i]->decls[k].val;
                    }
            }
        for (int k = 0; k < 3; k++) cnt_apply(S, n, cp[k], k);
    }
    const char *txt = content_text(S, n, cv);
    if (!txt) return NULL;
    const style_t *ps = n->st;
    /* reaproveita o nó e o estilo da estilização anterior (o JavaScript reestiliza sem soltar a arena) */
    style_t *st = old && old->st ? old->st : arena_alloc(S->a, sizeof(style_t));
    node_t *pn = old ? old : arena_alloc(S->a, sizeof(node_t));
    if (!st || !pn) return NULL;
    node_t *oldt = old ? old->first : NULL;
    memset(pn, 0, sizeof *pn);
    *st = *ps;
    reset_noninherited(st);
    st->cellpad = ps->cellpad;
    st->border_attr = ps->border_attr;
    extra_t x = {0};
    node_t *svn = g_cvar_node;
    g_cvar_node = pn;
    cvar_t *vl = S->vars, *pv = vl;
    vl = cvar_rules(S, vl, mu, nu, false);
    vl = cvar_rules(S, vl, ma, na, false);
    vl = cvar_rules(S, vl, ma, na, true);
    for (cvar_t *c = vl; c != pv; c = c->next)
        if (c->val && strstr(c->val, "var(")) c->val = var_subst(S, vl, c->val, 1);
    reg_type_list(S, vl, pv, ps->size, false);
    cvar_t *saved = S->vars;
    S->vars = vl;
    for (int pass = 1; pass >= 0; pass--) {
        bool fp = pass == 1;
        S->c.fs = fp ? ps->size : st->size;
        apply_phase(S, pn, st, ps, mu, nu, false, fp, &x);
        apply_phase(S, pn, st, ps, ma, na, false, fp, &x);
        apply_phase(S, pn, st, ps, ma, na, true, fp, &x);
    }
    S->vars = saved;
    g_cvar_node = svn;
    for (int i = 0; i < 4; i++) if (st->bc[i] == BC_CURRENT) st->bc[i] = st->color;
    st->clip_overflow = x.overflow_any;
    if (x.flt && st->display != D_NONE && !(x.position >= 2 && x.position <= 3) && !ps->flex && !ps->grid) {
        st->flt = x.flt;
        if (st->display == D_INLINE || st->display == D_INLINE_BLOCK) st->display = D_BLOCK;
    }
    st->position = st->display == D_NONE ? 0 : (u8)(x.position == 0 && x.sticky ? 4 : x.position);
    if (st->position >= 2 && st->position <= 3 && (st->display == D_INLINE || st->display == D_INLINE_BLOCK)) st->display = D_BLOCK;
    if ((ps->flex || ps->grid) && (st->display == D_INLINE || st->display == D_INLINE_BLOCK)) st->display = D_BLOCK;
    st->flex = x.flex && st->display != D_NONE;
    st->grid = x.grid && st->display != D_NONE;
    if (st->display == D_NONE) return NULL;
    pn->type = N_ELEM;
    pn->tag = T_UNKNOWN;
    pn->name = pel == 1 ? "::before" : "::after";
    pn->parent = n;
    pn->st = st;
    pn->link = n->link;
    pn->index = n->index;
    pn->ay = -1;
    if (*txt) {
        node_t *t = oldt ? oldt : arena_alloc(S->a, sizeof(node_t));
        if (t) {
            memset(t, 0, sizeof *t);
            t->type = N_TEXT;
            t->text = (char *)txt;
            t->len = (int)strlen(txt);
            t->parent = pn;
            t->st = st;
            t->link = n->link;
            t->ay = -1;
            pn->first = pn->last = t;
        }
    }
    return pn;
}

/* folha de uma raiz de sombra: os <style> dela (sem entrar nas sombras de dentro); refeita só quando o texto muda */
static void gather_shadow_css(node_t *n, sbuf_t *css, int depth) {
    for (node_t *c = n->first; c && depth < 64; c = c->next) {
        if (c->type != N_ELEM) continue;
        int ol;
        const char *ov = (c->tag == T_STYLE || c->tag == T_LINK) ? web_cssom_text(c, &ol) : NULL;
        if (ov) { sb_putn(css, ov, ol); sb_putc(css, '\n'); }
        else if (c->tag == T_STYLE) { for (node_t *t = c->first; t; t = t->next) if (t->type == N_TEXT) { sb_putn(css, t->text, t->len); sb_putc(css, '\n'); } }
        else if (c->tag == T_LINK && c->text) { sb_putn(css, c->text, c->len); sb_putc(css, '\n'); }
        else if (c->tag != T_SVG && c->tag != T_SCRIPT) gather_shadow_css(c, css, depth + 1);
    }
}
static sheet_t *shadow_sheet(sctx_t *S, node_t *r) {
    sbuf_t css = {0};
    gather_shadow_css(r, &css, 0);
    int al;
    const char *ad = web_cssom_adopted(r, &al);
    if (ad) { sb_putn(&css, ad, al); sb_putc(&css, '\n'); }
    u32 h = 2166136261u;
    for (int i = 0; i < css.len; i++) h = (h ^ (u8)css.p[i]) * 16777619u;
    h ^= (u32)css.len;
    if (h != r->ssheet_h || (!r->ssheet && css.len && !r->ssheet_h)) {
        if (r->ssheet) css_free(r->ssheet);
        r->ssheet = css.len ? css_parse(css.p, css.len, S->c.vw, NULL) : NULL;
        r->ssheet_h = h;
    }
    sb_free(&css);
    return r->ssheet;
}
void css_free_shadow_sheets(node_t *n) {
    for (node_t *c = n->first; c; c = c->next) css_free_shadow_sheets(c);
    if (n->shadow && !n->shadow_mode) {
        node_t *r = n->shadow;
        css_free_shadow_sheets(r);
        if (r->ssheet) { css_free(r->ssheet); r->ssheet = NULL; r->ssheet_h = 0; }
    }
}

static void style_rec(sctx_t *S, node_t *n, const style_t *ps, cvar_t *pv, int depth);

/* <slot> dentro de uma sombra: recebe os filhos do hospedeiro com o mesmo nome (DOM 4.2.2.3, "find slottables") e
   os estiliza no contexto de fora, herdando do slot */
static void style_slot(sctx_t *S, node_t *slot, cvar_t *mine, int depth) {
    node_t *h = S->host;
    const char *nm = node_attr(slot, "name");
    if (!nm) nm = "";
    node_t *last = NULL;
    for (node_t *c = h->first; c; c = c->next) {
        if (c->aslot || (c->type != N_ELEM && c->type != N_TEXT)) continue;
        if (c->type == N_TEXT && *nm) continue;
        const char *cs = c->type == N_ELEM ? node_attr(c, "slot") : NULL;
        if (strcmp(cs ? cs : "", nm)) continue;
        c->aslot = slot;
        if (!slot->sfirst) slot->sfirst = c;
        last = c;
    }
    if (!last) return;
    sheet_t *sa = S->author, *spre = S->pre;
    node_t *shost = S->host;
    sheet_t *inner = S->author;
    S->author = S->outer;
    S->host = S->outer_host;
    bool hb = false;
    for (node_t *c = slot->sfirst; c; c = c->next) {
        if (c->aslot != slot) continue;
        if (c->type == N_TEXT) { c->st = slot->st; c->link = slot->link; continue; }
        c->link = NULL;
        S->pre = inner; S->pre_mode = 2; S->pre_host = h;
        style_rec(S, c, slot->st, mine, depth + 1);
        if (c->st && (is_blockish(c->st->display) || c->has_block)) hb = true;
        if (c == last) break;
    }
    S->pre = spre;
    S->author = sa;
    S->host = shost;
    slot->has_block = hb;
}

static void style_rec(sctx_t *S, node_t *n, const style_t *ps, cvar_t *pv, int depth) {
    node_t *sroot = n->type == N_ELEM && n->shadow && !n->shadow_mode ? n->shadow : NULL;
    sheet_t *ssh = sroot ? shadow_sheet(S, sroot) : NULL;
    n->sfirst = NULL;
    if (sroot && ssh) { S->pre = ssh; S->pre_mode = 1; S->pre_host = n; }
    style_node(S, n, ps, pv);
    S->pre = NULL;
    cvar_t *mine = S->vars;
    if (n->link == NULL) n->link = (n->tag == T_A && node_attr(n, "href")) ? n : (n->parent ? n->parent->link : NULL);
    node_t *oldp[2] = { n->pse[0], n->pse[1] };
    n->pse[0] = n->pse[1] = NULL;
    if (n->st->display == D_NONE) return;
    /* contadores: reset, increment e set do elemento valem antes do ::before e dos filhos */
    const char *cp[3] = { S->cnt_pending[0], S->cnt_pending[1], S->cnt_pending[2] };
    for (int k = 0; k < 3; k++) cnt_apply(S, n->parent, cp[k], k);
    bool hb = false;
    bool pse_ok = S->author && S->author->has_pel && n->tag != T_IMG && n->tag != T_INPUT && n->tag != T_BR && n->tag != T_IFRAME &&
                  n->tag != T_SELECT && n->tag != T_TEXTAREA && n->tag != T_CANVAS && n->tag != T_SVG && n->ns == 0;
    if (pse_ok) {
        n->pse[0] = style_pseudo(S, n, 1, oldp[0]);
        if (n->pse[0] && is_blockish(n->pse[0]->st->display)) hb = true;
        S->vars = mine;
    }
    bloom_node(S->bloom, n, 1);
    if (sroot) {
        /* hospedeiro: no lugar dos filhos entra a árvore de sombra, com a folha dela; os filhos que nenhum <slot>
           recebe não aparecem (CSS Scoping 1, 3.1) */
        for (node_t *c = n->first; c; c = c->next) c->aslot = NULL;
        sheet_t *sa = S->author, *so = S->outer;
        node_t *sh = S->host, *soh = S->outer_host;
        S->outer = S->author;
        S->outer_host = S->host;
        S->author = ssh;
        S->host = n;
        sroot->st = n->st;
        sroot->sfirst = NULL;
        for (node_t *c = sroot->first; c; c = c->next) {
            c->aslot = NULL;
            if (c->type == N_TEXT) { c->st = n->st; c->link = n->link; continue; }
            if (c->type != N_ELEM) continue;
            c->link = NULL;
            if (depth > 400) { c->st = NULL; continue; }
            style_rec(S, c, n->st, mine, depth + 1);
            if (c->st && (is_blockish(c->st->display) || c->has_block)) hb = true;
        }
        S->author = sa; S->outer = so; S->host = sh; S->outer_host = soh;
        for (node_t *c = n->first; c; c = c->next) {
            if (c->aslot || (c->type != N_ELEM && c->type != N_TEXT)) continue;
            style_t *ts = arena_alloc(S->a, sizeof(style_t));
            if (ts) { *ts = *n->st; ts->display = D_NONE; c->st = ts; }
        }
        goto after_children;
    }
    if (S->host && n->ns == 0 && n->name && !strcmp(n->name, "slot")) {
        style_slot(S, n, mine, depth);
        if (n->sfirst) hb = n->has_block;
    }
    /* <details> fechado: só o primeiro <summary> é mostrado; o resto fica num slot oculto que o CSS do autor não abre */
    bool closed_details = n->ns == 0 && n->name && !strcmp(n->name, "details") && !node_attr(n, "open");
    node_t *summary = NULL;
    if (closed_details)
        for (node_t *c = n->first; c && !summary; c = c->next) if (c->type == N_ELEM && c->name && !strcmp(c->name, "summary")) summary = c;
    for (node_t *c = n->first; c; c = c->next) {
        c->aslot = NULL;
        if (c->type == N_TEXT) {
            c->link = n->link;
            c->st = n->st;
            if (closed_details && c->len) {   /* texto solto dentro de <details> fechado também some */
                bool blank = true;
                for (int i = 0; i < c->len && blank; i++) blank = isspace((u8)c->text[i]);
                if (!blank) { style_t *ts = arena_alloc(S->a, sizeof(style_t)); if (ts) { *ts = *n->st; ts->display = D_NONE; c->st = ts; } }
            }
            continue;
        }
        if (c->type != N_ELEM) continue;
        c->link = NULL;
        if (depth > 400) { c->st = NULL; continue; }
        style_rec(S, c, n->st, mine, depth + 1);
        if (closed_details && c != summary && c->st) { c->st->display = D_NONE; continue; }
        if (c->st && (is_blockish(c->st->display) || c->has_block) && !n->sfirst) hb = true;
    }
after_children:
    bloom_node(S->bloom, n, -1);
    /* ::after depois dos filhos: os contadores já contaram o conteúdo */
    if (pse_ok) {
        S->vars = mine;
        n->pse[1] = style_pseudo(S, n, 2, oldp[1]);
        if (n->pse[1] && is_blockish(n->pse[1]->st->display)) hb = true;
    }
    cnt_leave(S, n);
    n->has_block = hb;
}

void css_style_tree(node_t *root, sheet_t *ua, sheet_t *author, arena_t *a, float zoom, int vw, int vh) {
    sctx_t S = {0};
    S.ua = ua;
    S.author = author;
    S.a = a;
    S.c.zoom = zoom;
    S.c.a = a;
    S.c.fs = 16 * zoom;
    S.c.rootfs = 16 * zoom;
    S.c.vw = vw;
    S.c.vh = vh;
    S.maxmatch = 512;
    S.match = kmalloc(sizeof(rule_t *) * (usize)S.maxmatch);
    if (!S.match) return;
    S.bloom = kcalloc(BLOOM_N, sizeof(u16));      /* sem memória: casa sem o filtro */
    style_t init = {0};
    init.display = D_BLOCK;
    init.size = 16 * zoom;
    init.color = RGB(0, 0, 0);
    init.weight = FONT_REGULAR;
    init.list = LS_DISC;
    init.cellpad = -1;
    init.spacing = init.spacing_v = 0;
    init.align = TA_START;          /* valor inicial do css; o 2px de <table> vem da folha do agente */
    reset_noninherited(&init);
    init.display = D_BLOCK;
    g_preg_sheet = author;
    for (node_t *c = root->first; c; c = c->next) if (c->type == N_ELEM) style_rec(&S, c, &init, NULL, 0);
    g_preg_sheet = NULL;
    g_cvar_node = NULL;
    kfree(S.bloom);
    kfree(S.match);
    arena_free(&S.scratch);
}

/* ============================================================ CSSOM: valor em cascata de uma propriedade */
static const char *const INHERITED[] = {
    "color", "font", "font-family", "font-size", "font-style", "font-weight", "font-variant", "font-stretch", "line-height",
    "letter-spacing", "word-spacing", "text-align", "text-align-last", "text-indent", "text-transform", "text-shadow",
    "white-space", "visibility", "cursor", "direction", "writing-mode", "list-style", "list-style-type",
    "list-style-position", "list-style-image", "quotes", "word-break", "overflow-wrap", "word-wrap", "hyphens",
    "tab-size", "caret-color", "fill", "stroke", "stroke-width", "fill-opacity", "stroke-opacity", "text-rendering",
    "-webkit-font-smoothing", "font-feature-settings", "font-variation-settings", "font-kerning", "orphans", "widows",
    "border-collapse", "border-spacing", "empty-cells", "caption-side", "pointer-events", "color-scheme",
    "accent-color", "text-wrap", "-webkit-text-fill-color", "-webkit-text-stroke", "font-size-adjust",
};
static bool prop_inherited(const char *n) {
    if (n[0] == '-' && n[1] == '-') return true;   /* propriedades personalizadas herdam (CSS Variables 1, 2) */
    for (u32 i = 0; i < ARRAY_LEN(INHERITED); i++) if (!strcmp(INHERITED[i], n)) return true;
    return false;
}

/* valores iniciais das propriedades que o layout não usa (CSS de cada módulo) */
static const char *initial_other(const char *n) {
    static const struct { const char *n, *v; } T[] = {
        {"z-index", "auto"}, {"cursor", "auto"}, {"pointer-events", "auto"}, {"user-select", "auto"},
        {"transition", "all 0s ease 0s"}, {"transition-property", "all"}, {"transition-duration", "0s"},
        {"transition-delay", "0s"}, {"transition-timing-function", "ease"}, {"animation-name", "none"},
        {"animation-duration", "0s"}, {"animation-delay", "0s"}, {"animation-iteration-count", "1"},
        {"animation-direction", "normal"}, {"animation-fill-mode", "none"}, {"animation-play-state", "running"},
        {"animation-timing-function", "ease"}, {"letter-spacing", "normal"}, {"word-spacing", "0px"},
        {"text-shadow", "none"}, {"filter", "none"}, {"backdrop-filter", "none"}, {"mix-blend-mode", "normal"},
        {"isolation", "auto"}, {"will-change", "auto"}, {"outline-style", "none"}, {"outline-width", "3px"},
        {"outline-offset", "0px"}, {"resize", "none"}, {"object-fit", "fill"}, {"object-position", "50% 50%"},
        {"word-break", "normal"}, {"overflow-wrap", "normal"}, {"hyphens", "manual"}, {"tab-size", "8"},
        {"font-variant", "normal"}, {"font-stretch", "100%"}, {"text-overflow", "clip"}, {"appearance", "none"},
        {"aspect-ratio", "auto"}, {"contain", "none"}, {"scroll-behavior", "auto"}, {"touch-action", "auto"},
        {"list-style-position", "outside"}, {"list-style-image", "none"}, {"writing-mode", "horizontal-tb"},
        {"table-layout", "auto"}, {"empty-cells", "show"}, {"caption-side", "top"}, {"quotes", "auto"},
        {"color-scheme", "normal"}, {"accent-color", "auto"}, {"caret-color", "auto"}, {"text-rendering", "auto"},
        {"right", "auto"}, {"bottom", "auto"}, {"clip-path", "none"}, {"rotate", "none"}, {"scale", "none"},
        {"perspective", "none"}, {"transform-origin", "50% 50%"}, {"columns", "auto"}, {"column-count", "auto"},
        {"visibility", "visible"}, {"direction", "ltr"}, {"unicode-bidi", "normal"}, {"text-indent", "0px"},
        {"float", "none"}, {"clear", "none"}, {"content", "normal"}, {"overflow", "visible"},
    };
    for (u32 i = 0; i < ARRAY_LEN(T); i++) if (!strcmp(T[i].n, n)) return T[i].v;
    return NULL;
}

/* abreviação de 4 lados (margin, padding, border-width/-style/-color, inset) que cobre o nome longo; *side = 0..3 */
static int side_shorthand(const char *n, int *side) {
    static const char *sides[] = {"top", "right", "bottom", "left"};
    static const struct { const char *pre, *suf; int sh; } T[] = {
        {"margin-", "", P_MARGIN}, {"padding-", "", P_PADDING}, {"border-", "-width", P_BORDER_WIDTH},
        {"border-", "-style", P_BORDER_STYLE}, {"border-", "-color", P_BORDER_COLOR},
    };
    for (u32 t = 0; t < ARRAY_LEN(T); t++) {
        usize pl = strlen(T[t].pre);
        if (strncmp(n, T[t].pre, pl)) continue;
        for (int s = 0; s < 4; s++) {
            usize sl = strlen(sides[s]);
            if (!strncmp(n + pl, sides[s], sl) && !strcmp(n + pl + sl, T[t].suf)) { *side = s; return T[t].sh; }
        }
    }
    for (int s = 0; s < 4; s++) if (!strcmp(n, sides[s])) { *side = s; return P_INSET; }
    return 0;
}

/* componente "side" de uma abreviação de 1 a 4 valores (CSS Box 4, 2) */
static bool side_value(const char *v, int side, char *out, int cap) {
    const char *t[4][2];
    int k = 0;
    const char *p = v;
    while (*p && k < 5) {
        while (isspace((u8)*p)) p++;
        if (!*p) break;
        const char *s = p;
        int lvl = 0;
        while (*p && (lvl || !isspace((u8)*p))) { if (*p == '(') lvl++; else if (*p == ')') lvl--; p++; }
        if (k == 4) return false;
        t[k][0] = s; t[k][1] = p; k++;
    }
    if (!k) return false;
    static const int pick[5][4] = {{0}, {0, 0, 0, 0}, {0, 1, 0, 1}, {0, 1, 2, 1}, {0, 1, 2, 3}};
    int i = pick[k][side];
    snprintf(out, (usize)cap, "%.*s", (int)(t[i][1] - t[i][0]), t[i][0]);
    return true;
}

/* variáveis em vigor no nó: as declarações personalizadas da raiz até ele, na ordem da cascata */
static cvar_t *vars_for(sctx_t *S, node_t *n, int depth) {
    if (!n || n->type != N_ELEM || depth > 200) return NULL;
    cvar_t *vl = vars_for(S, n->parent, depth + 1), *vars_parent_end = vl;
    g_cvar_node = n;
    int nu = collect(S->ua, n, S->match, S->maxmatch / 4, NULL, 0);
    int na = collect(S->author, n, S->match + nu, S->maxmatch - nu, NULL, 0);
    decl_t *sd = NULL;
    int nsd = 0;
    const char *sattr = node_attr(n, "style");
    if (sattr && *sattr) nsd = parse_decls(&S->scratch, sattr, sattr + strlen(sattr), &sd);
    vl = cvar_rules(S, vl, S->match, nu, false);
    vl = cvar_rules(S, vl, S->match + nu, na, false);
    vl = cvar_push(S, vl, sd, nsd, false);
    vl = cvar_rules(S, vl, S->match + nu, na, true);
    vl = cvar_push(S, vl, sd, nsd, true);
    if (g_preg_sheet && g_preg_sheet->npreg) {
        cvar_t *pv = vars_parent_end;
        for (cvar_t *c = vl; c != pv; c = c->next)
            if (c->val && strstr(c->val, "var(")) c->val = var_subst(S, vl, c->val, 1);
        reg_type_list(S, vl, pv, n->st ? n->st->size : 16, false);
    }
    return vl;
}

/* a declaração que vence para "name" no nó (sem herança); NULL se nenhuma */
static const char *winning_decl(sctx_t *S, node_t *n, const char *name, int pid, int shp, int *won_sh, const char *shname) {
    int nu = collect(S->ua, n, S->match, S->maxmatch / 4, NULL, 0);
    int na = collect(S->author, n, S->match + nu, S->maxmatch - nu, NULL, 0);
    decl_t *sd = NULL;
    int nsd = 0;
    const char *sattr = node_attr(n, "style");
    if (sattr && *sattr) nsd = parse_decls(&S->scratch, sattr, sattr + strlen(sattr), &sd);
    const char *win = NULL;
    bool custom = name[0] == '-' && name[1] == '-';
    for (int imp = 0; imp < 2; imp++) {
        /* ordem: agente normal, autor, inline; depois !important de autor e inline (o do agente fica de fora) */
        for (int src = 0; src < 3; src++) {
            if (imp && src == 0) continue;
            int cnt = src == 2 ? 1 : src == 0 ? nu : na;
            for (int i = 0; i < cnt; i++) {
                decl_t *d = src == 2 ? sd : (src == 0 ? S->match[i] : S->match[nu + i])->decls;
                int nd = src == 2 ? nsd : (src == 0 ? S->match[i] : S->match[nu + i])->ndecls;
                for (int k = 0; k < nd; k++) {
                    if (d[k].important != imp) continue;
                    bool hit;
                    if (custom) hit = d[k].prop == P_CUSTOM && !strcmp(d[k].cname, name);
                    else if (pid) hit = d[k].prop == pid || (shp && d[k].prop == shp);
                    else hit = d[k].prop == P_OTHER && (!strcmp(d[k].cname, name) || (shname && !strcmp(d[k].cname, shname)));
                    if (hit) { win = d[k].val; *won_sh = (shp && d[k].prop == shp) || (shname && d[k].prop == P_OTHER && !strcmp(d[k].cname, shname)); }
                }
            }
        }
    }
    return win;
}

static bool strchr_n(const char *s, int n, char c) { for (int i = 0; i < n; i++) if (s[i] == c) return true; return false; }

/* transition: lista de "propriedade duração função atraso" (CSS Transitions 1, 2.5); devolve o componente pedido de
   cada item, separados por vírgula */
static bool transition_part(const char *v, const char *which, char *out, int cap) {
    sbuf_t b = {0};
    const char *p = v;
    while (*p) {
        const char *ie = p;
        int lvl = 0;
        while (*ie && (lvl || *ie != ',')) { if (*ie == '(') lvl++; else if (*ie == ')') lvl--; ie++; }
        char prop[64] = "all", dur[24] = "0s", del[24] = "0s", fn[96] = "ease";
        int ntime = 0;
        for (const char *q = p; q < ie;) {
            while (q < ie && isspace((u8)*q)) q++;
            if (q >= ie) break;
            const char *s = q;
            int l2 = 0;
            while (q < ie && (l2 || !isspace((u8)*q))) { if (*q == '(') l2++; else if (*q == ')') l2--; q++; }
            int tl = (int)(q - s);
            bool time = tl > 1 && (isdigit((u8)s[0]) || s[0] == '.') && (s[tl - 1] == 's');
            if (time) { snprintf(ntime++ ? del : dur, 24, "%.*s", tl, s); continue; }
            if (strchr_n(s, tl, '(') || !strncasecmp(s, "ease", 4) || !strncasecmp(s, "linear", 6) || !strncasecmp(s, "step-", 5))
                snprintf(fn, sizeof fn, "%.*s", tl, s);
            else snprintf(prop, sizeof prop, "%.*s", tl, s);
        }
        /* tempo: "200ms" vira "0.2s", como os navegadores serializam */
        char *t = !strcmp(which, "transition-duration") ? dur : !strcmp(which, "transition-delay") ? del : NULL;
        if (t && strlen(t) > 2 && !strcmp(t + strlen(t) - 2, "ms")) {
            const char *q = t;
            bool ok;
            float ms = parse_num(&q, &ok);
            char z[32];
            snprintf(z, sizeof z, "%.3f", (double)(ms / 1000));
            int zl = (int)strlen(z);
            while (zl > 0 && z[zl - 1] == '0') z[--zl] = 0;
            if (zl > 0 && z[zl - 1] == '.') z[--zl] = 0;
            snprintf(t, 24, "%ss", z);
        } else if (t && t[0] == '.') { char z[24]; snprintf(z, sizeof z, "0%s", t); strcpy(t, z); }
        if (b.len) sb_puts(&b, ", ");
        sb_puts(&b, !strcmp(which, "transition-property") ? prop : !strcmp(which, "transition-timing-function") ? fn : t ? t : "");
        p = *ie ? ie + 1 : ie;
    }
    snprintf(out, (usize)cap, "%s", b.p ? b.p : "");
    sb_free(&b);
    return true;
}

/* um componente de outline/column-rule ("auto 1px green"): estilo, largura ou cor, na ordem que vierem (CSS UI 4,
   5.1; o que falta fica com o valor inicial) */
static bool line_part(const char *v, const char *which, char *out, int cap) {
    static const char *const styles[] = { "none", "hidden", "dotted", "dashed", "solid", "double", "groove", "ridge",
                                          "inset", "outset", "auto", NULL };
    const char *w = strrchr(which, '-') + 1;   /* style, width, color */
    const char *st = "none", *wd = "medium";
    char cb[96] = "currentcolor", sb[24] = "", wb[32] = "";
    for (const char *p = v; *p;) {
        while (isspace((u8)*p)) p++;
        if (!*p) break;
        const char *e = p;
        int dp = 0;
        while (*e && (dp || !isspace((u8)*e))) { if (*e == '(') dp++; else if (*e == ')') dp--; e++; }
        int l = (int)(e - p);
        bool is_style = false;
        for (int i = 0; styles[i]; i++) if ((int)strlen(styles[i]) == l && !strncasecmp(p, styles[i], (usize)l)) is_style = true;
        if (is_style) { snprintf(sb, sizeof sb, "%.*s", l, p); st = sb; }
        else if ((*p >= '0' && *p <= '9') || *p == '.' || !strncasecmp(p, "thin", 4) || !strncasecmp(p, "medium", 6) ||
                 !strncasecmp(p, "thick", 5) || !strncasecmp(p, "calc(", 5)) { snprintf(wb, sizeof wb, "%.*s", l, p); wd = wb; }
        else snprintf(cb, sizeof cb, "%.*s", l, p);
        p = e;
    }
    snprintf(out, (usize)cap, "%s", !strcmp(w, "style") ? st : !strcmp(w, "width") ? wd : cb);
    return true;
}

static bool cascaded_rec(sctx_t *S, node_t *n, const char *name, char *out, int cap, int depth) {
    if (!n || n->type != N_ELEM || depth > 200) return false;
    int side = 0, shp = side_shorthand(name, &side), sh = 0;
    int pid = name[0] == '-' && name[1] == '-' ? 0 : prop_lookup(name);
    const char *shname = !strncmp(name, "transition-", 11) ? "transition" : NULL;
    bool line = !strcmp(name, "outline-style") || !strcmp(name, "outline-width") || !strcmp(name, "outline-color") ||
                !strcmp(name, "column-rule-style") || !strcmp(name, "column-rule-width") || !strcmp(name, "column-rule-color");
    if (line) shname = name[0] == 'o' ? "outline" : "column-rule";
    const char *v = winning_decl(S, n, name, pid, shp, &sh, shname);
    bool inh = prop_inherited(name);
    if (!pid && name[0] == '-' && name[1] == '-') { const struct preg *pr = preg_find(name, (int)strlen(name)); if (pr && !pr->inherits) inh = false; }
    if (v) {
        S->vars = vars_for(S, n, 0);
        const char *r = var_subst(S, S->vars, v, 0);
        if (!r || !strcasecmp(r, "unset") || !strcasecmp(r, "revert") || !strcasecmp(r, "revert-layer")) {
            if (!inh) return false;
            return cascaded_rec(S, n->parent, name, out, cap, depth + 1);
        }
        if (!strcasecmp(r, "initial")) return false;
        if (!strcasecmp(r, "inherit")) return cascaded_rec(S, n->parent, name, out, cap, depth + 1);
        if (sh && line) return line_part(r, name, out, cap);
        if (sh && shname) return transition_part(r, name, out, cap);
        if (sh) return side_value(r, side, out, cap);
        snprintf(out, (usize)cap, "%s", r);
        return true;
    }
    if (inh) return cascaded_rec(S, n->parent, name, out, cap, depth + 1);
    return false;
}

int css_cascaded(node_t *n, sheet_t *author, const char *name, char *out, int cap, float vw, float vh) {
    out[0] = 0;
    if (!n || n->type != N_ELEM) return 0;
    sctx_t S = {0};
    S.ua = css_ua_sheet();
    S.author = author;
    S.c.zoom = 1;
    S.c.vw = (int)vw;
    S.c.vh = (int)vh;
    S.maxmatch = 512;
    S.match = kmalloc(sizeof(rule_t *) * (usize)S.maxmatch);
    if (!S.match) return 0;
    g_preg_sheet = author;
    S.c.rootfs = 16;
    for (node_t *r = n; r; r = r->parent) if (r->type == N_ELEM && r->tag == T_HTML && r->st) S.c.rootfs = r->st->size;
    const struct preg *rpr = name[0] == '-' && name[1] == '-' && author && author->npreg ? preg_find(name, (int)strlen(name)) : NULL;
    if (rpr && rpr->syntax) {
        /* registrada com sintaxe: o valor calculado (tipado), resolvido como na cascata */
        cvar_t *vl = vars_for(&S, n, 0);
        g_cvar_node = n;
        const char *v = cvar_get(vl, name, (int)strlen(name));
        snprintf(out, (usize)cap, "%s", v ? v : (rpr->init ? rpr->init : ""));
        kfree(S.match);
        arena_free(&S.scratch);
        g_preg_sheet = NULL;
        g_cvar_node = NULL;
        return 1;
    }
    bool ok = cascaded_rec(&S, n, name, out, cap, 0);
    if (!ok) {
        const struct preg *pr = name[0] == '-' && name[1] == '-' ? preg_find(name, (int)strlen(name)) : NULL;
        const char *iv = name[0] == '-' && name[1] == '-' ? (pr && pr->init ? pr->init : "") : initial_other(name);
        if (!iv) { int pid = prop_lookup(name); iv = pid ? unset_value(pid) : ""; if (!strcmp(iv, "inherit")) iv = ""; }
        snprintf(out, (usize)cap, "%s", iv);
    }
    kfree(S.match);
    arena_free(&S.scratch);
    g_preg_sheet = NULL;
    g_cvar_node = NULL;
    return ok ? 1 : 0;
}

/* comprimento simples (número + unidade absoluta ou relativa à fonte/janela) em px; false se não é um */
/* função matemática sem %: número puro (is_num) ou comprimento em px; false se não é uma ou tem % */
static bool calc_num_of(const char *v, lctx_t *c, float *num, bool *is_num) {
    while (isspace(*v)) v++;
    if (strncasecmp(v, "calc(", 5) && strncasecmp(v, "min(", 4) && strncasecmp(v, "max(", 4) && strncasecmp(v, "clamp(", 6)) return false;
    const char *p = v;
    cval_t r;
    bool sd = c->defer;
    c->defer = false;
    bool ok = cv_factor(&p, c, &r, 0) && !c->defer;
    c->defer = sd;
    while (isspace(*p)) p++;
    if (!ok || *p || r.has_pct || (r.has_len && r.has_num && r.num != 0)) return false;
    *is_num = !r.has_len;
    *num = r.has_len ? r.px : r.num;
    return true;
}

/* texto de getComputedStyle para uma função matemática: número ou px; false se fica como está */
bool css_calc_text(const char *v, float fs, float rootfs, float vw, float vh, char *out, int cap) {
    lctx_t c = {0};
    c.fs = fs; c.rootfs = rootfs; c.zoom = 1; c.vw = (int)vw; c.vh = (int)vh;
    float r;
    bool isn;
    if (!calc_num_of(v, &c, &r, &isn)) return false;
    char nb[40];
    snprintf(nb, sizeof nb, "%.3f", (double)r);
    int l = (int)strlen(nb);
    while (l > 0 && nb[l - 1] == '0') nb[--l] = 0;
    if (l > 0 && nb[l - 1] == '.') nb[--l] = 0;
    if (!strcmp(nb, "-0")) strcpy(nb, "0");
    snprintf(out, (usize)cap, isn ? "%s" : "%spx", nb);
    return true;
}

bool css_lp_px(const char *v, float fs, float rootfs, float vw, float vh, float basis, float *px) {
    lctx_t c = {0};
    c.fs = fs; c.rootfs = rootfs; c.zoom = 1; c.vw = (int)vw; c.vh = (int)vh;
    c.basis = basis; c.has_basis = true;
    while (*v == ' ') v++;
    if (!strcmp(v, "0")) { *px = 0; return true; }
    len_t L = {0};
    if (!parse_len(v, &c, &L, true)) return false;
    if (L.u == U_PX) { *px = L.v; return true; }
    if (L.u == U_PCT) { *px = L.cx ? css_calc_resolve(L.cx, basis) : L.v * basis / 100.0f + L.px; return true; }
    return false;
}

bool css_len_px(const char *v, float fs, float rootfs, float vw, float vh, float *px) {
    lctx_t c = {0};
    c.fs = fs; c.rootfs = rootfs; c.zoom = 1; c.vw = (int)vw; c.vh = (int)vh;
    len_t L;
    if (!strcmp(v, "0")) { *px = 0; return true; }
    if (!parse_len(v, &c, &L, true) || L.u != U_PX) return false;
    *px = L.v;
    return true;
}

/* ============================================================ @supports (CSS Conditional 3, 6; Conditional 4, 2) */
/* propriedades que o Chromium conhece e que não estão nas tabelas acima (o layout não as usa, mas @supports e
   CSS.supports() as reconhecem) */
static const char *const KNOWN_EXTRA[] = {
    "aspect-ratio", "contain", "container", "container-type", "container-name", "content-visibility",
    "contain-intrinsic-size", "scroll-behavior", "scroll-snap-type", "scroll-snap-align", "scroll-snap-stop",
    "scroll-margin", "scroll-padding", "scrollbar-width", "scrollbar-color", "scrollbar-gutter", "touch-action",
    "accent-color", "caret-color", "color-scheme", "text-wrap", "text-wrap-mode", "text-wrap-style",
    "white-space-collapse", "field-sizing", "anchor-name", "position-anchor", "position-area", "position-try",
    "view-transition-name", "view-transition-class", "mask", "mask-image", "mask-size", "mask-position", "mask-repeat",
    "mask-mode", "mask-composite", "-webkit-mask", "-webkit-mask-image", "-webkit-mask-size", "-webkit-mask-position",
    "-webkit-mask-repeat", "clip-path", "inset", "inset-block", "inset-inline", "translate", "rotate", "scale",
    "offset", "offset-path", "offset-distance", "transform-origin", "transform-style", "transform-box", "perspective",
    "perspective-origin", "backface-visibility", "writing-mode", "text-orientation", "text-combine-upright",
    "-webkit-line-clamp", "-webkit-box-orient", "-webkit-text-fill-color", "-webkit-text-stroke",
    "-webkit-text-stroke-width", "-webkit-text-stroke-color", "-webkit-background-clip", "background-clip",
    "background-origin", "background-size", "background-position", "background-repeat", "background-attachment",
    "background-blend-mode", "-webkit-appearance", "-webkit-user-select", "-webkit-tap-highlight-color",
    "-webkit-font-smoothing", "-webkit-box-decoration-break", "box-decoration-break", "interpolate-size",
    "overscroll-behavior", "overscroll-behavior-x", "overscroll-behavior-y", "overflow-anchor", "overflow-clip-margin",
    "place-items", "place-content", "place-self", "justify-items", "justify-self", "align-content", "align-self",
    "row-gap", "column-gap", "gap", "grid", "grid-area", "grid-template", "grid-template-areas", "grid-auto-flow",
    "grid-auto-rows", "grid-auto-columns", "grid-row", "grid-column", "grid-row-start", "grid-row-end",
    "grid-column-start", "grid-column-end", "columns", "column-count", "column-width", "column-rule", "column-span",
    "break-before", "break-after", "break-inside", "page-break-before", "page-break-after", "page-break-inside",
    "text-decoration-color", "text-decoration-style", "text-decoration-thickness", "text-underline-offset",
    "text-underline-position", "text-decoration-skip-ink", "text-emphasis", "text-size-adjust", "-webkit-text-size-adjust",
    "font-optical-sizing", "font-synthesis", "font-variant-numeric", "font-variant-ligatures", "font-variant-caps",
    "font-palette", "font-size-adjust", "line-break", "hanging-punctuation", "initial-letter", "math-style",
    "image-rendering", "image-orientation", "shape-outside", "shape-margin", "shape-image-threshold", "paint-order",
    "dominant-baseline", "text-anchor", "stop-color", "stop-opacity", "flood-color", "lighting-color", "marker",
    "vector-effect", "animation", "animation-composition", "animation-timeline", "animation-range", "scroll-timeline",
    "view-timeline", "transition-behavior", "outline", "outline-color", "box-shadow", "border-image", "border-image-source",
    "border-image-slice", "border-image-width", "border-image-outset", "border-image-repeat", "margin-block",
    "margin-inline", "margin-block-start", "margin-block-end", "margin-inline-start", "margin-inline-end",
    "padding-block", "padding-inline", "padding-block-start", "padding-block-end", "padding-inline-start",
    "padding-inline-end", "inline-size", "block-size", "min-inline-size", "min-block-size", "max-inline-size",
    "max-block-size", "border-block", "border-inline", "border-start-start-radius", "border-start-end-radius",
    "border-end-start-radius", "border-end-end-radius", "inset-block-start", "inset-block-end", "inset-inline-start",
    "inset-inline-end", "border-top-left-radius", "border-top-right-radius", "border-bottom-left-radius",
    "border-bottom-right-radius", "order", "flex", "flex-grow", "flex-shrink", "flex-basis", "flex-wrap", "flex-flow",
    "justify-content", "align-items", "object-view-box", "zoom", "unicode-bidi", "all", "counter-reset",
    "counter-increment", "counter-set", "content", "quotes", "table-layout", "vertical-align", "dynamic-range-limit",
    "reading-flow", "ruby-position", "speak", "forced-color-adjust", "print-color-adjust", "-webkit-print-color-adjust",
};

static bool known_prop(const char *n) {
    if (n[0] == '-' && n[1] == '-' && n[2]) return true;
    if (prop_lookup(n) || initial_other(n)) return true;
    for (u32 i = 0; i < ARRAY_LEN(INHERITED); i++) if (!strcmp(INHERITED[i], n)) return true;
    for (u32 i = 0; i < ARRAY_LEN(KNOWN_EXTRA); i++) if (!strcmp(KNOWN_EXTRA[i], n)) return true;
    return false;
}

/* ---- gramática dos valores (CSS Values 4 e as tabelas de propriedade de cada módulo) ---- */
static bool kw_in(const char *v, const char *list) {
    /* list: palavras separadas por '|' */
    usize l = strlen(v);
    for (const char *p = list; *p;) {
        const char *q = strchr(p, '|');
        usize n = q ? (usize)(q - p) : strlen(p);
        if (n == l && !strncasecmp(p, v, n)) return true;
        if (!q) break;
        p = q + 1;
    }
    return false;
}
/* termos de nível de cima (espaços e vírgulas fora de parênteses separam); devolve quantos */
static int vterms(const char *v, char t[][64], int max, bool *comma) {
    int n = 0, d = 0, l = 0;
    if (comma) *comma = false;
    for (const char *p = v;; p++) {
        char c = *p;
        bool sep = !c || (d == 0 && (isspace(c) || c == ',' || c == '/'));
        if (sep) {
            if (l) { if (n >= max) return -1; t[n][l < 63 ? l : 63] = 0; n++; l = 0; }
            if (c == ',' && comma) *comma = true;
            if (c == '/' && n < max) { t[n][0] = '/'; t[n][1] = 0; n++; }
            if (!c) break;
            continue;
        }
        if (c == '(') d++; else if (c == ')') d--;
        if (l < 63) t[n][l] = c;
        l++;
    }
    return n;
}
static bool is_math_fn(const char *t) {
    return !strncasecmp(t, "calc(", 5) || !strncasecmp(t, "min(", 4) || !strncasecmp(t, "max(", 4) || !strncasecmp(t, "clamp(", 6) ||
           !strncasecmp(t, "round(", 6) || !strncasecmp(t, "mod(", 4) || !strncasecmp(t, "rem(", 4) || !strncasecmp(t, "abs(", 4) ||
           !strncasecmp(t, "sign(", 5) || !strncasecmp(t, "-webkit-calc(", 13) || !strncasecmp(t, "var(", 4) || !strncasecmp(t, "env(", 4) ||
           !strncasecmp(t, "anchor(", 7) || !strncasecmp(t, "anchor-size(", 12) || !strncasecmp(t, "calc-size(", 10);
}
/* número; *unit recebe o que vem depois */
static bool num_tok(const char *t, const char **unit) {
    const char *p = t;
    if (*p == '+' || *p == '-') p++;
    bool dig = false;
    while (isdigit(*p)) p++, dig = true;
    if (*p == '.') { p++; while (isdigit(*p)) p++, dig = true; }
    if (!dig) return false;
    if ((*p == 'e' || *p == 'E') && (isdigit(p[1]) || ((p[1] == '-' || p[1] == '+') && isdigit(p[2])))) { p += 2; while (isdigit(*p)) p++; }
    *unit = p;
    return true;
}
static const char *const LEN_UNITS = "px|em|rem|ex|rex|ch|rch|cap|rcap|ic|ric|lh|rlh|vw|vh|vi|vb|vmin|vmax|svw|svh|svi|svb|svmin|svmax|"
                                     "lvw|lvh|lvi|lvb|lvmin|lvmax|dvw|dvh|dvi|dvb|dvmin|dvmax|cqw|cqh|cqi|cqb|cqmin|cqmax|cm|mm|q|in|pt|pc";
enum { VT_LEN = 1, VT_PCT = 2, VT_NUM = 4, VT_INT = 8, VT_ANGLE = 16, VT_TIME = 32, VT_FR = 64, VT_NONNEG = 128 };
static bool typed_tok(const char *t, int types) {
    if (is_math_fn(t)) return true;
    if ((types & VT_NONNEG) && t[0] == '-') return false;
    const char *u;
    if (!num_tok(t, &u)) return false;
    if (!*u) {
        if (types & (VT_NUM | VT_INT)) { if (types & VT_INT) { for (const char *p = t; p < u; p++) if (*p == '.' || *p == 'e' || *p == 'E') return (types & VT_NUM) != 0; } return true; }
        /* 0 sem unidade vale como comprimento */
        if (types & VT_LEN) { for (const char *p = t; p < u; p++) if (isdigit(*p) && *p != '0') return false; return true; }
        return false;
    }
    if (*u == '%') return (types & VT_PCT) && !u[1];
    if ((types & VT_LEN) && kw_in(u, LEN_UNITS)) return true;
    if ((types & VT_ANGLE) && kw_in(u, "deg|rad|grad|turn")) return true;
    if ((types & VT_TIME) && kw_in(u, "s|ms")) return true;
    if ((types & VT_FR) && !strcasecmp(u, "fr")) return true;
    return false;
}
static const char *const GLOBAL_KW = "inherit|initial|unset|revert|revert-layer";

/* cada termo é uma das palavras ou um dos tipos; entre min e max termos */
static bool terms_ok(const char *v, const char *kws, int types, int mn, int mx, bool commas) {
    char t[16][64];
    bool comma;
    int n = vterms(v, t, 16, &comma);
    if (n < mn || n > mx || (comma && !commas)) return false;
    for (int i = 0; i < n; i++) {
        if (t[i][0] == '/') return false;
        if (kws && kw_in(t[i], kws)) continue;
        if (types && typed_tok(t[i], types)) continue;
        return false;
    }
    return true;
}

/* funções aceitas como termos de filter, transform e companhia */
static bool fn_list_ok(const char *v, const char *fns) {
    char t[16][64];
    int n = vterms(v, t, 16, NULL);
    if (n < 1) return false;
    for (int i = 0; i < n; i++) {
        char *o = strchr(t[i], '(');
        if (!o || t[i][strlen(t[i]) - 1] != ')') return false;
        *o = 0;
        bool ok = kw_in(t[i], fns);
        *o = '(';
        if (!ok) return false;
    }
    return true;
}

static bool value_grammar_ok(const char *n, const char *v) {
    static const struct { const char *p, *kw; } KW[] = {
        {"float", "left|right|none|inline-start|inline-end"}, {"clear", "left|right|both|none|inline-start|inline-end"},
        {"visibility", "visible|hidden|collapse"}, {"box-sizing", "content-box|border-box"},
        {"overflow-x", "visible|hidden|clip|scroll|auto|overlay"}, {"overflow-y", "visible|hidden|clip|scroll|auto|overlay"},
        {"flex-direction", "row|row-reverse|column|column-reverse"}, {"flex-wrap", "nowrap|wrap|wrap-reverse"},
        {"text-align", "start|end|left|right|center|justify|match-parent|-webkit-center|-webkit-left|-webkit-right"},
        {"text-transform", "none|capitalize|uppercase|lowercase|full-width|full-size-kana|math-auto"},
        {"font-style", "normal|italic|oblique"}, {"white-space", "normal|pre|nowrap|pre-wrap|pre-line|break-spaces"},
        {"word-break", "normal|break-all|keep-all|break-word|auto-phrase"}, {"overflow-wrap", "normal|break-word|anywhere"},
        {"pointer-events", "auto|none|visiblepainted|visiblefill|visiblestroke|visible|painted|fill|stroke|all|bounding-box"},
        {"user-select", "auto|text|none|all|contain"}, {"-webkit-user-select", "auto|text|none|all|contain"},
        {"resize", "none|both|horizontal|vertical|block|inline"}, {"object-fit", "fill|contain|cover|none|scale-down"},
        {"isolation", "auto|isolate"}, {"backface-visibility", "visible|hidden"}, {"transform-style", "flat|preserve-3d"},
        {"table-layout", "auto|fixed"}, {"border-collapse", "collapse|separate"}, {"list-style-position", "inside|outside"},
        {"writing-mode", "horizontal-tb|vertical-rl|vertical-lr|sideways-rl|sideways-lr"},
        {"content-visibility", "visible|auto|hidden"}, {"container-type", "normal|size|inline-size|scroll-state"},
        {"scroll-behavior", "auto|smooth"}, {"text-wrap-mode", "wrap|nowrap"},
        {"text-wrap", "wrap|nowrap|balance|stable|pretty|auto"}, {"text-wrap-style", "auto|balance|stable|pretty"},
        {"white-space-collapse", "collapse|preserve|preserve-breaks|preserve-spaces|break-spaces"},
        {"field-sizing", "content|fixed"}, {"interpolate-size", "numeric-only|allow-keywords"},
        {"appearance", "none|auto|menulist-button|textfield|button|checkbox|radio|listbox|menulist|meter|progress-bar|searchfield|textarea|push-button|square-button|slider-horizontal|base-select"},
        {"-webkit-appearance", "none|auto|menulist-button|textfield|button|checkbox|radio|listbox|menulist|meter|progress-bar|searchfield|textarea|push-button|square-button|slider-horizontal"},
        {"mix-blend-mode", "normal|multiply|screen|overlay|darken|lighten|color-dodge|color-burn|hard-light|soft-light|difference|exclusion|hue|saturation|color|luminosity|plus-darker|plus-lighter"},
        {"direction", "ltr|rtl"}, {"unicode-bidi", "normal|embed|isolate|bidi-override|isolate-override|plaintext"},
        {"text-overflow", "clip|ellipsis"}, {"empty-cells", "show|hide"}, {"caption-side", "top|bottom"},
        {"image-rendering", "auto|smooth|high-quality|crisp-edges|pixelated|-webkit-optimize-contrast"},
        {"break-inside", "auto|avoid|avoid-page|avoid-column|avoid-region"}, {"hyphens", "none|manual|auto"},
        {"font-kerning", "auto|normal|none"}, {"font-optical-sizing", "auto|none"}, {"print-color-adjust", "economy|exact"},
        {"-webkit-print-color-adjust", "economy|exact"}, {"forced-color-adjust", "auto|none|preserve-parent-color"},
        {"scrollbar-width", "auto|thin|none"}, {"scrollbar-gutter", "auto|stable|both-edges"}, {"overflow-anchor", "auto|none"},
        {"overscroll-behavior-x", "auto|contain|none"}, {"overscroll-behavior-y", "auto|contain|none"},
        {"-webkit-box-orient", "horizontal|vertical|inline-axis|block-axis"},
        {"text-decoration-style", "solid|double|dotted|dashed|wavy"}, {"text-rendering", "auto|optimizespeed|optimizelegibility|geometricprecision"},
        {"-webkit-font-smoothing", "auto|none|antialiased|subpixel-antialiased"}, {"text-orientation", "mixed|upright|sideways|sideways-right"},
        {"mask-mode", "alpha|luminance|match-source"}, {"transform-box", "content-box|border-box|fill-box|stroke-box|view-box"},
        {"text-decoration-skip-ink", "auto|none|all"}, {"line-break", "auto|loose|normal|strict|anywhere"},
    };
    if (kw_in(v, GLOBAL_KW)) return true;
    for (u32 i = 0; i < ARRAY_LEN(KW); i++) if (!strcmp(n, KW[i].p)) return terms_ok(v, KW[i].kw, 0, 1, 1, false);
    /* listas de palavras (vários termos) */
    if (!strcmp(n, "overflow")) return terms_ok(v, "visible|hidden|clip|scroll|auto|overlay", 0, 1, 2, false);
    if (!strcmp(n, "overscroll-behavior")) return terms_ok(v, "auto|contain|none", 0, 1, 2, false);
    if (!strcmp(n, "touch-action")) return terms_ok(v, "auto|none|manipulation|pan-x|pan-y|pan-left|pan-right|pan-up|pan-down|pinch-zoom", 0, 1, 4, false);
    if (!strcmp(n, "justify-content") || !strcmp(n, "align-content"))
        return terms_ok(v, "normal|start|end|center|flex-start|flex-end|left|right|space-between|space-around|space-evenly|stretch|safe|unsafe|baseline|first|last", 0, 1, 2, false);
    if (!strcmp(n, "align-items") || !strcmp(n, "align-self") || !strcmp(n, "justify-items") || !strcmp(n, "justify-self"))
        return terms_ok(v, "auto|normal|stretch|baseline|first|last|center|start|end|self-start|self-end|flex-start|flex-end|left|right|safe|unsafe|legacy|anchor-center", 0, 1, 2, false);
    if (!strcmp(n, "place-items") || !strcmp(n, "place-content") || !strcmp(n, "place-self"))
        return terms_ok(v, "auto|normal|stretch|baseline|first|last|center|start|end|self-start|self-end|flex-start|flex-end|left|right|safe|unsafe|space-between|space-around|space-evenly", 0, 1, 4, false);
    if (!strcmp(n, "container-name") || !strcmp(n, "anchor-name") || !strcmp(n, "view-transition-name")) return terms_ok(v, NULL, 0, 0, 0, false) || !strchr(v, '(');
    /* comprimentos */
    static const char *const LEN_AUTO[] = { "width", "height", "inline-size", "block-size", "top", "right", "bottom", "left",
                                            "inset-block-start", "inset-block-end", "inset-inline-start", "inset-inline-end",
                                            "margin-top", "margin-right", "margin-bottom", "margin-left", "margin-block-start",
                                            "margin-block-end", "margin-inline-start", "margin-inline-end", "flex-basis" };
    for (u32 i = 0; i < ARRAY_LEN(LEN_AUTO); i++) if (!strcmp(n, LEN_AUTO[i]))
        return terms_ok(v, !strcmp(n, "flex-basis") ? "auto|content|max-content|min-content|fit-content" :
                           (n[0] == 'w' || n[0] == 'h' || strstr(n, "-size")) ? "auto|max-content|min-content|fit-content|stretch|-webkit-fill-available|-webkit-fit-content|-webkit-max-content|-webkit-min-content" : "auto",
                        VT_LEN | VT_PCT | ((n[0] == 'w' || n[0] == 'h' || strstr(n, "-size") || !strcmp(n, "flex-basis")) ? VT_NONNEG : 0), 1, 1, false);
    if (!strcmp(n, "min-width") || !strcmp(n, "min-height") || !strcmp(n, "min-inline-size") || !strcmp(n, "min-block-size"))
        return terms_ok(v, "auto|max-content|min-content|fit-content|stretch|-webkit-fill-available", VT_LEN | VT_PCT | VT_NONNEG, 1, 1, false);
    if (!strcmp(n, "max-width") || !strcmp(n, "max-height") || !strcmp(n, "max-inline-size") || !strcmp(n, "max-block-size"))
        return terms_ok(v, "none|max-content|min-content|fit-content|stretch|-webkit-fill-available", VT_LEN | VT_PCT | VT_NONNEG, 1, 1, false);
    if (!strcmp(n, "margin") || !strcmp(n, "inset")) return terms_ok(v, "auto", VT_LEN | VT_PCT, 1, 4, false);
    if (!strcmp(n, "margin-block") || !strcmp(n, "margin-inline") || !strcmp(n, "inset-block") || !strcmp(n, "inset-inline"))
        return terms_ok(v, "auto", VT_LEN | VT_PCT, 1, 2, false);
    if (!strncmp(n, "padding", 7)) return terms_ok(v, NULL, VT_LEN | VT_PCT | VT_NONNEG, 1, !strcmp(n, "padding") ? 4 : strchr(n + 8, '-') || !n[7] ? 1 : (!strcmp(n, "padding-block") || !strcmp(n, "padding-inline")) ? 2 : 1, false);
    if (!strcmp(n, "gap") || !strcmp(n, "grid-gap")) return terms_ok(v, "normal", VT_LEN | VT_PCT | VT_NONNEG, 1, 2, false);
    if (!strcmp(n, "row-gap") || !strcmp(n, "column-gap")) return terms_ok(v, "normal", VT_LEN | VT_PCT | VT_NONNEG, 1, 1, false);
    if (!strcmp(n, "font-size")) return terms_ok(v, "xx-small|x-small|small|medium|large|x-large|xx-large|xxx-large|larger|smaller|math", VT_LEN | VT_PCT | VT_NONNEG, 1, 1, false);
    if (!strcmp(n, "line-height")) return terms_ok(v, "normal", VT_LEN | VT_PCT | VT_NUM | VT_NONNEG, 1, 1, false);
    if (!strcmp(n, "letter-spacing") || !strcmp(n, "word-spacing")) return terms_ok(v, "normal", VT_LEN | VT_PCT, 1, 1, false);
    if (!strcmp(n, "text-indent")) return terms_ok(v, "hanging|each-line", VT_LEN | VT_PCT, 1, 3, false);
    if (!strcmp(n, "outline-offset") || !strcmp(n, "text-underline-offset") || !strcmp(n, "shape-margin"))
        return terms_ok(v, "auto", VT_LEN | VT_PCT, 1, 1, false);
    if (strstr(n, "-width") && strstr(n, "border")) return terms_ok(v, "thin|medium|thick", VT_LEN | VT_NONNEG, 1, !strcmp(n, "border-width") ? 4 : 1, false);
    if (!strcmp(n, "outline-width") || !strcmp(n, "column-rule-width")) return terms_ok(v, "thin|medium|thick", VT_LEN | VT_NONNEG, 1, 1, false);
    if (strstr(n, "radius")) {
        char t[16][64];
        int k = vterms(v, t, 16, NULL), slash = 0, run = 0;
        if (k < 1) return false;
        for (int i = 0; i < k; i++) {
            if (t[i][0] == '/') { if (slash++ || !run) return false; run = 0; continue; }
            if (!typed_tok(t[i], VT_LEN | VT_PCT) || t[i][0] == '-') return false;
            if (++run > (!strcmp(n, "border-radius") ? 4 : 2)) return false;
        }
        return run > 0;
    }
    /* números */
    if (!strcmp(n, "opacity") || !strcmp(n, "fill-opacity") || !strcmp(n, "stroke-opacity") || !strcmp(n, "stop-opacity") || !strcmp(n, "flood-opacity"))
        return terms_ok(v, NULL, VT_NUM | VT_PCT, 1, 1, false);
    if (!strcmp(n, "z-index")) return terms_ok(v, "auto", VT_INT, 1, 1, false);
    if (!strcmp(n, "order")) return terms_ok(v, NULL, VT_INT, 1, 1, false);
    if (!strcmp(n, "flex-grow") || !strcmp(n, "flex-shrink")) return terms_ok(v, NULL, VT_NUM, 1, 1, false) && v[0] != '-';
    if (!strcmp(n, "flex")) return terms_ok(v, "none|auto|content|max-content|min-content|fit-content", VT_NUM | VT_LEN | VT_PCT, 1, 3, false);
    if (!strcmp(n, "tab-size")) return terms_ok(v, NULL, VT_NUM | VT_LEN, 1, 1, false);
    if (!strcmp(n, "-webkit-line-clamp") || !strcmp(n, "column-count")) return terms_ok(v, "none|auto", VT_INT, 1, 1, false);
    if (!strcmp(n, "font-weight")) return terms_ok(v, "normal|bold|bolder|lighter", VT_NUM, 1, 1, false);
    if (!strcmp(n, "aspect-ratio")) {
        char t[16][64];
        int k = vterms(v, t, 16, NULL), nums = 0, autos = 0, slash = 0;
        for (int i = 0; i < k; i++) {
            if (t[i][0] == '/') { if (slash++ || nums != 1) return false; continue; }
            if (!strcasecmp(t[i], "auto")) { autos++; continue; }
            if (!typed_tok(t[i], VT_NUM) || t[i][0] == '-') return false;
            nums++;
        }
        return k > 0 && autos <= 1 && nums <= 2 && (!slash || nums == 2);
    }
    /* tempos e ângulos */
    if (!strcmp(n, "transition-duration") || !strcmp(n, "transition-delay") || !strcmp(n, "animation-duration") || !strcmp(n, "animation-delay"))
        return terms_ok(v, !strcmp(n, "animation-duration") ? "auto" : NULL, VT_TIME, 1, 16, true);
    if (!strcmp(n, "rotate")) return terms_ok(v, "none|x|y|z", VT_ANGLE | VT_NUM, 1, 4, false);
    if (!strcmp(n, "scale")) return terms_ok(v, "none", VT_NUM | VT_PCT, 1, 3, false);
    if (!strcmp(n, "translate")) return terms_ok(v, "none", VT_LEN | VT_PCT, 1, 3, false);
    /* listas de funções */
    if (!strcmp(n, "filter") || !strcmp(n, "backdrop-filter") || !strcmp(n, "-webkit-backdrop-filter"))
        return !strcasecmp(v, "none") || !strncasecmp(v, "url(", 4) ||
               fn_list_ok(v, "blur|brightness|contrast|drop-shadow|grayscale|hue-rotate|invert|opacity|saturate|sepia|url");
    if (!strcmp(n, "transform"))
        return !strcasecmp(v, "none") ||
               fn_list_ok(v, "matrix|matrix3d|translate|translate3d|translatex|translatey|translatez|scale|scale3d|scalex|scaley|scalez|"
                             "rotate|rotate3d|rotatex|rotatey|rotatez|skew|skewx|skewy|perspective");
    if (!strcmp(n, "clip-path"))
        return !strcasecmp(v, "none") || !strncasecmp(v, "url(", 4) ||
               fn_list_ok(v, "inset|circle|ellipse|polygon|path|rect|xywh|shape") ||
               terms_ok(v, "margin-box|border-box|padding-box|content-box|fill-box|stroke-box|view-box", 0, 1, 1, false);
    /* grid: trilhas */
    if (!strcmp(n, "grid-template-columns") || !strcmp(n, "grid-template-rows") || !strcmp(n, "grid-auto-columns") || !strcmp(n, "grid-auto-rows")) {
        if (!strcasecmp(v, "none") || !strcasecmp(v, "subgrid") || !strcasecmp(v, "masonry")) return !strncmp(n, "grid-template", 13);
        char t[16][64];
        int k = vterms(v, t, 16, NULL);
        if (k < 1) return false;
        for (int i = 0; i < k; i++) {
            if (t[i][0] == '[' || !strncasecmp(t[i], "repeat(", 7) || !strncasecmp(t[i], "minmax(", 7) || !strncasecmp(t[i], "fit-content(", 12)) continue;
            if (kw_in(t[i], "auto|min-content|max-content")) continue;
            if (typed_tok(t[i], VT_LEN | VT_PCT | VT_FR)) continue;
            return false;
        }
        return true;
    }
    if (!strcmp(n, "grid-auto-flow")) return terms_ok(v, "row|column|dense", 0, 1, 2, false);
    return true;
}

/* a declaração "nome: valor" é aceita? (propriedade conhecida; cores precisam ser cores) */
bool css_supports_decl(const char *name, int nl, const char *val, int vl) {
    char n[64], v[256];
    while (nl > 0 && isspace(name[nl - 1])) nl--;
    while (nl > 0 && isspace(*name)) name++, nl--;
    while (vl > 0 && isspace(val[vl - 1])) vl--;
    while (vl > 0 && isspace(*val)) val++, vl--;
    if (nl <= 0 || nl >= (int)sizeof n || vl <= 0) return false;
    if (vl >= (int)sizeof v) vl = (int)sizeof v - 1;
    bool custom = nl > 2 && name[0] == '-' && name[1] == '-';
    for (int i = 0; i < nl; i++) n[i] = custom ? name[i] : (char)tolower((u8)name[i]);
    n[nl] = 0;
    memcpy(v, val, (usize)vl);
    v[vl] = 0;
    if (!known_prop(n)) return false;
    if (n[0] == '-' && n[1] == '-') return true;
    if (strstr(v, "!important") || strstr(v, ";")) return false;
    if (strstr(v, "var(") || strstr(v, "env(")) return true;
    static const char *const kw[] = { "inherit", "initial", "unset", "revert", "revert-layer" };
    for (u32 i = 0; i < ARRAY_LEN(kw); i++) if (!strcasecmp(v, kw[i])) return true;
    usize L = strlen(n);
    bool colorp = !strcmp(n, "color") || !strcmp(n, "fill") || !strcmp(n, "stroke") || (L > 6 && !strcmp(n + L - 6, "-color"));
    if (colorp) {
        u32 c;
        if (!strcasecmp(v, "auto") && (!strcmp(n, "accent-color") || !strcmp(n, "caret-color") || !strcmp(n, "scrollbar-color"))) return true;
        return !strcasecmp(v, "currentcolor") || !strcasecmp(v, "transparent") || css_color(v, &c);
    }
    if (!strcmp(n, "display")) {
        static const char *const D[] = { "none", "block", "inline", "inline-block", "flex", "inline-flex", "grid", "inline-grid",
                                         "contents", "table", "table-row", "table-cell", "list-item", "flow-root", "inline-table",
                                         "table-row-group", "table-header-group", "table-footer-group", "table-column",
                                         "table-column-group", "table-caption", "block flex", "inline flex", "block grid",
                                         "inline grid", "math", "ruby", "-webkit-box", "-webkit-inline-box", "block flow-root" };
        for (u32 i = 0; i < ARRAY_LEN(D); i++) if (!strcasecmp(v, D[i])) return true;
        return false;
    }
    if (!strcmp(n, "position")) return !strcasecmp(v, "static") || !strcasecmp(v, "relative") || !strcasecmp(v, "absolute") ||
                                       !strcasecmp(v, "fixed") || !strcasecmp(v, "sticky") || !strcasecmp(v, "-webkit-sticky");
    /* parênteses equilibrados */
    int d = 0;
    for (const char *p = v; *p; p++) { if (*p == '(') d++; else if (*p == ')' && --d < 0) return false; }
    if (d) return false;
    return value_grammar_ok(n, v);
}

static const char *sup_ws(const char *p, const char *e) { while (p < e && isspace(*p)) p++; return p; }
/* fim do grupo de parênteses que abre em p (p aponta para '(') */
static const char *sup_close(const char *p, const char *e) {
    int d = 0;
    char q = 0;
    for (; p < e; p++) {
        if (q) { if (*p == '\\') p++; else if (*p == q) q = 0; continue; }
        if (*p == '"' || *p == '\'') q = *p;
        else if (*p == '(') d++;
        else if (*p == ')' && --d == 0) return p;
    }
    return NULL;
}
static bool sup_kw(const char *p, const char *e, const char *kw) {
    usize l = strlen(kw);
    return (usize)(e - p) > l && !strncasecmp(p, kw, l) && (isspace(p[l]) || p[l] == '(');
}
static bool sup_inparens(const char **pp, const char *e, bool *ok);
static bool sup_condition(const char *p, const char *e, bool *ok) {
    p = sup_ws(p, e);
    if (sup_kw(p, e, "not")) {
        p = sup_ws(p + 3, e);
        bool r = sup_inparens(&p, e, ok);
        if (sup_ws(p, e) != e) *ok = false;
        return !r;
    }
    bool r = sup_inparens(&p, e, ok);
    int mode = 0;   /* 1 and, 2 or */
    for (;;) {
        p = sup_ws(p, e);
        if (p >= e || !*ok) break;
        int m = sup_kw(p, e, "and") ? 1 : sup_kw(p, e, "or") ? 2 : 0;
        if (!m || (mode && m != mode)) { *ok = false; break; }
        mode = m;
        p = sup_ws(p + (m == 1 ? 3 : 2), e);
        bool r2 = sup_inparens(&p, e, ok);
        r = m == 1 ? (r && r2) : (r || r2);
    }
    return r;
}
static bool sup_inparens(const char **pp, const char *e, bool *ok) {
    const char *p = sup_ws(*pp, e);
    /* função: selector(), font-tech(), font-format(); outra função = <general-enclosed> (falso) */
    const char *f = p;
    while (f < e && (isalnum(*f) || *f == '-')) f++;
    if (f > p && f < e && *f == '(') {
        const char *c = sup_close(f, e);
        if (!c) { *ok = false; return false; }
        *pp = c + 1;
        if (f - p == 8 && !strncasecmp(p, "selector", 8)) {
            sheet_t *t = css_sel_compile(f + 1, (int)(c - f - 1));
            if (!t) return false;
            css_free(t);
            return true;
        }
        if (f - p == 11 && !strncasecmp(p, "font-format", 11)) {
            const char *a = sup_ws(f + 1, c);
            return !strncasecmp(a, "woff2", 5) || !strncasecmp(a, "woff", 4) || !strncasecmp(a, "truetype", 8) || !strncasecmp(a, "opentype", 8);
        }
        return false;
    }
    if (p >= e || *p != '(') { *ok = false; return false; }
    const char *c = sup_close(p, e);
    if (!c) { *ok = false; return false; }
    *pp = c + 1;
    const char *a = sup_ws(p + 1, c);
    /* ( condição ) ou ( declaração ) */
    if (a < c && (*a == '(' || sup_kw(a, c, "not") || (sup_kw(a, c, "selector") ))) { bool ok2 = true; bool r = sup_condition(a, c, &ok2); return ok2 && r; }
    const char *colon = NULL;
    int d = 0;
    for (const char *q = a; q < c; q++) { if (*q == '(') d++; else if (*q == ')') d--; else if (*q == ':' && !d) { colon = q; break; } }
    if (!colon) {
        bool ok2 = true;
        bool r = sup_condition(a, c, &ok2);
        return ok2 && r;   /* <general-enclosed>: falso */
    }
    return css_supports_decl(a, (int)(colon - a), colon + 1, (int)(c - colon - 1));
}
static bool supports_cond(const char *p, const char *e) {
    bool ok = true;
    bool r = sup_condition(p, e, &ok);
    return ok && r;
}
bool css_supports(const char *cond) { return cond && supports_cond(cond, cond + strlen(cond)); }

/* ============================================================ @property (CSS Properties and Values API 1, 3) */
static void preg_add(sheet_t *s, const char *name, int nl, const char *init, int il, bool inherits, const char *syn, int synl) {
    if (s->npreg == s->cpreg) {
        int nc = s->cpreg ? s->cpreg * 2 : 16;
        struct preg *np = kmalloc(sizeof(struct preg) * (usize)nc);
        if (!np) return;
        if (s->preg) { memcpy(np, s->preg, sizeof(struct preg) * (usize)s->npreg); kfree(s->preg); }
        s->preg = np;
        s->cpreg = nc;
    }
    struct preg *r = &s->preg[s->npreg++];
    r->name = arena_strndup(&s->a, name, nl);
    r->init = init ? arena_strndup(&s->a, init, il) : NULL;
    r->inherits = inherits;
    /* sintaxe sem as aspas; "*" = universal (NULL) */
    if (synl >= 2 && (syn[0] == '"' || syn[0] == '\'') && syn[synl - 1] == syn[0]) { syn++; synl -= 2; }
    while (synl > 0 && isspace(*syn)) syn++, synl--;
    while (synl > 0 && isspace(syn[synl - 1])) synl--;
    r->syntax = synl == 1 && syn[0] == '*' ? NULL : arena_strndup(&s->a, syn, synl);
    /* o valor inicial precisa casar com a sintaxe e ser independente do contexto (Properties and Values 3.1) */
    if (r->syntax && r->init) {
        lctx_t c = {0};
        c.fs = 16; c.rootfs = 16; c.zoom = 1; c.vw = 0; c.vh = 0;
        const char *iv = reg_value(r, r->init, &c, &s->a);
        if (!iv || strstr(r->init, "em") || strstr(r->init, "var(")) {
            /* em/rem/var() dependem do contexto: a regra é inválida */
            bool rel = false;
            for (const char *q = r->init; *q; q++) if (isdigit(*q) && (!strncmp(q + 1, "em", 2) || !strncmp(q + 1, "rem", 3) || !strncmp(q + 1, "ex", 2) || !strncmp(q + 1, "ch", 2))) rel = true;
            if (!iv || rel || strstr(r->init, "var(")) { s->npreg--; return; }
        }
        r->init = iv;
    }
}

static void property_rule(sheet_t *s, const char *ns, const char *ne, const char *b, const char *e) {
    ns = skip_ws(ns, ne);
    while (ne > ns && isspace(ne[-1])) ne--;
    if (ne - ns < 3 || ns[0] != '-' || ns[1] != '-') return;
    const char *syn = NULL, *ini = NULL;
    int synl = 0, inil = 0, inh = -1;
    /* descritores: syntax, inherits, initial-value */
    const char *p = b;
    while (p < e) {
        p = skip_ws(p, e);
        const char *c = p;
        while (c < e && *c != ':' && *c != ';') c++;
        if (c >= e || *c != ':') { while (p < e && *p != ';') p++; p++; continue; }
        const char *k = p, *ke = c;
        while (ke > k && isspace(ke[-1])) ke--;
        const char *v = skip_ws(c + 1, e), *ve = v;
        char q = 0;
        int d = 0;
        for (; ve < e; ve++) {
            if (q) { if (*ve == q) q = 0; continue; }
            if (*ve == '"' || *ve == '\'') q = *ve;
            else if (*ve == '(') d++;
            else if (*ve == ')') d--;
            else if (*ve == ';' && !d) break;
        }
        p = ve < e ? ve + 1 : e;
        while (ve > v && isspace(ve[-1])) ve--;
        if (ke - k == 6 && !strncasecmp(k, "syntax", 6)) { syn = v; synl = (int)(ve - v); }
        else if (ke - k == 8 && !strncasecmp(k, "inherits", 8)) inh = ve - v == 4 && !strncasecmp(v, "true", 4) ? 1 : ve - v == 5 && !strncasecmp(v, "false", 5) ? 0 : -2;
        else if (ke - k == 13 && !strncasecmp(k, "initial-value", 13)) { ini = v; inil = (int)(ve - v); }
    }
    /* syntax e inherits são obrigatórios; initial-value também, a não ser com a sintaxe universal "*" */
    if (!syn || inh < 0) return;
    bool universal = synl >= 3 && (syn[0] == '"' || syn[0] == '\'') && syn[1] == '*' && syn[2] == syn[0];
    if (!ini && !universal) return;
    preg_add(s, ns, (int)(ne - ns), ini, inil, inh == 1, syn, synl);
}

/* ============================================================ valores tipados de @property (Properties and Values 1, 2.5 e 4) */
static void num_str(char *b, int cap, double v, int dec) {
    char t[48];
    snprintf(t, sizeof t, dec == 6 ? "%.6f" : "%.3f", v);
    int l = (int)strlen(t);
    if (strchr(t, '.')) { while (l > 0 && t[l - 1] == '0') t[--l] = 0; if (l > 0 && t[l - 1] == '.') t[--l] = 0; }
    if (!strcmp(t, "-0")) strcpy(t, "0");
    snprintf(b, (usize)cap, "%s", t);
}

/* ---- calc() avaliado em soma de termos: px (comprimentos absolutos), % e número puro ---- */
typedef struct { double px, pct, num; bool hx, hp, hn; } cterm_t;
static bool calc_sum(const char **pp, lctx_t *c, cterm_t *o, int d);
static void ct_skip(const char **pp) { while (isspace(**pp)) (*pp)++; }
static bool calc_atom(const char **pp, lctx_t *c, cterm_t *o, int d) {
    const char *p = *pp;
    memset(o, 0, sizeof *o);
    ct_skip(&p);
    if (d > 16) return false;
    if (*p == '(') {
        p++;
        if (!calc_sum(&p, c, o, d + 1)) return false;
        ct_skip(&p);
        if (*p != ')') return false;
        *pp = p + 1;
        return true;
    }
    static const char *const FN[] = { "calc(", "-webkit-calc(", "min(", "max(", "clamp(" };
    for (u32 f = 0; f < ARRAY_LEN(FN); f++) {
        usize fl = strlen(FN[f]);
        if (strncasecmp(p, FN[f], fl)) continue;
        p += fl;
        cterm_t a[8];
        int n = 0;
        for (;;) {
            if (n >= 8 || !calc_sum(&p, c, &a[n], d + 1)) return false;
            n++;
            ct_skip(&p);
            if (*p == ',') { p++; continue; }
            if (*p == ')') { p++; break; }
            return false;
        }
        if (f < 2) { if (n != 1) return false; *o = a[0]; *pp = p; return true; }
        /* min/max/clamp: só quando todos os argumentos têm um tipo só e o mesmo */
        for (int i = 0; i < n; i++) {
            int kinds = a[i].hx + a[i].hp + (a[i].hn && !a[i].hx && !a[i].hp);
            if (kinds != 1 || a[i].hx != a[0].hx || a[i].hp != a[0].hp) return false;
        }
        if (f == 4 && n != 3) return false;
        #define CT_V(t) ((t).hx ? (t).px : (t).hp ? (t).pct : (t).num)
        double v = CT_V(a[0]);
        if (f == 2) for (int i = 1; i < n; i++) v = MIN(v, CT_V(a[i]));
        else if (f == 3) for (int i = 1; i < n; i++) v = MAX(v, CT_V(a[i]));
        else v = MAX(CT_V(a[0]), MIN(CT_V(a[1]), CT_V(a[2])));
        #undef CT_V
        *o = a[0];
        if (o->hx) o->px = v; else if (o->hp) o->pct = v; else o->num = v;
        *pp = p;
        return true;
    }
    bool ok;
    const char *s0 = p;
    float v = parse_num(&p, &ok);
    if (!ok || p == s0) return false;
    char un[8];
    int k = 0;
    while ((isalpha(*p) || *p == '%') && k < 7) un[k++] = (char)tolower(*p++);
    if (isalpha(*p)) return false;
    un[k] = 0;
    if (!k) { o->num = v; o->hn = true; }
    else if (!strcmp(un, "%")) { o->pct = v; o->hp = true; }
    else {
        len_t L;
        if (!unit_len(v, un, c, &L) || L.u != U_PX) return false;
        o->px = L.v / (c->zoom > 0 ? c->zoom : 1);
        o->hx = true;
    }
    *pp = p;
    return true;
}
static bool calc_prod(const char **pp, lctx_t *c, cterm_t *o, int d) {
    if (!calc_atom(pp, c, o, d)) return false;
    for (;;) {
        const char *p = *pp;
        ct_skip(&p);
        if (*p != '*' && *p != '/') return true;
        char op = *p++;
        cterm_t b;
        if (!calc_atom(&p, c, &b, d)) return false;
        *pp = p;
        bool bnum = !b.hx && !b.hp, anum = !o->hx && !o->hp;
        if (op == '/') {
            if (!bnum || b.num == 0) return false;
            o->px /= b.num; o->pct /= b.num; o->num /= b.num;
        } else if (bnum) {
            o->px *= b.num; o->pct *= b.num; o->num *= b.num;
        } else if (anum) {
            double k = o->num;
            *o = b;
            o->px *= k; o->pct *= k; o->num *= k;
        } else return false;   /* comprimento × comprimento */
    }
}
static bool calc_sum(const char **pp, lctx_t *c, cterm_t *o, int d) {
    if (!calc_prod(pp, c, o, d)) return false;
    for (;;) {
        const char *p = *pp;
        ct_skip(&p);
        if ((*p != '+' && *p != '-') || !isspace(p[1])) return true;
        int sg = *p == '-' ? -1 : 1;
        p++;
        cterm_t b;
        if (!calc_prod(&p, c, &b, d)) return false;
        *pp = p;
        /* número não soma com dimensão */
        bool an = !o->hx && !o->hp, bn = !b.hx && !b.hp;
        if (an != bn) return false;
        o->px += sg * b.px; o->pct += sg * b.pct; o->num += sg * b.num;
        o->hx |= b.hx; o->hp |= b.hp; o->hn = an && bn;
    }
}
static bool calc_eval(const char **pp, lctx_t *c, cterm_t *o, int d) {
    if (!calc_atom(pp, c, o, d)) return false;   /* a expressão inteira é uma função matemática */
    if (!o->hx && !o->hp) o->hn = true; else o->hn = false;
    return true;
}
static void calc_ser(const cterm_t *r, char *out, int cap) {
    char a1[32], a2[32];
    num_str(a1, sizeof a1, r->pct, 6);
    num_str(a2, sizeof a2, r->px < 0 ? -r->px : r->px, 6);
    if (r->hp && r->hx && r->px != 0) snprintf(out, (usize)cap, "calc(%s%% %c %spx)", a1, r->px < 0 ? '-' : '+', a2);
    else if (r->hp) snprintf(out, (usize)cap, "%s%%", a1);
    else { num_str(a2, sizeof a2, r->px, 6); snprintf(out, (usize)cap, "%spx", a2); }
}

/* um termo contra um componente da sintaxe; escreve o valor calculado em out */
static bool reg_term(const char *ty, int tl, const char *t, lctx_t *c, char *out, int cap) {
    char ty0[32];
    if (tl >= (int)sizeof ty0) return false;
    memcpy(ty0, ty, (usize)tl);
    ty0[tl] = 0;
    const char *u;
    if (ty0[0] != '<') {   /* palavra literal */
        if (strcmp(t, ty0)) return false;
        snprintf(out, (usize)cap, "%s", t);
        return true;
    }
    bool math = is_math_fn(t);
    if (!strcmp(ty0, "<length>") || !strcmp(ty0, "<length-percentage>")) {
        bool lp = ty0[7] == '-';
        if (!math && !typed_tok(t, VT_LEN | (lp ? VT_PCT : 0))) return false;
        if (math) {
            /* calc() simplificado (CSS Values 4, 10.10): termos semelhantes juntos, a porcentagem antes do px */
            cterm_t r;
            const char *q = t;
            if (calc_eval(&q, c, &r, 0) && !*q && !r.hn && (lp || !r.hp)) { calc_ser(&r, out, cap); return true; }
        }
        if (math && lp && strchr(t, '%')) {
            snprintf(out, (usize)cap, "%s", t);
            return true;
        }
        len_t L;
        if (!parse_len(t, c, &L, true)) return false;
        if (L.u == U_PCT) { if (!lp) return false; char nb[32]; num_str(nb, sizeof nb, L.v, 6); snprintf(out, (usize)cap, "%s%%", nb); return true; }
        if (L.u != U_PX) return false;
        char nb[32];
        num_str(nb, sizeof nb, L.v / (c->zoom > 0 ? c->zoom : 1), 6);
        snprintf(out, (usize)cap, "%spx", nb);
        return true;
    }
    if (!strcmp(ty0, "<percentage>")) {
        if (!typed_tok(t, VT_PCT) || math) { if (!math) return false; snprintf(out, (usize)cap, "%s", t); return true; }
        num_tok(t, &u);
        bool ok;
        const char *p = t;
        float v = parse_num(&p, &ok);
        char nb[32];
        num_str(nb, sizeof nb, v, 6);
        snprintf(out, (usize)cap, "%s%%", nb);
        return true;
    }
    if (!strcmp(ty0, "<number>") || !strcmp(ty0, "<integer>")) {
        bool in = ty0[1] == 'i';
        if (math) {
            cterm_t r;
            const char *q = t;
            if (calc_eval(&q, c, &r, 0) && !*q && !r.hx && !r.hp) {
                if (in) snprintf(out, (usize)cap, "%d", (int)(r.num < 0 ? r.num - 0.5 : r.num + 0.5));
                else num_str(out, cap, r.num, 6);
                return true;
            }
            snprintf(out, (usize)cap, "%s", t);
            return true;
        }
        if (!typed_tok(t, in ? VT_INT : VT_NUM)) return false;
        bool ok;
        const char *p = t;
        float v = parse_num(&p, &ok);
        if (in) snprintf(out, (usize)cap, "%d", (int)(v < 0 ? v - 0.5f : v + 0.5f));
        else num_str(out, cap, v, 6);
        return true;
    }
    if (!strcmp(ty0, "<angle>") || !strcmp(ty0, "<time>") || !strcmp(ty0, "<resolution>")) {
        if (math) { snprintf(out, (usize)cap, "%s", t); return true; }
        if (!num_tok(t, &u)) return false;
        bool ok;
        const char *p = t;
        double v = parse_num(&p, &ok);
        const char *su = "deg";
        if (ty0[1] == 'a') {
            if (!strcasecmp(u, "deg")) ;
            else if (!strcasecmp(u, "rad")) v = v * 180.0 / 3.14159265358979;
            else if (!strcasecmp(u, "grad")) v = v * 0.9;
            else if (!strcasecmp(u, "turn")) v = v * 360;
            else if (!*u && v == 0) ;
            else return false;
        } else if (ty0[1] == 't') {
            su = "s";
            if (!strcasecmp(u, "s")) ;
            else if (!strcasecmp(u, "ms")) v = v / 1000;
            else return false;
        } else {
            su = "dppx";
            if (!strcasecmp(u, "dppx") || !strcasecmp(u, "x")) ;
            else if (!strcasecmp(u, "dpi")) v = v / 96;
            else if (!strcasecmp(u, "dpcm")) v = v * 2.54 / 96;
            else return false;
        }
        char nb[32];
        num_str(nb, sizeof nb, v, 6);
        snprintf(out, (usize)cap, "%s%s", nb, su);
        return true;
    }
    if (!strcmp(ty0, "<color>")) {
        u32 col;
        if (!strcasecmp(t, "currentcolor")) { snprintf(out, (usize)cap, "currentcolor"); return true; }
        if (!css_color(t, &col)) return false;
        if (C_A(col) == 255) snprintf(out, (usize)cap, "rgb(%u, %u, %u)", C_R(col), C_G(col), C_B(col));
        else {
            /* alfa: o menor número de casas que volta ao mesmo byte (CSS Color 4, 15.2) */
            char nb[16];
            u32 a2 = (C_A(col) * 100 + 127) / 255;
            if ((a2 * 255 + 50) / 100 == C_A(col)) num_str(nb, sizeof nb, a2 / 100.0, 3);
            else num_str(nb, sizeof nb, C_A(col) / 255.0, 3);
            snprintf(out, (usize)cap, "rgba(%u, %u, %u, %s)", C_R(col), C_G(col), C_B(col), nb);
        }
        return true;
    }
    if (!strcmp(ty0, "<custom-ident>")) {
        if (!isalpha((u8)t[0]) && t[0] != '-' && t[0] != '_' && (u8)t[0] < 0x80) return false;
        if (strchr(t, '(') || kw_in(t, "inherit|initial|unset|default|revert|revert-layer")) return false;
        snprintf(out, (usize)cap, "%s", t);
        return true;
    }
    if (!strcmp(ty0, "<url>")) { if (strncasecmp(t, "url(", 4)) return false; snprintf(out, (usize)cap, "%s", t); return true; }
    if (!strcmp(ty0, "<image>")) {
        if (strncasecmp(t, "url(", 4) && !strstr(t, "gradient(") && strncasecmp(t, "image-set(", 10) && strncasecmp(t, "cross-fade(", 11)) return false;
        snprintf(out, (usize)cap, "%s", t);
        return true;
    }
    if (!strcmp(ty0, "<transform-function>")) {
        if (!fn_list_ok(t, "matrix|matrix3d|translate|translate3d|translatex|translatey|translatez|scale|scale3d|scalex|scaley|scalez|rotate|rotate3d|rotatex|rotatey|rotatez|skew|skewx|skewy|perspective")) return false;
        snprintf(out, (usize)cap, "%s", t);
        return true;
    }
    if (!strcmp(ty0, "<string>")) { if (t[0] != '"' && t[0] != '\'') return false; snprintf(out, (usize)cap, "%s", t); return true; }
    return false;
}

/* valor de uma propriedade registrada no tipo da sua sintaxe; NULL se não casa (inválido no cálculo) */
static const char *reg_value(const struct preg *pr, const char *v, lctx_t *c, arena_t *a) {
    if (!pr || !pr->syntax || !v) return v;
    while (isspace(*v)) v++;
    if (!strcmp(pr->syntax, "<transform-list>")) return !strcasecmp(v, "none") || fn_list_ok(v, "matrix|matrix3d|translate|translate3d|translatex|translatey|translatez|scale|scale3d|scalex|scaley|scalez|rotate|rotate3d|rotatex|rotatey|rotatez|skew|skewx|skewy|perspective") ? v : NULL;
    /* alternativas separadas por | ; cada uma é um tipo com multiplicador opcional (+ lista com espaço, # com vírgula) */
    const char *alt = pr->syntax;
    while (*alt) {
        const char *ae = strchr(alt, '|');
        int al = ae ? (int)(ae - alt) : (int)strlen(alt);
        while (al > 0 && isspace(*alt)) alt++, al--;
        while (al > 0 && isspace(alt[al - 1])) al--;
        char mult = al > 0 && (alt[al - 1] == '+' || alt[al - 1] == '#') ? alt[al - 1] : 0;
        int tl = mult ? al - 1 : al;
        /* divide o valor em termos */
        char t[16][64];
        bool comma = false;
        int n = vterms(v, t, 16, &comma);
        bool ok = n >= 1 && (n == 1 || mult) && (!comma || mult == '#') && (mult != '#' || n == 1 || comma);
        if (mult == '+' && comma) ok = false;
        sbuf_t b = {0};
        for (int i = 0; ok && i < n; i++) {
            char one[128];
            if (t[i][0] == '/') { ok = false; break; }
            if (!reg_term(alt, tl, t[i], c, one, sizeof one)) { ok = false; break; }
            if (i) sb_puts(&b, mult == '#' ? ", " : " ");
            sb_puts(&b, one);
        }
        if (ok) {
            char *r = arena_strndup(a, b.p ? b.p : "", b.len);
            sb_free(&b);
            return r;
        }
        sb_free(&b);
        if (!ae) break;
        alt = ae + 1;
    }
    return NULL;
}

/* variável registrada já resolvida (var() substituído) no nó: tipada, ou o inicial/herdado se não casa */
static const char *reg_resolve(sctx_t *S, const char *name, const char *v) {
    const struct preg *pr = g_preg_sheet && g_preg_sheet->npreg ? preg_find(name, (int)strlen(name)) : NULL;
    if (!pr || !pr->syntax || !v) return v;
    const char *r = reg_value(pr, v, &S->c, &S->scratch);
    return r;   /* NULL: inválido no cálculo; quem chama cai no herdado ou no inicial */
}

/* ============================================================ calc() especificado (CSS Values 4, 10.10 e 10.12)
 * Para o valor que o CSSOM devolve: unidades absolutas em px, as relativas ficam; termos semelhantes juntos;
 * ordem número, %, e as unidades em ordem alfabética. Sem var()/env() e com min/max/clamp só quando resolvem. */
typedef struct { char u[8][8]; double v[8]; int n; } smap_t;
static bool sp_sum(const char **pp, smap_t *o, int d);
static bool sm_add(smap_t *m, const char *u, double v) {
    for (int i = 0; i < m->n; i++) if (!strcmp(m->u[i], u)) { m->v[i] += v; return true; }
    if (m->n >= 8) return false;
    snprintf(m->u[m->n], 8, "%s", u);
    m->v[m->n++] = v;
    return true;
}
static bool sm_isnum(const smap_t *m) { return m->n == 1 && !m->u[0][0]; }
static bool sp_atom(const char **pp, smap_t *o, int d) {
    const char *p = *pp;
    memset(o, 0, sizeof *o);
    while (isspace(*p)) p++;
    if (d > 16) return false;
    if (*p == '(' || !strncasecmp(p, "calc(", 5)) {
        p += *p == '(' ? 1 : 5;
        if (!sp_sum(&p, o, d + 1)) return false;
        while (isspace(*p)) p++;
        if (*p != ')') return false;
        *pp = p + 1;
        return true;
    }
    int fk = !strncasecmp(p, "min(", 4) ? 0 : !strncasecmp(p, "max(", 4) ? 1 : !strncasecmp(p, "clamp(", 6) ? 2 : -1;
    if (fk >= 0) {
        p += fk == 2 ? 6 : 4;
        smap_t a[8];
        int n = 0;
        for (;;) {
            if (n >= 8 || !sp_sum(&p, &a[n], d + 1)) return false;
            n++;
            while (isspace(*p)) p++;
            if (*p == ',') { p++; continue; }
            if (*p == ')') { p++; break; }
            return false;
        }
        if (fk == 2 && n != 3) return false;
        for (int i = 0; i < n; i++) if (a[i].n != 1 || strcmp(a[i].u[0], a[0].u[0])) return false;
        double v = a[fk == 2 ? 1 : 0].v[0];
        if (fk == 0) for (int i = 1; i < n; i++) v = MIN(v, a[i].v[0]);
        else if (fk == 1) for (int i = 1; i < n; i++) v = MAX(v, a[i].v[0]);
        else v = MAX(a[0].v[0], MIN(v, a[2].v[0]));
        *o = a[0];
        o->v[0] = v;
        *pp = p;
        return true;
    }
    bool ok;
    const char *s0 = p;
    float v = parse_num(&p, &ok);
    if (!ok || p == s0) return false;
    char u[8];
    int k = 0;
    while ((isalpha(*p) || *p == '%') && k < 7) u[k++] = (char)tolower(*p++);
    if (isalpha(*p)) return false;
    u[k] = 0;
    double f = 1;
    if (!strcmp(u, "in")) f = 96; else if (!strcmp(u, "cm")) f = 96 / 2.54; else if (!strcmp(u, "mm")) f = 9.6 / 2.54;
    else if (!strcmp(u, "q")) f = 2.4 / 2.54; else if (!strcmp(u, "pt")) f = 4.0 / 3.0; else if (!strcmp(u, "pc")) f = 16;
    if (f != 1 || !strcmp(u, "px")) { strcpy(u, "px"); }
    else if (!strcmp(u, "ms")) { strcpy(u, "s"); f = 0.001; }
    else if (!strcmp(u, "turn")) { strcpy(u, "deg"); f = 360; } else if (!strcmp(u, "grad")) { strcpy(u, "deg"); f = 0.9; }
    else if (!strcmp(u, "rad")) { strcpy(u, "deg"); f = 180 / 3.14159265358979; }
    o->n = 1;
    snprintf(o->u[0], 8, "%s", u);
    o->v[0] = v * f;
    *pp = p;
    return true;
}
static bool sp_prod(const char **pp, smap_t *o, int d) {
    if (!sp_atom(pp, o, d)) return false;
    for (;;) {
        const char *p = *pp;
        while (isspace(*p)) p++;
        if (*p != '*' && *p != '/') return true;
        char op = *p++;
        smap_t b;
        if (!sp_atom(&p, &b, d)) return false;
        *pp = p;
        double k;
        if (op == '/') { if (!sm_isnum(&b) || b.v[0] == 0) return false; k = 1 / b.v[0]; }
        else if (sm_isnum(&b)) k = b.v[0];
        else if (sm_isnum(o)) { k = o->v[0]; *o = b; }
        else return false;
        for (int i = 0; i < o->n; i++) o->v[i] *= k;
    }
}
static bool sp_sum(const char **pp, smap_t *o, int d) {
    if (!sp_prod(pp, o, d)) return false;
    for (;;) {
        const char *p = *pp;
        while (isspace(*p)) p++;
        if ((*p != '+' && *p != '-') || !isspace(p[1])) return true;
        double sg = *p == '-' ? -1 : 1;
        p++;
        smap_t b;
        if (!sp_prod(&p, &b, d)) return false;
        *pp = p;
        for (int i = 0; i < b.n; i++) if (!sm_add(o, b.u[i], sg * b.v[i])) return false;
    }
}
static int sm_rank(const char *u) { return !u[0] ? 0 : !strcmp(u, "%") ? 1 : 2; }
/* reescreve cada calc() de [in, in+len) em out; devolve o tamanho */
int css_calc_spec(const char *in, int len, char *out, int cap) {
    sbuf_t b = {0};
    int i = 0;
    while (i < len) {
        if ((i == 0 || !(isalnum((u8)in[i - 1]) || in[i - 1] == '-')) && len - i > 5 && !strncasecmp(in + i, "calc(", 5)) {
            int lvl = 0, j = i + 4;
            for (; j < len; j++) { if (in[j] == '(') lvl++; else if (in[j] == ')' && --lvl == 0) break; }
            if (j < len) {
                char tmp[512];
                int tl = j + 1 - i;
                if (tl < (int)sizeof tmp) {
                    memcpy(tmp, in + i, (usize)tl);
                    tmp[tl] = 0;
                    const char *q = tmp;
                    smap_t m;
                    if (sp_atom(&q, &m, 0) && !*q && m.n > 0) {
                        /* ordena: número, %, dimensões por unidade */
                        for (int a = 1; a < m.n; a++)
                            for (int c2 = a; c2 > 0; c2--) {
                                int r1 = sm_rank(m.u[c2 - 1]), r2 = sm_rank(m.u[c2]);
                                if (r1 < r2 || (r1 == r2 && strcmp(m.u[c2 - 1], m.u[c2]) <= 0)) break;
                                char tu[8]; double tv = m.v[c2];
                                memcpy(tu, m.u[c2], 8); memcpy(m.u[c2], m.u[c2 - 1], 8); memcpy(m.u[c2 - 1], tu, 8);
                                m.v[c2] = m.v[c2 - 1]; m.v[c2 - 1] = tv;
                            }
                        sb_puts(&b, "calc(");
                        for (int a = 0; a < m.n; a++) {
                            char nb[40];
                            double v = m.v[a];
                            if (a) { sb_puts(&b, v < 0 ? " - " : " + "); if (v < 0) v = -v; }
                            num_str(nb, sizeof nb, v, 6);
                            sb_puts(&b, nb);
                            sb_puts(&b, m.u[a]);
                        }
                        sb_putc(&b, ')');
                        i = j + 1;
                        continue;
                    }
                }
            }
        }
        sb_putn(&b, in + i, 1);
        i++;
    }
    int n = (int)b.len;
    if (n >= cap) n = cap - 1;
    if (n > 0) memcpy(out, b.p, (usize)n);
    out[n < 0 ? 0 : n] = 0;
    sb_free(&b);
    return n;
}
