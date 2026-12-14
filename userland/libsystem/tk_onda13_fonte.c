/*
 * mOS libSystem — Tk 8.5 (onda 13): fontes sobre o CoreText do libSystem.
 *   Descrição de fonte (nome de fonte nomeada, "família ?tamanho? ?estilos?", XLFD e lista de opções),
 *   cache de Tk_Font, métricas, medição e desenho de texto (os glifos do CTFontDrawGlyphs num contexto
 *   só de alfa, compostos com a cor do GC e o recorte do drawable), layouts de texto com quebra de linha
 *   e tabulação, fontes nomeadas e o comando "font".
 *   Métricas: ascent = max(arredondado(ascender + leading), piso do topo da caixa de "ÅÉÇ") e
 *   descent = arredondado(descender); a regra reproduz as métricas do Tk 8.5 do macOS medidas para
 *   Helvetica 12/13, Courier 12, Times New Roman 14 bold italic, a fonte do sistema 13 e Menlo 11.
 */
#include "tk_onda13_int.h"

/* ---- CoreText / CoreFoundation / CoreGraphics do libSystem */
void *CTFontCreateWithName(void *name, double size, const void *matrix);
void *CTFontCreateUIFontForLanguage(unsigned type, double size, void *lang);
void *CTFontCreateCopyWithSymbolicTraits(void *f, double size, const void *matrix, unsigned value, unsigned mask);
unsigned CTFontGetSymbolicTraits(void *f);
void *CTFontCopyFamilyName(void *f);
void *CTFontManagerCopyAvailableFontFamilyNames(void);
double CTFontGetAscent(void *f);
double CTFontGetDescent(void *f);
double CTFontGetLeading(void *f);
double CTFontGetUnderlinePosition(void *f);
double CTFontGetUnderlineThickness(void *f);
unsigned char CTFontGetGlyphsForCharacters(void *f, const unsigned short *chars, unsigned short *glyphs, long n);
double CTFontGetAdvancesForGlyphs(void *f, int orientation, const unsigned short *glyphs, mos_tk13_sz *adv, long n);
mos_tk13_rect CTFontGetBoundingRectsForGlyphs(void *f, int orientation, const unsigned short *glyphs, mos_tk13_rect *r,
                                              long n);
void CTFontDrawGlyphs(void *f, const unsigned short *glyphs, const mos_tk13_pt *pos, size_t n, void *ctx);
void *CGBitmapContextCreate(void *data, size_t w, size_t h, size_t bpc, size_t bpr, void *space, unsigned info);
void *CGBitmapContextGetData(void *c);
void CGContextRelease(void *c);
void CGContextSetRGBFillColor(void *c, double r, double g, double b, double a);
void *CFStringCreateWithCString(void *alloc, const char *s, unsigned enc);
unsigned char CFStringGetCString(void *s, char *buf, long cap, unsigned enc);
long CFArrayGetCount(void *a);
void *CFArrayGetValueAtIndex(void *a, long i);
void CFRelease(const void *o);
#define CF_UTF8 0x08000100u
#define CT_NEGRITO 2u
#define CT_ITALICO 1u
#define CG_SO_ALFA 7u

#define SISTEMA ".AppleSystemUIFont"
#define TAM_PADRAO 13

/* ================================================================ atributos */
struct TkFontAttributes {
    Tk_Uid family;
    int size;                       /* pontos (> 0), pixels (< 0), 0 = padrão */
    int weight, slant, underline, overstrike;
};
enum { PESO_NORMAL = 0, PESO_NEGRITO = 1, INCL_ROMANA = 0, INCL_ITALICA = 1 };
typedef struct nomeada {
    TkFontAttributes fa;
    int refs;                       /* fontes do cache que usam o nome */
    int apagada;
} nomeada;
typedef struct TkFontInfo TkFontInfo;
struct TkFontInfo {
    Tcl_HashTable nomes;
    TkMainInfo *main;
    int prox_auto;
};
static void fa_padrao(TkFontAttributes *fa) {
    memset(fa, 0, sizeof *fa);
}

static double escala(Tk_Window tkwin) {
    Screen *s = Tk_Screen(tkwin);
    if (!s || WidthMMOfScreen(s) <= 0) return 1.0;
    return (double)WidthOfScreen(s) * 25.4 / ((double)WidthMMOfScreen(s) * 72.0);
}
static double px_de(Tk_Window tkwin, int size) {
    if (size == 0) size = TAM_PADRAO;
    return size > 0 ? size * escala(tkwin) : -size;
}

/* ================================================================ famílias */
static int igual_sem_caixa(const char *a, const char *b) { return strcasecmp(a, b) == 0; }
static void *cfstr(const char *s) { return CFStringCreateWithCString(0, s, CF_UTF8); }
static void nome_cf(void *s, char *buf, int cap) {
    buf[0] = 0;
    if (s) CFStringGetCString(s, buf, cap, CF_UTF8);
}
/* lista das famílias que o CoreText do mOS desenha, com a do sistema primeiro */
static int familias(char nomes[][64], int max) {
    int n = 0;
    snprintf(nomes[n++], 64, "%s", SISTEMA);
    void *a = CTFontManagerCopyAvailableFontFamilyNames();
    if (a) {
        long k = CFArrayGetCount(a);
        for (long i = 0; i < k && n < max; i++) {
            nome_cf(CFArrayGetValueAtIndex(a, i), nomes[n], 64);
            if (nomes[n][0]) n++;
        }
        CFRelease(a);
    }
    return n;
}
/* família disponível com a grafia do sistema; famílias monoespaçadas ausentes caem na Menlo */
static const char *familia_real(const char *pedida) {
    static char nomes[32][64];
    int n = familias(nomes, 32);
    if (pedida && *pedida) {
        for (int i = 0; i < n; i++)
            if (igual_sem_caixa(pedida, nomes[i])) return nomes[i];
        static const char *const mono[] = {"courier", "courier new", "monaco", "andale mono", "lucida console",
                                           "consolas", "dejavu sans mono", "liberation mono", 0};
        for (int i = 0; mono[i]; i++)
            if (igual_sem_caixa(pedida, mono[i]))
                for (int j = 0; j < n; j++)
                    if (igual_sem_caixa(nomes[j], "Menlo")) return nomes[j];
    }
    return SISTEMA;
}
void *mos_tk13_ct_fonte(const char *familia, double px, int negrito, int italico) {
    void *f;
    if (!familia || !strcmp(familia, SISTEMA)) f = CTFontCreateUIFontForLanguage(0, px, 0);
    else {
        void *s = cfstr(familia);
        f = CTFontCreateWithName(s, px, 0);
        if (s) CFRelease(s);
    }
    if (f && (negrito || italico)) {
        unsigned v = (negrito ? CT_NEGRITO : 0) | (italico ? CT_ITALICO : 0);
        void *g = CTFontCreateCopyWithSymbolicTraits(f, px, 0, v, CT_NEGRITO | CT_ITALICO);
        if (g) {
            CFRelease(f);
            f = g;
        }
    }
    return f;
}
void mos_tk13_ct_metricas(void *ct, double *asc, double *desc, double *lead) {
    *asc = ct ? CTFontGetAscent(ct) : 0;
    *desc = ct ? CTFontGetDescent(ct) : 0;
    *lead = ct ? CTFontGetLeading(ct) : 0;
}
double mos_tk13_ct_avanco(void *ct, const unsigned short *u, int n, double *avancos) {
    if (!ct || n <= 0) return 0;
    unsigned short gl[256];
    mos_tk13_sz adv[256];
    double total = 0;
    for (int ini = 0; ini < n; ini += 256) {
        int k = n - ini < 256 ? n - ini : 256;
        memset(gl, 0, sizeof gl);
        CTFontGetGlyphsForCharacters(ct, u + ini, gl, k);
        CTFontGetAdvancesForGlyphs(ct, 0, gl, adv, k);
        for (int i = 0; i < k; i++) {
            if (avancos) avancos[ini + i] = adv[i].w;
            total += adv[i].w;
        }
    }
    return total;
}

