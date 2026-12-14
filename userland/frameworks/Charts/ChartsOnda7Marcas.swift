// mOS — Charts.framework: as marcas (AreaMark, BarMark, LineMark, PointMark, RectangleMark, RuleMark, SectorMark),
// os modificadores de ChartContent (estilo, símbolo, traço, deslocamento, anotação, máscara...), as anotações e os
// símbolos (ChartSymbolShape e BasicChartSymbolShape). Cada marca guarda um _CMarca; a coleta o entrega ao
// coletor com o estado dos modificadores de fora (ChartsOnda7Conteudo.swift). O desenho fica em
// ChartsOnda7Chart.swift.
public import Foundation
public import OpenSwiftUI   // o SwiftUI do mOS; o ABI name do módulo é "SwiftUI"
public import CoreGraphics
import Darwin

// MARK: - marcas

@available(macOS 13.0, iOS 16.0, *)
public struct AreaMark {
    internal var _m: _CMarca

    nonisolated public init<X, Y>(x: PlottableValue<X>, y: PlottableValue<Y>, stacking: MarkStackingMethod = .standard) where X: Plottable, Y: Plottable {
        var m = _CMarca(.area)
        m.x = .de(x); m.y = .de(y); m.empilhamento = stacking
        _m = m
    }

    nonisolated public init<X, Y>(xStart: PlottableValue<X>, xEnd: PlottableValue<X>, y: PlottableValue<Y>) where X: Plottable, Y: Plottable {
        var m = _CMarca(.area)
        m.x = .de(xStart); m.x2 = .de(xEnd); m.y = .de(y); m.empilhamento = .unstacked
        _m = m
    }

    nonisolated public init<X, Y>(x: PlottableValue<X>, yStart: PlottableValue<Y>, yEnd: PlottableValue<Y>) where X: Plottable, Y: Plottable {
        var m = _CMarca(.area)
        m.x = .de(x); m.y = .de(yStart); m.y2 = .de(yEnd); m.empilhamento = .unstacked
        _m = m
    }

    nonisolated public init<X, Y, S>(x: PlottableValue<X>, y: PlottableValue<Y>, series: PlottableValue<S>, stacking: MarkStackingMethod = .standard) where X: Plottable, Y: Plottable, S: Plottable {
        self.init(x: x, y: y, stacking: stacking)
        _m.serie = series._inicio
    }

    nonisolated public init<X, Y, S>(xStart: PlottableValue<X>, xEnd: PlottableValue<X>, y: PlottableValue<Y>, series: PlottableValue<S>) where X: Plottable, Y: Plottable, S: Plottable {
        self.init(xStart: xStart, xEnd: xEnd, y: y)
        _m.serie = series._inicio
    }

    nonisolated public init<X, Y, S>(x: PlottableValue<X>, yStart: PlottableValue<Y>, yEnd: PlottableValue<Y>, series: PlottableValue<S>) where X: Plottable, Y: Plottable, S: Plottable {
        self.init(x: x, yStart: yStart, yEnd: yEnd)
        _m.serie = series._inicio
    }

    public static func _layoutChartContent(_ content: AreaMark, _ inputs: _ChartContentLayoutInputs) {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
    }

    public static func _renderChartContent(_ content: AreaMark, _ inputs: _ChartContentRenderInputs) -> _ChartContentRenderOutputs {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
        return _ChartContentRenderOutputs()
    }

    public typealias Body = Never
}

