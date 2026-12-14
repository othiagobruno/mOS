// mOS — Charts.framework (macOS 15+): os plots vetorizados (AreaPlot, BarPlot, LinePlot, PointPlot, RectanglePlot,
// RulePlot, SectorPlot sobre uma coleção), os plots de função (LinePlot e AreaPlot com function:) e os modificadores de
// VectorizedChartContent, que leem um valor de cada elemento por KeyPath. Cada elemento dos dados vira um _CMarca
// igual ao da marca correspondente; os modificadores por elemento ajustam o estado dele (ChartsOnda7Conteudo.swift).
public import Foundation
public import OpenSwiftUI   // o SwiftUI do mOS; o ABI name do módulo é "SwiftUI"
public import CoreGraphics

/// Um elemento dos dados vira uma marca.
internal func _cColetarVetor<D: RandomAccessCollection>(_ dados: D, _ fazer: (D.Element) -> _CMarca, _ inputs: _ChartContentCollectInputs) {
    for e in dados {
        inputs._coletor.acrescentar(fazer(e), _cEstadoDoElemento(inputs._estado, e))
    }
}

/// O conteúdo primitivo por trás do body dos plots vetorizados não primitivos.
internal struct _CMarcasVetor<Data: RandomAccessCollection>: ChartContent {
    var dados: Data
    var fazer: (Data.Element) -> _CMarca

    var body: Never { fatalError("_CMarcasVetor é primitivo") }

    static func _collectChartContent(content: _CMarcasVetor<Data>, inputs: _ChartContentCollectInputs) -> _ChartContentCollectOutputs {
        _cColetarVetor(content.dados, content.fazer, inputs)
        return _ChartContentCollectOutputs()
    }
}

private func _cDim<E>(_ d: MarkDimensions<E>, _ e: E) -> MarkDimension { d._resolver(e) }

// MARK: - AreaPlot

@available(macOS 15.0, iOS 18.0, *)
public struct AreaPlot<Content> {
    internal var _conteudo: Content
}

@available(macOS 15.0, iOS 18.0, *)
extension AreaPlot: ChartContent where Content: ChartContent {
    public var body: some ChartContent { _conteudo }
}

@available(macOS 15.0, iOS 18.0, *)
extension AreaPlot: VectorizedChartContent where Content: VectorizedChartContent {
    public typealias DataElement = Content.DataElement
}

@available(macOS 15.0, iOS 18.0, *)
extension AreaPlot: @unchecked Sendable {}

@available(macOS 15.0, iOS 18.0, *)
extension AreaPlot {
    nonisolated public init<Data>(_ data: Data, x: PlottableProjection<AreaPlot<Content>.DataElement, some Plottable>, y: PlottableProjection<AreaPlot<Content>.DataElement, some Plottable>, stacking: MarkStackingMethod = .standard) where Content == VectorizedAreaPlotContent<Data>, Data: RandomAccessCollection {
        _conteudo = VectorizedAreaPlotContent(_dados: data) { e in
            var m = _CMarca(.area); m.x = x._canal(e); m.y = y._canal(e); m.empilhamento = stacking; return m
        }
    }

    nonisolated public init<Data, X>(_ data: Data, xStart: PlottableProjection<AreaPlot<Content>.DataElement, X>, xEnd: PlottableProjection<AreaPlot<Content>.DataElement, X>, y: PlottableProjection<AreaPlot<Content>.DataElement, some Plottable>) where Content == VectorizedAreaPlotContent<Data>, Data: RandomAccessCollection, X: Plottable {
        _conteudo = VectorizedAreaPlotContent(_dados: data) { e in
            var m = _CMarca(.area); m.x = xStart._canal(e); m.x2 = xEnd._canal(e); m.y = y._canal(e); m.empilhamento = .unstacked; return m
        }
    }

    nonisolated public init<Data, Y>(_ data: Data, x: PlottableProjection<AreaPlot<Content>.DataElement, some Plottable>, yStart: PlottableProjection<AreaPlot<Content>.DataElement, Y>, yEnd: PlottableProjection<AreaPlot<Content>.DataElement, Y>) where Content == VectorizedAreaPlotContent<Data>, Data: RandomAccessCollection, Y: Plottable {
        _conteudo = VectorizedAreaPlotContent(_dados: data) { e in
            var m = _CMarca(.area); m.x = x._canal(e); m.y = yStart._canal(e); m.y2 = yEnd._canal(e); m.empilhamento = .unstacked; return m
        }
    }

    nonisolated public init<Data>(_ data: Data, x: PlottableProjection<AreaPlot<Content>.DataElement, some Plottable>, y: PlottableProjection<AreaPlot<Content>.DataElement, some Plottable>, series: PlottableProjection<AreaPlot<Content>.DataElement, some Plottable>, stacking: MarkStackingMethod = .standard) where Content == VectorizedAreaPlotContent<Data>, Data: RandomAccessCollection {
        _conteudo = VectorizedAreaPlotContent(_dados: data) { e in
            var m = _CMarca(.area); m.x = x._canal(e); m.y = y._canal(e); m.serie = series._canal(e).valor; m.empilhamento = stacking; return m
        }
    }

    nonisolated public init<Data, X>(_ data: Data, xStart: PlottableProjection<AreaPlot<Content>.DataElement, X>, xEnd: PlottableProjection<AreaPlot<Content>.DataElement, X>, y: PlottableProjection<AreaPlot<Content>.DataElement, some Plottable>, series: PlottableProjection<AreaPlot<Content>.DataElement, some Plottable>) where Content == VectorizedAreaPlotContent<Data>, Data: RandomAccessCollection, X: Plottable {
        _conteudo = VectorizedAreaPlotContent(_dados: data) { e in
            var m = _CMarca(.area); m.x = xStart._canal(e); m.x2 = xEnd._canal(e); m.y = y._canal(e); m.serie = series._canal(e).valor; m.empilhamento = .unstacked; return m
        }
    }

    nonisolated public init<Data, Y>(_ data: Data, x: PlottableProjection<AreaPlot<Content>.DataElement, some Plottable>, yStart: PlottableProjection<AreaPlot<Content>.DataElement, Y>, yEnd: PlottableProjection<AreaPlot<Content>.DataElement, Y>, series: PlottableProjection<AreaPlot<Content>.DataElement, some Plottable>) where Content == VectorizedAreaPlotContent<Data>, Data: RandomAccessCollection, Y: Plottable {
        _conteudo = VectorizedAreaPlotContent(_dados: data) { e in
            var m = _CMarca(.area); m.x = x._canal(e); m.y = yStart._canal(e); m.y2 = yEnd._canal(e); m.serie = series._canal(e).valor; m.empilhamento = .unstacked; return m
        }
    }
}

@available(macOS 15.0, iOS 18.0, *)
extension AreaPlot where Content == FunctionAreaPlotContent {
    nonisolated public init(x: Text, yStart: Text, yEnd: Text, domain: ClosedRange<Double>? = nil, function: @escaping @Sendable (Double) -> (yStart: Double, yEnd: Double)) {
        var m = _CMarca(.area)
        m.funcaoFaixa = function; m.dominioFuncao = domain; m.empilhamento = .unstacked
        _conteudo = FunctionAreaPlotContent(_m: m)
    }

    nonisolated public init(x: LocalizedStringKey, yStart: LocalizedStringKey, yEnd: LocalizedStringKey, domain: ClosedRange<Double>? = nil, function: @escaping @Sendable (Double) -> (yStart: Double, yEnd: Double)) {
        self.init(x: Text(x), yStart: Text(yStart), yEnd: Text(yEnd), domain: domain, function: function)
    }