/* ================================================================ fontes */
#define FT(f) ((mos_tk13_fonte *)(f))
static void carrega(mos_tk13_fonte *f, Tk_Window tkwin, const TkFontAttributes *fa) {
    const char *fam = familia_real(fa->family);
    free(f->familia);
    f->familia = mos_tk13_strdup(fam);
    f->tamanho = fa->size ? fa->size : TAM_PADRAO;
    f->peso = fa->weight;
    f->inclinacao = fa->slant;
    f->sublinhado = fa->underline;
    f->riscado = fa->overstrike;
    f->px = px_de(tkwin, fa->size);
    if (f->ct) CFRelease(f->ct);
    f->ct = mos_tk13_ct_fonte(fam, f->px, fa->weight == PESO_NEGRITO, fa->slant == INCL_ITALICA);
    double asc, desc, lead;
    mos_tk13_ct_metricas(f->ct, &asc, &desc, &lead);
    int a = (int)floor(asc + lead + 0.5);
    static const unsigned short acentos[3] = {0xC5, 0xC9, 0xC7};
    unsigned short gl[3] = {0, 0, 0};
    if (f->ct && CTFontGetGlyphsForCharacters(f->ct, acentos, gl, 3)) {
        mos_tk13_rect r = CTFontGetBoundingRectsForGlyphs(f->ct, 0, gl, 0, 3);
        int topo = (int)floor(r.o.y + r.s.h);
        if (topo > a) a = topo;
    }
    f->ascent = a;
    f->descent = (int)floor(desc + 0.5);
    f->linespace = f->ascent + f->descent;
    unsigned short u[128];
    double av[128];
    for (int i = 0; i < 128; i++) u[i] = (unsigned short)(i < 32 ? ' ' : i);
    mos_tk13_ct_avanco(f->ct, u, 128, av);
    double soma = 0;
    for (int i = 0; i < 128; i++) {
        f->larguras[i] = (unsigned short)floor(av[i] + 0.5);
        if (i >= 32 && i < 127) soma += av[i];
    }
    f->largura_media = (int)floor(soma / 95 + 0.5);
    f->fixa = f->larguras['i'] == f->larguras['m'] && f->larguras['i'] == f->larguras['W'];
}
static TkFontInfo *info_de(Tk_Window tkwin) {
    TkMainInfo *m = TKW(tkwin)->mainPtr;
    if (!m) return 0;
    if (!m->fontInfoPtr) TkFontPkgInit(m);
    return m->fontInfoPtr;
}
static nomeada *acha_nomeada(TkFontInfo *fi, const char *nome) {
    if (!fi) return 0;
    Tcl_HashEntry *e = Tcl_FindHashEntry(&fi->nomes, nome);
    if (!e) return 0;
    nomeada *n = Tcl_GetHashValue(e);
    return n->apagada ? 0 : n;
}
static int estilo(const char *s, TkFontAttributes *fa) {
    if (!strcmp(s, "normal")) fa->weight = PESO_NORMAL;
    else if (!strcmp(s, "bold")) fa->weight = PESO_NEGRITO;
    else if (!strcmp(s, "roman")) fa->slant = INCL_ROMANA;
    else if (!strcmp(s, "italic")) fa->slant = INCL_ITALICA;
    else if (!strcmp(s, "underline")) fa->underline = 1;
    else if (!strcmp(s, "overstrike")) fa->overstrike = 1;
    else return 0;
    return 1;
}
static const char *const opcoes_fonte[] = {"-family", "-size", "-weight", "-slant", "-underline", "-overstrike", 0};
static int erro_opcao(Tcl_Interp *interp, const char *o) {
    if (interp)
        mos_tk13_erro(interp, "bad option \"%s\": must be -family, -size, -weight, -slant, -underline, or -overstrike", o);
    return TCL_ERROR;
}
static int indice_opcao(const char *o) {
    size_t n = strlen(o);
    int achou = -1, k = 0;
    for (int i = 0; opcoes_fonte[i]; i++)
        if (n > 1 && !strncmp(o, opcoes_fonte[i], n)) {
            if (strlen(opcoes_fonte[i]) == n) return i;
            achou = i;
            k++;
        }
    return k == 1 ? achou : -1;
}
/* aplica pares "-opção valor" */
static int aplica_opcoes(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], TkFontAttributes *fa) {
    for (int i = 0; i < objc; i += 2) {
        const char *o = Tcl_GetString(objv[i]);
        int k = indice_opcao(o);
        if (k < 0) return erro_opcao(interp, o);
        if (i + 1 >= objc) {
            if (interp) mos_tk13_erro(interp, "value for \"%s\" option missing", o);
            return TCL_ERROR;
        }
        const char *v = Tcl_GetString(objv[i + 1]);
        int n;
        switch (k) {
        case 0: fa->family = Tk_GetUid(v); break;
        case 1:
            if (Tcl_GetIntFromObj(interp, objv[i + 1], &n) != TCL_OK) return TCL_ERROR;
            fa->size = n;
            break;
        case 2:
            if (!strcmp(v, "normal")) fa->weight = PESO_NORMAL;
            else if (!strcmp(v, "bold")) fa->weight = PESO_NEGRITO;
            else {
                if (interp) mos_tk13_erro(interp, "bad -weight value \"%s\": must be normal, or bold", v);
                return TCL_ERROR;
            }
            break;
        case 3:
            if (!strcmp(v, "roman")) fa->slant = INCL_ROMANA;
            else if (!strcmp(v, "italic")) fa->slant = INCL_ITALICA;
            else {
                if (interp) mos_tk13_erro(interp, "bad -slant value \"%s\": must be roman, or italic", v);
                return TCL_ERROR;
            }
            break;
        case 4:
        case 5:
            if (Tcl_GetBooleanFromObj(interp, objv[i + 1], &n) != TCL_OK) return TCL_ERROR;
            if (k == 4) fa->underline = n;
            else fa->overstrike = n;
            break;
        }
    }
    return TCL_OK;
}
/* XLFD: -fundição-família-peso-inclinação-largura-estilo-pixels-pontos-resx-resy-espaço-média-registro-codificação */
static int parse_xlfd(const char *s, TkFontAttributes *fa) {
    char campos[14][64];
    int n = 0;
    const char *p = s + 1;
    while (n < 14) {
        const char *f = strchr(p, '-');
        size_t k = f ? (size_t)(f - p) : strlen(p);
        if (k > 63) k = 63;
        memcpy(campos[n], p, k);
        campos[n][k] = 0;
        n++;
        if (!f) break;
        p = f + 1;
    }
    if (n < 2) return 0;
    fa_padrao(fa);
    if (strcmp(campos[1], "*") && campos[1][0]) fa->family = Tk_GetUid(familia_real(campos[1]));
    if (n > 2) {
        if (!strcasecmp(campos[2], "bold") || !strcasecmp(campos[2], "demibold") || !strcasecmp(campos[2], "black")
            || !strcasecmp(campos[2], "heavy"))
            fa->weight = PESO_NEGRITO;
    }
    if (n > 3 && (!strcasecmp(campos[3], "i") || !strcasecmp(campos[3], "o"))) fa->slant = INCL_ITALICA;
    if (n > 6 && strcmp(campos[6], "*") && campos[6][0]) fa->size = -(int)strtol(campos[6], 0, 10);
    else if (n > 7 && strcmp(campos[7], "*") && campos[7][0]) fa->size = (int)(strtol(campos[7], 0, 10) / 10);
    return 1;
}
/* descrição -> atributos; *nome recebe a fonte nomeada se for o caso */
static int parse_descricao(Tcl_Interp *interp, Tk_Window tkwin, const char *desc, TkFontAttributes *fa,
                           nomeada **nm) {
    *nm = 0;
    fa_padrao(fa);
    nomeada *n = acha_nomeada(info_de(tkwin), desc);
    if (n) {
        *fa = n->fa;
        *nm = n;
        return TCL_OK;
    }
    if (!strcmp(desc, "system") || !strcmp(desc, "application") || !strcmp(desc, "menu")) return TCL_OK;
    if (desc[0] == '-') {
        if (desc[1] != '*') {
            int objc;
            Tcl_Obj **objv;
            Tcl_Obj *l = Tcl_NewStringObj(desc, -1);
            Tcl_IncrRefCount(l);
            int r = Tcl_ListObjGetElements(0, l, &objc, &objv);
            if (r == TCL_OK && objc >= 1 && indice_opcao(Tcl_GetString(objv[0])) >= 0) {
                r = aplica_opcoes(interp, objc, objv, fa);
                Tcl_DecrRefCount(l);
                return r;
            }
            Tcl_DecrRefCount(l);
        }
        if (parse_xlfd(desc, fa)) return TCL_OK;
    }
    int objc;
    const char **argv;
    if (Tcl_SplitList(0, desc, &objc, &argv) != TCL_OK || objc < 1) {
        if (objc >= 0 && argv && objc == 0) Tcl_Free((char *)argv);
        if (interp) mos_tk13_erro(interp, "font \"%s\" doesn't exist", desc);
        return TCL_ERROR;
    }
    fa->family = argv[0][0] ? Tk_GetUid(argv[0]) : 0;
    if (objc > 1) {
        char *fim;
        long v = strtol(argv[1], &fim, 0);
        if (fim == argv[1] || *fim) {
            if (interp) mos_tk13_erro(interp, "expected integer but got \"%s\"", argv[1]);
            Tcl_Free((char *)argv);
            return TCL_ERROR;
        }
        fa->size = (int)v;
    }
    for (int i = 2; i < objc; i++) {
        int k;
        const char **sv;
        if (Tcl_SplitList(0, argv[i], &k, &sv) != TCL_OK) k = 0, sv = 0;
        for (int j = 0; j < k; j++)
            if (!estilo(sv[j], fa)) {
                if (interp) mos_tk13_erro(interp, "unknown font style \"%s\"", sv[j]);
                Tcl_Free((char *)sv);
                Tcl_Free((char *)argv);
                return TCL_ERROR;
            }
        if (sv) Tcl_Free((char *)sv);
    }
    Tcl_Free((char *)argv);
    return TCL_OK;
}
static Tk_Font cria(Tk_Window tkwin, const char *nome, const TkFontAttributes *fa, nomeada *nm) {
    mos_tk13_fonte *f = mos_tk13_alloc(sizeof *f);
    f->refs = 1;
    f->nome = mos_tk13_strdup(nome);
    carrega(f, tkwin, fa);
    if (nm) nm->refs++;
    f->prox = mos_tk13_g.fontes;
    mos_tk13_g.fontes = f;
    return (Tk_Font)f;
}
Tk_Font Tk_GetFont(Tcl_Interp *interp, Tk_Window tkwin, const char *str) {
    for (mos_tk13_fonte *f = mos_tk13_g.fontes; f; f = f->prox)
        if (!strcmp(f->nome, str)) {
            f->refs++;
            return (Tk_Font)f;
        }
    TkFontAttributes fa;
    nomeada *nm;
    if (parse_descricao(interp, tkwin, str, &fa, &nm) != TCL_OK) return 0;
    return cria(tkwin, str, &fa, nm);
}
Tk_Font Tk_AllocFontFromObj(Tcl_Interp *interp, Tk_Window tkwin, Tcl_Obj *objPtr) {
    return Tk_GetFont(interp, tkwin, Tcl_GetString(objPtr));
}
Tk_Font Tk_GetFontFromObj(Tk_Window tkwin, Tcl_Obj *objPtr) {
    (void)tkwin;
    const char *s = Tcl_GetString(objPtr);
    for (mos_tk13_fonte *f = mos_tk13_g.fontes; f; f = f->prox)
        if (!strcmp(f->nome, s)) return (Tk_Font)f;
    return 0;
}
void Tk_FreeFont(Tk_Font tkfont) {
    if (!tkfont) return;
    for (mos_tk13_fonte **pp = &mos_tk13_g.fontes; *pp; pp = &(*pp)->prox)
        if (*pp == FT(tkfont)) {
            mos_tk13_fonte *f = *pp;
            if (--f->refs > 0) return;
            *pp = f->prox;
            if (f->ct) CFRelease(f->ct);
            free(f->nome);
            free(f->familia);
            free(f);
            return;
        }
    Tcl_Panic("Tk_FreeFont received unknown font argument");
}
void Tk_FreeFontFromObj(Tk_Window tkwin, Tcl_Obj *objPtr) { Tk_FreeFont(Tk_GetFontFromObj(tkwin, objPtr)); }
const char *Tk_NameOfFont(Tk_Font font) { return FT(font)->nome; }
Font Tk_FontId(Tk_Font font) { return (Font)(uintptr_t)font; }
void Tk_GetFontMetrics(Tk_Font font, Tk_FontMetrics *fmPtr) {
    fmPtr->ascent = FT(font)->ascent;
    fmPtr->descent = FT(font)->descent;
    fmPtr->linespace = FT(font)->linespace;
}
static int sublinha_pos(mos_tk13_fonte *f, int *alt) {
    double p = f->ct ? -CTFontGetUnderlinePosition(f->ct) : 1, t = f->ct ? CTFontGetUnderlineThickness(f->ct) : 1;
    int pos = (int)floor(p + 0.5), h = (int)floor(t + 0.5);
    if (pos < 1) pos = 1;
    if (h < 1) h = 1;
    if (alt) *alt = h;
    return pos;
}

