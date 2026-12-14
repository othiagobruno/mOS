/*
 * mOS libSystem — Tk 8.5 (onda 13): o núcleo das imagens (tipos, mestres, instâncias, o comando "image") e o tipo
 * de imagem "bitmap".
 *   Mensagens e listas medidas no Tk 8.5 do macOS: "image option ?args?", os subcomandos do image, "image type
 *   \"%s\" doesn't exist", "image \"%s\" doesn't exist", "images may not be named the same as the main window", o
 *   nome automático "imageN" (o contador anda a cada criação sem nome, mesmo as que falham), "image names" do mais
 *   novo para o mais velho, "image types" = "photo bitmap", e as opções do bitmap (-background -data -file
 *   -foreground -maskdata -maskfile, foreground padrão #000000, subcomandos cget/configure).
 */
#include "tk_onda13_int.h"

typedef struct mestre {
    Tk_ImageType *tipo;   /* NULL depois de apagada (as instâncias ainda vivas a seguram) */
    int antigo;           /* o tipo é do estilo antigo (argv em char*) */
    ClientData dados;
    int w, h;
    Tcl_Interp *interp;
    TkMainInfo *main;
    char *nome;
    struct instancia *inst;
    struct mestre *prox;
} mestre;
typedef struct instancia {
    mestre *m;
    ClientData dados;
    Tk_ImageChangedProc *muda;
    ClientData cd;
    Tk_Window tkwin;
    struct instancia *prox;
} instancia;
static mestre *mestres;
static int contador;
static int tipos_ok;

typedef int (antigo_cria)(Tcl_Interp *interp, char *name, int argc, char **argv, Tk_ImageType *typePtr,
                          Tk_ImageMaster master, ClientData *masterDataPtr);

/* ================================================================ registro de tipos */
void Tk_CreateImageType(Tk_ImageType *typePtr) {
    for (Tk_ImageType *t = mos_tk13_g.tipos_imagem; t; t = t->nextPtr)
        if (t == typePtr) return;
    typePtr->nextPtr = mos_tk13_g.tipos_imagem;
    mos_tk13_g.tipos_imagem = typePtr;
}
void Tk_CreateOldImageType(Tk_ImageType *typePtr) {
    for (Tk_ImageType *t = mos_tk13_g.tipos_imagem_antigos; t; t = t->nextPtr)
        if (t == typePtr) return;
    typePtr->nextPtr = mos_tk13_g.tipos_imagem_antigos;
    mos_tk13_g.tipos_imagem_antigos = typePtr;
}
static Tk_ImageType *acha_tipo(const char *nome, int *antigo) {
    for (Tk_ImageType *t = mos_tk13_g.tipos_imagem; t; t = t->nextPtr)
        if (!strcmp(t->name, nome)) {
            *antigo = 0;
            return t;
        }
    for (Tk_ImageType *t = mos_tk13_g.tipos_imagem_antigos; t; t = t->nextPtr)
        if (!strcmp(t->name, nome)) {
            *antigo = 1;
            return t;
        }
    return 0;
}