    @_disfavoredOverload @_alwaysEmitIntoClient nonisolated public init(x: LocalizedStringResource, yStart: LocalizedStringResource, yEnd: LocalizedStringResource, domain: ClosedRange<Double>? = nil, function: @escaping @Sendable (Double) -> (yStart: Double, yEnd: Double)) {
        self.init(x: Text(x), yStart: Text(yStart), yEnd: Text(yEnd), domain: domain, function: function)
    }

    @_disfavoredOverload nonisolated public init<S1, S2, S3>(x: S1, yStart: S2, yEnd: S3, domain: ClosedRange<Double>? = nil, function: @escaping @Sendable (Double) -> (yStart: Double, yEnd: Double)) where S1: StringProtocol, S2: StringProtocol, S3: StringProtocol {
        self.init(x: Text(x), yStart: Text(yStart), yEnd: Text(yEnd), domain: domain, function: function)
    }

    nonisolated public init(x: Text, y: Text, domain: ClosedRange<Double>? = nil, function: @escaping @Sendable (Double) -> Double) {
        var m = _CMarca(.area)
        m.funcaoY = function; m.dominioFuncao = domain; m.empilhamento = .unstacked
        _conteudo = FunctionAreaPlotContent(_m: m)
    }

    nonisolated public init(x: LocalizedStringKey, y: LocalizedStringKey, domain: ClosedRange<Double>? = nil, function: @escaping @Sendable (Double) -> Double) {
        self.init(x: Text(x), y: Text(y), domain: domain, function: function)
    }

    @_disfavoredOverload @_alwaysEmitIntoClient nonisolated public init(x: LocalizedStringResource, y: LocalizedStringResource, domain: ClosedRange<Double>? = nil, function: @escaping @Sendable (Double) -> Double) {
        self.init(x: Text(x), y: Text(y), domain: domain, function: function)
    }

    @_disfavoredOverload nonisolated public init<S1, S2>(x: S1, y: S2, domain: ClosedRange<Double>? = nil, function: @escaping @Sendable (Double) -> Double) where S1: StringProtocol, S2: StringProtocol {
        self.init(x: Text(x), y: Text(y), domain: domain, function: function)
    }
}

@available(macOS 15.0, iOS 18.0, *)
public struct FunctionAreaPlotContent {
    internal var _m: _CMarca

    public static func _layoutChartContent(_ content: FunctionAreaPlotContent, _ inputs: _ChartContentLayoutInputs) {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
    }

    public static func _renderChartContent(_ content: FunctionAreaPlotContent, _ inputs: _ChartContentRenderInputs) -> _ChartContentRenderOutputs {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
        return _ChartContentRenderOutputs()
    }

    public static func _collectChartContent(content: FunctionAreaPlotContent, inputs: _ChartContentCollectInputs) -> _ChartContentCollectOutputs {
        inputs._coletor.acrescentar(content._m, inputs._estado)
        return _ChartContentCollectOutputs()
    }

    public typealias Body = Never
}

@available(macOS 15.0, iOS 18.0, *)
extension FunctionAreaPlotContent: ChartContent {
    public var body: Never { fatalError("FunctionAreaPlotContent é primitivo") }
}

@available(macOS 15.0, iOS 18.0, *)
extension FunctionAreaPlotContent: @unchecked Sendable {}

@available(macOS 15.0, iOS 18.0, *)
public struct VectorizedAreaPlotContent<Data>: VectorizedChartContent where Data: RandomAccessCollection {
    public typealias DataElement = Data.Element
    internal var _dados: Data
    internal var _fazer: (Data.Element) -> _CMarca

    internal init(_dados: Data, _fazer: @escaping (Data.Element) -> _CMarca) {
        self._dados = _dados
        self._fazer = _fazer
    }

    public var body: some ChartContent {
        _CMarcasVetor(dados: _dados, fazer: _fazer)
    }
}

@available(macOS 15.0, iOS 18.0, *)
extension VectorizedAreaPlotContent: @unchecked Sendable {}

// MARK: - BarPlot

@available(macOS 15.0, iOS 18.0, *)
public struct BarPlot<Content> {
    internal var _conteudo: Content
}

@available(macOS 15.0, iOS 18.0, *)
extension BarPlot: ChartContent where Content: ChartContent {
    public var body: some ChartContent { _conteudo }
}

@available(macOS 15.0, iOS 18.0, *)
extension BarPlot: VectorizedChartContent where Content: VectorizedChartContent {
    public typealias DataElement = Content.DataElement
}

@available(macOS 15.0, iOS 18.0, *)
extension BarPlot: @unchecked Sendable {}

@available(macOS 15.0, iOS 18.0, *)
extension BarPlot {
    nonisolated public init<Data>(_ data: Data, x: PlottableProjection<BarPlot<Content>.DataElement, some Plottable>, y: PlottableProjection<BarPlot<Content>.DataElement, some Plottable>, width: MarkDimensions<BarPlot<Content>.DataElement> = .automatic, height: MarkDimensions<BarPlot<Content>.DataElement> = .automatic, stacking: MarkStackingMethod = .standard) where Content == VectorizedBarPlotContent<Data>, Data: RandomAccessCollection {
        _conteudo = VectorizedBarPlotContent(_dados: data) { e in
            var m = _CMarca(.barra); m.x = x._canal(e); m.y = y._canal(e)
            m.largura = _cDim(width, e); m.altura = _cDim(height, e); m.empilhamento = stacking; return m
        }
    }

    nonisolated public init<Data, X>(_ data: Data, xStart: PlottableProjection<BarPlot<Content>.DataElement, X>, xEnd: PlottableProjection<BarPlot<Content>.DataElement, X>, y: PlottableProjection<BarPlot<Content>.DataElement, some Plottable>, height: MarkDimensions<BarPlot<Content>.DataElement> = .automatic) where Content == VectorizedBarPlotContent<Data>, Data: RandomAccessCollection, X: Plottable {
        _conteudo = VectorizedBarPlotContent(_dados: data) { e in
            var m = _CMarca(.barra); m.x = xStart._canal(e); m.x2 = xEnd._canal(e); m.y = y._canal(e)
            m.altura = _cDim(height, e); m.empilhamento = .unstacked; return m
        }
    }

    nonisolated public init<Data, Y>(_ data: Data, x: PlottableProjection<BarPlot<Content>.DataElement, some Plottable>, yStart: PlottableProjection<BarPlot<Content>.DataElement, Y>, yEnd: PlottableProjection<BarPlot<Content>.DataElement, Y>, width: MarkDimensions<BarPlot<Content>.DataElement> = .automatic) where Content == VectorizedBarPlotContent<Data>, Data: RandomAccessCollection, Y: Plottable {
        _conteudo = VectorizedBarPlotContent(_dados: data) { e in
            var m = _CMarca(.barra); m.x = x._canal(e); m.y = yStart._canal(e); m.y2 = yEnd._canal(e)
            m.largura = _cDim(width, e); m.empilhamento = .unstacked; return m
        }
    }

    nonisolated public init<Data>(_ data: Data, x: PlottableProjection<BarPlot<Content>.DataElement, some Plottable>, yStart: CGFloat? = nil, yEnd: CGFloat? = nil, width: MarkDimensions<BarPlot<Content>.DataElement> = .automatic, stacking: MarkStackingMethod = .standard) where Content == VectorizedBarPlotContent<Data>, Data: RandomAccessCollection {
        _conteudo = VectorizedBarPlotContent(_dados: data) { e in
            var m = _CMarca(.barra); m.x = x._canal(e); m.y = .de(yStart); m.y2 = .de(yEnd)
            m.largura = _cDim(width, e); m.empilhamento = stacking; return m
        }
    }

