// mOS — overlay Swift do CoreGraphics (onda 8 da cobertura do SDK): o que o .swiftinterface do SDK declara e o
// libswiftCoreGraphics da Apple exporta, e o overlay do mOS ainda não tinha:
//  - as funções C antigas que o Swift renomeou para métodos (CGContextMoveToPoint, CGPathAddArc...). No SDK elas são
//    @available(*, unavailable), mas o símbolo existe e binários antigos o importam; aqui elas fazem o que o método faz
//    (mesma função C do libSystem por baixo). Ficam disponíveis no mOS porque o próprio overlay (CGRect.divided,
//    CGAffineTransform ==) chama os nomes C, que o cabeçalho do mOS declara sem API notes;
//  - kCGColorWhite/Black/Clear, CGFLOAT_MIN/MAX, CGFloat.min/max, % e %= de CGFloat;
//  - a matemática de CGFloat (acosh, cbrt, erf, tgamma, j0... sobre a libm do libSystem);
//  - CG*NearlyEqualTo* (@usableFromInline; o C do libSystem tem a mesma tolerância relativa de 1e-5, cg_geometry.c);
//  - CGColorCopyPropertyList / CGColorCreateWithPropertyList (@_cdecl, como no SDK), no formato do macOS:
//    { kCGColorSpace: <CGColorSpaceCopyPropertyList>, kCGColorComponents: [..], kCGColorContentHeadroom: n };
//  - o enum CGContentToneMappingInfo (macOS 26) e as opções de cada método de mapeamento de tons.
// Funções C com CGRect por valor não vão por @_silgen_name (no x86_64 o C passa CGRect pela pilha e a convenção Swift
// em registradores): usam a declaração do cabeçalho ou são feitas aqui em Swift.

import Darwin

// MARK: - funções C do libSystem que o cabeçalho do mOS não declara (só ponteiros e escalares)

@_silgen_name("CGColorEqualToColor")
internal func _o8CGColorEqualToColor(_ a: CGColor?, _ b: CGColor?) -> Bool
@_silgen_name("CGColorSpaceGetColorTableCount")
internal func _o8CGColorSpaceGetColorTableCount(_ s: CGColorSpace) -> Int
@_silgen_name("CGColorSpaceGetColorTable")
internal func _o8CGColorSpaceGetColorTable(_ s: CGColorSpace, _ t: UnsafeMutablePointer<UInt8>)
@_silgen_name("CGPathEqualToPath")
internal func _o8CGPathEqualToPath(_ a: CGPath?, _ b: CGPath?) -> Bool
@_silgen_name("CGGetLastMouseDelta")
internal func _o8CGGetLastMouseDelta(_ dx: UnsafeMutablePointer<Int32>?, _ dy: UnsafeMutablePointer<Int32>?)
@_silgen_name("CGColorSpaceCopyPropertyList")
internal func _o8CGColorSpaceCopyPropertyList(_ s: CGColorSpace) -> Unmanaged<AnyObject>?
@_silgen_name("CGColorSpaceCreateWithPropertyList")
internal func _o8CGColorSpaceCreateWithPropertyList(_ p: AnyObject) -> Unmanaged<CGColorSpace>?
@_silgen_name("CGColorGetContentHeadroom")
internal func _o8CGColorGetContentHeadroom(_ c: CGColor) -> Float
@_silgen_name("CGColorCreateWithContentHeadroom")
internal func _o8CGColorCreateWithContentHeadroom(_ h: Float, _ s: CGColorSpace?, _ comps: UnsafePointer<CGFloat>?)
    -> Unmanaged<CGColor>?

// MARK: - funções C antigas com símbolo Swift no libswiftCoreGraphics

public func CGAffineTransformEqualToTransform(_ t1: CGAffineTransform, _ t2: CGAffineTransform) -> Bool {
    t1.a == t2.a && t1.b == t2.b && t1.c == t2.c && t1.d == t2.d && t1.tx == t2.tx && t1.ty == t2.ty
}

public func CGColorGetConstantColor(_ colorName: CFString?) -> CGColor? {
    guard let colorName else { return nil }
    return _mosCGColorGetConstantColor(colorName)?.takeUnretainedValue()
}

public func CGColorEqualToColor(_ color1: CGColor?, _ color2: CGColor?) -> Bool {
    _o8CGColorEqualToColor(color1, color2)
}

/// No SDK o retorno não é opcional: uma cor nula não tem componentes e o C devolveria NULL (aqui, como lá, isso para).
public func CGColorGetComponents(_ color: CGColor?) -> UnsafePointer<CGFloat> {
    let p: UnsafePointer<CGFloat>? = CoreGraphics.CGColorGetComponents(color)
    return p!
}

public func CGColorSpaceGetColorTableCount(_ space: CGColorSpace?) -> Int {
    guard let space else { return 0 }
    return _o8CGColorSpaceGetColorTableCount(space)
}

