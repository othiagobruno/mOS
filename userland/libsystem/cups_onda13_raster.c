/*
 * mOS libSystem — o raster do CUPS (cups/raster.h) de verdade: leitura e escrita dos fluxos CUPS Raster v1, v2
 * (comprimido) e v3, do PWG Raster (PWG 5102.4) e do Apple Raster ("UNIRAST"), nas duas ordens de bytes, com a
 * compressão por repetição de linhas e de pixels; e o cabeçalho de página do PWG (cupsRasterInitPWGHeader) e o
 * cabeçalho padrão do cupsRasterInterpretPPD. Os campos que cada formato guarda e os códigos do Apple Raster foram
 * medidos no libcups do macOS.
 */
#include "cups_onda13.h"

#define TAM_CAB 1796                        /* sizeof(cups_page_header2_t) */
#define INI_NUM 256                         /* primeiro campo numérico */
#define FIM_NUM 580                         /* cupsString[0]: a partir daqui só texto */

struct _cups_raster_s {
    unsigned sync;
    void *ctx;
    cups_raster_iocb_t io;
    cups_mode_t modo;
    cups_page_header2_t cab;
    unsigned restantes;                     /* linhas que faltam na página */
    unsigned contagem;                      /* repetições pendentes da linha atual */
    int invertido, comprimido, apple, bpp;
    unsigned paginas_apple;                 /* Apple Raster: total de páginas (cabeçalho do fluxo) */
    int cab_apple_escrito;
    unsigned char *linha, *ant;             /* linha em montagem / linha anterior (escrita) */
    unsigned pos;                           /* bytes já preenchidos de 'linha' */
    unsigned char *buf, *bp, *bfim;         /* leitura bufferizada */
    size_t bufcap;
};

/* ---------------------------------------------------------------- erros (acumulam como no CUPS) */
static char *cups13_raster_erro;
static void raster_erro(const char *fmt, ...) {
    char m[256];
    va_list ap; va_start(ap, fmt);
    vsnprintf(m, sizeof m, fmt, ap);
    va_end(ap);
    size_t a = cups13_raster_erro ? strlen(cups13_raster_erro) : 0, b = strlen(m);
    char *n = realloc(cups13_raster_erro, a + b + 1);
    if (!n) return;
    memcpy(n + a, m, b + 1);
    cups13_raster_erro = n;
}
const char *cupsRasterErrorString(void) { return cups13_raster_erro; }

/* ---------------------------------------------------------------- E/S */
static ssize_t io_fd_le(void *c, unsigned char *b, size_t n) {
    for (;;) { ssize_t r = read(*(int *)c, b, n); if (r < 0 && (errno == EINTR || errno == EAGAIN)) continue; return r; }
}
static ssize_t io_fd_escreve(void *c, unsigned char *b, size_t n) {
    for (;;) { ssize_t r = write(*(int *)c, b, n); if (r < 0 && (errno == EINTR || errno == EAGAIN)) continue; return r; }
}
static int escreve_tudo(cups_raster_t *r, const void *d, size_t n) {
    const unsigned char *p = d;
    while (n) {
        ssize_t w = r->io(r->ctx, (unsigned char *)p, n);
        if (w <= 0) { raster_erro("Unable to write raster data: %s\n", strerror(errno)); return -1; }
        p += w; n -= (size_t)w;
    }
    return 0;
}
/* leitura com buffer: os dados comprimidos vêm em pedaços pequenos */
static int le_tudo(cups_raster_t *r, void *d, size_t n) {
    unsigned char *o = d;
    while (n) {
        if (r->bp >= r->bfim) {
            if (!r->buf) {
                r->bufcap = 65536;
                if (!(r->buf = malloc(r->bufcap))) return -1;
            }
            ssize_t k = r->io(r->ctx, r->buf, r->bufcap);
            if (k <= 0) return -1;
            r->bp = r->buf; r->bfim = r->buf + k;
        }
        size_t c = (size_t)(r->bfim - r->bp) < n ? (size_t)(r->bfim - r->bp) : n;
        memcpy(o, r->bp, c);
        r->bp += c; o += c; n -= c;
    }
    return 0;
}
static unsigned troca32(unsigned v) { return (v >> 24) | ((v >> 8) & 0xff00) | ((v << 8) & 0xff0000) | (v << 24); }
static void troca_cab(cups_page_header2_t *h) {
    unsigned *u = (unsigned *)((char *)h + INI_NUM);
    for (int i = 0; i < (FIM_NUM - INI_NUM) / 4; i++) u[i] = troca32(u[i]);
}

