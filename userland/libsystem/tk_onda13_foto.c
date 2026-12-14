/*
 * mOS libSystem — Tk 8.5 (onda 13): o tipo de imagem "photo" (Tk_FindPhoto, Tk_PhotoPutBlock e família, o comando
 * da imagem) e os formatos PPM e GIF.
 *   Os pixels ficam em RGBA de 8 bits (alfa 0 = transparente). O desenho mistura pelo alfa direto no buffer do
 *   drawable (tk_onda13_xlib.c), com -gamma e -palette aplicados na hora de desenhar.
 *   Medido no Tk 8.5 do macOS e reproduzido aqui: as opções e a saída de configure (-data -format -file -gamma
 *   -height -palette -width), as listas de opções de copy/data/put/read/write e as mensagens ("unrecognized option",
 *   "the \"-to\" option requires one to four integer values", "value(s) for the -zoom option must be positive",
 *   "coordinates for -from option extend outside image", "%s get: coordinates out of range", "bad compositing rule",
 *   "all elements of color list must have the same number of elements", "can't parse color", "couldn't recognize
 *   image data", "image format \"%s\" is not supported", "image string format \"%s\" is not supported"); uma
 *   coordenada só vale para x e y; -subsample 0 não copia nada; -subsample negativo espelha; o cget de opção
 *   desconhecida devolve a mensagem sem erro; o PPM só em P5/P6 (o P3 ASCII não é reconhecido); o GIF lê de arquivo
 *   e de string (binária ou base64) e só grava em arquivo; os pixels com alfa 0 viram o índice transparente do GIF;
 *   a cinza de -grayscale é (11 r + 16 g + 5 b + 16) / 32.
 */
#include "tk_onda13_int.h"

double pow(double, double);

typedef struct foto {
    Tk_ImageMaster tk;
    Tcl_Interp *interp;
    Tcl_Command cmd;
    int w, h;         /* tamanho atual */
    int uw, uh;       /* -width / -height (0 = cresce sozinha) */
    unsigned char *pix;
    double gamma;
    char *palette, *file;
    Tcl_Obj *data, *format;
    int n_inst;
} foto;
typedef struct foto_inst {
    foto *f;
    int refs;
} foto_inst;
static Tk_ImageType tipo_foto;

#define MEM_ERRO "not enough free memory for image buffer"

/* ================================================================ tamanho e blocos */
static int muda_tamanho(foto *f, int w, int h) {
    if (f->uw > 0) w = f->uw;
    if (f->uh > 0) h = f->uh;
    if (w < 0) w = 0;
    if (h < 0) h = 0;
    if (w == f->w && h == f->h) return TCL_OK;
    unsigned char *n = 0;
    if (w > 0 && h > 0) {
        n = calloc((size_t)w * (size_t)h, 4);
        if (!n) return TCL_ERROR;
        int cw = w < f->w ? w : f->w, ch = h < f->h ? h : f->h;
        for (int y = 0; y < ch; y++) memcpy(n + (size_t)y * w * 4, f->pix + (size_t)y * f->w * 4, (size_t)cw * 4);
    }
    free(f->pix);
    f->pix = n;
    f->w = w;
    f->h = h;
    return TCL_OK;
}
Tk_PhotoHandle Tk_FindPhoto(Tcl_Interp *interp, const char *imageName) {
    Tk_ImageType *t;
    ClientData d = Tk_GetImageMasterData(interp, imageName, &t);
    return t == &tipo_foto ? (Tk_PhotoHandle)d : 0;
}
int Tk_PhotoGetImage(Tk_PhotoHandle handle, Tk_PhotoImageBlock *b) {
    foto *f = handle;
    b->pixelPtr = f->pix;
    b->width = f->w;
    b->height = f->h;
    b->pitch = f->w * 4;
    b->pixelSize = 4;
    b->offset[0] = 0;
    b->offset[1] = 1;
    b->offset[2] = 2;
    b->offset[3] = 3;
    return 1;
}
void Tk_PhotoGetSize(Tk_PhotoHandle handle, int *widthPtr, int *heightPtr) {
    foto *f = handle;
    *widthPtr = f->w;
    *heightPtr = f->h;
}
void Tk_PhotoBlank(Tk_PhotoHandle handle) {
    foto *f = handle;
    if (f->pix) memset(f->pix, 0, (size_t)f->w * (size_t)f->h * 4);
    Tk_ImageChanged(f->tk, 0, 0, f->w, f->h, f->w, f->h);
}
static int falha(Tcl_Interp *interp) {
    if (interp) mos_tk13_erro(interp, MEM_ERRO);
    return TCL_ERROR;
}
int Tk_PhotoExpand(Tcl_Interp *interp, Tk_PhotoHandle handle, int width, int height) {
    foto *f = handle;
    if (width <= f->w) width = f->w;
    if (height <= f->h) height = f->h;
    if (width == f->w && height == f->h) return TCL_OK;
    if (muda_tamanho(f, width, height) != TCL_OK) return falha(interp);
    Tk_ImageChanged(f->tk, 0, 0, 0, 0, f->w, f->h);
    return TCL_OK;
}
int Tk_PhotoSetSize(Tcl_Interp *interp, Tk_PhotoHandle handle, int width, int height) {
    foto *f = handle;
    f->uw = width;
    f->uh = height;
    if (muda_tamanho(f, width > 0 ? width : f->w, height > 0 ? height : f->h) != TCL_OK) return falha(interp);
    Tk_ImageChanged(f->tk, 0, 0, 0, 0, f->w, f->h);
    return TCL_OK;
}
void Tk_PhotoExpand_Panic(Tk_PhotoHandle handle, int width, int height) {
    if (Tk_PhotoExpand(0, handle, width, height) != TCL_OK) Tcl_Panic(MEM_ERRO);
}
void Tk_PhotoSetSize_Panic(Tk_PhotoHandle handle, int width, int height) {
    if (Tk_PhotoSetSize(0, handle, width, height) != TCL_OK) Tcl_Panic(MEM_ERRO);
}
/* lê um pixel do bloco: r, g, b, a */
static void le_bloco(const Tk_PhotoImageBlock *b, int x, int y, unsigned char *rgba) {
    const unsigned char *p = b->pixelPtr + (size_t)y * b->pitch + (size_t)x * b->pixelSize;
    rgba[0] = p[b->offset[0]];
    rgba[1] = p[b->offset[1]];
    rgba[2] = p[b->offset[2]];
    int ao = b->offset[3];
    rgba[3] = (ao >= 0 && ao < b->pixelSize && ao != b->offset[0]) ? p[ao] : 255;
}
static void compoe(unsigned char *d, const unsigned char *s, int regra) {
    if (regra == TK_PHOTO_COMPOSITE_SET || s[3] == 255) {
        memcpy(d, s, 4);
        return;
    }
    if (s[3] == 0) return;
    int a = s[3], na = 255 - a;
    for (int k = 0; k < 3; k++) d[k] = (unsigned char)((s[k] * a + d[k] * na * d[3] / 255 + 127) / 255);
    d[3] = (unsigned char)(a + (d[3] * na + 127) / 255);
}
/* cópia do bloco se ele aponta para os pixels da própria foto (vão mudar de lugar ao crescer) */
static unsigned char *isola(foto *f, Tk_PhotoImageBlock *b, Tk_PhotoImageBlock *copia) {
    *copia = *b;
    if (!f->pix || b->pixelPtr < f->pix || b->pixelPtr >= f->pix + (size_t)f->w * f->h * 4) return 0;
    size_t n = (size_t)b->height * (size_t)b->pitch;
    unsigned char *c = malloc(n ? n : 1);
    if (!c) return 0;
    memcpy(c, b->pixelPtr, n);
    copia->pixelPtr = c;
    return c;
}
int Tk_PhotoPutZoomedBlock(Tcl_Interp *interp, Tk_PhotoHandle handle, Tk_PhotoImageBlock *blockPtr, int x, int y,
                           int width, int height, int zoomX, int zoomY, int subsampleX, int subsampleY, int compRule) {
    foto *f = handle;
    if (zoomX <= 0 || zoomY <= 0 || subsampleX == 0 || subsampleY == 0) return TCL_OK;
    if (blockPtr->width <= 0 || blockPtr->height <= 0) return TCL_OK;
    if (x < 0) {
        width += x;
        x = 0;
    }
    if (y < 0) {
        height += y;
        y = 0;
    }
    if (f->uw > 0 && x + width > f->uw) width = f->uw - x;
    if (f->uh > 0 && y + height > f->uh) height = f->uh - y;
    if (width <= 0 || height <= 0) return TCL_OK;
    Tk_PhotoImageBlock b;
    unsigned char *tmp = isola(f, blockPtr, &b);
    int xf = x + width, yf = y + height;
    if (xf > f->w || yf > f->h) {
        if (muda_tamanho(f, xf > f->w ? xf : f->w, yf > f->h ? yf : f->h) != TCL_OK) {
            free(tmp);
            return falha(interp);
        }
    }
    if (xf > f->w) xf = f->w;
    if (yf > f->h) yf = f->h;
    int ax = subsampleX < 0 ? -subsampleX : subsampleX, ay = subsampleY < 0 ? -subsampleY : subsampleY;
    int bw = (b.width + ax - 1) / ax, bh = (b.height + ay - 1) / ay;   /* amostras do bloco */
    unsigned char s[4];
    for (int yy = y; yy < yf; yy++) {
        int ky = ((yy - y) / zoomY) % bh;
        int sy = subsampleY > 0 ? ky * subsampleY : (b.height - 1) + ky * subsampleY;
        unsigned char *d = f->pix + ((size_t)yy * f->w + x) * 4;
        for (int xx = x; xx < xf; xx++, d += 4) {
            int kx = ((xx - x) / zoomX) % bw;
            int sx = subsampleX > 0 ? kx * subsampleX : (b.width - 1) + kx * subsampleX;
            le_bloco(&b, sx, sy, s);
            compoe(d, s, compRule);
        }
    }
    free(tmp);
    Tk_ImageChanged(f->tk, x, y, xf - x, yf - y, f->w, f->h);
    return TCL_OK;
}
int Tk_PhotoPutBlock(Tcl_Interp *interp, Tk_PhotoHandle handle, Tk_PhotoImageBlock *blockPtr, int x, int y, int width,
                     int height, int compRule) {
    return Tk_PhotoPutZoomedBlock(interp, handle, blockPtr, x, y, width, height, 1, 1, 1, 1, compRule);
}
void Tk_PhotoPutBlock_Panic(Tk_PhotoHandle handle, Tk_PhotoImageBlock *blockPtr, int x, int y, int width, int height,
                            int compRule) {
    if (Tk_PhotoPutBlock(0, handle, blockPtr, x, y, width, height, compRule) != TCL_OK) Tcl_Panic(MEM_ERRO);
}
void Tk_PhotoPutZoomedBlock_Panic(Tk_PhotoHandle handle, Tk_PhotoImageBlock *blockPtr, int x, int y, int width,
                                  int height, int zoomX, int zoomY, int subsampleX, int subsampleY, int compRule) {
    if (Tk_PhotoPutZoomedBlock(0, handle, blockPtr, x, y, width, height, zoomX, zoomY, subsampleX, subsampleY,
                               compRule) != TCL_OK)
        Tcl_Panic(MEM_ERRO);
}
void Tk_PhotoPutBlock_NoComposite(Tk_PhotoHandle handle, Tk_PhotoImageBlock *blockPtr, int x, int y, int width,
                                  int height) {
    Tk_PhotoPutBlock_Panic(handle, blockPtr, x, y, width, height, TK_PHOTO_COMPOSITE_OVERLAY);
}
void Tk_PhotoPutZoomedBlock_NoComposite(Tk_PhotoHandle handle, Tk_PhotoImageBlock *blockPtr, int x, int y, int width,
                                        int height, int zoomX, int zoomY, int subsampleX, int subsampleY) {
    Tk_PhotoPutZoomedBlock_Panic(handle, blockPtr, x, y, width, height, zoomX, zoomY, subsampleX, subsampleY,
                                 TK_PHOTO_COMPOSITE_OVERLAY);
}
void Tk_DitherPhoto(Tk_PhotoHandle handle, int x, int y, int width, int height) {
    /* a tela é truecolor: não há pontilhado a refazer, só o redesenho da área */
    foto *f = handle;
    Tk_ImageChanged(f->tk, x, y, width, height, f->w, f->h);
}
TkRegion TkPhotoGetValidRegion(Tk_PhotoHandle handle) {
    foto *f = handle;
    TkRegion r = TkCreateRegion();
    for (int y = 0; y < f->h; y++) {
        int x = 0;
        while (x < f->w) {
            while (x < f->w && !f->pix[((size_t)y * f->w + x) * 4 + 3]) x++;
            int x0 = x;
            while (x < f->w && f->pix[((size_t)y * f->w + x) * 4 + 3]) x++;
            if (x > x0) {
                XRectangle q = {(short)x0, (short)y, (unsigned short)(x - x0), 1};
                TkUnionRectWithRegion(&q, r, r);
            }
        }
    }
    return r;
}

