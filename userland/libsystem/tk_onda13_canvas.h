/*
 * mOS libSystem — Tk 8.5 (onda 13): o que está por trás de Tk_Canvas e de Tk_PostscriptInfo.
 * O widget canvas (que cria e preenche estas estruturas) ainda não existe no mOS; a API de tk_onda13_canvas.c
 * trabalha sobre elas.
 */
#ifndef MOS_TK_ONDA13_CANVAS_H
#define MOS_TK_ONDA13_CANVAS_H

typedef struct mos_tk13_psinfo {
    double y2;                  /* topo da área impressa, em coordenadas do canvas (Tk_PostscriptY = y2 - y) */
    int colorMode;              /* 0 cor, 1 cinza, 2 mono (o prólogo do AdjustColor decide) */
    int prepass;                /* 1 na passada que só coleta as fontes */
    char *colorVar, *fontVar;   /* -colormap e -fontmap */
    double escala_fonte;        /* pontos do PostScript por ponto da fonte */
    Tcl_HashTable *fontes;      /* fontes usadas (preenchida no prepass) */
} mos_tk13_psinfo;

typedef struct mos_tk13_canvas {
    Tk_Window tkwin;
    Tcl_Interp *interp;
    int x_origem, y_origem;     /* canto da janela em coordenadas do canvas (rolagem) */
    int dx_origem, dy_origem;   /* canto do drawable em coordenadas do canvas */
    Tk_CanvasTextInfo texto;
    Tk_Item *atual;             /* item sob o ponteiro (estado active) */
    Tk_State estado;            /* -state do canvas */
    int tem_area, rx1, ry1, rx2, ry2;   /* área a redesenhar */
    int redesenho_pendente;
    Tcl_IdleProc *redesenha;    /* desenho do widget (NULL: só acumula a área) */
    mos_tk13_psinfo *ps;        /* durante o "postscript" */
} mos_tk13_canvas;

#endif
