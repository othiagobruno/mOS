/* Prévia vetorial de composições Lottie do catálogo, para views sem
 * subviews quando o mecanismo de animação não montou as camadas. */
#import "UIKitMOS.h"
#import <objc/runtime.h>
#include <math.h>
#include <string.h>

@interface NSJSONSerialization : NSObject
+ (id)JSONObjectWithData:(NSData *)data options:(NSUInteger)options error:(NSError **)error;
@end
@interface NSBezierPath (MOSVector)
- (void)setLineCapStyle:(NSInteger)value;
- (void)setLineJoinStyle:(NSInteger)value;
@end
@interface UIView (MOSVector)
- (NSString *)animationName;
@end

static id at(id array, NSUInteger i) {
    return [array isKindOfClass:[NSArray class]] && i < [array count] ? [array objectAtIndex:i] : nil;
}
static double number(id n, double fallback) {
    return [n isKindOfClass:[NSNumber class]] ? [n doubleValue] : fallback;
}
/* Propriedades constantes ou interpoladas entre duas chaves. */
static id sample(id property, double t, id *next, double *fraction) {
    if (![property isKindOfClass:[NSDictionary class]]) return nil;
    id k = property[@"k"];
    if (!number(property[@"a"], 0) || ![k isKindOfClass:[NSArray class]]) return k;
    id current = nil;
    for (NSDictionary *key in k) {
        if (![key isKindOfClass:[NSDictionary class]]) return nil;
        double end = number(key[@"t"], 0);
        if (current && end > t) {
            double start = number(current[@"t"], 0);
            if (next && end > start && start < t && !number(current[@"h"], 0)) {
                *next = key[@"s"] ?: current[@"e"];
                *fraction = (t - start) / (end - start);
            }
            break;
        }
        if (key[@"s"]) current = key;
    }
    return current[@"s"];
}
static double component(id property, double t, int index, double fallback) {
    double f = 0;
    id next = nil, v = sample(property, t, &next, &f);
    double x = number(at(v,index), number(v, fallback));
    return x + f * (number(at(next,index), x) - x);
}

typedef CGAffineTransform Matrix;
static NSPoint mapPoint(Matrix m, double x, double y) {
    return NSMakePoint(m.a*x + m.c*y + m.tx, m.b*x + m.d*y + m.ty);
}
static Matrix compose(Matrix m, id tr, double t) {
    if (!tr) return m;
    double r = component(tr[@"r"],t,0,0) * 0.017453292519943295;
    double sx = component(tr[@"s"],t,0,100)/100, sy = component(tr[@"s"],t,1,100)/100;
    double a = cos(r)*sx, b = sin(r)*sx, c = -sin(r)*sy, d = cos(r)*sy;
    double x = component(tr[@"a"],t,0,0), y = component(tr[@"a"],t,1,0);
    NSPoint p = mapPoint(m, component(tr[@"p"],t,0,0)-a*x-c*y, component(tr[@"p"],t,1,0)-b*x-d*y);
    return (Matrix){m.a*a+m.c*b, m.b*a+m.d*b, m.a*c+m.c*d, m.b*c+m.d*d, p.x, p.y};
}
static NSPoint vertex(Matrix m, id v, id offset) {
    return mapPoint(m, number(at(v,0),0)+number(at(offset,0),0), number(at(v,1),0)+number(at(offset,1),0));
}
static void appendPath(NSBezierPath *path, Matrix m, id shape) {
    if ([shape isKindOfClass:[NSArray class]]) shape = at(shape,0);
    if (![shape isKindOfClass:[NSDictionary class]]) return;
    NSArray *v = shape[@"v"];
    if (![v isKindOfClass:[NSArray class]] || !v.count) return;
    [path moveToPoint:vertex(m, v[0], nil)];
    BOOL closed = number(shape[@"c"],0) != 0;
    for (NSUInteger i = 1; i < v.count + closed; i++) {
        NSUInteger j = i % v.count;
        [path curveToPoint:vertex(m,v[j],nil)
             controlPoint1:vertex(m,v[i-1],at(shape[@"o"],i-1))
             controlPoint2:vertex(m,v[j],at(shape[@"i"],j))];
    }
    if (closed) [path closePath];
}
static void shapes(NSArray *items, Matrix m, double t, double alpha, int depth) {
    if (depth > 24 || ![items isKindOfClass:[NSArray class]]) return;
    for (id item in items) {
        if (![item isKindOfClass:[NSDictionary class]]) return;
        if ([item[@"ty"] isEqual:@"tr"]) {
            m = compose(m,item,t);
            alpha *= component(item[@"o"],t,0,100)/100;
        }
    }
    NSBezierPath *path = nil;
    for (id item in items) if ([item[@"ty"] isEqual:@"sh"] && !number(item[@"hd"],0)) {
        if (!path) path = [NSBezierPath bezierPath];
        appendPath(path,m,sample(item[@"ks"],t,NULL,NULL));
    }
    for (NSUInteger i = items.count; i; i--) {
        id item = items[i-1], kind = item[@"ty"];
        if (number(item[@"hd"],0)) continue;
        if ([kind isEqual:@"gr"]) shapes(item[@"it"],m,t,alpha,depth+1);
        if (!path || (![kind isEqual:@"fl"] && ![kind isEqual:@"st"])) continue;
        id rgb = item[@"c"];
        NSColor *color = [NSColor colorWithRed:component(rgb,t,0,0) green:component(rgb,t,1,0)
            blue:component(rgb,t,2,0) alpha:alpha*component(item[@"o"],t,0,100)/100];
        if ([kind isEqual:@"fl"]) { [color setFill]; [path fill]; }
        else {
            [color setStroke];
            path.lineWidth = component(item[@"w"],t,0,1)*sqrt(m.a*m.a+m.b*m.b);
            [path setLineCapStyle:number(item[@"lc"],1)-1];
            [path setLineJoinStyle:number(item[@"lj"],1)-1];
            [path stroke];
        }
    }
}
static Matrix layerMatrix(NSArray *layers, id layer, Matrix m, double t, int depth) {
    if (layer[@"parent"] && depth < 24)
        for (id parent in layers) if ([parent[@"ind"] isEqual:layer[@"parent"]]) {
            m = layerMatrix(layers,parent,m,t,depth+1);
            break;
        }
    return compose(m,layer[@"ks"],t);
}
static void composition(NSArray *layers, NSArray *assets, Matrix m, double t, int depth) {
    if (depth > 8 || ![layers isKindOfClass:[NSArray class]]) return;
    for (id layer in layers) if (![layer isKindOfClass:[NSDictionary class]]) return;
    for (NSUInteger i = layers.count; i; i--) {
        id layer = layers[i-1];
        if (t < number(layer[@"ip"],0) || t >= number(layer[@"op"],__DBL_MAX__) ||
            number(layer[@"hd"],0) || number(layer[@"td"],0)) continue;
        Matrix tr = layerMatrix(layers,layer,m,t,0);
        if (layer[@"refId"]) {
            for (id asset in assets) if ([asset[@"id"] isEqual:layer[@"refId"]]) {
                composition(asset[@"layers"],assets,tr,t-number(layer[@"st"],0),depth+1);
                break;
            }
        } else shapes(layer[@"shapes"],tr,t,component(layer[@"ks"][@"o"],t,0,100)/100,0);
    }
}

