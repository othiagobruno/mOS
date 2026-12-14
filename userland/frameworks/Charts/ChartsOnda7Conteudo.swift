// mOS — Charts.framework: o protocolo ChartContent, os construtores (ChartContentBuilder e os tipos BuilderEmpty,
// BuilderPair, BuilderTuple e BuilderConditional, que também servem aos eixos), AnyChartContent, ForEach, Plot, os
// modificadores de conteúdo e os tipos de dimensão, empilhamento e interpolação das marcas.
//
// Como o gráfico é montado no mOS: o Chart percorre o conteúdo por valor, com _collectChartContent. Cada marca
// primitiva acrescenta um registro (_CMarca) ao coletor das entradas; os modificadores mudam o estado (_CEstado) que
// desce para as marcas de dentro. Os outros pontos de entrada do protocolo (_layoutChartContent e
// _renderChartContent) passam pela mesma coleta. O caminho pelo grafo de atributos (_makeChartContent) não tem
// entradas no mOS: o _GraphValue do SwiftUI do mOS não expõe o valor fora do módulo, então ele não produz saídas e o
// Chart não depende dele.
public import Foundation
public import OpenSwiftUI   // o SwiftUI do mOS; o ABI name do módulo é "SwiftUI"
public import CoreGraphics

// MARK: - modelo interno das marcas

/// Um canal de posição de uma marca: um valor (com fim opcional, para faixas) ou uma posição fixa em pontos no plot.
internal enum _CCanal {
    case valor(_CV, _CV?, unidade: Bool)
    case pixel(CGFloat)

    static func de<P: Plottable>(_ v: PlottableValue<P>) -> _CCanal {
        .valor(v._inicio, v._fim, unidade: v._unidade)
    }

    static func de(_ p: CGFloat?) -> _CCanal? {
        p.map { .pixel($0) }
    }

    var valor: _CV? {
        if case let .valor(v, _, _) = self { return v }
        return nil
    }
}

internal enum _CTipo { case area, barra, linha, ponto, retangulo, regra, setor }

/// Uma anotação presa a uma marca.
internal struct _CAnotacao {
    var posicao: AnnotationPosition
    var alinhamento: Alignment
    var espaco: CGFloat?
    var transbordo: AnnotationOverflowResolution
    var conteudo: (AnnotationContext) -> AnyView
}

/// O estado que os modificadores de ChartContent deixam para as marcas de dentro.
internal struct _CEstado {
    var estilo: AnyShapeStyle? = nil
    var estiloPor: _CV? = nil
    var simbolo: AnyChartSymbolShape? = nil
    var simboloPor: _CV? = nil
    var simboloView: AnyView? = nil
    var tamanhoSimbolo: CGSize? = nil
    var tamanhoPor: _CV? = nil
    var traco: StrokeStyle? = nil
    var tracoPor: _CV? = nil
    var opacidade: Double = 1
    var dx0: CGFloat = 0
    var dx1: CGFloat = 0
    var dy0: CGFloat = 0
    var dy1: CGFloat = 0
    var raioCanto: CGFloat = 0
    var estiloCanto: RoundedCornerStyle = .continuous
    var interpolacao: InterpolationMethod = .linear
    var anotacoes: [_CAnotacao] = []
    var posicaoPor: _CV? = nil
    var posicaoEixo: Axis? = nil
    var posicaoVao: MarkDimension = .automatic
    var zIndice: Double = 0
    var desfoque: CGFloat = 0
    var sombra: (cor: Color, raio: CGFloat, x: CGFloat, y: CGFloat)? = nil
    var recorte: AnyShape? = nil
    var recorteEstilo: FillStyle = FillStyle()
    var mascara: [_CMarca]? = nil
    var camada: Bool = false
    var alinhaEstilo: Bool = false
    var acessRotulo: Text? = nil
    var acessValor: Text? = nil
    var acessId: String? = nil
    var acessOculto: Bool = false
    /// modificadores dos plots vetorizados: recebem o elemento dos dados (como Any) e ajustam o estado dele
    var porElemento: [(Any, inout _CEstado) -> Void] = []
}

/// Um registro de marca coletado.
internal struct _CMarca {
    var tipo: _CTipo
    var x: _CCanal? = nil
    var x2: _CCanal? = nil
    var y: _CCanal? = nil
    var y2: _CCanal? = nil
    /// a profundidade (Chart3D); o gráfico 2D não a usa
    var z: _CCanal? = nil
    var serie: _CV? = nil
    var largura: MarkDimension = .automatic
    var altura: MarkDimension = .automatic
    var empilhamento: MarkStackingMethod = .standard
    var angulo: _CV? = nil
    var raioInterno: MarkDimension = .automatic
    var raioExterno: MarkDimension = .automatic
    var insetAngular: CGFloat? = nil
    /// plots de função (LinePlot/AreaPlot com function:): amostrados no desenho, sobre o domínio x do gráfico
    var funcaoY: ((Double) -> Double)? = nil
    var funcaoXY: ((Double) -> (x: Double, y: Double))? = nil
    var funcaoFaixa: ((Double) -> (yStart: Double, yEnd: Double))? = nil
    var dominioFuncao: ClosedRange<Double>? = nil
    var estado: _CEstado = _CEstado()
    var ordem: Int = 0

    init(_ tipo: _CTipo) { self.tipo = tipo }
}