    nonisolated public init<Data>(_ data: Data, xStart: CGFloat? = nil, xEnd: CGFloat? = nil, y: PlottableProjection<BarPlot<Content>.DataElement, some Plottable>, height: MarkDimensions<BarPlot<Content>.DataElement> = .automatic, stacking: MarkStackingMethod = .standard) where Content == VectorizedBarPlotContent<Data>, Data: RandomAccessCollection {
        _conteudo = VectorizedBarPlotContent(_dados: data) { e in
            var m = _CMarca(.barra); m.x = .de(xStart); m.x2 = .de(xEnd); m.y = y._canal(e)
            m.altura = _cDim(height, e); m.empilhamento = stacking; return m
        }
    }

    nonisolated public init<Data, X>(_ data: Data, xStart: PlottableProjection<BarPlot<Content>.DataElement, X>, xEnd: PlottableProjection<BarPlot<Content>.DataElement, X>, yStart: CGFloat? = nil, yEnd: CGFloat? = nil) where Content == VectorizedBarPlotContent<Data>, Data: RandomAccessCollection, X: Plottable {
        _conteudo = VectorizedBarPlotContent(_dados: data) { e in
            var m = _CMarca(.barra); m.x = xStart._canal(e); m.x2 = xEnd._canal(e); m.y = .de(yStart); m.y2 = .de(yEnd)
            m.empilhamento = .unstacked; return m
        }
    }

    nonisolated public init<Data, Y>(_ data: Data, xStart: CGFloat? = nil, xEnd: CGFloat? = nil, yStart: PlottableProjection<BarPlot<Content>.DataElement, Y>, yEnd: PlottableProjection<BarPlot<Content>.DataElement, Y>) where Content == VectorizedBarPlotContent<Data>, Data: RandomAccessCollection, Y: Plottable {
        _conteudo = VectorizedBarPlotContent(_dados: data) { e in
            var m = _CMarca(.barra); m.x = .de(xStart); m.x2 = .de(xEnd); m.y = yStart._canal(e); m.y2 = yEnd._canal(e)
            m.empilhamento = .unstacked; return m
        }
    }

    nonisolated public init<Data>(_ data: Data, x: PlottableProjection<BarPlot<Content>.DataElement, some Plottable>, yStart: KeyPath<BarPlot<Content>.DataElement, CGFloat>, yEnd: KeyPath<BarPlot<Content>.DataElement, CGFloat>, width: MarkDimensions<BarPlot<Content>.DataElement> = .automatic, stacking: MarkStackingMethod = .standard) where Content == VectorizedBarPlotContent<Data>, Data: RandomAccessCollection {
        _conteudo = VectorizedBarPlotContent(_dados: data) { e in
            var m = _CMarca(.barra); m.x = x._canal(e); m.y = .pixel(e[keyPath: yStart]); m.y2 = .pixel(e[keyPath: yEnd])
            m.largura = _cDim(width, e); m.empilhamento = stacking; return m
        }
    }

    nonisolated public init<Data>(_ data: Data, xStart: KeyPath<BarPlot<Content>.DataElement, CGFloat>, xEnd: KeyPath<BarPlot<Content>.DataElement, CGFloat>, y: PlottableProjection<BarPlot<Content>.DataElement, some Plottable>, height: MarkDimensions<BarPlot<Content>.DataElement> = .automatic, stacking: MarkStackingMethod = .standard) where Content == VectorizedBarPlotContent<Data>, Data: RandomAccessCollection {
        _conteudo = VectorizedBarPlotContent(_dados: data) { e in
            var m = _CMarca(.barra); m.x = .pixel(e[keyPath: xStart]); m.x2 = .pixel(e[keyPath: xEnd]); m.y = y._canal(e)
            m.altura = _cDim(height, e); m.empilhamento = stacking; return m
        }
    }

    nonisolated public init<Data, X>(_ data: Data, xStart: PlottableProjection<BarPlot<Content>.DataElement, X>, xEnd: PlottableProjection<BarPlot<Content>.DataElement, X>, yStart: KeyPath<BarPlot<Content>.DataElement, CGFloat>, yEnd: KeyPath<BarPlot<Content>.DataElement, CGFloat>) where Content == VectorizedBarPlotContent<Data>, Data: RandomAccessCollection, X: Plottable {
        _conteudo = VectorizedBarPlotContent(_dados: data) { e in
            var m = _CMarca(.barra); m.x = xStart._canal(e); m.x2 = xEnd._canal(e)
            m.y = .pixel(e[keyPath: yStart]); m.y2 = .pixel(e[keyPath: yEnd]); m.empilhamento = .unstacked; return m
        }
    }

    nonisolated public init<Data, Y>(_ data: Data, xStart: KeyPath<BarPlot<Content>.DataElement, CGFloat>, xEnd: KeyPath<BarPlot<Content>.DataElement, CGFloat>, yStart: PlottableProjection<BarPlot<Content>.DataElement, Y>, yEnd: PlottableProjection<BarPlot<Content>.DataElement, Y>) where Content == VectorizedBarPlotContent<Data>, Data: RandomAccessCollection, Y: Plottable {
        _conteudo = VectorizedBarPlotContent(_dados: data) { e in
            var m = _CMarca(.barra); m.x = .pixel(e[keyPath: xStart]); m.x2 = .pixel(e[keyPath: xEnd])
            m.y = yStart._canal(e); m.y2 = yEnd._canal(e); m.empilhamento = .unstacked; return m
        }
    }
}

@available(macOS 15.0, iOS 18.0, *)
public struct VectorizedBarPlotContent<Data>: VectorizedChartContent where Data: RandomAccessCollection {
    public typealias DataElement = Data.Element
    internal var _dados: Data
    internal var _fazer: (Data.Element) -> _CMarca

    internal init(_dados: Data, _fazer: @escaping (Data.Element) -> _CMarca) {
        self._dados = _dados
        self._fazer = _fazer
    }

    public var body: some ChartContent {
        _CMarcasVetor(dados: _dados, fazer: _fazer)
    }
}

@available(macOS 15.0, iOS 18.0, *)
extension VectorizedBarPlotContent: @unchecked Sendable {}

// MARK: - LinePlot

@available(macOS 15.0, iOS 18.0, *)
public struct LinePlot<Content> {
    internal var _conteudo: Content
}

@available(macOS 15.0, iOS 18.0, *)
extension LinePlot: ChartContent where Content: ChartContent {
    public var body: some ChartContent { _conteudo }
}

@available(macOS 15.0, iOS 18.0, *)
extension LinePlot: VectorizedChartContent where Content: VectorizedChartContent {
    public typealias DataElement = Content.DataElement
}

@available(macOS 15.0, iOS 18.0, *)
extension LinePlot: @unchecked Sendable {}

@available(macOS 15.0, iOS 18.0, *)
extension LinePlot {
    nonisolated public init<Data>(_ data: Data, x: PlottableProjection<LinePlot<Content>.DataElement, some Plottable>, y: PlottableProjection<LinePlot<Content>.DataElement, some Plottable>) where Content == VectorizedLinePlotContent<Data>, Data: RandomAccessCollection {
        _conteudo = VectorizedLinePlotContent(_dados: data) { e in
            var m = _CMarca(.linha); m.x = x._canal(e); m.y = y._canal(e); return m
        }
    }

