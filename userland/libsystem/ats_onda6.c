/*
 * mOS libSystem — ATS, parte 2 (onda 6): enumeração de fontes e famílias, nomes, métricas, ativação a partir de
 * memória/arquivo, contêineres, habilitação, gerações e notificações do ATSFont.h. Código original do mOS (MIT).
 *
 * As faces são as do kernel (GUI_FONT): 0..3 (a fonte do sistema) e 32..79 (fontes registradas pelo processo). O
 * ATSFontRef é 0x41000000 | face, como em ats.c. Nomes e métricas saem das tabelas sfnt ('name', 'head', 'hhea',
 * 'OS/2', 'post', 'vhea'), na escala de 1 ponto (unidades / unitsPerEm), como o ATS devolve.
 * A família é o nome tipográfico (nameID 16) ou o de família (nameID 1); o ATSFontFamilyRef é 0x46000000 | índice.
 * Os contêineres: 1 é o das fontes do sistema; cada ativação recebe 0x43000000 | n.
 * Não há servidor de fontes no mOS: as preferências de ativação automática valem para o processo, e a fonte de
 * consultas (ATSCreateFontQueryRunLoopSource) nunca recebe mensagem, porque ninguém as manda.
 */
#include "foundation.h"
#include "sys.h"
#include "libc.h"
#include "../../kernel/include/compat_gui.h"

id objc_retain(id o);
void objc_release(id o);

typedef int OSStatus;
typedef u32 ATSFontRef;
typedef u32 ATSFontFamilyRef;
typedef u32 ATSFontContainerRef;
typedef u32 ATSGeneration;
typedef u32 ATSOptionFlags;
typedef OSStatus (*ats_fam_fn)(ATSFontFamilyRef f, void *ref);
typedef OSStatus (*ats_font_fn)(ATSFontRef f, void *ref);
typedef void (*ats_notif_fn)(void *info, void *ref);
typedef struct { u32 version; u32 selector; union { ATSGeneration ger; ATSFontFamilyRef fam; ats_fam_fn ffam; ats_font_fn ffont; const void *fsref; } f; } ats_filtro_t;
typedef struct {
    u32 version;
    double ascent, descent, leading, avgAdvanceWidth, maxAdvanceWidth, minLeftSideBearing, minRightSideBearing;
    double stemWidth, stemHeight, capHeight, xHeight, italicAngle, underlinePosition, underlineThickness;
} ats_metricas_t;
typedef struct { u8 b[80]; } FSRef;

void *malloc(size_t n);
void *calloc(size_t n, size_t s);
void free(void *p);
int strcasecmp(const char *a, const char *b);
char *strdup(const char *s);
int open(const char *path, int flags, ...);
long read(int fd, void *b, unsigned long n);
int close(int fd);
id CFDataCreate(void *alloc, const u8 *bytes, long n);
id CTFontManagerCreateFontDescriptorFromData(id data);
int FSRefMakePath(const FSRef *ref, u8 *path, u32 max);
u8 CFURLGetFileSystemRepresentation(id url, u8 resolve, u8 *buf, long max);
void *CFRunLoopSourceCreate(void *alloc, long order, void *ctx);

enum {
    noErr_ = 0, paramErr_ = -50, memFullErr_ = -108, fnfErr_ = -43,
    kATSIterationCompleted = -980, kATSInvalidFontFamilyAccess = -981, kATSInvalidFontAccess = -982,
    kATSIterationScopeModified = -983, kATSInvalidFontTableAccess = -984, kATSInvalidFontContainerAccess = -985,
};
#define ATS_TAG 0x41000000u
#define FAM_TAG 0x46000000u
#define CONT_TAG 0x43000000u
#define CONT_SISTEMA 1u
#define OPT_INCLUI_DESABILITADAS (1u << 7)
#define OPT_NAO_NOTIFICA (1u << 7)
#define T_HEAD 0x68656164u
#define T_HHEA 0x68686561u
#define T_VHEA 0x76686561u
#define T_OS2 0x4F532F32u
#define T_POST 0x706F7374u
#define T_NAME 0x6E616D65u
#define T_GLYF 0x676C7966u
#define T_CFF 0x43464620u
#define T_CFF2 0x43464632u