/* ================================================================ formatos */
typedef int(antigo_fmatch)(Tcl_Channel, const char *, char *, int *, int *);
typedef int(antigo_smatch)(char *, char *, int *, int *);
typedef int(antigo_fread)(Tcl_Interp *, Tcl_Channel, const char *, char *, Tk_PhotoHandle, int, int, int, int, int, int);
typedef int(antigo_sread)(Tcl_Interp *, char *, char *, Tk_PhotoHandle, int, int, int, int, int, int);
typedef int(antigo_fwrite)(Tcl_Interp *, const char *, char *, Tk_PhotoImageBlock *);
typedef int(antigo_swrite)(Tcl_Interp *, Tcl_DString *, char *, Tk_PhotoImageBlock *);
void Tk_CreatePhotoImageFormat(Tk_PhotoImageFormat *formatPtr) {
    Tk_PhotoImageFormat *c = mos_tk13_alloc(sizeof *c);
    *c = *formatPtr;
    c->name = mos_tk13_strdup(formatPtr->name);
    c->nextPtr = mos_tk13_g.formatos;
    mos_tk13_g.formatos = c;
}
void Tk_CreateOldPhotoImageFormat(Tk_PhotoImageFormat *formatPtr) {
    Tk_PhotoImageFormat *c = mos_tk13_alloc(sizeof *c);
    *c = *formatPtr;
    c->name = mos_tk13_strdup(formatPtr->name);
    c->nextPtr = mos_tk13_g.formatos_antigos;
    mos_tk13_g.formatos_antigos = c;
}
static int nome_casa(const char *fmt, const char *nome) { return !strncasecmp(fmt, nome, strlen(nome)); }
/* acha o formato para ler a string; *antigo diz se é do estilo antigo */
static int casa_string(Tcl_Interp *interp, Tcl_Obj *data, Tcl_Obj *fmt, Tk_PhotoImageFormat **out, int *antigo,
                       int *w, int *h, int erro) {
    const char *fs = fmt ? Tcl_GetString(fmt) : 0;
    int achou_nome = 0;
    for (int lista = 0; lista < 2; lista++)
        for (Tk_PhotoImageFormat *p = lista ? mos_tk13_g.formatos_antigos : mos_tk13_g.formatos; p; p = p->nextPtr) {
            if (fs && !nome_casa(fs, p->name)) continue;
            if (fs) achou_nome = 1;
            if (!p->stringMatchProc) continue;
            int ok = lista ? ((antigo_smatch *)(void *)p->stringMatchProc)(Tcl_GetString(data), (char *)fs, w, h)
                           : p->stringMatchProc(data, fmt, w, h, interp);
            if (ok) {
                if (!p->stringReadProc) {
                    if (erro) mos_tk13_erro(interp, "-data option isn't supported for %s images", p->name);
                    return TCL_ERROR;
                }
                *out = p;
                *antigo = lista;
                return TCL_OK;
            }
        }
    if (erro) {
        if (fs && !achou_nome) mos_tk13_erro(interp, "image format \"%s\" is not supported", fs);
        else mos_tk13_erro(interp, "couldn't recognize image data");
    }
    return TCL_ERROR;
}
static int casa_arquivo(Tcl_Interp *interp, Tcl_Channel ch, const char *arq, Tcl_Obj *fmt, Tk_PhotoImageFormat **out,
                        int *antigo, int *w, int *h) {
    const char *fs = fmt ? Tcl_GetString(fmt) : 0;
    int achou_nome = 0;
    for (int lista = 0; lista < 2; lista++)
        for (Tk_PhotoImageFormat *p = lista ? mos_tk13_g.formatos_antigos : mos_tk13_g.formatos; p; p = p->nextPtr) {
            if (fs && !nome_casa(fs, p->name)) continue;
            if (fs) achou_nome = 1;
            if (!p->fileMatchProc) continue;
            Tcl_Seek(ch, 0, SEEK_SET);
            int ok = lista ? ((antigo_fmatch *)(void *)p->fileMatchProc)(ch, arq, (char *)fs, w, h)
                           : p->fileMatchProc(ch, arq, fmt, w, h, interp);
            if (ok) {
                if (!p->fileReadProc) {
                    mos_tk13_erro(interp, "-file option isn't supported for %s images", p->name);
                    return TCL_ERROR;
                }
                Tcl_Seek(ch, 0, SEEK_SET);
                *out = p;
                *antigo = lista;
                return TCL_OK;
            }
        }
    if (fs && !achou_nome) mos_tk13_erro(interp, "image file format \"%s\" is not supported", fs);
    else mos_tk13_erro(interp, "couldn't recognize data in image file \"%s\"", arq);
    return TCL_ERROR;
}
static Tcl_Channel abre(Tcl_Interp *interp, const char *arq, const char *modo) {
    Tcl_Channel ch = Tcl_OpenFileChannel(interp, arq, modo, 0666);
    if (!ch) return 0;
    if (Tcl_SetChannelOption(interp, ch, "-translation", "binary") != TCL_OK) {
        Tcl_Close(0, ch);
        return 0;
    }
    return ch;
}
static int le_arquivo(Tcl_Interp *interp, foto *f, const char *arq, Tcl_Obj *fmt, int dx, int dy, int sx, int sy,
                      int sw, int sh, int ajusta, int encolhe) {
    Tcl_Channel ch = abre(interp, arq, "r");
    if (!ch) return TCL_ERROR;
    Tk_PhotoImageFormat *p;
    int antigo, w, h;
    if (casa_arquivo(interp, ch, arq, fmt, &p, &antigo, &w, &h) != TCL_OK) {
        Tcl_Close(0, ch);
        return TCL_ERROR;
    }
    if (w <= 0 || h <= 0) {
        Tcl_Close(0, ch);
        mos_tk13_erro(interp, "couldn't recognize data in image file \"%s\"", arq);
        return TCL_ERROR;
    }
    if (sw < 0) sw = w - sx;
    if (sh < 0) sh = h - sy;
    if (sw > w - sx) sw = w - sx;
    if (sh > h - sy) sh = h - sy;
    if (ajusta && muda_tamanho(f, w, h) != TCL_OK) {
        Tcl_Close(0, ch);
        return falha(interp);
    }
    if (encolhe && muda_tamanho(f, dx + sw, dy + sh) != TCL_OK) {
        Tcl_Close(0, ch);
        return falha(interp);
    }
    int r = TCL_OK;
    if (sw > 0 && sh > 0) {
        r = antigo ? ((antigo_fread *)(void *)p->fileReadProc)(interp, ch, arq, fmt ? Tcl_GetString(fmt) : 0, f, dx,
                                                                dy, sw, sh, sx, sy)
                   : p->fileReadProc(interp, ch, arq, fmt, f, dx, dy, sw, sh, sx, sy);
    }
    Tcl_Close(0, ch);
    return r;
}
static int le_string(Tcl_Interp *interp, foto *f, Tcl_Obj *data, Tcl_Obj *fmt, int dx, int dy, int ajusta,
                     int erro) {
    Tk_PhotoImageFormat *p;
    int antigo, w, h;
    if (casa_string(interp, data, fmt, &p, &antigo, &w, &h, erro) != TCL_OK) return TCL_ERROR;
    if (w <= 0 || h <= 0) {
        if (erro) mos_tk13_erro(interp, "couldn't recognize image data");
        return TCL_ERROR;
    }
    if (ajusta && muda_tamanho(f, w, h) != TCL_OK) return falha(interp);
    return antigo ? ((antigo_sread *)(void *)p->stringReadProc)(interp, Tcl_GetString(data),
                                                                 fmt ? Tcl_GetString(fmt) : 0, f, dx, dy, w, h, 0, 0)
                  : p->stringReadProc(interp, data, fmt, f, dx, dy, w, h, 0, 0);
}

