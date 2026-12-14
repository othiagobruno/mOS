/*
 * mOS libSystem — Tk 8.5 (onda 13): estruturas internas comuns aos arquivos tk_onda13*.c.
 *
 * Modelo de desenho: cada janela de topo e cada Pixmap têm um buffer de pixels de 32 bits (0xAARRGGBB, o formato
 * kCGImageAlphaPremultipliedFirst | kCGBitmapByteOrder32Little do CoreGraphics). Uma janela filha desenha no buffer
 * da sua janela de topo, deslocada (xOff, yOff) e recortada ao retângulo visível dela. As primitivas do Xlib
 * (retas, retângulos, polígonos, arcos, cópia de áreas, stipples, funções GXcopy/GXxor...) são rasterizadas aqui,
 * pixel a pixel como no X; o texto sai pelo CoreText (CTFontDrawGlyphs) num CGBitmapContext sobre o mesmo buffer.
 * A janela de topo vira um NSWindow cuja view desenha o buffer (tk_onda13_mac.c) e devolve os eventos do AppKit
 * como XEvents.
 *
 * Drawable, Window e Pixmap são ponteiros para MacDrawable (struct TkWindowPrivate), como no Tk do macOS.
 */
#ifndef MOS_TK_ONDA13_INT_H
#define MOS_TK_ONDA13_INT_H
#include "tk_onda13.h"

/* ---------------------------------------------------------------- libc (o libSystem as tem) */
void *malloc(size_t);
void *calloc(size_t, size_t);
void *realloc(void *, size_t);
void free(void *);
void *memcpy(void *, const void *, size_t);
void *memmove(void *, const void *, size_t);
void *memset(void *, int, size_t);
int memcmp(const void *, const void *, size_t);
size_t strlen(const char *);
int strcmp(const char *, const char *);
int strncmp(const char *, const char *, size_t);
int strcasecmp(const char *, const char *);
int strncasecmp(const char *, const char *, size_t);
char *strchr(const char *, int);
char *strrchr(const char *, int);
char *strstr(const char *, const char *);
char *strcpy(char *, const char *);
char *strdup(const char *);
int snprintf(char *, size_t, const char *, ...);
double strtod(const char *, char **);
long strtol(const char *, char **, int);
unsigned long strtoul(const char *, char **, int);
double sqrt(double);
double sin(double);
double cos(double);
double atan2(double, double);
double fabs(double);
double floor(double);
double ceil(double);
double hypot(double, double);
char *getenv(const char *);
int gettimeofday(struct timeval *, void *);

/* ---------------------------------------------------------------- CoreGraphics / CoreText / CoreFoundation */
typedef double mos_tk13_cgf;
typedef struct { mos_tk13_cgf x, y; } mos_tk13_pt;
typedef struct { mos_tk13_cgf w, h; } mos_tk13_sz;
typedef struct { mos_tk13_pt o; mos_tk13_sz s; } mos_tk13_rect;
typedef struct { mos_tk13_cgf a, b, c, d, tx, ty; } mos_tk13_afim;

/* ---------------------------------------------------------------- MacDrawable */
#define MD_PIXMAP 0x1000          /* Pixmap (sem janela) */
#define MD_BITMAP 0x2000          /* Pixmap de profundidade 1 */
struct TkWindowPrivate {
    TkWindow *winPtr;               /* janela do Tk, ou NULL num Pixmap */
    struct TkWindowPrivate *toplevel; /* dono do buffer (ele mesmo numa janela de topo ou Pixmap) */
    int xOff, yOff;                 /* posição dentro do buffer do topo */
    int w, h, depth;                /* tamanho do buffer (topo/Pixmap) */
    unsigned int *pix;              /* buffer 0xAARRGGBB, w * h */
    void *cg;                       /* CGBitmapContextRef sobre pix (criado quando há texto) */
    void *nswin, *nsview;           /* NSWindow e view (só na janela de topo mapeada) */
    int flags;
    int refs;
    int sujo;                       /* o buffer mudou desde o último display da view */
};