public func CGColorSpaceGetColorTable(_ space: CGColorSpace?, _ table: UnsafeMutablePointer<UInt8>) {
    guard let space else { return }
    _o8CGColorSpaceGetColorTable(space, table)
}

public func CGContextSetLineDash(_ c: CGContext?, _ phase: CGFloat, _ lengths: UnsafePointer<CGFloat>, _ count: Int) {
    guard let c else { return }
    _o5CGContextSetLineDash(c, phase, lengths, count)
}

public func CGContextMoveToPoint(_ c: CGContext?, _ x: CGFloat, _ y: CGFloat) {
    guard let c else { return }
    _mosCGContextMoveToPoint(c, x, y)
}

public func CGContextAddLineToPoint(_ c: CGContext?, _ x: CGFloat, _ y: CGFloat) {
    guard let c else { return }
    _mosCGContextAddLineToPoint(c, x, y)
}

public func CGContextAddCurveToPoint(_ c: CGContext?, _ cp1x: CGFloat, _ cp1y: CGFloat, _ cp2x: CGFloat,
                                     _ cp2y: CGFloat, _ x: CGFloat, _ y: CGFloat) {
    guard let c else { return }
    _o5CGContextAddCurveToPoint(c, cp1x, cp1y, cp2x, cp2y, x, y)
}

public func CGContextAddQuadCurveToPoint(_ c: CGContext?, _ cpx: CGFloat, _ cpy: CGFloat, _ x: CGFloat, _ y: CGFloat) {
    guard let c else { return }
    _mosCGContextAddQuadCurveToPoint(c, cpx, cpy, x, y)
}

public func CGContextAddRects(_ c: CGContext?, _ rects: UnsafePointer<CGRect>, _ count: Int) {
    guard let c else { return }
    _o5CGContextAddRects(c, rects, count)
}

public func CGContextAddLines(_ c: CGContext?, _ points: UnsafePointer<CGPoint>, _ count: Int) {
    guard let c else { return }
    _o5CGContextAddLines(c, points, count)
}

public func CGContextAddArc(_ c: CGContext?, _ x: CGFloat, _ y: CGFloat, _ radius: CGFloat, _ startAngle: CGFloat,
                            _ endAngle: CGFloat, _ clockwise: Int32) {
    guard let c else { return }
    _o5CGContextAddArc(c, x, y, radius, startAngle, endAngle, clockwise)
}

public func CGContextAddArcToPoint(_ c: CGContext?, _ x1: CGFloat, _ y1: CGFloat, _ x2: CGFloat, _ y2: CGFloat,
                                   _ radius: CGFloat) {
    guard let c else { return }
    _o5CGContextAddArcToPoint(c, x1, y1, x2, y2, radius)
}

public func CGContextFillRects(_ c: CGContext?, _ rects: UnsafePointer<CGRect>, _ count: Int) {
    guard let c else { return }
    _o5CGContextFillRects(c, rects, count)
}

public func CGContextStrokeLineSegments(_ c: CGContext?, _ points: UnsafePointer<CGPoint>, _ count: Int) {
    guard let c else { return }
    _mosCGContextStrokeLineSegments(c, points, count)
}

public func CGContextClipToRects(_ c: CGContext?, _ rects: UnsafePointer<CGRect>, _ count: Int) {
    guard let c else { return }
    _mosCGContextClipToRects(c, rects, count)
}

public func CGContextDrawImage(_ c: CGContext?, _ rect: CGRect, _ image: CGImage?) {
    __CGContextDrawImage(c, rect, image)
}

public func CGContextDrawTiledImage(_ c: CGContext?, _ rect: CGRect, _ image: CGImage?) {
    __CGContextDrawTiledImage(c, rect, image)
}

public func CGContextGetTextPosition(_ c: CGContext?) -> CGPoint {
    guard let c else { return .init(x: 0, y: 0) }
    return _mosCGContextGetTextPosition(c)
}

public func CGContextSetTextPosition(_ c: CGContext?, _ x: CGFloat, _ y: CGFloat) {
    guard let c else { return }
    _mosCGContextSetTextPosition(c, x, y)
}

public func CGContextShowGlyphsAtPositions(_ c: CGContext?, _ glyphs: UnsafePointer<CGGlyph>,
                                           _ Lpositions: UnsafePointer<CGPoint>, _ count: Int) {
    guard let c else { return }
    _mosCGContextShowGlyphsAtPositions(c, glyphs, Lpositions, count)
}

public func CGContextFillPath(_ c: CGContext?) { __CGContextFillPath(c) }
public func CGContextEOFillPath(_ c: CGContext?) { __CGContextEOFillPath(c) }

public func CGContextClip(_ c: CGContext?) {
    guard let c else { return }
    _o5CGContextClip(c)
}

public func CGContextEOClip(_ c: CGContext?) {
    guard let c else { return }
    _o5CGContextEOClip(c)
}