/* ---------------------------------------------------------------- leitura binária */
static unsigned char *le_tudo(Tcl_Channel ch, int *n) {
    int cap = 65536, k = 0;
    unsigned char *b = malloc((size_t)cap);
    if (!b) return 0;
    for (;;) {
        if (k == cap) {
            unsigned char *nb = realloc(b, (size_t)cap * 2);
            if (!nb) {
                free(b);
                return 0;
            }
            b = nb;
            cap *= 2;
        }
        int r = Tcl_Read(ch, (char *)b + k, cap - k);
        if (r <= 0) break;
        k += r;
    }
    *n = k;
    return b;
}

/* ---------------------------------------------------------------- PPM (P5 e P6) */
typedef struct ppm_cab {
    int tipo, w, h, max, dados;   /* dados: deslocamento dos pixels */
} ppm_cab;
static int ppm_cabecalho(const unsigned char *b, int n, ppm_cab *c) {
    if (n < 2 || b[0] != 'P' || (b[1] != '5' && b[1] != '6')) return 0;
    c->tipo = b[1] - '0';
    int i = 2, v[3];
    for (int k = 0; k < 3; k++) {
        for (;;) {
            while (i < n && (b[i] == ' ' || b[i] == '\t' || b[i] == '\n' || b[i] == '\r')) i++;
            if (i < n && b[i] == '#') {
                while (i < n && b[i] != '\n') i++;
                continue;
            }
            break;
        }
        if (i >= n || b[i] < '0' || b[i] > '9') return 0;
        v[k] = 0;
        while (i < n && b[i] >= '0' && b[i] <= '9') v[k] = v[k] * 10 + (b[i++] - '0');
    }
    if (i >= n) return 0;
    i++;  /* um caractere de espaço depois do máximo */
    c->w = v[0];
    c->h = v[1];
    c->max = v[2];
    c->dados = i;
    return 1;
}
static int ppm_le(Tcl_Interp *interp, const unsigned char *b, int n, const char *arq, Tk_PhotoHandle f, int dx, int dy,
                  int w, int h, int sx, int sy) {
    ppm_cab c;
    if (!ppm_cabecalho(b, n, &c)) {
        mos_tk13_erro(interp, "couldn't read raw PPM header from file \"%s\"", arq);
        return TCL_ERROR;
    }
    if (c.w <= 0 || c.h <= 0) {
        mos_tk13_erro(interp, "PPM image file \"%s\" has dimension(s) <= 0", arq);
        return TCL_ERROR;
    }
    if (c.max <= 0 || c.max >= 256) {
        mos_tk13_erro(interp, "PPM image file \"%s\" has bad maximum intensity value %d", arq, c.max);
        return TCL_ERROR;
    }
    int ps = c.tipo == 6 ? 3 : 1;
    if (n - c.dados < c.w * c.h * ps) {
        mos_tk13_erro(interp, "error reading PPM image file \"%s\": not enough data", arq);
        return TCL_ERROR;
    }
    if (sx + w > c.w) w = c.w - sx;
    if (sy + h > c.h) h = c.h - sy;
    if (w <= 0 || h <= 0) return TCL_OK;
    unsigned char *esc = 0;
    const unsigned char *px = b + c.dados;
    if (c.max != 255) {
        esc = malloc((size_t)c.w * c.h * ps);
        if (!esc) return falha(interp);
        for (int k = 0; k < c.w * c.h * ps; k++) esc[k] = (unsigned char)((px[k] * 255 + c.max / 2) / c.max);
        px = esc;
    }
    Tk_PhotoImageBlock bl;
    bl.pixelPtr = (unsigned char *)px + ((size_t)sy * c.w + sx) * ps;
    bl.width = w;
    bl.height = h;
    bl.pitch = c.w * ps;
    bl.pixelSize = ps;
    bl.offset[0] = 0;
    bl.offset[1] = ps == 3 ? 1 : 0;
    bl.offset[2] = ps == 3 ? 2 : 0;
    bl.offset[3] = 0;
    if (Tk_PhotoExpand(interp, f, dx + w, dy + h) != TCL_OK) {
        free(esc);
        return TCL_ERROR;
    }
    int r = Tk_PhotoPutBlock(interp, f, &bl, dx, dy, w, h, TK_PHOTO_COMPOSITE_SET);
    free(esc);
    return r;
}
static int ppm_fmatch(Tcl_Channel ch, const char *arq, Tcl_Obj *fmt, int *w, int *h, Tcl_Interp *interp) {
    (void)arq; (void)fmt; (void)interp;
    unsigned char b[512];
    int n = Tcl_Read(ch, (char *)b, sizeof b);
    ppm_cab c;
    if (n <= 0 || !ppm_cabecalho(b, n, &c)) return 0;
    *w = c.w;
    *h = c.h;
    return 1;
}
static int ppm_smatch(Tcl_Obj *data, Tcl_Obj *fmt, int *w, int *h, Tcl_Interp *interp) {
    (void)fmt; (void)interp;
    int n;
    unsigned char *b = Tcl_GetByteArrayFromObj(data, &n);
    ppm_cab c;
    if (!ppm_cabecalho(b, n, &c)) return 0;
    *w = c.w;
    *h = c.h;
    return 1;
}
static int ppm_fread(Tcl_Interp *interp, Tcl_Channel ch, const char *arq, Tcl_Obj *fmt, Tk_PhotoHandle f, int dx,
                     int dy, int w, int h, int sx, int sy) {
    (void)fmt;
    int n;
    unsigned char *b = le_tudo(ch, &n);
    if (!b) return falha(interp);
    int r = ppm_le(interp, b, n, arq, f, dx, dy, w, h, sx, sy);
    free(b);
    return r;
}
static int ppm_sread(Tcl_Interp *interp, Tcl_Obj *data, Tcl_Obj *fmt, Tk_PhotoHandle f, int dx, int dy, int w, int h,
                     int sx, int sy) {
    (void)fmt;
    int n;
    unsigned char *b = Tcl_GetByteArrayFromObj(data, &n);
    int r = ppm_le(interp, b, n, "InlineData", f, dx, dy, w, h, sx, sy);
    if (r != TCL_OK) {
        /* as mensagens do PPM em string falam em "data", não em arquivo */
        Tcl_Obj *m = Tcl_GetObjResult(interp);
        const char *t = Tcl_GetString(m);
        if (strstr(t, "header")) mos_tk13_erro(interp, "couldn't read raw PPM header from string");
    }
    return r;
}
static unsigned char *ppm_gera(Tk_PhotoImageBlock *b, int *n) {
    char cab[64];
    int k = snprintf(cab, sizeof cab, "P6\n%d %d\n255\n", b->width, b->height);
    size_t t = (size_t)k + (size_t)b->width * b->height * 3;
    unsigned char *o = malloc(t ? t : 1);
    if (!o) return 0;
    memcpy(o, cab, (size_t)k);
    unsigned char *q = o + k, s[4];
    for (int y = 0; y < b->height; y++)
        for (int x = 0; x < b->width; x++) {
            le_bloco(b, x, y, s);
            *q++ = s[0];
            *q++ = s[1];
            *q++ = s[2];
        }
    *n = (int)t;
    return o;
}
static int grava_bytes(Tcl_Interp *interp, const char *arq, const unsigned char *b, int n) {
    Tcl_Channel ch = abre(interp, arq, "w");
    if (!ch) return TCL_ERROR;
    int w = Tcl_Write(ch, (const char *)b, n);
    if (Tcl_Close(interp, ch) != TCL_OK) return TCL_ERROR;
    if (w != n) {
        mos_tk13_erro(interp, "error writing \"%s\": %s", arq, Tcl_PosixError(interp));
        return TCL_ERROR;
    }
    return TCL_OK;
}
static int ppm_fwrite(Tcl_Interp *interp, const char *arq, Tcl_Obj *fmt, Tk_PhotoImageBlock *b) {
    (void)fmt;
    int n;
    unsigned char *o = ppm_gera(b, &n);
    if (!o) return falha(interp);
    int r = grava_bytes(interp, arq, o, n);
    free(o);
    return r;
}
static int ppm_swrite(Tcl_Interp *interp, Tcl_Obj *fmt, Tk_PhotoImageBlock *b) {
    (void)fmt;
    int n;
    unsigned char *o = ppm_gera(b, &n);
    if (!o) return falha(interp);
    Tcl_SetObjResult(interp, Tcl_NewByteArrayObj(o, n));
    free(o);
    return TCL_OK;
}