/* ---------------------------------------------------------------- estado das faces */
#define NFACES 80
static struct {
    u8 visto, existe, desabilitada, removida;
    u32 geracao, conteiner;
    char familia[96], completo[128], ps[96];
} g_face[NFACES];
static u32 g_ger = 1;                                /* ATSGetGeneration: sobe a cada mudança no conjunto */
static u32 g_ncont;
static struct { u32 ref; char *caminho; } g_cont[32];

static long tab_len(int face, u32 tag) { long n = SYS5(GUI_FONT, GF_TABLE, face, tag, 0, 0); return n > 0 && n < (16l << 20) ? n : 0; }
static u8 *tab_le(int face, u32 tag, long *n) {
    *n = tab_len(face, tag);
    if (!*n) return 0;
    u8 *b = malloc((size_t)*n);
    if (b && SYS5(GUI_FONT, GF_TABLE, face, tag, b, *n) <= 0) { free(b); b = 0; }
    return b;
}
static u32 r16(const u8 *p) { return (u32)p[0] << 8 | p[1]; }
static int s16(const u8 *p) { return (int)(short)r16(p); }
static u32 r32(const u8 *p) { return (u32)p[0] << 24 | (u32)p[1] << 16 | (u32)p[2] << 8 | p[3]; }
/* registro nameID da tabela 'name' em UTF-8 (Unicode/Windows em UTF-16BE de preferência; Mac Roman ASCII) */
static void nome_sfnt(const u8 *t, long n, u32 quer, char *out, int cap) {
    out[0] = 0;
    if (!t || n < 6) return;
    u32 cont = r16(t + 2), so = r16(t + 4);
    int melhor = 0;
    for (u32 i = 0; i < cont && 6 + (long)(i + 1) * 12 <= n; i++) {
        const u8 *r = t + 6 + i * 12;
        u32 pid = r16(r), eid = r16(r + 2), lid = r16(r + 4), nid = r16(r + 6), len = r16(r + 8), off = r16(r + 10);
        if (nid != quer || (long)so + off + len > n) continue;
        int u16 = pid == 0 || (pid == 3 && eid <= 1);
        int nota = u16 ? (pid == 3 && lid == 0x409 ? 4 : 3) : (pid == 1 && eid == 0 ? 2 : 0);
        if (nota <= melhor) continue;
        const u8 *s = t + so + off;
        int k = 0;
        for (u32 j = 0; j < len && k < cap - 4;) {
            u32 c;
            if (u16) {
                if (j + 1 >= len) break;
                c = r16(s + j); j += 2;
                if (c >= 0xD800 && c < 0xDC00 && j + 1 < len) { u32 d = r16(s + j); if (d >= 0xDC00 && d < 0xE000) { c = 0x10000 + ((c - 0xD800) << 10) + (d - 0xDC00); j += 2; } }
            } else { c = s[j++]; if (c >= 0x80) c = '?'; }
            if (c < 0x80) out[k++] = (char)c;
            else if (c < 0x800) { out[k++] = (char)(0xC0 | c >> 6); out[k++] = (char)(0x80 | (c & 63)); }
            else if (c < 0x10000) { out[k++] = (char)(0xE0 | c >> 12); out[k++] = (char)(0x80 | ((c >> 6) & 63)); out[k++] = (char)(0x80 | (c & 63)); }
            else { out[k++] = (char)(0xF0 | c >> 18); out[k++] = (char)(0x80 | ((c >> 12) & 63)); out[k++] = (char)(0x80 | ((c >> 6) & 63)); out[k++] = (char)(0x80 | (c & 63)); }
        }
        out[k] = 0;
        if (k) melhor = nota;
    }
}
static int eh_face(int f) { return (f >= 0 && f <= 3) || (f >= 32 && f < NFACES); }
static void carrega(int f) {
    if (!eh_face(f) || g_face[f].visto) return;
    g_face[f].visto = 1;
    if (!tab_len(f, T_HEAD)) return;
    g_face[f].existe = 1;
    g_face[f].geracao = g_ger;
    g_face[f].conteiner = f <= 3 ? CONT_SISTEMA : 0;
    long n;
    u8 *t = tab_le(f, T_NAME, &n);
    nome_sfnt(t, n, 16, g_face[f].familia, sizeof g_face[f].familia);
    if (!g_face[f].familia[0]) nome_sfnt(t, n, 1, g_face[f].familia, sizeof g_face[f].familia);
    nome_sfnt(t, n, 4, g_face[f].completo, sizeof g_face[f].completo);
    nome_sfnt(t, n, 6, g_face[f].ps, sizeof g_face[f].ps);
    free(t);
    if (!g_face[f].familia[0]) memcpy(g_face[f].familia, "Untitled", 9);
    if (!g_face[f].completo[0]) memcpy(g_face[f].completo, g_face[f].familia, strlen(g_face[f].familia) + 1);
}
/* as faces registradas mudam com o tempo: as que ainda não existiam são reexaminadas */
static void varre(void) {
    for (int f = 0; f < NFACES; f++) {
        if (!eh_face(f)) continue;
        if (g_face[f].visto && !g_face[f].existe && f >= 32) g_face[f].visto = 0;
        carrega(f);
    }
}
static int face_de(ATSFontRef r) {
    if ((r & 0xFF000000u) != ATS_TAG) return -1;
    int f = (int)(r & 0xFFFFu);
    if (!eh_face(f)) return -1;
    carrega(f);
    return g_face[f].existe && !g_face[f].removida ? f : -1;
}
static int visivel(int f, ATSOptionFlags op) { return g_face[f].existe && !g_face[f].removida && (!g_face[f].desabilitada || (op & OPT_INCLUI_DESABILITADAS)); }