    nonisolated public init<Data>(_ data: Data, x: PlottableProjection<LinePlot<Content>.DataElement, some Plottable>, y: PlottableProjection<LinePlot<Content>.DataElement, some Plottable>, series: PlottableProjection<LinePlot<Content>.DataElement, some Plottable>) where Content == VectorizedLinePlotContent<Data>, Data: RandomAccessCollection {
        _conteudo = VectorizedLinePlotContent(_dados: data) { e in
            var m = _CMarca(.linha); m.x = x._canal(e); m.y = y._canal(e); m.serie = series._canal(e).valor; return m
        }
    }
}

@available(macOS 15.0, iOS 18.0, *)
extension LinePlot where Content == FunctionLinePlotContent {
    nonisolated public init(x: Text, y: Text, domain: ClosedRange<Double>? = nil, function: @escaping @Sendable (Double) -> Double) {
        var m = _CMarca(.linha)
        m.funcaoY = function; m.dominioFuncao = domain
        _conteudo = FunctionLinePlotContent(_m: m)
    }

    nonisolated public init(x: LocalizedStringKey, y: LocalizedStringKey, domain: ClosedRange<Double>? = nil, function: @escaping @Sendable (Double) -> Double) {
        self.init(x: Text(x), y: Text(y), domain: domain, function: function)
    }

    @_disfavoredOverload @_alwaysEmitIntoClient nonisolated public init(x: LocalizedStringResource, y: LocalizedStringResource, domain: ClosedRange<Double>? = nil, function: @escaping @Sendable (Double) -> Double) {
        self.init(x: Text(x), y: Text(y), domain: domain, function: function)
    }

    @_disfavoredOverload nonisolated public init<S1, S2>(x: S1, y: S2, domain: ClosedRange<Double>? = nil, function: @escaping @Sendable (Double) -> Double) where S1: StringProtocol, S2: StringProtocol {
        self.init(x: Text(x), y: Text(y), domain: domain, function: function)
    }

    /// curva paramétrica: t percorre o domínio
    nonisolated public init(x: Text, y: Text, t: Text, domain: ClosedRange<Double>, function: @escaping @Sendable (Double) -> (x: Double, y: Double)) {
        var m = _CMarca(.linha)
        m.funcaoXY = function; m.dominioFuncao = domain
        _conteudo = FunctionLinePlotContent(_m: m)
    }

    nonisolated public init(x: LocalizedStringKey, y: LocalizedStringKey, t: LocalizedStringKey, domain: ClosedRange<Double>, function: @escaping @Sendable (Double) -> (x: Double, y: Double)) {
        self.init(x: Text(x), y: Text(y), t: Text(t), domain: domain, function: function)
    }

    @_disfavoredOverload @_alwaysEmitIntoClient nonisolated public init(x: LocalizedStringResource, y: LocalizedStringResource, t: LocalizedStringResource, domain: ClosedRange<Double>, function: @escaping @Sendable (Double) -> (x: Double, y: Double)) {
        self.init(x: Text(x), y: Text(y), t: Text(t), domain: domain, function: function)
    }

    @_disfavoredOverload nonisolated public init<S1, S2, S3>(x: S1, y: S2, t: S3, domain: ClosedRange<Double>, function: @escaping @Sendable (Double) -> (x: Double, y: Double)) where S1: StringProtocol, S2: StringProtocol, S3: StringProtocol {
        self.init(x: Text(x), y: Text(y), t: Text(t), domain: domain, function: function)
    }
}

@available(macOS 15.0, iOS 18.0, *)
public struct FunctionLinePlotContent {
    internal var _m: _CMarca

    public static func _layoutChartContent(_ content: FunctionLinePlotContent, _ inputs: _ChartContentLayoutInputs) {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
    }

    public static func _renderChartContent(_ content: FunctionLinePlotContent, _ inputs: _ChartContentRenderInputs) -> _ChartContentRenderOutputs {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
        return _ChartContentRenderOutputs()
    }

    public typealias Body = Never
}

@available(macOS 15.0, iOS 18.0, *)
extension FunctionLinePlotContent {
    public static func _collectChartContent(content: FunctionLinePlotContent, inputs: _ChartContentCollectInputs) -> _ChartContentCollectOutputs {
        inputs._coletor.acrescentar(content._m, inputs._estado)
        return _ChartContentCollectOutputs()
    }
}

@available(macOS 15.0, iOS 18.0, *)
extension FunctionLinePlotContent: ChartContent {
    public var body: Never { fatalError("FunctionLinePlotContent é primitivo") }
}

@available(macOS 15.0, iOS 18.0, *)
extension FunctionLinePlotContent: @unchecked Sendable {}

@available(macOS 15.0, iOS 18.0, *)
public struct VectorizedLinePlotContent<Data>: VectorizedChartContent where Data: RandomAccessCollection {
    public typealias DataElement = Data.Element
    internal var _dados: Data
    internal var _fazer: (Data.Element) -> _CMarca

    internal init(_dados: Data, _fazer: @escaping (Data.Element) -> _CMarca) {
        self._dados = _dados
        self._fazer = _fazer
    }

    public var body: some ChartContent {
        _CMarcasVetor(dados: _dados, fazer: _fazer)
    }
}

@available(macOS 15.0, iOS 18.0, *)
extension VectorizedLinePlotContent: @unchecked Sendable {}

// MARK: - PointPlot

@available(macOS 15.0, iOS 18.0, *)
public struct PointPlot<Content> {
    internal var _conteudo: Content
}

@available(macOS 15.0, iOS 18.0, *)
extension PointPlot: ChartContent where Content: ChartContent {
    public var body: some ChartContent { _conteudo }
}

@available(macOS 15.0, iOS 18.0, *)
extension PointPlot: VectorizedChartContent where Content: VectorizedChartContent {
    public typealias DataElement = Content.DataElement
}

@available(macOS 15.0, iOS 18.0, *)
extension PointPlot: @unchecked Sendable {}

@available(macOS 15.0, iOS 18.0, *)
extension PointPlot {
    nonisolated public init<Data>(_ data: Data, x: PlottableProjection<PointPlot<Content>.DataElement, some Plottable>, y: PlottableProjection<PointPlot<Content>.DataElement, some Plottable>) where Content == VectorizedPointPlotContent<Data>, Data: RandomAccessCollection {
        _conteudo = VectorizedPointPlotContent(_dados: data) { e in
            var m = _CMarca(.ponto); m.x = x._canal(e); m.y = y._canal(e); return m
        }
    }

    nonisolated public init<Data>(_ data: Data, x: PlottableProjection<PointPlot<Content>.DataElement, some Plottable>, y: CGFloat? = nil) where Content == VectorizedPointPlotContent<Data>, Data: RandomAccessCollection {
        _conteudo = VectorizedPointPlotContent(_dados: data) { e in
            var m = _CMarca(.ponto); m.x = x._canal(e); m.y = .de(y); return m
        }
    }

    nonisolated public init<Data>(_ data: Data, x: PlottableProjection<PointPlot<Content>.DataElement, some Plottable>, y: KeyPath<PointPlot<Content>.DataElement, CGFloat>) where Content == VectorizedPointPlotContent<Data>, Data: RandomAccessCollection {
        _conteudo = VectorizedPointPlotContent(_dados: data) { e in
            var m = _CMarca(.ponto); m.x = x._canal(e); m.y = .pixel(e[keyPath: y]); return m
        }
    }