/* ---------------------------------------------------------------- GIF */
static int b64_val(int c) {
    if (c >= 'A' && c <= 'Z') return c - 'A';
    if (c >= 'a' && c <= 'z') return c - 'a' + 26;
    if (c >= '0' && c <= '9') return c - '0' + 52;
    if (c == '+') return 62;
    if (c == '/') return 63;
    return -1;
}
/* bytes de um GIF numa string: binária ("GIF8...") ou em base64; devolve um buffer novo */
static unsigned char *gif_bytes(Tcl_Obj *data, int *n) {
    int k;
    unsigned char *b = Tcl_GetByteArrayFromObj(data, &k);
    if (k >= 6 && !memcmp(b, "GIF8", 4)) {
        unsigned char *c = malloc((size_t)k);
        if (!c) return 0;
        memcpy(c, b, (size_t)k);
        *n = k;
        return c;
    }
    const char *s = Tcl_GetString(data);
    size_t ls = strlen(s);
    unsigned char *o = malloc(ls / 4 * 3 + 4);
    if (!o) return 0;
    int q = 0, acc = 0, bits = 0;
    for (size_t i = 0; i < ls; i++) {
        int c = (unsigned char)s[i];
        if (c == '=') break;
        int v = b64_val(c);
        if (v < 0) {
            if (c == ' ' || c == '\n' || c == '\r' || c == '\t') continue;
            free(o);
            return 0;
        }
        acc = (acc << 6) | v;
        bits += 6;
        if (bits >= 8) {
            bits -= 8;
            o[q++] = (unsigned char)(acc >> bits);
        }
    }
    if (q < 6 || memcmp(o, "GIF8", 4)) {
        free(o);
        return 0;
    }
    *n = q;
    return o;
}
static int gif_indice(Tcl_Obj *fmt) {
    /* -format {gif -index n} */
    if (!fmt) return 0;
    int n;
    Tcl_Obj **v;
    if (Tcl_ListObjGetElements(0, fmt, &n, &v) != TCL_OK) return 0;
    for (int i = 1; i + 1 < n; i++)
        if (!strcmp(Tcl_GetString(v[i]), "-index")) {
            int k;
            if (Tcl_GetIntFromObj(0, v[i + 1], &k) == TCL_OK) return k;
        }
    return 0;
}
/* decodifica a imagem de índice idx em RGBA (tamanho da tela lógica) */
static unsigned char *gif_decodifica(const unsigned char *b, int n, int idx, int *pw, int *ph, const char **erro) {
    *erro = "couldn't read GIF header";
    if (n < 13 || memcmp(b, "GIF8", 4)) return 0;
    int W = b[6] | (b[7] << 8), H = b[8] | (b[9] << 8), fl = b[10];
    int p = 13;
    const unsigned char *gct = 0;
    int ngct = 0;
    if (fl & 0x80) {
        ngct = 1 << ((fl & 7) + 1);
        if (p + 3 * ngct > n) return 0;
        gct = b + p;
        p += 3 * ngct;
    }
    int transp = -1, atual = 0;
    *erro = "no image data for this index";
    while (p < n) {
        int t = b[p++];
        if (t == 0x3b) break;
        if (t == 0x21) {
            if (p >= n) break;
            int lab = b[p++];
            if (lab == 0xf9 && p + 5 <= n && b[p] >= 4) transp = (b[p + 1] & 1) ? b[p + 4] : -1;
            while (p < n && b[p]) p += b[p] + 1;
            p++;
            continue;
        }
        if (t != 0x2c || p + 9 > n) break;
        int ix = b[p] | (b[p + 1] << 8), iy = b[p + 2] | (b[p + 3] << 8);
        int iw = b[p + 4] | (b[p + 5] << 8), ih = b[p + 6] | (b[p + 7] << 8), ifl = b[p + 8];
        p += 9;
        const unsigned char *ct = gct;
        int nct = ngct;
        if (ifl & 0x80) {
            nct = 1 << ((ifl & 7) + 1);
            ct = b + p;
            p += 3 * nct;
        }
        if (p >= n) break;
        int mcs = b[p++];
        /* junta os sub-blocos */
        int ini = p, tot = 0;
        while (p < n && b[p]) {
            tot += b[p];
            p += b[p] + 1;
        }
        p++;
        if (atual++ != idx) {
            transp = -1;
            continue;
        }
        if (!ct) {
            *erro = "no colormap";
            return 0;
        }
        if (mcs < 1 || mcs > 11) {
            *erro = "malformed image";
            return 0;
        }
        unsigned char *dados = malloc((size_t)tot + 2), *idxs = calloc((size_t)iw * ih + 1, 1);
        unsigned char *rgba = calloc((size_t)(W ? W : 1) * (H ? H : 1), 4);
        if (!dados || !idxs || !rgba) {
            free(dados);
            free(idxs);
            free(rgba);
            *erro = MEM_ERRO;
            return 0;
        }
        int q = 0;
        for (int s = ini; s < n && b[s];) {
            int len = b[s];
            if (s + 1 + len > n) len = n - s - 1;
            memcpy(dados + q, b + s + 1, (size_t)len);
            q += len;
            s += b[s] + 1;
        }
        dados[q] = dados[q + 1] = 0;
        /* LZW */
        static unsigned short prefixo[4096];
        static unsigned char sufixo[4096], pilha[4097];
        int clear = 1 << mcs, fim = clear + 1, tam = mcs + 1, prox = clear + 2, velho = -1, primeiro = 0;
        int bitpos = 0, total = iw * ih, saida = 0;
        for (int k = 0; k < clear; k++) {
            prefixo[k] = 0xffff;
            sufixo[k] = (unsigned char)k;
        }
        while (saida < total && (bitpos + tam) <= q * 8) {
            int code = 0;
            for (int k = 0; k < tam; k++, bitpos++) code |= ((dados[bitpos >> 3] >> (bitpos & 7)) & 1) << k;
            if (code == clear) {
                tam = mcs + 1;
                prox = clear + 2;
                velho = -1;
                continue;
            }
            if (code == fim) break;
            int sp = 0, c = code;
            if (velho < 0) {
                if (code >= clear) break;
                idxs[saida++] = (unsigned char)code;
                velho = code;
                primeiro = code;
                continue;
            }
            if (code >= prox) {
                pilha[sp++] = (unsigned char)primeiro;
                c = velho;
            }
            while (c >= clear && sp < 4096) {
                pilha[sp++] = sufixo[c];
                c = prefixo[c];
            }
            pilha[sp++] = sufixo[c];
            primeiro = sufixo[c];
            while (sp && saida < total) idxs[saida++] = pilha[--sp];
            if (prox < 4096) {
                prefixo[prox] = (unsigned short)velho;
                sufixo[prox] = (unsigned char)primeiro;
                prox++;
                if (prox == (1 << tam) && tam < 12) tam++;
            }
            velho = code;
        }
        free(dados);
        /* linhas entrelaçadas: 0,8,16..; 4,12..; 2,6..; 1,3.. */
        int linha = 0;
        for (int passo = 0; passo < ((ifl & 0x40) ? 4 : 1); passo++) {
            static const int ini_p[4] = {0, 4, 2, 1}, inc_p[4] = {8, 8, 4, 2};
            int y0 = (ifl & 0x40) ? ini_p[passo] : 0, dy = (ifl & 0x40) ? inc_p[passo] : 1;
            for (int y = y0; y < ih; y += dy, linha++) {
                int ty = iy + y;
                for (int x = 0; x < iw; x++) {
                    int tx = ix + x;
                    if (tx >= W || ty >= H) continue;
                    int k = idxs[(size_t)linha * iw + x];
                    unsigned char *d = rgba + ((size_t)ty * W + tx) * 4;
                    if (k == transp || k >= nct) continue;
                    d[0] = ct[3 * k];
                    d[1] = ct[3 * k + 1];
                    d[2] = ct[3 * k + 2];
                    d[3] = 255;
                }
            }
        }
        free(idxs);
        *pw = W;
        *ph = H;
        return rgba;
    }
    return 0;
}
static int gif_poe(Tcl_Interp *interp, const unsigned char *b, int n, Tcl_Obj *fmt, Tk_PhotoHandle f, int dx, int dy,
                   int w, int h, int sx, int sy) {
    int W, H;
    const char *erro;
    unsigned char *rgba = gif_decodifica(b, n, gif_indice(fmt), &W, &H, &erro);
    if (!rgba) {
        mos_tk13_erro(interp, "%s", erro);
        return TCL_ERROR;
    }
    if (sx + w > W) w = W - sx;
    if (sy + h > H) h = H - sy;
    int r = TCL_OK;
    if (w > 0 && h > 0) {
        Tk_PhotoImageBlock bl = {rgba + ((size_t)sy * W + sx) * 4, w, h, W * 4, 4, {0, 1, 2, 3}};
        r = Tk_PhotoExpand(interp, f, dx + w, dy + h);
        if (r == TCL_OK) r = Tk_PhotoPutBlock(interp, f, &bl, dx, dy, w, h, TK_PHOTO_COMPOSITE_SET);
    }
    free(rgba);
    return r;
}
static int gif_fmatch(Tcl_Channel ch, const char *arq, Tcl_Obj *fmt, int *w, int *h, Tcl_Interp *interp) {
    (void)arq; (void)fmt; (void)interp;
    unsigned char b[10];
    if (Tcl_Read(ch, (char *)b, 10) != 10 || memcmp(b, "GIF87a", 6) * memcmp(b, "GIF89a", 6)) return 0;
    *w = b[6] | (b[7] << 8);
    *h = b[8] | (b[9] << 8);
    return 1;
}
static int gif_smatch(Tcl_Obj *data, Tcl_Obj *fmt, int *w, int *h, Tcl_Interp *interp) {
    (void)fmt; (void)interp;
    int n;
    unsigned char *b = gif_bytes(data, &n);
    if (!b) return 0;
    int ok = n >= 10 && (!memcmp(b, "GIF87a", 6) || !memcmp(b, "GIF89a", 6));
    if (ok) {
        *w = b[6] | (b[7] << 8);
        *h = b[8] | (b[9] << 8);
    }
    free(b);
    return ok;
}
static int gif_fread(Tcl_Interp *interp, Tcl_Channel ch, const char *arq, Tcl_Obj *fmt, Tk_PhotoHandle f, int dx,
                     int dy, int w, int h, int sx, int sy) {
    (void)arq;
    int n;
    unsigned char *b = le_tudo(ch, &n);
    if (!b) return falha(interp);
    int r = gif_poe(interp, b, n, fmt, f, dx, dy, w, h, sx, sy);
    free(b);
    return r;
}
static int gif_sread(Tcl_Interp *interp, Tcl_Obj *data, Tcl_Obj *fmt, Tk_PhotoHandle f, int dx, int dy, int w, int h,
                     int sx, int sy) {
    int n;
    unsigned char *b = gif_bytes(data, &n);
    if (!b) {
        mos_tk13_erro(interp, "couldn't read GIF header");
        return TCL_ERROR;
    }
    int r = gif_poe(interp, b, n, fmt, f, dx, dy, w, h, sx, sy);
    free(b);
    return r;
}
/* gravação: paleta exata até 256 cores (uma reservada para os pixels transparentes), senão cubo 6x7x6 */
typedef struct gif_saida {
    unsigned char *b;
    int n, cap;
    unsigned char bloco[256];
    int nb;
    unsigned acc;
    int bits;
} gif_saida;
static void gs_byte(gif_saida *s, int v) {
    if (s->n == s->cap) {
        s->cap = s->cap ? s->cap * 2 : 4096;
        s->b = realloc(s->b, (size_t)s->cap);
    }
    if (s->b) s->b[s->n++] = (unsigned char)v;
}
static void gs_codigo(gif_saida *s, int code, int tam) {
    s->acc |= (unsigned)code << s->bits;
    s->bits += tam;
    while (s->bits >= 8) {
        s->bloco[s->nb++] = (unsigned char)s->acc;
        s->acc >>= 8;
        s->bits -= 8;
        if (s->nb == 255) {
            gs_byte(s, 255);
            for (int i = 0; i < 255; i++) gs_byte(s, s->bloco[i]);
            s->nb = 0;
        }
    }
}
static int gif_fwrite(Tcl_Interp *interp, const char *arq, Tcl_Obj *fmt, Tk_PhotoImageBlock *b) {
    (void)fmt;
    int W = b->width, H = b->height;
    unsigned int pal[256];
    int np = 0, transp = 0, cubo = 0;
    unsigned char s4[4];
    for (int y = 0; y < H && !cubo; y++)
        for (int x = 0; x < W; x++) {
            le_bloco(b, x, y, s4);
            if (!s4[3]) {
                transp = 1;
                continue;
            }
            unsigned int c = ((unsigned)s4[0] << 16) | ((unsigned)s4[1] << 8) | s4[2];
            int k = 0;
            while (k < np && pal[k] != c) k++;
            if (k == np) {
                if (np == 255) {
                    cubo = 1;
                    break;
                }
                pal[np++] = c;
            }
        }
    if (cubo) {
        np = 0;
        for (int r = 0; r < 6; r++)
            for (int g = 0; g < 7; g++)
                for (int bb = 0; bb < 6; bb++)
                    pal[np++] = ((unsigned)(r * 51) << 16) | ((unsigned)(g * 255 / 6) << 8) | (unsigned)(bb * 51);
    }
    int ti = np;              /* índice transparente: depois das cores */
    int tot = np + (transp ? 1 : 0);
    int bitsp = 1;
    while ((1 << bitsp) < tot) bitsp++;
    int ncores = 1 << bitsp;
    gif_saida s = {0};
    const char *cab = transp ? "GIF89a" : "GIF87a";
    for (int i = 0; i < 6; i++) gs_byte(&s, cab[i]);
    gs_byte(&s, W & 255);
    gs_byte(&s, W >> 8);
    gs_byte(&s, H & 255);
    gs_byte(&s, H >> 8);
    gs_byte(&s, 0x80 | 0x70 | (bitsp - 1));
    gs_byte(&s, 0);
    gs_byte(&s, 0);
    for (int i = 0; i < ncores; i++) {
        unsigned int c = i < np ? pal[i] : 0;
        gs_byte(&s, (int)(c >> 16) & 255);
        gs_byte(&s, (int)(c >> 8) & 255);
        gs_byte(&s, (int)c & 255);
    }
    if (transp) {
        static const unsigned char gce[] = {0x21, 0xf9, 4, 1, 0, 0};
        for (unsigned i = 0; i < sizeof gce; i++) gs_byte(&s, gce[i]);
        gs_byte(&s, ti);
        gs_byte(&s, 0);
    }
    gs_byte(&s, 0x2c);
    for (int i = 0; i < 4; i++) gs_byte(&s, 0);
    gs_byte(&s, W & 255);
    gs_byte(&s, W >> 8);
    gs_byte(&s, H & 255);
    gs_byte(&s, H >> 8);
    gs_byte(&s, 0);
    int mcs = bitsp < 2 ? 2 : bitsp;
    gs_byte(&s, mcs);
    /* LZW com tabela de dispersão (prefixo, byte) -> código */
    enum { HT = 5003 };
    static int ht_chave[HT];
    static short ht_cod[HT];
    for (int i = 0; i < HT; i++) ht_chave[i] = -1;
    int clear = 1 << mcs, fim = clear + 1, tam = mcs + 1, prox = clear + 2, ent = -1;
    gs_codigo(&s, clear, tam);
    for (int y = 0; y < H; y++)
        for (int x = 0; x < W; x++) {
            le_bloco(b, x, y, s4);
            int k;
            if (!s4[3]) k = ti;
            else if (cubo) {
                int r = (s4[0] + 25) / 51, g = (s4[1] * 6 + 127) / 255, bb = (s4[2] + 25) / 51;
                k = (r * 7 + g) * 6 + bb;
            } else {
                unsigned int c = ((unsigned)s4[0] << 16) | ((unsigned)s4[1] << 8) | s4[2];
                k = 0;
                while (k < np && pal[k] != c) k++;
            }
            if (ent < 0) {
                ent = k;
                continue;
            }
            int chave = (ent << 8) | k, h = (int)(((unsigned)k << 4) ^ (unsigned)ent) % HT;
            while (ht_chave[h] >= 0 && ht_chave[h] != chave) h = (h + 1) % HT;
            if (ht_chave[h] == chave) {
                ent = ht_cod[h];
                continue;
            }
            gs_codigo(&s, ent, tam);
            if (prox < 4096) {
                ht_chave[h] = chave;
                ht_cod[h] = (short)prox++;
                if (prox > (1 << tam) && tam < 12) tam++;
            } else {
                gs_codigo(&s, clear, tam);
                for (int i = 0; i < HT; i++) ht_chave[i] = -1;
                tam = mcs + 1;
                prox = clear + 2;
            }
            ent = k;
        }
    if (ent >= 0) gs_codigo(&s, ent, tam);
    gs_codigo(&s, fim, tam);
    if (s.bits) gs_codigo(&s, 0, 8 - s.bits);
    if (s.nb) {
        gs_byte(&s, s.nb);
        for (int i = 0; i < s.nb; i++) gs_byte(&s, s.bloco[i]);
    }
    gs_byte(&s, 0);
    gs_byte(&s, 0x3b);
    if (!s.b) return falha(interp);
    int r = grava_bytes(interp, arq, s.b, s.n);
    free(s.b);
    return r;
}
static Tk_PhotoImageFormat fmt_gif = {"gif", gif_fmatch, gif_smatch, gif_fread, gif_sread, gif_fwrite, 0, 0};
static Tk_PhotoImageFormat fmt_ppm = {"ppm", ppm_fmatch, ppm_smatch, ppm_fread, ppm_sread, ppm_fwrite, ppm_swrite, 0};