/* famílias: a ordem de primeira aparição entre as faces */
static int familias(const char **nomes, int cap) {
    varre();
    int n = 0;
    for (int f = 0; f < NFACES; f++) {
        if (!g_face[f].existe || g_face[f].removida) continue;
        int j = 0;
        for (; j < n; j++) if (!strcmp(nomes[j], g_face[f].familia)) break;
        if (j == n && n < cap) nomes[n++] = g_face[f].familia;
    }
    return n;
}
static const char *familia_de(ATSFontFamilyRef r) {
    if ((r & 0xFF000000u) != FAM_TAG) return 0;
    const char *nomes[NFACES];
    int n = familias(nomes, NFACES), i = (int)(r & 0xFFFFu) - 1;
    return i >= 0 && i < n ? nomes[i] : 0;
}
static ATSFontFamilyRef ref_familia(const char *nome) {
    const char *nomes[NFACES];
    int n = familias(nomes, NFACES);
    for (int i = 0; i < n; i++) if (!strcasecmp(nomes[i], nome)) return FAM_TAG | (u32)(i + 1);
    return 0;
}

/* ---------------------------------------------------------------- nomes */
static OSStatus devolve_str(const char *s, id *out) {
    if (!out) return paramErr_;
    *out = objc_retain(cx_str(s));
    return noErr_;
}
OSStatus ATSFontGetName(ATSFontRef font, ATSOptionFlags op, id *out) {
    (void)op;
    int f = face_de(font);
    if (f < 0) { if (out) *out = 0; return kATSInvalidFontAccess; }
    return devolve_str(g_face[f].completo, out);
}
OSStatus ATSFontGetPostScriptName(ATSFontRef font, ATSOptionFlags op, id *out) {
    (void)op;
    int f = face_de(font);
    if (f < 0) { if (out) *out = 0; return kATSInvalidFontAccess; }
    return devolve_str(g_face[f].ps[0] ? g_face[f].ps : g_face[f].completo, out);
}
OSStatus ATSFontFamilyGetName(ATSFontFamilyRef fam, ATSOptionFlags op, id *out) {
    (void)op;
    const char *n = familia_de(fam);
    if (!n) { if (out) *out = 0; return kATSInvalidFontFamilyAccess; }
    return devolve_str(n, out);
}
ATSFontFamilyRef ATSFontFamilyFindFromName(id nome, ATSOptionFlags op) {
    (void)op;
    if (!nome || !cx_is_str(nome)) return 0;
    const char *s = cx_cstr(nome);
    ATSFontFamilyRef r = s ? ref_familia(s) : 0;
    if (r) return r;
    ATSFontRef ATSFontFindFromName(id name, u32 options);   /* ats.c: os apelidos do NSFont do mOS */
    int f = face_de(ATSFontFindFromName(nome, 0));
    return f >= 0 ? ref_familia(g_face[f].familia) : 0;
}
/* Str255 do QuickDraw: o primeiro byte é o tamanho */
ATSFontFamilyRef ATSFontFamilyFindFromQuickDrawName(const u8 *pnome) {
    if (!pnome) return 0;
    char c[256];
    memcpy(c, pnome + 1, pnome[0]);
    c[pnome[0]] = 0;
    return ref_familia(c);
}
OSStatus ATSFontFamilyGetQuickDrawName(ATSFontFamilyRef fam, u8 *out) {
    const char *n = familia_de(fam);
    if (!out) return paramErr_;
    if (!n) { out[0] = 0; return kATSInvalidFontFamilyAccess; }
    int k = 0;
    for (const unsigned char *p = (const unsigned char *)n; *p && k < 255; p++) if (*p < 0x80) out[1 + k++] = *p;   /* Mac Roman: só o ASCII passa */
    out[0] = (u8)k;
    return noErr_;
}
u32 ATSFontFamilyGetEncoding(ATSFontFamilyRef fam) { (void)fam; return 0; }   /* kTextEncodingMacRoman: as fontes do mOS são Unicode com nome ASCII */

