// mOS — overlay Swift do CoreGraphics (onda 5 da cobertura do SDK): os métodos Swift de CGContext, CGPath e CGImage
// que o .swiftinterface do SDK declara e que o overlay ainda não tinha (setLineDash, addCurve, addRects, addLines, os
// dois addArc, clip(using:), fill(_:[CGRect]), draw(_:at:) de CGLayer, copy(dashingWithPhase:...),
// copy(maskingColorComponents:)). Por baixo, a API C do libSystem (coregraphics_bm.inc, coregraphics.c); o cabeçalho
// do mOS ainda não declara essas funções, então elas vão por @_silgen_name, como em CGTypesAPI.swift.

@_silgen_name("CGContextSetLineDash")
internal func _o5CGContextSetLineDash(_ c: CGContext, _ phase: CGFloat, _ l: UnsafePointer<CGFloat>?, _ n: Int)
@_silgen_name("CGContextAddCurveToPoint")
internal func _o5CGContextAddCurveToPoint(_ c: CGContext, _ c1x: CGFloat, _ c1y: CGFloat, _ c2x: CGFloat, _ c2y: CGFloat,
                                          _ x: CGFloat, _ y: CGFloat)
@_silgen_name("CGContextAddRects")
internal func _o5CGContextAddRects(_ c: CGContext, _ r: UnsafePointer<CGRect>?, _ n: Int)
@_silgen_name("CGContextAddLines")
internal func _o5CGContextAddLines(_ c: CGContext, _ p: UnsafePointer<CGPoint>?, _ n: Int)
@_silgen_name("CGContextAddArc")
internal func _o5CGContextAddArc(_ c: CGContext, _ x: CGFloat, _ y: CGFloat, _ r: CGFloat, _ a0: CGFloat, _ a1: CGFloat,
                                 _ horario: Int32)
@_silgen_name("CGContextAddArcToPoint")
internal func _o5CGContextAddArcToPoint(_ c: CGContext, _ x1: CGFloat, _ y1: CGFloat, _ x2: CGFloat, _ y2: CGFloat,
                                        _ r: CGFloat)
@_silgen_name("CGContextClip")
internal func _o5CGContextClip(_ c: CGContext)
@_silgen_name("CGContextEOClip")
internal func _o5CGContextEOClip(_ c: CGContext)
@_silgen_name("CGContextFillRects")
internal func _o5CGContextFillRects(_ c: CGContext, _ r: UnsafePointer<CGRect>?, _ n: Int)
@_silgen_name("CGContextDrawLayerAtPoint")
internal func _o5CGContextDrawLayerAtPoint(_ c: CGContext, _ p: CGPoint, _ l: CGLayer)
@_silgen_name("CGPathCreateCopyByDashingPath")
internal func _o5CGPathCreateCopyByDashingPath(_ p: CGPath, _ t: UnsafePointer<CGAffineTransform>?, _ phase: CGFloat,
                                               _ l: UnsafePointer<CGFloat>?, _ n: Int) -> Unmanaged<CGPath>?
@_silgen_name("CGImageCreateWithMaskingColors")
internal func _o5CGImageCreateWithMaskingColors(_ i: CGImage, _ comps: UnsafePointer<CGFloat>?) -> Unmanaged<CGImage>?

extension CGContext {
    public func setLineDash(phase: CGFloat, lengths: [CGFloat]) {
        lengths.withUnsafeBufferPointer { _o5CGContextSetLineDash(self, phase, $0.baseAddress, $0.count) }
    }
    public func addCurve(to end: CGPoint, control1: CGPoint, control2: CGPoint) {
        _o5CGContextAddCurveToPoint(self, control1.x, control1.y, control2.x, control2.y, end.x, end.y)
    }
    public func addRects(_ rects: [CGRect]) {
        rects.withUnsafeBufferPointer { _o5CGContextAddRects(self, $0.baseAddress, $0.count) }
    }
    public func addLines(between points: [CGPoint]) {
        points.withUnsafeBufferPointer { _o5CGContextAddLines(self, $0.baseAddress, $0.count) }
    }
    public func addArc(center: CGPoint, radius: CGFloat, startAngle: CGFloat, endAngle: CGFloat, clockwise: Bool) {
        _o5CGContextAddArc(self, center.x, center.y, radius, startAngle, endAngle, clockwise ? 1 : 0)
    }
    public func addArc(tangent1End: CGPoint, tangent2End: CGPoint, radius: CGFloat) {
        _o5CGContextAddArcToPoint(self, tangent1End.x, tangent1End.y, tangent2End.x, tangent2End.y, radius)
    }
    public func clip(using rule: CGPathFillRule = .winding) {
        if rule == .evenOdd { _o5CGContextEOClip(self) } else { _o5CGContextClip(self) }
    }
    public func fill(_ rects: [CGRect]) {
        rects.withUnsafeBufferPointer { _o5CGContextFillRects(self, $0.baseAddress, $0.count) }
    }
    public func draw(_ layer: CGLayer, at point: CGPoint) { _o5CGContextDrawLayerAtPoint(self, point, layer) }
}

extension CGPath {
    /// o caminho tracejado; sem comprimentos, a cópia (transformada) do próprio caminho, como no macOS
    public func copy(dashingWithPhase phase: CGFloat, lengths: [CGFloat], transform: CGAffineTransform = .identity) -> CGPath {
        var t = transform
        return lengths.withUnsafeBufferPointer {
            // o libSystem só devolve nulo para caminho nulo
            _o5CGPathCreateCopyByDashingPath(self, &t, phase, $0.baseAddress, $0.count)!.takeRetainedValue()
        }
    }
}

extension CGImage {
    /// a máscara por faixa de cor: um par mínimo/máximo por componente do espaço de cor da imagem
    public func copy(maskingColorComponents components: [CGFloat]) -> CGImage? {
        components.withUnsafeBufferPointer { _o5CGImageCreateWithMaskingColors(self, $0.baseAddress)?.takeRetainedValue() }
    }
}