public func CGContextDrawLayerInRect(_ context: CGContext?, _ rect: CGRect, _ layer: CGLayer?) {
    guard let context, let layer else { return }
    context.draw(layer, in: rect)
}

public func CGContextDrawLayerAtPoint(_ context: CGContext?, _ point: CGPoint, _ layer: CGLayer?) {
    guard let context, let layer else { return }
    _o5CGContextDrawLayerAtPoint(context, point, layer)
}

public func CGGetLastMouseDelta(_ deltaX: UnsafeMutablePointer<Int32>?, _ deltaY: UnsafeMutablePointer<Int32>?) {
    _o8CGGetLastMouseDelta(deltaX, deltaY)
}

/// O CGGetLastMouseDelta() do SDK: o deslocamento do último evento de mouse, em pontos da tela.
public func CGGetLastMouseDelta() -> (x: Int32, y: Int32) {
    var dx: Int32 = 0
    var dy: Int32 = 0
    _o8CGGetLastMouseDelta(&dx, &dy)
    return (dx, dy)
}

/// Como o CGRectDivide do CoreGraphics: o retângulo é padronizado, a distância fica entre 0 e a largura (ou altura) e
/// a fatia sai do lado de `edge`; um retângulo nulo dá duas fatias nulas.
public func CGRectDivide(_ rect: CGRect, _ slice: UnsafeMutablePointer<CGRect>,
                         _ remainder: UnsafeMutablePointer<CGRect>, _ amount: CGFloat, _ edge: CGRectEdge) {
    if rect.origin.x == .infinity || rect.origin.y == .infinity {    // CGRectNull
        slice.pointee = rect
        remainder.pointee = rect
        return
    }
    var r = rect
    if r.size.width < 0 { r.origin.x += r.size.width; r.size.width = -r.size.width }
    if r.size.height < 0 { r.origin.y += r.size.height; r.size.height = -r.size.height }
    let horizontal = edge == .minXEdge || edge == .maxXEdge
    let total = horizontal ? r.size.width : r.size.height
    let d = Swift.max(0, Swift.min(amount, total))
    var s = r
    var m = r
    switch edge {
    case .minXEdge:
        s.size.width = d
        m.origin.x += d; m.size.width = total - d
    case .maxXEdge:
        s.origin.x += total - d; s.size.width = d
        m.size.width = total - d
    case .minYEdge:
        s.size.height = d
        m.origin.y += d; m.size.height = total - d
    default:
        s.origin.y += total - d; s.size.height = d
        m.size.height = total - d
    }
    slice.pointee = s
    remainder.pointee = m
}

public func CGPointMakeWithDictionaryRepresentation(_ dict: CFDictionary?,
                                                    _ point: UnsafeMutablePointer<CGPoint>) -> Bool {
    CoreGraphics.CGPointMakeWithDictionaryRepresentation(dict, Optional(point))
}

public func CGSizeMakeWithDictionaryRepresentation(_ dict: CFDictionary?, _ size: UnsafeMutablePointer<CGSize>) -> Bool {
    CoreGraphics.CGSizeMakeWithDictionaryRepresentation(dict, Optional(size))
}

public func CGRectMakeWithDictionaryRepresentation(_ dict: CFDictionary?, _ rect: UnsafeMutablePointer<CGRect>) -> Bool {
    CoreGraphics.CGRectMakeWithDictionaryRepresentation(dict, Optional(rect))
}

public func CGImageCreateWithMaskingColors(_ image: CGImage?, _ components: UnsafePointer<CGFloat>) -> CGImage? {
    guard let image else { return nil }
    return _o5CGImageCreateWithMaskingColors(image, components)?.takeRetainedValue()
}

public func CGPathCreateCopyByDashingPath(_ path: CGPath?, _ transform: UnsafePointer<CGAffineTransform>,
                                          _ phase: CGFloat, _ lengths: UnsafePointer<CGFloat>, _ count: Int) -> CGPath? {
    guard let path else { return nil }
    return _o5CGPathCreateCopyByDashingPath(path, transform, phase, lengths, count)?.takeRetainedValue()
}

public func CGPathCreateCopyByStrokingPath(_ path: CGPath?, _ transform: UnsafePointer<CGAffineTransform>,
                                           _ lineWidth: CGFloat, _ lineCap: CGLineCap, _ lineJoin: CGLineJoin,
                                           _ miterLimit: CGFloat) -> CGPath? {
    CoreGraphics.CGPathCreateCopyByStrokingPath(path, Optional(transform), lineWidth, lineCap, lineJoin, miterLimit)?
        .takeRetainedValue()
}

public func CGPathEqualToPath(_ path1: CGPath?, _ path2: CGPath?) -> Bool { _o8CGPathEqualToPath(path1, path2) }

public func CGPathMoveToPoint(_ path: CGMutablePath?, _ m: UnsafePointer<CGAffineTransform>, _ x: CGFloat, _ y: CGFloat) {
    CoreGraphics.CGPathMoveToPoint(path, Optional(m), x, y)
}