/* ================================================================ mestres */
static mestre *acha_mestre(TkMainInfo *m, const char *nome) {
    for (mestre *k = mestres; k; k = k->prox)
        if (k->main == m && !strcmp(k->nome, nome)) return k;
    return 0;
}
static TkMainInfo *main_de(Tcl_Interp *interp) {
    Tk_Window w = interp ? Tk_MainWindow(interp) : 0;
    return w ? TKW(w)->mainPtr : 0;
}
static void solta_mestre(mestre *m) {
    for (mestre **pp = &mestres; *pp; pp = &(*pp)->prox)
        if (*pp == m) {
            *pp = m->prox;
            break;
        }
    free(m->nome);
    free(m);
}
static void apaga_mestre(mestre *m) {
    if (m->tipo) {
        Tk_ImageType *t = m->tipo;
        m->tipo = 0;
        t->deleteProc(m->dados);
        m->dados = 0;
    }
    /* as instâncias vivas ficam sabendo que a imagem sumiu */
    Tk_ImageChanged((Tk_ImageMaster)m, 0, 0, 0, 0, 0, 0);
    if (!m->inst) solta_mestre(m);
}
void Tk_ImageChanged(Tk_ImageMaster imageMaster, int x, int y, int width, int height, int imageWidth,
                     int imageHeight) {
    mestre *m = (mestre *)imageMaster;
    if (!m) return;
    m->w = imageWidth;
    m->h = imageHeight;
    for (instancia *i = m->inst; i; i = i->prox) i->muda(i->cd, x, y, width, height, imageWidth, imageHeight);
}
const char *Tk_NameOfImage(Tk_ImageMaster imageMaster) {
    mestre *m = (mestre *)imageMaster;
    return m ? m->nome : "";
}
void Tk_DeleteImage(Tcl_Interp *interp, const char *name) {
    TkMainInfo *mi = main_de(interp);
    mestre *m = mi ? acha_mestre(mi, name) : 0;
    if (m && m->tipo) apaga_mestre(m);
}
ClientData Tk_GetImageMasterData(Tcl_Interp *interp, const char *name, Tk_ImageType **typePtrPtr) {
    TkMainInfo *mi = main_de(interp);
    mestre *m = mi ? acha_mestre(mi, name) : 0;
    if (!m || !m->tipo) {
        if (typePtrPtr) *typePtrPtr = 0;
        return 0;
    }
    if (typePtrPtr) *typePtrPtr = m->tipo;
    return m->dados;
}
void TkDeleteAllImages(TkMainInfo *mainPtr) {
    for (mestre *m = mestres, *n; m; m = n) {
        n = m->prox;
        if (m->main != mainPtr) continue;
        if (m->tipo) {
            Tk_ImageType *t = m->tipo;
            m->tipo = 0;
            t->deleteProc(m->dados);
        }
        /* instâncias que sobraram ficam órfãs: o mestre não aponta mais para o main que morre */
        for (instancia *i = m->inst; i; i = i->prox) i->m = 0;
        m->inst = 0;
        solta_mestre(m);
    }
}

