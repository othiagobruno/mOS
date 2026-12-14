/* MapKit: o resto da geometria de MKMapRect (MKGeometry.h) e as constantes públicas que faltavam. Sem Objective-C.
 * O mundo tem 2^28 pontos de lado, como em mapkit_geom.c. Bordas, retângulo nulo (origem infinita) e tamanho
 * negativo seguem o MapKit do macOS, conferido com o framework do Mac. */
typedef struct { double x, y; } MKMapPoint;
typedef struct { double width, height; } MKMapSize;
typedef struct { MKMapPoint origin; MKMapSize size; } MKMapRect;
typedef signed char BOOL;

enum { MK_EDGE_MIN_X = 0, MK_EDGE_MIN_Y = 1, MK_EDGE_MAX_X = 2, MK_EDGE_MAX_Y = 3 };   /* CGRectEdge */

static const double MK_WORLD = 268435456.0;

const MKMapSize MKMapSizeWorld = {268435456.0, 268435456.0};
/* CLLocationDistance: MKMapCamera(lookingAtMapItem:) com a distância padrão; raio máximo do pedido de pontos de interesse */
const double MKMapCameraZoomDefault = -1.0;
const double MKPointsOfInterestRequestMaxRadius = 2000.0;

static MKMapRect mk_rect(double x, double y, double w, double h) {
    MKMapRect r;
    r.origin.x = x; r.origin.y = y; r.size.width = w; r.size.height = h;
    return r;
}

MKMapRect MKMapRectOffset(MKMapRect rect, double dx, double dy) {
    rect.origin.x += dx;
    rect.origin.y += dy;
    return rect;
}

/* como o CGRectDivide, sem padronizar o retângulo: a fatia é limitada a [0, lado] nessa ordem */
void MKMapRectDivide(MKMapRect rect, MKMapRect *slice, MKMapRect *remainder, double amount, unsigned int edge) {
    MKMapRect s = rect, r = rect;
    double side = (edge == MK_EDGE_MIN_X || edge == MK_EDGE_MAX_X) ? rect.size.width : rect.size.height;
    if (amount < 0) amount = 0;
    if (amount > side) amount = side;
    switch (edge) {
    case MK_EDGE_MIN_X:
        s.size.width = amount;
        r.origin.x = rect.origin.x + amount; r.size.width = rect.size.width - amount;
        break;
    case MK_EDGE_MIN_Y:
        s.size.height = amount;
        r.origin.y = rect.origin.y + amount; r.size.height = rect.size.height - amount;
        break;
    case MK_EDGE_MAX_X:
        s.origin.x = rect.origin.x + rect.size.width - amount; s.size.width = amount;
        r.size.width = rect.size.width - amount;
        break;
    default:
        s.origin.y = rect.origin.y + rect.size.height - amount; s.size.height = amount;
        r.size.height = rect.size.height - amount;
        break;
    }
    if (slice) *slice = s;
    if (remainder) *remainder = r;
}

/* bordas inclusivas; retângulo nulo ou de tamanho negativo não contém nada */
BOOL MKMapRectContainsPoint(MKMapRect rect, MKMapPoint point) {
    return point.x >= rect.origin.x && point.x <= rect.origin.x + rect.size.width
        && point.y >= rect.origin.y && point.y <= rect.origin.y + rect.size.height;
}

/* sobreposição estrita: lados que só se tocam não se cruzam; um retângulo vazio dentro do outro cruza */
BOOL MKMapRectIntersectsRect(MKMapRect a, MKMapRect b) {
    return a.origin.x < b.origin.x + b.size.width && b.origin.x < a.origin.x + a.size.width
        && a.origin.y < b.origin.y + b.size.height && b.origin.y < a.origin.y + a.size.height;
}

BOOL MKMapRectSpans180thMeridian(MKMapRect rect) {
    double x0 = rect.origin.x, x1 = rect.origin.x + rect.size.width;
    return (x0 < 0 && x1 > 0) || (x0 < MK_WORLD && x1 > MK_WORLD);
}

/* a parte que passa do meridiano 180, trazida para o outro lado do mundo; nada a trazer = MKMapRectNull */
MKMapRect MKMapRectRemainder(MKMapRect rect) {
    double x0 = rect.origin.x, x1 = rect.origin.x + rect.size.width;
    if (x0 < 0) return mk_rect(x0 + MK_WORLD, rect.origin.y, -x0, rect.size.height);
    if (x1 > MK_WORLD) return mk_rect(0, rect.origin.y, x1 - MK_WORLD, rect.size.height);
    return mk_rect(__builtin_huge_val(), __builtin_huge_val(), 0, 0);
}

/* MKZoomScale = pontos de tela por ponto de mapa. A largura em pontos de tela sobe por degraus do nível de zoom
 * (log2 da escala arredondado para cima a partir de .5) e volta dividida pela escala, em pontos de mapa.
 * Escala zero ou negativa fica no degrau mais largo, como no MapKit. */
double MKRoadWidthAtZoomScale(double zoomScale) {
    static const double lim[] = {
        0.70710678118654752440,          /* 2^-0.5 */
        0.35355339059327376220,          /* 2^-1.5 */
        0.17677669529663688110,
        0.08838834764831844055,
        0.04419417382415922028,
        0.02209708691207961014,
        0.01104854345603980507,
        0.00276213586400995127,          /* 2^-8.5 */
        0.00069053396600248782,          /* 2^-10.5 */
        0.00008631674575031098,          /* 2^-13.5 */
    };
    static const double width[] = {21, 16, 15, 12, 11, 9, 7, 6, 4, 3};
    double k = 2;
    int i;
    if (!(zoomScale > 0)) return 21.0 / zoomScale;
    for (i = 0; i < (int)(sizeof lim / sizeof lim[0]); i++)
        if (zoomScale >= lim[i]) { k = width[i]; break; }
    return k / zoomScale;
}