/* ---------------------------------------------------------------- abertura */
cups_raster_t *cupsRasterOpenIO(cups_raster_iocb_t io, void *ctx, cups_mode_t modo) {
    if (!io) { raster_erro("%s\n", strerror(EINVAL)); return 0; }
    cups_raster_t *r = calloc(1, sizeof *r);
    if (!r) { raster_erro("Unable to allocate memory for raster stream: %s\n", strerror(errno)); return 0; }
    r->io = io; r->ctx = ctx; r->modo = modo;
    if (modo == CUPS_RASTER_READ) {
        unsigned char s[4];
        if (le_tudo(r, s, 4)) { raster_erro("Unable to read header from raster stream: %s\n", strerror(errno)); cupsRasterClose(r); return 0; }
        memcpy(&r->sync, s, 4);
        switch (r->sync) {
        case CUPS_RASTER_SYNC: case CUPS_RASTER_SYNCv1: break;
        case CUPS_RASTER_REVSYNC: case CUPS_RASTER_REVSYNCv1: r->invertido = 1; break;
        case CUPS_RASTER_SYNCv2: r->comprimido = 1; break;
        case CUPS_RASTER_REVSYNCv2: r->comprimido = 1; r->invertido = 1; break;
        case CUPS_RASTER_SYNCapple: case CUPS_RASTER_REVSYNCapple: {
            unsigned char t[4];
            if (le_tudo(r, t, 4) || memcmp(t, "AST", 4)) {     /* "UNIRAST\0" */
                raster_erro("Unknown raster format %08x!\n", r->sync);
                cupsRasterClose(r);
                return 0;
            }
            unsigned char pc[4];
            if (le_tudo(r, pc, 4)) { raster_erro("Unable to read header from raster stream: %s\n", strerror(errno)); cupsRasterClose(r); return 0; }
            r->paginas_apple = (unsigned)pc[0] << 24 | (unsigned)pc[1] << 16 | (unsigned)pc[2] << 8 | pc[3];
            r->comprimido = r->apple = 1;
            break;
        }
        default:
            raster_erro("Unknown raster format %08x!\n", r->sync);
            cupsRasterClose(r);
            return 0;
        }
        return r;
    }
    /* escrita: o sync sai na ordem de bytes da máquina, menos o PWG e o Apple, que são big-endian */
    unsigned char s[8];
    size_t n = 4;
    switch (modo) {
    case CUPS_RASTER_WRITE: r->sync = CUPS_RASTER_SYNC; memcpy(s, &r->sync, 4); break;
    case CUPS_RASTER_WRITE_COMPRESSED: r->sync = CUPS_RASTER_SYNCv2; r->comprimido = 1; memcpy(s, &r->sync, 4); break;
    case CUPS_RASTER_WRITE_PWG:
        r->sync = troca32(CUPS_RASTER_SYNC_PWG); r->comprimido = 1; r->invertido = 1;
        memcpy(s, "RaS2", 4);
        break;
    case CUPS_RASTER_WRITE_APPLE:
        r->comprimido = r->apple = 1; r->invertido = 1;
        memcpy(s, "UNIRAST", 8); n = 8;
        r->paginas_apple = 0xffffffffu;
        break;
    default:
        raster_erro("%s\n", strerror(EINVAL));
        free(r);
        return 0;
    }
    if (escreve_tudo(r, s, n)) { free(r); return 0; }
    return r;
}
cups_raster_t *cupsRasterOpen(int fd, cups_mode_t modo) {
    int *c = malloc(sizeof *c);
    if (!c) return 0;
    *c = fd;
    cups_raster_t *r = cupsRasterOpenIO(modo == CUPS_RASTER_READ ? io_fd_le : io_fd_escreve, c, modo);
    if (!r) { free(c); return 0; }
    return r;                                       /* o contexto é nosso: o Close o libera */
}

/* linha repetida pendente da escrita comprimida */
static int descarrega_linha(cups_raster_t *r);
void cupsRasterClose(cups_raster_t *r) {
    if (!r) return;
    if (r->modo != CUPS_RASTER_READ && r->contagem) descarrega_linha(r);
    if (r->io == io_fd_le || r->io == io_fd_escreve) free(r->ctx);
    free(r->linha); free(r->ant); free(r->buf);
    free(r);
}