/* ---------------------------------------------------------------- gerações e habilitação */
ATSGeneration ATSGetGeneration(void) { return g_ger; }
ATSGeneration ATSFontGetGeneration(ATSFontRef font) { int f = face_de(font); return f < 0 ? 0 : g_face[f].geracao; }
ATSGeneration ATSFontFamilyGetGeneration(ATSFontFamilyRef fam) {
    const char *n = familia_de(fam);
    u32 g = 0;
    for (int f = 0; n && f < NFACES; f++) if (g_face[f].existe && !g_face[f].removida && !strcmp(g_face[f].familia, n) && g_face[f].geracao > g) g = g_face[f].geracao;
    return g;
}
u8 ATSFontIsEnabled(ATSFontRef font) { int f = face_de(font); return f >= 0 && !g_face[f].desabilitada; }

/* ---------------------------------------------------------------- notificações */
static struct { ats_notif_fn f; void *ref; u32 op; int uso; } g_notif[16];
OSStatus ATSFontNotificationSubscribe(ats_notif_fn cb, u32 op, void *ref, void **oref) {
    if (!cb) return paramErr_;
    for (int i = 0; i < 16; i++)
        if (!g_notif[i].uso) {
            g_notif[i].f = cb; g_notif[i].ref = ref; g_notif[i].op = op; g_notif[i].uso = 1;
            if (oref) *oref = &g_notif[i];
            return noErr_;
        }
    return memFullErr_;
}
OSStatus ATSFontNotificationUnsubscribe(void *nref) {
    for (int i = 0; i < 16; i++) if (nref == &g_notif[i] && g_notif[i].uso) { g_notif[i].uso = 0; return noErr_; }
    return paramErr_;
}
/* kATSFontNotifyActionFontsChanged (1) / DirectoriesChanged (2): os assinantes do processo recebem na hora */
OSStatus ATSFontNotify(u32 acao, void *info) {
    if (acao != 1 && acao != 2) return paramErr_;
    for (int i = 0; i < 16; i++) if (g_notif[i].uso) g_notif[i].f(info, g_notif[i].ref);
    return noErr_;
}
static void mudou(ATSOptionFlags op) {
    g_ger++;
    if (!(op & OPT_NAO_NOTIFICA)) ATSFontNotify(1, 0);
}
OSStatus ATSFontSetEnabled(ATSFontRef font, ATSOptionFlags op, u8 sim) {
    int f = face_de(font);
    if (f < 0) return kATSInvalidFontAccess;
    if (g_face[f].desabilitada == !sim) return noErr_;
    g_face[f].desabilitada = sim ? 0 : 1;
    g_face[f].geracao = g_ger + 1;
    mudou(op);
    return noErr_;
}