public func CGPathAddLineToPoint(_ path: CGMutablePath?, _ m: UnsafePointer<CGAffineTransform>, _ x: CGFloat,
                                 _ y: CGFloat) {
    CoreGraphics.CGPathAddLineToPoint(path, Optional(m), x, y)
}

public func CGPathAddCurveToPoint(_ path: CGMutablePath?, _ m: UnsafePointer<CGAffineTransform>, _ cp1x: CGFloat,
                                  _ cp1y: CGFloat, _ cp2x: CGFloat, _ cp2y: CGFloat, _ x: CGFloat, _ y: CGFloat) {
    CoreGraphics.CGPathAddCurveToPoint(path, Optional(m), cp1x, cp1y, cp2x, cp2y, x, y)
}

public func CGPathAddQuadCurveToPoint(_ path: CGMutablePath?, _ m: UnsafePointer<CGAffineTransform>, _ cpx: CGFloat,
                                      _ cpy: CGFloat, _ x: CGFloat, _ y: CGFloat) {
    CoreGraphics.CGPathAddQuadCurveToPoint(path, Optional(m), cpx, cpy, x, y)
}

public func CGPathAddRect(_ path: CGMutablePath?, _ m: UnsafePointer<CGAffineTransform>, _ rect: CGRect) {
    CoreGraphics.CGPathAddRect(path, Optional(m), rect)
}

public func CGPathAddRects(_ path: CGMutablePath?, _ m: UnsafePointer<CGAffineTransform>,
                           _ rects: UnsafePointer<CGRect>, _ count: Int) {
    CoreGraphics.CGPathAddRects(path, Optional(m), Optional(rects), count)
}

public func CGPathAddLines(_ path: CGMutablePath?, _ m: UnsafePointer<CGAffineTransform>,
                           _ points: UnsafePointer<CGPoint>, _ count: Int) {
    CoreGraphics.CGPathAddLines(path, Optional(m), Optional(points), count)
}

public func CGPathAddEllipseInRect(_ path: CGMutablePath?, _ m: UnsafePointer<CGAffineTransform>, _ rect: CGRect) {
    CoreGraphics.CGPathAddEllipseInRect(path, Optional(m), rect)
}

public func CGPathAddRelativeArc(_ path: CGMutablePath?, _ matrix: UnsafePointer<CGAffineTransform>, _ x: CGFloat,
                                 _ y: CGFloat, _ radius: CGFloat, _ startAngle: CGFloat, _ delta: CGFloat) {
    CoreGraphics.CGPathAddRelativeArc(path, Optional(matrix), x, y, radius, startAngle, delta)
}

public func CGPathAddArc(_ path: CGMutablePath?, _ m: UnsafePointer<CGAffineTransform>, _ x: CGFloat, _ y: CGFloat,
                         _ radius: CGFloat, _ startAngle: CGFloat, _ endAngle: CGFloat, _ clockwise: Bool) {
    CoreGraphics.CGPathAddArc(path, Optional(m), x, y, radius, startAngle, endAngle, clockwise)
}

public func CGPathAddArcToPoint(_ path: CGMutablePath?, _ m: UnsafePointer<CGAffineTransform>, _ x1: CGFloat,
                                _ y1: CGFloat, _ x2: CGFloat, _ y2: CGFloat, _ radius: CGFloat) {
    CoreGraphics.CGPathAddArcToPoint(path, Optional(m), x1, y1, x2, y2, radius)
}

public func CGPathAddPath(_ path1: CGMutablePath?, _ m: UnsafePointer<CGAffineTransform>, _ path2: CGPath?) {
    CoreGraphics.CGPathAddPath(path1, Optional(m), path2)
}

// MARK: - nomes das cores constantes e limites de CGFloat

public var kCGColorWhite: CFString { _mosKCGColorWhite }
public var kCGColorBlack: CFString { _mosKCGColorBlack }
public var kCGColorClear: CFString { _mosKCGColorClear }

extension CGFloat {
    /// O CGFLOAT_MIN do C (o menor normal positivo), como no SDK
    public static var min: CGFloat { leastNormalMagnitude }
    public static var max: CGFloat { greatestFiniteMagnitude }
}

public var CGFLOAT_MIN: CGFloat { CGFloat.leastNormalMagnitude }
public var CGFLOAT_MAX: CGFloat { CGFloat.greatestFiniteMagnitude }

/// No SDK % e %= de CGFloat estão indisponíveis ("use truncatingRemainder"); o símbolo faz o truncatingRemainder.
public func % (lhs: CGFloat, rhs: CGFloat) -> CGFloat { lhs.truncatingRemainder(dividingBy: rhs) }
public func %= (lhs: inout CGFloat, rhs: CGFloat) { lhs.formTruncatingRemainder(dividingBy: rhs) }

