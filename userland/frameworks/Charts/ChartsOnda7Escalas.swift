// mOS — Charts.framework: as escalas e a configuração do gráfico. ScaleType, ScaleDomain/ScaleRange e as
// conformidades (ClosedRange, Array, ArraySlice, Gradient, AnyGradient), AutomaticScaleDomain,
// PlotDimensionScaleRange e os modificadores de View chartXScale/chartYScale/chartZScale,
// chartForegroundStyleScale, chartSymbolScale, chartLineStyleScale, chartSymbolSizeScale, a seleção
// (chartXSelection...), chartGesture, a rolagem, a legenda, chartPlotStyle, chartOverlay e chartBackground.
// Todos os modificadores escrevem na configuração (_CConfig) que vai pelo ambiente até o Chart.
public import Foundation
public import OpenSwiftUI   // o SwiftUI do mOS; o ABI name do módulo é "SwiftUI"
public import CoreGraphics

// MARK: - tipos de escala

@available(macOS 13.0, iOS 16.0, *)
public struct ScaleType {
    internal enum _Tipo { case linear, log, data, categoria, potencia(Double), logSimetrico(Double) }
    internal let _tipo: _Tipo

    public static var linear: ScaleType { ScaleType(_tipo: .linear) }
    public static var log: ScaleType { ScaleType(_tipo: .log) }
    public static var date: ScaleType { ScaleType(_tipo: .data) }
    public static var category: ScaleType { ScaleType(_tipo: .categoria) }

    /// a transformação contínua da escala (a inversa vem em _inverso)
    internal func _direto(_ v: Double) -> Double {
        switch _tipo {
        case .log: return v > 0 ? Foundation.log10(v) : -Double.greatestFiniteMagnitude
        case let .potencia(e): return v < 0 ? -Foundation.pow(-v, e) : Foundation.pow(v, e)
        case let .logSimetrico(c):
            let k = c > 0 ? c : 1
            return v < 0 ? -Foundation.log1p(-v / k) : Foundation.log1p(v / k)
        default: return v
        }
    }

    internal func _inverso(_ t: Double) -> Double {
        switch _tipo {
        case .log: return Foundation.pow(10, t)
        case let .potencia(e):
            guard e != 0 else { return t }
            return t < 0 ? -Foundation.pow(-t, 1 / e) : Foundation.pow(t, 1 / e)
        case let .logSimetrico(c):
            let k = c > 0 ? c : 1
            return t < 0 ? -k * Foundation.expm1(-t) : k * Foundation.expm1(t)
        default: return t
        }
    }

    internal var _ehCategoria: Bool { if case .categoria = _tipo { return true } else { return false } }
    internal var _ehLog: Bool { if case .log = _tipo { return true } else { return false } }
}

@available(macOS 13.0, iOS 16.0, *)
extension ScaleType {
    public static func power(exponent: Double) -> ScaleType { ScaleType(_tipo: .potencia(exponent)) }
    public static var squareRoot: ScaleType { ScaleType(_tipo: .potencia(0.5)) }
    public static func symmetricLog(slopeAtZero: Double) -> ScaleType { ScaleType(_tipo: .logSimetrico(slopeAtZero)) }
    public static var symmetricLog: ScaleType { ScaleType(_tipo: .logSimetrico(1)) }
}

// MARK: - domínio

/// O domínio de uma escala: um intervalo, uma lista de valores ou o automático.
internal enum _CDominio {
    case intervalo(_CV, _CV)
    case lista([_CV])
    case automatico(incluiZero: Bool?, invertido: Bool?, ajuste: (([_CV]) -> [_CV])?)
}

public struct _ScaleDomainOutputs {
    internal var _dominio: _CDominio
    internal init(_dominio: _CDominio) { self._dominio = _dominio }
}

@available(macOS 13.0, iOS 16.0, *)
public protocol ScaleDomain {
    func _makeScaleDomain() -> _ScaleDomainOutputs
}