/* ---------------------------------------------------------------- métricas */
static double em(int v, int upem) { return (double)v / (double)upem; }
OSStatus ATSFontGetHorizontalMetrics(ATSFontRef font, ATSOptionFlags op, ats_metricas_t *m) {
    (void)op;
    int f = face_de(font);
    if (f < 0) return kATSInvalidFontAccess;
    if (!m) return paramErr_;
    long nh, nhh, no, np;
    u8 *head = tab_le(f, T_HEAD, &nh), *hhea = tab_le(f, T_HHEA, &nhh), *os2 = tab_le(f, T_OS2, &no), *post = tab_le(f, T_POST, &np);
    OSStatus r = kATSInvalidFontTableAccess;
    if (head && nh >= 54 && hhea && nhh >= 36) {
        int upem = (int)r16(head + 18);
        if (upem <= 0) upem = 1000;
        memset(m, 0, sizeof *m);
        m->ascent = em(s16(hhea + 4), upem);
        m->descent = em(s16(hhea + 6), upem);
        m->leading = em(s16(hhea + 8), upem);
        m->maxAdvanceWidth = em((int)r16(hhea + 10), upem);
        m->minLeftSideBearing = em(s16(hhea + 12), upem);
        m->minRightSideBearing = em(s16(hhea + 14), upem);
        m->avgAdvanceWidth = m->maxAdvanceWidth / 2;
        if (os2 && no >= 4) m->avgAdvanceWidth = em(s16(os2 + 2), upem);
        if (os2 && no >= 90 && r16(os2) >= 2) { m->xHeight = em(s16(os2 + 86), upem); m->capHeight = em(s16(os2 + 88), upem); }
        else { m->capHeight = m->ascent * 0.7; m->xHeight = m->ascent * 0.5; }
        if (post && np >= 12) {
            m->italicAngle = (double)(int)r32(post + 4) / 65536.0;
            m->underlinePosition = em(s16(post + 8), upem);
            m->underlineThickness = em(s16(post + 10), upem);
        }
        r = noErr_;
    }
    free(head); free(hhea); free(os2); free(post);
    return r;
}
OSStatus ATSFontGetVerticalMetrics(ATSFontRef font, ATSOptionFlags op, ats_metricas_t *m) {
    int f = face_de(font);
    if (f < 0) return kATSInvalidFontAccess;
    if (!m) return paramErr_;
    long nh, nv;
    u8 *head = tab_le(f, T_HEAD, &nh), *vhea = tab_le(f, T_VHEA, &nv);
    OSStatus r;
    if (head && nh >= 54 && vhea && nv >= 36) {
        int upem = (int)r16(head + 18);
        if (upem <= 0) upem = 1000;
        memset(m, 0, sizeof *m);
        m->ascent = em(s16(vhea + 4), upem);
        m->descent = em(s16(vhea + 6), upem);
        m->leading = em(s16(vhea + 8), upem);
        m->maxAdvanceWidth = em((int)r16(vhea + 10), upem);
        m->minLeftSideBearing = em(s16(vhea + 12), upem);
        m->minRightSideBearing = em(s16(vhea + 14), upem);
        m->avgAdvanceWidth = m->ascent - m->descent;
        r = noErr_;
    } else {
        /* sem 'vhea': o eixo vertical é sintetizado do horizontal (meio em de cada lado do centro, avanço de 1 em) */
        r = ATSFontGetHorizontalMetrics(font, op, m);
        if (r == noErr_) {
            double h = m->ascent - m->descent;
            m->ascent = m->maxAdvanceWidth / 2; m->descent = -m->ascent; m->leading = 0;
            m->avgAdvanceWidth = h; m->maxAdvanceWidth = h; m->minLeftSideBearing = m->minRightSideBearing = 0;
        }
    }
    free(head); free(vhea);
    return r;
}
/* kATSCubicCurveType (CFF), kATSQuadCurveType (glyf), kATSOtherCurveType */
u16 ATSFontGetNativeCurveType(ATSFontRef font) {
    int f = face_de(font);
    if (f < 0) return 3;
    if (tab_len(f, T_GLYF)) return 2;
    if (tab_len(f, T_CFF) || tab_len(f, T_CFF2)) return 1;
    return 3;
}