// MARK: - matemática de CGFloat (sobre a libm do libSystem)

@_transparent public func acosh(_ x: CGFloat) -> CGFloat { CGFloat(Darwin.acosh(x.native)) }
@_transparent public func asinh(_ x: CGFloat) -> CGFloat { CGFloat(Darwin.asinh(x.native)) }
@_transparent public func atanh(_ x: CGFloat) -> CGFloat { CGFloat(Darwin.atanh(x.native)) }
@_transparent public func cosh(_ x: CGFloat) -> CGFloat { CGFloat(Darwin.cosh(x.native)) }
@_transparent public func sinh(_ x: CGFloat) -> CGFloat { CGFloat(Darwin.sinh(x.native)) }
@_transparent public func tanh(_ x: CGFloat) -> CGFloat { CGFloat(Darwin.tanh(x.native)) }
@_transparent public func exp2(_ x: CGFloat) -> CGFloat { CGFloat(Darwin.exp2(x.native)) }
@_transparent public func expm1(_ x: CGFloat) -> CGFloat { CGFloat(Darwin.expm1(x.native)) }
@_transparent public func log10(_ x: CGFloat) -> CGFloat { CGFloat(Darwin.log10(x.native)) }
@_transparent public func log1p(_ x: CGFloat) -> CGFloat { CGFloat(Darwin.log1p(x.native)) }
@_transparent public func logb(_ x: CGFloat) -> CGFloat { CGFloat(Darwin.logb(x.native)) }
@_transparent public func cbrt(_ x: CGFloat) -> CGFloat { CGFloat(Darwin.cbrt(x.native)) }
@_transparent public func erf(_ x: CGFloat) -> CGFloat { CGFloat(Darwin.erf(x.native)) }
@_transparent public func erfc(_ x: CGFloat) -> CGFloat { CGFloat(Darwin.erfc(x.native)) }
@_transparent public func tgamma(_ x: CGFloat) -> CGFloat { CGFloat(Darwin.tgamma(x.native)) }
@_transparent public func nearbyint(_ x: CGFloat) -> CGFloat { CGFloat(Darwin.nearbyint(x.native)) }
@_transparent public func rint(_ x: CGFloat) -> CGFloat { CGFloat(Darwin.rint(x.native)) }
@_transparent public func nextafter(_ lhs: CGFloat, _ rhs: CGFloat) -> CGFloat {
    CGFloat(Darwin.nextafter(lhs.native, rhs.native))
}
@_transparent public func fdim(_ lhs: CGFloat, _ rhs: CGFloat) -> CGFloat { CGFloat(Darwin.fdim(lhs.native, rhs.native)) }
@_transparent public func fmax(_ lhs: CGFloat, _ rhs: CGFloat) -> CGFloat { CGFloat(Darwin.fmax(lhs.native, rhs.native)) }
@_transparent public func fmin(_ lhs: CGFloat, _ rhs: CGFloat) -> CGFloat { CGFloat(Darwin.fmin(lhs.native, rhs.native)) }

/// No SDK: indisponível ("use floatingPointClass"); devolve o FP_* do <math.h> do macOS
public func fpclassify(_ x: CGFloat) -> Int {
    switch x.floatingPointClass {
    case .signalingNaN, .quietNaN: return 1                          // FP_NAN
    case .negativeInfinity, .positiveInfinity: return 2              // FP_INFINITE
    case .negativeZero, .positiveZero: return 3                      // FP_ZERO
    case .negativeNormal, .positiveNormal: return 4                  // FP_NORMAL
    case .negativeSubnormal, .positiveSubnormal: return 5            // FP_SUBNORMAL
    }
}
public func isnormal(_ value: CGFloat) -> Bool { value.isNormal }
public func isfinite(_ value: CGFloat) -> Bool { value.isFinite }
public func isinf(_ value: CGFloat) -> Bool { value.isInfinite }
public func isnan(_ value: CGFloat) -> Bool { value.isNaN }
public func signbit(_ value: CGFloat) -> Int { value.sign == .minus ? 1 : 0 }