@available(macOS 13.0, iOS 16.0, *)
extension ClosedRange: ScaleDomain where Bound: Plottable {
    public func _makeScaleDomain() -> _ScaleDomainOutputs {
        _ScaleDomainOutputs(_dominio: .intervalo(_cvalor(lowerBound), _cvalor(upperBound)))
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension Array: ScaleDomain where Element: Plottable {
    public func _makeScaleDomain() -> _ScaleDomainOutputs {
        _ScaleDomainOutputs(_dominio: .lista(map { _cvalor($0) }))
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension ArraySlice: ScaleDomain where Element: Plottable {
    public func _makeScaleDomain() -> _ScaleDomainOutputs {
        _ScaleDomainOutputs(_dominio: .lista(map { _cvalor($0) }))
    }
}

@available(macOS 13.0, iOS 16.0, *)
public struct AutomaticScaleDomain: ScaleDomain {
    internal var _incluiZero: Bool?
    internal var _invertido: Bool?
    internal var _ajuste: (([_CV]) -> [_CV])?

    public func _makeScaleDomain() -> _ScaleDomainOutputs {
        _ScaleDomainOutputs(_dominio: .automatico(incluiZero: _incluiZero, invertido: _invertido, ajuste: _ajuste))
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension ScaleDomain where Self == AutomaticScaleDomain {
    public static var automatic: AutomaticScaleDomain {
        AutomaticScaleDomain(_incluiZero: nil, _invertido: nil, _ajuste: nil)
    }

    public static func automatic(includesZero: Bool? = nil, reversed: Bool? = nil) -> AutomaticScaleDomain {
        AutomaticScaleDomain(_incluiZero: includesZero, _invertido: reversed, _ajuste: nil)
    }

    public static func automatic<DataValue>(includesZero: Bool? = nil, reversed: Bool? = nil, dataType: DataValue.Type, modifyInferredDomain: @escaping (inout [DataValue]) -> Void) -> AutomaticScaleDomain where DataValue: Plottable {
        let ajuste: ([_CV]) -> [_CV] = { vs in
            var tipados = vs.compactMap { _cdeValor($0, como: DataValue.self) }
            modifyInferredDomain(&tipados)
            return tipados.map { _cvalor($0) }
        }
        return AutomaticScaleDomain(_incluiZero: includesZero, _invertido: reversed, _ajuste: ajuste)
    }
}

// MARK: - faixa

public struct _ScaleRangeOutputs<VisualValue> {
    internal var _valores: [VisualValue]
    internal var _intervalo: (Double, Double)?
    internal var _gradiente: Gradient?
    internal var _gradienteOpaco: AnyGradient?
    /// PlotDimensionScaleRange: o plot inteiro, com recuo no início e no fim
    internal var _plot: (CGFloat, CGFloat)?

    internal init(_valores: [VisualValue] = [], _intervalo: (Double, Double)? = nil, _gradiente: Gradient? = nil, _gradienteOpaco: AnyGradient? = nil, _plot: (CGFloat, CGFloat)? = nil) {
        self._valores = _valores
        self._intervalo = _intervalo
        self._gradiente = _gradiente
        self._gradienteOpaco = _gradienteOpaco
        self._plot = _plot
    }
}

@available(macOS 13.0, iOS 16.0, *)
public protocol ScaleRange {
    associatedtype VisualValue
    func _makeScaleRange() -> _ScaleRangeOutputs<Self.VisualValue>
}

@available(macOS 13.0, iOS 16.0, *)
public protocol PositionScaleRange: ScaleRange where Self.VisualValue == CGFloat {}

@available(macOS 13.0, iOS 16.0, *)
extension ClosedRange: ScaleRange where Bound: BinaryFloatingPoint {
    public typealias VisualValue = Bound

    public func _makeScaleRange() -> _ScaleRangeOutputs<ClosedRange<Bound>.VisualValue> {
        _ScaleRangeOutputs(_valores: [lowerBound, upperBound], _intervalo: (Double(lowerBound), Double(upperBound)))
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension ClosedRange: PositionScaleRange where Bound == CGFloat {}

@available(macOS 13.0, iOS 16.0, *)
extension Array: ScaleRange {
    public typealias VisualValue = Element

    public func _makeScaleRange() -> _ScaleRangeOutputs<Array<Element>.VisualValue> {
        _ScaleRangeOutputs(_valores: self)
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension Array: PositionScaleRange where Element == CGFloat {}

@available(macOS 13.0, iOS 16.0, *)
extension ArraySlice: ScaleRange {
    public typealias VisualValue = Element

    public func _makeScaleRange() -> _ScaleRangeOutputs<ArraySlice<Element>.VisualValue> {
        _ScaleRangeOutputs(_valores: Array(self))
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension ArraySlice: PositionScaleRange where Element == CGFloat {}

@available(macOS 13.0, iOS 16.0, *)
extension Gradient: ScaleRange {
    public typealias VisualValue = Color

    public func _makeScaleRange() -> _ScaleRangeOutputs<Gradient.VisualValue> {
        _ScaleRangeOutputs(_valores: stops.map { $0.color }, _gradiente: self)
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension AnyGradient: ScaleRange {
    public typealias VisualValue = Color

    /// as paradas de um AnyGradient não são públicas no SwiftUI: a escala pinta cada marca com o gradiente inteiro
    public func _makeScaleRange() -> _ScaleRangeOutputs<AnyGradient.VisualValue> {
        _ScaleRangeOutputs(_gradienteOpaco: self)
    }
}

@available(macOS 13.0, iOS 16.0, *)
public struct PlotDimensionScaleRange: PositionScaleRange {
    internal var _inicio: CGFloat
    internal var _fim: CGFloat

    public func _makeScaleRange() -> _ScaleRangeOutputs<CGFloat> {
        _ScaleRangeOutputs(_plot: (_inicio, _fim))
    }

    public typealias VisualValue = CGFloat
}

@available(macOS 13.0, iOS 16.0, *)
extension PositionScaleRange where Self == PlotDimensionScaleRange {
    public static var plotDimension: PlotDimensionScaleRange { PlotDimensionScaleRange(_inicio: 0, _fim: 0) }

    public static func plotDimension(padding: CGFloat) -> PlotDimensionScaleRange {
        PlotDimensionScaleRange(_inicio: padding, _fim: padding)
    }

    public static func plotDimension(startPadding: CGFloat = 0, endPadding: CGFloat = 0) -> PlotDimensionScaleRange {
        PlotDimensionScaleRange(_inicio: startPadding, _fim: endPadding)
    }
}

// MARK: - configuração do gráfico

internal struct _CRotuloEixo {
    var posicao: AnnotationPosition
    var alinhamento: Alignment?
    var espaco: CGFloat?
    var vista: AnyView
}

internal struct _CEixoConfig {
    var visivel: Visibility = .automatic
    var marcas: [_CEixoMarcas]? = nil
    var rotulo: _CRotuloEixo? = nil
    var estilo: ((ChartAxisContent) -> AnyView)? = nil
}

/// Uma escala de posição.
internal struct _CEscalaPos {
    var dominio: _CDominio? = nil
    var faixa: _ScaleRangeOutputs<CGFloat>? = nil
    var tipo: ScaleType? = nil
}

/// Uma escala visual (estilo, símbolo, traço ou tamanho).
internal struct _CEscalaVisual<V> {
    var dominio: _CDominio? = nil
    var faixa: _ScaleRangeOutputs<V>? = nil
    var tipo: ScaleType? = nil
    /// mapeamento explícito (KeyValuePairs ou função)
    var mapa: ((_CV) -> V?)? = nil
}

internal struct _CLegenda {
    var visivel: Visibility = .automatic
    var posicao: AnnotationPosition = .automatic
    var alinhamento: Alignment? = nil
    var espaco: CGFloat? = nil
    var vista: AnyView? = nil
}

internal struct _CCamadaProxy {
    var alinhamento: Alignment
    var conteudo: (ChartProxy) -> AnyView
}

internal struct _CConfig {
    var eixoX = _CEixoConfig()
    var eixoY = _CEixoConfig()
    var eixoZ = _CEixoConfig()
    var escalaX = _CEscalaPos()
    var escalaY = _CEscalaPos()
    var escalaZ = _CEscalaPos()
    var escalaEstilo = _CEscalaVisual<AnyShapeStyle>()
    var escalaSimbolo = _CEscalaVisual<AnyChartSymbolShape>()
    var escalaTraco = _CEscalaVisual<StrokeStyle>()
    var escalaTamanho = _CEscalaVisual<CGFloat>()
    var legenda = _CLegenda()
    var estiloPlot: ((ChartPlotContent) -> AnyView)? = nil
    var sobreposicoes: [_CCamadaProxy] = []
    var fundos: [_CCamadaProxy] = []
    var selecaoX: ((_CV?) -> Void)? = nil
    var selecaoXFaixa: (((_CV, _CV)?) -> Void)? = nil
    var selecaoY: ((_CV?) -> Void)? = nil
    var selecaoYFaixa: (((_CV, _CV)?) -> Void)? = nil
    var selecaoAngulo: ((_CV?) -> Void)? = nil
    /// o eixo z é do Chart3D: a seleção fica guardada e o gráfico 2D não a muda
    var selecaoZ: ((_CV?) -> Void)? = nil
    var selecaoZFaixa: (((_CV, _CV)?) -> Void)? = nil
    var gesto: ((ChartProxy) -> AnyGesture<Void>)? = nil
    var eixosRolaveis: Axis.Set = []
    var dominioVisivelX: Double? = nil
    var dominioVisivelY: Double? = nil
    var rolagemInicialX: _CV? = nil
    var rolagemInicialY: _CV? = nil
    var rolagemX: (get: () -> _CV, set: (_CV) -> Void)? = nil
    var rolagemY: (get: () -> _CV, set: (_CV) -> Void)? = nil
    /// chartScrollTargetBehavior: ajusta o fim da rolagem (ChartsOnda13Rolagem.swift)
    var alvoRolagem: _CAlvoRolagem? = nil

    var temSelecao: Bool {
        selecaoX != nil || selecaoXFaixa != nil || selecaoY != nil || selecaoYFaixa != nil || selecaoAngulo != nil
    }
}

internal struct _CConfigChave: EnvironmentKey {
    static var defaultValue: _CConfig { _CConfig() }
}

extension EnvironmentValues {
    internal var _cConfig: _CConfig {
        get { self[_CConfigChave.self] }
        set { self[_CConfigChave.self] = newValue }
    }
}

extension View {
    internal func _cConfigurar(_ f: @escaping (inout _CConfig) -> Void) -> some View {
        transformEnvironment(\._cConfig, transform: f)
    }
}

// MARK: - modificadores das escalas de posição

private func _cEscalaPos(_ d: _ScaleDomainOutputs?, _ r: _ScaleRangeOutputs<CGFloat>?, _ t: ScaleType?) -> (inout _CEscalaPos) -> Void {
    { e in
        if let d { e.dominio = d._dominio }
        if let r { e.faixa = r }
        if let t { e.tipo = t }
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension View {
    nonisolated public func chartXScale<Domain, Range>(domain: Domain, range: Range, type: ScaleType? = nil) -> some View where Domain: ScaleDomain, Range: PositionScaleRange {
        let f = _cEscalaPos(domain._makeScaleDomain(), range._makeScaleRange(), type)
        return _cConfigurar { f(&$0.escalaX) }
    }

    nonisolated public func chartXScale<Domain>(domain: Domain, type: ScaleType? = nil) -> some View where Domain: ScaleDomain {
        let f = _cEscalaPos(domain._makeScaleDomain(), nil, type)
        return _cConfigurar { f(&$0.escalaX) }
    }

    nonisolated public func chartXScale<Range>(range: Range, type: ScaleType? = nil) -> some View where Range: PositionScaleRange {
        let f = _cEscalaPos(nil, range._makeScaleRange(), type)
        return _cConfigurar { f(&$0.escalaX) }
    }

    nonisolated public func chartXScale(type: ScaleType? = nil) -> some View {
        let f = _cEscalaPos(nil, nil, type)
        return _cConfigurar { f(&$0.escalaX) }
    }

    nonisolated public func chartYScale<Domain, Range>(domain: Domain, range: Range, type: ScaleType? = nil) -> some View where Domain: ScaleDomain, Range: PositionScaleRange {
        let f = _cEscalaPos(domain._makeScaleDomain(), range._makeScaleRange(), type)
        return _cConfigurar { f(&$0.escalaY) }
    }

    nonisolated public func chartYScale<Domain>(domain: Domain, type: ScaleType? = nil) -> some View where Domain: ScaleDomain {
        let f = _cEscalaPos(domain._makeScaleDomain(), nil, type)
        return _cConfigurar { f(&$0.escalaY) }
    }

    nonisolated public func chartYScale<Range>(range: Range, type: ScaleType? = nil) -> some View where Range: PositionScaleRange {
        let f = _cEscalaPos(nil, range._makeScaleRange(), type)
        return _cConfigurar { f(&$0.escalaY) }
    }

    nonisolated public func chartYScale(type: ScaleType? = nil) -> some View {
        let f = _cEscalaPos(nil, nil, type)
        return _cConfigurar { f(&$0.escalaY) }
    }

    /// o eixo z é do Chart3D; num gráfico 2D a escala fica guardada sem efeito, como no macOS
    nonisolated public func chartZScale<Domain, Range>(domain: Domain, range: Range, type: ScaleType? = nil) -> some View where Domain: ScaleDomain, Range: PositionScaleRange {
        let f = _cEscalaPos(domain._makeScaleDomain(), range._makeScaleRange(), type)
        return _cConfigurar { f(&$0.escalaZ) }
    }

    nonisolated public func chartZScale<Domain>(domain: Domain, type: ScaleType? = nil) -> some View where Domain: ScaleDomain {
        let f = _cEscalaPos(domain._makeScaleDomain(), nil, type)
        return _cConfigurar { f(&$0.escalaZ) }
    }

    nonisolated public func chartZScale<Range>(range: Range, type: ScaleType? = nil) -> some View where Range: PositionScaleRange {
        let f = _cEscalaPos(nil, range._makeScaleRange(), type)
        return _cConfigurar { f(&$0.escalaZ) }
    }
}

// MARK: - modificadores das escalas visuais

private func _cPares<D: Plottable, V>(_ pares: KeyValuePairs<D, V>) -> (dominio: [_CV], mapa: (_CV) -> V?) {
    let lista = pares.map { (_cvalor($0.key), $0.value) }
    return (lista.map { $0.0 }, { cv in lista.first(where: { $0.0 == cv })?.1 })
}

private func _cFuncao<D: Plottable, V>(_ f: @escaping (D) -> V) -> (_CV) -> V? {
    { cv in _cdeValor(cv, como: D.self).map(f) }
}

@available(macOS 13.0, iOS 16.0, *)
extension View {
    nonisolated public func chartForegroundStyleScale<Domain, Range>(domain: Domain, range: Range, type: ScaleType? = nil) -> some View where Domain: ScaleDomain, Range: ScaleRange, Range.VisualValue: ShapeStyle {
        let d = domain._makeScaleDomain()._dominio
        let r = range._makeScaleRange()
        let faixa = _ScaleRangeOutputs<AnyShapeStyle>(_valores: r._valores.map { AnyShapeStyle($0) }, _intervalo: r._intervalo, _gradiente: r._gradiente, _gradienteOpaco: r._gradienteOpaco)
        return _cConfigurar { $0.escalaEstilo.dominio = d; $0.escalaEstilo.faixa = faixa; if let type { $0.escalaEstilo.tipo = type } }
    }

    nonisolated public func chartForegroundStyleScale<Domain>(domain: Domain, type: ScaleType? = nil) -> some View where Domain: ScaleDomain {
        let d = domain._makeScaleDomain()._dominio
        return _cConfigurar { $0.escalaEstilo.dominio = d; if let type { $0.escalaEstilo.tipo = type } }
    }

    nonisolated public func chartForegroundStyleScale<Range>(range: Range, type: ScaleType? = nil) -> some View where Range: ScaleRange, Range.VisualValue: ShapeStyle {
        let r = range._makeScaleRange()
        let faixa = _ScaleRangeOutputs<AnyShapeStyle>(_valores: r._valores.map { AnyShapeStyle($0) }, _intervalo: r._intervalo, _gradiente: r._gradiente, _gradienteOpaco: r._gradienteOpaco)
        return _cConfigurar { $0.escalaEstilo.faixa = faixa; if let type { $0.escalaEstilo.tipo = type } }
    }

    nonisolated public func chartForegroundStyleScale(type: ScaleType? = nil) -> some View {
        _cConfigurar { if let type { $0.escalaEstilo.tipo = type } }
    }

    nonisolated public func chartForegroundStyleScale<DataValue, S>(_ mapping: KeyValuePairs<DataValue, S>) -> some View where DataValue: Plottable, S: ShapeStyle {
        let p = _cPares(mapping)
        let mapa: (_CV) -> AnyShapeStyle? = { p.mapa($0).map { AnyShapeStyle($0) } }
        return _cConfigurar { $0.escalaEstilo.dominio = .lista(p.dominio); $0.escalaEstilo.mapa = mapa }
    }

    nonisolated public func chartForegroundStyleScale<Domain, S>(domain: Domain, mapping: @escaping (Domain.Element) -> S) -> some View where Domain: Collection, S: ShapeStyle, Domain.Element: Plottable {
        let lista = domain.map { _cvalor($0) }
        let f = _cFuncao(mapping)
        let mapa: (_CV) -> AnyShapeStyle? = { f($0).map { AnyShapeStyle($0) } }
        return _cConfigurar { $0.escalaEstilo.dominio = .lista(lista); $0.escalaEstilo.mapa = mapa }
    }

    nonisolated public func chartForegroundStyleScale<DataValue, S>(mapping: @escaping (DataValue) -> S) -> some View where DataValue: Plottable, S: ShapeStyle {
        let f = _cFuncao(mapping)
        let mapa: (_CV) -> AnyShapeStyle? = { f($0).map { AnyShapeStyle($0) } }
        return _cConfigurar { $0.escalaEstilo.mapa = mapa }
    }

    nonisolated public func chartSymbolScale<Domain, Range>(domain: Domain, range: Range) -> some View where Domain: ScaleDomain, Range: ScaleRange, Range.VisualValue: ChartSymbolShape {
        let d = domain._makeScaleDomain()._dominio
        let faixa = _ScaleRangeOutputs<AnyChartSymbolShape>(_valores: range._makeScaleRange()._valores.map { AnyChartSymbolShape($0) })
        return _cConfigurar { $0.escalaSimbolo.dominio = d; $0.escalaSimbolo.faixa = faixa }
    }

    @_disfavoredOverload nonisolated public func chartSymbolScale<Domain>(domain: Domain, range: [any ChartSymbolShape]) -> some View where Domain: ScaleDomain {
        let d = domain._makeScaleDomain()._dominio
        let faixa = _ScaleRangeOutputs<AnyChartSymbolShape>(_valores: range.map { AnyChartSymbolShape($0) })
        return _cConfigurar { $0.escalaSimbolo.dominio = d; $0.escalaSimbolo.faixa = faixa }
    }

    nonisolated public func chartSymbolScale<Domain>(domain: Domain) -> some View where Domain: ScaleDomain {
        let d = domain._makeScaleDomain()._dominio
        return _cConfigurar { $0.escalaSimbolo.dominio = d }
    }

    nonisolated public func chartSymbolScale<Range>(range: Range) -> some View where Range: ScaleRange, Range.VisualValue: ChartSymbolShape {
        let faixa = _ScaleRangeOutputs<AnyChartSymbolShape>(_valores: range._makeScaleRange()._valores.map { AnyChartSymbolShape($0) })
        return _cConfigurar { $0.escalaSimbolo.faixa = faixa }
    }

    @_disfavoredOverload nonisolated public func chartSymbolScale(range: [any ChartSymbolShape]) -> some View {
        let faixa = _ScaleRangeOutputs<AnyChartSymbolShape>(_valores: range.map { AnyChartSymbolShape($0) })
        return _cConfigurar { $0.escalaSimbolo.faixa = faixa }
    }

    nonisolated public func chartSymbolScale<DataValue, S>(_ mapping: KeyValuePairs<DataValue, S>) -> some View where DataValue: Plottable, S: ChartSymbolShape {
        let p = _cPares(mapping)
        let mapa: (_CV) -> AnyChartSymbolShape? = { p.mapa($0).map { AnyChartSymbolShape($0) } }
        return _cConfigurar { $0.escalaSimbolo.dominio = .lista(p.dominio); $0.escalaSimbolo.mapa = mapa }
    }

    @_disfavoredOverload nonisolated public func chartSymbolScale<DataValue>(_ mapping: KeyValuePairs<DataValue, any ChartSymbolShape>) -> some View where DataValue: Plottable {
        let p = _cPares(mapping)
        let mapa: (_CV) -> AnyChartSymbolShape? = { p.mapa($0).map { AnyChartSymbolShape($0) } }
        return _cConfigurar { $0.escalaSimbolo.dominio = .lista(p.dominio); $0.escalaSimbolo.mapa = mapa }
    }

    nonisolated public func chartSymbolScale<Domain, S>(domain: Domain, mapping: @escaping (Domain.Element) -> S) -> some View where Domain: Collection, S: ChartSymbolShape, Domain.Element: Plottable {
        let lista = domain.map { _cvalor($0) }
        let f = _cFuncao(mapping)
        let mapa: (_CV) -> AnyChartSymbolShape? = { f($0).map { AnyChartSymbolShape($0) } }
        return _cConfigurar { $0.escalaSimbolo.dominio = .lista(lista); $0.escalaSimbolo.mapa = mapa }
    }

    nonisolated public func chartSymbolScale<DataValue, S>(mapping: @escaping (DataValue) -> S) -> some View where DataValue: Plottable, S: ChartSymbolShape {
        let f = _cFuncao(mapping)
        let mapa: (_CV) -> AnyChartSymbolShape? = { f($0).map { AnyChartSymbolShape($0) } }
        return _cConfigurar { $0.escalaSimbolo.mapa = mapa }
    }

    nonisolated public func chartLineStyleScale<Domain, Range>(domain: Domain, range: Range) -> some View where Domain: ScaleDomain, Range: ScaleRange, Range.VisualValue == StrokeStyle {
        let d = domain._makeScaleDomain()._dominio
        let faixa = _ScaleRangeOutputs<StrokeStyle>(_valores: range._makeScaleRange()._valores)
        return _cConfigurar { $0.escalaTraco.dominio = d; $0.escalaTraco.faixa = faixa }
    }

    nonisolated public func chartLineStyleScale<Domain>(domain: Domain) -> some View where Domain: ScaleDomain {
        let d = domain._makeScaleDomain()._dominio
        return _cConfigurar { $0.escalaTraco.dominio = d }
    }

    nonisolated public func chartLineStyleScale<Range>(range: Range) -> some View where Range: ScaleRange, Range.VisualValue == StrokeStyle {
        let faixa = _ScaleRangeOutputs<StrokeStyle>(_valores: range._makeScaleRange()._valores)
        return _cConfigurar { $0.escalaTraco.faixa = faixa }
    }

    nonisolated public func chartLineStyleScale<DataValue>(_ mapping: KeyValuePairs<DataValue, StrokeStyle>) -> some View where DataValue: Plottable {
        let p = _cPares(mapping)
        return _cConfigurar { $0.escalaTraco.dominio = .lista(p.dominio); $0.escalaTraco.mapa = p.mapa }
    }

    nonisolated public func chartLineStyleScale<Domain>(domain: Domain, mapping: @escaping (Domain.Element) -> StrokeStyle) -> some View where Domain: Collection, Domain.Element: Plottable {
        let lista = domain.map { _cvalor($0) }
        let f = _cFuncao(mapping)
        return _cConfigurar { $0.escalaTraco.dominio = .lista(lista); $0.escalaTraco.mapa = f }
    }

    nonisolated public func chartLineStyleScale<DataValue>(mapping: @escaping (DataValue) -> StrokeStyle) -> some View where DataValue: Plottable {
        let f = _cFuncao(mapping)
        return _cConfigurar { $0.escalaTraco.mapa = f }
    }

    nonisolated public func chartSymbolSizeScale<Domain, Range>(domain: Domain, range: Range, type: ScaleType? = nil) -> some View where Domain: ScaleDomain, Range: ScaleRange, Range.VisualValue == CGFloat {
        let d = domain._makeScaleDomain()._dominio
        let faixa = range._makeScaleRange()
        return _cConfigurar { $0.escalaTamanho.dominio = d; $0.escalaTamanho.faixa = faixa; if let type { $0.escalaTamanho.tipo = type } }
    }

    nonisolated public func chartSymbolSizeScale<Domain>(domain: Domain, type: ScaleType? = nil) -> some View where Domain: ScaleDomain {
        let d = domain._makeScaleDomain()._dominio
        return _cConfigurar { $0.escalaTamanho.dominio = d; if let type { $0.escalaTamanho.tipo = type } }
    }

    nonisolated public func chartSymbolSizeScale<Range>(range: Range, type: ScaleType? = nil) -> some View where Range: ScaleRange, Range.VisualValue == CGFloat {
        let faixa = range._makeScaleRange()
        return _cConfigurar { $0.escalaTamanho.faixa = faixa; if let type { $0.escalaTamanho.tipo = type } }
    }

    nonisolated public func chartSymbolSizeScale(type: ScaleType? = nil) -> some View {
        _cConfigurar { if let type { $0.escalaTamanho.tipo = type } }
    }

    nonisolated public func chartSymbolSizeScale<DataValue>(_ mapping: KeyValuePairs<DataValue, CGFloat>) -> some View where DataValue: Plottable {
        let p = _cPares(mapping)
        return _cConfigurar { $0.escalaTamanho.dominio = .lista(p.dominio); $0.escalaTamanho.mapa = p.mapa }
    }

    nonisolated public func chartSymbolSizeScale<Domain>(domain: Domain, mapping: @escaping (Domain.Element) -> CGFloat) -> some View where Domain: Collection, Domain.Element: Plottable {
        let lista = domain.map { _cvalor($0) }
        let f = _cFuncao(mapping)
        return _cConfigurar { $0.escalaTamanho.dominio = .lista(lista); $0.escalaTamanho.mapa = f }
    }

    nonisolated public func chartSymbolSizeScale<DataValue>(mapping: @escaping (DataValue) -> CGFloat) -> some View where DataValue: Plottable {
        let f = _cFuncao(mapping)
        return _cConfigurar { $0.escalaTamanho.mapa = f }
    }
}

// MARK: - seleção e gestos

private func _cSetorValor<P: Plottable>(_ b: Binding<P?>) -> (_CV?) -> Void {
    { cv in b.wrappedValue = cv.flatMap { _cdeValor($0, como: P.self) } }
}

private func _cSetorFaixa<P: Plottable & Comparable>(_ b: Binding<ClosedRange<P>?>) -> ((_CV, _CV)?) -> Void {
    { par in
        guard let par, let a = _cdeValor(par.0, como: P.self), let z = _cdeValor(par.1, como: P.self) else {
            b.wrappedValue = nil
            return
        }
        b.wrappedValue = min(a, z)...max(a, z)
    }
}

@available(macOS 14.0, iOS 17.0, *)
extension View {
    nonisolated public func chartXSelection<P>(value: Binding<P?>) -> some View where P: Plottable {
        let s = _cSetorValor(value)
        return _cConfigurar { $0.selecaoX = s }
    }

    nonisolated public func chartXSelection<P>(range: Binding<ClosedRange<P>?>) -> some View where P: Plottable, P: Comparable {
        let s = _cSetorFaixa(range)
        return _cConfigurar { $0.selecaoXFaixa = s }
    }

    nonisolated public func chartYSelection<P>(value: Binding<P?>) -> some View where P: Plottable {
        let s = _cSetorValor(value)
        return _cConfigurar { $0.selecaoY = s }
    }

    nonisolated public func chartYSelection<P>(range: Binding<ClosedRange<P>?>) -> some View where P: Plottable, P: Comparable {
        let s = _cSetorFaixa(range)
        return _cConfigurar { $0.selecaoYFaixa = s }
    }

    nonisolated public func chartAngleSelection<P>(value: Binding<P?>) -> some View where P: Plottable {
        let s = _cSetorValor(value)
        return _cConfigurar { $0.selecaoAngulo = s }
    }

    nonisolated public func chartGesture(_ gesture: @escaping (ChartProxy) -> some Gesture) -> some View {
        let g: (ChartProxy) -> AnyGesture<Void> = { p in AnyGesture(gesture(p).map { _ in () }) }
        return _cConfigurar { $0.gesto = g }
    }
}

@available(macOS 26.0, iOS 26.0, *)
extension View {
    nonisolated public func chartZSelection<P>(value: Binding<P?>) -> some View where P: Plottable {
        let s = _cSetorValor(value)
        return _cConfigurar { $0.selecaoZ = s }
    }

    nonisolated public func chartZSelection<P>(range: Binding<ClosedRange<P>?>) -> some View where P: Plottable, P: Comparable {
        let s = _cSetorFaixa(range)
        return _cConfigurar { $0.selecaoZFaixa = s }
    }
}

// MARK: - rolagem

@available(macOS 14.0, iOS 17.0, *)
extension View {
    nonisolated public func chartScrollableAxes(_ axes: Axis.Set) -> some View {
        _cConfigurar { $0.eixosRolaveis = axes }
    }

    nonisolated public func chartXVisibleDomain<P>(length: P) -> some View where P: Plottable, P: Numeric {
        let l = _cvalor(length).continuo
        return _cConfigurar { $0.dominioVisivelX = l }
    }

    nonisolated public func chartYVisibleDomain<P>(length: P) -> some View where P: Plottable, P: Numeric {
        let l = _cvalor(length).continuo
        return _cConfigurar { $0.dominioVisivelY = l }
    }

    nonisolated public func chartScrollPosition(initialX: some Plottable) -> some View {
        let v = _cvalor(initialX)
        return _cConfigurar { $0.rolagemInicialX = v }
    }

    nonisolated public func chartScrollPosition<P: Plottable>(x: Binding<P>) -> some View {
        let par: (get: () -> _CV, set: (_CV) -> Void) = (
            get: { _cvalor(x.wrappedValue) },
            set: { cv in if let v = _cdeValor(cv, como: P.self) { x.wrappedValue = v } }
        )
        return _cConfigurar { $0.rolagemX = par }
    }

    nonisolated public func chartScrollPosition(initialY: some Plottable) -> some View {
        let v = _cvalor(initialY)
        return _cConfigurar { $0.rolagemInicialY = v }
    }

    nonisolated public func chartScrollPosition<P: Plottable>(y: Binding<P>) -> some View {
        let par: (get: () -> _CV, set: (_CV) -> Void) = (
            get: { _cvalor(y.wrappedValue) },
            set: { cv in if let v = _cdeValor(cv, como: P.self) { y.wrappedValue = v } }
        )
        return _cConfigurar { $0.rolagemY = par }
    }
}

// MARK: - legenda, área do plot, sobreposição e fundo

@available(macOS 13.0, iOS 16.0, *)
extension View {
    nonisolated public func chartLegend<Content>(position: AnnotationPosition = .automatic, alignment: Alignment? = nil, spacing: CGFloat? = nil, @ViewBuilder content: () -> Content) -> some View where Content: View {
        let v = AnyView(content())
        return _cConfigurar {
            $0.legenda.visivel = .visible
            $0.legenda.posicao = position; $0.legenda.alinhamento = alignment; $0.legenda.espaco = spacing; $0.legenda.vista = v
        }
    }

    public func chartLegend(position: AnnotationPosition = .automatic, alignment: Alignment? = nil, spacing: CGFloat? = nil) -> some View {
        _cConfigurar { $0.legenda.posicao = position; $0.legenda.alinhamento = alignment; $0.legenda.espaco = spacing }
    }

    public func chartLegend(_ visibility: Visibility) -> some View {
        _cConfigurar { $0.legenda.visivel = visibility }
    }

    nonisolated public func chartPlotStyle<Content>(@ViewBuilder content: @escaping (ChartPlotContent) -> Content) -> some View where Content: View {
        _cConfigurar { $0.estiloPlot = { AnyView(content($0)) } }
    }

    nonisolated public func chartOverlay<V>(alignment: Alignment = .center, @ViewBuilder content: @escaping (ChartProxy) -> V) -> some View where V: View {
        let c = _CCamadaProxy(alinhamento: alignment, conteudo: { AnyView(content($0)) })
        return _cConfigurar { $0.sobreposicoes.append(c) }
    }

    nonisolated public func chartBackground<V>(alignment: Alignment = .center, @ViewBuilder content: @escaping (ChartProxy) -> V) -> some View where V: View {
        let c = _CCamadaProxy(alinhamento: alignment, conteudo: { AnyView(content($0)) })
        return _cConfigurar { $0.fundos.append(c) }
    }
}