/* ---------------------------------------------------------------- cabeçalho */
static unsigned cores_do_espaco(unsigned cs) {
    switch (cs) {
    case CUPS_CSPACE_W: case CUPS_CSPACE_K: case CUPS_CSPACE_WHITE: case CUPS_CSPACE_GOLD: case CUPS_CSPACE_SILVER:
    case CUPS_CSPACE_SW: case CUPS_CSPACE_GRAYE: case CUPS_CSPACE_ICC1: case CUPS_CSPACE_DEVICE1: return 1;
    case CUPS_CSPACE_RGB: case CUPS_CSPACE_CMY: case CUPS_CSPACE_YMC: case CUPS_CSPACE_CIEXYZ: case CUPS_CSPACE_CIELab:
    case CUPS_CSPACE_SRGB: case CUPS_CSPACE_ADOBERGB: case CUPS_CSPACE_P3E: case CUPS_CSPACE_ICC3: case CUPS_CSPACE_DEVICE3: return 3;
    case CUPS_CSPACE_RGBA: case CUPS_CSPACE_RGBW: case CUPS_CSPACE_CMYK: case CUPS_CSPACE_YMCK: case CUPS_CSPACE_KCMY:
    case CUPS_CSPACE_GMCK: case CUPS_CSPACE_GMCS: case CUPS_CSPACE_ICC4: case CUPS_CSPACE_DEVICE4: return 4;
    case CUPS_CSPACE_KCMYcm: return 6;
    default:
        if (cs >= CUPS_CSPACE_ICC1 && cs <= CUPS_CSPACE_ICCF) return cs - CUPS_CSPACE_ICC1 + 1;
        if (cs >= CUPS_CSPACE_DEVICE1 && cs <= CUPS_CSPACE_DEVICE1 + 14) return cs - CUPS_CSPACE_DEVICE1 + 1;
        return 1;
    }
}
/* confere o cabeçalho e prepara os contadores da página; 0 se o cabeçalho não serve */
static int atualiza(cups_raster_t *r) {
    cups_page_header2_t *h = &r->cab;
    if (!h->cupsNumColors) h->cupsNumColors = cores_do_espaco(h->cupsColorSpace);
    unsigned bpc = h->cupsBitsPerColor;
    if (h->cupsBytesPerLine == 0 || h->cupsHeight == 0 || h->cupsWidth == 0 ||
        (bpc != 1 && bpc != 2 && bpc != 4 && bpc != 8 && bpc != 16) || h->cupsBitsPerPixel == 0 ||
        h->cupsBitsPerPixel > 240 || h->cupsColorOrder > CUPS_ORDER_PLANAR) {
        raster_erro("Invalid raster header.\n");
        return 0;
    }
    if (h->cupsColorOrder == CUPS_ORDER_CHUNKED) r->bpp = (int)((h->cupsBitsPerPixel + 7) / 8);
    else r->bpp = (int)((bpc + 7) / 8);
    if (r->bpp < 1) r->bpp = 1;
    if (h->cupsBytesPerLine % (unsigned)r->bpp) { raster_erro("Invalid raster header.\n"); return 0; }
    if (h->cupsBytesPerLine > 0x7fffffffu / 2) { raster_erro("Raster line too long.\n"); return 0; }
    r->restantes = h->cupsHeight;
    if (h->cupsColorOrder == CUPS_ORDER_PLANAR) r->restantes *= h->cupsNumColors;
    r->contagem = 0;
    r->pos = 0;
    free(r->linha); free(r->ant);
    r->linha = malloc(h->cupsBytesPerLine);
    r->ant = malloc(h->cupsBytesPerLine);
    if (!r->linha || !r->ant) { raster_erro("Unable to allocate memory for raster line.\n"); return 0; }
    return 1;
}

/* Apple Raster: código do espaço de cor no arquivo <-> cups_cspace_t (medido no macOS) */
static int apple_cs(unsigned cs) {
    switch (cs) {
    case CUPS_CSPACE_SRGB: return 1;
    case CUPS_CSPACE_CIELab: return 2;
    case CUPS_CSPACE_ADOBERGB: return 3;
    case CUPS_CSPACE_W: return 4;
    case CUPS_CSPACE_RGB: return 5;
    case CUPS_CSPACE_CMYK: return 6;
    case CUPS_CSPACE_P3E: return 7;
    default: return 0;
    }
}
static unsigned cs_apple(int c) {
    static const unsigned t[8] = {CUPS_CSPACE_SW, CUPS_CSPACE_SRGB, CUPS_CSPACE_CIELab, CUPS_CSPACE_ADOBERGB,
                                  CUPS_CSPACE_W, CUPS_CSPACE_RGB, CUPS_CSPACE_CMYK, CUPS_CSPACE_P3E};
    return c >= 0 && c < 8 ? t[c] : CUPS_CSPACE_SW;
}
static void poe_be32(unsigned char *p, unsigned v) { p[0] = (unsigned char)(v >> 24); p[1] = (unsigned char)(v >> 16); p[2] = (unsigned char)(v >> 8); p[3] = (unsigned char)v; }
static unsigned le_be32(const unsigned char *p) { return (unsigned)p[0] << 24 | (unsigned)p[1] << 16 | (unsigned)p[2] << 8 | p[3]; }