    nonisolated public init<Data>(_ data: Data, x: CGFloat? = nil, y: PlottableProjection<PointPlot<Content>.DataElement, some Plottable>) where Content == VectorizedPointPlotContent<Data>, Data: RandomAccessCollection {
        _conteudo = VectorizedPointPlotContent(_dados: data) { e in
            var m = _CMarca(.ponto); m.x = .de(x); m.y = y._canal(e); return m
        }
    }

    nonisolated public init<Data>(_ data: Data, x: KeyPath<Data.Element, CGFloat>, y: PlottableProjection<PointPlot<Content>.DataElement, some Plottable>) where Content == VectorizedPointPlotContent<Data>, Data: RandomAccessCollection {
        _conteudo = VectorizedPointPlotContent(_dados: data) { e in
            var m = _CMarca(.ponto); m.x = .pixel(e[keyPath: x]); m.y = y._canal(e); return m
        }
    }
}

@available(macOS 15.0, iOS 18.0, *)
public struct VectorizedPointPlotContent<Data>: VectorizedChartContent where Data: RandomAccessCollection {
    public typealias DataElement = Data.Element
    internal var _dados: Data
    internal var _fazer: (Data.Element) -> _CMarca

    internal init(_dados: Data, _fazer: @escaping (Data.Element) -> _CMarca) {
        self._dados = _dados
        self._fazer = _fazer
    }

    public static func _layoutChartContent(_ content: VectorizedPointPlotContent<Data>, _ inputs: _ChartContentLayoutInputs) {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
    }

    public static func _renderChartContent(_ content: VectorizedPointPlotContent<Data>, _ inputs: _ChartContentRenderInputs) -> _ChartContentRenderOutputs {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
        return _ChartContentRenderOutputs()
    }

    public static func _collectChartContent(content: VectorizedPointPlotContent<Data>, inputs: _ChartContentCollectInputs) -> _ChartContentCollectOutputs {
        _cColetarVetor(content._dados, content._fazer, inputs)
        return _ChartContentCollectOutputs()
    }

    public var body: Never { fatalError("VectorizedPointPlotContent é primitivo") }

    public typealias Body = Never
}

@available(macOS 15.0, iOS 18.0, *)
extension VectorizedPointPlotContent: @unchecked Sendable {}

// MARK: - RectanglePlot

@available(macOS 15.0, iOS 18.0, *)
public struct RectanglePlot<Content> {
    internal var _conteudo: Content
}

@available(macOS 15.0, iOS 18.0, *)
extension RectanglePlot: ChartContent where Content: ChartContent {
    public var body: some ChartContent { _conteudo }
}

@available(macOS 15.0, iOS 18.0, *)
extension RectanglePlot: VectorizedChartContent where Content: VectorizedChartContent {
    public typealias DataElement = Content.DataElement
}

@available(macOS 15.0, iOS 18.0, *)
extension RectanglePlot: @unchecked Sendable {}

@available(macOS 15.0, iOS 18.0, *)
extension RectanglePlot {
    nonisolated public init<Data>(_ data: Data, x: PlottableProjection<RectanglePlot<Content>.DataElement, some Plottable>, y: PlottableProjection<RectanglePlot<Content>.DataElement, some Plottable>, width: MarkDimensions<RectanglePlot<Content>.DataElement> = .automatic, height: MarkDimensions<RectanglePlot<Content>.DataElement> = .automatic) where Content == VectorizedRectanglePlotContent<Data>, Data: RandomAccessCollection {
        _conteudo = VectorizedRectanglePlotContent(_dados: data) { e in
            var m = _CMarca(.retangulo); m.x = x._canal(e); m.y = y._canal(e)
            m.largura = _cDim(width, e); m.altura = _cDim(height, e); return m
        }
    }

    nonisolated public init<Data, X>(_ data: Data, xStart: PlottableProjection<RectanglePlot<Content>.DataElement, X>, xEnd: PlottableProjection<RectanglePlot<Content>.DataElement, X>, y: PlottableProjection<RectanglePlot<Content>.DataElement, some Plottable>, height: MarkDimensions<RectanglePlot<Content>.DataElement> = .automatic) where Content == VectorizedRectanglePlotContent<Data>, Data: RandomAccessCollection, X: Plottable {
        _conteudo = VectorizedRectanglePlotContent(_dados: data) { e in
            var m = _CMarca(.retangulo); m.x = xStart._canal(e); m.x2 = xEnd._canal(e); m.y = y._canal(e)
            m.altura = _cDim(height, e); return m
        }
    }

    nonisolated public init<Data, Y>(_ data: Data, x: PlottableProjection<RectanglePlot<Content>.DataElement, some Plottable>, yStart: PlottableProjection<RectanglePlot<Content>.DataElement, Y>, yEnd: PlottableProjection<RectanglePlot<Content>.DataElement, Y>, width: MarkDimensions<RectanglePlot<Content>.DataElement> = .automatic) where Content == VectorizedRectanglePlotContent<Data>, Data: RandomAccessCollection, Y: Plottable {
        _conteudo = VectorizedRectanglePlotContent(_dados: data) { e in
            var m = _CMarca(.retangulo); m.x = x._canal(e); m.y = yStart._canal(e); m.y2 = yEnd._canal(e)
            m.largura = _cDim(width, e); return m
        }
    }

    nonisolated public init<Data, X, Y>(_ data: Data, xStart: PlottableProjection<RectanglePlot<Content>.DataElement, X>, xEnd: PlottableProjection<RectanglePlot<Content>.DataElement, X>, yStart: PlottableProjection<RectanglePlot<Content>.DataElement, Y>, yEnd: PlottableProjection<RectanglePlot<Content>.DataElement, Y>) where Content == VectorizedRectanglePlotContent<Data>, Data: RandomAccessCollection, X: Plottable, Y: Plottable {
        _conteudo = VectorizedRectanglePlotContent(_dados: data) { e in
            var m = _CMarca(.retangulo); m.x = xStart._canal(e); m.x2 = xEnd._canal(e); m.y = yStart._canal(e); m.y2 = yEnd._canal(e)
            return m
        }
    }

    nonisolated public init<Data>(_ data: Data, x: PlottableProjection<RectanglePlot<Content>.DataElement, some Plottable>, yStart: CGFloat? = nil, yEnd: CGFloat? = nil, width: MarkDimensions<RectanglePlot<Content>.DataElement> = .automatic) where Content == VectorizedRectanglePlotContent<Data>, Data: RandomAccessCollection {
        _conteudo = VectorizedRectanglePlotContent(_dados: data) { e in
            var m = _CMarca(.retangulo); m.x = x._canal(e); m.y = .de(yStart); m.y2 = .de(yEnd)
            m.largura = _cDim(width, e); return m
        }
    }

    nonisolated public init<Data>(_ data: Data, xStart: CGFloat? = nil, xEnd: CGFloat? = nil, y: PlottableProjection<RectanglePlot<Content>.DataElement, some Plottable>, height: MarkDimensions<RectanglePlot<Content>.DataElement> = .automatic) where Content == VectorizedRectanglePlotContent<Data>, Data: RandomAccessCollection {
        _conteudo = VectorizedRectanglePlotContent(_dados: data) { e in
            var m = _CMarca(.retangulo); m.x = .de(xStart); m.x2 = .de(xEnd); m.y = y._canal(e)
            m.altura = _cDim(height, e); return m
        }
    }