/* ================================================================ medição */
static int utf16(const char *s, int nbytes, unsigned short *u, int cap, int *offs) {
    int n = 0, i = 0;
    while (i < nbytes && n < cap) {
        Tcl_UniChar c;
        int k = Tcl_UtfToUniChar(s + i, &c);
        if (k <= 0) k = 1;
        if (offs) offs[n] = i;
        u[n++] = c;
        i += k;
    }
    if (offs) offs[n] = i;
    return n;
}
static double avanco_char(mos_tk13_fonte *f, unsigned short c) {
    if (c < 128) return f->larguras[c < 32 ? ' ' : c];
    double a;
    mos_tk13_ct_avanco(f->ct, &c, 1, &a);
    return a;
}
int Tk_MeasureChars(Tk_Font tkfont, const char *source, int numBytes, int maxPixels, int flags, int *lengthPtr) {
    mos_tk13_fonte *f = FT(tkfont);
    if (numBytes < 0) numBytes = (int)strlen(source);
    double x = 0;
    int i = 0, ultimo_fim = -1, ultimo_x = 0;
    while (i < numBytes) {
        Tcl_UniChar c;
        int k = Tcl_UtfToUniChar(source + i, &c);
        if (k <= 0) k = 1;
        double nx = x + avanco_char(f, c);
        if (maxPixels >= 0 && nx > maxPixels) {
            if ((flags & TK_PARTIAL_OK) && !(flags & TK_WHOLE_WORDS)) {
                x = nx;
                i += k;
                break;
            }
            if ((flags & TK_PARTIAL_OK) && (flags & TK_WHOLE_WORDS) && ultimo_fim < 0) {
                x = nx;
                i += k;
                break;
            }
            if (i == 0 && (flags & TK_AT_LEAST_ONE)) {
                x = nx;
                i += k;
                if (flags & TK_WHOLE_WORDS) {
                    while (i < numBytes && source[i] != ' ' && source[i] != '\t' && source[i] != '\n') {
                        Tcl_UniChar d;
                        int kk = Tcl_UtfToUniChar(source + i, &d);
                        x += avanco_char(f, d);
                        i += kk > 0 ? kk : 1;
                    }
                }
                break;
            }
            if ((flags & TK_WHOLE_WORDS) && ultimo_fim >= 0) {
                i = ultimo_fim;
                x = ultimo_x;
            } else if ((flags & TK_WHOLE_WORDS) && (flags & TK_AT_LEAST_ONE)) {
                /* palavra mais larga que a linha: vai inteira */
                while (i < numBytes && source[i] != ' ' && source[i] != '\t' && source[i] != '\n') {
                    Tcl_UniChar d;
                    int kk = Tcl_UtfToUniChar(source + i, &d);
                    x += avanco_char(f, d);
                    i += kk > 0 ? kk : 1;
                }
            } else if (flags & TK_WHOLE_WORDS) {
                i = 0;
                x = 0;
            }
            break;
        }
        x = nx;
        i += k;
        if (c == ' ' || c == '\t') {
            ultimo_fim = i;
            ultimo_x = (int)floor(x + 0.5);
        }
    }
    *lengthPtr = (int)floor(x + 0.5);
    return i;
}
int Tk_TextWidth(Tk_Font font, const char *string, int numBytes) {
    int w;
    if (numBytes < 0) numBytes = (int)strlen(string);
    Tk_MeasureChars(font, string, numBytes, -1, 0, &w);
    return w;
}
int TkMacOSXIsCharacterMissing(Tk_Font tkfont, unsigned int searchChar) {
    unsigned short c = (unsigned short)searchChar, g = 0;
    if (!FT(tkfont)->ct) return 1;
    return !CTFontGetGlyphsForCharacters(FT(tkfont)->ct, &c, &g, 1) || g == 0;
}
void TkpGetSubFonts(Tcl_Interp *interp, Tk_Font tkfont) {
    Tcl_Obj *l = Tcl_NewListObj(0, 0);
    Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(FT(tkfont)->familia, -1));
    Tcl_SetObjResult(interp, l);
}