static unsigned le_cab(cups_raster_t *r) {
    if (!r || r->modo != CUPS_RASTER_READ) return 0;
    /* pula o que sobrou da página anterior */
    if (r->restantes || r->contagem) {
        unsigned char *t = malloc(r->cab.cupsBytesPerLine ? r->cab.cupsBytesPerLine : 1);
        if (!t) return 0;
        while (r->restantes) if (!cupsRasterReadPixels(r, t, r->cab.cupsBytesPerLine)) break;
        free(t);
    }
    memset(&r->cab, 0, sizeof r->cab);
    if (r->apple) {
        unsigned char a[32];
        if (le_tudo(r, a, 32)) return 0;
        cups_page_header2_t *h = &r->cab;
        strcpy(h->MediaClass, "PwgRaster");
        h->cupsBitsPerPixel = a[0];
        h->cupsColorSpace = cs_apple(a[1]);
        h->cupsNumColors = a[1] == 6 ? 4 : (a[1] == 0 || a[1] == 4) ? 1 : 3;
        h->cupsBitsPerColor = h->cupsBitsPerPixel / h->cupsNumColors;
        h->Duplex = a[2] >= 2;
        h->Tumble = a[2] == 2;
        h->cupsInteger[8] = a[3];
        h->MediaPosition = a[5];
        h->cupsWidth = le_be32(a + 12);
        h->cupsHeight = le_be32(a + 16);
        h->HWResolution[0] = h->HWResolution[1] = le_be32(a + 20);
        h->cupsBytesPerLine = (h->cupsWidth * h->cupsBitsPerPixel + 7) / 8;
        h->cupsInteger[0] = r->paginas_apple;
        if (h->HWResolution[0]) {
            h->cupsPageSize[0] = (float)h->cupsWidth * 72.0f / (float)h->HWResolution[0];
            h->cupsPageSize[1] = (float)h->cupsHeight * 72.0f / (float)h->HWResolution[0];
            h->PageSize[0] = (unsigned)h->cupsPageSize[0];
            h->PageSize[1] = (unsigned)h->cupsPageSize[1];
        }
    } else {
        if (le_tudo(r, &r->cab, TAM_CAB)) return 0;
        if (r->invertido) troca_cab(&r->cab);
    }
    return (unsigned)atualiza(r);
}
unsigned cupsRasterReadHeader2(cups_raster_t *r, cups_page_header2_t *h) {
    if (!le_cab(r)) return 0;
    if (h) memcpy(h, &r->cab, sizeof *h);
    return 1;
}
unsigned cupsRasterReadHeader(cups_raster_t *r, cups_page_header_t *h) {
    if (!le_cab(r)) return 0;
    if (h) memcpy(h, &r->cab, sizeof *h);
    return 1;
}