    nonisolated public init<Data, X>(_ data: Data, xStart: PlottableProjection<RectanglePlot<Content>.DataElement, X>, xEnd: PlottableProjection<RectanglePlot<Content>.DataElement, X>, yStart: CGFloat? = nil, yEnd: CGFloat? = nil) where Content == VectorizedRectanglePlotContent<Data>, Data: RandomAccessCollection, X: Plottable {
        _conteudo = VectorizedRectanglePlotContent(_dados: data) { e in
            var m = _CMarca(.retangulo); m.x = xStart._canal(e); m.x2 = xEnd._canal(e); m.y = .de(yStart); m.y2 = .de(yEnd)
            return m
        }
    }

    nonisolated public init<Data, Y>(_ data: Data, xStart: CGFloat? = nil, xEnd: CGFloat? = nil, yStart: PlottableProjection<RectanglePlot<Content>.DataElement, Y>, yEnd: PlottableProjection<RectanglePlot<Content>.DataElement, Y>) where Content == VectorizedRectanglePlotContent<Data>, Data: RandomAccessCollection, Y: Plottable {
        _conteudo = VectorizedRectanglePlotContent(_dados: data) { e in
            var m = _CMarca(.retangulo); m.x = .de(xStart); m.x2 = .de(xEnd); m.y = yStart._canal(e); m.y2 = yEnd._canal(e)
            return m
        }
    }

    nonisolated public init<Data>(_ data: Data, x: PlottableProjection<RectanglePlot<Content>.DataElement, some Plottable>, yStart: KeyPath<RectanglePlot<Content>.DataElement, CGFloat>, yEnd: KeyPath<RectanglePlot<Content>.DataElement, CGFloat>, width: MarkDimensions<RectanglePlot<Content>.DataElement> = .automatic) where Content == VectorizedRectanglePlotContent<Data>, Data: RandomAccessCollection {
        _conteudo = VectorizedRectanglePlotContent(_dados: data) { e in
            var m = _CMarca(.retangulo); m.x = x._canal(e); m.y = .pixel(e[keyPath: yStart]); m.y2 = .pixel(e[keyPath: yEnd])
            m.largura = _cDim(width, e); return m
        }
    }

    nonisolated public init<Data>(_ data: Data, xStart: KeyPath<RectanglePlot<Content>.DataElement, CGFloat>, xEnd: KeyPath<RectanglePlot<Content>.DataElement, CGFloat>, y: PlottableProjection<RectanglePlot<Content>.DataElement, some Plottable>, height: MarkDimensions<RectanglePlot<Content>.DataElement> = .automatic) where Content == VectorizedRectanglePlotContent<Data>, Data: RandomAccessCollection {
        _conteudo = VectorizedRectanglePlotContent(_dados: data) { e in
            var m = _CMarca(.retangulo); m.x = .pixel(e[keyPath: xStart]); m.x2 = .pixel(e[keyPath: xEnd]); m.y = y._canal(e)
            m.altura = _cDim(height, e); return m
        }
    }

    nonisolated public init<Data, X>(_ data: Data, xStart: PlottableProjection<RectanglePlot<Content>.DataElement, X>, xEnd: PlottableProjection<RectanglePlot<Content>.DataElement, X>, yStart: KeyPath<RectanglePlot<Content>.DataElement, CGFloat>, yEnd: KeyPath<RectanglePlot<Content>.DataElement, CGFloat>) where Content == VectorizedRectanglePlotContent<Data>, Data: RandomAccessCollection, X: Plottable {
        _conteudo = VectorizedRectanglePlotContent(_dados: data) { e in
            var m = _CMarca(.retangulo); m.x = xStart._canal(e); m.x2 = xEnd._canal(e)
            m.y = .pixel(e[keyPath: yStart]); m.y2 = .pixel(e[keyPath: yEnd]); return m
        }
    }

    nonisolated public init<Data, Y>(_ data: Data, xStart: KeyPath<RectanglePlot<Content>.DataElement, CGFloat>, xEnd: KeyPath<RectanglePlot<Content>.DataElement, CGFloat>, yStart: PlottableProjection<RectanglePlot<Content>.DataElement, Y>, yEnd: PlottableProjection<RectanglePlot<Content>.DataElement, Y>) where Content == VectorizedRectanglePlotContent<Data>, Data: RandomAccessCollection, Y: Plottable {
        _conteudo = VectorizedRectanglePlotContent(_dados: data) { e in
            var m = _CMarca(.retangulo); m.x = .pixel(e[keyPath: xStart]); m.x2 = .pixel(e[keyPath: xEnd])
            m.y = yStart._canal(e); m.y2 = yEnd._canal(e); return m
        }
    }

    nonisolated public init<Data>(_ data: Data, xStart: KeyPath<RectanglePlot<Content>.DataElement, CGFloat>, xEnd: KeyPath<RectanglePlot<Content>.DataElement, CGFloat>, yStart: KeyPath<RectanglePlot<Content>.DataElement, CGFloat>, yEnd: KeyPath<RectanglePlot<Content>.DataElement, CGFloat>) where Content == VectorizedRectanglePlotContent<Data>, Data: RandomAccessCollection {
        _conteudo = VectorizedRectanglePlotContent(_dados: data) { e in
            var m = _CMarca(.retangulo); m.x = .pixel(e[keyPath: xStart]); m.x2 = .pixel(e[keyPath: xEnd])
            m.y = .pixel(e[keyPath: yStart]); m.y2 = .pixel(e[keyPath: yEnd]); return m
        }
    }
}

@available(macOS 15.0, iOS 18.0, *)
public struct VectorizedRectanglePlotContent<Data>: VectorizedChartContent where Data: RandomAccessCollection {
    public typealias DataElement = Data.Element
    internal var _dados: Data
    internal var _fazer: (Data.Element) -> _CMarca

    internal init(_dados: Data, _fazer: @escaping (Data.Element) -> _CMarca) {
        self._dados = _dados
        self._fazer = _fazer
    }

    public static func _layoutChartContent(_ content: VectorizedRectanglePlotContent<Data>, _ inputs: _ChartContentLayoutInputs) {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
    }

    public static func _renderChartContent(_ content: VectorizedRectanglePlotContent<Data>, _ inputs: _ChartContentRenderInputs) -> _ChartContentRenderOutputs {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
        return _ChartContentRenderOutputs()
    }

    public static func _collectChartContent(content: VectorizedRectanglePlotContent<Data>, inputs: _ChartContentCollectInputs) -> _ChartContentCollectOutputs {
        _cColetarVetor(content._dados, content._fazer, inputs)
        return _ChartContentCollectOutputs()
    }

    public var body: Never { fatalError("VectorizedRectanglePlotContent é primitivo") }

    public typealias Body = Never
}

@available(macOS 15.0, iOS 18.0, *)
extension VectorizedRectanglePlotContent: @unchecked Sendable {}

// MARK: - RulePlot

@available(macOS 15.0, iOS 18.0, *)
public struct RulePlot<Content> {
    internal var _conteudo: Content
}

@available(macOS 15.0, iOS 18.0, *)
extension RulePlot: ChartContent where Content: ChartContent {
    public var body: some ChartContent { _conteudo }
}

@available(macOS 15.0, iOS 18.0, *)
extension RulePlot: VectorizedChartContent where Content: VectorizedChartContent {
    public typealias DataElement = Content.DataElement
}

@available(macOS 15.0, iOS 18.0, *)
extension RulePlot: @unchecked Sendable {}