/* O carregamento por dados não define animationName. Nesse caso só
 * associamos um recurso sem ambiguidade no ciclo de desenho atual. */
static NSDictionary *pending;
static NSString *pendingName;
static BOOL ambiguous;
static char posterKey;
void mos_vector_asset(NSString *name, NSString *type, NSData *data) {
    if (![type isEqual:@"public.json"] || ![NSThread isMainThread] || data.length > 4000000) return;
    if ([pendingName isEqual:name]) return;
    id doc = [NSJSONSerialization JSONObjectWithData:data options:0 error:NULL];
    if (![doc isKindOfClass:[NSDictionary class]] || ![doc[@"layers"] isKindOfClass:[NSArray class]] ||
        ![doc[@"assets"] isKindOfClass:[NSArray class]] || number(doc[@"fr"],0) <= 0 ||
        number(doc[@"w"],0) <= 0 || number(doc[@"h"],0) <= 0) return;
    if (pending) { ambiguous = YES; return; }
    pending = [doc retain];
    pendingName = [name copy];
}
void mos_vector_end_frame(void) {
    [pending release]; pending = nil;
    [pendingName release]; pendingName = nil;
    ambiguous = NO;
}
void mos_vector_preview(UIView *view, CGSize size) {
    if (size.width <= 0 || size.height <= 0 || ![view respondsToSelector:@selector(animationName)]) return;
    if (!strstr(class_getName(object_getClass(view)), "LottieAnimationView")) return;
    NSDictionary *doc = objc_getAssociatedObject(view, &posterKey);
    if (!doc && pending && !ambiguous) {
        NSString *name = [view animationName];
        if (name.length && ![name isEqual:pendingName]) return;
        doc = pending;
        objc_setAssociatedObject(view, &posterKey, doc, OBJC_ASSOCIATION_RETAIN);
        mos_vector_end_frame();
    }
    if (!doc) return;
    double w = number(doc[@"w"],0), h = number(doc[@"h"],0);
    double scale = __builtin_fmin(size.width/w,size.height/h);
    Matrix m = {scale,0,0,scale,(size.width-w*scale)/2,(size.height-h*scale)/2};
    double start = number(doc[@"ip"],0), end = number(doc[@"op"],start);
    composition(doc[@"layers"],doc[@"assets"],m,(start+end)/2,0);
}