/* ================================================================ instâncias */
Tk_Image Tk_GetImage(Tcl_Interp *interp, Tk_Window tkwin, const char *name, Tk_ImageChangedProc *changeProc,
                     ClientData clientData) {
    mestre *m = acha_mestre(TKW(tkwin)->mainPtr, name);
    if (!m || !m->tipo) {
        if (interp) mos_tk13_erro(interp, "image \"%s\" doesn't exist", name);
        return 0;
    }
    instancia *i = mos_tk13_alloc(sizeof *i);
    i->m = m;
    i->dados = m->tipo->getProc(tkwin, m->dados);
    i->muda = changeProc;
    i->cd = clientData;
    i->tkwin = tkwin;
    i->prox = m->inst;
    m->inst = i;
    return (Tk_Image)i;
}
void Tk_FreeImage(Tk_Image image) {
    instancia *i = (instancia *)image;
    if (!i) return;
    mestre *m = i->m;
    if (m) {
        if (m->tipo) m->tipo->freeProc(i->dados, Tk_Display(i->tkwin));
        for (instancia **pp = &m->inst; *pp; pp = &(*pp)->prox)
            if (*pp == i) {
                *pp = i->prox;
                break;
            }
        if (!m->tipo && !m->inst) solta_mestre(m);
    }
    free(i);
}
void Tk_RedrawImage(Tk_Image image, int imageX, int imageY, int width, int height, Drawable drawable, int drawableX,
                    int drawableY) {
    instancia *i = (instancia *)image;
    if (!i || !i->m || !i->m->tipo) return;
    mestre *m = i->m;
    if (imageX < 0) {
        width += imageX;
        drawableX -= imageX;
        imageX = 0;
    }
    if (imageY < 0) {
        height += imageY;
        drawableY -= imageY;
        imageY = 0;
    }
    if (imageX + width > m->w) width = m->w - imageX;
    if (imageY + height > m->h) height = m->h - imageY;
    if (width <= 0 || height <= 0) return;
    m->tipo->displayProc(i->dados, Tk_Display(i->tkwin), drawable, imageX, imageY, width, height, drawableX,
                         drawableY);
}
void Tk_SizeOfImage(Tk_Image image, int *widthPtr, int *heightPtr) {
    instancia *i = (instancia *)image;
    *widthPtr = i && i->m ? i->m->w : 0;
    *heightPtr = i && i->m ? i->m->h : 0;
}
int Tk_PostscriptImage(Tk_Image image, Tcl_Interp *interp, Tk_Window tkwin, Tk_PostscriptInfo psinfo, int x, int y,
                       int width, int height, int prepass) {
    instancia *i = (instancia *)image;
    if (!i || !i->m || !i->m->tipo) return TCL_OK;
    mestre *m = i->m;
    if (m->tipo->postscriptProc)
        return m->tipo->postscriptProc(m->dados, interp, tkwin, psinfo, x, y, width, height, prepass);
    if (prepass) return TCL_OK;
    /* sem procedimento próprio: desenha a imagem num Pixmap sobre o fundo da janela e manda os pixels */
    if (width <= 0 || height <= 0) return TCL_OK;
    Pixmap p = Tk_GetPixmap(Tk_Display(tkwin), Tk_WindowId(tkwin), width, height, Tk_Depth(tkwin));
    MacDrawable *md = mos_tk13_md(p);
    if (!md) return TCL_ERROR;
    unsigned int fundo = 0xffffffffu;
    TkWindow *w = TKW(tkwin);
    if (w->atts.background_pixel != 0 || w->atts.background_pixmap == None)
        fundo = 0xff000000u | mos_tk13_pixel_rgb(w->atts.background_pixel);
    for (int k = 0; k < md->w * md->h; k++) md->pix[k] = fundo;
    Tk_RedrawImage(image, x, y, width, height, p, 0, 0);
    unsigned char *rgb = malloc((size_t)width * (size_t)height * 3);
    if (!rgb) {
        Tk_FreePixmap(Tk_Display(tkwin), p);
        return TCL_ERROR;
    }
    for (int yy = 0; yy < height; yy++)
        for (int xx = 0; xx < width; xx++) {
            unsigned int v = md->pix[yy * md->w + xx];
            unsigned char *q = rgb + ((size_t)yy * (size_t)width + (size_t)xx) * 3;
            q[0] = (unsigned char)(v >> 16);
            q[1] = (unsigned char)(v >> 8);
            q[2] = (unsigned char)v;
        }
    Tk_FreePixmap(Tk_Display(tkwin), p);
    Tk_PhotoImageBlock b;
    b.pixelPtr = rgb;
    b.width = width;
    b.height = height;
    b.pitch = width * 3;
    b.pixelSize = 3;
    b.offset[0] = 0;
    b.offset[1] = 1;
    b.offset[2] = 2;
    b.offset[3] = 0;
    int r = Tk_PostscriptPhoto(interp, &b, psinfo, width, height);
    free(rgb);
    return r;
}