/* ---------------------------------------------------------------- iteradores e aplicadores */
typedef struct { int familia; ats_filtro_t filtro; int tem_filtro; ATSOptionFlags op; int pos; u32 ger; } ats_iter_t;
static int passa_fonte(ats_iter_t *it, int f) {
    if (!visivel(f, it->op)) return 0;
    if (!it->tem_filtro) return 1;
    switch (it->filtro.selector) {
    case 3: return g_face[f].geracao == it->filtro.f.ger;
    case 7: { const char *n = familia_de(it->filtro.f.fam); return n && !strcmp(n, g_face[f].familia); }
    case 9: return it->filtro.f.ffont && it->filtro.f.ffont(ATS_TAG | (u32)f, 0) == noErr_;
    default: return 1;
    }
}
static OSStatus iter_init(int familia, const ats_filtro_t *filtro, ATSOptionFlags op, ats_iter_t **saida) {
    if (!saida) return paramErr_;
    ats_iter_t *it = *saida ? *saida : calloc(1, sizeof *it);
    if (!it) return memFullErr_;
    it->familia = familia; it->op = op; it->pos = 0; it->ger = g_ger;
    it->tem_filtro = filtro != 0;
    if (filtro) it->filtro = *filtro;
    *saida = it;
    varre();
    return noErr_;
}
OSStatus ATSFontIteratorCreate(u32 ctx, const ats_filtro_t *filtro, void *ref, ATSOptionFlags op, ats_iter_t **it) {
    (void)ctx; (void)ref;
    if (it) *it = 0;
    return iter_init(0, filtro, op, it);
}
OSStatus ATSFontIteratorReset(u32 ctx, const ats_filtro_t *filtro, void *ref, ATSOptionFlags op, ats_iter_t **it) {
    (void)ctx; (void)ref;
    return iter_init(0, filtro, op, it);
}
OSStatus ATSFontIteratorNext(ats_iter_t *it, ATSFontRef *out) {
    if (!it || it->familia || !out) return paramErr_;
    if (it->ger != g_ger) return kATSIterationScopeModified;
    for (; it->pos < NFACES; it->pos++)
        if (passa_fonte(it, it->pos)) { *out = ATS_TAG | (u32)it->pos++; return noErr_; }
    return kATSIterationCompleted;
}
OSStatus ATSFontIteratorRelease(ats_iter_t **it) { if (!it) return paramErr_; free(*it); *it = 0; return noErr_; }
OSStatus ATSFontFamilyIteratorCreate(u32 ctx, const ats_filtro_t *filtro, void *ref, ATSOptionFlags op, ats_iter_t **it) {
    (void)ctx; (void)ref;
    if (it) *it = 0;
    return iter_init(1, filtro, op, it);
}
OSStatus ATSFontFamilyIteratorReset(u32 ctx, const ats_filtro_t *filtro, void *ref, ATSOptionFlags op, ats_iter_t **it) {
    (void)ctx; (void)ref;
    return iter_init(1, filtro, op, it);
}
OSStatus ATSFontFamilyIteratorNext(ats_iter_t *it, ATSFontFamilyRef *out) {
    if (!it || !it->familia || !out) return paramErr_;
    if (it->ger != g_ger) return kATSIterationScopeModified;
    const char *nomes[NFACES];
    int n = familias(nomes, NFACES);
    for (; it->pos < n; it->pos++) {
        ATSFontFamilyRef r = FAM_TAG | (u32)(it->pos + 1);
        if (it->tem_filtro && it->filtro.selector == 8 && it->filtro.f.ffam && it->filtro.f.ffam(r, 0) != noErr_) continue;
        if (it->tem_filtro && it->filtro.selector == 3 && ATSFontFamilyGetGeneration(r) != it->filtro.f.ger) continue;
        it->pos++;
        *out = r;
        return noErr_;
    }
    return kATSIterationCompleted;
}
OSStatus ATSFontFamilyIteratorRelease(ats_iter_t **it) { return ATSFontIteratorRelease(it); }
OSStatus ATSFontApplyFunction(ats_font_fn fn, void *ref) {
    if (!fn) return paramErr_;
    varre();
    for (int f = 0; f < NFACES; f++) if (visivel(f, 0) && fn(ATS_TAG | (u32)f, ref) != noErr_) break;
    return noErr_;
}
OSStatus ATSFontFamilyApplyFunction(ats_fam_fn fn, void *ref) {
    if (!fn) return paramErr_;
    const char *nomes[NFACES];
    int n = familias(nomes, NFACES);
    for (int i = 0; i < n; i++) if (fn(FAM_TAG | (u32)(i + 1), ref) != noErr_) break;
    return noErr_;
}