/// Onde as marcas de um gráfico são juntadas.
internal final class _CColetor {
    var marcas: [_CMarca] = []

    func acrescentar(_ m: _CMarca, _ estado: _CEstado) {
        var r = m
        r.estado = estado
        r.estado.porElemento = []
        r.ordem = marcas.count
        marcas.append(r)
    }

    /// junta o conteúdo num coletor novo, com estado limpo
    static func coletar<C: ChartContent>(_ c: C, estado: _CEstado = _CEstado()) -> [_CMarca] {
        let k = _CColetor()
        _ = C._collectChartContent(content: c, inputs: _ChartContentCollectInputs(_coletor: k, _estado: estado))
        return k.marcas
    }
}

// MARK: - entradas e saídas do protocolo

public struct _ChartContentInputs {
    internal init() {}
}

public struct _ChartContentOutputs {
    internal init() {}
}

public struct _ChartContentCollectInputs {
    internal var _coletor: _CColetor
    internal var _estado: _CEstado

    internal init(_coletor: _CColetor, _estado: _CEstado = _CEstado()) {
        self._coletor = _coletor
        self._estado = _estado
    }
}

public struct _ChartContentCollectOutputs {
    internal init() {}
}

public struct _ChartContentLayoutInputs {
    internal var _coleta: _ChartContentCollectInputs

    internal init(_coleta: _ChartContentCollectInputs) { self._coleta = _coleta }
}

public struct _ChartContentRenderInputs {
    internal var _coleta: _ChartContentCollectInputs

    internal init(_coleta: _ChartContentCollectInputs) { self._coleta = _coleta }
}

public struct _ChartContentRenderOutputs {
    internal init() {}
}

// MARK: - ChartContent

/// O conteúdo de um gráfico: marcas, plots e as composições deles.
@available(macOS 13.0, iOS 16.0, *)
public protocol ChartContent {
    associatedtype Body: ChartContent
    @ChartContentBuilder var body: Self.Body { get }
    static func _layoutChartContent(_ content: Self, _ inputs: _ChartContentLayoutInputs)
    static func _renderChartContent(_ content: Self, _ inputs: _ChartContentRenderInputs) -> _ChartContentRenderOutputs
    static func _makeChartContent(content: _GraphValue<Self>, inputs: _ChartContentInputs) -> _ChartContentOutputs
    static func _chartContentCount(inputs: _ChartContentInputs) -> Int?
    static func _collectChartContent(content: Self, inputs: _ChartContentCollectInputs) -> _ChartContentCollectOutputs
}

@available(macOS 13.0, iOS 16.0, *)
extension ChartContent {
    /// a quantidade de marcas não se sabe sem o valor (o mOS não monta pelo grafo)
    public static func _chartContentCount(inputs: _ChartContentInputs) -> Int? { nil }

    public static func _layoutChartContent(_ content: Self, _ inputs: _ChartContentLayoutInputs) {
        _ = Self._collectChartContent(content: content, inputs: inputs._coleta)
    }

    public static func _renderChartContent(_ content: Self, _ inputs: _ChartContentRenderInputs) -> _ChartContentRenderOutputs {
        _ = Self._collectChartContent(content: content, inputs: inputs._coleta)
        return _ChartContentRenderOutputs()
    }

    /// sem entradas no mOS (ver o cabeçalho): o gráfico é montado por _collectChartContent
    public static func _makeChartContent(content: _GraphValue<Self>, inputs: _ChartContentInputs) -> _ChartContentOutputs {
        _ChartContentOutputs()
    }

    /// conteúdo composto: desce para o body
    public static func _collectChartContent(content: Self, inputs: _ChartContentCollectInputs) -> _ChartContentCollectOutputs {
        Body._collectChartContent(content: content.body, inputs: inputs)
    }
}

/// O ponteiro da tabela de testemunhas de uma conformidade: a segunda palavra de um metatipo existencial.
@inline(__always)
private func _cTabela<T>(_ m: T) -> UnsafeRawPointer {
    withUnsafeBytes(of: m) { $0.load(fromByteOffset: MemoryLayout<UnsafeRawPointer>.size, as: UnsafeRawPointer.self) }
}

