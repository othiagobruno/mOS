/* Host (macOS): userland/libsystem/accelerate_linearalgebra.c (LinearAlgebra, la_object_t) com o libobjc do sistema.
 * cc -O1 -DMOS_HOST_TEST -o /tmp/alat tools/accelerate_la_test.c userland/libsystem/accelerate_linearalgebra.c tools/accelerate_la_host_shim.c -lobjc && /tmp/alat
 * → "accelerate_la: N/N ok" */
#include <math.h>
#include <stdio.h>
#include <stdlib.h>

typedef struct la_obj la_obj;
la_obj *la_matrix_from_float_buffer(const float *, unsigned long, unsigned long, unsigned long, unsigned long, unsigned long);
la_obj *la_matrix_from_double_buffer(const double *, unsigned long, unsigned long, unsigned long, unsigned long, unsigned long);
la_obj *la_matrix_from_float_buffer_nocopy(float *, unsigned long, unsigned long, unsigned long, unsigned long, void (*)(void *), unsigned long);
long la_matrix_to_float_buffer(float *, unsigned long, la_obj *);
long la_matrix_to_double_buffer(double *, unsigned long, la_obj *);
la_obj *la_matrix_product(la_obj *, la_obj *);
la_obj *la_transpose(la_obj *);
la_obj *la_sum(la_obj *, la_obj *);
la_obj *la_difference(la_obj *, la_obj *);
la_obj *la_scale_with_float(la_obj *, float);
la_obj *la_identity_matrix(unsigned long, unsigned, unsigned long);
long la_status(la_obj *);
unsigned long la_matrix_rows(la_obj *);
unsigned long la_matrix_cols(la_obj *);
void la_release(la_obj *);

static int ok, tot, freed;
static void chk(int c, const char *m) { tot++; if (c) ok++; else printf("FALHA: %s\n", m); }
static void my_free(void *p) { freed++; free(p); }

int main(void) {
    /* A 2x3 com stride 4 (coluna extra ignorada), B 3x2 */
    float a[8] = {1, 2, 3, 99, 4, 5, 6, 99}, b[6] = {7, 8, 9, 10, 11, 12};
    la_obj *A = la_matrix_from_float_buffer(a, 2, 3, 4, 0, 0);
    la_obj *B = la_matrix_from_float_buffer(b, 3, 2, 2, 0, 0);
    chk(la_status(A) == 0 && la_matrix_rows(A) == 2 && la_matrix_cols(A) == 3, "A 2x3 com stride 4");
    la_obj *P = la_matrix_product(A, B);
    float p[4] = {0};
    chk(la_matrix_to_float_buffer(p, 2, P) == 0, "produto lido");
    chk(p[0] == 58 && p[1] == 64 && p[2] == 139 && p[3] == 154, "A*B = [58 64; 139 154]");
    la_obj *T = la_transpose(A);
    float t[6];
    la_matrix_to_float_buffer(t, 2, T);
    chk(la_matrix_rows(T) == 3 && t[0] == 1 && t[1] == 4 && t[4] == 3 && t[5] == 6, "transposta");
    la_obj *bad = la_matrix_product(A, A);
    chk(la_status(bad) == -1002 && la_matrix_rows(bad) == 0, "dimensão errada vira objeto de erro");
    chk(la_matrix_to_float_buffer(p, 2, bad) == -1002, "leitura de objeto de erro devolve o status");
    la_obj *chain = la_matrix_product(bad, B);
    chk(la_status(chain) == -1002, "erro se propaga");
    double d[4] = {1, 2, 3, 4};
    la_obj *D = la_matrix_from_double_buffer(d, 2, 2, 2, 0, 0);
    la_obj *mix = la_sum(D, P);
    chk(la_status(mix) == -1003, "float com double: LA_PRECISION_MISMATCH_ERROR");
    chk(la_matrix_to_float_buffer(p, 2, D) == -1003, "double lido como float");
    la_obj *I = la_identity_matrix(2, 0x4000, 0);
    la_obj *S = la_difference(D, I);
    double s[4];
    chk(la_matrix_to_double_buffer(s, 2, S) == 0 && s[0] == 0 && s[1] == 2 && s[3] == 3, "D - I");
    la_obj *K = la_scale_with_float(P, 0.5f);
    la_matrix_to_float_buffer(p, 2, K);
    chk(p[0] == 29 && p[3] == 77, "escala float");
    chk(la_status(la_matrix_from_float_buffer(a, 2, 3, 2, 0, 0)) == -1001, "stride < cols é inválido");
    float *own = malloc(4 * sizeof(float));
    for (int i = 0; i < 4; i++) own[i] = (float)i;
    la_obj *N = la_matrix_from_float_buffer_nocopy(own, 2, 2, 2, 0, my_free, 0);
    float n[4];
    la_matrix_to_float_buffer(n, 2, N);
    chk(n[3] == 3, "nocopy lido");
    la_release(N);
    chk(freed == 1, "deallocator do nocopy chamado ao soltar");
    la_release(A); la_release(B); la_release(P); la_release(T); la_release(bad); la_release(chain);
    la_release(D); la_release(mix); la_release(I); la_release(S); la_release(K);
    printf("accelerate_la: %d/%d ok\n", ok, tot);
    return ok == tot ? 0 : 1;
}