/* ================================================================ comando "image" */
static int cria(Tcl_Interp *interp, Tk_Window principal, int objc, Tcl_Obj *const objv[]) {
    if (objc < 3) {
        Tcl_WrongNumArgs(interp, 2, objv, "type ?name? ?options?");
        return TCL_ERROR;
    }
    const char *tnome = Tcl_GetString(objv[2]);
    int antigo = 0;
    Tk_ImageType *t = acha_tipo(tnome, &antigo);
    if (!t) {
        mos_tk13_erro(interp, "image type \"%s\" doesn't exist", tnome);
        return TCL_ERROR;
    }
    char auto_nome[32];
    const char *nome;
    int primeiro;
    if (objc == 3 || Tcl_GetString(objv[3])[0] == '-') {
        Tcl_CmdInfo ci;
        do snprintf(auto_nome, sizeof auto_nome, "image%d", ++contador);
        while (Tcl_GetCommandInfo(interp, auto_nome, &ci));
        nome = auto_nome;
        primeiro = 3;
    } else {
        nome = Tcl_GetString(objv[3]);
        primeiro = 4;
    }
    if (!strcmp(nome, Tk_PathName(principal))) {
        mos_tk13_erro(interp, "images may not be named the same as the main window");
        return TCL_ERROR;
    }
    TkMainInfo *mi = TKW(principal)->mainPtr;
    mestre *m = acha_mestre(mi, nome);
    if (m) {
        /* substitui a imagem de mesmo nome: as instâncias continuam e passam a mostrar a nova */
        if (m->tipo) {
            for (instancia *i = m->inst; i; i = i->prox) m->tipo->freeProc(i->dados, Tk_Display(i->tkwin));
            Tk_ImageType *velho = m->tipo;
            m->tipo = 0;
            velho->deleteProc(m->dados);
            m->dados = 0;
        }
        /* fica no começo da lista (image names: o mais novo primeiro) */
        for (mestre **pp = &mestres; *pp; pp = &(*pp)->prox)
            if (*pp == m) {
                *pp = m->prox;
                break;
            }
    } else {
        m = mos_tk13_alloc(sizeof *m);
        m->nome = mos_tk13_strdup(nome);
        m->main = mi;
    }
    m->interp = interp;
    m->prox = mestres;
    mestres = m;
    int r;
    ClientData dados = 0;
    if (antigo) {
        int n = objc - primeiro;
        char **argv = mos_tk13_alloc(sizeof(char *) * (size_t)(n + 1));
        for (int i = 0; i < n; i++) argv[i] = Tcl_GetString(objv[primeiro + i]);
        r = ((antigo_cria *)(void *)t->createProc)(interp, m->nome, n, argv, t, (Tk_ImageMaster)m, &dados);
        free(argv);
    } else {
        r = t->createProc(interp, m->nome, objc - primeiro, objv + primeiro, t, (Tk_ImageMaster)m, &dados);
    }
    if (r != TCL_OK) {
        for (instancia *i = m->inst; i; i = i->prox) i->m = 0;
        int tinha = m->inst != 0;
        m->tipo = 0;
        if (!tinha) solta_mestre(m);
        return TCL_ERROR;
    }
    m->tipo = t;
    m->antigo = antigo;
    m->dados = dados;
    for (instancia *i = m->inst; i; i = i->prox) {
        i->dados = t->getProc(i->tkwin, dados);
        i->muda(i->cd, 0, 0, m->w, m->h, m->w, m->h);
    }
    Tcl_SetObjResult(interp, Tcl_NewStringObj(m->nome, -1));
    return TCL_OK;
}
int mos_tk13_cmd_image(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    static const char *const subs[] = {"create", "delete", "height", "inuse", "names", "type", "types", "width", 0};
    enum { I_CREATE, I_DELETE, I_HEIGHT, I_INUSE, I_NAMES, I_TYPE, I_TYPES, I_WIDTH };
    Tk_Window principal = (Tk_Window)cd;
    TkMainInfo *mi = TKW(principal)->mainPtr;
    if (objc < 2) {
        Tcl_WrongNumArgs(interp, 1, objv, "option ?args?");
        return TCL_ERROR;
    }
    int idx;
    if (Tcl_GetIndexFromObj(interp, objv[1], (const char **)subs, "option", 0, &idx) != TCL_OK) return TCL_ERROR;
    switch (idx) {
    case I_CREATE: return cria(interp, principal, objc, objv);
    case I_DELETE:
        for (int i = 2; i < objc; i++) {
            mestre *m = acha_mestre(mi, Tcl_GetString(objv[i]));
            if (!m || !m->tipo) {
                mos_tk13_erro(interp, "image \"%s\" doesn't exist", Tcl_GetString(objv[i]));
                return TCL_ERROR;
            }
            apaga_mestre(m);
        }
        return TCL_OK;
    case I_NAMES:
    case I_TYPES: {
        if (objc != 2) {
            Tcl_WrongNumArgs(interp, 2, objv, 0);
            return TCL_ERROR;
        }
        Tcl_Obj *l = Tcl_NewListObj(0, 0);
        if (idx == I_NAMES) {
            /* o Tk lista na ordem da tabela de hash dos nomes (imageTable): monta uma com as imagens na ordem em
               que foram criadas (a lista guarda a mais nova primeiro) e percorre */
            int n = 0;
            for (mestre *m = mestres; m; m = m->prox) n++;
            mestre **v = n ? malloc(sizeof *v * (size_t)n) : 0;
            int k = 0;
            for (mestre *m = mestres; m; m = m->prox) v[k++] = m;
            Tcl_HashTable t;
            Tcl_InitHashTable(&t, TCL_STRING_KEYS);
            for (int i = n - 1; i >= 0; i--) {
                int novo;
                if (v[i]->main == mi && v[i]->tipo) Tcl_CreateHashEntry(&t, v[i]->nome, &novo);
            }
            Tcl_HashSearch hs;
            for (Tcl_HashEntry *h = Tcl_FirstHashEntry(&t, &hs); h; h = Tcl_NextHashEntry(&hs))
                Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(Tcl_GetHashKey(&t, h), -1));
            Tcl_DeleteHashTable(&t);
            free(v);
        } else {
            for (Tk_ImageType *t = mos_tk13_g.tipos_imagem; t; t = t->nextPtr)
                Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(t->name, -1));
            for (Tk_ImageType *t = mos_tk13_g.tipos_imagem_antigos; t; t = t->nextPtr)
                Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(t->name, -1));
        }
        Tcl_SetObjResult(interp, l);
        return TCL_OK;
    }
    default: {
        if (objc != 3) {
            Tcl_WrongNumArgs(interp, 2, objv, "name");
            return TCL_ERROR;
        }
        mestre *m = acha_mestre(mi, Tcl_GetString(objv[2]));
        if (!m || !m->tipo) {
            mos_tk13_erro(interp, "image \"%s\" doesn't exist", Tcl_GetString(objv[2]));
            return TCL_ERROR;
        }
        switch (idx) {
        case I_HEIGHT: Tcl_SetObjResult(interp, Tcl_NewIntObj(m->h)); break;
        case I_WIDTH: Tcl_SetObjResult(interp, Tcl_NewIntObj(m->w)); break;
        case I_TYPE: Tcl_SetObjResult(interp, Tcl_NewStringObj(m->tipo->name, -1)); break;
        case I_INUSE: Tcl_SetObjResult(interp, Tcl_NewBooleanObj(m->inst != 0)); break;
        }
        return TCL_OK;
    }
    }
}