@available(macOS 13.0, iOS 16.0, *)
extension ChartContent {
    @usableFromInline
    internal static var conformanceToChartContent: UnsafeRawPointer {
        let m: any ChartContent.Type = Self.self
        return _cTabela(m)
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension AxisContent {
    @usableFromInline
    internal static var conformanceToAxisContent: UnsafeRawPointer {
        let m: any AxisContent.Type = Self.self
        return _cTabela(m)
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension AxisMark {
    @usableFromInline
    internal static var conformanceToAxisMark: UnsafeRawPointer {
        let m: any AxisMark.Type = Self.self
        return _cTabela(m)
    }
}

/// Conteúdo com uma marca por elemento de uma coleção (os plots vetorizados).
@available(macOS 15.0, iOS 18.0, *)
public protocol VectorizedChartContent<DataElement>: ChartContent {
    associatedtype DataElement
}

// MARK: - construtor

@available(macOS 13.0, iOS 16.0, *)
@resultBuilder public struct ChartContentBuilder {
    @_alwaysEmitIntoClient public static func buildBlock() -> some ChartContent {
        BuilderEmpty()
    }

    @_alwaysEmitIntoClient public static func buildPartialBlock<T>(first content: T) -> T where T: ChartContent {
        return content
    }

    @_alwaysEmitIntoClient public static func buildPartialBlock(accumulated: some ChartContent, next: some ChartContent) -> some ChartContent {
        return BuilderPair(accumulated, next)
    }

    @_alwaysEmitIntoClient public static func buildBlock<C>(_ content: C) -> C where C: ChartContent {
        return content
    }

    @_alwaysEmitIntoClient @_disfavoredOverload public static func buildBlock<each C>(_ content: repeat each C) -> some ChartContent where repeat each C: ChartContent {
        return BuilderTuple(elements: (repeat each content))
    }

    @_alwaysEmitIntoClient public static func buildIf<T>(_ content: T?) -> T? where T: ChartContent {
        return content
    }

    @_alwaysEmitIntoClient public static func buildEither<T1, T2>(first: T1) -> BuilderConditional<T1, T2> where T1: ChartContent, T2: ChartContent {
        return .init(storage: .trueContent(first))
    }

    @_alwaysEmitIntoClient public static func buildEither<T1, T2>(second: T2) -> BuilderConditional<T1, T2> where T1: ChartContent, T2: ChartContent {
        return .init(storage: .falseContent(second))
    }

    @_alwaysEmitIntoClient public static func buildLimitedAvailability(_ content: some ChartContent) -> AnyChartContent {
        AnyChartContent(content)
    }

    @_alwaysEmitIntoClient public static func buildExpression<Content>(_ content: Content) -> Content where Content: ChartContent {
        content
    }
}

// MARK: - tipos dos construtores (também usados pelos eixos)

@usableFromInline
@frozen internal struct BuilderEmpty: ChartContent {
    @inlinable internal init() {}

    @usableFromInline
    internal var body: Never { fatalError("BuilderEmpty é primitivo") }

    @usableFromInline
    internal static func _layoutChartContent(_: BuilderEmpty, _: _ChartContentLayoutInputs) {}

    @usableFromInline
    internal static func _renderChartContent(_: BuilderEmpty, _: _ChartContentRenderInputs) -> _ChartContentRenderOutputs {
        _ChartContentRenderOutputs()
    }
}

extension BuilderEmpty {
    @usableFromInline
    internal static func _makeChartContent(content: _GraphValue<BuilderEmpty>, inputs: _ChartContentInputs) -> _ChartContentOutputs {
        _ChartContentOutputs()
    }

    /// vazio: não acrescenta marca
    @usableFromInline
    internal static func _collectChartContent(content: BuilderEmpty, inputs: _ChartContentCollectInputs) -> _ChartContentCollectOutputs {
        _ChartContentCollectOutputs()
    }
}

extension BuilderEmpty: Sendable {}
extension BuilderEmpty: BitwiseCopyable {}

@frozen public struct BuilderConditional<TrueContent, FalseContent> {
    @usableFromInline
    @frozen internal enum Storage {
        case trueContent(TrueContent)
        case falseContent(FalseContent)
    }

    @usableFromInline
    internal let storage: BuilderConditional<TrueContent, FalseContent>.Storage

    @inlinable internal init(storage: BuilderConditional<TrueContent, FalseContent>.Storage) {
        self.storage = storage
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension BuilderConditional: ChartContent where TrueContent: ChartContent, FalseContent: ChartContent {
    public var body: Never { fatalError("BuilderConditional é primitivo") }

    public static func _layoutChartContent(_ content: BuilderConditional<TrueContent, FalseContent>, _ inputs: _ChartContentLayoutInputs) {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
    }

    public static func _renderChartContent(_ content: BuilderConditional<TrueContent, FalseContent>, _ inputs: _ChartContentRenderInputs) -> _ChartContentRenderOutputs {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
        return _ChartContentRenderOutputs()
    }

    public static func _makeChartContent(content: _GraphValue<BuilderConditional<TrueContent, FalseContent>>, inputs: _ChartContentInputs) -> _ChartContentOutputs {
        _ChartContentOutputs()
    }

    public static func _collectChartContent(content: BuilderConditional<TrueContent, FalseContent>, inputs: _ChartContentCollectInputs) -> _ChartContentCollectOutputs {
        switch content.storage {
        case let .trueContent(t): return TrueContent._collectChartContent(content: t, inputs: inputs)
        case let .falseContent(f): return FalseContent._collectChartContent(content: f, inputs: inputs)
        }
    }

    public typealias Body = Never
}

@usableFromInline
@frozen internal struct BuilderPair<T0, T1> {
    @usableFromInline
    internal let first: T0
    @usableFromInline
    internal let firstConformance: UnsafeRawPointer
    @usableFromInline
    internal let second: T1
    @usableFromInline
    internal let secondConformance: UnsafeRawPointer
}

extension BuilderPair: ChartContent where T0: ChartContent, T1: ChartContent {
    @inlinable internal init(_ first: T0, _ second: T1) {
        self.first = first
        self.firstConformance = T0.conformanceToChartContent
        self.second = second
        self.secondConformance = T1.conformanceToChartContent
    }

    @usableFromInline
    internal var body: Never { fatalError("BuilderPair é primitivo") }

    @usableFromInline
    internal static func _layoutChartContent(_ content: BuilderPair<T0, T1>, _ inputs: _ChartContentLayoutInputs) {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
    }

    @usableFromInline
    internal static func _renderChartContent(_ content: BuilderPair<T0, T1>, _ inputs: _ChartContentRenderInputs) -> _ChartContentRenderOutputs {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
        return _ChartContentRenderOutputs()
    }

    @usableFromInline
    internal typealias Body = Never
}

extension BuilderPair where T0: ChartContent, T1: ChartContent {
    @usableFromInline
    internal static func _makeChartContent(content: _GraphValue<BuilderPair<T0, T1>>, inputs: _ChartContentInputs) -> _ChartContentOutputs {
        _ChartContentOutputs()
    }

    @usableFromInline
    internal static func _collectChartContent(content: BuilderPair<T0, T1>, inputs: _ChartContentCollectInputs) -> _ChartContentCollectOutputs {
        _ = T0._collectChartContent(content: content.first, inputs: inputs)
        return T1._collectChartContent(content: content.second, inputs: inputs)
    }
}

@usableFromInline
@frozen internal struct BuilderTuple<each T> {
    @usableFromInline
    internal var elements: (repeat each T)

    @inlinable internal init(elements: (repeat each T)) {
        self.elements = elements
    }
}

extension BuilderTuple: ChartContent where repeat each T: ChartContent {
    @inlinable internal var body: Never {
        get { fatalError() }
    }

    @usableFromInline
    internal static func _layoutChartContent(_ content: BuilderTuple<repeat each T>, _ inputs: _ChartContentLayoutInputs) {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
    }

    @usableFromInline
    internal static func _renderChartContent(_ content: BuilderTuple<repeat each T>, _ inputs: _ChartContentRenderInputs) -> _ChartContentRenderOutputs {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
        return _ChartContentRenderOutputs()
    }

    @usableFromInline
    internal static func _makeChartContent(content: _GraphValue<BuilderTuple<repeat each T>>, inputs: _ChartContentInputs) -> _ChartContentOutputs {
        _ChartContentOutputs()
    }

    @usableFromInline
    internal static func _collectChartContent(content: BuilderTuple<repeat each T>, inputs: _ChartContentCollectInputs) -> _ChartContentCollectOutputs {
        func um<C: ChartContent>(_ c: C) {
            _ = C._collectChartContent(content: c, inputs: inputs)
        }
        repeat um(each content.elements)
        return _ChartContentCollectOutputs()
    }

    @usableFromInline
    internal typealias Body = Never
}

// MARK: - AnyChartContent

@available(macOS 13.0, iOS 16.0, *)
@frozen public struct AnyChartContent {
    @usableFromInline
    internal let storage: any ChartContent

    @inlinable nonisolated public init(_ content: any ChartContent) {
        self.storage = content
    }

    @inlinable nonisolated public init(erasing content: some ChartContent) {
        self.init(content)
    }

    public static func _layoutChartContent(_ content: AnyChartContent, _ inputs: _ChartContentLayoutInputs) {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
    }

    public static func _renderChartContent(_ content: AnyChartContent, _ inputs: _ChartContentRenderInputs) -> _ChartContentRenderOutputs {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
        return _ChartContentRenderOutputs()
    }

    public typealias Body = Never
}

@available(macOS 13.0, iOS 16.0, *)
extension AnyChartContent {
    public static func _collectChartContent(content: AnyChartContent, inputs: _ChartContentCollectInputs) -> _ChartContentCollectOutputs {
        func abrir<C: ChartContent>(_ c: C) -> _ChartContentCollectOutputs {
            C._collectChartContent(content: c, inputs: inputs)
        }
        return abrir(content.storage)
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension AnyChartContent: ChartContent {
    public var body: Never { fatalError("AnyChartContent é primitivo") }
}

@available(macOS 13.0, iOS 16.0, *)
extension AnyChartContent: @unchecked Sendable {}

// MARK: - conformidades de tipos do SwiftUI e da biblioteca padrão

@available(macOS 13.0, iOS 16.0, *)
extension Never: ChartContent {
    public var body: Never { fatalError("Never não tem corpo") }

    public static func _layoutChartContent(_ content: Never, _ inputs: _ChartContentLayoutInputs) { switch content {} }

    public static func _renderChartContent(_ content: Never, _ inputs: _ChartContentRenderInputs) -> _ChartContentRenderOutputs {
        switch content {}
    }

    public static func _collectChartContent(content: Never, inputs: _ChartContentCollectInputs) -> _ChartContentCollectOutputs {
        switch content {}
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension Optional: ChartContent where Wrapped: ChartContent {
    public var body: Never { fatalError("Optional é conteúdo primitivo") }

    public static func _layoutChartContent(_ content: Optional<Wrapped>, _ inputs: _ChartContentLayoutInputs) {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
    }

    public static func _renderChartContent(_ content: Optional<Wrapped>, _ inputs: _ChartContentRenderInputs) -> _ChartContentRenderOutputs {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
        return _ChartContentRenderOutputs()
    }

    public static func _makeChartContent(content: _GraphValue<Optional<Wrapped>>, inputs: _ChartContentInputs) -> _ChartContentOutputs {
        _ChartContentOutputs()
    }

    public static func _collectChartContent(content: Optional<Wrapped>, inputs: _ChartContentCollectInputs) -> _ChartContentCollectOutputs {
        if let c = content { return Wrapped._collectChartContent(content: c, inputs: inputs) }
        return _ChartContentCollectOutputs()
    }

    public typealias Body = Never
}

@available(macOS 13.0, iOS 16.0, *)
extension EmptyView: ChartContent {
    nonisolated public var body: Never { fatalError("EmptyView é primitivo") }

    public static func _layoutChartContent(_: EmptyView, _: _ChartContentLayoutInputs) {}

    public static func _renderChartContent(_: EmptyView, _: _ChartContentRenderInputs) -> _ChartContentRenderOutputs {
        _ChartContentRenderOutputs()
    }

    public static func _makeChartContent(content: _GraphValue<EmptyView>, inputs: _ChartContentInputs) -> _ChartContentOutputs {
        _ChartContentOutputs()
    }

    /// vazio: não acrescenta marca
    public static func _collectChartContent(content: EmptyView, inputs: _ChartContentCollectInputs) -> _ChartContentCollectOutputs {
        _ChartContentCollectOutputs()
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension _ConditionalContent: ChartContent where TrueContent: ChartContent, FalseContent: ChartContent {
    public var body: Never { fatalError("_ConditionalContent é primitivo") }

    public static func _layoutChartContent(_ content: _ConditionalContent<TrueContent, FalseContent>, _ inputs: _ChartContentLayoutInputs) {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
    }

    public static func _renderChartContent(_ content: _ConditionalContent<TrueContent, FalseContent>, _ inputs: _ChartContentRenderInputs) -> _ChartContentRenderOutputs {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
        return _ChartContentRenderOutputs()
    }

    public static func _makeChartContent(content: _GraphValue<_ConditionalContent<TrueContent, FalseContent>>, inputs: _ChartContentInputs) -> _ChartContentOutputs {
        _ChartContentOutputs()
    }

    public static func _collectChartContent(content: _ConditionalContent<TrueContent, FalseContent>, inputs: _ChartContentCollectInputs) -> _ChartContentCollectOutputs {
        switch content.storage {
        case let .trueContent(t): return TrueContent._collectChartContent(content: t, inputs: inputs)
        case let .falseContent(f): return FalseContent._collectChartContent(content: f, inputs: inputs)
        }
    }

    public typealias Body = Never
}

@available(macOS 13.0, iOS 16.0, *)
extension ForEach: ChartContent where Content: ChartContent {
    public var body: Never { fatalError("ForEach é conteúdo primitivo") }

    public static func _layoutChartContent(_ content: ForEach<Data, ID, Content>, _ inputs: _ChartContentLayoutInputs) {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
    }

    public static func _renderChartContent(_ content: ForEach<Data, ID, Content>, _ inputs: _ChartContentRenderInputs) -> _ChartContentRenderOutputs {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
        return _ChartContentRenderOutputs()
    }

    public typealias Body = Never
}

@available(macOS 13.0, iOS 16.0, *)
extension ForEach where Content: ChartContent {
    public static func _makeChartContent(content: _GraphValue<ForEach<Data, ID, Content>>, inputs: _ChartContentInputs) -> _ChartContentOutputs {
        _ChartContentOutputs()
    }

    /// uma passada por elemento dos dados
    public static func _collectChartContent(content: ForEach<Data, ID, Content>, inputs: _ChartContentCollectInputs) -> _ChartContentCollectOutputs {
        for e in content.data {
            _ = Content._collectChartContent(content: content.content(e), inputs: inputs)
        }
        return _ChartContentCollectOutputs()
    }
}

// Os inits públicos do ForEach no SwiftUI do mOS pedem Content: View, e o init interno que guarda o gerador de id
// é do pacote. O ForEach é montado com Text (uma View que não é ChartContent, para não cair neste mesmo init) e
// reinterpretado: o leiaute dele (data, content, gerador de id, reuseID e contentID) não depende do tipo Content, e o
// content é trocado logo em seguida.
@available(macOS 13.0, iOS 16.0, *)
extension ForEach where ID == Data.Element.ID, Content: ChartContent, Data.Element: Identifiable {
    @usableFromInline
    nonisolated internal init(_ data: Data, @ChartContentBuilder content: @escaping (Data.Element) -> Content) {
        let base = ForEach<Data, ID, Text>(data) { _ in Text(verbatim: "") }
        self = unsafeBitCast(base, to: ForEach<Data, ID, Content>.self)
        self.content = content
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension ForEach where Content: ChartContent {
    @usableFromInline
    nonisolated internal init(_ data: Data, id: KeyPath<Data.Element, ID>, @ChartContentBuilder content: @escaping (Data.Element) -> Content) {
        let base = ForEach<Data, ID, Text>(data, id: id) { _ in Text(verbatim: "") }
        self = unsafeBitCast(base, to: ForEach<Data, ID, Content>.self)
        self.content = content
    }
}

// MARK: - Plot

/// Agrupa conteúdo de gráfico (para aplicar modificadores a vários de uma vez).
@available(macOS 14.0, iOS 17.0, *)
public struct Plot<Content> where Content: ChartContent {
    internal var _conteudo: Content

    nonisolated public init(@ChartContentBuilder content: () -> Content) {
        self._conteudo = content()
    }

    public static func _layoutChartContent(_ content: Plot<Content>, _ inputs: _ChartContentLayoutInputs) {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
    }

    public static func _renderChartContent(_ content: Plot<Content>, _ inputs: _ChartContentRenderInputs) -> _ChartContentRenderOutputs {
        _ = _collectChartContent(content: content, inputs: inputs._coleta)
        return _ChartContentRenderOutputs()
    }

    public static func _collectChartContent(content: Plot<Content>, inputs: _ChartContentCollectInputs) -> _ChartContentCollectOutputs {
        Content._collectChartContent(content: content._conteudo, inputs: inputs)
    }

    public typealias Body = Never
}

@available(macOS 14.0, iOS 17.0, *)
extension Plot: ChartContent {
    public var body: Never { fatalError("Plot é primitivo") }
}

@available(macOS 14.0, iOS 17.0, *)
extension Plot: @unchecked Sendable {}

// MARK: - modificadores de conteúdo

@available(macOS 13.0, iOS 16.0, *)
public protocol _ChartContentModifier {
    associatedtype Body: _ChartContentModifier
    var body: Self.Body { get }
    static func _makeChartContent(modifier: _GraphValue<Self>, inputs: _ChartContentInputs, body: @escaping (_ChartContentInputs) -> _ChartContentOutputs) -> _ChartContentOutputs
    static func _collectChartContent(modifier: Self, inputs: _ChartContentCollectInputs, body: (_ChartContentCollectInputs) -> _ChartContentCollectOutputs) -> _ChartContentCollectOutputs
}

@available(macOS 13.0, iOS 16.0, *)
extension _ChartContentModifier {
    /// sem grafo no mOS: só o conteúdo de dentro
    public static func _makeChartContent(modifier: _GraphValue<Self>, inputs: _ChartContentInputs, body: @escaping (_ChartContentInputs) -> _ChartContentOutputs) -> _ChartContentOutputs {
        body(inputs)
    }

    /// modificador composto: desce para o body dele
    public static func _collectChartContent(modifier: Self, inputs: _ChartContentCollectInputs, body: (_ChartContentCollectInputs) -> _ChartContentCollectOutputs) -> _ChartContentCollectOutputs {
        Body._collectChartContent(modifier: modifier.body, inputs: inputs, body: body)
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension Never: _ChartContentModifier {}

@usableFromInline
internal struct ChartModifiedContent<Content, Modifier> {
    @usableFromInline
    internal typealias Body = Never
    @usableFromInline
    internal var content: Content
    @usableFromInline
    internal var modifier: Modifier

    @usableFromInline
    nonisolated internal init(content: Content, modifier: Modifier) {
        self.content = content
        self.modifier = modifier
    }
}

extension ChartModifiedContent: ChartContent where Content: ChartContent, Modifier: _ChartContentModifier {
    @usableFromInline
    internal var body: Never { fatalError("ChartModifiedContent é primitivo") }

    @usableFromInline
    internal static func _makeChartContent(content: _GraphValue<ChartModifiedContent<Content, Modifier>>, inputs: _ChartContentInputs) -> _ChartContentOutputs {
        _ChartContentOutputs()
    }

    @usableFromInline
    internal static func _collectChartContent(content: ChartModifiedContent<Content, Modifier>, inputs: _ChartContentCollectInputs) -> _ChartContentCollectOutputs {
        Modifier._collectChartContent(modifier: content.modifier, inputs: inputs) { i in
            Content._collectChartContent(content: content.content, inputs: i)
        }
    }
}

extension ChartModifiedContent: @unchecked Sendable {}

@available(macOS 13.0, iOS 16.0, *)
extension ChartContent {
    @usableFromInline
    internal func modifier<M>(_ modifier: M) -> ChartModifiedContent<Self, M> where M: _ChartContentModifier {
        ChartModifiedContent(content: self, modifier: modifier)
    }
}

/// O modificador primitivo do mOS: muda o estado que desce para as marcas.
internal struct _CModEstado: _ChartContentModifier {
    var aplicar: (inout _CEstado) -> Void

    var body: Never { fatalError("_CModEstado é primitivo") }

    static func _collectChartContent(modifier: _CModEstado, inputs: _ChartContentCollectInputs, body: (_ChartContentCollectInputs) -> _ChartContentCollectOutputs) -> _ChartContentCollectOutputs {
        var i = inputs
        modifier.aplicar(&i._estado)
        return body(i)
    }
}

/// Um modificador de plot vetorizado: ajusta o estado de cada elemento dos dados.
internal struct _CModElemento<E>: _ChartContentModifier {
    var aplicar: (E, inout _CEstado) -> Void

    var body: Never { fatalError("_CModElemento é primitivo") }

    static func _collectChartContent(modifier: _CModElemento<E>, inputs: _ChartContentCollectInputs, body: (_ChartContentCollectInputs) -> _ChartContentCollectOutputs) -> _ChartContentCollectOutputs {
        var i = inputs
        let f = modifier.aplicar
        i._estado.porElemento.append({ any, st in
            if let e = any as? E { f(e, &st) }
        })
        return body(i)
    }
}

/// O conteúdo vetorizado com um modificador por elemento continua vetorizado sobre os mesmos dados.
internal struct _CVetorModificado<C: VectorizedChartContent>: VectorizedChartContent {
    typealias DataElement = C.DataElement
    var conteudo: C
    var mod: _CModElemento<C.DataElement>

    var body: Never { fatalError("_CVetorModificado é primitivo") }

    static func _collectChartContent(content: _CVetorModificado<C>, inputs: _ChartContentCollectInputs) -> _ChartContentCollectOutputs {
        _CModElemento<C.DataElement>._collectChartContent(modifier: content.mod, inputs: inputs) { i in
            C._collectChartContent(content: content.conteudo, inputs: i)
        }
    }
}

/// O conteúdo vetorizado com um modificador de estado (igual para todos os elementos).
internal struct _CVetorEstado<C: VectorizedChartContent>: VectorizedChartContent {
    typealias DataElement = C.DataElement
    var conteudo: C
    var mod: _CModEstado

    var body: Never { fatalError("_CVetorEstado é primitivo") }

    static func _collectChartContent(content: _CVetorEstado<C>, inputs: _ChartContentCollectInputs) -> _ChartContentCollectOutputs {
        _CModEstado._collectChartContent(modifier: content.mod, inputs: inputs) { i in
            C._collectChartContent(content: content.conteudo, inputs: i)
        }
    }
}

@available(macOS 15.0, iOS 18.0, *)
extension VectorizedChartContent {
    internal func _porElemento(_ f: @escaping (DataElement, inout _CEstado) -> Void) -> _CVetorModificado<Self> {
        _CVetorModificado(conteudo: self, mod: _CModElemento(aplicar: f))
    }
}

/// Aplica ao estado de uma marca os modificadores por elemento.
internal func _cEstadoDoElemento(_ base: _CEstado, _ elemento: Any) -> _CEstado {
    var st = base
    for f in base.porElemento { f(elemento, &st) }
    return st
}

// MARK: - empilhamento, dimensão e interpolação

@available(macOS 13.0, iOS 16.0, *)
@frozen public struct MarkStackingMethod: Equatable {
    @usableFromInline
    internal let storage: MarkStackingMethod.Storage

    @usableFromInline
    @frozen internal enum Storage: Hashable {
        case standard
        case normalized
        case center
        case unstacked

        @usableFromInline
        internal static func == (a: MarkStackingMethod.Storage, b: MarkStackingMethod.Storage) -> Bool {
            switch (a, b) {
            case (.standard, .standard), (.normalized, .normalized), (.center, .center), (.unstacked, .unstacked): return true
            default: return false
            }
        }

        @usableFromInline
        internal func hash(into hasher: inout Hasher) {
            switch self {
            case .standard: hasher.combine(0)
            case .normalized: hasher.combine(1)
            case .center: hasher.combine(2)
            case .unstacked: hasher.combine(3)
            }
        }

        @usableFromInline
        internal var hashValue: Int {
            @usableFromInline
            get {
                var h = Hasher()
                hash(into: &h)
                return h.finalize()
            }
        }
    }

    @inlinable internal init(_ storage: MarkStackingMethod.Storage) {
        self.storage = storage
    }

    @inlinable public static var standard: MarkStackingMethod {
        get { .init(.standard) }
    }

    @inlinable public static var normalized: MarkStackingMethod {
        get { .init(.normalized) }
    }

    @inlinable public static var center: MarkStackingMethod {
        get { .init(.center) }
    }

    @inlinable public static var unstacked: MarkStackingMethod {
        get { .init(.unstacked) }
    }

    public static func == (a: MarkStackingMethod, b: MarkStackingMethod) -> Bool {
        a.storage == b.storage
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension MarkStackingMethod: CustomStringConvertible {
    public var description: String {
        switch storage {
        case .standard: return "standard"
        case .normalized: return "normalized"
        case .center: return "center"
        case .unstacked: return "unstacked"
        }
    }
}

extension MarkStackingMethod: Sendable {}
extension MarkStackingMethod: BitwiseCopyable {}
extension MarkStackingMethod.Storage: Sendable {}
extension MarkStackingMethod.Storage: BitwiseCopyable {}

@available(macOS 13.0, iOS 16.0, *)
@frozen public struct MarkDimension: ExpressibleByFloatLiteral, ExpressibleByIntegerLiteral {
    public typealias IntegerLiteralType = Int
    public typealias FloatLiteralType = Double

    @usableFromInline
    internal let storage: MarkDimension.Storage

    @usableFromInline
    @frozen internal enum Storage {
        case automatic
        case fixed(CGFloat)
        case ratio(CGFloat)
        case inset(CGFloat)
    }

    @inlinable internal init(_ storage: MarkDimension.Storage) {
        self.storage = storage
    }

    @inlinable public static var automatic: MarkDimension {
        get {
            return .init(.automatic)
        }
    }

    @inlinable public static func ratio(_ value: CGFloat) -> MarkDimension {
        return .init(.ratio(value))
    }

    @inlinable public static func inset(_ value: CGFloat) -> MarkDimension {
        return .init(.inset(value))
    }

    @inlinable public static func fixed(_ value: CGFloat) -> MarkDimension {
        return .init(.fixed(value))
    }

    @inlinable nonisolated public init(floatLiteral value: Double) {
        self = .fixed(CGFloat(value))
    }

    @inlinable nonisolated public init(integerLiteral value: Int) {
        self = .fixed(CGFloat(value))
    }

    /// o tamanho dentro de uma faixa de `vao` pontos (automático: `padrao` da faixa)
    internal func resolver(_ vao: CGFloat, padrao: CGFloat) -> CGFloat {
        switch storage {
        case .automatic: return vao * padrao
        case let .fixed(v): return v
        case let .ratio(r): return vao * r
        case let .inset(i): return max(vao - 2 * i, 0)
        }
    }

    internal var ehAutomatico: Bool {
        if case .automatic = storage { return true }
        return false
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension MarkDimension: CustomStringConvertible {
    public var description: String {
        switch storage {
        case .automatic: return "automatic"
        case let .fixed(v): return "fixed(\(v))"
        case let .ratio(v): return "ratio(\(v))"
        case let .inset(v): return "inset(\(v))"
        }
    }
}

extension MarkDimension: Sendable {}
extension MarkDimension: BitwiseCopyable {}
extension MarkDimension.Storage: Sendable {}
extension MarkDimension.Storage: BitwiseCopyable {}

/// As dimensões de cada marca de um plot vetorizado (fixas ou lidas de cada elemento).
@available(macOS 15.0, iOS 18.0, *)
public struct MarkDimensions<DataElement>: ExpressibleByFloatLiteral, ExpressibleByIntegerLiteral {
    public typealias IntegerLiteralType = Int
    public typealias FloatLiteralType = Double

    internal let _resolver: (DataElement) -> MarkDimension

    internal init(_resolver: @escaping (DataElement) -> MarkDimension) {
        self._resolver = _resolver
    }

    public static var automatic: MarkDimensions<DataElement> {
        MarkDimensions(_resolver: { _ in .automatic })
    }

    public static func ratio(_ value: CGFloat) -> MarkDimensions<DataElement> {
        MarkDimensions(_resolver: { _ in .ratio(value) })
    }

    public static func inset(_ value: CGFloat) -> MarkDimensions<DataElement> {
        MarkDimensions(_resolver: { _ in .inset(value) })
    }

    public static func fixed(_ value: CGFloat) -> MarkDimensions<DataElement> {
        MarkDimensions(_resolver: { _ in .fixed(value) })
    }

    public static func ratio(_ keyPath: KeyPath<DataElement, CGFloat>) -> MarkDimensions<DataElement> {
        MarkDimensions(_resolver: { .ratio($0[keyPath: keyPath]) })
    }

    public static func inset(_ keyPath: KeyPath<DataElement, CGFloat>) -> MarkDimensions<DataElement> {
        MarkDimensions(_resolver: { .inset($0[keyPath: keyPath]) })
    }

    public static func fixed(_ keyPath: KeyPath<DataElement, CGFloat>) -> MarkDimensions<DataElement> {
        MarkDimensions(_resolver: { .fixed($0[keyPath: keyPath]) })
    }

    @inlinable nonisolated public init(floatLiteral value: Double) {
        self = .fixed(CGFloat(value))
    }

    @inlinable nonisolated public init(integerLiteral value: Int) {
        self = .fixed(CGFloat(value))
    }
}

@available(macOS 13.0, iOS 16.0, *)
@frozen public struct InterpolationMethod {
    @usableFromInline
    internal let storage: InterpolationMethod.Storage

    @usableFromInline
    @frozen internal enum Storage {
        case linear
        case cardinal(tension: CGFloat)
        case catmullRom(alpha: CGFloat)
        case step(transition: CGFloat)
        case monotone
    }

    @inlinable internal init(_ storage: InterpolationMethod.Storage) {
        self.storage = storage
    }

    @inlinable public static var linear: InterpolationMethod {
        get { .init(.linear) }
    }

    @inlinable public static var cardinal: InterpolationMethod {
        get { .init(.cardinal(tension: 0)) }
    }

    @inlinable public static func cardinal(tension: CGFloat) -> InterpolationMethod { .init(.cardinal(tension: tension)) }

    @inlinable public static var catmullRom: InterpolationMethod {
        get { .init(.catmullRom(alpha: 0.5)) }
    }

    @inlinable public static func catmullRom(alpha: CGFloat) -> InterpolationMethod { .init(.catmullRom(alpha: alpha)) }

    @inlinable public static var monotone: InterpolationMethod {
        get { .init(.monotone) }
    }

    @inlinable public static var stepStart: InterpolationMethod {
        get { .init(.step(transition: 0)) }
    }

    @inlinable public static var stepCenter: InterpolationMethod {
        get { .init(.step(transition: 0.5)) }
    }

    @inlinable public static var stepEnd: InterpolationMethod {
        get { .init(.step(transition: 1)) }
    }
}

@available(macOS 13.0, iOS 16.0, *)
extension InterpolationMethod: CustomStringConvertible {
    public var description: String {
        switch storage {
        case .linear: return "linear"
        case let .cardinal(t): return "cardinal(tension: \(t))"
        case let .catmullRom(a): return "catmullRom(alpha: \(a))"
        case .monotone: return "monotone"
        case let .step(t):
            if t == 0 { return "stepStart" }
            if t == 1 { return "stepEnd" }
            if t == 0.5 { return "stepCenter" }
            return "step(transition: \(t))"
        }
    }
}

extension InterpolationMethod: Sendable {}
extension InterpolationMethod: BitwiseCopyable {}
extension InterpolationMethod.Storage: Sendable {}
extension InterpolationMethod.Storage: BitwiseCopyable {}