/* ================================================================ desenho */
void mos_tk13_cg_solta(MacDrawable *md) {
    if (md && md->cg) {
        CGContextRelease(md->cg);
        md->cg = 0;
    }
}
/* glifos de u[0..n) com a linha de base em (x, y) do drawable */
static void desenha_u(Drawable d, GC gc, mos_tk13_fonte *f, const unsigned short *u, int n, double x, double y) {
    mos_tk13_alvo a;
    if (n <= 0 || !f->ct || !mos_tk13_alvo_de(d, gc, &a)) return;
    double *av = malloc(sizeof(double) * (size_t)n);
    unsigned short *gl = malloc(sizeof(unsigned short) * (size_t)n);
    mos_tk13_pt *pos = malloc(sizeof(mos_tk13_pt) * (size_t)n);
    if (!av || !gl || !pos) goto fim;
    double total = mos_tk13_ct_avanco(f->ct, u, n, av);
    memset(gl, 0, sizeof(unsigned short) * (size_t)n);
    CTFontGetGlyphsForCharacters(f->ct, u, gl, n);
    int margem = (int)ceil(f->px / 2) + 2;
    int w = (int)ceil(total) + 2 * margem, h = f->ascent + f->descent + 2 * margem;
    int x0 = (int)floor(x) - margem, ytopo = (int)floor(y) - f->ascent - margem;
    /* recorta pela parte visível para não rasterizar texto fora da janela */
    int vx0 = a.vis.x - a.ox, vx1 = a.vis.x + a.vis.width - a.ox;
    if (x0 + w <= vx0 || x0 >= vx1 || w <= 0 || h <= 0 || w > 32768) goto fim;
    void *ctx = CGBitmapContextCreate(0, (size_t)w, (size_t)h, 8, (size_t)w, 0, CG_SO_ALFA);
    if (!ctx) goto fim;
    CGContextSetRGBFillColor(ctx, 0, 0, 0, 1);
    double px = margem + (x - floor(x)), base = margem + f->descent;   /* y do CG sobe a partir de baixo */
    for (int i = 0; i < n; i++) {
        pos[i].x = px;
        pos[i].y = base;
        px += av[i];
    }
    CTFontDrawGlyphs(f->ct, gl, pos, (size_t)n, ctx);
    unsigned char *alfa = CGBitmapContextGetData(ctx);
    if (alfa)
        for (int j = 0; j < h; j++)
            for (int i = 0; i < w; i++) {
                int v = alfa[j * w + i];
                if (v) mos_tk13_ponto_alfa(&a, x0 + i, ytopo + j, v);
            }
    CGContextRelease(ctx);
    mos_tk13_md_sujo(a.md);
fim:
    free(av);
    free(gl);
    free(pos);
}
static void linhas_estilo(Display *display, Drawable drawable, GC gc, mos_tk13_fonte *f, int x, int y, int w) {
    int h, p = sublinha_pos(f, &h);
    if (f->sublinhado) XFillRectangle(display, drawable, gc, x, y + p, (unsigned)w, (unsigned)h);
    if (f->riscado) XFillRectangle(display, drawable, gc, x, y - f->ascent * 3 / 10 - h / 2, (unsigned)w, (unsigned)h);
}
void Tk_DrawChars(Display *display, Drawable drawable, GC gc, Tk_Font tkfont, const char *source, int numBytes, int x,
                  int y) {
    mos_tk13_fonte *f = FT(tkfont);
    if (numBytes < 0) numBytes = (int)strlen(source);
    unsigned short *u = malloc(sizeof(unsigned short) * (size_t)(numBytes + 1));
    if (!u) return;
    int n = utf16(source, numBytes, u, numBytes + 1, 0);
    desenha_u(drawable, gc, f, u, n, x, y);
    free(u);
    if (f->sublinhado || f->riscado) linhas_estilo(display, drawable, gc, f, x, y, Tk_TextWidth(tkfont, source, numBytes));
}
void Tk_UnderlineChars(Display *display, Drawable drawable, GC gc, Tk_Font tkfont, const char *source, int x, int y,
                       int firstByte, int lastByte) {
    int a, b, h;
    Tk_MeasureChars(tkfont, source, firstByte, -1, 0, &a);
    Tk_MeasureChars(tkfont, source, lastByte, -1, 0, &b);
    int p = sublinha_pos(FT(tkfont), &h);
    if (b > a) XFillRectangle(display, drawable, gc, x + a, y + p, (unsigned)(b - a), (unsigned)h);
}