/* GC: no Tk do macOS GC é XGCValues *; a máscara de recorte fica em clip_mask (TkpClipMask *). */
typedef struct TkRegion_ {
    int n, cap;
    XRectangle *r;                  /* retângulos disjuntos */
} mos_tk13_reg;

/* ---------------------------------------------------------------- fontes (tk_onda13_fonte.c) */
typedef struct mos_tk13_fonte {
    int refs;
    char *nome;                     /* como foi pedida (Tk_NameOfFont) */
    char *familia;
    int tamanho;                    /* pontos (> 0) ou pixels (< 0), como no Tk */
    int peso, inclinacao, sublinhado, riscado;
    double px;                      /* tamanho em pixels */
    void *ct;                       /* CTFontRef */
    int ascent, descent, linespace;
    int largura_media;
    int fixa;
    unsigned short larguras[128];   /* avanço em pixels dos ASCII (cache) */
    struct mos_tk13_fonte *prox;
} mos_tk13_fonte;

/* ---------------------------------------------------------------- estado global */
typedef struct mos_tk13_estado {
    TkDisplay *displays;
    TkMainInfo *mains;
    int n_mains;
    Tcl_HashTable uids;
    int uids_ok;
    Tk_RestrictProc *restrict_proc;
    ClientData restrict_arg;
    struct mos_tk13_generico *genericos;
    struct mos_tk13_cliente *clientes;
    Tk_ImageType *tipos_imagem;
    Tk_ImageType *tipos_imagem_antigos;
    Tk_PhotoImageFormat *formatos;
    Tk_PhotoImageFormat *formatos_antigos;
    Tk_ItemType *tipos_item;
    int fonte_ok;
    mos_tk13_fonte *fontes;
    long ultimo_evento_ms;
    int fonte_px_por_ponto_x100;    /* escala (tk scaling): pixels por ponto * 100 */
    Atom prox_atomo;
    int caret_x, caret_y, caret_h;
    Tk_Window capture;
    int sem_menus, cursor_proprio;
    unsigned int botoes;            /* estado dos botões do mouse (Button1Mask...) */
    unsigned int mods;              /* modificadores do teclado */
    int ponteiro_x, ponteiro_y;     /* posição do ponteiro na tela */
    TkWindow *ponteiro_win;         /* janela sob o ponteiro */
} mos_tk13_estado;
extern mos_tk13_estado mos_tk13_g;

/* ---------------------------------------------------------------- utilidades (tk_onda13_janela.c) */
void *mos_tk13_alloc(size_t n);     /* calloc que não falha (panic) */
char *mos_tk13_strdup(const char *s);
unsigned long mos_tk13_ms(void);
void mos_tk13_erro(Tcl_Interp *interp, const char *fmt, ...);
MacDrawable *mos_tk13_md(Drawable d);
int mos_tk13_md_buffer(MacDrawable *md, unsigned int **pix, int *w, int *h, int *ox, int *oy, XRectangle *vis);
void mos_tk13_md_sujo(MacDrawable *md);
TkWindow *mos_tk13_topo_de(TkWindow *w);
void mos_tk13_recalcula_offsets(TkWindow *w);
void mos_tk13_md_redimensiona(MacDrawable *md, int w, int h);
void mos_tk13_expose(TkWindow *w, int x, int y, int wd, int ht);
void mos_tk13_expose_arvore(TkWindow *w);
TkWindow *mos_tk13_janela_em(TkWindow *topo, int x, int y);
void mos_tk13_pinta_fundo(TkWindow *w);

/* eventos (tk_onda13_evento.c) */
void mos_tk13_eventos_init(void);
void mos_tk13_mouse(TkWindow *topo, int tipo, int x, int y, int botao, unsigned int estado, int raiz_x, int raiz_y);
void mos_tk13_tecla(TkWindow *topo, int press, KeySym ks, const char *chars, unsigned int estado, int keycode);
void mos_tk13_fecha_topo(TkWindow *topo);
void mos_tk13_ativa_topo(TkWindow *topo, int ativo);
void mos_tk13_topo_moveu(TkWindow *topo, int x, int y, int w, int h);
void mos_tk13_erro_x(Display *display, int codigo, int pedido, XID recurso);
void mos_tk13_mapeia_topo(TkWindow *w, int sim);          /* tk_onda13_janela.c */
void mos_tk13_topo_iconificado(TkWindow *topo, int sim);  /* tk_onda13_wm.c */