@_transparent public func ldexp(_ x: CGFloat, _ n: Int) -> CGFloat { CGFloat(Darwin.scalbn(x.native, Int32(clamping: n))) }
@_transparent public func ilogb(_ x: CGFloat) -> Int { Int(x.exponent) }
@_transparent public func lgamma(_ x: CGFloat) -> (CGFloat, Int) {
    var sinal: Int32 = 0
    let v = Darwin.lgamma_r(x.native, &sinal)
    return (CGFloat(v), Int(sinal))
}
@_transparent public func remquo(_ x: CGFloat, _ y: CGFloat) -> (CGFloat, Int) {
    var quo: Int32 = 0
    let r = Darwin.remquo(x.native, y.native, &quo)
    return (CGFloat(r), Int(quo))
}
@_transparent public func nan(_ tag: String) -> CGFloat { CGFloat(Darwin.nan(tag)) }
@_transparent public func j0(_ x: CGFloat) -> CGFloat { CGFloat(Darwin.j0(Double(x.native))) }
@_transparent public func j1(_ x: CGFloat) -> CGFloat { CGFloat(Darwin.j1(Double(x.native))) }
@_transparent public func jn(_ n: Int, _ x: CGFloat) -> CGFloat { CGFloat(Darwin.jn(Int32(clamping: n), Double(x.native))) }
@_transparent public func y0(_ x: CGFloat) -> CGFloat { CGFloat(Darwin.y0(Double(x.native))) }
@_transparent public func y1(_ x: CGFloat) -> CGFloat { CGFloat(Darwin.y1(Double(x.native))) }
@_transparent public func yn(_ n: Int, _ x: CGFloat) -> CGFloat { CGFloat(Darwin.yn(Int32(clamping: n), Double(x.native))) }

// MARK: - quase igual (tolerância relativa: |a-b| <= tol * max(|a|, |b|, 1); NaN nunca; padrão 1e-5)

internal let _o8TolPadrao: CGFloat = 1e-5

@inline(__always) internal func _o8Perto(_ a: CGFloat, _ b: CGFloat, _ tol: CGFloat) -> Bool {
    if a == b { return true }
    if a.isNaN || b.isNaN { return false }
    let m = Swift.max(Swift.max(Swift.abs(a), Swift.abs(b)), 1)
    return Swift.abs(a - b) <= Swift.abs(tol) * m
}

@usableFromInline
internal func CGFloatNearlyEqualToFloat(_ lhs: CGFloat, _ rhs: CGFloat) -> Bool { _o8Perto(lhs, rhs, _o8TolPadrao) }
@usableFromInline
internal func CGFloatNearlyEqualToFloatWithTolerance(_ lhs: CGFloat, _ rhs: CGFloat, _ tolerance: CGFloat) -> Bool {
    _o8Perto(lhs, rhs, tolerance)
}
@usableFromInline
internal func CGPointNearlyEqualToPoint(_ lhs: CGPoint, _ rhs: CGPoint) -> Bool {
    CGPointNearlyEqualToPointWithTolerance(lhs, rhs, _o8TolPadrao)
}
@usableFromInline
internal func CGPointNearlyEqualToPointWithTolerance(_ lhs: CGPoint, _ rhs: CGPoint, _ tolerance: CGFloat) -> Bool {
    _o8Perto(lhs.x, rhs.x, tolerance) && _o8Perto(lhs.y, rhs.y, tolerance)
}
@usableFromInline
internal func CGSizeNearlyEqualToSize(_ lhs: CGSize, _ rhs: CGSize) -> Bool {
    CGSizeNearlyEqualToSizeWithTolerance(lhs, rhs, _o8TolPadrao)
}
@usableFromInline
internal func CGSizeNearlyEqualToSizeWithTolerance(_ lhs: CGSize, _ rhs: CGSize, _ tolerance: CGFloat) -> Bool {
    _o8Perto(lhs.width, rhs.width, tolerance) && _o8Perto(lhs.height, rhs.height, tolerance)
}
/// Retângulos padronizados antes (como o CGRectEqualToRect); dois nulos são quase iguais, um nulo e outro não, não.
@usableFromInline
internal func CGRectNearlyEqualToRect(_ lhs: CGRect, _ rhs: CGRect) -> Bool {
    CGRectNearlyEqualToRectWithTolerance(lhs, rhs, _o8TolPadrao)
}
@usableFromInline
internal func CGRectNearlyEqualToRectWithTolerance(_ lhs: CGRect, _ rhs: CGRect, _ tolerance: CGFloat) -> Bool {
    let nuloA = lhs.origin.x == .infinity || lhs.origin.y == .infinity
    let nuloB = rhs.origin.x == .infinity || rhs.origin.y == .infinity
    if nuloA || nuloB { return nuloA && nuloB }
    func padrao(_ r: CGRect) -> CGRect {
        var r = r
        if r.size.width < 0 { r.origin.x += r.size.width; r.size.width = -r.size.width }
        if r.size.height < 0 { r.origin.y += r.size.height; r.size.height = -r.size.height }
        return r
    }
    let a = padrao(lhs)
    let b = padrao(rhs)
    return CGPointNearlyEqualToPointWithTolerance(a.origin, b.origin, tolerance)
        && CGSizeNearlyEqualToSizeWithTolerance(a.size, b.size, tolerance)
}
/// O libSystem não tem a versão C de CGVector: como no SDK, ela sai daqui (@_cdecl)
@_cdecl("CGVectorNearlyEqualToVector")
@usableFromInline
internal func CGVectorNearlyEqualToVector(_ lhs: CGVector, _ rhs: CGVector) -> Bool {
    CGVectorNearlyEqualToVectorWithTolerance(lhs, rhs, _o8TolPadrao)
}
@_cdecl("CGVectorNearlyEqualToVectorWithTolerance")
@usableFromInline
internal func CGVectorNearlyEqualToVectorWithTolerance(_ lhs: CGVector, _ rhs: CGVector, _ tolerance: CGFloat) -> Bool {
    _o8Perto(lhs.dx, rhs.dx, tolerance) && _o8Perto(lhs.dy, rhs.dy, tolerance)
}