/* ================================================================ instâncias e desenho */
static int nivel(int c, int n) {
    if (n <= 1) return c;
    int k = (c * (n - 1) + 127) / 255;
    return k * 255 / (n - 1);
}
static void paleta_niveis(const char *p, int *r, int *g, int *b, int *cinza) {
    *r = *g = *b = 0;
    *cinza = 0;
    if (!p || !*p) return;
    char *f;
    long a = strtol(p, &f, 10);
    if (*f != '/') {
        *r = *g = *b = (int)a;
        *cinza = 1;
        return;
    }
    *r = (int)a;
    *g = (int)strtol(f + 1, &f, 10);
    *b = *f == '/' ? (int)strtol(f + 1, &f, 10) : *g;
}
static ClientData foto_get(Tk_Window tkwin, ClientData md) {
    (void)tkwin;
    foto *f = md;
    foto_inst *i = mos_tk13_alloc(sizeof *i);
    i->f = f;
    i->refs = 1;
    f->n_inst++;
    return i;
}
static void foto_display(ClientData id, Display *display, Drawable drawable, int imageX, int imageY, int width,
                         int height, int drawableX, int drawableY) {
    (void)display;
    foto *f = ((foto_inst *)id)->f;
    if (!f || !f->pix) return;
    mos_tk13_alvo a;
    if (!mos_tk13_alvo_de(drawable, 0, &a)) return;
    int pr, pg, pb, cinza;
    paleta_niveis(f->palette, &pr, &pg, &pb, &cinza);
    unsigned char gtab[256];
    int usa_gama = f->gamma > 0 && f->gamma != 1.0;
    if (usa_gama)
        for (int k = 0; k < 256; k++) gtab[k] = (unsigned char)(255.0 * pow(k / 255.0, 1.0 / f->gamma) + 0.5);
    for (int y = 0; y < height; y++) {
        int sy = imageY + y;
        if (sy < 0 || sy >= f->h) continue;
        for (int x = 0; x < width; x++) {
            int sx = imageX + x;
            if (sx < 0 || sx >= f->w) continue;
            const unsigned char *s = f->pix + ((size_t)sy * f->w + sx) * 4;
            int al = s[3];
            if (!al) continue;
            int dx = drawableX + x, dy = drawableY + y;
            if (!mos_tk13_visivel(&a, dx, dy)) continue;
            int r = s[0], g = s[1], b = s[2];
            if (usa_gama) {
                r = gtab[r];
                g = gtab[g];
                b = gtab[b];
            }
            if (cinza) r = g = b = nivel((r * 11 + g * 16 + b * 5 + 16) >> 5, pr);
            else if (pr) {
                r = nivel(r, pr);
                g = nivel(g, pg);
                b = nivel(b, pb);
            }
            unsigned int *d = &a.pix[(size_t)(dy + a.oy) * a.stride + (dx + a.ox)];
            if (al == 255) {
                *d = 0xff000000u | ((unsigned)r << 16) | ((unsigned)g << 8) | (unsigned)b;
                continue;
            }
            unsigned int v = *d;
            int na = 255 - al;
            int or_ = (r * al + (int)((v >> 16) & 255) * na) / 255;
            int og = (g * al + (int)((v >> 8) & 255) * na) / 255;
            int ob = (b * al + (int)(v & 255) * na) / 255;
            int oa = al + (int)(v >> 24) * na / 255;
            *d = ((unsigned)oa << 24) | ((unsigned)or_ << 16) | ((unsigned)og << 8) | (unsigned)ob;
        }
    }
    mos_tk13_md_sujo(a.md);
}
static void foto_free(ClientData id, Display *display) {
    (void)display;
    foto_inst *i = id;
    if (--i->refs > 0) return;
    if (i->f) i->f->n_inst--;
    free(i);
}
static void foto_delete(ClientData md) {
    foto *f = md;
    f->tk = 0;
    if (f->cmd) {
        Tcl_Command c = f->cmd;
        f->cmd = 0;
        Tcl_DeleteCommandFromToken(f->interp, c);
    }
    free(f->pix);
    free(f->palette);
    free(f->file);
    if (f->data) Tcl_DecrRefCount(f->data);
    if (f->format) Tcl_DecrRefCount(f->format);
    free(f);
}
static int foto_ps(ClientData md, Tcl_Interp *interp, Tk_Window tkwin, Tk_PostscriptInfo psinfo, int x, int y,
                   int width, int height, int prepass) {
    (void)tkwin;
    if (prepass) return TCL_OK;
    foto *f = md;
    Tk_PhotoImageBlock b;
    Tk_PhotoGetImage(f, &b);
    b.pixelPtr += (size_t)y * b.pitch + (size_t)x * b.pixelSize;
    return Tk_PostscriptPhoto(interp, &b, psinfo, width, height);
}

/* ================================================================ opções dos subcomandos */
enum { O_BACKGROUND = 1, O_COMPOSITE = 2, O_FORMAT = 4, O_FROM = 8, O_GRAYSCALE = 16, O_SHRINK = 32, O_SUBSAMPLE = 64,
       O_TO = 128, O_ZOOM = 256 };
