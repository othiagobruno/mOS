/* Teste de host da física e da geometria da rolagem do AppKit (appkit_scroll_core.c). Roda no host, sem VM:
 *   gcc -std=c11 -Wall -Wextra -DCX_SK_HOST -Iuserland/libsystem \
 *       userland/libsystem/appkit_scroll_core.c userland/tests-appkit/scroll_host.c -lm \
 *       -o /tmp/appkit-scroll-test && /tmp/appkit-scroll-test */
#include "appkit_scroll_core.h"
#include <stdio.h>
#include <math.h>

static int ok, total;
static void check(int c, const char *w) { total++; if (c) ok++; printf("%s %s\n", c ? "  ok  " : "  FALHA", w); }
static int near(double a, double b, double e) { return fabs(a - b) <= e; }

int main(void) {
    sk_momentum m;
    sk_rect doc = {0, 0, 1000, 20000};
    sk_momentum_init(&m, (sk_pt){0, 1000}, (sk_pt){0, 2000}, doc, (sk_pt){0, 1000}, 1000, 800, 0, 0);
    check(m.duration > 2 && m.duration < 5, "2000 pt/s: a inércia dura alguns segundos");
    check(near(m.dest.y, 1000 + 2000 / 2.002, 5), "destino livre ≈ origem + v/k");
    check(near(sk_momentum_position(&m, 0).y, 1000, 1e-9), "posição no instante 0 = origem");
    check(near(sk_momentum_position(&m, m.duration + 1).y, m.dest.y, 1e-9), "depois da duração: parado no destino");
    sk_pt p1 = sk_momentum_position(&m, 0.1), p2 = sk_momentum_position(&m, 0.2);
    check(p1.y > 1000 && p2.y > p1.y && (p2.y - p1.y) < (p1.y - 1000), "anda sempre para a frente e cada vez mais devagar");
    check(near(sk_momentum_velocity(&m, 0).y, 2000, 2000 * 0.01), "velocidade inicial ≈ a do gesto");
    check(sk_momentum_velocity(&m, m.duration + 0.1).y == 0, "velocidade zero depois de parar");
    sk_momentum_init(&m, (sk_pt){0, 19000}, (sk_pt){0, 5000}, doc, (sk_pt){0, 19000}, 1000, 800, 0, 0);
    check(near(m.dest.y, 19200, 1e-9), "para na borda do documento (20000 − 800)");
    sk_momentum_init(&m, (sk_pt){0, 500}, (sk_pt){0, -9000}, doc, (sk_pt){0, 500}, 1000, 800, 0, 0);
    check(near(m.dest.y, 0, 1e-9), "para no topo, sem passar de 0");
    sk_momentum_init(&m, (sk_pt){0, 1000}, (sk_pt){0, 2000}, doc, (sk_pt){0, 1000}, 1000, 800, 0, 0);
    double dur = m.duration;
    sk_momentum_set_destination(&m, (sk_pt){0, 2000});
    check(near(m.duration, dur, 1e-12) && near(sk_momentum_position(&m, dur).y, 2000, 1e-9), "novo destino: mesma duração, termina nele");
    sk_momentum_init(&m, (sk_pt){5, 5}, (sk_pt){0.5, 0}, doc, (sk_pt){5, 5}, 500, 800, 0, 0);
    check(m.duration == 0 && near(sk_momentum_position(&m, 1).x, 5, 1e-12), "velocidade desprezível: não anda");

    sk_axis_filter f;
    sk_axis_reset(&f);
    sk_pt o = sk_axis_filter_delta(&f, (sk_pt){1, 10}, 0.00);
    o = sk_axis_filter_delta(&f, (sk_pt){1, 10}, 0.01);
    check(f.locked == 2 && o.x == 0 && o.y == 10, "gesto quase vertical trava no eixo y");
    o = sk_axis_filter_delta(&f, (sk_pt){8, 1}, 0.02);
    check(o.x == 0 && o.y == 1, "travado: o x some até o gesto parar");
    o = sk_axis_filter_delta(&f, (sk_pt){8, 1}, 0.50);
    o = sk_axis_filter_delta(&f, (sk_pt){8, 1}, 0.51);
    check(f.locked == 1 && o.y == 0 && o.x == 8, "pausa de 0,3 s destrava; o gesto novo trava no x");
    sk_axis_reset(&f);
    o = sk_axis_filter_delta(&f, (sk_pt){5, 4}, 0);
    check(!f.locked && o.x == 5 && o.y == 4, "diagonal: passa os dois eixos");

    check(near(sk_elastic_for_rebound(10), 5.43, 0.05), "puxão curto: a borda cede ~0,55 do puxão");
    check(sk_elastic_for_rebound(100000) < 400 && sk_elastic_for_rebound(-100000) > -400, "a borda nunca cede mais que 400 pt");
    check(near(sk_rebound_for_elastic(sk_elastic_for_rebound(123)), 123, 1e-6), "rebound é o inverso do elastic");
    check(near(sk_rebound_for_elastic(sk_elastic_for_rebound(-50)), -50, 1e-6), "inverso também para puxão negativo");
    check(near(sk_elastic_for_time(100, 0, 0), 100, 1e-12), "mola: t = 0 na posição inicial");
    double e1 = sk_elastic_for_time(100, 0, 0.1), e2 = sk_elastic_for_time(100, 0, 0.5);
    check(e1 > 0 && e1 < 100 && e2 > 0 && e2 < e1, "mola criticamente amortecida: volta sem passar de zero");
    check(fabs(sk_elastic_for_time(100, 0, 2)) < 0.1, "depois de 2 s a borracha voltou");

    sk_scroller s = {15, 300, 0, 0.5, 0, 18, 2};
    sk_rect k = sk_scroller_knob(&s), t = sk_scroller_track(&s);
    check(near(t.h, 296, 1e-9) && near(k.h, 148, 1e-9) && near(k.y, 2, 1e-9), "botão: metade da trilha no topo");
    s.value = 1;
    k = sk_scroller_knob(&s);
    check(near(k.y + k.h, 298, 1e-9), "valor 1: botão encostado no fim da trilha");
    s.proportion = 0.001;
    k = sk_scroller_knob(&s);
    check(near(k.h, 18, 1e-9), "proporção minúscula: botão no comprimento mínimo");
    s.proportion = 0.5; s.value = 0;
    check(near(sk_scroller_value_at(&s, (sk_pt){7, 150}), 0.5, 1e-9), "clique no meio da trilha: valor 0,5");
    s.horizontal = 1; s.w = 300; s.h = 15;
    k = sk_scroller_knob(&s);
    check(near(k.w, 148, 1e-9) && near(k.h, 11, 1e-9), "horizontal: o comprimento vai no x");

    printf("scroll: %d/%d\n", ok, total);
    return ok == total ? 0 : 1;
}