/* janelas nativas (tk_onda13_mac.c) */
void mos_tk13_ns_cria(MacDrawable *md, int x, int y, int w, int h, const char *titulo);
void mos_tk13_ns_mostra(MacDrawable *md, int sim);
void mos_tk13_ns_quadro(MacDrawable *md, int x, int y, int w, int h);
void mos_tk13_ns_titulo(MacDrawable *md, const char *titulo);
void mos_tk13_ns_destroi(MacDrawable *md);
void mos_tk13_ns_exibe(MacDrawable *md);
void mos_tk13_ns_frente(MacDrawable *md);
void mos_tk13_ns_iconifica(MacDrawable *md, int sim);
int mos_tk13_ns_processa(int esperar_ms);   /* drena eventos do AppKit; 1 se tratou algum */
void mos_tk13_ns_beep(void);
int mos_tk13_ns_tela(int *w, int *h);
int mos_tk13_ns_frente_app(void);
void mos_tk13_ns_ponteiro(int *x, int *y);
void mos_tk13_ns_cursor(const char *nome);
int mos_tk13_ns_area_copia(char *buf, int cap);    /* texto do pasteboard; -1 se vazio */
void mos_tk13_ns_copia(const char *texto);
void mos_tk13_ns_atributos(MacDrawable *md, double alfa, int topo_sempre);
void mos_tk13_ns_sobre(void);

/* CoreText (tk_onda13_fonte.c) */
void *mos_tk13_ct_fonte(const char *familia, double px, int negrito, int italico);
void mos_tk13_ct_metricas(void *ct, double *asc, double *desc, double *lead);
double mos_tk13_ct_avanco(void *ct, const unsigned short *u, int n, double *avancos);
void mos_tk13_ct_desenha(MacDrawable *md, void *ct, const unsigned short *u, int n, double x, double y,
                         unsigned long cor, XRectangle *recorte);
void mos_tk13_cg_solta(MacDrawable *md);
int mos_tk13_cmd_font(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]);

/* desenho (tk_onda13_xlib.c) */
typedef struct mos_tk13_alvo {
    unsigned int *pix;
    int stride, w, h;               /* do buffer */
    int ox, oy;                     /* origem do drawable no buffer */
    XRectangle vis;                 /* recorte do drawable (coordenadas do buffer) */
    mos_tk13_reg *clip;             /* recorte do GC (coordenadas do drawable, já com a origem do clip) */
    int clip_x, clip_y;
    MacDrawable *clip_bitmap;       /* máscara de recorte em bitmap */
    GC gc;
    MacDrawable *md;
} mos_tk13_alvo;
int mos_tk13_alvo_de(Drawable d, GC gc, mos_tk13_alvo *a);
void mos_tk13_ponto(mos_tk13_alvo *a, int x, int y, unsigned int cor);
void mos_tk13_span(mos_tk13_alvo *a, int x0, int x1, int y);   /* x0 <= x < x1, cor/stipple/função do GC */
void mos_tk13_retangulo(mos_tk13_alvo *a, int x, int y, int w, int h);
void mos_tk13_poligono(mos_tk13_alvo *a, const double *xy, int n, int regra);
unsigned int mos_tk13_pixel_rgb(unsigned long pixel);
int mos_tk13_visivel(mos_tk13_alvo *a, int x, int y);
void mos_tk13_ponto_alfa(mos_tk13_alvo *a, int x, int y, int alfa);   /* cor do GC com cobertura alfa/255 */        /* x,y no drawable: passa no recorte */

/* regiões */
mos_tk13_reg *mos_tk13_reg_nova(void);
void mos_tk13_reg_rect(mos_tk13_reg *r, int x, int y, int w, int h);