static const char *const nomes_op[] = {"-background", "-compositingrule", "-format", "-from", "-grayscale",
                                       "-shrink", "-subsample", "-to", "-zoom", 0};
typedef struct opcoes {
    int tem;
    XColor *fundo;
    int regra;
    Tcl_Obj *formato;
    int from[4], nfrom, to[4], nto;
    int zx, zy, sx, sy;
} opcoes;
static int le_ints(Tcl_Interp *interp, int objc, Tcl_Obj *const objv[], int *i, int max, int *v, const char *nome,
                   const char *quantos) {
    int n = 0;
    while (n < max && *i + 1 < objc) {
        const char *s = Tcl_GetString(objv[*i + 1]);
        if (!((s[0] >= '0' && s[0] <= '9') || (s[0] == '-' && s[1] >= '0' && s[1] <= '9'))) break;
        if (Tcl_GetIntFromObj(0, objv[*i + 1], &v[n]) != TCL_OK) break;
        n++;
        (*i)++;
    }
    if (!n) {
        mos_tk13_erro(interp, "the \"%s\" option requires %s integer values", nome, quantos);
        return -1;
    }
    return n;
}
static int parse_opcoes(Tcl_Interp *interp, Tk_Window tkwin, int objc, Tcl_Obj *const objv[], int i, int permitidas,
                        opcoes *o) {
    memset(o, 0, sizeof *o);
    o->zx = o->zy = o->sx = o->sy = 1;
    o->regra = TK_PHOTO_COMPOSITE_OVERLAY;
    for (; i < objc; i++) {
        const char *a = Tcl_GetString(objv[i]);
        size_t n = strlen(a);
        int k = -1;
        if (n > 1 && a[0] == '-')
            for (int j = 0; nomes_op[j]; j++)
                if ((permitidas & (1 << j)) && !strncmp(nomes_op[j], a, n)) {
                    k = j;
                    break;
                }
        if (k < 0) {
            Tcl_ResetResult(interp);
            Tcl_AppendResult(interp, "unrecognized option \"", a, "\": must be ", (char *)0);
            int tot = 0, vist = 0;
            for (int j = 0; nomes_op[j]; j++)
                if (permitidas & (1 << j)) tot++;
            for (int j = 0; nomes_op[j]; j++)
                if (permitidas & (1 << j)) {
                    vist++;
                    Tcl_AppendResult(interp, vist == tot ? "or " : "", nomes_op[j], vist == tot ? "" : ", ", (char *)0);
                }
            return TCL_ERROR;
        }
        int bit = 1 << k;
        o->tem |= bit;
        int v[4], c;
        switch (bit) {
        case O_BACKGROUND:
        case O_FORMAT:
        case O_COMPOSITE:
            if (i + 1 >= objc) {
                mos_tk13_erro(interp, "the \"%s\" option requires a value", nomes_op[k]);
                return TCL_ERROR;
            }
            i++;
            if (bit == O_FORMAT) o->formato = objv[i];
            else if (bit == O_BACKGROUND) {
                if (o->fundo) Tk_FreeColor(o->fundo);
                o->fundo = Tk_AllocColorFromObj(interp, tkwin, objv[i]);
                if (!o->fundo) return TCL_ERROR;
            } else {
                static const char *const regras[] = {"overlay", "set", 0};
                if (Tcl_GetIndexFromObj(0, objv[i], (const char **)regras, "rule", 0, &o->regra) != TCL_OK) {
                    mos_tk13_erro(interp, "bad compositing rule \"%s\": must be overlay or set", Tcl_GetString(objv[i]));
                    return TCL_ERROR;
                }
            }
            break;
        case O_FROM:
        case O_TO:
            c = le_ints(interp, objc, objv, &i, 4, v, nomes_op[k], "one to four");
            if (c < 0) return TCL_ERROR;
            for (int j = 0; j < c; j++)
                if (v[j] < 0) {
                    mos_tk13_erro(interp, "value(s) for the %s option must be non-negative", nomes_op[k]);
                    return TCL_ERROR;
                }
            /* um valor só vale para x e y; com três, o y2 repete o x2 */
            if (c == 1) v[1] = v[0];
            if (c == 3) v[3] = v[2];
            if (bit == O_FROM) {
                memcpy(o->from, v, sizeof v);
                o->nfrom = c > 2 ? 4 : 2;
            } else {
                memcpy(o->to, v, sizeof v);
                o->nto = c > 2 ? 4 : 2;
            }
            break;
        case O_ZOOM:
        case O_SUBSAMPLE:
            c = le_ints(interp, objc, objv, &i, 2, v, nomes_op[k], "one or two");
            if (c < 0) return TCL_ERROR;
            if (c == 1) v[1] = v[0];
            if (bit == O_ZOOM) {
                if (v[0] <= 0 || v[1] <= 0) {
                    mos_tk13_erro(interp, "value(s) for the -zoom option must be positive");
                    return TCL_ERROR;
                }
                o->zx = v[0];
                o->zy = v[1];
            } else {
                o->sx = v[0];
                o->sy = v[1];
            }
            break;
        default: break;
        }
    }
    return TCL_OK;
}
static void solta_opcoes(opcoes *o) {
    if (o->fundo) Tk_FreeColor(o->fundo);
    o->fundo = 0;
}
/* região -from contra um tamanho; 0 se sai da imagem */
static int regiao_from(Tcl_Interp *interp, opcoes *o, int w, int h, int *x0, int *y0, int *x1, int *y1) {
    *x0 = *y0 = 0;
    *x1 = w;
    *y1 = h;
    if (!o->nfrom) return 1;
    *x0 = o->from[0];
    *y0 = o->from[1];
    if (o->nfrom == 4) {
        *x1 = o->from[2];
        *y1 = o->from[3];
        if (*x1 < *x0) {
            int t = *x0;
            *x0 = *x1;
            *x1 = t;
        }
        if (*y1 < *y0) {
            int t = *y0;
            *y0 = *y1;
            *y1 = t;
        }
    }
    if (*x0 > w || *y0 > h || *x1 > w || *y1 > h || (o->nfrom == 2 && w > 0 && h > 0 && (*x0 >= w || *y0 >= h))) {
        mos_tk13_erro(interp, "coordinates for -from option extend outside image");
        return 0;
    }
    return 1;
}
/* bloco RGBA da região com -background e -grayscale aplicados */
static unsigned char *bloco_saida(foto *f, opcoes *o, int x0, int y0, int x1, int y1, Tk_PhotoImageBlock *b) {
    int w = x1 - x0, h = y1 - y0;
    unsigned char *c = malloc((size_t)(w > 0 ? w : 1) * (size_t)(h > 0 ? h : 1) * 4);
    if (!c) return 0;
    int br = 0, bg = 0, bb = 0;
    if (o->fundo) {
        br = o->fundo->red >> 8;
        bg = o->fundo->green >> 8;
        bb = o->fundo->blue >> 8;
    }
    for (int y = 0; y < h; y++)
        for (int x = 0; x < w; x++) {
            const unsigned char *s = f->pix + ((size_t)(y0 + y) * f->w + x0 + x) * 4;
            unsigned char *d = c + ((size_t)y * w + x) * 4;
            memcpy(d, s, 4);
            if (o->fundo && s[3] != 255) {
                int a = s[3];
                d[0] = (unsigned char)((s[0] * a + br * (255 - a)) / 255);
                d[1] = (unsigned char)((s[1] * a + bg * (255 - a)) / 255);
                d[2] = (unsigned char)((s[2] * a + bb * (255 - a)) / 255);
                d[3] = 255;
            }
            if (o->tem & O_GRAYSCALE) d[0] = d[1] = d[2] = (unsigned char)((d[0] * 11 + d[1] * 16 + d[2] * 5 + 16) >> 5);
        }
    b->pixelPtr = c;
    b->width = w;
    b->height = h;
    b->pitch = w * 4;
    b->pixelSize = 4;
    b->offset[0] = 0;
    b->offset[1] = 1;
    b->offset[2] = 2;
    b->offset[3] = 3;
    return c;
}

