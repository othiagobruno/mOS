/* mOS — mais algoritmos de Vision sem aprendizado de máquina (luminância 8 bits, linha 0 em cima), usados por
 * vision_geom.c e vision_req2.c. Código original do mOS (MIT). */
#pragma once
#include <stdint.h>

/* menor círculo que contém n pontos (Welzl, ordem embaralhada fixa); devolve 0 se n > 0 */
int vc_min_circle(const float *xy, int n, double *cx, double *cy, double *r);

/* horizonte: a linha reta mais forte com inclinação até ±30°, por transformada de Hough votada só pelas bordas cujo
 * gradiente concorda com a reta. *angle em radianos, no sentido de Vision (eixo y para cima: positivo = sobe para a
 * direita). Devolve a força relativa do pico (0..1) ou -1 se não há horizonte. */
float vc_horizon(const uint8_t *y, int w, int h, double *angle);

/* homografia que leva os pixels da imagem alvo (tgt) aos da referência (ref), mesma largura e altura, coordenadas em
 * pixels com y para baixo. Translação inicial pela busca em pirâmide (vc_translation) e refinamento de Gauss-Newton
 * (Lucas-Kanade direto, 8 parâmetros) em duas escalas. H em ordem de linhas (H[8] = 1). Devolve 0 se convergiu. */
int vc_homography(const uint8_t *ref, const uint8_t *tgt, int w, int h, double H[9]);

/* fluxo óptico denso de a para b (mesmo tamanho): Lucas-Kanade em pirâmide com janelas por filtro de caixa.
 * uv recebe 2*w*h floats (dx, dy por pixel, em pixels, y para baixo). passes = refinamentos por nível (1..8). */
int vc_optical_flow(const uint8_t *a, const uint8_t *b, int w, int h, int passes, float *uv);

/* reduz uma imagem para no máximo maxdim no lado maior (média de caixa); devolve um buffer novo (free) */
uint8_t *vc_downscale(const uint8_t *y, int w, int h, int maxdim, int *ow, int *oh);