/* ================================================================ layout de texto */
typedef struct pedaco {
    const char *inicio;
    int nbytes, nchars, nvis;       /* nvis: caracteres desenhados (sem \n e \t) */
    int x, y;                       /* y: linha de base */
    int largura_total, largura_vis;
} pedaco;
typedef struct layout {
    Tk_Font fonte;
    const char *texto;
    int largura;
    int n, cap;
    pedaco *p;
} layout;
#define LY(l) ((layout *)(l))
static pedaco *novo_pedaco(layout *l) {
    if (l->n == l->cap) {
        l->cap = l->cap ? l->cap * 2 : 8;
        l->p = realloc(l->p, sizeof(pedaco) * (size_t)l->cap);
        if (!l->p) Tcl_Panic("sem memória para o layout de texto");
    }
    memset(&l->p[l->n], 0, sizeof(pedaco));
    return &l->p[l->n++];
}
static int largura_tab(mos_tk13_fonte *f) {
    int w = f->larguras['0'] * 8;
    return w > 0 ? w : 8;
}
Tk_TextLayout Tk_ComputeTextLayout(Tk_Font font, const char *str, int numChars, int wrapLength, Tk_Justify justify,
                                   int flags, int *widthPtr, int *heightPtr) {
    mos_tk13_fonte *f = FT(font);
    layout *l = mos_tk13_alloc(sizeof *l);
    l->fonte = font;
    l->texto = str;
    if (numChars < 0) numChars = Tcl_NumUtfChars(str, -1);
    const char *fim = Tcl_UtfAtIndex(str, numChars);
    int maxw = wrapLength > 0 ? wrapLength : -1;
    int y = f->ascent, linha_ini = 0, larg_max = 0;
    const char *s = str;
    int x = 0;
    int *larg_linha = 0, n_linhas = 0, cap_linhas = 0;
    int *ini_linha = 0;
#define FECHA_LINHA()                                                                                                \
    do {                                                                                                             \
        if (n_linhas == cap_linhas) {                                                                                \
            cap_linhas = cap_linhas ? cap_linhas * 2 : 8;                                                            \
            larg_linha = realloc(larg_linha, sizeof(int) * (size_t)cap_linhas);                                     \
            ini_linha = realloc(ini_linha, sizeof(int) * (size_t)cap_linhas);                                       \
        }                                                                                                            \
        larg_linha[n_linhas] = x;                                                                                    \
        ini_linha[n_linhas] = linha_ini;                                                                             \
        n_linhas++;                                                                                                  \
        if (x > larg_max) larg_max = x;                                                                              \
        linha_ini = l->n;                                                                                            \
        x = 0;                                                                                                       \
        y += f->linespace;                                                                                           \
    } while (0)
    while (s < fim) {
        if (*s == '\n' && !(flags & TK_IGNORE_NEWLINES)) {
            pedaco *p = novo_pedaco(l);
            p->inicio = s;
            p->nbytes = 1;
            p->nchars = 1;
            p->x = x;
            p->y = y;
            p->largura_total = 0;
            s++;
            FECHA_LINHA();
            continue;
        }
        if (*s == '\t' && !(flags & TK_IGNORE_TABS)) {
            int tw = largura_tab(f), nx = (x / tw + 1) * tw;
            if (maxw >= 0 && nx > maxw && x > 0) {
                FECHA_LINHA();
                nx = tw;
            }
            pedaco *p = novo_pedaco(l);
            p->inicio = s;
            p->nbytes = 1;
            p->nchars = 1;
            p->x = x;
            p->y = y;
            p->largura_total = nx - x;
            x = nx;
            s++;
            continue;
        }
        /* trecho até o próximo \n ou \t */
        const char *e = s;
        while (e < fim && !(*e == '\n' && !(flags & TK_IGNORE_NEWLINES)) && !(*e == '\t' && !(flags & TK_IGNORE_TABS))) e++;
        while (s < e) {
            int w;
            int resto = maxw >= 0 ? maxw - x : -1;
            int fl = TK_WHOLE_WORDS | (x == 0 ? TK_AT_LEAST_ONE : 0);
            int nb = Tk_MeasureChars(font, s, (int)(e - s), resto < 0 && maxw >= 0 ? 0 : resto, fl, &w);
            if (nb == 0) {
                FECHA_LINHA();
                while (s < e && *s == ' ') s++;   /* espaços no fim da linha somem */
                continue;
            }
            pedaco *p = novo_pedaco(l);
            p->inicio = s;
            p->nbytes = nb;
            p->nchars = Tcl_NumUtfChars(s, nb);
            p->nvis = p->nchars;
            p->x = x;
            p->y = y;
            p->largura_total = w;
            /* espaços do fim não contam na largura desenhada */
            int vb = nb;
            while (vb > 0 && s[vb - 1] == ' ') vb--;
            int vw;
            Tk_MeasureChars(font, s, vb, -1, 0, &vw);
            p->largura_vis = vw;
            x += w;
            s += nb;
            if (s < e) {
                /* quebrou dentro do trecho */
                x = x - w + vw;
                FECHA_LINHA();
            }
        }
    }
    /* última linha (sempre existe, mesmo vazia) */
    if (l->n == 0 || l->p[l->n - 1].inicio[0] == '\n' || x > 0 || n_linhas == 0 || linha_ini < l->n) {
        if (l->n == linha_ini) {
            pedaco *p = novo_pedaco(l);
            p->inicio = s;
            p->x = x;
            p->y = y;
        }
        if (n_linhas == cap_linhas) {
            cap_linhas = cap_linhas ? cap_linhas * 2 : 8;
            larg_linha = realloc(larg_linha, sizeof(int) * (size_t)cap_linhas);
            ini_linha = realloc(ini_linha, sizeof(int) * (size_t)cap_linhas);
        }
        larg_linha[n_linhas] = x;
        ini_linha[n_linhas] = linha_ini;
        n_linhas++;
        if (x > larg_max) larg_max = x;
    }
#undef FECHA_LINHA
    /* justificação: desloca cada linha */
    if (justify != TK_JUSTIFY_LEFT)
        for (int i = 0; i < n_linhas; i++) {
            int a = ini_linha[i], b = i + 1 < n_linhas ? ini_linha[i + 1] : l->n;
            int vis = 0;
            for (int k = a; k < b; k++) {
                int fimx = l->p[k].x + (l->p[k].largura_vis ? l->p[k].largura_vis : l->p[k].largura_total);
                if (fimx > vis) vis = fimx;
            }
            int extra = larg_max - vis;
            if (justify == TK_JUSTIFY_CENTER) extra /= 2;
            for (int k = a; k < b; k++) l->p[k].x += extra;
        }
    l->largura = larg_max;
    free(larg_linha);
    free(ini_linha);
    if (widthPtr) *widthPtr = larg_max;
    if (heightPtr) *heightPtr = n_linhas * f->linespace;
    return (Tk_TextLayout)l;
}
void Tk_FreeTextLayout(Tk_TextLayout textLayout) {
    if (!textLayout) return;
    free(LY(textLayout)->p);
    free(textLayout);
}
void Tk_DrawTextLayout(Display *display, Drawable drawable, GC gc, Tk_TextLayout layoutPtr, int x, int y, int firstChar,
                       int lastChar) {
    layout *l = LY(layoutPtr);
    if (!l) return;
    if (lastChar < 0) lastChar = 1 << 30;
    int base = 0;
    for (int i = 0; i < l->n; i++) {
        pedaco *p = &l->p[i];
        if (p->nvis > 0 && base + p->nchars > firstChar && base < lastChar) {
            int a = firstChar > base ? firstChar - base : 0;
            int b = lastChar - base < p->nchars ? lastChar - base : p->nchars;
            const char *ini = Tcl_UtfAtIndex(p->inicio, a), *fim = Tcl_UtfAtIndex(p->inicio, b);
            int dx = 0;
            if (a > 0) Tk_MeasureChars(l->fonte, p->inicio, (int)(ini - p->inicio), -1, 0, &dx);
            Tk_DrawChars(display, drawable, gc, l->fonte, ini, (int)(fim - ini), x + p->x + dx, y + p->y);
        }
        base += p->nchars;
        if (base >= lastChar) break;
    }
}
int Tk_CharBbox(Tk_TextLayout layoutPtr, int index, int *xPtr, int *yPtr, int *widthPtr, int *heightPtr) {
    layout *l = LY(layoutPtr);
    mos_tk13_fonte *f = FT(l->fonte);
    if (index < 0) return 0;
    int base = 0;
    for (int i = 0; i < l->n; i++) {
        pedaco *p = &l->p[i];
        if (index < base + p->nchars) {
            int k = index - base, x0 = 0, w;
            const char *c = Tcl_UtfAtIndex(p->inicio, k);
            if (k > 0) Tk_MeasureChars(l->fonte, p->inicio, (int)(c - p->inicio), -1, 0, &x0);
            if (p->nvis == 0) w = p->largura_total;
            else Tk_MeasureChars(l->fonte, c, (int)(Tcl_UtfNext(c) - c), -1, 0, &w);
            if (xPtr) *xPtr = p->x + x0;
            if (yPtr) *yPtr = p->y - f->ascent;
            if (widthPtr) *widthPtr = w;
            if (heightPtr) *heightPtr = f->linespace;
            return 1;
        }
        base += p->nchars;
    }
    if (index == base && l->n > 0) {
        pedaco *p = &l->p[l->n - 1];
        if (xPtr) *xPtr = p->x + p->largura_total;
        if (yPtr) *yPtr = p->y - f->ascent;
        if (widthPtr) *widthPtr = 0;
        if (heightPtr) *heightPtr = f->linespace;
        return 1;
    }
    return 0;
}
int Tk_PointToChar(Tk_TextLayout layoutPtr, int x, int y) {
    layout *l = LY(layoutPtr);
    mos_tk13_fonte *f = FT(l->fonte);
    if (y < 0 || l->n == 0) return 0;
    int base = 0;
    for (int i = 0; i < l->n; i++) {
        pedaco *p = &l->p[i];
        int topo = p->y - f->ascent, baixo = topo + f->linespace;
        int ultimo_da_linha = i + 1 == l->n || l->p[i + 1].y != p->y;
        if (y >= topo && (y < baixo || i + 1 == l->n)) {
            if (x < p->x) return base;
            if (x < p->x + p->largura_total) {
                if (p->nvis == 0) return base;
                int w;
                int nb = Tk_MeasureChars(l->fonte, p->inicio, p->nbytes, x - p->x, 0, &w);
                return base + Tcl_NumUtfChars(p->inicio, nb);
            }
            if (ultimo_da_linha) {
                /* à direita do fim: o \n da linha, ou o fim do texto na última linha */
                if (p->nvis == 0 && p->nchars == 1 && p->inicio[0] == '\n') return base;
                return base + p->nchars;
            }
        }
        base += p->nchars;
    }
    return base;
}
int Tk_DistanceToTextLayout(Tk_TextLayout layoutPtr, int x, int y) {
    layout *l = LY(layoutPtr);
    mos_tk13_fonte *f = FT(l->fonte);
    int min = 1 << 30;
    for (int i = 0; i < l->n; i++) {
        pedaco *p = &l->p[i];
        if (p->nvis == 0) continue;
        int x1 = p->x, x2 = p->x + p->largura_vis, y1 = p->y - f->ascent, y2 = p->y + f->descent;
        int dx = x < x1 ? x1 - x : (x >= x2 ? x - x2 + 1 : 0);
        int dy = y < y1 ? y1 - y : (y >= y2 ? y - y2 + 1 : 0);
        if (!dx && !dy) return 0;
        int d = (int)floor(hypot(dx, dy) + 0.5);
        if (d < min) min = d;
    }
    return min == (1 << 30) ? 0 : min;
}
int Tk_IntersectTextLayout(Tk_TextLayout layoutPtr, int x, int y, int width, int height) {
    layout *l = LY(layoutPtr);
    mos_tk13_fonte *f = FT(l->fonte);
    int dentro = 0, fora = 0;
    for (int i = 0; i < l->n; i++) {
        pedaco *p = &l->p[i];
        if (p->nvis == 0) continue;
        int x1 = p->x, x2 = p->x + p->largura_vis, y1 = p->y - f->ascent, y2 = p->y + f->descent;
        if (x2 <= x || x1 >= x + width || y2 <= y || y1 >= y + height) fora = 1;
        else if (x1 >= x && x2 <= x + width && y1 >= y && y2 <= y + height) dentro = 1;
        else return 0;
        if (dentro && fora) return 0;
    }
    return dentro ? 1 : -1;
}
void Tk_UnderlineTextLayout(Display *display, Drawable drawable, GC gc, Tk_TextLayout layoutPtr, int x, int y,
                            int underline) {
    int cx, cy, w, h;
    if (underline < 0 || !Tk_CharBbox(layoutPtr, underline, &cx, &cy, &w, &h) || w <= 0) return;
    mos_tk13_fonte *f = FT(LY(layoutPtr)->fonte);
    int t, p = sublinha_pos(f, &t);
    XFillRectangle(display, drawable, gc, x + cx, y + cy + f->ascent + p, (unsigned)w, (unsigned)t);
}
void Tk_TextLayoutToPostscript(Tcl_Interp *interp, Tk_TextLayout layoutPtr) {
    layout *l = LY(layoutPtr);
    Tcl_DString ds;
    Tcl_DStringInit(&ds);
    Tcl_DStringAppend(&ds, "(", 1);
    int y_ant = l->n ? l->p[0].y : 0;
    for (int i = 0; i < l->n; i++) {
        pedaco *p = &l->p[i];
        if (p->y != y_ant) {
            Tcl_DStringAppend(&ds, ")\n(", 3);
            y_ant = p->y;
        }
        if (p->nvis == 0) {
            if (p->inicio[0] == '\t') Tcl_DStringAppend(&ds, "\\t", 2);
            continue;
        }
        const char *s = p->inicio, *fim = s + p->nbytes;
        while (s < fim) {
            Tcl_UniChar c;
            int k = Tcl_UtfToUniChar(s, &c);
            s += k > 0 ? k : 1;
            char b[8];
            if (c == '(' || c == ')' || c == '\\') {
                b[0] = '\\';
                b[1] = (char)c;
                Tcl_DStringAppend(&ds, b, 2);
            } else if (c >= 0x20 && c < 0x7f) {
                b[0] = (char)c;
                Tcl_DStringAppend(&ds, b, 1);
            } else {
                snprintf(b, sizeof b, "\\%03o", (unsigned)(c > 0xff ? '?' : c));
                Tcl_DStringAppend(&ds, b, -1);
            }
        }
    }
    Tcl_DStringAppend(&ds, ")\n", 2);
    Tcl_AppendResult(interp, Tcl_DStringValue(&ds), (char *)0);
    Tcl_DStringFree(&ds);
}
int Tk_PostscriptFontName(Tk_Font tkfont, Tcl_DString *dsPtr) {
    mos_tk13_fonte *f = FT(tkfont);
    const char *fam = f->familia;
    const char *ps;
    int tipo = 0;   /* 0 genérica, 1 Times (Roman/Italic), 2 Helvetica/Courier (Oblique) */
    if (!strcasecmp(fam, "NewCenturySchoolbook") || !strcasecmp(fam, "New Century Schoolbook")) ps = "NewCenturySchlbk", tipo = 1;
    else if (!strcasecmp(fam, "Times") || !strcasecmp(fam, "Times New Roman") || !strcasecmp(fam, "New York")) ps = "Times", tipo = 1;
    else if (!strcasecmp(fam, "Courier") || !strcasecmp(fam, "Courier New") || !strcasecmp(fam, "Monaco") || !strcasecmp(fam, "Menlo")) ps = "Courier", tipo = 2;
    else if (!strcasecmp(fam, "Helvetica") || !strcasecmp(fam, "Arial") || !strcasecmp(fam, "Geneva") || !strcmp(fam, SISTEMA)) ps = "Helvetica", tipo = 2;
    else if (!strcasecmp(fam, "AvantGarde")) ps = "AvantGarde", tipo = 2;
    else if (!strcasecmp(fam, "ZapfChancery")) ps = "ZapfChancery";
    else if (!strcasecmp(fam, "ZapfDingbats")) ps = "ZapfDingbats";
    else ps = 0;
    int ini = Tcl_DStringLength(dsPtr);
    if (ps) Tcl_DStringAppend(dsPtr, ps, -1);
    else {
        /* sem espaços, cada palavra com inicial maiúscula */
        int maiusc = 1;
        for (const char *s = fam; *s; s++) {
            if (*s == ' ') {
                maiusc = 1;
                continue;
            }
            char c = *s;
            if (maiusc && c >= 'a' && c <= 'z') c = (char)(c - 32);
            maiusc = 0;
            Tcl_DStringAppend(dsPtr, &c, 1);
        }
    }
    int b = f->peso == PESO_NEGRITO, it = f->inclinacao == INCL_ITALICA;
    const char *suf = 0;
    if (tipo == 1) suf = b ? (it ? "-BoldItalic" : "-Bold") : (it ? "-Italic" : "-Roman");
    else if (tipo == 2) suf = b ? (it ? "-BoldOblique" : "-Bold") : (it ? "-Oblique" : 0);
    else suf = b ? (it ? "-BoldItalic" : "-Bold") : (it ? "-Italic" : 0);
    if (suf) Tcl_DStringAppend(dsPtr, suf, -1);
    (void)ini;
    return f->tamanho > 0 ? f->tamanho : (int)floor(f->px + 0.5);
}