/* ================================================================ configure */
static const char *const nomes_cfg[] = {"-data", "-format", "-file", "-gamma", "-height", "-palette", "-width", 0};
static Tcl_Obj *valor_cfg(foto *f, int k) {
    char b[TCL_DOUBLE_SPACE];
    switch (k) {
    case 0: return f->data ? f->data : Tcl_NewObj();
    case 1: return f->format ? f->format : Tcl_NewObj();
    case 2: return Tcl_NewStringObj(f->file ? f->file : "", -1);
    case 3: Tcl_PrintDouble(0, f->gamma, b); return Tcl_NewStringObj(b, -1);
    case 4: return Tcl_NewIntObj(f->uh);
    case 5: return Tcl_NewStringObj(f->palette ? f->palette : "", -1);
    default: return Tcl_NewIntObj(f->uw);
    }
}
static Tcl_Obj *linha_cfg(foto *f, int k) {
    static const char *const padrao[] = {"", "", "", "1", "0", "", "0"};
    Tcl_Obj *l = Tcl_NewListObj(0, 0);
    Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(nomes_cfg[k], -1));
    Tcl_ListObjAppendElement(0, l, Tcl_NewObj());
    Tcl_ListObjAppendElement(0, l, Tcl_NewObj());
    Tcl_ListObjAppendElement(0, l, Tcl_NewStringObj(padrao[k], -1));
    Tcl_ListObjAppendElement(0, l, valor_cfg(f, k));
    return l;
}
static int acha_cfg(Tcl_Obj *o) {
    const char *s = Tcl_GetString(o);
    size_t n = strlen(s);
    int k = -1;
    if (n < 2) return -1;
    for (int i = 0; nomes_cfg[i]; i++)
        if (!strncmp(nomes_cfg[i], s, n)) {
            if (!strcmp(nomes_cfg[i], s)) return i;
            if (k >= 0) return -1;
            k = i;
        }
    return k;
}
static int paleta_valida(const char *p) {
    if (!*p) return 1;
    char *f;
    long a = strtol(p, &f, 10);
    if (f == p || a < 1 || a > 256) return 0;
    if (!*f) return 1;
    for (int k = 0; k < 2; k++) {
        if (*f != '/') return 0;
        const char *q = f + 1;
        a = strtol(q, &f, 10);
        if (f == q || a < 1 || a > 256) return 0;
    }
    return !*f;
}
static int configura(Tcl_Interp *interp, foto *f, int objc, Tcl_Obj *const objv[]) {
    Tcl_Obj *novo_data = 0, *novo_fmt = 0;
    const char *novo_file = 0;
    int muda_tam = 0, le_data = 0, le_file = 0;
    for (int i = 0; i < objc; i += 2) {
        int k = acha_cfg(objv[i]);
        if (k < 0) {
            mos_tk13_erro(interp, "unknown option \"%s\"", Tcl_GetString(objv[i]));
            return TCL_ERROR;
        }
        if (i + 1 >= objc) {
            mos_tk13_erro(interp, "value for \"%s\" missing", Tcl_GetString(objv[i]));
            return TCL_ERROR;
        }
        Tcl_Obj *v = objv[i + 1];
        switch (k) {
        case 0: novo_data = v; le_data = 1; break;
        case 1: novo_fmt = v; break;
        case 2: novo_file = Tcl_GetString(v); le_file = 1; break;
        case 3: {
            double g;
            if (Tcl_GetDoubleFromObj(interp, v, &g) != TCL_OK) return TCL_ERROR;
            f->gamma = g <= 0 ? 1.0 : g;
            break;
        }
        case 4:
        case 6: {
            int n;
            if (Tcl_GetIntFromObj(interp, v, &n) != TCL_OK) return TCL_ERROR;
            if (k == 4) f->uh = n;
            else f->uw = n;
            muda_tam = 1;
            break;
        }
        case 5:
            if (!paleta_valida(Tcl_GetString(v))) {
                mos_tk13_erro(interp, "invalid palette \"%s\"", Tcl_GetString(v));
                return TCL_ERROR;
            }
            free(f->palette);
            f->palette = mos_tk13_strdup(Tcl_GetString(v));
            break;
        }
    }
    if (novo_fmt) {
        Tcl_IncrRefCount(novo_fmt);
        if (f->format) Tcl_DecrRefCount(f->format);
        f->format = novo_fmt;
        if (!*Tcl_GetString(novo_fmt)) {
            Tcl_DecrRefCount(novo_fmt);
            f->format = 0;
        }
    }
    if (muda_tam) {
        int w = f->uw > 0 ? f->uw : f->w, h = f->uh > 0 ? f->uh : f->h;
        if (muda_tamanho(f, w, h) != TCL_OK) return falha(interp);
    }
    if (le_file) {
        free(f->file);
        f->file = mos_tk13_strdup(novo_file);
    }
    if (le_data) {
        Tcl_IncrRefCount(novo_data);
        if (f->data) Tcl_DecrRefCount(f->data);
        f->data = novo_data;
        if (!*Tcl_GetString(novo_data)) {
            Tcl_DecrRefCount(novo_data);
            f->data = 0;
        }
    }
    if (le_file && f->file && *f->file) {
        if (le_arquivo(interp, f, f->file, f->format, 0, 0, 0, 0, -1, -1, 1, 0) != TCL_OK) return TCL_ERROR;
    } else if (le_data && f->data) {
        if (le_string(interp, f, f->data, f->format, 0, 0, 1, 1) != TCL_OK) return TCL_ERROR;
    }
    Tk_ImageChanged(f->tk, 0, 0, f->w, f->h, f->w, f->h);
    return TCL_OK;
}