/* ================================================================ tipo "bitmap" */
typedef struct bmap {
    Tk_ImageMaster tk;
    Tcl_Interp *interp;
    Tcl_Command cmd;
    int w, h;
    char *bits, *mascara;      /* XBM: (w + 7) / 8 bytes por linha, bit 0 = pixel da esquerda */
    char *fg, *bg, *data, *file, *maskdata, *maskfile;
    struct bmap_inst *inst;
} bmap;
typedef struct bmap_inst {
    bmap *b;
    Tk_Window tkwin;
    XColor *fg, *bg;
    int refs;
    struct bmap_inst *prox;
} bmap_inst;
static const char *const bmap_opcoes[] = {"-background", "-data", "-file", "-foreground", "-maskdata", "-maskfile", 0};
static char **bmap_campo(bmap *b, int i) {
    switch (i) {
    case 0: return &b->bg;
    case 1: return &b->data;
    case 2: return &b->file;
    case 3: return &b->fg;
    case 4: return &b->maskdata;
    default: return &b->maskfile;
    }
}
static int bit_de(const char *bits, int w, int x, int y) { return (bits[y * ((w + 7) / 8) + x / 8] >> (x & 7)) & 1; }
static void bmap_instancias(bmap *b) {
    for (bmap_inst *i = b->inst; i; i = i->prox) {
        if (i->fg) Tk_FreeColor(i->fg);
        if (i->bg) Tk_FreeColor(i->bg);
        i->fg = Tk_GetColor(b->interp, i->tkwin, b->fg ? b->fg : "#000000");
        i->bg = b->bg && *b->bg ? Tk_GetColor(b->interp, i->tkwin, b->bg) : 0;
        if (!i->fg) Tcl_ResetResult(b->interp);
    }
}
static int bmap_le(Tcl_Interp *interp, const char *data, const char *file, int *w, int *h, char **bits) {
    *bits = 0;
    *w = *h = 0;
    if (data && *data) {
        *bits = TkGetBitmapData(interp, (char *)data, 0, w, h, 0, 0);
        return *bits ? TCL_OK : TCL_ERROR;
    }
    if (file && *file) {
        *bits = TkGetBitmapData(interp, 0, (char *)file, w, h, 0, 0);
        return *bits ? TCL_OK : TCL_ERROR;
    }
    return TCL_OK;
}
static int bmap_configura(Tcl_Interp *interp, bmap *b, int objc, Tcl_Obj *const objv[]) {
    if (objc & 1) {
        mos_tk13_erro(interp, "value for \"%s\" missing", Tcl_GetString(objv[objc - 1]));
        return TCL_ERROR;
    }
    for (int i = 0; i < objc; i += 2) {
        int k;
        if (Tcl_GetIndexFromObj(0, objv[i], (const char **)bmap_opcoes, "option", 0, &k) != TCL_OK) {
            mos_tk13_erro(interp, "unknown option \"%s\"", Tcl_GetString(objv[i]));
            return TCL_ERROR;
        }
        char **c = bmap_campo(b, k);
        free(*c);
        *c = mos_tk13_strdup(Tcl_GetString(objv[i + 1]));
    }
    int w, h, mw, mh;
    char *bits, *masc;
    if (bmap_le(interp, b->data, b->file, &w, &h, &bits) != TCL_OK) return TCL_ERROR;
    if (bmap_le(interp, b->maskdata, b->maskfile, &mw, &mh, &masc) != TCL_OK) {
        if (bits) Tcl_Free(bits);
        return TCL_ERROR;
    }
    if (masc && !bits) {
        Tcl_Free(masc);
        mos_tk13_erro(interp, "can't have mask without bitmap");
        return TCL_ERROR;
    }
    if (masc && (mw != w || mh != h)) {
        Tcl_Free(masc);
        Tcl_Free(bits);
        mos_tk13_erro(interp, "bitmap and mask have different sizes");
        return TCL_ERROR;
    }
    if (b->bits) Tcl_Free(b->bits);
    if (b->mascara) Tcl_Free(b->mascara);
    b->bits = bits;
    b->mascara = masc;
    b->w = w;
    b->h = h;
    bmap_instancias(b);
    Tk_ImageChanged(b->tk, 0, 0, w, h, w, h);
    return TCL_OK;
}
static Tcl_Obj *bmap_linha(bmap *b, int i) {
    Tcl_Obj *l = Tcl_NewListObj(0, 0);
    Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(bmap_opcoes[i], -1));
    Tcl_ListObjAppendElement(0, l, Tcl_NewObj());
    Tcl_ListObjAppendElement(0, l, Tcl_NewObj());
    Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(i == 3 ? "#000000" : "", -1));
    const char *v = *bmap_campo(b, i);
    Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(v ? v : "", -1));
    return l;
}
static int bmap_cmd(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    bmap *b = cd;
    static const char *const subs[] = {"cget", "configure", 0};
    if (objc < 2) {
        Tcl_WrongNumArgs(interp, 1, objv, "option ?arg ...?");
        return TCL_ERROR;
    }
    int idx;
    if (Tcl_GetIndexFromObj(interp, objv[1], (const char **)subs, "option", 0, &idx) != TCL_OK) return TCL_ERROR;
    if (idx == 0) {
        if (objc != 3) {
            Tcl_WrongNumArgs(interp, 2, objv, "option");
            return TCL_ERROR;
        }
        int k;
        if (Tcl_GetIndexFromObj(0, objv[2], (const char **)bmap_opcoes, "option", 0, &k) != TCL_OK) {
            mos_tk13_erro(interp, "unknown option \"%s\"", Tcl_GetString(objv[2]));
            return TCL_ERROR;
        }
        const char *v = *bmap_campo(b, k);
        Tcl_SetObjResult(interp, Tcl_NewStringObj(v ? v : (k == 3 ? "#000000" : ""), -1));
        return TCL_OK;
    }
    if (objc == 2) {
        Tcl_Obj *l = Tcl_NewListObj(0, 0);
        for (int i = 0; bmap_opcoes[i]; i++) Tcl_ListObjAppendElement(0, l, bmap_linha(b, i));
        Tcl_SetObjResult(interp, l);
        return TCL_OK;
    }
    if (objc == 3) {
        int k;
        if (Tcl_GetIndexFromObj(0, objv[2], (const char **)bmap_opcoes, "option", 0, &k) != TCL_OK) {
            mos_tk13_erro(interp, "unknown option \"%s\"", Tcl_GetString(objv[2]));
            return TCL_ERROR;
        }
        Tcl_SetObjResult(interp, bmap_linha(b, k));
        return TCL_OK;
    }
    return bmap_configura(interp, b, objc - 2, objv + 2);
}
static void bmap_cmd_morreu(ClientData cd) {
    bmap *b = cd;
    b->cmd = 0;
    if (b->tk) Tk_DeleteImage(b->interp, Tk_NameOfImage(b->tk));
}
static int bmap_cria(Tcl_Interp *interp, char *name, int objc, Tcl_Obj *const objv[], Tk_ImageType *typePtr,
                     Tk_ImageMaster master, ClientData *masterDataPtr) {
    (void)typePtr;
    bmap *b = mos_tk13_alloc(sizeof *b);
    b->tk = master;
    b->interp = interp;
    b->fg = mos_tk13_strdup("#000000");
    if (bmap_configura(interp, b, objc, objv) != TCL_OK) {
        for (int i = 0; i < 6; i++) free(*bmap_campo(b, i));
        free(b);
        return TCL_ERROR;
    }
    b->cmd = Tcl_CreateObjCommand(interp, name, bmap_cmd, b, bmap_cmd_morreu);
    *masterDataPtr = b;
    return TCL_OK;
}
static ClientData bmap_get(Tk_Window tkwin, ClientData md) {
    bmap *b = md;
    for (bmap_inst *i = b->inst; i; i = i->prox)
        if (i->tkwin == tkwin) {
            i->refs++;
            return i;
        }
    bmap_inst *i = mos_tk13_alloc(sizeof *i);
    i->b = b;
    i->tkwin = tkwin;
    i->refs = 1;
    i->fg = Tk_GetColor(b->interp, tkwin, b->fg ? b->fg : "#000000");
    i->bg = b->bg && *b->bg ? Tk_GetColor(b->interp, tkwin, b->bg) : 0;
    i->prox = b->inst;
    b->inst = i;
    return i;
}
static void bmap_display(ClientData id, Display *display, Drawable drawable, int imageX, int imageY, int width,
                         int height, int drawableX, int drawableY) {
    (void)display;
    bmap_inst *i = id;
    bmap *b = i->b;
    if (!b->bits) return;
    mos_tk13_alvo a;
    if (!mos_tk13_alvo_de(drawable, 0, &a)) return;
    unsigned int fg = 0xff000000u | (i->fg ? mos_tk13_pixel_rgb(i->fg->pixel) : 0);
    unsigned int bg = i->bg ? 0xff000000u | mos_tk13_pixel_rgb(i->bg->pixel) : 0;
    for (int y = 0; y < height; y++)
        for (int x = 0; x < width; x++) {
            int sx = imageX + x, sy = imageY + y;
            if (sx >= b->w || sy >= b->h) continue;
            if (b->mascara && !bit_de(b->mascara, b->w, sx, sy)) continue;
            if (bit_de(b->bits, b->w, sx, sy)) mos_tk13_ponto(&a, drawableX + x, drawableY + y, fg);
            else if (i->bg) mos_tk13_ponto(&a, drawableX + x, drawableY + y, bg);
        }
    mos_tk13_md_sujo(a.md);
}
static void bmap_free(ClientData id, Display *display) {
    (void)display;
    bmap_inst *i = id;
    if (--i->refs > 0) return;
    bmap *b = i->b;
    for (bmap_inst **pp = &b->inst; *pp; pp = &(*pp)->prox)
        if (*pp == i) {
            *pp = i->prox;
            break;
        }
    if (i->fg) Tk_FreeColor(i->fg);
    if (i->bg) Tk_FreeColor(i->bg);
    free(i);
}
static void bmap_delete(ClientData md) {
    bmap *b = md;
    b->tk = 0;
    if (b->cmd) Tcl_DeleteCommandFromToken(b->interp, b->cmd);
    if (b->bits) Tcl_Free(b->bits);
    if (b->mascara) Tcl_Free(b->mascara);
    for (int i = 0; i < 6; i++) free(*bmap_campo(b, i));
    free(b);
}
static void ps_hex(Tcl_Interp *interp, const char *bits, int w, int x, int y, int width, int height, int inverte) {
    char buf[8];
    int n = 0;
    for (int yy = height - 1; yy >= 0; yy--) {
        int v = 0, k = 0;
        for (int xx = 0; xx < width; xx++) {
            int bit = bit_de(bits, w, x + xx, y + yy);
            if (inverte) bit = !bit;
            v = (v << 1) | bit;
            if (++k == 8) {
                snprintf(buf, sizeof buf, "%02x", v);
                Tcl_AppendResult(interp, buf, (char *)0);
                v = k = 0;
                if (++n == 30) {
                    Tcl_AppendResult(interp, "\n", (char *)0);
                    n = 0;
                }
            }
        }
        if (k) {
            snprintf(buf, sizeof buf, "%02x", v << (8 - k));
            Tcl_AppendResult(interp, buf, (char *)0);
        }
    }
}
static int bmap_ps(ClientData md, Tcl_Interp *interp, Tk_Window tkwin, Tk_PostscriptInfo psinfo, int x, int y,
                   int width, int height, int prepass) {
    bmap *b = md;
    if (prepass || !b->bits) return TCL_OK;
    char buf[200];
    if (b->bg && *b->bg) {
        XColor *c = Tk_GetColor(interp, tkwin, b->bg);
        if (c) {
            if (Tk_PostscriptColor(interp, psinfo, c) != TCL_OK) return TCL_ERROR;
            Tk_FreeColor(c);
        }
        snprintf(buf, sizeof buf, "0 0 moveto %d 0 rlineto 0 %d rlineto %d 0 rlineto closepath fill\n", width, height,
                 -width);
        Tcl_AppendResult(interp, buf, (char *)0);
    }
    XColor *c = Tk_GetColor(interp, tkwin, b->fg ? b->fg : "#000000");
    if (c) {
        if (Tk_PostscriptColor(interp, psinfo, c) != TCL_OK) return TCL_ERROR;
        Tk_FreeColor(c);
    }
    snprintf(buf, sizeof buf, "%d %d true matrix {<", width, height);
    Tcl_AppendResult(interp, buf, (char *)0);
    ps_hex(interp, b->bits, b->w, x, y, width, height, 0);
    Tcl_AppendResult(interp, ">} imagemask\n", (char *)0);
    return TCL_OK;
}
static Tk_ImageType tipo_bitmap = {"bitmap", bmap_cria, bmap_get, bmap_display, bmap_free, bmap_delete, bmap_ps, 0, 0};

void mos_tk13_imagens_init(void) {
    if (tipos_ok) return;
    tipos_ok = 1;
    Tk_CreateImageType(&tipo_bitmap);
    mos_tk13_foto_init();
}