static unsigned escreve_cab(cups_raster_t *r) {
    if (!atualiza(r)) return 0;
    cups_page_header2_t f;
    if (r->modo == CUPS_RASTER_WRITE_APPLE) {
        const cups_page_header2_t *h = &r->cab;
        if (!r->cab_apple_escrito) {
            unsigned char pc[4];
            poe_be32(pc, h->cupsInteger[0]);                 /* TotalPageCount */
            if (escreve_tudo(r, pc, 4)) return 0;
            r->cab_apple_escrito = 1;
        }
        unsigned char a[32];
        memset(a, 0, sizeof a);
        a[0] = (unsigned char)h->cupsBitsPerPixel;
        a[1] = (unsigned char)apple_cs(h->cupsColorSpace);
        a[2] = !h->Duplex ? 1 : h->Tumble ? 2 : 3;
        a[3] = (unsigned char)h->cupsInteger[8];             /* PrintQuality */
        a[5] = (unsigned char)h->MediaPosition;
        poe_be32(a + 12, h->cupsWidth);
        poe_be32(a + 16, h->cupsHeight);
        poe_be32(a + 20, h->HWResolution[0]);
        return escreve_tudo(r, a, 32) ? 0 : 1;
    }
    if (r->modo == CUPS_RASTER_WRITE_PWG) {
        /* o PWG Raster guarda só os campos da PWG 5102.4; o resto vai zerado */
        const cups_page_header2_t *h = &r->cab;
        memset(&f, 0, sizeof f);
        strcpy(f.MediaClass, "PwgRaster");
        memcpy(f.MediaColor, h->MediaColor, sizeof f.MediaColor);
        memcpy(f.MediaType, h->MediaType, sizeof f.MediaType);
        memcpy(f.OutputType, h->OutputType, sizeof f.OutputType);
        f.CutMedia = h->CutMedia; f.Duplex = h->Duplex;
        f.HWResolution[0] = h->HWResolution[0]; f.HWResolution[1] = h->HWResolution[1];
        memcpy(f.ImagingBoundingBox, h->ImagingBoundingBox, sizeof f.ImagingBoundingBox);
        f.InsertSheet = h->InsertSheet; f.Jog = h->Jog; f.LeadingEdge = h->LeadingEdge; f.ManualFeed = h->ManualFeed;
        f.MediaPosition = h->MediaPosition; f.MediaWeight = h->MediaWeight; f.NumCopies = h->NumCopies;
        f.Orientation = h->Orientation; f.PageSize[0] = h->PageSize[0]; f.PageSize[1] = h->PageSize[1];
        f.Tumble = h->Tumble; f.cupsWidth = h->cupsWidth; f.cupsHeight = h->cupsHeight;
        f.cupsBitsPerColor = h->cupsBitsPerColor; f.cupsBitsPerPixel = h->cupsBitsPerPixel;
        f.cupsBytesPerLine = h->cupsBytesPerLine; f.cupsColorOrder = h->cupsColorOrder;
        f.cupsColorSpace = h->cupsColorSpace; f.cupsNumColors = h->cupsNumColors;
        f.cupsInteger[0] = h->cupsInteger[0]; f.cupsInteger[1] = h->cupsInteger[1]; f.cupsInteger[2] = h->cupsInteger[2];
        f.cupsInteger[7] = 0xffffff;                          /* AlternatePrimary: branco */
        memcpy(f.cupsRenderingIntent, h->cupsRenderingIntent, sizeof f.cupsRenderingIntent);
        memcpy(f.cupsPageSizeName, h->cupsPageSizeName, sizeof f.cupsPageSizeName);
        troca_cab(&f);
    } else memcpy(&f, &r->cab, sizeof f);
    return escreve_tudo(r, &f, TAM_CAB) ? 0 : 1;
}
unsigned cupsRasterWriteHeader2(cups_raster_t *r, cups_page_header2_t *h) {
    if (!r || !h || r->modo == CUPS_RASTER_READ) return 0;
    if (r->contagem && descarrega_linha(r)) return 0;
    memcpy(&r->cab, h, sizeof *h);
    return escreve_cab(r);
}
unsigned cupsRasterWriteHeader(cups_raster_t *r, cups_page_header_t *h) {
    if (!r || !h || r->modo == CUPS_RASTER_READ) return 0;
    if (r->contagem && descarrega_linha(r)) return 0;
    memset(&r->cab, 0, sizeof r->cab);
    memcpy(&r->cab, h, sizeof *h);
    return escreve_cab(r);
}