/* cores (tk_onda13_cor.c) */
int mos_tk13_cor_nome(const char *nome, XColor *c);
const char *mos_tk13_nome_rgb(unsigned r, unsigned g, unsigned b);

/* teclado (tk_onda13_bind.c) */
KeySym mos_tk13_keysym_nome(const char *nome);
const char *mos_tk13_nome_keysym(KeySym ks);
int mos_tk13_utf8_de(unsigned int cp, char *buf);
unsigned int mos_tk13_ks_para_unicode(KeySym ks);
KeySym mos_tk13_unicode_para_ks(unsigned int cp);
void mos_tk13_bind_janela(TkWindow *w, XEvent *ev);
int mos_tk13_ev_add(Tcl_Interp *interp, TkMainInfo *m, const char *virtual, int n, Tcl_Obj *const seqs[]);
int mos_tk13_ev_delete(Tcl_Interp *interp, TkMainInfo *m, const char *virtual, int n, Tcl_Obj *const seqs[]);
int mos_tk13_ev_info(Tcl_Interp *interp, TkMainInfo *m, const char *virtual);
int mos_tk13_ev_parse_um(Tcl_Interp *interp, const char *s, int *tipo, unsigned long *detalhe, unsigned *mods,
                         int *conta);

/* imagens (tk_onda13_imagem.c) */
void mos_tk13_imagens_init(void);
void mos_tk13_foto_init(void);                 /* tk_onda13_foto.c */
int mos_tk13_cmd_image(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]);

/* opções (tk_onda13_opcao.c) */
const char *mos_tk13_opcao_db(TkWindow *w, const char *nome, const char *classe);
void mos_tk13_opcao_limpa(TkMainInfo *m);
int mos_tk13_pixels_double(Tcl_Interp *interp, Tk_Window tkwin, const char *str, double *d);

/* comandos Tcl (tk_onda13_cmds.c) */
int mos_tk13_cmds_init(Tcl_Interp *interp, TkMainInfo *m);
int mos_tk13_cria_frame(Tcl_Interp *interp, Tk_Window pai, const char *caminho, int topo, int objc,
                        Tcl_Obj *const objv[], Tk_Window *saida);

/* geometria (tk_onda13_geom.c) */
void mos_tk13_geom_morreu(TkWindow *w);
int mos_tk13_cmd_place(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]);
TkWindow *mos_tk13_foco_ultimo(TkWindow *w);   /* tk_onda13_evento.c */

/* wm (tk_onda13_wm.c) */
typedef struct TkWmInfo {
    TkWindow *winPtr;
    char *titulo, *icone_nome, *classe_cmd;
    int x, y, w, h;                 /* geometria pedida; w/h <= 0: natural */
    int tem_pos, tem_tam;
    int min_w, min_h, max_w, max_h;
    int redim_x, redim_y;
    int estado;                     /* NormalState, IconicState, WithdrawnState */
    int grade, base_w, base_h, inc_w, inc_h, grade_w, grade_h;
    TkWindow *mestre;
    char **protocolos;              /* pares nome/script */
    int n_protocolos;
    double alfa;
    int topo_sempre, override;
    TkWindow **cmap;                /* WM_COLORMAP_WINDOWS */
    int n_cmap;
    char *menu;                     /* -menu da janela de topo */
    int geom_pendente, ja_mapeada;
    TkWindow *container;            /* janela embutida (-use): o contêiner */
    TkWindow *barra_alca;           /* barra de rolagem que deixa o canto da alça de redimensionar */
    struct TkWmInfo *prox;
} TkWmInfo;
TkWmInfo *mos_tk13_wm(TkWindow *w);
void mos_tk13_wm_geometria(TkWindow *w);
int mos_tk13_cmd_wm(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]);

/* seleção (tk_onda13_evento.c) */
typedef struct TkSelHandler {
    Atom selection, target, format;
    Tk_SelectionProc *proc;
    ClientData clientData;
    int size;
    struct TkSelHandler *nextPtr;
} TkSelHandler;

#define MOS_TK13_PANICO(m) Tcl_Panic("%s", m)
#define TKW(t) ((TkWindow *)(t))
#endif