/* ================================================================ fontes nomeadas */
static void define_nomeada(TkFontInfo *fi, const char *nome, const char *fam, int tam, int negrito) {
    int novo;
    Tcl_HashEntry *e = Tcl_CreateHashEntry(&fi->nomes, nome, &novo);
    nomeada *n = novo ? mos_tk13_alloc(sizeof *n) : Tcl_GetHashValue(e);
    fa_padrao(&n->fa);
    n->fa.family = Tk_GetUid(fam);
    n->fa.size = tam;
    n->fa.weight = negrito ? PESO_NEGRITO : PESO_NORMAL;
    n->apagada = 0;
    Tcl_SetHashValue(e, n);
}
void TkFontPkgInit(TkMainInfo *mainPtr) {
    if (mainPtr->fontInfoPtr) return;
    TkFontInfo *fi = mos_tk13_alloc(sizeof *fi);
    Tcl_InitHashTable(&fi->nomes, TCL_STRING_KEYS);
    fi->main = mainPtr;
    mainPtr->fontInfoPtr = fi;
    /* fontes nomeadas do Tk 8.5 no macOS (nomes, tamanhos e pesos medidos com "font configure") */
    static const struct { const char *n; int tam, negrito; } tab[] = {
        {"TkDefaultFont", 13, 0}, {"TkTextFont", 13, 0}, {"TkMenuFont", 13, 0}, {"TkCaptionFont", 13, 1},
        {"TkHeadingFont", 11, 0}, {"TkTooltipFont", 11, 0}, {"TkSmallCaptionFont", 10, 0}, {"TkIconFont", 13, 0},
        {"systemSystemFont", 13, 0}, {"systemEmphasizedSystemFont", 13, 1}, {"systemSmallSystemFont", 11, 0},
        {"systemSmallEmphasizedSystemFont", 11, 1}, {"systemApplicationFont", 13, 0}, {"systemLabelFont", 10, 0},
        {"systemViewsFont", 12, 0}, {"systemMenuTitleFont", 13, 0}, {"systemMenuItemFont", 13, 0},
        {"systemMenuItemMarkFont", 13, 0}, {"systemMenuItemCmdKeyFont", 13, 0}, {"systemWindowTitleFont", 13, 1},
        {"systemPushButtonFont", 13, 0}, {"systemUtilityWindowTitleFont", 11, 0}, {"systemAlertHeaderFont", 13, 1},
        {"systemToolbarFont", 11, 0}, {"systemMiniSystemFont", 9, 0}, {"systemDetailSystemFont", 9, 0},
        {"systemDetailEmphasizedSystemFont", 9, 1}, {0, 0, 0}};
    for (int i = 0; tab[i].n; i++) define_nomeada(fi, tab[i].n, SISTEMA, tab[i].tam, tab[i].negrito);
    define_nomeada(fi, "TkFixedFont", familia_real("Menlo"), 11, 0);
    mos_tk13_g.fonte_ok = 1;
}
void TkFontPkgFree(TkMainInfo *mainPtr) {
    TkFontInfo *fi = mainPtr->fontInfoPtr;
    if (!fi) return;
    Tcl_HashSearch s;
    for (Tcl_HashEntry *e = Tcl_FirstHashEntry(&fi->nomes, &s); e; e = Tcl_NextHashEntry(&s)) free(Tcl_GetHashValue(e));
    Tcl_DeleteHashTable(&fi->nomes);
    free(fi);
    mainPtr->fontInfoPtr = 0;
}
Tcl_Obj *TkDebugFont(Tk_Window tkwin, char *name) {
    (void)tkwin;
    Tcl_Obj *l = Tcl_NewListObj(0, 0);
    for (mos_tk13_fonte *f = mos_tk13_g.fontes; f; f = f->prox)
        if (!strcmp(f->nome, name)) {
            Tcl_Obj *p = Tcl_NewListObj(0, 0);
            Tcl_ListObjAppendElement(0, p, Tcl_NewIntObj(f->refs));
            Tcl_ListObjAppendElement(0, p, Tcl_NewIntObj(0));
            Tcl_ListObjAppendElement(0, l, p);
        }
    return l;
}
/* widgets que usam a fonte nomeada se refazem (worldChanged) */
static void mundo_mudou(TkWindow *w) {
    for (; w; w = w->nextPtr) {
        if (w->classProcsPtr && w->classProcsPtr->worldChangedProc) w->classProcsPtr->worldChangedProc(w->instanceData);
        mundo_mudou(w->childList);
    }
}
static void atualiza_nomeada(Tk_Window tkwin, const char *nome, const TkFontAttributes *fa) {
    for (mos_tk13_fonte *f = mos_tk13_g.fontes; f; f = f->prox)
        if (!strcmp(f->nome, nome)) carrega(f, tkwin, fa);
    TkMainInfo *m = TKW(tkwin)->mainPtr;
    if (m) mundo_mudou(m->winPtr);
}