/* ================================================================ comando da imagem */
static int fora(Tcl_Interp *interp, Tcl_Obj *cmd, const char *sub) {
    mos_tk13_erro(interp, "%s %s: coordinates out of range", Tcl_GetString(cmd), sub);
    return TCL_ERROR;
}
static int cmd_put(Tcl_Interp *interp, foto *f, int objc, Tcl_Obj *const objv[]) {
    if (objc < 3) {
        Tcl_WrongNumArgs(interp, 2, objv, "data ?options?");
        return TCL_ERROR;
    }
    opcoes o;
    Tk_Window tkwin = Tk_MainWindow(interp);
    if (parse_opcoes(interp, tkwin, objc, objv, 3, O_FORMAT | O_TO, &o) != TCL_OK) return TCL_ERROR;
    int dx = o.nto ? o.to[0] : 0, dy = o.nto ? o.to[1] : 0;
    /* primeiro os formatos (obrigatório com -format), depois a lista de cores */
    if (o.formato) return le_string(interp, f, objv[2], o.formato, dx, dy, 0, 1);
    if (le_string(interp, f, objv[2], 0, dx, dy, 0, 0) == TCL_OK) return TCL_OK;
    Tcl_ResetResult(interp);
    int nl;
    Tcl_Obj **linhas;
    if (Tcl_ListObjGetElements(interp, objv[2], &nl, &linhas) != TCL_OK) return TCL_ERROR;
    if (!nl) return TCL_OK;
    int nc = -1;
    for (int y = 0; y < nl; y++) {
        int n;
        Tcl_Obj **v;
        if (Tcl_ListObjGetElements(interp, linhas[y], &n, &v) != TCL_OK) return TCL_ERROR;
        if (nc < 0) nc = n;
        else if (n != nc) {
            mos_tk13_erro(interp, "all elements of color list must have the same number of elements");
            return TCL_ERROR;
        }
    }
    if (nc <= 0) return TCL_OK;
    unsigned char *px = malloc((size_t)nl * nc * 3);
    if (!px) return falha(interp);
    Display *dpy = Tk_Display(tkwin);
    for (int y = 0; y < nl; y++) {
        int n;
        Tcl_Obj **v;
        Tcl_ListObjGetElements(0, linhas[y], &n, &v);
        for (int x = 0; x < nc; x++) {
            XColor c;
            if (!XParseColor(dpy, Tk_Colormap(tkwin), Tcl_GetString(v[x]), &c)) {
                free(px);
                mos_tk13_erro(interp, "can't parse color \"%s\"", Tcl_GetString(v[x]));
                return TCL_ERROR;
            }
            unsigned char *q = px + ((size_t)y * nc + x) * 3;
            q[0] = (unsigned char)(c.red >> 8);
            q[1] = (unsigned char)(c.green >> 8);
            q[2] = (unsigned char)(c.blue >> 8);
        }
    }
    Tk_PhotoImageBlock b = {px, nc, nl, nc * 3, 3, {0, 1, 2, 0}};
    int w = nc, h = nl;
    if (o.nto == 4) {
        w = o.to[2] - o.to[0];
        h = o.to[3] - o.to[1];
        if (w < 0) {
            dx = o.to[2];
            w = -w;
        }
        if (h < 0) {
            dy = o.to[3];
            h = -h;
        }
    }
    int r = Tk_PhotoPutBlock(interp, f, &b, dx, dy, w, h, TK_PHOTO_COMPOSITE_SET);
    free(px);
    return r;
}
static int cmd_copy(Tcl_Interp *interp, foto *f, int objc, Tcl_Obj *const objv[]) {
    if (objc < 3) {
        Tcl_WrongNumArgs(interp, 2, objv,
                         "source-image ?-compositingrule rule? ?-from x1 y1 x2 y2? ?-to x1 y1 x2 y2? ?-zoom x y? "
                         "?-subsample x y?");
        return TCL_ERROR;
    }
    opcoes o;
    if (parse_opcoes(interp, Tk_MainWindow(interp), objc, objv, 3,
                     O_COMPOSITE | O_FROM | O_SHRINK | O_SUBSAMPLE | O_TO | O_ZOOM, &o) != TCL_OK)
        return TCL_ERROR;
    foto *src = Tk_FindPhoto(interp, Tcl_GetString(objv[2]));
    if (!src) {
        mos_tk13_erro(interp, "image \"%s\" doesn't exist or is not a photo image", Tcl_GetString(objv[2]));
        return TCL_ERROR;
    }
    int x0, y0, x1, y1;
    if (!regiao_from(interp, &o, src->w, src->h, &x0, &y0, &x1, &y1)) return TCL_ERROR;
    int tx = o.nto ? o.to[0] : 0, ty = o.nto ? o.to[1] : 0, tx2, ty2;
    if (o.nto == 4) {
        tx2 = o.to[2];
        ty2 = o.to[3];
        if (tx2 < tx) {
            int t = tx;
            tx = tx2;
            tx2 = t;
        }
        if (ty2 < ty) {
            int t = ty;
            ty = ty2;
            ty2 = t;
        }
    } else {
        int w = x1 - x0, h = y1 - y0;
        w = o.sx > 0 ? (w + o.sx - 1) / o.sx : o.sx == 0 ? 0 : (w - o.sx - 1) / -o.sx;
        h = o.sy > 0 ? (h + o.sy - 1) / o.sy : o.sy == 0 ? 0 : (h - o.sy - 1) / -o.sy;
        tx2 = tx + w * o.zx;
        ty2 = ty + h * o.zy;
    }
    if (o.tem & O_SHRINK) {
        if (muda_tamanho(f, tx2, ty2) != TCL_OK) return falha(interp);
        Tk_ImageChanged(f->tk, 0, 0, 0, 0, f->w, f->h);
    }
    if (x1 <= x0 || y1 <= y0 || !src->pix) return TCL_OK;
    Tk_PhotoImageBlock b = {src->pix + ((size_t)y0 * src->w + x0) * 4, x1 - x0, y1 - y0, src->w * 4, 4, {0, 1, 2, 3}};
    return Tk_PhotoPutZoomedBlock(interp, f, &b, tx, ty, tx2 - tx, ty2 - ty, o.zx, o.zy, o.sx, o.sy, o.regra);
}
static int escreve_formato(Tcl_Interp *interp, Tcl_Obj *fmt, int arquivo, const char *arq, Tk_PhotoImageBlock *b) {
    const char *fs = fmt ? Tcl_GetString(fmt) : 0;
    for (int lista = 0; lista < 2; lista++)
        for (Tk_PhotoImageFormat *p = lista ? mos_tk13_g.formatos_antigos : mos_tk13_g.formatos; p; p = p->nextPtr) {
            if (fs && !nome_casa(fs, p->name)) continue;
            if (arquivo) {
                if (!p->fileWriteProc) {
                    if (!fs) continue;
                    mos_tk13_erro(interp, "image file format \"%s\" has no file writing capability", fs);
                    return TCL_ERROR;
                }
                return lista ? ((antigo_fwrite *)(void *)p->fileWriteProc)(interp, arq, (char *)fs, b)
                             : p->fileWriteProc(interp, arq, fmt, b);
            }
            if (!p->stringWriteProc) {
                if (!fs) continue;
                mos_tk13_erro(interp, "image string format \"%s\" is not supported", fs);
                return TCL_ERROR;
            }
            if (lista) {
                Tcl_DString ds;
                Tcl_DStringInit(&ds);
                int r = ((antigo_swrite *)(void *)p->stringWriteProc)(interp, &ds, (char *)fs, b);
                if (r == TCL_OK) Tcl_DStringResult(interp, &ds);
                else Tcl_DStringFree(&ds);
                return r;
            }
            return p->stringWriteProc(interp, fmt, b);
        }
    if (arquivo) mos_tk13_erro(interp, fs ? "image file format \"%s\" is unknown" : "no available image file format "
                                                                                   "has file writing capability",
                               fs);
    else mos_tk13_erro(interp, "image string format \"%s\" is unknown", fs ? fs : "");
    return TCL_ERROR;
}
static int cmd_data_write(Tcl_Interp *interp, foto *f, int objc, Tcl_Obj *const objv[], int escrever) {
    int i0 = escrever ? 3 : 2;
    if (escrever && objc < 3) {
        Tcl_WrongNumArgs(interp, 2, objv, "fileName ?options?");
        return TCL_ERROR;
    }
    opcoes o;
    if (parse_opcoes(interp, Tk_MainWindow(interp), objc, objv, i0, O_BACKGROUND | O_FORMAT | O_FROM | O_GRAYSCALE,
                     &o) != TCL_OK) {
        solta_opcoes(&o);
        return TCL_ERROR;
    }
    int x0, y0, x1, y1;
    if (!regiao_from(interp, &o, f->w, f->h, &x0, &y0, &x1, &y1)) {
        solta_opcoes(&o);
        return TCL_ERROR;
    }
    Tk_PhotoImageBlock b;
    unsigned char *c = bloco_saida(f, &o, x0, y0, x1, y1, &b);
    if (!c) {
        solta_opcoes(&o);
        return falha(interp);
    }
    int r = TCL_OK;
    if (escrever || o.formato) {
        r = escreve_formato(interp, o.formato, escrever, escrever ? Tcl_GetString(objv[2]) : 0, &b);
    } else {
        /* "{#rrggbb #rrggbb ...} {...}": cada linha numa sublista, as cores sem chaves (como o Tk 8.5 monta
           com Tcl_DStringStartSublist; o '#' do começo não é citado) */
        Tcl_DString ds;
        Tcl_DStringInit(&ds);
        char cor[9];
        for (int y = 0; y < b.height; y++) {
            Tcl_DStringAppend(&ds, y ? " {" : "{", -1);
            for (int x = 0; x < b.width; x++) {
                const unsigned char *p = c + ((size_t)y * b.width + x) * 4;
                snprintf(cor, sizeof cor, x ? " #%02x%02x%02x" : "#%02x%02x%02x", p[0], p[1], p[2]);
                Tcl_DStringAppend(&ds, cor, -1);
            }
            Tcl_DStringAppend(&ds, "}", 1);
        }
        Tcl_DStringResult(interp, &ds);
    }
    free(c);
    solta_opcoes(&o);
    return r;
}
static int foto_cmd(ClientData cd, Tcl_Interp *interp, int objc, Tcl_Obj *const objv[]) {
    foto *f = cd;
    static const char *const subs[] = {"blank", "cget", "configure", "copy", "data", "get", "put", "read", "redither",
                                       "transparency", "write", 0};
    enum { P_BLANK, P_CGET, P_CONFIGURE, P_COPY, P_DATA, P_GET, P_PUT, P_READ, P_REDITHER, P_TRANSP, P_WRITE };
    if (objc < 2) {
        Tcl_WrongNumArgs(interp, 1, objv, "option ?arg ...?");
        return TCL_ERROR;
    }
    int idx;
    if (Tcl_GetIndexFromObj(interp, objv[1], (const char **)subs, "option", 0, &idx) != TCL_OK) return TCL_ERROR;
    int x, y;
    switch (idx) {
    case P_BLANK:
        if (objc != 2) {
            Tcl_WrongNumArgs(interp, 2, objv, 0);
            return TCL_ERROR;
        }
        Tk_PhotoBlank(f);
        return TCL_OK;
    case P_CGET: {
        if (objc != 3) {
            Tcl_WrongNumArgs(interp, 2, objv, "option");
            return TCL_ERROR;
        }
        int k = acha_cfg(objv[2]);
        /* medido no Tk 8.5: a opção desconhecida devolve a mensagem sem erro */
        if (k < 0) mos_tk13_erro(interp, "unknown option \"%s\"", Tcl_GetString(objv[2]));
        else Tcl_SetObjResult(interp, valor_cfg(f, k));
        return TCL_OK;
    }
    case P_CONFIGURE:
        if (objc == 2) {
            Tcl_Obj *l = Tcl_NewListObj(0, 0);
            for (int k = 0; nomes_cfg[k]; k++) Tcl_ListObjAppendElement(0, l, linha_cfg(f, k));
            Tcl_SetObjResult(interp, l);
            return TCL_OK;
        }
        if (objc == 3) {
            int k = acha_cfg(objv[2]);
            if (k < 0) {
                mos_tk13_erro(interp, "unknown option \"%s\"", Tcl_GetString(objv[2]));
                return TCL_ERROR;
            }
            Tcl_SetObjResult(interp, linha_cfg(f, k));
            return TCL_OK;
        }
        return configura(interp, f, objc - 2, objv + 2);
    case P_COPY: return cmd_copy(interp, f, objc, objv);
    case P_DATA: return cmd_data_write(interp, f, objc, objv, 0);
    case P_WRITE: return cmd_data_write(interp, f, objc, objv, 1);
    case P_GET:
        if (objc != 4) {
            Tcl_WrongNumArgs(interp, 2, objv, "x y");
            return TCL_ERROR;
        }
        if (Tcl_GetIntFromObj(interp, objv[2], &x) != TCL_OK || Tcl_GetIntFromObj(interp, objv[3], &y) != TCL_OK)
            return TCL_ERROR;
        if (x < 0 || y < 0 || x >= f->w || y >= f->h) return fora(interp, objv[0], "get");
        {
            const unsigned char *p = f->pix + ((size_t)y * f->w + x) * 4;
            char b[32];
            snprintf(b, sizeof b, "%d %d %d", p[0], p[1], p[2]);
            Tcl_SetObjResult(interp, Tcl_NewStringObj(b, -1));
        }
        return TCL_OK;
    case P_PUT: return cmd_put(interp, f, objc, objv);
    case P_READ: {
        if (objc < 3) {
            Tcl_WrongNumArgs(interp, 2, objv, "fileName ?options?");
            return TCL_ERROR;
        }
        opcoes o;
        if (parse_opcoes(interp, Tk_MainWindow(interp), objc, objv, 3, O_FORMAT | O_FROM | O_SHRINK | O_TO, &o) !=
            TCL_OK)
            return TCL_ERROR;
        int sx = 0, sy = 0, sw = -1, sh = -1;
        if (o.nfrom) {
            sx = o.from[0];
            sy = o.from[1];
            if (o.nfrom == 4) {
                sw = o.from[2] - sx;
                sh = o.from[3] - sy;
            }
        }
        return le_arquivo(interp, f, Tcl_GetString(objv[2]), o.formato, o.nto ? o.to[0] : 0, o.nto ? o.to[1] : 0, sx,
                          sy, sw, sh, 0, (o.tem & O_SHRINK) != 0);
    }
    case P_REDITHER:
        if (objc != 2) {
            Tcl_WrongNumArgs(interp, 2, objv, 0);
            return TCL_ERROR;
        }
        Tk_DitherPhoto(f, 0, 0, f->w, f->h);
        return TCL_OK;
    case P_TRANSP: {
        if (objc < 3) {
            Tcl_WrongNumArgs(interp, 2, objv, "option ?arg arg ...?");
            return TCL_ERROR;
        }
        static const char *const ts[] = {"get", "set", 0};
        int t;
        if (Tcl_GetIndexFromObj(interp, objv[2], (const char **)ts, "option", 0, &t) != TCL_OK) return TCL_ERROR;
        if (objc != (t ? 6 : 5)) {
            Tcl_WrongNumArgs(interp, 3, objv, t ? "x y boolean" : "x y");
            return TCL_ERROR;
        }
        if (Tcl_GetIntFromObj(interp, objv[3], &x) != TCL_OK || Tcl_GetIntFromObj(interp, objv[4], &y) != TCL_OK)
            return TCL_ERROR;
        int bv = 0;
        if (t && Tcl_GetBooleanFromObj(interp, objv[5], &bv) != TCL_OK) return TCL_ERROR;
        if (x < 0 || y < 0 || x >= f->w || y >= f->h) return fora(interp, objv[0], t ? "transparency set" : "transparency get");
        unsigned char *p = f->pix + ((size_t)y * f->w + x) * 4;
        if (!t) {
            Tcl_SetObjResult(interp, Tcl_NewBooleanObj(p[3] == 0));
            return TCL_OK;
        }
        p[3] = bv ? 0 : 255;
        Tk_ImageChanged(f->tk, x, y, 1, 1, f->w, f->h);
        return TCL_OK;
    }
    }
    return TCL_OK;
}
static void foto_cmd_morreu(ClientData cd) {
    foto *f = cd;
    if (!f->cmd) return;
    f->cmd = 0;
    if (f->tk) Tk_DeleteImage(f->interp, Tk_NameOfImage(f->tk));
}
static int foto_cria(Tcl_Interp *interp, char *name, int objc, Tcl_Obj *const objv[], Tk_ImageType *typePtr,
                     Tk_ImageMaster master, ClientData *masterDataPtr) {
    (void)typePtr;
    foto *f = mos_tk13_alloc(sizeof *f);
    f->tk = master;
    f->interp = interp;
    f->gamma = 1.0;
    if (configura(interp, f, objc, objv) != TCL_OK) {
        f->tk = 0;
        foto_delete(f);
        return TCL_ERROR;
    }
    f->cmd = Tcl_CreateObjCommand(interp, name, foto_cmd, f, foto_cmd_morreu);
    *masterDataPtr = f;
    return TCL_OK;
}
static Tk_ImageType tipo_foto = {"photo", foto_cria, foto_get, foto_display, foto_free, foto_delete, foto_ps, 0, 0};

void mos_tk13_foto_init(void) {
    Tk_CreatePhotoImageFormat(&fmt_gif);
    Tk_CreatePhotoImageFormat(&fmt_ppm);
    Tk_CreateImageType(&tipo_foto);
}