/* ---------------------------------------------------------------- ativação e contêineres */
static int face_de_dados(const u8 *b, long n) {
    id data = CFDataCreate(0, b, n);
    id d = data ? CTFontManagerCreateFontDescriptorFromData(data) : 0;
    int fid = -1;
    if (d) {
        id num = MSG(id, d, "objectForKey:", cx_str("mOSFontId"));
        if (num) fid = (int)MSG0(i64, num, "longLongValue");
        objc_release(d);
    }
    objc_release(data);
    return fid >= 32 && fid < NFACES ? fid : -1;
}
static OSStatus ativa(const u8 *b, long n, const char *caminho, ATSOptionFlags op, ATSFontContainerRef *out) {
    if (out) *out = 0;
    if (!b || n <= 0) return paramErr_;
    int f = face_de_dados(b, n);
    if (f < 0) return kATSInvalidFontAccess;
    if (g_ncont >= 32) return memFullErr_;
    ATSFontContainerRef c = CONT_TAG | (g_ncont + 1);
    g_cont[g_ncont].ref = c;
    g_cont[g_ncont].caminho = caminho ? strdup(caminho) : 0;
    g_ncont++;
    g_face[f].visto = 0;
    carrega(f);
    g_face[f].removida = 0;
    g_face[f].desabilitada = (op & (1u << 5)) ? 1 : 0;        /* kATSOptionFlagsActivateDisabled */
    g_face[f].conteiner = c;
    g_face[f].geracao = g_ger + 1;
    mudou(op);
    if (out) *out = c;
    return noErr_;
}
OSStatus ATSFontActivateFromMemory(void *dados, u64 n, u32 ctx, u32 fmt, void *res, ATSOptionFlags op, ATSFontContainerRef *out) {
    (void)ctx; (void)fmt; (void)res;
    return ativa(dados, (long)n, 0, op, out);
}
static u8 *le_arquivo(const char *p, long *n) {
    *n = 0;
    int fd = open(p, 0);
    if (fd < 0) return 0;
    long cap = 1 << 20, k = 0;
    u8 *b = malloc((size_t)cap);
    while (b) {
        long r = read(fd, b + k, (unsigned long)(cap - k));
        if (r <= 0) break;
        k += r;
        if (k == cap) {
            if (cap >= (16l << 20)) break;
            u8 *nb = malloc((size_t)cap * 2);
            if (!nb) break;
            memcpy(nb, b, (size_t)k); free(b); b = nb; cap *= 2;
        }
    }
    close(fd);
    *n = k;
    if (!k) { free(b); return 0; }
    return b;
}
OSStatus ATSFontActivateFromFileReference(const FSRef *ref, u32 ctx, u32 fmt, void *rc, ATSOptionFlags op, ATSFontContainerRef *out) {
    (void)ctx; (void)fmt; (void)rc;
    u8 p[1024];
    if (out) *out = 0;
    if (!ref || FSRefMakePath(ref, p, sizeof p) != 0) return fnfErr_;
    long n;
    u8 *b = le_arquivo((const char *)p, &n);
    if (!b) return fnfErr_;
    OSStatus r = ativa(b, n, (const char *)p, op, out);
    free(b);
    return r;
}
OSStatus ATSFontDeactivate(ATSFontContainerRef c, void *rc, ATSOptionFlags op) {
    (void)rc;
    if ((c & 0xFF000000u) != CONT_TAG) return kATSInvalidFontContainerAccess;    /* o contêiner do sistema não sai */
    int achou = 0;
    for (int f = 32; f < NFACES; f++) if (g_face[f].existe && g_face[f].conteiner == c && !g_face[f].removida) { g_face[f].removida = 1; achou = 1; }
    for (u32 i = 0; i < g_ncont; i++) if (g_cont[i].ref == c) { free(g_cont[i].caminho); g_cont[i].caminho = 0; g_cont[i].ref = 0; }
    if (!achou) return kATSInvalidFontContainerAccess;
    mudou(op);
    return noErr_;
}
OSStatus ATSFontGetContainer(ATSFontRef font, ATSOptionFlags op, ATSFontContainerRef *out) {
    (void)op;
    int f = face_de(font);
    if (!out) return paramErr_;
    if (f < 0) { *out = 0; return kATSInvalidFontAccess; }
    *out = g_face[f].conteiner ? g_face[f].conteiner : (CONT_TAG | 0x8000u | (u32)f);   /* registrada fora do ATS: um contêiner próprio */
    return noErr_;
}
OSStatus ATSFontFindFromContainer(ATSFontContainerRef c, ATSOptionFlags op, u64 cap, ATSFontRef *arr, u64 *n) {
    varre();
    u64 k = 0, total = 0;
    for (int f = 0; f < NFACES; f++) {
        if (!visivel(f, op)) continue;
        u32 fc = g_face[f].conteiner ? g_face[f].conteiner : (CONT_TAG | 0x8000u | (u32)f);
        if (fc != c) continue;
        total++;
        if (arr && k < cap) arr[k++] = ATS_TAG | (u32)f;
    }
    if (n) *n = arr ? k : total;
    return total ? noErr_ : kATSInvalidFontContainerAccess;
}
OSStatus ATSFontGetContainerFromFileReference(const FSRef *ref, u32 ctx, ATSOptionFlags op, ATSFontContainerRef *out) {
    (void)ctx; (void)op;
    u8 p[1024];
    if (!out) return paramErr_;
    *out = 0;
    if (!ref || FSRefMakePath(ref, p, sizeof p) != 0) return fnfErr_;
    for (u32 i = 0; i < g_ncont; i++)
        if (g_cont[i].ref && g_cont[i].caminho && !strcmp(g_cont[i].caminho, (const char *)p)) { *out = g_cont[i].ref; return noErr_; }
    return kATSInvalidFontContainerAccess;
}