/// O intervalo "finito" que o overlay usa para limitar CGFloat: metade do maior finito para cada lado (o valor do macOS)
@usableFromInline
internal var finity: Range<CGFloat> {
    (-CGFloat.greatestFiniteMagnitude / 2) ..< (CGFloat.greatestFiniteMagnitude / 2)
}

// MARK: - CGColor <-> lista de propriedades (macOS 27)
// O overlay do CoreGraphics é compilado antes do Foundation: o dicionário é montado com o CoreFoundation.

@inline(__always) internal func _o8Chave(_ s: StaticString) -> CFString {
    CFStringCreateWithCString(nil, UnsafeRawPointer(s.utf8Start).assumingMemoryBound(to: CChar.self),
                              CFStringBuiltInEncodings.UTF8.rawValue)
}

@usableFromInline
@_cdecl("CGColorCreateWithPropertyList")
internal func CGColorCreateWithPropertyList(plist: CFPropertyList?) -> Unmanaged<CGColor>? {
    guard let plist, CFGetTypeID(plist) == CFDictionaryGetTypeID() else { return nil }
    let d = unsafeBitCast(plist, to: CFDictionary.self)
    func valor(_ k: StaticString) -> AnyObject? {
        let chave = _o8Chave(k)
        guard let v = CFDictionaryGetValue(d, Unmanaged.passUnretained(chave).toOpaque()) else { return nil }
        return Unmanaged<AnyObject>.fromOpaque(v).takeUnretainedValue()
    }
    guard let espacoPL = valor("kCGColorSpace"),
          let lista = valor("kCGColorComponents"), CFGetTypeID(lista) == CFArrayGetTypeID(),
          let espaco = _o8CGColorSpaceCreateWithPropertyList(espacoPL)?.takeRetainedValue() else { return nil }
    let arr = unsafeBitCast(lista, to: CFArray.self)
    let n = CFArrayGetCount(arr)
    guard n == espaco.numberOfComponents + 1 else { return nil }
    var comps = [CGFloat](repeating: 0, count: n)
    for i in 0 ..< n {
        guard let p = CFArrayGetValueAtIndex(arr, i) else { return nil }
        let num = Unmanaged<AnyObject>.fromOpaque(p).takeUnretainedValue()
        guard CFGetTypeID(num) == CFNumberGetTypeID() else { return nil }
        var v = 0.0
        _ = CFNumberGetValue(unsafeBitCast(num, to: CFNumber.self), .doubleType, &v)
        comps[i] = CGFloat(v)
    }
    var headroom: Float = 1
    if let h = valor("kCGColorContentHeadroom"), CFGetTypeID(h) == CFNumberGetTypeID() {
        _ = CFNumberGetValue(unsafeBitCast(h, to: CFNumber.self), .floatType, &headroom)
    }
    return comps.withUnsafeBufferPointer { _o8CGColorCreateWithContentHeadroom(headroom, espaco, $0.baseAddress) }
}

/// O C fica no libSystem (o espaço de cor é dele): o símbolo Swift repassa
@usableFromInline
internal func CGColorSpaceCreateWithPropertyList(plist: CFPropertyList?) -> Unmanaged<CGColorSpace>? {
    guard let plist else { return nil }
    return _o8CGColorSpaceCreateWithPropertyList(plist)
}

@usableFromInline
internal func CGColorSpaceCopyPropertyList(space: CGColorSpace?) -> Unmanaged<CFPropertyList>? {
    guard let space else { return nil }
    return _o8CGColorSpaceCopyPropertyList(space)
}

@usableFromInline
@_cdecl("CGColorCopyPropertyList")
internal func CGColorCopyPropertyList(color: CGColor?) -> Unmanaged<CFPropertyList>? {
    guard let color, let espaco = color.colorSpace,
          let espacoPL = _o8CGColorSpaceCopyPropertyList(espaco)?.takeRetainedValue() else { return nil }
    let n = color.numberOfComponents
    let comps: UnsafePointer<CGFloat>? = CoreGraphics.CGColorGetComponents(color)
    var acb = kCFTypeArrayCallBacks
    guard let arr = CFArrayCreateMutable(nil, 0, &acb) else { return nil }
    for i in 0 ..< n {
        var v = Double(comps?[i] ?? 0)
        let num = CFNumberCreate(nil, .doubleType, &v)
        CFArrayAppendValue(arr, Unmanaged.passUnretained(num as AnyObject).toOpaque())
    }
    var kcb = kCFTypeDictionaryKeyCallBacks
    var vcb = kCFTypeDictionaryValueCallBacks
    guard let d = CFDictionaryCreateMutable(nil, 0, &kcb, &vcb) else { return nil }
    func pôr(_ k: StaticString, _ v: AnyObject) {
        CFDictionarySetValue(d, Unmanaged.passUnretained(_o8Chave(k)).toOpaque(), Unmanaged.passUnretained(v).toOpaque())
    }
    pôr("kCGColorSpace", espacoPL)
    pôr("kCGColorComponents", arr as AnyObject)
    var h = _o8CGColorGetContentHeadroom(color)
    pôr("kCGColorContentHeadroom", CFNumberCreate(nil, .floatType, &h) as AnyObject)
    return Unmanaged.passRetained(d as AnyObject)
}