@available(macOS 15.0, iOS 18.0, *)
extension RulePlot {
    nonisolated public init<Data, X>(_ data: Data, xStart: PlottableProjection<RulePlot<Content>.DataElement, X>, xEnd: PlottableProjection<RulePlot<Content>.DataElement, X>, y: PlottableProjection<RulePlot<Content>.DataElement, some Plottable>) where Content == VectorizedRulePlotContent<Data>, Data: RandomAccessCollection, X: Plottable {
        _conteudo = VectorizedRulePlotContent(_dados: data) { e in
            var m = _CMarca(.regra); m.x = xStart._canal(e); m.x2 = xEnd._canal(e); m.y = y._canal(e); return m
        }
    }

    nonisolated public init<Data, Y>(_ data: Data, x: PlottableProjection<RulePlot<Content>.DataElement, some Plottable>, yStart: PlottableProjection<RulePlot<Content>.DataElement, Y>, yEnd: PlottableProjection<RulePlot<Content>.DataElement, Y>) where Content == VectorizedRulePlotContent<Data>, Data: RandomAccessCollection, Y: Plottable {
        _conteudo = VectorizedRulePlotContent(_dados: data) { e in
            var m = _CMarca(.regra); m.x = x._canal(e); m.y = yStart._canal(e); m.y2 = yEnd._canal(e); return m
        }
    }

    nonisolated public init<Data>(_ data: Data, xStart: CGFloat? = nil, xEnd: CGFloat? = nil, y: PlottableProjection<RulePlot<Content>.DataElement, some Plottable>) where Content == VectorizedRulePlotContent<Data>, Data: RandomAccessCollection {
        _conteudo = VectorizedRulePlotContent(_dados: data) { e in
            var m = _CMarca(.regra); m.x = .de(xStart); m.x2 = .de(xEnd); m.y = y._canal(e); return m
        }
    }

    nonisolated public init<Data, X>(_ data: Data, xStart: PlottableProjection<RulePlot<Content>.DataElement, X>, xEnd: PlottableProjection<RulePlot<Content>.DataElement, X>, y: CGFloat? = nil) where Content == VectorizedRulePlotContent<Data>, Data: RandomAccessCollection, X: Plottable {
        _conteudo = VectorizedRulePlotContent(_dados: data) { e in
            var m = _CMarca(.regra); m.x = xStart._canal(e); m.x2 = xEnd._canal(e); m.y = .de(y); return m
        }
    }

    nonisolated public init<Data>(_ data: Data, x: PlottableProjection<RulePlot<Content>.DataElement, some Plottable>, yStart: CGFloat? = nil, yEnd: CGFloat? = nil) where Content == VectorizedRulePlotContent<Data>, Data: RandomAccessCollection {
        _conteudo = VectorizedRulePlotContent(_dados: data) { e in
            var m = _CMarca(.regra); m.x = x._canal(e); m.y = .de(yStart); m.y2 = .de(yEnd); return m
        }
    }

    nonisolated public init<Data, Y>(_ data: Data, x: CGFloat? = nil, yStart: PlottableProjection<RulePlot<Content>.DataElement, Y>, yEnd: PlottableProjection<RulePlot<Content>.DataElement, Y>) where Content == VectorizedRulePlotContent<Data>, Data: RandomAccessCollection, Y: Plottable {
        _conteudo = VectorizedRulePlotContent(_dados: data) { e in
            var m = _CMarca(.regra); m.x = .de(x); m.y = yStart._canal(e); m.y2 = yEnd._canal(e); return m
        }
    }

    nonisolated public init<Data>(_ data: Data, xStart: KeyPath<RulePlot<Content>.DataElement, CGFloat>, xEnd: KeyPath<RulePlot<Content>.DataElement, CGFloat>, y: PlottableProjection<RulePlot<Content>.DataElement, some Plottable>) where Content == VectorizedRulePlotContent<Data>, Data: RandomAccessCollection {
        _conteudo = VectorizedRulePlotContent(_dados: data) { e in
            var m = _CMarca(.regra); m.x = .pixel(e[keyPath: xStart]); m.x2 = .pixel(e[keyPath: xEnd]); m.y = y._canal(e); return m
        }
    }

    nonisolated public init<Data, X>(_ data: Data, xStart: PlottableProjection<RulePlot<Content>.DataElement, X>, xEnd: PlottableProjection<RulePlot<Content>.DataElement, X>, y: KeyPath<RulePlot<Content>.DataElement, CGFloat>) where Content == VectorizedRulePlotContent<Data>, Data: RandomAccessCollection, X: Plottable {
        _conteudo = VectorizedRulePlotContent(_dados: data) { e in
            var m = _CMarca(.regra); m.x = xStart._canal(e); m.x2 = xEnd._canal(e); m.y = .pixel(e[keyPath: y]); return m
        }
    }

    nonisolated public init<Data>(_ data: Data, x: PlottableProjection<RulePlot<Content>.DataElement, some Plottable>, yStart: KeyPath<RulePlot<Content>.DataElement, CGFloat>, yEnd: KeyPath<RulePlot<Content>.DataElement, CGFloat>) where Content == VectorizedRulePlotContent<Data>, Data: RandomAccessCollection {
        _conteudo = VectorizedRulePlotContent(_dados: data) { e in
            var m = _CMarca(.regra); m.x = x._canal(e); m.y = .pixel(e[keyPath: yStart]); m.y2 = .pixel(e[keyPath: yEnd]); return m
        }
    }

    nonisolated public init<Data, Y>(_ data: Data, x: KeyPath<RulePlot<Content>.DataElement, CGFloat>, yStart: PlottableProjection<RulePlot<Content>.DataElement, Y>, yEnd: PlottableProjection<RulePlot<Content>.DataElement, Y>) where Content == VectorizedRulePlotContent<Data>, Data: RandomAccessCollection, Y: Plottable {
        _conteudo = VectorizedRulePlotContent(_dados: data) { e in
            var m = _CMarca(.regra); m.x = .pixel(e[keyPath: x]); m.y = yStart._canal(e); m.y2 = yEnd._canal(e); return m
        }
    }
}

@available(macOS 15.0, iOS 18.0, *)
public struct VectorizedRulePlotContent<Data>: VectorizedChartContent where Data: RandomAccessCollection {
    public typealias DataElement = Data.Element
    internal var _dados: Data
    internal var _fazer: (Data.Element) -> _CMarca

    internal init(_dados: Data, _fazer: @escaping (Data.Element) -> _CMarca) {
        self._dados = _dados
        self._fazer = _fazer
    }

    public static func _layoutChartContent(_ content: VectorizedRulePlotContent<Data>, _ inputs: _ChartContentLayoutInputs) {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
    }

    public static func _renderChartContent(_ content: VectorizedRulePlotContent<Data>, _ inputs: _ChartContentRenderInputs) -> _ChartContentRenderOutputs {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
        return _ChartContentRenderOutputs()
    }

    public static func _collectChartContent(content: VectorizedRulePlotContent<Data>, inputs: _ChartContentCollectInputs) -> _ChartContentCollectOutputs {
        _cColetarVetor(content._dados, content._fazer, inputs)
        return _ChartContentCollectOutputs()
    }

    public var body: Never { fatalError("VectorizedRulePlotContent é primitivo") }

    public typealias Body = Never
}

@available(macOS 15.0, iOS 18.0, *)
extension VectorizedRulePlotContent: @unchecked Sendable {}

// MARK: - SectorPlot

@available(macOS 15.0, iOS 18.0, *)
public struct SectorPlot<Content> {
    internal var _conteudo: Content
}

@available(macOS 15.0, iOS 18.0, *)
extension SectorPlot: ChartContent where Content: ChartContent {
    public var body: some ChartContent { _conteudo }
}