/* ---------------------------------------------------------------- pixels */
/* troca os bytes de amostras de 16 bits quando o fluxo é da outra ordem */
static void troca16(cups_raster_t *r, unsigned char *p, unsigned n) {
    if (!r->invertido || r->cab.cupsBitsPerColor != 16) return;
    for (unsigned i = 0; i + 1 < n; i += 2) { unsigned char t = p[i]; p[i] = p[i + 1]; p[i + 1] = t; }
}
/* comprime uma linha: repetição (0..127 = n+1 pixels iguais) e literal (257-n pixels) */
static int descarrega_linha(cups_raster_t *r) {
    if (!r->contagem) return 0;
    unsigned L = r->cab.cupsBytesPerLine;
    unsigned char *lin = r->ant;
    int bpp = r->bpp;
    size_t cap = (size_t)L + L / (size_t)bpp + 16;
    unsigned char *o = malloc(cap), *w = o;
    if (!o) return -1;
    *w++ = (unsigned char)(r->contagem - 1);
    const unsigned char *p = lin, *fim = lin + L, *ultimo = fim - bpp;
    while (p < fim) {
        const unsigned char *ini = p;
        p += bpp;
        if (p == fim) {
            *w++ = 0;
            memcpy(w, ini, (size_t)bpp); w += bpp;
        } else if (!memcmp(ini, p, (size_t)bpp)) {
            int c = 2;
            while (c < 128 && p < ultimo && !memcmp(p, p + bpp, (size_t)bpp)) { c++; p += bpp; }
            *w++ = (unsigned char)(c - 1);
            memcpy(w, p, (size_t)bpp); w += bpp;
            p += bpp;
        } else {
            int c = 1;
            while (c < 128 && p < ultimo && memcmp(p, p + bpp, (size_t)bpp)) { c++; p += bpp; }
            if (p >= ultimo && c < 128) { c++; p += bpp; }
            *w++ = (unsigned char)(257 - c);
            memcpy(w, ini, (size_t)c * (size_t)bpp); w += c * bpp;
        }
    }
    int e = escreve_tudo(r, o, (size_t)(w - o));
    free(o);
    r->contagem = 0;
    return e;
}
unsigned cupsRasterWritePixels(cups_raster_t *r, unsigned char *px, unsigned n) {
    if (!r || r->modo == CUPS_RASTER_READ || !r->linha) return 0;
    if (!r->restantes) return 0;
    unsigned L = r->cab.cupsBytesPerLine, feito = 0;
    if (!r->comprimido) {
        unsigned char *t = 0;
        if (r->invertido && r->cab.cupsBitsPerColor == 16) {
            if (!(t = malloc(n))) return 0;
            memcpy(t, px, n); troca16(r, t, n);
        }
        if (escreve_tudo(r, t ? t : px, n)) { free(t); return 0; }
        free(t);
        r->pos += n;
        while (r->pos >= L && r->restantes) { r->pos -= L; r->restantes--; }
        return n;
    }
    while (feito < n && r->restantes) {
        unsigned c = L - r->pos < n - feito ? L - r->pos : n - feito;
        memcpy(r->linha + r->pos, px + feito, c);
        r->pos += c; feito += c;
        if (r->pos < L) break;
        r->pos = 0;
        r->restantes--;
        troca16(r, r->linha, L);
        if (r->contagem && r->contagem < 256 && !memcmp(r->linha, r->ant, L)) r->contagem++;
        else {
            if (r->contagem && descarrega_linha(r)) return 0;
            memcpy(r->ant, r->linha, L);
            r->contagem = 1;
        }
        if (!r->restantes && descarrega_linha(r)) return 0;
    }
    return n;
}
/* descomprime a próxima linha em r->linha; o valor 128 (fim de linha do PWG) completa com branco */
static int le_linha_comprimida(cups_raster_t *r) {
    unsigned L = r->cab.cupsBytesPerLine;
    int bpp = r->bpp;
    unsigned char rep;
    if (le_tudo(r, &rep, 1)) return -1;
    r->contagem = (unsigned)rep + 1;
    unsigned char *p = r->linha, *fim = r->linha + L;
    while (p < fim) {
        unsigned char c;
        if (le_tudo(r, &c, 1)) return -1;
        if (c == 128) {
            unsigned char branco = (r->cab.cupsColorSpace == CUPS_CSPACE_K || r->cab.cupsColorSpace == CUPS_CSPACE_CMYK) ? 0 : 0xff;
            memset(p, branco, (size_t)(fim - p));
            break;
        }
        if (c < 128) {
            size_t k = (size_t)c + 1;
            if ((size_t)(fim - p) < k * (size_t)bpp) k = (size_t)(fim - p) / (size_t)bpp;
            if (le_tudo(r, p, (size_t)bpp)) return -1;
            for (size_t i = 1; i < k; i++) memcpy(p + i * (size_t)bpp, p, (size_t)bpp);
            p += k * (size_t)bpp;
            if (k == 0) return -1;
        } else {
            size_t k = (size_t)(257 - c) * (size_t)bpp;
            if ((size_t)(fim - p) < k) { raster_erro("Read past end of raster line (%d of %d).\n", (int)(p - r->linha + k), (int)L); return -1; }
            if (le_tudo(r, p, k)) return -1;
            p += k;
        }
    }
    troca16(r, r->linha, L);
    return 0;
}
unsigned cupsRasterReadPixels(cups_raster_t *r, unsigned char *px, unsigned n) {
    if (!r || r->modo != CUPS_RASTER_READ || !r->linha || !px) return 0;
    if (!r->restantes) return 0;
    unsigned L = r->cab.cupsBytesPerLine, feito = 0;
    if (!r->comprimido) {
        if (le_tudo(r, px, n)) return 0;
        troca16(r, px, n);
        r->pos += n;
        while (r->pos >= L && r->restantes) { r->pos -= L; r->restantes--; }
        return n;
    }
    while (feito < n && r->restantes) {
        if (r->pos == 0 && r->contagem == 0) {
            if (le_linha_comprimida(r)) return 0;
        }
        unsigned c = L - r->pos < n - feito ? L - r->pos : n - feito;
        memcpy(px + feito, r->linha + r->pos, c);
        r->pos += c; feito += c;
        if (r->pos == L) {
            r->pos = 0;
            r->restantes--;
            r->contagem--;
        }
    }
    return feito;
}