/* ---------------------------------------------------------------- ativação automática (preferência do processo) */
static u32 g_auto_global = 2;                         /* kATSFontAutoActivationEnabled, o padrão do sistema */
static struct { char *app; u32 val; } g_auto_app[16];
OSStatus ATSFontSetGlobalAutoActivationSetting(u32 v) {
    if (v > 4 || v == 3) return paramErr_;
    g_auto_global = v == 0 ? 2 : v;
    return noErr_;
}
u32 ATSFontGetGlobalAutoActivationSetting(void) { return g_auto_global; }
static int caminho_url(id url, char *b, long cap) { return url && CFURLGetFileSystemRepresentation(url, 1, (u8 *)b, cap) ? 0 : -1; }
OSStatus ATSFontSetAutoActivationSettingForApplication(u32 v, id url) {
    if (v > 4 || v == 3) return paramErr_;
    char p[1024];
    if (caminho_url(url, p, sizeof p)) return paramErr_;
    int livre = -1;
    for (int i = 0; i < 16; i++) {
        if (g_auto_app[i].app && !strcmp(g_auto_app[i].app, p)) {
            if (v == 0) { free(g_auto_app[i].app); g_auto_app[i].app = 0; }     /* Default limpa a preferência do app */
            else g_auto_app[i].val = v;
            return noErr_;
        }
        if (!g_auto_app[i].app && livre < 0) livre = i;
    }
    if (v == 0) return noErr_;
    if (livre < 0) return memFullErr_;
    g_auto_app[livre].app = strdup(p);
    g_auto_app[livre].val = v;
    return noErr_;
}
u32 ATSFontGetAutoActivationSettingForApplication(id url) {
    char p[1024];
    if (caminho_url(url, p, sizeof p)) return 0;
    for (int i = 0; i < 16; i++) if (g_auto_app[i].app && !strcmp(g_auto_app[i].app, p)) return g_auto_app[i].val;
    return 0;                                         /* kATSFontAutoActivationDefault: segue a global */
}
/* fonte de run loop para as consultas do servidor de fontes: válida, mas sem servidor ninguém a sinaliza */
typedef struct { long version; void *info; const void *(*retain)(const void *); void (*release)(const void *);
                 id (*desc)(const void *); u8 (*equal)(const void *, const void *); unsigned long (*hash)(const void *);
                 void (*schedule)(void *, void *, id); void (*cancel)(void *, void *, id); void (*perform)(void *); } rl_ctx0_t;
typedef struct { long version; void *info; const void *(*retain)(const void *); void (*release)(const void *); id (*desc)(const void *); } ats_qctx_t;
static void consulta_perform(void *info) { (void)info; }
void *ATSCreateFontQueryRunLoopSource(long ordem_consulta, long ordem_fonte, void *callout, const ats_qctx_t *ctx) {
    (void)ordem_consulta;
    if (!callout) return 0;
    rl_ctx0_t c;
    memset(&c, 0, sizeof c);
    c.info = ctx ? ctx->info : 0;
    c.perform = consulta_perform;
    return CFRunLoopSourceCreate(0, ordem_fonte, &c);
}