@available(macOS 15.0, iOS 18.0, *)
extension SectorPlot: VectorizedChartContent where Content: VectorizedChartContent {
    public typealias DataElement = Content.DataElement
}

@available(macOS 15.0, iOS 18.0, *)
extension SectorPlot: @unchecked Sendable {}

@available(macOS 15.0, iOS 18.0, *)
extension SectorPlot {
    nonisolated public init<Data>(_ data: Data, angle: PlottableProjection<SectorPlot<Content>.DataElement, some Plottable>, innerRadius: MarkDimensions<SectorPlot<Content>.DataElement> = .automatic, outerRadius: MarkDimensions<SectorPlot<Content>.DataElement> = .automatic, angularInset: CGFloat? = nil) where Content == VectorizedSectorPlotContent<Data>, Data: RandomAccessCollection {
        _conteudo = VectorizedSectorPlotContent(_dados: data) { e in
            var m = _CMarca(.setor); m.angulo = angle._canal(e).valor
            m.raioInterno = _cDim(innerRadius, e); m.raioExterno = _cDim(outerRadius, e); m.insetAngular = angularInset; return m
        }
    }

    nonisolated public init<Data>(_ data: Data, angle: PlottableProjection<SectorPlot<Content>.DataElement, some Plottable>, innerRadius: MarkDimensions<SectorPlot<Content>.DataElement> = .automatic, outerRadius: MarkDimensions<SectorPlot<Content>.DataElement> = .automatic, angularInset: KeyPath<SectorPlot<Content>.DataElement, CGFloat>) where Content == VectorizedSectorPlotContent<Data>, Data: RandomAccessCollection {
        _conteudo = VectorizedSectorPlotContent(_dados: data) { e in
            var m = _CMarca(.setor); m.angulo = angle._canal(e).valor
            m.raioInterno = _cDim(innerRadius, e); m.raioExterno = _cDim(outerRadius, e); m.insetAngular = e[keyPath: angularInset]; return m
        }
    }
}

@available(macOS 15.0, iOS 18.0, *)
public struct VectorizedSectorPlotContent<Data>: VectorizedChartContent where Data: RandomAccessCollection {
    public typealias DataElement = Data.Element
    internal var _dados: Data
    internal var _fazer: (Data.Element) -> _CMarca

    internal init(_dados: Data, _fazer: @escaping (Data.Element) -> _CMarca) {
        self._dados = _dados
        self._fazer = _fazer
    }

    public var body: some ChartContent {
        _CMarcasVetor(dados: _dados, fazer: _fazer)
    }
}

@available(macOS 15.0, iOS 18.0, *)
extension VectorizedSectorPlotContent: @unchecked Sendable {}

// MARK: - modificadores de VectorizedChartContent

@available(macOS 15.0, iOS 18.0, *)
extension VectorizedChartContent {
    nonisolated public func accessibilityLabel(_ label: KeyPath<Self.DataElement, Text>) -> some VectorizedChartContent<Self.DataElement> {
        _porElemento { e, st in st.acessRotulo = e[keyPath: label] }
    }

    nonisolated public func accessibilityLabel(_ labelKey: KeyPath<Self.DataElement, LocalizedStringKey>) -> some VectorizedChartContent<Self.DataElement> {
        _porElemento { e, st in st.acessRotulo = Text(e[keyPath: labelKey]) }
    }

    nonisolated public func accessibilityLabel(_ label: KeyPath<Self.DataElement, some StringProtocol>) -> some VectorizedChartContent<Self.DataElement> {
        _porElemento { e, st in st.acessRotulo = Text(e[keyPath: label]) }
    }

    nonisolated public func accessibilityValue(_ valueDescription: KeyPath<Self.DataElement, Text>) -> some VectorizedChartContent<Self.DataElement> {
        _porElemento { e, st in st.acessValor = e[keyPath: valueDescription] }
    }

    nonisolated public func accessibilityValue(_ valueKey: KeyPath<Self.DataElement, LocalizedStringKey>) -> some VectorizedChartContent<Self.DataElement> {
        _porElemento { e, st in st.acessValor = Text(e[keyPath: valueKey]) }
    }

    nonisolated public func accessibilityValue(_ value: KeyPath<Self.DataElement, some StringProtocol>) -> some VectorizedChartContent<Self.DataElement> {
        _porElemento { e, st in st.acessValor = Text(e[keyPath: value]) }
    }

    nonisolated public func accessibilityIdentifier(_ identifier: KeyPath<Self.DataElement, String>) -> some VectorizedChartContent<Self.DataElement> {
        _porElemento { e, st in st.acessId = e[keyPath: identifier] }
    }

    nonisolated public func accessibilityHidden(_ hidden: KeyPath<Self.DataElement, Bool>) -> some VectorizedChartContent<Self.DataElement> {
        _porElemento { e, st in st.acessOculto = e[keyPath: hidden] }
    }

    nonisolated public func foregroundStyle(_ keyPath: KeyPath<Self.DataElement, some ShapeStyle>) -> some VectorizedChartContent<Self.DataElement> {
        _porElemento { e, st in st.estilo = AnyShapeStyle(e[keyPath: keyPath]) }
    }

    nonisolated public func foregroundStyle(by value: PlottableProjection<Self.DataElement, some Plottable>) -> some VectorizedChartContent<Self.DataElement> {
        _porElemento { e, st in st.estiloPor = value._canal(e).valor }
    }

    nonisolated public func position(by value: PlottableProjection<Self.DataElement, some Plottable>, axis: Axis? = nil, span: MarkDimension = .automatic) -> some VectorizedChartContent<Self.DataElement> {
        _porElemento { e, st in
            st.posicaoPor = value._canal(e).valor; st.posicaoEixo = axis; st.posicaoVao = span
        }
    }

    nonisolated public func opacity(_ keyPath: KeyPath<Self.DataElement, CGFloat>) -> some VectorizedChartContent<Self.DataElement> {
        _porElemento { e, st in st.opacidade *= Double(e[keyPath: keyPath]) }
    }

    nonisolated public func lineStyle(_ style: KeyPath<Self.DataElement, StrokeStyle>) -> some VectorizedChartContent<Self.DataElement> {
        _porElemento { e, st in st.traco = e[keyPath: style] }
    }

    nonisolated public func lineStyle(by value: PlottableProjection<Self.DataElement, some Plottable>) -> some VectorizedChartContent<Self.DataElement> {
        _porElemento { e, st in st.tracoPor = value._canal(e).valor }
    }

    nonisolated public func symbol(by value: PlottableProjection<Self.DataElement, some Plottable>) -> some VectorizedChartContent<Self.DataElement> {
        _porElemento { e, st in st.simboloPor = value._canal(e).valor }
    }

    nonisolated public func symbolSize(_ area: KeyPath<Self.DataElement, CGFloat>) -> some VectorizedChartContent<Self.DataElement> {
        _porElemento { e, st in
            let a = e[keyPath: area]
            let l = a > 0 ? a.squareRoot() : 0
            st.tamanhoSimbolo = CGSize(width: l, height: l)
        }
    }

    nonisolated public func symbolSize(_ size: KeyPath<Self.DataElement, CGSize>) -> some VectorizedChartContent<Self.DataElement> {
        _porElemento { e, st in st.tamanhoSimbolo = e[keyPath: size] }
    }

    nonisolated public func symbolSize(by value: PlottableProjection<Self.DataElement, some Plottable>) -> some VectorizedChartContent<Self.DataElement> {
        _porElemento { e, st in st.tamanhoPor = value._canal(e).valor }
    }
}