/* ---------------------------------------------------------------- cabeçalhos prontos */
int cupsRasterInitPWGHeader(cups_page_header2_t *h, pwg_media_t *m, const char *tipo, int xdpi, int ydpi,
                            const char *lados, const char *verso) {
    if (!h || !m || !tipo || xdpi <= 0 || ydpi <= 0) { raster_erro("%s", strerror(EINVAL)); return 0; }
    memset(h, 0, sizeof *h);
    h->PageSize[0] = (unsigned)(72 * m->width / 2540);
    h->PageSize[1] = (unsigned)(72 * m->length / 2540);
    h->cupsPageSize[0] = (float)h->PageSize[0];
    h->cupsPageSize[1] = (float)h->PageSize[1];
    h->ImagingBoundingBox[2] = h->PageSize[0];
    h->ImagingBoundingBox[3] = h->PageSize[1];
    h->HWResolution[0] = (unsigned)xdpi;
    h->HWResolution[1] = (unsigned)ydpi;
    h->cupsWidth = (unsigned)(m->width * xdpi / 2540);
    h->cupsHeight = (unsigned)(m->length * ydpi / 2540);
    if (m->pwg) snprintf(h->cupsPageSizeName, sizeof h->cupsPageSizeName, "%s", m->pwg);
    h->cupsInteger[1] = 1;                                    /* CrossFeedTransform */
    h->cupsInteger[2] = 1;                                    /* FeedTransform */
    h->cupsInteger[5] = h->cupsWidth;                         /* ImageBoxRight */
    h->cupsInteger[6] = h->cupsHeight;                        /* ImageBoxBottom */
    unsigned bpc = 0, cs = 0, nc = 0;
    const char *us = strrchr(tipo, '_');
    if (us) {
        bpc = (unsigned)atoi(us + 1);
        size_t L = (size_t)(us - tipo);
        if (L == 5 && !strncmp(tipo, "black", 5)) { cs = CUPS_CSPACE_K; nc = 1; }
        else if (L == 5 && !strncmp(tipo, "sgray", 5)) { cs = CUPS_CSPACE_SW; nc = 1; }
        else if (L == 4 && !strncmp(tipo, "srgb", 4)) { cs = CUPS_CSPACE_SRGB; nc = 3; }
        else if (L == 9 && !strncmp(tipo, "adobe-rgb", 9)) { cs = CUPS_CSPACE_ADOBERGB; nc = 3; }
        else if (L == 3 && !strncmp(tipo, "rgb", 3)) { cs = CUPS_CSPACE_RGB; nc = 3; }
        else if (L == 4 && !strncmp(tipo, "cmyk", 4)) { cs = CUPS_CSPACE_CMYK; nc = 4; }
        else if (L > 6 && !strncmp(tipo, "device", 6)) {
            int k = atoi(tipo + 6);
            if (k >= 1 && k <= 15) { cs = CUPS_CSPACE_DEVICE1 + (unsigned)k - 1; nc = (unsigned)k; }
        }
    }
    int ok = nc && (bpc == 8 || bpc == 16 || (bpc == 1 && nc == 1 && (cs == CUPS_CSPACE_K || cs == CUPS_CSPACE_SW)));
    if (!ok) { raster_erro("Unsupported raster type '%s'.", tipo); return 0; }
    h->cupsColorOrder = CUPS_ORDER_CHUNKED;
    h->cupsColorSpace = (cups_cspace_t)cs;
    h->cupsNumColors = nc;
    h->cupsBitsPerColor = bpc;
    h->cupsBitsPerPixel = bpc * nc;
    h->cupsBytesPerLine = (h->cupsWidth * h->cupsBitsPerPixel + 7) / 8;
    if (lados) {
        if (!strcmp(lados, "two-sided-long-edge")) h->Duplex = CUPS_TRUE;
        else if (!strcmp(lados, "two-sided-short-edge")) { h->Duplex = CUPS_TRUE; h->Tumble = CUPS_TRUE; }
        else if (strcmp(lados, "one-sided")) { raster_erro("Unsupported sides value '%s'.", lados); return 0; }
        if (verso) {
            int cf = 1, ft = 1;
            if (!strcmp(verso, "flipped")) { if (h->Tumble) cf = -1; else ft = -1; }
            else if (!strcmp(verso, "manual-tumble")) { if (h->Tumble) { cf = -1; ft = -1; } }
            else if (!strcmp(verso, "rotated")) { if (!h->Tumble) { cf = -1; ft = -1; } }
            else if (strcmp(verso, "normal")) { raster_erro("Unsupported sheet_back value '%s'.", verso); return 0; }
            h->cupsInteger[1] = (unsigned)cf;
            h->cupsInteger[2] = (unsigned)ft;
        }
    }
    return 1;
}
/* sem PPD, o cabeçalho padrão do CUPS (Carta, 100 dpi, 1 bit preto); as opções só agem através de um PPD */
int cupsRasterInterpretPPD(cups_page_header2_t *h, ppd_file_t *ppd, int nopc, cups_option_t *opc, cups_interpret_cb_t cb) {
    (void)nopc; (void)opc;
    if (!h) { raster_erro("Page header cannot be NULL!\n"); return -1; }
    memset(h, 0, sizeof *h);
    h->NumCopies = 1;
    h->PageSize[0] = 612; h->PageSize[1] = 792;
    h->HWResolution[0] = 100; h->HWResolution[1] = 100;
    h->cupsBitsPerColor = 1;
    h->cupsColorOrder = CUPS_ORDER_CHUNKED;
    h->cupsColorSpace = CUPS_CSPACE_K;
    h->cupsBorderlessScalingFactor = 1.0f;
    h->cupsPageSize[0] = 612.0f; h->cupsPageSize[1] = 792.0f;
    h->ImagingBoundingBox[2] = 612; h->ImagingBoundingBox[3] = 792;
    h->cupsImagingBBox[2] = 612.0f; h->cupsImagingBBox[3] = 792.0f;
    h->cupsInteger[0] = 0x80000000u;
    strcpy(h->cupsPageSizeName, "Letter");
    if (ppd) {
        /* tamanho marcado no PPD */
        ppd_size_t *t = ppdPageSize(ppd, 0);
        if (t) {
            h->PageSize[0] = (unsigned)t->width; h->PageSize[1] = (unsigned)t->length;
            h->cupsPageSize[0] = t->width; h->cupsPageSize[1] = t->length;
            h->ImagingBoundingBox[0] = (unsigned)t->left; h->ImagingBoundingBox[1] = (unsigned)t->bottom;
            h->ImagingBoundingBox[2] = (unsigned)t->right; h->ImagingBoundingBox[3] = (unsigned)t->top;
            h->cupsImagingBBox[0] = t->left; h->cupsImagingBBox[1] = t->bottom;
            h->cupsImagingBBox[2] = t->right; h->cupsImagingBBox[3] = t->top;
            snprintf(h->cupsPageSizeName, sizeof h->cupsPageSizeName, "%s", t->name);
        }
    }
    int pref = 0;
    if (cb && cb(h, pref)) { raster_erro("Page header callback returned error.\n"); return -1; }
    h->cupsBitsPerPixel = h->cupsBitsPerColor * (h->cupsColorOrder == CUPS_ORDER_CHUNKED ? cores_do_espaco(h->cupsColorSpace) : 1);
    if (!h->cupsNumColors) h->cupsNumColors = cores_do_espaco(h->cupsColorSpace);
    h->cupsWidth = (unsigned)((h->cupsImagingBBox[2] - h->cupsImagingBBox[0]) * (float)h->HWResolution[0] / 72.0f + 0.5f);
    h->cupsHeight = (unsigned)((h->cupsImagingBBox[3] - h->cupsImagingBBox[1]) * (float)h->HWResolution[1] / 72.0f + 0.5f);
    h->cupsBytesPerLine = (h->cupsBitsPerPixel * h->cupsWidth + 7) / 8;
    if (h->cupsColorOrder == CUPS_ORDER_BANDED) h->cupsBytesPerLine *= h->cupsNumColors;
    return 0;
}
