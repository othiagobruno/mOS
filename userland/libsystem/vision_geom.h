/* mOS libSystem — Vision: construtores que vision_geom.c oferece a vision_req2.c (observações novas). Código original
 * do mOS (MIT). */
#pragma once
#include "foundation.h"

/* VNPoint com x e y (coordenadas normalizadas, origem embaixo à esquerda) */
id cx_vn_point_new(double x, double y);
/* VNHorizonObservation: ângulo em radianos (y para cima), confiança 0..1 */
id cx_vn_horizon_new(double angle, float confidence);
/* VNImageHomographicAlignmentObservation: matriz 3x3 em colunas (matrix_float3x3), coordenadas em pixels, y para cima */
id cx_vn_homography_new(const float cols[9]);
/* VNTrajectoryObservation: pontos (arrays de VNPoint), coeficientes de y = a x² + b x + c, raio médio, uuid da trajetória */
id cx_vn_trajectory_new(id detected, id projected, const float coef[3], double radius, id uuid, float confidence,
                        const void *time_range48);
/* VNInstanceMaskObservation: máscara OneComponent8 (0 = fundo, 1..n = instâncias), dona do CVPixelBuffer */
id cx_vn_instance_mask_new(void *pixel_buffer, int instances);