/* ================================================================ comando "font" */
static Tcl_Obj *atributos_obj(Tk_Window tkwin, const TkFontAttributes *fa, int real, int so) {
    Tcl_Obj *l = Tcl_NewListObj(0, 0);
    int tam = fa->size;
    const char *fam = fa->family ? fa->family : "";
    if (real) {
        fam = familia_real(fa->family);
        if (tam == 0) tam = TAM_PADRAO;
        if (tam < 0) tam = (int)floor(-tam / escala(tkwin) + 0.5);
    }
    Tcl_Obj *v[6];
    v[0] = Tcl_NewStringObj(fam, -1);
    v[1] = Tcl_NewIntObj(tam);
    v[2] = Tcl_NewStringObj(fa->weight == PESO_NEGRITO ? "bold" : "normal", -1);
    v[3] = Tcl_NewStringObj(fa->slant == INCL_ITALICA ? "italic" : "roman", -1);
    v[4] = Tcl_NewIntObj(fa->underline);
    v[5] = Tcl_NewIntObj(fa->overstrike);
    if (so >= 0) {
        for (int i = 0; i < 6; i++)
            if (i != so) Tcl_DecrRefCount(v[i]);
        Tcl_DecrRefCount(l);
        return v[so];
    }
    for (int i = 0; i < 6; i++) {
        Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(opcoes_fonte[i], -1));
        Tcl_ListObjAppendElement(0, l, v[i]);
    }
    return l;
}
static int displayof(Tcl_Interp *interp, int *objc, Tcl_Obj *const **objv, int pos, Tk_Window *tkwin) {
    if (*objc > pos && !strcmp(Tcl_GetString((*objv)[pos]), "-displayof")) {
        if (*objc <= pos + 1) {
            mos_tk13_erro(interp, "value for \"-displayof\" missing");
            return TCL_ERROR;
        }
        Tk_Window w = Tk_NameToWindow(interp, Tcl_GetString((*objv)[pos + 1]), *tkwin);
        if (!w) return TCL_ERROR;
        *tkwin = w;
        /* remove o par da lista */
        static Tcl_Obj *copia[64];
        int k = 0;
        for (int i = 0; i < *objc && k < 64; i++)
            if (i != pos && i != pos + 1) copia[k++] = (*objv)[i];
        *objc = k;
        *objv = copia;
    }
    return TCL_OK;
}
int mos_tk13_cmd_font(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    Tk_Window tkwin = (Tk_Window)cd;
    static const char *const subs[] = {"actual", "configure", "create", "delete", "families", "measure", "metrics", "names", 0};
    if (objc < 2) {
        Tcl_WrongNumArgs(interp, 1, objv, "option ?arg?");
        return TCL_ERROR;
    }
    int sub;
    if (Tcl_GetIndexFromObj(interp, objv[1], (const char **)subs, "option", 0, &sub) != TCL_OK) return TCL_ERROR;
    TkFontInfo *fi = info_de(tkwin);
    switch (sub) {
    case 0: { /* actual font ?-displayof window? ?option? */
        if (displayof(interp, &objc, &objv, 3, &tkwin) != TCL_OK) return TCL_ERROR;
        if (objc < 3 || objc > 4) {
            Tcl_WrongNumArgs(interp, 2, objv, "font ?-displayof window? ?option?");
            return TCL_ERROR;
        }
        int so = -1;
        if (objc == 4 && (so = indice_opcao(Tcl_GetString(objv[3]))) < 0) return erro_opcao(interp, Tcl_GetString(objv[3]));
        Tk_Font f = Tk_AllocFontFromObj(interp, tkwin, objv[2]);
        if (!f) return TCL_ERROR;
        TkFontAttributes fa;
        fa_padrao(&fa);
        fa.family = Tk_GetUid(FT(f)->familia);
        fa.size = FT(f)->tamanho;
        fa.weight = FT(f)->peso;
        fa.slant = FT(f)->inclinacao;
        fa.underline = FT(f)->sublinhado;
        fa.overstrike = FT(f)->riscado;
        Tcl_SetObjResult(interp, atributos_obj(tkwin, &fa, 1, so));
        Tk_FreeFont(f);
        return TCL_OK;
    }
    case 1: { /* configure fontname ?option? ?value option value ...? */
        if (objc < 3) {
            Tcl_WrongNumArgs(interp, 2, objv, "fontname ?options?");
            return TCL_ERROR;
        }
        const char *nome = Tcl_GetString(objv[2]);
        nomeada *n = acha_nomeada(fi, nome);
        if (!n) {
            mos_tk13_erro(interp, "named font \"%s\" doesn't exist", nome);
            return TCL_ERROR;
        }
        if (objc == 3) {
            Tcl_SetObjResult(interp, atributos_obj(tkwin, &n->fa, 0, -1));
            return TCL_OK;
        }
        if (objc == 4) {
            int k = indice_opcao(Tcl_GetString(objv[3]));
            if (k < 0) return erro_opcao(interp, Tcl_GetString(objv[3]));
            Tcl_SetObjResult(interp, atributos_obj(tkwin, &n->fa, 0, k));
            return TCL_OK;
        }
        TkFontAttributes fa = n->fa;
        if (aplica_opcoes(interp, objc - 3, objv + 3, &fa) != TCL_OK) return TCL_ERROR;
        n->fa = fa;
        atualiza_nomeada(tkwin, nome, &fa);
        return TCL_OK;
    }
    case 2: { /* create ?fontname? ?options? */
        char auto_nome[32];
        const char *nome;
        int ini = 3;
        if (objc >= 3 && Tcl_GetString(objv[2])[0] != '-') nome = Tcl_GetString(objv[2]);
        else {
            do snprintf(auto_nome, sizeof auto_nome, "font%d", ++fi->prox_auto);
            while (acha_nomeada(fi, auto_nome));
            nome = auto_nome;
            ini = 2;
        }
        if (acha_nomeada(fi, nome)) {
            mos_tk13_erro(interp, "named font \"%s\" already exists", nome);
            return TCL_ERROR;
        }
        TkFontAttributes fa;
        fa_padrao(&fa);
        if (aplica_opcoes(interp, objc - ini, objv + ini, &fa) != TCL_OK) return TCL_ERROR;
        int novo;
        Tcl_HashEntry *e = Tcl_CreateHashEntry(&fi->nomes, nome, &novo);
        nomeada *n = novo ? mos_tk13_alloc(sizeof *n) : Tcl_GetHashValue(e);
        n->fa = fa;
        n->apagada = 0;
        Tcl_SetHashValue(e, n);
        if (!novo) atualiza_nomeada(tkwin, nome, &fa);
        Tcl_SetObjResult(interp, Tcl_NewStringObj(nome, -1));
        return TCL_OK;
    }
    case 3: /* delete fontname ?fontname ...? */
        if (objc < 3) {
            Tcl_WrongNumArgs(interp, 2, objv, "fontname ?fontname ...?");
            return TCL_ERROR;
        }
        for (int i = 2; i < objc; i++) {
            const char *nome = Tcl_GetString(objv[i]);
            nomeada *n = acha_nomeada(fi, nome);
            if (!n) {
                mos_tk13_erro(interp, "named font \"%s\" doesn't exist", nome);
                return TCL_ERROR;
            }
            /* em uso: a fonte continua valendo para quem já a tem */
            n->apagada = 1;
        }
        return TCL_OK;
    case 4: { /* families ?-displayof window? */
        if (displayof(interp, &objc, &objv, 2, &tkwin) != TCL_OK) return TCL_ERROR;
        if (objc != 2) {
            Tcl_WrongNumArgs(interp, 2, objv, "?-displayof window?");
            return TCL_ERROR;
        }
        static char nomes[32][64];
        int n = familias(nomes, 32);
        Tcl_Obj *l = Tcl_NewListObj(0, 0);
        for (int i = 0; i < n; i++) Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(nomes[i], -1));
        Tcl_SetObjResult(interp, l);
        return TCL_OK;
    }
    case 5: { /* measure font ?-displayof window? text */
        if (displayof(interp, &objc, &objv, 3, &tkwin) != TCL_OK) return TCL_ERROR;
        if (objc != 4) {
            Tcl_WrongNumArgs(interp, 2, objv, "font ?-displayof window? text");
            return TCL_ERROR;
        }
        Tk_Font f = Tk_AllocFontFromObj(interp, tkwin, objv[2]);
        if (!f) return TCL_ERROR;
        int len;
        const char *s = Tcl_GetStringFromObj(objv[3], &len);
        Tcl_SetObjResult(interp, Tcl_NewIntObj(Tk_TextWidth(f, s, len)));
        Tk_FreeFont(f);
        return TCL_OK;
    }
    case 6: { /* metrics font ?-displayof window? ?option? */
        if (displayof(interp, &objc, &objv, 3, &tkwin) != TCL_OK) return TCL_ERROR;
        static const char *const met[] = {"-ascent", "-descent", "-linespace", "-fixed", 0};
        if (objc < 3 || objc > 4) {
            Tcl_WrongNumArgs(interp, 2, objv, "font ?-displayof window? ?option?");
            return TCL_ERROR;
        }
        int so = -1;
        if (objc == 4 && Tcl_GetIndexFromObj(interp, objv[3], (const char **)met, "metric", 0, &so) != TCL_OK) return TCL_ERROR;
        Tk_Font f = Tk_AllocFontFromObj(interp, tkwin, objv[2]);
        if (!f) return TCL_ERROR;
        int v[4] = {FT(f)->ascent, FT(f)->descent, FT(f)->linespace, FT(f)->fixa};
        if (so >= 0) Tcl_SetObjResult(interp, Tcl_NewIntObj(v[so]));
        else {
            Tcl_Obj *l = Tcl_NewListObj(0, 0);
            for (int i = 0; i < 4; i++) {
                Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(met[i], -1));
                Tcl_ListObjAppendElement(0, l, Tcl_NewIntObj(v[i]));
            }
            Tcl_SetObjResult(interp, l);
        }
        Tk_FreeFont(f);
        return TCL_OK;
    }
    case 7: { /* names */
        if (objc != 2) {
            Tcl_WrongNumArgs(interp, 2, objv, 0);
            return TCL_ERROR;
        }
        Tcl_Obj *l = Tcl_NewListObj(0, 0);
        Tcl_HashSearch s;
        for (Tcl_HashEntry *e = Tcl_FirstHashEntry(&fi->nomes, &s); e; e = Tcl_NextHashEntry(&s)) {
            nomeada *n = Tcl_GetHashValue(e);
            if (!n->apagada) Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(Tcl_GetHashKey(&fi->nomes, e), -1));
        }
        Tcl_SetObjResult(interp, l);
        return TCL_OK;
    }
    }
    return TCL_ERROR;
}