// MARK: - CGContentToneMappingInfo (macOS 26): o método de mapeamento de tons de um contexto e as opções de cada um

public enum CGContentToneMappingInfo {
    /// Luminância média do conteúdo: relativa (0...1 do branco de referência) ou em nits
    public enum LightLevel: Equatable, Hashable {
        case relative(Float)
        case nits(Int)
    }
    public enum DynamicRange: Equatable, Hashable {
        case high
        case constrained
        case standard
    }
    public struct DefaultOptions: Equatable, Hashable {
        public var contentAverageLightLevel: LightLevel
        public var preferredDynamicRange: DynamicRange
        public init() {
            contentAverageLightLevel = .relative(0)
            preferredDynamicRange = .standard
        }
    }
    /// Os padrões do macOS: todas ligadas
    public struct ITURecommendedOptions: Equatable, Hashable {
        public var skipBoostToHDR: Bool
        public var use100nitsHLGOOTF: Bool
        public var useBT1886ForCoreVideoGamma: Bool
        public var useLegacyHDREcosystem: Bool
        public init() {
            skipBoostToHDR = true
            use100nitsHLGOOTF = true
            useBT1886ForCoreVideoGamma = true
            useLegacyHDREcosystem = true
        }
    }
    /// Os padrões do macOS: defog 0, exposure 0, kneeHigh 5, kneeLow 0
    public struct EXRGammaOptions: Equatable, Hashable {
        public var defog: Float
        public var exposure: Float
        public var kneeHigh: Float
        public var kneeLow: Float
        public init() {
            defog = 0
            exposure = 0
            kneeHigh = 5
            kneeLow = 0
        }
    }
    case `default`(DefaultOptions)
    case imageSpecificLumaScaling(DefaultOptions)
    case referenceWhiteBased(DefaultOptions)
    case ituRecommended(ITURecommendedOptions)
    case exrGamma(EXRGammaOptions)
    case none
}

extension CGContentToneMappingInfo: Equatable, Hashable {}

// MARK: - CGRect.__divided, CGPath.componentsSeparated, CGColorSpace.colorTable

extension CGRect {
    /// O que o CGRect.divided(atDistance:from:) do SDK chama (CGRectDivide)
    @_transparent
    public func __divided(slice: UnsafeMutablePointer<CGRect>, remainder: UnsafeMutablePointer<CGRect>,
                          atDistance: CGFloat, from: CGRectEdge) {
        CGRectDivide(self, slice, remainder, atDistance, from)
    }
}

extension CGPath {
    /// As partes que não se tocam, cada uma um caminho (CGPathCreateSeparateComponents)
    public func componentsSeparated(using rule: CGPathFillRule = .winding) -> [CGPath] {
        guard let arr = CGPathCreateSeparateComponents(self, rule == .evenOdd)?.takeRetainedValue() else { return [] }
        var saida = [CGPath]()
        let n = CFArrayGetCount(arr)
        saida.reserveCapacity(n)
        for i in 0 ..< n {
            guard let p = CFArrayGetValueAtIndex(arr, i) else { continue }
            saida.append(Unmanaged<CGPath>.fromOpaque(p).takeUnretainedValue())
        }
        return saida
    }
}

@_silgen_name("CGColorSpaceGetBaseColorSpace")
internal func _o8CGColorSpaceGetBaseColorSpace(_ s: CGColorSpace) -> Unmanaged<CGColorSpace>?

extension CGColorSpace {
    /// A tabela de um espaço indexado (count entradas de N bytes, N = componentes do espaço base); nil nos outros
    public var colorTable: [UInt8]? {
        guard model == .indexed else { return nil }
        let n = _o8CGColorSpaceGetColorTableCount(self)
        guard n > 0, let base = _o8CGColorSpaceGetBaseColorSpace(self)?.takeUnretainedValue() else { return nil }
        var tabela = [UInt8](repeating: 0, count: n * base.numberOfComponents)
        tabela.withUnsafeMutableBufferPointer { _o8CGColorSpaceGetColorTable(self, $0.baseAddress!) }
        return tabela
    }
}