@available(macOS 13.0, iOS 16.0, *)
extension AreaMark {
    public static func _collectChartContent(content: AreaMark, inputs: _ChartContentCollectInputs) -> _ChartContentCollectOutputs {
        inputs._coletor.acrescentar(content._m, inputs._estado)
        return _ChartContentCollectOutputs()
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension AreaMark: ChartContent {
    public var body: Never { fatalError("AreaMark é primitiva") }
}

@available(macOS 13.0, iOS 16.0, *)
extension AreaMark: @unchecked Sendable {}

@available(macOS 13.0, iOS 16.0, *)
public struct BarMark {
    internal var _m: _CMarca

    nonisolated public init<X, Y>(x: PlottableValue<X>, y: PlottableValue<Y>, width: MarkDimension = .automatic, height: MarkDimension = .automatic, stacking: MarkStackingMethod = .standard) where X: Plottable, Y: Plottable {
        var m = _CMarca(.barra)
        m.x = .de(x); m.y = .de(y); m.largura = width; m.altura = height; m.empilhamento = stacking
        _m = m
    }

    nonisolated public init<X>(x: PlottableValue<X>, yStart: CGFloat? = nil, yEnd: CGFloat? = nil, width: MarkDimension = .automatic, stacking: MarkStackingMethod = .standard) where X: Plottable {
        var m = _CMarca(.barra)
        m.x = .de(x); m.y = .de(yStart); m.y2 = .de(yEnd); m.largura = width; m.empilhamento = stacking
        _m = m
    }

    nonisolated public init<Y>(xStart: CGFloat? = nil, xEnd: CGFloat? = nil, y: PlottableValue<Y>, height: MarkDimension = .automatic, stacking: MarkStackingMethod = .standard) where Y: Plottable {
        var m = _CMarca(.barra)
        m.x = .de(xStart); m.x2 = .de(xEnd); m.y = .de(y); m.altura = height; m.empilhamento = stacking
        _m = m
    }

    nonisolated public init<X, Y>(xStart: PlottableValue<X>, xEnd: PlottableValue<X>, y: PlottableValue<Y>, height: MarkDimension = .automatic) where X: Plottable, Y: Plottable {
        var m = _CMarca(.barra)
        m.x = .de(xStart); m.x2 = .de(xEnd); m.y = .de(y); m.altura = height; m.empilhamento = .unstacked
        _m = m
    }

    nonisolated public init<X>(xStart: PlottableValue<X>, xEnd: PlottableValue<X>, yStart: CGFloat? = nil, yEnd: CGFloat? = nil) where X: Plottable {
        var m = _CMarca(.barra)
        m.x = .de(xStart); m.x2 = .de(xEnd); m.y = .de(yStart); m.y2 = .de(yEnd); m.empilhamento = .unstacked
        _m = m
    }

    nonisolated public init<X, Y>(x: PlottableValue<X>, yStart: PlottableValue<Y>, yEnd: PlottableValue<Y>, width: MarkDimension = .automatic) where X: Plottable, Y: Plottable {
        var m = _CMarca(.barra)
        m.x = .de(x); m.y = .de(yStart); m.y2 = .de(yEnd); m.largura = width; m.empilhamento = .unstacked
        _m = m
    }

    nonisolated public init<Y>(xStart: CGFloat? = nil, xEnd: CGFloat? = nil, yStart: PlottableValue<Y>, yEnd: PlottableValue<Y>) where Y: Plottable {
        var m = _CMarca(.barra)
        m.x = .de(xStart); m.x2 = .de(xEnd); m.y = .de(yStart); m.y2 = .de(yEnd); m.empilhamento = .unstacked
        _m = m
    }

    public static func _layoutChartContent(_ content: BarMark, _ inputs: _ChartContentLayoutInputs) {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
    }

    public static func _renderChartContent(_ content: BarMark, _ inputs: _ChartContentRenderInputs) -> _ChartContentRenderOutputs {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
        return _ChartContentRenderOutputs()
    }

    public typealias Body = Never
}

@available(macOS 13.0, iOS 16.0, *)
extension BarMark {
    public static func _collectChartContent(content: BarMark, inputs: _ChartContentCollectInputs) -> _ChartContentCollectOutputs {
        inputs._coletor.acrescentar(content._m, inputs._estado)
        return _ChartContentCollectOutputs()
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension BarMark: ChartContent {
    public var body: Never { fatalError("BarMark é primitiva") }
}

@available(macOS 13.0, iOS 16.0, *)
extension BarMark: @unchecked Sendable {}

@available(macOS 13.0, iOS 16.0, *)
public struct LineMark {
    internal var _m: _CMarca

    nonisolated public init<X, Y>(x: PlottableValue<X>, y: PlottableValue<Y>) where X: Plottable, Y: Plottable {
        var m = _CMarca(.linha)
        m.x = .de(x); m.y = .de(y)
        _m = m
    }

    nonisolated public init<X, Y, S>(x: PlottableValue<X>, y: PlottableValue<Y>, series: PlottableValue<S>) where X: Plottable, Y: Plottable, S: Plottable {
        self.init(x: x, y: y)
        _m.serie = series._inicio
    }

    public static func _layoutChartContent(_ content: LineMark, _ inputs: _ChartContentLayoutInputs) {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
    }

    public static func _renderChartContent(_ content: LineMark, _ inputs: _ChartContentRenderInputs) -> _ChartContentRenderOutputs {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
        return _ChartContentRenderOutputs()
    }

    public typealias Body = Never
}

@available(macOS 13.0, iOS 16.0, *)
extension LineMark {
    public static func _collectChartContent(content: LineMark, inputs: _ChartContentCollectInputs) -> _ChartContentCollectOutputs {
        inputs._coletor.acrescentar(content._m, inputs._estado)
        return _ChartContentCollectOutputs()
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension LineMark: ChartContent {
    public var body: Never { fatalError("LineMark é primitiva") }
}

@available(macOS 13.0, iOS 16.0, *)
extension LineMark: @unchecked Sendable {}

@available(macOS 13.0, iOS 16.0, *)
public struct PointMark {
    internal var _m: _CMarca

    nonisolated public init<X, Y>(x: PlottableValue<X>, y: PlottableValue<Y>) where X: Plottable, Y: Plottable {
        var m = _CMarca(.ponto)
        m.x = .de(x); m.y = .de(y)
        _m = m
    }

    nonisolated public init<X>(x: PlottableValue<X>, y: CGFloat? = nil) where X: Plottable {
        var m = _CMarca(.ponto)
        m.x = .de(x); m.y = .de(y)
        _m = m
    }

    nonisolated public init<Y>(x: CGFloat? = nil, y: PlottableValue<Y>) where Y: Plottable {
        var m = _CMarca(.ponto)
        m.x = .de(x); m.y = .de(y)
        _m = m
    }

    public static func _layoutChartContent(_ content: PointMark, _ inputs: _ChartContentLayoutInputs) {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
    }

    public static func _renderChartContent(_ content: PointMark, _ inputs: _ChartContentRenderInputs) -> _ChartContentRenderOutputs {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
        return _ChartContentRenderOutputs()
    }

    public typealias Body = Never
}

@available(macOS 13.0, iOS 16.0, *)
extension PointMark {
    public static func _collectChartContent(content: PointMark, inputs: _ChartContentCollectInputs) -> _ChartContentCollectOutputs {
        inputs._coletor.acrescentar(content._m, inputs._estado)
        return _ChartContentCollectOutputs()
    }
}

// As formas com z são para o Chart3D; num gráfico 2D o macOS usa só x e y, e o mOS também.
@available(macOS 26.0, iOS 26.0, *)
extension PointMark {
    nonisolated public init(x: PlottableValue<some Plottable>, y: PlottableValue<some Plottable>, z: PlottableValue<some Plottable>) {
        self.init(x: x, y: y)
        _m.z = .de(z)
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension PointMark: ChartContent {
    public var body: Never { fatalError("PointMark é primitiva") }
}

@available(macOS 13.0, iOS 16.0, *)
extension PointMark: @unchecked Sendable {}

@available(macOS 13.0, iOS 16.0, *)
public struct RectangleMark {
    internal var _m: _CMarca

    nonisolated public init<X, Y>(x: PlottableValue<X>, y: PlottableValue<Y>, width: MarkDimension = .automatic, height: MarkDimension = .automatic) where X: Plottable, Y: Plottable {
        var m = _CMarca(.retangulo)
        m.x = .de(x); m.y = .de(y); m.largura = width; m.altura = height
        _m = m
    }

    nonisolated public init<X>(x: PlottableValue<X>, yStart: CGFloat? = nil, yEnd: CGFloat? = nil, width: MarkDimension = .automatic) where X: Plottable {
        var m = _CMarca(.retangulo)
        m.x = .de(x); m.y = .de(yStart); m.y2 = .de(yEnd); m.largura = width
        _m = m
    }

    nonisolated public init<Y>(xStart: CGFloat? = nil, xEnd: CGFloat? = nil, y: PlottableValue<Y>, height: MarkDimension = .automatic) where Y: Plottable {
        var m = _CMarca(.retangulo)
        m.x = .de(xStart); m.x2 = .de(xEnd); m.y = .de(y); m.altura = height
        _m = m
    }

    nonisolated public init<X, Y>(xStart: PlottableValue<X>, xEnd: PlottableValue<X>, y: PlottableValue<Y>, height: MarkDimension = .automatic) where X: Plottable, Y: Plottable {
        var m = _CMarca(.retangulo)
        m.x = .de(xStart); m.x2 = .de(xEnd); m.y = .de(y); m.altura = height
        _m = m
    }

    nonisolated public init<X>(xStart: PlottableValue<X>, xEnd: PlottableValue<X>, yStart: CGFloat? = nil, yEnd: CGFloat? = nil) where X: Plottable {
        var m = _CMarca(.retangulo)
        m.x = .de(xStart); m.x2 = .de(xEnd); m.y = .de(yStart); m.y2 = .de(yEnd)
        _m = m
    }

    nonisolated public init<X, Y>(x: PlottableValue<X>, yStart: PlottableValue<Y>, yEnd: PlottableValue<Y>, width: MarkDimension = .automatic) where X: Plottable, Y: Plottable {
        var m = _CMarca(.retangulo)
        m.x = .de(x); m.y = .de(yStart); m.y2 = .de(yEnd); m.largura = width
        _m = m
    }

    nonisolated public init<Y>(xStart: CGFloat? = nil, xEnd: CGFloat? = nil, yStart: PlottableValue<Y>, yEnd: PlottableValue<Y>) where Y: Plottable {
        var m = _CMarca(.retangulo)
        m.x = .de(xStart); m.x2 = .de(xEnd); m.y = .de(yStart); m.y2 = .de(yEnd)
        _m = m
    }

    nonisolated public init<X, Y>(xStart: PlottableValue<X>, xEnd: PlottableValue<X>, yStart: PlottableValue<Y>, yEnd: PlottableValue<Y>) where X: Plottable, Y: Plottable {
        var m = _CMarca(.retangulo)
        m.x = .de(xStart); m.x2 = .de(xEnd); m.y = .de(yStart); m.y2 = .de(yEnd)
        _m = m
    }

    nonisolated public init(xStart: CGFloat? = nil, xEnd: CGFloat? = nil, yStart: CGFloat? = nil, yEnd: CGFloat? = nil) {
        var m = _CMarca(.retangulo)
        m.x = .de(xStart); m.x2 = .de(xEnd); m.y = .de(yStart); m.y2 = .de(yEnd)
        _m = m
    }

    public static func _layoutChartContent(_ content: RectangleMark, _ inputs: _ChartContentLayoutInputs) {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
    }

    public static func _renderChartContent(_ content: RectangleMark, _ inputs: _ChartContentRenderInputs) -> _ChartContentRenderOutputs {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
        return _ChartContentRenderOutputs()
    }

    public typealias Body = Never
}

@available(macOS 13.0, iOS 16.0, *)
extension RectangleMark {
    public static func _collectChartContent(content: RectangleMark, inputs: _ChartContentCollectInputs) -> _ChartContentCollectOutputs {
        inputs._coletor.acrescentar(content._m, inputs._estado)
        return _ChartContentCollectOutputs()
    }
}

@available(macOS 26.0, iOS 26.0, *)
extension RectangleMark {
    nonisolated public init(x: PlottableValue<some Plottable>, y: PlottableValue<some Plottable>, z: PlottableValue<some Plottable>) {
        self.init(x: x, y: y)
        _m.z = .de(z)
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension RectangleMark: ChartContent {
    public var body: Never { fatalError("RectangleMark é primitiva") }
}

@available(macOS 13.0, iOS 16.0, *)
extension RectangleMark: @unchecked Sendable {}

@available(macOS 13.0, iOS 16.0, *)
public struct RuleMark {
    internal var _m: _CMarca

    nonisolated public init<Y>(xStart: CGFloat? = nil, xEnd: CGFloat? = nil, y: PlottableValue<Y>) where Y: Plottable {
        var m = _CMarca(.regra)
        m.x = .de(xStart); m.x2 = .de(xEnd); m.y = .de(y)
        _m = m
    }

    nonisolated public init<X, Y>(xStart: PlottableValue<X>, xEnd: PlottableValue<X>, y: PlottableValue<Y>) where X: Plottable, Y: Plottable {
        var m = _CMarca(.regra)
        m.x = .de(xStart); m.x2 = .de(xEnd); m.y = .de(y)
        _m = m
    }

    nonisolated public init<X>(xStart: PlottableValue<X>, xEnd: PlottableValue<X>, y: CGFloat? = nil) where X: Plottable {
        var m = _CMarca(.regra)
        m.x = .de(xStart); m.x2 = .de(xEnd); m.y = .de(y)
        _m = m
    }

    nonisolated public init<X>(x: PlottableValue<X>, yStart: CGFloat? = nil, yEnd: CGFloat? = nil) where X: Plottable {
        var m = _CMarca(.regra)
        m.x = .de(x); m.y = .de(yStart); m.y2 = .de(yEnd)
        _m = m
    }

    nonisolated public init<X, Y>(x: PlottableValue<X>, yStart: PlottableValue<Y>, yEnd: PlottableValue<Y>) where X: Plottable, Y: Plottable {
        var m = _CMarca(.regra)
        m.x = .de(x); m.y = .de(yStart); m.y2 = .de(yEnd)
        _m = m
    }

    nonisolated public init<Y>(x: CGFloat? = nil, yStart: PlottableValue<Y>, yEnd: PlottableValue<Y>) where Y: Plottable {
        var m = _CMarca(.regra)
        m.x = .de(x); m.y = .de(yStart); m.y2 = .de(yEnd)
        _m = m
    }

    public static func _layoutChartContent(_ content: RuleMark, _ inputs: _ChartContentLayoutInputs) {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
    }

    public static func _renderChartContent(_ content: RuleMark, _ inputs: _ChartContentRenderInputs) -> _ChartContentRenderOutputs {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
        return _ChartContentRenderOutputs()
    }

    public typealias Body = Never
}

@available(macOS 13.0, iOS 16.0, *)
extension RuleMark {
    public static func _collectChartContent(content: RuleMark, inputs: _ChartContentCollectInputs) -> _ChartContentCollectOutputs {
        inputs._coletor.acrescentar(content._m, inputs._estado)
        return _ChartContentCollectOutputs()
    }
}

@available(macOS 26.0, iOS 26.0, *)
extension RuleMark {
    nonisolated public init(x: PlottableValue<some Plottable>, y: PlottableValue<some Plottable>, z: PlottableValue<some Plottable>) {
        var m = _CMarca(.regra)
        m.x = .de(x); m.y = .de(y); m.z = .de(z)
        _m = m
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension RuleMark: ChartContent {
    public var body: Never { fatalError("RuleMark é primitiva") }
}

@available(macOS 13.0, iOS 16.0, *)
extension RuleMark: @unchecked Sendable {}

@available(macOS 14.0, iOS 17.0, *)
public struct SectorMark {
    internal var _m: _CMarca

    nonisolated public init(angle: PlottableValue<some Plottable>, innerRadius: MarkDimension = .automatic, outerRadius: MarkDimension = .automatic, angularInset: CGFloat? = nil) {
        var m = _CMarca(.setor)
        m.angulo = angle._inicio; m.raioInterno = innerRadius; m.raioExterno = outerRadius; m.insetAngular = angularInset
        _m = m
    }

    public static func _layoutChartContent(_ content: SectorMark, _ inputs: _ChartContentLayoutInputs) {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
    }

    public static func _renderChartContent(_ content: SectorMark, _ inputs: _ChartContentRenderInputs) -> _ChartContentRenderOutputs {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
        return _ChartContentRenderOutputs()
    }

    public typealias Body = Never
}

@available(macOS 14.0, iOS 17.0, *)
extension SectorMark {
    public static func _collectChartContent(content: SectorMark, inputs: _ChartContentCollectInputs) -> _ChartContentCollectOutputs {
        inputs._coletor.acrescentar(content._m, inputs._estado)
        return _ChartContentCollectOutputs()
    }
}

@available(macOS 14.0, iOS 17.0, *)
extension SectorMark: ChartContent {
    public var body: Never { fatalError("SectorMark é primitiva") }
}

@available(macOS 14.0, iOS 17.0, *)
extension SectorMark: @unchecked Sendable {}

// MARK: - anotações

@available(macOS 13.0, iOS 16.0, *)
public struct AnnotationPosition: Equatable {
    internal let _k: Int

    public static let automatic = AnnotationPosition(_k: 0)
    public static let overlay = AnnotationPosition(_k: 1)
    public static let top = AnnotationPosition(_k: 2)
    public static let bottom = AnnotationPosition(_k: 3)
    public static let leading = AnnotationPosition(_k: 4)
    public static let trailing = AnnotationPosition(_k: 5)
    public static let topLeading = AnnotationPosition(_k: 6)
    public static let topTrailing = AnnotationPosition(_k: 7)
    public static let bottomLeading = AnnotationPosition(_k: 8)
    public static let bottomTrailing = AnnotationPosition(_k: 9)

    public static func == (a: AnnotationPosition, b: AnnotationPosition) -> Bool { a._k == b._k }

    /// o deslocamento unitário (x para a direita, y para baixo) da anotação em relação à marca
    internal var _direcao: (CGFloat, CGFloat) {
        switch _k {
        case 2: return (0, -1)
        case 3: return (0, 1)
        case 4: return (-1, 0)
        case 5: return (1, 0)
        case 6: return (-1, -1)
        case 7: return (1, -1)
        case 8: return (-1, 1)
        case 9: return (1, 1)
        case 1: return (0, 0)
        default: return (0, -1)
        }
    }
}

@available(macOS 13.0, iOS 16.0, *)
public struct AnnotationContext {
    public let targetSize: CGSize

    internal init(targetSize: CGSize) { self.targetSize = targetSize }
}

@available(macOS 14.0, iOS 17.0, *)
public struct AnnotationOverflowResolution {
    internal var _x: Strategy
    internal var _y: Strategy

    nonisolated public init(x: AnnotationOverflowResolution.Strategy = .automatic, y: AnnotationOverflowResolution.Strategy = .automatic) {
        self._x = x
        self._y = y
    }

    public struct Strategy {
        /// 0 automático, 1 encaixar, 2 aumentar a escala (padScale), 3 desligado
        internal let _k: Int
        internal let _limite: Boundary

        public static let fit = Strategy(_k: 1, _limite: .automatic)
        public static func fit(to boundary: AnnotationOverflowResolution.Boundary) -> AnnotationOverflowResolution.Strategy {
            Strategy(_k: 1, _limite: boundary)
        }
        public static let padScale = Strategy(_k: 2, _limite: .automatic)
        public static let disabled = Strategy(_k: 3, _limite: .automatic)
        public static let automatic = Strategy(_k: 0, _limite: .automatic)
    }

    public struct Boundary {
        /// 0 automático, 1 área do plot, 2 o gráfico inteiro
        internal let _k: Int

        public static let plot = Boundary(_k: 1)
        public static let chart = Boundary(_k: 2)
        public static let automatic = Boundary(_k: 0)
    }

    public static let automatic = AnnotationOverflowResolution()
}

@available(macOS 13.0, iOS 16.0, *)
extension ChartContent {
    nonisolated public func annotation<C>(position: AnnotationPosition = .automatic, alignment: Alignment = .center, spacing: CGFloat? = nil, @ViewBuilder content: () -> C) -> some ChartContent where C: View {
        let v = AnyView(content())
        let a = _CAnotacao(posicao: position, alinhamento: alignment, espaco: spacing, transbordo: .automatic, conteudo: { _ in v })
        return _cMod { $0.anotacoes.append(a) }
    }

    nonisolated public func annotation<C>(position: AnnotationPosition = .automatic, alignment: Alignment = .center, spacing: CGFloat? = nil, @ViewBuilder content: @escaping (AnnotationContext) -> C) -> some ChartContent where C: View {
        let a = _CAnotacao(posicao: position, alinhamento: alignment, espaco: spacing, transbordo: .automatic, conteudo: { AnyView(content($0)) })
        return _cMod { $0.anotacoes.append(a) }
    }

    nonisolated public func annotation<C>(position: AnnotationPosition = .automatic, alignment: Alignment = .center, spacing: CGFloat? = nil, overflowResolution: AnnotationOverflowResolution, @ViewBuilder content: () -> C) -> some ChartContent where C: View {
        let v = AnyView(content())
        let a = _CAnotacao(posicao: position, alinhamento: alignment, espaco: spacing, transbordo: overflowResolution, conteudo: { _ in v })
        return _cMod { $0.anotacoes.append(a) }
    }

    nonisolated public func annotation<C>(position: AnnotationPosition = .automatic, alignment: Alignment = .center, spacing: CGFloat? = nil, overflowResolution: AnnotationOverflowResolution, @ViewBuilder content: @escaping (AnnotationContext) -> C) -> some ChartContent where C: View {
        let a = _CAnotacao(posicao: position, alinhamento: alignment, espaco: spacing, transbordo: overflowResolution, conteudo: { AnyView(content($0)) })
        return _cMod { $0.anotacoes.append(a) }
    }
}

// MARK: - modificadores de ChartContent

@available(macOS 13.0, iOS 16.0, *)
extension ChartContent {
    internal func _cMod(_ f: @escaping (inout _CEstado) -> Void) -> ChartModifiedContent<Self, _CModEstado> {
        modifier(_CModEstado(aplicar: f))
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension ChartContent {
    nonisolated public func accessibilityLabel(_ label: Text) -> some ChartContent {
        _cMod { $0.acessRotulo = label }
    }

    nonisolated public func accessibilityLabel(_ labelKey: LocalizedStringKey) -> some ChartContent {
        accessibilityLabel(Text(labelKey))
    }

    @_disfavoredOverload @_alwaysEmitIntoClient nonisolated public func accessibilityLabel(_ labelResource: LocalizedStringResource) -> some ChartContent {
        accessibilityLabel(Text(labelResource))
    }

    @_disfavoredOverload nonisolated public func accessibilityLabel<S>(_ label: S) -> some ChartContent where S: StringProtocol {
        accessibilityLabel(Text(label))
    }

    nonisolated public func accessibilityValue(_ valueDescription: Text) -> some ChartContent {
        _cMod { $0.acessValor = valueDescription }
    }

    nonisolated public func accessibilityValue(_ valueKey: LocalizedStringKey) -> some ChartContent {
        accessibilityValue(Text(valueKey))
    }

    @_disfavoredOverload @_alwaysEmitIntoClient nonisolated public func accessibilityValue(_ valueResource: LocalizedStringResource) -> some ChartContent {
        accessibilityValue(Text(valueResource))
    }

    @_disfavoredOverload nonisolated public func accessibilityValue<S>(_ value: S) -> some ChartContent where S: StringProtocol {
        accessibilityValue(Text(value))
    }

    nonisolated public func accessibilityIdentifier(_ identifier: String) -> some ChartContent {
        _cMod { $0.acessId = identifier }
    }

    nonisolated public func accessibilityHidden(_ hidden: Bool) -> some ChartContent {
        _cMod { $0.acessOculto = hidden }
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension ChartContent {
    /// a marca vai para uma camada própria (o desenho dela é composto à parte, como um compositingGroup)
    nonisolated public func compositingLayer() -> some ChartContent {
        _cMod { $0.camada = true }
    }

    /// mostra só onde o conteúdo da máscara é desenhado
    nonisolated public func mask<C>(@ChartContentBuilder content: () -> C) -> some ChartContent where C: ChartContent {
        let marcas = _CColetor.coletar(content())
        return _cMod { $0.mascara = marcas }
    }

    nonisolated public func foregroundStyle<S>(_ style: S) -> some ChartContent where S: ShapeStyle {
        let a = AnyShapeStyle(style)
        return _cMod { $0.estilo = a }
    }

    nonisolated public func foregroundStyle<D>(by value: PlottableValue<D>) -> some ChartContent where D: Plottable {
        let v = value._inicio
        return _cMod { $0.estiloPor = v }
    }

    nonisolated public func alignsMarkStylesWithPlotArea(_ aligns: Bool = true) -> some ChartContent {
        _cMod { $0.alinhaEstilo = aligns }
    }

    nonisolated public func position<P>(by value: PlottableValue<P>, axis: Axis? = nil, span: MarkDimension = .automatic) -> some ChartContent where P: Plottable {
        let v = value._inicio
        return _cMod { $0.posicaoPor = v; $0.posicaoEixo = axis; $0.posicaoVao = span }
    }

    nonisolated public func opacity(_ value: Double) -> some ChartContent {
        _cMod { $0.opacidade *= value }
    }

    nonisolated public func clipShape(_ shape: some Shape, style: FillStyle = FillStyle()) -> some ChartContent {
        let s = AnyShape(shape)
        return _cMod { $0.recorte = s; $0.recorteEstilo = style }
    }

    nonisolated public func lineStyle(_ style: StrokeStyle) -> some ChartContent {
        _cMod { $0.traco = style }
    }

    nonisolated public func lineStyle<D>(by value: PlottableValue<D>) -> some ChartContent where D: Plottable {
        let v = value._inicio
        return _cMod { $0.tracoPor = v }
    }

    nonisolated public func symbol<S>(_ symbol: S) -> some ChartContent where S: ChartSymbolShape {
        let s = AnyChartSymbolShape(symbol)
        return _cMod { $0.simbolo = s; $0.simboloView = nil }
    }

    nonisolated public func symbol<D>(by value: PlottableValue<D>) -> some ChartContent where D: Plottable {
        let v = value._inicio
        return _cMod { $0.simboloPor = v }
    }

    nonisolated public func symbol<V>(@ViewBuilder symbol: () -> V) -> some ChartContent where V: View {
        let v = AnyView(symbol())
        return _cMod { $0.simboloView = v }
    }

    /// área do símbolo em pontos quadrados
    nonisolated public func symbolSize(_ area: CGFloat) -> some ChartContent {
        let l = area > 0 ? area.squareRoot() : 0
        return _cMod { $0.tamanhoSimbolo = CGSize(width: l, height: l) }
    }

    nonisolated public func symbolSize(_ size: CGSize) -> some ChartContent {
        _cMod { $0.tamanhoSimbolo = size }
    }

    nonisolated public func symbolSize<D>(by value: PlottableValue<D>) -> some ChartContent where D: Plottable {
        let v = value._inicio
        return _cMod { $0.tamanhoPor = v }
    }

    nonisolated public func offset(x: CGFloat = 0, y: CGFloat = 0) -> some ChartContent {
        _cMod { $0.dx0 += x; $0.dx1 += x; $0.dy0 += y; $0.dy1 += y }
    }

    nonisolated public func offset(_ value: CGSize) -> some ChartContent {
        offset(x: value.width, y: value.height)
    }

    nonisolated public func offset(x: CGFloat = 0, yStart: CGFloat = 0, yEnd: CGFloat = 0) -> some ChartContent {
        _cMod { $0.dx0 += x; $0.dx1 += x; $0.dy0 += yStart; $0.dy1 += yEnd }
    }

    nonisolated public func offset(xStart: CGFloat = 0, xEnd: CGFloat = 0, y: CGFloat = 0) -> some ChartContent {
        _cMod { $0.dx0 += xStart; $0.dx1 += xEnd; $0.dy0 += y; $0.dy1 += y }
    }

    nonisolated public func offset(xStart: CGFloat = 0, xEnd: CGFloat = 0, yStart: CGFloat = 0, yEnd: CGFloat = 0) -> some ChartContent {
        _cMod { $0.dx0 += xStart; $0.dx1 += xEnd; $0.dy0 += yStart; $0.dy1 += yEnd }
    }

    nonisolated public func cornerRadius(_ radius: CGFloat, style: RoundedCornerStyle = .continuous) -> some ChartContent {
        _cMod { $0.raioCanto = radius; $0.estiloCanto = style }
    }

    nonisolated public func interpolationMethod(_ method: InterpolationMethod) -> some ChartContent {
        _cMod { $0.interpolacao = method }
    }

    nonisolated public func blur(radius: CGFloat) -> some ChartContent {
        _cMod { $0.desfoque = radius }
    }

    nonisolated public func shadow(color: Color = Color(.sRGBLinear, white: 0, opacity: 0.33), radius: CGFloat, x: CGFloat = 0, y: CGFloat = 0) -> some ChartContent {
        _cMod { $0.sombra = (cor: color, raio: radius, x: x, y: y) }
    }

    nonisolated public func zIndex(_ value: Double) -> some ChartContent {
        _cMod { $0.zIndice = value }
    }
}

// MARK: - símbolos

/// A forma do símbolo de uma marca de ponto ou de uma legenda.
@available(macOS 13.0, iOS 16.0, *)
public protocol ChartSymbolShape: Shape {
    /// a parte do quadrado unitário que a forma ocupa visualmente (para igualar o peso visual dos símbolos)
    var perceptualUnitRect: CGRect { get }
}

/// O contorno de uma forma de símbolo.
internal struct _CSimboloContorno<S: InsettableShape & ChartSymbolShape>: ChartSymbolShape {
    var forma: S
    var estilo: StrokeStyle

    func path(in rect: CGRect) -> Path {
        forma.inset(by: estilo.lineWidth / 2).path(in: rect).strokedPath(estilo)
    }

    var perceptualUnitRect: CGRect { forma.perceptualUnitRect }
}

@available(macOS 13.0, iOS 16.0, *)
extension ChartSymbolShape where Self: InsettableShape {
    public func strokeBorder(lineWidth: CGFloat = 1) -> some ChartSymbolShape {
        _CSimboloContorno(forma: self, estilo: StrokeStyle(lineWidth: lineWidth))
    }

    public func strokeBorder(style: StrokeStyle) -> some ChartSymbolShape {
        _CSimboloContorno(forma: self, estilo: style)
    }
}

@available(macOS 13.0, iOS 16.0, *)
@frozen public struct AnyChartSymbolShape: ChartSymbolShape {
    internal let storage: any ChartSymbolShape

    nonisolated public init(_ content: any ChartSymbolShape) {
        self.storage = content
    }

    nonisolated public func path(in rect: CGRect) -> Path {
        storage.path(in: rect)
    }

    public var perceptualUnitRect: CGRect {
        storage.perceptualUnitRect
    }

    public typealias AnimatableData = EmptyAnimatableData
    public typealias Body = _ShapeView<AnyChartSymbolShape, ForegroundStyle>
}

extension AnyChartSymbolShape: @unchecked Sendable {}

@available(macOS 13.0, iOS 16.0, *)
extension Circle: ChartSymbolShape {
    public var perceptualUnitRect: CGRect {
        CGRect(x: 0, y: 0, width: 1, height: 1)
    }
}

/// Os símbolos padrão do Charts.
@available(macOS 13.0, iOS 16.0, *)
public struct BasicChartSymbolShape: ChartSymbolShape {
    internal enum _Tipo { case circulo, quadrado, triangulo, losango, pentagono, mais, xis, asterisco }
    internal let _tipo: _Tipo
    /// largura do traço quando é só o contorno
    internal let _contorno: CGFloat?

    internal init(_ tipo: _Tipo, contorno: CGFloat? = nil) {
        self._tipo = tipo
        self._contorno = contorno
    }

    private func _poligono(_ n: Int, _ r: CGRect, giro: Double) -> Path {
        var p = Path()
        let c = CGPoint(x: r.midX, y: r.midY)
        let raio = min(r.width, r.height) / 2
        for i in 0..<n {
            let a = giro + Double(i) * 2 * Double.pi / Double(n)
            let pt = CGPoint(x: c.x + raio * CGFloat(cos(a)), y: c.y + raio * CGFloat(sin(a)))
            if i == 0 { p.move(to: pt) } else { p.addLine(to: pt) }
        }
        p.closeSubpath()
        return p
    }

    private func _cheio(in rect: CGRect) -> Path {
        let m = min(rect.width, rect.height)
        let q = CGRect(x: rect.midX - m / 2, y: rect.midY - m / 2, width: m, height: m)
        switch _tipo {
        case .circulo:
            return Path(ellipseIn: q)
        case .quadrado:
            return Path(q.insetBy(dx: m * 0.1, dy: m * 0.1))
        case .triangulo:
            return _poligono(3, q, giro: -Double.pi / 2)
        case .losango:
            return _poligono(4, q, giro: -Double.pi / 2)
        case .pentagono:
            return _poligono(5, q, giro: -Double.pi / 2)
        case .mais, .xis, .asterisco:
            // traços de espessura m/5 cruzando o centro
            var p = Path()
            let e = m / 5
            let angulos: [Double]
            switch _tipo {
            case .mais: angulos = [0, Double.pi / 2]
            case .xis: angulos = [Double.pi / 4, 3 * Double.pi / 4]
            default: angulos = [Double.pi / 2, Double.pi / 2 + Double.pi / 3, Double.pi / 2 + 2 * Double.pi / 3]
            }
            for a in angulos {
                var l = Path()
                l.move(to: CGPoint(x: q.midX - m / 2 * CGFloat(cos(a)), y: q.midY - m / 2 * CGFloat(sin(a))))
                l.addLine(to: CGPoint(x: q.midX + m / 2 * CGFloat(cos(a)), y: q.midY + m / 2 * CGFloat(sin(a))))
                p.addPath(l.strokedPath(StrokeStyle(lineWidth: e, lineCap: .butt)))
            }
            return p
        }
    }

    nonisolated public func path(in rect: CGRect) -> Path {
        let p = _cheio(in: rect)
        if let w = _contorno {
            switch _tipo {
            case .mais, .xis, .asterisco: return p
            default: return _cheio(in: rect.insetBy(dx: w / 2, dy: w / 2)).strokedPath(StrokeStyle(lineWidth: w))
            }
        }
        return p
    }

    public var perceptualUnitRect: CGRect {
        switch _tipo {
        case .circulo: return CGRect(x: 0, y: 0, width: 1, height: 1)
        case .quadrado: return CGRect(x: 0.1, y: 0.1, width: 0.8, height: 0.8)
        case .triangulo: return CGRect(x: 0.07, y: 0, width: 0.86, height: 0.75)
        case .losango: return CGRect(x: 0, y: 0, width: 1, height: 1)
        case .pentagono: return CGRect(x: 0.02, y: 0, width: 0.96, height: 0.9)
        case .mais, .xis, .asterisco: return CGRect(x: 0, y: 0, width: 1, height: 1)
        }
    }

    public func strokeBorder(lineWidth: CGFloat = 1) -> some ChartSymbolShape {
        BasicChartSymbolShape(_tipo, contorno: lineWidth)
    }

    public typealias AnimatableData = EmptyAnimatableData
    public typealias Body = _ShapeView<BasicChartSymbolShape, ForegroundStyle>
}

@available(macOS 13.0, iOS 16.0, *)
extension ChartSymbolShape where Self == BasicChartSymbolShape {
    public static var circle: BasicChartSymbolShape { BasicChartSymbolShape(.circulo) }
    public static var square: BasicChartSymbolShape { BasicChartSymbolShape(.quadrado) }
    public static var triangle: BasicChartSymbolShape { BasicChartSymbolShape(.triangulo) }
    public static var diamond: BasicChartSymbolShape { BasicChartSymbolShape(.losango) }
    public static var pentagon: BasicChartSymbolShape { BasicChartSymbolShape(.pentagono) }
    public static var plus: BasicChartSymbolShape { BasicChartSymbolShape(.mais) }
    public static var cross: BasicChartSymbolShape { BasicChartSymbolShape(.xis) }
    public static var asterisk: BasicChartSymbolShape { BasicChartSymbolShape(.asterisco) }
}

/// A ordem dos símbolos da escala automática.
internal let _cSimbolosPadrao: [BasicChartSymbolShape] = [.circle, .square, .triangle, .diamond, .pentagon, .plus, .cross, .asterisk]
