/* mOS — física e geometria da rolagem do AppKit, sem Objective-C: o momento (inércia) depois de soltar o trackpad,
 * o filtro do eixo predominante, a borracha das bordas (elastic/rebound) e a geometria do botão da barra de rolagem.
 * A cola ObjC (_NSScrollingMomentumCalculator, _NSScrollingPredominantAxisFilter, NSScrollerImp e as funções
 * _NSElasticDelta*) fica em appkit_privado.c. Teste de host: userland/tests-appkit/scroll_host.c (-DCX_SK_HOST).
 * Os números (taxa de desaceleração, coeficiente da borracha) são do mOS, escolhidos para o comportamento do macOS:
 * a inércia perde ~0,2 % da velocidade por milissegundo e a borda cede cada vez menos quanto mais se puxa. */
#pragma once

typedef struct { double x, y; } sk_pt;
typedef struct { double x, y, w, h; } sk_rect;

/* ---- momento */
typedef struct {
    sk_pt origin, velocity, dest;   /* dest: onde a inércia para (já dentro dos limites) */
    double k;                       /* desaceleração (1/s) */
    double duration;                /* segundos até parar */
    double minx, miny, maxx, maxy;  /* origens possíveis do recorte */
    double tolx, toly;              /* tolerância: distância abaixo da qual a inércia já parou */
} sk_momentum;
void sk_momentum_init(sk_momentum *m, sk_pt origin, sk_pt velocity, sk_rect doc, sk_pt clip_origin, double clip_w,
                      double clip_h, double tol_w, double tol_h);
/* muda o destino (ex.: encaixar numa linha) mantendo a duração; o caminho continua suave */
void sk_momentum_set_destination(sk_momentum *m, sk_pt dest);
sk_pt sk_momentum_position(const sk_momentum *m, double t);
sk_pt sk_momentum_velocity(const sk_momentum *m, double t);

/* ---- eixo predominante (rolar "travado" num eixo quando o gesto é quase reto) */
typedef struct {
    double t[8], dx[8], dy[8];
    int n, head;
    int locked;                     /* 0 livre, 1 horizontal, 2 vertical */
} sk_axis_filter;
void sk_axis_reset(sk_axis_filter *f);
sk_pt sk_axis_filter_delta(sk_axis_filter *f, sk_pt delta, double timestamp);

/* ---- borracha das bordas: quanto o conteúdo anda (elástico) para um puxão (rebound), e o inverso */
double sk_elastic_for_rebound(double rebound);
double sk_rebound_for_elastic(double elastic);
/* posição de volta da borracha: mola criticamente amortecida a partir de (posição, velocidade) depois de dt s */
double sk_elastic_for_time(double initial_position, double initial_velocity, double dt);

/* ---- barra de rolagem: retângulos do botão e da trilha numa barra de w × h */
typedef struct { double w, h; int horizontal; double proportion, value; double min_knob; double inset; } sk_scroller;
sk_rect sk_scroller_track(const sk_scroller *s);
sk_rect sk_scroller_knob(const sk_scroller *s);
/* valor (0..1) do botão quando o ponto p da trilha fica no centro dele */
double sk_scroller_value_at(const sk_scroller *s, sk_pt p);
