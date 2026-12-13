/*
 * mOS libSystem — CoreGraphics: a geometria privada que o CoreGraphics exporta ao lado do CGGeometry.h e do
 * CGAffineTransform.h (comparação com tolerância, transformação inversa, testes de matriz). A geometria pública mora
 * no coregraphics.c; aqui só o que vem por cima dela.
 *
 * Tolerância: "quase igual" é |a - b| <= 1e-5 × max(1, |a|, |b|), relativa para números grandes e absoluta perto do
 * zero (assim 1000.000001 e 1000 batem, e 1e-7 e 0 também).
 */
#include <stdbool.h>
#include "foundation.h"

double fabs(double);
double floor(double);

typedef double CGFloat;
typedef struct { CGFloat x, y; } CGPoint;
typedef struct { CGFloat width, height; } CGSize;
typedef struct { CGPoint origin; CGSize size; } CGRect;
typedef struct { CGFloat a, b, c, d, tx, ty; } CGAffineTransform;

CGAffineTransform CGAffineTransformInvert(CGAffineTransform t);
CGPoint CGPointApplyAffineTransform(CGPoint p, CGAffineTransform t);
CGRect CGRectApplyAffineTransform(CGRect r, CGAffineTransform t);
CGRect CGRectStandardize(CGRect r);
bool CGRectIsNull(CGRect r);
bool CGRectIsInfinite(CGRect r);

#define CG_NEAR_TOL 1e-5

static bool near_tol(CGFloat a, CGFloat b, CGFloat tol) {
    if (a == b) return true;                      /* também os infinitos iguais */
    if (a != a || b != b) return false;           /* NaN não é quase igual a nada */
    CGFloat m = fabs(a) > fabs(b) ? fabs(a) : fabs(b);
    if (m < 1) m = 1;
    return fabs(a - b) <= tol * m;
}

/* número utilizável em geometria: nem NaN nem infinito */
bool CGFloatIsValid(CGFloat f) { return f == f && f - f == 0; }
bool CGFloatNearlyEqualToFloatWithTolerance(CGFloat a, CGFloat b, CGFloat tol) { return near_tol(a, b, tol < 0 ? -tol : tol); }
bool CGFloatNearlyEqualToFloat(CGFloat a, CGFloat b) { return near_tol(a, b, CG_NEAR_TOL); }

bool CGPointNearlyEqualToPointWithTolerance(CGPoint a, CGPoint b, CGFloat tol) {
    return CGFloatNearlyEqualToFloatWithTolerance(a.x, b.x, tol) && CGFloatNearlyEqualToFloatWithTolerance(a.y, b.y, tol);
}
bool CGPointNearlyEqualToPoint(CGPoint a, CGPoint b) { return CGPointNearlyEqualToPointWithTolerance(a, b, CG_NEAR_TOL); }

bool CGSizeNearlyEqualToSizeWithTolerance(CGSize a, CGSize b, CGFloat tol) {
    return CGFloatNearlyEqualToFloatWithTolerance(a.width, b.width, tol) && CGFloatNearlyEqualToFloatWithTolerance(a.height, b.height, tol);
}
bool CGSizeNearlyEqualToSize(CGSize a, CGSize b) { return CGSizeNearlyEqualToSizeWithTolerance(a, b, CG_NEAR_TOL); }

/* retângulos: comparados depois de padronizados, como o CGRectEqualToRect; dois nulos são iguais */
bool CGRectNearlyEqualToRectWithTolerance(CGRect a, CGRect b, CGFloat tol) {
    if (CGRectIsNull(a) || CGRectIsNull(b)) return CGRectIsNull(a) && CGRectIsNull(b);
    a = CGRectStandardize(a);
    b = CGRectStandardize(b);
    return CGPointNearlyEqualToPointWithTolerance(a.origin, b.origin, tol) && CGSizeNearlyEqualToSizeWithTolerance(a.size, b.size, tol);
}
bool CGRectNearlyEqualToRect(CGRect a, CGRect b) { return CGRectNearlyEqualToRectWithTolerance(a, b, CG_NEAR_TOL); }

/* cantos em inteiros (o que o CGRectIntegral devolveria sem mudar nada). O nulo e o infinito não são integrais. */
bool CGRectIsIntegral(CGRect r) {
    if (CGRectIsNull(r) || CGRectIsInfinite(r)) return false;
    r = CGRectStandardize(r);
    return floor(r.origin.x) == r.origin.x && floor(r.origin.y) == r.origin.y &&
           floor(r.size.width) == r.size.width && floor(r.size.height) == r.size.height;
}

/* inversa: matriz singular não tem inversa (o CGAffineTransformInvert devolve a própria matriz); aqui o ponto ou o
 * retângulo volta sem mudança */
CGPoint CGPointApplyInverseAffineTransform(CGPoint p, CGAffineTransform t) {
    if (t.a * t.d - t.b * t.c == 0) return p;
    return CGPointApplyAffineTransform(p, CGAffineTransformInvert(t));
}
CGRect CGRectApplyInverseAffineTransform(CGRect r, CGAffineTransform t) {
    if (t.a * t.d - t.b * t.c == 0) return r;
    return CGRectApplyAffineTransform(r, CGAffineTransformInvert(t));
}

/* retilínea: leva retângulos alinhados aos eixos em retângulos alinhados (escala, translação, giros de 90°, espelho) */
bool CGAffineTransformIsRectilinear(CGAffineTransform t) {
    return (t.b == 0 && t.c == 0) || (t.a == 0 && t.d == 0);
}
bool CGAffineTransformIsSingular(CGAffineTransform t) { return t.a * t.d - t.b * t.c == 0; }
/* o quadrado unitário [0,1]×[0,1] vai para o retângulo */
CGAffineTransform CGAffineTransformMakeWithRect(CGRect r) {
    CGAffineTransform t = {r.size.width, 0, 0, r.size.height, r.origin.x, r.origin.y};
    return t;
}
